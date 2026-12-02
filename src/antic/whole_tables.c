/* The tables of the whole program that the runtime reads: the registry
   of classes, the default of the backtraces and the trampolines of
   reflection. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../rt/reflect.h"
#include "../rt/registry.h"
#include "alloc.h"
#include "reach.h"
#include "rt_abi.h"
#include "text.h"
#include "whole_parts.h"

/* The runtime functions that read the registry. */
static const char *const registry_readers[] = {
    REFLECT_NEW, RUNTIME_ROOT "deserialize"
};

bool whole_reads_registry(const struct ir_module *m, const struct ir_reach *r)
{
    size_t i;
    size_t k;

    for (i = 0; i < m->function_count; i++) {
        for (k = 0; k < sizeof registry_readers / sizeof *registry_readers;
             k++) {
            if (r->functions[i] && m->functions[i]->module == NULL &&
                strcmp(m->functions[i]->name, registry_readers[k]) == 0) {
                return true;
            }
        }
    }
    return false;
}


static void const_int(struct ir_const *c, enum ir_type type, uint64_t value)
{
    c->kind = IR_CONST_INT;
    c->scalar = type;
    c->integer = value;
}

static void const_addr(struct ir_const *c, uint32_t global)
{
    c->kind = IR_CONST_ADDR;
    c->scalar = IR_PTR;
    c->global = global;
}

/* The global that holds the bytes of a module path, one per module. */
static uint32_t module_text(struct ir_module *m, const char *module,
                            const char **seen, uint32_t *globals,
                            size_t *count)
{
    char name[TEXT_NAME_SIZE];
    size_t i;

    for (i = 0; i < *count; i++) {
        if (strcmp(seen[i], module) == 0) {
            return globals[i];
        }
    }
    text_format_name(name, sizeof name, "registry.%zu", *count);
    seen[*count] = module;
    globals[*count] = ir_global_add(m, RUNTIME_MODULE, name,
                                    (const uint8_t *)module,
                                    strlen(module) + 1, 1)->index;
    return globals[(*count)++];
}

/* DESIGN: the registry lists every class that `reflect.new` may build.
   That is each complete class that is not a singleton, with its
   descriptor, the function that prepares an object and the path of its
   module. The runtime reads it as `anti_rt_registry`. A program whose
   entries reach no reader of it gets none, so the classes it never names
   stay out of the link. `--no-reflect` drops the list and keeps an empty
   registry for a reader that remains. A library for C with the runtime
   bundled holds every file of the runtime, the readers among them. It
   gets an empty registry when nothing reads it. */
/* The list of the classes that `reflect.new` may build, as a global of
   an array of `anti.rt.Class`. Returns IR_NO_INDEX and 0 where the
   program lists none. */
static uint32_t write_class_list(struct ir_module *m, bool reflect,
                                 size_t *out_count)
{
    uint32_t class_agg = rt_record_agg(m, RT_RECORD_CLASS);
    size_t class_count = m->class_count;
    const char **seen = alloc_zeroed(class_count, sizeof *seen);
    uint32_t *texts = alloc_zeroed(class_count, sizeof *texts);
    struct ir_const *items =
        alloc_zeroed(class_count, sizeof *items);
    uint32_t list_global = IR_NO_INDEX;
    size_t modules = 0;
    size_t n = 0;
    size_t i;

    for (i = 0; reflect && i < class_count; i++) {
        const struct ir_class *c = m->classes[i];
        struct ir_const *item;
        if (c->table == IR_NO_INDEX || c->init == IR_NO_INDEX ||
            (c->flags & IR_CLASS_SINGLETON) != 0) {
            continue;
        }
        item = ir_const_agg(m, ir_aggregate(class_agg), RT_CLASS_ITEM_COUNT);
        const_addr(&item->items[RT_CLASS_DESCRIPTOR], c->descriptor);
        item->items[RT_CLASS_INIT].kind = IR_CONST_FUNC;
        item->items[RT_CLASS_INIT].scalar = IR_PTR;
        item->items[RT_CLASS_INIT].global = c->init;
        const_addr(&item->items[RT_CLASS_MODULE],
                   module_text(m, c->module, seen, texts, &modules));
        const_int(&item->items[RT_CLASS_MODULE_LENGTH], IR_I64, strlen(c->module));
        const_int(&item->items[RT_CLASS_FLAGS], IR_I64,
                  ((c->flags & IR_CLASS_ARGS) != 0 ? ANTI_CLASS_ARGS : 0) |
                      ((c->flags & IR_CLASS_REQUIRED) != 0
                           ? ANTI_CLASS_REQUIRED
                           : 0));
        items[n++] = *item;
    }
    if (n > 0) {
        uint32_t array = ir_array_of(m, rt_record_name(RT_RECORD_CLASS),
                                     ir_aggregate(class_agg), n);
        struct ir_const *list = ir_const_agg(m, ir_aggregate(array), n);
        memcpy(list->items, items, n * sizeof *items);
        list_global = ir_global_add_value(m, RUNTIME_MODULE, "registry.classes",
                                          list)->index;
    }
    free(seen);
    free(texts);
    free(items);
    *out_count = n;
    return list_global;
}

