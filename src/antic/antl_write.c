/* The writer of the library file: the type table with the types every
   other part names, the constants and the defaults, the items, the IR,
   and antl_write and antl_write_header, which put them in order. */

#include "alloc.h"
#include "antl_io.h"

#include <stdlib.h>
#include <string.h>

static void put_str(struct writer *w, const char *s)
{
    antl_put_bytes(w, s, s == NULL ? 0 : strlen(s));
}

/* Doc text, or nothing for --strip-docs. */
static void put_doc(struct writer *w, const char *text, size_t length)
{
    antl_put_bytes(w, text, w->strip_docs || text == NULL ? 0 : length);
}

static uint64_t float_bits(double d)
{
    uint64_t bits;

    memcpy(&bits, &d, sizeof bits);
    return bits;
}

/* DESIGN: the types the compiler declares carry the path `anti.lang`,
   and the list of types.c names them. The library file of `anti.lang`
   names them as it names a struct of another module and declares none.
   A reader so takes the compiler's own. A `?T` is no struct of a module
   either. */
static bool is_local_struct(const struct writer *w, const struct type *t)
{
    const char *module = w->iface->module;

    if (t->kind == TYPE_OPTIONAL || types_is_declared(t)) {
        return false;
    }
    /* A copy of a generic is written in full wherever it stands, so the
       reader can make it when no module read before has. */
    return (types_has_fields(t) || t->kind == TYPE_INTERFACE) &&
           (t->generic != NULL ||
            antl_name_equals(&t->module, module));
}

/* DESIGN: the two private functions of `anti.lang.Error` that the
   compiler calls in every module stand in the record of the class,
   so a `fail` finds them in its library file.
   A program cannot name them: the reader keeps their level, and the
   checker refuses a name of a private member of another module. */
static bool called_by_the_compiler(const struct type *t, const struct item *m)
{
    /* The same holds for the functions of `Format` that write the parts of an
       `f"..."`, which are every private one it has. */
    return types_is_format(t) ||
           (antl_name_equals(&t->module, LANG_MODULE) &&
            antl_name_equals(&t->name, LANG_ERROR) &&
            (antl_name_equals(&m->name, LANG_ERROR_OF_FORMAT) ||
             antl_name_equals(&m->name, LANG_ERROR_OF_COPY)));
}

/* DESIGN: a class carries every function that stands in its table, the
   private ones among them, and its `construct` and `destruct` whatever
   their level. A class of another module that inherits it lays out the
   same table and runs them. It cannot name a private one, and a private
   abstract one refuses a base of another module, by C-4. */
/* DESIGN: a generic struct or class carries every function of
   its body, private ones among them. A module that makes a copy of it
   compiles the body of each. A copy carries no function: it has those of
   its generic, as the checker gives it. */
static bool carried_member(const struct type *t, const struct item *m)
{
    if (m->kind != ITEM_FN || m->symbol == NULL) {
        return false;
    }
    if (called_by_the_compiler(t, m)) {
        return true;
    }
    if (t->type_param_count > 0) {
        return true;
    }
    return types_in_table(m, t->kind == TYPE_CLASS) ||
           (m->body != NULL && (antl_name_equals(&m->name, "construct") ||
                                antl_name_equals(&m->name, "destruct")));
}

/* The count of functions of the body of t that another module may see.
   A private function with `self` of a class is one of them, since the
   table of a class below holds it. */
static size_t public_members(const struct type *t)
{
    size_t count = 0;
    size_t i;

    for (i = 0; t->generic == NULL && i < t->member_count; i++) {
        if (carried_member(t, t->members[i])) {
            count++;
        }
    }
    return count;
}

const struct symbol *antl_default_fn(const struct struct_field *f)
{
    const struct expr *v = f->value;

    if (f->constant != NULL || v == NULL || v->kind != EXPR_NAME ||
        v->symbol == NULL || v->symbol->kind != SYMBOL_FN ||
        v->symbol->item == NULL || v->symbol->item->owner != NULL ||
        v->symbol->item->type_param_count > 0 || v->symbol->home != NULL ||
        v->symbol->type == NULL) {
        return NULL;
    }
    return v->symbol;
}

/* DESIGN: a class carries every constant of its body that another module may
   name, the `pub` ones, by T076, with its type and its value. The checker
   reads the value of each member it names. A generic carries them too, with
   the type parameters open in the type and the value, so a copy made in
   another module names one as `lib.Gen<u8>.SIZE` and computes `size_of(T)`
   with its argument, as a copy of its own module does, by T202 of
   docs/audit/tests-findings.md. A copy carries none: it has those of its
   generic. */
bool antl_carried_value(const struct type *t, const struct item *m)
{
    return m->kind == ITEM_CONST && m->vis != VIS_PRIVATE &&
           m->symbol != NULL && m->symbol->type != NULL &&
           t->generic == NULL && m->symbol->value != NULL;
}

static size_t carried_values(const struct type *t)
{
    size_t count = 0;
    size_t i;

    for (i = 0; i < t->member_count; i++) {
        if (antl_carried_value(t, t->members[i])) {
            count++;
        }
    }
    return count;
}

/* Whether m is a private function or constant of the body of t that the
   record of t leaves out. */
static bool is_private_member(const struct type *t, const struct item *m)
{
    return m->vis == VIS_PRIVATE &&
           (m->kind == ITEM_CONST ||
            (m->kind == ITEM_FN && !carried_member(t, m)));
}

/* The count of the members of the body of t that is_private_member
   names. */
static size_t private_members(const struct type *t)
{
    size_t count = 0;
    size_t i;

    for (i = 0; t->generic == NULL && i < t->member_count; i++) {
        if (is_private_member(t, t->members[i])) {
            count++;
        }
    }
    return count;
}

static uint8_t struct_form(const struct type *t)
{
    return t->generic != NULL          ? ANTL_FORM_COPY
           : t->type_param_count > 0 ? ANTL_FORM_GENERIC
                                     : ANTL_FORM_PLAIN;
}

/* Whether t is a pub struct or union of the interface. */
static bool is_public_struct(const struct writer *w, const struct type *t)
{
    size_t i;

    for (i = 0; i < w->iface->item_count; i++) {
        if (w->iface->items[i]->kind == SYMBOL_STRUCT &&
            w->iface->items[i]->type == t) {
            return true;
        }
    }
    return false;
}

