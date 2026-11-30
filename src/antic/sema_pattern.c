/* The methods of `str` and `[]byte` that take a pattern and the match
   they give. They are the calls of `anti.regex` that stand in their
   place, the groups of a literal as fields, a match as a condition and
   `if let` on one. `patch` of `[]byte` and the conversions `to_bytes` and
   `to_text` stand here as well, and so do the pattern literal,
   `Regex.compile` and `if let` on a value that may be `none`, which the
   checker writes as a `let` and a test against `none`. */

#include <stdint.h>
#include <string.h>

#include "arith.h"
#include "pattern.h"
#include "sema_checker.h"

/* A method of `str` that takes a pattern, and the counts of arguments a
   program gives it. */
struct method {
    const char *name;
    size_t least;
    size_t most;
};

static const struct method str_methods[] = {
    {"matches", 1, 1},
    {"find_all", 1, 2},
    {"replace", 2, 3},
    {"split", 1, 2},
};

static const struct name regex_module = {REGEX_MODULE,
                                         sizeof REGEX_MODULE - 1};
static const struct name text_module = {TEXT_MODULE,
                                        sizeof TEXT_MODULE - 1};

/* The name of `patch` and of the conversions of `str` and `[]byte`. */
#define METHOD_PATCH "patch"
#define METHOD_TO_BYTES "to_bytes"
#define METHOD_TO_TEXT "to_text"

static const struct method *str_method(const struct name *name)
{
    size_t i;

    for (i = 0; i < sizeof str_methods / sizeof str_methods[0]; i++) {
        if (sema_name_is(name, str_methods[i].name)) {
            return &str_methods[i];
        }
    }
    return NULL;
}

static bool is_match_method(const struct name *name)
{
    return sema_name_is(name, MATCH_GROUP) ||
           sema_name_is(name, MATCH_TOOK_PART);
}

/* Whether t is `[]byte`. */
static bool is_byte_slice(const struct type *t)
{
    return t != NULL && t->kind == TYPE_SLICE && t->element != NULL &&
           t->element->kind == TYPE_U8;
}

/* The function text of the module named module, which the call what at
   pos calls with count arguments, or NULL after an error. */
static struct symbol *module_function(struct checker *c,
                                      const struct name *module,
                                      struct pos pos, const char *what,
                                      const char *text, size_t count)
{
    char named[64];

    text_format(named, sizeof named, "`%s` calls", what);
    return sema_std_function(c, pos, named, module, text, count);
}

static struct symbol *regex_function(struct checker *c, struct pos pos,
                                     const char *what, const char *text,
                                     size_t count)
{
    return module_function(c, &regex_module, pos, what, text, count);
}

/* Point the call e at the function f with the count arguments args,
   every one of which is checked, or false after an error. The call
   checks none of them again, so each is held against the parameter of
   f that takes it here. A library file whose function takes another type
   there is refused before lowering passes the argument. */
static bool call_of(struct checker *c, struct expr *e, struct symbol *f,
                    struct expr **args, size_t count)
{
    struct expr *callee;
    struct context quiet;
    size_t i;

    for (i = 0; i < count; i++) {
        struct type *param = f->type->params[i];
        bool fits;
        sema_enter_quiet(c, &quiet);
        fits = sema_require(c, args[i], args[i]->type, param);
        sema_leave(c, &quiet);
        if (!fits) {
            sema_error_at(c, e->pos, "`%.*s` takes `%s` as its parameter "
                          "%zu, where the call passes `%s`",
                          (int)f->name.length, f->name.text, sema_tn(param),
                          i + 1, sema_tn(args[i]->type));
            return false;
        }
    }
    callee = sema_new_node(c, EXPR_NAME, e->as.call.callee->pos);
    callee->as.name = f->name;
    callee->symbol = f;
    callee->type = f->type;
    e->as.call.callee = callee;
    e->as.call.args = args;
    e->as.call.arg_count = count;
    return true;
}

static bool check_arg(struct checker *c, struct expr *arg,
                      struct type *param)
{
    return sema_require(c, arg, sema_check_expr(c, arg, param), param);
}

/* Whether the pattern literal has the group that arg names, when arg is a
   literal. Any other argument is read at run time. */
static bool group_known(struct checker *c, const struct expr *pattern,
                        const struct expr *arg, bool named)
{
    const char *bytes = pattern->as.text.bytes;
    size_t length = pattern->as.text.length;
    bool mode = types_is_byte_regex(pattern->type);
    int64_t count;

    if (named && arg->kind == EXPR_STRING &&
        pattern_group_number(bytes, length, mode, arg->as.text.bytes,
                             arg->as.text.length) < 0) {
        sema_error_at(c, arg->pos, "the pattern has no group `%.*s`",
                      (int)arg->as.text.length, arg->as.text.bytes);
        return false;
    }
    count = pattern_group_count(bytes, length, mode);
    if (!named && arg->kind == EXPR_INT && arg->as.integer > (uint64_t)count) {
        sema_error_at(c, arg->pos, "the pattern has %lld group%s, and %llu is "
                      "none of them", (long long)count, count == 1 ? "" : "s",
                      (unsigned long long)arg->as.integer);
        return false;
    }
    return true;
}

