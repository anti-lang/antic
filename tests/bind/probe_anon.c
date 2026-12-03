/* The ABI probe in C of the header that the
   case probe_anonymous_member writes. */
#include "../binary_stdio.h"
#include "probe.h"

#include "anon.h"

int main(void)
{
    RECORD("Outer", struct Outer);
    FIELD("Outer.a", struct Outer, .a, 1);
    FIELD("Outer.anon0", struct Outer, .x, 1);
    FIELD("Outer.anon1", struct Outer, .f, 1);
    FIELD("Outer.z", struct Outer, .z, 1);
    return 0;
}
