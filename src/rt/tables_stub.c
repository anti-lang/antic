/* The empty tables of the configuration of a static library for C
   without its runtime bundled, by item 14 of "Answers of 2026-11-29".

   DESIGN: a program carries the table of its injectable interfaces and
   that of the slots its calls reach, which the pass over the whole
   program writes. A static library for C is no program and carries
   neither, and the runtime defines neither, so a program that lost a
   table fails to link. The C program of such a library has no
   interface to inject and loads no plugin of Anti, so the line that
   `antic --lib static` prints names this object, which defines both
   tables empty, beside the licence stub and before the runtime
   library. The object stays beside the library, never a member of
   it. */

#include "std.h"

#include "inject.h"
#include "plugin.h"

const struct anti_injectables anti_rt_injectable = {0, NULL};

const struct anti_slot_table anti_rt_slots = {0, NULL, 0};
