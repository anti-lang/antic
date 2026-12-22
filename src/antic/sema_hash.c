/* The checker's part of the default `==` and of hashing. `x.hash()` on a
   type with `operator fn hash` is the call of that function, which the
   call of a method reaches. A type whose every part has `==` or `hash`
   has the default of it, by `T-17` of docs/v2-spec.md, which lowering
   writes from the type. A value of a type parameter has the hook its
   constraints name. */

#include <stdlib.h>
#include <string.h>

#include "sema_checker.h"

static const struct name hash_name = {LANG_HOOK_HASH,
                                      sizeof LANG_HOOK_HASH - 1};

/* The checked call of the function of type t that hashes a value of it
   inside the value x.hash() hashes. The receiver stands for that value
   and is never lowered. Lowering reads the function the callee names,
   and a copy of a generic names its copy there. */
static struct expr *nested_call(struct checker *c, struct pos pos,
                                struct type *t)
{
    struct expr *hole = sema_new_node(c, EXPR_NONE, pos);
    struct expr *at = sema_new_node(c, EXPR_UNARY, pos);
    struct expr *field = sema_new_node(c, EXPR_FIELD, pos);
    struct expr *call = sema_new_node(c, EXPR_CALL, pos);

    hole->type = types_pointer(c->types, t);
    hole->prechecked = true;
    at->as.unary.op = TOKEN_STAR;
    at->as.unary.operand = hole;
    at->type = t;
    at->prechecked = true;
    field->as.field.base = at;
    field->as.field.name = hash_name;
    call->as.call.callee = field;
    call->as.call.args = NULL;
    call->as.call.arg_count = 0;
    if (sema_is_error(sema_check_expr(c, call, NULL))) {
        return NULL;
    }
    return call;
}

/* Append call to the list *calls of *count. */
static void append(struct checker *c, struct expr ***calls, size_t *count,
                   struct expr *call)
{
    struct expr **grown = types_alloc_array(c->arena, *count + 1,
                                            sizeof *grown);

    if (*count > 0) {
        memcpy(grown, *calls, *count * sizeof *grown);
    }
    grown[(*count)++] = call;
    *calls = grown;
}

/* Whether calls holds the call of hook, the hook of type t. The one of a
   base of t that hook replaces is another call. */
static bool holds_call(struct checker *c, struct expr *const *calls,
                       size_t count, struct type *t, const struct item *hook)
{
    const struct expr *call = types_hook_call(calls, count, t);
    const struct type *sig;

    if (call == NULL || hook->symbol == NULL ||
        hook->symbol->type->kind != TYPE_FN) {
        return call != NULL;
    }
    sig = sema_member_type_in(c, hook->symbol->type, hook->owner, t);
    return call->as.call.callee->type->params[0] == sig->params[0];
}

/* Walk the value of type t that the default hash of the call e reaches.
   Give e the call of the `operator fn hash` of every type inside it, once
   per type. One of another signature has its message on the declaration,
   and the call the default hash would make gets none of its own, by T109
   of docs/audit/tests-findings.md. A pointer hashes by its address and
   reaches nothing. walked holds the structs and the tuples walked for e,
   whose calls e holds already. */
static void walk(struct checker *c, struct expr *e, struct type *t,
                 struct ptr_set *walked)
{
    const struct item *hook = sema_operator_item(t, LANG_HOOK_HASH);
    struct expr *call;
    size_t i;

    if (hook != NULL) {
        if (sema_hook_well_formed(hook) &&
            !holds_call(c, e->as.call.hash_calls, e->as.call.hash_count, t,
                        hook) &&
            (call = nested_call(c, e->pos, t)) != NULL) {
            append(c, &e->as.call.hash_calls, &e->as.call.hash_count, call);
        }
        return;
    }
    switch (t->kind) {
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        walk(c, e, t->element, walked);
        return;
    case TYPE_STRUCT:
    case TYPE_TUPLE:
        if (!ptr_set_add(walked, t)) {
            return;
        }
        for (i = 0; i < t->field_count; i++) {
            if (!types_field_is_unit_break(&t->fields[i])) {
                walk(c, e, t->fields[i].type, walked);
            }
        }
        return;
    default:
        return;
    }
}

