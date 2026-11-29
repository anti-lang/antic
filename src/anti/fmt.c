/* `anti fmt`: the canonical form of an Anti source, and the run that
   reads the files of the command, compares each with its form and
   replaces it.

   DESIGN: the formatter reads the compiler's own lexer, so the canonical
   form cannot disagree with the language. The lexer drops an ordinary
   comment, which the rules keep. The gaps between two tokens are scanned
   for one, and the two streams are merged.

   DESIGN: the line breaks of the author stand, and the rules move the
   ones they name. The brace of an item body goes onto its own line and
   the brace of a statement block onto the line of its statement.
   `} else {` and `} while` each come to one line, and a second statement
   of a line goes onto its own. The rules of docs/tooling-addendum.md name the
   indent, the braces, the parentheses of a condition, one statement per
   line and the width of a doc comment. None of them re-flows an
   expression, so a wrapped line stays where it was written and takes one
   extra tab. See docs/notes/fmt.md. */

#include "fmt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "antic.h"
#include "arena.h"
#include "files.h"
#include "say.h"
#include "text.h"

/* The width a doc comment is re-wrapped to, and the columns of one tab.
   A tab counts four, the four spaces `docs/tooling.md` gives the
   highlighters `anti html` and `anti tex`, which are not built. */
#define WRAP_COLUMNS 80
#define TAB_COLUMNS 4

/* One token or one ordinary comment of the source, in the order the
   bytes stand. */
enum piece_kind { PIECE_TOKEN, PIECE_COMMENT };

struct piece {
    enum piece_kind kind;
    const struct token *token;  /* null in a comment. */
    size_t offset;
    size_t length;
    int line;                   /* the line the piece starts on. */
    int end_line;               /* the line the piece ends on. */
    bool own_line;              /* nothing but whitespace before it. */
    bool blank_before;          /* an empty line stands before it. */
    bool dropped;               /* a parenthesis of a condition. */
    size_t match;               /* of a `{`, the index of its `}`. */
    /* A `<` that opens a list of type parameters or type arguments, and
       the `>` or `>>` that closes one or two. */
    bool angle_open;
    int angle_close;
    /* The `{` and the `}` of the list of a direct import. */
    bool import_list;
};

struct piece_list {
    struct piece *items;
    size_t count;
    size_t capacity;
};

static struct piece *add_piece(struct piece_list *l)
{
    if (l->count == l->capacity) {
        l->items = files_grow(l->items, &l->capacity, sizeof *l->items);
    }
    memset(&l->items[l->count], 0, sizeof l->items[0]);
    return &l->items[l->count++];
}

static int newlines_in(const char *src, size_t from, size_t to)
{
    int n = 0;

    while (from < to) {
        n += src[from++] == '\n';
    }
    return n;
}

/* Whether nothing but whitespace stands before the byte on its line. */
static bool starts_line(const char *src, size_t offset)
{
    while (offset > 0) {
        char c = src[offset - 1];
        if (c == '\n') {
            return true;
        }
        if (c != ' ' && c != '\t' && c != '\r') {
            return false;
        }
        offset--;
    }
    return true;
}

/* The comments in the bytes between two tokens. The lexer leaves nothing
   else there but whitespace, so a slash opens one of the two forms. */
static void scan_gap(const char *src, size_t from, size_t to, int *line,
                     size_t *seen, struct piece_list *out)
{
    size_t i = from;

    while (i < to) {
        struct piece *p;
        size_t start = i;
        int at;
        if (src[i] != '/') {
            i++;
            continue;
        }
        at = *line + newlines_in(src, *seen, start);
        if (i + 1 < to && src[i + 1] == '/') {
            while (i < to && src[i] != '\n') {
                i++;
            }
            /* The CR of a CRLF ends the line and stays out of the
               comment, so the canonical form ends each line with LF
               alone, by T334 of docs/audit/tests-findings.md. */
            while (i > start && src[i - 1] == '\r') {
                i--;
            }
        } else {
            i += 2;
            while (i + 1 < to && !(src[i] == '*' && src[i + 1] == '/')) {
                i++;
            }
            i = i + 2 <= to ? i + 2 : to;
        }
        p = add_piece(out);
        p->kind = PIECE_COMMENT;
        p->offset = start;
        p->length = i - start;
        p->line = at;
        p->end_line = at + newlines_in(src, start, i);
        p->own_line = starts_line(src, start);
        *line = at;
        *seen = start;
    }
}

/* The tokens and the ordinary comments of the source in one stream. Each
   carries the line it stands on and whether an empty line comes first. */
static void collect(const char *src, size_t length,
                    const struct token_list *tokens, struct piece_list *out)
{
    size_t pos = 0;
    size_t seen = 0;
    int line = 1;
    size_t i;

    for (i = 0; i < tokens->count; i++) {
        const struct token *t = &tokens->items[i];
        struct piece *p;
        if (t->kind == TOKEN_EOF) {
            break;
        }
        scan_gap(src, pos, t->offset, &line, &seen, out);
        p = add_piece(out);
        p->kind = PIECE_TOKEN;
        p->token = t;
        p->offset = t->offset;
        p->length = t->length;
        p->line = t->line;
        p->end_line = t->line + newlines_in(src, t->offset,
                                            t->offset + t->length);
        p->own_line = starts_line(src, t->offset);
        line = t->line;
        seen = t->offset;
        pos = t->offset + t->length;
    }
    scan_gap(src, pos, length, &line, &seen, out);
    for (i = 0; i < out->count; i++) {
        struct piece *p = &out->items[i];
        size_t before = i == 0 ? 0 : out->items[i - 1].offset +
                                     out->items[i - 1].length;
        p->blank_before = newlines_in(src, before, p->offset) >= 2;
    }
}

static enum token_kind kind_at(const struct piece_list *l, size_t i)
{
    if (i >= l->count || l->items[i].kind != PIECE_TOKEN) {
        return TOKEN_EOF;
    }
    return l->items[i].token->kind;
}

/* Whether a struct literal opens between the pieces from and to: a `{`
   after a name or after the `>` of type arguments, where the name does
   not follow `catch`. Without the parentheses around a condition the
   parser reads such a `{` as the block, by T322 of
   docs/audit/tests-findings.md. */
static bool holds_literal(const struct piece_list *l, size_t from, size_t to)
{
    size_t k;

    for (k = from; k < to; k++) {
        enum token_kind before = kind_at(l, k - 1);
        if (kind_at(l, k) != TOKEN_LBRACE) {
            continue;
        }
        if (before == TOKEN_GT || before == TOKEN_SHR ||
            (before == TOKEN_IDENT && kind_at(l, k - 2) != TOKEN_CATCH)) {
            return true;
        }
    }
    return false;
}

/* The `}` of every `{`, and the parentheses that stand around a whole
   condition, which the canonical form drops unless they hold a struct
   literal. */
static void pair_braces(struct piece_list *l)
{
    size_t *open = files_array(l->count + 1, sizeof *open);
    size_t depth = 0;
    size_t i;

    for (i = 0; i < l->count; i++) {
        enum token_kind kind = kind_at(l, i);
        if (kind == TOKEN_LBRACE) {
            open[depth++] = i;
        } else if (kind == TOKEN_RBRACE && depth > 0) {
            l->items[open[--depth]].match = i;
        }
    }
    for (i = 0; i < l->count; i++) {
        size_t j;
        size_t nesting = 1;
        if (kind_at(l, i) != TOKEN_IF && kind_at(l, i) != TOKEN_WHILE) {
            continue;
        }
        if (kind_at(l, i + 1) != TOKEN_LPAREN) {
            continue;
        }
        for (j = i + 2; j < l->count && nesting > 0; j++) {
            nesting += kind_at(l, j) == TOKEN_LPAREN;
            nesting -= kind_at(l, j) == TOKEN_RPAREN;
        }
        if (nesting > 0 ||
            (kind_at(l, j) != TOKEN_LBRACE && kind_at(l, j) != TOKEN_DO) ||
            holds_literal(l, i + 2, j - 1)) {
            continue;
        }
        l->items[i + 1].dropped = true;
        l->items[j - 1].dropped = true;
    }
    free(open);
}

/* Whether the name of piece a sorts after the name of piece b, in the
   order of their bytes. */
static bool name_after(const char *src, const struct piece *a,
                       const struct piece *b)
{
    size_t n = a->length < b->length ? a->length : b->length;
    int order = memcmp(src + a->offset, src + b->offset, n);

    return order > 0 || (order == 0 && a->length > b->length);
}

/* The first token piece at i or after it, past the comments. */
static size_t token_from(const struct piece_list *l, size_t i)
{
    while (i < l->count && l->items[i].kind == PIECE_COMMENT) {
        i++;
    }
    return i;
}

/* The `{` of the list of a direct import whose `import` stands at i, or
   0 when there is none. The list follows a module path and its `.`, as
   the parser reads it, and a `;` follows its `}`, or the `as` the parser
   refuses there. M310: an import whose `;` is missing reached the brace
   of the next body, and the pass sorted the names of that body. */
static size_t import_list_at(const struct piece_list *l, size_t i)
{
    size_t open = token_from(l, i + 1);
    enum token_kind after;

    for (;;) {
        size_t dot;
        if (kind_at(l, open) != TOKEN_IDENT) {
            return 0;
        }
        dot = token_from(l, open + 1);
        if (kind_at(l, dot) != TOKEN_DOT) {
            return 0;
        }
        open = token_from(l, dot + 1);
        if (kind_at(l, open) == TOKEN_LBRACE) {
            break;
        }
    }
    if (l->items[open].match <= open) {
        return 0;
    }
    after = kind_at(l, token_from(l, l->items[open].match + 1));
    return after == TOKEN_SEMICOLON || after == TOKEN_AS ? open : 0;
}

