/* Locks and channels in lowering. The lock word of a Mutex, the calls
   that take and give it, `sync` and `select`, and the operations that make, use and end a
   channel or a Mutex. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema.h"
#include "text.h"
#include "types.h"
#include "lower_lowerer.h"

/* Write the zero word of a free Mutex at at. */
void lower_zero_lock(struct lowerer *l, struct ir_operand at)
{
    ir_store(l->f, l->b, IR_LOCK, ir_int_op(IR_LOCK, 0), at);
}

/* DESIGN: `delete(c)` of a channel whose values own something tears
   down every value the channel still holds, the oldest first, by R075 of
   "Rules of 2026-10-13". The loop takes each one into a slot of the
   frame, as `recv` does, and tears it down there. A channel of values
   that own nothing gets no loop. */
static void destroy_held(struct lowerer *l, const struct type *element,
                         struct ir_operand handle)
{
    struct ir_block *test = lower_new_block(l);
    struct ir_block *body = lower_new_block(l);
    struct ir_block *done = lower_new_block(l);
    uint32_t slot = ir_entry_slot(l->f, lower_vtype_of(l, element));
    struct ir_operand args[2];
    struct ir_operand got;

    ir_jump(l->f, l->b, test);
    l->b = test;
    args[0] = handle;
    args[1] = lower_temp(l, slot);
    got = lower_rt_call(l, RT_FN_CHAN_HELD, args);
    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, got,
                                      ir_int_op(IR_PTR, 0))),
              done, body);
    l->b = body;
    lower_destroy_owned(l, element, lower_temp(l, slot),
                        ir_int_op(IR_PTR, 0), false);
    ir_jump(l->f, l->b, test);
    l->b = done;
}

/* DESIGN: a channel is a struct of one handle, which names the object
   the runtime made. Each operation passes the handle to a function of
   the runtime, which holds the queue. A Mutex is the lock word itself,
   and each operation passes its address. A value that `send` puts and
   `recv` takes goes through a slot of the frame. The IR then names no
   size but the one of the element type. */

/* The handle that the channel e holds. A pointer to a channel points at
   its handle. */
static struct ir_operand load_handle(struct lowerer *l, const struct expr *e)
{
    struct ir_operand at = e->type->kind == TYPE_POINTER ? lower_expr(l, e)
                                                          : lower_address(l, e);

    return lower_temp(l, ir_load(l->f, l->b, IR_PTR, at));
}