/* Whether the function m of a body is a private item, whose `///` text
   the file leaves out. A `construct` and a `destruct` are not: they are
   the C view of the class whatever their level, and the header of a
   library file writes the text of `construct`. */
static bool is_private_function(const struct item *m)
{
    return m->vis == VIS_PRIVATE &&
           !antl_name_equals(&m->name, "construct") &&
           !antl_name_equals(&m->name, "destruct");
}

/* Whether t is in the type table of w. If so, index receives its index. */
static bool find_type(const struct writer *w, const struct type *t,
                      size_t *index)
{
    size_t i;

    for (i = 0; i < w->type_count; i++) {
        if (w->types[i] == t) {
            *index = i;
            return true;
        }
    }
    return false;
}

static void add_type(struct writer *w, const struct type *t)
{
    w->types = alloc_grow(w->types, &w->type_capacity, w->type_count,
                          sizeof *w->types);
    w->types[w->type_count++] = t;
}

/* The types a symbolic value names: its own and those it measures. */
void antl_visit_symbolic(struct writer *w, const struct symbolic *s)
{
    if (s == NULL) {
        return;
    }
    antl_visit_type(w, s->type);
    if (s->of != NULL) {
        antl_visit_type(w, s->of);
    }
    antl_visit_symbolic(w, s->a);
    antl_visit_symbolic(w, s->b);
}

void antl_visit_value(struct writer *w, const struct const_value *v)
{
    size_t i;

    if (v->kind == CONST_SYMBOLIC) {
        antl_visit_symbolic(w, v->as.symbolic);
    } else if (v->kind == CONST_ARRAY || v->kind == CONST_STRUCT ||
               v->kind == CONST_REPEAT) {
        for (i = 0; i < v->as.aggregate.count; i++) {
            antl_visit_value(w, &v->as.aggregate.items[i]);
        }
    }
}

/* The types that the reads of p name. */
static void visit_path(struct writer *w, const struct fact_path *p)
{
    size_t i;

    for (i = 0; i < p->count; i++) {
        if (p->steps[i].of != NULL) {
            antl_visit_type(w, p->steps[i].of);
        }
    }
}

/* The types that the constant defaults of the parameters of a function and its
   facts name. */
void antl_visit_defaults(struct writer *w, const struct symbol *sym)
{
    size_t i;

    for (i = 0; sym->defaults != NULL && i < sym->default_count; i++) {
        if (sym->defaults[i].value != NULL) {
            antl_visit_value(w, sym->defaults[i].value);
        }
    }
    for (i = 0; sym->facts != NULL && i < sym->facts->count; i++) {
        visit_path(w, &sym->facts->items[i].from);
        visit_path(w, &sym->facts->items[i].in);
    }
}

/* DESIGN: an enum of the module carries the functions and the
   constants of its body as a struct does, after its values, so a call
   `k.f()` of an importer resolves and reaches its symbol. An enum of
   another module names no body, which its own library file carries. */
static bool is_local_enum(const struct writer *w, const struct type *t)
{
    return t->kind == TYPE_ENUM &&
           antl_name_equals(&t->module, w->iface->module);
}

/* The types and the values the carried functions and constants of the
   body of t name. */
static void visit_members(struct writer *w, const struct type *t)
{
    size_t i;

    for (i = 0; t->generic == NULL && i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (carried_member(t, m)) {
            antl_visit_type(w, m->symbol->type);
            antl_visit_defaults(w, m->symbol);
        }
        if (antl_carried_value(t, m)) {
            antl_visit_type(w, m->symbol->type);
            antl_visit_value(w, m->symbol->value);
        }
    }
}

/* Give t and every type inside it an index. A type comes after the types
   it is built from. A struct comes before its field types, so a struct
   can hold a pointer to itself. */
void antl_visit_type(struct writer *w, const struct type *t)
{
    size_t i;
    size_t index;

    if (find_type(w, t, &index)) {
        return;
    }
    switch (t->kind) {
    case TYPE_ARRAY:
        antl_visit_symbolic(w, t->length_of);
        antl_visit_type(w, t->element);
        break;
    case TYPE_POINTER:
    case TYPE_SLICE:
    case TYPE_OPTIONAL:
        antl_visit_type(w, t->element);
        break;
    case TYPE_FN:
        for (i = 0; i < t->param_count; i++) {
            antl_visit_type(w, t->params[i]);
        }
        antl_visit_type(w, t->result);
        break;
    /* A tuple is its elements in order, and nothing else, because two
       tuples of the same elements are one type. */
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            antl_visit_type(w, t->params[i]);
        }
        break;
    case TYPE_STRUCT:
    case TYPE_CLASS:
    case TYPE_INTERFACE:
        /* The parameters of a generic come first, and so do the generic
           and the arguments of a copy. */
        for (i = 0; i < t->type_param_count; i++) {
            antl_visit_type(w, t->type_params[i]);
        }
        if (t->generic != NULL) {
            antl_visit_type(w, t->generic);
            for (i = 0; i < t->generic->type_param_count; i++) {
                antl_visit_type(w, t->args[i]);
            }
        }
        /* The generic may name this copy in a field. */
        if (find_type(w, t, &index)) {
            return;
        }
        add_type(w, t);
        if (is_local_struct(w, t)) {
            for (i = 0; i < t->field_count; i++) {
                antl_visit_type(w, t->fields[i].type);
                if (t->fields[i].constant != NULL) {
                    antl_visit_value(w, t->fields[i].constant);
                }
                if (antl_default_fn(&t->fields[i]) != NULL) {
                    antl_visit_type(w, antl_default_fn(&t->fields[i])->type);
                }
            }
            for (i = 0; i < t->implement_count; i++) {
                antl_visit_type(w, t->implements[i]);
            }
            visit_members(w, t);
        }
        return;
    /* The value a hook of a parameter gives follows the parameter.

       DESIGN: a parameter comes before the interfaces of its
       constraints, since such an interface may name the parameter, `T:
       Before<T>`, whose copy then names T. A parameter that followed them
       had no place in the table, by T261 of docs/audit/tests-findings.md.
       The reader binds the interfaces once the table is whole. */
    case TYPE_PARAM:
        if (t->hook_owner != NULL) {
            antl_visit_type(w, t->hook_owner);
        }
        if (find_type(w, t, &index)) {
            return;
        }
        add_type(w, t);
        for (i = 0; i < t->iface_count; i++) {
            antl_visit_type(w, t->ifaces[i]);
        }
        if (t->walked != NULL) {
            antl_visit_type(w, t->walked);
        }
        if (t->indexed != NULL) {
            antl_visit_type(w, t->indexed);
        }
        return;
    /* The underlying integer comes first, because an enum names it by
       index and a reference reaches back only. */
    case TYPE_ENUM:
        antl_visit_type(w, t->base);
        if (find_type(w, t, &index)) {
            return;
        }
        add_type(w, t);
        if (is_local_enum(w, t)) {
            visit_members(w, t);
        }
        return;
    default:
        break;
    }
    add_type(w, t);
}

