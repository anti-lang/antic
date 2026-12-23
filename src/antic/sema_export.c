/* The checks of what crosses to C and the interface of a checked
   module. */

#include <stdlib.h>
#include <string.h>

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

/* Whether text, of length bytes, is what C calls the exported item name:
   a function by its name, and a type or a constant with the `_` that a
   reserved name gets. */
static bool is_item_name(const char *text, size_t length,
                         const struct name *name, bool function)
{
    struct text own = {0};
    bool same;

    if (function) {
        return name->length == length && memcmp(name->text, text, length) == 0;
    }
    header_item_name(&own, name);
    same = own.length == length && memcmp(own.data, text, length) == 0;
    text_free(&own);
    return same;
}

/* Whether two exported types or constants have one name in C. */
static bool same_item_name(const struct name *a, const struct name *b)
{
    struct text own = {0};
    bool same;

    header_item_name(&own, a);
    same = is_item_name(text_cstr(&own), own.length, b, false);
    text_free(&own);
    return same;
}

/* DESIGN: an export struct, union, enum or constant is a name of the C
   header: a tag or a macro. One header holds the interfaces of every
   library a module imports. Another module that exports any of these
   kinds under the same name gives the header two definitions of a tag, or
   a macro that replaces the tag. The item is
   refused, as an `export fn` that has the symbol of another is, by item 5
   of "Answers of 2026-11-19" and 10 of "Answers of 2026-11-23" in
   docs/decisions.md. */
