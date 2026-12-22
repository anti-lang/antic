/* The parts of a declaration: the marks, the parameters and the result
   of a signature, `may fail` and `-> never`, the type parameters with
   their constraints, `inherits` in a body, the members of a body and
   the refusal of a type in one, and the refused clause and the
   struct-only refusal of a field. parser_item.c reads the fields. */

#include <stdlib.h>
#include <string.h>

#include "parser_parser.h"
#include "types.h"

/* DESIGN: `keep` is a contextual word before a parameter of function
   type, in a parameter list and in the list of a function type. The mark
   stands before a name followed by a colon, or before `fn` or `?fn`, so a
   parameter or a type may still carry the name. */
bool parser_is_fn_mark(const struct parser *p, size_t at)
{
    const struct token *t = parser_peek_at(p, at);
    const struct token *after = parser_peek_at(p, at + 1);

    if (!parser_is_word(p, t, "keep")) {
        return false;
    }
    return after->kind == TOKEN_FN ||
           (after->kind == TOKEN_QUESTION &&
            parser_peek_at(p, at + 2)->kind == TOKEN_FN) ||
           (after->kind == TOKEN_IDENT &&
            parser_peek_at(p, at + 2)->kind == TOKEN_COLON);
}

/* `keep own name:` reads as the two marks, so the checker gives its one
   refusal of `own` on a parameter of function type. */
void parser_keep_own_marks(struct parser *p, bool *keep, bool *owned)
{
    if (parser_is_word(p, parser_peek(p), "keep") &&
        parser_is_word(p, parser_peek_at(p, 1), "own") &&
        parser_peek_at(p, 2)->kind == TOKEN_IDENT &&
        parser_peek_at(p, 3)->kind == TOKEN_COLON) {
        parser_next(p);
        parser_next(p);
        *keep = true;
        *owned = true;
    }
}

/* Read `keep` before a parameter. */
void parser_fn_param_marks(struct parser *p, bool *keep)
{
    if (parser_is_fn_mark(p, 0)) {
        *keep = true;
        parser_next(p);
    }
}

/* `-> R` after the parameters of the function it, where R may be written
   `lent *T` or `lent ?*T`, or `-> never`. It reports false after an
   error. `lent` is a contextual word, and no type name is followed by `*`
   or `?`. */
/* DESIGN: `lent` is a contextual word, so a type may carry the name. After
   `->` it is the mark where a type follows it, and the checker then says
   what the mark belongs to, by R063 of "Rules of 2026-10-13": `-> lent int`
   gets the message of `-> lent ?int`. A name follows the mark as a type
   unless it starts what follows a result, `may fail` or a clause, which
   leaves `lent` as the type. */
static bool lent_marks_result(struct parser *p)
{
    const struct token *next = parser_peek_at(p, 1);

    switch (next->kind) {
    case TOKEN_STAR:
    case TOKEN_QUESTION:
    case TOKEN_QUESTION_STAR:
    case TOKEN_LBRACKET:
    case TOKEN_LPAREN:
    case TOKEN_FN:
        return true;
    case TOKEN_IDENT:
        return parser_peek_at(p, 2)->kind != TOKEN_LPAREN &&
               !(parser_is_word(p, next, "may") &&
                 parser_peek_at(p, 2)->kind == TOKEN_FAIL);
    default:
        return false;
    }
}

bool parser_result_type(struct parser *p, struct item *it)
{
    if (!parser_accept(p, TOKEN_ARROW)) {
        return true;
    }
    if (parser_never_result(p)) {
        it->never = true;
        parser_next(p);
        return true;
    }
    if (parser_is_word(p, parser_peek(p), "lent") && lent_marks_result(p)) {
        it->result_lent = true;
        it->result_lent_pos = parser_pos_of(parser_peek(p));
        parser_next(p);
    }
    return (it->result = parser_type(p)) != NULL;
}

/* A parenthesised list of name: type pairs, each with an optional
   `= value`, into *out and *count. When allow_variadic is set, an
   ellipsis token may end the list. Returns false on a syntax error, so an
   empty list, whose *out is NULL, is no failure. */
/* DESIGN: `self` is written as the first parameter and carries no type,
   because its type is always a pointer to the struct that declares the
   function. It reaches the parameter list as has_self, not as a param. */
