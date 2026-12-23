/* The checks of a dev build in lowering. The text a failed check prints,
   the checks of the integer operators, the check of an index and of the
   bounds of a slice against its length, the check of a table, the
   checks of a conversion by `as` and those of `anti.thread`. */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "sema.h"
#include "text.h"
#include "types.h"
#include "lower_lowerer.h"

/* DESIGN: the text of a failed check is the check, a NUL and its place,
   `<file>:<line>:<column>`. The runtime writes the values of the check
   between the two, by B-2 of docs/v2-spec.md. No file name holds a NUL, so
   the last one ends the check. The back end formats nothing, and a build
   without the checks drops the whole string. */
const struct ir_global *lower_check_text(struct lowerer *l,
                                         const struct pos *at,
                                         const char *check, size_t length)
{
    struct token_text text;
    struct text message = {0};
    const struct ir_global *g;

    text_append_bytes(&message, check, length);
    text_appendf(&message, "%c%s:%d:%d", '\0', l->file, at->line, at->column);
    text.bytes = text_cstr(&message);
    text.length = message.length;
    g = lower_literal_global(l, &text);
    text_free(&message);
    return g;
}

/* The text of the check that operation names, at the place at. */
static const struct ir_global *check_text(struct lowerer *l,
                                          const struct pos *at,
                                          const char *operation)
{
    return lower_check_text(l, at, operation, strlen(operation));
}

/* The value v of an integer type as the i64 the failure routine takes. */
static struct ir_operand widen_operand(struct lowerer *l, struct ir_operand v,
                                       const struct type *t)
{
    if (lower_ir_type_of(t) == IR_I64) {
        return v;
    }
    return lower_temp(l, ir_unary(l->f, l->b,
                                  types_is_signed(t) ? IR_SEXT : IR_ZEXT,
                                  IR_I64, v));
}

/* DESIGN: the values the failure prints are widened inside the failure
   block, which runs only when the check fails. The path a program takes
   pays the test and the branch alone. widen names the type they are
   widened from, or is NULL when they are already i64. An empty b is a
   check that prints one value. */
static void check_call(struct lowerer *l, struct ir_block *fail,
                       struct ir_block *rest, const struct ir_global *text,
                       enum check_kind kind, struct ir_operand a,
                       struct ir_operand b, const struct type *widen)
{
    struct ir_operand args[5];

    l->b = fail;
    if (widen != NULL) {
        a = widen_operand(l, a, widen);
        if (b.kind != IR_NONE) {
            b = widen_operand(l, b, widen);
        }
    }
    args[0] = lower_temp(l, ir_addr(l->f, l->b, ir_global_op(text)));
    args[1] = ir_int_op(IR_I64, text->size - 1);
    args[2] = ir_int_op(IR_I32, (uint64_t)kind);
    args[3] = a;
    args[4] = b.kind == IR_NONE ? ir_int_op(IR_I64, 0) : b;
    lower_rt_call(l, RT_FN_CHECK_FAILED, args);
    l->b = rest;
}

/* DESIGN: a dev-mode check is a branch to a block that calls the runtime,
   which ends the program, as an assertion is. The failure block
   carries its own kind, so the build that compiles the program drops the
   checks and the assertions under separate options. cond decides the
   failure when bad is set, and decides the rest otherwise. */
static void check_branch(struct lowerer *l, struct ir_operand cond, bool bad,
                         const struct ir_global *text, enum check_kind kind,
                         struct ir_operand a, struct ir_operand b,
                         const struct type *widen)
{
    struct ir_block *fail = lower_new_block(l);
    struct ir_block *rest = lower_new_block(l);

    fail->fail = IR_FAIL_CHECK;
    ir_branch(l->f, l->b, cond, bad ? fail : rest, bad ? rest : fail);
    check_call(l, fail, rest, text, kind, a, b, widen);
}

static enum ir_op overflow_op(enum token_kind op)
{
    return op == TOKEN_PLUS    ? IR_ADD_OV
           : op == TOKEN_MINUS ? IR_SUB_OV
                               : IR_MUL_OV;
}

