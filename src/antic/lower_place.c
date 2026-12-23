/* Places and addresses in lowering. The address of a field, an element,
   a static and a name, the place an expression names and its value, and
   the constant data of a global with the value of `here`. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema.h"
#include "text.h"
#include "types.h"
#include "lower_lowerer.h"

/* The address of the field e names, at its offset after address. It is
   inbounds unless the object comes through a view, see sema_place_view. */
static struct ir_operand field_address(struct lowerer *l, const struct expr *e,
                                       const struct type *s,
                                       struct ir_operand address)
{
    struct ir_operand offset = lower_field_offset(l, s, &e->as.field.name);

    return sema_place_view(e) ? lower_offset_address(l, address, offset)
                              : lower_field_at(l, address, offset);
}

/* v.f is f's offset after the address of v. A pointer base p.f uses the
   pointer. */
struct ir_operand lower_field_address(struct lowerer *l,
                                      const struct expr *e)
{
    const struct expr *base = e->as.field.base;
    bool pointer = base->type->kind == TYPE_POINTER;
    const struct type *s = pointer ? base->type->element : base->type;
    struct ir_operand address;

    address = pointer ? lower_expr(l, base) : lower_address(l, base);
    return field_address(l, e, s, address);
}

/* The address of element 0: an array starts at its own address, and a str or
   a slice at its pointer. The count of elements comes with it, which an
   array takes from its type and a str or a slice reads beside the
   pointer. */
struct ir_operand lower_first_element(struct lowerer *l, const struct expr *e,
                                      struct ir_operand *length)
{
    struct ir_operand address = lower_address(l, e);

    if (e->type->kind == TYPE_ARRAY) {
        *length = e->type->length_of != NULL
                      ? ir_sym_operand(l->m,
                                       lower_sym_of(l, e->type->length_of))
                      : ir_int_op(IR_I64, e->type->length);
        return address;
    }
    *length = lower_slice_length(l, address, e->type);
    return lower_temp(l, ir_load(l->f, l->b, IR_PTR, address));
}

struct ir_operand lower_element_address(struct lowerer *l,
                                        const struct expr *e)
{
    struct ir_operand length;
    struct ir_operand base;
    struct ir_operand index;
    uint32_t offset;

    base = lower_first_element(l, e->as.index.base, &length);

    index = lower_expr(l, e->as.index.index);

    lower_bounds_check(l, e, index, length);
    offset = ir_binary(l->f, l->b, IR_MUL, IR_I64, index,
                       lower_size_operand(l, e->type));
    return lower_temp(l, ir_ptradd(l->f, l->b, base, lower_temp(l, offset)));
}

/* The field that e reads when it is a bitfield, or NULL. owner gets
   the struct, or the class of the chain, that declares it. */
static const struct struct_field *bitfield_of(const struct expr *e,
                                              const struct type **owner)
{
    const struct type *s;
    const struct struct_field *f;

    if (e->kind != EXPR_FIELD || e->symbol != NULL) {
        return NULL;
    }
    s = e->as.field.base->type;
    s = s->kind == TYPE_POINTER ? s->element : s;
    if (s->kind != TYPE_STRUCT && s->kind != TYPE_CLASS) {
        return NULL;
    }
    s = lower_field_owner(s, &e->as.field.name);
    f = types_find_field(s, &e->as.field.name);
    *owner = s;
    return f != NULL && f->bits != 0 ? f : NULL;
}

static void const_tree(struct lowerer *l, const struct const_value *v,
                       const struct type *t, struct ir_const *out);

/* DESIGN: a module variable is a global of the module that declares it,
   with the declared value written into it. Every mention of the variable
   reaches the same global. */
struct ir_global *lower_variable(struct lowerer *l, const struct symbol *sym)
{
    struct ir_module *m = l->m;
    struct ir_const *value;
    char *name = lower_cstr(&sym->name);
    /* DESIGN: a module writes each of its variables, whether its own code
       names it or not. A module that names one of another module, itself
       or through a copy of a generic of that module, refers to it. */
    const char *module = sym->home != NULL ? sym->home->module
                                           : l->module_name;
    struct ir_global *g = lower_find_global(m, module, name);