struct ir_operand lower_sync_op(struct lowerer *l,
                                const struct expr *e)
{
    const struct expr *target = e->as.sync_op.target;
    const struct type *element = NULL;
    struct ir_operand args[2];
    struct ir_operand handle;
    uint32_t slot;

    switch (e->as.sync_op.op) {
    /* A new Mutex is the zero word, which is unlocked on every
       system. */
    case SYNC_MUTEX_NEW:
        slot = ir_entry_slot(l->f, lower_vtype_of(l, e->type));
        lower_zero_lock(l, lower_temp(l, slot));
        return lower_temp(l, slot);
    case SYNC_CHAN_NEW:
        args[0] = lower_size_operand(l, e->type->element);
        args[1] = lower_expr(l, e->as.sync_op.value);
        handle = lower_rt_call(l, RT_FN_CHAN_NEW, args);
        break;
    /* The word holds nothing of the system, and a dev build forgets the
       orders it recorded for the lock. */
    case SYNC_MUTEX_DESTROY:
        args[0] = target->type->kind == TYPE_POINTER
                      ? lower_expr(l, target)
                      : lower_address(l, target);
        lower_rt_call(l, RT_FN_MUTEX_DESTROY, args);
        return lower_none();
    case SYNC_SEND:
        element = target->type->element;
        args[0] = load_handle(l, target);
        slot = ir_entry_slot(l->f, lower_vtype_of(l, element));
        lower_store_value(l, element, e->as.sync_op.value, lower_temp(l, slot));
        args[1] = lower_temp(l, slot);
        lower_rt_call(l, RT_FN_CHAN_SEND, args);
        return lower_none();
    /* `recv` gives the address of the slot it filled, or `none` when
       the channel is closed and empty. */
    case SYNC_RECV: {
        uint32_t holder;
        struct ir_operand got;
        element = target->type->element;
        args[0] = load_handle(l, target);
        slot = ir_entry_slot(l->f, lower_vtype_of(l, element));
        args[1] = lower_temp(l, slot);
        if (!sema_needs_teardown(element)) {
            return lower_rt_call(l, RT_FN_CHAN_RECV, args);
        }
        holder = ir_entry_zero_slot(l->f);
        lower_end_received(l, holder, element);
        got = lower_rt_call(l, RT_FN_CHAN_RECV, args);
        ir_store(l->f, l->b, IR_PTR, got, lower_temp(l, holder));
        lower_push_received(l, holder, element);
        return got;
    }
    case SYNC_CLOSE:
    case SYNC_CHAN_DELETE:
        args[0] = load_handle(l, target);
        if (e->as.sync_op.op == SYNC_CHAN_DELETE
            && sema_needs_teardown(target->type->element)) {
            destroy_held(l, target->type->element, args[0]);
        }
        lower_rt_call(l,
                      e->as.sync_op.op == SYNC_CLOSE ? RT_FN_CHAN_CLOSE
                                                     : RT_FN_CHAN_DELETE,
                      args);
        return lower_none();
    }
    /* A new channel is a slot that holds the handle. */
    slot = ir_entry_slot(l->f, lower_vtype_of(l, e->type));
    ir_store(l->f, l->b, IR_PTR, handle, lower_temp(l, slot));
    return lower_temp(l, slot);
}

/* The site of a lock in a dev build, `file:line`, as a literal. */
static struct ir_operand lock_site(struct lowerer *l, int line)
{
    struct text site = {0};
    struct token_text text;
    struct ir_operand at;

    text_appendf(&site, "%s:%d", l->file, line);
    text.bytes = text_cstr(&site);
    text.length = site.length;
    at = lower_literal_address(l, &text);
    text_free(&site);
    return at;
}

/* DESIGN: a Mutex is taken by the address of its word. A dev build
   passes the site of the `sync` as well, `file:line`. The runtime then
   records the order in which each thread takes its locks and reports two
   orders that conflict. The unlock is an exit action of the scope that
   l->defers holds. */
static void hold_lock(struct lowerer *l, struct ir_operand at, int line)
{
    struct ir_operand args[2];
    uint32_t lock = ir_unary(l->f, l->b, IR_COPY, IR_PTR, at);

    args[0] = lower_temp(l, lock);
    if (l->dev) {
        args[1] = lock_site(l, line);
        lower_rt_call(l, RT_FN_MUTEX_LOCK_AT, args);
        lower_push_unlock_action(l, lock, RT_FN_MUTEX_UNLOCK_AT);
        return;
    }
    lower_rt_call(l, RT_FN_MUTEX_LOCK, args);
    lower_push_unlock_action(l, lock, RT_FN_MUTEX_UNLOCK);
}

/* DESIGN: `sync m { }` takes the address of m once, locks it, and
   records its unlock as the first exit action of a scope around the
   block. Every exit of the block runs the actions of the scopes it
   leaves, `return`, `break`, `continue` and the error forms among them,
   so each unlocks after the statements of the block's own `defer` have
   run. */
void lower_sync(struct lowerer *l, const struct stmt *s)
{
    const struct expr *m = s->as.sync.mutex;
    struct ir_operand at;
    struct defers scope;

    at = m->type->kind == TYPE_POINTER ? lower_expr(l, m)
                                       : lower_address(l, m);
    memset(&scope, 0, sizeof scope);
    scope.outer = l->defers;
    l->defers = &scope;
    hold_lock(l, at, s->pos.line);
    lower_block(l, s->as.sync.body);
    lower_run_defers(l, &scope, false);
    l->defers = scope.outer;
    free(scope.items);
}

/* The element type of the channel t, or of the channel a pointer t
   points at. */