/* DESIGN: the names of a direct import stand sorted in the order of
   their bytes, as in `{Builder, equal}`. The pass trades the text of
   the names between their places. A line break of the author then stays
   after the same place. A list that holds an
   ordinary comment keeps its order, since the comment belongs to the
   name beside it. */
static void sort_import_lists(struct piece_list *l, const char *src)
{
    size_t i;

    for (i = 0; i < l->count; i++) {
        size_t open;
        size_t close;
        size_t j;
        bool commented = false;
        if (kind_at(l, i) != TOKEN_IMPORT) {
            continue;
        }
        open = import_list_at(l, i);
        if (open == 0) {
            continue;
        }
        close = l->items[open].match;
        l->items[open].import_list = true;
        l->items[close].import_list = true;
        /* R182 of "Rules of 2026-10-13": a comma before the first name
           separates nothing and goes. */
        for (j = open + 1; j < close && kind_at(l, j) == TOKEN_COMMA; j++) {
            l->items[j].dropped = true;
        }
        for (j = open + 1; j < close; j++) {
            commented = commented || l->items[j].kind == PIECE_COMMENT;
        }
        if (commented) {
            continue;
        }
        /* An insertion sort over the names, which the commas between
           them leave in place. */
        for (j = open + 1; j < close; j++) {
            size_t k = j;
            if (kind_at(l, j) != TOKEN_IDENT) {
                continue;
            }
            while (k > open + 1) {
                size_t before = k - 1;
                struct piece *a;
                struct piece *b;
                const struct token *token;
                size_t offset;
                size_t length;
                while (before > open && kind_at(l, before) != TOKEN_IDENT) {
                    before--;
                }
                if (before == open) {
                    break;
                }
                a = &l->items[before];
                b = &l->items[k];
                if (!name_after(src, a, b)) {
                    break;
                }
                token = a->token;
                offset = a->offset;
                length = a->length;
                a->token = b->token;
                a->offset = b->offset;
                a->length = b->length;
                b->token = token;
                b->offset = offset;
                b->length = length;
                k = before;
            }
        }
    }
}

/* DESIGN: `<` and `>` around type parameters and type arguments stand
   without spaces, `List<int>`, and a comparison keeps its spaces. The
   formatter tells them apart by the rules of the parser: a list after
   the name of a declaration, a list in a type, and in an expression a
   list of types whose `>` a `(`, `.` or `{` follows, the rule of C#. */
struct angles {
    struct piece_list *l;
    const char *src;
    size_t *tokens;             /* the index of each token piece */
    size_t count;
    bool half;                  /* the first `>` of a `>>` is taken */
    size_t depth;               /* the types the scan stands inside */
    /* The pieces a scan would mark, the `<` with 0 and a `>` or `>>`
       with the lists it closes, kept until the scan succeeds. */
    size_t *marks;
    int *closes;
    size_t mark_count;
};

static void angle_mark(struct angles *a, size_t at, int closes)
{
    a->marks[a->mark_count] = a->tokens[at];
    a->closes[a->mark_count] = closes;
    a->mark_count++;
}

static enum token_kind angle_kind(const struct angles *a, size_t at)
{
    return at < a->count ? a->l->items[a->tokens[at]].token->kind
                         : TOKEN_EOF;
}

static bool angle_type(struct angles *a, size_t *at);

/* Whether the token at is the identifier word. */
static bool angle_word(const struct angles *a, size_t at, const char *word)
{
    const struct token *t;

    if (angle_kind(a, at) != TOKEN_IDENT) {
        return false;
    }
    t = a->l->items[a->tokens[at]].token;
    return t->length == strlen(word) &&
           memcmp(a->src + t->offset, word, t->length) == 0;
}

static bool angle_close(struct angles *a, size_t *at)
{
    if (a->half) {
        a->half = false;
        angle_mark(a, *at, 1);
        (*at)++;
        return true;
    }
    if (angle_kind(a, *at) == TOKEN_GT) {
        angle_mark(a, *at, 1);
        (*at)++;
        return true;
    }
    if (angle_kind(a, *at) == TOKEN_SHR) {
        angle_mark(a, *at, 1);
        a->half = true;
        return true;
    }
    return false;
}

/* A list from the `<` at *at: types and integer literals, or in a
   declaration names with their constraints. */
static bool angle_list(struct angles *a, size_t *at, bool declaration)
{
    angle_mark(a, *at, 0);
    (*at)++;
    for (;;) {
        enum token_kind k = angle_kind(a, *at);
        if (a->half) {
            return false;
        }
        if (declaration) {
            if (k != TOKEN_IDENT) {
                return false;
            }
            (*at)++;
            if (angle_kind(a, *at) == TOKEN_COLON) {
                do {
                    (*at)++;
                    k = angle_kind(a, *at);
                    if (k != TOKEN_IDENT && k != TOKEN_INT_TYPE) {
                        return false;
                    }
                    (*at)++;
                    if (angle_kind(a, *at) == TOKEN_DOT) {
                        *at += 2;
                    }
                    /* A generic interface takes its type arguments. */
                    if (angle_kind(a, *at) == TOKEN_LT &&
                        !angle_list(a, at, false)) {
                        return false;
                    }
                } while (!a->half && angle_kind(a, *at) == TOKEN_PLUS);
            }
        } else if (k == TOKEN_INT) {
            (*at)++;
        } else if (!angle_type(a, at)) {
            return false;
        }
        if (!a->half && angle_kind(a, *at) == TOKEN_COMMA) {
            (*at)++;
            continue;
        }
        return angle_close(a, at);
    }
}

/* Whether the token at is a mark the parser reads before a type of a
   list: `keep`, `concurrent`, `own` or `lent`. Each is a contextual word,
   so one before `,` or `)` is a type of that name. */
static bool angle_mark_word(const struct angles *a, size_t at)
{
    enum token_kind next = angle_kind(a, at + 1);

    return (angle_word(a, at, "keep") || angle_word(a, at, "concurrent") ||
            angle_word(a, at, "own") || angle_word(a, at, "lent")) &&
           next != TOKEN_COMMA && next != TOKEN_RPAREN;
}

/* The types of a list that `(` opened, up to its `)`, each after the
   marks the parser reads before it, as the scan of parser_type.c reads
   them. */
static bool angle_types(struct angles *a, size_t *at)
{
    (*at)++;
    while (angle_kind(a, *at) != TOKEN_RPAREN) {
        while (angle_mark_word(a, *at)) {
            (*at)++;
        }
        if (!angle_type(a, at) || a->half) {
            return false;
        }
        if (angle_kind(a, *at) != TOKEN_COMMA) {
            break;
        }
        (*at)++;
    }
    if (angle_kind(a, *at) != TOKEN_RPAREN) {
        return false;
    }
    (*at)++;
    return true;
}

/* The `[` at *at and the length of an array after it, up to the `]` that
   closes it, as scan_length of src/antic/parser_type.c reads it, by T453
   of docs/audit/tests-findings.md. */
static bool angle_length(const struct angles *a, size_t *at)
{
    int open = 0;

    for (;;) {
        (*at)++;
        switch (angle_kind(a, *at)) {
        case TOKEN_LBRACKET:
            open++;
            break;
        case TOKEN_RBRACKET:
            if (open == 0) {
                (*at)++;
                return true;
            }
            open--;
            break;
        case TOKEN_EOF:
            return false;
        default:
            break;
        }
    }
}

static bool angle_type_at(struct angles *a, size_t *at)
{
    enum token_kind k = angle_kind(a, *at);

    if (lexer_token_is_builtin_type(k)) {
        (*at)++;
        return true;
    }
    switch (k) {
    case TOKEN_QUESTION:
    case TOKEN_QUESTION_QUESTION:
    case TOKEN_STAR:
    case TOKEN_QUESTION_STAR:
    case TOKEN_CHAN:
        (*at)++;
        return angle_type(a, at);
    case TOKEN_IDENT:
        (*at)++;
        if (angle_kind(a, *at) == TOKEN_DOT &&
            angle_kind(a, *at + 1) == TOKEN_IDENT) {
            *at += 2;
        }
        return angle_kind(a, *at) != TOKEN_LT || angle_list(a, at, false);
    case TOKEN_LBRACKET:
        return angle_length(a, at) && angle_type(a, at);
    case TOKEN_LPAREN:
        return angle_types(a, at);
    case TOKEN_FN:
        (*at)++;
        if (angle_kind(a, *at) != TOKEN_LPAREN || !angle_types(a, at)) {
            return false;
        }
        if (angle_kind(a, *at) == TOKEN_ARROW) {
            (*at)++;
            if (!angle_type(a, at)) {
                return false;
            }
        }
        /* A failing function type ends with `may fail`. */
        if (!a->half && angle_word(a, *at, "may") &&
            angle_kind(a, *at + 1) == TOKEN_FAIL) {
            *at += 2;
        }
        return true;
    default:
        return false;
    }
}

/* A type from *at. Every nested list and every `?`, `*` and `chan` before
   a type passes here, so the scan is one level deeper per type, as the
   parser's scan is. A type past PARSE_DEPTH_MAX is none, since the
   parser refuses it, and the recursion stays within the stack. */
static bool angle_type(struct angles *a, size_t *at)
{
    bool ok;

    if (a->depth >= PARSE_DEPTH_MAX) {
        return false;
    }
    a->depth++;
    ok = angle_type_at(a, at);
    a->depth--;
    return ok;
}

