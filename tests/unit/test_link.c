/* Four parts. The command lines of the linker per target and mode, of
   src/antic/linker.c. The names of an Apple SDK, of src/antic/applesdk.c.
   The markers of the notice, which src/rt/license.h alone holds, and the
   notice that src/antic/notice.c writes between them. */

#include "../../src/antic/platform.h"
#include "../binary_stdio.h"
#include "check.h"
#include <stdio.h>
#include <string.h>
#include "antic.h"
#include "applesdk.h"
#include "cpu.h"
#include "linker.h"
#include "notice.h"
#include "rt_abi.h"
#include "text.h"

static const char *const extra_unix[] = {"shapes.o", "libm.a"};
static const char *const extra_windows[] = {"shapes.obj"};

static const struct link_inputs unix_inputs = {
    "prog.o", "prog", "/rt", "/sdk", "15.4", "/usr/lib/x86_64-linux-gnu",
    NULL, 0, LINKER_PLATFORM, CPU_V3, NULL, NULL, NULL, 0, false,
    false, false, false, NULL, LTO_NONE, NULL, NULL, NULL, 0
};

static const struct link_inputs windows_inputs = {
    "prog.obj", "prog.exe", "C:/rt", NULL, NULL, NULL, NULL, 0,
    LINKER_PLATFORM, CPU_V3, NULL, NULL, NULL, 0, false,
    false, false, false, NULL, LTO_NONE, NULL, NULL, NULL, 0
};

static const struct link_inputs extra_inputs = {
    "prog.o", "prog", "/rt", "/sdk", "15.4", "/usr/lib/aarch64-linux-gnu",
    extra_unix, 2, LINKER_PLATFORM, CPU_ARMV8_5, NULL, NULL, NULL, 0, false,
    false, false, false, NULL, LTO_NONE, NULL, NULL, NULL, 0
};

static const struct link_inputs extra_windows_inputs = {
    "prog.obj", "prog.exe", "C:/rt", NULL, NULL, NULL, extra_windows, 1,
    LINKER_PLATFORM, CPU_V3, NULL, NULL, NULL, 0, false,
    false, false, false, NULL, LTO_NONE, NULL, NULL, NULL, 0
};

/* lld of the runtime archive with the sysroot of the target. */
static const struct link_inputs lld_inputs = {
    "prog.o", "prog", "/rt", NULL, "26.5", NULL, extra_unix, 1, LINKER_LLD,
    CPU_V3, "/rt/sysroot/t", "/rt/bin", NULL, 0, false,
    false, false, false, NULL, LTO_NONE, NULL, NULL, NULL, 0
};

static const struct link_inputs lld_windows_inputs = {
    "prog.obj", "prog.exe", "/rt", NULL, NULL, NULL, NULL, 0, LINKER_LLD,
    CPU_V3, "/rt/sysroot/t", "/rt/bin", NULL, 0, false,
    false, false, false, NULL, LTO_NONE, NULL, NULL, NULL, 0
};

/* Build the command line of target t and compare it, joined by spaces.
   The inputs below are shared between the targets, so each link takes the
   default processor level of its own target. */
static void links(enum target t, const struct link_inputs *in,
                  const char *expected)
{
    struct link_inputs at = *in;
    struct link_command c;
    struct text joined = {0};
    size_t i;

    at.cpu = cpu_default(t);
    link_command(&c, t, &at);
    for (i = 0; i < c.argc; i++) {
        text_appendf(&joined, "%s%s", i > 0 ? " " : "", c.argv[i]);
    }
    CHECK(c.argv[c.argc] == NULL);
    CHECK_STR(text_cstr(&joined), expected);
    text_free(&joined);
    link_command_free(&c);
}

/* Join the arguments from the object of the program to the runtime. */
static void linked_objects(struct text *joined, enum target t,
                           const struct link_inputs *in)
{
    struct link_command c;
    bool started = false;
    size_t i;

    text_free(joined);
    link_command(&c, t, in);
    for (i = 0; i < c.argc; i++) {
        if (strcmp(c.argv[i], in->object) == 0) {
            started = true;
        }
        if (started && strstr(c.argv[i], "anti_rt.") != NULL) {
            break;
        }
        if (started) {
            text_appendf(joined, " %s", c.argv[i]);
        }
    }
    link_command_free(&c);
}

/* The dev objects of the standard library follow every object the command line
   names, between the options that make lld take one for an undefined symbol
   alone. A platform linker gets them as they are. [B-1] */
static void std_objects(void)
{
    static const char *const library[] = {"io.o", "lang.o"};
    struct link_inputs unix_lld = lld_inputs;
    struct link_inputs windows_lld = lld_windows_inputs;
    struct link_inputs platform = unix_inputs;
    struct text joined = {0};

    unix_lld.std_objects = library;
    unix_lld.std_object_count = 2;
    windows_lld.std_objects = library;
    windows_lld.std_object_count = 2;
    windows_lld.extra = extra_windows;
    windows_lld.extra_count = 1;
    platform.std_objects = library;
    platform.std_object_count = 2;
    linked_objects(&joined, TARGET_MACOS_ARM64, &unix_lld);
    CHECK_STR(text_cstr(&joined),
              " prog.o shapes.o --start-lib io.o lang.o --end-lib");
    linked_objects(&joined, TARGET_LINUX_X86_64, &unix_lld);
    CHECK_STR(text_cstr(&joined),
              " prog.o shapes.o --start-lib io.o lang.o --end-lib");
    linked_objects(&joined, TARGET_WINDOWS_X86_64, &windows_lld);
    CHECK_STR(text_cstr(&joined),
              " prog.obj shapes.obj /start-lib io.o lang.o /end-lib");
    linked_objects(&joined, TARGET_MACOS_ARM64, &platform);
    CHECK_STR(text_cstr(&joined), " prog.o io.o lang.o");
    text_free(&joined);
}

/* Answer whether the command line holds the argument. */
static bool holds(const struct link_command *c, const char *argument)
{
    size_t i;

    for (i = 0; i < c->argc; i++) {
        if (strcmp(c->argv[i], argument) == 0) {
            return true;
        }
    }
    return false;
}

/* DESIGN: an Anti executable and an Anti shared library carry no debug
   information unless the build asked for it with -g. ELF and Mach-O spell
   the flag that strips it differently, and every link line of those four
   targets without -g carries its spelling.

   COFF is the exception. Every Windows link passes /DEBUG, with -g and
   without it. lld-link writes the PDB of the symbols archive from
   it. What the executable then carries is the CodeView record of the
   debug directory. That record is the build id of a Windows program, and
   it is no debug information. /PDBALTPATH:%_PDB% keeps the path of the machine
   that linked it out of that record, and /pdbsourcepath:. keeps the
   directory of the link out of the file names of the PDB. link.exe knows
   no /pdbsourcepath and never gets it. [B-6] */
static void strips_debug(void)
{
    static const enum target targets[] = {
        TARGET_LINUX_X86_64, TARGET_LINUX_ARM64, TARGET_MACOS_X86_64,
        TARGET_MACOS_ARM64, TARGET_WINDOWS_X86_64, TARGET_WINDOWS_ARM64
    };
    struct shared_options none = {NULL, NULL};
    size_t i;

    for (i = 0; i < sizeof targets / sizeof targets[0]; i++) {
        enum target t = targets[i];
        bool windows = target_info(t)->format == FORMAT_COFF;
        const char *want = target_info(t)->format == FORMAT_ELF ? "--strip-debug"
                                                                : "-S";
        struct link_inputs in = windows ? lld_windows_inputs : lld_inputs;
        struct link_command c;

        link_command(&c, t, &in);
        if (windows) {
            CHECK(holds(&c, "/DEBUG"));
            CHECK(holds(&c, "/PDBALTPATH:%_PDB%"));
            CHECK(holds(&c, "/pdbsourcepath:."));
            CHECK(!holds(&c, "/debug:none"));
        } else {
            CHECK(holds(&c, want));
        }
        link_command_free(&c);

        link_shared_command(&c, t, &in, &none);
        if (windows) {
            CHECK(holds(&c, "/DEBUG"));
            CHECK(holds(&c, "/PDBALTPATH:%_PDB%"));
            CHECK(holds(&c, "/pdbsourcepath:."));
            CHECK(!holds(&c, "/debug:none"));
        } else {
            CHECK(holds(&c, want));
        }
        link_command_free(&c);

        /* -g keeps the debug sections, so the flag goes. The two flags of
           a Windows link do not move, because the PDB stands whether the
           objects carry a line of Anti or not. */
        in.debug = true;
        link_command(&c, t, &in);
        if (windows) {
            CHECK(holds(&c, "/DEBUG"));
            CHECK(holds(&c, "/PDBALTPATH:%_PDB%"));
            CHECK(holds(&c, "/pdbsourcepath:."));
            CHECK(!holds(&c, "/debug:none"));
        } else {
            CHECK(!holds(&c, want));
        }
        link_command_free(&c);

        link_shared_command(&c, t, &in, &none);
        if (windows) {
            CHECK(holds(&c, "/DEBUG"));
            CHECK(holds(&c, "/PDBALTPATH:%_PDB%"));
            CHECK(holds(&c, "/pdbsourcepath:."));
            CHECK(!holds(&c, "/debug:none"));
        } else {
            CHECK(!holds(&c, want));
        }
        link_command_free(&c);

        if (windows) {
            in = windows_inputs;
            link_command(&c, t, &in);
            CHECK(holds(&c, "/DEBUG"));
            CHECK(holds(&c, "/PDBALTPATH:%_PDB%"));
            CHECK(!holds(&c, "/pdbsourcepath:."));
            link_command_free(&c);
            link_shared_command(&c, t, &in, &none);
            CHECK(holds(&c, "/DEBUG"));
            CHECK(!holds(&c, "/pdbsourcepath:."));
            link_command_free(&c);
        }
    }
}