void whole_write_registry(struct ir_module *m, bool reflect)
{
    uint32_t registry_agg = rt_record_agg(m, RT_RECORD_REGISTRY);
    struct ir_const *value;
    struct ir_global *g;
    size_t n = 0;
    uint32_t list = write_class_list(m, reflect, &n);

    value = ir_const_agg(m, ir_aggregate(registry_agg), RT_REGISTRY_ITEM_COUNT);
    const_int(&value->items[RT_REGISTRY_COUNT], IR_I64, n);
    if (list != IR_NO_INDEX) {
        const_addr(&value->items[RT_REGISTRY_CLASSES], list);
    } else {
        const_int(&value->items[RT_REGISTRY_CLASSES], IR_PTR, 0);
    }
    g = ir_global_add_value(m, NULL, "anti_rt_registry", value);
    g->exported = true;
}

/* The runtime function that every `fail` asks whether backtraces are
   on. */
bool whole_asks_backtrace(const struct ir_module *m, const struct ir_reach *r)
{
    size_t i;

    for (i = 0; i < m->function_count; i++) {
        if (r->functions[i] && m->functions[i]->module == NULL &&
            strcmp(m->functions[i]->name, rt_name(RT_FN_BACKTRACE_ON)) ==
                0) {
            return true;
        }
    }
    return false;
}

/* DESIGN: backtraces are on in dev mode and off in release. The build
   of the program decides, whichever build wrote the library file of a
   `fail`. The pass writes the default as `anti_rt_backtrace_default`
   into a program that reaches the runtime's reader of it, as it writes
   the registry. A library for C with the runtime bundled holds that
   reader and gets the default of its own build. A dev build writes it
   whatever the reach says, for the reason the `dev` option gives. */
void whole_write_backtrace_default(struct ir_module *m, bool release)
{
    uint32_t agg = rt_record_agg(m, RT_RECORD_BACKTRACE_DEFAULT);
    struct ir_const *value =
        ir_const_agg(m, ir_aggregate(agg), RT_BACKTRACE_DEFAULT_ITEM_COUNT);
    struct ir_global *g;

    const_int(&value->items[RT_BACKTRACE_DEFAULT_ON], IR_I64, release ? 0 : 1);
    g = ir_global_add_value(m, NULL, "anti_rt_backtrace_default", value);
    g->exported = true;
}

/* One name of a signature. The type passes the value, the kind of
   reflect.Value carries it, and the Value holds it at the wide type. The
   kinds are enum anti_value_kind of src/rt/reflect.h, which the unit test
   reflect_contract compares with anti.reflect.ValueKind. id is the type
   id of enum anti_type of src/rt/object.h, which the record of a value
   of an enum holds for its base. */
struct value_type {
    const char *name;
    enum ir_type type;
    enum ir_ext ext;
    enum anti_value_kind kind;
    enum ir_type wide;
    enum anti_type id;
};