    if (g == NULL && strcmp(module, l->module_name) != 0) {
        g = ir_global_add(m, module, name, NULL, 0, 1);
        g->is_extern = true;
        g->mutable = true;
    }
    if (g == NULL) {
        value = arena_alloc(m->arena, sizeof *value);
        if (sym->value != NULL) {
            const_tree(l, sym->value, sym->type, value);
        } else {
            /* A module variable of a function type that holds a named
               function, by `F-8` of docs/v2-spec.md. */
            value->kind = IR_CONST_FUNC;
            value->scalar = IR_PTR;
            value->global =
                lower_callee_function(l, sym->item->value->symbol)->index;
        }
        g = ir_global_add_value(m, l->module_name, name, value);
        g->mutable = true;
    }
    free(name);
    return g;
}

/* Whether an access of an IR scalar type may carry a type of "Aliasing
   of views". Bytes reach any memory. */
static bool typed_scalar(enum ir_type type)
{
    return type == IR_I16 || type == IR_I32 || type == IR_I64 ||
           type == IR_F32 || type == IR_F64 || type == IR_PTR ||
           type == IR_CLONG || type == IR_CWCHAR;
}

/* Whether the path of the place e names a union, as u.f or
   p.f for a pointer p to one, at any depth below the field. The path
   ends at a pointer, so q.x for q = &u.f names no union. */
static bool names_union(const struct expr *e)
{
    const struct expr *base;
    const struct type *t;
    bool pointer;

    for (;;) {
        if (e->kind == EXPR_FIELD) {
            base = e->as.field.base;
        } else if (e->kind == EXPR_INDEX) {
            base = e->as.index.base;
        } else {
            return false;
        }
        t = base->type;
        pointer = t->kind == TYPE_POINTER;
        t = pointer ? t->element : t;
        if (t->kind == TYPE_STRUCT && t->is_union) {
            return true;
        }
        if (pointer || (e->kind == EXPR_INDEX && t->kind != TYPE_ARRAY)) {
            return false;
        }
        e = base;
    }
}

/* DESIGN: the type of "Aliasing of views" in
   docs/anti-language-additions.md that an access of the place e reads
   memory as, see ir_type_access. A place in a temporary, a bitfield, a
   place of bytes or of an aggregate, a place a view reaches and a path
   through a union take none. A field of a plain struct, a class or a
   tuple names the type that declares it, which `super` makes the base for
   a field of a base. Fields reached through two types of which neither
   holds the other then refer to different memory, while a pointer to the
   field, an element or a `*p` of its type keeps the scalar type alone and
   may refer to any of them. A field read as another type than it
   holds, the value of a narrowed `?T`, keeps the scalar type of the
   read. */
static void type_place(struct lowerer *l, const struct expr *e,
                       struct place *p)
{
    const struct expr *base;
    const struct type *s;
    const struct struct_field *field;
    const struct ir_aggtype *agg;
    uint32_t index;

    if (p->in_temp || p->bitfield || !typed_scalar(p->type) ||
        sema_place_view(e) || names_union(e)) {
        return;
    }
    p->typed = ir_scalar(p->type);
    if (e->kind != EXPR_FIELD ||
        (e->symbol != NULL && e->symbol->kind == SYMBOL_GLOBAL)) {
        return;
    }
    base = e->as.field.base;
    s = base->type->kind == TYPE_POINTER ? base->type->element : base->type;
    if ((s->kind != TYPE_STRUCT && s->kind != TYPE_CLASS &&
         s->kind != TYPE_TUPLE) ||
        s->is_union) {
        return;
    }
    field = types_find_field(s, &e->as.field.name);
    if (field == NULL) {
        return;
    }
    index = lower_agg_of(l, s);
    agg = l->m->aggs[index];
    if ((size_t)(field - s->fields) >= agg->field_count ||
        agg->fields[field - s->fields].bits != 0 ||
        agg->fields[field - s->fields].type.type != p->type) {
        return;
    }
    p->typed = ir_aggregate(index);
    p->member = (uint32_t)(field - s->fields);
}

