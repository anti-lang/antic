/* The parser of a module and the helpers its files share: the stream of
   tokens, the errors and the depth of nesting, the lists, the doc comments
   and the recovery after an error. parser_parse reads the imports, the
   clauses of the whole file, the `link` lines and the `tests` block, and
   hands every other item to parser_item. */

#include "parser.h"

#include <limits.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "parser_parser.h"
#include "text.h"
#include "types.h"

void parser_list_push(struct list *l, const void *element)
{
    l->data = alloc_grow(l->data, &l->capacity, l->count, l->size);
    memcpy((char *)l->data + l->count * l->size, element, l->size);
    l->count++;
}

void *parser_list_finish(struct parser *p, struct list *l, size_t *count)
{
    void *copy = NULL;

    *count = l->count;
    if (l->count > 0) {
        copy = arena_alloc(p->arena, alloc_product(l->count, l->size));
        memcpy(copy, l->data, l->count * l->size);
    }
    free(l->data);
    l->data = NULL;
    return copy;
}

const struct token *parser_peek(const struct parser *p)
{
    return &p->tokens[p->pos];
}

/* The token ahead places after the current one, or the TOKEN_EOF at the
   end. PERF DECISION: one step, since the lookaheads and the scan of `<`
   ask for tokens far ahead once per token they pass. */
const struct token *parser_peek_at(const struct parser *p, size_t ahead)
{
    return &p->tokens[ahead < p->last - p->pos ? p->pos + ahead : p->last];
}

bool parser_check(const struct parser *p, enum token_kind kind)
{
    return parser_peek(p)->kind == kind;
}

const struct token *parser_next(struct parser *p)
{
    const struct token *t = parser_peek(p);

    if (t->kind != TOKEN_EOF) {
        p->pos++;
    }
    return t;
}

bool parser_accept(struct parser *p, enum token_kind kind)
{
    if (parser_check(p, kind)) {
        parser_next(p);
        return true;
    }
    return false;
}

struct pos parser_pos_of(const struct token *t)
{
    struct pos pos = {t->line, t->column};
    return pos;
}

void parser_error_here(struct parser *p, const char *format, ...)
{
    va_list args;

    p->ok = false;
    if (p->panic) {
        return;
    }
    p->panic = true;
    va_start(args, format);
    diagnostics_vadd(p->diags, parser_peek(p)->line, parser_peek(p)->column,
                     format, args);
    va_end(args);
}

static void too_deep(struct parser *p)
{
    p->ok = false;
    if (!p->panic) {
        p->panic = true;
        diagnostics_add(p->diags, parser_peek(p)->line, parser_peek(p)->column,
                        "nesting deeper than %d levels", PARSE_DEPTH_MAX);
    }
}

/* Enter one level of nesting. Past PARSE_DEPTH_MAX it reports the
   source and returns false, and the caller returns NULL without
   entering. Each true return is paired with one parser_ascend. */
bool parser_descend(struct parser *p)
{
    if (p->depth >= PARSE_DEPTH_MAX) {
        too_deep(p);
        return false;
    }
    p->depth++;
    if (p->reach < p->depth) {
        p->reach = p->depth;
    }
    return true;
}

void parser_ascend(struct parser *p)
{
    p->depth--;
}

void parser_chain_begin(struct parser *p, struct chain *c)
{
    c->saved = p->reach;
    p->reach = p->depth;
}

/* One link, a node that holds everything the chain built so far. */
bool parser_chain_link(struct parser *p)
{
    if (p->reach >= PARSE_DEPTH_MAX) {
        too_deep(p);
        return false;
    }
    p->reach++;
    return true;
}

void parser_chain_end(struct parser *p, const struct chain *c)
{
    if (p->reach < c->saved) {
        p->reach = c->saved;
    }
}

bool parser_expect(struct parser *p, enum token_kind kind)
{

    if (parser_accept(p, kind)) {
        return true;
    }
    parser_error_here(p, "expected %s", lexer_token_kind_name(kind));
    return false;
}

bool parser_expect_name(struct parser *p, struct name *name)
{
    const struct token *t = parser_peek(p);

    if (!parser_expect(p, TOKEN_IDENT)) {
        return false;
    }
    name->text = p->source + t->offset;
    name->length = t->length;
    return true;
}

