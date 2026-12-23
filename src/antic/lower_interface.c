/* A pointer to an interface: the conversion to it, the table that a type
   has for each interface it implements, and the parts of a call through
   one. */

#include "lower_lowerer.h"

#include <stdlib.h>
#include <string.h>

#include "alloc.h"

/* DESIGN: a pointer to an interface is two words, the object and the table
   that the type of the object has for the interface, by `C-15` of
   docs/v2-spec.md. An object holds nothing for the interfaces its type
   implements, so a struct keeps its C layout. The table holds:

     entry 0        the teardown of the type, zero for a struct
     entry 1        the type id, the address of the descriptor
     entry 2 and up the functions of the interface in their order

   Each function is the one of the type itself, which takes the object, so
   no code stands between a call and the function. sema_table_of gives
   the same order, which the reader of a library file compares. */

struct ir_global *lower_interface_mark(struct lowerer *l,
                                       const struct type *t)
{
    char *module;
    char *name;
    struct ir_global *g = lower_class_global(l, t, "interface", &module,
                                             &name);
    uint8_t *bytes;

    if (g != NULL) {
        return g;
    }
    bytes = arena_alloc(l->m->arena, 1);
    bytes[0] = 0;
    g = ir_global_add(l->m, module, name, bytes, 1, 1);
    free(module);
    free(name);
    return g;
}

/* The address of a function or a global as an entry of a table. */
static void set_entry(struct ir_const *entry, enum ir_const_kind kind,
                      uint32_t index)
{
    entry->kind = kind;
    entry->scalar = IR_PTR;
    entry->global = index;
}

struct ir_global *lower_implemented_table(struct lowerer *l,
                                          const struct type *t,
                                          const struct type *iface)
{
    struct text part = {0};
    struct ir_const *value;
    struct ir_global *g;
    char *module;
    char *name;
    size_t count = TABLE_FIRST + iface->member_count;
    size_t i;

    types_name_qualified(&part, iface);
    text_append(&part, ".table");
    g = lower_class_global(l, t, text_cstr(&part), &module, &name);
    text_free(&part);
    if (g != NULL) {
        return g;
    }
    value = ir_const_agg(l->m, ir_aggregate(lower_table_agg(l, count)), count);
    g = ir_global_add_value(l->m, module, name, value);
    lower_note_table_write(l, t, iface);
    free(module);
    free(name);
    /* A struct has no teardown, and no object is of an abstract class. */
    if (t->kind == TYPE_CLASS && !t->has_abstract) {
        set_entry(&value->items[TABLE_TEARDOWN], IR_CONST_FUNC,
                  lower_class_function(l, t, "destroy")->index);
    } else {
        value->items[TABLE_TEARDOWN].kind = IR_CONST_INT;
        value->items[TABLE_TEARDOWN].scalar = IR_PTR;
        value->items[TABLE_TEARDOWN].integer = 0;
    }
    set_entry(&value->items[TABLE_TYPE], IR_CONST_ADDR,
              t->kind == TYPE_CLASS ? lower_class_descriptor(l, t)->index
                                    : lower_struct_descriptor(l, t)->index);
    for (i = 0; i < iface->member_count; i++) {
        const struct item *fn = sema_implementation(t, iface->members[i]);
        const struct ir_function *f =
            lower_has_body(fn) ? lower_callee_function(l, fn->symbol)
                               : lower_abstract_entry(l, t, fn);
        set_entry(&value->items[TABLE_FIRST + i], IR_CONST_FUNC, f->index);
    }
    return g;
}

void lower_implemented_tables(struct lowerer *l, const struct type *t)
{
    const struct type *up;
    size_t i;

    for (up = t; up != NULL; up = up->kind == TYPE_CLASS ? up->base : NULL) {
        for (i = 0; i < up->implement_count; i++) {
            const struct type *iface = up->implements[i];
            struct ir_global *mark;
            struct ir_global *table;
            if (types_hides_interface(up, iface)) {
                continue;
            }
            mark = lower_interface_mark(l, iface);
            table = lower_implemented_table(l, t, iface);
            ir_interface_table_add(l->m, mark->index, table->index);
        }
    }
}

/* The table for the interface iface of the object at object, whose static
   type is t, for the expression at the place at. A struct is of its static
   type. A class may be one below it, whose table for the interface its own
   table names. */
static struct ir_operand table_for(struct lowerer *l,
                                   struct ir_operand object,
                                   const struct type *t,
                                   const struct type *iface,
                                   const struct pos *at)
{
    struct ir_operand table;
    struct ir_operand offset;
    struct ir_operand entry;
    size_t slot;

    if (t->kind != TYPE_CLASS) {
        return lower_temp(l, ir_addr(l->f, l->b,
                                     ir_global_op(lower_implemented_table(
                                         l, t, iface))));
    }
    slot = lower_interface_index(t, iface);
    lower_note_interface_read(l, t, iface, slot);
    table = lower_load_table(l, object, t, at);
    offset = lower_entry_offset(l, slot);
    entry = lower_offset_address(l, table, offset);
    return lower_temp(l, ir_load_access(l->f, l->b, entry, IR_ACCESS_ENTRY));
}