static const struct value_type value_types[] = {
    {"void", IR_VOID, IR_EXT_NONE, ANTI_VALUE_NONE, IR_VOID, ANTI_TYPE_NONE},
    {"bool", IR_I8, IR_EXT_ZERO, ANTI_VALUE_BOOL, IR_I8, ANTI_TYPE_BOOL},
    {"char", IR_I32, IR_EXT_NONE, ANTI_VALUE_CHAR, IR_I32, ANTI_TYPE_CHAR},
    {"i8", IR_I8, IR_EXT_SIGN, ANTI_VALUE_INT, IR_I64, ANTI_TYPE_I8},
    {"i16", IR_I16, IR_EXT_SIGN, ANTI_VALUE_INT, IR_I64, ANTI_TYPE_I16},
    {"i32", IR_I32, IR_EXT_NONE, ANTI_VALUE_INT, IR_I64, ANTI_TYPE_I32},
    {"i64", IR_I64, IR_EXT_NONE, ANTI_VALUE_INT, IR_I64, ANTI_TYPE_I64},
    {"u8", IR_I8, IR_EXT_ZERO, ANTI_VALUE_UINT, IR_I64, ANTI_TYPE_U8},
    {"u16", IR_I16, IR_EXT_ZERO, ANTI_VALUE_UINT, IR_I64, ANTI_TYPE_U16},
    {"u32", IR_I32, IR_EXT_NONE, ANTI_VALUE_UINT, IR_I64, ANTI_TYPE_U32},
    {"u64", IR_I64, IR_EXT_NONE, ANTI_VALUE_UINT, IR_I64, ANTI_TYPE_U64},
    {"f32", IR_F32, IR_EXT_NONE, ANTI_VALUE_FLOAT, IR_F64, ANTI_TYPE_F32},
    {"f64", IR_F64, IR_EXT_NONE, ANTI_VALUE_FLOAT, IR_F64, ANTI_TYPE_F64},
    {"str", IR_AGG, IR_EXT_NONE, ANTI_VALUE_STR, IR_AGG, ANTI_TYPE_STR},
    {"ptr", IR_PTR, IR_EXT_NONE, ANTI_VALUE_PTR, IR_PTR, ANTI_TYPE_PTR},
    /* The types of C whose width the target gives. The back end turns
       a conversion of one width into a copy. */
    {"c_long", IR_CLONG, IR_EXT_NONE, ANTI_VALUE_INT, IR_I64, ANTI_TYPE_CLONG},
    {"c_ulong", IR_CLONG, IR_EXT_NONE, ANTI_VALUE_UINT, IR_I64,
     ANTI_TYPE_CULONG},
    {"c_wchar", IR_CWCHAR, IR_EXT_NONE, ANTI_VALUE_UINT, IR_I64,
     ANTI_TYPE_CWCHAR},
};

/* The most names a signature holds: the result and the parameters. */
#define SIGNATURE_MAX 64

/* The names a descriptor of an enum takes, `enum.<qualified name>.descriptor`,
   as lower_desc.c writes them. */
#define ENUM_PREFIX "enum."
#define ENUM_SUFFIX ".descriptor"

/* An enum that a signature text names: its qualified name, the type its
   base passes as, and the field list of its descriptor, one record per
   value it declares. base is NULL for an enum without values, whose
   descriptor holds no list. */
struct enum_part {
    const char *name;
    size_t length;
    const struct value_type *base;
    const struct ir_const *values;
};

/* The type that the base of type id `id` passes as, or NULL. */
static const struct value_type *base_of(uint64_t id)
{
    size_t k;

    for (k = 0; k < sizeof value_types / sizeof *value_types; k++) {
        if ((value_types[k].kind == ANTI_VALUE_INT ||
             value_types[k].kind == ANTI_VALUE_UINT) &&
            (uint64_t)value_types[k].id == (id & 0xff)) {
            return &value_types[k];
        }
    }
    return NULL;
}

/* The enums of the program, read from the descriptors that its modules
   wrote, one per name, into out, which holds a slot per global. Returns
   the count. */
static size_t program_enums(const struct ir_module *m, struct enum_part *out)
{
    size_t prefix = strlen(ENUM_PREFIX);
    size_t suffix = strlen(ENUM_SUFFIX);
    size_t count = 0;
    size_t i;
    size_t k;

    for (i = 0; i < m->global_count; i++) {
        const struct ir_global *g = m->globals[i];
        size_t length = strlen(g->name);
        const struct ir_const *fields;
        struct enum_part *e;
        if (g->value == NULL || g->value->kind != IR_CONST_AGG ||
            g->value->item_count <= RT_DESCRIPTOR_FIELDS ||
            length <= prefix + suffix ||
            strncmp(g->name, ENUM_PREFIX, prefix) != 0 ||
            strcmp(g->name + length - suffix, ENUM_SUFFIX) != 0) {
            continue;
        }
        for (k = 0; k < count; k++) {
            if (out[k].length == length - prefix - suffix &&
                strncmp(out[k].name, g->name + prefix, out[k].length) == 0) {
                break;
            }
        }
        if (k < count) {
            continue;
        }
        e = &out[count++];
        e->name = g->name + prefix;
        e->length = length - prefix - suffix;
        e->base = NULL;
        e->values = NULL;
        fields = &g->value->items[RT_DESCRIPTOR_FIELDS];
        if (fields->kind == IR_CONST_ADDR &&
            m->globals[fields->global]->value != NULL &&
            m->globals[fields->global]->value->item_count > 0) {
            e->values = m->globals[fields->global]->value;
            e->base = base_of(e->values->items[0].items[RT_FIELD_TYPE].integer);
        }
    }
    return count;
}