/* Whether a and b hold the same bytes. */
static bool same_text(const struct name *a, const char *text, size_t length)
{
    return a->length == length && memcmp(a->text, text, length) == 0;
}

/* The name an import gives its module in this file: the alias, or the last
   segment of the path. */
static struct name import_local_name(const struct import *imp)
{
    struct name local = imp->module;
    size_t i;

    if (imp->alias.length > 0) {
        return imp->alias;
    }
    for (i = 0; i < imp->module.length; i++) {
        if (imp->module.text[i] == '.') {
            local.text = imp->module.text + i + 1;
            local.length = imp->module.length - i - 1;
        }
    }
    return local;
}

/* The C type that token t names because a direct import lists it. */
static enum type_name listed_c_name(const struct parser *p,
                                    const struct token *t)
{
    const struct import *imports = p->imports->data;
    const char *text = p->source + t->offset;
    size_t i;
    size_t j;

    for (i = 0; i < p->imports->count; i++) {
        if (!same_text(&imports[i].module, C_MODULE, sizeof C_MODULE - 1)) {
            continue;
        }
        for (j = 0; j < imports[i].name_count; j++) {
            if (same_text(&imports[i].names[j].name, text, t->length)) {
                return types_find_c_name(text, t->length);
            }
        }
    }
    return TYPE_NAME_NONE;
}

/* The type name `name` of the module that qualifier names in this file. */
static enum type_name qualified_type_name(const struct parser *p,
                                          const struct token *qualifier,
                                          const struct token *name)
{
    const struct import *imports = p->imports->data;
    const char *text = p->source + name->offset;
    size_t i;

    for (i = 0; i < p->imports->count; i++) {
        struct name local = import_local_name(&imports[i]);
        if (!same_text(&local, p->source + qualifier->offset,
                       qualifier->length)) {
            continue;
        }
        if (same_text(&imports[i].module, C_MODULE, sizeof C_MODULE - 1)) {
            return types_find_c_name(text, name->length);
        }
        return same_text(&imports[i].module, LANG_MODULE,
                         sizeof LANG_MODULE - 1)
                   ? types_find_name(text, name->length)
                   : TYPE_NAME_NONE;
    }
    /* `anti.lang` needs no import, by L-12. */
    return parser_is_word(p, qualifier, "lang")
               ? types_find_name(text, name->length)
               : TYPE_NAME_NONE;
}

enum type_name parser_type_name_at(const struct parser *p, size_t ahead,
                                   size_t *count)
{
    const struct token *t = parser_peek_at(p, ahead);
    enum type_name name;

    *count = 1;
    if (t->kind != TOKEN_IDENT) {
        return TYPE_NAME_NONE;
    }
    if (parser_peek_at(p, ahead + 1)->kind == TOKEN_DOT &&
        parser_peek_at(p, ahead + 2)->kind == TOKEN_IDENT) {
        *count = 3;
        return qualified_type_name(p, t, parser_peek_at(p, ahead + 2));
    }
    name = types_find_name(p->source + t->offset, t->length);
    return name != TYPE_NAME_NONE ? name : listed_c_name(p, t);
}

bool parser_refuse_type_name(struct parser *p)
{
    const struct token *t = parser_peek(p);
    const char *module;

    if (t->kind != TOKEN_IDENT) {
        return false;
    }
    if (types_find_name(p->source + t->offset, t->length) != TYPE_NAME_NONE) {
        module = LANG_MODULE;
    } else if (listed_c_name(p, t) != TYPE_NAME_NONE) {
        module = C_MODULE;
    } else {
        return false;
    }
    parser_error_here(p, "`%.*s` is a type name of `%s`", (int)t->length,
                      p->source + t->offset, module);
    return true;
}

bool parser_expect_declared(struct parser *p, struct name *name)
{
    return !parser_refuse_type_name(p) && parser_expect_name(p, name);
}

/* DESIGN: `union` names a function of a struct or class and follows
   `.` as well, so that a set has `union(o)`. The declaration of a union
   type stands at module level, before a name, and never after `fn` or
   `.`. */
bool parser_expect_function_name(struct parser *p, struct name *name)
{
    const struct token *t = parser_peek(p);

    if (t->kind == TOKEN_UNION) {
        parser_next(p);
        name->text = p->source + t->offset;
        name->length = t->length;
        return true;
    }
    return parser_expect_name(p, name);
}

