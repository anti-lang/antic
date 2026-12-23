/* The stages that pipeline.h declares: a source lexed and parsed,
   checked, or checked and lowered for the unit tests, a compilation of
   several modules, the checks of what the checker accepts and refuses,
   and the IR print without the types of the runtime. */

#include "../binary_stdio.h"
#include "pipeline.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "antic.h"
#include "antl.h"
#include "check.h"
#include "lower.h"
#include "optimize.h"
#include "parser.h"
#include "rt_abi.h"
#include "sema.h"

/* The first message of d, or an empty text when a stage failed without
   one. */
static const char *first_message(const struct diagnostics *d)
{
    return d->count > 0 ? d->items[0].message : "";
}

void parsed_run(struct parsed *p, const char *source)
{
    memset(p, 0, sizeof *p);
    CHECK(lexer_lex(source, strlen(source), &p->arena, &p->diags,
                    &p->tokens));
    p->ok = parser_parse(source, &p->tokens, &p->arena, &p->diags,
                         &p->module);
}

void parsed_release(struct parsed *p)
{
    lexer_token_list_free(&p->tokens);
    diagnostics_free(&p->diags);
    arena_free(&p->arena);
}

void parses_to(const char *source, const char *expected)
{
    struct parsed p;
    struct text out = {0};
    size_t i;

    parsed_run(&p, source);
    CHECK(p.ok);
    for (i = 0; i < p.diags.count; i++) {
        check_failures++;
        fprintf(stderr, "unexpected: %d:%d: %s\n", p.diags.items[i].line,
                p.diags.items[i].column, p.diags.items[i].message);
    }
    if (p.module != NULL) {
        ast_dump(&out, p.module);
        CHECK_STR(text_cstr(&out), expected);
    }
    text_free(&out);
    parsed_release(&p);
}

void checked_run(struct checked *c, const char *source)
{
    checked_run_as(c, "main", source);
}

void checked_run_as(struct checked *c, const char *name, const char *source)
{
    struct sema_inputs in;

    memset(c, 0, sizeof *c);
    types_init(&c->types, &c->arena);
    c->parsed = lexer_lex(source, strlen(source), &c->arena, &c->diags,
                          &c->tokens) &&
                parser_parse(source, &c->tokens, &c->arena, &c->diags,
                             &c->module);
    if (!c->parsed) {
        fprintf(stderr, "syntax error in test source: %s\n%s\n",
                first_message(&c->diags), source);
        check_failures++;
        return;
    }
    memset(&in, 0, sizeof in);
    in.module_name = name;
    in.types = &c->types;
    in.arena = &c->arena;
    in.diags = &c->diags;
    c->ok = sema_check(c->module, &in);
}

void checked_release(struct checked *c)
{
    lexer_token_list_free(&c->tokens);
    diagnostics_free(&c->diags);
    arena_free(&c->arena);
}

void print_diagnostics(const struct diagnostics *d, const char *source)
{
    size_t i;

    for (i = 0; i < d->count; i++) {
        fprintf(stderr, "  %d:%d: %s\n", d->items[i].line, d->items[i].column,
                d->items[i].message);
    }
    fprintf(stderr, "%s\n", source);
}

void expect_accepted(bool ok, const struct diagnostics *d, const char *source)
{
    if (!ok) {
        check_failures++;
        fprintf(stderr, "rejected:\n");
        print_diagnostics(d, source);
    }
}

void expect_refused(bool ok, const struct diagnostics *d, const char *source,
                    int line, int column, const char *message)
{
    if (ok || d->count == 0) {
        check_failures++;
        fprintf(stderr, "accepted, expected %d:%d: %s\n%s\n", line, column,
                message, source);
    } else if (d->items[0].line != line || d->items[0].column != column ||
               strcmp(d->items[0].message, message) != 0) {
        check_failures++;
        fprintf(stderr, "expected %d:%d: %s\ngot\n", line, column, message);
        print_diagnostics(d, source);
    }
}

void accepts(const char *source)
{
    struct checked c;

    checked_run(&c, source);
    if (c.parsed) {
        expect_accepted(c.ok, &c.diags, source);
    }
    checked_release(&c);
}

void rejects(const char *source, int line, int column, const char *message)
{
    struct checked c;

    checked_run(&c, source);
    if (c.parsed) {
        expect_refused(c.ok, &c.diags, source, line, column, message);
    }
    checked_release(&c);
}

void rejects_with(const char *source, const char *message)
{
    struct checked c;

    checked_run(&c, source);
    if (!c.parsed) {
        /* checked_run counted the failure. */
    } else if (c.ok || c.diags.count == 0) {
        check_failures++;
        fprintf(stderr, "accepted, expected: %s\n%s\n", message, source);
    } else if (strcmp(c.diags.items[0].message, message) != 0) {
        check_failures++;
        fprintf(stderr, "expected %s\ngot      %s\n%s\n", message,
                c.diags.items[0].message, source);
    }
    checked_release(&c);
}

void lowered_run(struct lowered *l, const char *source)
{
    checked_run(&l->front, source);
    ir_module_init(&l->ir, &l->front.arena, "main");
    l->ok = l->front.ok;
    if (l->front.parsed && !l->front.ok) {
        check_failures++;
        fprintf(stderr, "test source does not check: %s\n%s\n",
                first_message(&l->front.diags), source);
    }
    if (l->ok) {
        lower_module(l->front.module, "main", &l->ir, false);
    }
}

void lowered_release(struct lowered *l)
{
    ir_module_free(&l->ir);
    checked_release(&l->front);
}

void compilation_open(struct compilation *c)
{
    memset(c, 0, sizeof *c);
    types_init(&c->types, &c->arena);
}

