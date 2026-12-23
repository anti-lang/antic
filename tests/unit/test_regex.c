/* The compile of a pattern of src/rt/regex.c on every prefix of one
   pattern, the words of a refusal in a buffer shorter than them, and the
   pieces of a template. Each prefix is a heap copy without a NUL, so
   AddressSanitizer reports a read past its end. */

#include <stdlib.h>
#include <string.h>

#include "../binary_stdio.h"
#include "check.h"
#include "alloc.h"
#include "regex.h"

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

void test_regex(void)
{
    every_prefix();
    refusals();
    template_names();
}
