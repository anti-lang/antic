/* The link of a program: the facts of the target, Apple's SDK and the
   glibc start files, the inputs every link of a module takes, the paths
   of a Windows link, the native libraries of the runtime archive and the
   command that links. */

#include "driver_parts.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "applesdk.h"
#include "platform.h"
#include "say.h"
#include "sema.h"
#include "shared.h"
#include "../rt/symbols.h"

/* Run xcrun and keep its output without the final newline. */
static bool xcrun(const char *query, struct text *out)
{
    const char *argv[] = {"xcrun", "--sdk", "macosx", query, NULL};

    if (platform_capture(argv, out) != 0) {
        say_antic("xcrun %s failed\n", query);
        return false;
    }
    while (out->length > 0 && out->data[out->length - 1] == '\n') {
        out->data[--out->length] = '\0';
    }
    return true;
}

/* The directory of the glibc start files for a Linux target. */
static bool find_crt_dir(enum target t, struct text *out)
{
    const char *const *dirs = link_crt_dirs(t);
    size_t i;

    for (i = 0; dirs[i] != NULL; i++) {
        struct text path = {0};
        bool found;
        text_appendf(&path, "%s/Scrt1.o", dirs[i]);
        found = driver_file_exists(text_cstr(&path));
        text_free(&path);
        if (found) {
            text_append(out, dirs[i]);
            return true;
        }
    }
    say_antic("cannot find Scrt1.o of the C library in %s, %s "
              "or %s\n", dirs[0], dirs[1], dirs[2]);
    return false;
}

/* The tool of the runtime archive, bin/<name> with the suffix of the
   host, or NULL with a message when the archive lacks it. The text holds
   the path, so it lives until the caller frees it.
   DESIGN: antic takes opt, llc, llvm-ar and the lld programs from bin/
   of the archive, which is bin/ of the package beside antic itself, and
   from nowhere else. A tool the archive lacks is refused by its path and
   never taken from the search path, so the tools that build a program are
   the pinned ones whatever the machine carries. Eddie decided this on
   2026-09-27 under "Binary distribution" in docs/decisions.md. */
const char *driver_archive_tool(const struct options *o, const char *name,
                                struct text *path)
{
    enum target host;
    const char *suffix =
        target_host(&host) ? target_info(host)->executable_suffix : "";

    if (o->runtime == NULL) {
        say_antic("no runtime archive holds %s. The package "
                  "holds it in bin/ beside antic.\n",
                  name);
        return NULL;
    }
    text_appendf(path, "%s/%s/%s%s", o->runtime, RUNTIME_BIN_DIR, name,
                 suffix);
    if (!driver_file_exists(text_cstr(path))) {
        say_antic("%s is missing. The package holds it in bin/ "
                  "beside antic.\n",
                  text_cstr(path));
        return NULL;
    }
    return text_cstr(path);
}

void driver_link_facts_free(struct link_facts *f)
{
    text_free(&f->sdk_path);
    text_free(&f->sdk_version);
    text_free(&f->crt_dir);
    text_free(&f->sysroot);
    text_free(&f->lld_dir);
    text_free(&f->rpath);
    text_free(&f->framework_names);
    text_free(&f->debug_map_root);
    text_free(&f->object);
    free((void *)f->frameworks);
}

/* Append name to the n names of list unless it stands there. */
static void add_name(const char **list, size_t *n, const char *name)
{
    size_t i;

    for (i = 0; i < *n; i++) {
        if (strcmp(list[i], name) == 0) {
            return;
        }
    }
    list[(*n)++] = name;
}

/* The count names of given and the lines of more, each once, in a new
   list at *out that the caller frees. storage takes a copy of the lines,
   and the list points into it, so nothing appends to it after. */
static size_t merge_names(const char *const *given, size_t count,
                          const struct text *more, struct text *storage,
                          const char ***out)
{
    const char **list;
    size_t lines = 0;
    size_t n = 0;
    size_t start = 0;
    size_t i;

    if (more->length > 0) {
        text_append_bytes(storage, more->data, more->length);
    }
    for (i = 0; i < storage->length; i++) {
        lines += storage->data[i] == '\n';
    }
    list = alloc_zeroed(count + lines + 1, sizeof *list);
    for (i = 0; i < count; i++) {
        add_name(list, &n, given[i]);
    }
    for (i = 0; i < storage->length; i++) {
        if (storage->data[i] == '\n') {
            storage->data[i] = '\0';
            add_name(list, &n, storage->data + start);
            start = i + 1;
        }
    }
    *out = list;
    return n;
}

