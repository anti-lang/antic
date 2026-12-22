/* The memory of `alloc`, for which running out is fatal. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "fail.h"
#include "fault.h"
#include "platform.h"
#include "std.h"

/* The alignment malloc gives on every target. */
#define ANTI_RT_MALLOC_ALIGN 16

/* DESIGN: `alloc [n]T` gives the memory of malloc, which aligns to 16. A
   type that `align(N)` raises above that takes its elements from the
   allocation of the platform that `free` takes back, by R050 of "Rules of
   2026-10-13". `delete` releases every memory of `alloc` with `free`. A
   request of no bytes is one element of alignment, so it gives memory of
   its own. A count below zero, which a dev build traps before the call,
   a product that leaves the address space and memory that runs out end the
   program, by `M-5` of docs/v2-spec.md.

   The function stays out of line, also under the LTO of a release
   build. Inlined, its malloc would stand in the program, and LLVM
   removes a malloc whose memory goes to free alone. A release build would
   then go on where a dev build ends. */
ANTI_RT_NOINLINE void *anti_rt_alloc_aligned(int64_t count, int64_t size,
                                              int64_t align, int64_t zeroed)
{
    size_t bytes;
    void *p;

    if (count < 0 || (size > 0 && count > INT64_MAX / size)) {
        anti_rt_out_of_memory(INT64_MAX);
    }
    bytes = (size_t)count * (size_t)size;
    if (bytes == 0) {
        bytes = (size_t)align;
    }
    if (align > ANTI_RT_MALLOC_ALIGN) {
        p = anti_rt_malloc_aligned(bytes, (size_t)align);
        if (p != NULL && zeroed != 0) {
            memset(p, 0, bytes);
        }
    } else {
        p = zeroed != 0 ? ANTI_FAULT(ALLOC, NULL, calloc(bytes, 1))
                        : ANTI_FAULT(ALLOC, NULL, malloc(bytes));
    }
    if (p == NULL) {
        anti_rt_out_of_memory(count * size);
    }
    return p;
}

/* DESIGN: antic gives every empty text the address of this byte, since `""`
   is the default of a `str` by `T-15` of docs/v2-spec.md and the default owns
   no memory. `delete` of a field or an element that still holds it frees
   nothing. A text of the heap frees by its address, the empty one as well. */
const unsigned char anti_rt_empty[1] = {0};

void anti_rt_delete_text(void *text)
{
    if (text != (const void *)anti_rt_empty) {
        free(text);
    }
}

/* DESIGN: `alloc T { }` and `alloc T(args)` give `*T`, and out of memory
   is fatal for them. The compiler calls malloc where the object is made
   and tests the result there, so a report of AddressSanitizer names the
   Anti function right under malloc. Only the failure comes here. */
_Noreturn void anti_rt_out_of_memory(int64_t size)
{
    anti_rt_fail_memory("for %lld bytes", (long long)size);
}
