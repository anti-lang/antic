/* `anti check`: every check that writes no artifact of a program.

   DESIGN: the front end and then the formatting run as two classes, and
   the first failing class ends the run. The front-end class writes the
   interface file of each module into the work directory. A module that
   imports another of the project needs it, and that file is the only
   thing the command writes of the project. A module that a listed file
   imports and the command line does not name gets its interface file and
   no check, by T1342 of docs/audit/tests-findings.md. In a project with a
   dependency build_dependencies writes the lock file and builds a path
   dependency. */

#include "check.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "build.h"
#include "cpu.h"
#include "deps.h"
#include "driver.h"
#include "files.h"
#include "fmt.h"
#include "inputs.h"
#include "manifest.h"
#include "project.h"
#include "say.h"
#include "target.h"
#include "text.h"
#include "units.h"

/* The options every call of the run shares, over the options of a
   project compile that unit_options gives. */
static bool base_options(struct options *o, const char *package,
                         const char *runtime, const char *const *roots,
                         size_t root_count)
{
    enum target target;
    enum cpu_level cpu;

    if (!unit_host(&target, &cpu)) {
        return false;
    }
    unit_options(o, package, runtime, roots, root_count, target, cpu);
    o->front_end = true;
    /* A warning fails the check, as it fails a release build. */
    o->warnings_as_errors = true;
    return true;
}

/* Whether u imports a unit that its entry of missing marks. */
static bool import_missing(const struct unit *units, size_t count,
                           const bool *missing, const struct unit *u)
{
    size_t i;
    size_t j;

    for (i = 0; i < u->import_count; i++) {
        for (j = 0; j < count; j++) {
            if (missing[j] && strcmp(text_cstr(&units[j].path),
                                     text_cstr(&u->imports[i])) == 0) {
                return true;
            }
        }
    }
    return false;
}

/* The front end on every file, and with all_targets once per target. The
   host writes the interface file of each module, which the imports of the
   next module read, and counts the warnings. Each compile takes the
   library files that graph gives for its module. The first listed units
   are the files of the check. The rest are the modules they import, whose
   warnings stay warnings, as in a dev build. A module that imports one
   without a library file is passed over: the mistake is in the other, and
   the front end would only say that it cannot find it. */
static size_t front_end_class(const struct unit *units, size_t count,
                              size_t listed,
                              const struct dep_graph *graph,
                              const size_t *order, const struct options *base,
                              size_t *warnings, bool all_targets,
                              size_t *targets)
{
    bool *missing = files_array(count + 1, sizeof *missing);
    size_t failed = 0;
    size_t i;
    int t;

    *targets = 1;
    for (i = 0; i < count; i++) {
        const struct unit *u = &units[order[i]];
        struct options o = *base;
        const char **libraries;
        if (!u->parsed) {
            failed++;
            missing[order[i]] = true;
            continue;
        }
        if (import_missing(units, count, missing, u)) {
            missing[order[i]] = true;
            continue;
        }
        libraries = deps_library_files(graph, text_cstr(&u->path),
                                       &o.library_count);
        o.libraries = libraries;
        o.input = u->source;
        o.output = text_cstr(&u->library);
        o.library = true;
        if (order[i] < listed) {
            o.warning_count = warnings;
        } else {
            o.warnings_as_errors = false;
        }
        if (!unit_library(&o, NULL)) {
            failed++;
            missing[order[i]] = true;
        }
        free((void *)libraries);
    }
    if (!all_targets) {
        free(missing);
        return failed;
    }
    for (t = 0; t < TARGET_COUNT; t++) {
        if ((enum target)t == base->target) {
            continue;
        }
        (*targets)++;
        for (i = 0; i < count; i++) {
            const struct unit *u = &units[order[i]];
            struct options o = *base;
            const char **libraries;
            if (!u->parsed || order[i] >= listed ||
                import_missing(units, count, missing, u)) {
                continue;
            }
            libraries = deps_library_files(graph, text_cstr(&u->path),
                                           &o.library_count);
            o.libraries = libraries;
            o.input = u->source;
            o.target = (enum target)t;
            o.cpu = cpu_default(o.target);
            if (driver_run(&o) != 0) {
                failed++;
            }
            free((void *)libraries);
        }
    }
    free(missing);
    return failed;
}

/* The line of the first byte the two texts do not share, counted from
   one. Both end with a newline, so a text that runs out is a line that
   differs as well. */
static int first_difference(const struct text *a, const struct text *b)
{
    const char *left = text_cstr(a);
    const char *right = text_cstr(b);
    size_t shorter = a->length < b->length ? a->length : b->length;
    int line = 1;
    size_t i;

    for (i = 0; i < shorter; i++) {
        if (left[i] != right[i]) {
            return line;
        }
        line += left[i] == '\n';
    }
    return line;
}

/* DESIGN: the class writes the canonical text of each file and compares
   the bytes, which is the test `anti fmt --check` runs. It reported the
   rules against the token stream while `anti fmt` was not built. */