/* DESIGN: a program that names a framework links against Apple's SDK,
   which Anti never fetches and no package holds. sdk/ of the sysroot
   holds its stubs where anti sdk import put them, or the build with
   APPLE_SDK. A Mac without them takes the SDK of its Command Line Tools,
   as "Binary distribution" in docs/decisions.md says. */
/* Set f->sdk_path and f->sdk_version to Apple's SDK, which a program that
   names a framework links against, or explain where it comes from. */
static bool apple_sdk(const struct options *o, const struct link_inputs *in,
                      struct link_facts *f)
{
    struct text marker = {0};
    struct text version = {0};
    bool found;
    size_t i;

    text_appendf(&f->sdk_path, "%s/%s", text_cstr(&f->sysroot),
                 SYSROOT_APPLE_SDK_DIR);
    text_appendf(&marker, "%s/%s", text_cstr(&f->sdk_path), SYSROOT_SDK_VERSION);
    found = driver_file_exists(text_cstr(&marker)) &&
            driver_read_bytes(text_cstr(&marker), &version);
    text_free(&marker);
    if (found) {
        f->sdk_version.length = 0;
        text_appendf(&f->sdk_version, "%s", text_cstr(&version));
        text_free(&version);
        return true;
    }
    text_free(&version);
    f->sdk_path.length = 0;
    if (apple_clt_sdk(&f->sdk_path, &version)) {
        f->sdk_version.length = 0;
        text_appendf(&f->sdk_version, "%s", text_cstr(&version));
        text_free(&version);
        return true;
    }
    text_free(&version);
    text_appendf(&f->sdk_path, "%s/%s", text_cstr(&f->sysroot),
                 SYSROOT_APPLE_SDK_DIR);
    say_antic("the frameworks");
    for (i = 0; i < in->framework_count; i++) {
        fprintf(stderr, "%s %s", i > 0 ? "," : "", in->frameworks[i]);
    }
    fprintf(stderr, " link for %s against Apple's SDK, which no package holds "
                    "and %s lacks. A Mac keeps the SDK in " APPLE_CLT_SDKS
                    ". Run anti sdk export on a Mac and anti sdk import "
                    "here.\n",
            target_name(o->target), text_cstr(&f->sdk_path));
    return false;
}

/* The facts of a link for the target. lld takes the sysroot and the lld
   programs of the runtime archive, and the SDK version of a macOS
   sysroot. The platform linker takes the macOS SDK from xcrun and the
   glibc start files of the host. in->glibc and in->frameworks are set. */
static bool link_facts(const struct options *o, struct link_inputs *in,
                       struct link_facts *f)
{
    enum target t = o->target;
    enum target_os os = target_info(t)->os;
    struct text marker = {0};
    bool present;

