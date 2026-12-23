#ifndef ANTI_FILES_H
#define ANTI_FILES_H

/* The interface of files.c: the allocation helpers and the file helpers
   of the tool. An allocation that fails ends the tool through
   files_out_of_memory, so none of them returns NULL for memory. */

#include <stdbool.h>
#include <stddef.h>

#include "text.h"

/* Print that anti ran out of memory and exit with status 70. Every
   allocation of the tool that fails ends here. */
void files_out_of_memory(void);

/* An array of count elements of size bytes each, zeroed. A product that
   overflows a size_t or a failed calloc exits through
   files_out_of_memory. The caller frees the array with free. */
void *files_array(size_t count, size_t size);

/* items resized to count elements of size bytes each, as realloc does.
   The checks and the exit are those of files_array. The caller frees
   the array with free. */
void *files_resize(void *items, size_t count, size_t size);

/* items, an array of *room elements of size bytes each, grown to twice
   its room, or to 16 elements from none. The new elements are zeroed and
   *room holds the new room. The checks and the exit are those of
   files_array. The caller frees the array with free. */
void *files_grow(void *items, size_t *room, size_t size);

/* Make the directory path and every missing directory above it. */
bool files_make_dirs(const char *path);

/* files_make_dirs, which says why it failed on the standard error: the
   path that is a file where a directory belongs, or the directory it
   cannot make. R156 of "Rules of 2026-10-13". */
bool files_make_dirs_or_say(const char *path);

/* Remove path and everything below it. A path that does not exist is
   removed already. A symbolic link is removed, never followed. */
bool files_remove_tree(const char *path);

/* Remove every link below the directory path, and path itself where it is a
   link or a file. With keep, remove every file as well whose path is not one
   of the count paths of keep. The directories stay, and so do the files that
   a process fills under a name of its own. Another process may do the same
   at the same time. Returns false when an entry cannot be removed. */
bool files_keep_only(const char *path, const char *const *keep, size_t count);

/* Copy the bytes of the file from to the file to, by files_replace. */
bool files_copy(const char *from, const char *to);

/* What files_copy_which gives: the copy is done, or from could not be
   opened or read, or to could not be made, written or closed. */
enum files_copied { FILES_COPIED, FILES_UNREAD, FILES_UNWRITTEN };

/* files_copy, which says which of the two files failed, for a caller
   that names it. */
enum files_copied files_copy_which(const char *from, const char *to);

/* Copy the file and give the copy the execute bits of the original. A
   program that `anti build` copies into `dist/` is run from there, and
   files_copy writes a plain file. Windows decides by the suffix, so the
   call is a copy there. The copy replaces to whole or leaves it as it
   was, and a program that runs from to keeps the old file. A to that
   holds the same bytes takes the permissions alone. On Windows
   the old program may stay for a moment under its name with
   PLATFORM_OLD_SUFFIX. */
bool files_copy_program(const char *from, const char *to);

/* Whether both files can be read and hold the same bytes. */
bool files_same(const char *a, const char *b);

/* Append the bytes of the file at path to out. Returns false when the
   file cannot be opened or a read fails part of the way, and out is then
   as it was. No caller takes the part of a file for the whole. Prints
   nothing, since for some callers a missing file is an answer. */
bool files_read(const char *path, struct text *out);

/* files_read of a regular file alone. A path that an input names reads
   through it, so that a device or a FIFO is refused rather than read
   without end or waited on. See platform_open_file. */
bool files_read_file(const char *path, struct text *out);

/* files_read, which also prints that path cannot be read when it fails. */
bool files_read_reported(const char *path, struct text *out);

/* The suffix of the file a write fills beside the one it replaces. */
#define FILES_NEW_SUFFIX ".new"

/* Append to out the name of that file for path: path, the number of the
   process and FILES_NEW_SUFFIX. */
void files_new_name(const char *path, struct text *out);

