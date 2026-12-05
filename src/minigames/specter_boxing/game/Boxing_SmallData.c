// Small data the game's code reaches through lui/%lo instead of $gp: every file that uses these objects sees them
// without a size, so the original defined them in a file that does not use them. This file holds only their
// definitions (a data-only unit).

#include "ctx.h"
#include "boxing.h"

// Data other files use too (declared in their headers or their own files), defined in the file that owns it.
// A sprite list for Boxing_DrawSpriteList_80101D1C (format in Boxing_ShowBanner_80104A04.c), and the one-entry table
// that holds it.
s16 D_8012C4F8[] = { -32608, 56, 12, -1, 0 };
s32 D_8012C514_downSpriteLists[] = { PTOI(s32, D_8012C4F8)};
s16 D_8012CD10_basePose4X[] = { 256 };
s16 D_8012D02C_modeActions[] = { 3, -1, -2, -2 };
// Small-motor patterns: 8 rows of 8 frames, read as [((frame >> 1) & 7) + k * 8] with k = level >> 5 clamped to 7 by
// Boxing_UpdateVibration_80113188 (row 0, k = 0, is never read).
u8 D_8012EE20_vibPatterns[0x40] = {
    0, 0, 0, 1, 0, 0, 0, 0,
    0, 1, 0, 0, 0, 1, 0, 0,
    0, 0, 1, 0, 1, 0, 0, 1,
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 1, 0, 1, 1, 0, 1, 0,
    0, 1, 1, 1, 0, 1, 1, 1,
    0, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1,
};
// Ends here: Boxing_DrawFrame_80114F98 picks [(flags >> 8) & 0xF], but all 8 calls in MINI2 (Boxing_SelectBoxer,
// Boxing_ModeSelect, Boxing_PauseMenu, Boxing_DrawWindow and the inline in mini2_inline.h) pass flags 0xF, so it reads
// [0] only.
u32 D_8012EEB8_frameColors[] = { 0xE0FF, 0xFFE000 };
u8 D_80135C44_powerDigitWidths[] = { 12, 12, 17, 0 };
u8 D_80135C48_hitsDigitWidths[] = { 12, 12, 12, 0 };

