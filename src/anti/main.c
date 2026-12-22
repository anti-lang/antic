/* The command line of `anti`, its usage text and one function per
   command, which reads the options of the command into its request and
   calls the file of the command. */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "antic.h"
#include "bind.h"
#include "build.h"
#include "check.h"
#include "doc.h"
#include "files.h"
#include "fmt.h"
#include "licensing.h"
#include "manifest.h"
#include "modpath.h"
#include "say.h"
#include "sdk.h"
#include "platform.h"
#include "project.h"
#include "symmap.h"
#include "syms.h"
#include "target.h"
#include "userdirs.h"
#include "test.h"
#include "text.h"

/* The text stands in more than one literal, since C99 guarantees a
   length of 4095 bytes for one. */
static int usage(FILE *out)
{
    fputs("usage: anti new <name>\n"
          "       anti build [--release] [--target <t>|all] [--offline]\n"
          "                  [--strip-docs] [--cpu <level>] [--memory-checks]\n"
          "                  [--lib static|shared] [--bundle-runtime]\n"
          "                  [--soname] [--runtime <dir>] [--llvm-ar <path>]\n"
          "                  [--profile-generate]\n"
          "                  [--profile-use <file>] [--lto full|thin|none]\n"
          "       anti run [--release] [--cpu <level>] [--offline]\n"
          "                [--memory-checks|--no-memory-checks]\n"
          "                [--profile-generate] [--profile-use <file>]\n"
          "                [--lto full|thin|none] [--runtime <dir>]\n"
          "                [-- <argument>...]\n"
          "       anti sdk export [--sdk <MacOSX.sdk>] [-o <dir>]\n"
          "       anti sdk import <bundle> [--sysroot <dir>]\n"
          "       anti test [--release] [--memory-checks|--no-memory-checks]\n"
          "                 [--work <dir>] [-I <dir>] [--runtime <dir>]\n"
          "                 [<file.anti>...]\n"
          "       anti check [--targets all] [--work <dir>] [-I <dir>]\n"
          "                  [--runtime <dir>] [<file.anti>...]\n"
          "       anti doc [--markdown] [-o <dir>] [--work <dir>] [-I <dir>]\n"
          "                [--runtime <dir>]\n"
          "                [<file.anti>|<file.antl>...]\n"
          "       anti fmt [--check] [<file.anti>...]\n"
          "       anti bind <api.json>|--clang <header>... [-o <dir>]\n"
          "                 [--module <path>] [--target <t>]\n"
          "                 [-I <dir>] [-D <name>[=<value>]] [--runtime <dir>]\n"
          "       anti symbols inventory <dir> [--from <dir>]\n"
          "                              [--out <symbols.zip>]\n"
          "       anti symbols check <dir> [--symbols <symbols.zip>]...\n"
          "       anti symbols resolve <trace.txt> --symbols <symbols.zip>...\n"
          "       anti license [--runtime <dir>]\n"
          "       anti license --project [--notice] [<options of build>]\n"
          "       anti license --from <binary> [--runtime <dir>]\n"
          "       anti license --from-archive <library>\n",
          out);
    fputs("\n"
          "new writes a project of the default layout: anti.toml, src/ with\n"
          "one module whose path is the package name, and test/. The name is\n"
          "a module path of at least two segments, and the directory takes\n"
          "its last segment.\n"
          "\n"
          "build reads anti.toml of the current directory, resolves the\n"
          "dependencies into anti.lock, fetches every library file it needs\n"
          "and compiles the project. Dev mode is the default: one object per\n"
          "module, cached by the digest of its input, the compiler version\n"
          "and the target, with -g and the dev-mode checks on. --release\n"
          "compiles the whole program in one call, without -g and with the\n"
          "checks off, and writes the symbols archive beside the program.\n"
          "Both write build/<target>/<mode>/ and dist/<target>/<mode>/. A\n"
          "project without `main` is a library project, whose build writes\n"
          "the library file of each module. --lib static and --lib shared\n"
          "write a library for C instead, with its header beside it.\n"
          "\n"
          "run builds for the host and runs what it wrote, with the arguments\n"
          "after --.\n"
          "\n"
          "The memory checks are on in run and test. They check every load\n"
          "and store while the program runs and report the leaks at exit,\n"
          "and a report ends the program with status 1. run and test put it\n"
          "through Anti's symbolizer, so each frame names its function, file\n"
          "and line. --no-memory-checks turns them off, and --memory-checks\n"
          "turns them on in build. A release build has none.\n"
          "\n"
          "sdk export packs the .tbd stubs and the version of Apple's SDK into\n"
          "apple-sdk-<version>.tar.xz, on a Mac. sdk import unpacks that bundle\n"
          "into the sysroot of Anti on any host, for a program that names a\n"
          "framework. Apple's licence governs where the bundle may be used.\n"
          "\n"
          "test compiles each module with its `tests` block, writes a runner\n"
          "that calls every test of the module, links it and runs it. Every\n"
          "other build drops the block. --release runs the same tests with\n"
          "the checks and the assertions off. In a project and without -I it\n"
          "first writes or reuses the library file of every module of the\n"
          "source directory, as a build of the same mode does, and finds the\n"
          "modules there. Without a file it then tests every module of the\n"
          "source directory that declares a test.\n"
          "\n"
          "fmt writes every source in the canonical form of the formatter\n"
          "rules: one tab per level, an item body whose brace opens on its own\n"
          "line, a statement block whose brace opens on the line of the\n"
          "statement, no parentheses around a whole condition, one statement\n"
          "per line and a doc comment re-wrapped at 80 columns. --check writes\n"
          "nothing and lists the files that differ. Without a file it takes\n"
          "every source under the directories that `[layout]` of anti.toml\n"
          "names.\n"
          "\n"
          "doc writes one page per module and an index of them. A page comes\n"
          "from the public interface of a library file, so no source is\n"
          "needed. A source is compiled to its library file in the work\n"
          "directory first. The pages are plain semantic HTML with a\n"
          "fixed set of class names and no styling, or Markdown with\n"
          "--markdown, which passes the doc text through unchanged.\n"
          "\n"
          "check runs the front end on every source, with every warning as an\n"
          "error, and then compares each file with the form `anti fmt` writes.\n"
          "The first step that fails ends the run. It writes no artifact of a\n"
          "program and reports one line per step. Without a\n"
          "file it takes every source under the directories that `[layout]`\n"
          "of anti.toml names. --targets all runs the front end once per\n"
          "target, so a program that type-checks on the host is proven to\n"
          "type-check on all six.\n",
          out);
    fputs("\n"
          "bind writes a binding module from raylib_api.json, or from C\n"
          "headers with --clang, which runs clang on them in order. The\n"
          "module is anti.<name of the first file> unless --module names\n"
          "another, and it goes to <dir>/<last segment>.anti with\n"
          "shim_<name>.c beside it when a header has inline functions.\n"
          "-I and -D reach clang and the shim. The layout of every struct is\n"
          "antic's, never clang's.\n"
          "\n"
          "symbols inventory finds the programs in the directory of a\n"
          "deployment and folds the symbols archive of each into one\n"
          "archive keyed by build id, with an index.toml of module, id,\n"
          "version and source. --from names the directory of the archives,\n"
          "which otherwise stand beside each binary. symbols check reports per\n"
          "module whether its symbols are present, stale or missing, and\n"
          "exits with 1 unless every one is present. symbols resolve prints a\n"
          "raw trace with the function and the line of every frame whose\n"
          "build id an archive holds, and leaves every other frame raw.\n"
          "\n"
          "license prints a notice: one line per package with its version\n"
          "and licence, then each licence text once, followed by the\n"
          "upstream source of the component where the runtime archive\n"
          "records one. Alone it prints the licence of antic and anti and\n"
          "every component of the runtime archive. --project builds the\n"
          "project and prints the packages it links, from anti.lock and\n"
          "the bundled modules it imports, for --target or the host, and\n"
          "with --notice it writes them as NOTICE.txt in dist/, the file\n"
          "build writes beside a program and a shared library. --from\n"
          "prints the notice that a program or a shared library of Anti\n"
          "carries, and --from-archive the licence fields of the package\n"
          "header in a static library of --lib static.\n",
          out);
    return out == stdout ? 0 : 2;
}

