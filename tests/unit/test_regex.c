/* The compile of a pattern of src/rt/regex.c on every prefix of one
   pattern, the words of a refusal in a buffer shorter than them, the pieces
   of a template, the walks of src/rt/patterns.c to the end of a text, and the
   look of src/antic/pattern.c for a doubtful verb. Each prefix and each text
   is a heap copy without a NUL, so AddressSanitizer reports a read past its
   end. */

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "../binary_stdio.h"
#include "check.h"
#include "alloc.h"
#include "fail.h"
#include "pattern.h"
#include "regex.h"

/* The 8-bit library, linked statically, as src/native/ builds it. */
#define PCRE2_CODE_UNIT_WIDTH 8
#define PCRE2_STATIC
#include <pcre2.h>

/* The trap of src/rt/trap.c, without its frames. */
void anti_rt_trap(const char *format, ...)
{
    va_list rest;

    va_start(rest, format);
    fputs("trap: ", stderr);
    vfprintf(stderr, format, rest);
    fputc('\n', stderr);
    va_end(rest);
    abort();
}

/* A pattern with a group name, `\Q...\E`, a class, escapes, a comment
   and a character outside ASCII. Cut anywhere, it holds a class without
   its `]`, a `\` at the end and a UTF-8 sequence cut off. */
static const char every_construct[] =
    "(?<n>a)\\Q\xC3\xA9.\\E[a\xC3\xA9\\d[:alpha:]\\x41]\\x{42}(?#note)x";

/* Compile the first length bytes of text, and check that a refusal names
   a byte inside them. Returns whether it compiled. */
static int compiles(const char *text, size_t length)
{
    unsigned char *bytes = alloc_zeroed(length > 0 ? length : 1, 1);
    int32_t code = 0;
    int64_t offset = -1;
    void *compiled;

    memcpy(bytes, text, length);
    compiled = anti_rt_regex_compile(bytes, (int64_t)length, &code, &offset);
    if (compiled == NULL) {
        CHECK(code != 0);
        CHECK(offset >= 0 && offset <= (int64_t)length);
    }
    anti_rt_regex_free(compiled);
    free(bytes);
    return compiled != NULL;
}

/* The speed-ups that the compile of a pattern turns off: PCRE2's line start
   for a `.*` and its study of the first byte and the shortest match. */
static uint32_t turned_off(const char *text)
{
    int32_t code = 0;
    int64_t offset = 0;
    uint32_t options = 0;
    void *compiled = anti_rt_regex_compile((const unsigned char *)text,
                                           (int64_t)strlen(text), &code,
                                           &offset);

    CHECK(compiled != NULL);
    CHECK(pcre2_pattern_info(compiled, PCRE2_INFO_ARGOPTIONS, &options) == 0);
    anti_rt_regex_free(compiled);
    return options & (PCRE2_NO_DOTSTAR_ANCHOR | PCRE2_NO_START_OPTIMIZE);
}

/* A blank and a `#` are text without the flag `x`, so an ordinary pattern
   keeps both speed-ups. With the flag they may stand before a `+` or a `?`. */
