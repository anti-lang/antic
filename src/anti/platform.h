#ifndef ANTI_PLATFORM_H
#define ANTI_PLATFORM_H

/* The interface of platform.c, the platform layer of anti, which
   docs/c-guidelines.md names under rule 22: the calls that differ
   between the systems and that antic does not make. A path is UTF-8 on
   every host, and Windows sees UTF-16 at each of its calls, as in the
   layer of antic. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* The platform layer of antic, which anti calls as well. */
#include "../antic/platform.h"

/* What a path names. A link is a symbolic link, and on Windows any
   reparse point, which a junction is as well. */
enum platform_kind {
    PLATFORM_MISSING,
    PLATFORM_FILE,
    PLATFORM_DIRECTORY,
    PLATFORM_LINK,
    PLATFORM_UNREADABLE
};

/* What path names. With follow set a link counts as what it leads to,
   and as PLATFORM_MISSING when that is nothing, so PLATFORM_LINK comes
   only without follow. PLATFORM_MISSING means nothing is there and
   PLATFORM_UNREADABLE that the system did not say. */
enum platform_kind platform_kind(const char *path, bool follow);

/* Open path for reading when it names a regular file, through every
   link, and return NULL for anything else: a directory, a device, a FIFO
   or a socket. The open itself does not wait, so a FIFO with no writer
   is refused at once. A path that an input names, such as the object
   file of a debug map, is read through it, because /dev/zero would give
   bytes without end and a pipe would wait for a writer. The caller
   closes the stream with fclose. */
FILE *platform_open_file(const char *path);

/* Make the directory path, whose parent exists. Returns true when it was
   made or something of that name is there already. */
bool platform_make_dir(const char *path);

/* Remove what path names without following it: a file, a link or an
   empty directory. Windows removes a file marked read-only as well.
   Returns false when it cannot. */
bool platform_remove_entry(const char *path);

/* Give the file or directory from the name to. Returns false when it
   cannot. A to that exists is replaced on POSIX and refused on Windows,
   as rename of the C library does on each. */
bool platform_rename(const char *from, const char *to);

/* Give the file from the name to, replacing a file that has it, on every
   host. Returns false when it cannot. */
bool platform_replace(const char *from, const char *to);

/* platform_replace for a program that anti writes into dist/, which a
   process may be running. A process that runs the old program keeps it
   until it ends. On Windows it also replaces a program that another
   process holds mapped, and the holder keeps the old file until it lets
   go. A program mapped as an
   image is first moved aside, to its name with PLATFORM_OLD_SUFFIX, and
   then deleted. One that cannot be deleted yet stays there until the
   next call for the same name removes it. Returns false when it cannot,
   and to then stays as it was. */
bool platform_replace_program(const char *from, const char *to);

/* The suffix of the name a program that platform_replace_program
   replaces on Windows takes for a moment. */
#define PLATFORM_OLD_SUFFIX ".old"

/* What tells one state of a file from another without reading it: its
   size, its time of change in nanoseconds and the identity of the file,
   the device and the inode on POSIX and the volume and the file index on
   Windows. */
struct platform_identity {
    uint64_t size;
    int64_t changed;
    uint64_t device;
    uint64_t file;
};

/* Fill out with the identity of the regular file path, through every
   link. Returns false when path names no regular file or the system does
   not say. */
bool platform_identity(const char *path, struct platform_identity *out);

/* Whether a and b are the same state of the same file. */
bool platform_same_identity(const struct platform_identity *a,
                            const struct platform_identity *b);

/* Give the file from the second name to, which is not there yet. Both then
   name one file, and a file that later takes the place of one of them
   leaves the other. Returns false when the file system has no such names or
   refuses this one. */
bool platform_link(const char *from, const char *to);

/* A number no other process of this host has at the same time. */
unsigned long platform_process_id(void);

/* Create the file at path and open it for writing in binary mode. Returns
   NULL when a file, a directory or a link stands there, whether the link
   leads anywhere or not, and when the file cannot be made. The caller
   closes the file with fclose. */
FILE *platform_open_new(const char *path);

/* Whether a process of this host has the number id. A process that the
   system does not let this one ask about runs. */
bool platform_process_runs(unsigned long id);

/* Append the text of the symbolic link at path to out. Returns false when
   path is no link. Windows answers false for every path. */
bool platform_link_text(const char *path, struct text *out);

/* Give the file to the permissions of the file from. Windows keeps no
   permission bits, so there it does nothing. */
bool platform_copy_permissions(const char *from, const char *to);

/* Append to out the path of the program that platform_run starts for name:
   name itself when it holds a separator, and otherwise the first file of that
   name on PATH that can be run. On Windows a name without a suffix gets
   `.exe`. Returns false when there is none. */
bool platform_find_program(const char *name, struct text *out);

/* Run a program as platform_run does and hand its standard error to each,
   with the environment variable name set to value, as platform_run_lines
   does.

   DESIGN: Windows runs the program as platform_run does, sets no
   variable and hands no line, since Anti's symbolizer reads no PDB and
   would leave every frame of a report raw. There the report keeps the
   frames that AddressSanitizer symbolizes from the PDB of the link. */
int platform_run_symbolized(const char *const argv[], const char *name,
                            const char *value, platform_line_fn *each,
                            void *context);

#endif
