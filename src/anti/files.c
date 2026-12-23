/* The allocation helpers and the file helpers of the tool. */

#include "files.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fault.h"
#include "platform.h"
#include "say.h"
#include "shared.h"
#include "target.h"
#include "text.h"

void files_out_of_memory(void)
{
    say_anti("out of memory\n");
    exit(70);
}

void *files_array(size_t count, size_t size)
{
    void *items;

    if (size != 0 && count > SIZE_MAX / size) {
        files_out_of_memory();
    }
    /* calloc may answer NULL for no bytes, which is no failure, so the
       request is never for none. */
    items = ANTI_FAULT(ALLOC, NULL,
                       calloc(count == 0 ? 1 : count, size == 0 ? 1 : size));
    if (items == NULL) {
        files_out_of_memory();
    }
    return items;
}

void *files_resize(void *items, size_t count, size_t size)
{
    void *grown;

    if (size != 0 && count > SIZE_MAX / size) {
        files_out_of_memory();
    }
    grown = ANTI_FAULT(ALLOC, NULL,
                       realloc(items, count * size == 0 ? 1 : count * size));
    if (grown == NULL) {
        files_out_of_memory();
    }
    return grown;
}

void *files_grow(void *items, size_t *room, size_t size)
{
    size_t grown = *room == 0 ? 16 : *room;
    unsigned char *bytes;

    if (*room != 0) {
        if (grown > SIZE_MAX / 2) {
            files_out_of_memory();
        }
        grown *= 2;
    }
    bytes = files_resize(items, grown, size);
    memset(bytes + *room * size, 0, (grown - *room) * size);
    *room = grown;
    return bytes;
}

static void list_add(struct files_list *out, const char *path)
{
    if (out->count == out->capacity) {
        out->items = files_grow(out->items, &out->capacity, sizeof *out->items);
    }
    text_append(&out->items[out->count++], path);
}

/* The callback of platform_list_directory that adds each name to the
   list in context. */
static void add_name(void *context, const char *name)
{
    list_add(context, name);
}

bool files_list_names(const char *dir, struct files_list *out)
{
    return platform_list_directory(dir, add_name, out);
}

bool files_make_dirs(const char *path)
{
    struct text t = {0};
    char *p;
    size_t i;
    bool ok;

    text_append(&t, path);
    p = t.data;
    for (i = 1; i < t.length; i++) {
        if ((p[i] == '/' || p[i] == '\\') && p[i - 1] != ':') {
            char separator = p[i];
            p[i] = '\0';
            platform_make_dir(p);
            p[i] = separator;
        }
    }
    ok = platform_make_dir(p);
    text_free(&t);
    return ok;
}

bool files_make_dirs_or_say(const char *path)
{
    struct text t = {0};
    char separator;
    char *p;
    size_t i;

    if (files_make_dirs(path)) {
        return true;
    }
    text_append(&t, path);
    p = t.data;
    /* Each directory from the top down, the path itself the last. */
    for (i = 1; i <= t.length; i++) {
        if (i < t.length && ((p[i] != '/' && p[i] != '\\') ||
                             p[i - 1] == ':')) {
            continue;
        }
        separator = p[i];
        p[i] = '\0';
        if (platform_kind(p, true) == PLATFORM_FILE) {
            say_anti("%s is a file where a directory belongs\n",
                     p);
            text_free(&t);
            return false;
        }
        p[i] = separator;
    }
    say_anti("cannot make %s\n", path);
    text_free(&t);
    return false;
}

/* A link is removed and never followed, so the tree it leads to stays. */
bool files_remove_tree(const char *path)
{
    enum platform_kind kind = platform_kind(path, false);
    struct files_list names = {0};
    bool ok;
    size_t i;

    if (kind == PLATFORM_MISSING) {
        return true;
    }
    if (kind == PLATFORM_UNREADABLE) {
        return false;
    }
    if (kind != PLATFORM_DIRECTORY) {
        return platform_remove_entry(path);
    }
    ok = files_list_names(path, &names);
    for (i = 0; i < names.count; i++) {
        struct text child = {0};
        text_appendf(&child, "%s/%s", path, text_cstr(&names.items[i]));
        ok = files_remove_tree(text_cstr(&child)) && ok;
        text_free(&child);
    }
    files_list_free(&names);
    return platform_remove_entry(path) && ok;
}

