/* The C header of a library for C, written from the interfaces of the
   module and its libraries. */

#include "header.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"

/* The C name of a scalar type. DESIGN: a sized type maps to its <stdint.h>
   name, and int, u64 and f64 to int64_t, uint64_t and double. c.long,
   c.ulong and c.wchar map to long, unsigned long and wchar_t. The other c_
   types are sized types, so c.int is int32_t. */
static const char *scalar_name(const struct type *t)
{
    switch (t->kind) {
    case TYPE_VOID: return "void";
    case TYPE_BOOL: return "bool";
    case TYPE_I8: return "int8_t";
    case TYPE_I16: return "int16_t";
    case TYPE_I32: return "int32_t";
    case TYPE_I64: return "int64_t";
    case TYPE_U8: return "uint8_t";
    case TYPE_U16: return "uint16_t";
    case TYPE_U32: return "uint32_t";
    case TYPE_U64: return "uint64_t";
    case TYPE_F32: return "float";
    case TYPE_F64: return "double";
    case TYPE_CLONG: return "long";
    case TYPE_CULONG: return "unsigned long";
    case TYPE_CWCHAR: return "wchar_t";
    default: return "void";
    }
}

/* The keywords of C11 and of C++17. */
static const char *const keywords[] = {
    "_Alignas", "_Alignof", "_Atomic", "_Bool", "_Complex", "_Generic",
    "_Imaginary", "_Noreturn", "_Static_assert", "_Thread_local", "alignas",
    "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor", "bool",
    "break", "case", "catch", "char", "char16_t", "char32_t", "class", "compl",
    "const", "const_cast", "constexpr", "continue", "decltype", "default",
    "delete", "do", "double", "dynamic_cast", "else", "enum", "explicit",
    "export", "extern", "false", "float", "for", "friend", "goto", "if",
    "inline", "int", "long", "mutable", "namespace", "new", "noexcept", "not",
    "not_eq", "nullptr", "offsetof", "operator", "or", "or_eq", "private",
    "protected", "public", "register", "reinterpret_cast", "restrict",
    "return", "short", "signed", "sizeof", "static", "static_assert",
    "static_cast", "struct", "switch", "template", "this", "thread_local",
    "throw", "true", "try", "typedef", "typeid", "typename", "union",
    "unsigned", "using", "virtual", "void", "volatile", "wchar_t", "while",
    "xor", "xor_eq"};

/* The macros of the headers the header includes and of the header itself,
   which no name of the header takes beside the keywords. */
static const char *const macro_names[] = {"NULL", "offsetof", "ANTI_ALIGNAS",
                                          "ANTI_ALIGNED", "ANTI_NORETURN"};

static bool name_among(const struct name *name, const char *const *list,
                       size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        if (strlen(list[i]) == name->length &&
            memcmp(list[i], name->text, name->length) == 0) {
            return true;
        }
    }
    return false;
}

bool header_is_keyword(const struct name *name)
{
    return name_among(name, keywords, sizeof keywords / sizeof *keywords);
}

/* Whether name is a macro of <stdint.h>: INT8_MAX, UINT64_C, SIZE_MAX and
   the other names of that header that consist of capitals, digits and _. */
static bool stdint_macro(const struct name *name)
{
    static const char *const prefixes[] = {"INT", "UINT", "SIZE_", "PTRDIFF_",
                                           "SIG_ATOMIC_", "WCHAR_", "WINT_"};
    size_t i;

    for (i = 0; i < name->length; i++) {
        char c = name->text[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
    }
    for (i = 0; i < sizeof prefixes / sizeof prefixes[0]; i++) {
        size_t n = strlen(prefixes[i]);
        if (name->length > n && memcmp(name->text, prefixes[i], n) == 0) {
            return true;
        }
    }
    return false;
}

/* Whether a name of the header is one that C or C++ reserves: a keyword
   of either or a macro of a header it includes. */
static bool reserved(const struct name *name)
{
    return stdint_macro(name) || header_is_keyword(name) ||
           name_among(name, macro_names, sizeof macro_names / sizeof *macro_names);
}

/* DESIGN: an export constant of a number or a bool is a macro of the
   header, which the preprocessor puts in place of every later word of its
   name. The header write keeps the interfaces it writes here, so a name of
   a parameter, a field or a type that a macro has gets a trailing _, by
   T341 of docs/audit/tests-findings.md and item 7 of "Answers of
   2026-11-19" in docs/decisions.md. The write is one call that ends before
   another starts, and it sets both back to none at its end. */
static const struct interface *const *macro_ifaces;
static size_t macro_iface_count;

/* Whether name is the macro of an export constant of the header. */
static bool constant_macro(const struct name *name)
{
    size_t i;
    size_t j;

    for (i = 0; i < macro_iface_count; i++) {
        for (j = 0; j < macro_ifaces[i]->item_count; j++) {
            const struct symbol *sym = macro_ifaces[i]->items[j];
            if (sym->exported && sym->kind == SYMBOL_CONST &&
                sym->value != NULL && sym->value->kind != CONST_TEXT &&
                sym->name.length == name->length &&
                memcmp(sym->name.text, name->text, name->length) == 0) {
                return true;
            }
        }
    }
    return false;
}

/* The name of a constant, which a name that C or C++ reserves alone
   changes. */
static void macro_name(struct text *out, const struct name *name)
{
    text_appendf(out, "%.*s%s", (int)name->length, name->text,
                 reserved(name) ? "_" : "");
}

/* DESIGN: the header keeps the Anti name of a parameter, a field, a
   constant and a type. A name that C or C++ reserves gets a trailing _, as
   default_, by "The C view" of docs/anti-object-model.md and item 6 of
   "Answers of 2026-11-19" in docs/decisions.md, and so does the name of a
   macro of the header. */
static void c_name(struct text *out, const struct name *name)
{
    text_appendf(out, "%.*s%s", (int)name->length, name->text,
                 reserved(name) || constant_macro(name) ? "_" : "");
}

/* DESIGN: `anti.lang.Error` crosses to C as `struct anti_Error *`, the
   type the object model gives the generated helpers. C never reads the
   layout, so the header declares the tag and nothing else. */

/* Whether m is a function of the body of an exported type that the header
   declares. */
static bool exported_function(const struct item *m)
{
    return m->kind == ITEM_FN && m->exported && m->symbol != NULL &&
           m->symbol->type != NULL && m->symbol->type->kind == TYPE_FN;
}

/* Whether the declaration of a type names the error class. A struct, a
   union or an enum inside it has its own declaration in the header. */
static bool type_names_error(const struct type *t)
{
    size_t i;

    if (t == NULL) {
        return false;
    }
    switch (t->kind) {
    case TYPE_CLASS:
        return types_is_lang_error(t);
    case TYPE_POINTER:
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return type_names_error(t->element);
    case TYPE_FN:
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (type_names_error(t->params[i])) {
                return true;
            }
        }
        return t->kind == TYPE_FN && type_names_error(t->result);
    default:
        return false;
    }
}

