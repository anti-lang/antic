/* The lowering of statements, loops, `switch`, the exit actions of a block
   and the slots of a function. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "arith.h"
#include "sema.h"
#include "text.h"
#include "types.h"
#include "lower_lowerer.h"

/* Whether any block the function is inside has a statement to run. The
   end of the lifetime of a slot runs no statement and changes no value. */
bool lower_has_defers(const struct lowerer *l)
{
    const struct defers *scope;
    size_t i;

    for (scope = l->defers; scope != NULL; scope = scope->outer) {
        for (i = 0; i < scope->count; i++) {
            if (!scope->items[i].life_end) {
                return true;
            }
        }
    }
    return false;
}

/* The address of the aggregate e, whose value lies at v, for a `return` that
   runs deferred statements and teardowns before it. DESIGN: a value in a
   place is copied first. A `defer` may write to that place, and the teardown
   of a local ends the fields that `return a.s;` reads. What a call or a
   literal gives, and a `?T` that wraps a value, lies in a slot that no
   statement names, so it stays there. */
static struct ir_operand read_out(struct lowerer *l, const struct expr *e,
                                  struct ir_operand v)
{
    struct ir_vtype type = lower_vtype_of(l, e->type);
    struct ir_operand copy;

    if (lower_wraps(e) || e->kind == EXPR_CALL || e->kind == EXPR_STRUCT_LIT ||
        e->kind == EXPR_TUPLE || e->kind == EXPR_STRING ||
        e->kind == EXPR_NONE) {
        return v;
    }
    copy = lower_temp(l, ir_slot(l->f, l->b, type));
    ir_memcopy(l->f, l->b, copy, v, type);
    return copy;
}

/* Room for one more exit action in scope. */
static struct exit_action *grow_defers(struct defers *scope)
{
    scope->items = alloc_grow(scope->items, &scope->capacity, scope->count,
                              sizeof *scope->items);
    return scope->items;
}

/* A new exit action of the innermost block that does nothing yet. Every
   field is cleared here, because `realloc` leaves the new elements with
   the bytes of whatever stood there. */
static struct exit_action *new_exit_action(struct lowerer *l)
{
    struct exit_action *action;

    l->defers->items = grow_defers(l->defers);
    action = &l->defers->items[l->defers->count++];
    memset(action, 0, sizeof *action);
    return action;
}

/* Record one exit action of the innermost block. */
static void push_exit_action(struct lowerer *l, const struct stmt *stmt,
                             const struct symbol *local)
{
    struct exit_action *action = new_exit_action(l);

    action->stmt = stmt;
    action->local = local;
}

/* Record the teardown of what a `construct` that may fail built, which
   the exits that give an error run. */
void lower_push_unbuild_action(struct lowerer *l)
{
    new_exit_action(l)->unbuild = true;
}

/* Record the delete of the error a handler binds, whose name is sym or
   which has none. */
void lower_push_error_action(struct lowerer *l, const struct symbol *sym,
                             uint32_t error, const struct type *error_type)
{
    struct exit_action *action = new_exit_action(l);

    action->local = sym;
    action->error = true;
    action->error_temp = error;
    action->error_type = error_type;
}

static void jump_to_join(struct lowerer *l, struct ir_block **join)
{
    if (l->b == NULL) {
        return;
    }
    if (*join == NULL) {
        *join = lower_new_block(l);
    }
    ir_jump(l->f, l->b, *join);
}

/* Each condition of the chain branches to its body or to the next
   condition. The join block after the chain exists only when some path
   reaches the end of the chain. */
static void lower_if(struct lowerer *l, const struct stmt *s)
{
    size_t count = s->as.if_chain.count;
    struct ir_block *join = NULL;
    size_t i;

    for (i = 0; i < count; i++) {
        const struct if_branch *branch = &s->as.if_chain.branches[i];
        struct ir_block *then_block = lower_new_block(l);
        struct ir_block *next;

        if (i + 1 < count || s->as.if_chain.else_body != NULL) {
            next = lower_new_block(l);
        } else {
            if (join == NULL) {
                join = lower_new_block(l);
            }
            next = join;
        }
        lower_branch(l, branch->cond, then_block, next);
        l->b = then_block;
        lower_block(l, branch->body);
        jump_to_join(l, &join);
        l->b = next;
    }
    if (s->as.if_chain.else_body != NULL) {
        lower_block(l, s->as.if_chain.else_body);
        jump_to_join(l, &join);
    }
    l->b = join;
}

static void lower_loop(struct lowerer *l, const struct stmt *s)
{
    struct ir_block *test = lower_new_block(l);
    struct ir_block *body = lower_new_block(l);
    struct ir_block *exit = lower_new_block(l);
    struct loop loop;

    loop.continue_to = test;
    loop.break_to = exit;
    loop.outer = l->loop;
    loop.defers_at = l->defers;
    ir_jump(l->f, l->b, test);
    l->b = test;
    lower_branch(l, s->as.loop.cond, body, exit);
    l->loop = &loop;
    l->b = body;
    lower_block(l, s->as.loop.body);
    if (l->b != NULL) {
        ir_jump(l->f, l->b, test);
    }
    l->loop = loop.outer;
    l->b = exit;
}

/* DESIGN: the check of a walk over a collection that counts its changes.
   The test of every turn compares the two counts before it calls `next`.
   A change in the body then stops the program before the iterator reads
   the collection again. The text names the loop and the collection. The
   failure block reads the place of the last change, and the runtime
   adds it. A build without the checks cuts the branch, and the
   ordinary passes remove the block, the call and the text. */
static void walk_check(struct lowerer *l, const struct stmt *s)
{
    const struct iteration *it = &s->as.for_loop.hooks;
    struct token_text text;
    struct text message = {0};
    const struct ir_global *global;
    struct ir_operand changed = lower_expr(l, it->changed);
    struct ir_block *fail = lower_new_block(l);
    struct ir_block *rest = lower_new_block(l);
    struct ir_operand args[5];

    text_appendf(&message, "%s:%d: `%.*s` was changed while `for` walked it",
                 l->file, s->pos.line,
                 (int)s->as.for_loop.over_text.length,
                 s->as.for_loop.over_text.bytes);
    text.bytes = text_cstr(&message);
    text.length = message.length;
    global = lower_literal_global(l, &text);
    text_free(&message);
    fail->fail = IR_FAIL_CHECK;
    ir_branch(l->f, l->b, changed, fail, rest);
    l->b = fail;
    args[0] = lower_temp(l, ir_addr(l->f, l->b, ir_global_op(global)));
    args[1] = ir_int_op(IR_I64, global->size - 1);
    args[2] = lower_expr(l, it->change_file);
    args[3] = lower_expr(l, it->change_file_length);
    args[4] = lower_expr(l, it->change_line);
    lower_rt_call(l, RT_FN_WALK_CHANGED, args);
    l->b = rest;
}

static void bind_loop_name(struct lowerer *l, struct symbol *sym,
                           enum ir_type type, struct ir_operand value);

