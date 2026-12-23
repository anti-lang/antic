/* types_numbers_across_a_library_file_lib.h, the C interface of matrix.types_numbers_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef TYPES_NUMBERS_ACROSS_A_LIBRARY_FILE_LIB_H
#define TYPES_NUMBERS_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** One field of each number type. */
typedef struct Numbers {
    int8_t a;
    int16_t b;
    int32_t c;
    int64_t d;
    uint8_t e;
    uint16_t f;
    uint32_t g;
    uint64_t h;
    int64_t i;
    uint8_t j;
    float k;
    double l;
    bool m;
} Numbers;

/** The smallest `i64`. */
#define LEAST ((int64_t)(-9223372036854775807 - 1))
/** The largest `u64`. */
#define MOST ((uint64_t)18446744073709551615u)

/** A number of each type at the end of its range. */
Numbers ends(void);
/** `n` as a `u8`, its low byte. */
uint8_t low(int32_t n);
/** Whether `x` is above `limit`. */
bool above(float x, double limit);

#ifdef __cplusplus
}
#endif

#endif
