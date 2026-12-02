/* The library that unloaded.anti opens and closes: one function and a
   notice in the form antic writes, whose build id a trace reads.

   DESIGN: the library is C. One of `antic --lib shared` holds the runtime,
   whose init.c keeps a thread-local variable, and the dynamic linker of
   macOS never unloads an image with one. Its texts would then stay in
   memory whatever the trace kept. */

#include "../binary_stdio.h"

extern const char anti_licenses[];
const char anti_licenses[] = "ANTI_LICENSES_BEGIN\nbuild 5306\n";

int unloaded_twice(int n);

int unloaded_twice(int n)
{
    return n * 2;
}
