// stage_transition.c: the stage-level transitions (arrival, the stage start, stage clear and leaving the stage) and the
// HUD panels they show (the monkey panel, the lives panel and the Energy Chip counter), 0x80095000-0x80095A3C,
// Transition_ArrivalInit .. Hud_DrawChipCounter in address order. One of the developers' original files, recovered from
// the link layout: nop padding opens its text (1 word after step_platform.c's Mechanism_MonkeyOnBox_80094F3C), its
// rodata starts on a 16-byte boundary with jtbl_800A6860 (Hud_DrawMonkeyPanel) and its data on a 16-byte boundary with
// D_800B38A0_leaveStageTimer. Its data ends in 8 zero bytes before the 16-byte-aligned D_800B38B0_briefingStageByKind, read only by save.c,
// so an object ends there; Hud_DrawLivesPanel's jump table follows Hud_DrawMonkeyPanel's with only a 4-byte .align
// between them, so the file runs at least to Hud_DrawLivesPanel. Retail pads no end (the cut could be at 0x800959A0 or
// 0x80095A40); the prototype's link layout places it: there 3 nop words pad its copy of Hud_DrawChipCounter to its copy
// of Save_NewGame_80095A40, the padding to a 16-byte object start that marks every padded edge in retail, while its
// copy of Hud_ShowChipCounter starts right after its copy of Hud_DrawLivesPanel and off a 16-byte boundary, so no
// object starts there. Inside, the leave-stage timer and state lie
// below the stage-start state and timer, so Transition_StageStartInit .. Transition_LeaveStageUpdate are one object;
// the aligned starts 0x80095020 and 0x80095110 have no data of their own to test, and nothing marks a boundary at
// either. func_80095668 at 0x80095668 stays its own file: a frozen legacy source, tools/data/legacy_asm.json. The file
// name is ours, from the Transition_ prefix; no string names it.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Room_EntryShowsHud_80097700
#include "ctx.h"
#include "game.h"
#include "player.h"
#include "hud.h"
#include "sound.h"
#include "cd.h"
#include "card.h"
#include "camera.h"

// Declared as returning s32 (the definition returns s16): the shipped code in this file needs it.
s32 Room_EntryShowsHud_80097700(void);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s16 D_800B38A4_stageStartState = 0;
u16 D_800B38A6_stageStartTimer = 0;
s16 D_800B38A0_leaveStageTimer = 40;
s16 D_800B38A2_leaveStageState = 0;

// ---- Arrival and the stage start -----------------------------------------

int Transition_ArrivalInit_80095000(void)
{
#ifdef APE_NATIVE
    EventCam_EndSequence_8004D714();
#else
    EventCam_StartSequence_8004D75C();
#endif
    return 0;
}

// Empty; Game_UpdateExit_8005D8C0's exit-reason 0x18 update (Transition_ArrivalInit_80095000 is the init; the arrival event camera runs on its own).
int Transition_ArrivalUpdate_80095020(void) {
    return 0;
}

s32 Transition_StageStartInit_80095028(void) {
    D_800B38A6_stageStartTimer = 0x5A;

    if (Stage_IsTimed_80097758() == 0) {
        D_800EC410_game.freezeFlags = 0;
#ifdef APE_NATIVE
        D_800EC2A0_player.flyWarpTimer = 0;
        D_800B38A4_stageStartState = 3;
#else
        D_800B38A4_stageStartState = 0;
#endif
    } else if (D_800EC410_game.stageKind != STAGE_KIND_DSPACE) {
        D_800EC410_game.freezeFlags = 0;
        D_800B38A4_stageStartState = 2;
    } else {
        D_800B38A4_stageStartState = 1;
    }

    if ((D_800EC410_game.stage != STAGE_TIME_STATION) && (D_800EC410_game.room != ROOM_AMUSEF1) &&
        (D_800EC410_game.room != ROOM_AMUSEF9) && (D_800EC410_game.stage != STAGE_ATTRACT_DEMO)) {
        Cd_PlayXA_80011F6C((D_800EC410_game.frame % 5) + 4);
    }

    return 0;
}