static void speed_ups_kept(void)
{
    static const char *const KEPT[] = {
        ".* +x", ".*\\w+ +x", "(\\d)\\1 *x", ".* +(\\d+)$", ".*#+x", ".*\\d+#x",
        ".*(\\d+ )?[*+/-]\\d", ".*(\\d+\\.)?\\d+ [*+]", ".*(\\d+ )+\\w++q",
        ".*(a)*b++", ".*(a){2,}[?+]", "(?x).*(a) + b++", "(?x).*(a) {2} b",
        ".*(\\d+)\\Q.\\E\\d", ".*\\Q(a)\\E\\d+", ".*(\\d+ )?\\Q*\\E\\d",
        ".*(\\d+)(?#c)z", ".*(a)*(?#c)b++", ".*\\w++ \\d", ".*[0-9]++x", ".*(\\d{0,})z", ".*(a){ 0 , }z", ".*(a){00,}z",
        ".*(a){,}z", ".*ab++(c)z", "(a)\\1 ?x", "(?i).* +x", "(?<x>.*) +y", "(?P<x>.*) +(?P=x)y",
    };
    static const char *const LINE[] = {
        "(?x)(?:.*?)+ +x", "(?xx)(?:.*?)+ +x", "(?i-m:(?x-s:(?:.*?)+ +x))",
        "(?^x)(?:.*?)+ +x", "(?x)(?:.*?)+#c\n+x", "(?:.*?)+(?#c)+x",
        "(?:.*?)+\\E+x", "(?:.*?)+\\Q\\E+x", "(?:.*?)++b", "(?:.*?){1,}+b",
        "(?:.*?)?+b", "(?:.*?)*+b", "(?:.*?){2}+b", "(?:.*?){ 0 , }+b",
        "(?x)(?:.*?) { 1 , 3 } +b", "(?:.*?)(?#c)++b", "(?:.*?)\\E++b",
        "(?:.*?){2}(?#c)+b", "(?x)(?:.*?) #c\n+ +b", "(?x)(?:.*?)+\xC2\x85+b",
        "(?:(a)|.*?(?#c))++b", "(?x)(a|.*)#c\n{0}b",
        "(?:a|.*){0,0}b", "(?:a|.*){,0}b", "(?:a|.*)\\E{ 0 }b", "(?x)(a|.*) {0}b",
    };
    static const char *const STUDY[] = {
        "(?x)(a|\\1 ?)x", "(?ix:(a|\\1 #c\n?)x)", "(a|\\1(?#c)?)x",
        "(a|\\1\\E?)x",
    };
    size_t i;

    for (i = 0; i < sizeof KEPT / sizeof KEPT[0]; i++) {
        CHECK(turned_off(KEPT[i]) == 0);
    }
    for (i = 0; i < sizeof LINE / sizeof LINE[0]; i++) {
        CHECK((turned_off(LINE[i]) & PCRE2_NO_DOTSTAR_ANCHOR) != 0);
    }
    for (i = 0; i < sizeof STUDY / sizeof STUDY[0]; i++) {
        CHECK((turned_off(STUDY[i]) & PCRE2_NO_START_OPTIMIZE) != 0);
    }
}

static void every_prefix(void)
{
    size_t length = strlen(every_construct);
    size_t cut;

    CHECK(compiles(every_construct, length) == 1);
    for (cut = 0; cut < length; cut++) {
        (void)compiles(every_construct, cut);
    }
    CHECK(compiles("", 0) == 1);
    CHECK(compiles("a\\", 2) == 0);
    CHECK(compiles("\xC3", 1) == 0);
}

/* The words of a refusal of `ab(c`, of an unknown escape, and both cut to
   the room they are given and ended by a NUL. No room takes no byte. */
static void refusals(void)
{
    static const char open[] =
        "the pattern misses a closing parenthesis at byte 4";
    unsigned char out[ANTI_RT_REGEX_REFUSAL_ROOM];
    int32_t code = 0;
    int64_t offset = 0;

    CHECK(anti_rt_regex_compile((const unsigned char *)"ab(c", 4, &code,
                                &offset) == NULL);
    CHECK(anti_rt_regex_refusal_into(code, offset, out, sizeof out) ==
          (int64_t)strlen(open));
    CHECK_STR((const char *)out, open);
    CHECK(anti_rt_regex_refusal_into(code, offset, out, 8) == 7);
    CHECK_STR((const char *)out, "the pat");
    CHECK(anti_rt_regex_refusal_into(code, -1, out, sizeof out) == 40);
    CHECK_STR((const char *)out, "the pattern misses a closing parenthesis");
    out[0] = 'x';
    CHECK(anti_rt_regex_refusal_into(code, offset, out, 0) == 0);
    anti_rt_regex_message_into(code, out, 0);
    CHECK(out[0] == 'x');
    CHECK(anti_rt_regex_compile((const unsigned char *)"x{2,1}", 6, &code,
                                &offset) == NULL);
    CHECK(anti_rt_regex_refusal_into(code, offset, out, 18) == 17);
    CHECK_STR((const char *)out, "malformed pattern");
}

