/* The safety check `escaping-local`, by `M-11` to `M-14` of
   docs/v2-spec.md: a reference to a local that would outlive it, and a
   parameter that a function stores without the mark `keep`. The pass walks
   a function body once the checker has checked it, with the types and the
   symbols in place. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "arena.h"
#include "ptrset.h"
#include "sema_checker.h"
#include "text.h"

/* DESIGN: the leave that a value has by the call that gave it for a local
   reference. The result of a call is such a reference itself, by `M-11`, and
   may be passed on alone. See call_value. */
enum leave {
    LEAVE_NONE,
    /* It is read out of an object that the call gave and stands as a
       receiver. */
    LEAVE_RECEIVER,
    /* It is a value of the program that holds what a call gave. */
    LEAVE_WRAPPED,
    /* It is what the call gave, or a part of that. */
    LEAVE_RESULT
};

/* One local that a value reaches, or one value of a statement. */
struct reach {
    size_t local;                   /* the index of the local plus 1, or 0 */
    /* DESIGN: a literal and what a call gives have an address until the end
       of their statement, by `S-8`, so such a value counts as a local of the
       statement, T1364. value is the expression that makes it, NULL for a
       local, and depth that of the blocks of the statement, where a name may
       hold it. */
    const struct expr *value;
    int depth;
    /* The expression that made the reference, which a message writes, with
       `&` before it when address is set. It lies in the tree or in kept. */
    const struct expr *made;
    bool address;
    /* The numbers of reads through a pointer that may lead from the value to
       the reference, as one bit each. BOX_ITSELF is the reference itself, and
       the next bit a pointer to what holds it, an object of `alloc` or the
       value of a call. BOX_FAR stands for any number from BOXED_MAX on. */
    unsigned boxes;
    /* The type of the place that a call was given, where the type of its
       result alone says that the value holds the local there, and NULL
       elsewhere. What is read out of the value holds the local where its own
       type says so. A cast may give the place another type than the local. */
    const struct type *place;
    /* What the program may do with the value, though it may hold the local.
       An origin of many locals has no such leave. */
    enum leave leave;
    bool bytes;                     /* the call was given a text */
    /* The value is no address in the local. An `own` field of it held the
       value, and the teardown of the local deletes it. made is the read of
       that field, or of an element of it. first is the read that led out of
       the local: `h.next` for the `h.next.s` that `let n = h.next; n.s` reads.
       See owned_read. */
    bool own;
    const struct expr *first;
    /* It is an element, or a value behind another `own` field. The check says
       something of it only where it is sure of the place and the path. See
       without_near. */
    bool near;
};

/* DESIGN: an object of `alloc` may hold another, so the number of pointers
   counts: a read takes one level away and not all of them. The numbers stand as
   bits in one reach, since a list may hold a local at each of them, and a reach
   for each would fill the origin with one local. The bound keeps the origins of
   a loop that builds a list finite. Past it the number is unknown, so a read
   leaves BOX_FAR and the number below it. */
enum { BOXED_MAX = 4 };
enum { BOX_ITSELF = 1, BOX_FAR = 1 << BOXED_MAX };

/* DESIGN: a value has an origin. Its local half names every local whose
   reference the value is or holds, by `M-11`, since `if c { p = &b; }` leaves
   a pointer to one of two locals, and a store through it reaches either. Its
   lent half names the parameter without `keep` that the value is derived
   from, by `M-14`. Both pass on through `&`, a slice, an `as`, a `??`, a
   literal and a local. A call passes on the local half alone, since `M-14`
   derives nothing through a call and `M-11` does. The locked half names the
   parameter of a function that `with` of a `Locked` runs, and passes on through
   everything, see locked_by. A value that a pointer
   reads from memory is not derived, so it has the origin that the locals it
   lies in hold, if any. */
struct origin {
    const struct reach *reach;      /* the locals, in an arena of the walk */
    size_t count;
    size_t lent;                    /* the index of the parameter plus 1 */
    size_t locked;                  /* the same, see locked_by */
    bool made;                      /* a part of a locked value that lies in
                                       an object of the function, see
                                       is_guard */
    /* The value may point at memory outside every local: a module variable,
       an object of `alloc`, or what a parameter or a call gives. */
    bool elsewhere;
    /* The value reaches more locals than REACH_MAX, of which reach names the
       one whose block ends first. Nothing is stored through it, and what it
       reads counts as a reference to that local. */
    bool many;
};

/* DESIGN: past this number of locals the origin keeps one, so a long chain
   of `=` costs no list that grows with the function. Only a program that
   points one variable at more locals gets a refusal it could do without. */
enum { REACH_MAX = 16 };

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
    int loops;                      /* the loops around the declaration */
    bool loose;                     /* see is_loose */
    bool shared;                    /* see held_in */
    bool locked;                    /* the parameter of a function that `with`
                                       of a `Locked` runs */
    /* The object that `alloc` made for the local, NULL for any other value. No
       `=` gives such a local another value, and nothing has its address. See
       object_at. */
    const struct type *object;
    bool given;                     /* another place may hold the object */
    bool fresh;                     /* a call or `alloc` gave the value of its
                                       `let` */
    size_t home;                    /* the parameter of a lock whose value may
                                       hold it, as its index plus 1 */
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

/* A `=` that reaches a statement before it: the local at index at, the part
   of it unless whole is set, and the join of what the `=` gave. */
struct late_store {
    size_t at;
    bool whole;
    struct part_key key;
    struct origin value;
};

struct store_list {
    struct late_store *items;
    size_t count;
    size_t capacity;
};

/* The reaches that a `=` to an `own` field took from the local at index at, or
   from its part key unless whole is set. */
struct taken {
    size_t at;
    bool whole;
    struct part_key key;
    struct origin value;
};

/* A near reach that a `=` in a block gave the local at index at of a block
   around it. See close_branch. */
struct given {
    size_t at;
    bool leaves;                    /* its branch leaves the turn of a loop */
    struct origin value;
};

/* A block that the walk is in, with the statement walked now. */
struct frame {
    const struct block *block;
    size_t stmt;
    int depth;                      /* that of the locals of the block */
    const struct frame *up;
};

struct escape_walk {
    struct checker *c;
    const struct frame *frame_now;  /* the innermost block */
    const struct expr *calling;     /* the call whose arguments are checked */
    struct escape_local *locals;
    size_t count;
    size_t capacity;
    int depth;
    int ends;                       /* the end of the block walked now */
    const struct item *top;         /* the function that the walk checks */
    const struct item *frame;       /* the function a `return` leaves */
    int handler;                    /* the depth of the handler, or -1 */
    int entered;                    /* the depth of the parameters of frame */
    const struct expr *guarded;     /* the function that `with` runs */
    const struct expr *handed;      /* a function literal that is an argument
                                       of a call */
    struct origin parts;            /* what that call gets of a locked value */
    size_t hands;                   /* the parameter whose parts the call that
                                       runs frame gets, as its index plus 1 */
    bool quiet;                     /* a pass that gives no message */
    /* The late stores of each loop and of each local of is_loose, by the
       order in which every pass meets them. */
    struct store_list *loops;
    size_t loop_count;              /* the loops this pass has met */
    size_t loop_known;              /* those of every pass */
    size_t loop_capacity;
    struct store_list *loose;
    size_t loose_count;
    size_t loose_capacity;
    size_t *around;                 /* the loops around the statement */
    size_t around_capacity;
    int looped;                     /* their number */
    bool changed;                   /* this pass found a late store */
    /* What find_delayed finds in the body. */
    bool repeats;
    bool delayed;
    struct ptr_set deferred;        /* the symbols a `defer` names */
    struct ptr_set rebound;         /* the symbols a `=` gives a value */
    /* The class value that an `alloc` holds. */
    const struct expr *allocated;
    /* The statement is the `let` of an `if let`, whose block is the
       statement. */
    bool if_let;
    /* The block whose statement is walked now, and the index of that
       statement. */
    const struct block *block;
    size_t stmt;
    int deferring;                  /* the `defer` around the statement */
    /* What a `=` of the blocks around the statement took from a local
       outside its block. The end of the block gives it back. */
    struct taken *taken;
    size_t taken_count;
    struct given *given;
    size_t given_count;
    size_t given_capacity;
    size_t taken_capacity;
    struct ptr_set told;            /* the reads that a message named */
    struct arena *pass;             /* the origins of this pass */
    struct arena *kept;             /* those of the late stores */
};

static void walk_block(struct escape_walk *w, const struct block *b,
                       bool deeper);
static void walk_stmt(struct escape_walk *w, const struct stmt *s);
static void walk_expr(struct escape_walk *w, const struct expr *e);
static struct origin value_of(const struct escape_walk *w,
                              const struct expr *e);
static unsigned boxes_to(const struct escape_walk *w, const struct type *t,
                         const struct type *param, const struct type *place,
                         bool opaque);

static bool runs_on(const struct stmt *s, bool between);
static void check_twice(struct escape_walk *w, const struct expr *value);
static bool has_way(const struct escape_walk *w, const struct escape_local *r);
static bool is_view(const struct type *t);
static bool same_key(const struct part_key *a, const struct part_key *b);
static bool part_key_of(const struct escape_walk *w, const struct expr *e,
                        struct part_key *key);
static bool is_collection(const struct type *t);
static const struct type *under_none(const struct type *t);

static const struct origin no_origin = {NULL, 0, 0, 0, false, false, false};

/* The value of a pointer that names no local. */
static struct origin other_place(void)
{
    struct origin o = no_origin;

    o.elsewhere = true;
    return o;
}

/* Whether o is the origin of a value that no rule follows, so that no record
   needs it. Every half of an origin counts here, and here alone. */
static bool says_nothing(struct origin o)
{
    return o.count == 0 && o.lent == 0 && o.locked == 0 && !o.elsewhere;
}

/* The parameter of a function that `with` of a `Locked` runs, whose value a
   value of origin o may be a part of, as its index plus 1, or 0. DESIGN: such a
   part ends for the function with the lock, so by `M-14` of docs/v2-spec.md
   everything with a pointer that is read out of the parameter counts, through a
   call, a field, an element and a loop. A pointer that sema_guards_itself is
   the one exception. For every other parameter `M-14`
   derives nothing through a call or a read, since a function may store what it
   built out of its argument: `text.split` puts views of its text into a slice
   of `alloc`, which no mark describes. */
static size_t locked_by(const struct escape_walk *w, struct origin o)
{
    return o.locked == 0 && o.lent > 0 && w->locals[o.lent - 1].locked
               ? o.lent
               : o.locked;
}

/* out, the origin of what is read or made out of a value of origin o, as a
   part of what a lock guards where o is one. */
static struct origin still_locked(const struct escape_walk *w,
                                  struct origin out, struct origin o)
{
    size_t by = locked_by(w, o);

    if (by > 0 && (out.locked == 0 ||
                   w->locals[by - 1].depth > w->locals[out.locked - 1].depth)) {
        out.locked = by;
    }
    out.made = out.made || (by > 0 && o.made);
    return out;
}

/* Whether t is an `Atomic`, a `Channel` or a `Locked`. DESIGN: each of the three
   guards itself, and `K-1` sends a pointer to one from one thread to another. So
   such a pointer in a value behind a lock leaves once it is read, by `M-14` of
   docs/v2-spec.md. The address of one that is a part of the value stays behind
   the lock. An object that the function made may hold such an address, so what
   is read out of a value with made set stays as well. */
static bool is_guard(const struct type *t)
{
    return sema_is_shared(t) ||
           sema_is_copy_of(t, THREAD_MODULE, THREAD_CHANNEL);
}

bool sema_guards_itself(const struct type *t)
{
    t = under_none(t);
    return t != NULL && t->kind == TYPE_POINTER && is_guard(t->element);
}

/* Whether an `Atomic`, a `Channel` or a `Locked` lies in a value of type t or in
   what a pointer of it leads to, so that a function may give its address. A
   pointer to one inside t is what a read gives, and counts as none. met holds
   the types with fields met so far. */
