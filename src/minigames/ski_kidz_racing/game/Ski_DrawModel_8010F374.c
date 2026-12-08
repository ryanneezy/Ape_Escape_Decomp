#include "ctx.h"
#include "ski.h"
#include "libgte.h"

typedef struct {
    s32 sxy;
    s16 z;
    s16 pad;
} Scr;

typedef struct {
    u32 tag;
    u32 rgbc;
    s32 xy0;
    s32 xy1;
    s32 xy2;
} PF3;

typedef struct {
    u32 tag;
    u32 rgbc;
    s32 xy0;
    s32 xy1;
    s32 xy2;
    s32 xy3;
} PF4;

typedef struct {
    u32 tag;
    u32 rgbc;
    s32 xy0;
    u16 uv0;
    u16 clut;
    s32 xy1;
    u16 uv1;
    u16 tpage;
    s32 xy2;
    u16 uv2;
    u16 pad2;
} PFT3;

typedef struct {
    u32 tag;
    u32 rgbc;
    s32 xy0;
    u16 uv0;
    u16 clut;
    s32 xy1;
    u16 uv1;
    u16 tpage;
    s32 xy2;
    u16 uv2;
    u16 pad2;
    s32 xy3;
    u16 uv3;
    u16 pad3;
} PFT4;

typedef struct {
    u32 tag;
    u32 rgbc;
    s32 xy0;
    s32 xy1;
} PL2;

#ifdef APE_NATIVE
#define SCR ((Scr *)(uintptr_t)psx_scratchpad)
#else
#define SCR ((Scr *)0x1F800000)
#endif
#define ABS(x) ((x) < 0 ? -(x) : (x))

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    PF3 *pF3;
    PF4 *pF4;
    PFT3 *pFT3;
    PFT4 *pFT4;
    PL2 *pL2;
} PacketCursor;

// Data other files use too (declared in their headers), defined in the file that owns it.
s32 D_80140468_modelViewX = 0;
s32 D_8014046C_modelViewZ = 0;