/* DESIGN: a template written as a literal beside a pattern literal is
   checked here. The reader the runtime uses takes it apart, so a group
   the pattern lacks is a compile error. */
static bool template_fits(struct checker *c, const struct expr *pattern,
                          const struct expr *t)
{
    const char *bytes = t->as.text.bytes;
    bool mode = types_is_byte_regex(pattern->type);
    int64_t count = pattern_group_count(pattern->as.text.bytes,
                                        pattern->as.text.length, mode);
    struct pattern_piece piece;
    size_t offset = 0;
    bool ok = true;

    while (pattern_template_piece(bytes, t->as.text.length, &offset,
                                  &piece)) {
        if (piece.kind == PATTERN_PIECE_NUMBER && piece.number > count) {
            sema_error_at(c, t->pos, "the template names group %lld, and the "
                          "pattern has %lld group%s", (long long)piece.number,
                          (long long)count, count == 1 ? "" : "s");
            ok = false;
        } else if (piece.kind == PATTERN_PIECE_NAME &&
                   pattern_group_number(pattern->as.text.bytes,
                                        pattern->as.text.length, mode,
                                        bytes + piece.start,
                                        piece.length) < 0) {
            sema_error_at(c, t->pos, "the template names the group `%.*s`, "
                          "which the pattern lacks", (int)piece.length,
                          bytes + piece.start);
            ok = false;
        }
    }
    return ok;
}

/* A new literal of an integer at pos. */
static struct expr *int_literal(struct checker *c, struct pos pos,
                                uint64_t value)
{
    struct expr *e = sema_new_node(c, EXPR_INT, pos);

    e->as.integer = value;
    e->type = sema_builtin(c, TYPE_I64);
    return e;
}

/* A new literal of the text at bytes at pos. */
static struct expr *text_literal(struct checker *c, struct pos pos,
                                 const char *bytes, size_t length)
{
    struct expr *e = sema_new_node(c, EXPR_STRING, pos);

    e->as.text.bytes = bytes;
    e->as.text.length = length;
    e->spelling = e->as.text;
    e->type = sema_builtin(c, TYPE_STR);
    return e;
}

/* The `none` of a `?str`, the name of a `patch` call that names no group
   by name. */
static struct expr *no_name(struct checker *c, struct pos pos)
{
    struct expr *e = sema_new_node(c, EXPR_NONE, pos);

    e->type = types_with_none(c->types, sema_builtin(c, TYPE_STR));
    return e;
}

/* DESIGN: `s.m(args)` with a pattern is the call of a function of
   `anti.regex` with s first. A pattern literal written at the call calls
   the function that ends in `_literal`, which cannot fail and takes the
   text of the literal for its stop at the match limit. Any other pattern
   calls the function of the method's name, which may fail. `replace`
   calls `replace_fn` for a function and `replace` for a template, and a
   `matches` that a condition only tests calls `matched`. The same methods
   of a `[]byte` call the functions whose names start with `bytes_`, and
   take a `ByteRegex`, a `[]byte` template and a function of a
   `ByteMatch`, so a pattern literal there is a byte pattern. Every
   argument is checked here, so the call checks none of them again. */
static bool method_call(struct checker *c, struct expr *e, bool bytes)
{
    struct expr *field = e->as.call.callee;
    const struct method *m = str_method(&field->as.field.name);
    size_t given = e->as.call.arg_count;
    struct expr *pattern;
    const struct expr *literal;
    struct expr *with = NULL;
    bool function = false;
    const char *base = m->name;
    char name[40];
    char what[40];
    struct symbol *f;
    struct expr **args;
    size_t count;
    size_t at;
    size_t i;
    bool ok = true;

    if (given < m->least || given > m->most) {
        if (m->least == m->most) {
            sema_error_at(c, e->pos, "`%s` takes %zu argument%s, found %zu",
                          m->name, m->least, m->least == 1 ? "" : "s", given);
        } else {
            sema_error_at(c, e->pos, "`%s` takes %zu or %zu arguments, found "
                          "%zu", m->name, m->least, m->most, given);
        }
        return false;
    }
    pattern = e->as.call.args[0];
    if (!check_arg(c, pattern, bytes ? types_byte_regex(c->types)
                                     : types_regex(c->types))) {
        return false;
    }
    literal = pattern->kind == EXPR_PATTERN ? pattern : NULL;
    if (sema_name_is(&field->as.field.name, "replace")) {
        with = e->as.call.args[1];
        function = with->kind == EXPR_FN;
        if (!function) {
            struct type *t = sema_check_expr(c, with, NULL);
            if (sema_is_error(t)) {
                return false;
            }
            if (!(bytes ? is_byte_slice(t) : t->kind == TYPE_STR) &&
                t->kind != TYPE_FN) {
                sema_error_at(c, with->pos, "`replace` takes a template "
                              "`%s` or a `fn(%s) -> %s`, found `%s`",
                              bytes ? "[]byte" : "str",
                              bytes ? LANG_BYTE_MATCH : LANG_MATCH,
                              bytes ? "[]byte" : "str", sema_tn(t));
                return false;
            }
            function = t->kind == TYPE_FN;
        }
        base = function ? "replace_fn" : "replace";
    } else if (sema_name_is(&field->as.field.name, "matches") &&
               e->as.call.tested && !e->as.call.handler.none) {
        base = "matched";
    }
    text_format(name, sizeof name, "%s%s%s", bytes ? "bytes_" : "", base,
                literal != NULL ? "_literal" : "");
    text_format(what, sizeof what, "%s.%s", bytes ? "data" : "s", m->name);
    count = given + 1 + (literal != NULL ? 1 : 0);
    if ((f = regex_function(c, field->pos, what, name, count)) == NULL) {
        return false;
    }
    args = types_alloc_array(c->arena, count, sizeof *args);
    args[0] = field->as.field.base;
    args[1] = pattern;
    at = 2;
    if (literal != NULL) {
        args[at++] = text_literal(c, pattern->pos, literal->as.text.bytes,
                                  literal->as.text.length);
    }
    for (i = 1; i < given; i++) {
        struct expr *arg = e->as.call.args[i];
        struct type *param = f->type->params[at];
        if (arg == with && with->kind != EXPR_FN) {
            ok = sema_require(c, arg, arg->type, param) && ok;
        } else {
            ok = check_arg(c, arg, param) && ok;
        }
        args[at++] = arg;
    }
    if (!ok) {
        return false;
    }
    if (literal != NULL && with != NULL && !function &&
        with->kind == (bytes ? EXPR_BYTES : EXPR_STRING) &&
        !template_fits(c, literal, with)) {
        return false;
    }
    if (!call_of(c, e, f, args, count)) {
        return false;
    }
    e->as.call.pattern = literal;
    return true;
}

