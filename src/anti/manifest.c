/* The reader of `anti.toml`: the package, the layout, the targets, the
   repositories, the dependencies and the C code, with the grammar of a name, a version and
   a digest that the manifest, the lock file and an index share.

   DESIGN: the tool reads the manifest with the TOML reader of toml.c, the
   one the lock file and an index are read with. */

#include "manifest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "files.h"
#include "platform.h"
#include "say.h"
#include "text.h"
#include "toml.h"

bool manifest_name_valid(const char *name)
{
    const char *p = name;

    for (;;) {
        if (!((*p >= 'a' && *p <= 'z') || *p == '_')) {
            return false;
        }
        while ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') ||
               *p == '_') {
            p++;
        }
        if (*p == '\0') {
            return true;
        }
        if (*p != '.') {
            return false;
        }
        p++;
    }
}

/* [provisional] DESIGN: a program takes the name of the project
   directory or of `program` only where that name is a file name on all
   six targets. The bytes are the portable file name set of POSIX. A first
   `-` reads as an option and a first `.` hides the file, and Windows drops
   a last `.` and refuses the names of its devices, also before a suffix.
   "The build command" in docs/decisions.md holds the entry. */
bool manifest_file_name_valid(const char *name)
{
    static const char *const devices[] = {
        "con", "prn", "aux", "nul",
        "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
        "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9",
    };
    size_t length = strlen(name);
    size_t stem = strcspn(name, ".");
    size_t i;

    if (length == 0 || name[0] == '.' || name[0] == '-' ||
        name[length - 1] == '.') {
        return false;
    }
    for (i = 0; i < length; i++) {
        char c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-')) {
            return false;
        }
    }
    for (i = 0; i < sizeof devices / sizeof devices[0]; i++) {
        size_t j;
        if (strlen(devices[i]) != stem) {
            continue;
        }
        for (j = 0; j < stem; j++) {
            char c = name[j];
            if (c >= 'A' && c <= 'Z') {
                c = (char)(c - 'A' + 'a');
            }
            if (c != devices[i][j]) {
                break;
            }
        }
        if (j == stem) {
            return false;
        }
    }
    return true;
}

bool manifest_digest_valid(const char *digest)
{
    size_t i;

    for (i = 0; i < 64; i++) {
        if (!((digest[i] >= '0' && digest[i] <= '9') ||
              (digest[i] >= 'a' && digest[i] <= 'f'))) {
            return false;
        }
    }
    return digest[64] == '\0';
}

bool manifest_version_valid(const char *version)
{
    const char *p = version;
    int parts = 0;

    for (;;) {
        size_t digits = 0;
        while (p[digits] >= '0' && p[digits] <= '9') {
            digits++;
        }
        if (digits == 0 || digits > MANIFEST_VERSION_DIGITS) {
            return false;
        }
        p += digits;
        parts++;
        if (*p == '\0') {
            return true;
        }
        if (*p != '.' || parts == 3) {
            return false;
        }
        p++;
    }
}

/* The directories of the default layout of docs/tooling.md. */
#define DEFAULT_SRC "src"
#define DEFAULT_TEST "test"

/* The key of the publication target of a package. */
#define PUBLISH_KEY "package.publish"

/* What reading the manifest at path gave. */
enum opened { OPENED, OPENED_MISSING, OPENED_NO_TOML };

/* Read the manifest at path into *doc, which the caller frees with
   toml_free when the result is OPENED. A file that is no TOML is
   reported here, and a missing one is the caller's to report. */
static enum opened open_manifest(const char *path, struct anti_toml **doc)
{
    struct text bytes = {0};

    *doc = NULL;
    if (!files_read(path, &bytes)) {
        text_free(&bytes);
        return OPENED_MISSING;
    }
    *doc = toml_read((const unsigned char *)bytes.data,
                     (int64_t)bytes.length);
    text_free(&bytes);
    if (*doc == NULL) {
        say_anti("%s is no TOML that anti reads\n", path);
        return OPENED_NO_TOML;
    }
    return OPENED;
}