/* Whether the name at the token index at stands where a type does:
   after `:`, `->`, a pointer, a bracket, `alloc`, `as`, `is`, `chan`,
   `inherits`, the `=` of a `type` item, `size_of(` or `alloc(`. */
static bool type_position(const struct angles *a, size_t at)
{
    enum token_kind before;

    if (at >= 2 && angle_kind(a, at - 1) == TOKEN_DOT &&
        angle_kind(a, at - 2) == TOKEN_IDENT) {
        at -= 2;
    }
    if (at == 0) {
        return false;
    }
    before = angle_kind(a, at - 1);
    switch (before) {
    case TOKEN_COLON:
    case TOKEN_ARROW:
    case TOKEN_STAR:
    case TOKEN_QUESTION_STAR:
    case TOKEN_QUESTION:
    case TOKEN_RBRACKET:
    case TOKEN_ALLOC:
    case TOKEN_AS:
    case TOKEN_IS:
    case TOKEN_CHAN:
    case TOKEN_INHERITS:
        return true;
    case TOKEN_ASSIGN:
        return at >= 3 && angle_kind(a, at - 3) == TOKEN_TYPE;
    case TOKEN_LPAREN:
        return at >= 2 && (angle_kind(a, at - 2) == TOKEN_SIZE_OF ||
                           angle_kind(a, at - 2) == TOKEN_ALLOC);
    default:
        return false;
    }
}

static void mark_angles(struct piece_list *l, const char *src)
{
    struct angles a;
    size_t i;

    a.l = l;
    a.src = src;
    a.tokens = files_array(l->count + 1, sizeof *a.tokens);
    a.marks = files_array(2 * l->count + 2, sizeof *a.marks);
    a.closes = files_array(2 * l->count + 2, sizeof *a.closes);
    a.count = 0;
    a.half = false;
    a.depth = 0;
    for (i = 0; i < l->count; i++) {
        if (l->items[i].kind == PIECE_TOKEN) {
            a.tokens[a.count++] = i;
        }
    }
    for (i = 1; i < a.count; i++) {
        size_t end = i;
        enum token_kind before;
        enum token_kind after;
        bool declaration;
        if (angle_kind(&a, i) != TOKEN_LT ||
            angle_kind(&a, i - 1) != TOKEN_IDENT ||
            l->items[a.tokens[i]].angle_open) {
            continue;
        }
        before = i >= 2 ? angle_kind(&a, i - 2) : TOKEN_EOF;
        declaration = before == TOKEN_FN || before == TOKEN_STRUCT ||
                      before == TOKEN_CLASS || before == TOKEN_VARIANT;
        a.half = false;
        a.mark_count = 0;
        if (!angle_list(&a, &end, declaration) || a.half) {
            continue;
        }
        after = angle_kind(&a, end);
        if (declaration || type_position(&a, i - 1) ||
            after == TOKEN_LPAREN || after == TOKEN_DOT ||
            after == TOKEN_LBRACE) {
            size_t k;
            for (k = 0; k < a.mark_count; k++) {
                struct piece *p = &l->items[a.marks[k]];
                if (a.closes[k] == 0) {
                    p->angle_open = true;
                } else {
                    p->angle_close += a.closes[k];
                }
            }
        }
    }
    free(a.tokens);
    free(a.marks);
    free(a.closes);
}

/* What a brace belongs to, which decides where it opens. */
enum brace_kind { BRACE_ITEM, BRACE_BLOCK, BRACE_LITERAL, BRACE_ANONYMOUS };

/* The statement a brace interrupts, kept so that the one after it reads
   the same as the one before. */
struct statement {
    bool open;                  /* a token of it stands already */
    bool item;                  /* it declares an item with a body */
    bool governed;              /* a word of it governs a block */
    size_t colons;              /* the `:` of it outside brackets */
    enum token_kind first;
    enum token_kind body;       /* its first word of an item with a body */
};

struct frame {
    enum brace_kind kind;
    bool inlined;               /* the `}` stands on the line of the `{` */
    bool from_do;               /* `do {`, so `} while` joins */
    /* The block of a handler, `catch e { }`, stands inside an expression,
       which goes on after its `}`, by T323 of
       docs/audit/tests-findings.md. The handler of a `try` block opens a
       statement of its own, which its `}` ends. */
    bool handler;
    struct statement saved;
    /* The body of an anonymous function interrupts an expression. The
       indent, the continuation and the open brackets of the line it
       stands in come back at its `}`. */
    size_t depth;
    bool cont;
    bool do_tail;               /* the `while` of a `do` block is open */
    size_t brackets;
    bool *bracket_type;
};

struct emitter {
    const char *src;
    struct text *out;
    struct text line;           /* the current line without its indent */
    size_t depth;
    bool cont;                  /* the line continues a statement */
    bool blank;                 /* an empty line waits for the next line */
    bool after_do;              /* a `}` that a `do` opened stands last */
    bool do_tail;               /* the `while` of a `do` block is open */
    size_t inlined;             /* open braces that stay on one line */
    size_t brackets;            /* open `(` and `[` */
    bool *bracket_type;         /* of each, whether a `[` opened a type */
    size_t bracket_capacity;
    bool type_bracket;          /* the last `]` closed a type */
    const struct piece *prev;   /* the last piece on the line */
    const struct piece *prev2;
    /* The last two tokens on the line, which a comment between them and
       the next leaves in place, so the `+` after `x` and a comment adds,
       T174 of docs/audit/tests-findings.md. */
    const struct piece *tok;
    const struct piece *tok2;
    /* The last token written, on this line or an earlier one, which a
       comment after it leaves in place, by T335 of
       docs/audit/tests-findings.md. */
    const struct piece *last;
    bool prev_prefix;           /* the last piece is a prefix operator */
    struct frame *frames;
    size_t frame_count;
    size_t frame_capacity;
    struct statement stmt;
    const struct piece *stmt_start; /* the first piece of the statement */
    /* The `(` of an `allow` or `unchecked` clause, as a count of open
       brackets with it, and 0 outside one. The name before its comma is
       written without spaces, `shadowed-catch`. */
    size_t clause_depth;
    bool clause_name;
    bool clause_statement;      /* the clause opens its statement */
    /* An anonymous function whose body has not opened yet, and the open
       brackets its `fn` stood in. */
    bool anonymous;
    size_t anonymous_brackets;
    /* The pieces before this index were written already: the comments
       behind the `{` of a body that spans lines. */
    size_t written;
};

static void text_clear(struct text *t)
{
    t->length = 0;
    if (t->data != NULL) {
        t->data[0] = '\0';
    }
}

static void push_frame(struct emitter *e, struct frame f)
{
    if (e->frame_count == e->frame_capacity) {
        e->frames = files_grow(e->frames,
                               &e->frame_capacity, sizeof *e->frames);
    }
    e->frames[e->frame_count++] = f;
}

static void push_bracket(struct emitter *e, bool type)
{
    if (e->brackets == e->bracket_capacity) {
        e->bracket_type = files_grow(e->bracket_type,
                                     &e->bracket_capacity,
                                     sizeof *e->bracket_type);
    }
    e->bracket_type[e->brackets++] = type;
}

/* Closes count brackets, or every open one when fewer stand. A `fn`
   whose bracket closes before a `{` came was a function type, as in
   `Map<str, fn(int) -> int>` or `(int, fn(int) -> int)`, and opens no
   anonymous function. Defect 6 of the anti-tool audit: the mark stayed,
   and the next `{` at that depth was laid out as the body. */
static void close_brackets(struct emitter *e, size_t count)
{
    e->brackets -= count <= e->brackets ? count : e->brackets;
    if (e->anonymous && e->brackets < e->anonymous_brackets) {
        e->anonymous = false;
    }
}

static void flush(struct emitter *e)
{
    size_t tabs = e->depth + (e->cont ? 1 : 0);
    size_t i;

    if (e->line.length == 0) {
        return;
    }
    if (e->blank && e->out->length > 0) {
        text_append(e->out, "\n");
    }
    e->blank = false;
    for (i = 0; i < tabs; i++) {
        text_append(e->out, "\t");
    }
    text_append_bytes(e->out, e->line.data, e->line.length);
    text_append(e->out, "\n");
    text_clear(&e->line);
    e->prev = NULL;
    e->prev2 = NULL;
    e->tok = NULL;
    e->tok2 = NULL;
    e->prev_prefix = false;
    e->type_bracket = false;
}

/* The words that read as a keyword in their place and are identifiers to
   the lexer. A value never ends with one, so the operator after it opens
   an expression: `for i in 0..10 by -3` steps by minus three. Every other
   contextual word stands before a name, where nothing turns on it. */
static bool contextual_word(const char *s, size_t n)
{
    static const char *const words[] = { "by", "in" };
    size_t i;

    for (i = 0; i < sizeof words / sizeof words[0]; i++) {
        if (strlen(words[i]) == n && memcmp(words[i], s, n) == 0) {
            return true;
        }
    }
    return false;
}

/* Whether the piece is the word of an `allow` or `unchecked` clause,
   which the `(` after it opens. */
static bool clause_word(const struct emitter *e, const struct piece *p)
{
    const char *s;

    if (p == NULL || p->kind != PIECE_TOKEN ||
        p->token->kind != TOKEN_IDENT) {
        return false;
    }
    s = e->src + p->offset;
    return (p->length == 5 && memcmp(s, "allow", 5) == 0) ||
           (p->length == 9 && memcmp(s, "unchecked", 9) == 0);
}

