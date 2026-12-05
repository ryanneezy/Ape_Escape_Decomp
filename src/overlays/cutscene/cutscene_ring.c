// cutscene_ring.c: the ring effect, 0x8013A4D0-0x8013A908, Cutscene_InitRing_8013A4D0 .. Cutscene_DrawRing_8013A6F4
// in address order (2 functions). One of the developers' original files, recovered from the link layout: 1 nop word
// of padding after Cutscene_CmdSplitScreen_8013A038 end the object before it; 2 nop words pad it out to a 16-byte
// boundary, ending the object. None of its other function starts is 16-aligned, and every
// object starts 16-aligned here, so nothing inside can begin another object. The file name is ours: no string in
// the overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 with gas.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_gteMIMefunc
#include "ctx.h"
#include "cutscene.h"
#include "tag24.h"
#include "libgpu.h"
#include "libgte.h"
#include "roommodel.h"

// Declared as taking otp as CutRingPt *, dfp as CutRingPt *, n as s32 and p as s32 (Sony's declaration in libgte.h:
// void gteMIMefunc(SVECTOR *otp, SVECTOR *dfp, s32 n, s32 p)): the shipped code in this file needs it.
extern void gteMIMefunc(CutRingPt *, CutRingPt *, s32, s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
CutRing D_8013C600_ring = { 0 };
extern s32 D_8013C76C_ringInited;
extern s16 D_800AF1A8_invAspectScaleY;
extern u32 D_8013C768_ringColor;

typedef struct {
    u8 tag[3];
    u8 len;
    u32 rgbc;
    u32 xy0;
    u32 xy1;
    s16 x2, y2;
    s16 x3, y3;
} PolyF4;

void Cutscene_InitRing_8013A4D0(CVECTOR *color, s16 w, s16 h) {
    SVECTOR inner;
    SVECTOR outer;
    VECTOR out;
    MATRIX rot;
    MATRIX step;
    s32 flag;
    s32 i;
    CutRing *p;

    memset(&inner, 0, 8);
    memset(&outer, 0, 8);
    p = &D_8013C600_ring;
    rot = D_800AF180_aspectMatrix;
    step = D_800AE920_identityMatrix;
    *(CVECTOR *)&p->rgbc.w = *color;
    inner.vx = (h * D_800AF1A8_invAspectScaleY) >> 13;
    outer.vx = h + (SquareRoot0(w * w + h * h) >> 1);
    RotMatrixZ(0x111, &step);
    SetTransMatrix(&step);

    for (i = 0; i < 15; i++) {
        MulMatrix0(&rot, &step, &rot);
        SetRotMatrix(&rot);
        RotTrans(&inner, &out, &flag);
        p->b[i].v.vx = out.vx;
        p->b[i].v.vy = out.vy;
        p->b[i].v.vz = 0;
        RotTrans(&outer, &out, &flag);
        p->c[i].v.vx = out.vx;
        p->c[i].v.vy = out.vy;
        p->c[i].v.vz = 0;
    }

    D_8013C76C_ringInited = 1;
}

PolyF4 *Cutscene_DrawRing_8013A6F4(u32 *ot, PolyF4 *p, Vec2s *pos, s32 weight) {
    Vec2s tmp;
    s32 i;
    s32 j;
    CutRing *r;

    r = &D_8013C600_ring;
    if (r->inited == 0) {
        memset(&tmp, 0, 4);
        Cutscene_InitRing_8013A4D0((CVECTOR *)&tmp, 0x180, 0x100);
    }

    for (i = 0; i < 15; i++) {
        r->a[i].xy = *(u32 *)pos;
    }

    gteMIMefunc(D_8013C600_ring.a, D_8013C600_ring.b, 15, weight);
    D_8013C600_ring.rgbc.b[3] = 0x29;

    for (i = 0; i < 14; i++) {
        j = i + 1;
        setlen(p, 5);
        p->rgbc = D_8013C768_ringColor;
        p->xy0 = (&D_8013C600_ring.a[1])[i].xy;
        p->xy1 = D_8013C600_ring.a[i].xy;
        p->x2 = D_8013C600_ring.c[j].v.vx + pos->x;
        p->y2 = D_8013C600_ring.c[j].v.vy + pos->y;
        p->x3 = D_8013C600_ring.c[i].v.vx + pos->x;
        p->y3 = D_8013C600_ring.c[i].v.vy + pos->y;
        {
            u32 t = getaddr24(ot);
            setaddr24m(ot, PTOI(u32, p)<< 8);
            setaddr24(p, t);
        }

        p++;
    }

    {
        u32 *c = &D_8013C600_ring.rgbc.w;
        setlen(p, 5);
        p->rgbc = *c;
    }

    p->xy0 = D_8013C600_ring.a[0].xy;
    p->xy1 = D_8013C600_ring.a[i].xy;
    p->x2 = D_8013C600_ring.c[0].v.vx + pos->x;
    p->y2 = D_8013C600_ring.c[0].v.vy + pos->y;
    p->x3 = D_8013C600_ring.c[i].v.vx + pos->x;
    p->y3 = D_8013C600_ring.c[i].v.vy + pos->y;
    {
        u32 t = getaddr24(ot);
        setaddr24m(ot, PTOI(u32, p)<< 8);
        setaddr24(p, t);
    }

    return p + 1;
}
