/* The types that a text of `anti.json` may name, which the runtime reads as
   `anti_rt_shapes`, by `J-1` and `J-4` of docs/v2-spec.md. */

#include <stdlib.h>
#include <string.h>

#include "../rt/shape.h"
#include "alloc.h"
#include "reach.h"
#include "rt_abi.h"
#include "text.h"
#include "types.h"
#include "whole_parts.h"

/* The prefixes of the runtime functions of the writer and the reader. Each
   file that holds one reads the list. */
#define WRITER_PREFIX "anti_rt_writer_"
#define READER_PREFIX "anti_rt_reader_"

/* The ways a place may be `own`. */
#define OWN_COUNT (ANTI_OWN_ELEMENTS + 1)

/* A class or a struct that the program reads or writes. */
struct found {
    uint32_t shape;
    /* The class of a field and the class below it that led here, or IR_NO_INDEX
       for a type that the program names itself. */
    uint32_t field;
    uint32_t below;
};

struct shapes {
    struct ir_module *m;
    uint32_t *defined;
    /* The definition of every class and struct of the program. */
    uint32_t *types;
    size_t type_count;
    /* What the walk found, in its order, and one mark for each global. */
    struct found *found;
    size_t found_count;
    bool *listed;
    bool *walked[OWN_COUNT];
    /* The field that the walk stands at, with the type that declares it, or
       NULL for the type of a call. */
    const struct ir_const *owner;
    const struct ir_const *field;
    /* The first type with a form of its own that a place without one may hold,
       and the field of the place. */
    struct {
        uint32_t type;
        const struct ir_const *owner;
        const struct ir_const *field;
    } form;
    /* The interfaces of the `own` fields, by the global that names each. */
    uint32_t *interfaces;
    size_t interface_count;
};

bool whole_reads_shapes(const struct ir_module *m, const struct ir_reach *r)
{
    size_t i;

    for (i = 0; i < m->function_count; i++) {
        const struct ir_function *f = m->functions[i];
        if (r->functions[i] && f->module == NULL &&
            (strncmp(f->name, WRITER_PREFIX, sizeof WRITER_PREFIX - 1) == 0 ||
             strncmp(f->name, READER_PREFIX, sizeof READER_PREFIX - 1) == 0)) {
            return true;
        }
    }
    return false;
}

/* The definition of the global g, which g may be itself. */
static uint32_t definition(const struct shapes *s, uint32_t g)
{
    return s->defined[g] != IR_NO_INDEX ? s->defined[g] : g;
}

/* The global that item of the constant c names, or IR_NO_INDEX for none. */
static uint32_t named(const struct shapes *s, const struct ir_const *c,
                      size_t item)
{
    if (c == NULL || c->kind != IR_CONST_AGG || item >= c->item_count ||
        c->items[item].kind != IR_CONST_ADDR) {
        return IR_NO_INDEX;
    }
    return definition(s, c->items[item].global);
}

static const struct ir_const *value_of(const struct shapes *s, uint32_t g)
{
    return g == IR_NO_INDEX ? NULL : s->m->globals[g]->value;
}

static uint64_t kind_of(const struct ir_const *shape)
{
    return shape->items[RT_SHAPE_KIND].integer;
}

/* Append the text that the item at of the shape names. */
static void put_text(const struct shapes *s, struct text *out,
                     const struct ir_const *shape, size_t at)
{
    uint32_t g = named(s, shape, at);

    if (g != IR_NO_INDEX) {
        text_append(out, (const char *)s->m->globals[g]->bytes);
    }
}

/* Whether the class shape is up or stands below it. The checker refuses the
   root behind an `own` pointer, so up is a class of a module. */
static bool is_below(const struct shapes *s, uint32_t shape, uint32_t up)
{
    while (shape != IR_NO_INDEX && shape != up) {
        shape = named(s, value_of(s, shape), RT_SHAPE_PARENT);
    }
    return shape == up;
}

static void list(struct shapes *s, uint32_t shape, uint32_t field,
                 uint32_t below)
{
    struct found *f;

    if (s->listed[shape]) {
        return;
    }
    s->listed[shape] = true;
    f = &s->found[s->found_count++];
    f->shape = shape;
    f->field = field;
    f->below = below;
}

