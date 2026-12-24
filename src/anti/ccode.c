/* The C code of a project: a run of the user's compiler for each source of
   `[c]` in the manifest, and the objects that the project brings.

   DESIGN: anti runs the compiler that the manifest names and no other. It
   adds no flag that says how to compile, so no `--target`, no `-g`, no `-O2`
   and no sanitizer. What the user reads in anti.toml is what runs.

   DESIGN: for a target of macOS the compiler gets the least version that
   antic writes into the program, in MACOSX_DEPLOYMENT_TARGET of its
   environment. Without it clang takes the version of the machine or of its
   SDK. The program would say that it runs on 11.0 with C code that may not,
   and the linker warns of that for each object. A variable that the user
   has set stays, and `-mmacosx-version-min` and the version of a
   `--target` among the flags win in clang over both. */

#include "ccode.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#include "cache.h"
#include "digest.h"
#include "fault.h"
#include "inputs.h"
#include "platform.h"
#include "say.h"
#include "sha256.h"

/* The directory of the objects of the C sources below that of the objects of
   Anti. No module path holds a `-`, so no object of a module stands in it. */
#define CCODE_DIR "c-files"

/* The suffix of the dep file beside each object. */
#define CCODE_DEPS_SUFFIX ".d"

/* The variable by which a C compiler learns the least macOS that its code
   runs on. */
#define CCODE_MACOS_MIN "MACOSX_DEPLOYMENT_TARGET"

/* The digits of the digest of the path of a source in the name of its
   object. */
enum { CCODE_NAME_DIGITS = 16 };

/* The files of one directory that an include of a file may have named
   instead. lines holds a line of a key for each, and newest is the latest
   time of change among them. */
struct ccode_rivals {
    bool known;
    struct text lines;
    int64_t newest;
};

/* A file that a compile read, with its digest and the state it had then.
   directory is the index of its directory in the list of struct ccode, and
   rivals[i] belongs to the directory i of that list. */
struct ccode_read {
    struct text path;
    struct platform_identity identity;
    char hex[65];
    size_t directory;
    struct ccode_rivals *rivals;
    size_t rival_room;
};

/* A directory in which a compiler looks for a header. user is the number of
   the last source whose compile read a file of it. */
struct ccode_directory {
    struct text path;
    size_t user;
};

/* What the compiles of one build share.

   PERF DECISION: a build with nothing to do takes the digest of every file
   that a source includes, those of the system among them, since any of them
   decides the object. `<stdio.h>` of the macOS sysroot brings 37 more. So
   each file is hashed once in a build, however many sources include it. Its
   state is asked for again at every source, which is one call. The files
   come in nearly the same order for each source, and next is where the
   search starts. A build with 100 sources over four headers of C and nothing
   to do took 0.41 s with a Debug anti, against 0.31 s without them. */
struct ccode {
    const char *manifest_path;
    enum target target;
    const char *obj_dir;
    const struct manifest_c_keys *keys;     /* of `[c]` */
    const struct manifest_c_keys *own;      /* of `[c.<target>]` */
    struct text compiler;       /* the program that runs */
    struct text least;          /* the value of CCODE_MACOS_MIN for a target
                                   of macOS, and empty for another */
    struct text head;           /* what every key starts with */
    struct ccode_read *reads;
    size_t read_count;
    size_t read_room;
    size_t next;
    /* The include directories of the flags, flag_directories of them, and
       then those of the files that the compiles read. */
    struct ccode_directory *directories;
    size_t directory_count;
    size_t directory_room;
    size_t flag_directories;
    size_t source;              /* the number of the source, from 1 */
};

static bool is_host(enum target t)
{
    enum target host;

    return target_host(&host) && host == t;
}

/* The compiler for t, and in table the name of the table it stands in. */
static const char *compiler_of(const struct manifest_c *c, enum target t,
                               struct text *table)
{
    if (c->targets[t].compiler.length > 0) {
        text_appendf(table, "c.%s", target_name(t));
        return text_cstr(&c->targets[t].compiler);
    }
    text_append(table, "c");
    return is_host(t) && c->keys.compiler.length > 0
               ? text_cstr(&c->keys.compiler)
               : NULL;
}

