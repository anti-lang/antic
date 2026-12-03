/* The checks of the calls that threads share data through, the atomic
   operations. */

#include "sema_checker.h"

/* DESIGN: an atomic field is read and written by calls alone, so that
   every access is one sequentially consistent operation. The checker
   rewrites `p.add(1)` on an atomic place into one node, which lowering
   turns into a call of the runtime. */
static const struct {
    const char *name;
    enum atomic_op op;
    size_t args;
    bool gives_value;
    bool gives_bool;
} atomic_ops[] = {
    {"load", ATOMIC_LOAD, 0, true, false},
    {"store", ATOMIC_STORE, 1, false, false},
    {"swap", ATOMIC_SWAP, 1, true, false},
    {"add", ATOMIC_ADD, 1, true, false},
    {"sub", ATOMIC_SUB, 1, true, false},
    {"and", ATOMIC_AND, 1, true, false},
    {"or", ATOMIC_OR, 1, true, false},
    {"compare_swap", ATOMIC_CAS, 2, false, true}
};

/* The type of the atomic field that e denotes, or NULL. */
static struct type *atomic_place(const struct expr *e)
{
    const struct struct_field *f;
    struct type *s;

    /* A static field of a class of another module, `m.C.f`, is a name
       once the checker rewrote the path. */
    if (e->kind == EXPR_NAME) {
        return e->symbol != NULL && e->symbol->item != NULL &&
                       e->symbol->item->is_static && e->symbol->item->atomic
                   ? e->symbol->type
                   : NULL;
    }
    if (e->kind != EXPR_FIELD) {
        return NULL;
    }
    if (e->symbol != NULL && e->symbol->item != NULL &&
        e->symbol->item->is_static && e->symbol->item->atomic) {
        return e->type;
    }
    s = e->as.field.base->type != NULL ? sema_struct_of(e->as.field.base->type)
                                       : NULL;
    if (s == NULL) {
        return NULL;
    }
    f = types_find_field(s, &e->as.field.name);
    return f != NULL && f->atomic ? f->type : NULL;
}

/* DESIGN: an atomic field holds what one operation of the runtime moves:
   an integer, a `bool`, a `char` or a pointer. A function pointer is a
   pointer: a plain field of function type holds one C function pointer,
   as `hook` of `Fatal` in anti.lang does. An `own fn` holds two words.
   "Static fields and singletons" in docs/anti-object-model.md gives the
   list, and decision 27 of "Decisions of 2026-10-11" refuses a
   `static atomic` of `f64`. A field of a type parameter is checked in
   each copy, where its argument stands. */
void sema_refuse_atomic_field(struct checker *c, struct pos pos,
                              const struct type *t)
{
    if (sema_is_error(t) || t->kind == TYPE_PARAM || types_is_integer(t) ||
        t->kind == TYPE_BOOL || t->kind == TYPE_CHAR ||
        t->kind == TYPE_POINTER ||
        (t->kind == TYPE_FN && !t->owned && !t->bound)) {
        return;
    }
    sema_error_at(c, pos, "an atomic field holds an integer, a `bool`, a "
                  "`char` or a pointer, found `%s`", sema_tn(t));
}

/* Refuse `compare_swap` on a plain field, and give whether e was one. A
   field of a class that declares its own `compare_swap`, or of a pointer
   to one, keeps the call of that function. */
static bool plain_swap(struct checker *c, const struct expr *e)
{
    const struct expr *callee = e->as.call.callee;
    const struct expr *place = callee->as.field.base;
    const struct type *s;
    const struct struct_field *f = NULL;

    if (place->kind != EXPR_FIELD || place->type == NULL) {
        return false;
    }
    s = sema_struct_of(place->type);
    if (s != NULL && sema_method_symbol(c, s, &callee->as.field.name) != NULL) {
        return false;
    }
    s = sema_struct_of(place->as.field.base->type);
    for (; s != NULL && f == NULL; s = s->kind == TYPE_CLASS ? s->base : NULL) {
        f = types_find_field(s, &place->as.field.name);
    }
    if (f == NULL || f->form != FIELD_PLAIN) {
        return false;
    }
    if (f->owned) {
        sema_error_at(c, callee->pos, "`compare_swap` takes an atomic field, "
                      "and `%.*s` is an `own` field", (int)f->name.length,
                      f->name.text);
    } else {
        sema_error_at(c, callee->pos, "`compare_swap` takes an atomic field, "
                      "and `%.*s` is a plain one: mark it `atomic`",
                      (int)f->name.length, f->name.text);
    }
    return true;
}