/* Give the names of `for (k, v) in e` the parts of the element at the
   address at. The form `for (k, v) in &e` gives each name the address of
   its part, and the other the value of it. */
static void bind_pattern(struct lowerer *l, const struct stmt *s,
                         struct ir_operand at)
{
    const struct type *tuple = s->as.for_loop.element->type;
    size_t i;

    if (s->as.for_loop.by_pointer) {
        tuple = tuple->element;
    }
    for (i = 0; i < s->as.for_loop.name_count; i++) {
        struct symbol *name = s->as.for_loop.names[i].symbol;
        struct ir_operand part = lower_offset_address(
            l, at, lower_field_offset(l, tuple, &tuple->fields[i].name));
        if (s->as.for_loop.by_pointer) {
            bind_loop_name(l, name, IR_PTR, part);
        } else if (lower_is_aggregate(name->type)) {
            ir_memcopy(l->f, l->b, lower_temp(l, name->ir), part,
                       lower_vtype_of(l, name->type));
        } else {
            enum ir_type type = lower_ir_type_of(name->type);
            bind_loop_name(l, name, type,
                           lower_temp(l, ir_load(l->f, l->b, type, part)));
        }
    }
}

/* Whether the value of a `?T` that `next` gave, held, is there: the flag of
   a value type, and the word of a pointer or a function. */
static struct ir_operand gave_one(struct lowerer *l, const struct type *t,
                                  struct ir_operand held)
{
    if (t->kind == TYPE_OPTIONAL) {
        return lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8,
                                       lower_optional_flag(l, t, held),
                                       ir_int_op(IR_I8, 0)));
    }
    if (lower_none_in_first_word(t)) {
        held = lower_temp(l, ir_load(l->f, l->b, IR_PTR, held));
    }
    return lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8, held,
                                   ir_int_op(IR_PTR, 0)));
}

/* DESIGN: `for x in e` over a collection or an iterator binds the iterator
   once and calls `next` at the head of every turn. The loop ends at the
   `none` it gives, and `continue` goes to the next call. The value stands
   in a slot of the loop, first in the `?T`, and the names of the loop take
   it from there. A value owns nothing, so nothing is torn down. */
static void lower_for_hooks(struct lowerer *l, const struct stmt *s)
{
    const struct iteration *it = &s->as.for_loop.hooks;
    const struct type *given = it->step->type;
    struct symbol *sym = s->as.for_loop.names[0].symbol;
    struct ir_operand held;
    struct ir_block *test = lower_new_block(l);
    struct ir_block *body = lower_new_block(l);
    struct ir_block *exit = lower_new_block(l);
    struct loop loop;

    lower_bind_cursor(l, it);
    loop.continue_to = test;
    loop.break_to = exit;
    loop.outer = l->loop;
    loop.defers_at = l->defers;
    if (lower_is_aggregate(given)) {
        held = lower_temp(l, ir_entry_slot(l->f, lower_vtype_of(l, given)));
    }
    ir_jump(l->f, l->b, test);
    l->b = test;
    if (it->changed != NULL) {
        walk_check(l, s);
    }
    if (lower_is_aggregate(given)) {
        lower_build_into(l, it->step, held);
    } else {
        held = lower_expr(l, it->step);
    }
    ir_branch(l->f, l->b, gave_one(l, given, held), body, exit);
    l->loop = &loop;
    l->b = body;
    if (s->as.for_loop.pattern) {
        bind_pattern(l, s, held);
    } else if (lower_is_aggregate(sym->type)) {
        ir_memcopy(l->f, l->b, lower_temp(l, sym->ir), held,
                   lower_vtype_of(l, sym->type));
    } else {
        enum ir_type type = lower_ir_type_of(sym->type);
        bind_loop_name(l, sym, type,
                       lower_is_aggregate(given)
                           ? lower_temp(l, ir_load(l->f, l->b, type, held))
                           : held);
    }
    lower_block(l, s->as.for_loop.body);
    if (l->b != NULL) {
        ir_jump(l->f, l->b, test);
    }
    l->loop = loop.outer;
    l->b = exit;
}

/* Give the variable of a `for` the value of this pass. A closure that
   captures the variable reads it from its own place in the slots of the
   frame. Every other variable is a temporary. */
static void bind_loop_name(struct lowerer *l, struct symbol *sym,
                           enum ir_type type, struct ir_operand value)
{
    if (sym->address_taken) {
        ir_store(l->f, l->b, type, value, lower_temp(l, sym->ir));
    } else {
        sym->ir = ir_unary(l->f, l->b, IR_COPY, type, value);
    }
}

/* The state of the lowering of one `for`: its blocks, its counter, the
   bounds of a range and the base of a sequence. */
struct for_walk {
    struct ir_block *test;      /* the test of a sequence, or NULL */
    struct ir_block *body;
    struct ir_block *step;
    struct ir_block *exit;
    struct ir_operand low;      /* the bounds of a range */
    struct ir_operand high;
    struct ir_operand base;     /* the first element of a sequence */
    const struct type *seq;     /* the type of the sequence, or NULL */
    enum ir_type counter_type;
    uint32_t counter;
    bool unsigned_range;
    bool down;
    uint64_t k;                 /* the magnitude of the step */
    unsigned wrap;              /* the wrap facts of the step of a range */
};

/* Read the bound of the sequence over once, before the loop, and enter
   the test of the counter against it. */
static void sequence_start(struct lowerer *l, const struct expr *over,
                           struct for_walk *w)
{
    struct ir_operand limit;

    w->seq = over->type;
    w->base = lower_address(l, over);
    if (w->seq->kind == TYPE_SLICE) {
        limit = lower_temp(
            l, ir_load(l->f, l->b, IR_I64,
                       lower_offset_address(
                           l, w->base,
                           lower_field_offset(l, w->seq, &lower_len_name))));
        w->base = lower_temp(l, ir_load(l->f, l->b, IR_PTR, w->base));
    } else {
        limit = w->seq->length_of != NULL
                    ? ir_sym_operand(l->m, lower_sym_of(l, w->seq->length_of))
                    : ir_int_op(IR_I64, w->seq->length);
    }
    w->counter = ir_unary(l->f, l->b, IR_COPY, IR_I64, ir_int_op(IR_I64, 0));
    ir_jump(l->f, l->b, w->test);
    l->b = w->test;
    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_SLT, IR_I8,
                                      lower_temp(l, w->counter), limit)),
              w->body, w->exit);
}

/* Read the bounds of the range of s once, before the loop, and enter the
   body at the first value, or leave an empty range. */
static void range_start(struct lowerer *l, const struct stmt *s,
                        struct for_walk *w)
{
    struct ir_block *first = w->down ? lower_new_block(l) : w->body;
    struct ir_operand read;
    enum ir_type type;

