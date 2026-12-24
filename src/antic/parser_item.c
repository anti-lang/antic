/* The items of a module: a class with its body and every other item,
   each with the clauses of its header. */

#include <stdlib.h>
#include <string.h>

#include "parser_parser.h"

/* The index of the `}` that closes the brace before the next token, or
   the index of the end of the source. */
static size_t closing_brace(const struct parser *p)
{
    size_t i;
    size_t depth = 1;

    for (i = p->pos; i < p->last; i++) {
        if (p->tokens[i].kind == TOKEN_LBRACE) {
            depth++;
        } else if (p->tokens[i].kind == TOKEN_RBRACE) {
            depth--;
            if (depth == 0) {
                return i;
            }
        }
    }
    return p->last;
}

/* DESIGN: a body of a struct, a union or an enum that fails to
   parse is left past its closing brace at close, so the rest of it never
   reads as items of the module, as a class body is. One mistake in a body
   gives one message, by T295 of docs/audit/tests-findings.md. A body that
   the end of the source cuts has no closing brace and is left at the end
   of the source, as class_item leaves a cut class body. It then gives one
   message too, by item 4 of "Answers of 2026-11-19" in docs/decisions.md
   and T352. */
static void leave_body(struct parser *p, size_t close)
{
    if (close >= p->last) {
        p->pos = p->last;
    } else if (close > p->pos) {
        p->pos = close + 1;
    }
}

/* `align(N)` after the name of a struct or a union, when it stands
   there. Returns false after an error. */
static bool align_clause(struct parser *p, struct item *it)
{
    if (!parser_is_word(p, parser_peek(p), "align")) {
        return true;
    }
    parser_next(p);
    return parser_expect(p, TOKEN_LPAREN) &&
           (it->align = parser_expression(p)) != NULL &&
           parser_expect(p, TOKEN_RPAREN);
}

/* A class and an enum take no `align(N)`, by `T-8` of docs/v2-spec.md.
   Returns false after refusing one. */
static bool no_align_clause(struct parser *p)
{
    if (parser_is_word(p, parser_peek(p), "align")) {
        parser_error_here(p, "`align(N)` stands on a `struct` or a `union`");
        return false;
    }
    return true;
}

/* `implements Drawable, geo.Area<int>` in the header of a class or a
   struct, when it stands there. Returns false after an error. */
static bool implements_clause(struct parser *p, struct item *it)
{
    struct list list = {NULL, 0, 0, sizeof(struct type_expr *)};

    if (!parser_accept(p, TOKEN_IMPLEMENTS)) {
        return true;
    }
    do {
        struct type_expr *t;
        if (!parser_check(p, TOKEN_IDENT)) {
            parser_error_here(p, "expected the name of an interface");
            free(list.data);
            return false;
        }
        t = parser_type(p);
        if (t == NULL) {
            free(list.data);
            return false;
        }
        parser_list_push(&list, &t);
    } while (parser_accept(p, TOKEN_COMMA));
    it->implements = parser_list_finish(p, &list, &it->implement_count);
    return true;
}

/* `interface Drawable { fn draw(self); }`. */
static struct item *interface_item(struct parser *p, struct item *it)
{
    size_t close;

    parser_next(p);
    it->kind = ITEM_INTERFACE;
    if (!parser_expect_name(p, &it->name) ||
        !parser_type_params(p, it, false) || !parser_header_clauses(p) ||
        !parser_expect(p, TOKEN_LBRACE)) {
        return NULL;
    }
    close = closing_brace(p);
    if (!parser_interface_functions(p, it) ||
        !parser_expect(p, TOKEN_RBRACE)) {
        leave_body(p, close);
        return NULL;
    }
    return it;
}

/* The marks before the name of a field of a class: its level and the
   contextual words of its kind. */