static void walk_value(struct shapes *s, uint32_t shape, enum anti_own own,
                       const struct found *from);

/* DESIGN: a form of its own names no class. Where the place names none either,
   behind an interface or a base without such a form, the reader has no way to
   the class, so the text would never read back. The pass refuses the type
   there, and the form of the place itself is read as `J-6` says. */
static void check_form(struct shapes *s, uint32_t type)
{
    if (s->form.type == IR_NO_INDEX &&
        named(s, value_of(s, type), RT_SHAPE_CUSTOM) != IR_NO_INDEX) {
        s->form.type = type;
        s->form.owner = s->owner;
        s->form.field = s->field;
    }
}

/* The types behind the interface that the pointer shape names. */
static void walk_interface(struct shapes *s, uint32_t shape)
{
    uint32_t mark = named(s, value_of(s, shape), RT_SHAPE_INTERFACE);
    size_t i;
    size_t k;

    for (i = 0; i < s->interface_count; i++) {
        if (s->interfaces[i] == mark) {
            return;
        }
    }
    s->interfaces[s->interface_count++] = mark;
    for (i = 0; i < s->m->interface_table_count; i++) {
        const struct ir_interface_table *t = &s->m->interface_tables[i];
        uint32_t type;
        if (definition(s, t->interface) != mark) {
            continue;
        }
        type = named(s, value_of(s, definition(s, t->table)),
                     ANTI_INTERFACE_TYPE);
        for (k = 0; k < s->type_count; k++) {
            if (named(s, value_of(s, s->types[k]), RT_SHAPE_DESCRIPTOR) ==
                type) {
                check_form(s, s->types[k]);
                list(s, s->types[k], shape, s->types[k]);
            }
        }
    }
}

/* A class behind an `own` pointer, with every class below it. */
static void walk_class(struct shapes *s, uint32_t shape,
                       const struct found *from)
{
    bool plain = named(s, value_of(s, shape), RT_SHAPE_CUSTOM) == IR_NO_INDEX;
    size_t i;

    list(s, shape, from->field, from->below);
    for (i = 0; i < s->type_count; i++) {
        uint32_t type = s->types[i];
        if (type != shape &&
            kind_of(value_of(s, type)) == ANTI_SHAPE_CLASS &&
            is_below(s, type, shape)) {
            if (plain) {
                check_form(s, type);
            }
            list(s, type, shape, type);
        }
    }
}

/* What a value of the shape reaches. from is the type that holds it. */
static void walk_value(struct shapes *s, uint32_t shape, enum anti_own own,
                       const struct found *from)
{
    const struct ir_const *c = value_of(s, shape);
    uint32_t element;
    size_t i;

    if (c == NULL || s->walked[own][shape]) {
        return;
    }
    s->walked[own][shape] = true;
    element = named(s, c, RT_SHAPE_ELEMENT);
    switch (kind_of(c)) {
    case ANTI_SHAPE_POINTER:
        if (own == ANTI_OWN_NONE || value_of(s, element) == NULL) {
            return;
        }
        if (kind_of(value_of(s, element)) == ANTI_SHAPE_CLASS) {
            walk_class(s, element, from);
        } else {
            walk_value(s, element, ANTI_OWN_NONE, from);
        }
        return;
    case ANTI_SHAPE_INTERFACE:
        if (own != ANTI_OWN_NONE) {
            walk_interface(s, shape);
        }
        return;
    case ANTI_SHAPE_SLICE:
        walk_value(s, element, anti_own_inside(own), from);
        return;
    case ANTI_SHAPE_ARRAY:
        walk_value(s, element, ANTI_OWN_NONE, from);
        return;
    case ANTI_SHAPE_TUPLE:
    case ANTI_SHAPE_OPTIONAL: {
        const struct ir_const *fields =
            value_of(s, named(s, c, RT_SHAPE_FIELDS));
        for (i = 0; fields != NULL && i < fields->item_count; i++) {
            walk_value(s, named(s, &fields->items[i], RT_SHAPE_FIELD_SHAPE),
                       ANTI_OWN_NONE, from);
        }
        return;
    }
    case ANTI_SHAPE_STRUCT:
    case ANTI_SHAPE_CLASS: {
        const struct ir_const *args = value_of(s, named(s, c, RT_SHAPE_ARGS));
        for (i = 0; args != NULL && i < args->item_count; i++) {
            walk_value(s, named(s, args, i),
                       anti_own_inside(own), from);
        }
        list(s, shape, from->field, from->below);
        return;
    }
    default:
        return;
    }
}

