// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_ApplyMatrixLV
#define DECLARES_AddPrim
#include "ctx.h"
#include "boxer.h"
#include "gte_extra.h"
#include "boxing.h"
#include "libgte.h"

// Declared as returning void and taking v0 as SVECTOR * (Sony's declaration in libgte.h: VECTOR *ApplyMatrixLV(MATRIX
// *m, VECTOR *v0, VECTOR *v1)): the shipped code in this file needs it.
extern void ApplyMatrixLV(MATRIX *, SVECTOR *, VECTOR *);

// Declared as taking ot as s32 (Sony's declaration in libgpu.h: void AddPrim(void *ot, void *p)): the shipped code in
// this file needs it.
extern void AddPrim(s32, void *);

// gte_rtps_zst (include/gte_extra.h): rtps, then the previous vertex's SZ3 (+ bias)
// stored as a u16 if it is in 0..0xFFB, else 0 (the large case loads 0x0FFC0000, low half 0) -- hand-written with $t4/$t5 scratch
// (same block as MINI2 Boxing_DrawModel_80104818; "ri" so a constant bias assembles
// as addi)

// gte_rtps_nr (include/gte_extra.h): rtps with no hazard nops that GNU as must not swap into the next branch's
// delay slot (the original assembler never did)


typedef struct {
    u16 unk0;
    u16 unk2;
    s32 unk4;
    s32 vertOfs;                        // byte offset of the SVECTOR vertex array from the model start
} Mdl;

typedef struct {
    u32 tag;
    u32 c0;
    s16 x0, y0;
    u16 uv0, clut;
    s16 x1, y1;
    u16 uv1, tpage;
    s16 x2, y2;
    u16 uv2, pad2;
    s16 x3, y3;
    u16 uv3, pad3;
} PolyFT4;

// One set of D_80135D24_altBoneVerts (its offset table gives each set's byte offset): a word, then the vertices.
typedef struct AltBoneVerts {
    s32 unk0;
    SVECTOR verts[1];
} AltBoneVerts;