static void field_marks(struct parser *p, struct param *field)
{
    if (parser_accept(p, TOKEN_PUB)) {
        field->vis = VIS_PUB;
        /* `pub protected w: int` gets the message of the word, as
           `protected w: int` does, and the field parses on. */
        parser_refuse_word(p);
    }
    /* `own` is a contextual word before a field name, so a field may
       still carry that name. */
    if (parser_is_word(p, parser_peek(p), "own") &&
        parser_peek_at(p, 1)->kind == TOKEN_IDENT) {
        parser_next(p);
        field->owned = true;
    }
}

/* The name, the type and the width of a field of a struct, a union or a
   class. Returns false after an error. */
static bool field_declaration(struct parser *p, struct param *field)
{
    /* The marks of a class took its `own`, so a word left here stands in a
       struct or a union, which own nothing by M-8 of docs/v2-spec.md. */
    parser_refuse_own(p);
    return parser_expect_declared(p, &field->name) &&
           parser_expect(p, TOKEN_COLON) &&
           (field->type = parser_type(p)) != NULL &&
           parser_no_field_clause(p) &&
           (!parser_accept(p, TOKEN_COLON) ||
            (field->bits = parser_expression(p)) != NULL);
}

/* The lines of a class body and its `}`: the fields, the functions and
   the constants. Returns false after an error. */
static bool class_body(struct parser *p, struct item *it, struct list *fields,
                       struct list *members)
{
    /* DESIGN: the lines of a class body stand in any order by grammar, by
       "Class declaration" in docs/anti-object-model.md: a field ends with
       `,`, a constant with `;` and a function with its block. The convention
       puts the fields first. T069 of docs/audit/tests-findings.md: a field
       after a member was read as a member. A field without its `,` ends a run
       of fields, and a member or the end of the body follows it. */
    while (!parser_check(p, TOKEN_RBRACE) && !parser_check(p, TOKEN_EOF)) {
        struct param field;
        if (parser_starts_type(p)) {
            parser_refuse_type(p, it);
            continue;
        }
        if (parser_refuse_word(p)) {
            continue;
        }
        if (parser_starts_member(p)) {
            struct item *m = parser_member(p, it);
            if (m == NULL) {
                return false;
            }
            parser_list_push(members, &m);
            continue;
        }
        memset(&field, 0, sizeof field);
        field.doc = parser_doc_before(p, TOKEN_DOC);
        field.pos = parser_pos_of(parser_peek(p));
        if (parser_check(p, TOKEN_INHERITS)) {
            parser_inherits_in_body(p, it);
            continue;
        }
        field_marks(p, &field);
        field.name_pos = parser_pos_of(parser_peek(p));
        if (!field_declaration(p, &field)) {
            return false;
        }
        if (field.bits != NULL) {
            diagnostics_add(p->diags, field.bits->pos.line,
                            field.bits->pos.column,
                            "a bitfield stands in a `struct` or a `union`");
            p->ok = false;
        }
        if ((parser_accept(p, TOKEN_ASSIGN) &&
             (field.value = parser_expression(p)) == NULL) ||
            !parser_no_field_clause(p)) {
            return false;
        }
        parser_list_push(fields, &field);
        if (!parser_accept(p, TOKEN_COMMA) && !parser_check(p, TOKEN_RBRACE) &&
            !parser_starts_member(p)) {
            return parser_expect(p, TOKEN_COMMA);
        }
    }
    return parser_expect(p, TOKEN_RBRACE);
}

/* `class Circle inherits Shape implements Drawable, Named { ... }`.
   DESIGN: the base is no member. It sits at offset 0, has no name of its
   own, is reached as `self.super`, and a class has at most one, so the
   header names it. The header names the interfaces as well, since they
   have no place in the layout, by `C-14` of docs/v2-spec.md. By
   convention the fields open the body, then the constants and the
   functions, and class_body takes them in any order. */
static struct item *class_item(struct parser *p, struct item *it)
{
    struct list fields = {NULL, 0, 0, sizeof(struct param)};
    struct list members = {NULL, 0, 0, sizeof(struct item *)};
    size_t close;
    bool ok;

