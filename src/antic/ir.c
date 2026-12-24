/* The construction of a module of the IR, its tables, and the appenders of
   instructions. */

#include "ir.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "text.h"

/* Growable arrays of the module are plain heap arrays, released by
   ir_module_free. Names and global bytes go into the memory pool. */

static const char *keep(struct arena *arena, const char *s)
{
    size_t n;
    char *copy;

    if (s == NULL) {
        return NULL;
    }
    n = strlen(s);
    copy = arena_alloc(arena, n + 1);
    memcpy(copy, s, n + 1);
    return copy;
}

void ir_module_init(struct ir_module *m, struct arena *arena,
                    const char *name)
{
    memset(m, 0, sizeof *m);
    m->arena = arena;
    m->name = keep(arena, name);
}

void ir_block_free(struct ir_block *b)
{
    size_t i;

    for (i = 0; i < b->count; i++) {
        free(b->insts[i].args);
    }
    free(b->insts);
    free(b);
}

void ir_function_free_body(struct ir_function *f)
{
    size_t i;

    for (i = 0; i < f->block_count; i++) {
        ir_block_free(f->blocks[i]);
    }
    free(f->blocks);
    free(f->temps);
    f->blocks = NULL;
    f->block_count = 0;
    f->block_capacity = 0;
    f->temps = NULL;
    f->temp_count = 0;
    f->temp_capacity = 0;
}

void ir_function_free(struct ir_function *f)
{
    ir_function_free_body(f);
    free(f->params);
    f->params = NULL;
    f->param_count = 0;
    f->param_capacity = 0;
}

void ir_module_free(struct ir_module *m)
{
    size_t i;

    for (i = 0; i < m->function_count; i++) {
        ir_function_free(m->functions[i]);
    }
    for (i = 0; i < m->c_declaration_count; i++) {
        ir_function_free(m->c_declarations[i]);
    }
    free(m->c_declarations);
    free(m->classes);
    free(m->functions);
    free(m->globals);
    free(m->aggs);
    free(m->syms);
    free(m->files);
    free(m->interface_tables);
    free(m->table_reads);
    free(m->table_writes);
    free(m->generic_copies);
    free(m->generics);
    memset(m, 0, sizeof *m);
}

struct ir_mark ir_module_mark(const struct ir_module *m)
{
    struct ir_mark mark;

    mark.files = m->file_count;
    mark.aggs = m->agg_count;
    mark.syms = m->sym_count;
    mark.functions = m->function_count;
    mark.globals = m->global_count;
    mark.classes = m->class_count;
    mark.interface_tables = m->interface_table_count;
    mark.table_reads = m->table_read_count;
    mark.table_writes = m->table_write_count;
    mark.generic_copies = m->generic_copy_count;
    mark.generics = m->generic_count;
    mark.c_declarations = m->c_declaration_count;
    return mark;
}

void ir_module_cut(struct ir_module *m, const struct ir_mark *mark)
{
    size_t i;

    for (i = mark->functions; i < m->function_count; i++) {
        ir_function_free(m->functions[i]);
    }
    for (i = mark->c_declarations; i < m->c_declaration_count; i++) {
        ir_function_free(m->c_declarations[i]);
    }
    m->file_count = mark->files;
    m->agg_count = mark->aggs;
    m->sym_count = mark->syms;
    m->function_count = mark->functions;
    m->global_count = mark->globals;
    m->class_count = mark->classes;
    m->interface_table_count = mark->interface_tables;
    m->table_read_count = mark->table_reads;
    m->table_write_count = mark->table_writes;
    m->generic_copy_count = mark->generic_copies;
    m->generic_count = mark->generics;
    m->c_declaration_count = mark->c_declarations;
}

struct ir_vtype ir_scalar(enum ir_type type)
{
    struct ir_vtype v;

    v.type = type;
    v.agg = IR_NO_AGG;
    return v;
}

struct ir_vtype ir_aggregate(uint32_t agg)
{
    struct ir_vtype v;

    v.type = IR_AGG;
    v.agg = agg;
    return v;
}

uint32_t ir_index(size_t count)
{
    if (count >= UINT32_MAX) {
        alloc_out_of_memory();
    }
    return (uint32_t)count;
}

bool ir_is_copy_name(const char *name)
{
    return strchr(name, '<') != NULL;
}

uint64_t ir_hash_bytes(uint64_t h, const char *bytes, size_t length)
{
    size_t i;

    for (i = 0; i < length; i++) {
        h = (h ^ (unsigned char)bytes[i]) * 0x100000001b3u;
    }
    return h;
}

uint64_t ir_hash_name(const char *module, const char *name)
{
    static const char separator[1] = {'\xff'};
    uint64_t h = IR_HASH_START;

    if (module != NULL) {
        h = ir_hash_bytes(h, module, strlen(module));
    }
    h = ir_hash_bytes(h, separator, sizeof separator);
    return ir_hash_bytes(h, name, strlen(name));
}

uint32_t ir_agg_find(const struct ir_module *m, const char *name)
{
    size_t i;

    for (i = 0; i < m->agg_count; i++) {
        if (strcmp(m->aggs[i]->name, name) == 0) {
            return ir_index(i);
        }
    }
    return IR_NO_AGG;
}

/* Whether two modules of aggregates are one, a NULL one as no module. */
static bool same_module(const char *a, const char *b)
{
    return strcmp(a != NULL ? a : "", b != NULL ? b : "") == 0;
}