bool ccode_fits(const struct manifest *m, const char *manifest_path,
                enum target t)
{
    const struct manifest_c *c = &m->c;
    struct text table = {0};
    bool compiler = compiler_of(c, t, &table) != NULL;

    text_free(&table);
    if (c->source_count > 0 && !compiler) {
        say_anti("%s: [c] has sources, so a build for %s needs a `compiler` "
                 "in [c.%s]\n", manifest_path, target_name(t),
                 target_name(t));
        return false;
    }
    if (c->keys.object_count > 0 && !is_host(t) &&
        !c->targets[t].objects_given) {
        say_anti("%s: the objects of [c] are those of the host, so a build "
                 "for %s needs `objects` in [c.%s]\n", manifest_path,
                 target_name(t), target_name(t));
        return false;
    }
    return true;
}

/* The end of a line break that a `\` at p continues over, or NULL. */
static const char *continued(const char *p)
{
    if (p[0] != '\\') {
        return NULL;
    }
    if (p[1] == '\n') {
        return p + 2;
    }
    return p[1] == '\r' && p[2] == '\n' ? p + 3 : NULL;
}

bool ccode_dependencies(const char *text, struct files_list *out)
{
    const char *p = text;
    struct text word = {0};
    size_t before = out->count;
    bool target = true;         /* before the colon of a rule */

    while (*p != '\0') {
        bool colon;
        if (continued(p) != NULL) {
            p = continued(p);
            continue;
        }
        if (*p == '\n') {
            target = true;
            p++;
            continue;
        }
        if (*p == ' ' || *p == '\t' || *p == '\r') {
            p++;
            continue;
        }
        /* Both compilers write a space and a `#` of a name with a `\`
           before it, and a `$` twice. Any other `\` is a separator of
           Windows. */
        word.length = 0;
        while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' &&
               *p != '\n' && continued(p) == NULL) {
            if ((p[0] == '\\' && (p[1] == ' ' || p[1] == '#')) ||
                (p[0] == '$' && p[1] == '$')) {
                p++;
            }
            text_append_bytes(&word, p, 1);
            p++;
        }
        colon = target && word.data[word.length - 1] == ':';
        if (colon) {
            target = false;
        } else if (!target) {
            if (out->count == out->capacity) {
                out->items = files_grow(out->items, &out->capacity,
                                        sizeof *out->items);
            }
            text_append(&out->items[out->count++], text_cstr(&word));
        }
    }
    text_free(&word);
    return out->count > before;
}

/* The entry of path among the files read so far, or NULL. */
static struct ccode_read *read_before(struct ccode *c, const char *path)
{
    size_t i;

    for (i = 0; i < c->read_count; i++) {
        size_t at = (c->next + i) % c->read_count;
        if (strcmp(text_cstr(&c->reads[at].path), path) == 0) {
            c->next = at + 1;
            return &c->reads[at];
        }
    }
    return NULL;
}

/* The index of the directory at path, whose length is given. */
static size_t directory_of(struct ccode *c, const char *path, size_t length)
{
    struct ccode_directory *one;
    size_t i;

    for (i = 0; i < c->directory_count; i++) {
        const struct text *known = &c->directories[i].path;
        if (known->length == length &&
            (length == 0 || memcmp(known->data, path, length) == 0)) {
            return i;
        }
    }
    if (c->directory_count == c->directory_room) {
        c->directories = files_grow(c->directories, &c->directory_room,
                                    sizeof *c->directories);
    }
    one = &c->directories[c->directory_count];
    memset(one, 0, sizeof *one);
    text_append_bytes(&one->path, path, length);
    return c->directory_count++;
}

/* Whether flag starts with name. value then takes what follows it. */
static bool starts_with(const char *flag, const char *name,
                        const char **value)
{
    size_t length = strlen(name);

    *value = flag + length;
    return strncmp(flag, name, length) == 0;
}

