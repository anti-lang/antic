/* The `=` that tears nothing down: one into an `own` field of `self`
   that `delete`, `destroy` or a move left dead on a path. The pass walks
   a function body once the checker has checked it, with the types, the
   symbols and the functions of the calls in place, and marks the
   statements that lowering reads. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema_checker.h"

/* DESIGN: the pass follows each path of the body in the order it runs.
   An `own` field of `self` is alive until a path deletes, destroys or
   moves it, and alive again once a path gives it a new value. Where
   paths join, a field dead on one of them is dead after the join. A loop
   body is walked twice, the second time from the join of the state
   before the loop and the one at the end of a turn. The second walk
   starts with every field the first had dead, so a mark of the first
   holds in the second as well. An anonymous function may run at any
   time, so the pass walks into none, and an `=` in one tears the old
   value down. */

/* The dead fields of one path. A field past count is alive. */
struct state {
    bool live;                      /* the path reaches the walk */
    bool *dead;
    size_t count;
};

struct loop_flow {
    struct state breaks;
    struct state turns;             /* the ends of the turns, and `continue` */
    size_t base;                    /* the pending statements of the loop */
};

/* DESIGN: a `defer` or an `undo` runs where its block is left, so the
   walk reads it at each exit with the state of that exit, and not where
   it stands. An exit runs the pending statements of every block it
   leaves, innermost first and the last declared first in each block, so
   a `defer` sees what a later one deleted. An error exit, `fail`, `try`
   and a call that hands its error to a `try` block, runs the `undo`
   statements of a block before its `defer` statements, as lowering does.
   The walk of an exit goes on from a copy of the state, which the path
   goes on without. */
struct pending {
    const struct stmt *s;           /* the statement the exit runs */
    bool undo;
    size_t block;                   /* the depth of its block */
};

struct exits {
    struct pending *items;
    size_t count;
    size_t capacity;
    size_t depth;                   /* the depth of the block walked now */
};

/* The `own` fields a path ended. The index of a field is its index in
   every state. */
struct fields {
    const struct struct_field **items;
    size_t count;
    size_t capacity;
};

struct free_walk {
    const struct symbol *self;
    struct fields *fields;
    struct state now;
    struct loop_flow *loop;
    struct state *yields;           /* the handler a `yield` leaves */
    struct state *tried;            /* the handler of the `try` block */
    struct state *fall;             /* the arm a `fallthrough` enters */
    struct exits *exits;            /* the pending statements of the walk */
    size_t yield_base;              /* the pending statements of the handler */
    size_t try_base;                /* those of the body of the `try` block */
    size_t fall_base;               /* those of the arm */
};

static void walk_block(struct free_walk *w, const struct block *b);
static void walk_stmt(struct free_walk *w, const struct stmt *s);
static void walk_expr(struct free_walk *w, const struct expr *e);
static void run_exits(struct free_walk *w, size_t base, bool failing);

static struct state state_none(void)
{
    struct state s = {false, NULL, 0};
    return s;
}

static struct state state_copy(const struct state *from)
{
    struct state s = {from->live, NULL, 0};

    if (from->count > 0) {
        s.dead = alloc_resize(NULL, from->count, sizeof *s.dead);
        memcpy(s.dead, from->dead, from->count * sizeof *s.dead);
        s.count = from->count;
    }
    return s;
}

static void state_free(struct state *s)
{
    free(s->dead);
    *s = state_none();
}

/* Replace into with from, which it takes over. */
static void state_take(struct state *into, struct state *from)
{
    state_free(into);
    *into = *from;
    *from = state_none();
}

static void state_set(struct state *s, size_t index, bool dead)
{
    if (index >= s->count) {
        s->dead = alloc_resize(s->dead, alloc_sum(index, 1),
                               sizeof *s->dead);
        memset(&s->dead[s->count], 0,
               (index + 1 - s->count) * sizeof *s->dead);
        s->count = index + 1;
    }
    s->dead[index] = dead;
}

/* The join of the path from into the path into. A field dead on one of
   the two is dead after the join. */