/* The group of the pattern literal that `patch` writes into, when into
   is absent or a literal, or -1 after an error. into 0 takes the one group
   of a pattern with one and the whole match of a pattern without. */
static int64_t patch_group(struct checker *c, const struct expr *literal,
                           const struct expr *into, struct pos pos)
{
    const char *bytes = literal->as.text.bytes;
    size_t length = literal->as.text.length;
    int64_t count = pattern_group_count(bytes, length, true);
    int64_t group;

    if (into != NULL && into->kind == EXPR_STRING) {
        group = pattern_group_number(bytes, length, true, into->as.text.bytes,
                                     into->as.text.length);
        if (group < 0) {
            sema_error_at(c, into->pos, "the pattern has no group `%.*s`",
                          (int)into->as.text.length, into->as.text.bytes);
        }
        return group;
    }
    /* The literal is compared as the u64 it is before it becomes a
       group. A long of 32 bits took 4294967297 as group 1 (M44 of the
       audit). */
    if (into != NULL && into->as.integer > (uint64_t)count) {
        sema_error_at(c, into->pos, "the pattern has %lld group%s, and %llu "
                      "is none of them", (long long)count,
                      count == 1 ? "" : "s",
                      (unsigned long long)into->as.integer);
        return -1;
    }
    group = into != NULL ? (int64_t)into->as.integer : 0;
    if (group == 0 && count > 1) {
        sema_error_at(c, into != NULL ? into->pos : pos, "the pattern has "
                      "%lld groups, so `patch` names the one it writes into "
                      "with `into`", (long long)count);
        return -1;
    }
    return group == 0 ? count : group;
}

/* The arguments of a `patch` call after their check. offset and limit
   hold the default 0 when the call leaves them out. A text into stands in
   name, and into is then absent. A call that gives no name has the
   `none` of a `?str` in name, so an empty name stays a name, by item 2
   of "Answers of 2026-11-29". named says that the call gave a name,
   an empty one included. fixed says that with, find and offset are all
   literals. */
struct patch_args {
    struct expr *find;
    struct expr *with;
    struct expr *into;
    struct expr *name;
    struct expr *offset;
    struct expr *limit;
    bool pattern;
    bool named;
    bool fixed;
};

/* Checks the arguments of the `patch` call e into a. */
static bool check_patch_args(struct checker *c, struct expr *e,
                             struct patch_args *a)
{
    size_t given = e->as.call.arg_count;
    struct type *bytes = types_slice(c->types, sema_builtin(c, TYPE_U8));
    struct type *word = sema_builtin(c, TYPE_I64);
    struct type *t;
    bool ok = true;

    a->find = e->as.call.args[0];
    a->with = e->as.call.args[1];
    a->into = given > 2 ? e->as.call.args[2] : NULL;
    a->offset = given > 3 ? e->as.call.args[3] : int_literal(c, e->pos, 0);
    a->limit = given > 4 ? e->as.call.args[4] : int_literal(c, e->pos, 0);
    if (a->find->kind == EXPR_PATTERN) {
        t = sema_check_expr(c, a->find, types_byte_regex(c->types));
    } else {
        t = sema_check_expr(c, a->find, NULL);
    }
    if (sema_is_error(t)) {
        return false;
    }
    a->pattern = types_is_regex(t);
    if (a->pattern &&
        !sema_require(c, a->find, t, types_byte_regex(c->types))) {
        return false;
    }
    if (!a->pattern && !is_byte_slice(t)) {
        sema_error_at(c, a->find->pos, "`" METHOD_PATCH "` finds a `[]byte` "
                      "or a `" LANG_BYTE_REGEX "`, found `%s`", sema_tn(t));
        return false;
    }
    ok = check_arg(c, a->with, bytes);
    a->name = no_name(c, e->pos);
    a->named = false;
    if (a->into != NULL) {
        t = sema_check_expr(c, a->into, word);
        if (sema_is_error(t)) {
            ok = false;
        } else if (a->pattern && t->kind == TYPE_STR) {
            a->name = a->into;
            a->into = NULL;
            a->named = true;
        } else if (!sema_require(c, a->into, t, word)) {
            ok = false;
        } else if (!a->pattern && (a->into->kind != EXPR_INT ||
                                   a->into->as.integer != 0)) {
            sema_error_at(c, a->into->pos, "`into` names a group of a "
                          "pattern, and a byte sequence has none, so it is 0");
            ok = false;
        }
    }
    ok = check_arg(c, a->offset, word) && ok;
    ok = check_arg(c, a->limit, word) && ok;
    a->fixed = a->with->kind == EXPR_BYTES && a->offset->kind == EXPR_INT &&
               (a->find->kind == EXPR_PATTERN || a->find->kind == EXPR_BYTES);
    return ok;
}

