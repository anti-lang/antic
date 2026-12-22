/* A C program that reads the forms of a header that no other library of
   this directory holds: a constant of bool, a text with a control
   character, a union, a tuple with pointers and an array, and a parameter
   that is a function, with a context beside it. */
#include "../binary_stdio.h"
#include <stdio.h>
#include <string.h>

#include "forms.h"

static int calls = 0;

static int64_t add(int64_t x, uint8_t *context)
{
    return x + *context;
}

static void count(void)
{
    calls += 1;
}

int main(void)
{
    Word word;
    int64_t n = 5;
    uint8_t offset = 3;
    struct anti_tuple_ptr_int_optr_int_a2_int t;

    printf("%d %d %d %d %d\n", (int)ENABLED, (int)DISABLED, (int)BELL[4],
           (int)BELL[8], (int)strlen(BELL));
    word.whole = 7;
    printf("%d\n", (int)whole(word));
    t = parts(&n, NULL);
    printf("%d %d %d %d\n", (int)*t._0, (int)(t._1 == NULL), (int)t._2[0],
           (int)t._2[1]);
    printf("%d\n", (int)apply(add, &offset, 4));
    run(count);
    run(count);
    printf("%d\n", calls);
    return 0;
}
