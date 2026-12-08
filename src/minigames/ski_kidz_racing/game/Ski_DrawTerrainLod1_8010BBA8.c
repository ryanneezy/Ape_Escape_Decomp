#include "ctx.h"
#include "gte_extra.h"
#include "libgpu.h"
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

void Ski_DrawTerrainLod1_8010BBA8(s16 x, s16 y) {
    SVECTOR v[4];
    s16 i;
    s16 j;
    s32 z;
    s8 *row;
    u8 *row0;
    u8 *row1;
    SPEnt *e;
    PolyGT4 *pk;
    u32 *t;
    u16 uv;
    s16 xi;

    #ifdef APE_NATIVE
    e = (SPEnt *)(uintptr_t)psx_scratchpad - 1;
    #else
    e = (SPEnt *)0x1F800000 - 1;
    #endif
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
            gte_ReadSZ3_io(z);

            if ((u16)e->sx >= 0x141) {
                if (e->sx < 0) {
                    e->flag = SKI_CLIP_LEFT;
                } else {
                    e->flag = SKI_CLIP_RIGHT;
                }
            }

            z -= D_8014039E_geomScreen >> 1;
            if (z < 0) {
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
                D_80140398_terrainPrimIdx -= 0xD;
                if (D_80140398_terrainPrimIdx < 0) {
                    return;
                }

                pk = (PolyGT4 *)&D_80140388_terrainPrims[D_80140398_terrainPrimIdx];
                pk->xy0 = *(u32 *)&e[0].sx;
                pk->xy1 = *(u32 *)&e[1].sx;
                pk->xy2 = *(u32 *)&e[3].sx;
                pk->xy3 = *(u32 *)&e[4].sx;
                pk->rgb0 = *(D_80155940_terrainFogColors[e[0].z >> 3] + row0[xi & 0xFF]);
                pk->rgb1 = *(D_80155940_terrainFogColors[e[1].z >> 3] + row0[(xi + 4) & 0xFF]);
                pk->rgb2 = *(D_80155940_terrainFogColors[e[3].z >> 3] + row1[xi & 0xFF]);
                pk->rgb3 = *(D_80155940_terrainFogColors[e[4].z >> 3] + row1[(xi + 4) & 0xFF]);
                pk->clut = 0x7827;
                pk->tpage = 0x15;
                uv = (i << 3) | ((j << 11) + 0x88);
                pk->uv0 = uv;
                pk->uv1 = uv + 0x20;
                pk->uv2 = uv + 0x2000;
                pk->uv3 = uv + 0x2020;
                pk->len = 0xC;
                AddPrim(t - ((e[0].z + e[4].z) >> 1), pk);
            }

            e++;
            i += 4;
        } while (i < 8);

        e++;
        j += 4;
    } while (j < 8);
}
