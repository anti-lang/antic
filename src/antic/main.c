/* The command line of antic and the run it asks the driver for, on a
   thread with a stack of its own. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "antl.h"
#include "cpu.h"
#include "driver.h"
#include "linker.h"
#include "llvm_target.h"
#include "modpath.h"
#include "platform.h"
#include "say.h"
#include "userdirs.h"
#include "target.h"

static int usage(FILE *out)
{
    fputs("usage: antic [options] <file.anti> [<library.antl>...]\n"
          "             [<object.o> <archive.a>...]\n"
          "\n"
          "options:\n"
          "  -o <file>            write the executable, or with -S the\n"
          "                       assembly or with -c the library, to <file>\n"
          "  -S                   stop after writing the assembly text\n"
          "  -c                   write the library file <file.antl>\n"
          "  -g                   write the source positions, and keep the\n"
          "                       debug sections of the link\n"
          "  --memory-checks      find use after free, double free, access\n"
          "                       outside a heap block and leaks while the\n"
          "                       program runs, with AddressSanitizer\n"
          "  --dev                compile the module alone into its object,\n"
          "                       and link it when it defines main. The\n"
          "                       input may be a library file instead\n"
          "  --tests              keep the `tests` and `fixtures` blocks,\n"
          "                       which every other build drops\n"
          "  --lib static|shared  write a library for C and its header\n"
          "  --bundle-runtime     put the runtime into the static library\n"
          "  --soname             give the shared library the major version\n"
          "  --no-runtime         with --lib shared: a plugin, which links\n"
          "                       no runtime and uses the host's\n"
          "  --closed             a program without the dynamic exports\n"
          "                       that a plugin resolves against\n"
          "  --no-reflect         drop the field and function lists of\n"
          "                       the descriptors\n"
          "  --checks             keep the run-time checks, which release\n"
          "                       mode drops\n"
          "  --no-checks          drop the run-time checks of dev mode\n"
          "  --asserts            keep `assert` and `show`, which release\n"
          "                       mode drops\n"
          "  --no-asserts         drop `assert` and `show` of dev mode\n"
          "  --trace              trace the classes that ask for it, which\n"
          "                       release mode does not\n"
          "  --trace <pattern>    trace the classes <pattern> names as\n"
          "                       well, or with `writes` the writes of\n"
          "                       fields\n"
          "  --no-trace           trace no class\n"
          "  --no-hooks           drop every hook site\n"
          "  --llvm-ar <path>     the llvm-ar executable\n"
          "  --linker lld|platform  link with lld of the runtime archive, the\n"
          "                       default, or with the platform linker\n"
          "  --lto full|thin|none link the program and the runtime as\n"
          "                       bitcode through the LTO of lld, full by\n"
          "                       default in release mode, or as objects\n"
          "  --profile-generate   instrument the program, which writes a\n"
          "                       raw profile of its run when it exits\n"
          "  --profile-use <file> optimize with the profile that\n"
          "                       llvm-profdata merge wrote\n"
          "  --framework <name>   link a macOS program against a framework\n"
          "                       of Apple's SDK\n"
          "  --linux-lib <name>   link a Linux program against a library\n"
          "                       of the glibc sysroot, dynamically\n"
          "  -I <dir>             a search root: module a.b is a/b.anti\n"
          "                       or a/b.antl under it\n"
          "  --anti-internal      allow -c for a module under anti.\n"
          "  --strip-docs         leave the doc text out of the library\n"
          "  --doc-warnings       warn about documentation, for anti check\n"
          "  --front-end          run the lexer, the parser and the checker\n"
          "                       and write nothing, for anti check\n"
          "  --warn-undocumented  with --doc-warnings: warn about every\n"
          "                       `pub` item without a `///` comment\n"
          "  --warnings-as-errors refuse every warning, as a release build\n"
          "                       does, for anti check\n"
          "  --package-name <p>   the package header of the library: name,\n"
          "  --package-version <v>  version,\n"
          "  --inject <I=P>       the provider P of the injectable "
          "interface I\n"
          "  --dependency <n,c,u> a dependency with name, constraint, URL,\n"
          "  --license <spdx>     the licence identifier,\n"
          "  --license-text <f>   the file of the licence text\n"
          "  --attribution <line> and one attribution line\n",
          out);
    /* C99 promises string literals of 4095 bytes, so the text is two. */
    fputs("  --target <name>      compile for <name>, for example macos-arm64\n"
          "  --cpu <level>        the processor level: v1, v2 or v3 on\n"
          "                       x86_64, armv8.0, armv8.2 or armv8.5 on\n"
          "                       ARM64. The target's default stands\n"
          "                       otherwise\n"
          "  --runtime <dir>      the directory holding lib/<target>/\n"
          "  --dump-tokens        print the tokens of <file.anti> and stop\n"
          "  --dump-ast           print the syntax tree and stop\n"
          "  --dump-types         print the checked tree and stop\n"
          "  --dump-ir            print the IR after lowering and stop\n"
          "  --dump-opt           print the IR after optimization and stop\n"
          "  --dump-llvm          print the LLVM IR text and stop\n"
          "  --opt <path>         the opt executable\n"
          "  --llc <path>         the llc executable\n"
          "  --keep-llvm          keep <output>.ll and <output>.bc\n"
          "  --print-host-target  print the target antic runs on\n"
          "  --print-targets      print the six targets and their facts\n"
          "  --print-cpu-levels   print the processor levels and the\n"
          "                       default level of each target\n"
          "  --print-llvm-targets print the triple, the relocation model\n"
          "                       and the data layout of each target and\n"
          "                       the clang -march= value of each level\n"
          "  --version            print the version\n"
          "  --help               print this usage\n",
          out);
    return out == stderr ? 2 : 0;
}