/* DESIGN: the overflow test is the arithmetic itself. The operation
   gives its result and records whether it left the range, and the branch
   reads that. A dev build pays the branch and not a second add. The
   value of the expression is therefore the operation's result, which
   binary_checks returns. Every other check gives nothing back and is
   emitted before the operation, so a divisor of zero never reaches the
   instruction.

   The checks are overflow on a signed + - or *, a zero divisor of / and
   %, and a shift count outside the width of the type. Unsigned
   arithmetic wraps and is not checked. The width is the size of the type
   in bits, which a target-sized type leaves to the back end.

   By R031 of "Rules of 2026-10-13" the least value of a signed type
   divided by -1 is an overflow of / and of %. The least value is the one
   value that is below itself less one, which wraps to the largest, so
   the test names no limit and holds for a target-sized type. */
struct ir_operand lower_binary_checks(struct lowerer *l, enum token_kind op,
                                      const struct type *t,
                                      struct ir_operand left,
                                      struct ir_operand right,
                                      const struct pos *at)
{
    char operation[64];
    struct ir_operand ok;
    struct ir_operand count;
    struct ir_operand width;

    if (!types_is_integer(t)) {
        return lower_none();
    }
    switch (op) {
    case TOKEN_PLUS:
    case TOKEN_MINUS:
    case TOKEN_STAR: {
        const struct ir_global *text;
        struct ir_block *fail;
        struct ir_block *rest;
        struct ir_operand result;
        if (!types_is_signed(t)) {
            return lower_none();
        }
        text_format(operation, sizeof operation, "overflow in %s",
                    op == TOKEN_PLUS ? "+" : op == TOKEN_MINUS ? "-" : "*");
        text = check_text(l, at, operation);
        /* The failure block prints left and right alone, so the path
           that reads the result is the one without overflow. */
        result = lower_temp(l, ir_binary_wrap(l->f, l->b, overflow_op(op),
                                              lower_ir_type_of(t), left,
                                              right, IR_NSW));
        fail = lower_new_block(l);
        rest = lower_new_block(l);
        fail->fail = IR_FAIL_CHECK;
        ir_branch_ov(l->f, l->b, result, fail, rest);
        check_call(l, fail, rest, text, CHECK_OVERFLOW, left, right, t);
        return result;
    }
    case TOKEN_SLASH:
    case TOKEN_PERCENT:
        ok = lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8, right,
                                     ir_int_op(lower_ir_type_of(t), 0)));
        text_format(operation, sizeof operation, "division by zero in %s",
                    op == TOKEN_SLASH ? "/" : "%");
        check_branch(l, ok, false, check_text(l, at, operation),
                     types_is_signed(t) ? CHECK_LEFT : CHECK_LEFT_U, left,
                     lower_none(), t);
        if (types_is_signed(t)) {
            enum ir_type type = lower_ir_type_of(t);
            struct ir_operand by_minus_one =
                lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, right,
                                        ir_int_op(type, UINT64_MAX)));
            struct ir_operand below =
                lower_temp(l, ir_binary(l->f, l->b, IR_SUB, type, left,
                                        ir_int_op(type, 1)));
            struct ir_operand least =
                lower_temp(l, ir_binary(l->f, l->b, IR_SGT, IR_I8, below,
                                        left));
            struct ir_operand bad =
                lower_temp(l, ir_binary(l->f, l->b, IR_AND, IR_I8,
                                        by_minus_one, least));
            text_format(operation, sizeof operation, "overflow in %s",
                        op == TOKEN_SLASH ? "/" : "%");
            check_branch(l, bad, true,
                         check_text(l, at, operation),
                         CHECK_OVERFLOW, left, right, t);
        }
        return lower_none();
    case TOKEN_SHL:
    case TOKEN_SHR:
        count = widen_operand(l, right, t);
        width = lower_temp(l, ir_binary(l->f, l->b, IR_MUL, IR_I64,
                                        lower_size_operand(l, t),
                                        ir_int_op(IR_I64, 8)));
        ok = lower_temp(l, ir_binary(l->f, l->b, IR_ULT, IR_I8, count, width));
        text_format(operation, sizeof operation,
                    "shift count out of range for %s",
                    op == TOKEN_SHL ? "<<" : ">>");
        check_branch(l, ok, false, check_text(l, at, operation),
                     CHECK_SHIFT, count, width, NULL);
        return lower_none();
    default:
        return lower_none();
    }
}