/* Whether what the header writes for the exported item sym names the
   error class: the signature of a function, or the fields of a type and
   the functions of its body. */
static bool item_names_error(const struct symbol *sym)
{
    const struct type *t = sym->type;
    size_t i;

    if (sym->kind == SYMBOL_FN) {
        return type_names_error(t);
    }
    if (sym->kind != SYMBOL_STRUCT || t == NULL) {
        return false;
    }
    for (i = 0; t->kind == TYPE_STRUCT && i < t->field_count; i++) {
        if (type_names_error(t->fields[i].type)) {
            return true;
        }
    }
    for (i = 0; i < t->member_count; i++) {
        if (exported_function(t->members[i]) &&
            type_names_error(t->members[i]->symbol->type)) {
            return true;
        }
    }
    return false;
}

static void c_type_name(struct text *out, const struct type *t);
static void element_c_name(struct text *out, const struct type *t,
                           bool tupled);

/* `tuple` and the name of each element of the tuple t after a `_`. */
static void tuple_elements(struct text *out, const struct type *t)
{
    size_t i;

    text_append(out, "tuple");
    for (i = 0; i < t->param_count; i++) {
        text_append(out, "_");
        element_c_name(out, t->params[i], true);
    }
}

/* DESIGN: a tuple has no name of its own, so the header makes one from its
   elements: `(int, str)` becomes `anti_tuple_int_str`. A pointer writes
   `ptr_` before what it points at and a nullable pointer `optr_`, an array
   its length, and a tuple its own elements. A `?T` of a value has none
   either, and is `opt_` before its value: `?int` becomes `anti_opt_int`. Two
   tuples of the same elements are one type, and so are two `?T` of one T, so
   one name stands for one type. A tuple inside a name ends with `_end`, so
   `((int, int), int, int)` and `((int, int, int), int)` have two names. A
   function writes `fn`, its parameters, `to` and its result, and ends with
   `_end` as well: `fn_int_to_bool_end`. A named type writes the name C knows
   it by. Inside the name of a tuple the count of its bytes stands before it,
   as `7my_type`, so a name that holds `_` never reads as two elements, by
   T342 of docs/audit/tests-findings.md and B of "Answers of 2026-11-19" in
   docs/decisions.md. tupled says a tuple holds t. A built-in type keeps its
   name, and `(int, str)` stays `anti_tuple_int_str`. */
static void element_c_name(struct text *out, const struct type *t,
                           bool tupled)
{
    size_t i;

    switch (t->kind) {
    case TYPE_POINTER:
        text_append(out, t->nullable ? "optr_" : "ptr_");
        element_c_name(out, t->element, tupled);
        return;
    case TYPE_ARRAY:
        text_appendf(out, "a%" PRIu64 "_", t->length);
        element_c_name(out, t->element, tupled);
        return;
    case TYPE_SLICE:
        text_append(out, "slice_");
        element_c_name(out, t->element, tupled);
        return;
    case TYPE_FN:
        text_append(out, "fn");
        for (i = 0; i < t->param_count; i++) {
            text_append(out, "_");
            element_c_name(out, t->params[i], tupled);
        }
        text_append(out, "_to_");
        element_c_name(out, t->result, tupled);
        text_append(out, "_end");
        return;
    case TYPE_OPTIONAL:
        text_append(out, "opt_");
        element_c_name(out, t->element, tupled);
        return;
    case TYPE_TUPLE:
        tuple_elements(out, t);
        text_append(out, "_end");
        return;
    case TYPE_STRUCT:
    case TYPE_CLASS:
    case TYPE_ENUM: {
        struct text named = {0};
        c_type_name(&named, t);
        if (tupled) {
            text_appendf(out, "%zu", named.length);
        }
        text_append(out, text_cstr(&named));
        text_free(&named);
        return;
    }
    default:
        types_name(out, t);
        return;
    }
}

