/* The run-time side of anti.regex: the literals a program compiles
   before main, the messages of a pattern compiled at run time, the
   searches, the groups, replace and patch of text and of bytes, and the
   stop of a search that reaches a limit. */

#include "atomic.h"
#include "cpu_level.h"
#include "fail.h"
#include "fault.h"
#include "grow.h"
#include "platform.h"
#include "regex.h"
#include "std.h"
#include "str.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/* DESIGN: every pattern literal is compiled once, before main, by the
   constructor antic writes for each module that holds one. antic checked
   the pattern already. A literal that does not compile here means the
   memory ran out, and that ends the program as a refusal at start does.
   The constructor may run before main checks the processor. PCRE2 is
   built for the default level of its target, so the check runs here
   first. */
/* DESIGN: the handle of a literal and the copy of its text live until
   exit. They are marked as kept, so the leak check of a program of
   --memory-checks leaves them out of its report. The code of PCRE2 is
   marked with them. */
static void *kept(void *compiled)
{
    const struct anti_pattern *p = compiled;

    anti_rt_memory_kept(p);
    anti_rt_memory_kept(p->text);
    anti_rt_memory_kept(p->code);
    return compiled;
}

/* The compile of a pattern of text or of bytes, which the two literals
   share. */
typedef void *compile_fn(const unsigned char *bytes, int64_t length,
                         int32_t *code, int64_t *offset);

/* The literal of length bytes at bytes, compiled by compile, which kind
   names in the message of a failure. */
static void *literal(const unsigned char *bytes, int64_t length,
                     compile_fn *compile, const char *kind)
{
    unsigned char message[ANTI_RT_REGEX_MESSAGE_ROOM];
    int32_t code = 0;
    int64_t offset = 0;
    void *compiled;

    anti_rt_cpu_check();
    compiled = compile(bytes, length, &code, &offset);
    if (compiled == NULL) {
        anti_rt_regex_message_into(code, message, sizeof message);
        anti_rt_fail_exit(70, "anti: the %s `%.*s` does not compile at "
                          "start: %s", kind, anti_rt_print_width(length),
                          (const char *)bytes, (const char *)message);
    }
    return kept(compiled);
}

/* DESIGN: a pattern of `Regex.compile` and of `ByteRegex.compile` lives
   until exit as well, since nothing gives one back. anti.regex marks each
   as kept once it compiled, so the leak check of a program of
   --memory-checks leaves it out of its report, by item 8 of "Answers of
   2026-11-19" in docs/decisions.md. */
void *anti_rt_regex_kept(void *pattern)
{
    return kept(pattern);
}

void *anti_rt_regex_literal(const unsigned char *bytes, int64_t length)
{
    return literal(bytes, length, anti_rt_regex_compile, "pattern");
}

/* The byte pattern literal of length bytes at bytes, compiled before main
   as anti_rt_regex_literal compiles a pattern of text. */
void *anti_rt_regex_literal_bytes(const unsigned char *bytes, int64_t length)
{
    return literal(bytes, length, anti_rt_regex_compile_bytes,
                   "byte pattern");
}

/* The error numbers of PCRE2 lie between -256 and 511: the failures of a
   match below zero and those of a compile from 100 up. */
#define MESSAGE_LOW (-256)
#define MESSAGE_COUNT 768

/* DESIGN: PCRE2 writes a message into memory of the caller, and a `str`
   owns nothing. The text of each error number is therefore made once and
   kept for the life of the program. Two threads that ask at once for the
   same number race to one slot, and the one that loses frees its copy. */
static unsigned char *messages[MESSAGE_COUNT];

struct anti_text anti_rt_regex_message(int32_t code)
{
    struct anti_text text;
    unsigned char *have;
    unsigned char *made;
    void *slot;

    text.ptr = (const unsigned char *)"";
    text.len = 0;
    if (code < MESSAGE_LOW || code >= MESSAGE_LOW + MESSAGE_COUNT) {
        return text;
    }
    slot = &messages[code - MESSAGE_LOW];
    have = (unsigned char *)(intptr_t)anti_rt_atomic_load(
        slot, (int64_t)sizeof(void *));
    if (have == NULL) {
        made = ANTI_FAULT(ALLOC, NULL, malloc(ANTI_RT_REGEX_MESSAGE_ROOM));
        if (made == NULL) {
            anti_rt_out_of_memory(ANTI_RT_REGEX_MESSAGE_ROOM);
        }
        anti_rt_regex_message_into(code, made, ANTI_RT_REGEX_MESSAGE_ROOM);
        if (anti_rt_atomic_compare_swap(slot, (int64_t)sizeof(void *), 0,
                                        (int64_t)(intptr_t)made)) {
            have = made;
        } else {
            free(made);
            have = (unsigned char *)(intptr_t)anti_rt_atomic_load(
                slot, (int64_t)sizeof(void *));
        }
    }
    text.ptr = have;
    text.len = (int64_t)strlen((const char *)have);
    return text;
}

