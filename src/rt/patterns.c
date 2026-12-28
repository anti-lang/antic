/* The run-time side of anti.regex: the literals a program compiles
   before main, the searches, the groups of a match and `replace`. */

#include "atomic.h"
#include "cpu_level.h"
#include "fail.h"
#include "fault.h"
#include "object.h"
#include "platform.h"
#include "regex.h"
#include "std.h"
#include "str.h"
#include "utf.h"

#include <limits.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define PCRE2_CODE_UNIT_WIDTH 8
#define PCRE2_STATIC
#include <pcre2.h>

/* DESIGN: PCRE2 is built once for every program, without a check of
   AddressSanitizer. A program of --memory-checks links this file a second
   time, compiled with the checks, from anti_rt_checks beside the runtime.
   There reads reports length bytes at at that a program deleted, before PCRE2
   reads them, by B-7 of docs/v2-spec.md. The call is the one antic writes
   before a load, see src/antic/memcheck.h. In every other build reads is
   empty and leaves no instruction. */
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define CHECKED 1
#endif
#endif
#ifdef CHECKED
void __asan_loadN(uintptr_t address, uintptr_t size);

ANTI_RT_INLINE static inline void reads(const void *at, int64_t length)
{
    if (length > 0) {
        __asan_loadN((uintptr_t)at, (uintptr_t)length);
    }
}
#else
static inline void reads(const void *at, int64_t length)
{
    (void)at;
    (void)length;
}
#endif

/* DESIGN: a pattern compiles for valid text, and a second time for text with
   bad UTF-8 when the first such text comes, by R-2 of docs/v2-spec.md. The
   second form has PCRE2_MATCH_INVALID_UTF, with which a bad byte matches
   nothing and the text around it is searched. PCRE2 then checks the text up to
   the next bad byte at every search, whatever PCRE2_NO_UTF_CHECK says, so a walk
   costs the square of the length. `\d+` with a match every 18 bytes took 2 ms
   over 800 KB with the first form and 4.6 s with the second. So valid text never
   meets the second form, and a program without bad text compiles none. PERF
   DECISION: search_run hands the first form a long run of valid UTF-8 of a bad
   text as well.

   Threads share the pattern of a literal. Each that finds no second form
   compiles one, and one atomic exchange publishes the first. The others free
   theirs. A search of valid text reads no more than code. */
struct pattern {
    pcre2_code *code;
    int64_t lenient;                /* the address of the second form, or 0,
                                       read and written atomically */
    bool kept;                      /* the pattern of a literal */
    bool in_runs;                   /* see searches_in_runs */
    bool run_by_run;                /* see stops_at_bad_bytes */
    bool starts_lines;              /* its text holds a `^` */
    uint32_t behind;                /* how many characters it looks back */
    int64_t length;
    unsigned char bytes[];          /* its text, for the second compile */
};

/* The bit of the options of a walk and a match that takes the second form.
   PCRE2 has 32 bits of options, and pcre2_match gets those alone. */
#define LENIENT ((int64_t)1 << 32)

/* DESIGN: whether code may search one run of valid UTF-8 of a text with bad
   UTF-8, where the second form would search the whole. A run is no text of its
   own for `\A`, `\G`, `\z` and `\Z`. A `(*` may ask for another newline or start
   a verb. One look at the text decides, and takes such letters after an escaped
   backslash for the escape as well, which costs time and no match. */
static bool searches_in_runs(const struct pattern *p)
{
    int64_t i;

    for (i = 0; i + 1 < p->length; i++) {
        unsigned char next = p->bytes[i + 1];

        if ((p->bytes[i] == '(' && next == '*') ||
            (p->bytes[i] == '\\' &&
             (next == 'A' || next == 'G' || next == 'z' || next == 'Z'))) {
            return false;
        }
    }
    return true;
}