/* The name of the struct of the tuple or `?T` t. The outermost tuple
   writes no `_end`.
   DESIGN: the name of a `?T` writes the count of the bytes of a user
   type name before it, as the name of a tuple does, so `?S` of a struct
   named `slice_int` is `anti_opt_9slice_int` and never the
   `anti_opt_slice_int` of `?[]int`, by 4 of "Answers of 2026-11-20" in
   docs/decisions.md. A built-in name keeps its form, `anti_opt_int`. */
static void tuple_c_name(struct text *out, const struct type *t)
{
    text_append(out, "anti_");
    if (t->kind == TYPE_TUPLE) {
        tuple_elements(out, t);
    } else {
        element_c_name(out, t, true);
    }
}

/* The comment before parameter i of sym when it is `own`. The function
   takes over what C passes to it, as an `own` field is freed by its
   object. */
static const char *owned_note(const struct symbol *sym, size_t i)
{
    return sym != NULL && sym->owned != NULL && i < sym->owned_count &&
                   sym->owned[i]
               ? "/* own */ "
               : "";
}

/* The C name of a type is its name. */
static void c_type_name(struct text *out, const struct type *t)
{
    c_name(out, &t->name);
}

static void declaration(struct text *out, const struct type *t,
                        const char *name, const struct type *owner);

/* The C function pointer name of the function type t. The form of two
   words takes its context last, as a `void *`. */
static void callback(struct text *out, const struct type *t,
                     const char *name, const struct type *owner)
{
    struct text inner = {0};
    size_t i;

    text_appendf(&inner, "(*%s)(", name);
    for (i = 0; i < t->param_count; i++) {
        struct text param = {0};
        declaration(&param, t->params[i], "", owner);
        text_appendf(&inner, "%s%s", i > 0 ? ", " : "", text_cstr(&param));
        text_free(&param);
    }
    if (t->context) {
        text_append(&inner, t->param_count > 0 ? ", void *" : "void *");
    }
    text_append(&inner, t->param_count == 0 && !t->context ? "void)" : ")");
    declaration(out, t->result, text_cstr(&inner), owner);
    text_free(&inner);
}

/* Append the C declaration of name with type t. owner is the aggregate
   whose definition holds the declaration, which names itself with its
   tag. */
static void declaration(struct text *out, const struct type *t,
                        const char *name, const struct type *owner)
{
    struct text inner = {0};

    switch (t->kind) {
    /* DESIGN: C has one pointer type, so `*T` and `?*T` both cross as
       `T *`. The header marks the one that never holds `none` in a
       comment beside the star, which a reader sees and which costs the
       C compiler nothing. An exported function with a `*T` parameter
       checks nothing at run time, so the comment is the whole of it. */
    case TYPE_POINTER:
        text_append(&inner, t->nullable ? "*" : "* /* non-null */");
        if (name[0] != '\0') {
            text_appendf(&inner, "%s%s", t->nullable ? "" : " ", name);
        }
        declaration(out, t->element, text_cstr(&inner), owner);
        break;
    case TYPE_ARRAY:
        text_appendf(&inner, "%s[%" PRIu64 "]", name, t->length);
        declaration(out, t->element, text_cstr(&inner), owner);
        break;
    /* DESIGN: an Anti function type is a function pointer in C. A
       parameter that does not keep its argument is written the C way, as
       a callback and a `void *` context after it. The callback takes the
       context after its own parameters, which is where antic passes it,
       and a named function passes NULL there. */
    case TYPE_FN:
        callback(out, t, name, owner);
        if (t->context) {
            text_appendf(out, ", void *%s%s", name, name[0] != '\0' ? "_context"
                                                                    : "");
        }
        break;
    /* The one class C names is the error class, behind a pointer. */
    case TYPE_CLASS:
        text_appendf(out, "struct anti_Error%s%s",
                     name[0] != '\0' ? " " : "", name);
        break;
    case TYPE_STRUCT:
        if (t == owner) {
            text_appendf(out, "%s ", t->is_union ? "union" : "struct");
            c_type_name(out, t);
        } else {
            c_type_name(out, t);
        }
        text_appendf(out, "%s%s", name[0] != '\0' ? " " : "", name);
        break;
    case TYPE_TUPLE:
    case TYPE_OPTIONAL:
        text_append(out, "struct ");
        tuple_c_name(out, t);
        text_appendf(out, "%s%s", name[0] != '\0' ? " " : "", name);
        break;
    /* An enum of C has the width of an int, so a value crosses as the
       underlying integer, and enum_view names the values. */
    case TYPE_ENUM:
        text_appendf(out, "%s%s%s", scalar_name(t->base),
                     name[0] != '\0' ? " " : "", name);
        break;
    default:
        text_append(out, scalar_name(t));
        text_appendf(out, "%s%s", name[0] != '\0' ? " " : "", name);
        break;
    }
    text_free(&inner);
}

/* The n bytes of a line of doc text at p, with a backslash between a
   `*` and a `/` that stand side by side, in either order. The text then
   neither closes the C comment nor opens one inside it, by T339 of
   docs/audit/tests-findings.md. */
static void comment_line(struct text *out, const char *p, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        text_append_bytes(out, p + i, 1);
        if (i + 1 < n && ((p[i] == '*' && p[i + 1] == '/') ||
                          (p[i] == '/' && p[i + 1] == '*'))) {
            text_append(out, "\\");
        }
    }
}

/* A doc comment as a C comment at indent, one line for one line of text
   and a gutter of stars otherwise. */