/* `anti symbols` and its three commands. */
static int symbols_command(int argc, char **argv)
{
    const char **symbols = files_array((size_t)argc, sizeof *symbols);
    const char *path = NULL;    /* the directory, or the trace of resolve */
    const char *from = NULL;
    const char *out = "symbols.zip";
    size_t count = 0;
    int status;
    int i;

    for (i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--from") == 0 && i + 1 < argc) {
            from = argv[++i];
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out = argv[++i];
        } else if (strcmp(argv[i], "--symbols") == 0 && i + 1 < argc) {
            symbols[count++] = argv[++i];
        } else if (argv[i][0] != '-' && path == NULL) {
            path = argv[i];
        } else {
            status = usage(stderr);
            goto done;
        }
    }
    if (strcmp(argv[2], "inventory") == 0 && path != NULL && count == 0) {
        status = syms_inventory(path, from, out);
    } else if (strcmp(argv[2], "check") == 0 && path != NULL &&
               from == NULL) {
        status = syms_check(path, symbols, count);
    } else if (strcmp(argv[2], "resolve") == 0 && path != NULL &&
               count > 0 && from == NULL) {
        status = syms_resolve(path, symbols, count);
    } else {
        status = usage(stderr);
    }
done:
    free((void *)symbols);
    return status;
}

/* DESIGN: anti finds the runtime archive where antic does, by the one
   rule in user_runtime_archive. That is the directory above the running
   executable when it holds lib/, and the user's data directory
   otherwise. Every command without --runtime calls it.

   DESIGN: the sysroot of the runtime archive lies beside its lib/, so it
   is found wherever the archive is. --sysroot names another one. */
static bool default_sysroot(struct text *out)
{
    struct text archive = {0};

    if (!user_runtime_archive(&archive)) {
        text_free(&archive);
        return false;
    }
    text_appendf(out, "%s/%s", text_cstr(&archive), RUNTIME_SYSROOT_DIR);
    text_free(&archive);
    return true;
}

/* The paths of every file in found, as sources of a command. The array
   points into found, which outlives it, and the caller frees the array
   with free. */