const char *manifest_value(const struct anti_toml *doc, const char *key)
{
    int64_t at = toml_find(doc, (const unsigned char *)key,
                           (int64_t)strlen(key));

    return at < 0 ? NULL : (const char *)toml_value(doc, at).ptr;
}

/* The value of one key of the manifest, or NULL when the key is missing
   or its value is empty. An empty value of the manifest gives the
   default, as no value does. */
static const char *value_of(const struct anti_toml *doc, const char *key)
{
    const char *value = manifest_value(doc, key);

    return value != NULL && value[0] != '\0' ? value : NULL;
}

static void text_of_key(const struct anti_toml *doc, const char *key,
                        struct text *out);

/* DESIGN: a key of the manifest that anti reads as a string or as an
   array of strings refuses a value of another shape, with one message
   that names the key and the shape, as `publish` of [package] refuses
   one, by H of "Answers of 2026-11-19" in docs/decisions.md. A value of
   the wrong shape read as no value before, so the build went on without
   a line. */
static bool shape_valid(const char *path, const struct anti_toml *doc,
                        const char *key, int64_t wanted)
{
    const char *dot = strrchr(key, '.');
    int64_t shape = toml_shape(doc, (const unsigned char *)key,
                               (int64_t)strlen(key));

    if (shape == ANTI_TOML_NONE || shape == wanted) {
        return true;
    }
    say_anti("%s: [%.*s] %s needs %s\n", path, (int)(dot - key), key, dot + 1,
             wanted == ANTI_TOML_STRING ? "a string" : "an array of strings");
    return false;
}

static bool shapes_valid(const char *path, const struct anti_toml *doc)
{
    static const struct {
        const char *key;
        int64_t shape;
    } keys[] = {
        {"package.name", ANTI_TOML_STRING},
        {"package.program", ANTI_TOML_STRING},
        {"package.version", ANTI_TOML_STRING},
        {"package.antic", ANTI_TOML_STRING},
        {"package.license", ANTI_TOML_STRING},
        {"package.license_text", ANTI_TOML_STRING},
        {"package.attribution", ANTI_TOML_ARRAY},
        {"layout.src", ANTI_TOML_STRING},
        {"layout.test", ANTI_TOML_STRING},
        {"layout.build", ANTI_TOML_STRING},
        {"layout.dist", ANTI_TOML_STRING},
        {"targets.default", ANTI_TOML_ARRAY},
        {"targets.all", ANTI_TOML_ARRAY},
    };
    size_t i;

    for (i = 0; i < sizeof keys / sizeof *keys; i++) {
        if (!shape_valid(path, doc, keys[i].key, keys[i].shape)) {
            return false;
        }
    }
    return true;
}

/* The source, the test and the build directory of doc, or of the default
   layout where doc is NULL or names none. */
static void layout_of(const struct anti_toml *doc, struct text *src,
                      struct text *test, struct text *build)
{
    text_append(src, DEFAULT_SRC);
    text_append(test, DEFAULT_TEST);
    text_append(build, MANIFEST_BUILD_DIR);
    if (doc != NULL) {
        text_of_key(doc, "layout.src", src);
        text_of_key(doc, "layout.test", test);
        text_of_key(doc, "layout.build", build);
    }
}

bool manifest_layout_read(const char *path, struct text *src,
                          struct text *test, struct text *build,
                          struct text *package)
{
    struct anti_toml *doc;
    enum opened opened = open_manifest(path, &doc);

    layout_of(doc, src, test, build);
    if (opened == OPENED) {
        text_of_key(doc, "package.name", package);
        toml_free(doc);
    }
    return opened != OPENED_NO_TOML;
}

/* The value of one key as text, or an empty text when the document has no
   such key. */
static void text_of_key(const struct anti_toml *doc, const char *key,
                        struct text *out)
{
    const char *value = value_of(doc, key);

    if (value != NULL) {
        out->length = 0;
        text_append(out, value);
    }
}

/* The elements of the array at key, as the keys `<key>.0` upwards. */
static void array_of_key(const struct anti_toml *doc, const char *key,
                         struct text **items, size_t *count)
{
    size_t capacity = 0;