/* One line per target: object format, calling convention and triple. */
static int print_targets(void)
{
    int t;

    printf("%-15s %-7s %-15s %s\n", "target", "format", "convention",
           "triple");
    for (t = 0; t < TARGET_COUNT; t++) {
        const struct target_info *info = target_info((enum target)t);
        printf("%-15s %-7s %-15s %s\n", target_name((enum target)t),
               target_format_name(info->format),
               target_convention_name(info->convention), info->triple);
    }
    return 0;
}

/* The level table and the defaults, in the form of tools/cpu-levels. The
   test cpu_levels_pin compares the two. */
static int print_cpu_levels(void)
{
    int i;

    for (i = 0; i < CPU_LEVEL_COUNT; i++) {
        enum cpu_level level = (enum cpu_level)i;
        printf("level %s %s %d %s %s %s\n", cpu_name(level),
               cpu_arch(level) == ARCH_ARM64 ? "arm64" : "x86_64",
               (int)cpu_id(level), cpu_clang_arch(level),
               llvm_target_cpu(level), llvm_target_features(level));
    }
    for (i = 0; i < TARGET_COUNT; i++) {
        printf("default %s %s\n", target_name((enum target)i),
               cpu_name(cpu_default((enum target)i)));
    }
    return 0;
}

/* What the LLVM back end writes per target, and the clang -march= value of
   each level with its two function attributes. The test
   llvm_datalayout_pin compares every line with the pinned clang. */
static int print_llvm_targets(void)
{
    struct text out = {0};
    int i;

    for (i = 0; i < TARGET_COUNT; i++) {
        enum target t = (enum target)i;
        text_appendf(&out, "target %s %s ", target_name(t),
                     target_info(t)->arch == ARCH_ARM64 ? "arm64" : "x86_64");
        llvm_triple(&out, t);
        text_appendf(&out, " %s %s\n", llvm_relocation_model(t),
                     llvm_data_layout(t));
    }
    for (i = 0; i < CPU_LEVEL_COUNT; i++) {
        enum cpu_level level = (enum cpu_level)i;
        text_appendf(&out, "level %s %s ", cpu_name(level),
                     cpu_arch(level) == ARCH_ARM64 ? "arm64" : "x86_64");
        llvm_clang_arch(&out, level);
        text_appendf(&out, " %s %s\n", llvm_target_cpu(level),
                     llvm_target_features(level));
    }
    fputs(text_cstr(&out), stdout);
    text_free(&out);
    return 0;
}