/* The searches of the methods of `str`, which anti.regex calls. */

#define PCRE2_CODE_UNIT_WIDTH 8
#define PCRE2_STATIC
#include <pcre2.h>

/* A walk and the match it stands at, as anti.regex.Matches holds them. */
struct anti_matches {
    struct anti_match current;
    struct anti_cursor cursor;
};

/* What a search gives, and what anti.regex reads from each function by
   its sign. A search at the match limit gives ANTI_RT_REGEX_EXPENSIVE of
   regex.h. */
#define FOUND 1
#define DONE 0
#define NO_GROUP (-1)

/* The options of the search after an empty match: a match at the same
   place that is not empty, or else none there. */
#define RETRY (PCRE2_NOTEMPTY_ATSTART | PCRE2_ANCHORED)

static _Noreturn void out_of_memory(void)
{
    anti_rt_fail_memory("in a search of a pattern");
}

/* DESIGN: a search that reaches a limit of PCRE2, of matching, of depth
   or of the heap, is too expensive. A literal turns that into a stop and
   a compiled pattern into `TooExpensive`. The limits are PCRE2's own,
   fixed when the pattern is compiled, where `(*LIMIT_MATCH=n)` may lower
   them. Any other failure means the text is no valid UTF-8, which a
   `str` never holds. It stops the program with PCRE2's message. */
static int64_t failure(int rc)
{
    unsigned char message[ANTI_RT_REGEX_MESSAGE_ROOM];

    if (rc == PCRE2_ERROR_MATCHLIMIT || rc == PCRE2_ERROR_DEPTHLIMIT ||
        rc == PCRE2_ERROR_HEAPLIMIT || rc == PCRE2_ERROR_NOMEMORY) {
        return ANTI_RT_REGEX_EXPENSIVE;
    }
    anti_rt_regex_message_into(rc, message, sizeof message);
    anti_rt_fail_abort("anti: a search of a pattern failed: %s",
                       (const char *)message);
}

/* DESIGN: a `Regex` that holds no pattern stops the program at a
   search, by the [provisional] entry under "Regular expressions" in
   docs/decisions.md. `Object.deserialize` leaves one in a field the text
   gives as `null`. Every function that takes a pattern from Anti checks
   it first, so PCRE2 never reads the missing handle. */
static void held(const void *pattern)
{
    if (pattern == NULL) {
        anti_rt_fail_abort("anti: a search of a Regex that holds no pattern");
    }
}

static pcre2_match_data *match_data(const void *pattern, int full)
{
    pcre2_match_data *md =
        full ? ANTI_FAULT(ALLOC, NULL,
                          pcre2_match_data_create_from_pattern(
                              ANTI_PATTERN_CODE(pattern), NULL))
             : ANTI_FAULT(ALLOC, NULL, pcre2_match_data_create(1, NULL));

    if (md == NULL) {
        out_of_memory();
    }
    return md;
}

static void cursor_reset(struct anti_cursor *c, const void *pattern,
                         const unsigned char *s, int64_t length)
{
    c->pattern = pattern;
    c->subject.ptr = s;
    c->subject.len = length;
    c->at = 0;
    c->options = 0;
    c->last = 0;
    c->skip = 0;
    c->left = -1;
}

/* Whether the newline of the pattern takes CR LF as one, so that a step
   past an empty match steps over both. */
static int crlf_newline(const void *pattern)
{
    uint32_t newline = 0;

    (void)pcre2_pattern_info(ANTI_PATTERN_CODE(pattern), PCRE2_INFO_NEWLINE,
                             &newline);
    return newline == PCRE2_NEWLINE_CRLF || newline == PCRE2_NEWLINE_ANY ||
           newline == PCRE2_NEWLINE_ANYCRLF;
}

/* The offset of the character after the one at at. A byte pattern
   steps one byte, since its text holds no characters. */
