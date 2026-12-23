/* The shapes of `anti.json`: one record for each type, which the reader and
   the writer of src/rt/json_read.c and src/rt/json_write.c walk, by `J-1` of
   docs/v2-spec.md. src/rt/shape.h states what each holds. */

#include <stdlib.h>
#include <string.h>

#include "../rt/shape.h"
#include "lower_lowerer.h"

/* The parts of a type that the compiler writes for its shape. */
#define PART_SHAPE "shape"
#define PART_DROP "drop"
#define PART_BITS "bits"

static void set_int(struct ir_const *c, uint64_t value)
{
    c->kind = IR_CONST_INT;
    c->integer = value;
}

static void set_global(struct ir_const *c, const struct ir_global *g)
{
    if (g != NULL) {
        c->kind = IR_CONST_ADDR;
        c->global = g->index;
    }
}

static void set_function(struct ir_const *c, const struct ir_function *f)
{
    if (f != NULL) {
        c->kind = IR_CONST_FUNC;
        c->global = f->index;
    }
}

static void set_sym(struct ir_const *c, uint32_t sym)
{
    c->kind = IR_CONST_SYM;
    c->sym = sym;
}

/* A record r with every item zero. */
static struct ir_const *record(struct lowerer *l, enum rt_record r)
{
    uint32_t agg = rt_record_agg(l->m, r);
    size_t count = l->m->aggs[agg]->field_count;
    struct ir_const *item = ir_const_agg(l->m, ir_aggregate(agg), count);
    size_t i;

    for (i = 0; i < count; i++) {
        item->items[i].kind = IR_CONST_INT;
        item->items[i].scalar = l->m->aggs[agg]->fields[i].type.type;
        item->items[i].integer = 0;
    }
    return item;
}

/* An array of count records r. */
static struct ir_const *records(struct lowerer *l, enum rt_record r,
                                size_t count)
{
    uint32_t agg = rt_record_agg(l->m, r);
    uint32_t array = ir_array_of(l->m, rt_record_name(r), ir_aggregate(agg),
                                 count);
    struct ir_const *list = ir_const_agg(l->m, ir_aggregate(array), count);
    size_t i;

    for (i = 0; i < count; i++) {
        list->items[i] = *record(l, r);
    }
    return list;
}

/* Give the items at and at + 1 the bytes of a text and its length. */
static void set_text(struct lowerer *l, struct ir_const *at, const char *bytes,
                     size_t length)
{
    struct token_text text;

    text.bytes = bytes;
    text.length = length;
    set_global(&at[0], lower_literal_global(l, &text));
    set_int(&at[1], length);
}

/* Whether the module that declares t writes its shape. Every other type has no
   such module, the matches and the root among them. */
static bool has_module(const struct type *t)
{
    return (t->kind == TYPE_CLASS && t->base != NULL &&
            !types_is_declared(t)) ||
           (t->kind == TYPE_STRUCT && !types_is_declared(t));
}

static uint64_t kind_of(const struct type *t)
{
    switch (t->kind) {
    case TYPE_BOOL:
        return ANTI_SHAPE_BOOL;
    case TYPE_CHAR:
        return ANTI_SHAPE_CHAR;
    case TYPE_F32: case TYPE_F64:
        return ANTI_SHAPE_FLOAT;
    case TYPE_STR:
        return ANTI_SHAPE_STR;
    case TYPE_POINTER:
        return types_is_interface_pointer(t) ? ANTI_SHAPE_INTERFACE
                                             : ANTI_SHAPE_POINTER;
    case TYPE_FN:
        return ANTI_SHAPE_FN;
    case TYPE_SLICE:
        return ANTI_SHAPE_SLICE;
    case TYPE_ARRAY:
        return ANTI_SHAPE_ARRAY;
    case TYPE_TUPLE:
        return ANTI_SHAPE_TUPLE;
    case TYPE_OPTIONAL:
        return ANTI_SHAPE_OPTIONAL;
    case TYPE_ENUM:
        return ANTI_SHAPE_ENUM;
    case TYPE_CLASS:
        return ANTI_SHAPE_CLASS;
    case TYPE_STRUCT:
        return types_is_regex(t) || types_is_match(t) ? ANTI_SHAPE_NONE
               : t->is_union                          ? ANTI_SHAPE_UNION
               : sema_is_copy_of(t, LANG_MODULE, LANG_HANDLE)
                   ? ANTI_SHAPE_HANDLE
                   : ANTI_SHAPE_STRUCT;
    default:
        return !types_is_integer(t)   ? ANTI_SHAPE_NONE
               : types_is_signed(t)   ? ANTI_SHAPE_SIGNED
                                      : ANTI_SHAPE_UNSIGNED;
    }
}

