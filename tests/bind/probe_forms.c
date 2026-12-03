/* The ABI probe in C of forms.h. */
#include "../binary_stdio.h"
#include "probe.h"

#include "forms.h"

int main(void)
{
    RECORD("FormsOuter", struct FormsOuter);
    FIELD("FormsOuter.inner", struct FormsOuter, .inner.a, 1);
    FIELD("FormsOuter.plain", struct FormsOuter, .plain.b, 1);
    FIELD("FormsOuter.either", struct FormsOuter, .either.c, 1);
    RECORD("FormsInner", struct FormsInner);
    FIELD("FormsInner.a", struct FormsInner, .a, 1);
    RECORD("FormsOuter_plain", __typeof__(((struct FormsOuter *)0)->plain));
    FIELD("FormsOuter_plain.b", __typeof__(((struct FormsOuter *)0)->plain),
          .b, 1);
    RECORD("FormsOuter_either", __typeof__(((struct FormsOuter *)0)->either));
    FIELD("FormsOuter_either.c", __typeof__(((struct FormsOuter *)0)->either),
          .c, 1);
    FIELD("FormsOuter_either.d", __typeof__(((struct FormsOuter *)0)->either),
          .d, 1);
    RECORD("FormsPair", struct FormsPair);
    FIELD("FormsPair.x", struct FormsPair, .x, 1);
    FIELD("FormsPair.y", struct FormsPair, .y, 1);
    RECORD("FormsCount", struct FormsCount);
    FIELD("FormsCount.n", struct FormsCount, .n, 1);
    FIELD("FormsCount.flag", struct FormsCount, .flag, 1);
    RECORD("FormsTight", struct FormsTight);
    FIELD("FormsTight.c", struct FormsTight, .c, 1);
    FIELD("FormsTight.i", struct FormsTight, .i, 1);
    RECORD("FormsLoose", struct FormsLoose);
    FIELD("FormsLoose.c", struct FormsLoose, .c, 1);
    FIELD("FormsLoose.i", struct FormsLoose, .i, 1);
    RECORD("FormsKept", struct FormsKept);
    FIELD("FormsKept.c", struct FormsKept, .c, 1);
    FIELD("FormsKept.i", struct FormsKept, .i, 1);
    RECORD("FormsFixed", FormsFixed);
    FIELD("FormsFixed.c", FormsFixed, .c, 1);
    RECORD("FormsEither", FormsEither);
    FIELD("FormsEither.i", FormsEither, .i, 1);
    FIELD("FormsEither.f", FormsEither, .f, 1);
    RECORD("FormsBlank", struct FormsBlank);
    RECORD("FormsTwice", struct FormsTwice);
    FIELD("FormsTwice.n", struct FormsTwice, .n, 1);
    RECORD("FormsHolder", struct FormsHolder);
    FIELD("FormsHolder.twice", struct FormsHolder, .twice.n, 1);
    return 0;
}