void compilation_close(struct compilation *c)
{
    size_t i;

    for (i = 0; i < c->token_lists; i++) {
        lexer_token_list_free(&c->tokens[i]);
    }
    diagnostics_free(&c->diags);
    arena_free(&c->arena);
}

struct module *compilation_check(struct compilation *c, const char *name,
                                 const char *source, bool *ok)
{
    struct token_list *tokens;
    struct module *module = NULL;
    struct sema_inputs in;

    *ok = false;
    if (c->token_lists == COMPILATION_MODULES) {
        check_failures++;
        fprintf(stderr, "module %s is one past the %d of a compilation\n",
                name, COMPILATION_MODULES);
        return NULL;
    }
    tokens = &c->tokens[c->token_lists++];
    memset(&in, 0, sizeof in);
    in.module_name = name;
    in.libraries = c->libraries;
    in.library_count = c->library_count;
    in.types = &c->types;
    in.arena = &c->arena;
    in.diags = &c->diags;
    *ok = lexer_lex(source, strlen(source), &c->arena, &c->diags, tokens) &&
          parser_parse(source, tokens, &c->arena, &c->diags, &module);
    if (*ok) {
        module->compile_copies = c->compile_copies;
        *ok = sema_check(module, &in);
    }
    return module;
}

void compilation_add(struct compilation *c, const struct interface *iface)
{
    if (c->library_count == COMPILATION_MODULES) {
        check_failures++;
        fprintf(stderr, "a library is one past the %d of a compilation\n",
                COMPILATION_MODULES);
        return;
    }
    c->libraries[c->library_count++] = iface;
}

struct interface *compilation_read(struct compilation *c,
                                   const uint8_t *data, size_t size,
                                   struct ir_module *program, char *error,
                                   size_t error_size)
{
    struct antl_context in;
    struct interface *read;
    uint8_t *sealed = alloc_zeroed(size, 1);

    in.libraries = c->libraries;
    in.library_count = c->library_count;
    in.types = &c->types;
    in.arena = &c->arena;
    in.program = program;
    if (size > 0) {
        memcpy(sealed, data, size);
    }
    if (size >= ANTL_PREFIX_SIZE) {
        antl_seal(sealed, size);
    }
    read = antl_read(sealed, size, &in, error, error_size);
    free(sealed);
    return read;
}

/* Whether the call in calls the runtime with the text of a failed check,
   anti_rt_check_failed or anti_rt_float_check_failed. */
static bool calls_check_failed(const struct ir_module *m,
                               const struct ir_inst *in)
{
    return in->op == IR_CALL && in->a.kind == IR_FUNC &&
           in->a.as.index < m->function_count &&
           (strcmp(m->functions[in->a.as.index]->name,
                   rt_name(RT_FN_CHECK_FAILED)) == 0 ||
            strcmp(m->functions[in->a.as.index]->name,
                   rt_name(RT_FN_FLOAT_CHECK_FAILED)) == 0) &&
           in->arg_count > 0 && in->args[0].kind == IR_TEMP;
}

/* Whether the temporary t of the function f is the text a call of
   anti_rt_check_failed prints. */
static bool is_check_argument(const struct ir_module *m,
                              const struct ir_function *f, uint32_t t)
{
    size_t j;
    size_t k;

    for (j = 0; j < f->block_count; j++) {
        const struct ir_block *b = f->blocks[j];
        for (k = 0; k < b->count; k++) {
            if (calls_check_failed(m, &b->insts[k]) &&
                b->insts[k].args[0].as.temp == t) {
                return true;
            }
        }
    }
    return false;
}

/* Whether the global g of m is the text of a failed check: a call of
   anti_rt_check_failed prints every address of it, and there is one. The
   optimizer folds the failure block of a check into others, so the call
   tells the text and the kind of the block does not. */
static bool is_check_text(const struct ir_module *m, uint32_t g)
{
    bool named = false;
    size_t i;
    size_t j;
    size_t k;

    for (i = 0; i < m->function_count; i++) {
        const struct ir_function *f = m->functions[i];
        for (j = 0; j < f->block_count; j++) {
            const struct ir_block *b = f->blocks[j];
            for (k = 0; k < b->count; k++) {
                const struct ir_inst *in = &b->insts[k];
                if (in->op != IR_ADDR || in->a.kind != IR_GLOBAL ||
                    in->a.as.index != g) {
                    continue;
                }
                if (!is_check_argument(m, f, in->result)) {
                    return false;
                }
                named = true;
            }
        }
    }
    return named;
}

void ir_print_own(struct text *out, const struct ir_module *m)
{
    static const char runtime_type[] = "type anti.rt.";
    static const char shape_type[] = "anti.rt.Shape";
    struct text all = {0};
    struct text check = {0};
    const char *line;
    uint32_t g = 0;

    ir_print(&all, m);
    line = text_cstr(&all);
    while (*line != '\0') {
        const char *end = strchr(line, '\n');
        size_t length = end == NULL ? strlen(line) : (size_t)(end - line) + 1;
        const char *shape = strstr(line, shape_type);
        bool skip = strncmp(line, runtime_type, sizeof runtime_type - 1) ==
                        0 ||
                    (shape != NULL && shape < line + length);

        /* ir_print writes the globals in their order, one line each. */
        if (strncmp(line, "global ", 7) == 0 && g < m->global_count) {
            text_free(&check);
            text_append(&check, "global ");
            ir_name_append(&check, m->globals[g]->module, m->globals[g]->name);
            text_append(&check, " ");
            if (strncmp(line, text_cstr(&check), check.length) == 0) {
                skip = skip || is_check_text(m, g);
                g++;
            }
        }
        if (!skip) {
            text_append_bytes(out, line, length);
        }
        line += length;
    }
    text_free(&check);
    text_free(&all);
}