bool parser_params(struct parser *p, bool allow_variadic, bool *variadic,
                   bool *has_self, struct param **out, size_t *count)
{
    struct list list = {NULL, 0, 0, sizeof(struct param)};

    *out = NULL;
    *count = 0;
    if (!parser_expect(p, TOKEN_LPAREN)) {
        return false;
    }
    if (has_self != NULL && parser_check(p, TOKEN_SELF)) {
        parser_next(p);
        *has_self = true;
        if (!parser_accept(p, TOKEN_COMMA)) {
            return parser_expect(p, TOKEN_RPAREN);
        }
    }
    while (!parser_check(p, TOKEN_RPAREN)) {
        struct param param;
        memset(&param, 0, sizeof param);
        if (allow_variadic && list.count > 0 &&
            parser_accept(p, TOKEN_ELLIPSIS)) {
            *variadic = true;
            parser_accept(p, TOKEN_COMMA);
            break;
        }
        /* `own name: T`: the function takes over the object. `own` is a
           contextual word, so a parameter may still carry that name. */
        if (parser_is_word(p, parser_peek(p), "own") &&
            parser_peek_at(p, 1)->kind == TOKEN_IDENT) {
            parser_next(p);
            param.owned = true;
        }
        parser_keep_own_marks(p, &param.keep, &param.owned);
        parser_fn_param_marks(p, &param.keep);
        param.pos = parser_pos_of(parser_peek(p));
        if (!parser_expect_declared(p, &param.name) ||
            !parser_expect(p, TOKEN_COLON) ||
            (param.type = parser_type(p)) == NULL) {
            free(list.data);
            return false;
        }
        /* `name: T = value`: the default that a call which leaves the
           parameter out passes. */
        if (parser_accept(p, TOKEN_ASSIGN) &&
            (param.value = parser_expression(p)) == NULL) {
            free(list.data);
            return false;
        }
        parser_list_push(&list, &param);
        if (!parser_accept(p, TOKEN_COMMA)) {
            break;
        }
    }
    if (!parser_expect(p, TOKEN_RPAREN)) {
        free(list.data);
        return false;
    }
    *out = parser_list_finish(p, &list, count);
    return true;
}

/* DESIGN: `never` after `->` is a contextual word, so it stays a name
   everywhere else. A type named `never` is still written after the arrow
   with its module, `m.never`, or with its type arguments. Whether the
   next token is that word. */
bool parser_never_result(const struct parser *p)
{
    enum token_kind after = parser_peek_at(p, 1)->kind;

    return parser_is_word(p, parser_peek(p), "never") && after != TOKEN_DOT &&
           after != TOKEN_LT;
}

/* DESIGN: `may fail` is two contextual words after a signature, not a
   keyword pair, so `may` stays an identifier everywhere else. The
   function then returns `?*Error` and writes its result through an out
   pointer, which is the convention a program used to write by hand. */
void parser_may_fail_after(struct parser *p, struct item *it)
{
    if (!parser_is_word(p, parser_peek(p), "may") ||
        parser_peek_at(p, 1)->kind != TOKEN_FAIL) {
        return;
    }
    it->may_fail_pos = parser_pos_of(parser_peek(p));
    parser_next(p);
    parser_next(p);
    it->may_fail = true;
}

/* DESIGN: words of v1 whose forms v2 drops, each a name in v2. Written
   where its form stood, before a word or a name that starts the rest of a
   declaration, each gets one message of its own. The word is dropped
   after it, so the declaration parses on and gives no second message.
   `protected` and `internal` are levels that C-4 of docs/v2-spec.md leaves
   out. `final` and `use` are forms that rows "final" and "`use`
   composition" of docs/v2-feature-ledger.md drop. */
static const char *const removed_words[] = {"protected", "internal",
                                            "final", "use"};

/* The removed word that the token at ahead writes where its form stood,
   or NULL. */
static const char *removed_word_at(const struct parser *p, size_t ahead)
{
    const struct token *word = parser_peek_at(p, ahead);
    const struct token *next = parser_peek_at(p, ahead + 1);
    size_t i;

    if (next->kind != TOKEN_IDENT &&
        strcmp(lexer_token_category(next->kind), "keyword") != 0) {
        return NULL;
    }
    for (i = 0; i < sizeof removed_words / sizeof removed_words[0]; i++) {
        if (parser_is_word(p, word, removed_words[i])) {
            return removed_words[i];
        }
    }
    return NULL;
}

