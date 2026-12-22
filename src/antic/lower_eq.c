/* The default `==` of a struct, a tuple, an array and a `?T`, which
   `a == b` gives on a type without `operator fn eq`. */

#include <string.h>

#include "lower_lowerer.h"

/* DESIGN: the default compares the parts of the two values in order and
   leaves at the first that differs, so a part after it is never read and
   no `operator fn eq` of a later part runs. Each part compares as its own
   `==` does: a number by its value, which makes zero of either sign one
   value and NaN equal to nothing, a `str` by its bytes, a pointer by its
   address and a function by its code. A part with `operator fn eq` goes
   through that function, a Regex through its text and its mode, and any
   other struct part through its fields.

   DESIGN: the default `==` here and the default hash of lower_hash.c take
   each part by one rule, lower_part_of, and each switches over every kind
   it gives. Two values that `==` finds equal then hash alike, by `T-17`
   of docs/v2-spec.md. */

/* The comparison under way: the result, 1 until a part differs, and the
   block that writes 0 into it. */
struct comparison {
    uint32_t result;
    struct ir_block *differ;
};

/* Go on in a new block when same holds, and to the block that records a
   difference when it does not. */
static void require(struct lowerer *l, struct comparison *cmp,
                    struct ir_operand same)
{
    struct ir_block *next = lower_new_block(l);

    ir_branch(l->f, l->b, same, next, cmp->differ);
    l->b = next;
}

/* Call fn with the addresses a and b, which pass the operands whether fn
   takes them by value or through a pointer. */
static struct ir_operand call_eq(struct lowerer *l, struct ir_function *fn,
                                 struct ir_operand a, struct ir_operand b)
{
    struct ir_operand args[2];

    args[0] = a;
    args[1] = b;
    return lower_temp(l, ir_call(l->f, l->b, IR_I8, ir_func_op(fn), args, 2));
}

/* Whether the Regex values at a and b have one text and one mode, which
   the runtime answers from their handles. */
static struct ir_operand same_pattern(struct lowerer *l, struct ir_operand a,
                                      struct ir_operand b)
{
    struct ir_operand args[2];

    args[0] = lower_temp(l, ir_load(l->f, l->b, IR_PTR, a));
    args[1] = lower_temp(l, ir_load(l->f, l->b, IR_PTR, b));
    return lower_rt_call(l, RT_FN_PATTERN_SAME, args);
}

enum lower_part lower_part_of(const struct type *t, struct expr *const *calls,
                              size_t count, const struct expr **own)
{
    *own = NULL;
    if (!lower_is_aggregate(t)) {
        return LOWER_PART_VALUE;
    }
    /* The object of a pointer to an interface stands where the code of a
       function does, and `==` compares it alone, by `C-16`. */
    if (types_is_interface_pointer(t)) {
        return LOWER_PART_CODE;
    }
    if (types_is_regex(t)) {
        return LOWER_PART_PATTERN;
    }
    *own = types_hook_call(calls, count, t);
    if (*own != NULL) {
        return LOWER_PART_OWN;
    }
    switch (t->kind) {
    case TYPE_STR:
        return LOWER_PART_TEXT;
    case TYPE_FN:
        return LOWER_PART_CODE;
    case TYPE_STRUCT:
        return t->is_union ? LOWER_PART_NONE : LOWER_PART_FIELDS;
    case TYPE_TUPLE:
        return LOWER_PART_FIELDS;
    case TYPE_ARRAY:
        return LOWER_PART_ARRAY;
    case TYPE_OPTIONAL:
        return LOWER_PART_OPTIONAL;
    default:
        /* The checker gives the default to no other part: a slice, a
           union and a class without the hook have neither `eq` nor
           `hash`, by `T-17` of docs/v2-spec.md. */
        return LOWER_PART_NONE;
    }
}

/* Whether the scalars x and y of type t are equal, as an i8. */
static struct ir_operand same_value(struct lowerer *l, const struct type *t,
                                    struct ir_operand x, struct ir_operand y)
{
    enum ir_type type = lower_ir_type_of(t);
    enum ir_op op = type == IR_F32 || type == IR_F64 ? IR_FEQ : IR_EQ;

    return lower_temp(l, ir_binary(l->f, l->b, op, IR_I8, x, y));
}

/* Whether the words at offset from a and from b are one address, as an
   i8. */
static struct ir_operand same_word(struct lowerer *l, struct ir_operand a,
                                   struct ir_operand b,
                                   struct ir_operand offset)
{
    struct ir_operand x = lower_temp(
        l, ir_load(l->f, l->b, IR_PTR, lower_offset_address(l, a, offset)));
    struct ir_operand y = lower_temp(
        l, ir_load(l->f, l->b, IR_PTR, lower_offset_address(l, b, offset)));

    return lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, x, y));
}

static void compare_at(struct lowerer *l, const struct expr *e,
                       struct comparison *cmp, struct ir_operand a,
                       struct ir_operand b, const struct type *t);

/* The fields of the struct t at a and b, in order, but the unit breaks. */
static void compare_fields(struct lowerer *l, const struct expr *e,
                           struct comparison *cmp, struct ir_operand a,
                           struct ir_operand b, const struct type *t)
{
    uint32_t agg = lower_agg_of(l, t);
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        const struct struct_field *f = &t->fields[i];
        if (types_field_is_unit_break(f)) {
            continue;
        }
        if (f->bits != 0) {
            enum ir_type type = lower_ir_type_of(f->type);
            struct ir_operand x = lower_temp(
                l, ir_bitload(l->f, l->b, type, a, agg, (uint32_t)i));
            struct ir_operand y = lower_temp(
                l, ir_bitload(l->f, l->b, type, b, agg, (uint32_t)i));
            require(l, cmp, same_value(l, f->type, x, y));
        } else {
            /* The first field stands at the address of the value, which
               every other part of lowering writes it through. */
            struct ir_operand offset =
                i == 0 ? lower_zero()
                       : ir_sym_operand(l->m, ir_sym_offset_of(l->m, agg,
                                                               (uint32_t)i));
            struct ir_operand x = lower_offset_address(l, a, offset);
            struct ir_operand y = lower_offset_address(l, b, offset);
            compare_at(l, e, cmp, x, y, f->type);
        }
    }
}

