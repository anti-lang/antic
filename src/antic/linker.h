#ifndef ANTIC_LINKER_H
#define ANTIC_LINKER_H

/* The interface of linker.c: the command lines of the links of each target
   and the facts about the host they need. */

#include <stdbool.h>
#include <stddef.h>

#include "antic.h"
#include "cpu.h"
#include "shared.h"
#include "target.h"
#include "text.h"

/* The files of a link and the facts about the host that the command line
   needs. */
struct link_inputs {
    const char *object;
    const char *executable;
    const char *runtime;        /* the directory of the runtime archive */
    const char *sdk_path;       /* macOS: xcrun or frameworks */
    const char *sdk_version;    /* macOS: its version */
    const char *crt_dir;        /* Linux: the directory that holds Scrt1.o */
    const char *const *extra;   /* object files and archives to link */
    size_t extra_count;
    enum linker linker;
    enum cpu_level cpu;         /* the level of the runtime to link */
    const char *sysroot;        /* lld: <runtime>/sysroot/<target> */
    const char *lld_dir;        /* lld: bin/ of the runtime archive */
    const char *const *frameworks; /* macOS: -framework */
    size_t framework_count;
    /* DESIGN: -g keeps the debug sections. Without it every link strips
       them, because the only source of them would be the C library of the
       target. No line of Anti would be in them. */
    bool debug;
    /* The program loads anti.raylib. Linux: -l of link_raylib_linux. */
    bool raylib;
    /* DESIGN: a Linux program links dynamically against glibc when it
       loads anti.raylib, whose libraries are built against it, or under
       --memory-checks. Every other Linux program
       links statically against musl. A shared library of such a module
       links against the glibc sysroot and the glibc runtime. */
    bool glibc;
    /* --memory-checks: link the runtime of AddressSanitizer that the
       runtime archive holds beside the native libraries. */
    bool memory_checks;
    /* macOS with --memory-checks: the absolute directory of that
       runtime, where the program finds it at run time. */
    const char *rpath;
    /* --lto: object is bitcode, and the link takes the runtime as
       bitcode of the mode. */
    enum lto lto;
    /* Mach-O: the absolute directory of the executable, which -oso_prefix
       removes from the path of the LTO object in the debug map, or of the
       object under --lto none, or NULL. driver.h gives the reason. */
    const char *debug_map_root;
    /* objects_root of the options, absolute, or NULL. */
    const char *objects_root;
    /* The dev objects of the standard library in the runtime archive. */
    const char *const *std_objects;
    size_t std_object_count;
};

/* DESIGN: a macOS link of --lto with -g keeps the objects that the LTO of
   ld64.lld writes in the directory <executable>LINK_LTO_OBJECTS_SUFFIX.
   Mach-O leaves the debug information in the objects, and the program
   names them by path. */
#define LINK_LTO_OBJECTS_SUFFIX ".lto"


/* The suffixes of the object files and archives that antic passes to the
   linker. */
#define LINK_OBJECT_SUFFIX ".o"
#define LINK_ARCHIVE_SUFFIX ".a"
#define LINK_COFF_OBJECT_SUFFIX ".obj"
#define LINK_COFF_ARCHIVE_SUFFIX ".lib"

enum { LINK_MAX_STRINGS = 17 };

/* A linker command line. The arguments that it builds live in strings,
   and argv holds the fixed arguments and every extra input. */
struct link_command {
    const char **argv;
    size_t argc;
    size_t capacity;
    struct text strings[LINK_MAX_STRINGS];
    size_t string_count;
};

/* Build the command line that links in->object for target t. argv ends
   with NULL. */
void link_command(struct link_command *c, enum target t,
                  const struct link_inputs *in);

/* Release the strings and the argument list of c. */
void link_command_free(struct link_command *c);

/* The files that name the exports of a shared library, NULL when absent.
   The .def file is the one of a DLL. */
struct shared_options {
    const char *def_file;
    /* macOS: the file of the exported symbols. Only the export
       functions and anti_licenses stand in it, so a shared library for
       C shows the documented surface and no name of the runtime. */
    const char *exported_file;
};

/* Build the command line of a shared library of in->object at
   in->executable. */
void link_shared_command(struct link_command *c, enum target t,
                         const struct link_inputs *in,
                         const struct shared_options *s);

/* Build the llvm-ar command line that writes archive from the members. */
void link_archive_command(struct link_command *c, enum target t,
                          const char *llvm_ar, const char *archive,
                          const char *const *members, size_t count);

/* Append the command line that links a C program main.c with the static
   library, as antic prints it, or for Windows the libraries of that line
   alone.
   A library that holds anti.regex names the glue of the runtime and
   PCRE2 after it, which the archive never holds, as the link of an
   executable takes them. A library of --memory-checks names the checked
   object of the runtime before the runtime library and AddressSanitizer
   after it. */
void link_line(struct text *out, enum target t, const char *library,
               const char *runtime, enum cpu_level cpu, bool regex,
               bool memory_checks);

/* The most files that link_runtime_files gives. */
enum { LINK_RUNTIME_FILES = 3 };

/* Append to files the path of each file of the runtime that the link of
   in for target t takes, the runtime library first and then the checked
   files of --memory-checks, and return their number. in gives the fields
   that driver_link_runtime sets. The caller frees every text. */
