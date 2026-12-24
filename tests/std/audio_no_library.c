/* The `dlopen` that miniaudio calls, for every test that links anti.audio and
   runs. It opens nothing, so miniaudio finds no library of the system and
   takes its null device, which plays nothing. DESIGN: it stands in an object
   of C, since antic refuses an `export fn` with the name of a function of C
   that a native library of the program calls, T1456 of
   docs/audit/tests-findings.md. The call of miniaudio goes to this function
   and not to the one of the system, since the linker takes a definition of an
   object before one of a shared library. Each test calls refused_libraries,
   so one that is built without this object does not link. */
#include "../binary_stdio.h"
#include <stddef.h>

void *dlopen(const char *path, int mode);
int refused_libraries(void);

/* The last call that was refused and the number of them. */
static struct {
    const char *path;
    int mode;
    int count;
} refused;

void *dlopen(const char *path, int mode)
{
    refused.path = path;
    refused.mode = mode;
    refused.count++;
    return NULL;
}

int refused_libraries(void)
{
    return refused.count;
}
