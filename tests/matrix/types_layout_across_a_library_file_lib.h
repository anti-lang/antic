/* types_layout_across_a_library_file_lib.h, the C interface of matrix.types_layout_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef TYPES_LAYOUT_ACROSS_A_LIBRARY_FILE_LIB_H
#define TYPES_LAYOUT_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** A record without padding. */
#pragma pack(push, 1)
typedef struct Record {
    uint8_t tag;
    uint32_t size;
    double rate;
} Record;
#pragma pack(pop)

/** A block that starts at a multiple of 64. */
typedef struct Block {
    ANTI_ALIGNAS(64) int32_t used;
} Block;

/** Flags in the bits of two units. */
typedef struct Flags {
    uint32_t kind : 4;
    int32_t level : 5;
    uint32_t : 0;
    uint32_t late : 1;
} Flags;

/** A record of `size` bytes. */
Record record(uint32_t size);
/** Flags of `kind` and `level`, each cut to its bits. */
Flags flags(uint32_t kind, int32_t level);

#ifdef __cplusplus
}
#endif

#endif
