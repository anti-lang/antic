/* The reader of the type table, the constants and the items of a library
   file, with the type parameters, the copies of generics and the structs
   of other modules each names. */

#include "alloc.h"
#include "antl_io.h"

#include <stdlib.h>
#include <string.h>

/* Whether the function type fn of a member of class may take `self`: its
   first parameter is `*class`. A function without `self` may start with
   one as well. */
static bool starts_with_self(const struct type *fn, const struct type *class)
{
    const struct type *first = fn->param_count > 0 ? fn->params[0] : NULL;

    return first != NULL && first->kind == TYPE_POINTER &&
           !first->nullable && first->element == class;
}

/* A bitfield as the checker admits one. Its type is an integer of a fixed
   width, it has no more bits than the integer, and it is not `_`. */
static bool bitfield_fits(const struct struct_field *f)
{
    return !types_field_is_unit_break(f) && types_is_integer(f->type) &&
           !types_is_target_sized(f->type) &&
           f->bits <= (unsigned)types_bits(f->type);
}

/* The type of the index the file holds next, below limit. ANTL_NO_TYPE
   gives NULL where none is allowed. The digest of a generic takes the
   qualified name of the type in place of the index, by the DESIGN of
   struct antl_digest. */
static struct type *read_type_index(struct reader *r, uint32_t limit,
                                    bool none)
{
    uint32_t index;

    antl_digest_hold(r->digest);
    index = antl_get_u32(r);
    antl_digest_release(r->digest);
    if (r->failed) {
        return NULL;
    }
    if (none && index == ANTL_NO_TYPE) {
        antl_digest_bytes(r->digest, "-", 1);
        return NULL;
    }
    if (index >= limit) {
        antl_damaged(r);
        return NULL;
    }
    antl_digest_type(r->digest, r->table[index]);
    return r->table[index];
}

struct type *antl_type_ref(struct reader *r, uint32_t limit)
{
    return read_type_index(r, limit, false);
}

struct type *antl_type_or_none(struct reader *r)
{
    return read_type_index(r, r->table_count, true);
}

/* DESIGN: the body of a generic names private types of its module, and by
   `G-10` of docs/v2-spec.md another module compiles that body. The library
   file of the copy then names them, in the table of a class that the copy
   reads or writes and in a field of a copied class. A public item names a
   private type as well, as the base of a class or the type of a parameter.
   The file of the module declares each and every public type. A program
   still reaches no private one, since the checker looks at the items
   alone. An enum of another module stands among the
   declared types too, so the module is compared. */
struct type *antl_declared_type(const struct interface *lib,
                                const struct name *name)
{
    size_t i;

    for (i = 0; i < lib->declared_count; i++) {
        struct type *t = lib->declared[i];
        if (types_same_name(&t->name, name) &&
            antl_name_equals(&t->module, lib->module)) {
            return t;
        }
    }
    return NULL;
}

/* A struct of another module is the struct that module's library file
   declared. */
static struct type *foreign_struct(struct reader *r, const struct name *module,
                                   const struct name *name)
{
    const struct interface *lib;
    struct type *found;
    size_t i;

    lib = antl_library(r, module);
    if (lib == NULL) {
        antl_fail(r, "needs module `%.*s`", (int)module->length, module->text);
        return NULL;
    }
    found = antl_declared_type(lib, name);
    if (found != NULL) {
        return found;
    }
    /* A copy may name a private generic of another module, which the
       section of the generics of that module declares. */
    for (i = 0; i < lib->generic_count; i++) {
        const struct item *it = lib->generics[i];
        if (it->kind != ITEM_FN && types_same_name(&it->name, name)) {
            return it->symbol->type;
        }
    }
    antl_fail(r, "needs struct `%.*s.%.*s`", (int)module->length, module->text,
              (int)name->length, name->text);
    return NULL;
}

static bool symbolic_op_ok(enum symbolic_kind kind, uint8_t op)
{
    switch (kind) {
    case SYMBOLIC_UNARY:
        return op == TOKEN_MINUS || op == TOKEN_TILDE || op == TOKEN_BANG;
    case SYMBOLIC_CAST:
        return op == TOKEN_AS;
    default:
        return (op >= TOKEN_PLUS && op <= TOKEN_CARET) ||
               (op >= TOKEN_SHL && op <= TOKEN_GE) ||
               (op >= TOKEN_PLUS_WRAP && op <= TOKEN_STAR_WRAP);
    }
}

/* A symbolic value whose types are the first limit entries of the type
   table. */
const struct symbolic *antl_read_symbolic(struct reader *r, uint32_t limit,
                                          int depth)
{
    struct symbolic key;
    uint8_t kind = antl_get_u8(r);

    memset(&key, 0, sizeof key);
    key.kind = (enum symbolic_kind)kind;
    key.type = antl_type_ref(r, limit);
    if (r->failed || kind > SYMBOLIC_CAST || depth > TYPES_NEST_MAX) {
        antl_damaged(r);
        return NULL;
    }
    switch (key.kind) {
    case SYMBOLIC_INT:
        key.value = antl_get_u64(r);
        break;
    case SYMBOLIC_SIZE_OF:
        key.of = antl_type_ref(r, limit);
        break;
    case SYMBOLIC_UNARY:
    case SYMBOLIC_CAST:
    case SYMBOLIC_BINARY:
        key.op = (enum token_kind)antl_get_u8(r);
        if (!r->failed && !symbolic_op_ok(key.kind, (uint8_t)key.op)) {
            antl_damaged(r);
            return NULL;
        }
        key.a = antl_read_symbolic(r, limit, depth + 1);
        if (key.kind == SYMBOLIC_BINARY && !r->failed) {
            key.b = antl_read_symbolic(r, limit, depth + 1);
        }
        break;
    }
    if (r->failed ||
        !(types_is_integer(key.type) || key.type->kind == TYPE_BOOL)) {
        antl_damaged(r);
        return NULL;
    }
    return types_symbolic(r->types, &key);
}

struct field_refs {
    struct type *s;
    uint32_t count;
    struct struct_field *fields;
    uint32_t *types;
    /* The interfaces its header names, each an index into the table. */
    uint32_t implement_count;
    uint32_t *implements;
    /* The public functions of a class body, with the index of the
       function type of each. */
    uint32_t member_count;
    struct item **members;
    uint32_t *member_types;
    /* The constants of a body another module may name, with the index of
       the type of each. */
    uint32_t value_count;
    struct item **values;
    uint32_t *value_types;
};

/* The defaults of the parameters of sym, whose type is in place. */
void antl_read_param_defaults(struct reader *r, struct symbol *sym)
{
    uint32_t count = antl_get_u32(r);
    struct param_default *list;
    uint32_t i;

    if (r->failed || count == 0) {
        return;
    }
    if (sym->type == NULL || sym->type->kind != TYPE_FN ||
        count > sym->type->param_count) {
        antl_damaged(r);
        return;
    }
    list = antl_allocate(r, count, sizeof *list);
    for (i = 0; i < count && !r->failed; i++) {
        uint8_t kind = antl_get_u8(r);
        struct const_value *v;
        memset(&list[i], 0, sizeof list[i]);
        if (kind == 2) {
            list[i].here = true;
        } else if (kind == 1) {
            v = antl_allocate(r, 1, sizeof *v);
            if (!antl_read_value(r, sym->type->params[i], v, 0)) {
                antl_damaged(r);
                return;
            }
            list[i].value = v;
        } else if (kind != 0) {
            antl_damaged(r);
            return;
        }
    }
    sym->defaults = list;
    sym->default_count = count;
}