/* DESIGN: whether PCRE2 tries a match of code at the start of a line alone, or
   of the text, as for `.*` and `(?s).*`. A `.*` stops at a bad byte, so a match
   may start behind one in the middle of a line, T1758 of
   docs/audit/tests-findings.md. The second form does not try that place. A walk
   therefore gives it one run of valid UTF-8 after another, and each search
   starts at the start of its run. PERF DECISION: a second form without that
   speed-up needs no runs, but it tries each byte of the text.
   `(?s).*absent` over 940 KB with one bad byte ran for more than a minute, and
   takes 8 ms so. A `\G` holds where the search starts, so such a pattern
   keeps to one search. So does one with `\Q\G\E`, whose letters are text, and
   it still loses the match behind a bad byte. */
static bool stops_at_bad_bytes(const struct pattern *p)
{
    uint32_t first = 0;
    uint32_t options = 0;
    int64_t i;

    (void)pcre2_pattern_info(p->code, PCRE2_INFO_FIRSTCODETYPE, &first);
    (void)pcre2_pattern_info(p->code, PCRE2_INFO_ALLOPTIONS, &options);
    if (first != 2 && (options & PCRE2_ANCHORED) == 0) {
        return false;
    }
    for (i = 0; i + 1 < p->length; i++) {
        if (p->bytes[i] == '\\' && p->bytes[++i] == 'G') {
            return false;
        }
    }
    return true;
}

static pcre2_code *lenient_of(struct pattern *p)
{
    int64_t found;
    pcre2_code *made;

    /* The atomic load carries no check of its own. */
    reads(p, (int64_t)sizeof *p);
    found = anti_rt_atomic_load(&p->lenient, sizeof p->lenient);
    if (found != 0) {
        return (pcre2_code *)(uintptr_t)found;
    }
    made = ANTI_FAULT(ALLOC, NULL,
                      anti_rt_regex_compile_lenient(p->bytes, p->length));
    if (made == NULL) {
        anti_rt_fail_memory("in a search of a pattern");
    }
    if (!anti_rt_atomic_compare_swap(&p->lenient, sizeof p->lenient, 0,
                                     (int64_t)(uintptr_t)made)) {
        anti_rt_regex_free(made);
        return (pcre2_code *)(uintptr_t)anti_rt_atomic_load(
            &p->lenient, sizeof p->lenient);
    }
    if (p->kept) {
        anti_rt_memory_kept(made);
    }
    return made;
}

/* The compiled form that a search with options takes. The pattern of a walk
   and of a match is const, since a search changes nothing a program sees. */
static const pcre2_code *form_of(const void *pattern, int64_t options)
{
    struct pattern *p = (struct pattern *)(uintptr_t)pattern;

    return (options & LENIENT) != 0 ? lenient_of(p) : p->code;
}

/* What a search learns of the pattern itself, which both forms share. */
static const pcre2_code *code_of(const void *pattern)
{
    return form_of(pattern, 0);
}

void *anti_rt_regex_make(const unsigned char *bytes, int64_t length,
                         int32_t *code, int64_t *offset)
{
    pcre2_code *compiled;
    struct pattern *p;

    reads(bytes, length);
    compiled = anti_rt_regex_compile(bytes, length, code, offset);
    if (compiled == NULL) {
        return NULL;
    }
    p = ANTI_FAULT(ALLOC, NULL, malloc(sizeof *p + (size_t)length));
    if (p == NULL) {
        anti_rt_out_of_memory((int64_t)sizeof *p + length);
    }
    p->code = compiled;
    p->lenient = 0;
    p->kept = false;
    p->length = length;
    if (length > 0) {
        memcpy(p->bytes, bytes, (size_t)length);
    }
    p->in_runs = searches_in_runs(p);
    p->run_by_run = stops_at_bad_bytes(p);
    p->starts_lines = length > 0 && memchr(bytes, '^', (size_t)length) != NULL;
    p->behind = 0;
    (void)pcre2_pattern_info(compiled, PCRE2_INFO_MAXLOOKBEHIND, &p->behind);
    return p;
}