static bool ends_with(const char *s, const char *suffix)
{
    size_t n = strlen(s);
    size_t m = strlen(suffix);
    return n >= m && strcmp(s + n - m, suffix) == 0;
}

/* Whether arg names an input file of the usage: a source, a library file,
   an object or an archive. */
static bool names_input(const char *arg)
{
    return ends_with(arg, SOURCE_SUFFIX) || ends_with(arg, ANTL_SUFFIX) ||
           link_is_input(arg);
}

/* Take the value of an option such as -o, or report that it is missing. */
static const char *value_of(int argc, char **argv, int *i)
{
    if (*i + 1 >= argc) {
        say_antic("%s needs a value\n", argv[*i]);
        return NULL;
    }
    *i += 1;
    return argv[*i];
}

/* The arrays behind the lists of struct options, one slot per argument.
   run fills them, and the options read them through const. */
struct lists {
    const char **libraries;
    const char **objects;
    const char **roots;
    const char **dependencies;
    const char **attribution;
    const char **frameworks;
    const char **linux_libraries;
    const char **trace_patterns;
    const char **inject;
};

static int run(int argc, char **argv, const struct lists *l)
{
    struct options options = {
        .libraries = l->libraries,
        .objects = l->objects,
        .roots = l->roots,
        .dependencies = l->dependencies,
        .attribution = l->attribution,
        .frameworks = l->frameworks,
        .linux_libraries = l->linux_libraries,
        .trace_patterns = l->trace_patterns,
        .inject = l->inject,
    };
    bool have_host = target_host(&options.target);
    const char *target = NULL;
    const char *cpu = NULL;
    struct text home = {0};
    int status;
    int i;

    for (i = 1; i < argc; i++) {
        const char *arg = argv[i];
        const char **slot = NULL;

        if (strcmp(arg, "--version") == 0) {
            printf("antic %s\n", ANTIC_VERSION);
            return 0;
        } else if (strcmp(arg, "--help") == 0) {
            return usage(stdout);
        } else if (strcmp(arg, "--print-host-target") == 0) {
            if (!have_host) {
                say_antic("unknown host target\n");
                return 1;
            }
            printf("%s\n", target_name(options.target));
            return 0;
        } else if (strcmp(arg, "--print-targets") == 0) {
            return print_targets();
        } else if (strcmp(arg, "--print-cpu-levels") == 0) {
            return print_cpu_levels();
        } else if (strcmp(arg, "--print-llvm-targets") == 0) {
            return print_llvm_targets();
        } else if (strcmp(arg, "--dump-tokens") == 0) {
            options.dump_tokens = true;
            continue;
        } else if (strcmp(arg, "--dump-ast") == 0) {
            options.dump_ast = true;
            continue;
        } else if (strcmp(arg, "--dump-types") == 0) {
            options.dump_types = true;
            continue;
        } else if (strcmp(arg, "--dump-ir") == 0) {
            options.dump_ir = true;
            continue;
        } else if (strcmp(arg, "--dump-opt") == 0) {
            options.dump_opt = true;
            continue;
        } else if (strcmp(arg, "--dump-llvm") == 0) {
            options.dump_llvm = true;
            continue;
        } else if (strcmp(arg, "--keep-llvm") == 0) {
            options.keep_llvm = true;
            continue;
        } else if (strcmp(arg, "-c") == 0) {
            options.library = true;
            continue;
        } else if (strcmp(arg, "-S") == 0) {
            options.assembly_only = true;
            continue;
        } else if (strcmp(arg, "--anti-internal") == 0) {
            options.internal = true;
            continue;
        } else if (strcmp(arg, "--lib") == 0) {
            const char *kind = value_of(argc, argv, &i);
            if (kind == NULL) {
                return 2;
            }
            if (strcmp(kind, "static") == 0) {
                options.lib = LIB_STATIC;
            } else if (strcmp(kind, "shared") == 0) {
                options.lib = LIB_SHARED;
            } else {
                say_antic("--lib takes static or shared, not %s\n",
                          kind);
                return 2;
            }
            continue;
        } else if (strcmp(arg, "--bundle-runtime") == 0) {
            options.bundle_runtime = true;
            continue;
        } else if (strcmp(arg, "--soname") == 0) {
            options.soname = true;
            continue;
        } else if (strcmp(arg, "--no-runtime") == 0) {
            options.no_runtime = true;
            continue;
        } else if (strcmp(arg, "--closed") == 0) {
            options.closed = true;
            continue;
        } else if (strcmp(arg, "--llvm-ar") == 0) {
            slot = &options.llvm_ar;
        } else if (strcmp(arg, "--profile-generate") == 0) {
            options.profile_generate = true;
            continue;
        } else if (strcmp(arg, "--profile-use") == 0) {
            slot = &options.profile_use;
        } else if (strcmp(arg, "-g") == 0) {
            options.debug = true;
            continue;
        } else if (strcmp(arg, "--memory-checks") == 0) {
            options.memory_checks = true;
            options.debug = true;
            continue;
        } else if (strcmp(arg, "--dev") == 0) {
            options.dev = true;
            continue;
        } else if (strcmp(arg, "--tests") == 0) {
            options.tests = true;
            continue;
        } else if (strcmp(arg, "--no-reflect") == 0) {
            options.no_reflect = true;
            continue;
        } else if (strcmp(arg, "--asserts") == 0) {
            options.asserts = ASSERTS_ON;
            continue;
        } else if (strcmp(arg, "--no-asserts") == 0) {
            options.asserts = ASSERTS_OFF;
            continue;
        } else if (strcmp(arg, "--checks") == 0) {
            options.checks = CHECKS_ON;
            continue;
        } else if (strcmp(arg, "--no-checks") == 0) {
            options.checks = CHECKS_OFF;
            continue;
        } else if (strcmp(arg, "--no-hooks") == 0) {
            options.no_hooks = true;
            continue;
        } else if (strcmp(arg, "--no-trace") == 0) {
            options.trace = TRACE_OFF;
            continue;
        /* DESIGN: `--trace` takes a pattern or stands alone. The word
           after it is the pattern when it is no option, no last argument
           and no input file, because the usage puts the source and then
           the library files and the link inputs after the options,
           `antic [options] <file.anti> [<library.antl>...]`. An input
           file is a name that ends in SOURCE_SUFFIX or ANTL_SUFFIX, or
           one that link_is_input takes. A pattern that is such a name
           cannot stand after a bare `--trace`. The pattern `writes` names
           the writes and no package. */
        } else if (strcmp(arg, "--trace") == 0) {
            if (i + 2 < argc && argv[i + 1][0] != '-' &&
                !names_input(argv[i + 1])) {
                const char *pattern = argv[++i];
                if (strcmp(pattern, "writes") == 0) {
                    options.trace_writes = true;
                } else {
                    l->trace_patterns[options.trace_pattern_count++] =
                        pattern;
                }
            } else {
                options.trace = TRACE_ON;
            }
            continue;
        } else if (strcmp(arg, "--strip-docs") == 0) {
            options.strip_docs = true;
            continue;
        } else if (strcmp(arg, "--linker") == 0) {
            const char *value = value_of(argc, argv, &i);
            if (value == NULL) {
                return 2;
            }
            if (strcmp(value, "lld") == 0) {
                options.linker = LINKER_LLD;
            } else if (strcmp(value, "platform") == 0) {
                options.linker = LINKER_PLATFORM;
            } else {
                say_antic("--linker takes lld or platform\n");
                return 2;
            }
            continue;
        } else if (strcmp(arg, "--lto") == 0) {
            const char *value = value_of(argc, argv, &i);
            if (value == NULL) {
                return 2;
            }
            if (!link_lto_from_name(value, &options.lto)) {
                say_antic("--lto takes %s, %s or %s, not %s\n",
                          link_lto_name(LTO_FULL), link_lto_name(LTO_THIN),
                          link_lto_name(LTO_NONE), value);
                return 2;
            }
            options.lto_given = true;
            continue;
        } else if (strcmp(arg, "--doc-warnings") == 0) {
            options.doc_warnings = true;
            continue;
        } else if (strcmp(arg, "--front-end") == 0) {
            options.front_end = true;
            continue;
        } else if (strcmp(arg, "--warnings-as-errors") == 0) {
            options.warnings_as_errors = true;
            continue;
        } else if (strcmp(arg, "--warn-undocumented") == 0) {
            options.warn_undocumented = true;
            continue;
        } else if (strcmp(arg, "--framework") == 0) {
            const char *value = value_of(argc, argv, &i);
            if (value == NULL) {
                return 2;
            }
            l->frameworks[options.framework_count++] = value;
            continue;
        } else if (strcmp(arg, "--linux-lib") == 0) {
            const char *value = value_of(argc, argv, &i);
            if (value == NULL) {
                return 2;
            }
            l->linux_libraries[options.linux_library_count++] = value;
            continue;
        } else if (strcmp(arg, "--inject") == 0) {
            const char *value = value_of(argc, argv, &i);
            if (value == NULL) {
                return 2;
            }
            if (strchr(value, '=') == NULL) {
                say_antic("--inject takes an interface and its "
                          "provider, as --inject Interface=Provider, "
                          "found %s\n", value);
                return 2;
            }
            l->inject[options.inject_count++] = value;
            continue;
        } else if (strcmp(arg, "--dependency") == 0 ||
                   strcmp(arg, "--attribution") == 0) {
            const char *value = value_of(argc, argv, &i);
            if (value == NULL) {
                return 2;
            }
            if (arg[2] == 'd') {
                l->dependencies[options.dependency_count++] = value;
            } else {
                l->attribution[options.attribution_count++] = value;
            }
            continue;
        } else if (strcmp(arg, "--package-name") == 0) {
            slot = &options.package_name;
        } else if (strcmp(arg, "--package-version") == 0) {
            slot = &options.package_version;
        } else if (strcmp(arg, "--license") == 0) {
            slot = &options.license;
        } else if (strcmp(arg, "--license-text") == 0) {
            slot = &options.license_text;
        } else if (strcmp(arg, "-I") == 0) {
            if ((l->roots[options.root_count] =
                     value_of(argc, argv, &i)) == NULL) {
                return 2;
            }
            options.root_count++;
            continue;
        } else if (strcmp(arg, "-o") == 0) {
            slot = &options.output;
        } else if (strcmp(arg, "--target") == 0) {
            slot = &target;
        } else if (strcmp(arg, "--cpu") == 0) {
            slot = &cpu;
        } else if (strcmp(arg, "--opt") == 0) {
            slot = &options.opt;
        } else if (strcmp(arg, "--llc") == 0) {
            slot = &options.llc;
        } else if (strcmp(arg, "--runtime") == 0) {
            slot = &options.runtime;
        } else if (arg[0] == '-') {
            say_antic("unknown option %s\n", arg);
            return usage(stderr);
        } else if (ends_with(arg, ANTL_SUFFIX)) {
            if (!driver_file_named(arg)) {
                return 2;
            }
            l->libraries[options.library_count++] = arg;
            continue;
        } else if (link_is_input(arg)) {
            if (!driver_file_named(arg)) {
                return 2;
            }
            l->objects[options.object_count++] = arg;
            continue;
        } else if (options.input == NULL) {
            options.input = arg;
            continue;
        } else {
            say_antic("one input file only\n");
            return usage(stderr);
        }
        if ((*slot = value_of(argc, argv, &i)) == NULL) {
            return 2;
        }
    }

    /* DESIGN: in dev mode the first library file is the input when no
       source file is given. Each module of the graph gets its own object. */
    if (options.input == NULL && options.dev && options.library_count > 0) {
        options.input = options.libraries[0];
        options.libraries++;
        options.library_count--;
    }
    if (options.input == NULL) {
        return usage(stderr);
    }
    if (target != NULL) {
        if (!target_from_name(target, &options.target)) {
            say_antic("unknown target %s\n", target);
            return 2;
        }
    } else if (!have_host) {
        say_antic("unknown host target, pass --target\n");
        return 2;
    }
    /* The level follows the target, so --cpu is read after it and its
       name is checked against the target's architecture. */
    options.cpu = cpu_default(options.target);
    if (cpu != NULL && !cpu_from_name(cpu, options.target, &options.cpu)) {
        say_antic("%s is no processor level of %s\n", cpu,
                  target_name(options.target));
        return 2;
    }
    /* DESIGN: antic looks for the runtime archive in two places, in this
       order. An antic that sits in the bin/ of an archive takes the
       directory above itself. That is the tree of a build, and of a
       package before it is installed. An installed antic sits on the
       PATH instead, in the bin directory of the user, and the archive
       stands in the user's data directory. user_runtime_archive holds the
       rule, and the anti tool asks the same function. */
    if (options.runtime == NULL && user_runtime_archive(&home)) {
        options.runtime = text_cstr(&home);
    }
    status = driver_run(&options);
    text_free(&home);
    /* A dev object of a module without main is a success, and antic
       exits with 0 for it. */
    return status == DRIVER_OBJECT_ONLY ? 0 : status;
}

