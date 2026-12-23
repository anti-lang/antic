#ifndef ANTIC_WHOLE_PARTS_H
#define ANTIC_WHOLE_PARTS_H

/* The inside of the pass over the whole program, which its two files
   share. whole.c holds the analysis: the class model of the program,
   release devirtualisation, the merge of identical copies and
   whole_program, which runs the passes. whole_tables.c writes
   the default of the backtraces, and whole_shapes.c the shapes. No other
   file includes this one. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ir.h"
#include "reach.h"
#include "text.h"

/* whole_shapes.c */

/* Whether the reach r of m holds a runtime function that reads the shapes. */
bool whole_reads_shapes(const struct ir_module *m, const struct ir_reach *r);
/* Write `anti_rt_shapes`: the types that the copies of `Place` in r reach, or
   that every copy reaches for r NULL. r is the reach of entry, and becomes
   the reach of the program with the shapes. A type that `J-4` refuses gives
   its message into refusal, which may be NULL. */
void whole_write_shapes(struct ir_module *m, const char *entry,
                        struct ir_reach *r, struct text *refusal);

/* whole_tables.c */

/* Whether the reach r of m holds a runtime function that reads the default
   of the backtraces: the one that every `fail` asks, or one of a handle. */
bool whole_asks_backtrace(const struct ir_module *m, const struct ir_reach *r);
/* Write `anti_rt_backtrace_default`, off for a release build. */
void whole_write_backtrace_default(struct ir_module *m, bool release);

#endif