/* DESIGN: a value stored into a bitfield fits its width, by R048 of
   "Rules of 2026-10-13", as the value of a narrowing `as` fits its type.
   The type of a bitfield is an integer of a fixed width, so both ends are
   numbers of the IR. One unsigned comparison holds both ends of a signed
   field of n bits: the value plus 2^(n-1) is below 2^n. The sum wraps for
   no value that fits, and a value it wraps for lands at or above 2^n. A
   field as wide as its type holds every value of the type. A number of
   the IR that fits is one the checker held already and gets no test. */
void lower_bitfield_check(struct lowerer *l, const struct struct_field *field,
                          struct ir_operand v, const struct pos *at)
{
    enum ir_type type = lower_ir_type_of(field->type);
    bool is_signed = types_is_signed(field->type);
    int bits = field->bits;
    struct ir_operand moved = v;
    struct ir_operand ok;
    struct text operation = {0};

    if (bits == 0 || bits >= types_bits(field->type)) {
        return;
    }
    if (v.kind == IR_INT) {
        int width = types_bits(field->type);
        uint64_t half = is_signed ? (uint64_t)1 << (bits - 1) : 0;
        uint64_t mask =
            width == 64 ? UINT64_MAX : ((uint64_t)1 << width) - 1;
        if (((v.as.integer + half) & mask) < (uint64_t)1 << bits) {
            return;
        }
    }
    if (is_signed) {
        moved = lower_temp(l, ir_binary(l->f, l->b, IR_ADD, type, v,
                                        ir_int_op(type,
                                                  (uint64_t)1 << (bits - 1))));
    }
    ok = lower_temp(l, ir_binary(l->f, l->b, IR_ULT, IR_I8, moved,
                                 ir_int_op(type, (uint64_t)1 << bits)));
    text_appendf(&operation, "value out of range for the %d bit%s of %.*s",
                 bits, bits == 1 ? "" : "s", (int)field->name.length,
                 field->name.text);
    check_branch(l, ok, false,
                 check_text(l, at, text_cstr(&operation)),
                 is_signed ? CHECK_VALUE : CHECK_VALUE_U, v,
                 lower_none(), field->type);
    text_free(&operation);
}

/* DESIGN: unary `-` of a signed integer is 0 less the value, so its
   overflow test is that of a subtraction, by R031 of "Rules of
   2026-10-13". The least value is the one that fails it. A build without
   the checks turns the operation back into the plain subtraction, which
   is what a negation emits. */
struct ir_operand lower_negate_checked(struct lowerer *l,
                                       const struct type *t,
                                       struct ir_operand v,
                                       const struct pos *at)
{
    enum ir_type type = lower_ir_type_of(t);
    const struct ir_global *text = check_text(l, at, "overflow in -");
    struct ir_operand result =
        lower_temp(l, ir_binary_wrap(l->f, l->b, IR_SUB_OV, type,
                                     ir_int_op(type, 0), v, IR_NSW));
    struct ir_block *fail = lower_new_block(l);
    struct ir_block *rest = lower_new_block(l);

    fail->fail = IR_FAIL_CHECK;
    ir_branch_ov(l->f, l->b, result, fail, rest);
    check_call(l, fail, rest, text, CHECK_VALUE, v, lower_none(), t);
    return result;
}

/* DESIGN: one unsigned comparison covers both ends. A negative index is
   a large unsigned value, so it fails the same test as an index past the
   length. The check stays a compare and a branch. */