size_t link_runtime_files(struct text files[LINK_RUNTIME_FILES],
                          enum target t, const struct link_inputs *in);

/* Append the path of the runtime as bitcode of mode for target t at level
   cpu below runtime. */
void link_runtime_bitcode(struct text *out, const char *runtime, enum target t,
                          enum cpu_level cpu, enum lto mode);

/* The native library of `anti.regex`, PCRE2 as src/native/ names it, and
   the runtime library of its glue, which src/native/pcre2.cmake builds
   beside it. */
#define NATIVE_PCRE2 "pcre2-8"
#define NATIVE_REGEX_GLUE "anti_rt_regex"
/* The native libraries of `anti.raylib`, as src/native/ names them.
   raylib calls miniaudio, so miniaudio follows it on a link. */
#define NATIVE_RAYLIB "raylib"
#define NATIVE_MINIAUDIO "miniaudio"
/* The import libraries of the DLLs that raylib calls on Windows, without
   their suffix .lib. */
extern const char *const link_raylib_windows[];
#define LINK_RAYLIB_WINDOWS_COUNT 4
/* The libraries of the glibc sysroot that raylib and miniaudio need on
   Linux, without their prefix lib. */
extern const char *const link_raylib_linux[];
#define LINK_RAYLIB_LINUX_COUNT 6

/* Append word in the quotes of a shell of os, which holds no path of Windows
   with a `"`. */
void link_quoted(struct text *out, enum target_os os, const char *word);

/* Append the frameworks, a list of names one per line, to the line of
   link_line for a macOS target, each as -framework <name> after a space.
   Another target takes none. */
void link_line_frameworks(struct text *out, enum target t,
                          const char *frameworks);

/* Append what the line of link_line names after it for a library that
   holds anti.raylib: raylib and miniaudio of the runtime archive, then
   the frameworks on macOS, a list of names one per line, the libraries of
   link_raylib_linux on Linux and the import libraries of
   link_raylib_windows on Windows. Each item starts with a space. */
void link_line_raylib(struct text *out, enum target t, const char *runtime,
                      const char *frameworks);

/* DESIGN: the runtime archive carries the runtime of AddressSanitizer
   of the pinned clang in lib/<target>/, under the names compiler-rt
   gives it. macOS links the dynamic library and finds it at run time
   through an rpath to that directory. Linux links the static archives
   into a program of the glibc mode, whose symbols the list of .syms
   exports, and libunwind.a gives the runtime _Unwind_Backtrace and
   _Unwind_GetIP, which glibc does not. Windows links the import library
   and the thunk, and the DLL stands beside the program. CMakeLists.txt
   copies the same names. */
#define MEMCHECK_MACOS_DYLIB "libclang_rt.asan_osx_dynamic.dylib"
#define MEMCHECK_LINUX_ARCHIVE "libclang_rt.asan.a"
#define MEMCHECK_LINUX_STATIC "libclang_rt.asan_static.a"
#define MEMCHECK_LINUX_SYMS "libclang_rt.asan.a.syms"
#define MEMCHECK_LINUX_UNWIND "libunwind.a"
#define MEMCHECK_WINDOWS_LIB "clang_rt.asan_dynamic.lib"
#define MEMCHECK_WINDOWS_THUNK "clang_rt.asan_dynamic_runtime_thunk.lib"
#define MEMCHECK_WINDOWS_DLL "clang_rt.asan_dynamic.dll"

/* DESIGN: a program of musl links mimalloc of the runtime archive, which
   replaces the allocator of musl. Eddie decided on 2026-10-08 to measure
   it and adopt it if it won, under the rule of "Decisions" in
   docs/work-order-llvm-optimization.md. The library stands beside the
   runtime of each level, lib/<target>/<level>/, since every program of
   the mode links it as it links the runtime. src/native/mimalloc.cmake
   writes the same name. The glibc mode keeps the allocator of glibc, and
   --memory-checks, which links in that mode, the one of
   AddressSanitizer. See the entry on the allocator of musl under
   "Libraries and runtime" in docs/decisions.md. */
#define MUSL_ALLOCATOR "libmimalloc.a"

/* Append the path of the file name of the runtime of AddressSanitizer
   for target t below runtime. With glibc it lies in the directory of
   the glibc mode. */
void link_memcheck_file(struct text *out, const char *runtime, enum target t,
                        bool glibc, const char *name);

/* Append the path of the native library name of target t below runtime,
   which stays at the default level of the target. */
void link_native_library(struct text *out, const char *runtime, enum target t,
                         const char *name);

/* Append the path of the import library name.lib in the sysroot of the
   Windows target t below runtime. */
void link_windows_import_library(struct text *out, const char *runtime,
                                 enum target t, const char *name);

/* The flavour of lld that links for target t, a program of
   <runtime>/RUNTIME_BIN_DIR/ without the suffix of the host. */
const char *link_lld_flavour(enum target t);

/* Append the path, relative to the sysroot of target t, of the file whose
   presence shows that the sysroot is complete. With glibc it is the
   sysroot of the glibc mode. */
void link_sysroot_marker(struct text *out, enum target t, bool glibc);

/* The directories that may hold the glibc start files for a Linux target,
   in the order of search, ending with NULL. */
const char *const *link_crt_dirs(enum target t);

#endif
