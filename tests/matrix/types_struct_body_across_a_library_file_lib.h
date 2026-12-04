/* types_struct_body_across_a_library_file_lib.h, the C interface of matrix.types_struct_body_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef TYPES_STRUCT_BODY_ACROSS_A_LIBRARY_FILE_LIB_H
#define TYPES_STRUCT_BODY_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** A vector of two floats, which C reads. */
typedef struct Vec2 {
    float x;
    float y;
} Vec2;

/** The square of the length. */
float Vec2_length2(Vec2 * /* non-null */ self);
/** The vector times `k`. */
Vec2 Vec2_scaled(Vec2 * /* non-null */ self, float k);
/** The vector at the origin. */
Vec2 Vec2_zero(void);
/** Twice `x`, through a private function of the body. */
float Vec2_twice_x(Vec2 * /* non-null */ self);

#ifdef __cplusplus
}
#endif

#endif