static int64_t next_character(const struct anti_cursor *c, int64_t at)
{
    const unsigned char *s = c->subject.ptr;
    int64_t length = c->subject.len;

    if (at + 1 < length && s[at] == '\r' && s[at + 1] == '\n' &&
        crlf_newline(c->pattern)) {
        return at + 2;
    }
    at++;
    if (anti_rt_regex_is_bytes(c->pattern)) {
        return at;
    }
    while (at < length && (s[at] & 0xC0) == 0x80) {
        at++;
    }
    return at;
}

/* DESIGN: the search of every method runs from the start of the text to
   its end, as PCRE2's demonstration program does. After an empty match
   the next search asks for a match at the same place that is not empty.
   Without one it steps a character on. The first search checks the text
   as UTF-8. A later one that starts on the first byte of a character
   skips the check, so a walk over a text reads it once. */
static int64_t search(struct anti_cursor *c, pcre2_match_data *md,
                      int64_t *start, int64_t *end, int64_t *from,
                      int64_t *used)
{
    const unsigned char *s = c->subject.ptr;
    int64_t length = c->subject.len;

    for (;;) {
        PCRE2_SIZE *ov;
        int rc;
        if (c->at > length) {
            return DONE;
        }
        if (c->at < length && (s[c->at] & 0xC0) == 0x80) {
            c->options &= ~(int64_t)PCRE2_NO_UTF_CHECK;
        }
        rc = pcre2_match(ANTI_PATTERN_CODE(c->pattern), s, (PCRE2_SIZE)length, (PCRE2_SIZE)c->at,
                         (uint32_t)c->options, md, NULL);
        if (rc == PCRE2_ERROR_NOMATCH) {
            if ((c->options & RETRY) == 0) {
                c->at = length + 1;
                return DONE;
            }
            c->options = (c->options & ~(int64_t)RETRY) | PCRE2_NO_UTF_CHECK;
            c->at = next_character(c, c->at);
            continue;
        }
        if (rc < 0) {
            return failure(rc);
        }
        ov = pcre2_get_ovector_pointer(md);
        *from = c->at;
        *used = c->options;
        *start = (int64_t)ov[0];
        *end = (int64_t)ov[1];
        /* A match starts at or after the place its search starts, since
           `\K` in a lookaround is refused. The next search starts at
           its end. */
        c->at = *end;
        c->options = PCRE2_NO_UTF_CHECK | (*end == *start ? RETRY : 0);
        return FOUND;
    }
}

static struct anti_text slice(const struct anti_text *s, int64_t from,
                              int64_t to)
{
    struct anti_text t;

    if (to < from) {
        to = from;
    }
    t.ptr = s->ptr + from;
    t.len = to - from;
    return t;
}

static void fill(struct anti_match *m, const struct anti_cursor *c,
                 int64_t start, int64_t end, int64_t from, int64_t used)
{
    m->pattern = c->pattern;
    m->subject = c->subject;
    m->all = slice(&c->subject, start, end);
    m->pre = slice(&c->subject, c->last < start ? c->last : start, start);
    m->post = slice(&c->subject, end, c->subject.len);
    m->count = anti_rt_regex_group_count(c->pattern);
    m->from = from;
    m->options = used;
}

/* The count of the matches of the whole text. */
static int64_t count_all(const void *pattern, const unsigned char *s,
                         int64_t length, int64_t *total)
{
    struct anti_cursor c;
    pcre2_match_data *md = match_data(pattern, 0);
    int64_t start;
    int64_t end;
    int64_t from;
    int64_t used;
    int64_t status;

    cursor_reset(&c, pattern, s, length);
    *total = 0;
    while ((status = search(&c, md, &start, &end, &from, &used)) == FOUND) {
        (*total)++;
    }
    pcre2_match_data_free(md);
    return status;
}

/* DESIGN: a limit of 0 gives every match, a positive one that many from
   the start, and a negative one that many from the end. The search always
   runs from the start, so a negative limit counts the matches first and
   passes over all but the last of them. check counts them as well, so
   that a compiled pattern fails at the call and never in the walk. */
int64_t anti_rt_regex_begin(struct anti_cursor *c, const void *pattern,
                            const unsigned char *s, int64_t length,
                            int64_t limit, int64_t check)
{
    int64_t total = 0;
    int64_t status;

    held(pattern);
    cursor_reset(c, pattern, s, length);
    if (limit < 0 || check != 0) {
        status = count_all(pattern, s, length, &total);
        if (status < 0) {
            return status;
        }
    }
    if (limit > 0) {
        c->left = limit;
    } else if (limit < 0) {
        c->skip = total + limit > 0 ? total + limit : 0;
    }
    return DONE;
}

