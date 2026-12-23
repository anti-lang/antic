/* The digest of a generic, which stands in the records of a library file
   and in the symbol of each copy: the bytes it takes, the names of the
   types and the definitions of the types that the generic names. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "antl_io.h"
#include "ir.h"
#include "ptrset.h"
#include "sema.h"
#include "text.h"
#include "types.h"

/* The types whose definitions a digest takes, each once and in the order
   the generic names them. */
struct antl_named {
    struct ptr_index index;
    const struct type **types;
    size_t count;
    size_t capacity;
};

void antl_digest_bytes(struct antl_digest *d, const void *bytes,
                       size_t length)
{
    if (d != NULL && d->hold == 0) {
        d->hash = ir_hash_bytes(d->hash, bytes, length);
    }
}

void antl_digest_u64(struct antl_digest *d, uint64_t v)
{
    uint8_t b[8];
    int i;

    for (i = 0; i < 8; i++) {
        b[i] = (uint8_t)(v >> (8 * i));
    }
    antl_digest_bytes(d, b, sizeof b);
}

void antl_digest_hold(struct antl_digest *d)
{
    if (d != NULL) {
        d->hold++;
    }
}

void antl_digest_release(struct antl_digest *d)
{
    if (d != NULL) {
        d->hold--;
    }
}

/* Add the declaration of t to the types of n. The types the compiler
   declares are those of the compiler that reads the file. */
static void add_definition(struct antl_named *n, const struct type *t)
{
    uint32_t at;

    if (types_is_declared(t) || ptr_index_get(&n->index, t, &at)) {
        return;
    }
    ptr_index_put(&n->index, t, (uint32_t)n->count);
    n->types = alloc_grow(n->types, &n->capacity, n->count,
                          sizeof *n->types);
    n->types[n->count++] = t;
}

static void add_named(struct antl_named *n, const struct type *t);

static void add_symbolic(struct antl_named *n, const struct symbolic *s)
{
    if (s != NULL) {
        add_named(n, s->of);
        add_symbolic(n, s->a);
        add_symbolic(n, s->b);
    }
}

/* Add each declaration that the name of t holds. A copy of a generic is
   its generic and its arguments. */
static void add_named(struct antl_named *n, const struct type *t)
{
    size_t i;

    if (t == NULL) {
        return;
    }
    switch (t->kind) {
    case TYPE_ARRAY:
        add_symbolic(n, t->length_of);
        add_named(n, t->element);
        break;
    case TYPE_POINTER:
    case TYPE_SLICE:
    case TYPE_OPTIONAL:
        add_named(n, t->element);
        break;
    case TYPE_FN:
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            add_named(n, t->params[i]);
        }
        add_named(n, t->result);
        break;
    case TYPE_STRUCT:
    case TYPE_CLASS:
        if (t->generic == NULL) {
            add_definition(n, t);
            break;
        }
        add_definition(n, t->generic);
        for (i = 0; i < t->generic->type_param_count; i++) {
            add_named(n, t->args[i]);
        }
        break;
    case TYPE_ENUM:
        add_definition(n, t);
        break;
    default:
        break;
    }
}

void antl_digest_type(struct antl_digest *d, const struct type *t)
{
    struct text name = {0};

    if (d == NULL || d->hold > 0) {
        return;
    }
    types_name_qualified(&name, t);
    /* The name ends at a byte no name holds, so two names in a row
       stand apart. */
    text_append_bytes(&name, "", 1);
    antl_digest_bytes(d, text_cstr(&name), name.length);
    text_free(&name);
    if (d->named != NULL) {
        add_named(d->named, t);
    }
}

void antl_digest_keeps(struct antl_digest *d, const struct symbol *sym)
{
    antl_digest_u64(d, sym->keep_count);
    antl_digest_bytes(d, sym->keeps, sym->keep_count * sizeof *sym->keeps);
}

/* The function that the default of f names, in the file that declares t
   and in the source alike, or NULL. */
static const struct symbol *default_function(const struct type *t,
                                             const struct struct_field *f)
{
    const struct expr *v = f->value;

    if (antl_default_fn(f) != NULL) {
        return antl_default_fn(f);
    }
    return f->constant == NULL && v != NULL && v->kind == EXPR_NAME &&
                   v->symbol != NULL && v->symbol->kind == SYMBOL_FN &&
                   v->symbol->home != NULL &&
                   antl_name_equals(&t->module, v->symbol->home->module)
               ? v->symbol
               : NULL;
}

/* Add the value v as the file writes it, with the name of a type in the
   place of its index. */
static void digest_value(struct antl_digest *d, const struct const_value *v)
{
    struct writer w;
    struct text bytes = {0};

    memset(&w, 0, sizeof w);
    w.out = &bytes;
    w.digest = d;
    /* No type has an index here, which the writer notes in w alone. */
    antl_put_value(&w, v);
    text_free(&bytes);
}