static bool place_address(struct lowerer *l, const struct expr *e,
                          struct place *p)
{
    const struct symbol *sym = e->symbol;
    const struct struct_field *bits;
    const struct type *owner = NULL;

    p->bitfield = false;
    p->bits = NULL;
    p->in_temp = false;
    p->copied = false;
    p->typed = ir_scalar(IR_VOID);
    p->member = 0;
    p->type = lower_ir_type_of(e->type);
    p->of = e->type;
    switch (e->kind) {
    /* A name narrowed from a `?T` reads the value at offset 0 of the
       variable, which lives where its declared type puts it. */
    case EXPR_NAME:
        /* A module variable is a global, of this module or of another. */
        if (sym->kind == SYMBOL_GLOBAL) {
            p->address = lower_temp(
                l, ir_addr(l->f, l->b,
                           ir_global_op(lower_variable(l, sym))));
            return true;
        }
        p->in_temp = !sym->address_taken && !lower_is_aggregate(sym->type) &&
                     !lower_is_aggregate(e->type);
        p->copied = ptr_set_has(&l->handler_writes, sym);
        p->temp = sym->ir;
        p->address = p->in_temp ? lower_none() : lower_temp(l, sym->ir);
        return true;
    case EXPR_UNARY:
        p->address = lower_expr(l, e->as.unary.operand);
        return true;
    case EXPR_INDEX:
        p->address = lower_element_address(l, e);
        return true;
    case EXPR_FIELD:
        bits = bitfield_of(e, &owner);
        if (bits != NULL) {
            const struct expr *base = e->as.field.base;
            /* Every class of a chain starts at the address of the
               object, so the unit is found from there. */
            p->bitfield = true;
            p->bits = bits;
            p->agg = lower_agg_of(l, owner);
            p->field = (uint32_t)(bits - owner->fields);
            p->address = base->type->kind == TYPE_POINTER
                             ? lower_expr(l, base)
                             : lower_address(l, base);
            return true;
        }
        {
            const struct expr *base = e->as.field.base;
            bool pointer = base->type->kind == TYPE_POINTER;
            const struct type *s = pointer ? base->type->element : base->type;
            struct ir_operand address;
            address = pointer ? lower_expr(l, base) : lower_address(l, base);
            p->address = field_address(l, e, s, address);
        }
        return true;
    default:
        /* DESIGN: a value that is no place still has an address once it
           is written somewhere. A literal receiver of an operator is the
           case, and lower_address gives it a slot of its own. */
        p->address = lower_address(l, e);
        return true;
    }
}

bool lower_place(struct lowerer *l, const struct expr *e,
                 struct place *p)
{
    bool found = place_address(l, e, p);

    if (found) {
        type_place(l, e, p);
    }
    return found;
}

/* The scalar constant v as a leaf of a constant tree. */
static void const_scalar(struct lowerer *l, const struct const_value *v,
                         enum ir_type type, struct ir_const *out)
{
    struct ir_operand o = lower_constant(l, v, type);

    out->scalar = type;
    if (o.kind == IR_FLOAT) {
        out->kind = IR_CONST_FLOAT;
        out->floating = o.as.floating;
    } else if (o.kind == IR_SYM) {
        out->kind = IR_CONST_SYM;
        out->sym = o.as.index;
    } else {
        out->kind = IR_CONST_INT;
        out->integer = o.as.integer;
    }
}

/* The constant v of type t as the tree the back end lays out. A field of
   a struct keeps its place in the tree, so an item and a field share an
   index. The back end reads the offset of one from the other. */