/* The separator of the paths the host's own programs read, `\` on
   Windows and `/` elsewhere. */
#if defined(_WIN32)
#define HOST_SEP "\\"
#else
#define HOST_SEP "/"
#endif

/* An output path written with the separator of the host splits at it.
   The PDB and the import library of a Windows link stand beside the
   output, a dot in the name of a directory is no suffix, and the install
   name of a macOS library is the file name alone. A Windows path split at
   `/` alone gave the PDB out\dir.pdb, M335. */
static void host_separators(void)
{
    struct shared_options none = {NULL, NULL};
    struct link_inputs in;
    struct link_command c;
    struct text out = {0};

    link_pdb_path(&out, "out" HOST_SEP "dir.v2" HOST_SEP "app");
    CHECK_STR(text_cstr(&out), "out" HOST_SEP "dir.v2" HOST_SEP "app.pdb");
    text_free(&out);
    link_pdb_path(&out, "dir.v2" HOST_SEP "app.exe");
    CHECK_STR(text_cstr(&out), "dir.v2" HOST_SEP "app.pdb");
    text_free(&out);

    in = lld_windows_inputs;
    in.object = "geo.obj";
    in.executable = "dir.v2" HOST_SEP "geo";
    in.cpu = cpu_default(TARGET_WINDOWS_X86_64);
    link_shared_command(&c, TARGET_WINDOWS_X86_64, &in, &none);
    CHECK(holds(&c, "/PDB:dir.v2" HOST_SEP "geo.pdb"));
    CHECK(holds(&c, "/IMPLIB:dir.v2" HOST_SEP "geo.lib"));
    link_command_free(&c);

    in = lld_inputs;
    in.object = "geo.o";
    in.executable = "out" HOST_SEP "libgeo.dylib";
    in.extra_count = 0;
    in.cpu = cpu_default(TARGET_MACOS_ARM64);
    link_shared_command(&c, TARGET_MACOS_ARM64, &in, &none);
    CHECK(holds(&c, "@rpath/libgeo.dylib"));
    link_command_free(&c);
}

/* A Windows link runs in the directory of its output, and names each
   path relative to that directory. Two paths on different roots have no
   relative path. */
/* The PDB of a Windows link takes the name of the output with its suffix
   replaced. anti build reads the PDB of its debug link by this name. */
static void pdb_names(void)
{
    static const char *const cases[][2] = {
        {"app.exe", "app.pdb"},
        {"build/app.debug", "build/app.pdb"},
        {"dir.v2/app", "dir.v2/app.pdb"},
        {"plain", "plain.pdb"},
    };
    size_t i;

    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct text out = {0};
        link_pdb_path(&out, cases[i][0]);
        CHECK(strcmp(text_cstr(&out), cases[i][1]) == 0);
        text_free(&out);
    }
}

static void relative_paths(void)
{
    static const char *const cases[][3] = {
        {"/a/b/c/prog.obj", "/a/b/c", "prog.obj"},
        {"/a/b/runtime/lib/anti_rt.lib", "/a/b/tests/w",
         "../../runtime/lib/anti_rt.lib"},
        {"/a//b/x.obj", "/a/b/", "x.obj"},
        {"/x.obj", "/", "x.obj"},
        {"/a", "/a/b/c", "../.."},
        {"C:/w/prog.obj", "C:/w", "prog.obj"},
        {"c:/rt/anti_rt.lib", "C:/w/out", "../../rt/anti_rt.lib"},
        {"//host/share/a/x.obj", "//host/share/b", "../a/x.obj"},
        {"/a/b", "/a/b", "."},
        {"//host", "//host", "."},
    };
    static const char *const apart[][2] = {
        {"C:/w/prog.obj", "D:/w"},
        {"//host/one/x.obj", "//host/two/w"},
        {"//one/share/x.obj", "//two/share/w"},
        {"/a/x.obj", "C:/a"},
    };
    size_t i;

    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct text out = {0};
        CHECK(platform_path_relative(&out, cases[i][0], cases[i][1]));
        CHECK_STR(text_cstr(&out), cases[i][2]);
        text_free(&out);
    }
    for (i = 0; i < sizeof apart / sizeof apart[0]; i++) {
        struct text out = {0};
        CHECK(!platform_path_relative(&out, apart[i][0], apart[i][1]));
        text_free(&out);
    }
}

/* src/rt/platform.h names the runtime entry that src/rt/start.c calls in
   the form that target_mangle writes for each object format, as an
   assembler label, so that the link finds it. */
static void runtime_entry(void)
{
    static const enum target formats[] = {
        TARGET_LINUX_X86_64, TARGET_MACOS_ARM64, TARGET_WINDOWS_X86_64
    };
    struct text start = {0};
    char buffer[4096];
    FILE *f = platform_open(ANTIC_SOURCE_DIR "/src/rt/platform.h", false);
    size_t n;
    size_t i;

    CHECK(f != NULL);
    while (f != NULL && (n = fread(buffer, 1, sizeof buffer, f)) > 0) {
        text_append_bytes(&start, buffer, n);
    }
    if (f != NULL) {
        fclose(f);
    }
    for (i = 0; i < sizeof formats / sizeof formats[0]; i++) {
        struct text symbol = {0};
        struct text quoted = {0};
        target_mangle(&symbol, formats[i], RUNTIME_MODULE, RUNTIME_ENTRY);
        text_appendf(&quoted, "__asm__(\"%s\")", text_cstr(&symbol));
        CHECK(strstr(text_cstr(&start), text_cstr(&quoted)) != NULL);
        text_free(&symbol);
        text_free(&quoted);
    }
    text_free(&start);
}

/* M24 of the second audit: the markers of the notice stand in src/rt/license.h
   alone. Every file that writes or reads a notice takes them from there, so
   the writer and the four readers cannot drift. */
static void runtime_markers(void)
{
    static const char *const files[] = {
        "/src/antic/notice.h", "/src/rt/license.c", "/src/rt/trace.c",
        "/src/anti/licensing.c", "/src/anti/syms.c",
    };
    size_t i;

    CHECK(strcmp(ANTI_NOTICE_BEGIN, "ANTI_LICENSES_BEGIN\n") == 0);
    CHECK(strcmp(ANTI_NOTICE_END, "ANTI_LICENSES_END\n") == 0);
    for (i = 0; i < sizeof files / sizeof files[0]; i++) {
        struct text path = {0};
        struct text source = {0};
        char buffer[4096];
        FILE *f;
        size_t n;
        text_appendf(&path, "%s%s", ANTIC_SOURCE_DIR, files[i]);
        f = platform_open(text_cstr(&path), false);
        CHECK(f != NULL);
        while (f != NULL && (n = fread(buffer, 1, sizeof buffer, f)) > 0) {
            text_append_bytes(&source, buffer, n);
        }
        if (f != NULL) {
            fclose(f);
        }
        if (strstr(text_cstr(&source), "ANTI_LICENSES_") != NULL) {
            fprintf(stderr, "%s spells a marker of the notice\n", files[i]);
            CHECK(false);
        }
        if (strstr(text_cstr(&source), "license.h\"") == NULL) {
            fprintf(stderr, "%s does not include license.h\n", files[i]);
            CHECK(false);
        }
        text_free(&path);
        text_free(&source);
    }
}

/* The runtime and the standard library carry the 0BSD licence, so a
   program owes no attribution for them. */
static void runtime_licence(const char *path)
{
    char buffer[256] = "";
    FILE *f = platform_open(path, false);
    size_t n = 0;

    CHECK(f != NULL);
    if (f != NULL) {
        n = fread(buffer, 1, sizeof buffer - 1, f);
        fclose(f);
    }
    buffer[n] = '\0';
    CHECK(strncmp(buffer, "BSD Zero Clause License", 23) == 0);
}

static void joined(const struct link_command *c, const char *expected)
{
    struct text out = {0};
    size_t i;

    for (i = 0; i < c->argc; i++) {
        text_appendf(&out, "%s%s", i > 0 ? " " : "", c->argv[i]);
    }
    CHECK(c->argv[c->argc] == NULL);
    CHECK_STR(text_cstr(&out), expected);
    text_free(&out);
}

