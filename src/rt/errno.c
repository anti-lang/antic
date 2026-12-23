/* The value of errno for an `extern fn`. */

#include <errno.h>

#include "std.h"

/* DESIGN: errno is a macro that expands to a thread-local lvalue, so an
   Anti `extern fn` cannot name it. The message of an errno value differs
   per system, and stands in the platform files. */

int32_t anti_rt_errno(void)
{
    return (int32_t)errno;
}