void lower_bounds_check(struct lowerer *l, const struct expr *e,
                        struct ir_operand index, struct ir_operand length)
{
    struct ir_operand ok =
        lower_temp(l, ir_binary(l->f, l->b, IR_ULT, IR_I8, index, length));

    check_branch(l, ok, false,
                 check_text(l, &e->as.index.index->pos,
                            "index out of bounds"),
                 CHECK_BOUNDS, index, length, NULL);
}

/* DESIGN: by decision 24 of "Decisions of 2026-10-11" a dev build checks
   the bounds of a[lo..hi] as it checks an index. hi lies in 0..=length
   and lo in 0..=hi, and each is one unsigned comparison, since a value
   below zero is a large unsigned one. The first names the length of a,
   the second hi as the length that lo indexes. A raw pointer has no
   length and no check. */
void lower_slice_bounds_check(struct lowerer *l, const struct expr *e,
                              struct ir_operand low, struct ir_operand high,
                              struct ir_operand whole)
{
    const struct pos *at = &e->pos;
    struct ir_operand ok =
        lower_temp(l, ir_binary(l->f, l->b, IR_ULE, IR_I8, high, whole));

    check_branch(l, ok, false,
                 check_text(l, at, "slice end out of bounds"),
                 CHECK_BOUNDS, high, whole, NULL);
    ok = lower_temp(l, ir_binary(l->f, l->b, IR_ULE, IR_I8, low, high));
    check_branch(l, ok, false,
                 check_text(l, at, "slice start out of bounds"),
                 CHECK_BOUNDS, low, high, NULL);
}

/* DESIGN: `alloc [n]T` with a negative n traps in dev mode, by `M-5` of
   docs/v2-spec.md. The check stands before the call of the runtime, which
   ends a release program as memory that runs out does. */
void lower_alloc_count_check(struct lowerer *l, const struct expr *e,
                             struct ir_operand count)
{
    struct ir_operand ok =
        lower_temp(l, ir_binary(l->f, l->b, IR_SGE, IR_I8, count,
                                ir_int_op(IR_I64, 0)));

    check_branch(l, ok, false,
                 check_text(l, &e->as.alloc.count->pos,
                            "negative count of alloc"),
                 CHECK_VALUE, count, lower_none(), NULL);
}

/* Trap with the name of the class t when table is zero. The text is the
   one its descriptor holds, so a module of t has it once. A check at a
   place, which a dev build alone writes, has the place in its text. */
void lower_check_table(struct lowerer *l, struct ir_operand table,
                       const struct type *t, const struct pos *at)
{
    struct ir_block *bad;
    struct ir_block *join;
    struct text full = {0};
    struct token_text text;
    struct ir_operand args[2];

    bad = lower_new_block(l);
    join = lower_new_block(l);
    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, table,
                                      ir_int_op(IR_PTR, 0))),
              bad, join);
    l->b = bad;
    lower_class_name(&full, t);
    if (at != NULL) {
        text_appendf(&full, "%c%s:%d:%d", '\0', l->file, at->line,
                     at->column);
    }
    text.bytes = text_cstr(&full);
    text.length = full.length;
    args[0] = lower_temp(l, ir_addr(l->f, l->b,
                                    ir_global_op(lower_literal_global(l,
                                                                      &text))));
    args[1] = ir_int_op(IR_I64, text.length);
    text_free(&full);
    lower_rt_call(l, at != NULL ? RT_FN_TABLE_CHECK_FAILED : RT_FN_TABLE_UNSET,
                  args);
    l->b = join;
}

/* The value an enum declares for its name at index i, as an i64. A
   signed base type extends its sign, so the constant compares against
   the widened value the check builds. */
static uint64_t enum_value(const struct type *t, size_t i)
{
    uint64_t n = t->fields[i].number;
    int width = types_bits(t->base);

    if (types_is_signed(t->base) && width > 0 && width < 64 &&
        ((n >> (width - 1)) & 1) != 0) {
        n |= ~(uint64_t)0 << width;
    }
    return n;
}