bool parser_refuse_word(struct parser *p)
{
    const struct token *word = parser_peek(p);
    const char *found = removed_word_at(p, 0);

    if (found == NULL) {
        return false;
    }
    if (strcmp(found, "final") == 0) {
        diagnostics_add(p->diags, word->line, word->column,
                        "`final` is no mark, a class may be inherited and a "
                        "`pub` function replaced");
    } else if (strcmp(found, "use") == 0) {
        diagnostics_add(p->diags, word->line, word->column,
                        "`use` is no form of a field, name the field and "
                        "reach its members through it");
    } else {
        diagnostics_add(p->diags, word->line, word->column,
                        "`%.*s` is no level, an item or a member is `pub` or "
                        "private to its module",
                        (int)word->length, p->source + word->offset);
    }
    p->ok = false;
    parser_next(p);
    return true;
}

/* DESIGN: an item of v1 whose form v2 drops, whose word is a name in v2.
   Before a name, at the start of an item, the word gets one message of
   its own, and the rest of the declaration goes with it, up to its `;`,
   so the items after it parse with no second message. `constraint`
   and `type` are the named set and the alias that row "Named
   `constraint` sets, `Number`, `type` aliases" of
   docs/v2-feature-ledger.md drops. `+` joins the constraints where a
   parameter needs them, and a type is written where it stands. */
bool parser_refuse_declaration(struct parser *p)
{
    size_t at = parser_check(p, TOKEN_PUB) || parser_check(p, TOKEN_EXPORT)
                    ? 1
                    : 0;
    const struct token *word = parser_peek_at(p, at);

    if (parser_peek_at(p, at + 1)->kind != TOKEN_IDENT) {
        return false;
    }
    if (parser_is_word(p, word, "constraint")) {
        diagnostics_add(p->diags, word->line, word->column,
                        "`constraint` names no set, write the constraints "
                        "joined by `+`");
    } else if (parser_is_word(p, word, "type")) {
        diagnostics_add(p->diags, word->line, word->column,
                        "`type` declares no alias, write the type itself");
    } else {
        return false;
    }
    p->ok = false;
    parser_skip_declaration(p);
    return true;
}

/* Whether the next token opens a function or a constant of a body.
   DESIGN: `pub` stands before a field as well as before a function, so
   the test looks past the marker, and past a word that
   parser_refuse_word refuses. A field is a name and a colon, and
   everything else at that point opens a member. */
bool parser_starts_member(const struct parser *p)
{
    size_t i = 0;

    switch (parser_peek(p)->kind) {
    case TOKEN_PUB:
    case TOKEN_EXPORT:
        i = 1;
        break;
    default:
        break;
    }
    if (removed_word_at(p, i) != NULL) {
        i++;
    }
    switch (parser_peek_at(p, i)->kind) {
    case TOKEN_FN:
    case TOKEN_EXPORT:
    case TOKEN_PUB:
    case TOKEN_ABSTRACT:
    case TOKEN_CONCRETE:
    case TOKEN_CONST:
        return true;
    default:
        return parser_is_word(p, parser_peek_at(p, i), "operator") &&
               parser_peek_at(p, i + 1)->kind == TOKEN_FN;
    }
}

/* The constraints after the `:` of the type parameter tp, joined by `+`.
   Each is a name, qualified by a module or not. A built-in type among
   them gets one message, unless refused says that the whole list has one,
   and names no constraint. */