static void const_tree(struct lowerer *l, const struct const_value *v,
                       const struct type *t, struct ir_const *out)
{
    struct ir_const *agg;
    uint64_t i;

    if (v->kind == CONST_TEXT) {
        agg = ir_const_agg(l->m, lower_vtype_of(l, t), 2);
        agg->items[0].kind = IR_CONST_ADDR;
        agg->items[0].scalar = IR_PTR;
        agg->items[0].global = lower_literal_global(l, &v->as.text)->index;
        agg->items[1].kind = IR_CONST_INT;
        agg->items[1].scalar = IR_I64;
        agg->items[1].integer = v->as.text.length;
        *out = *agg;
    } else if (types_is_interface_pointer(t)) {
        /* The one constant of a pointer to an interface is `none`. */
        agg = ir_const_agg(l->m, lower_vtype_of(l, t), 2);
        for (i = 0; i < 2; i++) {
            agg->items[i].kind = IR_CONST_INT;
            agg->items[i].scalar = IR_PTR;
            agg->items[i].integer = 0;
        }
        *out = *agg;
    } else if (t->kind == TYPE_OPTIONAL) {
        /* DESIGN: a constant of a `?T` is the value of its `T`, or none.
           Its tree is the struct of the two, with the value and a flag of
           1, or no value, which leaves zeros, and a flag of 0. A none
           counts the optionals that hold it, and each takes one off for
           the value inside. */
        struct const_value inner = *v;
        bool held = v->kind != CONST_NULL || v->as.holders > 0;
        if (v->kind == CONST_NULL && held) {
            inner.as.holders--;
        }
        agg = ir_const_agg(l->m, lower_vtype_of(l, t), t->field_count);
        for (i = 0; i < t->field_count; i++) {
            const struct name *name = &t->fields[i].name;
            if (name->length == sizeof OPTIONAL_HAS - 1 &&
                memcmp(name->text, OPTIONAL_HAS, name->length) == 0) {
                agg->items[i].kind = IR_CONST_INT;
                agg->items[i].scalar = IR_I8;
                agg->items[i].integer = held;
            } else if (held) {
                const_tree(l, &inner, t->fields[i].type, &agg->items[i]);
            }
        }
        *out = *agg;
    } else if (types_has_fields(t)) {
        agg = ir_const_agg(l->m, lower_vtype_of(l, t), t->field_count);
        for (i = 0; i < t->field_count; i++) {
            if (types_field_is_unit_break(&t->fields[i])) {
                continue;
            }
            const_tree(l, &v->as.aggregate.items[i], t->fields[i].type,
                       &agg->items[i]);
        }
        *out = *agg;
    } else if (t->kind == TYPE_ARRAY) {
        agg = ir_const_agg(l->m, lower_vtype_of(l, t), v->as.aggregate.count);
        for (i = 0; i < v->as.aggregate.count; i++) {
            const_tree(l, &v->as.aggregate.items[i], t->element,
                       &agg->items[i]);
        }
        *out = *agg;
    } else {
        const_scalar(l, v, lower_ir_type_of(t), out);
    }
}

/* DESIGN: an aggregate constant is read-only data of the module, named by
   its index there as a literal is. Every use reads the same bytes, the
   copy is one memcopy, and a constant that no use reaches costs nothing.
   Two constants of equal value share the data. */
struct ir_operand lower_const_address(struct lowerer *l,
                                      const struct const_value *v,
                                      const struct type *t)
{
    struct ir_module *m = l->m;
    struct ir_const *value = arena_alloc(m->arena, sizeof *value);
    char name[TEXT_NAME_SIZE];
    size_t i;

    const_tree(l, v, t, value);
    for (i = 0; i < m->global_count; i++) {
        const struct ir_global *g = m->globals[i];
        if (g->module != NULL && strcmp(g->module, l->module_name) == 0 &&
            ir_const_equal(g->value, value)) {
            return lower_temp(l, ir_addr(l->f, l->b, ir_global_op(g)));
        }
    }
    text_format_name(name, sizeof name, "%zu", lower_globals_of_module(l));
    return lower_temp(
        l, ir_addr(l->f, l->b,
                   ir_global_op(ir_global_add_value(m, l->module_name, name,
                                                    value))));

}

