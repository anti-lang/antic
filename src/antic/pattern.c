/* Checks a pattern literal. It compiles the pattern through the PCRE2
   wrapper of the runtime, so the checker reaches the runtime through this
   file alone. It also looks for the verbs that PCRE2 may lose. */

#include "pattern.h"

#include <stdint.h>
#include <string.h>

#include "../rt/regex.h"
#include "alloc.h"

/* The 8-bit library, linked statically, as src/native/ builds it. */
#define PCRE2_CODE_UNIT_WIDTH 8
#define PCRE2_STATIC
#include <pcre2.h>

_Static_assert(ANTI_PATTERN_MESSAGE == ANTI_RT_REGEX_REFUSAL_ROOM,
               "a refusal of the runtime fits the message of the checker");

bool pattern_compiles(const char *bytes, size_t length, size_t *offset,
                      char *message, size_t room)
{
    int32_t code = 0;
    int64_t at = 0;
    void *compiled = anti_rt_regex_compile((const unsigned char *)bytes,
                                           (int64_t)length, &code, &at);

    if (compiled != NULL) {
        anti_rt_regex_free(compiled);
        return true;
    }
    *offset = (size_t)at;
    (void)anti_rt_regex_refusal_into(code, at, (unsigned char *)message,
                                     (int64_t)room);
    return false;
}

/* What an item of a pattern is to a verb. */
enum item_kind {
    ITEM_ACCEPT,
    ITEM_THEN,
    ITEM_CUTS,  /* a `(*PRUNE)`, a `(*SKIP)` or a `(*COMMIT)` */
    ITEM_KEEPS, /* a group that stays on the frames of PCRE2 when it ends */
    ITEM_CALL,  /* a call of a group */
    ITEM_KINDS
};

#define KEEPS(opening) {opening, "the lookaround `" opening "`", ITEM_KEEPS}
#define SCAN(opening) {opening, "the group `" opening "`", ITEM_KEEPS}
#define CALL(opening) {opening, "a call of a group", ITEM_CALL}
#define NUMBER(digit) CALL("(?" digit), CALL("(?-" digit)

/* The start of each item, and what the warning calls it. */
static const struct {
    const char *opening;
    const char *text;
    enum item_kind kind;
} FORMS[] = {
    {"(*ACCEPT", "(*ACCEPT)", ITEM_ACCEPT},
    {"(*THEN", "(*THEN)", ITEM_THEN},
    {"(*PRUNE", "(*PRUNE)", ITEM_CUTS},
    {"(*SKIP", "(*SKIP)", ITEM_CUTS},
    {"(*COMMIT", "(*COMMIT)", ITEM_CUTS},
    KEEPS("(?="), KEEPS("(?<="), KEEPS("(?*"), KEEPS("(?<*"),
    KEEPS("(*pla:"), KEEPS("(*plb:"), KEEPS("(*napla:"), KEEPS("(*naplb:"),
    KEEPS("(*positive_lookahead:"), KEEPS("(*positive_lookbehind:"),
    KEEPS("(*non_atomic_positive_lookahead:"),
    KEEPS("(*non_atomic_positive_lookbehind:"),
    SCAN("(*scs:"), SCAN("(*scan_substring:"),
    CALL("(?R"), CALL("(?&"), CALL("(?P>"), CALL("\\g<"), CALL("\\g'"),
    CALL("(?+"), CALL("(?0"), NUMBER("1"), NUMBER("2"), NUMBER("3"),
    NUMBER("4"), NUMBER("5"), NUMBER("6"), NUMBER("7"), NUMBER("8"),
    NUMBER("9"),
};

struct items {
    const char *bytes;
    size_t size;
    const char *text[ITEM_KINDS]; /* of the first item of each kind */
    size_t at[ITEM_KINDS];
    bool condition; /* the item before is the `(?` of `(?(?=a)b|c)` */
    bool bar;       /* a `|` */
    bool repeats;   /* a group repeats */
};