/* Whether files_keep_only leaves the entry of kind at path. */
static bool stays(const char *path, enum platform_kind kind,
                  const char *const *keep, size_t count)
{
    size_t i;

    if (kind != PLATFORM_FILE) {
        return kind == PLATFORM_MISSING;
    }
    if (keep == NULL || files_ends_with(path, FILES_NEW_SUFFIX)) {
        return true;
    }
    for (i = 0; i < count; i++) {
        if (strcmp(keep[i], path) == 0) {
            return true;
        }
    }
    return false;
}

/* files_keep_only for an entry below the directory. */
static bool keep_below(const char *path, const char *const *keep,
                       size_t count)
{
    enum platform_kind kind = platform_kind(path, false);
    struct files_list names = {0};
    bool ok;
    size_t i;

    if (kind == PLATFORM_UNREADABLE) {
        return false;
    }
    if (kind != PLATFORM_DIRECTORY) {
        /* Another process may have removed it in between. */
        return stays(path, kind, keep, count) ||
               platform_remove_entry(path) ||
               platform_kind(path, false) == PLATFORM_MISSING;
    }
    ok = files_list_names(path, &names);
    for (i = 0; i < names.count; i++) {
        struct text child = {0};
        text_appendf(&child, "%s/%s", path, text_cstr(&names.items[i]));
        ok = keep_below(text_cstr(&child), keep, count) && ok;
        text_free(&child);
    }
    files_list_free(&names);
    return ok;
}

bool files_keep_only(const char *path, const char *const *keep, size_t count)
{
    if (platform_kind(path, false) == PLATFORM_FILE) {
        return platform_remove_entry(path);
    }
    return keep_below(path, keep, count);
}

enum files_copied files_copy_which(const char *from, const char *to)
{
    struct text bytes = {0};
    enum files_copied result = FILES_UNREAD;

    if (files_read(from, &bytes)) {
        result = files_replace(to, &bytes) ? FILES_COPIED : FILES_UNWRITTEN;
    }
    text_free(&bytes);
    return result;
}

bool files_copy(const char *from, const char *to)
{
    return files_copy_which(from, to) == FILES_COPIED;
}

static void cannot_read(const char *path)
{
    say_anti("cannot read %s\n", path);
}

/* Append what is left of f to out and close it, or leave out as it was
   when a read fails part of the way. */
static bool read_stream(FILE *f, struct text *out)
{
    char buffer[65536];
    size_t start = out->length;
    bool had_memory = out->data != NULL;
    size_t n;
    bool ok;

    while ((n = ANTI_FREAD(buffer, 1, sizeof buffer, f)) > 0) {
        text_append_bytes(out, buffer, n);
    }
    /* fread gives 0 at the end of the file and on a read error alike. A
       text without memory before the read is given back without it, so a
       caller that returns on the failure frees nothing. */
    ok = !ANTI_FERROR(f);
    ANTI_FCLOSE(f);
    if (!ok && !had_memory) {
        text_free(out);
    } else if (!ok) {
        out->length = start;
        out->data[start] = '\0';
    }
    return ok;
}

bool files_read(const char *path, struct text *out)
{
    FILE *f = platform_open(path, false);

    return f != NULL && read_stream(f, out);
}

bool files_read_file(const char *path, struct text *out)
{
    FILE *f = platform_open_file(path);

    return f != NULL && read_stream(f, out);
}

bool files_read_reported(const char *path, struct text *out)
{
    if (!files_read(path, out)) {
        cannot_read(path);
        return false;
    }
    return true;
}

void files_new_name(const char *path, struct text *out)
{
    text_appendf(out, "%s.%lu%s", path, platform_process_id(),
                 FILES_NEW_SUFFIX);
}

/* Write bytes to the stream f and close it. */
static bool write_stream(FILE *f, const struct text *bytes)
{
    bool ok = bytes->length == 0 ||
              ANTI_FWRITE(bytes->data, 1, bytes->length, f) == bytes->length;

    return ANTI_FCLOSE(f) == 0 && ok;
}

/* Whether name is the one files_new_name gives for the file base in a
   process that runs no more. The one with the number of this process is a
   leftover as well, since this process writes one file at a time. antic
   adds the suffix of its text, its bitcode or its object to such a name,
   by unit_object of units.c. */