/* A path, each step of which names a field that its type has. */
static void read_path(struct reader *r, struct fact_path *p)
{
    uint8_t count = antl_get_u8(r);
    size_t i;

    if (count > FACT_STEPS) {
        antl_damaged(r);
        return;
    }
    for (i = 0; i < count && !r->failed; i++) {
        struct fact_step *s = &p->steps[i];
        s->of = antl_type_or_none(r);
        s->index = antl_get_u32(r);
        if (r->failed) {
            return;
        }
        if (s->of == NULL ? s->index > FACT_ELEMENTS
                          : !types_has_fields(s->of) ||
                                s->index >= s->of->field_count) {
            antl_damaged(r);
        }
    }
    p->count = count;
}

static void read_facts(struct reader *r, struct symbol *sym)
{
    uint8_t count = antl_get_u8(r);
    const struct fn_facts *listed = sym->facts;
    size_t params;
    size_t i;

    if (r->failed || count == 0) {
        return;
    }
    if (count > FACTS_MAX || sym->type == NULL || sym->type->kind != TYPE_FN) {
        antl_damaged(r);
        return;
    }
    params = sym->type->param_count;
    sym->facts = antl_allocate(r, 1, sizeof *sym->facts);
    sym->facts->items = antl_allocate(r, count, sizeof *sym->facts->items);
    for (i = 0; i < count && !r->failed; i++) {
        struct fact *f = &sym->facts->items[i];
        uint8_t kind;
        memset(f, 0, sizeof *f);
        f->param = antl_get_u8(r);
        kind = antl_get_u8(r);
        f->stores = kind == 1;
        f->inside = kind == 2;
        f->walked = kind == 3;
        f->to = f->stores ? antl_get_u8(r) : 0;
        if (!r->failed && (kind > 3 || f->param >= params ||
                           (f->stores && f->to != FACT_OUTSIDE &&
                            f->to >= params))) {
            antl_damaged(r);
        }
        read_path(r, &f->from);
        if (!f->stores) {
            read_path(r, &f->in);
        }
    }
    sym->facts->count = r->failed ? 0 : count;
    /* A public generic stands among the items and among the declarations, and
       both say the same of it. */
    if (!r->failed && listed != NULL &&
        (listed->count != count ||
         memcmp(listed->items, sym->facts->items,
                count * sizeof *listed->items) != 0)) {
        antl_damaged(r);
    }
}

/* The writer keeps them out of the digest as well. */
void antl_read_facts(struct reader *r, struct symbol *sym)
{
    antl_digest_hold(r->digest);
    read_facts(r, sym);
    antl_digest_release(r->digest);
}

void antl_read_keeps(struct reader *r, struct symbol *sym)
{
    uint32_t count = antl_get_count(r, 1);
    bool *list;
    bool any = false;
    uint32_t i;

    if (r->failed || count == 0) {
        return;
    }
    list = antl_allocate(r, count, sizeof *list);
    for (i = 0; i < count && !r->failed; i++) {
        list[i] = antl_get_flag(r);
        any = any || list[i];
    }
    if (!any) {
        antl_damaged(r);
        return;
    }
    sym->keeps = list;
    sym->keep_count = count;
}

/* Refuse a type table whose values nest deeper than TYPES_NEST_MAX or
   hold themselves. A type of a library read before was measured by its
   reader. */
static void check_nesting(struct reader *r, uint32_t count)
{
    uint32_t i;

    for (i = 0; i < count && !r->failed; i++) {
        if (types_has_fields(r->table[i]) &&
            types_nest(r->table[i], NULL) != NEST_FITS) {
            antl_damaged(r);
        }
    }
}

/* The constraints as written of a parameter. */
static struct constraint_ref *read_constraint_refs(struct reader *r,
                                                   size_t *count)
{
    uint32_t n = antl_get_count(r, 8);
    struct constraint_ref *refs = antl_allocate(r, n, sizeof *refs);
    uint32_t i;

    for (i = 0; i < n && !r->failed; i++) {
        memset(&refs[i], 0, sizeof refs[i]);
        refs[i].module = antl_get_name(r);
        refs[i].name = antl_get_name(r);
    }
    *count = r->failed ? 0 : n;
    return refs;
}

/* The interfaces of the constraints of a type parameter of the table,
   by their indices, which bind_param puts in place once the table is
   whole. */
struct param_refs {
    struct type *t;
    uint32_t count;
    uint32_t *ifaces;
};

/* A type parameter of the table, entry at, as put_param_type of
   antl_write.c wrote it. The interfaces of its constraints may follow
   it, so their indices go to params. */
static struct type *read_param_type(struct reader *r, uint32_t at,
                                    struct param_refs *params,
                                    uint32_t *param_count)
{
    struct name name = antl_get_name(r);
    uint8_t role = antl_get_u8(r);
    struct type *t;
    uint32_t n;
    uint32_t i;

    if (r->failed) {
        return NULL;
    }
    t = types_param(r->types, name);
    if (role == 1 || role == 2) {
        struct type *owner = antl_type_ref(r, at);
        if (r->failed || owner->kind != TYPE_PARAM || owner->param == NULL ||
            (role == 1 ? owner->walked : owner->indexed) != NULL) {
            antl_damaged(r);
            return NULL;
        }
        if (role == 1) {
            owner->walked = t;
        } else {
            owner->indexed = t;
        }
        t->hook_owner = owner;
    } else if (role == 0) {
        struct type_param *tp = antl_allocate(r, 1, sizeof *tp);
        tp->name = name;
        tp->constraints = read_constraint_refs(r, &tp->constraint_count);
        tp->type = t;
        t->param = tp;
    } else {
        antl_damaged(r);
        return NULL;
    }
    t->hooks = antl_get_u32(r);
    /* One bit stands for each hook a type parameter can meet, below the bit
       of TYPE_PARAM_FLOAT. */
    if ((t->hooks & ~TYPE_PARAM_CLOSED) >> TYPE_PARAM_FLOAT_BIT != 0) {
        antl_damaged(r);
    }
    t->uses = antl_get_u8(r);
    if (t->uses >> TYPE_PARAM_USE_COUNT != 0 ||
        (t->hook_owner != NULL && t->uses != 0)) {
        antl_damaged(r);
        return NULL;
    }
    for (i = 0; i < TYPE_PARAM_USE_COUNT; i++) {
        if ((t->uses & 1u << i) != 0) {
            t->used_in[i] = antl_get_name(r);
        }
    }
    n = antl_get_count(r, 4);
    t->ifaces = antl_allocate(r, n, sizeof *t->ifaces);
    params[*param_count].t = t;
    params[*param_count].count = n;
    params[*param_count].ifaces = antl_allocate(r, n, sizeof (uint32_t));
    for (i = 0; i < n && !r->failed; i++) {
        params[*param_count].ifaces[i] = antl_get_u32(r);
    }
    t->iface_count = 0;
    if (r->failed) {
        return NULL;
    }
    (*param_count)++;
    return t;
}