void *parser_node(struct parser *p, size_t size)
{
    return arena_alloc(p->arena, size);
}

static bool is_doc(enum token_kind kind)
{
    return kind == TOKEN_DOC || kind == TOKEN_MODULE_DOC;
}

/* DESIGN: the grammar rules never see a doc comment. Items, fields and
   the module ask for the comments that precede them, so a comment in
   any other place is dropped. Copies the tokens of all but the doc
   comments into kept, with the index in all of each into origin, and
   returns how many it copied. The last token of all is TOKEN_EOF, which
   is kept. */
size_t parser_keep_tokens(const struct token *all, size_t count,
                          struct token *kept, size_t *origin)
{
    size_t n = 0;
    size_t i;

    for (i = 0; i < count; i++) {
        if (!is_doc(all[i].kind)) {
            origin[n] = i;
            kept[n++] = all[i];
        }
    }
    return n;
}

/* The text of the doc comments of one kind between the previous token and
   the current one. DESIGN: two comments of one kind join with a blank
   line, the paragraph break of the doc markup, so no text is lost. */
struct doc_text parser_doc_before(struct parser *p, enum token_kind kind)
{
    struct doc_text doc = {NULL, 0};
    struct text joined = {0};
    size_t i = p->pos == 0 ? 0 : p->origin[p->pos - 1] + 1;
    char *copy;

    for (; i < p->origin[p->pos]; i++) {
        const struct token *t = &p->all[i];
        if (t->kind != kind) {
            continue;
        }
        if (joined.length > 0) {
            text_append(&joined, "\n\n");
        }
        text_append_bytes(&joined, t->value.text.bytes, t->value.text.length);
    }
    if (joined.length > 0) {
        copy = parser_node(p, joined.length + 1);
        memcpy(copy, text_cstr(&joined), joined.length + 1);
        doc.text = copy;
        doc.length = joined.length;
    }
    text_free(&joined);
    return doc;
}

/* Skip to the start of the next statement. That is past a semicolon, or
   up to a closing brace or a keyword that starts a statement. from is
   the index of the first token of the refused statement.

   DESIGN: R012 of "Rules of 2026-10-13". The end of the source is no
   place to go on from, so the parser stays in its error there. Every
   block that is still open would report its missing `}` at that one
   position, and the first report stands for all of them.

   DESIGN: a brace the refused statement opened belongs to it, the `{`
   of a literal or of a block, whether the parser took it before the
   mistake or meets it while it skips. Its `}` and the tokens before it
   are skipped, so the `}` never ends the block around the statement and
   no keyword inside it starts the next statement, by T100 of
   docs/audit/tests-findings.md. */
/* DESIGN: a `;` where an operand stands, as in `f(;);`, ends a statement
   that failed, and the `)` and `]` after it close the brackets the
   statement opened before it. Those closing brackets and the `;` after
   them belong to the statement that failed, so the next statement starts
   after them. One mistake gives one message, by T296 of
   docs/audit/tests-findings.md. semicolon is the index of that `;`. */
static void pass_closers(struct parser *p, size_t from, size_t semicolon)
{
    size_t open = 0;
    size_t i;

    for (i = from; i < semicolon; i++) {
        enum token_kind kind = p->tokens[i].kind;
        if (kind == TOKEN_LPAREN || kind == TOKEN_LBRACKET) {
            open++;
        } else if ((kind == TOKEN_RPAREN || kind == TOKEN_RBRACKET) &&
                   open > 0) {
            open--;
        }
    }
    if (open == 0) {
        return;
    }
    while (open > 0 && (parser_check(p, TOKEN_RPAREN) ||
                        parser_check(p, TOKEN_RBRACKET))) {
        parser_next(p);
        open--;
    }
    if (open == 0) {
        parser_accept(p, TOKEN_SEMICOLON);
    }
}

/* DESIGN: the recovery stops where the next statement starts. No
   statement starts with `do`, so the `do` and the block of a refused
   `while` pass with it, T451 of docs/audit/tests-findings.md. The `while`
   after the block of a refused `do` belongs to that statement as well, so
   the two give one message. */