/* The `patch` call e whose find is a `[]byte`, a call of `patch_bytes`
   or, when every argument it checks is a literal and with fits, of
   `patch_bytes_fixed`. */
static bool patch_bytes_call(struct checker *c, struct expr *e,
                             const struct patch_args *a)
{
    struct expr *field = e->as.call.callee;
    struct expr **args;
    struct symbol *f;

    if (a->fixed && a->offset->as.integer + a->with->as.text.length >
                        a->find->as.text.length) {
        sema_error_at(c, a->with->pos, "`with` of %zu byte%s at offset %llu "
                      "does not fit the %zu byte%s of `find`",
                      a->with->as.text.length,
                      a->with->as.text.length == 1 ? "" : "s",
                      (unsigned long long)a->offset->as.integer,
                      a->find->as.text.length,
                      a->find->as.text.length == 1 ? "" : "s");
        return false;
    }
    f = regex_function(c, field->pos, "data." METHOD_PATCH,
                       a->fixed ? "patch_bytes_fixed" : "patch_bytes", 5);
    if (f == NULL) {
        return false;
    }
    args = types_alloc_array(c->arena, 5, sizeof *args);
    args[0] = field->as.field.base;
    args[1] = a->find;
    args[2] = a->with;
    args[3] = a->offset;
    args[4] = a->limit;
    return call_of(c, e, f, args, 5);
}

/* Writes the group of a pattern literal find into a when into is absent
   or a literal, and checks that a literal with fits the fewest bytes the
   group matches. fixed then stays set. False after an error. */
static bool patch_literal_group(struct checker *c, struct expr *e,
                                struct patch_args *a)
{
    bool known = a->named ? a->name->kind == EXPR_STRING
                          : a->into == NULL || a->into->kind == EXPR_INT;
    int64_t group = -1;
    int64_t least;

    a->fixed = a->fixed && known;
    if (known) {
        /* An empty name names no group, as in `m.group("")`, by T431 of
           docs/audit/tests-findings.md. */
        group = patch_group(c, a->find, a->named ? a->name : a->into,
                            e->pos);
        if (group < 0) {
            return false;
        }
        a->into = int_literal(c, e->pos, (uint64_t)group);
        a->name = no_name(c, e->pos);
    }
    if (!a->fixed) {
        return true;
    }
    least = pattern_least_bytes(a->find->as.text.bytes,
                                a->find->as.text.length, group);
    if (a->offset->as.integer + a->with->as.text.length <= (uint64_t)least) {
        return true;
    }
    if (group == 0) {
        sema_error_at(c, a->with->pos, "`with` of %zu byte%s at offset %llu "
                      "does not fit the match, which can be %lld byte%s long",
                      a->with->as.text.length,
                      a->with->as.text.length == 1 ? "" : "s",
                      (unsigned long long)a->offset->as.integer,
                      (long long)least, least == 1 ? "" : "s");
    } else {
        sema_error_at(c, a->with->pos, "`with` of %zu byte%s at offset %llu "
                      "does not fit group %lld of the pattern, which can be "
                      "%lld byte%s long",
                      a->with->as.text.length,
                      a->with->as.text.length == 1 ? "" : "s",
                      (unsigned long long)a->offset->as.integer,
                      (long long)group, (long long)least,
                      least == 1 ? "" : "s");
    }
    return false;
}

/* The `patch` call e whose find is a `ByteRegex`, a call of `patch`, or
   for a pattern literal of `patch_fixed` or `patch_literal`. */
static bool patch_pattern_call(struct checker *c, struct expr *e,
                               struct patch_args *a)
{
    struct expr *field = e->as.call.callee;
    bool literal = a->find->kind == EXPR_PATTERN;
    struct expr **args;
    struct symbol *f;
    size_t i = 0;

