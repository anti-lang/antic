/* The C behind anti.text: helpers of text, the buffer of a Builder,
   floats to text and text to floats. */

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "atomic.h"
#include "fail.h"
#include "fault.h"
#include "grow.h"
#include "platform.h"
#include "std.h"
#include "utf.h"

struct anti_text anti_rt_text_from_c(const unsigned char *bytes)
{
    struct anti_text text;

    text.ptr = bytes;
    text.len = (int64_t)strlen((const char *)bytes);
    return text;
}

/* One text that anti_rt_text_kept keeps, and the one kept before it. */
struct kept_text {
    struct kept_text *next;
    int64_t length;
    unsigned char bytes[];
};

/* The texts kept so far, the last one first. */
static struct kept_text *kept_texts;

/* DESIGN: the system writes a message into storage that its next call may
   write over, M302 of the third audit. An error keeps its message in a
   str, which copies as a pointer, so a program may hold the message past
   the error.
   The runtime keeps one copy of each distinct text from its first use to
   the end of the program, and every error of that text shares it. A
   system has few texts, about one per code. A thread adds a text with a
   compare and swap and needs no lock, and two threads that add the same
   text at once keep a copy each. */
struct anti_text anti_rt_text_kept(const unsigned char *bytes)
{
    size_t length = strlen((const char *)bytes);
    struct kept_text *k = (struct kept_text *)(intptr_t)anti_rt_atomic_load(
        &kept_texts, (int64_t)sizeof kept_texts);
    struct anti_text text;
    int64_t head;

    while (k != NULL && ((size_t)k->length != length ||
                         memcmp(k->bytes, bytes, length) != 0)) {
        k = k->next;
    }
    if (k == NULL) {
        k = ANTI_FAULT(ALLOC, NULL, malloc(sizeof *k + length + 1));
        if (k == NULL) {
            anti_rt_out_of_memory((int64_t)(sizeof *k + length + 1));
        }
        k->length = (int64_t)length;
        memcpy(k->bytes, bytes, length + 1);
        anti_rt_memory_kept(k);
        do {
            head = anti_rt_atomic_load(&kept_texts,
                                       (int64_t)sizeof kept_texts);
            k->next = (struct kept_text *)(intptr_t)head;
        } while (anti_rt_atomic_compare_swap(&kept_texts,
                                             (int64_t)sizeof kept_texts, head,
                                             (int64_t)(intptr_t)k) == 0);
    }
    text.ptr = k->bytes;
    text.len = k->length;
    return text;
}

struct anti_text anti_rt_text_slice(const unsigned char *bytes, int64_t len)
{
    struct anti_text text;

    text.ptr = bytes;
    text.len = len;
    return text;
}

/* DESIGN: `s.to_bytes()` and `data.to_text()` copy, since a `[]byte` can
   be written and a `str` never changes. The copy is memory of the C
   library, which the program frees with `free(result.ptr)`, as it frees
   the text of an `f"..."`. An empty copy still holds one byte, so its
   pointer is never null. */
struct anti_text anti_rt_text_copy(const unsigned char *bytes, int64_t len)
{
    struct anti_text text;
    unsigned char *copy =
        ANTI_FAULT(ALLOC, NULL, malloc(len > 0 ? (size_t)len : 1));

    if (copy == NULL) {
        anti_rt_fail_memory("in a copy of %lld bytes", (long long)len);
    }
    if (len > 0) {
        memcpy(copy, bytes, (size_t)len);
    }
    text.ptr = copy;
    text.len = len;
    return text;
}

/* The copy of anti_rt_text_copy, which anti.text declares as `[]byte`. */
struct anti_text anti_rt_bytes_copy(const unsigned char *bytes, int64_t len)
{
    return anti_rt_text_copy(bytes, len);
}

/* See std.h. */
int64_t anti_rt_text_invalid(const unsigned char *bytes, int64_t len)
{
    int64_t i = 0;

    while (i < len) {
        size_t length = 0;
        (void)anti_rt_utf8_decode(bytes + i, (size_t)(len - i), &length);
        if (length == 0) {
            return i;
        }
        i += (int64_t)length;
    }
    return -1;
}

int anti_rt_same_bytes(const unsigned char *a, int64_t a_length,
                       const unsigned char *b, int64_t b_length)
{
    return a_length == b_length &&
           (a_length == 0 || memcmp(a, b, (size_t)a_length) == 0);
}

