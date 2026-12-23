/* The owning values of lowering. One teardown and one clear of
   a class value and of an array of them, the teardown the compiler writes
   for each class, and the one preparation of a new object with its defaults.
   sema_needs_teardown is the one rule of what a teardown reaches. */

#include "lower_lowerer.h"

/* The work on every element, which reaches each of them unchanged: a
   teardown with the made_only of lower_destroy_owned, or a clear, which
   does not read it. deletes takes the memory behind each element, by `M-8`
   of docs/v2-spec.md. */
struct owned_work {
    bool clear;
    bool made_only;
    bool deletes;
};

static void delete_words(struct lowerer *l, const struct type *t,
                         struct ir_operand at, bool owned);

static void work_on(struct lowerer *l, const struct type *t,
                    struct ir_operand at, struct owned_work w)
{
    if (w.clear) {
        lower_clear_owned(l, t, at);
    } else if (w.deletes) {
        delete_words(l, t, at, false);
    } else {
        lower_destroy_owned(l, t, at, w.made_only);
    }
}

/* The innermost element type of the array t. */
static const struct type *innermost(const struct type *t)
{
    while (t->kind == TYPE_ARRAY) {
        t = t->element;
    }
    return t;
}

struct ir_operand lower_array_count(struct lowerer *l, const struct type *t)
{
    struct ir_operand count = ir_int_op(IR_I64, 1);

    for (; t->kind == TYPE_ARRAY; t = t->element) {
        struct ir_operand length =
            t->length_of != NULL ? ir_sym_operand(l->m,
                                                  lower_sym_of(l, t->length_of))
                                 : ir_int_op(IR_I64, t->length);
        count = lower_temp(l,
                           ir_binary(l->f, l->b, IR_MUL, IR_I64, count,
                                     length));
    }
    return count;
}

/* DESIGN: the one loop over a run of elements. It goes last to first, as
   the locals of a block go, so every sequence is torn down in one order:
   an array at any depth, which is one run of its innermost elements, and
   the buffer of an `own` slice. count elements of type element start at
   base. */
static void each_element(struct lowerer *l, const struct type *element,
                         struct ir_operand count, struct ir_operand base,
                         struct owned_work w)
{
    struct ir_operand size = lower_size_operand(l, element);
    struct ir_block *test = lower_new_block(l);
    struct ir_block *body = lower_new_block(l);
    struct ir_block *done = lower_new_block(l);
    uint32_t index = ir_unary(l->f, l->b, IR_COPY, IR_I64, count);
    struct ir_operand offset;
    struct ir_operand at;

    ir_jump(l->f, l->b, test);
    l->b = test;
    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_SGT, IR_I8,
                                      lower_temp(l, index),
                                      ir_int_op(IR_I64, 0))),
              body, done);
    l->b = body;
    ir_assign(l->f, l->b, index,
              lower_temp(l, ir_binary(l->f, l->b, IR_SUB, IR_I64,
                                      lower_temp(l, index),
                                      ir_int_op(IR_I64, 1))));
    offset = lower_temp(l, ir_binary(l->f, l->b, IR_MUL, IR_I64,
                                     lower_temp(l, index), size));
    at = lower_temp(l, ir_ptradd(l->f, l->b, base, offset));
    work_on(l, element, at, w);
    ir_jump(l->f, l->b, test);
    l->b = done;
}

/* The work on every element of the array t at at. */
static void each_array_element(struct lowerer *l, const struct type *t,
                               struct ir_operand at, struct owned_work w)
{
    struct ir_operand count = lower_array_count(l, t);

    each_element(l, innermost(t), count, at, w);
}

/* Branch to a new block when the pointer p is not `none`, and give the
   block after it. */
static struct ir_block *when_set(struct lowerer *l, struct ir_operand p)
{
    struct ir_block *set = lower_new_block(l);
    struct ir_block *after = lower_new_block(l);

    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8, p,
                                      ir_int_op(IR_PTR, 0))),
              set, after);
    l->b = set;
    return after;
}

