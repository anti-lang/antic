/* The reader of the IR of a library file: the aggregate and symbolic
   tables, the constants, the signatures and bodies of the functions, the
   globals with their addresses and the class records, each moved to the
   indices of the program. A copy of a generic the program has already is
   merged with it. */

#include "alloc.h"
#include "antl_io.h"

#include <stdlib.h>
#include <string.h>

enum { MAP_NONE, MAP_BUSY, MAP_DONE };

/* The larger of two heights. */
static uint32_t nest_max(uint32_t height, uint32_t h)
{
    return h > height ? h : height;
}

static bool valid_type(uint8_t type)
{
    return type <= IR_CWCHAR;
}

/* Where each function, global, aggregate and symbolic value of the file
   went in the program. */
struct ir_maps {
    uint32_t *files;                /* the program's index of each file */
    uint32_t file_count;
    uint32_t *functions;
    uint32_t function_count;
    uint32_t *globals;
    uint32_t global_count;
    struct ir_aggtype *aggs;        /* as read, with indices of the file */
    uint32_t *agg_map;
    uint8_t *agg_state;
    uint32_t *agg_height;           /* how deep each aggregate nests */
    uint32_t agg_count;
    struct ir_sym *syms;            /* as read, with indices of the file */
    uint32_t *sym_map;
    uint8_t *sym_state;
    uint32_t *sym_height;           /* how deep each value nests */
    uint32_t sym_count;
};

static uint32_t map_sym_at(struct reader *r, struct ir_module *program,
                           struct ir_maps *maps, uint32_t sym, uint32_t depth);

/* The program's index of aggregate agg of the file. The types an
   aggregate is built from are added before it. depth counts the
   aggregates and values this call is mapped for. */
static uint32_t map_agg_at(struct reader *r, struct ir_module *program,
                           struct ir_maps *maps, uint32_t agg, uint32_t depth)
{
    struct ir_aggtype *t;
    uint32_t height = 0;
    size_t i;

    if (agg >= maps->agg_count || maps->agg_state[agg] == MAP_BUSY ||
        depth >= TYPES_NEST_MAX) {
        antl_damaged(r);
        return 0;
    }
    if (maps->agg_state[agg] == MAP_DONE) {
        return maps->agg_map[agg];
    }
    maps->agg_state[agg] = MAP_BUSY;
    t = &maps->aggs[agg];
    for (i = 0; i < t->field_count && !r->failed; i++) {
        if (t->fields[i].type.type == IR_AGG) {
            uint32_t of = t->fields[i].type.agg;
            t->fields[i].type.agg = map_agg_at(r, program, maps, of,
                                               depth + 1);
            if (!r->failed) {
                height = nest_max(height, maps->agg_height[of]);
            }
        }
    }
    if (r->failed) {
        return 0;
    }
    if (t->kind == IR_AGG_ARRAY) {
        uint32_t length = map_sym_at(r, program, maps, t->length, depth + 1);
        if (!r->failed) {
            height = nest_max(height, maps->sym_height[t->length]);
        }
        maps->agg_map[agg] = r->failed ? 0
                                       : ir_array_add(program, t->name,
                                                      t->fields[0].type,
                                                      length, t->length_text);
    } else {
        struct ir_aggtype key;
        memset(&key, 0, sizeof key);
        key.kind = t->kind;
        key.name = t->name;
        key.module = t->module;
        key.form = t->form;
        key.fields = t->fields;
        key.field_count = t->field_count;
        key.packed = t->packed;
        key.align = t->align;
        maps->agg_map[agg] = ir_agg_add(program, &key);
    }
    maps->agg_state[agg] = MAP_DONE;
    maps->agg_height[agg] = height + 1;
    if (height + 1 > TYPES_NEST_MAX) {
        antl_damaged(r);
    }
    return maps->agg_map[agg];
}

static uint32_t map_sym_at(struct reader *r, struct ir_module *program,
                           struct ir_maps *maps, uint32_t sym, uint32_t depth)
{
    struct ir_sym s;
    uint32_t height = 0;

    if (sym >= maps->sym_count || maps->sym_state[sym] == MAP_BUSY ||
        depth >= TYPES_NEST_MAX) {
        antl_damaged(r);
        return 0;
    }
    if (maps->sym_state[sym] == MAP_DONE) {
        return maps->sym_map[sym];
    }
    maps->sym_state[sym] = MAP_BUSY;
    s = maps->syms[sym];
    if (s.kind == IR_SYM_SIZE_OF || s.kind == IR_SYM_OFFSET_OF) {
        if (s.of.type == IR_AGG) {
            s.of.agg = map_agg_at(r, program, maps, s.of.agg, depth + 1);
            if (!r->failed) {
                height = maps->agg_height[maps->syms[sym].of.agg];
            }
        }
        if (!r->failed && s.kind == IR_SYM_OFFSET_OF &&
            (s.of.type != IR_AGG ||
             s.field >= program->aggs[s.of.agg]->field_count)) {
            antl_damaged(r);
        }
    } else if (s.kind == IR_SYM_OP) {
        s.a = map_sym_at(r, program, maps, s.a, depth + 1);
        if (!r->failed) {
            height = maps->sym_height[maps->syms[sym].a];
        }
        if (s.b != IR_NO_AGG) {
            s.b = map_sym_at(r, program, maps, s.b, depth + 1);
            if (!r->failed) {
                height = nest_max(height, maps->sym_height[maps->syms[sym].b]);
            }
        }
    }
    if (r->failed) {
        return 0;
    }
    switch (s.kind) {
    case IR_SYM_INT:
        maps->sym_map[sym] = ir_sym_int(program, s.type, s.value);
        break;
    case IR_SYM_SIZE_OF:
        maps->sym_map[sym] = ir_sym_size_of(program, s.of);
        break;
    case IR_SYM_OFFSET_OF:
        maps->sym_map[sym] = ir_sym_offset_of(program, s.of.agg, s.field);
        break;
    case IR_SYM_OP:
        maps->sym_map[sym] = ir_sym_op(program, (enum ir_op)s.op, s.type, s.a,
                                       s.b);
        break;
    }
    maps->sym_state[sym] = MAP_DONE;
    maps->sym_height[sym] = height + 1;
    if (height + 1 > TYPES_NEST_MAX) {
        antl_damaged(r);
    }
    return maps->sym_map[sym];
}

static uint32_t map_agg(struct reader *r, struct ir_module *program,
                        struct ir_maps *maps, uint32_t agg)
{
    return map_agg_at(r, program, maps, agg, 0);
}

static uint32_t map_sym(struct reader *r, struct ir_module *program,
                        struct ir_maps *maps, uint32_t sym)
{
    return map_sym_at(r, program, maps, sym, 0);
}

static struct ir_vtype read_vtype(struct reader *r, bool scalar_only)
{
    struct ir_vtype v;
    uint8_t type = antl_get_u8(r);

    v.agg = antl_get_u32(r);
    v.type = (enum ir_type)type;
    if (!r->failed && (!valid_type(type) || (scalar_only && type == IR_AGG) ||
                       ((type == IR_AGG) != (v.agg != IR_NO_AGG)))) {
        antl_damaged(r);
    }
    return v;
}

/* Whether the program holds everything that aggregate agg of the file
   is built from. */
static bool agg_ready(const struct ir_maps *maps, uint32_t agg)
{
    const struct ir_aggtype *t = &maps->aggs[agg];
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        uint32_t of = t->fields[i].type.agg;
        if (t->fields[i].type.type == IR_AGG &&
            (of >= maps->agg_count || maps->agg_state[of] != MAP_DONE)) {
            return false;
        }
    }
    return t->kind != IR_AGG_ARRAY ||
           (t->length < maps->sym_count &&
            maps->sym_state[t->length] == MAP_DONE);
}

/* Whether the program holds everything that symbolic value sym of the
   file is computed from. */
static bool sym_ready(const struct ir_maps *maps, uint32_t sym)
{
    const struct ir_sym *s = &maps->syms[sym];

    if ((s->kind == IR_SYM_SIZE_OF || s->kind == IR_SYM_OFFSET_OF) &&
        s->of.type == IR_AGG) {
        return s->of.agg < maps->agg_count &&
               maps->agg_state[s->of.agg] == MAP_DONE;
    }
    if (s->kind == IR_SYM_OP) {
        return s->a < maps->sym_count && maps->sym_state[s->a] == MAP_DONE &&
               (s->b == IR_NO_AGG ||
                (s->b < maps->sym_count && maps->sym_state[s->b] == MAP_DONE));
    }
    return true;
}

/* A bitfield of the IR has an integer type of a fixed width and no more
   bits than it. */
static bool ir_bitfield_fits(const struct ir_field *f)
{
    switch (f->type.type) {
    case IR_I8: return f->bits <= 8;
    case IR_I16: return f->bits <= 16;
    case IR_I32: return f->bits <= 32;
    case IR_I64: return f->bits <= 64;
    default: return false;
    }
}

