/* The facts of a function, by the last lines on `M-14` of
   docs/v2-decisions.md: where its result holds a parameter or a part of one,
   and which part of a parameter its body stores past the call. A library file
   carries them. A body that hands on a reference to a local by them has a leak,
   which sema_escape.c reports.

   DESIGN: a fact is one that every run of the body shows, and a program without
   one is judged as it was. After a store, and after a value is made, everything
   takes it back but the few forms that change no object of a program in any
   program, and an `=` to a place that can hold no pointer: see visit_expr,
   visit_stmt, is_harmless and is_number. A form that is not on that list is an
   event. The list is not to grow for one program more that is refused. So the
   walk goes over each body once, in the order of the text, and counts the
   events. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "arena.h"
#include "ptrset.h"
#include "sema_checker.h"

/* DESIGN: a pointer is no step, so `(*i).p` and `i.p` are one path, and what a
   pointer to an object holds is what the object holds. */
static const struct fact_path no_path;

static const struct type *unwrapped(const struct type *t)
{
    while (t != NULL && t->kind == TYPE_OPTIONAL) {
        t = t->element;
    }
    return t;
}

static bool is_variable(const struct symbol *s)
{
    return s != NULL && s->kind == SYMBOL_GLOBAL;
}

static bool is_address(const struct type *t)
{
    t = unwrapped(t);
    return t != NULL && (t->kind == TYPE_POINTER || t->kind == TYPE_SLICE ||
                         t->kind == TYPE_STR);
}

static bool find_field(const struct type *t, const struct name *name,
                       struct fact_step *out)
{
    size_t i;

    for (; t != NULL; t = t->kind == TYPE_CLASS ? t->base : NULL) {
        if (t->generic != NULL) {
            t = t->generic;
        }
        for (i = 0; i < t->field_count; i++) {
            if (types_same_name(&t->fields[i].name, name)) {
                out->of = t;
                out->index = (uint32_t)i;
                return true;
            }
        }
    }
    return false;
}

/* The step that reads the field name of a value of type of, a pointer to one
   included. False where there is none. */
static bool step_of(const struct type *of, const struct name *name,
                    struct fact_step *out)
{
    of = unwrapped(of);
    if (of != NULL && of->kind == TYPE_POINTER) {
        of = unwrapped(of->element);
    }
    if (of == NULL) {
        return false;
    }
    if (of->kind == TYPE_TUPLE && name->length > 1) {
        size_t i;
        out->of = NULL;
        out->index = 0;
        for (i = 1; i < name->length && out->index < FACT_ELEMENTS; i++) {
            out->index = out->index * 10 + (uint32_t)(name->text[i] - '0');
        }
        out->index = out->index < FACT_ELEMENTS ? out->index + 1 : 0;
        return true;
    }
    return (of->kind == TYPE_STRUCT || of->kind == TYPE_CLASS) &&
           !of->is_union && find_field(of, name, out);
}

/* The step that reads the element at index, or at an unknown one for NULL. */
static struct fact_step element_step(const struct expr *index)
{
    struct fact_step s = {NULL, 0};

    if (index != NULL && index->kind == EXPR_INT &&
        index->as.integer < FACT_ELEMENTS) {
        s.index = (uint32_t)index->as.integer + 1;
    }
    return s;
}

enum fact_read {
    READ_NOTHING,                   /* the walk follows no such part */
    READ_PART,                      /* the step in *out */
    READ_SAME                       /* no step, the object of the class above */
};

/* The step of the field or the index e. */
static enum fact_read fact_read(const struct expr *e, struct fact_step *out)
{
    if (e->kind == EXPR_INDEX) {
        *out = element_step(e->as.index.index);
        return READ_PART;
    }
    if (!step_of(e->as.field.base->type, &e->as.field.name, out)) {
        return READ_NOTHING;
    }
    /* The object of the class above is no part of its own, since `b.s` reads a
       field of it. */
    return out->of != NULL && out->of->kind == TYPE_CLASS &&
                   out->of->fields[out->index].form == FIELD_BASE
               ? READ_SAME
               : READ_PART;
}

/* Whether a value whose element or field stands at held has at the place that
   read names what held says. DESIGN: the element 0 of a value is every element
   of it, as `[x; n]` gives, and the element 0 of a read is one at an index that
   is known at run time alone. */
static bool reads(const struct fact_step *held, const struct fact_step *read)
{
    return held->of == read->of &&
           (held->index == read->index ||
            (held->of == NULL && held->index == 0));
}

/* Whether one of the two paths of a value starts with the other. */
static bool leads(const struct fact_path *held, const struct fact_path *read)
{
    size_t count = held->count < read->count ? held->count : read->count;
    size_t i;

    for (i = 0; i < count; i++) {
        if (!reads(&held->steps[i], &read->steps[i])) {
            return false;
        }
    }
    return true;
}

static bool same_path(const struct fact_path *a, const struct fact_path *b)
{
    size_t i;

    if (a->count != b->count) {
        return false;
    }
    for (i = 0; i < a->count; i++) {
        if (a->steps[i].of != b->steps[i].of ||
            a->steps[i].index != b->steps[i].index) {
            return false;
        }
    }
    return true;
}

/* Put the steps of tail from index at on behind out. False where the path would
   be too long. */
static bool append(struct fact_path *out, const struct fact_path *tail,
                   size_t at)
{
    for (; at < tail->count; at++) {
        if (out->count == FACT_STEPS) {
            return false;
        }
        out->steps[out->count++] = tail->steps[at];
    }
    return true;
}

/* Whether arg is the address of a place that holds the object itself, whose
   class is then the one of its type. */
static bool is_object(const struct expr *arg)
{
    return arg->kind == EXPR_UNARY && arg->as.unary.op == TOKEN_AMP &&
           arg->as.unary.operand->kind != EXPR_UNARY &&
           arg->as.unary.operand->type != NULL &&
           arg->as.unary.operand->type->kind == TYPE_CLASS;
}

/* The function whose body the call e surely runs, or NULL. DESIGN: a call
   through the table of a class may run the body of a class below. It counts as
   the one it names where the object lies in a place of its own type, or where
   nothing can replace the function, see mark_all_replaced. */
static const struct symbol *runs(const struct expr *e)
{
    const struct symbol *s = e->as.call.callee->symbol;
    const struct item *it = s != NULL ? s->item : NULL;

    if (s == NULL || s->kind != SYMBOL_FN || e->as.call.builds != NULL ||
        (it != NULL && it->contract == FN_ABSTRACT)) {
        return NULL;
    }
    if (e->as.call.dispatch != NULL &&
        !(e->as.call.arg_count > 0 && is_object(e->as.call.args[0]))) {
        const struct symbol *of = s;
        if (it != NULL && it->copied_from != NULL &&
            it->copied_from->symbol != NULL) {
            of = it->copied_from->symbol;
        }
        if (s->home != NULL || s->replaced || of->replaced) {
            return NULL;
        }
    }
    return s;
}

const struct fn_facts *sema_facts_of(const struct expr *e)
{
    const struct symbol *s = runs(e);

    if (s == NULL) {
        return NULL;
    }
    /* The function of a copy of a generic has the facts of the generic. */
    while (s->facts == NULL && s->item != NULL &&
           s->item->copied_from != NULL && s->item->copied_from != s->item &&
           s->item->copied_from->symbol != NULL) {
        s = s->item->copied_from->symbol;
    }
    if (s->facts == NULL && s->item != NULL && s->item->symbol != NULL) {
        s = s->item->symbol;
    }
    return s->facts;
}

/* Mark each function above the class t that a class may replace: those that t
   has its own of, and each public one where open is set. DESIGN: another module
   may put a class below a public one, and replace a public function of it or of
   a class above it. The library file of this module does not know. */
static void mark_replaced(const struct type *t, bool open)
{
    const struct type *up;
    size_t i;
    size_t j;

    for (up = t; up != NULL; up = up->base) {
        up = up->generic != NULL ? up->generic : up;
        for (j = 0; j < up->member_count; j++) {
            const struct item *m = up->members[j];
            if (m->kind != ITEM_FN || m->symbol == NULL) {
                continue;
            }
            for (i = 0; up != t && !m->symbol->replaced &&
                        i < t->member_count; i++) {
                m->symbol->replaced =
                    t->members[i]->kind == ITEM_FN &&
                    t->members[i]->contract == FN_CONCRETE &&
                    types_same_name(&t->members[i]->name, &m->name);
            }
            m->symbol->replaced =
                m->symbol->replaced || (open && m->vis == VIS_PUB);
        }
    }
}