static bool holds_guard(const struct type *t, struct ptr_set *met)
{
    size_t i;

    /* The bytes of a `str` have no type of their own. */
    if (t == NULL || sema_guards_itself(t)) {
        return false;
    }
    if (is_guard(t)) {
        return true;
    }
    switch (t->kind) {
    case TYPE_PARAM:
    case TYPE_INTERFACE:
        return true;
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
    case TYPE_POINTER:
    case TYPE_SLICE:
        return holds_guard(t->element, met);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (holds_guard(t->params[i], met)) {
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
                holds_guard(t->fields[i].type, met)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

/* Whether a function that is given the value of e may give the address of a
   guard out of it, or an object that holds one. */
static bool lends_guard(const struct expr *e)
{
    const struct type *t = under_none(e->type);
    struct ptr_set met = {0};
    bool lends = holds_guard(is_view(t) ? t->element : t, &met);

    ptr_set_free(&met);
    return lends;
}

/* o alone, with the reach r. */
static struct origin reach_one(const struct escape_walk *w, struct reach r)
{
    struct reach *list = arena_alloc(w->pass, sizeof *list);
    struct origin o = no_origin;

    *list = r;
    o.reach = list;
    o.count = 1;
    return o;
}

/* The leaves of an object of `alloc` that the program writes, and those of
   what a call gives, by the leave of the value inside. */
static const enum leave none_given[] = {LEAVE_NONE, LEAVE_NONE, LEAVE_NONE,
                                        LEAVE_NONE};
static const enum leave all_given[] = {LEAVE_RESULT, LEAVE_RESULT,
                                       LEAVE_RESULT, LEAVE_RESULT};

/* The numbers of boxes that lie behind a pointer. */
static unsigned behind(unsigned boxes)
{
    return boxes & ~(unsigned)BOX_ITSELF;
}

/* boxes with one pointer more. */
static unsigned one_more(unsigned boxes)
{
    return (boxes & ~(unsigned)BOX_FAR) << 1 | (boxes & BOX_FAR);
}

/* boxes with one pointer less, after a read through it. */
static unsigned one_less(unsigned boxes)
{
    return behind(boxes) >> 1 | (boxes & BOX_FAR);
}

/* o with each reach behind one pointer more. to gives the leave of the
   pointer by that of the value it points at. */
static struct origin with_box(const struct escape_walk *w, struct origin o,
                              const enum leave to[LEAVE_RESULT + 1])
{
    struct reach *list;
    size_t i;

    if (o.count == 0) {
        return o;
    }
    list = arena_alloc(w->pass, o.count * sizeof *list);
    for (i = 0; i < o.count; i++) {
        list[i] = o.reach[i];
        list[i].boxes = one_more(list[i].boxes);
        list[i].leave = to[list[i].leave];
    }
    o.reach = list;
    return o;
}

/* o with the leave to[l] in place of each leave l. */
static struct origin with_leaves(const struct escape_walk *w, struct origin o,
                                 const enum leave to[LEAVE_RESULT + 1])
{
    struct reach *list;
    size_t i;

    for (i = 0; i < o.count; i++) {
        if (to[o.reach[i].leave] != o.reach[i].leave) {
            break;
        }
    }
    if (i == o.count) {
        return o;
    }
    list = arena_alloc(w->pass, o.count * sizeof *list);
    for (i = 0; i < o.count; i++) {
        list[i] = o.reach[i];
        list[i].leave = to[list[i].leave];
    }
    o.reach = list;
    return o;
}

/* The origin of a value that holds one of origin o. */
static struct origin wrapped(const struct escape_walk *w, struct origin o)
{
    static const enum leave to[] = {LEAVE_NONE, LEAVE_NONE, LEAVE_WRAPPED,
                                    LEAVE_WRAPPED};

    o.made = o.made || locked_by(w, o) > 0;
    return with_leaves(w, o, to);
}

/* The origin of what a call or an operator gives for an argument of origin
   o. */
static struct origin given_for(const struct escape_walk *w, struct origin o)
{
    return with_leaves(w, o, all_given);
}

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

/* Whether a statement may read the value of the local r before the `=` that
   gives it stands in the text. DESIGN: the body of a function literal and a
   `defer` run at another time than they stand, so a local that one of them
   names has the join of every `=` to it, wherever that stands. Such a body
   may reach a local through a pointer as well, so in a function that holds
   one this counts for every local whose address the program gives and for
   every aggregate, whose parts have places. The function of an `f"..."`
   runs where it stands, so its capture counts for nothing here. */
static bool is_loose(const struct escape_walk *w, const struct symbol *sym)
{
    if (sym == NULL || !w->delayed) {
        return false;
    }
    if (sym->captured || sym->address_given ||
        ptr_set_has(&w->deferred, sym)) {
        return true;
    }
    return sym->type != NULL &&
           (sym->type->kind == TYPE_STRUCT || sym->type->kind == TYPE_CLASS ||
            sym->type->kind == TYPE_ARRAY || sym->type->kind == TYPE_TUPLE ||
            sym->type->kind == TYPE_OPTIONAL);
}

/* DESIGN: the records live in one array that grows, so a record names
   the record it refers to by its index, and declare returns the index of
   the new one. A pointer into the array lasts until the next declare. Every
   pass declares the same symbols in the same order, so an index names one
   symbol in all of them. */
static size_t declare(struct escape_walk *w, const struct symbol *sym,
                      int depth, int ends)
{
    struct escape_local *r;

    w->locals = alloc_grow(w->locals, &w->capacity, w->count,
                           sizeof *w->locals);
    r = &w->locals[w->count];
    memset(r, 0, sizeof *r);
    r->symbol = sym;
    r->depth = depth;
    r->ends = ends;
    r->loops = w->looped;
    r->loose = is_loose(w, sym);
    r->shared = sym != NULL && sym->address_given;
    return w->count++;
}

/* Declare a parameter or the error a `catch` binds. A name that its function
   may not store, a parameter without `keep` or the error, which `E-7`
   lends, is lent. */
static size_t declare_given(struct escape_walk *w, const struct symbol *sym,
                            int depth, int ends, bool lent)
{
    size_t at = declare(w, sym, depth, ends);

    if (sema_holds_pointer(sym->type)) {
        w->locals[at].value.elsewhere = true;
        w->locals[at].value.lent = lent ? at + 1 : 0;
    }
    return at;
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

/* The depth of the block that ends the local or the value of r. */
static int reach_depth(const struct escape_walk *w, const struct reach *r)
{
    return r->value != NULL ? r->depth : depth_of(w, r->local);
}

/* The reach of o whose block ends first, or NULL for a value that reaches no
   local. */
static const struct reach *deepest(const struct escape_walk *w,
                                   struct origin o)
{
    const struct reach *found = NULL;
    size_t i;

    for (i = 0; i < o.count; i++) {
        if (found == NULL ||
            reach_depth(w, &o.reach[i]) > reach_depth(w, found)) {
            found = &o.reach[i];
        }
    }
    return found;
}

/* The reach of o to a local whose block ends first, or NULL. */
static const struct reach *deepest_local(const struct escape_walk *w,
                                         struct origin o)
{
    const struct reach *found = NULL;
    size_t i;

    for (i = 0; i < o.count; i++) {
        if (o.reach[i].value == NULL &&
            (found == NULL ||
             reach_depth(w, &o.reach[i]) > reach_depth(w, found))) {
            found = &o.reach[i];
        }
    }
    return found;
}

/* Whether the name sym means one value for its whole life, or for one turn of
   the loop that declares it. */
static bool is_fixed(const struct escape_walk *w, const struct symbol *sym)
{
    return sym != NULL &&
           (sym->kind == SYMBOL_LOCAL || sym->kind == SYMBOL_PARAM) &&
           !sym->captured && !sym->address_given &&
           !ptr_set_has(&w->rebound, sym);
}

/* Whether the indexes a and b name one element at each read: equal constants,
   or one name of is_fixed. */
static bool same_index(const struct escape_walk *w, const struct expr *a,
                       const struct expr *b)
{
    struct part_key x;
    struct part_key y;

    if (a->as.index.index->kind == EXPR_NAME &&
        b->as.index.index->kind == EXPR_NAME &&
        a->as.index.index->symbol == b->as.index.index->symbol &&
        is_fixed(w, a->as.index.index->symbol)) {
        return true;
    }
    return part_key_of(w, a, &x) && part_key_of(w, b, &y) && same_key(&x, &y);
}

/* Whether a and b read one place: a name, with fields and elements of
   same_index after it. */
static bool same_path(const struct escape_walk *w, const struct expr *a,
                      const struct expr *b)
{
    while (a->kind == b->kind &&
           (a->kind == EXPR_FIELD || a->kind == EXPR_INDEX)) {
        const struct name *x = &a->as.field.name;
        const struct name *y = &b->as.field.name;
        if (a->kind == EXPR_INDEX) {
            if (!same_index(w, a, b)) {
                return false;
            }
            a = a->as.index.base;
            b = b->as.index.base;
            continue;
        }
        if (x->length != y->length ||
            memcmp(x->text, y->text, x->length) != 0) {
            return false;
        }
        a = a->as.field.base;
        b = b->as.field.base;
    }
    return a->kind == EXPR_NAME && b->kind == EXPR_NAME &&
           a->symbol != NULL && a->symbol == b->symbol;
}

static bool same_read(const struct escape_walk *w, const struct expr *a,
                      const struct expr *b)
{
    return a == b || (a != NULL && b != NULL && same_path(w, a, b));
}

/* Whether a and b differ in their boxes alone. */
static bool is_same_reach(const struct escape_walk *w, const struct reach *a,
                          const struct reach *b)
{
    return a->local == b->local && a->value == b->value &&
           a->place == b->place && a->leave == b->leave && a->own == b->own &&
           a->near == b->near &&
           (!a->own || (same_read(w, a->made, b->made) &&
                        same_read(w, a->first, b->first)));
}

/* The reach among the first count of list that differs from r in its boxes
   alone, or NULL. */
static struct reach *same_reach(const struct escape_walk *w,
                                struct reach *list, size_t count,
                                const struct reach *r)
{
    size_t i;

    for (i = 0; i < count; i++) {
        if (is_same_reach(w, &list[i], r)) {
            return &list[i];
        }
    }
    return NULL;
}

/* The number of locals and values that the count reaches of list name. */
static size_t locals_in(const struct reach *list, size_t count)
{
    size_t found = 0;
    size_t i;
    size_t j;

    for (i = 0; i < count; i++) {
        for (j = 0; j < i; j++) {
            if (list[j].local == list[i].local &&
                list[j].value == list[i].value) {
                break;
            }
        }
        found += j == i;
    }
    return found;
}

/* The one reach that stands for the count reaches of list. */
static struct origin for_many(const struct escape_walk *w,
                              const struct reach *list, size_t count)
{
    struct origin all = no_origin;
    struct reach one;
    size_t i;

    all.reach = list;
    all.count = count;
    one = *deepest(w, all);
    for (i = 0; i < count; i++) {
        one.boxes |= list[i].boxes;
    }
    /* A mark would clear the others as well. */
    one.place = NULL;
    one.leave = LEAVE_NONE;
    one.own = false;
    all = reach_one(w, one);
    all.many = true;
    return all;
}

/* The origin of a value that is one of a and b, or holds both. The list of a
   stays where b adds nothing to it, by which add_late sees that it is done. */
static struct origin join(const struct escape_walk *w, struct origin a,
                          struct origin b)
{
    struct origin out = a;
    struct reach *list;
    size_t count = a.count;
    bool grown = false;
    size_t i;

    out.lent = depth_of(w, b.lent) > depth_of(w, a.lent) ? b.lent : a.lent;
    out.locked = depth_of(w, b.locked) > depth_of(w, a.locked) ? b.locked
                                                               : a.locked;
    out.made = a.made || b.made;
    out.elsewhere = a.elsewhere || b.elsewhere;
    out.many = a.many || b.many;
    if (b.count == 0) {
        return out;
    }
    if (a.count == 0) {
        out.reach = b.reach;
        out.count = b.count;
        return out;
    }
    list = arena_alloc(w->pass, (a.count + b.count) * sizeof *list);
    memcpy(list, a.reach, a.count * sizeof *list);
    for (i = 0; i < b.count; i++) {
        struct reach *same = same_reach(w, list, count, &b.reach[i]);
        if (same == NULL) {
            list[count++] = b.reach[i];
            grown = true;
        } else if ((b.reach[i].boxes & ~same->boxes) != 0) {
            same->boxes |= b.reach[i].boxes;
            grown = true;
        }
    }
    if (!grown && a.many == out.many) {
        return out;
    }
    if (out.many || locals_in(list, count) > REACH_MAX) {
        struct origin all = for_many(w, list, count);
        out.reach = all.reach;
        out.count = all.count;
        out.many = true;
        return out;
    }
    out.reach = list;
    out.count = count;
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
        if (says_nothing(value)) {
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

/* The origin of a part of type t of a value of origin o, or of an element of
   a slice: `w.all()[0]` and `w.pair().0` are what the call gave. DESIGN: of a
   value that the program wrote, a part that is a pointer, a slice, a text or a
   function is what a call gave. An aggregate in it may be one that the program
   wrote as well, `[P { at: same(&x) }][0]`, and the origin does not tell the
   two apart, so it stays one. */
static struct origin part_from(const struct escape_walk *w, struct origin o,
                               const struct type *t)
{
    enum leave to[] = {LEAVE_NONE, LEAVE_RECEIVER, LEAVE_WRAPPED,
                       LEAVE_RESULT};

    t = under_none(t);
    if (is_view(t) || (t != NULL && t->kind == TYPE_FN)) {
        to[LEAVE_WRAPPED] = LEAVE_RESULT;
    }
    return with_leaves(w, o, to);
}

/* The origin o of the value of r or of a part of it, as a statement reads it.
   DESIGN: a function that has the address of a local may put any pointer
   into it, and no `=` of this body shows it. The address may have been
   given earlier and used by a later call, so it counts for the whole body.
   A `construct` has the address of the object it makes. A pointer read from
   such a local may therefore lead outside every local, a part that no
   record names included. The parts keep their origins otherwise, so a lent
   one does not spread. */
static struct origin held_in(const struct escape_local *r, struct origin o)
{
    o.elsewhere = o.elsewhere || r->shared;
    return o;
}

/* The origin of a part of the value of r that no record follows. DESIGN:
   a part read from an aggregate parameter is not derived from it, as a
   pointer read from a field through one is not, by `M-14`. That leaves one
   way out. `M-11` refuses an argument that holds a reference to a local of
   the caller, and lets pass one that holds a lent parameter of it. So
   `fn f(p: *int) { g(Pair { a: p, b: p }); }`, where g stores its `p.a`,
   would let `f(&x)` leak. The facts of sema_facts.c refuse that call where
   every run of g stores the part, and the lines on `M-14` in
   docs/v2-decisions.md name the forms that stay open. */
static struct origin part_of_whole(const struct escape_walk *w,
                                   const struct escape_local *r)
{
    struct origin o = held_in(r, r->value);

    if (o.lent > 0 &&
        !is_view(under_none(w->locals[o.lent - 1].symbol->type))) {
        o.lent = 0;
    }
    return o;
}

/* The local of r behind the numbers of pointers in boxes. place is the type of
   the place that a call was given, or NULL. itself is the leave of a value
   that is the reference or holds it behind no pointer. */
static struct origin at_boxes(const struct escape_walk *w, struct reach r,
                              unsigned boxes, const struct type *place,
                              enum leave itself)
{
    struct origin out = no_origin;
    struct reach near = r;

    if (behind(boxes) != 0) {
        r.boxes = behind(boxes);
        r.place = place;
        r.bytes = place != NULL ? place->kind == TYPE_U8 : r.bytes;
        out = reach_one(w, r);
    }
    if ((boxes & BOX_ITSELF) != 0) {
        near.boxes = BOX_ITSELF;
        near.place = NULL;
        near.leave = itself;
        out = join(w, out, reach_one(w, near));
    }
    return out;
}

/* The origin of a value of type t read from the memory that a value of
   origin o points at. element is true for an element of a slice. What a lock
   guards gives a part of it, but for a pointer that sema_guards_itself. */
static struct origin read_through(const struct escape_walk *w,
                                  struct origin o, const struct type *t,
                                  bool element)
{
    static const enum leave to[] = {LEAVE_NONE, LEAVE_RECEIVER, LEAVE_NONE,
                                    LEAVE_RECEIVER};
    struct origin out = no_origin;
    size_t i;

    if (o.made || !sema_guards_itself(t)) {
        out = still_locked(w, out, o);
    }
    if (o.count == 0) {
        out.elsewhere = true;
        return out;
    }
    if (o.many) {
        o.lent = 0;
        o.locked = out.locked;
        o.elsewhere = true;
        return o;
    }
    out.elsewhere = o.elsewhere;
    o = element ? part_from(w, o, t) : with_leaves(w, o, to);
    for (i = 0; i < o.count; i++) {
        struct reach r = o.reach[i];
        unsigned boxes = one_less(r.boxes);
        if (boxes != 0) {
            if (r.place != NULL && t != NULL && !sema_has_params(t)) {
                boxes &= boxes_to(w, t, NULL, r.place, false);
            }
            /* A pointer may be the reference to the local itself, which is
               passed alone. A struct holds it and keeps its leave. */
            out = join(w, out,
                       at_boxes(w, r, boxes, r.place,
                                is_view(under_none(t)) ? LEAVE_NONE
                                                       : r.leave));
            out.elsewhere = true;
        }
        if ((r.boxes & BOX_ITSELF) == 0) {
            continue;
        }
        if (r.value != NULL || r.own) {
            /* What the value holds stands beside it, behind a pointer, by
               place_of. What an `own` field points at lies outside the local,
               and the check follows none of it. */
            out.elsewhere = true;
        } else {
            out = join(w, out, part_of_whole(w, &w->locals[r.local - 1]));
        }
    }
    return out;
}

/* o with e as the expression that made each address of a place in it.
   slice is true where e gives a slice and no `&`. */
static struct origin made_by(const struct escape_walk *w, struct origin o,
                             const struct expr *e, bool slice)
{
    struct reach *list;
    size_t i;

    if (o.count == 0) {
        return o;
    }
    list = arena_alloc(w->pass, o.count * sizeof *list);
    for (i = 0; i < o.count; i++) {
        list[i] = o.reach[i];
        if (list[i].address) {
            list[i].made = e;
            list[i].address = !slice;
        }
    }
    o.reach = list;
    return o;
}

/* o with the reaches alone that lie behind a pointer, or with the others. */
static struct origin reaches_of(const struct escape_walk *w, struct origin o,
                                bool far)
{
    struct reach *list = arena_alloc(w->pass, (o.count + 1) * sizeof *list);
    size_t count = 0;
    size_t i;

    for (i = 0; i < o.count; i++) {
        struct reach r = o.reach[i];
        r.boxes = far ? behind(r.boxes) : r.boxes & BOX_ITSELF;
        if (r.boxes != 0) {
            list[count++] = r;
        }
    }
    o.reach = list;
    o.count = count;
    return o;
}

/* o, the address of a place, for a part of type t in it. DESIGN: what the
   place holds stands behind a pointer in o. A part whose type has no pointer
   holds none of it, so `sum(part(&w).items[0..2])` of an array of `int`
   passes beside a field that holds `&w`. */
static struct origin holding(const struct escape_walk *w, struct origin o,
                             const struct type *t)
{
    return o.many || sema_holds_pointer(t) ? o : reaches_of(w, o, false);
}

/* The origin of the address of e, a value of the statement that the walk is
   at. */
static struct origin of_statement(const struct escape_walk *w,
                                  const struct expr *e)
{
    struct reach at = {.value = e,
                       .depth = w->depth + (w->if_let ? 0 : 1),
                       .made = e,
                       .address = true,
                       .boxes = BOX_ITSELF};

    return reach_one(w, at);
}

/* The origin of the address of the place e. A place reached through a
   pointer or a slice has the origin of that pointer. */
static struct origin place_of(const struct escape_walk *w,
                              const struct expr *e)
{
    const struct escape_local *r;
    const struct expr *base;

    switch (e->kind) {
    case EXPR_NAME:
        r = find(w, e->symbol);
        if (r != NULL) {
            struct reach at = {
                .local = index_of(w, r), .made = e, .address = true,
                .boxes = BOX_ITSELF};
            return reach_one(w, at);
        }
        return other_place();
    case EXPR_FIELD:
    case EXPR_INDEX:
        base = e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
        if (is_view(base->type)) {
            return value_of(w, base);
        }
        return made_by(w, holding(w, place_of(w, base), e->type), e, false);
    case EXPR_UNARY:
        return e->as.unary.op == TOKEN_STAR ? value_of(w, e->as.unary.operand)
                                            : other_place();
    default: {
        /* The value of a call or a literal lies in a place of its own, as
           the `self` of `f().g()` does. The program may call a function on
           what a call gave and hand its address to no other. */
        static const enum leave to[] = {LEAVE_NONE, LEAVE_RECEIVER,
                                        LEAVE_NONE, LEAVE_RECEIVER};
        return join(w, with_box(w, value_of(w, e), to),
                    of_statement(w, e));
    }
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
    struct origin o;

    if (r != NULL && r->parted && part_key_of(w, e, &key)) {
        const struct escape_part *part = find_part(r, &key);
        return held_in(r, part != NULL ? part->value : no_origin);
    }
    o = part_from(w, r != NULL ? part_of_whole(w, r) : value_of(w, base),
                  e->type);
    /* `v.peers[0].ch` reads a pointer that stood in the value. A struct that
       the function wrote may hold the address of a guard and has made set. */
    if (sema_guards_itself(e->type) && !o.made) {
        o.locked = 0;
    }
    return o;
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

/* Whether a pointer to part may point at a value of type whole that lies in
   a place, or at a part of that value: whole is part, a class below it, or
   has such a part. A type parameter and an interface may stand for any type.
   met holds the types with fields met in this walk, in none of which part
   lies. */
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
        sema_descends_from(whole, part)) {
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

/* Whether a pointer to part may point into the place that a pointer of type
   `*place` leads to. The object there may be of a class below place, which a
   value inside another never is. */
static bool points_into(const struct type *part, const struct type *place)
{
    struct ptr_set met = {0};
    bool lies = (part != NULL && place != NULL && part->kind == TYPE_CLASS &&
                 place->kind == TYPE_CLASS &&
                 sema_descends_from(part, place)) ||
                may_lie_in(part, place, &met);

    ptr_set_free(&met);
    return lies;
}

/* The walk of boxes_in: the place that the reference points at, or the type
   parameter whose value it is, and the types with fields met at each number
   of pointers, which need no second look. */
struct box_walk {
    const struct type *place;
    const struct type *param;
    const struct type *bytes;       /* the type `byte`, which a `str` points
                                       at */
    bool opaque;                    /* no other type parameter counts */
    struct ptr_set met[BOXED_MAX + 1];
};

/* The number of pointers behind which a value of type t may hold a pointer
   into the place of b, as one bit each. boxed is the number that leads to
   the value. BOXED_MAX stands for any number from there on. */
static unsigned boxes_in(struct box_walk *b, const struct type *t, int boxed)
{
    int next = boxed < BOXED_MAX ? boxed + 1 : BOXED_MAX;
    unsigned found = 0;
    size_t i;

    switch (t->kind) {
    /* A function knows no `T` that holds a reference but the values of type
       `T` it is given. */
    case TYPE_PARAM:
        return t == b->param || (boxed == 0 && !b->opaque) ? 1u << boxed : 0;
    case TYPE_INTERFACE:
        return 1u << boxed;
    /* `W { h: alloc H { q: p } }` holds p behind a pointer of its own. */
    case TYPE_POINTER:
    case TYPE_SLICE:
        if (points_into(t->element, b->place)) {
            found = 1u << boxed;
        }
        /* A type without fields between two pointers ends in few steps. */
        return found | boxes_in(b, t->element, next);
    case TYPE_STR:
        return points_into(b->bytes, b->place) ? 1u << boxed : 0;
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return boxes_in(b, t->element, boxed);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            found |= boxes_in(b, t->params[i], boxed);
        }
        return found;
    case TYPE_STRUCT:
    case TYPE_CLASS:
        if (!ptr_set_add(&b->met[boxed], t)) {
            return 0;
        }
        for (i = 0; i < t->field_count; i++) {
            if (t->fields[i].form != FIELD_TABLE) {
                found |= boxes_in(b, t->fields[i].type, boxed);
            }
        }
        return found;
    default:
        return 0;
    }
}

/* Whether a value of type t is a `*byte` or a `[]byte`, or has one as a tuple
   part. DESIGN: `as` gives any place without pointers as bytes, so such a view
   may point into every place, whatever its type. A `str` is made of text, and
   `mk(x).title()` would be refused with it. */
static bool is_raw(const struct type *t)
{
    size_t i;

    t = under_none(t);
    if (t == NULL) {
        return false;
    }
    if (t->kind == TYPE_TUPLE) {
        for (i = 0; i < t->param_count; i++) {
            if (is_raw(t->params[i])) {
                return true;
            }
        }
        return false;
    }
    return (t->kind == TYPE_POINTER || t->kind == TYPE_SLICE) &&
           t->element != NULL && t->element->kind == TYPE_U8;
}

/* The bits of boxes_in for a value of type t, the type parameter param or
   NULL, and the place. opaque says that a value of another type parameter has
   no pointer into it. */
static unsigned boxes_to(const struct escape_walk *w, const struct type *t,
                         const struct type *param, const struct type *place,
                         bool opaque)
{
    struct box_walk b = {0};
    unsigned found;
    size_t i;

    b.bytes = sema_builtin(w->c, TYPE_U8);
    b.param = param;
    b.place = place;
    b.opaque = opaque;
    found = boxes_in(&b, t, 0) | (is_raw(t) ? BOX_ITSELF : 0);
    for (i = 0; i <= BOXED_MAX; i++) {
        ptr_set_free(&b.met[i]);
    }
    return found;
}

/* The type of the place that an argument of type arg points at, NULL for a
   value of a type parameter. */
static const struct type *place_type(const struct escape_walk *w,
                                     const struct type *arg)
{
    return arg->kind == TYPE_STR ? sema_builtin(w->c, TYPE_U8)
           : is_view(arg)        ? arg->element
                                 : NULL;
}

/* The bits of boxes_in for a result and an argument of these types. An
   argument that is no pointer gives none. */
static unsigned boxes_between(const struct escape_walk *w,
                              const struct type *result,
                              const struct type *arg, bool opaque)
{
    result = under_none(result);
    arg = under_none(arg);
    if (result == NULL || arg == NULL ||
        (!is_view(arg) && arg->kind != TYPE_PARAM)) {
        return 0;
    }
    return boxes_to(w, result, arg, place_type(w, arg), opaque);
}

/* The result that the type fn of a function writes. */
static const struct type *written_result(const struct type *fn)
{
    return fn->has_out ? fn->params[fn->param_count - 1]->element : fn->result;
}

/* Whether the method m of a class may make a value of a type parameter from
   an argument. Its own body cannot, and that of a class below, which knows
   the type, can. DESIGN: a method with a body counts where it takes a
   pointer, a slice or a `str` that it does not keep. `m.get(k)` takes none,
   so a getter of a collection stays one. */
static bool is_maker(const struct symbol *m)
{
    const struct type *fn = m != NULL ? m->type : NULL;
    size_t i;

    if (fn == NULL || fn->kind != TYPE_FN ||
        !sema_has_params(written_result(fn))) {
        return false;
    }
    if (m->item != NULL && m->item->contract == FN_ABSTRACT) {
        return true;
    }
    for (i = 1; i + (fn->has_out ? 1 : 0) < fn->param_count; i++) {
        if (is_view(under_none(fn->params[i])) && !sema_keeps(m, i)) {
            return true;
        }
    }
    return false;
}

/* Whether a value of type t leads to a function whose result names a type
   parameter. met holds the types met in this walk. */
static bool leads_to_maker(const struct type *t, struct ptr_set *met)
{
    size_t i;

    if (t == NULL || !ptr_set_add(met, t)) {
        return false;
    }
    switch (t->kind) {
    case TYPE_FN:
        return sema_has_params(written_result(t));
    case TYPE_POINTER:
    case TYPE_SLICE:
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return leads_to_maker(t->element, met);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (leads_to_maker(t->params[i], met)) {
                return true;
            }
        }
        return false;
    case TYPE_INTERFACE:
        for (i = 0; i < t->member_count; i++) {
            const struct symbol *m = t->members[i]->symbol;
            if (m != NULL && leads_to_maker(m->type, met)) {
                return true;
            }
        }
        return false;
    case TYPE_PARAM:
        for (i = 0; i < t->iface_count; i++) {
            if (leads_to_maker(t->ifaces[i], met)) {
                return true;
            }
        }
        return false;
    case TYPE_STRUCT:
    case TYPE_CLASS:
        for (i = 0; t->kind == TYPE_CLASS && i < t->member_count; i++) {
            if (is_maker(t->members[i]->symbol)) {
                return true;
            }
        }
        for (i = 0; i < t->field_count; i++) {
            if (t->fields[i].form != FIELD_TABLE &&
                leads_to_maker(t->fields[i].type, met)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

/* Whether the function of type fn takes a function that makes a value of one
   of its type parameters, as `fn apply<T>(p: *int, g: fn(*int) -> T) -> T`
   does. That `T` may hold p, which the written signature does not show. */
static bool takes_maker(const struct type *fn)
{
    struct ptr_set met = {0};
    bool found = false;
    size_t i;

    for (i = 0; !found && i < fn->param_count; i++) {
        found = leads_to_maker(fn->params[i], &met);
    }
    ptr_set_free(&met);
    return found;
}

/* Whether the call e surely gives the reference that its argument at index i
   is. */
static bool gives_it(const struct expr *e, size_t i)
{
    const struct fn_facts *f = sema_facts_of(e);
    size_t k;

    for (k = 0; f != NULL && k < f->count; k++) {
        if (!f->items[k].stores && !f->items[k].walked &&
            f->items[k].param == i &&
            f->items[k].from.count == 0 && f->items[k].in.count == 0) {
            return true;
        }
    }
    return false;
}

/* The numbers of pointers behind which the value of the call e may hold the
   reference that its argument at index i is, as one bit each. value is true
   where the reference is to a value of the statement. DESIGN: a pointer, a
   slice and a `str` may always be the reference to a local, by `M-11` of
   docs/v2-spec.md, whatever they point at, since `M-19` names the getter that
   gives another object. An aggregate, and what the result points at, may hold
   it where a pointer in it has the type of a part of the place that the
   argument points at. So `mk(&x).p` of an object that holds a pointer passes
   the reference on, and `r.canvas()`, which holds `r`, does not. What the
   result points at is judged by the signature as it is written, so
   `m.get(k)` of a `Map<K, V>` gives a `V` that does not hold `m`. A function
   that takes one that makes a `T` is judged by the types of the call.

   DESIGN: a value of the statement has no name, so `M-19` has no form for its
   getters and the types of the call decide for every result, a pointer among
   them. So `mk(x).title()` passes where no part of the value is a byte. The
   written signature does not decide here: a body makes a `T` of a place of its
   own by `*(&p as *T)`, and a `*Spot` out of a `Kept<*Spot>` with a `Spot`
   inside may be that. Inside a generic a `T` of its own counts as no such
   pointer, unless the function takes a maker, or no `T` could leave through
   `cell(x).get()`. That leaves the cast open there, T1110. */
static unsigned boxes_of(const struct escape_walk *w, const struct expr *e,
                         const struct symbol *sym, size_t i, bool value)
{
    const struct type *arg = under_none(e->as.call.args[i]->type);
    const struct type *result = under_none(e->type);
    const struct type *fn = sym != NULL ? sym->type : NULL;
    bool written;
    unsigned found;

    if (result == NULL || arg == NULL || !is_view(arg)) {
        return 1;
    }
    if (fn != NULL && (fn->kind != TYPE_FN || i >= fn->param_count)) {
        fn = NULL;
    }
    written = fn != NULL &&
              !(sema_has_params(written_result(fn)) && takes_maker(fn));
    found = boxes_between(w, result, arg, value && written);
    if (written) {
        found = (found & BOX_ITSELF) |
                behind(boxes_between(w, written_result(fn), fn->params[i],
                                     false));
    }
    if (value && sema_has_params(result) && gives_it(e, i)) {
        found |= BOX_ITSELF;
    }
    return is_view(result) && !value ? found | BOX_ITSELF : found;
}

/* o without its references to values of a statement, or those alone where
   values is true. One behind a pointer is none of them. An origin of many
   locals has one reach that stands for the others, so it keeps it. */
static struct origin apart(const struct escape_walk *w, struct origin o,
                           bool values)
{
    struct reach *list;
    size_t count = 0;
    size_t i;

    if (o.many) {
        return values ? no_origin : o;
    }
    if (o.count == 0) {
        return o;
    }
    list = arena_alloc(w->pass, o.count * sizeof *list);
    for (i = 0; i < o.count; i++) {
        struct reach r = o.reach[i];
        unsigned itself = r.value != NULL ? r.boxes & BOX_ITSELF : 0;
        r.boxes = values ? itself : r.boxes & ~itself;
        if (r.boxes != 0) {
            list[count++] = r;
        }
    }
    o.reach = list;
    o.count = count;
    return o;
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
        /* walk_yield refuses the values of the `yield` itself. */
        y->value = join(y->w, y->value,
                        apart(y->w, value_of(y->w, s->as.yielded), false));
    }
    return true;
}

/* A function of the standard library that the check knows by name. */
struct known {
    const char *module;
    const char *name;
};

/* Whether the function sym is one of the count functions of names. */
static bool is_known(const struct escape_walk *w, const struct symbol *sym,
                     const struct known *names, size_t count)
{
    const struct item *it = sym->item;
    const struct name *name = it != NULL ? &it->name : &sym->name;
    size_t i;

    for (i = 0; i < count; i++) {
        if (sema_name_is(name, names[i].name) &&
            (sym->home != NULL
                 ? strcmp(sym->home->module, names[i].module) == 0
                 : sema_name_is(&w->c->module_name, names[i].module))) {
            return true;
        }
    }
    return false;
}

/* Whether the function sym gives heap text, which `M-10` of docs/v2-spec.md
   lists by name. `io.read_line` takes no argument, so it stands in no list.
   DESIGN: heap text is no local reference, whatever the function read to
   make it, so `return text.copy(out.text());` of a local
   builder passes. The marks say what a function stores and not what it
   allocates, so the names stand here, beside the rule that has them.
   `text.format` and `Error.of_format` take the bytes of a builder over with
   the function of the runtime. */
static bool gives_heap_text(const struct escape_walk *w,
                            const struct symbol *sym)
{
    static const struct known names[] = {
        {TEXT_MODULE, "format"}, {TEXT_MODULE, "copy"},
        {TEXT_MODULE, "join"},   {TEXT_MODULE, "lower"},
        {TEXT_MODULE, "upper"},  {TEXT_MODULE, "to_c"},
        {FS_MODULE, "list"},     {TEXT_MODULE, "anti_rt_builder_take"},
        {LANG_MODULE, "anti_rt_builder_take"}};

    return is_known(w, sym, names, sizeof names / sizeof names[0]);
}

/* Whether t is a pointer to `Arena` or to a class below it. */
static bool is_arena(const struct type *t)
{
    t = under_none(t);
    if (t != NULL && t->kind == TYPE_POINTER) {
        t = t->element;
    }
    for (; t != NULL; t = t->base) {
        if (sema_name_is(&t->name, "Arena") &&
            sema_name_is(&t->module, MEM_MODULE)) {
            return true;
        }
    }
    return false;
}

/* Whether the call e of sym is `copy` of `Arena`, or of a class below it,
   whose `concrete fn` is held to the same promise by copies_for_arena. */
static bool is_arena_copy(const struct escape_walk *w, const struct expr *e,
                          const struct symbol *sym)
{
    static const struct known copy[] = {{MEM_MODULE, "copy"}};
    const struct item *it = sym != NULL ? sym->item : NULL;

    if (sym == NULL || e->as.call.arg_count == 0) {
        return false;
    }
    return is_known(w, sym, copy, 1) ||
           (it != NULL && it->contract == FN_CONCRETE &&
            sema_name_is(&it->name, "copy") &&
            is_arena(e->as.call.args[0]->type));
}

/* Whether the call e of sym is `mem.slice`. */
static bool is_arena_slice(const struct escape_walk *w, const struct expr *e,
                           const struct symbol *sym)
{
    static const struct known slice[] = {{MEM_MODULE, "slice"}};

    return sym != NULL && e->as.call.arg_count == 2 &&
           is_known(w, sym, slice, 1);
}

/* What the result of the call e of sym holds of its argument at index i, by
   `M-11`. DESIGN: `Arena.copy` and `mem.slice` copy the source into the arena
   that is their first argument, so the result ends with the arena and not
   with the source. No mark says so, and the names stand here as those of
   `gives_heap_text` do. An element that holds a pointer still points where
   it did, and then the result holds what the source does. A part of a local
   array shows its elements, and the result points at copies of them. A text
   that the caller lends keeps the whole source, since no call passes on that
   it is lent. */
static struct origin passed_on(const struct escape_walk *w,
                               const struct expr *e, const struct symbol *sym,
                               size_t i)
{
    const struct expr *arg = e->as.call.args[i];
    const struct type *t = e->type;
    struct origin o;

    if (i > 0 && is_arena_copy(w, e, sym)) {
        return no_origin;
    }
    if (i > 0 && is_arena_slice(w, e, sym) && t->kind == TYPE_SLICE) {
        if (!sema_holds_pointer(t->element)) {
            return no_origin;
        }
        if (arg->kind == EXPR_SLICE &&
            arg->as.slice.base->type->kind == TYPE_ARRAY) {
            o = value_of(w, arg->as.slice.base);
            if (o.lent == 0 && !o.many) {
                return with_box(w, o, all_given);
            }
        }
    }
    return value_of(w, arg);
}

/* The type of the place that the reference r leads to, or NULL. */
static const struct type *reached_type(const struct escape_walk *w,
                                       const struct reach *r)
{
    return r->value != NULL ? r->value->type
           : r->own         ? place_type(w, under_none(r->made->type))
                            : w->locals[r->local - 1].symbol->type;
}

/* The origin of a value of type t that a function gives out of one of origin
   o, or of an object that it makes of that. DESIGN: the function may read what
   the value holds and may put it in an object of its own, so the result holds
   each local behind as many pointers as its type allows. */
static struct origin taken_out(const struct escape_walk *w, struct origin o,
                               const struct type *t)
{
    struct origin out = still_locked(w, no_origin, o);
    size_t i;

    for (i = 0; i < o.count; i++) {
        struct reach r = o.reach[i];
        const struct type *place = r.place;
        if (place == NULL || t == NULL || sema_has_params(t)) {
            r.place = NULL;
            out = join(w, out, reach_one(w, r));
            place = reached_type(w, &r);
        }
        if (place != NULL && t != NULL) {
            unsigned boxes = boxes_to(w, t, NULL, place, false);
            out = join(w, out, at_boxes(w, r, boxes, place, r.leave));
        }
    }
    out.elsewhere = true;
    out.many = out.many || o.many;
    return out;
}

/* What a function that gets a value of origin o may read of what a lock
   guards: the value itself, and what a store left in each local that it refers
   to. */
static struct origin locked_in(const struct escape_walk *w, struct origin o)
{
    struct origin out = still_locked(w, no_origin, o);
    size_t i;

    for (i = 0; i < o.count; i++) {
        if (o.reach[i].value == NULL) {
            out = still_locked(w, out, w->locals[o.reach[i].local - 1].value);
        }
    }
    return out;
}

/* o without its near reaches. DESIGN: a call, an object of `alloc` and a store
   behind a pointer may share a near value, and the check follows it no
   further. */
static struct origin without_near(const struct escape_walk *w, struct origin o)
{
    struct reach *list = arena_alloc(w->pass, (o.count + 1) * sizeof *list);
    size_t count = 0;
    size_t i;

    if (o.many) {
        return o;
    }
    for (i = 0; i < o.count; i++) {
        if (!o.reach[i].near) {
            list[count++] = o.reach[i];
        }
    }
    o.reach = list;
    o.count = count;
    return o;
}

/* The class of the object that a pointer of type t leads to, or NULL. */
static const struct type *object_class(const struct type *t)
{
    t = under_none(t);
    return t != NULL && t->kind == TYPE_POINTER &&
                   t->element->kind == TYPE_CLASS
               ? t->element
               : NULL;
}

/* The class of the local object that r is the address of, where it lies below
   the class of the parameter type arg and gives the body of the function sym,
   or NULL. DESIGN: such a body knows fields that the class of the parameter
   does not show, so what it gives is judged by the class of the object. A
   function that the class below leaves as it is knows none of them. */
static const struct type *body_below(const struct reach *r,
                                     const struct symbol *sym,
                                     const struct type *arg)
{
    const struct type *above = object_class(arg);
    const struct type *t = r->address && !r->own ? r->made->type : NULL;
    const struct type *object = t;
    size_t i;

    if (above == NULL || t == NULL || t->kind != TYPE_CLASS || sym == NULL ||
        sym->item == NULL ||
        !sema_descends_from(t, above)) {
        return NULL;
    }
    for (; t != NULL && t != above; t = t->base) {
        for (i = 0; i < t->member_count; i++) {
            const struct item *it = t->members[i];
            if (it->contract == FN_CONCRETE &&
                it->name.length == sym->item->name.length &&
                memcmp(it->name.text, sym->item->name.text,
                       it->name.length) == 0) {
                return object;
            }
        }
    }
    return NULL;
}

/* The value o of the pointer e to a class, read as a pointer to a class below
   it. DESIGN: the type of a call shows what an object of its class can hold,
   and one of a class below may hold the argument in a field of its own. The
   cast names that class, so what the call gave is judged again. What any other
   value holds is known without a type. */
static struct origin lowered(const struct escape_walk *w, struct origin o,
                             const struct expr *e)
{
    const struct type *from = object_class(e->as.cast.operand->type);
    const struct type *to = object_class(e->type);
    struct origin out = o;
    size_t i;

    if (from == NULL || to == NULL || from == to ||
        !sema_descends_from(to, from)) {
        return o;
    }
    for (i = 0; i < o.count; i++) {
        struct reach r = o.reach[i];
        const struct type *place =
            r.place != NULL ? r.place : reached_type(w, &r);
        if (r.leave != LEAVE_RESULT || (r.boxes & BOX_ITSELF) == 0 ||
            place == NULL) {
            continue;
        }
        out = join(w, out,
                   at_boxes(w, r,
                            behind(boxes_to(w, under_none(e->type), NULL,
                                            place, false)),
                            place, r.leave));
    }
    return out;
}

/* The origin of what the call e gives. DESIGN: the result may be any
   argument at a parameter without `keep`, or lie in it, so it has the local
   half of each, by `M-11`. An object that `T(args)` makes is no result: its
   `construct` cannot store an argument it does not keep, and a local
   reference is refused where it does. It may hold a part of what a lock
   guards, whether it keeps the argument or not, since a function may read a
   field of one that it does not keep.

   DESIGN: the result is a local reference itself, so it may be passed on
   alone, whichever argument it may hold: `w.player().move()` of a local `w`,
   and `show(parse(b.text()))`. So may an element of a slice and a part of a
   tuple or a struct that the call gives. What is read out of the object
   behind it may stand as a receiver, as in `w.player().stats.bump()`, and be
   no other argument where its own type says that it holds `w`, by boxes_to.
   proven leaves each out where it may be passed on. A function that stores a
   part of what it gets that way stores the local, T1105. */
static struct origin call_value(const struct escape_walk *w,
                                const struct expr *e)
{
    const struct symbol *sym = called(e);
    struct yields y = {w, no_origin};
    struct ast_visitor v = {yield_expr, yield_stmt, NULL, NULL};
    bool passes = e->as.call.builds == NULL &&
                  (sym == NULL || !gives_heap_text(w, sym));
    size_t count = passes ? e->as.call.arg_count : 0;
    size_t i;

    for (i = 0; (passes || e->as.call.builds != NULL) &&
                i < e->as.call.arg_count;
         i++) {
        struct origin o = locked_in(w, value_of(w, e->as.call.args[i]));
        o.made = o.locked > 0 &&
                 (o.made || lends_guard(e->as.call.args[i]));
        if (o.made || !sema_guards_itself(e->type)) {
            y.value = still_locked(w, y.value, o);
        }
    }
    for (i = 0; i < count; i++) {
        const struct type *arg = under_none(e->as.call.args[i]->type);
        const struct type *place = arg != NULL ? place_type(w, arg) : NULL;
        struct origin o = no_origin;
        int kind;
        if (!sema_keeps(sym, i)) {
            /* What a call makes of a near value may be a copy. */
            o = given_for(w, without_near(w, passed_on(w, e, sym, i)));
            o.lent = 0;
            o.locked = 0;
        }
        if (o.many) {
            y.value = join(w, y.value, o);
            continue;
        }
        y.value = join(w, y.value,
                       taken_out(w, reaches_of(w, o, true), e->type));
        o = reaches_of(w, o, false);
        for (kind = 0; kind < 2; kind++) {
            struct origin part = apart(w, o, kind == 1);
            unsigned boxes =
                part.count > 0 ? boxes_of(w, e, sym, i, kind == 1) : 0;
            size_t j;
            for (j = 0; j < part.count; j++) {
                const struct type *below =
                    body_below(&part.reach[j], sym, arg);
                y.value = join(w, y.value,
                               at_boxes(w, part.reach[j], boxes, place,
                                        LEAVE_RESULT));
                if (below != NULL) {
                    y.value = join(
                        w, y.value,
                        at_boxes(w, part.reach[j],
                                 behind(boxes_to(w, under_none(e->type), NULL,
                                                 below, false)),
                                 below, LEAVE_RESULT));
                }
            }
        }
    }
    y.value.elsewhere = true;
    if (e->as.call.handler.kind == HANDLE_BLOCK) {
        v.data = &y;
        ast_walk_block(&v, e->as.call.handler.body);
    }
    return y.value;
}

/* The class whose `construct` runs when a value of the class t is made: t, a
   class above it or the class of a field inside it. NULL where there is
   none. keeping asks for one that keeps its `self`. met holds the classes
   met in this walk. */
static const struct type *constructs(const struct type *t, bool keeping,
                                     struct ptr_set *met)
{
    const struct type *found;
    size_t i;

    while (t != NULL && t->kind == TYPE_ARRAY) {
        t = t->element;
    }
    for (; t != NULL && t->kind == TYPE_CLASS && ptr_set_add(met, t);
         t = t->base) {
        for (i = 0; i < t->member_count; i++) {
            if (sema_name_is(&t->members[i]->name, "construct") &&
                (!keeping || sema_keeps(t->members[i]->symbol, 0))) {
                return t;
            }
        }
        for (i = 0; i < t->field_count; i++) {
            found = t->fields[i].type != t->base
                        ? constructs(t->fields[i].type, keeping, met)
                        : NULL;
            if (found != NULL) {
                return found;
            }
        }
    }
    return NULL;
}

/* The answer of constructs in a walk of its own. */
static const struct type *constructed(const struct type *t, bool keeping)
{
    struct ptr_set met = {0};
    const struct type *found = constructs(t, keeping, &met);

    ptr_set_free(&met);
    return found;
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
    return wrapped(w, o);
}

/* Whether the field name of an object of the class t, or of a class above
   it, is `own`. */
static bool is_own_field(const struct type *t, const struct name *name)
{
    for (; t != NULL && t->kind == TYPE_CLASS; t = t->base) {
        const struct struct_field *f = types_find_field(t, name);
        if (f != NULL) {
            return f->owned;
        }
    }
    return false;
}

/* Whether the value of origin o is derived from the error that a `catch`
   binds, which its handler deletes. */
static bool of_caught(const struct escape_walk *w, struct origin o)
{
    return o.lent > 0 && w->locals[o.lent - 1].symbol->caught;
}

static bool is_pointer(const struct type *t)
{
    t = under_none(t);
    return t != NULL && t->kind == TYPE_POINTER;
}

/* Whether the type t or a class above it has a `destruct`, which may empty the
   `own` fields before the teardown deletes them. The one of the root class does
   nothing. */
static bool has_destruct(const struct type *t)
{
    size_t i;

    for (; t != NULL && (t->kind != TYPE_CLASS || t->base != NULL);
         t = t->base) {
        for (i = 0; i < t->member_count; i++) {
            if (sema_name_is(&t->members[i]->name, "destruct")) {
                return true;
            }
        }
    }
    return false;
}

/* Whether a `destruct` may empty the place e of the local at index local minus
   1 before the teardown, so a near value of it may outlive the local. */
static bool may_empty(const struct escape_walk *w, size_t local,
                      const struct expr *e)
{
    while (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX) {
        e = e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
        if (has_destruct(sema_struct_of(e->type))) {
            return true;
        }
    }
    return has_destruct(sema_struct_of(w->locals[local - 1].symbol->type));
}

/* The reference to its object that the place of the `own` field e gives, or no
   origin. DESIGN: the teardown of the object deletes what the field holds, by
   `M-7` of docs/v2-spec.md, so the value ends with the object as an address in
   it does. That counts for a local object, for an inline part of one and for
   the error of a `catch`. It counts through a pointer to such an object too,
   where the class of the object fits in the local. So the `name` of a
   `*Player` that a local list gives is none. A parameter and an object of
   `alloc` have an end that this function does not show. The object that an
   `own` field holds deletes its own fields as well, so `h.next.s` ends with
   `h`. What any other pointer leads to may be anything. */
static struct origin owner_of(const struct escape_walk *w,
                              const struct expr *e)
{
    const struct expr *base = e->as.field.base;
    struct origin out = no_origin;
    struct origin o;
    size_t i;

    /* The object lies in the place that the base names or points at. */
    o = is_view(base->type) ? value_of(w, base) : place_of(w, base);
    for (i = 0; i < o.count; i++) {
        const struct reach *to = &o.reach[i];
        struct reach at = {.local = to->local, .made = e,
                           .boxes = BOX_ITSELF, .own = true, .first = e};
        const struct type *place;
        if (to->value != NULL || (to->boxes & BOX_ITSELF) == 0 ||
            (!to->own &&
             w->locals[to->local - 1].symbol->kind == SYMBOL_PARAM)) {
            continue;
        }
        /* An element keeps the read of its field, whose type says nothing of
           the object. */
        place = to->own && !is_pointer(to->made->type)
                    ? NULL
                    : reached_type(w, to);
        if (place != NULL && !points_into(sema_struct_of(base->type), place)) {
            continue;
        }
        if (to->own && may_empty(w, to->local, e)) {
            continue;
        }
        if (to->own) {
            at.first = to->first;
            at.near = true;
        }
        out = join(w, out, reach_one(w, at));
    }
    if (of_caught(w, o)) {
        struct reach at = {.local = o.lent, .made = e, .boxes = BOX_ITSELF,
                           .own = true, .first = e};
        out = join(w, out, reach_one(w, at));
    }
    out.elsewhere = out.count > 0;
    return out;
}

/* The reaches of o as near ones, but for an object whose `destruct` may empty
   the place e. */
static struct origin as_near(const struct escape_walk *w, struct origin o,
                             const struct expr *e)
{
    struct reach *list = arena_alloc(w->pass, (o.count + 1) * sizeof *list);
    size_t count = 0;
    size_t i;

    for (i = 0; i < o.count; i++) {
        if (!may_empty(w, o.reach[i].local, e)) {
            list[count] = o.reach[i];
            list[count++].near = true;
        }
    }
    o.reach = list;
    o.count = count;
    return o;
}

/* The reference to its object that a read of the `own` field e gives, or no
   origin. */
static struct origin owned_read(const struct escape_walk *w,
                                const struct expr *e)
{
    return is_view(under_none(e->type)) &&
                   is_own_field(sema_struct_of(e->as.field.base->type),
                                &e->as.field.name)
               ? owner_of(w, e)
               : no_origin;
}

/* Whether the collection type t has elements, keys or values of type of. */
static bool holds_elements(const struct type *t, const struct type *of)
{
    size_t i;

    for (i = 0; t->generic != NULL && i < t->generic->type_param_count; i++) {
        if (t->args[i] == of) {
            return true;
        }
    }
    return false;
}

/* The reference to its object that an element of type t gives, read through a
   value of origin o, or no origin. o leads into the storage of an `own` slice
   or to an `own` collection. DESIGN: by `M-8` the object deletes each element
   that is a pointer, a slice or a `str`, so it ends with the object as the
   value of an `own` field does. made is the read, or NULL where the message
   names the field. */
static struct origin owned_element(const struct escape_walk *w,
                                   struct origin o, const struct type *t,
                                   const struct expr *made)
{
    struct origin out = no_origin;
    size_t i;
    size_t j;

    for (i = 0; is_view(under_none(t)) && i < o.count; i++) {
        const struct reach *r = &o.reach[i];
        const struct type *of = r->made->type;
        struct origin owner = no_origin;
        if (r->value != NULL || of == NULL || !sema_is_own_place(r->made)) {
            continue;
        }
        if (r->own && (r->boxes & BOX_ITSELF) != 0 &&
            of->kind == TYPE_SLICE && of->element == t) {
            owner = reach_one(w, *r);
        } else if (r->address && is_collection(of) && holds_elements(of, t)) {
            owner = owner_of(w, r->made);
        }
        for (j = 0; j < owner.count; j++) {
            struct reach at = owner.reach[j];
            if (may_empty(w, at.local, at.made)) {
                continue;
            }
            at.made = made != NULL ? made : at.made;
            at.near = true;
            at.leave = LEAVE_NONE;
            at.boxes = BOX_ITSELF;
            out = join(w, out, reach_one(w, at));
        }
    }
    out.elsewhere = out.count > 0;
    return out;
}

/* The origin of what the place of the field or the index e holds, without the
   reference that owned_read gives. */
static struct origin field_value(const struct escape_walk *w,
                                 const struct expr *e)
{
    const struct expr *base =
        e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
    const struct expr *from = base;

    /* `v.inner.chan` reads the pointer from the memory that v points at. */
    while (sema_guards_itself(e->type) && !is_view(from->type) &&
           (from->kind == EXPR_FIELD || from->kind == EXPR_INDEX)) {
        from = from->kind == EXPR_FIELD ? from->as.field.base
                                        : from->as.index.base;
    }
    if (from != base && is_view(from->type) &&
        value_of(w, from).count == 0) {
        return read_through(w, value_of(w, from), e->type, false);
    }
    return is_view(base->type)
               ? read_through(w, value_of(w, base), e->type,
                              e->kind == EXPR_INDEX)
               : part_value(w, e);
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
        return r != NULL ? held_in(r, r->value) : other_place();
    case EXPR_NONE:
        return no_origin;
    case EXPR_UNARY:
        if (e->as.unary.op == TOKEN_STAR) {
            o = value_of(w, e->as.unary.operand);
            return join(w, read_through(w, o, e->type, false),
                        owned_element(w, o, e->type, NULL));
        }
        return e->as.unary.op == TOKEN_AMP ? place_of(w, e->as.unary.operand)
                                           : other_place();
    case EXPR_CAST:
        return sema_holds_pointer(e->as.cast.operand->type) ||
                       e->as.cast.operand->kind == EXPR_NONE
                   ? lowered(w, value_of(w, e->as.cast.operand), e)
                   : other_place();
    case EXPR_SLICE:
        if (is_view(e->as.slice.base->type)) {
            return value_of(w, e->as.slice.base);
        }
        return made_by(w, place_of(w, e->as.slice.base), e, true);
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
        o = field_value(w, e);
        if (e->kind == EXPR_FIELD) {
            return join(w, o, owned_read(w, e));
        }
        return is_view(base)
                   ? join(w, o, owned_element(w, value_of(w, e->as.index.base),
                                              e->type, e))
                   : o;
    case EXPR_BINARY:
        /* `q ?? &x` is the value of either side. Every other operator that
           gives a pointer calls a hook, whose result has the local half
           alone, as that of a call. */
        o = join(w, value_of(w, e->as.binary.left),
                 value_of(w, e->as.binary.right));
        if (e->as.binary.op != TOKEN_QUESTION_QUESTION) {
            o = given_for(w, without_near(w, o));
            o.lent = 0;
            o.elsewhere = true;
        }
        return o;
    case EXPR_TUPLE:
        return list_value(w, e->as.tuple.elements, e->as.tuple.count);
    case EXPR_ARRAY_LIT:
        return list_value(w, e->as.array_lit.elements, e->as.array_lit.count);
    case EXPR_ARRAY_REPEAT:
        return wrapped(w, value_of(w, e->as.array_repeat.value));
    case EXPR_STRUCT_LIT:
        for (i = 0; i < e->as.struct_lit.field_count; i++) {
            o = join(w, o, value_of(w, e->as.struct_lit.fields[i].value));
        }
        o.elsewhere = o.elsewhere || constructed(e->type, false) != NULL;
        return wrapped(w, o);
    case EXPR_SLICE_LIT:
        for (i = 0; i < e->as.slice_lit.field_count; i++) {
            o = join(w, o, value_of(w, e->as.slice_lit.fields[i].value));
        }
        return wrapped(w, o);
    case EXPR_ALLOC:
        /* DESIGN: an object of `alloc T { }` holds what the literal gives
           its fields, so its pointer has the origin of the literal. */
        o = with_box(w, without_near(w, value_of(w, e->as.alloc.value)),
                     none_given);
        o.elsewhere = true;
        return o;
    case EXPR_CALL:
        return call_value(w, e);
    default:
        return other_place();
    }
}

static void write_value(struct text *out, const struct expr *e);

/* Append e as a program writes it, for a message. A part of an expression
   that a message has no use for is written as `...`. */
static void write_expr(struct text *out, const struct expr *e)
{
    char op[OP_TEXT];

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
        /* The checker writes `b.super.s` for the `b.s` of the program. */
        if (e->as.field.promoted && sema_name_is(&e->as.field.name, "super")) {
            return;
        }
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
    case EXPR_BINARY:
        write_expr(out, e->as.binary.left);
        text_appendf(out, " %s ", sema_op_text(e->as.binary.op, op));
        write_expr(out, e->as.binary.right);
        return;
    case EXPR_CAST:
        write_expr(out, e->as.cast.operand);
        return;
    case EXPR_CALL:
        /* `T(args)` names its `construct`, which the program does not write. */
        if (e->as.call.builds == NULL && called(e) != NULL &&
            called(e)->item != NULL && called(e)->item->has_self &&
            e->as.call.arg_count > 0) {
            write_value(out, e);
            return;
        }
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

/* Append e, a value of a statement or a result, as a program writes it. The
   checker gives the call of a function with `self` its receiver as the first
   argument, and an operator is such a call. */
static void write_value(struct text *out, const struct expr *e)
{
    const struct symbol *sym = e->kind == EXPR_CALL ? called(e) : NULL;
    const struct item *it = sym != NULL ? sym->item : NULL;
    const struct expr *self;

    if (it == NULL || !it->has_self || e->as.call.arg_count == 0) {
        write_expr(out, e);
        return;
    }
    self = e->as.call.args[0];
    if (self->kind == EXPR_UNARY && self->as.unary.op == TOKEN_AMP) {
        self = self->as.unary.operand;
    }
    if (it->is_operator && !sema_name_is(&it->name, LANG_HOOK_INDEX)) {
        text_append(out, "(...)");
        return;
    }
    write_value(out, self);
    if (it->is_operator && e->as.call.arg_count > 1) {
        text_append(out, "[");
        write_expr(out, e->as.call.args[1]);
        text_append(out, "]");
        return;
    }
    text_append(out, ".");
    text_append_bytes(out, it->name.text, it->name.length);
    text_append(out, "(...)");
}

/* The text of the expression that made the reference r. */
static void write_reference(struct text *out, const struct reach *r)
{
    text_append(out, r->address ? "&" : "");
    write_expr(out, r->made);
}

/* Whether it is a `concrete fn` that replaces `copy` of `Arena`. */
static bool copies_for_arena(const struct item *it)
{
    return it->contract == FN_CONCRETE && it->self != NULL &&
           sema_name_is(&it->name, "copy") && is_arena(it->self->type);
}

/* What a message adds where a copy of the text is the way out. DESIGN: a
   `copy` of a class below `Arena` promises a text that its blocks hold. One of
   `text.copy` would never be deleted, so nothing is added there. */
static const char *copy_advice(const struct escape_walk *w)
{
    return w->frame != NULL && copies_for_arena(w->frame)
               ? ""
               : ", `text.copy` gives a text of its own";
}

/* The loops around the declaration of sym. */
static int loops_of(const struct escape_walk *w, const struct symbol *sym)
{
    const struct escape_local *r = find(w, sym);

    return r != NULL ? r->loops : 0;
}

/* Whether an `=` to the place of e takes what the reach r says out of its
   object: the check follows names, fields and elements of same_index alone. e
   is r->made or r->first. DESIGN: a name that is not the local itself has to be
   one of is_fixed that an `own` field gave, so both the read and the `=` mean
   one object. It means another in the next turn of its loop. loops is that of
   the place that holds the value, which such a loop may not lie in. */
static bool can_take(const struct escape_walk *w, const struct reach *r,
                     const struct expr *e, int loops)
{
    while (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX) {
        const struct expr *index;
        if (e->kind == EXPR_FIELD) {
            e = e->as.field.base;
            continue;
        }
        index = e->as.index.index;
        e = e->as.index.base;
        if (e->type == NULL || e->type->kind != TYPE_SLICE ||
            (e->kind != EXPR_NAME && !sema_is_own_place(e)) ||
            (index->kind == EXPR_NAME && index->symbol != NULL &&
             loops_of(w, index->symbol) > loops)) {
            return false;
        }
    }
    if (e->kind != EXPR_NAME || e->symbol == NULL) {
        return false;
    }
    return e->symbol == w->locals[r->local - 1].symbol ||
           (r->made != r->first && is_fixed(w, e->symbol) &&
            loops_of(w, e->symbol) <= loops);
}

/* Whether a and b name a field of one name, or an element each. */
static bool is_same_part(const struct expr *a, const struct expr *b)
{
    if (a->kind != b->kind) {
        return false;
    }
    return a->kind == EXPR_INDEX ||
           (a->kind == EXPR_FIELD &&
            a->as.field.name.length == b->as.field.name.length &&
            memcmp(a->as.field.name.text, b->as.field.name.text,
                   a->as.field.name.length) == 0);
}

/* Whether an `=` to target takes what the reach r says out of its object. The
   place that led out of the local takes with it what was read behind it. Of a
   near value any `=` to a part of the same name may do it. */
static bool is_taken_by(const struct escape_walk *w, const struct reach *r,
                        const struct expr *target, int loops)
{
    /* The element of a loop has the field that the loop walks as made. */
    if (r->near && (is_same_part(r->made, target) ||
                    is_same_part(r->first, target) ||
                    (target->kind == EXPR_INDEX &&
                     is_same_part(r->made, target->as.index.base)))) {
        return true;
    }
    return r->own && ((same_path(w, r->made, target) &&
                       can_take(w, r, r->made, loops)) ||
                      (same_path(w, r->first, target) &&
                       can_take(w, r, r->first, loops)));
}

/* Append the way out that a message about the reference to names. t is the type
   of the value, and shares where the value goes to a `keep` parameter. DESIGN: a
   part that a list or a camera points at stays with its object, so another
   value in the field would lose it. The object then comes from `alloc`, by
   `M-19`. The error of a `catch` never does. A `return` and a `=` move the
   part out. */
static void write_way_out(struct text *out, const struct escape_walk *w,
                          const struct reach *to, const struct type *t,
                          bool shares)
{
    const char *copy =
        t != NULL && t->kind == TYPE_STR ? copy_advice(w) : "";
    const struct type *of = to->made->type;
    /* The element of a loop has the field that the loop walks as made. */
    bool element = to->made->kind == EXPR_INDEX ||
                   (of != NULL && t != NULL && of->kind == TYPE_SLICE &&
                    !(t->kind == TYPE_SLICE && t->element == of->element));
    const struct symbol *owner = w->locals[to->local - 1].symbol;

    if (to->own && shares && !owner->caught) {
        text_appendf(out, ", make `%.*s` with `alloc` to share it",
                     (int)owner->name.length, owner->name.text);
    } else if (to->own && !is_collection(to->made->type) &&
               can_take(w, to, to->made, w->looped)) {
        text_appendf(out, ", give the %s another value after the read",
                     element ? "element" : "field");
    } else if (to->own && copy[0] == '\0' && !owner->caught) {
        /* A read through a pointer or an index, which no `=` takes out. */
        text_appendf(out, ", make `%.*s` with `alloc`",
                     (int)owner->name.length, owner->name.text);
    } else {
        text_append(out, copy);
        return;
    }
    if (copy[0] != '\0') {
        text_append(out, ", or `text.copy` gives a text of its own");
    }
}

/* Refuse e, whose value is or holds the reference of to, which would outlive
   its local. bound says that a `let` takes e. DESIGN: a `let` for the value of
   the statement keeps it as long as that name. At a `return`, a `=`, a `yield`
   and a `keep` argument it would only turn the message into one about a
   local, so nothing is advised there. shares is that of write_way_out. One
   read of an `own` field gives one message, wherever its value goes. */
static void refuse_local(struct escape_walk *w, const struct expr *e,
                         const struct reach *to, bool bound, bool shares)
{
    const struct escape_local *r;
    const struct name *n;
    const char *kind;
    const struct type *t = under_none(e->type);
    size_t given = w->c->diags->count;
    struct text made = {0};
    struct text way = {0};

    if (w->quiet || (to->own && ptr_set_has(&w->told, to->made))) {
        return;
    }
    if (to->value != NULL) {
        write_value(&made, to->value);
        sema_check_at(w->c, NAME_ESCAPING_LOCAL, e->pos,
                      "`%s` ends with this statement%s", text_cstr(&made),
                      bound ? ", bind it with `let` first" : "");
        text_free(&made);
        return;
    }
    r = &w->locals[to->local - 1];
    n = &r->symbol->name;
    kind = r->symbol->kind == SYMBOL_PARAM ? "parameter" : "local";
    write_reference(&made, to);
    write_way_out(&way, w, to, t, shares);
    if (to->leave == LEAVE_NONE) {
        sema_check_at(w->c, NAME_ESCAPING_LOCAL, e->pos,
                      "`%s` refers to the %s `%.*s`, which ends at line %d%s",
                      text_cstr(&made), kind, (int)n->length, n->text,
                      r->ends, text_cstr(&way));
    } else {
        struct text named = {0};
        write_value(&named, e);
        sema_check_at(w->c, NAME_ESCAPING_LOCAL, e->pos,
                      "`%s` may hold `%s`, which a call was given, and the %s "
                      "`%.*s` ends at line %d%s",
                      text_cstr(&named), text_cstr(&made), kind,
                      (int)n->length, n->text, r->ends,
                      text_cstr(&way));
        text_free(&named);
    }
    if (to->own && w->c->diags->count > given) {
        ptr_set_add(&w->told, to->made);
    }
    text_free(&way);
    text_free(&made);
}

/* Refuse to store the value of origin o, which is derived from a parameter
   without `keep`. by is the function that would store it, or NULL for a
   `=` and for an `own` field of a literal. */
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

/* Refuse value, a part of what the lock of the parameter by guards, where it
   leaves the function that `with` runs. True where it is refused. DESIGN: a
   value whose one possible pointer is a `T` of a generic is refused for a type
   argument that holds a pointer, and the use of the generic judges that, by
   `G-7`. The body marks the parameter for it. keeper is the function whose
   parameter keeps the value and may store it anywhere, or NULL. */
static bool refuse_locked(struct escape_walk *w, const struct expr *value,
                          size_t by, const struct symbol *keeper)
{
    const struct escape_local *r = &w->locals[by - 1];
    const struct type *t = under_none(value->type);
    struct text shown = {0};

    if (!sema_holds_own_pointer(value->type)) {
        static const struct name none = {"", 0};
        if (!w->quiet) {
            sema_note_unlocked(value->type,
                               w->top->owner != NULL ? w->top->name : none);
        }
        return false;
    }
    if (w->quiet) {
        return true;
    }
    write_value(&shown, value);
    if (keeper != NULL) {
        const struct name *n =
            keeper->item != NULL ? &keeper->item->name : &keeper->name;
        sema_check_at(w->c, NAME_ESCAPING_LOCAL, value->pos,
                      "`%s` may be a part of `%.*s`, which `with` unlocks at "
                      "line %d, and `%.*s` may store it anywhere, so assign it "
                      "to a field or put it in a `List`",
                      text_cstr(&shown), (int)r->symbol->name.length,
                      r->symbol->name.text, r->ends, (int)n->length, n->text);
        text_free(&shown);
        return true;
    }
    sema_check_at(w->c, NAME_ESCAPING_LOCAL, value->pos,
                  "`%s` may be a part of `%.*s`, which `with` unlocks at line "
                  "%d%s", text_cstr(&shown), (int)r->symbol->name.length,
                  r->symbol->name.text, r->ends,
                  t != NULL && t->kind == TYPE_STR ? copy_advice(w) : "");
    text_free(&shown);
    return true;
}

/* e without the casts around it. */
static const struct expr *under_casts(const struct expr *e)
{
    while (e->kind == EXPR_CAST) {
        e = e->as.cast.operand;
    }
    return e;
}

/* The local whose object of `alloc` the place e lies in, or NULL. DESIGN: a
   function that `with` runs may make an object, put a part of the value into it
   and put the object into the value, `c.at = s.best; s.best = c;`. The object
   lies outside every local, so the store passes only where the walk knows every
   place that holds it. The local is the one holder until a statement hands the
   object on, which hand_on notes. A local that a function literal names, whose
   address the program gives or that a `=` gives another value never counts. */
static struct escape_local *object_at(const struct escape_walk *w,
                                      const struct expr *e)
{
    struct escape_local *r;

    while (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX) {
        e = e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
        if (is_view(e->type)) {
            break;
        }
    }
    if (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_STAR) {
        e = e->as.unary.operand;
    }
    e = under_casts(e);
    r = e->kind == EXPR_NAME && is_view(e->type) ? find(w, e->symbol) : NULL;
    return r != NULL && r->object != NULL ? r : NULL;
}

/* The local whose object of `alloc` the pointer e is, or leads into. */
static struct escape_local *object_of(const struct escape_walk *w,
                                      const struct expr *e)
{
    e = under_casts(e);
    if (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_AMP) {
        e = e->as.unary.operand;
        return e->kind != EXPR_NAME ? object_at(w, e) : NULL;
    }
    return e->kind == EXPR_NAME ? object_at(w, e) : NULL;
}

/* Another place may hold the object of r from here on. r may be NULL. */
static void hand_out(struct escape_local *r)
{
    if (r != NULL) {
        r->given = true;
    }
}

/* Note that the object of r goes into a place of origin to. The value behind a
   lock is one that a part of the same value may follow it into. */
static void hand_on(const struct escape_walk *w, struct escape_local *r,
                    struct origin to)
{
    size_t by = to.count == 0 && !to.many ? locked_by(w, to) : 0;

    r->given = r->given || by == 0 || (r->home > 0 && r->home != by);
    r->home = by;
}

/* Whether the object of r, which may be NULL, takes a part of what the lock of
   the parameter by guards. No function literal names r, so its function is the
   one that has the lock, or one inside it. */
static bool takes_part(const struct escape_walk *w,
                       const struct escape_local *r, size_t by)
{
    return r != NULL && !r->given &&
           (r->home == 0 || r->home == by) &&
           (locked_by(w, r->value) == 0 || locked_by(w, r->value) == by);
}

/* The type of the object that `alloc` makes for value, the first value of sym,
   where object_at may follow it, or NULL. A `construct` that keeps its `self`
   may put the object anywhere. A second local for the object takes the type
   over, and *shared is true then. */
static const struct type *made_object(const struct escape_walk *w,
                                      const struct symbol *sym,
                                      const struct expr *value, bool *shared)
{
    const struct escape_local *from;
    const struct type *t;

    *shared = false;

    if (value == NULL || sym == NULL || sym->captured || sym->address_given ||
        ptr_set_has(&w->rebound, sym)) {
        return NULL;
    }
    from = object_of(w, value);
    value = under_casts(value);
    if (from != NULL && value->kind == EXPR_NAME) {
        *shared = true;
        return from->object;
    }
    t = value->kind == EXPR_ALLOC ? value->type : NULL;
    return t != NULL && is_view(t) && constructed(t->element, true) == NULL
               ? t->element
               : NULL;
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
        /* The fields of a union lie in one place. */
        if (value->type != NULL && value->type->is_union) {
            return;
        }
        for (i = 0; i < value->as.struct_lit.field_count; i++) {
            key.field = value->as.struct_lit.fields[i].name;
            set_part(&w->locals[at], &key,
                     value_of(w, value->as.struct_lit.fields[i].value));
        }
        w->locals[at].parted = true;
        if (constructed(value->type, false) != NULL) {
            w->locals[at].shared = true;
        }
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
        w->locals[at].shared = w->locals[at].shared || from->shared;
        w->locals[at].parted = true;
        return;
    default:
        return;
    }
}

/* DESIGN: the locals that the place e lies in. A place in a local, or
   reached through a reference to one, lives as long as that local. A module
   variable and memory that a pointer reaches outlive the function or have an
   end it cannot prove, so `M-12` counts both as outside the scope of every
   local. */
static struct origin holders_of(const struct escape_walk *w,
                                const struct expr *e)
{
    const struct expr *base;

    switch (e->kind) {
    case EXPR_NAME:
        return place_of(w, e);
    case EXPR_FIELD:
    case EXPR_INDEX:
        base = e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
        return is_view(base->type) ? value_of(w, base) : holders_of(w, base);
    case EXPR_UNARY:
        return e->as.unary.op == TOKEN_STAR ? value_of(w, e->as.unary.operand)
                                            : other_place();
    default:
        return other_place();
    }
}

/* The depth of the shallowest block of the holders to, or -1 where one of
   them may lie outside every local. DESIGN: a value of the statement keeps no
   record, so nothing would tell what a store puts into it. A name of an
   `if let` or a `for` reads it again, `h.p = &x; return h.p;`. It therefore
   takes no reference to a local, as a value that a call gives a pointer to
   takes none. */
static int holder_depth(const struct escape_walk *w, struct origin to)
{
    int depth = -1;
    size_t i;

    if (to.elsewhere || to.many) {
        return -1;
    }
    for (i = 0; i < to.count; i++) {
        int d = reach_depth(w, &to.reach[i]);
        if (to.reach[i].value != NULL || behind(to.reach[i].boxes) != 0) {
            return -1;
        }
        depth = i == 0 || d < depth ? d : depth;
    }
    return depth;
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

/* Join o into the part key of the record at index at, or into the whole of
   it where key is NULL. A store into a part the record does not follow
   leaves it with no parts it follows. */
static void join_store(struct escape_walk *w, size_t at,
                       const struct part_key *key, struct origin o)
{
    struct escape_local *r = &w->locals[at];
    const struct escape_part *part;

    if (says_nothing(o)) {
        return;
    }
    r->value = join(w, r->value, key != NULL ? wrapped(w, o) : o);
    if (!r->parted) {
        return;
    }
    if (key == NULL) {
        forget_parts(r);
        return;
    }
    part = find_part(r, key);
    set_part(r, key, join(w, part != NULL ? part->value : no_origin, o));
}

/* Add the store of o to list. A list that grows asks for another pass. */
static void add_late(struct escape_walk *w, struct store_list *list, size_t at,
                     const struct part_key *key, struct origin o)
{
    struct late_store *s = NULL;
    struct origin all;
    struct reach *kept;
    size_t i;

    for (i = 0; s == NULL && i < list->count; i++) {
        struct late_store *it = &list->items[i];
        if (it->at == at && it->whole == (key == NULL) &&
            (key == NULL || same_key(&it->key, key))) {
            s = it;
        }
    }
    if (s == NULL) {
        if (says_nothing(o)) {
            return;
        }
        list->items = alloc_grow(list->items, &list->capacity, list->count,
                                 sizeof *list->items);
        s = &list->items[list->count++];
        memset(s, 0, sizeof *s);
        s->at = at;
        s->whole = key == NULL;
        if (key != NULL) {
            s->key = *key;
        }
    }
    all = join(w, s->value, o);
    if (all.lent == s->value.lent && all.locked == s->value.locked &&
        all.made == s->value.made &&
        all.elsewhere == s->value.elsewhere &&
        all.many == s->value.many &&
        (all.reach == s->value.reach ||
         (all.many && all.reach[0].local == s->value.reach[0].local &&
          all.reach[0].value == s->value.reach[0].value &&
          all.reach[0].boxes == s->value.reach[0].boxes))) {
        return;
    }
    kept = arena_alloc(w->kept, all.count * sizeof *kept);
    if (all.count > 0) {
        memcpy(kept, all.reach, all.count * sizeof *kept);
    }
    all.reach = kept;
    s->value = all;
    w->changed = true;
}

/* Give each local of list what its late stores gave. */
static void take_late(struct escape_walk *w, const struct store_list *list)
{
    size_t i;

    for (i = 0; i < list->count; i++) {
        const struct late_store *s = &list->items[i];
        join_store(w, s->at, s->whole ? NULL : &s->key, s->value);
    }
}

/* The local at index at has its first value. One that a statement may read
   before a `=` stands has what every `=` gives it as well. */
static void settle(struct escape_walk *w, size_t at)
{
    if (w->locals[at].loose && at < w->loose_count) {
        take_late(w, &w->loose[at]);
    }
}

/* Join o into the record at index at, as join_store does, and note the
   store where a statement before it may see it: in the next turn of a loop
   that the local is declared outside of, and by is_loose. */
static void store_late(struct escape_walk *w, size_t at,
                       const struct part_key *key, struct origin o)
{
    const struct escape_local *r = &w->locals[at];

    if (w->looped > r->loops) {
        add_late(w, &w->loops[w->around[r->loops]], at, key, o);
    }
    if (r->loose) {
        while (w->loose_count <= at) {
            w->loose = alloc_grow(w->loose, &w->loose_capacity,
                                  w->loose_count, sizeof *w->loose);
            memset(&w->loose[w->loose_count++], 0, sizeof *w->loose);
        }
        add_late(w, &w->loose[at], at, key, o);
    }
    join_store(w, at, key, o);
}

/* A store of a value of origin o into target, a place inside the local at
   index at. A store into a part the record follows gives that part the
   origin, or the join of the two for a place inside the part and for a `=`
   that may not run. */
static void store_into_part(struct escape_walk *w, size_t at,
                            const struct expr *target, struct origin o)
{
    struct escape_local *held = &w->locals[at];
    struct part_key key;
    bool exact;

    if (store_part(w, target, &key, &exact) != held) {
        store_late(w, at, NULL, wrapped(w, o));
        return;
    }
    if (exact && held->depth == w->depth && !held->loose && held->parted) {
        held->value = join(w, held->value, wrapped(w, o));
        set_part(held, &key, o);
        return;
    }
    store_late(w, at, &key, o);
}

/* DESIGN: an `own` field takes a value as a `keep` parameter does, by `=`
   and in a literal. The teardown of the object deletes the value, so a
   local reference is refused there whatever outlives what. */
bool sema_is_own_place(const struct expr *target)
{
    return target->kind == EXPR_FIELD &&
           is_own_field(sema_struct_of(target->as.field.base->type),
                        &target->as.field.name);
}

/* o without the reads of the `own` place that target names, or those reads
   alone where taken is true. loops is that of the place that holds o. */
static struct origin without_field(const struct escape_walk *w,
                                   struct origin o, const struct expr *target,
                                   bool taken, int loops)
{
    struct reach *list;
    size_t count = 0;
    size_t i;

    if (o.count == 0) {
        return o;
    }
    list = arena_alloc(w->pass, o.count * sizeof *list);
    for (i = 0; i < o.count; i++) {
        const struct reach *r = &o.reach[i];
        if (is_taken_by(w, r, target, loops) == taken) {
            list[count++] = *r;
        }
    }
    o.reach = list;
    o.count = count;
    return o;
}

/* Note that the local at index at, or its part key, loses the reaches of o
   until the block walked now ends. */
static void note_taken(struct escape_walk *w, size_t at,
                       const struct part_key *key, struct origin o)
{
    struct taken *t;
    struct reach *list;
    size_t count = 0;
    size_t i;

    if (w->locals[at].depth >= w->depth) {
        return;
    }
    /* No path around the block has a local of the block. Of a near value the
       path is unsure from here on. */
    list = arena_alloc(w->pass, (o.count + 1) * sizeof *list);
    for (i = 0; i < o.count; i++) {
        if (!o.reach[i].near && depth_of(w, o.reach[i].local) < w->depth) {
            list[count++] = o.reach[i];
        }
    }
    o.reach = list;
    o.count = count;
    if (count == 0) {
        return;
    }
    w->taken = alloc_grow(w->taken, &w->taken_capacity, w->taken_count,
                          sizeof *w->taken);
    t = &w->taken[w->taken_count++];
    memset(t, 0, sizeof *t);
    t->at = at;
    t->whole = key == NULL;
    if (key != NULL) {
        t->key = *key;
    }
    t->value = o;
    t->value.lent = 0;
    t->value.elsewhere = false;
}

/* Give the locals back what the `=` of a block took from them, down to the
   first count notes. A path around that block did not run the `=`. */
static void give_back(struct escape_walk *w, size_t count)
{
    while (w->taken_count > count) {
        const struct taken *t = &w->taken[--w->taken_count];
        join_store(w, t->at, t->whole ? NULL : &t->key, t->value);
    }
}

/* The `=` to target gives an `own` field another value. DESIGN: `=` frees
   nothing, by `M-9`, so what a statement before it read out of the field
   belongs to the program from there on. The reference to the object leaves
   every local that holds one, to the end of the block of the `=`. A `defer`
   runs later than it stands, so its `=` takes nothing. */
static void take_out(struct escape_walk *w, const struct expr *target)
{
    size_t i;
    size_t j;

    if (w->deferring > 0) {
        return;
    }
    for (i = 0; i < w->count; i++) {
        struct escape_local *r = &w->locals[i];
        struct origin gone = without_field(w, r->value, target, true, r->loops);
        if (gone.count == 0) {
            continue;
        }
        if (!r->parted) {
            note_taken(w, i, NULL, gone);
        }
        r->value = without_field(w, r->value, target, false, r->loops);
        for (j = 0; r->parted && j < r->part_count; j++) {
            struct escape_part *part = &r->parts[j];
            note_taken(w, i, &part->key,
                       without_field(w, part->value, target, true, r->loops));
            part->value = without_field(w, part->value, target, false,
                                        r->loops);
        }
        settle(w, i);
    }
}

/* The near reaches of o alone. */
static struct origin near_only(const struct escape_walk *w, struct origin o)
{
    struct reach *list = arena_alloc(w->pass, (o.count + 1) * sizeof *list);
    struct origin out = no_origin;
    size_t i;

    for (i = 0; i < o.count && !o.many; i++) {
        if (o.reach[i].near) {
            list[out.count++] = o.reach[i];
        }
    }
    out.reach = list;
    return out;
}

/* Join the near reaches of o into the local at index at and note those that it
   did not have. The order of what a `defer` or a function literal gives is
   unknown, so a local of one gets none. */
static void note_given(struct escape_walk *w, size_t at, struct origin o)
{
    const struct escape_local *r = &w->locals[at];
    size_t i;

    o = near_only(w, o);
    for (i = 0; i < o.count && !r->loose; i++) {
        struct origin one = reach_one(w, o.reach[i]);
        size_t j = 0;
        while (j < r->value.count &&
               !is_same_reach(w, &r->value.reach[j], &o.reach[i])) {
            j++;
        }
        if (j < r->value.count) {
            continue;
        }
        w->given = alloc_grow(w->given, &w->given_capacity, w->given_count,
                              sizeof *w->given);
        w->given[w->given_count++] =
            (struct given){.at = at, .leaves = false, .value = one};
        join_store(w, at, NULL, one);
    }
}

/* How a branch ends. */
enum branch_end { ENDS_ON, ENDS_TURN, ENDS_FUNCTION };

static enum branch_end branch_end(const struct stmt *s)
{
    while (s != NULL && s->kind == STMT_BLOCK) {
        const struct block *b = s->as.block;
        s = b->count > 0 ? b->stmts[b->count - 1] : NULL;
    }
    if (s == NULL) {
        return ENDS_ON;
    }
    if (s->kind == STMT_BREAK || s->kind == STMT_CONTINUE) {
        return ENDS_TURN;
    }
    return s->kind == STMT_RETURN || s->kind == STMT_FAIL ||
                   (s->kind == STMT_EXPR && sema_ends_path(s, NULL))
               ? ENDS_FUNCTION
               : ENDS_ON;
}

/* A branch has ended, whose notes start at the first count. DESIGN: a branch
   beside it did not run it, so each local loses what the branch gave until
   join_branches. What a `return` follows is gone for good, and what a `break`
   or a `continue` follows counts from the end of the loop, see leave_loop. */
static void close_branch(struct escape_walk *w, size_t count,
                         enum branch_end end)
{
    size_t i;
    size_t j;

    for (i = count; i < w->given_count; i++) {
        struct given *g = &w->given[i];
        struct escape_local *r = &w->locals[g->at];
        struct reach *list =
            arena_alloc(w->pass, (r->value.count + 1) * sizeof *list);
        size_t kept = 0;
        for (j = 0; j < r->value.count; j++) {
            if (!is_same_reach(w, &r->value.reach[j], g->value.reach)) {
                list[kept++] = r->value.reach[j];
            }
        }
        r->value.reach = list;
        r->value.count = kept;
        g->leaves = g->leaves || end == ENDS_TURN;
    }
    for (i = j = count; end == ENDS_FUNCTION && i < w->given_count; i++) {
        if (w->given[i].leaves) {
            w->given[j++] = w->given[i];
        }
    }
    w->given_count = end == ENDS_FUNCTION ? j : w->given_count;
}

/* The branches whose notes start at the first count have joined. A caller of
   walk_block with a block deeper than its own calls this after it, or after
   the last of several that exclude each other. */
static void join_branches(struct escape_walk *w, size_t count)
{
    size_t i;

    for (i = count; i < w->given_count; i++) {
        if (!w->given[i].leaves) {
            join_store(w, w->given[i].at, NULL, w->given[i].value);
        }
    }
}

/* Whether forget_near takes the reach r. */
static bool is_forgotten(const struct escape_walk *w, const struct reach *r,
                         size_t of, struct origin except)
{
    size_t i;

    if (!r->near || (of != 0 && r->local != of)) {
        return false;
    }
    for (i = 0; i < except.count; i++) {
        if (is_same_reach(w, r, &except.reach[i])) {
            return false;
        }
    }
    return true;
}

/* Take the near reaches to the local of, or to any where of is 0, from the local
   only, and drop their notes. Both are an index plus 1. except is what a call was
   given: `alive(x)` does not end `x`. only is 0 for every local. DESIGN: a call
   that gets a way to an object may empty its places, and an `=` in another
   block may stand on another path. The check is silent then. */
static void forget_near(struct escape_walk *w, size_t only, size_t of,
                        struct origin except)
{
    size_t i;
    size_t j;
    size_t k;
    size_t kept = 0;

    for (i = 0; i < w->count; i++) {
        struct escape_local *r = &w->locals[i];
        for (j = 0; (only == 0 || only == i + 1) &&
                    j <= (r->parted ? r->part_count : 0);
             j++) {
            struct origin *o = j == 0 ? &r->value : &r->parts[j - 1].value;
            struct reach *list;
            size_t count = 0;
            for (k = 0; k < o->count &&
                        !is_forgotten(w, &o->reach[k], of, except); k++) {
            }
            if (o->many || k == o->count) {
                /* A call asks this of every local, so the list of one that
                   keeps its reaches is not written again. */
                continue;
            }
            list = arena_alloc(w->pass, o->count * sizeof *list);
            for (k = 0; k < o->count; k++) {
                if (!is_forgotten(w, &o->reach[k], of, except)) {
                    list[count++] = o->reach[k];
                }
            }
            o->reach = list;
            o->count = count;
        }
    }
    for (i = 0; i < w->given_count; i++) {
        const struct given *g = &w->given[i];
        if ((only != 0 && only != g->at + 1) ||
            !is_forgotten(w, g->value.reach, of, except)) {
            w->given[kept++] = *g;
        }
    }
    w->given_count = kept;
}

/* The local whose own memory the place e lies in, or NULL. */
static const struct escape_local *place_local(const struct escape_walk *w,
                                              const struct expr *e)
{
    while (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX) {
        e = e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
        if (is_view(e->type)) {
            return NULL;
        }
    }
    return e->kind == EXPR_NAME ? find(w, e->symbol) : NULL;
}

/* Whether a local or a note has a near reach. */
static bool any_near(const struct escape_walk *w)
{
    size_t i;
    size_t j;
    size_t k;

    for (i = 0; i < w->count; i++) {
        const struct escape_local *r = &w->locals[i];
        for (j = 0; j <= (r->parted ? r->part_count : 0); j++) {
            const struct origin *o =
                j == 0 ? &r->value : &r->parts[j - 1].value;
            for (k = 0; k < o->count; k++) {
                if (o->reach[k].near) {
                    return true;
                }
            }
        }
    }
    return w->given_count > 0;
}

/* The call e may empty the places of each local that it gets a way to. DESIGN:
   forget_near takes near reaches alone, and few functions have one. A function
   of many locals and calls would ask for the way to each local at each call. */
static void forget_reached(struct escape_walk *w, const struct expr *e)
{
    size_t i;
    size_t j;

    if (!any_near(w)) {
        return;
    }
    for (i = 0; i < w->count; i++) {
        if (w->locals[i].symbol != NULL && has_way(w, &w->locals[i])) {
            forget_near(w, 0, i + 1, no_origin);
        }
    }
    for (i = 0; i < e->as.call.arg_count; i++) {
        struct origin o = value_of(w, e->as.call.args[i]);
        for (j = 0; j < o.count; j++) {
            if (o.reach[j].value == NULL) {
                forget_near(w, 0, o.reach[j].local,
                            o.reach[j].own ? o : no_origin);
            }
        }
    }
}

/* A handler and a statement that leaves the block. */
static bool leaves_expr(void *data, const struct expr *e)
{
    bool *leaves = data;

    if (e->kind == EXPR_CALL && e->as.call.handler.kind != HANDLE_NONE) {
        *leaves = true;
    }
    return e->kind != EXPR_FN;
}

/* Whether s runs from its start to its end and on to the statement after it.
   Only the plain statements count, and between two others is true for one that
   gives no local a pointer. */
static bool runs_on(const struct stmt *s, bool between)
{
    bool leaves = false;
    struct ast_visitor v = {leaves_expr, NULL, NULL, NULL};

    if (s->kind != STMT_EXPR && s->kind != STMT_ASSIGN &&
        s->kind != STMT_CONST &&
        !(s->kind == STMT_LET && s->as.let.otherwise == NULL)) {
        return false;
    }
    if (between && s->kind != STMT_EXPR &&
        (s->kind != STMT_ASSIGN ||
         sema_holds_pointer(s->as.assign.target->type))) {
        return false;
    }
    v.data = &leaves;
    ast_walk_stmt(&v, s);
    return !leaves;
}

/* The reference to its object that a value has once it stands in the place
   target, an `own` field or an element of an `own` slice. */
static struct origin owner_at(const struct escape_walk *w,
                              const struct expr *target)
{
    if (sema_is_own_place(target)) {
        return owner_of(w, target);
    }
    return target->kind == EXPR_INDEX && is_view(target->as.index.base->type)
               ? owned_element(w, value_of(w, target->as.index.base),
                               target->type, target)
               : no_origin;
}

/* Whether the `=` s gives an `own` place a value that is no read of that
   place. `h.s = h.s;` leaves the value with its object. */
static bool gives_another(const struct escape_walk *w, const struct stmt *s)
{
    struct origin o;
    size_t i;

    if (s->kind != STMT_ASSIGN || s->as.assign.op != TOKEN_ASSIGN ||
        (!sema_is_own_place(s->as.assign.target) &&
         owner_at(w, s->as.assign.target).count == 0)) {
        return false;
    }
    /* `g.first = h.next;` with `h` of `g.first` gives another value. */
    o = value_of(w, s->as.assign.value);
    for (i = 0; i < o.count; i++) {
        if (o.reach[i].own &&
            same_path(w, o.reach[i].made, s->as.assign.target)) {
            return false;
        }
    }
    return true;
}

/* o, the origin of a value that the statement walked now stores, without the
   reads of an `own` field that a later statement of the block gives another
   value on every path: `l.push(h.next); h.next = none;`. */
static struct origin taken_later(const struct escape_walk *w, struct origin o)
{
    const struct block *b = w->block;
    size_t i;

    for (i = 0; i < o.count && !o.reach[i].own; i++) {
    }
    if (i == o.count || b == NULL || w->deferring > 0 ||
        !runs_on(b->stmts[w->stmt], false)) {
        return o;
    }
    for (i = w->stmt + 1; i < b->count && runs_on(b->stmts[i], false); i++) {
        if (gives_another(w, b->stmts[i])) {
            o = without_field(w, o, b->stmts[i]->as.assign.target, false,
                              w->looped);
        }
        if (!runs_on(b->stmts[i], true)) {
            break;
        }
    }
    return o;
}

/* Whether the place e, a field or an element, surely lies outside the block at
   depth: in a module variable, in a local of a block around it, or behind a
   parameter. A pointer in a local, and what a call gives, may lead anywhere,
   and so may a local that a function literal names. */
static bool lies_outside(const struct escape_walk *w, const struct expr *e,
                         int depth)
{
    const struct escape_local *r;
    bool behind_view = false;

    e = under_casts(e);
    while (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX ||
           e->kind == EXPR_UNARY) {
        bool given = e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_AMP;
        e = under_casts(e->kind == EXPR_FIELD   ? e->as.field.base
                        : e->kind == EXPR_INDEX ? e->as.index.base
                                                : e->as.unary.operand);
        behind_view = !given && (behind_view || is_view(e->type));
    }
    if (e->kind != EXPR_NAME || e->symbol == NULL || e->symbol->captured) {
        return false;
    }
    if (e->symbol->kind == SYMBOL_GLOBAL) {
        return true;
    }
    r = find(w, e->symbol);
    behind_view = behind_view || is_view(under_none(e->type));
    return r != NULL && (r->symbol->kind == SYMBOL_PARAM
                             ? behind_view
                             : !behind_view && r->depth < depth);
}

/* Whether a function literal or the value of a local leads to the local r, so
   a call or a `defer` that does not name r may change it. */
static bool has_way(const struct escape_walk *w, const struct escape_local *r)
{
    size_t at = index_of(w, r);
    size_t i;
    size_t j;

    for (i = 0; i < w->count; i++) {
        const struct origin *o = &w->locals[i].value;
        for (j = 0; j < o->count; j++) {
            if (o->reach[j].address && o->reach[j].local == at) {
                return true;
            }
        }
    }
    return r->symbol->captured;
}

/* What frees_later looks for in the statements that run later. */
struct later_use {
    const struct escape_walk *w;
    size_t owner;                   /* the index of the owner plus 1 */
    const struct reach *stored;     /* the near reach, or NULL */
    bool way;                       /* has_way of the owner */
    bool calls;                     /* inside a call */
    bool found;
};

/* Whether the argument or the name e gives a call a way to the owner. A name
   that is declared after the store may be one. DESIGN: an element of a local
   object knows no way to its object, `log(x)`, and a value behind another `own`
   field may, by a pointer back. */
static bool gives_way(const struct later_use *u, const struct expr *e)
{
    struct origin o;
    size_t i;

    if (e->kind != EXPR_NAME || e->symbol == NULL ||
        e->symbol->kind != SYMBOL_LOCAL) {
        return false;
    }
    if (find(u->w, e->symbol) == NULL) {
        return sema_holds_pointer(e->type);
    }
    if (e->symbol == u->w->locals[u->owner - 1].symbol) {
        return true;
    }
    o = value_of(u->w, e);
    for (i = 0; i < o.count; i++) {
        if (o.reach[i].value == NULL && o.reach[i].local == u->owner &&
            !(u->stored != NULL && u->stored->made == u->stored->first &&
              is_same_reach(u->w, &o.reach[i], u->stored))) {
            return true;
        }
    }
    return false;
}

static bool visit_later(void *data, const struct expr *e)
{
    struct later_use *u = data;

    if (e == u->w->calling) {
        return false;
    }
    if (e->kind == EXPR_CALL && !u->calls) {
        struct later_use inner = *u;
        struct ast_visitor v = {visit_later, NULL, NULL, NULL};
        size_t i;
        inner.calls = true;
        v.data = &inner;
        ast_walk_expr(&v, e->as.call.callee);
        for (i = 0; i < e->as.call.arg_count; i++) {
            ast_walk_expr(&v, e->as.call.args[i]);
        }
        u->found = u->found || u->way || inner.found;
        return !u->found;
    }
    u->found = u->found || (u->calls && gives_way(u, e));
    return !u->found;
}

static bool visit_later_stmt(void *data, const struct stmt *s)
{
    struct later_use *u = data;

    if (s->kind == STMT_ASSIGN) {
        const struct expr *to = s->as.assign.target;
        u->found = u->found || sema_is_own_place(to) ||
                   (to->kind == EXPR_INDEX && is_view(under_none(to->type)));
    }
    return !u->found;
}

/* Whether a statement that may run after this one, up to the end of the block
   of the local at index owner minus 1, may empty an `own` place of it: an `=`
   to such a place, or a call with a way to the local. A `defer` before this
   statement counts, and so does all of a loop around it. stored is the near
   reach that has gone elsewhere, or NULL. */
static bool frees_later(const struct escape_walk *w, size_t owner,
                        const struct reach *stored)
{
    struct later_use u = {.w = w, .owner = owner, .stored = stored,
                          .way = has_way(w, &w->locals[owner - 1])};
    struct ast_visitor v = {visit_later, visit_later_stmt, NULL, NULL};
    const struct frame *f;
    size_t i;

    v.data = &u;
    for (f = w->frame_now;
         f != NULL && !u.found && f->depth >= w->locals[owner - 1].depth;
         f = f->up) {
        const struct stmt *now = f->block->stmts[f->stmt];
        for (i = 0; i < f->block->count && !u.found; i++) {
            if (i > f->stmt ||
                (i < f->stmt && f->block->stmts[i]->kind == STMT_DEFER)) {
                ast_walk_stmt(&v, f->block->stmts[i]);
            }
        }
        if (now->kind == STMT_WHILE) {
            ast_walk_expr(&v, now->as.loop.cond);
            ast_walk_block(&v, now->as.loop.body);
        } else if (now->kind == STMT_FOR) {
            ast_walk_block(&v, now->as.for_loop.body);
        }
    }
    return u.found;
}

/* o without the near reaches that a later statement may free. */
static struct origin without_freed(const struct escape_walk *w,
                                   struct origin o)
{
    struct reach *list = arena_alloc(w->pass, (o.count + 1) * sizeof *list);
    size_t count = 0;
    size_t i;

    for (i = 0; i < o.count; i++) {
        if (!o.reach[i].near ||
            !frees_later(w, o.reach[i].local, &o.reach[i])) {
            list[count++] = o.reach[i];
        }
    }
    if (!o.many) {
        o.reach = list;
        o.count = count;
    }
    return o;
}

/* o as the place target may take it. DESIGN: a near value is a pointer to an
   object of `alloc`, and a program may share it with what lies beside its
   owner: `for x in g.items { g.all.push(x); }`. So a near reach counts in a
   store to a place of lies_outside alone, where no later statement may free it.
   A refusal of a correct program costs more than a hole that
   docs/v2-decisions.md names. */
static struct origin without_near_in(const struct escape_walk *w,
                                     struct origin o,
                                     const struct expr *target)
{
    const struct reach *r = deepest(w, o);

    return target == NULL || r == NULL ||
                   !lies_outside(w, target, reach_depth(w, r))
               ? without_near(w, o)
               : without_freed(w, o);
}

/* Refuse value where its place stores it for good: a local reference, or a
   value derived from a parameter without `keep`. by is the function whose
   `keep` parameter takes it, or NULL for an `own` field. target is that field
   for a `=`, which may give the field what it holds, `h.s = h.s;`, and NULL
   elsewhere. into is the place that takes a near value, or NULL where nothing
   shows it. True where it is refused. */
static bool refuse_kept(struct escape_walk *w, const struct expr *value,
                        const struct symbol *by, const struct expr *target,
                        const struct expr *into)
{
    struct origin o = taken_later(w, value_of(w, value));
    const struct reach *held;

    if (target != NULL) {
        o = without_field(w, o, target, false, w->looped);
    }
    o = without_near_in(w, o, into);
    held = deepest(w, o);
    if (held != NULL) {
        refuse_local(w, value, held, false, by != NULL);
    } else if (o.lent > 0) {
        refuse_lent(w, value->pos, o, by);
    }
    return held != NULL || o.lent > 0;
}

/* Whether what a part of the value of the parameter by goes into stays behind
   its lock: the value itself, a part of it, or locals of the function that
   `with` runs, which end before the lock does. */
static bool stays_locked(const struct escape_walk *w, struct origin into,
                         size_t by)
{
    return holder_depth(w, into) >= depth_of(w, by) ||
           (into.count == 0 && !into.many && locked_by(w, into) == by);
}

/* What a statement does first with a place, or that it does nothing. */
enum place_use { USE_NONE, USE_READ, USE_CHANGE };

/* A place of a local: the name of the local and the fields and elements after
   it, without the `super` of a base. DESIGN: the free functions of a module are
   checked before the functions of its classes, so the body of a `destruct` may
   not have its symbols and types yet. The name is compared by its symbol where
   both sides have one, and by its text elsewhere. */
struct spot {
    const struct name *root;
    const struct symbol *symbol;
    const struct expr *const *steps;
    size_t count;
    const struct type *type;        /* that of the place */
};

/* A search for the first use of a place in the order of the text. */
struct spot_search {
    const struct escape_walk *w;
    struct spot spot;
    const struct stmt *store;       /* a statement that does not count */
    bool given;                     /* a function that gets it may read it */
    bool filled;                    /* a slice that surely has an element */
    const struct type *object;      /* the class of what the store gave the
                                       address of, or NULL */
    bool changes;                   /* a change counts alone */
    bool ends;                      /* the statements run at the end of the
                                       block, and a way out ends the search */
    enum place_use use;
};

/* How an expression stands to a place. */
enum spot_match {
    SPOT_NOT,                       /* no part of the local */
    SPOT_ASIDE,                     /* another part of the local */
    SPOT_AROUND,                    /* the local or a part that holds it */
    SPOT_SAME,
    SPOT_MAYBE,                     /* one of them, at an unknown index */
    SPOT_BEHIND                     /* something read through the place */
};

static bool is_step(const struct expr *e)
{
    return (e->kind == EXPR_FIELD &&
            !sema_name_is(&e->as.field.name, "super")) ||
           e->kind == EXPR_INDEX;
}

static const struct expr *step_base(const struct expr *e)
{
    return e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
}

/* The name that the fields and elements of e follow, or NULL. */
static const struct expr *step_root(const struct expr *e, size_t *count)
{
    *count = 0;
    while (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX) {
        *count += is_step(e) ? 1 : 0;
        e = step_base(e);
    }
    return e->kind == EXPR_NAME ? e : NULL;
}

static bool names_spot(const struct spot *s, const struct name *name,
                       const struct symbol *symbol)
{
    return s->symbol != NULL && symbol != NULL
               ? s->symbol == symbol
               : types_same_name(s->root, name);
}

static enum spot_match match_spot(const struct spot_search *u,
                                  const struct expr *e)
{
    const struct spot *s = &u->spot;
    enum spot_match match;
    size_t count;
    const struct expr *root = step_root(e, &count);

    if (root == NULL || !names_spot(s, &root->as.name, root->symbol)) {
        return SPOT_NOT;
    }
    match = count < s->count    ? SPOT_AROUND
            : count > s->count ? SPOT_BEHIND
                               : SPOT_SAME;
    if (match == SPOT_SAME && e != root && !is_step(e)) {
        /* `k.super` lies in the object that k points at. */
        match = SPOT_BEHIND;
    }
    for (; e != root; e = step_base(e)) {
        const struct expr *step;
        if (!is_step(e)) {
            continue;
        }
        count--;
        if (count >= s->count) {
            continue;
        }
        step = s->steps[count];
        if (e->kind != step->kind ||
            (e->kind == EXPR_FIELD &&
             !types_same_name(&e->as.field.name, &step->as.field.name))) {
            return SPOT_ASIDE;
        }
        if (e->kind == EXPR_INDEX) {
            const struct expr *x = e->as.index.index;
            const struct expr *y = step->as.index.index;
            if (x->kind == EXPR_INT && y->kind == EXPR_INT) {
                if (x->as.integer != y->as.integer) {
                    return SPOT_ASIDE;
                }
            } else if (match != SPOT_AROUND &&
                       (x->type == NULL || !same_index(u->w, e, step))) {
                match = SPOT_MAYBE;
            }
        }
    }
    return match;
}

static void use_spot(struct spot_search *u, enum place_use use)
{
    if (u->use == USE_NONE && (use == USE_CHANGE || !u->changes)) {
        u->use = use;
    }
}

static bool visit_use(void *data, const struct expr *e);
static bool visit_use_stmt(void *data, const struct stmt *s);
static bool visit_use_block(void *data, const struct block *b);

static struct ast_visitor use_visitor(struct spot_search *u)
{
    struct ast_visitor v = {visit_use, visit_use_stmt, u, visit_use_block};

    return v;
}

static enum place_use use_of_stmt(const struct spot_search *u,
                                  const struct stmt *s)
{
    struct spot_search one = *u;
    struct ast_visitor v = use_visitor(&one);

    one.use = USE_NONE;
    ast_walk_stmt(&v, s);
    return one.use;
}

/* Whether a value of type t is a slice or a `str`, whose length lies in it. */
static bool has_length(const struct type *t)
{
    t = under_none(t);
    return t != NULL && (t->kind == TYPE_STR || t->kind == TYPE_SLICE);
}

/* The field, the element or the object that e reads behind the place that its
   base names. A `.len` of a slice or a `str` reads the place alone. */
static void use_step(struct spot_search *u, const struct expr *base,
                     bool field)
{
    if (match_spot(u, base) == SPOT_SAME &&
        !(field && has_length(u->spot.type))) {
        use_spot(u, USE_READ);
    }
}

/* Look in the block b, which may not run. DESIGN: a program may keep a flag
   that tells whether the place still holds, `if self.open { }`, and the check
   does not follow it. So a read in b counts for nothing. A change or a way out in it
   ends the search, since what follows may not run with the reference. */
static void use_unsure(struct spot_search *u, const struct block *b)
{
    struct ast_visitor v = use_visitor(u);
    bool changes = u->changes;

    u->changes = true;
    ast_walk_block(&v, b);
    u->changes = changes;
}

static void use_unsure_stmt(struct spot_search *u, struct stmt *s)
{
    struct block one = {0};

    if (s != NULL) {
        one.stmts = &s;
        one.count = 1;
        use_unsure(u, &one);
    }
}

/* Whether e compares the place with `none` by op. */
static bool compares_with_none(const struct spot_search *u,
                               const struct expr *e, enum token_kind op)
{
    const struct expr *left;
    const struct expr *right;

    if (e->kind != EXPR_BINARY || e->as.binary.op != op) {
        return false;
    }
    left = e->as.binary.left;
    right = e->as.binary.right;
    return (left->kind == EXPR_NONE && match_spot(u, right) == SPOT_SAME) ||
           (right->kind == EXPR_NONE && match_spot(u, left) == SPOT_SAME);
}

/* What a call does with the base of its callee, `h.close()` or `h.m.show()`.
   DESIGN: one that gets the local may give the place another value, and its body
   is not read. */
static void use_callee(struct spot_search *u, const struct expr *callee)
{
    const struct expr *base = callee->as.field.base;
    const struct type *t = under_none(u->spot.type);
    enum spot_match match = match_spot(u, base);

    if (match == SPOT_AROUND) {
        use_spot(u, USE_CHANGE);
    } else if (match == SPOT_SAME) {
        const struct type *of = t != NULL && t->kind == TYPE_POINTER
                                    ? t->element
                                    : NULL;
        bool field = of != NULL &&
                     (of->kind == TYPE_STRUCT || of->kind == TYPE_CLASS) &&
                     types_find_field(of, &callee->as.field.name) != NULL;
        if (field) {
            use_spot(u, USE_READ);
        }
    }
}

/* What the call e does with its argument at index i. DESIGN: a `defer` that hands
   the reference on reads it where the body of the function, which stands in this
   module, surely reads through that parameter. That body is matched by name, as
   a `destruct` is, since it may not be checked yet. What it hands on in turn is
   not followed. A call through a table is followed where the store gave the
   address of a local of that very class, whose function is known. */
static void use_argument(struct spot_search *u, const struct expr *e, size_t i)
{
    static const struct name self = {"self", 4};
    const struct expr *arg = under_casts(e->as.call.args[i]);
    const struct expr *at = arg;
    bool address = at->kind == EXPR_UNARY && at->as.unary.op == TOKEN_AMP;
    const struct symbol *sym = called(e);
    const struct item *it = sym != NULL ? sym->item : NULL;
    struct spot_search body = *u;
    struct ast_visitor v = use_visitor(&body);
    enum spot_match match;

    if (address) {
        at = at->as.unary.operand;
    }
    while (at->kind == EXPR_SLICE) {
        at = at->as.slice.base;
    }
    match = match_spot(u, at);
    if (!u->given || match != (address ? SPOT_BEHIND : SPOT_SAME) ||
        it == NULL || it->body == NULL ||
        (e->as.call.dispatch != NULL && e->as.call.dispatch != u->object) ||
        e->as.call.builds != NULL) {
        return;
    }
    if (it->has_self && i == 0) {
        body.spot.root = &self;
        body.spot.symbol = it->self;
    } else {
        const struct param *param;
        i -= it->has_self ? 1 : 0;
        if (i >= it->param_count) {
            return;
        }
        param = &it->params[i];
        body.spot.root = &param->name;
        body.spot.symbol = param->symbol;
    }
    body.spot.steps = NULL;
    body.spot.count = 0;
    body.spot.type = arg->type;
    body.given = false;
    ast_walk_block(&v, it->body);
    if (body.use == USE_READ) {
        use_spot(u, USE_READ);
    }
}

static void use_call(struct spot_search *u, const struct ast_visitor *v,
                     const struct expr *e)
{
    size_t i;
    const struct expr *callee = e->as.call.callee;

    if (callee->kind == EXPR_FIELD) {
        use_callee(u, callee);
        callee = callee->as.field.base;
    }
    ast_walk_expr(v, callee);
    for (i = 0; i < e->as.call.arg_count; i++) {
        use_argument(u, e, i);
        ast_walk_expr(v, e->as.call.args[i]);
    }
    if (e->as.call.handler.symbol == NULL && e->as.call.handler.body != NULL &&
        names_spot(&u->spot, &e->as.call.handler.name, NULL)) {
        use_spot(u, USE_CHANGE);
    }
    use_unsure(u, e->as.call.handler.body);
}

/* What `&e` does. The address of the place, or of what holds it, may give it
   another value. That of a part behind it reads nothing. */
static bool use_address(struct spot_search *u, const struct expr *e)
{
    enum spot_match match = match_spot(u, e);

    if (match == SPOT_AROUND || match == SPOT_SAME || match == SPOT_MAYBE) {
        use_spot(u, USE_CHANGE);
    }
    return match == SPOT_NOT;
}

static bool visit_use(void *data, const struct expr *e)
{
    struct spot_search *u = data;
    struct ast_visitor v = use_visitor(u);
    size_t i;

    if (u->use != USE_NONE) {
        return false;
    }
    switch (e->kind) {
    case EXPR_NAME:
        if (match_spot(u, e) == SPOT_AROUND) {
            use_spot(u, USE_CHANGE);
        }
        return false;
    case EXPR_FIELD:
    case EXPR_INDEX:
        use_step(u, step_base(e), e->kind == EXPR_FIELD);
        switch (match_spot(u, e)) {
        case SPOT_AROUND:
            use_spot(u, USE_CHANGE);
            return false;
        case SPOT_ASIDE:
        case SPOT_SAME:
        case SPOT_MAYBE:
            return false;
        case SPOT_NOT:
        case SPOT_BEHIND:
            return true;
        }
        return true;
    case EXPR_UNARY:
        if (e->as.unary.op == TOKEN_STAR) {
            use_step(u, under_casts(e->as.unary.operand), false);
        }
        return e->as.unary.op != TOKEN_AMP ||
               use_address(u, e->as.unary.operand);
    case EXPR_BINARY:
        if (u->ends && (e->as.binary.op == TOKEN_AND_AND ||
                        e->as.binary.op == TOKEN_OR_OR ||
                        e->as.binary.op == TOKEN_QUESTION_QUESTION) &&
            !compares_with_none(u, e->as.binary.left,
                                e->as.binary.op == TOKEN_AND_AND ? TOKEN_NE
                                                                 : TOKEN_EQ)) {
            bool changes = u->changes;
            ast_walk_expr(&v, e->as.binary.left);
            u->changes = true;
            ast_walk_expr(&v, e->as.binary.right);
            u->changes = changes;
            return false;
        }
        return true;
    case EXPR_CALL:
        use_call(u, &v, e);
        return false;
    case EXPR_FORMAT:
        for (i = 0; i < e->as.format.count; i++) {
            ast_walk_expr(&v, e->as.format.parts[i].value);
        }
        ast_walk_expr(&v, e->as.format.closure);
        ast_walk_expr(&v, e->as.format.text);
        return false;
    case EXPR_FN:
        /* A literal of the program runs where its caller says, and may do
           anything with a local that it names. */
        if (e->as.fn->is_format) {
            ast_walk_block(&v, e->as.fn->body);
        } else {
            struct spot_search whole = *u;
            struct ast_visitor any = use_visitor(&whole);
            whole.changes = true;
            whole.ends = false;
            ast_walk_block(&any, e->as.fn->body);
            u->use = whole.use;
        }
        return false;
    default:
        return true;
    }
}

/* Look in the statements of b from the one at index from for a use of what the
   name of a `let` or of an `if let` holds, which is the value of the place. */
static void use_alias(struct spot_search *u, const struct name *name,
                      const struct symbol *symbol, const struct block *b,
                      size_t from)
{
    struct spot_search alias = *u;
    struct ast_visitor v = use_visitor(&alias);
    size_t i;

    alias.spot.root = name;
    alias.spot.symbol = symbol;
    alias.spot.steps = NULL;
    alias.spot.count = 0;
    alias.use = USE_NONE;
    if (u->changes || u->use != USE_NONE) {
        return;
    }
    for (i = from; i < b->count; i++) {
        ast_walk_stmt(&v, b->stmts[i]);
    }
    if (alias.use == USE_READ) {
        use_spot(u, USE_READ);
    }
}

/* A name that s declares hides the local from here on, where the texts are
   compared. */
static bool hides_spot(const struct spot *s, const struct stmt *stmt)
{
    const struct binding *names = NULL;
    size_t count = 0;
    size_t i;

    if (stmt->kind == STMT_LET || stmt->kind == STMT_CONST) {
        names = stmt->as.let.names;
        count = stmt->as.let.name_count;
        if (count == 0) {
            return names_spot(s, &stmt->as.let.name, stmt->as.let.symbol);
        }
    } else if (stmt->kind == STMT_FOR) {
        names = stmt->as.for_loop.names;
        count = stmt->as.for_loop.name_count;
    }
    for (i = 0; i < count; i++) {
        if (names_spot(s, &names[i].name, names[i].symbol)) {
            return true;
        }
    }
    return false;
}

/* The branches of an `if` at the end of the block. DESIGN: the store gave the
   place a reference, so a comparison with `none` alone is certain. Every other
   condition leaves its branch and those after it unsure, one that asks for a
   length as well, since the program knows how long its slice is. */
static void use_if(struct spot_search *u, const struct stmt *s)
{
    struct ast_visitor v = use_visitor(u);
    bool sure = true;
    size_t i;

    for (i = 0; i < s->as.if_chain.count; i++) {
        const struct expr *cond = s->as.if_chain.branches[i].cond;
        const struct block *body = s->as.if_chain.branches[i].body;
        bool empty = compares_with_none(u, cond, TOKEN_EQ);
        ast_walk_expr(&v, cond);
        sure = sure &&
               (empty || compares_with_none(u, cond, TOKEN_NE));
        if (!sure) {
            use_unsure(u, body);
        } else if (!empty) {
            ast_walk_block(&v, body);
        }
        if (sure && compares_with_none(u, cond, TOKEN_NE)) {
            return;
        }
    }
    if (sure) {
        ast_walk_block(&v, s->as.if_chain.else_body);
    } else {
        use_unsure(u, s->as.if_chain.else_body);
    }
}

/* Look in s, which holds blocks that may not run, and return true, or return
   false for any other statement. */
static bool use_branches(struct spot_search *u, const struct stmt *s)
{
    struct ast_visitor v = use_visitor(u);
    const struct expr *value;
    size_t i;

    switch (s->kind) {
    case STMT_IF:
        use_if(u, s);
        return true;
    case STMT_LET:
        value = s->as.let.value;
        ast_walk_expr(&v, value);
        if (value != NULL && match_spot(u, under_casts(value)) != SPOT_SAME) {
            use_unsure(u, s->as.let.otherwise);
        }
        return true;
    case STMT_SWITCH:
        value = s->as.switch_stmt.value;
        ast_walk_expr(&v, value);
        if (s->as.switch_stmt.if_let &&
            match_spot(u, under_casts(value)) == SPOT_SAME) {
            ast_walk_stmt(&v, s->as.switch_stmt.arms[0].body);
            return true;
        }
        for (i = 0; i < s->as.switch_stmt.count; i++) {
            use_unsure_stmt(u, s->as.switch_stmt.arms[i].body);
        }
        use_unsure_stmt(u, s->as.switch_stmt.otherwise);
        return true;
    case STMT_WHILE:
        ast_walk_expr(&v, s->as.loop.cond);
        use_unsure(u, s->as.loop.body);
        return true;
    case STMT_FOR:
        ast_walk_expr(&v, s->as.for_loop.low);
        ast_walk_expr(&v, s->as.for_loop.high);
        ast_walk_expr(&v, s->as.for_loop.hooks.start != NULL
                              ? s->as.for_loop.hooks.start
                              : s->as.for_loop.over);
        use_unsure(u, s->as.for_loop.body);
        return true;
    case STMT_RETURN:
    case STMT_FAIL:
        use_spot(u, USE_CHANGE);
        return true;
    case STMT_EXPR:
        ast_walk_expr(&v, s->as.expr);
        if (sema_ends_path(s, NULL)) {
            use_spot(u, USE_CHANGE);
        }
        return true;
    default:
        return false;
    }
}

static bool visit_use_stmt(void *data, const struct stmt *s)
{
    struct spot_search *u = data;
    struct ast_visitor v = use_visitor(u);
    enum spot_match match;

    if (u->use != USE_NONE || s == u->store) {
        return false;
    }
    if (s->kind == STMT_ASSIGN) {
        ast_walk_expr(&v, s->as.assign.value);
        match = match_spot(u, s->as.assign.target);
        if (match == SPOT_AROUND || match == SPOT_SAME ||
            match == SPOT_MAYBE) {
            use_spot(u, USE_CHANGE);
        }
        ast_walk_expr(&v, s->as.assign.target);
        return false;
    }
    if (s->kind == STMT_FOR && s->as.for_loop.over != NULL && u->filled) {
        use_step(u, s->as.for_loop.over, false);
    }
    if (s->kind == STMT_SWITCH && s->as.switch_stmt.if_let) {
        const struct switch_arm *arm = &s->as.switch_stmt.arms[0];
        const struct stmt *body = arm->body;
        const struct expr *name = arm->values[0];
        if (match_spot(u, under_casts(s->as.switch_stmt.value)) == SPOT_SAME) {
            struct stmt *only = arm->body;
            struct block one = {0};
            one.stmts = &only;
            one.count = 1;
            use_alias(u, &name->as.name, name->symbol,
                      body->kind == STMT_BLOCK ? body->as.block : &one, 0);
        }
        if (u->spot.symbol == NULL &&
            types_same_name(u->spot.root, &name->as.name)) {
            use_spot(u, USE_CHANGE);
        }
    }
    if (hides_spot(&u->spot, s)) {
        use_spot(u, USE_CHANGE);
    }
    return u->use == USE_NONE && !(u->ends && use_branches(u, s));
}

/* A `defer` of b runs at its end, the last one first. */
static bool visit_use_block(void *data, const struct block *b)
{
    struct spot_search *u = data;
    struct ast_visitor v = use_visitor(u);
    size_t i;

    for (i = 0; i < b->count; i++) {
        const struct stmt *s = b->stmts[i];
        if (s->kind == STMT_DEFER) {
            continue;
        }
        if ((s->kind == STMT_LET || s->kind == STMT_CONST) &&
            s->as.let.name_count == 0 && s->as.let.value != NULL &&
            match_spot(u, under_casts(s->as.let.value)) == SPOT_SAME) {
            use_alias(u, &s->as.let.name, s->as.let.symbol, b, i + 1);
            if (b->if_let && u->ends) {
                /* `if let k = m { }`, whose `if` asks for k. */
                ast_walk_block(&v, b->stmts[1]->as.if_chain.branches[0].body);
                return false;
            }
        }
        ast_walk_stmt(&v, s);
    }
    for (i = b->count; i > 0; i--) {
        if (b->stmts[i - 1]->kind == STMT_DEFER) {
            ast_walk_stmt(&v, b->stmts[i - 1]->as.deferred);
        }
    }
    return false;
}

/* What the teardown of an object of the class t does first with the place that
   the steps of u lead to from it, by `M-7`: the `destruct`, the inline parts and
   then the base. DESIGN: a `destruct` of another module has no body here. It may
   empty the place before the next one reads it, so the search ends there. */
static enum place_use use_of_teardown(const struct spot_search *u,
                                      const struct type *t)
{
    static const struct name self = {"self", 4};
    const struct expr *step = u->spot.steps[0];
    size_t i;

    for (; t != NULL && t->kind == TYPE_CLASS && t->base != NULL;
         t = t->base) {
        for (i = 0; i < t->member_count; i++) {
            const struct item *m = t->members[i];
            struct spot_search body = *u;
            struct ast_visitor v = use_visitor(&body);
            if (!sema_name_is(&m->name, "destruct")) {
                continue;
            }
            if (m->body == NULL) {
                return USE_CHANGE;
            }
            body.spot.root = &self;
            body.spot.symbol = m->self;
            ast_walk_block(&v, m->body);
            if (body.use != USE_NONE) {
                return body.use;
            }
        }
        if (u->spot.count > 1 && step->kind == EXPR_FIELD &&
            step->type->kind == TYPE_CLASS &&
            types_find_field(t, &step->as.field.name) != NULL &&
            types_find_field(t->base, &step->as.field.name) == NULL) {
            struct spot_search part = *u;
            enum place_use use;
            part.spot.steps++;
            part.spot.count--;
            use = use_of_teardown(&part, step->type);
            if (use != USE_NONE) {
                return use;
            }
        }
    }
    return USE_NONE;
}

/* The index in b of the `let` that declares sym, or the count of b. */
static size_t declared_at(const struct block *b, const struct symbol *sym)
{
    size_t i;
    size_t j;

    for (i = 0; i < b->count; i++) {
        const struct stmt *s = b->stmts[i];
        if (s->kind != STMT_LET && s->kind != STMT_CONST) {
            continue;
        }
        if (s->as.let.symbol == sym) {
            return i;
        }
        for (j = 0; j < s->as.let.name_count; j++) {
            if (s->as.let.names[j].symbol == sym) {
                return i;
            }
        }
    }
    return b->count;
}

/* The first `return`, `fail` or `try` of a statement, which ends the blocks
   around it. word is NULL without one. */
struct way_out {
    const char *word;
    int line;
};

/* A search for the way out of a statement. same holds the names of a `let` that
   took the value of the place after the store. */
struct exit_search {
    const struct spot_search *u;
    struct way_out *out;
    struct ptr_set *same;
};

/* Whether e is the place or a name that took its value. */
static bool stands_for(const struct exit_search *x, const struct expr *e)
{
    e = under_casts(e);
    return match_spot(x->u, e) == SPOT_SAME ||
           (e->kind == EXPR_NAME && e->symbol != NULL &&
            ptr_set_has(x->same, e->symbol));
}

/* What a condition names. */
struct asked {
    const struct exit_search *x;
    bool place;
    bool other;
};

static bool visit_asked(void *data, const struct expr *e)
{
    struct asked *a = data;
    enum spot_match match = match_spot(a->x->u, e);

    if (match == SPOT_MAYBE || match == SPOT_BEHIND || stands_for(a->x, e)) {
        a->place = true;
        return false;
    }
    a->other = a->other || match != SPOT_NOT || e->kind == EXPR_NAME ||
               e->kind == EXPR_CALL;
    return !a->other;
}

/* Whether the condition e asks for the place and for nothing else. */
static bool asks_place(const struct exit_search *x, const struct expr *e)
{
    struct asked a = {x, false, false};
    struct ast_visitor v = {visit_asked, NULL, &a, NULL};

    ast_walk_expr(&v, e);
    return a.place && !a.other;
}

/* Whether e holds as long as the place holds the reference. */
static bool asks_held(const struct exit_search *x, const struct expr *e)
{
    return e->kind == EXPR_BINARY && e->as.binary.op == TOKEN_NE &&
           ((e->as.binary.right->kind == EXPR_NONE &&
             stands_for(x, e->as.binary.left)) ||
            (e->as.binary.left->kind == EXPR_NONE &&
             stands_for(x, e->as.binary.right)));
}

static bool leaves_early_expr(void *data, const struct expr *e)
{
    const struct exit_search *x = data;

    if (x->out->word == NULL && e->kind == EXPR_CALL &&
        e->as.call.handler.kind == HANDLE_TRY) {
        x->out->word = "try";
        x->out->line = e->as.call.handler.at.line;
    }
    return x->out->word == NULL;
}

/* DESIGN: a way out under a condition that asks for the place alone,
   `if h.m == none { return; }` or the `else` of `let k = h.m`, is taken where the
   place holds no reference, or where the program knows what it asks for. So it
   counts for nothing, but for the branch of `h.m != none`. */
static bool leaves_early_stmt(void *data, const struct stmt *s)
{
    const struct exit_search *x = data;
    struct ast_visitor v = {leaves_early_expr, leaves_early_stmt, data, NULL};
    size_t i;

    if (x->out->word != NULL) {
        return false;
    }
    switch (s->kind) {
    case STMT_RETURN:
    case STMT_FAIL:
        x->out->word = s->kind == STMT_RETURN ? "return" : "fail";
        x->out->line = s->pos.line;
        return false;
    case STMT_LET:
        if (s->as.let.value == NULL || !stands_for(x, s->as.let.value)) {
            return true;
        }
        if (s->as.let.symbol != NULL) {
            ptr_set_add(x->same, s->as.let.symbol);
        }
        return false;
    case STMT_IF:
        for (i = 0; i < s->as.if_chain.count; i++) {
            const struct expr *cond = s->as.if_chain.branches[i].cond;
            bool held = asks_held(x, cond);
            ast_walk_expr(&v, cond);
            if (held || !asks_place(x, cond)) {
                ast_walk_block(&v, s->as.if_chain.branches[i].body);
            }
            if (held) {
                return false;
            }
        }
        ast_walk_block(&v, s->as.if_chain.else_body);
        return false;
    case STMT_WHILE:
        return !asks_place(x, s->as.loop.cond);
    case STMT_SWITCH:
        return !asks_place(x, s->as.switch_stmt.value);
    default:
        return true;
    }
}

/* Write the first way out of s into out, unless one stands there. */
static void leaves_early(const struct spot_search *u, const struct stmt *s,
                         struct ptr_set *same, struct way_out *out)
{
    struct exit_search x = {u, out, same};
    struct ast_visitor v = {leaves_early_expr, leaves_early_stmt, &x, NULL};

    ast_walk_stmt(&v, s);
}

/* Whether the program ends in s or stays there, so no teardown runs. */
static bool never_ends(const struct spot_search *u, const struct stmt *s,
                       struct ptr_set *same)
{
    struct way_out out = {NULL, 0};

    if ((s->kind != STMT_EXPR && s->kind != STMT_WHILE) ||
        !sema_ends_path(s, NULL)) {
        return false;
    }
    leaves_early(u, s, same, &out);
    return out.word == NULL;
}

/* Whether the place of u keeps the reference that the statement walked now
   gives it until the block of home ends, whose statement at index last declares
   the local of the reference. DESIGN: a correct program that is refused costs
   more than a hole. So any statement that may run after the store and may give
   the place another value ends the search, also one in a branch. A `return` of
   the block itself that stands before every such statement is the exception,
   which out names then. */
static bool stays_stored(const struct spot_search *u, const struct frame *home,
                         size_t last, struct ptr_set *same,
                         struct way_out *out)
{
    const struct frame *f = u->w->frame_now;
    const struct way_out none = {NULL, 0};
    size_t i;

    for (;; f = f->up) {
        const struct block *b = f->block;
        const struct stmt *now = b->stmts[f->stmt];
        bool loop = now->kind == STMT_WHILE || now->kind == STMT_FOR;
        for (i = f == home ? last + 1 : 0; i < b->count; i++) {
            if (i != f->stmt && b->stmts[i]->kind == STMT_DEFER &&
                use_of_stmt(u, b->stmts[i]) != USE_NONE) {
                return false;
            }
        }
        if (never_ends(u, now, same) || (loop && use_of_stmt(u, now) != USE_NONE)) {
            return false;
        }
        for (i = f->stmt + 1; i < b->count; i++) {
            if (use_of_stmt(u, b->stmts[i]) != USE_NONE ||
                never_ends(u, b->stmts[i], same)) {
                return out->word != NULL;
            }
            if (f == u->w->frame_now && f == home) {
                leaves_early(u, b->stmts[i], same, out);
            }
        }
        if (f == home) {
            *out = none;
            return true;
        }
    }
}

/* The steps of the place target after the name of its local, the first one
   first. */
static struct spot spot_of(const struct escape_walk *w,
                           const struct expr *target)
{
    struct spot s = {0};
    const struct expr *root = step_root(target, &s.count);
    const struct expr **steps =
        arena_alloc(w->pass, (s.count + 1) * sizeof *steps);
    size_t at = s.count;
    const struct expr *e;

    for (e = target; e != root; e = step_base(e)) {
        if (is_step(e)) {
            steps[--at] = e;
        }
    }
    s.root = &root->as.name;
    s.symbol = root->symbol;
    s.steps = steps;
    s.type = target->type;
    return s;
}

/* Refuse value, a reference of origin o to a local, where the place target of
   an earlier local of the same block takes it and the end of the block reads
   that place after the teardown of the later local, by `M-12`. DESIGN: the
   locals and the `defer` statements of a block end last to first. The check
   names the store where it sees the read alone: a `destruct` of this module that
   surely reads through the place, or a `defer` that does, itself or in a function
   of this module that gets it. What it cannot follow passes, and
   docs/v2-decisions.md lists that. */
static void check_order(struct escape_walk *w, const struct expr *target,
                        const struct expr *value, struct origin o)
{
    const struct escape_local *holder = place_local(w, target);
    const struct escape_local *later;
    const struct frame *home = w->frame_now;
    struct spot_search u = {.w = w, .changes = true};
    enum place_use use = USE_NONE;
    const struct name *n;
    struct text made = {0};
    struct text when = {0};
    struct way_out out = {NULL, 0};
    struct ptr_set same = {0};
    const struct expr *stored;
    size_t at;

    if (w->quiet || holder == NULL || !is_view(under_none(target->type)) ||
        o.count != 1 || o.many || o.elsewhere || o.reach[0].value != NULL ||
        o.reach[0].leave != LEAVE_NONE || o.reach[0].own || o.reach[0].near ||
        o.reach[0].boxes != BOX_ITSELF || has_way(w, holder)) {
        return;
    }
    later = &w->locals[o.reach[0].local - 1];
    while (home != NULL && home->depth > later->depth) {
        home = home->up;
    }
    if (home == NULL || holder->depth != later->depth) {
        return;
    }
    at = declared_at(home->block, later->symbol);
    if (at >= home->stmt) {
        return;
    }
    u.spot = spot_of(w, target);
    u.store = w->frame_now->block->stmts[w->frame_now->stmt];
    if (u.store->kind == STMT_ASSIGN &&
        !stays_stored(&u, home, at, &same, &out)) {
        u.store = NULL;
    }
    ptr_set_free(&same);
    if (u.store == NULL || u.store->kind != STMT_ASSIGN) {
        return;
    }
    stored = o.reach[0].made;
    u.filled = stored->kind == EXPR_SLICE && stored->as.slice.low != NULL &&
               stored->as.slice.high != NULL &&
               stored->as.slice.low->kind == EXPR_INT &&
               stored->as.slice.high->kind == EXPR_INT &&
               stored->as.slice.low->as.integer <
                   stored->as.slice.high->as.integer;
    if (o.reach[0].address && stored->kind == EXPR_NAME) {
        u.object = later->symbol->type;
    }
    u.store = NULL;
    u.changes = false;
    u.ends = true;
    if (out.word != NULL) {
        text_appendf(&when, " at the `%s` at line %d", out.word, out.line);
    }
    n = &later->symbol->name;
    write_reference(&made, &o.reach[0]);
    while (use == USE_NONE && at > 0) {
        const struct stmt *s = home->block->stmts[--at];
        if (s->kind == STMT_DEFER) {
            u.given = true;
            use = use_of_stmt(&u, s->as.deferred);
            if (use == USE_READ) {
                sema_check_at(w->c, NAME_ESCAPING_LOCAL, value->pos,
                              "`%s` refers to the local `%.*s`, which ends "
                              "before the `defer` at line %d reads it%s, declare "
                              "`%.*s` before the `defer`", text_cstr(&made),
                              (int)n->length, n->text, s->pos.line,
                              text_cstr(&when), (int)n->length, n->text);
            }
        } else if (s->kind == STMT_LET &&
                   s->as.let.symbol == holder->symbol) {
            u.given = false;
            use = u.spot.count > 0
                      ? use_of_teardown(&u, holder->symbol->type)
                      : USE_NONE;
            if (use == USE_READ) {
                sema_check_at(w->c, NAME_ESCAPING_LOCAL, value->pos,
                              "`%s` refers to the local `%.*s`, which ends "
                              "before the `destruct` of `%.*s` reads it%s, "
                              "declare `%.*s` before `%.*s`", text_cstr(&made),
                              (int)n->length, n->text,
                              (int)u.spot.root->length, u.spot.root->text,
                              text_cstr(&when), (int)n->length, n->text,
                              (int)u.spot.root->length, u.spot.root->text);
            }
            break;
        }
    }
    text_free(&when);
    text_free(&made);
}

/* A `=` of value to target. DESIGN: a value derived from a parameter
   without `keep` may stand in a part of a local, which ends with the call.
   The local then has that origin, so storing or keeping it is refused in
   its place. */
static void check_store(struct escape_walk *w, const struct expr *target,
                        const struct expr *value)
{
    struct origin o = taken_later(w, value_of(w, value));
    struct origin to = holders_of(w, target);
    struct origin near = o;
    const struct reach *first;
    int depth = holder_depth(w, to);
    size_t i;

    if (sema_is_own_place(target) &&
        refuse_kept(w, value, NULL, target, target)) {
        return;
    }
    if (target->kind != EXPR_NAME) {
        o = without_near_in(w, o, target);
    }
    first = deepest(w, o);
    if (first != NULL && depth < reach_depth(w, first)) {
        o = without_freed(w, o);
        first = deepest(w, o);
    }
    if (first != NULL && depth < reach_depth(w, first)) {
        refuse_local(w, value, first, false, false);
        return;
    }
    if (o.lent > 0 && depth < depth_of(w, o.lent)) {
        refuse_lent(w, value->pos, o, NULL);
        return;
    }
    if (o.locked > 0 && !stays_locked(w, to, o.locked)) {
        struct escape_local *object =
            target->kind != EXPR_NAME ? object_at(w, target) : NULL;
        if (takes_part(w, object, o.locked)) {
            store_late(w, index_of(w, object) - 1, NULL, wrapped(w, o));
            return;
        }
        if (refuse_locked(w, value, o.locked, NULL)) {
            return;
        }
        o.locked = 0;
    }
    check_order(w, target, value, o);
    for (i = 0; i < to.count; i++) {
        size_t at = to.reach[i].local - 1;
        /* A value of the statement has no record, and what an `own` field
           points at none either. What passes holder_depth holds no local. */
        if ((to.reach[i].boxes & BOX_ITSELF) == 0 ||
            to.reach[i].value != NULL || to.reach[i].own) {
            continue;
        }
        if (target->kind != EXPR_NAME) {
            store_into_part(w, at, target, o);
        } else if (w->locals[at].depth == w->depth && !w->locals[at].loose) {
            take_value(w, at, value);
        } else {
            store_late(w, at, NULL, without_near(w, o));
            note_given(w, at, near);
        }
    }
}

/* o without the reaches that may be passed on, to a receiver where receiver
   is true. */
static struct origin proven(const struct escape_walk *w, struct origin o,
                            bool receiver)
{
    struct origin out = o;
    struct reach *list;
    size_t i;

    if (o.count == 0) {
        return o;
    }
    list = arena_alloc(w->pass, o.count * sizeof *list);
    out.count = 0;
    for (i = 0; i < o.count; i++) {
        enum leave leave = o.reach[i].leave;
        if (leave != LEAVE_RESULT &&
            !(receiver && leave == LEAVE_RECEIVER)) {
            list[out.count++] = o.reach[i];
        }
    }
    out.reach = list;
    return out;
}

/* o, what the place at holds, without the values that the local of the place
   owns. DESIGN: `f(&h)` and `f(&h.next)` pass the object alone, and a part of
   it that points at what an `own` field of it holds ends with it as well. */
static struct origin without_owner(const struct escape_walk *w,
                                   struct origin o, struct origin at)
{
    struct reach *list = arena_alloc(w->pass, (o.count + 1) * sizeof *list);
    size_t count = 0;
    size_t i;
    size_t j;

    for (i = 0; i < o.count; i++) {
        bool owner = false;
        for (j = 0; o.reach[i].own && j < at.count; j++) {
            owner = owner || (at.reach[j].address &&
                              at.reach[j].local == o.reach[i].local);
        }
        if (!owner) {
            list[count++] = o.reach[i];
        }
    }
    o.reach = list;
    o.count = count;
    return o;
}

/* The local reference that the argument e holds, or that lies in the place
   it points at, by the last part of `M-11`. shown is the expression that a
   message names. */
static struct origin held_by(const struct escape_walk *w,
                             const struct expr *e, bool receiver,
                             const struct expr **shown)
{
    const struct type *t = under_none(e->type);
    struct origin o = proven(w, value_of(w, e), receiver);
    size_t i;

    o = without_near(w, o);
    *shown = e;
    /* A value of a type parameter is passed as it is, and the function
       that takes it knows no part to read. */
    if (t == NULL || o.count == 0 || t->kind == TYPE_PARAM) {
        return no_origin;
    }
    if (!is_view(t)) {
        return o;
    }
    for (i = 0; i < o.count; i++) {
        if (behind(o.reach[i].boxes) != 0) {
            struct origin one = reach_one(w, o.reach[i]);
            one.many = o.many;
            return one;
        }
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
        e = e->as.unary.operand;
        o = without_owner(w, without_near(w, value_of(w, e)),
                          place_of(w, e));
        /* `t.show()` passes `&t` of a struct that a call gave. */
        return receiver ? proven(w, o, true) : o;
    }
    return read_through(w, o, t->element, false);
}

/* Refuse e, an object of the class t that `T(args)` or `T { }` makes in
   place, when a `construct` keeps its `self`. The object is a local, and
   `self` a reference to it. Memory of `alloc` is none. */
static void check_made(struct escape_walk *w, const struct expr *e,
                       const struct type *t)
{
    const struct type *keeper =
        e != w->allocated && !w->quiet ? constructed(t, true) : NULL;

    if (keeper != NULL) {
        sema_check_at(w->c, NAME_ESCAPING_LOCAL, e->pos,
                      "`%s.construct` keeps `self`, so `alloc` makes the "
                      "object", sema_tn(keeper));
    }
}

/* Whether the call e of sym is `mem.slice` into one local arena, and held,
   what the elements refer to, is that arena alone. DESIGN: the copy then
   ends with what its elements refer to, and its result holds what the source
   does, so nothing in it outlives the arena. */
static bool stays_in_arena(const struct escape_walk *w, const struct expr *e,
                           const struct symbol *sym, struct origin held)
{
    struct origin to;
    size_t i;

    if (!is_arena_slice(w, e, sym)) {
        return false;
    }
    to = value_of(w, e->as.call.args[0]);
    if (to.count != 1 || to.elsewhere || to.many || held.many ||
        to.reach[0].value != NULL) {
        return false;
    }
    for (i = 0; i < held.count; i++) {
        if (behind(held.reach[i].boxes) != 0 ||
            held.reach[i].local != to.reach[0].local) {
            return false;
        }
    }
    return true;
}

/* Whether the call of sym stores what it keeps at the parameter at index i in
   its receiver and nowhere else. DESIGN: `keep` says that a function may store
   the argument, and not where, so a `construct` or a method of the program may
   put it in a module variable. The functions of `anti.collection` store an
   element in the collection alone, and the module is known here as those of
   `gives_heap_text` are. The place of a call, `at`, is no element: the memory
   checks keep it. */
static bool keeps_in_receiver(const struct escape_walk *w,
                              const struct symbol *sym, size_t i)
{
    static const struct known names[] = {
        {COLLECTION_MODULE, "push"}, {COLLECTION_MODULE, "insert"},
        {COLLECTION_MODULE, "set"},  {COLLECTION_MODULE, "set_index"},
        {COLLECTION_MODULE, "add"}};
    const struct type *t = sym->type->params[i];

    return i > 0 && sym->item != NULL && sym->item->has_self &&
           is_known(w, sym, names, sizeof names / sizeof names[0]) &&
           !(t->kind == TYPE_STRUCT &&
             sema_name_is(&t->module, LANG_MODULE) &&
             sema_name_is(&t->name, LANG_SOURCE_LOCATION));
}

/* Whether t is a class of `anti.collection`. A field of an array of them lies in
   one as well. */
static bool is_collection(const struct type *t)
{
    while (t != NULL && t->kind == TYPE_ARRAY) {
        t = t->element;
    }
    return t != NULL && t->kind == TYPE_CLASS &&
           sema_name_is(&t->module, COLLECTION_MODULE);
}

/* Whether the receiver place of origin into is a collection and no object of a
   class below one, whose `push` may be another function. DESIGN: the type of a
   pointer names a class above the object. The type of the local, of the field or
   of the `alloc` that the pointer leads to is that of the object. A `*List` that
   the function read out of the value has no such place, so it passes: a program
   that puts a class below `List` with another `push` there is the rare one. */
static bool is_plain_collection(const struct escape_walk *w,
                                const struct expr *place, struct origin into)
{
    const struct escape_local *object = object_of(w, place);
    size_t i;

    place = under_casts(place);
    if (place->kind == EXPR_UNARY && place->as.unary.op == TOKEN_AMP) {
        return is_collection(place->as.unary.operand->type);
    }
    if (object != NULL && !is_collection(object->object)) {
        return false;
    }
    for (i = 0; i < into.count; i++) {
        if (into.reach[i].address && !is_collection(into.reach[i].made->type)) {
            return false;
        }
    }
    return true;
}

/* Hand value, a part of what the lock of the parameter by guards, to the
   parameter at index i with `keep` of sym, which the call e names. DESIGN:
   `seen.add(x)` of a local `seen` leaves the part in a local, which ends before
   the lock does. The local then holds a part, and what a call reads out of it
   is one as well. */
static void keep_locked(struct escape_walk *w, const struct expr *e,
                        const struct expr *value, const struct symbol *sym,
                        size_t i, size_t by)
{
    const struct expr *place = e->as.call.args[0];
    struct escape_local *object;
    struct origin part = no_origin;
    struct origin into;

    into = keeps_in_receiver(w, sym, i) ? value_of(w, place) : no_origin;
    if (!keeps_in_receiver(w, sym, i) || !is_plain_collection(w, place, into)) {
        refuse_locked(w, value, by, sym);
        return;
    }
    part.locked = by;
    part.made = true;
    if (!stays_locked(w, into, by)) {
        object = object_of(w, place);
        if (takes_part(w, object, by)) {
            store_late(w, index_of(w, object) - 1, NULL, part);
        } else {
            refuse_locked(w, value, by, NULL);
        }
        return;
    }
    if (place->kind == EXPR_UNARY && place->as.unary.op == TOKEN_AMP) {
        place = place->as.unary.operand;
    }
    for (i = 0; i < into.count; i++) {
        size_t at = into.reach[i].local - 1;
        struct part_key key;
        bool exact;
        store_late(w, at,
                   store_part(w, place, &key, &exact) == &w->locals[at] ? &key
                                                                        : NULL,
                   part);
    }
}

/* The first declared local that the argument arg of a call lies in or points
   at, whose text is shown, as its index plus 1, or 0 where there is none. A
   parameter does not count, since no statement stands before it. */
static size_t first_holder(const struct escape_walk *w, const struct expr *arg,
                           const struct expr *shown)
{
    struct origin o = value_of(w, arg);
    const struct escape_local *r;
    size_t steps;
    const struct expr *root;
    size_t first;
    size_t i;

    while (shown->kind == EXPR_SLICE) {
        shown = shown->as.slice.base;
    }
    root = step_root(shown, &steps);
    r = root != NULL ? find(w, root->symbol) : NULL;
    first = r != NULL && r->symbol->kind != SYMBOL_PARAM ? index_of(w, r) : 0;
    for (i = 0; is_pointer(arg->type) && i < o.count; i++) {
        size_t at = o.reach[i].local;
        if (o.reach[i].value == NULL && o.reach[i].address &&
            w->locals[at - 1].symbol->kind != SYMBOL_PARAM &&
            (o.reach[i].boxes & BOX_ITSELF) != 0 &&
            (first == 0 || at < first)) {
            first = at;
        }
    }
    return first;
}

/* Append the way out of a call that gets a place with the reference held in it,
   where holder is that of first_holder. DESIGN: a function that takes the holder
   takes no reference alone, so the advice is memory of `alloc`, which the call may
   get. A `defer` with its `delete` below the holder would run before the teardown
   of the holder, whose `destruct` then reads freed memory. So the advice puts both
   above it. A holder that is a parameter is a value, which ends with the
   function, so the `delete` stands there as well and names no place. `alloc`
   makes an object, a struct and an array, and any other local has to become a
   part of an object. */
static void write_alloc_advice(struct text *out, const struct escape_walk *w,
                               const struct reach *held, size_t holder)
{
    const struct symbol *sym =
        held->value == NULL ? w->locals[held->local - 1].symbol : NULL;
    bool made = sym != NULL && sym->kind != SYMBOL_PARAM &&
                (sym->type->kind == TYPE_CLASS ||
                 sym->type->kind == TYPE_STRUCT ||
                 sym->type->kind == TYPE_ARRAY);

    if (sym != NULL && sym->caught) {
        return;
    }
    if (made) {
        text_appendf(out, ", make `%.*s` with `alloc` and `defer delete(%.*s)`",
                     (int)sym->name.length, sym->name.text,
                     (int)sym->name.length, sym->name.text);
    } else {
        text_append(out, ", put `");
        if (sym != NULL) {
            text_append_bytes(out, sym->name.text, sym->name.length);
        } else {
            write_value(out, held->made);
        }
        text_append(out, "` in an object of `alloc` and `defer` its `delete`");
    }
    if (holder > 0) {
        const struct name *above = &w->locals[holder - 1].symbol->name;
        text_appendf(out, " before `%.*s`", (int)above->length, above->text);
    }
    if (made && held->leave == LEAVE_NONE && held->address &&
        held->made->kind == EXPR_NAME) {
        /* `h.m = &c;` has the wrong type once c is a pointer. */
        text_appendf(out, ", and store `%.*s`", (int)sym->name.length,
                     sym->name.text);
    }
}

/* Refuse the argument arg of the call e, which holds the reference held.
   DESIGN: a value that the program writes in the call, `Pair { a: &x }`, holds a
   reference that stands there alone, so a function of this module may take that.
   A function value names none, and one of another module cannot change.
   A place and the receiver of a call are given as a whole, and the function could
   store what it reads out of them. */
static void refuse_held(struct escape_walk *w, const struct expr *e,
                        const struct expr *arg, const struct expr *shown,
                        const struct reach *held, bool receiver)
{
    const struct symbol *sym = called(e);
    const struct expr *callee = e->as.call.callee;
    const struct expr *place = under_casts(shown);
    struct text named = {0};
    struct text made = {0};
    struct text by = {0};

    write_reference(&made, held);
    if (sym != NULL) {
        /* The name of the symbol of a member holds its class. */
        const struct name *n =
            sym->item != NULL ? &sym->item->name : &sym->name;
        text_append_bytes(&by, n->text, n->length);
    } else if (callee->kind == EXPR_FIELD) {
        text_append_bytes(&by, callee->as.field.name.text,
                          callee->as.field.name.length);
    } else {
        write_expr(&by, callee);
    }
    while (place->kind == EXPR_SLICE) {
        place = place->as.slice.base;
    }
    if (!receiver && !sema_is_place(place) &&
        sym != NULL && sym->item != NULL && sym->item->body != NULL) {
        write_expr(&named, shown);
        sema_check_at(w->c, NAME_ESCAPING_LOCAL, arg->pos,
                      "`%s` holds the local reference `%s`, let `%s` take "
                      "`%s` itself", text_cstr(&named), text_cstr(&made),
                      text_cstr(&by), text_cstr(&made));
    } else {
        if (receiver && shown->kind == EXPR_UNARY &&
            shown->as.unary.op == TOKEN_AMP) {
            shown = shown->as.unary.operand;
        }
        write_value(&named, shown);
        text_append(&by, "` could keep it");
        write_alloc_advice(&by, w, held, first_holder(w, arg, shown));
        sema_check_at(w->c, NAME_ESCAPING_LOCAL, arg->pos,
                      "`%s` holds the local reference `%s`, and `%s",
                      text_cstr(&named), text_cstr(&made), text_cstr(&by));
    }
    text_free(&named);
    text_free(&made);
    text_free(&by);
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
    bool takes_self = first == 0 && sym != NULL && sym->item != NULL &&
                      sym->item->has_self;
    size_t i;

    for (i = 0; i < e->as.call.arg_count; i++) {
        const struct expr *arg = e->as.call.args[i];
        const struct expr *shown;
        const struct reach *held;
        struct origin o;
        bool receiver = i == 0 &&
                        (takes_self || e->as.call.dispatch != NULL);
        if (sema_keeps(sym, i + first)) {
            o = value_of(w, arg);
            if (!refuse_kept(w, arg, sym, NULL,
                             takes_self && i > 0 ? e->as.call.args[0]
                                                 : NULL) &&
                o.locked > 0) {
                keep_locked(w, e, arg, sym, i + first, o.locked);
            }
            continue;
        }
        o = hook ? no_origin : held_by(w, arg, takes_self && i == 0, &shown);
        held = deepest(w, o);
        if (held != NULL && !w->quiet && !stays_in_arena(w, e, sym, o)) {
            struct text named = {0};
            struct text made = {0};
            write_expr(&named, shown);
            write_reference(&made, held);
            if (o.many) {
                sema_check_at(w->c, NAME_ESCAPING_LOCAL, arg->pos,
                              "`%s` may hold references to more than %d "
                              "locals, so it is no argument",
                              text_cstr(&named), REACH_MAX);
            } else if (held->leave == LEAVE_RECEIVER) {
                sema_check_at(w->c, NAME_ESCAPING_LOCAL, arg->pos,
                              "`%s` may hold `%s`, which a call was given, "
                              "so it is no argument but a receiver%s",
                              text_cstr(&named), text_cstr(&made),
                              held->bytes ? copy_advice(w) : "");
            } else if (held->own &&
                       !w->locals[held->local - 1].symbol->caught) {
                const struct name *n =
                    &w->locals[held->local - 1].symbol->name;
                sema_check_at(w->c, NAME_ESCAPING_LOCAL, arg->pos,
                              "`%s` holds the local reference `%s`, make "
                              "`%.*s` with `alloc` to share it",
                              text_cstr(&named), text_cstr(&made),
                              (int)n->length, n->text);
            } else {
                refuse_held(w, e, arg, shown, held, receiver);
            }
            text_free(&named);
            text_free(&made);
        }
    }
}

/* The parameter at index at counts as a reference to itself. DESIGN: a call
   of `copy` through a `*Arena` may run the body of a class below, and its
   caller takes the result for one that lies in the arena. So the text that
   such a body gets ends with the body, and every rule of a local reference
   holds for it, through a call as well. The expression lies in kept, since
   a late store hands the reference on to the passes after this one. */
static void ends_with_body(struct escape_walk *w, size_t at)
{
    struct expr *made = arena_alloc(w->kept, sizeof *made);
    struct reach r = {
        .local = at + 1, .made = made, .boxes = BOX_ITSELF};

    made->kind = EXPR_NAME;
    made->as.name = w->locals[at].symbol->name;
    w->locals[at].value = reach_one(w, r);
}

/* An anonymous function is a frame of its own: its `return` leaves it,
   and no `yield` crosses into it. */
static void walk_function(struct escape_walk *w, const struct item *it)
{
    const struct item *frame = w->frame;
    int handler = w->handler;
    int entered = w->entered;
    int ends = it->body != NULL ? it->body->end.line : 0;
    bool locked = w->guarded != NULL && w->guarded->as.fn == it;
    struct origin parts = w->handed != NULL && w->handed->as.fn == it
                              ? w->parts
                              : no_origin;
    size_t hands = w->hands;
    size_t i;

    w->frame = it;
    w->handler = -1;
    w->hands = parts.locked;
    w->depth++;
    w->entered = w->depth;
    if (it->self != NULL) {
        settle(w, declare_given(w, it->self, w->depth, ends,
                                !it->keep_self));
    }
    for (i = 0; i < it->param_count; i++) {
        if (it->params[i].symbol != NULL) {
            size_t at = declare_given(w, it->params[i].symbol, w->depth, ends,
                                      !it->params[i].keep);
            if (copies_for_arena(it)) {
                ends_with_body(w, at);
            }
            w->locals[at].locked = locked;
            if (sema_holds_pointer(it->params[i].symbol->type)) {
                w->locals[at].value =
                    still_locked(w, w->locals[at].value, parts);
            }
            settle(w, at);
        }
    }
    walk_block(w, it->body, false);
    w->depth--;
    w->frame = frame;
    w->hands = hands;
    w->entered = entered;
    w->handler = handler;
}

static void walk_handler(struct escape_walk *w, const struct handler *h)
{
    int handler = w->handler;
    size_t given = w->given_count;

    if (h->kind != HANDLE_BLOCK || h->body == NULL) {
        return;
    }
    w->handler = w->depth + 1;
    if (h->symbol != NULL) {
        settle(w, declare_given(w, h->symbol, w->depth + 1,
                                h->body->end.line, true));
    }
    walk_block(w, h->body, true);
    join_branches(w, given);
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

/* Refuse the `delete` of operand where it is the error that a `catch`
   binds under another type. The checker refuses the name itself. */
static void check_delete(struct escape_walk *w, const struct expr *operand)
{
    struct origin o = value_of(w, operand);
    const struct name *n;

    if (w->quiet || !of_caught(w, o) || operand->type == NULL ||
        operand->type->kind != TYPE_POINTER) {
        return;
    }
    n = &w->locals[o.lent - 1].symbol->name;
    sema_error_at(w->c, operand->pos, "the handler deletes `%.*s` itself",
                  (int)n->length, n->text);
}

/* The function literal that the call e hands to `with` of a `Locked`, or NULL.
   DESIGN: a named function is checked against its own signature, by `M-14`, and
   nothing there says that `with` runs it. */
static const struct expr *run_under_a_lock(const struct escape_walk *w,
                                           const struct expr *e)
{
    static const struct known with[] = {{THREAD_MODULE, "with"}};
    const struct symbol *sym = called(e);

    return sym != NULL && e->as.call.arg_count == 2 &&
                   e->as.call.args[1]->kind == EXPR_FN &&
                   is_known(w, sym, with, 1)
               ? e->as.call.args[1]
               : NULL;
}

/* What the call e gets of a value behind a lock, by all its arguments. DESIGN:
   a function that gets a part may hand one to a function literal that it is
   given as well, `v.each(fn(x) { })`, and its signature does not say so. So the
   parameters of the literal hold parts, of the lock that the call got them
   from. */
static struct origin parts_for(const struct escape_walk *w,
                               const struct expr *e)
{
    struct origin all = no_origin;
    size_t i;

    for (i = 0; i < e->as.call.arg_count; i++) {
        const struct expr *arg = e->as.call.args[i];
        struct origin o = arg->kind != EXPR_FN ? locked_in(w, value_of(w, arg))
                                               : no_origin;
        o.made = o.locked > 0 && (o.made || lends_guard(arg));
        all = still_locked(w, all, o);
    }
    return all;
}

/* Whether the call e gets a function, which may be handed what the call gets. */
static bool takes_function(const struct expr *e)
{
    size_t i;

    for (i = 0; i < e->as.call.arg_count; i++) {
        const struct type *t = under_none(e->as.call.args[i]->type);
        if (t != NULL && t->kind == TYPE_FN) {
            return true;
        }
    }
    return false;
}

/* Walk the argument at index i of the call e. An object of `alloc` that the
   function does not keep stays where it is, unless the result or another
   function of the program may get it. */
static void walk_argument(struct escape_walk *w, const struct expr *e,
                          size_t i)
{
    const struct expr *arg = e->as.call.args[i];
    const struct symbol *sym = called(e);
    struct escape_local *r = object_of(w, arg);
    size_t at = i + (e->as.call.builds != NULL ? 1 : 0);

    if (r == NULL) {
        walk_expr(w, arg);
        return;
    }
    for (arg = under_casts(arg); arg->kind != EXPR_NAME;) {
        if (arg->kind == EXPR_INDEX) {
            walk_expr(w, arg->as.index.index);
        }
        arg = under_casts(arg->kind == EXPR_UNARY   ? arg->as.unary.operand
                          : arg->kind == EXPR_INDEX ? arg->as.index.base
                                                    : arg->as.field.base);
    }
    if (sema_keeps(sym, at)) {
        hand_on(w, r, keeps_in_receiver(w, sym, at)
                          ? value_of(w, e->as.call.args[0])
                          : other_place());
    } else if (sema_holds_pointer(e->type) || takes_function(e)) {
        hand_out(r);
    }
}

/* DESIGN: a call that the compiler wrote is no argument of the program, so
   the calls of a format literal, of the hooks of a loop and of the default
   equality and hash are walked for their parts alone. */
static bool visit_expr(void *data, const struct expr *e)
{
    struct escape_walk *w = data;
    const struct expr *calling;
    const struct type *of;
    size_t i;

    switch (e->kind) {
    case EXPR_CALL:
        walk_expr(w, e->as.call.callee);
        for (i = 0; i < e->as.call.arg_count; i++) {
            const struct expr *arg = e->as.call.args[i];
            w->guarded = i == 1 ? run_under_a_lock(w, e) : NULL;
            w->handed =
                arg->kind == EXPR_FN && w->guarded == NULL ? arg : NULL;
            w->parts = w->handed != NULL ? parts_for(w, e) : no_origin;
            walk_argument(w, e, i);
        }
        w->guarded = NULL;
        w->handed = NULL;
        calling = w->calling;
        w->calling = e;
        check_arguments(w, e);
        w->calling = calling;
        forget_reached(w, e);
        check_made(w, e, e->as.call.builds);
        walk_handler(w, &e->as.call.handler);
        return false;
    case EXPR_DELETE:
        check_delete(w, e->as.delete_operand);
        return object_of(w, e->as.delete_operand) == NULL;
    case EXPR_NAME:
        hand_out(object_at(w, e));
        return true;
    case EXPR_FIELD:
        /* `c.n` reads the object. `c.row.ptr` gives an address in it. */
        of = e->as.field.base->type;
        if (of != NULL && of->kind != TYPE_POINTER &&
            (of->kind == TYPE_ARRAY || is_view(of)) &&
            sema_holds_pointer(e->type)) {
            hand_out(object_at(w, e));
        }
        return object_of(w, e->as.field.base) == NULL;
    case EXPR_INDEX:
        if (object_of(w, e->as.index.base) != NULL) {
            walk_expr(w, e->as.index.index);
            return false;
        }
        return true;
    case EXPR_SLICE:
        hand_out(object_at(w, e->as.slice.base));
        return true;
    case EXPR_UNARY:
        if (e->as.unary.op == TOKEN_STAR) {
            return object_of(w, e->as.unary.operand) == NULL;
        }
        hand_out(object_of(w, e));
        return true;
    case EXPR_ALLOC:
        w->allocated = e->as.alloc.value;
        return true;
    case EXPR_STRUCT_LIT:
        check_made(w, e, e->type);
        check_twice(w, e);
        for (i = 0; i < e->as.struct_lit.field_count; i++) {
            const struct field_init *init = &e->as.struct_lit.fields[i];
            if (is_own_field(e->type, &init->name)) {
                refuse_kept(w, init->value, NULL, NULL, NULL);
            }
        }
        /* The objects of the fields of an object of `alloc` lie in its
           memory. */
        for (i = 0; e == w->allocated && i < e->as.struct_lit.field_count;
             i++) {
            w->allocated = e->as.struct_lit.fields[i].value;
            walk_expr(w, e->as.struct_lit.fields[i].value);
            w->allocated = e;
        }
        return e != w->allocated;
    case EXPR_BINARY:
        for (i = 0; i < 2; i++) {
            const struct expr *side =
                i == 0 ? e->as.binary.left : e->as.binary.right;
            /* `c != d` compares two pointers and gives none. */
            if (sema_holds_pointer(e->type) || object_of(w, side) == NULL) {
                walk_expr(w, side);
            }
        }
        return false;
    case EXPR_FORMAT:
        for (i = 0; i < e->as.format.count; i++) {
            walk_expr(w, e->as.format.parts[i].value);
        }
        /* DESIGN: the function of an `f"..."` runs during the call that
           takes the format value and holds no `=`, so its parts read each
           local at the place where the literal stands. */
        if (e->as.format.closure != NULL) {
            walk_block(w, e->as.format.closure->as.fn->body, false);
        }
        walk_expr(w, e->as.format.text);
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
    struct ast_visitor v = {visit_expr, NULL, NULL, NULL};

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
    return held_in(r, part != NULL ? part->value : no_origin);
}

/* Refuse value where the local at index at takes it and outlives a value of
   the statement that it refers to. The local then holds nothing, so one
   mistake gives one message. */
static void check_bound(struct escape_walk *w, size_t at,
                        const struct expr *value)
{
    struct escape_local *r = &w->locals[at];
    const struct reach *held = deepest(w, r->value);

    if (held != NULL && held->value != NULL && held->depth > r->depth) {
        refuse_local(w, value, held, true, false);
        forget_parts(r);
        r->value = no_origin;
    }
}

/* Declare the names a `let` binds, each with the origin of its part of the
   value. */
static void walk_let(struct escape_walk *w, const struct stmt *s)
{
    const struct expr *value = s->as.let.value;
    size_t given;
    size_t i;
    size_t at;

    walk_expr(w, value);
    given = w->given_count;
    if (s->as.let.otherwise != NULL) {
        walk_block(w, s->as.let.otherwise, true);
        join_branches(w, given);
    }
    if (s->as.let.name_count == 0) {
        if (s->as.let.symbol != NULL) {
            at = declare(w, s->as.let.symbol, w->depth, w->ends);
            take_value(w, at, value);
            w->locals[at].object = made_object(w, s->as.let.symbol, value,
                                               &w->locals[at].given);
            check_bound(w, at, value);
            settle(w, at);
            value = value != NULL ? under_casts(value) : NULL;
            w->locals[at].fresh = value != NULL &&
                                  (value->kind == EXPR_CALL ||
                                   value->kind == EXPR_ALLOC);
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
            w->locals[at].value = part_from(w, taken_part(w, value, i),
                                            s->as.let.names[i].symbol->type);
        }
        check_bound(w, at, part);
        settle(w, at);
    }
}

/* The body of an arm of a `switch`, which may be no block. */
static void walk_arm(struct escape_walk *w, const struct stmt *body)
{
    size_t taken = w->taken_count;
    size_t given = w->given_count;

    w->depth++;
    walk_stmt(w, body);
    close_branch(w, given, branch_end(body));
    give_back(w, taken);
    w->depth--;
}

/* The arms of a `switch`. */
static void walk_arms(struct escape_walk *w, const struct switch_arm *arms,
                      size_t count)
{
    size_t i;

    for (i = 0; arms != NULL && i < count; i++) {
        walk_list(w, arms[i].values, arms[i].value_count);
        walk_arm(w, arms[i].body);
    }
}

/* DESIGN: a `=` late in the body of a loop reaches the statements before it
   in the next turn. The walk notes each such `=` with its loop, and the next
   pass over the function gives its value to the local where the loop begins.
   sema_check_escapes repeats the pass until none finds more. A loop inside a
   loop is walked once per pass, so the work does not grow with the
   nesting. */
static void enter_loop(struct escape_walk *w)
{
    size_t at = w->loop_count++;

    while (w->loop_known <= at) {
        w->loops = alloc_grow(w->loops, &w->loop_capacity, w->loop_known,
                              sizeof *w->loops);
        memset(&w->loops[w->loop_known++], 0, sizeof *w->loops);
    }
    w->around = alloc_grow(w->around, &w->around_capacity, (size_t)w->looped,
                           sizeof *w->around);
    w->around[w->looped++] = at;
    take_late(w, &w->loops[at]);
}

static void leave_loop(struct escape_walk *w, size_t given)
{
    size_t i;

    w->looped--;
    /* What a turn gave stays in the next, and after the loop. given is the
       number of notes before it. */
    for (i = given; i < w->given_count; i++) {
        struct given *g = &w->given[i];
        if (w->locals[g->at].loops <= w->looped) {
            add_late(w, &w->loops[w->around[w->looped]], g->at, NULL,
                     g->value);
            join_store(w, g->at, NULL, g->value);
            g->leaves = false;
        }
    }
}

/* Whether the written result t of a `next` is a type parameter or a tuple of
   them. */
static bool gives_params(const struct type *t)
{
    size_t i;

    t = under_none(t);
    if (t == NULL || t->kind != TYPE_TUPLE) {
        return t != NULL && t->kind == TYPE_PARAM;
    }
    for (i = 0; i < t->param_count; i++) {
        if (t->params[i]->kind != TYPE_PARAM) {
            return false;
        }
    }
    return true;
}

/* Whether a turn of the walk it over the iterator over gives an element that
   is no reference which over holds itself, and only what lies behind one.
   DESIGN: `next` of a generic iterator that writes its `T` as its result knows
   no `T` but the ones it reads. So an element of `m.values()` is no `*Map`, and
   `g.all.push(x)` passes. This holds for a struct alone, whose `next` no class
   below replaces. A `T` that lies in the iterator behind no pointer may be the
   reference, `Once<T> { v: &x }`, and so may one that a function makes. A
   collection with an `iter` is left out, since `iter` may bind the `T` to a
   pointer into the collection. The types of the copy would say too little: a
   `str` out of `words(b.text())` has the type of no part of a builder. */
static bool gives_what_it_reads(const struct escape_walk *w,
                                const struct iteration *it,
                                const struct expr *over)
{
    const struct symbol *next =
        it->step != NULL && it->step->kind == EXPR_CALL ? called(it->step)
                                                        : NULL;
    const struct type *of = it->cursor != NULL ? it->cursor->type : NULL;
    const struct type *self;

    if (of != NULL && of->kind == TYPE_POINTER) {
        of = of->element;
    }
    if (next == NULL || over->type->kind != TYPE_STRUCT || of != over->type ||
        next->type->param_count == 0 ||
        !gives_params(written_result(next->type)) ||
        takes_maker(next->type)) {
        return false;
    }
    self = next->type->params[0];
    if (is_view(self)) {
        self = self->element;
    }
    return (boxes_to(w, self, NULL, NULL, false) & BOX_ITSELF) == 0;
}

/* Whether a class above t is a copy of a generic one. */
static bool below_a_generic(const struct type *t)
{
    for (t = t->base; t != NULL; t = t->base) {
        if (t->generic != NULL) {
            return true;
        }
    }
    return false;
}

/* Whether a class value in t, a value that lies in a place, has a `concrete
   fn` that gives a pointer or stands below a generic class. A generic that
   reads the value calls it by the name of the class above. Its body knows what
   the `T` is, so it may give a pointer into the value, write one through a
   parameter or store one in a field of type `T`. Those of `List<T>` fill
   functions of `Collection`, which knows no `T`, and give no pointer. */
static bool has_concrete(const struct type *t)
{
    size_t i;

    switch (t->kind) {
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return has_concrete(t->element);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (has_concrete(t->params[i])) {
                return true;
            }
        }
        return false;
    case TYPE_STRUCT:
    case TYPE_CLASS:
        for (; t != NULL; t = t->base) {
            for (i = 0; t->kind == TYPE_CLASS && i < t->member_count; i++) {
                const struct symbol *m = t->members[i]->symbol;
                if (t->members[i]->contract == FN_CONCRETE &&
                    (below_a_generic(t) ||
                     (m != NULL && m->type->kind == TYPE_FN &&
                      sema_holds_pointer(written_result(m->type))))) {
                    return true;
                }
            }
            for (i = 0; i < t->field_count; i++) {
                if (t->fields[i].form != FIELD_TABLE &&
                    has_concrete(t->fields[i].type)) {
                    return true;
                }
            }
        }
        return false;
    default:
        return false;
    }
}

/* o, the origin of an iterator that gives what it reads, with what the places
   hold that its references lead to, in place of those references. t is the
   type of the element. A value of the statement holds nothing that o does not
   hold beside it. DESIGN: a reference stays where an element may point into
   its place, by the types, since a body makes a `T` of a place by a cast,
   `*(&p as *T)`. It stays as well where the place has a `concrete fn`. */
static struct origin behind_the_reference(const struct escape_walk *w,
                                          struct origin o,
                                          const struct type *t)
{
    struct origin out = reaches_of(w, o, true);
    size_t i;

    for (i = 0; i < o.count; i++) {
        const struct reach *r = &o.reach[i];
        const struct type *place = reached_type(w, r);
        if ((r->boxes & BOX_ITSELF) == 0) {
            continue;
        }
        if (place == NULL || has_concrete(place) ||
            (boxes_to(w, t, NULL, place, false) & BOX_ITSELF) != 0) {
            struct reach near = *r;
            near.boxes = BOX_ITSELF;
            out = join(w, out, reach_one(w, near));
        } else if (r->value == NULL && !r->own) {
            struct origin held = part_of_whole(w, &w->locals[r->local - 1]);
            held.lent = 0;
            out = join(w, out, held);
        }
    }
    return out;
}

/* The reference to its object that an element of type t gives, which a turn of
   a walk over the value over reads out of an `own` collection, or no origin. */
static struct origin owned_turn(const struct escape_walk *w,
                                const struct expr *over, const struct type *t)
{
    if (over->kind != EXPR_FIELD || is_view(over->type)) {
        return owned_element(w, value_of(w, over), t, NULL);
    }
    return is_view(under_none(t)) && sema_is_own_place(over) &&
                   is_collection(over->type) && holds_elements(over->type, t)
               ? as_near(w, owner_of(w, over), over)
               : no_origin;
}

/* Whether the walk it over a value reads the `T` of its iterator, which `iter`
   binds to a type parameter of the collection: `ListWalk<T>` of a `List<T>`. */
static bool walks_elements(const struct iteration *it)
{
    const struct symbol *iter =
        it->start->kind == EXPR_CALL ? called(it->start) : NULL;
    const struct symbol *next =
        it->step != NULL && it->step->kind == EXPR_CALL ? called(it->step)
                                                        : NULL;
    const struct type *made;
    size_t i;

    if (iter == NULL || next == NULL ||
        !gives_params(written_result(next->type))) {
        return false;
    }
    made = under_none(written_result(iter->type));
    if (made != NULL && made->kind == TYPE_POINTER) {
        made = made->element;
    }
    if (made == NULL || made->generic == NULL) {
        return false;
    }
    for (i = 0; i < made->generic->type_param_count; i++) {
        if (made->args[i]->kind != TYPE_PARAM &&
            sema_holds_pointer(made->args[i])) {
            return false;
        }
    }
    return true;
}

/* Whether a value of the type place stores a pointer, a slice or a `str` of the
   type t in its own memory, with or without a `?`. */
static bool stores_one(const struct type *place, const struct type *t)
{
    size_t i;

    place = under_none(place);
    t = under_none(t);
    if (place == NULL || t == NULL) {
        return false;
    }
    if (is_view(t) && place->kind == t->kind && place->element == t->element) {
        return true;
    }
    if (place->kind == TYPE_ARRAY) {
        return stores_one(place->element, t);
    }
    if (place->kind != TYPE_STRUCT && place->kind != TYPE_CLASS) {
        return false;
    }
    for (; place != NULL; place = place->base) {
        for (i = 0; i < place->field_count; i++) {
            if (place->fields[i].form != FIELD_TABLE &&
                stores_one(place->fields[i].type, t)) {
                return true;
            }
        }
    }
    return false;
}

/* The reference to the collection that the element of type t gives where it
   may be the address of a place in it, or no origin. DESIGN: `iter` gets the
   address of the collection, and its iterator hands on what it makes of it.
   Only an element whose type points at a part of the collection itself counts,
   so a walk over a list of pointers gives free elements. A collection that
   stores such a pointer itself, as a pool with its first node does, may give
   that one, so the check is silent there. */
static struct origin place_of_turn(const struct escape_walk *w,
                                   const struct iteration *it,
                                   const struct type *t)
{
    struct origin o;
    struct origin out = no_origin;
    size_t i;

    if (it->start->kind != EXPR_CALL || walks_elements(it)) {
        return no_origin;
    }
    o = value_of(w, it->start);
    for (i = 0; i < o.count; i++) {
        struct reach r = o.reach[i];
        const struct type *place =
            r.place != NULL ? r.place : reached_type(w, &r);
        if (r.own || place == NULL || stores_one(place, t) ||
            (boxes_to(w, t, NULL, place, false) & BOX_ITSELF) == 0) {
            continue;
        }
        r.boxes = BOX_ITSELF;
        out = join(w, out, reach_one(w, r));
    }
    out.elsewhere = out.count > 0;
    return out;
}

/* The origin of the element of type t that a turn of the loop s gives.
   DESIGN: an element of an array holds what the array holds, one that a hook
   gives by value what the collection holds, by taken_out, and `&e` gives a
   reference into e. */
static struct origin element_of(const struct escape_walk *w,
                                const struct stmt *s, const struct type *t)
{
    const struct expr *over = s->as.for_loop.over;
    const struct expr *start = s->as.for_loop.hooks.start;
    struct origin o;

    if (start != NULL && s->as.for_loop.by_pointer) {
        return value_of(w, start);
    }
    if (over == NULL) {
        return start != NULL ? other_place() : no_origin;
    }
    if (start != NULL) {
        struct origin owned = owned_turn(w, over, t);
        o = value_of(w, over);
        if (is_view(over->type)) {
            o = read_through(w, o, over->type->element, false);
        }
        o = part_from(w, o, t);
        if (!o.many && gives_what_it_reads(w, &s->as.for_loop.hooks, over)) {
            o = behind_the_reference(w, o, t);
        }
        if (sema_guards_itself(t) && !o.made && !lends_guard(over)) {
            o.locked = 0;
            o.lent = 0;
        }
        return join(w, join(w, taken_out(w, o, t), owned),
                    place_of_turn(w, &s->as.for_loop.hooks, t));
    }
    if (s->as.for_loop.by_pointer) {
        return is_view(over->type) ? value_of(w, over) : place_of(w, over);
    }
    o = value_of(w, over);
    if (is_view(over->type)) {
        return join(w, read_through(w, o, over->type->element, true),
                    owned_element(w, o, t, NULL));
    }
    /* An element is a part of the array, as part_of_whole says. */
    if (over->kind == EXPR_NAME && find(w, over->symbol) != NULL) {
        o = part_of_whole(w, find(w, over->symbol));
    }
    return part_from(w, o, t);
}

static void walk_for(struct escape_walk *w, const struct stmt *s)
{
    const struct iteration *it = &s->as.for_loop.hooks;
    const struct block *body = s->as.for_loop.body;
    size_t given;
    size_t i;

    walk_expr(w, s->as.for_loop.low);
    walk_expr(w, s->as.for_loop.high);
    walk_expr(w, s->as.for_loop.step);
    if (it->start == NULL) {
        walk_expr(w, s->as.for_loop.over);
    }
    walk_expr(w, it->start);
    if (s->as.for_loop.by_pointer && s->as.for_loop.over != NULL) {
        hand_out(object_at(w, s->as.for_loop.over));
    }
    given = w->given_count;
    enter_loop(w);
    walk_expr(w, it->step);
    for (i = 0; body != NULL && i < s->as.for_loop.name_count; i++) {
        const struct symbol *name = s->as.for_loop.names[i].symbol;
        if (name != NULL) {
            size_t at = declare(w, name, w->depth + 1, body->end.line);
            if (sema_holds_pointer(name->type)) {
                w->locals[at].value = element_of(w, s, name->type);
            }
            settle(w, at);
        }
    }
    walk_block(w, body, true);
    join_branches(w, given);
    leave_loop(w, given);
}

/* The local object whose teardown surely deletes what the `own` place e holds,
   or NULL. e is an `own` field in the memory of the local, or an element of an
   `own` slice there. Nothing else in the function has a way to the local. */
static const struct escape_local *sure_owner(const struct escape_walk *w,
                                             const struct expr *e)
{
    const struct escape_local *r;

    if (e->kind == EXPR_INDEX && e->as.index.base->type != NULL &&
        e->as.index.base->type->kind == TYPE_SLICE) {
        e = e->as.index.base;
    }
    if (!sema_is_own_place(e)) {
        return NULL;
    }
    while (e->kind == EXPR_FIELD) {
        e = e->as.field.base;
        if (is_view(e->type) || has_destruct(e->type)) {
            return NULL;
        }
    }
    r = e->kind == EXPR_NAME ? find(w, e->symbol) : NULL;
    return r != NULL && r->symbol->kind == SYMBOL_LOCAL && !r->loose &&
                   !r->symbol->caught && !has_way(w, r)
               ? r
               : NULL;
}

/* Whether the value that goes to an `own` place is the name sym, or a literal
   whose object has it in an `own` field of its own. */
static bool gives_name(const struct expr *value, const struct symbol *sym)
{
    size_t i;

    value = under_casts(value);
    if (value->kind == EXPR_ALLOC && value->as.alloc.value != NULL) {
        value = value->as.alloc.value;
    }
    if (value->kind != EXPR_STRUCT_LIT || has_destruct(value->type) ||
        constructed(value->type, false) != NULL) {
        return value->kind == EXPR_NAME && value->symbol == sym;
    }
    for (i = 0; i < value->as.struct_lit.field_count; i++) {
        const struct field_init *init = &value->as.struct_lit.fields[i];
        if ((is_own_field(value->type, &init->name) ||
             init->value->kind == EXPR_STRUCT_LIT) &&
            gives_name(init->value, sym)) {
            return true;
        }
    }
    return false;
}

/* The local object that the statement s gives the value of the name sym, or
   NULL. */
static const struct escape_local *given_by(const struct escape_walk *w,
                                           const struct stmt *s,
                                           const struct symbol *sym)
{
    const struct escape_local *r;

    if (s->kind == STMT_ASSIGN && s->as.assign.op == TOKEN_ASSIGN) {
        return gives_name(s->as.assign.value, sym)
                   ? sure_owner(w, s->as.assign.target)
                   : NULL;
    }
    if (s->kind != STMT_LET || s->as.let.symbol == NULL ||
        s->as.let.otherwise != NULL || s->as.let.value == NULL ||
        s->as.let.value->kind != EXPR_STRUCT_LIT ||
        !gives_name(s->as.let.value, sym)) {
        return NULL;
    }
    r = find(w, s->as.let.symbol);
    return r != NULL && !r->loose && !has_way(w, r) ? r : NULL;
}

static bool visit_quiet(void *data, const struct expr *e)
{
    bool *quiet = data;

    switch (e->kind) {
    case EXPR_CALL:
    case EXPR_ALLOC:
    case EXPR_DELETE:
    case EXPR_FORMAT:
    case EXPR_FN:
        *quiet = false;
        return false;
    case EXPR_UNARY:
        *quiet = *quiet && e->as.unary.op != TOKEN_STAR;
        return *quiet;
    default:
        return *quiet;
    }
}

/* Whether the statement s surely leaves every `own` place and the name sym as
   they are: no call, and no `=` but one to a plain field or another name. */
static bool is_quiet(const struct stmt *s, const struct symbol *sym)
{
    bool quiet = true;
    struct ast_visitor v = {visit_quiet, NULL, NULL, NULL};

    if (s->kind != STMT_EXPR && s->kind != STMT_ASSIGN &&
        s->kind != STMT_CONST &&
        !(s->kind == STMT_LET && s->as.let.otherwise == NULL)) {
        return false;
    }
    if (s->kind == STMT_ASSIGN) {
        const struct expr *to = s->as.assign.target;
        if ((to->kind != EXPR_NAME && to->kind != EXPR_FIELD) ||
            sema_is_own_place(to) || sema_struct_of(to->type) == to->type ||
            (to->kind == EXPR_NAME && to->symbol == sym)) {
            return false;
        }
    }
    v.data = &quiet;
    ast_walk_stmt(&v, s);
    return quiet;
}

/* Whether the name of e surely holds an object that a teardown deletes. `none`,
   `""` and an empty slice may go to two places. */
static bool is_deleted(const struct escape_walk *w, const struct expr *e)
{
    const struct escape_local *r =
        e->kind == EXPR_NAME ? find(w, e->symbol) : NULL;

    return r != NULL &&
           ((e->type->kind == TYPE_POINTER && !types_is_nullable(e->type)) ||
            (r->fresh && is_view(under_none(e->type)) &&
             !ptr_set_has(&w->rebound, e->symbol)));
}

/* The statement before this one that gave the value of the name e to a local
   object, which *owner gets, or NULL. DESIGN: the object deletes the value, by
   `M-9` of docs/v2-spec.md. The check reads the statements of one block alone
   and stops at the first that may change the place or the name, so it refuses
   no program that takes the value back or gives it on another path. */
static const struct stmt *given_before(const struct escape_walk *w,
                                       const struct expr *e,
                                       const struct escape_local **owner)
{
    size_t i;

    e = under_casts(e);
    if (w->block == NULL || w->deferring > 0 || !is_deleted(w, e)) {
        return NULL;
    }
    for (i = w->stmt; i > 0; i--) {
        const struct stmt *s = w->block->stmts[i - 1];
        *owner = given_by(w, s, e->symbol);
        if (*owner != NULL) {
            return s;
        }
        if (!is_quiet(s, e->symbol)) {
            return NULL;
        }
    }
    return NULL;
}

/* A `return` of e, a name whose value a local object owns. */
static void check_given(struct escape_walk *w, const struct expr *e)
{
    const struct escape_local *owner = NULL;
    const struct stmt *s = e != NULL ? given_before(w, e, &owner) : NULL;
    const struct name *n;

    if (s == NULL || w->quiet) {
        return;
    }
    n = &owner->symbol->name;
    e = under_casts(e);
    sema_check_at(w->c, NAME_ESCAPING_LOCAL, e->pos,
                  "`%.*s` owns `%.*s` from line %d and ends at line %d, make "
                  "`%.*s` with `alloc`",
                  (int)n->length, n->text, (int)e->symbol->name.length,
                  e->symbol->name.text, s->pos.line, owner->ends,
                  (int)n->length, n->text);
}

/* The `own` field of the literal value that the name sym stands at, but for
   the field except, or NULL. */
static const struct name *field_given(const struct expr *value,
                                      const struct symbol *sym, size_t except)
{
    size_t i;

    for (i = 0; i < value->as.struct_lit.field_count; i++) {
        const struct field_init *init = &value->as.struct_lit.fields[i];
        const struct expr *e = under_casts(init->value);
        if (i != except && is_own_field(value->type, &init->name) &&
            e->kind == EXPR_NAME && e->symbol == sym) {
            return &init->name;
        }
    }
    return NULL;
}

/* A literal that has one name at two `own` fields. A `destruct` of its type may
   empty one of them. */
static void check_twice(struct escape_walk *w, const struct expr *value)
{
    size_t i;

    for (i = 1; i < value->as.struct_lit.field_count && !w->quiet; i++) {
        const struct field_init *init = &value->as.struct_lit.fields[i];
        const struct expr *e = under_casts(init->value);
        const struct name *first;
        if (has_destruct(value->type) || e->kind != EXPR_NAME ||
            !is_deleted(w, e) || !is_own_field(value->type, &init->name)) {
            continue;
        }
        first = field_given(value, e->symbol, i);
        if (first != NULL) {
            sema_check_at(w->c, NAME_ESCAPING_LOCAL, e->pos,
                          "`%.*s` owns `%.*s`, so `%.*s` cannot own it",
                          (int)first->length, first->text,
                          (int)e->symbol->name.length, e->symbol->name.text,
                          (int)init->name.length, init->name.text);
            return;
        }
    }
}

/* The `=` s gives an `own` field of a local object a name that another `own`
   field of it has got before in the block. DESIGN: the teardown deletes the
   object twice then. A program may empty one of the two later, so a later `=`
   to an `own` place and a later call with a way to the object end the check. */
static void check_second_owner(struct escape_walk *w, const struct stmt *s)
{
    const struct expr *target = s->as.assign.target;
    const struct expr *e = under_casts(s->as.assign.value);
    const struct escape_local *owner = sure_owner(w, target);
    const struct escape_local *before = NULL;
    const struct stmt *first;
    struct text one = {0};
    struct text two = {0};

    if (w->quiet || owner == NULL || owner->depth != w->depth ||
        target->kind != EXPR_FIELD || e->kind != EXPR_NAME) {
        return;
    }
    first = given_before(w, e, &before);
    if (first == NULL || before != owner || first->kind != STMT_ASSIGN ||
        first->as.assign.target->kind != EXPR_FIELD ||
        under_casts(first->as.assign.value)->kind != EXPR_NAME ||
        same_path(w, first->as.assign.target, target) ||
        frees_later(w, index_of(w, owner), NULL)) {
        return;
    }
    write_expr(&one, first->as.assign.target);
    write_expr(&two, target);
    sema_check_at(w->c, NAME_ESCAPING_LOCAL, e->pos,
                  "`%s` owns `%.*s` from line %d, so `%s` cannot own it",
                  text_cstr(&one), (int)e->symbol->name.length,
                  e->symbol->name.text, first->pos.line, text_cstr(&two));
    text_free(&one);
    text_free(&two);
}

/* The value e leaves its function through a `return` or a `fail`. DESIGN: a
   function literal leaves to the function that calls it, which may hand the
   value on to any place. So it gives no reference to a local of the function
   around it either. A part of a locked value may go to a function that has a
   part of that value already, since its result counts as one. `fail e;` hands on
   the error of a `catch` by its name alone, by `E-7`: the handler deletes the
   error at every other exit, that of `fail e as *Error` among them. */
static void walk_leaving(struct escape_walk *w, const struct expr *e,
                         bool fails)
{
    size_t given = w->c->diags->count;
    const struct reach *held;
    struct origin o;

    walk_expr(w, e);
    o = value_of(w, e);
    /* A `return` that may hold both names the local, which has a line where it
       ends. The walk may have refused the value already, as in
       `return W { p: mk(1).at() }.get();`. */
    held = deepest_local(w, o);
    if (held == NULL && w->c->diags->count == given) {
        held = deepest(w, o);
    }
    if (held != NULL) {
        refuse_local(w, e, held, false, false);
    } else if (o.count > 0) {
        return;
    } else if (locked_by(w, o) > 0 && locked_by(w, o) != w->hands &&
               depth_of(w, locked_by(w, o)) < w->entered) {
        refuse_locked(w, e, locked_by(w, o), NULL);
    } else if (of_caught(w, o) && !(fails && e->kind == EXPR_NAME &&
                                    e->symbol != NULL && e->symbol->caught)) {
        refuse_lent(w, e->pos, o, NULL);
    }
}

/* DESIGN: a `yield` gives its value to the expression of the handler,
   which stands outside the handler's block. A reference to a local of
   that block outlives it. One to a local outside the handler goes on
   with the value of the call. */
static void walk_yield(struct escape_walk *w, const struct stmt *s)
{
    const struct reach *held;
    struct origin o;

    walk_expr(w, s->as.yielded);
    o = value_of(w, s->as.yielded);
    held = deepest(w, o);
    if (w->handler < 0) {
        return;
    }
    if (held != NULL && reach_depth(w, held) >= w->handler) {
        refuse_local(w, s->as.yielded, held, false,
                     false);
    } else if (of_caught(w, o) && depth_of(w, o.lent) >= w->handler) {
        refuse_lent(w, s->as.yielded->pos, o, NULL);
    }
}

static void walk_stmt(struct escape_walk *w, const struct stmt *s)
{
    struct escape_local *object;
    const struct escape_local *r;
    size_t given;
    size_t i;

    if (s == NULL) {
        return;
    }
    given = w->given_count;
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
        object = s->as.assign.op == TOKEN_ASSIGN &&
                         under_casts(s->as.assign.value)->kind == EXPR_NAME
                     ? object_of(w, s->as.assign.value)
                     : NULL;
        if (object != NULL) {
            hand_on(w, object, holders_of(w, s->as.assign.target));
        } else {
            walk_expr(w, s->as.assign.value);
        }
        if (s->as.assign.op == TOKEN_ASSIGN) {
            /* The store may change what the value reads. */
            bool another = gives_another(w, s);
            r = place_local(w, s->as.assign.target);
            if (r != NULL) {
                forget_near(w, index_of(w, r), 0, no_origin);
            }
            check_store(w, s->as.assign.target, s->as.assign.value);
            if (another) {
                take_out(w, s->as.assign.target);
                check_second_owner(w, s);
            }
        }
        return;
    case STMT_IF:
        for (i = 0; i < s->as.if_chain.count; i++) {
            walk_expr(w, s->as.if_chain.branches[i].cond);
            walk_block(w, s->as.if_chain.branches[i].body, true);
        }
        walk_block(w, s->as.if_chain.else_body, true);
        join_branches(w, given);
        return;
    case STMT_WHILE:
        enter_loop(w);
        walk_expr(w, s->as.loop.cond);
        walk_block(w, s->as.loop.body, true);
        join_branches(w, given);
        leave_loop(w, given);
        return;
    case STMT_FOR:
        walk_for(w, s);
        return;
    case STMT_DEFER:
        w->deferring++;
        walk_stmt(w, s->as.deferred);
        w->deferring--;
        return;
    case STMT_FAIL:
        /* DESIGN: `fail` with a text makes an error of it before any teardown
           runs. `Error.of_copy` copies the bytes of a `str`,
           `Error.of_format` writes new ones, and those that `Error.new`
           keeps are of a literal. So no reference leaves with it, and an
           error object that the program made is checked. */
        if (s->as.fail.make != NULL) {
            walk_expr(w, s->as.fail.value);
        } else {
            walk_leaving(w, s->as.fail.value, true);
        }
        return;
    case STMT_SWITCH:
        walk_expr(w, s->as.switch_stmt.value);
        walk_arms(w, s->as.switch_stmt.arms, s->as.switch_stmt.count);
        walk_arm(w, s->as.switch_stmt.otherwise);
        join_branches(w, given);
        return;
    case STMT_ASSERT:
        walk_expr(w, s->as.assertion.cond);
        return;
    case STMT_RETURN:
        walk_leaving(w, s->as.return_value, false);
        check_given(w, s->as.return_value);
        return;
    case STMT_YIELD:
        walk_yield(w, s);
        return;
    case STMT_BLOCK:
        walk_block(w, s->as.block, true);
        join_branches(w, given);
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
    bool if_let = w->if_let;
    const struct block *block = w->block;
    size_t stmt = w->stmt;
    size_t taken = w->taken_count;
    size_t given = w->given_count;
    struct frame here = {.block = b, .up = w->frame_now};
    size_t i;

    if (b == NULL) {
        return;
    }
    if (deep) {
        w->depth++;
    }
    w->ends = b->end.line;
    here.depth = w->depth;
    w->frame_now = &here;
    for (i = 0; i < b->count; i++) {
        w->if_let = b->if_let && i == 0;
        w->block = b;
        w->stmt = i;
        here.stmt = i;
        walk_stmt(w, b->stmts[i]);
    }
    if (deep) {
        close_branch(w, given,
                     b->count > 0 ? branch_end(b->stmts[b->count - 1])
                                  : ENDS_ON);
    }
    give_back(w, taken);
    w->frame_now = here.up;
    w->block = block;
    w->stmt = stmt;
    w->if_let = if_let;
    w->ends = ends;
    if (deep) {
        w->depth--;
    }
}

/* The parts of a body that make a value read before its `=`. */
struct finder {
    struct escape_walk *w;
    bool deferring;
};

static bool find_stmt(void *data, const struct stmt *s);

static bool find_expr(void *data, const struct expr *e)
{
    struct finder *f = data;
    struct ast_visitor v = {find_expr, find_stmt, NULL, NULL};

    v.data = f;
    if (e->kind == EXPR_NAME && f->deferring && e->symbol != NULL) {
        ptr_set_add(&f->w->deferred, e->symbol);
    }
    if (e->kind == EXPR_FN) {
        f->w->delayed = f->w->delayed || !e->as.fn->is_format;
        ast_walk_block(&v, e->as.fn->body);
    }
    return true;
}

static bool find_stmt(void *data, const struct stmt *s)
{
    struct finder *f = data;
    struct ast_visitor v = {find_expr, find_stmt, NULL, NULL};

    v.data = f;
    if (s->kind == STMT_WHILE || s->kind == STMT_FOR) {
        f->w->repeats = true;
    }
    if (s->kind == STMT_ASSIGN && s->as.assign.target->kind == EXPR_NAME &&
        s->as.assign.target->symbol != NULL) {
        ptr_set_add(&f->w->rebound, s->as.assign.target->symbol);
    }
    if (s->kind == STMT_DEFER) {
        struct stmt *deferred = s->as.deferred;
        struct block one = {0};
        bool deferring = f->deferring;
        one.stmts = &deferred;
        one.count = 1;
        f->w->delayed = true;
        f->deferring = true;
        ast_walk_block(&v, &one);
        f->deferring = deferring;
        return false;
    }
    return true;
}

/* One pass over the body of it. */
static void pass_over(struct escape_walk *w, const struct item *it, bool quiet)
{
    size_t i;

    for (i = 0; i < w->count; i++) {
        free(w->locals[i].parts);
    }
    arena_free(w->pass);
    w->count = 0;
    w->taken_count = 0;
    w->given_count = 0;
    w->loop_count = 0;
    w->quiet = quiet;
    w->changed = false;
    walk_function(w, it);
}

/* The parameter param of the function s, with the fields of the path p, as the
   source of s writes them. */
static void write_part(struct text *out, const struct symbol *s, size_t param,
                       const struct fact_path *p)
{
    const struct item *it = s->item;
    const struct type *t = s->type->params[param];
    size_t extra = it != NULL && it->has_self ? 1 : 0;
    size_t i;

    if (param < extra) {
        text_append(out, "self");
    } else if (it != NULL) {
        const struct name *n = &it->params[param - extra].name;
        text_append_bytes(out, n->text, n->length);
    } else {
        text_append_bytes(out, s->params[param].text, s->params[param].length);
    }
    for (i = 0; i < p->count; i++) {
        const struct fact_step *step = &p->steps[i];
        while (t != NULL && (t->kind == TYPE_OPTIONAL ||
                             t->kind == TYPE_POINTER)) {
            t = t->element;
        }
        if (step->of != NULL) {
            const struct name *n = &step->of->fields[step->index].name;
            text_appendf(out, ".%.*s", (int)n->length, n->text);
            t = step->of->fields[step->index].type;
        } else if (step->index > 0) {
            bool tuple = t != NULL && t->kind == TYPE_TUPLE;
            text_appendf(out, tuple ? ".%u" : "[%u]",
                         (unsigned)step->index - 1);
            t = tuple && step->index <= t->param_count
                    ? t->params[step->index - 1]
                    : t != NULL ? t->element : NULL;
        } else {
            text_append(out, "[...]");
            t = t != NULL ? t->element : NULL;
        }
    }
}

/* What to do about l. DESIGN: a parameter or a module variable may lead to the
   local after the function ends, so no `defer` of the function may delete the
   object. A local of a block around ends first where the object stands before
   it. */
static void write_leak_advice(struct text *out, const struct escape_walk *w,
                              const struct sema_leak *l)
{
    const struct escape_local *held = find(w, l->local);
    const struct escape_local *into =
        l->into != NULL ? find(w, l->into) : NULL;
    enum type_kind kind = l->local->type->kind;
    const struct name *n = &l->local->name;

    if (held != NULL && into != NULL) {
        struct reach r = {.local = index_of(w, held), .made = l->made};
        write_alloc_advice(out, w, &r, index_of(w, into));
    } else if (kind == TYPE_CLASS || kind == TYPE_STRUCT ||
               kind == TYPE_ARRAY) {
        text_appendf(out, ", make `%.*s` with `alloc`", (int)n->length,
                     n->text);
    } else if (!l->local->caught) {
        text_appendf(out, ", put `%.*s` in an object of `alloc`",
                     (int)n->length, n->text);
    }
}

/* Report the leaks l of a function, but for one whose place or whose reference
   has a diagnostic from index first on. */
static void report_leaks(const struct escape_walk *w, const struct sema_leak *l,
                         size_t first)
{
    static const struct fact_path no_steps;
    struct checker *c = w->c;

    for (; l != NULL; l = l->next) {
        const struct name *local = l->local != NULL ? &l->local->name : NULL;
        const struct symbol *by = l->by;
        struct text made = {0};
        struct text part = {0};
        struct text advice = {0};
        size_t i;

        /* One mistake gets one message, at the reference or where it goes. */
        for (i = first; i < c->diags->count &&
                        c->diags->items[i].line != l->at->pos.line &&
                        (l->made == NULL ||
                         c->diags->items[i].line != l->made->pos.line);) {
            i++;
        }
        if (i < c->diags->count) {
            continue;
        }
        if (l->made != NULL) {
            write_expr(&made, l->made);
        }
        if (local == NULL) {
            const struct name *n =
                by->item != NULL ? &by->item->name : &by->name;
            write_part(&part, w->top->symbol, l->lent, &no_steps);
            sema_check_at(c, NAME_ESCAPING_LOCAL, l->at->pos,
                          "`%s` is not marked `keep`, so `%.*s` cannot store "
                          "it", text_cstr(&part), (int)n->length, n->text);
        } else if (by == NULL) {
            write_value(&part, l->at);
            sema_check_at(c, NAME_ESCAPING_LOCAL, l->at->pos,
                          "`%s` may hold `&%s`, which a call was given, and "
                          "the local `%.*s` ends at line %d",
                          text_cstr(&part), text_cstr(&made),
                          (int)local->length, local->text, l->ends);
        } else {
            const struct name *n =
                by->item != NULL ? &by->item->name : &by->name;
            write_part(&part, by, l->param, &l->from);
            write_leak_advice(&advice, w, l);
            sema_check_at(c, NAME_ESCAPING_LOCAL, l->at->pos,
                          "`%s%s%.*s` stores `%s`, which is `&%s`, and `%.*s` "
                          "ends at line %d%s",
                          by->home != NULL ? by->home->module : "",
                          by->home != NULL ? "." : "", (int)n->length, n->text,
                          text_cstr(&part), text_cstr(&made),
                          (int)local->length, local->text, l->ends,
                          text_cstr(&advice));
        }
        text_free(&made);
        text_free(&part);
        text_free(&advice);
    }
}

void sema_check_escapes(struct checker *c, const struct item *it,
                        const struct sema_leak *leaks, size_t first)
{
    struct escape_walk w;
    struct arena pass = {0};
    struct arena kept = {0};
    struct finder f = {&w, false};
    struct ast_visitor v = {find_expr, find_stmt, NULL, NULL};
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
    w.top = it;
    w.handler = -1;
    w.pass = &pass;
    w.kept = &kept;
    v.data = &f;
    ast_walk_block(&v, it->body);
    /* DESIGN: a body without a loop, a function literal and a `defer` reads
       no value before its `=` stands, so one pass is enough. Any other body
       is walked without messages until a pass finds no late store, and then
       once more with them. Every list only grows, so this ends. */
    if (w.repeats || w.delayed) {
        do {
            pass_over(&w, it, true);
        } while (w.changed);
    }
    pass_over(&w, it, false);
    report_leaks(&w, leaks, first);
    for (i = 0; i < w.count; i++) {
        free(w.locals[i].parts);
    }
    for (i = 0; i < w.loop_known; i++) {
        free(w.loops[i].items);
    }
    for (i = 0; i < w.loose_count; i++) {
        free(w.loose[i].items);
    }
    free(w.loops);
    free(w.loose);
    free(w.around);
    free(w.taken);
    free(w.given);
    ptr_set_free(&w.deferred);
    ptr_set_free(&w.rebound);
    ptr_set_free(&w.told);
    arena_free(&pass);
    arena_free(&kept);
    free(w.locals);
}
