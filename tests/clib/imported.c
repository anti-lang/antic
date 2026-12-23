/* A C program that calls the functions in the bodies of an exported struct
   and enum of a module that the root module of the library imports. */
#include "../binary_stdio.h"
#include <stdio.h>

#include "imported.h"

int main(void)
{
    Point p = imported_point(4);
    uint8_t side = Side_RIGHT;
    int32_t moved = 0;
    struct anti_Error *e;

    printf("sum %d\n", Point_sum(&p));
    e = Point_move(&p, 3, &moved);
    printf("move %d %d\n", e == NULL, moved);
    e = Point_move(&p, -1, &moved);
    printf("refused %d %d\n", e != NULL, p.x);
    printf("rank %d\n", Side_rank(&side));
    return 0;
}