/* Mark the functions that a class of the module or of a later one may replace. */
static void mark_all_replaced(const struct module *m)
{
    size_t i;

    for (i = 0; i < m->item_count; i++) {
        const struct item *it = m->items[i];
        const struct type *t = it->symbol != NULL ? it->symbol->type : NULL;
        if (it->kind == ITEM_CLASS && t != NULL && t->kind == TYPE_CLASS) {
            mark_replaced(t, it->vis == VIS_PUB);
        }
    }
}

/* What a value holds for certain: at the path in of it lies what the path from
   reads of a parameter, or the address of a local. An empty in is the value
   itself. */
struct atom {
    uint8_t param;                  /* or FACT_OUTSIDE, for a module variable,
                                       or FROM_LOCAL */
    bool inside;                    /* the address of a place inside the object,
                                       which lives as long */
    bool walked;                    /* an element of the loop around has it */
    const struct symbol *local;
    const struct expr *made;        /* the `&x` that gave the address */
    struct fact_path from;
    struct fact_path in;
};

enum { FROM_LOCAL = 254 };
enum { ATOMS_MAX = 32 };            /* of one value */

struct value {
    struct atom *items;
    size_t count;
    size_t capacity;
};

/* A value that was made after so many events. */
struct made {
    struct value value;
    size_t events;
};

/* A name that the body or a parameter declares. */
struct slot {
    struct made made;
    int depth;                      /* of the block that declares it */
    int ends;                       /* the line where that block ends */
};

/* A store that counts where no event follows it. */
struct candidate {
    size_t events;
    bool leaks;                     /* a leak, and else a fact */
    struct fact fact;
    struct sema_leak leak;
};

/* A function of the module. */
struct node {
    struct item *it;
    size_t *callers;
    size_t caller_count;
    size_t caller_capacity;
    size_t waits;                   /* calls of functions not walked yet */
    bool walked;
    bool harmless;                  /* no run of it brings an event */
    bool writes;                    /* one writes more than a local of its own */
    struct fn_facts *facts;
};

struct graph {
    struct ptr_set overlaid;        /* the types whose object may lie over a
                                       pointer, see note_overlaid */
    struct ptr_set viewed;          /* the types whose object a view shows as
                                       one of another type */
    struct node *nodes;
    struct ptr_index by_item;       /* the index of each node */
    size_t at;                      /* the function whose calls are noted */
};

struct facts_walk {
    struct checker *c;
    struct graph *g;
    struct node *node;
    struct arena *mem;              /* the values, freed with the walk */
    struct ptr_index by_symbol;     /* the slot of each name */
    struct slot *slots;
    size_t slot_count;
    size_t slot_capacity;
    struct ptr_index by_call;       /* the value of each call */
    struct made *calls;
    size_t call_count;
    size_t call_capacity;
    struct ptr_set changed;         /* the names with an `=` to them or a part,
                                       but for one that is_number */
    struct candidate *found;
    size_t found_count;
    size_t found_capacity;
    size_t events;                  /* how many the walk met */
    bool harmful;                   /* one of them is more than a loop */
    bool late;                      /* one runs at the end of a block */
    struct value result;            /* what every `return` so far gives */
    bool returned;
    struct value given;             /* what every `return` so far gives that
                                       does not say `none` */
    bool gave;
    bool writes;                    /* the body writes a number behind self */
    bool writes_more;               /* or in another object */
    size_t level;                   /* the conditions around */
    size_t loops;
    bool walks;                     /* the loop around is one of element_of */
    bool deferred;                  /* the walk is in a `defer` */
    bool left;                      /* a way out stands before */
    bool over;                      /* a value was too large to follow */
    int depth;
    int ends;
    int hops;                       /* the locals that a read went through */
};

/* Something may have changed any object. That of a `defer` runs at the end. */
static void event(struct facts_walk *w)
{
    w->events++;
    w->harmful = true;
    w->late = w->late || w->deferred;
}

static struct slot *slot_of(struct facts_walk *w, const struct symbol *s)
{
    uint32_t at;

    return ptr_index_get(&w->by_symbol, s, &at) ? &w->slots[at] : NULL;
}

static void put(struct facts_walk *w, struct value *out, const struct atom *a)
{
    size_t i;

    for (i = 0; i < out->count; i++) {
        const struct atom *o = &out->items[i];
        if (o->param == a->param && o->inside == a->inside &&
            o->local == a->local && same_path(&o->from, &a->from) &&
            same_path(&o->in, &a->in)) {
            return;
        }
    }
    if (out->count == ATOMS_MAX) {
        w->over = true;
        return;
    }
    if (out->count == out->capacity) {
        size_t capacity = out->capacity == 0 ? 2 : 2 * out->capacity;
        struct atom *items = arena_alloc(w->mem, capacity * sizeof *items);
        if (out->count > 0) {
            memcpy(items, out->items, out->count * sizeof *items);
        }
        out->items = items;
        out->capacity = capacity;
    }
    out->items[out->count++] = *a;
}

static void put_all(struct facts_walk *w, struct value *out, struct value v)
{
    size_t i;

    for (i = 0; i < v.count; i++) {
        put(w, out, &v.items[i]);
    }
}

/* What the value m holds still. DESIGN: a pointer stays the one it is, and an
   event may change what the object holds. */
static struct value held_by(struct facts_walk *w, const struct made *m)
{
    struct value out = {0};
    size_t i;

    if (m->events == w->events && !w->late) {
        return m->value;
    }
    for (i = 0; i < m->value.count; i++) {
        if (m->value.items[i].in.count == 0) {
            put(w, &out, &m->value.items[i]);
        }
    }
    return out;
}

/* What the name s holds. DESIGN: a name that gets an `=` anywhere says nothing.
   An event may change what lies in the name itself, unless it is a pointer whose
   own address the program never takes. */
static struct value value_of_name(struct facts_walk *w, const struct symbol *s)
{
    static const struct value nothing;
    const struct slot *n = slot_of(w, s);

    if (n == NULL || ptr_set_has(&w->changed, s) ||
        ((s->address_given || !is_address(s->type)) &&
         (n->made.events != w->events || w->late))) {
        return nothing;
    }
    return held_by(w, &n->made);
}

/* What stands at the path in of a new value that takes what v has at the path
   from. A parameter holds what it held at the start until an event. */
static struct value moved(struct facts_walk *w, struct value v,
                          const struct fact_path *from,
                          const struct fact_path *in)
{
    struct value out = {0};
    size_t i;

    if (from->count == 0 && in->count == 0) {
        return v;
    }
    for (i = 0; i < v.count; i++) {
        struct atom a = v.items[i];
        struct fact_path rest = {.count = 0};
        size_t held = a.in.count;
        if (!leads(&a.in, from)) {
            continue;
        }
        if (held >= from->count) {
            struct fact_path tail = a.in;
            a.in = *in;
            if (append(&a.in, &tail, from->count)) {
                put(w, &out, &a);
            }
            continue;
        }
        /* The read goes on in the object that the value leads to. */
        a.in = *in;
        append(&rest, from, held);
        if (a.param == FACT_OUTSIDE) {
            put(w, &out, &a);
        } else if (a.inside) {
            continue;
        } else if (a.param == FROM_LOCAL) {
            /* DESIGN: a pointer may lead to itself by a cast, so a read follows
               eight locals at most. */
            if (w->hops < 8) {
                w->hops++;
                put_all(w, &out,
                        moved(w, value_of_name(w, a.local), &rest, in));
                w->hops--;
            }
        } else if (w->events == 0 && !w->late &&
                   append(&a.from, &rest, 0)) {
            put(w, &out, &a);
        }
    }
    return out;
}

/* The part that the field or the index e reads of v. */
static struct value part(struct facts_walk *w, struct value v,
                         const struct expr *e)
{
    static const struct value nothing;
    struct fact_path from = {.count = 1};

    if (v.count == 0) {
        return v;
    }
    switch (fact_read(e, &from.steps[0])) {
    case READ_PART:
        return moved(w, v, &from, &no_path);
    case READ_SAME:
        return v;
    default:
        return nothing;
    }
}

static struct value placed(struct facts_walk *w, struct value v,
                           struct fact_step s)
{
    struct fact_path in = {.count = 1};

    in.steps[0] = s;
    return moved(w, v, &no_path, &in);
}

/* The atoms of v that are a reference themselves, as one into the object, or
   those that lie in what v leads to. */
static struct value only(struct facts_walk *w, struct value v, bool itself)
{
    struct value out = {0};
    size_t i;

