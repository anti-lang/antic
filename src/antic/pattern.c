/* Checks a pattern literal. It compiles the pattern through the PCRE2
   wrapper of the runtime, numbers its groups, and reads it into a tree
   for the least length of a match. It also reads the pieces of a
   replacement template as the runtime does, so the checker reaches the
   runtime through this file alone. */

#include "pattern.h"

#include <stdint.h>
#include <string.h>

#include "../rt/regex.h"
#include "alloc.h"
#include "arena.h"
#include "text.h"

/* The pattern of length bytes compiled by PCRE2, as a byte pattern when
   bytes_mode holds. The caller owns the handle and gives it to
   anti_rt_regex_free. NULL when it does not compile, with *code the error
   of PCRE2 and *at the byte it names. */
static void *compile(const char *bytes, size_t length, bool bytes_mode,
                     int32_t *code, int64_t *at)
{
    return bytes_mode
               ? anti_rt_regex_compile_bytes((const unsigned char *)bytes,
                                             (int64_t)length, code, at)
               : anti_rt_regex_compile((const unsigned char *)bytes,
                                       (int64_t)length, code, at);
}

bool pattern_compiles(const char *bytes, size_t length, bool bytes_mode,
                      size_t *offset, char *message, size_t room)
{
    unsigned char text[ANTI_RT_REGEX_MESSAGE_ROOM];
    int32_t code = 0;
    int64_t at = 0;
    void *compiled = compile(bytes, length, bytes_mode, &code, &at);

    if (compiled != NULL) {
        anti_rt_regex_free(compiled);
        return true;
    }
    anti_rt_regex_message_into(code, text, sizeof text);
    *offset = (size_t)at;
    /* R-1 of docs/v2-spec.md gives this one in words of its own. */
    if (strcmp((const char *)text, "missing closing parenthesis") == 0) {
        text_format(message, room, "the pattern misses a closing parenthesis");
    } else {
        text_format(message, room, "malformed pattern: %s",
                    (const char *)text);
    }
    return false;
}

int64_t pattern_group_count(const char *bytes, size_t length,
                            bool bytes_mode)
{
    int32_t code = 0;
    int64_t at = 0;
    void *compiled = compile(bytes, length, bytes_mode, &code, &at);
    int64_t count;

    if (compiled == NULL) {
        return 0;
    }
    count = anti_rt_regex_group_count(compiled);
    anti_rt_regex_free(compiled);
    return count;
}

int64_t pattern_group_number(const char *bytes, size_t length,
                             bool bytes_mode, const char *name,
                             size_t name_length)
{
    int32_t code = 0;
    int64_t at = 0;
    void *compiled = compile(bytes, length, bytes_mode, &code, &at);
    int64_t number;

    if (compiled == NULL) {
        return -1;
    }
    number = anti_rt_regex_group_number(
        compiled, (const unsigned char *)name, (int64_t)name_length);
    anti_rt_regex_free(compiled);
    return number;
}

/* The least length of a match or a group is counted on a tree of the
   pattern. A character and a class count alike, so the tree holds which
   bytes neither matches. */

enum node_kind { NODE_CHAR, NODE_EMPTY, NODE_CAT, NODE_ALT, NODE_GROUP,
                 NODE_REPEAT };

struct node {
    enum node_kind kind;
    struct node **children;
    size_t count;
    size_t room;
    bool zero_width;            /* a lookaround, which consumes no text */
    /* A backreference or a call, which may be empty. A condition,
       `(?(...)yes|no)`. The number of a capturing group, or 0. */
    bool unknown;
    bool conditional;
    int64_t capture;
    int64_t min;                /* NODE_REPEAT */
};

struct reader {
    const unsigned char *s;
    size_t n;
    size_t pos;
    struct arena *arena;
    bool extended;              /* `(?x)` */
    int64_t groups;             /* the capturing groups opened so far */
    bool unsure;                /* `(?|`, `(?n)`, `\K` or `(*ACCEPT)`: no least
                                   length */
};

static bool is_digit(unsigned c)
{
    return c >= '0' && c <= '9';
}

/* Whether `\` and the byte c name a set of characters, `\d` and the
   rest. */