static int64_t advance(struct anti_cursor *c, struct anti_match *current,
                       pcre2_match_data *md)
{
    int64_t start;
    int64_t end;
    int64_t from;
    int64_t used;
    int64_t status;

    for (;;) {
        if (c->left == 0) {
            return DONE;
        }
        status = search(c, md, &start, &end, &from, &used);
        if (status != FOUND) {
            return status;
        }
        if (c->skip > 0) {
            c->skip--;
            continue;
        }
        if (c->left > 0) {
            c->left--;
        }
        fill(current, c, start, end, from, used);
        c->last = end;
        return FOUND;
    }
}

int64_t anti_rt_regex_next(struct anti_cursor *c,
                           struct anti_maybe_match *current)
{
    pcre2_match_data *md = match_data(c->pattern, 0);
    int64_t status = advance(c, &current->value, md);

    pcre2_match_data_free(md);
    if (status == FOUND) {
        current->has = 1;
    }
    return status;
}

/* DESIGN: the match a walk stands at is a `?Match` field, and the checker
   narrows names alone. `value` reads it through anti_rt_regex_current.
   It gives the address of the match the field holds, which lies at
   offset 0, or NULL where the walk has found none yet. */
struct anti_match *anti_rt_regex_current(struct anti_maybe_match *current)
{
    return current->has != 0 ? &current->value : NULL;
}

/* A walk of a search of the runtime's own. */
static int64_t walk_begin(struct anti_matches *it, const void *pattern,
                          const unsigned char *s, int64_t length,
                          int64_t limit)
{
    memset(&it->current, 0, sizeof it->current);
    return anti_rt_regex_begin(&it->cursor, pattern, s, length, limit, 0);
}

int64_t anti_rt_regex_first(const void *pattern, const unsigned char *s,
                            int64_t length, struct anti_maybe_match *out)
{
    struct anti_matches it;
    pcre2_match_data *md;
    int64_t status;

    held(pattern);
    md = match_data(pattern, 0);
    (void)walk_begin(&it, pattern, s, length, 1);
    status = advance(&it.cursor, &it.current, md);
    pcre2_match_data_free(md);
    memset(out, 0, sizeof *out);
    if (status == FOUND) {
        out->value = it.current;
        out->has = 1;
    }
    return status;
}

/* DESIGN: a match that is only tested asks PCRE2 for the whole match and
   no group, which is the cheaper path the specification names. */
int64_t anti_rt_regex_test(const void *pattern, const unsigned char *s,
                           int64_t length)
{
    pcre2_match_data *md;
    int rc;

    held(pattern);
    md = match_data(pattern, 0);
    rc = pcre2_match(ANTI_PATTERN_CODE(pattern), s, (PCRE2_SIZE)length, 0, 0,
                     md, NULL);
    pcre2_match_data_free(md);
    if (rc == PCRE2_ERROR_NOMATCH) {
        return DONE;
    }
    return rc < 0 ? failure(rc) : FOUND;
}

/* DESIGN: a group number is bounded by the groups of the pattern alone.
   `count` of a match is a field the program may write, so no read of the
   ovector trusts it. */
static bool has_group(const void *pattern, int64_t n)
{
    return n >= 0 && n <= anti_rt_regex_group_count(pattern);
}

/* The text of group n in the ovector ov of the match m, and whether the
   group took part. */
static int64_t group_of(const struct anti_match *m, const PCRE2_SIZE *ov,
                        int64_t n, struct anti_text *out)
{
    if (ov[2 * n] == PCRE2_UNSET) {
        *out = slice(&m->subject, 0, 0);
        return DONE;
    }
    *out = slice(&m->subject, (int64_t)ov[2 * n], (int64_t)ov[2 * n + 1]);
    return FOUND;
}

/* The number of the group named by the length bytes at name that took
   part in the match with the ovector ov. When none did, the first group
   of that name. NO_GROUP when the pattern has no such name. */
