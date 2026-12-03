/* The page of `anti doc`, built from the public interface of a library
   file. antic.h holds the records and the DESIGN of the split: anti
   renders them and reads nothing of the checker. */

#include "antic.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "ast.h"
#include "driver.h"
#include "sema.h"
#include "types.h"

/* The bits of enum types_spelling of the item being written. DESIGN: by
   R178 of "Rules of 2026-10-13" a page writes a type as the declaration
   of its item spells it. One type node stands for every name of a type,
   so the item records which names its declaration writes, and the
   library file carries them. A variable of the file, since every writer
   of a signature reads it, and anti writes one page at a time. */
static unsigned spelled_now;
/* The records of the types of other modules that the same declaration
   spells with their module, by 1 of "Answers of 2026-11-23". */
static const struct type_spelling *quals_now;
static size_t qual_count_now;

/* DESIGN: a page writes a declaration as the source writes it, where the
   `own` of an owned function value stands before the name, `own f:` and
   `keep own f:`. The type after the colon then leaves it out, while the
   name of the type in a message says `own fn(...)`, by T177 of
   docs/audit/tests-findings.md. */
static void doc_type_name(struct text *out, const struct type *t)
{
    if (t != NULL && t->kind == TYPE_FN && t->owned) {
        struct type bare = *t;
        bare.owned = false;
        types_name_doc(out, &bare, spelled_now, quals_now, qual_count_now);
        return;
    }
    types_name_doc(out, t, spelled_now, quals_now, qual_count_now);
}

static struct doc_entry *entry_add(struct doc_entry **list, size_t *count,
                                   size_t *capacity)
{
    struct doc_entry *one;

    *list = alloc_grow(*list, capacity, *count + 1, sizeof **list);
    one = &(*list)[(*count)++];
    memset(one, 0, sizeof *one);
    return one;
}

static void entry_free(struct doc_entry *e)
{
    size_t i;

    for (i = 0; i < e->field_count; i++) {
        entry_free(&e->fields[i]);
    }
    for (i = 0; i < e->member_count; i++) {
        entry_free(&e->members[i]);
    }
    free(e->fields);
    free(e->members);
    text_free(&e->signature);
    text_free(&e->name);
    text_free(&e->doc);
    text_free(&e->copy_of_module);
    text_free(&e->copy_of);
}

void antic_doc_page_free(struct doc_page *page)
{
    size_t i;

    for (i = 0; i < page->item_count; i++) {
        entry_free(&page->items[i]);
    }
    for (i = 0; i < page->name_count; i++) {
        text_free(&page->names[i]);
    }
    for (i = 0; i < page->import_count; i++) {
        text_free(&page->imports[i]);
    }
    free(page->items);
    free(page->names);
    free(page->imports);
    text_free(&page->module);
    text_free(&page->doc);
    memset(page, 0, sizeof *page);
}

/* A copy of a doc text of the module, which the page outlives. */
static void doc_copy(struct text *out, const struct doc_text *doc)
{
    if (doc->text != NULL && doc->length > 0) {
        text_append_bytes(out, doc->text, doc->length);
    }
}

/* Signatures */

static bool name_is(const struct name *n, const char *s)
{
    return n->length == strlen(s) && memcmp(n->text, s, n->length) == 0;
}

/* The result a declaration wrote. A `may fail` function returns `?*Error`
   and writes its result through the out pointer, so the result of the
   declaration is what that pointer points at. */
static const struct type *declared_result(const struct type *t)
{
    if (t->may_fail) {
        return t->has_out && t->param_count > 0
                   ? t->params[t->param_count - 1]->element
                   : NULL;
    }
    return t->result != NULL && t->result->kind != TYPE_VOID ? t->result
                                                             : NULL;
}

/* The parameters of the type without the out pointer of `may fail`, with
   `self` among them where the function takes it. */
static size_t declared_params(const struct type *t)
{
    return t->may_fail && t->has_out && t->param_count > 0
               ? t->param_count - 1
               : t->param_count;
}

/* Whether keyword declares a function of C, whose parameters of function
   type are C function pointers without a mark. */