    parser_next(p);
    it->kind = ITEM_CLASS;
    if (!parser_expect_declared(p, &it->name) ||
        !parser_type_params(p, it, false)) {
        return NULL;
    }
    if (!no_align_clause(p)) {
        return NULL;
    }
    /* The base is one name, qualified by its module or not, and no field
       of its own. The checker builds the `super` field from it. */
    if (parser_check(p, TOKEN_INHERITS)) {
        it->base_pos = parser_pos_of(parser_peek(p));
        parser_next(p);
        if (!parser_expect_name(p, &it->base_name) ||
            (parser_accept(p, TOKEN_DOT) &&
             (it->base_module = it->base_name,
              !parser_expect_name(p, &it->base_name)))) {
            return NULL;
        }
        if (parser_check(p, TOKEN_LT) &&
            (it->base_args =
                 parser_type_args(p, &it->base_arg_count)) == NULL) {
            return NULL;
        }
        if (parser_check(p, TOKEN_COMMA) || parser_check(p, TOKEN_INHERITS)) {
            parser_error_here(p, "a class has one base");
            return NULL;
        }
    }
    if (!implements_clause(p, it) || !parser_header_clauses(p) ||
        !parser_expect(p, TOKEN_LBRACE)) {
        return NULL;
    }
    close = closing_brace(p);
    ok = class_body(p, it, &fields, &members);
    it->params = parser_list_finish(p, &fields, &it->param_count);
    it->members = parser_list_finish(p, &members, &it->member_count);
    /* DESIGN: a class body that fails to parse is left at its closing
       brace, so the rest of it never reads as items of the module. One
       mistake in a body gives one message, by T101 of
       docs/audit/tests-findings.md. A body that the end of the source
       cuts is left at the end, which closing_brace gives for it, and
       never past it, by T297. */
    if (!ok) {
        if (close > p->pos) {
            p->pos = close < p->last ? close + 1 : p->last;
        }
        return NULL;
    }
    return it;
}

/* `struct Point { x: f32 = 0.0, y: f32 }` and `union`, with their fields.
   DESIGN: a struct is exactly the bytes C declares. A field takes a
   constant default, and the functions and the constants of the body
   follow the fields, by `T-6` and `T-7` of docs/v2-spec.md. None of them
   changes the layout. A union literal names one field, so a field of a
   union takes no default. */
static struct item *struct_item(struct parser *p, struct item *it)
{
    struct list fields = {NULL, 0, 0, sizeof(struct param)};
    size_t close;

