/* The table of the whole program that the runtime reads beside the shapes:
   the default of the backtraces. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "reach.h"
#include "rt_abi.h"
#include "text.h"
#include "types.h"
#include "whole_parts.h"

static void const_int(struct ir_const *c, enum ir_type type, uint64_t value)
{
    c->kind = IR_CONST_INT;
    c->scalar = type;
    c->integer = value;
}

/* Whether name is the runtime function that every `fail` asks whether
   backtraces are on, or one of the functions that may end in
   anti_rt_trap, which read whether the build is a dev build from the same
   default. */
static bool reads_default(const char *name)
{
    static const char *const trapping[] = {RT_HANDLE_PREFIX, RT_MUTEX_PREFIX,
                                           RT_CHANNEL_PREFIX, RT_REGEX_PREFIX};
    size_t i;

    for (i = 0; i < sizeof trapping / sizeof trapping[0]; i++) {
        if (strncmp(name, trapping[i], strlen(trapping[i])) == 0) {
            return true;
        }
    }
    return strcmp(name, rt_name(RT_FN_BACKTRACE_ON)) == 0 ||
           strcmp(name, "anti_rt_trace_named") == 0;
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
   the shapes. A dev build writes it whatever the reach says, for the
   reason the `dev` option gives. */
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