static void state_join(struct state *into, const struct state *from)
{
    size_t i;

    if (!from->live) {
        return;
    }
    if (!into->live) {
        state_free(into);
        *into = state_copy(from);
        return;
    }
    for (i = 0; i < from->count; i++) {
        if (from->dead[i]) {
            state_set(into, i, true);
        }
    }
}

/* The `own` field of the class behind the pointer t named name, in its
   class or a base, or NULL. An `own` field here is a pointer or a slice,
   whose buffer it owns. */
static const struct struct_field *own_field(const struct type *t,
                                            const struct name *name)
{
    const struct struct_field *f = NULL;

    if (t != NULL && t->kind == TYPE_POINTER) {
        t = t->element;
    }
    for (; t != NULL && f == NULL;
         t = t->kind == TYPE_CLASS ? t->base : NULL) {
        if (t->kind == TYPE_CLASS || t->kind == TYPE_STRUCT) {
            f = types_find_field(t, name);
        }
    }
    if (f == NULL || !f->owned || f->type == NULL ||
        (f->type->kind != TYPE_POINTER && f->type->kind != TYPE_SLICE)) {
        return NULL;
    }
    return f;
}

/* The `own` field of `self` that e names, or NULL. The checker writes a
   field of a class above as `self.super.one`, so the base is followed
   down to `self`, by T473 of docs/audit/tests-findings.md. */
static const struct struct_field *field_of(const struct free_walk *w,
                                           const struct expr *e)
{
    const struct expr *base;

    if (e->kind != EXPR_FIELD || e->symbol != NULL) {
        return NULL;
    }
    for (base = e->as.field.base;
         base->kind == EXPR_FIELD &&
         sema_name_is(&base->as.field.name, "super");
         base = base->as.field.base) {
    }
    if (base->kind != EXPR_NAME || base->symbol != w->self) {
        return NULL;
    }
    return own_field(e->as.field.base->type, &e->as.field.name);
}

/* The index of f, or the count of the fields when no path ended it. */
static size_t find(const struct fields *list, const struct struct_field *f)
{
    size_t i;

    for (i = 0; i < list->count && list->items[i] != f; i++) {
    }
    return i;
}

static bool is_dead(const struct free_walk *w, const struct struct_field *f)
{
    size_t index = find(w->fields, f);

    return index < w->now.count && w->now.dead[index];
}

static void end(struct free_walk *w, const struct struct_field *f)
{
    struct fields *list = w->fields;
    size_t index = find(list, f);

    if (index == list->count) {
        list->items = alloc_grow(list->items, &list->capacity, list->count,
                                 sizeof *list->items);
        list->items[list->count++] = f;
    }
    state_set(&w->now, index, true);
}

static void revive(struct free_walk *w, const struct struct_field *f)
{
    size_t index = find(w->fields, f);

    if (index < w->now.count) {
        w->now.dead[index] = false;
    }
}

/* A path that may not run, the right operand of `&&`, `||` and `??` and
   the access of `p?.x`: the walk joins the state before it. */
static void walk_maybe(struct free_walk *w, const struct expr *e)
{
    struct state before = state_copy(&w->now);

    walk_expr(w, e);
    state_join(&w->now, &before);
    state_free(&before);
}

/* A handler block: the error path from the state now, whose end and
   every `yield` join the path that goes on without an error. A `try`
   inside a `try` block goes to the handler of the block, as a call
   without one does there, by R016 of "Rules of 2026-10-13" and T416. */
static void walk_handler(struct free_walk *w, const struct handler *h)
{
    struct state *yields = w->yields;
    struct state given = state_none();
    struct state ok;
    size_t yield_base = w->yield_base;

    if (h->kind == HANDLE_TRY && w->tried == NULL) {
        run_exits(w, 0, true);
    }
    if (h->kind != HANDLE_BLOCK || h->body == NULL) {
        if ((h->kind == HANDLE_ENCLOSING || h->kind == HANDLE_TRY) &&
            w->tried != NULL) {
            run_exits(w, w->try_base, true);
            state_join(w->tried, &w->now);
        }
        return;
    }
    ok = state_copy(&w->now);
    w->yields = &given;
    w->yield_base = w->exits->count;
    walk_block(w, h->body);
    w->yields = yields;
    w->yield_base = yield_base;
    state_join(&ok, &w->now);
    state_join(&ok, &given);
    state_take(&w->now, &ok);
    state_free(&given);
}

