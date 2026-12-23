/* The walk that finds the ways a part of a function gives a local or a
   parameter another value, which the narrowing of `S-14` rests on. */

#include <stddef.h>

#include "sema_checker.h"

/* DESIGN: one walk answers for every place that narrows a name or keeps a
   narrowing: the whole function, a loop, the statements after a `defer` and
   the block of an `if let`. It runs before the names it passes have
   symbols, so it follows the scopes itself. A binding of the
   same name hides the symbol from there to the end of its block. A block
   inside an expression, the handler of a `catch`, belongs to the part that
   holds the expression. */
struct change_walk {
    const struct symbol *sym;
    struct name_changes *found;
    bool in_closure;
    /* The name means sym where the walk stands. */
    bool visible;
    /* The walk met the binding of sym itself. */
    bool declared;
};

static void in_block(struct change_walk *w, const struct block *b);
static void in_stmt(struct change_walk *w, const struct stmt *s);

static bool names_it(const struct change_walk *w, const struct expr *e)
{
    return w->visible && e != NULL && e->kind == EXPR_NAME &&
           types_same_name(&e->as.name, &w->sym->name);
}

static bool same_pos(struct pos a, struct pos b)
{
    return a.line == b.line && a.column == b.column;
}

/* A binding of name at pos, which holds from here to the end of the scope
   the walk is in. */
static void bind(struct change_walk *w, const struct name *name,
                 struct pos pos)
{
    if (types_same_name(name, &w->sym->name)) {
        w->visible = same_pos(pos, w->sym->pos);
        w->declared = w->declared || w->visible;
    }
}

static void bind_list(struct change_walk *w, const struct binding *names,
                      size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        bind(w, &names[i].name, names[i].pos);
    }
}

static bool visit_expr(void *data, const struct expr *e);

static void in_expr(struct change_walk *w, const struct expr *e)
{
    struct ast_visitor v = {visit_expr, NULL, NULL, NULL};

    v.data = w;
    ast_walk_expr(&v, e);
}

/* The body of an anonymous function. A pointer it takes to the name may
   write `none` as well as an assignment does, since the body sees the name
   with its declared type. */
static void in_fn(struct change_walk *w, const struct item *fn)
{
    bool visible = w->visible;
    bool in_closure = w->in_closure;
    size_t i;

    w->in_closure = true;
    for (i = 0; i < fn->param_count; i++) {
        bind(w, &fn->params[i].name, fn->params[i].pos);
    }
    in_block(w, fn->body);
    w->in_closure = in_closure;
    w->visible = visible;
}

static void in_handler(struct change_walk *w, const struct handler *h)
{
    bool visible = w->visible;

    bind(w, &h->name, h->pos);
    in_block(w, h->body);
    w->visible = visible;
}

static bool visit_expr(void *data, const struct expr *e)
{
    struct change_walk *w = data;
    size_t i;

    if (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_AMP &&
        names_it(w, e->as.unary.operand)) {
        w->found->address_taken = true;
        w->found->by_closure = w->found->by_closure || w->in_closure;
    }
    if (e->kind == EXPR_FN && e->as.fn != NULL) {
        in_fn(w, e->as.fn);
    }
    if (e->kind == EXPR_CALL && e->as.call.handler.body != NULL) {
        in_expr(w, e->as.call.callee);
        for (i = 0; i < e->as.call.arg_count; i++) {
            in_expr(w, e->as.call.args[i]);
        }
        in_handler(w, &e->as.call.handler);
        return false;
    }
    return true;
}

/* `if let m = e { } else { }` as sema_if_let_none rewrites it, a block of a
   `let` and an `if`. The source gives the `else` no m, so a name in it
   means what it meant before the block. The test stands at the position of
   m, which no `if` of a source does. */
static bool in_if_let(struct change_walk *w, const struct block *b)
{
    bool visible = w->visible;
    const struct stmt *test;

    if (b->count != 2 || b->stmts[0]->kind != STMT_LET ||
        b->stmts[1]->kind != STMT_IF ||
        !same_pos(b->stmts[1]->as.if_chain.branches[0].cond->pos,
                  b->stmts[0]->as.let.name_pos)) {
        return false;
    }
    test = b->stmts[1];
    in_stmt(w, b->stmts[0]);
    in_expr(w, test->as.if_chain.branches[0].cond);
    in_block(w, test->as.if_chain.branches[0].body);
    w->visible = visible;
    in_block(w, test->as.if_chain.else_body);
    return true;
}

static void in_for(struct change_walk *w, const struct stmt *s)
{
    bool visible = w->visible;

    in_expr(w, s->as.for_loop.low);
    in_expr(w, s->as.for_loop.high);
    in_expr(w, s->as.for_loop.step);
    /* The checker writes the collection into the start of its walk. */
    in_expr(w, s->as.for_loop.hooks.start != NULL ? s->as.for_loop.hooks.start
                                                  : s->as.for_loop.over);
    bind_list(w, s->as.for_loop.names, s->as.for_loop.name_count);
    in_block(w, s->as.for_loop.body);
    w->visible = visible;
}