bool sema_hash_call(struct checker *c, struct expr *e, struct type *t,
                    struct type **result)
{
    struct ptr_set walked;
    struct type *holder;
    bool asked = e->as.call.hashes;

    e->as.call.hashes = false;
    if (t->kind == TYPE_PARAM) {
        /* Without the hook, an interface of the constraints that
           declares `hash` is reached as any function of one. */
        if (!sema_param_has(t, LANG_HOOK_HASH) &&
            sema_param_iface(t, &hash_name) != NULL) {
            return false;
        }
        if (!sema_param_hash(c, e, t)) {
            *result = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        e->type = sema_builtin(c, TYPE_U64);
        *result = e->type;
        return true;
    }
    /* DESIGN: `p.hash()` on a pointer calls the `hash` of what it points
       at, as the call of any function does. A pointer to a type without
       one hashes by its address, by `T-17` of docs/v2-spec.md. */
    if (sema_hook(t, LANG_HOOK_HASH) != NULL) {
        return false;
    }
    /* A type may declare a function of that name, which its call reaches
       before the default hash. In the copy of a generic body the call on
       a `T` asks for the hash, and sema_copies.c marks it. */
    holder = t->kind == TYPE_POINTER ? t->element : t;
    if (!asked && types_has_fields(holder) &&
        sema_find_member(holder, &hash_name) != NULL) {
        return false;
    }
    if (!sema_meets_hook(c, t, LANG_HOOK_HASH)) {
        sema_refuse_default(c, e->pos, LANG_HOOK_HASH, t, LANG_HOOK_HASH);
        *result = sema_builtin(c, TYPE_ERROR);
        return true;
    }
    e->as.call.hashes = true;
    e->as.call.hash_calls = NULL;
    e->as.call.hash_count = 0;
    memset(&walked, 0, sizeof walked);
    walk(c, e, t, &walked);
    ptr_set_free(&walked);
    /* A part with a hook of its own passes by its address. */
    if (e->as.call.hash_count > 0) {
        sema_mark_address_given(e->as.call.callee->as.field.base);
    }
    e->type = sema_builtin(c, TYPE_U64);
    *result = e->type;
    return true;
}

bool sema_is_hash_call(const struct expr *e)
{
    const struct expr *callee = e->as.call.callee;

    return e->kind == EXPR_CALL && e->as.call.arg_count == 0 &&
           callee->kind == EXPR_FIELD &&
           sema_name_is(&callee->as.field.name, LANG_HOOK_HASH) &&
           (e->as.call.hashes ||
            (callee->as.field.base->type != NULL &&
             callee->as.field.base->type->kind == TYPE_PARAM));
}

/* DESIGN: the default hash has no effects where lowering writes it as
   arithmetic, loads and anti_rt_hash_bytes, whose row of the runtime
   functions reads its arguments alone. It has effects, as far as antic
   knows, where a part calls a function: a hook of the program, which
   the list of the call holds, and the hash of a Regex, a function of the
   runtime of the class any. A part of a type parameter is the hook of
   each copy, so a generic counts as having effects. The parts follow
   lower_part_of. */
static bool part_without_effects(const struct type *t);

/* Whether every field of the struct or the tuple t that the hash takes
   has a hash without effects. */
static bool fields_without_effects(const struct type *t)
{
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        if (!types_field_is_unit_break(&t->fields[i]) &&
            !part_without_effects(t->fields[i].type)) {
            return false;
        }
    }
    return true;
}