/* DESIGN: the handler of a call or an `alloc` at a place of an interface
   yields any value of the place, by D of "Answers of 2026-11-19" in
   docs/decisions.md. The call writes one word, the object, and the handler
   two. Both write a slot of two words whose table is zero at first. An
   object without a table afterwards is the one the call made, or one the
   handler yielded by its class, and it takes the table of its class
   there. */
static struct ir_operand handled_to_interface(struct lowerer *l,
                                              const struct expr *e)
{
    const struct expr *operand = e->as.cast.operand;
    struct ir_operand slot =
        lower_temp(l, ir_entry_slot(l->f, lower_vtype_of(l, e->type)));
    struct ir_operand word = lower_context_word(l, e->type, slot);
    struct ir_operand object;
    struct ir_operand table;
    struct ir_operand has_table;
    struct ir_operand held;
    struct ir_block *bare;
    struct ir_block *set;
    struct ir_block *join;

    ir_store(l->f, l->b, IR_PTR, ir_int_op(IR_PTR, 0), word);
    if (operand->kind == EXPR_ALLOC) {
        lower_alloc_into(l, operand, slot);
    } else {
        struct ir_operand err;
        l->out_address = slot;
        err = lower_call(l, operand);
        lower_handle_error(l, operand, err, slot, true, lower_none());
    }
    bare = lower_new_block(l);
    set = lower_new_block(l);
    join = lower_new_block(l);
    object = lower_interface_words(l, slot, &table);
    has_table = lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8, table,
                                        ir_int_op(IR_PTR, 0)));
    ir_branch(l->f, l->b, has_table, join, bare);
    l->b = bare;
    held = lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8, object,
                                   ir_int_op(IR_PTR, 0)));
    ir_branch(l->f, l->b, held, set, join);
    l->b = set;
    table = table_for(l, object, operand->type->element, e->type->element,
                      &e->pos);
    ir_store(l->f, l->b, IR_PTR, table, word);
    ir_jump(l->f, l->b, join);
    l->b = join;
    return slot;
}

/* DESIGN: `none` of a `?*C` becomes `none` of the interface, two zero
   words, and reads no table. */
struct ir_operand lower_to_interface_pointer(struct lowerer *l,
                                             const struct expr *e)
{
    const struct expr *operand = e->as.cast.operand;
    const struct type *from = operand->type;
    struct ir_operand object;
    struct ir_operand held;
    struct ir_operand table;
    struct ir_block *set;
    struct ir_block *join;
    uint32_t result;

    if (lower_is_handled_alloc(operand) ||
        (lower_is_handled_call(operand) && operand->as.call.out != NULL)) {
        return handled_to_interface(l, e);
    }
    object = lower_expr(l, operand);
    if (!from->nullable) {
        table = table_for(l, object, from->element, e->type->element,
                          &e->pos);
        return lower_pair(l, e->type, object, table);
    }
    result = ir_unary(l->f, l->b, IR_COPY, IR_PTR, ir_int_op(IR_PTR, 0));
    held = lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8, object,
                                   ir_int_op(IR_PTR, 0)));
    set = lower_new_block(l);
    join = lower_new_block(l);
    ir_branch(l->f, l->b, held, set, join);
    l->b = set;
    table = table_for(l, object, from->element, e->type->element, &e->pos);
    ir_assign(l->f, l->b, result, table);
    ir_jump(l->f, l->b, join);
    l->b = join;
    return lower_pair(l, e->type, object, lower_temp(l, result));
}

struct ir_operand lower_interface_words(struct lowerer *l,
                                        struct ir_operand at,
                                        struct ir_operand *table)
{
    struct ir_operand object = lower_temp(l, ir_load(l->f, l->b, IR_PTR, at));
    struct ir_operand word =
        lower_offset_address(l, at,
                             ir_sym_operand(l->m,
                                            ir_sym_size_of(
                                                l->m, ir_scalar(IR_PTR))));

    *table = lower_temp(l, ir_load(l->f, l->b, IR_PTR, word));
    return object;
}

struct ir_operand lower_interface_entry(struct lowerer *l,
                                        const struct expr *e, size_t params,
                                        struct ir_operand table,
                                        size_t *slot)
{
    struct ir_operand offset;

    *slot = lower_table_index(e->as.call.dispatch, &e->as.call.entry, params);
    lower_note_table_read(l, e->as.call.dispatch, &e->as.call.entry, params,
                          *slot);
    offset = lower_entry_offset(l, *slot);
    return lower_temp(l, ir_load_access(l->f, l->b,
                                        lower_offset_address(l, table, offset),
                                        IR_ACCESS_ENTRY));
}

const struct ir_function *lower_interface_signature(struct lowerer *l,
                                                    const struct type *fn)
{
    struct type nothing = {0};
    struct type object = {0};
    struct type direct = *fn;
    const struct ir_function *f;

    nothing.kind = TYPE_VOID;
    object.kind = TYPE_POINTER;
    object.element = &nothing;
    direct.params = alloc_zeroed(fn->param_count, sizeof *direct.params);
    memcpy(direct.params, fn->params,
           fn->param_count * sizeof *direct.params);
    direct.params[0] = &object;
    f = lower_signature(l, &direct);
    free(direct.params);
    return f;
}