    in->debug = o->debug;
    in->objects_root = o->objects_root;
    if (o->debug_map_root != NULL) {
        /* The message names the root, by Q6 of "Answers of 2026-11-11"
           in docs/decisions.md. */
        if (!platform_absolute_path(o->debug_map_root, &f->debug_map_root)) {
            say_antic("cannot find the directory of %s\n",
                      o->debug_map_root);
            return false;
        }
        in->debug_map_root = text_cstr(&f->debug_map_root);
        /* DESIGN: under --lto none the debug map names the object of the
           program as the command line spells it, made absolute against
           the directory of the link with its `.` kept, which -oso_prefix
           does not match. Its absolute form, whose links are resolved as
           those of the root are, stands below the root, by the second
           answer of "Answers of 2026-11-08". T213 of
           docs/audit/tests-findings.md: the dSYM of such a program held
           no line. */
        if (o->lto == LTO_NONE && in->object != NULL) {
            if (!platform_absolute_path(in->object, &f->object)) {
                say_antic("cannot find the directory of %s\n", in->object);
                return false;
            }
            in->object = text_cstr(&f->object);
        }
    }
    if (o->linker == LINKER_PLATFORM) {
        if (os == OS_MACOS) {
            if (!xcrun("--show-sdk-path", &f->sdk_path) ||
                !xcrun("--show-sdk-version", &f->sdk_version)) {
                return false;
            }
            in->sdk_path = text_cstr(&f->sdk_path);
            in->sdk_version = text_cstr(&f->sdk_version);
        } else if (os == OS_LINUX) {
            if (!find_crt_dir(t, &f->crt_dir)) {
                return false;
            }
            in->crt_dir = text_cstr(&f->crt_dir);
        }
        return true;
    }
    /* The flavour of lld stands in bin/ of the archive, and a link without
       it is refused by its path before the linker runs. The compile has
       run by then. */
    if (driver_archive_tool(o, link_lld_flavour(t), &marker) == NULL) {
        text_free(&marker);
        return false;
    }
    text_free(&marker);
    text_appendf(&f->lld_dir, "%s/%s", o->runtime, RUNTIME_BIN_DIR);
    in->lld_dir = text_cstr(&f->lld_dir);
    text_appendf(&f->sysroot, "%s/%s/", o->runtime, RUNTIME_SYSROOT_DIR);
    link_target_dir(&f->sysroot, t, in->glibc);
    text_appendf(&marker, "%s/", text_cstr(&f->sysroot));
    link_sysroot_marker(&marker, t, in->glibc);
    present = driver_file_exists(text_cstr(&marker)) &&
              (os != OS_MACOS ||
               driver_read_bytes(text_cstr(&marker), &f->sdk_version));
    text_free(&marker);
    /* DESIGN: every target links against the sysroot of the archive, the
       Windows targets included. A Windows link without one once read the
       library directories of LIB, which an MSVC environment sets, and is
       refused now: the package holds what a link needs, and a library of
       the machine never stands in. Eddie decided this on 2026-09-27 under
       "Binary distribution" in docs/decisions.md. */
    if (!present) {
        say_antic("linking for %s needs the sysroot %s of the "
                  "package\n",
                  target_name(t), text_cstr(&f->sysroot));
        return false;
    }
    in->sysroot = text_cstr(&f->sysroot);
    if (os == OS_MACOS && in->framework_count > 0) {
        if (!apple_sdk(o, in, f)) {
            return false;
        }
        in->sdk_path = text_cstr(&f->sdk_path);
    }
    while (f->sdk_version.length > 0 &&
           (f->sdk_version.data[f->sdk_version.length - 1] == '\n' ||
            f->sdk_version.data[f->sdk_version.length - 1] == '\r')) {
        f->sdk_version.data[--f->sdk_version.length] = '\0';
    }
    in->sdk_version = text_cstr(&f->sdk_version);
    return true;
}

/* DESIGN: the runtime of AddressSanitizer is built against glibc, so a
   Linux link of --memory-checks takes the glibc mode. So does a program
   of anti.raylib, whose libraries are built against glibc, by the entry
   on the two link modes of Linux in docs/decisions.md. */
static bool links_glibc(const struct options *o, const struct extras *extras)
{
    return target_info(o->target)->os == OS_LINUX &&
           (extras->raylib || o->memory_checks);
}

bool driver_links_musl(const struct options *o, const struct extras *extras)
{
    return o->lib == LIB_NONE && o->linker == LINKER_LLD &&
           target_info(o->target)->os == OS_LINUX && !links_glibc(o, extras);
}

/* Set the fields of in that say which files of the runtime a link takes. */
void driver_link_runtime(const struct options *o, const struct extras *extras,
                         struct link_inputs *in)
{
    in->runtime = o->runtime;
    in->linker = o->linker;
    in->cpu = o->cpu;
    in->glibc = links_glibc(o, extras);
    in->memory_checks = o->memory_checks;
    in->lto = o->lto;
}

/* DESIGN: every link of a module takes its inputs from
   driver_link_inputs_of: a program and a library for C alike. The
   frameworks, the system libraries of raylib, the glibc mode and the
   memory checks of the module then
   reach each of them. A shared library once filled its own and lost all
   four. */
/* The inputs of a link of object into executable, with the extra inputs
   of the command line. The caller frees f with driver_link_facts_free,
   also when this fails. */
bool driver_link_inputs_of(const struct options *o, const struct extras *extras,
                           const char *object, const char *executable,
                           struct link_inputs *in, struct link_facts *f)
{
    enum target_os os = target_info(o->target)->os;
    bool ok = true;

    memset(in, 0, sizeof *in);
    memset(f, 0, sizeof *f);
    in->object = object;
    in->executable = executable;
    driver_link_runtime(o, extras, in);
    in->extra = o->objects;
    in->extra_count = o->object_count;
    in->framework_count = merge_names(o->frameworks, o->framework_count,
                                      &extras->frameworks,
                                      &f->framework_names, &f->frameworks);
    in->frameworks = f->frameworks;
    in->raylib = extras->raylib;
    if (o->memory_checks && os == OS_MACOS) {
        struct text dir = {0};
        text_appendf(&dir, "%s/%s/", o->runtime, RUNTIME_LIB_DIR);
        link_target_dir(&dir, o->target, false);
        ok = platform_absolute_path(text_cstr(&dir), &f->rpath);
        if (!ok) {
            say_antic("cannot find the directory of %s\n", text_cstr(&dir));
        }
        text_free(&dir);
        in->rpath = text_cstr(&f->rpath);
    }
    return ok && link_facts(o, in, f);
}