/* Close the block that when_set or lower_when_made opened. */
static void join(struct lowerer *l, struct ir_block *after)
{
    ir_jump(l->f, l->b, after);
    l->b = after;
}

void lower_destroy_owned(struct lowerer *l, const struct type *t,
                         struct ir_operand at, bool made_only)
{
    struct owned_work w = {false, made_only, false};
    struct ir_block *after;

    switch (t->kind) {
    case TYPE_CLASS:
        after = NULL;
        if (made_only) {
            after = lower_when_made(l, at);
        } else {
            lower_check_table(l, lower_temp(l, ir_load(l->f, l->b, IR_PTR, at)),
                              t, NULL);
        }
        ir_call(l->f, l->b, IR_VOID,
                ir_func_op(lower_class_function(l, t, "destroy")), &at, 1);
        if (after != NULL) {
            join(l, after);
        }
        return;
    case TYPE_ARRAY:
        each_array_element(l, t, at, w);
        return;
    default:
        return;
    }
}

void lower_clear_owned(struct lowerer *l, const struct type *t,
                       struct ir_operand at)
{
    struct owned_work w = {true, false, false};

    switch (t->kind) {
    case TYPE_CLASS:
        ir_store(l->f, l->b, IR_PTR, ir_int_op(IR_PTR, 0), at);
        return;
    case TYPE_ARRAY:
        each_array_element(l, t, at, w);
        return;
    default:
        return;
    }
}

/* Whether `delete` takes a value of the type t: a pointer, a pointer to an
   interface, a slice or a `str`. An `own` slice and an `own` collection delete
   each element of one of these. */
static bool deletable(const struct type *t)
{
    return t->kind == TYPE_POINTER || t->kind == TYPE_SLICE ||
           t->kind == TYPE_STR;
}

/* Delete what the pointer v points at: count elements of the type t names,
   in the memory that starts at v. owned deletes each element first. */
static void delete_memory(struct lowerer *l, const struct type *t,
                          struct ir_operand v, struct ir_operand count,
                          bool owned)
{
    const struct type *element = t->element;

    if (t->kind == TYPE_POINTER && element->kind == TYPE_CLASS) {
        lower_object_call(l, RT_FN_DELETE, v, t);
        return;
    }
    if (t->kind == TYPE_STR || element->kind == TYPE_U8) {
        lower_rt_call(l, RT_FN_DELETE_TEXT, &v);
        return;
    }
    if (owned || sema_needs_teardown(element)) {
        struct ir_block *after = when_set(l, v);
        struct owned_work w = {false, false, owned};
        each_element(l, element, count, v, w);
        join(l, after);
    }
    ir_call(l->f, l->b, IR_VOID,
            ir_func_op(lower_c_function(l, "free", IR_VOID, IR_PTR)), &v, 1);
}

/* DESIGN: `delete` and the teardown of an `own` field take the memory of
   the value of type t at at, a pointer, a slice or a `str`, in this one
   form. An object behind a pointer to a class is deleted through its
   table, since it may be of a class below the one the type names. Any
   other element is torn down in place by the one teardown, the elements of
   a slice last to first, and the memory then goes back with `free`. A
   pointer that is `none` holds nothing, and `free` of it does nothing. The
   text of a `str` goes back through the runtime, which knows the empty one. So
   does memory of bytes, since `b""` and the bytes of `""` are the empty text.
   owned says that a field of the type is `own`, so the elements of a slice
   that `delete` takes are deleted before the slice, by `M-8`. A plain
   `delete` of a slice leaves them, by `M-6`. */
static void delete_words(struct lowerer *l, const struct type *t,
                         struct ir_operand at, bool owned)
{
    const struct type *element = t->element;
    struct ir_operand v = lower_temp(l, ir_load(l->f, l->b, IR_PTR, at));
    struct ir_operand count = ir_int_op(IR_I64, 1);

