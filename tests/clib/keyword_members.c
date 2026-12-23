/* A C program that calls the functions in the bodies of a struct and an
   enum named after keywords, through the header of keyword_members. */
#include "../binary_stdio.h"
#include <stdio.h>

#include "keyword_members.h"

int main(void)
{
    signed_ s = {7};
    uint8_t place = namespace__HIGH;

    printf("scaled %d\n", signed_scaled(&s, 3));
    printf("rank %d\n", namespace_rank(&place));
    return 0;
}
