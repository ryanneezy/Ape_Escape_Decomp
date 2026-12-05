#include "ctx.h"
#include "boxing.h"

typedef struct {
    s16 posCmd;                         // 0xFF03 (-0xFD): text code FF0n = set position from the next two halfwords, then clut + n
    s16 x;                              // text x (centring flags in bits 14/15)
    s16 y;                              // text y
    s16 str[17];
} Msg;

void Boxing_PrintBoxerName_80104BE4(s16 x, s16 y, s16 id) {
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