static bool names_set(unsigned c)
{
    return c != 0 && strchr("dDwWsShHvV", (int)c) != NULL;
}

static int peek(const struct reader *r, size_t ahead)
{
    return r->pos + ahead < r->n ? r->s[r->pos + ahead] : -1;
}

/* Step over one character, all the bytes of its UTF-8 form. */
static void skip_char(struct reader *r)
{
    unsigned c = r->s[r->pos++];

    if (c >= 0x80) {
        while (r->pos < r->n && (r->s[r->pos] & 0xC0) == 0x80) {
            r->pos++;
        }
    }
}

/* Step to the byte after the first close at or after the position, or to
   the end. */
static void skip_past(struct reader *r, int close)
{
    while (r->pos < r->n && r->s[r->pos] != close) {
        r->pos++;
    }
    if (r->pos < r->n) {
        r->pos++;
    }
}

/* A node of the kind, with no children. The arena of the reader owns it,
   and the reader frees every node at once. */
static struct node *new_node(struct reader *r, enum node_kind kind)
{
    struct node *n = arena_alloc(r->arena, sizeof *n);

    n->kind = kind;
    return n;
}

static void add_child(struct reader *r, struct node *parent,
                      struct node *child)
{
    if (parent->count == parent->room) {
        size_t room = parent->room == 0 ? 4 : 2 * parent->room;
        struct node **grown =
            arena_alloc(r->arena, alloc_product(room, sizeof *grown));
        if (parent->count > 0) {
            memcpy(grown, parent->children,
                   parent->count * sizeof *grown);
        }
        parent->children = grown;
        parent->room = room;
    }
    parent->children[parent->count++] = child;
}

/* Whitespace and `#` comments under `(?x)`. */
static void skip_extended(struct reader *r)
{
    while (r->extended && r->pos < r->n) {
        int c = peek(r, 0);
        if (c == ' ' || (c >= '\t' && c <= '\r')) {
            r->pos++;
        } else if (c == '#') {
            skip_past(r, '\n');
        } else {
            return;
        }
    }
}

static struct node *parse_alt(struct reader *r);

static void skip_spaces(struct reader *r)
{
    while (peek(r, 0) == ' ') {
        r->pos++;
    }
}

/* The value of up to nine digits at the position, or -1. */
static int64_t read_number(struct reader *r)
{
    int64_t value = 0;
    int digits = 0;

    while (digits < 9 && peek(r, 0) >= 0 &&
           is_digit((unsigned)peek(r, 0))) {
        value = value * 10 + (peek(r, 0) - '0');
        r->pos++;
        digits++;
    }
    return digits > 0 ? value : -1;
}

/* Step over the hex or octal digits of an escape, `\x{...}`, `\xhh`,
   `\o{...}` and `\0oo`. As PCRE2 reads them, two digits at most follow
   `\x` and `\0` without braces, so `\0777` is `\077` and then `7`. `\o`
   takes its braces always. */
static void skip_code(struct reader *r, unsigned kind)
{
    unsigned base = kind == 'x' ? 16 : 8;
    int digits = 0;

    if (kind != '0' && peek(r, 0) == '{') {
        skip_past(r, '}');
        return;
    }
    while (peek(r, 0) >= 0 && digits < 2) {
        unsigned c = (unsigned)peek(r, 0);
        unsigned lower = c | 0x20;
        unsigned d = is_digit(c)                     ? c - '0'
                     : lower >= 'a' && lower <= 'f' ? lower - 'a' + 10
                                                    : 99;
        if (d >= base) {
            break;
        }
        r->pos++;
        digits++;
    }
}

/* Step over one character of a class, after a `\` or as itself. Returns
   false when the escape named a set, which starts no range. */
static bool class_char(struct reader *r)
{
    unsigned e;

    if (peek(r, 0) != '\\') {
        skip_char(r);
        return true;
    }
    r->pos++;
    if (r->pos >= r->n) {
        return true;
    }
    e = r->s[r->pos++];
    if (names_set(e)) {
        return false;
    }
    switch (e) {
    case 'p':
    case 'P':
        if (peek(r, 0) == '{') {
            skip_past(r, '}');
        } else if (r->pos < r->n) {
            r->pos++;
        }
        return false;
    case 'x':
    case 'o':
    case '0':
        skip_code(r, e);
        return true;
    case 'c':
        r->pos += r->pos < r->n ? 1 : 0;
        return true;
    default:
        if (e >= 0x80) {
            r->pos--;
            skip_char(r);
        }
        return true;
    }
}