    if (literal && !patch_literal_group(c, e, a)) {
        return false;
    }
    if (a->into == NULL) {
        a->into = int_literal(c, e->pos, 0);
    }
    f = regex_function(c, field->pos, "data." METHOD_PATCH,
                       !literal   ? "patch"
                       : a->fixed ? "patch_fixed"
                                  : "patch_literal",
                       literal ? 8 : 7);
    if (f == NULL) {
        return false;
    }
    args = types_alloc_array(c->arena, 8, sizeof *args);
    args[i++] = field->as.field.base;
    args[i++] = a->find;
    if (literal) {
        args[i++] = text_literal(c, a->find->pos, a->find->as.text.bytes,
                                 a->find->as.text.length);
    }
    args[i++] = a->with;
    args[i++] = a->into;
    args[i++] = a->name;
    args[i++] = a->offset;
    args[i++] = a->limit;
    return call_of(c, e, f, args, i);
}

/* DESIGN: `data.patch(find, with, into, at, limit)` is a call of a
   function of `anti.regex` with the data first, and every argument the
   call leaves out written as its default, 0. A `[]byte` find calls
   `patch_bytes`, and a pattern calls `patch`. Named arguments are not
   built, so `at` and `limit` come by position, after `into`, which a
   byte sequence takes as 0 alone. When find, with and at are all
   literals, the fit is checked here and the call is the one that ends
   in `_fixed`, which cannot fail. A pattern literal otherwise calls
   `patch_literal`, which fails with `LengthMismatch` alone. The span of a
   literal pattern can be as short as the fewest bytes its group matches,
   and that is what with must fit. */
static bool patch_call(struct checker *c, struct expr *e)
{
    size_t given = e->as.call.arg_count;
    struct patch_args a;

    if (given < 2 || given > 5) {
        sema_error_at(c, e->pos, "`" METHOD_PATCH "` takes 2 to 5 arguments, "
                      "found %zu", given);
        return false;
    }
    if (!check_patch_args(c, e, &a)) {
        return false;
    }
    return a.pattern ? patch_pattern_call(c, e, &a)
                     : patch_bytes_call(c, e, &a);
}

/* DESIGN: `s.to_bytes()` and `data.to_text()` are the calls `to_bytes(s)`
   and `to_text(data)` of `anti.text`, which the module then imports, as
   an `f"..."` does. Both copy, and `to_text` fails when the bytes are no
   valid UTF-8. */
static bool convert_call(struct checker *c, struct expr *e, bool bytes)
{
    struct expr *field = e->as.call.callee;
    const char *function = bytes ? METHOD_TO_TEXT : METHOD_TO_BYTES;
    char what[32];
    struct symbol *f;
    struct expr **args;

    if (e->as.call.arg_count != 0) {
        sema_error_at(c, e->pos, "`%s` takes no arguments", function);
        return false;
    }
    text_format(what, sizeof what, "%s.%s", bytes ? "data" : "s", function);
    f = module_function(c, &text_module, field->pos, what, function, 1);
    if (f == NULL) {
        return false;
    }
    args = types_alloc_array(c->arena, 1, sizeof *args);
    args[0] = field->as.field.base;
    return call_of(c, e, f, args, 1);
}

/* `m.group(n)`, `m.group("name")` and the same of `took_part`: the calls
   of `anti.regex` with the match first. */
static bool match_call(struct checker *c, struct expr *e, struct type *t)
{
    struct expr *field = e->as.call.callee;
    const char *method = sema_name_is(&field->as.field.name, MATCH_GROUP)
                             ? MATCH_GROUP
                             : MATCH_TOOK_PART;
    struct type *word = sema_builtin(c, TYPE_I64);
    struct expr *arg;
    struct type *got;
    struct symbol *f;
    struct expr **args;
    char name[32];
    char what[32];
    bool named;

    if (types_is_nullable(t)) {
        sema_usable_pointer(c, field->as.field.base, t);
        return false;
    }
    if (e->as.call.arg_count != 1) {
        sema_error_at(c, e->pos, "`%s` takes 1 argument, found %zu", method,
                      e->as.call.arg_count);
        return false;
    }
    arg = e->as.call.args[0];
    got = sema_check_expr(c, arg, word);
    if (sema_is_error(got)) {
        return false;
    }
    named = got->kind == TYPE_STR;
    if (!named && !sema_require(c, arg, got, word)) {
        return false;
    }
    if (t->pattern != NULL && !group_known(c, t->pattern, arg, named)) {
        return false;
    }
    text_format(name, sizeof name, "%s%s%s",
                types_is_byte_match(t) ? "bytes_" : "", method,
                named ? "_named" : "");
    text_format(what, sizeof what, "m.%s", method);
    if ((f = regex_function(c, field->pos, what, name, 2)) == NULL) {
        return false;
    }
    args = types_alloc_array(c->arena, 2, sizeof *args);
    args[0] = field->as.field.base;
    args[1] = arg;
    return call_of(c, e, f, args, 2);
}

/* Whether name is a method of `str`, `[]byte` or a match that the
   checker writes as a call of a library function. */
static bool is_method(const struct name *name)
{
    return str_method(name) != NULL || is_match_method(name) ||
           sema_name_is(name, METHOD_PATCH) ||
           sema_name_is(name, METHOD_TO_BYTES) ||
           sema_name_is(name, METHOD_TO_TEXT);
}