int64_t anti_rt_compare_bytes(const unsigned char *a, int64_t a_length,
                              const unsigned char *b, int64_t b_length)
{
    int64_t shorter = a_length < b_length ? a_length : b_length;
    int order = shorter > 0 ? memcmp(a, b, (size_t)shorter) : 0;

    if (order != 0) {
        return order < 0 ? -1 : 1;
    }
    return a_length < b_length ? -1 : a_length > b_length ? 1 : 0;
}

/* Make room for count more bytes and the NUL after them. Memory that
   runs out ends the program through anti_rt_out_of_memory, and so does a
   count that no size holds, by decision 4 of "Decisions of 2026-10-11". */
static void reserve(struct anti_builder *b, int64_t count)
{
    unsigned char *room = NULL;

    if (count < INT64_MAX) {
        room = anti_rt_reserve(b->room, &b->capacity, b->length, count + 1,
                               32);
    }
    if (room == NULL) {
        anti_rt_out_of_memory(count);
    }
    b->room = room;
}

/* DESIGN: the buffer of `anti.text.Builder` lives here. The default
   `serialize` of the root class writes an object into one, and the
   runtime holds that body. The class is a face over these functions, so
   one buffer serves both sides. A mismatch of the layout breaks the
   builder test at once.

   DESIGN: the class also appends in place while the room holds the bytes
   and their NUL, without a call, which LLVM cannot inline into this C.
   It keeps the rule of this function: one byte past the length for the
   NUL, and growth here alone. Eddie decided it on 2026-10-06, and
   `put` of src/std/anti/text.anti holds the measurement. */
void anti_rt_builder_append(struct anti_builder *b,
                            const unsigned char *bytes, int64_t len)
{
    if (len <= 0) {
        return;
    }
    reserve(b, len);
    memcpy(b->room + b->length, bytes, (size_t)len);
    b->length += len;
    b->room[b->length] = 0;
}

void anti_rt_builder_fill(struct anti_builder *b, int64_t at, int64_t byte,
                          int64_t count)
{
    if (count <= 0 || at < 0 || at > b->length) {
        return;
    }
    reserve(b, count);
    memmove(b->room + at + count, b->room + at, (size_t)(b->length - at));
    memset(b->room + at, (int)(byte & 0xFF), (size_t)count);
    b->length += count;
    b->room[b->length] = 0;
}

/* DESIGN: the bytes an `f"..."` gives belong to the program, which frees
   them with `free(s.ptr)`. An empty builder has no memory, so it takes
   one byte for the NUL, and every text it gives can be freed alike. When
   that byte finds no memory the program ends, as for every byte of the
   builder. */
struct anti_text anti_rt_builder_take(struct anti_builder *b)
{
    struct anti_text text;
    unsigned char *room = b->room;

    if (room == NULL) {
        room = ANTI_FAULT(ALLOC, NULL, malloc(1));
        if (room == NULL) {
            anti_rt_out_of_memory(1);
        }
        room[0] = 0;
    }
    text.ptr = room;
    text.len = b->length;
    b->room = NULL;
    b->length = 0;
    b->capacity = 0;
    return text;
}

/* DESIGN: the digits of a float come from its exact value and never from
   the C library. printf rounds a tie by the rules of its own version. The
   C runtime of Windows before 10 2004 writes 0.25 at one digit as 0.3,
   and every other one writes 0.2. A double is m * 2^e with an integer m,
   so its decimal form is finite. The code below finds every digit of it
   with integers. Rounding reads the exact remainder, and a tie goes to
   the even digit, as IEEE 754 asks. */

/* The most digits an exact value below takes: m * 5^1075 with m below
   2^54, the half-way point above the smallest double. */
#define EXACT_DIGITS 780
#define BIG_LIMBS ((EXACT_DIGITS + 8) / 9)
#define BILLION 1000000000u

/* A non-negative integer in base 10^9, the lowest limb first. */
struct big {
    uint32_t limb[BIG_LIMBS];
    int count;
};

/* A value as the digits of d after a decimal point, times 10^point. The
   first digit is never 0 and the last one never 0. No digits at all is
   zero. */
