/* The tokens, the literals, the doc comments and the errors of the
   lexer, and the bounds on the nesting of a format and on the count of
   its messages. */

#include "../binary_stdio.h"
#include "check.h"
#include "alloc.h"
#include "arena.h"
#include "diagnostic.h"
#include "lexer.h"
#include "text.h"

#include <stdlib.h>

struct lexed {
    struct arena arena;
    struct diagnostics diags;
    struct token_list tokens;
    bool ok;
};

static void lex_n(struct lexed *l, const char *source, size_t length)
{
    memset(l, 0, sizeof *l);
    l->ok = lexer_lex(source, length, &l->arena, &l->diags, &l->tokens);
}

static void lex_s(struct lexed *l, const char *source)
{
    lex_n(l, source, strlen(source));
}

static void done(struct lexed *l)
{
    lexer_token_list_free(&l->tokens);
    diagnostics_free(&l->diags);
    arena_free(&l->arena);
}

#define FLOAT_DIGITS "a float literal needs digits on both sides of `.`"

static void kinds(const char *source, const enum token_kind *expected,
                  size_t n)
{
    struct lexed l;
    size_t i;

    lex_s(&l, source);
    CHECK(l.ok);
    CHECK(l.tokens.count == n + 1);
    for (i = 0; i < n && i < l.tokens.count; i++) {
        if (l.tokens.items[i].kind != expected[i]) {
            check_failures++;
            fprintf(stderr, "%s: token %zu is %s, expected %s\n", source, i,
                    lexer_token_kind_name(l.tokens.items[i].kind),
                    lexer_token_kind_name(expected[i]));
        }
    }
    CHECK(l.tokens.count > 0 &&
          l.tokens.items[l.tokens.count - 1].kind == TOKEN_EOF);
    done(&l);
}

/* source holds count words, each an identifier. */
static void names(const char *source, size_t count)
{
    static const enum token_kind ident[] = {
        TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT,
        TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT,
        TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT, TOKEN_IDENT};

    kinds(source, ident, count);
}

static void integer(const char *source, uint64_t value)
{
    struct lexed l;

    lex_s(&l, source);
    CHECK(l.ok && l.tokens.count == 2);
    CHECK(l.tokens.items[0].kind == TOKEN_INT);
    CHECK(l.tokens.items[0].value.integer == value);
    done(&l);
}

static void floating(const char *source, const char *digits)
{
    struct lexed l;

    lex_s(&l, source);
    CHECK(l.ok && l.tokens.count == 2);
    CHECK(l.tokens.items[0].kind == TOKEN_FLOAT);
    CHECK(l.tokens.items[0].value.text.length == strlen(digits));
    CHECK(memcmp(l.tokens.items[0].value.text.bytes, digits,
                 strlen(digits)) == 0);
    done(&l);
}

static void character(const char *source, uint32_t value)
{
    struct lexed l;

    lex_s(&l, source);
    CHECK(l.ok && l.tokens.count == 2);
    CHECK(l.tokens.items[0].kind == TOKEN_CHAR);
    CHECK(l.tokens.items[0].value.character == value);
    done(&l);
}

static void string(const char *source, enum token_kind kind,
                   const char *bytes, size_t length)
{
    struct lexed l;

    lex_s(&l, source);
    CHECK(l.ok && l.tokens.count == 2);
    CHECK(l.tokens.items[0].kind == kind);
    CHECK(l.tokens.items[0].value.text.length == length);
    CHECK(memcmp(l.tokens.items[0].value.text.bytes, bytes, length) == 0);
    done(&l);
}

static void error_n(const char *source, size_t length, int line, int column,
                    const char *message)
{
    struct lexed l;

    lex_n(&l, source, length);
    CHECK(!l.ok);
    CHECK(l.diags.count >= 1);
    if (l.diags.count >= 1) {
        CHECK(l.diags.items[0].line == line);
        CHECK(l.diags.items[0].column == column);
        CHECK_STR(l.diags.items[0].message, message);
    }
    done(&l);
}

static void error(const char *source, int line, int column,
                  const char *message)
{
    error_n(source, strlen(source), line, column, message);
}

/* The pieces of the one interpolated literal in source. Each is written
   as its text in quotes, then its tokens in parentheses with the text
   after the colon, as in "a"(x:>4)"b". */
static void pieces(const char *source, const char *expected)
{
    struct lexed l;
    struct text out = {0};
    size_t i;
    size_t k;

    lex_s(&l, source);
    CHECK(l.ok && l.tokens.count == 2);
    if (l.ok && l.tokens.count == 2 && l.tokens.items[0].kind == TOKEN_FORMAT) {
        const struct token *t = &l.tokens.items[0];
        for (i = 0; i < t->value.format.count; i++) {
            const struct format_piece *p = &t->value.format.pieces[i];
            text_append(&out, "\"");
            text_append_bytes(&out, p->text.bytes, p->text.length);
            text_append(&out, "\"");
            if (p->token_count == 0) {
                continue;
            }
            text_append(&out, "(");
            for (k = 0; p->tokens[k].kind != TOKEN_EOF; k++) {
                if (k > 0) {
                    text_append(&out, " ");
                }
                text_append_bytes(&out, source + p->tokens[k].offset,
                                  p->tokens[k].length);
            }
            if (p->spec.bytes != NULL) {
                text_append(&out, ":");
                text_append_bytes(&out, p->spec.bytes, p->spec.length);
            }
            text_append(&out, ")");
        }
    } else {
        check_failures++;
    }
    CHECK_STR(text_cstr(&out), expected);
    text_free(&out);
    done(&l);
}

