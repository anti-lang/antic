/* The value rules of the checker: which value a teardown reaches, and the
   refusals of `M-2` of docs/v2-spec.md, since a class value stays where it
   is made. Lowering tears down what sema_needs_teardown names. */

#include <stdlib.h>
#include <string.h>

#include "ptrset.h"
#include "sema_checker.h"

/* Whether a class of the chain of t declares a field `own`. */
static bool own_field_in_chain(const struct type *t)
{
    size_t i;

    for (; t != NULL && t->kind == TYPE_CLASS; t = t->base) {
        for (i = 0; i < t->field_count; i++) {
            if (t->fields[i].owned) {
                return true;
            }
        }
    }
    return false;
}

/* Whether a class of the chain of t below the root has a `destruct` with
   a body. */
static bool destruct_in_chain(const struct type *t)
{
    size_t i;

    for (; t != NULL && t->kind == TYPE_CLASS; t = t->base) {
        for (i = 0; i < t->member_count; i++) {
            const struct item *m = t->members[i];
            if (m->kind == ITEM_FN && sema_name_is(&m->name, "destruct") &&
                m->runtime == NULL && sema_has_body(m)) {
                return true;
            }
        }
    }
    return false;
}

const struct type *sema_class_of_value(const struct type *t)
{
    while (t != NULL && t->kind == TYPE_ARRAY) {
        t = t->element;
    }
    return t != NULL && t->kind == TYPE_CLASS ? t : NULL;
}

bool sema_is_collection(const struct type *t)
{
    static const char *const names[] = {"List", "Map", "Set"};
    const struct type *generic = t != NULL ? t->generic : NULL;
    size_t i;

    if (generic == NULL || t->kind != TYPE_CLASS ||
        !sema_name_is(&generic->module, COLLECTION_MODULE)) {
        return false;
    }
    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (sema_name_is(&generic->name, names[i])) {
            return true;
        }
    }
    return false;
}

/* Whether a value of the class t, or of an array of it, has a teardown. met holds
   the inline parts already seen, none of which has one. */
static bool class_needs_teardown(const struct type *t, struct ptr_set *met)
{
    const struct type *up;
    size_t i;

    t = sema_class_of_value(t);
    if (t == NULL) {
        return false;
    }
    if (own_field_in_chain(t) || destruct_in_chain(t)) {
        return true;
    }
    for (up = t; up != NULL; up = up->base) {
        for (i = 0; i < up->field_count; i++) {
            const struct struct_field *f = &up->fields[i];
            const struct type *part =
                f->form == FIELD_PLAIN ? sema_class_of_value(f->type) : NULL;
            if (part != NULL && ptr_set_add(met, part) &&
                class_needs_teardown(part, met)) {
                return true;
            }
        }
    }
    return false;
}

/* DESIGN: values own nothing, by `M-1` of docs/v2-spec.md, so a teardown
   reaches a class value and an array of them alone. The class has one when
   its chain declares an `own` field, a `destruct` with a body or an inline
   class field that has one. A class holds no value of its own chain, so
   the walk ends. It visits a class once, since many parts may share one. */
bool sema_needs_teardown(const struct type *t)
{
    struct ptr_set met = {0};
    bool needs = class_needs_teardown(t, &met);

    ptr_set_free(&met);
    return needs;
}

/* DESIGN: by `M-2` of docs/v2-spec.md a class value is made in a `let`, an
   inline field, an element of an array or by `alloc`, and it stays there.
   Each of those places marks the expression it is about to check as
   placed, and the check of a class literal or of `T(args)` refuses one
   that nothing placed, by `S-8`. An array literal hands the mark to its
   elements. */
void sema_place_class(struct checker *c, const struct expr *e)
{
    c->placed = e;
}

/* DESIGN: a value of a class or an array of class values that already
   stands somewhere is never copied. `=`, `let`, a literal, `return`,
   `yield` and the variable of a `for` ask here. A value the expression
   makes has its place, or its refusal where the literal stands. Returns
   whether value was refused. */
bool sema_refuse_class_copy(struct checker *c, const struct expr *value,
                            const struct type *t)
{
    if (sema_is_error(t) || sema_class_of_value(t) == NULL ||
        value->kind == EXPR_STRUCT_LIT || value->kind == EXPR_CALL ||
        value->kind == EXPR_ARRAY_LIT || value->kind == EXPR_ARRAY_REPEAT) {
        return false;
    }
    sema_error_at(c, value->pos, CLASS_COPY);
    return true;
}