uint32_t ir_agg_find_of(const struct ir_module *m, const char *name,
                        const char *module)
{
    size_t i;

    for (i = 0; i < m->agg_count; i++) {
        if (strcmp(m->aggs[i]->name, name) == 0 &&
            same_module(m->aggs[i]->module, module)) {
            return ir_index(i);
        }
    }
    return IR_NO_AGG;
}

/* DESIGN: an aggregate is identified by its name and the module that
   declares its type. A struct name carries its module, and an array name
   its length expression, so two entries with one name and one module
   describe the same type. */
static uint32_t add_agg(struct ir_module *m, const struct ir_aggtype *key,
                        const struct ir_field *fields, size_t count)
{
    uint32_t found = ir_agg_find_of(m, key->name, key->module);
    struct ir_aggtype *t;
    size_t i;

    if (found != IR_NO_AGG) {
        return found;
    }
    t = arena_alloc(m->arena, sizeof *t);
    *t = *key;
    t->name = keep(m->arena, key->name);
    t->module = keep(m->arena, key->module);
    t->length_text = keep(m->arena, key->length_text);
    t->fields = arena_alloc(m->arena,
                            alloc_product(count + 1, sizeof *t->fields));
    for (i = 0; i < count; i++) {
        t->fields[i] = fields[i];
        t->fields[i].name = keep(m->arena, fields[i].name);
    }
    t->field_count = count;
    m->aggs = alloc_grow(m->aggs, &m->agg_capacity, m->agg_count,
                         sizeof *m->aggs);
    m->aggs[m->agg_count] = t;
    return ir_index(m->agg_count++);
}

uint32_t ir_file_add(struct ir_module *m, const char *path)
{
    size_t i;

    for (i = 0; i < m->file_count; i++) {
        if (strcmp(m->files[i], path) == 0) {
            return ir_index(i);
        }
    }
    m->files = alloc_grow(m->files, &m->file_capacity, m->file_count,
                    sizeof *m->files);
    m->files[m->file_count] = keep(m->arena, path);
    return ir_index(m->file_count++);
}

uint32_t ir_agg_add(struct ir_module *m, const struct ir_aggtype *key)
{
    return add_agg(m, key, key->fields, key->field_count);
}

uint32_t ir_struct_add(struct ir_module *m, enum ir_agg_kind kind,
                       const char *name, const struct ir_field *fields,
                       size_t count, bool packed, uint64_t align)
{
    struct ir_aggtype key;

    memset(&key, 0, sizeof key);
    key.kind = kind;
    key.name = name;
    key.packed = packed;
    key.align = align;
    return add_agg(m, &key, fields, count);
}

uint32_t ir_array_add(struct ir_module *m, const char *name,
                      struct ir_vtype element, uint32_t length,
                      const char *length_text)
{
    struct ir_aggtype key;
    struct ir_field field;

    memset(&key, 0, sizeof key);
    memset(&field, 0, sizeof field);
    key.kind = IR_AGG_ARRAY;
    key.name = name;
    key.length = length;
    key.length_text = length_text;
    field.type = element;
    return add_agg(m, &key, &field, 1);
}

uint32_t ir_array_of(struct ir_module *m, const char *element_name,
                     struct ir_vtype element, size_t n)
{
    struct text name = {0};
    char digits[24];
    uint32_t agg;

    text_appendf(&name, "[%zu]%s", n, element_name);
    agg = ir_agg_find(m, text_cstr(&name));
    if (agg == IR_NO_AGG) {
        text_format(digits, sizeof digits, "%zu", n);
        agg = ir_array_add(m, text_cstr(&name), element,
                           ir_sym_int(m, IR_I64, (uint64_t)n), digits);
    }
    text_free(&name);
    return agg;
}

static uint32_t add_sym(struct ir_module *m, const struct ir_sym *key)
{
    size_t i;

    for (i = 0; i < m->sym_count; i++) {
        const struct ir_sym *s = &m->syms[i];
        if (s->kind == key->kind && s->type == key->type &&
            s->value == key->value && s->of.type == key->of.type &&
            s->of.agg == key->of.agg && s->field == key->field &&
            s->op == key->op && s->a == key->a && s->b == key->b) {
            return ir_index(i);
        }
    }
    m->syms = alloc_grow(m->syms, &m->sym_capacity, m->sym_count,
                         sizeof *m->syms);
    m->syms[m->sym_count] = *key;
    return ir_index(m->sym_count++);
}

static struct ir_sym sym_key(enum ir_sym_kind kind, enum ir_type type)
{
    struct ir_sym key;

    memset(&key, 0, sizeof key);
    key.kind = kind;
    key.type = type;
    key.of = ir_scalar(IR_VOID);
    key.a = IR_NO_AGG;
    key.b = IR_NO_AGG;
    return key;
}

uint32_t ir_sym_int(struct ir_module *m, enum ir_type type, uint64_t value)
{
    struct ir_sym key = sym_key(IR_SYM_INT, type);

    key.value = ir_int_op(type, value).as.integer;
    return add_sym(m, &key);
}

uint32_t ir_sym_size_of(struct ir_module *m, struct ir_vtype of)
{
    struct ir_sym key = sym_key(IR_SYM_SIZE_OF, IR_I64);

    key.of = of;
    return add_sym(m, &key);
}