/* Put the interfaces of the constraints of the parameter p in place,
   now that the table of count entries is whole. Each is an interface
   or an abstract class. */
static void bind_param(struct reader *r, const struct param_refs *p,
                       uint32_t count)
{
    uint32_t i;

    for (i = 0; i < p->count; i++) {
        struct type *iface =
            p->ifaces[i] < count ? r->table[p->ifaces[i]] : NULL;
        if (iface == NULL || iface->kind != TYPE_INTERFACE) {
            antl_damaged(r);
            return;
        }
        p->t->ifaces[i] = iface;
    }
    p->t->iface_count = p->count;
}

/* The parameters of the generic t, which follow its body. */
static void read_type_params(struct reader *r, uint32_t at, struct type *t)
{
    uint32_t n = antl_get_count(r, 4);
    uint32_t i;

    t->type_params = antl_allocate(r, n, sizeof *t->type_params);
    for (i = 0; i < n && !r->failed; i++) {
        struct type *p = antl_type_ref(r, at);
        if (r->failed || p->kind != TYPE_PARAM || p->param == NULL) {
            antl_damaged(r);
            return;
        }
        t->type_params[i] = p;
    }
    if (n == 0) {
        antl_damaged(r);
        return;
    }
    t->type_param_count = n;
    t->generic_ready = true;
}

/* The generic a copy names and its type arguments, or NULL when the file
   is damaged. */
static struct type *read_copy_args(struct reader *r, uint32_t at,
                                   uint8_t kind, struct type ***args_out)
{
    struct type *generic = antl_type_ref(r, at);
    struct type **args;
    size_t i;

    if (r->failed || generic->type_param_count == 0 ||
        generic->kind != (enum type_kind)kind) {
        antl_damaged(r);
        return NULL;
    }
    args = antl_allocate(r, generic->type_param_count, sizeof *args);
    for (i = 0; i < generic->type_param_count && !r->failed; i++) {
        args[i] = antl_type_ref(r, at);
    }
    if (r->failed) {
        return NULL;
    }
    *args_out = args;
    return generic;
}

/* The copy of generic with these arguments that the program has, or
   NULL. Types are interned, so equal arguments are equal pointers. */
static struct type *copy_among(struct type *generic, struct type **args)
{
    struct type *copy;
    size_t i;

    for (copy = generic->copies; copy != NULL; copy = copy->next_copy) {
        bool same = true;
        for (i = 0; i < generic->type_param_count && same; i++) {
            same = copy->args[i] == args[i];
        }
        if (same) {
            return copy;
        }
    }
    return NULL;
}

/* A pointer to an element written before it, with its `?`. */
static struct type *read_pointer(struct reader *r, uint32_t at)
{
    struct type *element = antl_type_ref(r, at);
    uint8_t form = antl_get_u8(r);

    if (form > 1) {
        antl_damaged(r);
    }
    if (element == NULL || r->failed) {
        return NULL;
    }
    return types_pointer_of(r->types, element, form != 0);
}

/* A slice of an element written before it. */
static struct type *read_slice(struct reader *r, uint32_t at)
{
    struct type *element = antl_type_ref(r, at);

    if (element == NULL || r->failed) {
        return NULL;
    }
    return types_slice(r->types, element);
}

/* The element of a `?T` is never a `*U` or a `fn(...)`, which would make
   a `?*U` of it. */
static struct type *read_optional(struct reader *r, uint32_t at)
{
    struct type *t = antl_type_ref(r, at);

    if (t != NULL &&
        ((t->kind == TYPE_POINTER || t->kind == TYPE_FN) &&
         !t->nullable)) {
        antl_damaged(r);
        t = NULL;
    }
    if (t != NULL) {
        t = types_with_none(r->types, t);
    }
    return t;
}

/* An array of a number of elements, or of a length from `size_of`. */
static struct type *read_array(struct reader *r, uint32_t at)
{
    struct type *element = antl_type_ref(r, at);
    struct type *t = NULL;

    if (antl_get_flag(r)) {
        const struct symbolic *length = antl_read_symbolic(r, at, 0);
        if (element != NULL && length != NULL) {
            t = types_array_symbolic(r->types, element, length);
        }
    } else {
        uint64_t length = antl_get_u64(r);
        if (element != NULL && !r->failed && length > 0) {
            t = types_array(r->types, element, length);
        }
    }
    return t;
}

/* A function type: its parameters, its result and the flags of its
   form. */
static struct type *read_fn(struct reader *r, uint32_t at)
{
    uint32_t n = antl_get_count(r, 4);
    struct type **params = antl_allocate(r, n, sizeof *params);
    struct type *t;
    uint8_t flags;
    uint32_t j;

    for (j = 0; j < n && !r->failed; j++) {
        params[j] = antl_type_ref(r, at);
    }
    t = antl_type_ref(r, at);
    flags = antl_get_u8(r);
    if (r->failed) {
        return t;
    }
    /* The out pointer belongs to the `may fail` form alone, and it is
       the last parameter. A function that returns `never` cannot fail. A
       `worker fn` cannot fail and has the form of one word.
       Bit 1 marked a bound function, which `F-12` drops. */
    if (flags > 127 || (flags & 2) != 0 ||
        ((flags & 64) != 0 && (flags & (4 | 16)) != 0) ||
        ((flags & 32) != 0 && (flags & 4) != 0) ||
        ((flags & 8) != 0 &&
         ((flags & 4) == 0 || n == 0 ||
          params[n - 1] == NULL ||
          params[n - 1]->kind != TYPE_POINTER))) {
        antl_damaged(r);
        return NULL;
    }
    t = types_fn_flagged(r->types, params, n, t, (flags & 4) != 0,
                         (flags & 8) != 0);
    if ((flags & 32) != 0) {
        t = types_fn_never(r->types, t);
    }
    if ((flags & 16) != 0) {
        t = types_fn_form(r->types, t, true);
    }
    if ((flags & 64) != 0) {
        t = types_fn_worker(r->types, t, true);
    }
    if ((flags & 1) != 0) {
        t = types_with_none(r->types, t);
    }
    return t;
}

/* The elements name types written before them, so the tuple this
   module reads is the one every other module of the program interns. */
static struct type *read_tuple(struct reader *r, uint32_t at)
{
    uint32_t n = antl_get_count(r, 4);
    struct type **elements = antl_allocate(r, n, sizeof *elements);
    uint32_t j;

    for (j = 0; j < n && !r->failed; j++) {
        elements[j] = antl_type_ref(r, at);
    }
    if (n < 2) {
        antl_damaged(r);
    }
    return r->failed ? NULL : types_tuple(r->types, elements, n);
}

