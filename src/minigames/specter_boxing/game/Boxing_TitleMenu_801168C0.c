#include "ctx.h"
#include "mini2_inline.h"
#include "padbuttons.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
// "Start"
u16 D_8012F244_startText[] = { 0xFF00, 0x80A0, 88, 83, 116, 97, 114, 116, 0xFFFF };
// "Option"
u16 D_8012F258_optionText[] = { 0xFF00, 0x80A0, 108, 79, 112, 116, 105, 111, 110, 0xFFFF };
// "Quit"
u16 D_8012F26C_titleQuitText[] = { 0xFF00, 0x80A0, 128, 81, 117, 105, 116, 0xFFFF };
// "Yes"
u16 D_8012F2F4_quitYesText[] = { 0xFF00, 0x80A0, 104, 89, 101, 115, 0xFFFF };
// "No"
u16 D_8012F304_quitNoText[] = { 0xFF00, 0x80A0, 124, 78, 111, 0xFFFF };
// "Vibration_OFF_1P" / "Vibration ON 1P"
u16 D_8012F310_vibration1PText[] = { 0xFF00, 0x80A0, 70, 86, 105, 98, 114, 97, 116, 105, 111, 110, 95, 0xFF12, 79, 70,
    70, 0xFF10, 95, 49, 80, 0xFFFF, 0xFF00, 0x80A0, 70, 86, 105, 98, 114, 97, 116, 105, 111, 110, 32, 0xFF12, 79, 78,
    0xFF10, 32, 49, 80, 0xFFFF };
// "Vibration_OFF_2P" / "Vibration ON 2P"
u16 D_8012F368_vibration2PText[] = { 0xFF00, 0x80A0, 90, 86, 105, 98, 114, 97, 116, 105, 111, 110, 95, 0xFF12, 79, 70,
    70, 0xFF10, 95, 50, 80, 0xFFFF, 0xFF00, 0x80A0, 90, 86, 105, 98, 114, 97, 116, 105, 111, 110, 32, 0xFF12, 79, 78,
    0xFF10, 32, 50, 80, 0xFFFF };
// "Monaural" / "Stereo"
u16 D_8012F3C0_soundModeText[] = { 0xFF00, 0x80A0, 110, 77, 111, 110, 97, 117, 114, 97, 108, 0xFFFF, 0xFF00, 0x80A0,
    110, 83, 116, 101, 114, 101, 111, 0xFFFF };
// "Delete record"
u16 D_8012F3EC_deleteRecordText[] = { 0xFF00, 0x80A0, 130, 68, 101, 108, 101, 116, 101, 32, 114, 101, 99, 111, 114, 100,
    0xFFFF };
// "Return"
u16 D_8012F410_optionsReturnText[] = { 0xFF00, 0x80A0, 150, 82, 101, 116, 117, 114, 110, 0xFFFF };
// "Yes"
u16 D_8012F424_deleteYesText[] = { 0xFF00, 0x80A0, 104, 89, 101, 115, 0xFFFF };
// "No"
u16 D_8012F434_deleteNoText[] = { 0xFF00, 0x80A0, 124, 78, 111, 0xFFFF };
// The title screen's menus (Boxing_TitleMenu_801168C0): words, the item count, each item's text, then one action per
// item. An action of -0x10 or more is returned; 0xFFFFF0nn toggles option bit nn (D_80135D04_options), and Boxing_DrawMenu_801154EC
// then shows the item's second text; any other is 0xFFFFccmm: go to menu mm with the cursor on item cc. An option item's
// text is two records, its off and on states.
s32 D_8012ED74_titleMenu[] = {
    3, PTOI(s32, D_8012F244_startText), PTOI(s32, D_8012F258_optionText), PTOI(s32, D_8012F26C_titleQuitText),
    0x100, (s32)0xFFFF0004, (s32)0xFFFF0103,
};
s32 D_8012ED90_quitMenu[] = { 2, PTOI(s32, D_8012F2F4_quitYesText), PTOI(s32, D_8012F304_quitNoText), -1, 0 };
s32 D_8012EDA4_optionMenu[] = {
    5, PTOI(s32, D_8012F310_vibration1PText), PTOI(s32, D_8012F368_vibration2PText), PTOI(s32, D_8012F3C0_soundModeText),
    PTOI(s32, D_8012F3EC_deleteRecordText), PTOI(s32, D_8012F410_optionsReturnText),
    (s32)0xFFFFF001, (s32)0xFFFFF010, (s32)0xFFFFF000, (s32)0xFFFF0105, 0,
};
s32 D_8012EDD0_deleteMenu[] = { 2, PTOI(s32, D_8012F424_deleteYesText), PTOI(s32, D_8012F434_deleteNoText), 0x400, 0 };
// Menus 1 to 5 (the argument of Boxing_TitleMenu_801168C0); menu 2 has none (0), and no action goes to it.
s32 *D_8012EDE4_titleMenus[] = {
    D_8012ED74_titleMenu, 0, D_8012ED90_quitMenu, D_8012EDA4_optionMenu, D_8012EDD0_deleteMenu,
};
// "Press Start"
u16 D_8012F094_pressStartText[] = { 0xFF00, 0x80A0, 100, 80, 114, 101, 115, 115, 32, 83, 116, 97, 114, 116, 0xFFFF };

s16 Boxing_TitleMenu_801168C0(s16 arg) {
    u16 *tbl;
    s32 x;

    if (arg != 0) {
        tbl = (u16 *)D_8012EDE4_titleMenus[arg - 1];
        if (menu_step(tbl, 1)) {
            if ((u16)D_80135E34_menuCursor < tbl[0]) {
                x = ((s32 *)tbl)[D_80135E34_menuCursor + *(s32 *)tbl + 1];
                if (x >= -0x10) {
                    return x;
                }

                if ((x & 0xFFFFF000) == 0xFFFFF000) {
                    D_80135D04_options ^= 1 << x;
                    Boxing_ApplySoundMode_8011218C();
                } else {
                    arg = x & 0xFF;
                    D_80135E34_menuCursor = (x >> 8) & 0xFF;
                }

                D_80135E36_menuTimer = 0;
                return arg;
            }
        }
    } else {
        if (D_80135D00_frameCount & 0x10) {
            Boxing_PrintText_80104BA4(D_8012F094_pressStartText);
        }

        if (D_80135D8C_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) {
            arg = 1;
            D_80135E36_menuTimer = 0;
            D_80135E34_menuCursor = 0;
            Boxing_PlaySE_80112038(3);
        }

        Boxing_DrawSprite_80101F00((u32 *)(D_80135D50_hudOt + 0xE), 8, 0xA0, 0x1A);
    }

    return arg;
}