uint32_t ir_sym_offset_of(struct ir_module *m, uint32_t agg, uint32_t field)
{
    struct ir_sym key = sym_key(IR_SYM_OFFSET_OF, IR_I64);

    key.of = ir_aggregate(agg);
    key.field = field;
    return add_sym(m, &key);
}

uint32_t ir_sym_op(struct ir_module *m, enum ir_op op, enum ir_type type,
                   uint32_t a, uint32_t b)
{
    struct ir_sym key = sym_key(IR_SYM_OP, type);

    key.op = (int)op;
    key.a = a;
    key.b = b;
    return add_sym(m, &key);
}

struct ir_operand ir_sym_operand(const struct ir_module *m, uint32_t sym)
{
    struct ir_operand o = {IR_SYM, IR_VOID, {0}};
    const struct ir_sym *s = &m->syms[sym];

    if (s->kind == IR_SYM_INT) {
        return ir_int_op(s->type, s->value);
    }
    o.type = s->type;
    o.as.index = sym;
    return o;
}

static struct ir_function *new_function(struct ir_module *m,
                                        const char *module, const char *name,
                                        enum ir_type result)
{
    struct ir_function *f = arena_alloc(m->arena, sizeof *f);

    m->functions = alloc_grow(m->functions, &m->function_capacity,
                        m->function_count, sizeof *m->functions);
    f->index = ir_index(m->function_count);
    f->file = IR_NO_INDEX;
    f->module = keep(m->arena, module);
    f->name = keep(m->arena, name);
    f->result = result;
    f->result_agg = IR_NO_AGG;
    m->functions[m->function_count++] = f;
    return f;
}

bool ir_in_unit(const char *module, const char *unit, const char *entry)
{
    return unit != NULL ? strcmp(unit, entry) == 0
                        : module != NULL && strcmp(module, entry) == 0;
}

bool ir_is_main_of(const struct ir_function *f, const char *module)
{
    return !f->is_extern && f->module != NULL &&
           ir_in_unit(f->module, f->unit, module) &&
           strcmp(f->name, "main") == 0;
}

bool ir_is_patterns_start(const struct ir_function *f)
{
    return !f->is_extern && f->module != NULL &&
           strcmp(f->name, IR_PATTERNS_START) == 0;
}

struct ir_function *ir_function_add(struct ir_module *m, const char *module,
                                    const char *name, enum ir_type result,
                                    uint32_t result_agg)
{
    struct ir_function *f = new_function(m, module, name, result);
    f->result_agg = result_agg;
    return f;
}

struct ir_function *ir_extern_add(struct ir_module *m, const char *name,
                                  enum ir_type result, bool variadic)
{
    struct ir_function *f = new_function(m, NULL, name, result);
    f->is_extern = true;
    f->variadic = variadic;
    return f;
}

struct ir_function *ir_c_declaration_add(struct ir_module *m,
                                         const char *module, const char *name,
                                         enum ir_type result,
                                         uint32_t result_agg, bool variadic)
{
    struct ir_function *f = arena_alloc(m->arena, sizeof *f);

    m->c_declarations =
        alloc_grow(m->c_declarations, &m->c_declaration_capacity,
                   m->c_declaration_count, sizeof *m->c_declarations);
    m->c_declarations[m->c_declaration_count++] = f;
    f->module = keep(m->arena, module);
    f->name = keep(m->arena, name);
    f->result = result;
    f->result_agg = result_agg;
    f->is_extern = true;
    f->variadic = variadic;
    return f;
}

struct ir_function *ir_declare_add(struct ir_module *m, const char *module,
                                   const char *name, enum ir_type result,
                                   uint32_t result_agg)
{
    struct ir_function *f = new_function(m, module, name, result);
    f->result_agg = result_agg;
    f->is_extern = true;
    return f;
}

uint32_t ir_temp(struct ir_function *f, enum ir_type type)
{
    /* A temporary is a 32-bit index, and IR_NO_RESULT is the last one. */
    if (f->temp_count >= IR_NO_RESULT - 1) {
        alloc_out_of_memory();
    }
    f->temps = alloc_grow(f->temps, &f->temp_capacity, f->temp_count,
                          sizeof *f->temps);
    f->temps[f->temp_count] = type;
    return f->temp_count++;
}

uint32_t ir_param_add(struct ir_function *f, enum ir_type type, uint32_t agg)
{
    struct ir_param *p;

    f->params = alloc_grow(f->params, &f->param_capacity, f->param_count,
                     sizeof *f->params);
    p = &f->params[f->param_count++];
    p->type = type;
    p->ext = IR_EXT_NONE;
    p->agg = agg;
    p->nonnull = false;
    p->deref_size = IR_NO_INDEX;
    p->temp = f->is_extern ? IR_NO_RESULT
                           : ir_temp(f, type == IR_AGG ? IR_PTR : type);
    return p->temp;
}

struct ir_block *ir_block_add(struct ir_function *f)
{
    struct ir_block *b = alloc_zeroed(1, sizeof *b);

    f->blocks = alloc_grow(f->blocks, &f->block_capacity, f->block_count,
                     sizeof *f->blocks);
    b->index = ir_index(f->block_count);
    f->blocks[f->block_count++] = b;
    return b;
}