/* Whether the piece ends a value. The operator after one is binary, and
   a `(` after one opens a call. */
static bool ends_value(const struct piece *p)
{
    if (p == NULL || p->kind != PIECE_TOKEN) {
        return false;
    }
    if (p->angle_close > 0) {
        return true;
    }
    switch (p->token->kind) {
    case TOKEN_IDENT:
    case TOKEN_INT:
    case TOKEN_FLOAT:
    case TOKEN_CHAR:
    case TOKEN_STRING:
    case TOKEN_BYTES:
    case TOKEN_FORMAT:
    case TOKEN_PATTERN:
    case TOKEN_RPAREN:
    case TOKEN_RBRACKET:
    case TOKEN_RBRACE:
    case TOKEN_SELF:
    case TOKEN_SUPER:
    case TOKEN_TRUE:
    case TOKEN_FALSE:
    case TOKEN_NONE:
    case TOKEN_HERE:
        return true;
    default:
        return lexer_token_is_builtin_type(p->token->kind);
    }
}

/* Whether the piece written last is the `lent` of a result, `-> lent *T`,
   or of a parameter of a function type, `fn(lent *T)` and `fn(lent []T)`,
   which opens the type after it. */
static bool last_is_lent(const struct emitter *e)
{
    return e->tok != NULL && e->tok->kind == PIECE_TOKEN &&
           e->tok->token->kind == TOKEN_IDENT && e->tok->length == 4 &&
           memcmp(e->src + e->tok->offset, "lent", 4) == 0 &&
           e->tok2 != NULL && e->tok2->kind == PIECE_TOKEN &&
           (e->tok2->token->kind == TOKEN_ARROW ||
            e->tok2->token->kind == TOKEN_LPAREN ||
            e->tok2->token->kind == TOKEN_COMMA);
}

/* Whether the piece written last ends a value. A name behind a dot is
   one whatever the lexer calls the word, so `simd.select(m, a, b)` calls
   a function of a module and `chan.recv` reads a field. */
static bool last_ends_value(const struct emitter *e)
{
    if (last_is_lent(e)) {
        return false;
    }
    if (e->tok2 != NULL && e->tok2->kind == PIECE_TOKEN &&
        (e->tok2->token->kind == TOKEN_DOT ||
         e->tok2->token->kind == TOKEN_QUESTION_DOT ||
         e->tok2->token->kind == TOKEN_COLON_COLON) &&
        e->tok != NULL && e->tok->kind == PIECE_TOKEN) {
        return true;
    }
    return ends_value(e->tok);
}

/* Whether a value opens after the piece written last. The word before an
   operator may read as a keyword, and no value ends with one. The step of
   `for i in 0..10 by -3` is minus three. `by[0..1]` indexes a slice that
   a variable of that name holds. */
static bool last_opens_value(const struct emitter *e)
{
    if (e->tok2 != NULL && e->tok2->kind == PIECE_TOKEN &&
        (e->tok2->token->kind == TOKEN_DOT ||
         e->tok2->token->kind == TOKEN_QUESTION_DOT ||
         e->tok2->token->kind == TOKEN_COLON_COLON)) {
        return false;
    }
    if (e->tok != NULL && e->tok->kind == PIECE_TOKEN &&
        e->tok->token->kind == TOKEN_IDENT &&
        contextual_word(e->src + e->tok->offset, e->tok->length)) {
        return true;
    }
    return !last_ends_value(e);
}

/* The words that take their arguments in parentheses, so that no space
   stands between the word and the `(`. */
static bool call_word(enum token_kind kind)
{
    switch (kind) {
    case TOKEN_ALLOC:
    case TOKEN_ASSERT:
    case TOKEN_DELETE:
    case TOKEN_DESTROY:
    case TOKEN_DUP:
    case TOKEN_FN:
    case TOKEN_FREE:
    case TOKEN_JOIN:
    case TOKEN_JOIN_ALL:
    case TOKEN_RECV:
    case TOKEN_SEND:
    case TOKEN_SIZE_OF:
        return true;
    default:
        return false;
    }
}

/* Whether the kind opens a type, so that the `]` of `[]byte` closes up
   while the one of `[1, 2] as ...` does not. */
static bool opens_type(enum token_kind kind)
{
    return kind == TOKEN_IDENT || kind == TOKEN_STAR ||
           kind == TOKEN_QUESTION_STAR || kind == TOKEN_LBRACKET ||
           lexer_token_is_builtin_type(kind);
}

/* Whether a `+ - * &` in this place is a prefix, which binds to the value
   after it. */
static bool prefix_operator(const struct emitter *e, enum token_kind kind)
{
    switch (kind) {
    case TOKEN_BANG:
    case TOKEN_TILDE:
    case TOKEN_QUESTION:
    case TOKEN_QUESTION_STAR:
        return true;
    case TOKEN_STAR:
        /* The `*` of `[]*Object` points, and the `]` before it closed a
           type rather than an index. */
        return e->type_bracket || last_opens_value(e);
    case TOKEN_QUESTION_QUESTION:
        /* `??int` is `?` twice where a type stands, after the `]` of a
           type as well, and `p ?? q` takes the value before it, by T454
           of docs/audit/tests-findings.md. */
        return e->type_bracket || last_opens_value(e);
    case TOKEN_PLUS:
    case TOKEN_MINUS:
    case TOKEN_AMP:
        return last_opens_value(e);
    default:
        return false;
    }
}

/* One space, or none, between the last piece of the line and this one. */
static bool space_before(const struct emitter *e, const struct piece *p)
{
    enum token_kind cur;
    enum token_kind prev;

    if (e->line.length == 0 || e->prev == NULL) {
        return false;
    }
    if (p->kind == PIECE_COMMENT) {
        return true;
    }
    cur = p->token->kind;
    if (e->prev->kind == PIECE_COMMENT) {
        return true;
    }
    prev = e->prev->token->kind;
    /* The list of a direct import stands without spaces inside its
       braces, `{Builder, equal}`. */
    if ((e->prev->import_list && prev == TOKEN_LBRACE) ||
        (p->import_list && cur == TOKEN_RBRACE)) {
        return false;
    }
    /* A list of type arguments stands without spaces inside its angle
       brackets and against the name before it. */
    if (p->angle_open || p->angle_close > 0 || e->prev->angle_open) {
        return false;
    }
    /* The name of a clause joins its words with `-`, as it is written. */
    if (e->clause_name && (cur == TOKEN_MINUS || prev == TOKEN_MINUS) &&
        e->prev->offset + e->prev->length == p->offset) {
        return false;
    }
    switch (prev) {
    case TOKEN_LPAREN:
    case TOKEN_LBRACKET:
    case TOKEN_DOT:
    case TOKEN_DOT_DOT:
    case TOKEN_COLON_COLON:
    case TOKEN_QUESTION_DOT:
        return false;
    case TOKEN_QUESTION:
        /* `p as? *Circle` keeps its space, and `?fn(int)` has none. */
        return e->prev2 != NULL && e->prev2->kind == PIECE_TOKEN &&
               e->prev2->token->kind == TOKEN_AS;
    default:
        break;
    }
    if (e->prev_prefix) {
        return false;
    }
    switch (cur) {
    case TOKEN_COLON:
        /* The width of a bitfield stands behind a colon of its own,
           `layer: u32 : 4`, which the second colon of the field opens. */
        return e->brackets == 0 && e->stmt.colons > 0;
    case TOKEN_COMMA:
    case TOKEN_SEMICOLON:
    case TOKEN_RPAREN:
    case TOKEN_RBRACKET:
    case TOKEN_COLON_COLON:
    case TOKEN_DOT:
    case TOKEN_DOT_DOT:
    case TOKEN_QUESTION_DOT:
        return false;
    case TOKEN_QUESTION:
        return prev != TOKEN_AS;
    case TOKEN_LPAREN:
        return !last_ends_value(e) && !call_word(prev);
    case TOKEN_LBRACKET:
        return !last_ends_value(e);
    default:
        break;
    }
    /* `guarded by` follows the default of a field, which may be an
       array literal, and stands apart from it. */
    if (prev == TOKEN_RBRACKET && e->type_bracket && opens_type(cur) &&
        !(p->length == 7 && memcmp(e->src + p->offset, "guarded", 7) == 0)) {
        return false;
    }
    return true;
}

/* The n bytes at s, with the CR of each CRLF left out. A block comment
   and a string literal may span lines, and the canonical form ends every
   line with LF alone, by T334 of docs/audit/tests-findings.md. The lexer
   reads a CRLF inside a string literal as a single LF, so the literal
   keeps its value. */
static void append_lf(struct text *out, const char *s, size_t n)
{
    size_t from = 0;
    size_t i;

    for (i = 0; i + 1 < n; i++) {
        if (s[i] == '\r' && s[i + 1] == '\n') {
            text_append_bytes(out, s + from, i - from);
            from = i + 1;
        }
    }
    text_append_bytes(out, s + from, n - from);
}

static void append_piece(struct emitter *e, const struct piece *p, bool space)
{
    if (space) {
        text_append(&e->line, " ");
    }
    append_lf(&e->line, e->src + p->offset, p->length);
    e->prev_prefix = p->kind == PIECE_TOKEN &&
                     prefix_operator(e, p->token->kind);
    e->prev2 = e->prev;
    e->prev = p;
    if (p->kind == PIECE_TOKEN) {
        e->tok2 = e->tok;
        e->tok = p;
        e->last = p;
    }
    e->type_bracket = false;
}

