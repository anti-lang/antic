/* The text form of a module of the IR, which --dump-ir, --dump-opt and the
   tests read. */

#include "ir.h"

#include <inttypes.h>
#include <string.h>

#include "arith.h"

const char *ir_type_name(enum ir_type type)
{
    static const char *const names[] = {
        [IR_VOID] = "void", [IR_I8] = "i8", [IR_I16] = "i16",
        [IR_I32] = "i32", [IR_I64] = "i64", [IR_F32] = "f32",
        [IR_F64] = "f64", [IR_PTR] = "ptr", [IR_AGG] = "agg",
        [IR_CLONG] = "clong", [IR_CWCHAR] = "cwchar",
    };
    return names[type];
}

/* What an operation gives. A call gives a result unless its type is
   IR_VOID. */
enum gives {
    GIVES_UNSTATED,
    GIVES_RESULT,
    GIVES_NOTHING,
    GIVES_BY_TYPE
};

/* DESIGN: a pass reads the temporary of an instruction whose operation
   gives one with no test, so an instruction without it reads past a table.
   Each operation says here what it gives. One without a row is
   GIVES_UNSTATED, and no instruction of it stands. */
bool ir_result_stands(const struct ir_inst *inst)
{
    static const enum gives table[] = {
        [IR_ADD] = GIVES_RESULT, [IR_SUB] = GIVES_RESULT,
        [IR_MUL] = GIVES_RESULT, [IR_SDIV] = GIVES_RESULT,
        [IR_UDIV] = GIVES_RESULT, [IR_SREM] = GIVES_RESULT,
        [IR_UREM] = GIVES_RESULT, [IR_AND] = GIVES_RESULT,
        [IR_OR] = GIVES_RESULT, [IR_XOR] = GIVES_RESULT,
        [IR_SHL] = GIVES_RESULT, [IR_SHR_S] = GIVES_RESULT,
        [IR_SHR_U] = GIVES_RESULT, [IR_FADD] = GIVES_RESULT,
        [IR_FSUB] = GIVES_RESULT, [IR_FMUL] = GIVES_RESULT,
        [IR_FDIV] = GIVES_RESULT, [IR_NEG] = GIVES_RESULT,
        [IR_NOT] = GIVES_RESULT, [IR_FNEG] = GIVES_RESULT,
        [IR_COPY] = GIVES_RESULT, [IR_EQ] = GIVES_RESULT,
        [IR_NE] = GIVES_RESULT, [IR_SLT] = GIVES_RESULT,
        [IR_SLE] = GIVES_RESULT, [IR_SGT] = GIVES_RESULT,
        [IR_SGE] = GIVES_RESULT, [IR_ULT] = GIVES_RESULT,
        [IR_ULE] = GIVES_RESULT, [IR_UGT] = GIVES_RESULT,
        [IR_UGE] = GIVES_RESULT, [IR_FEQ] = GIVES_RESULT,
        [IR_FNE] = GIVES_RESULT, [IR_FLT] = GIVES_RESULT,
        [IR_FLE] = GIVES_RESULT, [IR_FGT] = GIVES_RESULT,
        [IR_FGE] = GIVES_RESULT, [IR_ADD_OV] = GIVES_RESULT,
        [IR_SUB_OV] = GIVES_RESULT, [IR_MUL_OV] = GIVES_RESULT,
        [IR_TRUNC] = GIVES_RESULT, [IR_SEXT] = GIVES_RESULT,
        [IR_ZEXT] = GIVES_RESULT, [IR_SITOF] = GIVES_RESULT,
        [IR_UITOF] = GIVES_RESULT, [IR_FTOSI] = GIVES_RESULT,
        [IR_FTOUI] = GIVES_RESULT, [IR_FEXT] = GIVES_RESULT,
        [IR_FTRUNC] = GIVES_RESULT, [IR_SLOT] = GIVES_RESULT,
        [IR_LOAD] = GIVES_RESULT, [IR_STORE] = GIVES_NOTHING,
        [IR_PTRADD] = GIVES_RESULT, [IR_MEMCOPY] = GIVES_NOTHING,
        [IR_ADDR] = GIVES_RESULT, [IR_BITLOAD] = GIVES_RESULT,
        [IR_BITSTORE] = GIVES_NOTHING, [IR_LIFE_START] = GIVES_NOTHING,
        [IR_LIFE_END] = GIVES_NOTHING, [IR_CALL] = GIVES_BY_TYPE,
        [IR_JUMP] = GIVES_NOTHING, [IR_BRANCH] = GIVES_NOTHING,
        [IR_BRANCH_OV] = GIVES_NOTHING, [IR_RET] = GIVES_NOTHING,
        [IR_UNREACHABLE] = GIVES_NOTHING
    };
    bool writes = inst->result != IR_NO_RESULT;

    if ((size_t)inst->op >= sizeof table / sizeof table[0]) {
        return false;
    }
    switch (table[inst->op]) {
    case GIVES_RESULT:
        return writes;
    case GIVES_NOTHING:
        return !writes;
    case GIVES_BY_TYPE:
        return writes == (inst->type != IR_VOID);
    case GIVES_UNSTATED:
        return false;
    }
    return false;
}