/* Whether a POSIX class name starts at name, the byte after its `[:`.
   Then *end is the position of its `:]`. As PCRE2 reads it, a `]` or a
   second `[:` before the `:]` means the `[` is a character of the class,
   and `\]` and `\\` are skipped as one. */
static bool posix_end(const struct reader *r, size_t name, size_t *end)
{
    size_t i;

    for (i = name; i < r->n; i++) {
        unsigned char c = r->s[i];
        unsigned char next = i + 1 < r->n ? r->s[i + 1] : 0;
        if (c == '\\' && (next == ']' || next == '\\')) {
            i++;
        } else if ((c == '[' && next == ':') || c == ']') {
            return false;
        } else if (c == ':' && next == ']') {
            *end = i;
            return true;
        }
    }
    return false;
}

/* `[...]`, from the byte after the `[`. */
static struct node *parse_class(struct reader *r)
{
    bool first = true;
    size_t end;

    if (peek(r, 0) == '^') {
        r->pos++;
    }
    while (r->pos < r->n) {
        if (peek(r, 0) == ']' && !first) {
            r->pos++;
            break;
        }
        first = false;
        if (peek(r, 0) == '[' && peek(r, 1) == ':' &&
            posix_end(r, r->pos + 2, &end)) {
            r->pos = end + 2;
            continue;
        }
        if (peek(r, 0) == '\\' && peek(r, 1) == 'Q') {
            r->pos += 2;
            while (r->pos < r->n &&
                   !(peek(r, 0) == '\\' && peek(r, 1) == 'E')) {
                skip_char(r);
            }
            r->pos = r->pos + 2 <= r->n ? r->pos + 2 : r->n;
            continue;
        }
        if (class_char(r) && peek(r, 0) == '-' && peek(r, 1) >= 0 &&
            peek(r, 1) != ']') {
            r->pos++;
            (void)class_char(r);
        }
    }
    return new_node(r, NODE_CHAR);
}

/* A backreference or a call of a group, whose length this reader does not
   follow, so it counts as empty. */
static struct node *unknown_text(struct reader *r)
{
    struct node *n = new_node(r, NODE_CHAR);

    n->unknown = true;
    return n;
}

/* An escape outside a class, from the byte after the `\`. Returns NULL
   for `\E`, which matches nothing and is no atom. */
static struct node *parse_escape(struct reader *r, size_t start)
{
    struct node *n;
    unsigned e;
    int c;

    if (r->pos >= r->n) {
        return new_node(r, NODE_CHAR);
    }
    e = r->s[r->pos];
    switch (e) {
    case 'b': case 'B': case 'A': case 'Z': case 'z': case 'G': case 'K':
        r->unsure = r->unsure || e == 'K';
        r->pos++;
        return new_node(r, NODE_EMPTY);
    case 'E':
        r->pos++;
        return NULL;
    case 'Q':
        r->pos++;
        n = new_node(r, NODE_CAT);
        while (r->pos < r->n &&
               !(peek(r, 0) == '\\' && peek(r, 1) == 'E')) {
            skip_char(r);
            add_child(r, n, new_node(r, NODE_CHAR));
        }
        r->pos = r->pos + 2 <= r->n ? r->pos + 2 : r->n;
        return n;
    case 'N': case 'R': case 'X': case 'C':
        r->pos++;
        return new_node(r, NODE_CHAR);
    case 'g': case 'k':
        r->pos++;
        c = peek(r, 0);
        if (c == '{' || c == '<' || c == '\'') {
            /* The closing quote is the one after the opening quote, by T474
               of docs/audit/tests-findings.md. */
            r->pos++;
            skip_past(r, c == '{' ? '}' : c == '<' ? '>' : '\'');
        } else {
            if (c == '-' || c == '+') {
                r->pos++;
            }
            (void)read_number(r);
        }
        return unknown_text(r);
    default:
        break;
    }
    if (e >= '1' && e <= '9') {
        (void)read_number(r);
        return unknown_text(r);
    }
    /* The escape of one character reads as it does in a class. */
    r->pos = start;
    (void)class_char(r);
    return new_node(r, NODE_CHAR);
}