static const char **sources_of(const struct files_list *found)
{
    const char **sources = files_array(found->count + 1, sizeof *sources);
    size_t i;

    for (i = 0; i < found->count; i++) {
        sources[i] = text_cstr(&found->items[i]);
    }
    return sources;
}

/* `B-7`: whether a command builds with the memory checks, into checks. on
   and off are --memory-checks and --no-memory-checks of its command line,
   and by_default is true for run and test, which build with them unless
   the command line says otherwise. Returns 0, or the exit status of a
   command line that is refused. */
static int decide_memory_checks(bool on, bool off, bool release,
                                bool by_default, bool *checks)
{
    if (on && release) {
        say_anti("a release build has no memory checks\n");
        return 2;
    }
    if (on && off) {
        say_anti("--memory-checks and --no-memory-checks exclude each "
                 "other\n");
        return 2;
    }
    *checks = on || (by_default && !off && !release);
    return 0;
}

/* Read the options of `anti build` from argv[from] on into request, for
   the three commands that build a project: build, run and license
   --project. Returns 0, or the exit status of a command line that is
   refused. */
static int build_options(int argc, char **argv, int from,
                         struct build_request *out)
{
    struct build_request request = *out;
    bool checks_on = false;
    bool checks_off = false;
    enum lto lto;
    int status;
    int i;

    for (i = from; i < argc; i++) {
        if (request.run && strcmp(argv[i], "--") == 0) {
            request.arguments = (const char *const *)&argv[i + 1];
            break;
        } else if (strcmp(argv[i], "--release") == 0) {
            request.release = true;
        } else if (strcmp(argv[i], "--offline") == 0) {
            request.offline = true;
        } else if (strcmp(argv[i], "--strip-docs") == 0) {
            request.strip_docs = true;
        } else if (strcmp(argv[i], "--memory-checks") == 0) {
            checks_on = true;
        } else if (request.run &&
                   strcmp(argv[i], "--no-memory-checks") == 0) {
            checks_off = true;
        } else if (strcmp(argv[i], "--profile-generate") == 0) {
            request.profile_generate = true;
        } else if (strcmp(argv[i], "--profile-use") == 0 && i + 1 < argc) {
            request.profile_use = argv[++i];
        } else if (strcmp(argv[i], "--lto") == 0 && i + 1 < argc) {
            request.lto = argv[++i];
        } else if (strcmp(argv[i], "--bundle-runtime") == 0) {
            request.bundle_runtime = true;
        } else if (strcmp(argv[i], "--soname") == 0) {
            request.soname = true;
        } else if (strcmp(argv[i], "--target") == 0 && i + 1 < argc) {
            request.target = argv[++i];
        } else if (strcmp(argv[i], "--cpu") == 0 && i + 1 < argc) {
            request.cpu = argv[++i];
        } else if (strcmp(argv[i], "--runtime") == 0 && i + 1 < argc) {
            request.runtime = argv[++i];
        } else if (strcmp(argv[i], "--llvm-ar") == 0 && i + 1 < argc) {
            request.llvm_ar = argv[++i];
        } else if (strcmp(argv[i], "--lib") == 0 && i + 1 < argc) {
            i++;
            if (strcmp(argv[i], "static") == 0) {
                request.lib = BUILD_LIB_STATIC;
            } else if (strcmp(argv[i], "shared") == 0) {
                request.lib = BUILD_LIB_SHARED;
            } else {
                return usage(stderr);
            }
        } else {
            return usage(stderr);
        }
    }
    /* R159 of "Rules of 2026-10-13": run builds a program for this
       machine and takes the options of its usage alone. */
    if (request.run) {
        const char *refused = request.target != NULL      ? "--target"
                              : request.lib != BUILD_PROGRAM ? "--lib"
                              : request.bundle_runtime   ? "--bundle-runtime"
                              : request.soname           ? "--soname"
                              : request.strip_docs       ? "--strip-docs"
                              : request.llvm_ar != NULL  ? "--llvm-ar"
                                                         : NULL;
        if (refused != NULL) {
            say_anti("run builds a program for this machine, so "
                     "it takes no %s\n", refused);
            return 2;
        }
    }
    status = decide_memory_checks(checks_on, checks_off, request.release,
                                  request.run, &request.memory_checks);
    if (status != 0) {
        return status;
    }
    /* DESIGN: antic takes a profile in the one call of release mode, and
       a library for C or the objects of dev mode would leave it out. */
    if ((request.profile_generate || request.profile_use != NULL) &&
        (!request.release || request.lib != BUILD_PROGRAM)) {
        say_anti("--profile-generate and --profile-use build a program "
                 "with --release, without --lib\n");
        return 2;
    }
    /* DESIGN: --lto acts on the one antic call of release mode, as a
       profile does, and antic takes both together. */
    if (request.lto != NULL && !link_lto_from_name(request.lto, &lto)) {
        say_anti("--lto takes full, thin or none, not %s\n",
                 request.lto);
        return 2;
    }
    if (request.lto != NULL &&
        (!request.release || request.lib != BUILD_PROGRAM)) {
        say_anti("--lto builds a program with --release, without --lib\n");
        return 2;
    }
    /* R157 of "Rules of 2026-10-13": both options shape a library for C,
       and a program would pass them by. */
    if (request.soname && request.lib == BUILD_PROGRAM) {
        say_anti("--soname builds a library, with --lib\n");
        return 2;
    }
    if (request.bundle_runtime && request.lib == BUILD_PROGRAM) {
        say_anti("--bundle-runtime builds a library, with --lib\n");
        return 2;
    }
    *out = request;
    return 0;
}