static int64_t named_group(const void *pattern, const PCRE2_SIZE *ov,
                           const unsigned char *name, int64_t length)
{
    unsigned char text[ANTI_RT_REGEX_MESSAGE_ROOM];
    PCRE2_SPTR first = NULL;
    PCRE2_SPTR last = NULL;
    PCRE2_SPTR entry;
    uint32_t size = 0;
    int64_t number;

    if (length <= 0 || length >= (int64_t)sizeof text) {
        return NO_GROUP;
    }
    memcpy(text, name, (size_t)length);
    text[length] = '\0';
    if (pcre2_substring_nametable_scan(ANTI_PATTERN_CODE(pattern), text,
                                       &first, &last) < 0) {
        return NO_GROUP;
    }
    (void)pcre2_pattern_info(ANTI_PATTERN_CODE(pattern),
                             PCRE2_INFO_NAMEENTRYSIZE, &size);
    for (entry = first; entry <= last; entry += size) {
        number = (int64_t)((entry[0] << 8) | entry[1]);
        if (ov[2 * number] != PCRE2_UNSET) {
            return number;
        }
    }
    return (int64_t)((first[0] << 8) | first[1]);
}

/* The search that found m, run again with room for every group. */
static pcre2_match_data *search_again(const struct anti_match *m)
{
    pcre2_match_data *md = match_data(m->pattern, 1);
    int rc = pcre2_match(ANTI_PATTERN_CODE(m->pattern), m->subject.ptr,
                         (PCRE2_SIZE)m->subject.len, (PCRE2_SIZE)m->from,
                         (uint32_t)m->options, md, NULL);

    if (rc < 0) {
        (void)failure(rc);
        anti_rt_fail_abort("anti: a search of a pattern found its match "
                           "no longer");
    }
    return md;
}

/* DESIGN: a match holds the search that found it, not the places of its
   groups. It is so a value of fixed size that owns no memory. group runs
   that search again with room for every group. The search starts where
   the first one did with the same options, so it finds the same match. */
int64_t anti_rt_regex_group(const struct anti_match *m, int64_t n,
                            struct anti_text *out)
{
    pcre2_match_data *md;
    int64_t status;

    /* A match that Object.deserialize left in a field holds no pattern,
       and a group runs the search of its pattern again, by T430 of
       docs/audit/tests-findings.md. */
    held(m->pattern);
    if (!has_group(m->pattern, n)) {
        *out = slice(&m->subject, 0, 0);
        return NO_GROUP;
    }
    if (n == 0) {
        *out = m->all;
        return FOUND;
    }
    md = search_again(m);
    status = group_of(m, pcre2_get_ovector_pointer(md), n, out);
    pcre2_match_data_free(md);
    return status;
}

int64_t anti_rt_regex_group_named(const struct anti_match *m,
                                  const unsigned char *name, int64_t length,
                                  struct anti_text *out)
{
    pcre2_match_data *md;
    const PCRE2_SIZE *ov;
    int64_t number;
    int64_t status = NO_GROUP;

    held(m->pattern);
    md = search_again(m);
    ov = pcre2_get_ovector_pointer(md);
    number = named_group(m->pattern, ov, name, length);

    *out = slice(&m->subject, 0, 0);
    if (number != NO_GROUP) {
        status = group_of(m, ov, number, out);
    }
    pcre2_match_data_free(md);
    return status;
}

/* Whether every group the template names is a group of the pattern. */
int64_t anti_rt_regex_template_fits(const void *pattern,
                                    const unsigned char *bytes,
                                    int64_t length)
{
    struct anti_rt_piece piece;
    int64_t offset = 0;
    int64_t count;

    held(pattern);
    count = anti_rt_regex_group_count(pattern);

    while (anti_rt_regex_piece(bytes, length, &offset, &piece)) {
        if ((piece.kind == ANTI_RT_PIECE_NUMBER && piece.number > count) ||
            (piece.kind == ANTI_RT_PIECE_NAME &&
             anti_rt_regex_group_number(pattern, bytes + piece.start,
                                        piece.length) < 0)) {
            return 0;
        }
    }
    return 1;
}

static void grow_append(struct anti_growing *g, const unsigned char *bytes,
                        int64_t length)
{
    unsigned char *grown;

    if (length <= 0) {
        return;
    }
    grown = anti_rt_reserve(g->bytes, &g->capacity, g->length, length, 64);
    if (grown == NULL) {
        out_of_memory();
    }
    g->bytes = grown;
    memcpy(g->bytes + g->length, bytes, (size_t)length);
    g->length += length;
}

/* Append the template with the groups of the match m, whose ovector ov
   holds every group. */
