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


void Ski_DrawTerrainLod4_8010C6D0(s16 x, s16 y) {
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
    s16 z0;
    s16 z3;
    u32 *t;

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
            *(u32 *)&e->z = 0x80000000;
            v[0].vx += 0x400;
            i += 8;
            v[0].vy = row[(x + i + 0x80) & 0xFF] * 3;
            gte_stsxy2(&e->sx);

            if ((u16)e->sx >= 0x141 || (u16)e->sy >= 0x101) {
                e->flag = 0;
            }

            gte_ReadSZ3_io(z);
            z -= zoff;
            if (z < 0) {
                e->flag = 0;
            } else {
                e->z = z >> 4;
                if (e->z >= 0x400) {
                    e->z = 0x3FF;
                }
            }
        } while (i < 9);

        v[0].vz += 0x400;
        j += 8;
    } while (j < 9);

    #ifdef APE_NATIVE
    e = (SPEnt *)(uintptr_t)psx_scratchpad;
    #else
    e = (SPEnt *)0x1F800000;
    #endif
    t = D_801403A4_curOt + 0x401;
    row0 = D_801458C0_terrainShades[(y + 0x80) & 0xFF];
    row1 = D_801458C0_terrainShades[(y + 0x88) & 0xFF];

    if ((e[0].flag | e[1].flag | e[2].flag | e[3].flag) == 0) {
        return;
    }

    D_80140398_terrainPrimIdx -= 0xD;
    if (D_80140398_terrainPrimIdx < 0) {
        return;
    }

    pk = (PolyGT4 *)&D_80140388_terrainPrims[D_80140398_terrainPrimIdx];
    pk->xy0 = *(u32 *)&e[0].sx;
    pk->xy1 = *(u32 *)&e[1].sx;
    pk->xy2 = *(u32 *)&e[2].sx;
    pk->xy3 = *(u32 *)&e[3].sx;
    pk->rgb0 = D_80159940_terrainFogRow64[row0[(x + 0x80) & 0xFF]];
    pk->rgb1 = D_80159940_terrainFogRow64[row0[(x + 0x88) & 0xFF]];
    pk->rgb2 = D_80159940_terrainFogRow64[row1[(x + 0x80) & 0xFF]];
    pk->rgb3 = D_80159940_terrainFogRow64[row1[(x + 0x88) & 0xFF]];
    pk->clut = 0x7827;
    pk->tpage = 0x15;
    pk->uv0 = 0x88;
    pk->uv1 = 0xC8;
    pk->uv2 = 0x4088;
    pk->uv3 = 0x40C8;
    pk->len = 0xC;
    z0 = e[0].z;
    z3 = e[3].z;
    AddPrim(t - ((z0 + z3) >> 1), pk);
}