/* Append path as a word of a command line for a shell of this host, in quotes
   where it holds more than letters, digits and `/._-+`. */
static void command_word(struct text *out, const char *path)
{
    static const char plain[] = "abcdefghijklmnopqrstuvwxyz"
                                "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/._-+";
    enum target host;

    text_append(out, " ");
    if (path[strspn(path, plain)] == '\0') {
        text_append(out, path);
    } else {
        link_quoted(out, target_host(&host) ? target_info(host)->os : OS_LINUX,
                    path);
    }
}

/* Whether a and b name one file. */
static bool same_file(const char *a, const char *b)
{
    struct text first = {0};
    struct text second = {0};
    bool same = platform_absolute_path(a, &first) &&
                platform_absolute_path(b, &second) &&
                strcmp(text_cstr(&first), text_cstr(&second)) == 0;

    text_free(&first);
    text_free(&second);
    return same;
}

/* The line for the count modules whose objects are gone from the package. */
static void lacking_objects(struct text *out, const char *const *modules,
                            size_t count)
{
    const char *s = count > 1 ? "s" : "";
    size_t i;

    text_appendf(out, "the package lacks the dev object%s of ", s);
    for (i = 0; i < count; i++) {
        text_appendf(out, "%s`%s`",
                     i == 0 ? "" : i + 1 < count ? ", " : " and ", modules[i]);
    }
    text_appendf(out, ". If the linker misses a name of %s module%s, %s:\n",
                 count > 1 ? "those" : "that", s,
                 count > 1 ? "these commands make them"
                           : "this command makes it");
}

/* The line for a build whose options no object of the package has. */
static void unheld_objects(struct text *out, const struct options *o,
                           bool lower)
{
    text_append(out, "the package holds no dev objects for ");
    if (o->memory_checks) {
        text_append(out, "`--memory-checks`");
    }
    if (lower) {
        text_appendf(out, "%s`--cpu %s`", o->memory_checks ? " and " : "",
                     cpu_name(o->cpu));
    }
    text_append(out, ". If the linker misses a name that starts with `anti.`, "
                     "make the object of that module and name it on the "
                     "command line:\n");
}

/* DESIGN: a package holds the dev object of each module of the standard
   library beside its library file, for every target at its default level, by
   Eddie's decision of 2026-12-24. A program in dev mode then links with no
   object on the command line. antic takes an object from std/ of the runtime
   archive alone, for the library file there. One beside another library file
   may be older than that file, so the user names it. No package holds an
   object for a lower level or with the checks of --memory-checks, since each
   doubles the files, and the user makes one with the command of the message.
   antic writes the message after a failed link alone: a program that uses the
   generics of a module or its constants needs no object of it. The text of the
   linker goes to the user unread, so the message is a condition. It is one
   line and then the commands, so the text of the linker stays in sight. Where the
   command line names an object, the user links by hand, and the linker says
   what is missing. */
void driver_std_objects(const struct options *o,
                        const struct interface *const *libraries,
                        const char *const *paths, size_t count,
                        struct extras *extras)
{
    const char *suffix = target_info(o->target)->object_suffix;
    bool lower = o->cpu < cpu_default(o->target);
    bool held = !lower && !o->memory_checks;
    struct text commands = {0};
    const char **lacking;
    size_t count_lacking = 0;
    size_t i;

