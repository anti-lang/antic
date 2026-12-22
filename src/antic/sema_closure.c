/* The anonymous functions and closures: the type of an anonymous
   function from its target, the check of its body as a function of its
   own, what it captures and how, and a closure that would outlive what it
   captures. */

#include <string.h>

#include "alloc.h"
#include "sema_checker.h"

/* The named function whose body is checked, around every anonymous
   function that stands in it. NULL outside a function. */
const struct item *sema_named_function(const struct checker *c)
{
    const struct item *it = c->ctx.function;

    while (it != NULL && it->enclosing != NULL) {
        it = it->enclosing;
    }
    return it;
}

/* Whether what is checked now is checked as part of the module whose path
   is the length bytes of text. A copy of a generic of a library is checked
   as part of the module of its generic, which the home of the function
   names, and anything else as part of the module the checker reads. */
bool sema_checks_as_part_of(const struct checker *c, const char *text,
                            size_t length)
{
    const struct item *named = sema_named_function(c);

    if (named != NULL && named->home_module != NULL) {
        return strlen(named->home_module) == length &&
               memcmp(named->home_module, text, length) == 0;
    }
    return c->module_name.length == length &&
           memcmp(c->module_name.text, text, length) == 0;
}

/* Add sym to the captures of the anonymous function it, unless it is
   there already.
   DESIGN: the list lives in the arena, as the item does. A copy of a
   generic and an item read from a library file hold a list of the arena
   as well, so realloc can grow none of them, and a list of the heap had
   no owner to free it. A grown list leaves the old one in the arena. */
static void capture_in(struct checker *c, struct item *it,
                       struct symbol *sym)
{
    size_t i;

    for (i = 0; i < it->capture_count; i++) {
        if (it->captures[i] == sym) {
            return;
        }
    }
    if (it->capture_count == it->capture_capacity) {
        size_t capacity = it->capture_capacity == 0 ? 4
                                                    : it->capture_capacity * 2;
        struct symbol **grown =
            types_alloc_array(c->arena, capacity, sizeof *grown);

        if (it->capture_count > 0) {
            memcpy(grown, it->captures,
                   it->capture_count * sizeof *grown);
        }
        it->captures = grown;
        it->capture_capacity = capacity;
    }
    it->captures[it->capture_count++] = sym;
}

bool sema_reads_in_place(const struct checker *c, const struct symbol *sym)
{
    const struct item *it = c->ctx.function;

    while (it != NULL && it != sym->frame && it->is_format) {
        it = it->enclosing;
    }
    return it == sym->frame;
}

/* DESIGN: a variable an anonymous function names from another frame is
   captured by reference. The variable then lives in memory. Every
   anonymous function between the one that names it and its frame
   captures it as well. A closure made inside a closure then finds the
   address in the context of the one around it. */
void sema_capture(struct checker *c, struct symbol *sym)
{
    struct item *it;

    sym->address_taken = true;
    /* DESIGN: the function of an `f"..."` runs while the call it stands in
       does and assigns nothing, so it leaves what a check proved of the
       variable as it is. The mark is that of a closure that a program
       wrote. */
    sym->captured = sym->captured || !sema_reads_in_place(c, sym);
    for (it = c->ctx.function; it != NULL && it != sym->frame;
         it = it->enclosing) {
        capture_in(c, it, sym);
    }
}

struct type *sema_check_fn_place(struct checker *c, struct expr *e,
                                 struct type *expected)
{
    c->fn_place = e;
    return sema_check_expr(c, e, expected);
}

/* DESIGN: a parameter of function type is called, passed on as an argument
   or captured by a literal that is itself an argument, by `F-7` of
   docs/v2-spec.md, so the context behind it never outlives the call. Every
   other place of its name is refused here, unless the parent of the name
   marked the place. A comparison reads the value and hands it to nobody. A
   `worker fn` is a named function always, by `F-9`, and goes anywhere.
   Whether the name e of sym is refused. */
