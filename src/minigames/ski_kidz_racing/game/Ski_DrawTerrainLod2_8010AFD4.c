#include "ctx.h"
#include "gte_extra.h"
#include "ski.h"

typedef struct {
    s16 sx;
    s16 sy;
    s16 z;
    u16 flag;
} SPEnt;

typedef struct {
    u8 tag0;
    u8 tag1;
    u8 tag2;
    u8 len;
    u32 rgb0;
    u32 xy0;
    u8 u0, v0;
    u16 clut;
    u32 rgb1;
    u32 xy1;
    u8 u1, v1;
    u16 tpage;
    u32 rgb2;
    u32 xy2;
    u8 u2, v2;
    u16 pad0;
    u32 rgb3;
    u32 xy3;
    u8 u3, v3;
    u16 pad1;
} PolyGT4;

typedef struct {
    u8 tag0;
    u8 tag1;
    u8 tag2;
    u8 len;
    u32 rgb0;
    u32 xy0;
    u16 uv0;
    u16 clut;
    u32 rgb1;
    u32 xy1;
    u16 uv1;
    u16 tpage;
    u32 rgb2;
    u32 xy2;
    u16 uv2;
    u16 pad0;
    u32 rgb3;
    u32 xy3;
    u16 uv3;
    u16 pad1;
} PolyGT4w;

typedef struct {
    u8 tag0;
    u8 tag1;
    u8 tag2;
    u8 len;
    u8 r0, g0, b0, code;
    u32 xy0;
    u16 uv0;
    u16 clut;
    u32 rgb1;
    u32 xy1;
    u16 uv1;
    u16 tpage;
    u32 rgb2;
    u32 xy2;
    u16 uv2;
    u16 pad0;
} PolyGT3;