/* The include directories of the flags. Each name stands in the same flag as
   its directory or before it.

   DESIGN: a name may itself be the value of an option before it, and so may
   the word that hands the next flag on, as in `-I -Xlinker -Iinc`. anti keeps
   no list of the options that take a value, so it reads every flag as a name
   of its own and as the value of the one before it. A directory too many
   compiles once too often at most.

   DESIGN: the list is that of clang 23, whose flags hold those of gcc for C.
   What stays unseen is `-F` and its forms for a framework, a directory that
   starts from a sysroot, `-ivfsoverlay`, the modules of `-fmodules`, a
   precompiled header and the file of `--config`. */
static void flag_directories(struct ccode *c,
                             const struct manifest_c_keys *flags)
{
    enum use { DIRECTORY, PREFIX, PREFIXED };
    /* A name that starts with another one comes first. */
    static const struct {
        const char *name;
        enum use use;
    } names[] = {
        {"-iquote", DIRECTORY},
        {"-isystem", DIRECTORY},
        {"-idirafter", DIRECTORY},
        {"-iwithsysroot", DIRECTORY},
        {"-internal-isystem", DIRECTORY},
        {"-internal-externc-isystem", DIRECTORY},
        {"-c-isystem", DIRECTORY},
        {"--embed-dir=", DIRECTORY},
        {"--embed-dir", DIRECTORY},
        {"--include-directory-after=", DIRECTORY},
        {"--include-directory-after", DIRECTORY},
        {"--include-directory=", DIRECTORY},
        {"--include-directory", DIRECTORY},
        {"-iprefix", PREFIX},
        {"--include-prefix=", PREFIX},
        {"--include-prefix", PREFIX},
        {"-iwithprefixbefore", PREFIXED},
        {"-iwithprefix", PREFIXED},
        {"--include-with-prefix-before=", PREFIXED},
        {"--include-with-prefix-before", PREFIXED},
        {"--include-with-prefix-after=", PREFIXED},
        {"--include-with-prefix-after", PREFIXED},
        {"--include-with-prefix=", PREFIXED},
        {"--include-with-prefix", PREFIXED},
        {"-I", DIRECTORY}};
    /* The compiler looks for the file of these in its own directory first. */
    static const char *const files[] = {"-include", "-imacros", "--include",
                                        "--imacros"};
    struct files_list words = {0};
    struct text prefix = {0};
    size_t i;
    size_t j;

    for (i = 0; i < flags->flag_count; i++) {
        manifest_c_words(&flags->flags[i], &words);
    }
    for (i = 0; i < words.count; i++) {
        const char *flag = text_cstr(&words.items[i]);
        const char *value;
        for (j = 0; j < sizeof files / sizeof *files; j++) {
            if (starts_with(flag, files[j], &value)) {
                directory_of(c, "", 0);
            }
        }
        for (j = 0; j < sizeof names / sizeof *names; j++) {
            if (!starts_with(flag, names[j].name, &value)) {
                continue;
            }
            if (*value == '\0' && i + 1 < words.count) {
                value = text_cstr(&words.items[i + 1]);
            }
            if (names[j].use == DIRECTORY) {
                directory_of(c, value, strlen(value));
            } else if (names[j].use == PREFIX) {
                prefix.length = 0;
                text_append(&prefix, value);
            } else {
                struct text whole = {0};
                text_appendf(&whole, "%s%s", text_cstr(&prefix), value);
                directory_of(c, text_cstr(&whole), whole.length);
                text_free(&whole);
            }
            break;
        }
    }
    files_list_free(&words);
    text_free(&prefix);
    c->flag_directories = c->directory_count;
}

static bool is_separator(char byte)
{
    return byte == '/' || byte == platform_separator();
}