static bool c_function(const char *keyword)
{
    return strstr(keyword, "extern") != NULL;
}

/* DESIGN: a generic shows its type parameters after its name, each with
   its constraints as the declaration wrote them, `<T: lt + eq, N: int>`.
   The library file carries them in the public interface. */
static void constraint_list(struct text *out, const struct constraint_ref *refs,
                            size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        text_append(out, i > 0 ? " + " : "");
        if (refs[i].module.length > 0) {
            text_appendf(out, "%.*s.", (int)refs[i].module.length,
                         refs[i].module.text);
        }
        text_appendf(out, "%.*s", (int)refs[i].name.length, refs[i].name.text);
    }
}

static void type_param(struct text *out, const struct type_param *p)
{
    text_appendf(out, "%.*s", (int)p->name.length, p->name.text);
    if (p->constant) {
        text_append(out, ": int");
    } else if (p->constraint_count > 0) {
        text_append(out, ": ");
        constraint_list(out, p->constraints, p->constraint_count);
    }
}

/* The parameters of a generic function. */
static void fn_params(struct text *out, const struct item *it)
{
    size_t i;

    if (it == NULL || it->type_param_count == 0) {
        return;
    }
    text_append(out, "<");
    for (i = 0; i < it->type_param_count; i++) {
        text_append(out, i > 0 ? ", " : "");
        type_param(out, &it->type_params[i]);
    }
    text_append(out, ">");
}

/* The parameters of a generic struct, class or variant. */
static void type_params(struct text *out, const struct type *t)
{
    size_t i;

    if (t->type_param_count == 0) {
        return;
    }
    text_append(out, "<");
    for (i = 0; i < t->type_param_count; i++) {
        text_append(out, i > 0 ? ", " : "");
        if (t->type_params[i]->param != NULL) {
            type_param(out, t->type_params[i]->param);
        }
    }
    text_append(out, ">");
}

/* One function a page shows: the words before its form word, the form
   word, the name, the generic that declares it or NULL, its type, the
   names of its parameters or NULL, how many of them follow self, whether
   it takes self and whether it is variadic. */
struct fn_shown {
    const char *lead;
    const char *keyword;
    const struct name *name;
    const struct item *generic;
    const struct type *type;
    const struct name *params;
    size_t param_count;
    bool self;
    bool variadic;
};

/* DESIGN: a signature carries the visibility, the form word and the name
   of the function, the name, the mark and the type of every parameter,
   the result and `may fail`. It carries no default value, no `own` and no
   body. The library file keeps the first set for every function and the
   rest for some. */
static void fn_signature(struct text *out, const struct fn_shown *f)
{
    const struct type *result = declared_result(f->type);
    size_t first = f->self ? 1 : 0;
    size_t i;

    text_appendf(out, "%s%s %.*s", f->lead, f->keyword, (int)f->name->length,
                 f->name->text);
    fn_params(out, f->generic);
    text_append(out, "(");
    if (f->self) {
        text_append(out, "self");
    }
    for (i = 0; i < f->param_count && first + i < f->type->param_count; i++) {
        const struct type *p = f->type->params[first + i];
        text_append(out, i > 0 || f->self ? ", " : "");
        /* A parameter of function type carries its mark in its type. An
           `extern fn` takes C function pointers alone and writes none. */
        if (p->kind == TYPE_FN && !p->bound && !c_function(f->keyword)) {
            text_append(out, p->owned        ? "keep own "
                             : !p->context   ? "keep "
                             : p->concurrent ? "concurrent "
                                             : "");
        }
        /* `lent` stands before the name, as the declaration writes it. */
        if (types_is_lent(p) && f->params != NULL &&
            f->params[i].length > 0) {
            struct type bare = *p;
            bare.lent = false;
            text_appendf(out, "lent %.*s: ", (int)f->params[i].length,
                         f->params[i].text);
            doc_type_name(out, &bare);
            continue;
        }
        if (f->params != NULL && f->params[i].length > 0) {
            text_appendf(out, "%.*s: ", (int)f->params[i].length,
                         f->params[i].text);
        }
        doc_type_name(out, p);
    }
    if (f->variadic) {
        text_append(out, f->param_count > 0 || f->self ? ", ..." : "...");
    }
    text_append(out, ")");
    if (f->type->never) {
        text_append(out, " -> never");
    }
    if (result != NULL) {
        text_append(out, " -> ");
        doc_type_name(out, result);
    }
    if (f->type->may_fail) {
        text_append(out, " may fail");
    }
}