struct decimal {
    char d[EXACT_DIGITS];
    int64_t count;
    int64_t point;
};

/* The sign, the integer m and the power e of a double, or of the float
   it holds when single is set. boundary is set when m is the smallest of
   its binade, so the value below lies half as far as the one above. */
struct parts {
    bool negative;
    bool boundary;
    uint64_t m;
    int e;
};

static struct parts parts_of(double value, bool single)
{
    struct parts p;

    if (single) {
        float f = (float)value;
        uint32_t bits;
        uint32_t power;
        uint32_t fraction;
        memcpy(&bits, &f, sizeof bits);
        power = (bits >> 23) & 0xFF;
        fraction = bits & 0x7FFFFF;
        p.negative = (bits >> 31) != 0;
        p.m = power == 0 ? fraction : fraction | 0x800000;
        p.e = power == 0 ? -149 : (int)power - 150;
        p.boundary = fraction == 0 && power > 1;
    } else {
        uint64_t bits;
        uint64_t power;
        uint64_t fraction;
        memcpy(&bits, &value, sizeof bits);
        power = (bits >> 52) & 0x7FF;
        fraction = bits & 0xFFFFFFFFFFFFFull;
        p.negative = (bits >> 63) != 0;
        p.m = power == 0 ? fraction : fraction | 0x10000000000000ull;
        p.e = power == 0 ? -1074 : (int)power - 1075;
        p.boundary = fraction == 0 && power > 1;
    }
    return p;
}

static void big_multiply(struct big *b, uint32_t k)
{
    uint64_t carry = 0;
    int i;

    for (i = 0; i < b->count; i++) {
        uint64_t x = (uint64_t)b->limb[i] * k + carry;
        b->limb[i] = (uint32_t)(x % BILLION);
        carry = x / BILLION;
    }
    while (carry != 0 && b->count < BIG_LIMBS) {
        b->limb[b->count++] = (uint32_t)(carry % BILLION);
        carry /= BILLION;
    }
}

/* The digits of m * 2^e. A negative e multiplies by 5^-e instead and
   moves the point e places to the left. */
static void exact(uint64_t m, int e, struct decimal *out)
{
    struct big b;
    uint32_t top;
    char high[9];
    int64_t n = 0;
    int left;
    int i;

    b.count = 0;
    for (; m != 0; m /= BILLION) {
        b.limb[b.count++] = (uint32_t)(m % BILLION);
    }
    for (left = e; left >= 29; left -= 29) {
        big_multiply(&b, 1u << 29);
    }
    if (left > 0) {
        big_multiply(&b, 1u << left);
    }
    /* 5^13 is the largest power of 5 below 2^32. */
    for (left = -e; left >= 13; left -= 13) {
        big_multiply(&b, 1220703125u);
    }
    if (left > 0) {
        uint32_t five = 1;
        for (; left > 0; left--) {
            five *= 5;
        }
        big_multiply(&b, five);
    }
    out->count = 0;
    out->point = 0;
    if (b.count == 0) {
        return;
    }
    left = 0;
    for (top = b.limb[b.count - 1]; top != 0; top /= 10) {
        high[left++] = (char)('0' + top % 10);
    }
    while (left > 0) {
        out->d[n++] = high[--left];
    }
    for (i = b.count - 2; i >= 0; i--) {
        uint32_t v = b.limb[i];
        int k;
        for (k = 8; k >= 0; k--) {
            out->d[n + k] = (char)('0' + v % 10);
            v /= 10;
        }
        n += 9;
    }
    out->point = n + (e < 0 ? e : 0);
    while (n > 0 && out->d[n - 1] == '0') {
        n--;
    }
    out->count = n;
}

static void cut_to(struct decimal *v, int64_t keep, bool up);

/* Keep the first keep digits of v and round the rest away, a tie to the
   even digit. Below one digit the value rounds to zero or to one unit of
   the place before its first digit. */
static void round_to(struct decimal *v, int64_t keep)
{
    bool up;

    if (v->count == 0 || keep >= v->count) {
        return;
    }
    if (keep < 0) {
        v->count = 0;
        return;
    }
    if (v->d[keep] != '5') {
        up = v->d[keep] > '5';
    } else {
        /* The digits of v end in no 0, so a 5 that is not the last digit
           has more after it and lies above the tie. */
        up = keep + 1 < v->count ||
             (keep > 0 && (v->d[keep - 1] - '0') % 2 == 1);
    }
    cut_to(v, keep, up);
}

