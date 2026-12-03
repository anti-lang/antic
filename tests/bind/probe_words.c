/* The ABI probe in C of words.h. */
#include "../binary_stdio.h"
#include "probe.h"

#include "words.h"

int main(void)
{
    RECORD("type", struct type);
    FIELD("type.a", struct type, .a, 1);
    FIELD("type.s", struct type, .s, fn);
    RECORD("dup", struct dup);
    FIELD("dup.x", struct dup, .x, 1);
    FIELD("dup.fn", struct dup, .fn, 1);
    return 0;
}