/* The rivals of c->reads[at] in the directory i.

   DESIGN: a compile takes the first header that has the name of an include.
   A new file in a directory that comes earlier would take the place of the
   one in the dep file, and no byte of the files there changes. So the key
   also names every file that an include could have meant instead. The dep
   file gives the path of a header and not the name in the include, but that
   name is an end of the path, after a separator. Each end is therefore tried
   in each include directory of the flags and in each directory of a file of
   the same compile, for a header in quotes. The order of the directories is
   that of the compiler and not known here. A file in a later one so compiles
   once too often, and none in an earlier one goes unseen.

   PERF DECISION: the answer for a file and a directory is kept for the
   build, since most sources read the same headers. A kept answer that has
   grown old stores a key that no longer holds, and the next build compiles
   again. A build with 100 sources over four headers of C, two flags `-I`
   and nothing to do took 0.26 s with a Debug anti, against 0.20 s without
   the rivals. */
static const struct ccode_rivals *rivals_of(struct ccode *c, size_t at,
                                            size_t i)
{
    struct ccode_read *one = &c->reads[at];
    const struct text *directory = &c->directories[i].path;
    const char *path = text_cstr(&one->path);
    struct ccode_rivals *rivals;
    struct text file = {0};
    const char *p;

    while (one->rival_room <= i) {
        size_t before = one->rival_room;
        one->rivals = files_grow(one->rivals, &one->rival_room,
                                 sizeof *one->rivals);
        memset(one->rivals + before, 0,
               (one->rival_room - before) * sizeof *one->rivals);
    }
    rivals = &one->rivals[i];
    if (rivals->known) {
        return rivals;
    }
    rivals->known = true;
    text_append_bytes(&file, directory->data, directory->length);
    if (file.length > 0 && !is_separator(file.data[file.length - 1])) {
        text_append(&file, "/");
    }
    for (p = path; *p != '\0'; p++) {
        struct platform_identity id;
        size_t start = file.length;
        if (is_separator(*p) || (p > path && !is_separator(p[-1]))) {
            continue;
        }
        text_append(&file, p);
        if (strcmp(text_cstr(&file), path) != 0 &&
            platform_identity(text_cstr(&file), &id)) {
            text_appendf(&rivals->lines, "beside %s\n", text_cstr(&file));
            if (id.changed > rivals->newest) {
                rivals->newest = id.changed;
            }
        }
        file.length = start;
        file.data[start] = '\0';
    }
    text_free(&file);
    return rivals;
}

/* The digest of the file at path in hex. since is the state of a file that
   was written right before a compile, and NULL for a check. After a compile
   the file has to be the one the compiler read, and *settled goes false when
   it may be another. Returns false when the file cannot be read. */
static bool read_digest(struct ccode *c, const char *path,
                        const struct platform_identity *since, bool *settled,
                        size_t *at, char hex[65])
{
    struct platform_identity now;
    struct platform_identity after;
    struct ccode_read *one;

    if (!platform_identity(path, &now)) {
        return false;
    }
    if (since != NULL && now.changed >= since->changed) {
        *settled = false;
    }
    one = read_before(c, path);
    if (one != NULL && platform_same_identity(&one->identity, &now)) {
        memcpy(hex, one->hex, sizeof one->hex);
        *at = (size_t)(one - c->reads);
        return true;
    }
    if (!sha256_file(path, hex)) {
        return false;
    }
    if (one != NULL || !platform_identity(path, &after) ||
        !platform_same_identity(&now, &after)) {
        *settled = false;
    }
    if (one == NULL) {
        const char *cut = platform_last_separator(path);
        if (c->read_count == c->read_room) {
            c->reads = files_grow(c->reads, &c->read_room, sizeof *c->reads);
        }
        one = &c->reads[c->read_count++];
        memset(one, 0, sizeof *one);
        text_append(&one->path, path);
        one->directory = directory_of(
            c, path, cut == NULL ? 0 : (size_t)(cut - path) + (cut == path));
    }
    one->identity = now;
    memcpy(one->hex, hex, sizeof one->hex);
    *at = (size_t)(one - c->reads);
    return true;
}