static void expand(struct anti_growing *g, const struct anti_match *m,
                   const PCRE2_SIZE *ov, const unsigned char *bytes,
                   int64_t length)
{
    struct anti_rt_piece piece;
    struct anti_text group;
    int64_t offset = 0;
    int64_t number;

    while (anti_rt_regex_piece(bytes, length, &offset, &piece)) {
        switch (piece.kind) {
        case ANTI_RT_PIECE_TEXT:
            grow_append(g, bytes + piece.start, piece.length);
            break;
        case ANTI_RT_PIECE_NUMBER:
        case ANTI_RT_PIECE_NAME:
            number = piece.kind == ANTI_RT_PIECE_NUMBER
                         ? piece.number
                         : named_group(m->pattern, ov, bytes + piece.start,
                                       piece.length);
            if (has_group(m->pattern, number)) {
                (void)group_of(m, ov, number, &group);
                grow_append(g, group.ptr, group.len);
            }
            break;
        }
    }
}

/* DESIGN: `replace` with a template writes a new text in memory of the C
   library, which the program frees with `free(result.ptr)`, as it frees
   an `f"..."`. The text is new even when nothing matched, so the free is
   the same on every path. The groups of every match come from the search
   itself, whose match data has room for all of them. */
int64_t anti_rt_regex_replace(const void *pattern, const unsigned char *s,
                              int64_t length, const unsigned char *bytes,
                              int64_t template_length, int64_t limit,
                              struct anti_text *out)
{
    struct anti_matches it;
    struct anti_growing g = {NULL, 0, 0};
    pcre2_match_data *md;
    int64_t rest = 0;
    int64_t status = walk_begin(&it, pattern, s, length, limit);

    out->ptr = NULL;
    out->len = 0;
    if (status < 0) {
        return status;
    }
    md = match_data(pattern, 1);
    while ((status = advance(&it.cursor, &it.current, md)) == FOUND) {
        const struct anti_match *m = &it.current;
        int64_t start = m->all.ptr - s;
        grow_append(&g, s + rest, start - rest);
        expand(&g, m, pcre2_get_ovector_pointer(md), bytes, template_length);
        rest = start + m->all.len;
    }
    pcre2_match_data_free(md);
    if (status < 0) {
        free(g.bytes);
        return status;
    }
    grow_append(&g, s + rest, length - rest);
    out->ptr = g.bytes;
    out->len = g.length;
    return DONE;
}

/* Whether length bytes written at offset at stay inside a span of span
   bytes. at comes from the program unchanged, so the test takes no sum
   that an offset near INT64_MAX could overflow. */
static bool fits_span(int64_t at, int64_t length, int64_t span)
{
    return at >= 0 && length >= 0 && length <= span && at <= span - length;
}

/* DESIGN: `patch` with a pattern writes with at offset at inside the
   group into of every match the limit takes. The data never changes
   length. into 0 takes the one group of a pattern with one, or the whole
   match of a pattern without groups. A pattern with more needs into, by
   number or by the name of name_length bytes. A name_length below zero
   is no name, and a name of no bytes names no group, so it fails as a
   name the pattern lacks, as `m.group("")` stops the program, by item 2
   of "Answers of 2026-11-29". One walk finds every match
   and records where with goes, and the writes follow from the record, so
   no search reads a byte that a write changed. A group in a lookahead
   lies outside its match, and a lookbehind reads the bytes before it. The
   limit of a search, a missing group and a with that does not fit are so
   found before any byte changes. A match whose group did not take part
   is passed over and not counted, so the limit counts places: the walk
   takes every match, stops at the place a positive limit reaches and
   keeps the last places for a negative one, by T331 of
   docs/audit/tests-findings.md. */