static void doc_comment(struct text *out, const struct doc_text *doc,
                        const char *indent)
{
    const char *p = doc->text;
    const char *end = doc->text + doc->length;

    if (doc->length == 0) {
        return;
    }
    if (memchr(p, '\n', doc->length) == NULL) {
        text_appendf(out, "%s/** ", indent);
        comment_line(out, p, doc->length);
        text_append(out, " */\n");
        return;
    }
    text_appendf(out, "%s/**\n", indent);
    while (p < end) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        size_t n = nl != NULL ? (size_t)(nl - p) : (size_t)(end - p);
        text_appendf(out, "%s *%s", indent, n > 0 ? " " : "");
        comment_line(out, p, n);
        text_append(out, "\n");
        p += n + 1;
    }
    text_appendf(out, "%s */\n", indent);
}

/* How far the header is with a type: its definition has begun, it stands
   complete, or a declaration of its name stands. */
struct entry {
    const struct type *type;
    bool begun;
    bool complete;
    bool named;
};

struct emitted {
    struct entry *items;
    size_t count;
    size_t capacity;
};

/* The entry of t. The list grows, because the tuples of a signature are as
   many as its elements and no count of the items bounds them. The next
   call may move the entry. */
static struct entry *entry_of(struct emitted *e, const struct type *t)
{
    size_t i;

    for (i = 0; i < e->count; i++) {
        if (e->items[i].type == t) {
            return &e->items[i];
        }
    }
    e->items = alloc_grow(e->items, &e->capacity, e->count, sizeof *e->items);
    memset(&e->items[e->count], 0, sizeof *e->items);
    e->items[e->count].type = t;
    return &e->items[e->count++];
}

/* DESIGN: C reads a name after its declaration alone, and two exported
   structs may point at each other. A struct or union that the
   declaration of t names before its definition gets a typedef of its own
   there, which C11 and C++ let the definition repeat. owner writes its
   own name with its tag and needs none. */
static void declare_named(struct text *out, const struct type *t,
                          const struct type *owner, struct emitted *done)
{
    size_t i;

    switch (t->kind) {
    case TYPE_POINTER:
    case TYPE_ARRAY:
        declare_named(out, t->element, owner, done);
        return;
    case TYPE_FN:
        for (i = 0; i < t->param_count; i++) {
            declare_named(out, t->params[i], owner, done);
        }
        declare_named(out, t->result, owner, done);
        return;
    case TYPE_STRUCT:
        if (t != owner && !entry_of(done, t)->named) {
            const char *kind = t->is_union ? "union" : "struct";
            entry_of(done, t)->named = true;
            text_appendf(out, "typedef %s ", kind);
            c_type_name(out, t);
            text_append(out, " ");
            c_type_name(out, t);
            text_append(out, ";\n\n");
        }
        return;
    default:
        return;
    }
}

static void aggregate(struct text *out, const struct symbol *sym,
                      const struct interface *const *ifaces, size_t count,
                      struct emitted *done);
static void emit_tuples(struct text *out, const struct type *t,
                        const struct interface *const *ifaces, size_t count,
                        struct emitted *done);

/* The export aggregate that type t holds by value, and every tuple it
   names, emitted first. */
static void emit_uses(struct text *out, const struct type *t,
                      const struct interface *const *ifaces, size_t count,
                      struct emitted *done)
{
    size_t i;
    size_t j;

    emit_tuples(out, t, ifaces, count, done);
    while (t->kind == TYPE_ARRAY) {
        t = t->element;
    }
    if (t->kind != TYPE_STRUCT || entry_of(done, t)->begun) {
        return;
    }
    for (i = 0; i < count; i++) {
        for (j = 0; j < ifaces[i]->item_count; j++) {
            if (ifaces[i]->items[j]->type == t) {
                aggregate(out, ifaces[i]->items[j], ifaces, count, done);
            }
        }
    }
}

/* Whether t holds by value a struct whose definition has begun and is not
   complete. */
static bool holds_begun(const struct type *t, struct emitted *done)
{
    size_t i;

    switch (t->kind) {
    case TYPE_ARRAY:
        return holds_begun(t->element, done);
    case TYPE_STRUCT:
        if (entry_of(done, t)->begun) {
            return !entry_of(done, t)->complete;
        }
        break;
    case TYPE_TUPLE:
    case TYPE_OPTIONAL:
        break;
    default:
        return false;
    }
    for (i = 0; i < t->field_count; i++) {
        if (holds_begun(t->fields[i].type, done)) {
            return true;
        }
    }
    return false;
}

/* DESIGN: a struct may point at a tuple that holds the struct by value. C
   needs the tuple complete after the struct, so the header declares its
   tag first, and write_tuples defines it once every struct stands.
   DESIGN: the header writes one struct per distinct tuple of an
   exported signature, because C has no anonymous struct that two
   translation units agree on. A `?T` of a value is the struct of the
   value and a `bool`, `value` and `has`, one per T. What an element holds
   by value is written before it, so the definition stands complete. */
static void tuple_view(struct text *out, const struct type *t,
                       const struct interface *const *ifaces, size_t count,
                       struct emitted *done)
{
    struct text tag = {0};
    struct text written = {0};
    size_t i;