/* The aggregate and symbolic tables of the file. They refer to each other
   by index, so both are read before either is added to the program. */
static void read_tables(struct reader *r, struct ir_module *program,
                        struct ir_maps *maps)
{
    uint32_t i;
    uint32_t j;
    uint32_t a = 0;

    maps->file_count = antl_get_count(r, 4);
    maps->files = antl_allocate(r, maps->file_count, sizeof *maps->files);
    for (i = 0; i < maps->file_count && !r->failed; i++) {
        const char *path = antl_get_cstr(r);
        if (!r->failed) {
            maps->files[i] = ir_file_add(program, path);
        }
    }
    maps->sym_count = antl_get_count(r, 27);
    maps->syms = antl_allocate(r, maps->sym_count, sizeof *maps->syms);
    maps->sym_map = antl_allocate(r, maps->sym_count, sizeof *maps->sym_map);
    maps->sym_state =
        antl_allocate(r, maps->sym_count, sizeof *maps->sym_state);
    maps->sym_height =
        antl_allocate(r, maps->sym_count, sizeof *maps->sym_height);
    for (i = 0; i < maps->sym_count && !r->failed; i++) {
        struct ir_sym *s = &maps->syms[i];
        uint8_t kind = antl_get_u8(r);
        uint8_t type = antl_get_u8(r);
        s->kind = (enum ir_sym_kind)kind;
        s->type = (enum ir_type)type;
        s->value = antl_get_u64(r);
        s->of = read_vtype(r, false);
        s->field = antl_get_u32(r);
        s->op = antl_get_u8(r);
        s->a = antl_get_u32(r);
        s->b = antl_get_u32(r);
        if (kind > IR_SYM_OP || type < IR_I8 ||
            (type > IR_I64 && type != IR_CLONG && type != IR_CWCHAR) ||
            s->op > IR_RET ||
            ((kind == IR_SYM_SIZE_OF || kind == IR_SYM_OFFSET_OF) &&
             s->of.type == IR_VOID)) {
            antl_damaged(r);
        }
    }
    maps->agg_count = antl_get_count(r, 26);
    maps->aggs = antl_allocate(r, maps->agg_count, sizeof *maps->aggs);
    maps->agg_map = antl_allocate(r, maps->agg_count, sizeof *maps->agg_map);
    maps->agg_state =
        antl_allocate(r, maps->agg_count, sizeof *maps->agg_state);
    maps->agg_height =
        antl_allocate(r, maps->agg_count, sizeof *maps->agg_height);
    for (i = 0; i < maps->agg_count && !r->failed; i++) {
        struct ir_aggtype *t = &maps->aggs[i];
        uint8_t kind = antl_get_u8(r);
        uint8_t form;
        uint8_t flags;
        t->kind = (enum ir_agg_kind)kind;
        t->name = antl_get_cstr(r);
        t->module = antl_get_cstr(r);
        if (t->module != NULL && t->module[0] == '\0') {
            t->module = NULL;
        }
        form = antl_get_u8(r);
        t->form = (enum ir_agg_form)form;
        if (form > IR_FORM_CLASS ||
            (form == IR_FORM_NONE) != (t->module == NULL) ||
            (kind == IR_AGG_ARRAY && form != IR_FORM_NONE) ||
            (form != IR_FORM_NONE &&
             (kind == IR_AGG_UNION) != (form == IR_FORM_UNION))) {
            antl_damaged(r);
        }
        flags = antl_get_u8(r);
        t->packed = (flags & 1) != 0;
        t->align = antl_get_u64(r);
        if (flags > 1 || !antl_align_fits(t->align)) {
            antl_damaged(r);
        }
        t->length = antl_get_u32(r);
        t->length_text = antl_get_cstr(r);
        t->field_count = antl_get_count(r, 9);
        t->fields = antl_allocate(r, t->field_count, sizeof *t->fields);
        for (j = 0; j < t->field_count && !r->failed; j++) {
            uint8_t ext;
            t->fields[j].name = antl_get_cstr(r);
            t->fields[j].type = read_vtype(r, false);
            t->fields[j].bits = antl_get_u8(r);
            ext = antl_get_u8(r);
            t->fields[j].ext = (enum ir_ext)ext;
            if (ext > IR_EXT_ZERO ||
                t->fields[j].type.type == IR_VOID ||
                (t->fields[j].bits != 0 && !ir_bitfield_fits(&t->fields[j]))) {
                antl_damaged(r);
            }
        }
        if (kind > IR_AGG_ARRAY || t->name[0] == '\0' ||
            t->field_count == 0 ||
            (kind == IR_AGG_ARRAY && t->field_count != 1)) {
            antl_damaged(r);
        }
    }
    /* DESIGN: the file keeps the aggregates and the symbolic values each
       in the order the program made them, and the two orders interleave.
       The reader keeps both orders. It makes the next aggregate when the
       program holds what it is built from, and the next value otherwise.
       The order they were made in is one such interleaving, so one of
       the two is always ready. A library read and written again then
       comes out byte for byte. A file that fits no interleaving is
       mapped on demand. */
    i = 0;
    while (!r->failed && (a < maps->agg_count || i < maps->sym_count)) {
        if (a < maps->agg_count &&
            (maps->agg_state[a] == MAP_DONE || agg_ready(maps, a))) {
            map_agg(r, program, maps, a++);
        } else if (i < maps->sym_count &&
                   (maps->sym_state[i] == MAP_DONE || sym_ready(maps, i))) {
            map_sym(r, program, maps, i++);
        } else if (a < maps->agg_count) {
            map_agg(r, program, maps, a++);
        } else {
            map_sym(r, program, maps, i++);
        }
    }
}

static uint32_t read_agg_ref(struct reader *r, struct ir_module *program,
                             struct ir_maps *maps, uint8_t type)
{
    uint32_t agg = antl_get_u32(r);

    if (r->failed || (type == IR_AGG) != (agg != IR_NO_AGG)) {
        antl_damaged(r);
        return IR_NO_AGG;
    }
    return type == IR_AGG ? map_agg(r, program, maps, agg) : IR_NO_AGG;
}

/* Read a constant tree, mapping its aggregate indices. A global index
   stays as written, because a constant may name a global that comes
   later. remap_const moves them. */
static struct ir_const *read_const(struct reader *r, struct ir_module *program,
                                   struct ir_maps *maps, int depth)
{
    struct ir_const *c;
    uint8_t kind;
    uint8_t scalar;
    uint64_t payload;
    uint64_t i;

    if (depth > TYPES_NEST_MAX) {
        antl_damaged(r);
        return NULL;
    }
    kind = antl_get_u8(r);
    scalar = antl_get_u8(r);
    payload = antl_get_u64(r);
    if (r->failed || kind > IR_CONST_AGG || !valid_type(scalar)) {
        antl_damaged(r);
        return NULL;
    }
    c = arena_alloc(r->arena, sizeof *c);
    c->kind = (enum ir_const_kind)kind;
    c->scalar = (enum ir_type)scalar;
    switch (c->kind) {
    case IR_CONST_INT:
        c->integer = payload;
        break;
    case IR_CONST_FLOAT:
        memcpy(&c->floating, &payload, sizeof payload);
        break;
    case IR_CONST_SYM:
        if (payload >= maps->sym_count) {
            antl_damaged(r);
            return NULL;
        }
        c->sym = map_sym(r, program, maps, (uint32_t)payload);
        break;
    /* The index is held to 32 bits before it is narrowed, and
       remap_const holds it to the count of its table. */
    case IR_CONST_ADDR:
    case IR_CONST_FUNC:
        if (payload > UINT32_MAX) {
            antl_damaged(r);
            return NULL;
        }
        c->global = (uint32_t)payload;
        break;
    case IR_CONST_AGG:
        c->type = read_vtype(r, false);
        if (r->failed || c->type.type != IR_AGG) {
            antl_damaged(r);
            return NULL;
        }
        c->type.agg = map_agg(r, program, maps, c->type.agg);
        /* An item costs at least its kind, its type and its payload, so
           a count past that many bytes cannot be honest. */
        if (payload > (uint64_t)(r->size - r->pos) / 10) {
            antl_damaged(r);
            return NULL;
        }
        c->item_count = (size_t)payload;
        c->items = arena_alloc(r->arena,
                               (payload == 0 ? 1 : payload) * sizeof *c->items);
        for (i = 0; i < payload && !r->failed; i++) {
            struct ir_const *item = read_const(r, program, maps, depth + 1);
            if (item == NULL) {
                return NULL;
            }
            c->items[i] = *item;
        }
        if (!r->failed && !antl_verify_const_type(program, c)) {
            antl_damaged(r);
        }
        break;
    default: /* IR_CONST_NONE */
        break;
    }
    if (!r->failed && !antl_verify_const(c)) {
        antl_damaged(r);
    }
    return r->failed ? NULL : c;
}