/* Keep the first keep digits of v, which has more, from 0 on, and add one
   unit of the last place when up holds. */
static void cut_to(struct decimal *v, int64_t keep, bool up)
{
    int64_t i;

    v->count = keep;
    if (up) {
        i = keep - 1;
        while (i >= 0 && v->d[i] == '9') {
            i--;
        }
        if (i < 0) {
            v->d[0] = '1';
            v->count = 1;
            v->point++;
        } else {
            v->d[i]++;
            v->count = i + 1;
        }
    }
    while (v->count > 0 && v->d[v->count - 1] == '0') {
        v->count--;
    }
}

/* Compare two values that are not zero, as -1, 0 or 1. */
static int compare(const struct decimal *a, const struct decimal *b)
{
    int64_t n = a->count > b->count ? a->count : b->count;
    int64_t i;

    if (a->point != b->point) {
        return a->point < b->point ? -1 : 1;
    }
    for (i = 0; i < n; i++) {
        char x = i < a->count ? a->d[i] : '0';
        char y = i < b->count ? b->d[i] : '0';
        if (x != y) {
            return x < y ? -1 : 1;
        }
    }
    return 0;
}

/* The fewest digits of p that read back as the same value. They are the
   first count that rounds into the interval between the half-way points
   to the neighbours. A reader rounds a tie to the even value, so the ends
   belong to the interval when m is even. Seventeen always do. */
static void shortest(const struct parts *p, struct decimal *out)
{
    struct decimal value;
    struct decimal low;
    struct decimal high;
    bool even = p->m % 2 == 0;
    int64_t digits;

    exact(p->m, p->e, &value);
    exact(2 * p->m + 1, p->e - 1, &high);
    if (p->boundary) {
        exact(4 * p->m - 1, p->e - 2, &low);
    } else {
        exact(2 * p->m - 1, p->e - 1, &low);
    }
    /* The value rounded to a count of digits is the nearer of the two
       values of that count around it. Below a power of two the interval
       reaches half as far down as up, so where the nearer lies outside it
       the other one may lie inside, and it is tried next, by T330 of
       docs/audit/tests-findings.md. */
    for (digits = 1; digits < 17; digits++) {
        int k;
        for (k = 0; k < 3; k++) {
            int below;
            int above;
            *out = value;
            if (k == 0) {
                round_to(out, digits);
            } else if (digits < out->count) {
                cut_to(out, digits, k == 2);
            } else {
                break;
            }
            below = compare(out, &low);
            above = compare(out, &high);
            if ((below > 0 || (even && below == 0)) &&
                (above < 0 || (even && above == 0))) {
                return;
            }
        }
    }
    *out = value;
    round_to(out, 17);
}

/* Bytes on their way to a builder, handed over a block at a time, or into
   the room of a caller when b is NULL. That room holds the whole text. */
struct sink {
    struct anti_builder *b;
    unsigned char *room;
    int64_t size;
    int64_t used;
};

static void flush(struct sink *s)
{
    if (s->b != NULL) {
        anti_rt_builder_append(s->b, s->room, s->used);
        s->used = 0;
    }
}

static void put(struct sink *s, char c)
{
    if (s->used == s->size) {
        flush(s);
    }
    s->room[s->used++] = (unsigned char)c;
}

/* The digit of v at index i, which is 0 outside its digits. */
static char digit_at(const struct decimal *v, int64_t i)
{
    return i >= 0 && i < v->count ? v->d[i] : '0';
}

/* `e`, the sign of power and at least two of its digits, as C writes
   them. */
static void put_power(struct sink *s, int64_t power)
{
    char digits[24];
    int n = 0;
    int64_t size = power < 0 ? -power : power;

    put(s, 'e');
    put(s, power < 0 ? '-' : '+');
    for (; size != 0 || n < 2; size /= 10) {
        digits[n++] = (char)('0' + size % 10);
    }
    while (n > 0) {
        put(s, digits[--n]);
    }
}