/* The names of the assertion that scans what a group took, `(*scs:(1)...)`.
   A list of groups in parentheses follows the `:`. */
static bool substring_name(const unsigned char *name, size_t length)
{
    return (length == 3 && memcmp(name, "scs", 3) == 0) ||
           (length == 14 && memcmp(name, "scan_substring", 14) == 0);
}

/* The names of the alphabetic assertions that consume no text. */
static bool lookaround_name(const unsigned char *name, size_t length)
{
    static const char *const names[] = {
        "pla", "plb", "nla", "nlb", "napla", "naplb", "positive_lookahead",
        "negative_lookahead", "positive_lookbehind", "negative_lookbehind",
        "non_atomic_positive_lookahead", "non_atomic_positive_lookbehind"
    };
    size_t i;

    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (strlen(names[i]) == length &&
            memcmp(names[i], name, length) == 0) {
            return true;
        }
    }
    return substring_name(name, length);
}

/* Whether name, before the `:` of `(*name:`, opens a group whose text
   after the `:` is pattern: an atomic group, an assertion or a script run.
   Every other name there is a verb, as `(*MARK:abc)`, whose text up to
   the `)` is its argument and matches nothing, by T318 of
   docs/audit/tests-findings.md. */
static bool group_name(const unsigned char *name, size_t length)
{
    static const char *const names[] = {
        "atomic", "sr", "script_run", "asr", "atomic_script_run"
    };
    size_t i;

    if (lookaround_name(name, length)) {
        return true;
    }
    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (strlen(names[i]) == length &&
            memcmp(names[i], name, length) == 0) {
            return true;
        }
    }
    return false;
}

/* The body of a group up to its `)`, under the flags of the group, which
   end with it. */
static struct node *group_body(struct reader *r, struct node *group)
{
    bool extended = r->extended;

    add_child(r, group, parse_alt(r));
    if (peek(r, 0) == ')') {
        r->pos++;
    }
    r->extended = extended;
    return group;
}

/* Read the letters of `(?i)` or `(?i-x:` up to the `)` or the `:`, and
   apply them. Returns the byte that ended them. */
static int read_flags(struct reader *r)
{
    bool on = true;

    while (r->pos < r->n && peek(r, 0) != ')' && peek(r, 0) != ':') {
        int c = peek(r, 0);
        if (c == '-') {
            on = false;
        } else if (c == '^') {
            r->extended = false;
        } else if (c == 'x') {
            r->extended = on;
        } else if (c == 'n') {
            r->unsure = true;
        }
        r->pos++;
    }
    return peek(r, 0);
}

/* A group that starts `(*`, from the `*`: a named group such as
   `(*atomic:` or a verb such as `(*FAIL)` or `(*MARK:abc)`, which matches
   no text. */
static struct node *verb_group(struct reader *r, struct node *group)
{
    size_t name = r->pos + 1;
    size_t end = name;

    while (end < r->n && r->s[end] != ':' && r->s[end] != ')') {
        end++;
    }
    /* `(*ACCEPT)` ends the match where it stands, so the text after it
       may stand in no match, and the reader gives no least length, by
       T319 of docs/audit/tests-findings.md. */
    if (end - name == 6 && memcmp(r->s + name, "ACCEPT", 6) == 0) {
        r->unsure = true;
    }
    if (end < r->n && r->s[end] == ':' &&
        group_name(r->s + name, end - name)) {
        group->zero_width = lookaround_name(r->s + name, end - name);
        r->pos = end + 1;
        if (substring_name(r->s + name, end - name)) {
            skip_past(r, ')');
        }
        return group_body(r, group);
    }
    r->pos = end;
    skip_past(r, ')');
    group->kind = NODE_EMPTY;
    return group;
}

/* Step past the `)` of a recursion or a call, whose list of groups stands
   in parentheses of its own, `(?1(2))`. */