const char *ir_op_name(enum ir_op op)
{
    static const char *const names[] = {
        [IR_ADD] = "add", [IR_SUB] = "sub", [IR_MUL] = "mul",
        [IR_SDIV] = "sdiv", [IR_UDIV] = "udiv", [IR_SREM] = "srem",
        [IR_UREM] = "urem", [IR_AND] = "and", [IR_OR] = "or",
        [IR_XOR] = "xor", [IR_SHL] = "shl", [IR_SHR_S] = "sshr",
        [IR_SHR_U] = "ushr", [IR_FADD] = "fadd", [IR_FSUB] = "fsub",
        [IR_FMUL] = "fmul", [IR_FDIV] = "fdiv", [IR_NEG] = "neg",
        [IR_NOT] = "not", [IR_FNEG] = "fneg", [IR_COPY] = "copy",
        [IR_EQ] = "eq", [IR_NE] = "ne", [IR_SLT] = "slt", [IR_SLE] = "sle",
        [IR_SGT] = "sgt", [IR_SGE] = "sge", [IR_ULT] = "ult",
        [IR_ULE] = "ule", [IR_UGT] = "ugt", [IR_UGE] = "uge",
        [IR_FEQ] = "feq", [IR_FNE] = "fne", [IR_FLT] = "flt",
        [IR_FLE] = "fle", [IR_FGT] = "fgt", [IR_FGE] = "fge",
        [IR_ADD_OV] = "addov", [IR_SUB_OV] = "subov",
        [IR_MUL_OV] = "mulov",
        [IR_TRUNC] = "trunc", [IR_SEXT] = "sext", [IR_ZEXT] = "zext",
        [IR_SITOF] = "sitof", [IR_UITOF] = "uitof", [IR_FTOSI] = "ftosi",
        [IR_FTOUI] = "ftoui", [IR_FEXT] = "fext", [IR_FTRUNC] = "ftrunc",
        [IR_SLOT] = "slot", [IR_LOAD] = "load", [IR_STORE] = "store",
        [IR_PTRADD] = "ptradd", [IR_MEMCOPY] = "memcopy", [IR_ADDR] = "addr",
        [IR_BITLOAD] = "bitload", [IR_BITSTORE] = "bitstore",
        [IR_LIFE_START] = "lifestart", [IR_LIFE_END] = "lifeend",
        [IR_CALL] = "call", [IR_JUMP] = "jump", [IR_BRANCH] = "branch",
        [IR_BRANCH_OV] = "branchov",
        [IR_RET] = "ret", [IR_UNREACHABLE] = "unreachable",
    };
    return names[op];
}

void ir_name_append(struct text *out, const char *module, const char *name)
{
    if (module != NULL) {
        text_appendf(out, "%s.", module);
    }
    text_append(out, name);
}

static void symbol(struct text *out, const char *module, const char *name)
{
    text_append(out, "@");
    ir_name_append(out, module, name);
}