/* The arguments of main and the status of run, handed to the thread of
   platform_run_on_stack. */
struct work {
    int argc;
    char **argv;
    const struct lists *lists;
    int status;
};

static void run_work(void *context)
{
    struct work *w = context;

    w->status = run(w->argc, w->argv, w->lists);
}

int main(int argc, char **argv)
{
    struct lists lists;
    struct work work;
    int status;

    argv = platform_arguments(argv);
    /* At most argc - 1 arguments are library files or link inputs. */
    lists.libraries = alloc_zeroed((size_t)argc, sizeof *lists.libraries);
    lists.objects = alloc_zeroed((size_t)argc, sizeof *lists.objects);
    lists.roots = alloc_zeroed((size_t)argc, sizeof *lists.roots);
    lists.dependencies = alloc_zeroed((size_t)argc, sizeof *lists.dependencies);
    lists.attribution = alloc_zeroed((size_t)argc, sizeof *lists.attribution);
    lists.frameworks = alloc_zeroed((size_t)argc, sizeof *lists.frameworks);
    lists.linux_libraries =
        alloc_zeroed((size_t)argc, sizeof *lists.linux_libraries);
    lists.trace_patterns =
        alloc_zeroed((size_t)argc, sizeof *lists.trace_patterns);
    lists.inject = alloc_zeroed((size_t)argc, sizeof *lists.inject);
    work.argc = argc;
    work.argv = argv;
    work.lists = &lists;
    work.status = 1;
    status = platform_run_on_stack(run_work, &work) ? work.status : 1;
    free(lists.libraries);
    free(lists.objects);
    free(lists.roots);
    free(lists.dependencies);
    free(lists.attribution);
    free(lists.frameworks);
    free(lists.linux_libraries);
    free(lists.trace_patterns);
    free(lists.inject);
    return status;
}
