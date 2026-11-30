/* anti bind: bindings of C libraries, and the C header of a library
   file. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "antic.h"
#include "arena.h"
#include "bind.h"
#include "bindmodel.h"
#include "deps.h"
#include "driver.h"
#include "files.h"
#include "fmt.h"
#include "manifest.h"
#include "modpath.h"
#include "say.h"
#include "text.h"
#include "units.h"

/* DESIGN: the header comes from the same driver call that `antic --lib`
   writes its header with, over the interfaces of the library file and
   its imports. The two cannot drift, and the test anti_bind_header
   compares their bytes. The file takes the name of the last segment of
   the module, as the library of --lib does without -o. The module path
   comes from the package header of the library file, so the name of the
   file and the separators of its path decide nothing. */
int bind_header(const char *library, const char *out_dir,
                const char *runtime, const char *const *roots, size_t root_count)
{
    struct options o;
    struct arena arena = {0};
    struct package package;
    struct text header = {0};
    struct text path = {0};
    enum target target;
    enum cpu_level cpu;
    const char *module;
    int status = 1;

    if (!unit_host(&target, &cpu)) {
        return 2;
    }
    unit_options(&o, NULL, runtime, roots, root_count, target, cpu);
    o.input = library;
    if (!unit_library_header(library, &arena, &package, &module) ||
        !files_make_dirs_or_say(out_dir) || !driver_library_header(&o, &header)) {
        goto done;
    }
    text_appendf(&path, "%s/%s%s", out_dir, modpath_last(module),
                 HEADER_SUFFIX);
    if (files_write(text_cstr(&path), &header)) {
        status = 0;
    }

done:
    text_free(&header);
    text_free(&path);
    arena_free(&arena);
    return status;
}

/* DESIGN: the module of a binding is anti.<name>, where the name is the
   file name without its extension, and without `_api` for a description
   of rlparser. raylib_api.json gives anti.raylib and miniaudio.h gives
   anti.miniaudio, the two modules docs/tooling-addendum.md names. */
static void default_module(const char *input, struct text *out)
{
    const char *base = files_base_name(input);
    const char *dot = strrchr(base, '.');
    size_t n = dot != NULL ? (size_t)(dot - base) : strlen(base);

    if (n > 4 && strncmp(base + n - 4, "_api", 4) == 0) {
        n -= 4;
    }
    text_appendf(out, "anti.%.*s", (int)n, base);
}

static bool write_named(const char *dir, const char *name,
                        const struct text *bytes)
{
    struct text path = {0};
    bool ok;

    text_appendf(&path, "%s/%s", dir, name);
    ok = files_write(text_cstr(&path), bytes);
    text_free(&path);
    return ok;
}

/* DESIGN: a binding is Anti in the canonical form of `anti fmt`, so a
   binding committed into a tree that `anti fmt --check` guards stands as
   the generator wrote it. The formatter takes the writer's text, which
   keeps the writer free of the rules of line width. */
static bool write_formatted(const char *dir, const char *name,
                            const struct text *bytes)
{
    struct text formatted = {0};
    bool ok;

    if (!fmt_source(bytes->data != NULL ? bytes->data : "", bytes->length,
                    &formatted)) {
        say_anti("bind wrote %s, and it does not lex\n", name);
        text_free(&formatted);
        return false;
    }
    ok = write_named(dir, name, &formatted);
    text_free(&formatted);
    return ok;
}

