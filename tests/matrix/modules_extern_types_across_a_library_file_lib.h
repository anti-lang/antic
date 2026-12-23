/* modules_extern_types_across_a_library_file_lib.h, the C interface of matrix.modules_extern_types_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef MODULES_EXTERN_TYPES_ACROSS_A_LIBRARY_FILE_LIB_H
#define MODULES_EXTERN_TYPES_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** The quotient and the remainder of a division, as C writes them. */
typedef struct Divided {
    int32_t quot;
    int32_t rem;
} Divided;

/** Divide `a` by `b`. */
Divided divided(int32_t a, int32_t b);
/** Sort `count` numbers at `first`. */
void sort_numbers(int32_t *first, uint64_t count);

#ifdef __cplusplus
}
#endif

#endif
