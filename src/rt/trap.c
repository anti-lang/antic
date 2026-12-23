/* The trap of a failed check: one that the runtime makes itself, such as a
   stale handle or a lock that its thread holds, and those of check.c. */

#include <stdarg.h>
#include <stddef.h>

#include "fail.h"
#include "platform.h"
#include "trace.h"

/* The most frames that a trap writes, as anti.lang.StackTrace keeps. */
#define FRAMES 64

/* DESIGN: B-2 of docs/v2-spec.md gives a trap the word `trap:`, its check
   and the frames, and an abort. A release build writes the line of every
   failure of the runtime and aborts too, as `send` on a closed channel does
   by K-8. The pass over the whole program writes the default of the
   backtraces, which is on in dev mode alone.

   DESIGN: the line leaves before the frames are collected, since that
   takes memory. A trap with none left keeps its line, leaves the frames
   out and aborts. */
_Noreturn void anti_rt_trap(const char *format, ...)
{
    uint64_t addresses[FRAMES];
    struct anti_raw_frame frames[FRAMES];
    unsigned char *text = NULL;
    va_list rest;
    int64_t n;
    int64_t i;

    va_start(rest, format);
    anti_rt_fail_trap(anti_rt_backtrace_default.on != 0 ? "trap: " : "anti: ",
                      format, rest);
    va_end(rest);
    if (anti_rt_backtrace_on()) {
        n = anti_rt_trace_walk(addresses, FRAMES, 0);
        for (i = 0; i < n; i++) {
            anti_rt_trace_frame(addresses[i], &frames[i]);
        }
        text = anti_rt_trace_text(frames, n);
    }
    anti_rt_fail_trap_end(text);
}