bool sema_refuse_class_value(struct checker *c, struct pos pos,
                             const struct type *t)
{
    if (sema_is_error(t) || sema_class_of_value(t) == NULL) {
        return false;
    }
    sema_error_at(c, pos, CLASS_COPY);
    return true;
}

bool sema_refuse_class_part(struct checker *c, struct pos pos,
                            const char *what, const struct type *t)
{
    if (sema_is_error(t) || sema_class_of_value(t) == NULL) {
        return false;
    }
    sema_error_at(c, pos, "%s holds no class value, and `%s` is one", what,
                  sema_tn(t));
    return true;
}

/* The largest `align(N)` of t and of the parts it holds in place, or 0.
   A packed type puts its fields at any offset, so it has its own N
   alone. answered holds the types with fields met in this walk. */
static uint64_t declared_align(const struct type *t, struct ptr_set *answered)
{
    uint64_t align;
    size_t i;

    if (t == NULL) {
        return 0;
    }
    if (t->kind == TYPE_ARRAY || t->kind == TYPE_OPTIONAL) {
        return declared_align(t->element, answered);
    }
    if ((t->kind != TYPE_STRUCT && t->kind != TYPE_CLASS &&
         t->kind != TYPE_TUPLE) ||
        !ptr_set_add(answered, t)) {
        return 0;
    }
    align = t->align;
    for (i = 0; !t->packed && i < t->field_count; i++) {
        uint64_t part = declared_align(t->fields[i].type, answered);
        align = part > align ? part : align;
    }
    return align;
}

/* DESIGN: every type the language builds in aligns to 16 at most on every
   target. An alignment above that comes from `align(N)` alone, which is a
   number of the source. The checker therefore knows the alignment of a
   type that malloc does not cover, without a layout. */
uint64_t sema_declared_align(const struct type *t)
{
    struct ptr_set answered;
    uint64_t align;

    memset(&answered, 0, sizeof answered);
    align = declared_align(t, &answered);
    ptr_set_free(&answered);
    return align;
}

/* The name a message gives the place e: a variable, the last field of
   a path or the base of an element. Empty for any other expression. */
struct name sema_place_name(const struct expr *e)
{
    static const struct name none_name = {"", 0};

    while (e != NULL) {
        switch (e->kind) {
        case EXPR_NAME:
            return e->as.name;
        case EXPR_FIELD:
            return e->as.field.name;
        case EXPR_INDEX:
            e = e->as.index.base;
            break;
        case EXPR_UNARY:
            e = e->as.unary.operand;
            break;
        default:
            return none_name;
        }
    }
    return none_name;
}

/* Whether a value of type t holds a pointer. A value of a type parameter counts
   as one where open is set. Without it the argument decides, and only what the
   walk or `e[i]` of a parameter gives counts, since no argument stands for it
   alone. answered holds the types with fields met in this walk, none of which
   holds one. */
static bool holds_pointer(const struct type *t, bool open,
                          struct ptr_set *answered)
{
    size_t i;

    if (t == NULL) {
        return false;
    }
    switch (t->kind) {
    case TYPE_POINTER:
    case TYPE_SLICE:
    case TYPE_STR:
        return true;
    case TYPE_PARAM:
        return open || t->hook_owner != NULL;
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return holds_pointer(t->element, open, answered);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (holds_pointer(t->params[i], open, answered)) {
                return true;
            }
        }
        return false;
    case TYPE_STRUCT:
    case TYPE_CLASS:
        if (!ptr_set_add(answered, t)) {
            return false;
        }
        for (i = 0; i < t->field_count; i++) {
            if (t->fields[i].form != FIELD_TABLE &&
                holds_pointer(t->fields[i].type, open, answered)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

bool sema_holds_pointer(const struct type *t)
{
    struct ptr_set answered = {0};
    bool holds = holds_pointer(t, true, &answered);

    ptr_set_free(&answered);
    return holds;
}

bool sema_holds_own_pointer(const struct type *t)
{
    struct ptr_set answered = {0};
    bool holds = holds_pointer(t, false, &answered);

    ptr_set_free(&answered);
    return holds;
}

bool sema_keeps(const struct symbol *sym, size_t i)
{
    return sym != NULL && i < sym->keep_count && sym->keeps[i];
}