bool sema_refuse_fn_param(struct checker *c, const struct expr *e,
                          const struct symbol *sym)
{
    const struct type *t = sym->type;
    const struct item *it;
    bool allowed = c->callee == e || c->fn_place == e;

    if (sym->kind != SYMBOL_PARAM || t == NULL || t->kind != TYPE_FN ||
        t->worker ||
        (!t->context && (sym->frame == NULL || !sym->frame->exported))) {
        return false;
    }
    for (it = c->ctx.function; allowed && it != NULL && it != sym->frame;
         it = it->enclosing) {
        allowed = it->is_argument;
    }
    if (!allowed) {
        sema_error_at(c, e->pos, "the function parameter `%.*s` is called or "
                      "passed on", (int)sym->name.length, sym->name.text);
    }
    return !allowed;
}

/* DESIGN: C calls a function pointer without a context, so an `extern fn`
   and an `export fn` take a named function alone, by `F-11` of
   docs/v2-spec.md. A function literal is refused whether it captures or
   not, as the rule says. A function value whose parameter is one word came
   from C or goes there. Whether arg, a value of type got, is refused at a
   parameter of type param of the function callee, or of a function value
   when callee is no function. */
bool sema_refuse_c_function(struct checker *c, const struct symbol *callee,
                            const struct expr *arg, const struct type *got,
                            const struct type *param)
{
    /* `p ?? q` hands on q as it hands on p. */
    while (arg->kind == EXPR_BINARY &&
           arg->as.binary.op == TOKEN_QUESTION_QUESTION) {
        arg = arg->as.binary.right;
    }
    if ((callee != NULL && callee->kind == SYMBOL_FN && !callee->exported) ||
        param->context || param->worker || param->kind != TYPE_FN ||
        got->kind != TYPE_FN ||
        (!got->context && arg->kind != EXPR_FN)) {
        return false;
    }
    sema_error_at(c, arg->pos,
                  "a C function pointer takes a named function alone");
    return true;
}

/* The deeper of two captured variables, either of which may be NULL. */
static const struct symbol *deeper_of(const struct symbol *a,
                                      const struct symbol *b)
{
    return a == NULL || (b != NULL && b->depth > a->depth) ? b : a;
}

/* The captured variable declared deepest of the closure that the value e
   gives, or NULL when e gives none or one that captures nothing. A
   tuple or an array gives the closures of its elements, and so does an
   element of one, by T369 of docs/audit/tests-findings.md. */
const struct symbol *sema_held_deepest(const struct expr *e)
{
    const struct symbol *deepest = NULL;
    size_t i;

    if (e->kind == EXPR_NAME && e->symbol != NULL) {
        return e->symbol->holds;
    }
    if (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX) {
        const struct expr *base = e->kind == EXPR_FIELD ? e->as.field.base
                                                        : e->as.index.base;
        return base->type != NULL && base->type->kind != TYPE_POINTER &&
                       base->type->kind != TYPE_SLICE
                   ? sema_held_deepest(base)
                   : NULL;
    }
    if (e->kind == EXPR_TUPLE || e->kind == EXPR_ARRAY_LIT) {
        size_t count = e->kind == EXPR_TUPLE ? e->as.tuple.count
                                             : e->as.array_lit.count;
        for (i = 0; i < count; i++) {
            deepest = deeper_of(
                deepest, sema_held_deepest(e->kind == EXPR_TUPLE
                                               ? e->as.tuple.elements[i]
                                               : e->as.array_lit.elements[i]));
        }
        return deepest;
    }
    if (e->kind == EXPR_ARRAY_REPEAT) {
        return sema_held_deepest(e->as.array_repeat.value);
    }
    if (e->kind != EXPR_FN) {
        return NULL;
    }
    for (i = 0; i < e->as.fn->capture_count; i++) {
        deepest = deeper_of(deepest, e->as.fn->captures[i]);
    }
    return deepest;
}

/* The local at the root of the place e, through the fields and the
   elements a value holds in place, or NULL. */