    *items = NULL;
    *count = 0;
    for (;;) {
        struct text path = {0};
        const char *value;
        int64_t shape;
        text_appendf(&path, "%s.%zu", key, *count);
        shape = toml_shape(doc, (const unsigned char *)text_cstr(&path),
                           (int64_t)path.length);
        value = manifest_value(doc, text_cstr(&path));
        text_free(&path);
        /* T302 of docs/audit/tests-findings.md: an empty string or an
           inline table ends no list. Only the end of the array does, and
           an element without a value of its own stands as an empty
           text. */
        if (shape == ANTI_TOML_NONE) {
            return;
        }
        if (value == NULL) {
            value = "";
        }
        if (*count == capacity) {
            *items = files_grow(*items, &capacity, sizeof **items);
        }
        memset(&(*items)[*count], 0, sizeof **items);
        text_append(&(*items)[*count], value);
        (*count)++;
    }
}

/* The key of the document at index, as a NUL-terminated string. The
   reader keeps every key that way, so the text is the string. */
static const char *key_at(const struct anti_toml *doc, int64_t index)
{
    struct anti_text key = toml_key(doc, index);

    return (const char *)key.ptr;
}

/* The last segment of a dotted key, which names the field of an entry of
   `[dependencies]`. The segments before it are the package name, because
   a quoted key carries its dots into the path. */
static const char *last_segment(const char *key)
{
    const char *dot = strrchr(key, '.');

    return dot == NULL ? key : dot + 1;
}

/* The entry of name in the dependency list, appended when it is new. */
static struct manifest_dependency *dependency_of(struct manifest *m,
                                                 const char *name,
                                                 size_t name_length)
{
    size_t i;

    for (i = 0; i < m->dependency_count; i++) {
        if (m->dependencies[i].name.length == name_length &&
            memcmp(text_cstr(&m->dependencies[i].name), name, name_length) == 0) {
            return &m->dependencies[i];
        }
    }
    m->dependencies = files_resize(m->dependencies, m->dependency_count + 1,
                                   sizeof *m->dependencies);
    memset(&m->dependencies[m->dependency_count], 0, sizeof *m->dependencies);
    text_append_bytes(&m->dependencies[m->dependency_count].name, name,
                      name_length);
    return &m->dependencies[m->dependency_count++];
}

/* Read `[repositories]` and `[dependencies]`, whose keys the reader wrote
   with the dots of a quoted key in them. */
static bool read_tables(const char *path, const struct anti_toml *doc,
                        struct manifest *m)
{
    static const char repositories[] = "repositories.";
    static const char dependencies[] = "dependencies.";
    int64_t count = toml_count(doc);
    int64_t i;

    for (i = 0; i < count; i++) {
        const char *key = key_at(doc, i);
        struct anti_text value = toml_value(doc, i);
        if (strncmp(key, repositories, sizeof repositories - 1) == 0) {
            const char *alias = key + sizeof repositories - 1;
            m->repositories = files_resize(m->repositories,
                                           m->repository_count + 1,
                                           sizeof *m->repositories);
            memset(&m->repositories[m->repository_count], 0,
                   sizeof *m->repositories);
            text_append(&m->repositories[m->repository_count].alias, alias);
            text_append(&m->repositories[m->repository_count].url,
                        (const char *)value.ptr);
            m->repository_count++;
        } else if (strncmp(key, dependencies, sizeof dependencies - 1) == 0) {
            const char *entry = key + sizeof dependencies - 1;
            const char *field = last_segment(entry);
            struct manifest_dependency *d;
            if (field == entry) {
                say_anti("%s: the dependency %s needs a table, "
                         "as { version = \"1.0.0\" }\n", path, entry);
                return false;
            }
            d = dependency_of(m, entry, (size_t)(field - entry - 1));
            if (strcmp(field, "version") == 0) {
                text_append(&d->version, (const char *)value.ptr);
            } else if (strcmp(field, "repo") == 0) {
                text_append(&d->repo, (const char *)value.ptr);
            } else if (strcmp(field, "path") == 0) {
                text_append(&d->path, (const char *)value.ptr);
            } else {
                say_anti("%s: a dependency has no %s field\n",
                         path, field);
                return false;
            }
        }
    }
    return true;
}

