/* The checks of expressions: places, literals, the unary operators, the
   conversions a value makes where it stands, to a base, an interface or
   a type with `none`, the forms of a function value, iteration, casts,
   interpolation and the dispatch over the kinds of an expression. */

#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "arith.h"
#include "sema_checker.h"

/* Places and literals */

/* An expression that denotes a location in memory: a local or a
   parameter, a dereference, an element and a field, as the cases below
   list them. */
bool sema_is_place(const struct expr *e)
{
    const struct type *base;

    switch (e->kind) {
    case EXPR_NAME:
        return e->symbol != NULL && (e->symbol->kind == SYMBOL_LOCAL ||
                                     e->symbol->kind == SYMBOL_PARAM ||
                                     sema_is_module_variable(e->symbol));
    case EXPR_UNARY:
        return e->as.unary.op == TOKEN_STAR;
    case EXPR_INDEX:
        base = e->as.index.base->type;
        return base->kind == TYPE_POINTER || base->kind == TYPE_SLICE ||
               (base->kind == TYPE_ARRAY && sema_is_place(e->as.index.base));
    case EXPR_FIELD:
        /* A field that names a function, a static or a constant, of a
           value or of a type, is no field of its base (S12 of the
           audit). */
        if (e->symbol != NULL) {
            return false;
        }
        base = e->as.field.base->type;
        return base->kind == TYPE_POINTER ||
               (types_has_fields(base) && sema_is_place(e->as.field.base));
    default:
        return false;
    }
}

/* The bitfield that e reads, or NULL. A bitfield has no address. */
const struct struct_field *sema_bitfield_of(const struct expr *e)
{
    const struct type *s;
    const struct struct_field *f;

    if (e->kind != EXPR_FIELD || e->as.field.base->type == NULL) {
        return NULL;
    }
    s = sema_struct_of(e->as.field.base->type);
    f = s != NULL ? types_find_field(s, &e->as.field.name) : NULL;
    return f != NULL && f->bits != 0 ? f : NULL;
}

void sema_mark_address_taken(struct expr *e)
{
    while (e->kind == EXPR_INDEX || e->kind == EXPR_FIELD) {
        struct expr *base = e->kind == EXPR_INDEX ? e->as.index.base
                                                  : e->as.field.base;
        if (base->type->kind == TYPE_POINTER ||
            base->type->kind == TYPE_SLICE) {
            return;
        }
        e = base;
    }
    if (e->kind == EXPR_NAME && e->symbol != NULL) {
        e->symbol->address_taken = true;
    }
}

/* A literal whose type comes from its context: an integer or float
   literal, one of those after unary '-', or `none`. */
bool sema_is_untyped(const struct expr *e)
{
    if (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_MINUS) {
        e = e->as.unary.operand;
        return e->kind == EXPR_INT || e->kind == EXPR_FLOAT;
    }
    return e->kind == EXPR_INT || e->kind == EXPR_FLOAT || e->kind == EXPR_NONE;
}

static uint64_t max_of(const struct type *t)
{
    int bits = types_bits(t);
    uint64_t all = bits == 64 ? UINT64_MAX : (((uint64_t)1 << bits) - 1);
    return types_is_signed(t) ? all >> 1 : all;
}

static void set_type(struct expr *e, struct type *t)
{
    e->type = t;
}

/* An integer literal, with negative set for '-' in front of it. */
static struct type *integer_literal(struct checker *c, struct expr *e,
                                    struct expr *literal, bool negative,
                                    struct type *expected)
{
    struct type *t = sema_builtin(c, TYPE_I64);
    uint64_t magnitude = literal->as.integer;
    const char *sign = negative ? "-" : "";

    if (expected != NULL && !sema_is_error(expected) &&
        expected->kind != TYPE_VOID) {
        if (types_is_integer(expected)) {
            t = expected;
        } else {
            sema_error_at(c, e->pos, "expected `%s`, found an integer literal",
                          sema_tn(expected));
            set_type(literal, sema_builtin(c, TYPE_ERROR));
            return literal->type;
        }
    }
    if (negative ? (!types_is_signed(t) ? magnitude != 0
                                       : magnitude > max_of(t) + 1)
                 : magnitude > max_of(t)) {
        sema_error_at(c, e->pos, "`%s%.*s` does not fit `%s`%s", sign,
                      (int)literal->spelling.length, literal->spelling.bytes,
                      sema_tn(t),
                      types_is_target_sized(t) ? " on every target" : "");
        t = sema_builtin(c, TYPE_ERROR);
    }
    set_type(literal, t);
    return t;
}

/* The type of the float literal, negated or not in e. A float has its
   sign apart from its magnitude, so the sign never decides whether the
   literal fits. */
static struct type *float_literal(struct checker *c, struct expr *e,
                                  struct expr *literal,
                                  struct type *expected)
{
    struct type *t = sema_builtin(c, TYPE_F64);

    if (expected != NULL && !sema_is_error(expected) &&
        expected->kind != TYPE_VOID) {
        if (types_is_float(expected)) {
            t = expected;
        } else {
            sema_error_at(c, e->pos, "expected `%s`, found a float literal",
                          sema_tn(expected));
            set_type(literal, sema_builtin(c, TYPE_ERROR));
            return literal->type;
        }
    }
    if (isinf(arith_float_literal(literal->as.text.bytes,
                                  literal->as.text.length,
                                  t->kind == TYPE_F32))) {
        sema_error_at(c, e->pos, "`%.*s` does not fit `%s`",
                      (int)literal->spelling.length, literal->spelling.bytes,
                      sema_tn(t));
        t = sema_builtin(c, TYPE_ERROR);
    }
    set_type(literal, t);
    return t;
}

/* DESIGN: a pointer to a struct converts to a pointer to any type of its
   `inherits` chain. It is the one implicit conversion of one pointer to
   another of a different class. sema_require holds the others a value
   makes where it stands: to an interface, a T to a `?T` and the forms of
   a function type. The base lies at offset 0, so the address is the
   same. */
static bool converts_to_base(const struct type *got,
                             const struct type *expected)
{
    const struct type *t;

    if (got->kind != TYPE_POINTER || expected->kind != TYPE_POINTER) {
        return false;
    }
    for (t = sema_inherited(got->element); t != NULL; t = sema_inherited(t)) {
        if (t == expected->element) {
            return true;
        }
    }
    return false;
}

/* The spelling of e for a message: a name, or a path of field names on
   one. Anything else has no short spelling and the caller says "the
   value" instead. */
bool sema_spell(struct text *out, const struct expr *e)
{
    if (e->kind == EXPR_NAME) {
        text_appendf(out, "%.*s", (int)e->as.name.length, e->as.name.text);
        return true;
    }
    /* A field the checker wrote to reach a base or a promoted name is
       no part of what the program wrote, so the path skips it, T400 of
       docs/audit/tests-findings.md. */
    if (e->kind == EXPR_FIELD && e->as.field.promoted) {
        return sema_spell(out, e->as.field.base);
    }
    if (e->kind == EXPR_FIELD && sema_spell(out, e->as.field.base)) {
        text_appendf(out, ".%.*s", (int)e->as.field.name.length,
                     e->as.field.name.text);
        return true;
    }
    return false;
}

void sema_error_may_be_none(struct checker *c, const struct expr *e,
                            const struct type *t)
{
    struct text spelling = {0};
    const char *form = t != NULL && t->kind == TYPE_FN ? "?fn(...)" : "?*T";

    /* The program checks the name, so "check it" would send the reader back
       to what is there. */
    if (e->kind == EXPR_NAME && e->symbol != NULL && e->symbol->check_lost) {
        sema_error_at(c, e->pos, "`%.*s` may be `none`, since a closure or a "
                      "pointer may change it after the check. `if let` "
                      "reads it", (int)e->as.name.length, e->as.name.text);
        return;
    }
    /* A `?T` of a value, a match among them, is tested before it is
       read. */
    if (t != NULL && t->kind == TYPE_OPTIONAL) {
        if (sema_spell(&spelling, e)) {
            sema_error_at(c, e->pos, "`%s` may be `none`, test it before "
                          "reading it", text_cstr(&spelling));
        } else {
            sema_error_at(c, e->pos, "the %s may be `none`, test it before "
                          "reading it",
                          types_is_maybe_match(t) ? "match" : "value");
        }
        text_free(&spelling);
        return;
    }
    if (sema_spell(&spelling, e)) {
        sema_error_at(c, e->pos, "`%s` may be `none`, check it or use `%s`",
                      text_cstr(&spelling), form);
    } else {
        sema_error_at(c, e->pos,
                      "the value may be `none`, check it or use `%s`",
                      form);
    }
    text_free(&spelling);
}

/* DESIGN: a `?*T` reaching a place that dereferences it is the error the
   nullable rule exists for. Checking continues with the `*T` of the same
   element, so one unchecked pointer reports once and the rest of the
   expression is still checked. */
struct type *sema_usable_pointer(struct checker *c, const struct expr *e,
                                 struct type *t)
{
    if (!types_is_nullable(t)) {
        return t;
    }
    sema_error_may_be_none(c, e, t);
    return types_without_none(c->types, t);
}

/* DESIGN: a name narrowed from a `?T` reads the value it holds. A
   comparison with `none` and a test read the whole variable again, its
   flag included, so the name takes the declared type there. */
struct type *sema_whole_optional(struct type *t, struct expr *e)
{
    if (e->kind == EXPR_NAME && e->symbol != NULL && e->symbol->type != NULL &&
        e->symbol->type->kind == TYPE_OPTIONAL && !sema_is_error(t)) {
        e->type = e->symbol->type;
        return e->type;
    }
    return t;
}

/* `*T` passes where `?*T` is expected, because a pointer that never
   holds `none` is one of the values a `?*T` holds. The reverse needs a
   check the program wrote. */
static bool widens_to_nullable(const struct type *got,
                               const struct type *expected)
{
    return (got->kind == TYPE_POINTER || got->kind == TYPE_FN) &&
           !got->nullable && types_is_nullable(expected) &&
           got->kind == expected->kind;
}

/* Refuse a function that is not kept where one is kept: a field, a
   global, a result, a `keep` parameter or a parameter of an `extern fn`. */
static void refuse_kept(struct checker *c, const struct expr *e)
{
    const struct symbol *sym = e->kind == EXPR_NAME ? e->symbol : NULL;

    if (e->kind == EXPR_FN && e->as.fn->capture_count > 0) {
        const struct symbol *first = e->as.fn->captures[0];
        sema_error_at(c, e->pos, "a closure is never kept, and this one "
                      "captures `%.*s`", (int)first->name.length,
                      first->name.text);
    } else if (sym != NULL && sym->kind == SYMBOL_PARAM) {
        sema_error_at(c, e->pos, "`%.*s` is not marked `keep` and cannot be "
                      "stored", (int)sym->name.length, sym->name.text);
    } else if (sym != NULL) {
        sema_error_at(c, e->pos, "`%.*s` holds a function that is not kept "
                      "and cannot be stored", (int)sym->name.length,
                      sym->name.text);
    } else {
        sema_error_at(c, e->pos,
                      "a function that is not kept cannot be stored");
    }
}


/* Refuse the value e of a tuple or an array whose parts hold a function
   of the form of two words where its context keeps the plain form, a
   type argument among them. A literal names its first such element, by
   T369 of docs/audit/tests-findings.md. */
static void refuse_unkept_parts(struct checker *c, const struct expr *e)
{
    size_t count = e->kind == EXPR_TUPLE       ? e->as.tuple.count
                   : e->kind == EXPR_ARRAY_LIT ? e->as.array_lit.count
                                               : 0;
    size_t i;

    for (i = 0; i < count; i++) {
        const struct expr *part = e->kind == EXPR_TUPLE
                                      ? e->as.tuple.elements[i]
                                      : e->as.array_lit.elements[i];
        if (part->type != NULL &&
            types_plain_parts(c->types, part->type) != part->type) {
            refuse_unkept_parts(c, part);
            return;
        }
    }
    refuse_kept(c, e);
}

