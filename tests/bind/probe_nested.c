/* The ABI probe in C of the header that the case write_sides writes. */
#include "../binary_stdio.h"
#include "probe.h"

#include "nested.h"

int main(void)
{
    RECORD("Inner", struct Inner);
    FIELD("Inner.anon0", struct Inner, .x, 1);
    FIELD("Inner.a", struct Inner, .a, 1);
    RECORD("Wrap", struct Wrap);
    FIELD("Wrap.i", struct Wrap, .i.x, 1);
    return 0;
}
