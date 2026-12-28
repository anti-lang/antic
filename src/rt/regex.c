/* The compile of a pattern with PCRE2, the words of a refusal and the
   pieces of a template. */

#include "regex.h"
#include "std.h"

#include <stdio.h>
#include <string.h>

/* The 8-bit library, linked statically, as src/native/ builds it. */
#define PCRE2_CODE_UNIT_WIDTH 8
#define PCRE2_STATIC
#include <pcre2.h>

/* DESIGN: a pattern of text compiles in UTF mode and without PCRE2_UCP, so
   `\d`, `\w` and `\s` mean their ASCII sets, as "Regular expressions" in
   docs/anti-language-additions.md asks. A pattern that starts with
   `(*UCP)` gives the three their Unicode meaning, which PCRE2 reads
   itself. The flags `i`, `m`, `s` and `x` are PCRE2's inline flags, so no
   option of the compile stands for one. `\C` matches one byte, so its match
   would cut a character and be no `str`, and the compile refuses it. */
#define TEXT_OPTIONS (PCRE2_UTF | PCRE2_NEVER_BACKSLASH_C)

/* DESIGN: memory that runs out while a pattern compiles stops the run
   through anti_rt_out_of_memory, by decision 4 of "Decisions of
   2026-10-11" in docs/decisions.md, so it never reads as a pattern that
   does not compile. That holds for the memory of PCRE2 as well, which
   reports PCRE2_ERROR_HEAP_FAILED. The runtime defines the function in
   mem.c, and antic and anti in src/antic/rt_memory.c. T139 of
   docs/audit/tests-findings.md. */

/* Stop the run when PCRE2 found no memory for the compile of the length
   bytes of a pattern, error. The message names those bytes, the one size
   the compile knows. */
static void compile_failed(int error, int64_t length)
{
    if (error == PCRE2_ERROR_HEAP_FAILED) {
        anti_rt_out_of_memory(length);
    }
}

/* DESIGN: a pattern whose newline is `(*ANY)` or `(*ANYCRLF)` is refused, by
   R-1 of docs/v2-spec.md. PCRE2 10.48 read outside a text with bad UTF-8 for
   them. 10.50 looks at no byte before the place where the search of such a text
   starts, so a `(?m)^` misses the start of a line there, its issue 1209. The
   other newlines are compared byte by byte inside the text, and neither fault
   shows with them. PCRE2 says which newline the pattern has, so the same letters
   in the middle of a pattern are text. The settings stand at its start, so the
   first of that name is the setting.
   Gives the number of the refusal, or 0. */
static int32_t refused_newline(const pcre2_code *compiled,
                               const unsigned char *bytes, int64_t *offset)
{
    const char *setting;
    uint32_t newline = 0;
    int64_t at = 0;

    (void)pcre2_pattern_info(compiled, PCRE2_INFO_NEWLINE, &newline);
    if (newline != PCRE2_NEWLINE_ANY && newline != PCRE2_NEWLINE_ANYCRLF) {
        return 0;
    }
    setting = newline == PCRE2_NEWLINE_ANY ? "(*ANY)" : "(*ANYCRLF)";
    while (memcmp(bytes + at, setting, strlen(setting)) != 0) {
        at++;
    }
    *offset = at;
    return newline == PCRE2_NEWLINE_ANY ? ANTI_RT_REGEX_ANY
                                        : ANTI_RT_REGEX_ANYCRLF;
}