/* DESIGN: move the addresses inside a constant to the indices of the
   program. A table entry names a function, and the file lists the
   functions after the globals. The two kinds of address are therefore
   moved in two passes, and `functions` says which pass this is. */
static void remap_const(struct reader *r, struct ir_const *c,
                        const struct ir_maps *maps, bool functions)
{
    size_t i;

    if (c->kind == IR_CONST_ADDR && !functions) {
        if (c->global >= maps->global_count) {
            antl_damaged(r);
            return;
        }
        c->global = maps->globals[c->global];
    } else if (c->kind == IR_CONST_FUNC && functions) {
        if (c->global >= maps->function_count) {
            antl_damaged(r);
            return;
        }
        c->global = maps->functions[c->global];
    } else if (c->kind == IR_CONST_AGG) {
        for (i = 0; i < c->item_count; i++) {
            remap_const(r, &c->items[i], maps, functions);
        }
    }
}

/* Whether inst writes a temporary of its own type, or none where its
   operation gives nothing. A call that gives an aggregate writes a pointer
   to it, and no other result is one. */
static bool result_fits(const struct ir_inst *inst,
                        const struct ir_function *f)
{
    enum ir_type type = inst->type;

    if (!ir_result_stands(inst)) {
        return false;
    }
    if (inst->result == IR_NO_RESULT) {
        return true;
    }
    if (type == IR_AGG && inst->op == IR_CALL) {
        type = IR_PTR;
    }
    return inst->result < f->temp_count && f->temps[inst->result] == type;
}

/* Whether a call that gives an aggregate names a function that gives one:
   its callee in a, or for a call through a pointer its signature in b. The
   back end takes the layout of the result from that function. */
static bool aggregate_given(const struct ir_inst *inst,
                            const struct ir_module *program)
{
    const struct ir_operand *named =
        inst->b.kind == IR_FUNC ? &inst->b : &inst->a;

    return inst->type != IR_AGG || inst->op != IR_CALL ||
           (named->kind == IR_FUNC &&
            program->functions[named->as.index]->result == IR_AGG);
}

/* The targets of a jump and of a branch are blocks. read_operand has
   checked the index of each block. */
static bool targets_blocks(const struct ir_inst *inst)
{
    if (inst->op == IR_JUMP) {
        return inst->a.kind == IR_BLOCK;
    }
    if (inst->op == IR_BRANCH || inst->op == IR_BRANCH_OV) {
        return inst->b.kind == IR_BLOCK && inst->c.kind == IR_BLOCK;
    }
    return true;
}

static struct ir_operand read_operand(struct reader *r,
                                      const struct ir_function *f,
                                      const struct ir_maps *maps)
{
    struct ir_operand o = {IR_NONE, IR_VOID, {0}};
    uint8_t kind = antl_get_u8(r);
    uint8_t type = antl_get_u8(r);
    uint64_t payload = antl_get_u64(r);

    if (r->failed) {
        return o;
    }
    if (kind > IR_SYM || !valid_type(type)) {
        antl_damaged(r);
        return o;
    }
    o.kind = (enum ir_operand_kind)kind;
    o.type = (enum ir_type)type;
    switch (o.kind) {
    case IR_TEMP:
        if (payload >= f->temp_count || f->temps[payload] != o.type) {
            antl_damaged(r);
        } else {
            o.as.temp = (uint32_t)payload;
        }
        break;
    case IR_INT:
        o.as.integer = payload;
        break;
    case IR_FLOAT:
        memcpy(&o.as.floating, &payload, sizeof payload);
        break;
    case IR_GLOBAL:
        if (payload >= maps->global_count) {
            antl_damaged(r);
        } else {
            o.as.index = maps->globals[payload];
        }
        break;
    case IR_FUNC:
        if (payload >= maps->function_count) {
            antl_damaged(r);
        } else {
            o.as.index = maps->functions[payload];
        }
        break;
    case IR_BLOCK:
        if (payload >= f->block_count) {
            antl_damaged(r);
        } else {
            o.as.index = (uint32_t)payload;
        }
        break;
    case IR_SYM:
        if (payload >= maps->sym_count ||
            maps->syms[payload].type != o.type) {
            antl_damaged(r);
        } else {
            o.as.index = maps->sym_map[payload];
        }
        break;
    case IR_NONE:
        break;
    }
    return o;
}

static void read_body(struct reader *r, struct ir_module *program,
                      struct ir_function *f, struct ir_maps *maps)
{
    uint32_t temps = antl_get_count(r, 1);
    uint32_t blocks;
    uint32_t i;
    uint32_t j;
    uint32_t k;

    for (i = 0; i < temps && !r->failed; i++) {
        uint8_t type = antl_get_u8(r);
        if (i < f->param_count) {
            if (type != f->temps[i]) {
                antl_damaged(r);
            }
        } else if (!valid_type(type) || type == IR_VOID || type == IR_AGG) {
            antl_damaged(r);
        } else {
            ir_temp(f, (enum ir_type)type);
        }
    }
    if (temps < f->param_count) {
        antl_damaged(r);
    }
    blocks = antl_get_count(r, 4);
    /* A body starts at block 0, so it has one. */
    if (blocks == 0) {
        antl_damaged(r);
    }
    for (i = 0; i < blocks && !r->failed; i++) {
        ir_block_add(f);
    }
    for (i = 0; i < blocks && !r->failed; i++) {
        uint32_t count;
        uint8_t fail_kind;
        fail_kind = antl_get_u8(r);
        if (fail_kind > IR_FAIL_CHECK) {
            antl_damaged(r);
        }
        f->blocks[i]->fail = (enum ir_fail)fail_kind;
        count = antl_get_count(r, 50);
        for (j = 0; j < count && !r->failed; j++) {
            struct ir_inst inst;
            struct ir_operand *args;
            uint8_t op = antl_get_u8(r);
            uint8_t type = antl_get_u8(r);
            memset(&inst, 0, sizeof inst);
            inst.line = antl_get_u32(r);
            inst.result = antl_get_u32(r);
            inst.op = (enum ir_op)op;
            inst.type = (enum ir_type)type;
            if (op > IR_UNREACHABLE || !valid_type(type) ||
                !result_fits(&inst, f)) {
                antl_damaged(r);
                break;
            }
            inst.a = read_operand(r, f, maps);
            inst.b = read_operand(r, f, maps);
            inst.c = read_operand(r, f, maps);
            if (!r->failed && (!targets_blocks(&inst) ||
                               !aggregate_given(&inst, program))) {
                antl_damaged(r);
                break;
            }
            inst.of = read_vtype(r, false);
            inst.field = antl_get_u32(r);
            if ((op == IR_LOAD || op == IR_STORE) && inst.of.type == IR_AGG) {
                inst.member = antl_get_u32(r);
            }
            if (!r->failed && inst.of.type == IR_AGG) {
                inst.of.agg = map_agg(r, program, maps, inst.of.agg);
            }
            /* The field of an access is its kind, and that of an address
               its one fact. */
            if (((op == IR_LOAD || op == IR_STORE) &&
                 inst.field > IR_ACCESS_ENTRY) ||
                (op == IR_PTRADD && inst.field > IR_INBOUNDS)) {
                antl_damaged(r);
            }
            /* A load or a store has the type of "Aliasing of views" or
               none, and a field of it names a field of a struct. */
            if (!r->failed && (op == IR_LOAD || op == IR_STORE) &&
                inst.of.type == IR_AGG &&
                (program->aggs[inst.of.agg]->kind != IR_AGG_STRUCT ||
                 inst.member >= program->aggs[inst.of.agg]->field_count)) {
                antl_damaged(r);
            }
            if (!r->failed && op != IR_LOAD && op != IR_STORE &&
                ((op == IR_SLOT || op == IR_MEMCOPY || op == IR_BITLOAD ||
                  op == IR_BITSTORE) ==
                     (inst.of.type == IR_VOID) ||
                 ((op == IR_BITLOAD || op == IR_BITSTORE) &&
                  (inst.of.type != IR_AGG ||
                   inst.field >= program->aggs[inst.of.agg]->field_count ||
                   program->aggs[inst.of.agg]->fields[inst.field].bits == 0)))) {
                antl_damaged(r);
            }
            inst.arg_count = antl_get_count(r, 10);
            args = antl_allocate(r, inst.arg_count, sizeof *args);
            for (k = 0; k < inst.arg_count && !r->failed; k++) {
                args[k] = read_operand(r, f, maps);
            }
            inst.args = args;
            if (!r->failed) {
                ir_inst_add(f->blocks[i], &inst);
            }
        }
    }
}

/* DESIGN: a C function that two modules declare has the memory effects
   and the guarantees both give it, else the class IR_EFFECTS_ANY and no
   guarantee. A module that declares a runtime function with an extern fn
   of its own says nothing of its memory, and the LLVM text then writes
   nothing either. */
