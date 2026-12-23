/* A C program that passes callbacks to com.example.callbacks: one that
   takes a struct and an enum, and one that takes a function of
   the library. Each gets back the context C passed. */
#include "../binary_stdio.h"
#include <stdio.h>

#include "callbacks.h"

static int32_t weigh(Point p, int32_t c, uint8_t *context)
{
    return p.x * 1000 + p.y * 100 + (c == Color_Green ? *context : 0);
}

static int32_t twice(int32_t (*f)(int32_t), uint8_t *context)
{
    return f(f(*context));
}

int main(void)
{
    uint8_t green = 5;
    uint8_t start = 40;
    printf("apply %d\n", (int)apply(weigh, &green));
    printf("nest %d\n", (int)nest(twice, &start));
    return 0;
}