    /* DESIGN: a range never computes a value past its ends. The
       counter holds the value of this turn, and the step measures
       the distance to the bound that ends the walk before it moves:
       `high - counter` upward, `counter - low` downward. Both are
       differences of two values inside the range, so they fit the
       unsigned type of the width and never wrap. The walk leaves when
       the distance is at most k upward and below k downward, where
       the next value would be past the end. A test of the moved
       counter against the bound would wrap at the end of the type:
       `0 as u8..255 by 10` would never stop. Every comparison and the
       division are unsigned for that reason, and only the test of an
       empty range compares by the sign of the type.

       The bounds are copied, since the body may assign the variable
       a bound names. */
    w->counter_type = lower_ir_type_of(s->as.for_loop.low->type);
    type = w->counter_type;
    read = lower_expr(l, s->as.for_loop.low);
    /* DESIGN: the step moves the counter only where the distance to the
       bound that ends the walk exceeds k, so the moved counter lies
       strictly inside the range and the step never wraps in the type of
       the range. A signed range carries nsw. The counter of a signed range
       is at least the low bound, so a constant low bound of 0 or more
       keeps it at 0 or more, and the step carries nuw as well. An
       unsigned range carries nuw alone, since its values may pass the
       top of the signed type. "Arithmetic, addresses and ranges" in
       docs/work-order-llvm-optimization.md asks for these facts.

       A step of half the range of the type, `by -128` on an i8, is the
       least value as a constant of the type. The operation of the IR
       moves by its bits, while nsw reads the constant with its sign, so
       `sub nsw` by it adds 128 and leaves the range. That step carries no
       nsw. A type whose width follows the target counts as 32 bits, the
       narrowest it takes. */
    if (w->unsigned_range) {
        w->wrap = IR_NUW;
    } else {
        int bits = type >= IR_I8 && type <= IR_I64 ? 8 << (type - IR_I8) : 32;
        w->wrap = w->k < (uint64_t)1 << (bits - 1) ? IR_NSW : 0;
        if (read.kind == IR_INT && type >= IR_I8 && type <= IR_I64 &&
            arith_signed(read.as.integer, bits) >= 0) {
            w->wrap |= IR_NUW;
        }
    }
    w->low = lower_temp(l, ir_unary(l->f, l->b, IR_COPY, type, read));
    read = lower_expr(l, s->as.for_loop.high);
    w->high = lower_temp(l, ir_unary(l->f, l->b, IR_COPY, type, read));
    w->counter = ir_unary(l->f, l->b, IR_COPY, type, w->low);
    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b,
                                      w->unsigned_range ? IR_ULT : IR_SLT,
                                      IR_I8, w->low, w->high)),
              first, w->exit);
    /* DESIGN: `by -k` walks the values of `by k` in reverse, so it
       starts at the largest of them and not at the high bound. That
       value is `low + ((high - low - 1) / k) * k`, and the division
       is by a constant and runs once. */
    if (w->down) {
        struct ir_operand span;
        struct ir_operand steps;
        struct ir_operand last;

        l->b = first;
        span = lower_temp(l, ir_binary(l->f, l->b, IR_SUB, type,
                                       w->high, w->low));
        span = lower_temp(l, ir_binary(l->f, l->b, IR_SUB, type,
                                       span, ir_int_op(type, 1)));
        steps = lower_temp(l, ir_binary(l->f, l->b, IR_UDIV, type,
                                        span, ir_int_op(type, w->k)));
        last = lower_temp(l, ir_binary(l->f, l->b, IR_MUL, type,
                                       steps, ir_int_op(type, w->k)));
        ir_assign(l->f, l->b, w->counter,
                  lower_temp(l, ir_binary(l->f, l->b, IR_ADD, type,
                                          w->low, last)));
        ir_jump(l->f, l->b, w->body);
    }
}

/* Bind the names of a walk over a sequence to the element the counter
   reaches: sym to the element, and index, if the loop names one, to the
   counter. */
static void bind_element(struct lowerer *l, const struct stmt *s,
                         const struct for_walk *w, struct symbol *sym,
                         struct symbol *index)
{
    struct ir_operand at =
        lower_temp(l, ir_ptradd(
                          l->f, l->b, w->base,
                          lower_temp(l, ir_binary(
                                            l->f, l->b, IR_MUL, IR_I64,
                                            lower_temp(l, w->counter),
                                            lower_size_operand(
                                                l, w->seq->element)))));

    /* DESIGN: `for i, x in items` destructures the `(int, T)` of
       each element. The index is the counter the loop already has,
       and the element is the value at it. The two names take their
       values from where they stand, and no pair is built. */
    if (index != NULL) {
        bind_loop_name(l, index, IR_I64, lower_temp(l, w->counter));
    }
    /* A pattern reads its parts where the element stands. */
    if (s->as.for_loop.pattern) {
        bind_pattern(l, s, at);
    } else if (s->as.for_loop.by_pointer) {
        bind_loop_name(l, sym, IR_PTR, at);
    } else if (lower_is_aggregate(sym->type)) {
        ir_memcopy(l->f, l->b, lower_temp(l, sym->ir), at,
                   lower_vtype_of(l, sym->type));
    } else if (sym->address_taken) {
        bind_loop_name(l, sym, lower_ir_type_of(sym->type),
                       lower_temp(l, ir_load(l->f, l->b,
                                             lower_ir_type_of(sym->type),
                                             at)));
    } else {
        sym->ir = ir_load(l->f, l->b, lower_ir_type_of(sym->type), at);
    }
}

/* The step of a range: leave when the next value would be past the end,
   and move the counter otherwise. */
static void range_step(struct lowerer *l, const struct for_walk *w)
{
    enum ir_type type = w->counter_type;
    struct ir_block *advance = lower_new_block(l);
    struct ir_operand left =
        w->down ? lower_temp(l, ir_binary(l->f, l->b, IR_SUB, type,
                                          lower_temp(l, w->counter), w->low))
                : lower_temp(l, ir_binary(l->f, l->b, IR_SUB, type,
                                          w->high, lower_temp(l, w->counter)));

    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, w->down ? IR_ULT : IR_ULE,
                                      IR_I8, left, ir_int_op(type, w->k))),
              w->exit, advance);
    l->b = advance;
    ir_assign(l->f, l->b, w->counter,
              lower_temp(l, ir_binary_wrap(l->f, l->b,
                                           w->down ? IR_SUB : IR_ADD, type,
                                           lower_temp(l, w->counter),
                                           ir_int_op(type, w->k),
                                           w->wrap)));
    ir_jump(l->f, l->b, w->body);
}

/* DESIGN: `for` is a loop of its own rather than a rewrite into `while`,
   because the step is the target of `continue`. A textual rewrite would
   put the step after the body, where `continue` jumps over it and the
   loop would never end. */