static struct symbol *place_root(const struct expr *e)
{
    while (e->kind == EXPR_INDEX || e->kind == EXPR_FIELD) {
        const struct expr *base = e->kind == EXPR_INDEX ? e->as.index.base
                                                        : e->as.field.base;
        if (base->type == NULL || base->type->kind == TYPE_POINTER ||
            base->type->kind == TYPE_SLICE) {
            return NULL;
        }
        e = base;
    }
    return e->kind == EXPR_NAME ? e->symbol : NULL;
}

/* DESIGN: a closure never outlives the variables it captures. A local of
   its frame may hold one. A local declared in a block outside that of a
   captured variable would hold it after the variable is gone. The
   assignment is refused with the name of the variable. */
void sema_check_closure_lifetime(struct checker *c,
                                 const struct expr *target,
                                 const struct expr *value)
{
    const struct symbol *deepest = sema_held_deepest(value);
    struct symbol *sym = place_root(target);

    /* A tuple or an array local, and an element of one, holds a closure
       as a local of function type does, by T369 of
       docs/audit/tests-findings.md. */
    if (sym == NULL || deepest == NULL || sym->type == NULL ||
        types_plain_parts(c->types, sym->type) == sym->type) {
        return;
    }
    if (deepest->depth > sym->depth) {
        sema_error_at(c, value->pos, "`%.*s` outlives `%.*s`, which the "
                      "closure captures", (int)sym->name.length,
                      sym->name.text, (int)deepest->name.length,
                      deepest->name.text);
        return;
    }
    if (sym->holds == NULL || deepest->depth > sym->holds->depth) {
        sym->holds = deepest;
    }
}

/* The checker's state of one function body, which an anonymous function
   sets aside while its own body is checked. */
struct body_state {
    int loop_depth;
    struct handler_state handler;
    bool saw_fail;
    const struct expr *top_call;
    int deferring;
    int deferred_loops;
};

static void set_aside(struct checker *c, struct body_state *s)
{
    s->loop_depth = c->loop_depth;
    s->handler = c->handler;
    s->saw_fail = c->saw_fail;
    s->top_call = c->top_call;
    s->deferring = c->deferring;
    s->deferred_loops = c->deferred_loops;
    c->loop_depth = 0;
    memset(&c->handler, 0, sizeof c->handler);
    c->deferring = 0;
    c->deferred_loops = 0;
}

static void take_back(struct checker *c, const struct body_state *s)
{
    c->loop_depth = s->loop_depth;
    c->handler = s->handler;
    c->saw_fail = s->saw_fail;
    c->top_call = s->top_call;
    c->deferring = s->deferring;
    c->deferred_loops = s->deferred_loops;
}

/* The type of the anonymous function it, from the types it writes and
   the target where it leaves one out. NULL after an error. */
static struct type *anonymous_type(struct checker *c, struct item *it,
                                   const struct type *target)
{
    size_t shown = target != NULL
                       ? target->param_count - (target->has_out ? 1 : 0)
                       : 0;
    struct type **params = types_alloc_array(
        c->arena, it->param_count + 2, sizeof *params);
    struct type *result = sema_builtin(c, TYPE_VOID);
    size_t i;

    if (target != NULL && shown != it->param_count) {
        sema_error_at(c, it->pos, "the anonymous function takes %zu "
                      "parameter%s, and `%s` gives %zu", it->param_count,
                      it->param_count == 1 ? "" : "s", sema_tn(target), shown);
        return NULL;
    }
    for (i = 0; i < it->param_count; i++) {
        struct param *p = &it->params[i];
        if (p->keep) {
            sema_error_at(c, p->pos, "an anonymous function keeps no "
                          "parameter, and only a named one takes `keep`");
            return NULL;
        }
        if (p->type != NULL) {
            p->type->of_param = true;
            params[i] = sema_param_form(c, sema_resolve_type(c, p->type),
                                        p->pos);
        } else if (target != NULL) {
            params[i] = target->params[i];
        } else {
            sema_error_at(c, p->pos, "`%.*s` needs a type, which an "
                          "anonymous function takes from a parameter of "
                          "function type", (int)p->name.length, p->name.text);
            return NULL;
        }
        if (sema_is_error(params[i])) {
            return NULL;
        }
    }
    if (it->result != NULL) {
        result = sema_resolve_type(c, it->result);
    } else if (target != NULL) {
        result = target->has_out ? target->params[shown]->element
                 : target->may_fail ? sema_builtin(c, TYPE_VOID)
                                    : target->result;
    }
    if (sema_is_error(result)) {
        return NULL;
    }
    if (target != NULL && target->may_fail && !it->may_fail) {
        it->may_fail = true;
    }
    if (target != NULL && target->never && it->result == NULL) {
        it->never = true;
    }
    if (it->never && it->may_fail) {
        sema_error_at(c, it->pos,
                      "a function that returns `never` cannot fail");
        return NULL;
    }
    if (it->never) {
        return types_fn_never(c->types, types_fn(c->types, params,
                                                 it->param_count, result));
    }
    if (it->may_fail) {
        struct type *error = sema_error_class(c, it->pos);
        bool out = result->kind != TYPE_VOID;
        if (error == NULL) {
            return NULL;
        }
        if (out) {
            params[it->param_count] = types_pointer(c->types, result);
        }
        return types_fn_failing(c->types, params,
                                it->param_count + (out ? 1 : 0),
                                types_pointer_nullable(c->types, error), out);
    }
    return types_fn(c->types, params, it->param_count, result);
}