void anti_rt_regex_delete(void *pattern)
{
    struct pattern *p = pattern;

    if (p == NULL) {
        return;
    }
    anti_rt_regex_free(p->code);
    anti_rt_regex_free((void *)(uintptr_t)p->lenient);
    free(p);
}

/* DESIGN: every pattern literal is compiled once, before main, by the
   constructor antic writes for each module that holds one. antic checked
   the pattern already. A literal that does not compile here means the
   memory ran out, and that ends the program as a refusal at start does.
   The constructor may run before main checks the processor. PCRE2 is
   built for the default level of its target, so the check runs here
   first. */
/* DESIGN: the pattern of a literal lives until exit. It is marked as
   kept, so the leak check of a program of --memory-checks leaves it out
   of its report. */
void *anti_rt_regex_literal(const unsigned char *bytes, int64_t length)
{
    unsigned char message[ANTI_RT_REGEX_REFUSAL_ROOM];
    int32_t code = 0;
    int64_t offset = 0;
    struct pattern *p;

    anti_rt_cpu_check();
    p = anti_rt_regex_make(bytes, length, &code, &offset);
    if (p == NULL) {
        (void)anti_rt_regex_refusal_into(code, offset, message,
                                         (int64_t)sizeof message);
        anti_rt_fail_exit(70, "anti: the pattern `%.*s` does not compile at "
                          "start: %s", anti_rt_print_width(length),
                          (const char *)bytes, (const char *)message);
    }
    p->kept = true;
    anti_rt_memory_kept(p->code);
    anti_rt_memory_kept(p);
    return p;
}

/* DESIGN: anti.regex marks the object of a literal through this function
   and not through anti_rt_memory_kept. antic writes that one itself into a
   program of --memory-checks, which no module may declare as well. */
void anti_rt_regex_kept(const void *object)
{
    anti_rt_memory_kept(object);
}

/* What a search and a group give, which anti.regex reads as a truth. */
#define FOUND 1
#define NONE 0

/* No number of a group. */
#define NO_GROUP (-1)

/* The longest group name PCRE2 accepts, and room for its NUL. */
#define NAME_ROOM 256

/* The options of the search after an empty match: a match at the same
   place that is not empty, or else none there. */
#define RETRY (PCRE2_NOTEMPTY_ATSTART | PCRE2_ANCHORED)

static _Noreturn void out_of_memory(void)
{
    anti_rt_fail_memory("in a search of a pattern");
}

/* DESIGN: a search that reaches a limit of PCRE2, of matching, of depth
   or of the heap, gives no match and no message, by R-6 of
   docs/v2-spec.md. The limits are PCRE2's own, fixed when the pattern is
   compiled, where `(*LIMIT_MATCH=n)` may lower them. Two mistakes of a
   valid pattern that PCRE2 finds in the search alone end it the same way,
   since R-2 lets no literal fail at run time. A group calls itself without
   moving on, or a `\K` that a call reaches in a lookaround moves the start
   of the match out of its text. PCRE2 may also take an `(*ACCEPT)` or a `(*THEN)`
   for one of a lookaround that has finished, and gives a wrong result with no
   error, which nothing here can see. Memory that runs out stops the program as
   everywhere. A text with bad UTF-8 is no failure, since advance goes over to
   the second form. Any other one is a defect of the runtime, which stops the
   program with PCRE2's message. */
static void search_failed(int rc)
{
    unsigned char message[ANTI_RT_REGEX_MESSAGE_ROOM];

    if (rc == PCRE2_ERROR_MATCHLIMIT || rc == PCRE2_ERROR_DEPTHLIMIT ||
        rc == PCRE2_ERROR_HEAPLIMIT || rc == PCRE2_ERROR_RECURSELOOP ||
        rc == PCRE2_ERROR_BAD_BACKSLASH_K) {
        return;
    }
    if (rc == PCRE2_ERROR_NOMEMORY) {
        out_of_memory();
    }
    anti_rt_regex_message_into(rc, message, sizeof message);
    anti_rt_trap("a search of a pattern failed: %s", (const char *)message);
}

