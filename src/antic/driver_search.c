/* The library files of a compilation: the files of the command line, the
   files of the imports under the search roots, the `link framework` lines
   they carry, and the load of each after the libraries it imports. */

#include "driver_parts.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "antl.h"
#include "ir.h"
#include "platform.h"
#include "say.h"
#include "sema.h"
#include "types.h"

void driver_add_path(struct paths *p, const char *path)
{
    p->items = alloc_grow(p->items, &p->capacity, p->count, sizeof *p->items);
    p->items[p->count++] = path;
}

/* The library file of module path module under the first search root that
   has one, in the memory pool, or NULL. */
static const char *search_roots(const struct options *o, const char *module,
                                struct arena *arena)
{
    struct text std_root = {0};
    size_t i;

    /* DESIGN: the standard library in std/ of the runtime archive is the
       last search root, so a program imports anti.io without -I. */
    if (o->runtime != NULL) {
        text_appendf(&std_root, "%s/%s", o->runtime, RUNTIME_STD_DIR);
    }
    for (i = 0; i < o->root_count + (o->runtime != NULL); i++) {
        struct text path = {0};
        const char *p;
        char *copy;
        text_appendf(&path, "%s/", i < o->root_count ? o->roots[i]
                                                     : text_cstr(&std_root));
        for (p = module; *p != '\0'; p++) {
            text_appendf(&path, "%c", *p == '.' ? '/' : *p);
        }
        text_append(&path, ANTL_SUFFIX);
        if (driver_file_exists(text_cstr(&path))) {
            copy = arena_alloc(arena, path.length + 1);
            memcpy(copy, text_cstr(&path), path.length + 1);
            text_free(&path);
            text_free(&std_root);
            return copy;
        }
        text_free(&path);
    }
    text_free(&std_root);
    return NULL;
}

static bool contains(const struct paths *p, const char *s)
{
    size_t i;

    for (i = 0; i < p->count; i++) {
        if (strcmp(p->items[i], s) == 0) {
            return true;
        }
    }
    return false;
}

/* The library files of the compilation. They are the files on the command
   line and, for every import that none of them holds, the file under the
   search roots. The imports of a found file are looked up too. */
/* The library files of o with the input in front, for a run whose input
   is itself a library file. The caller frees the list with free. */
const char **driver_libraries_with_input(const struct options *o)
{
    const char **list = alloc_zeroed(o->library_count + 1, sizeof *list);

    list[0] = o->input;
    /* memcpy takes no null pointer, even for no bytes, and o->libraries
       is null when no library was named. */
    if (o->library_count > 0) {
        memcpy(list + 1, o->libraries, o->library_count * sizeof *list);
    }
    return list;
}

/* driver_find_libraries, which names a file it cannot read when say is
   set. */
static bool find_libraries(const struct options *o, const struct module *tree,
                           const char *module, struct arena *arena,
                           struct paths *out, bool say)
{
    struct paths modules = {0};
    struct paths wanted = {0};
    char error[200];
    static const struct name c_module = {C_MODULE, sizeof C_MODULE - 1};
    size_t read = 0;
    size_t i;
    bool ok = true;
    bool grew = true;

    for (i = 0; i < o->library_count; i++) {
        driver_add_path(out, o->libraries[i]);
    }
    for (i = 0; i < tree->import_count; i++) {
        char *name;
        if (types_same_name(&tree->imports[i].module, &c_module)) {
            continue;
        }
        name = arena_alloc(arena, tree->imports[i].module.length + 1);
        memcpy(name, tree->imports[i].module.text,
               tree->imports[i].module.length);
        driver_add_path(&wanted, name);
    }
    while (ok && grew) {
        for (; ok && read < out->count; read++) {
            struct text bytes = {0};
            struct interface header;
            ok = say ? driver_read_bytes(out->items[read], &bytes)
                     : driver_read_bytes_quietly(out->items[read], &bytes);
            if (ok && !antl_header((const uint8_t *)bytes.data, bytes.length,
                                   arena, &header, error, sizeof error)) {
                if (say) {
                    say_antic("`%s` %s\n", out->items[read], error);
                }
                ok = false;
            }
            text_free(&bytes);
            if (ok) {
                driver_add_path(&modules, header.module);
                for (i = 0; i < header.import_count; i++) {
                    driver_add_path(&wanted, header.imports[i]);
                }
            }
        }
        grew = false;
        for (i = 0; ok && i < wanted.count; i++) {
            const char *found;
            if (contains(&modules, wanted.items[i])) {
                continue;
            }
            found = search_roots(o, wanted.items[i], arena);
            if (found != NULL && !contains(out, found)) {
                driver_add_path(out, found);
                grew = true;
            }
        }
    }
    /* DESIGN: every module but `anti.lang` sees its names without an
       import, by L-12 of docs/v2-spec.md, so the front end always loads the
       library file. It stands last where no import reaches it, and the
       driver takes it out of a program that uses none of its names. Such a
       program then links without an object of the module, as before. */
    if (ok && module != NULL && strcmp(module, LANG_MODULE) != 0 &&
        !contains(&modules, LANG_MODULE)) {
        const char *found = search_roots(o, LANG_MODULE, arena);
        if (found != NULL) {
            driver_add_path(out, found);
            out->lang_last = true;
        }
    }
    free((void *)modules.items);
    free((void *)wanted.items);
    return ok;
}

