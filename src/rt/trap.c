/* The trap of a check that the runtime makes itself, such as a stale handle
   or a lock that its thread holds. */

#include <stdarg.h>
#include <stdio.h>

#include "fail.h"
#include "platform.h"
#include "trace.h"

/* The most frames that a trap writes, as anti.lang.StackTrace keeps. */
#define FRAMES 64

/* The bytes that the text of a check takes, of which the longest names an
   operation or a place. */
#define CHECK_ROOM 1024

/* DESIGN: B-2 of docs/v2-spec.md gives a trap the word `trap:`, its check
   and the frames, and an abort. A release build writes the line of every
   failure of the runtime and aborts too, as `send` on a closed channel does
   by K-8. The pass over the whole program writes the default of the
   backtraces, which is on in dev mode alone. */
_Noreturn void anti_rt_trap(const char *format, ...)
{
    uint64_t addresses[FRAMES];
    struct anti_raw_frame frames[FRAMES];
    char check[CHECK_ROOM];
    unsigned char *text = NULL;
    va_list rest;
    int64_t n;
    int64_t i;

    va_start(rest, format);
    vsnprintf(check, sizeof check, format, rest);
    va_end(rest);
    if (anti_rt_backtrace_on()) {
        n = anti_rt_trace_walk(addresses, FRAMES, 0);
        for (i = 0; i < n; i++) {
            anti_rt_trace_frame(addresses[i], &frames[i]);
        }
        text = anti_rt_trace_text(frames, n);
    }
    anti_rt_fail_abort("%s: %s%s%s",
                       anti_rt_backtrace_default.on != 0 ? "trap" : "anti",
                       check, text != NULL && text[0] != 0 ? "\n" : "",
                       text != NULL ? (const char *)text : "");
}