/* A new function `<Type>.<part>` of the type t, with count parameters, and
   the lowerer in its first block. */
static struct ir_function *begin(struct lowerer *l, const struct type *t,
                                 const char *part, const enum ir_type *params,
                                 size_t count)
{
    char *module = lower_cstr(&t->module);
    struct text name = {0};
    struct ir_function *f;
    size_t i;

    lower_class_part(&name, t, part);
    f = ir_function_add(l->m, module, text_cstr(&name), IR_VOID, IR_NO_AGG);
    for (i = 0; i < count; i++) {
        ir_param_add(f, params[i], IR_NO_AGG);
    }
    text_free(&name);
    free(module);
    l->f = f;
    l->b = ir_block_add(f);
    return f;
}

static bool has_a_default(const struct type *t)
{
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        if (lower_has_default(&t->fields[i])) {
            return true;
        }
    }
    return false;
}

/* The function that writes the defaults of the struct t, or NULL where it has
   none or each is zero. */
static const struct ir_function *struct_init(struct lowerer *l,
                                             const struct type *t)
{
    static const enum ir_type params[] = {IR_PTR};
    struct ir_function *f;

    if (!has_a_default(t) || lower_default_is_zero(t)) {
        return NULL;
    }
    f = begin(l, t, "init", params, 1);
    lower_prepare_object(l, t, NULL, lower_temp(l, f->params[0].temp));
    ir_ret(l->f, l->b, IR_VOID, lower_none());
    return f;
}

/* How many levels of the class t, from t itself up, a text may leave without a
   field that no default fills and that no `construct` sets. */
static size_t levels_without_default(const struct type *t)
{
    static const struct name construct_name = {"construct", 9};
    size_t most = 0;
    size_t depth;
    size_t i;

    for (depth = 1; t != NULL && t->base != NULL &&
                    lower_level_fn(t, &construct_name) == NULL;
         t = t->base, depth++) {
        for (i = 0; i < t->field_count; i++) {
            if (sema_json_field(t, &t->fields[i]) &&
                !lower_has_default(&t->fields[i])) {
                most = depth;
            }
        }
    }
    return most;
}

/* The function that tears down an object that is not whole, or NULL where
   every object is. */
static const struct ir_function *class_drop(struct lowerer *l,
                                            const struct type *t)
{
    static const enum ir_type params[] = {IR_PTR, IR_I64};
    struct ir_function *f;
    size_t most = levels_without_default(t);

    if (most == 0) {
        return NULL;
    }
    f = begin(l, t, PART_DROP, params, 2);
    lower_unbuild_read(l, t, lower_temp(l, f->params[0].temp),
                       lower_temp(l, f->params[1].temp), most);
    ir_ret(l->f, l->b, IR_VOID, lower_none());
    return f;
}

