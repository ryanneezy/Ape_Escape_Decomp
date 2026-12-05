#include "ctx.h"
#include "boxing.h"

void Boxing_PrintText_80104BA4(void *msg) {
    Boxing_DrawText_80102150(msg, PTOI(s32, (D_80135D50_hudOt + 0xE)), (struct Glyph *)D_8012C518_fontGlyphs, 0, D_80135D30_textClut, D_80135D1C_textTpage);
}