/* The fields of the type f, and its base. */
static void walk_fields(struct shapes *s, struct found f)
{
    const struct ir_const *c = value_of(s, f.shape);
    const struct ir_const *fields = value_of(s, named(s, c, RT_SHAPE_FIELDS));
    uint32_t parent = named(s, c, RT_SHAPE_PARENT);
    size_t i;

    /* A form of its own reads no field, those of the base neither. */
    if (named(s, c, RT_SHAPE_CUSTOM) != IR_NO_INDEX) {
        return;
    }
    if (parent != IR_NO_INDEX && value_of(s, parent) != NULL) {
        list(s, parent, f.field, f.below);
    }
    for (i = 0; fields != NULL && i < fields->item_count; i++) {
        const struct ir_const *field = &fields->items[i];
        bool own = (field->items[RT_SHAPE_FIELD_FLAGS].integer &
                    ANTI_FIELD_OWN) != 0;
        s->owner = c;
        s->field = field;
        walk_value(s, named(s, field, RT_SHAPE_FIELD_SHAPE),
                   own ? ANTI_OWN_ELEMENTS : ANTI_OWN_NONE, &f);
    }
}

/* Every struct and class of the program that has a shape. */
static void find_types(struct shapes *s)
{
    uint32_t agg = rt_record_agg(s->m, RT_RECORD_SHAPE);
    size_t i;

    for (i = 0; i < s->m->global_count; i++) {
        const struct ir_const *c = s->m->globals[i]->value;
        if (c != NULL && !s->m->globals[i]->is_extern &&
            c->kind == IR_CONST_AGG && c->type.type == IR_AGG &&
            c->type.agg == agg &&
            c->items[RT_SHAPE_NAME].kind == IR_CONST_ADDR) {
            s->types[s->type_count++] = (uint32_t)i;
        }
    }
}

/* The types of the copies of `Place` that r reaches, or of all for NULL. */
static void find_roots(struct shapes *s, const struct ir_reach *r)
{
    static const char start[] = JSON_PLACE "<";
    static const char end[] = ".type_args" IR_WRITTEN;
    const struct found root = {IR_NO_INDEX, IR_NO_INDEX, IR_NO_INDEX};
    size_t i;

    for (i = 0; i < s->m->global_count; i++) {
        const struct ir_global *g = s->m->globals[i];
        size_t length = strlen(g->name);
        uint32_t shape;
        if (g->value == NULL || g->is_extern || (r != NULL && !r->globals[i]) ||
            g->module == NULL || strcmp(g->module, JSON_MODULE) != 0 ||
            strncmp(g->name, start, sizeof start - 1) != 0 ||
            length < sizeof end - 1 ||
            strcmp(g->name + length - (sizeof end - 1), end) != 0) {
            continue;
        }
        shape = named(s, &g->value->items[0], RT_FIELD_DESCRIPTOR);
        if (value_of(s, shape) == NULL) {
            continue;
        }
        if (kind_of(value_of(s, shape)) == ANTI_SHAPE_CLASS) {
            walk_class(s, shape, &root);
        } else {
            walk_value(s, shape, ANTI_OWN_NONE, &root);
        }
    }
}

/* The message for a form of its own that no read finds. */
static void refuse_form(const struct shapes *s, struct text *out)
{
    text_append(out, "`json` cannot hold `");
    put_text(s, out, value_of(s, s->form.type), RT_SHAPE_NAME);
    text_append(out, "`, which may stand in ");
    if (s->form.field == NULL) {
        text_append(out, "the value of a call");
    } else {
        text_append(out, "`");
        put_text(s, out, s->form.owner, RT_SHAPE_NAME);
        text_append(out, ".");
        put_text(s, out, s->form.field, RT_SHAPE_FIELD_NAME);
        text_append(out, "`");
    }
    text_append(out, ": its form of `json.Custom` names no class, so nothing "
                     "could read it back");
}

/* The message for the first type that `J-4` refuses. The checker saw every
   type but those below the type of a field, so it names both. */
