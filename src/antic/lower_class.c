/* The functions lowering writes for a class. The init of a class with
   the defaults of its fields, `construct` and the run of its bodies. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema.h"
#include "text.h"
#include "types.h"
#include "lower_lowerer.h"

/* Whether field has a default, declared here or read from a library
   file, or takes `T { }` as an inline class value. */
bool lower_has_default(const struct struct_field *field)
{
    return field->value != NULL || field->constant != NULL ||
           sema_field_takes_literal(field);
}

/* DESIGN: every complete class has a function that prepares an object
   allocated elsewhere. It stores the table pointer and writes the
   default of every field of the chain, as a literal of the class does.
   Then it runs construct when that takes no arguments and cannot fail.
   The registry marks any other class as one it cannot make. The
   registry that `Object.deserialize` reads names it as
   `<Class>.init:written`, by LOWER_WRITTEN, so a function of the class
   named `init` keeps its own name. An abstract class has no complete
   value and therefore none. */

/* The init function of class t, declared in the module that declares t
   and referred to from any other. */
static struct ir_function *lower_init_function(struct lowerer *l,
                                               const struct type *t)
{
    char *module = lower_cstr(&t->module);
    struct ir_function *f;
    struct text name = {0};

    lower_class_part(&name, t, "init");
    f = lower_find_function(l->m, module, text_cstr(&name));
    if (f == NULL) {
        f = lower_defines(l, t, module)
                ? ir_function_add(l->m, module, text_cstr(&name), IR_VOID,
                                  IR_NO_AGG)
                : ir_declare_add(l->m, module, text_cstr(&name), IR_VOID,
                                 IR_NO_AGG);
        ir_param_add(f, IR_PTR, IR_NO_AGG);
    }
    text_free(&name);
    free(module);
    return f;
}

/* The scalar default of field. The declaring module lowers the
   expression, and any other module the value its library file carries. */
static struct ir_operand default_scalar(struct lowerer *l,
                                        const struct struct_field *field)
{
    if (field->value != NULL) {
        return lower_expr(l, field->value);
    }
    return lower_constant(l, field->constant, lower_ir_type_of(field->type));
}

/* Put the default of `T-15` of docs/v2-spec.md for the type t at address. A
   struct and a class are written as their literal without a field writes
   them. */
static void store_type_default(struct lowerer *l, const struct type *t,
                               struct ir_operand address)
{
    struct const_value single;
    size_t i;

    switch (t->kind) {
    case TYPE_STRUCT:
        lower_prepare_object(l, t, NULL, address);
        return;
    case TYPE_CLASS:
        ir_call(l->f, l->b, IR_VOID, ir_func_op(lower_init_function(l, t)),
                &address, 1);
        return;
    case TYPE_ARRAY:
        lower_each_element(l, t, address, store_type_default);
        return;
    case TYPE_TUPLE:
        for (i = 0; i < t->field_count; i++) {
            store_type_default(
                l, t->fields[i].type,
                lower_offset_address(l, address,
                                     lower_field_offset(l, t,
                                                        &t->fields[i].name)));
        }
        return;
    case TYPE_SLICE:
        ir_store(l->f, l->b, IR_PTR, ir_int_op(IR_PTR, 0), address);
        ir_store(l->f, l->b, IR_I64, ir_int_op(IR_I64, 0),
                 lower_offset_address(l, address,
                                      lower_field_offset(l, t,
                                                         &lower_len_name)));
        return;
    default:
        if (sema_single_default(t, &single)) {
            lower_store_constant(l, t, &single, address);
        }
    }
}

/* Whether every bit of the constant v of a place of the type t is zero. The
   sign bit of -0.0 is set, and a text has the address of its bytes. The
   constant of a `?T` is its value or none, and a value there sets the flag,
   so only none is zero, by T820 of docs/audit/tests-findings.md. */