/* Rewrite a call on an atomic place. Returns false when the callee is no
   such call, and reports nothing then. */
bool sema_atomic_call(struct checker *c, struct expr *e, struct type **out)
{
    struct expr *callee = e->as.call.callee;
    struct expr *place;
    struct type *t;
    struct context quiet;
    size_t i;

    bool was;

    if (callee->kind != EXPR_FIELD) {
        return false;
    }
    place = callee->as.field.base;
    if (place->kind != EXPR_FIELD) {
        return false;
    }
    /* DESIGN: the base is checked quietly, because this is a probe. A
       call on anything else reaches the branches below, which report
       what is wrong with it. A probe inside another keeps its flag. */
    was = c->atomic_place;
    c->atomic_place = true;
    sema_enter_quiet(c, &quiet);
    t = sema_check_expr(c, place, NULL);
    sema_leave(c, &quiet);
    c->atomic_place = was;
    if (t == NULL || sema_is_error(t)) {
        return false;
    }
    t = atomic_place(place);
    if (t == NULL) {
        if (!sema_name_is(&callee->as.field.name, "compare_swap") ||
            !plain_swap(c, e)) {
            return false;
        }
        *out = sema_builtin(c, TYPE_ERROR);
        return true;
    }
    for (i = 0; i < sizeof atomic_ops / sizeof atomic_ops[0]; i++) {
        if (!sema_name_is(&callee->as.field.name, atomic_ops[i].name)) {
            continue;
        }
        if (e->as.call.arg_count != atomic_ops[i].args) {
            sema_error_at(c, e->pos, "`%s` takes %zu argument%s",
                          atomic_ops[i].name,
                          atomic_ops[i].args,
                          atomic_ops[i].args == 1 ? "" : "s");
            *out = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        /* DESIGN: `add` and `sub` are arithmetic, and `and` and `or`
           too on a pointer. A `bool` has no arithmetic and takes `and`
           and `or`, which keep it 0 or 1. A pointer has neither, so it
           never holds an address the program did not take, nor `none`
           where `*T` holds none. */
        if (((atomic_ops[i].op == ATOMIC_ADD ||
              atomic_ops[i].op == ATOMIC_SUB) && t->kind == TYPE_BOOL) ||
            ((atomic_ops[i].op == ATOMIC_ADD ||
              atomic_ops[i].op == ATOMIC_SUB ||
              atomic_ops[i].op == ATOMIC_AND ||
              atomic_ops[i].op == ATOMIC_OR) && t->kind == TYPE_POINTER)) {
            struct name held = sema_place_name(place);
            sema_error_at(c, e->pos, "`%s` takes an atomic integer, and "
                          "`%.*s` holds `%s`", atomic_ops[i].name,
                          (int)held.length, held.text, sema_tn(t));
            *out = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        e->as.atomic.a = atomic_ops[i].args > 0 ? e->as.call.args[0] : NULL;
        e->as.atomic.b = atomic_ops[i].args > 1 ? e->as.call.args[1] : NULL;
        e->as.atomic.op = atomic_ops[i].op;
        e->as.atomic.place = place;
        e->kind = EXPR_ATOMIC;
        if (e->as.atomic.a != NULL &&
            !sema_require(c, e->as.atomic.a,
                          sema_check_expr(c, e->as.atomic.a, t), t)) {
            *out = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        if (e->as.atomic.b != NULL &&
            !sema_require(c, e->as.atomic.b,
                          sema_check_expr(c, e->as.atomic.b, t), t)) {
            *out = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        *out = atomic_ops[i].gives_bool  ? sema_builtin(c, TYPE_BOOL)
               : atomic_ops[i].gives_value ? t
                                           : sema_builtin(c, TYPE_VOID);
        return true;
    }
    sema_error_at(c, callee->pos, "an atomic field has no `%.*s`",
                  (int)callee->as.field.name.length,
                  callee->as.field.name.text);
    *out = sema_builtin(c, TYPE_ERROR);
    return true;
}