bool driver_find_libraries(const struct options *o, const struct module *tree,
                           const char *module, struct arena *arena,
                           struct paths *out)
{
    return find_libraries(o, tree, module, arena, out, true);
}

/* driver_libraries, which names a file it cannot read when say is set. */
static bool libraries(const struct options *options, struct arena *arena,
                      const char ***paths, size_t *count, bool say)
{
    struct module empty = {0};
    struct paths found = {0};
    const char **list;
    size_t n;
    size_t i;

    if (!find_libraries(options, &empty, NULL, arena, &found, say)) {
        free((void *)found.items);
        return false;
    }
    n = found.count;
    list = arena_alloc(arena, (n + 1) * sizeof *list);
    for (i = 0; i < n; i++) {
        list[i] = found.items[i];
    }
    free((void *)found.items);
    *paths = list;
    *count = n;
    return true;
}

bool driver_libraries(const struct options *options, struct arena *arena,
                      const char ***paths, size_t *count)
{
    return libraries(options, arena, paths, count, true);
}

bool driver_libraries_quietly(const struct options *options,
                              struct arena *arena, const char ***paths,
                              size_t *count)
{
    return libraries(options, arena, paths, count, false);
}

bool driver_frameworks(const char *const *paths, size_t count,
                       struct arena *arena, const char *const **names,
                       size_t *name_count)
{
    const char **list = NULL;
    const char **copy;
    size_t n = 0;
    size_t room = 0;
    size_t i;
    size_t j;
    size_t k;
    char error[200];

    for (i = 0; i < count; i++) {
        struct text bytes = {0};
        struct interface header;
        bool loaded = driver_read_bytes(paths[i], &bytes);
        if (loaded && !antl_header((const uint8_t *)bytes.data, bytes.length,
                                 arena, &header, error, sizeof error)) {
            say_antic("`%s` %s\n", paths[i], error);
            loaded = false;
        }
        if (!loaded) {
            text_free(&bytes);
            free((void *)list);
            return false;
        }
        text_free(&bytes);
        for (j = 0; j < header.framework_count; j++) {
            const char *name = header.frameworks[j];
            for (k = 0; k < n; k++) {
                if (strcmp(list[k], name) == 0) {
                    break;
                }
            }
            if (k < n) {
                continue;
            }
            list = alloc_grow(list, &room, n, sizeof *list);
            list[n++] = name;
        }
    }
    copy = arena_alloc(arena, (n + 1) * sizeof *copy);
    if (n > 0) {
        memcpy(copy, list, n * sizeof *list);
    }
    *names = copy;
    *name_count = n;
    free((void *)list);
    return true;
}

/* DESIGN: the library file at path holds the module lib, which imports
   module, the one this command compiles. The `import` of lib in the
   source tree closes the cycle, and the message stands there as the
   checker writes it, by T088. A library named on the command line that
   the source does not import has its path named instead. */
