// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Boxing_DrawSprite_80101F00
#define DECLARES_Boxing_FightFrame_8011493C
#define DECLARES_Boxing_PauseMenu_80115728
#define DECLARES_Boxing_ShowBanner_80104A04
#define DECLARES_D_80135DC4_scoreBalance
#include "ctx.h"
#include "boxer.h"
#include "boxing.h"
#include "padbuttons.h"
#include "libetc.h"

// Declared as taking ot, x, y and idx as s32 (the definition takes u32 *, s16, s16 and s16): the shipped code in this
// file needs it.
void Boxing_DrawSprite_80101F00(s32 ot, s32 x, s32 y, s32 idx);

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Boxing_FightFrame_8011493C(void);

// Declared as returning s16 and unprototyped (no argument conversions) (the definition returns s32 and takes no
// arguments): the shipped code in this file needs it.
s16 Boxing_PauseMenu_80115728();

// Declared as taking idx and val as s32 (the definition takes them as s16): the shipped code in this file needs it.
void Boxing_ShowBanner_80104A04(s32 idx, s32 val);

// Declared as `u16 D_80135DC4_scoreBalance __attribute__((section(".data")))` (boxing.h declares `s16
// D_80135DC4_scoreBalance`): the shipped code in this file needs it.
extern u16 D_80135DC4_scoreBalance __attribute__((section(".data")));

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s16 D_80135D9C_roundScores[4] = { 0 };
u16 D_8012EEE0_introAnimScript[] = {
    15, 0, 0, 80, 0, 10, 48, 17, 50, 17, 50, 13, 44, 17, 50, 10, 40, 10, 32, 0xFFFD,
};
u16 D_8012EF08[] = { 15, 0, 0, 80, 0, 10, 48, 13, 44, 17, 50, 13, 44, 10, 40, 10, 32, 0xFFFD };
u16 D_8012EF4C_decisionLossCloseScript[] = { 15, 0, 0, 120, 0x800, 10, 40, 10, 42, 10, 44, 15, 48, 0x8100 };
u16 D_8012EF68_decisionLossScriptA[] = { 15, 0, 0, 120, 0x800, 10, 40, 10, 40, 10, 40, 16, 48, 0x8100 };
u16 D_8012EF84_decisionLossScriptB[] = { 15, 0, 0, 120, 0x800, 10, 44, 10, 44, 10, 44, 16, 48, 0x8100 };
u16 D_8012EF2C_decisionWinScript[] = { 15, 0, 0, 120, 0x800, 10, 42, 10, 42, 10, 42, 11, 48, 12, 48, 0xFFFD };
// The scripts end at their 0x8100 (stop) or 0xFFFD (loop back) command; a zero after one is alignment padding (the
// script reader never reaches it).
u16 D_8012EFA0_koWinScript[] = { 0, 0x8000, 11, 48, 12, 48, 0xFFFD };
u16 D_8012EFB0_koWinAltHeadScript[] = { 0, 0x8001, 11, 48, 12, 48, 0xFFFD }; // koWinScript's moves (anims 11, 12) with altHeadIndex 1 (command 0x8001); the KO winner's script when its gloveGapLevel is 1..0x20
u16 D_8012EFC0_koWinCrouchScript[] = { 0, 0x8001, 19, 40, 20, 48, 0xFFFD };
u16 D_8012EFD0_koWinJumpScript[] = { 0, 0x8001, 18, 38, 0xFFFD };
u16 D_8012F0B4_winnerText[] = { 0xFF00, 0x80A0, 80, 87, 105, 110, 110, 101, 114, 0xFFFF };
// "Draw", printed instead of D_8012F0B4_winnerText when D_80135D88_matchResult is 2 or more.
u16 D_8012F0C8_drawText[] = { 0xFF00, 0x80A0, 88, 68, 114, 97, 119, 0xFFFF };

