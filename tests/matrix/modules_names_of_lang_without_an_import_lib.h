/* modules_names_of_lang_without_an_import_lib.h, the C interface of matrix.modules_names_of_lang_without_an_import_lib, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef MODULES_NAMES_OF_LANG_WITHOUT_AN_IMPORT_LIB_H
#define MODULES_NAMES_OF_LANG_WITHOUT_AN_IMPORT_LIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/** Twice `n`, for the C header. */
int64_t doubled(int64_t n);

#ifdef __cplusplus
}
#endif

#endif