/* The digits of the float value, the fewest that give back the value at
   the width of its type, as an Anti literal writes them: with a `.`,
   which printf leaves out of a whole value and of `1e+20`. A value that
   is not finite has no literal and gives false. By T410 of
   docs/audit/tests-findings.md, `%g` wrote six digits. */
static bool float_literal(struct text *out, double value, bool narrow)
{
    char digits[64];
    const char *e;
    int precision;

    if (!isfinite(value)) {
        return false;
    }
    for (precision = 1; precision < 17; precision++) {
        double back;
        snprintf(digits, sizeof digits, "%.*g", precision, value);
        back = strtod(digits, NULL);
        if (narrow ? (float)back == (float)value : back == value) {
            break;
        }
    }
    snprintf(digits, sizeof digits, "%.*g", precision, value);
    e = strchr(digits, 'e');
    if (strchr(digits, '.') != NULL) {
        text_append(out, digits);
    } else if (e != NULL) {
        text_appendf(out, "%.*s.0%s", (int)(e - digits), digits, e);
    } else {
        text_appendf(out, "%s.0", digits);
    }
    return true;
}

/* The value of a constant, for the kinds a page can print in one line.
   An array, a struct, a character and a value computed from size_of
   carry none. */
static void const_value(struct text *out, const struct const_value *v)
{
    if (v == NULL) {
        return;
    }
    switch (v->kind) {
    case CONST_INT:
        if (v->type != NULL && !types_is_signed(v->type)) {
            text_appendf(out, " = %" PRIu64, v->as.integer);
        } else {
            text_appendf(out, " = %" PRId64, (int64_t)v->as.integer);
        }
        break;
    case CONST_BOOL:
        text_appendf(out, " = %s", v->as.boolean ? "true" : "false");
        break;
    case CONST_FLOAT: {
        struct text digits = {0};
        if (float_literal(&digits, v->as.floating,
                          v->type != NULL && v->type->kind == TYPE_F32)) {
            text_appendf(out, " = %s", text_cstr(&digits));
        }
        text_free(&digits);
        break;
    }
    case CONST_NULL:
        text_append(out, " = none");
        break;
    default:
        break;
    }
}

/* The declaration of a struct, a union, a class, an enum or a variant. */
static void type_signature(struct text *out, const struct name *name,
                           const struct type *t)
{
    switch (t->kind) {
    case TYPE_ENUM:
        text_appendf(out, "pub enum %.*s", (int)name->length, name->text);
        if (t->base != NULL) {
            text_append(out, ": ");
            doc_type_name(out, t->base);
        }
        break;
    case TYPE_VARIANT:
        text_appendf(out, "pub variant %.*s", (int)name->length, name->text);
        type_params(out, t);
        break;
    case TYPE_CLASS:
        /* `singleton` stands where the header writes it, as `abstract`
           and `final` do, by T411 of docs/audit/tests-findings.md. */
        text_appendf(out, "pub %s%s%s%sclass %.*s",
                     t->has_abstract ? "abstract " : "",
                     t->is_final ? "final " : "",
                     t->is_singleton ? "singleton " : "",
                     t->safety == SAFETY_SYNCHRONIZED ? "synchronized "
                     : t->safety == SAFETY_CONCURRENT ? "concurrent "
                                                      : "",
                     (int)name->length, name->text);
        type_params(out, t);
        /* DESIGN: `anti.lang.Object` is the root of every class chain,
           so naming it after `inherits` says nothing a reader does not
           know. The base of a class that names one is written. */
        if (t->base != NULL && !(name_is(&t->base->module, LANG_MODULE) &&
                                 name_is(&t->base->name, LANG_OBJECT))) {
            text_append(out, " inherits ");
            /* The base stands as the header spells it, by the records of
               the item, by "Answers of 2026-11-23, second set" in
               docs/decisions.md. */
            doc_type_name(out, t->base);
        }
        break;
    default:
        text_append(out, "pub ");
        if (t->packed) {
            text_append(out, "packed ");
        } else if (t->align > 0) {
            text_appendf(out, "align(%" PRIu64 ") ", t->align);
        }
        text_appendf(out, "%s %.*s", t->is_union ? "union" : "struct",
                     (int)name->length, name->text);
        type_params(out, t);
        break;
    }
}