void Boxing_DrawBoxer_80101620(Boxer *o, s16 idx, MATRIX *mat, s32 otz, u16 view, u16 useAltHead) {
    s32 buf[0x200];
    MATRIX m;
    s32 pr[2];
    DVECTOR sxy;
    SVECTOR sv;
    SVECTOR v;
    s32 z;
    s16 which;
    SVECTOR *alt;
    Mdl *mdl;
    s16 cnt;
    s16 flag;
    s32 *out;
    s16 *zp;
    u16 *pc;
    SVECTOR *vp;
    SVECTOR *vb;
    s32 i;
    s32 n;
    s32 c;
    s32 r;
    s16 d;
    s16 dz;
    s32 ot;
    s32 ot1;
    BoxerFT4 *p;
    u8 *q;
    s16 x, y;
    s16 tx;

    which = view;

    if (o->altHeadIndex == 0) {
        useAltHead = 0;
    }

    alt = ((AltBoneVerts *)((u8 *)D_80135D24_altBoneVerts + D_80135D24_altBoneVerts[o->altHeadIndex - 1]))->verts;
    pc = (u16 *)o->skeleton;
    mdl = (Mdl *)o->model[idx];
    cnt = *pc;
    SetGeomScreen(0x800);
    out = buf - 1;
    zp = (s16 *)0x1F7FFFFE;
    SetGeomOffset(0xA0, 0x80);
    pc++;
    vb = (SVECTOR *)((u8 *)mdl + mdl->vertOfs);
    flag = useAltHead;
    {
        for (i = 0; i < cnt; i++) {
            MATRIX *pt = &o->bones[i];
            m = *mat;
            MulMatrix(&m, pt);
            ApplyMatrixLV(mat, (SVECTOR *)pt->t, (VECTOR *)m.t);
            m.t[0] += mat->t[0];
            m.t[1] += mat->t[1];
            m.t[2] += mat->t[2];
            SetRotMatrix(&m);
            SetTransMatrix(&m);
            n = *(s16 *)pc;
            pc += 5;
            vp = vb;

            if (i == 2 && flag != 0) {
                vp = alt;
            }

            vb += n;
            gte_ldv0(vp);
            gte_rtps_nn();

            if (n != 0) {
                do {
                    vp++;
                    out++;
                    zp++;
                    n--;
                    gte_ldv0(vp);
                    gte_stsxy(out);
                    gte_rtps_zst(zp, -0x800);
                } while (n != 0);
            }
        }
    }

    #ifdef APE_NATIVE
    Boxing_DrawModelPrims_80100CC0((u8 *)mdl, (u8 *)buf, (u8 *)(uintptr_t)psx_scratchpad, (u32 *)(otz + 0xFFC));
    #else
    Boxing_DrawModelPrims_80100CC0((u8 *)mdl, (u8 *)buf, (u8 *)0x1F800000, (u32 *)(otz + 0xFFC));
    #endif

    if (o->id < 0x14 && (o->downTimer != 0 || o->health < 0x1800)) {
        c = ((s16)D_8012E354_sinTable[(o->phase >> 2) & 0x3FF] >> 4) + 0x40;
        c = c | (c << 8) | (c << 16);
        q = (u8 *)&o->lowHealthEffect[D_80135D98_bufIdx][which];
        SetRotMatrix(mat);
        SetTransMatrix(mat);
        sv.vx = o->bones[13].t[0];
        sv.vy = o->bones[13].t[1];
        sv.vz = o->bones[13].t[2];
        r = RotTransPers(&sv, (s32 *)&sxy, &pr[0], &pr[0]);
        d = r;

        if ((s16)r < 0x200) {
            d = 0x200;
        }

        d = 0x7000 / d;
        ((PolyFT4 *)q)->c0 = c | 0x2E000000;
        ((PolyFT4 *)q)->x0 = ((PolyFT4 *)q)->x2 = sxy.vx - d;
        ((PolyFT4 *)q)->x1 = ((PolyFT4 *)q)->x3 = sxy.vx + d;
        ((PolyFT4 *)q)->y0 = ((PolyFT4 *)q)->y1 = sxy.vy - d;
        ((PolyFT4 *)q)->y2 = ((PolyFT4 *)q)->y3 = sxy.vy + d;
        dz = r - 0x210;
        if (dz < 0) {
            dz = 0;
        }

        if (dz >= 0x400) {
            dz = 0x3FF;
        }

        ot1 = dz;
        ot1 *= 4;
        ot1 -= 0xFFC;
        ot1 = otz - ot1;
        AddPrim(ot1, &o->lowHealthEffectMode[D_80135D98_bufIdx][which]);
        AddPrim(ot1, q);
    }

    SetRotMatrix(mat);
    SetTransMatrix(mat);

    for (i = (o->id >= 0x14); i < 2; i++) {
        v.vy = 0;
        v.vx = x = o->feet[i].vx;
        v.vz = y = o->feet[i].vz;
        gte_ldv0(&v);
        p = &o->shadow[D_80135D98_bufIdx][which * 4 + i * 2];
        gte_rtps_b();
        tx = x - 0x60;
        v.vx = tx - ((x - o->headPoint[0].vx) >> 1);
        tx = y - 0x70;
        v.vz = tx - ((y - o->headPoint[0].vz) >> 1);
        gte_stsxy(&p[0].xy1);
        gte_stsxy(&p[1].xy1);
        gte_stsz(&z);
        gte_ldv0(&v);
        z = (z - 0x7D0) >> 2;
        gte_rtps_nr();

        if (z < 0) {
            z = 0;
        }

        if (z >= 0x400) {
            z = 0x3FF;
        }

        v.vx += 0xC0;
        gte_stsxy(&p[0].xy0);
        gte_stsxy(&p[1].xy0);
        gte_ldv0(&v);
        gte_rtps();
        v.vx -= 0xC0;
        v.vz += 0xE0;
        gte_stsxy(&p[0].xy2);
        gte_ldv0(&v);
        gte_rtps();
        v.vx += 0xC0;
        gte_stsxy(&p[1].xy2);
        gte_ldv0(&v);
        gte_rtps();
        ot = z * 4;
        ot -= 0xFFC;
        ot = otz - ot;
        AddPrim(ot, &o->shadowMode[D_80135D98_bufIdx][which * 2 + i]);
        gte_stsxy(&p[0].xy3);
        gte_stsxy(&p[1].xy3);
        AddPrim(ot, p);
        AddPrim(ot, p + 1);
    }
}