struct ir_global *ir_global_add(struct ir_module *m, const char *module,
                                const char *name, const uint8_t *bytes,
                                uint64_t size, uint64_t align)
{
    struct ir_global *g = arena_alloc(m->arena, sizeof *g);

    memset(g, 0, sizeof *g);
    m->globals = alloc_grow(m->globals, &m->global_capacity, m->global_count,
                      sizeof *m->globals);
    g->index = ir_index(m->global_count);
    g->module = keep(m->arena, module);
    g->name = keep(m->arena, name);
    g->bytes = arena_alloc(m->arena, size == 0 ? 1 : size);
    if (size > 0) {
        memcpy(g->bytes, bytes, size);
    }
    g->size = size;
    g->align = align;
    m->globals[m->global_count++] = g;
    return g;
}

struct ir_global *ir_global_add_value(struct ir_module *m, const char *module,
                                      const char *name,
                                      struct ir_const *value)
{
    struct ir_global *g = ir_global_add(m, module, name, NULL, 0, 0);

    g->bytes = NULL;
    g->value = value;
    return g;
}

struct ir_class *ir_class_add(struct ir_module *m, const char *module,
                              const char *name)
{
    struct ir_class *c = arena_alloc(m->arena, sizeof *c);

    memset(c, 0, sizeof *c);
    m->classes = alloc_grow(m->classes, &m->class_capacity, m->class_count,
                      sizeof *m->classes);
    c->module = keep(m->arena, module);
    c->name = keep(m->arena, name);
    c->descriptor = IR_NO_INDEX;
    c->base = IR_NO_INDEX;
    c->table = IR_NO_INDEX;
    c->agg = IR_NO_AGG;
    m->classes[m->class_count++] = c;
    return c;
}

void ir_interface_table_add(struct ir_module *m, uint32_t interface,
                            uint32_t table)
{
    struct ir_interface_table *grown =
        alloc_resize(m->interface_tables, m->interface_table_count + 1,
                     sizeof *grown);

    m->interface_tables = grown;
    grown[m->interface_table_count].interface = interface;
    grown[m->interface_table_count].table = table;
    m->interface_table_count++;
}

void ir_table_read_add(struct ir_module *m, const char *module,
                       const char *class_name, const char *function,
                       uint32_t params, uint32_t slot, const char *signature)
{
    struct ir_table_read *grown;
    struct ir_table_read *r;
    size_t i;

    for (i = 0; i < m->table_read_count; i++) {
        r = &m->table_reads[i];
        if (r->slot == slot && r->params == params &&
            strcmp(r->module, module) == 0 &&
            strcmp(r->class_name, class_name) == 0 &&
            strcmp(r->function, function) == 0) {
            return;
        }
    }
    grown = alloc_resize(m->table_reads, m->table_read_count + 1,
                         sizeof *grown);
    m->table_reads = grown;
    r = &m->table_reads[m->table_read_count++];
    r->module = keep(m->arena, module);
    r->class_name = keep(m->arena, class_name);
    r->function = keep(m->arena, function);
    r->params = params;
    r->slot = slot;
    r->signature = keep(m->arena, signature);
}

void ir_table_write_add(struct ir_module *m, const char *class_name,
                        const char *module, const char *base,
                        const char *chain, const struct ir_table_slot *slots, size_t count)
{
    struct ir_table_write *grown;
    struct ir_table_write *w;
    size_t i;

    for (i = 0; i < m->table_write_count; i++) {
        w = &m->table_writes[i];
        if (strcmp(w->class_name, class_name) == 0 &&
            strcmp(w->module, module) == 0 && strcmp(w->base, base) == 0) {
            return;
        }
    }
    grown = alloc_resize(m->table_writes, m->table_write_count + 1,
                         sizeof *grown);
    m->table_writes = grown;
    w = &m->table_writes[m->table_write_count++];
    w->class_name = keep(m->arena, class_name);
    w->module = keep(m->arena, module);
    w->base = keep(m->arena, base);
    w->chain = keep(m->arena, chain);
    w->slots = arena_alloc(m->arena, (count + 1) * sizeof *w->slots);
    w->slot_count = count;
    for (i = 0; i < count; i++) {
        w->slots[i].function = keep(m->arena, slots[i].function);
        w->slots[i].params = slots[i].params;
        w->slots[i].signature = keep(m->arena, slots[i].signature);
    }
}

void ir_generic_copy_add(struct ir_module *m, const char *module,
                         const char *name, enum ir_record_kind kind,
                         uint32_t param, uint64_t digest)
{
    struct ir_generic_copy *grown;
    struct ir_generic_copy *c;
    size_t i;

    for (i = 0; i < m->generic_copy_count; i++) {
        c = &m->generic_copies[i];
        if (c->kind == kind && c->param == param &&
            strcmp(c->module, module) == 0 && strcmp(c->name, name) == 0) {
            return;
        }
    }
    grown = alloc_resize(m->generic_copies, m->generic_copy_count + 1,
                         sizeof *grown);
    m->generic_copies = grown;
    c = &m->generic_copies[m->generic_copy_count++];
    c->module = keep(m->arena, module);
    c->name = keep(m->arena, name);
    c->kind = kind;
    c->param = param;
    c->digest = digest;
}

void ir_generic_add(struct ir_module *m, const char *module,
                    const char *name, size_t length, uint64_t digest)
{
    struct ir_generic *g;
    char *copy = arena_alloc(m->arena, length + 1);

    memcpy(copy, name, length);
    copy[length] = '\0';
    m->generics = alloc_grow(m->generics, &m->generic_capacity,
                             m->generic_count, sizeof *m->generics);
    g = &m->generics[m->generic_count++];
    g->module = keep(m->arena, module);
    g->name = copy;
    g->digest = digest;
}

