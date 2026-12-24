/* The checks of what crosses to C and the interface of a checked
   module. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "header.h"
#include "rt_abi.h"
#include "sema_checker.h"

/* A copy of the length bytes at text with a NUL after them, in the
   memory pool of the first parameter, which frees it. */
static const char *keep_name(struct arena *arena, const char *text,
                             size_t length)
{
    char *copy = arena_alloc(arena, length + 1);

    memcpy(copy, text, length);
    return copy;
}

/* DESIGN: `anti.lang.Error` crosses to C as `struct anti_Error *`, the
   type the object model gives the generated helpers. The header declares
   the tag itself and C never reads the layout, so an export signature
   names the class behind a pointer although no class crosses to C. A
   class below it has no C name and stays out. */
/* Whether a value of type t has a C representation. That is a scalar
   other than char, a pointer to such a type, an exported struct or union,
   or a function pointer of such types. A struct field may also be a
   fixed-size array of such a type. A tuple has no C form, by `P-10` of
   docs/v2-spec.md, whatever it holds. Sets *hidden to a struct that is
   not exported. */
static bool c_representable(const struct type *t, bool field,
                            const struct type **hidden)
{
    size_t i;

    switch (t->kind) {
    case TYPE_CHAR:
    case TYPE_STR:
    case TYPE_SLICE:
    case TYPE_NONE:
    case TYPE_TUPLE:
        return false;
    case TYPE_ARRAY:
        return field && t->length_of == NULL &&
               c_representable(t->element, true, hidden);
    case TYPE_POINTER:
        return types_is_lang_error(t->element) ||
               c_representable(t->element, false, hidden);
    case TYPE_FN:
        for (i = 0; i < t->param_count; i++) {
            if (!c_representable(t->params[i], false, hidden)) {
                return false;
            }
        }
        return t->result->kind == TYPE_VOID ||
               c_representable(t->result, false, hidden);
    case TYPE_STRUCT:
    case TYPE_CLASS:
        if (t->item_exported) {
            return true;
        }
        *hidden = t;
        return false;
    /* A `?T` crosses as the struct of the value and a `bool` that the
       header writes for it, by `T-12`, so it crosses when its value does. */
    case TYPE_OPTIONAL:
        return c_representable(t->element, true, hidden);
    /* An enum is its underlying integer, and the header writes the values
       of an exported one as an enum of the same name. */
    case TYPE_ENUM:
        if (!t->item_exported) {
            *hidden = t;
        }
        return t->item_exported;
    /* C has no table of an interface, by `P-10` of docs/v2-spec.md. */
    case TYPE_INTERFACE:
        return false;
    default:
        return true;
    }
}

/* Report a type in an export signature or struct that C cannot represent.
   what names the place, as `the parameter `s` of export fn `f``. */
static void check_c_type(struct checker *c, struct pos pos, const char *what,
                         const struct type *t, bool field)
{
    const struct type *hidden = NULL;

    if (sema_is_error(t) || c_representable(t, field, &hidden)) {
        return;
    }
    if (hidden != NULL) {
        sema_error_at(c, pos, "%s has type `%s`, and `%s` is not exported",
                      what,
                      sema_tn(t), sema_tn(hidden));
    } else {
        sema_error_at(c, pos, "%s has type `%s`, which C cannot represent",
                      what,
                      sema_tn(t));
    }
}

/* The structs around the type that a walk of a signature is at. A struct
   holds itself by value in the signature of a callback among its fields,
   as `struct Node { visit: fn(Node) }`, and the walk ends there. */
struct within {
    const struct type *t;
    const struct within *outer;
};

static bool is_within(const struct type *t, const struct within *w)
{
    for (; w != NULL; w = w->outer) {
        if (t->kind == TYPE_STRUCT && w->t == t) {
            return true;
        }
    }
    return false;
}

/* DESIGN: C has no type that says a pointer is never `none`, so a
   pointer that comes from C may be `none` whatever the declaration says.
   Every pointer of an `extern fn` and of the C callbacks in its
   signature is therefore `?*T`, and the program checks it where it uses
   it. An export item goes the other way: its pointers are the ones this
   program holds, so a `*T` there is honest, and the header marks it as
   non-null in a comment. */