static void check_c_name_once(struct checker *c, const struct item *it,
                              const char *kind)
{
    size_t i;
    size_t j;

    for (i = 0; i < c->library_count; i++) {
        const struct interface *lib = c->libraries[i];
        for (j = 0; j < lib->item_count; j++) {
            const struct symbol *other = lib->items[j];
            const char *other_kind = c_name_kind(other);
            if (other->exported && other_kind != NULL &&
                same_item_name(&other->name, &it->name)) {
                sema_error_at(c, it->name_pos,
                              "export %s `%.*s` has the C name of export %s "
                              "`%.*s` in module `%s`",
                              kind, (int)it->name.length, it->name.text,
                              other_kind, (int)other->name.length,
                              other->name.text, lib->module);
                return;
            }
        }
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

/* Whether text, of length bytes, is the C name `<owner>_<name>`. */
static bool joined_name(const char *text, size_t length,
                        const struct name *owner, const struct name *name)
{
    return length == owner->length + 1 + name->length &&
           memcmp(text, owner->text, owner->length) == 0 &&
           text[owner->length] == '_' &&
           memcmp(text + owner->length + 1, name->text, name->length) == 0;
}

/* Whether text, of length bytes, is the C name of the value name of the
   exported enum owner. */
static bool is_value_name(const char *text, size_t length,
                          const struct name *owner, const struct name *name)
{
    struct text own = {0};
    bool same;

    header_value_name(&own, owner, name);
    same = own.length == length && memcmp(own.data, text, length) == 0;
    text_free(&own);
    return same;
}

/* Whether the C name text of length bytes is the one of an exported
   function, constant or type of the module other than self. An enum is a
   tag of C, which a value of an enum may share its name with, so
   beside_tags leaves the enums out. */
static bool item_name_taken(const struct checker *c, const char *text,
                            size_t length, const struct item *self,
                            bool beside_tags)
{
    size_t i;

    for (i = 0; i < c->module->item_count; i++) {
        const struct item *it = c->module->items[i];
        if (it != self && it->exported && it->symbol != NULL &&
            !(beside_tags && it->kind == ITEM_ENUM) &&
            is_item_name(text, length, &it->name, it->kind == ITEM_FN)) {
            return true;
        }
    }
    return false;
}

/* Whether the C name text of length bytes is the one of a value of an
   exported enum of the module. With value, the values from that one on
   stay out, so of two values with one name the later is refused. With fn,
   a value of its enum with the Anti name of fn stays out, which is the
   name declared twice that declare_members refuses. */
static bool value_name_taken(const struct checker *c, const char *text,
                             size_t length, const struct param *value,
                             const struct item *fn)
{
    size_t i;
    size_t j;

    for (i = 0; i < c->module->item_count; i++) {
        const struct item *it = c->module->items[i];
        if (it->kind != ITEM_ENUM || !it->exported || it->symbol == NULL ||
            it->symbol->type == NULL) {
            continue;
        }
        for (j = 0; j < it->param_count; j++) {
            if (&it->params[j] == value) {
                return false;
            }
            if (fn != NULL && it == fn->owner &&
                types_same_name(&it->params[j].name, &fn->name)) {
                continue;
            }
            if (is_value_name(text, length, &it->symbol->type->name,
                              &it->params[j].name)) {
                return true;
            }
        }
    }
    return false;
}

/* Whether the C name text of length bytes, which the function self of an
   exported type writes, is the C name of another item of the header of
   the module: an exported function, constant or type, a value of an
   exported enum, or a function of another exported type. */
static bool c_name_taken(const struct checker *c, const char *text,
                         size_t length, const struct item *self)
{
    size_t i;
    size_t j;

    if (item_name_taken(c, text, length, self, false) ||
        value_name_taken(c, text, length, NULL, self)) {
        return true;
    }
    for (i = 0; i < c->module->item_count; i++) {
        const struct item *it = c->module->items[i];
        if (!it->exported || it->symbol == NULL || it->symbol->type == NULL ||
            (it->kind != ITEM_STRUCT && it->kind != ITEM_ENUM)) {
            continue;
        }
        for (j = 0; j < it->member_count; j++) {
            const struct item *m = it->members[j];
            if (m != self && m->kind == ITEM_FN && m->exported &&
                joined_name(text, length, &it->symbol->type->name, &m->name)) {
                return true;
            }
        }
    }
    return false;
}

/* The module of the library file of the compilation whose exported
   struct or enum writes the C name text of length bytes for a public
   function of its body, or for a value of an exported enum, or NULL. */
static const char *library_body_name(const struct checker *c,
                                     const char *text, size_t length)
{
    size_t i;
    size_t j;
    size_t k;

    for (i = 0; i < c->library_count; i++) {
        const struct interface *lib = c->libraries[i];
        for (j = 0; j < lib->item_count; j++) {
            const struct symbol *sym = lib->items[j];
            const struct type *t = sym->type;
            struct name owner;
            if (!sym->exported || sym->kind != SYMBOL_STRUCT || t == NULL ||
                (t->kind != TYPE_STRUCT && t->kind != TYPE_ENUM)) {
                continue;
            }
            owner = t->name;
            for (k = 0; k < t->member_count; k++) {
                const struct item *m = t->members[k];
                if (m->kind == ITEM_FN && m->pub && !m->is_operator &&
                    joined_name(text, length, &owner, &m->name)) {
                    return lib->module;
                }
            }
            for (k = 0; t->kind == TYPE_ENUM && k < t->field_count; k++) {
                if (is_value_name(text, length, &owner, &t->fields[k].name)) {
                    return lib->module;
                }
            }
        }
    }
    return NULL;
}

/* The module of the library file of the compilation whose export item,
   a function or extern function among them, or a public function of
   whose exported struct or enum, has the C name text of length bytes, or
   NULL. */
static const char *library_c_name(const struct checker *c, const char *text,
                                  size_t length)
{
    size_t i;
    size_t j;

    for (i = 0; i < c->library_count; i++) {
        const struct interface *lib = c->libraries[i];
        for (j = 0; j < lib->item_count; j++) {
            const struct symbol *other = lib->items[j];
            bool function = other->kind == SYMBOL_FN ||
                            other->kind == SYMBOL_EXTERN_FN;
            if (other->exported && (function || c_name_kind(other) != NULL) &&
                is_item_name(text, length, &other->name, function)) {
                return lib->module;
            }
        }
    }
    return library_body_name(c, text, length);
}

/* DESIGN: a public function of an exported struct or enum of a library
   file is a C symbol `<Type>_<fn>` of the program as well, so an export
   item of this module with that name defines the symbol twice. Each
   export name is checked against the functions of the bodies of the
   library files, as check_c_name_once checks it against their items. */
static void check_c_name_of_bodies(struct checker *c, const struct item *it,
                                   const char *kind)
{
    struct text own = {0};
    const char *module;

    if (it->kind == ITEM_FN) {
        text_append_bytes(&own, it->name.text, it->name.length);
    } else {
        header_item_name(&own, &it->name);
    }
    module = library_body_name(c, text_cstr(&own), own.length);
    text_free(&own);
    if (module != NULL) {
        sema_error_at(c, it->name_pos, "export %s `%.*s` has the C name of a "
                      "function of a body or a value of an enum in module "
                      "`%s`", kind,
                      (int)it->name.length, it->name.text, module);
    }
}

/* Whether C gives the C name text of length bytes another meaning, so no
   function has it: a header of the generated header defines it, it is a
   keyword, or the header has a macro of that name. Reports the name
   `owner.name` that joins to it, at pos. A value of an enum passes
   renamed, since the header writes its keywords and macros with a `_`. */
static bool refuse_joined(struct checker *c, struct pos pos,
                          const struct name *owner, const struct name *name,
                          const struct text *text, bool renamed)
{
    struct name joined;
    const char *header;

    joined.text = text_cstr(text);
    joined.length = text->length;
    header = c_library_header(&joined);
    if (header != NULL) {
        sema_error_at(c, pos, "`%.*s.%.*s` is `%s` in C, which `%s` defines",
                      (int)owner->length, owner->text, (int)name->length,
                      name->text, joined.text, header);
        return true;
    }
    if (renamed) {
        return false;
    }
    if (header_is_keyword(&joined)) {
        sema_error_at(c, pos, "`%.*s.%.*s` is `%s` in C, a keyword of C or "
                      "C++", (int)owner->length, owner->text,
                      (int)name->length, name->text, joined.text);
        return true;
    }
    if (header_is_macro(&joined)) {
        sema_error_at(c, pos, "`%.*s.%.*s` is `%s` in C, a macro of the C "
                      "header", (int)owner->length, owner->text,
                      (int)name->length, name->text, joined.text);
        return true;
    }
    return false;
}

/* Report that `owner.name` has the C name text of another item of the
   header, or of an export item of a library. taken tells the first. */
static void refuse_taken(struct checker *c, struct pos pos,
                         const struct name *owner, const struct name *name,
                         const struct text *text, bool taken)
{
    const char *module;

    if (taken) {
        sema_error_at(c, pos, "`%.*s.%.*s` is `%s` in the C header, a name "
                      "another item of the header has", (int)owner->length,
                      owner->text, (int)name->length, name->text,
                      text_cstr(text));
        return;
    }
    module = library_c_name(c, text_cstr(text), text->length);
    if (module != NULL) {
        sema_error_at(c, pos, "`%.*s.%.*s` is `%s` in C, a name module `%s` "
                      "exports", (int)owner->length, owner->text,
                      (int)name->length, name->text, text_cstr(text), module);
    }
}

/* DESIGN: a public function of an exported struct or enum is the C
   symbol `<Type>_<fn>`, which the header declares beside every other name
   of the module. Two items that C names alike would define one symbol
   twice or declare one name twice, so a function whose name another item
   of the header has is refused. So is one that joins to a name C or C++
   reserves, as an `export fn` of that name is, since the header cannot
   rename a symbol. A value of an enum is no symbol, so the header gives
   it the `_` of a reserved name. */
static void check_body_c_names(struct checker *c, const struct item *it)
{
    const struct name *owner = &it->symbol->type->name;
    size_t i;

    for (i = 0; i < it->member_count; i++) {
        const struct item *m = it->members[i];
        struct text text = {0};
        if (m->kind != ITEM_FN || !m->exported) {
            continue;
        }
        text_appendf(&text, "%.*s_%.*s", (int)owner->length, owner->text,
                     (int)m->name.length, m->name.text);
        if (!refuse_joined(c, m->name_pos, owner, &m->name, &text, false)) {
            refuse_taken(c, m->name_pos, owner, &m->name, &text,
                         c_name_taken(c, text_cstr(&text), text.length, m));
        }
        text_free(&text);
    }
    for (i = 0; it->kind == ITEM_ENUM && i < it->param_count; i++) {
        const struct param *v = &it->params[i];
        struct text text = {0};
        header_value_name(&text, owner, &v->name);
        if (!refuse_joined(c, v->pos, owner, &v->name, &text, true)) {
            refuse_taken(c, v->pos, owner, &v->name, &text,
                         item_name_taken(c, text_cstr(&text), text.length,
                                         NULL, true) ||
                             value_name_taken(c, text_cstr(&text), text.length,
                                              v, NULL));
        }
        text_free(&text);
    }
}

/* DESIGN: a type or a constant with a reserved name gets a `_` in C, by
   `P-11` of docs/v2-spec.md. The name that gives may be the one of another
   item of the module, which the header would define twice. */
static void check_renamed_item(struct checker *c, const struct item *it,
                               const char *kind)
{
    struct text own = {0};

    header_item_name(&own, &it->name);
    if (own.length != it->name.length &&
        item_name_taken(c, text_cstr(&own), own.length, it, false)) {
        sema_error_at(c, it->name_pos, "export %s `%.*s` is `%s` in C, a name "
                      "another item of the header has", kind,
                      (int)it->name.length, it->name.text, text_cstr(&own));
    }
    text_free(&own);
}

/* DESIGN: an export item has a C symbol and appears in a C header. Its
   types have a C representation, its name is not main, and no other module
   exports the same name. Its name is none that a header the generated
   header includes defines, by R130 of "Rules of 2026-10-13": `<stdbool.h>`,
   `<stddef.h>` and `<stdint.h>`. A C program that reads the header sees
   their names before the item's. An `export fn` named after a keyword of
   C or C++ is refused as well, since its name is its symbol, which the
   header cannot rename as it renames a type, a field or a constant, by
   item 6 of "Answers of 2026-11-19". An export item of any other kind
   has a C name of the header that no export item of an imported library
   has, by check_c_name_once. */
void sema_check_export(struct checker *c, struct item *it)
{
    const struct type *t = it->symbol->type;
    const char *header = c_library_header(&it->name);
    const struct type *gives;
    char what[160];
    size_t i;
    size_t j;

    if (header != NULL) {
        sema_error_at(c, it->name_pos, "the exported name `%.*s` is defined "
                      "by `%s`, which the header includes",
                      (int)it->name.length, it->name.text, header);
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
        for (i = 0; i < c->library_count; i++) {
            const struct interface *lib = c->libraries[i];
            for (j = 0; j < lib->item_count; j++) {
                const struct symbol *other = lib->items[j];
                if (other->exported && other->kind == SYMBOL_FN &&
                    types_same_name(&other->name, &it->name)) {
                    sema_error_at(c, it->name_pos,
                                  "export fn `%.*s` has the symbol "
                                  "of export fn `%.*s` in module `%s`",
                                  (int)it->name.length, it->name.text,
                                  (int)other->name.length, other->name.text,
                                  lib->module);
                }
            }
        }
        check_c_name_of_bodies(c, it, "fn");
        return;
    case ITEM_STRUCT:
    case ITEM_UNION:
        check_renamed_item(c, it, it->kind == ITEM_UNION ? "union" : "struct");
        check_c_name_once(c, it, it->kind == ITEM_UNION ? "union" : "struct");
        check_c_name_of_bodies(c, it,
                               it->kind == ITEM_UNION ? "union" : "struct");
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
        check_body_c_names(c, it);
        return;
    case ITEM_ENUM:
        check_renamed_item(c, it, "enum");
        check_c_name_once(c, it, "enum");
        check_c_name_of_bodies(c, it, "enum");
        check_member_signatures(c, it);
        check_body_c_names(c, it);
        return;
    case ITEM_CONST:
        check_renamed_item(c, it, "const");
        check_c_name_once(c, it, "const");
        check_c_name_of_bodies(c, it, "const");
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
