// ingame.c: the in-game mode (Game_InGame, the per-frame loop of a stage: update, draw, pause, exits and the
// buffer flip, with the screen reset before it) and the developer menu windows it opens (the main and pause
// windows, the sound test, Spike's KAKERU movement values, the monkey colour and collision test values),
// 0x8005BF10-0x8005CD68, Gfx_ResetScreen .. DebugMenu_SetupColTest in address order. One of the developers'
// original files, recovered from the link layout: nop padding closes the text on both sides (1 word after
// Game_ModeStub04, 2 before Game_InitSystem at 0x8005CD70); its rodata (D_800A5820_resetClearRect ..) and
// data (from D_800AFC40_strDemo, after 8 bytes of padding, through the menu tables) are its own.
// The file name is ours, from Game_InGame; no string names it. One setting builds
// the whole file: GCC 2.8.1 -O2 -G0 -mhard-float (the loop-invariant hoisting pin) with MASPSX
// (Gfx_ResetScreen needs MASPSX; tools/data/compiler_assignments.json).
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Pause_GetState_8007F634
#define DECLARES_D_800B4E8C_boatIdleCb
#include "ctx.h"
#include "game.h"
#include "pad.h"
#include "gadget.h"
#include "player.h"
#include "libgpu.h"
#include "sound.h"
#include "cd.h"
#include "roommodel.h"
#include "matrix.h"
#include "hud.h"
#include "debug.h"
#include "libetc.h"
#include "camera.h"
#include "vehicle.h"
#include "rccar.h"
#include "zako.h"
#include "monkey.h"
#include "room.h"
#include "collision.h"
#include "roomobj.h"
#include "effect.h"
#include "card.h"

// Declared as returning s32 (the definition returns signed char): the shipped code in this file needs it.
s32 Pause_GetState_8007F634(void);

// Declared as `void (*D_800B4E8C_boatIdleCb)(s32)` (vehicle.h declares `void *D_800B4E8C_boatIdleCb`): the shipped code
// in this file needs it.
extern void (*D_800B4E8C_boatIdleCb)(s32);

// A developer-menu window as DebugMenu_AddWindow_8007D338 takes it.
typedef struct {
    s16 x;                              // window x
    s16 y;                              // window y
    void *items;                        // item array (0x24-byte rows, flags 0 ends)
} MenuWindowDef;

// The swatch is libgpu.h's POLY_F4, linked through its P_TAG macros (setlen / setaddr / getaddr).

// A DrawBuffer (include/game.h) from its ordering table: the entry at +0x3FFC that DebugMenu_DrawColorSwatch links into.
typedef struct {
    u8 unk0[0x3FFC];
    u32 ot;                             // an ordering-table entry: the next pointer's low 24 bits and a length
    u8 unk4000[0x78];
} DrawBufOt;

extern s32 DebugMenu_AddWindow_8007D338(MenuWindowDef *def);

// ---- In-game loop --------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
RECT D_800A5820_resetClearRect = { 0, 0, 384, 512 };
u8 D_800AFC40_strDemo[] = "\023\024\034\036";
s32 D_800B9870_frameTime;
DebugMenuItem D_800B0254_debugMenuPause[2] = { { DEBUG_ITEM_LABEL, 0, (u8 *)"PAUSE", 0, 0, 0, 0, 0, 0, 0 }, { 0 } };
s16 D_800B029C_soundTestId[1] = { 0 };
extern void *D_800B01A8_debugMenuSoundValue; // the SOUND row's value in D_800B00EC_debugMenuMain
extern u32 D_800F46D8_monColor;
extern void *D_800B0160_debugMenuMonColValue; // the MON COL row's value in D_800B00EC_debugMenuMain
extern void *D_800B01CC_debugMenuColTestValue; // the COLTEST row's value in D_800B00EC_debugMenuMain
extern u8 D_800F46DC_colTest[6];

