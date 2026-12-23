/* Pattern literals in lowering. A `re"..."` literal is a global that the
   constructor of its module fills before `main`. */

#include "alloc.h"
#include "text.h"
#include "types.h"
#include "lower_lowerer.h"

/* DESIGN: a pattern literal is a global of the module that holds the
   pointer to its Regex, one per distinct pattern. The global starts empty,
   and the function IR_PATTERNS_START of the module, which runs before main,
   fills it through the function of `anti.regex` that the checker named. A
   literal is a read of its global, so no pattern is compiled lazily and no
   flag guards a first use. */
struct ir_operand lower_pattern(struct lowerer *l, const struct expr *e)
{
    const struct ir_global *text = lower_literal_global(l, &e->as.text);
    struct ir_global *slot = NULL;
    char name[TEXT_NAME_SIZE];
    size_t i;

    for (i = 0; i < l->regex_count && slot == NULL; i++) {
        if (l->regex_literals[i].text == text->index) {
            slot = l->m->globals[l->regex_literals[i].slot];
        }
    }
    if (slot == NULL) {
        struct lower_pattern *p;
        text_format_name(name, sizeof name, "pattern.%zu", l->regex_count);
        slot = ir_global_add_value(l->m, l->module_name, name,
                                   ir_const_int(l->m, IR_PTR, 0));
        slot->mutable = true;
        l->regex_literals = alloc_grow(l->regex_literals, &l->regex_capacity,
                                       l->regex_count,
                                       sizeof *l->regex_literals);
        p = &l->regex_literals[l->regex_count++];
        p->text = text->index;
        p->length = (int64_t)e->as.text.length;
        p->slot = slot->index;
        p->make = e->symbol;
    }
    return lower_temp(
        l, ir_load(l->f, l->b, IR_PTR,
                   lower_temp(l, ir_addr(l->f, l->b, ir_global_op(slot)))));
}

/* The function IR_PATTERNS_START of the module, which makes the Regex of
   each pattern literal into its global. The back end makes it a constructor
   of the object, so it runs before main in a program and when a library
   loads. */
void lower_patterns_start(struct lowerer *l)
{
    struct ir_operand args[2];
    size_t i;

    if (l->regex_count == 0) {
        return;
    }
    l->f = ir_function_add(l->m, l->module_name, IR_PATTERNS_START, IR_VOID,
                           IR_NO_AGG);
    l->b = ir_block_add(l->f);
    for (i = 0; i < l->regex_count; i++) {
        const struct lower_pattern *p = &l->regex_literals[i];
        const struct ir_function *make = lower_callee_function(l, p->make);
        struct ir_operand made;
        args[0] = lower_temp(l, ir_addr(l->f, l->b,
                                        ir_global_op(l->m->globals[p->text])));
        args[1] = ir_int_op(IR_I64, (uint64_t)p->length);
        made = lower_temp(l, ir_call(l->f, l->b, IR_PTR, ir_func_op(make),
                                     args, 2));
        ir_store(l->f, l->b, IR_PTR, made,
                 lower_temp(l, ir_addr(l->f, l->b,
                                       ir_global_op(l->m->globals[p->slot]))));
    }
    ir_ret(l->f, l->b, IR_VOID, lower_none());
    l->f = NULL;
    l->b = NULL;
}