void antl_put_type_ref(struct writer *w, const struct type *t)
{
    size_t index;

    /* visit_type puts every type the file names in the table first. */
    if (!find_type(w, t, &index)) {
        w->failed = true;
        index = 0;
    }
    antl_digest_hold(w->digest);
    antl_put_count(w, index);
    antl_digest_release(w->digest);
    antl_digest_type(w->digest, t);
}

void antl_put_type_or_none(struct writer *w, const struct type *t)
{
    if (t == NULL) {
        antl_digest_hold(w->digest);
        antl_put_u32(w, ANTL_NO_TYPE);
        antl_digest_release(w->digest);
        antl_digest_bytes(w->digest, "-", 1);
    } else {
        antl_put_type_ref(w, t);
    }
}

void antl_put_symbolic(struct writer *w, const struct symbolic *s)
{
    antl_put_u8(w, (uint8_t)s->kind);
    antl_put_type_ref(w, s->type);
    switch (s->kind) {
    case SYMBOLIC_INT:
        antl_put_u64(w, s->value);
        break;
    case SYMBOLIC_SIZE_OF:
        antl_put_type_ref(w, s->of);
        break;
    case SYMBOLIC_UNARY:
    case SYMBOLIC_CAST:
        antl_put_u8(w, (uint8_t)s->op);
        antl_put_symbolic(w, s->a);
        break;
    case SYMBOLIC_BINARY:
        antl_put_u8(w, (uint8_t)s->op);
        antl_put_symbolic(w, s->a);
        antl_put_symbolic(w, s->b);
        break;
    }
}

/* The constraints of a parameter as written, each a module and a
   name. `anti doc` prints them. */
static void put_constraint_refs(struct writer *w,
                                const struct constraint_ref *refs,
                                size_t count)
{
    size_t i;

    antl_put_count(w, count);
    for (i = 0; i < count; i++) {
        antl_put_bytes(w, refs[i].module.text, refs[i].module.length);
        antl_put_bytes(w, refs[i].name.text, refs[i].name.length);
    }
}

/* The functions and the constants of the body of t that the file
   carries, after its fields or its values: the public functions, the
   names of the private ones and the constants. */
static void put_body(struct writer *w, const struct type *t)
{
    size_t i;
    size_t j;

    /* The public functions of the body, so a call on a value of
       another module resolves and reaches the right symbol. */
    antl_put_count(w, public_members(t));
    for (i = 0; t->generic == NULL && i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (!carried_member(t, m)) {
            continue;
        }
        antl_put_bytes(w, m->name.text, m->name.length);
        antl_put_type_ref(w, m->symbol->type);
        antl_put_u8(w, (uint8_t)((unsigned)m->contract |
                                 (unsigned)m->is_operator << 4 |
                                 (unsigned)m->may_fail << 5 |
                                 (unsigned)m->calls_base << 6));
        antl_put_u8(w, (uint8_t)m->vis);
        /* A private function of a generic and every function of
           a private type are private items, whose `///` text is
           never stored, by T422 of docs/audit/tests-findings.md. */
        put_doc(w, m->doc.text,
                is_public_struct(w, t) && !is_private_function(m)
                    ? m->doc.length
                    : 0);
        /* DESIGN: the public interface keeps the parameter
           names of every function. A function of a class body is
           one, and `anti doc` and the generated header print
           them. The count is the one the declaration wrote.
           Neither `self` nor the out pointer of `may fail`
           stands among them, so the reader needs no type to take
           them. */
        antl_put_count(w, m->param_count);
        for (j = 0; j < m->param_count; j++) {
            const struct name *n = m->symbol->params != NULL
                                       ? &m->symbol->params[j]
                                       : &m->params[j].name;
            antl_put_bytes(w, n->text, n->length);
        }
        antl_put_keeps(w, m->symbol);
    }
    /* DESIGN: by R139 and `C-4` of docs/v2-spec.md a private
       function or constant of a body of another module is
       reported as private. The name of each one the record
       leaves out travels alone, without its type, its value
       or its symbol. */
    antl_put_count(w, private_members(t));
    for (i = 0; t->generic == NULL && i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (is_private_member(t, m)) {
            antl_put_bytes(w, m->name.text, m->name.length);
        }
    }
    antl_put_count(w, carried_values(t));
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (antl_carried_value(t, m)) {
            antl_put_bytes(w, m->name.text, m->name.length);
            antl_put_u8(w, (uint8_t)m->vis);
            antl_put_type_ref(w, m->symbol->type);
            put_doc(w, m->doc.text,
                    is_public_struct(w, t) ? m->doc.length : 0);
        }
    }
}

/* DESIGN: a type parameter is an entry of the type table. It carries its
   name and a role: 0 for a parameter a generic declares, 1 for the value
   a walk of one gives and 2 for the value `e[i]` of one reads. The value
   of a hook follows the index of its parameter. A declared parameter
   carries its constraints as written. Every one then carries the hooks it
   meets, one bit per entry of the hook table, and the interfaces it
   names. */
static void put_param_type(struct writer *w, const struct type *t)
{
    size_t i;

    antl_put_bytes(w, t->name.text, t->name.length);
    if (t->hook_owner != NULL) {
        antl_put_u8(w, t->hook_owner->walked == t ? 1 : 2);
        antl_put_type_ref(w, t->hook_owner);
    } else {
        antl_put_u8(w, 0);
        put_constraint_refs(w, t->param->constraints,
                            t->param->constraint_count);
    }
    antl_put_u32(w, t->hooks);
    antl_put_u8(w, (uint8_t)t->uses);
    for (i = 0; i < TYPE_PARAM_USE_COUNT; i++) {
        if ((t->uses & 1u << i) != 0) {
            antl_put_bytes(w, t->used_in[i].text, t->used_in[i].length);
        }
    }
    antl_put_count(w, t->iface_count);
    for (i = 0; i < t->iface_count; i++) {
        antl_put_type_ref(w, t->ifaces[i]);
    }
}

