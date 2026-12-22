/* The tables of the whole program that the runtime reads: the registry
   of classes and the default of the backtraces. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../rt/registry.h"
#include "alloc.h"
#include "reach.h"
#include "rt_abi.h"
#include "text.h"
#include "types.h"
#include "whole_parts.h"

/* The runtime function that reads the registry. */
#define REGISTRY_READER RUNTIME_ROOT ROOT_DESERIALIZE

bool whole_reads_registry(const struct ir_module *m, const struct ir_reach *r)
{
    size_t i;

    for (i = 0; i < m->function_count; i++) {
        if (r->functions[i] && m->functions[i]->module == NULL &&
            strcmp(m->functions[i]->name, REGISTRY_READER) == 0) {
            return true;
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

/* DESIGN: the registry lists every class that `Object.deserialize` may
   build. That is each complete class, with its descriptor, the function
   that prepares an object and the path of its module. The runtime reads
   it as `anti_rt_registry`. A program whose entries reach no reader of it
   gets none, so the classes it never names stay out of the link. A
   library for C with the runtime bundled holds every file of the runtime,
   the reader among them. It gets an empty registry when nothing reads
   it.

   The list of those classes is a global of an array of `anti.rt.Class`.
   Returns IR_NO_INDEX and 0 where full is not set and where the program
   has none. */
static uint32_t write_class_list(struct ir_module *m, bool full,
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

    for (i = 0; full && i < class_count; i++) {
        const struct ir_class *c = m->classes[i];
        struct ir_const *item;
        if (c->table == IR_NO_INDEX || c->init == IR_NO_INDEX) {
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
                  (c->flags & IR_CLASS_REQUIRED) != 0 ? ANTI_CLASS_REQUIRED
                                                      : 0);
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

void whole_write_registry(struct ir_module *m, bool full)
{
    uint32_t registry_agg = rt_record_agg(m, RT_RECORD_REGISTRY);
    struct ir_const *value;
    struct ir_global *g;
    size_t n = 0;
    uint32_t list = write_class_list(m, full, &n);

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

/* Whether name is the runtime function that every `fail` asks whether
   backtraces are on, or one of the functions that may end in
   anti_rt_trap, which read whether the build is a dev build from the same
   default. */
static bool reads_default(const char *name)
{
    static const char *const trapping[] = {RT_HANDLE_PREFIX, RT_MUTEX_PREFIX,
                                           RT_CHANNEL_PREFIX};
    size_t i;

    for (i = 0; i < sizeof trapping / sizeof trapping[0]; i++) {
        if (strncmp(name, trapping[i], strlen(trapping[i])) == 0) {
            return true;
        }
    }
    return strcmp(name, rt_name(RT_FN_BACKTRACE_ON)) == 0;
}

bool whole_asks_backtrace(const struct ir_module *m, const struct ir_reach *r)
{
    size_t i;

    for (i = 0; i < m->function_count; i++) {
        if (r->functions[i] && m->functions[i]->module == NULL &&
            reads_default(m->functions[i]->name)) {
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