// Data other files use too (declared in their headers), defined in the file that owns it.
DebugMenuItem D_800AFC48_monColorItems[5] = {
    { DEBUG_ITEM_VALUE, 0, (u8 *)"R:", 0, 0, 0, 0, 0, 0, 0 }, { DEBUG_ITEM_VALUE, 0, (u8 *)"G:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"B:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_LABEL, 0, (u8 *)" ", 0, 0, 0, 0, 0, 0, 0 },
    { 0 },
};
DebugMenuItem D_800AFCFC_kakeruMenuItems[19] = {
    { DEBUG_ITEM_VALUE, 0, (u8 *)"VRSN.:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"GRAVT:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"JUMP1:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"JUMP2:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"JUMP3:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"JUMP4:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"FLY_T:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"TOBIM:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"JUMPM:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"RUNSP:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"JUSP1:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"JUSP2:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"JUSP3:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"TOBUP:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"TOBJP:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"TOBNP:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"TOBDM:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"TOBLT:", 0, 0, 0, 0, 0, 0, 0 },
    { 0 },
};
DebugMenuItem D_800AFFA8_soundMenuItems[2] = {
    { DEBUG_ITEM_VALUE_CALL, 0, (u8 *)"TEST:", 0, 0, 0, 0, 0, 0, 0 },
    { 0 },
};
DebugMenuItem D_800AFFF0_colTestMenuItems[7] = {
    { DEBUG_ITEM_VALUE, 0, (u8 *)"TYPE :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"LEVEL:", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"SPEC :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"DOWN :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"HBAK :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"RAD  :", 0, 0, 0, 0, 0, 0, 0 },
    { 0 },
};




s32 Gfx_ResetScreen_8005BF10(void) {
    RECT rect = D_800A5820_resetClearRect;

    Gfx_InitBuffers_8005D00C();
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    Matrix_Identity_8004639C(&D_800E7980_viewMatrix);
    D_800EC084_fogScale = 0;
    D_800EC41C_gameBufIdx = 0;
    return 0;
}

// Handler for every in-game mode (0xB stage, 0xD Time Station, 0x11, 0x13 time
// attack, 0x18 Buzz Attack race, 0x22, 0x24 demo); DemoRoom_Main (bns.0D9000) also calls it. Enters room
// D_800EC410_game+0x812E, runs frames (pause via Pause_Update / Pause_Open on Start
// or Select) until the transition started by Game_Transition_8005D130 ends,
// then turns the exit reason into the next game mode, e.g. 8 -> results
// (0xC, or 0x19 / 0x14 when Stage_IsTimed), 7 -> level select 9, 9 -> game
// over 0xF.
s32 Game_InGame_8005BF90(void) {
    s32 t;
    u32 pad;
    u16 id;

    Gfx_ResetScreen_8005BF10();
    Game_Transition_8005D130(TRANSITION_STAGE_ENTER, D_800EC410_game.room, 0);
    Gfx_ResetFlip_8005DE10();

    for (;;) {
        Pad_Update_80013254(1);
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
        if ((D_800EC410_game.transitionReq.h & 0xFF) == TRANSITION_DOOR_LOADING) {
            Game_UpdateExit_8005D8C0();
        } else {
            switch (Pause_Update_80082268()) {
            case 1:
            case 0:
                break;
            case PAUSE_RESULT_QUIT:
                Game_Transition_8005D130(TRANSITION_LEVEL_SELECT, D_800EC410_game.room, D_800EC410_game.entrance);
                break;
            case PAUSE_RESULT_RETRY:
                Game_Transition_8005D130(TRANSITION_RETRY, D_800EC410_game.room, D_800EC410_game.entrance);
                break;
            }

            Gfx_SwapBuffers_8005DF78();
            DebugMenu_Run_8007D590();
            MessageWindow_Update_8008E02C();
            Cutscene_UpdateInGame_8009B8DC();
            D_800EC410_game.frame++;
            DebugText_Reset_8008C470();

            if (Transition_Update_80079B70() < 0) {
#ifdef APE_NATIVE
                { extern int fprintf(void *, const char *, ...); extern void *__stderrp;
                  fprintf(__stderrp, "INGAME_EXIT: transKind=%d transReq=0x%x frame=%d\n",
                          D_800EC410_game.transitionKind,
                          D_800EC410_game.transitionReq.h,
                          D_800EC410_game.frame); }
#endif
                break;
            }

            if (D_800A8B38_demoPlaying != 0 && (D_800EC410_game.frame & 0x10)) {
                Font_DrawString_8008231C(D_800AFC40_strDemo, 0x12C, 0xD2, 2);
            }

            Camera_Update_80047BF0();
            Light_SetMode_80015D78(1, 0, 0, 0);

            if (D_800EC410_game.freezeFlags & FREEZE_PLAYER) {
                Player_Draw_80063688();
            } else {
                Player_Update_800607E0();
            }

            if (D_800F51E0_gadgets.vehicleFlags & (VEHICLE_FLAG_TANK_PLACED | VEHICLE_FLAG_BOAT_PLACED)) {
                if (D_800F51E0_gadgets.vehicleFlags & VEHICLE_FLAG_BOAT_PLACED) {
                    if (D_800EC410_game.playerMode != PLAYER_MODE_BOAT) {
                        D_800B4E8C_boatIdleCb(0);
                        Vehicle_UpdateRemount_8009B7A8();
                    }
                } else {
                    if (D_800EC410_game.playerMode != PLAYER_MODE_TANK) {
                        D_800B4E90_tankIdleCb(0);
                        Vehicle_UpdateRemount_8009B7A8();
                    }
                }
            }

            if (D_800F5B50_rcCarActive != 0) {
                if (!(D_800EC410_game.freezeFlags & FREEZE_PLAYER)) {
                    RCCar_Update_80099588();
                }

                RCCar_Draw_80099BC0();
            }
            Projectiles_UpdateAll_80084B70();
            Zako_Update_80050C54();
            Monkeys_Update_80042E38();
            Boss_Update_8005AD08();
            RoomGrid_Draw_80043AAC();
            Items_UpdateAndDraw_80084668();
            MessageObj_DrawAll_80071A58();
            RoomModels_Draw_80016F54();
            Effects_Update_80069C4C();
            Effects_UpdatePools_8006AA58();
            Countdown_Draw_800984C8();
            RoomObjs_Update_80088B98();
            Mechanisms_UpdateRoom_8005B6AC();
            Player_UpdateEyes_80067B50();

            if (D_800EC410_game.playerMode != PLAYER_MODE_CAPTURE && D_800EC410_game.playerMode != PLAYER_MODE_WARP_OUT && !(D_800EC410_game.freezeFlags & FREEZE_PLAYER)) {
                Collision_Update_800724DC();
            }

            Sound_UpdateLoops_80086944();
            Game_UpdateExit_8005D8C0();
            Hud_Draw_8005E120();
            Vram_AnimateTextures_80069258();
            t = VSync(1) - D_800EC410_game.unk82B8;
            D_800B9870_frameTime = t; // frameTime is never read

            if (t <= 0) {
                D_800B9870_frameTime = t + 0xFFFF;
            }
        }

        if (Game_PlayerInControl_8005DCA8() != 0 && EventCam_IsPlaying_8004D124() == 0 && D_800EC410_game.inputLock != INPUT_LOCKED && (D_800EC2F0_playerContact >> 28) != 8) {
            pad = D_800E53E0_pad.changed & D_800E53E0_pad.held;
            if (pad & PAD_START) {
                Pause_StopSounds_8007298C();
                Pause_Open_8007F5CC(PAUSE_STATE_RING_OPENING);
                Sound_PlaySE_800878D0(2);
            } else if ((pad & PAD_SELECT) && D_800EC410_game.stage != STAGE_BUZZ_ATTACK_1 && D_800EC410_game.stage != STAGE_BUZZ_ATTACK_2) {
                Pause_StopSounds_8007298C();
                Pause_Open_8007F5CC(PAUSE_STATE_GADGETS);
                Sound_PlaySE_800878D0(2);
            }
        }

        if ((D_800EC410_game.transitionReq.h & 0xFF) == TRANSITION_DOOR_LOADING) {
            DrawSync(0);
            VSync(2);

            if (D_800EC410_game.showCurBufOnce != 0) {
                PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
                PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
                D_800EC410_game.showCurBufOnce = 0;
            } else {
                PutDispEnv(&D_800EC410_game.db[D_800EC410_game.savedBufIdx].disp);
                PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.savedBufIdx ^ 1].draw);
            }

            DrawOTag(D_800EC410_game.ot + 0xFFF);
        } else {
            if (Pause_GetState_8007F634() != 0) {
                *D_800EC410_game.ot |= 0xFFFFFF;
            }

            Gfx_QueueFlip_8005DF10(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw, &D_800EC410_game.db[D_800EC410_game.bufIdx].disp, (void *)(D_800EC410_game.ot + 0xFFF), 0);
        }
    }

    Gfx_WaitFlip_8005DEBC();

    if (D_800EC410_game.stageKind != STAGE_KIND_DSPACE) {
        Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);
    }

    id = D_800EC410_game.room;
    if (id == 0x13 || id == 0x24 || (u32)(id - 0x5C) < 7) {
        Gadget_RestoreLoadout_8007CA70();
    }

    switch (D_800EC410_game.transitionReq.h) {
    case TRANSITION_RESULTS:
        if (D_800EC410_game.stageKind == STAGE_KIND_DSPACE) {
            Save_SetRaceResult_800964BC(D_800EC410_game.room, TRANSITION_RESULTS);
            Sound_StartBGM_80087534();
        }

        Save_UpdateBestTime_800962B0();
        Save_Commit_80095C1C();

        if (Stage_IsTimed_80097758() != 0) {
            if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
                if (D_800EC410_game.stageKind != STAGE_KIND_DSPACE) {
                    D_800EC410_game.gameMode = GAME_MODE_TIME_ATTACK_RESULTS;
                } else {
                    D_800EC410_game.gameMode = GAME_MODE_RACE_RESULTS;
                }
            } else {
                D_800EC410_game.gameMode = GAME_MODE_RACE_RESULTS;
            }
        } else {
            D_800EC410_game.gameMode = GAME_MODE_RESULTS;
        }
        break;
    case 29:
        Save_Commit_80095C1C();
        D_800EC410_game.gameMode = GAME_MODE_CREDITS_END2;
        break;
    case TRANSITION_GAME_OVER:
        D_800EC410_game.lives = 5;
        Save_Commit_80095C1C();
        D_800EC410_game.gameMode = GAME_MODE_GAME_OVER;
        break;
    case TRANSITION_ARCADE:
        Save_StoreFlags_80095DCC();
        Minigame_Run_80011A2C(D_800EC410_game.arcadeGame);
        D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
        break;
    case TRANSITION_GALAXY_MONKEY:
        Save_StoreFlags_80095DCC();
        D_800EC410_game.gameMode = GAME_MODE_GALAXY_MONKEY;
        break;
    case TRANSITION_CARD_MENU:
        Save_StoreFlags_80095DCC();
        Save_PackHeader_80095E24();
        D_800EC410_game.gameMode = GAME_MODE_CARD_MENU;
        break;
    case TRANSITION_TRAINING_DONE:
        Training_Complete_80097900();
        Save_Commit_80095C1C();
        Training_ExitRoom_800979DC();
        break;
    case 26:
        Save_SetRaceResult_800964BC(D_800EC410_game.room, 0x1A);
        Save_Commit_80095C1C();
        Sound_StartBGM_80087534();
        D_800EC410_game.gameMode = GAME_MODE_RACE_RESULTS;
        break;
    case TRANSITION_LEVEL_SELECT:
        if (D_800EC410_game.gameMode == GAME_MODE_STAGE) {
            Save_Commit_80095C1C();
        } else if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
            Save_PackHeader_80095E24();
        } else if (D_800EC410_game.gameMode == GAME_MODE_RACE) {
            Save_SetRaceResult_800964BC(D_800EC410_game.room, TRANSITION_LEVEL_SELECT);
            Save_Commit_80095C1C();
            D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
            break;
        } else if (D_800EC410_game.gameMode == GAME_MODE_TIME_STATION) {
            if ((u32)(D_800EC410_game.room - 0x5C) < 7) {
                D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
                break;
            }

            Save_StoreFlags_80095DCC();
        }

        D_800EC410_game.gameMode = GAME_MODE_LEVEL_SELECT;
        break;
    case 27:
        if (D_800EC410_game.gameMode == GAME_MODE_STAGE) {
            Save_Commit_80095C1C();
        } else if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
            Save_PackHeader_80095E24();
        }

        D_800EC410_game.gameMode = GAME_MODE_CUTSCENE;
        D_800EC410_game.cutscene = CUTSCENE_TAKEOFF;
        break;
    case 31:
        Save_StoreFlags_80095DCC();
        D_800EC410_game.gameMode = GAME_MODE_CUTSCENE;
        D_800EC410_game.cutscene = CUTSCENE_SFIN_D2;
        break;
    case TRANSITION_RETRY:
        Save_PackHeader_80095E24();

        if ((u16)(D_800EC410_game.stage - STAGE_SPECTER_LAND_A) < 6) {
            D_800EC410_game.stage = STAGE_SPECTER_LAND_A;
        }

        id = Stage_FirstRoom_8009772C(D_800EC410_game.stage);
        D_800EC410_game.room = id;

        if (id == 0x13 || id == 0x24) {
            Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);
            VSync(0);
            Cd_ReadFile_800112E4(0x1B, 0x80146000);
            Cd_Sync_8001256C(0);
            Sound_LoadBank_80086D84(2);
        }

        Load_StartTable_80011104(LOAD_FROM_ROOM, D_800EC410_game.room);

        while (Load_Poll_800116C0() == 0) {
            Cd_Manage_800125B8();
            VSync(2);
        }
        break;
    case TRANSITION_DEMO_END:
        D_800EC410_game.gameMode = GAME_MODE_CUTSCENE;
        D_800EC410_game.cutscene = CUTSCENE_TITLE;
        break;
    case TRANSITION_DEMO_ABORT:
        D_800EC410_game.gameMode = GAME_MODE_TITLE;
        break;
    case TRANSITION_DEATH:
    case TRANSITION_RESPAWN:
    case 12:
    case 13:
    case 14:
    case 15:
    case TRANSITION_CAPTURE:
    case 17:
    case TRANSITION_STAGE_CLEAR:
    case TRANSITION_LEAVE_STAGE:
    case TRANSITION_LEAVE_STAGE_END:
    case TRANSITION_ARRIVAL:
    case TRANSITION_STAGE_START:
    case 33:
    default:
        Save_Commit_80095C1C();
        D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
        break;
    }

    DrawSync(0);
    VSync(0);
    return 0;
}