/* The suffix of a source of `[c]`. */
#define C_SOURCE_SUFFIX ".c"

/* The array at key of `[c]` or of a `[c.<target>]`, whose elements are
   strings. */
static bool c_array(const char *path, const struct anti_toml *doc,
                    const char *key, struct text **items, size_t *count,
                    bool *given)
{
    size_t i;

    if (!shape_valid(path, doc, key, ANTI_TOML_ARRAY)) {
        return false;
    }
    *given = toml_shape(doc, (const unsigned char *)key,
                        (int64_t)strlen(key)) != ANTI_TOML_NONE;
    array_of_key(doc, key, items, count);
    for (i = 0; i < *count; i++) {
        struct text element = {0};
        const char *dot = strrchr(key, '.');
        int64_t shape;
        text_appendf(&element, "%s.%zu", key, i);
        shape = toml_shape(doc, (const unsigned char *)text_cstr(&element),
                           (int64_t)element.length);
        text_free(&element);
        if (shape != ANTI_TOML_STRING) {
            say_anti("%s: [%.*s] %s needs an array of strings\n", path,
                     (int)(dot - key), key, dot + 1);
            return false;
        }
    }
    return true;
}

/* Whether a path or a flag of `[c]`, which what says, holds no control byte,
   the rule of R166 of "Rules of 2026-10-13" for the path of a dependency.
   Each stands on a line of a key. The TOML reader itself refuses a line
   break in a string and decodes no escape. */
static bool c_text_valid(const char *path, const char *what,
                         const struct text *name)
{
    size_t i;

    for (i = 0; i < name->length; i++) {
        unsigned char byte = (unsigned char)name->data[i];
        if (byte < 0x20 || byte == 0x7f) {
            say_anti("%s: the %s %s of [c] holds a control byte\n", path,
                     what, text_cstr(name));
            return false;
        }
    }
    return true;
}

/* The flag that hands the next one to the linker, so that one is no flag of
   the compiler. */
#define LINKER_WORD "-Xlinker"

static void add_word(struct files_list *out, const char *bytes, size_t length)
{
    if (out->count == out->capacity) {
        out->items = files_grow(out->items, &out->capacity,
                                sizeof *out->items);
    }
    memset(&out->items[out->count], 0, sizeof *out->items);
    text_append_bytes(&out->items[out->count++], bytes, length);
}

void manifest_c_words(const struct text *flags, size_t count,
                      struct files_list *out)
{
    static const char wp[] = "-Wp,";
    static const char xclang[] = "-Xclang=";
    size_t i;

    for (i = 0; i < count; i++) {
        const char *flag = text_cstr(&flags[i]);
        if (strcmp(flag, "-Xclang") == 0 ||
            strcmp(flag, "-Xpreprocessor") == 0 ||
            strncmp(flag, "-Xarch_", 7) == 0) {
            continue;
        }
        if (strcmp(flag, LINKER_WORD) == 0) {
            i++;
            continue;
        }
        if (strncmp(flag, xclang, sizeof xclang - 1) == 0) {
            flag += sizeof xclang - 1;
        } else if (strncmp(flag, wp, sizeof wp - 1) == 0) {
            flag += sizeof wp - 1;
            while (strchr(flag, ',') != NULL) {
                size_t length = strcspn(flag, ",");
                add_word(out, flag, length);
                flag += length + 1;
            }
        }
        add_word(out, flag, strlen(flag));
    }
}

/* Whether word is one of the dep flags of clang whose name starts with
   `-M`, with its value where it is joined. `-Map` of a linker is none. */