static void shared(enum target t, const struct link_inputs *in,
                   const struct shared_options *s, const char *expected)
{
    struct link_inputs at = *in;
    struct link_command c;
    size_t i;

    at.cpu = cpu_default(t);
    link_shared_command(&c, t, &at, s);
    joined(&c, expected);
    /* No string of the command reads an input the link lacks. A link
       with lld has no crt_dir, and %s of NULL is undefined, which the C
       libraries of macOS and Linux print as (null). */
    for (i = 0; i < c.string_count; i++) {
        CHECK(strstr(text_cstr(&c.strings[i]), "(null)") == NULL);
    }
    link_command_free(&c);
}

/* Libraries for C. llvm-ar writes an archive in the format of the object
   files, and the platform linker a shared library. */
static void libraries(void)
{
    static const char *const members[] = {"geo.o", "geo.package.o"};
    struct shared_options none = {NULL, NULL};
    struct shared_options def = {"geo.def", NULL};
    struct link_inputs in = unix_inputs;
    struct link_inputs win = windows_inputs;
    struct link_command c;
    struct text line = {0};

    link_archive_command(&c, TARGET_MACOS_ARM64, "/tc/llvm-ar", "libgeo.a",
                         members, 2);
    joined(&c, "/tc/llvm-ar --format=darwin qLcs libgeo.a geo.o "
               "geo.package.o");
    link_command_free(&c);
    link_archive_command(&c, TARGET_LINUX_ARM64, "llvm-ar", "libgeo.a",
                         members, 1);
    joined(&c, "llvm-ar --format=gnu qLcs libgeo.a geo.o");
    link_command_free(&c);
    link_archive_command(&c, TARGET_WINDOWS_X86_64, "llvm-ar", "geo.lib",
                         members, 1);
    joined(&c, "llvm-ar --format=coff qLcs geo.lib geo.o");
    link_command_free(&c);

    in.object = "geo.o";
    in.executable = "libgeo.dylib";
    shared(TARGET_MACOS_ARM64, &in, &none,
           "ld -dylib -S -arch arm64 -platform_version macos 11.0 15.4 "
           "-syslibroot /sdk -o libgeo.dylib -dead_strip -install_name "
           "@rpath/libgeo.dylib geo.o "
           "/rt/lib/macos-arm64/armv8.5/libanti_rt.a -lSystem");
    shared(TARGET_MACOS_X86_64, &in, &none,
           "ld -dylib -S -arch x86_64 -platform_version macos 11.0 15.4 "
           "-syslibroot /sdk -o libgeo.dylib -dead_strip -install_name "
           "@rpath/libgeo.dylib geo.o "
           "/rt/lib/macos-x86_64/v3/libanti_rt.a -lSystem");
    in.executable = "libgeo.so";
    shared(TARGET_LINUX_X86_64, &in, &none,
           "ld -shared --exclude-libs ALL --strip-debug --gc-sections -o "
           "libgeo.so geo.o "
           "/rt/lib/linux-x86_64/v3/libanti_rt.a -L/usr/lib/x86_64-linux-gnu "
           "-lc");
    in.executable = "libgeo.so";
    shared(TARGET_LINUX_ARM64, &in, &none,
           "ld -shared --exclude-libs ALL --strip-debug --gc-sections -o "
           "libgeo.so geo.o /rt/lib/linux-arm64/armv8.0/libanti_rt.a "
           "-L/usr/lib/x86_64-linux-gnu -lc");
    win.object = "geo.obj";
    win.executable = "geo.dll";
    shared(TARGET_WINDOWS_ARM64, &win, &def,
           "link.exe /NOLOGO /DEBUG /PDBALTPATH:%_PDB% /ignore:4099 /OPT:REF "
           "/OPT:NOICF /DLL /MACHINE:ARM64 /OUT:geo.dll /PDB:geo.pdb "
           "/DEF:geo.def geo.obj C:/rt/lib/windows-arm64/armv8.2/anti_rt.lib "
           "msvcrt.lib libvcruntime.lib ucrt.lib legacy_stdio_definitions.lib");

    /* lld links the libraries too. A shared library on Linux links no C
       library, whose symbols the process provides. */
    in = lld_inputs;
    in.object = "geo.o";
    in.extra_count = 0;
    in.executable = "libgeo.dylib";
    shared(TARGET_MACOS_ARM64, &in, &none,
           "/rt/bin/ld64.lld -dylib -S -arch arm64 -platform_version macos "
           "11.0 26.5 -syslibroot /rt/sysroot/t -o libgeo.dylib -dead_strip "
           "--icf=safe -install_name @rpath/libgeo.dylib geo.o "
           "/rt/lib/macos-arm64/armv8.5/libanti_rt.a -lSystem");
    in.executable = "libgeo.so";
    shared(TARGET_LINUX_X86_64, &in, &none,
           "/rt/bin/ld.lld -shared --exclude-libs ALL --strip-debug "
           "--gc-sections --icf=safe -o libgeo.so geo.o "
           "/rt/lib/linux-x86_64/v3/libanti_rt.a");
    win = lld_windows_inputs;
    win.object = "geo.obj";
    win.executable = "geo.dll";
    shared(TARGET_WINDOWS_ARM64, &win, &def,
           "/rt/bin/lld-link /NOLOGO /lldmingw /lldignoreenv /NODEFAULTLIB:msvcrt.lib /NODEFAULTLIB:libcmt.lib /NODEFAULTLIB:oldnames.lib /NODEFAULTLIB:uuid.lib /DEBUG /PDBALTPATH:%_PDB% "
           "/pdbsourcepath:. /OPT:REF /OPT:SAFEICF /DLL /Brepro "
           "/MACHINE:ARM64 /OUT:geo.dll /PDB:geo.pdb /DEF:geo.def "
           "/IMPLIB:geo.lib /LIBPATH:/rt/sysroot/t/lib geo.obj "
           "/rt/lib/windows-arm64/armv8.2/anti_rt.lib clang_rt.builtins.lib "
          "ucrtbase.lib ntdll.lib kernel32.lib");
    link_line(&line, TARGET_LINUX_X86_64, "libgeo.a", "/rt", CPU_V3, false,
              false);
    /* The licence stub stands before the runtime library. */
    CHECK_STR(text_cstr(&line),
              "cc main.c libgeo.a "
              "/rt/lib/linux-x86_64/v3/anti_rt_license_stub.o "
              "/rt/lib/linux-x86_64/v3/libanti_rt.a -lpthread -lm");
    text_free(&line);
    /* A program of a lower level links the runtime of that level. */
    link_line(&line, TARGET_LINUX_X86_64, "libgeo.a", "/rt", CPU_V1, false,
              false);
    CHECK_STR(text_cstr(&line),
              "cc main.c libgeo.a "
              "/rt/lib/linux-x86_64/v1/anti_rt_license_stub.o "
              "/rt/lib/linux-x86_64/v1/libanti_rt.a -lpthread -lm");
    text_free(&line);
    link_line(&line, TARGET_MACOS_ARM64, "libgeo.a", "/rt", CPU_ARMV8_5, false,
              false);
    CHECK_STR(text_cstr(&line),
              "cc main.c libgeo.a "
              "/rt/lib/macos-arm64/armv8.5/anti_rt_license_stub.o "
              "/rt/lib/macos-arm64/armv8.5/libanti_rt.a");
    text_free(&line);
    /* A line of Windows names the libraries alone, by Q8 of "Answers of
       2026-10-24": no compiler of the host is the one to name. */
    link_line(&line, TARGET_WINDOWS_ARM64, "geo.lib", "C:/rt", CPU_ARMV8_2, false,
              false);
    CHECK_STR(text_cstr(&line),
              "geo.lib C:/rt/lib/windows-arm64/armv8.2/anti_rt_license_stub.obj "
              "C:/rt/lib/windows-arm64/armv8.2/anti_rt.lib");
    text_free(&line);
    /* A library that holds anti.regex names the glue and PCRE2, which
       the archive never holds, by T146. */
    link_line(&line, TARGET_MACOS_ARM64, "libgeo.a", "/rt", CPU_ARMV8_5, true,
              false);
    CHECK_STR(text_cstr(&line),
              "cc main.c libgeo.a /rt/lib/macos-arm64/libanti_rt_regex.a "
              "/rt/lib/macos-arm64/libpcre2-8.a "
              "/rt/lib/macos-arm64/armv8.5/anti_rt_license_stub.o "
              "/rt/lib/macos-arm64/armv8.5/libanti_rt.a");
    text_free(&line);
    /* The checked files of --memory-checks stand before the glue, since
       patterns.c is one of them. [B-7] */
    link_line(&line, TARGET_MACOS_ARM64, "libgeo.a", "/rt", CPU_ARMV8_5, true,
              true);
    CHECK_STR(text_cstr(&line),
              "cc main.c libgeo.a "
              "/rt/lib/macos-arm64/armv8.5/anti_rt_object_checks.o "
              "/rt/lib/macos-arm64/armv8.5/libanti_rt_checks.a "
              "/rt/lib/macos-arm64/libanti_rt_regex.a "
              "/rt/lib/macos-arm64/libpcre2-8.a "
              "/rt/lib/macos-arm64/armv8.5/anti_rt_license_stub.o "
              "/rt/lib/macos-arm64/armv8.5/libanti_rt.a "
              "/rt/lib/macos-arm64/libclang_rt.asan_osx_dynamic.dylib "
              "-Xlinker -rpath -Xlinker /rt/lib/macos-arm64");
    text_free(&line);
    /* A library of --memory-checks names the checked object before the
       runtime library and AddressSanitizer after it. */
    link_line(&line, TARGET_MACOS_ARM64, "libgeo.a", "/rt", CPU_ARMV8_5, false,
              true);
    CHECK_STR(text_cstr(&line),
              "cc main.c libgeo.a "
              "/rt/lib/macos-arm64/armv8.5/anti_rt_object_checks.o "
              "/rt/lib/macos-arm64/armv8.5/libanti_rt_checks.a "
              "/rt/lib/macos-arm64/armv8.5/anti_rt_license_stub.o "
              "/rt/lib/macos-arm64/armv8.5/libanti_rt.a "
              "/rt/lib/macos-arm64/libclang_rt.asan_osx_dynamic.dylib "
              "-Xlinker -rpath -Xlinker /rt/lib/macos-arm64");
    text_free(&line);
    link_line(&line, TARGET_LINUX_X86_64, "libgeo.a", "/rt", CPU_V3, false,
              true);
    CHECK_STR(text_cstr(&line),
              "cc main.c libgeo.a "
              "/rt/lib/linux-x86_64-glibc/v3/anti_rt_object_checks.o "
              "/rt/lib/linux-x86_64-glibc/v3/libanti_rt_checks.a "
              "/rt/lib/linux-x86_64-glibc/v3/anti_rt_license_stub.o "
              "/rt/lib/linux-x86_64-glibc/v3/libanti_rt.a "
              "-Wl,--whole-archive "
              "/rt/lib/linux-x86_64-glibc/libclang_rt.asan_static.a "
              "/rt/lib/linux-x86_64-glibc/libclang_rt.asan.a "
              "-Wl,--no-whole-archive "
              "-Xlinker --dynamic-list="
              "/rt/lib/linux-x86_64-glibc/libclang_rt.asan.a.syms "
              "/rt/lib/linux-x86_64-glibc/libunwind.a "
              "-lpthread -lm -lrt -ldl -lresolv");
    text_free(&line);
    link_line(&line, TARGET_WINDOWS_X86_64, "geo.lib", "C:/rt", CPU_V3, false,
              true);
    CHECK_STR(text_cstr(&line),
              "geo.lib C:/rt/lib/windows-x86_64/v3/anti_rt_object_checks.obj "
              "C:/rt/lib/windows-x86_64/v3/anti_rt_checks.lib "
              "C:/rt/lib/windows-x86_64/v3/anti_rt_license_stub.obj "
              "C:/rt/lib/windows-x86_64/v3/anti_rt.lib "
              "C:/rt/lib/windows-x86_64/clang_rt.asan_dynamic.lib "
              "C:/rt/lib/windows-x86_64/"
              "clang_rt.asan_dynamic_runtime_thunk.lib");
    text_free(&line);
    /* A library that holds anti.raylib names raylib, miniaudio and the
       system libraries of raylib after the line, as the link of a program
       takes them: the `link framework` lines of the binding on macOS and
       the libraries of the linker's own tables on Linux and Windows. */
    link_line_raylib(&line, TARGET_LINUX_X86_64, "/rt", "Cocoa\n");
    CHECK_STR(text_cstr(&line),
              " /rt/lib/linux-x86_64/libraylib.a "
              "/rt/lib/linux-x86_64/libminiaudio.a -lGL -lm -lpthread "
              "-ldl -lrt -lX11");
    text_free(&line);
    link_line_raylib(&line, TARGET_MACOS_ARM64, "/rt",
                     "Cocoa\nIOKit\n");
    CHECK_STR(text_cstr(&line),
              " /rt/lib/macos-arm64/libraylib.a "
              "/rt/lib/macos-arm64/libminiaudio.a -framework Cocoa "
              "-framework IOKit");
    text_free(&line);
    link_line_raylib(&line, TARGET_WINDOWS_X86_64, "C:/rt",
                     "Cocoa\n");
    CHECK_STR(text_cstr(&line),
              " C:/rt/lib/windows-x86_64/raylib.lib "
              "C:/rt/lib/windows-x86_64/miniaudio.lib gdi32.lib user32.lib "
              "shell32.lib winmm.lib");
    text_free(&line);
    /* A library of any other module names its frameworks after the line
       on macOS, by T446, and another target takes none. */
    link_line_frameworks(&line, TARGET_MACOS_ARM64, "CoreFoundation\nIOKit\n");
    CHECK_STR(text_cstr(&line), " -framework CoreFoundation -framework IOKit");
    text_free(&line);
    link_line_frameworks(&line, TARGET_LINUX_X86_64, "CoreFoundation\n");
    CHECK_STR(text_cstr(&line), "");
    text_free(&line);
}