/* Run the build of request with the runtime archive anti finds where
   the request names none. */
static int build_with_runtime(struct build_request *request)
{
    struct text home = {0};
    int status;

    if (request->runtime == NULL && user_runtime_archive(&home)) {
        request->runtime = text_cstr(&home);
    }
    status = build_run(request);
    text_free(&home);
    return status;
}

/* `anti build` and `anti run`. */
static int build_command(int argc, char **argv)
{
    struct build_request request;
    enum target host;
    int status;

    memset(&request, 0, sizeof request);
    request.root = ".";
    request.run = strcmp(argv[1], "run") == 0;
    status = build_options(argc, argv, 2, &request);
    if (status != 0) {
        return status;
    }
    /* `TOOL-4`: run builds for the host, whatever the default targets of
       the manifest are. */
    if (request.run) {
        if (!target_host(&host)) {
            say_anti("this host is no target of Anti\n");
            return 1;
        }
        request.target = target_name(host);
    }
    return build_with_runtime(&request);
}

static bool command_takes_value(const char *command, const char *option);

/* `anti license --project [--notice]` with the options of `anti build`
   in rest: the build of the project, which prints its notice or writes
   it as NOTICE.txt.

   [provisional] DESIGN: one notice is one text, so the form that prints
   takes one target, the one of --target or the host, and never the lists
   of `[targets]`. The build of a static library prints the line that
   links it, which would stand before the notice, so that form writes the
   file. */
static int license_project(int count, char **rest, bool notice)
{
    struct build_request request;
    enum target host;
    int status;

    memset(&request, 0, sizeof request);
    request.root = ".";
    request.notice = notice ? BUILD_NOTICE_WRITE : BUILD_NOTICE_PRINT;
    status = build_options(count, rest, 0, &request);
    if (status != 0) {
        return status;
    }
    if (!notice) {
        if (request.target != NULL && strcmp(request.target, "all") == 0) {
            say_anti("license --project prints the notice of one target, "
                     "so it takes --target <os>-<cpu> and not all\n");
            return 2;
        }
        if (request.lib == BUILD_LIB_STATIC) {
            say_anti("the build of a static library prints the line that "
                     "links it, so license --project --lib static takes "
                     "--notice\n");
            return 2;
        }
        if (request.target == NULL) {
            if (!target_host(&host)) {
                say_anti("this host is no target of Anti, so license "
                         "--project needs --target\n");
                return 1;
            }
            request.target = target_name(host);
        }
    }
    return build_with_runtime(&request);
}

/* `anti license` in its five forms: over the runtime archive, over the
   project of the current directory with --project, over a binary with
   --from and over a static library with --from-archive. The line of each
   component in the record of upstream sources follows its text, so the
   forms that print a component read the runtime archive: the one
   --runtime names, or the one anti finds by the rule of user_runtime_archive,
   as every other command does. */
static int license_command(int argc, char **argv)
{
    struct text notice = {0};
    struct text runtime = {0};
    char **rest = files_array((size_t)argc + 1, sizeof *rest);
    const char *binary = NULL;
    const char *archive = NULL;
    bool project = false;
    bool written = false;
    bool bad = false;
    int count = 0;
    int status = 1;
    int i;

    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--project") == 0) {
            project = true;
        } else if (strcmp(argv[i], "--notice") == 0) {
            written = true;
        } else {
            rest[count++] = argv[i];
            /* T309: the word after an option that takes a value is its
               value, by the [provisional] entry of R155, so --notice and
               --project there name a binary and a directory. */
            if (command_takes_value("license", argv[i]) && i + 1 < argc) {
                rest[count++] = argv[++i];
            }
        }
    }
    if (project) {
        status = license_project(count, rest, written);
        goto done;
    }
    for (i = 0; i < count && !bad; i++) {
        if (strcmp(rest[i], "--from") == 0 && i + 1 < count &&
            binary == NULL) {
            binary = rest[++i];
        } else if (strcmp(rest[i], "--from-archive") == 0 && i + 1 < count &&
                   archive == NULL) {
            archive = rest[++i];
        } else if (strcmp(rest[i], "--runtime") == 0 && i + 1 < count &&
                   runtime.length == 0) {
            text_append(&runtime, rest[++i]);
        } else {
            bad = true;
        }
    }
    if (bad || written || (binary != NULL && archive != NULL) ||
        (archive != NULL && runtime.length > 0)) {
        status = usage(stderr);
        goto done;
    }
    if (archive != NULL) {
        status = licensing_from_archive(archive);
        goto done;
    }
    if (runtime.length == 0 && !user_runtime_archive(&runtime)) {
        say_anti("the system does not say where the runtime archive is, "
                 "so license needs --runtime\n");
    } else if (binary == NULL) {
        status = licensing_plain(text_cstr(&runtime));
    } else if (licensing_text_of(binary, &notice) &&
               licensing_add_sources(&notice, text_cstr(&runtime))) {
        fputs(text_cstr(&notice), stdout);
        status = 0;
    }