static void merge_effects(struct ir_function *f, uint8_t effects)
{
    if ((unsigned)f->effects != (effects & 3u)) {
        f->effects = IR_EFFECTS_ANY;
        f->guarantees = 0;
        return;
    }
    f->guarantees = (uint8_t)(f->guarantees & effects >> 2);
}

/* The fields of a signature record before its parameters. */
struct signature {
    uint8_t flags;
    uint8_t effects;
    const char *module;             /* NULL for a function of C */
    const char *name;
    const char *signature;          /* by types_signature, or empty */
    uint8_t result;
    uint32_t result_agg;
    uint8_t result_ext;
    uint64_t low;                   /* the range of the result, flag 128 */
    uint64_t high;
    uint32_t file;
    uint32_t decl_line;
    uint32_t param_count;
};

/* Reads the fields of a signature before its parameters into s. Returns
   false when the file is damaged or cut short. */
static bool read_signature_head(struct reader *r, struct ir_module *program,
                                struct ir_maps *maps, struct signature *s)
{
    s->flags = antl_get_u8(r);
    s->effects = antl_get_u8(r);
    s->module = antl_get_cstr(r);
    s->name = antl_get_cstr(r);
    s->signature = antl_get_cstr(r);
    s->result = antl_get_u8(r);
    s->result_agg = read_agg_ref(r, program, maps, s->result);
    s->result_ext = antl_get_u8(r);
    s->low = (s->flags & 128) != 0 ? antl_get_u64(r) : 0;
    s->high = (s->flags & 128) != 0 ? antl_get_u64(r) : 0;
    s->file = antl_get_u32(r);
    s->decl_line = antl_get_u32(r);
    s->param_count = antl_get_count(r, 11);
    if (r->failed) {
        return false;
    }
    if (!valid_type(s->result) ||
        (s->effects & 3) > IR_EFFECTS_WRITES_ARGS ||
        s->effects >> 2 > IR_GUARANTEES || (s->flags & 32) != 0 ||
        ((s->flags & 128) != 0 &&
         (s->result < IR_I8 || s->result > IR_I64 ||
          ir_int_op((enum ir_type)s->result, s->low).as.integer != s->low ||
          ir_int_op((enum ir_type)s->result, s->high).as.integer !=
              s->high ||
          s->low == s->high)) ||
        s->result_ext > IR_EXT_ZERO ||
        (s->result_ext != IR_EXT_NONE && s->result != IR_I8 &&
         s->result != IR_I16) ||
        ((s->flags & 64) != 0 &&
         (s->module[0] != '\0' || s->result != IR_PTR)) ||
        ((s->flags & 1) == 0 && s->module[0] == '\0') ||
        (s->module[0] != '\0' && (s->flags & 2) != 0) ||
        (s->module[0] == '\0' && (s->flags & 4) != 0)) {
        antl_damaged(r);
        return false;
    }
    if (s->module[0] == '\0') {
        s->module = NULL;
    }
    return true;
}

/* The function of the program with this module and name, the last of
   them, or NULL. module is NULL for a function of C. */
static struct ir_function *find_function(const struct ir_module *program,
                                         const char *module, const char *name)
{
    struct ir_function *f = NULL;
    size_t i;

    for (i = 0; i < program->function_count; i++) {
        struct ir_function *g = program->functions[i];
        bool same_module = module == NULL
                               ? g->module == NULL
                               : g->module != NULL &&
                                     strcmp(g->module, module) == 0;
        if (same_module && strcmp(g->name, name) == 0) {
            f = g;
        }
    }
    return f;
}

/* DESIGN: a C function that two modules declare is one function of the
   program, and it never returns only where both say so. A call of a
   module that does not say so goes on after it, which the verifier
   refuses for a function that never returns. */
static void merge_declaration(struct ir_function *f, const struct signature *s)
{
    f->never_returns = f->never_returns && (s->flags & 16) != 0;
    f->allocates = f->allocates && (s->flags & 64) != 0;
    if (f->result_ext != (enum ir_ext)s->result_ext) {
        f->result_ext = IR_EXT_NONE;
    }
    if (!f->result_range || (s->flags & 128) == 0 || f->result_low != s->low ||
        f->result_high != s->high) {
        f->result_range = false;
    }
    merge_effects(f, s->effects);
}

/* The function of signature s, which the program does not have yet:
   a definition, which sets *has_body, a C function or a declaration. */
static struct ir_function *new_function(struct reader *r,
                                        struct ir_module *program,
                                        const struct ir_maps *maps,
                                        const struct signature *s,
                                        bool *has_body)
{
    struct ir_function *f;

    if ((s->flags & 1) == 0) {
        f = ir_function_add(program, s->module, s->name,
                            (enum ir_type)s->result, s->result_agg);
        *has_body = true;
        /* A copy of a generic of another module belongs to the object of
           the module whose file defines it. */
        if (s->module != NULL && strcmp(s->module, r->iface->module) != 0) {
            f->unit = r->iface->module;
        }
    } else if (s->module == NULL) {
        f = ir_extern_add(program, s->name, (enum ir_type)s->result,
                          s->flags & 2);
        f->result_agg = s->result_agg;
    } else {
        f = ir_declare_add(program, s->module, s->name,
                           (enum ir_type)s->result, s->result_agg);
    }
    f->never_returns = (s->flags & 16) != 0;
    f->allocates = (s->flags & 64) != 0;
    f->result_ext = (enum ir_ext)s->result_ext;
    f->result_range = (s->flags & 128) != 0;
    f->result_low = s->low;
    f->result_high = s->high;
    f->effects = (enum ir_effects)(s->effects & 3);
    f->guarantees = (uint8_t)(s->effects >> 2);
    f->exported = (s->flags & 4) != 0;
    f->worker = (s->flags & 8) != 0;
    f->file = s->file == IR_NO_INDEX ? IR_NO_INDEX : maps->files[s->file];
    f->decl_line = s->decl_line;
    f->signature = s->signature[0] != '\0' ? s->signature : NULL;
    return f;
}

/* The count parameters of the new function f. */
static void read_params(struct reader *r, struct ir_module *program,
                        struct ir_maps *maps, struct ir_function *f,
                        uint32_t count)
{
    uint32_t i;

    for (i = 0; i < count && !r->failed; i++) {
        uint8_t type = antl_get_u8(r);
        uint8_t ext = antl_get_u8(r);
        uint32_t agg = read_agg_ref(r, program, maps, type);
        uint8_t facts = antl_get_u8(r);
        uint32_t deref = antl_get_u32(r);
        bool narrow = type == IR_I8 || type == IR_I16;
        struct ir_param *p;
        if (!valid_type(type) || type == IR_VOID || ext > IR_EXT_ZERO ||
            (ext != IR_EXT_NONE) != narrow || facts > 1 ||
            (facts != 0 && type != IR_PTR) ||
            (deref != IR_NO_INDEX && facts == 0)) {
            antl_damaged(r);
            continue;
        }
        ir_param_add(f, (enum ir_type)type, agg);
        p = &f->params[f->param_count - 1];
        p->ext = (enum ir_ext)ext;
        p->nonnull = facts != 0;
        if (deref != IR_NO_INDEX) {
            p->deref_size = map_sym(r, program, maps, deref);
        }
    }
}

/* DESIGN: one C function has one signature in a program, by R127 of
   "Rules of 2026-10-13". A second declaration with another result, other
   parameters or another variadic mark is refused, compared as C passes
   them: the IR type and the aggregate of each. own is that declaration, or
   NULL for a function of a module, whose parameters this reads past and
   which always matches. */
static bool same_signature(struct reader *r, struct ir_module *program,
                           struct ir_maps *maps, const struct ir_function *f,
                           const struct ir_function *own, uint32_t param_count)
{
    bool same = own == NULL ||
                (f->result == own->result &&
                 f->result_agg == own->result_agg &&
                 f->variadic == own->variadic &&
                 f->param_count == own->param_count);
    uint32_t i;

    for (i = 0; own == NULL && i < param_count && !r->failed; i++) {
        uint8_t type = antl_get_u8(r);
        antl_get_u8(r);
        read_agg_ref(r, program, maps, type);
        antl_get_u8(r);
        antl_get_u32(r);
    }
    for (i = 0; own != NULL && same && i < own->param_count; i++) {
        same = f->params[i].type == own->params[i].type &&
               f->params[i].agg == own->params[i].agg;
    }
    return same;
}

/* Keep the declaration s of a C function as the module of the file wrote it,
   with its parameters. */
static struct ir_function *keep_c_declaration(struct reader *r,
                                              struct ir_module *program,
                                              struct ir_maps *maps,
                                              const struct signature *s)
{
    struct ir_function *own = ir_c_declaration_add(
        program, r->iface->module, s->name, (enum ir_type)s->result,
        s->result_agg, (s->flags & 2) != 0);

    own->never_returns = (s->flags & 16) != 0;
    own->result_ext = (enum ir_ext)s->result_ext;
    read_params(r, program, maps, own, s->param_count);
    return own;
}