/* Two values of the `?T` t at a and b: both empty, or both holding equal
   values. */
static void compare_optional(struct lowerer *l, const struct expr *e,
                             struct comparison *cmp, struct ir_operand a,
                             struct ir_operand b, const struct type *t)
{
    struct ir_operand x = lower_optional_flag(l, t, a);
    struct ir_operand y = lower_optional_flag(l, t, b);
    struct ir_block *held = lower_new_block(l);
    struct ir_block *join = lower_new_block(l);

    require(l, cmp, lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, x, y)));
    ir_branch(l->f, l->b, x, held, join);
    l->b = held;
    compare_at(l, e, cmp, a, b, t->element);
    ir_jump(l->f, l->b, join);
    l->b = join;
}

/* Two arrays of type t at a and b, element by element through every
   level of the array. The walk leaves at the first element that differs,
   as require does for every part. */
static void compare_array(struct lowerer *l, const struct expr *e,
                          struct comparison *cmp, struct ir_operand a,
                          struct ir_operand b, const struct type *t)
{
    struct ir_operand count = lower_array_count(l, t);
    const struct type *element = t;
    struct ir_operand size;
    struct ir_block *test = lower_new_block(l);
    struct ir_block *body = lower_new_block(l);
    struct ir_block *done = lower_new_block(l);
    uint32_t index;
    struct ir_operand offset;

    while (element->kind == TYPE_ARRAY) {
        element = element->element;
    }
    size = lower_size_operand(l, element);
    index = ir_unary(l->f, l->b, IR_COPY, IR_I64, ir_int_op(IR_I64, 0));
    ir_jump(l->f, l->b, test);
    l->b = test;
    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_SLT, IR_I8,
                                      lower_temp(l, index), count)),
              body, done);
    l->b = body;
    offset = lower_temp(l, ir_binary(l->f, l->b, IR_MUL, IR_I64,
                                     lower_temp(l, index), size));
    {
        struct ir_operand x = lower_temp(l, ir_ptradd(l->f, l->b, a, offset));
        struct ir_operand y = lower_temp(l, ir_ptradd(l->f, l->b, b, offset));
        compare_at(l, e, cmp, x, y, element);
    }
    ir_assign(l->f, l->b, index,
              lower_temp(l, ir_binary(l->f, l->b, IR_ADD, IR_I64,
                                      lower_temp(l, index),
                                      ir_int_op(IR_I64, 1))));
    ir_jump(l->f, l->b, test);
    l->b = done;
}

/* Compare the values of type t in memory at a and b. */
static void compare_at(struct lowerer *l, const struct expr *e,
                       struct comparison *cmp, struct ir_operand a,
                       struct ir_operand b, const struct type *t)
{
    const struct expr *own;

    switch (lower_part_of(t, e->as.binary.eq_calls, e->as.binary.eq_count,
                          &own)) {
    case LOWER_PART_NONE:
        return;
    case LOWER_PART_VALUE: {
        enum ir_type type = lower_ir_type_of(t);
        struct ir_operand x = lower_temp(l, ir_load(l->f, l->b, type, a));
        struct ir_operand y = lower_temp(l, ir_load(l->f, l->b, type, b));
        require(l, cmp, same_value(l, t, x, y));
        return;
    }
    case LOWER_PART_TEXT:
        require(l, cmp, lower_compare_text(l, TOKEN_EQ, t, a, b));
        return;
    case LOWER_PART_CODE:
        require(l, cmp, same_word(l, a, b, lower_zero()));
        return;
    case LOWER_PART_OWN:
        require(l, cmp, call_eq(l, lower_callee_function(
                                       l, own->as.call.callee->symbol),
                                a, b));
        return;
    case LOWER_PART_PATTERN:
        require(l, cmp, same_pattern(l, a, b));
        return;
    case LOWER_PART_FIELDS:
        compare_fields(l, e, cmp, a, b, t);
        return;
    case LOWER_PART_ARRAY:
        compare_array(l, e, cmp, a, b, t);
        return;
    case LOWER_PART_OPTIONAL:
        compare_optional(l, e, cmp, a, b, t);
        return;
    }
}

struct ir_operand lower_equals(struct lowerer *l, const struct expr *e)
{
    const struct type *t = e->as.binary.left->type;
    const struct expr *later = e->as.binary.right;
    struct ir_operand a = lower_held_operand(
        l, e->as.binary.left, lower_expr(l, e->as.binary.left), &later, 1);
    struct ir_operand b = lower_expr(l, e->as.binary.right);
    struct ir_block *done = lower_new_block(l);
    struct comparison cmp;
    struct ir_operand result;

    cmp.result = ir_unary(l->f, l->b, IR_COPY, IR_I8, ir_int_op(IR_I8, 1));
    cmp.differ = lower_new_block(l);
    compare_at(l, e, &cmp, a, b, t);
    ir_jump(l->f, l->b, done);
    l->b = cmp.differ;
    ir_assign(l->f, l->b, cmp.result, ir_int_op(IR_I8, 0));
    ir_jump(l->f, l->b, done);
    l->b = done;
    result = lower_temp(l, cmp.result);
    if (e->as.binary.op == TOKEN_NE) {
        result = lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, result,
                                         ir_int_op(IR_I8, 0)));
    }
    return result;
}