// Unreferenced (no call and no pointer in the EXE). Calls the empty stub EmptyStub_8005E030(1, 0xFF00FF) and returns 0.
s32 Unused_CallEmptyStub_8005C9AC(void) {
    EmptyStub_8005E030(1, 0xFF00FF);
    return 0;
}

// ---- Developer menu windows ----------------------------------------------

// Opens the developer menu: D_800B00EC_debugMenuMain (KAKERU, MON xN, MON PRM,
// MON COL, ZAKO, SOUND, COLTEST, RESET) and a "PAUSE" window. Nothing calls it
// in the retail build. The item value pointers are 0 in the EXE but filled in at
// runtime; forcing a call in the running game shows live
// values, e.g. Spike's GRAVT 173 and RUNSP 1010 at 0x800EC0D4 / 0x800EC0F4.
void DebugMenu_Open_8005C9D4(void) {
    MenuWindowDef win;

    win.x = 0x14;
    win.y = 0x46;
    win.items = &D_800B00EC_debugMenuMain;
    DebugMenu_AddWindow_8007D338(&win);
    win.x = 0x10E;
    win.y = 0xBE;
    win.items = &D_800B0254_debugMenuPause;
    DebugMenu_AddWindow_8007D338(&win);
}

// Menu callback: DebugMenu_Run calls cb(v); the new value is Sound_PlaySE's id.
int DebugMenu_SoundTestPlay_8005CA34(s32 id)
{
    Sound_PlaySE_800878D0(id);
    return 0;
}