/* v in the form of `%.*f`, precision digits after the point. */
static void put_fixed(struct sink *s, const struct decimal *v,
                      int64_t precision)
{
    int64_t i;

    if (v->count == 0 || v->point <= 0) {
        put(s, '0');
    } else {
        for (i = 0; i < v->point; i++) {
            put(s, digit_at(v, i));
        }
    }
    if (precision > 0) {
        put(s, '.');
        for (i = 0; i < precision; i++) {
            put(s, v->count == 0 ? '0' : digit_at(v, v->point + i));
        }
    }
}

/* v in the form of `%.*e`, precision digits after the point. */
static void put_scientific(struct sink *s, const struct decimal *v,
                           int64_t precision)
{
    int64_t i;

    put(s, v->count == 0 ? '0' : v->d[0]);
    if (precision > 0) {
        put(s, '.');
        for (i = 1; i <= precision; i++) {
            put(s, digit_at(v, i));
        }
    }
    put_power(s, v->count == 0 ? 0 : v->point - 1);
}

/* DESIGN: a float without a precision is written with the fewest digits
   that read back as the same value. It stands in positional form when
   the exponent of its first digit lies from -4 to 15, and in the form
   `d.ddde+XX` otherwise or when exponent is set. */
static void put_shortest(struct sink *s, const struct decimal *v,
                         bool exponent)
{
    int64_t power = v->count == 0 ? 0 : v->point - 1;
    int64_t places = v->count - v->point;

    if (!exponent && power >= -4 && power < 16) {
        put_fixed(s, v, places > 0 ? places : 0);
    } else {
        put_scientific(s, v, v->count > 1 ? v->count - 1 : 0);
    }
}

/* The digits of value into s, as anti_rt_builder_float states them. */
static void put_float(struct sink *s, double value, int64_t precision,
                      int64_t exponent, int64_t single)
{
    struct decimal v;
    struct parts p;

    if (isnan(value) || isinf(value)) {
        const char *word = isnan(value) ? "nan" : value < 0 ? "-inf" : "inf";
        while (*word != '\0') {
            put(s, *word++);
        }
        return;
    }
    p = parts_of(value, precision < 0 && single != 0);
    if (p.negative) {
        put(s, '-');
    }
    if (precision < 0) {
        if (p.m == 0) {
            v.count = 0;
            v.point = 0;
        } else {
            shortest(&p, &v);
        }
        put_shortest(s, &v, exponent != 0);
    } else {
        /* DESIGN: every digit a precision asks for is written, by item 9
           of "Answers of 2026-11-19" in docs/decisions.md. A precision too
           large for memory ends the run through anti_rt_out_of_memory, as
           any text does. The count of digits that round_to keeps saturates,
           since no value holds more digits than a precision past INT64_MAX
           less its point. */
        exact(p.m, p.e, &v);
        if (exponent != 0) {
            round_to(&v, precision < INT64_MAX ? precision + 1 : precision);
            put_scientific(s, &v, precision);
        } else {
            round_to(&v, v.point > 0 && precision > INT64_MAX - v.point
                             ? INT64_MAX
                             : v.point + precision);
            put_fixed(s, &v, precision);
        }
    }
}

void anti_rt_builder_float(struct anti_builder *b, double value,
                           int64_t precision, int64_t exponent, int64_t single)
{
    unsigned char room[128];
    struct sink s = {b, room, sizeof room, 0};

    put_float(&s, value, precision, exponent, single);
    flush(&s);
}

int64_t anti_rt_float_text(unsigned char *room, double value,
                           int64_t precision, int64_t exponent,
                           int64_t single)
{
    struct sink s = {NULL, room, INT64_MAX, 0};

    put_float(&s, value, precision, exponent, single);
    return s.used;
}

struct anti_text anti_rt_builder_text(const struct anti_builder *b)
{
    struct anti_text text;

    text.ptr = b->room == NULL ? (const unsigned char *)"" : b->room;
    text.len = b->length;
    return text;
}

void anti_rt_builder_clear(struct anti_builder *b)
{
    b->length = 0;
    if (b->room != NULL) {
        b->room[0] = 0;
    }
}

