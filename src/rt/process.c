/* The process around the program, for anti.os: the arguments that `main`
   gets, and the directory of the executable. */

#include <stdlib.h>
#include <string.h>

#include "fault.h"
#include "platform.h"
#include "std.h"

/* Written once by the C main, before the program starts a thread. A
   library for C has no command line, and its list stays empty. */
static struct anti_slice arguments;

void anti_rt_arguments_keep(struct anti_slice args)
{
    arguments = args;
}

struct anti_slice anti_rt_arguments(void)
{
    return arguments;
}

/* The bytes of path before its last separator, or the root when nothing
   stands before it. Windows separates with `\` as well as `/`. */
static size_t directory_length(const char *path)
{
    size_t cut = 0;
    size_t i;

    for (i = 0; path[i] != '\0'; i++) {
        if (path[i] == '/' || (path[i] == '\\' && anti_rt_is_windows() != 0)) {
            cut = i > 0 ? i : 1;
        }
    }
    return cut;
}

struct anti_text anti_rt_program_dir(void)
{
    char path[ANTI_RT_PATH_ROOM];
    unsigned char *bytes;
    size_t n;

    anti_rt_program_path(path);
    n = directory_length(path);
    bytes = ANTI_FAULT(ALLOC, NULL, malloc(n + 1));
    if (bytes == NULL) {
        anti_rt_out_of_memory((int64_t)n + 1);
    }
    memcpy(bytes, path, n);
    bytes[n] = '\0';
    return anti_rt_text_slice(bytes, (int64_t)n);
}
