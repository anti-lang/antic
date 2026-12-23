/* types_unions_across_a_library_file_lib.h, the C interface of matrix.types_unions_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef TYPES_UNIONS_ACROSS_A_LIBRARY_FILE_LIB_H
#define TYPES_UNIONS_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** The bits of a float. */
typedef union Word {
    uint32_t bits;
    float real;
    uint8_t bytes[4];
} Word;

/** A word and which field of it was written. */
typedef struct Slot {
    bool real;
    Word word;
} Slot;

/** A slot that holds `x`. */
Slot slot(float x);
/** The bits of the word of `s`. */
uint32_t bits_of(Slot s);

#ifdef __cplusplus
}
#endif

#endif