done:
    free(rest);
    text_free(&notice);
    text_free(&runtime);
    return status;
}

/* `anti check`. */
static int check_command(int argc, char **argv)
{
    struct check_request request = {0};
    const char **sources = files_array((size_t)argc, sizeof *sources);
    const char **roots = files_array((size_t)argc, sizeof *roots);
    const char *work = NULL;
    const char *runtime = NULL;
    struct text home = {0};
    size_t count = 0;
    size_t root_count = 0;
    bool all_targets = false;
    int status;
    int i;

    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--targets") == 0 && i + 1 < argc &&
            strcmp(argv[i + 1], "all") == 0) {
            all_targets = true;
            i++;
        } else if (strcmp(argv[i], "--work") == 0 && i + 1 < argc) {
            work = argv[++i];
        } else if (strcmp(argv[i], "--runtime") == 0 && i + 1 < argc) {
            runtime = argv[++i];
        } else if (strcmp(argv[i], "-I") == 0 && i + 1 < argc) {
            roots[root_count++] = argv[++i];
        } else if (argv[i][0] == '-') {
            status = usage(stderr);
            goto done;
        } else {
            sources[count++] = argv[i];
        }
    }
    if (runtime == NULL && user_runtime_archive(&home)) {
        runtime = text_cstr(&home);
    }
    request.sources = sources;
    request.source_count = count;
    request.roots = roots;
    request.root_count = root_count;
    request.work = work;
    request.runtime = runtime;
    request.all_targets = all_targets;
    status = check_run(&request);

done:
    free((void *)sources);
    free((void *)roots);
    text_free(&home);
    return status;
}

/* `anti doc`. */
static int doc_command(int argc, char **argv)
{
    struct doc_request request = {0};
    const char **sources = files_array((size_t)argc, sizeof *sources);
    const char **roots = files_array((size_t)argc, sizeof *roots);
    const char **listed = NULL;
    struct files_list found = {0};
    struct text src = {0};
    struct text test = {0};
    struct text build = {0};
    struct text package = {0};
    struct text home = {0};
    struct text out_text = {0};
    struct text work_text = {0};
    const char *out = NULL;
    const char *work = NULL;
    const char *runtime = NULL;
    size_t count = 0;
    size_t root_count = 0;
    enum doc_form form = DOC_HTML;
    int status;
    int i;

    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--markdown") == 0) {
            form = DOC_MARKDOWN;
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out = argv[++i];
        } else if (strcmp(argv[i], "--work") == 0 && i + 1 < argc) {
            work = argv[++i];
        } else if (strcmp(argv[i], "--runtime") == 0 && i + 1 < argc) {
            runtime = argv[++i];
        } else if (strcmp(argv[i], "-I") == 0 && i + 1 < argc) {
            roots[root_count++] = argv[++i];
        } else if (argv[i][0] == '-') {
            status = usage(stderr);
            goto done;
        } else {
            sources[count++] = argv[i];
        }
    }
    if (runtime == NULL && user_runtime_archive(&home)) {
        runtime = text_cstr(&home);
    }
    /* DESIGN: without a file the command takes the source directory of
       `[layout]` from project_sources, as `anti check` and `anti fmt` do,
       so the three read the same files. The test directory holds no
       module a reader of the library documents. Every compile carries the
       package name, with a file or without. Without -o and --work the
       pages and the files of the run stand in the build directory of
       `[layout]`, by Q7 of "Answers of 2026-10-24". */
    if (!manifest_layout_read(MANIFEST_FILE, &src, &test, &build,
                              &package)) {
        status = 1;
        goto done;
    }
    if (out == NULL) {
        text_appendf(&out_text, "%s/doc", text_cstr(&build));
        out = text_cstr(&out_text);
    }
    if (work == NULL) {
        text_appendf(&work_text, "%s/doc-work", text_cstr(&build));
        work = text_cstr(&work_text);
    }
    if (count == 0) {
        if (!project_sources(text_cstr(&src), NULL, &found)) {
            status = found.count == 0 ? 2 : 1;
            goto done;
        }
        listed = sources_of(&found);
        count = found.count;
        if (root_count == 0) {
            roots[root_count++] = text_cstr(&src);
        }
    }
    request.sources = listed != NULL ? listed : sources;
    request.source_count = count;
    request.roots = roots;
    request.root_count = root_count;
    request.out = out;
    request.work = work;
    request.package = package.length > 0 ? text_cstr(&package) : NULL;
    request.runtime = runtime;
    request.form = form;
    status = doc_run(&request);

done:
    free((void *)sources);
    free((void *)roots);
    free((void *)listed);
    files_list_free(&found);
    text_free(&src);
    text_free(&test);
    text_free(&build);
    text_free(&package);
    text_free(&home);
    text_free(&out_text);
    text_free(&work_text);
    return status;
}