/* Read the bitfield i of t into the word at value, or write it from there. */
static void bitfield(struct lowerer *l, const struct type *t, size_t i,
                     struct ir_operand object, struct ir_operand value,
                     struct ir_operand store)
{
    const struct type *of = t->fields[i].type;
    enum ir_type type = lower_ir_type_of(of);
    uint32_t agg = lower_agg_of(l, t);
    struct ir_block *write = lower_new_block(l);
    struct ir_block *read = lower_new_block(l);
    struct ir_operand v;

    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8, store,
                                      ir_int_op(IR_I64, 0))),
              write, read);
    l->b = write;
    v = lower_temp(l, ir_load(l->f, l->b, IR_I64, value));
    if (type != IR_I64) {
        v = lower_temp(l, ir_unary(l->f, l->b, IR_TRUNC, type, v));
    }
    ir_bitstore(l->f, l->b, type, v, object, agg, (uint32_t)i);
    ir_ret(l->f, l->b, IR_VOID, lower_none());
    l->b = read;
    v = lower_temp(l, ir_bitload(l->f, l->b, type, object, agg, (uint32_t)i));
    if (type != IR_I64) {
        v = lower_temp(l, ir_unary(l->f, l->b,
                                   types_is_signed(of) ? IR_SEXT : IR_ZEXT,
                                   IR_I64, v));
    }
    ir_store(l->f, l->b, IR_I64, v, value);
    ir_ret(l->f, l->b, IR_VOID, lower_none());
}

/* DESIGN: a bitfield has no address, and its place in its unit is the back
   end's to say. The shape therefore holds a function that reads and writes the
   bitfields of the type by their number, or NULL where it has none. */
static const struct ir_function *type_bits(struct lowerer *l,
                                           const struct type *t)
{
    static const enum ir_type params[] = {IR_PTR, IR_I64, IR_PTR, IR_I64};
    struct ir_function *f = NULL;
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        struct ir_block *found;
        struct ir_block *next;
        if (t->fields[i].bits == 0 || !sema_json_field(t, &t->fields[i])) {
            continue;
        }
        if (f == NULL) {
            f = begin(l, t, PART_BITS, params, 4);
        }
        found = lower_new_block(l);
        next = lower_new_block(l);
        ir_branch(l->f, l->b,
                  lower_temp(l, ir_binary(l->f, l->b, IR_EQ, IR_I8,
                                          lower_temp(l, f->params[1].temp),
                                          ir_int_op(IR_I64, i))),
                  found, next);
        l->b = found;
        bitfield(l, t, i, lower_temp(l, f->params[0].temp),
                 lower_temp(l, f->params[2].temp),
                 lower_temp(l, f->params[3].temp));
        l->b = next;
    }
    if (f != NULL) {
        ir_ret(l->f, l->b, IR_VOID, lower_none());
    }
    return f;
}

static bool listed(const struct type *t, const struct struct_field *f)
{
    return t->kind == TYPE_CLASS || t->kind == TYPE_STRUCT
               ? sema_json_field(t, f) : true;
}

/* The records of the fields of t, or of the values of an enum. */
static struct ir_const *shape_fields(struct lowerer *l, const struct type *t,
                                     size_t *count)
{
    struct ir_const *list;
    size_t n = 0;
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        n += listed(t, &t->fields[i]) ? 1 : 0;
    }
    *count = n;
    if (n == 0) {
        return NULL;
    }
    list = records(l, RT_RECORD_SHAPE_FIELD, n);
    for (i = 0, n = 0; i < t->field_count; i++) {
        const struct struct_field *f = &t->fields[i];
        struct ir_const *item;
        uint64_t flags = 0;
        if (!listed(t, f)) {
            continue;
        }
        item = list->items[n++].items;
        set_text(l, &item[RT_SHAPE_FIELD_NAME], f->name.text, f->name.length);
        if (t->kind == TYPE_ENUM) {
            set_int(&item[RT_SHAPE_FIELD_NUMBER], f->number);
            continue;
        }
        set_global(&item[RT_SHAPE_FIELD_SHAPE], lower_shape(l, f->type));
        if (f->bits != 0) {
            flags |= ANTI_FIELD_BITS;
            set_int(&item[RT_SHAPE_FIELD_OFFSET], f->bits);
            set_int(&item[RT_SHAPE_FIELD_NUMBER], i);
        } else {
            set_sym(&item[RT_SHAPE_FIELD_OFFSET],
                    ir_sym_offset_of(l->m, lower_agg_of(l, t), (uint32_t)i));
        }
        if (t->kind == TYPE_CLASS || t->kind == TYPE_STRUCT) {
            flags |= (f->owned ? ANTI_FIELD_OWN : 0u) |
                     (lower_has_default(f) ? 0u : ANTI_FIELD_REQUIRED);
        }
        set_int(&item[RT_SHAPE_FIELD_FLAGS], flags);
    }
    return list;
}