static bool is_short_dep_flag(const char *word)
{
    static const char *const whole[] = {"-M", "-MM", "-MD", "-MMD", "-MG",
                                        "-MP", "-MV"};
    static const char *const joined[] = {"-MF", "-MT", "-MQ"};
    size_t i;

    for (i = 0; i < sizeof whole / sizeof *whole; i++) {
        if (strcmp(word, whole[i]) == 0) {
            return true;
        }
    }
    for (i = 0; i < sizeof joined / sizeof *joined; i++) {
        if (strncmp(word, joined[i], strlen(joined[i])) == 0) {
            return true;
        }
    }
    return false;
}

/* Whether flag asks for a dep file or changes the one that anti asks for.
   linked says that it stands after LINKER_WORD.

   DESIGN: a later `-MD` does not undo `-MMD`, which leaves each header of a
   system directory out of the dep file, those of `-isystem` too. A change of
   one would go unseen. So anti takes no flag of the family, by its first two
   letters. `-MJ` alone passes, which writes a piece of
   compile_commands.json.

   DESIGN: the word after LINKER_WORD is one of the linker, such as `-Map`,
   unless LINKER_WORD is itself the value of an option before it, as in
   `-I -Xlinker -MMD`. anti keeps no list of the options that take a value,
   so it refuses there the words that are a dep flag of clang by name. */
static bool asks_for_deps(const struct text *flag, bool linked)
{
    static const char *const names[] = {
        "--dependencies", "--user-dependencies", "--write-dependencies",
        "--write-user-dependencies", "--print-missing-file-dependencies",
        "-dependency-file"};
    struct files_list words = {0};
    bool asks = false;
    size_t i;
    size_t j;

    manifest_c_words(flag, 1, &words);
    for (i = 0; i < words.count; i++) {
        const char *word = text_cstr(&words.items[i]);
        asks = asks || (linked ? is_short_dep_flag(word)
                               : strncmp(word, "-M", 2) == 0 &&
                                     strncmp(word, "-MJ", 3) != 0);
        for (j = 0; j < sizeof names / sizeof *names; j++) {
            asks = asks || strncmp(word, names[j], strlen(names[j])) == 0;
        }
    }
    files_list_free(&words);
    return asks;
}

/* The keys that `[c]` and a `[c.<target>]` share, of the table table. */
static bool read_c_keys(const char *path, const struct anti_toml *doc,
                        const char *table, struct manifest_c_keys *out)
{
    struct text compiler = {0};
    struct text flags = {0};
    struct text objects = {0};
    bool linked = false;
    size_t i;
    bool ok;

    text_appendf(&compiler, "%s.compiler", table);
    text_appendf(&flags, "%s.flags", table);
    text_appendf(&objects, "%s.objects", table);
    ok = shape_valid(path, doc, text_cstr(&compiler), ANTI_TOML_STRING) &&
         c_array(path, doc, text_cstr(&flags), &out->flags, &out->flag_count,
                 &out->flags_given) &&
         c_array(path, doc, text_cstr(&objects), &out->objects,
                 &out->object_count, &out->objects_given);
    if (ok) {
        text_of_key(doc, text_cstr(&compiler), &out->compiler);
        ok = c_text_valid(path, "path", &out->compiler);
    }
    for (i = 0; ok && i < out->flag_count; i++) {
        const char *flag = text_cstr(&out->flags[i]);
        ok = c_text_valid(path, "flag", &out->flags[i]);
        /* Such a file is no header, so no dep file names it. */
        if (ok && flag[0] == '@') {
            say_anti("%s: the flag %s of [c] names a file of flags, and "
                     "anti would not see a change of it. Write its flags in "
                     "`flags`\n", path, flag);
            ok = false;
        }
    }
    for (i = 0; ok && i < out->flag_count; i++) {
        const char *flag = text_cstr(&out->flags[i]);
        if (asks_for_deps(&out->flags[i], linked)) {
            say_anti("%s: the flag `%s` of [c] changes the dep file, which "
                     "anti asks for itself. Leave it out\n", path, flag);
            ok = false;
        }
        linked = !linked && strcmp(flag, LINKER_WORD) == 0;
    }
    for (i = 0; ok && i < out->object_count; i++) {
        ok = c_text_valid(path, "path", &out->objects[i]);
    }
    text_free(&compiler);
    text_free(&flags);
    text_free(&objects);
    return ok;
}