static size_t format_class(const struct unit *units, size_t count)
{
    size_t findings = 0;
    size_t i;

    for (i = 0; i < count; i++) {
        struct text source = {0};
        struct text formed = {0};
        if (!files_read_reported(units[i].source, &source)) {
            findings++;
        } else if (!fmt_source(text_cstr(&source), source.length, &formed)) {
            /* A file the lexer refuses is the front-end class's to
               report, and that class runs before this one. */
            findings++;
            fprintf(stderr, "%s:1:1: error: the file does not lex, so it has "
                            "no canonical form\n", units[i].source);
        } else if (formed.length != source.length ||
                   memcmp(text_cstr(&formed), text_cstr(&source),
                          formed.length) != 0) {
            findings++;
            fprintf(stderr, "%s:%d:1: error: the line is not the one "
                            "`anti fmt` writes\n", units[i].source,
                    first_difference(&source, &formed));
        }
        text_free(&source);
        text_free(&formed);
    }
    return findings;
}

int check_run(const struct check_request *r)
{
    struct files_list found = {0};
    struct inputs seen = {0};
    char hex[65];
    struct options base;
    struct dep_graph graph = {0};
    const char **search = NULL;
    struct text package = {0};
    struct text src = {0};
    struct text test = {0};
    struct text build = {0};
    struct text work_text = {0};
    const char *work = r->work;
    struct unit *units = NULL;
    const char **path_roots = NULL;
    size_t path_root_count;
    size_t *order = NULL;
    size_t targets = 1;
    size_t failed;
    size_t count = 0;
    size_t unit_count = 0;
    size_t warnings = 0;
    size_t i;
    int status = 0;

    /* DESIGN: the package name of the manifest rides on every call, and
       the interface files this run writes carry it. The source and the test
       directory are search roots of the run, because the directories
       under them mirror the module paths. */
    if (!manifest_layout_read(MANIFEST_FILE, &src, &test, &build,
                              &package)) {
        status = 1;
        goto done;
    }
    /* Without --work the files of the run stand in the build directory
       of `[layout]`, by Q7 of "Answers of 2026-10-24". */
    if (work == NULL) {
        text_appendf(&work_text, "%s/check", text_cstr(&build));
        work = text_cstr(&work_text);
    }
    /* R160 of "Rules of 2026-10-13": a project without a source is a
       wrong use of the command, which ends with 2 as `anti doc` does. */
    if (r->source_count == 0 &&
        !project_sources(text_cstr(&src), text_cstr(&test), &found)) {
        status = found.count == 0 ? 2 : 1;
        goto done;
    }
    if (!build_dependencies(".", r->runtime, &graph) ||
        !files_make_dirs_or_say(work)) {
        status = 1;
        goto done;
    }
    count = r->source_count > 0 ? r->source_count : found.count;
    unit_count = count;
    units = files_array(count + 1, sizeof *units);
    path_roots = files_array(r->root_count + 2, sizeof *path_roots);
    search = files_array(r->root_count + 3, sizeof *search);
    path_root_count = 0;
    for (i = 0; i < r->root_count; i++) {
        path_roots[path_root_count++] = r->roots[i];
    }
    path_roots[path_root_count++] = text_cstr(&src);
    path_roots[path_root_count++] = text_cstr(&test);
    /* The work directory holds the interface files of this run, and the
       roots hold the sources. All of them are search roots, the work
       directory first, so a module of the run wins. */
    search[0] = work;
    for (i = 0; i < path_root_count; i++) {
        search[i + 1] = path_roots[i];
    }
    if (!base_options(&base, package.length > 0 ? text_cstr(&package) : NULL,
                      r->runtime, search, path_root_count + 1)) {
        status = 2;
        goto done;
    }
    for (i = 0; i < count; i++) {
        const char *source =
            r->source_count > 0 ? r->sources[i] : text_cstr(&found.items[i]);
        /* The front end and the formatting each read the file as well. */
        inputs_digest(&seen, INPUT_USER, source, hex);
        unit_read(source, path_roots, path_root_count, work, &units[i]);
    }
    if (!units_add_imported(&units, &unit_count, path_roots, path_root_count,
                            work)) {
        status = 1;
        goto done;
    }
    for (i = count; i < unit_count; i++) {
        inputs_digest(&seen, INPUT_USER, units[i].source, hex);
    }
    order = files_array(unit_count + 1, sizeof *order);
    if (!unit_order(units, unit_count, order)) {
        status = 1;
        goto done;
    }

    failed = front_end_class(units, unit_count, count, &graph, order, &base,
                             &warnings, r->all_targets, &targets);
    printf("anti check: front end: %zu file%s, %zu target%s, %zu warning%s",
           count, count == 1 ? "" : "s", targets, targets == 1 ? "" : "s",
           warnings, warnings == 1 ? "" : "s");
    if (failed > 0) {
        printf(", %zu failed\n", failed);
        status = 1;
        goto done;
    }
    printf("\n");

    failed = format_class(units, count);
    printf("anti check: formatting: %zu file%s", count, count == 1 ? "" : "s");
    if (failed > 0) {
        printf(", %zu finding%s\n", failed, failed == 1 ? "" : "s");
        status = 1;
        goto done;
    }
    printf("\n");

    /* DESIGN: no class of its own checks the patterns. The front end
       compiles every pattern literal with PCRE2, as antic does in every
       build, so a malformed one fails the first class. */

    if (!inputs_unchanged(&seen)) {
        status = 1;
    }

done:
    inputs_free(&seen);
    for (i = 0; i < unit_count; i++) {
        unit_free(&units[i]);
    }
    free(units);
    free(order);
    free((void *)search);
    free((void *)path_roots);
    deps_free(&graph);
    text_free(&package);
    text_free(&src);
    text_free(&test);
    text_free(&build);
    text_free(&work_text);
    files_list_free(&found);
    return status;
}
