/* The sites of the hooks in lowering. Which classes are traced, the calls
   of a hook with its handler, and the `changed` hook of a field that an
   assignment writes. */

#include <string.h>

#include "sema.h"
#include "text.h"
#include "types.h"
#include "lower_lowerer.h"

/* DESIGN: a hook site is one call of the runtime with the object and the
   hook. The runtime holds the handler, the order of the two calls and
   the compare against the root's empty body. The order then stands in
   one place and the compiler writes no branch. `--no-hooks` drops every
   site, the five always-on ones as well. */
void lower_hook_object(struct lowerer *l, enum hook_kind hook,
                       struct ir_operand object)
{
    struct ir_operand args[2];

    uint64_t kind = (uint64_t)hook;

    if (!l->hooks || l->b == NULL || object.kind == IR_NONE) {
        return;
    }
    if (hook == HOOK_CREATED && object.kind == IR_TEMP &&
        l->heap_object.kind == IR_TEMP && l->heap_function == l->f &&
        object.as.temp == l->heap_object.as.temp) {
        kind |= HOOK_ON_HEAP;
    }
    args[0] = object;
    args[1] = ir_int_op(IR_I64, kind);
    lower_rt_call(l, RT_FN_HOOK, args);
}

/* Record that the object at the temporary at is built at the start of
   memory of its own on the heap, or no longer when at is IR_NONE. Gives
   what it replaces, for the caller to put back. */
struct ir_operand lower_build_on_heap(struct lowerer *l, struct ir_operand at)
{
    struct ir_operand before = l->heap_object;

    l->heap_object = at;
    l->heap_function = l->f;
    return before;
}

/* Whether the `--trace` pattern names the module path of the class, a
   package above it, or the class itself, by its name or by its module
   path and its name. The second names that class alone, by item 5 of
   "Answers of 2026-11-29". */
static bool pattern_names(const char *pattern, const struct type *t)
{
    size_t length = strlen(pattern);
    size_t module = t->module.length;

    if (t->name.length == length &&
        memcmp(t->name.text, pattern, length) == 0) {
        return true;
    }
    if (module > 0 && module + 1 + t->name.length == length &&
        memcmp(t->module.text, pattern, module) == 0 &&
        pattern[module] == '.' &&
        memcmp(t->name.text, pattern + module + 1, t->name.length) == 0) {
        return true;
    }
    if (t->module.length == length &&
        memcmp(t->module.text, pattern, length) == 0) {
        return true;
    }
    return t->module.length > length && t->module.text[length] == '.' &&
           memcmp(t->module.text, pattern, length) == 0;
}

/* DESIGN: a class is instrumented when it asked for the call hooks with
   the contextual `trace` and the build compiles marked code. A `--trace`
   pattern that names its package or itself instruments it as well, which
   reaches code that did not ask. The library file carries the marking,
   so a class of another module answers the same question. */
bool lower_traced_class(const struct lowerer *l, const struct type *t)
{
    size_t i;

    if (!l->hooks || t == NULL || t->kind != TYPE_CLASS) {
        return false;
    }
    if (l->trace_marked && t->traced) {
        return true;
    }
    /* A pattern that names a generic class names each copy of it, as
       `trace` before the generic marks each copy, by T433 of
       docs/audit/tests-findings.md. */
    for (i = 0; i < l->pattern_count; i++) {
        if (pattern_names(l->patterns[i], t) ||
            (t->generic != NULL &&
             pattern_names(l->patterns[i], t->generic))) {
            return true;
        }
    }
    return false;
}

/* The `enter` or the `leave` hook of the function being lowered, which
   names itself. A function that is not instrumented writes none. */
void lower_hook_call(struct lowerer *l, enum hook_kind hook)
{
    struct ir_operand args[4];

    if (l->trace_name == NULL || l->b == NULL) {
        return;
    }
    args[0] = l->trace_self;
    args[1] = ir_int_op(IR_I64, (uint64_t)hook);
    args[2] = lower_temp(l, ir_addr(l->f, l->b, ir_global_op(l->trace_name)));
    args[3] = ir_int_op(IR_I64, (uint64_t)l->trace_name_length);
    lower_rt_call(l, RT_FN_HOOK_CALL, args);
}