/* The declaration f of a copy of a generic, which an earlier file made,
   takes the definition of signature s. Its parameters get the
   temporaries a body starts with, and it belongs to the object of this
   file, as new_function makes a definition. */
static void take_definition(const struct reader *r, struct ir_function *f,
                            const struct signature *s)
{
    size_t i;

    f->is_extern = false;
    for (i = 0; i < f->param_count; i++) {
        enum ir_type type = f->params[i].type;
        f->params[i].temp = ir_temp(f, type == IR_AGG ? IR_PTR : type);
    }
    f->exported = (s->flags & 4) != 0;
    if (strcmp(s->module, r->iface->module) != 0) {
        f->unit = r->iface->module;
    }
}

/* DESIGN: by "Answers of 2026-11-12" in docs/decisions.md, every
   function a program uses is found in the library file of its module.
   Each file reads after the files of its imports, so the program holds
   every function of theirs when this file declares one. A declaration of
   a function of another library that the program lacks stops the read,
   and the link never reports it as an undefined symbol. A copy of a
   generic is the exception, since each of its users defines it and a
   later file may bring the definition, by the DESIGN of read_signature.
   A module that no file of the program holds is not judged here. */
static bool declares_missing(const struct reader *r,
                             const struct signature *s)
{
    struct name module;

    if ((s->flags & 1) == 0 || s->module == NULL ||
        strcmp(s->module, r->iface->module) == 0 ||
        ir_is_copy_name(s->name)) {
        return false;
    }
    module.text = s->module;
    module.length = strlen(s->module);
    return antl_library(r, &module) != NULL;
}

/* DESIGN: by the third answer of "Answers of 2026-11-12" in
   docs/decisions.md, a declaration of a function of another library
   carries the signature the file was built against, and the definition
   the file of that library brought carries its own. A declaration whose
   signature differs stops the read, as R127 stops a C function that two
   files declare apart, since the code of the file passes the arguments
   and reads the result as the declaration says. A copy of a generic is
   left to the digest of its tree, antl_read_generic_copies. A function that
   no item declares carries no signature and is not judged. */
static bool declares_another(const struct reader *r,
                             const struct ir_function *f,
                             const struct signature *s)
{
    return (s->flags & 1) != 0 && s->module != NULL && !f->is_extern &&
           strcmp(s->module, r->iface->module) != 0 &&
           !ir_is_copy_name(s->name) && s->signature[0] != '\0' &&
           f->signature != NULL && strcmp(s->signature, f->signature) != 0;
}

/* DESIGN: by "Answers of 2026-11-12" in docs/decisions.md, a library
   file holds the code of each copy of a generic function of another
   module that it calls, made from the tree of the generic in the file it
   was built against. The program keeps the first copy it reads, so the
   code of the file runs whether the later file of the module still holds
   the generic or not. The read refuses a copy whose generic the later
   file lacks, with the message library_symbol of antl_tree.c gives a tree
   that names it. The name of such a copy is the generic and the list of
   its arguments, `pick<int>`, and an argument may itself hold `<`, `>`
   and the `->` of a function type. A copy of a function of a generic
   class, `Bag<int>.get`, has a name after the list and stands in the
   table the file writes for the copy, which the DESIGN of struct
   ir_table_write covers. A module that no file of the program holds is
   not judged here, as declares_missing does not judge it. */
static bool copy_of_missing_generic(struct reader *r,
                                    const struct signature *s)
{
    const char *open;
    const char *p;
    size_t depth = 0;
    struct name module;
    const struct interface *lib;
    size_t i;

    if (s->module == NULL || strcmp(s->module, r->iface->module) == 0) {
        return false;
    }
    open = strchr(s->name, '<');
    if (open == NULL) {
        return false;
    }
    for (p = open; *p != '\0'; p++) {
        if (*p == '<') {
            depth++;
        } else if (*p == '>' && p[-1] != '-' && --depth == 0) {
            break;
        }
    }
    if (*p != '>' || p[1] != '\0') {
        return false;
    }
    module.text = s->module;
    module.length = strlen(s->module);
    lib = antl_library(r, &module);
    if (lib == NULL) {
        return false;
    }
    for (i = 0; i < lib->generic_count; i++) {
        const struct item *it = lib->generics[i];
        if (it->kind == ITEM_FN && it->name.length == (size_t)(open - s->name) &&
            memcmp(it->name.text, s->name, it->name.length) == 0) {
            return false;
        }
    }
    antl_fail(r, "needs generic `%s.%.*s`", s->module, (int)(open - s->name),
              s->name);
    return true;
}

/* A function signature, mapped to a function of the program. A C function
   and a declaration share an existing entry of the same name. */
static uint32_t read_signature(struct reader *r, struct ir_module *program,
                               struct ir_maps *maps, bool *has_body,
                               bool *skip)
{
    struct signature s;
    struct ir_function *f;
    struct ir_function *own = NULL;
    size_t i;

    *has_body = false;
    *skip = false;
    if (!read_signature_head(r, program, maps, &s)) {
        return 0;
    }
    if (copy_of_missing_generic(r, &s)) {
        return 0;
    }
    f = find_function(program, s.module, s.name);
    /* DESIGN: each module that uses a copy of a generic defines it, so
       two library files may both define one. The program keeps the
       first, and the second stands for it. Every file names the tree of
       each generic it copied by its digest, and the read refuses a file
       whose digest differs from that of the tree of the later file, by
       the third answer of "Answers of 2026-11-12" in docs/decisions.md,
       antl_read_generic_copies. Every copy the program reads is then made
       from that one tree, so two copies with the same arguments are the
       same code. */
    if (f != NULL && (s.flags & 1) == 0 && s.module != NULL &&
        ir_is_copy_name(s.name)) {
        if (f->is_extern) {
            take_definition(r, f, &s);
            *has_body = true;
        } else {
            *skip = true;
        }
    } else if (f != NULL && (s.flags & 1) == 0) {
        antl_fail(r, "defines `%s.%s`, which another library defines",
                  s.module, s.name);
        return 0;
    }
    if (s.file != IR_NO_INDEX && s.file >= maps->file_count) {
        antl_damaged(r);
        return 0;
    }
    if (f == NULL && declares_missing(r, &s)) {
        antl_fail(r, "needs function `%s.%s`", s.module, s.name);
        return 0;
    }
    if (s.module == NULL) {
        own = keep_c_declaration(r, program, maps, &s);
    }
    if (f == NULL) {
        f = new_function(r, program, maps, &s, has_body);
        if (own == NULL) {
            read_params(r, program, maps, f, s.param_count);
        }
        for (i = 0; own != NULL && i < own->param_count; i++) {
            ir_param_add(f, own->params[i].type, own->params[i].agg);
            f->params[i] = own->params[i];
        }
        return f->index;
    }
    merge_declaration(f, &s);
    if (!same_signature(r, program, maps, f, own, s.param_count) &&
        !r->failed) {
        antl_fail(r, "declares `extern fn %s` with another signature "
                     "than a library before it",
                  s.name);
        return 0;
    }
    if (!r->failed && declares_another(r, f, &s)) {
        antl_fail(r, "needs function `%s.%s` as `%s`, and the library holds "
                     "it as `%s`",
                  s.module, s.name, s.signature, f->signature);
        return 0;
    }
    return f->index;
}

/* A global of the file as the program's index. none allows
   IR_NO_INDEX. */
static uint32_t map_global(struct reader *r, const struct ir_maps *maps,
                           uint32_t g, bool none)
{
    if (none && g == IR_NO_INDEX) {
        return g;
    }
    if (g >= maps->global_count) {
        antl_damaged(r);
        return 0;
    }
    return maps->globals[g];
}

/* Whether the program holds a record of the class of c before c. */
static bool has_class(const struct ir_module *program, const struct ir_class *c)
{
    size_t i;

    for (i = 0; i + 1 < program->class_count; i++) {
        if (strcmp(program->classes[i]->module, c->module) == 0 &&
            strcmp(program->classes[i]->name, c->name) == 0) {
            return true;
        }
    }
    return false;
}

/* The class records of the file. Each names globals, a function and an
   aggregate of the file, which move to the program's indices. */
static void read_classes(struct reader *r, struct ir_module *program,
                         struct ir_maps *maps)
{
    uint32_t count = antl_get_count(r, 29);
    uint32_t i;

    for (i = 0; i < count && !r->failed; i++) {
        const char *module = antl_get_cstr(r);
        const char *name = antl_get_cstr(r);
        uint8_t flags = antl_get_u8(r);
        uint32_t descriptor = antl_get_u32(r);
        uint32_t base = antl_get_u32(r);
        uint32_t table = antl_get_u32(r);
        uint32_t agg = antl_get_u32(r);
        struct ir_class *c;

        if (r->failed ||
            flags > IR_CLASS_ABSTRACT || module[0] == '\0') {
            antl_damaged(r);
            return;
        }
        c = ir_class_add(program, module, name);
        c->flags = flags;
        c->descriptor = map_global(r, maps, descriptor, false);
        c->base = map_global(r, maps, base, false);
        c->table = map_global(r, maps, table, true);
        c->agg = map_agg(r, program, maps, agg);
        /* The record of a copy of a generic that the program has
           already stays behind. */
        if (ir_is_copy_name(name) && has_class(program, c)) {
            program->class_count--;
        }
    }
}