/* The declaration of a field, with the word of its form and its marks.
   The base of a class and its table pointer are no fields a program
   wrote. DESIGN: by 2 of "Answers of 2026-11-23" in docs/decisions.md a
   page writes the two marks `atomic` and `mutable` after `own`. The library
   file carries each of them. */
static bool field_signature(struct text *out, const struct struct_field *f)
{
    if (f->form == FIELD_BASE || f->form == FIELD_TABLE) {
        return false;
    }
    if (f->form == FIELD_USE) {
        text_append(out, "use ");
    } else if (f->form == FIELD_IMPL) {
        text_append(out, "implements ");
    }
    if (f->owned) {
        text_append(out, "own ");
    }
    if (f->writable) {
        text_append(out, "mutable ");
    }
    if (f->atomic) {
        text_append(out, "atomic ");
    }
    text_appendf(out, "%.*s: ", (int)f->name.length, f->name.text);
    doc_type_name(out, f->type);
    if (f->bits > 0) {
        text_appendf(out, " : %u", (unsigned)f->bits);
    }
    return true;
}

/* The cases of a variant, each with the fields it holds. The tag enum
   names them in the order of the declaration. */
static void variant_cases(struct doc_entry *item, const struct type *t)
{
    size_t i;
    size_t j;

    if (t->base == NULL) {
        return;
    }
    for (i = 0; i < t->base->field_count && i < t->param_count; i++) {
        struct doc_entry *one = entry_add(&item->fields, &item->field_count,
                                      &item->field_capacity);
        const struct type *body = t->params[i];
        text_append_bytes(&one->name, t->base->fields[i].name.text,
                          t->base->fields[i].name.length);
        text_appendf(&one->signature, "%.*s",
                     (int)t->base->fields[i].name.length,
                     t->base->fields[i].name.text);
        if (body == NULL || body->field_count == 0) {
            continue;
        }
        text_append(&one->signature, " { ");
        for (j = 0; j < body->field_count; j++) {
            text_appendf(&one->signature, "%s%.*s: ", j > 0 ? ", " : "",
                         (int)body->fields[j].name.length,
                         body->fields[j].name.text);
            doc_type_name(&one->signature, body->fields[j].type);
        }
        text_append(&one->signature, " }");
    }
}

/* The values of an enum, each with the number it stands for. */
static void enum_values(struct doc_entry *item, const struct type *t)
{
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        struct doc_entry *one = entry_add(&item->fields, &item->field_count,
                                      &item->field_capacity);
        text_append_bytes(&one->name, t->fields[i].name.text,
                          t->fields[i].name.length);
        /* A value below zero of a signed base is its number, and the
           pattern of its 64 bits is none, by T409 of
           docs/audit/tests-findings.md. */
        if (t->base != NULL && types_is_signed(t->base)) {
            text_appendf(&one->signature, "%.*s = %" PRId64,
                         (int)t->fields[i].name.length,
                         t->fields[i].name.text,
                         (int64_t)t->fields[i].number);
        } else {
            text_appendf(&one->signature, "%.*s = %" PRIu64,
                         (int)t->fields[i].name.length,
                         t->fields[i].name.text, t->fields[i].number);
        }
        doc_copy(&one->doc, &t->fields[i].doc);
    }
}

/* DESIGN: the constants and the static fields of a body stand first
   among its members, in the order of the body, and its functions follow
   them, by "Answers of 2026-11-17" in docs/decisions.md. Each stands as
   its declaration writes it, and a constant with its value as a constant
   of a module shows it. A library file carries those another module may
   name with their doc text, in the order of the body, and the page takes
   each group from the members apart. They were left out, by T264 of
   docs/audit/tests-findings.md. */