/* DESIGN: a value that becomes a char must be a Unicode scalar value:
   at most 0x10FFFF and never one of the surrogates. The comparison is
   unsigned on the widened value, so a negative source fails the first
   test and needs no test of its own. The surrogates are one range, so
   subtracting its start turns the pair of bounds into one comparison. */
static void scalar_check(struct lowerer *l, const struct expr *e,
                         const struct type *from, struct ir_operand wide,
                         const char *operation, enum check_kind kind,
                         struct ir_operand v)
{
    struct ir_operand low =
        lower_temp(l, ir_binary(l->f, l->b, IR_ULE, IR_I8, wide,
                                ir_int_op(IR_I64, 0x10FFFF)));
    struct ir_operand off =
        lower_temp(l, ir_binary(l->f, l->b, IR_SUB, IR_I64, wide,
                                ir_int_op(IR_I64, 0xD800)));
    struct ir_operand off_ok =
        lower_temp(l, ir_binary(l->f, l->b, IR_UGE, IR_I8, off,
                                ir_int_op(IR_I64, 0x800)));
    struct ir_operand ok =
        lower_temp(l, ir_binary(l->f, l->b, IR_AND, IR_I8, low, off_ok));

    check_branch(l, ok, false,
                 check_text(l, &e->pos, operation), kind, v,
                 lower_none(), from);
}

/* DESIGN: a value that becomes an enum must be one of the values the
   enum declares. The test compares the widened value against each of
   them and takes the union. That is one comparison per name and no
   block of its own. An enum without values declares none, so the test
   fails for every value, by 5 of "Answers of 2026-11-21" in
   docs/decisions.md, as json.read refuses every name there. */
static void enum_check(struct lowerer *l, const struct expr *e,
                       const struct type *from, const struct type *to,
                       struct ir_operand wide, bool sign_changes,
                       const char *operation, enum check_kind kind,
                       struct ir_operand v)
{
    struct ir_operand ok = lower_none();
    bool top_bit = false;
    size_t i;

    for (i = 0; i < to->field_count; i++) {
        struct ir_operand is =
            lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, wide,
                                    ir_int_op(IR_I64, enum_value(to, i))));
        top_bit = top_bit || (enum_value(to, i) >> 63) != 0;
        ok = ok.kind == IR_NONE
                 ? is
                 : lower_temp(l, ir_binary(l->f, l->b, IR_OR, IR_I8, ok, is));
    }
    /* A source of the other sign meets a declared value in the bits of
       i64 alone where the top bit is set: a negative value and an enum
       over an unsigned base, or a u64 above the largest i64 and an enum
       over a signed one. The enum declares neither, so the widened value
       is held at or above zero as well, by T372 of
       docs/audit/tests-findings.md. An enum whose values all leave the
       top bit clear needs no such test. */
    if (ok.kind == IR_NONE) {
        ok = ir_int_op(IR_I8, 0);
    }
    if (sign_changes && top_bit) {
        struct ir_operand held =
            lower_temp(l, ir_binary(l->f, l->b, IR_SGE, IR_I8, wide,
                                    ir_int_op(IR_I64, 0)));
        ok = lower_temp(l, ir_binary(l->f, l->b, IR_AND, IR_I8, ok, held));
    }
    check_branch(l, ok, false,
                 check_text(l, &e->pos, operation), kind, v,
                 lower_none(), from);
}

/* DESIGN: a narrowing `as` is checked by the round trip. The value goes
   to the target type and back to the source with the target's
   signedness. A value the target cannot hold comes back changed.
   The round trip is blind to a change of sign alone, because a target of
   the same width keeps every bit. That case is a comparison against
   zero. A target-sized type leaves both to the back end, because a
   conversion that is a copy on one target passes the round trip.

   char and an enum have a set of values rather than a width, so each
   replaces the two tests with one of its own. */