static bool constraint_list(struct parser *p, struct type_param *tp,
                            bool refused)
{
    struct list refs = {NULL, 0, 0, sizeof(struct constraint_ref)};

    do {
        const struct token *word = parser_peek(p);
        struct constraint_ref r;
        size_t count;
        memset(&r, 0, sizeof r);
        r.pos = parser_pos_of(word);
        if (parser_type_name_at(p, 0, &count) != TYPE_NAME_NONE) {
            const struct token *last = parser_peek_at(p, count - 1);
            if (!refused) {
                diagnostics_add(p->diags, word->line, word->column,
                                "`%.*s` is no constraint, and a generic "
                                "takes types alone",
                                (int)(last->offset + last->length -
                                      word->offset),
                                p->source + word->offset);
            }
            refused = true;
            p->ok = false;
            for (; count > 0; count--) {
                parser_next(p);
            }
            continue;
        }
        if (!parser_expect_name(p, &r.name) ||
            (parser_accept(p, TOKEN_DOT) &&
             (r.module = r.name, !parser_expect_name(p, &r.name)))) {
            free(refs.data);
            return false;
        }
        /* A generic interface takes its type arguments, as a type does. */
        if (parser_check(p, TOKEN_LT)) {
            r.type_args_pos = parser_pos_of(parser_peek(p));
            r.type_args = parser_type_args(p, &r.type_arg_count);
            if (r.type_args == NULL) {
                free(refs.data);
                return false;
            }
        }
        parser_list_push(&refs, &r);
    } while (parser_accept(p, TOKEN_PLUS));
    tp->constraints = parser_list_finish(p, &refs, &tp->constraint_count);
    return true;
}

/* `<T: lt + eq, U>` after the name of a generic. A parameter without `:`
   is unconstrained.
   DESIGN: a generic takes types alone, by row "`N: int`, R11" of
   docs/v2-feature-ledger.md, and a capacity is a value at run time. A
   built-in type after `:`, the value parameter `N: int` of v1, gets one
   message, and the list parses on after it. refused says that the caller
   refused the whole list, which then gets no second message for it. */
bool parser_type_params(struct parser *p, struct item *it, bool refused)
{
    struct list list = {NULL, 0, 0, sizeof(struct type_param)};

    bool ok;

    if (!parser_check(p, TOKEN_LT)) {
        return true;
    }
    parser_next(p);
    /* The list counts as open, so that `>>` after the arguments of a
       constraint closes both. */
    p->angles++;
    do {
        struct type_param tp;
        memset(&tp, 0, sizeof tp);
        tp.pos = parser_pos_of(parser_peek(p));
        if (!parser_expect_declared(p, &tp.name)) {
            free(list.data);
            p->angles--;
            return false;
        }
        if (parser_accept(p, TOKEN_COLON) &&
            !constraint_list(p, &tp, refused)) {
            free(list.data);
            p->angles--;
            return false;
        }
        parser_list_push(&list, &tp);
    } while (!p->half && parser_accept(p, TOKEN_COMMA));
    it->type_params = parser_list_finish(p, &list, &it->type_param_count);
    ok = parser_close_angle(p);
    p->angles--;
    return ok;
}

/* One function or constant declared between the braces of a class or an
   enum. An abstract function has no body and ends with `;`. */
static struct item *member_level(struct parser *p, const struct item *owner)
{
    struct item *m = parser_node(p, sizeof *m);

