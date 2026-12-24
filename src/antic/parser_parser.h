#ifndef ANTIC_PARSER_PARSER_H
#define ANTIC_PARSER_PARSER_H

/* The state of the parser and the functions its files share. parser.c
   holds the helpers every file uses and parser_parse, which reads a
   module and the lines that stand at module level. parser_type.c reads
   types, parser_expr.c expressions and parser_stmt.c statements and
   blocks. parser_clause.c reads the clause `allow`. parser_decl.c reads
   the parts of a declaration: its signature, its type parameters and
   the members of a body. parser_item.c reads the items and the fields
   of a body. A function the files share takes the prefix `parser_`, and
   one used in a single file stays `static`. */

#include <stdbool.h>
#include <stddef.h>

#include "arena.h"
#include "ast.h"
#include "attributes.h"
#include "diagnostic.h"
#include "lexer.h"
#include "parser.h"

/* DESIGN: recursive descent, one function per grammar rule, with
   precedence climbing for the binary operators. After an error the parser
   is in panic mode and reports nothing more. It skips to the start of a
   statement or an item, and past the closing brace of a body of a class,
   a struct, a union or an enum that failed, so one mistake
   produces one message, by T101 and T295 of docs/audit/tests-findings.md. */

struct parser {
    const char *source;
    const struct token *tokens;     /* without doc comments */
    const struct token *all;        /* with doc comments */
    size_t *origin;                 /* index in all of each token */
    size_t pos;
    size_t last;                    /* index of the TOKEN_EOF of tokens */
    struct arena *arena;
    struct diagnostics *diags;
    bool panic;
    bool ok;
    bool no_struct_literal;         /* inside a condition */
    int depth;                      /* levels entered by parser_descend */
    int reach;                      /* deepest level of the chain's tree */
    struct list *clauses;           /* every `allow` */
    bool in_tests;                  /* the `tests` block is being read */
    /* DESIGN: `>>` closes two lists of type arguments. The inner list
       takes the first `>` and sets half, and the outer list takes the
       second and moves past the token. angles counts the lists open. */
    bool half;
    int angles;
    const struct list *imports;     /* the imports read so far */
};

/* A growable array of fixed-size elements, copied into the memory pool
   when the list is complete. */
struct list {
    void *data;
    size_t count;
    size_t capacity;
    size_t size;
};

/* DESIGN: a chain that the parser builds in a loop, `a + b + c`,
   `a.b.c`, `f()()` or `x as T as U`, nests its tree one level per link
   with no call of parser_descend, and the walks over the tree recurse along it.
   The reach is the deepest level the tree built since the chain began
   stands at. Each link lifts it one level above everything in the chain,
   and a reach past PARSE_DEPTH_MAX is refused as parser_descend refuses a
   depth. So the tree, and not only the parser's own recursion, stays
   within the limit. */
struct chain {
    int saved;                      /* the reach around the chain */
};

/* parser.c */

void parser_list_push(struct list *l, const void *element);
void *parser_list_finish(struct parser *p, struct list *l, size_t *count);
const struct token *parser_peek(const struct parser *p);
const struct token *parser_peek_at(const struct parser *p, size_t ahead);
bool parser_check(const struct parser *p, enum token_kind kind);
const struct token *parser_next(struct parser *p);
bool parser_accept(struct parser *p, enum token_kind kind);
struct pos parser_pos_of(const struct token *t);
void parser_error_here(struct parser *p, const char *format, ...)
    ATTRIBUTE_PRINTF(2, 3);
bool parser_descend(struct parser *p);
void parser_ascend(struct parser *p);
void parser_chain_begin(struct parser *p, struct chain *c);
bool parser_chain_link(struct parser *p);
void parser_chain_end(struct parser *p, const struct chain *c);
bool parser_expect(struct parser *p, enum token_kind kind);
bool parser_expect_name(struct parser *p, struct name *name);
/* The name of a declaration, which is no type name, by L-12. */
bool parser_expect_declared(struct parser *p, struct name *name);
/* Whether the token at hand is a type name and so names no declaration,
   which is reported there. */