/* The digest of the generic that name of module is a copy of, or 0. The
   name of a copy is that of its generic and its arguments in `<>`. What
   stands before the first `<` of any other name is no generic, as in
   `Low.Sized<int>.table`, a table of the class `Low`. */
static uint64_t digest_of(const struct ir_module *m, const char *module,
                          const char *name)
{
    size_t i;

    if (module == NULL || !ir_is_copy_name(name)) {
        return 0;
    }
    for (i = 0; i < m->generic_count; i++) {
        const struct ir_generic *g = &m->generics[i];
        size_t n = strlen(g->name);
        if (strncmp(name, g->name, n) == 0 && name[n] == '<' &&
            strcmp(module, g->module) == 0) {
            return g->digest;
        }
    }
    return 0;
}

void ir_digest_copies(struct ir_module *m)
{
    size_t i;

    for (i = 0; i < m->function_count; i++) {
        struct ir_function *f = m->functions[i];
        f->digest = digest_of(m, f->module, f->name);
    }
    for (i = 0; i < m->global_count; i++) {
        struct ir_global *g = m->globals[i];
        g->digest = digest_of(m, g->module, g->name);
    }
}

struct ir_const *ir_const_agg(struct ir_module *m, struct ir_vtype type,
                              size_t count)
{
    struct ir_const *c = arena_alloc(m->arena, sizeof *c);

    c->kind = IR_CONST_AGG;
    c->type = type;
    c->item_count = count;
    if (count > SIZE_MAX / sizeof *c->items) {
        alloc_out_of_memory();
    }
    c->items = arena_alloc(m->arena, (count == 0 ? 1 : count) *
                                     sizeof *c->items);
    return c;
}

struct ir_const *ir_const_int(struct ir_module *m, enum ir_type type,
                              uint64_t integer)
{
    struct ir_const *c = arena_alloc(m->arena, sizeof *c);

    c->kind = IR_CONST_INT;
    c->scalar = type;
    c->integer = integer;
    return c;
}

bool ir_const_equal(const struct ir_const *a, const struct ir_const *b)
{
    size_t i;

    if (a == NULL || b == NULL) {
        return a == b;
    }
    if (a->kind != b->kind || a->scalar != b->scalar) {
        return false;
    }
    switch (a->kind) {
    case IR_CONST_NONE:
        return true;
    case IR_CONST_INT:
        return a->integer == b->integer;
    case IR_CONST_FLOAT:
        /* The bits, so that 0.0 and -0.0 are two constants. */
        return memcmp(&a->floating, &b->floating, sizeof a->floating) == 0;
    case IR_CONST_SYM:
        return a->sym == b->sym;
    case IR_CONST_ADDR:
    case IR_CONST_FUNC:
        return a->global == b->global;
    default: /* IR_CONST_AGG */
        if (a->type.agg != b->type.agg || a->item_count != b->item_count) {
            return false;
        }
        for (i = 0; i < a->item_count; i++) {
            if (!ir_const_equal(&a->items[i], &b->items[i])) {
                return false;
            }
        }
        return true;
    }
}

bool ir_same_scalar(const struct ir_operand *a, const struct ir_operand *b)
{
    switch (a->kind) {
    case IR_NONE:
        return true;
    case IR_TEMP:
        return a->as.temp == b->as.temp;
    case IR_INT:
        return a->as.integer == b->as.integer;
    case IR_FLOAT:
        return memcmp(&a->as.floating, &b->as.floating,
                      sizeof a->as.floating) == 0;
    default:
        return false;
    }
}

static void add_reloc(struct ir_module *m, struct ir_global *g,
                      uint64_t offset, uint32_t target, bool fn)
{
    struct ir_reloc *relocs = g->relocs;

    /* The arena keeps every list it gave out, so the list doubles and
       the copies it leaves behind add up to less than its length. */
    if (g->reloc_count == g->reloc_capacity) {
        size_t capacity =
            g->reloc_capacity == 0 ? 4 : alloc_product(g->reloc_capacity, 2);
        relocs =
            arena_alloc(m->arena, alloc_product(capacity, sizeof *relocs));
        if (g->reloc_count > 0) {
            memcpy(relocs, g->relocs, g->reloc_count * sizeof *relocs);
        }
        g->relocs = relocs;
        g->reloc_capacity = capacity;
    }
    relocs[g->reloc_count].offset = offset;
    relocs[g->reloc_count].global = target;
    relocs[g->reloc_count].fn = fn;
    g->reloc_count++;
}

void ir_global_reloc(struct ir_module *m, struct ir_global *g,
                     uint64_t offset, uint32_t target)
{
    add_reloc(m, g, offset, target, false);
}

/* The address of a function, which a class table holds one of per public
   function of its chain. */
void ir_global_reloc_fn(struct ir_module *m, struct ir_global *g,
                        uint64_t offset, uint32_t function)
{
    add_reloc(m, g, offset, function, true);
}

struct ir_operand ir_temp_op(const struct ir_function *f, uint32_t temp)
{
    struct ir_operand o = {IR_TEMP, IR_VOID, {0}};
    o.type = f->temps[temp];
    o.as.temp = temp;
    return o;
}

/* An integer constant keeps only the bits of its type, so that equal
   values have equal operands. */