    if (entry_of(done, t)->begun) {
        return;
    }
    if (holds_begun(t, done)) {
        if (!entry_of(done, t)->named) {
            entry_of(done, t)->named = true;
            tuple_c_name(&tag, t);
            text_appendf(out, "struct %s;\n\n", text_cstr(&tag));
            text_free(&tag);
        }
        return;
    }
    entry_of(done, t)->begun = true;
    for (i = 0; i < t->field_count; i++) {
        emit_uses(out, t->fields[i].type, ifaces, count, done);
    }
    for (i = 0; i < t->field_count; i++) {
        declare_named(out, t->fields[i].type, t, done);
    }
    tuple_c_name(&tag, t);
    types_name(&written, t);
    text_appendf(out, "/* The %s %s. */\nstruct %s {\n",
                 t->kind == TYPE_OPTIONAL ? "optional value" : "tuple",
                 text_cstr(&written), text_cstr(&tag));
    for (i = 0; i < t->field_count; i++) {
        struct text field = {0};
        struct text buffer = {0};
        c_name(&buffer, &t->fields[i].name);
        text_append(out, "    ");
        declaration(&field, t->fields[i].type, text_cstr(&buffer), t);
        text_appendf(out, "%s;\n", text_cstr(&field));
        text_free(&field);
        text_free(&buffer);
    }
    text_append(out, "};\n\n");
    text_free(&written);
    text_free(&tag);
}

/* Every tuple that type t names, the ones inside it included. */
static void emit_tuples(struct text *out, const struct type *t,
                        const struct interface *const *ifaces, size_t count,
                        struct emitted *done)
{
    size_t i;

    if (t == NULL) {
        return;
    }
    switch (t->kind) {
    case TYPE_POINTER:
    case TYPE_ARRAY:
    case TYPE_SLICE:
        emit_tuples(out, t->element, ifaces, count, done);
        return;
    case TYPE_OPTIONAL:
        emit_tuples(out, t->element, ifaces, count, done);
        tuple_view(out, t, ifaces, count, done);
        return;
    case TYPE_FN:
        for (i = 0; i < t->param_count; i++) {
            emit_tuples(out, t->params[i], ifaces, count, done);
        }
        emit_tuples(out, t->result, ifaces, count, done);
        return;
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            emit_tuples(out, t->params[i], ifaces, count, done);
        }
        tuple_view(out, t, ifaces, count, done);
        return;
    default:
        return;
    }
}

/* DESIGN: `#pragma pack` caps the alignment of every member, an
   `_Alignas` on one among them, so the align(N) of a packed type stands
   on the type, as ANTI_ALIGNED, which no pack caps. Any other struct
   keeps the `_Alignas` of its first field. */
static bool aligned_on_type(const struct type *t)
{
    return t->align != 0 && t->packed;
}

/* Write the keyword of t, its attribute and a space. */
static void open_aggregate(struct text *out, const char *keyword,
                           const struct type *t)
{
    text_appendf(out, "%s ", keyword);
    if (aligned_on_type(t)) {
        text_appendf(out, "ANTI_ALIGNED(%" PRIu64 ") ", t->align);
    }
}

/* An integer as a C literal that fits its type. The least int64_t has
   no literal of its own, since C reads -9223372036854775808 as the
   negation of a literal past INT64_MAX, so it is written as a sum. An
   unsigned value past INT64_MAX takes `u`. */
static void integer_literal(struct text *out, uint64_t value, bool is_signed)
{
    if (is_signed && value == (uint64_t)INT64_MAX + 1) {
        text_append(out, "(-9223372036854775807 - 1)");
    } else if (is_signed) {
        text_appendf(out, "%" PRId64, (int64_t)value);
    } else {
        text_appendf(out, "%" PRIu64 "%s", value,
                     value > (uint64_t)INT64_MAX ? "u" : "");
    }
}

/* DESIGN: an enum becomes the C enum of its values, named as the type,
   and each value `T_Value`. A field
   or a parameter of the type is its underlying integer, which
   declaration writes, because a C enum has the width of an int. */
static void enum_view(struct text *out, const struct type *t,
                      const struct doc_text *doc)
{
    struct text name = {0};
    bool is_signed = types_is_signed(t->base);
    size_t i;

    if (t->field_count == 0) {
        return;
    }
    c_type_name(&name, t);
    doc_comment(out, doc, "");
    text_appendf(out, "enum %s {\n", text_cstr(&name));
    for (i = 0; i < t->field_count; i++) {
        struct text buffer = {0};
        c_name(&buffer, &t->fields[i].name);
        doc_comment(out, &t->fields[i].doc, "    ");
        text_appendf(out, "    %s_%s = ", text_cstr(&name), text_cstr(&buffer));
        integer_literal(out, t->fields[i].number, is_signed);
        text_append(out, i + 1 < t->field_count ? ",\n" : "\n");
        text_free(&buffer);
    }
    text_append(out, "};\n\n");
    text_free(&name);
}

/* The fields of a struct or union t between its braces. */
static void struct_fields(struct text *out, const struct type *t)
{
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        struct text field = {0};
        struct text buffer = {0};
        c_name(&buffer, &t->fields[i].name);
        doc_comment(out, &t->fields[i].doc, "    ");
        text_append(out, "    ");
        if (i == 0 && t->align != 0 && !aligned_on_type(t)) {
            text_appendf(out, "ANTI_ALIGNAS(%" PRIu64 ") ", t->align);
        }
        declaration(&field, t->fields[i].type,
                    types_field_is_unit_break(&t->fields[i])
                        ? ""
                        : text_cstr(&buffer),
                    t);
        text_append(out, text_cstr(&field));
        if (t->fields[i].bits != 0 ||
            types_field_is_unit_break(&t->fields[i])) {
            text_appendf(out, " : %u", (unsigned)t->fields[i].bits);
        }
        text_append(out, ";\n");
        text_free(&field);
        text_free(&buffer);
    }
}

/* DESIGN: an export struct or union becomes a typedef of the same name.
   packed becomes #pragma pack and align(N) an _Alignas on the first
   field, which C++ spells alignas. */
