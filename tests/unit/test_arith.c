/* The arithmetic of src/antic/arith.c that the checker and the back end
   fold constants with: the decimal reader, the quotient of IEEE 754, the
   overflow of an operation and the shifts at every width, and the
   conversion to f32. */

#include <float.h>
#include <math.h>
#include <stdint.h>

#include "../binary_stdio.h"
#include "arith.h"
#include "check.h"

/* The overflow of an operation and the values at every width, signed and
   unsigned. A value holds the bits of its width,
   and a signed result carries its sign above them. */
void test_arith(void)
{
    uint64_t value = 7;

    /* A decimal number of the digits alone, within u64. */
    CHECK(arith_decimal("0", 1, &value) && value == 0);
    CHECK(arith_decimal("18446744073709551615", 20, &value) &&
          value == UINT64_MAX);
    CHECK(!arith_decimal("18446744073709551616", 20, &value));
    CHECK(!arith_decimal("18446744073709551617", 20, &value));
    CHECK(!arith_decimal("99999999999999999999999", 23, &value));
    CHECK(!arith_decimal("1'", 2, &value));
    CHECK(!arith_decimal("1a", 2, &value));
    CHECK(!arith_decimal("", 0, &value));
    CHECK(arith_decimal("123x", 3, &value) && value == 123);

    /* A quotient by the rules of IEEE 754, a zero divisor included. */
    CHECK(arith_divide(6.0, 3.0) == 2.0);
    CHECK(arith_divide(1.0, 0.0) == HUGE_VAL);
    CHECK(arith_divide(-1.0, 0.0) == -HUGE_VAL);
    CHECK(arith_divide(1.0, -0.0) == -HUGE_VAL);
    CHECK(arith_divide(-1.0, -0.0) == HUGE_VAL);
    CHECK(arith_divide(HUGE_VAL, 0.0) == HUGE_VAL);
    CHECK(isnan(arith_divide(0.0, 0.0)));
    CHECK(isnan(arith_divide(-0.0, 0.0)));
    CHECK(isnan(arith_divide(NAN, 0.0)));
    CHECK(isnan(arith_divide(NAN, 2.0)));

    /* Whether a sum, a difference or a product leaves its type, on both
       sides of each end. */
    CHECK(arith_overflows('+', 200, 100, 8, false));
    CHECK(!arith_overflows('+', 200, 55, 8, false));
    CHECK(arith_overflows('-', 100, 200, 8, false));
    CHECK(!arith_overflows('-', 100, 100, 8, false));
    CHECK(arith_overflows('*', 20, 20, 8, false));
    CHECK(!arith_overflows('*', 15, 17, 8, false));
    CHECK(arith_overflows('+', 100, 100, 8, true));
    CHECK(arith_overflows('+', (uint64_t)-100, (uint64_t)-100, 8, true));
    CHECK(arith_overflows('-', (uint64_t)-100, 100, 8, true));
    CHECK(!arith_overflows('-', (uint64_t)-100, 28, 8, true));
    CHECK(arith_overflows('*', (uint64_t)-100, (uint64_t)-100, 8, true));
    CHECK(!arith_overflows('*', 3, (uint64_t)-4, 8, true));
    CHECK(arith_overflows('+', UINT64_MAX, 1, 64, false));
    CHECK(arith_overflows('-', 0, 1, 64, false));
    CHECK(arith_overflows('*', (uint64_t)1 << 32, (uint64_t)1 << 32, 64,
                          false));
    CHECK(arith_overflows('+', INT64_MAX, 1, 64, true));
    CHECK(arith_overflows('-', (uint64_t)INT64_MIN, 1, 64, true));
    CHECK(arith_overflows('*', (uint64_t)INT64_MIN, (uint64_t)-1, 64, true));
    CHECK(arith_overflows('*', (uint64_t)1 << 32, (uint64_t)-((int64_t)1 << 32),
                          64, true));
    CHECK(!arith_overflows('*', (uint64_t)-1, (uint64_t)-1, 64, true));
    CHECK(!arith_overflows('+', 20, 30, 32, false));

    /* Signed values of each width, computed without a cast that C leaves
       to the implementation. */
    CHECK(arith_signed(0x80, 8) == -128);
    CHECK(arith_signed(0x17f, 8) == 127);
    CHECK(arith_signed(0xffff, 16) == -1);
    CHECK(arith_signed(0x80000000, 32) == INT32_MIN);
    CHECK(arith_signed((uint64_t)1 << 63, 64) == INT64_MIN);
    CHECK(arith_signed(UINT64_MAX, 64) == -1);
    CHECK(arith_signed(5, 64) == 5);

    /* An arithmetic shift rounds toward minus infinity. */
    CHECK(arith_shift_right(-7, 1) == -4);
    CHECK(arith_shift_right(INT64_MIN, 63) == -1);
    CHECK(arith_shift_right(-1, 40) == -1);
    CHECK(arith_shift_right(7, 1) == 3);
    CHECK(arith_shift_right(INT64_MAX, 62) == 1);

    /* A double past the largest float rounds as IEEE 754 does. */
    CHECK(arith_to_f32(1.5) == 1.5f);
    CHECK(arith_to_f32(1e300) == HUGE_VALF);
    CHECK(arith_to_f32(-1e300) == -HUGE_VALF);
    CHECK(arith_to_f32(0x1.fffffe8p+127) == FLT_MAX);
    CHECK(arith_to_f32(0x1.ffffffp+127) == HUGE_VALF);
    CHECK(arith_to_f32(-0x1.fffffe8p+127) == -FLT_MAX);
}