/* An `own` field of `self` moves into an `own` parameter. */
static void walk_call(struct free_walk *w, const struct expr *e)
{
    const struct expr *callee = e->as.call.callee;
    /* DESIGN: `T.f(args)` keeps its callee as a field whose symbol is
       the function, and its arguments stand at the parameters of the
       function as those of a name do, by T259 of
       docs/audit/tests-findings.md. */
    const struct symbol *fn =
        callee->kind == EXPR_NAME || callee->kind == EXPR_FIELD
            ? callee->symbol
            : NULL;
    size_t i;

    walk_expr(w, callee);
    for (i = 0; i < e->as.call.arg_count && w->now.live; i++) {
        const struct expr *arg = e->as.call.args[i];
        const struct struct_field *f = field_of(w, arg);
        walk_expr(w, arg);
        if (f != NULL && sema_owned_param(fn, i)) {
            end(w, f);
        }
    }
    walk_handler(w, &e->as.call.handler);
}

/* `delete(self.f)` and `destroy(self.f)` end the field. */
static void walk_object(struct free_walk *w, const struct expr *e)
{
    const struct expr *target = e->as.object.operand;
    const struct struct_field *f;

    if (target->kind == EXPR_UNARY && target->as.unary.op == TOKEN_AMP) {
        target = target->as.unary.operand;
    }
    f = e->as.object.op != TOKEN_DUP ? field_of(w, target) : NULL;
    walk_expr(w, e->as.object.operand);
    walk_expr(w, e->as.object.from);
    if (f != NULL) {
        end(w, f);
    }
}

static bool visit_expr(void *data, const struct expr *e)
{
    struct free_walk *w = data;
    const struct struct_field *f;

    if (!w->now.live) {
        return false;
    }
    switch (e->kind) {
    case EXPR_BINARY:
        walk_expr(w, e->as.binary.left);
        if (e->as.binary.op == TOKEN_AND_AND ||
            e->as.binary.op == TOKEN_OR_OR ||
            e->as.binary.op == TOKEN_QUESTION_QUESTION) {
            walk_maybe(w, e->as.binary.right);
        } else {
            walk_expr(w, e->as.binary.right);
        }
        return false;
    case EXPR_CALL:
        walk_call(w, e);
        return false;
    case EXPR_OBJECT:
        walk_object(w, e);
        return false;
    case EXPR_OPTIONAL:
        walk_expr(w, e->as.optional.base);
        walk_maybe(w, e->as.optional.access);
        return false;
    /* The field holds `none` after `take`, which is a value of its own,
       so `=` tears down the `none` and the field is alive again. */
    case EXPR_TAKE:
        walk_expr(w, e->as.take);
        f = field_of(w, e->as.take);
        if (f != NULL) {
            revive(w, f);
        }
        return false;
    default:
        return true;
    }
}

static void walk_expr(struct free_walk *w, const struct expr *e)
{
    struct ast_visitor v = {visit_expr, NULL, NULL};

    v.data = w;
    ast_walk_expr(&v, e);
}

static void walk_let(struct free_walk *w, const struct stmt *s)
{
    walk_expr(w, s->as.let.value);
    if (s->as.let.otherwise != NULL) {
        struct state ok = state_copy(&w->now);
        walk_block(w, s->as.let.otherwise);
        state_join(&ok, &w->now);
        state_take(&w->now, &ok);
    }
    walk_handler(w, &s->as.let.guard);
}

/* DESIGN: `=` gives the field a new value. Into an `own` field of `self`
   that is dead on a path, it tears nothing down, since the old value is
   gone already and R074 tears down a live one alone. A field given the
   pointer it holds, `self.one = self.one`, loses no value either. */