int64_t anti_rt_regex_patch(const void *pattern, unsigned char *data,
                            int64_t length, const unsigned char *with,
                            int64_t with_length, int64_t into,
                            const unsigned char *name, int64_t name_length,
                            int64_t at, int64_t limit)
{
    int64_t count;
    int64_t group = into;
    int64_t places = 0;
    int64_t first;
    int64_t status;
    int64_t i;
    struct anti_growing offsets = {NULL, 0, 0};
    struct anti_matches it;
    pcre2_match_data *md;

    held(pattern);
    count = anti_rt_regex_group_count(pattern);
    if (name_length >= 0) {
        group = anti_rt_regex_group_number(pattern, name, name_length);
        if (group < 0) {
            return ANTI_RT_REGEX_MISSING;
        }
    } else if (into == 0) {
        if (count > 1) {
            return ANTI_RT_REGEX_MISSING;
        }
        group = count;
    } else if (!has_group(pattern, into)) {
        return ANTI_RT_REGEX_MISSING;
    }
    if (at < 0) {
        return ANTI_RT_REGEX_MISFIT;
    }
    md = match_data(pattern, 1);
    status = walk_begin(&it, pattern, data, length, 0);
    while (status >= 0 && (limit <= 0 || places < limit) &&
           (status = advance(&it.cursor, &it.current, md)) == FOUND) {
        const PCRE2_SIZE *ov = pcre2_get_ovector_pointer(md);
        int64_t span[2];
        if (ov[2 * group] == PCRE2_UNSET) {
            continue;
        }
        span[0] = (int64_t)ov[2 * group];
        span[1] = (int64_t)ov[2 * group + 1];
        grow_append(&offsets, (const unsigned char *)span, sizeof span);
        places++;
    }
    pcre2_match_data_free(md);
    if (status < 0) {
        free(offsets.bytes);
        return status;
    }
    first = limit < 0 && places + limit > 0 ? places + limit : 0;
    for (i = first; i < places; i++) {
        int64_t span[2];
        memcpy(span, offsets.bytes + i * (int64_t)sizeof span, sizeof span);
        if (!fits_span(at, with_length, span[1] - span[0])) {
            free(offsets.bytes);
            return ANTI_RT_REGEX_MISFIT;
        }
    }
    for (i = first; i < places && with_length > 0; i++) {
        int64_t span[2];
        memcpy(span, offsets.bytes + i * (int64_t)sizeof span, sizeof span);
        memcpy(data + span[0] + at, with, (size_t)with_length);
    }
    free(offsets.bytes);
    return places - first;
}

/* The first place from from on where the find_length bytes at find stand
   in the length bytes at data, or -1. */
static int64_t find_bytes(const unsigned char *data, int64_t length,
                          const unsigned char *find, int64_t find_length,
                          int64_t from)
{
    int64_t i;

    for (i = from; i + find_length <= length; i++) {
        if (data[i] == find[0] &&
            memcmp(data + i, find, (size_t)find_length) == 0) {
            return i;
        }
    }
    return -1;
}

/* DESIGN: `patch` with a byte sequence writes with at offset at inside
   every place the sequence stands, left to right and without overlap. A
   limit takes places as it takes matches. The span is the whole
   place, so a with that does not fit is found before any byte changes.
   An empty sequence stands nowhere, so it patches nothing. */
int64_t anti_rt_bytes_patch(unsigned char *data, int64_t length,
                            const unsigned char *find, int64_t find_length,
                            const unsigned char *with, int64_t with_length,
                            int64_t at, int64_t limit)
{
    int64_t total = 0;
    int64_t skip = 0;
    int64_t places = 0;
    int64_t i;

    if (!fits_span(at, with_length, find_length)) {
        return ANTI_RT_REGEX_MISFIT;
    }
    if (find_length == 0) {
        return 0;
    }
    if (limit < 0) {
        for (i = find_bytes(data, length, find, find_length, 0); i >= 0;
             i = find_bytes(data, length, find, find_length, i + find_length)) {
            total++;
        }
        skip = total + limit > 0 ? total + limit : 0;
    }
    for (i = find_bytes(data, length, find, find_length, 0);
         i >= 0 && (limit <= 0 || places < limit);
         i = find_bytes(data, length, find, find_length, i + find_length)) {
        if (skip > 0) {
            skip--;
            continue;
        }
        if (with_length > 0) {
            memcpy(data + i + at, with, (size_t)with_length);
        }
        places++;
    }
    return places;
}

/* DESIGN: a text that grows, as anti.regex.Growing holds it. `replace`
   with a function writes its result into one without anti.text, so a
   program of patterns links nothing it does not name. */
void anti_rt_regex_append(struct anti_growing *g, const unsigned char *bytes,
                          int64_t length)
{
    grow_append(g, bytes, length);
}

/* The bytes of g, which the caller frees, and g empty. */
struct anti_text anti_rt_regex_take(struct anti_growing *g)
{
    struct anti_text t;

    t.ptr = g->bytes;
    t.len = g->length;
    g->bytes = NULL;
    g->length = 0;
    g->capacity = 0;
    return t;
}

/* DESIGN: the stops of a search stand where the program wrote the call,
   in the form of a failed check, `file:line: what`, and abort as one
   does. */
_Noreturn void anti_rt_regex_stop_limit(const unsigned char *file,
                                        int64_t length, int64_t line,
                                        const unsigned char *pattern,
                                        int64_t pattern_length)
{
    if (pattern_length == 0) {
        anti_rt_fail_abort("%.*s:%lld: a search reached the match limit of "
                           "its pattern", anti_rt_print_width(length),
                           (const char *)file,
                           (long long)line);
    }
    anti_rt_fail_abort("%.*s:%lld: the pattern `%.*s` reached the match "
                       "limit", anti_rt_print_width(length),
                       (const char *)file,
                       (long long)line, anti_rt_print_width(pattern_length),
                       (const char *)pattern);
}

