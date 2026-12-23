/* The traps of a failed dev-mode check and of a collection changed
   while a loop walks it. */

#include "fail.h"
#include "std.h"

/* DESIGN: the compiler builds the text that names the file, the line and
   the operation, and it lives in the read-only data of the module. The
   kind names the values that follow it, because the labels belong to the
   check and not to the site. A build without the checks removes every
   call of this routine and the strings with it. */
_Noreturn void anti_rt_check_failed(const unsigned char *text,
                                    int64_t length, int32_t kind, int64_t a,
                                    int64_t b)
{
    int n = anti_rt_print_width(length);
    const char *at = (const char *)text;

    switch (kind) {
    case ANTI_CHECK_BOUNDS:
        anti_rt_fail_abort("%.*s: index %lld, length %lld", n, at,
                           (long long)a, (long long)b);
    case ANTI_CHECK_OVERFLOW:
        anti_rt_fail_abort("%.*s: left %lld, right %lld", n, at,
                           (long long)a, (long long)b);
    case ANTI_CHECK_VALUE:
        anti_rt_fail_abort("%.*s: value %lld", n, at, (long long)a);
    case ANTI_CHECK_VALUE_U:
        anti_rt_fail_abort("%.*s: value %llu", n, at,
                           (unsigned long long)a);
    case ANTI_CHECK_LEFT:
        anti_rt_fail_abort("%.*s: left %lld", n, at, (long long)a);
    case ANTI_CHECK_LEFT_U:
        anti_rt_fail_abort("%.*s: left %llu", n, at, (unsigned long long)a);
    default:
        anti_rt_fail_abort("%.*s: count %lld, width %lld", n, at,
                           (long long)a, (long long)b);
    }
}

/* DESIGN: the value of a float check is a float, which no word of
   anti_rt_check_failed holds, so the check has a routine of its own. It
   prints the digits an `f"..."` gives the value as an f64. An f32 comes
   widened, since its own shortest digits can name a value the type holds:
   2^31 gives 2147483600. They take at most 32 bytes, by
   anti_rt_float_text of std.h. */
_Noreturn void anti_rt_float_check_failed(const unsigned char *text,
                                          int64_t length, double value)
{
    unsigned char digits[32];
    int64_t count = anti_rt_float_text(digits, value, -1, 0, 0);

    anti_rt_fail_abort("%.*s: value %.*s", anti_rt_print_width(length),
                       (const char *)text, anti_rt_print_width(count),
                       (const char *)digits);
}

/* DESIGN: a collection records the place of each change with `here`, and
   the loop that finds the counts apart passes the last one on. A place of
   line 0 was never written, and the message then names the loop alone. */
_Noreturn void anti_rt_walk_changed(const unsigned char *text,
                                    int64_t length,
                                    const unsigned char *file,
                                    int64_t file_length, int64_t line)
{
    if (line == 0) {
        anti_rt_fail_abort("%.*s", anti_rt_print_width(length),
                           (const char *)text);
    }
    anti_rt_fail_abort("%.*s: changed at %.*s:%lld",
                       anti_rt_print_width(length), (const char *)text,
                       anti_rt_print_width(file_length),
                       (const char *)file, (long long)line);
}