void parser_sync_statement(struct parser *p, size_t from)
{
    size_t open = 0;
    size_t i;
    bool own_while = p->tokens[from].kind == TOKEN_DO;

    p->half = false;
    p->angles = 0;
    for (i = from; i < p->pos; i++) {
        if (p->tokens[i].kind == TOKEN_LBRACE) {
            open++;
        } else if (p->tokens[i].kind == TOKEN_RBRACE && open > 0) {
            open--;
        }
    }
    /* A statement refused before it took a token, as an `if` at the
       depth limit is, gives up its first token here, so the block that
       reads it moves on, by T103. */
    if (p->pos == from && parser_peek(p)->kind != TOKEN_EOF &&
        parser_peek(p)->kind != TOKEN_RBRACE) {
        if (parser_peek(p)->kind == TOKEN_LBRACE) {
            open++;
        }
        parser_next(p);
    }
    for (;;) {
        enum token_kind kind = parser_peek(p)->kind;
        if (kind == TOKEN_EOF) {
            return;
        }
        if (kind == TOKEN_LBRACE) {
            open++;
            parser_next(p);
            continue;
        }
        if (open > 0) {
            if (kind == TOKEN_RBRACE) {
                open--;
            }
            parser_next(p);
            continue;
        }
        switch (kind) {
        case TOKEN_SEMICOLON: {
            size_t semicolon = p->pos;
            parser_next(p);
            pass_closers(p, from, semicolon);
            p->panic = false;
            return;
        }
        case TOKEN_WHILE:
            if (own_while) {
                own_while = false;
                parser_next(p);
                break;
            }
            p->panic = false;
            return;
        case TOKEN_LET:
            /* The `let` of `elif let` belongs to the refused `if`. */
            if (parser_is_word(p, &p->tokens[p->pos - 1], "elif")) {
                parser_next(p);
                break;
            }
            p->panic = false;
            return;
        case TOKEN_RBRACE:
        case TOKEN_CONST:
        case TOKEN_IF:
        case TOKEN_RETURN:
        case TOKEN_BREAK:
        case TOKEN_CONTINUE:
            p->panic = false;
            return;
        default:
            parser_next(p);
        }
    }
}

/* DESIGN: whether the `fn` at the current token starts the type of a
   function and no item. A name follows the `fn` of an item. A `fn` without
   one after the `}` or the `;` of an item is an item that lacks its name,
   and gets its own message. Any other is the type of a parameter or of a
   result in a signature that had its message, which gets no second one, by
   T501 of docs/audit/tests-findings.md. */
static bool at_function_type(const struct parser *p)
{
    enum token_kind last;

    if (!parser_check(p, TOKEN_FN) || p->pos == 0 ||
        parser_peek_at(p, 1)->kind != TOKEN_LPAREN) {
        return false;
    }
    last = p->tokens[p->pos - 1].kind;
    return last != TOKEN_RBRACE && last != TOKEN_SEMICOLON;
}

/* Skip to the next item at the outermost brace level. */
static void sync_item(struct parser *p)
{
    size_t depth = 0;

    p->half = false;
    p->angles = 0;
    for (;;) {
        switch (parser_peek(p)->kind) {
        case TOKEN_EOF:
            p->panic = false;
            return;
        case TOKEN_LBRACE:
            depth++;
            break;
        case TOKEN_RBRACE:
            if (depth > 0) {
                depth--;
            }
            break;
        case TOKEN_FN:
            if (depth == 0 && !at_function_type(p)) {
                p->panic = false;
                return;
            }
            break;
        case TOKEN_STRUCT:
        case TOKEN_UNION:
        case TOKEN_EXTERN:
        case TOKEN_CONST:
        case TOKEN_LET:
        case TOKEN_PUB:
        case TOKEN_EXPORT:
        case TOKEN_IMPORT:
            if (depth == 0) {
                p->panic = false;
                return;
            }
            break;
        default:
            break;
        }
        parser_next(p);
    }
}

/* DESIGN: a declaration whose header the parser refused at a word that
   starts an item, as `extern struct Handle;` is at `struct`, passes the
   rest of itself up to its `;`, or up to the `}` of a body it opened, so
   the recovery of the module does not read that word as the next item.
   One mistake gives one message, by T294 of docs/audit/tests-findings.md.
   A `}` of a block around the declaration and the end stop it. */
