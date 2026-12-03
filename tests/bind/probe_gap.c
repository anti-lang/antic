/* The ABI probe in C of the header that the
   case unnamed_bitfield writes. */
#include "../binary_stdio.h"
#include "probe.h"

#include "gap.h"

int main(void)
{
    RECORD("Gap", struct Gap);
    FIELD("Gap.b", struct Gap, .b, 1);
    RECORD("Nest", struct Nest);
    FIELD("Nest.g", struct Nest, .g.b, 1);
    return 0;
}