/* DESIGN: the forms of one function type convert in one direction. A
   plain function takes the form of two words with the context `none`.
   Nothing converts to the plain form, so a function that is not kept
   never reaches a place that keeps it. Returns -1 when got and expected
   are not forms of one type, and else whether the conversion holds. */
static int require_fn_form(struct checker *c, struct expr *e,
                           struct type *got, struct type *expected)
{
    /* A worker is an ordinary function to a caller on its own thread, so
       its value takes the type without the mark. */
    if (got->kind == TYPE_FN && expected->kind == TYPE_FN && got->worker &&
        !expected->worker) {
        got = types_fn_worker(c->types, got, false);
        if (got == expected ||
            got == types_without_none(c->types, expected)) {
            return 1;
        }
    }
    if (got->kind != TYPE_FN || expected->kind != TYPE_FN ||
        (!got->context && !expected->context) ||
        types_fn_form(c->types, types_without_none(c->types, got), false) !=
            types_fn_form(c->types, types_without_none(c->types, expected),
                          false)) {
        return -1;
    }
    if (got->nullable && !expected->nullable) {
        sema_error_may_be_none(c, e, got);
        return 0;
    }
    if (!expected->context) {
        refuse_kept(c, e);
        return 0;
    }
    e->to_context = !got->context;
    return 1;
}

/* The pattern literal whose match t is, a `?Match` or a pointer to one
   of them, or NULL for a type of no literal. */
static const struct expr *literal_of(const struct type *t)
{
    if (t->kind == TYPE_POINTER) {
        t = t->element;
    }
    if (types_is_maybe_match(t)) {
        t = t->element;
    }
    return types_is_match(t) ? t->pattern : NULL;
}

/* DESIGN: the match of one pattern literal and that of another, or of a
   compiled pattern, have one name, so a refusal between two such types
   names the literal of each by its text, by item 1 of "Answers of
   2026-11-29". A side of no literal keeps its plain name. Reports the
   refusal and gives true when expected names a literal and the two
   names are alike. */
static bool refuse_other_literal(struct checker *c, const struct expr *e,
                                 const struct type *got,
                                 const struct type *expected)
{
    const struct expr *want = literal_of(expected);
    const struct expr *found = literal_of(got);
    const char *name = sema_tn(expected);

    if (want == NULL || strcmp(name, sema_tn(got)) != 0) {
        return false;
    }
    if (found != NULL) {
        sema_error_at(c, e->pos, "expected the `%s` of `re\"%.*s\"`, found "
                      "the `%s` of `re\"%.*s\"`", name,
                      (int)want->as.text.length, want->as.text.bytes, name,
                      (int)found->as.text.length, found->as.text.bytes);
    } else {
        sema_error_at(c, e->pos, "expected the `%s` of `re\"%.*s\"`, found "
                      "`%s`", name, (int)want->as.text.length,
                      want->as.text.bytes, name);
    }
    return true;
}

/* Whether a value of type got reaches the interface pointer to: `*C` and
   `?*C` of a struct or a class that implements it, by `C-15` of
   docs/v2-spec.md. */
static bool reaches_interface(const struct type *got, const struct type *to)
{
    return types_is_interface_pointer(to) && got->kind == TYPE_POINTER &&
           types_implements(got->element, to->element) != NULL;
}

/* DESIGN: the conversion to an interface pointer changes the value, one
   word into two, so the tree writes it as an `as`. e becomes the cast and
   the value it held moves below it. Every pass then reads the two words
   as the type of the node says. */
static void to_interface(struct checker *c, struct expr *e, struct type *to)
{
    struct expr *held = sema_new_node(c, e->kind, e->pos);
    struct expr *cast = sema_new_node(c, EXPR_CAST, e->pos);

    *held = *e;
    if (held->kind == EXPR_CALL && held->as.call.out == e) {
        held->as.call.out = held;
    }
    cast->as.cast.operand = held;
    cast->type = to;
    *e = *cast;
}

/* Whether e, a value of type got, stands where the context expects
   expected. A value that does not is reported. */
static bool format_of_text(struct checker *c, struct expr *e,
                           struct type *format);

bool sema_require(struct checker *c, struct expr *e, struct type *got,
                  struct type *expected)
{
    int form;

    if (sema_is_error(got) || sema_is_error(expected)) {
        return !sema_is_error(got);
    }
    /* A `lent` pointer of the result of `operator fn value`, or a tuple
       that holds one, follows the rules of `*T` past the loop. */
    if (types_holds_lent(got) || types_holds_lent(expected)) {
        return sema_require(c, e, types_unlent_parts(c->types, got),
                            types_unlent_parts(c->types, expected));
    }
    if (got != expected &&
        (got->kind == TYPE_TUPLE || got->kind == TYPE_ARRAY) &&
        types_plain_parts(c->types, got) == expected) {
        refuse_unkept_parts(c, e);
        return false;
    }
    if (types_is_lent(got) || types_is_lent(expected)) {
        return sema_require(c, e, types_unlent(c->types, got),
                            types_unlent(c->types, expected));
    }
    if ((form = require_fn_form(c, e, got, expected)) >= 0) {
        return form == 1;
    }
    if (got == expected) {
        return true;
    }
    if (got->kind == TYPE_STR && types_is_format(expected)) {
        return format_of_text(c, e, expected);
    }
    /* A match of a literal is a plain match, and a `?Match` of a literal
       a plain `?Match`, since all of them have one layout. */
    if (((types_is_match(got) && types_is_match(expected)) ||
         (types_is_maybe_match(got) && types_is_maybe_match(expected))) &&
        types_match_plain(c->types, got) == expected) {
        return true;
    }
    /* A pointer to the match of a literal is a pointer to a plain match,
       by item 1 of "Answers of 2026-11-29", so it reaches `*Match` and
       `?*Match` as the match itself reaches `Match`. */
    if (got->kind == TYPE_POINTER && expected->kind == TYPE_POINTER &&
        types_is_match(got->element) && got->element->pattern != NULL &&
        types_match_plain(c->types, got->element) == expected->element) {
        return sema_require(c, e,
                            types_pointer_of(c->types, expected->element,
                                             got->nullable),
                            expected);
    }
    /* DESIGN: a T is one of the values a `?T` holds, so it passes where
       a `?T` is expected. Every conversion that reaches T reaches the `?T`
       as well. Lowering writes the flag beside it. The reverse needs a
       test the program wrote. A `?U` is the T of a `??U`. */
    if (expected->kind == TYPE_OPTIONAL && got->kind != TYPE_NONE &&
        (got->kind != TYPE_OPTIONAL ||
         expected->element->kind == TYPE_OPTIONAL)) {
        struct context quiet;
        bool held;
        sema_enter_quiet(c, &quiet);
        held = sema_require(c, e, got, expected->element);
        sema_leave(c, &quiet);
        if (held) {
            e->to_optional = expected;
            return true;
        }
    }
    if (got->kind == TYPE_OPTIONAL && expected->kind != TYPE_OPTIONAL) {
        struct context quiet;
        bool held;
        sema_enter_quiet(c, &quiet);
        held = sema_require(c, e, got->element, expected);
        sema_leave(c, &quiet);
        if (held) {
            e->to_context = false;
            sema_error_may_be_none(c, e, got);
            return false;
        }
    }
    if (reaches_interface(got, expected)) {
        if (got->nullable && !expected->nullable) {
            sema_error_may_be_none(c, e, got);
            return false;
        }
        to_interface(c, e, expected);
        return true;
    }
    /* The conversion of a pointer to its base and the widening to `?*T`
       compose: a `*Circle` reaches a `?*Shape` parameter. */
    if (widens_to_nullable(got, expected)) {
        struct type *bare = types_without_none(c->types, expected);
        if (got == bare || converts_to_base(got, bare)) {
            return true;
        }
    }
    /* A `?*T` where a `*T` is expected is the nullable rule itself, and
       names the value rather than the two types. */
    if (types_is_nullable(got) && got->kind == expected->kind &&
        !expected->nullable) {
        struct type *bare = types_without_none(c->types, got);
        if (bare == expected ||
            (expected->kind == TYPE_POINTER &&
             converts_to_base(bare, expected))) {
            sema_error_may_be_none(c, e, got);
            return false;
        }
    }
    if (converts_to_base(got, expected)) {
        return true;
    }
    if (got->kind == TYPE_VOID) {
        if (e->kind == EXPR_CALL && e->as.call.callee->kind == EXPR_NAME) {
            sema_error_at(c, e->pos, "`%.*s` returns no value",
                          (int)e->as.call.callee->as.name.length,
                          e->as.call.callee->as.name.text);
        } else {
            sema_error_at(c, e->pos, "the call returns no value");
        }
        return false;
    }
    if (refuse_other_literal(c, e, got, expected)) {
        return false;
    }
    sema_error_at(c, e->pos, "expected `%s`, found `%s`", sema_tn(expected),
                  sema_tn(got));
    return false;
}

/* Expressions */

static struct type *check_unary(struct checker *c, struct expr *e,
                                struct type *expected)
{
    struct expr *operand = e->as.unary.operand;
    struct type *t = NULL;
    bool ending;
    bool checked = false;