/* The shapes of the type arguments of t. */
static struct ir_const *shape_args(struct lowerer *l, const struct type *t,
                                   size_t count)
{
    struct ir_const *list =
        ir_const_agg(l->m, ir_aggregate(lower_table_agg(l, count)), count);
    size_t i;

    for (i = 0; i < count; i++) {
        list->items[i].scalar = IR_PTR;
        set_global(&list->items[i], lower_shape(l, t->args[i]));
    }
    return list;
}

/* A global of data beside the shape g of t, named after it. */
static struct ir_global *beside(struct lowerer *l, const struct ir_global *g,
                                const char *suffix, struct ir_const *value)
{
    struct text name = {0};
    struct ir_global *made;

    text_appendf(&name, "%s.%s", g->name, suffix);
    made = ir_global_add_value(l->m, g->module, text_cstr(&name), value);
    text_free(&name);
    return made;
}

/* What the shape of a struct or a class holds beside its fields. */
static void fill_declared(struct lowerer *l, const struct type *t,
                          struct ir_const *item)
{
    static const struct name construct_name = {"construct", 9};
    const struct type *custom = sema_json_custom(t);
    struct text text = {0};
    uint64_t flags = 0;

    lower_class_name(&text, t);
    set_text(l, &item[RT_SHAPE_NAME], text_cstr(&text), text.length);
    text_free(&text);
    if (sema_json_refusal(t, &text)) {
        set_text(l, &item[RT_SHAPE_REFUSAL], text_cstr(&text), text.length);
    }
    text_free(&text);
    if (custom != NULL) {
        set_global(&item[RT_SHAPE_CUSTOM],
                   lower_implemented_table(l, t, custom));
    }
    if (t->kind == TYPE_STRUCT) {
        set_global(&item[RT_SHAPE_DESCRIPTOR], lower_struct_descriptor(l, t));
        if (!t->is_union) {
            set_function(&item[RT_SHAPE_INIT], struct_init(l, t));
            set_function(&item[RT_SHAPE_BITS], type_bits(l, t));
        }
        return;
    }
    set_global(&item[RT_SHAPE_DESCRIPTOR], lower_class_descriptor(l, t));
    if (t->base->base != NULL) {
        set_global(&item[RT_SHAPE_PARENT], lower_shape(l, t->base));
    }
    if (lower_level_fn(t, &construct_name) != NULL) {
        flags |= ANTI_SHAPE_CONSTRUCTS;
    }
    if (t->has_abstract) {
        flags |= ANTI_SHAPE_ABSTRACT;
    } else {
        set_function(&item[RT_SHAPE_INIT], lower_init_function(l, t));
        set_function(&item[RT_SHAPE_DROP], class_drop(l, t));
    }
    set_function(&item[RT_SHAPE_BITS], type_bits(l, t));
    set_int(&item[RT_SHAPE_FLAGS], flags);
}