/* The program's enums, for the parse of a signature text. */
struct enums {
    const struct enum_part *items;
    size_t count;
};

/* The names of the signature text from name `count` on, result first,
   into types and, for an enum, of. A name is a type a Value carries or
   the qualified name of an enum of the program, which holds dots of its
   own, so the parse tries each reading of a name and takes the first
   that reads the rest. Returns the count, or 0 for a text with a name
   that no Value carries. */
static size_t read_names(const char *text, const struct enums *enums,
                         const struct value_type **types,
                         const struct enum_part **of, size_t count)
{
    size_t k;

    if (count == SIGNATURE_MAX) {
        return 0;
    }
    for (k = 0; k < sizeof value_types / sizeof *value_types; k++) {
        size_t length = strlen(value_types[k].name);
        size_t n;
        if (strncmp(value_types[k].name, text, length) != 0 ||
            (text[length] != '.' && text[length] != '\0') ||
            (count > 0 && value_types[k].type == IR_VOID)) {
            continue;
        }
        types[count] = &value_types[k];
        of[count] = NULL;
        if (text[length] == '\0') {
            return count + 1;
        }
        n = read_names(text + length + 1, enums, types, of, count + 1);
        if (n > 0) {
            return n;
        }
    }
    for (k = 0; k < enums->count; k++) {
        const struct enum_part *e = &enums->items[k];
        size_t n;
        if (strncmp(e->name, text, e->length) != 0 ||
            (text[e->length] != '.' && text[e->length] != '\0')) {
            continue;
        }
        types[count] = e->base;
        of[count] = e;
        if (text[e->length] == '\0') {
            return count + 1;
        }
        n = read_names(text + e->length + 1, enums, types, of, count + 1);
        if (n > 0) {
            return n;
        }
    }
    return 0;
}

/* The argument of the type t passes, read from the payload of a Value at
   the pointer at. A str passes the address of its bytes in the Value. */
static struct ir_operand unpack(struct ir_function *f, struct ir_block *b,
                                const struct value_type *t,
                                struct ir_operand at)
{
    uint32_t wide;
    uint32_t narrow;

    if (t->type == IR_AGG) {
        return at;
    }
    wide = ir_load(f, b, t->wide, at);
    if (t->wide == t->type) {
        return ir_temp_op(f, wide);
    }
    narrow = ir_unary(f, b, t->kind == ANTI_VALUE_FLOAT ? IR_FTRUNC : IR_TRUNC,
                      t->type, ir_temp_op(f, wide));
    return ir_temp_op(f, narrow);
}

/* Store the result r, of the type t passes, into the payload of a Value
   at the pointer at. It is widened to the type the Value holds it at. */
static void pack(struct ir_function *f, struct ir_block *b,
                 const struct value_type *t, uint32_t str_agg,
                 struct ir_operand r, struct ir_operand at)
{
    enum ir_op op = t->kind == ANTI_VALUE_FLOAT ? IR_FEXT
                    : t->kind == ANTI_VALUE_INT ? IR_SEXT
                                           : IR_ZEXT;
    uint32_t wide;

    if (t->type == IR_AGG) {
        ir_memcopy(f, b, at, r, ir_aggregate(str_agg));
        return;
    }
    if (t->wide == t->type) {
        ir_store(f, b, t->type, r, at);
        return;
    }
    wide = ir_unary(f, b, op, t->wide, r);
    ir_store(f, b, t->wide, ir_temp_op(f, wide), at);
}