/* DESIGN: a float is read from its text by exact arithmetic on its
   digits as well, and never by strtod. Halving and doubling the decimal
   bring its value into [1/2, 1) and count the powers of two. Doubling it by
   the bits of the mantissa then leaves the mantissa as the whole part.
   The digits after the point round it, a tie to the even value. The
   width is a parameter, so an f32 rounds once, from the text, and never
   twice through an f64. Each step is exact except for digits
   past EXACT_DIGITS, which are dropped and remembered. A half-way point
   between two doubles has at most 769 digits. Every value on the way
   therefore stays at or above the image of each such point below the
   value read. A drop never moves a value across one, and a remembered
   drop turns a tie into a value above it. */

/* The bits that one halving or doubling moves at most, so that a digit
   and the carry above it fit in 64 bits. */
#define SHIFT_LIMIT 27

static void trim(struct decimal *v)
{
    while (v->count > 0 && v->d[v->count - 1] == '0') {
        v->count--;
    }
}

/* v times 2^k, for k up to SHIFT_LIMIT. The lowest digits past
   EXACT_DIGITS are dropped. */
static void double_by(struct decimal *v, int k, bool *dropped)
{
    char out[EXACT_DIGITS + 10];
    int64_t n = (int64_t)sizeof out;
    int64_t count;
    uint64_t carry = 0;
    int64_t i;

    for (i = v->count - 1; i >= 0; i--) {
        uint64_t x = ((uint64_t)(v->d[i] - '0') << k) + carry;
        out[--n] = (char)('0' + x % 10);
        carry = x / 10;
    }
    for (; carry != 0; carry /= 10) {
        out[--n] = (char)('0' + carry % 10);
    }
    count = (int64_t)sizeof out - n;
    v->point += count - v->count;
    for (i = EXACT_DIGITS; i < count; i++) {
        if (out[n + i] != '0') {
            *dropped = true;
        }
    }
    if (count > EXACT_DIGITS) {
        count = EXACT_DIGITS;
    }
    memcpy(v->d, out + n, (size_t)count);
    v->count = count;
    trim(v);
}

/* v divided by 2^k, for k up to SHIFT_LIMIT, by long division from the
   first digit. The digits past EXACT_DIGITS are dropped. */
static void halve_by(struct decimal *v, int k, bool *dropped)
{
    uint64_t mask = ((uint64_t)1 << k) - 1;
    uint64_t r = 0;
    int64_t read = 0;
    int64_t write = 0;

    if (v->count == 0) {
        return;
    }
    /* Read until the first digit of the quotient is not 0. Past the last
       digit the dividend goes on in zeros. */
    while ((r >> k) == 0) {
        r = r * 10 + (read < v->count ? (uint64_t)(v->d[read] - '0') : 0);
        read++;
    }
    v->point -= read - 1;
    for (; read < v->count; read++) {
        v->d[write++] = (char)('0' + (r >> k));
        r = (r & mask) * 10 + (uint64_t)(v->d[read] - '0');
    }
    for (; r != 0; r = (r & mask) * 10) {
        if (write < EXACT_DIGITS) {
            v->d[write++] = (char)('0' + (r >> k));
        } else if ((r >> k) != 0) {
            *dropped = true;
        }
    }
    v->count = write;
    trim(v);
}

/* The whole part of v, below 2^63, rounded by the digits after its
   point. A tie goes to the even value unless digits were dropped, which
   put the value above the tie. */
static uint64_t rounded_whole(const struct decimal *v, bool dropped)
{
    uint64_t n = 0;
    int64_t i;
    bool up;

    for (i = 0; i < v->point; i++) {
        n = n * 10 + (uint64_t)(digit_at(v, i) - '0');
    }
    if (v->point < 0 || v->point >= v->count) {
        return n;
    }
    if (v->d[v->point] == '5' && v->point + 1 == v->count) {
        up = dropped || n % 2 == 1;
    } else {
        up = v->d[v->point] >= '5';
    }
    return up ? n + 1 : n;
}

/* Read the digits, the point and the exponent of bytes from i on into
   v, which keeps the first EXACT_DIGITS significant digits. dropped says
   whether a digit past them is not zero. Returns false unless the text
   is a number to its end. */
