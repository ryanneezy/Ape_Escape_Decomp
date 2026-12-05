// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Boxing_RunDemo_80116B00
#define DECLARES_Boxing_RunMatch_801158F8
#define DECLARES_D_80135E20_loadedModel
#define DECLARES_D_80159FA0_boxerModelCopies
#include "ctx.h"
#include "boxer.h"
#include "mini2_inline.h"
#include "libc.h"
#include "libetc.h"

// Declared as taking 1 argument (the definition takes none): the shipped code in this file needs it.
s16 Boxing_RunDemo_80116B00(s16);

// Declared as taking 1 argument (the definition takes none): the shipped code in this file needs it.
s16 Boxing_RunMatch_801158F8(s16);

// Declared as `s16 D_80135E20_loadedModel[2]` (boxing.h declares `s16 D_80135E20_loadedModel`): the shipped code in
// this file needs it.
extern s16 D_80135E20_loadedModel[2];

// Declared as `u8 D_80159FA0_boxerModelCopies[][0x7400]` (boxing.h declares `u8 D_80159FA0_boxerModelCopies[]`): the
// shipped code in this file needs it.
extern u8 D_80159FA0_boxerModelCopies[][0x7400];

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
// "RETRY"
u16 D_8012F210_retryText[] = { 0xFF00, 0x80A0, 92, 82, 69, 84, 82, 89, 0xFFFF };
// "QUIT"
u16 D_8012F224_trainingRetryQuitText[] = { 0xFF00, 0x80A0, 118, 81, 85, 73, 84, 0xFFFF };
// "QUIT"
u16 D_8012F234_vsRetryQuitText[] = { 0xFF00, 0x80A0, 118, 81, 85, 73, 84, 0xFFFF };
// A menu is a table of words: its item count, then each item's text, then (for a menu whose choice the code acts on)
// one action per item. Boxing_DrawMenu_801154EC reads an action for every item, so for these menus, which have none,
// it reads the words of the table that follows (or the title menus) (none of them is an option-toggle action, so nothing changes).
s32 D_8012ED5C_trainingRetryMenu[] = { 2, PTOI(s32, D_8012F210_retryText), PTOI(s32, D_8012F224_trainingRetryQuitText)};
s32 D_8012ED68_vsRetryMenu[] = { 2, PTOI(s32, D_8012F210_retryText), PTOI(s32, D_8012F234_vsRetryQuitText)};

s16 Boxing_RunGame_80116FCC(s16 arg) {
    s16 i;
    s16 k;
    s16 j;
    s16 ret;

    if (arg & 0x800) {
        D_80146380_boxers[1].id = BOXER_ID_TRAINING_TARGET;
    } else if (D_80146380_boxers[1].id >= 0x14) {
        D_80146380_boxers[1].id = BOXER_ID_FUMP;
    }

    for (i = 0; i < 2; i++) {
        if (D_80146380_boxers[i].id >= 0x14) {
            k = 0x28;
        } else {
            k = i + D_80146380_boxers[i].id * 2;
        }

        if (D_80135E20_loadedModel[i] != k) {
            D_80135E20_loadedModel[i] = k;
            D_8012EE60_bxsaruPackEntry[0] = 0;
            D_8012EE60_bxsaruPackEntry[1] = k;
            Boxing_LoadFile_801112FC(D_8012EE60_bxsaruPackEntry, D_8014B7A0_boxerModelBufs[i]);
        }

        bcopy(D_8014B7A0_boxerModelBufs[i], D_80159FA0_boxerModelCopies[i], 0x7400);
    }

    switch (arg & 0x3800) {
    default:
        D_80135D0A_playerFlags = 0x5000;
        D_80135D08_gameFlags = 0x200;
        break;
    case 0x1000:
        D_80135D0A_playerFlags = -0x1000;
        D_80135D08_gameFlags = 0x1200;
        break;
    case 0x2000:
        D_80135D0A_playerFlags = 0;
        D_80135D08_gameFlags = 0;
        break;
    case 0x3000:
        D_80135D0A_playerFlags = 0;
        D_80135D08_gameFlags = BOXING_GAME_VS_MODE;
        break;
    case 0x800:
        D_80135D0A_playerFlags = 0x5000;
        D_80135D08_gameFlags = 0x210;
        break;
    }

    Boxing_ClearScreen_801119F4();
    SetDispMask(1);
    Boxing_SeedRand_80111D28();

    for (i = D_80146380_boxers[0].id + D_80146380_boxers[1].id; i != 0; i--) {
        Boxing_Rand_80111D38();
    }

    Boxing_ResetCamera_80110324();
    Boxing_InitBoxers_801053FC();
    Boxing_InitTrainingHud_8010E0B4();
    Boxing_ClearParticles_801101FC();

    for (j = 0; j < 2; j++) {
        D_80135E38_vibSmallTimer[j] = 0;
        D_80135E40_vibLargeTimer[j] = 0;
        D_80135E3C_vibLevel[j] = 0;
    }

    Boxing_EmptyStub_80104CF8();
    Boxing_EmptyStub_80104D00();
    Boxing_HideBanner_801049F8();
    Boxing_InitCrowdNoise_80110490();

    for (i = 0; i < 2; i++) {
        ClearOTag(D_801473D0_hudOts[i], 0x10);
        ClearOTag(D_801477A0_ots[i][0], 0x400);
        ClearOTag(D_801477A0_ots[i][1], 0x400);
    }

    D_80135D50_hudOt = D_801473D0_hudOts[0];
    D_80135D90_curOt = D_801477A0_ots[0][0];
    D_80135D94_curOt2 = D_801477A0_ots[0][1];
    D_80135D98_bufIdx = 0;
    D_80135D1A_sceneTimer = 0;
    D_80135D00_frameCount = 0;
    D_80135D08_gameFlags &= 0x1210;
    ret = 0;

    switch (arg & 0x3800) {
    default:
        ret = Boxing_RunMatch_801158F8(arg);
        break;
    case 0x1000:
        if (Boxing_RunMatch_801158F8(arg) != 0) {
            ret = -1;
            break;
        }

        D_80135E36_menuTimer = 0;
        D_80135E34_menuCursor = 0;

        do {
            D_80135E18_frameFunc();
        } while (menu_step((u16 *)D_8012ED68_vsRetryMenu, 1) == 0);

        if (D_80135E34_menuCursor == 0) {
            ret = -2;
        }
        break;
    case 0x800:
        if (Boxing_RunTraining_80116D74() != 0) {
            ret = -1;
            break;
        }

        D_80135E36_menuTimer = 0;
        D_80135E34_menuCursor = 0;

        do {
            Boxing_FightFrame_8011493C();
        } while (menu_step((u16 *)D_8012ED5C_trainingRetryMenu, 1) == 0);

        if (D_80135E34_menuCursor == 0) {
            ret = -2;
        }
        break;
    case 0x2000:
    case 0x3000:
        ret = Boxing_RunDemo_80116B00(arg);
        break;
    }

    Boxing_StopCrowdNoise_801104EC();
    DrawSync(0);
    VSync(0);
    SetDispMask(0);
    return ret;
}