void DebugMenu_SetupSound_8005CA54(void) {
    void *p;
    void *q;

    q = D_800AFFA8_soundMenuItems;
    p = q;
    D_800B01A8_debugMenuSoundValue = q;
    DebugMenu_BindValue_8007D240(q, D_800B029C_soundTestId, DEBUG_VALUE_S16);
    q = 0;
    DebugMenu_SetCallback_8007D2FC(p, DebugMenu_SoundTestPlay_8005CA34);
}

// Resets Spike's movement tuning D_800EC0D0_kakeruParams to its defaults
// (gravt 173, jump1 -1650, ... toblt 2650). It is the callback of the "VRSN."
// item in the developer menu's KAKERU window; the field names are that window's
// labels.
s32 Kakeru_DefaultParams_8005CAA4(void) {
    D_800EC0D0_kakeruParams.gravt = 0xAD;
    D_800EC0D0_kakeruParams.jump1 = -0x672;
    D_800EC0D0_kakeruParams.jump2 = -0x29E;
    D_800EC0D0_kakeruParams.jump3 = -0x690;
    D_800EC0D0_kakeruParams.jump4 = 0x500;
    D_800EC0D0_kakeruParams.flyT = 1;
    D_800EC0D0_kakeruParams.tobim = 0xC8;
    D_800EC0D0_kakeruParams.jumpm = 0x780;
    D_800EC0D0_kakeruParams.runsp = 0x3F2;
    D_800EC0D0_kakeruParams.jusp1 = 0x64;
    D_800EC0D0_kakeruParams.jusp2 = 0x50;
    D_800EC0D0_kakeruParams.jusp3 = 0x3C;
    D_800EC0D0_kakeruParams.tobup = -0x76C;
    D_800EC0D0_kakeruParams.tobjp = -0x15AE;
    D_800EC0D0_kakeruParams.tobnp = -0x1158;
    D_800EC0D0_kakeruParams.tobdm = -0x78;
    D_800EC0D0_kakeruParams.toblt = 0xA5A;
    return 1;
}

