/* A C program that calls the functions of the library failing that may
   fail and the one of its struct. It takes the path that succeeds and
   the path that reports an error. The error is a pointer C passes on
   and never reads. The form of each is that of [E-10]. */
#include "../binary_stdio.h"
#include <stdio.h>

#include "failing.h"

int main(void)
{
    Counter c = {1};
    Gauge g = {1};
    int32_t half = 0;
    struct anti_Error *e;

    e = failing_half(8, &half);
    printf("%d %d\n", e == NULL, half);
    e = failing_half(7, &half);
    printf("%d\n", e == NULL);
    e = failing_step(&c, 3);
    printf("%d %d\n", e == NULL, c.n);
    e = failing_step(&c, 2);
    printf("%d %d\n", e == NULL, c.n);
    printf("%d\n", failing_twice(21));
    /* A function of a struct takes the struct first. */
    e = Gauge_set(&g, 5);
    printf("%d %d\n", e == NULL, g.limit);
    e = Gauge_set(&g, 0);
    printf("%d %d\n", e == NULL, g.limit);
    return 0;
}