s32 Transition_StageStartUpdate_80095110(void) {
    s32 fly;
    u16 flyT;
    s16 timer;

    switch (D_800B38A4_stageStartState) {
    case 0:
        flyT = D_800EC2A0_player.flyWarpTimer - 1;
        D_800EC2A0_player.flyWarpTimer = flyT;

        if ((s16) flyT <= 0) {
            D_800B38A4_stageStartState = 3;
        }
        break;
    case 2:
        fly = D_800EC2A0_player.flyWarpTimer;
        if (fly > 0) {
            fly--;
            if (fly == 0) {
                Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
                Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);
            }

            D_800EC2A0_player.flyWarpTimer = fly;
        }

        // fallthrough
    case 1:
        timer = D_800B38A6_stageStartTimer;
        if (timer == 0) {
            Sound_PlaySE_800878D0(SE_COUNTDOWN_END);
            Countdown_SetDigit_80098410(1);
            D_800EC410_game.freezeFlags = 0;
            D_800B38A4_stageStartState = 3;
        } else if ((timer % 30) == 0) {
            Sound_PlaySE_800878D0(SE_COUNTDOWN_TICK);
            Countdown_SetDigit_80098410(((s16) D_800B38A6_stageStartTimer / 30) + 1);
        }

        D_800B38A6_stageStartTimer = D_800B38A6_stageStartTimer - 1;
        break;
    case 3:
        StageClock_Start_8005DD48();
        Game_Transition_8005D130((D_800EC410_game.transitionReq.h & 0x6000) | TRANSITION_PLAYING, D_800EC410_game.room, D_800EC410_game.entrance);
        Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);

        if (Room_EntryShowsHud_80097700() != 0) {
            Hud_ShowLivesPanel_800956E0(0, 0);
            Hud_ShowMonkeyPanel_80095324(0);
            Hud_ShowCookies_8005E45C(0);
        }

        D_800B38A4_stageStartState = 4;
        break;
    }

    return 0;
}

// ---- The monkey panel ----------------------------------------------------

s32 Hud_ShowMonkeyPanel_80095324(s32 hold) {
    HudPanels *p;

    p = &D_800F4E70_hudPanels;

    if (hold == 0) {
        p->monkeyTimer = 0x28;
    } else {
        p->monkeyTimer = 0;
    }

    p = &D_800F4E70_hudPanels;

    if (hold != 0) {
        p->monkeyPhase = HUDPANEL_SHOWN;
    } else {
        p->monkeyPhase = HUDPANEL_START;
    }

    D_800F4E70_hudPanels.flags |= HUD_MONKEYS;
    return 0;
}

s32 Hud_DrawMonkeyPanel_8009537C(void) {
    s16 slideY;
    s16 t;
    s32 w;

    if (D_800EC410_game.stage == STAGE_TIME_STATION) {
        return 0;
    }

    slideY = 0;

    switch (D_800F4E70_hudPanels.monkeyPhase) {
    case HUDPANEL_START:
        t = 0x28;
        D_800F4E70_hudPanels.monkeyPhase = HUDPANEL_SLIDE_IN;
        D_800F4E70_hudPanels.monkeyTimer = t;
        slideY = t;
        break;
    case HUDPANEL_SLIDE_IN:
        t = D_800F4E70_hudPanels.monkeyTimer - 2;
        D_800F4E70_hudPanels.monkeyTimer = t;

        if (t < 0) {
            D_800F4E70_hudPanels.monkeyPhase = HUDPANEL_SHOWN;
            D_800F4E70_hudPanels.monkeyTimer = 0x28;
        } else {
            slideY = t;
        }
        break;
    case HUDPANEL_SHOWN:
        D_800F4E70_hudPanels.monkeyTimer -= 1;
        if (D_800F4E70_hudPanels.monkeyTimer < 0) {
            D_800F4E70_hudPanels.monkeyPhase = HUDPANEL_SLIDE_OUT;
            D_800F4E70_hudPanels.monkeyTimer = 0x28;
        }
        break;
    case HUDPANEL_SLIDE_OUT:
        t = D_800F4E70_hudPanels.monkeyTimer - 2;
        D_800F4E70_hudPanels.monkeyTimer = t;

        if (t < 0) {
            D_800F4E70_hudPanels.monkeyPhase = HUDPANEL_DONE;
            slideY = 0x28 - t;
            w = slideY;
        } else {
            slideY = 0x28 - t;
            w = slideY;
        }

        if (w < 0) slideY = 0;
        break;
    case HUDPANEL_DONE:
        D_800F4E70_hudPanels.flags &= ~HUD_MONKEYS;
        return 0;
    }

    if (D_800EC410_game.stageMonkeys > 0) {
        Hud_DrawMonkeyIcons_8005F310(0x136, slideY + 0xD0);
    }

    return 0;
}

