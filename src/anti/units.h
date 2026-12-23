#ifndef ANTI_UNITS_H
#define ANTI_UNITS_H

/* The interface of units.c: the modules of a run over the sources of a
   project in the order of their imports, the options every compile of
   the run starts from, and the names of the `link framework` and `link
   linux` lines of the library files a compile imports. */

#include <stdbool.h>
#include <stddef.h>

#include "cpu.h"
#include "driver.h"
#include "target.h"
#include "text.h"

/* One module of a run over the sources of a project. `anti check`,
   `anti doc`, `anti build` and `anti test` read the same list. */
struct unit {
    const char *source;
    struct text found;          /* the bytes of source in a unit that
                                   units_add_imported adds, else empty */
    struct text path;           /* the module path */
    struct text library;        /* the interface file of the work directory */
    struct text *imports;       /* the module path of each import */
    size_t import_count;
    char **tests;               /* the names its `tests` block declares */
    size_t test_count;
    bool parsed;                /* the lexer and the parser took it */
    bool has_main;              /* the module declares `fn main` */
};

/* The path of the file at dir/<module as directories><suffix>, with every
   directory above it made. */
bool unit_file(const char *dir, const char *module, const char *suffix,
               struct text *out);

/* Read one module: its path, its imports, its tests and whether the front
   end's first two passes took it. work names the directory of the
   interface file, and NULL leaves that path empty for a caller that names
   its own. A file the parser refuses reports here, and
   no pass below sees it, so no message is printed twice. Returns false
   when the file cannot be read or names no module path. The caller frees
   out with unit_free, whether the read succeeded or not. */
bool unit_read(const char *source, const char *const *roots,
               size_t root_count, const char *work, struct unit *out);

/* Add a unit for every module of the project that a unit of the run
   imports, directly or through another, and that no unit holds. The first
   of roots with a source at the module's path gives it. The added units
   stand behind those of *units, which the call may move, and *count goes
   up by their number. Returns false after a message when the source of a
   module cannot be read. */
bool units_add_imported(struct unit **units, size_t *count,
                        const char *const *roots, size_t root_count,
                        const char *work);

/* Free the path, the imports, the tests and the library path of u. It
   takes a unit of unit_read whether the read succeeded or not. */
void unit_free(struct unit *u);

/* DESIGN: every compile of a run over a project starts from
   unit_options, so what each call carries stands once: the search roots,
   the runtime archive, the target with its processor level and the
   package name of `[package]` in the manifest, which a library file
   carries. package is NULL outside a project. Every other field of o is zero. */
void unit_options(struct options *o, const char *package, const char *runtime,
                  const char *const *roots, size_t root_count, enum target target,
                  enum cpu_level cpu);

/* Compile the source of o, which has library set, to the library file
   at o->output, and give its bytes in bytes unless that is NULL. Returns
   false after a message.

   DESIGN: antic hands the bytes over and files_replace writes them, so a
   command that runs at the same time reads the old file or the new one,
   by T1343 of docs/audit/tests-findings.md. */
bool unit_library(const struct options *o, struct text *bytes);

/* Run the driver over o, whose output stands in build/. The links at the
   paths it writes go first, by files_drop_links. Returns the status of
   the driver. */
int unit_run(const struct options *o);

/* Compile the module of o to its object at the path object, and append the
   bytes of the object to bytes. Returns the status of antic, or 1 when the
   object cannot be read or written, with a message.

   DESIGN: antic writes the text, the bitcode and the object of a compile
   in place, and two builds at once would share them. antic therefore
   writes under a name of this process, and the object is replaced as a
   whole, by T1347 of docs/audit/tests-findings.md. */
int unit_object(const struct options *o, const char *object,
                struct text *bytes);

/* The host target at its default processor level, which a run of
   `anti check`, `anti test`, `anti doc` and `anti bind` compiles for.
   Prints the message and returns false on a host antic does not know. */
bool unit_host(enum target *target, enum cpu_level *cpu);

/* Read the package header and the module path of the library file at
   file into the memory pool. This is the one reader of the header of a
   library file in anti. Prints the reason and returns false when the
   file cannot be read or is no library file of this version. */
bool unit_library_header(const char *file, struct arena *arena,
                         struct package *package, const char **module);

/* DESIGN: a binding names the frameworks of Apple's SDK it needs with
   `link framework`. Its library file records them. A link reads them from
   every library file the program reaches and passes them to antic as
   --framework, so a program never names one itself. */
struct unit_links {
    const char *const *frameworks;
    size_t framework_count;
};

/* The names of the `link framework` lines of the library files of search
   and of every library file they import, each once. The list goes into
   arena. Returns false when a library file cannot be read,
   and out then holds no names. */
bool unit_links_read(const struct options *search, struct arena *arena,
                     struct unit_links *out);

/* Pass the names of links to a compile with the options o. */
void unit_links_apply(const struct unit_links *links, struct options *o);

/* Append the module path with every dot turned into `_`, a name that
   stands in one file name. */
void unit_flat_path(const char *module, struct text *out);

/* Whether a and b, two parsed units of one run, hold two modules. Two
   sources of one module path are reported, the source of a first, and
   the result is false, by T463 of docs/audit/tests-findings.md. A unit
   that did not parse has had its message and passes. */
bool unit_distinct(const struct unit *a, const struct unit *b);

/* The order the modules are compiled in: a module after every module of
   the run that it imports. order holds one index per unit. Two units of
   one module path are reported by unit_distinct, and a cycle among the
   imports has no order: it is reported with the modules on it, the rest
   keep the order the files came in, and the result is false. */
bool unit_order(const struct unit *units, size_t count, size_t *order);

#endif
