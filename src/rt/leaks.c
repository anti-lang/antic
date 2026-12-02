/* The leak check of a program of --memory-checks, which ends the program
   with status 1 after a report. */

#include <stdio.h>
#include <stdlib.h>
#include "platform.h"

/* DESIGN: the file names no function of AddressSanitizer, since a bundled
   static library holds every file of the runtime and must link without it.
   The module that links a program of --memory-checks replaces this
   definition, as it does that of anti_rt_memory_kept in platform_posix.c. A
   target without a leak check replaces nothing. */
#if !defined(_WIN32)
__attribute__((weak))
#endif
int anti_rt_leaks_found(void)
{
    return 0;
}

/* A program of a coverage tree writes its counts at exit, which _Exit
   skips, as the DESIGN of WRITE_COUNTS in assert.c says of abort. */
#if defined(ANTI_COVERAGE)
int __llvm_profile_write_file(void);
#define WRITE_COUNTS() __llvm_profile_write_file()
#else
#define WRITE_COUNTS()
#endif

/* DESIGN: `B-7` of docs/v2-spec.md ends a program after a report with
   status 1. At exit the runtime of AddressSanitizer on macOS gives status 1
   in place of 0 alone, so a program that lost a block and returned 5 ended
   with 5. The program therefore checks for leaks itself, through the atexit
   of C, which holds for the return of main, for anti.io.exit and for the
   exit of C alike.

   A function that runs at exit must not call exit, by atexit(3) of macOS,
   so the process ends through _Exit. That writes out no stream. The two
   standard streams are flushed first, which anti.io writes through. Two
   things are lost after a report: the bytes that other open streams of C
   still hold, and the exit functions registered before this one.
   `fflush(NULL)` would write out every stream, and it waits without end for
   the lock of a stream that another thread reads. */
static void check_leaks(void)
{
    if (anti_rt_leaks_found() == 0) {
        return;
    }
    fflush(stdout);
    fflush(stderr);
    WRITE_COUNTS();
    _Exit(1);
}

/* It runs before main, so what the program registers later runs before the
   check, and the blocks that those functions free are no leaks. C gives room
   for 32 functions at least, so the first has its place. */
void anti_rt_leaks_start(void)
{
    atexit(check_leaks);
}