/* Remove the files and the directories of that name that processes which
   run no more, or this one, left for path, with what they hold. */
void files_remove_new_dirs(const char *path);

/* The same for the files alone, which a write of path removes itself. */
void files_remove_new_files(const char *path);

/* Write bytes as the whole file at path, which keeps its old bytes until
   every new one is written. A path that holds the bytes already is not
   touched. Returns false when the write or the replacement fails, and
   path then stays as it was. Prints nothing.

   DESIGN: two commands of anti may run at once over one project, as an
   editor that checks each save beside a build. No file is therefore
   written in place, by T1343 of docs/audit/tests-findings.md. Every file
   that anti writes itself goes through this function or
   files_copy_program, and the test `one_writer` holds that.

   DESIGN: a path that is a symbolic link becomes a plain file, and the
   file the link leads to keeps its bytes. A project from outside may hold
   its anti.lock or a file of build/ as a link to a file of the user, and
   its anti.toml chooses a part of the text that anti writes there. */
bool files_replace(const char *path, const struct text *bytes);

/* files_replace, which also prints that path cannot be written when it
   fails. */
bool files_replace_or_say(const char *path, const struct text *bytes);

/* files_replace_or_say of a source, where a path that is a symbolic link
   stays one and the file it leads to takes the bytes.

   DESIGN: `anti fmt` alone calls this, for a source the user names. The
   sources it finds itself go through files_replace: the lexer takes the
   start file of a shell as well, so a link in the src/ of a project from
   outside could turn the write on a file of the user. */
bool files_replace_source(const char *path, const struct text *bytes);

/* Remove each symbolic link that stands where a write of path could go:
   at path, and at a name beside it that adds a suffix to path or puts
   another in place of its last one, as `app.o`, `app.ll` and the bundle
   `app.debug.dSYM` stand beside `app`. In a directory of such a name every
   link goes. A link leaves and the file it leads to stays. A link that
   cannot be removed stays, and the write then goes through it as it would
   through one the user made.

   DESIGN: a project from outside may ship a link under build/ or dist/ to
   a file of the user. antic writes in place and names files of its own
   beside its output, and so do the tools anti runs, so anti removes the
   links before it hands over a path. It does so in these two directories
   alone: with `-o` of antic the path is the user's. */
void files_drop_links(const char *path);

/* The last part of path, after the last `/` or `\\`. Both separators
   count on every host, so a path written on Windows splits the same way
   on the machine that reads it. The result points into path. */
const char *files_base_name(const char *path);

/* Whether s ends with suffix. */
bool files_ends_with(const char *s, const char *suffix);

/* Cut suffix off the end of t when t ends with it. */
void files_cut_suffix(struct text *t, const char *suffix);

/* Whether path names a file or directory that exists. */
bool files_exists(const char *path);

/* A list of paths, one text each. */
struct files_list {
    struct text *items;
    size_t count;
    size_t capacity;
};

/* Append the path of every file under dir, and under every directory
   below it, whose name ends with suffix. The paths are sorted, so a run
   over a tree is the same run everywhere. A directory that does not exist
   adds nothing and is no error. A link to a directory is not followed,
   and a link to a file is listed. Returns false, and prints the path,
   when a directory or an entry of one cannot be read. */
bool files_list_tree(const char *dir, const char *suffix,
                     struct files_list *out);

/* Append the path of every file of dir itself, sorted, as files_list_tree
   does without going below it. */
bool files_list_dir(const char *dir, struct files_list *out);

/* Append the name of every entry of the directory dir to out, without
   `.` and `..`, in the order the system gives. Returns false, and prints
   nothing, when the directory cannot be read, after the names it gave. */
bool files_list_names(const char *dir, struct files_list *out);

/* Free every path of list and its array, and leave list empty. It takes
   a list a failed call of the three above left as well, which holds the
   paths they gave before the failure. */
void files_list_free(struct files_list *list);

#endif