/* DESIGN: the trampoline of a text after `!`, of a function that may
   fail, passes a slot of its frame as the out pointer of the result and
   reads the error the entry returns. It gives 2 with the error as the
   pointer of the Value of the result where there is one, by 5 of
   "Answers of 2026-11-20" in docs/decisions.md. This is the call of the
   entry from block b of the trampoline f: the out pointer of the result
   after the args, then the result as a Value and 1, or the error as the
   pointer of the Value and 2. Returns the index of f. */
static uint32_t failing_call(struct ir_module *m, struct ir_function *f,
                             struct ir_block *b, const struct value_type *t,
                             uint32_t str_agg, uint32_t data,
                             struct ir_operand entry,
                             struct ir_function *signature,
                             struct ir_operand *args, size_t count,
                             struct ir_operand result)
{
    struct ir_block *done = ir_block_add(f);
    struct ir_block *failed = ir_block_add(f);
    struct ir_operand payload =
        ir_temp_op(f, ir_ptradd(f, b, result, ir_sym_operand(m, data)));
    struct ir_operand out = ir_int_op(IR_PTR, 0);
    struct ir_operand err;
    size_t n = count;

    if (t->type != IR_VOID) {
        out = ir_temp_op(f, ir_entry_slot(f, t->type == IR_AGG
                                                 ? ir_aggregate(str_agg)
                                                 : ir_scalar(t->type)));
        args[n++] = out;
    }
    err = ir_temp_op(f, ir_call_indirect(f, b, IR_PTR, entry, signature,
                                         args, n));
    ir_branch(f, b,
              ir_temp_op(f, ir_binary(f, b, IR_EQ, IR_I8, err,
                                      ir_int_op(IR_PTR, 0))),
              done, failed);
    ir_store(f, failed, IR_I8, ir_int_op(IR_I8, (uint64_t)ANTI_VALUE_PTR),
             result);
    ir_store(f, failed, IR_PTR, err, payload);
    ir_ret(f, failed, IR_I8, ir_int_op(IR_I8, 2));
    ir_store(f, done, IR_I8, ir_int_op(IR_I8, (uint64_t)t->kind), result);
    if (t->type == IR_AGG) {
        pack(f, done, t, str_agg, out, payload);
    } else if (t->type != IR_VOID) {
        pack(f, done, t, str_agg,
             ir_temp_op(f, ir_load(f, done, t->type, out)), payload);
    }
    ir_ret(f, done, IR_I8, ir_int_op(IR_I8, 1));
    return f->index;
}

/* Whether the argument at the pointer at, a Value of the enum e, holds
   a number that e declares, in block b of the trampoline f. The number
   is compared as the base holds it, after the narrowing that the call
   passes, as reflect.set compares a field of the enum. */
static struct ir_operand declared(struct ir_module *m, struct ir_function *f,
                                  struct ir_block *b, const struct enum_part *e,
                                  struct ir_operand at, uint32_t data)
{
    const struct value_type *t = e->base;
    uint32_t payload = ir_ptradd(f, b, at, ir_sym_operand(m, data));
    struct ir_operand n = unpack(f, b, t, ir_temp_op(f, payload));
    struct ir_operand ok = ir_int_op(IR_I8, 0);
    size_t i;

    if (t->type != IR_I64) {
        n = ir_temp_op(f, ir_unary(f, b,
                                   t->kind == ANTI_VALUE_INT ? IR_SEXT
                                                             : IR_ZEXT,
                                   IR_I64, n));
    }
    for (i = 0; i < e->values->item_count; i++) {
        uint64_t v = e->values->items[i].items[RT_FIELD_OWNED].integer;
        struct ir_operand is = ir_temp_op(
            f, ir_binary(f, b, IR_EQ, IR_I8, n, ir_int_op(IR_I64, v)));
        ok = i == 0 ? is : ir_temp_op(f, ir_binary(f, b, IR_OR, IR_I8, ok, is));
    }
    return ok;
}

/* Whether the names of a text hold an enum without values, which has no
   base to pass and declares no number. */
static bool holds_empty_enum(const struct enum_part *const *of, size_t count)
{
    size_t k;

    for (k = 0; k < count; k++) {
        if (of[k] != NULL && of[k]->base == NULL) {
            return true;
        }
    }
    return false;
}

