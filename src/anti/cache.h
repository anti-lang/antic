#ifndef ANTI_CACHE_H
#define ANTI_CACHE_H

/* The interface of cache.c: the keys of the files that `anti build` and
   `anti test` keep in the build directory of a mode between runs. */

#include <stdbool.h>

#include "cpu.h"
#include "driver.h"
#include "inputs.h"
#include "target.h"
#include "text.h"

/* The key of a cached output stands beside it, under its name and this
   suffix. */
#define CACHE_KEY_SUFFIX ".key"

/* What decides one output of the cache beside its input. The addendum
   names the version of the compiler and the target. The level joins them
   because it decides the instructions, and debug because it decides the
   lines. strict is --warnings-as-errors, which decides whether a warning
   stops the file, and checked is --memory-checks, which decides whether
   the object carries the checks. tests is --tests, which keeps the
   `tests` block of a source. */
struct cache_flags {
    enum target target;
    enum cpu_level cpu;
    bool debug;
    bool strict;
    bool checked;
    bool tests;
};

/* Every function below that puts a file into a key notes the file in in, by
   inputs.h, where in is not NULL. */

/* Append the first line of the key of one output to out: the digest of
   input, which is a file of kind, the version of the compiler and the
   flags f. */
void cache_key(struct inputs *in, enum input_kind kind, const char *input,
               const struct cache_flags *f, struct text *out);

/* Whether the output stands and the key beside it is key. */
bool cache_holds(const char *output, const struct text *key);

/* Forget the key of an output, so a compile that fails halfway leaves no
   key that the next run would trust. */
void cache_drop(const char *output);

/* Write key beside the output. Returns false when it cannot be written. */
bool cache_store(const char *output, const struct text *key);

/* cache_holds of a library file or an object of a module, whose key ends
   with the digest of the file, which hex takes. A key without it, or with
   that of other bytes, does not hold. */
bool cache_holds_output(const char *output, const struct text *key,
                        char hex[65]);

/* cache_store of such a file with its bytes, whose digest follows the key
   and goes into hex. Returns false with a message when a file noted in in
   is not what the compile read, and stores no key then.

   DESIGN: the file and its key take two renames, so two builds that run
   at once over two versions of a source could leave the older file under
   the newer key. The digest is that of the bytes this process wrote and
   not of the file that stands, by T1345 and T1347 of
   docs/audit/tests-findings.md.

   PERF DECISION: a build with nothing to do reads and hashes every object
   again, without the file of digests of cache_runtime. The 155 objects of
   a project of 150 modules hold 4.1 MB, and the file of digests is one of
   the user, which would grow by a line for every object of every project. */
bool cache_store_output(const char *output, const struct text *key,
                        const struct text *bytes, struct inputs *in,
                        char hex[65]);

/* cache_holds of a program, whose key ends with a line `output <digest>
   <path>` for each file of its link, with the path below the directory of
   the program. A key does not hold when it has no such line, or when a file
   is missing or has other bytes. The program and the files beside it then
   come from one link. */
bool cache_holds_files(const char *program, const struct text *key);

/* Append that line of the file at path, by the name name, to out. Returns
   false with a message when the file cannot be read. */
bool cache_file_line(const char *path, const char *name, struct text *out);

/* Append `<label> <path> <digest>` of the built file at path to out. Returns
   false with a message when the file cannot be read. */
bool cache_file(struct inputs *in, const char *label, const char *path,
                struct text *out);

/* Append to out a line `import <path> <digest>` for every library file
   that library reaches through its imports, and for every library file
   that search names, apart from library itself. search holds the roots,
   the target and the library files of the walk, and its own list of
   library files is replaced by library and that list. Returns false when
   one cannot be read.

   DESIGN: decision 15 of "Decisions of 2026-10-11", by defect 10 of
   docs/audit/anti-tool.md. The key of a library file was over its own
   source, so a module whose import changed its interface was not checked
   again, and its object kept the layout of a struct that had grown. */
bool cache_imports(struct inputs *in, const struct options *search,
                   const char *library, struct text *out);

/* cache_imports without a message, for the check of a library file that a
   run cached. A check that fails compiles the file again, by Q5 of
   "Answers of 2026-11-11" in docs/decisions.md: the run loses nothing,
   and the compile names a file that it cannot read. */
bool cache_imports_quietly(const struct options *search, const char *library,
                           struct text *out);

/* Append to out the line `archive <path> <digest>` of every archive and
   object of the runtime archive at runtime that a link of target t at
   level cpu may take, with the path below the archive, or the line
   `runtime none` where runtime is NULL. A program links them, so its key
   names them. Returns false with a message when one cannot be read.

   DESIGN: Q2 of "Answers of 2026-11-07" in docs/decisions.md. The key
   named the runtime by the digest of libanti_rt.a alone, and the native
   libraries by the version of the compiler, so a changed pin of raylib
   kept a program linked against the old libraylib.a. The files are those
   of lib/<target>/ itself, the native libraries among them, of
   lib/<target>/<level>/ and below it, the runtime, its bitcode and
   mimalloc, and of the library directory of the sysroot of the target,
   in the glibc mode of Linux as well. Which of them a link takes is known
   after the link alone, so the key names every one the link may take. */
bool cache_runtime(struct inputs *in, const char *runtime, enum target t,
                   enum cpu_level cpu, struct text *out);

#endif