static void aggregate(struct text *out, const struct symbol *sym,
                      const struct interface *const *ifaces, size_t count,
                      struct emitted *done)
{
    const struct type *t = sym->type;
    const char *kind = t->is_union ? "union" : "struct";
    size_t i;

    if (entry_of(done, t)->begun) {
        return;
    }
    entry_of(done, t)->begun = true;
    if (t->kind == TYPE_ENUM) {
        enum_view(out, t, &sym->doc);
        return;
    }
    for (i = 0; i < t->field_count; i++) {
        emit_uses(out, t->fields[i].type, ifaces, count, done);
    }
    for (i = 0; i < t->field_count; i++) {
        declare_named(out, t->fields[i].type, t, done);
    }
    entry_of(done, t)->named = true;
    entry_of(done, t)->complete = true;
    doc_comment(out, &sym->doc, "");
    if (t->packed) {
        text_append(out, "#pragma pack(push, 1)\n");
    }
    text_append(out, "typedef ");
    open_aggregate(out, kind, t);
    c_type_name(out, t);
    text_append(out, " {\n");
    struct_fields(out, t);
    text_append(out, "} ");
    c_type_name(out, t);
    text_append(out, ";\n");
    if (t->packed) {
        text_append(out, "#pragma pack(pop)\n");
    }
    text_append(out, "\n");
}

/* The doc comment says that a function may fail, because the C signature
   alone does not: `?*Error` and a pointer parameter are one type each. */
static void may_fail_note(struct text *out, const struct symbol *sym,
                          const char *indent)
{
    if (sym->may_fail) {
        text_appendf(out, "%s/* May fail: NULL on success, an error "
                     "otherwise. */\n", indent);
    }
}

/* The prototype of a function of the body of an exported type, with self
   written out as the first parameter. callee is its C name. */
static void member_signature(struct text *out, const struct item *m,
                             const char *callee)
{
    const struct type *t = m->symbol->type;
    struct text inner = {0};
    struct text decl = {0};
    size_t i;

    text_appendf(&inner, "%s(", callee);
    for (i = 0; i < t->param_count; i++) {
        struct text param = {0};
        struct text buffer = {0};
        size_t k = i - (m->has_self ? 1 : 0);
        /* An enum crosses as its integer, which C names in place of the
           enum in every signature, `self` included. The `self` of a struct
           or an enum is a `*T`, which the declaration marks non-null as it
           marks every other `*T`. */
        if (i == 0 && m->has_self) {
            declaration(&param, t->params[0], "self", NULL);
            text_append(&inner, text_cstr(&param));
            text_free(&param);
            continue;
        }
        if (m->symbol->params != NULL && k < m->param_count) {
            c_name(&buffer, &m->symbol->params[k]);
        } else if (m->params != NULL && k < m->param_count) {
            c_name(&buffer, &m->params[k].name);
        } else {
            text_appendf(&buffer, "a%zu", k);
        }
        declaration(&param, t->params[i], text_cstr(&buffer), NULL);
        text_appendf(&inner, "%s%s%s", i > 0 ? ", " : "",
                     owned_note(m->symbol, i), text_cstr(&param));
        text_free(&param);
        text_free(&buffer);
    }
    text_append(&inner, t->param_count == 0 ? "void)" : ")");
    declaration(&decl, t->result, text_cstr(&inner), NULL);
    text_append(out, text_cstr(&decl));
    text_free(&inner);
    text_free(&decl);
}

/* The symbol of the function m of the exported type owner, which the
   library holds, `T_f`. */
static void direct_name(struct text *out, const struct type *owner,
                        const struct item *m)
{
    c_type_name(out, owner);
    text_appendf(out, "_%.*s", (int)m->name.length, m->name.text);
}

static void constant(struct text *out, const struct symbol *sym)
{
    const struct const_value *v = sym->value;
    const struct type *t = sym->type;
    struct text macro = {0};
    size_t i;

    macro_name(&macro, &sym->name);
    doc_comment(out, &sym->doc, "");
    switch (v->kind) {
    case CONST_BOOL:
        text_appendf(out, "#define %.*s %s\n", (int)macro.length, macro.data, v->as.boolean ? "true" : "false");
        break;
    /* DESIGN: infinity and NaN have no literal in C. The header writes
       INFINITY and NAN of <math.h>, which it then includes, as the
       float of the type, with the sign of an infinity. A NaN is written
       as NAN whatever its sign and payload, as antic prints it `nan`. */
    case CONST_FLOAT: {
        struct text digits = {0};
        const char *as_double = t->kind == TYPE_F32 ? "" : "(double)";
        if (isnan(v->as.floating)) {
            text_appendf(out, "#define %.*s (%sNAN)\n", (int)macro.length, macro.data, as_double);
            break;
        }
        if (isinf(v->as.floating)) {
            text_appendf(out, "#define %.*s (%s%sINFINITY)\n",
                         (int)macro.length, macro.data,
                         v->as.floating < 0 ? "-" : "", as_double);
            break;
        }
        /* A whole value gets `.0`, since C reads `2` as an int and refuses
           `2f`. */
        text_appendf(&digits, "%.17g", v->as.floating);
        text_appendf(out, "#define %.*s %s%s%s\n", (int)macro.length, macro.data, text_cstr(&digits),
                     strpbrk(text_cstr(&digits), ".e") == NULL ? ".0" : "",
                     t->kind == TYPE_F32 ? "f" : "");
        text_free(&digits);
        break;
    }
    case CONST_TEXT:
        text_appendf(out, "static const char %.*s[] = \"",
                     (int)macro.length, macro.data);
        for (i = 0; i < v->as.text.length; i++) {
            unsigned char c = (unsigned char)v->as.text.bytes[i];
            if (c == '"' || c == '\\') {
                text_appendf(out, "\\%c", c);
            } else if (c < 0x20 || c >= 0x7f) {
                text_appendf(out, "\\%03o", c);
            } else {
                text_appendf(out, "%c", c);
            }
        }
        text_append(out, "\";\n");
        break;
    default:
        text_appendf(out, "#define %.*s ((%s)", (int)macro.length, macro.data, scalar_name(t));
        integer_literal(out, v->as.integer, types_is_signed(t));
        text_append(out, ")\n");
        break;
    }
    text_free(&macro);
}