static void reset_statement(struct emitter *e)
{
    e->stmt.open = false;
    e->stmt.item = false;
    e->stmt.governed = false;
    e->stmt.colons = 0;
    e->stmt.first = TOKEN_EOF;
    e->stmt.body = TOKEN_EOF;
}

/* The words that declare an item with a body, and the ones that govern a
   statement block. A brace that follows neither builds a value. */
static bool item_word(enum token_kind kind)
{
    switch (kind) {
    case TOKEN_CLASS:
    case TOKEN_ENUM:
    case TOKEN_FIXTURES:
    case TOKEN_FN:
    case TOKEN_STRUCT:
    case TOKEN_TESTS:
    case TOKEN_UNION:
    case TOKEN_VARIANT:
        return true;
    default:
        return false;
    }
}

static bool governing_word(enum token_kind kind)
{
    switch (kind) {
    case TOKEN_CATCH:
    case TOKEN_DEFER:
    case TOKEN_DO:
    case TOKEN_ELSE:
    case TOKEN_FAT_ARROW:
    case TOKEN_FOR:
    case TOKEN_IF:
    case TOKEN_PARALLEL:
    case TOKEN_SELECT:
    case TOKEN_SWITCH:
    case TOKEN_SYNC:
    case TOKEN_UNDO:
    case TOKEN_WHILE:
        return true;
    default:
        return false;
    }
}

static void note_token(struct emitter *e, enum token_kind kind)
{
    if (!e->stmt.open) {
        e->stmt.first = kind;
    }
    e->stmt.open = true;
    if (e->brackets == 0) {
        if (e->stmt.body == TOKEN_EOF && item_word(kind)) {
            e->stmt.body = kind;
        }
        e->stmt.item = e->stmt.item || item_word(kind);
        e->stmt.governed = e->stmt.governed || governing_word(kind);
        e->stmt.colons += kind == TOKEN_COLON;
    }
}

static enum brace_kind classify(const struct emitter *e)
{
    /* An item body stands after the brackets of its header close, so a
       brace inside them, as the literal of a default `p: P = P { x: 1 }`,
       builds a value, T178 of docs/audit/tests-findings.md. */
    if (e->stmt.item && e->brackets == 0) {
        return BRACE_ITEM;
    }
    if (e->stmt.governed || !e->stmt.open) {
        return BRACE_BLOCK;
    }
    return BRACE_LITERAL;
}

/* The columns n bytes cover. A byte of a character past the first counts
   none, and a tab counts TAB_COLUMNS. */
static size_t columns_of(const char *s, size_t n)
{
    size_t columns = 0;
    size_t i;

    for (i = 0; i < n; i++) {
        if (s[i] == '\t') {
            columns += TAB_COLUMNS;
        } else if (((unsigned char)s[i] & 0xC0) != 0x80) {
            columns++;
        }
    }
    return columns;
}

/* Whether a word at the start of a line of doc text opens markup there,
   which `anti doc` renders: a `-` that makes a `- ` item, or three
   backticks of a fence. The doc warnings read a word of `#` alone as a
   heading and a word of digits and `.` or `)` as an item of a numbered
   list, so those open markup as well, by I of "Answers of 2026-11-19" in docs/decisions.md.
   A word that starts with `|` opens a row of a table, which keeps a line
   of its own, by 6 of "Answers of 2026-11-23". */
static bool opens_markup(const char *word, size_t length)
{
    size_t digits = 0;
    size_t hashes = 0;

    while (hashes < length && word[hashes] == '#') {
        hashes++;
    }
    while (digits < length && word[digits] >= '0' && word[digits] <= '9') {
        digits++;
    }
    return (length == 1 && word[0] == '-') || (length > 0 && word[0] == '|') ||
           (length >= 3 && memcmp(word, "```", 3) == 0) ||
           (hashes > 0 && hashes == length) ||
           (digits > 0 && digits + 1 == length &&
            (word[digits] == '.' || word[digits] == ')'));
}

/* The run of backticks that a code span opened and the n bytes of a word
   leave open, given the run open before them, or 0 outside a span. A span
   closes at a run of the same length, as anti doc reads it. */
static size_t span_after(const char *word, size_t n, size_t open)
{
    size_t i = 0;

    while (i < n) {
        size_t run = 0;
        while (i < n && word[i] != '`') {
            i++;
        }
        while (i < n && word[i] == '`') {
            run++;
            i++;
        }
        if (run > 0) {
            open = open == 0 ? run : open == run ? 0 : open;
        }
    }
    return open;
}

/* One paragraph of a doc comment, filled to the width. The text of first
   opens its first line and the text of rest opens every line after it. A
   word that would open markup at the start of a line stays at the end of
   the line before it, past the width, by T325 of
   docs/audit/tests-findings.md. Inside a code span the spaces between two
   words stand as they are, and a run of more than one never breaks the
   line, by item 19 of "Answers of 2026-11-19" in docs/decisions.md. */
static void wrap_paragraph(struct text *out, const char *first,
                           const char *rest, const char *body, size_t length,
                           size_t columns)
{
    const char *open = first;
    size_t column = 0;
    size_t i = 0;
    size_t span = 0;
    bool fresh = true;

    while (i < length) {
        size_t start;
        size_t width;
        size_t gap = i;
        while (i < length && body[i] == ' ') {
            i++;
        }
        if (i == length) {
            break;
        }
        gap = i - gap;
        start = i;
        while (i < length && body[i] != ' ') {
            i++;
        }
        width = columns_of(body + start, i - start);
        if (fresh) {
            text_append(out, open);
            column = columns_of(open, strlen(open));
            fresh = false;
        } else if (span > 0 && gap > 1) {
            text_append_bytes(out, body + start - gap, gap);
            column += gap;
        } else if (column + 1 + width <= columns ||
                   opens_markup(body + start, i - start)) {
            text_append(out, " ");
            column++;
        } else {
            text_append(out, "\n");
            text_append(out, rest);
            column = columns_of(rest, strlen(rest));
        }
        text_append_bytes(out, body + start, i - start);
        column += width;
        span = span_after(body + start, i - start, span);
        open = rest;
    }
    if (fresh) {
        text_append(out, first);
    }
}

/* The leading spaces of a line of doc text. */
static size_t doc_indent(const char *s, size_t length)
{
    size_t n = 0;

    while (n < length && s[n] == ' ') {
        n++;
    }
    return n;
}

/* Whether a line of doc text is a fence: three backticks after spaces and
   tabs, as `anti doc` and `anti check` read it, by T324 of
   docs/audit/tests-findings.md. */
static bool is_fence(const char *s, size_t length)
{
    size_t n = 0;

    while (n < length && (s[n] == ' ' || s[n] == '\t')) {
        n++;
    }
    return length - n >= 3 && memcmp(s + n, "```", 3) == 0;
}

static bool starts_with(const char *s, size_t length, const char *prefix)
{
    size_t n = strlen(prefix);

    return length >= n && memcmp(s, prefix, n) == 0;
}

/* Re-wrap the text of a doc comment to the width, with used columns
   already taken by the indent and the marker. A fenced block is written
   as it stands, a blank line separates two paragraphs, and a `- ` item
   carries its continuation two columns in. A line that starts with `|`
   is written as it stands on a line of its own, as the row of a table,
   by 6 of "Answers of 2026-11-23" in docs/decisions.md. */
static void wrap_doc(const char *text, size_t length, size_t used,
                     struct text *out)
{
    size_t columns = used < WRAP_COLUMNS ? WRAP_COLUMNS - used : 1;
    size_t i = 0;
    bool fenced = false;
    bool first = true;

    while (i <= length) {
        size_t end = i;
        size_t indent;
        size_t body;
        size_t stop;
        bool bullet;
        char lead[80];
        char rest[80];
        struct text unit = {0};
        while (end < length && text[end] != '\n') {
            end++;
        }
        if (!first) {
            text_append(out, "\n");
        }
        first = false;
        indent = doc_indent(text + i, end - i);
        if (is_fence(text + i, end - i)) {
            fenced = !fenced;
            text_append_bytes(out, text + i, end - i);
            i = end + 1;
            continue;
        }
        if (fenced || indent == end - i ||
            starts_with(text + i + indent, end - i - indent, "|")) {
            text_append_bytes(out, text + i, end - i);
            i = end + 1;
            continue;
        }
        bullet = starts_with(text + i + indent, end - i - indent, "- ");
        body = indent + (bullet ? 2 : 0);
        if (indent + 2 >= sizeof lead) {
            text_append_bytes(out, text + i, end - i);
            i = end + 1;
            continue;
        }
        memset(lead, ' ', indent);
        lead[indent] = '\0';
        memcpy(rest, lead, indent + 1);
        if (bullet) {
            memcpy(lead + indent, "- ", 3);
            memset(rest + indent, ' ', 2);
            rest[indent + 2] = '\0';
        }
        text_append_bytes(&unit, text + i + body, end - i - body);
        /* The lines that carry on the paragraph, which stand at the
           indent of its text and open no item of their own. */
        stop = end;
        while (stop < length) {
            size_t next = stop + 1;
            size_t tail = next;
            size_t lead_in;
            while (tail < length && text[tail] != '\n') {
                tail++;
            }
            lead_in = doc_indent(text + next, tail - next);
            if (lead_in == tail - next || is_fence(text + next, tail - next) ||
                starts_with(text + next + lead_in, tail - next - lead_in,
                            "- ") ||
                starts_with(text + next + lead_in, tail - next - lead_in,
                            "|") ||
                lead_in != columns_of(rest, strlen(rest))) {
                break;
            }
            text_append(&unit, " ");
            text_append_bytes(&unit, text + next + lead_in,
                              tail - next - lead_in);
            stop = tail;
        }
        wrap_paragraph(out, lead, rest, unit.data == NULL ? "" : unit.data,
                       unit.length, columns);
        text_free(&unit);
        i = stop + 1;
    }
}