/* `anti.lang.Object`, which the compiler declares, of kind and in the form
   the byte gives, after its module and its name. The file names it in the
   plain form. */
static struct type *read_declared(struct reader *r, uint8_t kind,
                                  uint8_t form)
{
    if (form != ANTL_FORM_PLAIN || kind != (uint8_t)TYPE_CLASS) {
        antl_damaged(r);
        return NULL;
    }
    return types_object(r->types);
}

/* The fields of the struct s, whose types are indices into the table,
   which the reader puts in place once the table is whole. */
static void read_fields(struct reader *r, struct field_refs *s)
{
    uint32_t j;

    s->count = antl_get_count(r, 9);
    s->fields = antl_allocate(r, s->count, sizeof *s->fields);
    s->types = antl_allocate(r, s->count, sizeof *s->types);
    for (j = 0; j < s->count && !r->failed; j++) {
        struct name doc;
        uint8_t form;
        s->fields[j].name = antl_get_name(r);
        s->types[j] = antl_get_u32(r);
        s->fields[j].bits = antl_get_u8(r);
        form = antl_get_u8(r);
        s->fields[j].form = (enum field_form)(form & 15);
        s->fields[j].owned = (form >> 4 & 1) != 0;
        s->fields[j].vis = (enum visibility)antl_get_u8(r);
        /* Bit 5 marked an `atomic` field, bit 6 a `mutable` field of a
           singleton and bit 7 a `transient` field, which no file of this
           version writes. */
        if ((form & 15) > FIELD_TABLE || (form >> 5) != 0 ||
            s->fields[j].vis > VIS_PUB) {
            antl_damaged(r);
        }
        doc = antl_get_name(r);
        s->fields[j].doc.text = doc.text;
        s->fields[j].doc.length = doc.length;
    }
    if (s->count == 0) {
        antl_damaged(r);
    }
}

/* The interfaces that the header of the struct s names, which the reader
   puts in place once the table is whole. */
static void read_implements(struct reader *r, struct field_refs *s)
{
    uint32_t j;

    s->implement_count = antl_get_count(r, 4);
    s->implements =
        antl_allocate(r, s->implement_count, sizeof *s->implements);
    for (j = 0; j < s->implement_count && !r->failed; j++) {
        s->implements[j] = antl_get_u32(r);
    }
}

/* The parameter names the declaration of m wrote, which `anti doc` and
   the generated header print. */
static void read_param_names(struct reader *r, struct item *m,
                             struct symbol *sym)
{
    uint32_t total = antl_get_count(r, 4);
    struct name *names = antl_allocate(r, total, sizeof *names);
    struct param *list = antl_allocate(r, total, sizeof *list);
    uint32_t k;

    for (k = 0; k < total && !r->failed; k++) {
        names[k] = antl_get_name(r);
        memset(&list[k], 0, sizeof list[k]);
        list[k].name = names[k];
    }
    if (total > 0 && !r->failed) {
        sym->params = names;
        m->params = list;
        m->param_count = total;
    }
}

/* The public functions of the body of the class s, each an item with a
   symbol whose type is an index into the table. */
static void read_members(struct reader *r, struct field_refs *s)
{
    uint32_t private_count;
    uint32_t j;

    s->member_count = antl_get_count(r, 8);
    s->members = antl_allocate(r, s->member_count, sizeof *s->members);
    s->member_types =
        antl_allocate(r, s->member_count, sizeof *s->member_types);
    for (j = 0; j < s->member_count && !r->failed; j++) {
        struct item *m = arena_alloc(r->arena, sizeof *m);
        struct symbol *sym = arena_alloc(r->arena, sizeof *sym);
        uint8_t marks;
        struct name note;
        memset(m, 0, sizeof *m);
        memset(sym, 0, sizeof *sym);
        m->name = antl_get_name(r);
        s->member_types[j] = antl_get_u32(r);
        marks = antl_get_u8(r);
        m->contract = (enum fn_contract)(marks & 15);
        m->is_operator = (marks >> 4 & 1) != 0;
        m->may_fail = (marks >> 5 & 1) != 0;
        m->calls_base = (marks >> 6 & 1) != 0;
        m->vis = (enum visibility)antl_get_u8(r);
        if ((marks & 15) > FN_CONCRETE || marks > 127 || m->vis > VIS_PUB ||
            (m->calls_base && (s->s->kind != TYPE_CLASS ||
                               !antl_name_equals(&m->name, "construct")))) {
            antl_damaged(r);
        }
        /* DESIGN: a function of a struct or an enum body is plain. It
           fills no table, so it has no contract. A
           struct has the hooks of `C-20` of docs/v2-spec.md, and an enum
           has none. It is `pub` or private, by `C-4`. */
        if (s->s->kind == TYPE_INTERFACE) {
            /* A function of an interface has no body and is public. */
            if (marks != (FN_ABSTRACT | (marks & 32)) || m->vis != VIS_PUB) {
                antl_damaged(r);
            }
        } else if (s->s->kind != TYPE_CLASS &&
                   ((marks & 15) != 0 ||
                    (m->is_operator && s->s->kind != TYPE_STRUCT) ||
                    (m->vis != VIS_PUB && m->vis != VIS_PRIVATE))) {
            antl_damaged(r);
        }
        note = antl_get_name(r);
        m->doc.text = note.text;
        m->doc.length = note.length;
        m->kind = ITEM_FN;
        m->symbol = sym;
        read_param_names(r, m, sym);
        antl_read_keeps(r, sym);
        sym->kind = SYMBOL_FN;
        sym->item = m;
        sym->home = r->iface;
        sym->may_fail = m->may_fail;
        sym->doc = m->doc;
        s->members[j] = m;
    }
    private_count = antl_get_count(r, 1);
    /* An enum of another module carries an empty body, and the names
       its own library file gave it stay. */
    if (private_count > 0 || s->s->kind != TYPE_ENUM) {
        s->s->private_name_count = private_count;
        s->s->private_names = antl_allocate(r, s->s->private_name_count,
                                          sizeof *s->s->private_names);
    }
    for (j = 0; j < private_count && !r->failed; j++) {
        s->s->private_names[j] = antl_get_name(r);
    }
    s->value_count = antl_get_count(r, 8);
    s->values = antl_allocate(r, s->value_count, sizeof *s->values);
    s->value_types =
        antl_allocate(r, s->value_count, sizeof *s->value_types);
    for (j = 0; j < s->value_count && !r->failed; j++) {
        struct item *m = arena_alloc(r->arena, sizeof *m);
        struct symbol *sym = arena_alloc(r->arena, sizeof *sym);
        struct name note;
        memset(m, 0, sizeof *m);
        memset(sym, 0, sizeof *sym);
        m->name = antl_get_name(r);
        m->vis = (enum visibility)antl_get_u8(r);
        s->value_types[j] = antl_get_u32(r);
        note = antl_get_name(r);
        if (m->vis > VIS_PUB || m->vis == VIS_PRIVATE) {
            antl_damaged(r);
        }
        m->doc.text = note.text;
        m->doc.length = note.length;
        m->kind = ITEM_CONST;
        m->pub = m->vis == VIS_PUB;
        m->symbol = sym;
        sym->kind = SYMBOL_CONST;
        sym->item = m;
        sym->home = r->iface;
        sym->doc = m->doc;
        sym->state = EVAL_DONE;
        s->values[j] = m;
    }
    if (s->s->kind == TYPE_INTERFACE && private_count + s->value_count > 0) {
        antl_damaged(r);
    }
}