static void put_type(struct writer *w, const struct type *t)
{
    size_t i;

    antl_put_u8(w, (uint8_t)t->kind);
    switch (t->kind) {
    case TYPE_POINTER:
        antl_put_type_ref(w, t->element);
        antl_put_u8(w, t->nullable);
        break;
    case TYPE_SLICE:
        antl_put_type_ref(w, t->element);
        break;
    /* `?T` is its value type alone, since one element makes one. */
    case TYPE_OPTIONAL:
        antl_put_type_ref(w, t->element);
        break;
    case TYPE_ARRAY:
        antl_put_type_ref(w, t->element);
        antl_put_u8(w, t->length_of != NULL);
        if (t->length_of != NULL) {
            antl_put_symbolic(w, t->length_of);
        } else {
            antl_put_u64(w, t->length);
        }
        break;
    /* DESIGN: a function type ends with a byte of its flags. Bit 0 is
       `?`, bit 2 `may fail` and bit 3 the out pointer of that form. Bit
       1 marked a bound function, which `F-12` drops, and stays clear.
       Bit 4 is the form of two words of a parameter that does not keep
       its argument. Bit 5 is `-> never` and bit 6 `worker fn`. Each
       makes another type, and a module that imports this one reads the type the
       signature names. */
    case TYPE_FN:
        antl_put_count(w, t->param_count);
        for (i = 0; i < t->param_count; i++) {
            antl_put_type_ref(w, t->params[i]);
        }
        antl_put_type_ref(w, t->result);
        antl_put_u8(w, (uint8_t)((unsigned)t->nullable |
                                 (unsigned)t->may_fail << 2 |
                                 (unsigned)t->has_out << 3 |
                                 (unsigned)t->context << 4 |
                                 (unsigned)t->never << 5 |
                                 (unsigned)t->worker << 6));
        break;
    case TYPE_TUPLE:
        antl_put_count(w, t->param_count);
        for (i = 0; i < t->param_count; i++) {
            antl_put_type_ref(w, t->params[i]);
        }
        break;
    /* DESIGN: a class is written like a struct, with the form and the
       own bit of each field. Its base is the type of field 0, so the
       chain follows the ordinary type references. The interfaces its
       header names follow the fields, each a type reference. An
       interface holds functions alone, so it is its name, its form and
       its body. */
    case TYPE_STRUCT:
    case TYPE_CLASS:
    case TYPE_INTERFACE:
        antl_put_bytes(w, t->module.text, t->module.length);
        antl_put_bytes(w, t->name.text, t->name.length);
        /* DESIGN: a form byte follows the name. A generic carries its
           parameters after its body. A copy names its generic and its
           type arguments before its body. It
           carries that body in full wherever it stands. A reader that
           has the copy already takes that one. The copies of one generic
           with the same arguments are then one type in the program. */
        antl_put_u8(w, struct_form(t));
        if (t->generic != NULL) {
            antl_put_type_ref(w, t->generic);
            for (i = 0; i < t->generic->type_param_count; i++) {
                antl_put_type_ref(w, t->args[i]);
            }
        }
        if (types_has_fields(t) && is_local_struct(w, t)) {
            antl_put_u8(w, (uint8_t)((unsigned)t->is_union |
                                     (unsigned)t->packed << 1 |
                                     (unsigned)t->has_abstract << 2));
            antl_put_u64(w, t->align);
            antl_put_count(w, t->field_count);
            for (i = 0; i < t->field_count; i++) {
                const struct struct_field *f = &t->fields[i];
                antl_put_bytes(w, f->name.text, f->name.length);
                antl_put_type_ref(w, f->type);
                antl_put_u8(w, f->bits);
                antl_put_u8(w, (uint8_t)((unsigned)f->form |
                                         (unsigned)f->owned << 4));
                antl_put_u8(w, (uint8_t)f->vis);
                /* DESIGN: /// on a private item is never stored, and
                   the fields of a private struct are private items. */
                put_doc(w, f->doc.text,
                        is_public_struct(w, t) ? f->doc.length : 0);
            }
            antl_put_count(w, t->implement_count);
            for (i = 0; i < t->implement_count; i++) {
                antl_put_type_ref(w, t->implements[i]);
            }
        }
        if (is_local_struct(w, t)) {
            put_body(w, t);
            if (t->type_param_count > 0) {
                antl_put_count(w, t->type_param_count);
                for (i = 0; i < t->type_param_count; i++) {
                    antl_put_type_ref(w, t->type_params[i]);
                }
            }
        }
        break;
    case TYPE_PARAM:
        put_param_type(w, t);
        break;
    /* An enum is its module, its name, its underlying integer, the
       name and number of each value and the body of is_local_enum. An
       enum of another module carries three empty counts in its place. */
    case TYPE_ENUM:
        antl_put_bytes(w, t->module.text, t->module.length);
        antl_put_bytes(w, t->name.text, t->name.length);
        antl_put_type_ref(w, t->base);
        antl_put_count(w, t->field_count);
        for (i = 0; i < t->field_count; i++) {
            antl_put_bytes(w, t->fields[i].name.text, t->fields[i].name.length);
            antl_put_u64(w, t->fields[i].number);
            put_doc(w, t->fields[i].doc.text, t->fields[i].doc.length);
        }
        if (is_local_enum(w, t)) {
            put_body(w, t);
        } else {
            antl_put_count(w, 0);
            antl_put_count(w, 0);
            antl_put_count(w, 0);
        }
        break;
    default:
        break;
    }
}