    if (types_is_interface_pointer(t)) {
        struct ir_operand args[2];
        args[0] = lower_interface_words(l, at, &args[1]);
        lower_rt_call(l, RT_FN_DELETE_INTERFACE, args);
        return;
    }
    owned = owned && t->kind == TYPE_SLICE && deletable(element);
    if (t->kind == TYPE_SLICE && (owned || sema_needs_teardown(element))) {
        count = lower_slice_length(l, at, t);
    }
    delete_memory(l, t, v, count, owned);
}

void lower_delete(struct lowerer *l, const struct expr *e)
{
    const struct type *t = e->type;
    struct ir_operand v = lower_expr(l, e);

    /* An element of a collection, whose type `delete` may not take. */
    if (!deletable(t)) {
        return;
    }
    if (lower_is_aggregate(t)) {
        delete_words(l, t, v, false);
    } else {
        delete_memory(l, t, v, ir_int_op(IR_I64, 1), false);
    }
}

/* The address of the field f of level up in the object at self. */
static struct ir_operand field_at(struct lowerer *l, const struct type *up,
                                  const struct struct_field *f,
                                  struct ir_operand self)
{
    return lower_offset_address(l, self, lower_field_offset(l, up, &f->name));
}

/* DESIGN: an `own` collection deletes its elements by `M-8` of
   docs/v2-spec.md, and its own `destruct` then frees the storage. Only the
   collection knows where its elements stand, so the class declares
   `delete_elements`, and the teardown of the field calls it. A collection
   whose elements `delete` does not take needs no call. */
static void delete_elements(struct lowerer *l, const struct type *t,
                            struct ir_operand at)
{
    static const struct name elements_name = {"delete_elements", 15};
    const struct item *fn = lower_level_fn(t, &elements_name);
    bool any = false;
    size_t i;

    for (i = 0; i < t->generic->type_param_count; i++) {
        any = any || deletable(t->args[i]);
    }
    if (any && fn != NULL) {
        ir_call(l->f, l->b, IR_VOID,
                ir_func_op(lower_callee_function(l, fn->symbol)), &at, 1);
    }
}

/* The teardown of the field f of level up, in the object at self. An `own`
   field holds `none` afterwards, so a second teardown frees nothing.
   made_only passes over a class value that nothing made yet, whose table is
   zero. */
static void teardown_field(struct lowerer *l, const struct type *up,
                           const struct struct_field *f,
                           struct ir_operand self, bool made_only)
{
    if (f->form != FIELD_PLAIN) {
        return;
    }
    if (f->owned && deletable(f->type)) {
        struct ir_operand at = field_at(l, up, f, self);
        delete_words(l, f->type, at, true);
        ir_store(l->f, l->b, IR_PTR, ir_int_op(IR_PTR, 0), at);
        return;
    }
    if (f->owned && sema_is_collection(f->type)) {
        struct ir_operand at = field_at(l, up, f, self);
        struct ir_block *after = made_only ? lower_when_made(l, at) : NULL;
        delete_elements(l, f->type, at);
        lower_destroy_owned(l, f->type, at, false);
        if (after != NULL) {
            join(l, after);
        }
        return;
    }
    if (sema_needs_teardown(f->type)) {
        lower_destroy_owned(l, f->type, field_at(l, up, f, self), made_only);
    }
}

/* Whether a level of the chain of the class t declares a `construct`
   that may fail, whose error exits tear down what was built. */
bool lower_chain_unbuilds(const struct type *t)
{
    static const struct name construct_name = {"construct", 9};
    const struct type *up;

    for (up = t; up != NULL && up->kind == TYPE_CLASS; up = up->base) {
        const struct item *m = lower_level_fn(up, &construct_name);
        if (m != NULL && m->may_fail) {
            return true;
        }
    }
    return false;
}

/* The fields of the level up, in the order of `M-7` of docs/v2-spec.md: each
   `own` field, then each class value held inline, both last to first. */
static void teardown_level(struct lowerer *l, const struct type *up,
                           struct ir_operand self, bool made_only)
{
    size_t i;