static void refuse(const struct shapes *s, struct text *out)
{
    size_t i;

    for (i = 0; out != NULL && i < s->found_count; i++) {
        const struct found *f = &s->found[i];
        const struct ir_const *c = value_of(s, f->shape);
        if (named(s, c, RT_SHAPE_REFUSAL) == IR_NO_INDEX) {
            continue;
        }
        text_append(out, "`json` cannot hold ");
        if (f->below != IR_NO_INDEX) {
            const struct ir_const *field = value_of(s, f->field);
            text_append(out, "`");
            put_text(s, out, value_of(s, f->below), RT_SHAPE_NAME);
            text_append(out, "`, which may stand where a field holds ");
            if (kind_of(field) == ANTI_SHAPE_INTERFACE) {
                text_append(out, "an interface");
            } else {
                text_append(out, "`");
                put_text(s, out, field, RT_SHAPE_NAME);
                text_append(out, "`");
            }
        } else {
            text_append(out, "`");
            put_text(s, out, c, RT_SHAPE_NAME);
            text_append(out, "`");
        }
        text_append(out, ": ");
        put_text(s, out, c, RT_SHAPE_REFUSAL);
        return;
    }
    if (out != NULL && s->form.type != IR_NO_INDEX) {
        refuse_form(s, out);
    }
}

static void set_int(struct ir_const *c, enum ir_type type, uint64_t value)
{
    c->kind = IR_CONST_INT;
    c->scalar = type;
    c->integer = value;
}

static void set_addr(struct ir_const *c, uint32_t global)
{
    c->kind = IR_CONST_ADDR;
    c->scalar = IR_PTR;
    c->global = global;
}

/* The global of the runtime named name at *at, which it adds the first time,
   with the value c. */
static uint32_t place_value(struct ir_module *m, uint32_t *at,
                            const char *name, struct ir_const *c)
{
    if (*at == IR_NO_INDEX) {
        *at = ir_global_add_value(m, RUNTIME_MODULE, name, c)->index;
    } else {
        m->globals[*at]->value = c;
    }
    return *at;
}

/* The shapes of the types, in one array. */
static uint32_t write_types(const struct shapes *s, uint32_t *at)
{
    size_t n = s->found_count;
    uint32_t array = ir_array_of(s->m, "ptr", ir_scalar(IR_PTR), n);
    struct ir_const *all = ir_const_agg(s->m, ir_aggregate(array), n);
    size_t i;

    for (i = 0; i < n; i++) {
        set_addr(&all->items[i], s->found[i].shape);
    }
    return place_value(s->m, at, "shapes.types", all);
}

/* Whether the walk found the interface that the global names. */
static bool reads_interface(const struct shapes *s, uint32_t mark)
{
    size_t i;

    for (i = 0; i < s->interface_count; i++) {
        if (s->interfaces[i] == definition(s, mark)) {
            return true;
        }
    }
    return false;
}

/* The tables for the interfaces that the walk found, in one array, and their
   count. */
static uint32_t write_tables(const struct shapes *s, uint32_t *at,
                             size_t *count)
{
    uint32_t agg = rt_record_agg(s->m, RT_RECORD_SHAPE_TABLE);
    struct ir_const *all;
    uint32_t array;
    size_t n = 0;
    size_t i;

    for (i = 0; i < s->m->interface_table_count; i++) {
        n += reads_interface(s, s->m->interface_tables[i].interface) ? 1 : 0;
    }
    *count = n;
    if (n == 0) {
        return IR_NO_INDEX;
    }
    array = ir_array_of(s->m, rt_record_name(RT_RECORD_SHAPE_TABLE),
                        ir_aggregate(agg), n);
    all = ir_const_agg(s->m, ir_aggregate(array), n);
    for (i = 0, n = 0; i < s->m->interface_table_count; i++) {
        const struct ir_interface_table *t = &s->m->interface_tables[i];
        struct ir_const *item;
        if (!reads_interface(s, t->interface)) {
            continue;
        }
        item = ir_const_agg(s->m, ir_aggregate(agg),
                            RT_SHAPE_TABLE_ITEM_COUNT);
        set_addr(&item->items[RT_SHAPE_TABLE_INTERFACE], t->interface);
        set_addr(&item->items[RT_SHAPE_TABLE_TABLE], t->table);
        all->items[n++] = *item;
    }
    return place_value(s->m, at, "shapes.tables", all);
}