    /* Unary `-` calls `neg` on a type that declares it, as the binary
       operators call their own. `~` takes an integer alone, since `C-20`
       of docs/v2-spec.md has no hook for it. The operand is
       checked once, with the type the context expects, so a mistake in
       it has one message, T232 of docs/audit/tests-findings.md. */
    if (e->as.unary.op == TOKEN_MINUS || e->as.unary.op == TOKEN_TILDE) {
        bool negates = e->as.unary.op == TOKEN_MINUS;
        const struct item *hook;
        if (operand->kind != EXPR_INT && operand->kind != EXPR_FLOAT) {
            t = sema_check_expr(c, operand, expected);
            operand->type = t;
            checked = true;
            /* A parameter has the operator its constraints give. */
            if (negates && !sema_is_error(t) && t->kind == TYPE_PARAM) {
                return sema_param_operator(c, e, e->as.unary.op, "neg", t)
                           ? t
                           : sema_builtin(c, TYPE_ERROR);
            }
            if (negates && !sema_is_error(t) &&
                (hook = sema_operator_item(t, "neg")) != NULL) {
                struct expr *call;
                struct expr *callee;
                /* An operator whose signature the checker refused has
                   the one message of its declaration, T434 of
                   docs/audit/tests-findings.md. */
                if (!sema_hook_well_formed(hook)) {
                    return sema_builtin(c, TYPE_ERROR);
                }
                call = sema_new_node(c, EXPR_CALL, e->pos);
                callee = sema_new_node(c, EXPR_FIELD, e->pos);
                callee->as.field.base = operand;
                callee->as.field.name = hook->name;
                callee->as.field.promoted = true;
                callee->as.field.checked = true;
                call->as.call.callee = callee;
                call->as.call.arg_count = 0;
                *e = *call;
                return sema_check_expr(c, e, NULL);
            }
        }
    }
    switch (e->as.unary.op) {
    case TOKEN_MINUS:
        if (operand->kind == EXPR_INT) {
            return integer_literal(c, e, operand, true, expected);
        }
        if (operand->kind == EXPR_FLOAT) {
            return float_literal(c, e, operand, expected);
        }
        if (!sema_is_error(t) && !types_is_signed(t) && !types_is_float(t)) {
            sema_error_at(c, e->pos,
                          "unary `-` needs a signed integer or a float, "
                          "found `%s`",
                          sema_tn(t));
            return sema_builtin(c, TYPE_ERROR);
        }
        if (!sema_is_error(t) && types_is_integer(t) &&
            sema_undefined_on_constants(c, e, t)) {
            return sema_builtin(c, TYPE_ERROR);
        }
        return t;
    case TOKEN_BANG:
        t = sema_check_test(c, operand);
        if (!sema_is_error(t) && t->kind != TYPE_BOOL) {
            sema_error_at(c, e->pos, "unary `!` needs a `bool`, found `%s`",
                          sema_tn(t));
            return sema_builtin(c, TYPE_ERROR);
        }
        return t;
    case TOKEN_TILDE:
        if (!checked) {
            t = sema_check_expr(c, operand, expected);
        }
        if (!sema_is_error(t) && !types_is_integer(t)) {
            sema_error_at(c, e->pos, "unary `~` needs an integer, found `%s`",
                          sema_tn(t));
            return sema_builtin(c, TYPE_ERROR);
        }
        return t;
    case TOKEN_STAR:
        t = sema_check_expr(c, operand, NULL);
        if (sema_is_error(t)) {
            return t;
        }
        if (t->kind != TYPE_POINTER) {
            sema_error_at(c, e->pos, "unary `*` needs a pointer, found `%s`",
                          sema_tn(t));
            return sema_builtin(c, TYPE_ERROR);
        }
        /* An interface has no value to read, by `C-13`. */
        if (types_is_interface_pointer(t)) {
            sema_error_at(c, e->pos, "`%s` is an interface and no value has "
                          "it, so `*` reads nothing", sema_tn(t->element));
            return sema_builtin(c, TYPE_ERROR);
        }
        /* DESIGN: `*` of the result of `alloc` reads the value of a new
           object and drops the only pointer to it, so nothing could ever
           free it. It is refused, and nothing frees the object behind the
           program's back. A `let` keeps the pointer. */
        if (operand->kind == EXPR_ALLOC) {
            sema_error_at(c, e->pos, "`*` of a new object drops its only "
                          "pointer, so nothing could free it. Keep the "
                          "pointer in a `let`");
            return sema_builtin(c, TYPE_ERROR);
        }
        return sema_usable_pointer(c, operand, t)->element;
    case TOKEN_AMP:
        ending = c->ending_object;
        c->ending_object = false;
        t = sema_check_expr(c, operand, NULL);
        if (sema_is_error(t)) {
            return t;
        }
        if (operand->kind == EXPR_NAME && operand->symbol != NULL &&
            operand->symbol->kind == SYMBOL_CONST) {
            sema_error_at(c, operand->pos, "a constant has no address");
            return sema_builtin(c, TYPE_ERROR);
        }
        if (!sema_is_place(operand)) {
            sema_error_at(c, operand->pos, "unary `&` needs a place");
            return sema_builtin(c, TYPE_ERROR);
        }
        if (sema_bitfield_of(operand) != NULL) {
            sema_error_at(c, operand->pos, "a bitfield has no address");
            return sema_builtin(c, TYPE_ERROR);
        }
        if (!ending && sema_refuse_count_write(c, operand, e->pos)) {
            return sema_builtin(c, TYPE_ERROR);
        }
        sema_mark_address_taken(operand);
        return types_pointer(c->types, t);
    default:
        return sema_builtin(c, TYPE_ERROR);
    }
}

static struct expr *format_word(struct checker *c, struct pos pos,
                                const struct name *name);
static struct expr *format_field(struct checker *c, struct expr *base,
                                 const char *name);
static struct expr *format_call(struct checker *c, struct expr *callee,
                                struct expr **args, size_t count);

/* The call `base.name(args)` that a construct of the language writes
   for a hook, on a base the checker has checked. */
struct expr *sema_hook_call(struct checker *c, struct expr *base,
                            const char *name, struct expr **args,
                            size_t count)
{
    struct expr *callee = format_field(c, base, name);

    callee->as.field.promoted = true;
    callee->as.field.checked = true;
    return format_call(c, callee, args, count);
}

static const struct name hidden_iterator = {"<iterator>", 10};

/* A call of the hook name on the hidden local of an iteration, which the
   call checks. */
static struct expr *cursor_call(struct checker *c, struct pos pos,
                                const char *name)
{
    struct expr *callee =
        format_field(c, format_word(c, pos, &hidden_iterator), name);

    callee->as.field.promoted = true;
    return format_call(c, callee, NULL, 0);
}

/* The field name of base, written by the checker, so the visibility of
   the program does not apply. */
static struct expr *watch_field(struct checker *c, struct expr *base,
                                const struct name *name)
{
    struct expr *e = sema_new_node(c, EXPR_FIELD, base->pos);

    e->as.field.base = base;
    e->as.field.name = *name;
    e->as.field.promoted = true;
    return e;
}

static struct expr *watch_word(struct checker *c, struct expr *base,
                               const char *text)
{
    struct name name;

    name.text = text;
    name.length = strlen(text);
    return watch_field(c, base, &name);
}

/* `<iterator>.watch.changes.at`, or `<iterator>.watch` when at is false,
   a new tree on every call. */
static struct expr *watch_path(struct checker *c, struct pos pos,
                               const struct struct_field *watch, bool at)
{
    struct expr *e = watch_field(c, format_word(c, pos, &hidden_iterator),
                                 &watch->name);

    return at ? watch_word(c, watch_word(c, e, WATCH_CHANGES), CHANGES_AT) : e;
}

/* DESIGN: an iterator watches the changes of its collection through its
   first field of type `anti.lang.Watch`. The loop compares the count of
   the changes with the count the watch remembers before every turn. It
   reads the file and the line of the last change for the message. The
   collection and the iterator hold the two counts, so the compiler
   needs no name of a field of either. Fields of a base are not read. */
static void watch_changes(struct checker *c, struct pos pos,
                          struct iteration *it)
{
    struct type *s = sema_struct_of(it->cursor->type);
    const struct struct_field *watch = NULL;
    struct expr *e;
    size_t i;

    for (i = 0; s != NULL && i < s->field_count && watch == NULL; i++) {
        if (s->fields[i].form == FIELD_PLAIN &&
            types_is_watch(s->fields[i].type)) {
            watch = &s->fields[i];
        }
    }
    if (watch == NULL) {
        return;
    }
    e = sema_new_node(c, EXPR_BINARY, pos);
    e->as.binary.op = TOKEN_NE;
    e->as.binary.left = watch_word(
        c, watch_word(c, watch_path(c, pos, watch, false), WATCH_CHANGES),
        CHANGES_COUNT);
    e->as.binary.right =
        watch_word(c, watch_path(c, pos, watch, false), WATCH_COUNT);
    it->changed = e;
    it->change_file = watch_word(
        c, watch_word(c, watch_path(c, pos, watch, true), LANG_LOCATION_FILE),
        "ptr");
    it->change_file_length = watch_word(
        c, watch_word(c, watch_path(c, pos, watch, true), LANG_LOCATION_FILE),
        "len");
    it->change_line =
        watch_word(c, watch_path(c, pos, watch, true), LANG_LOCATION_LINE);
    if (sema_is_error(sema_check_expr(c, it->changed, NULL)) ||
        sema_is_error(sema_check_expr(c, it->change_file, NULL)) ||
        sema_is_error(sema_check_expr(c, it->change_file_length, NULL)) ||
        sema_is_error(sema_check_expr(c, it->change_line, NULL))) {
        it->changed = NULL;
    }
}

/* DESIGN: an iteration binds its iterator to a hidden local and calls
   `next` and `value` on that local by name, as the `while` form of the
   same loop does. A collection gives a new iterator from `iter`, so every
   loop starts at the beginning and nested loops each keep their own. An
   iterator that stands in a place is walked in that place through its
   address, so the loop advances it and the program reads it afterwards,
   the `post` of `find_all` among them. Any other iterator, a pointer
   among them, is held by the local itself. e has been checked, and t is
   its type. It gives false and writes nothing when t is neither a
   collection nor an iterator. The caller has entered the scope that
   holds the local. */
bool sema_iterate(struct checker *c, struct expr *e, struct type *t,
                  struct iteration *it, struct type **element)
{
    struct expr *start = e;
    const struct item *iter;