/* The bytes of the marker that opens a doc comment, three or four. */
static size_t marker_length(const char *s)
{
    return s[2] == '#' && s[3] == '!' ? 4 : 3;
}

/* Whether a line holds whitespace alone. */
static bool blank_line(const char *s, size_t length)
{
    size_t n = 0;

    while (n < length && (s[n] == ' ' || s[n] == '\t' || s[n] == '\r')) {
        n++;
    }
    return n == length;
}

/* Remove the whitespace every line of text that holds more than
   whitespace shares, as the lexer removes it from a doc token. */
static void strip_common(struct text *text)
{
    const char *s = text_cstr(text);
    struct text out = {0};
    size_t common = SIZE_MAX;
    size_t i;

    for (i = 0; i <= text->length;) {
        size_t end = i;
        size_t lead = 0;
        while (end < text->length && s[end] != '\n') {
            end++;
        }
        while (i + lead < end && (s[i + lead] == ' ' || s[i + lead] == '\t' ||
                                  s[i + lead] == '\r')) {
            lead++;
        }
        if (i + lead < end && lead < common) {
            common = lead;
        }
        i = end + 1;
    }
    if (common == SIZE_MAX || common == 0) {
        return;
    }
    for (i = 0; i <= text->length;) {
        size_t end = i;
        while (end < text->length && s[end] != '\n') {
            end++;
        }
        if (i > 0) {
            text_append(&out, "\n");
        }
        if (end - i > common && !blank_line(s + i, end - i)) {
            text_append_bytes(&out, s + i + common, end - i - common);
        }
        i = end + 1;
    }
    text_clear(text);
    text_append_bytes(text, out.data, out.length);
    text_free(&out);
}

/* Remove the ` * ` gutter of a block comment, which every non-empty line
   of the block carries when it has one, and then the indent the lines
   share after it, which the lexer would remove on the next read, by T326
   of docs/audit/tests-findings.md. */
static void strip_gutter(struct text *text)
{
    const char *s = text_cstr(text);
    struct text out = {0};
    size_t i;
    bool any = false;

    for (i = 0; i <= text->length;) {
        size_t end = i;
        while (end < text->length && s[end] != '\n') {
            end++;
        }
        if (end > i) {
            if (s[i] != '*' || (end > i + 1 && s[i + 1] != ' ')) {
                return;
            }
            any = true;
        }
        i = end + 1;
    }
    if (!any) {
        return;
    }
    for (i = 0; i <= text->length;) {
        size_t end = i;
        size_t from = i;
        while (end < text->length && s[end] != '\n') {
            end++;
        }
        if (end > i) {
            from = i + (end > i + 1 ? 2 : 1);
        }
        if (i > 0) {
            text_append(&out, "\n");
        }
        text_append_bytes(&out, s + from, end - from);
        i = end + 1;
    }
    text_clear(text);
    text_append_bytes(text, out.data, out.length);
    text_free(&out);
    strip_common(text);
}

/* One line of a doc comment, which stands even when it is empty: a
   blank line of the text separates two paragraphs. */
static void flush_doc_line(struct emitter *e)
{
    if (e->line.length > 0) {
        flush(e);
        return;
    }
    if (e->blank && e->out->length > 0) {
        text_append(e->out, "\n");
    }
    e->blank = false;
    text_append(e->out, "\n");
}

/* A doc comment in the form its author chose, re-wrapped to 80 columns
   and standing on the lines of its own. */
static void emit_doc(struct emitter *e, const struct piece *p)
{
    const char *src = e->src + p->offset;
    size_t marker = marker_length(src);
    bool block = src[1] == '*';
    size_t used = e->depth * TAB_COLUMNS;
    struct text text = {0};
    struct text wrapped = {0};
    const char *s;
    size_t i;

    text_append_bytes(&text, p->token->value.text.bytes,
                      p->token->value.text.length);
    if (block) {
        strip_gutter(&text);
        wrap_doc(text_cstr(&text), text.length, used, &wrapped);
    } else {
        wrap_doc(text_cstr(&text), text.length, used + marker + 1, &wrapped);
    }
    s = text_cstr(&wrapped);
    if (block && p->line == p->end_line &&
        newlines_in(s, 0, wrapped.length) == 0 &&
        used + marker + 1 + columns_of(s, wrapped.length) + 3 <=
            WRAP_COLUMNS) {
        text_append_bytes(&e->line, src, marker);
        if (wrapped.length > 0) {
            text_append(&e->line, " ");
            text_append_bytes(&e->line, s, wrapped.length);
        }
        text_append(&e->line, " */");
        flush(e);
        text_free(&text);
        text_free(&wrapped);
        return;
    }
    if (block) {
        text_append_bytes(&e->line, src, marker);
        flush(e);
    }
    for (i = 0; i <= wrapped.length;) {
        size_t end = i;
        while (end < wrapped.length && s[end] != '\n') {
            end++;
        }
        if (!block) {
            text_append_bytes(&e->line, src, marker);
            if (end > i) {
                text_append(&e->line, " ");
            }
        }
        text_append_bytes(&e->line, s + i, end - i);
        flush_doc_line(e);
        i = end + 1;
    }
    if (block) {
        text_append(&e->line, "*/");
        flush(e);
    }
    text_free(&text);
    text_free(&wrapped);
}

static bool is_doc(enum token_kind kind)
{
    return kind == TOKEN_DOC || kind == TOKEN_MODULE_DOC ||
           kind == TOKEN_NOTE || kind == TOKEN_MODULE_NOTE;
}

/* An ordinary comment of its own line, written at the indent of the
   code around it, or one after code, which keeps its place. */
static void emit_comment(struct emitter *e, const struct piece *p)
{
    const char *s = e->src + p->offset;
    size_t i;

    /* A comment in a line stands after a space, but after `(`, which
       nothing follows, so a call writes the comment of its first argument
       against the `(`, by item 20 of "Answers of 2026-11-19" in
       docs/decisions.md. */
    if (!p->own_line) {
        append_piece(e, p,
                     e->line.length > 0 &&
                         !(e->prev != NULL && e->prev->kind == PIECE_TOKEN &&
                           e->prev->token->kind == TOKEN_LPAREN));
        return;
    }
    flush(e);
    for (i = 0; i <= p->length;) {
        size_t end = i;
        size_t stop;
        while (end < p->length && s[end] != '\n') {
            end++;
        }
        stop = end < p->length && end > i && s[end - 1] == '\r' ? end - 1
                                                                : end;
        if (i == 0) {
            text_append_bytes(&e->line, s, stop);
            flush(e);
        } else {
            /* The lines below the first of a block comment stand as
               they were written, because nothing says what they align
               to. */
            if (e->blank && e->out->length > 0) {
                text_append(e->out, "\n");
                e->blank = false;
            }
            text_append_bytes(e->out, s + i, stop - i);
            text_append(e->out, "\n");
        }
        i = end + 1;
    }
}

/* Whether the `while` of a `do` block follows the brace that closed it,
   so that the two stand on one line. A comment between them stands
   between two tokens, and the `while` still follows the brace. */
static bool joins_do(const struct emitter *e, size_t i)
{
    return e->after_do && e->last != NULL &&
           e->last->token->kind == TOKEN_RBRACE && i > 0;
}

/* Whether the `fn` about to be written opens an anonymous function: one
   that stands where a value starts, inside a statement already open. A
   `fn` after `:`, `->`, `as` or `?` writes a type. A `fn` after the word
   `snapshot` stands where the word stood. The tokens before it count, and
   a comment between them and the `fn` changes nothing, by T335 of
   docs/audit/tests-findings.md. */
static bool anonymous_fn(const struct emitter *e)
{
    const struct piece *before = e->tok;

    if (!e->stmt.open || before == NULL || before->kind != PIECE_TOKEN) {
        return false;
    }
    if (before->token->kind == TOKEN_IDENT && before->length == 8 &&
        memcmp(e->src + before->offset, "snapshot", 8) == 0) {
        before = e->tok2;
        if (before == NULL || before->kind != PIECE_TOKEN) {
            return false;
        }
    }
    switch (before->token->kind) {
    case TOKEN_ASSIGN:
    case TOKEN_LPAREN:
    case TOKEN_LBRACKET:
    case TOKEN_COMMA:
    case TOKEN_RETURN:
    case TOKEN_YIELD:
    case TOKEN_FAT_ARROW:
    case TOKEN_QUESTION_QUESTION:
        return true;
    default:
        return false;
    }
}

/* The ordinary comments that stand behind the `{` at index, on its line.
   They keep their place there, so the line of the brace ends after them,
   by T333 of docs/audit/tests-findings.md. */
static void keep_comments_behind(struct emitter *e, const struct piece_list *l,
                                 size_t index)
{
    int line = l->items[index].end_line;
    size_t i = index + 1;

    while (i < l->count && l->items[i].kind == PIECE_COMMENT &&
           l->items[i].line == line) {
        append_piece(e, &l->items[i], true);
        i++;
    }
    e->written = i;
}

/* DESIGN: the body of an anonymous function opens on the line of its
   signature. It indents one tab past that line, as a statement block
   does. Its `}` opens the line that goes on with the expression around
   it, at the indent of that line. A body written on one line stays. */
