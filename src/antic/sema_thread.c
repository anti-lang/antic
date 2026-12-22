/* The checks of what one thread gives another: the types a worker takes and
   gives back, and the arguments of `anti.thread`. */

#include <string.h>

#include "sema_checker.h"

/* Whether t is a copy of the type name of the module, or the generic
   itself. */
static bool is_copy_of(const struct type *t, const char *module,
                       const char *name)
{
    return (t->kind == TYPE_CLASS || t->kind == TYPE_STRUCT) &&
           sema_name_is(&t->module, module) &&
           sema_name_is(t->generic != NULL ? &t->generic->name : &t->name,
                        name);
}

bool sema_is_shared(const struct type *t)
{
    return is_copy_of(t, THREAD_MODULE, THREAD_ATOMIC) ||
           is_copy_of(t, THREAD_MODULE, THREAD_LOCKED);
}

bool sema_holds_in_place(const struct type *generic)
{
    return is_copy_of(generic, THREAD_MODULE, THREAD_LOCKED);
}

static bool sendable(const struct type *t, struct ptr_set *answered);

/* Whether every type argument of the copy t is sendable. The generic
   itself, inside its own body, names its parameters, which each copy
   settles. */
static bool sendable_args(const struct type *t, struct ptr_set *answered)
{
    size_t i;

    for (i = 0; t->generic != NULL && i < t->generic->type_param_count; i++) {
        if (t->args[i] != NULL && !sendable(t->args[i], answered)) {
            return false;
        }
    }
    return true;
}

/* Whether a pointer to t is sendable: to an `Atomic`, a `Channel` or a
   `Locked` of `anti.thread`. A `Locked` may hold a collection of sendable
   elements. */
static bool sendable_pointer(const struct type *t, struct ptr_set *answered)
{
    static const char *const collections[] = {
        COLLECTION_LIST, COLLECTION_MAP, COLLECTION_SET};
    size_t i;

    if (is_copy_of(t, THREAD_MODULE, THREAD_ATOMIC)) {
        return true;
    }
    if (is_copy_of(t, THREAD_MODULE, THREAD_LOCKED) && t->generic != NULL &&
        t->args[0] != NULL) {
        for (i = 0; i < sizeof collections / sizeof *collections; i++) {
            if (is_copy_of(t->args[0], COLLECTION_MODULE, collections[i])) {
                return sendable_args(t->args[0], answered);
            }
        }
    }
    return (is_copy_of(t, THREAD_MODULE, THREAD_LOCKED) ||
            is_copy_of(t, THREAD_MODULE, THREAD_CHANNEL)) &&
           sendable_args(t, answered);
}

/* DESIGN: `K-1` of docs/v2-spec.md lists what is sendable, and every other
   type is not. A type parameter passes here, and each copy is checked with
   its argument. answered holds the aggregates met so far, all of which
   were sendable, since the walk ends at the first that is not. */
static bool sendable(const struct type *t, struct ptr_set *answered)
{
    size_t i;

    switch (t->kind) {
    case TYPE_BOOL: case TYPE_CHAR:
    case TYPE_I8: case TYPE_I16: case TYPE_I32: case TYPE_I64:
    case TYPE_U8: case TYPE_U16: case TYPE_U32: case TYPE_U64:
    case TYPE_CLONG: case TYPE_CULONG: case TYPE_CWCHAR:
    case TYPE_F32: case TYPE_F64:
    case TYPE_ENUM: case TYPE_PARAM: case TYPE_ERROR:
        return true;
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return sendable(t->element, answered);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (!sendable(t->params[i], answered)) {
                return false;
            }
        }
        return true;
    case TYPE_STRUCT:
        if (t->is_union || is_copy_of(t, LANG_MODULE, LANG_HANDLE)) {
            return false;
        }
        if (!ptr_set_add(answered, t)) {
            return true;
        }
        for (i = 0; i < t->field_count; i++) {
            if (t->fields[i].type != NULL &&
                !sendable(t->fields[i].type, answered)) {
                return false;
            }
        }
        return true;
    case TYPE_POINTER:
        return sendable_pointer(t->element, answered);
    default:
        return false;
    }
}

static bool can_be_sent(const struct type *t)
{
    struct ptr_set answered;
    bool sent;

    memset(&answered, 0, sizeof answered);
    sent = sendable(t, &answered);
    ptr_set_free(&answered);
    return sent;
}

/* DESIGN: a slice is no sendable type, and a worker takes one all the
   same: the chunk of `thread.parallel`, which waits for every chunk. The
   declaration cannot tell which call the worker is for, so a worker of one
   slice alone passes here, and sema_thread_copy refuses the slice that
   `thread.start` would hand it. */