bool sema_pattern_call(struct checker *c, struct expr *e, struct type **fn)
{
    struct expr *callee = e->as.call.callee;
    const struct name *name = &callee->as.field.name;
    struct type *t;
    bool ok;

    if (!is_method(name)) {
        return false;
    }
    t = callee->as.field.checked
            ? callee->as.field.base->type
            : sema_check_expr(c, callee->as.field.base, NULL);
    callee->as.field.checked = true;
    if (sema_is_error(t)) {
        *fn = t;
        return true;
    }
    if ((t->kind == TYPE_STR || is_byte_slice(t)) &&
        str_method(name) != NULL) {
        ok = method_call(c, e, t->kind != TYPE_STR);
    } else if (is_byte_slice(t) && sema_name_is(name, METHOD_PATCH)) {
        ok = patch_call(c, e);
    } else if ((t->kind == TYPE_STR && sema_name_is(name, METHOD_TO_BYTES)) ||
               (is_byte_slice(t) && sema_name_is(name, METHOD_TO_TEXT))) {
        ok = convert_call(c, e, t->kind != TYPE_STR);
    } else if ((types_is_match(t) || types_is_maybe_match(t)) &&
               is_match_method(name)) {
        ok = match_call(c, e, t);
    } else if (t->kind == TYPE_POINTER && !t->nullable &&
               types_is_match(t->element) && is_match_method(name)) {
        /* A method of a match reads it through a pointer to it, as a
           function with `self` does, by T461 of
           docs/audit/tests-findings.md. */
        struct expr *at = sema_new_node(c, EXPR_UNARY, callee->pos);
        at->as.unary.op = TOKEN_STAR;
        at->as.unary.operand = callee->as.field.base;
        at->type = t->element;
        callee->as.field.base = at;
        ok = match_call(c, e, t->element);
    } else {
        return false;
    }
    *fn = ok ? e->as.call.callee->type : sema_builtin(c, TYPE_ERROR);
    return true;
}

/* DESIGN: a group of a pattern literal is a field of its match, `m.1` or
   `m.year`, which is the call `m.group(1)` or `m.group("year")`. The
   checker knows the groups of the literal, so a group it lacks is an
   error here. A match of any other pattern has `group` alone. */
struct type *sema_match_field(struct checker *c, struct expr *e,
                              struct type *t)
{
    struct expr *base = e->as.field.base;
    struct name name = e->as.field.name;
    struct expr *callee;
    struct expr *arg;
    struct pos pos = e->pos;

    if (types_is_nullable(base->type)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (t->pattern == NULL) {
        sema_error_at(c, pos, "`Match` has no field `%.*s`, and a match of a "
                      "pattern that is no literal gives its groups by "
                      "`group`", (int)(name.length - (e->as.field.element
                                                          ? 1 : 0)),
                      name.text + (e->as.field.element ? 1 : 0));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->as.field.element) {
        arg = sema_new_node(c, EXPR_INT, pos);
        /* The lexer refuses a number past u64, and a library file may
           still hold any name. */
        if (!arith_decimal(name.text + 1, name.length - 1,
                           &arg->as.integer)) {
            sema_error_at(c, pos, "`%.*s` names no group of a match",
                          (int)(name.length - 1), name.text + 1);
            return sema_builtin(c, TYPE_ERROR);
        }
        arg->spelling.bytes = name.text + 1;
        arg->spelling.length = name.length - 1;
    } else {
        arg = sema_new_node(c, EXPR_STRING, pos);
        arg->as.text.bytes = name.text;
        arg->as.text.length = name.length;
        arg->spelling = arg->as.text;
    }
    callee = sema_new_node(c, EXPR_FIELD, pos);
    callee->as.field.base = base;
    callee->as.field.name.text = MATCH_GROUP;
    callee->as.field.name.length = sizeof MATCH_GROUP - 1;
    callee->as.field.checked = true;
    memset(&e->as, 0, sizeof e->as);
    e->kind = EXPR_CALL;
    e->as.call.callee = callee;
    e->as.call.args = types_alloc_array(c->arena, 1, sizeof *e->as.call.args);
    e->as.call.args[0] = arg;
    e->as.call.arg_count = 1;
    return sema_check_call(c, e, NULL);
}

/* The test of the checked value, a match, as `value != none`, written
   over e. */
static void test_of(struct checker *c, struct expr *e, struct type *t)
{
    struct expr *value = sema_new_node(c, e->kind, e->pos);
    struct expr *none = sema_new_node(c, EXPR_NONE, e->pos);
    struct pos pos = e->pos;

    *value = *e;
    /* A failing call writes its result into its own node, which is value
       from here on. Left on e, the place named the comparison, which
       holds the call, and the copy of a tree walked the two without end.
       T429 of docs/audit/tests-findings.md. */
    if (value->kind == EXPR_CALL && value->as.call.out == e) {
        value->as.call.out = value;
    }
    none->type = types_is_nullable(t) ? t : types_with_none(c->types, t);
    memset(e, 0, sizeof *e);
    e->kind = EXPR_BINARY;
    e->pos = pos;
    e->as.binary.op = TOKEN_NE;
    e->as.binary.left = value;
    e->as.binary.right = none;
    e->type = sema_builtin(c, TYPE_BOOL);
}

/* DESIGN: a match stands as a condition on its own, in `if`, `while`,
   `&&`, `||` and `!`, and means that it matched. The checker writes it as
   the comparison with `none`, which the narrowing rule reads, so
   `if m { }` narrows m as `if m != none { }` does. A `matches` that is
   only tested is marked first, so its call asks for no groups. */
struct type *sema_check_test(struct checker *c, struct expr *e)
{
    struct type *t;