/* A path that a shell would take apart stands in quotes on the line of a
   static library: in single quotes for a target whose shell is one of
   POSIX, and in double quotes for Windows. Any other path stands as it
   is. T1435 of docs/audit/tests-findings.md. [P-11] */
static void quotes_the_paths_of_the_line(void)
{
    struct text line = {0};

    link_line(&line, TARGET_LINUX_X86_64, "my libs/it's.a", "/a b", CPU_V3,
              false, false);
    CHECK_STR(text_cstr(&line),
              "cc main.c 'my libs/it'\\''s.a' "
              "'/a b/lib/linux-x86_64/v3/anti_rt_license_stub.o' "
              "'/a b/lib/linux-x86_64/v3/libanti_rt.a' -lpthread -lm");
    text_free(&line);
    link_line(&line, TARGET_MACOS_ARM64, "$x/lib_a-1.2+3.a", "/a(b", CPU_ARMV8_5,
              true, true);
    CHECK_STR(text_cstr(&line),
              "cc main.c '$x/lib_a-1.2+3.a' "
              "'/a(b/lib/macos-arm64/armv8.5/anti_rt_object_checks.o' "
              "'/a(b/lib/macos-arm64/armv8.5/libanti_rt_checks.a' "
              "'/a(b/lib/macos-arm64/libanti_rt_regex.a' "
              "'/a(b/lib/macos-arm64/libpcre2-8.a' "
              "'/a(b/lib/macos-arm64/armv8.5/anti_rt_license_stub.o' "
              "'/a(b/lib/macos-arm64/armv8.5/libanti_rt.a' "
              "'/a(b/lib/macos-arm64/libclang_rt.asan_osx_dynamic.dylib' "
              "-Xlinker -rpath -Xlinker '/a(b/lib/macos-arm64'");
    text_free(&line);
    /* A C compiler takes the word of -Wl apart at a comma, which no quote
       keeps, so a path stands in a word of -Xlinker. */
    link_line(&line, TARGET_MACOS_ARM64, "libgeo.a", "/a,b", CPU_ARMV8_5,
              false, true);
    CHECK(strstr(text_cstr(&line),
                 " -Xlinker -rpath -Xlinker /a,b/lib/macos-arm64") != NULL);
    CHECK(strstr(text_cstr(&line), "-Wl") == NULL);
    text_free(&line);
    link_line(&line, TARGET_WINDOWS_X86_64, "C:\\my libs\\geo.lib",
              "C:\\PROGRA~1\\anti", CPU_V3, false, false);
    CHECK_STR(text_cstr(&line),
              "\"C:\\my libs\\geo.lib\" "
              "C:\\PROGRA~1\\anti/lib/windows-x86_64/v3/"
              "anti_rt_license_stub.obj "
              "C:\\PROGRA~1\\anti/lib/windows-x86_64/v3/anti_rt.lib");
    text_free(&line);
    link_line_raylib(&line, TARGET_MACOS_ARM64, "/a b", "My Kit\nCocoa\n");
    CHECK_STR(text_cstr(&line),
              " '/a b/lib/macos-arm64/libraylib.a' "
              "'/a b/lib/macos-arm64/libminiaudio.a' -framework 'My Kit' "
              "-framework Cocoa");
    text_free(&line);
}

/* A macOS program that names no framework links against the stubs of the
   sysroot. One that names a framework links against Apple's SDK, whose
   path and version the driver finds, with each framework after -lSystem.
   Other targets have no frameworks, so the names change nothing there. */
