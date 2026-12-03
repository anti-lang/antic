/* The reader of a pattern literal of src/antic/pattern.c: the fewest bytes
   a match or a group can take, which the fit rule of `patch` reads. */

#include <stdint.h>
#include <string.h>

#include "../binary_stdio.h"
#include "check.h"
#include "pattern.h"

static int64_t least_of(const char *pattern, int64_t group)
{
    return pattern_least_bytes(pattern, strlen(pattern), group);
}

/* The count of a sequence stays at the cap of 2^30 however many of its
   parts reach the cap. Two parts at the cap summed to 2^31 in a `long`,
   which overflows where a `long` is 32 bits, as on both Windows targets,
   by S303 of docs/audit/summary.md. PCRE2 refuses these patterns as too
   large, and the reader reads any pattern. */
static void least_cap(void)
{
    const int64_t cap = INT64_C(1) << 30;

    CHECK(least_of("(?:a{65535}){65535}", 0) == cap);
    CHECK(least_of("(?:a{65535}){65535}(?:b{65535}){65535}", 0) == cap);
    CHECK(least_of("((?:a{65535}){65535})((?:b{65535}){65535})c", 0) ==
          cap);
    CHECK(least_of("((?:a{65535}){65535})((?:b{65535}){65535})c", 2) ==
          cap);
    CHECK(least_of("(?:(?:a{65535}){65535}){65535}", 0) == cap);
}

/* Counts below the cap add as they are written. */
static void least_counts(void)
{
    CHECK(least_of("a{3}b", 0) == 4);
    CHECK(least_of("(a|bc)d{2,5}", 0) == 3);
    CHECK(least_of("(a|bc)d{2,5}", 1) == 1);
    CHECK(least_of("x*y?", 0) == 0);
    CHECK(least_of("(?:ab){65535}", 0) == 131070);
}

/* A pattern and the fewest characters of its whole match. */
struct least_case {
    const char *pattern;
    int64_t count;
};

/* The forms of PCRE2 that the reader takes apart: blanks and comments
   under `(?x)`, flags, verbs, references, escapes, classes, quoted runs,
   groups, callouts, conditions and repeats. A form that the reader cannot
   follow counts as empty, and a branch reset, `(?n)`, `\K` and
   `(*ACCEPT)` give no count at all. */
static void least_of_each_form(void)
{
    static const struct least_case cases[] = {
        {"(?x)(\\d+\t\\.)", 2},
        {"(?x)a b#c\nd", 3},
        {"(?s)(a+)b", 2},
        {"(?i)ab(?^)c", 3},
        {"(?i-x:ab)c", 3},
        {"(*asr:(a+)b)", 2},
        {"(*atomic:ab)c", 3},
        {"(*COMMIT:a)(b+)c", 2},
        {"(*pla:ab)c", 1},
        {"(*ACCEPT)ab", 0},
        {"(?|(ab)|(cd))e", 0},
        {"(?n)(a)b", 0},
        {"\\Kab", 0},
        {"(\\g+1a|b)(c)", 2},
        {"(a)\\1\\k<x>\\g{1}\\k'x'", 1},
        {"(?<n>ab)(?'m'c)(?P<q>d)(?P>q)", 4},
        {"(?R)?(?1)(?&n)a", 1},
        {"(a+\\x4)", 2},
        {"\\x{41}\\x41\\o{101}\\cA", 4},
        {"\\C\\N\\R\\X\\P{L}\\pL", 6},
        {"^a$\\bb\\B\\A\\Z\\z\\G", 2},
        {"\xc3\xa9[\xc3\xa9-z]", 2},
        {"[[:\\\\x]a", 2},
        {"[[:alpha:]-z]b", 2},
        {"[[a]b", 2},
        {"[]a]b", 2},
        {"[^]x]b", 2},
        {"[a-]b", 2},
        {"[\\d-z]b", 2},
        {"[\\Q\\a]\\E-z]b", 2},
        {"(?[[a-z]-[b]])c", 2},
        {"\\Qab\\Ec", 3},
        {"\\Qxa\\E{3}", 4},
        {"a\\Eb", 2},
        {"(|a)b", 1},
        {"a|bc|def", 1},
        {"a(?:)b", 2},
        {"(?=a+)ab", 2},
        {"c(?*[b:]d)", 1},
        {"c(?<*[b:]d)", 1},
        {"c(?=(b))(*scs:(1)b)", 1},
        {"c(?=(b))(*scan_substring:(1)b)", 1},
        {"a(?(?=b)(?R(1))c)(d)?", 1},
        {"(?!a)(?<=b)(?<!c)d", 1},
        {"(?(1)ab|c)d", 2},
        {"(?(1)ab)d", 1},
        {"(?#x)a(?C1)b(?C`)`)c", 3},
        {"(a+){3}", 3},
        {"(a+)++b*?", 1},
        {"a{ 2 , 3 }b{,4}c{,}", 6},
        {"a{x}", 4},
        {"a(?#c)?", 0},
        {"a\\E?", 0},
        {"a\\Q\\E?", 0},
        {"(?x)a (?#c) #d\n{0,2}", 0},
        {"a(?#c)b\\Q\\Ec", 3},
        {"a+(?#c)?", 1},
        {"(?x)a+ ?", 1},
        {"(b+\\E?c)", 2},
    };
    size_t i;

    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        CHECK(least_of(cases[i].pattern, 0) == cases[i].count);
    }
}

/* PCRE2 reads two octal digits after `\0`, so `\0777` is `?` and then
   `7`. The reader took a third digit and read one character outside
   ASCII, a gap of the readers under rule 14 in docs/audit/front-end.md. */
static void octal_escapes(void)
{
    CHECK(least_of("\\0777", 0) == 2);
}

/* `[:` opens a POSIX class only where `:]` follows before any `]`, as
   PCRE2 reads it. Otherwise `[` and `:` are characters of the class, so
   the class of `[[:a]b` ends at its first `]`. The scan skips `\]` and
   `\\` as one and reads any other escape a byte at a time, so the class
   of `[[:x\d]b` ends at its `]` too. */
static void posix_class_ends(void)
{
    CHECK(least_of("[[:a]b", 0) == 2);
    CHECK(least_of("[[:alpha:]]b", 0) == 2);
    CHECK(least_of("[[:x\\d]b", 0) == 2);
}

void test_pattern(void)
{
    least_cap();
    least_counts();
    least_of_each_form();
    octal_escapes();
    posix_class_ends();
}