    m->pos = parser_pos_of(parser_peek(p));
    m->doc = parser_doc_before(p, TOKEN_DOC);
    m->owner = owner;
    /* DESIGN: no class crosses to C, so nothing of its body does. The
       body of a struct and of an enum refuse the word in
       refuse_class_word. */
    if (parser_check(p, TOKEN_EXPORT)) {
        parser_error_here(p, "the body of a class takes no `export`, since "
                             "no class is exported");
        return NULL;
    }
    m->pub = parser_accept(p, TOKEN_PUB);
    m->vis = m->pub ? VIS_PUB : VIS_PRIVATE;
    parser_refuse_word(p);
    /* `operator` before `fn` marks a function an operator calls. It is a
       contextual word and implies `pub`. */
    if (parser_is_word(p, parser_peek(p), "operator") &&
        parser_peek_at(p, 1)->kind == TOKEN_FN) {
        parser_next(p);
        m->is_operator = true;
    }
    /* DESIGN: a function of an interface is public and has no body, by
       `C-13` of docs/v2-spec.md, so it reads as a `pub abstract fn` that
       writes neither word. */
    if (owner->kind == ITEM_INTERFACE) {
        m->contract = FN_ABSTRACT;
        m->vis = VIS_PUB;
    } else if (parser_accept(p, TOKEN_ABSTRACT)) {
        m->contract = FN_ABSTRACT;
    } else if (parser_accept(p, TOKEN_CONCRETE)) {
        m->contract = FN_CONCRETE;
    }
    /* DESIGN: `pub` of a member is its entry in the table, and `vis` is
       the level a name of it is checked against. A function of a
       contract stands in the table whatever its level, by C-4: an
       abstract function keeps the level it is written with, and a
       `concrete fn` takes that of the function it replaces, by C-7,
       which the checker writes. One an operator calls is public. */
    m->pub = types_in_table(m);
    if (m->is_operator) {
        m->pub = true;
        m->vis = VIS_PUB;
    }
    if (m->contract == FN_PLAIN && parser_accept(p, TOKEN_CONST)) {
        m->kind = ITEM_CONST;
        m->name_pos = parser_pos_of(parser_peek(p));
        if (!parser_expect_declared(p, &m->name) ||
            !parser_expect(p, TOKEN_COLON) ||
            (m->type = parser_type(p)) == NULL ||
            !parser_expect(p, TOKEN_ASSIGN) ||
            (m->value = parser_expression(p)) == NULL ||
            !parser_expect(p, TOKEN_SEMICOLON)) {
            return NULL;
        }
        return m;
    }
    if (!parser_expect(p, TOKEN_FN)) {
        return NULL;
    }
    m->kind = ITEM_FN;
    m->name_pos = parser_pos_of(parser_peek(p));
    /* The name of a base before `::` is no declaration. */
    if (parser_peek_at(p, 1)->kind != TOKEN_COLON_COLON &&
        parser_refuse_type_name(p)) {
        return NULL;
    }
    if (!parser_expect_function_name(p, &m->name)) {
        return NULL;
    }
    /* DESIGN: `concrete fn Serializable::f` fills the table of that base
       or interface alone. The qualifier is read as a name and a `::`, so
       the function name that follows it takes the place of the first. */
    if (parser_check(p, TOKEN_COLON_COLON)) {
        if (m->contract != FN_CONCRETE) {
            parser_error_here(p, "a `::` qualifier belongs to a `concrete fn`");
            return NULL;
        }
        parser_next(p);
        m->qualifier = m->name;
        m->qualifier_pos = m->name_pos;
        m->name_pos = parser_pos_of(parser_peek(p));
        if (parser_refuse_type_name(p) ||
            !parser_expect_function_name(p, &m->name)) {
            return NULL;
        }
    }
    /* DESIGN: a function in the body of a type uses the type parameters
       of that type and declares none, by G-11. The list gets one message
       and is read and dropped, so the rest of the function parses. */
    if (parser_check(p, TOKEN_LT)) {
        const struct token *open = parser_peek(p);
        diagnostics_add(p->diags, open->line, open->column,
                        "a function of %s takes no type parameters of its own",
                        owner->kind == ITEM_ENUM     ? "an enum"
                        : owner->kind == ITEM_STRUCT ? "a struct"
                                                     : "a class");
        p->ok = false;
        if (!parser_type_params(p, m, true)) {
            return NULL;
        }
    }
    if (!parser_params(p, false, &m->variadic, &m->has_self, &m->params,
                       &m->param_count) ||
        !parser_result_type(p, m)) {
        return NULL;
    }
    parser_may_fail_after(p, m);
    if (!parser_header_clauses(p)) {
        return NULL;
    }
    if (owner->kind == ITEM_INTERFACE && parser_check(p, TOKEN_LBRACE)) {
        parser_error_here(p, "a function of an interface has no body");
        return NULL;
    }
    if (m->contract == FN_ABSTRACT) {
        return parser_expect(p, TOKEN_SEMICOLON) ? m : NULL;
    }
    return (m->body = parser_block(p)) == NULL ? NULL : m;
}

/* One function of the interface it, `fn draw(self);`, or NULL after an
   error. */
static struct item *interface_function(struct parser *p,
                                       const struct item *it)
{
    if (parser_check(p, TOKEN_PUB) || parser_check(p, TOKEN_ABSTRACT)) {
        parser_error_here(p, "a function of an interface is public and has "
                             "no body, so it is written `fn` alone");
        return NULL;
    }
    if (!parser_check(p, TOKEN_FN)) {
        parser_error_here(p, "an interface holds functions alone");
        return NULL;
    }
    if (parser_peek_at(p, 2)->kind == TOKEN_LT) {
        parser_error_here(p, "a function of an interface takes no type "
                             "parameters, since one table entry holds it");
        return NULL;
    }
    if (parser_peek_at(p, 2)->kind == TOKEN_LPAREN &&
        parser_peek_at(p, 3)->kind != TOKEN_SELF) {
        parser_error_here(p, "a function of an interface takes `self`");
        return NULL;
    }
    return member_level(p, it);
}

