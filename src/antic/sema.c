/* The helpers every file of the checker shares: scopes and lookup,
   narrowing, the resolution of types and signatures and the items of the
   standard modules the checker names. The passes over the function
   bodies and over what crosses to C, and sema_check, which runs every
   pass in order. sema_declare.c holds the passes that declare the items. */

#include "sema.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema_checker.h"

/* DESIGN: one pass over the syntax tree per module, after every
   module-level name is declared, so an item can be used before its
   declaration. Each expression is checked with the type its context
   expects, which is how a literal gets its type. The checker writes the
   type into every expression and a symbol into every name. */

/* Helpers */

/* The path of the root module, which the checker looks up its standard
   items in. */
static const struct name lang_module = {LANG_MODULE, sizeof LANG_MODULE - 1};

/* The bits of v read as a two's complement int64_t. C leaves the
   conversion of a uint64_t above INT64_MAX to the implementation, so a
   negative value is computed from its complement. */
int64_t sema_signed_bits(uint64_t v)
{
    return v <= INT64_MAX ? (int64_t)v : -(int64_t)~v - 1;
}

void sema_error_at(struct checker *c, struct pos pos, const char *format,
                   ...)
{
    va_list args;

    if (c->ctx.quiet > 0) {
        c->trial_mistakes += c->ctx.quiet == c->trial_quiet;
        return;
    }
    va_start(args, format);
    diagnostics_vadd(c->diags, pos.line, pos.column, format, args);
    va_end(args);
    c->ok = false;
}

void sema_check_at(struct checker *c, enum diag_name name, struct pos pos,
                   const char *format, ...)
{
    va_list args;

    if (c->ctx.quiet > 0) {
        return;
    }
    va_start(args, format);
    diagnostics_vcheck(c->diags, name, pos.line, pos.column, format, args);
    va_end(args);
}

/* A type name for a message, kept in one of four rotating buffers so
   that one message can name up to four types. DESIGN: the buffers are
   global state, which antic may keep since it runs on one thread. The
   fifth call writes over the first, so a caller that keeps the text
   while it checks more of the tree copies it, as sema_check_field_inits
   does. */
/* The spelling of the module the checker reads, which sema_tn follows.
   DESIGN: global for the reason of the buffers below. */
static unsigned module_spelled;

const char *sema_tn(const struct type *t)
{
    static char buffers[4][96];
    static size_t next;
    struct text text = {0};
    char *buffer = buffers[next++ % 4];

    types_name_spelled(&text, t, module_spelled, sizeof buffers[0]);
    text_format(buffer, sizeof buffers[0], "%s", text_cstr(&text));
    text_free(&text);
    return buffer;
}

struct type *sema_builtin(struct checker *c, enum type_kind kind)
{
    return types_builtin(c->types, kind);
}

bool sema_is_error(const struct type *t)
{
    return t == NULL || t->kind == TYPE_ERROR;
}

bool sema_name_is(const struct name *a, const char *text)
{
    return a->length == strlen(text) && memcmp(a->text, text, a->length) == 0;
}

struct expr *sema_new_node(struct checker *c, enum expr_kind kind,
                           struct pos pos)
{
    struct expr *e = arena_alloc(c->arena, sizeof *e);
    e->kind = kind;
    e->pos = pos;
    return e;
}

bool sema_has_body(const struct item *fn)
{
    return fn->body != NULL || fn->runtime != NULL ||
           (fn->symbol != NULL && fn->symbol->home != NULL &&
            fn->contract != FN_ABSTRACT);
}

/* Scopes */

struct symbol *sema_scope_find_local(const struct scope *s,
                                     const struct name *name)
{
    size_t i;

    for (i = 0; i < s->count; i++) {
        if (types_same_name(&s->entries[i].name, name)) {
            return s->entries[i].symbol;
        }
    }
    return NULL;
}

/* The item whose body holds it: the type that declares a member, and
   the item itself otherwise. */
const struct item *sema_within(const struct item *it)
{
    return it != NULL && it->owner != NULL ? it->owner : it;
}

/* DESIGN: Q20 of "Answers of 2026-10-24". The bare name of a `const` of a
   class body reaches it inside that class: in its fields, their defaults and
   its functions. A derived class names a constant of its base as `Shape.MAX`.
   The constant stands at the level of its class, so a local or a parameter of
   the same name wins and an item of the module of the same name is hidden. */
static struct symbol *body_constant(const struct item *it,
                                    const struct name *name)
{
    size_t i;

    for (i = 0; i < it->member_count; i++) {
        const struct item *m = it->members[i];
        if (m->kind == ITEM_CONST && m->symbol != NULL &&
            types_same_name(&m->name, name)) {
            return m->symbol;
        }
    }
    return NULL;
}

/* DESIGN: every name of `anti.lang` is visible in every module without an
   import, by L-12 of docs/v2-spec.md, and `lang` names the module. A name
   the module declares or imports is found before, so it hides the one of
   `anti.lang`, and `lang.Name` still reaches that. The symbol of name, or
   NULL. */
static struct symbol *lang_name(const struct checker *c,
                                const struct name *name)
{
    struct symbol *found;

    if (c->lang == NULL) {
        return NULL;
    }
    found = types_same_name(name, &c->lang->name)
                ? c->lang
                : sema_library_item(c->lang->home, name);
    if (found != NULL) {
        c->module->uses_lang = true;
    }
    return found != NULL ? found : sema_regex_type(c, name);
}

/* An item of the module by name, the constants of c->ctx.within
   first, or a name of `anti.lang`. */
struct symbol *sema_module_find(const struct checker *c,
                                const struct name *name)
{
    struct symbol *found = sema_type_param_find(c, name);

    if (found != NULL) {
        return found;
    }
    found = c->ctx.within != NULL ? body_constant(c->ctx.within, name)
                                  : NULL;

    if (found == NULL) {
        found = sema_scope_find_local(&c->module_scope, name);
    }
    return found != NULL ? found : lang_name(c, name);
}

