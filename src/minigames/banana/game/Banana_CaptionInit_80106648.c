#include "ctx.h"
//  libgpu primitive macros (libgpu.h); setlen/setcode must go through the P_TAG
// bitfield, or the prim pointer's +0x30 folds into the first two stores.
#include "libgpu.h"
#include "banana.h"

void Banana_CaptionInit_80106648(BananaCaption *o, s16 x, s16 y, s16 tx, s16 ty) {
    s32 i, j;
    u8 bx, by;

    bx = tx;
    o->x = x;
    o->y = y;
    o->glyphCount = 0x13;
    o->vramW = 0x130;
    o->vramX = tx;
    o->vramH = 0x10;
    o->vramY = ty;
    Banana_CaptionClearVram_801068EC(PTOI(s32, o));
    by = ty;

    for (i = 0; ; i++) {
        if (i >= 2) return;
        setPolyF4(&o->bg[i]);
        SetSemiTrans(&o->bg[i], 1);
        SetShadeTex(&o->bg[i], 0);
        setRGB0(&o->bg[i], 0, 0, 0);
        setXY4(&o->bg[i], 0, y, 320, y, 0, y + 16, 320, y + 16);

        for (j = 0; j < 19; j++) {
            setPolyFT4(&o->glyphs[i][j]);
            SetSemiTrans(&o->glyphs[i][j], 0);
            SetShadeTex(&o->glyphs[i][j], 0);
            setRGB0(&o->glyphs[i][j], 128, 128, 128);
            // a byte offset, not o->glyphs[i][j]: the target keeps i * 0x2F8 as its own induction variable
            ((POLY_FT4 *)((u8 *)o + (i * sizeof(o->glyphs[0]) + j * sizeof(POLY_FT4)) + offsetof(BananaCaption, glyphs)))->tpage = getTPage(2, 0, tx, ty);
            setUVWH(&o->glyphs[i][j], bx - tx / 64 * 64 + (j % 4) * 16, by - ty / 256 * 256 + (j / 4) * 16, 16, 16);
            Banana_CaptionLayout_80106920(o);
        }
    }
}