/* The kinds and texts of the doc tokens in source, one per line of out as
   kind:text with newlines written as |. */
static void docs(const char *source, const char *expected)
{
    struct lexed l;
    struct text out = {0};
    size_t i;
    size_t k;

    lex_s(&l, source);
    CHECK(l.ok);
    for (i = 0; i < l.tokens.count; i++) {
        const struct token *t = &l.tokens.items[i];
        if (t->kind != TOKEN_DOC && t->kind != TOKEN_MODULE_DOC) {
            continue;
        }
        text_append(&out, t->kind == TOKEN_DOC ? "doc:" : "module_doc:");
        for (k = 0; k < t->value.text.length; k++) {
            char c = t->value.text.bytes[k] == '\n' ? '|'
                                                    : t->value.text.bytes[k];
            text_append_bytes(&out, &c, 1);
        }
        text_append(&out, "\n");
    }
    CHECK_STR(text_cstr(&out), expected);
    text_free(&out);
    done(&l);
}

/* An `f"..."` nested n levels deep in the `{expr}` of the one around it.
   Each level needs one `#` more than the level inside it. */
static char *nested_formats(size_t n)
{
    struct text out = {0};
    size_t level;
    size_t k;

    text_append(&out, "1");
    for (level = 0; level < n; level++) {
        struct text around = {0};
        text_append(&around, "f");
        for (k = 0; k < level; k++) {
            text_append(&around, "#");
        }
        text_append(&around, "\"{");
        text_append_bytes(&around, out.data, out.length);
        text_append(&around, "}\"");
        for (k = 0; k < level; k++) {
            text_append(&around, "#");
        }
        text_free(&out);
        out = around;
    }
    return out.data;
}

/* The lexer recurses once per level of nested `f"..."`, and refuses a
   literal nested deeper than LEX_FORMAT_DEPTH_MAX. */
static void format_depth(void)
{
    struct lexed l;
    char *source = nested_formats(LEX_FORMAT_DEPTH_MAX);

    lex_s(&l, source);
    CHECK(l.ok);
    CHECK(l.tokens.count == 2 && l.tokens.items[0].kind == TOKEN_FORMAT);
    done(&l);
    free(source);
    source = nested_formats(LEX_FORMAT_DEPTH_MAX + 1);
    lex_s(&l, source);
    CHECK(!l.ok);
    CHECK(l.diags.count == 1);
    if (l.diags.count == 1) {
        CHECK_STR(l.diags.items[0].message,
                  "interpolated string literals nested deeper than 256 "
                  "levels");
    }
    CHECK(l.tokens.count == 2 && l.tokens.items[0].kind == TOKEN_ERROR);
    done(&l);
    free(source);
}

/* A source of bad bytes gives LEX_ERRORS_MAX errors and one that says the
   lexer stopped, not one per byte. Errors inside one literal, its
   placeholders among them, count toward the same cap. */
static void error_cap(void)
{
    struct lexed l;
    size_t length = 100000;
    char *source = alloc_zeroed(length, 1);
    size_t i;

    memset(source, '@', length);
    lex_n(&l, source, length);
    CHECK(!l.ok);
    CHECK(l.diags.count == LEX_ERRORS_MAX + 1);
    if (l.diags.count == LEX_ERRORS_MAX + 1) {
        CHECK_STR(l.diags.items[LEX_ERRORS_MAX].message,
                  "more than 100 errors, the lexer stops here");
        CHECK(l.diags.items[LEX_ERRORS_MAX].column == LEX_ERRORS_MAX + 1);
    }
    CHECK(l.tokens.count == LEX_ERRORS_MAX + 2);
    CHECK(l.tokens.items[l.tokens.count - 1].kind == TOKEN_EOF);
    done(&l);
    source[0] = '"';
    for (i = 1; i + 1 < length; i += 2) {
        source[i] = '\\';
        source[i + 1] = 'q';
    }
    lex_n(&l, source, length);
    CHECK(!l.ok);
    CHECK(l.diags.count == LEX_ERRORS_MAX + 1);
    done(&l);
    /* Errors in a run of placeholders count toward the cap as well, and
       the one past it ends the run, by M306 of docs/audit/summary.md. */
    memcpy(source, "f\"", 2);
    for (i = 2; i + 3 < length; i += 3) {
        memcpy(source + i, "{@}", 3);
    }
    source[i] = '"';
    lex_n(&l, source, i + 1);
    CHECK(!l.ok);
    CHECK(l.diags.count == LEX_ERRORS_MAX + 1);
    if (l.diags.count == LEX_ERRORS_MAX + 1) {
        CHECK_STR(l.diags.items[LEX_ERRORS_MAX].message,
                  "more than 100 errors, the lexer stops here");
    }
    CHECK(l.tokens.count == 2 && l.tokens.items[0].kind == TOKEN_ERROR);
    done(&l);
    /* One placeholder past the cap says once that the lexer stops, and
       neither the placeholders after it nor the source after the literal
       is read. */
    memcpy(source, "f\"{", 3);
    memset(source + 3, '@', 300);
    memcpy(source + 303, "}{", 2);
    memset(source + 305, '@', 300);
    memcpy(source + 605, "}\" @@@", 6);
    lex_n(&l, source, 611);
    CHECK(!l.ok);
    CHECK(l.diags.count == LEX_ERRORS_MAX + 1);
    CHECK(l.tokens.count == 2 && l.tokens.items[0].kind == TOKEN_ERROR);
    done(&l);
    free(source);
}