static void lower_for(struct lowerer *l, const struct stmt *s)
{
    size_t names = s->as.for_loop.name_count;
    /* The element is the last of the names, and `for i, x in items`
       names the index before it. */
    struct symbol *sym = names > 0 ? s->as.for_loop.names[names - 1].symbol
                                   : NULL;
    struct symbol *index = names > 1 && !s->as.for_loop.pattern
                               ? s->as.for_loop.names[0].symbol
                               : NULL;
    const struct expr *over = s->as.for_loop.over;
    struct for_walk w;
    struct loop loop;

    memset(&w, 0, sizeof w);
    w.test = over != NULL ? lower_new_block(l) : NULL;
    w.body = lower_new_block(l);
    w.step = lower_new_block(l);
    w.exit = lower_new_block(l);
    w.low = lower_none();
    w.high = lower_none();
    w.base = lower_none();
    w.counter_type = IR_I64;
    w.unsigned_range =
        over == NULL && !types_is_signed(s->as.for_loop.low->type);
    /* DESIGN: the step keeps its direction apart from its size. The
       checker refuses a size that does not fit the type of the range, so k
       fits the unsigned type of its width, `by -128` of an i8 too. */
    w.down = s->as.for_loop.step_down;
    w.k = s->as.for_loop.step_value;

    /* The bound is read once, before the loop. */
    if (over != NULL) {
        sequence_start(l, over, &w);
    } else {
        range_start(l, s, &w);
    }
    loop.continue_to = w.step;
    loop.break_to = w.exit;
    loop.outer = l->loop;
    loop.defers_at = l->defers;
    l->loop = &loop;
    l->b = w.body;
    /* The variable of the body: the counter of a range, or the element
       that the index reaches. A range without a name counts and reads
       nothing. */
    if (over == NULL) {
        if (sym != NULL) {
            bind_loop_name(l, sym, w.counter_type, lower_temp(l, w.counter));
        }
    } else {
        bind_element(l, s, &w, sym, index);
    }
    lower_block(l, s->as.for_loop.body);
    if (l->b != NULL) {
        ir_jump(l->f, l->b, w.step);
    }
    l->loop = loop.outer;
    l->b = w.step;
    if (over == NULL) {
        range_step(l, &w);
    } else {
        ir_assign(l->f, l->b, w.counter,
                  lower_temp(l, ir_binary(l->f, l->b, IR_ADD, IR_I64,
                                          lower_temp(l, w.counter),
                                          ir_int_op(IR_I64, w.k))));
        ir_jump(l->f, l->b, w.test);
    }
    l->b = w.exit;
}

static enum token_kind compound_op(enum token_kind op)
{
    switch (op) {
    case TOKEN_PLUS_ASSIGN: return TOKEN_PLUS;
    case TOKEN_MINUS_ASSIGN: return TOKEN_MINUS;
    case TOKEN_STAR_ASSIGN: return TOKEN_STAR;
    case TOKEN_SLASH_ASSIGN: return TOKEN_SLASH;
    case TOKEN_PERCENT_ASSIGN: return TOKEN_PERCENT;
    case TOKEN_AMP_ASSIGN: return TOKEN_AMP;
    case TOKEN_PIPE_ASSIGN: return TOKEN_PIPE;
    case TOKEN_CARET_ASSIGN: return TOKEN_CARET;
    case TOKEN_SHL_ASSIGN: return TOKEN_SHL;
    case TOKEN_PLUS_WRAP_ASSIGN: return TOKEN_PLUS_WRAP;
    case TOKEN_MINUS_WRAP_ASSIGN: return TOKEN_MINUS_WRAP;
    case TOKEN_STAR_WRAP_ASSIGN: return TOKEN_STAR_WRAP;
    default: return TOKEN_SHR;
    }
}

/* DESIGN: `*p = try f();` gives the call the address of the place it
   assigns to. The place is read once, before the call, so a target that
   computes an address runs its parts exactly once.

   Three targets have no address to hand over. A place the back end keeps
   in a temporary has none, and a bitfield has none. A compound
   assignment wants the operand in the place, not the result. Each of
   them takes a slot of the frame instead, and the value moves from there
   into the place. A local of an aggregate type has a place of its own. */
static struct ir_operand call_into_slot(struct lowerer *l,
                                        const struct expr *call,
                                        const struct place *p)
{
    struct ir_operand out =
        lower_temp(l, ir_slot(l->f, l->b, lower_vtype_of(l, call->type)));
    struct ir_operand err;

    l->out_address = out;
    err = lower_call(l, call);
    lower_handle_error(l, call, err, out, true, lower_none());
    return lower_temp(l, ir_load(l->f, l->b, p->type, out));
}

/* An assignment evaluates the place first and the value second. A
   compound assignment reads the old value before it evaluates the new
   operand, as x = x + e reads x first. */
static void lower_assign(struct lowerer *l, const struct stmt *s)
{
    const struct expr *target = s->as.assign.target;
    const struct expr *value = s->as.assign.value;
    bool handled = lower_is_handled_call(value) && value->as.call.out != NULL;
    struct place p;
    struct ir_operand old = lower_none();
    struct ir_operand v;

    if (!lower_place(l, target, &p)) {
        return;
    }
    /* The place itself is the out parameter of the call that fills it. */
    if (handled && !p.in_temp && !p.bitfield &&
        s->as.assign.op == TOKEN_ASSIGN) {
        struct ir_operand err;
        l->out_address = p.address;
        err = lower_call(l, value);
        lower_handle_error(l, value, err, p.address, true, lower_none());
        return;
    }
    if (lower_is_aggregate(target->type)) {
        v = lower_expr(l, value);
        ir_memcopy(l->f, l->b, p.address, v, lower_vtype_of(l, target->type));
        return;
    }
    if (s->as.assign.op != TOKEN_ASSIGN) {
        old = lower_read_place(l, &p);
    }
    v = handled ? call_into_slot(l, value, &p) : lower_expr(l, value);
    if (s->as.assign.op != TOKEN_ASSIGN) {
        enum token_kind op = compound_op(s->as.assign.op);
        struct ir_operand checked =
            lower_binary_checks(l, op, target->type, old, v,
                                target->pos.line);
        v = checked.kind != IR_NONE
                ? checked
                : lower_temp(l, ir_binary(l->f, l->b,
                                          lower_binary_op(op, target->type),
                                          p.type, old, v));
    }
    if (p.in_temp) {
        ir_assign(l->f, l->b, p.temp, v);
    } else if (p.bitfield) {
        /* DESIGN: a wrapping operator keeps the low bits of its result,
           which is the wrap at the width of the field, so the store
           needs no check. Every other value is checked against the
           width. */
        switch (s->as.assign.op) {
        case TOKEN_PLUS_WRAP_ASSIGN:
        case TOKEN_MINUS_WRAP_ASSIGN:
        case TOKEN_STAR_WRAP_ASSIGN:
            break;
        default:
            lower_bitfield_check(l, p.bits, v, target->pos.line);
            break;
        }
        ir_bitstore(l->f, l->b, p.type, v, p.address, p.agg, p.field);
    } else {
        ir_store(l->f, l->b, p.type, v, p.address);
        if (p.typed.type != IR_VOID) {
            ir_type_access(l->b, p.typed, p.member);
        }
    }
}