void parser_skip_declaration(struct parser *p)
{
    size_t depth = 0;

    for (;;) {
        switch (parser_peek(p)->kind) {
        case TOKEN_EOF:
            return;
        case TOKEN_LBRACE:
            depth++;
            break;
        case TOKEN_RBRACE:
            if (depth == 0) {
                return;
            }
            if (--depth == 0) {
                parser_next(p);
                return;
            }
            break;
        case TOKEN_SEMICOLON:
            if (depth == 0) {
                parser_next(p);
                return;
            }
            break;
        default:
            break;
        }
        parser_next(p);
    }
}

/* Whether the last message stands at the current token. */
static bool message_here(const struct parser *p)
{
    const struct token *t = parser_peek(p);
    const struct diagnostic *d;

    if (p->diags->count == 0) {
        return false;
    }
    d = &p->diags->items[p->diags->count - 1];
    return d->line == t->line && d->column == t->column;
}

/* Recover from a line at module level that failed after it started at
   the token before: step over one token when the line took none, so the
   loop moves on, and skip to the next item. */
static void recover_item(struct parser *p, size_t before)
{
    if (p->pos == before) {
        parser_next(p);
    }
    sync_item(p);
}

/* Whether token t is the identifier word. */
bool parser_is_word(const struct parser *p, const struct token *t,
                    const char *word)
{
    return t->kind == TOKEN_IDENT && t->length == strlen(word) &&
           memcmp(p->source + t->offset, word, t->length) == 0;
}

bool parser_is_worker_fn(const struct parser *p, size_t at)
{
    return parser_is_word(p, parser_peek_at(p, at), "worker") &&
           parser_peek_at(p, at + 1)->kind == TOKEN_FN;
}

/* DESIGN: a clause of the whole file stands at the top of the module,
   among the imports and before the first item, and ends with `;`. It
   covers every line of the file. */
static bool file_clause(struct parser *p)
{
    struct clause *c;

    if (!parser_read_clause(p)) {
        return false;
    }
    c = (struct clause *)p->clauses->data + (p->clauses->count - 1);
    c->from.line = 1;
    c->from.column = 1;
    c->to.line = INT_MAX;
    c->to.column = INT_MAX;
    return parser_expect(p, TOKEN_SEMICOLON);
}

/* After an error in an import, skip the rest of its line up to and with
   its `;`. An import holds no braces, and a keyword in its path would
   stop sync_item inside it. */
static void sync_import(struct parser *p, int line)
{
    while (!parser_check(p, TOKEN_EOF) && parser_peek(p)->line == line) {
        if (parser_next(p)->kind == TOKEN_SEMICOLON) {
            break;
        }
    }
    p->panic = false;
}

/* A module path: identifiers joined by dots. The name holds the path with
   its dots and without any space between the tokens. A dot before `{`
   opens the list of a direct import and ends the path. */
static bool module_path(struct parser *p, struct name *out)
{
    struct text path = {0};
    struct name segment;
    char *copy;

    do {
        if (!parser_expect_name(p, &segment)) {
            text_free(&path);
            return false;
        }
        text_appendf(&path, "%s%.*s", path.length > 0 ? "." : "",
                     (int)segment.length, segment.text);
    } while (parser_peek_at(p, 1)->kind != TOKEN_LBRACE &&
             parser_accept(p, TOKEN_DOT));
    copy = parser_node(p, path.length + 1);
    memcpy(copy, text_cstr(&path), path.length + 1);
    out->text = copy;
    out->length = path.length;
    text_free(&path);
    return true;
}

/* The list of a direct import, `.{Builder, equal}`, after its path. The
   names stand in the order written, and `anti fmt` sorts them. */
static bool import_names(struct parser *p, struct import *imp)
{
    struct list names = {NULL, 0, 0, sizeof(struct import_name)};

    if (!parser_check(p, TOKEN_DOT) ||
        parser_peek_at(p, 1)->kind != TOKEN_LBRACE) {
        return true;
    }
    parser_next(p);
    parser_next(p);
    if (parser_check(p, TOKEN_RBRACE)) {
        parser_error_here(p, "a direct import lists at least one name");
        return false;
    }
    do {
        struct import_name n;
        n.pos = parser_pos_of(parser_peek(p));
        if (!parser_expect_declared(p, &n.name)) {
            free(names.data);
            return false;
        }
        parser_list_push(&names, &n);
    } while (parser_accept(p, TOKEN_COMMA));
    imp->names = parser_list_finish(p, &names, &imp->name_count);
    return parser_expect(p, TOKEN_RBRACE);
}