/* Room for the whole match alone, or with full for every group. */
static pcre2_match_data *match_data(const void *pattern, int full)
{
    pcre2_match_data *md =
        full ? ANTI_FAULT(ALLOC, NULL,
                          pcre2_match_data_create_from_pattern(
                              code_of(pattern), NULL))
             : ANTI_FAULT(ALLOC, NULL, pcre2_match_data_create(1, NULL));

    if (md == NULL) {
        out_of_memory();
    }
    return md;
}

/* Whether the newline of the pattern takes CR LF as one, so that a step
   past an empty match steps over both. */
static int crlf_newline(const void *pattern)
{
    uint32_t newline = 0;

    (void)pcre2_pattern_info(code_of(pattern), PCRE2_INFO_NEWLINE,
                             &newline);
    return newline == PCRE2_NEWLINE_CRLF;
}

/* The bytes of the character that the byte lead starts, 1 for a byte that
   starts none. */
static int64_t bytes_of(unsigned char lead)
{
    return lead >= 0xF0 && lead < 0xF8 ? 4
           : lead >= 0xE0 && lead < 0xF0 ? 3
           : lead >= 0xC0 && lead < 0xE0 ? 2
                                         : 1;
}

/* The offset of the character after the one at at. A bad byte counts as one,
   and a character that breaks off ends where its bytes do, so a step never goes
   past the byte that starts the next. At the end of the text, where an empty
   match may stand, the step reads no byte and leaves the text. */
static int64_t next_character(const struct anti_matches *it, int64_t at)
{
    const unsigned char *s = it->subject.ptr;
    int64_t length = it->subject.len;
    int64_t end;

    if (at >= length) {
        return at + 1;
    }
    if (at + 1 < length && s[at] == '\r' && s[at + 1] == '\n' &&
        crlf_newline(it->pattern)) {
        return at + 2;
    }
    end = at + bytes_of(s[at]);
    at++;
    while (at < end && at < length && (s[at] & 0xC0) == 0x80) {
        at++;
    }
    return at;
}

/* The first byte of the text s at or after from that starts no character, or
   the length of s without one. ASCII passes eight bytes at a time. */
static int64_t valid_end(const struct anti_text *s, int64_t from)
{
    const uint64_t high = UINT64_C(0x8080808080808080);
    uint64_t word;
    size_t length;

    while (from < s->len) {
        if (s->len - from >= (int64_t)sizeof word) {
            memcpy(&word, s->ptr + from, sizeof word);
            if ((word & high) == 0) {
                from += (int64_t)sizeof word;
                continue;
            }
        }
        (void)anti_rt_utf8_decode(s->ptr + from, (size_t)(s->len - from),
                                  &length);
        if (length == 0) {
            break;
        }
        from += (int64_t)length;
    }
    return from;
}

/* DESIGN: the search of the walk it after an empty match, which is bound to
   the byte at, in a text with bad UTF-8. The second form goes on past a bad
   byte, also where the search is bound to one place, and a limit that it
   reached there would end the walk and lose the matches before the bad byte.
   So it sees the text up to the next bad byte and that byte, and stops at it.
   The byte stays in the text, since the text goes on there and `\z` does not
   hold. */
static int search_at_place(const struct anti_matches *it, pcre2_match_data *md)
{
    const struct anti_text *s = &it->subject;

    /* The second form would start after the bytes that start no character. */
    if (it->at < s->len && (s->ptr[it->at] & 0xC0) == 0x80) {
        return PCRE2_ERROR_NOMATCH;
    }
    return pcre2_match(form_of(it->pattern, it->options), s->ptr,
                       (PCRE2_SIZE)(it->run_end < s->len ? it->run_end + 1
                                                         : s->len),
                       (PCRE2_SIZE)it->at, (uint32_t)it->options, md, NULL);
}