static bool read_decimal(const unsigned char *bytes, int64_t length,
                         int64_t i, struct decimal *v, bool *dropped)
{
    bool digits = false;
    bool after_point = false;
    int64_t scale = 0;

    v->count = 0;
    v->point = 0;
    for (; i < length; i++) {
        unsigned char c = bytes[i];
        if (c == '.' && !after_point) {
            after_point = true;
            continue;
        }
        if (c < '0' || c > '9') {
            break;
        }
        digits = true;
        if (c == '0' && v->count == 0) {
            v->point -= after_point ? 1 : 0;
            continue;
        }
        v->point += after_point ? 0 : 1;
        if (v->count < EXACT_DIGITS) {
            v->d[v->count++] = (char)c;
        } else if (c != '0') {
            *dropped = true;
        }
    }
    if (!digits) {
        return false;
    }
    if (i < length && (bytes[i] == 'e' || bytes[i] == 'E')) {
        bool minus = false;
        bool any = false;
        i++;
        if (i < length && (bytes[i] == '+' || bytes[i] == '-')) {
            minus = bytes[i] == '-';
            i++;
        }
        for (; i < length && bytes[i] >= '0' && bytes[i] <= '9'; i++) {
            any = true;
            /* Past 100000 the value is zero or infinite whatever
               follows. */
            if (scale < 100000) {
                scale = scale * 10 + (bytes[i] - '0');
            }
        }
        if (!any) {
            return false;
        }
        v->point += minus ? -scale : scale;
    }
    return i == length;
}

int anti_rt_read_float(const unsigned char *bytes, int64_t length,
                       int mantissa, int exponent, uint64_t *bits)
{
    /* Entry n is the largest power of 2 below 10^n. It is the most that
       one step moves a value with n digits before its point. */
    static const int below_ten[] = {1, 3, 6, 9, 13, 16, 19, 23, 26};
    int bias = (1 << (exponent - 1)) - 1;
    uint64_t sign = 0;
    uint64_t infinite;
    uint64_t whole;
    struct decimal v;
    bool dropped = false;
    int64_t power = 0;
    int64_t i = 0;

    infinite = (((uint64_t)1 << exponent) - 1) << mantissa;
    if (i < length && (bytes[i] == '+' || bytes[i] == '-')) {
        if (bytes[i] == '-') {
            sign = (uint64_t)1 << (mantissa + exponent);
        }
        i++;
    }
    if (!read_decimal(bytes, length, i, &v, &dropped)) {
        return 0;
    }
    trim(&v);
    /* Below 10^-330 every width rounds to zero, and from 10^310 on each
       one is infinite. */
    if (v.count == 0 || v.point < -330) {
        *bits = sign;
        return 1;
    }
    if (v.point > 310) {
        *bits = sign | infinite;
        return 1;
    }
    while (v.point > 0) {
        int k = v.point < 9 ? below_ten[v.point] : SHIFT_LIMIT;
        halve_by(&v, k, &dropped);
        power += k;
    }
    while (v.point < 0 || (v.point == 0 && v.d[0] < '5')) {
        int k = -v.point < 9 ? below_ten[-v.point] : SHIFT_LIMIT;
        double_by(&v, k, &dropped);
        power -= k;
    }
    /* v lies in [1/2, 1), so the first bit of the value is worth
       2^(power - 1). Below the smallest normal exponent the value is
       halved until it stands at that exponent with a first bit of 0. */
    power--;
    if (power < 1 - bias) {
        int64_t n;
        for (n = 1 - bias - power; n > 0; n -= SHIFT_LIMIT) {
            halve_by(&v, n < SHIFT_LIMIT ? (int)n : SHIFT_LIMIT, &dropped);
        }
        power = 1 - bias;
    }
    if (power > bias) {
        *bits = sign | infinite;
        return 1;
    }
    for (i = mantissa + 1; i > 0; i -= SHIFT_LIMIT) {
        double_by(&v, i < SHIFT_LIMIT ? (int)i : SHIFT_LIMIT, &dropped);
    }
    whole = rounded_whole(&v, dropped);
    /* Rounding up can carry into a new first bit. */
    if (whole == (uint64_t)2 << mantissa) {
        whole >>= 1;
        power++;
        if (power > bias) {
            *bits = sign | infinite;
            return 1;
        }
    }
    /* Without its first bit the value is subnormal, and the exponent
       field is 0. */
    if ((whole & ((uint64_t)1 << mantissa)) == 0) {
        *bits = sign | whole;
    } else {
        *bits = sign | ((uint64_t)(power + bias) << mantissa) |
                (whole & (((uint64_t)1 << mantissa) - 1));
    }
    return 1;
}