void antl_put_value(struct writer *w, const struct const_value *v)
{
    size_t i;

    antl_put_u8(w, (uint8_t)v->kind);
    switch (v->kind) {
    case CONST_INT:
        antl_put_u64(w, v->as.integer);
        break;
    case CONST_FLOAT:
        antl_put_u64(w, float_bits(v->as.floating));
        break;
    case CONST_BOOL:
        antl_put_u8(w, v->as.boolean);
        break;
    case CONST_CHAR:
        antl_put_u32(w, v->as.character);
        break;
    case CONST_NULL:
        antl_put_u32(w, v->as.holders);
        break;
    case CONST_TEXT:
        antl_put_bytes(w, v->as.text.bytes, v->as.text.length);
        break;
    case CONST_ARRAY:
    case CONST_STRUCT:
        antl_put_count(w, v->as.aggregate.count);
        for (i = 0; i < v->as.aggregate.count; i++) {
            antl_put_value(w, &v->as.aggregate.items[i]);
        }
        break;
    case CONST_SYMBOLIC:
        antl_put_symbolic(w, v->as.symbolic);
        break;
    case CONST_DEFAULT:
        break;
    /* The one value. The type of the field gives the count. */
    case CONST_REPEAT:
        antl_put_value(w, &v->as.aggregate.items[0]);
        break;
    }
}

/* DESIGN: the defaults of a function's parameters follow its type. A
   count gives the parameters, `self` included, and is 0 when none has a
   default. Each parameter then has a byte: 0 without a default, 1 before
   a constant and 2 for `here`, which the call fills with its position. */
void antl_put_param_defaults(struct writer *w, const struct symbol *sym)
{
    size_t i;

    antl_put_count(w, sym->defaults != NULL ? sym->default_count : 0);
    for (i = 0; sym->defaults != NULL && i < sym->default_count; i++) {
        const struct param_default *d = &sym->defaults[i];
        antl_put_u8(w, d->here ? 2 : d->value != NULL ? 1 : 0);
        if (!d->here && d->value != NULL) {
            antl_put_value(w, d->value);
        }
    }
}

static void put_path(struct writer *w, const struct fact_path *p)
{
    size_t i;

    antl_put_u8(w, (uint8_t)p->count);
    for (i = 0; i < p->count; i++) {
        antl_put_type_or_none(w, p->steps[i].of);
        antl_put_u32(w, p->steps[i].index);
    }
}

/* DESIGN: the facts of a body travel with its signature, by the last lines on
   `M-14` of docs/v2-decisions.md, since the check of an importer reads them.
   So they are the one part of the interface that depends on a body. A step
   names the type that has the field, which the reader checks.

   DESIGN: the facts stay out of the digest of a generic. It names the compiled
   copies, and no code of a copy depends on a fact. */
void antl_put_facts(struct writer *w, const struct symbol *sym)
{
    size_t count = sym->facts != NULL ? sym->facts->count : 0;
    size_t i;

    antl_digest_hold(w->digest);
    antl_put_u8(w, (uint8_t)count);
    for (i = 0; i < count; i++) {
        const struct fact *f = &sym->facts->items[i];
        antl_put_u8(w, f->param);
        antl_put_u8(w, f->stores ? 1 : f->inside ? 2 : f->walked ? 3 : 0);
        if (f->stores) {
            antl_put_u8(w, f->to);
        }
        put_path(w, &f->from);
        if (!f->stores) {
            put_path(w, &f->in);
        }
    }
    antl_digest_release(w->digest);
}

/* DESIGN: the `keep` marks travel with each signature, by `M-16` of
   docs/v2-spec.md, so a change of one changes the digest of the file. A
   count gives the parameters, `self` included, and is 0 when the function
   keeps none. A byte for each parameter follows, 1 where it is kept. */
void antl_put_keeps(struct writer *w, const struct symbol *sym)
{
    size_t i;

    antl_put_count(w, sym->keep_count);
    for (i = 0; i < sym->keep_count; i++) {
        antl_put_u8(w, sym->keeps[i]);
    }
}

/* DESIGN: the defaults of the fields follow the type table. The reader
   reads a value against the type of its field, and it resolves that type
   once the whole table is in. Each field of a struct that the file
   declares gets one byte, and the value follows where that byte is 1. */
static void put_defaults(struct writer *w, const struct type *t)
{
    size_t i;

    if (!is_local_enum(w, t) && !is_local_struct(w, t)) {
        return;
    }
    for (i = 0; types_has_fields(t) && i < t->field_count; i++) {
        const struct symbol *fn = antl_default_fn(&t->fields[i]);
        /* DESIGN: a default that names a function of the module has no
           constant. It travels as the name and the type of the function,
           which the object of the module defines, by T115. */
        if (fn != NULL) {
            antl_put_u8(w, 2);
            antl_put_bytes(w, fn->name.text, fn->name.length);
            antl_put_type_ref(w, fn->type);
            continue;
        }
        antl_put_u8(w, t->fields[i].constant != NULL);
        if (t->fields[i].constant != NULL) {
            antl_put_value(w, t->fields[i].constant);
        }
    }
    /* The functions of the body, in the order the type carries them, so
       the reader has their types in place. */
    for (i = 0; t->generic == NULL && i < t->member_count; i++) {
        if (carried_member(t, t->members[i])) {
            antl_put_param_defaults(w, t->members[i]->symbol);
            antl_put_facts(w, t->members[i]->symbol);
        }
    }
    /* The values of the constants of the body, in the order of their
       records. */
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (antl_carried_value(t, m)) {
            antl_put_value(w, m->symbol->value);
        }
    }
}

static void put_vtype(struct writer *w, struct ir_vtype v)
{
    antl_put_u8(w, (uint8_t)v.type);
    antl_put_u32(w, v.agg);
}

/* An aggregate constant, as the tree the back end lays out. Its type and
   its symbolic values are written as indices, which the reader maps. */
static void put_const(struct writer *w, const struct ir_const *c)
{
    size_t i;

    antl_put_u8(w, (uint8_t)c->kind);
    antl_put_u8(w, (uint8_t)c->scalar);
    switch (c->kind) {
    case IR_CONST_INT:
        antl_put_u64(w, c->integer);
        break;
    case IR_CONST_FLOAT:
        antl_put_u64(w, float_bits(c->floating));
        break;
    case IR_CONST_SYM:
        antl_put_u64(w, c->sym);
        break;
    case IR_CONST_ADDR:
    case IR_CONST_FUNC:
        antl_put_u64(w, c->global);
        break;
    case IR_CONST_AGG:
        antl_put_u64(w, c->item_count);
        put_vtype(w, c->type);
        for (i = 0; i < c->item_count; i++) {
            put_const(w, &c->items[i]);
        }
        break;
    default: /* IR_CONST_NONE */
        antl_put_u64(w, 0);
        break;
    }
}