/* Append the text form of a type in memory. */
static void ir_vtype_print(struct text *out, const struct ir_module *m,
                           struct ir_vtype v)
{
    if (v.type == IR_AGG) {
        text_append(out, m->aggs[v.agg]->name);
    } else {
        text_append(out, ir_type_name(v.type));
    }
}

static void integer(struct text *out, enum ir_type type, uint64_t value)
{
    if (type == IR_I64 || type == IR_PTR || type == IR_CLONG ||
        type == IR_CWCHAR) {
        text_appendf(out, "%" PRId64, arith_signed(value, 64));
    } else {
        text_appendf(out, "%" PRId64,
                     arith_signed(value, type == IR_I32   ? 32
                                         : type == IR_I16 ? 16
                                                          : 8));
    }
}

/* Append the text form of a symbolic value. */
static void ir_sym_print(struct text *out, const struct ir_module *m,
                         uint32_t sym)
{
    const struct ir_sym *s = &m->syms[sym];

    switch (s->kind) {
    case IR_SYM_INT:
        integer(out, s->type, s->value);
        break;
    case IR_SYM_SIZE_OF:
        text_append(out, "size_of ");
        ir_vtype_print(out, m, s->of);
        break;
    case IR_SYM_OFFSET_OF:
        text_appendf(out, "offset_of %s.%s", m->aggs[s->of.agg]->name,
                     m->aggs[s->of.agg]->fields[s->field].name);
        break;
    case IR_SYM_OP:
        text_appendf(out, "%s %s(", ir_op_name((enum ir_op)s->op),
                     ir_type_name(s->type));
        ir_sym_print(out, m, s->a);
        if (s->b != IR_NO_AGG) {
            text_append(out, ", ");
            ir_sym_print(out, m, s->b);
        }
        text_append(out, ")");
        break;
    }
}

/* A constant of a global: its type, then its value. An aggregate prints
   its items in the order of the fields, and a field of no value prints as
   a dash. */
static void constant(struct text *out, const struct ir_module *m,
                     const struct ir_const *c)
{
    size_t i;

    switch (c->kind) {
    case IR_CONST_NONE:
        text_append(out, "-");
        break;
    case IR_CONST_INT:
        text_appendf(out, "%s ", ir_type_name(c->scalar));
        integer(out, c->scalar, c->integer);
        break;
    case IR_CONST_FLOAT:
        text_appendf(out, "%s %.17g", ir_type_name(c->scalar), c->floating);
        break;
    case IR_CONST_SYM:
        ir_sym_print(out, m, c->sym);
        break;
    case IR_CONST_ADDR:
        symbol(out, m->globals[c->global]->module, m->globals[c->global]->name);
        break;
    case IR_CONST_FUNC:
        symbol(out, m->functions[c->global]->module,
               m->functions[c->global]->name);
        break;
    default: /* IR_CONST_AGG */
        ir_vtype_print(out, m, c->type);
        text_append(out, " {");
        for (i = 0; i < c->item_count; i++) {
            text_append(out, i == 0 ? " " : ", ");
            constant(out, m, &c->items[i]);
        }
        text_append(out, c->item_count == 0 ? "}" : " }");
        break;
    }
}

static void operand(struct text *out, const struct ir_module *m,
                    const struct ir_operand *o)
{
    switch (o->kind) {
    case IR_NONE:
        break;
    case IR_TEMP:
        text_appendf(out, "%%%" PRIu32, o->as.temp);
        break;
    case IR_INT:
        integer(out, o->type, o->as.integer);
        break;
    case IR_SYM:
        ir_sym_print(out, m, o->as.index);
        break;
    case IR_FLOAT:
        text_appendf(out, "%.17g", o->as.floating);
        break;
    case IR_GLOBAL:
        symbol(out, m->globals[o->as.index]->module,
               m->globals[o->as.index]->name);
        break;
    case IR_FUNC:
        symbol(out, m->functions[o->as.index]->module,
               m->functions[o->as.index]->name);
        break;
    case IR_BLOCK:
        text_appendf(out, "b%" PRIu32, o->as.index);
        break;
    }
}