/* Append to key the rivals of the files of one compile, which stand in
   reads, count of them. */
static void rivals_key(struct ccode *c, const size_t *reads, size_t count,
                       const struct platform_identity *since, bool *settled,
                       struct text *key)
{
    size_t *used = files_array(c->directory_count + 1, sizeof *used);
    size_t used_count = c->flag_directories;
    size_t i;
    size_t j;

    c->source++;
    for (i = 0; i < used_count; i++) {
        used[i] = i;
        c->directories[i].user = c->source;
    }
    for (i = 0; i < count; i++) {
        size_t directory = c->reads[reads[i]].directory;
        if (c->directories[directory].user != c->source) {
            c->directories[directory].user = c->source;
            used[used_count++] = directory;
        }
    }
    for (i = 0; i < count; i++) {
        for (j = 0; j < used_count; j++) {
            const struct ccode_rivals *rivals =
                rivals_of(c, reads[i], used[j]);
            if (rivals->lines.length == 0) {
                continue;
            }
            text_append(key, text_cstr(&rivals->lines));
            if (since != NULL && rivals->newest >= since->changed) {
                *settled = false;
            }
        }
    }
    free(used);
}

/* Append to key a line for every file that the dep file at deps names, and
   the rivals of each. bytes takes its text. Returns false when it or a file
   of it cannot be read, and the source is then compiled again. unread then
   takes the name of that file and stays empty for the dep file itself. */
static bool reads_key(struct ccode *c, const char *deps,
                      const struct platform_identity *since, bool *settled,
                      struct text *bytes, struct text *key,
                      struct text *unread)
{
    struct files_list files = {0};
    size_t *reads;
    size_t i;
    bool ok = files_read(deps, bytes) &&
              ccode_dependencies(text_cstr(bytes), &files);

    reads = files_array(files.count + 1, sizeof *reads);
    for (i = 0; ok && i < files.count; i++) {
        char hex[65];
        ok = read_digest(c, text_cstr(&files.items[i]), since, settled,
                         &reads[i], hex);
        if (!ok) {
            text_append(unread, text_cstr(&files.items[i]));
        } else {
            text_appendf(key, "read %s %s\n", text_cstr(&files.items[i]),
                         hex);
        }
    }
    if (ok) {
        rivals_key(c, reads, files.count, since, settled, key);
    }
    free(reads);
    files_list_free(&files);
    return ok;
}

/* The flags for the target of c. */
static const struct manifest_c_keys *flags_of(const struct ccode *c)
{
    return c->own->flags_given ? c->own : c->keys;
}

/* The value of CCODE_MACOS_MIN for the compiler: that of the user, or the
   least version of the program. */
static void least_macos(struct ccode *c)
{
    const char *given = platform_getenv(CCODE_MACOS_MIN);

    if (given != NULL) {
        text_append(&c->least, given);
    } else {
        text_appendf(&c->least, "%d.%d", MACOS_MIN_MAJOR, MACOS_MIN_MINOR);
    }
}

/* Find the compiler, and start the key of every object with it, the flags
   and the least macOS.

   DESIGN: the path of the compiler and the state of its file, its size, its
   time of change and its identity, stand for the compiler. A digest would
   read the whole program at every build, 150 MB for the pinned clang, and
   its answer to `--version` would start it. The state costs one call. A new
   release of a compiler is another file. A wrapper that keeps its file while
   the compiler behind it changes, as `/usr/bin/clang` of macOS does, goes
   unseen where the headers stay as well, and a user removes the build
   directory then. */