/* DESIGN: a trampoline takes the entry of a table, the object, the
   Values of the arguments, their count and the Value of the result. It
   checks the count and the kind of every Value first, and gives 0 when
   one does not fit. An argument of an enum is checked against the values
   of the enum's descriptor as well, and a number that the enum does not
   declare gives 0, by 1 of "Answers of 2026-11-21" in docs/decisions.md.
   It then reads each argument at the type of its parameter, calls the
   entry, writes the result as a Value and gives 1. The layout of a
   Value is the aggregate of anti.reflect, so the IR holds no size. */
static uint32_t write_trampoline(struct ir_module *m, const char *text,
                                 const struct enums *enums,
                                 uint32_t value_agg, uint32_t str_agg)
{
    const struct value_type *types[SIGNATURE_MAX];
    const struct enum_part *of[SIGNATURE_MAX];
    struct ir_operand args[SIGNATURE_MAX + 1];
    struct ir_operand at[SIGNATURE_MAX];
    bool failing = text[0] == '!';
    size_t count = read_names(failing ? text + 1 : text, enums, types, of, 0);
    size_t params = count > 0 ? count - 1 : 0;
    uint32_t stride = ir_sym_size_of(m, ir_aggregate(value_agg));
    uint32_t data = ir_sym_offset_of(m, value_agg, 1);
    struct ir_function *signature;
    struct ir_function *f;
    struct ir_block *b;
    struct ir_block *fail;
    struct ir_block *call;
    struct ir_operand entry;
    struct ir_operand object;
    struct ir_operand values;
    struct ir_operand result;
    struct ir_operand bad;
    struct text name = {0};
    uint32_t r;
    uint32_t test;
    size_t k;

    if (count == 0) {
        return IR_NO_INDEX;
    }
    /* An enum without values declares no number, so the trampoline
       refuses every call, as `as` to it stops every value. */
    if (holds_empty_enum(of, count)) {
        text_appendf(&name, "trampoline.%s", text);
        f = ir_function_add(m, RUNTIME_MODULE, text_cstr(&name), IR_I8,
                            IR_NO_AGG);
        text_free(&name);
        ir_param_add(f, IR_PTR, IR_NO_AGG);
        ir_param_add(f, IR_PTR, IR_NO_AGG);
        ir_param_add(f, IR_PTR, IR_NO_AGG);
        ir_param_add(f, IR_I64, IR_NO_AGG);
        ir_param_add(f, IR_PTR, IR_NO_AGG);
        b = ir_block_add(f);
        ir_ret(f, b, IR_I8, ir_int_op(IR_I8, 0));
        return f->index;
    }
    text_appendf(&name, "signature.%s", text);
    signature = ir_declare_add(
        m, RUNTIME_MODULE, text_cstr(&name),
        failing ? IR_PTR : types[0]->type,
        !failing && types[0]->type == IR_AGG ? str_agg : IR_NO_AGG);
    ir_param_add(signature, IR_PTR, IR_NO_AGG);
    for (k = 1; k < count; k++) {
        ir_param_add(signature, types[k]->type,
                     types[k]->type == IR_AGG ? str_agg : IR_NO_AGG);
        signature->params[k].ext = types[k]->ext;
    }
    if (failing && types[0]->type != IR_VOID) {
        ir_param_add(signature, IR_PTR, IR_NO_AGG);
    }
    name.length = 0;
    text_appendf(&name, "trampoline.%s", text);
    f = ir_function_add(m, RUNTIME_MODULE, text_cstr(&name), IR_I8,
                        IR_NO_AGG);
    text_free(&name);
    entry = ir_temp_op(f, ir_param_add(f, IR_PTR, IR_NO_AGG));
    object = ir_temp_op(f, ir_param_add(f, IR_PTR, IR_NO_AGG));
    values = ir_temp_op(f, ir_param_add(f, IR_PTR, IR_NO_AGG));
    bad = ir_temp_op(f, ir_param_add(f, IR_I64, IR_NO_AGG));
    result = ir_temp_op(f, ir_param_add(f, IR_PTR, IR_NO_AGG));
    b = ir_block_add(f);
    fail = ir_block_add(f);
    ir_ret(f, fail, IR_I8, ir_int_op(IR_I8, 0));
    /* The count first, then the kind of each Value, its field 0. */
    test = ir_binary(f, b, IR_NE, IR_I8, bad, ir_int_op(IR_I64, params));
    bad = ir_temp_op(f, test);
    for (k = 0; k < params; k++) {
        struct ir_block *check = ir_block_add(f);
        uint32_t index = ir_sym_int(m, IR_I64, k);
        uint32_t offset = ir_sym_op(m, IR_MUL, IR_I64, stride, index);
        uint32_t kind;
        ir_branch(f, b, bad, fail, check);
        b = check;
        if (k == 0) {
            at[k] = values;
        } else {
            uint32_t moved =
                ir_ptradd(f, b, values, ir_sym_operand(m, offset));
            at[k] = ir_temp_op(f, moved);
        }
        kind = ir_load(f, b, IR_I8, at[k]);
        test = ir_binary(f, b, IR_NE, IR_I8, ir_temp_op(f, kind),
                         ir_int_op(IR_I8, (uint64_t)types[k + 1]->kind));
        bad = ir_temp_op(f, test);
        if (of[k + 1] != NULL) {
            struct ir_block *value = ir_block_add(f);
            struct ir_operand ok;
            ir_branch(f, b, bad, fail, value);
            b = value;
            ok = declared(m, f, b, of[k + 1], at[k], data);
            bad = ir_temp_op(f, ir_binary(f, b, IR_EQ, IR_I8, ok,
                                          ir_int_op(IR_I8, 0)));
        }
    }
    call = ir_block_add(f);
    ir_branch(f, b, bad, fail, call);
    b = call;
    args[0] = object;
    for (k = 0; k < params; k++) {
        uint32_t payload = ir_ptradd(f, b, at[k], ir_sym_operand(m, data));
        args[k + 1] = unpack(f, b, types[k + 1], ir_temp_op(f, payload));
    }
    if (failing) {
        return failing_call(m, f, b, types[0], str_agg, data, entry,
                            signature, args, count, result);
    }
    r = ir_call_indirect(f, b, types[0]->type, entry, signature, args,
                         count);
    ir_store(f, b, IR_I8, ir_int_op(IR_I8, (uint64_t)types[0]->kind), result);
    if (types[0]->type != IR_VOID) {
        uint32_t payload = ir_ptradd(f, b, result, ir_sym_operand(m, data));
        pack(f, b, types[0], str_agg, ir_temp_op(f, r),
             ir_temp_op(f, payload));
    }
    ir_ret(f, b, IR_I8, ir_int_op(IR_I8, 1));
    return f->index;
}

