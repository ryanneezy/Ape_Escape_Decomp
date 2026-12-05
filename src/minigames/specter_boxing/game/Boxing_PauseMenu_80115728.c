// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Boxing_DrawMenu_801154EC
#include "ctx.h"
#include "libgpu.h"
#include "boxing.h"
#include "padbuttons.h"

// Declared as taking flags as s32 (the definition takes u16): the shipped code in this file needs it.
void Boxing_DrawMenu_801154EC(s32 *m, s32 flags, RECT *r);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
// "CONTINUE"
u16 D_8012F1B0_pauseContinueText[] = { 0xFF00, 0x80A0, 112, 67, 79, 78, 84, 73, 78, 85, 69, 0xFFFF };
// "QUIT"
u16 D_8012F1C8_pauseQuitText[] = { 0xFF00, 0x80A0, 132, 81, 85, 73, 84, 0xFFFF };
// "CONTINUE"
u16 D_8012F1D8_trainingVsContinueText[] = { 0xFF00, 0x80A0, 112, 67, 79, 78, 84, 73, 78, 85, 69, 0xFFFF };
// "QUIT"
u16 D_8012F1F0_trainingQuitText[] = { 0xFF00, 0x80A0, 132, 81, 85, 73, 84, 0xFFFF };
// "QUIT"
u16 D_8012F200_vsQuitText[] = { 0xFF00, 0x80A0, 132, 81, 85, 73, 84, 0xFFFF };
// A menu is a table of words: its item count, then each item's text, then (for a menu whose choice the code acts on)
// one action per item. Boxing_DrawMenu_801154EC reads an action for every item, so for these menus, which have none,
// it reads the words of the table that follows (none of them is an option-toggle action, so nothing changes).
s32 D_8012ED38_pauseMenu[] = { 2, PTOI(s32, D_8012F1B0_pauseContinueText), PTOI(s32, D_8012F1C8_pauseQuitText)};
s32 D_8012ED44_pauseMenuTraining[] = { 2, PTOI(s32, D_8012F1D8_trainingVsContinueText), PTOI(s32, D_8012F1F0_trainingQuitText)};
s32 D_8012ED50_pauseMenuVs[] = { 2, PTOI(s32, D_8012F1D8_trainingVsContinueText), PTOI(s32, D_8012F200_vsQuitText)};
// "-PAUSE-"
u16 D_8012F198_pauseText[] = { 0xFF03, 0x80A0, 88, 45, 80, 65, 85, 83, 69, 45, 0xFFFF };

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_80135E34_menuCursor = 0;
s16 D_80135E36_menuTimer = 0;

s32 Boxing_PauseMenu_80115728(void) {
    RECT r;
    u16 *tbl;
    s16 old;
    s16 n;

    if (D_80135E4A_notPaused != 0) {
        if (D_80135D8C_padPressed & PAD_START) {
            D_80135E34_menuCursor = 0;
            D_80135E36_menuTimer = 0;
            Boxing_PlaySE_80112038(2);
            D_80135E4A_notPaused ^= 1;
        }
    } else {
        if (D_80135D8C_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) {
            Boxing_PlaySE_80112038(2);

            if (D_80135E34_menuCursor == 1) {
                D_80135D08_gameFlags |= 0xC800;
                return 1;
            }

            D_80135E4A_notPaused ^= 1;
        }
    }

    if (D_80135E4A_notPaused != 0) {
        return 0;
    }

    D_80135E36_menuTimer++;
    old = D_80135E34_menuCursor;

    switch (D_80135D08_gameFlags & (BOXING_GAME_TRAINING | BOXING_GAME_VS_MODE)) {
    default:
        tbl = (u16 *)D_8012ED38_pauseMenu;
        break;
    case BOXING_GAME_TRAINING:
        tbl = (u16 *)D_8012ED44_pauseMenuTraining;
        break;
    case BOXING_GAME_VS_MODE:
        tbl = (u16 *)D_8012ED50_pauseMenuVs;
        break;
    }

    n = tbl[0];

    if (D_80135D8C_padPressed & PAD_UP) {
        D_80135E34_menuCursor--;
    }

    if (D_80135D8C_padPressed & PAD_DOWN) {
        D_80135E34_menuCursor++;
    }

    if (D_80135E34_menuCursor < 0) {
        D_80135E34_menuCursor = 0;
    }

    if (D_80135E34_menuCursor >= n) {
        D_80135E34_menuCursor = n - 1;
    }

    if (old != D_80135E34_menuCursor) {
        Boxing_PlaySE_80112038(1);
    }

    Boxing_PrintText_80104BA4(D_8012F198_pauseText);
    Boxing_DrawMenu_801154EC((s32 *)tbl, D_80135E36_menuTimer, &r);
    r.y = 0x58;
    r.h = 0x3E;
    Boxing_DrawFrame_80114F98(&r, D_80135D50_hudOt + 0xE, 0xF);
    return 0;
}
