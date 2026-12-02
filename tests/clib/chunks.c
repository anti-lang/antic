/* A C program that runs a `parallel` of a static library. */
#include "../binary_stdio.h"
#include <stdio.h>

#include "chunks.h"

int main(void)
{
    printf("%d\n", chunks_sum());
    return 0;
}