struct ir_operand ir_int_op(enum ir_type type, uint64_t value)
{
    struct ir_operand o = {IR_INT, IR_VOID, {0}};
    o.type = type;
    switch (type) {
    case IR_I8:
        value &= 0xff;
        break;
    case IR_I16:
        value &= 0xffff;
        break;
    case IR_I32:
        value &= 0xffffffff;
        break;
    default:
        break;
    }
    o.as.integer = value;
    return o;
}

struct ir_operand ir_float_op(enum ir_type type, double value)
{
    struct ir_operand o = {IR_FLOAT, IR_VOID, {0}};
    o.type = type;
    o.as.floating = value;
    return o;
}

static struct ir_operand ir_block_op(const struct ir_block *b)
{
    struct ir_operand o = {IR_BLOCK, IR_VOID, {0}};
    o.as.index = b->index;
    return o;
}

struct ir_operand ir_func_op(const struct ir_function *f)
{
    struct ir_operand o = {IR_FUNC, IR_PTR, {0}};
    o.as.index = f->index;
    return o;
}

struct ir_operand ir_global_op(const struct ir_global *g)
{
    struct ir_operand o = {IR_GLOBAL, IR_PTR, {0}};
    o.as.index = g->index;
    return o;
}

/* Append an instruction of f to b and give it the line that f stands on.
   f is NULL for a copy of an instruction that carries its own line. */
static struct ir_inst *append(const struct ir_function *f,
                              struct ir_block *b, enum ir_op op,
                              enum ir_type type, uint32_t result)
{
    struct ir_inst *inst;

    b->insts = alloc_grow(b->insts, &b->capacity, b->count, sizeof *b->insts);
    inst = &b->insts[b->count++];
    memset(inst, 0, sizeof *inst);
    inst->of = ir_scalar(IR_VOID);
    inst->op = op;
    inst->type = type;
    inst->result = result;
    inst->line = f != NULL ? f->at_line : 0;
    return inst;
}

void ir_inst_add(struct ir_block *b, const struct ir_inst *inst)
{
    struct ir_inst *copy = append(NULL, b, inst->op, inst->type,
                                  inst->result);

    *copy = *inst;
    copy->args = NULL;
    if (inst->arg_count > 0) {
        copy->args = alloc_zeroed(inst->arg_count, sizeof *copy->args);
        memcpy(copy->args, inst->args, inst->arg_count * sizeof *copy->args);
    }
}

uint32_t ir_binary(struct ir_function *f, struct ir_block *b, enum ir_op op,
                   enum ir_type type, struct ir_operand x,
                   struct ir_operand y)
{
    uint32_t result = ir_temp(f, type);
    struct ir_inst *inst = append(f, b, op, type, result);

    inst->a = x;
    inst->b = y;
    return result;
}

uint32_t ir_unary(struct ir_function *f, struct ir_block *b, enum ir_op op,
                  enum ir_type type, struct ir_operand x)
{
    uint32_t result = ir_temp(f, type);
    append(f, b, op, type, result)->a = x;
    return result;
}

void ir_assign(struct ir_function *f, struct ir_block *b, uint32_t dst,
               struct ir_operand src)
{
    append(f, b, IR_COPY, f->temps[dst], dst)->a = src;
}

/* A cleared instruction inserted in the entry block after the slots
   already there. */
static struct ir_inst *after_entry_slots(struct ir_function *f)
{
    struct ir_block *b = f->blocks[0];
    size_t at = 0;
    struct ir_inst *inst;

    while (at < b->count && b->insts[at].op == IR_SLOT) {
        at++;
    }
    b->insts = alloc_grow(b->insts, &b->capacity, b->count, sizeof *b->insts);
    memmove(&b->insts[at + 1], &b->insts[at],
            (b->count - at) * sizeof *b->insts);
    b->count++;
    inst = &b->insts[at];
    memset(inst, 0, sizeof *inst);
    return inst;
}

uint32_t ir_entry_slot(struct ir_function *f, struct ir_vtype of)
{
    uint32_t result = ir_temp(f, IR_PTR);
    struct ir_inst *inst = after_entry_slots(f);

    inst->op = IR_SLOT;
    inst->type = IR_PTR;
    inst->result = result;
    inst->of = of;
    return result;
}

uint32_t ir_slot(struct ir_function *f, struct ir_block *b,
                 struct ir_vtype of)
{
    uint32_t result = ir_temp(f, IR_PTR);

    append(f, b, IR_SLOT, IR_PTR, result)->of = of;
    return result;
}

uint32_t ir_load(struct ir_function *f, struct ir_block *b, enum ir_type type,
                 struct ir_operand pointer)
{
    uint32_t result = ir_temp(f, type);
    append(f, b, IR_LOAD, type, result)->a = pointer;
    return result;
}

uint32_t ir_entry_zero_slot(struct ir_function *f)
{
    uint32_t slot = ir_entry_slot(f, ir_scalar(IR_PTR));
    struct ir_inst *inst = after_entry_slots(f);

    inst->of = ir_scalar(IR_VOID);
    inst->op = IR_STORE;
    inst->type = IR_PTR;
    inst->result = IR_NO_RESULT;
    inst->a = ir_int_op(IR_PTR, 0);
    inst->b = ir_temp_op(f, slot);
    return slot;
}

void ir_store(struct ir_function *f, struct ir_block *b, enum ir_type type,
              struct ir_operand value, struct ir_operand pointer)
{
    struct ir_inst *inst = append(f, b, IR_STORE, type, IR_NO_RESULT);