static bool compiler_find(struct ccode *c, const struct manifest_c *m)
{
    struct platform_identity id;
    struct text table = {0};
    const struct manifest_c_keys *flags = flags_of(c);
    const char *name = compiler_of(m, c->target, &table);
    size_t i;
    bool ok = name != NULL && platform_find_program(name, &c->compiler) &&
              platform_identity(text_cstr(&c->compiler), &id);

    if (!ok) {
        say_anti("%s: `compiler` of [%s] names `%s`, which is no program "
                 "that runs\n", c->manifest_path, text_cstr(&table),
                 name != NULL ? name : "");
        text_free(&table);
        return false;
    }
    text_free(&table);
    text_appendf(&c->head, "compiler %s %" PRIu64 " %" PRId64 " %" PRIu64
                 " %" PRIu64 "\n", text_cstr(&c->compiler), id.size,
                 id.changed, id.device, id.file);
    for (i = 0; i < flags->flag_count; i++) {
        text_appendf(&c->head, "flag %s\n", text_cstr(&flags->flags[i]));
    }
    flag_directories(c, flags);
    if (target_info(c->target)->os == OS_MACOS) {
        least_macos(c);
        text_appendf(&c->head, "least %s\n", text_cstr(&c->least));
    }
    return true;
}

/* The path of the object of source without its suffix.

   DESIGN: the name holds the last part of the path of the source and a part
   of the digest of the whole path. Two `util.c` in two directories then get
   two objects, a path with `..` or one that starts at the root stays below
   the directory of the build, and each member of a static library has a name
   of its own. */
static bool object_base(const struct ccode *c, const char *source,
                        struct text *out)
{
    struct anti_sha256 digest;
    struct text stem = {0};
    char hex[65];
    bool ok;

    anti_rt_sha256_init(&digest);
    anti_rt_sha256_update(&digest, source, strlen(source));
    anti_rt_sha256_hex(&digest, hex);
    text_append(&stem, files_base_name(source));
    files_cut_suffix(&stem, ".c");
    text_appendf(out, "%s/" CCODE_DIR, c->obj_dir);
    ok = files_make_dirs_or_say(text_cstr(out));
    text_appendf(out, "/%s-%.*s", text_cstr(&stem), CCODE_NAME_DIGITS, hex);
    text_free(&stem);
    return ok;
}

/* Run the compiler on source. The files are named in the directory of the
   project, where anti runs. A source that starts with a `-` would be a flag,
   and one that starts with an `@` a file of flags, so each gets a `./`. */
static bool compiler_run(const struct ccode *c, const char *source,
                         const char *object, const char *deps)
{
    const struct manifest_c_keys *flags = flags_of(c);
    const char **argv = files_array(flags->flag_count + 10, sizeof *argv);
    struct text named = {0};
    size_t count = 0;
    size_t i;
    bool ok;

    text_appendf(&named, "%s%s",
                 source[0] == '-' || source[0] == '@' ? "./" : "", source);
    argv[count++] = text_cstr(&c->compiler);
    for (i = 0; i < flags->flag_count; i++) {
        argv[count++] = text_cstr(&flags->flags[i]);
    }
    argv[count++] = "-MD";
    argv[count++] = "-MF";
    argv[count++] = deps;
    argv[count++] = "-c";
    argv[count++] = text_cstr(&named);
    argv[count++] = "-o";
    argv[count++] = object;
    ok = (target_info(c->target)->os == OS_MACOS
              ? platform_run_with(argv, CCODE_MACOS_MIN, text_cstr(&c->least))
              : platform_run(argv)) == 0;
    free((void *)argv);
    text_free(&named);
    if (!ok) {
        say_anti("the C compiler failed on %s\n", source);
    } else if (!files_exists(object)) {
        say_anti("the C compiler %s ended well on %s and wrote no object\n",
                 text_cstr(&c->compiler), source);
        ok = false;
    }
    return ok;
}

/* Compile source to the object at place, whose dep file stands at deps, and
   store the key that starts with head. base is the place without its suffix,
   and in holds the source.

   DESIGN: the compiler writes in place, so it writes into a directory of
   this process, and each file then takes its place as a whole, by T1347 of
   docs/audit/tests-findings.md. A file that the compiler writes beside its
   output of its own accord, as `.dwo` of `-gsplit-dwarf`, goes with that
   directory.

   DESIGN: which headers a source includes is known after its compile, so
   none has a digest from before it, as T1349 of docs/audit/tests-findings.md
   asks of an input. A file that is written into the directory first gives
   the time of the file system instead. A header with a later time of change
   may not be the one the compiler read. The object is then linked and gets
   no key, so the next build compiles it again. A header that another file
   with an older time replaces during the compile goes unseen, unless a
   source of the same build read it before.

   An object also gets no key when the compiler left no dep file that names
   files that are there. That happens at every build, so a line says it. */