/* Whether the entries reach the runtime function of reflect.call. */
bool whole_calls_through_reflection(const struct ir_module *m,
                                    const struct ir_reach *r)
{
    size_t i;

    for (i = 0; i < m->function_count; i++) {
        if (r->functions[i] && m->functions[i]->module == NULL &&
            strcmp(m->functions[i]->name, REFLECT_CALL) == 0) {
            return true;
        }
    }
    return false;
}

/* The text of the signature of the function record item, or NULL. */
static const char *signature_of(const struct ir_module *m,
                                const struct ir_const *item)
{
    const struct ir_global *g;

    if (item->kind != IR_CONST_AGG ||
        item->item_count <= RT_FUNCTION_SIGNATURE ||
        item->items[RT_FUNCTION_SIGNATURE].kind != IR_CONST_ADDR) {
        return NULL;
    }
    g = m->globals[item->items[RT_FUNCTION_SIGNATURE].global];
    return g->bytes != NULL && g->size > 0 && g->bytes[g->size - 1] == 0
               ? (const char *)g->bytes
               : NULL;
}

/* The function list of the descriptor of the class record c, or NULL
   when it has none. */
static const struct ir_const *function_list(const struct ir_module *m,
                                            const struct ir_class *c)
{
    const struct ir_const *descriptor = m->globals[c->descriptor]->value;

    if (descriptor == NULL || descriptor->kind != IR_CONST_AGG ||
        descriptor->item_count <= RT_DESCRIPTOR_FUNCTIONS ||
        descriptor->items[RT_DESCRIPTOR_FUNCTIONS].kind != IR_CONST_ADDR) {
        return NULL;
    }
    return m->globals[descriptor->items[RT_DESCRIPTOR_FUNCTIONS].global]
        ->value;
}

/* Add each signature of the function list of the class record c to
   seen, once. */
static void add_signatures(const struct ir_module *m, const struct ir_class *c,
                           const char **seen, size_t *count, size_t max)
{
    const struct ir_const *list = function_list(m, c);
    size_t i;
    size_t k;

    for (i = 0; list != NULL && i < list->item_count; i++) {
        const char *text = signature_of(m, &list->items[i]);
        for (k = 0; text != NULL && k < *count; k++) {
            if (strcmp(seen[k], text) == 0) {
                break;
            }
        }
        if (text != NULL && k == *count && *count < max) {
            seen[(*count)++] = text;
        }
    }
}

