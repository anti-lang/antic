/* How each generic of the module uses its type parameters, by `G-7` of
   docs/v2-spec.md: whether it keeps their values in place, so that a class
   is an argument, how it makes one and whether it hands one out of a lock. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema_checker.h"

/* DESIGN: the checker reads the body of a generic once, with `T` opaque,
   and never learns there whether `T` is a class. This pass reads the
   checked trees after it. `G-7` lists the uses that keep a value of `T`
   where it is: an inline field of a class, a value behind `*T` or `?*T`,
   `alloc` and `delete`, and the argument of a generic whose parameter is
   in place. The pass marks a parameter copied at every other use. A use
   that a class value may not have, such as `=`, a local or a result, is
   therefore one that copies, and no copy of a generic is checked again
   for `M-2`. The marks start empty and only grow, so the passes over the
   module end when one adds none.

   A value behind a pointer or in an inline field is a place. Its address,
   `x.f()`, an operator and a walk read it there and copy nothing. */
struct use_walk {
    struct name in;                 /* the function or the field read now */
    bool changed;
};

static void walk_body(struct use_walk *w, const struct item *it);

static void note(struct use_walk *w, struct type *p, enum param_use use)
{
    if (p->hook_owner == NULL && (p->uses & 1u << use) == 0) {
        p->uses |= 1u << use;
        p->used_in[use] = w->in;
        w->changed = true;
    }
}

static bool is_param(const struct type *t)
{
    return t != NULL && t->kind == TYPE_PARAM;
}

static void read_type(struct use_walk *w, struct type *t);

/* Mark each parameter that a value of type t holds as one that leaves a lock.
   met holds the types with fields met in this walk. */
static void read_unlocked(struct use_walk *w, struct type *t,
                          struct ptr_set *met)
{
    size_t i;

    if (t == NULL) {
        return;
    }
    switch (t->kind) {
    case TYPE_PARAM:
        note(w, t, PARAM_UNLOCKED);
        return;
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        read_unlocked(w, t->element, met);
        return;
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            read_unlocked(w, t->params[i], met);
        }
        return;
    case TYPE_STRUCT:
    case TYPE_CLASS:
        if (!ptr_set_add(met, t)) {
            return;
        }
        for (i = 0; i < t->field_count; i++) {
            read_unlocked(w, t->fields[i].type, met);
        }
        return;
    default:
        return;
    }
}

/* DESIGN: `sema_escape.c` finds that a body hands a value out of a lock, and
   this pass hands the mark on from one generic to another. The trees of a
   library file do not give the mark again, since no body of a library file is
   checked for `M-14` twice. */
void sema_note_unlocked(struct type *t, struct name in)
{
    struct use_walk w = {in, false};
    struct ptr_set met = {0};

    read_unlocked(&w, t, &met);
    ptr_set_free(&met);
}

/* The argument t of a generic at its parameter p. A generic that hands its
   own parameter on uses it as the other generic does. */
static void read_arg(struct use_walk *w, struct type *t, const struct type *p)
{
    int use;

    if (!is_param(t)) {
        read_type(w, t);
        if ((p->uses & 1u << PARAM_UNLOCKED) != 0) {
            struct ptr_set met = {0};
            read_unlocked(w, t, &met);
            ptr_set_free(&met);
        }
        return;
    }
    for (use = 0; use < TYPE_PARAM_USE_COUNT; use++) {
        if ((p->uses & 1u << use) != 0) {
            note(w, t, (enum param_use)use);
        }
    }
}

