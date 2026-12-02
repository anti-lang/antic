#ifndef ANTIC_WHOLE_PARTS_H
#define ANTIC_WHOLE_PARTS_H

/* The inside of the pass over the whole program, which its two files
   share. whole.c holds the analysis: the class model of the program,
   release devirtualisation, the merge of identical copies, the singleton
   check, and whole_program, which runs the passes. whole_tables.c writes
   the tables the runtime reads: the registry of classes, the default of
   the backtraces and the trampolines of reflection. No other file
   includes this one. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ir.h"
#include "reach.h"

/* whole_tables.c */

/* Whether the reach r of m holds a runtime function that reads the
   registry. */
bool whole_reads_registry(const struct ir_module *m, const struct ir_reach *r);
/* Write the registry of classes, which lists each class when reflect is
   set. */
void whole_write_registry(struct ir_module *m, bool reflect);
/* Whether the reach r of m holds the runtime function that every `fail`
   asks whether backtraces are on. */
bool whole_asks_backtrace(const struct ir_module *m, const struct ir_reach *r);
/* Write `anti_rt_backtrace_default`, off for a release build. */
void whole_write_backtrace_default(struct ir_module *m, bool release);
/* Whether the reach r of m holds the runtime function of reflect.call. */
bool whole_calls_through_reflection(const struct ir_module *m,
                                    const struct ir_reach *r);
/* Write `anti_rt_trampolines`, empty unless full is set. */
void whole_write_trampolines(struct ir_module *m, bool full);

#endif
