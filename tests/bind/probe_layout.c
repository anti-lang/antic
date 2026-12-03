/* The ABI probe in C of layout.h. */
#include "../binary_stdio.h"
#include "probe.h"

#include "layout.h"

int main(void)
{
    RECORD("LayoutTight", struct LayoutTight);
    FIELD("LayoutTight.a", struct LayoutTight, .a, 1);
    FIELD("LayoutTight.b", struct LayoutTight, .b, 1);
    FIELD("LayoutTight.c", struct LayoutTight, .c, 1);
    RECORD("LayoutPacked", struct LayoutPacked);
    FIELD("LayoutPacked.a", struct LayoutPacked, .a, 1);
    FIELD("LayoutPacked.b", struct LayoutPacked, .b, 1);
    RECORD("LayoutAligned", struct LayoutAligned);
    FIELD("LayoutAligned.x", struct LayoutAligned, .x, 1);
    RECORD("LayoutFirst", struct LayoutFirst);
    FIELD("LayoutFirst.a", struct LayoutFirst, .a, 1);
    FIELD("LayoutFirst.b", struct LayoutFirst, .b, 1);
    RECORD("LayoutBits", struct LayoutBits);
    FIELD("LayoutBits.a", struct LayoutBits, .a, 1);
    FIELD("LayoutBits.b", struct LayoutBits, .b, 1);
    FIELD("LayoutBits.c", struct LayoutBits, .c, 1);
    FIELD("LayoutBits.d", struct LayoutBits, .d, 1);
    RECORD("LayoutValue", union LayoutValue);
    FIELD("LayoutValue.i", union LayoutValue, .i, 1);
    FIELD("LayoutValue.f", union LayoutValue, .f, 1);
    FIELD("LayoutValue.d", union LayoutValue, .d, 1);
    FIELD("LayoutValue.n", union LayoutValue, .n, 1);
    RECORD("LayoutNode", struct LayoutNode);
    FIELD("LayoutNode.m", struct LayoutNode, .m[0], 1);
    FIELD("LayoutNode.ticks", struct LayoutNode, .ticks, 1);
    FIELD("LayoutNode.color", struct LayoutNode, .color, LAYOUT_RED);
    FIELD("LayoutNode.mode", struct LayoutNode, .mode, LAYOUT_WRITE);
    FIELD("LayoutNode.value", struct LayoutNode, .value.i, 1);
    FIELD("LayoutNode.bits", struct LayoutNode, .bits.a, 1);
    FIELD("LayoutNode.size", struct LayoutNode, .size, 1);
    FIELD("LayoutNode.wide", struct LayoutNode, .wide, 1);
    FIELD("LayoutNode.l", struct LayoutNode, .l, 1);
    FIELD("LayoutNode.ul", struct LayoutNode, .ul, 1);
    FIELD("LayoutNode.on", struct LayoutNode, .on, 1);
    RECORD("LayoutHolder", struct LayoutHolder);
    FIELD("LayoutHolder.kind", struct LayoutHolder, .kind, 1);
    FIELD("LayoutHolder.as", struct LayoutHolder, .as.i, 1);
    RECORD("LayoutHolder_as", __typeof__(((struct LayoutHolder *)0)->as));
    FIELD("LayoutHolder_as.i", __typeof__(((struct LayoutHolder *)0)->as), .i,
          1);
    FIELD("LayoutHolder_as.f", __typeof__(((struct LayoutHolder *)0)->as), .f,
          1);
    return 0;
}