/* The marks of the struct t: its flags and its alignment. */
static void read_struct_marks(struct reader *r, struct type *t)
{
    uint8_t flags = antl_get_u8(r);

    t->is_union = (flags & 1) != 0;
    t->packed = (flags & 2) != 0;
    t->has_abstract = (flags & 4) != 0;
    t->align = antl_get_u64(r);
    if (flags > 7 || !antl_align_fits(t->align)) {
        antl_damaged(r);
    }
}

/* A struct, a class or an interface of kind. One the module declares takes
   the next of structs, whose fields and functions the reader binds once
   the table is whole. A copy the program has already stands for the one
   read. */
static struct type *read_struct(struct reader *r, uint32_t at, uint8_t kind,
                                struct field_refs *structs,
                                uint32_t *struct_count)
{
    struct name module = antl_get_name(r);
    struct name name = antl_get_name(r);
    uint8_t struct_form_byte = antl_get_u8(r);
    struct type *generic = NULL;
    struct type **args = NULL;
    struct type *existing = NULL;
    struct field_refs *s;
    struct type *t;

    if (r->failed) {
        return NULL;
    }
    if (struct_form_byte > ANTL_FORM_COPY) {
        antl_damaged(r);
        return NULL;
    }
    /* The type the compiler declares carries the path of `anti.lang`,
       and no library file declares it, that of `anti.lang` included. */
    if (types_names_declared(&module, &name)) {
        return read_declared(r, kind, struct_form_byte);
    }
    if (struct_form_byte == ANTL_FORM_COPY) {
        generic = read_copy_args(r, at, kind, &args);
        if (generic == NULL) {
            return NULL;
        }
        existing = copy_among(generic, args);
    }
    if (struct_form_byte != ANTL_FORM_COPY &&
        !antl_name_equals(&module, r->iface->module)) {
        return foreign_struct(r, &module, &name);
    }
    s = &structs[(*struct_count)++];
    t = types_struct(r->types, module, name);
    t->kind = (enum type_kind)kind;
    s->s = t;
    if (types_has_fields(t)) {
        read_struct_marks(r, t);
        read_fields(r, s);
        read_implements(r, s);
    }
    read_members(r, s);
    if (struct_form_byte == ANTL_FORM_GENERIC) {
        read_type_params(r, at, t);
    } else if (struct_form_byte == ANTL_FORM_COPY && existing != NULL) {
        /* The body read stays behind, and the copy the program
           has already stands for it. */
        t = existing;
    } else if (struct_form_byte == ANTL_FORM_COPY) {
        if (s->member_count > 0) {
            antl_damaged(r);
        }
        t->generic = generic;
        t->args = args;
        /* A copy stands one level above its arguments, as the checker
           makes it, so the limit below holds a chain of copies. */
        t->depth = types_depth_above(args, generic->type_param_count);
        t->next_copy = generic->copies;
        generic->copies = t;
    }
    return t;
}

/* DESIGN: types compare by their address, so an enum of another module is
   the one that the library file of that module declares, as a struct is.
   The record carries its values all the same, and the reader keeps the
   type of the record where that module declares no such enum any more. An
   enum with other values or another underlying integer is another version,
   by the record of antl_note_uses. */
static struct type *declared_enum(struct reader *r, struct type *t)
{
    const struct interface *lib;
    struct type *found;

    if (antl_name_equals(&t->module, r->iface->module)) {
        return t;
    }
    lib = antl_library(r, &t->module);
    found = lib != NULL ? antl_declared_type(lib, &t->name) : NULL;
    return found != NULL && found->kind == TYPE_ENUM ? found : t;
}

/* An enum carries its values, each with a name and a number, then the
   body that its module gives it. Its slot of structs takes the functions
   and the constants, which the reader binds once the table is whole. */
static struct type *read_enum(struct reader *r, uint32_t at,
                              struct field_refs *structs,
                              uint32_t *struct_count)
{
    struct field_refs *s;
    struct name module = antl_get_name(r);
    struct name name = antl_get_name(r);
    struct type *base;
    uint32_t n;
    struct struct_field *values;
    struct type *t;
    uint32_t j;

    if (r->failed) {
        return NULL;
    }
    base = antl_type_ref(r, at);
    n = antl_get_count(r, 8);
    values = antl_allocate(r, n, sizeof *values);
    /* The values of an enum are integers. */
    t = base != NULL && types_is_integer(base)
            ? types_enum(r->types, module, name, base)
            : NULL;
    for (j = 0; j < n && !r->failed; j++) {
        struct name doc;
        memset(&values[j], 0, sizeof values[j]);
        values[j].name = antl_get_name(r);
        values[j].number = antl_get_u64(r);
        values[j].type = t;
        doc = antl_get_name(r);
        values[j].doc.text = doc.text;
        values[j].doc.length = doc.length;
    }
    if (t == NULL) {
        antl_damaged(r);
        return NULL;
    }
    if (!r->failed) {
        types_set_fields(r->types, t, values, n);
    }
    s = &structs[(*struct_count)++];
    s->s = t;
    read_members(r, s);
    return r->failed ? t : declared_enum(r, t);
}

/* The entry at of the table, whose kind is read. */
static struct type *read_type(struct reader *r, uint32_t at,
                              struct field_refs *structs,
                              uint32_t *struct_count,
                              struct param_refs *params,
                              uint32_t *param_count)
{
    uint8_t kind = antl_get_u8(r);

    switch (kind) {
    case TYPE_POINTER:
        return read_pointer(r, at);
    case TYPE_SLICE:
        return read_slice(r, at);
    case TYPE_OPTIONAL:
        return read_optional(r, at);
    case TYPE_ARRAY:
        return read_array(r, at);
    case TYPE_FN:
        return read_fn(r, at);
    case TYPE_TUPLE:
        return read_tuple(r, at);
    case TYPE_STRUCT:
    case TYPE_CLASS:
    case TYPE_INTERFACE:
        return read_struct(r, at, kind, structs, struct_count);
    case TYPE_PARAM:
        return read_param_type(r, at, params, param_count);
    case TYPE_ENUM:
        return read_enum(r, at, structs, struct_count);
    /* The tree of a generic carries the type of `none` before a
       context gives it one. It carries the error type as well, on
       the name of a module before a `.`, which no pass reads. */
    default:
        if (kind <= TYPE_ERROR) {
            return types_builtin(r->types, (enum type_kind)kind);
        }
        antl_damaged(r);
        return NULL;
    }
}

/* Whether a field may have the type t as its form gives it. No field
   has `void`, the type of `none` or the error type, which the type
   table carries for the trees. The base of a class is a class, and
   lowering finds it by the name `super`. */
