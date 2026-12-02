/* The checks of AddressSanitizer that --memory-checks puts before every
   load and store, their declarations and their insertion. */

#include "memcheck.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"

bool memcheck_available(enum target t)
{
    return t != TARGET_WINDOWS_ARM64;
}

/* Whether the runtime of AddressSanitizer for t checks for leaks. The
   one of Windows has no leak check, and ends a program at start that
   asks for one. */
static bool memcheck_leaks(enum target t)
{
    return target_info(t)->os != OS_WINDOWS;
}

/* The function that replaces the one of the runtime which marks a block
   as kept until exit. It hands the block to the leak checker. */
static void declare_kept(struct ir_module *m, const char *module)
{
    struct ir_function *ignore = ir_extern_add(m, MEMCHECK_IGNORE, IR_VOID,
                                               false);
    struct ir_function *f;
    struct ir_block *b;
    struct ir_operand block;
    struct ir_operand none = {IR_NONE, IR_VOID, {0}};

    ir_param_add(ignore, IR_PTR, IR_NO_AGG);
    f = ir_function_add(m, module, MEMCHECK_KEPT, IR_VOID, IR_NO_AGG);
    f->exported = true;
    block = ir_temp_op(f, ir_param_add(f, IR_PTR, IR_NO_AGG));
    b = ir_block_add(f);
    ir_call(f, b, IR_VOID, ir_func_op(ignore), &block, 1);
    ir_ret(f, b, IR_VOID, none);
}

/* The C function name of m with one parameter of type param, or none for
   IR_VOID. The program may declare the function itself, and that declaration
   then serves with its result, since an object holds one per symbol. */
static const struct ir_function *c_function(struct ir_module *m,
                                            const char *name,
                                            enum ir_type result,
                                            enum ir_type param)
{
    struct ir_function *f;
    size_t i;

    for (i = 0; i < m->function_count; i++) {
        f = m->functions[i];
        if (f->is_extern && f->module == NULL && strcmp(f->name, name) == 0) {
            return f;
        }
    }
    f = ir_extern_add(m, name, result, false);
    if (param != IR_VOID) {
        ir_param_add(f, param, IR_NO_AGG);
    }
    return f;
}

/* The two functions of the leak check at exit, MEMCHECK_START and
   MEMCHECK_END, which the DESIGN of memcheck.h explains. */
static void declare_end(struct ir_module *m, const char *module)
{
    const struct ir_function *leaks = c_function(m, MEMCHECK_LEAKS, IR_I32,
                                                 IR_VOID);
    const struct ir_function *leave = c_function(m, "exit", IR_VOID, IR_I32);
    const struct ir_function *at_exit = c_function(m, "atexit", IR_I32,
                                                   IR_PTR);
    const struct ir_operand status = ir_int_op(IR_I32, 1);
    const struct ir_operand none = {IR_NONE, IR_VOID, {0}};
    struct ir_function *end = ir_function_add(m, module, MEMCHECK_END, IR_VOID,
                                              IR_NO_AGG);
    struct ir_function *start = ir_function_add(m, module, MEMCHECK_START,
                                                IR_VOID, IR_NO_AGG);
    struct ir_block *b = ir_block_add(end);
    struct ir_block *lost = ir_block_add(end);
    struct ir_block *clean = ir_block_add(end);
    struct ir_operand at;

    at = ir_temp_op(end, ir_call(end, b, IR_I32, ir_func_op(leaks), NULL, 0));
    ir_branch(end, b, at, lost, clean);
    ir_call(end, lost, leave->result, ir_func_op(leave), &status, 1);
    ir_unreachable(end, lost);
    ir_ret(end, clean, IR_VOID, none);

    start->at_load = true;
    b = ir_block_add(start);
    at = ir_temp_op(start, ir_addr(start, b, ir_func_op(end)));
    ir_call(start, b, at_exit->result, ir_func_op(at_exit), &at, 1);
    ir_ret(start, b, IR_VOID, none);
}

void memcheck_declare(struct ir_module *m, const char *module, bool links,
                      enum target t)
{
    static const char *const names[2] = {MEMCHECK_LOAD, MEMCHECK_STORE};
    uint32_t index[2];
    size_t i;

    for (i = 0; i < 2; i++) {
        struct ir_function *f = ir_extern_add(m, names[i], IR_VOID, false);
        ir_param_add(f, IR_PTR, IR_NO_AGG);
        ir_param_add(f, IR_I64, IR_NO_AGG);
        index[i] = f->index;
    }
    m->memory_checks = true;
    m->memcheck_load = index[0];
    m->memcheck_store = index[1];
    /* DESIGN: the leak check of AddressSanitizer is off by default on
       macOS, and a report there ends the program with SIGABRT. The
       program turns the one on and the other off through the hook that
       the runtime reads its options from. The hook is a function of the module that
       links, so a program defines it once. Windows gets neither the hook
       nor the marking, since its runtime has no leak check. */
    if (links && memcheck_leaks(t)) {
        declare_kept(m, module);
        declare_end(m, module);
        static const char options[] = MEMCHECK_OPTIONS;
        struct ir_global *g =
            ir_global_add(m, module, "memory_check_options",
                          (const uint8_t *)options, sizeof options, 1);
        struct ir_function *f = ir_function_add(m, module,
                                                MEMCHECK_OPTIONS_HOOK, IR_PTR,
                                                IR_NO_AGG);
        f->exported = true;
        f->by_name = true;
        struct ir_block *b = ir_block_add(f);
        ir_ret(f, b, IR_PTR, ir_temp_op(f, ir_addr(f, b, ir_global_op(g))));
    }
}