static void walk_assign(struct free_walk *w, struct stmt *s)
{
    const struct expr *target = s->as.assign.target;
    const struct expr *value = s->as.assign.value;
    const struct struct_field *f = s->as.assign.op == TOKEN_ASSIGN
                                       ? field_of(w, target)
                                       : NULL;

    if (f == NULL) {
        walk_expr(w, target);
    }
    walk_expr(w, value);
    if (f == NULL || !w->now.live) {
        return;
    }
    if (is_dead(w, f) || field_of(w, value) == f) {
        s->as.assign.tears_nothing = true;
    }
    revive(w, f);
}

/* The paths of an `if`: each condition runs once those before it were
   false, and the paths of the bodies join after the statement. */
static void walk_if(struct free_walk *w, const struct stmt *s)
{
    struct state after = state_none();
    size_t i;

    for (i = 0; i < s->as.if_chain.count; i++) {
        struct state otherwise;
        walk_expr(w, s->as.if_chain.branches[i].cond);
        otherwise = state_copy(&w->now);
        walk_block(w, s->as.if_chain.branches[i].body);
        state_join(&after, &w->now);
        state_take(&w->now, &otherwise);
    }
    walk_block(w, s->as.if_chain.else_body);
    state_join(&after, &w->now);
    state_take(&w->now, &after);
}

/* The arms of a `switch` and of a `select`, each from the state before
   it. none_matched says a value may match no arm, as one of a `switch`
   on an integer or a `str` without `else` may, so the state before it
   joins the arms there. */
static void walk_arms(struct free_walk *w, const struct switch_arm *arms,
                      size_t count, const struct stmt *otherwise,
                      bool none_matched)
{
    struct state *fall = w->fall;
    size_t fall_base = w->fall_base;
    struct state before = state_copy(&w->now);
    struct state after = state_none();
    struct state fell = state_none();
    size_t i;

    w->fall = &fell;
    w->fall_base = w->exits->count;
    for (i = 0; i < count; i++) {
        struct state previous = fell;
        state_free(&w->now);
        w->now = state_copy(&before);
        fell = state_none();
        walk_expr(w, arms[i].test != NULL ? arms[i].test : arms[i].value);
        state_join(&w->now, &previous);
        state_free(&previous);
        walk_stmt(w, arms[i].body);
        state_join(&after, &w->now);
    }
    state_free(&w->now);
    w->now = state_copy(&before);
    state_join(&w->now, &fell);
    if (otherwise != NULL) {
        walk_stmt(w, otherwise);
        state_join(&after, &w->now);
    } else if (none_matched) {
        state_join(&after, &w->now);
    }
    w->fall = fall;
    w->fall_base = fall_base;
    state_take(&w->now, &after);
    state_free(&before);
    state_free(&fell);
}

/* One turn of a loop from the state now: the head that runs before the
   body, the body and the tail that runs after it. exits gets the path
   that leaves at the head or at the tail, and the loop flow the breaks
   and the ends of the turns. */
struct loop_parts {
    const struct expr *head;
    const struct expr *head_more;
    const struct block *body;
    const struct expr *tail;
    bool leaves_at_head;
    bool leaves_at_tail;
};

static void one_turn(struct free_walk *w, const struct loop_parts *p,
                     struct loop_flow *flow, struct state *exits)
{
    struct loop_flow *outer = w->loop;

    walk_expr(w, p->head);
    walk_expr(w, p->head_more);
    if (p->leaves_at_head) {
        state_join(exits, &w->now);
    }
    w->loop = flow;
    walk_block(w, p->body);
    w->loop = outer;
    state_join(&w->now, &flow->turns);
    walk_expr(w, p->tail);
    if (p->leaves_at_tail) {
        state_join(exits, &w->now);
    }
}

static void walk_loop(struct free_walk *w, const struct loop_parts *p)
{
    struct state exits = state_none();
    struct state entry;
    int walk;

    for (walk = 0; walk < 2; walk++) {
        struct loop_flow flow;
        flow.breaks = state_none();
        flow.turns = state_none();
        flow.base = w->exits->count;
        state_free(&exits);
        entry = state_copy(&w->now);
        one_turn(w, p, &flow, &exits);
        state_join(&entry, &w->now);
        state_take(&w->now, &entry);
        state_join(&exits, &flow.breaks);
        state_free(&flow.breaks);
        state_free(&flow.turns);
    }
    state_take(&w->now, &exits);
}

