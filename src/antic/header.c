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

/* The keywords of C11, C17 and C23, by 6.4.1, and of C++17 and C++20, by
   [lex.key]. DESIGN: C and C++ both read the header, under the standard its
   user picks, so a word that one of them reserves is no name of it. */
static const char *const keywords[] = {
    "_Alignas", "_Alignof", "_Atomic", "_BitInt", "_Bool", "_Complex",
    "_Decimal128", "_Decimal32", "_Decimal64", "_Generic", "_Imaginary",
    "_Noreturn", "_Static_assert", "_Thread_local", "alignas", "alignof",
    "and", "and_eq", "asm", "auto", "bitand", "bitor", "bool", "break", "case",
    "catch", "char", "char16_t", "char32_t", "char8_t", "class", "co_await",
    "co_return", "co_yield", "compl", "concept", "const", "const_cast",
    "consteval", "constexpr", "constinit", "continue", "decltype", "default",
    "delete", "do", "double", "dynamic_cast", "else", "enum", "explicit",
    "export", "extern", "false", "float", "for", "friend", "goto", "if",
    "inline", "int", "long", "mutable", "namespace", "new", "noexcept", "not",
    "not_eq", "nullptr", "offsetof", "operator", "or", "or_eq", "private",
    "protected", "public", "register", "reinterpret_cast", "requires",
    "restrict", "return", "short", "signed", "sizeof", "static",
    "static_assert", "static_cast", "struct", "switch", "template", "this",
    "thread_local", "throw", "true", "try", "typedef", "typeid", "typename",
    "typeof", "typeof_unqual", "union", "unsigned", "using", "virtual", "void",
    "volatile", "wchar_t", "while", "xor", "xor_eq"};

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

bool header_is_macro(const struct name *name)
{
    return name_among(name, macro_names,
                      sizeof macro_names / sizeof *macro_names);
}

/* DESIGN: antic keeps the names that it and its runtime define for C, and
   leaves every other name that starts with `anti_` to the user: the notice
   and the entry of a program, the symbols of the runtime, the methods of
   `Object`, the tag of the error class and the tags of the `?T`. A method
   of `Object` may join the list of the runtime, so `anti_lang_` is a prefix
   as `anti_rt_` is. */
bool header_is_antic_name(const struct name *name)
{
    static const char *const whole[] = {"anti_licenses", "anti_main",
                                        "anti_Error"};
    static const char *const prefixes[] = {"anti_rt_", "anti_lang_",
                                           "anti_opt_"};
    size_t i;

    for (i = 0; i < sizeof prefixes / sizeof *prefixes; i++) {
        size_t n = strlen(prefixes[i]);
        if (name->length > n && memcmp(name->text, prefixes[i], n) == 0) {
            return true;
        }
    }
    return name_among(name, whole, sizeof whole / sizeof *whole);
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
           header_is_macro(name);
}

/* DESIGN: an export constant of a number or a bool is a macro of the
   header, which the preprocessor puts in place of every later word of its
   name. The header write keeps the interfaces it writes here, so a name of
   a parameter, a field or a type that a macro has gets a trailing _, by
   T341 of docs/audit/tests-findings.md and item 7 of "Answers of
   2026-11-19" in docs/decisions.md. header_write, header_names_make and
   header_inner_name set them for one call each and set both back to none
   at its end. */
static const struct interface *const *macro_ifaces;
static size_t macro_iface_count;

/* Whether the constant sym is a macro of the header. One of type `str` is
   an array of C, and every other one a macro. */
static bool is_macro(const struct symbol *sym)
{
    return sym->type != NULL && sym->type->kind != TYPE_STR;
}

/* Whether an export constant that is a macro has the Anti name name. */
static bool named_as_constant(const struct name *name)
{
    size_t i;
    size_t j;

    for (i = 0; i < macro_iface_count; i++) {
        for (j = 0; j < macro_ifaces[i]->item_count; j++) {
            const struct symbol *sym = macro_ifaces[i]->items[j];
            if (sym->exported && sym->kind == SYMBOL_CONST &&
                is_macro(sym) &&
                sym->name.length == name->length &&
                memcmp(sym->name.text, name->text, name->length) == 0) {
                return true;
            }
        }
    }
    return false;
}