static void put_operand(struct writer *w, const struct ir_operand *o)
{
    antl_put_u8(w, (uint8_t)o->kind);
    antl_put_u8(w, (uint8_t)o->type);
    switch (o->kind) {
    case IR_TEMP:
        antl_put_u64(w, o->as.temp);
        break;
    case IR_INT:
        antl_put_u64(w, o->as.integer);
        break;
    case IR_FLOAT:
        antl_put_u64(w, float_bits(o->as.floating));
        break;
    case IR_GLOBAL:
    case IR_FUNC:
    case IR_BLOCK:
    case IR_SYM:
        antl_put_u64(w, o->as.index);
        break;
    default:
        antl_put_u64(w, 0);
        break;
    }
}

static void put_inst(struct writer *w, const struct ir_inst *inst)
{
    size_t i;

    antl_put_u8(w, (uint8_t)inst->op);
    antl_put_u8(w, (uint8_t)inst->type);
    antl_put_u32(w, inst->line);
    antl_put_u32(w, inst->result);
    put_operand(w, &inst->a);
    put_operand(w, &inst->b);
    put_operand(w, &inst->c);
    put_vtype(w, inst->of);
    antl_put_u32(w, inst->field);
    /* The field of the type of an access stands only where that type is
       an aggregate. */
    if ((inst->op == IR_LOAD || inst->op == IR_STORE) &&
        inst->of.type == IR_AGG) {
        antl_put_u32(w, inst->member);
    }
    antl_put_count(w, inst->arg_count);
    for (i = 0; i < inst->arg_count; i++) {
        put_operand(w, &inst->args[i]);
    }
}

/* The kind of the record of the generic it. */
static enum ir_record_kind record_kind(const struct item *it)
{
    return it->kind == ITEM_FN ? IR_RECORD_FN : IR_RECORD_TYPE;
}

/* Whether the module names the generic it of another module and neither
   ir nor the count generics of named hold it. */
static bool names_generic(const struct writer *w, const struct ir_module *ir,
                          const struct item *const *named, size_t count,
                          const struct item *it)
{
    const char *home;
    size_t i;

    if (it == NULL || it->symbol == NULL || it->symbol->home == NULL) {
        return false;
    }
    home = it->symbol->home->module;
    if (strcmp(home, w->iface->module) == 0) {
        return false;
    }
    for (i = 0; i < ir->generic_copy_count; i++) {
        const struct ir_generic_copy *c = &ir->generic_copies[i];
        if (c->kind == record_kind(it) && strcmp(c->module, home) == 0 &&
            antl_name_equals(&it->name, c->name)) {
            return false;
        }
    }
    for (i = 0; i < count; i++) {
        if ((named[i]->kind == ITEM_FN) == (it->kind == ITEM_FN) &&
            strcmp(named[i]->symbol->home->module, home) == 0 &&
            types_same_name(&named[i]->name, &it->name)) {
            return false;
        }
    }
    return true;
}

/* The generic that the type t is or copies, or NULL. */
static const struct item *generic_of_type(const struct type *t)
{
    const struct type *g = t->generic != NULL ? t->generic : t;

    return g->type_param_count > 0 ? g->type_params[0]->declared_by : NULL;
}

/* The generics of other modules the module copied or names, with the
   digest of each tree, by the DESIGN of struct ir_generic_copy.

   DESIGN: the tree of a generic of this module was checked against the
   declarations of the generics it calls and of the generic types it
   names, and no copy of those stands in the IR. A program that makes the
   copy takes the callee from the later file, which the tree was never
   checked against. So the file names these as well. */
static void put_generic_copies(struct writer *w, const struct ir_module *ir)
{
    const struct item **named =
        alloc_zeroed(w->type_count + w->extern_count + 1, sizeof *named);
    size_t count = 0;
    size_t i;

    for (i = 0; i < w->type_count; i++) {
        const struct item *it = generic_of_type(w->types[i]);
        if (names_generic(w, ir, named, count, it)) {
            named[count++] = it;
        }
    }
    for (i = 0; i < w->extern_count; i++) {
        const struct item *it = w->externs[i]->item;
        if (it != NULL && it->kind == ITEM_FN && it->owner == NULL &&
            it->type_param_count > 0 &&
            names_generic(w, ir, named, count, it)) {
            named[count++] = it;
        }
    }
    antl_put_count(w, ir->generic_copy_count + count);
    for (i = 0; i < ir->generic_copy_count; i++) {
        const struct ir_generic_copy *c = &ir->generic_copies[i];
        put_str(w, c->module);
        put_str(w, c->name);
        antl_put_u8(w, (uint8_t)c->kind);
        antl_put_u32(w, c->param);
        antl_put_u64(w, c->digest);
    }
    for (i = 0; i < count; i++) {
        put_str(w, named[i]->symbol->home->module);
        antl_put_bytes(w, named[i]->name.text, named[i]->name.length);
        antl_put_u8(w, (uint8_t)record_kind(named[i]));
        antl_put_u32(w, 0);
        antl_put_u64(w, named[i]->digest);
    }
    free((void *)named);
}