/* Mark each parameter of which a value of type t holds a copy. */
static void read_type(struct use_walk *w, struct type *t)
{
    size_t i;

    if (t == NULL) {
        return;
    }
    switch (t->kind) {
    case TYPE_PARAM:
        note(w, t, PARAM_COPIED);
        return;
    case TYPE_POINTER:
        if (!is_param(t->element)) {
            read_type(w, t->element);
        }
        return;
    case TYPE_SLICE:
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        read_type(w, t->element);
        return;
    case TYPE_FN:
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            read_type(w, t->params[i]);
        }
        if (t->kind == TYPE_FN) {
            read_type(w, t->result);
            /* The result of a function that may fail goes through a
               pointer after the parameters, and is a result all the
               same. */
            if (t->has_out) {
                read_type(w, t->params[t->param_count - 1]->element);
            }
        }
        return;
    case TYPE_STRUCT:
    case TYPE_CLASS:
    case TYPE_INTERFACE:
        /* The generic itself, in its own body, adds nothing to what its
           body says. */
        for (i = 0; t->generic != NULL && i < t->generic->type_param_count;
             i++) {
            read_arg(w, t->args[i], t->generic->type_params[i]);
        }
        return;
    default:
        return;
    }
}

/* Whether e names a value that stands somewhere. */
static bool is_place(const struct expr *e)
{
    return e->kind == EXPR_NAME || e->kind == EXPR_FIELD ||
           e->kind == EXPR_INDEX ||
           (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_STAR);
}

static void read_expr(struct use_walk *w, const struct expr *e);

/* The operand e of a form that reads its value where it stands. */
static void read_place(struct use_walk *w, const struct expr *e)
{
    const struct type *t;

    if (e == NULL) {
        return;
    }
    t = e->param_type != NULL ? e->param_type : e->type;
    if (!is_param(t) || !is_place(e)) {
        if (is_param(e->param_type)) {
            note(w, e->param_type, PARAM_COPIED);
        }
        read_expr(w, e);
        return;
    }
    if (e->kind == EXPR_FIELD) {
        read_place(w, e->as.field.base);
    } else if (e->kind == EXPR_INDEX) {
        read_expr(w, e->as.index.base);
        read_expr(w, e->as.index.index);
    } else if (e->kind == EXPR_UNARY) {
        read_expr(w, e->as.unary.operand);
    }
}

struct type *sema_param_at(const struct symbol *sym, size_t i)
{
    const struct item *it = sym != NULL ? sym->item : NULL;
    const struct type *outer =
        it != NULL && it->owner != NULL && it->owner->symbol != NULL
            ? it->owner->symbol->type
            : NULL;
    size_t of_class = outer != NULL ? outer->type_param_count : 0;

    if (i < of_class) {
        return outer->type_params[i];
    }
    return it != NULL && i - of_class < it->type_param_count
               ? it->type_params[i - of_class].type
               : NULL;
}

static const struct ast_visitor *visitor(struct use_walk *w,
                                         struct ast_visitor *v);

/* A call. The declaration of its callee names the parameters of that
   function, which the arguments of the copy stand for. */
static void read_call(struct use_walk *w, const struct expr *e)
{
    const struct expr *callee = e->as.call.callee;
    struct ast_visitor v;
    size_t i;

    for (i = 0; i < e->as.call.copy_count; i++) {
        const struct type *p = sema_param_at(callee->symbol, i);
        if (p != NULL) {
            read_arg(w, e->as.call.copy_args[i], p);
        }
    }
    if (callee->kind == EXPR_FIELD) {
        read_place(w, callee->as.field.base);
    } else if (callee->kind != EXPR_NAME) {
        read_expr(w, callee);
    }
    for (i = 0; i < e->as.call.arg_count; i++) {
        if (e->as.call.args[i]->param_type != NULL) {
            read_place(w, e->as.call.args[i]);
        } else {
            read_expr(w, e->as.call.args[i]);
        }
    }
    ast_walk_block(visitor(w, &v), e->as.call.handler.body);
}

/* DESIGN: a view of a `*T` as a pointer to another type reads and writes the
   bytes of the value, by `T-13` of docs/v2-spec.md. Those of a class value
   hold its table, so the view counts as a use that copies and no class is an
   argument. A view of other bytes as a `*T` counts alike. A conversion to an
   interface and one between `*T` and `?*T` give the same object. The pass
   reads refused bodies as well, and a refused expression may lack its type. */