static void walk_while(struct free_walk *w, const struct stmt *s)
{
    struct loop_parts p;
    const struct expr *cond = s->as.loop.cond;
    bool forever = cond->kind == EXPR_BOOL && cond->as.boolean;

    memset(&p, 0, sizeof p);
    p.body = s->as.loop.body;
    if (s->kind == STMT_WHILE) {
        p.head = cond;
        p.leaves_at_head = !forever;
    } else {
        p.tail = cond;
        p.leaves_at_tail = !forever;
    }
    walk_loop(w, &p);
}

static void walk_for(struct free_walk *w, const struct stmt *s)
{
    const struct iteration *it = &s->as.for_loop.hooks;
    struct loop_parts p;

    walk_expr(w, s->as.for_loop.low);
    walk_expr(w, s->as.for_loop.high);
    walk_expr(w, s->as.for_loop.step);
    walk_expr(w, it->start != NULL ? it->start : s->as.for_loop.over);
    memset(&p, 0, sizeof p);
    p.head = it->advance;
    p.head_more = it->current;
    p.body = s->as.for_loop.body;
    p.leaves_at_head = true;
    walk_loop(w, &p);
}

/* `try { } catch e { }`: each failing call of the body reaches the
   handler with the state it has there, and the paths of the handler
   join the path of the body after the statement. */
static void walk_try(struct free_walk *w, const struct stmt *s)
{
    struct state *tried = w->tried;
    struct state *yields = w->yields;
    size_t try_base = w->try_base;
    size_t yield_base = w->yield_base;
    struct state failed = state_none();
    struct state given = state_none();
    struct state after;

    w->tried = &failed;
    w->try_base = w->exits->count;
    walk_block(w, s->as.try_block.body);
    w->tried = tried;
    w->try_base = try_base;
    after = state_copy(&w->now);
    if (failed.live && s->as.try_block.handler.body != NULL) {
        state_take(&w->now, &failed);
        w->yields = &given;
        w->yield_base = w->exits->count;
        walk_block(w, s->as.try_block.handler.body);
        w->yields = yields;
        w->yield_base = yield_base;
        state_join(&after, &w->now);
        state_join(&after, &given);
    }
    state_take(&w->now, &after);
    state_free(&failed);
    state_free(&given);
}

/* Run the pending statements above base at an exit, from a copy of the
   state now. failing marks an error exit. A deferred statement keeps the
   `defer` statements inside it in a list of its own, so each runs where
   its block in the deferred statement is left, by T413. */
static void run_exits(struct free_walk *w, size_t base, bool failing)
{
    struct free_walk inner;
    struct exits own = {NULL, 0, 0, 0};
    const struct exits *x = w->exits;
    size_t last;
    size_t start;
    size_t i;

    if (!w->now.live || x->count <= base) {
        return;
    }
    inner = *w;
    inner.now = state_copy(&w->now);
    inner.exits = &own;
    inner.loop = NULL;
    inner.yields = NULL;
    inner.tried = NULL;
    inner.fall = NULL;
    for (last = x->count; last > base && inner.now.live; last = start) {
        for (start = last; start > base && x->items[start - 1].block ==
                                               x->items[last - 1].block;
             start--) {
        }
        for (i = last; failing && i > start; i--) {
            if (x->items[i - 1].undo) {
                walk_stmt(&inner, x->items[i - 1].s);
            }
        }
        for (i = last; i > start; i--) {
            if (!x->items[i - 1].undo) {
                walk_stmt(&inner, x->items[i - 1].s);
            }
        }
    }
    state_free(&inner.now);
    free(own.items);
}

/* The path ends here, and into, when given, takes it. */
static void leave(struct free_walk *w, struct state *into)
{
    if (into != NULL) {
        state_join(into, &w->now);
    }
    state_free(&w->now);
}

