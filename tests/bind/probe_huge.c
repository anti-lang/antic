/* The ABI probe in C of huge.h. */
#include "../binary_stdio.h"
#include "probe.h"

#include "huge.h"

int main(void)
{
    RECORD("HugeHolder", struct HugeHolder);
    FIELD("HugeHolder.top", struct HugeHolder, .top, HUGE_TOP);
    FIELD("HugeHolder.mixed", struct HugeHolder, .mixed, HUGE_MIXED_LOW);
    FIELD("HugeHolder.n", struct HugeHolder, .n, 1);
    return 0;
}
