/* The safety check `escaping-local`, by `M-11` to `M-14` of
   docs/v2-spec.md: a reference to a local that would outlive it, and a
   parameter that a function stores without the mark `keep`. The pass walks
   a function body once the checker has checked it, with the types and the
   symbols in place. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema_checker.h"
#include "text.h"

/* DESIGN: a value has an origin. Its local half names the local whose
   reference the value is or holds, by `M-11`. Its lent half names the
   parameter without `keep` that the value is derived from, by `M-14`. Both
   pass on through `&`, a slice, an `as`, a `??`, a literal and a local. A
   call passes on the local half alone, since `M-14` derives nothing through
   a call and `M-11` does. A value that a pointer reads from memory is not
   derived, so it has the origin that the local it lies in holds, if any. */
struct origin {
    size_t local;                   /* the index of the local plus 1, or 0 */
    size_t lent;                    /* the index of the parameter plus 1 */
    /* The expression that made the reference, which a message writes, with
       `&` before it when address is set. */
    const struct expr *made;
    bool address;
    /* The value is a pointer to what holds the reference, an object of
       `alloc` or the value of a call, and not the reference itself. */
    bool boxed;
};

/* DESIGN: the pass records each local and parameter with the depth of its
   block and the line of the brace that ends it, and the origin of the value
   it holds. A tuple, a struct or an array local holds the origin of each
   part as well, by 3 of "Answers of 2026-11-23" in docs/decisions.md. A
   part that a fixed position or name reads, `t.1`, a field, an element
   at a constant index or a part a destructuring takes, has the origin of
   its own value. An element read at an index known only at run time has the
   origin of the whole. A `=` in the block of the local replaces its origin,
   and one in a deeper block may not run, so it joins the two. A local holds
   no reference of a block deeper than its own, since that `=` is refused. */
struct escape_local {
    const struct symbol *symbol;
    int depth;
    int ends;                       /* the line of the closing brace */
    struct origin value;
    /* The parts of the value that have an origin, valid when parted is
       true. A part the list does not name has none then. value stays the
       join of them, for the local as a whole. */
    struct escape_part *parts;
    size_t part_count;
    size_t part_capacity;
    bool parted;
};

/* A part of a local's value read by a fixed name or position: a field
   of a struct or a class by its name, an element of a tuple or of an
   array by its number. */
struct part_key {
    struct name field;
    uint64_t number;
    bool numbered;
};

struct escape_part {
    struct part_key key;
    struct origin value;
};

struct escape_walk {
    struct checker *c;
    struct escape_local *locals;
    size_t count;
    size_t capacity;
    int depth;
    int ends;                       /* the end of the block walked now */
    const struct item *frame;       /* the function a `return` leaves */
    int handler;                    /* the depth of the handler, or -1 */
    bool quiet;                     /* the first pass over a loop */
};

static void walk_block(struct escape_walk *w, const struct block *b,
                       bool deeper);
static void walk_stmt(struct escape_walk *w, const struct stmt *s);
static void walk_expr(struct escape_walk *w, const struct expr *e);
static struct origin value_of(const struct escape_walk *w,
                              const struct expr *e);

static const struct origin no_origin = {0, 0, NULL, false, false};

/* The record of sym, or NULL for a symbol the walk did not declare. The
   array is searched from the end, where the innermost locals stand. */
static struct escape_local *find(const struct escape_walk *w,
                                 const struct symbol *sym)
{
    size_t i;

    for (i = w->count; sym != NULL && i > 0; i--) {
        if (w->locals[i - 1].symbol == sym) {
            return &w->locals[i - 1];
        }
    }
    return NULL;
}

/* DESIGN: the records live in one array that grows, so a record names
   the record it refers to by its index, and declare returns the index of
   the new one. A pointer into the array lasts until the next declare. */
static size_t declare(struct escape_walk *w, const struct symbol *sym,
                      int depth, int ends)
{
    w->locals = alloc_grow(w->locals, &w->capacity, w->count,
                           sizeof *w->locals);
    memset(&w->locals[w->count], 0, sizeof w->locals[w->count]);
    w->locals[w->count].symbol = sym;
    w->locals[w->count].depth = depth;
    w->locals[w->count].ends = ends;
    return w->count++;
}

/* Declare a name that its function may not store: a parameter without
   `keep`, or the error a `catch` binds, which `E-7` lends. */
static void declare_lent(struct escape_walk *w, const struct symbol *sym,
                         int depth, int ends)
{
    size_t at = declare(w, sym, depth, ends);

    if (sema_holds_pointer(sym->type)) {
        w->locals[at].value.lent = at + 1;
    }
}

static size_t index_of(const struct escape_walk *w,
                       const struct escape_local *r)
{
    return (size_t)(r - w->locals) + 1;
}

/* The depth of the block of the record that at names plus 1. */
static int depth_of(const struct escape_walk *w, size_t at)
{
    return at > 0 ? w->locals[at - 1].depth : -1;
}

/* The origin of a value that is one of a and b, or holds both. Of two
   locals it names the one declared deeper, whose block ends first. */
static struct origin join(const struct escape_walk *w, struct origin a,
                          struct origin b)
{
    struct origin out =
        a.local == 0 || depth_of(w, b.local) > depth_of(w, a.local) ? b : a;

    out.lent = depth_of(w, b.lent) > depth_of(w, a.lent) ? b.lent : a.lent;
    return out;
}

static bool same_key(const struct part_key *a, const struct part_key *b)
{
    if (a->numbered || b->numbered) {
        return a->numbered && b->numbered && a->number == b->number;
    }
    return a->field.length == b->field.length &&
           memcmp(a->field.text, b->field.text, a->field.length) == 0;
}