static void in_switch(struct change_walk *w, const struct stmt *s)
{
    bool visible = w->visible;
    size_t i;
    size_t j;

    in_expr(w, s->as.switch_stmt.value);
    for (i = 0; i < s->as.switch_stmt.count; i++) {
        const struct switch_arm *arm = &s->as.switch_stmt.arms[i];
        if (s->as.switch_stmt.if_let) {
            bind(w, &arm->values[0]->as.name, arm->pos);
        } else {
            for (j = 0; j < arm->value_count; j++) {
                in_expr(w, arm->values[j]);
            }
        }
        in_stmt(w, arm->body);
        w->visible = visible;
    }
    in_stmt(w, s->as.switch_stmt.otherwise);
}

static void in_stmt(struct change_walk *w, const struct stmt *s)
{
    size_t i;

    if (s == NULL) {
        return;
    }
    switch (s->kind) {
    case STMT_LET:
    case STMT_CONST:
        in_expr(w, s->as.let.value);
        in_block(w, s->as.let.otherwise);
        if (s->as.let.name_count > 0) {
            bind_list(w, s->as.let.names, s->as.let.name_count);
        } else {
            bind(w, &s->as.let.name, s->as.let.name_pos);
        }
        return;
    case STMT_EXPR:
        in_expr(w, s->as.expr);
        return;
    /* A compound assignment changes the value that the name holds, and
       never gives it `none`. */
    case STMT_ASSIGN:
        if (names_it(w, s->as.assign.target) &&
            s->as.assign.op == TOKEN_ASSIGN) {
            if (w->in_closure) {
                w->found->by_closure = true;
            } else {
                w->found->assigned = true;
            }
        }
        in_expr(w, s->as.assign.target);
        in_expr(w, s->as.assign.value);
        return;
    case STMT_IF:
        for (i = 0; i < s->as.if_chain.count; i++) {
            in_expr(w, s->as.if_chain.branches[i].cond);
            in_block(w, s->as.if_chain.branches[i].body);
        }
        in_block(w, s->as.if_chain.else_body);
        return;
    case STMT_WHILE:
        in_expr(w, s->as.loop.cond);
        in_block(w, s->as.loop.body);
        return;
    case STMT_FOR:
        in_for(w, s);
        return;
    case STMT_DEFER:
        in_stmt(w, s->as.deferred);
        return;
    case STMT_FAIL:
        in_expr(w, s->as.fail.value);
        return;
    case STMT_SWITCH:
        in_switch(w, s);
        return;
    case STMT_ASSERT:
        in_expr(w, s->as.assertion.cond);
        return;
    case STMT_RETURN:
        in_expr(w, s->as.return_value);
        return;
    case STMT_YIELD:
        in_expr(w, s->as.yielded);
        return;
    case STMT_BLOCK:
        in_block(w, s->as.block);
        return;
    case STMT_BREAK:
    case STMT_CONTINUE:
        return;
    }
}

static void in_block(struct change_walk *w, const struct block *b)
{
    bool visible = w->visible;
    size_t i;

    if (b == NULL || in_if_let(w, b)) {
        return;
    }
    for (i = 0; i < b->count; i++) {
        in_stmt(w, b->stmts[i]);
    }
    w->visible = visible;
}

void sema_name_changes(struct checker *c, const struct symbol *sym,
                       const struct block *b, struct name_changes *found)
{
    struct change_walk w = {sym, found, false, false, false};

    /* An inner variable may hide sym where b begins. */
    w.visible = sema_lookup(c, &sym->name) == sym;
    in_block(&w, b);
}

/* Add to found the ways the whole function of sym changes it. False when
   the walk does not meet the binding of sym. */
static bool changes_in_function(const struct symbol *sym,
                                struct name_changes *found)
{
    struct change_walk w = {sym, found, false, false, false};

    if (sym->frame == NULL) {
        return false;
    }
    w.visible = sym->kind == SYMBOL_PARAM;
    in_block(&w, sym->frame->body);
    return sym->kind == SYMBOL_PARAM || w.declared;
}

/* DESIGN: a closure may run at any call, and a write through a pointer
   to the variable at any statement, so the checker cannot see where the
   value changes. A name that a closure of its function assigns, or whose
   address the function takes, is therefore never narrowed there. The walk
   covers the whole body, since a loop runs what stands below a read before
   the next one. A symbol whose binding the walk does not find counts as
   one that changes. */
bool sema_changes_unseen(struct symbol *sym)
{
    if (!sym->changes_known) {
        struct name_changes found = {0};
        bool met = changes_in_function(sym, &found);
        sym->changes_known = true;
        sym->changes_unseen = found.by_closure || found.address_taken || !met;
    }
    return sym->changes_unseen;
}

bool sema_ever_changes(const struct symbol *sym)
{
    struct name_changes found = {0};

    return !changes_in_function(sym, &found) || found.assigned ||
           found.by_closure || found.address_taken;
}
