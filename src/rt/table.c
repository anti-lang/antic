/* The traps of a table: one that is not set, and an entry of an abstract
   function. */

#include "fail.h"

/* DESIGN: an object whose table is zero was never made, as memory
   that a view by `as` takes for one. Every read of its table
   would jump through address zero, so the check stops the program first
   with the class the object was taken for. The runtime calls check in
   every mode, and lowering adds the check to a dispatch in dev mode.

   DESIGN: this routine serves `delete` and the teardown of a value held
   inline, in every build. object.c, which every program with a class links,
   calls it, so it takes no frames: anti_rt_trap would bring the walk of the
   stack into a release build that never fails. A dispatch of a dev build
   ends in anti_rt_table_check_failed of check.c. */
_Noreturn void anti_rt_table_unset(const unsigned char *name,
                                   int64_t length)
{
    anti_rt_fail_name_test();
    anti_rt_fail_abort("anti: table not set: the object is no %.*s",
                       anti_rt_print_width(length), (const char *)name);
}

/* DESIGN: the `destruct` of a base sees the tables of the base, by `M-7` of
   docs/v2-spec.md, and an abstract function of the base has no body there.
   Its entry holds a function that antic writes, which comes here with the name
   of the class and of the function. A release build writes no frames, for the
   reason above. The entry of a dev build ends in
   anti_rt_abstract_check_failed of check.c. */
_Noreturn void anti_rt_abstract_called(const unsigned char *name,
                                       int64_t length)
{
    anti_rt_fail_name_test();
    anti_rt_fail_abort("anti: abstract function called: `%.*s` has no body",
                       anti_rt_print_width(length), (const char *)name);
}