/* DESIGN: the table of trampolines maps the text of each signature to
   its trampoline, and `reflect.call` looks the text of a function up in
   it. The pass writes it as `anti_rt_trampolines` when the program
   reaches the runtime's call, and empty for a bundled runtime.
   `--no-reflect` empties it along with the function lists. */
void whole_write_trampolines(struct ir_module *m, bool full)
{
    uint32_t item_agg = rt_record_agg(m, RT_RECORD_TRAMPOLINE);
    uint32_t table_agg = rt_record_agg(m, RT_RECORD_TRAMPOLINES);
    uint32_t value_agg = ir_agg_find(m, "anti.reflect.Value");
    uint32_t str_agg = ir_agg_find(m, "str");
    size_t max = 0;
    const char **seen;
    struct ir_const *items;
    struct ir_const *value;
    struct ir_global *g;
    struct enum_part *parts;
    struct enums enums;
    size_t count = 0;
    size_t n = 0;
    size_t i;

    /* The bound counts the items of each list, which lie in memory. The
       count of item 10 comes from a library file unchecked. */
    for (i = 0; i < m->class_count; i++) {
        const struct ir_const *list = function_list(m, m->classes[i]);
        size_t n_items = list != NULL ? list->item_count : 0;
        if (n_items > SIZE_MAX - max) {
            alloc_out_of_memory();
        }
        max += n_items;
    }
    seen = alloc_zeroed(max, sizeof *seen);
    items = alloc_zeroed(max, sizeof *items);
    parts = alloc_zeroed(m->global_count, sizeof *parts);
    enums.items = parts;
    enums.count = program_enums(m, parts);
    for (i = 0; full && value_agg != IR_NO_AGG && str_agg != IR_NO_AGG &&
                i < m->class_count;
         i++) {
        add_signatures(m, m->classes[i], seen, &count, max);
    }
    for (i = 0; i < count; i++) {
        char name[TEXT_NAME_SIZE];
        uint32_t function =
            write_trampoline(m, seen[i], &enums, value_agg, str_agg);
        struct ir_const *item;
        uint32_t text;
        if (function == IR_NO_INDEX) {
            continue;
        }
        text_format_name(name, sizeof name, "trampolines.%zu", n);
        text = ir_global_add(m, RUNTIME_MODULE, name, (const uint8_t *)seen[i],
                             strlen(seen[i]) + 1, 1)->index;
        item = ir_const_agg(m, ir_aggregate(item_agg),
                            RT_TRAMPOLINE_ITEM_COUNT);
        const_addr(&item->items[RT_TRAMPOLINE_SIGNATURE], text);
        const_int(&item->items[RT_TRAMPOLINE_SIGNATURE_LENGTH], IR_I64,
                  strlen(seen[i]));
        item->items[RT_TRAMPOLINE_CALL].kind = IR_CONST_FUNC;
        item->items[RT_TRAMPOLINE_CALL].scalar = IR_PTR;
        item->items[RT_TRAMPOLINE_CALL].global = function;
        items[n++] = *item;
    }
    value = ir_const_agg(m, ir_aggregate(table_agg),
                         RT_TRAMPOLINES_ITEM_COUNT);
    const_int(&value->items[RT_TRAMPOLINES_COUNT], IR_I64, n);
    if (n > 0) {
        struct ir_const *list;
        uint32_t array;
        array = ir_array_of(m, rt_record_name(RT_RECORD_TRAMPOLINE),
                            ir_aggregate(item_agg), n);
        list = ir_const_agg(m, ir_aggregate(array), n);
        memcpy(list->items, items, n * sizeof *items);
        const_addr(&value->items[RT_TRAMPOLINES_ITEMS],
                   ir_global_add_value(m, RUNTIME_MODULE, "trampolines.list",
                                       list)->index);
    } else {
        const_int(&value->items[RT_TRAMPOLINES_ITEMS], IR_PTR, 0);
    }
    g = ir_global_add_value(m, NULL, "anti_rt_trampolines", value);
    g->exported = true;
    free(seen);
    free(items);
    free(parts);
}