static bool constant_is_zero(const struct type *t, const struct const_value *v)
{
    static const double zero = 0;
    size_t i;

    if (t->kind == TYPE_OPTIONAL) {
        return v->kind == CONST_NULL;
    }
    switch (v->kind) {
    case CONST_INT:
        return v->as.integer == 0;
    case CONST_FLOAT:
        return memcmp(&v->as.floating, &zero, sizeof zero) == 0;
    case CONST_BOOL:
        return !v->as.boolean;
    case CONST_CHAR:
        return v->as.character == 0;
    case CONST_NULL:
        return true;
    case CONST_ARRAY: case CONST_REPEAT:
        for (i = 0; i < v->as.aggregate.count; i++) {
            if (!constant_is_zero(t->element, &v->as.aggregate.items[i])) {
                return false;
            }
        }
        return true;
    case CONST_STRUCT:
        for (i = 0; i < v->as.aggregate.count; i++) {
            if (!constant_is_zero(t->fields[i].type,
                                  &v->as.aggregate.items[i])) {
                return false;
            }
        }
        return true;
    default:
        return false;
    }
}

bool lower_default_is_zero(const struct type *t)
{
    struct const_value single;
    size_t i;

    switch (t->kind) {
    case TYPE_SLICE:
        return true;
    case TYPE_ARRAY:
        return lower_default_is_zero(t->element);
    case TYPE_TUPLE:
        for (i = 0; i < t->field_count; i++) {
            if (!lower_default_is_zero(t->fields[i].type)) {
                return false;
            }
        }
        return true;
    case TYPE_STRUCT:
        for (i = 0; i < t->field_count; i++) {
            if (t->fields[i].constant == NULL ||
                !constant_is_zero(t->fields[i].type, t->fields[i].constant)) {
                return false;
            }
        }
        return true;
    default:
        return sema_single_default(t, &single) &&
               constant_is_zero(t, &single);
    }
}

void lower_store_defaults(struct lowerer *l, const struct type *t,
                          struct ir_operand count, struct ir_operand first)
{
    lower_each_of(l, t, count, first, store_type_default);
}

/* Put the default of field at address. */
static void store_default(struct lowerer *l, const struct struct_field *field,
                          struct ir_operand address)
{
    if (field->value == NULL && field->constant == NULL) {
        store_type_default(l, field->type, address);
        return;
    }
    /* A copy of a generic shares the tree of a default with its generic,
       whose `none` has the type `?T` of the parameter. The `none` goes by
       the type of the field, T780 of docs/audit/tests-findings.md. That is
       a flag, or for a pointer or a function its own words. */
    if (field->value != NULL && field->value->kind == EXPR_NONE) {
        if (field->type->kind == TYPE_OPTIONAL) {
            lower_set_optional(l, field->type, NULL, address, 0);
        } else {
            store_type_default(l, field->type, address);
        }
        return;
    }
    if (field->value != NULL) {
        lower_store_value(l, field->type, field->value, address);
        return;
    }
    lower_store_constant(l, field->type, field->constant, address);
}

/* Put the default of field i of owner into the object at object. A
   bitfield goes into its unit and every other field to its offset. The
   object's address is the address of every class of its chain. */
void lower_store_field_default(struct lowerer *l, const struct type *owner,
                               size_t i, struct ir_operand object)
{
    const struct struct_field *field = &owner->fields[i];

    if (field->bits != 0) {
        struct ir_operand v = default_scalar(l, field);
        ir_bitstore(l->f, l->b, lower_ir_type_of(field->type), v, object,
                    lower_agg_of(l, owner), (uint32_t)i);
        return;
    }
    store_default(l, field,
                  lower_offset_address(l, object,
                                       lower_field_offset(l, owner,
                                                          &field->name)));
}

void lower_class_init(struct lowerer *l, const struct item *it)
{
    const struct type *t = it->symbol->type;
    struct ir_function *f;
    struct ir_block *entry;
    struct ir_operand self;

    f = lower_init_function(l, t);
    entry = ir_block_add(f);
    l->f = f;
    l->b = entry;
    self = lower_temp(l, f->params[0].temp);
    lower_prepare_object(l, t, NULL, self);
    lower_run_construct(l, t, self);
    ir_ret(l->f, l->b, IR_VOID, lower_none());
}

/* Branch to a new block when the class value at p has a table, and give
   the block after it, where both paths meet. An inline class field has a
   zero table when a `construct` that may fail has not reached it. It holds
   nothing. */