static bool has_plain_pointer(const struct type *t,
                              const struct within *w)
{
    const struct within here = {t, w};
    size_t i;

    if (t == NULL || is_within(t, w)) {
        return false;
    }
    switch (t->kind) {
    case TYPE_POINTER:
        return !t->nullable || (t->element->kind != TYPE_STRUCT &&
                                has_plain_pointer(t->element, w));
    case TYPE_ARRAY:
    case TYPE_SLICE:
        return has_plain_pointer(t->element, w);
    case TYPE_FN:
        for (i = 0; i < t->param_count; i++) {
            if (has_plain_pointer(t->params[i], w)) {
                return true;
            }
        }
        return has_plain_pointer(t->result, w);
    case TYPE_STRUCT:
        /* A struct or a union by value takes its fields along. A pointer
           to one names it alone, so the case above it never comes here. */
        for (i = 0; i < t->field_count; i++) {
            if (has_plain_pointer(t->fields[i].type, &here)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

/* Report a `*T` where the C boundary takes `?*T`. what names the place. */
static void check_c_nullable(struct checker *c, struct pos pos,
                             const char *what, const struct type *t)
{
    if (!sema_is_error(t) && has_plain_pointer(t, NULL)) {
        sema_error_at(c, pos, "every pointer %s is `?*T`", what);
    }
}

/* The first part of t that C has no type for, t itself or a type its
   pointers, arrays, callbacks and fields reach, or NULL. A pointer to a
   struct names the struct alone, whose fields C never reads. held says
   that t is a field or stands behind a pointer, where C has an array. */
static const struct type *no_c_type(const struct type *t, bool held,
                                    const struct within *w)
{
    const struct within here = {t, w};
    const struct type *found = NULL;
    size_t i;

    if (t == NULL || is_within(t, w)) {
        return NULL;
    }
    switch (t->kind) {
    case TYPE_CHAR:
    case TYPE_STR:
    case TYPE_SLICE:
    case TYPE_TUPLE:
    case TYPE_OPTIONAL:
        return t;
    case TYPE_POINTER:
        if (types_is_interface_pointer(t)) {
            return t;
        }
        return t->element->kind == TYPE_STRUCT
                   ? NULL
                   : no_c_type(t->element, true, w);
    case TYPE_STRUCT:
        for (i = 0; found == NULL && i < t->field_count; i++) {
            found = no_c_type(t->fields[i].type, true, &here);
        }
        return found;
    case TYPE_ARRAY:
        return held ? no_c_type(t->element, true, w) : t;
    case TYPE_FN:
        for (i = 0; found == NULL && i < t->param_count; i++) {
            found = no_c_type(t->params[i], false, w);
        }
        return found != NULL ? found : no_c_type(t->result, false, w);
    default:
        return NULL;
    }
}

/* DESIGN: an `extern fn` takes C types alone, by `P-8` of
   docs/v2-spec.md. A `char`, a `str`, a slice, a tuple, a `?T`, an array
   by value and a pointer to an interface, two words of which C knows
   neither, are refused in its signature, in the callbacks and pointers
   there and in the fields of a struct or union by value. A `str` names
   `?*byte`, what C takes for a text. A function of the runtime is the
   one exception, since its C side takes the layout antic gives each of
   those types. Reports the type at pos and gives true, or gives false
   when t is a C type. what names the place, gives is set for a
   result. */
static bool check_extern_type(struct checker *c, struct pos pos,
                              const char *what, const struct type *t,
                              bool gives)
{
    const struct type *part = no_c_type(t, false, NULL);
    const char *verb = part == t ? "is" : "holds";

    if (part == NULL) {
        return false;
    }
    if (part->kind == TYPE_STR) {
        sema_error_at(c, pos, "%s %s a `str`, and C %s `?*byte`", what,
                      verb, gives ? "gives" : "takes");
    } else {
        sema_error_at(c, pos, "%s %s a `%s`, which C cannot represent", what,
                      verb, sema_tn(part));
    }
    return true;
}

/* Whether t, or a type its pointers, arrays and callbacks reach, is a
   function type with `may fail`. */
static bool has_failing_fn(const struct type *t)
{
    size_t i;

    if (t == NULL) {
        return false;
    }
    switch (t->kind) {
    case TYPE_POINTER:
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return has_failing_fn(t->element);
    case TYPE_FN:
        for (i = 0; !t->may_fail && i < t->param_count; i++) {
            if (has_failing_fn(t->params[i])) {
                return true;
            }
        }
        return t->may_fail || has_failing_fn(t->result);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (has_failing_fn(t->params[i])) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

/* Refuse at pos the type t of an `extern fn` or an `export fn` when it is a
   function type with `may fail`, by `F-11` of docs/v2-spec.md. what names
   the place. */
static bool refuse_failing_fn(struct checker *c, struct pos pos,
                              const char *what, const struct type *t)
{
    if (!has_failing_fn(t)) {
        return false;
    }
    sema_error_at(c, pos, "%s holds a function type with `may fail`, and a C "
                  "function pointer cannot fail", what);
    return true;
}

/* Every type and every pointer of an `extern fn` signature, the C
   callbacks in it included. */
void sema_check_extern_fn(struct checker *c, struct item *it)
{
    static const char runtime[] = RUNTIME_PREFIX;
    const struct type *t = it->symbol->type;
    bool of_runtime = it->name.length >= sizeof runtime - 1 &&
                      memcmp(it->name.text, runtime, sizeof runtime - 1) == 0;
    char what[160];
    char place[160];
    size_t i;

    if (t == NULL || t->kind != TYPE_FN) {
        return;
    }
    for (i = 0; i < it->param_count && i < t->param_count; i++) {
        const struct param *p = &it->params[i];
        if (sema_is_error(t->params[i])) {
            continue;
        }
        text_format(place, sizeof place,
                    "the parameter `%.*s` of `extern fn %.*s`",
                    (int)p->name.length, p->name.text, (int)it->name.length,
                    it->name.text);
        if (refuse_failing_fn(c, p->pos, place, t->params[i]) ||
            (!of_runtime &&
             check_extern_type(c, p->pos, place, t->params[i], false))) {
            continue;
        }
        text_format(what, sizeof what, "of %s", place);
        check_c_nullable(c, p->pos, what, t->params[i]);
    }
    if (it->result != NULL && t->result->kind != TYPE_VOID) {
        text_format(place, sizeof place, "the result of `extern fn %.*s`",
                    (int)it->name.length, it->name.text);
        if (refuse_failing_fn(c, it->result->pos, place, t->result) ||
            (!of_runtime &&
             check_extern_type(c, it->result->pos, place, t->result, true))) {
            return;
        }
        text_format(what, sizeof what, "of %s", place);
        check_c_nullable(c, it->result->pos, what, t->result);
    }
}

/* Whether name is one of the count texts of names. */
static bool name_among(const struct name *name, const char *const *names,
                       size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        if (sema_name_is(name, names[i])) {
            return true;
        }
    }
    return false;
}

/* Whether <stdint.h> defines name: a type of a fixed, least or fast
   width, its limits, its width and its constant macro, and the types and
   limits of pointers, of the largest integers and of the other types of
   the header. */
static bool stdint_defines(const struct name *name)
{
    static const char *const fixed[] = {
        "intptr_t", "uintptr_t", "intmax_t", "uintmax_t", "INTPTR_MIN",
        "INTPTR_MAX", "INTPTR_WIDTH", "UINTPTR_MAX", "UINTPTR_WIDTH",
        "INTMAX_MIN", "INTMAX_MAX", "INTMAX_WIDTH", "UINTMAX_MAX",
        "UINTMAX_WIDTH", "INTMAX_C", "UINTMAX_C", "PTRDIFF_MIN",
        "PTRDIFF_MAX", "PTRDIFF_WIDTH", "SIG_ATOMIC_MIN", "SIG_ATOMIC_MAX",
        "SIG_ATOMIC_WIDTH", "SIZE_MAX", "SIZE_WIDTH", "WCHAR_MIN",
        "WCHAR_MAX", "WCHAR_WIDTH", "WINT_MIN", "WINT_MAX", "WINT_WIDTH"};
    static const char *const kinds[] = {"", "_least", "_fast"};
    static const char *const macro_kinds[] = {"", "_LEAST", "_FAST"};
    static const int widths[] = {8, 16, 32, 64};
    char made[5][32];
    size_t k;
    size_t w;
    size_t m;

    if (name_among(name, fixed, sizeof fixed / sizeof *fixed)) {
        return true;
    }
    for (k = 0; k < sizeof kinds / sizeof *kinds; k++) {
        for (w = 0; w < sizeof widths / sizeof *widths; w++) {
            const char *const each[] = {made[0], made[1], made[2], made[3],
                                        made[4]};
            text_format(made[0], sizeof made[0], "int%s%d_t", kinds[k],
                        widths[w]);
            text_format(made[1], sizeof made[1], "uint%s%d_t", kinds[k],
                        widths[w]);
            text_format(made[2], sizeof made[2], "INT%s%d_MIN",
                        macro_kinds[k], widths[w]);
            text_format(made[3], sizeof made[3], "INT%s%d_MAX",
                        macro_kinds[k], widths[w]);
            text_format(made[4], sizeof made[4], "UINT%s%d_MAX",
                        macro_kinds[k], widths[w]);
            if (name_among(name, each, 5)) {
                return true;
            }
            text_format(made[0], sizeof made[0], "INT%s%d_WIDTH",
                        macro_kinds[k], widths[w]);
            text_format(made[1], sizeof made[1], "UINT%s%d_WIDTH",
                        macro_kinds[k], widths[w]);
            m = 2;
            if (k == 0) {
                text_format(made[2], sizeof made[2], "INT%d_C", widths[w]);
                text_format(made[3], sizeof made[3], "UINT%d_C", widths[w]);
                m = 4;
            }
            if (name_among(name, each, m)) {
                return true;
            }
        }
    }
    return false;
}

/* The header of the C standard library that defines name, of the three
   that the header of a library includes, or NULL. */
static const char *c_library_header(const struct name *name)
{
    static const char *const stdbool[] = {"bool", "true", "false",
                                          "__bool_true_false_are_defined"};
    static const char *const stddef[] = {
        "NULL", "offsetof", "ptrdiff_t", "size_t", "max_align_t", "wchar_t",
        "nullptr_t", "unreachable"};

    if (name_among(name, stdbool, sizeof stdbool / sizeof *stdbool)) {
        return "<stdbool.h>";
    }
    if (name_among(name, stddef, sizeof stddef / sizeof *stddef)) {
        return "<stddef.h>";
    }
    return stdint_defines(name) ? "<stdint.h>" : NULL;
}

/* What an export item whose C name is a tag or a macro is called in a
   message, as `struct`, `union`, `enum` or `const`, or NULL for any other
   export symbol. */
static const char *c_name_kind(const struct symbol *sym)
{
    if (sym->kind == SYMBOL_CONST) {
        return "const";
    }
    if (sym->kind != SYMBOL_STRUCT || sym->type == NULL) {
        return NULL;
    }
    switch (sym->type->kind) {
    case TYPE_STRUCT:
        return sym->type->is_union ? "union" : "struct";
    case TYPE_ENUM:
        return "enum";
    default:
        return NULL;
    }
}

/* The result that a declaration of the function type t writes, or NULL
   for none. A `may fail` function returns `?*Error` and gives what it
   computed through its out pointer, its last parameter, so C reads the
   result there, T402 of docs/audit/tests-findings.md. */
static const struct type *written_result(const struct type *t)
{
    if (t->has_out) {
        return t->params[t->param_count - 1]->element;
    }
    return t->may_fail || t->result->kind == TYPE_VOID ? NULL : t->result;
}

/* DESIGN: an exported type writes the prototype of each public
   function of its body into the C header, so every such signature
   follows the export rule. A function of an exported struct or enum
   crosses as `<Type>_<fn>`. */
static void check_member_signatures(struct checker *c, const struct item *it)
{
    char what[160];
    const struct type *gives;
    size_t i;
    size_t j;

    for (i = 0; i < it->member_count; i++) {
        const struct item *m = it->members[i];
        const struct type *ft = m->symbol != NULL ? m->symbol->type : NULL;
        if (m->kind != ITEM_FN || m->is_operator || !m->pub || ft == NULL ||
            ft->kind != TYPE_FN) {
            continue;
        }
        /* The out pointer of the `may fail` form carries the result,
           which the refusal names as the result, T403 of
           docs/audit/tests-findings.md. */
        for (j = m->has_self ? 1 : 0;
             j < ft->param_count - (ft->has_out ? 1 : 0); j++) {
            text_format(what, sizeof what, "the parameter %zu of `%.*s.%.*s`",
                        j, (int)it->name.length, it->name.text,
                        (int)m->name.length, m->name.text);
            if (!refuse_failing_fn(c, m->name_pos, what, ft->params[j])) {
                check_c_type(c, m->name_pos, what, ft->params[j], false);
            }
        }
        gives = written_result(ft);
        if (gives != NULL) {
            text_format(what, sizeof what, "the result of `%.*s.%.*s`",
                        (int)it->name.length, it->name.text,
                        (int)m->name.length, m->name.text);
            if (!refuse_failing_fn(c, m->name_pos, what, gives)) {
                check_c_type(c, m->name_pos, what, gives, false);
            }
        }
    }
}

/* Append what the source calls the name n of the header, as
   export struct `Point` or `Point.sum`. */
static void name_in_source(struct text *out, const struct header_name *n)
{
    const char *kind = c_name_kind(n->sym);

    if (n->form == HEADER_ITEM) {
        text_appendf(out, "export %s `%.*s`", kind != NULL ? kind : "fn",
                     (int)n->name->length, n->name->text);
    } else {
        text_appendf(out, "`%.*s.%.*s`", (int)n->owner->length,
                     n->owner->text, (int)n->name->length, n->name->text);
    }
}

/* Whether C gives the joined name n another meaning, so no function has
   it: a header of the generated header defines it, it is a keyword, or the
   header has a macro of that name. Reports n if so. A value of an enum is
   refused for the first alone, since the header writes its keywords and
   macros with a `_`. */
static bool refuse_joined(struct checker *c, const struct header_name *n)
{
    struct text source = {0};
    struct name joined;
    const char *header;
    const char *what = NULL;

    joined.text = text_cstr(&n->c);
    joined.length = n->c.length;
    header = c_library_header(&joined);
    name_in_source(&source, n);
    if (header != NULL) {
        sema_error_at(c, n->pos, "%s is `%s` in C, which `%s` defines",
                      text_cstr(&source), joined.text, header);
    } else if (n->form == HEADER_BODY_FN && header_is_keyword(&joined)) {
        what = "a keyword of C or C++";
    } else if (n->form == HEADER_BODY_FN && header_is_macro(&joined)) {
        what = "a macro of the C header";
    } else if (n->form == HEADER_BODY_FN && header_is_antic_name(&joined)) {
        what = "a name that antic defines";
    }
    if (what != NULL) {
        sema_error_at(c, n->pos, "%s is `%s` in C, %s", text_cstr(&source),
                      joined.text, what);
    }
    text_free(&source);
    return header != NULL || what != NULL;
}

/* Whether the header renames the item n, as `signed` to `signed_`. */
static bool is_renamed(const struct header_name *n)
{
    return n->form == HEADER_ITEM && n->c.length != n->name->length;
}

/* Whether a and b are one name of C, which a header does not compile with
   or reads as another thing than its item.

   DESIGN: the tag of an enum shares no name with a function, a value or
   an array, so C takes `enum Thing` beside `Thing()`, and an export item
   may have the name of an enum of a library. A function of a body stays
   refused beside a tag of its name. */
static bool one_c_name(const struct header_name *a,
                       const struct header_name *b)
{
    if (a->c.length != b->c.length ||
        memcmp(a->c.data, b->c.data, a->c.length) != 0) {
        return false;
    }
    if (a->form != HEADER_ITEM && b->form != HEADER_ITEM && a->sym == b->sym &&
        types_same_name(a->name, b->name)) {
        return false;       /* declared twice, which declare_members refuses */
    }
    return !((a->space == HEADER_TAG && b->space == HEADER_ORDINARY &&
              b->form != HEADER_BODY_FN) ||
             (b->space == HEADER_TAG && a->space == HEADER_ORDINARY &&
              a->form != HEADER_BODY_FN));
}

/* How far the name n is from what the source spells. Of two names of the
   module, the error stands at the farther one. */
static int name_distance(const struct header_name *n)
{
    switch (n->form) {
    case HEADER_BODY_FN:
        return 3;
    case HEADER_VALUE:
        return 2;
    default:
        return is_renamed(n) ? 1 : 0;
    }
}

/* Append " in module `M`" for a name that a library file exports. The
   interface that sema_check_c_names makes of the module has no name. */
static void name_module(struct text *out, const struct header_name *n)
{
    if (n->home->module != NULL) {
        text_appendf(out, " in module `%s`", n->home->module);
    }
}

/* Whether the name n is a symbol of the program. */
static bool is_symbol(const struct header_name *n)
{
    return n->form == HEADER_BODY_FN ||
           (n->form == HEADER_ITEM && n->sym->kind == SYMBOL_FN);
}

/* Report at pos that the name n has the C name of other. */
static void refuse_c_name(struct checker *c, struct pos pos,
                          const struct header_name *n,
                          const struct header_name *other)
{
    struct text source = {0};
    struct text of = {0};

    name_in_source(&source, n);
    name_module(&source, n);
    name_in_source(&of, other);
    name_module(&of, other);
    if (n->form != HEADER_ITEM || is_renamed(n)) {
        sema_error_at(c, pos, "%s is `%s` in C, the name of %s",
                      text_cstr(&source), text_cstr(&n->c), text_cstr(&of));
    } else if (is_symbol(n) && other->form == HEADER_ITEM &&
               is_symbol(other)) {
        sema_error_at(c, pos, "%s has the symbol of %s",
                      text_cstr(&source), text_cstr(&of));
    } else {
        sema_error_at(c, pos, "%s has the C name of %s",
                      text_cstr(&source), text_cstr(&of));
    }
    text_free(&source);
    text_free(&of);
}

/* Whether the library from is lib or imports it, itself or through others.
   seen marks the libraries of c that a walk has reached. */
static bool brings(const struct checker *c, const struct interface *from,
                   const struct interface *lib, bool *seen)
{
    size_t i;

    if (from == NULL || from == lib) {
        return from != NULL;
    }
    for (i = 0; i < c->library_count && c->libraries[i] != from; i++) {
    }
    if (i == c->library_count || seen[i]) {
        return false;
    }
    seen[i] = true;
    for (i = 0; i < from->import_count; i++) {
        struct name module;
        module.text = from->imports[i];
        module.length = strlen(from->imports[i]);
        if (brings(c, sema_find_library(c, &module), lib, seen)) {
            return true;
        }
    }
    return false;
}

/* The index of the first import of the module that brings the library lib,
   or the count of the imports for a library of the command line that none
   brings. */
static size_t import_of(const struct checker *c, const struct interface *lib)
{
    bool *seen = alloc_zeroed(c->library_count + 1, sizeof *seen);
    size_t i;

    for (i = 0; i < c->module->import_count; i++) {
        memset(seen, 0, c->library_count * sizeof *seen);
        if (brings(c, sema_find_library(c, &c->module->imports[i].module),
                   lib, seen)) {
            break;
        }
    }
    free(seen);
    return i;
}

/* The position of the import i, or none for no import. */
static struct pos import_pos(const struct checker *c, size_t i)
{
    struct pos none = {0, 0};

    return i < c->module->import_count ? c->module->imports[i].module_pos
                                       : none;
}

/* DESIGN: two libraries that clash have no place in the source of either
   that this build reads, so the error stands at the import that brings the
   second of them. Of a library that the command line names and an imported
   one, it stands at the import, and of two from the command line nowhere in
   the source. Two functions with one symbol are refused in every build,
   since no program links. Any other two names of the header are refused
   where a header is written, since a program that imports both libraries
   holds no such name. Of one library the first clash is reported. */
static void check_libraries(struct checker *c,
                            const struct header_names *names, size_t count)
{
    const struct interface *reported = NULL;
    size_t i;
    size_t j;

    for (i = 0; i < count; i++) {
        const struct header_name *n = &names->items[i];
        for (j = 0; j < i && n->home != reported; j++) {
            const struct header_name *other = &names->items[j];
            if (n->home != other->home && one_c_name(n, other) &&
                (c->header || (is_symbol(n) && is_symbol(other)))) {
                size_t at = import_of(c, n->home);
                size_t before = import_of(c, other->home);
                size_t none = c->module->import_count;
                reported = n->home;
                if (before < none && (at < before || at == none)) {
                    refuse_c_name(c, import_pos(c, before), other, n);
                } else {
                    refuse_c_name(c, import_pos(c, at), n, other);
                }
            }
        }
    }
}

/* A parameter or a field as the checks of its C name read it. */
struct inner_name {
    const struct name *name;
    struct pos pos;
};

/* The constant of names whose macro has the name a or b, in the source or
   in C, or NULL. A name of the header gets a `_` beside such a macro. */
static const struct header_name *macro_of(const struct header_names *names,
                                          const struct name *a,
                                          const struct name *b)
{
    size_t i;

    for (i = 0; i < names->count; i++) {
        const struct header_name *n = &names->items[i];
        struct name code;
        if (n->space != HEADER_MACRO) {
            continue;
        }
        code.text = text_cstr(&n->c);
        code.length = n->c.length;
        if (types_same_name(n->name, a) || types_same_name(n->name, b) ||
            types_same_name(&code, a) || types_same_name(&code, b)) {
            return n;
        }
    }
    return NULL;
}

/* Report that the parameter or field n has the C name made, which the one
   that by names before it has. The message names the constant whose macro
   gives one of them its `_`. */
static void refuse_inner_name(struct checker *c,
                              const struct header_names *names,
                              const char *kind, const struct inner_name *n,
                              const struct inner_name *by,
                              const struct text *made)
{
    const struct header_name *macro = macro_of(names, n->name, by->name);
    struct text cause = {0};

    if (macro != NULL) {
        text_append(&cause, ", since ");
        name_in_source(&cause, macro);
        text_append(&cause, " is a macro of the header");
    }
    if (made->length != n->name->length) {
        sema_error_at(c, n->pos, "the %s `%.*s` is `%s` in C, the name of "
                      "the %s `%.*s`%s", kind, (int)n->name->length,
                      n->name->text, text_cstr(made), kind,
                      (int)by->name->length, by->name->text,
                      text_cstr(&cause));
    } else {
        sema_error_at(c, n->pos, "the %s `%.*s` has the C name of the %s "
                      "`%.*s`%s", kind, (int)n->name->length, n->name->text,
                      kind, (int)by->name->length, by->name->text,
                      text_cstr(&cause));
    }
    text_free(&cause);
}

/* Report that the macro of a constant gives two names of a library, which
   pair says, one name in C. The library was right without the constant, so
   the error stands there, or at the import that brings a constant of another
   library. Each constant is reported once, by its mark in blamed. */
static void refuse_macro(struct checker *c, const struct header_names *names,
                         const struct header_name *macro,
                         const struct text *pair, bool *blamed)
{
    if (macro == NULL || blamed[macro - names->items]) {
        return;
    }
    blamed[macro - names->items] = true;
    if (macro->home->module == NULL) {
        sema_error_at(c, macro->pos, "export const `%.*s` is a macro of the "
                      "header and gives %s one name in C",
                      (int)macro->name->length, macro->name->text,
                      text_cstr(pair));
        return;
    }
    sema_error_at(c, import_pos(c, import_of(c, macro->home)),
                  "the macro `%s` of module `%s` gives %s one name in C",
                  text_cstr(&macro->c), macro->home->module, text_cstr(pair));
}

/* The parameters of one function or the fields of one type, which kind and
   of say. home is the library that exports it, or NULL for the module. */
struct inner_place {
    const char *kind;
    const struct text *of;
    const struct interface *home;
    bool *blamed;
};

/* Refuse a parameter or a field that the header gives the name of one
   before it. It gives `register` the name `register_`, by `P-11` of
   docs/v2-spec.md. Two with one Anti name are refused elsewhere. */
static void refuse_inner_twice(struct checker *c,
                               const struct header_names *names,
                               const struct inner_place *place,
                               const struct inner_name *list, size_t count)
{
    struct text *made = alloc_zeroed(count + 1, sizeof *made);
    size_t i;
    size_t j;

    for (i = 0; i < count; i++) {
        header_inner_name(&made[i], names, list[i].name);
        for (j = 0; j < i; j++) {
            struct text pair = {0};
            if (made[j].length != made[i].length ||
                memcmp(made[j].data, made[i].data, made[i].length) != 0 ||
                types_same_name(list[j].name, list[i].name)) {
                continue;
            }
            if (place->home == NULL) {
                refuse_inner_name(c, names, place->kind, &list[i], &list[j],
                                  &made[i]);
                break;
            }
            text_appendf(&pair, "the %ss `%.*s` and `%.*s` of %s in module "
                         "`%s`", place->kind, (int)list[j].name->length,
                         list[j].name->text, (int)list[i].name->length,
                         list[i].name->text, text_cstr(place->of),
                         place->home->module);
            refuse_macro(c, names, macro_of(names, list[i].name, list[j].name),
                         &pair, place->blamed);
            text_free(&pair);
            break;
        }
    }
    for (i = 0; i < count; i++) {
        text_free(&made[i]);
    }
    free(made);
}

/* The parameters of a function of an exported type or of an export function,
   by refuse_inner_twice. A function of the module has them in params, and
   one of a library file has their names. */
static void check_param_names(struct checker *c,
                              const struct header_names *names,
                              struct inner_place *place,
                              const struct param *params,
                              const struct name *known, size_t count)
{
    struct inner_name *list = alloc_zeroed(count + 1, sizeof *list);
    size_t i;

    for (i = 0; i < count && (params != NULL || known != NULL); i++) {
        list[i].name = known != NULL ? &known[i] : &params[i].name;
        if (params != NULL) {
            list[i].pos = params[i].pos;
        }
    }
    place->kind = "parameter";
    refuse_inner_twice(c, names, place, list, i);
    free(list);
}

/* The parameters and the fields that the name n of the header writes, by
   refuse_inner_twice. */
static void check_inner_names(struct checker *c,
                              const struct header_names *names,
                              const struct header_name *n, bool *blamed)
{
    const struct type *t = n->sym->type;
    struct inner_place place = {0};
    struct text of = {0};
    struct inner_name *fields;
    size_t count = 0;
    size_t i;

    if (n->form == HEADER_ITEM) {
        text_appendf(&of, "`%.*s`", (int)n->name->length, n->name->text);
    } else {
        name_in_source(&of, n);
    }
    place.of = &of;
    place.home = n->home->module != NULL ? n->home : NULL;
    place.blamed = blamed;
    if (n->form == HEADER_BODY_FN) {
        for (i = 0; i < t->member_count; i++) {
            const struct item *m = t->members[i];
            if (&m->name == n->name) {
                check_param_names(c, names, &place, m->params,
                                  m->symbol->params, m->param_count);
            }
        }
    } else if (n->form == HEADER_ITEM && n->sym->kind == SYMBOL_FN &&
               place.home == NULL) {
        check_param_names(c, names, &place, n->sym->item->params, NULL,
                          n->sym->item->param_count);
    } else if (n->form == HEADER_ITEM && n->sym->kind == SYMBOL_FN) {
        check_param_names(c, names, &place, NULL, n->sym->params,
                          t->param_count - (t->has_out ? 1 : 0));
    } else if (n->form == HEADER_ITEM && n->space == HEADER_TYPE) {
        fields = alloc_zeroed(t->field_count + 1, sizeof *fields);
        for (i = 0; i < t->field_count; i++) {
            if (!types_field_is_unit_break(&t->fields[i])) {
                fields[count].name = &t->fields[i].name;
                fields[count++].pos = t->fields[i].pos;
            }
        }
        place.kind = "field";
        refuse_inner_twice(c, names, &place, fields, count);
        free(fields);
    }
    text_free(&of);
}

/* DESIGN: a constant is a macro of the header, and it gives a value, a
   parameter or a field of a library a `_`, which may make two names of the
   library one. The library knows no such constant, so the constant is
   refused, where a header is written. The names count first are those of the
   libraries, and blamed has a mark for every name. */
static void check_macros(struct checker *c, const struct header_names *names,
                         size_t count, bool *blamed)
{
    size_t i;
    size_t j;

    for (i = 0; i < count; i++) {
        const struct header_name *n = &names->items[i];
        for (j = 0; j < i; j++) {
            const struct header_name *other = &names->items[j];
            struct text pair = {0};
            if (n->home != other->home || !one_c_name(n, other)) {
                continue;
            }
            name_in_source(&pair, other);
            text_append(&pair, " and ");
            name_in_source(&pair, n);
            name_module(&pair, n);
            refuse_macro(c, names, macro_of(names, n->name, other->name),
                         &pair, blamed);
            text_free(&pair);
        }
        check_inner_names(c, names, n, blamed);
    }
}

/* DESIGN: every name of the file scope of the header is there once, by
   `P-11` of docs/v2-spec.md. One header holds the interfaces of every
   library a module imports, so two items that C names alike declare one
   name twice, define one symbol twice, or put a macro in place of a tag.
   The names come from header_names_make, which writes them. A function of a
   body is a symbol, which the header cannot rename, so one that joins to a
   name C or C++ reserves is refused, as an `export fn` of that name is. */
void sema_check_c_names(struct checker *c)
{
    const struct interface **all =
        alloc_zeroed(c->library_count + 1, sizeof *all);
    struct interface own;
    struct header_names names;
    bool *blamed;
    size_t first = 0;
    size_t i;
    size_t j;

    memset(&own, 0, sizeof own);
    own.items = types_alloc_array(c->arena, c->module->item_count + 1,
                                  sizeof *own.items);
    for (i = 0; i < c->module->item_count; i++) {
        struct item *it = c->module->items[i];
        if (it->exported && it->symbol != NULL && it->type_param_count == 0) {
            own.items[own.item_count++] = it->symbol;
        }
    }
    for (i = 0; i < c->library_count; i++) {
        all[i] = c->libraries[i];
    }
    all[i] = &own;
    header_names_make(&names, all, i + 1);
    blamed = alloc_zeroed(names.count + 1, sizeof *blamed);
    while (first < names.count && names.items[first].home != &own) {
        first++;
    }
    check_libraries(c, &names, first);
    if (c->header) {
        check_macros(c, &names, first, blamed);
    }
    for (i = first; i < names.count; i++) {
        const struct header_name *n = &names.items[i];
        check_inner_names(c, &names, n, blamed);
        if (n->form != HEADER_ITEM && refuse_joined(c, n)) {
            continue;
        }
        /* The names of the module itself come before those of the
           libraries. */
        for (j = 0; j < names.count; j++) {
            size_t k = (first + j) % names.count;
            const struct header_name *other = &names.items[k];
            int nearer = name_distance(n) - name_distance(other);
            if (one_c_name(n, other) &&
                (k < first || nearer > 0 || (nearer == 0 && k < i))) {
                refuse_c_name(c, n->pos, n, other);
                break;
            }
        }
    }
    header_names_free(&names);
    free(blamed);
    free((void *)all);
}

/* DESIGN: an export item has a C symbol and appears in a C header. Its
   types have a C representation, its name is not main, and no other module
   exports the same name. Its name is none that a header the generated
   header includes defines, by R130 of "Rules of 2026-10-13": `<stdbool.h>`,
   `<stddef.h>` and `<stdint.h>`. A C program that reads the header sees
   their names before the item's. An `export fn` named after a keyword of
   C or C++ is refused as well, since its name is its symbol, which the
   header cannot rename as it renames a type, a field or a constant, by
   item 6 of "Answers of 2026-11-19". sema_check_c_names compares the C
   names of all of them. */
void sema_check_export(struct checker *c, struct item *it)
{
    const struct type *t = it->symbol->type;
    const char *header = c_library_header(&it->name);
    const struct type *gives;
    char what[160];
    size_t i;

    if (header != NULL) {
        sema_error_at(c, it->name_pos, "the exported name `%.*s` is defined "
                      "by `%s`, which the header includes",
                      (int)it->name.length, it->name.text, header);
        return;
    }

    if (header_is_antic_name(&it->name)) {
        sema_error_at(c, it->name_pos, "the exported name `%.*s` is one that "
                      "antic defines for C", (int)it->name.length,
                      it->name.text);
        return;
    }

    switch (it->kind) {
    case ITEM_FN:
        if (header_is_keyword(&it->name)) {
            sema_error_at(c, it->name_pos,
                          "the exported name `%.*s` is a keyword of C or "
                          "C++, and the name of an export fn is its symbol",
                          (int)it->name.length, it->name.text);
            return;
        }
        if (header_is_macro(&it->name)) {
            sema_error_at(c, it->name_pos,
                          "the exported name `%.*s` is a macro of the C "
                          "header, and the name of an export fn is its symbol",
                          (int)it->name.length, it->name.text);
            return;
        }
        if (sema_name_is(&it->name, "main")) {
            sema_error_at(c, it->name_pos,
                          "`main` is the entry of the program and "
                          "cannot be exported");
            return;
        }
        for (i = 0; i < it->param_count && t->kind == TYPE_FN; i++) {
            text_format(what, sizeof what,
                        "the parameter `%.*s` of export fn "
                        "`%.*s`", (int)it->params[i].name.length,
                        it->params[i].name.text, (int)it->name.length,
                        it->name.text);
            if (!refuse_failing_fn(c, it->params[i].pos, what,
                                   t->params[i])) {
                check_c_type(c, it->params[i].pos, what, t->params[i], false);
            }
        }
        gives = t->kind == TYPE_FN ? written_result(t) : NULL;
        if (it->result != NULL && gives != NULL) {
            text_format(what, sizeof what, "the result of export fn `%.*s`",
                        (int)it->name.length, it->name.text);
            if (!refuse_failing_fn(c, it->result->pos, what, gives)) {
                check_c_type(c, it->result->pos, what, gives, false);
            }
        }
        return;
    case ITEM_STRUCT:
    case ITEM_UNION:
        for (i = 0; i < t->field_count; i++) {
            text_format(what, sizeof what,
                        "the field `%.*s` of export %s `%.*s`",
                        (int)t->fields[i].name.length,
                        t->fields[i].name.text,
                        it->kind == ITEM_UNION ? "union" : "struct",
                        (int)it->name.length, it->name.text);
            check_c_type(c, t->fields[i].pos, what, t->fields[i].type, true);
        }
        /* DESIGN: the header writes align(N) as _Alignas on the first
           field, which keeps offset 0 on every target. C refuses
           _Alignas on a bitfield. */
        if (it->align != NULL && t->field_count > 0 &&
            (t->fields[0].bits > 0 ||
             types_field_is_unit_break(&t->fields[0]))) {
            sema_error_at(c, t->fields[0].pos,
                          "the first field `%.*s` of export "
                          "%s `%.*s` is a bitfield, and the C header aligns "
                          "the %s on its first field",
                          (int)t->fields[0].name.length, t->fields[0].name.text,
                          it->kind == ITEM_UNION ? "union" : "struct",
                          (int)it->name.length, it->name.text,
                          it->kind == ITEM_UNION ? "union" : "struct");
        }
        check_member_signatures(c, it);
        return;
    case ITEM_ENUM:
        check_member_signatures(c, it);
        return;
    case ITEM_CONST:
        if (!sema_is_error(t) && !types_is_numeric(t) &&
            t->kind != TYPE_BOOL && t->kind != TYPE_STR) {
            sema_error_at(c, it->type->pos,
                          "export const `%.*s` has type `%s`, and "
                          "an export const is a number, a bool or a str",
                          (int)it->name.length, it->name.text, sema_tn(t));
        }
        return;
    default:
        return;
    }
}

/* Whether a stands before b in the source. */
static bool before(const struct item *a, const struct item *b)
{
    return a->pos.line < b->pos.line ||
           (a->pos.line == b->pos.line && a->pos.column < b->pos.column);
}

void sema_interface(const struct module *module, const char *module_name,
                    struct arena *arena, struct interface *out)
{
    bool lang = false;              /* an import names `anti.lang` */
    size_t i;
    size_t k;

    memset(out, 0, sizeof *out);
    out->module = keep_name(arena, module_name, strlen(module_name));
    out->doc = keep_name(arena, module->doc.length > 0 ? module->doc.text : "",
                         module->doc.length);
    out->package.name = out->module;
    out->package.version = PACKAGE_VERSION_DEFAULT;
    out->package.license = "";
    out->package.license_text = "";
    out->imports = types_alloc_array(arena, module->import_count + 2,
                                     sizeof *out->imports);
    for (i = 0; i < module->import_count; i++) {
        lang = lang ||
               sema_name_is(&module->imports[i].module, LANG_MODULE);
        if (!sema_name_is(&module->imports[i].module, C_MODULE)) {
            out->imports[out->import_count++] =
                keep_name(arena, module->imports[i].module.text,
                          module->imports[i].module.length);
        }
    }
    if (module->uses_lang && !lang) {
        out->imports[out->import_count++] =
            keep_name(arena, LANG_MODULE, sizeof LANG_MODULE - 1);
    }
    out->frameworks = types_alloc_array(arena, module->framework_count + 1,
                                        sizeof *out->frameworks);
    for (i = 0; i < module->framework_count; i++) {
        out->frameworks[i] = keep_name(arena, module->frameworks[i].name.text,
                                       module->frameworks[i].name.length);
    }
    out->framework_count = module->framework_count;
    out->items = types_alloc_array(
        arena, module->item_count + module->stripped_count + 1,
        sizeof *out->items);
    out->generics = types_alloc_array(arena, module->stripped_count + 1,
                                      sizeof *out->generics);
    for (i = 0; i < module->stripped_count; i++) {
        struct item *it = module->stripped[i];
        if (it->type_param_count > 0 && it->symbol != NULL &&
            (it->kind == ITEM_FN || it->kind == ITEM_STRUCT ||
             it->kind == ITEM_CLASS || it->kind == ITEM_INTERFACE)) {
            out->generics[out->generic_count++] = it;
        }
    }
    /* The items the checker kept and those it took out, merged in the
       order of the source. */
    for (i = 0, k = 0; i < module->item_count || k < module->stripped_count;) {
        const struct item *it;
        struct symbol *sym;
        bool take_stripped =
            i == module->item_count ||
            (k < module->stripped_count &&
             before(module->stripped[k], module->items[i]));
        it = take_stripped ? module->stripped[k++] : module->items[i++];
        if (!it->pub || it->symbol == NULL) {
            continue;
        }
        sym = arena_alloc(arena, sizeof *sym);
        *sym = *it->symbol;
        sym->spelled = types_item_spelled(it);
        {
            struct type_spelling *found = NULL;
            size_t n = types_item_qualifiers(it, it->symbol->type, &found);
            struct type_spelling *kept =
                n > 0 ? types_alloc_array(arena, n, sizeof *kept) : NULL;
            size_t j;
            for (j = 0; j < n; j++) {
                kept[j].module.text = keep_name(arena, found[j].module.text,
                                                found[j].module.length);
                kept[j].module.length = found[j].module.length;
                kept[j].name.text = keep_name(arena, found[j].name.text,
                                              found[j].name.length);
                kept[j].name.length = found[j].name.length;
                kept[j].qualifier.text =
                    keep_name(arena, found[j].qualifier.text,
                              found[j].qualifier.length);
                kept[j].qualifier.length = found[j].qualifier.length;
            }
            free(found);
            sym->quals = kept;
            sym->qual_count = n;
        }
        /* DESIGN: an interface keeps the parameter names of a function,
           which the generated header and anti doc print. */
        if (it->kind == ITEM_FN || it->kind == ITEM_EXTERN_FN) {
            /* A `may fail` function has one parameter more than the
               declaration wrote, the out pointer the ABI names `out`. */
            size_t total = sym->type != NULL &&
                                   sym->type->kind == TYPE_FN &&
                                   sym->type->param_count > it->param_count
                               ? sym->type->param_count
                               : it->param_count;
            struct name *names =
                types_alloc_array(arena, total + 1, sizeof *names);
            size_t j;
            for (j = 0; j < it->param_count && j < total; j++) {
                names[j].text = keep_name(arena, it->params[j].name.text,
                                          it->params[j].name.length);
                names[j].length = it->params[j].name.length;
            }
            for (; j < total; j++) {
                names[j].text = keep_name(arena, "out", 3);
                names[j].length = 3;
            }
            sym->params = names;
        }
        /* A generic function keeps its declaration, which the section
           of the generics writes. */
        sym->item = it->kind == ITEM_FN && it->type_param_count > 0
                        ? it
                        : NULL;
        sym->home = out;
        out->items[out->item_count++] = sym;
    }
}
