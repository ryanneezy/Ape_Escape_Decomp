// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_AddPrim
#define DECLARES_SetDrawMode
#define DECLARES_D_80135EA0_textures
#include "ctx.h"
#include "libgpu.h"
#include "mini2_sprt.h"

// Declared as unprototyped (no argument conversions) (Sony's declaration in libgpu.h: void AddPrim(void *ot, void *p)):
// the shipped code in this file needs it.
extern void AddPrim();

// Declared as unprototyped (no argument conversions) (Sony's declaration in libgpu.h: void SetDrawMode(DR_MODE *p, int
// dfe, int dtd, int tpage, RECT *tw)): the shipped code in this file needs it.
extern void SetDrawMode();

// Declared as `u16 D_80135EA0_textures[]` (boxing.h declares `Tex D_80135EA0_textures[]`): the shipped code in this
// file needs it.
// D_80135EA0_textures is a Tex array (boxing.h); this drawer reads an entry as eight halfwords (t[0] tpage, t[1] clut,
// t[2] / t[3] image size, t[4] uv0): Tex member reads schedule differently in the bytes
extern u16 D_80135EA0_textures[];

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
// Sprite lists for Boxing_DrawSpriteList_80101D1C: {x, y, texture, -1} draws the whole texture, {x, y, texture, u, v, w,
// h} a part of it; an x or y with 0x8000 set is a centre; a 0 ends the list.
s16 D_8012C48C_fightBanner[] = { -32608, -32640, 9, -1, 0 };
s16 D_8012C498_round1Banner[] = { 93, 112, 10, 0, 0, 100, 26, 203, 112, 10, 0, 26, 24, 26, 0 };
s16 D_8012C4B8_round2Banner[] = { 93, 112, 10, 0, 0, 100, 26, 203, 112, 10, 24, 26, 24, 26, 0 };
s16 D_8012C4D8_round3Banner[] = { 93, 112, 10, 0, 0, 100, 26, 203, 112, 10, 48, 26, 24, 26, 0 };
s32 D_8012C504_bannerLists[] = { PTOI(s32, D_8012C48C_fightBanner), PTOI(s32, D_8012C498_round1Banner), PTOI(s32, D_8012C4B8_round2Banner), PTOI(s32, D_8012C4D8_round3Banner)};

// Data other files use too (declared in their headers), defined in the file that owns it.
s32 D_80135D10_bannerSprites = 0;

void Boxing_ShowBanner_80104A04(s16 idx, s16 val) {
    D_80135D0E_bannerTimer = val;
    D_80135D10_bannerSprites = D_8012C504_bannerLists[idx];
}

void Boxing_DrawBanner_80104A2C(s16 flag) {
    if (D_80135D0E_bannerTimer != 0) {
        if (flag != 0) {
            D_80135D0E_bannerTimer--;
        }

        Boxing_DrawSpriteList_80101D1C((s16 *)D_80135D10_bannerSprites);
    }
}

void Boxing_DrawSpriteFlags_80104A6C(s32 ot, s16 x, s16 y, s16 idx, u16 code) {
    u16 *t = &D_80135EA0_textures[idx * 8];
    s16 w;
    s16 h;
    s16 px;
    s16 py;

    w = (s16)t[2] * (4 >> ((t[0] >> 7) & 3));
    h = t[3];
    px = x;
    py = y;

    if (x < 0) {
        px = (x & 0x7FFF) - (w >> 1);
    }

    if (y < 0) {
        py = (y & 0x7FFF) - (h >> 1);
    }

    D_80135D28_primCursor->code = code | 0x64;
    setlen(D_80135D28_primCursor, 4);
    D_80135D28_primCursor->x0 = px;
    D_80135D28_primCursor->y0 = py;
    D_80135D28_primCursor->u0 = t[4];
    D_80135D28_primCursor->v0 = t[4] >> 8;
    D_80135D28_primCursor->w = w;
    D_80135D28_primCursor->h = h;
    D_80135D28_primCursor->clut = t[1];
    AddPrim(ot, D_80135D28_primCursor);
    D_80135D28_primCursor++;
    SetDrawMode(D_80135D28_primCursor, 0, 1, (s16)t[0], 0);
    AddPrim(ot, D_80135D28_primCursor);
    D_80135D28_primCursor = (SPRT *)((DR_MODE *)D_80135D28_primCursor + 1);
}