/* Whether e is a call of a function that returns `never`. */
static bool lower_calls_never(const struct expr *e)
{
    const struct type *t = e->kind == EXPR_CALL && e->as.call.callee != NULL
                               ? e->as.call.callee->type
                               : NULL;

    return t != NULL && t->kind == TYPE_FN && t->never;
}

/* DESIGN: a class value made by a `let` is torn down at the exit of its
   block, by `M-4` of docs/v2-spec.md, as if a `defer` after the `let`
   tore it down, and an array of them last to first. sema_needs_teardown
   says which. A heap object is never torn down by itself, and `delete`
   is the only way to free one. */
static void destroy_local(struct lowerer *l, const struct symbol *sym)
{
    lower_destroy_owned(l, sym->type, lower_temp(l, sym->ir), false);
}

/* `let (a, b) = e;`. The value stands in the place of the statement,
   and every name takes the element that stands for it. */
static void destructure(struct lowerer *l, const struct stmt *s)
{
    const struct symbol *value = s->as.let.symbol;
    const struct type *t = value->type;
    size_t i;

    for (i = 0; i < s->as.let.name_count; i++) {
        struct symbol *bound = s->as.let.names[i].symbol;
        struct ir_operand at =
            lower_offset_address(l, lower_temp(l, value->ir),
                                 lower_field_offset(l, t, &t->fields[i].name));
        if (bound == NULL) {
            return;
        }
        if (lower_is_aggregate(bound->type)) {
            ir_memcopy(l->f, l->b, lower_temp(l, bound->ir), at,
                       lower_vtype_of(l, bound->type));
        } else if (bound->address_taken) {
            ir_store(l->f, l->b, lower_ir_type_of(bound->type),
                     lower_temp(l,
                                ir_load(l->f, l->b,
                                        lower_ir_type_of(bound->type), at)),
                     lower_temp(l, bound->ir));
        } else {
            bound->ir = ir_load(l->f, l->b, lower_ir_type_of(bound->type), at);
        }
    }
}

/* DESIGN: `let v = o else { }` on a `?T` of a value builds o in a slot of
   its own and tests its flag. The path where it is there copies the value
   into v. The other runs the `else`, which leaves. */
static void lower_let_unwrap(struct lowerer *l, const struct stmt *s)
{
    struct symbol *sym = s->as.let.symbol;
    const struct type *t = s->as.let.value->type;
    struct ir_operand held =
        lower_temp(l, ir_entry_slot(l->f, lower_vtype_of(l, t)));
    struct ir_block *have = lower_new_block(l);
    struct ir_block *missing = lower_new_block(l);
    struct ir_block *rest = lower_new_block(l);
    struct ir_operand place;

    lower_build_into(l, s->as.let.value, held);
    if (l->b == NULL || sym == NULL) {
        return;
    }
    place = lower_temp(l, sym->ir);
    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8,
                                      lower_optional_flag(l, t, held),
                                      ir_int_op(IR_I8, 0))),
              have, missing);
    l->b = have;
    if (lower_is_aggregate(sym->type)) {
        ir_memcopy(l->f, l->b, place, held, lower_vtype_of(l, sym->type));
    } else {
        ir_store(l->f, l->b, lower_ir_type_of(sym->type),
                 lower_temp(l, ir_load(l->f, l->b,
                                       lower_ir_type_of(sym->type), held)),
                 place);
    }
    ir_jump(l->f, l->b, rest);
    l->b = missing;
    lower_block(l, s->as.let.otherwise);
    if (l->b != NULL) {
        ir_jump(l->f, l->b, rest);
    }
    l->b = rest;
}

/* `let m = p else { }` is the one check of the nullable rules that emits
   anything. It emits what the program wrote: a comparison against `none`
   and the block that leaves. The binding below it is the same value,
   narrowed by the branch. */
static void lower_let_else(struct lowerer *l, const struct stmt *s)
{
    const struct symbol *sym = s->as.let.symbol;
    struct ir_block *otherwise;
    struct ir_block *rest;
    struct ir_operand held;

    if (s->as.let.otherwise == NULL || l->b == NULL) {
        return;
    }
    otherwise = lower_new_block(l);
    rest = lower_new_block(l);
    held = lower_temp(l, sym->ir);
    if (sym->address_taken || lower_none_in_first_word(sym->type)) {
        held = lower_temp(l, ir_load(l->f, l->b, IR_PTR, held));
    }
    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, held,
                                      ir_int_op(IR_PTR, 0))),
              otherwise, rest);
    l->b = otherwise;
    lower_block(l, s->as.let.otherwise);
    /* The block leaves, which the checker refused to compile otherwise,
       so nothing joins it back to the rest. */
    if (l->b != NULL) {
        ir_jump(l->f, l->b, rest);
    }
    l->b = rest;
}

static void lower_let_value(struct lowerer *l, const struct stmt *s)
{
    struct symbol *sym = s->as.let.symbol;
    struct ir_operand v;

    /* `let c = alloc T(args) catch e { }`: the object goes on the heap,
       its `construct` runs, and the handler may put another pointer in
       c's place with `yield`. */
    if (s->as.let.value->kind == EXPR_ALLOC &&
        s->as.let.value->as.alloc.value != NULL &&
        s->as.let.value->as.alloc.value->kind == EXPR_CALL &&
        s->as.let.value->as.alloc.value->as.call.builds != NULL) {
        const struct expr *call = s->as.let.value->as.alloc.value;
        /* The object is of the class the call builds, which the `let`
           may name by a base or an interface, by T285 of
           docs/audit/tests-findings.md. */
        const struct type *built = s->as.let.value->type->element;
        struct ir_operand place = lower_temp(l, sym->ir);
        struct ir_operand size = lower_size_operand(l, built);
        struct ir_operand object = lower_new_memory(l, built, size);
        struct ir_operand err;
        ir_store(l->f, l->b, IR_PTR, object, place);
        err = lower_construct(l, call, object);
        if (err.kind != IR_NONE) {
            lower_handle_error(l, call, err, place, true, object);
        }
        lower_let_else(l, s);
        return;
    }
    if (s->as.let.otherwise != NULL &&
        s->as.let.value->type->kind == TYPE_OPTIONAL) {
        lower_let_unwrap(l, s);
        return;
    }
    /* `let n = f(args) catch e { }`: the call writes n through the out
       parameter the compiler supplies, and the handler runs on an
       error. */
    if (lower_is_handled_call(s->as.let.value)) {
        struct ir_operand out = lower_temp(l, sym->ir);
        struct ir_operand err;
        bool has_out = s->as.let.value->as.call.out != NULL;
        l->out_address = out;
        err = lower_call(l, s->as.let.value);
        lower_handle_error(l, s->as.let.value, err, out, has_out,
                           lower_none());
        /* DESIGN: the binding is a local of its type and is torn down at
           the end of its block like any other. It is registered after the
           handler, which leaves the block when `T(args)` fails, so every
           path that reaches this point has an object in the slot. */
        if (has_out && sema_needs_teardown(sym->type)) {
            push_exit_action(l, NULL, sym);
        }
        lower_let_else(l, s);
        return;
    }
    /* A function with its context is an aggregate that may be `none`, so
       the `else` below reads it as well. */
    if (lower_is_aggregate(sym->type)) {
        lower_build_into(l, s->as.let.value, lower_temp(l, sym->ir));
        if (sema_needs_teardown(sym->type)) {
            push_exit_action(l, NULL, sym);
        }
        if (!lower_none_in_first_word(sym->type)) {
            return;
        }
    } else {
        v = lower_expr(l, s->as.let.value);
        /* A local that is not address-taken gets a temporary of its own.
           An assignment to the variable it was copied from leaves it
           unchanged. */
        if (sym->address_taken) {
            ir_store(l->f, l->b, lower_ir_type_of(sym->type), v,
                     lower_temp(l, sym->ir));
        } else {
            sym->ir = ir_unary(l->f, l->b, IR_COPY,
                               lower_ir_type_of(sym->type), v);
        }
    }
    lower_let_else(l, s);
}