    for (i = up->field_count; i > 0; i--) {
        if (up->fields[i - 1].owned) {
            teardown_field(l, up, &up->fields[i - 1], self, made_only);
        }
    }
    for (i = up->field_count; i > 0; i--) {
        if (!up->fields[i - 1].owned) {
            teardown_field(l, up, &up->fields[i - 1], self, made_only);
        }
    }
}

/* DESIGN: `M-7` of docs/v2-spec.md runs the `destruct` of a base after the
   fields of the class below it are gone. A call in that `destruct` therefore
   reaches the functions of the base, as in C++: the object gets the tables of
   the level up first, whatever the classes below it hold. So `as?` and
   `type_name()` see the base in every program, at the cost of one store for
   each base with a `destruct`. An interface pointer made before the teardown
   carries its own table, by `C-15`, and keeps it. LLVM takes one table for
   every load through one pointer, so the levels from up on read the object
   through a new pointer, which it knows nothing of. */
static struct ir_operand level_tables(struct lowerer *l, const struct type *up,
                                      struct ir_operand self)
{
    struct ir_operand at =
        lower_temp(l, ir_call(l->f, l->b, IR_PTR,
                              ir_func_op(lower_c_function(
                                  l, "llvm.launder.invariant.group.p0",
                                  IR_PTR, IR_PTR)),
                              &self, 1));

    lower_store_tables(l, up, at);
    return at;
}

/* The level up of an object, whose `construct` finished: its `destruct`, then
   its fields. Gives the object with the tables of up. */
static struct ir_operand unbuild_built(struct lowerer *l, const struct type *up,
                                       struct ir_operand self)
{
    static const struct name destruct_name = {"destruct", 8};
    const struct item *m = lower_level_fn(up, &destruct_name);

    if (m != NULL) {
        struct ir_operand arg;
        self = level_tables(l, up, self);
        arg = self;
        ir_call(l->f, l->b, IR_VOID,
                ir_func_op(lower_callee_function(l, m->symbol)), &arg, 1);
    }
    teardown_level(l, up, self, true);
    return self;
}

/* The level up of an object that is not built: its fields alone, last to
   first, by `C-11` of docs/v2-spec.md. */
static void unbuild_unbuilt(struct lowerer *l, const struct type *up,
                            struct ir_operand self)
{
    size_t i;

    for (i = up->field_count; i > 0; i--) {
        teardown_field(l, up, &up->fields[i - 1], self, true);
    }
}

void lower_unbuild_read(struct lowerer *l, const struct type *t,
                        struct ir_operand self, struct ir_operand unbuilt,
                        size_t most)
{
    const struct type *up;
    size_t depth = 0;

    for (up = t; up != NULL && up->base != NULL; up = up->base, depth++) {
        if (depth == 0) {
            unbuild_unbuilt(l, up, self);
        } else if (depth >= most) {
            unbuild_built(l, up, self);
        } else {
            struct ir_block *built = lower_new_block(l);
            struct ir_block *open = lower_new_block(l);
            struct ir_block *after = lower_new_block(l);
            ir_branch(l->f, l->b,
                      lower_temp(l, ir_binary(l->f, l->b, IR_SGT, IR_I8,
                                              unbuilt,
                                              ir_int_op(IR_I64, depth))),
                      open, built);
            l->b = open;
            unbuild_unbuilt(l, up, self);
            join(l, after);
            l->b = built;
            unbuild_built(l, up, self);
            join(l, after);
        }
    }
}

/* The part of the base of the class t in the object at self, torn down
   as the teardown of an object of the base does, level by level. The
   `destruct` of a level whose `construct` did not run is left out, by
   `C-11` of docs/v2-spec.md. called says whether the `construct` of t
   called the one above it, and each one that ran says so for the next. The
   fields go either way, since the defaults filled them, and those of a
   level that is not built go last to first, by `C-11`. */
static void unbuild_base(struct lowerer *l, const struct type *t,
                         struct ir_operand self, bool called)
{
    static const struct name construct_name = {"construct", 9};
    const struct type *up;

