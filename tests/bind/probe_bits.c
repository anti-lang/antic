/* The ABI probe in C of bits.h. */
#include "../binary_stdio.h"
#include "probe.h"

#include "bits.h"

int main(void)
{
    RECORD("Bits", struct Bits);
    FIELD("Bits.one", struct Bits, .one, 1);
    FIELD("Bits.n", struct Bits, .n, 1);
    return 0;
}