/* `anti fmt`. */
static int fmt_command(int argc, char **argv)
{
    const char **sources = files_array((size_t)argc, sizeof *sources);
    const char **listed = NULL;
    struct files_list found = {0};
    struct text src = {0};
    struct text test = {0};
    struct text build = {0};
    struct text package = {0};
    size_t count = 0;
    bool check = false;
    int status;
    int i;

    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--check") == 0) {
            check = true;
        } else if (argv[i][0] == '-') {
            status = usage(stderr);
            goto done;
        } else {
            sources[count++] = argv[i];
        }
    }
    /* DESIGN: without a file the command takes the source and the test
       directory of `[layout]` from project_sources, as `anti check` does,
       so that the two read the same files. */
    if (count == 0) {
        if (!manifest_layout_read(MANIFEST_FILE, &src, &test, &build,
                                  &package)) {
            status = 1;
            goto done;
        }
        if (!project_sources(text_cstr(&src), text_cstr(&test), &found)) {
            status = found.count == 0 ? 2 : 1;
            goto done;
        }
        listed = sources_of(&found);
        count = found.count;
    }
    status = fmt_run(listed != NULL ? listed : sources, count, check);

done:
    free((void *)sources);
    free((void *)listed);
    files_list_free(&found);
    text_free(&src);
    text_free(&test);
    text_free(&build);
    text_free(&package);
    return status;
}

/* The build of the modules of the project in the current directory for
   the host, in release mode when release is true and in dev mode
   otherwise, and with the memory checks when memory_checks is true. It
   writes or reuses the library file of each, links nothing and records
   itself into tested. */
static bool build_for_tests(const char *runtime, bool release,
                            bool memory_checks, struct build_tested *tested)
{
    struct build_request request;
    enum target host;

    if (!target_host(&host)) {
        say_anti("this host is no target of Anti\n");
        return false;
    }
    memset(&request, 0, sizeof request);
    request.root = ".";
    request.target = target_name(host);
    request.runtime = runtime;
    request.release = release;
    request.memory_checks = memory_checks;
    request.tested = tested;
    return build_run(&request) == 0;
}

/* `anti test`. */
static int test_command(int argc, char **argv)
{
    struct test_request request = {0};
    const char **sources = files_array((size_t)argc, sizeof *sources);
    const char **roots = files_array((size_t)argc, sizeof *roots);
    const char *work = NULL;
    const char *runtime = NULL;
    struct build_tested tested = {0};
    struct files_list found = {0};
    struct text src = {0};
    struct text test = {0};
    struct text build = {0};
    struct text work_text = {0};
    struct text package = {0};
    struct text home = {0};
    const char *project_roots[2];
    const char **listed = NULL;
    const char **libraries = NULL;
    size_t count = 0;
    size_t root_count = 0;
    size_t j;
    bool release = false;
    bool checks_on = false;
    bool checks_off = false;
    bool memory_checks;
    bool project;
    int status;
    int i;

    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--release") == 0) {
            release = true;
        } else if (strcmp(argv[i], "--memory-checks") == 0) {
            checks_on = true;
        } else if (strcmp(argv[i], "--no-memory-checks") == 0) {
            checks_off = true;
        } else if (strcmp(argv[i], "--work") == 0 && i + 1 < argc) {
            work = argv[++i];
        } else if (strcmp(argv[i], "--runtime") == 0 && i + 1 < argc) {
            runtime = argv[++i];
        } else if (strcmp(argv[i], "-I") == 0 && i + 1 < argc) {
            roots[root_count++] = argv[++i];
        } else if (argv[i][0] == '-') {
            status = usage(stderr);
            goto done;
        } else {
            sources[count++] = argv[i];
        }
    }
    status = decide_memory_checks(checks_on, checks_off, release, true,
                                  &memory_checks);
    if (status != 0) {
        goto done;
    }
    /* The runtime archive lies beside bin/, as sdk import finds it. */
    if (runtime == NULL && user_runtime_archive(&home)) {
        runtime = text_cstr(&home);
    }
    /* DESIGN: the manifest is `anti.toml` of the project root, and
       `anti test` runs there. A project without one names no package,
       which is no error. Without --work the files of the run stand in the
       build directory of `[layout]`, by Q7 of "Answers of 2026-10-24". */
    if (!manifest_layout_read(MANIFEST_FILE, &src, &test, &build,
                              &package)) {
        status = 1;
        goto done;
    }
    if (work == NULL) {
        text_appendf(&work_text, "%s/tests", text_cstr(&build));
        work = text_cstr(&work_text);
    }
    request.sources = sources;
    request.source_count = count;
    request.roots = roots;
    request.root_count = root_count;
    request.work = work;
    request.package = package.length > 0 ? text_cstr(&package) : NULL;
    /* DESIGN: Q4 of "Answers of 2026-11-06, second set" in
       docs/decisions.md. In a project, a run without -I writes or reuses
       the library file of every module of the source directory as a build
       of `anti build` does, and finds the modules there. A run with
       --release takes the release build, by Q3 of "Answers of 2026-11-06,
       third set", and a dev run the dev build. The work
       directory is made first, so a layout that has no room for it is
       the first message, as it is outside a project. The package name is
       the one of the build, which names a project without one. By Q2 of
       "Answers of 2026-11-06, fourth set" the run reuses the objects of
       that build and caches its own files beside them, so the build
       carries --memory-checks of the run. With -I, and outside a
       project, the run takes its files and its roots alone. */
    project = root_count == 0 && files_exists(MANIFEST_FILE);
    if (project) {
        if (!files_make_dirs_or_say(work) ||
            !build_for_tests(runtime, release, memory_checks, &tested)) {
            status = 1;
            goto done;
        }
        project_roots[0] = text_cstr(&tested.src);
        project_roots[1] = text_cstr(&tested.lib_dir);
        request.roots = project_roots;
        request.root_count = 2;
        request.package = text_cstr(&tested.package);
        libraries = files_array(tested.library_count + 1, sizeof *libraries);
        for (j = 0; j < tested.library_count; j++) {
            libraries[j] = text_cstr(&tested.libraries[j]);
        }
        request.project = true;
        request.tested = &tested;
        request.libraries = libraries;
        request.library_count = tested.library_count;
        /* [provisional] Without a file the run takes every module of the
           source directory that declares a test, as `anti build` takes
           the modules of that directory alone. */
        if (count == 0) {
            if (!project_sources(text_cstr(&tested.src), NULL, &found)) {
                status = found.count == 0 ? 2 : 1;
                goto done;
            }
            listed = sources_of(&found);
            request.sources = listed;
            request.source_count = found.count;
            request.tested_only = true;
        }
    }
    request.runtime = runtime;
    request.release = release;
    request.memory_checks = memory_checks;
    status = test_run(&request);