    for (up = t->base; up != NULL && up->base != NULL; up = up->base) {
        const struct item *made = lower_level_fn(up, &construct_name);
        if (made == NULL || called) {
            self = unbuild_built(l, up, self);
        } else {
            unbuild_unbuilt(l, up, self);
        }
        called = called && (made == NULL || made->calls_base);
    }
}

/* DESIGN: R025 of "Rules of 2026-10-13". When a `construct` fails, the
   parts that were built before it are torn down in reverse order. The
   fields of the class of the `construct` go first, last to first. A
   field that nothing set holds `none` or a zero table, which the
   teardown passes over: prepare clears each one. The part of the base
   goes after them. Where the body calls the `construct` of its base,
   that part is built once the call gave no error, which base_built
   holds at run time. On the error path of that call the base tore down
   its own part. The `destruct` of the class itself does not run, since its
   `construct` did not finish. */
void lower_unbuild(struct lowerer *l)
{
    const struct type *t = l->unbuilds->owner->symbol->type;
    struct ir_operand self = lower_temp(l, l->f->params[0].temp);
    struct ir_block *built;
    struct ir_block *after;
    size_t i;

    for (i = t->field_count; i > 0 && l->b != NULL; i--) {
        teardown_field(l, t, &t->fields[i - 1], self, true);
    }
    if (t->base == NULL || l->b == NULL || l->base_failed) {
        return;
    }
    if (l->base_call == NULL) {
        unbuild_base(l, t, self, false);
        return;
    }
    built = lower_new_block(l);
    after = lower_new_block(l);
    ir_branch(l->f, l->b,
              lower_temp(l, ir_binary(l->f, l->b, IR_NE, IR_I8,
                                      lower_temp(l, l->base_built),
                                      ir_int_op(IR_I8, 0))),
              built, after);
    l->b = built;
    unbuild_base(l, t, self, true);
    join(l, after);
}

/* DESIGN: `M-7` of docs/v2-spec.md. The teardown takes the levels of the
   chain one after the other, the concrete class first. Each runs its
   `destruct`, deletes its `own` fields and tears down its inline class values,
   and the level of its base follows. So a `destruct` reads what its own class
   and its bases hold, and a base goes after every part of the class below it.
   The `own` fields go last to first as well. Every field takes the one
   teardown of its type. A class value held inline runs its own teardown. Its
   table is never zero in an object a literal or `construct` made, so a zero
   one traps, as every zero table does. */
void lower_class_teardown(struct lowerer *l, const struct type *t)
{
    static const struct name destruct_name = {"destruct", 8};
    struct ir_function *f = lower_class_function(l, t, "destroy");
    const struct type *up;
    struct ir_operand self;

    l->f = f;
    l->b = ir_block_add(f);
    self = lower_temp(l, f->params[0].temp);
    for (up = t; up->base != NULL; up = up->base) {
        const struct item *m = lower_level_fn(up, &destruct_name);
        if (m != NULL) {
            struct ir_operand arg;
            if (up != t) {
                self = level_tables(l, up, self);
            }
            arg = self;
            ir_call(l->f, l->b, IR_VOID,
                    ir_func_op(lower_callee_function(l, m->symbol)), &arg, 1);
        }
        teardown_level(l, up, self, false);
    }
    ir_ret(l->f, l->b, IR_VOID, lower_none());
}

/* The table pointer is the first word of every object, and the base of
   a class sits at offset 0, so it goes at dest. */
void lower_store_tables(struct lowerer *l, const struct type *t,
                        struct ir_operand dest)
{
    ir_store_access(l->f, l->b,
                    lower_temp(l, ir_addr(l->f, l->b,
                                          ir_global_op(
                                              lower_class_table(l, t)))),
                    dest, IR_ACCESS_TABLE);
}

/* Whether the literal lit names the field name. */
static bool literal_gives(const struct expr *lit, const struct name *name)
{
    size_t k;

    for (k = 0; lit != NULL && k < lit->as.struct_lit.field_count; k++) {
        if (lower_same_name(&lit->as.struct_lit.fields[k].name, name)) {
            return true;
        }
    }
    return false;
}

