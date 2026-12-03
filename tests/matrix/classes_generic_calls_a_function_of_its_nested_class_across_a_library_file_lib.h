/* classes_generic_calls_a_function_of_its_nested_class_across_a_library_file_lib.h, the C interface of matrix.classes_generic_calls_a_function_of_its_nested_class_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef CLASSES_GENERIC_CALLS_A_FUNCTION_OF_ITS_NESTED_CLASS_ACROSS_A_LIBRARY_FILE_LIB_H
#define CLASSES_GENERIC_CALLS_A_FUNCTION_OF_ITS_NESTED_CLASS_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** The answer, which no generic gives. */
int64_t answer(void);

#ifdef __cplusplus
}
#endif

#endif