/* An import declares the last segment of its path, so a segment that is a
   type name takes `as`. The alias had its message where it stands. */
static void refuse_import_name(struct parser *p, const struct import *imp)
{
    struct name local = import_local_name(imp);

    if (imp->alias.length > 0 ||
        types_find_name(local.text, local.length) == TYPE_NAME_NONE) {
        return;
    }
    diagnostics_add(p->diags, imp->module_pos.line, imp->module_pos.column,
                    "`%.*s` is a type name of `%s`", (int)local.length,
                    local.text, LANG_MODULE);
    p->ok = false;
}

/* DESIGN: `tests { }` holds functions and nothing else. Each one becomes
   an ordinary module function with the mark in_tests, so every pass after
   this one reads a module of functions. The build that is not `anti test`
   drops them before checking, which is how a dev build, a release build
   and a `.antl` contain none of it. */
static bool test_block(struct parser *p, struct list *items)
{
    parser_next(p);
    if (!parser_expect(p, TOKEN_LBRACE)) {
        return false;
    }
    while (!parser_check(p, TOKEN_RBRACE) && !parser_check(p, TOKEN_EOF)) {
        struct item *it;
        p->in_tests = true;
        it = parser_item(p);
        p->in_tests = false;
        if (it == NULL) {
            return false;
        }
        if (it->kind != ITEM_FN) {
            diagnostics_add(p->diags, it->pos.line, it->pos.column,
                            "`tests` holds functions and nothing else");
            p->ok = false;
            return false;
        }
        it->in_tests = true;
        parser_list_push(items, &it);
    }
    return parser_expect(p, TOKEN_RBRACE);
}

/* DESIGN: `link framework "Name";` names a framework of Apple's SDK at
   module level. `link` and `framework` are contextual words there alone,
   so each stays a name everywhere else. A binding carries the line and
   the library file records it, and `anti` passes the names to antic as
   --framework. */
static bool link_line(struct parser *p, struct list *out)
{
    struct link_name line;
    const struct token *t;

    memset(&line, 0, sizeof line);
    line.pos = parser_pos_of(parser_peek(p));
    parser_next(p);
    parser_next(p);
    t = parser_peek(p);
    if (t->kind != TOKEN_STRING) {
        parser_error_here(p, "`link framework` takes the name of a "
                          "framework as a string");
        return false;
    }
    parser_next(p);
    line.name.text = t->value.text.bytes;
    line.name.length = t->value.text.length;
    if (!parser_expect(p, TOKEN_SEMICOLON)) {
        return false;
    }
    parser_list_push(out, &line);
    return true;
}

/* The bits of enum types_spelling for the second names among tokens.
   DESIGN: by R136 a message names a type as the source spells it. A
   type holds one node for both of its names, so the spelling is the
   file's: a file that writes `i64` gets `i64` in its messages, also
   where one place of it writes `int`. The lexer keeps the tokens of an
   `{expr}` in the token of its format literal, so the search goes into
   each literal, and LEX_FORMAT_DEPTH_MAX bounds how deep. */
static unsigned spelled_names(const char *source, const struct token *tokens,
                              size_t count)
{
    unsigned spelled = 0;
    size_t i;
    size_t j;

    for (i = 0; i < count; i++) {
        if (tokens[i].kind == TOKEN_IDENT) {
            spelled |= types_spelling_of(types_find_name(
                source + tokens[i].offset, tokens[i].length));
        } else if (tokens[i].kind == TOKEN_FORMAT) {
            for (j = 0; j < tokens[i].value.format.count; j++) {
                const struct format_piece *piece =
                    &tokens[i].value.format.pieces[j];
                spelled |= spelled_names(source, piece->tokens,
                                         piece->token_count);
            }
        }
    }
    return spelled;
}

/* Whether the token t writes text. */
static bool writes(const char *source, const struct token *t,
                   const char *text)
{
    return t->kind == TOKEN_IDENT &&
           same_text(&(struct name){source + t->offset, t->length}, text,
                     strlen(text));
}

static bool is_lang(const struct import *imp)
{
    return same_text(&imp->module, LANG_MODULE, sizeof LANG_MODULE - 1);
}

/* Whether m declares name or lists it in an import of another module than
   `anti.lang`, which then hides the one of `anti.lang`. */