/* The part of r that key names, or NULL. */
static struct escape_part *find_part(struct escape_local *r,
                                     const struct part_key *key)
{
    size_t i;

    for (i = 0; i < r->part_count; i++) {
        if (same_key(&r->parts[i].key, key)) {
            return &r->parts[i];
        }
    }
    return NULL;
}

/* Give the part key of r the origin value. */
static void set_part(struct escape_local *r, const struct part_key *key,
                     struct origin value)
{
    struct escape_part *at = find_part(r, key);

    if (at == NULL) {
        if (value.local == 0 && value.lent == 0) {
            return;
        }
        r->parts = alloc_grow(r->parts, &r->part_capacity, r->part_count + 1,
                              sizeof *r->parts);
        at = &r->parts[r->part_count++];
        at->key = *key;
    }
    at->value = value;
}

static void forget_parts(struct escape_local *r)
{
    r->part_count = 0;
    r->parted = false;
}

/* The key of the part that e reads of its base, a field or an element
   at a constant index. False for an index known at run time alone, and
   for every other expression. */
static bool part_key_of(const struct escape_walk *w, const struct expr *e,
                        struct part_key *key)
{
    struct const_value v;
    struct context saved;
    bool constant;

    memset(key, 0, sizeof *key);
    if (e->kind == EXPR_FIELD) {
        if (e->as.field.element && e->as.field.name.length > 1) {
            size_t i;
            key->numbered = true;
            for (i = 1; i < e->as.field.name.length; i++) {
                key->number = key->number * 10 +
                              (uint64_t)(e->as.field.name.text[i] - '0');
            }
            return true;
        }
        key->field = e->as.field.name;
        return true;
    }
    if (e->kind != EXPR_INDEX) {
        return false;
    }
    sema_enter_quiet(w->c, &saved);
    constant = sema_eval_const(w->c, e->as.index.index, &v);
    sema_leave(w->c, &saved);
    if (!constant || v.kind != CONST_INT) {
        return false;
    }
    key->numbered = true;
    key->number = v.as.integer;
    return true;
}

/* The record of the local that e names, a part of which a field or an
   index of e reads in place, or NULL. */
static struct escape_local *parted_base(const struct escape_walk *w,
                                        const struct expr *e)
{
    const struct expr *base = e->kind == EXPR_FIELD ? e->as.field.base
                              : e->kind == EXPR_INDEX ? e->as.index.base
                                                      : NULL;

    if (base == NULL || base->kind != EXPR_NAME || base->type == NULL ||
        (base->type->kind != TYPE_TUPLE && base->type->kind != TYPE_STRUCT &&
         base->type->kind != TYPE_CLASS && base->type->kind != TYPE_ARRAY)) {
        return NULL;
    }
    return find(w, base->symbol);
}

/* Whether a value of type t is reached through an address: a pointer, a
   slice or a `str`. */
static bool is_view(const struct type *t)
{
    return t != NULL && (t->kind == TYPE_POINTER || t->kind == TYPE_SLICE ||
                         t->kind == TYPE_STR);
}

/* t, or the T of a `?T`. */
static const struct type *under_none(const struct type *t)
{
    return t != NULL && t->kind == TYPE_OPTIONAL ? t->element : t;
}

/* The origin of a part of the value of r that no record follows. DESIGN:
   a part read from an aggregate parameter is not derived from it, as a
   pointer read from a field through one is not. `M-11` refuses the local
   reference that an argument would hold there. */
static struct origin part_of_whole(const struct escape_walk *w,
                                   const struct escape_local *r)
{
    struct origin o = r->value;

    if (o.lent > 0 &&
        !is_view(under_none(w->locals[o.lent - 1].symbol->type))) {
        o.lent = 0;
    }
    return o;
}

/* The origin of a value read from the memory that a value of origin o
   points at. */
static struct origin read_through(const struct escape_walk *w,
                                  struct origin o)
{
    if (o.local == 0) {
        return no_origin;
    }
    if (o.boxed) {
        o.boxed = false;
        o.lent = 0;
        return o;
    }
    return part_of_whole(w, &w->locals[o.local - 1]);
}

/* The origin of the address of the place e. A place reached through a
   pointer or a slice has the origin of that pointer. */
static struct origin place_of(const struct escape_walk *w,
                              const struct expr *e)
{
    const struct escape_local *r;
    const struct expr *base;
    struct origin o = no_origin;

    switch (e->kind) {
    case EXPR_NAME:
        r = find(w, e->symbol);
        if (r != NULL) {
            o.local = index_of(w, r);
            o.made = e;
            o.address = true;
        }
        return o;
    case EXPR_FIELD:
    case EXPR_INDEX:
        base = e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
        if (is_view(base->type)) {
            return value_of(w, base);
        }
        o = place_of(w, base);
        if (o.address) {
            o.made = e;
        }
        return o;
    case EXPR_UNARY:
        return e->as.unary.op == TOKEN_STAR ? value_of(w, e->as.unary.operand)
                                            : no_origin;
    default:
        /* The value of a call or a literal lies in a place of its own, as
           the `self` of `f().g()` does. */
        o = value_of(w, e);
        o.boxed = o.local > 0;
        return o;
    }
}

/* The origin of the part that the field or the index e reads of a value
   that lies in place. */
static struct origin part_value(const struct escape_walk *w,
                                const struct expr *e)
{
    struct escape_local *r = parted_base(w, e);
    const struct expr *base =
        e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
    struct part_key key;

    if (r != NULL && r->parted && part_key_of(w, e, &key)) {
        const struct escape_part *part = find_part(r, &key);
        return part != NULL ? part->value : no_origin;
    }
    return r != NULL ? part_of_whole(w, r) : value_of(w, base);
}

/* The function that the call e names, or NULL for a call through a
   value, which keeps nothing by `M-15`. */
static const struct symbol *called(const struct expr *e)
{
    const struct symbol *sym = e->as.call.callee->symbol;

    return sym != NULL && (sym->kind == SYMBOL_FN ||
                           sym->kind == SYMBOL_EXTERN_FN)
               ? sym
               : NULL;
}