    /* A value of a type parameter walks as its constraints allow, and so
       does one a pointer reaches, as a collection is walked through one. */
    if (t->kind == TYPE_PARAM) {
        return sema_param_iterate(c, e, t, element);
    }
    if (t->kind == TYPE_POINTER && !t->nullable &&
        t->element->kind == TYPE_PARAM) {
        return sema_param_iterate(c, e, t->element, element);
    }
    iter = sema_hook(t, LANG_HOOK_ITER);
    if (iter != NULL) {
        /* A hook refused at its declaration has that one message, by
           T096 of docs/audit/tests-findings.md. */
        if (!sema_hook_well_formed(iter)) {
            *element = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        start = sema_hook_call(c, e, LANG_HOOK_ITER, NULL, 0);
        t = sema_check_expr(c, start, NULL);
        if (sema_is_error(t)) {
            *element = t;
            return true;
        }
        if (!sema_is_iterator(t)) {
            sema_error_at(c, e->pos, "`operator fn iter` gives `%s`, which "
                          "has no `operator fn next` and `operator fn value`",
                          sema_tn(t));
            *element = sema_builtin(c, TYPE_ERROR);
            return true;
        }
    } else if (!sema_is_iterator(t)) {
        return false;
    } else if (t->kind != TYPE_POINTER && sema_is_place(e)) {
        start = sema_new_node(c, EXPR_UNARY, e->pos);
        start->as.unary.op = TOKEN_AMP;
        start->as.unary.operand = e;
        t = types_pointer(c->types, t);
        start->type = t;
        sema_mark_address_taken(e);
    }
    if (!sema_hook_well_formed(sema_hook(t, LANG_HOOK_NEXT)) ||
        !sema_hook_well_formed(sema_hook(t, LANG_HOOK_VALUE))) {
        *element = sema_builtin(c, TYPE_ERROR);
        return true;
    }
    it->start = start;
    it->cursor = sema_declare(c, SYMBOL_LOCAL, &hidden_iterator, e->pos,
                              "`%.*s` is already declared");
    it->cursor->type = t;
    it->advance = cursor_call(c, e->pos, LANG_HOOK_NEXT);
    it->current = cursor_call(c, e->pos, LANG_HOOK_VALUE);
    if (sema_is_error(sema_check_expr(c, it->advance, NULL))) {
        *element = sema_builtin(c, TYPE_ERROR);
        return true;
    }
    *element = sema_check_expr(c, it->current, NULL);
    /* DESIGN: a `value` that gives a `lent` pointer gives each element in
       place. `for x in &e` binds the pointer, and `for x in e` and
       `to_slice` take a copy of what it points at, so one iterator serves
       both forms of a walk. */
    if (types_is_lent(*element)) {
        struct expr *copy = sema_new_node(c, EXPR_UNARY, e->pos);
        copy->as.unary.op = TOKEN_STAR;
        copy->as.unary.operand = it->current;
        copy->type = (*element)->element;
        it->place = it->current;
        it->current = copy;
        *element = copy->type;
    }
    /* DESIGN: a value that gives a tuple with lent parts, `(K, lent *V)`,
       walks in place as well. `for x in &e` binds the tuple as it is, and
       `for x in e` and `to_slice` a copy of every part, which the node
       `*` over the tuple writes and no program can. */
    if (types_holds_lent(*element)) {
        struct expr *copy = sema_new_node(c, EXPR_UNARY, e->pos);
        copy->as.unary.op = TOKEN_STAR;
        copy->as.unary.operand = it->current;
        copy->type = types_copy_of_parts(c->types, *element);
        it->place = it->current;
        it->current = copy;
        *element = copy->type;
    }
    watch_changes(c, e->pos, it);
    return true;
}

/* DESIGN: `it.to_slice()` collects an iterator into a new `[]T` of the
   type its `value` gives, freed with `free(result.ptr)`. Every iterator
   has it without generics, as `find_all` and `split` return iterators
   that have it. A type that declares a function `to_slice` of its own
   keeps it. The call is the iteration of a `for` whose body appends. */
static bool check_collect(struct checker *c, struct expr *e)
{
    struct expr *callee = e->as.call.callee;
    struct expr *base = callee->as.field.base;
    struct type *t;
    struct type *owner;
    struct type *element = NULL;
    struct iteration it;
    struct scope scope;

    if (e->as.call.arg_count != 0 ||
        !sema_name_is(&callee->as.field.name, LANG_HOOK_TO_SLICE)) {
        return false;
    }
    t = callee->as.field.checked ? base->type : sema_check_expr(c, base, NULL);
    callee->as.field.checked = true;
    owner = t;
    if (owner->kind == TYPE_POINTER && !owner->nullable) {
        owner = owner->element;
    }
    /* A `?*T` of an iterator is read through a pointer that may be
       `none`, so `to_slice` gets the message of that rule, as a field
       read through it does, by T276 of docs/audit/tests-findings.md. */
    if (!sema_is_error(t) && t->kind == TYPE_POINTER && t->nullable &&
        types_has_fields(t->element) &&
        sema_method_symbol(c, t->element, &callee->as.field.name) == NULL &&
        sema_is_iterator(types_without_none(c->types, t))) {
        sema_error_may_be_none(c, base, t);
        e->type = NULL;
        return true;
    }
    if (sema_is_error(t) || !types_has_fields(owner) ||
        sema_method_symbol(c, owner, &callee->as.field.name) != NULL ||
        !sema_is_iterator(t)) {
        return false;
    }
    memset(&it, 0, sizeof it);
    sema_enter_scope(c, &scope);
    sema_iterate(c, base, t, &it, &element);
    sema_leave_scope(c, &scope);
    e->kind = EXPR_COLLECT;
    e->as.collect = it;
    e->type = sema_is_error(element) ? NULL : types_slice(c->types, element);
    return true;
}

/* The table of the conversions `as` takes between built-in types. */
static bool can_convert(const struct type *from, const struct type *to)
{
    /* DESIGN: an enum converts to and from its underlying type and to
       any other numeric type, as a C enum does. Its values carry no
       other meaning to the compiler. check_cast refuses a float and
       another enum as the source of one, by R055. */
    if (from->kind == TYPE_ENUM) {
        from = from->base;
    }
    if (to->kind == TYPE_ENUM) {
        to = to->base;
    }
    if (types_is_numeric(from) && types_is_numeric(to)) {
        return true;
    }
    if (from->kind == TYPE_BOOL && types_is_integer(to)) {
        return true;
    }
    if ((from->kind == TYPE_CHAR && to->kind == TYPE_U32) ||
        (from->kind == TYPE_U32 && to->kind == TYPE_CHAR)) {
        return true;
    }
    return from->kind == TYPE_POINTER && to->kind == TYPE_POINTER;
}

/* Whether t is a pointer to a class. */
static bool class_pointer(const struct type *t)
{
    return t->kind == TYPE_POINTER && t->element->kind == TYPE_CLASS;
}

/* Whether t is a pointer to a class or to an interface, through which the
   program reads the type of the object. */
static bool knows_its_class(const struct type *t)
{
    return class_pointer(t) || types_is_interface_pointer(t);
}

/* DESIGN: `p as? *C` reads the class of the object from its table, by
   `C-17` of docs/v2-spec.md, and gives `none` for an object of another
   class. So p points to a class or to an interface, and C is a class. A
   pointer to an interface may lead to any class, since a class below C may
   implement it where C does not. Between two classes of which neither is
   above the other no object is of both, so the program is refused. A
   conversion to a base always holds. */
static struct type *check_downcast(struct checker *c, struct expr *e,
                                   struct type *from, struct type *to)
{
    if (!knows_its_class(from)) {
        sema_error_at(c, e->pos,
                      "`as?` needs a pointer to a class or an interface, "
                      "found `%s`", sema_tn(from));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!class_pointer(to) || to->nullable) {
        sema_error_at(c, e->pos, "`as?` takes a pointer to a class, as in "
                      "`p as? *C`, found `%s`", sema_tn(to));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (class_pointer(from) &&
        !sema_descends_from(to->element, from->element) &&
        !sema_descends_from(from->element, to->element)) {
        sema_error_at(c, e->pos, "`%s` is no class below `%s`",
                      sema_tn(to->element), sema_tn(from->element));
        return sema_builtin(c, TYPE_ERROR);
    }
    return types_pointer_nullable(c->types, to->element);
}

/* `as` between two pointers to classes, or from a pointer to an interface
   to one: a conversion to a base alone, by `C-18` of docs/v2-spec.md. */
static struct type *check_upcast(struct checker *c, struct expr *e,
                                 struct type *from, struct type *to)
{
    if (class_pointer(from) &&
        sema_descends_from(from->element, to->element)) {
        return to;
    }
    if (class_pointer(from) &&
        !sema_descends_from(to->element, from->element)) {
        sema_error_at(c, e->pos, "cannot convert `%s` to `%s`", sema_tn(from),
                      sema_tn(to));
    } else {
        sema_error_at(c, e->pos, "cannot convert `%s` to `%s` with `as`, "
                      "write `as? *%s`", sema_tn(from), sema_tn(to),
                      sema_tn(to->element));
    }
    return sema_builtin(c, TYPE_ERROR);
}

/* Whether t is a pointer to a value of a type parameter. */
static bool param_pointer(const struct type *t)
{
    return t->kind == TYPE_POINTER && t->element->kind == TYPE_PARAM;
}

/* DESIGN: a type parameter may stand for a class, so `as` between a `*T`
   and a class pointer, or between the pointers of two parameters, could
   reach a class below, which `C-18` of docs/v2-spec.md leaves to `as?`
   alone. The body of a generic is checked once, where it is written, by
   `G-2`, so it is refused there for every T. */
static bool may_reach_below(const struct type *from, const struct type *to)
{
    return (param_pointer(from) && (param_pointer(to) || class_pointer(to)) &&
            from->element != to->element) ||
           (class_pointer(from) && param_pointer(to));
}

static struct type *check_cast(struct checker *c, struct expr *e)
{
    struct expr *operand = e->as.cast.operand;
    struct type *from = sema_check_expr(c, operand, NULL);
    struct type *to;