/* Whether v holds a repeated array that keeps its value once. */
static bool holds_repeat(const struct const_value *v)
{
    size_t i;

    if (v->kind == CONST_REPEAT) {
        return true;
    }
    if (v->kind != CONST_ARRAY && v->kind != CONST_STRUCT) {
        return false;
    }
    for (i = 0; i < v->as.aggregate.count; i++) {
        if (holds_repeat(&v->as.aggregate.items[i])) {
            return true;
        }
    }
    return false;
}

/* The loop over the elements of an array, from its start to its end. */
struct element_loop {
    struct ir_block *test;
    struct ir_block *done;
    uint32_t index;
};

/* The count of the elements of the array type t, a number in a copy of a
   generic and a value of the target for a length from `size_of`. */
static struct ir_operand length_operand(struct lowerer *l,
                                        const struct type *t)
{
    return t->length_of != NULL
               ? ir_sym_operand(l->m, lower_sym_of(l, t->length_of))
               : ir_int_op(IR_I64, t->length);
}

/* Start a loop over length elements of the type element at dest. Gives the
   address of the element of the round. */
static struct ir_operand loop_start(struct lowerer *l,
                                    const struct type *element,
                                    struct ir_operand length,
                                    struct ir_operand dest,
                                    struct element_loop *loop)
{
    struct ir_operand size = lower_size_operand(l, element);
    struct ir_block *body;
    uint32_t more;
    uint32_t offset;

    loop->test = lower_new_block(l);
    body = lower_new_block(l);
    loop->done = lower_new_block(l);
    loop->index =
        ir_unary(l->f, l->b, IR_COPY, IR_I64, ir_int_op(IR_I64, 0));
    ir_jump(l->f, l->b, loop->test);
    l->b = loop->test;
    more = ir_binary(l->f, l->b, IR_SLT, IR_I8, lower_temp(l, loop->index),
                     length);
    ir_branch(l->f, l->b, lower_temp(l, more), body, loop->done);
    l->b = body;
    offset = ir_binary(l->f, l->b, IR_MUL, IR_I64,
                       lower_temp(l, loop->index), size);
    return lower_temp(l, ir_ptradd(l->f, l->b, dest, lower_temp(l, offset)));
}

static void loop_end(struct lowerer *l, const struct element_loop *loop)
{
    uint32_t next = ir_binary(l->f, l->b, IR_ADD, IR_I64,
                              lower_temp(l, loop->index),
                              ir_int_op(IR_I64, 1));

    ir_assign(l->f, l->b, loop->index, lower_temp(l, next));
    ir_jump(l->f, l->b, loop->test);
    l->b = loop->done;
}

/* DESIGN: a repeated array that keeps its value once is written by a loop
   over the elements of t. The body stores the one value, so an element of
   any kind is written as lower_store_constant writes it elsewhere. */
static void store_repeat(struct lowerer *l, const struct type *t,
                         const struct const_value *v, struct ir_operand dest)
{
    struct element_loop loop;
    struct ir_operand at =
        loop_start(l, t->element, length_operand(l, t), dest, &loop);

    lower_store_constant(l, t->element, &v->as.aggregate.items[0], at);
    loop_end(l, &loop);
}

void lower_each_element(struct lowerer *l, const struct type *t,
                        struct ir_operand dest, lower_element *write)
{
    lower_each_of(l, t->element, length_operand(l, t), dest, write);
}

void lower_each_of(struct lowerer *l, const struct type *element,
                   struct ir_operand count, struct ir_operand first,
                   lower_element *write)
{
    struct element_loop loop;
    struct ir_operand at = loop_start(l, element, count, first, &loop);

    write(l, element, at);
    loop_end(l, &loop);
}

