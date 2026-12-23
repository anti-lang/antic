/* closures_function_values_across_a_library_file_lib.h, the C interface of matrix.closures_function_values_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef CLOSURES_FUNCTION_VALUES_ACROSS_A_LIBRARY_FILE_LIB_H
#define CLOSURES_FUNCTION_VALUES_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** Call `f` twice, for C. */
int64_t thrown_twice(int64_t (*f)(int64_t), int64_t n);

#ifdef __cplusplus
}
#endif

#endif