static bool left_behind(const char *name, const char *base)
{
    size_t n = strlen(base);
    unsigned long id;
    char form[32];
    const char *added;
    bool named;
    int t;

    if (strncmp(name, base, n) != 0 || name[n] != '.') {
        return false;
    }
    errno = 0;
    id = strtoul(name + n + 1, NULL, 10);
    /* The number written again is the name, so no other form of it, as
       one with a zero before it, names a file of anti. */
    snprintf(form, sizeof form, "%lu" FILES_NEW_SUFFIX, id);
    if (strncmp(name + n + 1, form, strlen(form)) != 0) {
        return false;
    }
    added = name + n + 1 + strlen(form);
    named = *added == '\0' || strcmp(added, LLVM_TEXT_SUFFIX) == 0 ||
            strcmp(added, LLVM_BITCODE_SUFFIX) == 0;
    for (t = 0; !named && t < TARGET_COUNT; t++) {
        named = strcmp(added, target_info((enum target)t)->object_suffix) == 0;
    }
    return named && errno == 0 && id > 0 && id <= INT32_MAX &&
           (id == platform_process_id() || !platform_process_runs(id));
}

/* Remove what a signal kept the processes of path from removing: the new
   files, or with directories the new directories. A directory that cannot
   be read keeps them, and the write that follows reports what is wrong with
   it. The calls go uncounted in a build with faults, since they decide no
   answer of the command. */
static void remove_left_behind(const char *path, bool directories)
{
    const char *base = files_base_name(path);
    struct files_list names = {0};
    struct text dir = {0};
    size_t i;

    ANTI_FAULT_HOLD(true);
    text_append_bytes(&dir, path, (size_t)(base - path));
    files_list_names(dir.length > 0 ? text_cstr(&dir) : ".", &names);
    for (i = 0; i < names.count; i++) {
        if (left_behind(text_cstr(&names.items[i]), base)) {
            enum platform_kind kind;
            text_append(&dir, text_cstr(&names.items[i]));
            kind = platform_kind(text_cstr(&dir), false);
            if (directories && kind == PLATFORM_DIRECTORY) {
                files_remove_tree(text_cstr(&dir));
            } else if (kind == PLATFORM_FILE || kind == PLATFORM_LINK) {
                platform_remove(text_cstr(&dir));
            }
            dir.length = (size_t)(base - path);
        }
    }
    ANTI_FAULT_HOLD(false);
    files_list_free(&names);
    text_free(&dir);
}

void files_remove_new_dirs(const char *path)
{
    remove_left_behind(path, true);
}

void files_remove_new_files(const char *path)
{
    remove_left_behind(path, false);
}

/* DESIGN: the bytes go to a file beside path, which takes the
   permissions of the file model, unless it is NULL, and then the name
   path. A write that fails partway fills the new file alone, which is
   removed. The name of the new file holds the number of the process, so
   two commands that write one path at once fill two files. A write also
   removes what stopped processes left there under that name. The new file
   is one this process creates: its name can be guessed, and a link or a
   file that another put there is never written. replace is
   platform_replace or platform_replace_program. */
static bool put_in_place(const char *path, const struct text *bytes,
                         const char *model,
                         bool (*replace)(const char *, const char *))
{
    struct text temporary = {0};
    FILE *f;
    bool ok;

    remove_left_behind(path, false);
    files_new_name(path, &temporary);
    f = platform_open_new(text_cstr(&temporary));
    ok = f != NULL && write_stream(f, bytes) &&
         (model == NULL ||
          platform_copy_permissions(model, text_cstr(&temporary))) &&
         replace(text_cstr(&temporary), path);
    if (!ok) {
        platform_remove(text_cstr(&temporary));
    }
    text_free(&temporary);
    return ok;
}

/* Whether a write of base may go to the file name beside it, by the
   comment of files_drop_links. */
static bool written_beside(const char *name, const char *base)
{
    size_t n = strlen(base);
    const char *dot = strrchr(base, '.');
    size_t stem = dot != NULL && dot != base ? (size_t)(dot - base) : n;

    return strcmp(name, base) == 0 ||
           (strncmp(name, base, stem) == 0 && name[stem] == '.');
}

/* Remove the links of the directory dir, which ends with a separator or
   is empty, that belong to base, or every link where base is NULL, and go
   down into the directories that do. */
