#ifndef ANTIC_DRIVER_PARTS_H
#define ANTIC_DRIVER_PARTS_H

/* The inside of the driver, which its files share. driver.c reads and
   writes the files of a compilation and runs it: the front end, lowering,
   the passes, the back end, opt and llc, and the library file, the
   header and the interface it writes. driver_link.c plans and runs the
   link of a program: the facts of the target, Apple's SDK, the Windows
   paths and the native libraries. driver_search.c finds the library files
   of the imports and loads them in order. driver_library.c writes a
   library for C and the copy of the package header. No other file includes this one. */

#include <stdbool.h>
#include <stddef.h>

#include "arena.h"
#include "driver.h"
#include "ir.h"
#include "linker.h"
#include "text.h"

struct interface;

#define ASSEMBLY_SUFFIX ".s"

/* What a compilation writes beside the assembly. A library for C has a
   name, a header and a package header copy. A linked binary has the
   licence notice and the C names of its export fns. */
struct extras {
    struct text name;
    struct text header;
    struct text package;
    struct text notice;
    struct text exports;
    /* The program holds `anti.regex`, so the link adds PCRE2. */
    bool regex;
    /* The program holds `anti.math`, so its notice names musl, whose
       libm the runtime carries. */
    bool math;
    /* The program loads the library file of `anti.raylib`, so the link
       adds raylib, miniaudio and the system libraries of raylib. The
       names of the `link framework` lines of that file follow, one per line, since the file is freed before the
       link. */
    bool raylib;
    struct text frameworks;
    /* The packages of the licence notice: the interface of the compiled
       module and the library files it loaded. own is NULL where nothing
       links. The library files stand here in every run of the back end,
       which reads from them which native libraries the program links. The back end writes the notice once the program's link mode
       is known, since a program of musl names more packages. */
    const struct interface *own;
    const struct interface *const *libraries;
    size_t library_count;
    /* The object is a program: its module has main and the build links
       it. back_end decides it, and the back end of LLVM writes the
       tables of a program and the entry only then. */
    bool program;
    /* The dev objects of the standard library that the link of a program in
       dev mode takes from the runtime archive, whose paths the list owns, and
       the message about the modules without one, which antic writes when the
       link fails. */
    struct text *std_objects;
    size_t std_object_count;
    struct text std_missing;
};

/* A list of paths that grows as it is filled. */
struct paths {
    const char **items;
    size_t count;
    size_t capacity;
    /* The last file holds `anti.lang`, which no import of the compilation
       reaches. driver_find_libraries sets it. */
    bool lang_last;
};

/* The texts behind the facts of a link. */
struct link_facts {
    struct text sdk_path;
    struct text sdk_version;
    struct text crt_dir;
    struct text sysroot;
    struct text lld_dir;
    struct text rpath;
    /* The absolute form of debug_map_root of the options, by the rule of
       ld64.lld, which resolves the links of -oso_prefix. */
    struct text debug_map_root;
    /* The object of a link of --lto none with a debug_map_root, in the
       same absolute form. */
    struct text object;
    /* The frameworks of the link: those of the command line, then those of
       anti.raylib, each once. The names of the module stand in the text. */
    struct text framework_names;
    const char **frameworks;
};

/* The libraries a link takes after its objects for the bundled modules
   the program holds, with the texts of their paths. */
#define DRIVER_NATIVE_MAX 8
struct native_inputs {
    struct text files[DRIVER_NATIVE_MAX];
    size_t count;
};

/* DESIGN: a Windows link runs in the directory of its output. The object
   files, the PDB and the output are named relative to that directory, and
   so is a runtime archive given by a relative path. lld-link and link.exe
   record the path of every object and the whole command line in the PDB.
   The PDB goes into the symbols archive of a release, and a path of the
   build in it would ship. An absolute runtime archive, such as
   the one of an install, stays as given, and so do its linker and its
   sysroot. */
struct windows_link {
    struct arena arena;
    struct text directory;      /* where the link runs, empty for here */
    struct text base;           /* the absolute form of that directory */
};

struct interface;
struct ir_module;
struct module;
struct types;

/* driver.c */

bool driver_read_bytes(const char *path, struct text *out);
bool driver_read_bytes_quietly(const char *path, struct text *out);
bool driver_write_file(const char *path, const struct text *content);
bool driver_file_exists(const char *path);
/* Write text, the LLVM IR of the back end, to <base>.ll, and run opt and
   llc of llvm_run.c on it into output: the object, or the assembly under
   -S. The tools come from --opt and --llc, or from bin/ of the runtime
   archive, and nowhere else. <base>.ll and <base>.bc are deleted
   afterwards unless --keep-llvm. */
bool driver_compile_llvm(const struct options *o, const struct text *text,
                         const char *base, const char *output);

/* driver_link.c */

/* The tool name of bin/ of the runtime archive, with the suffix of the
   host, or NULL with a message when the archive lacks it. path holds the
   text. */
const char *driver_archive_tool(const struct options *o, const char *name,
                                struct text *path);
void driver_link_facts_free(struct link_facts *f);
/* Whether the program links the C library of musl, and with it mimalloc:
   a program for Linux that lld links outside the glibc mode. */
bool driver_links_musl(const struct options *o, const struct extras *extras);
void driver_link_runtime(const struct options *o, const struct extras *extras,
                         struct link_inputs *in);
bool driver_link_inputs_of(const struct options *o, const struct extras *extras,
                           const char *object, const char *executable,
                           struct link_inputs *in, struct link_facts *f);
bool driver_windows_link_paths(struct windows_link *w, struct link_inputs *in,
                               const char **def_file);
void driver_windows_link_free(struct windows_link *w);
bool driver_run_link(const struct windows_link *w,
                     const struct link_command *c);
/* Whether the native libraries of the bundled modules the program holds
   link at the level of o, or false with the message of native_level. A
   static library for C asks before it writes its archive, and
   driver_native_inputs before a link. */
bool driver_natives_fit(const struct options *o, const struct extras *extras);
bool driver_native_inputs(const struct options *o, const struct extras *extras,
                          struct native_inputs *natives, const char ***out,
                          size_t *count);
void driver_native_free(struct native_inputs *natives);
/* Note in extras the dev object of each module of the standard library among
   the count libraries, whose files are paths. */
void driver_std_objects(const struct options *o,
                        const struct interface *const *libraries,
                        const char *const *paths, size_t count,
                        struct extras *extras);
bool driver_link_program(const struct options *o, const char *object,
                         const char *executable, const struct extras *extras);

/* driver_search.c */

void driver_add_path(struct paths *p, const char *path);
const char **driver_libraries_with_input(const struct options *o);
/* The library files that o names and the ones that the imports of tree
   reach. module names the module being checked, which sees `anti.lang`
   without an import, or is NULL for a build of library files. */
bool driver_find_libraries(const struct options *o, const struct module *tree,
                           const char *module, struct arena *arena,
                           struct paths *out);
/* Read the files of paths into program and out, each after the ones it
   imports. before_lang, unless it is NULL, takes the counts of program
   before the last file, which paths->lang_last names as `anti.lang`. Unless
   whole is set, paths keeps only the files that the module reaches by its
   imports, or that its first file reaches where tree is NULL. */
bool driver_load_libraries(struct paths *paths, bool whole, const char *module,
                           const struct module *tree, const char *input,
                           struct arena *arena, struct types *types,
                           struct ir_module *program,
                           const struct interface **out,
                           struct ir_mark *before_lang);

/* driver_library.c */

bool driver_build_c_library(const struct options *o, const char *object,
                            const char *base, const struct extras *extras);

#endif