/* Add the field f of the struct, the union or the class t. */
static void digest_field(struct antl_digest *d, const struct type *t,
                         const struct struct_field *f)
{
    const struct symbol *fn = default_function(t, f);

    antl_digest_bytes(d, f->name.text, f->name.length);
    antl_digest_bytes(d, "", 1);
    antl_digest_type(d, f->type);
    antl_digest_u64(d, (uint64_t)f->bits | (uint64_t)f->form << 8 |
                           (uint64_t)f->owned << 16 |
                           (uint64_t)(fn != NULL) << 17 |
                           (uint64_t)(f->constant != NULL) << 18);
    if (fn != NULL) {
        antl_digest_bytes(d, fn->name.text, fn->name.length);
        antl_digest_bytes(d, "", 1);
    } else if (f->constant != NULL) {
        digest_value(d, f->constant);
    }
}

/* Whether the lowering calls m, or finds the function a copy calls by m,
   where no tree names it. `construct` and `destruct` run with an object,
   an operator hook meets a constraint, and a `concrete fn` takes the
   place of the function of a base. */
static bool called_unnamed(const struct item *m)
{
    return m->kind == ITEM_FN && m->symbol != NULL &&
           (m->contract != FN_PLAIN ||
            (m->is_operator && m->vis == VIS_PUB) ||
            antl_name_equals(&m->name, "construct") ||
            antl_name_equals(&m->name, "destruct"));
}

/* DESIGN: a copy is compiled with the definition of each type that the
   generic names: the layout of a struct, a union and a class, the
   defaults of the fields a literal leaves out, the fields an object owns
   and the values of an enum. None of them stands in the trees. Two
   definitions of one type are therefore two versions of each generic that
   names it, by `G-10` of docs/v2-spec.md. The digest takes the definition
   of each such type once, those that the definitions name in turn. A type
   is noted when its name goes in, so a cycle ends. Of the functions of a
   type, those of called_unnamed go in by their name, their signature and
   their `keep` marks, since they decide what a copy calls. A `construct`
   says whether it runs the one of its base, which the teardown of a
   half-built object asks. The interfaces go in by their name, since
   `json.Custom` alone decides the shape that a copy writes. The tree names every other one that a
   copy calls, and the tables of a library file are checked entry by
   entry. The `///` text and the levels stay out. */
static void digest_definition(struct antl_digest *d, const struct type *t)
{
    size_t i;

    antl_digest_u64(d, (uint64_t)t->kind | (uint64_t)t->is_union << 8 |
                           (uint64_t)t->packed << 9);
    antl_digest_u64(d, t->align);
    antl_digest_u64(d, t->field_count);
    if (t->kind != TYPE_ENUM) {
        /* The base of a class is the type of its first field. */
        for (i = 0; i < t->field_count; i++) {
            digest_field(d, t, &t->fields[i]);
        }
        for (i = 0; i < t->member_count; i++) {
            const struct item *m = t->members[i];
            if (called_unnamed(m)) {
                antl_digest_bytes(d, m->name.text, m->name.length);
                antl_digest_bytes(d, "", 1);
                antl_digest_u64(d, (uint64_t)m->contract |
                                       (uint64_t)m->calls_base << 8);
                antl_digest_type(d, m->symbol->type);
                antl_digest_keeps(d, m->symbol);
            }
        }
        antl_digest_u64(d, t->implement_count);
        for (i = 0; i < t->implement_count; i++) {
            antl_digest_type(d, t->implements[i]);
        }
        return;
    }
    antl_digest_type(d, t->base);
    for (i = 0; i < t->field_count; i++) {
        antl_digest_bytes(d, t->fields[i].name.text, t->fields[i].name.length);
        antl_digest_bytes(d, "", 1);
        antl_digest_u64(d, t->fields[i].number);
    }
}

void antl_digest_start(struct antl_digest *d)
{
    d->hash = IR_HASH_START;
    d->hold = 0;
    d->named = alloc_zeroed(1, sizeof *d->named);
}

uint64_t antl_digest_finish(struct antl_digest *d)
{
    size_t i;

    /* A definition adds the types it names behind the ones there. */
    for (i = 0; i < d->named->count; i++) {
        digest_definition(d, d->named->types[i]);
    }
    antl_digest_drop(d);
    return d->hash;
}

void antl_digest_drop(struct antl_digest *d)
{
    if (d->named != NULL) {
        ptr_index_free(&d->named->index);
        free((void *)d->named->types);
        free(d->named);
        d->named = NULL;
    }
}

uint64_t antl_type_digest(struct type *t)
{
    if (t->definition == 0) {
        struct antl_digest d;
        antl_digest_start(&d);
        add_definition(d.named, t);
        t->definition = antl_digest_finish(&d);
    }
    return t->definition;
}

/* The constant or the function of lib that path names, `f` or `Type.f`, or
   NULL. A path holds one `.` at most. */