static void read_view(struct use_walk *w, const struct type *from,
                      const struct type *to)
{
    if (from == NULL || to == NULL || from->kind != TYPE_POINTER ||
        to->kind != TYPE_POINTER ||
        from->element == to->element || types_is_interface_pointer(from) ||
        types_is_interface_pointer(to)) {
        return;
    }
    if (is_param(from->element)) {
        note(w, from->element, PARAM_COPIED);
    }
    if (is_param(to->element)) {
        note(w, to->element, PARAM_COPIED);
    }
}

static bool visit_expr(void *data, const struct expr *e)
{
    struct use_walk *w = data;

    read_type(w, e->to_optional);
    if (e->kind == EXPR_CALL) {
        read_type(w, e->type);
        read_call(w, e);
        return false;
    }
    /* The type of a function names the parameters of that function. */
    if (e->kind == EXPR_NAME && e->symbol != NULL &&
        e->symbol->kind != SYMBOL_LOCAL && e->symbol->kind != SYMBOL_PARAM) {
        return false;
    }
    read_type(w, e->type);
    switch (e->kind) {
    case EXPR_UNARY:
        if (e->as.unary.op == TOKEN_STAR) {
            return true;
        }
        read_place(w, e->as.unary.operand);
        return false;
    case EXPR_BINARY:
        read_place(w, e->as.binary.left);
        read_place(w, e->as.binary.right);
        return false;
    case EXPR_INDEX:
        read_place(w, e->as.index.base);
        read_expr(w, e->as.index.index);
        return false;
    case EXPR_ALLOC:
        if (e->as.alloc.value != NULL && is_param(e->as.alloc.value->type)) {
            note(w, e->as.alloc.value->type,
                 e->as.alloc.value->as.struct_lit.called ? PARAM_CALL
                                                         : PARAM_LITERAL);
            return false;
        }
        return true;
    case EXPR_CAST:
        if (!e->as.cast.checked) {
            read_view(w, e->as.cast.operand->type, e->type);
        }
        return true;
    case EXPR_FN:
        walk_body(w, e->as.fn);
        return false;
    default:
        return true;
    }
}

static void read_symbol(struct use_walk *w, const struct symbol *sym)
{
    if (sym != NULL) {
        read_type(w, sym->type);
    }
}

static void read_bindings(struct use_walk *w, const struct binding *list,
                          size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        read_symbol(w, list[i].symbol);
    }
}

static bool visit_stmt(void *data, const struct stmt *s)
{
    struct use_walk *w = data;
    struct ast_visitor v;

    switch (s->kind) {
    case STMT_LET:
    case STMT_CONST:
        read_symbol(w, s->as.let.symbol);
        read_bindings(w, s->as.let.names, s->as.let.name_count);
        return true;
    case STMT_FOR:
        read_symbol(w, s->as.for_loop.element);
        read_bindings(w, s->as.for_loop.names, s->as.for_loop.name_count);
        if (s->as.for_loop.over == NULL || !is_param(s->as.for_loop.over->type)) {
            return true;
        }
        /* A walk of a `T` through its hook reads it where it stands. */
        read_place(w, s->as.for_loop.over);
        ast_walk_block(visitor(w, &v), s->as.for_loop.body);
        return false;
    default:
        return true;
    }
}

static const struct ast_visitor *visitor(struct use_walk *w,
                                         struct ast_visitor *v)
{
    memset(v, 0, sizeof *v);
    v->data = w;
    v->expr = visit_expr;
    v->stmt = visit_stmt;
    return v;
}

static void read_expr(struct use_walk *w, const struct expr *e)
{
    struct ast_visitor v;

    ast_walk_expr(visitor(w, &v), e);
}

/* The signature and the body of the function it. */
static void walk_body(struct use_walk *w, const struct item *it)
{
    struct ast_visitor v;
    size_t i;

    read_symbol(w, it->symbol);
    for (i = 0; i < it->param_count; i++) {
        read_expr(w, it->params[i].value);
    }
    ast_walk_block(visitor(w, &v), it->body);
}