static void drop_links(struct text *dir, const char *base)
{
    struct files_list names = {0};
    size_t length = dir->length;
    size_t i;

    files_list_names(length > 0 ? text_cstr(dir) : ".", &names);
    for (i = 0; i < names.count; i++) {
        const char *name = text_cstr(&names.items[i]);
        enum platform_kind kind;
        if (base != NULL && !written_beside(name, base)) {
            continue;
        }
        text_append(dir, name);
        kind = platform_kind(text_cstr(dir), false);
        if (kind == PLATFORM_LINK) {
            platform_remove(text_cstr(dir));
        } else if (kind == PLATFORM_DIRECTORY) {
            text_append(dir, "/");
            drop_links(dir, NULL);
        }
        dir->length = length;
    }
    files_list_free(&names);
}

/* The calls go uncounted in a build with faults, since they decide no
   answer of the command. */
void files_drop_links(const char *path)
{
    const char *base = files_base_name(path);
    struct text dir = {0};

    ANTI_FAULT_HOLD(true);
    text_append_bytes(&dir, path, (size_t)(base - path));
    drop_links(&dir, base);
    ANTI_FAULT_HOLD(false);
    text_free(&dir);
}

static bool same_bytes(const struct text *a, const struct text *b)
{
    return a->length == b->length &&
           (a->length == 0 || memcmp(a->data, b->data, a->length) == 0);
}

bool files_replace(const char *path, const struct text *bytes)
{
    struct text old = {0};
    struct text link = {0};
    bool stands = files_read(path, &old);
    bool ok = stands && same_bytes(&old, bytes);

    /* A link has no permissions to pass on: those of the file it leads to
       are the business of that file. */
    if (!ok) {
        stands = stands && !platform_link_text(path, &link);
        ok = put_in_place(path, bytes, stands ? path : NULL,
                          platform_replace);
    }
    text_free(&link);
    text_free(&old);
    return ok;
}

/* The most links files_replace_source follows, as many as a POSIX system does
   before it says that they form a circle. */
enum { LINK_LIMIT = 40 };

/* Append to out the file that path leads to through symbolic links,
   which need not stand yet. */
static bool follow_links(const char *path, struct text *out)
{
    struct text target = {0};
    int followed = 0;
    bool ok = true;

    text_append(out, path);
    while (ok && platform_link_text(text_cstr(out), &target)) {
        ok = ++followed <= LINK_LIMIT;
        if (text_cstr(&target)[0] == '/') {
            out->length = 0;
        } else {
            out->length =
                (size_t)(files_base_name(text_cstr(out)) - text_cstr(out));
        }
        text_append(out, text_cstr(&target));
        target.length = 0;
    }
    text_free(&target);
    return ok;
}

bool files_replace_source(const char *path, const struct text *bytes)
{
    struct text file = {0};
    bool ok = follow_links(path, &file) &&
              files_replace(text_cstr(&file), bytes);

    text_free(&file);
    if (!ok) {
        say_anti("cannot write %s\n", path);
    }
    return ok;
}

bool files_replace_or_say(const char *path, const struct text *bytes)
{
    if (!files_replace(path, bytes)) {
        say_anti("cannot write %s\n", path);
        return false;
    }
    return true;
}

/* DESIGN: Smart App Control of Windows 11 checks a new program when it
   first runs. Its AppLocker filter and the Application Identity service
   then keep a section of the file mapped for 0.2 to 1.6 s after the
   program ended, measured on the Windows VM. Windows refuses to truncate
   a mapped file with ERROR_USER_MAPPED_FILE, which the C runtime reports
   as EINVAL, so a copy in place failed in `anti build` right after a run,
   and the wait of platform_open, which waits on EACCES alone, never ran.
   The copy goes to a file beside to, and platform_replace_program puts
   it in place under the mapping without a wait.

   DESIGN: the Mac and Linux take the same path, which Eddie decided on
   2026-10-07. Linux refuses to open a program that runs for writing,
   with ETXTBSY, and the rename replaces it: the running process keeps
   the old file until it ends. On every host a copy that fails partway
   leaves the old program whole and removes its own file, where a write
   in place left a broken program in dist/. */
bool files_copy_program(const char *from, const char *to)
{
    struct text bytes = {0};
    struct text old = {0};
    bool ok = files_read(from, &bytes);

    if (ok && files_read(to, &old) && same_bytes(&old, &bytes)) {
        ok = platform_copy_permissions(from, to);
    } else {
        ok = ok && put_in_place(to, &bytes, from, platform_replace_program);
    }
    text_free(&bytes);
    text_free(&old);
    return ok;
}