    if (o->every_object || o->runtime == NULL ||
        (o->linker == LINKER_PLATFORM && o->object_count > 0)) {
        return;
    }
    extras->std_objects = alloc_zeroed(count + 1, sizeof *extras->std_objects);
    lacking = alloc_zeroed(count + 1, sizeof *lacking);
    for (i = 0; i < count; i++) {
        const char *module = libraries[i]->module;
        struct text base = {0};
        struct text library = {0};
        struct text object = {0};
        size_t k;

        text_appendf(&base, "%s/%s/%s", o->runtime, RUNTIME_STD_DIR, module);
        for (k = base.length - strlen(module); k < base.length; k++) {
            if (base.data[k] == '.') {
                base.data[k] = '/';
            }
        }
        text_appendf(&library, "%s%s", text_cstr(&base), ANTL_SUFFIX);
        text_appendf(&base, ".%s", target_name(o->target));
        text_appendf(&object, "%s%s", text_cstr(&base), suffix);
        if (!same_file(text_cstr(&library), paths[i])) {
            /* A module of the user, whose object the user names. */
        } else if (held && driver_file_exists(text_cstr(&object))) {
            extras->std_objects[extras->std_object_count++] = object;
            memset(&object, 0, sizeof object);
        } else if (o->object_count == 0) {
            struct text *out = &commands;
            lacking[count_lacking++] = module;
            text_append(out, "  antic --dev -g");
            if (o->memory_checks) {
                text_append(out, " --memory-checks");
            }
            if (lower) {
                text_appendf(out, " --cpu %s", cpu_name(o->cpu));
            }
            text_appendf(out, " --target %s --runtime", target_name(o->target));
            command_word(out, o->runtime);
            text_append(out, " -o");
            command_word(out, held ? text_cstr(&base) : module);
            command_word(out, text_cstr(&library));
            text_append(out, "\n");
        }
        text_free(&base);
        text_free(&library);
        text_free(&object);
    }
    if (count_lacking > 0) {
        struct text *out = &extras->std_missing;
        if (held) {
            lacking_objects(out, lacking, count_lacking);
        } else {
            unheld_objects(out, o, lower);
        }
        text_append_bytes(out, commands.data, commands.length);
    }
    text_free(&commands);
    free(lacking);
}

static const char *windows_keep(struct windows_link *w, const struct text *t)
{
    char *copy = arena_alloc(&w->arena, t->length + 1);

    memcpy(copy, text_cstr(t), t->length + 1);
    return copy;
}

/* path as the link names it from its directory. A relative path, and any
   path when relative is set, is relative to that directory unless it
   stands on another root. Any other path stays as given. */
static const char *windows_path(struct windows_link *w, const char *path,
                                bool relative)
{
    struct text absolute = {0};
    struct text from = {0};
    const char *result = path;

    if (path == NULL || (!relative && platform_path_is_absolute(path))) {
        return path;
    }
    if (platform_absolute_path(path, &absolute)) {
        result = platform_path_relative(&from, text_cstr(&absolute),
                                        text_cstr(&w->base))
                     ? windows_keep(w, &from)
                     : windows_keep(w, &absolute);
    }
    text_free(&absolute);
    text_free(&from);
    return result;
}

/* Name the paths of in, and the .def file of a DLL, from the directory of
   in->executable, where the link runs. */
bool driver_windows_link_paths(struct windows_link *w, struct link_inputs *in,
                               const char **def_file)
{
    const char *exe = in->executable;
    const char *cut = platform_last_separator(exe);
    const char **extra;
    size_t i;

    if (cut != NULL) {
        text_appendf(&w->directory, "%.*s", cut == exe ? 1 : (int)(cut - exe),
                     exe);
    }
    if (!platform_absolute_path(cut != NULL ? text_cstr(&w->directory) : ".",
                                &w->base)) {
        say_antic("cannot find the directory of %s\n", exe);
        return false;
    }
    if (cut != NULL) {
        w->directory.length = 0;
        text_append(&w->directory, text_cstr(&w->base));
        for (i = 0; i < w->directory.length; i++) {
            if (w->directory.data[i] == '/') {
                w->directory.data[i] = platform_separator();
            }
        }
    }
    in->object = windows_path(w, in->object, true);
    in->executable = windows_path(w, in->executable, true);
    if (def_file != NULL) {
        *def_file = windows_path(w, *def_file, true);
    }
    extra = arena_alloc(&w->arena, (in->extra_count + 1) * sizeof *extra);
    for (i = 0; i < in->extra_count; i++) {
        extra[i] = windows_path(w, in->extra[i], true);
    }
    in->extra = extra;
    extra = arena_alloc(&w->arena, (in->std_object_count + 1) * sizeof *extra);
    for (i = 0; i < in->std_object_count; i++) {
        extra[i] = windows_path(w, in->std_objects[i], false);
    }
    in->std_objects = extra;
    in->runtime = windows_path(w, in->runtime, false);
    in->sysroot = windows_path(w, in->sysroot, false);
    in->lld_dir = windows_path(w, in->lld_dir, false);
    return true;
}

void driver_windows_link_free(struct windows_link *w)
{
    arena_free(&w->arena);
    text_free(&w->directory);
    text_free(&w->base);
}

/* Run the command of a link, a Windows link in the directory it names. */
bool driver_run_link(const struct windows_link *w, const struct link_command *c)
{
    const char *directory = w->directory.length > 0 ? text_cstr(&w->directory)
                                                    : NULL;

    if (platform_run_in(directory, c->argv) != 0) {
        say_antic("the linker failed\n");
        return false;
    }
    return true;
}