/* The base, the interfaces and the fields of the generic type t of it. A
   class keeps a field of type `T` in place, and a struct copies it. */
static void read_fields(struct use_walk *w, const struct item *it,
                        const struct type *t)
{
    static const struct name none = {"", 0};
    size_t i;

    w->in = none;
    for (i = 0; i < t->implement_count; i++) {
        read_type(w, t->implements[i]);
    }
    for (i = 0; i < t->field_count; i++) {
        const struct struct_field *f = &t->fields[i];
        if (f->form == FIELD_BASE) {
            read_type(w, f->type);
        } else if (f->form == FIELD_PLAIN) {
            w->in = f->name;
            if (t->kind == TYPE_CLASS && is_param(f->type)) {
                note(w, f->type, PARAM_HELD);
            } else {
                read_type(w, f->type);
            }
            w->in = none;
        }
    }
    for (i = 0; i < it->param_count; i++) {
        w->in = it->params[i].name;
        read_expr(w, it->params[i].value);
    }
}

static void read_generic(struct use_walk *w, const struct item *it)
{
    static const struct name none = {"", 0};
    struct type *t = it->symbol != NULL ? it->symbol->type : NULL;
    size_t i;
    size_t j;

    w->in = none;
    /* A constraint `T: Before<T>` hands `T` to that interface. */
    for (i = 0; i < it->type_param_count; i++) {
        const struct type *p = it->type_params[i].type;
        for (j = 0; p != NULL && j < p->iface_count; j++) {
            read_type(w, p->ifaces[j]);
        }
    }
    if (it->kind == ITEM_FN) {
        walk_body(w, it);
        return;
    }
    if (t != NULL && types_has_fields(t)) {
        read_fields(w, it, t);
    }
    for (i = 0; i < it->member_count; i++) {
        if (it->members[i]->kind == ITEM_FN) {
            w->in = it->members[i]->name;
            walk_body(w, it->members[i]);
        }
    }
}

/* Mark the uses of the generics among the count items until none is new. */
static void find_uses(struct item *const *items, size_t count)
{
    struct use_walk w;
    size_t i;

    do {
        w.changed = false;
        for (i = 0; i < count; i++) {
            if (items[i]->type_param_count > 0) {
                read_generic(&w, items[i]);
            }
        }
    } while (w.changed);
}

void sema_find_uses(struct checker *c)
{
    find_uses(c->module->items, c->module->item_count);
}

/* DESIGN: a library file writes the uses, and its trees give them again. A
   file that keeps a parameter in place which a body copies would let a class
   be copied as bytes, and both objects would tear down one memory. The file
   may name more uses than its trees give, since that refuses a class and
   copies none. The marks that find_uses adds are taken back, so the uses stay
   those of the file, which its digests hold. */
const struct type *sema_use_unnamed(struct item *const *items, size_t count)
{
    const struct type *found = NULL;
    uint32_t *uses;
    size_t total = 0;
    size_t at = 0;
    size_t i;
    size_t j;

    for (i = 0; i < count; i++) {
        total += items[i]->type_param_count;
    }
    uses = alloc_zeroed(total + 1, sizeof *uses);
    for (i = 0; i < count; i++) {
        for (j = 0; j < items[i]->type_param_count; j++) {
            const struct type *p = items[i]->type_params[j].type;
            uses[at++] = p != NULL ? p->uses : 0;
        }
    }
    find_uses(items, count);
    at = 0;
    for (i = 0; i < count; i++) {
        for (j = 0; j < items[i]->type_param_count; j++) {
            struct type *p = items[i]->type_params[j].type;
            if (p != NULL && p->uses != uses[at] && found == NULL) {
                found = p;
            }
            if (p != NULL) {
                p->uses = uses[at];
            }
            at++;
        }
    }
    free(uses);
    return found;
}
