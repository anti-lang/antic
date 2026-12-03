/* types_enum_without_values_across_a_library_file_lib.h, the C interface of matrix.types_enum_without_values_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef TYPES_ENUM_WITHOUT_VALUES_ACROSS_A_LIBRARY_FILE_LIB_H
#define TYPES_ENUM_WITHOUT_VALUES_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** The size of a pair. */
int64_t pair_size(void);

#ifdef __cplusplus
}
#endif

#endif
