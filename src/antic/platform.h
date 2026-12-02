#ifndef ANTIC_PLATFORM_H
#define ANTIC_PLATFORM_H

/* The platform layer of antic and anti, which docs/c-guidelines.md names
   under rule 22. Every call that differs between the systems goes through
   it. A path, an argument and the value of a variable are UTF-8 on every
   host, and Windows sees UTF-16 at each of its calls. */

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "text.h"

/* Open the file at path in binary mode, for reading, or for writing when
   writing is true. Writing creates the file or empties the one that is
   there. Returns NULL when it cannot. The caller closes the file with
   fclose. */
FILE *platform_open(const char *path, bool writing);

/* Remove the file at path. Returns false when it cannot. */
bool platform_remove(const char *path);

/* Make path a symbolic link to target, in place of any file there.
   Returns false when it cannot. antic runs no tool of the host for it,
   by T131. */
bool platform_symlink(const char *target, const char *path);

/* The value of the environment variable name, or NULL when it is unset.
   The value stays valid until the program ends, and the caller never
   frees it. A value that is no valid UTF-16 on Windows counts as unset. */
const char *platform_getenv(const char *name);

/* The arguments argv of main as UTF-8, as many as main was given and
   ended by NULL. The list stays valid until the program ends. Windows
   gives main the arguments in the code page of the machine, so they are
   read again as UTF-16. Every other host returns argv. */
char **platform_arguments(char **argv);

/* Whether path is absolute on the host: it starts with `/`, and on
   Windows also with `\` or a drive letter and a colon. A drive without a
   separator names a file on that drive, which no directory can be put
   before. */
bool platform_path_is_absolute(const char *path);

/* Append the path of path relative to the directory directory. Both are
   absolute and separate their parts with '/', and neither holds `.` or
   `..`. Returns false when the two stand on different roots, a drive or a
   share of Windows, and no relative path joins them. */
bool platform_path_relative(struct text *out, const char *path,
                            const char *directory);

/* The last separator of the directories of path, or NULL when it has
   none: `/` on every host, and `\` as well on Windows. */
const char *platform_last_separator(const char *path);

/* The file name of path, after its last separator by
   platform_last_separator, or path itself when it has none. Every part of
   antic and anti that splits a path takes this or that function, so a
   Windows path splits at `\` everywhere, M335. */
const char *platform_file_name(const char *path);

/* Whether the file name of path is a suffix alone, as `.antl` is: a dot
   that starts the name and no other dot. A file of that name has no
   name, and every part of antic and anti that takes the kind of a file
   from its suffix refuses it, by Q8 of "Answers of 2026-11-10" in
   docs/decisions.md. */
bool platform_suffix_alone(const char *path);

/* The separator of the paths the host's own programs read: `\` on
   Windows and `/` elsewhere. */
char platform_separator(void);

/* Whether path names a directory. */
bool platform_directory_exists(const char *path);

/* Hand the name of each entry of the directory at path to each, without
   `.` and `..`, in the order the system gives. Returns false when the
   directory cannot be read, and when the system fails part of the way,
   after the names it gave. */
bool platform_list_directory(const char *path,
                             void (*each)(void *context, const char *name),
                             void *context);

/* Append the directory that holds the running executable to out, without
   a trailing separator. Returns false when the system does not say where
   the executable is. */
bool platform_self_directory(struct text *out);

/* Append the absolute form of path to out, with each part separated by
   `/`. The directory that holds path must exist, and path itself need
   not. A POSIX host resolves symbolic links, and Windows resolves `.` and
   `..` by name as it does for every path. */
bool platform_absolute_path(const char *path, struct text *out);

/* Name the tool that starts every message of the layer: antic, unless
   the tool that runs gives its own name before it calls the layer. R163
   of "Rules of 2026-10-13" named the message of a program the process
   functions cannot start, and the test `message_forms` refuses a message
   of the layer that names antic itself. */
void platform_set_tool(const char *name);

/* The tool that platform_set_tool named. The end of a run whose memory
   ran out in alloc.c names it as well, by Q3 of "Answers of 2026-11-09,
   third set", since anti runs the code of antic in its own process. */
const char *platform_tool(void);

/* Put the standard output into binary mode on Windows. Elsewhere it does
   nothing. */
void platform_binary_stdout(void);

/* Run the program argv[0], found through PATH when it contains no '/',
   with the NULL-terminated argument list argv. Return its exit status, or
   -1 when it could not start or ended by a signal. The program inherits
   standard output and standard error. */
int platform_run(const char *const argv[]);

/* Run a program as platform_run does, with directory as its working
   directory, where every relative path of its arguments then starts. A
   relative argv[0] with a separator names the program from directory as
   well, and a bare name is found through PATH. */
int platform_run_in(const char *directory, const char *const argv[]);

/* Run a program as platform_run does and append its standard output to
   out. */
int platform_capture(const char *const argv[], struct text *out);

/* Run a program as platform_run does and append its standard error to
   out. The program inherits standard output. */
int platform_capture_errors(const char *const argv[], struct text *out);

/* DESIGN: antic and anti run their work on a thread with a stack of 64 MB
   on every host, so the compiler owns its stack. The main thread has 8 MB
   on Linux and 1 MB on Windows, and a tree as deep as the library format
   allows, ANTL_TREE_DEPTH_MAX, needs 8 to 10 MB in a debug build under
   the sanitizers. See "Compiler behaviour" in docs/decisions.md. */
#define PLATFORM_WORK_STACK ((size_t)64 << 20)

/* Run work(context) on a new thread with a stack of PLATFORM_WORK_STACK
   bytes, and wait for it to end. Returns false, with a message on
   standard error, when the thread cannot start. A wait that fails ends
   the process with status 1 after its message, since the thread may
   still run on the memory of the caller. */
bool platform_run_on_stack(void (*work)(void *context), void *context);

#if defined(_WIN32)
/* The UTF-16 of text, or NULL when text is no valid UTF-8. The caller
   frees the result with free. The layer of anti converts with it. */
wchar_t *platform_widen(const char *text);
#endif

/* Take a line that a program wrote, with its newline and ended true. With
   ended false it is the start of a line the program has not ended yet.
   Give true to take that start, and the rest of the line comes on its own.
   Give false to leave it, and it comes again with what follows it. A last
   line without a newline comes with ended true. */
typedef bool platform_line_fn(void *context, const char *line, size_t length,
                              bool ended);

#if !defined(_WIN32)
/* Run a program as platform_run does, with the environment variable name
   set to value, and hand what it writes on its standard error to each, line
   by line. Standard output stays the one of the tool. Windows has no
   caller: anti symbols leaves the symbolizing of a report to
   AddressSanitizer there. */
int platform_run_lines(const char *const argv[], const char *name,
                       const char *value, platform_line_fn *each,
                       void *context);
#endif

#endif
