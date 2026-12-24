/* The trap of a failed check: one that the runtime makes itself, such as a
   stale handle or a lock that its thread holds, and those of check.c. */

#include <stdarg.h>
#include <stdint.h>

#include "fail.h"
#include "platform.h"
#include "trace.h"

/* DESIGN: B-2 of docs/v2-spec.md gives a trap the word `trap:`, its check
   and the frames, and an abort. A release build writes the line of every
   failure of the runtime and aborts too, as `send` on a closed channel does
   by K-8. The pass over the whole program writes the default of the
   backtraces, which is on in dev mode alone.

   DESIGN: the line leaves before the frames are looked for, so a trap that
   a damaged program cannot finish keeps its line. */
_Noreturn void anti_rt_trap(const char *format, ...)
{
    uint64_t addresses[ANTI_RT_TRACE_FRAMES];
    va_list rest;

    va_start(rest, format);
    anti_rt_fail_trap(anti_rt_backtrace_default.on != 0 ? "trap: " : "anti: ",
                      format, rest);
    va_end(rest);
    if (anti_rt_backtrace_on()) {
        anti_rt_trace_write(
            addresses, anti_rt_trace_walk(addresses, ANTI_RT_TRACE_FRAMES, 0));
    }
    anti_rt_fail_trap_end();
}