int bind_run(const struct bind_request *q)
{
    struct bind_module b;
    struct text module = {0};
    struct text bytes = {0};
    struct text out = {0};
    struct text name = {0};
    struct text sources = {0};
    const char **headers = NULL;
    const char **names = NULL;
    size_t header_count = 1 + q->more_header_count;
    size_t i;
    size_t bound = 0;
    size_t keyword;
    int status = 1;

    memset(&b, 0, sizeof b);
    if (q->module != NULL) {
        text_append(&module, q->module);
    } else {
        default_module(q->input, &module);
    }
    b.module = text_cstr(&module);
    /* The binding is a module that antic compiles, so its module is a
       module path, whether the file name gives it or --module names it.
       T466 of docs/audit/tests-findings.md. */
    if (!manifest_name_valid(b.module) ||
        modpath_keyword(b.module, &keyword) != NULL) {
        say_anti("`%s` is no module path, whose segments are lowercase "
                 "identifiers and no keyword\n",
                 b.module);
        goto done;
    }
    b.library = modpath_last(b.module);
    b.source = files_base_name(q->input);
    b.defines = q->defines;
    b.define_count = q->define_count;
    b.sources = b.source;
    if (q->clang) {
        struct bind_clang_request c;
        /* Every header in order, and their file names, which the shim,
           the probe and the comment of the module name. */
        headers = files_array(header_count, sizeof *headers);
        names = files_array(header_count, sizeof *names);
        headers[0] = q->input;
        for (i = 0; i < q->more_header_count; i++) {
            headers[i + 1] = q->more_headers[i];
        }
        for (i = 0; i < header_count; i++) {
            names[i] = files_base_name(headers[i]);
            text_appendf(&sources, "%s%s",
                         i == 0                    ? ""
                         : i + 1 == header_count ? " and "
                                                 : ", ",
                         names[i]);
        }
        b.sources = text_cstr(&sources);
        b.header = b.source;
        b.headers = names;
        b.header_count = header_count;
        memset(&c, 0, sizeof c);
        c.headers = headers;
        c.header_count = header_count;
        c.runtime = q->runtime;
        c.target = q->target;
        c.includes = q->includes;
        c.include_count = q->include_count;
        c.defines = q->defines;
        c.define_count = q->define_count;
        if (!bind_read_clang(&b, &c)) {
            goto done;
        }
    } else {
        struct text header = {0};
        text_appendf(&header, "%s.h", b.library);
        b.header = bind_strdup(&b, text_cstr(&header));
        b.headers = &b.header;
        b.header_count = 1;
        text_free(&header);
        if (!files_read_reported(q->input, &bytes) ||
            !bind_read_api(&b, (const unsigned char *)bytes.data,
                           bytes.length)) {
            goto done;
        }
    }
    bind_settle(&b);
    if (!files_make_dirs_or_say(q->out_dir)) {
        goto done;
    }
    bind_write_module(&b, &out);
    text_appendf(&name, "%s.anti", b.library);
    if (!write_formatted(q->out_dir, text_cstr(&name), &out)) {
        goto done;
    }
    if (bind_needs_shim(&b)) {
        out.length = 0;
        name.length = 0;
        bind_write_shim(&b, &out);
        text_appendf(&name, "shim_%s.c", b.library);
        if (!write_named(q->out_dir, text_cstr(&name), &out)) {
            goto done;
        }
    }
    if (q->probe) {
        out.length = 0;
        name.length = 0;
        bind_write_probe_c(&b, &out);
        text_appendf(&name, "probe_%s.c", b.library);
        if (!write_named(q->out_dir, text_cstr(&name), &out)) {
            goto done;
        }
        out.length = 0;
        name.length = 0;
        bind_write_probe_anti(&b, &out);
        text_appendf(&name, "probe_%s.anti", b.library);
        if (!write_formatted(q->out_dir, text_cstr(&name), &out)) {
            goto done;
        }
    }
    for (i = 0; i < b.functions.count; i++) {
        const struct bind_function *f = b.functions.items[i];
        bound += f->bound ? 1 : 0;
    }
    printf("bind: %s from %s, %zu functions%s, %zu warning%s\n", b.module,
           b.sources, bound, bind_needs_shim(&b) ? " and a shim" : "",
           b.warnings, b.warnings == 1 ? "" : "s");
    status = 0;

done:
    free(b.records.items);
    free(b.enums.items);
    free(b.functions.items);
    free(b.consts.items);
    arena_free(&b.arena);
    text_free(&module);
    text_free(&bytes);
    text_free(&out);
    text_free(&name);
    text_free(&sources);
    free((void *)headers);
    free((void *)names);
    return status;
}