/* The tables that the types of the file have for the interfaces they
   implement. */
static void read_interface_tables(struct reader *r, struct ir_module *program,
                                  const struct ir_maps *maps)
{
    uint32_t count = antl_get_count(r, 8);
    uint32_t i;

    for (i = 0; i < count && !r->failed; i++) {
        uint32_t interface = antl_get_u32(r);
        uint32_t table = antl_get_u32(r);
        interface = map_global(r, maps, interface, false);
        table = map_global(r, maps, table, false);
        if (!r->failed) {
            ir_interface_table_add(program, interface, table);
        }
    }
}

/* The body of a copy the program has already: read to move past it,
   and dropped. */
static void skip_body(struct reader *r, struct ir_module *program,
                      const struct ir_function *f, struct ir_maps *maps)
{
    struct ir_function scratch;

    memset(&scratch, 0, sizeof scratch);
    scratch.params = f->params;
    scratch.param_count = f->param_count;
    scratch.temps = alloc_zeroed(f->param_count + 1, sizeof *scratch.temps);
    memcpy(scratch.temps, f->temps, f->param_count * sizeof *scratch.temps);
    scratch.temp_count = (uint32_t)f->param_count;
    scratch.temp_capacity = f->param_count + 1;
    read_body(r, program, &scratch, maps);
    ir_function_free_body(&scratch);
}

/* A datum of a copy of a generic that the program has already, as g,
   the global read last. The program keeps the first, and *index
   receives it. Returns whether g is such a twin, which the program then
   drops. */
static bool merge_copy_global(struct ir_module *program, struct ir_global *g,
                              uint32_t *index)
{
    size_t i;

    for (i = 0; i + 1 < program->global_count; i++) {
        struct ir_global *old = program->globals[i];
        if (old->module == NULL || strcmp(old->module, g->module) != 0 ||
            strcmp(old->name, g->name) != 0) {
            continue;
        }
        if (old->is_extern) {
            /* A declaration takes the definition. */
            old->bytes = g->bytes;
            old->size = g->size;
            old->align = g->align;
            old->value = g->value;
            old->exported = g->exported;
            old->mutable = g->mutable;
            old->is_extern = false;
            program->global_count--;
            *index = old->index;
            return false;
        }
        program->global_count--;
        *index = old->index;
        return true;
    }
    return false;
}

struct relocs {
    uint32_t count;
    uint64_t *offsets;
    uint32_t *targets;
    uint8_t *functions;             /* the target is a function */
};

static int compare_offsets(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a;
    uint64_t y = *(const uint64_t *)b;

    return x < y ? -1 : x > y;
}

/* Whether the count addresses at offsets lie at least eight bytes apart,
   so that no two share a byte of the data. Each takes the eight bytes at
   its offset. */
static bool addresses_apart(const uint64_t *offsets, uint32_t count)
{
    uint64_t *sorted;
    uint32_t i;
    bool apart = true;

    if (count < 2) {
        return true;
    }
    sorted = alloc_zeroed(count, sizeof *sorted);
    memcpy(sorted, offsets, count * sizeof *sorted);
    qsort(sorted, count, sizeof *sorted, compare_offsets);
    for (i = 1; i < count && apart; i++) {
        apart = sorted[i] - sorted[i - 1] >= 8;
    }
    free(sorted);
    return apart;
}

/* The addresses of a global of size bytes into rel. */
static void read_relocs(struct reader *r, struct relocs *rel, uint64_t size)
{
    uint32_t j;

    rel->count = antl_get_count(r, 13);
    rel->offsets = antl_allocate(r, rel->count, sizeof(uint64_t));
    rel->targets = antl_allocate(r, rel->count, sizeof(uint32_t));
    rel->functions = antl_allocate(r, rel->count, sizeof(uint8_t));
    for (j = 0; j < rel->count && !r->failed; j++) {
        rel->offsets[j] = antl_get_u64(r);
        rel->targets[j] = antl_get_u32(r);
        rel->functions[j] = antl_get_flag(r) ? 1 : 0;
        if (rel->offsets[j] > size || size - rel->offsets[j] < 8) {
            antl_damaged(r);
        }
    }
    if (!r->failed && !addresses_apart(rel->offsets, rel->count)) {
        antl_damaged(r);
    }
}

/* Global i of the file, with its addresses into rel and whether it is the
   twin of a copy the program has into *twin. */
static void read_global(struct reader *r, struct ir_module *program,
                        struct ir_maps *maps, uint32_t i, struct relocs *rel,
                        bool *twin)
{
    const char *module = antl_get_cstr(r);
    const char *name = antl_get_cstr(r);
    uint64_t size = antl_get_u64(r);
    uint64_t align = antl_get_u64(r);
    struct ir_global *g;
    uint8_t marks;

    /* A global of the runtime has no module, and an empty name is how the
       file spells that. */
    if (module != NULL && module[0] == '\0') {
        module = NULL;
    }
    /* The back end writes the alignment as a power of two. */
    if (!antl_align_fits(align)) {
        antl_damaged(r);
    }
    if (!antl_take(r, size)) {
        return;
    }
    g = ir_global_add(program, module, name, r->data + r->pos, size, align);
    r->pos += size;
    maps->globals[i] = g->index;
    read_relocs(r, rel, size);
    marks = antl_get_u8(r);
    g->exported = (marks & 2) != 0;
    g->is_extern = (marks & 4) != 0;
    g->mutable = (marks & 8) != 0;
    if (marks > 15) {
        antl_damaged(r);
    }
    if ((marks & 1) != 0 && !r->failed) {
        g->value = read_const(r, program, maps, 0);
    }
    if (!g->is_extern && module != NULL && !r->failed) {
        if (ir_is_copy_name(name)) {
            *twin = merge_copy_global(program, g, &maps->globals[i]);
            g = program->globals[maps->globals[i]];
        }
        if (!*twin && strcmp(module, r->iface->module) != 0) {
            g->unit = r->iface->module;
        }
    }
}

/* The addresses the globals hold, of a global or, with functions, of a
   function. A pointer may name a global that the file lists later, and
   the file lists the functions after the globals, so each kind waits
   until the file has given all of its kind. */
static void place_addresses(struct reader *r, struct ir_module *program,
                            struct ir_maps *maps, const struct relocs *relocs,
                            const bool *twins, bool functions)
{
    uint32_t count = functions ? maps->function_count : maps->global_count;
    uint32_t i;
    uint32_t j;

    for (i = 0; i < maps->global_count && !r->failed; i++) {
        struct ir_global *g = program->globals[maps->globals[i]];
        if (twins[i]) {
            continue;
        }
        if (g->value != NULL) {
            remap_const(r, g->value, maps, functions);
        }
        for (j = 0; j < relocs[i].count; j++) {
            uint32_t target = relocs[i].targets[j];
            if ((relocs[i].functions[j] != 0) != functions) {
                continue;
            }
            if (target >= count) {
                antl_damaged(r);
                break;
            }
            if (functions) {
                ir_global_reloc_fn(program, g, relocs[i].offsets[j],
                                   maps->functions[target]);
            } else {
                ir_global_reloc(program, g, relocs[i].offsets[j],
                                maps->globals[target]);
            }
        }
    }
}

/* The signatures of the functions, then their bodies. */
static void read_functions(struct reader *r, struct ir_module *program,
                           struct ir_maps *maps)
{
    struct ir_function **bodies;
    bool *skips;
    uint32_t i;

    maps->function_count = antl_get_count(r, 15);
    maps->functions =
        antl_allocate(r, maps->function_count, sizeof *maps->functions);
    bodies = antl_allocate(r, maps->function_count, sizeof *bodies);
    skips = antl_allocate(r, maps->function_count, sizeof *skips);
    for (i = 0; i < maps->function_count && !r->failed; i++) {
        bool has_body;
        maps->functions[i] =
            read_signature(r, program, maps, &has_body, &skips[i]);
        bodies[i] = has_body ? program->functions[maps->functions[i]] : NULL;
    }
    for (i = 0; i < maps->function_count && !r->failed; i++) {
        if (bodies[i] != NULL) {
            read_body(r, program, bodies[i], maps);
        } else if (skips[i]) {
            skip_body(r, program, program->functions[maps->functions[i]],
                      maps);
        }
    }
}

/* Whether t has a table, which a class and an interface have. */
static bool has_table(const struct type *t)
{
    return t != NULL && (t->kind == TYPE_CLASS || t->kind == TYPE_INTERFACE);
}