/* Whether the temporary of sym is a slot of the entry block, which
   lower_reserve_slots gave it. */
static bool in_slot(const struct lowerer *l, const struct symbol *sym)
{
    const struct ir_block *entry = l->f->blocks[0];
    size_t i;

    if (sym == NULL ||
        !(sym->address_taken || lower_is_aggregate(sym->type))) {
        return false;
    }
    for (i = 0; i < entry->count && entry->insts[i].op == IR_SLOT; i++) {
        if (entry->insts[i].result == sym->ir) {
            return true;
        }
    }
    return false;
}

/* DESIGN: the slot of a local lives from its `let` to the end of its
   block, which "Memory model" in docs/decisions.md gives as the
   lexical block scoping of C. The `let` starts the lifetime of the slot,
   and an exit action ends it on every exit of the block, after the
   teardown of the local, which the `let` registers later and so runs
   first. llc then lays two slots that never live at the same time over
   one place of the frame. A closure never outlives the call it is an
   argument of, and a pointer to a local after its block is a dangling
   pointer, as in C. A slot that lowering made for anything other than a
   `let` keeps the whole function. */
static void start_lifetime(struct lowerer *l, const struct symbol *sym)
{
    struct exit_action *action;

    if (!in_slot(l, sym)) {
        return;
    }
    ir_lifetime(l->f, l->b, IR_LIFE_START, lower_temp(l, sym->ir));
    action = new_exit_action(l);
    action->life_end = true;
    action->slot = sym->ir;
}

static void lower_let(struct lowerer *l, const struct stmt *s)
{
    size_t i;

    start_lifetime(l, s->as.let.symbol);
    for (i = 0; i < s->as.let.name_count; i++) {
        start_lifetime(l, s->as.let.names[i].symbol);
    }
    lower_let_value(l, s);
    if (s->as.let.name_count > 0 && l->b != NULL) {
        destructure(l, s);
    }
}

/* DESIGN: an assertion is a branch to a block that calls the runtime,
   which ends the program. The failure block carries a flag. The build
   that compiles the program cuts the branch, and the ordinary passes
   remove the block, the call and the text. */
static void assert_branch(struct lowerer *l, struct ir_operand cond,
                          const struct ir_global *text)
{
    struct ir_block *fail = lower_new_block(l);
    struct ir_block *rest = lower_new_block(l);
    struct ir_operand args[2];

    fail->fail = IR_FAIL_ASSERT;
    ir_branch(l->f, l->b, cond, rest, fail);
    l->b = fail;
    args[0] = lower_temp(l, ir_addr(l->f, l->b, ir_global_op(text)));
    args[1] = ir_int_op(IR_I64, text->size - 1);
    lower_rt_call(l, RT_FN_ASSERT_FAILED, args);
    l->b = rest;
}

/* DESIGN: the cursor moves to the line of the statement before anything
   of it is emitted, so `-g` writes one `.loc` per statement. A statement
   that holds a block leaves the cursor on the last line of the block.
   That is where the code after the block comes from. */
static void lower_stmt_kind(struct lowerer *l, const struct stmt *s);

static void lower_stmt(struct lowerer *l, const struct stmt *s)
{
    lower_stmt_kind(l, s);
    /* The call of the base's `construct` is the first statement of the
       body. A call that cannot fail built the base part once it ended,
       and the error path of one that can fail said so itself. */
    if (s == l->base_call) {
        if (s->as.expr->as.call.handler.kind == HANDLE_NONE &&
            l->b != NULL) {
            ir_assign(l->f, l->b, l->base_built, ir_int_op(IR_I8, 1));
        }
        l->base_failed = false;
    }
}

/* The test of a switch on over, a value of type t, against one value of
   an arm: the comparison of `==` on two texts, or of two integers. */
static struct ir_operand arm_test(struct lowerer *l,
                                  const struct type *t,
                                  struct ir_operand over,
                                  const struct expr *of)
{
    struct ir_operand value = lower_expr(l, of);

    if (t->kind == TYPE_STR) {
        return lower_compare_text(l, TOKEN_EQ, t, over, value);
    }
    return lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, over, value));
}

/* DESIGN: a switch lowers to a chain of comparisons, one per value in
   the order of the text, with one block per arm and one join. The back
   end turns a dense chain of integers into a jump table where it pays.
   The bytes of a `str` are compared arm by arm, by `S-15`. */
static void lower_switch(struct lowerer *l, const struct stmt *s)
{
    struct ir_block *join = NULL;
    const struct type *t = s->as.switch_stmt.value->type;
    struct ir_operand over;
    size_t i;
    size_t j;
    struct defers arm_scope;

    /* The value of a `str` is the address of its pointer and length. */
    over = lower_expr(l, s->as.switch_stmt.value);
    if (t->kind != TYPE_STR) {
        over = lower_temp(l, ir_unary(l->f, l->b, IR_COPY,
                                      lower_ir_type_of(t), over));
    }
    for (i = 0; i < s->as.switch_stmt.count && l->b != NULL; i++) {
        struct ir_block *arm = lower_new_block(l);
        struct ir_block *next_test = lower_new_block(l);
        const struct switch_arm *at = &s->as.switch_stmt.arms[i];
        for (j = 0; j < at->value_count; j++) {
            struct ir_block *other =
                j + 1 < at->value_count ? lower_new_block(l) : next_test;
            struct ir_operand test = arm_test(l, t, over, at->values[j]);
            ir_branch(l->f, l->b, test, arm, other);
            l->b = other;
        }
        l->b = arm;
        memset(&arm_scope, 0, sizeof arm_scope);
        arm_scope.outer = l->defers;
        l->defers = &arm_scope;
        lower_stmt(l, at->body);
        if (l->b != NULL) {
            lower_run_defers(l, &arm_scope, false);
        }
        l->defers = arm_scope.outer;
        free(arm_scope.items);
        jump_to_join(l, &join);
        l->b = next_test;
    }
    if (l->b != NULL && s->as.switch_stmt.otherwise != NULL) {
        lower_stmt(l, s->as.switch_stmt.otherwise);
    }
    jump_to_join(l, &join);
    l->b = join;
}

