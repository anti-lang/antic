/* The failure routines of the runtime: one line to standard error, then
   exit, abort or return. Also the name of the test that runs. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fail.h"
#include "fault.h"

/* The bytes of a line that leave in one write. A longer one leaves in
   parts. */
#define LINE_ROOM 1024

/* The tries of a lock that a failure takes. The first pause lasts
   LOCK_PAUSE nanoseconds and each next one twice as long, up to
   LOCK_PAUSE_MOST. All together last a second.

   DESIGN: a lock of the runtime is free again after a few microseconds, and
   the end of a program under load takes one for each handle. So the first
   pauses are short, and the long ones wait for a thread that got no
   processor. */
enum { LOCK_TRIES = 109, LOCK_PAUSE = 20000, LOCK_PAUSE_MOST = 10000000 };

/* Wait after the try i of a lock. */
static void lock_pause(int i)
{
    int64_t pause = i < 9 ? (int64_t)LOCK_PAUSE << i : LOCK_PAUSE_MOST;

    anti_rt_sleep(pause < LOCK_PAUSE_MOST ? pause : LOCK_PAUSE_MOST);
}

/* Hold stdout for the flush before a line of a failure.

   DESIGN: a handler of a signal that came inside a call of stdout waits
   without end for the lock of its own thread, and a thread that writes to a
   full pipe keeps the lock as long as nobody reads. The line matters more
   than the bytes that wait in stdout, so they stay there where the lock is
   not free within a second. */
static bool hold_stdout(void)
{
    int i;

    for (i = 0; i < LOCK_TRIES; i++) {
        if (anti_rt_stream_try(stdout)) {
            return true;
        }
        lock_pause(i);
    }
    return false;
}

/* The one form of every line the runtime writes to standard error: head,
   the text that format gives and a newline.

   DESIGN: two threads may fail at one time, so a line is one write of a
   buffer on the stack, which needs no memory. A longer line leaves in
   parts under one hold of the stream. The hold is the lock that every
   call of stdio takes for itself, and a thread may take it again, so it
   can stop nothing that a plain fprintf would not: a handler of a signal
   that interrupts a write, or the child of a fork, meets the same lock
   either way. The runtime installs no handler and makes no fork. */
ANTI_RT_PRINTF(2, 0) static void write_line(const char *head,
                                           const char *format, va_list rest)
{
    char line[LINE_ROOM];
    va_list again;
    size_t used = strlen(head);
    int n;

    if (hold_stdout()) {
        fflush(stdout);
        anti_rt_stream_release(stdout);
    }
    va_copy(again, rest);
    memcpy(line, head, used);
    n = vsnprintf(line + used, sizeof line - used, format, rest);
    if (n >= 0 && (size_t)n < sizeof line - used) {
        used += (size_t)n;
        line[used] = '\n';
        fwrite(line, 1, used + 1, stderr);
    } else {
        anti_rt_stream_hold(stderr);
        fputs(head, stderr);
        vfprintf(stderr, format, again);
        fputc('\n', stderr);
        anti_rt_stream_release(stderr);
    }
    va_end(again);
    fflush(stderr);
}

/* DESIGN: a program of a coverage tree writes its counts at exit, which
   abort skips. WRITE_COUNTS writes them first there, so the paths that
   end in a failure count in the measurement, see tools/coverage.cmake.
   Every other build has nothing in its place, so the runtime a package
   ships keeps its bytes. */
#if defined(ANTI_COVERAGE)
/* The profile runtime of clang, which a program of a coverage tree links. */
int __llvm_profile_write_file(void);
#define WRITE_COUNTS() __llvm_profile_write_file()
#else
#define WRITE_COUNTS()
#endif

void anti_rt_fail_exit(int status, const char *format, ...)
{
    va_list rest;

    va_start(rest, format);
    write_line("", format, rest);
    va_end(rest);
    exit(status);
}

void anti_rt_fail_abort(const char *format, ...)
{
    va_list rest;

    va_start(rest, format);
    write_line("", format, rest);
    va_end(rest);
    WRITE_COUNTS();
    abort();
}

void anti_rt_fail_memory(const char *format, ...)
{
    va_list rest;

    va_start(rest, format);
    write_line("anti: out of memory ", format, rest);
    va_end(rest);
    WRITE_COUNTS();
    abort();
}

void anti_rt_note(const char *format, ...)
{
    va_list rest;

    va_start(rest, format);
    write_line("", format, rest);
    va_end(rest);
}

_Noreturn void anti_rt_start_out_of_memory(void)
{
    anti_rt_fail_exit(70, "anti: out of memory at program start");
}

void *anti_rt_start_alloc(size_t size)
{
    void *p = ANTI_FAULT(ALLOC, NULL, malloc(size == 0 ? 1 : size));

    if (p == NULL) {
        anti_rt_start_out_of_memory();
    }
    return p;
}

/* DESIGN: `anti test` names the test it is about to run, so a trap
   reports which one failed before it prints the check. Nothing else sets a
   name, and the report line is then the trap alone. The name is the
   runner's own read-only text, so this keeps the pointer and copies
   nothing. A worker of the test may fail while the runner names the next,
   so ANTI_RT_LOCK_TEST guards the pointer and the length as one pair. */
static const unsigned char *running_name;
static int64_t running_length;
static int running_count;   /* the tests named so far */

void anti_rt_test_running(const unsigned char *name, int64_t length)
{
    anti_rt_lock_hold(ANTI_RT_LOCK_TEST);
    running_name = name;
    running_length = length;
    if (name != NULL) {
        running_count++;
    }
    anti_rt_lock_release(ANTI_RT_LOCK_TEST);
}

int anti_rt_test_is_running(void)
{
    int running;

    anti_rt_lock_hold(ANTI_RT_LOCK_TEST);
    running = running_name != NULL ? running_count : 0;
    anti_rt_lock_release(ANTI_RT_LOCK_TEST);
    return running;
}

bool anti_rt_fail_lock(enum anti_rt_lock which)
{
    int i;

    for (i = 0; i < LOCK_TRIES; i++) {
        if (anti_rt_monitor_try(anti_rt_monitor_of(which))) {
            return true;
        }
        lock_pause(i);
    }
    return false;
}

void anti_rt_fail_name_test(void)
{
    const unsigned char *name;
    int64_t length;

    if (!anti_rt_fail_lock(ANTI_RT_LOCK_TEST)) {
        return;
    }
    name = running_name;
    length = running_length;
    anti_rt_lock_release(ANTI_RT_LOCK_TEST);
    if (name != NULL) {
        anti_rt_note("FAIL %.*s", anti_rt_print_width(length),
                     (const char *)name);
    }
}

void anti_rt_fail_trap(const char *head, const char *format, va_list rest)
{
    anti_rt_fail_name_test();
    write_line(head, format, rest);
}

void anti_rt_fail_trap_end(void)
{
    WRITE_COUNTS();
    abort();
}