/* The class or the interface class_name of lib, or NULL. A record of a
   copy of a generic class names the generic, which the section of the
   generics of lib declares when it is private, as foreign_struct of
   antl_read.c finds it. A private class may be the base of a public one,
   and a record of one that is no generic may come from the body of a
   generic. antl_declared_type finds both. */
static const struct type *library_class(const struct interface *lib,
                                        const char *class_name)
{
    struct name named;
    const struct type *t;
    size_t i;

    for (i = 0; i < lib->item_count; i++) {
        const struct symbol *sym = lib->items[i];
        if (sym->kind == SYMBOL_STRUCT && has_table(sym->type) &&
            antl_name_equals(&sym->name, class_name)) {
            return sym->type;
        }
    }
    for (i = 0; i < lib->generic_count; i++) {
        const struct item *it = lib->generics[i];
        if (it->kind != ITEM_FN && it->symbol != NULL &&
            has_table(it->symbol->type) &&
            antl_name_equals(&it->name, class_name)) {
            return it->symbol->type;
        }
    }
    named.text = class_name;
    named.length = strlen(class_name);
    t = antl_declared_type(lib, &named);
    return has_table(t) ? t : NULL;
}

static bool holds_entry(const struct table_entry *entry, const char *function,
                        uint32_t params)
{
    struct text name = {0};
    bool holds;

    sema_entry_name(entry, &name);
    holds = entry->params == params && strcmp(text_cstr(&name), function) == 0;
    text_free(&name);
    return holds;
}

/* The slot of the entry of function and params among the count entries
   of a table, counted from 1 as a slot is, or 0 when none holds it. The
   last one counts, as in lower_table_index. */
static size_t entry_slot(const struct table_entry *entries, size_t count,
                         const char *function, uint32_t params)
{
    size_t i;
    size_t found = 0;

    for (i = 0; i < count; i++) {
        if (holds_entry(&entries[i], function, params)) {
            found = i + 1;
        }
    }
    return found;
}

/* DESIGN: by the third answer of "Answers of 2026-11-12" in
   docs/decisions.md, an entry of a table that the file reads or writes
   carries its signature, and the later entry must have the same. An
   entry of the root that no function of a chain declares has none on
   either side, since the compiler fixes it, and is not judged. */
static bool same_entry(const char *signature, const struct text *later)
{
    return signature[0] == '\0' || later->length == 0 ||
           strcmp(signature, text_cstr(later)) == 0;
}

/* DESIGN: by the second answer of "Answers of 2026-11-12" in
   docs/decisions.md, the file names each function its code reads from
   the table of a class of another module, and the slot it reads. The
   file of that module was read before, as every import is, so its
   interface holds the class of the later file. The read lays out the
   table of that class as lowering lays it out, through sema_table_of,
   and finds the entry as lower_table_index finds it. It refuses a class
   that lacks the function, and one that holds it at another slot, since
   the code of the file reads the slot it was built with. It never binds
   the call to the other slot. The IR of the file holds the slot in the
   offset of a load, and a slot that moved means the table changed in a
   way the file was not built for. A module that no file of the program
   holds is not judged here, as declares_missing does not judge it. */
static void check_table_read(struct reader *r, const char *module,
                             const char *class_name, const char *function,
                             uint32_t params, uint32_t slot,
                             const char *signature)
{
    struct name path;
    const struct interface *lib;
    const struct type *t;
    struct table_entry *entries;
    size_t count;
    size_t found;

    if (strcmp(module, r->iface->module) == 0) {
        return;
    }
    path.text = module;
    path.length = strlen(module);
    lib = antl_library(r, &path);
    if (lib == NULL) {
        return;
    }
    t = library_class(lib, class_name);
    if (t == NULL) {
        antl_fail(r, "needs struct `%s.%s`", module, class_name);
        return;
    }
    entries = alloc_zeroed(sema_table_bound(t) + 1, sizeof *entries);
    count = sema_table_of(t, entries);
    found = entry_slot(entries, count, function, params);
    if (found == 0) {
        antl_fail(r, "needs function `%s.%s.%s`", module, class_name,
                  function);
    } else if (found != slot) {
        antl_fail(r, "calls `%s.%s.%s` at slot %u of its table, and the "
                     "library holds it at slot %zu",
                  module, class_name, function, (unsigned)slot, found);
    } else {
        struct text later = {0};
        sema_entry_signature(&entries[found - 1], &later);
        if (!same_entry(signature, &later)) {
            antl_fail(r, "calls `%s.%s.%s` as `%s`, and the library holds "
                         "it as `%s`",
                      module, class_name, function, signature,
                      text_cstr(&later));
        }
        text_free(&later);
    }
    free(entries);
}

/* The functions the file reads from the tables of classes of other
   modules, each a module, a class, a function, the count of its
   parameters, the slot and the signature. */
static void read_table_reads(struct reader *r)
{
    uint32_t count = antl_get_count(r, 20);
    uint32_t i;

    for (i = 0; i < count && !r->failed; i++) {
        const char *module = antl_get_cstr(r);
        const char *class_name = antl_get_cstr(r);
        const char *function = antl_get_cstr(r);
        uint32_t params = antl_get_u32(r);
        uint32_t slot = antl_get_u32(r);
        const char *signature = antl_get_cstr(r);
        if (!r->failed) {
            check_table_read(r, module, class_name, function, params, slot,
                             signature);
        }
    }
}

/* The chain of a record for a message, where a class whose base is the
   root has none. */
static const char *chain_or_root(const char *chain)
{
    return chain[0] != '\0' ? chain : "Object";
}

/* DESIGN: by "Answers of 2026-11-12" in docs/decisions.md, the file
   carries the table of each class of another module that a table it
   writes was laid out against, the DESIGN of struct ir_table_write. The
   reader lays out the table of that class in the later file, which was
   read before, through sema_table_of, and compares it entry by entry
   with the one the file was built against. The table the file writes
   holds the entries of the first table in their slots, so a later base
   that lacks an entry, holds one at another slot or holds one more is
   refused, as check_table_read refuses a read. It names the first entry
   that differs. It never rewrites the table of the file, which the IR
   holds as constants, to fit the later base. A module that no file of
   the program holds is not judged here, as check_table_read does not
   judge it.

   The chain above the base is compared last, by its names. The file holds
   the ancestors of its class as a constant, so a class that came between
   two of them, or left, would make `as?` miss the class, by T781 of
   docs/audit/tests-findings.md. */
static void check_table_write(struct reader *r, const char *class_name,
                              const char *module, const char *base,
                              const char *chain,
                              const struct ir_table_slot *slots,
                              uint32_t slot_count)
{
    struct name path;
    const struct interface *lib;
    const struct type *t;
    struct table_entry *entries;
    size_t count;
    uint32_t i;

    if (strcmp(module, r->iface->module) == 0) {
        return;
    }
    path.text = module;
    path.length = strlen(module);
    lib = antl_library(r, &path);
    if (lib == NULL) {
        return;
    }
    t = library_class(lib, base);
    if (t == NULL) {
        antl_fail(r, "needs struct `%s.%s`", module, base);
        return;
    }
    entries = alloc_zeroed(sema_table_bound(t) + 1, sizeof *entries);
    count = sema_table_of(t, entries);
    for (i = 0; i < slot_count && !r->failed; i++) {
        /* Two entries share a name where one is private to a module
           above, so the slot itself is asked first. */
        size_t found =
            i < count &&
                    holds_entry(&entries[i], slots[i].function, slots[i].params)
                ? (size_t)i + 1
                : entry_slot(entries, count, slots[i].function,
                             slots[i].params);
        if (found == 0) {
            antl_fail(r, "needs function `%s.%s.%s`", module, base,
                      slots[i].function);
        } else if (found != (size_t)i + 1) {
            antl_fail(r, "fills the table of `%s` with `%s.%s.%s` at slot "
                         "%u, and the library holds it at slot %zu",
                      class_name, module, base, slots[i].function,
                      (unsigned)i + 1, found);
        } else {
            struct text later = {0};
            sema_entry_signature(&entries[found - 1], &later);
            if (!same_entry(slots[i].signature, &later)) {
                antl_fail(r, "fills the table of `%s` with `%s.%s.%s` as "
                             "`%s`, and the library holds it as `%s`",
                          class_name, module, base, slots[i].function,
                          slots[i].signature, text_cstr(&later));
            }
            text_free(&later);
        }
    }
    if (!r->failed && count > slot_count) {
        struct text name = {0};
        sema_entry_name(&entries[slot_count], &name);
        antl_fail(r, "fills the table of `%s` without `%s.%s.%s`, and the "
                     "library holds it at slot %u",
                  class_name, module, base, text_cstr(&name),
                  (unsigned)slot_count + 1);
        text_free(&name);
    }
    if (!r->failed) {
        struct text later = {0};
        sema_chain_name(t, &later);
        if (strcmp(chain, text_cstr(&later)) != 0) {
            antl_fail(r, "holds `%s` with `%s.%s` below `%s`, and the "
                         "library holds it below `%s`",
                      class_name, module, base, chain_or_root(chain),
                      chain_or_root(text_cstr(&later)));
        }
        text_free(&later);
    }
    free(entries);
}