/* Whether each temporary of f holds an address in its frame or in a
   global. Each write of such a temporary is a slot, the address of a
   global, a copy of such an address or an offset from one.
   An access there needs no check. Neither the frame of a function nor a
   global carries poisoned bytes. */
static bool *frame_addresses(const struct ir_function *f)
{
    bool *frame = alloc_zeroed(f->temp_count + 1, sizeof *frame);
    bool changed = true;
    size_t b;
    size_t i;

    for (b = 0; b < f->block_count; b++) {
        for (i = 0; i < f->blocks[b]->count; i++) {
            const struct ir_inst *inst = &f->blocks[b]->insts[i];
            if (inst->result != IR_NO_RESULT) {
                frame[inst->result] = true;
            }
        }
    }
    while (changed) {
        changed = false;
        for (b = 0; b < f->block_count; b++) {
            for (i = 0; i < f->blocks[b]->count; i++) {
                const struct ir_inst *inst = &f->blocks[b]->insts[i];
                bool from_frame =
                    inst->op == IR_SLOT ||
                    (inst->op == IR_ADDR && inst->a.kind == IR_GLOBAL) ||
                    ((inst->op == IR_COPY || inst->op == IR_PTRADD) &&
                     inst->a.kind == IR_TEMP && frame[inst->a.as.temp]);
                if (inst->result != IR_NO_RESULT && frame[inst->result] &&
                    !from_frame) {
                    frame[inst->result] = false;
                    changed = true;
                }
            }
        }
    }
    return frame;
}

/* The checks of one function: where they go and what they know. */
struct checker {
    const struct ir_module *m;
    struct layouts *layouts;
    const bool *frame;
    struct ir_inst *out;
    size_t count;
};

/* Append the check of size bytes at address before an access on line. An
   address in the frame or of a global needs none. */
static void check(struct checker *c, bool store, struct ir_operand address,
                  uint64_t size, uint32_t line)
{
    struct ir_inst *inst;

    if (size == 0 || address.kind == IR_GLOBAL ||
        (address.kind == IR_TEMP && c->frame[address.as.temp])) {
        return;
    }
    inst = &c->out[c->count++];
    memset(inst, 0, sizeof *inst);
    inst->op = IR_CALL;
    inst->type = IR_VOID;
    inst->result = IR_NO_RESULT;
    /* DESIGN: a check takes the line of the access it guards, so the
       frame of a report names the line of the statement. */
    inst->line = line;
    inst->a.kind = IR_FUNC;
    inst->a.type = IR_PTR;
    inst->a.as.index = store ? c->m->memcheck_store : c->m->memcheck_load;
    inst->arg_count = 2;
    inst->args = alloc_zeroed(2, sizeof *inst->args);
    inst->args[0] = address;
    inst->args[1] = ir_int_op(IR_I64, size);
}

/* DESIGN: a bitfield is checked as the load or the store of its unit,
   by the entries on --memory-checks under "Generics and collections" in
   docs/decisions.md. The IR names the aggregate, and the unit starts
   unit_offset bytes into it, so the check covers the bytes from the start
   of the aggregate to the end of the unit. Every one of them belongs to
   the aggregate, and the unit is among them. T141 of
   docs/audit/tests-findings.md. */
static uint64_t bit_unit_end(struct checker *c, const struct ir_inst *inst)
{
    const struct layout_bits *where =
        &layout_agg(c->layouts, inst->of.agg)->bits[inst->field];

    return where->unit_offset +
           layout_size(c->layouts, ir_scalar(where->unit_type));
}

/* The checks of inst, a load or a store, of a bitfield as well, or a
   copy. */
static void check_inst(struct checker *c, const struct ir_inst *inst)
{
    uint32_t line = inst->line;

    switch (inst->op) {
    case IR_LOAD:
        check(c, false, inst->a,
              layout_size(c->layouts, ir_scalar(inst->type)), line);
        break;
    case IR_STORE:
        check(c, true, inst->b,
              layout_size(c->layouts, ir_scalar(inst->type)), line);
        break;
    case IR_BITLOAD:
        check(c, false, inst->a, bit_unit_end(c, inst), line);
        break;
    case IR_BITSTORE:
        check(c, true, inst->b, bit_unit_end(c, inst), line);
        break;
    case IR_MEMCOPY:
        check(c, false, inst->b, layout_size(c->layouts, inst->of), line);
        check(c, true, inst->a, layout_size(c->layouts, inst->of), line);
        break;
    default:
        break;
    }
}

void memcheck_function(const struct ir_module *m, struct ir_function *f,
                       struct layouts *l)
{
    bool *frame = frame_addresses(f);
    struct checker c;
    size_t b;
    size_t i;

    c.m = m;
    c.layouts = l;
    c.frame = frame;
    for (b = 0; b < f->block_count; b++) {
        struct ir_block *block = f->blocks[b];
        /* An instruction takes two checks at most, a memcopy. */
        size_t capacity = alloc_sum(alloc_product(block->count, 3), 1);
        c.out = alloc_zeroed(capacity, sizeof *c.out);
        c.count = 0;
        for (i = 0; i < block->count; i++) {
            check_inst(&c, &block->insts[i]);
            c.out[c.count++] = block->insts[i];
        }
        free(block->insts);
        block->insts = c.out;
        block->count = c.count;
        block->capacity = capacity;
    }
    free(frame);
}