/* The functions of the interface it, up to its `}`. */
bool parser_interface_functions(struct parser *p, struct item *it)
{
    struct list list = {NULL, 0, 0, sizeof(struct item *)};

    while (!parser_check(p, TOKEN_RBRACE) && !parser_check(p, TOKEN_EOF)) {
        struct item *m = interface_function(p, it);
        if (m == NULL) {
            free(list.data);
            return false;
        }
        parser_list_push(&list, &m);
    }
    it->members = parser_list_finish(p, &list, &it->member_count);
    return true;
}

/* A member with the clauses of its header closed over it. */
struct item *parser_member(struct parser *p, const struct item *owner)
{
    size_t mark = p->clauses->count;
    struct pos from = parser_pos_of(parser_peek(p));
    struct item *m = member_level(p, owner);

    parser_close_clauses(p, mark, from);
    return m;
}

/* `inherits` in a class body, where the base stood before it moved to
   the header. The message writes the header the programmer means, with
   the base as the body named it. The base and a comma after it are read
   and dropped, so the rest of the body parses and reports its own
   errors. A `;` after it is read as a comma is, since a member ends with
   one. Returns whether either followed. */
bool parser_inherits_in_body(struct parser *p, const struct item *it)
{
    const struct token *base = parser_peek_at(p, 1);
    const struct token *dot = parser_peek_at(p, 2);
    const struct token *name = parser_peek_at(p, 3);
    size_t length = 0;

    if (base->kind == TOKEN_IDENT) {
        length = base->length;
        if (dot->kind == TOKEN_DOT && name->kind == TOKEN_IDENT) {
            length = name->offset + name->length - base->offset;
        }
    }
    parser_error_here(p, "inherits belongs in the class header: class %.*s "
                         "inherits %.*s",
                      (int)it->name.length, it->name.text, (int)length,
                      p->source + base->offset);
    parser_next(p);
    if (parser_accept(p, TOKEN_IDENT) && parser_accept(p, TOKEN_DOT)) {
        parser_accept(p, TOKEN_IDENT);
    }
    p->panic = false;
    return parser_accept(p, TOKEN_COMMA) || parser_accept(p, TOKEN_SEMICOLON);
}

/* Whether the next tokens declare a type in a body: the words that may
   stand before a type, then the word of its kind. */
bool parser_starts_type(const struct parser *p)
{
    size_t i;

    /* Every word before the kind is read, however many stand there, so
       a refused `pub` before four more words is still a type, by T102
       of docs/audit/tests-findings.md. The end of the source is no word
       and ends the walk. */
    for (i = 0;; i++) {
        const struct token *t = parser_peek_at(p, i);
        switch (t->kind) {
        case TOKEN_STRUCT:
        case TOKEN_UNION:
        case TOKEN_ENUM:
        case TOKEN_CLASS:
        case TOKEN_INTERFACE:
            return true;
        case TOKEN_PUB:
        case TOKEN_EXPORT:
        case TOKEN_ABSTRACT:
            continue;
        default:
            if (!parser_is_word(p, t, "packed") &&
                removed_word_at(p, i) == NULL) {
                return false;
            }
        }
    }
}

/* DESIGN: a type is declared at module level alone. v2 drops the types
   that v1 nested in a class body, by R9 of docs/v2-feature-ledger.md, and
   a private type at module level takes their place. A type in the body
   of a class, a struct or an enum gets one message at its name. The
   parser then skips it to its closing brace, or past a `;` that ends it,
   so nothing inside it gives a second message. A class body and an enum
   body parse on after it. A struct or union body ends there, since
   struct_item leaves the body at the first member it refuses. */