done:
    build_tested_free(&tested);
    files_list_free(&found);
    free((void *)listed);
    free((void *)libraries);
    text_free(&src);
    text_free(&test);
    text_free(&build);
    text_free(&work_text);
    text_free(&package);
    free((void *)sources);
    free((void *)roots);
    text_free(&home);
    return status;
}

/* `anti bind`, of an API description or of C headers with --clang. */
static int bind_command(int argc, char **argv)
{
    const char **roots = files_array((size_t)argc, sizeof *roots);
    const char **defines = files_array((size_t)argc, sizeof *defines);
    const char **more = NULL;
    struct bind_request request;
    struct text home = {0};
    size_t root_count = 0;
    int status;
    int i;

    memset(&request, 0, sizeof request);
    request.out_dir = ".";
    request.includes = roots;
    request.defines = defines;
    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--clang") == 0 && i + 1 < argc) {
            request.clang = true;
            request.input = argv[++i];
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            request.out_dir = argv[++i];
        } else if (strcmp(argv[i], "--runtime") == 0 && i + 1 < argc) {
            request.runtime = argv[++i];
        } else if (strcmp(argv[i], "--module") == 0 && i + 1 < argc) {
            request.module = argv[++i];
        } else if (strcmp(argv[i], "--target") == 0 && i + 1 < argc) {
            request.target = argv[++i];
        } else if (strcmp(argv[i], "-I") == 0 && i + 1 < argc) {
            roots[root_count++] = argv[++i];
        } else if (strcmp(argv[i], "-D") == 0 && i + 1 < argc) {
            defines[request.define_count++] = argv[++i];
        } else if (argv[i][0] != '-' && request.input == NULL) {
            request.input = argv[i];
        } else if (argv[i][0] != '-' && request.clang) {
            /* Q4 of "Answers of 2026-11-01" in docs/decisions.md: the
               headers after the first go into the same module. */
            if (more == NULL) {
                more = files_array((size_t)argc, sizeof *more);
                request.more_headers = more;
            }
            more[request.more_header_count++] = argv[i];
        } else {
            status = usage(stderr);
            goto done;
        }
    }
    if (request.input == NULL) {
        status = usage(stderr);
        goto done;
    }
    if (request.runtime == NULL && user_runtime_archive(&home)) {
        request.runtime = text_cstr(&home);
    }
    request.include_count = root_count;
    status = bind_run(&request);

done:
    free((void *)roots);
    free((void *)defines);
    free((void *)more);
    text_free(&home);
    return status;
}

/* `anti sdk export` and `anti sdk import`. */
static int sdk_command(int argc, char **argv)
{
    struct text sysroot = {0};
    const char *sdk = NULL;
    const char *out = ".";
    int status;
    int i;

    if (strcmp(argv[2], "export") == 0) {
        for (i = 3; i < argc; i++) {
            if (strcmp(argv[i], "--sdk") == 0 && i + 1 < argc) {
                sdk = argv[++i];
            } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
                out = argv[++i];
            } else {
                return usage(stderr);
            }
        }
        return sdk_export(sdk, out);
    }
    if (strcmp(argv[2], "import") != 0 || argc < 4) {
        return usage(stderr);
    }
    for (i = 4; i < argc; i++) {
        if (strcmp(argv[i], "--sysroot") == 0 && i + 1 < argc) {
            text_append(&sysroot, argv[++i]);
        } else {
            status = usage(stderr);
            goto done;
        }
    }
    if (sysroot.length == 0 && !default_sysroot(&sysroot)) {
        say_anti("the system does not say where anti is, so pass "
                 "--sysroot\n");
        status = 1;
        goto done;
    }
    status = sdk_import(argv[3], text_cstr(&sysroot));

done:
    text_free(&sysroot);
    return status;
}

/* The options of each command that take a value, as one list per
   command: the name of the command, then its options, then NULL. sdk
   names the two commands of sdk, and license reads the options of build
   after --project. */