void sema_check_worker(struct checker *c, const struct item *it)
{
    const struct type *fn = it->symbol != NULL ? it->symbol->type : NULL;
    size_t i;

    if (it->may_fail) {
        sema_error_at(c, it->may_fail_pos, "a worker cannot fail, since "
                      "`join` has no handler to give the error to");
        return;
    }
    if (fn == NULL || fn->kind != TYPE_FN) {
        return;
    }
    for (i = 0; i < it->param_count && i < fn->param_count; i++) {
        const struct type *t = fn->params[i];
        if (can_be_sent(t->kind == TYPE_SLICE && it->param_count == 1
                            ? t->element : t)) {
            continue;
        }
        sema_error_at(c, it->params[i].pos, "`%.*s: %s` cannot be sent to a "
                      "worker", (int)it->params[i].name.length,
                      it->params[i].name.text, sema_tn(t));
    }
    if (it->result != NULL && !can_be_sent(fn->result)) {
        sema_error_at(c, it->result->pos, "the result `%s` cannot be sent "
                      "back from a worker", sema_tn(fn->result));
    }
}

/* Whether sym is the function name of `anti.thread`, named by another
   module. */
static bool is_thread_fn(const struct symbol *sym, const char *name)
{
    return sym != NULL && sym->kind == SYMBOL_FN && sym->home != NULL &&
           strcmp(sym->home->module, THREAD_MODULE) == 0 &&
           sema_name_is(&sym->name, name);
}

bool sema_thread_copy(struct checker *c, const struct symbol *sym,
                      struct type *const *args, struct pos work,
                      struct pos value)
{
    bool start = is_thread_fn(sym, THREAD_START);

    if (args == NULL || (!start && !is_thread_fn(sym, THREAD_PARALLEL))) {
        return true;
    }
    /* DESIGN: both functions give the results of the worker, and `void` is
       no type argument, by the provisional line of `K-4` and `K-5` in
       docs/v2-decisions.md. The second type argument of each is the result
       that inference read from the worker. */
    if (args[1] != NULL && args[1]->kind == TYPE_VOID) {
        sema_error_at(c, work, "a worker of `%s` gives a result, found one "
                      "without", start ? THREAD_START : THREAD_PARALLEL);
        return false;
    }
    if (!start || args[0] == NULL || can_be_sent(args[0])) {
        return true;
    }
    sema_error_at(c, value, "`%s` cannot be sent to a worker",
                  sema_tn(args[0]));
    return false;
}

bool sema_thread_call(struct checker *c, struct expr *e,
                      const struct symbol *sym)
{
    struct const_value size;
    struct context quiet;
    bool constant;

    /* `start(work, arg)` and `parallel(items, size, work)`. */
    if (e->as.call.arg_count == 2 || e->as.call.arg_count == 3) {
        size_t work = e->as.call.arg_count == 2 ? 0 : 2;
        if (!sema_thread_copy(c, sym, e->as.call.copy_args,
                              e->as.call.args[work]->pos,
                              e->as.call.args[1]->pos)) {
            return false;
        }
    }
    if (is_thread_fn(sym, THREAD_LOCKED_WITH)) {
        e->as.call.thread = THREAD_CALL_WITH;
    }
    if (!is_thread_fn(sym, THREAD_PARALLEL) || e->as.call.arg_count != 3) {
        return true;
    }
    e->as.call.thread = THREAD_CALL_PARALLEL;
    sema_enter_quiet(c, &quiet);
    constant = sema_eval_const(c, e->as.call.args[1], &size);
    sema_leave(c, &quiet);
    if (constant && size.kind == CONST_INT && (int64_t)size.as.integer < 1) {
        sema_error_at(c, e->as.call.args[1]->pos, "a chunk of `parallel` "
                      "holds 1 element or more, found %lld",
                      (long long)(int64_t)size.as.integer);
        return false;
    }
    return true;
}

bool sema_thread_takes(const struct type *generic, const struct type *t)
{
    if (is_copy_of(generic, THREAD_MODULE, THREAD_ATOMIC)) {
        return t->kind == TYPE_PARAM || types_is_integer(t);
    }
    return !is_copy_of(generic, THREAD_MODULE, THREAD_CHANNEL) ||
           can_be_sent(t);
}

void sema_refuse_thread_argument(struct checker *c, struct pos pos,
                                 const struct type *generic,
                                 const struct type *t)
{
    if (is_copy_of(generic, THREAD_MODULE, THREAD_ATOMIC)) {
        sema_error_at(c, pos, "`%s` is no integer type, which `%s` holds",
                      sema_tn(t), THREAD_ATOMIC);
    } else {
        sema_error_at(c, pos, "`%s` cannot be sent to a worker, so `%s` does "
                      "not take it", sema_tn(t), THREAD_CHANNEL);
    }
}

bool sema_refuse_thread_copy(struct checker *c, struct pos pos,
                             const struct type *t)
{
    while (t != NULL && (t->kind == TYPE_POINTER || t->kind == TYPE_SLICE ||
                         t->kind == TYPE_ARRAY || t->kind == TYPE_OPTIONAL)) {
        t = t->element;
    }
    if (t == NULL || t->kind != TYPE_CLASS || t->generic == NULL ||
        t->args[0] == NULL || sema_thread_takes(t->generic, t->args[0])) {
        return false;
    }
    sema_refuse_thread_argument(c, pos, t->generic, t->args[0]);
    return true;
}