/* Whether key, a key of doc without its `c.`, is one that `[c]` or
   a `[c.<target>]` has.

   [provisional] DESIGN: an unknown key of these tables is refused, as one
   of a dependency is. A `flag` for `flags` would otherwise compile without
   a word, and a table of a misspelt target would never be read. */
static bool c_key_known(const char *path, const struct anti_toml *doc,
                        const char *key)
{
    static const char *const names[] = {"compiler", "flags", "objects",
                                        "sources"};
    size_t length = strcspn(key, ".");
    const char *table = NULL;
    size_t table_length = 0;
    struct text table_path = {0};
    struct text target = {0};
    enum target t;
    bool in_table;
    size_t i;

    for (i = 0; i < sizeof names / sizeof *names; i++) {
        if (strlen(names[i]) == length &&
            memcmp(names[i], key, length) == 0) {
            return true;
        }
    }
    /* The elements of an array have a segment behind the key as well. */
    text_append(&table_path, "c.");
    text_append_bytes(&table_path, key, length);
    in_table = key[length] == '.' &&
               toml_shape(doc, (const unsigned char *)text_cstr(&table_path),
                          (int64_t)table_path.length) == ANTI_TOML_TABLE;
    text_free(&table_path);
    if (in_table) {
        text_append_bytes(&target, key, length);
        if (!target_from_name(text_cstr(&target), &t)) {
            say_anti("%s: [c.%s] names no target of Anti\n", path,
                     text_cstr(&target));
            text_free(&target);
            return false;
        }
        text_free(&target);
        table = key;
        table_length = length;
        key += length + 1;
        length = strcspn(key, ".");
        /* The sources are the same for every target. */
        for (i = 0; i + 1 < sizeof names / sizeof *names; i++) {
            if (strlen(names[i]) == length &&
                memcmp(names[i], key, length) == 0) {
                return true;
            }
        }
    }
    say_anti("%s: [c%s%.*s] has no %.*s key\n", path,
             table != NULL ? "." : "", (int)table_length,
             table != NULL ? table : "", (int)length, key);
    return false;
}

/* Whether a and b spell one path, apart from each `.` and each doubled
   separator in them. */
static bool same_path(const char *a, const char *b)
{
    bool start = true;

    if ((*a == '/') != (*b == '/')) {
        return false;
    }
    for (;;) {
        while (start && (*a == '/' || (*a == '.' && a[1] == '/'))) {
            a += *a == '/' ? 1 : 2;
        }
        while (start && (*b == '/' || (*b == '.' && b[1] == '/'))) {
            b += *b == '/' ? 1 : 2;
        }
        if (*a != *b || *a == '\0') {
            return *a == *b;
        }
        start = *a == '/';
        a++;
        b++;
    }
}

/* Read `[c]` and its `[c.<target>]` tables. */
static bool read_c(const char *path, const struct anti_toml *doc,
                   struct manifest_c *out)
{
    int64_t count = toml_count(doc);
    int64_t at;
    size_t i;
    size_t j;
    bool given;
    bool compiler;

    out->given = toml_shape(doc, (const unsigned char *)"c", 1) !=
                 ANTI_TOML_NONE;
    for (at = 0; at < count; at++) {
        const char *key = key_at(doc, at);
        if (strncmp(key, "c.", 2) == 0 && !c_key_known(path, doc, key + 2)) {
            return false;
        }
    }
    if (!c_array(path, doc, "c.sources", &out->sources, &out->source_count,
                 &given) ||
        !read_c_keys(path, doc, "c", &out->keys)) {
        return false;
    }
    compiler = out->keys.compiler.length > 0;
    for (i = 0; i < TARGET_COUNT; i++) {
        struct text table = {0};
        bool ok;
        text_appendf(&table, "c.%s", target_name((enum target)i));
        ok = read_c_keys(path, doc, text_cstr(&table), &out->targets[i]);
        text_free(&table);
        if (!ok) {
            return false;
        }
        compiler = compiler || out->targets[i].compiler.length > 0;
    }
    for (i = 0; i < out->source_count; i++) {
        const char *source = text_cstr(&out->sources[i]);
        if (!files_ends_with(source, C_SOURCE_SUFFIX) ||
            platform_suffix_alone(source)) {
            say_anti("%s: the source `%s` of [c] does not end in `.c`\n",
                     path, source);
            return false;
        }
        if (!c_text_valid(path, "path", &out->sources[i])) {
            return false;
        }
        for (j = 0; j < i; j++) {
            if (same_path(text_cstr(&out->sources[j]), source)) {
                say_anti("%s: [c] names the source `%s` twice\n", path,
                         source);
                return false;
            }
        }
    }
    /* DESIGN: anti looks for no compiler by itself and takes no other in
       the place of one, so the project says what compiles its C. */
    if (out->source_count > 0 && !compiler) {
        say_anti("%s: the sources of [c] need a `compiler`, as "
                 "compiler = \"clang\"\n", path);
        return false;
    }
    return true;
}

