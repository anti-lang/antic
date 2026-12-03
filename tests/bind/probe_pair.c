/* The ABI probe in C of pair_first.h and pair_second.h. */
#include "../binary_stdio.h"
#include "probe.h"

#include "pair_first.h"
#include "pair_second.h"

int main(void)
{
    RECORD("PairPoint", struct PairPoint);
    FIELD("PairPoint.x", struct PairPoint, .x, 1);
    FIELD("PairPoint.y", struct PairPoint, .y, 1);
    return 0;
}
