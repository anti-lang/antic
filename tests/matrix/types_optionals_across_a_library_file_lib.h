/* types_optionals_across_a_library_file_lib.h, the C interface of matrix.types_optionals_across_a_library_file_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef TYPES_OPTIONALS_ACROSS_A_LIBRARY_FILE_LIB_H
#define TYPES_OPTIONALS_ACROSS_A_LIBRARY_FILE_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** A link of a chain, which C reads. */
typedef struct Link {
    int32_t value;
    struct Link *next;
} Link;

/* The optional value ?i32. */
struct anti_opt_i32 {
    int32_t value;
    bool has;
};

/** The last link of the chain, `none` for an empty one. */
Link *last(Link *chain);
/** Half of `n`, `none` for an odd one. */
struct anti_opt_i32 half(int32_t n);

#ifdef __cplusplus
}
#endif

#endif
