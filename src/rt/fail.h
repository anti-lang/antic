/* The failure routines of the runtime: the one form of every failure it
   reports in src/rt/assert.c, the trap in trap.c, and the failed assertions
   and checks of a program in check.c and table.c. */

#ifndef ANTI_RT_FAIL_H
#define ANTI_RT_FAIL_H

#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#include "platform.h"

/* DESIGN: the failure routine of the runtime, in src/rt/assert.c. Every
   failure the runtime reports goes through it, so each has one form. It
   flushes standard output, writes the formatted text and a newline to
   standard error, and ends the program. anti_rt_fail_exit ends it with
   the status, as a refusal at start does with 70. anti_rt_fail_abort
   aborts, for a state the program cannot go on from. */
ANTI_RT_PRINTF(2, 3) _Noreturn void anti_rt_fail_exit(int status,
                                                const char *format, ...);
ANTI_RT_PRINTF(1, 2) _Noreturn void anti_rt_fail_abort(const char *format,
                                                 ...);

/* The line `FAIL <name>` of the test that `anti test` runs, which comes
   before the line of a trap. Outside a test it writes nothing. */
void anti_rt_fail_name_test(void);

/* Write the start of a trap: the line of the running test, then head and
   the text that format gives. */
ANTI_RT_PRINTF(2, 0) void anti_rt_fail_trap(const char *head,
                                            const char *format,
                                            va_list rest);

/* Abort after the frames of a trap. */
_Noreturn void anti_rt_fail_trap_end(void);

/* Take the lock which for a program that ends, or give false after a second.

   DESIGN: a handler of a signal may end the program on a thread that holds
   the lock, which would then wait for itself without end. The runtime holds
   these locks for a few steps alone, so a second means that. */
bool anti_rt_fail_lock(enum anti_rt_lock which);

/* The failure of a check, in src/rt/trap.c:
   `trap: `, the text that format gives and the frames in a dev build, and
   `anti: ` and the text in a release build, and an abort. The caller holds
   no lock. */
ANTI_RT_PRINTF(1, 2) _Noreturn void anti_rt_trap(const char *format, ...);

/* The failure of memory the runtime asked for: `anti: out of memory `,
   then the text that format gives, as anti_rt_fail_abort writes it, and
   an abort. Every such failure of the runtime has this one form. */
ANTI_RT_PRINTF(1, 2) _Noreturn void anti_rt_fail_memory(const char *format,
                                                  ...);

/* The precision that `%.*s` takes for a text of length bytes, which is
   an int: the length, INT_MAX for a text that no int counts, and 0 for a
   length below zero. */
static inline int anti_rt_print_width(int64_t length)
{
    if (length < 0) {
        return 0;
    }
    return length > INT_MAX ? INT_MAX : (int)length;
}

/* The same form for a line that reports and goes on, as a library that
   discovery passes over. */
ANTI_RT_PRINTF(1, 2) void anti_rt_note(const char *format, ...);

/* A block of size bytes of the C library for the start of a program,
   and of one byte for a size of 0. Memory that runs out ends the
   program with status 70 and the line "anti: out of memory at program
   start", as anti_rt_start_out_of_memory does. The caller frees the
   block with free. */
void *anti_rt_start_alloc(size_t size);

/* End the program because the memory of its start ran out, with status
   70 and the one line of anti_rt_start_alloc. */
_Noreturn void anti_rt_start_out_of_memory(void);

/* The checks of a program, in src/rt/check.c. text is the check, a NUL and
   its place, `<file>:<line>:<column>`, or the check alone. Each ends in
   anti_rt_trap. */

/* The trap of a failed assertion. */
_Noreturn void anti_rt_assert_failed(const unsigned char *text,
                                     int64_t length);

/* Name the test that is running, which a trap reports before its
   check. The runner of `anti test` is the one caller. */
void anti_rt_test_running(const unsigned char *name, int64_t length);

/* The number of the test that anti_rt_test_running names, from 1, else 0.
   A window of anti.graphics opens over a recorder while it is not 0, and
   anti.audio starts a record of its plays for each number. */
int anti_rt_test_is_running(void);

/* Which values a failed dev-mode check prints between its check and its
   place. The kind names the labels of the values. */
enum anti_check {
    ANTI_CHECK_BOUNDS,      /* An index and a length. */
    ANTI_CHECK_OVERFLOW,    /* The two operands of + - or *. */
    ANTI_CHECK_VALUE,       /* One signed value. */
    ANTI_CHECK_VALUE_U,     /* One unsigned value. */
    ANTI_CHECK_LEFT,        /* The signed left operand of / or %. */
    ANTI_CHECK_LEFT_U,      /* The unsigned left operand of / or %. */
    ANTI_CHECK_SHIFT        /* A shift count and the width of its type. */
};

/* The trap of a failed check, with the values the kind names. */
_Noreturn void anti_rt_check_failed(const unsigned char *text,
                                    int64_t length, int32_t kind, int64_t a,
                                    int64_t b);

/* The trap of a failed check of the float value, with its shortest
   digits. An f32 comes widened to a double. */
_Noreturn void anti_rt_float_check_failed(const unsigned char *text,
                                          int64_t length, double value);

/* The trap of a walk whose collection changed, which the check names, with
   the file and the line of the last change when the collection recorded
   one. */
_Noreturn void anti_rt_walk_changed(const unsigned char *text,
                                    int64_t length,
                                    const unsigned char *file,
                                    int64_t file_length, int64_t line);

/* The trap of a dispatch on an object whose table is zero. name is the
   class it was taken for, with the place as in a text above. */
_Noreturn void anti_rt_table_check_failed(const unsigned char *name,
                                          int64_t length);

/* The same failure in `delete` and in a teardown, in src/rt/table.c, which
   every build checks: `anti: `, the name of the class and an abort. The name
   is not a C string, so its length comes with it. */
_Noreturn void anti_rt_table_unset(const unsigned char *name,
                                   int64_t length);

/* The trap of a dev build whose `destruct` of an abstract class calls the
   abstract function that name names, `Class.function`. */
_Noreturn void anti_rt_abstract_check_failed(const unsigned char *name,
                                             int64_t length);

/* The same end in a release build, in src/rt/table.c: `anti: `, the text
   and an abort. */
_Noreturn void anti_rt_abstract_called(const unsigned char *name,
                                       int64_t length);

#endif