void Ski_DrawTerrainLod2_8010AFD4(s16 x, s16 y, s16 left, s16 right, s16 top, s16 bottom) {
    SVECTOR v[4];
    u32 *t;
    s16 i;
    s16 j;
    s32 z;
    s32 zoff;
    s16 zmin;
    s8 *row;
    u8 *row0;
    u8 *row1;
    u8 *row2;
    SPEnt *e;
    PolyGT4w *pk;
    PolyGT4 *pq;
    PolyGT3 *pt;
    u16 uv;
    s16 xi;
    s32 zz;
    u32 *ot;
    u32 c0, c1, c2, c3, cm;
    s32 xy0, mid;
    s32 n;
    s32 n2;

    #ifdef APE_NATIVE
    e = (SPEnt *)(uintptr_t)psx_scratchpad - 1;
    #else
    e = (SPEnt *)0x1F800000 - 1;
    #endif
    zmin = D_8014039E_geomScreen >> 3;
    zoff = D_8014039E_geomScreen >> 1;
    v[0].vz = y << 7;
    j = 0;
    do {
        i = 0;
        v[0].vx = x << 7;
        row = D_8015F240_heightMap[(y + j + 0x80) & 0xFF];
        v[0].vy = row[(x + 0x80) & 0xFF] * 3;
        do {
            gte_ldv0(v);
            e++;
            gte_rtps_b();
            *(u32 *)&e->z = 0;
            v[0].vx += 0x100;
            i += 2;
            v[0].vy = row[(x + i + 0x80) & 0xFF] * 3;
            gte_stsxy2(&e->sx);
            gte_ReadSZ3_io(z);

            if ((u16)e->sx >= 0x141) {
                if (e->sx < 0) {
                    e->flag = SKI_CLIP_LEFT;
                } else {
                    e->flag = SKI_CLIP_RIGHT;
                }
            }

            z -= zoff;
            if (z < 0) {
                e->flag = 0xF;
            } else {
                e->z = z >> 4;
                if (e->z >= 0x400) {
                    e->z = 0x3FF;
                }
            }
        } while (i < 9);

        j += 2;
        v[0].vz += 0x100;
    } while (j < 9);

    #ifdef APE_NATIVE
    e = (SPEnt *)(uintptr_t)psx_scratchpad;
    #else
    e = (SPEnt *)0x1F800000;
    #endif
    t = D_801403A4_curOt + 0x401;
    j = 0;
    do {
        row0 = D_801458C0_terrainShades[(y + j + 0x80) & 0xFF];
        row1 = D_801458C0_terrainShades[(y + j + 0x81) & 0xFF];
        row2 = D_801458C0_terrainShades[(y + j + 0x82) & 0xFF];
        i = 0;
        do {
            if (!(e[0].flag & e[1].flag & e[5].flag & e[6].flag)) {
                xi = x + i + 0x80;
                zz = (e[0].z + e[6].z) >> 1;
                if (zz >= zmin) {
                    D_80140398_terrainPrimIdx -= 0xD;
                    n = D_80140398_terrainPrimIdx << 2;

                    if (D_80140398_terrainPrimIdx < 0) {
                        return;
                    }

                    pk = (PolyGT4w *)((u8 *)D_80140388_terrainPrims + n);
                    pk->xy0 = *(u32 *)&e[0].sx;
                    pk->xy1 = *(u32 *)&e[1].sx;
                    pk->xy2 = *(u32 *)&e[5].sx;
                    pk->xy3 = *(u32 *)&e[6].sx;
                    pk->rgb0 = *(D_80155940_terrainFogColors[e[0].z >> 3] + row0[xi & 0xFF]);
                    pk->rgb1 = *(D_80155940_terrainFogColors[e[1].z >> 3] + row0[(xi + 2) & 0xFF]);
                    pk->rgb2 = *(D_80155940_terrainFogColors[e[5].z >> 3] + row2[xi & 0xFF]);
                    pk->rgb3 = *(D_80155940_terrainFogColors[e[6].z >> 3] + row2[(xi + 2) & 0xFF]);
                    pk->clut = 0x7827;
                    pk->tpage = 0x15;
                    uv = (i << 3) | (j << 11);
                    pk->uv0 = uv + 0x88;
                    pk->uv1 = uv + 0x98;
                    pk->uv2 = uv + 0x1088;
                    pk->uv3 = uv + 0x1098;
                    pk->len = 0xC;
                    AddPrim(t - zz, pk);
                } else {
                    D_80140398_terrainPrimIdx -= 0x1A;
                    if (D_80140398_terrainPrimIdx < 0) {
                        return;
                    }

                    pq = (PolyGT4 *)&D_80140388_terrainPrims[D_80140398_terrainPrimIdx];
                    ot = t - zz;
                    xy0 = *(u32 *)&e[0].sx;
                    mid = ((xy0 + *(s32 *)&e[5].sx + *(s32 *)&e[1].sx + *(s32 *)&e[6].sx) >> 2) & 0x3FFF3FFF;
                    c0 = *(D_80155940_terrainFogColors[e[0].z >> 3] + row0[xi & 0xFF]);
                    c1 = *(D_80155940_terrainFogColors[e[1].z >> 3] + row0[(xi + 2) & 0xFF]);
                    c2 = *(D_80155940_terrainFogColors[e[5].z >> 3] + row2[xi & 0xFF]);
                    c3 = *(D_80155940_terrainFogColors[e[6].z >> 3] + row2[(xi + 2) & 0xFF]);
                    cm = *(D_80155940_terrainFogColors[(e[0].z + e[6].z) >> 4] + row1[xi & 0xFF]);
                    pq->xy0 = xy0;
                    pq->xy1 = *(u32 *)&e[1].sx;
                    pq->xy2 = mid;
                    pq->xy3 = *(u32 *)&e[6].sx;
                    pq->rgb0 = c0;
                    pq->rgb1 = c1;
                    pq->rgb2 = cm;
                    pq->rgb3 = c3;
                    pq->clut = 0x7827;
                    pq->tpage = 0x15;
                    pq->u0 = (i << 3) + 0x88;
                    pq->u2 = (i << 3) + 0x90;
                    pq->u3 = (i << 3) + 0x98;
                    pq->u1 = (i << 3) + 0x98;
                    pq->v0 = (j << 3) + 0x88;
                    pq->v1 = (j << 3) + 0x88;
                    pq->v2 = (j << 3) + 0x90;
                    pq->v3 = (j << 3) + 0x98;
                    pq->len = 0xC;
                    AddPrim(ot, pq);
                    pq++;
                    pq->xy0 = *(u32 *)&e[0].sx;
                    pq->xy1 = *(u32 *)&e[5].sx;
                    pq->xy2 = mid;
                    pq->xy3 = *(u32 *)&e[6].sx;
                    pq->rgb0 = c0;
                    pq->rgb1 = c2;
                    pq->rgb2 = cm;
                    pq->rgb3 = c3;
                    pq->clut = 0x7827;
                    pq->tpage = 0x15;
                    pq->u0 = (i << 4) + 0x88;
                    pq->u1 = (i << 4) + 0x88;
                    pq->u2 = (i << 4) + 0x90;
                    pq->u3 = (i << 4) + 0x98;
                    pq->v0 = (j << 4) + 0x88;
                    pq->v2 = (j << 4) + 0x90;
                    pq->v1 = (j << 4) + 0x98;
                    pq->v3 = (j << 4) + 0x98;
                    pq->len = 0xC;
                    AddPrim(ot, pq);
                }
            }

            e++;
            i += 2;
        } while (i < 8);

        e++;
        j += 2;
    } while (j < 8);

    if (top > 0 || bottom > 0) {
        if (top > 0) {
            #ifdef APE_NATIVE
            e = (SPEnt *)(uintptr_t)psx_scratchpad;
            #else
            e = (SPEnt *)0x1F800000;
            #endif
            row0 = D_801458C0_terrainShades[(y + 0x80) & 0xFF];
        } else {
            #ifdef APE_NATIVE
            e = (SPEnt *)(uintptr_t)psx_scratchpad + 20;
            #else
            e = (SPEnt *)0x1F800000 + 20;
            #endif
            row0 = D_801458C0_terrainShades[(y + 0x88) & 0xFF];
        }

        i = 0;
        do {
            if (!(e[0].flag & e[1].flag & e[2].flag)) {
                D_80140398_terrainPrimIdx -= 0xA;
                n2 = D_80140398_terrainPrimIdx << 2;

                if (D_80140398_terrainPrimIdx < 0) {
                    return;
                }

                pt = (PolyGT3 *)D_80140388_terrainPrims;
                pt = (PolyGT3 *)((u8 *)pt + n2);
                pt->xy0 = *(u32 *)&e[0].sx;
                pt->xy1 = *(u32 *)&e[1].sx;
                pt->xy2 = *(u32 *)&e[2].sx;
                *(u32 *)&pt->r0 = *(D_80155940_terrainFogColors[e[0].z >> 3] + row0[(x + i + 0x80) & 0xFF]);
                pt->rgb1 = *(D_80155940_terrainFogColors[e[1].z >> 3] + row0[(x + i + 0x82) & 0xFF]);
                pt->rgb2 = *(D_80155940_terrainFogColors[e[2].z >> 3] + row0[(x + i + 0x84) & 0xFF]);
                pt->clut = 0x7827;
                pt->tpage = 0x15;
                pt->uv0 = (i << 3) + 0x88;
                pt->uv1 = (i << 3) + 0x498;
                pt->uv2 = (i << 3) + 0xA8;
                pt->code = GPU_CODE_POLY_GT3;
                pt->len = 9;
                AddPrim(t - e[1].z, pt);
            }

            e += 2;
            i += 4;
        } while (i < 8);
    }

    if (left > 0 || right > 0) {
        if (left > 0) {
            #ifdef APE_NATIVE
            e = (SPEnt *)(uintptr_t)psx_scratchpad;
            #else
            e = (SPEnt *)0x1F800000;
            #endif
            row0 = &D_801458C0_terrainShades[0][(x + 0x80) & 0xFF];
        } else {
            #ifdef APE_NATIVE
            e = (SPEnt *)(uintptr_t)psx_scratchpad + 4;
            #else
            e = (SPEnt *)0x1F800000 + 4;
            #endif
            row0 = &D_801458C0_terrainShades[0][(x + 0x88) & 0xFF];
        }

        j = 0;
        do {
            if (!(e[0].flag & e[5].flag & e[10].flag)) {
                D_80140398_terrainPrimIdx -= 0xA;
                n2 = D_80140398_terrainPrimIdx << 2;

                if (D_80140398_terrainPrimIdx < 0) {
                    return;
                }

                pt = (PolyGT3 *)D_80140388_terrainPrims;
                pt = (PolyGT3 *)((u8 *)pt + n2);
                pt->xy0 = *(u32 *)&e[0].sx;
                pt->xy1 = *(u32 *)&e[5].sx;
                pt->xy2 = *(u32 *)&e[10].sx;
                *(u32 *)&pt->r0 = *(D_80155940_terrainFogColors[e[0].z >> 3] + row0[((y + j + 0x80) & 0xFF) << 8]);
                pt->rgb1 = *(D_80155940_terrainFogColors[e[5].z >> 3] + row0[((y + j + 0x82) & 0xFF) << 8]);
                pt->rgb2 = *(D_80155940_terrainFogColors[e[10].z >> 3] + row0[((y + j + 0x84) & 0xFF) << 8]);
                pt->clut = 0x7827;
                pt->tpage = 0x15;
                pt->uv0 = (j << 3) + 0x88;
                pt->uv2 = (j << 3) + 0x2088;
                pt->uv1 = (j << 3) + 0x108C;
                pt->code = GPU_CODE_POLY_GT3;
                pt->len = 9;
                AddPrim(t - e[5].z, pt);
            }

            e += 10;
            j += 4;
        } while (j < 8);
    }
}
