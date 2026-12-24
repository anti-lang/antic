/* A library for C: the llvm-ar command, the object of the package header
   copy, and the header, the archive or the shared library each build
   writes. */

#include "driver_parts.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "llvm_emit.h"
#include "platform.h"
#include "say.h"

#define EXPORTED_SUFFIX ".exported"
#define DEF_SUFFIX ".def"

static bool run_command(const struct link_command *c, const char *what)
{
    if (platform_run(c->argv) != 0) {
        say_antic("%s failed\n", what);
        return false;
    }
    return true;
}

/* Compile text, the LLVM IR of an object that antic writes beside the
   library object, at <path>.o with opt and llc, and make path that
   object. */
static bool compile_member(const struct options *o, const struct text *text,
                           struct text *path)
{
    struct text obj_path = {0};
    bool ok;

    text_appendf(&obj_path, "%s%s", text_cstr(path),
                 target_info(o->target)->object_suffix);
    ok = driver_compile_llvm(o, text, text_cstr(path), text_cstr(&obj_path));
    text_free(path);
    text_append(path, text_cstr(&obj_path));
    text_free(&obj_path);
    return ok;
}

/* Compile the object of the package header copy at <path>.o with llc,
   and make path that object. */
static bool assemble_package(const struct options *o, const struct text *bytes,
                             struct text *path)
{
    struct text source = {0};
    bool ok;

    llvm_emit_package(&source, o->target, bytes->data, bytes->length);
    ok = compile_member(o, &source, path);
    text_free(&source);
    return ok;
}

/* Append the n bytes of name and a line feed to the lines of out, unless
   a line of out holds name already. */
static void add_line_once(struct text *out, const char *name, size_t n)
{
    const char *p = text_cstr(out);

    while (*p != '\0') {
        size_t m = strcspn(p, "\n");
        if (m == n && memcmp(p, name, n) == 0) {
            return;
        }
        p += m + (p[m] == '\n');
    }
    text_appendf(out, "%.*s\n", (int)n, name);
}

/* DESIGN: a framework is a library of the system, which no archive holds,
   so the line of a static library names each framework of --framework and
   of the library files, once and in that order, as the link of a program
   takes them. The line named those of anti.raylib alone, T446 of
   docs/audit/tests-findings.md. */
/* The frameworks of the line of a static library, one per line. */
static void line_frameworks(const struct options *o,
                            const struct extras *extras, struct text *out)
{
    const char *p = text_cstr(&extras->frameworks);
    size_t i;

    for (i = 0; i < o->framework_count; i++) {
        add_line_once(out, o->frameworks[i], strlen(o->frameworks[i]));
    }
    while (*p != '\0') {
        size_t n = strcspn(p, "\n");
        add_line_once(out, p, n);
        p += n + (p[n] == '\n');
    }
}

/* Write the static archive at path from object, the copy of the package
   header and the objects and archives of o, and print the line that links a C program with it. */
static bool build_static(const struct options *o, const char *object,
                         const struct extras *extras, const char *dir,
                         const char *path)
{
    struct text package = {0};
    struct text found_ar = {0};
    const char **members = alloc_zeroed(alloc_sum(o->object_count, 2),
                                        sizeof *members);
    struct link_command c;
    const char *llvm_ar;
    bool ok;

    text_appendf(&package, "%s%s%s", dir, text_cstr(&extras->name),
                 LIBRARY_PACKAGE_SUFFIX);
    llvm_ar = o->llvm_ar != NULL ? o->llvm_ar
                                 : driver_archive_tool(o, "llvm-ar", &found_ar);
    /* A static library of a bundled module below the default level is
       refused as a shared library is, T447 of
       docs/audit/tests-findings.md: its line would name the native
       libraries of the default level. */
    ok = driver_natives_fit(o, extras) && llvm_ar != NULL &&
         assemble_package(o, &extras->package, &package);
    if (ok) {
        members[0] = object;
        members[1] = text_cstr(&package);
        /* memcpy takes no null pointer, even for no bytes. */
        if (o->object_count > 0) {
            memcpy(members + 2, o->objects, o->object_count * sizeof *members);
        }
        platform_remove(path);
        link_archive_command(&c, o->target, llvm_ar, path, members,
                             o->object_count + 2);
        ok = run_command(&c, "llvm-ar");
        link_command_free(&c);
    }
    if (ok) {
        struct text line = {0};
        struct text frameworks = {0};
        line_frameworks(o, extras, &frameworks);
        link_line(&line, o->target,
                  o->line_library != NULL ? o->line_library : path,
                  o->runtime, o->cpu,
                  extras->regex, o->memory_checks);
        /* raylib calls no function of the runtime, so its libraries
           follow the line, by "Static library" of
           docs/libraries-for-c.md. */
        if (extras->raylib) {
            link_line_raylib(&line, o->target, o->runtime,
                             text_cstr(&frameworks));
        } else {
            link_line_frameworks(&line, o->target, text_cstr(&frameworks));
        }
        printf("%s\n", text_cstr(&line));
        text_free(&line);
        text_free(&frameworks);
    }
    free((void *)members);
    text_free(&package);
    text_free(&found_ar);
    return ok;
}