static void frameworks(void)
{
    static const char *const names[] = {"CoreFoundation", "Cocoa"};
    struct link_inputs in = lld_inputs;

    in.frameworks = names;
    in.framework_count = 2;
    in.sdk_path = "/rt/sysroot/t/sdk";
    in.sdk_version = "26.5";
    links(TARGET_MACOS_ARM64, &in,
          "/rt/bin/ld64.lld -S -arch arm64 -platform_version macos 11.0 26.5 "
          "-syslibroot /rt/sysroot/t/sdk -o prog -dead_strip --icf=safe "
          "prog.o shapes.o /rt/lib/macos-arm64/armv8.5/libanti_rt.a -lSystem "
          "-framework CoreFoundation -framework Cocoa");
    in.linker = LINKER_PLATFORM;
    in.lld_dir = NULL;
    in.sdk_path = "/sdk";
    links(TARGET_MACOS_X86_64, &in,
          "ld -S -arch x86_64 -platform_version macos 11.0 26.5 -syslibroot "
          "/sdk -o prog -dead_strip prog.o shapes.o "
          "/rt/lib/macos-x86_64/v3/libanti_rt.a -lSystem -framework "
          "CoreFoundation -framework Cocoa");
    in = lld_inputs;
    in.frameworks = names;
    in.framework_count = 2;
    links(TARGET_LINUX_ARM64, &in,
          "/rt/bin/ld.lld -static -pie --no-dynamic-linker --strip-debug "
          "--gc-sections --icf=safe -o prog /rt/sysroot/t/usr/lib/rcrt1.o "
          "/rt/sysroot/t/usr/lib/crti.o prog.o shapes.o "
          "/rt/lib/linux-arm64/armv8.0/libanti_rt.a "
          "/rt/lib/linux-arm64/armv8.0/libmimalloc.a "
          "/rt/sysroot/t/usr/lib/libc.a "
          "/rt/sysroot/t/usr/lib/libclang_rt.builtins.a "
          "/rt/sysroot/t/usr/lib/crtn.o");
}

/* A program of musl takes the allocator of the runtime archive at the
   level of its runtime, before libc.a, so that malloc and free of the
   program, the runtime and musl resolve to it. A program of the glibc
   mode keeps the allocator of glibc. */
static void musl_allocator(void)
{
    struct link_inputs in = lld_inputs;
    struct link_command c;

    in.extra = NULL;
    in.extra_count = 0;
    in.cpu = CPU_V1;
    link_command(&c, TARGET_LINUX_X86_64, &in);
    joined(&c, "/rt/bin/ld.lld -static -pie --no-dynamic-linker --strip-debug "
               "--gc-sections --icf=safe -o prog "
               "/rt/sysroot/t/usr/lib/rcrt1.o /rt/sysroot/t/usr/lib/crti.o "
               "prog.o /rt/lib/linux-x86_64/v1/libanti_rt.a "
               "/rt/lib/linux-x86_64/v1/libmimalloc.a "
               "/rt/sysroot/t/usr/lib/libc.a "
               "/rt/sysroot/t/usr/lib/libclang_rt.builtins.a "
               "/rt/sysroot/t/usr/lib/crtn.o");
    link_command_free(&c);
}

/* The -l arguments of link_raylib_linux. */
#define RAYLIB_LINUX "-l GL -l m -l pthread -l dl -l rt -l X11"

/* A Linux program that loads anti.raylib links dynamically against the
   glibc sysroot and the glibc runtime, with the system libraries of
   raylib. The platform linker takes the libraries too. */
static void dynamic_modes(void)
{
    struct link_inputs in = lld_inputs;

    in.raylib = true;
    in.glibc = true;
    links(TARGET_LINUX_ARM64, &in,
          "/rt/bin/ld.lld --sysroot=/rt/sysroot/t -pie "
          "--dynamic-linker=/lib/ld-linux-aarch64.so.1 --strip-debug "
          "--gc-sections --icf=safe -o prog "
          "/rt/sysroot/t/usr/lib/aarch64-linux-gnu/Scrt1.o "
          "/rt/sysroot/t/usr/lib/aarch64-linux-gnu/crti.o prog.o shapes.o "
          "/rt/lib/linux-arm64-glibc/armv8.0/libanti_rt.a "
          "-L/rt/sysroot/t/usr/lib/aarch64-linux-gnu "
          "-L/rt/sysroot/t/lib/aarch64-linux-gnu " RAYLIB_LINUX " -lm -lc "
          "/rt/sysroot/t/usr/lib/libclang_rt.builtins.a "
          "/rt/sysroot/t/usr/lib/aarch64-linux-gnu/crtn.o");
    in.raylib = false;
    in.debug = true;
    links(TARGET_LINUX_X86_64, &in,
          "/rt/bin/ld.lld --sysroot=/rt/sysroot/t -pie "
          "--dynamic-linker=/lib64/ld-linux-x86-64.so.2 "
          "--gc-sections --icf=safe -o prog "
          "/rt/sysroot/t/usr/lib/x86_64-linux-gnu/Scrt1.o "
          "/rt/sysroot/t/usr/lib/x86_64-linux-gnu/crti.o prog.o shapes.o "
          "/rt/lib/linux-x86_64-glibc/v3/libanti_rt.a "
          "-L/rt/sysroot/t/usr/lib/x86_64-linux-gnu "
          "-L/rt/sysroot/t/lib/x86_64-linux-gnu -lm -lc "
          "/rt/sysroot/t/usr/lib/libclang_rt.builtins.a "
          "/rt/sysroot/t/usr/lib/x86_64-linux-gnu/crtn.o");
    in = extra_inputs;
    in.raylib = true;
    links(TARGET_LINUX_ARM64, &in,
          "ld -pie --strip-debug --gc-sections "
          "--dynamic-linker=/lib/ld-linux-aarch64.so.1 -o prog "
          "/usr/lib/aarch64-linux-gnu/Scrt1.o "
          "/usr/lib/aarch64-linux-gnu/crti.o prog.o shapes.o libm.a "
          "/rt/lib/linux-arm64/armv8.0/libanti_rt.a "
          "-L/usr/lib/aarch64-linux-gnu " RAYLIB_LINUX " -lc "
          "/usr/lib/aarch64-linux-gnu/crtn.o");
}

/* --memory-checks links the runtime of AddressSanitizer from lib/<target>/
   of the runtime archive. macOS links the dynamic library and names its
   directory as an rpath. The glibc mode of Linux takes the two archives
   whole before the objects and exports the names of the .syms list. It
   adds libunwind.a, whose _Unwind_Backtrace the runtime calls, and the
   libraries of glibc the runtime calls. Windows links the import
   library and the whole thunk, and keeps the handler of exceptions. */
static void memory_checks_links(void)
{
    struct link_inputs in = lld_inputs;

    in.memory_checks = true;
    in.rpath = "/abs/rt/lib/macos-arm64";
    links(TARGET_MACOS_ARM64, &in,
          "/rt/bin/ld64.lld -S -arch arm64 -platform_version macos 11.0 26.5 "
          "-syslibroot /rt/sysroot/t -o prog -dead_strip --icf=safe prog.o "
          "/rt/lib/macos-arm64/armv8.5/anti_rt_object_checks.o "
          "/rt/lib/macos-arm64/armv8.5/libanti_rt_checks.a shapes.o "
          "/rt/lib/macos-arm64/armv8.5/libanti_rt.a "
          "/rt/lib/macos-arm64/libclang_rt.asan_osx_dynamic.dylib -rpath "
          "/abs/rt/lib/macos-arm64 -lSystem");
    in.glibc = true;
    links(TARGET_LINUX_X86_64, &in,
          "/rt/bin/ld.lld --sysroot=/rt/sysroot/t -pie "
          "--dynamic-linker=/lib64/ld-linux-x86-64.so.2 --strip-debug "
          "--gc-sections --icf=safe -o prog "
          "/rt/sysroot/t/usr/lib/x86_64-linux-gnu/Scrt1.o "
          "/rt/sysroot/t/usr/lib/x86_64-linux-gnu/crti.o --whole-archive "
          "/rt/lib/linux-x86_64-glibc/libclang_rt.asan_static.a "
          "--no-whole-archive --whole-archive "
          "/rt/lib/linux-x86_64-glibc/libclang_rt.asan.a --no-whole-archive "
          "--dynamic-list=/rt/lib/linux-x86_64-glibc/libclang_rt.asan.a.syms "
          "prog.o /rt/lib/linux-x86_64-glibc/v3/anti_rt_object_checks.o "
          "/rt/lib/linux-x86_64-glibc/v3/libanti_rt_checks.a shapes.o "
          "/rt/lib/linux-x86_64-glibc/v3/libanti_rt.a "
          "-L/rt/sysroot/t/usr/lib/x86_64-linux-gnu "
          "-L/rt/sysroot/t/lib/x86_64-linux-gnu "
          "/rt/lib/linux-x86_64-glibc/libunwind.a -lpthread -lrt -ldl "
          "-lresolv -lm -lc /rt/sysroot/t/usr/lib/libclang_rt.builtins.a "
          "/rt/sysroot/t/usr/lib/x86_64-linux-gnu/crtn.o");
    in = lld_windows_inputs;
    in.memory_checks = true;
    links(TARGET_WINDOWS_X86_64, &in,
          "/rt/bin/lld-link /NOLOGO /lldmingw /lldignoreenv /NODEFAULTLIB:msvcrt.lib /NODEFAULTLIB:libcmt.lib /NODEFAULTLIB:oldnames.lib /NODEFAULTLIB:uuid.lib /DEBUG /PDBALTPATH:%_PDB% /pdbsourcepath:. "
          "/OPT:REF /OPT:SAFEICF /SUBSYSTEM:CONSOLE /MACHINE:X64 "
          "/OUT:prog.exe /PDB:prog.pdb /LIBPATH:/rt/sysroot/t/lib "
          "/rt/lib/windows-x86_64/clang_rt.asan_dynamic.lib "
          "/INCLUDE:__asan_seh_interceptor "
          "/WHOLEARCHIVE:/rt/lib/windows-x86_64/clang_rt.asan_dynamic_runtime_thunk.lib "
          "prog.obj /rt/lib/windows-x86_64/v3/anti_rt_object_checks.obj "
          "/rt/lib/windows-x86_64/v3/anti_rt_checks.lib "
          "/rt/lib/windows-x86_64/v3/anti_rt.lib clang_rt.builtins.lib "
          "ucrtbase.lib ntdll.lib kernel32.lib");
}