/* A prototype names its parameters as the Anti function does. */
static void prototype(struct text *out, const struct symbol *sym)
{
    const struct type *t = sym->type;
    struct text inner = {0};
    struct text decl = {0};
    size_t i;

    doc_comment(out, &sym->doc, "");
    may_fail_note(out, sym, "");
    text_appendf(&inner, "%.*s(", (int)sym->name.length, sym->name.text);
    for (i = 0; i < t->param_count; i++) {
        struct text param = {0};
        struct text name = {0};
        c_name(&name, &sym->params[i]);
        declaration(&param, t->params[i], text_cstr(&name), NULL);
        text_appendf(&inner, "%s%s%s", i > 0 ? ", " : "", owned_note(sym, i),
                     text_cstr(&param));
        text_free(&param);
        text_free(&name);
    }
    text_append(&inner, t->param_count == 0 ? "void)" : ")");
    declaration(&decl, t->result, text_cstr(&inner), NULL);
    text_appendf(out, "%s%s;\n", t->never ? "ANTI_NORETURN " : "",
                 text_cstr(&decl));
    text_free(&inner);
    text_free(&decl);
}

/* The include guard of the header name: the name in capitals, every
   other character but a digit as `_`, and `_H`. */
static void guard_name(struct text *out, const char *name)
{
    size_t i;

    for (i = 0; name[i] != '\0'; i++) {
        char c = name[i];
        text_appendf(out, "%c", (c >= 'a' && c <= 'z') ? (char)(c - 32)
                                : ((c >= 'A' && c <= 'Z') ||
                                   (c >= '0' && c <= '9'))
                                    ? c
                                    : '_');
    }
    text_append(out, "_H");
}

/* Whether an exported constant of the interfaces is a float that is not
   finite, which the header writes with <math.h>. */
static bool needs_math(const struct interface *const *ifaces, size_t count)
{
    size_t i;
    size_t j;

    for (i = 0; i < count; i++) {
        for (j = 0; j < ifaces[i]->item_count; j++) {
            const struct symbol *sym = ifaces[i]->items[j];
            if (sym->exported && sym->kind == SYMBOL_CONST &&
                sym->value->kind == CONST_FLOAT &&
                !isfinite(sym->value->as.floating)) {
                return true;
            }
        }
    }
    return false;
}

/* The comment at the top, the include guard, the headers of C and the
   opening of `extern "C"`. */
static void write_preamble(struct text *out, const char *name,
                           const struct interface *const *ifaces,
                           size_t count, bool bundled)
{
    text_appendf(out, "/* %s.h, the C interface of %s, written by antic.\n"
                      "   Do not edit. A failure that Anti cannot report calls "
                      "abort().%s */\n",
                 name, count > 0 ? ifaces[count - 1]->module : name,
                 bundled ? "\n   The archive holds the Anti runtime. Link only "
                           "one archive\n   with a bundled runtime into a "
                           "program."
                         : "");
    text_append(out, "#ifndef ");
    guard_name(out, name);
    text_append(out, "\n#define ");
    guard_name(out, name);
    text_append(out, "\n\n");
    text_append(out, needs_math(ifaces, count) ? "#include <math.h>\n" : "");
    text_append(out, "#include <stdbool.h>\n"
                     "#include <stddef.h>\n"
                     "#include <stdint.h>\n\n"
                     "#ifdef __cplusplus\n"
                     "#define ANTI_ALIGNAS(n) alignas(n)\n"
                     "extern \"C\" {\n"
                     "#else\n"
                     "#define ANTI_ALIGNAS(n) _Alignas(n)\n"
                     "#endif\n\n");
}

/* The error class, declared once when an exported item names it. A
   C caller passes the pointer on and never reads it. */
static void write_error_class(struct text *out,
                              const struct interface *const *ifaces,
                              size_t count)
{
    size_t i;
    size_t j;

    for (i = 0; i < count; i++) {
        for (j = 0; j < ifaces[i]->item_count; j++) {
            const struct symbol *sym = ifaces[i]->items[j];
            if (sym->exported && item_names_error(sym)) {
                text_append(out,
                    "/* An Anti error. A function that may fail returns a "
                    "pointer to one,\n   or NULL on success. C passes it on "
                    "and never reads its layout. */\n"
                    "struct anti_Error;\n\n");
                return;
            }
        }
    }
}

/* Every tuple that the signature of the function type t names. */
static void signature_tuples(struct text *out, const struct type *t,
                             const struct interface *const *ifaces,
                             size_t count, struct emitted *done)
{
    size_t i;

    for (i = 0; i < t->param_count; i++) {
        emit_tuples(out, t->params[i], ifaces, count, done);
    }
    emit_tuples(out, t->result, ifaces, count, done);
}