/* A constant of the header is no reason to rename the item, since the
   checker refuses two items of one C name. */
static void item_name(struct text *out, const struct name *name)
{
    text_appendf(out, "%.*s%s", (int)name->length, name->text,
                 reserved(name) ? "_" : "");
}

/* Append the C name of a type. DESIGN: a type `module` gets a trailing _ as
   well. C++20 reserves the word nowhere else, but it reads a line that
   starts with it as a module declaration, and the header starts the
   declaration of a function with the type of its result. */
static void type_item_name(struct text *out, const struct name *name)
{
    static const char *const words[] = {"module"};

    item_name(out, name);
    if (name_among(name, words, sizeof words / sizeof *words)) {
        text_append(out, "_");
    }
}

/* DESIGN: the header keeps the Anti name of a parameter, a field, a
   constant, a type and a value. A name that C or C++ reserves gets a
   trailing _, as default_, by "The C view" of docs/anti-object-model.md and
   item 6 of "Answers of 2026-11-19" in docs/decisions.md, and so does the
   name of a macro of the header. c_name writes the two parts of the name of
   a value. */
static void c_name(struct text *out, const struct name *name)
{
    text_appendf(out, "%.*s%s", (int)name->length, name->text,
                 reserved(name) || named_as_constant(name) ? "_" : "");
}

/* Whether the C text code is the macro of an export constant, as the header
   writes it. */
static bool is_constant_macro(const struct text *code)
{
    size_t i;
    size_t j;

    for (i = 0; i < macro_iface_count; i++) {
        for (j = 0; j < macro_ifaces[i]->item_count; j++) {
            const struct symbol *sym = macro_ifaces[i]->items[j];
            struct text macro = {0};
            bool same;
            if (!sym->exported || sym->kind != SYMBOL_CONST ||
                !is_macro(sym)) {
                continue;
            }
            item_name(&macro, &sym->name);
            same = macro.length == code->length &&
                   memcmp(macro.data, code->data, code->length) == 0;
            text_free(&macro);
            if (same) {
                return true;
            }
        }
    }
    return false;
}

/* Append the C name of a parameter or a field: the name, with a trailing
   `_` if C or C++ reserves it, and one more while a constant has it. */
static void inner_name(struct text *out, const struct name *name)
{
    struct text made = {0};

    item_name(&made, name);
    while (is_constant_macro(&made)) {
        text_append(&made, "_");
    }
    text_append(out, text_cstr(&made));
    text_free(&made);
}

/* DESIGN: a `may fail` function has a last parameter that the source does
   not write, the pointer that takes the result. Its name is ours, so it
   gives way to the count names of the user with a trailing `_`. */
static void out_pointer_name(struct text *out, const char *base,
                             const struct name *names, size_t count)
{
    struct text made = {0};
    bool taken = true;
    size_t i;

    text_append(&made, base);
    while (taken) {
        taken = is_constant_macro(&made);
        for (i = 0; i < count && !taken; i++) {
            struct text user = {0};
            inner_name(&user, &names[i]);
            taken = user.length == made.length &&
                    memcmp(user.data, made.data, made.length) == 0;
            text_free(&user);
        }
        if (taken) {
            text_append(&made, "_");
        }
    }
    text_append(out, text_cstr(&made));
    text_free(&made);
}

/* DESIGN: a value is `<Enum>_<value>`, each part as c_name writes it. The
   two may join to a keyword or to a macro of the header, as
   `thread.local` does, and the whole then gets the trailing _ of `P-11`
   of docs/v2-spec.md. The checker refuses one that a header of C
   defines. */
static void value_name(struct text *out, const struct name *type,
                       const struct name *value)
{
    struct text whole = {0};
    struct name joined;

    c_name(&whole, type);
    text_append(&whole, "_");
    c_name(&whole, value);
    joined.text = text_cstr(&whole);
    joined.length = whole.length;
    text_append(out, joined.text);
    if (header_is_keyword(&joined) || header_is_macro(&joined)) {
        text_append(out, "_");
    }
    text_free(&whole);
}

/* DESIGN: `anti.lang.Error` crosses to C as `struct anti_Error *`, the
   type the object model gives the generated helpers. C never reads the
   layout, so the header declares the tag and nothing else. */

