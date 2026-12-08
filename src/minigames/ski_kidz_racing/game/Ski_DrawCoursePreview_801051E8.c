// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_SetPolyGT4
#include "ctx.h"
#include "ski.h"
#include "libgte.h"

typedef struct PGT4 {
    u32 tag;
    u8 r0, g0, b0, code;
    s32 xy0;
    u8 u0, v0;
    u16 clut;
    u8 r1, g1, b1, p1;
    s32 xy1;
    u8 u1, v1;
    u16 tpage;
    u8 r2, g2, b2, p2;
    s32 xy2;
    u8 u2, v2;
    u16 pad2;
    u8 r3, g3, b3, p3;
    s32 xy3;
    u8 u3, v3;
    u16 pad3;
} PGT4;

// Declared as taking p as PGT4 * (Sony's declaration in libgpu.h: void SetPolyGT4(POLY_GT4 *p)): the shipped code in
// this file needs it.
extern void SetPolyGT4(PGT4 *);

PGT4 *Ski_DrawCoursePreview_801051E8(u32 *ot, SVECTOR *v, PGT4 *p, s16 tpage, s16 clut) {
    s32 pf[2];
    SVECTOR *vp;
    PGT4 *pk;
    s16 z[256];
    s16 i;
    s16 k;
    s16 j;
    s16 w;
    s16 h;
    s16 vTop;
    s16 vBottom;
    s32 *scr;
    s16 *zp;
    s16 d;

    w = v[0].vx;
    h = v[0].vy;
    #ifdef APE_NATIVE
    scr = (s32 *)(uintptr_t)psx_scratchpad;
    #else
    scr = (s32 *)0x1F800000;
    #endif
    zp = z;
    vp = v + 1;

    for (k = 0; k < 0x100; k++) {
        d = RotTransPers(vp++, scr++, &pf[0], &pf[1]) - 0x180;
        *zp = d;

        if (d < 0 || d >= 0xFF) {
            s16 t;
            if (d >= 0) t = 0xFE; else t = 0;
            *zp = t;
        }

        zp++;
    }

    #ifdef APE_NATIVE
    scr = (s32 *)(uintptr_t)psx_scratchpad;
    #else
    scr = (s32 *)0x1F800000;
    #endif
    zp = z;
    pk = p;
    vp = v + 1;

    for (j = 0; j < 15; j++) {
        vTop = (j * (h - 1)) / 15;
        vBottom = ((j + 1) * (h - 1)) / 15;

        for (i = 0; i < 15; i++) {
            if (!(vp[0].pad & 0x8000)) {
                SetPolyGT4(pk);
                pk->xy0 = scr[0];
                pk->xy1 = scr[1];
                pk->xy2 = scr[16];
                pk->xy3 = scr[17];

                if (NormalClip(scr[0], scr[1], scr[16]) >= 0) {
                    pk->r0 = pk->g0 = pk->b0 = (vp[0].pad & 0x7F) + 0x60;
                    pk->r1 = pk->g1 = pk->b1 = (vp[1].pad & 0x7F) + 0x60;
                    pk->r2 = pk->g2 = pk->b2 = (vp[16].pad & 0x7F) + 0x60;
                    pk->r3 = pk->g3 = pk->b3 = (vp[17].pad & 0x7F) + 0x60;
                } else {
                    pk->r0 = pk->g0 = pk->b0 = ((vp[0].pad >> 8) & 0x7F) + 0x60;
                    pk->r1 = pk->g1 = pk->b1 = ((vp[1].pad >> 8) & 0x7F) + 0x60;
                    pk->r2 = pk->g2 = pk->b2 = ((vp[16].pad >> 8) & 0x7F) + 0x60;
                    pk->r3 = pk->g3 = pk->b3 = ((vp[17].pad >> 8) & 0x7F) + 0x60;
                }

                pk->tpage = tpage;
                pk->clut = clut;
                pk->u0 = pk->u2 = (i * (w - 1)) / 15;
                pk->u1 = pk->u3 = ((i + 1) * (w - 1)) / 15;
                pk->v0 = pk->v1 = vTop;
                pk->v2 = pk->v3 = vBottom;
                AddPrim(ot + (0xFE - *zp), pk);
                pk++;
            }

            zp++;
            vp++;
            scr++;
        }

        vp++;
        scr++;
        zp++;
    }

    return pk;
}
