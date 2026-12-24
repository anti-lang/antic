/* Pattern literals, and the call of `group` of a match by a name. */

#include <stdint.h>
#include <string.h>

#include "pattern.h"
#include "sema_checker.h"

static const struct name regex_module = {REGEX_MODULE,
                                         sizeof REGEX_MODULE - 1};

struct symbol *sema_regex_type(const struct checker *c,
                               const struct name *name)
{
    const struct interface *lib = sema_find_library(c, &regex_module);

    if (lib == NULL || (!sema_name_is(name, REGEX_REGEX) &&
                        !sema_name_is(name, REGEX_MATCH))) {
        return NULL;
    }
    return sema_library_item(lib, name);
}

/* The position in the file of byte offset of the pattern of the literal
   e. The pattern holds the bytes between the quotes, with a CR LF read
   as one LF, and the column counts bytes, as the lexer does. */
static struct pos pattern_position(const struct expr *e, size_t offset)
{
    const char *s = e->spelling.bytes;
    size_t n = e->spelling.length;
    struct pos p = e->pos;
    size_t i = 2;
    size_t k;

    p.column += 2;
    while (i < n && s[i] == '#') {
        i++;
        p.column++;
    }
    i++;
    p.column++;
    for (k = 0; k < offset && i < n; k++, i++) {
        if (s[i] == '\r' && i + 1 < n && s[i + 1] == '\n') {
            i++;
        }
        if (s[i] == '\n') {
            p.line++;
            p.column = 1;
        } else {
            p.column++;
        }
    }
    return p;
}

/* `anti.regex.Regex`, whose function REGEX_LITERAL makes the
   pattern of a literal at start, with that function in *make. NULL after
   an error at pos. */
static struct type *regex_type(struct checker *c, struct pos pos,
                               struct symbol **make)
{
    static const struct name regex = {REGEX_REGEX, sizeof REGEX_REGEX - 1};
    static const struct name literal = {REGEX_LITERAL,
                                        sizeof REGEX_LITERAL - 1};
    struct symbol *sym = sema_std_item(c, &regex_module, &regex, true);
    const struct item *m =
        sym != NULL ? sema_find_member(sym->type, &literal) : NULL;

    if (m == NULL || m->symbol == NULL || m->symbol->type == NULL ||
        m->symbol->type->kind != TYPE_FN ||
        m->symbol->type->param_count != 2) {
        sema_error_at(c, pos, "a pattern literal is made by `" REGEX_MODULE "."
                      REGEX_REGEX "." REGEX_LITERAL "`, which this `"
                      REGEX_MODULE "` lacks");
        return NULL;
    }
    *make = m->symbol;
    return sym->type;
}

/* DESIGN: a pattern literal is checked where it stands. PCRE2, linked
   into antic, compiles it with the options the program compiles it with
   at start, so a malformed pattern is an error at the byte PCRE2 names.
   Its type is `*Regex`, by R-1 of docs/v2-spec.md. The expression names
   the function that makes the object, which lowering calls at start. */
struct type *sema_check_pattern(struct checker *c, struct expr *e)
{
    char message[ANTI_PATTERN_MESSAGE];
    size_t offset = 0;
    struct pattern_verb verb;
    struct type *t;

    if (!pattern_compiles(e->as.text.bytes, e->as.text.length, &offset,
                          message, sizeof message)) {
        sema_error_at(c, pattern_position(e, offset), "%s", message);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A quiet check of the literal says nothing, since the one that counts
       follows. */
    if (c->ctx.quiet == 0 &&
        pattern_doubtful_verb(e->as.text.bytes, e->as.text.length, &verb)) {
        struct pos at = pattern_position(e, verb.offset);

        diagnostics_warn(c->diags, NAME_PATTERN_VERB, at.line, at.column,
                         "PCRE2 may give a wrong match for `%s` beside %s, "
                         "test the pattern",
                         verb.verb, verb.beside);
    }
    t = regex_type(c, e->pos, &e->symbol);
    if (t == NULL) {
        return sema_builtin(c, TYPE_ERROR);
    }
    return types_pointer(c->types, t);
}

/* DESIGN: `group` of a match takes a number or a name, by R-5 of
   docs/v2-spec.md, and a function of a struct has one signature. The
   checker calls `group_named` of `anti.regex.Match` for a `str`. Both are
   functions of the struct, so every other rule of a call holds as it
   stands. The argument is checked here, and its type goes to the check of
   the call through g. */
void sema_group_call(struct checker *c, struct expr *e, struct generic_call *g)
{
    struct expr *callee = e->as.call.callee;
    const struct type *t;
    struct type *got;

    if (!sema_name_is(&callee->as.field.name, REGEX_GROUP) ||
        e->as.call.arg_count != 1) {
        return;
    }
    if (!callee->as.field.checked) {
        (void)sema_check_expr(c, callee->as.field.base, NULL);
        callee->as.field.checked = true;
    }
    t = callee->as.field.base->type;
    if (t != NULL && t->kind == TYPE_POINTER) {
        t = t->element;
    }
    if (!types_is_match(t)) {
        return;
    }
    got = sema_check_expr(c, e->as.call.args[0], sema_builtin(c, TYPE_I64));
    /* The match itself is the first argument of the call then. */
    g->prechecked[1] = got;
    if (got->kind == TYPE_STR) {
        callee->as.field.name.text = REGEX_GROUP_NAMED;
        callee->as.field.name.length = sizeof REGEX_GROUP_NAMED - 1;
    }
}
