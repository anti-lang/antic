/* The checks of AddressSanitizer that --memory-checks puts before every
   load, store and copy, their declarations and their insertion. */

#include "memcheck.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "rt_abi.h"

bool memcheck_available(enum target t)
{
    return t != TARGET_WINDOWS_ARM64;
}

bool memcheck_leaks(enum target t)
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

/* The function that replaces the one of the runtime which looks for lost
   blocks. It gives what the leak check gives, 1 after a report. */
static void declare_found(struct ir_module *m, const char *module)
{
    struct ir_function *leaks = ir_extern_add(m, MEMCHECK_LEAKS, IR_I32,
                                              false);
    struct ir_function *f = ir_function_add(m, module, MEMCHECK_FOUND, IR_I32,
                                            IR_NO_AGG);
    struct ir_block *b = ir_block_add(f);

    f->exported = true;
    ir_ret(f, b, IR_I32,
           ir_temp_op(f, ir_call(f, b, IR_I32, ir_func_op(leaks), NULL, 0)));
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
    {
        struct ir_function *f = ir_extern_add(m, MEMCHECK_FREE, IR_PTR, false);
        ir_param_add(f, IR_PTR, IR_NO_AGG);
        m->memcheck_free = f->index;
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
        declare_found(m, module);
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

/* The function that names the parameters and the result of the call inst: the
   callee, or the signature of a call through a pointer. */
static const struct ir_function *signature_of(const struct ir_module *m,
                                              const struct ir_inst *inst)
{
    const struct ir_operand *named =
        inst->b.kind == IR_FUNC ? &inst->b : &inst->a;

    return named->kind == IR_FUNC ? m->functions[named->as.index] : NULL;
}

/* Whether each temporary of f holds an address in its frame or in a
   global. Each write of such a temporary is a slot, the address of a
   global, an aggregate that a call gives, a copy of such an address or an
   offset from one.
   An access there needs no check. Neither the frame of a function nor a
   global carries poisoned bytes.

   DESIGN: an aggregate parameter and the aggregate result of a call count as
   the frame, since llvm_emit_call.c gives each an address that no `free`
   reaches while f runs. A result lies in a slot of the caller on every
   target, whether it comes in registers or through the hidden pointer, which
   is then the address of that slot. A parameter in registers is rebuilt in a
   slot of f. One in memory, ABI_BYVAL or ABI_INDIRECT, is a copy that the
   caller makes for the call: argument() makes it in a slot, and the three
   conventions ask it of a caller in C as well. The hidden pointer of f itself
   is no temporary of the IR. A pointer parameter holds an address of the
   caller, also where f gives it one of its own frame later. T1721 of
   docs/audit/tests-findings.md. */
static bool *frame_addresses(const struct ir_module *m,
                             const struct ir_function *f)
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
    for (i = 0; i < f->param_count; i++) {
        frame[f->params[i].temp] = f->params[i].type == IR_AGG;
    }
    while (changed) {
        changed = false;
        for (b = 0; b < f->block_count; b++) {
            for (i = 0; i < f->blocks[b]->count; i++) {
                const struct ir_inst *inst = &f->blocks[b]->insts[i];
                const struct ir_function *called =
                    inst->op == IR_CALL ? signature_of(m, inst) : NULL;
                bool from_frame =
                    inst->op == IR_SLOT ||
                    (called != NULL && called->result == IR_AGG) ||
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

/* Append a call of the check function, which takes count arguments, on
   line. The caller fills the arguments. */
static struct ir_inst *check_call(struct checker *c, uint32_t function,
                                  size_t count, uint32_t line)
{
    struct ir_inst *inst = &c->out[c->count++];

    memset(inst, 0, sizeof *inst);
    inst->op = IR_CALL;
    inst->type = IR_VOID;
    inst->result = IR_NO_RESULT;
    /* DESIGN: a check takes the line of the access it guards, so the
       frame of a report names the line of the statement. */
    inst->line = line;
    inst->a.kind = IR_FUNC;
    inst->a.type = IR_PTR;
    inst->a.as.index = function;
    inst->arg_count = count;
    inst->args = alloc_zeroed(count, sizeof *inst->args);
    return inst;
}

/* Append the check of size bytes, an i64, at address before an access on
   line. An address in the frame or of a global needs none. */
static void check_bytes(struct checker *c, bool store,
                        struct ir_operand address, struct ir_operand size,
                        uint32_t line)
{
    struct ir_inst *inst;

    if (address.kind == IR_GLOBAL ||
        (address.kind == IR_TEMP && c->frame[address.as.temp])) {
        return;
    }
    inst = check_call(c, store ? c->m->memcheck_store : c->m->memcheck_load, 2,
                      line);
    inst->args[0] = address;
    inst->args[1] = size;
}

static void check(struct checker *c, bool store, struct ir_operand address,
                  uint64_t size, uint32_t line)
{
    if (size > 0) {
        check_bytes(c, store, address, ir_int_op(IR_I64, size), line);
    }
}

/* DESIGN: an atomic operation is a call of the runtime with the address and
   the width first, which the back end writes as an instruction, see
   atomic_call of llvm_emit_call.c. Neither that nor the C of the runtime
   carries a check, so it stands before the call. T1068 of
   docs/audit/tests-findings.md. */
static void check_atomic(struct checker *c, const struct ir_inst *inst)
{
    static const enum rt_function operations[] = {
        RT_FN_ATOMIC_LOAD, RT_FN_ATOMIC_STORE, RT_FN_ATOMIC_SWAP,
        RT_FN_ATOMIC_ADD, RT_FN_ATOMIC_SUB, RT_FN_ATOMIC_COMPARE_SWAP};
    const struct ir_function *callee =
        inst->a.kind == IR_FUNC ? c->m->functions[inst->a.as.index] : NULL;
    size_t i;

    if (callee == NULL || !callee->is_extern || callee->module != NULL ||
        inst->arg_count < 2) {
        return;
    }
    for (i = 0; i < sizeof operations / sizeof operations[0]; i++) {
        if (strcmp(callee->name, rt_name(operations[i])) == 0) {
            check_bytes(c, operations[i] != RT_FN_ATOMIC_LOAD, inst->args[0],
                        inst->args[1], inst->line);
        }
    }
}

/* Whether inst frees memory by its address: a call of the `free` of C or of
   the function of the runtime that frees a text. */
static bool calls_free(const struct ir_module *m, const struct ir_inst *inst)
{
    const struct ir_function *f;

    if (inst->op != IR_CALL || inst->a.kind != IR_FUNC ||
        inst->arg_count != 1) {
        return false;
    }
    f = m->functions[inst->a.as.index];
    return f->is_extern && f->module == NULL &&
           (strcmp(f->name, "free") == 0 ||
            strcmp(f->name, rt_name(RT_FN_DELETE_TEXT)) == 0);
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

/* DESIGN: a call and a `ret` name an aggregate by its address, and
   llvm_emit_call.c copies it from there into registers or into memory of the
   call. The IR holds no load of that copy, so its check stands before the
   call or the `ret`. T1720 of docs/audit/tests-findings.md. */
static void check_aggregate(struct checker *c, struct ir_operand address,
                            uint32_t agg, uint32_t line)
{
    struct ir_vtype type = {0};

    type.type = IR_AGG;
    type.agg = agg;
    check(c, false, address, layout_size(c->layouts, type), line);
}

static void check_arguments(struct checker *c, const struct ir_inst *inst)
{
    const struct ir_function *f = signature_of(c->m, inst);
    size_t i;

    for (i = 0; f != NULL && i < f->param_count && i < inst->arg_count; i++) {
        if (f->params[i].type == IR_AGG) {
            check_aggregate(c, inst->args[i], f->params[i].agg, inst->line);
        }
    }
}

/* The checks of inst, a load or a store, of a bitfield as well, a copy, an
   atomic operation, a call of `free` or an aggregate that a call or a `ret`
   of f copies. */
static void check_inst(struct checker *c, const struct ir_function *f,
                       const struct ir_inst *inst)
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
    case IR_CALL:
        if (calls_free(c->m, inst)) {
            struct ir_inst *asks =
                check_call(c, c->m->memcheck_free, 1, line);
            asks->type = IR_PTR;
            asks->args[0] = inst->args[0];
        }
        check_atomic(c, inst);
        check_arguments(c, inst);
        break;
    case IR_RET:
        if (f->result == IR_AGG) {
            check_aggregate(c, inst->a, f->result_agg, line);
        }
        break;
    default:
        break;
    }
}

void memcheck_function(const struct ir_module *m, struct ir_function *f,
                       struct layouts *l)
{
    bool *frame = frame_addresses(m, f);
    struct checker c;
    size_t b;
    size_t i;

    c.m = m;
    c.layouts = l;
    c.frame = frame;
    for (b = 0; b < f->block_count; b++) {
        struct ir_block *block = f->blocks[b];
        /* An instruction takes two checks at most, a memcopy, and a call one
           more for each argument. */
        size_t capacity = alloc_sum(alloc_product(block->count, 3), 1);
        for (i = 0; i < block->count; i++) {
            capacity = alloc_sum(capacity, block->insts[i].arg_count);
        }
        c.out = alloc_zeroed(capacity, sizeof *c.out);
        c.count = 0;
        for (i = 0; i < block->count; i++) {
            check_inst(&c, f, &block->insts[i]);
            c.out[c.count++] = block->insts[i];
        }
        free(block->insts);
        block->insts = c.out;
        block->count = c.count;
        block->capacity = capacity;
    }
    free(frame);
}
