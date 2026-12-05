#include "ctx.h"
#include "libgpu.h"
#include "banana.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 D_80118CC9_partsLoaded = 0;
char D_80100078_headTimName[] = "HEAD.TIM";
char D_80100084_bodyTimName[] = "BODY.TIM";
char D_80100090_ponponTimName[] = "PONPON.TIM";
char D_8010009C_leftTimName[] = "LEFT.TIM";
char D_801000A8_rightTimName[] = "RIGHT.TIM";

#define SETUV(p, u, v, w, h) \
    (p)->u0 = (u);           \
    (p)->v0 = (v);           \
    (p)->u1 = (u) + (w);     \
    (p)->v1 = (v);           \
    (p)->u2 = (u);           \
    (p)->v2 = (v) + (h);     \
    (p)->u3 = (u) + (w);     \
    (p)->v3 = (v) + (h)

static inline void setuv(POLY_FT4 *q, s32 u, s32 v, s32 w, s32 h) {
    SETUV(q, u, v, w, h);
}

static inline void setup_uv(BananaDancer *o, s32 i) {
    POLY_FT4 *b;

    b = o->prims[i];
    b[3].clut = 0x7C70;
    b[2].clut = 0x7CB0;
    b[4].clut = 0x7CF0;
    b[5].clut = 0x7CF0;
    b[0].clut = 0x7D70;
    b[1].clut = 0x7D30;
    setuv(&b[3], 0, 0, 0x3A, 0x2F);
    setuv(&b[2], 0, 0x3C, 0x2C, 0x26);
    setuv(&b[0], 0, 0xAA, 0x14, 0x15);
    setuv(&b[1], 0, 0x8C, 0x14, 0x17);
    {
        s32 w;

        // the dead reset gives w two sets, so loop.c keeps it in the loop
        w = 0x1E;
        setuv(&b[4], 0, 0x64, w, 0x1E);
        setuv(&b[5], 0, 0x64, w, 0x1E);
        w = 0;
    }

    Banana_DancerUpdatePrims_80102798(o, i);
}

void Banana_DancerInit_80102334(BananaDancer *o, s32 x, s32 y) {
    s32 i;
    s32 j;
    POLY_FT4 *p;

    if (!D_80118CC9_partsLoaded) {
        D_80118CC9_partsLoaded = 1;
        Banana_LoadTimFile_80101B8C(D_80100078_headTimName, 0x140, 0x100, 0x300, 0x1F1, 0);
        Banana_LoadTimFile_80101B8C(D_80100084_bodyTimName, 0x140, 0x13C, 0x300, 0x1F2, 0);
        Banana_LoadTimFile_80101B8C(D_80100090_ponponTimName, 0x140, 0x164, 0x300, 0x1F3, 0);
        Banana_LoadTimFile_80101B8C(D_8010009C_leftTimName, 0x140, 0x18C, 0x300, 0x1F4, 0);
        Banana_LoadTimFile_80101B8C(D_801000A8_rightTimName, 0x140, 0x1AA, 0x300, 0x1F5, 0);
    }

    Banana_DancerReset_801026C0(o);
    o->pos[0].x = x + 10;
    o->pos[0].y = y + 0x53;
    o->pos[1].x = x + 0x1E;
    o->pos[1].y = y + 0x53;
    o->pos[2].x = x + 7;
    o->pos[2].y = y + 0x2E;
    o->pos[3].x = x;
    o->pos[3].y = y;
    o->pos[4].x = x - 5;
    o->pos[4].y = y + 0x28;
    o->pos[5].x = x + 0x23;
    o->pos[5].y = y + 0x28;

    for (i = 0; ; i++) {
        if (i >= 2) {
            return;
        }

        for (j = 0; j < 6; j++) {
            o->off[j].x = 0;
            o->off[j].y = 0;
            p = (POLY_FT4 *)(j * 0x28 + (i * 0xF0 + PTOI(s32, o)));
            setlen(p, 9);
            p->code = GPU_CODE_POLY_FT4;
            SetSemiTrans(p, 0);
            SetShadeTex(p, 0);
            p->r0 = 0x80;
            p->g0 = 0x80;
            p->b0 = 0x80;
            o->prims[i][j].tpage = 0x95;
        }

        setup_uv(o, i);
    }
}