/* DESIGN: R003 of "Rules of 2026-10-13". The checker takes a `switch`
   whose every arm and `else` end the path, and a `while true` without a
   `break` of its own, as the end of the path. The block after such a
   statement is one that no path of the program reaches: the exit of the
   loop, the join after the arms, or the test after the last arm of a
   `switch` that names every value. It ends in IR_UNREACHABLE, so the
   function needs no `return` there and no exit action runs. */
static void end_path(struct lowerer *l, const struct stmt *s)
{
    if (l->b != NULL && sema_ends_path(s, NULL)) {
        ir_unreachable(l->f, l->b);
        l->b = NULL;
    }
}

static void lower_stmt_kind(struct lowerer *l, const struct stmt *s)
{
    struct ir_operand v;

    if (s->pos.line > 0) {
        l->f->at_line = (uint32_t)s->pos.line;
    }
    switch (s->kind) {
    case STMT_LET:
        lower_let(l, s);
        return;
    /* `yield v` writes the value the failing call would have written and
       leaves the handler. */
    case STMT_YIELD: {
        const struct handling *h = l->handling;
        if (h == NULL) {
            return;
        }
        if (s->as.yielded != NULL && h->has_out) {
            lower_store_value(l, s->as.yielded->type, s->as.yielded, h->out);
        } else if (s->as.yielded != NULL) {
            lower_expr(l, s->as.yielded);
        }
        /* `yield` is an exit of the handler and of every block inside
           it, so the error ends here with their locals. */
        if (l->b != NULL) {
            lower_run_defers_to(l, h->defers_at, false);
        }
        if (l->b != NULL) {
            ir_jump(l->f, l->b, h->join);
            l->b = NULL;
        }
        return;
    }
    case STMT_CONST:
        /* Semantic analysis computed the value, and every use is a
           constant operand. */
        return;
    case STMT_EXPR:
        /* DESIGN: a call whose error a handler takes and whose result the
           statement drops writes the result into a slot of its own, as
           an operand does, since no place of a `let` is there to take
           it. */
        if (lower_is_handled_call(s->as.expr)) {
            lower_handled_operand(l, s->as.expr);
            return;
        }
        lower_expr(l, s->as.expr);
        /* The call of a function that never returns ended its block, and
           no statement after it runs. */
        if (lower_calls_never(s->as.expr) && l->b != NULL) {
            ir_unreachable(l->f, l->b);
            l->b = NULL;
        }
        return;
    case STMT_ASSIGN:
        lower_assign(l, s);
        return;
    case STMT_IF:
        lower_if(l, s);
        return;
    case STMT_WHILE:
        lower_loop(l, s);
        end_path(l, s);
        return;
    case STMT_FOR:
        if (s->as.for_loop.hooks.cursor != NULL) {
            lower_for_hooks(l, s);
            return;
        }
        lower_for(l, s);
        return;
    case STMT_SWITCH:
        lower_switch(l, s);
        end_path(l, s);
        return;
    /* DESIGN: the text of a failure is built here and lives in the
       read-only data of the module. The back end needs no formatting,
       and a build without assertions drops the whole string. */
    case STMT_ASSERT: {
        struct token_text text;
        struct text message = {0};
        struct ir_operand cond = lower_expr(l, s->as.assertion.cond);
        if (s->as.assertion.message.length > 0) {
            text_appendf(&message, "%s:%d: assertion failed: %.*s", l->file,
                         s->as.assertion.cond->pos.line,
                         (int)s->as.assertion.message.length,
                         s->as.assertion.message.bytes);
        } else {
            text_appendf(&message, "%s:%d: assertion failed: %.*s", l->file,
                         s->as.assertion.cond->pos.line,
                         (int)s->as.assertion.text.length,
                         s->as.assertion.text.bytes);
        }
        text.bytes = text_cstr(&message);
        text.length = message.length;
        assert_branch(l, cond, lower_literal_global(l, &text));
        text_free(&message);
        return;
    }
    case STMT_DEFER:
        push_exit_action(l, s->as.deferred, NULL);
        return;
    case STMT_FAIL:
        lower_fail(l, s);
        return;
    case STMT_BREAK:
        lower_run_defers_to(l, l->loop->defers_at, false);
        if (l->b != NULL) {
            ir_jump(l->f, l->b, l->loop->break_to);
        }
        l->b = NULL;
        return;
    case STMT_CONTINUE:
        lower_run_defers_to(l, l->loop->defers_at, false);
        if (l->b != NULL) {
            ir_jump(l->f, l->b, l->loop->continue_to);
        }
        l->b = NULL;
        return;
    case STMT_RETURN:
        /* DESIGN: a `may fail` function puts what it computed through
           its out pointer and returns `none` on the error channel, which
           is the convention its callers already read. The value is
           written before the deferred statements run, as it is for an
           ordinary `return`. */
        if (l->result_out.kind != IR_NONE && s->as.return_value != NULL) {
            lower_store_value(l, s->as.return_value->type, s->as.return_value,
                              l->result_out);
            lower_run_defers_to(l, NULL, false);
            if (l->b != NULL) {
                ir_ret(l->f, l->b, IR_PTR, ir_int_op(IR_PTR, 0));
            }
            l->b = NULL;
            return;
        }
        if (s->as.return_value == NULL) {
            lower_run_defers_to(l, NULL, false);
            if (l->b == NULL) {
                return;
            }
            /* A `may fail` function without a result reports success at
               its closing brace and at every `return`. */
            if (l->may_fail) {
                ir_ret(l->f, l->b, IR_PTR, ir_int_op(IR_PTR, 0));
            } else {
                ir_ret(l->f, l->b, IR_VOID, lower_none());
            }
        } else {
            v = lower_expr(l, s->as.return_value);
            /* The value is computed before the deferred statements run,
               so a `defer` cannot change what the function returns. A
               function without one keeps the value where it is. The
               value has the type the function returns, which differs
               from that of the expression where `return` wraps it into a
               `?T`. */
            if (lower_has_defers(l)) {
                v = l->f->result == IR_AGG
                        ? read_out(l, s->as.return_value, v)
                        : lower_temp(l, ir_unary(l->f, l->b, IR_COPY,
                                                 l->f->result, v));
            }
            lower_run_defers_to(l, NULL, false);
            if (l->b == NULL) {
                return;
            }
            ir_ret(l->f, l->b, l->f->result == IR_AGG ? IR_PTR : l->f->result,
                   v);
        }
        l->b = NULL;
        return;
    case STMT_BLOCK:
        lower_block(l, s->as.block);
        return;
    }
}

/* A deferred statement runs while its scope is left. It leaves neither
   that scope nor one around it, so what it declares goes into a scope of
   its own. */
static void run_deferred_stmt(struct lowerer *l, const struct defers *scope,
                              const struct stmt *s)
{
    struct defers *outer = l->defers;
    struct defers own;

    memset(&own, 0, sizeof own);
    own.outer = scope->outer;
    l->defers = &own;
    lower_stmt(l, s);
    l->defers = outer;
    free(own.items);
}