void DebugMenu_SetupKakeru_8005CB3C(void) {
    u32 i;
    DebugMenuItem *p;
    u32 *q;

    i = 0;
    q = (u32 *)&D_800EC0D0_kakeruParams.vrsn;
    p = &D_800AFCFC_kakeruMenuItems[0];
    do {
        DebugMenu_BindValue_8007D240((DebugMenuItem *)p, q, DEBUG_VALUE_S32);
        q++;
        i++;
        p++;
    } while (i < 18U);

    DebugMenu_SetCallback_8007D2FC((DebugMenuItem *)&D_800AFCFC_kakeruMenuItems[0], (s32 (*)(s32))&Kakeru_DefaultParams_8005CAA4);
    DebugMenu_SetupSound_8005CA54();
}

void DebugMenu_DrawColorSwatch_8005CBBC(void) {
    POLY_F4 *p;
    DrawBufOt *b;

    p = (POLY_F4 *)D_800EC410_game.prim;
    b = (DrawBufOt *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    *(u32 *)&p->r0 = D_800F46D8_monColor;
    setlen(p, 5);
    p->code = GPU_CODE_POLY_F4;
    p->x0 = 0xA0;
    p->y0 = 0x72;
    p->x1 = 0xE0;
    p->y1 = 0x72;
    p->x2 = 0xA0;
    p->y2 = 0x7C;
    p->x3 = 0xE0;
    p->y3 = 0x7C;
    setaddr(p, getaddr(&b->ot));
    setaddr(&b->ot, p);
    D_800EC410_game.prim = p + 1;
}

void DebugMenu_SetupMonColor_8005CC78(void) {
    s32 i;

    D_800B0160_debugMenuMonColValue = &D_800AFC48_monColorItems[0];

    for (i = 0; i < 5; i++) {
        DebugMenu_BindValue_8007D240((DebugMenuItem *)&D_800AFC48_monColorItems[i], &((u8 *)&D_800F46D8_monColor)[i], DEBUG_VALUE_U8);
        DebugMenu_SetCallback_8007D2FC((DebugMenuItem *)&D_800AFC48_monColorItems[i], (s32 (*)(s32))DebugMenu_DrawColorSwatch_8005CBBC);
    }
}

void DebugMenu_SetupColTest_8005CCFC(void) {
    s32 i;

    D_800B01CC_debugMenuColTestValue = &D_800AFFF0_colTestMenuItems[0];

    for (i = 0; i < 6; i++) {
        DebugMenu_BindValue_8007D240((DebugMenuItem *)&D_800AFFF0_colTestMenuItems[i], &D_800F46DC_colTest[i], DEBUG_VALUE_U8);
    }
}
DebugMenuItem D_800B00EC_debugMenuMain[10] = {
    { DEBUG_ITEM_SUBWINDOW_LINKED, 0, (u8 *)"KAKERU", D_800AFCFC_kakeruMenuItems, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_SUBWINDOW_LINKED, 0, (u8 *)"MON xN", D_800AED00_monCountMenuItems, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_SUBWINDOW_LINKED, 0, (u8 *)"MON PRM", D_800AED6C_monParamMenuItems, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_SUBWINDOW_LINKED, 0, (u8 *)"MON COL", D_800AFC48_monColorItems, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_SUBWINDOW_LINKED, 0, (u8 *)"ZAKO", D_800AF670_zakoMenuItems, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_SUBWINDOW_LINKED, 0, (u8 *)"SOUND", D_800AFFA8_soundMenuItems, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_SUBWINDOW_LINKED, 0, (u8 *)"COLTEST", D_800AFFF0_colTestMenuItems, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_LABEL, 0, (u8 *)"~~~~~~", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_RESET, 0, (u8 *)"`1RESET", 0, 0, 0, 0, 0, 0, 0 },
    { 0 },
};