bool parser_refuse_type_name(struct parser *p);
/* The type name that begins ahead tokens on, with the number of its
   tokens in *count, or TYPE_NAME_NONE. A type name stands alone, behind
   the name of `anti.lang` or `anti.c`, or in the list of a direct import
   of `anti.c`. */
enum type_name parser_type_name_at(const struct parser *p, size_t ahead,
                                   size_t *count);
bool parser_expect_function_name(struct parser *p, struct name *name);
void *parser_node(struct parser *p, size_t size);
size_t parser_keep_tokens(const struct token *all, size_t count,
                          struct token *kept, size_t *origin);
struct doc_text parser_doc_before(struct parser *p, enum token_kind kind);
void parser_sync_statement(struct parser *p, size_t from);
/* Pass the rest of a declaration refused in its header. */
void parser_skip_declaration(struct parser *p);
bool parser_is_word(const struct parser *p, const struct token *t,
                    const char *word);
/* Whether the token at places on is the word `worker` before `fn`, which
   it is there alone, by `L-11` of docs/v2-spec.md. */
bool parser_is_worker_fn(const struct parser *p, size_t at);

/* parser_type.c */

size_t parser_generic_end(const struct parser *p, size_t ahead);
bool parser_close_angle(struct parser *p);
struct type_expr **parser_type_args(struct parser *p, size_t *count);
struct type_expr *parser_type(struct parser *p);

/* parser_expr.c */

struct expr *parser_new_expr(struct parser *p, enum expr_kind kind,
                             const struct token *at);
int parser_precedence(enum token_kind kind);
struct expr *parser_expression(struct parser *p);
struct expr *parser_condition(struct parser *p);

/* parser_stmt.c */

struct block *parser_block(struct parser *p);
/* `catch e { }`, `catch { }` or `catch fatal` into out.
   The next token is the `catch`. */
bool parser_read_handler(struct parser *p, struct handler *out);

/* parser_clause.c */

bool parser_clause_ahead(const struct parser *p, size_t ahead);
const struct token *parser_closing_paren(const struct parser *p, size_t ahead);
bool parser_statement_clause(const struct parser *p);
bool parser_read_clause(struct parser *p);
void parser_close_clauses(struct parser *p, size_t mark, struct pos from);
bool parser_header_clauses(struct parser *p);

/* parser_decl.c */

bool parser_is_keep(const struct parser *p, size_t at);
void parser_param_marks(struct parser *p, bool *keep);
/* Refuse `keep` before a type of the list of a function type, by M-15 of
   docs/v2-spec.md. The word is read, and the type parses on. */
void parser_refuse_type_keep(struct parser *p);
bool parser_result_type(struct parser *p, struct item *it);
/* The parameters of the function it, into its params, has_self, keep_self
   and variadic. False after an error. */
bool parser_params(struct parser *p, struct item *it, bool allow_variadic,
                   bool allow_self);
void parser_may_fail_after(struct parser *p, struct item *it);
bool parser_never_result(const struct parser *p);
/* Refuse a word whose form v2 drops, written where the form stood. */
bool parser_refuse_word(struct parser *p);
/* Refuse `own` before a name, in a place that is no field of a class, by
   M-8 of docs/v2-spec.md. The word is read, and what follows parses on.
   `own` before `=`, `:` or `)` is a name. */
bool parser_refuse_own(struct parser *p);
/* Refuse an item whose form v2 drops, and pass the rest of it. */
bool parser_refuse_declaration(struct parser *p);
bool parser_starts_member(const struct parser *p);
bool parser_type_params(struct parser *p, struct item *it, bool refused);
bool parser_inherits_in_body(struct parser *p, const struct item *it);
bool parser_starts_type(const struct parser *p);
void parser_refuse_type(struct parser *p, const struct item *body);
/* One function or constant of a body. */
struct item *parser_member(struct parser *p, const struct item *owner);
bool parser_members_of(struct parser *p, struct item *it);
/* The functions of the interface it up to its `}`, into it->members.
   Returns false after an error. */
bool parser_interface_functions(struct parser *p, struct item *it);
bool parser_struct_field_only(struct parser *p, const struct item *it);
bool parser_struct_members(struct parser *p, struct item *it);
bool parser_no_field_clause(struct parser *p);

/* parser_item.c */

struct item *parser_item(struct parser *p);

#endif
