/* The options of the runtime: the count of the worker pool, the frames of
   an error in a release build and the seed of the hashing collections.

   DESIGN: the command line is the one place the runtime takes an option
   from. It reads no file and no environment variable of its own. The start
   of the program writes each value before main, on the one thread there
   is, and nothing changes it later. */

#include <stdint.h>
#include <string.h>

#include "conf.h"
#include "fail.h"
#include "hash.h"
#include "rt.h"

static const char prefix[] = "--anti.";

/* The count of --anti.threads, or 0. */
static int32_t threads;

/* A startup error: the message through the failure routine and status
   70, the status of every refusal at start. The format is a literal. */
#define startup_error(...) anti_rt_fail_exit(70, "anti: " __VA_ARGS__)

int32_t anti_rt_conf_threads(void)
{
    return threads;
}

/* The number from low to high that text names in decimal digits, into
   *out. Gives 0 for any other text: an empty one, a sign, another byte or
   a number out of the range.
   DESIGN: a number is read digit by digit against its bound, so every
   target takes the same texts. The C library leaves a number out of range
   open, and the C libraries of the targets differ on it. */
static int number_of(const char *text, uint64_t low, uint64_t high,
                     uint64_t *out)
{
    uint64_t n = 0;

    if (*text == '\0') {
        return 0;
    }
    for (; *text != '\0'; text++) {
        unsigned digit = (unsigned)(unsigned char)*text - '0';
        if (digit > 9 || n > (high - digit) / 10) {
            return 0;
        }
        n = n * 10 + digit;
    }
    *out = n;
    return n >= low;
}

int anti_rt_conf_option(const char *arg)
{
    const char *name;
    const char *value;
    size_t length;
    uint64_t number = 0;

    if (strncmp(arg, prefix, sizeof prefix - 1) != 0) {
        return 0;
    }
    name = arg + sizeof prefix - 1;
    length = strcspn(name, "=");
    value = name[length] == '=' ? name + length + 1 : NULL;
    if (length == 7 && memcmp(name, "threads", length) == 0) {
        if (value == NULL) {
            startup_error("--anti.threads takes a value");
        }
        if (!number_of(value, 1, ANTI_RT_THREADS_MAX, &number)) {
            startup_error("--anti.threads takes a count from 1 to %ld, "
                          "found %s",
                          (long)ANTI_RT_THREADS_MAX, value);
        }
        threads = (int32_t)number;
    } else if (length == 9 && memcmp(name, "backtrace", length) == 0) {
        if (value != NULL) {
            startup_error("--anti.backtrace takes no value, found %s", value);
        }
        anti_rt_option_backtrace = 1;
    } else if (length == 9 && memcmp(name, "hash_seed", length) == 0) {
        if (value == NULL) {
            startup_error("--anti.hash_seed takes a value");
        }
        if (!number_of(value, 0, UINT64_MAX, &number)) {
            startup_error("--anti.hash_seed takes a number from 0 to %llu, "
                          "found %s",
                          (unsigned long long)UINT64_MAX, value);
        }
        anti_rt_hash_seed_set(number);
    } else {
        /* The name of a line that is no option goes out as it came, up to
           its `=`. No argument is longer than an int holds. */
        startup_error("unknown runtime option `%.*s`",
                      (int)(name + length - arg), arg);
    }
    return 1;
}