    it->kind =
        parser_next(p)->kind == TOKEN_UNION ? ITEM_UNION : ITEM_STRUCT;
    if (!parser_expect_declared(p, &it->name) ||
        (it->kind == ITEM_STRUCT && !parser_type_params(p, it, false))) {
        return NULL;
    }
    /* A union reads the bytes of one field through another, which a
       type parameter leaves open, so it takes none, by R060. */
    if (it->kind == ITEM_UNION && parser_check(p, TOKEN_LT)) {
        parser_error_here(p, "a union takes no type parameters");
        return NULL;
    }
    if (!align_clause(p, it)) {
        return NULL;
    }
    /* C reads the bytes of a union, and a table for each interface tells
       nothing about which field it holds, so `C-14` of docs/v2-spec.md
       names a class and a struct alone. */
    if (it->kind == ITEM_UNION && parser_check(p, TOKEN_IMPLEMENTS)) {
        parser_error_here(p, "a union implements no interface");
        return NULL;
    }
    if (!implements_clause(p, it)) {
        return NULL;
    }
    if (!parser_header_clauses(p) || !parser_expect(p, TOKEN_LBRACE)) {
        return NULL;
    }
    close = closing_brace(p);
    do {
        struct param field;
        memset(&field, 0, sizeof field);
        field.doc = parser_doc_before(p, TOKEN_DOC);
        field.pos = parser_pos_of(parser_peek(p));
        if (fields.count > 0 && it->kind == ITEM_STRUCT &&
            parser_starts_member(p)) {
            break;
        }
        if (!parser_struct_field_only(p, it)) {
            free(fields.data);
            leave_body(p, close);
            return NULL;
        }
        field.name_pos = parser_pos_of(parser_peek(p));
        if (!field_declaration(p, &field)) {
            free(fields.data);
            leave_body(p, close);
            return NULL;
        }
        if (parser_check(p, TOKEN_ASSIGN) && it->kind == ITEM_UNION) {
            parser_error_here(p, "a field of a union has no default, since "
                                 "its literal names one field");
            free(fields.data);
            leave_body(p, close);
            return NULL;
        }
        if (parser_accept(p, TOKEN_ASSIGN) &&
            (field.value = parser_expression(p)) == NULL) {
            free(fields.data);
            leave_body(p, close);
            return NULL;
        }
        parser_list_push(&fields, &field);
    } while ((parser_accept(p, TOKEN_COMMA) ||
              (it->kind == ITEM_STRUCT && parser_starts_member(p))) &&
             !parser_check(p, TOKEN_RBRACE));
    it->params = parser_list_finish(p, &fields, &it->param_count);
    if (it->kind == ITEM_STRUCT && !parser_struct_members(p, it)) {
        leave_body(p, close);
        return NULL;
    }
    if (!parser_expect(p, TOKEN_RBRACE)) {
        leave_body(p, close);
        return NULL;
    }
    return it;
}

/* `enum Mode: u8 { Read, Write = 2 }`, its values and then its
   members. */
static struct item *enum_item(struct parser *p, struct item *it)
{
    struct list values = {NULL, 0, 0, sizeof(struct param)};
    size_t close;

    parser_next(p);
    it->kind = ITEM_ENUM;
    if (!parser_expect_declared(p, &it->name) || !no_align_clause(p)) {
        return NULL;
    }
    /* `enum Mode: u8` names the underlying type. Without one the type
       is c.int, which the checker fills in. */
    if (parser_accept(p, TOKEN_COLON) &&
        (it->base = parser_type(p)) == NULL) {
        return NULL;
    }
    if (!parser_header_clauses(p) || !parser_expect(p, TOKEN_LBRACE)) {
        return NULL;
    }
    close = closing_brace(p);
    while (!parser_check(p, TOKEN_RBRACE) && !parser_check(p, TOKEN_EOF) &&
           !parser_starts_member(p) && !parser_starts_type(p)) {
        struct param value;
        size_t at;
        memset(&value, 0, sizeof value);
        value.doc = parser_doc_before(p, TOKEN_DOC);
        value.pos = parser_pos_of(parser_peek(p));
        at = parser_check(p, TOKEN_PUB) ? 1 : 0;
        /* A name and a colon declare a field, which an enum holds none of,
           by `T-10` of docs/v2-spec.md. */
        if (parser_peek_at(p, at)->kind == TOKEN_IDENT &&
            parser_peek_at(p, at + 1)->kind == TOKEN_COLON) {
            parser_error_here(p, "an enum holds values, functions and "
                                 "constants, and a field is none of them");
            free(values.data);
            leave_body(p, close);
            return NULL;
        }
        if (!parser_expect_declared(p, &value.name) ||
            (parser_accept(p, TOKEN_ASSIGN) &&
             (value.value = parser_expression(p)) == NULL)) {
            free(values.data);
            leave_body(p, close);
            return NULL;
        }
        parser_list_push(&values, &value);
        if (!parser_accept(p, TOKEN_COMMA)) {
            break;
        }
    }
    it->params = parser_list_finish(p, &values, &it->param_count);
    if (!parser_members_of(p, it) || !parser_expect(p, TOKEN_RBRACE)) {
        leave_body(p, close);
        return NULL;
    }
    return it;
}