static bool part_without_effects(const struct type *t)
{
    switch (t->kind) {
    case TYPE_PARAM:
        return false;
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return part_without_effects(t->element);
    case TYPE_STRUCT:
        return !types_is_regex(t) && fields_without_effects(t);
    case TYPE_TUPLE:
        return fields_without_effects(t);
    default:
        /* A number, a `str`, a pointer and a function, which hashes by
           its code. */
        return true;
    }
}

bool sema_hash_without_effects(const struct expr *e)
{
    const struct type *t;

    if (e->kind != EXPR_CALL || !e->as.call.hashes ||
        e->as.call.hash_count > 0) {
        return false;
    }
    t = e->as.call.callee->as.field.base->type;
    return t != NULL && part_without_effects(t);
}

/* The default `==` */

/* The checked call of the `operator fn eq` of type t that compares two
   values of it inside the operands of a default `==`. Lowering reads
   the function the callee names, and a copy of a generic names its copy
   there. */
static struct expr *nested_eq(struct checker *c, struct pos pos,
                              struct type *t)
{
    struct expr *e = sema_new_node(c, EXPR_BINARY, pos);

    e->as.binary.op = TOKEN_EQ;
    e->as.binary.left = sema_stand_in(c, pos, t);
    e->as.binary.right = sema_stand_in(c, pos, t);
    if (sema_is_error(sema_check_expr(c, e, NULL)) || e->kind != EXPR_CALL) {
        return NULL;
    }
    return e;
}

/* Walk the parts of type t that the default `==` e compares. Give e the
   call of the `operator fn eq` of every type inside it, once per type. A
   part without one is walked inside, and a part of a type parameter is
   read again in each copy. walked holds the structs and the tuples walked
   for e. */
static void walk_eq(struct checker *c, struct expr *e, struct type *t,
                    struct ptr_set *walked)
{
    const struct item *hook = sema_operator_item(t, LANG_HOOK_EQ);
    struct expr *call;
    size_t i;

    if (hook != NULL) {
        if (!holds_call(c, e->as.binary.eq_calls, e->as.binary.eq_count, t,
                        hook) &&
            (call = nested_eq(c, e->pos, t)) != NULL) {
            append(c, &e->as.binary.eq_calls, &e->as.binary.eq_count, call);
        }
        return;
    }
    switch (t->kind) {
    case TYPE_STRUCT:
    case TYPE_TUPLE:
        if (!ptr_set_add(walked, t)) {
            return;
        }
        for (i = 0; i < t->field_count; i++) {
            if (!types_field_is_unit_break(&t->fields[i])) {
                walk_eq(c, e, t->fields[i].type, walked);
            }
        }
        return;
    case TYPE_OPTIONAL:
    case TYPE_ARRAY:
        walk_eq(c, e, t->element, walked);
        return;
    default:
        return;
    }
}

const struct struct_field *sema_default_gap(struct checker *c,
                                            const struct type *t,
                                            const char *hook)
{
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        const struct struct_field *f = &t->fields[i];
        if (!types_field_is_unit_break(f) &&
            !sema_meets_hook(c, f->type, hook)) {
            return f;
        }
    }
    return NULL;
}

/* DESIGN: a struct, a tuple, an array and a `?T` get the default of hook,
   `eq` or `hash`, when every part has it, by `T-17` of docs/v2-spec.md. A
   union holds one field and says not which, and a Match holds slices of a
   searched text, so neither has a default. A class has none either, by
   `C-21`. A struct that gives `eq` and no `hash` gets no default hash,
   since its `==` may find two values equal whose parts hash apart. */
static bool has_default(struct checker *c, struct type *t, const char *hook)
{
    switch (t->kind) {
    case TYPE_STRUCT:
        return !t->is_union && !types_is_match(t) &&
               (strcmp(hook, LANG_HOOK_HASH) != 0 ||
                sema_operator_item(t, LANG_HOOK_EQ) == NULL) &&
               sema_default_gap(c, t, hook) == NULL;
    case TYPE_TUPLE:
        return sema_default_gap(c, t, hook) == NULL;
    case TYPE_OPTIONAL:
    case TYPE_ARRAY:
        return sema_meets_hook(c, t->element, hook);
    default:
        return false;
    }
}