/* Fill the record of the shape g of t. */
static void fill(struct lowerer *l, const struct type *t,
                 const struct ir_global *g, struct ir_const *item)
{
    uint64_t align = sema_declared_align(t);
    struct ir_const *list = NULL;
    size_t count = 0;

    set_int(&item[RT_SHAPE_KIND], kind_of(t));
    if (t->kind != TYPE_VOID && t->kind != TYPE_INTERFACE) {
        set_sym(&item[RT_SHAPE_SIZE],
                ir_sym_size_of(l->m, lower_vtype_of(l, t)));
    }
    set_int(&item[RT_SHAPE_ALIGN], align);
    if (types_is_nullable(t) && t->kind != TYPE_OPTIONAL) {
        set_int(&item[RT_SHAPE_FLAGS], ANTI_SHAPE_NULLABLE);
    }
    switch (t->kind) {
    case TYPE_POINTER:
        if (types_is_interface_pointer(t)) {
            set_global(&item[RT_SHAPE_INTERFACE],
                       lower_interface_mark(l, t->element));
            return;
        }
        set_global(&item[RT_SHAPE_ELEMENT], lower_shape(l, t->element));
        return;
    case TYPE_ARRAY:
        if (t->length_of != NULL) {
            set_sym(&item[RT_SHAPE_COUNT], lower_sym_of(l, t->length_of));
        } else {
            set_int(&item[RT_SHAPE_COUNT], t->length);
        }
        set_global(&item[RT_SHAPE_ELEMENT], lower_shape(l, t->element));
        return;
    case TYPE_SLICE:
        set_global(&item[RT_SHAPE_ELEMENT], lower_shape(l, t->element));
        return;
    case TYPE_ENUM:
        set_global(&item[RT_SHAPE_ELEMENT], lower_shape(l, t->base));
        list = shape_fields(l, t, &count);
        break;
    case TYPE_TUPLE:
    case TYPE_OPTIONAL:
        list = shape_fields(l, t, &count);
        break;
    case TYPE_STRUCT:
    case TYPE_CLASS:
        if (!has_module(t)) {
            /* The root holds nothing, and no text makes one of it. */
            struct text text = {0};
            if (t->kind == TYPE_CLASS) {
                set_global(&item[RT_SHAPE_DESCRIPTOR],
                           lower_class_descriptor(l, t));
                set_int(&item[RT_SHAPE_FLAGS], ANTI_SHAPE_ABSTRACT);
            } else if (sema_json_refusal(t, &text)) {
                set_text(l, &item[RT_SHAPE_REFUSAL], text_cstr(&text),
                         text.length);
            }
            text_free(&text);
            return;
        }
        fill_declared(l, t, item);
        if (sema_json_holds_args(t)) {
            count = t->generic->type_param_count;
            set_int(&item[RT_SHAPE_ARG_COUNT], count);
            set_global(&item[RT_SHAPE_ARGS],
                       beside(l, g, "args", shape_args(l, t, count)));
            return;
        }
        if (sema_json_custom(t) != NULL || t->is_union) {
            return;
        }
        list = shape_fields(l, t, &count);
        break;
    default:
        return;
    }
    if (list != NULL) {
        set_int(&item[RT_SHAPE_FIELD_COUNT], count);
        set_global(&item[RT_SHAPE_FIELDS], beside(l, g, "fields", list));
    }
}

const struct ir_global *lower_shape(struct lowerer *l, const struct type *t)
{
    struct ir_function *f = l->f;
    struct ir_block *b = l->b;
    struct ir_global *g;
    struct ir_const *item;
    char *module = NULL;
    char *name = NULL;

    if (has_module(t)) {
        g = lower_class_global(l, t, PART_SHAPE, &module, &name);
    } else {
        struct text text = {0};
        text_append(&text, PART_SHAPE ".");
        types_name_qualified(&text, t);
        g = lower_find_global(l->m, l->module_name, text_cstr(&text));
        if (g == NULL) {
            name = lower_copy_text(&text);
        }
        text_free(&text);
    }
    if (g != NULL) {
        return g;
    }
    /* The global is added before what it holds, so a type that reaches itself
       finds it. */
    item = record(l, RT_RECORD_SHAPE);
    g = ir_global_add_value(l->m, module != NULL ? module : l->module_name,
                            name, item);
    fill(l, t, g, item->items);
    free(module);
    free(name);
    l->f = f;
    l->b = b;
    return g;
}