static void param_type(struct text *out, const struct ir_module *m,
                       const struct ir_param *p)
{
    if (p->type == IR_AGG) {
        text_appendf(out, "agg %s", m->aggs[p->agg]->name);
    } else {
        text_append(out, ir_type_name(p->type));
    }
    if (p->ext != IR_EXT_NONE) {
        text_append(out, p->ext == IR_EXT_SIGN ? " signext" : " zeroext");
    }
    text_append(out, p->nonnull ? " nonnull" : "");
    if (p->deref_size != IR_NO_INDEX && p->deref_size < m->sym_count) {
        text_append(out, " deref(");
        ir_sym_print(out, m, p->deref_size);
        text_append(out, ")");
    }
}

/* The memory effects of a C function and its guarantees, after its
   result. A function of the class IR_EFFECTS_ANY shows none. */
static void effects(struct text *out, const struct ir_function *f)
{
    static const char *const classes[] = {
        [IR_EFFECTS_READS_ARGS] = "reads",
        [IR_EFFECTS_WRITES_ARGS] = "writes",
    };

    if (f->effects == IR_EFFECTS_ANY) {
        return;
    }
    text_appendf(out, " effects %s%s%s%s", classes[f->effects],
                 (f->guarantees & IR_WILLRETURN) != 0 ? " willreturn" : "",
                 (f->guarantees & IR_NOSYNC) != 0 ? " nosync" : "",
                 (f->guarantees & IR_NOFREE) != 0 ? " nofree" : "");
}

static void signature(struct text *out, const struct ir_module *m,
                      const struct ir_function *f)
{
    size_t i;

    text_append(out, f->exported ? "export " : "");
    text_append(out, f->worker ? "worker " : "");
    text_append(out, f->is_extern ? "extern fn " : "fn ");
    ir_name_append(out, f->module, f->name);
    text_append(out, "(");
    for (i = 0; i < f->param_count; i++) {
        if (i > 0) {
            text_append(out, ", ");
        }
        if (!f->is_extern) {
            text_appendf(out, "%%%" PRIu32 ": ", f->params[i].temp);
        }
        param_type(out, m, &f->params[i]);
    }
    if (f->variadic) {
        text_append(out, f->param_count > 0 ? ", ..." : "...");
    }
    text_append(out, ")");
    if (f->never_returns) {
        text_append(out, " -> never");
    } else if (f->result == IR_AGG) {
        text_appendf(out, " -> agg %s", m->aggs[f->result_agg]->name);
    } else if (f->result != IR_VOID) {
        text_appendf(out, " -> %s", ir_type_name(f->result));
    }
    if (f->result_ext != IR_EXT_NONE) {
        text_append(out, f->result_ext == IR_EXT_SIGN ? " signext"
                                                      : " zeroext");
    }
    if (f->result_range) {
        text_append(out, " range ");
        integer(out, f->result, f->result_low);
        text_append(out, ", ");
        integer(out, f->result, f->result_high);
    }
    text_append(out, f->allocates ? " allocates" : "");
    effects(out, f);
}