/* The tables the file writes against classes of other modules, each the
   class whose table it writes, the module and the name of the class it
   was laid out against, the classes above that one and the entries of that class in order, each a
   name, the count of its parameters and the signature. */
static void read_table_writes(struct reader *r)
{
    uint32_t count = antl_get_count(r, 20);
    uint32_t i;

    for (i = 0; i < count && !r->failed; i++) {
        const char *class_name = antl_get_cstr(r);
        const char *module = antl_get_cstr(r);
        const char *base = antl_get_cstr(r);
        const char *chain = antl_get_cstr(r);
        uint32_t slot_count = antl_get_count(r, 8);
        struct ir_table_slot *slots =
            antl_allocate(r, slot_count, sizeof *slots);
        uint32_t j;
        for (j = 0; j < slot_count && !r->failed; j++) {
            slots[j].function = antl_get_cstr(r);
            slots[j].params = antl_get_u32(r);
            slots[j].signature = antl_get_cstr(r);
        }
        if (!r->failed) {
            check_table_write(r, class_name, module, base, chain, slots,
                              slot_count);
        }
    }
}

/* DESIGN: by the third answer of "Answers of 2026-11-12" in
   docs/decisions.md, the file names each generic of another module it
   copied, or that a generic of its own names, with the digest of the tree
   it was built against, the DESIGN of struct ir_generic_copy and of
   put_generic_copies in antl_write.c. By `G-10` of docs/v2-spec.md two
   digests of one generic are two versions of it. The file of that module
   was read before, as every import is, and its reader gave each generic
   the digest of its tree. A later tree with another digest is refused, a
   change of a body alone among them, since the program keeps the copy the
   file holds. The read never makes a copy of its own in place of the one
   of the file. A generic the later file lacks is refused as a struct and a
   generic are refused elsewhere. The records are read first and refused
   last, by antl_later_version. So a file that differs in a table or a
   function gets the message of that check, which names what differs. One
   whose types changed under it reads as damaged without being so, as a
   call that passes an enum of another width, and gets this one. The
   records of antl_note_uses hold types that are no generics, constants and
   defaults of parameters, which are compared the same way. A module that no file of the
   program holds is not judged here, as check_table_read does not judge
   it. */
static void check_record(struct reader *r, const char *module,
                         const char *name, enum ir_record_kind kind,
                         uint32_t param, uint64_t digest)
{
    struct name path;
    const struct interface *lib;
    const struct item *generic = NULL;
    uint64_t now;
    size_t i;

    if (strcmp(module, r->iface->module) == 0) {
        return;
    }
    path.text = module;
    path.length = strlen(module);
    lib = antl_library(r, &path);
    if (lib == NULL) {
        return;
    }
    for (i = 0; kind <= IR_RECORD_FN && i < lib->generic_count; i++) {
        const struct item *it = lib->generics[i];
        if ((it->kind == ITEM_FN) == (kind == IR_RECORD_FN) &&
            antl_name_equals(&it->name, name)) {
            generic = it;
            break;
        }
    }
    now = generic != NULL       ? generic->digest
          : kind != IR_RECORD_FN ? antl_record_digest(lib, kind, name, param)
                                 : 0;
    if (now != digest && r->later.name == NULL) {
        r->later.module = module;
        r->later.name = name;
        r->later.kind = kind;
        r->later.generic = generic != NULL;
        r->later.lacks = now == 0;
    }
}

void antl_later_version(struct reader *r)
{
    const struct antl_later *g = &r->later;

    if (g->name == NULL || (r->failed && !r->damaged)) {
        return;
    }
    r->failed = false;
    if (g->lacks) {
        switch (g->kind) {
        case IR_RECORD_FN:
            antl_fail(r, "needs generic `%s.%s`", g->module, g->name);
            break;
        case IR_RECORD_CONST:
            antl_fail(r, "needs constant `%s.%s`", g->module, g->name);
            break;
        case IR_RECORD_DEFAULT:
            antl_fail(r, "needs function `%s.%s`", g->module, g->name);
            break;
        default:
            antl_fail(r, "needs struct `%s.%s`", g->module, g->name);
            break;
        }
        return;
    }
    if (!g->generic) {
        antl_fail(r, "was built against another `%s.%s`, so two versions of "
                     "`%s` reach this program. Compile `%s` again",
                  g->module, g->name, g->name, r->iface->module);
        return;
    }
    /* A trap names its line, so a comment that moves the generic makes
       another version as well. */
    antl_fail(r, "was built against another `%s.%s`, so two versions of "
                 "`%s` reach this program. A moved line is a change too. "
                 "Compile `%s` again",
              g->module, g->name, g->name, r->iface->module);
}

/* The records of what the file was built against, each the module, the
   name, the kind, the parameter and the digest of an item. */
void antl_read_generic_copies(struct reader *r)
{
    uint32_t count = antl_get_count(r, 21);
    uint32_t i;

    for (i = 0; i < count && !r->failed; i++) {
        const char *module = antl_get_cstr(r);
        const char *name = antl_get_cstr(r);
        uint8_t kind = antl_get_u8(r);
        uint32_t param = antl_get_u32(r);
        uint64_t digest = antl_get_u64(r);
        if (!r->failed && (kind >= IR_RECORD_KINDS ||
                           (param > 0 && kind != IR_RECORD_DEFAULT))) {
            antl_damaged(r);
        }
        if (!r->failed) {
            check_record(r, module, name, (enum ir_record_kind)kind, param,
                         digest);
        }
    }
}

/* The function that the file gives the item sym: that of C as the file
   declares it, or the function of the module of the item with the name. NULL
   where it holds none, as for a generic. */
static const struct ir_function *function_of(const struct reader *r,
                                             const struct ir_module *program,
                                             const struct ir_maps *maps,
                                             size_t first_declaration,
                                             const struct symbol *sym)
{
    bool of_c = sym->kind == SYMBOL_EXTERN_FN;
    size_t count = of_c ? program->c_declaration_count - first_declaration
                        : maps->function_count;
    size_t i;

    for (i = 0; i < count; i++) {
        const struct ir_function *f =
            of_c ? program->c_declarations[first_declaration + i]
                 : program->functions[maps->functions[i]];
        if (f->module != NULL && strcmp(f->module, r->iface->module) == 0 &&
            antl_name_equals(&sym->name, f->name)) {
            return f;
        }
    }
    return NULL;
}

/* Hold the type of each function of the interface to the IR of the file. */
static void check_signatures(struct reader *r, const struct ir_module *program,
                             const struct ir_maps *maps,
                             size_t first_declaration)
{
    const struct interface *iface = r->iface;
    size_t i;
    size_t j;

    for (i = 0; i < iface->item_count + iface->declared_count; i++) {
        const struct type *t =
            i < iface->item_count ? NULL
                                  : iface->declared[i - iface->item_count];
        size_t count = t != NULL ? t->member_count : 1;
        for (j = 0; j < count; j++) {
            const struct symbol *sym =
                t != NULL ? t->members[j]->symbol : iface->items[i];
            const struct ir_function *f;
            if (sym == NULL ||
                (sym->kind != SYMBOL_FN && sym->kind != SYMBOL_EXTERN_FN)) {
                continue;
            }
            f = function_of(r, program, maps, first_declaration, sym);
            if (f != NULL && !antl_verify_signature(sym->type, f)) {
                antl_damaged(r);
                return;
            }
        }
    }
}

void antl_read_ir(struct reader *r, struct ir_module *program)
{
    size_t first_declaration = program->c_declaration_count;
    struct ir_maps maps;
    struct relocs *relocs;
    bool *twins;
    uint32_t i;

    memset(&maps, 0, sizeof maps);
    read_tables(r, program, &maps);
    maps.global_count = antl_get_count(r, 28);
    maps.globals = antl_allocate(r, maps.global_count, sizeof *maps.globals);
    relocs = antl_allocate(r, maps.global_count, sizeof *relocs);
    twins = antl_allocate(r, maps.global_count, sizeof *twins);
    for (i = 0; i < maps.global_count && !r->failed; i++) {
        read_global(r, program, &maps, i, &relocs[i], &twins[i]);
    }
    place_addresses(r, program, &maps, relocs, twins, false);
    read_functions(r, program, &maps);
    /* A table entry names a function, and the file lists the functions
       after the globals, so those addresses wait until here. */
    place_addresses(r, program, &maps, relocs, twins, true);
    if (!r->failed) {
        read_classes(r, program, &maps);
        read_interface_tables(r, program, &maps);
    }
    if (!r->failed) {
        read_table_reads(r);
    }
    if (!r->failed) {
        read_table_writes(r);
    }
    if (!r->failed) {
        check_signatures(r, program, &maps, first_declaration);
    }
}