/* No search of a run. PCRE2 gives no such number. */
#define NO_RUN INT_MIN

/* The bytes that a run holds at least after the start of a search in it. In a
   shorter one the second form costs less than two searches. */
#define RUN_LEAST 256

/* The searches of the second form before the walk looks for the end of a run.
   The look costs up to one of them, and a text with a match in each run gains
   nothing by it. */
#define SEARCHES_FIRST 16

/* DESIGN: search the run of valid UTF-8 from the byte from up to run_end of the
   text s, with the options of a walk, as the second form does before it goes on
   past the next bad byte. PCRE2 gets the run alone, so PCRE2_NO_UTF_CHECK is
   sound, and it keeps every shortcut of a valid text. What the second form sets
   for such a part of a text is set here. The run starts where a lookbehind of
   the pattern may start and no earlier. `^` holds at the start of the text
   alone, `$` at its end alone, and both beside a newline in `(?m)`. A `^` after
   the newline before the run needs that newline, which a pattern without a
   lookbehind gets. One with a lookbehind would look at it as well, and takes the
   second form there. Gives NO_RUN where the second form must search. */
static int search_run(const struct pattern *p, const struct anti_text *s,
                      int64_t from, int64_t run_end, int64_t options,
                      pcre2_match_data *md)
{
    uint32_t bits = ((uint32_t)options & RETRY) | PCRE2_NO_UTF_CHECK;
    int64_t start = from;
    PCRE2_SIZE *ov;
    uint32_t count;
    uint32_t i;
    int rc;

    if (!p->in_runs || run_end - from < RUN_LEAST) {
        return NO_RUN;
    }
    for (i = 0; i < p->behind && start > 0; i++) {
        start--;
        while (start > 0 && (s->ptr[start] & 0xC0) == 0x80) {
            start--;
        }
    }
    if (start < from && anti_rt_text_invalid(s->ptr + start, from - start) >= 0) {
        return NO_RUN;
    }
    if (p->starts_lines && start > 0 && s->ptr[start - 1] == '\n') {
        if (p->behind > 0) {
            return NO_RUN;
        }
        start--;
    }
    if (start > 0) {
        bits |= PCRE2_NOTBOL;
    }
    if (run_end < s->len) {
        bits |= PCRE2_NOTEOL;
    }
    rc = pcre2_match(p->code, s->ptr + start, (PCRE2_SIZE)(run_end - start),
                     (PCRE2_SIZE)(from - start), bits, md, NULL);
    if (rc >= 0) {
        ov = pcre2_get_ovector_pointer(md);
        count = 2 * pcre2_get_ovector_count(md);
        for (i = 0; i < count; i++) {
            if (ov[i] != PCRE2_UNSET) {
                ov[i] += (PCRE2_SIZE)start;
            }
        }
    }
    return rc;
}

/* The first byte that starts a character behind the bad byte at from, or the
   length of the text s without one. PCRE2 tries no match in the empty run
   between two bad bytes. */
static int64_t next_run(const struct anti_text *s, int64_t from)
{
    size_t length = 0;

    while (length == 0) {
        do {
            from++;
        } while (from < s->len && (s->ptr[from] & 0xC0) == 0x80);
        if (from >= s->len) {
            return s->len;
        }
        (void)anti_rt_utf8_decode(s->ptr + from, (size_t)(s->len - from),
                                  &length);
    }
    return from;
}

/* The search of the walk it, one run of valid UTF-8 after another, for a
   pattern of stops_at_bad_bytes. The walk moves on to the run that it searches,
   so a match finds its groups from there. The second form sees the text up to
   the bad byte behind the run and that byte, as in search_at_place. */