    for (i = 0; i < v.count; i++) {
        struct atom a = v.items[i];
        if ((a.in.count == 0) == itself) {
            a.inside = a.inside || itself;
            put(w, &out, &a);
        }
    }
    return out;
}

static const struct expr *base_of(const struct expr *e)
{
    return e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
}

/* Whether e is `xs.ptr`, the address that a slice, a `str` or an array has. */
static bool is_its_address(const struct expr *e)
{
    const struct type *t = e->kind == EXPR_FIELD ? e->as.field.base->type
                                                 : NULL;

    return t != NULL && (t->kind == TYPE_SLICE || t->kind == TYPE_STR ||
                         t->kind == TYPE_ARRAY);
}

/* An object of type t, with each part that lies in it, may lie over a
   pointer. */
static void add_overlaid(struct graph *g, const struct type *t)
{
    size_t i;

    t = unwrapped(t);
    if (t == NULL || !ptr_set_add(&g->overlaid, t)) {
        return;
    }
    switch (t->kind) {
    case TYPE_ARRAY:
        add_overlaid(g, t->element);
        break;
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            add_overlaid(g, t->params[i]);
        }
        break;
    case TYPE_STRUCT:
        for (i = 0; i < t->field_count; i++) {
            add_overlaid(g, t->fields[i].type);
        }
        break;
    default:
        break;
    }
}

static bool is_overlaid(const struct graph *g, const struct type *t)
{
    return ptr_set_has(&g->overlaid, unwrapped(t));
}

/* Whether e reads a part of a union that holds a pointer. */
static bool is_union_part(const struct expr *e)
{
    const struct type *of =
        e->kind == EXPR_FIELD ? unwrapped(e->as.field.base->type) : NULL;

    if (of != NULL && of->kind == TYPE_POINTER) {
        of = unwrapped(of->element);
    }
    return of != NULL && of->is_union && sema_holds_pointer(of);
}

/* Note the plain data that the value of type t leads to, also from a part of
   it. */
static void add_led_to(struct graph *g, const struct type *t)
{
    size_t i;

    t = unwrapped(t);
    if (t == NULL) {
        return;
    }
    switch (t->kind) {
    case TYPE_POINTER:
    case TYPE_SLICE:
        if (types_is_plain_data(t->element)) {
            add_overlaid(g, t->element);
        }
        break;
    case TYPE_ARRAY:
        add_led_to(g, t->element);
        break;
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            add_led_to(g, t->params[i]);
        }
        break;
    case TYPE_STRUCT:
        for (i = 0; i < t->field_count; i++) {
            add_led_to(g, t->fields[i].type);
        }
        break;
    default:
        break;
    }
}

/* Note the types that the module lays over a pointer. DESIGN: a write through a
   pointer names the type it leads to and no other name of the object. So both
   types of a view `p as *U` count in the whole module, and so does a part of a
   union that holds a pointer. A function of another module or a function value may
   give the address of such a part, so the plain data that its result leads to
   counts as well. */
static bool note_overlaid(void *data, const struct expr *e)
{
    struct graph *g = data;

    if (e->kind == EXPR_FN) {
        struct ast_visitor v = {note_overlaid, NULL, g, NULL};
        ast_walk_block(&v, e->as.fn->body);
    } else if (is_union_part(e)) {
        add_overlaid(g, e->type);
    } else if (e->kind == EXPR_CALL &&
               (e->as.call.callee->symbol == NULL ||
                e->as.call.callee->symbol->kind != SYMBOL_FN ||
                e->as.call.callee->symbol->home != NULL)) {
        add_led_to(g, e->type);
    } else if (e->kind == EXPR_CAST) {
        const struct type *from = unwrapped(e->as.cast.operand->type);
        const struct type *to = unwrapped(e->type);
        if (from != NULL && from->kind == TYPE_POINTER && to != NULL &&
            to->kind == TYPE_POINTER && from->element != to->element &&
            types_is_plain_data(from->element) &&
            types_is_plain_data(to->element)) {
            ptr_set_add(&g->viewed, unwrapped(from->element));
            add_overlaid(g, from->element);
            add_overlaid(g, to->element);
        }
    }
    return true;
}

/* Whether a write of a value of type t may meet any memory. DESIGN: an access
   as `u8` or `i8` may, by the rules of a view, and with it an enum of either. A
   `bool` is one as well, since its loads and stores carry no type fact, see
   tbaa_scalar of llvm_emit_facts.c. An aggregate meets what its parts do. */