static void skip_call(struct reader *r)
{
    int depth = 1;

    while (r->pos < r->n && depth > 0) {
        int c = peek(r, 0);
        depth += c == '(' ? 1 : c == ')' ? -1 : 0;
        r->pos++;
    }
}

/* The rest of a group after `(?` that no letter of parse_group takes, from
   the byte `c`: a recursion or a call, which this reader does not follow,
   or flags. Returns NULL for flags that apply to the rest of the enclosing
   group. */
static struct node *flag_group(struct reader *r, struct node *group, int c)
{
    bool extended = r->extended;

    if (c == 'R' || c == '&' || (c >= 0 && is_digit((unsigned)c)) ||
        ((c == '+' || c == '-') && peek(r, 1) >= 0 &&
         is_digit((unsigned)peek(r, 1)))) {
        skip_call(r);
        return unknown_text(r);
    }
    if (read_flags(r) == ')') {
        /* The flags hold to the end of the enclosing group. */
        r->pos++;
        return NULL;
    }
    r->pos++;
    group_body(r, group);
    r->extended = extended;
    return group;
}

/* Skip the argument of a callout, from the byte after `(?C`: a number, or
   a string between delimiters, where a doubled delimiter stands for
   itself and `{` closes with `}`, as PCRE2 reads it. A `)` inside the
   string ends no group, by T320 of docs/audit/tests-findings.md. */
static void skip_callout(struct reader *r)
{
    int open = peek(r, 0);
    int close = open == '{' ? '}' : open;

    if (open <= 0 || strchr("`'\"^%#${", open) == NULL) {
        return;
    }
    r->pos++;
    while (r->pos < r->n) {
        if (r->s[r->pos] != close) {
            r->pos++;
        } else if (r->pos + 1 < r->n && r->s[r->pos + 1] == close) {
            r->pos += 2;
        } else {
            r->pos++;
            return;
        }
    }
}

/* A group, from the byte after its `(`. Returns NULL for a comment and
   for flags that apply to the rest of the enclosing group. */
static struct node *parse_group(struct reader *r)
{
    struct node *group = new_node(r, NODE_GROUP);
    int c = peek(r, 0);

    if (c == '*') {
        return verb_group(r, group);
    }
    if (c != '?') {
        group->capture = ++r->groups;
        return group_body(r, group);
    }
    r->pos++;
    c = peek(r, 0);
    switch (c) {
    case ':':
    case '|':
        r->unsure = r->unsure || c == '|';
        r->pos++;
        return group_body(r, group);
    case '>':
        r->pos++;
        return group_body(r, group);
    /* `(?*...)` and `(?<*...)` are the lookarounds that are not atomic,
       by T477 of docs/audit/tests-findings.md. */
    case '=':
    case '!':
    case '*':
        r->pos++;
        group->zero_width = true;
        return group_body(r, group);
    case '<':
        if (peek(r, 1) == '=' || peek(r, 1) == '!' || peek(r, 1) == '*') {
            r->pos += 2;
            group->zero_width = true;
            return group_body(r, group);
        }
        group->capture = ++r->groups;
        skip_past(r, '>');
        return group_body(r, group);
    case '\'':
        group->capture = ++r->groups;
        r->pos++;
        skip_past(r, '\'');
        return group_body(r, group);
    case 'P':
        if (peek(r, 1) == '<') {
            group->capture = ++r->groups;
            skip_past(r, '>');
            return group_body(r, group);
        }
        skip_call(r);
        return unknown_text(r);
    case '#':
        skip_past(r, ')');
        return NULL;
    case 'C':
        r->pos++;
        skip_callout(r);
        skip_past(r, ')');
        group->kind = NODE_EMPTY;
        return group;
    case '(': {
        /* A condition, which the engine tests and which consumes no
           text, then the branches. */
        int depth = 0;
        while (r->pos < r->n) {
            int d = peek(r, 0);
            r->pos++;
            if (d == '\\') {
                r->pos++;
            } else if (d == '(') {
                depth++;
            } else if (d == ')' && --depth == 0) {
                break;
            }
        }
        group->conditional = true;
        return group_body(r, group);
    }
    case '[':
        /* A class of set operations, which this reader does not follow. */
        while (r->pos + 1 < r->n &&
               !(peek(r, 0) == ']' && peek(r, 1) == ')')) {
            r->pos++;
        }
        r->pos = r->pos + 2 <= r->n ? r->pos + 2 : r->n;
        return new_node(r, NODE_CHAR);
    default:
        break;
    }
    return flag_group(r, group, c);
}