/* Walk the types that r reaches, or all for NULL. */
static void walk(struct shapes *s, struct ir_module *m,
                 const struct ir_reach *r)
{
    size_t globals = m->global_count;
    size_t i;

    memset(s, 0, sizeof *s);
    s->m = m;
    s->form.type = IR_NO_INDEX;
    s->defined = ir_definitions(m);
    s->types = alloc_zeroed(globals, sizeof *s->types);
    s->found = alloc_zeroed(globals, sizeof *s->found);
    s->listed = alloc_zeroed(globals, sizeof *s->listed);
    s->interfaces = alloc_zeroed(globals, sizeof *s->interfaces);
    for (i = 0; i < OWN_COUNT; i++) {
        s->walked[i] = alloc_zeroed(globals, sizeof *s->walked[i]);
    }
    find_types(s);
    find_roots(s, r);
    for (i = 0; i < s->found_count; i++) {
        walk_fields(s, s->found[i]);
    }
}

static void release(struct shapes *s)
{
    size_t i;

    free(s->defined);
    free(s->types);
    free(s->found);
    free(s->listed);
    free(s->interfaces);
    for (i = 0; i < OWN_COUNT; i++) {
        free(s->walked[i]);
    }
}

/* The globals that hold the shapes, or IR_NO_INDEX for one not written. */
struct written {
    uint32_t shapes;
    uint32_t types;
    uint32_t tables;
};

/* Write what the walk s found into w, over what stands there. */
static void write_found(const struct shapes *s, struct written *w)
{
    uint32_t agg = rt_record_agg(s->m, RT_RECORD_SHAPES);
    struct ir_const *value =
        ir_const_agg(s->m, ir_aggregate(agg), RT_SHAPES_ITEM_COUNT);
    size_t tables = 0;
    uint32_t list_of;

    set_int(&value->items[RT_SHAPES_COUNT], IR_I64, s->found_count);
    set_int(&value->items[RT_SHAPES_SHAPES], IR_PTR, 0);
    if (s->found_count > 0) {
        set_addr(&value->items[RT_SHAPES_SHAPES], write_types(s, &w->types));
    }
    set_int(&value->items[RT_SHAPES_TABLES], IR_PTR, 0);
    list_of = write_tables(s, &w->tables, &tables);
    if (list_of != IR_NO_INDEX) {
        set_addr(&value->items[RT_SHAPES_TABLES], list_of);
    }
    set_int(&value->items[RT_SHAPES_TABLE_COUNT], IR_I64, tables);
    if (w->shapes == IR_NO_INDEX) {
        struct ir_global *g =
            ir_global_add_value(s->m, NULL, "anti_rt_shapes", value);
        g->exported = true;
        w->shapes = g->index;
    } else {
        s->m->globals[w->shapes]->value = value;
    }
}

/* DESIGN: the shapes that a text may name come from the copies of `Place` that
   the program reaches, each of which one type of a `json.write` or a
   `json.read` made. A class below the type of an `own` field and a type behind
   its interface join them, and no other. So a text names no class that no call
   of the program is about, and the classes that no call reaches stay out of the
   link. A dev build sees no reach of the other objects and takes every copy.

   DESIGN: the shapes name the `construct` of each class and the functions of
   its form, which may read or write a type that nothing else of the program
   does. The walk is therefore repeated over the reach with the shapes written
   until it finds no more. What it finds only grows, so it ends. T1069 of
   docs/audit/tests-findings.md. */
void whole_write_shapes(struct ir_module *m, const char *entry,
                        struct ir_reach *r, struct text *refusal)
{
    struct written w = {IR_NO_INDEX, IR_NO_INDEX, IR_NO_INDEX};
    struct shapes s;
    size_t found = 0;
    size_t interfaces = 0;

    walk(&s, m, r);
    while (w.shapes == IR_NO_INDEX || s.found_count > found ||
           s.interface_count > interfaces) {
        found = s.found_count;
        interfaces = s.interface_count;
        write_found(&s, &w);
        if (r == NULL) {
            break;
        }
        release(&s);
        ir_reach_free(r);
        ir_reach(m, entry, false, r);
        walk(&s, m, r);
    }
    refuse(&s, refusal);
    release(&s);
}