struct ir_block *lower_when_made(struct lowerer *l, struct ir_operand p)
{
    struct ir_block *made = lower_new_block(l);
    struct ir_block *after = lower_new_block(l);
    struct ir_operand table = lower_temp(l, ir_load(l->f, l->b, IR_PTR, p));

    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8, table,
                                      ir_int_op(IR_PTR, 0))),
              made, after);
    l->b = made;
    return after;
}

/* The function `name` with an entry of t or of a class above it. */
const struct item *lower_find_member_fn(const struct type *t,
                                        const struct name *name)
{
    size_t i;

    for (; t != NULL; t = t->kind == TYPE_CLASS ? t->base : NULL) {
        for (i = 0; i < t->member_count; i++) {
            const struct item *m = t->members[i];
            if (m->kind == ITEM_FN && m->pub &&
                lower_same_name(&m->name, name)) {
                return m;
            }
        }
    }
    return NULL;
}

/* Run every `construct` without arguments of the chain of t on the
   object at dest. One that may fail is not among them: the class below
   calls it and handles its error, by `C-10` of docs/v2-spec.md.
   DESIGN: `construct` runs after every field has its first value, whether
   `T()`, a default or the literal of a class below t made the object, and
   base first down the chain. A base therefore sees its own fields
   before the class below it adds to them. A class without one adds
   nothing. */
void lower_run_construct(struct lowerer *l, const struct type *t,
                         struct ir_operand dest)
{
    static const struct name construct_name = {"construct", 9};
    size_t i;

    if (t == NULL || t->kind != TYPE_CLASS) {
        return;
    }
    lower_run_construct(l, t->base, dest);
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind != ITEM_FN || !lower_same_name(&m->name, &construct_name) ||
            m->symbol == NULL || !lower_has_body(m) ||
            m->symbol->type->param_count != 1 || m->may_fail) {
            continue;
        }
        ir_call(l->f, l->b, IR_VOID,
                ir_func_op(lower_callee_function(l, m->symbol)), &dest, 1);
    }
}

/* DESIGN: `T(args)` writes the table pointers and the defaults of the
   whole chain. Then it runs every `construct` without arguments, base
   first, and last the one the class declares with the arguments. The
   object is complete before its own body sees it. */
struct ir_operand lower_construct(struct lowerer *l,
                                  const struct expr *e,
                                  struct ir_operand dest)
{
    static const struct name construct_name = {"construct", 9};
    const struct type *t = e->as.call.builds;
    struct ir_operand *args;
    const struct item *m = NULL;
    uint32_t result;
    bool fails;
    size_t count;
    size_t i;

    lower_prepare_object(l, t, NULL, dest);
    if (t->base != NULL) {
        lower_run_construct(l, t->base, dest);
    }
    for (i = 0; i < t->member_count; i++) {
        if (t->members[i]->kind == ITEM_FN &&
            lower_same_name(&t->members[i]->name, &construct_name)) {
            m = t->members[i];
        }
    }
    if (m == NULL || m->symbol == NULL) {
        return lower_none();
    }
    args = alloc_zeroed(alloc_sum(alloc_product(e->as.call.arg_count, 2), 1),
                        sizeof *args);
    args[0] = dest;
    count = 1;
    /* An argument at a parameter of the form of two words passes as two
       words, as at any call. */
    for (i = 0; i < e->as.call.arg_count; i++) {
        const struct type *sig = m->symbol->type;
        struct ir_operand value = lower_expr(l, e->as.call.args[i]);
        value = lower_held_argument(
            l, e->as.call.args[i],
            (const struct expr *const *)e->as.call.args + i + 1,
            e->as.call.arg_count - i - 1,
            i + 1 < sig->param_count ? sig->params[i + 1] : NULL, value);
        lower_push_argument(l, args, &count, value,
                            i + 1 < sig->param_count ? sig->params[i + 1]
                                                     : NULL);
    }
    /* A `construct` that may fail returns `?*Error`, which the checker
       gave its type. One that cannot fail returns nothing. */
    fails = m->symbol->type->result->kind != TYPE_VOID;
    result = ir_call(l->f, l->b, fails ? IR_PTR : IR_VOID,
                     ir_func_op(lower_callee_function(l, m->symbol)), args,
                     count);
    free(args);
    return fails ? lower_temp(l, result) : lower_none();
}