/* Whether the native libraries of module, built for the default level of
   the target alone, link into a program at the level of o. One below it
   is refused with both levels, in the words of "CPU levels" in
   docs/anti-language-additions.md. */
static bool native_level(const struct options *o, const char *module)
{
    enum cpu_level level = cpu_default(o->target);

    if (cpu_arch(o->cpu) == cpu_arch(level) && o->cpu < level) {
        say_antic("%s is built for %s%s, this program targets %s\n", module,
                  target_info(o->target)->arch == ARCH_X86_64 ? "x86-64-" : "",
                  cpu_name(level), cpu_name(o->cpu));
        return false;
    }
    return true;
}

bool driver_natives_fit(const struct options *o, const struct extras *extras)
{
    return (!extras->regex || native_level(o, REGEX_MODULE)) &&
           (!extras->raylib || native_level(o, RAYLIB_MODULE));
}

/* Add the native library name of lib/<target>/ to natives. */
static void native_library(const struct options *o,
                           struct native_inputs *natives, const char *name)
{
    link_native_library(&natives->files[natives->count++], o->runtime,
                        o->target, name);
}

/* DESIGN: a program that holds `anti.regex` links the glue of the patterns
   and PCRE2 from lib/<target>/ of the runtime archive after its own
   objects. One that loads `anti.raylib` links raylib and then miniaudio,
   which raylib calls, and on Windows the import libraries of
   link_raylib_windows. The native libraries are built for the default level
   of the target alone, and a program below that level is refused. *out
   is a new list of the objects of the command line and the libraries of
   natives. The caller frees it with free and natives with
   driver_native_free, whether the call succeeded or not. */
bool driver_native_inputs(const struct options *o, const struct extras *extras,
                          struct native_inputs *natives, const char ***out,
                          size_t *count)
{
    const char **list = alloc_zeroed(o->object_count + DRIVER_NATIVE_MAX,
                                     sizeof *list);
    size_t i;

    memset(natives, 0, sizeof *natives);
    /* memcpy takes no null pointer, even for no bytes. */
    if (o->object_count > 0) {
        memcpy(list, o->objects, o->object_count * sizeof *list);
    }
    *out = list;
    *count = o->object_count;
    if (!driver_natives_fit(o, extras)) {
        return false;
    }
    if (extras->regex) {
        native_library(o, natives, NATIVE_REGEX_GLUE);
        native_library(o, natives, NATIVE_PCRE2);
    }
    if (extras->raylib) {
        native_library(o, natives, NATIVE_RAYLIB);
        native_library(o, natives, NATIVE_MINIAUDIO);
        for (i = 0; target_info(o->target)->os == OS_WINDOWS &&
                    i < LINK_RAYLIB_WINDOWS_COUNT;
             i++) {
            link_windows_import_library(&natives->files[natives->count++],
                                        o->runtime, o->target,
                                        link_raylib_windows[i]);
        }
    }
    for (i = 0; i < natives->count; i++) {
        list[o->object_count + i] = text_cstr(&natives->files[i]);
    }
    *count = o->object_count + natives->count;
    return true;
}

void driver_native_free(struct native_inputs *natives)
{
    size_t i;

    for (i = 0; i < natives->count; i++) {
        text_free(&natives->files[i]);
    }
    natives->count = 0;
}

const char *driver_memcheck_companion(enum target t)
{
    return target_info(t)->os == OS_WINDOWS ? MEMCHECK_WINDOWS_DLL : NULL;
}

/* DESIGN: a Windows program of --memory-checks loads the DLL of
   AddressSanitizer. The link copies it from the runtime archive to the
   directory of the program, where the loader looks first. */
static bool copy_memcheck_dll(const struct options *o, const char *executable)
{
    struct text from = {0};
    struct text to = {0};
    struct text bytes = {0};
    const char *slash = platform_last_separator(executable);
    bool ok;

    link_memcheck_file(&from, o->runtime, o->target, false,
                       MEMCHECK_WINDOWS_DLL);
    if (slash != NULL) {
        text_append_bytes(&to, executable, (size_t)(slash - executable) + 1);
    }
    text_append(&to, MEMCHECK_WINDOWS_DLL);
    ok = driver_read_bytes(text_cstr(&from), &bytes) &&
         driver_write_file(text_cstr(&to), &bytes);
    text_free(&from);
    text_free(&to);
    text_free(&bytes);
    return ok;
}