void lower_narrow_check(struct lowerer *l, const struct expr *e,
                        const struct type *from, const struct type *to,
                        struct ir_operand v)
{
    const struct type *source_form = lower_integer_form(from);
    enum ir_type source = lower_ir_type_of(from);
    enum ir_type target = lower_ir_type_of(to);
    enum check_kind kind =
        types_is_signed(source_form) ? CHECK_VALUE : CHECK_VALUE_U;
    bool sign_changes =
        types_is_signed(source_form) != types_is_signed(lower_integer_form(to));
    struct text operation = {0};
    struct ir_operand ok;
    struct ir_operand round;

    if (from == to) {
        return;
    }
    text_append(&operation, to->kind == TYPE_ENUM ? "value not declared by "
                                                  : "value out of range for ");
    types_name(&operation, to);
    if (to->kind == TYPE_CHAR || to->kind == TYPE_ENUM) {
        struct ir_operand wide = widen_operand(l, v, source_form);
        if (to->kind == TYPE_CHAR) {
            scalar_check(l, e, from, wide, text_cstr(&operation), kind, v);
        } else {
            enum_check(l, e, from, to, wide, sign_changes,
                       text_cstr(&operation), kind, v);
        }
        goto done;
    }
    if (sign_changes &&
        (types_is_signed(source_form) || lower_narrows(source, target))) {
        ok = lower_temp(l, ir_binary(l->f, l->b, IR_SGE, IR_I8, v,
                                     ir_int_op(source, 0)));
        check_branch(l, ok, false,
                     check_text(l, &e->pos,
                                text_cstr(&operation)), kind,
                     v, lower_none(), from);
    }
    if (source != target && lower_narrows(source, target)) {
        round = lower_temp(l, ir_unary(l->f, l->b, IR_TRUNC, target, v));
        round = lower_temp(
            l, ir_unary(l->f, l->b,
                        types_is_signed(lower_integer_form(to)) ? IR_SEXT : IR_ZEXT,
                        source, round));
        ok = lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8, round, v));
        check_branch(l, ok, false,
                     check_text(l, &e->pos,
                                text_cstr(&operation)), kind,
                     v, lower_none(), from);
    }
done:
    text_free(&operation);
}

/* The comparison op of the f64 a with the number b. */
static struct ir_operand float_test(struct lowerer *l, enum ir_op op,
                                    struct ir_operand a, double b)
{
    return lower_temp(l, ir_binary(l->f, l->b, op, IR_I8, a,
                                   ir_float_op(IR_F64, b)));
}

/* DESIGN: a float converted to an integer type is held between two
   limits, by `B-1` of docs/v2-spec.md. The value is widened to an f64,
   which is exact for an f32 and holds every limit below. The conversion
   truncates, so a value is held when it lies below 2^n, or 2^(n-1) of a
   signed type, and above the least value less one. The greatest value of a
   type of 64 bits is no f64, which is why the upper limit is the power of
   two. The least value of i64 less one is no f64 either, and no f64 lies
   between the two, so that type takes the least value itself. A NaN fails
   each comparison.

   A target-sized type has no limits in the IR. The value is converted and
   back, and the two differ by less than one for a value the type holds.
   The conversion saturates, and gives 0 for NaN, so any other value
   differs by one or more or is no number. The greatest value of 64 bits
   rounds up on its way back, so the power of two of 64 bits stands as an
   upper limit beside it. */
void lower_float_check(struct lowerer *l, const struct expr *e,
                       const struct type *from, const struct type *to,
                       struct ir_operand v)
{
    bool is_signed = types_is_signed(to);
    struct ir_operand wide = v;
    struct ir_operand low;
    struct ir_operand high;
    struct ir_operand ok;
    struct ir_operand args[3];
    struct ir_block *fail;
    struct ir_block *rest;
    const struct ir_global *text;
    struct text operation = {0};