/* Whether the pattern holds the text part. */
static int holds(const unsigned char *bytes, int64_t length, const char *part)
{
    size_t n = strlen(part);
    size_t i;

    for (i = 0; i + n <= (size_t)length; i++) {
        if (memcmp(bytes + i, part, n) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Whether the pattern may switch the flag `x` on, as `(?x)`, `(?^xx)` or
   `(?i-m:` with an `x` among the letters. A `(?-x)` counts as well. */
static int may_be_extended(const unsigned char *bytes, int64_t length)
{
    int64_t i;

    for (i = 0; i + 1 < length; i++) {
        int64_t at = i + 2;

        if (bytes[i] != '(' || bytes[i + 1] != '?') {
            continue;
        }
        while (at < length &&
               (bytes[at] == '^' || bytes[at] == '-' ||
                (bytes[at] >= 'a' && bytes[at] <= 'z') ||
                (bytes[at] >= 'A' && bytes[at] <= 'Z'))) {
            if (bytes[at] == 'x') {
                return 1;
            }
            at++;
        }
    }
    return 0;
}

/* Whether the word stands in the pattern at the place at. */
static int stands_at(const unsigned char *bytes, int64_t length, int64_t at,
                     const char *word)
{
    size_t size = strlen(word);

    return (uint64_t)(length - at) >= size &&
           memcmp(bytes + at, word, size) == 0;
}

/* The place of the first byte at or after at that PCRE2 does not leave out
   before it looks for a repeat or its `+`. parse_regex leaves out a comment
   `(?#c)`, which ends at the first `)`, an `\E` alone and an empty `\Q\E`. With
   the flag `x` on, extended, it leaves out blanks as well. A `\Q` before
   anything else starts text, and no sign stands there. */
static int64_t past_nothing(const unsigned char *bytes, int64_t length,
                            int64_t at, int extended)
{
    while (at < length) {
        if (extended &&
            (bytes[at] == ' ' || (bytes[at] >= '\t' && bytes[at] <= '\r'))) {
            at++;
        } else if (stands_at(bytes, length, at, "\\E")) {
            at += 2;
        } else if (stands_at(bytes, length, at, "\\Q\\E")) {
            at += 4;
        } else if (stands_at(bytes, length, at, "(?#")) {
            const unsigned char *end =
                memchr(bytes + at, ')', (size_t)(length - at));

            if (end == NULL) {
                return length;
            }
            at = end + 1 - bytes;
        } else {
            break;
        }
    }
    return at;
}

/* Whether one of the letters signs may stand at the place at, behind what
   past_nothing leaves out. With the flag `x` on, extended, a `#` or a blank
   outside ASCII counts as a sign, since one may stand behind it. The setting of
   the line ends says where a comment after `#` ends. Without the flag each of
   these is text. */
static int sign_follows(const unsigned char *bytes, int64_t length, int64_t at,
                        const char *signs, int extended)
{
    unsigned char next;

    at = past_nothing(bytes, length, at, extended);
    if (at == length || bytes[at] == '\0') {
        return 0;
    }
    next = at + 1 < length ? bytes[at + 1] : '\0';
    if (extended && (bytes[at] == '#' || (bytes[at] == 0xc2 && next == 0x85) ||
                     (bytes[at] == 0xe2 && next == 0x80))) {
        return 1;
    }
    return strchr(signs, bytes[at]) != NULL;
}

/* Whether a `+` may follow a `?` or a `}`, the last letters of a repeat, which
   makes it possessive. */
static int repeats_possessively(const unsigned char *bytes, int64_t length)
{
    int extended = may_be_extended(bytes, length);
    int64_t i;

    for (i = 0; i < length; i++) {
        if ((bytes[i] == '?' || bytes[i] == '}') &&
            sign_follows(bytes, length, i + 1, "+", extended)) {
            return 1;
        }
    }
    return 0;
}

/* Whether the pattern may hold a repeat of zero times, as `{0}`, `{,0}` or
   `{ 0, 0 }`. The `{0}` of a `\x{0}` counts as one. A `{0,}` does not, since
   PCRE2 compiles it with the numbers of a `*` and only a maximum of zero puts
   an OP_SKIPZERO before a group. */
static int repeats_zero_times(const unsigned char *bytes, int64_t length)
{
    int64_t i;

    for (i = 0; i < length; i++) {
        int zero = 0; /* the last number so far is zero */

        if (bytes[i] != '{') {
            continue;
        }
        while (i + 1 < length &&
               (bytes[i + 1] == '0' || bytes[i + 1] == ',' ||
                bytes[i + 1] == ' ' || bytes[i + 1] == '\t')) {
            i++;
            zero = bytes[i] == '0' || (zero && bytes[i] != ',');
        }
        if (zero && i + 1 < length && bytes[i + 1] == '}') {
            return 1;
        }
    }
    return 0;
}

/* Whether a group may repeat zero times or possessively. The repeat of a group
   stands right behind its `)`, and the `+` of a possessive one right behind the
   repeat, with nothing between but what past_nothing leaves out. A `)` in a
   class or in quoted text is none of a group and costs time at most. */
static int group_is_lost(const unsigned char *bytes, int64_t length)
{
    int extended = may_be_extended(bytes, length);
    int64_t i;

    for (i = 0; i < length; i++) {
        int64_t at = i + 1;

        if (bytes[i] != ')') {
            continue;
        }
        at = past_nothing(bytes, length, at, extended);
        if (sign_follows(bytes, length, at, "", extended)) {
            return 1;
        }
        if (at < length && bytes[at] == '{') {
            const unsigned char *end =
                memchr(bytes + at, '}', (size_t)(length - at));

            if (end == NULL) {
                continue;
            }
            if (repeats_zero_times(bytes + at, end + 1 - (bytes + at))) {
                return 1;
            }
            at = end - bytes;
        } else if (at == length || (bytes[at] != '?' && bytes[at] != '*' &&
                                    bytes[at] != '+')) {
            continue;
        }
        if (sign_follows(bytes, length, at + 1, "+", extended)) {
            return 1;
        }
    }
    return 0;
}

/* Whether the condition of a `(?(` may be a lookaround. The other conditions
   start with a letter, a digit, a sign or the quote of a name. */
static int asks_lookaround(const unsigned char *bytes, int64_t length)
{
    int64_t i;

    for (i = 0; i + 3 < length; i++) {
        if (memcmp(bytes + i, "(?(", 3) == 0 &&
            (bytes[i + 3] == '?' || bytes[i + 3] == '*')) {
            return 1;
        }
    }
    return 0;
}

/* Whether a back reference may repeat zero times, as `\1?` or `\k<n>*`. */
static int reference_may_be_empty(const unsigned char *bytes, int64_t length)
{
    int extended = may_be_extended(bytes, length);
    int64_t i;

    for (i = 0; i + 1 < length; i++) {
        int64_t at = i + 2;

        if (bytes[i] == '\\' && bytes[i + 1] >= '1' && bytes[i + 1] <= '9') {
            while (at < length && bytes[at] >= '0' && bytes[at] <= '9') {
                at++;
            }
        } else if (bytes[i] == '\\' &&
                   (bytes[i + 1] == 'k' || bytes[i + 1] == 'g')) {
            /* The name or the number ends at a bracket, a quote or, without
               one, at its last digit. */
            int bare = at < length && bytes[at] != '{' && bytes[at] != '<' &&
                       bytes[at] != '\'';

            at++;
            while (at < length &&
                   (bare ? bytes[at] >= '0' && bytes[at] <= '9'
                         : bytes[at] != '}' && bytes[at] != '>' &&
                               bytes[at] != '\'')) {
                at++;
            }
            at += !bare;
        } else if (i + 3 < length && memcmp(bytes + i, "(?P=", 4) == 0) {
            while (at < length && bytes[at] != ')') {
                at++;
            }
            at++;
        } else {
            continue;
        }
        if (at < length && sign_follows(bytes, length, at, "?*{", extended)) {
            return 1;
        }
    }
    return 0;
}

/* Whether the pattern holds a `(*` behind the settings at its start. The
   settings `(*CRLF)` and those that this list lacks count as one. */
static int holds_verb(const unsigned char *bytes, int64_t length)
{
    static const char *const SETTINGS[] = {
        "(*UCP)", "(*UTF)", "(*LF)", "(*CR)", "(*NUL)", "(*BSR_ANYCRLF)",
    };
    size_t i = 0;

    while (i < sizeof SETTINGS / sizeof SETTINGS[0]) {
        size_t n = strlen(SETTINGS[i]);

        if (n <= (size_t)length && memcmp(bytes, SETTINGS[i], n) == 0) {
            bytes += n;
            length -= (int64_t)n;
            i = 0;
        } else {
            i++;
        }
    }
    return holds(bytes, length, "(*");
}

/* DESIGN: PCRE2 makes a repeat possessive when it finds that what follows
   cannot start with what the repeat gives back. It finds that wrongly in some
   patterns and loses a match, T1703, T1753 and T1754 of
   docs/audit/tests-findings.md. A pattern with one of these therefore compiles
   without the speed-up:
   - an atomic group, also the one PCRE2 writes for a group with `?+` or
     `{n,m}+`. A repeat before it is compared with the group alone.
   - a scan of a substring, whose groups a later `\2` compares.
   - a script run, `(*sr:.a?)`, which may have to give back its last character.
   - `\R` after `.`, `\h` or `\v` after `\S`, and two properties, which PCRE2
     takes for sets without a common character.
   - `\w` under `(*UCP)`, which takes a mark such as U+0301 or a connector such
     as U+203F. The speed-up counts neither as a letter of a word.
   - the setting `(*NUL)`. The speed-up counts the newlines of the others alone as
     what a `$` may stand before.
   PERF DECISION: not for every pattern. Without the speed-up a walk over a log
   file took 1.0 to 3.4 times as long, `[^ ]+ \d+` 58 ms for 17 and `\w+\s*:` 36
   ms for 17. The check looks for letters, so quoted text and an escaped `\`
   may cost a pattern the speed-up. That changes no match. */
static uint32_t possess_option(const unsigned char *bytes, int64_t length)
{
    static const char *const FORMS[] = {
        "(?>", "(*a", "(*s", "(*NUL", "\\R", "\\p", "\\P",
    };
    int lost = repeats_possessively(bytes, length) ||
               (holds(bytes, length, "\\S") && (holds(bytes, length, "\\h") ||
                                                holds(bytes, length, "\\v"))) ||
               (holds(bytes, length, "(*UCP") && holds(bytes, length, "\\w"));
    size_t i;

    for (i = 0; i < sizeof FORMS / sizeof FORMS[0]; i++) {
        lost = lost || holds(bytes, length, FORMS[i]);
    }
    return lost ? PCRE2_NO_AUTO_POSSESS : 0;
}

/* DESIGN: PCRE2 tries a pattern that starts with `.*` at the start of a line
   alone, or of the text under `(?s)`, since the `.*` reaches every later start
   from there. That loses a match, T1701, T1755 and T1757 of
   docs/audit/tests-findings.md, in some patterns. The speed-up stays for a
   pattern that holds none of these, so that an unknown spelling is slow and
   not wrong:
   - a `(*`, but for the settings of holds_verb. A `(*THEN)` ends a try before
     the `.*` has gone everywhere, a scan of a substring may read the group of
     the `.*`, and with `(*CRLF)` a match may start between the two bytes of a
     line end, before which the `.*` stops.
   - a possessive repeat of a group. The `.*` of `(?:.*?)++` takes no more
     bytes.
   - a group that repeats zero times. PCRE2 skips its first alternative alone
     and takes a `.*` in the second one for the start of the pattern.
     Both stand right behind the `)` of the group, since parse_regex takes a
     repeat for the item before it alone. In 10.50 compile_branch puts
     OP_SKIPZERO before a group and leaves any other item out, so what follows
     one starts the pattern. A possessive item that is no group, as the `\w++`
     of `.*\w++ \d`, holds no `.*`. The one before it still reaches each place
     where the item starts, and from there the match is the same. A possessive
     `.*+` ends at the same place from every start in its line.
   - a condition that is a lookaround. PCRE2 looks at its first branch alone.
   PERF DECISION: the option changes no pattern without a `.*` at the start. One
   with both now tries each place, which takes the square of the length of a
   line without a match: `.*(*THEN)absent` over a log file of lines of 118 bytes
   took 116 ms for 3, and one line of 20,000 bytes 213 ms. */
static uint32_t line_option(const unsigned char *bytes, int64_t length)
{
    return holds_verb(bytes, length) ||
                   group_is_lost(bytes, length) ||
                   asks_lookaround(bytes, length)
               ? PCRE2_NO_DOTSTAR_ANCHOR
               : 0;
}

/* DESIGN: before a search PCRE2 looks for the byte that a match starts with, a
   byte that it holds and its shortest length. It finds these wrongly, T1757 and
   T1759 of docs/audit/tests-findings.md, in a pattern with one of these, which
   therefore compiles without that study:
   - a repeat of zero times and a condition that is a lookaround, as above. The
     `^` of a branch that PCRE2 passes over is then the start of a line.
   - an `(*ACCEPT)`, behind which nothing has to match.
   - a back reference that may be empty. Where it stands in its own group, PCRE2
     leaves the branch out of the shortest length. The check does not look
     where it stands.
   A pattern with a `(*COMMIT)` keeps the study. PCRE2 tries `(*COMMIT)b` over
   `ab` at the `b` first with it, and gives the match that perl gives. Without
   it the first try at the `a` ends the search. */
static uint32_t study_option(const unsigned char *bytes, int64_t length)
{
    return !holds(bytes, length, "(*COMMIT") &&
                   (holds(bytes, length, "(*ACCEPT") ||
                    repeats_zero_times(bytes, length) ||
                    asks_lookaround(bytes, length) ||
                    reference_may_be_empty(bytes, length))
               ? PCRE2_NO_START_OPTIMIZE
               : 0;
}

/* The options of a pattern of text, which both of its forms take. */
static uint32_t options_of(const unsigned char *bytes, int64_t length)
{
    return TEXT_OPTIONS | possess_option(bytes, length) |
           line_option(bytes, length) | study_option(bytes, length);
}

void *anti_rt_regex_compile(const unsigned char *bytes, int64_t length,
                            int32_t *code, int64_t *offset)
{
    int error = 0;
    int32_t refused;
    PCRE2_SIZE at = 0;
    pcre2_code *compiled =
        pcre2_compile(bytes, (PCRE2_SIZE)length, options_of(bytes, length),
                      &error, &at, NULL);

    if (compiled == NULL) {
        compile_failed(error, length);
        *code = (int32_t)error;
        *offset = (int64_t)at;
        return NULL;
    }
    refused = refused_newline(compiled, bytes, offset);
    if (refused != 0) {
        *code = refused;
        pcre2_code_free(compiled);
        return NULL;
    }
    return compiled;
}

void *anti_rt_regex_compile_lenient(const unsigned char *bytes,
                                    int64_t length)
{
    int error = 0;
    PCRE2_SIZE at = 0;
    pcre2_code *compiled = pcre2_compile(
        bytes, (PCRE2_SIZE)length,
        options_of(bytes, length) | PCRE2_MATCH_INVALID_UTF, &error, &at, NULL);

    if (compiled == NULL) {
        compile_failed(error, length);
    }
    return compiled;
}

void anti_rt_regex_free(void *compiled)
{
    pcre2_code_free(compiled);
}

void anti_rt_regex_message_into(int32_t code, unsigned char *out,
                                size_t room)
{
    if (room == 0) {
        return;
    }
    out[0] = '\0';
    /* A message longer than room comes back cut and ended by a NUL, with
       PCRE2_ERROR_NOMEMORY, and a number PCRE2 does not know leaves out
       empty. Both are what the caller shows. */
    (void)pcre2_get_error_message(code, out, room);
}

int64_t anti_rt_regex_refusal_into(int32_t code, int64_t offset,
                                   unsigned char *out, int64_t room)
{
    unsigned char text[ANTI_RT_REGEX_MESSAGE_ROOM];
    char at[32] = "";
    int n;

    if (room <= 0) {
        return 0;
    }
    if (offset >= 0) {
        (void)snprintf(at, sizeof at, " at byte %lld", (long long)offset);
    }
    /* R-1 of docs/v2-spec.md gives this one in words of its own. */
    if (code == PCRE2_ERROR_MISSING_CLOSING_PARENTHESIS) {
        n = snprintf((char *)out, (size_t)room,
                     "the pattern misses a closing parenthesis%s", at);
    } else if (code == ANTI_RT_REGEX_ANY) {
        n = snprintf((char *)out, (size_t)room,
                     "the setting `(*ANY)`%s is not allowed, match a line "
                     "end with `\\R`", at);
    } else if (code == ANTI_RT_REGEX_ANYCRLF) {
        n = snprintf((char *)out, (size_t)room,
                     "the setting `(*ANYCRLF)`%s is not allowed, match a line "
                     "end with `(?:\\r\\n|\\n|\\r)`", at);
    } else {
        anti_rt_regex_message_into(code, text, sizeof text);
        n = snprintf((char *)out, (size_t)room, "malformed pattern: %s%s",
                     (const char *)text, at);
    }
    return n < 0 ? 0 : n < room ? n : room - 1;
}

static int is_digit(unsigned char c)
{
    return c >= '0' && c <= '9';
}

static int is_name_start(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

/* The largest group number a template reads. A larger one names a group
   no pattern has, and stays above every count. */
#define NUMBER_CAP 1000000000

/* The number of the digits from at to end, capped. */
static int64_t digits_value(const unsigned char *bytes, int64_t at,
                            int64_t end)
{
    int64_t value = 0;

    for (; at < end; at++) {
        value = value * 10 + (bytes[at] - '0');
        if (value > NUMBER_CAP) {
            value = NUMBER_CAP;
        }
    }
    return value;
}

/* DESIGN: `$` reads every digit that follows it, so `$10` is group 10,
   and `${1}0` is group 1 and a `0`. `${name}` names a group by its name
   and `$$` writes one `$`. A `$` that starts none of these forms is
   written as it stands, as the smallest reading that refuses nothing. */
int anti_rt_regex_piece(const unsigned char *bytes, int64_t length,
                        int64_t *offset, struct anti_rt_piece *piece)
{
    int64_t at = *offset;
    int64_t end;

    if (at >= length) {
        return 0;
    }
    piece->kind = ANTI_RT_PIECE_TEXT;
    piece->number = 0;
    if (bytes[at] != '$') {
        end = at;
        while (end < length && bytes[end] != '$') {
            end++;
        }
        piece->start = at;
        piece->length = end - at;
        *offset = end;
        return 1;
    }
    /* `$$`, and a `$` that ends the template. */
    piece->start = at + (at + 1 < length && bytes[at + 1] == '$' ? 1 : 0);
    piece->length = 1;
    *offset = piece->start + 1;
    if (at + 1 >= length) {
        return 1;
    }
    if (is_digit(bytes[at + 1])) {
        end = at + 1;
        while (end < length && is_digit(bytes[end])) {
            end++;
        }
        piece->kind = ANTI_RT_PIECE_NUMBER;
        piece->number = digits_value(bytes, at + 1, end);
        *offset = end;
        return 1;
    }
    if (bytes[at + 1] != '{') {
        return 1;
    }
    end = at + 2;
    if (end < length && is_digit(bytes[end])) {
        while (end < length && is_digit(bytes[end])) {
            end++;
        }
        if (end < length && bytes[end] == '}') {
            piece->kind = ANTI_RT_PIECE_NUMBER;
            piece->number = digits_value(bytes, at + 2, end);
            *offset = end + 1;
        }
        return 1;
    }
    if (end < length && is_name_start(bytes[end])) {
        while (end < length &&
               (is_name_start(bytes[end]) || is_digit(bytes[end]))) {
            end++;
        }
        if (end < length && bytes[end] == '}') {
            piece->kind = ANTI_RT_PIECE_NAME;
            piece->start = at + 2;
            piece->length = end - (at + 2);
            *offset = end + 1;
        }
    }
    return 1;
}
