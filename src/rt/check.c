/* The traps of the checks that the compiler writes into a dev build: a
   value out of its range, a failed assertion, an object without a table, an
   abstract function without a body and a collection changed while a loop
   walks it. */

#include <stddef.h>

#include "fail.h"
#include "std.h"

/* DESIGN: B-2 of docs/v2-spec.md gives a trap its check, then its place. The
   compiler builds both as one text of the read-only data of the module, the
   check, a NUL and `<file>:<line>:<column>`, and the values of the check
   stand between the two. Neither holds a NUL: a source and a path hold
   none, and antic refuses one in the text of an assertion. */
struct trap_text {
    int check_length;
    int place_length;
    const char *check;
    const char *place;
    const char *at;     /* " at ", or empty without a place */
};

static struct trap_text split(const unsigned char *text, int64_t length)
{
    struct trap_text t;
    int64_t end = length;

    while (end > 0 && text[end - 1] != 0) {
        end--;
    }
    t.check = (const char *)text;
    t.check_length = anti_rt_print_width(end > 0 ? end - 1 : length);
    t.place = (const char *)text + end;
    t.place_length = end > 0 ? anti_rt_print_width(length - end) : 0;
    t.at = end > 0 ? " at " : "";
    return t;
}

/* The arguments of the check and of the place of t, for `%.*s` and
   `%s%.*s`. */
#define CHECK_OF(t) (t).check_length, (t).check
#define PLACE_OF(t) (t).at, (t).place_length, (t).place

/* DESIGN: the kind names the values that follow the check, because the
   labels belong to the check and not to the site. A build without the
   checks removes every call of this routine and the strings with it. */
_Noreturn void anti_rt_check_failed(const unsigned char *text,
                                    int64_t length, int32_t kind, int64_t a,
                                    int64_t b)
{
    struct trap_text t = split(text, length);

    switch (kind) {
    case ANTI_CHECK_BOUNDS:
        anti_rt_trap("%.*s: index %lld, length %lld%s%.*s", CHECK_OF(t),
                     (long long)a, (long long)b, PLACE_OF(t));
    case ANTI_CHECK_OVERFLOW:
        anti_rt_trap("%.*s: left %lld, right %lld%s%.*s", CHECK_OF(t),
                     (long long)a, (long long)b, PLACE_OF(t));
    case ANTI_CHECK_VALUE:
        anti_rt_trap("%.*s: value %lld%s%.*s", CHECK_OF(t), (long long)a,
                     PLACE_OF(t));
    case ANTI_CHECK_VALUE_U:
        anti_rt_trap("%.*s: value %llu%s%.*s", CHECK_OF(t),
                     (unsigned long long)a, PLACE_OF(t));
    case ANTI_CHECK_LEFT:
        anti_rt_trap("%.*s: left %lld%s%.*s", CHECK_OF(t), (long long)a,
                     PLACE_OF(t));
    case ANTI_CHECK_LEFT_U:
        anti_rt_trap("%.*s: left %llu%s%.*s", CHECK_OF(t),
                     (unsigned long long)a, PLACE_OF(t));
    default:
        anti_rt_trap("%.*s: count %lld, width %lld%s%.*s", CHECK_OF(t),
                     (long long)a, (long long)b, PLACE_OF(t));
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
    struct trap_text t = split(text, length);
    unsigned char digits[32];
    int64_t count = anti_rt_float_text(digits, value, -1, 0, 0);

    anti_rt_trap("%.*s: value %.*s%s%.*s", CHECK_OF(t),
                 anti_rt_print_width(count), (const char *)digits,
                 PLACE_OF(t));
}

/* DESIGN: a collection records the place of each change with `here`, and
   the loop that finds the counts apart passes the last one on. A place of
   line 0 was never written, and the message then names the loop alone. */
_Noreturn void anti_rt_walk_changed(const unsigned char *text,
                                    int64_t length,
                                    const unsigned char *file,
                                    int64_t file_length, int64_t line)
{
    struct trap_text t = split(text, length);

    if (line == 0) {
        anti_rt_trap("%.*s%s%.*s", CHECK_OF(t), PLACE_OF(t));
    }
    anti_rt_trap("%.*s: changed at %.*s:%lld%s%.*s", CHECK_OF(t),
                 anti_rt_print_width(file_length), (const char *)file,
                 (long long)line, PLACE_OF(t));
}

/* DESIGN: the compiler builds the text of a failed assertion, and it
   lives in the read-only data of the module. This routine prints that
   one string and ends the program. A release build removes every call
   of it and the strings with them. */
_Noreturn void anti_rt_assert_failed(const unsigned char *text,
                                     int64_t length)
{
    struct trap_text t = split(text, length);

    anti_rt_trap("%.*s%s%.*s", CHECK_OF(t), PLACE_OF(t));
}

_Noreturn void anti_rt_table_check_failed(const unsigned char *name,
                                          int64_t length)
{
    struct trap_text t = split(name, length);

    anti_rt_trap("table not set: the object is no %.*s%s%.*s", CHECK_OF(t),
                 PLACE_OF(t));
}

/* The entry of a table is one function for every call that reaches it, so
   the frames alone name the place. */
_Noreturn void anti_rt_abstract_check_failed(const unsigned char *name,
                                             int64_t length)
{
    anti_rt_trap("abstract function called: `%.*s` has no body",
                 anti_rt_print_width(length), (const char *)name);
}