    if (from->kind == TYPE_F32) {
        wide = lower_temp(l, ir_unary(l->f, l->b, IR_FEXT, IR_F64, v));
    }
    if (types_is_target_sized(to)) {
        struct ir_operand back = lower_temp(
            l, ir_unary(l->f, l->b, is_signed ? IR_FTOSI : IR_FTOUI,
                        lower_ir_type_of(to), wide));
        struct ir_operand off;

        back = lower_temp(l, ir_unary(l->f, l->b,
                                      is_signed ? IR_SITOF : IR_UITOF,
                                      IR_F64, back));
        off = lower_temp(l, ir_binary(l->f, l->b, IR_FSUB, IR_F64, wide,
                                      back));
        low = float_test(l, IR_FGT, off, -1.0);
        high = float_test(l, IR_FLT, off, 1.0);
        low = lower_temp(l, ir_binary(l->f, l->b, IR_AND, IR_I8, low, high));
        high = float_test(l, IR_FLT, wide, ldexp(1.0, is_signed ? 63 : 64));
    } else {
        int bits = types_bits(to);
        double least = is_signed ? -ldexp(1.0, bits - 1) : 0.0;

        low = bits == 64 && is_signed
                  ? float_test(l, IR_FGE, wide, least)
                  : float_test(l, IR_FGT, wide, least - 1.0);
        high = float_test(l, IR_FLT, wide,
                          ldexp(1.0, is_signed ? bits - 1 : bits));
    }
    ok = lower_temp(l, ir_binary(l->f, l->b, IR_AND, IR_I8, low, high));
    text_append(&operation, "value out of range for ");
    types_name(&operation, to);
    text = check_text(l, &e->pos, text_cstr(&operation));
    text_free(&operation);
    fail = lower_new_block(l);
    rest = lower_new_block(l);
    fail->fail = IR_FAIL_CHECK;
    ir_branch(l->f, l->b, ok, rest, fail);
    l->b = fail;
    args[0] = lower_temp(l, ir_addr(l->f, l->b, ir_global_op(text)));
    args[1] = ir_int_op(IR_I64, text->size - 1);
    args[2] = wide;
    lower_rt_call(l, RT_FN_FLOAT_CHECK_FAILED, args);
    l->b = rest;
}

/* The size of the chunks of the call e of `thread.parallel`, which is v. */
void lower_chunk_check(struct lowerer *l, const struct expr *e,
                       struct ir_operand v)
{
    struct ir_operand ok =
        lower_temp(l, ir_binary(l->f, l->b, IR_SGE, IR_I8, v,
                                ir_int_op(IR_I64, 1)));

    check_branch(l, ok, false,
                 check_text(l, &e->pos, "a chunk of `parallel` holds 1 "
                                            "element or more"),
                 CHECK_VALUE, v, lower_none(), NULL);
}

/* DESIGN: K-11 of docs/v2-spec.md names each lock as the program wrote it
   and the place that takes it. A dev module hands both to the runtime right
   before it calls `with`, which takes them with the lock. The signature of
   `with` stays the one of the rule, and a release module writes nothing. */
void lower_lock_place(struct lowerer *l, const struct expr *e)
{
    struct name name = sema_place_name(e->as.call.args[0]);
    struct text site = {0};
    struct token_text text;
    struct ir_operand args[3];

    text.bytes = name.length > 0 ? name.text : THREAD_LOCKED;
    text.length = name.length > 0 ? name.length : strlen(THREAD_LOCKED);
    args[0] = lower_temp(l, ir_addr(l->f, l->b,
                                    ir_global_op(lower_literal_global(
                                        l, &text))));
    text_appendf(&site, "%s:%d", l->file, e->pos.line);
    text.bytes = text_cstr(&site);
    text.length = site.length;
    args[1] = lower_temp(l, ir_addr(l->f, l->b,
                                    ir_global_op(lower_literal_global(
                                        l, &text))));
    args[2] = ir_int_op(IR_I64, (uint64_t)e->pos.column);
    text_free(&site);
    lower_rt_call(l, RT_FN_LOCK_PLACE, args);
}