bool driver_link_program(const struct options *o, const char *object,
                         const char *executable, const struct extras *extras)
{
    struct native_inputs natives;
    const char **extra = NULL;
    size_t extra_count;
    struct link_inputs in;
    struct link_command command;
    struct link_facts facts;
    struct windows_link w;
    const char **objects;
    enum target_os os = target_info(o->target)->os;
    size_t i;
    bool ok;

    if (!driver_native_inputs(o, extras, &natives, &extra, &extra_count)) {
        free(extra);
        driver_native_free(&natives);
        return false;
    }
    memset(&w, 0, sizeof w);
    ok = driver_link_inputs_of(o, extras, object, executable, &in, &facts);
    in.extra = extra;
    in.extra_count = extra_count;
    objects = alloc_zeroed(extras->std_object_count + 1, sizeof *objects);
    for (i = 0; i < extras->std_object_count; i++) {
        objects[i] = text_cstr(&extras->std_objects[i]);
    }
    in.std_objects = objects;
    in.std_object_count = extras->std_object_count;
    ok = ok && (os != OS_WINDOWS || driver_windows_link_paths(&w, &in, NULL));
    if (ok) {
        link_command(&command, o->target, &in);
        ok = driver_run_link(&w, &command);
        link_command_free(&command);
        if (!ok && extras->std_missing.length > 0) {
            say_antic("%s", text_cstr(&extras->std_missing));
        }
    }
    if (ok && o->memory_checks && os == OS_WINDOWS) {
        ok = copy_memcheck_dll(o, executable);
    }
    driver_windows_link_free(&w);
    driver_link_facts_free(&facts);
    free(objects);
    free(extra);
    driver_native_free(&natives);
    return ok;
}

/* Run argv, whose program is the tool name of bin/ of the runtime
   archive. */
static bool run_tool(const char *const argv[], const char *name)
{
    if (platform_run(argv) != 0) {
        say_antic("%s failed\n", name);
        return false;
    }
    return true;
}

/* The bundle that dsymutil writes beside a link, and the place of the
   DWARF file in it, which dsymutil names after the link. */
#define DSYM_SUFFIX ".dSYM"
#define DSYM_DWARF_DIR "Contents/Resources/DWARF"

void driver_dsym_dwarf(const char *linked, struct text *out)
{
    text_appendf(out, "%s" DSYM_SUFFIX "/" DSYM_DWARF_DIR "/%s", linked,
                 platform_file_name(linked));
}

/* The line dsymutil 23.1.1 writes to its standard error for an object of
   the debug map that it cannot open or read, a file that is missing,
   that it may not read, or that is no object or a truncated one:
       warning: (arm64) <object> unable to open object file: <reason>
   It exits with 0 after it, and the dSYM holds no line of that object,
   T212 of docs/audit/tests-findings.md. */
#define DSYMUTIL_WARNING "warning: ("
#define DSYMUTIL_UNOPENED " unable to open object file: "

/* Append to object the path of the first object that a line of errors,
   the standard error of dsymutil, says it could not open. */
static bool dsymutil_unopened(const char *errors, struct text *object)
{
    struct text line = {0};
    bool found = false;

    while (!found && *errors != '\0') {
        const char *end = strchr(errors, '\n');
        size_t length = end != NULL ? (size_t)(end - errors) : strlen(errors);
        const char *path;
        const char *cut;
        line.length = 0;
        text_append_bytes(&line, errors, length);
        errors += end != NULL ? length + 1 : length;
        if (strncmp(text_cstr(&line), DSYMUTIL_WARNING,
                    strlen(DSYMUTIL_WARNING)) != 0) {
            continue;
        }
        path = strstr(text_cstr(&line), ") ");
        cut = path != NULL ? strstr(path + 2, DSYMUTIL_UNOPENED) : NULL;
        if (cut != NULL) {
            text_append_bytes(object, path + 2, (size_t)(cut - (path + 2)));
            found = true;
        }
    }
    text_free(&line);
    return found;
}

/* DESIGN: dsymutil warns and exits with 0 for an object of the debug map
   that it cannot open, so its standard error is read, by check 1 of
   "Answers of 2026-11-08". It goes on to the standard error of antic as
   dsymutil wrote it, and such a warning refuses the build with the object
   named. */
static bool run_dsymutil(const char *const argv[], const char *program)
{
    struct text errors = {0};
    struct text object = {0};
    int status = platform_capture_errors(argv, &errors);
    bool ok = true;

    fputs(text_cstr(&errors), stderr);
    if (status != 0) {
        say_antic("dsymutil failed\n");
        ok = false;
    } else if (dsymutil_unopened(text_cstr(&errors), &object)) {
        say_antic("dsymutil could not open %s, an object of the debug map "
                  "of %s\n",
                  text_cstr(&object), program);
        ok = false;
    }
    text_free(&errors);
    text_free(&object);
    return ok;
}