s16 Ski_DrawModel_8010F374(s16 n, s32 x, s32 y, s32 z, s32 ry, SVECTOR *pose, u32 *ot) {
    VECTOR boneOfs;
    VECTOR viewPos; // first the 0x800 scale vector
    SVECTOR sv;
    MATRIX mats[8];
    MATRIX m138;
    MATRIX m158;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    s32 pad[2];
    s32 sz;
    s16 i;
    s16 ret;
    s16 nv;
    s16 nf;
    SkiModel *hdr;
    SkiModelBone *bones;
    s32 *tab;
    s16 h;
    s16 cnt;
    u16 v;
    u16 w;
    s16 k;
    u16 *p;
    VECTOR *vec;
    MATRIX *m;
    s32 tx;
    s32 ty;
    s32 tz;
    s16 s;
    s32 zc;
    Scr *sc;
    s16 end;
    s16 *fl;
    PacketCursor prim;
    s16 code;
    Scr *sc1;
    Scr *sc2;
    Scr *sc3;
    u32 c0;
    u32 c1;
    u16 *uva;
    u16 *uvb;
    u16 tp;
    s16 cl;
    s16 clad;
    s16 key;

    hdr = D_8016F798_modelHeaders[n];
    bones = D_8016F7B0_modelBones[n];
    tab = D_80173A88_modelBoneOrigins[n];
    h = (pose[8].vy + pose[9].vy) / 2;
    sv.vx = 0;
    sv.vy = ry;
    sv.vz = 0;
    RotMatrix(&sv, &m138);
    m158 = D_80142C08_viewMatrix;
    viewPos.vx = viewPos.vy = viewPos.vz = 0x800;
    ScaleMatrix(&m158, &viewPos);
    MulMatrix(&m158, &m138);
    RotMatrix(pose, &m138);
    mats[0] = m158;
    MulMatrix(&mats[0], &m138);
    viewPos.vx = x * 2;
    viewPos.vy = (y - (h << 8)) * 2;
    viewPos.vz = z * 2;
    ApplyMatrixLV(&D_80142C08_viewMatrix, &viewPos, &viewPos);
    ApplyMatrixLV(&m158, (VECTOR *)&tab[1], &boneOfs);
    mats[0].t[0] = tx = D_80144E40_modelViewTrans.t[0] + (boneOfs.vx + viewPos.vx) / 1024;
    mats[0].t[1] = ty = D_80144E40_modelViewTrans.t[1] + (boneOfs.vy + viewPos.vy) / 1024;
    mats[0].t[2] = tz = D_80144E40_modelViewTrans.t[2] + (boneOfs.vz + viewPos.vz) / 1024;
    D_80140468_modelViewX = tx;
    D_8014046C_modelViewZ = tz - D_8014039E_geomScreen * 2;

    if (tz < D_8014039E_geomScreen || (D_801403CC_camDist + 0x1800) * 4 < tz ||
        (s = tz * 160 / D_8014039E_geomScreen, ret = tz >> 2, ABS(tx) - 0x20 > s) || s < ABS(ty) - 0x30) {
        return 0;
    }

    tab[25] = (bones[6].x + pose[8].vx) << 10;
    tab[26] = (bones[6].y + pose[8].vy) << 10;
    tab[27] = (bones[6].z + pose[8].vz) << 10;
    tab[29] = (bones[7].x + pose[9].vx) << 10;
    tab[30] = (bones[7].y + pose[9].vy) << 10;
    tab[31] = (bones[7].z + pose[9].vz) << 10;
    hdr->verts[42].vz = hdr->verts[43].vz = hdr->verts[40].vz + pose[10].vx;
    hdr->verts[52].vz = hdr->verts[53].vz = hdr->verts[50].vz + pose[10].vy;
    if (pose[10].vz < 0x80) {
        i = (0x80 - pose[10].vz) >> 2;
    } else {
        i = 0;
    }

    hdr->verts[42].vx = hdr->verts[40].vx - i;
    hdr->verts[43].vx = hdr->verts[41].vx + i;
    hdr->verts[52].vx = hdr->verts[50].vx + i;
    hdr->verts[53].vx = hdr->verts[51].vx - i;
    clad = (pose[10].vz >> 4) - 8;
    key = 0x7C20;
    p = D_80138658_modelBoneLists;
    m = mats;
    for (i = 0; i < 8; i++, m++) {
        cnt = *p++;
        while (cnt > 0) {
            w = *p++;
            k = w & 0x7FFF;
            vec = (VECTOR *)(&tab[k * 4] + 1);
            RotMatrix(&pose[k], &m138);
            v = w & 0x8000;
            if (v) {
                mats[k] = m158;
                MulMatrix(&mats[k], &m138);
                ApplyMatrixLV(&m158, vec, &boneOfs);
                mats[k].t[0] = D_80144E40_modelViewTrans.t[0] + (boneOfs.vx + viewPos.vx) / 1024;
                mats[k].t[1] = D_80144E40_modelViewTrans.t[1] + (boneOfs.vy + viewPos.vy) / 1024;
                mats[k].t[2] = D_80144E40_modelViewTrans.t[2] + (boneOfs.vz + viewPos.vz) / 1024;
            } else {
                mats[k] = *m;
                MulMatrix(&mats[k], &m138);
                ApplyMatrixLV(&mats[i], vec, &boneOfs);
                mats[k].t[0] = m->t[0] + boneOfs.vx / 1024;
                mats[k].t[1] = m->t[1] + boneOfs.vy / 1024;
                mats[k].t[2] = m->t[2] + boneOfs.vz / 1024;
            }

            // do/while(0) around the decrement: swaps the s4/s5 allocation of cnt and m; needed for the byte match
            do { cnt--; } while (0);
        }
    }

    nf = hdr->nfaces;
    nv = hdr->nverts;
    if (nv > 0x100) {
        return ret;
    }

    sc = SCR - 1;
    zc = mats[0].t[2];
    p = (u16 *)hdr->verts;
    gte_ldv0(p);

    for (i = 0; i < 8; i++) {
        SetRotMatrix(&mats[i]);
        SetTransMatrix(&mats[i]);
        gte_rtps_b();
        end = bones[i + 1].vertStart;
        for (v = bones[i].vertStart; (s16)v < end; ) {
            p += 4;
            sc++;
            v++;
            gte_ldv0(p);
            gte_stsxy(&sc->sxy);
            gte_stsz(&sz);
            gte_rtps();
            sz = sz - zc + 0x40;
            if (sz < 0) {
                sc->z = 0;
            } else {
                sc->z = sz;
                if (sc->z >= 0x7E) {
                    sc->z = 0x7D;
                }
            }
        }
    }

    {
    u32 *ot2;
    prim.b = D_80140464_modelPrimCursor;
    fl = (s16 *)(hdr->verts + nv);
    ot2 = ot + 62;

    for (i = 0; i < nf; i++) {
        code = *fl++;
        switch (code) {
        case 0x21:
            sc = &SCR[fl[0]];
            sc1 = &SCR[fl[1]];
            sc2 = &SCR[fl[2]];
            c0 = (u16)fl[3] | (fl[4] << 16);
            c1 = (u16)fl[5] | (fl[6] << 16);
            fl += 7;
            D_80140460_modelPrimWords += 5;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            prim.pF3->xy0 = sc->sxy;
            prim.pF3->xy1 = sc1->sxy;
            prim.pF3->xy2 = sc2->sxy;

            if (NormalClip(sc->sxy, sc1->sxy, sc2->sxy) >= 0) {
                prim.pF3->rgbc = c0;
            } else {
                prim.pF3->rgbc = c1;
            }

            prim.b[7] = 0x20;
            prim.b[3] = 4;
            AddPrim(ot2 - ((sc->z * 2 + sc1->z + sc2->z) >> 3), prim.b);
            prim.pF3++;
            break;
        case 0x25:
            sc = &SCR[fl[0]];
            sc1 = &SCR[fl[1]];
            sc2 = &SCR[fl[2]];
            tp = fl[3];
            cl = fl[4];
            uva = &fl[5];
            uvb = &fl[8];
            fl += 11;
            D_80140460_modelPrimWords += 8;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            prim.pFT3->xy0 = sc->sxy;
            prim.pFT3->xy1 = sc1->sxy;
            prim.pFT3->xy2 = sc2->sxy;

            if (NormalClip(sc->sxy, sc1->sxy, sc2->sxy) >= 0) {
                prim.pFT3->uv0 = uva[0];
                prim.pFT3->uv1 = uva[1];
                prim.pFT3->uv2 = uva[2];
            } else {
                prim.pFT3->uv0 = uvb[0];
                prim.pFT3->uv1 = uvb[1];
                prim.pFT3->uv2 = uvb[2];
            }

            prim.pFT3->tpage = tp;
            prim.pFT3->clut = cl;
            prim.b[7] = 0x25;
            prim.b[3] = 7;
            AddPrim(ot2 - AverageZ3(sc->z, sc1->z, sc2->z) * 2, prim.b);
            prim.pFT3++;
            break;
        case 0x29:
            sc = &SCR[fl[0]];
            sc1 = &SCR[fl[1]];
            sc2 = &SCR[fl[2]];
            sc3 = &SCR[fl[3]];
            c0 = (u16)fl[4] | (fl[5] << 16);
            c1 = (u16)fl[6] | (fl[7] << 16);
            fl += 8;
            D_80140460_modelPrimWords += 6;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            prim.pF4->xy0 = sc->sxy;
            prim.pF4->xy1 = sc1->sxy;
            prim.pF4->xy2 = sc2->sxy;
            prim.pF4->xy3 = sc3->sxy;

            if (NormalClip(sc->sxy, sc1->sxy, sc2->sxy) >= 0) {
                prim.pF4->rgbc = c0;
            } else {
                prim.pF4->rgbc = c1;
            }

            prim.b[7] = 0x28;
            prim.b[3] = 5;
            AddPrim(ot2 - ((sc->z + sc1->z + sc2->z + sc3->z) >> 3), prim.b);
            prim.pF4++;
            break;
        case 0x2D:
        case 0x2F:
            sc = &SCR[fl[0]];
            tp = fl[4];
            sc1 = &SCR[fl[1]];
            sc2 = &SCR[fl[2]];
            sc3 = &SCR[fl[3]];
            cl = fl[5];
            if (cl == key) {
                cl += clad;
            }

            uva = &fl[6];
            uvb = &fl[10];
            fl += 14;
            D_80140460_modelPrimWords += 10;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            prim.pFT4->xy0 = sc->sxy;
            prim.pFT4->xy1 = sc1->sxy;
            prim.pFT4->xy2 = sc2->sxy;
            prim.pFT4->xy3 = sc3->sxy;

            if (NormalClip(sc->sxy, sc1->sxy, sc2->sxy) >= 0) {
                prim.pFT4->uv0 = uva[0];
                prim.pFT4->uv1 = uva[1];
                prim.pFT4->uv2 = uva[2];
                prim.pFT4->uv3 = uva[3];
            } else {
                prim.pFT4->uv0 = uvb[0];
                prim.pFT4->uv1 = uvb[1];
                prim.pFT4->uv2 = uvb[2];
                prim.pFT4->uv3 = uvb[3];
            }

            prim.pFT4->tpage = tp;
            prim.pFT4->clut = cl;
            prim.b[7] = 0x2D;
            prim.b[3] = 9;
            AddPrim(ot2 - ((sc->z + sc1->z + sc2->z + sc3->z) >> 3), prim.b);
            prim.pFT4++;
            break;
        case 0x40:
            sc = &SCR[fl[0]];
            sc1 = &SCR[fl[1]];
            c0 = (u16)fl[2] | (fl[3] << 16);
            fl += 4;
            D_80140460_modelPrimWords += 4;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            prim.pL2->xy0 = sc->sxy;
            prim.pL2->xy1 = sc1->sxy;
            prim.pL2->rgbc = c0;
            prim.b[7] = 0x40;
            prim.b[3] = 3;
            AddPrim(ot2 - ((sc->z + sc1->z) >> 2), prim.b);
            prim.pL2++;
            break;
        }
    }
    }

    D_80140464_modelPrimCursor = prim.b;
    return ret;
}