static const char *const value_options[] = {
    "build", "--target", "--cpu", "--lto", "--lib", "--profile-use",
    "--runtime", "--llvm-ar", NULL,
    "run", "--target", "--cpu", "--lto", "--lib", "--profile-use",
    "--runtime", "--llvm-ar", NULL,
    "check", "--targets", "--work", "--runtime", "-I", NULL,
    "doc", "-o", "--work", "--runtime", "-I", NULL,
    "test", "--work", "--runtime", "-I", NULL,
    "bind", "--clang", "-o", "--runtime", "--module", "--target", "-I",
    "-D", NULL,
    "symbols", "--from", "--out", "--symbols", NULL,
    "sdk", "--sdk", "-o", "--sysroot", NULL,
    "license", "--from", "--from-archive", "--runtime", "--target",
    "--cpu", "--lto", "--lib", "--profile-use", "--llvm-ar", NULL,
    NULL};

/* Whether option takes a value in the command of the list at list. */
static bool takes_value(const char *const *list, const char *option)
{
    for (list++; *list != NULL; list++) {
        if (strcmp(*list, option) == 0) {
            return true;
        }
    }
    return false;
}

/* The list of value_options of command, from the option after its name,
   or NULL for a command that takes no value. */
static const char *const *values_of(const char *command)
{
    const char *const *list = value_options;

    while (*list != NULL && strcmp(*list, command) != 0) {
        while (*list != NULL) {
            list++;
        }
        list++;
    }
    return *list != NULL ? list : NULL;
}

/* Whether option takes a value in command. */
static bool command_takes_value(const char *command, const char *option)
{
    const char *const *list = values_of(command);

    return list != NULL && takes_value(list, option);
}

/* R155 of "Rules of 2026-10-13": an option that takes a value and stands
   last gets one line that names it, and 2, as antic gives. A word after
   such an option is its value, whatever it looks like, as the parser of
   each command reads it. Returns false when argv lacks no value. */
static bool lacks_value(int argc, char **argv)
{
    const char *const *list = values_of(argv[1]);
    int i;

    if (list == NULL) {
        return false;
    }
    /* symbols and sdk name a command of their own before the options. */
    i = strcmp(argv[1], "symbols") == 0 || strcmp(argv[1], "sdk") == 0 ? 3
                                                                         : 2;
    for (; i < argc; i++) {
        /* What follows `--` of `anti run` belongs to the program. */
        if (strcmp(argv[1], "run") == 0 && strcmp(argv[i], "--") == 0) {
            return false;
        }
        if (!takes_value(list, argv[i])) {
            continue;
        }
        if (i + 1 == argc) {
            say_anti("%s needs a value\n", argv[i]);
            return true;
        }
        i++;
    }
    return false;
}

static int command(int argc, char **argv)
{
    /* R155 of "Rules of 2026-10-13": --help prints the usage whatever
       follows it. */
    if (argc >= 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        return usage(stdout);
    }
    if (argc >= 3 && lacks_value(argc, argv)) {
        return 2;
    }
    /* The version of the tool is the version of Anti, which the build
       takes from tools/version. Step 10 of a release reads it from a
       fresh install, beside the one antic prints. */
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        printf("anti %s\n", ANTIC_VERSION);
        return 0;
    }
    if (argc >= 3 && strcmp(argv[1], "new") == 0) {
        if (argc != 3 || argv[2][0] == '-') {
            return usage(stderr);
        }
        return project_new(argv[2]);
    }
    if (argc >= 2 && (strcmp(argv[1], "build") == 0 ||
                      strcmp(argv[1], "run") == 0)) {
        return build_command(argc, argv);
    }
    if (argc >= 2 && strcmp(argv[1], "check") == 0) {
        return check_command(argc, argv);
    }
    if (argc >= 2 && strcmp(argv[1], "doc") == 0) {
        return doc_command(argc, argv);
    }
    if (argc >= 2 && strcmp(argv[1], "fmt") == 0) {
        return fmt_command(argc, argv);
    }
    if (argc >= 2 && strcmp(argv[1], "test") == 0) {
        return test_command(argc, argv);
    }
    if (argc >= 2 && strcmp(argv[1], "bind") == 0) {
        return bind_command(argc, argv);
    }
    if (argc >= 3 && strcmp(argv[1], "symbols") == 0) {
        return symbols_command(argc, argv);
    }
    if (argc >= 3 && strcmp(argv[1], "sdk") == 0) {
        return sdk_command(argc, argv);
    }
    if (argc >= 2 && strcmp(argv[1], "license") == 0) {
        return license_command(argc, argv);
    }
    return usage(stderr);
}

/* The arguments of main and the status of command, handed to the thread
   of platform_run_on_stack. anti runs the compiler in its own process, so
   its work takes the stack antic's does. */
struct work {
    int argc;
    char **argv;
    int status;
};

static void command_work(void *context)
{
    struct work *w = context;

    w->status = command(w->argc, w->argv);
}

int main(int argc, char **argv)
{
    struct work work;

    platform_set_tool("anti");
    platform_binary_stdout();
    work.argc = argc;
    work.argv = platform_arguments(argv);
    work.status = 1;
    return platform_run_on_stack(command_work, &work) ? work.status : 1;
}
