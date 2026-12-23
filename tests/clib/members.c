/* A C program that calls the functions in the bodies of the exported
   struct and enum of the shared library members, one of which may fail. */
#include "../binary_stdio.h"
#include <stdio.h>

#include "members.h"

int main(void)
{
    Pair p = members_pair(4);
    uint8_t mode = Mode_WRITE;
    struct anti_Error *e;

    p.y = 3;
    printf("sum %d\n", Pair_sum(&p));
    e = Pair_set(&p, 9);
    printf("set %d %d\n", e == NULL, p.x);
    e = Pair_set(&p, -1);
    printf("refused %d %d\n", e != NULL, p.x);
    printf("rank %d\n", Mode_rank(&mode));
    return 0;
}