static void emit_anonymous_open(struct emitter *e, const struct piece_list *l,
                                const struct piece *p)
{
    bool inlined = e->inlined > 0 ||
                   (p->match > 0 && l->items[p->match].end_line == p->line);
    struct frame f;

    memset(&f, 0, sizeof f);
    e->anonymous = false;
    f.kind = BRACE_ANONYMOUS;
    f.inlined = inlined;
    f.saved = e->stmt;
    f.depth = e->depth;
    f.cont = e->cont;
    f.do_tail = e->do_tail;
    f.brackets = e->brackets;
    if (e->brackets > 0) {
        f.bracket_type = files_array(e->brackets, sizeof *f.bracket_type);
        memcpy(f.bracket_type, e->bracket_type,
               e->brackets * sizeof *f.bracket_type);
    }
    append_piece(e, p, space_before(e, p));
    push_frame(e, f);
    e->brackets = 0;
    reset_statement(e);
    if (inlined) {
        e->inlined++;
        return;
    }
    keep_comments_behind(e, l, (size_t)(p - l->items));
    flush(e);
    e->depth = f.depth + (f.cont ? 1 : 0) + 1;
    e->cont = false;
}

static void emit_anonymous_close(struct emitter *e, const struct piece *p,
                                 struct frame *f)
{
    if (f->inlined) {
        e->inlined--;
        append_piece(e, p, true);
    } else {
        flush(e);
        e->depth = f->depth;
        e->cont = f->cont;
        append_piece(e, p, false);
    }
    e->stmt = f->saved;
    e->do_tail = f->do_tail;
    e->brackets = 0;
    while (e->brackets < f->brackets) {
        push_bracket(e, f->bracket_type[e->brackets]);
    }
    free(f->bracket_type);
}

/* Whether the piece p is the token kind. */
static bool is_token(const struct piece *p, enum token_kind kind)
{
    return p != NULL && p->kind == PIECE_TOKEN && p->token->kind == kind;
}

static void emit_brace_open(struct emitter *e, const struct piece_list *l,
                            const struct piece *p)
{
    enum brace_kind kind = classify(e);
    bool inlined = e->inlined > 0 ||
                   (p->match > 0 && l->items[p->match].end_line == p->line);
    struct frame f;

    if (e->anonymous && e->brackets == e->anonymous_brackets) {
        emit_anonymous_open(e, l, p);
        return;
    }
    /* A block inside brackets, the handler of a call in the parentheses
       of a condition or in an argument, interrupts the expression as the
       body of an anonymous function does. Its statements end at their
       `;` and stand one tab in from the line of the `{`, T190 of
       docs/audit/tests-findings.md. */
    if (kind == BRACE_BLOCK && e->brackets > 0) {
        emit_anonymous_open(e, l, p);
        return;
    }
    memset(&f, 0, sizeof f);
    if (!inlined && (kind == BRACE_ITEM || !e->stmt.open)) {
        flush(e);
        e->cont = false;
    }
    /* The brace of a block that opens its line, after a line comment,
       stands at the indent of its statement, by T321 of
       docs/audit/tests-findings.md. */
    if (kind == BRACE_BLOCK && e->line.length == 0) {
        e->cont = false;
    }
    f.kind = kind;
    f.inlined = inlined;
    f.from_do = e->stmt.first == TOKEN_DO;
    f.handler = e->stmt.first != TOKEN_CATCH && e->stmt.first != TOKEN_TRY &&
                (is_token(e->tok, TOKEN_CATCH) ||
                 (is_token(e->tok, TOKEN_IDENT) &&
                  is_token(e->tok2, TOKEN_CATCH)));
    f.saved = e->stmt;
    append_piece(e, p, space_before(e, p));
    push_frame(e, f);
    if (inlined) {
        e->inlined++;
        e->stmt.colons = 0;
        return;
    }
    keep_comments_behind(e, l, (size_t)(p - l->items));
    flush(e);
    e->cont = false;
    e->depth++;
    reset_statement(e);
}

static void emit_brace_close(struct emitter *e, const struct piece *p)
{
    struct frame f;

    if (e->frame_count == 0) {
        append_piece(e, p, space_before(e, p));
        return;
    }
    f = e->frames[--e->frame_count];
    if (f.kind == BRACE_ANONYMOUS) {
        emit_anonymous_close(e, p, &f);
        return;
    }
    if (f.inlined) {
        e->inlined--;
        append_piece(e, p, true);
        if (f.kind == BRACE_LITERAL || f.handler) {
            e->stmt = f.saved;
        } else {
            reset_statement(e);
        }
        return;
    }
    flush(e);
    e->cont = false;
    if (e->depth > 0) {
        e->depth--;
    }
    append_piece(e, p, false);
    if (f.kind == BRACE_LITERAL || f.handler) {
        e->stmt = f.saved;
    } else {
        reset_statement(e);
    }
    e->after_do = f.from_do;
}

/* The braces of a direct import open and close a list as brackets do,
   so a comma inside it ends nothing. Returns whether p is one. */
static bool emit_import_brace(struct emitter *e, const struct piece *p)
{
    enum token_kind kind = p->token->kind;

    if (p->import_list && kind == TOKEN_LBRACE) {
        note_token(e, kind);
        append_piece(e, p, space_before(e, p));
        push_bracket(e, false);
        return true;
    }
    if (p->import_list && kind == TOKEN_RBRACE) {
        note_token(e, kind);
        append_piece(e, p, space_before(e, p));
        close_brackets(e, 1);
        return true;
    }
    return false;
}

/* The angle brackets of type arguments open and close a list as
   brackets do, so a `:` or a `,` inside one ends nothing. Returns
   whether p is one. */
static bool emit_angle(struct emitter *e, const struct piece *p)
{
    enum token_kind kind = p->token->kind;

    if (p->angle_open) {
        note_token(e, kind);
        append_piece(e, p, space_before(e, p));
        push_bracket(e, true);
        return true;
    }
    if (p->angle_close > 0) {
        note_token(e, kind);
        append_piece(e, p, space_before(e, p));
        close_brackets(e, (size_t)p->angle_close);
        return true;
    }
    return false;
}

static void emit_token(struct emitter *e, const struct piece_list *l,
                       size_t index, const struct piece *p)
{
    enum token_kind kind = p->token->kind;
    bool space;

    if (emit_import_brace(e, p)) {
        return;
    }
    switch (kind) {
    case TOKEN_LBRACE:
        emit_brace_open(e, l, p);
        return;
    case TOKEN_RBRACE:
        emit_brace_close(e, p);
        return;
    case TOKEN_LPAREN: {
        /* `fn allow(...)` declares a function of that name, and
           `x.allow(...)` calls one. */
        bool clause = clause_word(e, e->prev) &&
                      !(e->prev2 != NULL && e->prev2->kind == PIECE_TOKEN &&
                        (e->prev2->token->kind == TOKEN_FN ||
                         e->prev2->token->kind == TOKEN_DOT ||
                         e->prev2->token->kind == TOKEN_QUESTION_DOT));
        note_token(e, kind);
        append_piece(e, p, space_before(e, p));
        push_bracket(e, false);
        if (clause) {
            e->clause_depth = e->brackets;
            e->clause_name = true;
            e->clause_statement = e->stmt_start == e->prev2;
        }
        return;
    }
    case TOKEN_LBRACKET: {
        /* `[8]int` and `[]byte` open a type, and `a[i]` an index. The
           second bracket of `[][]i32` opens one as well. */
        bool type = e->type_bracket || !last_ends_value(e);
        note_token(e, kind);
        append_piece(e, p, space_before(e, p));
        push_bracket(e, type);
        return;
    }
    case TOKEN_RPAREN:
    case TOKEN_RBRACKET:
        note_token(e, kind);
        append_piece(e, p, space_before(e, p));
        if (e->brackets > 0) {
            close_brackets(e, 1);
            e->type_bracket = kind == TOKEN_RBRACKET &&
                              e->bracket_type[e->brackets];
        }
        /* A clause before a statement ends at its `)`, and the statement
           it covers opens the next line, which continues nothing. */
        if (e->clause_depth > 0 && e->brackets < e->clause_depth) {
            e->clause_depth = 0;
            e->clause_name = false;
            if (e->clause_statement && e->brackets == 0) {
                reset_statement(e);
            }
        }
        return;
    case TOKEN_SEMICOLON:
        append_piece(e, p, space_before(e, p));
        /* A `fn` after `=` that reaches the `;` without a body was the
           type of `type Op = fn(int) -> int;` and opened no anonymous
           function, by T025. */
        if (e->anonymous && e->brackets == e->anonymous_brackets) {
            e->anonymous = false;
        }
        if (e->brackets == 0 && e->inlined == 0) {
            /* One statement per line ends the line here, unless an
               ordinary comment stands behind the `;`. A comment keeps
               its position, so the line ends after it. */
            if (index + 1 >= l->count ||
                l->items[index + 1].kind != PIECE_COMMENT ||
                l->items[index + 1].line != p->end_line) {
                flush(e);
                e->cont = false;
            }
            reset_statement(e);
            e->do_tail = false;
            e->after_do = false;
        }
        return;
    case TOKEN_COMMA:
        append_piece(e, p, space_before(e, p));
        if (e->clause_depth > 0 && e->brackets == e->clause_depth) {
            e->clause_name = false;
        }
        /* A comma at the level of a brace ends a field, an arm or a
           case wherever it stands. The colons of the next one then count
           from none. The word that governs the statement stands over the
           comma. The second name of `for i, x in items` opens no
           statement of its own, and the arm after `Circle c => { },` is
           a block as well. */
        if (e->brackets == 0) {
            e->stmt.colons = 0;
            if (e->inlined == 0) {
                e->stmt.open = false;
                e->stmt.first = TOKEN_EOF;
            }
        }
        return;
    default:
        break;
    }
    if (emit_angle(e, p)) {
        return;
    }
    if (kind == TOKEN_WHILE && joins_do(e, index)) {
        e->do_tail = true;
    }
    e->after_do = false;
    /* The space is read before the token joins the statement, because a
       colon reads the colons the statement holds already. */
    space = space_before(e, p);
    if (!e->stmt.open) {
        e->stmt_start = p;
    }
    /* An anonymous function declares no item, so its `fn` leaves the
       statement as it is. */
    if (kind == TOKEN_FN && anonymous_fn(e)) {
        e->anonymous = true;
        e->anonymous_brackets = e->brackets;
        append_piece(e, p, space);
        return;
    }
    note_token(e, kind);
    append_piece(e, p, space);
}