static void put_ir(struct writer *w, const struct ir_module *ir)
{
    size_t i;
    size_t j;
    size_t k;

    /* The source files of the module, which its functions name by index.
       A path comes from the search root, so the bytes are the same on
       every host. */
    antl_put_count(w, ir->file_count);
    for (i = 0; i < ir->file_count; i++) {
        put_str(w, ir->files[i]);
    }
    antl_put_count(w, ir->sym_count);
    for (i = 0; i < ir->sym_count; i++) {
        const struct ir_sym *sym = &ir->syms[i];
        antl_put_u8(w, (uint8_t)sym->kind);
        antl_put_u8(w, (uint8_t)sym->type);
        antl_put_u64(w, sym->value);
        put_vtype(w, sym->of);
        antl_put_u32(w, sym->field);
        antl_put_u8(w, (uint8_t)sym->op);
        antl_put_u32(w, sym->a);
        antl_put_u32(w, sym->b);
    }
    antl_put_count(w, ir->agg_count);
    for (i = 0; i < ir->agg_count; i++) {
        const struct ir_aggtype *t = ir->aggs[i];
        antl_put_u8(w, (uint8_t)t->kind);
        put_str(w, t->name);
        put_str(w, t->module);
        antl_put_u8(w, (uint8_t)t->form);
        antl_put_u8(w, t->packed ? 1 : 0);
        antl_put_u64(w, t->align);
        antl_put_u32(w, t->length);
        put_str(w, t->length_text);
        antl_put_count(w, t->field_count);
        for (j = 0; j < t->field_count; j++) {
            put_str(w, t->fields[j].name);
            put_vtype(w, t->fields[j].type);
            antl_put_u8(w, t->fields[j].bits);
            antl_put_u8(w, (uint8_t)t->fields[j].ext);
        }
    }
    antl_put_count(w, ir->global_count);
    for (i = 0; i < ir->global_count; i++) {
        const struct ir_global *g = ir->globals[i];
        put_str(w, g->module);
        put_str(w, g->name);
        antl_put_u64(w, g->size);
        antl_put_u64(w, g->align);
        if (g->size > 0) {
            text_append_bytes(w->out, g->bytes, g->size);
        }
        antl_put_count(w, g->reloc_count);
        for (j = 0; j < g->reloc_count; j++) {
            antl_put_u64(w, g->relocs[j].offset);
            antl_put_u32(w, g->relocs[j].global);
            antl_put_u8(w, g->relocs[j].fn ? 1 : 0);
        }
        antl_put_u8(w, (uint8_t)((g->value != NULL ? 1 : 0) |
                                 (g->exported ? 2 : 0) |
                                 (g->is_extern ? 4 : 0) |
                                 (g->mutable ? 8 : 0)));
        if (g->value != NULL) {
            put_const(w, g->value);
        }
    }
    /* All signatures come before the first body, so a body can call a
       function that the file lists later. */
    antl_put_count(w, ir->function_count);
    for (i = 0; i < ir->function_count; i++) {
        const struct ir_function *f = ir->functions[i];
        antl_put_u8(w, (uint8_t)((f->is_extern ? 1 : 0) |
                                 (f->variadic ? 2 : 0) |
                                 (f->exported ? 4 : 0) | (f->worker ? 8 : 0) |
                                 (f->never_returns ? 16 : 0) |
                                 (f->allocates ? 64 : 0) |
                                 (f->result_range ? 128 : 0)));
        antl_put_u8(w, (uint8_t)((unsigned)f->effects |
                                 (unsigned)f->guarantees << 2));
        put_str(w, f->module);
        put_str(w, f->name);
        put_str(w, f->signature != NULL ? f->signature : "");
        antl_put_u8(w, (uint8_t)f->result);
        antl_put_u32(w, f->result_agg);
        antl_put_u8(w, (uint8_t)f->result_ext);
        if (f->result_range) {
            antl_put_u64(w, f->result_low);
            antl_put_u64(w, f->result_high);
        }
        antl_put_u32(w, f->file);
        antl_put_u32(w, f->decl_line);
        antl_put_count(w, f->param_count);
        for (j = 0; j < f->param_count; j++) {
            antl_put_u8(w, (uint8_t)f->params[j].type);
            antl_put_u8(w, (uint8_t)f->params[j].ext);
            antl_put_u32(w, f->params[j].agg);
            antl_put_u8(w, f->params[j].nonnull);
            antl_put_u32(w, f->params[j].deref_size);
        }
    }
    for (i = 0; i < ir->function_count; i++) {
        const struct ir_function *f = ir->functions[i];
        if (f->is_extern) {
            continue;
        }
        antl_put_u32(w, f->temp_count);
        for (j = 0; j < f->temp_count; j++) {
            antl_put_u8(w, (uint8_t)f->temps[j]);
        }
        antl_put_count(w, f->block_count);
        for (j = 0; j < f->block_count; j++) {
            /* The failure block of an assertion carries its flag, so the
               build that compiles the program can still drop it. */
            antl_put_u8(w, (uint8_t)f->blocks[j]->fail);
            antl_put_count(w, f->blocks[j]->count);
            for (k = 0; k < f->blocks[j]->count; k++) {
                put_inst(w, &f->blocks[j]->insts[k]);
            }
        }
    }
    antl_put_count(w, ir->class_count);
    for (i = 0; i < ir->class_count; i++) {
        const struct ir_class *c = ir->classes[i];
        put_str(w, c->module);
        put_str(w, c->name);
        antl_put_u8(w, (uint8_t)c->flags);
        antl_put_u32(w, c->descriptor);
        antl_put_u32(w, c->base);
        antl_put_u32(w, c->table);
        antl_put_u32(w, c->agg);
    }
    /* The tables that the types of the module have for the interfaces
       they implement. */
    antl_put_count(w, ir->interface_table_count);
    for (i = 0; i < ir->interface_table_count; i++) {
        antl_put_u32(w, ir->interface_tables[i].interface);
        antl_put_u32(w, ir->interface_tables[i].table);
    }
    /* The functions the code reads from the tables of classes of other
       modules, by the DESIGN of struct ir_table_read. */
    antl_put_count(w, ir->table_read_count);
    for (i = 0; i < ir->table_read_count; i++) {
        const struct ir_table_read *t = &ir->table_reads[i];
        put_str(w, t->module);
        put_str(w, t->class_name);
        put_str(w, t->function);
        antl_put_u32(w, t->params);
        antl_put_u32(w, t->slot);
        put_str(w, t->signature);
    }
    /* The tables the module writes against classes of other modules, by
       the DESIGN of struct ir_table_write. */
    antl_put_count(w, ir->table_write_count);
    for (i = 0; i < ir->table_write_count; i++) {
        const struct ir_table_write *t = &ir->table_writes[i];
        put_str(w, t->class_name);
        put_str(w, t->module);
        put_str(w, t->base);
        put_str(w, t->chain);
        antl_put_count(w, t->slot_count);
        for (j = 0; j < t->slot_count; j++) {
            put_str(w, t->slots[j].function);
            antl_put_u32(w, t->slots[j].params);
            put_str(w, t->slots[j].signature);
        }
    }
}

/* The magic, the version, the package header, the module path, the
   imports and the module's doc text. */
