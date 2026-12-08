#include "ctx.h"
#include "libgpu.h"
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
} PolyGT4;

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

void Ski_DrawTerrainLod3_8010BFC0(s16 x, s16 y, s16 left, s16 right, s16 top, s16 bottom) {
    SVECTOR v[4];
    s16 i;
    s16 j;
    s32 z;
    s32 zoff;
    s8 *row;
    u8 *row0;
    u8 *row1;
    SPEnt *e;
    PolyGT4 *pk;
    PolyGT3 *pt;
    u32 *t;
    u16 uv;
    s16 xi;
    s32 zz;
    u32 *q;
    s32 n;

    #ifdef APE_NATIVE
    e = (SPEnt *)(uintptr_t)psx_scratchpad - 1;
    #else
    e = (SPEnt *)0x1F800000 - 1;
    #endif
    zoff = (D_8014039E_geomScreen >> 1) - 0x80;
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
            v[0].vx += 0x200;
            i += 4;
            v[0].vy = row[(x + i + 0x80) & 0xFF] * 3;
            gte_stsxy2(&e->sx);

            if ((u16)e->sx >= 0x141) {
                if (e->sx < 0) {
                    e->flag = SKI_CLIP_LEFT;
                } else {
                    e->flag = SKI_CLIP_RIGHT;
                }
            }

            if (e->sy > 0x200) {
                e->sy = 0x200;
            }

            gte_ReadSZ3_io(z);
            z -= zoff;
            if (z < 0x40) {
                e->flag = 0xF;
            } else {
                e->z = z >> 4;
                if (e->z >= 0x400) {
                    e->z = 0x3FF;
                }
            }
        } while (i < 9);

        j += 4;
        v[0].vz += 0x200;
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
        row1 = D_801458C0_terrainShades[(y + j + 0x84) & 0xFF];
        i = 0;
        do {
            if (!(e[0].flag & e[1].flag & e[3].flag & e[4].flag)) {
                xi = x + i + 0x80;
                zz = (e[0].z + e[4].z) >> 1;
                D_80140398_terrainPrimIdx -= 0xD;
                if (D_80140398_terrainPrimIdx < 0) {
                    return;
                }

                pk = (PolyGT4 *)&D_80140388_terrainPrims[D_80140398_terrainPrimIdx];
                pk->xy0 = *(u32 *)&e[0].sx;
                pk->xy1 = *(u32 *)&e[1].sx;
                pk->xy2 = *(u32 *)&e[3].sx;
                pk->xy3 = *(u32 *)&e[4].sx;
                pk->rgb0 = D_80159940_terrainFogRow64[row0[xi & 0xFF]];
                pk->rgb1 = D_80159940_terrainFogRow64[row0[(xi + 4) & 0xFF]];
                pk->rgb2 = D_80159940_terrainFogRow64[row1[xi & 0xFF]];
                pk->rgb3 = D_80159940_terrainFogRow64[row1[(xi + 4) & 0xFF]];
                pk->clut = 0x7827;
                pk->tpage = 0x15;
                uv = (i << 3) | ((j << 11) + 0x88);
                pk->uv0 = uv;
                pk->uv1 = uv + 0x20;
                pk->uv2 = uv + 0x2000;
                pk->uv3 = uv + 0x2020;
                pk->len = 0xC;
                AddPrim(t - zz, pk);
            }

            e++;
            i += 4;
        } while (i < 8);

        e++;
        j += 4;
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
            e = (SPEnt *)(uintptr_t)psx_scratchpad + 6;
            #else
            e = (SPEnt *)0x1F800000 + 6;
            #endif
            row0 = D_801458C0_terrainShades[(y + 0x88) & 0xFF];
        }

        if (!(e[0].flag & e[1].flag & e[2].flag)) {
            D_80140398_terrainPrimIdx -= 0xA;
            n = D_80140398_terrainPrimIdx << 2;

            if (D_80140398_terrainPrimIdx < 0) {
                return;
            }

            q = D_80140388_terrainPrims;
            pt = (PolyGT3 *)((u8 *)q + n);
            pt->xy0 = *(u32 *)&e[0].sx;
            pt->xy1 = *(u32 *)&e[1].sx;
            pt->xy2 = *(u32 *)&e[2].sx;
            *(u32 *)&pt->r0 = D_80159940_terrainFogRow64[row0[(x + 0x80) & 0xFF]];
            pt->rgb1 = D_80159940_terrainFogRow64[row0[(x + 0x84) & 0xFF]];
            pt->rgb2 = D_80159940_terrainFogRow64[row0[(x + 0x88) & 0xFF]];
            pt->clut = 0x7827;
            pt->tpage = 0x15;
            pt->uv0 = 0x88;
            pt->uv1 = 0x4A8;
            pt->uv2 = 0xC8;
            pt->code = GPU_CODE_POLY_GT3;
            pt->len = 9;
            AddPrim(t - e[1].z, pt);
        }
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
            e = (SPEnt *)(uintptr_t)psx_scratchpad + 2;
            #else
            e = (SPEnt *)0x1F800000 + 2;
            #endif
            row0 = &D_801458C0_terrainShades[0][(x + 0x88) & 0xFF];
        }

        if (!(e[0].flag & e[3].flag & e[6].flag)) {
            D_80140398_terrainPrimIdx -= 0xA;
            n = D_80140398_terrainPrimIdx << 2;

            if (D_80140398_terrainPrimIdx < 0) {
                return;
            }

            q = D_80140388_terrainPrims;
            pt = (PolyGT3 *)((u8 *)q + n);
            pt->xy0 = *(u32 *)&e[0].sx;
            pt->xy1 = *(u32 *)&e[3].sx;
            pt->xy2 = *(u32 *)&e[6].sx;
            *(u32 *)&pt->r0 = D_80159940_terrainFogRow64[*(row0 + (((y + 0x80) & 0xFF) << 8))];
            pt->rgb1 = D_80159940_terrainFogRow64[*(row0 + (((y + 0x84) & 0xFF) << 8))];
            pt->rgb2 = D_80159940_terrainFogRow64[*(row0 + (((y + 0x88) & 0xFF) << 8))];
            pt->clut = 0x7827;
            pt->tpage = 0x15;
            pt->uv0 = 0x88;
            pt->uv1 = 0x208C;
            pt->uv2 = 0x4088;
            pt->code = GPU_CODE_POLY_GT3;
            pt->len = 9;
            AddPrim(t - e[3].z, pt);
        }
    }
}