    to = sema_resolve_type(c, e->as.cast.type);
    if (sema_is_error(from) || sema_is_error(to)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: `x as ?T` looks like a conversion to an optional value,
       which no `as` gives, and reads as `as? T`. R058 of "Rules of
       2026-10-13" refuses the spelling, so the reader sees which of the
       two the program holds. `?*T` is one token and a type. */
    if (e->as.cast.checked && e->as.cast.apart) {
        sema_error_at(c, e->pos, "`as` takes no `?` before its type, write "
                      "`as? %s`", sema_tn(to));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->as.cast.checked) {
        return check_downcast(c, e, from, to);
    }
    /* DESIGN: `*T` never holds `none`, by `T-12` of docs/v2-spec.md, so no
       `as` takes the `none` off a pointer. The test that proves the
       pointer is there gives a `*T` itself, by `S-12` to `S-14`. */
    if (from->kind == TYPE_POINTER && from->nullable &&
        to->kind == TYPE_POINTER && !to->nullable) {
        sema_error_at(c, e->pos, "cannot convert `%s` to `%s`, since it may be "
                      "`none`, take the pointer with `if let`", sema_tn(from),
                      sema_tn(to));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (knows_its_class(from) && class_pointer(to)) {
        return check_upcast(c, e, from, to);
    }
    /* DESIGN: `as` to the type a value has already is a conversion that
       does nothing, for every type, by R059 of "Rules of 2026-10-13". A type
       parameter may name that type, so the program cannot always leave
       the `as` out. */
    if (from == to) {
        return to;
    }
    /* `p as *I` names the conversion that a context expecting `*I` makes,
       and `d as ?*I` of a `*I` the one a context expecting `?*I` makes. No
       other `as` gives or takes the two words, by `T-13` of
       docs/v2-spec.md. */
    if (reaches_interface(from, to) && (!from->nullable || to->nullable)) {
        return to;
    }
    if (types_is_interface_pointer(from) && types_is_interface_pointer(to) &&
        from->element == to->element && to->nullable) {
        return to;
    }
    if (types_is_interface_pointer(from) || types_is_interface_pointer(to)) {
        sema_error_at(c, e->pos, "cannot convert `%s` to `%s`", sema_tn(from),
                      sema_tn(to));
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: a value of a parameter that `Float` constrains is an `f32`
       or an `f64` in every copy, so `as` converts it to and from an
       integer and either float, as both convert. Every copy converts
       between built-in types, which lowering takes as written. */
    if (sema_float_param(from) || sema_float_param(to)) {
        const struct type *other = sema_float_param(from) ? to : from;
        if (sema_float_param(other) || types_is_integer(other) ||
            other->kind == TYPE_F32 || other->kind == TYPE_F64) {
            return to;
        }
        sema_error_at(c, e->pos, "cannot convert `%s` to `%s`", sema_tn(from),
                      sema_tn(to));
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: a value of an enum is one of the numbers it declares. A
       float is none of them, and the values of another enum carry
       another meaning, so R055 of "Rules of 2026-10-13" asks the program
       to name the integer between the two. */
    if (to->kind == TYPE_ENUM &&
        (from->kind == TYPE_ENUM || types_is_float(from))) {
        sema_error_at(c, e->pos, "cannot convert `%s` to `%s`, convert "
                      "through an integer", sema_tn(from), sema_tn(to));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (may_reach_below(from, to) || !can_convert(from, to)) {
        sema_error_at(c, e->pos, "cannot convert `%s` to `%s`", sema_tn(from),
                      sema_tn(to));
        return sema_builtin(c, TYPE_ERROR);
    }
    if ((types_is_integer(to) || to->kind == TYPE_CHAR) &&
        sema_undefined_on_constants(c, e, to)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    return to;
}

/* Interpolation */

/* DESIGN: an `f"..."` is an anonymous function `fn(out: *Sink)` that
   captures what its expressions name, by W-1 and W-3 of docs/v2-spec.md. Its
   two words are read as the struct `anti.lang.Format`, so every rule of a
   closure holds for it: the code runs each time the value is written, the
   context lies in the frame, and nothing is allocated. The body holds one
   node, the parts of the literal, with a call of a private function of
   `Format` for each text and each `{expr}`. The names it uses cannot be
   written in a program: `<out>` is the sink and `<value>` the value of one
   `{expr}`, which is checked once and bound to that local. Each `<value>`
   lives in a scope of its own. */
static const struct name hidden_out = {"<out>", 5};

const struct name sema_hidden_value = {"<value>", 7};

static const struct name format_module = {LANG_MODULE, sizeof LANG_MODULE - 1};

/* The name of the literal in a message. */
const char *sema_format_name(const struct expr *e)
{
    return e->as.format.raw ? "`rf\"...\"`" : "`f\"...\"`";
}

static struct expr *format_word(struct checker *c, struct pos pos,
                                const struct name *name)
{
    struct expr *e = sema_new_node(c, EXPR_NAME, pos);
    e->as.name = *name;
    return e;
}

static struct expr *format_field(struct checker *c, struct expr *base,
                                 const char *name)
{
    struct expr *e = sema_new_node(c, EXPR_FIELD, base->pos);
    e->as.field.base = base;
    e->as.field.name.text = name;
    e->as.field.name.length = strlen(name);
    return e;
}

static struct expr *format_call(struct checker *c, struct expr *callee,
                                struct expr **args, size_t count)
{
    struct expr *e = sema_new_node(c, EXPR_CALL, callee->pos);
    e->as.call.callee = callee;
    if (count > 0) {
        e->as.call.args = types_alloc_array(c->arena, count, sizeof *args);
        memcpy(e->as.call.args, args, count * sizeof *args);
    }
    e->as.call.arg_count = count;
    return e;
}

static struct expr *format_number(struct checker *c, struct pos pos,
                                  int64_t value)
{
    struct expr *e = sema_new_node(c, EXPR_INT, pos);
    struct expr *minus;

    e->as.integer = (uint64_t)(value < 0 ? -value : value);
    if (value >= 0) {
        return e;
    }
    minus = sema_new_node(c, EXPR_UNARY, pos);
    minus->as.unary.op = TOKEN_MINUS;
    minus->as.unary.operand = e;
    return minus;
}

static struct expr *format_truth(struct checker *c, struct pos pos, bool value)
{
    struct expr *e = sema_new_node(c, EXPR_BOOL, pos);
    e->as.boolean = value;
    return e;
}

/* `<value> as T`, for T a type name. */
static struct expr *format_cast(struct checker *c, struct expr *value,
                                enum type_name type)
{
    struct expr *e = sema_new_node(c, EXPR_CAST, value->pos);
    struct type_expr *t = arena_alloc(c->arena, sizeof *t);

    t->kind = TYPEX_BUILTIN;
    t->pos = value->pos;
    t->builtin = type;
    e->as.cast.operand = value;
    e->as.cast.type = t;
    return e;
}

/* Whether a value of type t is an object, which `to_text` writes. A
   `?*T` is refused, since it may hold no object. */
static bool format_object(const struct type *t)
{
    return t->kind == TYPE_CLASS ||
           (t->kind == TYPE_POINTER && !t->nullable &&
            t->element->kind == TYPE_CLASS);
}

/* The function name of `anti.lang.Format` that takes count arguments, the
   sink first, or NULL after an error at pos. */
static struct symbol *format_function(struct checker *c, struct pos pos,
                                      const char *name, size_t count)
{
    static const struct name format = {LANG_FORMAT, sizeof LANG_FORMAT - 1};
    const struct symbol *sym = sema_std_item(c, &format_module, &format, true);
    struct name wanted;
    const struct item *m;

    wanted.text = name;
    wanted.length = strlen(name);
    m = sym != NULL ? sema_find_member(sym->type, &wanted) : NULL;
    if (m == NULL || m->symbol == NULL || m->symbol->type == NULL ||
        m->symbol->type->kind != TYPE_FN || m->has_self ||
        m->symbol->type->param_count != count) {
        sema_error_at(c, pos, "an `f\"...\"` calls `" LANG_MODULE "."
                      LANG_FORMAT ".%s`, which this `" LANG_MODULE "` lacks",
                      name);
        return NULL;
    }
    return m->symbol;
}

/* The name of the function fn of `anti.lang.Format`, as the callee of a
   call the checker writes. */
static struct expr *format_callee(struct checker *c, struct pos pos,
                                  struct symbol *fn)
{
    struct expr *e = sema_new_node(c, EXPR_NAME, pos);

    e->as.name = fn->name;
    e->symbol = fn;
    e->type = fn->type;
    return e;
}

/* The call `Format.name(<out>, args...)`, with each argument checked
   against its parameter, or NULL after an error. The program names no
   private function, so the callee is a node of its own and no name to look
   up. */
static struct expr *format_put(struct checker *c, struct pos pos,
                               const char *name, struct expr **args,
                               size_t count)
{
    struct symbol *fn = format_function(c, pos, name, count + 1);
    struct expr **all;
    struct expr *call;
    size_t i;

    if (fn == NULL) {
        return NULL;
    }
    all = types_alloc_array(c->arena, count + 1, sizeof *all);
    all[0] = format_word(c, pos, &hidden_out);
    memcpy(all + 1, args, count * sizeof *args);
    call = format_call(c, format_callee(c, pos, fn), all, count + 1);
    for (i = 0; i <= count; i++) {
        struct expr *arg = call->as.call.args[i];
        struct type *want = fn->type->params[i];
        if (!sema_require(c, arg, sema_check_expr(c, arg, want), want)) {
            return NULL;
        }
    }
    call->type = fn->type->result;
    return call;
}

/* The sides of a field, in the order of the enum `Side` of
   src/std/anti/lang.anti. */
enum { SIDE_LEFT, SIDE_RIGHT, SIDE_CENTER };

static struct expr *format_side(struct checker *c, struct pos pos, char align,
                                int fallback)
{
    return format_number(c, pos, align == '<'   ? SIDE_LEFT
                                 : align == '>' ? SIDE_RIGHT
                                 : align == '^' ? SIDE_CENTER
                                                : fallback);
}

/* The names of the enum t as one text, `<value>=<name>;` for each, which
   `Format.name` reads. */
static struct expr *enum_names(struct checker *c, struct pos pos,
                               const struct type *t)
{
    struct expr *e = sema_new_node(c, EXPR_STRING, pos);
    struct text names = {0};
    char *kept;
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        text_appendf(&names, "%" PRId64 "=%.*s;", (int64_t)t->fields[i].number,
                     (int)t->fields[i].name.length, t->fields[i].name.text);
    }
    kept = arena_alloc(c->arena, names.length + 1);
    memcpy(kept, text_cstr(&names), names.length + 1);
    e->as.text.bytes = kept;
    e->as.text.length = names.length;
    e->spelling = e->as.text;
    text_free(&names);
    return e;
}

/* The call that writes `<value>`, of type t, with the format specification
   of part, or NULL after an error. An integer goes out as an `int` or a
   `u64`, by its sign, and a float as an `f64` with the mark of an `f32`. */
static struct expr *format_value_call(struct checker *c,
                                      const struct format_part *part,
                                      struct type *t)
{
    const struct format_spec *spec = &part->spec;
    struct pos pos = part->value->pos;
    struct expr *value = format_word(c, pos, &sema_hidden_value);
    bool integer = types_is_integer(t);
    int64_t width = spec->width < 0 ? 0 : spec->width;
    struct expr *args[7];

    if (integer ? spec->precision >= 0 || spec->kind == 'e' ||
                      spec->kind == 'f'
        : types_is_float(t)
            ? spec->kind != 0 && spec->kind != 'e' && spec->kind != 'f'
        : t->kind == TYPE_STR
            ? spec->kind != 0 || spec->precision >= 0 || spec->zero
            : false) {
        sema_error_at(c, part->pos, "unknown format `%.*s` for `%s`",
                      (int)part->source.length, part->source.bytes, sema_tn(t));
        return NULL;
    }
    if (integer) {
        /* A `c.wchar` has the signedness of `wchar_t` on the target, which
           the back end gives `as int`, so it goes out as the `int` it
           holds, by T329 of docs/audit/tests-findings.md. */
        bool is_signed = types_is_signed(t) || t->kind == TYPE_CWCHAR;
        args[0] = t->kind == TYPE_I64 || t->kind == TYPE_U64
                      ? value
                      : format_cast(c, value,
                                    is_signed ? TYPE_NAME_INT
                                              : TYPE_NAME_U64);
        args[1] = format_number(c, pos,
                                spec->kind == 'x' || spec->kind == 'X' ? 16
                                : spec->kind == 'b'                    ? 2
                                : spec->kind == 'o'                    ? 8
                                                                       : 10);
        args[2] = format_truth(c, pos, spec->kind == 'X');
        args[3] = format_number(c, pos, width);
        args[4] = format_side(c, pos, spec->align, SIDE_RIGHT);
        args[5] = format_truth(c, pos, spec->zero);
        return format_put(c, pos, is_signed ? FORMAT_WHOLE : FORMAT_NATURAL,
                          args, 6);
    }
    if (types_is_float(t)) {
        args[0] = t->kind == TYPE_F64 ? value
                                      : format_cast(c, value, TYPE_NAME_F64);
        args[1] = format_truth(c, pos, t->kind == TYPE_F32);
        args[2] = format_number(c, pos,
                                spec->precision >= 0 ? spec->precision
                                : spec->kind != 0    ? 6
                                                     : -1);
        args[3] = format_truth(c, pos, spec->kind == 'e');
        args[4] = format_number(c, pos, width);
        args[5] = format_side(c, pos, spec->align, SIDE_RIGHT);
        args[6] = format_truth(c, pos, spec->zero);
        return format_put(c, pos, FORMAT_REAL, args, 7);
    }
    if (t->kind != TYPE_STR &&
        (spec->align != 0 || spec->zero || spec->width >= 0 ||
         spec->precision >= 0 || spec->kind != 0)) {
        sema_error_at(c, part->pos, "a format specification stands on a "
                      "number or a `str`, and this is a `%s`", sema_tn(t));
        return NULL;
    }
    args[0] = value;
    if (t->kind == TYPE_STR) {
        if (width == 0) {
            return format_put(c, pos, FORMAT_TEXT, args, 1);
        }
        args[1] = format_number(c, pos, width);
        args[2] = format_side(c, pos, spec->align, SIDE_LEFT);
        return format_put(c, pos, FORMAT_FIELD, args, 3);
    }
    if (t->kind == TYPE_BOOL || t->kind == TYPE_CHAR) {
        return format_put(c, pos, t->kind == TYPE_BOOL ? FORMAT_TRUTH
                                                       : FORMAT_LETTER,
                          args, 1);
    }
    if (t->kind == TYPE_ENUM) {
        args[0] = format_cast(c, value, TYPE_NAME_INT);
        args[1] = enum_names(c, pos, t);
        return format_put(c, pos, FORMAT_NAME, args, 2);
    }
    /* DESIGN: an object gives its text as a `str` until step B11 gives
       `Object.to_text` the sink of W-5, which needs the interface pointers
       of step B6. */
    if (format_object(t)) {
        args[0] = format_call(c, format_field(c, value, ROOT_TO_TEXT), NULL,
                              0);
        return format_put(c, pos, FORMAT_TEXT, args, 1);
    }
    sema_error_at(c, pos, "`%s` does not meet `" LANG_TEXT "`", sema_tn(t));
    return NULL;
}

/* Check the value of one `{expr}`, bind it to `<value>` in a scope of
   its own, and check the call that writes it. */
static bool check_format_value(struct checker *c, struct format_part *part)
{
    struct type *t = sema_check_expr(c, part->value, NULL);
    struct scope scope;

    if (sema_is_error(t)) {
        return false;
    }
    sema_enter_scope(c, &scope);
    part->bound = sema_declare(c, SYMBOL_LOCAL, &sema_hidden_value,
                               part->value->pos,
                               "`%.*s` is already declared");
    part->bound->type = t;
    part->value_call = format_value_call(c, part, t);
    sema_leave_scope(c, &scope);
    return part->value_call != NULL;
}

/* The parts of an `f"..."`, the body of its anonymous function. */
static struct type *check_format_body(struct checker *c, struct expr *e)
{
    bool ok = true;
    size_t i;

    for (i = 0; i < e->as.format.count; i++) {
        struct format_part *part = &e->as.format.parts[i];
        if (part->text.length > 0) {
            struct expr *text = sema_new_node(c, EXPR_STRING, part->pos);
            text->as.text = part->text;
            text->spelling = part->text;
            part->text_call = format_put(c, part->pos, FORMAT_TEXT, &text, 1);
            ok = part->text_call != NULL && ok;
        }
        if (part->value != NULL) {
            ok = check_format_value(c, part) && ok;
        }
    }
    return ok ? sema_builtin(c, TYPE_VOID) : sema_builtin(c, TYPE_ERROR);
}

/* The anonymous function `fn(<out>) { parts }` of the literal e, whose
   parts move into the node of its body. */
static struct expr *format_closure(struct checker *c, struct expr *e)
{
    struct expr *closure = sema_new_node(c, EXPR_FN, e->pos);
    struct expr *body = sema_new_node(c, EXPR_FORMAT, e->pos);
    struct item *it = arena_alloc(c->arena, sizeof *it);
    struct stmt *s = arena_alloc(c->arena, sizeof *s);

    body->as.format = e->as.format;
    body->as.format.body = true;
    body->spelling = e->spelling;
    e->as.format.parts = NULL;
    e->as.format.count = 0;
    s->kind = STMT_EXPR;
    s->pos = e->pos;
    s->as.expr = body;
    it->kind = ITEM_FN;
    it->pos = e->pos;
    it->name_pos = e->pos;
    it->name.text = "fn";
    it->name.length = 2;
    it->is_format = true;
    it->param_count = 1;
    it->params = types_alloc_array(c->arena, 1, sizeof *it->params);
    it->params[0].name = hidden_out;
    it->params[0].pos = e->pos;
    it->body = arena_alloc(c->arena, sizeof *it->body);
    it->body->pos = e->pos;
    it->body->end = e->pos;
    it->body->stmts = types_alloc_array(c->arena, 1, sizeof *it->body->stmts);
    it->body->stmts[0] = s;
    it->body->count = 1;
    closure->as.fn = it;
    return closure;
}

/* DESIGN: an `f"..."` outside the place of a `Format` gives heap text, as it
   did before step L2, through a call of `anti.text.format`. The checker
   writes it until the programs of tests/ call `text.format` themselves.
   W-1 then refuses the literal there. */
static struct type *check_format_text(struct checker *c, struct expr *e)
{
    static const struct name module = {TEXT_MODULE, sizeof TEXT_MODULE - 1};
    struct symbol *fn;
    struct expr *literal;
    struct expr *callee;

    if (c->ctx.function == NULL) {
        sema_error_at(c, e->pos, "%s is not a constant expression",
                      sema_format_name(e));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sema_find_library(c, &module) == NULL) {
        sema_error_at(c, e->pos, "an `f\"...\"` stands as an argument at a "
                      "parameter of type `" LANG_FORMAT "`");
        return sema_builtin(c, TYPE_ERROR);
    }
    fn = sema_std_function(c, e->pos, "an `f\"...\"` calls", &module,
                           TEXT_FORMAT, 1);
    if (fn == NULL || !types_is_format(fn->type->params[0])) {
        return sema_builtin(c, TYPE_ERROR);
    }
    literal = arena_alloc(c->arena, sizeof *literal);
    *literal = *e;
    callee = format_callee(c, e->pos, fn);
    if (sema_is_error(sema_check_expr(c, literal, fn->type->params[0]))) {
        return sema_builtin(c, TYPE_ERROR);
    }
    *e = *format_call(c, callee, &literal, 1);
    e->type = fn->type->result;
    return e->type;
}

/* The type of an `f"..."` where the program expects expected. */
static struct type *check_format(struct checker *c, struct expr *e,
                                 struct type *expected)
{
    const struct symbol *held;
    struct type *form;
    struct type *got;

    if (e->as.format.body) {
        return check_format_body(c, e);
    }
    if (expected == NULL || !types_is_format(expected)) {
        return check_format_text(c, e);
    }
    /* The code takes the sink first, as every function of `Format` that
       writes a part does. The closure takes the sink and finds its
       context. */
    held = format_function(c, e->pos, FORMAT_HELD, 2);
    if (held == NULL) {
        return sema_builtin(c, TYPE_ERROR);
    }
    form = types_fn_form(c->types,
                         types_fn(c->types, held->type->params, 1,
                                  sema_builtin(c, TYPE_VOID)),
                         true);
    e->as.format.closure = format_closure(c, e);
    got = sema_check_expr(c, e->as.format.closure, form);
    return sema_require(c, e->as.format.closure, got, form)
               ? expected
               : sema_builtin(c, TYPE_ERROR);
}

/* Make the `str` e the format value of its bytes. The `str` is computed
   where the argument stands, once, and `Format.held` writes it. */
static bool format_of_text(struct checker *c, struct expr *e,
                           struct type *format)
{
    struct symbol *held = format_function(c, e->pos, FORMAT_HELD, 2);
    struct expr *text;

    if (held == NULL) {
        return false;
    }
    text = arena_alloc(c->arena, sizeof *text);
    *text = *e;
    memset(e, 0, sizeof *e);
    e->kind = EXPR_FORMAT;
    e->pos = text->pos;
    e->type = format;
    e->as.format.text = text;
    e->as.format.writer = format_callee(c, text->pos, held);
    return true;
}

/* The kinds of an expression */

/* Whether name is a type name of `anti.lang`, or a C type that an import
   of `anti.c` lists. No scope holds either, since the parser resolves
   both. */
static bool names_a_type(const struct checker *c, const struct name *name)
{
    size_t i;
    size_t j;

    if (types_find_name(name->text, name->length) != TYPE_NAME_NONE) {
        return true;
    }
    if (types_find_c_name(name->text, name->length) == TYPE_NAME_NONE) {
        return false;
    }
    for (i = 0; i < c->module->import_count; i++) {
        const struct import *imp = &c->module->imports[i];
        for (j = 0; j < imp->name_count; j++) {
            if (sema_name_is(&imp->module, C_MODULE) &&
                types_same_name(&imp->names[j].name, name)) {
                return true;
            }
        }
    }
    return false;
}

/* A name that stands as a value. */
static struct type *check_name(struct checker *c, struct expr *e)
{
    struct symbol *sym;

    /* T210 of docs/audit/tests-findings.md: `graphics.PINK.fade(0.5)`
       checks `graphics.PINK` twice, and the second check reads the name
       that the first wrote. */
    sym = e->qualified ? e->symbol : sema_lookup(c, &e->as.name);
    e->symbol = sym;
    if (sym == NULL && sema_later_enum_value(c, e)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sym == NULL && names_a_type(c, &e->as.name)) {
        sema_error_at(c, e->pos, "`%.*s` is a type, not a value",
                      (int)e->as.name.length, e->as.name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sym == NULL) {
        sema_error_at(c, e->pos, "unknown name `%.*s`",
                      (int)e->as.name.length,
                      e->as.name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sym->kind == SYMBOL_STRUCT) {
        sema_error_at(c, e->pos, "`%.*s` is a type, not a value",
                      (int)e->as.name.length, e->as.name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sym->kind == SYMBOL_MODULE) {
        sema_error_at(c, e->pos, "`%.*s` is a module, not a value",
                      (int)e->as.name.length, e->as.name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: a generic function names a copy where it is called,
       since the arguments of the call give its type arguments. A
       name of one anywhere else names no function. */
    if (sym->kind == SYMBOL_FN && sym->item != NULL &&
        sym->item->type_param_count > 0 && c->callee != e) {
        sema_error_at(c, e->pos, "`%.*s` is generic, and names a function "
                      "where it is called", (int)e->as.name.length,
                      e->as.name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->type_arg_count > 0 && c->callee != e) {
        sema_refuse_type_args(c, e, &e->as.name);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (c->callee != e && sym->kind == SYMBOL_FN) {
        char shown[128];
        text_format(shown, sizeof shown, "%.*s", (int)e->as.name.length,
                    e->as.name.text);
        if (sema_refuse_own_value(c, e->pos, shown, sym, sym->type)) {
            return sema_builtin(c, TYPE_ERROR);
        }
    }
    /* A local of another frame is a variable an anonymous function
       captures. */
    if ((sym->kind == SYMBOL_LOCAL || sym->kind == SYMBOL_PARAM) &&
        sym->frame != NULL && sym->frame != c->ctx.function) {
        sema_capture(c, sym);
    }
    if (sym->kind == SYMBOL_EXTERN_FN && sym->variadic) {
        sema_error_at(c, e->pos,
                      "a variadic function has no function pointer "
                      "type");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sym->caught && sym->moved_into != NULL) {
        sema_error_at(c, e->pos, "`%.*s` has moved into `%.*s` and is not "
                      "named after it", (int)e->as.name.length,
                      e->as.name.text, (int)sym->moved_into->name.length,
                      sym->moved_into->name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A local declared inside the block of a `defer` lives in it
       alone, so no exit of the function names it, by T201 of
       docs/audit/tests-findings.md. */
    if ((sym->kind == SYMBOL_LOCAL || sym->kind == SYMBOL_PARAM) &&
        c->deferring > sym->deferring) {
        sym->deferred = true;
    }
    if (sema_is_module_variable(sym) &&
        ((sym->type == NULL && sym->item != NULL &&
          !sema_module_variable(c, sym)) ||
         sema_refuse_worker_variable(c, e->pos, &e->as.name))) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sym->kind == SYMBOL_CONST && sym->type == NULL) {
        struct const_value v;
        if (!sema_eval_const(c, e, &v)) {
            return sema_builtin(c, TYPE_ERROR);
        }
    }
    /* A closure may run after the variable has changed, so a
       captured variable keeps its declared type. The parts of an
       `f"..."` run while the call it stands in does, so they read what
       the check before the call proved. The name of an
       `if let` that its block never assigns holds its value
       wherever the block reaches. */
    if (sym->type != NULL && types_is_nullable(sym->type) &&
        (sema_reads_in_place(c, sym) || sym->steady)) {
        struct type *proved = sema_narrowed_type(c, sym);
        if (proved != NULL) {
            return proved;
        }
    }
    return sym->type != NULL ? sym->type : sema_builtin(c, TYPE_ERROR);
}

/* DESIGN: by `K-3` of docs/v2-spec.md the body of a worker, and a
   function literal inside it, names no module variable. A function that
   a worker calls may, and `K-9` makes no claim about it. */
bool sema_refuse_worker_variable(struct checker *c, struct pos pos,
                                 const struct name *name)
{
    const struct item *body = c->ctx.function;

    while (body != NULL && body->enclosing != NULL) {
        body = body->enclosing;
    }
    if (body == NULL || !body->worker) {
        return false;
    }
    sema_error_at(c, pos, "a worker does not name the module variable `%.*s`",
                  (int)name->length, name->text);
    return true;
}

/* `e[i]`, through the `index` hook or into an array, a slice, a
   pointer or a `str`. */
static struct type *check_index(struct checker *c, struct expr *e,
                               struct type *expected)
{
    struct type *t;

    t = sema_check_expr(c, e->as.index.base, NULL);
    /* DESIGN: `e[i]` on a type with the `index` hook is the call
       `e.index(i)`, and the index takes the type the hook names. The checker writes the call, so
       lowering and the later passes see an ordinary call and no
       second form of an index. */
    if (!sema_is_error(t) && sema_hook(t, LANG_HOOK_INDEX) != NULL) {
        struct expr *index = e->as.index.index;
        *e = *sema_hook_call(c, e->as.index.base, LANG_HOOK_INDEX, &index, 1);
        return sema_check_expr(c, e, expected);
    }
    if (!sema_is_error(t) && t->kind == TYPE_PARAM) {
        return sema_param_index(c, e, t, false);
    }
    if (!sema_require(c, e->as.index.index,
                      sema_check_expr(c, e->as.index.index,
                                      sema_builtin(c, TYPE_I64)),
                      sema_builtin(c, TYPE_I64)) || sema_is_error(t)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    switch (t->kind) {
    case TYPE_ARRAY:
        if (sema_index_outside(c, e->as.index.index, t)) {
            return sema_builtin(c, TYPE_ERROR);
        }
        return t->element;
    case TYPE_SLICE:
        return t->element;
    case TYPE_POINTER:
        if (types_is_interface_pointer(t)) {
            sema_error_at(c, e->pos, "cannot index `%s`", sema_tn(t));
            return sema_builtin(c, TYPE_ERROR);
        }
        return sema_usable_pointer(c, e->as.index.base, t)->element;
    case TYPE_STR:
        return sema_builtin(c, TYPE_U8);
    default:
        sema_error_at(c, e->pos, "cannot index `%s`", sema_tn(t));
        return sema_builtin(c, TYPE_ERROR);
    }
}

/* `T { ... }`, of a struct, a union or a class. */
static struct type *check_struct_lit(struct checker *c, struct expr *e,
                                    struct type *expected)
{
    struct type *t;
    struct symbol *sym;
    struct name *name = &e->as.struct_lit.name;
    struct type **given = NULL;

    if (e->as.struct_lit.module.length > 0) {
        t = sema_imported_struct(c, &e->as.struct_lit.module, name, e->pos);
        if (sema_is_error(t)) {
            return t;
        }
    } else {
        sym = sema_module_find(c, name);
        if (sym == NULL &&
            (t = types_declared(c->types, name, true)) != NULL) {
            /* A type the compiler declares. */
        } else if (sym == NULL || sym->kind != SYMBOL_STRUCT) {
            sema_error_at(c, e->pos, "unknown struct `%.*s`",
                          (int)name->length, name->text);
            return sema_builtin(c, TYPE_ERROR);
        } else {
            t = sym->type;
        }
    }
    if (t->kind == TYPE_STRUCT && sema_generic_open(c, e, t, expected)) {
        struct type *inferred = sema_infer_literal(c, e, t, &given);
        if (inferred != NULL) {
            t = inferred;
        }
    }
    if (given == NULL || sema_is_error(t) || t->type_param_count > 0) {
        t = sema_generic_named(c, e, t, name, expected);
    }
    if (sema_is_error(t)) {
        return t;
    }
    if (types_is_format(t)) {
        sema_error_at(c, e->pos, "an `f\"...\"` or a `str` makes a `"
                      LANG_FORMAT "`, and no literal does");
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A type parameter is stored, copied, passed on and measured
       alone, and its fields are those of each argument, so no body
       writes a literal of it, by T080 of
       docs/audit/tests-findings.md. */
    if (t->kind == TYPE_PARAM) {
        sema_error_at(c, e->pos, "`%s` is a type parameter, and a "
                      "literal names a type the body knows", sema_tn(t));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sema_refuse_interface_value(c, e->pos, t) ||
        sema_refuse_abstract_value(c, e->pos, "a literal", t)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A copy that a refused chain of copies left unfilled has no
       fields, and the refusal is the one message, by T096 of
       docs/audit/tests-findings.md. */
    if (t->generic != NULL && t->unfilled && c->copy_refused) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (t->is_union && e->as.struct_lit.field_count != 1) {
        sema_error_at(c, e->pos,
                      "a literal of union `%s` names exactly one "
                      "field", sema_tn(t));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (t->kind == TYPE_CLASS) {
        struct struct_field *flat;
        size_t count = sema_chain_fields(t, NULL);
        flat = types_alloc_array(c->arena, count + 1, sizeof *flat);
        sema_chain_fields(t, flat);
        return sema_check_field_inits(c, e, flat, count, sema_tn(t), false)
                   ? t
                   : sema_builtin(c, TYPE_ERROR);
    }
    c->field_given = given;
    return sema_check_field_inits(c, e, t->fields, t->field_count,
                                  sema_tn(t), t->is_union)
               ? t
               : sema_builtin(c, TYPE_ERROR);
}

/* DESIGN: R083 of "Answers of 2026-10-18". A function deletes or
   destroys only what it received as `own`. A parameter without `own`
   belongs to the caller, as `p` and as `&p`. A part of any other value is
   the business of its owner, whose `own` fields the program may end.
   Returns whether the operand of e is refused. */
static bool refuse_ending(struct checker *c, const struct expr *e,
                          const char *what)
{
    const struct expr *place = e->as.object.operand;

    if (place->kind == EXPR_UNARY && place->as.unary.op == TOKEN_AMP) {
        place = place->as.unary.operand;
    }
    if (place->kind == EXPR_NAME && place->symbol != NULL &&
        place->symbol->kind == SYMBOL_PARAM && !place->symbol->own_param) {
        sema_error_at(c, place->pos, "`%.*s` belongs to the caller, so `%s` "
                      "does not take it. Mark it `own` to take it over",
                      (int)place->symbol->name.length,
                      place->symbol->name.text, what);
        return true;
    }
    return false;
}

/* DESIGN: `delete` runs the destruct chain and frees the object.
   `dup(x)` of a value of a type parameter and `destroy(p)` of a name of a
   pointer to one are the least of the two forms that step D12b of sprint
   2 of v2 removes. The generic collections of `anti.collection` copy an
   element and tear one down in place through them while a value may own
   something, and nothing else takes either form. */
/* The place a `delete` of the error a handler binds moves it into, which
   the messages of sema_move_caught name. */
static const struct symbol delete_symbol = {.name = {"delete", 6}};

static struct type *check_object(struct checker *c, struct expr *e)
{
    struct type *t;
    bool stray;
    const char *what = e->as.object.op == TOKEN_DUP      ? "dup"
                       : e->as.object.op == TOKEN_DELETE ? "delete"
                                                         : "destroy";
    bool was = c->ending_object;
    c->ending_object = e->as.object.op == TOKEN_DELETE &&
                       e->as.object.operand->kind == EXPR_UNARY &&
                       e->as.object.operand->as.unary.op == TOKEN_AMP;
    t = sema_check_expr(c, e->as.object.operand, NULL);
    c->ending_object = was;
    if (sema_is_error(t)) {
        return t;
    }
    /* `dup(x)` copies the value of a type parameter. A copy of the
       generic copies a class value with its copy, an owning struct part
       by part and a pointer by its address. */
    stray = e->as.object.from != NULL &&
            !ast_object_takes_from(e->as.object.op);
    if (stray) {
        sema_error_at(c, e->as.object.from->pos, "`%s` takes 1 argument, "
                      "found 2", what);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->as.object.op == TOKEN_DUP) {
        if (t->kind != TYPE_PARAM) {
            sema_error_at(c, e->pos, "`dup` copies a value of a type "
                          "parameter alone");
            return sema_builtin(c, TYPE_ERROR);
        }
        return t;
    }
    if (e->as.object.op == TOKEN_DESTROY &&
        (t->kind != TYPE_POINTER || t->element->kind != TYPE_PARAM)) {
        sema_error_at(c, e->pos, "`destroy` takes a pointer to a type "
                      "parameter alone");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->as.object.op == TOKEN_DESTROY &&
        e->as.object.operand->kind != EXPR_NAME) {
        sema_error_at(c, e->as.object.operand->pos, "`destroy` takes the "
                      "pointer by its name");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->as.object.from != NULL && !sema_check_object_from(c, e, what)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* `delete` reads the table of the object, so it needs a pointer the
       program has checked. A `?T` of a value that may be `none` has had
       its one message. */
    if (types_is_nullable(t) && t->kind == TYPE_OPTIONAL) {
        sema_error_may_be_none(c, e->as.object.operand, t);
        return sema_builtin(c, TYPE_ERROR);
    }
    t = sema_usable_pointer(c, e->as.object.operand, t);
    /* DESIGN: `delete(e)` of the error a handler binds ends the
       handler's copy, as a move into an `own` parameter does, so the
       delete that every exit of the handler runs passes over it. It is
       refused where that move is, and the error is not named after it,
       by T207 of docs/audit/tests-findings.md. */
    if (e->as.object.op == TOKEN_DELETE &&
        e->as.object.operand->kind == EXPR_NAME &&
        e->as.object.operand->symbol != NULL &&
        e->as.object.operand->symbol->caught &&
        !sema_move_caught(c, &delete_symbol, e->as.object.operand)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* `destroy(p)` tears down the value that p points at in place. In
       a copy of the generic a class value runs its teardown, an owning
       struct or tuple goes part by part, and a value that owns nothing
       is left alone. */
    if (e->as.object.op == TOKEN_DESTROY) {
        return refuse_ending(c, e, what) ? sema_builtin(c, TYPE_ERROR)
                                         : sema_builtin(c, TYPE_VOID);
    }
    if (t->kind != TYPE_POINTER || (t->element->kind != TYPE_CLASS &&
                                    t->element->kind != TYPE_INTERFACE)) {
        sema_error_at(c, e->as.object.operand->pos,
                      "`%s` needs a class pointer, found `%s`", what,
                      sema_tn(t));
        return sema_builtin(c, TYPE_ERROR);
    }
    return refuse_ending(c, e, what) ? sema_builtin(c, TYPE_ERROR)
                                     : sema_builtin(c, TYPE_VOID);
}

static struct type *check_expr_inner(struct checker *c, struct expr *e,
                                     struct type *expected)
{
    struct type *t;
    size_t i;

    switch (e->kind) {
    case EXPR_INT:
        return integer_literal(c, e, e, false, expected);
    case EXPR_FLOAT:
        return float_literal(c, e, e, expected);
    case EXPR_CHAR:
        return sema_builtin(c, TYPE_CHAR);
    case EXPR_STRING:
        return sema_builtin(c, TYPE_STR);
    case EXPR_BYTES:
        return types_slice(c->types, sema_builtin(c, TYPE_U8));
    case EXPR_BOOL:
        return sema_builtin(c, TYPE_BOOL);
    case EXPR_NONE:
        /* `none` has type `?*T` for every T, and the context names the
           T. A `*T` there is the one type that cannot hold it. */
        if (expected != NULL &&
            (expected->kind == TYPE_POINTER || expected->kind == TYPE_FN) &&
            !expected->nullable) {
            sema_error_at(c, e->pos, "`%s` cannot hold `none`",
                          sema_tn(expected));
            return sema_builtin(c, TYPE_ERROR);
        }
        if (expected != NULL && (expected->kind == TYPE_POINTER ||
                                 expected->kind == TYPE_FN)) {
            return expected;
        }
        /* A `?T` holds `none`, and a value of any other type does not. */
        if (expected != NULL && expected->kind == TYPE_OPTIONAL) {
            return expected;
        }
        if (expected != NULL && !sema_is_error(expected) &&
            expected->kind != TYPE_PARAM) {
            sema_error_at(c, e->pos, "`%s` cannot hold `none`",
                          sema_tn(expected));
            return sema_builtin(c, TYPE_ERROR);
        }
        if (expected == NULL || !sema_is_error(expected)) {
            sema_error_at(c, e->pos,
                          "`none` needs a type that may be `none` from its "
                          "context");
        }
        return sema_builtin(c, TYPE_ERROR);
    case EXPR_NAME:
        t = check_name(c, e);
        /* W-2: a parameter of type `Format` is an argument again or the
           value `write` is called on, and stands nowhere else. */
        if (types_is_format(t) && c->format_written != e &&
            (expected == NULL || !types_is_format(expected))) {
            sema_error_at(c, e->pos, "`%.*s` is a `" LANG_FORMAT "`, which is "
                          "passed on as an argument or written with "
                          "`%.*s.write(out)`", (int)e->as.name.length,
                          e->as.name.text, (int)e->as.name.length,
                          e->as.name.text);
            return sema_builtin(c, TYPE_ERROR);
        }
        return t;
    case EXPR_UNARY:
        return check_unary(c, e, expected);
    case EXPR_FN:
        return sema_check_anonymous(c, e, expected);
    case EXPR_BINARY:
        return sema_check_binary(c, e, expected);
    case EXPR_CAST:
        return check_cast(c, e);
    case EXPR_CALL:
        if (e->as.call.callee->kind == EXPR_FIELD && check_collect(c, e)) {
            return e->type != NULL ? e->type : sema_builtin(c, TYPE_ERROR);
        }
        return sema_check_call(c, e, expected);
    case EXPR_COLLECT:
        return e->type != NULL ? e->type : sema_builtin(c, TYPE_ERROR);
    case EXPR_HERE:
        t = sema_location_type(c, e->pos);
        return t != NULL ? t : sema_builtin(c, TYPE_ERROR);
    case EXPR_FORMAT:
        return check_format(c, e, expected);
    case EXPR_PATTERN:
        return sema_check_pattern(c, e, expected);
    case EXPR_INDEX:
        return check_index(c, e, expected);
    case EXPR_SLICE: {
        struct type *index = sema_builtin(c, TYPE_I64);
        bool ok;
        t = sema_check_expr(c, e->as.slice.base, NULL);
        ok = sema_require(c, e->as.slice.low,
                          sema_check_expr(c, e->as.slice.low, index), index);
        ok = sema_require(c, e->as.slice.high,
                          sema_check_expr(c, e->as.slice.high, index),
                          index) && ok;
        if (!ok || sema_is_error(t)) {
            return sema_builtin(c, TYPE_ERROR);
        }
        if (t->kind == TYPE_ARRAY) {
            if (!sema_is_place(e->as.slice.base)) {
                sema_error_at(c, e->pos, "slicing an array needs a place");
                return sema_builtin(c, TYPE_ERROR);
            }
            sema_mark_address_taken(e->as.slice.base);
            return types_slice(c->types, t->element);
        }
        if (t->kind == TYPE_SLICE) {
            return t;
        }
        if (t->kind == TYPE_STR) {
            return types_slice(c->types, sema_builtin(c, TYPE_U8));
        }
        sema_error_at(c, e->pos, "cannot slice `%s`", sema_tn(t));
        return sema_builtin(c, TYPE_ERROR);
    }
    case EXPR_FIELD:
        return sema_check_field(c, e);
    case EXPR_STRUCT_LIT:
        return check_struct_lit(c, e, expected);
    case EXPR_SLICE_LIT: {
        struct struct_field fields[2];
        struct type *element = sema_resolve_type(c, e->as.slice_lit.element);
        if (sema_is_error(element)) {
            return element;
        }
        t = types_slice(c->types, element);
        memset(fields, 0, sizeof fields);
        fields[0].name.text = "ptr";
        fields[0].name.length = 3;
        /* DESIGN: the `ptr` of a slice is `?*T`. A slice of no
           elements holds no address, and `[]T { ptr: none, len: 0 }` is
           how a program writes one. */
        fields[0].type = types_pointer_nullable(c->types, element);
        fields[1].name.text = "len";
        fields[1].name.length = 3;
        fields[1].type = sema_builtin(c, TYPE_I64);
        return sema_check_field_inits(c, e, fields, 2, sema_tn(t), false)
                   ? t
                   : sema_builtin(c, TYPE_ERROR);
    }
    case EXPR_ARRAY_LIT: {
        struct type *element = expected != NULL && expected->kind == TYPE_ARRAY
                                   ? expected->element
                                   : NULL;
        bool ok = true;
        for (i = 0; i < e->as.array_lit.count; i++) {
            struct expr *item = e->as.array_lit.elements[i];
            struct type *it = sema_check_expr(c, item, element);
            if (element == NULL) {
                element = it;
            } else {
                ok = sema_require(c, item, it, element) && ok;
            }
            /* DESIGN: an owning local moves into an array literal, as
               into a tuple, by R079 of "Rules of 2026-10-13". */
            if (!sema_literal_moves(item)) {
                sema_refuse_owned_copy(c, item, it);
            }
        }
        if (!ok || sema_is_error(element)) {
            return sema_builtin(c, TYPE_ERROR);
        }
        t = types_array(c->types, element, e->as.array_lit.count);
        for (i = 0; i < e->as.array_lit.count; i++) {
            sema_move_into_literal(c, e->as.array_lit.elements[i],
                                   sema_tn(t));
        }
        return t;
    }
    /* `(a, b)` builds a tuple of the types of its elements. A context
       that names a tuple of the same count gives each element its type.
       An integer literal in a tuple so takes the type it is written
       into. */
    case EXPR_TUPLE: {
        struct type **elements =
            types_alloc_array(c->arena, e->as.tuple.count, sizeof *elements);
        const struct type *want =
            expected != NULL && expected->kind == TYPE_TUPLE &&
                    expected->param_count == e->as.tuple.count
                ? expected
                : NULL;
        bool ok = true;
        for (i = 0; i < e->as.tuple.count; i++) {
            struct expr *item = e->as.tuple.elements[i];
            struct type *element =
                want != NULL ? want->params[i] : NULL;
            elements[i] = sema_check_expr(c, item, element);
            /* An element holds a value, as a `let` does, by Q6 of
               "Answers of 2026-11-10" in docs/decisions.md: a call of
               `void` gives none, and an abstract class has no complete
               one. The context names no such element type, since a
               declaration refuses it. The `let` that takes the literal
               refuses an abstract element itself, as its local. */
            if (element == NULL && !sema_is_error(elements[i]) &&
                elements[i]->kind == TYPE_VOID) {
                sema_require(c, item, elements[i], sema_builtin(c, TYPE_I64));
                elements[i] = sema_builtin(c, TYPE_ERROR);
            } else if (e != c->let_value &&
                       sema_refuse_abstract_value(c, item->pos, "a tuple",
                                                  elements[i])) {
                elements[i] = sema_builtin(c, TYPE_ERROR);
            }
            if (element != NULL) {
                ok = sema_require(c, item, elements[i], element) && ok;
                elements[i] = element;
            }
            if (!sema_literal_moves(item)) {
                sema_refuse_owned_copy(c, item, elements[i]);
            }
            ok = ok && !sema_is_error(elements[i]);
        }
        if (!ok) {
            return sema_builtin(c, TYPE_ERROR);
        }
        t = types_tuple(c->types, elements, e->as.tuple.count);
        for (i = 0; i < e->as.tuple.count; i++) {
            sema_move_into_literal(c, e->as.tuple.elements[i], sema_tn(t));
        }
        return t;
    }
    case EXPR_ARRAY_REPEAT: {
        struct type *element = expected != NULL && expected->kind == TYPE_ARRAY
                                   ? expected->element
                                   : NULL;
        t = sema_check_expr(c, e->as.array_repeat.value, element);
        /* The repeat form writes one value into every element, which
           gives what it owns one owner per element. */
        if (!sema_is_error(t) && sema_type_owns(t)) {
            sema_error_at(c, e->as.array_repeat.value->pos, "`%s` %s, and "
                          "the repeat form copies one value into every "
                          "element", sema_tn(t), sema_owns_phrase(t));
        }
        /* The value takes the element type of its context, as each
           value of `[a, b]` does: a T where a `?T` is expected, or a
           pointer to a class where a pointer to its interface is. */
        if (element != NULL && !sema_is_error(t)) {
            if (!sema_require(c, e->as.array_repeat.value, t, element)) {
                return sema_builtin(c, TYPE_ERROR);
            }
            t = element;
        }
        return sema_array_of(c, e->as.array_repeat.count, t);
    }
    case EXPR_ALLOC:
        /* DESIGN: `alloc T { ... }` allocates one object and writes the
           literal into it, so its type is the type of the literal. */
        if (e->as.alloc.value != NULL) {
            /* `alloc T(args)` puts the object on the heap and runs its
               `construct` with the arguments. */
            if (e->as.alloc.value->kind == EXPR_CALL) {
                e->as.alloc.value->as.call.on_heap = true;
                t = sema_check_expr(c, e->as.alloc.value, expected);
                /* The call reported its own mistake. */
                if (sema_is_error(t)) {
                    return t;
                }
                if (e->as.alloc.value->as.call.builds == NULL) {
                    sema_error_at(c, e->as.alloc.value->pos,
                                  "`alloc` of one object takes a literal or a "
                                  "class with arguments");
                    return sema_builtin(c, TYPE_ERROR);
                }
                return t;
            }
            if (e->as.alloc.value->kind != EXPR_STRUCT_LIT) {
                sema_error_at(c, e->as.alloc.value->pos,
                              "`alloc` of one object takes a literal");
                return sema_builtin(c, TYPE_ERROR);
            }
            t = sema_check_expr(c, e->as.alloc.value, NULL);
            if (sema_is_error(t)) {
                return t;
            }
            return types_pointer(c->types, t);
        }
        t = sema_resolve_type(c, e->as.alloc.type);
        if (!sema_require(c, e->as.alloc.count,
                          sema_check_expr(c, e->as.alloc.count,
                                          sema_builtin(c, TYPE_I64)),
                          sema_builtin(c, TYPE_I64)) || sema_is_error(t)) {
            return sema_builtin(c, TYPE_ERROR);
        }
        if (sema_refuse_abstract_value(c, e->pos, "`alloc`", t)) {
            return sema_builtin(c, TYPE_ERROR);
        }
        /* DESIGN: `alloc(T, n)` gives `?*T`, because it is `malloc` and
           `malloc` gives none when the memory is not there. `alloc T { }`
           and `alloc T(args)` give `*T`: out of memory is fatal there. */
        return types_pointer_nullable(c->types, t);
    case EXPR_FREE:
        t = sema_check_expr(c, e->as.free_pointer, NULL);
        if (!sema_is_error(t) && (t->kind != TYPE_POINTER ||
                                  types_is_interface_pointer(t))) {
            sema_error_at(c, e->as.free_pointer->pos,
                          "`free` needs a pointer, found `%s`", sema_tn(t));
            return sema_builtin(c, TYPE_ERROR);
        }
        return sema_is_error(t) ? t : sema_builtin(c, TYPE_VOID);
    case EXPR_OBJECT:
        return check_object(c, e);
    case EXPR_SIZE_OF:
        t = sema_resolve_type(c, e->as.size_of);
        return sema_is_error(t) ? t : sema_builtin(c, TYPE_I64);
    }
    return sema_builtin(c, TYPE_ERROR);
}

/* DESIGN: a literal where a `?T` is expected is a T, which then passes
   as the `?T` that holds it. It takes its type from the T, so `0` where a
   `?u8` stands is a `u8`. Every other expression keeps the `?T`, which
   `none`, `??` and a handler that yields read. */
static struct type *value_expected(const struct expr *e,
                                   struct type *expected)
{
    if (expected == NULL || expected->kind != TYPE_OPTIONAL) {
        return expected;
    }
    switch (e->kind) {
    case EXPR_INT:
    case EXPR_FLOAT:
    case EXPR_CHAR:
    case EXPR_STRING:
    case EXPR_BYTES:
    case EXPR_BOOL:
    case EXPR_UNARY:
    case EXPR_STRUCT_LIT:
    case EXPR_TUPLE:
    case EXPR_SLICE_LIT:
    case EXPR_ARRAY_LIT:
    case EXPR_ARRAY_REPEAT:
    case EXPR_FORMAT:
        return value_expected(e, expected->element);
    default:
        return expected;
    }
}

/* `try` before e, which is no call. A name is refused by the type it
   was declared with, which a test before it may have narrowed. The mark
   goes, so a second check of e gives no second message, and the `try`
   answers the warning `never-fails` as a `try` before a call does. */
static struct type *refuse_tried(struct checker *c, struct expr *e,
                                 const struct type *t)
{
    const struct type *declared =
        e->kind == EXPR_NAME && e->symbol != NULL ? e->symbol->type : t;

    if (types_is_nullable(declared) || types_is_nullable(t)) {
        sema_refuse_try_on_optional(c, e->tried);
    } else {
        sema_error_at(c, e->tried_after, "`try` stands before a call");
    }
    e->tried.line = 0;
    c->saw_fail = true;
    return sema_builtin(c, TYPE_ERROR);
}

struct type *sema_check_expr(struct checker *c, struct expr *e,
                             struct type *expected)
{
    struct type *t;

    if (e->prechecked) {
        return e->type;
    }
    t = check_expr_inner(c, e, value_expected(e, expected));
    if (e->tried.line != 0 && !sema_is_error(t)) {
        t = refuse_tried(c, e, t);
    }
    e->type = t;
    return t;
}
