/* A C program that reads the header of com.example.names. The fields of
   Pair keep one name each, and the float constants divide as floats. Two
   tuples that hold tuples or functions have a struct each, and the fields
   of Holder are declared before it. The header declares the error class
   that a function of Holder alone names. */
#include "../binary_stdio.h"
#include <math.h>
#include <stdio.h>

#include "names.h"

static int32_t add_one(int32_t x)
{
    return x + 1;
}

static int32_t add(int32_t x, int32_t y)
{
    return x + y;
}

int main(void)
{
    Pair p;

    p.sharedqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqa = 1;
    p.sharedqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqb = 2;
    printf("%d %d\n", p.sharedqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqa, p.sharedqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqb);
    printf("%g %g %d\n", 1 / TWO_F32, 1 / TWO_F64,
           (int)sizeof(TWO_F32));
    Holder holder = {{0, 3}, {4, true}, {5}};
    struct anti_tuple_i32_i32_i32_i32 four = {1, 2, 3, 4};
    After after = {6};
    printf("%d %d %d %d %d %d\n", holder.pair._1, holder.maybe.value,
           holder.later.v, Holder_sum(&holder, four),
           Holder_after(&holder, after), Holder_code_of(&holder, NULL));

    struct anti_tuple_tuple_i32_i32_end_i32_i32 two = {{1, 2}, 3, 4};
    struct anti_tuple_tuple_i32_i32_i32_end_i32 three = {{1, 2, 3}, 6};
    struct anti_tuple_fn_i32_to_i32_end_i32 one_fn = {add_one, 7};
    struct anti_tuple_fn_i32_i32_to_i32_end_i32 two_fn = {add, 8};
    struct anti_tuple_6IntBox_i32 boxed = {{9}, 1};
    printf("%d %d %d %d %d\n", nest_two(two), nest_three(three),
           apply_one(one_fn), apply_two(two_fn), unbox(boxed));

    printf("%g %g %d %d %d\n", UP, (double)DOWN, isnan(NOT_NUMBER) != 0,
           LEAST == INT64_MIN, MOST == UINT64_MAX);
    return 0;
}