static void instruction(struct text *out, const struct ir_module *m,
                        const struct ir_inst *inst)
{
    size_t i;

    text_append(out, "    ");
    if (inst->result != IR_NO_RESULT) {
        text_appendf(out, "%%%" PRIu32 " = ", inst->result);
    }
    text_append(out, ir_op_name(inst->op));
    /* The wrap facts in the order the LLVM text writes them. */
    if (inst->op == IR_ADD || inst->op == IR_SUB || inst->op == IR_MUL ||
        inst->op == IR_ADD_OV || inst->op == IR_SUB_OV ||
        inst->op == IR_MUL_OV) {
        text_append(out, (inst->field & IR_NUW) != 0 ? " nuw" : "");
        text_append(out, (inst->field & IR_NSW) != 0 ? " nsw" : "");
    }
    switch (inst->op) {
    case IR_SLOT:
        text_append(out, " ");
        ir_vtype_print(out, m, inst->of);
        break;
    case IR_PTRADD:
    case IR_BRANCH:
    case IR_BRANCH_OV:
        if (inst->op == IR_PTRADD && inst->field == IR_INBOUNDS) {
            text_append(out, " inbounds");
        }
        text_append(out, " ");
        operand(out, m, &inst->a);
        text_append(out, ", ");
        operand(out, m, &inst->b);
        if (inst->op == IR_BRANCH || inst->op == IR_BRANCH_OV) {
            text_append(out, ", ");
            operand(out, m, &inst->c);
        }
        break;
    case IR_MEMCOPY:
        text_append(out, " ");
        operand(out, m, &inst->a);
        text_append(out, ", ");
        operand(out, m, &inst->b);
        text_append(out, ", ");
        ir_vtype_print(out, m, inst->of);
        break;
    case IR_LOAD:
        text_appendf(out, " %s ", ir_type_name(inst->type));
        operand(out, m, &inst->a);
        if (inst->b.kind == IR_INT) {
            text_append(out, " range ");
            operand(out, m, &inst->b);
            text_append(out, ", ");
            operand(out, m, &inst->c);
        }
        break;
    case IR_ADDR:
    case IR_JUMP:
    case IR_LIFE_START:
    case IR_LIFE_END:
        text_append(out, " ");
        operand(out, m, &inst->a);
        break;
    case IR_BITLOAD:
    case IR_BITSTORE:
        text_appendf(out, " %s ", ir_type_name(inst->type));
        operand(out, m, &inst->a);
        if (inst->op == IR_BITSTORE) {
            text_append(out, ", ");
            operand(out, m, &inst->b);
        }
        text_appendf(out, ", %s.%s", m->aggs[inst->of.agg]->name,
                     m->aggs[inst->of.agg]->fields[inst->field].name);
        break;
    case IR_CALL:
        text_appendf(out, " %s ", ir_type_name(inst->type));
        operand(out, m, &inst->a);
        if (inst->b.kind == IR_FUNC) {
            text_append(out, " via ");
            operand(out, m, &inst->b);
        }
        text_append(out, "(");
        for (i = 0; i < inst->arg_count; i++) {
            if (i > 0) {
                text_append(out, ", ");
            }
            operand(out, m, &inst->args[i]);
        }
        text_append(out, ")");
        if (inst->c.kind == IR_GLOBAL) {
            text_append(out, " table ");
            operand(out, m, &inst->c);
            text_appendf(out, " %" PRIu32, inst->field);
        }
        break;
    case IR_UNREACHABLE:
        break;
    case IR_RET:
        if (inst->type != IR_VOID) {
            text_appendf(out, " %s ", ir_type_name(inst->type));
            operand(out, m, &inst->a);
        }
        break;
    default:
        text_appendf(out, " %s ", ir_type_name(inst->type));
        operand(out, m, &inst->a);
        if (inst->b.kind != IR_NONE) {
            text_append(out, ", ");
            operand(out, m, &inst->b);
        }
        break;
    }
    /* What a load or a store reaches, after its operands, and the type it
       reads the memory as. */
    if ((inst->op == IR_LOAD || inst->op == IR_STORE) &&
        inst->field != IR_ACCESS_PLAIN) {
        text_append(out, inst->field == IR_ACCESS_TABLE ? " !table"
                                                         : " !entry");
    }
    if ((inst->op == IR_LOAD || inst->op == IR_STORE) &&
        inst->of.type != IR_VOID) {
        text_append(out, " !type ");
        if (inst->of.type == IR_AGG && inst->of.agg < m->agg_count &&
            inst->member < m->aggs[inst->of.agg]->field_count) {
            text_appendf(out, "%s.%s", m->aggs[inst->of.agg]->name,
                         m->aggs[inst->of.agg]->fields[inst->member].name);
        } else {
            ir_vtype_print(out, m, inst->of);
        }
    }
    text_append(out, "\n");
}

/* A struct or union prints as type name = struct { field: type }, with
   one field: type per field. An array prints as type name = array length
   of element. */