/* DESIGN: a constant that holds a class value is written part by part.
   A class value needs its tables and the defaults its literal left out,
   and runs `construct`, which read-only data cannot give. A constant
   that holds a repeated array kept once is written part by part as
   well, down to the loop of that array. Every other constant is one copy
   of its data or one store. */
void lower_store_constant(struct lowerer *l, const struct type *t,
                          const struct const_value *v, struct ir_operand dest)
{
    bool parts = types_holds_class(t) || holds_repeat(v);
    uint64_t i;

    if (t->kind == TYPE_CLASS) {
        lower_prepare_value(l, t, v, dest);
        lower_run_construct(l, t, dest);
        return;
    }
    if (v->kind == CONST_REPEAT) {
        store_repeat(l, t, v, dest);
        return;
    }
    /* DESIGN: a constant of a `?T` is the value of its T or none, and not
       the struct of the value and the flag, as const_tree reads it. A
       `?T` that holds a class writes its value part by part and then the
       flag, and its none is the constant of zeros and a flag of 0, which
       holds no class to build. A field default of a library file reaches
       here, T148 of docs/audit/tests-findings.md. */
    if (parts && t->kind == TYPE_OPTIONAL) {
        const struct type *inner = t;
        if (v->kind == CONST_NULL) {
            ir_memcopy(l->f, l->b, dest, lower_const_address(l, v, t),
                       lower_vtype_of(l, t));
            return;
        }
        while (inner->kind == TYPE_OPTIONAL) {
            inner = inner->element;
        }
        lower_store_constant(l, inner, v, dest);
        lower_set_optional(l, t, inner, dest, 1);
        return;
    }
    if (parts && t->kind == TYPE_ARRAY) {
        for (i = 0; i < v->as.aggregate.count; i++) {
            lower_store_constant(
                l, t->element, &v->as.aggregate.items[i],
                lower_offset_address(l, dest,
                                     lower_element_offset(l, t->element, i)));
        }
        return;
    }
    if (parts && types_has_fields(t)) {
        for (i = 0; i < t->field_count; i++) {
            const struct struct_field *f = &t->fields[i];
            if (types_field_is_unit_break(f)) {
                continue;
            }
            if (f->bits != 0) {
                ir_bitstore(l->f, l->b, lower_ir_type_of(f->type),
                            lower_constant(l, &v->as.aggregate.items[i],
                                           lower_ir_type_of(f->type)),
                            dest, lower_agg_of(l, t), (uint32_t)i);
                continue;
            }
            lower_store_constant(
                l, f->type, &v->as.aggregate.items[i],
                lower_offset_address(l, dest,
                                     lower_field_offset(l, t, &f->name)));
        }
        return;
    }
    /* A named function in the form of two words is its code with the
       context `none`, and `none` of a `?fn` or of a `?*I` two null words.
       The test stands before that of an aggregate, whose copy read the two
       words from a constant that const_tree writes as one pointer, by T239
       of docs/audit/tests-findings.md. */
    if (lower_none_in_first_word(t)) {
        ir_store(l->f, l->b, IR_PTR, lower_constant(l, v, IR_PTR), dest);
        ir_store(l->f, l->b, IR_PTR, ir_int_op(IR_PTR, 0),
                 lower_context_word(l, t, dest));
        return;
    }
    if (lower_is_aggregate(t)) {
        ir_memcopy(l->f, l->b, dest, lower_const_address(l, v, t),
                   lower_vtype_of(l, t));
        return;
    }
    ir_store(l->f, l->b, lower_ir_type_of(t),
             lower_constant(l, v, lower_ir_type_of(t)), dest);
}

/* The bytes of s as the text of a constant, kept in the module's memory. */
static void text_constant(struct lowerer *l, struct const_value *v,
                          const char *s)
{
    size_t n = strlen(s);
    char *bytes = arena_alloc(l->m->arena, n + 1);

    memcpy(bytes, s, n + 1);
    v->kind = CONST_TEXT;
    v->as.text.bytes = bytes;
    v->as.text.length = n;
}