static struct item *item_level(struct parser *p)
{
    const struct token *start = parser_peek(p);
    struct item *it = parser_node(p, sizeof *it);

    it->pos = parser_pos_of(start);
    it->doc = parser_doc_before(p, TOKEN_DOC);
    it->exported = parser_accept(p, TOKEN_EXPORT);
    it->pub = it->exported || parser_accept(p, TOKEN_PUB);
    it->vis = it->pub ? VIS_PUB : VIS_PRIVATE;
    parser_refuse_word(p);
    /* DESIGN: export marks items that Anti defines for C. An extern fn is
       defined in C already, so exporting one would define it twice. */
    if (it->exported && parser_peek(p)->kind == TOKEN_EXTERN) {
        parser_error_here(p, "an `extern fn` cannot be exported");
        return NULL;
    }
    /* DESIGN: `abstract` marks a class with an open function. It stands
       before `class`, after `pub`, so the header of a class says all it is
       before its name, as `pub` does for its reach. */
    if (parser_peek(p)->kind == TOKEN_ABSTRACT &&
        parser_peek_at(p, 1)->kind == TOKEN_CLASS) {
        parser_next(p);
        it->is_abstract = true;
    }
    /* DESIGN: an `operator fn` stands in the body of the type it belongs
       to, by `C-20` of docs/v2-spec.md. The item after the refused word is
       read as a plain function, so its own mistakes are reported too. */
    if (parser_is_word(p, parser_peek(p), "operator") &&
        parser_peek_at(p, 1)->kind == TOKEN_FN) {
        parser_error_here(p, "an `operator fn` stands in the body of a "
                             "struct or a class");
        p->panic = false;
        parser_next(p);
    }
    /* DESIGN: worker marks a function that may run on another thread. It
       stands before fn, after pub, and no other item takes it, since the
       checker holds a worker to rules of its own that only a function can
       meet. */
    if (parser_is_word(p, parser_peek(p), "worker")) {
        parser_next(p);
        if (parser_peek(p)->kind != TOKEN_FN) {
            parser_error_here(p, "`worker` stands before `fn`");
            return NULL;
        }
        it->worker = true;
    }
    /* DESIGN: packed and align are contextual words. packed is one only
       directly before struct or union, and align only between the name of
       one of them and its opening brace. Neither stands on another type,
       by `T-8` of docs/v2-spec.md. */
    if (parser_is_word(p, parser_peek(p), "packed") &&
        (parser_peek_at(p, 1)->kind == TOKEN_STRUCT ||
         parser_peek_at(p, 1)->kind == TOKEN_UNION)) {
        parser_next(p);
        it->packed = true;
    } else if (parser_is_word(p, parser_peek(p), "packed")) {
        /* No item starts with a name, so the word is meant as the
           modifier. */
        parser_error_here(p, "`packed` stands on a `struct` or a `union`");
        return NULL;
    }
    it->name_pos = parser_pos_of(parser_peek_at(p, 1));
    if (parser_peek(p)->kind == TOKEN_EXTERN) {
        it->name_pos = parser_pos_of(parser_peek_at(p, 2));
    }
    switch (parser_peek(p)->kind) {
    case TOKEN_FN:
        parser_next(p);
        it->kind = ITEM_FN;
        if (!parser_expect_declared(p, &it->name)) {
            return NULL;
        }
        /* DESIGN: another thread runs a worker by its one address, so a
           `worker fn` declares no type parameters, by G-11 and K-2. The
           list gets one message, and the rest of the function parses. */
        if (it->worker && parser_check(p, TOKEN_LT)) {
            const struct token *open = parser_peek(p);
            diagnostics_add(p->diags, open->line, open->column,
                            "a `worker fn` takes no type parameters");
            p->ok = false;
        }
        if (!parser_type_params(p, it, it->worker)) {
            return NULL;
        }
        if (!parser_params(p, it, false, false) ||
            !parser_result_type(p, it)) {
            return NULL;
        }
        parser_may_fail_after(p, it);
        if (p->panic || !parser_header_clauses(p) ||
            (it->body = parser_block(p)) == NULL) {
            return NULL;
        }
        return it;
    case TOKEN_EXTERN:
        parser_next(p);
        it->kind = ITEM_EXTERN_FN;
        /* Another word after `extern` declares a thing of C that Anti has
           no form for, and the rest of the declaration goes with the
           message. */
        if (!parser_expect(p, TOKEN_FN)) {
            parser_skip_declaration(p);
            return NULL;
        }
        if (!parser_expect_declared(p, &it->name)) {
            return NULL;
        }
        if (!parser_params(p, it, true, false) ||
            !parser_result_type(p, it)) {
            return NULL;
        }
        /* A binding declares what C declares, and C has no error
           channel. A C function that reports one returns `?*Error` by
           hand. */
        if (parser_is_word(p, parser_peek(p), "may") &&
            parser_peek_at(p, 1)->kind == TOKEN_FAIL) {
            parser_error_here(p, "`may fail` belongs to an Anti function, "
                                 "and an `extern fn` writes `-> ?*Error` by "
                                 "hand");
            return NULL;
        }
        if (!parser_expect(p, TOKEN_SEMICOLON)) {
            return NULL;
        }
        return it;
    case TOKEN_STRUCT:
    case TOKEN_UNION:
        return struct_item(p, it);
    case TOKEN_CLASS:
        /* DESIGN: no class crosses to C, by `P-10` of docs/v2-spec.md. The
           class gets one message at its name and parses as a `pub` one. */
        if (it->exported && parser_peek_at(p, 1)->kind == TOKEN_IDENT) {
            const struct token *name = parser_peek_at(p, 1);
            diagnostics_add(p->diags, name->line, name->column,
                            "`export` takes a function, a struct, a union, "
                            "an enum or a constant, and `%.*s` is a class",
                            (int)name->length, p->source + name->offset);
            p->ok = false;
            it->exported = false;
        }
        return class_item(p, it);
    case TOKEN_ENUM:
        return enum_item(p, it);
    case TOKEN_INTERFACE:
        if (it->exported) {
            parser_error_here(p, "`export` takes a function, a struct, a "
                                 "union, an enum or a constant");
            return NULL;
        }
        return interface_item(p, it);
    case TOKEN_LET:
        /* DESIGN: a module variable, by `P-5` of docs/v2-spec.md. C reads
           no variable of a module, so the header declares none, by the
           row "Module variables" of the definition of done. */
        if (it->exported) {
            parser_error_here(p, "`export` takes no module variable");
            return NULL;
        }
        parser_next(p);
        it->kind = ITEM_VAR;
        if (!parser_expect_declared(p, &it->name) ||
            !parser_expect(p, TOKEN_COLON) ||
            (it->type = parser_type(p)) == NULL ||
            !parser_expect(p, TOKEN_ASSIGN) ||
            (it->value = parser_expression(p)) == NULL ||
            !parser_expect(p, TOKEN_SEMICOLON)) {
            return NULL;
        }
        return it;
    case TOKEN_CONST:
        parser_next(p);
        it->kind = ITEM_CONST;
        if (!parser_expect_declared(p, &it->name) ||
            !parser_expect(p, TOKEN_COLON) ||
            (it->type = parser_type(p)) == NULL ||
            !parser_expect(p, TOKEN_ASSIGN) ||
            (it->value = parser_expression(p)) == NULL ||
            !parser_expect(p, TOKEN_SEMICOLON)) {
            return NULL;
        }
        return it;
    default:
        parser_error_here(p, "expected an item");
        return NULL;
    }
}

/* An item with the clauses of its header closed over it. */
struct item *parser_item(struct parser *p)
{
    size_t mark = p->clauses->count;
    struct pos from = parser_pos_of(parser_peek(p));
    struct item *it = item_level(p);

    parser_close_clauses(p, mark, from);
    return it;
}