static bool field_type_fits(const struct type *t, const struct struct_field *f)
{
    static const struct name super_name = {"super", 5};

    if (t->kind == TYPE_VOID || t->kind == TYPE_NONE ||
        t->kind == TYPE_ERROR) {
        return false;
    }
    return f->form != FIELD_BASE ||
           (t->kind == TYPE_CLASS && types_same_name(&f->name, &super_name));
}

/* Put the interfaces that the header of the struct s names in place. */
static void bind_implements(struct reader *r, const struct field_refs *s,
                            uint32_t count)
{
    struct type **list = antl_allocate(r, s->implement_count, sizeof *list);
    uint32_t j;

    for (j = 0; j < s->implement_count; j++) {
        list[j] = s->implements[j] < count ? r->table[s->implements[j]] : NULL;
        if (list[j] == NULL || list[j]->kind != TYPE_INTERFACE ||
            s->s->is_union) {
            antl_damaged(r);
            return;
        }
    }
    s->s->implements = list;
    s->s->implement_count = s->implement_count;
}

/* Check that the struct or class t gives every function of the interfaces
   its header names, as check_implementation of sema_class.c does. The
   types of a function of a generic name its parameters, so the count of
   the parameters stands for the signature there. An interface of another
   module may come from a later library than the one the file was built
   against, so the message names the function that t lacks there. */
static void check_implements(struct reader *r, const struct type *t)
{
    size_t i;
    size_t j;

    for (i = 0; i < t->implement_count; i++) {
        const struct type *iface = t->implements[i];
        for (j = 0; j < iface->member_count; j++) {
            const struct type *want = iface->members[j]->symbol->type;
            const struct item *m = sema_implementation(t, iface->members[j]);
            const struct type *got = m != NULL ? m->symbol->type : NULL;
            struct text class_name = {0};
            struct text iface_name = {0};
            if (got != NULL && m->has_self &&
                (m->vis == VIS_PUB || types_hides_interface(t, iface)) &&
                got->kind == TYPE_FN &&
                got->param_count == want->param_count &&
                (t->generic != NULL || iface->generic != NULL ||
                 m->owner != NULL || types_same_besides_self(got, want))) {
                continue;
            }
            if (types_same_name(&t->module, &iface->module)) {
                antl_damaged(r);
                return;
            }
            types_name_qualified(&class_name, t);
            types_name_qualified(&iface_name, iface);
            antl_fail(r, "fills the table of `%s` without `%s.%.*s`, and the "
                         "library holds it at slot %zu",
                      text_cstr(&class_name), text_cstr(&iface_name),
                      (int)iface->members[j]->name.length,
                      iface->members[j]->name.text, TABLE_FIRST + j);
            text_free(&class_name);
            text_free(&iface_name);
            return;
        }
    }
}

/* Check that every `operator fn` of t has the name and the signature of a
   hook, as check_operator_item of sema_class.c does. The checker gives a
   call of any other no type. The types of all structs are in place, since
   the hook `iter` gives a type with the hook `next`. */
static void check_hooks(struct reader *r, const struct type *t)
{
    size_t i;

    for (i = 0; t->generic == NULL && i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind == ITEM_FN && m->is_operator &&
            (!sema_operator_named(&m->name) || !sema_hook_well_formed(m))) {
            antl_damaged(r);
            return;
        }
    }
}

/* Put the types of the fields and the functions of the struct s in
   place, now that the table of count entries is whole. */
static void bind_struct(struct reader *r, struct field_refs *s,
                        uint32_t count)
{
    uint32_t j;

    for (j = 0; j < s->count; j++) {
        if (s->types[j] >= count ||
            !field_type_fits(r->table[s->types[j]], &s->fields[j]) ||
            (s->fields[j].form == FIELD_BASE &&
             (j != 0 || s->s->kind != TYPE_CLASS))) {
            antl_damaged(r);
            break;
        }
        s->fields[j].type = r->table[s->types[j]];
        if (s->fields[j].bits != 0 && !bitfield_fits(&s->fields[j])) {
            antl_damaged(r);
            break;
        }
    }
    if (!r->failed && types_has_fields(s->s)) {
        types_set_fields(r->types, s->s, s->fields, s->count);
        /* The base of a class is the type of its field 0, so the
           chain is whole once the field types are in place. */
        if (s->s->kind == TYPE_CLASS && s->count > 0 &&
            s->fields[0].form == FIELD_BASE) {
            s->s->base = s->fields[0].type;
        }
        bind_implements(r, s, count);
    }
    /* DESIGN: a class of a library carries the public functions of
       its body. The reader builds one item per function. It has the
       name `T.f` of its symbol, so a call resolves and
       reaches the symbol the library defines. */
    for (j = 0; j < s->member_count && !r->failed; j++) {
        struct item *m = s->members[j];
        struct type *fn;
        if (s->member_types[j] >= count) {
            antl_damaged(r);
            break;
        }
        /* A member is a function. It takes `self` when its first
           parameter is a pointer to the class, as the checker makes
           it, and no name the declaration wrote stands for it. The
           names are the parameters less `self` and less the out
           pointer of `may fail`. */
        fn = r->table[s->member_types[j]];
        if (fn->kind != TYPE_FN) {
            antl_damaged(r);
            break;
        }
        m->has_self = starts_with_self(fn, s->s) &&
                      fn->param_count >
                          m->param_count + (fn->has_out ? 1u : 0u);
        if (fn->param_count != m->param_count + (m->has_self ? 1u : 0u) +
                                   (fn->has_out ? 1u : 0u) ||
            m->symbol->keep_count > fn->param_count ||
            (s->s->kind == TYPE_INTERFACE && !m->has_self)) {
            antl_damaged(r);
            break;
        }
        m->pub = types_in_table(m, s->s->kind == TYPE_CLASS);
        m->symbol->type = fn;
        m->symbol->name =
            types_member_symbol(r->arena, &s->s->name, m);
    }
    for (j = 0; j < s->value_count && !r->failed; j++) {
        struct item *m = s->values[j];
        if (s->value_types[j] >= count) {
            antl_damaged(r);
            break;
        }
        m->symbol->type = r->table[s->value_types[j]];
        m->symbol->name = types_member_symbol(r->arena, &s->s->name, m);
    }
    if (!r->failed && s->member_count + s->value_count > 0) {
        struct item **all = antl_allocate(r, s->member_count + s->value_count,
                                          sizeof *all);
        if (s->member_count > 0) {
            memcpy(all, s->members, s->member_count * sizeof *all);
        }
        if (s->value_count > 0) {
            memcpy(all + s->member_count, s->values,
                   s->value_count * sizeof *all);
        }
        s->s->members = all;
        s->s->member_count = s->member_count + s->value_count;
    }
}

/* The constants that the fields of t take by default, and the defaults
   and owned parameters of the functions of s. */