/* --lto links the bitcode of the program with the runtime as bitcode of
   its mode, at the level of opt in release mode. A macOS link with -g
   keeps the objects of the LTO, which hold the debug information, in a
   directory beside the program, and names them relative to it when it
   has a root. */
static void lto_links(void)
{
    struct link_inputs in = lld_inputs;
    struct link_inputs win = lld_windows_inputs;
    enum lto mode = LTO_NONE;

    in.lto = LTO_FULL;
    links(TARGET_MACOS_ARM64, &in,
          "/rt/bin/ld64.lld -S -arch arm64 -platform_version macos 11.0 26.5 "
          "-syslibroot /rt/sysroot/t -o prog -dead_strip --icf=safe --lto-O3 "
          "-mllvm -inline-threshold=225 prog.o shapes.o "
          "/rt/lib/macos-arm64/armv8.5/bitcode/full/libanti_rt.a -lSystem");
    in.lto = LTO_FULL;
    in.debug = true;
    links(TARGET_MACOS_ARM64, &in,
          "/rt/bin/ld64.lld -arch arm64 -platform_version macos 11.0 26.5 "
          "-syslibroot /rt/sysroot/t -o prog -dead_strip --icf=safe --lto-O3 "
          "-mllvm -inline-threshold=225 -object_path_lto prog.lto prog.o "
          "shapes.o /rt/lib/macos-arm64/armv8.5/bitcode/full/libanti_rt.a "
          "-lSystem");
    /* The link of a program that anti build strips names the objects
       relative to the directory of the program, by Q2 of "Answers of
       2026-11-07, sixth set". */
    in.debug_map_root = "/b/release";
    links(TARGET_MACOS_ARM64, &in,
          "/rt/bin/ld64.lld -arch arm64 -platform_version macos 11.0 26.5 "
          "-syslibroot /rt/sysroot/t -o prog -dead_strip --icf=safe --lto-O3 "
          "-mllvm -inline-threshold=225 -object_path_lto "
          "/b/release/prog.lto -oso_prefix /b/release/ prog.o "
          "shapes.o /rt/lib/macos-arm64/armv8.5/bitcode/full/libanti_rt.a "
          "-lSystem");
    /* Under --lto none the object of the program is named relative to
       the root as well, by the second answer of "Answers of 2026-11-08". */
    in.lto = LTO_NONE;
    links(TARGET_MACOS_ARM64, &in,
          "/rt/bin/ld64.lld -arch arm64 -platform_version macos 11.0 26.5 "
          "-syslibroot /rt/sysroot/t -o prog -dead_strip --icf=safe "
          "-oso_prefix /b/release/ prog.o shapes.o "
          "/rt/lib/macos-arm64/armv8.5/libanti_rt.a -lSystem");
    in.lto = LTO_FULL;
    in.debug_map_root = NULL;
    in.debug = false;
    links(TARGET_LINUX_ARM64, &in,
          "/rt/bin/ld.lld -static -pie --no-dynamic-linker --strip-debug "
          "--gc-sections --icf=safe --lto-O3 -mllvm -inline-threshold=225 -o "
          "prog /rt/sysroot/t/usr/lib/rcrt1.o /rt/sysroot/t/usr/lib/crti.o "
          "prog.o shapes.o "
          "/rt/lib/linux-arm64/armv8.0/bitcode/full/libanti_rt.a "
          "/rt/lib/linux-arm64/armv8.0/libmimalloc.a "
          "/rt/sysroot/t/usr/lib/libc.a "
          "/rt/sysroot/t/usr/lib/libclang_rt.builtins.a "
          "/rt/sysroot/t/usr/lib/crtn.o");
    in.glibc = true;
    in.lto = LTO_FULL;
    links(TARGET_LINUX_X86_64, &in,
          "/rt/bin/ld.lld --sysroot=/rt/sysroot/t -pie "
          "--dynamic-linker=/lib64/ld-linux-x86-64.so.2 --strip-debug "
          "--gc-sections --icf=safe --lto-O3 -mllvm -inline-threshold=225 -o "
          "prog /rt/sysroot/t/usr/lib/x86_64-linux-gnu/Scrt1.o "
          "/rt/sysroot/t/usr/lib/x86_64-linux-gnu/crti.o prog.o shapes.o "
          "/rt/lib/linux-x86_64-glibc/v3/bitcode/full/libanti_rt.a "
          "-L/rt/sysroot/t/usr/lib/x86_64-linux-gnu "
          "-L/rt/sysroot/t/lib/x86_64-linux-gnu -lm -lc "
          "/rt/sysroot/t/usr/lib/libclang_rt.builtins.a "
          "/rt/sysroot/t/usr/lib/x86_64-linux-gnu/crtn.o");
    win.lto = LTO_FULL;
    links(TARGET_WINDOWS_X86_64, &win,
          "/rt/bin/lld-link /NOLOGO /lldmingw /lldignoreenv /NODEFAULTLIB:msvcrt.lib /NODEFAULTLIB:libcmt.lib /NODEFAULTLIB:oldnames.lib /NODEFAULTLIB:uuid.lib /DEBUG /PDBALTPATH:%_PDB% /pdbsourcepath:. "
          "/OPT:REF /OPT:SAFEICF /SUBSYSTEM:CONSOLE /MACHINE:X64 "
          "/opt:lldlto=3 /mllvm:-inline-threshold=225 /OUT:prog.exe "
          "/PDB:prog.pdb "
          "/LIBPATH:/rt/sysroot/t/lib prog.obj "
          "/rt/lib/windows-x86_64/v3/bitcode/full/anti_rt.lib clang_rt.builtins.lib "
          "ucrtbase.lib ntdll.lib kernel32.lib");
    /* The word of the option names the directory of its mode. */
    CHECK(link_lto_from_name("full", &mode) && mode == LTO_FULL);
    CHECK_STR(link_lto_name(mode), "full");
    CHECK(!link_lto_from_name("thin", &mode) && mode == LTO_FULL);
    CHECK(link_lto_from_name("none", &mode) && mode == LTO_NONE);
    CHECK_STR(link_lto_name(mode), "none");
    CHECK(!link_lto_from_name("", &mode));
}

/* `--linker platform` links with the linker of the host and its C
   library. The import library of a DLL takes the name of
   the DLL up to its last dot, and the whole name of one without a dot. */
static void platform_links(void)
{
    struct shared_options none = {"geo.def", NULL};
    struct link_inputs win = extra_windows_inputs;

    links(TARGET_WINDOWS_X86_64, &win,
          "link.exe /NOLOGO /DEBUG /PDBALTPATH:%_PDB% /ignore:4099 /OPT:REF "
          "/OPT:NOICF /SUBSYSTEM:CONSOLE /MACHINE:X64 /OUT:prog.exe "
          "/PDB:prog.pdb prog.obj shapes.obj "
          "C:/rt/lib/windows-x86_64/v3/anti_rt.lib "
          "msvcrt.lib libvcruntime.lib ucrt.lib "
          "legacy_stdio_definitions.lib");
    win = lld_windows_inputs;
    win.object = "geo.obj";
    win.executable = "geo";
    shared(TARGET_WINDOWS_X86_64, &win, &none,
           "/rt/bin/lld-link /NOLOGO /lldmingw /lldignoreenv /NODEFAULTLIB:msvcrt.lib /NODEFAULTLIB:libcmt.lib /NODEFAULTLIB:oldnames.lib /NODEFAULTLIB:uuid.lib /DEBUG /PDBALTPATH:%_PDB% "
           "/pdbsourcepath:. /OPT:REF /OPT:SAFEICF /DLL /Brepro /MACHINE:X64 "
           "/OUT:geo /PDB:geo.pdb /DEF:geo.def /IMPLIB:geo.lib "
           "/LIBPATH:/rt/sysroot/t/lib geo.obj "
           "/rt/lib/windows-x86_64/v3/anti_rt.lib clang_rt.builtins.lib "
           "ucrtbase.lib ntdll.lib kernel32.lib");
    win.executable = "out.d/geo";
    shared(TARGET_WINDOWS_X86_64, &win, &none,
           "/rt/bin/lld-link /NOLOGO /lldmingw /lldignoreenv /NODEFAULTLIB:msvcrt.lib /NODEFAULTLIB:libcmt.lib /NODEFAULTLIB:oldnames.lib /NODEFAULTLIB:uuid.lib /DEBUG /PDBALTPATH:%_PDB% "
           "/pdbsourcepath:. /OPT:REF /OPT:SAFEICF /DLL /Brepro /MACHINE:X64 "
           "/OUT:out.d/geo /PDB:out.d/geo.pdb /DEF:geo.def "
           "/IMPLIB:out.d/geo.lib /LIBPATH:/rt/sysroot/t/lib geo.obj "
           "/rt/lib/windows-x86_64/v3/anti_rt.lib clang_rt.builtins.lib "
           "ucrtbase.lib ntdll.lib kernel32.lib");
}

