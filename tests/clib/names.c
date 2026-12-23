/* A C program that reads the header of com.example.names. The fields of
   Pair keep one name each, and the float constants divide as floats. The
   fields of Holder are declared before it. The header declares the error
   class that a function of Holder alone names. */
#include "../binary_stdio.h"
#include <math.h>
#include <stdio.h>

#include "names.h"

int main(void)
{
    Pair p;

    p.sharedqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqa = 1;
    p.sharedqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqb = 2;
    printf("%d %d\n", p.sharedqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqa, p.sharedqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqb);
    printf("%g %g %d\n", 1 / TWO_F32, 1 / TWO_F64,
           (int)sizeof(TWO_F32));
    Holder holder = {{4, true}, {5}};
    After after = {6};
    printf("%d %d %d %d\n", holder.maybe.value, holder.later.v, Holder_after(&holder, after),
           Holder_code_of(&holder, NULL));

    printf("%g %g %d %d %d\n", UP, (double)DOWN, isnan(NOT_NUMBER) != 0,
           LEAST == INT64_MIN, MOST == UINT64_MAX);
    return 0;
}