void parser_refuse_type(struct parser *p, const struct item *body)
{
    const struct token *at;
    size_t depth = 0;

    while (parser_check(p, TOKEN_PUB) || parser_check(p, TOKEN_EXPORT) ||
           removed_word_at(p, 0) != NULL ||
           parser_check(p, TOKEN_ABSTRACT) ||
           parser_is_word(p, parser_peek(p), "packed")) {
        parser_next(p);
    }
    at = parser_peek_at(p, 1)->kind == TOKEN_IDENT ? parser_peek_at(p, 1)
                                                   : parser_peek(p);
    if (at->kind == TOKEN_IDENT) {
        diagnostics_add(p->diags, at->line, at->column,
                        "`%.*s` stands in the body of `%.*s`, and a type "
                        "is declared at module level",
                        (int)at->length, p->source + at->offset,
                        (int)body->name.length, body->name.text);
    } else {
        diagnostics_add(p->diags, at->line, at->column,
                        "a type stands in the body of `%.*s`, and a type "
                        "is declared at module level",
                        (int)body->name.length, body->name.text);
    }
    p->ok = false;
    parser_next(p);
    while (!parser_check(p, TOKEN_EOF)) {
        if (parser_check(p, TOKEN_LBRACE)) {
            depth++;
        } else if (parser_check(p, TOKEN_RBRACE)) {
            if (depth == 0) {
                return;
            }
            depth--;
            if (depth == 0) {
                parser_next(p);
                return;
            }
        } else if (depth == 0 && parser_check(p, TOKEN_SEMICOLON)) {
            parser_next(p);
            return;
        }
        parser_next(p);
    }
}

static bool class_word(const struct parser *p, const struct item *it);
static void skip_pub_of_class_word(struct parser *p);
static void refuse_class_word(struct parser *p, const struct item *it);

/* Read the functions and constants of an enum body into it->members. */
bool parser_members_of(struct parser *p, struct item *it)
{
    struct list list = {NULL, 0, 0, sizeof(struct item *)};

    while (!parser_check(p, TOKEN_RBRACE) && !parser_check(p, TOKEN_EOF)) {
        struct item *m;
        if (it->kind == ITEM_CLASS && parser_check(p, TOKEN_INHERITS)) {
            parser_inherits_in_body(p, it);
            continue;
        }
        if (parser_starts_type(p)) {
            parser_refuse_type(p, it);
            continue;
        }
        if (parser_refuse_word(p)) {
            continue;
        }
        /* DESIGN: an enum body declares plain functions and constants
           after its values, by `T-10` of docs/v2-spec.md, so a word of a
           class body has the one message a struct body gives it, and the
           parser leaves the body there. */
        skip_pub_of_class_word(p);
        if (class_word(p, it) && !parser_check(p, TOKEN_PUB)) {
            refuse_class_word(p, it);
            free(list.data);
            return false;
        }
        m = parser_member(p, it);
        if (m == NULL) {
            free(list.data);
            return false;
        }
        parser_list_push(&list, &m);
    }
    it->members = parser_list_finish(p, &list, &it->member_count);
    return true;
}

/* Whether the next token starts a word of a class body that the body of
   the struct, the union or the enum it refuses.

   DESIGN: `operator fn` stands in the body of a struct and of a class, by
   `C-20` of docs/v2-spec.md, so it is a word of a class for an enum and a
   union alone. */
static bool class_word(const struct parser *p, const struct item *it)
{
    const struct token *t = parser_peek(p);
    const struct token *after = parser_peek_at(p, 1);

    switch (t->kind) {
    case TOKEN_ABSTRACT:
    case TOKEN_CONCRETE:
    case TOKEN_INHERITS:
    case TOKEN_IMPLEMENTS:
    case TOKEN_EXPORT:
        return true;
    case TOKEN_PUB:
        return after->kind == TOKEN_IDENT &&
               parser_peek_at(p, 2)->kind == TOKEN_COLON;
    default:
        return it->kind != ITEM_STRUCT && parser_is_word(p, t, "operator") &&
               after->kind == TOKEN_FN;
    }
}

/* Step over a `pub` before a word of a class body, so `pub operator fn`
   and `pub abstract fn` get the message of their word. */
static void skip_pub_of_class_word(struct parser *p)
{
    const struct token *after = parser_peek_at(p, 1);

    if (!parser_check(p, TOKEN_PUB)) {
        return;
    }
    switch (after->kind) {
    case TOKEN_ABSTRACT:
    case TOKEN_CONCRETE:
    case TOKEN_EXPORT:
        parser_next(p);
        return;
    default:
        break;
    }
    if (parser_is_word(p, after, "operator") &&
        parser_peek_at(p, 2)->kind == TOKEN_FN) {
        parser_next(p);
    }
}

/* Refuse the word of a class body that class_word finds in the body of
   the struct or the enum it, with the kind of body that takes it. */