static bool meets_all(const struct type *t)
{
    size_t i;

    t = unwrapped(t);
    if (t == NULL) {
        return false;
    }
    switch (t->kind) {
    case TYPE_U8:
    case TYPE_I8:
    case TYPE_BOOL:
        return true;
    case TYPE_ENUM:
        return meets_all(t->base);
    case TYPE_ARRAY:
        return meets_all(t->element);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (meets_all(t->params[i])) {
                return true;
            }
        }
        return false;
    case TYPE_STRUCT:
        for (i = 0; i < t->field_count; i++) {
            if (meets_all(t->fields[i].type)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

/* Whether the place to is one scalar and a field of a class. DESIGN: a class is
   no plain data, so no view shows it, and a byte alone holds no pointer. */
static bool is_field_of_class(const struct expr *to)
{
    const struct type *of =
        to->kind == EXPR_FIELD ? unwrapped(to->as.field.base->type) : NULL;

    if (of != NULL && of->kind == TYPE_POINTER) {
        of = unwrapped(of->element);
    }
    return of != NULL && of->kind == TYPE_CLASS &&
           (to->type->kind == TYPE_ENUM || (to->type->kind >= TYPE_BOOL &&
                                            to->type->kind <= TYPE_F64));
}

/* Whether an `=` to the place to changes no pointer of any object. DESIGN: the
   type of the place holds none, and the place is no part of a union with one and
   lies in no object that may lie over one: no object of a type that this module
   views as another, and no bytes, which a view of any module may show. `*p` and
   `xs[i]` may be part of a union that no function here shows, so behind a
   pointer or a slice the place is a field of a struct or a class. The end of the
   value that stood there runs nothing either. What the place and the value run
   is judged where the walk meets it. A name whose address the program never
   takes lies over nothing. */
static bool is_number(const struct graph *g, const struct expr *to)
{
    const struct type *t = to->type;
    bool shown = !is_field_of_class(to) && meets_all(t);
    bool field = false;

    if (sema_holds_pointer(t) || sema_needs_teardown(t)) {
        return false;
    }
    for (;;) {
        shown = shown || ptr_set_has(&g->viewed, unwrapped(to->type));
        if (to->kind == EXPR_NAME) {
            return !shown ||
                   (!is_variable(to->symbol) && !to->symbol->address_given);
        }
        if (to->kind == EXPR_UNARY && to->as.unary.op == TOKEN_STAR) {
            t = unwrapped(to->as.unary.operand->type);
        } else if ((to->kind != EXPR_FIELD && to->kind != EXPR_INDEX) ||
                   is_union_part(to)) {
            return false;
        } else {
            field = field || to->kind == EXPR_FIELD;
            to = base_of(to);
            t = unwrapped(to->type);
        }
        if (t == NULL || t->kind == TYPE_PARAM) {
            /* The hook of a type argument. */
            return false;
        }
        if (is_address(t)) {
            return field && !shown && !is_overlaid(g, t->element);
        }
    }
}

static struct value value_of(struct facts_walk *w, const struct expr *e);
static struct value address_of(struct facts_walk *w, const struct expr *e);

/* What the object e, or the one that e points at, holds, for a read of a part
   of it. */
static struct value content_of(struct facts_walk *w, const struct expr *e)
{
    struct value out = {0};
    struct atom a = {.param = FACT_OUTSIDE};

    switch (e->kind) {
    case EXPR_NAME:
        if (is_variable(e->symbol)) {
            put(w, &out, &a);
            return out;
        }
        return value_of_name(w, e->symbol);
    case EXPR_UNARY:
        return e->as.unary.op == TOKEN_STAR || e->as.unary.op == TOKEN_AMP
                   ? content_of(w, e->as.unary.operand)
                   : out;
    case EXPR_CAST:
        return e->as.cast.checked ? out : content_of(w, e->as.cast.operand);
    case EXPR_FIELD:
    case EXPR_INDEX:
        return is_its_address(e) ? content_of(w, base_of(e))
                                 : part(w, content_of(w, base_of(e)), e);
    default:
        return value_of(w, e);
    }
}

/* The address of the place e. DESIGN: `&self.spot` leads into `self`, so it is
   the parameter as far as its lifetime goes, and a read through it is one of no
   part of `self`. The address of a pointer is not that pointer. */
static struct value address_of(struct facts_walk *w, const struct expr *e)
{
    struct value out = {0};
    struct atom a = {.param = FROM_LOCAL, .local = e->symbol, .made = e};
    const struct expr *base;

    if (e->kind == EXPR_NAME && !is_variable(e->symbol)) {
        put(w, &out, &a);
        return out;
    }
    if (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_STAR) {
        return value_of(w, e->as.unary.operand);
    }
    if (e->kind != EXPR_FIELD && e->kind != EXPR_INDEX) {
        return content_of(w, e);
    }
    base = base_of(e);
    out = only(w, is_address(base->type) ? content_of(w, base)
                                         : address_of(w, base),
               true);
    if (sema_holds_pointer(e->type)) {
        put_all(w, &out, only(w, part(w, content_of(w, base), e), false));
    }
    return out;
}

static struct value list_of(struct facts_walk *w, struct expr *const *es,
                            size_t count)
{
    struct value v = {0};
    size_t i;

    for (i = 0; i < count && i < FACT_ELEMENTS; i++) {
        struct fact_step s = {NULL, (uint32_t)i + 1};
        put_all(w, &v, placed(w, value_of(w, es[i]), s));
    }
    return v;
}

static struct value fields_of(struct facts_walk *w, const struct expr *e)
{
    struct value v = {0};
    size_t i;

    for (i = 0; i < e->as.struct_lit.field_count; i++) {
        const struct field_init *f = &e->as.struct_lit.fields[i];
        struct value at = value_of(w, f->value);
        struct fact_step s;
        if (at.count > 0 && step_of(e->type, &f->name, &s)) {
            put_all(w, &v, placed(w, at, s));
        }
    }
    return v;
}

/* What the value e is and holds. A type without a pointer holds nothing. */
static struct value value_of(struct facts_walk *w, const struct expr *e)
{
    struct value none = {0};
    const struct expr *in;
    uint32_t at;

    if (e == NULL || !sema_holds_pointer(e->type)) {
        return none;
    }
    switch (e->kind) {
    case EXPR_NAME:
        return content_of(w, e);
    case EXPR_FIELD:
    case EXPR_INDEX:
        return is_its_address(e) && !is_address(base_of(e)->type)
                   ? address_of(w, base_of(e))
                   : content_of(w, e);
    case EXPR_UNARY:
        if (e->as.unary.op == TOKEN_AMP) {
            return address_of(w, e->as.unary.operand);
        }
        if (e->as.unary.op != TOKEN_STAR) {
            return none;
        }
        in = e->as.unary.operand;
        while (in->kind == EXPR_CAST) {
            in = in->as.cast.operand;
        }
        /* What a pointer leads to is not the pointer, but `*&p` is p. */
        return in->kind == EXPR_UNARY && in->as.unary.op == TOKEN_AMP
                   ? content_of(w, in->as.unary.operand)
                   : only(w, value_of(w, in), false);
    case EXPR_CAST:
        return e->as.cast.checked ? none : value_of(w, e->as.cast.operand);
    case EXPR_SLICE:
        in = e->as.slice.low;
        if (in != NULL && (in->kind != EXPR_INT || in->as.integer != 0)) {
            /* The elements have other numbers. */
            return none;
        }
        in = e->as.slice.base;
        return is_address(in->type) ? content_of(w, in) : address_of(w, in);
    case EXPR_SLICE_LIT:
        for (at = 0; at < e->as.slice_lit.field_count; at++) {
            if (sema_name_is(&e->as.slice_lit.fields[at].name, "ptr")) {
                return value_of(w, e->as.slice_lit.fields[at].value);
            }
        }
        return none;
    case EXPR_TUPLE:
        return list_of(w, e->as.tuple.elements, e->as.tuple.count);
    case EXPR_ARRAY_LIT:
        return list_of(w, e->as.array_lit.elements, e->as.array_lit.count);
    case EXPR_ARRAY_REPEAT:
        return placed(w, value_of(w, e->as.array_repeat.value),
                      element_step(NULL));
    case EXPR_STRUCT_LIT:
        return fields_of(w, e);
    case EXPR_ALLOC:
        return value_of(w, e->as.alloc.value);
    case EXPR_CALL:
        return ptr_index_get(&w->by_call, e, &at)
                   ? held_by(w, &w->calls[at])
                   : none;
    default:
        return none;
    }
}

/* Whether the place e lies in the value of a name, with no pointer between. */
static bool lies_in_name(const struct expr *e)
{
    while (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX) {
        e = base_of(e);
        if (is_address(e->type)) {
            return false;
        }
    }
    return e->kind == EXPR_NAME;
}

/* The name that the place e starts with, where lies_in_name holds. */
static const struct symbol *root_of(const struct expr *e)
{
    while (e->kind != EXPR_NAME) {
        e = base_of(e);
    }
    return e->symbol;
}

/* v goes to an object that one of objects leads to. leak says where that
   stands. DESIGN: a parameter without `keep` is stored nowhere, by `M-14`, so
   what it is itself gives no fact. The store of a fact stands under no condition
   and after no way out. A leak needs no more than that the function gets to it.
   A loop runs its body again after a store, so none in it counts but one of
   what each element holds, see walk_elements. */
static void store(struct facts_walk *w, struct value objects, struct value v,
                  const struct sema_leak *leak)
{
    size_t i;
    size_t j;

    for (i = 0; (w->loops == 0 || (w->loops == 1 && w->walks)) &&
                !w->deferred && i < objects.count;
         i++) {
        const struct atom *o = &objects.items[i];
        const struct slot *to = o->param == FROM_LOCAL ? slot_of(w, o->local)
                                                       : NULL;
        for (j = 0; o->in.count == 0 && j < v.count; j++) {
            const struct atom *a = &v.items[j];
            struct candidate c = {.events = w->events};
            if (w->loops > 0 && !(a->walked && a->param == FROM_LOCAL)) {
                continue;
            }
            if (a->param == FROM_LOCAL) {
                const struct slot *n = slot_of(w, a->local);
                if (n == NULL || (o->param == FROM_LOCAL &&
                                  (to == NULL || to->depth >= n->depth))) {
                    continue;
                }
                c.leaks = true;
                c.leak = *leak;
                c.leak.local = a->local;
                c.leak.made = a->made;
                c.leak.ends = n->ends;
                c.leak.into = o->param == FROM_LOCAL ? o->local : NULL;
            } else if (a->param != FACT_OUTSIDE && o->param != FROM_LOCAL &&
                       o->param != a->param && !a->inside && w->level == 0 &&
                       !w->left &&
                       (a->from.count > 0 ||
                        sema_keeps(w->node->it->symbol, a->param))) {
                c.fact.stores = true;
                c.fact.param = a->param;
                c.fact.to = o->param;
                c.fact.from = a->from;
            } else if (a->param != FACT_OUTSIDE && a->from.count == 0 &&
                       !a->inside && leak->by != NULL &&
                       (o->param == FACT_OUTSIDE || o->param < FACT_PARAMS) &&
                       o->param != a->param &&
                       !sema_keeps(w->node->it->symbol, a->param)) {
                /* What the function called stores is a parameter that this one
                   may not store, by `M-14`, T1101. */
                c.leaks = true;
                c.leak = *leak;
                c.leak.lent = a->param;
            } else {
                continue;
            }
            w->found = alloc_grow(w->found, &w->found_capacity, w->found_count,
                                  sizeof *w->found);
            w->found[w->found_count++] = c;
        }
    }
}

/* The event that made the stores from index first on is past. */
static void stored(struct facts_walk *w, size_t first)
{
    for (; first < w->found_count; first++) {
        w->found[first].events = w->events;
    }
}

static struct value outside(struct facts_walk *w)
{
    struct value out = {0};
    struct atom a = {.param = FACT_OUTSIDE};

    put(w, &out, &a);
    return out;
}

/* Whether the place e lies in the object of self itself, with no other pointer
   between. */
static bool lies_in_object(const struct symbol *self, const struct expr *e)
{
    while (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX) {
        e = base_of(e);
        if (is_address(e->type)) {
            return e->kind == EXPR_NAME && e->symbol == self;
        }
    }
    return false;
}

/* DESIGN: an `=` or a compound `=` to a place that can hold no pointer takes no
   store of one back, by answer 4 of "Answers of 2026-12-26, second set" in
   docs/v2-decisions.md. Any other is an event, that to a name included, since
   the name may be the object stored in, another name of it or one that leads to
   it. */
static void assign(struct facts_walk *w, const struct expr *to,
                   const struct expr *from)
{
    struct sema_leak leak = {.at = from};
    const struct expr *base = to;
    size_t first = w->found_count;

    if (is_number(w->g, to)) {
        if (w->node->it->has_self &&
            lies_in_object(w->node->it->self, to)) {
            w->writes = true;
        } else if (!lies_in_name(to) || is_variable(root_of(to))) {
            w->writes_more = true;
        }
        return;
    }
    /* The object that the place lies in decides where the value goes. */
    while (base->kind == EXPR_FIELD || base->kind == EXPR_INDEX) {
        base = base_of(base);
        if (is_address(base->type)) {
            break;
        }
    }
    if (sema_holds_pointer(to->type)) {
        store(w, base->kind == EXPR_NAME && (base == to ||
                                             !is_address(base->type))
                     ? is_variable(base->symbol) ? outside(w)
                                                 : address_of(w, base)
                     : content_of(w, base),
              value_of(w, from), &leak);
    }
    event(w);
    stored(w, first);
}

static int step_order(const struct fact_step *a, const struct fact_step *b)
{
    const struct name *x;
    const struct name *y;
    int by;
    int k;

    if (a->of == NULL || b->of == NULL) {
        by = (a->of != NULL) - (b->of != NULL);
        return by != 0 ? by : (a->index > b->index) - (a->index < b->index);
    }
    for (k = 0; k < 2; k++) {
        x = k == 0 ? &a->of->module : &a->of->name;
        y = k == 0 ? &b->of->module : &b->of->name;
        by = memcmp(x->text, y->text,
                    x->length < y->length ? x->length : y->length);
        if (by != 0 || x->length != y->length) {
            return by != 0 ? by : x->length > y->length ? 1 : -1;
        }
    }
    return (a->index > b->index) - (a->index < b->index);
}

static int path_order(const struct fact_path *a, const struct fact_path *b)
{
    size_t i;

    for (i = 0; i < a->count && i < b->count; i++) {
        int by = step_order(&a->steps[i], &b->steps[i]);
        if (by != 0) {
            return by;
        }
    }
    return (a->count > b->count) - (a->count < b->count);
}

static int fact_order(const void *x, const void *y)
{
    const struct fact *a = x;
    const struct fact *b = y;
    int by = (a->param > b->param) - (a->param < b->param);

    by = by != 0 ? by : (int)a->stores - (int)b->stores;
    by = by != 0 ? by : (int)a->walked - (int)b->walked;
    by = by != 0 ? by : (a->to > b->to) - (a->to < b->to);
    by = by != 0 ? by : path_order(&a->from, &b->from);
    by = by != 0 ? by : path_order(&a->in, &b->in);
    return by != 0 ? by : (int)a->inside - (int)b->inside;
}

/* Whether the call e of the function sym of another module gives it, beside the
   two parameters of the fact it, an object that this module may lay over a
   pointer. DESIGN: the other module does not know of the view, so a number that
   sym writes there is no event of its body. */
static bool gives_overlaid(const struct facts_walk *w, const struct expr *e,
                           const struct symbol *sym, const struct fact *it)
{
    size_t i;

    for (i = 0; sym->home != NULL && i < e->as.call.arg_count; i++) {
        const struct type *t = unwrapped(e->as.call.args[i]->type);
        if (i != it->param && i != it->to && is_address(t) &&
            is_overlaid(w->g, t->element)) {
            return true;
        }
    }
    return false;
}

/* The stores that the call e makes, by the facts f of sym. */
static void stores_of(struct facts_walk *w, const struct expr *e,
                      const struct symbol *sym, const struct fn_facts *f)
{
    size_t count = e->as.call.arg_count;
    size_t i;

    for (i = 0; f != NULL && i < f->count; i++) {
        const struct fact *it = &f->items[i];
        struct sema_leak leak = {.by = sym, .param = it->param,
                                 .from = it->from};
        struct value v;
        if (!it->stores || it->param >= count ||
            (it->to != FACT_OUTSIDE && it->to >= count) ||
            gives_overlaid(w, e, sym, it)) {
            continue;
        }
        leak.at = e->as.call.args[it->param];
        v = moved(w, value_of(w, leak.at), &it->from, &no_path);
        store(w, it->to == FACT_OUTSIDE
                     ? outside(w)
                     : value_of(w, e->as.call.args[it->to]),
              v, &leak);
    }
}

/* What the call e gives, by the facts f of its function. DESIGN: a function
   that is not harmless may have changed what an argument leads to, so of its
   argument the reference alone is sure. */
static struct value result_of(struct facts_walk *w, const struct expr *e,
                              const struct fn_facts *f, bool harmless)
{
    struct value out = {0};
    size_t i;

    for (i = 0; f != NULL && i < f->count; i++) {
        const struct fact *it = &f->items[i];
        struct value v;
        size_t j;
        if (it->stores || it->walked || it->param >= e->as.call.arg_count) {
            continue;
        }
        v = moved(w, value_of(w, e->as.call.args[it->param]), &it->from,
                  &no_path);
        for (j = 0; j < v.count; j++) {
            struct atom a = v.items[j];
            struct fact_path in = it->in;
            if ((a.in.count == 0 || harmless) && append(&in, &a.in, 0)) {
                a.in = in;
                a.inside = a.inside || it->inside;
                put(w, &out, &a);
            }
        }
    }
    return out;
}

/* Whether the call e of sym changes no object in any program: a function of
   this module whose body brings no event, or a function of `anti.io` that
   writes a text. */
static bool is_harmless(const struct facts_walk *w, const struct expr *e,
                        const struct symbol *sym)
{
    uint32_t at;

    if (sym == NULL || e->as.call.hashes) {
        return false;
    }
    if (sym->home != NULL) {
        return strcmp(sym->home->module, "anti.io") == 0 &&
               e->as.call.arg_count == 1 &&
               e->as.call.args[0]->kind == EXPR_FORMAT;
    }
    return ptr_index_get(&w->g->by_item, sym->item, &at) &&
           w->g->nodes[at].harmless;
}

static struct ast_visitor visitor_of(struct facts_walk *w);

/* What follows stands under a condition. */
static void walk_nest(struct facts_walk *w, const struct block *b)
{
    struct ast_visitor v = visitor_of(w);

    w->level++;
    ast_walk_block(&v, b);
    w->level--;
}

static void walk_nest_stmt(struct facts_walk *w, const struct stmt *s)
{
    struct ast_visitor v = visitor_of(w);

    w->level++;
    ast_walk_stmt(&v, s);
    w->level--;
}

static void walk_call(struct facts_walk *w, const struct expr *e)
{
    struct ast_visitor v = visitor_of(w);
    const struct symbol *sym = runs(e);
    const struct fn_facts *f = sema_facts_of(e);
    bool harmless = is_harmless(w, e, sym);
    struct made out;
    uint32_t at;
    size_t first;
    size_t i;

    ast_walk_expr(&v, e->as.call.callee);
    for (i = 0; i < e->as.call.arg_count; i++) {
        ast_walk_expr(&v, e->as.call.args[i]);
    }
    first = w->found_count;
    out.value = result_of(w, e, f, harmless);
    stores_of(w, e, sym, f);
    if (!harmless) {
        event(w);
    } else if (sym->home == NULL &&
               ptr_index_get(&w->g->by_item, sym->item, &at)) {
        w->writes_more = w->writes_more || w->g->nodes[at].writes;
    }
    stored(w, first);
    out.events = w->events;
    if (e->as.call.handler.kind == HANDLE_BLOCK) {
        /* A `yield` may give another value. */
        out.value.count = 0;
        walk_nest(w, e->as.call.handler.body);
        if (!harmless) {
            /* The error ends with the handler, and its `destruct` runs. */
            event(w);
        }
    } else if (e->as.call.handler.kind == HANDLE_TRY) {
        w->left = true;
    }
    if (out.value.count > 0) {
        w->calls = alloc_grow(w->calls, &w->call_capacity, w->call_count,
                              sizeof *w->calls);
        ptr_index_put(&w->by_call, e, (uint32_t)w->call_count);
        w->calls[w->call_count++] = out;
    }
}

/* Whether a value of type t is written and compared by antic alone, and by no
   function of a program. */
static bool is_simple(const struct type *t)
{
    return t != NULL && ((t->kind >= TYPE_BOOL && t->kind <= TYPE_F64) ||
                         t->kind == TYPE_STR || t->kind == TYPE_ENUM);
}

static bool is_compared(const struct type *t)
{
    t = unwrapped(t);
    return is_simple(t) ||
           (t != NULL && (t->kind == TYPE_POINTER || t->kind == TYPE_NONE));
}

static void walk_format(struct facts_walk *w, const struct expr *e)
{
    struct ast_visitor v = visitor_of(w);
    const struct expr *in = e->as.format.closure;
    size_t i;

    ast_walk_expr(&v, e->as.format.text);
    if (in != NULL) {
        in = in->as.fn->body->stmts[0]->as.expr;
    }
    for (i = 0; in != NULL && i < in->as.format.count; i++) {
        const struct expr *part = in->as.format.parts[i].value;
        ast_walk_expr(&v, part);
        if (part != NULL && !is_simple(part->type)) {
            event(w);
        }
    }
}

/* DESIGN: the kinds named here change no object by themselves. Every other one
   is an event: a `delete`, a function literal, and a kind that comes later. */
static bool visit_expr(void *data, const struct expr *e)
{
    struct facts_walk *w = data;
    struct ast_visitor v = visitor_of(w);

    w->left = w->left || e->tried.line != 0;
    switch (e->kind) {
    case EXPR_INT:
    case EXPR_FLOAT:
    case EXPR_CHAR:
    case EXPR_STRING:
    case EXPR_BYTES:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_NAME:
    case EXPR_UNARY:
    case EXPR_CAST:
    case EXPR_INDEX:
    case EXPR_SLICE:
    case EXPR_FIELD:
    case EXPR_TUPLE:
    case EXPR_SLICE_LIT:
    case EXPR_ARRAY_LIT:
    case EXPR_ARRAY_REPEAT:
    case EXPR_ALLOC:
    case EXPR_SIZE_OF:
    case EXPR_HERE:
        return true;
    case EXPR_STRUCT_LIT:
        if (e->as.struct_lit.called) {
            /* The `construct` of a type argument. */
            event(w);
        }
        return true;
    case EXPR_CALL:
        walk_call(w, e);
        return false;
    case EXPR_FORMAT:
        walk_format(w, e);
        return false;
    case EXPR_BINARY:
        ast_walk_expr(&v, e->as.binary.left);
        w->level++;
        ast_walk_expr(&v, e->as.binary.right);
        w->level--;
        if (e->as.binary.op != TOKEN_QUESTION_QUESTION &&
            (!is_compared(e->as.binary.left->type) ||
             !is_compared(e->as.binary.right->type))) {
            /* The `eq` of a field may run. */
            event(w);
        }
        return false;
    case EXPR_FN:
        event(w);
        return false;
    default:
        event(w);
        return true;
    }
}

/* The name s holds v from here on. DESIGN: the end of a class value with a
   `destruct` or an `own` field may change any object. */
static void declare(struct facts_walk *w, const struct symbol *s,
                    struct value v, int depth, int ends)
{
    static const struct value none;
    struct slot *n;

    if (s == NULL || s->type == NULL) {
        return;
    }
    if (sema_needs_teardown(s->type)) {
        event(w);
        w->late = true;
    }
    w->slots = alloc_grow(w->slots, &w->slot_capacity, w->slot_count,
                          sizeof *w->slots);
    ptr_index_put(&w->by_symbol, s, (uint32_t)w->slot_count);
    n = &w->slots[w->slot_count++];
    n->made.value = sema_holds_pointer(s->type) ? v : none;
    n->made.events = w->events;
    n->depth = depth;
    n->ends = ends;
}

/* The names of a `let` that take the parts of v. */
static void declare_parts(struct facts_walk *w, const struct binding *names,
                          size_t count, struct value v, int depth, int ends)
{
    size_t i;

    for (i = 0; i < count; i++) {
        struct fact_path from = {.count = 1};
        from.steps[0].index = (uint32_t)i + 1;
        declare(w, names[i].symbol, moved(w, v, &from, &no_path), depth, ends);
    }
}

/* DESIGN: a loop comes back to its start after everything in it, so what was
   made before it holds nothing in it. */
static void enter_loop(struct facts_walk *w)
{
    w->events++;
    w->loops++;
}

/* Whether each step of p before the last leads to a part that lies in the value
   of type t itself, behind no pointer. */
static bool lies_inline(const struct type *t, const struct fact_path *p)
{
    size_t i;

    for (i = 0; i < p->count; i++) {
        const struct fact_step *s = &p->steps[i];
        t = unwrapped(t);
        if (s->of == NULL) {
            if (t == NULL || (t->kind != TYPE_ARRAY &&
                              (t->kind != TYPE_TUPLE || s->index == 0 ||
                               s->index > t->param_count))) {
                return false;
            }
            t = t->kind == TYPE_ARRAY ? t->element : t->params[s->index - 1];
            continue;
        }
        while (t != NULL &&
               (t->generic != NULL ? t->generic : t) != s->of) {
            t = t->kind == TYPE_CLASS ? t->base : NULL;
        }
        if (t == NULL || s->index >= t->field_count) {
            return false;
        }
        t = t->fields[s->index].type;
    }
    return true;
}

/* The references to a local that each element of the loop s surely holds, where
   it walks an iterator by its hooks. DESIGN: every turn must give the same, since
   a later one could take the store of an earlier one back. So the iterator is a
   value in the hidden local of the loop and the reference lies in that value
   itself. Its `next` changes nothing but numbers in it and hands its address to
   nothing, see lends_itself, so no body reaches the reference. An iterator in a
   place or behind a pointer, a reference that it leads to, and a
   place in the iterator give nothing. */
static struct value element_of(struct facts_walk *w, const struct stmt *s)
{
    const struct iteration *it = &s->as.for_loop.hooks;
    const struct fn_facts *f;
    struct value out = {0};
    struct value held;
    size_t i;
    size_t j;

    if (it->cursor == NULL || it->start == NULL || it->step == NULL ||
        it->step->kind != EXPR_CALL || s->as.for_loop.by_pointer ||
        it->step->as.call.handler.kind != HANDLE_NONE ||
        is_address(it->cursor->type) || sema_needs_teardown(it->cursor->type)) {
        return out;
    }
    f = sema_facts_of(it->step);
    held = value_of(w, it->start);
    for (i = 0; f != NULL && i < f->count; i++) {
        const struct fact *of = &f->items[i];
        for (j = 0; of->walked && of->param == 0 && j < held.count; j++) {
            struct atom a = held.items[j];
            struct fact_path in = of->in;
            if (a.param == FROM_LOCAL && a.in.count >= of->from.count &&
                leads(&a.in, &of->from) &&
                lies_inline(it->cursor->type, &a.in) &&
                append(&in, &a.in, of->from.count)) {
                a.in = in;
                a.walked = true;
                put(w, &out, &a);
            }
        }
    }
    return out;
}

/* Walk the loop s whose elements hold element. DESIGN: a store in it counts where
   it is the one event of the whole loop. The next turn then does the same store
   again or none, and the end of the loop runs nothing. */
static void walk_elements(struct facts_walk *w, const struct stmt *s,
                          struct value element)
{
    const struct binding *names = s->as.for_loop.names;
    int ends = s->as.for_loop.body->end.line;
    size_t first = w->found_count;
    size_t events;

    if (s->as.for_loop.pattern) {
        declare_parts(w, names, s->as.for_loop.name_count, element,
                      w->depth + 1, ends);
    } else if (s->as.for_loop.name_count == 1) {
        declare(w, names[0].symbol, element, w->depth + 1, ends);
    }
    events = w->events;
    w->walks = w->loops == 1;
    walk_nest(w, s->as.for_loop.body);
    w->walks = false;
    if (w->events != events + 1) {
        w->found_count = first;
    }
}

static void walk_for(struct facts_walk *w, const struct stmt *s)
{
    struct ast_visitor v = visitor_of(w);
    const struct iteration *it = &s->as.for_loop.hooks;
    struct value none = {0};
    struct value element;

    ast_walk_expr(&v, s->as.for_loop.low);
    ast_walk_expr(&v, s->as.for_loop.high);
    ast_walk_expr(&v, it->start != NULL ? it->start : s->as.for_loop.over);
    element = element_of(w, s);
    enter_loop(w);
    if (element.count > 0) {
        walk_elements(w, s, element);
    } else {
        ast_walk_expr(&v, it->step);
        declare_parts(w, s->as.for_loop.names, s->as.for_loop.name_count, none,
                      w->depth + 1, s->as.for_loop.body->end.line);
        walk_nest(w, s->as.for_loop.body);
    }
    w->loops--;
}

static void walk_switch(struct facts_walk *w, const struct stmt *s)
{
    struct ast_visitor v = visitor_of(w);
    const struct expr *of = s->as.switch_stmt.value;
    size_t i;

    ast_walk_expr(&v, of);
    if (!s->as.switch_stmt.if_let && !is_compared(of->type)) {
        event(w);
    }
    for (i = 0; i < s->as.switch_stmt.count; i++) {
        const struct switch_arm *arm = &s->as.switch_stmt.arms[i];
        if (s->as.switch_stmt.if_let) {
            declare(w, arm->values[0]->symbol, value_of(w, of), w->depth + 1,
                    arm->body->kind == STMT_BLOCK
                        ? arm->body->as.block->end.line
                        : arm->body->pos.line);
        }
        walk_nest_stmt(w, arm->body);
    }
    walk_nest_stmt(w, s->as.switch_stmt.otherwise);
}

static bool same_atom(const struct atom *a, const struct atom *b)
{
    return a->param == b->param && a->inside == b->inside &&
           a->local == b->local && same_path(&a->from, &b->from) &&
           same_path(&a->in, &b->in);
}

/* The atoms of a that b has too. */
static struct value common(struct facts_walk *w, struct value a, struct value b)
{
    struct value both = {0};
    size_t i;
    size_t j;

    for (i = 0; i < a.count; i++) {
        for (j = 0; j < b.count; j++) {
            if (same_atom(&a.items[i], &b.items[j])) {
                put(w, &both, &b.items[j]);
            }
        }
    }
    return both;
}

static bool says_none(const struct expr *e)
{
    while (e->kind == EXPR_CAST) {
        e = e->as.cast.operand;
    }
    return e->kind == EXPR_NONE;
}

/* The value of e leaves by a `return`. DESIGN: a fact of the result is one that
   every `return` shows. A loop gets no element of a `none`, so what each element
   holds is what every other `return` shows. */
static void leave(struct facts_walk *w, const struct expr *e)
{
    struct value v = value_of(w, e);
    struct value locals = {0};
    struct sema_leak leak = {.at = e};
    size_t i;

    for (i = 0; i < v.count; i++) {
        if (v.items[i].param == FROM_LOCAL) {
            put(w, &locals, &v.items[i]);
        }
    }
    if (w->loops == 0) {
        store(w, outside(w), locals, &leak);
    }
    w->result = w->returned ? common(w, w->result, v) : v;
    if (!says_none(e)) {
        w->given = w->gave ? common(w, w->given, v) : v;
        w->gave = true;
    }
    w->returned = true;
    w->left = true;
}

/* DESIGN: the kinds named here change no object by themselves, as in
   visit_expr. */
static bool visit_stmt(void *data, const struct stmt *s)
{
    struct facts_walk *w = data;
    struct ast_visitor v = visitor_of(w);
    struct value held;
    size_t i;

    switch (s->kind) {
    case STMT_LET:
        ast_walk_expr(&v, s->as.let.value);
        held = value_of(w, s->as.let.value);
        if (s->as.let.name_count == 0) {
            declare(w, s->as.let.symbol, held, w->depth, w->ends);
        }
        declare_parts(w, s->as.let.names, s->as.let.name_count, held, w->depth,
                      w->ends);
        walk_nest(w, s->as.let.otherwise);
        return false;
    case STMT_ASSIGN:
        ast_walk_expr(&v, s->as.assign.target);
        ast_walk_expr(&v, s->as.assign.value);
        assign(w, s->as.assign.target, s->as.assign.value);
        return false;
    case STMT_IF:
        for (i = 0; i < s->as.if_chain.count; i++) {
            ast_walk_expr(&v, s->as.if_chain.branches[i].cond);
            walk_nest(w, s->as.if_chain.branches[i].body);
            w->level++;
        }
        ast_walk_block(&v, s->as.if_chain.else_body);
        w->level -= s->as.if_chain.count;
        return false;
    case STMT_WHILE:
        enter_loop(w);
        ast_walk_expr(&v, s->as.loop.cond);
        walk_nest(w, s->as.loop.body);
        w->loops--;
        return false;
    case STMT_FOR:
        walk_for(w, s);
        return false;
    case STMT_SWITCH:
        walk_switch(w, s);
        return false;
    case STMT_DEFER:
        w->deferred = true;
        walk_nest_stmt(w, s->as.deferred);
        w->deferred = false;
        return false;
    case STMT_RETURN:
        ast_walk_expr(&v, s->as.return_value);
        if (s->as.return_value != NULL) {
            leave(w, s->as.return_value);
        }
        w->left = true;
        return false;
    case STMT_FAIL:
        ast_walk_expr(&v, s->as.fail.value);
        if (s->as.fail.make == NULL) {
            /* The handler that catches the error runs its `destruct`. */
            event(w);
        }
        w->left = true;
        return false;
    case STMT_CONST:
    case STMT_EXPR:
    case STMT_BREAK:
    case STMT_CONTINUE:
    case STMT_YIELD:
    case STMT_BLOCK:
        return true;
    default:
        event(w);
        return true;
    }
}

static bool visit_block(void *data, const struct block *b)
{
    struct facts_walk *w = data;
    struct ast_visitor v = visitor_of(w);
    int ends = w->ends;
    size_t i;

    w->depth++;
    w->ends = b->end.line;
    for (i = 0; i < b->count; i++) {
        ast_walk_stmt(&v, b->stmts[i]);
    }
    w->ends = ends;
    w->depth--;
    return false;
}

static struct ast_visitor visitor_of(struct facts_walk *w)
{
    struct ast_visitor v = {visit_expr, visit_stmt, w, visit_block};

    return v;
}

/* Add f to the count facts of all. */
static void note(struct fact *all, size_t *count, const struct fact *f,
                 bool *over)
{
    size_t i;

    for (i = 0; i < *count; i++) {
        if (fact_order(&all[i], f) == 0) {
            return;
        }
    }
    if (*count == FACTS_MAX) {
        *over = true;
        return;
    }
    all[(*count)++] = *f;
}

/* The search of lends_itself. */
struct lending {
    const struct symbol *self;
    bool lends;
};

/* Whether the argument or the receiver e may reach its function by address, as
   one of a generic or a hook does. */
static bool lends_place(const struct lending *l, const struct expr *e)
{
    return lies_in_object(l->self, e) && !is_address(e->type) &&
           !is_simple(e->type);
}

static bool visit_lending(void *data, const struct expr *e)
{
    struct lending *l = data;
    struct ast_visitor v = {visit_lending, NULL, l, NULL};
    const struct type *type = unwrapped(e->type);
    const struct expr *in;
    size_t i;

    switch (e->kind) {
    case EXPR_NAME:
        l->lends = l->lends || e->symbol == l->self;
        return false;
    case EXPR_FIELD:
    case EXPR_INDEX:
        if (!lies_in_object(l->self, e)) {
            return true;
        }
        /* An array may become a slice, and no class value is copied. */
        l->lends = l->lends || is_its_address(e) || type == NULL ||
                   type->kind == TYPE_ARRAY || type->kind == TYPE_CLASS;
        for (in = e; in->kind != EXPR_NAME; in = base_of(in)) {
            if (in->kind == EXPR_INDEX) {
                ast_walk_expr(&v, in->as.index.index);
            }
        }
        return false;
    case EXPR_UNARY:
        l->lends = l->lends || (e->as.unary.op == TOKEN_AMP &&
                                lies_in_object(l->self, e->as.unary.operand));
        return true;
    case EXPR_SLICE:
        l->lends = l->lends || lends_place(l, e->as.slice.base);
        return true;
    case EXPR_CALL:
        in = e->as.call.callee;
        l->lends = l->lends || (in->kind == EXPR_FIELD &&
                                lies_in_object(l->self, in));
        for (i = 0; i < e->as.call.arg_count; i++) {
            l->lends = l->lends || lends_place(l, e->as.call.args[i]);
        }
        return true;
    default:
        return true;
    }
}

/* Whether the body of it uses its `self` as anything but the object of a field
   that it reads or writes. DESIGN: the loop alone names the iterator, so its
   address reaches the body of the loop through `next` or not at all. An element
   with that address lets the body change the reference that the next turn gives.
   So `self` as a value, an argument or a receiver, the address of a part, and a
   slice of one all count, whatever becomes of them. What an element holds does
   not decide, since a function may give the address in some turns only. */
static bool lends_itself(const struct item *it)
{
    struct lending l = {it->self, false};
    struct ast_visitor v = {visit_lending, NULL, &l, NULL};

    ast_walk_block(&v, it->body);
    return l.lends;
}

/* What each value that a `next` gives holds, behind the count facts of all.
   DESIGN: a fact of a result costs no such one, so where not all fit there is
   none. An importer may view a type as another one, which this module does not
   see. It names no iterator that a loop holds, so numbers in there are the one
   write that no module can take for one of a pointer. */
static void note_walked(const struct facts_walk *w, struct fact *all,
                        size_t *count)
{
    const struct item *it = w->node->it;
    size_t before = *count;
    bool over = false;
    size_t i;

    if (!it->is_operator || !it->has_self ||
        !sema_name_is(&it->name, LANG_HOOK_NEXT) || w->harmful || w->late ||
        w->writes_more || w->given.count == 0 || lends_itself(it)) {
        return;
    }
    for (i = 0; i < w->given.count; i++) {
        const struct atom *a = &w->given.items[i];
        struct fact f = {.param = 0, .walked = true, .from = a->from,
                         .in = a->in};
        if (a->param == 0 && !a->inside && a->from.count > 0) {
            note(all, count, &f, &over);
        }
    }
    if (over) {
        *count = before;
    }
}

/* What the walk found that no event followed. DESIGN: a function of more facts
   than FACTS_MAX has none, so the order of the source decides nothing. */
static void settle(struct facts_walk *w, struct sema_leak **leaks)
{
    struct node *n = w->node;
    struct fact all[FACTS_MAX];
    size_t count = 0;
    bool over = w->over;
    size_t i;

    for (i = 0; i < w->found_count; i++) {
        const struct candidate *f = &w->found[i];
        if (w->late || f->events != w->events) {
            continue;
        }
        if (!f->leaks) {
            note(all, &count, &f->fact, &over);
        } else if (leaks != NULL) {
            *leaks = arena_alloc(w->c->arena, sizeof **leaks);
            **leaks = f->leak;
            leaks = &(*leaks)->next;
        }
    }
    for (i = 0; i < w->result.count; i++) {
        const struct atom *a = &w->result.items[i];
        struct fact f = {.param = a->param, .inside = a->inside,
                         .from = a->from, .in = a->in};
        if (a->param < FACT_PARAMS && (a->in.count == 0 || !w->late)) {
            note(all, &count, &f, &over);
        }
    }
    n->harmless = !w->harmful;
    n->writes = w->writes || w->writes_more;
    n->facts = NULL;
    note_walked(w, all, &count);
    if (!over && count > 0) {
        qsort(all, count, sizeof *all, fact_order);
        n->facts = arena_alloc(w->c->arena, sizeof *n->facts);
        n->facts->items = arena_alloc(w->c->arena, count * sizeof *all);
        memcpy(n->facts->items, all, count * sizeof *all);
        n->facts->count = count;
    }
}

/* Note the names that the body, with its function literals, gives another
   pointer by an `=` to them or a part. */
static bool visit_changed_expr(void *data, const struct expr *e);

static bool visit_changed(void *data, const struct stmt *s)
{
    struct facts_walk *w = data;
    const struct symbol *root =
        s->kind == STMT_ASSIGN && lies_in_name(s->as.assign.target) &&
                !is_number(w->g, s->as.assign.target)
            ? root_of(s->as.assign.target)
            : NULL;

    if (root != NULL) {
        ptr_set_add(&w->changed, root);
    }
    return true;
}

static bool visit_changed_expr(void *data, const struct expr *e)
{
    struct ast_visitor v = {visit_changed_expr, visit_changed, data, NULL};

    if (e->kind == EXPR_FN) {
        ast_walk_block(&v, e->as.fn->body);
    }
    return true;
}

/* Walk the function n. Its leaks go to the list leaks, where that is not
   NULL. */
static void walk_function(struct checker *c, struct graph *g, struct node *n,
                          struct sema_leak **leaks)
{
    struct arena mem = {0};
    struct facts_walk w = {.c = c, .g = g, .node = n, .mem = &mem};
    struct ast_visitor changes = {visit_changed_expr, visit_changed, &w, NULL};
    struct ast_visitor v = visitor_of(&w);
    const struct item *it = n->it;
    size_t extra = it->has_self ? 1 : 0;
    size_t i;

    ast_walk_block(&changes, it->body);
    for (i = 0; i < it->param_count + extra; i++) {
        const struct symbol *s =
            i < extra ? it->self : it->params[i - extra].symbol;
        struct atom a = {.param = (uint8_t)i};
        struct value whole = {0};
        if (i < FACT_PARAMS) {
            put(&w, &whole, &a);
        }
        declare(&w, s, whole, 1, it->body->end.line);
    }
    ast_walk_block(&v, it->body);
    settle(&w, leaks);
    ptr_index_free(&w.by_symbol);
    ptr_index_free(&w.by_call);
    ptr_set_free(&w.changed);
    free(w.slots);
    free(w.calls);
    free(w.found);
    arena_free(&mem);
}

/* Note that the walked function waits for the one that the call e names. */
static bool visit_edge(void *data, const struct expr *e)
{
    struct graph *g = data;
    uint32_t at;

    if (e->kind == EXPR_FN) {
        struct ast_visitor v = {visit_edge, NULL, g, NULL};
        ast_walk_block(&v, e->as.fn->body);
        return false;
    }
    if (e->kind == EXPR_CALL && e->as.call.callee->symbol != NULL &&
        e->as.call.callee->symbol->item != NULL &&
        ptr_index_get(&g->by_item, e->as.call.callee->symbol->item, &at)) {
        struct node *n = &g->nodes[at];
        n->callers = alloc_grow(n->callers, &n->caller_capacity,
                                n->caller_count, sizeof *n->callers);
        n->callers[n->caller_count++] = g->at;
        g->nodes[g->at].waits++;
    }
    return true;
}

/* DESIGN: each body is walked once, after those of the functions that it calls.
   Functions that call each other, and those above them, are walked last. The
   calls among them give no fact there, so the order of the source decides
   nothing. They are walked once more for their leaks, with the facts of all. */
void sema_find_facts(struct checker *c, struct item *const *items,
                     size_t count, struct sema_leak **leaks)
{
    struct graph g = {0};
    struct ast_visitor v = {visit_edge, NULL, &g, NULL};
    struct ast_visitor views = {note_overlaid, NULL, &g, NULL};
    size_t *queue;
    size_t waiting = 0;
    size_t i;
    size_t k;

    if (!c->ok) {
        /* The classes of a module with an error may stand below themselves. */
        return;
    }
    mark_all_replaced(c->module);
    queue = alloc_zeroed(count + 1, sizeof *queue);
    g.nodes = alloc_zeroed(count + 1, sizeof *g.nodes);
    for (i = 0; i < count; i++) {
        g.nodes[i].it = items[i];
        ptr_index_put(&g.by_item, items[i], (uint32_t)i);
    }
    for (i = 0; i < count; i++) {
        g.at = i;
        ast_walk_block(&v, items[i]->body);
        ast_walk_block(&views, items[i]->body);
    }
    for (i = 0; i < count; i++) {
        if (g.nodes[i].waits == 0) {
            queue[waiting++] = i;
        }
    }
    for (i = 0; i < waiting; i++) {
        struct node *n = &g.nodes[queue[i]];
        walk_function(c, &g, n, &leaks[queue[i]]);
        n->it->symbol->facts = n->facts;
        n->walked = true;
        for (k = 0; k < n->caller_count; k++) {
            if (--g.nodes[n->callers[k]].waits == 0) {
                queue[waiting++] = n->callers[k];
            }
        }
    }
    for (i = 0; i < count; i++) {
        if (!g.nodes[i].walked) {
            walk_function(c, &g, &g.nodes[i], NULL);
            g.nodes[i].harmless = false;
        }
    }
    for (i = 0; i < count; i++) {
        if (!g.nodes[i].walked) {
            items[i]->symbol->facts = g.nodes[i].facts;
        }
    }
    for (i = 0; i < count; i++) {
        if (!g.nodes[i].walked) {
            walk_function(c, &g, &g.nodes[i], &leaks[i]);
            g.nodes[i].harmless = false;
        }
        free(g.nodes[i].callers);
    }
    free(queue);
    free(g.nodes);
    ptr_index_free(&g.by_item);
    ptr_set_free(&g.overlaid);
    ptr_set_free(&g.viewed);
}