/* The types whose default one question answered, yes or no. A part of a
   type asks again through sema_meets_hook, and a type that holds another
   twice is answered once. */
struct default_answers {
    struct ptr_set yes;
    struct ptr_set no;
};

bool sema_has_default(struct checker *c, struct type *t, const char *hook)
{
    struct default_answers **asked =
        &c->default_answers[strcmp(hook, LANG_HOOK_HASH) == 0];
    struct default_answers answers;
    bool has;

    if (*asked != NULL) {
        if (ptr_set_has(&(*asked)->yes, t)) {
            return true;
        }
        if (ptr_set_has(&(*asked)->no, t)) {
            return false;
        }
        has = has_default(c, t, hook);
        ptr_set_add(has ? &(*asked)->yes : &(*asked)->no, t);
        return has;
    }
    memset(&answers, 0, sizeof answers);
    *asked = &answers;
    has = has_default(c, t, hook);
    *asked = NULL;
    ptr_set_free(&answers.yes);
    ptr_set_free(&answers.no);
    return has;
}

/* The type parameter inside t whose constraints leave t without the
   default of hook, or NULL where another part does. */
static const struct type *open_part(struct checker *c, const struct type *t,
                                    const char *hook)
{
    const struct struct_field *gap;

    for (;;) {
        switch (t->kind) {
        case TYPE_PARAM:
            return t;
        case TYPE_ARRAY:
        case TYPE_OPTIONAL:
            t = t->element;
            break;
        case TYPE_STRUCT:
        case TYPE_TUPLE:
            gap = t->is_union || types_is_match(t)
                      ? NULL
                      : sema_default_gap(c, t, hook);
            if (gap == NULL) {
                return NULL;
            }
            t = gap->type;
            break;
        default:
            return NULL;
        }
    }
}

void sema_refuse_default(struct checker *c, struct pos pos, const char *form,
                         const struct type *t, const char *hook)
{
    const struct struct_field *gap =
        t->kind == TYPE_STRUCT && !t->is_union ? sema_default_gap(c, t, hook)
                                               : NULL;
    const struct type *open = open_part(c, t, hook);

    if (open != NULL) {
        sema_param_lacks(c, pos, form, open, hook);
    } else if (t->kind == TYPE_STRUCT && strcmp(hook, LANG_HOOK_HASH) == 0 &&
        sema_operator_item(t, LANG_HOOK_EQ) != NULL) {
        sema_error_at(c, pos, "`%s` is not defined on `%s`, which gives "
                      "`operator fn eq` and no `operator fn hash`", form,
                      sema_tn(t));
    } else if (t->kind == TYPE_CLASS) {
        sema_error_at(c, pos, "`%s` is not defined on the class `%s`, which "
                      "gives no `operator fn %s`", form, sema_tn(t), hook);
    } else if (gap != NULL) {
        sema_error_at(c, pos, "`%s` is not defined on `%s`, whose field "
                      "`%.*s` has no `%s`", form, sema_tn(t),
                      (int)gap->name.length, gap->name.text, hook);
    } else {
        sema_error_at(c, pos, "`%s` is not defined on `%s`", form,
                      sema_tn(t));
    }
}

bool sema_equals(struct checker *c, struct expr *e, struct type *t)
{
    struct ptr_set walked;

    if (!sema_has_default(c, t, LANG_HOOK_EQ)) {
        return false;
    }
    e->as.binary.equals = true;
    e->as.binary.eq_calls = NULL;
    e->as.binary.eq_count = 0;
    memset(&walked, 0, sizeof walked);
    walk_eq(c, e, t, &walked);
    ptr_set_free(&walked);
    return true;
}