static void aggtype(struct text *out, const struct ir_module *m,
                    const struct ir_aggtype *t)
{
    size_t i;

    text_appendf(out, "type %s = ", t->name);
    if (t->kind == IR_AGG_ARRAY) {
        text_append(out, "array ");
        ir_sym_print(out, m, t->length);
        text_append(out, " of ");
        ir_vtype_print(out, m, t->fields[0].type);
        text_append(out, "\n");
        return;
    }
    text_appendf(out, "%s%s", t->packed ? "packed " : "",
                 t->kind == IR_AGG_UNION ? "union" : "struct");
    if (t->align != 0) {
        text_appendf(out, " align(%" PRIu64 ")", t->align);
    }
    text_append(out, " {");
    for (i = 0; i < t->field_count; i++) {
        const struct ir_field *f = &t->fields[i];
        text_appendf(out, "%s %s: ", i > 0 ? "," : "", f->name);
        ir_vtype_print(out, m, f->type);
        if (f->bits != 0) {
            text_appendf(out, " : %u %s", (unsigned)f->bits,
                         f->ext == IR_EXT_SIGN ? "signext" : "zeroext");
        } else if (strcmp(f->name, "_") == 0) {
            text_append(out, " : 0");
        }
    }
    text_append(out, " }\n");
}

static void global_ref(struct text *out, const struct ir_module *m,
                       const char *what, uint32_t g)
{
    if (g != IR_NO_INDEX) {
        text_appendf(out, " %s ", what);
        symbol(out, m->globals[g]->module, m->globals[g]->name);
    }
}

/* A class record prints as class, its flags, then each global it names
   and its interface tables. */
static void class_record(struct text *out, const struct ir_module *m,
                         const struct ir_class *c)
{
    text_append(out, "class ");
    ir_name_append(out, c->module, c->name);
    text_append(out, (c->flags & IR_CLASS_ABSTRACT) != 0 ? " abstract" : "");
    global_ref(out, m, "descriptor", c->descriptor);
    global_ref(out, m, "base", c->base);
    global_ref(out, m, "table", c->table);
    text_append(out, "\n");
}

void ir_print(struct text *out, const struct ir_module *m)
{
    size_t i;
    size_t j;
    size_t k;

    for (i = 0; i < m->agg_count; i++) {
        aggtype(out, m, m->aggs[i]);
    }
    for (i = 0; i < m->function_count; i++) {
        if (m->functions[i]->is_extern) {
            signature(out, m, m->functions[i]);
            text_append(out, "\n");
        }
    }
    for (i = 0; i < m->global_count; i++) {
        const struct ir_global *g = m->globals[i];
        text_append(out, "global ");
        ir_name_append(out, g->module, g->name);
        if (g->value != NULL) {
            text_append(out, " ");
            constant(out, m, g->value);
            text_append(out, "\n");
            continue;
        }
        text_appendf(out, " size %" PRIu64 " align %" PRIu64 " bytes",
                     g->size, g->align);
        for (j = 0; j < g->size; j++) {
            text_appendf(out, " %02x", g->bytes[j]);
        }
        for (j = 0; j < g->reloc_count; j++) {
            const struct ir_reloc *r = &g->relocs[j];
            text_appendf(out, " reloc %" PRIu64 " ", r->offset);
            /* A relocation with fn set holds a function index, as a
               table entry does. */
            if (r->fn) {
                symbol(out, m->functions[r->global]->module,
                       m->functions[r->global]->name);
            } else {
                symbol(out, m->globals[r->global]->module,
                       m->globals[r->global]->name);
            }
        }
        text_append(out, "\n");
    }
    for (i = 0; i < m->class_count; i++) {
        class_record(out, m, m->classes[i]);
    }
    for (i = 0; i < m->interface_table_count; i++) {
        text_append(out, "interface");
        global_ref(out, m, "of", m->interface_tables[i].interface);
        global_ref(out, m, "table", m->interface_tables[i].table);
        text_append(out, "\n");
    }
    for (i = 0; i < m->function_count; i++) {
        const struct ir_function *f = m->functions[i];
        if (f->is_extern) {
            continue;
        }
        signature(out, m, f);
        text_append(out, " {\n");
        for (j = 0; j < f->block_count; j++) {
            text_appendf(out, "b%zu:\n", j);
            for (k = 0; k < f->blocks[j]->count; k++) {
                instruction(out, m, &f->blocks[j]->insts[k]);
            }
        }
        text_append(out, "}\n");
    }
}