_Noreturn void anti_rt_regex_stop_group(const unsigned char *file,
                                        int64_t length, int64_t line,
                                        const struct anti_match *m, int64_t n,
                                        const unsigned char *what,
                                        int64_t what_length)
{
    int64_t count = anti_rt_regex_group_count(m->pattern);

    anti_rt_fail_abort("%.*s:%lld: the pattern has %lld group%s, and "
                       "`%.*s(%lld)` names none of them",
                       anti_rt_print_width(length), (const char *)file,
                       (long long)line, (long long)count,
                       count == 1 ? "" : "s", anti_rt_print_width(what_length),
                       (const char *)what, (long long)n);
}

_Noreturn void anti_rt_regex_stop_name(const unsigned char *file,
                                       int64_t length, int64_t line,
                                       const unsigned char *name,
                                       int64_t name_length)
{
    anti_rt_fail_abort("%.*s:%lld: the pattern has no group `%.*s`",
                       anti_rt_print_width(length), (const char *)file,
                       (long long)line, anti_rt_print_width(name_length),
                       (const char *)name);
}

_Noreturn void anti_rt_regex_stop_template(const unsigned char *file,
                                           int64_t length, int64_t line,
                                           const unsigned char *bytes,
                                           int64_t template_length,
                                           const unsigned char *pattern,
                                           int64_t pattern_length)
{
    anti_rt_fail_abort("%.*s:%lld: the template `%.*s` names a group the "
                       "pattern `%.*s` lacks", anti_rt_print_width(length),
                       (const char *)file, (long long)line,
                       anti_rt_print_width(template_length),
                       (const char *)bytes,
                       anti_rt_print_width(pattern_length),
                       (const char *)pattern);
}

_Noreturn void anti_rt_regex_stop_into(const unsigned char *file,
                                       int64_t length, int64_t line,
                                       const void *pattern, int64_t into)
{
    int64_t count = anti_rt_regex_group_count(pattern);

    anti_rt_fail_abort("%.*s:%lld: the pattern has %lld group%s, and "
                       "`into` %lld names none of them",
                       anti_rt_print_width(length), (const char *)file,
                       (long long)line, (long long)count,
                       count == 1 ? "" : "s", (long long)into);
}

/* DESIGN: a `ByteMatch` has the layout of a `Match`, and a `[]byte` the
   layout of a `str`. The searches of a `[]byte` are therefore the same
   functions, under names of their own, since anti.regex declares each
   external function with one signature. */
int64_t anti_rt_regex_first_bytes(const void *pattern, const unsigned char *s,
                                  int64_t length,
                                  struct anti_maybe_match *out)
{
    return anti_rt_regex_first(pattern, s, length, out);
}

int64_t anti_rt_regex_next_bytes(struct anti_cursor *c,
                                 struct anti_maybe_match *current)
{
    return anti_rt_regex_next(c, current);
}

struct anti_match *anti_rt_regex_current_bytes(
    struct anti_maybe_match *current)
{
    return anti_rt_regex_current(current);
}

int64_t anti_rt_regex_group_bytes(const struct anti_match *m, int64_t n,
                                  struct anti_text *out)
{
    return anti_rt_regex_group(m, n, out);
}

_Noreturn void anti_rt_regex_stop_group_bytes(const unsigned char *file,
                                              int64_t length, int64_t line,
                                              const struct anti_match *m,
                                              int64_t n,
                                              const unsigned char *what,
                                              int64_t what_length)
{
    anti_rt_regex_stop_group(file, length, line, m, n, what, what_length);
}

int64_t anti_rt_regex_group_named_bytes(const struct anti_match *m,
                                        const unsigned char *name,
                                        int64_t length, struct anti_text *out)
{
    return anti_rt_regex_group_named(m, name, length, out);
}

int64_t anti_rt_regex_replace_bytes(const void *pattern,
                                    const unsigned char *s, int64_t length,
                                    const unsigned char *bytes,
                                    int64_t template_length, int64_t limit,
                                    struct anti_text *out)
{
    return anti_rt_regex_replace(pattern, s, length, bytes, template_length,
                                 limit, out);
}

struct anti_text anti_rt_regex_take_bytes(struct anti_growing *g)
{
    return anti_rt_regex_take(g);
}
