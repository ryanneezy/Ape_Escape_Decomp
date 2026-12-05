#include "ctx.h"
#include "boxer.h"
#include "boxing.h"

// Data other files use too (declared in their headers), defined in the file that owns it.
// The boxers' names by boxer id (0x14 of them).
u8 *D_8012F044_boxerNames[20] = {
    (u8 *)"BRUNO", (u8 *)"FUMP", (u8 *)"DON", (u8 *)"HENRI", (u8 *)"FRANK", (u8 *)"NAZZ", (u8 *)"RAGE", (u8 *)"BIFF",
    (u8 *)"ALI", (u8 *)"KING", (u8 *)"PUNCH", (u8 *)"MARVIE", (u8 *)"SUGAZ", (u8 *)"BAZ", (u8 *)"TY", (u8 *)"SKIP",
    (u8 *)"GLOVE", (u8 *)"BULLY", (u8 *)"DUFF", (u8 *)"HITMAN",
};

typedef struct {
    s16 posCmd;                         // 0xFF03 (-0xFD): text code FF0n = set position from the next two halfwords, then clut + n
    s16 x;                              // text x (centring flags in bits 14/15)
    s16 y;                              // text y
    s16 str[17];
} Msg;

static inline void text(s16 x, s16 y, s16 id) {
    Msg m;
    u8 *s;
    s16 i;
    u8 c;

    s = D_8012F044_boxerNames[id];

    for (i = 0; i < 15; i++) {
        c = *s++;
        if (c == 0) {
            break;
        }

        (&m.posCmd)[i + 3] = c;
    }

    (&m.posCmd)[i + 3] = -1;
    m.posCmd = -0xFD;
    m.x = x;
    m.y = y;
    Boxing_DrawText_80102150((u16 *)&m, PTOI(s32, (D_80135D50_hudOt + 0xE)), (struct Glyph *)D_8012C518_fontGlyphs, 0, D_80135D30_textClut, D_80135D1C_textTpage);
}

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_80135D0E_bannerTimer = 0;

void Boxing_DrawHud_80103A20(s16 advance) {
    s16 k;
    Boxer *o;
    s32 fa;
    s32 fb;
    s32 v;
    s32 w;
    s16 a;
    s16 b;
    s32 f;

    if ((D_80135D08_gameFlags & 0xB10) == 0x200) {
        text(0x14, 0xD4, D_80146380_boxers[0].id);
        text(0x412C, 0xD4, D_80146380_boxers[1].id);

        for (k = 0; k < 2; k++) {
            o = &D_80146380_boxers[k];
            v = (o->health << 3) >> 4;
            w = (o->maxHealth << 3) >> 4;
            fa = v & 0x3F;
            fb = w & 0x3F;
            a = (s16)v >> 6;
            if (a < 0) {
                fa = 0;
                a = 0;
            }

            b = (s16)w >> 6;
            if (b < 0) {
                fb = 0;
                b = 0;
            }

            o->healthBar[1][D_80135D98_bufIdx].w = b - a;
            o->healthBar[0][D_80135D98_bufIdx].w = a;
            o->healthBar[2][D_80135D98_bufIdx].w = 0x80 - b;

            if (k != 0) {
                o->healthBar[0][D_80135D98_bufIdx].x0 = 0xB4;
                o->healthBar[1][D_80135D98_bufIdx].x0 = a + 0xB4;
                o->healthBar[2][D_80135D98_bufIdx].x0 = b + 0xB4;
                o->healthBar[3][D_80135D98_bufIdx].x0 = a + 0xB4;
                o->healthBar[4][D_80135D98_bufIdx].x0 = b + 0xB4;
            } else {
                o->healthBar[0][D_80135D98_bufIdx].x0 = 0x8C - a;
                o->healthBar[1][D_80135D98_bufIdx].x0 = 0x8C - b;
                o->healthBar[2][D_80135D98_bufIdx].x0 = 0xC;
                o->healthBar[3][D_80135D98_bufIdx].x0 = 0x8B - a;
                o->healthBar[4][D_80135D98_bufIdx].x0 = 0x8B - b;
            }

            f = fa;
            if (f != 0) {
                (o->healthBar[3] + D_80135D98_bufIdx)->r0 = o->healthBar[1][0].r0 - (((o->healthBar[1][0].r0 - o->healthBar[0][0].r0) * f) >> 6);
                (o->healthBar[3] + D_80135D98_bufIdx)->g0 = o->healthBar[1][0].g0 - (((o->healthBar[1][0].g0 - o->healthBar[0][0].g0) * f) >> 6);
                (o->healthBar[3] + D_80135D98_bufIdx)->b0 = o->healthBar[1][0].b0 - (((o->healthBar[1][0].b0 - o->healthBar[0][0].b0) * f) >> 6);
                AddPrim(D_80135D50_hudOt + 0xE, &o->healthBar[3][D_80135D98_bufIdx]);
            }

            f = fb;
            if (f != 0) {
                (o->healthBar[4] + D_80135D98_bufIdx)->r0 = o->healthBar[2][0].r0 - (((o->healthBar[2][0].r0 - o->healthBar[1][0].r0) * f) >> 6);
                (o->healthBar[4] + D_80135D98_bufIdx)->g0 = o->healthBar[2][0].g0 - (((o->healthBar[2][0].g0 - o->healthBar[1][0].g0) * f) >> 6);
                (o->healthBar[4] + D_80135D98_bufIdx)->b0 = o->healthBar[2][0].b0 - (((o->healthBar[2][0].b0 - o->healthBar[1][0].b0) * f) >> 6);
                AddPrim(D_80135D50_hudOt + 0xE, &o->healthBar[4][D_80135D98_bufIdx]);
            }

            AddPrim(D_80135D50_hudOt + 0xE, &o->healthBar[0][D_80135D98_bufIdx]);
            AddPrim(D_80135D50_hudOt + 0xE, &o->healthBar[1][D_80135D98_bufIdx]);
            AddPrim(D_80135D50_hudOt + 0xE, &o->healthBar[2][D_80135D98_bufIdx]);
        }

        Boxing_DrawSprite_80101F00((u32 *)(D_80135D50_hudOt + 0xE), -0x7F60, 0xE0, 0x1E);
    }

    if (D_80135D0E_bannerTimer != 0) {
        if (advance != 0) {
            D_80135D0E_bannerTimer--;
        }

        Boxing_DrawSpriteList_80101D1C((s16 *)D_80135D10_bannerSprites);
    }
}