/* One struct per distinct tuple of an exported signature, a function of
   the body of an exported type among them, and of a field that tuple_view
   put off, after the aggregates an element may hold by value. */
static void write_tuples(struct text *out,
                         const struct interface *const *ifaces, size_t count,
                         struct emitted *done)
{
    size_t i;
    size_t j;
    size_t k;

    for (i = 0; i < count; i++) {
        for (j = 0; j < ifaces[i]->item_count; j++) {
            const struct symbol *sym = ifaces[i]->items[j];
            const struct type *t = sym->type;
            if (!sym->exported) {
                continue;
            }
            if (sym->kind == SYMBOL_FN) {
                signature_tuples(out, t, ifaces, count, done);
                continue;
            }
            for (k = 0; sym->kind == SYMBOL_STRUCT && t != NULL &&
                        t->kind == TYPE_STRUCT && k < t->field_count;
                 k++) {
                emit_tuples(out, t->fields[k].type, ifaces, count, done);
            }
            for (k = 0; sym->kind == SYMBOL_STRUCT && t != NULL &&
                        k < t->member_count;
                 k++) {
                if (exported_function(t->members[k])) {
                    signature_tuples(out, t->members[k]->symbol->type, ifaces,
                                     count, done);
                }
            }
        }
    }
}

/* Each exported symbol of kind: a constant as constant writes it, and a
   function as its prototype. A blank line follows when any stands. */
static void write_symbols(struct text *out,
                          const struct interface *const *ifaces, size_t count,
                          enum symbol_kind kind)
{
    size_t i;
    size_t j;
    bool any = false;

    for (i = 0; i < count; i++) {
        for (j = 0; j < ifaces[i]->item_count; j++) {
            const struct symbol *sym = ifaces[i]->items[j];
            if (sym->exported && sym->kind == kind) {
                if (kind == SYMBOL_CONST) {
                    constant(out, sym);
                } else {
                    prototype(out, sym);
                }
                any = true;
            }
        }
    }
    text_append(out, any ? "\n" : "");
}

/* DESIGN: an exported struct or enum writes one prototype per public
   function of its body after the functions of the module. Its symbol is
   `<Type>_<fn>`, and a function with `self` takes a pointer to the type
   first, as C passes it. A function of a union is refused before the
   header, and so is `export` before a class. */
static void write_body_functions(struct text *out,
                                 const struct interface *const *ifaces,
                                 size_t count)
{
    bool any = false;
    size_t i;
    size_t j;
    size_t k;

    for (i = 0; i < count; i++) {
        for (j = 0; j < ifaces[i]->item_count; j++) {
            const struct symbol *sym = ifaces[i]->items[j];
            const struct type *t = sym->type;
            if (!sym->exported || sym->kind != SYMBOL_STRUCT || t == NULL ||
                (t->kind != TYPE_STRUCT && t->kind != TYPE_ENUM)) {
                continue;
            }
            for (k = 0; k < t->member_count; k++) {
                const struct item *m = t->members[k];
                struct text callee = {0};
                if (!exported_function(m)) {
                    continue;
                }
                direct_name(&callee, t, m);
                doc_comment(out, &m->doc, "");
                may_fail_note(out, m->symbol, "");
                member_signature(out, m, text_cstr(&callee));
                text_append(out, ";\n");
                text_free(&callee);
                any = true;
            }
        }
    }
    text_append(out, any ? "\n" : "");
}

void header_write(struct text *out, const char *name,
                  const struct interface *const *ifaces, size_t count,
                  bool bundled)
{
    struct emitted done = {0};
    struct text body = {0};
    size_t i;
    size_t j;

    macro_ifaces = ifaces;
    macro_iface_count = count;
    write_preamble(out, name, ifaces, count, bundled);
    write_error_class(&body, ifaces, count);
    for (i = 0; i < count; i++) {
        for (j = 0; j < ifaces[i]->item_count; j++) {
            const struct symbol *sym = ifaces[i]->items[j];
            if (sym->exported && sym->kind == SYMBOL_STRUCT) {
                aggregate(&body, sym, ifaces, count, &done);
            }
        }
    }
    write_tuples(&body, ifaces, count, &done);
    write_symbols(&body, ifaces, count, SYMBOL_CONST);
    write_symbols(&body, ifaces, count, SYMBOL_FN);
    write_body_functions(&body, ifaces, count);
    /* DESIGN: a function that returns `never` is `_Noreturn` in C and
       `[[noreturn]]` in C++, which has no `_Noreturn`, by T116. The
       macro is defined in a header that names it alone, as the
       alignment of a type, see aligned_on_type, is. */
    if (strstr(text_cstr(&body), "ANTI_NORETURN ") != NULL) {
        text_append(out, "#ifdef __cplusplus\n"
                         "#define ANTI_NORETURN [[noreturn]]\n"
                         "#else\n"
                         "#define ANTI_NORETURN _Noreturn\n"
                         "#endif\n\n");
    }
    if (strstr(text_cstr(&body), "ANTI_ALIGNED(") != NULL) {
        text_append(out, "#if defined(_MSC_VER) && !defined(__clang__)\n"
                         "#define ANTI_ALIGNED(n) __declspec(align(n))\n"
                         "#else\n"
                         "#define ANTI_ALIGNED(n) __attribute__((aligned(n)))\n"
                         "#endif\n\n");
    }
    text_append(out, text_cstr(&body));
    text_append(out, "#ifdef __cplusplus\n}\n#endif\n\n#endif\n");
    text_free(&body);
    free(done.items);
    macro_ifaces = NULL;
    macro_iface_count = 0;
}