bool manifest_read(const char *path, struct manifest *out)
{
    struct anti_toml *doc = NULL;
    int64_t publish;
    enum opened opened;
    size_t i;
    size_t j;
    bool ok = false;

    memset(out, 0, sizeof *out);
    text_append(&out->dist, MANIFEST_DIST_DIR);
    opened = open_manifest(path, &doc);
    if (opened == OPENED_MISSING) {
        say_anti("%s: no manifest here, so there is no project. "
                 "`anti new <name>` writes one\n", path);
    }
    if (opened != OPENED || !shapes_valid(path, doc)) {
        goto done;
    }
    layout_of(doc, &out->src, &out->test, &out->build);
    text_of_key(doc, "package.name", &out->name);
    text_of_key(doc, "package.program", &out->program);
    text_of_key(doc, "package.version", &out->version);
    text_of_key(doc, "package.antic", &out->antic);
    text_of_key(doc, "package.license", &out->license);
    text_of_key(doc, "package.license_text", &out->license_text);
    array_of_key(doc, "package.attribution", &out->attribution,
                 &out->attribution_count);
    text_of_key(doc, "layout.dist", &out->dist);
    array_of_key(doc, "targets.default", &out->default_targets,
                 &out->default_target_count);
    array_of_key(doc, "targets.all", &out->all_targets,
                 &out->all_target_count);
    if (!read_tables(path, doc, out) || !read_c(path, doc, &out->c)) {
        goto done;
    }
    /* Q3 and Q6 of "Answers of 2026-11-01" in docs/decisions.md:
       [package] is optional for a project that requires no packages, and
       every field of it but `name` stands without `name`. A project with
       dependencies is the package that requires them, so it needs one.
       The build names a project without one after its root module. */
    if (out->name.length == 0 && out->dependency_count > 0) {
        say_anti("%s: [dependencies] needs a [package] with a `name`, "
                 "the package that requires them\n", path);
        goto done;
    }
    /* Q3 of "Answers of 2026-11-02" and of "Answers of 2026-11-06": a
       published package needs a name, so `publish` of [package] in any
       form needs one, although `anti publish` is not built. It names a
       publication target, so a value that is no string is refused with
       a name as well. */
    publish = toml_shape(doc, (const unsigned char *)PUBLISH_KEY,
                         (int64_t)strlen(PUBLISH_KEY));
    if (out->name.length == 0 && publish != ANTI_TOML_NONE) {
        say_anti("%s: [package] publish needs a `name`, the package it "
                 "publishes\n", path);
        goto done;
    }
    if (publish != ANTI_TOML_NONE && publish != ANTI_TOML_STRING) {
        say_anti("%s: [package] publish needs a string, the publication "
                 "target, as publish = \"ff\"\n", path);
        goto done;
    }
    /* The program is a file of dist/, so its name stands in no other
       directory and is a file name on every target. */
    if (out->program.length > 0 &&
        !manifest_file_name_valid(text_cstr(&out->program))) {
        say_anti("%s: [package] program `%s` is no file name on every "
                 "target\n", path, text_cstr(&out->program));
        goto done;
    }
    /* The version goes into the index the resolver reads, which takes
       this form alone. */
    if (out->version.length > 0 &&
        !manifest_version_valid(text_cstr(&out->version))) {
        say_anti("%s: [package] version `%s` is no version of "
                 "one to three parts of digits, as `1.2.0`\n",
                 path, text_cstr(&out->version));
        goto done;
    }
    /* Every dependency names one source. A table with both a repository
       and a path says two things about where its modules come from. */
    for (i = 0; i < out->dependency_count; i++) {
        const struct manifest_dependency *d = &out->dependencies[i];
        /* R164 of "Rules of 2026-10-13": the name stands in the paths of
           the cache and of the lock file, so the reader refuses it here,
           before anything is fetched or built. */
        if (!manifest_name_valid(text_cstr(&d->name))) {
            say_anti("%s: the dependency %s is no package name\n",
                     path, text_cstr(&d->name));
            goto done;
        }
        /* R166 of "Rules of 2026-10-13": the path goes into the lock file,
           which holds no control byte, so the reader refuses it before
           the dependency builds. */
        for (j = 0; j < d->path.length; j++) {
            unsigned char byte = (unsigned char)d->path.data[j];
            if (byte < 0x20 || byte == 0x7f) {
                say_anti("%s: the path %s of the dependency %s "
                         "holds a control byte\n", path,
                         text_cstr(&d->path), text_cstr(&d->name));
                goto done;
            }
        }
        if (d->path.length > 0 && d->repo.length > 0) {
            say_anti("%s: the dependency %s names a repository "
                     "and a path\n", path, text_cstr(&d->name));
            goto done;
        }
        if (d->path.length == 0 && d->version.length == 0) {
            say_anti("%s: the dependency %s names no version\n",
                     path, text_cstr(&d->name));
            goto done;
        }
        if (d->repo.length > 0 &&
            manifest_repository_url(out, text_cstr(&d->repo)) == NULL) {
            say_anti("%s: the dependency %s names the repository "
                     "%s, which [repositories] does not\n", path,
                     text_cstr(&d->name), text_cstr(&d->repo));
            goto done;
        }
    }
    ok = true;

done:
    toml_free(doc);
    if (!ok) {
        manifest_free(out);
    }
    return ok;
}