static void read_struct_defaults(struct reader *r, const struct field_refs *s)
{
    struct type *t = s->s;
    uint32_t j;

    for (j = 0; types_has_fields(t) && j < t->field_count && !r->failed;
         j++) {
        struct const_value *v;
        uint8_t mark = antl_get_u8(r);
        if (mark == 0) {
            continue;
        }
        if (mark == 2) {
            r->fn_defaults =
                alloc_grow(r->fn_defaults, &r->fn_capacity, r->fn_count,
                           sizeof *r->fn_defaults);
            r->fn_defaults[r->fn_count].field = &t->fields[j];
            r->fn_defaults[r->fn_count].name = antl_get_name(r);
            r->fn_defaults[r->fn_count].type =
                antl_type_ref(r, r->table_count);
            r->fn_count++;
            continue;
        }
        if (mark != 1) {
            antl_damaged(r);
            break;
        }
        v = antl_allocate(r, 1, sizeof *v);
        if (!antl_read_value(r, t->fields[j].type, v, 0)) {
            antl_damaged(r);
            break;
        }
        t->fields[j].constant = v;
    }
    for (j = 0; j < s->member_count && !r->failed; j++) {
        antl_read_param_defaults(r, s->members[j]->symbol);
        antl_read_facts(r, s->members[j]->symbol);
    }
    for (j = 0; j < s->value_count && !r->failed; j++) {
        struct symbol *sym = s->values[j]->symbol;
        struct const_value *v;
        v = antl_allocate(r, 1, sizeof *v);
        if (!antl_read_value(r, sym->type, v, 0)) {
            antl_damaged(r);
            break;
        }
        sym->value = v;
    }
}

/* Keep the types the file declares, apart from the copies of generics, for
   the files that name one. */
static void keep_declared(struct reader *r, const struct field_refs *structs,
                          uint32_t count)
{
    struct interface *iface = r->iface;
    uint32_t i;

    iface->declared = antl_allocate(r, count, sizeof *iface->declared);
    for (i = 0; i < count; i++) {
        if (structs[i].s->generic == NULL) {
            iface->declared[iface->declared_count++] = structs[i].s;
        }
    }
}

void antl_read_types(struct reader *r)
{
    uint32_t count = antl_get_count(r, 1);
    struct field_refs *structs =
        alloc_zeroed((size_t)count + 1, sizeof *structs);
    struct param_refs *params =
        alloc_zeroed((size_t)count + 1, sizeof *params);
    uint32_t struct_count = 0;
    uint32_t param_count = 0;
    uint32_t i;

    r->table = antl_allocate(r, count, sizeof *r->table);
    /* An entry deeper than TYPES_NEST_MAX is refused as the checker
       refuses one the program writes. Each entry is built over earlier
       ones, so no entry gets deeper than the limit and one. */
    for (i = 0; i < count && !r->failed; i++) {
        struct type *t =
            read_type(r, i, structs, &struct_count, params, &param_count);
        if (t == NULL || t->depth > TYPES_NEST_MAX) {
            antl_damaged(r);
        }
        r->table[i] = t;
    }
    r->table_count = r->failed ? 0 : count;
    for (i = 0; i < struct_count && !r->failed; i++) {
        bind_struct(r, &structs[i], count);
    }
    for (i = 0; i < param_count && !r->failed; i++) {
        bind_param(r, &params[i], count);
    }
    /* A copy has the functions of its generic, whose types name the
       parameters. The checker puts the arguments in at each use. */
    for (i = 0; i < struct_count && !r->failed; i++) {
        struct type *t = structs[i].s;
        if (t->generic != NULL) {
            t->members = t->generic->members;
            t->member_count = t->generic->member_count;
        }
    }
    for (i = 0; i < struct_count && !r->failed; i++) {
        check_implements(r, structs[i].s);
        check_hooks(r, structs[i].s);
    }
    for (i = 0; i < struct_count && !r->failed; i++) {
        read_struct_defaults(r, &structs[i]);
    }
    if (!r->failed) {
        keep_declared(r, structs, struct_count);
        check_nesting(r, count);
    }
    free(structs);
    free(params);
}

/* A constant of type t. Aggregates hold one value per element or field,
   which the constant evaluator relies on. */
bool antl_read_value(struct reader *r, struct type *of, struct const_value *v,
                     int depth)
{
    uint8_t kind = antl_get_u8(r);
    struct type *t = of;
    uint32_t i;
    uint32_t n;

    memset(v, 0, sizeof *v);
    v->type = of;
    v->kind = (enum const_kind)kind;
    if (r->failed || depth > TYPES_NEST_MAX) {
        antl_damaged(r);
        return false;
    }
    /* A constant of a `?T` is `none` or the value of its T, as the tree
       of lower_store_constant reads it, and keeps the type `?T`. */
    while (t->kind == TYPE_OPTIONAL && kind != CONST_NULL) {
        t = t->element;
    }
    switch (kind) {
    case CONST_INT:
        v->as.integer = antl_get_u64(r);
        return !r->failed && (types_is_integer(t) || t->kind == TYPE_BOOL ||
                              t->kind == TYPE_ENUM);
    case CONST_FLOAT: {
        uint64_t bits = antl_get_u64(r);
        memcpy(&v->as.floating, &bits, sizeof bits);
        return !r->failed && types_is_float(t);
    }
    case CONST_BOOL:
        v->as.boolean = antl_get_flag(r);
        return !r->failed && t->kind == TYPE_BOOL;
    case CONST_CHAR:
        v->as.character = antl_get_u32(r);
        return !r->failed && t->kind == TYPE_CHAR;
    case CONST_NULL:
        /* `none` stands for a pointer or a function that may be none,
           and for a `?T`. The optionals that hold it lie around it. */
        v->as.holders = antl_get_u32(r);
        if (r->failed || v->as.holders > types_optional_depth(t)) {
            return false;
        }
        for (i = 0; i < v->as.holders; i++) {
            t = t->element;
        }
        return ((t->kind == TYPE_POINTER || t->kind == TYPE_FN) &&
                t->nullable) ||
               t->kind == TYPE_OPTIONAL;
    case CONST_TEXT: {
        struct name bytes = antl_get_name(r);
        v->as.text.bytes = bytes.text;
        v->as.text.length = bytes.length;
        /* Text is a `str` or the bytes of `b"..."`. */
        return !r->failed &&
               (t->kind == TYPE_STR ||
                (t->kind == TYPE_SLICE && t->element->kind == TYPE_U8));
    }
    case CONST_SYMBOLIC:
        v->as.symbolic = antl_read_symbolic(r, r->table_count, 0);
        return !r->failed && v->as.symbolic->type == t;
    case CONST_ARRAY:
    case CONST_STRUCT:
        n = antl_get_count(r, 1);
        if (r->failed || (kind == CONST_ARRAY
                              ? t->kind != TYPE_ARRAY || n != t->length
                              : !types_has_fields(t) ||
                                    n != t->field_count)) {
            return false;
        }
        v->as.aggregate.count = n;
        v->as.aggregate.items =
            antl_allocate(r, n, sizeof *v->as.aggregate.items);
        for (i = 0; i < n; i++) {
            struct type *item = kind == CONST_ARRAY ? t->element
                                                    : t->fields[i].type;
            if (!antl_read_value(r, item, &v->as.aggregate.items[i],
                                 depth + 1)) {
                return false;
            }
            /* A field a class literal leaves out stands in the value of
               a class alone, and its base is a value of the base. */
            if (v->as.aggregate.items[i].kind == CONST_DEFAULT &&
                (kind != CONST_STRUCT || t->kind != TYPE_CLASS ||
                 t->fields[i].form == FIELD_BASE)) {
                return false;
            }
        }
        return true;
    case CONST_DEFAULT:
        return depth > 0;
    /* The one value of a repeated array, whose count its type gives. */
    case CONST_REPEAT:
        if (t->kind != TYPE_ARRAY) {
            return false;
        }
        v->as.aggregate.count = 1;
        v->as.aggregate.items =
            antl_allocate(r, 1, sizeof *v->as.aggregate.items);
        return antl_read_value(r, t->element, &v->as.aggregate.items[0],
                               depth + 1) &&
               v->as.aggregate.items[0].kind != CONST_DEFAULT;
    default:
        return false;
    }
}

