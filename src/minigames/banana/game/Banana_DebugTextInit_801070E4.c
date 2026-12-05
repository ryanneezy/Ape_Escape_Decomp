#include "ctx.h"
#include "libgpu.h"
#include "banana.h"

void Banana_DebugTextInit_801070E4(BananaDebugText *o, s32 tx, s32 ty, s32 cx, s32 cy) {
    s32 i, j;
    POLY_F4 *f;
    POLY_FT4 *q;

    o->count = 0;
    o->vramX = tx;
    o->vramY = ty;
    o->clutX = cx;
    o->clutY = cy;
    i = 0;

    while (1) {
        if (i >= 2) {
            break;
        }

        f = (POLY_F4 *)((u8 *)o + i * sizeof(POLY_F4) + offsetof(BananaDebugText, bg));
        { s32 c = GPU_CODE_POLY_F4; setlen(f, 5); setcode(f, c); }

        SetSemiTrans(&o->bg[i], 1);
        SetShadeTex(&o->bg[i], 0);
        f->r0 = 0;
        f->g0 = 0;
        f->b0 = 0;
        f->x0 = 0x28;
        f->y0 = 0xC;
        f->x1 = 0xE8;
        f->y1 = 0xC;
        f->x2 = 0x28;
        f->y2 = 0x4C;
        f->x3 = 0xE8;
        f->y3 = 0x4C;
        j = 0;

        while (1) {
            if (j >= 256) {
                break;
            }

            q = (POLY_FT4 *)(i * sizeof(POLY_FT4) + PTOI(s32, o->glyphs[j]));
            setlen(q, 9);
            setcode(q, GPU_CODE_POLY_FT4);
            SetSemiTrans(q, 0);
            SetShadeTex(q, 0);
            q->r0 = 0x80;
            q->g0 = 0x80;
            q->b0 = 0x80;
            o->glyphs[j][i].tpage = getTPage(1, 0, tx, ty);
            q->u0 = (j % 20) * 6;
            q->v0 = (j / 20) * 8;
            q->u1 = (j % 20) * 6 + 6;
            q->v1 = (j / 20) * 8;
            q->u2 = (j % 20) * 6;
            q->v2 = (j / 20) * 8 + 8;
            q->u3 = (j % 20) * 6 + 6;
            q->v3 = (j / 20) * 8 + 8;
            o->glyphs[j][i].clut = getClut(cx, cy);
            j++;
        }

        i++;
    }
}