/* The kind of the first piece of a template, and the offset after it. */
static enum anti_rt_piece_kind first_piece(const char *text, int64_t *after)
{
    struct anti_rt_piece piece;
    int64_t offset = 0;

    memset(&piece, 0, sizeof piece);
    CHECK(anti_rt_regex_piece((const unsigned char *)text,
                              (int64_t)strlen(text), &offset, &piece) == 1);
    *after = offset;
    return piece.kind;
}

/* `${` takes a name of letters, `_` and digits, and a number, each closed
   by `}`. Any other `${` is a `$` written as it stands. */
static void template_names(void)
{
    int64_t after = 0;

    CHECK(first_piece("${A}", &after) == ANTI_RT_PIECE_NAME && after == 4);
    CHECK(first_piece("${_a1}", &after) == ANTI_RT_PIECE_NAME && after == 6);
    CHECK(first_piece("${ab", &after) == ANTI_RT_PIECE_TEXT && after == 1);
    CHECK(first_piece("${ab-}", &after) == ANTI_RT_PIECE_TEXT && after == 1);
    CHECK(first_piece("${12", &after) == ANTI_RT_PIECE_TEXT && after == 1);
    CHECK(first_piece("${12x}", &after) == ANTI_RT_PIECE_TEXT && after == 1);
    CHECK(first_piece("${", &after) == ANTI_RT_PIECE_TEXT && after == 1);
    CHECK(first_piece("${-}", &after) == ANTI_RT_PIECE_TEXT && after == 1);
    CHECK(first_piece("${~}", &after) == ANTI_RT_PIECE_TEXT && after == 1);
}

/* The matches of `x*` in the length bytes of text, which stand in a block of
   that size, or at no address for no bytes. */
static int walked(const char *text, size_t length)
{
    static const unsigned char pattern[] = "x*";
    unsigned char *bytes = length > 0 ? alloc_zeroed(length, 1) : NULL;
    struct anti_matches walk = {0};
    struct anti_match m;
    int32_t code = 0;
    int64_t offset = 0;
    int count = 0;
    void *made = anti_rt_regex_make(pattern, 2, &code, &offset);

    if (length > 0) {
        memcpy(bytes, text, length);
    }
    walk.pattern = made;
    walk.subject.ptr = bytes;
    walk.subject.len = (int64_t)length;
    while (anti_rt_regex_next(&walk, &m)) {
        CHECK(m.start <= m.end && m.end <= (int64_t)length);
        count++;
    }
    anti_rt_regex_delete(made);
    free(bytes);
    return count;
}

/* An empty match at the end of the text is the last, and the step after it
   reads no byte behind the text. */
static void walks_to_the_end(void)
{
    CHECK(walked("", 0) == 1);
    CHECK(walked("a", 1) == 2);
    CHECK(walked("ax", 2) == 3);
    CHECK(walked("a\r", 2) == 3);
    CHECK(walked("\xC3\xA9", 2) == 2);
    CHECK(walked("a\xC3", 2) == 3);
    CHECK(walked("a\xF0\x9F", 3) == 3);
    CHECK(walked("\x80", 1) == 1);
}

/* Whether the length bytes of text hold a doubtful verb. */
static bool doubtful(const char *text, size_t length)
{
    struct pattern_verb found;
    char *bytes = alloc_zeroed(length > 0 ? length : 1, 1);
    bool result;

    memcpy(bytes, text, length);
    result = pattern_doubtful_verb(bytes, length, &found);
    free(bytes);
    return result;
}

/* PCRE2 gives the item at the end of a pattern after `(?)` a length past it. */
static void doubtful_verbs_at_the_end(void)
{
    CHECK(!doubtful("", 0));
    CHECK(!doubtful("(*THEN)a(?)", 11));
    CHECK(!doubtful("(*THEN)a(?-i)", 13));
    CHECK(doubtful("(?=a)(*THEN)", 12));
}

void test_regex(void)
{
    every_prefix();
    speed_ups_kept();
    refusals();
    template_names();
    walks_to_the_end();
    doubtful_verbs_at_the_end();
}