static bool holds(const char *bytes, size_t length, const char *part)
{
    size_t n = strlen(part);
    size_t i;

    for (i = 0; i + n <= length; i++) {
        if (memcmp(bytes + i, part, n) == 0) {
            return true;
        }
    }
    return false;
}

/* Take one item. A letter of quoted text is an item of its own and reads as no
   verb. A quoted `|` or `)` counts, which costs a needless warning at most. */
static int take_item(pcre2_callout_enumerate_block *block, void *data)
{
    struct items *items = data;
    const char *item = items->bytes + block->pattern_position;
    /* PCRE2 gives the end of `a(?)` a place there and a length past it. */
    size_t length = block->pattern_position < items->size
                        ? block->next_item_length
                        : 0;
    size_t i;

    for (i = 0; i < sizeof FORMS / sizeof FORMS[0]; i++) {
        enum item_kind kind = FORMS[i].kind;
        size_t n = strlen(FORMS[i].opening);

        if (length < n || memcmp(item, FORMS[i].opening, n) != 0) {
            continue;
        }
        /* The lookaround of a condition leaves the frames when it ends. */
        if (items->text[kind] == NULL &&
            !(kind == ITEM_KEEPS && items->condition)) {
            items->text[kind] = FORMS[i].text;
            items->at[kind] = block->pattern_position;
        }
    }
    items->bar |= length > 0 && item[0] == '|';
    /* What follows a `)` in its item is a repeat, a blank or a comment. */
    items->repeats |= length > 1 && item[0] == ')' && item[1] != '?';
    items->condition = length == 2 && memcmp(item, "(?", 2) == 0;
    return 0;
}

/* Read the items of the pattern. The callouts may take a long pattern past the
   limit of PCRE2, which then gives no items. */
static void read_items(struct items *items, size_t length)
{
    int error = 0;
    PCRE2_SIZE stop = 0;
    pcre2_code *code = pcre2_compile((PCRE2_SPTR)items->bytes, length,
                                     PCRE2_UTF | PCRE2_AUTO_CALLOUT, &error,
                                     &stop, NULL);

    if (code == NULL) {
        if (error == PCRE2_ERROR_HEAP_FAILED) {
            alloc_out_of_memory();
        }
        return;
    }
    (void)pcre2_callout_enumerate(code, take_item, items);
    pcre2_code_free(code);
}

/* DESIGN: a pattern that holds a verb beside something that may take it gets
   the warning `pattern-verb`, by Eddie's answer of 2026-12-25.
   docs/audit/tests-findings.md holds the defects, T1671, T1672, T1700 and T1702.
   The rule asks which items the pattern holds and not how they nest, since that
   takes much code for rare verbs. The first verb with such an item gets it. */
bool pattern_doubtful_verb(const char *bytes, size_t length,
                           struct pattern_verb *found)
{
    struct items items = {.bytes = bytes, .size = length};
    const char **text = items.text;
    const char *beside[ITEM_KEEPS]; /* what each verb stands beside */
    size_t i;

    found->verb = NULL;
    if (!holds(bytes, length, "(*ACCEPT") && !holds(bytes, length, "(*THEN") &&
        !holds(bytes, length, "(*PRUNE") && !holds(bytes, length, "(*SKIP") &&
        !holds(bytes, length, "(*COMMIT")) {
        return false;
    }
    read_items(&items, length);
    beside[ITEM_ACCEPT] = text[ITEM_KEEPS];
    beside[ITEM_CUTS] = text[ITEM_CALL];
    beside[ITEM_THEN] =
        text[ITEM_KEEPS] != NULL ? text[ITEM_KEEPS] : text[ITEM_CALL];
    if (beside[ITEM_THEN] == NULL && items.repeats && items.bar) {
        beside[ITEM_THEN] = "a `|` and a repeated group";
    }
    for (i = 0; i < ITEM_KEEPS; i++) {
        if (text[i] != NULL && beside[i] != NULL &&
            (found->verb == NULL || items.at[i] < found->offset)) {
            found->offset = items.at[i];
            found->verb = text[i];
            found->beside = beside[i];
        }
    }
    return found->verb != NULL;
}