    inst->a = value;
    inst->b = pointer;
}

uint32_t ir_load_access(struct ir_function *f, struct ir_block *b,
                        struct ir_operand pointer, enum ir_access access)
{
    uint32_t result = ir_load(f, b, IR_PTR, pointer);

    b->insts[b->count - 1].field = (uint32_t)access;
    return result;
}

void ir_store_access(struct ir_function *f, struct ir_block *b,
                     struct ir_operand value, struct ir_operand pointer,
                     enum ir_access access)
{
    ir_store(f, b, IR_PTR, value, pointer);
    b->insts[b->count - 1].field = (uint32_t)access;
}

uint32_t ir_ptradd(struct ir_function *f, struct ir_block *b,
                   struct ir_operand pointer, struct ir_operand offset)
{
    return ir_binary(f, b, IR_PTRADD, IR_PTR, pointer, offset);
}

uint32_t ir_binary_wrap(struct ir_function *f, struct ir_block *b,
                        enum ir_op op, enum ir_type type, struct ir_operand x,
                        struct ir_operand y, unsigned wrap)
{
    uint32_t result = ir_binary(f, b, op, type, x, y);

    b->insts[b->count - 1].field = wrap;
    return result;
}

uint32_t ir_ptradd_inbounds(struct ir_function *f, struct ir_block *b,
                            struct ir_operand pointer,
                            struct ir_operand offset)
{
    uint32_t result = ir_ptradd(f, b, pointer, offset);

    b->insts[b->count - 1].field = IR_INBOUNDS;
    return result;
}

void ir_type_access(struct ir_block *b, struct ir_vtype of, uint32_t member)
{
    b->insts[b->count - 1].of = of;
    b->insts[b->count - 1].member = member;
}

uint32_t ir_load_range(struct ir_function *f, struct ir_block *b,
                       enum ir_type type, struct ir_operand pointer,
                       uint64_t low, uint64_t high)
{
    uint32_t result = ir_load(f, b, type, pointer);

    b->insts[b->count - 1].b = ir_int_op(type, low);
    b->insts[b->count - 1].c = ir_int_op(type, high);
    return result;
}

void ir_lifetime(struct ir_function *f, struct ir_block *b, enum ir_op op,
                 struct ir_operand slot)
{
    append(f, b, op, IR_VOID, IR_NO_RESULT)->a = slot;
}

void ir_memcopy(struct ir_function *f, struct ir_block *b,
                struct ir_operand dst, struct ir_operand src,
                struct ir_vtype of)
{
    struct ir_inst *inst = append(f, b, IR_MEMCOPY, IR_VOID, IR_NO_RESULT);

    inst->a = dst;
    inst->b = src;
    inst->of = of;
}

uint32_t ir_addr(struct ir_function *f, struct ir_block *b,
                 struct ir_operand target)
{
    return ir_unary(f, b, IR_ADDR, IR_PTR, target);
}

uint32_t ir_bitload(struct ir_function *f, struct ir_block *b,
                    enum ir_type type, struct ir_operand pointer, uint32_t agg,
                    uint32_t field)
{
    uint32_t result = ir_temp(f, type);
    struct ir_inst *inst = append(f, b, IR_BITLOAD, type, result);

    inst->a = pointer;
    inst->of = ir_aggregate(agg);
    inst->field = field;
    return result;
}

void ir_bitstore(struct ir_function *f, struct ir_block *b, enum ir_type type,
                 struct ir_operand value, struct ir_operand pointer,
                 uint32_t agg, uint32_t field)
{
    struct ir_inst *inst = append(f, b, IR_BITSTORE, type, IR_NO_RESULT);

    inst->a = value;
    inst->b = pointer;
    inst->of = ir_aggregate(agg);
    inst->field = field;
}

uint32_t ir_call(struct ir_function *f, struct ir_block *b, enum ir_type type,
                 struct ir_operand callee, const struct ir_operand *args,
                 size_t arg_count)
{
    uint32_t result = type == IR_VOID ? IR_NO_RESULT
                                      : ir_temp(f, type == IR_AGG ? IR_PTR
                                                                  : type);
    struct ir_inst *inst = append(f, b, IR_CALL, type, result);

    inst->a = callee;
    inst->arg_count = arg_count;
    if (arg_count > 0) {
        inst->args = alloc_zeroed(arg_count, sizeof *inst->args);
        memcpy(inst->args, args, arg_count * sizeof *inst->args);
    }
    return result;
}

uint32_t ir_call_indirect(struct ir_function *f, struct ir_block *b,
                          enum ir_type type, struct ir_operand target,
                          const struct ir_function *signature,
                          const struct ir_operand *args, size_t arg_count)
{
    uint32_t result = ir_call(f, b, type, target, args, arg_count);

    b->insts[b->count - 1].b = ir_func_op(signature);
    return result;
}

void ir_jump(struct ir_function *f, struct ir_block *b,
             const struct ir_block *target)
{
    append(f, b, IR_JUMP, IR_VOID, IR_NO_RESULT)->a = ir_block_op(target);
}

void ir_branch(struct ir_function *f, struct ir_block *b,
               struct ir_operand cond, const struct ir_block *then_block,
               const struct ir_block *else_block)
{
    struct ir_inst *inst = append(f, b, IR_BRANCH, IR_VOID, IR_NO_RESULT);

    inst->a = cond;
    inst->b = ir_block_op(then_block);
    inst->c = ir_block_op(else_block);
}