/* DESIGN: `here` is constant data of the module. It holds the path that
   a failed check names, the line and the column, the function around the
   position and the module. Lowering builds it, because the path and the
   function are what lowering records. The fields are found by name, so
   the order `anti.lang` gives them is its own. */
const struct const_value *lower_location_value(struct lowerer *l,
                                               struct pos pos,
                                               const struct type *t)
{
    struct const_value *v = arena_alloc(l->m->arena, sizeof *v);
    struct text function = {0};
    const char *module = l->module_name;
    size_t i;

    memset(v, 0, sizeof *v);
    v->kind = CONST_STRUCT;
    /* The type of a value is a handle of the type table, mutable since the
       substitution of copies hands out the same handles. */
    v->type = (struct type *)t;
    v->as.aggregate.count = t->field_count;
    v->as.aggregate.items =
        arena_alloc(l->m->arena, alloc_product(t->field_count + 1, sizeof *v));
    /* A copy of a generic of another module names that module, as its
       symbol does. */
    if (l->f != NULL && l->f->module != NULL) {
        module = l->f->module;
    }
    if (l->f != NULL) {
        text_appendf(&function, "%s.%s", module, l->f->name);
    }
    for (i = 0; i < t->field_count; i++) {
        struct const_value *item = &v->as.aggregate.items[i];
        const struct name *name = &t->fields[i].name;
        memset(item, 0, sizeof *item);
        item->type = t->fields[i].type;
        item->kind = item->type->kind == TYPE_STR ? CONST_TEXT : CONST_INT;
        if (lower_name_is(name, LANG_LOCATION_FILE)) {
            text_constant(l, item, l->file);
        } else if (lower_name_is(name, LANG_LOCATION_FUNCTION)) {
            text_constant(l, item, text_cstr(&function));
        } else if (lower_name_is(name, LANG_LOCATION_MODULE)) {
            text_constant(l, item, module);
        } else if (lower_name_is(name, LANG_LOCATION_LINE)) {
            item->as.integer = (uint64_t)pos.line;
        } else if (lower_name_is(name, LANG_LOCATION_COLUMN)) {
            item->as.integer = (uint64_t)pos.column;
        } else if (item->kind == CONST_TEXT) {
            text_constant(l, item, "");
        }
    }
    text_free(&function);
    return v;
}

/* Whether e, or a part of it, runs code that may write memory. */
static bool visit_running(void *data, const struct expr *e)
{
    bool *runs = data;

    *runs = *runs || e->kind == EXPR_CALL || e->kind == EXPR_DELETE ||
            e->kind == EXPR_FORMAT ||
            (e->kind == EXPR_BINARY && e->as.binary.eq_count > 0);
    return !*runs;
}

static bool runs_code(const struct expr *e)
{
    bool runs = false;
    struct ast_visitor v = {visit_running, NULL, NULL, NULL};

    v.data = &runs;
    ast_walk_expr(&v, e);
    return runs;
}

struct name_search {
    const struct symbol *sym;
    bool found;
};

static bool visit_naming(void *data, const struct expr *e)
{
    struct name_search *search = data;

    search->found = search->found || e->symbol == search->sym;
    return !search->found;
}

/* Whether e is a call whose handler names the variable sym. */
static bool handler_names(const struct expr *e, const struct symbol *sym)
{
    struct name_search search = {sym, false};
    struct ast_visitor v = {visit_naming, NULL, NULL, NULL};

    if (e->kind != EXPR_CALL || e->as.call.handler.body == NULL) {
        return false;
    }
    v.data = &search;
    ast_walk_block(&v, e->as.call.handler.body);
    return search.found;
}