static bool declares(const struct module *m, const char *name)
{
    size_t i;
    size_t j;

    for (i = 0; i < m->item_count; i++) {
        if (same_text(&m->items[i]->name, name, strlen(name))) {
            return true;
        }
    }
    for (i = 0; i < m->import_count; i++) {
        if (is_lang(&m->imports[i])) {
            continue;
        }
        for (j = 0; j < m->imports[i].name_count; j++) {
            if (same_text(&m->imports[i].names[j].name, name, strlen(name))) {
                return true;
            }
        }
    }
    return false;
}

/* Whether the token t names `anti.lang` in m: `lang`, which every module
   sees, unless an import gives that name to another module, or the name
   that an import of `anti.lang` has here. */
static bool names_lang(const struct module *m, const char *source,
                       const struct token *t)
{
    const struct name name = {source + t->offset, t->length};
    size_t i;

    for (i = 0; t->kind == TOKEN_IDENT && i < m->import_count; i++) {
        const struct name local = import_local_name(&m->imports[i]);
        if (types_same_name(&local, &name)) {
            return is_lang(&m->imports[i]);
        }
    }
    return writes(source, t, "lang");
}

/* The first of the count tokens at t that needs the import of `anti.regex`
   in m, or NULL. regex and match say whether m leaves `Regex` and `Match` to
   `anti.lang`. The lexer keeps the tokens of an `{expr}` in the token of its
   format literal, with the doc comments, so the search goes into each literal
   and passes over a comment. LEX_FORMAT_DEPTH_MAX bounds how deep it goes. */
static const struct token *needs_regex(const struct module *m,
                                       const char *source,
                                       const struct token *t, size_t count,
                                       bool regex, bool match)
{
    const struct token *last = NULL;   /* the token before t[i] */
    const struct token *before = NULL; /* the one before last */
    size_t i;
    size_t j;

    for (i = 0; i < count; i++) {
        bool member = last != NULL && last->kind == TOKEN_DOT;
        bool of_lang =
            member && before != NULL && names_lang(m, source, before);
        if (is_doc(t[i].kind)) {
            continue;
        }
        if (t[i].kind == TOKEN_PATTERN ||
            (writes(source, &t[i], REGEX_REGEX) && (regex || of_lang) &&
             (!member || of_lang)) ||
            (writes(source, &t[i], REGEX_MATCH) && (match || of_lang) &&
             (!member || of_lang))) {
            return &t[i];
        }
        for (j = 0; t[i].kind == TOKEN_FORMAT && j < t[i].value.format.count;
             j++) {
            const struct format_piece *piece = &t[i].value.format.pieces[j];
            const struct token *found =
                needs_regex(m, source, piece->tokens, piece->token_count,
                            regex, match);
            if (found != NULL) {
                return found;
            }
        }
        before = last;
        last = &t[i];
    }
    return NULL;
}

/* DESIGN: a pattern literal, `Regex` and `Match` need no import, by R-3 of
   docs/v2-spec.md, and what they stand for is `anti.regex`. A module that
   writes one reads that module as if it imported it, so the search for the
   library files, the library file of the module and `anti build` see an
   import as any other. The import stands under a name that no module can
   write. A name after a `.` is a member, except after the name of
   `anti.lang`. An import that lists one of the two writes it. */
static void imply_regex(const struct parser *p, struct module *m,
                        size_t count)
{
    static const struct name module = {REGEX_MODULE, sizeof REGEX_MODULE - 1};
    static const struct name hidden = {REGEX_HIDDEN, sizeof REGEX_HIDDEN - 1};
    const struct token *t;
    struct import *imports;
    struct import *imp;
    size_t i;

    for (i = 0; i < m->import_count; i++) {
        if (types_same_name(&m->imports[i].module, &module)) {
            return;
        }
    }
    t = needs_regex(m, p->source, p->tokens, count,
                    !declares(m, REGEX_REGEX), !declares(m, REGEX_MATCH));
    if (t == NULL) {
        return;
    }
    imports = arena_alloc(p->arena, alloc_product(m->import_count + 1,
                                                  sizeof *imports));
    if (m->import_count > 0) {
        memcpy(imports, m->imports, m->import_count * sizeof *imports);
    }
    imp = &imports[m->import_count++];
    imp->pos = parser_pos_of(t);
    imp->module_pos = imp->pos;
    imp->module = module;
    imp->alias = hidden;
    imp->implied = true;
    m->imports = imports;
}