static void cycle(const struct module *tree, const char *input,
                  const char *path, const char *lib, const char *module)
{
    size_t i;

    for (i = 0; tree != NULL && i < tree->import_count; i++) {
        const struct import *imp = &tree->imports[i];
        if (strlen(lib) == imp->module.length &&
            memcmp(lib, imp->module.text, imp->module.length) == 0) {
            struct diagnostics diags = {0};
            diagnostics_add(&diags, imp->module_pos.line,
                            imp->module_pos.column,
                            "`%s` depends on `%s`, so the import forms a "
                            "cycle",
                            lib, module);
            diagnostics_print(input, &diags);
            diagnostics_free(&diags);
            return;
        }
    }
    say_antic("%s depends on `%s`, so the import forms a "
              "cycle\n",
              path, module);
}

/* No file of paths could load in the last round. Report the first import
   that no file provides, or else the cycle that blocks the files left. */
static void report_blocked(const struct paths *paths,
                           const struct interface *headers, const bool *loaded,
                           const char *module, const struct module *tree,
                           const char *input)
{
    size_t i;
    size_t j;
    size_t k;

    for (i = 0; i < paths->count; i++) {
        for (j = 0; j < headers[i].import_count && !loaded[i]; j++) {
            const char *name = headers[i].imports[j];
            bool provided = false;
            if (strcmp(name, module) == 0) {
                cycle(tree, input, paths->items[i], headers[i].module, module);
                return;
            }
            for (k = 0; k < paths->count && !provided; k++) {
                provided = strcmp(headers[k].module, name) == 0;
            }
            if (!provided) {
                say_antic("%s needs module `%s`\n", paths->items[i], name);
                return;
            }
        }
    }
    say_antic("the library files import each other in a cycle\n");
}

/* Whether every file can load after the ones it imports. loaded has a mark for
   each file that can. */
static bool in_order(const struct paths *paths,
                     const struct interface *headers, bool *loaded)
{
    size_t count = 0;
    bool grew = true;
    size_t i;
    size_t j;
    size_t k;

    while (grew) {
        grew = false;
        for (i = 0; i < paths->count; i++) {
            bool ready = !loaded[i];
            for (j = 0; j < headers[i].import_count && ready; j++) {
                ready = false;
                for (k = 0; k < paths->count && !ready; k++) {
                    ready = loaded[k] && strcmp(headers[k].module,
                                                headers[i].imports[j]) == 0;
                }
            }
            if (ready) {
                loaded[i] = true;
                count++;
                grew = true;
            }
        }
    }
    return count == paths->count;
}

/* Mark the file of the module name, of length bytes, and those it reaches by
   its imports. */
static void reach_file(const struct paths *paths,
                       const struct interface *headers, const char *name,
                       size_t length, bool *reached)
{
    size_t i;
    size_t j;

    for (i = 0; i < paths->count; i++) {
        const struct interface *h = &headers[i];
        if (reached[i] || strlen(h->module) != length ||
            memcmp(h->module, name, length) != 0) {
            continue;
        }
        reached[i] = true;
        for (j = 0; j < h->import_count; j++) {
            reach_file(paths, headers, h->imports[j], strlen(h->imports[j]),
                       reached);
        }
    }
}

/* Take the files out of paths, headers and files that the module of tree
   reaches by no import, or the first file where tree is NULL.
   DESIGN: `anti build` names the library file of every module of the project
   in each compile. A module holds nothing of one that it does not import, so
   the names of C of the two may clash, and the check of the program decides
   what stands beside what. `anti.lang` stays, and stands last where no import
   reaches it, as driver_find_libraries leaves it. */
static void keep_reached(struct paths *paths, const struct module *tree,
                         struct interface *headers, struct text *files)
{
    size_t n = paths->count;
    bool *reached = alloc_zeroed(n + 1, sizeof *reached);
    size_t lang = n;
    size_t kept = 0;
    size_t i;

