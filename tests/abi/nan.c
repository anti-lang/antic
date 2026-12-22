/* C functions for the program test abi_nan, by Q1 of "Answers of 2026-11-06,
   fourth set": C reads the bits of every float the program hands it. The
   program passes a NaN as an argument, among the variadic arguments and in a
   struct by value, and C calls a function the program exports and a callback
   the program passes, each of which returns a NaN. nan_keep records the bits
   of what it takes, through a function value of two words with a null
   context and through a pointer of one word that nan_keeper fills.
   nan_context passes a callback of C with a context of its own to a
   function the program exports, by Q3 of "Answers of 2026-11-07, third
   set". nan_result passes one that returns a NaN of C, by Q2 of "Answers
   of 2026-11-07, fourth set". */
#include "../binary_stdio.h"
#include <stdarg.h>
#include <stdint.h>
#include <string.h>

struct nan_pair {
    float x;
    float y;
};

struct nan_wide {
    double x;
    double y;
};

unsigned nan_bits32(float v)
{
    uint32_t bits;
    memcpy(&bits, &v, sizeof bits);
    return bits;
}

unsigned long long nan_bits64(double v)
{
    uint64_t bits;
    memcpy(&bits, &v, sizeof bits);
    return bits;
}

unsigned nan_pair_y(struct nan_pair p)
{
    return nan_bits32(p.y);
}

unsigned long long nan_wide_y(struct nan_wide p)
{
    return nan_bits64(p.y);
}

/* The double after count, as a variadic argument of C. */
unsigned long long nan_variadic(int count, ...)
{
    va_list list;
    double v;

    va_start(list, count);
    v = va_arg(list, double);
    va_end(list);
    return count == 1 ? nan_bits64(v) : 0;
}

float anti_nan_make(float z, int kind);
double anti_nan_make64(double z, int kind);

unsigned nan_exported(float z, int kind)
{
    return nan_bits32(anti_nan_make(z, kind));
}

unsigned long long nan_exported64(double z, int kind)
{
    return nan_bits64(anti_nan_make64(z, kind));
}

unsigned nan_callback(float (*f)(float, int), float z, int kind)
{
    return nan_bits32(f(z, kind));
}

static uint32_t kept_bits;

/* Record the bits of v, which nan_kept gives, and return v. */
float nan_keep(float v)
{
    memcpy(&kept_bits, &v, sizeof kept_bits);
    return v;
}

unsigned nan_kept(void)
{
    return kept_bits;
}

/* nan_keep, as a function pointer that C fills. */
float (*nan_keeper(void))(float)
{
    return nan_keep;
}

float anti_nan_pass(float (*f)(float, unsigned char *), unsigned char *context, float z,
                    int kind, int through);

/* Record the bits of v in the word that context points at, and return v. */
static float nan_record(float v, unsigned char *context)
{
    memcpy(context, &v, sizeof(uint32_t));
    return v;
}

/* The bits nan_record takes of NaN number kind, which the program passes
   to it directly when through is 0 and through a function of its own
   otherwise. The context is the address of a local, never NULL. */
unsigned nan_context(float z, int kind, int through)
{
    uint32_t bits = 0;

    anti_nan_pass(nan_record, (unsigned char *)&bits, z, kind, through);
    return bits;
}

unsigned anti_nan_result(float (*f)(float, unsigned char *), unsigned char *context,
                         float kind, int how, float *out);

/* NaN number kind of the three, from the zero that context points at: 0/0,
   its negation and a negative NaN with a payload. */
static float nan_produce(float kind, unsigned char *context)
{
    float z;
    float v;
    uint32_t bits = 0xffd00000u;

    memcpy(&z, context, sizeof z);
    if (kind == 0.0f) {
        return z / z;
    }
    if (kind == 1.0f) {
        return -(z / z);
    }
    memcpy(&v, &bits, sizeof v);
    return v + z;
}

/* The bits of NaN number kind that nan_produce returns to the program,
   which hands them to C when how is 0, writes them into a union when it is
   1 and stores them into out otherwise. */
unsigned nan_result(float z, int kind, int how)
{
    float out = 0.0f;
    unsigned bits = anti_nan_result(nan_produce, (unsigned char *)&z, (float)kind, how, &out);

    return how == 2 ? nan_bits32(out) : bits;
}