// Data other files use too (declared in their headers), defined in the file that owns it.
u16 D_8012EEC0_roundClockText[] = { 0xFF00, 20, 16, 82, 48, 32, 48, 48, 0xFFFF, 0 };
s16 D_80135D88_matchResult = 0;
s16 D_80135E1C_clockSeconds = 0;
s16 D_80135E1E_round = 0;
s16 D_80135E32_championKOs = 0;
s16 D_80135E44_secondFrames = 0;
s16 D_80135E4A_notPaused = 0;

// takes no parameter; Boxing_RunGame passes one, which is ignored
s16 Boxing_RunMatch_801158F8(void) {
    s16 i;
    s16 ret;
    s16 k;
    s16 cnt;
    s16 x;
    u16 r;
    s16 d;
    u16 *p;
    u16 *t;
    void (*fn)(void);
    s16 f;
    s32 m;

    Boxing_FadeOutBgm_801121B4(0x32);
    D_80135E4A_notPaused = 1;
    D_80135E34_menuCursor = 0;
    D_80135E36_menuTimer = 0;
    D_80135D08_gameFlags = (D_80135D08_gameFlags & 0x10FF) | BOXING_PHASE_INTRO;
    i = 0;
    Boxing_ResetBoxerAnims_8010A254();
    r = Boxing_Rand_80111D38() & 0x1FF;
    d = r - 0x100;
    k = d & 1;
    D_8012EEE0_introAnimScript[4] = r + 0x700;
    D_8012EF08[4] = 0x800 - d;
    Boxing_StartAnimScript_8010A3CC(&D_80146380_boxers[k], D_8012EEE0_introAnimScript);
    k ^= 1;
    Boxing_StartAnimScript_8010A3CC(&D_80146380_boxers[k], D_8012EF08);
    D_80135D1A_sceneTimer = 0;
    Boxing_ResetCameraSweep_80110388();

    do {
        Boxing_DrawNameplate_80103F14(D_80135D50_hudOt + 0xE, 0x14, 0x48, D_80146380_boxers[0].id);
        Boxing_DrawNameplate_80103F14(D_80135D50_hudOt + 0xE, 0x94, 0x94, D_80146380_boxers[1].id);
        Boxing_DrawNameplate_80103F14(D_80135D50_hudOt + 0xE, 0x8C, 0x6C, 0x14);
        Boxing_ScriptedSplitFrame_80114CA4();

        if (D_80135D8C_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) {
            break;
        }
    } while (++i < 0x190);

    Boxing_ResetBoxerPositions_8010A298();
    D_80135D00_frameCount = 0;
    D_80135D20_padHeld = -1;
    DrawSync(0);
    VSync(0);
    Boxing_PlayBgm_8011187C(0);
    t = D_8012EEC0_roundClockText;
    D_80135E1E_round = 0;
    do {
        D_80135E4A_notPaused = 1;
        D_80135E34_menuCursor = 0;
        D_80135E36_menuTimer = 0;

        if (D_80135E1E_round != 0) {
            D_80135D08_gameFlags = (D_80135D08_gameFlags & 0x10FF) | BOXING_PHASE_INTERVAL;
            i = 0;
            Boxing_ResetBoxerAnims_8010A254();
            D_80135D1A_sceneTimer = 0;
            Boxing_ResetCameraSweep_80110388();

            do {
                if (i < 0xC8) {
                    Boxing_DrawSprite_80101F00(PTOI(s32, (D_80135D50_hudOt + 0xD)), 0x80A0, 0x8080, 0xB);
                }

                Boxing_SplitViewFrame_80114B30();

                if ((ret = Boxing_PauseMenu_80115728()) != 0) {
                    break;
                }

                if (D_80135E4A_notPaused != 0) {
                    i++;
                }
            } while (i < 0x1F4);

            if (ret != 0) {
                break;
            }
        }

        D_80135D08_gameFlags = (D_80135D08_gameFlags & 0x10FF) | BOXING_PHASE_ROUND_HOLD;
        Boxing_ShowBanner_80104A04(D_80135E1E_round + 1, 0x5A);
        i = 0;
        Boxing_ResetRound_8010A19C();
        D_80135D1A_sceneTimer = 0;

        do {
            Boxing_FightFrame_8011493C();
            ret = Boxing_PauseMenu_80115728();
            if (ret != 0) {
                break;
            }

            if (D_80135E4A_notPaused != 0) {
                if (i == 0x5C) {
                    Boxing_ShowBanner_80104A04(0, 0x25);
                }

                i++;
                // empty do/while (0): moves the not-paused branch target onto the loop test; needed for the byte match
                do {} while (0);
            }
        } while (i < 100);

        if (ret != 0) {
            break;
        }

        Boxing_PlaySE_80112038(0xD);
        D_80135E1C_clockSeconds = 0;
        D_80135E44_secondFrames = 0x32;
        D_80135D1A_sceneTimer = 0;
        D_80135D08_gameFlags = (D_80135D08_gameFlags & 0x10FF) | BOXING_PHASE_FIGHT;

        for (;;) {
            if (Boxing_FightFrame_8011493C() == 0) {
                ret = Boxing_PauseMenu_80115728(D_80135E4A_notPaused);
                if (ret != 0) {
                    break;
                }

                t[4] = D_80135E1E_round + '1';
                t[6] = D_80135E1C_clockSeconds / 10 + '0';
                t[7] = D_80135E1C_clockSeconds % 10 + '0';
                Boxing_PrintText_80104BA4(t);

                if (D_80135E4A_notPaused != 0) {
                    if (D_80135E44_secondFrames != 0) {
                        D_80135E44_secondFrames--;
                    } else {
                        D_80135E44_secondFrames = 0x32;

                        if (++D_80135E1C_clockSeconds >= 60) {
                            break;
                        }
                    }
                }

                if (!(D_80135D08_gameFlags & (BOXING_GAME_BOXER0_LOST | BOXING_GAME_BOXER1_LOST))) {
                    continue;
                }
            }
            break;
        }

        if (D_80135D08_gameFlags & (BOXING_GAME_BOXER0_LOST | BOXING_GAME_BOXER1_LOST)) {
            break;
        }

        // eight dead stores to m: none is read, but all eight are needed for the byte match
        // (fewer changes register allocation in the rest of the function)
        m = D_80135E1C_clockSeconds * 3 + D_80135E44_secondFrames; m = D_80135E34_menuCursor * 5 + D_80135E36_menuTimer; m = D_80135D1A_sceneTimer * 7 + D_80135E32_championKOs; m = D_80135E46_ladderPlace * 9 + D_80135D88_matchResult; m = D_80135E4A_notPaused * 11 + D_80135E1E_round; m = D_80135D08_gameFlags * 13 + D_80135E34_menuCursor; m = D_80135E36_menuTimer * 15 + D_80135E1C_clockSeconds; m = D_80135E44_secondFrames * 17 + D_80135E32_championKOs;
        i = 0;
        D_80135D08_gameFlags = (D_80135D08_gameFlags & 0x10FF) | BOXING_PHASE_ROUND_HOLD;
        D_80135D9C_roundScores[D_80135E1E_round] = D_80135DC4_scoreBalance;
        Boxing_EmptyStub_8010A22C();

        do {
            Boxing_FightFrame_8011493C();
            ret = Boxing_PauseMenu_80115728();
            if (ret != 0) {
                break;
            }

            if (D_80135E4A_notPaused != 0) {
                if (i == 1 || i == 0xC || i == 0x16 || i == 0x21) {
                    Boxing_PlaySE_80112038(0xD);
                }

                i++;
                // empty do/while (0): moves the not-paused branch target onto the loop test; needed for the byte match
                do {} while (0);
            }
        } while (i < 100);

        if (ret != 0) {
            break;
        }
    } while (++D_80135E1E_round < 3);

    if (ret != 0) {
        return ret;
    }

    Boxing_RefillHealth_8010A234();

    if (D_80135E1E_round >= 3) {
        cnt = 0;

        for (k = 0; k < 3; k++) {
            if (D_80135D9C_roundScores[k] > 0) {
                cnt++;
            }

            if (D_80135D9C_roundScores[k] < 0) {
                cnt--;
            }
        }

        D_80135D08_gameFlags |= (BOXING_GAME_BOXER0_LOST | BOXING_GAME_BOXER1_LOST);

        if (cnt > 0) {
            D_80135D08_gameFlags &= ~BOXING_GAME_BOXER0_LOST;
        }

        if (cnt < 0) {
            D_80135D08_gameFlags &= ~BOXING_GAME_BOXER1_LOST;
        }

        i = cnt;
        D_80135E1E_round = 4;
        D_80135E1C_clockSeconds = 0;
        D_80135D08_gameFlags = (D_80135D08_gameFlags & 0xD0FF) | BOXING_PHASE_VERDICT;

        for (k = 0; k < 2; k++) {
            if (D_80135D08_gameFlags & (0x4000 << k)) {
                if (i == -1 || i == 1) {
                    p = D_8012EF4C_decisionLossCloseScript;
                } else if ((k ^ cnt) & 1) {
                    p = D_8012EF68_decisionLossScriptA;
                } else {
                    p = D_8012EF84_decisionLossScriptB;
                }
            } else {
                p = D_8012EF2C_decisionWinScript;
            }

            Boxing_StartAnimScript_8010A3CC(&D_80146380_boxers[k], p);
        }

        switch (D_80135D08_gameFlags & (BOXING_GAME_BOXER0_LOST | BOXING_GAME_BOXER1_LOST)) {
        case BOXING_GAME_BOXER1_LOST:
            D_80135D88_matchResult = 0;
            break;
        case BOXING_GAME_BOXER0_LOST:
            D_80135D88_matchResult = 1;
            break;
        default:
            D_80135D88_matchResult = 2;
            break;
        }

        Boxing_FadeOutBgm_801121B4(0xC8);
        i = 0;
        x = 0xA0 - Boxing_NameplateWidth_80104D10(D_80146380_boxers[D_80135D88_matchResult & 1].id) / 2;
        D_80135D1A_sceneTimer = 0;
        Boxing_ResetCameraSweep_80110388();

        do {
            if (i < 0x57) {
                Boxing_DrawSprite_80101F00(PTOI(s32, (D_80135D50_hudOt + 0xE)), 0x80A0, 0x8080, 0x1B);
            }

            if (i >= 0x64) {
                if (D_80135D88_matchResult < 2) {
                    Boxing_PrintText_80104BA4(D_8012F0B4_winnerText);
                    Boxing_DrawNameplate_80103F14(D_80135D50_hudOt + 0xE, x, 0x68, D_80146380_boxers[D_80135D88_matchResult].id);
                } else {
                    Boxing_PrintText_80104BA4(D_8012F0C8_drawText);
                }
            }

            Boxing_ScriptedSplitFrame_80114CA4();

            if (i >= 0x96 && (D_80135D8C_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START))) {
                break;
            }
        } while (++i < 0x1F4);

        D_80135E18_frameFunc = (void (*)(void))Boxing_ScriptedSplitFrame_80114CA4;
    } else {
        u16 *text;
        text = D_8012EEC0_roundClockText;
        D_80135E32_championKOs++;
        i = 0;
        D_80135D1A_sceneTimer = 0;
        D_80135D08_gameFlags = (D_80135D08_gameFlags & 0xD0FF) | BOXING_PHASE_KO;
    lp2:
        if (i == 1 || i == 0xC || i == 0x16 || i == 0x21) {
            Boxing_PlaySE_80112038(0xD);
        }

        Boxing_FightFrame_8011493C();
        text[4] = D_80135E1E_round + '1';
        text[6] = D_80135E1C_clockSeconds / 10 + '0';
        text[7] = D_80135E1C_clockSeconds % 10 + '0';
        Boxing_PrintText_80104BA4(text);

        if (i > 0x28 && i < 0x64 && ((D_80146380_boxers[0].flags | D_80146380_boxers[1].flags) & BOXER_FLAG_KO_STILL)) {
            i = 0x64;
            // empty do/while (0): lets the branch delay slot take the ++i from the loop tail; needed for the byte match
            do {} while (0);
        }

        // goto rather than a do/while: a real loop's notes change the allocation; needed for the byte match
        if (++i < 0xC8) goto lp2;
        Boxing_FadeOutBgm_801121B4(0x96);

        for (k = 0; k < 2; k++) {
            f = D_80135D08_gameFlags;
            if (!(f & (0x4000 << k))) {
                p = D_8012EFA0_koWinScript;
                m = D_80146380_boxers[k].gloveGapLevel;
                if (m != 0) {
                    p = D_8012EFB0_koWinAltHeadScript;
                }

                if (m >= 0x21) {
                    p = D_8012EFC0_koWinCrouchScript;
                }

                if (!(f & BOXING_GAME_VS_MODE) && k == 0 && D_80135E46_ladderPlace < 2) {
                    p = D_8012EFD0_koWinJumpScript;
                }

                Boxing_StartAnimScript_8010A3CC(&D_80146380_boxers[k], p);
            }
        }

        Boxing_StartCameraOrbit_80110364(0x80);

        switch (D_80135D08_gameFlags & (BOXING_GAME_BOXER0_LOST | BOXING_GAME_BOXER1_LOST)) {
        case BOXING_GAME_BOXER1_LOST:
            D_80135D88_matchResult = 0;
            break;
        case BOXING_GAME_BOXER0_LOST:
            D_80135D88_matchResult = 1;
            break;
        default:
            D_80135D88_matchResult = 2;
            break;
        }

        i = 0;
        x = 0xA0 - Boxing_NameplateWidth_80104D10(D_80146380_boxers[D_80135D88_matchResult & 1].id) / 2;
        do {
            if (D_80135D88_matchResult < 2) {
                Boxing_PrintText_80104BA4(D_8012F0B4_winnerText);
                Boxing_DrawNameplate_80103F14(D_80135D50_hudOt + 0xE, x, 0x68, D_80146380_boxers[D_80135D88_matchResult].id);
            } else {
                Boxing_PrintText_80104BA4(D_8012F0C8_drawText);
            }

            Boxing_ResultFrame_80114E44();

            if (D_80135D8C_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) {
                break;
            }
        } while (++i < 0x1F4);

        D_80135E18_frameFunc = (void (*)(void))Boxing_ResultFrame_80114E44;
    }

    if (!(D_80135D08_gameFlags & BOXING_GAME_VS_MODE) && D_80135D88_matchResult > 0) {
        for (i = 0; i < 0x1F4; i++) {
            if (i >= 0x64) {
                Boxing_DrawSprite_80101F00(PTOI(s32, (D_80135D50_hudOt + 0xD)), 0x80A0, 0x8080, 0x12);
            }

            D_80135E18_frameFunc();

            if (i >= 0xC8 && (D_80135D8C_padPressed & PAD_START)) {
                break;
            }
        }
    }

    switch (D_80135D08_gameFlags & (BOXING_GAME_BOXER0_LOST | BOXING_GAME_BOXER1_LOST)) {
    case BOXING_GAME_BOXER1_LOST:
        D_80135D88_matchResult = 0;
        break;
    case BOXING_GAME_BOXER0_LOST:
        D_80135D88_matchResult = 1;
        break;
    default:
        D_80135D88_matchResult = 2;
        break;
    }

    return ret;
}