/* A shared library takes the facts of a program of its module: the
   system libraries of raylib in the glibc mode, and the runtime of
   AddressSanitizer under --memory-checks. A Linux library of the glibc
   mode links against the glibc sysroot and the glibc runtime, and leaves
   the archives of AddressSanitizer to the program that loads it. */
static void shared_modes(void)
{
    struct shared_options none = {NULL, NULL};
    struct shared_options def = {"geo.def", NULL};
    struct link_inputs in = lld_inputs;
    struct link_command c;

    in.object = "geo.o";
    in.executable = "libgeo.so";
    in.raylib = true;
    in.glibc = true;
    shared(TARGET_LINUX_ARM64, &in, &none,
           "/rt/bin/ld.lld --sysroot=/rt/sysroot/t -shared --exclude-libs ALL "
           "--strip-debug --gc-sections --icf=safe -o libgeo.so geo.o "
           "shapes.o /rt/lib/linux-arm64-glibc/armv8.0/libanti_rt.a "
           "-L/rt/sysroot/t/usr/lib/aarch64-linux-gnu "
           "-L/rt/sysroot/t/lib/aarch64-linux-gnu " RAYLIB_LINUX " -lm -lc "
           "/rt/sysroot/t/usr/lib/libclang_rt.builtins.a");
    in.extra_count = 0;
    shared(TARGET_LINUX_X86_64, &in, &none,
           "/rt/bin/ld.lld --sysroot=/rt/sysroot/t -shared --exclude-libs ALL "
           "--strip-debug --gc-sections --icf=safe -o libgeo.so geo.o "
           "/rt/lib/linux-x86_64-glibc/v3/libanti_rt.a "
           "-L/rt/sysroot/t/usr/lib/x86_64-linux-gnu "
           "-L/rt/sysroot/t/lib/x86_64-linux-gnu " RAYLIB_LINUX " -lm -lc "
           "/rt/sysroot/t/usr/lib/libclang_rt.builtins.a");
    in.raylib = false;
    in.memory_checks = true;
    in.cpu = CPU_V3;
    link_shared_command(&c, TARGET_LINUX_X86_64, &in, &none);
    CHECK(!holds(&c, "--whole-archive"));
    CHECK(holds(&c, "-lc"));
    link_command_free(&c);
    in = extra_inputs;
    in.object = "geo.o";
    in.executable = "libgeo.so";
    in.extra_count = 0;
    in.raylib = true;
    shared(TARGET_LINUX_ARM64, &in, &none,
           "ld -shared --exclude-libs ALL --strip-debug --gc-sections -o "
           "libgeo.so geo.o /rt/lib/linux-arm64/armv8.0/libanti_rt.a "
           "-L/usr/lib/aarch64-linux-gnu " RAYLIB_LINUX " -lc");

    in = lld_inputs;
    in.object = "geo.o";
    in.executable = "libgeo.dylib";
    in.extra_count = 0;
    in.memory_checks = true;
    in.rpath = "/abs/rt/lib/macos-arm64";
    shared(TARGET_MACOS_ARM64, &in, &none,
           "/rt/bin/ld64.lld -dylib -S -arch arm64 -platform_version macos "
           "11.0 26.5 -syslibroot /rt/sysroot/t -o libgeo.dylib -dead_strip "
           "--icf=safe -install_name @rpath/libgeo.dylib geo.o "
           "/rt/lib/macos-arm64/armv8.5/anti_rt_object_checks.o "
           "/rt/lib/macos-arm64/armv8.5/libanti_rt_checks.a "
           "/rt/lib/macos-arm64/armv8.5/libanti_rt.a "
           "/rt/lib/macos-arm64/libclang_rt.asan_osx_dynamic.dylib -rpath "
           "/abs/rt/lib/macos-arm64 -lSystem");
    in = lld_windows_inputs;
    in.object = "geo.obj";
    in.executable = "geo.dll";
    in.memory_checks = true;
    shared(TARGET_WINDOWS_X86_64, &in, &def,
           "/rt/bin/lld-link /NOLOGO /lldmingw /lldignoreenv /NODEFAULTLIB:msvcrt.lib /NODEFAULTLIB:libcmt.lib /NODEFAULTLIB:oldnames.lib /NODEFAULTLIB:uuid.lib /DEBUG /PDBALTPATH:%_PDB% "
           "/pdbsourcepath:. /OPT:REF /OPT:SAFEICF /DLL /Brepro "
           "/MACHINE:X64 /OUT:geo.dll /PDB:geo.pdb /DEF:geo.def "
           "/IMPLIB:geo.lib /LIBPATH:/rt/sysroot/t/lib "
           "/rt/lib/windows-x86_64/clang_rt.asan_dynamic.lib "
           "/INCLUDE:__asan_seh_interceptor "
           "/WHOLEARCHIVE:/rt/lib/windows-x86_64/clang_rt.asan_dynamic_runtime_thunk.lib "
           "geo.obj /rt/lib/windows-x86_64/v3/anti_rt_object_checks.obj "
           "/rt/lib/windows-x86_64/v3/anti_rt_checks.lib "
           "/rt/lib/windows-x86_64/v3/anti_rt.lib clang_rt.builtins.lib "
          "ucrtbase.lib ntdll.lib kernel32.lib");
}

/* The flavour of lld and the file that shows a sysroot is complete come
   from the linker, which names the same files on its command lines. */
static void sysroot_names(void)
{
    static const struct {
        enum target t;
        bool glibc;
        const char *flavour;
        const char *marker;
    } cases[] = {
        {TARGET_LINUX_X86_64, false, "ld.lld", "usr/lib/libc.a"},
        {TARGET_LINUX_ARM64, true, "ld.lld",
         "usr/lib/libclang_rt.builtins.a"},
        {TARGET_MACOS_ARM64, false, "ld64.lld", SYSROOT_SDK_VERSION},
        {TARGET_WINDOWS_X86_64, false, "lld-link", "lib/ucrtbase.lib"},
        {TARGET_WINDOWS_ARM64, false, "lld-link", "lib/ucrtbase.lib"},
    };
    size_t i;

    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct text marker = {0};
        link_sysroot_marker(&marker, cases[i].t, cases[i].glibc);
        CHECK_STR(link_lld_flavour(cases[i].t), cases[i].flavour);
        CHECK_STR(text_cstr(&marker), cases[i].marker);
        text_free(&marker);
    }
}

/* The version of an SDK directory name, or a refusal of the name. */
static void sdk_name(const char *name, bool ok, int major, int minor)
{
    int got_major = -1;
    int got_minor = -1;

    if (apple_sdk_version(name, &got_major, &got_minor) != ok) {
        check_failures++;
        fprintf(stderr, "%s: expected %s\n", name,
                ok ? "a version" : "a refusal");
        return;
    }
    if (ok) {
        CHECK(got_major == major && got_minor == minor);
    }
}

/* Numbers that do not fit an int are refused, as are signs, spaces,
   names that carry more than the version and a major version that no dot
   follows. */
static void sdk_names(void)
{
    sdk_name("MacOSX15.4.sdk", true, 15, 4);
    sdk_name("MacOSX26.0.sdk", true, 26, 0);
    sdk_name("MacOSX99999999999999999999.0.sdk", false, 0, 0);
    sdk_name("MacOSX15.99999999999999999999.sdk", false, 0, 0);
    sdk_name("MacOSX2147483648.0.sdk", false, 0, 0);
    sdk_name("MacOSX-1.0.sdk", false, 0, 0);
    sdk_name("MacOSX+15.0.sdk", false, 0, 0);
    sdk_name("MacOSX 15.0.sdk", false, 0, 0);
    sdk_name("MacOSX15. 4.sdk", false, 0, 0);
    sdk_name("MacOSX15.sdk", false, 0, 0);
    sdk_name("MacOSX15", false, 0, 0);
    sdk_name("MacOSX15a.0.sdk", false, 0, 0);
    sdk_name("MacOSX15.4.sdkx", false, 0, 0);
    sdk_name("MacOSX15.4", false, 0, 0);
    sdk_name("MacOSX.4.sdk", false, 0, 0);
    sdk_name("MacOSX15.4.5.sdk", false, 0, 0);
    sdk_name("iPhoneOS15.4.sdk", false, 0, 0);
    sdk_name("", false, 0, 0);
}

/* The notice of src/antic/notice.c: one line per package with its
   attribution, once per name, then each licence text once, after the
   names of the packages it covers. A component of the runtime archive
   names its SPDX identifier, or LicenseRef- for one the table lacks. */