static const struct type *received_element(const struct type *t)
{
    return t->kind == TYPE_POINTER ? t->element->element : t->element;
}

/* An array of count pointers, the form in which `select` hands its
   channels and its slots to the runtime. */
static uint32_t pointer_array(struct lowerer *l, size_t count)
{
    return ir_array_of(l->m, "*byte", ir_scalar(IR_PTR), count);
}

/* DESIGN: `select` passes the handle of each arm's channel to
   anti_rt_select, and a slot of its element type. The runtime waits until
   one channel has a value or is closed. It gives the index of that arm and writes what
   `recv` would have given into one pointer, which the arm binds. The
   arms are then compared with the index in order, as a `switch` compares
   its values. */
void lower_select(struct lowerer *l, const struct stmt *s)
{
    size_t count = s->as.select.count;
    uint32_t agg = pointer_array(l, count);
    uint32_t chans = ir_entry_slot(l->f, ir_aggregate(agg));
    uint32_t slots = ir_entry_slot(l->f, ir_aggregate(agg));
    uint32_t got = ir_entry_slot(l->f, ir_scalar(IR_PTR));
    struct ir_operand pointer_size =
        ir_sym_operand(l->m, ir_sym_size_of(l->m, ir_scalar(IR_PTR)));
    struct ir_block *join = NULL;
    struct ir_operand args[4];
    struct ir_operand index;
    uint32_t *holders = alloc_zeroed(count, sizeof *holders);
    size_t i;

    /* What an arm takes is owned by the block that holds the `select`,
       as what `recv` gives is. A `select` that runs again first tears
       down what it took before. */
    for (i = 0; i < count; i++) {
        const struct type *element =
            received_element(s->as.select.arms[i].value->type);
        if (sema_needs_teardown(element)) {
            holders[i] = ir_entry_zero_slot(l->f);
            lower_end_received(l, holders[i], element);
            lower_push_received(l, holders[i], element);
        }
    }
    for (i = 0; i < count; i++) {
        const struct switch_arm *arm = &s->as.select.arms[i];
        struct ir_operand handle = load_handle(l, arm->value);
        struct ir_operand offset;
        uint32_t slot;
        offset = lower_temp(l, ir_binary(l->f, l->b, IR_MUL, IR_I64,
                                         ir_int_op(IR_I64, i), pointer_size));
        ir_store(l->f, l->b, IR_PTR, handle,
                 lower_offset_address(l, lower_temp(l, chans), offset));
        slot = ir_entry_slot(l->f,
                             lower_vtype_of(l, arm->value->type->element));
        ir_store(l->f, l->b, IR_PTR, lower_temp(l, slot),
                 lower_offset_address(l, lower_temp(l, slots), offset));
    }
    args[0] = lower_temp(l, chans);
    args[1] = lower_temp(l, slots);
    args[2] = ir_int_op(IR_I64, count);
    args[3] = lower_temp(l, got);
    index = lower_rt_call(l, RT_FN_SELECT, args);
    for (i = 0; i < count && l->b != NULL; i++) {
        const struct switch_arm *arm = &s->as.select.arms[i];
        struct ir_block *body = lower_new_block(l);
        struct ir_block *next = i + 1 < count ? lower_new_block(l) : NULL;
        if (next != NULL) {
            struct ir_operand test =
                lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, index,
                                        ir_int_op(IR_I64, i)));
            ir_branch(l->f, l->b, test, body, next);
        } else {
            ir_jump(l->f, l->b, body);
        }
        l->b = body;
        if (arm->bound != NULL || holders[i] != 0) {
            struct ir_operand value =
                lower_temp(l, ir_load(l->f, l->b, IR_PTR, lower_temp(l, got)));
            if (arm->bound != NULL) {
                lower_bind_value(l, arm->bound, value);
            }
            if (holders[i] != 0) {
                ir_store(l->f, l->b, IR_PTR, value,
                         lower_temp(l, holders[i]));
            }
        }
        lower_stmt(l, arm->body);
        lower_jump_to_join(l, &join);
        l->b = next;
    }
    l->b = join;
    free(holders);
}