/* DESIGN: the dSYM holds the lines of the program's own code when the
   entry of the program, anti.rt.main, which is the main of its main
   module, has a file and a line there, by check 2 of "Answers of
   2026-11-08". The debug map of the link gives the symbol and the start
   of the function, and anti_rt_macho_object_line reads the DWARF of the
   dSYM, as the map of the symbols archive and `anti symbols resolve`
   read it. */
static bool dsym_has_lines(const char *linked, const char *program)
{
    struct text link = {0};
    struct text dwarf_path = {0};
    struct text dwarf = {0};
    struct anti_macho_table table;
    struct anti_found found;
    const char *object;
    const char *symbol;
    uint64_t entry;
    uint64_t start;
    bool ok;

    driver_dsym_dwarf(linked, &dwarf_path);
    ok = driver_read_bytes(linked, &link) &&
         driver_read_bytes(text_cstr(&dwarf_path), &dwarf);
    memset(&found, 0, sizeof found);
    if (ok &&
        !(anti_rt_macho_table((const uint8_t *)link.data, link.length, false,
                              0, &table) &&
          anti_rt_macho_symbol(&table, "anti.rt.main", &entry) &&
          anti_rt_macho_debug_map(&table, entry, &object, &symbol, &start) &&
          anti_rt_macho_object_line((const uint8_t *)dwarf.data, dwarf.length,
                                    symbol, entry - start, &found) &&
          found.file != NULL)) {
        say_antic("dsymutil wrote no line table for the code of %s\n",
                  program);
        ok = false;
    }
    text_free(&link);
    text_free(&dwarf_path);
    text_free(&dwarf);
    return ok;
}

/* DESIGN: a release program is the one LTO link with -g, with its debug
   information stripped, and its symbols archive is written from that
   same link, by Q1 of "Answers of 2026-11-07, fourth set". Route (b) of
   the third set linked the program a second time, and that link did not
   give the code of the first on four of the six targets. A strip rewrites
   the symbol table and the debug data alone, so every section the
   program loads keeps the bytes of the link, which the tests
   symbols_same_code_<target> check. ELF drops its DWARF sections with
   llvm-strip --strip-debug, as --strip-debug of ld.lld did for a link
   without -g, and keeps the symbol table. Mach-O keeps its line tables
   in the LTO object that the debug map of the link names, so dsymutil
   gathers them into <linked>.dSYM first, and llvm-strip -S then drops
   the debug map. The debug map names the object against debug_map_root
   of the options, which dsymutil then prepends, by Q2 of the sixth set.
   The build is refused when dsymutil could not open an object or the
   dSYM holds no line of the program, by "Answers of 2026-11-08".
   A COFF link writes its debug information to the PDB, so the
   executable is the program as it stands and nothing runs. */
bool driver_strip_debug(const struct options *o, const char *linked,
                        const char *program)
{
    struct text strip = {0};
    struct text dsymutil = {0};
    struct text bundle = {0};
    enum object_format format = target_info(o->target)->format;
    bool ok = true;

    if (format == FORMAT_COFF) {
        return true;
    }
    if (driver_archive_tool(o, "llvm-strip", &strip) == NULL) {
        return false;
    }
    if (format == FORMAT_MACHO) {
        const char *argv[] = {NULL, NULL, "-o", NULL, NULL, NULL, NULL};
        ok = driver_archive_tool(o, "dsymutil", &dsymutil) != NULL;
        text_appendf(&bundle, "%s" DSYM_SUFFIX, linked);
        argv[0] = text_cstr(&dsymutil);
        argv[1] = linked;
        argv[3] = text_cstr(&bundle);
        if (o->debug_map_root != NULL) {
            argv[4] = "--oso-prepend-path";
            argv[5] = o->debug_map_root;
        }
        ok = ok && run_dsymutil(argv, program) &&
             dsym_has_lines(linked, program);
    }
    if (ok) {
        const char *argv[] = {NULL, NULL, "-o", NULL, NULL, NULL};
        argv[0] = text_cstr(&strip);
        argv[1] = format == FORMAT_MACHO ? "-S" : "--strip-debug";
        argv[3] = program;
        argv[4] = linked;
        ok = run_tool(argv, "llvm-strip");
    }
    text_free(&strip);
    text_free(&dsymutil);
    text_free(&bundle);
    return ok;
}