const char *manifest_repository_url(const struct manifest *m,
                                    const char *alias)
{
    size_t i;

    for (i = 0; i < m->repository_count; i++) {
        if (strcmp(text_cstr(&m->repositories[i].alias), alias) == 0) {
            return text_cstr(&m->repositories[i].url);
        }
    }
    return NULL;
}

static void texts_free(struct text *items, size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        text_free(&items[i]);
    }
    free(items);
}

static void c_keys_free(struct manifest_c_keys *k)
{
    text_free(&k->compiler);
    texts_free(k->flags, k->flag_count);
    texts_free(k->objects, k->object_count);
}

void manifest_free(struct manifest *m)
{
    size_t i;

    texts_free(m->c.sources, m->c.source_count);
    c_keys_free(&m->c.keys);
    for (i = 0; i < TARGET_COUNT; i++) {
        c_keys_free(&m->c.targets[i]);
    }

    texts_free(m->attribution, m->attribution_count);
    texts_free(m->default_targets, m->default_target_count);
    texts_free(m->all_targets, m->all_target_count);
    for (i = 0; i < m->repository_count; i++) {
        text_free(&m->repositories[i].alias);
        text_free(&m->repositories[i].url);
    }
    free(m->repositories);
    for (i = 0; i < m->dependency_count; i++) {
        text_free(&m->dependencies[i].name);
        text_free(&m->dependencies[i].version);
        text_free(&m->dependencies[i].repo);
        text_free(&m->dependencies[i].path);
    }
    free(m->dependencies);
    text_free(&m->name);
    text_free(&m->program);
    text_free(&m->version);
    text_free(&m->antic);
    text_free(&m->license);
    text_free(&m->license_text);
    text_free(&m->src);
    text_free(&m->test);
    text_free(&m->build);
    text_free(&m->dist);
    memset(m, 0, sizeof *m);
}
