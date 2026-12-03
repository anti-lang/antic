/* modules_variable_across_a_library_file_lib.h, the C interface of matrix.modules_variable_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef MODULES_VARIABLE_ACROSS_A_LIBRARY_FILE_LIB_H
#define MODULES_VARIABLE_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** The public variable as C reads it, through a function. */
int64_t current(void);

#ifdef __cplusplus
}
#endif

#endif