bool parser_parse(const char *source, const struct token_list *tokens,
                  struct arena *arena, struct diagnostics *diags,
                  struct module **out)
{
    struct list clauses = {NULL, 0, 0, sizeof(struct clause)};
    struct parser p = {source, NULL, tokens->items, NULL, 0, 0, arena,
                       diags, false, true, false, 0, 0, &clauses, false,
                       false, 0, NULL};
    struct module *m = arena_alloc(arena, sizeof *m);
    struct list imports = {NULL, 0, 0, sizeof(struct import)};
    struct list items = {NULL, 0, 0, sizeof(struct item *)};
    struct list frameworks = {NULL, 0, 0, sizeof(struct link_name)};
    struct token *kept = alloc_zeroed(tokens->count, sizeof *kept);
    size_t *origin = alloc_zeroed(tokens->count, sizeof *origin);
    size_t count;
    bool saw_tests = false;

    count = parser_keep_tokens(tokens->items, tokens->count, kept, origin);
    m->spelled = spelled_names(source, kept, count);
    p.tokens = kept;
    p.last = count - 1;
    p.origin = origin;
    p.imports = &imports;
    m->doc = parser_doc_before(&p, TOKEN_MODULE_DOC);

    while (parser_check(&p, TOKEN_IMPORT) || parser_clause_ahead(&p, 0)) {
        struct import imp;
        if (parser_clause_ahead(&p, 0)) {
            if (!file_clause(&p)) {
                sync_import(&p, parser_peek(&p)->line);
            }
            continue;
        }
        memset(&imp, 0, sizeof imp);
        imp.pos = parser_pos_of(parser_next(&p));
        imp.module_pos = parser_pos_of(parser_peek(&p));
        if (module_path(&p, &imp.module) && import_names(&p, &imp) &&
            (imp.name_count > 0 || !parser_accept(&p, TOKEN_AS) ||
             parser_expect_declared(&p, &imp.alias)) &&
            parser_expect(&p, TOKEN_SEMICOLON)) {
            refuse_import_name(&p, &imp);
            parser_list_push(&imports, &imp);
        } else {
            sync_import(&p, imp.pos.line);
        }
    }
    while (!parser_check(&p, TOKEN_EOF)) {
        size_t before = p.pos;
        struct item *it;
        if (parser_check(&p, TOKEN_TESTS)) {
            if (saw_tests) {
                diagnostics_add(diags, parser_peek(&p)->line,
                                parser_peek(&p)->column,
                                "a module has at most one `tests` block");
                p.ok = false;
            }
            saw_tests = true;
            if (!test_block(&p, &items)) {
                recover_item(&p, before);
            }
            continue;
        }
        if (parser_clause_ahead(&p, 0)) {
            parser_error_here(&p, "a clause of the whole file stands at the "
                                  "top of the module, and one of a "
                                  "declaration last in its header");
            parser_next(&p);
            sync_item(&p);
            continue;
        }
        if (parser_is_word(&p, parser_peek(&p), "link") &&
            parser_is_word(&p, parser_peek_at(&p, 1), "framework")) {
            if (!link_line(&p, &frameworks)) {
                recover_item(&p, before);
            }
            continue;
        }
        if (parser_refuse_declaration(&p)) {
            continue;
        }
        it = parser_item(&p);
        if (it != NULL) {
            parser_list_push(&items, &it);
        } else {
            /* An `import` is no item, so an item that stopped at one,
               as `pub import` does, had its message there. The recovery
               passes it, so the `import` gets no second message. An
               `import` after an item that had its message before it, as
               a body the parser left at its `}`, gets its own, by T452 of
               docs/audit/tests-findings.md. */
            if (p.pos != before && parser_check(&p, TOKEN_IMPORT) &&
                message_here(&p)) {
                parser_next(&p);
            }
            recover_item(&p, before);
        }
    }
    m->imports = parser_list_finish(&p, &imports, &m->import_count);
    m->items = parser_list_finish(&p, &items, &m->item_count);
    m->frameworks = parser_list_finish(&p, &frameworks, &m->framework_count);
    m->clauses = parser_list_finish(&p, &clauses, &m->clause_count);
    imply_regex(&p, m, count);
    free(kept);
    free(origin);
    *out = m;
    return p.ok;
}