/* DESIGN: every new object is prepared by this one function, whatever
   made it: a literal, `T(args)`, the init that an inline field, C and
   `json.read` call, and the constant of a
   class literal that defaults a field or a parameter. It writes the table
   pointers, then the fields the literal lit or the constant value names,
   then the default of every other field of the chain. A bitfield goes
   into its unit. A struct literal
   takes the same path without the tables. lit and value are NULL where
   neither names a field. */
static void prepare(struct lowerer *l, const struct type *t,
                    const struct expr *lit, const struct const_value *value,
                    struct ir_operand dest)
{
    const struct type *up;
    bool unbuilds = t->kind == TYPE_CLASS && lower_chain_unbuilds(t);
    size_t i;

    if (t->kind == TYPE_CLASS) {
        lower_store_tables(l, t, dest);
    }
    for (i = 0; lit != NULL && i < lit->as.struct_lit.field_count; i++) {
        const struct field_init *init = &lit->as.struct_lit.fields[i];
        const struct type *at = lower_field_owner(t, &init->name);
        const struct struct_field *field = types_find_field(at, &init->name);
        if (field->bits != 0) {
            struct ir_operand v = lower_expr(l, init->value);
            lower_bitfield_check(l, field, v, &init->value->pos);
            ir_bitstore(l->f, l->b, lower_ir_type_of(field->type), v, dest,
                        lower_agg_of(l, at), (uint32_t)(field - at->fields));
            continue;
        }
        lower_store_value(l, field->type, init->value,
                          field_at(l, at, field, dest));
    }
    /* A field the literal leaves out has a default, which the checker
       required, so the value is complete however it was made. The value
       of a class holds its base as field 0, a value of the base. */
    for (up = t; up != NULL; up = up->kind == TYPE_CLASS ? up->base : NULL) {
        for (i = 0; i < up->field_count; i++) {
            const struct struct_field *field = &up->fields[i];
            const struct const_value *item =
                value != NULL ? &value->as.aggregate.items[i] : NULL;
            if (literal_gives(lit, &field->name)) {
                continue;
            }
            if (item != NULL && item->kind != CONST_DEFAULT &&
                field->form != FIELD_BASE) {
                if (field->bits != 0) {
                    ir_bitstore(l->f, l->b, lower_ir_type_of(field->type),
                                lower_constant(l, item,
                                               lower_ir_type_of(field->type)),
                                dest, lower_agg_of(l, up), (uint32_t)i);
                } else {
                    lower_store_constant(l, field->type, item,
                                         field_at(l, up, field, dest));
                }
            } else if (lower_has_default(field)) {
                lower_store_field_default(l, up, i, dest);
            } else if (unbuilds &&
                       field->form == FIELD_PLAIN &&
                       ((field->owned && deletable(field->type)) ||
                        sema_needs_teardown(field->type))) {
                /* R025 of "Rules of 2026-10-13": a `construct` of the
                   chain may fail before it sets this field, and its
                   teardown then finds nothing here. */
                struct ir_operand at = field_at(l, up, field, dest);
                if (deletable(field->type)) {
                    ir_store(l->f, l->b, IR_PTR, ir_int_op(IR_PTR, 0), at);
                } else {
                    lower_clear_owned(l, field->type, at);
                }
            }
        }
        value = value != NULL && up->field_count > 0 &&
                        up->fields[0].form == FIELD_BASE
                    ? &value->as.aggregate.items[0]
                    : NULL;
    }
}

void lower_prepare_object(struct lowerer *l, const struct type *t,
                          const struct expr *lit, struct ir_operand dest)
{
    prepare(l, t, lit, NULL, dest);
}

void lower_prepare_value(struct lowerer *l, const struct type *t,
                         const struct const_value *value,
                         struct ir_operand dest)
{
    prepare(l, t, NULL, value, dest);
}