bool lower_reached_beside(const struct expr *e, const struct expr *later)
{
    for (;;) {
        switch (e->kind) {
        case EXPR_FIELD:
            e = e->as.field.base;
            break;
        case EXPR_INDEX:
            e = e->as.index.base;
            break;
        case EXPR_UNARY:
            return e->as.unary.op == TOKEN_STAR;
        /* `as` to the type an aggregate has, or between two pointers to
           interfaces, gives the operand at its place. A `*I` of a pointer
           to an object is a new pair. */
        case EXPR_CAST: {
            const struct expr *operand = e->as.cast.operand;
            if (e->type != operand->type &&
                !(types_is_interface_pointer(e->type) &&
                  types_is_interface_pointer(operand->type))) {
                return false;
            }
            e = operand;
            continue;
        }
        /* `p ?? q` of values in two words gives the place of one side. That
           of a `?T` has a slot of its own. */
        case EXPR_BINARY:
            return e->as.binary.op == TOKEN_QUESTION_QUESTION &&
                   e->as.binary.left->type->kind != TYPE_OPTIONAL &&
                   (lower_reached_beside(e->as.binary.left, later) ||
                    lower_reached_beside(e->as.binary.right, later));
        case EXPR_NAME:
            return e->symbol != NULL && e->symbol->kind != SYMBOL_CONST &&
                   ((e->symbol->kind != SYMBOL_LOCAL &&
                     e->symbol->kind != SYMBOL_PARAM) ||
                    e->symbol->address_taken ||
                    handler_names(later, e->symbol));
        default:
            return false;
        }
        /* The base points at the memory of the operand. */
        if (e->type != NULL && (e->type->kind == TYPE_SLICE ||
                                !lower_is_aggregate(e->type))) {
            return true;
        }
    }
}

/* DESIGN: S-2 of docs/v2-spec.md runs operands and arguments from left to
   right. An aggregate operand is the address of its place, so a call to its
   right that writes the place would change it. It is therefore copied where
   such a call follows and something may write the place, by T803 of
   docs/audit/tests-findings.md. A local that nothing else reaches keeps its
   address. A class value stays by address as well, since M-2 copies none,
   and so does an array of them. */
struct ir_operand lower_held_operand(struct lowerer *l, const struct expr *e,
                                     struct ir_operand value,
                                     const struct expr *const *later,
                                     size_t count)
{
    struct ir_operand copy;
    bool written = false;
    size_t i;

    if (l->b == NULL || value.kind == IR_NONE || lower_wraps(e) ||
        !lower_is_aggregate(e->type) || sema_class_of_value(e->type) != NULL) {
        return value;
    }
    for (i = 0; i < count; i++) {
        written = written ||
                  (runs_code(later[i]) && lower_reached_beside(e, later[i]));
    }
    if (!written) {
        return value;
    }
    copy = lower_temp(l, ir_entry_slot(l->f, lower_vtype_of(l, e->type)));
    ir_memcopy(l->f, l->b, copy, value, lower_vtype_of(l, e->type));
    return copy;
}

struct ir_operand lower_read_place(struct lowerer *l, const struct place *p)
{
    struct ir_operand value;

    /* DESIGN: operands run from left to right. The handler of a call is a
       block inside an expression, and one that assigns a local changes its
       temporary after an operand to the left of the call has named it. A
       read of such a local therefore copies the value. No other local pays
       for it, since no other statement runs between two operands. */
    if (p->in_temp && p->copied) {
        return lower_temp(l, ir_unary(l->f, l->b, IR_COPY, p->type,
                                      lower_temp(l, p->temp)));
    }
    if (p->in_temp) {
        return lower_temp(l, p->temp);
    }
    if (p->bitfield) {
        return lower_temp(l, ir_bitload(l->f, l->b, p->type, p->address, p->agg,
                                        p->field));
    }
    value = lower_load_value(l, p->of, p->address);
    if (p->typed.type != IR_VOID) {
        ir_type_access(l->b, p->typed, p->member);
    }
    return value;
}