void test_lexer(void)
{
    error_cap();
    format_depth();
    /* Consecutive lines of one marker form one token. Common leading
       whitespace is stripped, so the line and block forms give one text. */
    docs("/// Dot product.\n///\n///     indented\nfn f() {}",
         "doc:Dot product.||    indented\n");
    docs("/**\n    Dot product.\n\n        indented\n*/\nfn f() {}",
         "doc:Dot product.||    indented\n");
    /* One line holds the opener, the text and the closer. */
    docs("/" "** Dot product. */\nfn f() {}", "doc:Dot product.\n");
    docs("/" "*!  Guide.  */\nfn f() {}", "module_doc:Guide.\n");
    docs("/" "** */\nfn f() {}", "doc:\n");
    /* [L-3]: `//#` and `//#!` are ordinary comments, in both forms. One
       between two lines of a doc comment ends the first, as `//` does. */
    docs("//! Guide.\n//#! Build notes.\n//# Invariant.\nstruct S { a: int }",
         "module_doc:Guide.\n");
    docs("/" "*#! Build notes. */\n/" "*# Invariant. */\nstruct S { a: int }",
         "");
    docs("/// One.\n//# Between.\n/// Two.\nfn f() {}", "doc:One.\ndoc:Two.\n");
    error("fn f() {}\n/" "*# Open.", 2, 1, "unterminated block comment");
    /* A line of a doc comment that ends with CR and LF holds no CR. */
    docs("/// Dot\r\n/// product.\r\nfn f() {}", "doc:Dot|product.\n");
    /* The last line of a source is a doc comment without a line end. */
    docs("fn f() {}\n/// Last.", "doc:Last.\n");
    /* Split the openers so that a comment scanner does not read them as
       comments. */
    docs("/" "*!\n  Guide.\n*/\n/" "*#!\n  Notes.\n*/\n/" "*#\n  Keep.\n*/\n"
         "fn f() {}",
         "module_doc:Guide.\n");
    /* Four slashes, an empty block and three stars stay ordinary. */
    docs("//// rule\n/**/\n/*** banner */\nfn f() {}", "");
    /* A block of more than one line whose lines end with CR and LF holds
       no CR, and a star in a block of one line is text. */
    docs("/" "**\r\n    Dot product.\r\n*" "/\r\nfn f() {}",
         "doc:Dot product.\n");
    docs("/" "** Gives a * b. *" "/\nfn f() {}", "doc:Gives a * b.\n");
    /* A block of one line that the source ends inside never ends. */
    error("fn f() {}\n/" "** Last.", 2, 1, "unterminated block comment");
    /* The category that `--dump-tokens` prints for the kinds that its
       tests of a whole source do not hold. */
    CHECK_STR(lexer_token_category(TOKEN_BYTES), "string_lit");
    CHECK_STR(lexer_token_category(TOKEN_FORMAT), "string_lit");
    CHECK_STR(lexer_token_category(TOKEN_MODULE_DOC), "doc");
    {
        static const enum token_kind k[] = {
            TOKEN_FN, TOKEN_IDENT, TOKEN_LPAREN, TOKEN_RPAREN, TOKEN_ARROW,
            TOKEN_IDENT, TOKEN_LBRACE, TOKEN_RETURN, TOKEN_INT,
            TOKEN_SEMICOLON, TOKEN_RBRACE};
        kinds("fn main() -> int { return 42; }", k, sizeof k / sizeof k[0]);
    }
    {
        static const enum token_kind k[] = {
            TOKEN_DOT_DOT, TOKEN_ELLIPSIS, TOKEN_DOT, TOKEN_ARROW, TOKEN_MINUS,
            TOKEN_MINUS_ASSIGN, TOKEN_EQ, TOKEN_ASSIGN, TOKEN_NE, TOKEN_BANG,
            TOKEN_LE, TOKEN_SHL, TOKEN_SHL_ASSIGN, TOKEN_LT, TOKEN_GE,
            TOKEN_SHR, TOKEN_SHR_ASSIGN, TOKEN_GT, TOKEN_AND_AND, TOKEN_AMP,
            TOKEN_AMP_ASSIGN, TOKEN_OR_OR, TOKEN_PIPE, TOKEN_PIPE_ASSIGN,
            TOKEN_CARET, TOKEN_CARET_ASSIGN, TOKEN_TILDE, TOKEN_PLUS,
            TOKEN_PLUS_ASSIGN, TOKEN_STAR, TOKEN_STAR_ASSIGN, TOKEN_SLASH,
            TOKEN_SLASH_ASSIGN, TOKEN_PERCENT, TOKEN_PERCENT_ASSIGN,
            TOKEN_COMMA, TOKEN_COLON, TOKEN_SEMICOLON,
            TOKEN_LBRACKET,
            TOKEN_RBRACKET, TOKEN_LPAREN, TOKEN_RPAREN, TOKEN_LBRACE,
            TOKEN_RBRACE};
        kinds(".. ... . -> - -= == = != ! <= << <<= < >= >> >>= > && & &= "
              "|| | |= ^ ^= ~ + += * *= / /= % %= , : ; [ ] ( ) { }",
              k, sizeof k / sizeof k[0]);
    }
    /* [L-14]: every token that Anti has beside those of C: here, in the list
       above and in the next four. `values_operators_of_c_refused` of
       tests/matrix/ holds the refusal of `?:`. */
    {
        static const enum token_kind k[] = {
            TOKEN_FAT_ARROW, TOKEN_ARROW, TOKEN_DOT, TOKEN_LBRACE,
            TOKEN_GT, TOKEN_GT};
        kinds("=> -> .{ > >", k, sizeof k / sizeof k[0]);
    }
    /* `??` is one token, as `?*` is, and a lone `?` stays one, before a
       `.` as well. */
    {
        static const enum token_kind k[] = {
            TOKEN_IDENT, TOKEN_QUESTION_QUESTION, TOKEN_IDENT,
            TOKEN_QUESTION, TOKEN_DOT, TOKEN_IDENT, TOKEN_QUESTION_STAR,
            TOKEN_IDENT, TOKEN_AS, TOKEN_QUESTION, TOKEN_STAR, TOKEN_IDENT};
        kinds("a ?? b?.c ?*d as? *e", k, sizeof k / sizeof k[0]);
    }
    /* A `?` that touches `as` belongs to it, and one after a space opens
       the type. */
    {
        static const enum token_kind k[] = {
            TOKEN_AS, TOKEN_QUESTION, TOKEN_STAR, TOKEN_IDENT,
            TOKEN_AS, TOKEN_QUESTION_STAR, TOKEN_IDENT,
            TOKEN_IDENT, TOKEN_QUESTION_STAR, TOKEN_IDENT};
        kinds("as?*e as ?*e has?*e", k, sizeof k / sizeof k[0]);
    }
    /* The wrapping operators are one token each. A `%` after the plain
       operator joins it, and a `=` after that makes the compound
       assignment. A `%` after `<<` and a `|` after `+` are tokens of
       their own. */
    {
        static const enum token_kind k[] = {
            TOKEN_IDENT, TOKEN_PLUS_WRAP, TOKEN_IDENT, TOKEN_MINUS_WRAP,
            TOKEN_IDENT, TOKEN_STAR_WRAP, TOKEN_IDENT, TOKEN_SHL,
            TOKEN_PERCENT, TOKEN_IDENT, TOKEN_PLUS, TOKEN_PIPE,
            TOKEN_IDENT, TOKEN_SHL, TOKEN_PERCENT_ASSIGN,
            TOKEN_PLUS, TOKEN_PERCENT_ASSIGN, TOKEN_OR_OR};
        kinds("a +% b -% c *% d <<% e +| f <<%= + %= ||", k,
              sizeof k / sizeof k[0]);
    }
    {
        static const enum token_kind k[] = {
            TOKEN_PLUS_WRAP_ASSIGN, TOKEN_MINUS_WRAP_ASSIGN,
            TOKEN_STAR_WRAP_ASSIGN, TOKEN_PLUS_WRAP, TOKEN_ASSIGN};
        kinds("+%= -%= *%= +% =", k, sizeof k / sizeof k[0]);
    }
    /* [L-10]: the 41 reserved words, in its order. */
    {
        static const enum token_kind k[] = {
            TOKEN_ABSTRACT, TOKEN_ALLOC, TOKEN_AS, TOKEN_ASSERT, TOKEN_BREAK,
            TOKEN_CATCH, TOKEN_CLASS, TOKEN_CONCRETE, TOKEN_CONST,
            TOKEN_CONTINUE, TOKEN_DEFER, TOKEN_DELETE, TOKEN_DO, TOKEN_ELSE,
            TOKEN_ENUM, TOKEN_EXPORT, TOKEN_EXTERN, TOKEN_FAIL, TOKEN_FALSE,
            TOKEN_FN, TOKEN_FOR, TOKEN_IF, TOKEN_IMPLEMENTS, TOKEN_IMPORT,
            TOKEN_IN, TOKEN_INHERITS, TOKEN_INTERFACE, TOKEN_LET, TOKEN_NONE,
            TOKEN_PUB, TOKEN_RETURN, TOKEN_SELF, TOKEN_SIZE_OF, TOKEN_STRUCT,
            TOKEN_SWITCH, TOKEN_TESTS, TOKEN_TRUE, TOKEN_TRY, TOKEN_UNION,
            TOKEN_WHILE, TOKEN_YIELD};
        kinds("abstract alloc as assert break catch class concrete const "
              "continue defer delete do else enum export extern fail false fn "
              "for if implements import in inherits interface let none pub "
              "return self size_of struct switch tests true try union while "
              "yield",
              k, sizeof k / sizeof k[0]);
    }
    /* The words of v1 that a later step removes with their forms. */
    {
        static const enum token_kind k[] = {
            TOKEN_HERE};
        kinds("here", k, sizeof k / sizeof k[0]);
    }
    /* Identifiers: the contextual words of L-11, the type names of L-12 and
       words that earlier versions reserved. */
    names("align allow by fatal free framework keep link may never operator own "
          "packed super worker",
          15);
    names("dup destroy", 2);
    names("bool byte char f32 f64 i8 i16 i32 i64 int str u8 u16 u32 u64", 15);
    names("constraint is type", 3);
    names("thread float uint c_int use singleton internal protected r b br _ "
          "Fn c_",
          14);
    names("static atomic", 2);
    {
        static const enum token_kind k[] = {TOKEN_IDENT, TOKEN_IDENT};
        kinds("a // comment\nb", k, 2);
        /* [L-4]: any whitespace separates two tokens. The layout stands in
           tests/fmt/loose.expected, and `anti check` names a file that
           differs from it in tests/check/messages.cmake. */
        kinds("a b", k, 2);
        kinds("\t a\r\n\n \t b \n", k, 2);
        kinds("a /* x /* y */ b", k, 2);
        /* [L-1]: a byte order mark is skipped, and a comment and a
           literal take a character outside ASCII. A byte above 7F
           elsewhere is refused below. A CR LF in a literal reads as LF. */
        kinds("\xEF\xBB\xBF" "a b", k, 2);
        kinds("a // \xC3\xA9\nb", k, 2);
        kinds("a /* \xC3\xA9 */ b", k, 2);
    }
    {
        static const enum token_kind k[] = {TOKEN_INT, TOKEN_DOT_DOT,
                                            TOKEN_IDENT};
        kinds("0..n", k, 3);
    }

    {
        struct lexed l;
        lex_s(&l, "fn\n  main");
        CHECK(l.ok && l.tokens.count == 3);
        CHECK(l.tokens.items[1].line == 2 && l.tokens.items[1].column == 3);
        CHECK(l.tokens.items[1].offset == 5 && l.tokens.items[1].length == 4);
        done(&l);
        lex_s(&l, "\xEF\xBB\xBF" "fn");
        CHECK(l.ok && l.tokens.items[0].line == 1 &&
              l.tokens.items[0].column == 1);
        done(&l);
    }

    /* [L-2]: a name is ASCII letters, digits and `_`, and starts with no
       digit. `42abc` is refused below. */
    names("_ _a a_1 A9 Z", 5);

    /* [L-5]: decimal and hex with `_` between digits. A leading 0, `0b`
       and `0o` are refused below, and `values_u8_literal_past_its_type` of
       tests/matrix/ holds the refusal of a value past its type. */
    integer("0", 0);
    integer("42", 42);
    integer("1_000_000", 1000000);
    integer("0xFF", 255);
    integer("0xdead_beef", 3735928559u);
    integer("18446744073709551615", UINT64_MAX);
    integer("0xFFFF_FFFF_FFFF_FFFF", UINT64_MAX);

    /* [L-6]: digits on both sides of the `.`, and an optional exponent. */
    floating("3.25", "3.25");
    floating("1.5e3", "1.5e3");
    floating("6.022_140_76e23", "6.02214076e23");
    floating("2.5E-3", "2.5E-3");
    floating("007.5", "007.5");

    /* [L-7]: one scalar value, with the escapes of a string. */
    character("'a'", 'a');
    character("'\\r'", '\r');
    character("'\\t'", '\t');
    character("'\\\\'", '\\');
    character("'\\\"'", '"');
    character("'\xC3\xA9'", 0xE9);
    character("'\\n'", '\n');
    character("'\\''", '\'');
    character("'\\x41'", 0x41);
    character("'\\u{1F600}'", 0x1F600);

    /* [L-8]: every escape. A `str` and a `char` refuse `\0` and a `\x`
       above 7F below, and a byte string takes both. */
    string("\"\\n\\r\\t\\\\\\\"\\'\\x7F\\u{10FFFF}\"", TOKEN_STRING,
           "\n\r\t\\\"'\x7F\xF4\x8F\xBF\xBF", 11);
    string("\"hi\"", TOKEN_STRING, "hi", 2);
    string("\"a\\nb\\t\\\\\\\"\"", TOKEN_STRING, "a\nb\t\\\"", 6);
    string("\"\\u{E9}\"", TOKEN_STRING, "\xC3\xA9", 2);
    string("\"\\x41\"", TOKEN_STRING, "A", 1);
    /* A literal may span lines, and a CRLF in one becomes a single LF.
       The bytes then do not depend on the line ending of the file. */
    string("\"line\r\nnext\"", TOKEN_STRING, "line\nnext", 9);
    string("\"line\nnext\"", TOKEN_STRING, "line\nnext", 9);
    string("r\"line\r\nnext\"", TOKEN_STRING, "line\nnext", 9);
    /* A CR that no LF follows stays as it is. */
    string("\"a\rb\"", TOKEN_STRING, "a\rb", 3);
    string("r\"a\\nb\"", TOKEN_STRING, "a\\nb", 4);
    string("#\"say \"hi\"\"#", TOKEN_STRING, "say \"hi\"", 8);
    string("#\"tab\\t\"#", TOKEN_STRING, "tab\t", 4);
    string("r##\"a\"#b\"##", TOKEN_STRING, "a\"#b", 4);
    string("b\"\\xff\\0\"", TOKEN_BYTES, "\xff\0", 2);
    string("b\"\xC3\xA9\"", TOKEN_BYTES, "\xC3\xA9", 2);
    string("br\"\\x\"", TOKEN_BYTES, "\\x", 2);
    string("b#\"\"\"#", TOKEN_BYTES, "\"", 1);
    /* `x"..."` holds hex pairs in either case. Whitespace between any two
       digits is ignored, so a literal may span lines. */
    string("x\"00 AB CC\"", TOKEN_BYTES, "\x00\xAB\xCC", 3);
    string("x\"deadBEEF\"", TOKEN_BYTES, "\xDE\xAD\xBE\xEF", 4);
    string("x\"0\t1\r\n  f F\"", TOKEN_BYTES, "\x01\xFF", 2);
    string("x\"\"", TOKEN_BYTES, "", 0);

    /* The prefixes are r, b, br, f, rf and x. Another word before a
       quote stays an identifier, and the quote starts a plain string. */
    {
        static const enum token_kind k[] = {TOKEN_IDENT, TOKEN_STRING};
        static const enum token_kind f[] = {TOKEN_FORMAT, TOKEN_IDENT};
        kinds("rb\"a\"", k, 2);
        kinds("u\"a\"", k, 2);
        kinds("hex\"a\"", k, 2);
        kinds("xr\"a\"", k, 2);
        kinds("bx\"a\"", k, 2);
        kinds("fx\"a\"", k, 2);
        kinds("f\"{a}\" b", f, 2);
        kinds("rf#\"{a}\"# b", f, 2);
    }

    /* An interpolated literal holds the text before each `{expr}`, the
       tokens of the expression and the text after its colon. `{{` and
       `}}` write a brace, and the raw form keeps every backslash. */
    pieces("f\"a{x}b{y:>10}c\"", "\"a\"(x)\"b\"(y:>10)\"c\"");
    pieces("f\"{{x}} {{{n}}}\"", "\"{x} {\"(n)\"}\"");
    pieces("f\"\\t{n}\\u{E9}\"", "\"\t\"(n)\"\xC3\xA9\"");
    pieces("rf\"C:\\t\\{n}\\n\"", "\"C:\\t\\\"(n)\"\\n\"");
    pieces("f\"{g(a, b):08.3f}\"", "\"\"(g ( a , b ):08.3f)\"\"");
    pieces("f\"{p { x: 1 }.x}\"", "\"\"(p { x : 1 } . x)\"\"");
    pieces("f\"{m.n} {a[i]:x}\"", "\"\"(m . n)\" \"(a [ i ]:x)\"\"");
    pieces("f\"{x:{w}}\"", "\"\"(x:{w})\"\"");
    pieces("f\"{x:}\"", "\"\"(x:)\"\"");
    pieces("f\"{ n /* a note */ }\"", "\"\"(n)\"\"");
    pieces("f#\"{g(\"}\")} \"q\"\"#", "\"\"(g ( \"}\" ))\" \"q\"\"");
    pieces("f\"{b // note\n}\"", "\"\"(b)\"\"");
    pieces("f\"{'}'}\"", "\"\"('}')\"\"");
    pieces("f\"\"", "\"\"");
    pieces("f\"a\r\n{b}\"", "\"a\n\"(b)\"\"");
    {
        /* The tokens of an expression carry their positions in the file. */
        struct lexed l;
        lex_s(&l, "f\"ab{x}\n{ y }\"");
        CHECK(l.ok && l.tokens.count == 2);
        if (l.ok && l.tokens.count == 2) {
            const struct format_piece *p = l.tokens.items[0].value.format.pieces;
            CHECK(l.tokens.items[0].value.format.count == 3);
            CHECK(p[0].line == 1 && p[0].column == 5);
            CHECK(p[0].tokens[0].line == 1 && p[0].tokens[0].column == 6);
            CHECK(p[1].line == 2 && p[1].column == 1);
            CHECK(p[1].tokens[0].line == 2 && p[1].tokens[0].column == 3);
            CHECK(p[1].length == 5);
        }
        done(&l);
    }

    error("a \xC3\xA9", 1, 3,
          "a character outside ASCII stands in a literal or a comment alone");
    error("a \xff", 1, 3, "invalid UTF-8");
    error("\"\xED\xA0\x80\"", 1, 2, "invalid UTF-8");
    error("# x", 1, 1, "unexpected character `#`");
    /* [L-13] */
    error("let p = null;", 1, 9, "`null` is no word of Anti, write `none`");
    error("a $ b", 1, 3, "unexpected character `$`");
    error("/* open", 1, 1, "unterminated block comment");
    error("/** text\n*/", 1, 1,
          "doc comment text starts on the line after `/**`");
    error("/**\ntext */", 2, 1,
          "doc comment text ends on the line before `*/`");
    {
        /* An unterminated doc block reports one message. */
        struct lexed l;
        lex_s(&l, "/" "** text\nfn f() {}\n");
        CHECK(l.diags.count == 1);
        if (l.diags.count == 1) {
            CHECK_STR(l.diags.items[0].message, "unterminated block comment");
        }
        done(&l);
    }

    error("18446744073709551616", 1, 1, "integer literal is too large");
    error("007", 1, 1, "a decimal literal other than 0 does not start with 0");
    error("1_", 1, 1, "`_` must stand between two digits");
    error("1__0", 1, 1, "`_` must stand between two digits");
    error("0x_F", 1, 1, "`_` must stand between two digits");
    error("0x", 1, 1, "expected hexadecimal digits after 0x");
    error("0XFF", 1, 1, "invalid character in numeric literal");
    error("42abc", 1, 1, "invalid character in numeric literal");
    /* A float literal needs digits on both sides of its `.`, by L-6. */
    error("1e9", 1, 1, FLOAT_DIGITS);
    error("1E+9", 1, 1, FLOAT_DIGITS);
    error("1.e9", 1, 1, FLOAT_DIGITS);
    error("1.", 1, 1, FLOAT_DIGITS);
    error("f(1.)", 1, 3, FLOAT_DIGITS);
    error(".5", 1, 1, FLOAT_DIGITS);
    error("x = .5e-3;", 1, 5, FLOAT_DIGITS);
    /* `0b` and `0o` are no literals, by L-5. */
    error("0b101", 1, 1, "invalid character in numeric literal");
    error("0o17", 1, 1, "invalid character in numeric literal");
    /* The operators of C that [L-14] refuses in the lexer. */
    error("i++;", 1, 2, "`++` is no operator of Anti, write `+= 1`");
    error("--i;", 1, 1, "`--` is no operator of Anti, write `-= 1`");
    error("1.0e", 1, 1, "expected digits in the exponent");
    error("1.5_", 1, 1, "`_` must stand between two digits");
    error("1.5e1_", 1, 1, "`_` must stand between two digits");
    error("1.5x", 1, 1, "invalid character in numeric literal");
    {
        /* The fraction after a refused literal belongs to it, so the
           source gets one message and no float after it. */
        struct lexed l;
        lex_s(&l, "1_.5 + 2");
        CHECK(l.diags.count == 1);
        if (l.diags.count == 1) {
            CHECK_STR(l.diags.items[0].message,
                      "`_` must stand between two digits");
        }
        done(&l);
    }

    error("''", 1, 1, "empty character literal");
    error("'ab'", 1, 1, "a character literal holds one character");
    error("'a", 1, 1, "unterminated character literal");
    error("'", 1, 1, "unterminated character literal");
    error("'\n'", 1, 1, "unterminated character literal");
    error("'\\x00'", 1, 2, "NUL is not allowed here");
    error("'\\u41'", 1, 2, "`\\u{}` needs 1 to 6 hexadecimal digits");
    error("'\\x80'", 1, 2, "`\\xHH` stops at `\\x7F` outside byte strings");
    error("'\\0'", 1, 2, "NUL is not allowed here");
    error("'\\u{0}'", 1, 2, "NUL is not allowed here");
    error_n("'\0'", 3, 1, 2, "NUL is not allowed here");
    error("'\\u{D800}'", 1, 2, "`\\u{D800}` is not a Unicode scalar value");
    error("'\\u{110000}'", 1, 2, "`\\u{110000}` is not a Unicode scalar value");
    error("'\\u{}'", 1, 2, "`\\u{}` needs 1 to 6 hexadecimal digits");
    error("\"\\q\"", 1, 2, "unknown escape `\\q`");
    /* A byte above ASCII after the backslash is written as `?`. */
    error("\"\\\xC3\xA9\"", 1, 2, "unknown escape `\\?`");
    /* The source ends after the backslash of an escape. */
    error("\"a\\", 1, 1, "unterminated string literal");
    error("/" "**\n    text", 1, 1, "unterminated block comment");
    error("\"\\x80\"", 1, 2, "`\\xHH` stops at `\\x7F` outside byte strings");
    error("\"a\\0\"", 1, 3, "NUL is not allowed here");
    error_n("\"a\0b\"", 5, 1, 3, "NUL is not allowed here");
    error("\"open", 1, 1, "unterminated string literal");
    error("r#\"open\"", 1, 1, "unterminated string literal");
    error("rf#\"open\"", 1, 1, "unterminated string literal");
    /* The digits of `\u{}` stop at the seventh, which is one too many. */
    error("\"\\u{12345678}\"", 1, 2,
          "`\\u{}` needs 1 to 6 hexadecimal digits");
    /* A number refused for its `_` keeps a `.` that no digit follows for
       the next token. */
    {
        struct lexed l;
        lex_s(&l, "3_.len");
        CHECK(l.diags.count == 1);
        CHECK(l.tokens.count == 4);
        if (l.tokens.count == 4) {
            CHECK(l.tokens.items[0].kind == TOKEN_ERROR);
            CHECK(l.tokens.items[1].kind == TOKEN_DOT);
            CHECK(l.tokens.items[2].kind == TOKEN_IDENT);
        }
        done(&l);
    }

    /* An `x"..."` error names the unpaired digit or the first character
       that is no hex digit. */
    error("x\"00 AB C\"", 1, 9, "odd digit count in `x\"...\"` at column 9");
    error("x\"00\n  A\"", 2, 3, "odd digit count in `x\"...\"` at column 3");
    error("x\"0G\"", 1, 4, "non-hex character `G` in `x\"...\"` at column 4");
    error("x\"0x41\"", 1, 4, "non-hex character `x` in `x\"...\"` at column 4");
    error("x\"\\x41\"", 1, 3,
          "non-hex character `\\` in `x\"...\"` at column 3");
    error("x\"00 \xC3\xA9\"", 1, 6,
          "non-hex character in `x\"...\"` at column 6");
    /* A control character other than a blank is no hex digit either. */
    error("x\"4\v1\"", 1, 4, "non-hex character in `x\"...\"` at column 4");
    error("x#\"00\"#", 1, 1, "`x\"...\"` takes no hash delimiters");
    error("x\"00", 1, 1, "unterminated string literal");
    /* `fr` is refused with the prefix it means, and the literal is read
       as an `rf"..."`, so no second message follows. */
    error("fr\"a\\{b}\"", 1, 1, "`fr\"` is not a prefix, write `rf\"`");
    error("fr#\"a\"#", 1, 1, "`fr\"` is not a prefix, write `rf\"`");
    error("f\"a } b\"", 1, 5, "single `}` in `f\"...\"`, write `}}`");
    error("rf\"}\"", 1, 4, "single `}` in `rf\"...\"`, write `}}`");
    error("f\"x {}\"", 1, 5, "empty `{}` in `f\"...\"`");
    error("f\"{:x}\"", 1, 3, "empty `{}` in `f\"...\"`");
    error("f\"a {b\"", 1, 5, "unterminated `{` in `f\"...\"`");
    error("rf\"{b:>4\"", 1, 4, "unterminated `{` in `rf\"...\"`");
    error("f\"{b // note}\"", 1, 3, "unterminated `{` in `f\"...\"`");
    error("f\"{m[\"k\"]}\"", 1, 3, "unterminated `{` in `f\"...\"`");
    error("f\"a\\q{b}\"", 1, 4, "unknown escape `\\q`");
    error("f\"{b $}\"", 1, 6, "unexpected character `$`");
    error("f\"{b}", 1, 1, "unterminated string literal");
    {
        /* One report for the refused prefix, and the tokens after it
           still lex. */
        struct lexed l;
        lex_s(&l, "fr\"{a}\" b");
        CHECK(l.diags.count == 1);
        CHECK(l.tokens.count == 3);
        if (l.tokens.count == 3) {
            CHECK(l.tokens.items[0].kind == TOKEN_ERROR);
            CHECK(l.tokens.items[1].kind == TOKEN_IDENT);
        }
        done(&l);
    }
    /* A failing doc comment first in the braces of an interpolated
       text pushes no token. The lexer then reads none before the list. */
    error("let s = f\"{/" "** a\n}\";", 1, 12, "unterminated block comment");
    error("let s = f\"{/" "** a\n*" "/ x}\";", 1, 12,
          "doc comment text starts on the line after `/**`");
    {
        /* A source above the cap is refused before a byte of it is
           read, so the length may run past the buffer. */
        struct lexed l;
        lex_n(&l, "a", LEX_SOURCE_MAX + 1);
        CHECK(!l.ok);
        CHECK(l.diags.count == 1);
        if (l.diags.count == 1) {
            CHECK_STR(l.diags.items[0].message,
                      "the source is larger than 64 MiB");
        }
        CHECK(l.tokens.count == 1 &&
              l.tokens.items[0].kind == TOKEN_EOF);
        done(&l);
    }
    {
        /* One report per literal, and the tokens after it still lex. */
        struct lexed l;
        lex_s(&l, "x\"G H 0\" a");
        CHECK(l.diags.count == 1);
        CHECK(l.tokens.count == 3);
        if (l.tokens.count == 3) {
            CHECK(l.tokens.items[0].kind == TOKEN_ERROR);
            CHECK(l.tokens.items[1].kind == TOKEN_IDENT);
        }
        done(&l);
    }
}
