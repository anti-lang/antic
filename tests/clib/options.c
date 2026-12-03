/* A C program that asks a static library for an option of the runtime. */
#include "../binary_stdio.h"
#include <stdio.h>

#include "options.h"

int main(void)
{
    printf("%d\n", options_threads());
    return 0;
}