// ---- Stage clear and leaving the stage -----------------------------------

int Transition_StageClearInit_8009551C(void)
{
    Camera_StartStageClearShot_8004BC10();
    Sound_FadeOutBGM_800876E4();
    return 0;
}

// Empty; Game_UpdateExit_8005D8C0's exit-reason 0x12 (stage clear) update, after Transition_StageClearInit_8009551C.
int Transition_StageClearUpdate_80095544(void) {
    return 0;
}

s32 Transition_LeaveStageInit_8009554C(void) {
    D_800B38A0_leaveStageTimer = 0x50;
    D_800B38A2_leaveStageState = 0;
    D_800EC410_game.freezeFlags = 0;
    Player_WarpToEntrance_80032D58(1, D_800EC410_game.room, 1);
    Camera_StartLeaveStageShot_8004BC7C();
    return 0;
}

s32 Transition_LeaveStageUpdate_800955A4(void) {
    s16 timer;

    Player_WarpToEntrance_80032D58(1, D_800EC410_game.room, 1);

    switch (D_800B38A2_leaveStageState) {
    case 0:
        D_800B38A2_leaveStageState = 2;
        D_800B38A0_leaveStageTimer = 0x50;
        break;
    case 2:
        timer = D_800B38A0_leaveStageTimer - 1;
        D_800B38A0_leaveStageTimer = timer;

        if (timer < 0) {
            D_800B38A2_leaveStageState = 4;
        }
        break;
    case 4:
        Game_Transition_8005D130(TRANSITION_LEAVE_STAGE_END, D_800EC410_game.room, D_800EC410_game.entrance);
        break;
    }

    return 0;
}

// func_80095668 (0x80095668) stays its own file: a frozen legacy source, tools/data/legacy_asm.json.
s32 Transition_LeaveStageEnd_800956A8(void) {
    Game_Transition_8005D130(TRANSITION_RESULTS, D_800EC410_game.room, D_800EC410_game.entrance);
    return 0;
}

// ---- The lives panel -----------------------------------------------------

s32 Hud_ShowLivesPanel_800956E0(s32 hold, s32 flash) {
    HudPanels *p;

    p = &D_800F4E70_hudPanels;

    if (hold == 0) {
        p->livesTimer = 0x28;
    } else {
        p->livesTimer = 0;
    }

    p = &D_800F4E70_hudPanels;

    if (hold != 0) {
        p->livesPhase = HUDPANEL_SHOWN;
    } else {
        p->livesPhase = HUDPANEL_START;
    }

    p = &D_800F4E70_hudPanels;

    if (flash != 0) {
        p->livesFlash = 0x34;
    } else {
        p->livesFlash = 0;
    }

    p = &D_800F4E70_hudPanels;

    if (hold != 0) {
        p->hintsOffsetY = -0x14;
    } else {
        p->hintsOffsetY = 0;
    }

    D_800F4E70_hudPanels.flags |= HUD_LIVES;
    return 0;
}