static void put_header(struct writer *w, const struct interface *iface)
{
    const struct package *p = &iface->package;
    struct text *out = w->out;
    static const char unsealed[ANTL_PREFIX_SIZE - ANTL_LENGTH_AT];
    size_t i;

    w->start = out->length;
    text_append_bytes(out, antl_magic, sizeof antl_magic);
    antl_put_u32(w, ANTL_VERSION);
    /* antl_seal writes the length and the checksum over these. */
    text_append_bytes(out, unsealed, sizeof unsealed);
    put_str(w, p->name != NULL ? p->name : iface->module);
    put_str(w, p->version != NULL ? p->version : PACKAGE_VERSION_DEFAULT);
    antl_put_count(w, p->dependency_count);
    for (i = 0; i < p->dependency_count; i++) {
        put_str(w, p->dependencies[i].name);
        put_str(w, p->dependencies[i].constraint);
        put_str(w, p->dependencies[i].url);
    }
    put_str(w, p->license);
    put_str(w, p->license_text);
    antl_put_count(w, p->attribution_count);
    for (i = 0; i < p->attribution_count; i++) {
        put_str(w, p->attribution[i]);
    }
    put_str(w, iface->module);
    antl_put_count(w, iface->import_count);
    for (i = 0; i < iface->import_count; i++) {
        put_str(w, iface->imports[i]);
    }
    antl_put_count(w, iface->framework_count);
    for (i = 0; i < iface->framework_count; i++) {
        put_str(w, iface->frameworks[i]);
    }
    put_doc(w, iface->doc, iface->doc != NULL ? strlen(iface->doc) : 0);
}

bool antl_write_header(struct text *out, const struct interface *iface)
{
    struct writer w;

    memset(&w, 0, sizeof w);
    w.out = out;
    w.iface = iface;
    put_header(&w, iface);
    antl_seal((uint8_t *)out->data + w.start, out->length - w.start);
    return !w.failed;
}

/* DESIGN: the digests of the generics of a module come from the bytes
   its library file would hold, written and thrown away. One writer then
   gives the section and the digest, and no second walk of a tree can
   leave out what the file carries. */
bool antl_digest_generics(const struct interface *iface,
                          struct ir_module *program)
{
    struct writer w;
    struct text bytes = {0};
    size_t i;

    if (iface->generic_count == 0) {
        return true;
    }
    memset(&w, 0, sizeof w);
    w.out = &bytes;
    w.iface = iface;
    w.digests = alloc_zeroed(iface->generic_count, sizeof *w.digests);
    antl_visit_generics(&w);
    antl_put_generics(&w);
    for (i = 0; i < iface->generic_count; i++) {
        struct item *it = iface->generics[i];
        it->digest = w.digests[i].hash;
        ir_generic_add(program, iface->module, it->name.text,
                       it->name.length, it->digest);
    }
    free(w.digests);
    free((void *)w.types);
    free((void *)w.externs);
    text_free(&bytes);
    return !w.failed;
}

bool antl_write(struct text *out, const struct interface *iface,
                const struct ir_module *ir, bool strip_docs)
{
    struct writer w;
    size_t i;

    memset(&w, 0, sizeof w);
    w.out = out;
    w.iface = iface;
    w.strip_docs = strip_docs;
    for (i = 0; i < iface->item_count; i++) {
        antl_visit_type(&w, iface->items[i]->type);
        if (iface->items[i]->kind == SYMBOL_CONST) {
            antl_visit_value(&w, iface->items[i]->value);
        }
        antl_visit_defaults(&w, iface->items[i]);
    }
    antl_visit_generics(&w);
    put_header(&w, iface);
    /* They stand before what the reader checks against the later files,
       see antl_later_version. */
    put_generic_copies(&w, ir);
    antl_put_count(&w, w.type_count);
    for (i = 0; i < w.type_count; i++) {
        put_type(&w, w.types[i]);
    }
    for (i = 0; i < w.type_count; i++) {
        put_defaults(&w, w.types[i]);
    }
    antl_put_count(&w, iface->item_count);
    for (i = 0; i < iface->item_count; i++) {
        const struct symbol *sym = iface->items[i];
        antl_put_u8(&w, (uint8_t)sym->kind);
        antl_put_bytes(&w, sym->name.text, sym->name.length);
        antl_put_type_ref(&w, sym->type);
        /* DESIGN: the `may fail` flag is recorded, so a reader of the
           file sees the form the declaration wrote. The type alone gives
           the `?*Error` of the ABI and never the form. `worker` is
           recorded for the same reason, and `anti doc` prints it. */
        /* Bit 3 marks a generic function, whose declaration the section of
           the generics holds. */
        antl_put_u8(&w, (uint8_t)((unsigned)sym->exported |
                                  (unsigned)sym->may_fail << 1 |
                                  (unsigned)sym->worker << 2 |
                                  (unsigned)(sym->kind == SYMBOL_FN &&
                                             sym->item != NULL &&
                                             sym->item->type_param_count > 0)
                                      << 3));
        /* R178 of "Rules of 2026-10-13": the names the declaration spells
           its types with, which `anti doc` writes. */
        antl_put_u32(&w, sym->spelled);
        /* 1 of "Answers of 2026-11-23": the module before the name of
           each type of another module that the declaration spells so. */
        antl_put_count(&w, sym->qual_count);
        {
            size_t j;
            for (j = 0; j < sym->qual_count; j++) {
                antl_put_bytes(&w, sym->quals[j].module.text,
                               sym->quals[j].module.length);
                antl_put_bytes(&w, sym->quals[j].name.text,
                               sym->quals[j].name.length);
                antl_put_bytes(&w, sym->quals[j].qualifier.text,
                               sym->quals[j].qualifier.length);
            }
        }
        put_doc(&w, sym->doc.text, sym->doc.length);
        if (sym->kind == SYMBOL_FN || sym->kind == SYMBOL_EXTERN_FN) {
            size_t j;
            for (j = 0; j < sym->type->param_count; j++) {
                antl_put_bytes(&w, sym->params[j].text, sym->params[j].length);
            }
            antl_put_param_defaults(&w, sym);
            antl_put_facts(&w, sym);
            antl_put_keeps(&w, sym);
        }
        if (sym->kind == SYMBOL_EXTERN_FN) {
            antl_put_u8(&w, sym->variadic);
        } else if (sym->kind == SYMBOL_CONST) {
            antl_put_value(&w, sym->value);
        }
    }
    antl_put_generics(&w);
    put_ir(&w, ir);
    antl_seal((uint8_t *)out->data + w.start, out->length - w.start);
    free((void *)w.types);
    free((void *)w.externs);
    return !w.failed;
}