/* Whether a value of type part may lie in a place of type whole: part is
   whole, a class of its chain, or a type of one of its parts. A type
   parameter and an interface may stand for any type. met holds the types
   with fields met in this walk, in none of which part lies. */
static bool may_lie_in(const struct type *part, const struct type *whole,
                       struct ptr_set *met)
{
    size_t i;

    if (part == NULL || whole == NULL) {
        return false;
    }
    if (part == whole || part->kind == TYPE_PARAM ||
        whole->kind == TYPE_PARAM || part->kind == TYPE_INTERFACE ||
        whole->kind == TYPE_INTERFACE) {
        return true;
    }
    if (part->kind == TYPE_CLASS && whole->kind == TYPE_CLASS &&
        (sema_descends_from(part, whole) || sema_descends_from(whole, part))) {
        return true;
    }
    switch (whole->kind) {
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return may_lie_in(part, whole->element, met);
    case TYPE_TUPLE:
        for (i = 0; i < whole->param_count; i++) {
            if (may_lie_in(part, whole->params[i], met)) {
                return true;
            }
        }
        return false;
    case TYPE_STRUCT:
    case TYPE_CLASS:
        if (!ptr_set_add(met, whole)) {
            return false;
        }
        for (i = 0; i < whole->field_count; i++) {
            if (whole->fields[i].form != FIELD_TABLE &&
                may_lie_in(part, whole->fields[i].type, met)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

/* The answer of may_lie_in in a walk of its own. */
static bool points_into(const struct type *part, const struct type *place)
{
    struct ptr_set met = {0};
    bool lies = may_lie_in(part, place, &met);

    ptr_set_free(&met);
    return lies;
}

/* Whether a pointer that a value of type t holds may point into a place of
   type place. bytes is the type `byte`, which a `str` points at. met holds the
   types with fields met in this walk, none of which has such a pointer. */
static bool may_point_into(const struct type *t, const struct type *place,
                           const struct type *bytes, struct ptr_set *met)
{
    size_t i;

    switch (t->kind) {
    case TYPE_PARAM:
        return true;
    case TYPE_POINTER:
    case TYPE_SLICE:
        return points_into(t->element, place);
    case TYPE_STR:
        return points_into(bytes, place);
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return may_point_into(t->element, place, bytes, met);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (may_point_into(t->params[i], place, bytes, met)) {
                return true;
            }
        }
        return false;
    case TYPE_STRUCT:
    case TYPE_CLASS:
        if (!ptr_set_add(met, t)) {
            return false;
        }
        for (i = 0; i < t->field_count; i++) {
            if (t->fields[i].form != FIELD_TABLE &&
                may_point_into(t->fields[i].type, place, bytes, met)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

/* Whether the result of type result may hold the reference that the
   argument arg is. DESIGN: a pointer, a slice and a `str` always may, by
   `M-11` of docs/v2-spec.md, whatever they point at, since `M-19` names the
   getter that gives another object. An aggregate may where a pointer in it
   has the type of a part of the place that arg points at. So `c.turn(a)` of
   a struct that holds a pointer gives a value that passes on, and
   `r.canvas()`, which holds `r`, does not. */
static bool may_pass_on(const struct escape_walk *w,
                        const struct type *result, const struct expr *arg)
{
    const struct type *t = under_none(arg->type);
    const struct type *bytes = sema_builtin(w->c, TYPE_U8);
    struct ptr_set met = {0};
    bool may;

    result = under_none(result);
    if (result == NULL || t == NULL || is_view(result) || !is_view(t)) {
        return true;
    }
    may = may_point_into(result, t->kind == TYPE_STR ? bytes : t->element,
                         bytes, &met);
    ptr_set_free(&met);
    return may;
}

/* The values a handler gives its call. */
struct yields {
    const struct escape_walk *w;
    struct origin value;
};

/* A handler inside the handler gives its values to another call. */
static bool yield_expr(void *data, const struct expr *e)
{
    (void)data;
    return e->kind != EXPR_CALL;
}

static bool yield_stmt(void *data, const struct stmt *s)
{
    struct yields *y = data;

    if (s->kind == STMT_YIELD && s->as.yielded != NULL) {
        y->value = join(y->w, y->value, value_of(y->w, s->as.yielded));
    }
    return true;
}

/* Whether the function sym gives heap text, which `M-10` of docs/v2-spec.md
   lists by name. DESIGN: heap text is no local reference, whatever the
   function read to make it, so `return text.copy(out.text());` of a local
   builder passes. The marks say what a function stores and not what it
   allocates, so the names stand here, beside the rule that has them.
   `take` and `take_in` are the forms of the builder of today, until step
   L2 of v2 replaces it. */
static bool gives_heap_text(const struct escape_walk *w,
                            const struct symbol *sym)
{
    static const char *const names[] = {"format", "copy",    "join",
                                        "lower",  "upper",   "to_c",
                                        "take",   "take_in"};
    const struct item *it = sym->item;
    const struct name *name = it != NULL ? &it->name : &sym->name;
    size_t i;

    if (sym->home != NULL ? strcmp(sym->home->module, TEXT_MODULE) != 0
                          : !sema_name_is(&w->c->module_name, TEXT_MODULE)) {
        return false;
    }
    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (sema_name_is(name, names[i])) {
            return true;
        }
    }
    return false;
}

/* The origin of what the call e gives. DESIGN: the result may be any
   argument at a parameter without `keep`, or lie in it, so it has the local
   half of each, by `M-11`. An object that `T(args)` makes is no result: its
   `construct` cannot store an argument it does not keep, and a local
   reference is refused where it does. Neither is the result of an
   `extern fn`, since C reads its argument during the call alone, by
   `M-17`. */
static struct origin call_value(const struct escape_walk *w,
                                const struct expr *e)
{
    const struct symbol *sym = called(e);
    struct yields y = {w, no_origin};
    struct ast_visitor v = {yield_expr, yield_stmt, NULL};
    bool passes = e->as.call.builds == NULL &&
                  (sym == NULL || (sym->kind != SYMBOL_EXTERN_FN &&
                                   !gives_heap_text(w, sym)));
    size_t i;

    for (i = 0; passes && i < e->as.call.arg_count; i++) {
        if (!sema_keeps(sym, i) &&
            may_pass_on(w, e->type, e->as.call.args[i])) {
            struct origin o = value_of(w, e->as.call.args[i]);
            o.lent = 0;
            y.value = join(w, y.value, o);
        }
    }
    if (e->as.call.handler.kind == HANDLE_BLOCK) {
        v.data = &y;
        ast_walk_block(&v, e->as.call.handler.body);
    }
    return y.value;
}

/* The join of the origins of a list of values. */
static struct origin list_value(const struct escape_walk *w,
                                struct expr *const *list, size_t count)
{
    struct origin o = no_origin;
    size_t i;

    for (i = 0; i < count; i++) {
        o = join(w, o, value_of(w, list[i]));
    }
    return o;
}

/* The origin of the value e. A value whose type holds no pointer has
   none. */
static struct origin value_of(const struct escape_walk *w,
                              const struct expr *e)
{
    const struct escape_local *r;
    const struct type *base;
    struct origin o = no_origin;
    size_t i;

    if (e == NULL || !sema_holds_pointer(e->type)) {
        return no_origin;
    }
    switch (e->kind) {
    case EXPR_NAME:
        r = find(w, e->symbol);
        return r != NULL ? r->value : no_origin;
    case EXPR_UNARY:
        if (e->as.unary.op == TOKEN_STAR) {
            return read_through(w, value_of(w, e->as.unary.operand));
        }
        return e->as.unary.op == TOKEN_AMP ? place_of(w, e->as.unary.operand)
                                           : no_origin;
    case EXPR_CAST:
        return value_of(w, e->as.cast.operand);
    case EXPR_SLICE:
        if (is_view(e->as.slice.base->type)) {
            return value_of(w, e->as.slice.base);
        }
        o = place_of(w, e->as.slice.base);
        if (o.address) {
            o.made = e;
            o.address = false;
        }
        return o;
    case EXPR_FIELD:
    case EXPR_INDEX:
        base = e->kind == EXPR_FIELD ? e->as.field.base->type
                                     : e->as.index.base->type;
        /* `xs.ptr` is the address that a slice, a `str` or an array has. */
        if (e->kind == EXPR_FIELD && base != NULL &&
            (base->kind == TYPE_SLICE || base->kind == TYPE_STR)) {
            return value_of(w, e->as.field.base);
        }
        if (e->kind == EXPR_FIELD && base != NULL &&
            base->kind == TYPE_ARRAY) {
            return place_of(w, e->as.field.base);
        }
        if (is_view(base)) {
            return read_through(w, value_of(w, e->kind == EXPR_FIELD
                                                   ? e->as.field.base
                                                   : e->as.index.base));
        }
        return part_value(w, e);
    case EXPR_BINARY:
        /* `q ?? &x` is the value of either side. Every other operator that
           gives a pointer calls a hook, whose result has the local half
           alone, as that of a call. */
        o = join(w, value_of(w, e->as.binary.left),
                 value_of(w, e->as.binary.right));
        if (e->as.binary.op != TOKEN_QUESTION_QUESTION) {
            o.lent = 0;
        }
        return o;
    case EXPR_TUPLE:
        return list_value(w, e->as.tuple.elements, e->as.tuple.count);
    case EXPR_ARRAY_LIT:
        return list_value(w, e->as.array_lit.elements, e->as.array_lit.count);
    case EXPR_ARRAY_REPEAT:
        return value_of(w, e->as.array_repeat.value);
    case EXPR_STRUCT_LIT:
        for (i = 0; i < e->as.struct_lit.field_count; i++) {
            o = join(w, o, value_of(w, e->as.struct_lit.fields[i].value));
        }
        return o;
    case EXPR_SLICE_LIT:
        for (i = 0; i < e->as.slice_lit.field_count; i++) {
            o = join(w, o, value_of(w, e->as.slice_lit.fields[i].value));
        }
        return o;
    case EXPR_ALLOC:
        /* DESIGN: an object of `alloc T { }` holds what the literal gives
           its fields, so its pointer has the origin of the literal. */
        o = value_of(w, e->as.alloc.value);
        o.boxed = o.local > 0;
        return o;
    case EXPR_CALL:
        return call_value(w, e);
    default:
        return no_origin;
    }
}

/* Append e as a program writes it, for a message. A part of an expression
   that a message has no use for is written as `...`. */
static void write_expr(struct text *out, const struct expr *e)
{
    if (e == NULL) {
        return;
    }
    switch (e->kind) {
    case EXPR_NAME:
        text_append_bytes(out, e->as.name.text, e->as.name.length);
        return;
    case EXPR_INT:
        text_append_bytes(out, e->spelling.bytes, e->spelling.length);
        return;
    case EXPR_UNARY:
        text_append(out, e->as.unary.op == TOKEN_AMP    ? "&"
                         : e->as.unary.op == TOKEN_STAR ? "*"
                                                        : "-");
        write_expr(out, e->as.unary.operand);
        return;
    case EXPR_FIELD:
        write_expr(out, e->as.field.base);
        text_append(out, ".");
        if (e->as.field.element && e->as.field.name.length > 1) {
            text_append_bytes(out, e->as.field.name.text + 1,
                              e->as.field.name.length - 1);
        } else {
            text_append_bytes(out, e->as.field.name.text,
                              e->as.field.name.length);
        }
        return;
    case EXPR_INDEX:
        write_expr(out, e->as.index.base);
        text_append(out, "[");
        write_expr(out, e->as.index.index);
        text_append(out, "]");
        return;
    case EXPR_SLICE:
        write_expr(out, e->as.slice.base);
        text_append(out, "[");
        write_expr(out, e->as.slice.low);
        text_append(out, "..");
        write_expr(out, e->as.slice.high);
        text_append(out, "]");
        return;
    case EXPR_CAST:
        write_expr(out, e->as.cast.operand);
        return;
    case EXPR_CALL:
        write_expr(out, e->as.call.callee);
        text_append(out, "(...)");
        return;
    case EXPR_ALLOC:
        text_append(out, "alloc ");
        write_expr(out, e->as.alloc.value);
        return;
    case EXPR_STRUCT_LIT:
        text_append_bytes(out, e->as.struct_lit.name.text,
                          e->as.struct_lit.name.length);
        text_append(out, " { ... }");
        return;
    case EXPR_TUPLE:
        text_append(out, "(...)");
        return;
    case EXPR_ARRAY_LIT:
    case EXPR_ARRAY_REPEAT:
        text_append(out, "[...]");
        return;
    default:
        break;
    }
    text_append(out, "...");
}

/* The text of the expression that made the reference of o. */
static void write_reference(struct text *out, struct origin o)
{
    text_append(out, o.address ? "&" : "");
    write_expr(out, o.made);
}

/* Refuse the reference of o at pos, which would outlive its local. */
static void refuse_local(struct escape_walk *w, struct pos pos,
                         struct origin o)
{
    const struct escape_local *r = &w->locals[o.local - 1];
    const struct name *n = &r->symbol->name;
    struct text made = {0};

    if (w->quiet) {
        return;
    }
    write_reference(&made, o);
    sema_check_at(w->c, NAME_ESCAPING_LOCAL, pos,
                  "`%s` refers to the %s `%.*s`, which ends at line %d",
                  text_cstr(&made),
                  r->symbol->kind == SYMBOL_PARAM ? "parameter" : "local",
                  (int)n->length, n->text, r->ends);
    text_free(&made);
}

/* Refuse to store the value of origin o, which is derived from a parameter
   without `keep`. by is the function that would store it, or NULL for a
   `=`. */
static void refuse_lent(struct escape_walk *w, struct pos pos,
                        struct origin o, const struct symbol *by)
{
    const struct symbol *sym = w->locals[o.lent - 1].symbol;
    const struct name *n = &sym->name;
    const struct name *f =
        by == NULL ? NULL : by->item != NULL ? &by->item->name : &by->name;

    if (w->quiet) {
        return;
    }
    if (sym->caught) {
        sema_error_at(w->c, pos, "`%.*s` outlives its `catch`",
                      (int)n->length, n->text);
    } else if (f != NULL) {
        sema_check_at(w->c, NAME_ESCAPING_LOCAL, pos,
                      "`%.*s` is not marked `keep`, so `%.*s` cannot store it",
                      (int)n->length, n->text, (int)f->length, f->text);
    } else {
        sema_check_at(w->c, NAME_ESCAPING_LOCAL, pos,
                      "`%.*s` is not marked `keep` and cannot be stored",
                      (int)n->length, n->text);
    }
}

/* Give the record at index at the origin and the parts of value: the parts
   a tuple, a struct or an array literal holds, or those of the local value
   names. Any other value leaves the record with no parts it follows. */
static void take_value(struct escape_walk *w, size_t at,
                       const struct expr *value)
{
    struct escape_local *from;
    struct part_key key;
    struct origin o = value_of(w, value);
    size_t i;

    forget_parts(&w->locals[at]);
    w->locals[at].value = o;
    if (value == NULL) {
        return;
    }
    memset(&key, 0, sizeof key);
    switch (value->kind) {
    case EXPR_TUPLE:
    case EXPR_ARRAY_LIT: {
        size_t count = value->kind == EXPR_TUPLE ? value->as.tuple.count
                                                 : value->as.array_lit.count;
        for (i = 0; i < count; i++) {
            const struct expr *part = value->kind == EXPR_TUPLE
                                          ? value->as.tuple.elements[i]
                                          : value->as.array_lit.elements[i];
            key.numbered = true;
            key.number = i;
            set_part(&w->locals[at], &key, value_of(w, part));
        }
        w->locals[at].parted = true;
        return;
    }
    case EXPR_STRUCT_LIT:
        for (i = 0; i < value->as.struct_lit.field_count; i++) {
            key.field = value->as.struct_lit.fields[i].name;
            set_part(&w->locals[at], &key,
                     value_of(w, value->as.struct_lit.fields[i].value));
        }
        w->locals[at].parted = true;
        return;
    case EXPR_NAME:
        from = find(w, value->symbol);
        if (from == NULL || !from->parted || from == &w->locals[at]) {
            return;
        }
        for (i = 0; i < from->part_count; i++) {
            set_part(&w->locals[at], &from->parts[i].key,
                     from->parts[i].value);
        }
        w->locals[at].parted = true;
        return;
    default:
        return;
    }
}

/* DESIGN: the local that the place e lies in, as its index plus 1, or 0
   for every other place. A place in a local, or reached through a
   reference to one, lives as long as that local. A module variable and
   memory that a pointer reaches outlive the function or have an end it
   cannot prove, so `M-12` counts both as outside the scope of every
   local. */
static size_t anchor_of(const struct escape_walk *w, const struct expr *e)
{
    const struct escape_local *r;
    const struct expr *base;
    struct origin o;

    switch (e->kind) {
    case EXPR_NAME:
        r = find(w, e->symbol);
        return r != NULL ? index_of(w, r) : 0;
    case EXPR_FIELD:
    case EXPR_INDEX:
        base = e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
        if (!is_view(base->type)) {
            return anchor_of(w, base);
        }
        break;
    case EXPR_UNARY:
        if (e->as.unary.op != TOKEN_STAR) {
            return 0;
        }
        base = e->as.unary.operand;
        break;
    default:
        return 0;
    }
    o = value_of(w, base);
    return o.boxed ? 0 : o.local;
}

/* The record of the local whose part the place target lies in, without
   a pointer between them, with the key of that part in *key. *exact is
   true where target is the part itself and false where it lies inside
   it. NULL for a part read at an index known at run time alone, and for
   every other place. */
static struct escape_local *store_part(const struct escape_walk *w,
                                       const struct expr *target,
                                       struct part_key *key, bool *exact)
{
    const struct expr *e = target;

    *exact = true;
    while (e != NULL && (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX)) {
        const struct expr *base =
            e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
        if (base->type == NULL || base->type->kind == TYPE_POINTER ||
            base->type->kind == TYPE_SLICE) {
            return NULL;
        }
        if (base->kind == EXPR_NAME) {
            struct escape_local *r = parted_base(w, e);
            return r != NULL && part_key_of(w, e, key) ? r : NULL;
        }
        *exact = false;
        e = base;
    }
    return NULL;
}

/* The origins of held after a store of a value of origin o into target, a
   place inside held. A store into a part the record follows gives that part
   the origin, or the join of the two for a place inside the part and for a
   `=` that may not run. Any other store leaves the record with no parts it
   follows. */
static void store_into_part(struct escape_walk *w, struct escape_local *held,
                            const struct expr *target, struct origin o)
{
    struct part_key key;
    bool exact;

    held->value = join(w, held->value, o);
    if (!held->parted) {
        return;
    }
    if (store_part(w, target, &key, &exact) != held) {
        if (o.local > 0 || o.lent > 0) {
            forget_parts(held);
        }
        return;
    }
    if (!exact || held->depth != w->depth) {
        const struct escape_part *part = find_part(held, &key);
        o = join(w, part != NULL ? part->value : no_origin, o);
    }
    set_part(held, &key, o);
}

/* A `=` of value to target. DESIGN: a value derived from a parameter
   without `keep` may stand in a part of a local, which ends with the call.
   The local then has that origin, so storing or keeping it is refused in
   its place. */
static void check_store(struct escape_walk *w, const struct expr *target,
                        const struct expr *value)
{
    struct origin o = value_of(w, value);
    size_t at = anchor_of(w, target);
    struct escape_local *held = at > 0 ? &w->locals[at - 1] : NULL;

    if (o.local > 0 &&
        (held == NULL || held->depth < depth_of(w, o.local))) {
        refuse_local(w, value->pos, o);
        return;
    }
    if (o.lent > 0 && (held == NULL || held->depth < depth_of(w, o.lent))) {
        refuse_lent(w, value->pos, o, NULL);
        return;
    }
    if (held == NULL) {
        return;
    }
    if (target->kind != EXPR_NAME) {
        store_into_part(w, held, target, o);
    } else if (held->depth == w->depth) {
        take_value(w, at - 1, value);
    } else {
        forget_parts(held);
        held->value = join(w, held->value, o);
    }
}

/* The local reference that the argument e holds, or that lies in the place
   it points at, by the last part of `M-11`. shown is the expression that a
   message names. */
static struct origin held_by(const struct escape_walk *w,
                             const struct expr *e, const struct expr **shown)
{
    const struct type *t = under_none(e->type);
    struct origin o = value_of(w, e);

    *shown = e;
    /* A value of a type parameter is passed as it is, and the function
       that takes it knows no part to read. */
    if (t == NULL || o.local == 0 || t->kind == TYPE_PARAM) {
        return no_origin;
    }
    if (!is_view(t) || o.boxed) {
        return o;
    }
    if (t->kind == TYPE_STR ||
        (t->element->kind != TYPE_INTERFACE &&
         !sema_holds_pointer(t->element))) {
        return no_origin;
    }
    while (e->kind == EXPR_CAST) {
        e = e->as.cast.operand;
    }
    if (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_AMP) {
        *shown = e->as.unary.operand;
        return value_of(w, e->as.unary.operand);
    }
    return read_through(w, o);
}

/* The arguments of the call e, by `M-11`, `M-12` and `M-14`. DESIGN: an
   operator hook that the compiler calls is exempt from the refusal of an
   argument that holds a local reference. The program wrote an operator and
   no argument, and no other form of it exists. */
static void check_arguments(struct escape_walk *w, const struct expr *e)
{
    const struct symbol *sym = called(e);
    size_t first = e->as.call.builds != NULL ? 1 : 0;
    bool hook = sym != NULL && sym->item != NULL && sym->item->is_operator;
    size_t i;

    for (i = 0; i < e->as.call.arg_count; i++) {
        const struct expr *arg = e->as.call.args[i];
        const struct expr *shown;
        struct origin o;
        if (sema_keeps(sym, i + first)) {
            o = value_of(w, arg);
            if (o.local > 0) {
                refuse_local(w, arg->pos, o);
            } else if (o.lent > 0) {
                refuse_lent(w, arg->pos, o, sym);
            }
            continue;
        }
        o = hook ? no_origin : held_by(w, arg, &shown);
        if (o.local > 0 && !w->quiet) {
            struct text named = {0};
            struct text made = {0};
            write_expr(&named, shown);
            write_reference(&made, o);
            sema_check_at(w->c, NAME_ESCAPING_LOCAL, arg->pos,
                          "`%s` holds the local reference `%s`, pass it "
                          "alone", text_cstr(&named), text_cstr(&made));
            text_free(&named);
            text_free(&made);
        }
    }
}

/* An anonymous function is a frame of its own: its `return` leaves it,
   and no `yield` crosses into it. */
static void walk_function(struct escape_walk *w, const struct item *it)
{
    const struct item *frame = w->frame;
    int handler = w->handler;
    int ends = it->body != NULL ? it->body->end.line : 0;
    size_t i;

    w->frame = it;
    w->handler = -1;
    w->depth++;
    if (it->self != NULL) {
        if (it->keep_self) {
            declare(w, it->self, w->depth, ends);
        } else {
            declare_lent(w, it->self, w->depth, ends);
        }
    }
    for (i = 0; i < it->param_count; i++) {
        if (it->params[i].symbol == NULL) {
            continue;
        }
        if (it->params[i].keep) {
            declare(w, it->params[i].symbol, w->depth, ends);
        } else {
            declare_lent(w, it->params[i].symbol, w->depth, ends);
        }
    }
    walk_block(w, it->body, false);
    w->depth--;
    w->frame = frame;
    w->handler = handler;
}

static void walk_handler(struct escape_walk *w, const struct handler *h)
{
    int handler = w->handler;

    if (h->kind != HANDLE_BLOCK || h->body == NULL) {
        return;
    }
    w->handler = w->depth + 1;
    if (h->symbol != NULL) {
        declare_lent(w, h->symbol, w->depth + 1, h->body->end.line);
    }
    walk_block(w, h->body, true);
    w->handler = handler;
}

static void walk_list(struct escape_walk *w, struct expr *const *list,
                      size_t count)
{
    size_t i;

    for (i = 0; list != NULL && i < count; i++) {
        walk_expr(w, list[i]);
    }
}

/* The parts of a call, without a check of its arguments. */
static void walk_call(struct escape_walk *w, const struct expr *e)
{
    walk_expr(w, e->as.call.callee);
    walk_list(w, e->as.call.args, e->as.call.arg_count);
    walk_handler(w, &e->as.call.handler);
}

/* DESIGN: a call that the compiler wrote is no argument of the program, so
   the calls of a format literal, of the hooks of a loop and of the default
   equality and hash are walked for their parts alone. */
static bool visit_expr(void *data, const struct expr *e)
{
    struct escape_walk *w = data;
    size_t i;

    switch (e->kind) {
    case EXPR_CALL:
        check_arguments(w, e);
        walk_call(w, e);
        return false;
    case EXPR_BINARY:
        walk_expr(w, e->as.binary.left);
        walk_expr(w, e->as.binary.right);
        return false;
    case EXPR_FORMAT:
        for (i = 0; i < e->as.format.count; i++) {
            walk_expr(w, e->as.format.parts[i].value);
        }
        return false;
    case EXPR_FN:
        walk_function(w, e->as.fn);
        return false;
    default:
        return true;
    }
}

static void walk_expr(struct escape_walk *w, const struct expr *e)
{
    struct ast_visitor v = {visit_expr, NULL, NULL};

    v.data = w;
    ast_walk_expr(&v, e);
}

/* The origin of part i of the tuple value, for a name that a destructuring
   takes. A local the record follows the parts of gives the origin of the
   part, and any other value its own. */
static struct origin taken_part(const struct escape_walk *w,
                                const struct expr *value, size_t i)
{
    struct escape_local *r =
        value->kind == EXPR_NAME ? find(w, value->symbol) : NULL;
    struct part_key key;
    const struct escape_part *part;

    if (r == NULL) {
        return value_of(w, value);
    }
    if (!r->parted) {
        return part_of_whole(w, r);
    }
    memset(&key, 0, sizeof key);
    key.numbered = true;
    key.number = i;
    part = find_part(r, &key);
    return part != NULL ? part->value : no_origin;
}

/* Declare the names a `let` binds, each with the origin of its part of the
   value. */
static void walk_let(struct escape_walk *w, const struct stmt *s)
{
    const struct expr *value = s->as.let.value;
    size_t i;
    size_t at;

    walk_expr(w, value);
    if (s->as.let.otherwise != NULL) {
        walk_block(w, s->as.let.otherwise, true);
    }
    if (s->as.let.name_count == 0) {
        if (s->as.let.symbol != NULL) {
            at = declare(w, s->as.let.symbol, w->depth, w->ends);
            take_value(w, at, value);
        }
        return;
    }
    for (i = 0; i < s->as.let.name_count; i++) {
        const struct expr *part =
            value != NULL && value->kind == EXPR_TUPLE &&
                    i < value->as.tuple.count
                ? value->as.tuple.elements[i]
                : value;
        if (s->as.let.names[i].symbol == NULL) {
            continue;
        }
        at = declare(w, s->as.let.names[i].symbol, w->depth, w->ends);
        /* A name whose type holds no reference holds none of the
           value, by T384 of docs/audit/tests-findings.md. */
        if (value == NULL ||
            !sema_holds_pointer(s->as.let.names[i].symbol->type)) {
            continue;
        }
        if (part != value) {
            take_value(w, at, part);
        } else {
            w->locals[at].value = taken_part(w, value, i);
        }
    }
}

/* The arms of a `switch`. */
static void walk_arms(struct escape_walk *w, const struct switch_arm *arms,
                      size_t count)
{
    size_t i;

    for (i = 0; arms != NULL && i < count; i++) {
        walk_expr(w, arms[i].test != NULL ? arms[i].test : arms[i].value);
        w->depth++;
        walk_stmt(w, arms[i].body);
        w->depth--;
    }
}

/* DESIGN: a `=` late in the body of a loop reaches the statements before it
   in the next turn. The body is therefore walked twice, first without
   messages. A loop inside that first pass is walked once, so the work stays
   below the square of the nesting. */
static void walk_loop_body(struct escape_walk *w, const struct block *body)
{
    if (!w->quiet) {
        w->quiet = true;
        walk_block(w, body, true);
        w->quiet = false;
    }
    walk_block(w, body, true);
}

/* The origin of the element that a turn of the loop s gives. DESIGN: an
   element of an array holds what the array holds, and `&e` gives a
   reference into e. An element that a hook gives by value has no origin,
   since `M-11` names the walk of an array alone. */
static struct origin element_of(const struct escape_walk *w,
                                const struct stmt *s)
{
    const struct expr *over = s->as.for_loop.over;
    const struct expr *start = s->as.for_loop.hooks.start;
    struct origin o;

    if (start != NULL) {
        return s->as.for_loop.by_pointer ? value_of(w, start) : no_origin;
    }
    if (over == NULL) {
        return no_origin;
    }
    if (s->as.for_loop.by_pointer) {
        return is_view(over->type) ? value_of(w, over) : place_of(w, over);
    }
    o = value_of(w, over);
    return is_view(over->type) ? read_through(w, o) : o;
}

static void walk_for(struct escape_walk *w, const struct stmt *s)
{
    const struct iteration *it = &s->as.for_loop.hooks;
    const struct block *body = s->as.for_loop.body;
    struct origin o;
    size_t i;

    walk_expr(w, s->as.for_loop.low);
    walk_expr(w, s->as.for_loop.high);
    walk_expr(w, s->as.for_loop.step);
    if (it->start == NULL) {
        walk_expr(w, s->as.for_loop.over);
    }
    walk_expr(w, it->start);
    walk_expr(w, it->step);
    o = element_of(w, s);
    for (i = 0; body != NULL && i < s->as.for_loop.name_count; i++) {
        const struct symbol *name = s->as.for_loop.names[i].symbol;
        if (name != NULL) {
            size_t at = declare(w, name, w->depth + 1, body->end.line);
            if (sema_holds_pointer(name->type)) {
                w->locals[at].value = o;
            }
        }
    }
    if (body != NULL) {
        walk_loop_body(w, body);
    }
}

static void walk_return(struct escape_walk *w, const struct stmt *s)
{
    struct origin o;

    walk_expr(w, s->as.return_value);
    o = value_of(w, s->as.return_value);
    if (o.local > 0 && w->locals[o.local - 1].symbol->frame == w->frame) {
        refuse_local(w, s->as.return_value->pos, o);
    }
}

/* DESIGN: a `yield` gives its value to the expression of the handler,
   which stands outside the handler's block. A reference to a local of
   that block outlives it. One to a local outside the handler goes on
   with the value of the call. */
static void walk_yield(struct escape_walk *w, const struct stmt *s)
{
    struct origin o;

    walk_expr(w, s->as.yielded);
    o = value_of(w, s->as.yielded);
    if (o.local > 0 && w->handler >= 0 &&
        depth_of(w, o.local) >= w->handler) {
        refuse_local(w, s->as.yielded->pos, o);
    }
}

static void walk_stmt(struct escape_walk *w, const struct stmt *s)
{
    size_t i;

    if (s == NULL) {
        return;
    }
    switch (s->kind) {
    case STMT_LET:
    case STMT_CONST:
        walk_let(w, s);
        return;
    case STMT_EXPR:
        walk_expr(w, s->as.expr);
        return;
    case STMT_ASSIGN:
        walk_expr(w, s->as.assign.target);
        walk_expr(w, s->as.assign.value);
        if (s->as.assign.op == TOKEN_ASSIGN) {
            check_store(w, s->as.assign.target, s->as.assign.value);
        }
        return;
    case STMT_IF:
        for (i = 0; i < s->as.if_chain.count; i++) {
            walk_expr(w, s->as.if_chain.branches[i].cond);
            walk_block(w, s->as.if_chain.branches[i].body, true);
        }
        walk_block(w, s->as.if_chain.else_body, true);
        return;
    case STMT_WHILE:
        walk_expr(w, s->as.loop.cond);
        walk_loop_body(w, s->as.loop.body);
        return;
    case STMT_FOR:
        walk_for(w, s);
        return;
    case STMT_DEFER:
        walk_stmt(w, s->as.deferred);
        return;
    case STMT_FAIL:
        walk_expr(w, s->as.fail.value);
        return;
    case STMT_SWITCH:
        walk_expr(w, s->as.switch_stmt.value);
        walk_arms(w, s->as.switch_stmt.arms, s->as.switch_stmt.count);
        w->depth++;
        walk_stmt(w, s->as.switch_stmt.otherwise);
        w->depth--;
        return;
    case STMT_ASSERT:
        walk_expr(w, s->as.assertion.cond);
        return;
    case STMT_RETURN:
        walk_return(w, s);
        return;
    case STMT_YIELD:
        walk_yield(w, s);
        return;
    case STMT_BLOCK:
        walk_block(w, s->as.block, true);
        return;
    case STMT_BREAK:
    case STMT_CONTINUE:
        return;
    }
}

/* Walk the statements of b. The body of a function stands at the depth
   of its parameters, which end with it, and every other block one deeper
   than the block around it. */
static void walk_block(struct escape_walk *w, const struct block *b,
                       bool deep)
{
    int ends = w->ends;
    size_t i;

    if (b == NULL) {
        return;
    }
    if (deep) {
        w->depth++;
    }
    w->ends = b->end.line;
    for (i = 0; i < b->count; i++) {
        walk_stmt(w, b->stmts[i]);
    }
    w->ends = ends;
    if (deep) {
        w->depth--;
    }
}

void sema_check_escapes(struct checker *c, const struct item *it,
                        size_t first)
{
    struct escape_walk w;
    size_t i;

    /* A body with an error has types the pass cannot trust. */
    for (i = first; i < c->diags->count; i++) {
        if (!c->diags->items[i].warning) {
            return;
        }
    }
    if (it->body == NULL || c->ctx.quiet > 0) {
        return;
    }
    memset(&w, 0, sizeof w);
    w.c = c;
    w.handler = -1;
    walk_function(&w, it);
    for (i = 0; i < w.count; i++) {
        free(w.locals[i].parts);
    }
    free(w.locals);
}