static void walk_stmt(struct free_walk *w, const struct stmt *s)
{
    if (s == NULL || !w->now.live) {
        return;
    }
    switch (s->kind) {
    case STMT_LET:
    case STMT_CONST:
        walk_let(w, s);
        return;
    case STMT_EXPR:
        walk_expr(w, s->as.expr);
        if (sema_calls_never(s)) {
            leave(w, NULL);
        }
        return;
    case STMT_ASSIGN:
        walk_assign(w, (struct stmt *)s);
        return;
    case STMT_IF:
        walk_if(w, s);
        return;
    case STMT_WHILE:
    case STMT_DO_WHILE:
        walk_while(w, s);
        return;
    case STMT_FOR:
        walk_for(w, s);
        return;
    case STMT_DEFER:
    case STMT_UNDO: {
        struct exits *x = w->exits;
        x->items = alloc_grow(x->items, &x->capacity, x->count,
                              sizeof *x->items);
        x->items[x->count].s = s->as.deferred;
        x->items[x->count].undo = s->kind == STMT_UNDO;
        x->items[x->count].block = x->depth;
        x->count++;
        return;
    }
    case STMT_FAIL:
        walk_expr(w, s->as.fail.value);
        run_exits(w, 0, true);
        leave(w, NULL);
        return;
    case STMT_SWITCH:
        walk_expr(w, s->as.switch_stmt.value);
        walk_arms(w, s->as.switch_stmt.arms, s->as.switch_stmt.count,
                  s->as.switch_stmt.otherwise, !sema_switch_runs_an_arm(s));
        return;
    case STMT_SELECT:
        walk_arms(w, s->as.select.arms, s->as.select.count, NULL, false);
        return;
    case STMT_ASSERT:
        walk_expr(w, s->as.assertion.cond);
        return;
    case STMT_RETURN:
        walk_expr(w, s->as.return_value);
        run_exits(w, 0, false);
        leave(w, NULL);
        return;
    case STMT_YIELD:
        walk_expr(w, s->as.yielded);
        run_exits(w, w->yield_base, false);
        leave(w, w->yields);
        return;
    case STMT_TRY:
        walk_try(w, s);
        return;
    case STMT_BLOCK:
        walk_block(w, s->as.block);
        return;
    case STMT_SYNC:
        walk_expr(w, s->as.sync.mutex);
        walk_expr(w, s->as.sync.second);
        walk_block(w, s->as.sync.body);
        return;
    case STMT_BREAK:
    case STMT_CONTINUE:
        if (w->loop != NULL) {
            run_exits(w, w->loop->base, false);
        }
        leave(w, w->loop == NULL           ? NULL
                 : s->kind == STMT_BREAK ? &w->loop->breaks
                                         : &w->loop->turns);
        return;
    case STMT_FALLTHROUGH:
        run_exits(w, w->fall_base, false);
        leave(w, w->fall);
        return;
    }
}

/* The closing brace is an exit of the block, and never an error. */
static void walk_block(struct free_walk *w, const struct block *b)
{
    size_t base = w->exits->count;
    size_t i;

    w->exits->depth++;
    for (i = 0; b != NULL && i < b->count; i++) {
        walk_stmt(w, b->stmts[i]);
    }
    run_exits(w, base, false);
    w->exits->count = base;
    w->exits->depth--;
}

void sema_mark_dead_fields(struct checker *c, const struct item *it,
                           size_t first)
{
    struct free_walk w;
    struct fields fields = {NULL, 0, 0};
    struct exits exits = {NULL, 0, 0, 0};
    size_t i;

    /* A body with an error has types the pass cannot trust. A safety
       check before it has its types in place. */
    for (i = first; i < c->diags->count; i++) {
        if (!c->diags->items[i].warning &&
            c->diags->items[i].name == NAME_NONE) {
            return;
        }
    }
    if (it->self == NULL || it->body == NULL || c->ctx.quiet > 0) {
        return;
    }
    memset(&w, 0, sizeof w);
    w.self = it->self;
    w.fields = &fields;
    w.exits = &exits;
    w.now.live = true;
    walk_block(&w, it->body);
    state_free(&w.now);
    free(fields.items);
    free(exits.items);
}