/* Run the statements of one block scope, last declared first. failing
   marks an exit that gives an error. */
void lower_run_defers(struct lowerer *l, const struct defers *scope,
                      bool failing)
{
    size_t i;

    for (i = scope->count; i > 0 && l->b != NULL; i--) {
        const struct exit_action *action = &scope->items[i - 1];
        /* DESIGN: an exit of the function writes no end of a lifetime.
           Where no other action runs, the return reads the value of an
           aggregate where it stands, in the slot of the local `return v`
           names, after these actions. The return itself ends every slot. */
        if (action->life_end) {
            if (!l->leaving) {
                ir_lifetime(l->f, l->b, IR_LIFE_END,
                            lower_temp(l, action->slot));
            }
        } else if (action->unbuild) {
            if (failing) {
                lower_unbuild(l);
            }
        } else if (action->error) {
            if (action->local == NULL || action->local != l->moved) {
                lower_object_call(l, RT_FN_DELETE,
                                  lower_temp(l, action->error_temp),
                                  action->error_type);
            }
        } else if (action->stmt != NULL) {
            run_deferred_stmt(l, scope, action->stmt);
        } else {
            destroy_local(l, action->local);
        }
    }
}

/* Run every scope from the innermost out to stop, which is not run. */
void lower_run_defers_to(struct lowerer *l, const struct defers *stop,
                         bool failing)
{
    const struct defers *scope;
    bool outer_leaving = l->leaving;

    /* A deferred statement on the way may leave through an exit of its
       own, which sets leaving for its own walk alone. */
    l->leaving = stop == NULL;
    for (scope = l->defers; scope != stop; scope = scope->outer) {
        lower_run_defers(l, scope, failing);
    }
    l->leaving = outer_leaving;
}

/* Anti has no labels, so a statement after return, break or continue is
   unreachable. Lowering skips it. */
void lower_block(struct lowerer *l, const struct block *b)
{
    struct defers scope;
    size_t i;

    memset(&scope, 0, sizeof scope);
    scope.outer = l->defers;
    l->defers = &scope;
    for (i = 0; i < b->count && l->b != NULL; i++) {
        lower_stmt(l, b->stmts[i]);
    }
    /* The closing brace is an exit of the block, and never an error. */
    lower_run_defers(l, &scope, false);
    l->defers = scope.outer;
    free(scope.items);
}

static void reserve_handler(struct lowerer *l, struct ir_block *entry,
                            const struct handler *h)
{
    if (h->kind == HANDLE_BLOCK && h->body != NULL) {
        lower_reserve_slots(l, entry, h->body);
    }
}

/* The handler of the failing call that e is, or that `alloc T(args)`
   runs. */
static void reserve_call_handler(struct lowerer *l, struct ir_block *entry,
                                 const struct expr *e)
{
    if (e == NULL) {
        return;
    }
    if (e->kind == EXPR_ALLOC && e->as.alloc.value != NULL) {
        e = e->as.alloc.value;
    }
    if (e->kind == EXPR_CALL) {
        reserve_handler(l, entry, &e->as.call.handler);
    }
}

static void reserve_stmt(struct lowerer *l, struct ir_block *entry,
                         const struct stmt *s)
{
    struct symbol *sym;
    size_t j;

    switch (s->kind) {
    case STMT_LET:
        sym = s->as.let.symbol;
        if (sym->address_taken || lower_is_aggregate(sym->type)) {
            sym->ir = ir_slot(l->f, entry, lower_vtype_of(l, sym->type));
        }
        /* The names of `let (a, b) = e;` are locals like any other,
           and the value they come from is the symbol above. */
        for (j = 0; j < s->as.let.name_count; j++) {
            struct symbol *bound = s->as.let.names[j].symbol;
            if (bound != NULL &&
                (bound->address_taken || lower_is_aggregate(bound->type))) {
                bound->ir = ir_slot(l->f, entry,
                                    lower_vtype_of(l, bound->type));
            }
        }
        reserve_call_handler(l, entry, s->as.let.value);
        if (s->as.let.otherwise != NULL) {
            lower_reserve_slots(l, entry, s->as.let.otherwise);
        }
        break;
    case STMT_EXPR:
        reserve_call_handler(l, entry, s->as.expr);
        break;
    case STMT_ASSIGN:
        reserve_call_handler(l, entry, s->as.assign.value);
        break;
    case STMT_IF:
        for (j = 0; j < s->as.if_chain.count; j++) {
            lower_reserve_slots(l, entry, s->as.if_chain.branches[j].body);
        }
        if (s->as.if_chain.else_body != NULL) {
            lower_reserve_slots(l, entry, s->as.if_chain.else_body);
        }
        break;
    case STMT_WHILE:
        lower_reserve_slots(l, entry, s->as.loop.body);
        break;
    case STMT_FOR:
        /* The element of a `for` over an array or a slice is copied
           into a place of its own when it is an aggregate. */
        sym = s->as.for_loop.element != NULL ? s->as.for_loop.element
              : s->as.for_loop.name_count > 0
                  ? s->as.for_loop
                        .names[s->as.for_loop.name_count - 1].symbol
                  : NULL;
        if (sym != NULL &&
            (sym->address_taken || lower_is_aggregate(sym->type))) {
            sym->ir = ir_slot(l->f, entry, lower_vtype_of(l, sym->type));
        }
        /* The index of `for i, x in items` has a place of its own when a
           closure captures it. So has each name of a pattern, and one
           that is an aggregate always. */
        for (j = 0; j < s->as.for_loop.name_count; j++) {
            struct symbol *name = s->as.for_loop.names[j].symbol;
            bool read = s->as.for_loop.element != NULL;
            if (name == NULL || name == sym ||
                (j + 1 == s->as.for_loop.name_count && !read)) {
                continue;
            }
            if (name->address_taken ||
                (read && lower_is_aggregate(name->type))) {
                name->ir = ir_slot(l->f, entry,
                                   lower_vtype_of(l, name->type));
            }
        }
        lower_reserve_slots(l, entry, s->as.for_loop.body);
        break;
    case STMT_DEFER:
        reserve_stmt(l, entry, s->as.deferred);
        break;
    case STMT_SWITCH:
        for (j = 0; j < s->as.switch_stmt.count; j++) {
            reserve_stmt(l, entry, s->as.switch_stmt.arms[j].body);
        }
        if (s->as.switch_stmt.otherwise != NULL) {
            reserve_stmt(l, entry, s->as.switch_stmt.otherwise);
        }
        break;
    case STMT_BLOCK:
        lower_reserve_slots(l, entry, s->as.block);
        break;
    default:
        break;
    }
}

void lower_reserve_slots(struct lowerer *l, struct ir_block *entry,
                         const struct block *b)
{
    size_t i;

    for (i = 0; i < b->count; i++) {
        reserve_stmt(l, entry, b->stmts[i]);
    }
}