static void body_values(struct doc_entry *item, const struct type *t)
{
    size_t i;

    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        struct doc_entry *one;
        if (m->kind != ITEM_CONST || m->symbol == NULL ||
            m->symbol->type == NULL || m->vis != VIS_PUB) {
            continue;
        }
        one = entry_add(&item->members, &item->member_count,
                        &item->member_capacity);
        text_append_bytes(&one->name, m->name.text, m->name.length);
        text_appendf(&one->signature, "pub %s %.*s: ",
                     m->is_static ? "static atomic" : "const",
                     (int)m->name.length, m->name.text);
        doc_type_name(&one->signature, m->symbol->type);
        if (!m->is_static) {
            const_value(&one->signature, m->symbol->value);
        }
        doc_copy(&one->doc, &m->doc);
    }
}

/* The fields, the constants, the static fields and the functions of a
   body that are `pub`. */
static void body_entries(struct doc_entry *item, const struct type *t)
{
    size_t i;

    if (t->kind == TYPE_ENUM) {
        enum_values(item, t);
        return;
    }
    if (t->kind == TYPE_VARIANT) {
        variant_cases(item, t);
        return;
    }
    /* DESIGN: a struct body carries no visibility marker, and every
       field of one is readable and writable everywhere, which the object
       model says. A class body marks its fields, so a page takes the
       `pub` ones of a class and every field of a struct. */
    for (i = 0; i < t->field_count; i++) {
        const struct struct_field *f = &t->fields[i];
        struct doc_entry *one;
        if (t->kind == TYPE_CLASS && f->vis != VIS_PUB) {
            continue;
        }
        one = entry_add(&item->fields, &item->field_count,
                        &item->field_capacity);
        if (!field_signature(&one->signature, f)) {
            item->field_count--;
            text_free(&one->signature);
            continue;
        }
        text_append_bytes(&one->name, f->name.text, f->name.length);
        doc_copy(&one->doc, &f->doc);
    }
    body_values(item, t);
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        struct fn_shown shown = {0};
        struct doc_entry *one;
        bool self;
        size_t params;
        /* A function with type parameters of its own compiles no copy
           yet, so the library file leaves it out, and so does the
           page. */
        if (m->kind != ITEM_FN || m->symbol == NULL ||
            m->symbol->type == NULL || m->type_param_count > 0) {
            continue;
        }
        if (m->vis != VIS_PUB) {
            continue;
        }
        /* `self` stands where the type carries a parameter the
           declaration did not write. The library file carries the count
           of the declaration, so the question is answered and never
           guessed. */
        params = m->param_count;
        self = declared_params(m->symbol->type) > params;
        one = entry_add(&item->members, &item->member_count,
                        &item->member_capacity);
        text_append_bytes(&one->name, m->name.text, m->name.length);
        one->locked = t->safety == SAFETY_SYNCHRONIZED && self &&
                      !name_is(&m->name, "construct") &&
                      !name_is(&m->name, "destruct");
        text_append(&one->signature, "pub ");
        if (m->contract == FN_ABSTRACT) {
            text_append(&one->signature, "abstract ");
        } else if (m->contract == FN_CONCRETE) {
            text_append(&one->signature, "concrete ");
        }
        shown.lead = "";
        shown.keyword = "fn";
        shown.name = &m->name;
        shown.type = m->symbol->type;
        shown.params = m->symbol->params;
        shown.param_count = params;
        shown.self = self;
        fn_signature(&one->signature, &shown);
        doc_copy(&one->doc, &m->doc);
    }
}

/* `constraint Name = a + b`, whose set its type holds with the
   constraints the declaration wrote. */
static void constraint_signature(struct text *out, const struct name *name,
                                 const struct type *set)
{
    const struct item *it = set != NULL ? set->declared_by : NULL;

    text_appendf(out, "pub constraint %.*s = ", (int)name->length,
                 name->text);
    if (it != NULL) {
        constraint_list(out, it->constraints, it->constraint_count);
    }
}