static void refuse_class_word(struct parser *p, const struct item *it)
{
    const struct token *t = parser_peek(p);
    bool is_enum = it->kind == ITEM_ENUM;

    switch (t->kind) {
    case TOKEN_ABSTRACT:
        parser_error_here(p, "an abstract function belongs to a class");
        return;
    case TOKEN_CONCRETE:
        parser_error_here(p, "a `concrete fn` belongs to a class");
        return;
    case TOKEN_INHERITS:
        parser_error_here(p, "a base belongs to a class");
        return;
    case TOKEN_IMPLEMENTS:
        parser_error_here(p, "an interface field belongs to a class");
        return;
    /* DESIGN: an exported struct writes its public functions into the C
       header with it, so a function of the body takes no `export` of its
       own. */
    case TOKEN_EXPORT:
        if (is_enum) {
            parser_error_here(p, "a function of an enum takes no `export`, "
                                 "since an exported enum exports its public "
                                 "functions");
            return;
        }
        parser_error_here(p, "a function of a struct takes no `export`, "
                             "since an exported struct exports its public "
                             "functions");
        return;
    /* DESIGN: a struct is the bytes C declares, so every field of it is
       visible wherever the struct is, and `pub` marks a function or a
       constant of the body alone. */
    case TOKEN_PUB:
        parser_error_here(p, "every field of a struct is visible, so a field "
                             "takes no `pub`");
        return;
    default:
        break;
    }
    /* An `operator fn`, which class_word finds in an enum alone here,
       since a union body has the one message of its fields. */
    parser_error_here(p, "an enum takes no `operator fn`");
}

/* DESIGN: a struct body declares its fields, then its functions and its
   constants, by `T-7` of docs/v2-spec.md. A union body holds fields alone,
   since `T-7` gives a body of functions to a struct. A word of a class
   body has one message here, and the parser then leaves the body. Whether
   the next token at the place of a field of it starts no field: a word of
   a class, a member before every field, or a member of a union. */
bool parser_struct_field_only(struct parser *p, const struct item *it)
{
    if (parser_starts_type(p)) {
        parser_refuse_type(p, it);
        return false;
    }
    parser_refuse_word(p);
    skip_pub_of_class_word(p);
    if (it->kind == ITEM_UNION &&
        (class_word(p, it) || parser_starts_member(p))) {
        parser_error_here(p, "a union holds fields alone");
        return false;
    }
    if (class_word(p, it)) {
        refuse_class_word(p, it);
        return false;
    }
    /* A struct has at least one field, and the fields open its body. */
    if (parser_starts_member(p)) {
        parser_error_here(p, "a struct body opens with at least one field, "
                             "before its functions and constants");
        return false;
    }
    return true;
}

/* The functions and the constants of a struct body, after its fields,
   into it->members. A field after them, a type and a word of a class
   body are refused. */
bool parser_struct_members(struct parser *p, struct item *it)
{
    struct list list = {NULL, 0, 0, sizeof(struct item *)};

    while (!parser_check(p, TOKEN_RBRACE) && !parser_check(p, TOKEN_EOF)) {
        struct item *m;
        if (parser_starts_type(p)) {
            parser_refuse_type(p, it);
            free(list.data);
            return false;
        }
        if (parser_refuse_word(p)) {
            continue;
        }
        skip_pub_of_class_word(p);
        if (class_word(p, it)) {
            refuse_class_word(p, it);
            free(list.data);
            return false;
        }
        /* A field without its comma before another field ends the
           fields, and the `}` the parser then expects names the place. */
        if (!parser_starts_member(p) && list.count == 0) {
            break;
        }
        if (!parser_starts_member(p)) {
            parser_error_here(p, "the fields of a struct stand before its "
                                 "functions and constants");
            free(list.data);
            return false;
        }
        m = parser_member(p, it);
        if (m == NULL) {
            free(list.data);
            return false;
        }
        parser_list_push(&list, &m);
    }
    it->members = parser_list_finish(p, &list, &it->member_count);
    return true;
}

/* Refuse a clause after the type of a field. A warning of a field is one
   of its class, so `allow` stands in the class header. */
bool parser_no_field_clause(struct parser *p)
{
    if (parser_clause_ahead(p, 0)) {
        parser_error_here(p, "`allow` stands before a statement, last in a "
                             "declaration's header or at the top of the file");
        return false;
    }
    return true;
}
