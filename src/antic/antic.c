/* The side of antic behind antic.h: the walks over a source and a library
   file that the commands of anti ask for. The page of `anti doc` is
   docpage.c. */

#include "antic.h"

#include <string.h>

#include "alloc.h"
#include "antl.h"
#include "ast.h"
#include "diagnostic.h"
#include "notice.h"
#include "parser.h"
#include "types.h"

bool antic_library_header(const uint8_t *data, size_t size,
                          struct arena *arena, struct package *package,
                          const char **module, char *error,
                          size_t error_size)
{
    struct interface iface;

    memset(&iface, 0, sizeof iface);
    if (!antl_header(data, size, arena, &iface, error, error_size)) {
        return false;
    }
    *package = iface.package;
    *module = iface.module;
    return true;
}

bool antic_library_imports(const uint8_t *data, size_t size,
                           struct arena *arena, const char *const **imports,
                           size_t *count)
{
    struct interface iface;
    char error[200];

    memset(&iface, 0, sizeof iface);
    if (!antl_header(data, size, arena, &iface, error, sizeof error)) {
        return false;
    }
    *imports = iface.imports;
    *count = iface.import_count;
    return true;
}

void antic_notice_lines(struct text *out,
                        const struct package *const *packages, size_t count)
{
    struct text marked = {0};
    size_t begin = sizeof ANTI_NOTICE_BEGIN - 1;
    size_t end = sizeof ANTI_NOTICE_END - 1;

    notice_text(&marked, packages, count);
    text_append_bytes(out, marked.data + begin, marked.length - begin - end);
    text_free(&marked);
}

void antic_component_license(const char *component, struct text *out)
{
    notice_component_license(component, out);
}

bool antic_library_starts(const uint8_t *data, size_t size)
{
    return antl_starts(data, size);
}

size_t antic_library_length(const uint8_t *data, size_t size)
{
    return antl_length(data, size);
}

bool antic_tokens(const char *source, size_t length, struct arena *arena,
                  struct token_list *out)
{
    struct diagnostics diags = {0};
    bool ok = lexer_lex(source, length, arena, &diags, out);

    diagnostics_free(&diags);
    return ok;
}

bool antic_is_identifier(const char *name)
{
    struct arena arena = {0};
    struct token_list tokens = {0};
    bool word = antic_tokens(name, strlen(name), &arena, &tokens) &&
                tokens.count >= 1 && tokens.items[0].kind == TOKEN_IDENT &&
                (tokens.count == 1 || tokens.items[1].kind == TOKEN_EOF) &&
                types_find_name(name, strlen(name)) == TYPE_NAME_NONE;

    lexer_token_list_free(&tokens);
    arena_free(&arena);
    return word;
}

static bool named(const struct name *a, const char *text)
{
    size_t n = strlen(text);

    return a->length == n && memcmp(a->text, text, n) == 0;
}

/* A copy of the name in the memory pool, ending in a zero byte. */
static const char *pool_name(struct arena *arena, const struct name *name)
{
    char *copy = arena_alloc(arena, alloc_sum(name->length, 1));

    memcpy(copy, name->text, name->length);
    copy[name->length] = '\0';
    return copy;
}

/* Whether the module declares `fn main`, and the names its `tests` block
   declares. */
static void outline_functions(const struct module *tree, struct arena *arena,
                              struct antic_outline *out)
{
    const char **tests =
        arena_alloc(arena, alloc_product(tree->item_count + 1, sizeof *tests));
    size_t i;

    for (i = 0; i < tree->item_count; i++) {
        const struct item *it = tree->items[i];
        if (it->kind != ITEM_FN) {
            continue;
        }
        if (it->in_tests) {
            tests[out->test_count++] = pool_name(arena, &it->name);
        } else {
            out->has_main = out->has_main || named(&it->name, "main");
        }
    }
    out->tests = tests;
}

bool antic_outline(const char *path, const char *source, size_t length,
                   struct arena *arena, struct antic_outline *out)
{
    struct diagnostics diags = {0};
    struct token_list tokens = {0};
    struct module *tree = NULL;
    const char **imports;
    size_t i;
    bool ok = false;

    memset(out, 0, sizeof *out);
    if (!lexer_lex(source, length, arena, &diags, &tokens) ||
        !parser_parse(source, &tokens, arena, &diags, &tree)) {
        diagnostics_print(path, &diags);
        goto done;
    }
    outline_functions(tree, arena, out);
    imports = arena_alloc(arena, alloc_product(tree->import_count + 1,
                                               sizeof *imports));
    for (i = 0; i < tree->import_count; i++) {
        if (!named(&tree->imports[i].module, C_MODULE)) {
            imports[out->import_count++] =
                pool_name(arena, &tree->imports[i].module);
        }
    }
    out->imports = imports;
    ok = true;
done:
    lexer_token_list_free(&tokens);
    diagnostics_free(&diags);
    return ok;
}