static int search_each_run(struct anti_matches *it, pcre2_match_data *md)
{
    const struct pattern *p = it->pattern;
    const struct anti_text *s = &it->subject;
    int rc;

    /* The second form starts after the bytes that start no character. */
    while (it->at < s->len && (s->ptr[it->at] & 0xC0) == 0x80) {
        it->at++;
    }
    for (;;) {
        if (it->run_end < it->at) {
            it->run_end = valid_end(s, it->at);
        }
        rc = search_run(p, s, it->at, it->run_end, it->options, md);
        if (rc == NO_RUN) {
            rc = pcre2_match(lenient_of((struct pattern *)(uintptr_t)p),
                             s->ptr,
                             (PCRE2_SIZE)(it->run_end < s->len
                                              ? it->run_end + 1
                                              : s->len),
                             (PCRE2_SIZE)it->at, (uint32_t)it->options, md,
                             NULL);
            /* An empty match behind the bad byte is none of the text. */
            if (rc >= 0 &&
                pcre2_get_ovector_pointer(md)[0] > (PCRE2_SIZE)it->run_end) {
                rc = PCRE2_ERROR_NOMATCH;
            }
        }
        if (rc != PCRE2_ERROR_NOMATCH || it->run_end == s->len) {
            return rc;
        }
        it->at = next_run(s, it->run_end);
        if (it->at == s->len) {
            return rc;
        }
    }
}

/* The search of the walk it in a text with bad UTF-8: the run of valid UTF-8 at
   its place, then the rest of the text with the second form. The walk keeps the
   end of the run until it passes it, so all its searches look for it once. A
   run_end below 0 counts the searches of the second form since then. */