/* The n-th token from index on, past the comments and the doc comments
   between them, or NULL past the last. */
static const struct piece *token_ahead(const struct piece_list *l,
                                       size_t index, size_t n)
{
    size_t i;

    for (i = index; i < l->count; i++) {
        const struct piece *p = &l->items[i];
        if (p->dropped || p->kind != PIECE_TOKEN || is_doc(p->token->kind)) {
            continue;
        }
        if (n == 0) {
            return p;
        }
        n--;
    }
    return NULL;
}

/* Whether the token piece p is the identifier word. */
static bool piece_is_word(const struct emitter *e, const struct piece *p,
                          const char *word)
{
    size_t n = strlen(word);

    return p != NULL && p->token->kind == TOKEN_IDENT && p->length == n &&
           memcmp(e->src + p->offset, word, n) == 0;
}

/* Whether the tokens from index open a member of a body, as
   parser_starts_member of src/antic/parser_decl.c reads them. */
static bool opens_member(const struct emitter *e, const struct piece_list *l,
                         size_t index)
{
    const struct piece *p = token_ahead(l, index, 0);
    size_t at = 0;

    if (p == NULL) {
        return false;
    }
    if (p->token->kind == TOKEN_PUB || p->token->kind == TOKEN_PROTECTED ||
        p->token->kind == TOKEN_EXPORT) {
        at = 1;
        p = token_ahead(l, index, at);
        if (p == NULL) {
            return false;
        }
    }
    switch (p->token->kind) {
    case TOKEN_FN:
    case TOKEN_EXPORT:
    case TOKEN_PUB:
    case TOKEN_ABSTRACT:
    case TOKEN_CONCRETE:
    case TOKEN_CONST:
    case TOKEN_STATIC:
        return true;
    default: {
        const struct piece *next = token_ahead(l, index, at + 1);
        return (piece_is_word(e, p, "final") ||
                piece_is_word(e, p, "operator") ||
                piece_is_word(e, p, "trace")) &&
               next != NULL && next->token->kind == TOKEN_FN;
    }
    }
}

/* DESIGN: a field of a class body or a value of an enum ends without its
   `,` at a line that opens a member, as class_body and enum_item of
   src/antic/parser_item.c read it, by T069 of
   docs/audit/tests-findings.md. The line of the member then carries no
   open statement, T293. A line that ends before a value, after the `:`
   or the `=` of the field, still goes on with it. */
static bool field_ends(const struct emitter *e, const struct piece_list *l,
                       size_t index)
{
    const struct frame *f;

    if (!e->stmt.open || e->brackets > 0 || e->frame_count == 0) {
        return false;
    }
    f = &e->frames[e->frame_count - 1];
    if (f->kind != BRACE_ITEM ||
        (f->saved.body != TOKEN_CLASS && f->saved.body != TOKEN_ENUM)) {
        return false;
    }
    return !last_opens_value(e) && opens_member(e, l, index);
}

/* Whether a line break of the source stands before the piece and the
   rules keep it. */
static bool breaks_line(struct emitter *e, const struct piece_list *l,
                        size_t index, const struct piece *p)
{
    enum token_kind kind;

    if (e->inlined > 0 || e->prev == NULL) {
        return false;
    }
    if (p->line <= e->prev->end_line) {
        return false;
    }
    if (p->kind != PIECE_TOKEN) {
        return true;
    }
    /* A line comment ends its line, so the piece after it opens the
       next one, the brace of a statement block among them, by T321 of
       docs/audit/tests-findings.md. */
    if (e->prev->kind == PIECE_COMMENT && e->src[e->prev->offset + 1] == '/') {
        return true;
    }
    kind = p->token->kind;
    /* `} else {` and `} while cond` each stand on one line, and the
       brace of a statement block opens on the line of its statement. */
    if (kind == TOKEN_ELSE && e->prev->kind == PIECE_TOKEN &&
        e->prev->token->kind == TOKEN_RBRACE) {
        return false;
    }
    if (kind == TOKEN_WHILE && joins_do(e, index)) {
        return false;
    }
    if (kind == TOKEN_LBRACE) {
        bool inlined = p->match > 0 && l->items[p->match].end_line == p->line;
        if (e->anonymous && e->brackets == e->anonymous_brackets) {
            return false;
        }
        /* An item body and a block that stands on its own open a line,
           and every other brace joins the statement before it. */
        return !inlined && (classify(e) == BRACE_ITEM || !e->stmt.open);
    }
    return true;
}

/* `union` after `fn`, `::` or `.` names a function, as the parser reads
   it, and is written as a name: no space before its `(` and no item
   brace after a statement that calls it. */
static void name_unions(struct token_list *tokens)
{
    size_t i;

    for (i = 1; i < tokens->count; i++) {
        enum token_kind before = tokens->items[i - 1].kind;
        if (tokens->items[i].kind == TOKEN_UNION &&
            (before == TOKEN_FN || before == TOKEN_COLON_COLON ||
             before == TOKEN_DOT || before == TOKEN_QUESTION_DOT)) {
            tokens->items[i].kind = TOKEN_IDENT;
        }
    }
}

/* A source may end inside the body of an anonymous function, which
   still lexes. Its frame then stays on the stack with the open brackets
   it saved, which only its `}` would have freed. */
static void emitter_free(struct emitter *e)
{
    size_t i;

    for (i = 0; i < e->frame_count; i++) {
        free(e->frames[i].bracket_type);
    }
    free(e->frames);
    free(e->bracket_type);
    text_free(&e->line);
}

bool fmt_source(const char *source, size_t length, struct text *out)
{
    struct arena arena = {0};
    struct token_list tokens = {0};
    struct piece_list pieces = {0};
    struct emitter e;
    size_t i;
    bool ok = false;

    memset(&e, 0, sizeof e);
    if (!antic_tokens(source, length, &arena, &tokens)) {
        goto done;
    }
    name_unions(&tokens);
    collect(source, length, &tokens, &pieces);
    pair_braces(&pieces);
    sort_import_lists(&pieces, source);
    mark_angles(&pieces, source);
    e.src = source;
    e.out = out;
    reset_statement(&e);
    for (i = 0; i < pieces.count; i++) {
        const struct piece *p = &pieces.items[i];
        if (p->dropped || i < e.written) {
            continue;
        }
        if (breaks_line(&e, &pieces, i, p)) {
            /* The condition of a `do` ends with its line, as antic reads
               it, unless the line ends inside a bracket or before a
               value. */
            bool goes_on = e.do_tail && (e.brackets > 0 ||
                                         last_opens_value(&e));
            bool ended = field_ends(&e, &pieces, i);
            flush(&e);
            if (ended) {
                reset_statement(&e);
            }
            e.cont = e.stmt.open && (!e.do_tail || goes_on);
            if (e.do_tail && !goes_on) {
                reset_statement(&e);
                e.do_tail = false;
            }
        }
        if (p->blank_before && e.line.length == 0) {
            e.blank = true;
        }
        if (p->kind == PIECE_COMMENT) {
            emit_comment(&e, p);
        } else if (is_doc(p->token->kind)) {
            flush(&e);
            e.cont = false;
            emit_doc(&e, p);
        } else {
            emit_token(&e, &pieces, i, p);
        }
    }
    flush(&e);
    ok = true;

done:
    emitter_free(&e);
    free(pieces.items);
    lexer_token_list_free(&tokens);
    arena_free(&arena);
    return ok;
}

int fmt_run(const char *const *paths, size_t count, bool check)
{
    struct text source = {0};
    struct text formed = {0};
    size_t changed = 0;
    int status = 0;
    size_t i;

    /* Both texts serve every file and are freed once after the last. */
    for (i = 0; i < count; i++) {
        source.length = 0;
        formed.length = 0;
        if (!files_read_reported(paths[i], &source)) {
            status = 1;
        } else if (!fmt_source(text_cstr(&source), source.length, &formed)) {
            /* A source the lexer refuses is the front end's to report,
               and the canonical form of it is unknown, so it stays as it
               is. */
            say_anti("%s does not lex and stays as it is\n",
                     paths[i]);
            status = 1;
        } else if (formed.length != source.length ||
                   memcmp(text_cstr(&formed), text_cstr(&source),
                          formed.length) != 0) {
            changed++;
            printf("%s\n", paths[i]);
            if (!check && !files_replace(paths[i], &formed)) {
                status = 1;
            }
        }
    }
    text_free(&source);
    text_free(&formed);
    if (check && changed > 0) {
        status = 1;
    }
    return status;
}