static struct node *parse_atom(struct reader *r)
{
    size_t start = r->pos;
    int c = peek(r, 0);

    r->pos++;
    switch (c) {
    case '(':
        return parse_group(r);
    case '[':
        return parse_class(r);
    case '\\':
        return parse_escape(r, start);
    case '^':
    case '$':
        return new_node(r, NODE_EMPTY);
    default:
        r->pos = start;
        skip_char(r);
        return new_node(r, NODE_CHAR);
    }
}

/* Step over what matches nothing and is no item: blanks and comments
   under `(?x)`, `(?#...)`, `\E` and `\Q\E`. */
static void skip_nothing(struct reader *r)
{
    for (;;) {
        skip_extended(r);
        if (peek(r, 0) == '(' && peek(r, 1) == '?' && peek(r, 2) == '#') {
            skip_past(r, ')');
        } else if (peek(r, 0) == '\\' && peek(r, 1) == 'E') {
            r->pos += 2;
        } else if (peek(r, 0) == '\\' && peek(r, 1) == 'Q' &&
                   peek(r, 2) == '\\' && peek(r, 3) == 'E') {
            r->pos += 4;
        } else {
            return;
        }
    }
}

/* A quantifier after atom, or atom itself when none follows. PCRE2 takes
   one past what matches nothing, `a(?#c)?`, by T476 of
   docs/audit/tests-findings.md. */
static struct node *parse_repeat(struct reader *r, struct node *atom)
{
    size_t at = r->pos;
    int64_t min;
    struct node *n;

    skip_nothing(r);
    switch (peek(r, 0)) {
    case '*':
    case '?':
        min = 0;
        r->pos++;
        break;
    case '+':
        min = 1;
        r->pos++;
        break;
    case '{':
        r->pos++;
        skip_spaces(r);
        min = read_number(r);
        skip_spaces(r);
        if (peek(r, 0) == ',') {
            r->pos++;
            skip_spaces(r);
            if (read_number(r) >= 0 && min < 0) {
                min = 0;
            }
            skip_spaces(r);
        }
        if (min < 0 || peek(r, 0) != '}') {
            /* No quantifier: the `{` is a character. */
            r->pos = at;
            return atom;
        }
        r->pos++;
        break;
    default:
        r->pos = at;
        return atom;
    }
    n = new_node(r, NODE_REPEAT);
    n->min = min;
    /* A possessive or a lazy repeat takes as little text. PCRE2 takes its
       `+` or `?` past what matches nothing as well, `a+(?#c)?`. */
    skip_nothing(r);
    if (peek(r, 0) == '+' || peek(r, 0) == '?') {
        r->pos++;
    }
    add_child(r, n, atom);
    return n;
}

static struct node *parse_cat(struct reader *r)
{
    struct node *cat = new_node(r, NODE_CAT);

    for (;;) {
        struct node *atom;
        skip_extended(r);
        if (r->pos >= r->n || peek(r, 0) == '|' || peek(r, 0) == ')') {
            break;
        }
        atom = parse_atom(r);
        if (atom == NULL) {
            continue;
        }
        /* DESIGN: a quantifier after `\Q...\E` repeats the last quoted
           character, as PCRE2 reads it, so the characters before it stand
           in the sequence. `\Q` is the one atom that gives a sequence.
           T291 of docs/audit/tests-findings.md. */
        if (atom->kind == NODE_CAT && atom->count > 0) {
            size_t i;
            for (i = 0; i + 1 < atom->count; i++) {
                add_child(r, cat, atom->children[i]);
            }
            atom = atom->children[atom->count - 1];
        }
        for (;;) {
            struct node *repeat = parse_repeat(r, atom);
            if (repeat == atom) {
                break;
            }
            atom = repeat;
        }
        add_child(r, cat, atom);
    }
    return cat;
}

static struct node *parse_alt(struct reader *r)
{
    struct node *first = parse_cat(r);
    struct node *alt;

