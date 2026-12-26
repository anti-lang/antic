#ifndef ANTIC_MEMCHECK_H
#define ANTIC_MEMCHECK_H

/* The interface of memcheck.c: the checks of AddressSanitizer that
   --memory-checks puts before every load, store, copy and `free`. */

#include <stdbool.h>

#include "ir.h"
#include "layout.h"
#include "target.h"

/* DESIGN: --memory-checks puts a check of AddressSanitizer before every
   load and store of the program. The check is a call of __asan_loadN or
   __asan_storeN with the address and the number of bytes. The runtime of
   AddressSanitizer then reports a use after free, a double free and an
   access outside a heap block. Its leak check reports the blocks still
   allocated at exit. A call is the same on every target, where an inline
   test of the shadow memory needs code for each, as the entry on the
   checks of AddressSanitizer in docs/decisions.md says. memcheck_function
   puts the checks in after layout_resolve lays the types out, so the IR
   above it keeps no size. A load, a store and a copy take a check of the
   bytes they reach. */
#define MEMCHECK_LOAD "__asan_loadN"
#define MEMCHECK_STORE "__asan_storeN"
/* DESIGN: `free` of AddressSanitizer marks the block before it looks whose
   it is. A literal lies in memory that no program writes, so a `delete` of
   one ended in a report of that write. By `M-10` of docs/v2-spec.md it is a
   bad free. Each call of `free` in the program therefore takes a check of
   its address first, MEMCHECK_FREE of src/rt/object.c. It stands in the
   object of the runtime that a program of --memory-checks alone links. It
   gives a pointer that the program drops. */
#define MEMCHECK_FREE "anti_rt_check_free"
/* The hook that AddressSanitizer reads its default options from, and the
   options a program of --memory-checks gives it. macOS reports the leaks
   only when asked, and ends a program after a report with SIGABRT,
   which writes a crash report. The program exits with status 1
   instead, as on Linux. A report walks the stack by the frame pointers,
   since antic writes no CFI on ELF and the unwinder of a fatal report
   would stop at the first Anti frame. A malloc that AddressSanitizer
   cannot serve gives null, as the malloc of C does, so `alloc` ends the
   program with the same text as without the checks. The leak check that the
   runtime of AddressSanitizer runs at exit is off, since src/rt/leaks.c runs
   it. */
#define MEMCHECK_OPTIONS_HOOK "__asan_default_options"
#define MEMCHECK_OPTIONS \
    "detect_leaks=1:abort_on_error=0:fast_unwind_on_fatal=1:" \
    "allocator_may_return_null=1:leak_check_at_exit=0"
/* The function of src/rt/leaks.c that a program of --memory-checks runs
   before main. It registers the leak check at exit, which ends the program
   with status 1 after a report. The object of the module that links names it
   as its constructor, and only such a program links the file. That module
   also defines MEMCHECK_FOUND, which hands on what the leak check of
   AddressSanitizer gives. */
#define MEMCHECK_START "anti_rt_leaks_start"
#define MEMCHECK_FOUND "anti_rt_leaks_found"
#define MEMCHECK_LEAKS "__lsan_do_recoverable_leak_check"
/* The function of src/rt/platform.h that marks a block of the runtime as kept
   until exit, and the call of the leak checker that it makes in a
   program of --memory-checks. */
#define MEMCHECK_KEPT "anti_rt_memory_kept"
#define MEMCHECK_IGNORE "__lsan_ignore_object"

/* Whether the runtime archive holds the runtime of AddressSanitizer for
   t. compiler-rt builds none for Windows on ARM64. */
bool memcheck_available(enum target t);

/* Whether the runtime of AddressSanitizer for t checks for leaks. The
   one of Windows has no leak check, and ends a program at start that
   asks for one. */
bool memcheck_leaks(enum target t);

/* Declare the check functions in m and mark m for the checks. Where
   the runtime of t checks for leaks, the module that links, the one that
   defines main, also gets the options hook, which turns the leak check
   on, the function that marks a block of the runtime as kept and the one
   that looks for lost blocks. The
   driver calls it after the optimizer, whose removal of unused code would
   drop the declarations that no call names yet. */
void memcheck_declare(struct ir_module *m, const char *module, bool links,
                      enum target t);

/* Put a check before every load, store, copy and call of `free` of f. The copy
   of an aggregate that a call or a `ret` makes counts as one. l holds the
   layouts of the target, which give each access its size. */
void memcheck_function(const struct ir_module *m, struct ir_function *f,
                       struct layouts *l);

#endif
