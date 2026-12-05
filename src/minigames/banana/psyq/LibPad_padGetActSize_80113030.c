#include "ctx.h"
#include "mini3_libpad.h"

// Psy-Q LIBPAD _padGetActSize (0.93 op match to main/mini1/mini2).
u8 *LibPad_padGetActSize_80113030(PadPort *p) {
    s32 a;
    s32 b;

    a = ((p->idCount + 1) >> 1) * 4;
    b = (((p->actCount * 5) + 3) & 0xFFC) + 4;
    return (u8 *)(a + b + PTOI(s32, p->combSize));
}