    if (tree == NULL && n > 0) {
        reach_file(paths, headers, headers[0].module,
                   strlen(headers[0].module), reached);
    }
    for (i = 0; tree != NULL && i < tree->import_count; i++) {
        reach_file(paths, headers, tree->imports[i].module.text,
                   tree->imports[i].module.length, reached);
    }
    for (i = 0; i < n; i++) {
        struct text file = files[i];
        const char *path = paths->items[i];
        struct interface header = headers[i];
        if (!reached[i] && tree != NULL &&
            strcmp(header.module, LANG_MODULE) == 0) {
            lang = i;
        }
        if (reached[i]) {
            /* The file that leaves takes the place of the one that stays. */
            files[i] = files[kept];
            paths->items[i] = paths->items[kept];
            headers[i] = headers[kept];
            if (lang == kept) {
                lang = i;
            }
            files[kept] = file;
            paths->items[kept] = path;
            headers[kept] = header;
            kept++;
        }
    }
    if (lang < n) {
        struct text file = files[lang];
        const char *path = paths->items[lang];
        struct interface header = headers[lang];
        files[lang] = files[kept];
        paths->items[lang] = paths->items[kept];
        headers[lang] = headers[kept];
        files[kept] = file;
        paths->items[kept] = path;
        headers[kept] = header;
        kept++;
        paths->lang_last = true;
    }
    paths->count = kept;
    free(reached);
}

/* Read the library files and load each after the libraries it imports,
   whatever the order on the command line. The interfaces go to out in
   load order, and paths then has that order as well. */
bool driver_load_libraries(struct paths *paths, bool whole, const char *module,
                           const struct module *tree, const char *input,
                           struct arena *arena, struct types *types,
                           struct ir_module *program,
                           const struct interface **out,
                           struct ir_mark *before_lang)
{
    size_t n = paths->count;
    size_t file_count = n;
    struct text *files = alloc_zeroed(n + 1, sizeof *files);
    struct interface *headers = alloc_zeroed(n + 1, sizeof *headers);
    bool *loaded = alloc_zeroed(n + 1, sizeof *loaded);
    const char **order = alloc_zeroed(n + 1, sizeof *order);
    size_t count = 0;
    size_t i;
    size_t j;
    size_t k;
    /* The refusal of two types of one symbol names two modules and three
       names. */
    char error[1024];
    bool ok = true;
    struct antl_context into;

    into.libraries = out;
    into.types = types;
    into.arena = arena;
    into.program = program;
    for (i = 0; i < n && ok; i++) {
        ok = driver_read_bytes(paths->items[i], &files[i]);
        if (ok && !antl_header((const uint8_t *)files[i].data,
                               files[i].length, arena, &headers[i], error,
                               sizeof error)) {
            say_antic("`%s` %s\n", paths->items[i], error);
            ok = false;
        }
    }
    for (i = 0; i < n && ok; i++) {
        if (strcmp(headers[i].module, module) == 0) {
            say_antic("%s holds module `%s`, which this command "
                      "compiles\n", paths->items[i], module);
            ok = false;
        }
        for (j = 0; j < i && ok; j++) {
            if (strcmp(headers[i].module, headers[j].module) == 0) {
                say_antic("%s and %s both hold module `%s`\n",
                          paths->items[j], paths->items[i], headers[i].module);
                ok = false;
            }
        }
    }
    /* A file that cannot load is refused whether the module reaches it or
       not. */
    if (ok && !in_order(paths, headers, loaded)) {
        report_blocked(paths, headers, loaded, module, tree, input);
        ok = false;
    }
    memset(loaded, 0, n * sizeof *loaded);
    if (ok && !whole) {
        keep_reached(paths, tree, headers, files);
        n = paths->count;
    }
    while (ok && count < n) {
        for (i = 0; i < n && ok; i++) {
            bool ready = !loaded[i] &&
                         (!paths->lang_last || i + 1 < n || count + 1 == n);
            for (j = 0; j < headers[i].import_count && ready; j++) {
                bool found = false;
                for (k = 0; k < count && !found; k++) {
                    found = strcmp(out[k]->module, headers[i].imports[j]) == 0;
                }
                ready = found;
            }
            if (!ready) {
                continue;
            }
            if (before_lang != NULL && i + 1 == n) {
                *before_lang = ir_module_mark(program);
            }
            into.library_count = count;
            out[count] = antl_read((const uint8_t *)files[i].data,
                                   files[i].length, &into, error,
                                   sizeof error);
            if (out[count] == NULL) {
                say_antic("`%s` %s\n", paths->items[i], error);
                ok = false;
            } else {
                loaded[i] = true;
                order[count++] = paths->items[i];
            }
        }
    }
    for (i = 0; ok && i < count; i++) {
        paths->items[i] = order[i];
    }
    for (i = 0; i < file_count; i++) {
        text_free(&files[i]);
    }
    free(order);
    free(files);
    free(headers);
    free(loaded);
    return ok;
}