static void notice_texts(void)
{
    static const char *const credit[] = {"Copyright A"};
    static const struct package a = {"a", "1.0", NULL, 0, "MIT",
                                     "the text of MIT\n", credit, 1};
    static const struct package b = {"b", "2.0", NULL, 0, "MIT",
                                     "the text of MIT\n", NULL, 0};
    static const struct package c = {"c", "3.0", NULL, 0, "0BSD",
                                     "the text of 0BSD", NULL, 0};
    const struct package *const packages[] = {&a, &b, &a, &c};
    struct text out = {0};

    notice_text(&out, packages, sizeof packages / sizeof packages[0]);
    CHECK_STR(text_cstr(&out), ANTI_NOTICE_BEGIN
              "package a 1.0 MIT\n"
              "attribution Copyright A\n"
              "package b 2.0 MIT\n"
              "package c 3.0 0BSD\n"
              "text for a b\n"
              "the text of MIT\n"
              "text for c\n"
              "the text of 0BSD\n" ANTI_NOTICE_END);
    text_free(&out);
    notice_component_license("pcre2", &out);
    CHECK_STR(text_cstr(&out), "BSD-3-Clause WITH PCRE2-exception");
    text_free(&out);
    notice_component_license("mingw-w64", &out);
    CHECK_STR(text_cstr(&out), "LicenseRef-mingw-w64");
    text_free(&out);
}

void test_link(void)
{
    sdk_names();
    libraries();
    quotes_the_paths_of_the_line();
    frameworks();
    musl_allocator();
    dynamic_modes();
    memory_checks_links();
    lto_links();
    platform_links();
    shared_modes();
    sysroot_names();
    std_objects();
    strips_debug();
    relative_paths();
    pdb_names();
    host_separators();
    runtime_entry();
    runtime_markers();
    notice_texts();
    runtime_licence(ANTIC_SOURCE_DIR "/src/rt/LICENSE");
    runtime_licence(ANTIC_SOURCE_DIR "/src/std/LICENSE");
    links(TARGET_MACOS_ARM64, &unix_inputs,
          "ld -S -arch arm64 -platform_version macos 11.0 15.4 -syslibroot "
          "/sdk -o prog -dead_strip prog.o "
          "/rt/lib/macos-arm64/armv8.5/libanti_rt.a -lSystem");
    links(TARGET_MACOS_X86_64, &unix_inputs,
          "ld -S -arch x86_64 -platform_version macos 11.0 15.4 -syslibroot "
          "/sdk -o prog -dead_strip prog.o "
          "/rt/lib/macos-x86_64/v3/libanti_rt.a -lSystem");
    links(TARGET_LINUX_X86_64, &unix_inputs,
          "ld -pie --strip-debug --gc-sections "
          "--dynamic-linker=/lib64/ld-linux-x86-64.so.2 -o prog "
          "/usr/lib/x86_64-linux-gnu/Scrt1.o /usr/lib/x86_64-linux-gnu/crti.o "
          "prog.o /rt/lib/linux-x86_64/v3/libanti_rt.a "
          "-L/usr/lib/x86_64-linux-gnu -lc /usr/lib/x86_64-linux-gnu/crtn.o");
    links(TARGET_LINUX_ARM64, &unix_inputs,
          "ld -pie --strip-debug --gc-sections "
          "--dynamic-linker=/lib/ld-linux-aarch64.so.1 -o prog "
          "/usr/lib/x86_64-linux-gnu/Scrt1.o /usr/lib/x86_64-linux-gnu/crti.o "
          "prog.o /rt/lib/linux-arm64/armv8.0/libanti_rt.a "
          "-L/usr/lib/x86_64-linux-gnu -lc /usr/lib/x86_64-linux-gnu/crtn.o");
    links(TARGET_WINDOWS_X86_64, &windows_inputs,
          "link.exe /NOLOGO /DEBUG /PDBALTPATH:%_PDB% /ignore:4099 /OPT:REF "
          "/OPT:NOICF /SUBSYSTEM:CONSOLE /MACHINE:X64 /OUT:prog.exe "
          "/PDB:prog.pdb prog.obj C:/rt/lib/windows-x86_64/v3/anti_rt.lib "
          "msvcrt.lib libvcruntime.lib ucrt.lib legacy_stdio_definitions.lib");
    links(TARGET_WINDOWS_ARM64, &windows_inputs,
          "link.exe /NOLOGO /DEBUG /PDBALTPATH:%_PDB% /ignore:4099 /OPT:REF "
          "/OPT:NOICF /SUBSYSTEM:CONSOLE /MACHINE:ARM64 /OUT:prog.exe "
          "/PDB:prog.pdb prog.obj C:/rt/lib/windows-arm64/armv8.2/anti_rt.lib "
          "msvcrt.lib libvcruntime.lib ucrt.lib legacy_stdio_definitions.lib");

    /* ld64.lld links with the .tbd stubs of the sysroot, and ld.lld with
       musl as a static position-independent executable, without the debug
       sections that musl carries. lld-link takes the libraries of the
       sysroot alone: /lldmingw looks for no Visual Studio of a Windows
       host and ties the unwind data of the gnu objects to their
       functions, /lldignoreenv keeps the LIB variable out, and
       /NODEFAULTLIB drops the four libraries of Microsoft's C runtime and
       SDK the objects of compiler-rt name. The libraries of mingw-w64 and
       the builtins follow the runtime. */
    links(TARGET_MACOS_X86_64, &lld_inputs,
          "/rt/bin/ld64.lld -S -arch x86_64 -platform_version macos 11.0 26.5 "
          "-syslibroot /rt/sysroot/t -o prog -dead_strip --icf=safe prog.o "
          "shapes.o /rt/lib/macos-x86_64/v3/libanti_rt.a -lSystem");
    links(TARGET_LINUX_ARM64, &lld_inputs,
          "/rt/bin/ld.lld -static -pie --no-dynamic-linker --strip-debug "
          "--gc-sections --icf=safe -o prog /rt/sysroot/t/usr/lib/rcrt1.o "
          "/rt/sysroot/t/usr/lib/crti.o prog.o shapes.o "
          "/rt/lib/linux-arm64/armv8.0/libanti_rt.a "
          "/rt/lib/linux-arm64/armv8.0/libmimalloc.a "
          "/rt/sysroot/t/usr/lib/libc.a "
          "/rt/sysroot/t/usr/lib/libclang_rt.builtins.a "
          "/rt/sysroot/t/usr/lib/crtn.o");
    links(TARGET_WINDOWS_X86_64, &lld_windows_inputs,
          "/rt/bin/lld-link /NOLOGO /lldmingw /lldignoreenv /NODEFAULTLIB:msvcrt.lib /NODEFAULTLIB:libcmt.lib /NODEFAULTLIB:oldnames.lib /NODEFAULTLIB:uuid.lib /DEBUG /PDBALTPATH:%_PDB% /pdbsourcepath:. "
          "/OPT:REF /OPT:SAFEICF /SUBSYSTEM:CONSOLE /MACHINE:X64 "
          "/OUT:prog.exe /PDB:prog.pdb /LIBPATH:/rt/sysroot/t/lib prog.obj "
          "/rt/lib/windows-x86_64/v3/anti_rt.lib clang_rt.builtins.lib "
          "ucrtbase.lib ntdll.lib kernel32.lib");
    /* Object files and archives from the command line follow the object
       of the program, before the runtime library. */
    links(TARGET_MACOS_ARM64, &extra_inputs,
          "ld -S -arch arm64 -platform_version macos 11.0 15.4 -syslibroot "
          "/sdk -o prog -dead_strip prog.o shapes.o libm.a "
          "/rt/lib/macos-arm64/armv8.5/libanti_rt.a -lSystem");
    links(TARGET_LINUX_ARM64, &extra_inputs,
          "ld -pie --strip-debug --gc-sections "
          "--dynamic-linker=/lib/ld-linux-aarch64.so.1 -o prog "
          "/usr/lib/aarch64-linux-gnu/Scrt1.o "
          "/usr/lib/aarch64-linux-gnu/crti.o prog.o shapes.o libm.a "
          "/rt/lib/linux-arm64/armv8.0/libanti_rt.a "
          "-L/usr/lib/aarch64-linux-gnu -lc /usr/lib/aarch64-linux-gnu/crtn.o");
    links(TARGET_WINDOWS_ARM64, &extra_windows_inputs,
          "link.exe /NOLOGO /DEBUG /PDBALTPATH:%_PDB% /ignore:4099 /OPT:REF "
          "/OPT:NOICF /SUBSYSTEM:CONSOLE /MACHINE:ARM64 /OUT:prog.exe "
          "/PDB:prog.pdb prog.obj shapes.obj "
          "C:/rt/lib/windows-arm64/armv8.2/anti_rt.lib msvcrt.lib "
          "libvcruntime.lib ucrt.lib legacy_stdio_definitions.lib");

    /* The directories that may hold the start files of glibc, in order. */
    CHECK_STR(link_crt_dirs(TARGET_LINUX_ARM64)[0], "/usr/lib/aarch64-linux-gnu");
    CHECK_STR(link_crt_dirs(TARGET_LINUX_ARM64)[1], "/usr/lib64");
    CHECK_STR(link_crt_dirs(TARGET_LINUX_ARM64)[2], "/usr/lib");
    CHECK(link_crt_dirs(TARGET_LINUX_ARM64)[3] == NULL);
    CHECK_STR(link_crt_dirs(TARGET_LINUX_X86_64)[0], "/usr/lib/x86_64-linux-gnu");
}