static bool source_compile(struct ccode *c, const char *source,
                           const char *base, const char *place, const char *deps,
                           const struct text *head, struct inputs *in,
                           char hex[65])
{
    static const char word[] = "The compile started.\n";
    struct platform_identity since;
    struct anti_sha256 digest;
    struct text dir = {0};
    struct text object = {0};
    struct text written = {0};
    struct text started = {0};
    struct text bytes = {0};
    struct text key = {0};
    struct text rules = {0};
    struct text unread = {0};
    bool settled;
    bool keyed;
    bool ok = false;

    cache_drop(place);
    files_drop_links(place);
    files_remove_new_dirs(base);
    files_new_name(base, &dir);
    text_appendf(&object, "%s/%s", text_cstr(&dir), files_base_name(place));
    text_appendf(&written, "%s/%s", text_cstr(&dir), files_base_name(deps));
    text_appendf(&started, "%s/started", text_cstr(&dir));
    text_append(&bytes, word);
    if (!files_make_dirs_or_say(text_cstr(&dir)) ||
        !files_replace_or_say(text_cstr(&started), &bytes)) {
        goto done;
    }
    settled = platform_identity(text_cstr(&started), &since);
    if (!compiler_run(c, source, text_cstr(&object), text_cstr(&written))) {
        goto done;
    }
    bytes.length = 0;
    if (!files_read_reported(text_cstr(&object), &bytes) ||
        !files_replace_or_say(place, &bytes)) {
        goto done;
    }
    text_append(&key, text_cstr(head));
    keyed = reads_key(c, text_cstr(&written), settled ? &since : NULL,
                      &settled, &rules, &key, &unread);
    if (!keyed && unread.length > 0) {
        say_anti("%s is compiled at every build: its dep file names `%s`, "
                 "which anti cannot read\n", source, text_cstr(&unread));
    } else if (!keyed) {
        say_anti("%s is compiled at every build: the C compiler wrote no dep "
                 "file that anti can read\n", source);
    }
    if (keyed && settled) {
        ok = files_replace_or_say(deps, &rules) &&
             cache_store_output(place, &key, &bytes, in, hex);
    } else {
        anti_rt_sha256_init(&digest);
        anti_rt_sha256_update(&digest, bytes.data, bytes.length);
        anti_rt_sha256_hex(&digest, hex);
        ok = inputs_unchanged(in);
    }
done:
    files_remove_tree(text_cstr(&dir));
    text_free(&dir);
    text_free(&object);
    text_free(&written);
    text_free(&started);
    text_free(&bytes);
    text_free(&key);
    text_free(&rules);
    text_free(&unread);
    return ok;
}

/* Give the object of one source, compiled where the one that stands has
   another key. */
static bool source_object(struct ccode *c, const char *source,
                          struct text *out, char hex[65])
{
    struct inputs in = {0};
    struct text base = {0};
    struct text deps = {0};
    struct text head = {0};
    struct text key = {0};
    struct text rules = {0};
    struct text unread = {0};
    char digest[65];
    bool settled = true;
    bool ok = false;