void ir_branch_ov(struct ir_function *f, struct ir_block *b,
                  struct ir_operand value, const struct ir_block *then_block,
                  const struct ir_block *else_block)
{
    struct ir_inst *inst = append(f, b, IR_BRANCH_OV, IR_VOID, IR_NO_RESULT);

    inst->a = value;
    inst->b = ir_block_op(then_block);
    inst->c = ir_block_op(else_block);
}

void ir_ret(struct ir_function *f, struct ir_block *b, enum ir_type type,
            struct ir_operand value)
{
    append(f, b, IR_RET, type, IR_NO_RESULT)->a = value;
}

void ir_unreachable(struct ir_function *f, struct ir_block *b)
{
    append(f, b, IR_UNREACHABLE, IR_VOID, IR_NO_RESULT);
}

bool ir_has_c_name(const struct ir_function *f, const char *name)
{
    size_t i;

    if (!f->exported || f->module == NULL) {
        return false;
    }
    /* A function of a body is `T.f` here and `T_f` in C, as target_c_name
       writes it. */
    for (i = 0; f->name[i] != '\0'; i++) {
        if ((f->name[i] == '.' ? '_' : f->name[i]) != name[i]) {
            return false;
        }
    }
    return name[i] == '\0';
}

static bool same_c_type(const struct ir_module *m, struct ir_vtype a,
                        const struct ir_module *n, struct ir_vtype b);

/* Whether the symbolic values a of m and b of n are equal for every target. */
static bool same_sym(const struct ir_module *m, uint32_t a,
                     const struct ir_module *n, uint32_t b)
{
    const struct ir_sym *x = &m->syms[a];
    const struct ir_sym *y = &n->syms[b];

    if (m == n && a == b) {
        return true;
    }
    if (x->kind != y->kind) {
        return false;
    }
    switch (x->kind) {
    case IR_SYM_INT:
        return x->value == y->value;
    case IR_SYM_SIZE_OF:
        return same_c_type(m, x->of, n, y->of);
    case IR_SYM_OFFSET_OF:
        return x->field == y->field && same_c_type(m, x->of, n, y->of);
    default:
        return x->op == y->op && same_sym(m, x->a, n, y->a) &&
               (x->b == IR_NO_AGG || y->b == IR_NO_AGG
                    ? x->b == y->b
                    : same_sym(m, x->b, n, y->b));
    }
}

/* Whether C passes a value of type a of m as one of type b of n. Two structs
   of two modules are one type of C where their fields are, since no name of
   a tag reaches a call. */
static bool same_c_type(const struct ir_module *m, struct ir_vtype a,
                        const struct ir_module *n, struct ir_vtype b)
{
    const struct ir_aggtype *x;
    const struct ir_aggtype *y;
    size_t i;

    if (a.type != b.type) {
        return false;
    }
    if (a.type != IR_AGG || (m == n && a.agg == b.agg)) {
        return true;
    }
    x = m->aggs[a.agg];
    y = n->aggs[b.agg];
    if (x->kind != y->kind || x->field_count != y->field_count ||
        x->packed != y->packed || x->align != y->align ||
        (x->kind == IR_AGG_ARRAY && !same_sym(m, x->length, n, y->length))) {
        return false;
    }
    for (i = 0; i < x->field_count; i++) {
        if (x->fields[i].bits != y->fields[i].bits ||
            !same_c_type(m, x->fields[i].type, n, y->fields[i].type)) {
            return false;
        }
    }
    return true;
}

/* Whether a value of 8 or 16 bits extends in two ways. */
static bool other_extension(enum ir_type type, enum ir_ext a, enum ir_ext b)
{
    return (type == IR_I8 || type == IR_I16) && a != b;
}

/* DESIGN: the definition d of m and the declaration f of n are one function
   where C passes them alike, by R127 of "Rules of 2026-10-13": the IR type and the
   aggregate of the result and of every parameter, and the variadic mark. The
   IR holds no more of them, so a pointer agrees with every pointer, `i32`
   with `u32` and `bool` with `u8`. A value of 8 or 16 bits agrees in its sign
   as well, since the caller reads the bits above it. A caller of a function
   that never returns has no code after the call, so the definition never
   returns either. */
bool ir_same_c_function(const struct ir_module *m, const struct ir_function *d,
                        const struct ir_module *n, const struct ir_function *f,
                        char *what, size_t size)
{
    struct ir_vtype a = {d->result, d->result_agg};
    struct ir_vtype b = {f->result, f->result_agg};
    size_t i;

    if (!same_c_type(m, a, n, b) || (f->never_returns && !d->never_returns) ||
        other_extension(d->result, d->result_ext, f->result_ext)) {
        text_format(what, size, "another result");
        return false;
    }
    if (d->variadic != f->variadic || d->param_count != f->param_count) {
        text_format(what, size, "another number of parameters");
        return false;
    }
    for (i = 0; i < d->param_count; i++) {
        struct ir_vtype p = {d->params[i].type, d->params[i].agg};
        struct ir_vtype q = {f->params[i].type, f->params[i].agg};
        if (!same_c_type(m, p, n, q) ||
            other_extension(p.type, d->params[i].ext, f->params[i].ext)) {
            text_format(what, size, "another type of parameter %zu", i + 1);
            return false;
        }
    }
    return true;
}
