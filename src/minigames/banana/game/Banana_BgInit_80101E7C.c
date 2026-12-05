#include "ctx.h"
#include "libgpu.h"
#include "banana.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 D_80118CC0_bgTimName[] = "BG.TIM";
u8 D_80100050_bgBackName[] = "BG_BACK.TIM";
u8 D_8010005C_bgSideName[] = "BG_SIDE.TIM";

#define SETUV(p, u, v, w, h) \
    (p)->u0 = (u);           \
    (p)->v0 = (v);           \
    (p)->u1 = (u) + (w);     \
    (p)->v1 = (v);           \
    (p)->u2 = (u);           \
    (p)->v2 = (v) + (h);     \
    (p)->u3 = (u) + (w);     \
    (p)->v3 = (v) + (h)

#define SETXY(p, x, y, w, h) \
    (p)->x0 = (x);           \
    (p)->y0 = (y);           \
    (p)->x1 = (x) + (w);     \
    (p)->y1 = (y);           \
    (p)->x2 = (x);           \
    (p)->y2 = (y) + (h);     \
    (p)->x3 = (x) + (w);     \
    (p)->y3 = (y) + (h)

static inline void setuv(POLY_FT4 *q, s32 u, s32 v, s32 w, s32 h) {
    SETUV(q, u, v, w, h);
}

static inline void setuv0(POLY_FT4 *q, s16 w, s32 h) {
    q->u0 = 0; q->v0 = 0; q->u1 = w; q->v1 = 0; q->u2 = 0; q->v2 = h; q->u3 = w; q->v3 = h;
}
static inline void setxy(POLY_FT4 *q, s32 x, s32 y, s32 w, s32 h) {
    SETXY(q, x, y, w, h);
}

static inline void setup(BananaBg *o, s32 i) {
    POLY_FT4 *b;

    b = o->prims[i];
    b[0].clut = 0x7DB0;
    b[1].clut = 0x7DB0;
    b[2].clut = 0x7DB0;
    b[3].clut = 0x7DF0;
    b[4].clut = 0x7DF0;
    b[5].clut = 0x7E30;
    b[6].clut = 0x7E30;
    {
        s16 w;

        // the dead reset at the end gives w two sets, as in Banana_DancerInit; needed for the byte match
        w = 0x80;
        setuv0(&b[0], w, 0xE0);
        setuv0(&b[1], w, 0xE0);
        w = 0;
    }

    setuv(&b[2], 0, 0, 0x40, 0xE0);
    setxy(&b[0], 0, 8, 0x80, 0xE0);
    setxy(&b[1], 0x80, 8, 0x80, 0xE0);
    setxy(&b[2], 0x100, 8, 0x40, 0xE0);
    setuv(&b[3], 0, 0, 0x80, 0x28);
    setuv(&b[4], 0, 0, 0x70, 0x28);
    setxy(&b[3], 0x28, 8, 0x80, 0x28);
    setxy(&b[4], 0xA8, 8, 0x70, 0x28);
    { u16 t = b[3].tpage; b[6].tpage = t; b[5].tpage = t; }
    setuv(&b[5], 0, 0x40, 0x5A, 0x70);
    setuv(&b[6], 0, 0x40, 0x5A, 0x70);
    setxy(&b[5], -0x32, 8, 0x5A, 0x70);
    setxy(&b[6], 0x172, 8, -0x5A, 0x70);
}

void Banana_BgInit_80101E7C(BananaBg *o) {
    s32 i;
    s32 j;
    POLY_FT4 *p;

    Banana_LoadTimFile_80101B8C((char *)D_80118CC0_bgTimName, 0, 0x100, 0x300, 0x1F6, 0);
    Banana_LoadTimFile_80101B8C((char *)D_80100050_bgBackName, 0xC0, 0x100, 0x300, 0x1F7, 0);
    Banana_LoadTimFile_80101B8C((char *)D_8010005C_bgSideName, 0xC0, 0x140, 0x300, 0x1F8, 0);

    for (i = 0; ({ s32 t = i; t < 2; }); i++) {
        for (j = 0; j < 7; j++) {
            p = (POLY_FT4 *)(j * 0x28 + (i * 0x118 + PTOI(s32, o)));
            setlen(p, 9);
            p->code = GPU_CODE_POLY_FT4;
            SetSemiTrans(p, 0);
            SetShadeTex(p, 0);
            p->r0 = 0x80;
            p->g0 = 0x80;
            p->b0 = 0x80;
            o->prims[i][j].tpage = (j & 0xF) | 0x90;
        }

        setup(o, i);
    }
}