    if (peek(r, 0) != '|') {
        return first;
    }
    alt = new_node(r, NODE_ALT);
    add_child(r, alt, first);
    while (peek(r, 0) == '|') {
        r->pos++;
        add_child(r, alt, parse_cat(r));
    }
    return alt;
}

/* DESIGN: a least count stops at LEAST_CAP, far below the range of
   int64_t, so the product of a repeat and the sum of a sequence are
   taken against the cap before they are formed. The reader counts in
   int64_t on every target, so a count does not depend on the width of
   a `long`, by S303 of docs/audit/summary.md. */
#define LEAST_CAP (INT64_C(1) << 30)

/* The value of n times each, capped at LEAST_CAP. */
static int64_t times(int64_t n, int64_t each)
{
    if (n == 0 || each == 0) {
        return 0;
    }
    return n > LEAST_CAP / each ? LEAST_CAP : n * each;
}

/* The fewest characters n can match. A character is one byte at least,
   so the count is a least count of bytes as well. */
static int64_t least(const struct node *n)
{
    int64_t total;
    int64_t one;
    size_t i;

    switch (n->kind) {
    case NODE_CHAR:
        return n->unknown ? 0 : 1;
    case NODE_EMPTY:
        return 0;
    case NODE_CAT:
        total = 0;
        for (i = 0; i < n->count; i++) {
            one = least(n->children[i]);
            total = one > LEAST_CAP - total ? LEAST_CAP : total + one;
        }
        return total;
    case NODE_ALT:
        total = -1;
        for (i = 0; i < n->count; i++) {
            one = least(n->children[i]);
            total = total < 0 || one < total ? one : total;
        }
        return total < 0 ? 0 : total;
    case NODE_GROUP:
        if (n->zero_width || n->count == 0) {
            return 0;
        }
        /* A condition with one branch may match nothing. */
        if (n->conditional && n->children[0]->kind != NODE_ALT) {
            return 0;
        }
        return least(n->children[0]);
    case NODE_REPEAT:
        return times(n->min, least(n->children[0]));
    }
    return 0;
}

static const struct node *find_group(const struct node *n, int64_t group)
{
    const struct node *found;
    size_t i;

    if (n->kind == NODE_GROUP && n->capture == group) {
        return n;
    }
    for (i = 0; i < n->count; i++) {
        if ((found = find_group(n->children[i], group)) != NULL) {
            return found;
        }
    }
    return NULL;
}

/* DESIGN: the fit rule of `patch` asks, for a pattern literal, whether
   `with` fits every span a match can give. The reader answers with the
   fewest bytes the group can match. A backreference or a call counts as
   empty, and a branch reset, `(?n)`, `\K` and `(*ACCEPT)` give no answer
   at all, so the count is 0 and only an empty `with` fits. Counting too
   few can refuse a call that would have fit, and never passes one that
   cannot. */
int64_t pattern_least_bytes(const char *bytes, size_t length,
                            int64_t group)
{
    struct arena arena = {0};
    struct reader r;
    const struct node *root;
    const struct node *n;
    int64_t count = 0;

    memset(&r, 0, sizeof r);
    r.s = (const unsigned char *)bytes;
    r.n = length;
    r.arena = &arena;
    root = parse_alt(&r);
    n = group == 0 ? root : find_group(root, group);
    if (n != NULL && !r.unsure) {
        count = least(n);
    }
    arena_free(&arena);
    return count;
}

bool pattern_template_piece(const char *bytes, size_t length, size_t *offset,
                            struct pattern_piece *piece)
{
    struct anti_rt_piece one;
    int64_t at = (int64_t)*offset;

    if (!anti_rt_regex_piece((const unsigned char *)bytes, (int64_t)length,
                             &at, &one)) {
        return false;
    }
    *offset = (size_t)at;
    piece->kind = one.kind == ANTI_RT_PIECE_NUMBER ? PATTERN_PIECE_NUMBER
                  : one.kind == ANTI_RT_PIECE_NAME ? PATTERN_PIECE_NAME
                                                   : PATTERN_PIECE_TEXT;
    piece->start = (size_t)one.start;
    piece->length = (size_t)one.length;
    piece->number = one.number;
    return true;
}