void antl_read_fn_defaults(struct reader *r)
{
    size_t i;
    size_t j;

    for (i = 0; i < r->fn_count && !r->failed; i++) {
        struct symbol *found = NULL;
        struct expr *e;
        for (j = 0; j < r->iface->item_count && found == NULL; j++) {
            struct symbol *sym = r->iface->items[j];
            if (sym->kind == SYMBOL_FN &&
                types_same_name(&sym->name, &r->fn_defaults[i].name)) {
                found = sym;
            }
        }
        /* A function the file does not make public is a symbol of the
           module alone, which its object defines. */
        if (found == NULL) {
            found = arena_alloc(r->arena, sizeof *found);
            memset(found, 0, sizeof *found);
            found->kind = SYMBOL_FN;
            found->name = r->fn_defaults[i].name;
            found->type = r->fn_defaults[i].type;
            found->home = r->iface;
            found->state = EVAL_DONE;
        }
        if (found->type == NULL || found->type->kind != TYPE_FN) {
            antl_damaged(r);
            break;
        }
        e = arena_alloc(r->arena, sizeof *e);
        memset(e, 0, sizeof *e);
        e->kind = EXPR_NAME;
        e->as.name = found->name;
        e->symbol = found;
        e->type = found->type;
        r->fn_defaults[i].field->value = e;
    }
    free(r->fn_defaults);
    r->fn_defaults = NULL;
    r->fn_count = 0;
}

void antl_read_items(struct reader *r)
{
    struct interface *iface = r->iface;
    uint32_t count = antl_get_count(r, 14);
    uint32_t i;

    iface->items = antl_allocate(r, count, sizeof *iface->items);
    r->marked_generic = antl_allocate(r, count, sizeof *r->marked_generic);
    for (i = 0; i < count && !r->failed; i++) {
        struct symbol *sym = arena_alloc(r->arena, sizeof *sym);
        uint8_t kind = antl_get_u8(r);
        bool generic = false;
        bool ok;
        sym->name = antl_get_name(r);
        sym->type = antl_type_ref(r, r->table_count);
        {
            uint8_t marks = antl_get_u8(r);
            sym->exported = (marks & 1) != 0;
            sym->may_fail = (marks >> 1 & 1) != 0;
            sym->worker = (marks >> 2 & 1) != 0;
            /* A generic function is linked to its declaration once the
               section of the generics is read. */
            generic = (marks >> 3 & 1) != 0;
            if (marks > 15 || (generic && kind != SYMBOL_FN)) {
                antl_damaged(r);
            }
        }
        sym->spelled = antl_get_u32(r);
        if (sym->spelled >= TYPES_SPELL_C_DOUBLE << 1) {
            antl_damaged(r);
        }
        /* Each record holds three names of four bytes of length at the
           least. A record with an empty name or qualifier names no type,
           so the file is damaged. */
        sym->qual_count = antl_get_count(r, 12);
        if (sym->qual_count > 0 && !r->failed) {
            struct type_spelling *quals =
                antl_allocate(r, sym->qual_count, sizeof *quals);
            size_t j;
            for (j = 0; j < sym->qual_count && !r->failed; j++) {
                quals[j].module = antl_get_name(r);
                quals[j].name = antl_get_name(r);
                quals[j].qualifier = antl_get_name(r);
                if (!r->failed && (quals[j].module.length == 0 ||
                                   quals[j].name.length == 0 ||
                                   quals[j].qualifier.length == 0)) {
                    antl_damaged(r);
                }
            }
            sym->quals = quals;
        }
        {
            struct name doc = antl_get_name(r);
            sym->doc.text = doc.text;
            sym->doc.length = doc.length;
        }
        /* No class is exported, so a file that says so is damaged. */
        if (sym->exported && sym->type != NULL &&
            sym->type->kind == TYPE_CLASS) {
            antl_damaged(r);
        }
        if (sym->exported && kind == SYMBOL_STRUCT && sym->type != NULL) {
            sym->type->item_exported = true;
        }
        sym->kind = (enum symbol_kind)kind;
        sym->state = EVAL_DONE;
        sym->home = iface;
        if (r->failed) {
            break;
        }
        switch (kind) {
        case SYMBOL_FN:
        case SYMBOL_EXTERN_FN:
            ok = sym->type->kind == TYPE_FN;
            if (ok) {
                size_t j;
                struct name *names = antl_allocate(r, sym->type->param_count,
                                                   sizeof *names);
                for (j = 0; j < sym->type->param_count; j++) {
                    names[j] = antl_get_name(r);
                }
                sym->params = names;
                antl_read_param_defaults(r, sym);
                antl_read_facts(r, sym);
                antl_read_keeps(r, sym);
                ok = sym->keep_count <= sym->type->param_count;
            }
            if (kind == SYMBOL_EXTERN_FN) {
                sym->variadic = antl_get_flag(r);
            }
            ok = ok && !r->failed;
            break;
        case SYMBOL_STRUCT:
            /* A struct, a class and an enum share this symbol kind, and
               the item has the name of its type. */
            ok = (types_has_fields(sym->type) ||
                  sym->type->kind == TYPE_ENUM ||
                  sym->type->kind == TYPE_INTERFACE) &&
                 types_same_name(&sym->type->name, &sym->name) &&
                 antl_name_equals(&sym->type->module, iface->module);
            break;
        case SYMBOL_CONST: {
            struct const_value *value = arena_alloc(r->arena, sizeof *value);
            ok = antl_read_value(r, sym->type, value, 0);
            sym->value = value;
            break;
        }
        case SYMBOL_GLOBAL:
            /* A public module variable. Its value stands in the object of
               its module alone, and its type is one `P-5` allows. */
            ok = antl_verify_variable_type(sym->type);
            break;
        default:
            ok = false;
            break;
        }
        if (!ok) {
            antl_damaged(r);
        }
        r->marked_generic[iface->item_count] = generic;
        iface->items[iface->item_count++] = sym;
    }
}