/* DESIGN: an anonymous function is checked as a function of its own,
   whose scope sits inside the scope where it stands. A name of the
   function around it is then found. Naming a local or a parameter of
   another frame captures it. The types come from the target, a parameter
   of function type, and never from the body. The value is an ordinary
   function when nothing is captured. A closure takes the form of two
   words. */
struct type *sema_check_anonymous(struct checker *c, struct expr *e,
                                  struct type *expected)
{
    struct item *it = e->as.fn;
    const struct type *target = NULL;
    struct body_state state;
    struct context at;
    struct context saved;
    struct scope params;
    struct symbol *sym;
    struct type *fn;
    size_t i;

    if (c->ctx.function == NULL) {
        sema_error_at(c, e->pos, "an anonymous function stands in the body "
                      "of a function");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (expected != NULL && expected->kind == TYPE_FN) {
        target = expected;
    }
    it->enclosing = c->ctx.function;
    it->is_argument = c->fn_place == e;
    it->capture_count = 0;
    fn = anonymous_type(c, it, target);
    if (fn == NULL) {
        return sema_builtin(c, TYPE_ERROR);
    }
    sym = arena_alloc(c->arena, sizeof *sym);
    sym->kind = SYMBOL_FN;
    sym->name = it->name;
    sym->pos = it->pos;
    sym->type = fn;
    sym->item = it;
    sym->may_fail = it->may_fail;
    it->symbol = sym;
    set_aside(c, &state);
    at = c->ctx;
    at.function = it;
    sema_enter(c, &at, &saved);
    c->saw_fail = false;
    c->top_call = NULL;
    sema_enter_scope(c, &params);
    for (i = 0; i < it->param_count; i++) {
        struct symbol *p =
            sema_declare(c, SYMBOL_PARAM, &it->params[i].name,
                         it->params[i].pos,
                         "`%.*s` is already declared in this block");
        if (p != NULL) {
            p->type = fn->params[i];
            it->params[i].symbol = p;
        }
    }
    sema_check_block(c, it->body);
    sema_leave_scope(c, &params);
    if (fn->never && !sema_block_returns(it->body)) {
        sema_error_at(c, it->pos, "the anonymous function returns `never` "
                      "and can reach its end");
    }
    if (sema_declared_result(c)->kind != TYPE_VOID &&
        !sema_block_returns(it->body)) {
        sema_error_at(c, it->pos, "the anonymous function can reach its end "
                      "without `return`");
    }
    if (it->may_fail && !c->saw_fail && it->may_fail_pos.line != 0) {
        diagnostics_warn(c->diags, NAME_NEVER_FAILS, it->may_fail_pos.line,
                         it->may_fail_pos.column,
                         "the anonymous function may fail and never does");
    }
    sema_leave(c, &saved);
    take_back(c, &state);
    return it->capture_count == 0 ? fn : types_fn_form(c->types, fn, true);
}
