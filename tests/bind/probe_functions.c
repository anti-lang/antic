/* The ABI probe in C of functions.h. */
#include "../binary_stdio.h"
#include "probe.h"

#include "functions.h"

int main(void)
{
    RECORD("FnBits", struct FnBits);
    FIELD("FnBits.one", struct FnBits, .one, 1);
    FIELD("FnBits.three", struct FnBits, .three, 1);
    RECORD("FnHolder", struct FnHolder);
    FIELD("FnHolder.grid", struct FnHolder, .grid[0][0], 1);
    return 0;
}
