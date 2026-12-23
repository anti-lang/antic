/* types_arrays_and_slices_across_a_library_file_lib.h, the C interface of matrix.types_arrays_and_slices_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef TYPES_ARRAYS_AND_SLICES_ACROSS_A_LIBRARY_FILE_LIB_H
#define TYPES_ARRAYS_AND_SLICES_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** A grid of two rows, which C reads as two arrays. */
typedef struct Grid {
    int32_t first[4];
    int32_t second[4];
    uint8_t marks[2];
} Grid;

/** A grid that counts up from `from`. */
Grid grid(int32_t from);

#ifdef __cplusplus
}
#endif

#endif