static int search_lenient(struct anti_matches *it, pcre2_match_data *md)
{
    const struct pattern *p = it->pattern;
    const struct anti_text *s = &it->subject;
    int64_t from = it->at;
    int rc;

    if (p->run_by_run && (it->options & RETRY) == 0) {
        return search_each_run(it, md);
    }
    if (it->run_end < from) {
        it->run_end = it->run_end < 0 ? it->run_end - 1 : -1;
        if ((it->options & RETRY) != 0 ||
            (p->in_runs && it->run_end < -SEARCHES_FIRST)) {
            it->run_end = valid_end(s, from);
        }
    }
    rc = search_run(p, s, from, it->run_end, it->options, md);
    if ((it->options & RETRY) != 0) {
        return rc == NO_RUN ? search_at_place(it, md) : rc;
    }
    if (rc != NO_RUN) {
        if (rc != PCRE2_ERROR_NOMATCH) {
            return rc;
        }
        from = next_run(s, it->run_end);
        if (from == s->len) {
            return rc;
        }
    }
    return pcre2_match(lenient_of((struct pattern *)(uintptr_t)p), s->ptr,
                       (PCRE2_SIZE)s->len, (PCRE2_SIZE)from,
                       (uint32_t)it->options, md, NULL);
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

/* Report a deleted text before a search with options reads it. The first
   search of a walk checks the text as UTF-8 and so reads all of it. A later
   one starts at the match before and may read to the end, and back to the start
   for a lookbehind. DESIGN: a text stands in one block, which goes back as a
   whole, so its two ends tell whether it was deleted since the first search. A
   check of every byte at each search would cost a walk the square of the
   length. */
static void reads_subject(const struct anti_text *s, int64_t options)
{
    if ((options & PCRE2_NO_UTF_CHECK) == 0) {
        reads(s->ptr, s->len);
    } else if (s->len > 0) {
        reads(s->ptr, 1);
        reads(s->ptr + s->len - 1, 1);
    }
}

/* DESIGN: a walk runs from the start of the text to its end, as PCRE2's
   demonstration program does. After an empty match the next search asks
   for a match at the same place that is not empty. Without one it steps a
   character on. The first search checks the text as UTF-8, and a later one
   skips the check, so a walk over a valid text reads it once. Where the first
   search finds bad UTF-8, the walk goes on with search_lenient, and each of its
   matches does. The second form of the pattern looks for the next place past bad
   bytes by itself. After an empty match search_at_place keeps it at its place,
   so the walk finds an empty match before the bad bytes as well. */
static int32_t advance(struct anti_matches *it, struct anti_match *out,
                       pcre2_match_data *md)
{
    const unsigned char *s = it->subject.ptr;
    int64_t length = it->subject.len;
    const PCRE2_SIZE *ov;
    int rc;

    for (;;) {
        if (it->at > length) {
            return NONE;
        }
        reads_subject(&it->subject, it->options);
        rc = (it->options & LENIENT) != 0
                 ? search_lenient(it, md)
                 : pcre2_match(code_of(it->pattern), s, (PCRE2_SIZE)length,
                               (PCRE2_SIZE)it->at, (uint32_t)it->options, md,
                               NULL);
        if (rc <= PCRE2_ERROR_UTF8_ERR1 && rc >= PCRE2_ERROR_UTF8_ERR21) {
            /* PCRE2 names the bad byte that it met. */
            it->options |= LENIENT;
            it->run_end = (int64_t)pcre2_get_startchar(md);
            continue;
        }
        if (rc >= 0) {
            break;
        }
        if (rc != PCRE2_ERROR_NOMATCH || (it->options & RETRY) == 0) {
            if (rc != PCRE2_ERROR_NOMATCH) {
                search_failed(rc);
            }
            it->at = length + 1;
            return NONE;
        }
        it->options =
            (it->options & ~(int64_t)RETRY) | PCRE2_NO_UTF_CHECK;
        it->at = next_character(it, it->at);
    }
    ov = pcre2_get_ovector_pointer(md);
    out->start = (int64_t)ov[0];
    out->end = (int64_t)ov[1];
    out->text = slice(&it->subject, out->start, out->end);
    out->pattern = it->pattern;
    out->subject = it->subject;
    out->from = it->at;
    out->options = it->options;
    out->run_end = it->run_end;
    /* A match starts at or after the place its search starts, since the
       search gives no match for a `\K` that a lookaround reaches. The next
       search starts at its end. */
    it->at = out->end;
    it->options = (it->options & LENIENT) | PCRE2_NO_UTF_CHECK |
                  (out->end == out->start ? RETRY : 0);
    return FOUND;
}

int32_t anti_rt_regex_next(struct anti_matches *it, struct anti_match *out)
{
    pcre2_match_data *md = match_data(it->pattern, 0);
    int32_t found = advance(it, out, md);

    pcre2_match_data_free(md);
    return found;
}

static int64_t group_count(const void *pattern)
{
    uint32_t count = 0;

    (void)pcre2_pattern_info(code_of(pattern), PCRE2_INFO_CAPTURECOUNT,
                             &count);
    return (int64_t)count;
}

/* The text of group n in the ovector ov of the match m. 0 for a group
   that took no part. */
static int32_t group_of(const struct anti_match *m, const PCRE2_SIZE *ov,
                        int64_t n, struct anti_text *out)
{
    if (ov[2 * n] == PCRE2_UNSET) {
        return NONE;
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
    unsigned char text[NAME_ROOM];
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
    if (pcre2_substring_nametable_scan(code_of(pattern), text,
                                       &first, &last) < 0) {
        return NO_GROUP;
    }
    (void)pcre2_pattern_info(code_of(pattern),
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
    int rc = NO_RUN;

    reads_subject(&m->subject, m->options);
    if ((m->options & LENIENT) != 0 && m->end <= m->run_end) {
        rc = search_run(m->pattern, &m->subject, m->from, m->run_end,
                        m->options, md);
    }
    if (rc == NO_RUN) {
        rc = pcre2_match(form_of(m->pattern, m->options), m->subject.ptr,
                         (PCRE2_SIZE)m->subject.len, (PCRE2_SIZE)m->from,
                         (uint32_t)m->options, md, NULL);
    }
    if (rc < 0) {
        search_failed(rc);
        anti_rt_trap("a search of a pattern found its match no longer");
    }
    return md;
}

/* DESIGN: a match holds the search that found it, not the places of its
   groups. It is so a value of fixed size that owns no memory. group runs
   that search again with room for every group. The search starts where
   the first one did with the same options, so it finds the same match. */
int32_t anti_rt_regex_group(const struct anti_match *m, int64_t n,
                            struct anti_text *out)
{
    pcre2_match_data *md;
    int32_t found;

    /* A program may write a literal of Match, whose handle is none. */
    if (m->pattern == NULL) {
        return NONE;
    }
    if (n == 0) {
        *out = m->text;
        return FOUND;
    }
    if (n < 0 || n > group_count(m->pattern)) {
        return NONE;
    }
    md = search_again(m);
    found = group_of(m, pcre2_get_ovector_pointer(md), n, out);
    pcre2_match_data_free(md);
    return found;
}

/* The group of m named by the length bytes at name, as
   anti_rt_regex_group gives one by its number. */
int32_t anti_rt_regex_group_named(const struct anti_match *m,
                                  const unsigned char *name, int64_t length,
                                  struct anti_text *out)
{
    pcre2_match_data *md;
    const PCRE2_SIZE *ov;
    int64_t number;
    int32_t found;

    /* As anti_rt_regex_group says. */
    if (m->pattern == NULL) {
        return NONE;
    }
    md = search_again(m);
    ov = pcre2_get_ovector_pointer(md);
    number = named_group(m->pattern, ov, name, length);
    found = number == NO_GROUP ? NONE : group_of(m, ov, number, out);
    pcre2_match_data_free(md);
    return found;
}

static void put(const struct anti_sink *out, const unsigned char *bytes,
                int64_t length)
{
    struct anti_text text;

    if (length <= 0) {
        return;
    }
    text.ptr = bytes;
    text.len = length;
    out->table->write(out->object, text);
}

/* Write the template with the groups of the match m, whose ovector ov
   holds every group. */
static void expand(const struct anti_sink *out, const struct anti_match *m,
                   const PCRE2_SIZE *ov, const struct anti_text *template)
{
    struct anti_rt_piece piece;
    struct anti_text group;
    int64_t offset = 0;
    int64_t number;

    reads(template->ptr, template->len);
    while (anti_rt_regex_piece(template->ptr, template->len, &offset,
                               &piece)) {
        const unsigned char *bytes = template->ptr + piece.start;
        if (piece.kind == ANTI_RT_PIECE_TEXT) {
            put(out, bytes, piece.length);
            continue;
        }
        number = piece.kind == ANTI_RT_PIECE_NUMBER
                     ? piece.number
                     : named_group(m->pattern, ov, bytes, piece.length);
        if (number >= 0 && number <= group_count(m->pattern) &&
            group_of(m, ov, number, &group)) {
            put(out, group.ptr, group.len);
        }
    }
}

/* Write the text of the walk it into the sink at out with each match
   replaced by the template. The groups of every match come from the
   search itself, whose match data has room for all of them. A search
   that reaches a limit is the last, and the text after the match before
   it goes out as it is. */
void anti_rt_regex_replace(struct anti_matches *it,
                           const struct anti_sink *out,
                           const struct anti_text *template)
{
    struct anti_match m;
    pcre2_match_data *md = match_data(it->pattern, 1);
    int64_t rest = 0;

    while (advance(it, &m, md)) {
        put(out, it->subject.ptr + rest, m.start - rest);
        expand(out, &m, pcre2_get_ovector_pointer(md), template);
        rest = m.end;
    }
    pcre2_match_data_free(md);
    put(out, it->subject.ptr + rest, it->subject.len - rest);
}