    if (e->kind == EXPR_CALL && e->as.call.callee->kind == EXPR_FIELD &&
        sema_name_is(&e->as.call.callee->as.field.name, "matches")) {
        e->as.call.tested = true;
    }
    t = sema_check_expr(c, e, NULL);
    if (types_is_match(t)) {
        t = sema_whole_optional(t, e);
    }
    if (sema_is_error(t) || !types_is_maybe_match(t)) {
        return t;
    }
    test_of(c, e, t);
    return e->type;
}

/* A new statement of kind at pos. */
static struct stmt *new_stmt(struct checker *c, enum stmt_kind kind,
                             struct pos pos)
{
    struct stmt *s = arena_alloc(c->arena, sizeof *s);

    s->kind = kind;
    s->pos = pos;
    return s;
}

/* The walk of a block for a statement that may give the name of an
   `if let` another value. */
struct name_writes {
    const struct name *name;
    bool written;
};

static bool names_it(const struct name_writes *w, const struct expr *e)
{
    return e != NULL && e->kind == EXPR_NAME &&
           types_same_name(&e->as.name, w->name);
}

static bool visit_write_expr(void *data, const struct expr *e);

static bool visit_write_stmt(void *data, const struct stmt *s)
{
    struct name_writes *w = data;

    if (s->kind == STMT_ASSIGN && names_it(w, s->as.assign.target)) {
        w->written = true;
    }
    return !w->written;
}

/* An anonymous function in the block may assign the name too, and `&m`
   gives a pointer through which anything may. */
static bool visit_write_expr(void *data, const struct expr *e)
{
    struct name_writes *w = data;

    if (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_AMP &&
        names_it(w, e->as.unary.operand)) {
        w->written = true;
    }
    if (e->kind == EXPR_FN && e->as.fn != NULL && !w->written) {
        struct ast_visitor v = {visit_write_expr, visit_write_stmt, w};
        ast_walk_block(&v, e->as.fn->body);
    }
    return !w->written;
}

/* Whether b may give a name spelled as name another value. The walk
   reads the spelling before the checker resolves it, so a name of an
   inner block that shadows it counts as well. */
static bool block_writes(const struct block *b, const struct name *name)
{
    struct name_writes w = {name, false};
    struct ast_visitor v = {visit_write_expr, visit_write_stmt, &w};

    ast_walk_block(&v, b);
    return w.written;
}

/* DESIGN: `if let m = e { } else { }` on a value that may be `none`, a
   match among them, binds m in the first block, where it holds one, and
   runs the `else` where it does not. The checker writes it as the block
   `{ let m = e; if m != none { } else { } }` with m narrowed in the first
   block, so lowering reads a `let` and an `if`. The `else` is checked
   before m is declared, so it does not see m. A closure in the block
   reads m narrowed when nothing in the block can assign it, which the
   `if let` form promises: m holds the value. */
void sema_if_let_none(struct checker *c, struct stmt *s, struct type *t)
{
    struct switch_arm *arm = &s->as.switch_stmt.arms[0];
    struct expr *value = s->as.switch_stmt.value;
    struct block *otherwise = s->as.switch_stmt.otherwise->as.block;
    struct block *body = arm->body->as.block;
    struct stmt *let = new_stmt(c, STMT_LET, s->pos);
    struct stmt *test = new_stmt(c, STMT_IF, s->pos);
    struct if_branch *branch = arena_alloc(c->arena, sizeof *branch);
    struct block *both = arena_alloc(c->arena, sizeof *both);
    struct expr *cond = sema_new_node(c, EXPR_NAME, arm->pos);
    struct scope scope;
    struct scope inner;
    struct symbol *sym;
    bool bind = true;

    sema_check_block(c, otherwise);
    let->as.let.name = arm->value->as.name;
    let->as.let.name_pos = arm->pos;
    let->as.let.value = value;
    /* A binding borrows the function it holds, as a `let` of anything
       but a snapshot does: m borrows an `own fn` in the form of two
       words, and its owner frees the snapshot. T255 of
       docs/audit/tests-findings.md. The check of `let` refuses a value
       that nothing would own then, as the copy of `dup`. */
    if (t->kind == TYPE_FN && t->owned) {
        struct type *borrowed = types_fn_form(c->types, t, true, true);
        bind = sema_require(c, value, t, borrowed);
        t = borrowed;
    }
    sema_enter_scope(c, &scope);
    sym = sema_declare(c, SYMBOL_LOCAL, &let->as.let.name, arm->pos,
                       "`%.*s` is already declared in this block");
    if (sym != NULL) {
        sym->type = t;
        sym->stmt = let;
        let->as.let.symbol = sym;
        if (bind) {
            sema_bind_value(c, value, let->as.let.name, t);
        }
        /* A failing call writes its result through a pointer into the
           local, as it does for any `let`. */
        if (value->kind == EXPR_CALL && value->as.call.out != NULL) {
            sym->address_taken = true;
        }
        cond->as.name = let->as.let.name;
        cond->symbol = sym;
        cond->type = t;
        test_of(c, cond, t);
        sym->steady = !block_writes(body, &let->as.let.name);
        sema_enter_scope(c, &inner);
        sema_narrow(c, sym, types_without_none(c->types, t));
        sema_check_block(c, body);
        sema_leave_scope(c, &inner);
    }
    sema_leave_scope(c, &scope);
    branch->cond = cond;
    branch->body = body;
    test->as.if_chain.branches = branch;
    test->as.if_chain.count = 1;
    test->as.if_chain.else_body = otherwise;
    both->pos = s->pos;
    both->end = s->pos;
    both->stmts = types_alloc_array(c->arena, 2, sizeof *both->stmts);
    both->stmts[0] = let;
    both->stmts[1] = test;
    both->count = 2;
    s->kind = STMT_BLOCK;
    memset(&s->as, 0, sizeof s->as);
    s->as.block = both;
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

/* The bytes of span of the pattern, cut to fit a message. */
static void pattern_piece(char *out, size_t size, const struct expr *e,
                          struct pattern_span span)
{
    size_t length = span.end - span.start;

    if (length > 24) {
        text_format(out, size, "%.*s...", 21,
                    e->as.text.bytes + span.start);
    } else {
        text_format(out, size, "%.*s", (int)length,
                    e->as.text.bytes + span.start);
    }
}

/* DESIGN: a pattern literal is checked where it stands. PCRE2, linked
   into antic, compiles it with the options the program compiles it with
   at start, so a malformed pattern is an error at the byte PCRE2 names.
   The safety check `exponential-pattern` then reads its repeats. The
   module imports `anti.regex`, whose classes are the failures of a
   pattern and which names what the program links, as an `f"..."` asks
   for `anti.text`. A literal takes its mode from where it stands, as an
   anonymous function takes its types: where a `ByteRegex` is expected it
   is a byte pattern, and everywhere else a pattern of text. */
struct type *sema_check_pattern(struct checker *c, struct expr *e,
                                struct type *expected)
{
    bool bytes = expected != NULL && types_is_byte_regex(expected);
    struct pattern_span inner;
    struct pattern_span outer;
    char message[ANTI_PATTERN_MESSAGE];
    size_t offset = 0;

    if (sema_find_library(c, &regex_module) == NULL) {
        sema_error_at(c, e->pos, "a pattern literal is compiled by `"
                      REGEX_MODULE "`, so the module imports `" REGEX_MODULE
                      "`");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!pattern_compiles(e->as.text.bytes, e->as.text.length, bytes,
                          &offset, message, sizeof message)) {
        sema_error_at(c, pattern_position(e, offset), "malformed pattern: %s",
                      message);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (pattern_exponential(e->as.text.bytes, e->as.text.length, &inner,
                            &outer)) {
        char in[32];
        char around[32];
        pattern_piece(in, sizeof in, e, inner);
        pattern_piece(around, sizeof around, e, outer);
        sema_check_at(c, NAME_EXPONENTIAL_PATTERN,
                      pattern_position(e, inner.start),
                      "the repeat `%s` inside `%s` can take exponential time, "
                      "write a possessive quantifier, `a++`, or an atomic "
                      "group, `(?>...)`", in, around);
    }
    return bytes ? types_byte_regex(c->types) : types_regex(c->types);
}

/* DESIGN: `Regex.compile(text)` is the call `compile(text)` of
   `anti.regex`, which the checker writes over the callee and checks as
   any call, so the argument, the failure and its handler follow the rules
   of a program's own call. The module it names cannot be written in a
   program. It stands in a scope of its own, as the one of an `f"..."`
   does. */
static const struct name hidden_regex = {"<regex>", 7};

struct type *sema_check_regex_compile(struct checker *c, struct expr *e,
                                      struct type *expected)
{
    struct expr *callee = e->as.call.callee;
    const struct name *name = &callee->as.field.name;
    bool bytes = sema_name_is(&callee->as.field.base->as.name,
                              LANG_BYTE_REGEX);
    const char *type = bytes ? LANG_BYTE_REGEX : LANG_REGEX;
    const char *function = bytes ? REGEX_COMPILE_BYTES : REGEX_COMPILE;
    const char *what = bytes ? "`" LANG_BYTE_REGEX "." REGEX_COMPILE "` calls"
                             : "`" LANG_REGEX "." REGEX_COMPILE "` calls";
    const struct interface *lib;
    struct symbol *home;
    struct scope scope;
    struct type *t;

    if (!sema_name_is(name, REGEX_COMPILE)) {
        sema_error_at(c, callee->pos, "`%s` has no function `%.*s`", type,
                      (int)name->length, name->text);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sema_std_function(c, e->pos, what, &regex_module, function, 1) ==
        NULL) {
        return sema_builtin(c, TYPE_ERROR);
    }
    lib = sema_find_library(c, &regex_module);
    sema_enter_scope(c, &scope);
    home = sema_declare(c, SYMBOL_MODULE, &hidden_regex, e->pos,
                        "`%.*s` is already declared");
    home->home = lib;
    callee->as.field.base->as.name = hidden_regex;
    callee->as.field.name.text = function;
    callee->as.field.name.length = strlen(function);
    t = sema_check_call(c, e, expected);
    sema_leave_scope(c, &scope);
    return t;
}