/* Whether m, of the body of an exported type, is a function that the
   header declares: every public one that is no hook. A library file holds
   `pub` for m and no `exported`, which sema_declare.c sets from the same
   two for a type of the module itself. */
static bool exported_function(const struct item *m)
{
    return m->kind == ITEM_FN && m->pub && !m->is_operator &&
           m->symbol != NULL && m->symbol->type != NULL &&
           m->symbol->type->kind == TYPE_FN;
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
        for (i = 0; i < t->param_count; i++) {
            if (type_names_error(t->params[i])) {
                return true;
            }
        }
        return type_names_error(t->result);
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
static void element_c_name(struct text *out, const struct type *t);

/* DESIGN: a `?T` of a value has no name of its own, so the header makes one
   from its T: `?int` becomes `anti_opt_int`. Two `?T` of one T are one type,
   so one name stands for one type. A pointer writes `ptr_` before what it
   points at and a nullable pointer `optr_`, an array its length, and a `?T`
   inside `opt_`. A function writes `fn`, its parameters, `to` and its result,
   and ends with `_end`: `fn_int_to_bool_end`. A user type writes the count of
   the bytes of its C name before it, so `?S` of a struct named `slice_int` is
   `anti_opt_9slice_int`, by T342 of docs/audit/tests-findings.md and 4 of
   "Answers of 2026-11-20" in docs/decisions.md. A built-in type keeps its
   name. */
static void optional_c_name(struct text *out, const struct type *t)
{
    text_append(out, "anti_");
    element_c_name(out, t);
}

/* The part of optional_c_name that t writes, t a part of a `?T`. */
static void element_c_name(struct text *out, const struct type *t)
{
    size_t i;

    switch (t->kind) {
    case TYPE_POINTER:
        text_append(out, t->nullable ? "optr_" : "ptr_");
        element_c_name(out, t->element);
        return;
    case TYPE_ARRAY:
        text_appendf(out, "a%" PRIu64 "_", t->length);
        element_c_name(out, t->element);
        return;
    case TYPE_FN:
        text_append(out, "fn");
        for (i = 0; i < t->param_count; i++) {
            text_append(out, "_");
            element_c_name(out, t->params[i]);
        }
        text_append(out, "_to_");
        element_c_name(out, t->result);
        text_append(out, "_end");
        return;
    case TYPE_OPTIONAL:
        text_append(out, "opt_");
        element_c_name(out, t->element);
        return;
    case TYPE_STRUCT:
    case TYPE_CLASS:
    case TYPE_ENUM: {
        struct text named = {0};
        c_type_name(&named, t);
        text_appendf(out, "%zu%s", named.length, text_cstr(&named));
        text_free(&named);
        return;
    }
    default:
        types_name(out, t);
        return;
    }
}

/* The C name of a type is its name. */
static void c_type_name(struct text *out, const struct type *t)
{
    type_item_name(out, &t->name);
}

static void declaration(struct text *out, const struct type *t,
                        const char *name, const struct type *owner);

/* The C function pointer name of the function type t. */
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
    text_append(&inner, t->param_count == 0 ? "void)" : ")");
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
    /* DESIGN: a function type of an exported signature or field is a C
       function pointer without a context, by `F-11` and `P-10` of
       docs/v2-spec.md. */
    case TYPE_FN:
        callback(out, t, name, owner);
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
    case TYPE_OPTIONAL:
        text_append(out, "struct ");
        optional_c_name(out, t);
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

/* The entry of t. The list grows, because a signature names any number of
   `?T` and no count of the items bounds them. The next call may move the
   entry. */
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
static void emit_optionals(struct text *out, const struct type *t,
                        const struct interface *const *ifaces, size_t count,
                        struct emitted *done);

/* The export aggregate that type t holds by value, and every `?T` of
   a value it names, emitted first. */
static void emit_uses(struct text *out, const struct type *t,
                      const struct interface *const *ifaces, size_t count,
                      struct emitted *done)
{
    size_t i;
    size_t j;

    emit_optionals(out, t, ifaces, count, done);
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

/* DESIGN: a struct may point at a `?T` that holds the struct by value. C
   needs the `?T` complete after the struct, so the header declares its
   tag first, and write_optionals defines it once every struct stands.
   DESIGN: a `?T` of a value is the struct of the value and a `bool`,
   `value` and `has`, by `T-12` of docs/v2-spec.md. The header writes one
   per T, because C has no anonymous struct that two translation units
   agree on. What the T holds by value is written before it, so the
   definition stands complete. */
static void optional_view(struct text *out, const struct type *t,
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
            optional_c_name(&tag, t);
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
    optional_c_name(&tag, t);
    types_name(&written, t);
    text_appendf(out, "/* The optional value %s. */\nstruct %s {\n",
                 text_cstr(&written), text_cstr(&tag));
    for (i = 0; i < t->field_count; i++) {
        struct text field = {0};
        struct text buffer = {0};
        inner_name(&buffer, &t->fields[i].name);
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

/* Every `?T` of a value that type t names, the ones inside it included. */
static void emit_optionals(struct text *out, const struct type *t,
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
        emit_optionals(out, t->element, ifaces, count, done);
        return;
    case TYPE_OPTIONAL:
        emit_optionals(out, t->element, ifaces, count, done);
        optional_view(out, t, ifaces, count, done);
        return;
    case TYPE_FN:
        for (i = 0; i < t->param_count; i++) {
            emit_optionals(out, t->params[i], ifaces, count, done);
        }
        emit_optionals(out, t->result, ifaces, count, done);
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
        value_name(&buffer, &t->name, &t->fields[i].name);
        doc_comment(out, &t->fields[i].doc, "    ");
        text_appendf(out, "    %s = ", text_cstr(&buffer));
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
        inner_name(&buffer, &t->fields[i].name);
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
    struct name *names = alloc_zeroed(m->param_count + 1, sizeof *names);
    size_t count = 0;               /* the parameters whose name is known */
    size_t i;

    for (; (m->symbol->params != NULL || m->params != NULL) &&
           count < m->param_count;
         count++) {
        names[count] = m->symbol->params != NULL ? m->symbol->params[count]
                                                 : m->params[count].name;
    }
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
        if (k < count) {
            inner_name(&buffer, &names[k]);
        } else {
            struct text base = {0};
            text_appendf(&base, "a%zu", k);
            out_pointer_name(&buffer, text_cstr(&base), names, count);
            text_free(&base);
        }
        declaration(&param, t->params[i], text_cstr(&buffer), NULL);
        text_appendf(&inner, "%s%s", i > 0 ? ", " : "", text_cstr(&param));
        text_free(&param);
        text_free(&buffer);
    }
    text_append(&inner, t->param_count == 0 ? "void)" : ")");
    declaration(&decl, t->result, text_cstr(&inner), NULL);
    text_append(out, text_cstr(&decl));
    free(names);
    text_free(&inner);
    text_free(&decl);
}

/* The symbol of the function m of the exported type owner, which the
   library holds, `T_f`. The type takes no `_` of c_name here, since the
   symbol has none. */
static void direct_name(struct text *out, const struct type *owner,
                        const struct item *m)
{
    text_appendf(out, "%.*s_%.*s", (int)owner->name.length, owner->name.text,
                 (int)m->name.length, m->name.text);
}

static void constant(struct text *out, const struct symbol *sym)
{
    const struct const_value *v = sym->value;
    const struct type *t = sym->type;
    struct text macro = {0};
    size_t i;

    item_name(&macro, &sym->name);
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
        if (t->has_out && i == t->param_count - 1) {
            out_pointer_name(&name, "out", sym->params, i);
        } else {
            inner_name(&name, &sym->params[i]);
        }
        declaration(&param, t->params[i], text_cstr(&name), NULL);
        text_appendf(&inner, "%s%s", i > 0 ? ", " : "", text_cstr(&param));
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

/* Whether c may stand in a name of C. */
static bool is_word_byte(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

/* Whether the C text code holds word outside its comments and strings. */
static bool code_has_word(const char *code, const struct text *word)
{
    const char *p = code;

    while (*p != '\0') {
        size_t n = 0;
        if (p[0] == '/' && p[1] == '*') {
            const char *end = strstr(p + 2, "*/");
            p = end != NULL ? end + 2 : p + strlen(p);
        } else if (*p == '"') {
            for (p++; *p != '\0' && *p != '"'; p++) {
                p += *p == '\\' && p[1] != '\0';
            }
            p += *p == '"';
        } else if (is_word_byte(*p)) {
            while (is_word_byte(p[n])) {
                n++;
            }
            if (n == word->length && memcmp(p, word->data, n) == 0) {
                return true;
            }
            p += n;
        } else {
            p++;
        }
    }
    return false;
}

/* The include guard of the header name: the name in capitals, every
   other character but a digit as `_`, and `_H`.

   DESIGN: the include guard is an empty macro. An item, a value,
   a field or a parameter of body may have that name, and the preprocessor
   would take it away. The guard is ours, so it gives way with a trailing
   `_`. No item is refused for it, since its name comes from the file name
   of the library, and every other header keeps its guard. */
static void guard_name(struct text *out, const char *name,
                       const char *body)
{
    size_t i;

    /* DESIGN: no name of C starts with a digit, and one that starts with `_`
       is reserved for the file scope, so `3d` gives `LIB3D_H`. */
    if (name[0] >= '0' && name[0] <= '9') {
        text_append(out, "LIB");
    }
    for (i = 0; name[i] != '\0'; i++) {
        char c = name[i];
        text_appendf(out, "%c", (c >= 'a' && c <= 'z') ? (char)(c - 32)
                                : ((c >= 'A' && c <= 'Z') ||
                                   (c >= '0' && c <= '9'))
                                    ? c
                                    : '_');
    }
    text_append(out, "_H");
    while (code_has_word(body, out)) {
        text_append(out, "_");
    }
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
   opening of `extern "C"`, before the declarations of body. */
static void write_preamble(struct text *out, const char *name,
                           const char *body,
                           const struct interface *const *ifaces,
                           size_t count)
{
    struct text guard = {0};

    text_appendf(out, "/* %s.h, the C interface of %s, written by antic.\n"
                      "   Do not edit. A failure that Anti cannot report calls "
                      "abort(). */\n",
                 name, count > 0 ? ifaces[count - 1]->module : name);
    guard_name(&guard, name, body);
    text_appendf(out, "#ifndef %s\n#define %s\n\n", text_cstr(&guard),
                 text_cstr(&guard));
    text_free(&guard);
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

/* Every `?T` of a value that the signature of the function type t names. */
static void signature_optionals(struct text *out, const struct type *t,
                             const struct interface *const *ifaces,
                             size_t count, struct emitted *done)
{
    size_t i;

    for (i = 0; i < t->param_count; i++) {
        emit_optionals(out, t->params[i], ifaces, count, done);
    }
    emit_optionals(out, t->result, ifaces, count, done);
}

/* One struct per distinct `?T` of an exported signature, a function of
   the body of an exported type among them, and of a field that
   optional_view put off, after the aggregates a T may hold by value. */
static void write_optionals(struct text *out,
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
                signature_optionals(out, t, ifaces, count, done);
                continue;
            }
            for (k = 0; sym->kind == SYMBOL_STRUCT && t != NULL &&
                        t->kind == TYPE_STRUCT && k < t->field_count;
                 k++) {
                emit_optionals(out, t->fields[k].type, ifaces, count, done);
            }
            for (k = 0; sym->kind == SYMBOL_STRUCT && t != NULL &&
                        k < t->member_count;
                 k++) {
                if (exported_function(t->members[k])) {
                    signature_optionals(out, t->members[k]->symbol->type, ifaces,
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
                  const struct interface *const *ifaces, size_t count)
{
    struct emitted done = {0};
    struct text body = {0};
    size_t i;
    size_t j;

    macro_ifaces = ifaces;
    macro_iface_count = count;
    write_error_class(&body, ifaces, count);
    for (i = 0; i < count; i++) {
        for (j = 0; j < ifaces[i]->item_count; j++) {
            const struct symbol *sym = ifaces[i]->items[j];
            if (sym->exported && sym->kind == SYMBOL_STRUCT) {
                aggregate(&body, sym, ifaces, count, &done);
            }
        }
    }
    write_optionals(&body, ifaces, count, &done);
    write_symbols(&body, ifaces, count, SYMBOL_CONST);
    write_symbols(&body, ifaces, count, SYMBOL_FN);
    write_body_functions(&body, ifaces, count);
    write_preamble(out, name, text_cstr(&body), ifaces, count);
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

/* Append an empty name to names. */
static struct header_name *add_name(struct header_names *names)
{
    struct header_name *n;

    names->items = alloc_grow(names->items, &names->capacity, names->count,
                              sizeof *names->items);
    n = &names->items[names->count++];
    memset(n, 0, sizeof *n);
    return n;
}

/* Append the names of the exported type of sym below its own: the values
   of an enum and the public functions of the body. */
static void add_body_names(struct header_names *names,
                           const struct symbol *sym,
                           const struct interface *home)
{
    const struct type *t = sym->type;
    size_t i;

    for (i = 0; t->kind == TYPE_ENUM && i < t->field_count; i++) {
        struct header_name *n = add_name(names);
        value_name(&n->c, &t->name, &t->fields[i].name);
        n->form = HEADER_VALUE;
        n->space = HEADER_ORDINARY;
        n->sym = sym;
        n->owner = &t->name;
        n->name = &t->fields[i].name;
        n->pos = t->fields[i].pos;
        n->home = home;
    }
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        struct header_name *n;
        if (!exported_function(m)) {
            continue;
        }
        n = add_name(names);
        direct_name(&n->c, t, m);
        n->form = HEADER_BODY_FN;
        n->space = HEADER_ORDINARY;
        n->sym = sym;
        n->owner = &t->name;
        n->name = &m->name;
        n->pos = m->name_pos;
        n->home = home;
    }
}

/* DESIGN: the one list of the names of the file scope. The checker refuses
   a name that stands in it twice, and the functions that make the names
   here are those that write them, under the same interfaces. The checker
   once worked out the names by itself, and it missed the `_` that a value
   of an enum gets beside a constant of its name, T1432 of
   docs/audit/tests-findings.md. */
void header_names_make(struct header_names *out,
                       const struct interface *const *ifaces, size_t count)
{
    size_t i;
    size_t j;

    memset(out, 0, sizeof *out);
    out->ifaces = ifaces;
    out->iface_count = count;
    macro_ifaces = ifaces;
    macro_iface_count = count;
    for (i = 0; i < count; i++) {
        for (j = 0; j < ifaces[i]->item_count; j++) {
            const struct symbol *sym = ifaces[i]->items[j];
            const struct type *t = sym->type;
            bool type = sym->kind == SYMBOL_STRUCT && t != NULL &&
                        (t->kind == TYPE_STRUCT || t->kind == TYPE_ENUM);
            struct header_name *n;
            if (!sym->exported || (!type && sym->kind != SYMBOL_FN &&
                                   sym->kind != SYMBOL_CONST)) {
                continue;
            }
            n = add_name(out);
            if (sym->kind == SYMBOL_FN) {
                text_append_bytes(&n->c, sym->name.text, sym->name.length);
            } else if (type) {
                type_item_name(&n->c, &sym->name);
            } else {
                item_name(&n->c, &sym->name);
            }
            n->form = HEADER_ITEM;
            n->space = type ? (t->kind == TYPE_ENUM ? HEADER_TAG : HEADER_TYPE)
                       : sym->kind == SYMBOL_CONST && is_macro(sym)
                           ? HEADER_MACRO
                           : HEADER_ORDINARY;
            n->sym = sym;
            n->name = &sym->name;
            n->pos = sym->pos;
            n->home = ifaces[i];
            if (type) {
                add_body_names(out, sym, ifaces[i]);
            }
        }
    }
    macro_ifaces = NULL;
    macro_iface_count = 0;
}

void header_inner_name(struct text *out, const struct header_names *names,
                       const struct name *name)
{
    macro_ifaces = names->ifaces;
    macro_iface_count = names->iface_count;
    inner_name(out, name);
    macro_ifaces = NULL;
    macro_iface_count = 0;
}

void header_names_free(struct header_names *names)
{
    size_t i;

    for (i = 0; i < names->count; i++) {
        text_free(&names->items[i].c);
    }
    free(names->items);
    memset(names, 0, sizeof *names);
}