bool files_same(const char *a, const char *b)
{
    struct text first = {0};
    struct text second = {0};
    bool same = files_read(a, &first) && files_read(b, &second) &&
                same_bytes(&first, &second);

    text_free(&first);
    text_free(&second);
    return same;
}

bool files_ends_with(const char *s, const char *suffix)
{
    size_t n = strlen(s);
    size_t m = strlen(suffix);

    return n >= m && strcmp(s + n - m, suffix) == 0;
}

void files_cut_suffix(struct text *t, const char *suffix)
{
    size_t m = strlen(suffix);

    if (m > 0 && files_ends_with(text_cstr(t), suffix)) {
        t->length -= m;
        t->data[t->length] = '\0';
    }
}

static int by_path(const void *a, const void *b)
{
    const struct text *x = a;
    const struct text *y = b;

    return strcmp(text_cstr(x), text_cstr(y));
}

static bool walk(const char *dir, const char *suffix, bool deep,
                 struct files_list *out);

/* One entry of a directory of the walk, at path, whose name is name. */
static bool walk_entry(const char *path, const char *name, const char *suffix,
                       bool deep, struct files_list *out)
{
    enum platform_kind kind = platform_kind(path, false);

    if (kind == PLATFORM_LINK) {
        /* A link that leads nowhere names no file, and one that leads to
           a directory is not followed. */
        kind = platform_kind(path, true);
        if (kind == PLATFORM_DIRECTORY) {
            return true;
        }
    }
    if (kind == PLATFORM_UNREADABLE) {
        cannot_read(path);
        return false;
    }
    if (kind == PLATFORM_DIRECTORY) {
        return !deep || walk(path, suffix, deep, out);
    }
    if (kind == PLATFORM_FILE && files_ends_with(name, suffix)) {
        list_add(out, path);
    }
    return true;
}

/* One directory of the walk. A name that starts with a dot is left alone,
   so a checkout's own directories are no part of a project.

   DESIGN: a link to a directory is not followed, as files_remove_tree follows
   none. A link to a parent then cannot lead the walk round until it runs
   out of descriptors. A link to a file is listed as the file. A directory
   that does not exist adds nothing. Every other failure to read one
   fails the walk, so no caller takes a tree it did not read for the
   whole. */
static bool walk(const char *dir, const char *suffix, bool deep,
                 struct files_list *out)
{
    struct files_list names = {0};
    bool ok = true;
    size_t i;

    if (platform_kind(dir, true) == PLATFORM_MISSING) {
        return true;
    }
    if (!files_list_names(dir, &names)) {
        cannot_read(dir);
        ok = false;
    }
    for (i = 0; i < names.count; i++) {
        const char *name = text_cstr(&names.items[i]);
        struct text child = {0};

        if (name[0] == '.') {
            continue;
        }
        text_appendf(&child, "%s/%s", dir, name);
        ok = walk_entry(text_cstr(&child), name, suffix, deep, out) && ok;
        text_free(&child);
    }
    files_list_free(&names);
    return ok;
}

bool files_list_tree(const char *dir, const char *suffix,
                     struct files_list *out)
{
    size_t from = out->count;
    bool ok = walk(dir, suffix, true, out);

    if (out->count > from) {
        qsort(out->items + from, out->count - from, sizeof *out->items,
              by_path);
    }
    return ok;
}

bool files_list_dir(const char *dir, struct files_list *out)
{
    size_t from = out->count;
    bool ok = walk(dir, "", false, out);

    if (out->count > from) {
        qsort(out->items + from, out->count - from, sizeof *out->items,
              by_path);
    }
    return ok;
}

void files_list_free(struct files_list *list)
{
    size_t i;

    for (i = 0; i < list->count; i++) {
        text_free(&list->items[i]);
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

const char *files_base_name(const char *path)
{
    const char *slash = strrchr(path, '/');
    const char *back = strrchr(path, '\\');

    if (back != NULL && (slash == NULL || back > slash)) {
        slash = back;
    }
    return slash != NULL ? slash + 1 : path;
}

bool files_exists(const char *path)
{
    enum platform_kind kind = platform_kind(path, true);

    return kind == PLATFORM_FILE || kind == PLATFORM_DIRECTORY;
}