static const struct symbol *value_named(const struct interface *lib,
                                        const char *path)
{
    const char *dot = strchr(path, '.');
    struct name owner;
    const struct type *t;
    size_t i;

    if (dot == NULL) {
        for (i = 0; i < lib->item_count; i++) {
            const struct symbol *sym = lib->items[i];
            if (sym->kind != SYMBOL_STRUCT &&
                antl_name_equals(&sym->name, path)) {
                return sym;
            }
        }
        return NULL;
    }
    owner.text = path;
    owner.length = (size_t)(dot - path);
    t = antl_declared_type(lib, &owner);
    for (i = 0; t != NULL && i < t->member_count; i++) {
        if (antl_name_equals(&t->members[i]->name, dot + 1)) {
            return t->members[i]->symbol;
        }
    }
    return NULL;
}

/* Append the path by which value_named finds sym in lib to out. */
static bool value_path(const struct interface *lib, const struct symbol *sym,
                       struct text *out)
{
    size_t i;
    size_t j;

    for (i = 0; i < lib->item_count; i++) {
        if (lib->items[i] == sym) {
            text_append_bytes(out, sym->name.text, sym->name.length);
            return true;
        }
    }
    for (i = 0; i < lib->declared_count; i++) {
        const struct type *t = lib->declared[i];
        for (j = 0; j < t->member_count; j++) {
            const struct item *m = t->members[j];
            if (m->symbol == sym) {
                text_appendf(out, "%.*s.%.*s", (int)t->name.length,
                             t->name.text, (int)m->name.length, m->name.text);
                return value_named(lib, text_cstr(out)) == sym;
            }
        }
    }
    return false;
}

/* The digest of the constant sym, or of the default of its parameter
   param. */
static uint64_t value_digest(const struct symbol *sym, size_t param)
{
    const struct const_value *value = sym->value;
    struct antl_digest d;

    antl_digest_start(&d);
    antl_digest_u64(&d, (uint64_t)sym->kind);
    if (sym->kind != SYMBOL_CONST) {
        bool given = sym->defaults != NULL && param < sym->default_count;
        value = given ? sym->defaults[param].value : NULL;
        antl_digest_u64(&d, given && sym->defaults[param].here);
    }
    if (value != NULL) {
        antl_digest_type(&d, value->type);
        digest_value(&d, value);
    }
    return antl_digest_finish(&d);
}

uint64_t antl_record_digest(const struct interface *lib,
                            enum ir_record_kind kind, const char *name,
                            uint32_t param)
{
    const struct symbol *sym;

    if (kind == IR_RECORD_TYPE) {
        struct name n;
        struct type *t;
        n.text = name;
        n.length = strlen(name);
        t = antl_declared_type(lib, &n);
        return t != NULL ? antl_type_digest(t) : 0;
    }
    sym = value_named(lib, name);
    return sym != NULL && (sym->kind == SYMBOL_CONST) ==
                              (kind == IR_RECORD_CONST)
               ? value_digest(sym, param)
               : 0;
}

/* DESIGN: a function that is no generic is compiled with the definitions
   of the types it uses as a copy is, and so is a copy with those of its
   arguments. The IR of a library file holds the outcome: a default, the
   number of an enum value, the index of a field, a call of `destruct` or
   of an operator. It holds the value of a folded constant and that of a
   parameter that a call leaves out as well. A program over a later
   definition or value would hold two of one item, against `P-7` of
   docs/v2-spec.md. The file therefore records each type of another module
   that the module names or has a value of, each constant it names and each
   default a call of it filled in, with a digest, beside the generics. The
   checker notes them, since the IR keeps no trace of a folded value. A
   constant that names one of a third module has its own value, and the
   file of its module records the third. */
void antl_note_uses(struct ir_module *ir, const struct module *module,
                    const struct interface *const *libraries, size_t count)
{
    struct antl_named named;
    struct text name = {0};
    size_t i;
    size_t j;

    memset(&named, 0, sizeof named);
    for (i = 0; i < module->used_type_count; i++) {
        add_named(&named, module->used_types[i]);
    }
    for (i = 0; i < named.count; i++) {
        const struct type *t = named.types[i];
        const struct item *generic =
            t->type_param_count > 0 ? t->type_params[0]->declared_by : NULL;
        for (j = 0; j < count; j++) {
            struct type *found =
                antl_name_equals(&t->module, libraries[j]->module)
                    ? antl_declared_type(libraries[j], &t->name)
                    : NULL;
            if (found == t && (t->type_param_count == 0 || generic != NULL)) {
                text_free(&name);
                text_append_bytes(&name, t->name.text, t->name.length);
                ir_generic_copy_add(ir, libraries[j]->module, text_cstr(&name),
                                    IR_RECORD_TYPE, 0,
                                    generic != NULL ? generic->digest
                                                    : antl_type_digest(found));
            }
        }
    }
    for (i = 0; i < module->used_value_count; i++) {
        const struct symbol *sym = module->used_values[i].symbol;
        size_t param = module->used_values[i].param;
        text_free(&name);
        if (value_path(sym->home, sym, &name)) {
            ir_generic_copy_add(
                ir, sym->home->module, text_cstr(&name),
                sym->kind == SYMBOL_CONST ? IR_RECORD_CONST : IR_RECORD_DEFAULT,
                (uint32_t)param, value_digest(sym, param));
        }
    }
    text_free(&name);
    ptr_index_free(&named.index);
    free((void *)named.types);
}