/* The `failed` hook, before the `leave` of an exit that gives an error. */
void lower_hook_failed(struct lowerer *l, struct ir_operand err)
{
    struct ir_operand args[4];

    if (l->trace_name == NULL || l->b == NULL ||
        err.kind == IR_NONE) {
        return;
    }
    args[0] = l->trace_self;
    args[1] = lower_temp(l, ir_addr(l->f, l->b, ir_global_op(l->trace_name)));
    args[2] = ir_int_op(IR_I64, (uint64_t)l->trace_name_length);
    args[3] = err;
    lower_rt_call(l, RT_FN_HOOK_FAILED, args);
}

/* The `copied` hook, after `dup` made the object at `made` out of the
   one at `from`. */
void lower_hook_copied(struct lowerer *l, struct ir_operand made,
                       struct ir_operand from)
{
    struct ir_operand args[2];

    if (!l->hooks || l->b == NULL || made.kind == IR_NONE) {
        return;
    }
    args[0] = made;
    args[1] = from;
    lower_rt_call(l, RT_FN_HOOK_COPIED, args);
}

/* The level of the chain of t that declares the field name, with the
   index of its record in the field list of that level. NULL when no
   level lists it, which a bitfield and a table field are. */
static const struct type *record_of_field(const struct type *t,
                                          const struct name *name,
                                          size_t *index)
{
    const struct type *up;
    size_t i;
    size_t n;

    for (up = t; up != NULL; up = up->kind == TYPE_CLASS ? up->base : NULL) {
        n = 0;
        for (i = 0; i < up->field_count; i++) {
            if (!lower_listed_field(&up->fields[i])) {
                continue;
            }
            if (lower_same_name(&up->fields[i].name, name)) {
                *index = n;
                return up;
            }
            n++;
        }
    }
    return NULL;
}

/* DESIGN: the `changed` hook takes the record of the written field from
   the field list its descriptor carries. It reads what reflection
   already holds, and the compiler writes no record of its own.
   `--no-reflect` leaves the descriptor without the list, and the list
   itself is still written for the hook. A write to an element of an
   array field or to a field of a struct field takes the record of the
   field of the class that holds it in place, the root of the place, by
   item 4 of "Answers of 2026-11-29". */
void lower_hook_changed(struct lowerer *l, const struct place *p,
                        const struct expr *target)
{
    struct ir_operand args[2];
    struct ir_operand list;
    struct ir_operand at;
    struct ir_operand object;
    const struct type *owner;
    const struct name *field;
    const struct type *up;
    size_t index = 0;

    if (!l->trace_writes || l->b == NULL) {
        return;
    }
    if (target->kind == EXPR_FIELD && p->object.kind != IR_NONE &&
        lower_traced_class(l, p->owner)) {
        object = p->object;
        owner = p->owner;
        field = &target->as.field.name;
    } else if (p->root_owner != NULL && lower_traced_class(l, p->root_owner)) {
        object = p->root_object;
        owner = p->root_owner;
        field = p->root_field;
    } else {
        return;
    }
    up = record_of_field(owner, field, &index);
    if (up == NULL) {
        return;
    }
    /* The record of the field stands index records into the list. The
       list is an array, which has no fields to take the offset of, by
       T114 of docs/audit/tests-findings.md. */
    list = lower_temp(l, ir_addr(l->f, l->b,
                                 ir_global_op(lower_class_fields(l, up))));
    at = ir_sym_operand(
        l->m, ir_sym_op(l->m, IR_MUL, IR_I64,
                        ir_sym_size_of(l->m,
                                       ir_aggregate(rt_record_agg(
                                           l->m, RT_RECORD_FIELD))),
                        ir_sym_int(l->m, IR_I64, index)));
    args[0] = object;
    args[1] = lower_offset_address(l, list, at);
    lower_rt_call(l, RT_FN_HOOK_CHANGED, args);
}
