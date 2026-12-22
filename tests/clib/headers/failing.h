/* failing.h, the C interface of com.example.failing, written by antic.
   Do not edit. A failure that Anti cannot report calls abort(). */
#ifndef FAILING_H
#define FAILING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define ANTI_ALIGNAS(n) alignas(n)
extern "C" {
#else
#define ANTI_ALIGNAS(n) _Alignas(n)
#endif

/* An Anti error. A function that may fail returns a pointer to one,
   or NULL on success. C passes it on and never reads its layout. */
struct anti_Error;

/** A count that must stay positive. */
typedef struct Counter {
    int32_t n;
} Counter;

/** A gauge whose limit must be positive. */
typedef struct Gauge {
    int32_t limit;
} Gauge;

/**
 * f of n, or d when f fails. C passes a function of the ABI form, and the
 * signature names the error through it alone.
 */
int32_t failing_or(struct anti_Error *(*f)(int32_t, int32_t * /* non-null */), int32_t n, int32_t d);
/** Halve n, or fail when it is odd. */
/* May fail: NULL on success, an error otherwise. */
struct anti_Error *failing_half(int32_t n, int32_t * /* non-null */ out);
/** Add one to the counter, or fail when it would pass the limit. */
/* May fail: NULL on success, an error otherwise. */
struct anti_Error *failing_step(Counter * /* non-null */ c, int32_t limit);
/** f of n, or the error f gives. C passes a function of the ABI form. */
/* May fail: NULL on success, an error otherwise. */
struct anti_Error *failing_apply(struct anti_Error *(*f)(int32_t, int32_t * /* non-null */), int32_t n, int32_t * /* non-null */ out);
/**
 * f of n, or the error f gives. C passes a callback of the ABI form and its
 * context.
 */
/* May fail: NULL on success, an error otherwise. */
struct anti_Error *failing_apply_in(struct anti_Error *(*f)(int32_t, int32_t * /* non-null */, void *), void *f_context, int32_t n, int32_t * /* non-null */ out);
/** Twice n, which never fails. */
int32_t failing_twice(int32_t n);

/** Take the limit, or fail when it is not positive. */
/* May fail: NULL on success, an error otherwise. */
struct anti_Error *Gauge_set(Gauge * /* non-null */ self, int32_t limit);

#ifdef __cplusplus
}
#endif

#endif
