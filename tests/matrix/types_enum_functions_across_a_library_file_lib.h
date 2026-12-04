/* types_enum_functions_across_a_library_file_lib.h, the C interface of matrix.types_enum_functions_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef TYPES_ENUM_FUNCTIONS_ACROSS_A_LIBRARY_FILE_LIB_H
#define TYPES_ENUM_FUNCTIONS_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** A level, which C reads. */
enum Level {
    Level_Low = 0,
    Level_High = 1
};

/** Whether the level is high. */
bool Level_high(int32_t * /* non-null */ self);
/** The other level. */
int32_t Level_other(int32_t * /* non-null */ self);
/** The level a start takes. */
int32_t Level_start(void);

#ifdef __cplusplus
}
#endif

#endif