    if (!inputs_digest(&in, INPUT_USER, source, digest)) {
        say_anti("cannot read %s\n", source);
        goto done;
    }
    if (!object_base(c, source, &base)) {
        goto done;
    }
    text_appendf(out, "%s%s", text_cstr(&base),
                 target_info(c->target)->object_suffix);
    text_appendf(&deps, "%s" CCODE_DEPS_SUFFIX, text_cstr(&base));
    text_appendf(&head, "source %s %s\n%s", source, digest,
                 text_cstr(&c->head));
    text_append(&key, text_cstr(&head));
    ok = (reads_key(c, text_cstr(&deps), NULL, &settled, &rules, &key,
                    &unread) &&
          cache_holds_output(text_cstr(out), &key, hex)) ||
         source_compile(c, source, text_cstr(&base), text_cstr(out),
                        text_cstr(&deps), &head, &in, hex);
done:
    inputs_free(&in);
    text_free(&base);
    text_free(&deps);
    text_free(&head);
    text_free(&key);
    text_free(&rules);
    text_free(&unread);
    return ok;
}

/* Whether the file at path is a thin archive, which holds the paths of its
   objects and not the objects. */
static bool is_thin(const char *path)
{
    static const char magic[] = "!<thin>\n";
    char start[sizeof magic - 1];
    FILE *f = platform_open(path, false);
    bool thin;

    if (f == NULL) {
        return false;
    }
    thin = fread(start, 1, sizeof start, f) == sizeof start &&
           memcmp(start, magic, sizeof start) == 0;
    ANTI_FCLOSE(f);
    return thin;
}

/* Give an object or an archive of the manifest by its absolute path, through
   its links, since the link of the program takes a second name of it. A thin
   archive names its objects from its own directory, so the second name finds
   none, and a change of one of them changes no byte of the archive. */
static bool given_object(const struct ccode *c, const char *path,
                         struct text *out, char hex[65])
{
    if (platform_absolute_path(path, out) && sha256_file(text_cstr(out), hex)) {
        if (!is_thin(text_cstr(out))) {
            return true;
        }
        say_anti("%s: `%s` of [c] is a thin archive, which holds no object "
                 "itself. Make it without the `T` of ar\n", c->manifest_path,
                 path);
        return false;
    }
    say_anti("%s: cannot read `%s`, an object of [c]\n", c->manifest_path,
             path);
    return false;
}

bool ccode_build(const struct manifest *m, const char *manifest_path,
                 enum target t, const char *obj_dir, struct ccode_objects *out)
{
    struct ccode c;
    const struct manifest_c_keys *given;
    size_t i;
    bool ok = true;

    memset(&c, 0, sizeof c);
    memset(out, 0, sizeof *out);
    c.manifest_path = manifest_path;
    c.target = t;
    c.obj_dir = obj_dir;
    c.keys = &m->c.keys;
    c.own = &m->c.targets[t];
    given = c.own->objects_given ? c.own : c.keys;
    out->count = m->c.source_count + given->object_count;
    out->paths = files_array(out->count + 1, sizeof *out->paths);
    out->digests = files_array(out->count + 1, sizeof *out->digests);
    for (i = 0; ok && i < given->object_count; i++) {
        size_t at = m->c.source_count + i;
        ok = given_object(&c, text_cstr(&given->objects[i]), &out->paths[at],
                          out->digests[at].hex);
    }
    if (ok && m->c.source_count > 0) {
        ok = compiler_find(&c, &m->c);
    }
    for (i = 0; ok && i < m->c.source_count; i++) {
        ok = source_object(&c, text_cstr(&m->c.sources[i]), &out->paths[i],
                           out->digests[i].hex);
    }
    for (i = 0; i < c.read_count; i++) {
        size_t j;
        for (j = 0; j < c.reads[i].rival_room; j++) {
            text_free(&c.reads[i].rivals[j].lines);
        }
        free(c.reads[i].rivals);
        text_free(&c.reads[i].path);
    }
    for (i = 0; i < c.directory_count; i++) {
        text_free(&c.directories[i].path);
    }
    free(c.directories);
    free(c.reads);
    text_free(&c.compiler);
    text_free(&c.least);
    text_free(&c.head);
    return ok;
}

void ccode_free(struct ccode_objects *o)
{
    size_t i;

    for (i = 0; i < o->count; i++) {
        text_free(&o->paths[i]);
    }
    free(o->paths);
    free(o->digests);
    memset(o, 0, sizeof *o);
}