/* `type Name = T`. A name of a copy of a generic links to the generic. */
static void alias_signature(struct doc_entry *one, const struct name *name,
                            const struct type *t)
{
    text_appendf(&one->signature, "pub type %.*s = ", (int)name->length,
                 name->text);
    doc_type_name(&one->signature, t);
    if (t->generic != NULL) {
        text_append_bytes(&one->copy_of_module, t->generic->module.text,
                          t->generic->module.length);
        text_append_bytes(&one->copy_of, t->generic->name.text,
                          t->generic->name.length);
    }
}

/* One item of the public interface. DESIGN: an `internal` item stands in
   the interface marked as internal, for the modules of its package. The
   page of a library leaves it out. */
static void interface_item(struct doc_page *p, const struct symbol *sym)
{
    struct fn_shown fn = {0};
    struct doc_entry *one;
    struct name shown;
    const char *colon;

    if (sym->type == NULL || sym->internal) {
        return;
    }
    spelled_now = sym->spelled;
    quals_now = sym->quals;
    qual_count_now = sym->qual_count;
    one = entry_add(&p->items, &p->item_count, &p->item_capacity);
    text_append_bytes(&one->name, sym->name.text, sym->name.length);
    doc_copy(&one->doc, &sym->doc);
    /* An `operator fn` that shares its name stands as `eq:Point`, which
       keeps its heading apart from the others, and its signature names
       the operator alone. */
    shown = sym->name;
    colon = memchr(shown.text, ':', shown.length);
    if (colon != NULL) {
        shown.length = (size_t)(colon - shown.text);
    }
    if (sym->alias) {
        alias_signature(one, &sym->name, sym->type);
        return;
    }
    switch (sym->kind) {
    case SYMBOL_FN:
        fn.lead = "pub ";
        fn.keyword = sym->worker ? "worker fn" : "fn";
        fn.name = &shown;
        fn.generic = sym->item;
        fn.type = sym->type;
        fn.params = sym->params;
        fn.param_count = declared_params(sym->type);
        fn_signature(&one->signature, &fn);
        break;
    case SYMBOL_EXTERN_FN:
        fn.lead = "pub ";
        fn.keyword = "extern fn";
        fn.name = &sym->name;
        fn.type = sym->type;
        fn.params = sym->params;
        fn.param_count = declared_params(sym->type);
        fn.variadic = sym->variadic;
        fn_signature(&one->signature, &fn);
        break;
    case SYMBOL_CONSTRAINT:
        constraint_signature(&one->signature, &sym->name, sym->type);
        break;
    case SYMBOL_CONST:
        text_appendf(&one->signature, "pub const %.*s: ",
                     (int)sym->name.length, sym->name.text);
        doc_type_name(&one->signature, sym->type);
        const_value(&one->signature, sym->value);
        break;
    default:
        type_signature(&one->signature, &sym->name, sym->type);
        body_entries(one, sym->type);
        break;
    }
}

/* The tables a backtick name resolves against, copied from the
   interface: the name of every item and the path of every import. */
static void link_tables(struct doc_page *p, const struct interface *iface)
{
    size_t i;

    p->names = alloc_zeroed(iface->item_count, sizeof *p->names);
    for (i = 0; i < iface->item_count; i++) {
        text_append_bytes(&p->names[i], iface->items[i]->name.text,
                          iface->items[i]->name.length);
    }
    p->name_count = iface->item_count;
    p->imports = alloc_zeroed(iface->import_count, sizeof *p->imports);
    for (i = 0; i < iface->import_count; i++) {
        text_append(&p->imports[i], iface->imports[i]);
    }
    p->import_count = iface->import_count;
}

/* Write the page of iface into data, a struct doc_page. */
static void build_page(const struct interface *iface, void *data)
{
    struct doc_page *out = data;
    size_t i;

    text_append(&out->module, iface->module);
    link_tables(out, iface);
    if (iface->doc != NULL) {
        text_append(&out->doc, iface->doc);
    }
    for (i = 0; i < iface->item_count; i++) {
        interface_item(out, iface->items[i]);
    }
}

bool antic_doc_page(const struct options *options, struct doc_page *out)
{
    memset(out, 0, sizeof *out);
    return driver_interface(options, build_page, out);
}
