/* A C program that reads a key of the runtime through a static library. */
#include "../binary_stdio.h"
#include <stdio.h>

#include "keys.h"

int main(void)
{
    printf("%d\n", threads_length());
    return 0;
}