/* Append one line per export function of extras, the name after
   prefix. */
static void append_exports(struct text *out, const struct extras *extras,
                           const char *prefix)
{
    const char *p = text_cstr(&extras->exports);

    while (*p != '\0') {
        size_t n = strcspn(p, "\n");
        text_appendf(out, "%s%.*s\n", prefix, (int)n, p);
        p += n + (p[n] == '\n');
    }
}

/* DESIGN: the exported surface of a shared library for C is the export
   functions and anti_licenses. Windows takes it as a .def file and macOS
   as an -exported_symbols_list. Linux takes --exclude-libs, because the
   runtime is an archive. */

/* Write the file of the exported surface of a shared library in dir, at
   exported on macOS and at def on Windows, and name it in s. */
static bool write_exports(const struct options *o, const struct extras *extras,
                          const char *dir, struct shared_options *s,
                          struct text *exported, struct text *def)
{
    enum target_os os = target_info(o->target)->os;
    const char *name = text_cstr(&extras->name);
    struct text content = {0};
    bool ok = true;

    if (os == OS_MACOS) {
        text_appendf(exported, "%s%s%s", dir, name, EXPORTED_SUFFIX);
        append_exports(&content, extras, "_");
        text_append(&content, "_anti_licenses\n");
        ok = driver_write_file(text_cstr(exported), &content);
        s->exported_file = text_cstr(exported);
    } else if (os == OS_WINDOWS) {
        text_appendf(def, "%s%s%s", dir, name, DEF_SUFFIX);
        text_appendf(&content, "LIBRARY %s\nEXPORTS\n", name);
        append_exports(&content, extras, "    ");
        text_append(&content, "    anti_licenses DATA\n");
        ok = driver_write_file(text_cstr(def), &content);
        s->def_file = text_cstr(def);
    }
    text_free(&content);
    return ok;
}

/* Link the shared library at path from object, in dir. */
static bool build_shared(const struct options *o, const char *object,
                         const struct extras *extras, const char *dir,
                         const char *path)
{
    struct link_inputs in;
    struct link_command c;
    struct shared_options s = {NULL, NULL};
    struct link_facts facts;
    struct windows_link w;
    struct text def = {0};
    struct text exported = {0};
    struct native_inputs natives;
    const char **extra = NULL;
    size_t extra_count = 0;
    bool ok;

    /* A library for C links the native libraries as a program does. */
    ok = driver_native_inputs(o, extras, &natives, &extra, &extra_count);
    memset(&in, 0, sizeof in);
    memset(&facts, 0, sizeof facts);
    ok = ok && driver_link_inputs_of(o, extras, object, path, &in, &facts);
    in.extra = extra;
    in.extra_count = extra_count;
    ok = ok && write_exports(o, extras, dir, &s, &exported, &def);
    memset(&w, 0, sizeof w);
    ok = ok && (target_info(o->target)->os != OS_WINDOWS ||
                driver_windows_link_paths(&w, &in, &s.def_file));
    if (ok) {
        link_shared_command(&c, o->target, &in, &s);
        ok = driver_run_link(&w, &c);
        link_command_free(&c);
    }
    driver_windows_link_free(&w);
    driver_link_facts_free(&facts);
    text_free(&def);
    text_free(&exported);
    free(extra);
    driver_native_free(&natives);
    return ok;
}

/* Write a library for C from object: its header, and the static archive
   with the copy of the package header, or the shared library. A static
   library prints the line that links a C program with it. */
bool driver_build_c_library(const struct options *o, const char *object,
                            const char *base, const struct extras *extras)
{
    const struct target_info *info = target_info(o->target);
    const char *name = text_cstr(&extras->name);
    struct text dir = {0};
    struct text path = {0};
    struct text header = {0};
    bool ok;

    text_append_bytes(&dir, base, (size_t)(platform_file_name(base) - base));
    if (o->output != NULL) {
        text_append(&path, o->output);
    } else if (o->lib == LIB_STATIC) {
        text_appendf(&path, info->format == FORMAT_COFF ? "%s%s.lib"
                                                        : "%slib%s.a",
                     text_cstr(&dir), name);
    } else {
        text_appendf(&path,
                     info->os == OS_WINDOWS ? "%s%s.dll"
                     : info->os == OS_MACOS ? "%slib%s.dylib"
                                            : "%slib%s.so",
                     text_cstr(&dir), name);
    }
    text_appendf(&header, "%s%s%s", text_cstr(&dir), name, HEADER_SUFFIX);
    ok = driver_write_file(text_cstr(&header), &extras->header);
    if (ok && o->lib == LIB_STATIC) {
        ok = build_static(o, object, extras, text_cstr(&dir),
                          text_cstr(&path));
    } else if (ok) {
        ok = build_shared(o, object, extras, text_cstr(&dir),
                          text_cstr(&path));
    }
    text_free(&dir);
    text_free(&path);
    text_free(&header);
    return ok;
}
