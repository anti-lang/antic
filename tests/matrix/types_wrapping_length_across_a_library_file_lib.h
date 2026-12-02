/* types_wrapping_length_across_a_library_file_lib.h, the C interface of matrix.types_wrapping_length_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef TYPES_WRAPPING_LENGTH_ACROSS_A_LIBRARY_FILE_LIB_H
#define TYPES_WRAPPING_LENGTH_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

int64_t row_bytes(void);

#ifdef __cplusplus
}
#endif

#endif