struct symbol *sema_lookup(const struct checker *c, const struct name *name)
{
    const struct scope *s;

    for (s = c->ctx.scope; s != NULL; s = s->parent) {
        struct symbol *found = s == &c->module_scope
                                   ? sema_module_find(c, name)
                                   : sema_scope_find_local(s, name);
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

/* Modules */

/* `anti.c`, whose names the parser resolves. No item of it is left for
   the checker. */
static const struct interface c_module = {.module = C_MODULE};

const struct interface *sema_find_library(const struct checker *c,
                                          const struct name *module)
{
    size_t i;

    for (i = 0; i < c->library_count; i++) {
        if (sema_name_is(module, c->libraries[i]->module)) {
            return c->libraries[i];
        }
    }
    return sema_name_is(module, C_MODULE) ? &c_module : NULL;
}

struct symbol *sema_library_item(const struct interface *lib,
                                 const struct name *name)
{
    size_t i;

    for (i = 0; i < lib->item_count; i++) {
        if (types_same_name(&lib->items[i]->name, name)) {
            return lib->items[i];
        }
    }
    return NULL;
}

/* DESIGN: `Regex` and `Match` stand in `anti.lang`, by R-3 of
   docs/v2-spec.md, and `anti.regex` declares them. Every search for a name
   of a module goes through here, so an alias of `anti.lang`, a path and a
   listed name find the two as `Regex` alone does. `Object` is an item of
   `anti.lang` by LIB-5, and the compiler declares it. */
struct symbol *sema_module_item(const struct checker *c,
                                const struct interface *lib,
                                const struct name *name)
{
    struct symbol *found = sema_library_item(lib, name);

    if (found != NULL || strcmp(lib->module, LANG_MODULE) != 0) {
        return found;
    }
    return sema_name_is(name, LANG_OBJECT) ? c->object
                                           : sema_regex_type(c, name);
}

/* Put a name and its symbol into the scope s. */
void sema_scope_put(struct scope *s, const struct name *name,
                    struct symbol *sym)
{
    s->entries = alloc_grow(s->entries, &s->capacity, s->count,
                            sizeof *s->entries);
    s->entries[s->count].name = *name;
    s->entries[s->count].symbol = sym;
    s->count++;
}

/* Declare a symbol in the current scope. A second name in the same scope
   is an error, a name that an outer scope holds is shadowed. */
struct symbol *sema_declare(struct checker *c, enum symbol_kind kind,
                            const struct name *name, struct pos pos,
                            const char *duplicate_message)
{
    struct scope *s = c->ctx.scope;
    struct symbol *sym;

    if (sema_scope_find_local(s, name) != NULL) {
        sema_error_at(c, pos, duplicate_message, (int)name->length, name->text);
        return NULL;
    }
    sym = arena_alloc(c->arena, sizeof *sym);
    sym->kind = kind;
    sym->name = *name;
    sym->pos = pos;
    sym->frame = c->ctx.function;
    sym->depth = s->depth;
    sema_scope_put(s, name, sym);
    return sym;
}

bool sema_is_module_variable(const struct symbol *sym)
{
    return sym != NULL && sym->kind == SYMBOL_GLOBAL;
}

/* Whether sym is an item of a library that a direct import put into the
   module scope under its own name. */
bool sema_direct_item(const struct symbol *sym)
{
    return sym != NULL && sym->home != NULL && sym->kind != SYMBOL_MODULE;
}

/* DESIGN: the name after `catch` is any identifier. The object model makes
   a name that an outer scope holds a warning of the checker and not an
   error. Only a variable is reported, because that is what the message
   names. A function or a constant of the module is no variable. The call
   stands inside the handler's own scope, so the lookup starts at the scope
   above it. */
void sema_warn_catch_shadow(struct checker *c, const struct name *name,
                            struct pos pos)
{
    const struct symbol *outer;

    if (c->ctx.quiet > 0 || name->length == 0) {
        return;
    }
    outer = sema_lookup(c, name);
    if (outer == NULL ||
        (outer->kind != SYMBOL_LOCAL && outer->kind != SYMBOL_PARAM)) {
        return;
    }
    diagnostics_warn(c->diags, NAME_SHADOWED_CATCH, pos.line, pos.column,
                     "`%.*s` shadows the outer `%.*s`", (int)name->length,
                     name->text, (int)name->length, name->text);
}

void sema_enter(struct checker *c, const struct context *next,
                struct context *saved)
{
    *saved = c->ctx;
    c->ctx = *next;
}

void sema_leave(struct checker *c, const struct context *saved)
{
    c->ctx = *saved;
}

void sema_enter_quiet(struct checker *c, struct context *saved)
{
    struct context next = c->ctx;

    next.quiet++;
    sema_enter(c, &next, saved);
}

void sema_enter_sized(struct checker *c, struct context *saved)
{
    struct context next = c->ctx;

    next.target_sized = true;
    sema_enter(c, &next, saved);
}

void sema_enter_within(struct checker *c, const struct item *within,
                       struct context *saved)
{
    struct context next = c->ctx;

    next.within = within;
    sema_enter(c, &next, saved);
}

struct context sema_declaration_context(struct checker *c,
                                        const struct item *within)
{
    struct context at;

    memset(&at, 0, sizeof at);
    at.scope = &c->module_scope;
    at.within = within;
    return at;
}

void sema_enter_scope(struct checker *c, struct scope *s)
{
    struct context next = c->ctx;

    memset(s, 0, sizeof *s);
    s->parent = c->ctx.scope;
    s->depth = c->ctx.scope != NULL ? c->ctx.scope->depth + 1 : 0;
    next.scope = s;
    sema_enter(c, &next, &s->outer);
}

void sema_leave_scope(struct checker *c, struct scope *s)
{
    sema_leave(c, &s->outer);
    free(s->entries);
    free(s->narrowed);
}

/* Whether the code being checked runs where the body of fn does: in that
   body, or in an `f"..."` that stands in it. */
static bool runs_in(const struct checker *c, const struct item *fn)
{
    const struct item *it = c->ctx.function;

    while (it != NULL && it != fn && it->is_format) {
        it = it->enclosing;
    }
    return it == fn;
}

/* The type a check proved for sym, or NULL when no enclosing block holds
   one. The innermost record wins, so a block that put the declared type
   back ends the narrowing of every block outside it as well. DESIGN: a
   function literal sees no narrowing of a name it captures, by `S-14` of
   docs/v2-spec.md, so a record counts in the function whose body holds the
   test alone. A test inside the literal counts there. The parts of an
   `f"..."` read a name where its frame stands. No closure or pointer changes
   a name that a check narrows, so the type holds at each write. The name of
   an `if let` that its block never assigns holds its value wherever the
   block reaches. */
struct type *sema_narrowed_type(const struct checker *c,
                                const struct symbol *sym)
{
    const struct scope *s;
    size_t i;

    for (s = c->ctx.scope; s != NULL; s = s->parent) {
        for (i = 0; i < s->narrowed_count; i++) {
            if (s->narrowed[i].symbol == sym &&
                (sym->steady || runs_in(c, s->narrowed[i].function))) {
                return s->narrowed[i].type;
            }
        }
    }
    return NULL;
}

/* Record that sym has type t for the rest of the current block, unless
   the function may change it unseen. */
void sema_narrow(struct checker *c, struct symbol *sym, struct type *t)
{
    if (sema_changes_unseen(sym)) {
        sym->check_lost = true;
    } else {
        sema_set_narrowed(c, sym, t);
    }
}

/* Record in the current scope that a read of sym gives a value of type
   t. */
void sema_set_narrowed(struct checker *c, struct symbol *sym, struct type *t)
{
    struct scope *s = c->ctx.scope;
    size_t i;

    for (i = 0; i < s->narrowed_count; i++) {
        if (s->narrowed[i].symbol == sym) {
            s->narrowed[i].type = t;
            return;
        }
    }
    s->narrowed = alloc_grow(s->narrowed, &s->narrowed_capacity,
                             s->narrowed_count, sizeof *s->narrowed);
    s->narrowed[s->narrowed_count].symbol = sym;
    s->narrowed[s->narrowed_count].type = t;
    s->narrowed[s->narrowed_count].function = c->ctx.function;
    s->narrowed_count++;
}

/* An assignment to sym ends every narrowing of it, in the block that
   holds the record and so in every block inside that one. */
void sema_end_narrowing(struct checker *c, const struct symbol *sym)
{
    struct scope *s;
    size_t i;

    for (s = c->ctx.scope; s != NULL; s = s->parent) {
        for (i = 0; i < s->narrowed_count; i++) {
            if (s->narrowed[i].symbol == sym) {
                s->narrowed[i].type = sym->type;
            }
        }
    }
}

/* DESIGN: the body of a loop runs again after an assignment that stands
   below a read of the name, so what a check before the loop proved holds
   for no name that the loop assigns. The condition of a `while` runs again
   as well and holds no assignment, by E-3. */
void sema_end_narrowing_in_loop(struct checker *c, const struct block *body)
{
    const struct scope *s;
    size_t i;

    for (s = c->ctx.scope; s != NULL; s = s->parent) {
        for (i = 0; i < s->narrowed_count; i++) {
            struct symbol *sym = s->narrowed[i].symbol;
            struct name_changes found = {0};
            if (s->narrowed[i].type != sym->type) {
                sema_name_changes(c, sym, body, &found);
            }
            if (found.assigned) {
                sema_end_narrowing(c, sym);
            }
        }
    }
}

/* DESIGN: a `defer` runs when its block ends, after every statement below
   it. A name that one of the statements of after assigns is read in the
   `defer` with its declared type. The caller gives the scope, which
   holds that type for the `defer` alone. */
void sema_widen_deferred(struct checker *c, const struct block *after)
{
    const struct scope *s;
    size_t i;

    for (s = c->ctx.scope->parent; s != NULL; s = s->parent) {
        for (i = 0; i < s->narrowed_count; i++) {
            struct symbol *sym = s->narrowed[i].symbol;
            struct name_changes found = {0};
            sema_name_changes(c, sym, after, &found);
            if (found.assigned) {
                sema_set_narrowed(c, sym, sym->type);
            }
        }
    }
}

/* Types */

/* A constant expression of type int with a value of at least 1, or a
   symbolic value. DESIGN: a length computed from size_of stays symbolic,
   and the back end checks that it is at least 1 on its target. It
   stands in a struct field and a local variable alone. */
struct type *sema_array_of(struct checker *c, struct expr *e,
                           struct type *element)
{
    struct const_value v;

    if (sema_refuse_runtime_parts(c, e) ||
        sema_is_error(sema_check_expr(c, e, sema_builtin(c, TYPE_I64))) ||
        sema_is_error(element)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->type->kind != TYPE_I64) {
        sema_error_at(c, e->pos, "an array length has type `int`, found `%s`",
                      sema_tn(e->type));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!sema_eval_const(c, e, &v)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (v.kind == CONST_SYMBOLIC) {
        if (!c->ctx.target_sized) {
            sema_error_at(c, e->pos,
                          "a length computed from `size_of` is allowed "
                          "only in a struct field or a local variable");
            return sema_builtin(c, TYPE_ERROR);
        }
        return types_array_symbolic(c->types, element, v.as.symbolic);
    }
    if (sema_signed_bits(v.as.integer) < 1) {
        sema_error_at(c, e->pos, "an array length is at least 1");
        return sema_builtin(c, TYPE_ERROR);
    }
    return types_array(c->types, element, v.as.integer);
}

/* DESIGN: an unknown module has one message in a module, and so has a name
   that a refused import would have declared. A missing import would otherwise
   give one for each type that names it. An unknown type that no import names
   has one message in a declaration, `P-2` of docs/v2-decisions.md. */

/* The declaration being checked: the function whose signature or whose body it
   is, or the type. An anonymous function is part of the body around it. NULL
   in a constant or a variable of the module. */
static const struct item *declaration_of(const struct checker *c, bool *body)
{
    const struct item *it = c->ctx.signature;

    *body = it == NULL && c->ctx.function != NULL;
    if (it == NULL) {
        it = *body ? c->ctx.function : c->ctx.within;
    }
    while (it != NULL && it->enclosing != NULL) {
        it = it->enclosing;
        *body = true;
    }
    return it;
}

/* The unknown name that c has noted as kind, in the declaration in for
   UNKNOWN_TYPE, or NULL. */
static const struct unknown_name *find_unknown(const struct checker *c,
                                               const struct name *name,
                                               enum unknown_kind kind,
                                               const struct item *in, bool body)
{
    size_t i;

    for (i = 0; i < c->unknown_count; i++) {
        const struct unknown_name *n = &c->unknown[i];
        if (n->kind == kind && n->in == in && n->body == body &&
            types_same_name(&n->name, name)) {
            return n;
        }
    }
    return NULL;
}

static void note_unknown(struct checker *c, const struct name *name,
                         enum unknown_kind kind, const struct item *in,
                         bool body)
{
    struct unknown_name *n;

    /* A quiet check gives no message, so it leaves the name for a later
       one. */
    if (c->ctx.quiet > 0) {
        return;
    }
    c->unknown = alloc_grow(c->unknown, &c->unknown_capacity,
                            c->unknown_count, sizeof *c->unknown);
    n = &c->unknown[c->unknown_count++];
    n->name = *name;
    n->kind = kind;
    n->in = in;
    n->body = body;
}

void sema_unknown_module(struct checker *c, const struct name *name,
                         struct pos pos)
{
    if (!sema_is_lost(c, name) &&
        find_unknown(c, name, UNKNOWN_MODULE, NULL, false) == NULL) {
        sema_error_at(c, pos, "cannot find module `%.*s`", (int)name->length,
                      name->text);
        note_unknown(c, name, UNKNOWN_MODULE, NULL, false);
    }
}

/* Report an unknown type at pos, once in a declaration. */
static void unknown_type(struct checker *c, const struct name *name,
                         struct pos pos)
{
    bool body;
    const struct item *in = declaration_of(c, &body);

    if (sema_is_lost(c, name) ||
        (in != NULL &&
         find_unknown(c, name, UNKNOWN_TYPE, in, body) != NULL)) {
        return;
    }
    sema_error_at(c, pos, "unknown type `%.*s`", (int)name->length,
                  name->text);
    note_unknown(c, name, UNKNOWN_TYPE, in, body);
}

void sema_note_lost(struct checker *c, const struct name *name)
{
    note_unknown(c, name, UNKNOWN_IMPORT, NULL, false);
}

bool sema_is_lost(const struct checker *c, const struct name *name)
{
    return find_unknown(c, name, UNKNOWN_IMPORT, NULL, false) != NULL;
}

/* The library that the module name refers to, or NULL after an error. */
static const struct interface *module_of(struct checker *c,
                                         const struct name *module,
                                         struct pos pos)
{
    struct symbol *sym = sema_lookup(c, module);

    if (sym == NULL || sym->kind != SYMBOL_MODULE) {
        sema_unknown_module(c, module, pos);
        return NULL;
    }
    return sym->home;
}

/* The type of module.name, a pub struct of an imported module. */
struct type *sema_imported_struct(struct checker *c,
                                  const struct name *module,
                                  const struct name *name, struct pos pos)
{
    const struct interface *lib = module_of(c, module, pos);
    struct symbol *sym;

    if (lib == NULL) {
        return sema_builtin(c, TYPE_ERROR);
    }
    sym = sema_module_item(c, lib, name);
    if (sym == NULL || sym->kind != SYMBOL_STRUCT) {
        sema_error_at(c, pos, "`%.*s` has no public type `%.*s`",
                      (int)module->length, module->text, (int)name->length,
                      name->text);
        return sema_builtin(c, TYPE_ERROR);
    }
    return sym->type;
}

/* A type of an imported module, `module.Name`. */
static struct type *resolve_imported(struct checker *c, struct type_expr *t)
{
    struct type *imported =
        sema_imported_struct(c, &t->module, &t->name, t->pos);

    /* A generic of a library is named with its arguments, as one of the
       module is. */
    if (!sema_is_error(imported) && imported->type_param_count > 0) {
        if (t->arg_count == 0) {
            sema_error_at(c, t->pos, "`%s` takes %zu type argument%s",
                          sema_tn(imported), imported->type_param_count,
                          imported->type_param_count == 1 ? "" : "s");
            return sema_builtin(c, TYPE_ERROR);
        }
        return sema_copy_of(c, imported, t->args, t->arg_count, t->pos);
    }
    if (t->arg_count > 0 && !sema_is_error(imported)) {
        sema_error_at(c, t->pos, "`%.*s.%.*s` is not generic",
                      (int)t->module.length, t->module.text,
                      (int)t->name.length, t->name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    return imported;
}

/* A type the module declares or names in `anti.lang`, `Name` or
   `Name<Args>`. */
static struct type *resolve_named(struct checker *c, struct type_expr *t)
{
    struct symbol *sym;
    struct type *declared;

    if (t->module.length > 0) {
        return resolve_imported(c, t);
    }
    sym = sema_module_find(c, &t->name);
    /* DESIGN: `Object` is the root of every class chain, which the
       compiler declares. A program writes the name where the object model
       uses it, as in `let o: *Object = s;`, and a class of that
       name in the module wins over it. */
    if (sym == NULL &&
        (declared = types_declared(c->types, &t->name)) != NULL) {
        return declared;
    }
    /* DESIGN: `never` is a result alone, written after `->`, and the type
       has no values. Elsewhere the word names a type of the program, and
       without one the message says why. */
    if (sym == NULL && sema_name_is(&t->name, "never")) {
        sema_error_at(c, t->pos, "`never` is the result of a function "
                      "that does not return, and no value has it");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sym == NULL || sym->kind != SYMBOL_STRUCT) {
        unknown_type(c, &t->name, t->pos);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A generic is named with its type arguments, and the name of
       anything else takes none. */
    if (sym->type != NULL && sym->type->type_param_count > 0) {
        if (t->arg_count == 0) {
            size_t own = sym->type->type_param_count;
            sema_error_at(c, t->pos, "`%s` takes %zu type argument%s",
                          sema_tn(sym->type), own, own == 1 ? "" : "s");
            return sema_builtin(c, TYPE_ERROR);
        }
        return sema_copy_of(c, sym->type, t->args, t->arg_count, t->pos);
    }
    if (t->arg_count > 0 && sym->type != NULL) {
        sema_error_at(c, t->pos, "`%.*s` is not generic",
                      (int)t->name.length, t->name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A type whose own declaration names it, as `enum A: A`, has no
       type yet while that declaration is resolved. */
    if (sym->type == NULL) {
        sema_error_at(c, t->pos, "`%.*s` names itself in its own "
                      "declaration", (int)t->name.length, t->name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    return sym->type;
}

/* A function type, `fn(A) -> R` with its marks. */
static struct type *resolve_fn_type(struct checker *c, struct type_expr *t)
{
    struct type **params =
        types_alloc_array(c->arena, t->param_count + 1, sizeof *params);
    struct type *result = sema_builtin(c, TYPE_VOID);
    struct type *fn;
    size_t i;

    for (i = 0; i < t->param_count; i++) {
        t->params[i]->of_param = true;
        params[i] = sema_param_form(c, sema_resolve_type(c, t->params[i]),
                                    t->params[i]->pos);
        if (sema_is_error(params[i])) {
            return params[i];
        }
    }
    if (t->result != NULL &&
        sema_is_error(result = sema_resolve_type(c, t->result))) {
        return result;
    }
    if (t->result != NULL &&
        sema_refuse_class_value(c, t->result->pos, result)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* `fn(A) -> R may fail` takes the ABI form a `may fail` function
       has, so a value of it holds such a function as it is. */
    if (t->may_fail) {
        struct type *error = sema_error_class(c, t->pos);
        if (error == NULL) {
            return sema_builtin(c, TYPE_ERROR);
        }
        if (t->result != NULL) {
            params[t->param_count] = types_pointer(c->types, result);
        }
        fn = types_fn_failing(c->types, params,
                              t->param_count + (t->result != NULL ? 1 : 0),
                              types_pointer_nullable(c->types, error),
                              t->result != NULL);
    } else {
        fn = types_fn(c->types, params, t->param_count, result);
    }
    if (t->never) {
        fn = types_fn_never(c->types, fn);
    }
    if (t->worker) {
        fn = types_fn_worker(c->types, fn, true);
    }
    return t->nullable ? types_with_none(c->types, fn) : fn;
}

/* DESIGN: a class below an abstract one may be larger, so a walk of a slice
   of the abstract class would read other memory than the values. Every slice
   type that a program writes passes here, in a type and in the literal
   `[]T { }`, so it is refused here alone. */
struct type *sema_slice_of(struct checker *c, struct pos pos,
                           struct type *element)
{
    if (sema_has_no_value(element)) {
        sema_error_at(c, pos, "`[]%s` holds no complete values, use `[]*%s`",
                      sema_tn(element), sema_tn(element));
        return sema_builtin(c, TYPE_ERROR);
    }
    return sema_is_error(element) ? element
                                  : types_slice(c->types, element);
}

static struct type *resolve_type_inner(struct checker *c, struct type_expr *t)
{
    struct type *element;
    size_t i;

    switch (t->kind) {
    case TYPEX_BUILTIN:
        /* `lang.int` needs `lang` to be the module, as `lang.Error` does. */
        if (t->module.length > 0) {
            if (module_of(c, &t->module, t->pos) == NULL) {
                return sema_builtin(c, TYPE_ERROR);
            }
            t->module.length = 0;
        }
        return types_named(c->types, t->builtin);
    /* `?T` of any type. Before a pointer or a function type it is the
       `?*T` or `?fn(...)` that holds `none` as zero, and before a type
       that may already be `none` it is a `?T` of its own. */
    case TYPEX_OPTIONAL:
        element = sema_resolve_type(c, t->element);
        return sema_refuse_class_part(c, t->pos, "a `?T`", element)
                   ? sema_builtin(c, TYPE_ERROR)
                   : types_with_none(c->types, element);
    case TYPEX_NAMED:
        return resolve_named(c, t);
    case TYPEX_POINTER:
        element = sema_resolve_pointee(c, t->element);
        return sema_is_error(element)
                   ? element
                   : types_pointer_of(c->types, element, t->nullable);
    case TYPEX_SLICE:
        return sema_slice_of(c, t->pos, sema_resolve_type(c, t->element));
    case TYPEX_ARRAY:
        element = sema_resolve_type(c, t->element);
        if (sema_refuse_root(c, t->pos, element)) {
            return sema_builtin(c, TYPE_ERROR);
        }
        if (sema_has_no_value(element)) {
            sema_error_at(c, t->pos, "`%s` is abstract and has no complete "
                          "value", sema_tn(element));
            return sema_builtin(c, TYPE_ERROR);
        }
        return sema_array_of(c, t->length, element);
    case TYPEX_FN:
        return resolve_fn_type(c, t);
    case TYPEX_TUPLE: {
        struct type **elements =
            types_alloc_array(c->arena, t->param_count, sizeof *elements);
        for (i = 0; i < t->param_count; i++) {
            elements[i] = sema_resolve_type(c, t->params[i]);
            if (sema_is_error(elements[i])) {
                return elements[i];
            }
            if (sema_refuse_class_part(c, t->params[i]->pos, "a tuple",
                                       elements[i])) {
                return sema_builtin(c, TYPE_ERROR);
            }
        }
        return types_tuple(c->types, elements, t->param_count);
    }
    }
    return sema_builtin(c, TYPE_ERROR);
}

/* DESIGN: a parameter of function type is two words, the code and a
   context, by `F-5` of docs/v2-spec.md, since `F-7` keeps the context in
   the call. A parameter of an `extern fn` or an `export fn` is the one C
   function pointer, by `F-11`, as a field and a module variable are. */
struct type *sema_param_form(struct checker *c, struct type *t,
                             struct pos pos)
{
    bool fn = t->kind == TYPE_FN;

    if (sema_is_error(t)) {
        return t;
    }
    if (sema_refuse_class_value(c, pos, t)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!fn) {
        return t;
    }
    return types_fn_form(c->types, t, !c->ctx.plain_fns);
}

bool sema_refuse_deep(struct checker *c, struct pos pos,
                      const struct name *generic)
{
    if (!c->types->deep || c->ctx.quiet > 0) {
        return false;
    }
    c->types->deep = false;
    /* A chain of copies that doubles a name has the message on the name. */
    if (c->copy_refused || c->deep_refused ||
        (generic != NULL && c->copy_name_refused)) {
        return true;
    }
    c->deep_refused = true;
    if (generic != NULL) {
        sema_error_at(c, pos, "a copy of `%.*s` nests deeper than %d levels",
                      (int)generic->length, generic->text, TYPES_NEST_MAX);
    } else {
        sema_error_at(c, pos, "the type nests deeper than %d levels",
                      TYPES_NEST_MAX);
    }
    return true;
}

/* Resolve t and record the result in the node for later stages. */
struct type *sema_resolve_type(struct checker *c, struct type_expr *t)
{
    sema_resolve_pointee(c, t);
    /* DESIGN: an interface holds functions alone, by `C-13` of
       docs/v2-spec.md, so no value has it, and a type names it behind a
       pointer. */
    if (sema_refuse_interface_value(c, t->pos, t->type)) {
        t->type = sema_builtin(c, TYPE_ERROR);
    }
    return t->type;
}

bool sema_refuse_interface_value(struct checker *c, struct pos pos,
                                 const struct type *t)
{
    if (t->kind != TYPE_INTERFACE) {
        return false;
    }
    sema_error_at(c, pos, "`%s` is an interface and no value has it, "
                  "write `*%s`", sema_tn(t), sema_tn(t));
    return true;
}

void sema_note_type(struct checker *c, struct type *t)
{
    if (sema_is_error(t) || !ptr_set_add(&c->used, t)) {
        return;
    }
    c->used_types = alloc_grow(c->used_types, &c->used_type_capacity,
                               c->used_type_count, sizeof *c->used_types);
    c->used_types[c->used_type_count++] = t;
}

void sema_note_value(struct checker *c, const struct symbol *sym,
                     size_t param)
{
    const void *key = sym->kind == SYMBOL_CONST
                          ? (const void *)sym
                          : (const void *)&sym->defaults[param];
    struct used_value *v;

    if (sym->home == NULL || !ptr_set_add(&c->used, key)) {
        return;
    }
    c->used_values = alloc_grow(c->used_values, &c->used_value_capacity,
                                c->used_value_count, sizeof *c->used_values);
    v = &c->used_values[c->used_value_count++];
    v->symbol = sym;
    v->param = param;
}

struct type *sema_resolve_pointee(struct checker *c, struct type_expr *t)
{
    t->type = resolve_type_inner(c, t);
    /* W-1 and W-2: a `Format` is lent for one call, so no field, result,
       local or type argument holds one. */
    if (types_is_format(t->type) && !t->of_param) {
        sema_error_at(c, t->pos, "a `" LANG_FORMAT "` is the type of a "
                      "parameter alone");
        t->type = sema_builtin(c, TYPE_ERROR);
    }
    if (sema_refuse_deep(c, t->pos, NULL)) {
        t->type = sema_builtin(c, TYPE_ERROR);
    }
    sema_note_type(c, t->type);
    return t->type;
}

/* The struct or class name of the standard module module, from its
   library file. With own set, the module being checked may be that
   module and declare name itself, as `anti.lang` declares its error
   class. NULL when neither declares a struct or class of that name. */
struct symbol *sema_std_item(struct checker *c, const struct name *module,
                             const struct name *name, bool own)
{
    const struct interface *lib = sema_find_library(c, module);
    struct symbol *sym = lib != NULL ? sema_library_item(lib, name) : NULL;

    if (sym != NULL && types_same_name(module, &lang_module)) {
        c->module->uses_lang = true;
    }
    if (sym == NULL && own && types_same_name(&c->module_name, module)) {
        sym = sema_lookup(c, name);
    }
    return sym != NULL && sym->kind == SYMBOL_STRUCT && sym->type != NULL
               ? sym
               : NULL;
}

/* DESIGN: `may fail` gives a function the convention a program used to
   write by hand: `?*lang.Error` as the result and an out pointer for
   what it computes. The class is an ordinary one of `anti.lang`, whose
   names every module sees without an import. */
struct type *sema_error_class(struct checker *c, struct pos pos)
{
    static const struct name class_name = {LANG_ERROR, sizeof LANG_ERROR - 1};
    struct symbol *sym = sema_std_item(c, &lang_module, &class_name, true);

    if (sym == NULL || sym->type->kind != TYPE_CLASS) {
        sema_error_at(c, pos, "`may fail` gives `?*" LANG_MODULE "." LANG_ERROR
                      "`, and no search root holds `" LANG_MODULE "`");
        return NULL;
    }
    return sym->type;
}

/* The struct `anti.lang.SourceLocation`, which `here` gives, or NULL
   after an error at pos. */
struct type *sema_location_type(struct checker *c)
{
    static const struct name type_name = {
        LANG_SOURCE_LOCATION, sizeof LANG_SOURCE_LOCATION - 1};
    struct symbol *sym = sema_std_item(c, &lang_module, &type_name, true);

    return sym != NULL && sym->type->kind == TYPE_STRUCT ? sym->type : NULL;
}

/* The type of a function item, fn(params) -> result. A function of a
   struct body that takes self has a first parameter of type *T. */
static struct type *function_type_of(struct checker *c, struct item *it);

/* The type of it, which a `worker fn` marks as one, by `F-5`. A worker
   that may fail keeps the plain form and is refused by
   sema_check_worker. */
static struct type *marked_type_of(struct checker *c, struct item *it)
{
    struct type *t = function_type_of(c, it);

    return it->worker && !it->may_fail ? types_fn_worker(c->types, t, true)
                                       : t;
}

/* Give the symbol of it the `keep` marks its declaration writes. The mark
   of a parameter of function type stands in the type alone. */
static void record_keeps(struct checker *c, const struct item *it)
{
    size_t extra = it->has_self ? 1 : 0;
    size_t count = it->param_count + extra;
    bool *keeps = NULL;
    size_t i;

    for (i = 0; i < count; i++) {
        const struct param *p = i < extra ? NULL : &it->params[i - extra];
        bool keep = p == NULL ? it->keep_self
                              : p->keep;
        if (!keep) {
            continue;
        }
        if (keeps == NULL) {
            keeps = types_alloc_array(c->arena, count, sizeof *keeps);
        }
        keeps[i] = true;
    }
    if (it->symbol != NULL) {
        it->symbol->keeps = keeps;
        it->symbol->keep_count = keeps != NULL ? count : 0;
    }
}

/* DESIGN: the types of a signature name the type parameters of the
   function, so the function is the signature being resolved while its
   types are. */
struct type *sema_function_type(struct checker *c, struct item *it)
{
    struct context next = c->ctx;
    struct context saved;
    struct type *t;

    next.signature = it;
    sema_enter(c, &next, &saved);
    t = marked_type_of(c, it);
    sema_leave(c, &saved);
    record_keeps(c, it);
    sema_refuse_deep(c, it->name_pos, NULL);
    return t;
}

static struct type *function_type_of(struct checker *c, struct item *it)
{
    size_t extra = it->has_self ? 1 : 0;
    size_t out = it->may_fail && it->result != NULL ? 1 : 0;
    struct type **params = types_alloc_array(
        c->arena, it->param_count + extra + out + 1, sizeof *params);
    struct type *result = sema_builtin(c, TYPE_VOID);
    struct context next;
    struct context saved;
    /* DESIGN: a class value in a hook whose signature `C-20` of
       docs/v2-spec.md gives in full is refused by the check of the hook,
       which names the right one. */
    bool signs = it->is_operator && sema_operator_signs(&it->name);
    /* Each parameter and the result is a type of its own, so every wrong one
       has its message, as every field of a struct has. One unknown name has
       one message in the signature. */
    bool ok = true;
    size_t i;

    if (it->has_self) {
        const struct item *owner = it->owner;
        if (owner == NULL || owner->symbol == NULL ||
            owner->symbol->type == NULL) {
            return sema_builtin(c, TYPE_ERROR);
        }
        params[0] = types_pointer(c->types, owner->symbol->type);
    }
    next = c->ctx;
    next.plain_fns = it->kind == ITEM_EXTERN_FN || it->exported;
    for (i = 0; i < it->param_count; i++) {
        sema_enter(c, &next, &saved);
        it->params[i].type->of_param = it->kind != ITEM_EXTERN_FN;
        params[i + extra] = sema_resolve_type(c, it->params[i].type);
        if (!signs || sema_class_of_value(params[i + extra]) == NULL) {
            params[i + extra] = sema_param_form(c, params[i + extra],
                                                it->params[i].pos);
        }
        sema_leave(c, &saved);
        ok = ok && !sema_is_error(params[i + extra]);
    }
    if (it->result != NULL) {
        sema_enter(c, &next, &saved);
        result = sema_resolve_type(c, it->result);
        sema_leave(c, &saved);
    }
    if (it->result != NULL && sema_is_error(result)) {
        return result;
    }
    if (it->result != NULL && signs && sema_class_of_value(result) != NULL &&
        it->owner->kind == ITEM_CLASS &&
        !sema_name_is(&it->name, LANG_HOOK_EQ) &&
        !sema_name_is(&it->name, LANG_HOOK_LT) &&
        !sema_name_is(&it->name, LANG_HOOK_HASH)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (it->result != NULL && !signs &&
        sema_refuse_class_value(c, it->result->pos, result)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!ok) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: `construct` and `destruct` keep the forms the object model
       gives them. A `construct` that can fail is written `may fail` and
       names no result, by `C-11` of docs/v2-spec.md, so `-> ?*Error`
       written by hand is refused. `destruct` has no error channel at
       all. */
    if (it->has_self && sema_name_is(&it->name, "construct") &&
        it->result != NULL) {
        sema_error_at(c, it->result->pos,
                      "`construct` returns nothing, and one "
                      "that can fail is written `may fail`");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (it->never && it->may_fail) {
        sema_error_at(c, it->may_fail_pos,
                      "a function that returns `never` cannot fail");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (it->never) {
        return types_fn_never(c->types,
                              types_fn(c->types, params,
                                       it->param_count + extra, result));
    }
    if (it->may_fail) {
        struct type *error;
        if (it->has_self && sema_name_is(&it->name, "destruct")) {
            sema_error_at(c, it->may_fail_pos, "`destruct` cannot fail");
            return sema_builtin(c, TYPE_ERROR);
        }
        error = sema_error_class(c, it->may_fail_pos);
        if (error == NULL) {
            return sema_builtin(c, TYPE_ERROR);
        }
        if (out == 1) {
            params[it->param_count + extra] = types_pointer(c->types, result);
        }
        return types_fn_failing(c->types, params,
                                it->param_count + extra + out,
                                types_pointer_nullable(c->types, error),
                                out == 1);
    }
    return types_fn(c->types, params, it->param_count + extra, result);
}

static void check_free_functions(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol == NULL || it->kind != ITEM_FN) {
            continue;
        }
        sema_check_function(c, it);
        if (sema_name_is(&it->name, "main") &&
            !sema_is_error(it->symbol->type)) {
            sema_check_main(c, it);
        }
        if (it->in_tests && !sema_is_error(it->symbol->type)) {
            sema_check_test_fn(c, it);
        }
    }
}

/* A function of a body is checked like a free function, with `self`
   declared as a parameter of type *T. */
static void check_member_functions(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;
    size_t j;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        for (j = 0; j < it->member_count; j++) {
            struct item *m = it->members[j];
            if (m->symbol == NULL || m->kind != ITEM_FN || m->body == NULL) {
                continue;
            }
            sema_check_function(c, m);
        }
    }
}

/* The checks of what crosses to C: every exported item, every
   `extern fn` and `link framework`. */
static void check_boundary(struct checker *c)
{
    struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        if (module->items[i]->symbol == NULL) {
            continue;
        }
        sema_check_generic_item(c, module->items[i]);
        if (module->items[i]->type_param_count > 0) {
            continue;
        }
        if (module->items[i]->exported) {
            sema_check_export(c, module->items[i]);
        }
        if (module->items[i]->kind == ITEM_EXTERN_FN) {
            sema_check_extern_fn(c, module->items[i]);
        }
    }
    sema_check_c_names(c);
    sema_check_frameworks(c, module->frameworks, module->framework_count);
}

/* The symbols of `anti.lang`, which no import declares, and of its `Object`,
   which its library file lacks. They stay NULL in the module itself and where
   no search root holds the library file. */
static void open_lang(struct checker *c)
{
    static const struct name short_name = {"lang", 4};
    const struct interface *lib = sema_find_library(c, &lang_module);

    if (lib == NULL || types_same_name(&c->module_name, &lang_module)) {
        return;
    }
    c->lang = arena_alloc(c->arena, sizeof *c->lang);
    c->lang->kind = SYMBOL_MODULE;
    c->lang->name = short_name;
    c->lang->home = lib;
    c->object = arena_alloc(c->arena, sizeof *c->object);
    c->object->kind = SYMBOL_STRUCT;
    c->object->type = types_object(c->types);
    c->object->name = c->object->type->name;
    c->object->home = lib;
}

/* DESIGN: sema_check runs its passes in order. Each walks
   `module->items` once, and a later pass reads what an earlier one
   declared. */
bool sema_check(struct module *module, const struct sema_inputs *in)
{
    struct checker c;
    struct context top;
    struct context outside;
    struct sema_leak **leaks;
    size_t i;

    memset(&c, 0, sizeof c);
    c.types = in->types;
    c.arena = in->arena;
    c.diags = in->diags;
    c.module = module;
    module_spelled = module->spelled;
    c.module_name.text = in->module_name;
    c.module_name.length = strlen(in->module_name);
    c.libraries = in->libraries;
    c.library_count = in->library_count;
    c.header = in->header;
    top = sema_declaration_context(&c, NULL);
    sema_enter(&c, &top, &outside);
    c.ok = true;
    /* The reader of a library file refused the types of one it cannot
       hold. */
    c.types->deep = false;
    open_lang(&c);
    for (i = 0; i < module->import_count; i++) {
        sema_declare_import(&c, &module->imports[i]);
    }
    sema_declare_items(&c);
    /* `Object.to_text` takes the interface `Sink`, which `anti.lang` declares
       as an item of its own. */
    sema_declare_root(&c);
    for (i = 0; i < module->import_count; i++) {
        sema_declare_direct_names(&c, &module->imports[i]);
    }
    sema_declare_generics(&c);
    sema_resolve_generics(&c);
    sema_resolve_bases(&c);
    sema_resolve_implements(&c);
    /* DESIGN: the value of an enum may name a constant of a class body,
       by its bare name inside the class and as `Table.ROWS` outside it.
       The symbols of those constants come first, so the value folds,
       by T204 and T205 of docs/audit/tests-findings.md. */
    sema_declare_body_constants(&c);
    sema_open_fields(&c);
    sema_declare_enums(&c);
    sema_declare_all_fields(&c);
    sema_declare_function_types(&c);
    sema_declare_all_members(&c);
    sema_check_signatures(&c);
    sema_run_pending(&c);
    check_free_functions(&c);
    sema_check_classes(&c);
    check_member_functions(&c);
    leaks = alloc_zeroed(c.late_count + 1, sizeof *leaks);
    sema_find_facts(&c, c.late, c.late_count, leaks);
    c.late_done = true;
    for (i = 0; i < c.late_count; i++) {
        sema_check_escapes(&c, c.late[i], leaks[i], c.diags->count);
    }
    free(leaks);
    free(c.late);
    sema_find_uses(&c);
    sema_run_placing(&c);
    check_boundary(&c);
    if (c.ok && module->compile_copies) {
        sema_compile_copies(&c);
    }
    sema_leave(&c, &outside);
    /* The module scope never narrows, and its list is freed beside the
       entries all the same, as sema_leave_scope frees every other one. */
    free(c.module_scope.entries);
    free(c.module_scope.narrowed);
    module->used_type_count = c.used_type_count;
    module->used_types = arena_alloc(
        c.arena, (c.used_type_count + 1) * sizeof *module->used_types);
    for (i = 0; i < c.used_type_count; i++) {
        module->used_types[i] = c.used_types[i];
    }
    module->used_value_count = c.used_value_count;
    module->used_values = arena_alloc(
        c.arena, (c.used_value_count + 1) * sizeof *module->used_values);
    for (i = 0; i < c.used_value_count; i++) {
        module->used_values[i] = c.used_values[i];
    }
    free(c.used_values);
    free(c.used_types);
    free(c.unknown);
    ptr_set_free(&c.used);
    ptr_set_free(&c.enums_started);
    ptr_set_free(&c.enums_declared);
    ptr_set_free(&c.fields_started);
    ptr_set_free(&c.fields_declared);
    return c.ok;
}