s32 Hud_DrawLivesPanel_80095770(void) {
    s16 slideY;
    s16 t;
    s32 w;
    s32 timer;
    s32 f;
    s16 numberY;
    s32 lim;
    s32 base;
    s16 n;
    HudPanels *p;

    slideY = 0;

    switch (D_800F4E70_hudPanels.livesPhase) {
    case HUDPANEL_START:
        t = 0x28;
        D_800F4E70_hudPanels.livesPhase = HUDPANEL_SLIDE_IN;
        D_800F4E70_hudPanels.livesTimer = t;
        slideY = t;
        break;
    case HUDPANEL_SLIDE_IN:
        t = D_800F4E70_hudPanels.livesTimer - 2;
        D_800F4E70_hudPanels.livesTimer = t;

        if (t < 0) {
            D_800F4E70_hudPanels.livesPhase = HUDPANEL_SHOWN;
            D_800F4E70_hudPanels.livesTimer = 0x28;
        } else {
            slideY = t;
        }
        break;
    case HUDPANEL_SHOWN:
        D_800F4E70_hudPanels.livesTimer -= 1;
        if (D_800F4E70_hudPanels.livesTimer < 0) {
            D_800F4E70_hudPanels.livesPhase = HUDPANEL_SLIDE_OUT;
            D_800F4E70_hudPanels.livesTimer = 0x28;
        }
        break;
    case HUDPANEL_SLIDE_OUT:
        timer = (u16)D_800F4E70_hudPanels.livesTimer - 2;
        D_800F4E70_hudPanels.livesTimer = timer;

        if ((s16)timer < 0) {
            D_800F4E70_hudPanels.livesPhase = HUDPANEL_DONE;
        }

        w = 0x28 - timer;
        slideY = w;

        if ((s16)w < 0) {
            slideY = 0;
        }
        break;
    case HUDPANEL_DONE:
        D_800F4E70_hudPanels.flags &= ~HUD_LIVES;
        return 0;
    }

    Hud_DrawDigit_8005F7A0(0x34, slideY + 0xD8, -1);
    f = 1;
    numberY = slideY + 0xD8;
    base = D_800EC410_game.lives;
    lim = base - 1;

    if (D_800F4E70_hudPanels.livesFlash != 0) {
        D_800F4E70_hudPanels.livesFlash--;
        lim = base - 2;

        if (D_800F4E70_hudPanels.livesFlash < 9) {
            numberY = slideY + 0xD7;
            n = f;
            numberY += (D_800F4E70_hudPanels.livesFlash & n) << n;
            lim = base - 1;
        } else if (D_800F4E70_hudPanels.livesFlash < 0x1A) {
            f = D_800F4E70_hudPanels.livesFlash & 2;
        }
    }

    if (f) {
        Hud_DrawNumber_8005F8AC((struct XStep24 *)0x4C, numberY, lim);
    }

    Hud_DrawLivesIcon_8005F62C(0x14, slideY + 0xD0);
    p = &D_800F4E70_hudPanels;

    if (slideY < 0x1C) {
        p->hintsOffsetY = slideY - 0x1C;
    } else {
        p->hintsOffsetY = 0;
    }

    return 0;
}

// ---- The Energy Chip counter ---------------------------------------------

// skipDropIn != 0 (the pause screen) sets chipTimer straight to 0x4B, in the hold after the drop-in (Hud_DrawChipCount_8005FDA0:
// 0-0xE drop in, to 0x50 hold, slide out, done at 0x5B); 0 (collision.c, after it changes energyChips) restarts a finished counter (timer 0) and sets a shown one back to 8, inside the drop-in.
s32 Hud_ShowChipCounter_800959A0(s32 skipDropIn) {
    s32 timer;

    D_800F4E70_hudPanels.flags |= HUD_CHIPS;
    timer = D_800F4E70_hudPanels.chipTimer;

    if (skipDropIn != 0) {
        D_800F4E70_hudPanels.chipTimer = 0x4B;
        return 0;
    }

    if (timer < 0xE) {
        return 0;
    }

    if (timer >= 0x50) {
        D_800F4E70_hudPanels.chipTimer = 0;
        return 0;
    }

    if (timer < 0x50) {
        D_800F4E70_hudPanels.chipTimer = 8;
    }

    return 0;
}

s32 Hud_DrawChipCounter_80095A04(void) {
    if (Hud_DrawChipCount_8005FDA0() != 0) {
        D_800F4E70_hudPanels.flags &= ~HUD_CHIPS;
    }

    return 0;
}
