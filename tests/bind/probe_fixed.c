/* The ABI probe in C of fixed.h. */
#include "../binary_stdio.h"
#include "probe.h"

#include "fixed.h"

int main(void)
{
    RECORD("HoldSmall", struct HoldSmall);
    FIELD("HoldSmall.s", struct HoldSmall, .s, SMALL_B);
    FIELD("HoldSmall.c", struct HoldSmall, .c, 1);
    RECORD("HoldWide", struct HoldWide);
    FIELD("HoldWide.w", struct HoldWide, .w, WIDE_B);
    FIELD("HoldWide.c", struct HoldWide, .c, 1);
    return 0;
}
