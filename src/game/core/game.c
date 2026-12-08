// game.c: the game system (initialising and shutting down the libraries, a new game's state, the vsync and
// drawsync callbacks, the draw buffers, Game_Transition and the per-frame exit handling, the stage clock)
// and the buffer flip queued to the vsync, 0x8005CD70-0x8005E028, Game_InitSystem .. Unused_GetGame8104 in
// address order. One of the developers' original files, recovered from the link layout: nop padding closes
// the text on both sides (2 words after DebugMenu_SetupColTest, 2 before EmptyStub at 0x8005E030); its rodata
// (from D_800A59C0_transitionClearRect), data (the clock flags D_800B02A0_clockRunning ..), small data
// (D_800B4E20_drawSyncTime) and bss (D_800B9880_vsyncFlip) are its own. Less certain:
// seven 16-aligned function starts inside it (Gfx_ResetFlip among them, where the name
// family changes) have no data on either side to rule a hidden boundary in or out, so the flip queue may
// be a file of its own. The file name is ours, from the Game_ prefix; no string names it.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Load_RoomStartSector_80010D04
#define DECLARES_Sound_SetStereo_80087D3C
#define DECLARES_PadInitDirect
#define DECLARES_SetDefDrawEnv
#define DECLARES_PutDispEnv
#define DECLARES_PutDrawEnv
#define DECLARES_DrawOTag
#define DECLARES_D_800EC420_gameDb
#include "ctx.h"
#ifdef APE_NATIVE
#include <stdio.h>
#endif
#include "pad.h"
#include "game.h"
#include "libgpu.h"
#include "cd.h"
#include "player.h"
#include "sound.h"
#include "camera.h"
#include "card.h"
#include "libetc.h"
#include "libgte.h"
#include "libapi.h"
#include "mem.h"
#include "roommodel.h"
#include "gadget.h"
#include "room.h"

// Declared as returning s32 (the definition returns void): the shipped code in this file needs it.
s32 Load_RoomStartSector_80010D04(s32 room);

// Declared as taking stereo as s32 (the definition takes s16): the shipped code in this file needs it.
s32 Sound_SetStereo_80087D3C(s32 stereo);

// Declared as taking argument 1 as void * and argument 2 as void * (Sony's declaration in libpad.h: void
// PadInitDirect(u8 *, u8 *)): the shipped code in this file needs it.
extern void PadInitDirect(void *, void *);

// Declared as returning void and taking env as void * (Sony's declaration in libgpu.h: DRAWENV *SetDefDrawEnv(DRAWENV
// *env, int x, int y, int w, int h)): the shipped code in this file needs it.
extern void SetDefDrawEnv(void *, s32, s32, s32, s32);

#ifndef APE_NATIVE
// Declared as returning void and taking env as s32 (Sony's declaration in libgpu.h: DISPENV *PutDispEnv(DISPENV *env)):
// the shipped code in this file needs it.
extern void PutDispEnv(s32);
#else
extern void PutDispEnv(void *);
#endif

#ifdef APE_NATIVE
extern void PutDrawEnv(void *);
extern void DrawOTag(void *);
#else
// Declared as returning void and taking env as s32 (Sony's declaration in libgpu.h: DRAWENV *PutDrawEnv(DRAWENV *env)):
// the shipped code in this file needs it.
extern void PutDrawEnv(s32);

// Declared as taking p as s32 (Sony's declaration in libgpu.h: void DrawOTag(u32 *p)): the shipped code in this file
// needs it.
extern void DrawOTag(s32);
#endif

// Declared as `DrawBuffer D_800EC420_gameDb[2]` (game.h declares `DRAWENV D_800EC420_gameDb`): the shipped code in
// this file needs it.
#ifndef APE_NATIVE
extern DrawBuffer D_800EC420_gameDb[2];
#endif

// The queued buffer flip D_800B9880_vsyncFlip that the vsync callback applies.
typedef struct FlipQueue {
    u16 vsyncCount;                     // vsyncs counted by Gfx_VSyncFlip; reset to 0 when a queued flip is applied
    u16 pending;                        // 1 = a flip is queued (Gfx_QueueFlip); Gfx_VSyncFlip clears it once applied, Gfx_WaitFlip spins while it is set
#ifdef APE_NATIVE
    uintptr_t drawEnv;
    uintptr_t dispEnv;
    uintptr_t ot;
    uintptr_t ot2;
#else
    s32 drawEnv;                        // DRAWENV * for PutDrawEnv (Gfx_QueueFlip arg 0)
    s32 dispEnv;                        // DISPENV * for PutDispEnv (Gfx_QueueFlip arg 1)
    s32 ot;                             // OT for DrawOTag (Gfx_QueueFlip arg 2)
    s32 ot2;                            // second OT for DrawOTag, 0 = none (Gfx_QueueFlip arg 3)
#endif
} FlipQueue;

void Game_DrawSyncCallback_8005CFE0(void);
void StageClock_Add60Ticks_8005DD74(s16 n);
s32 StageClock_Tick_8005DDD0(void);
void Gfx_VSyncFlip_8005DE24(void);
extern void func_8013EA24(void);

// ---- System setup and shutdown -------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
int D_800B4E20_drawSyncTime = 0;
extern s32 D_800E3958_cdLoadPhase;
extern s32 D_800E3960_cdSeekSector;
s16 D_800B02A2_clockHold = 0;
RECT D_800A59C0_transitionClearRect = { 0, 0, 384, 512 };
s16 D_800B02A0_clockRunning = 0;
FlipQueue D_800B9880_vsyncFlip;

// Data other files use too (declared in their headers), defined in the file that owns it.
Game D_800EC410_game;

#ifdef APE_NATIVE
/* Native primitive buffers: placed in BSS next to D_800EC410_game so they
 * share the same 16 MB address page.  The game's 24-bit OT link scheme
 * stores only the low 24 bits of a pointer and reconstructs the full
 * address using the upper bits of the OT base.  That only works when
 * the OT and the primitives are within the same 16 MB region.
 * 0x30000 per buffer matches the PS1 prim range (160–192 KB each). */
u8 native_prim_buf[2][0x30000] __attribute__((aligned(16)));
#endif

void Game_InitSystem_8005CD70(void) {
    ResetCallback();
    InitGeom();
    Snd_Init_800A14CC();
    Sound_Init_80086110();
    CdInit();
    Cd_InitManager_800110B0();
    Card_Init_80010AF0();
    PadInitDirect(&D_800E5390_padBufs[0], &D_800E5390_padBufs[1]);
    PadStartCom();
    ChangeClearPAD(0);
    Pad_Setup_80012CA0(0);
    Mem_Init_8008C0FC();
    Gte_SetProjection_80020AA8();
    DrawSyncCallback(Game_DrawSyncCallback_8005CFE0);
    VSyncCallback(Game_VSyncCallback_8005CF54);
    D_800E55A0_padActionStickMode = PAD_ACTION_STICK_OBJECTIVE;
    Cd_LoadFileTable_80011CF8();
}

// Unreferenced empty stub that returns 0.
int Unused_ReturnZero_8005CE1C(void) {
    return 0;
}

s32 Game_ResetNewGame_8005CE24(void) {
#ifdef APE_NATIVE
    Game *ctx = &D_800EC410_game;
#else
    u32 base = PTOI(u32, &D_800EC410_game);
    GameHi *ctx = (GameHi *)(base + 0x8000);
#endif

    ctx->vibration = 0;
    ctx->remoteVib = 0;
    ctx->transitionReq.h = 0;
    ctx->clearStatus = CLEAR_STATUS_NONE;
    ctx->stereo = 1;
    ctx->lives = 5;
    ctx->slingFlashMax = 9;
    ctx->slingGuidedMax = 9;
    ctx->monkeysCaught = 0;
    ctx->energyChips = 0;
    ctx->coins = 0;
    ctx->gameOvers = 0;
    D_800EC410_game.frame = 0;
    ctx->room = 0xFFFF;
    ctx->arcadeGame = ARCADE_SKI_KIDZ_RACING;
    ctx->monkeyBookStageIdx = 0;
    ctx->stageClock = 0;
    ctx->selEra = 0;
    ctx->selStage = 0;
    ctx->unk8104 = 2;
    ctx->vibration = 1;
    Sound_ResetVolume_80086500(1);
    Sound_SetStereo_80087D3C(ctx->stereo);
    Gadget_SetupOnRoomEnter_8007B1CC();
    Save_NewGame_80095A40();
    return 0;
}

void Game_ShutdownSystem_8005CEE0(void) {
    DrawSync(0);
    Sound_Shutdown_80087334();
    Card_Shutdown_80010B1C();
    StopRCnt(RCntCNT0);
    StopRCnt(RCntCNT1);
    StopRCnt(RCntCNT2);
    StopRCnt(RCntCNT3);
    ResetGraph(3);
    PadStopCom();
    StopCallback();
}

// ---- Callbacks and draw buffers ------------------------------------------

void Game_VSyncCallback_8005CF54(void) {
    u32 clock;

    Gfx_VSyncFlip_8005DE24();

    if (StageClock_Tick_8005DDD0() != 0) {
        clock = D_800EC410_game.stageClock + 1;
        D_800EC410_game.stageClock = clock;

        if (clock > 0x493DF) {
            D_800EC410_game.stageClock = 0x493DF;
        }
    }

    if (D_800A8B38_demoPlaying == 0) {
        Pad_ReadSticks_8001300C();
    }

    Snd_Tick_8009BB70();
    Sound_ClearFrameSE_80088650();
}

void Game_DrawSyncCallback_8005CFE0(void) {
    int *p = &D_800B4E20_drawSyncTime;
    *p = VSync(1);
}

s32 Gfx_InitBuffers_8005D00C(void) {
    Game *hdr;
    DrawBuffer *p0;
    DrawBuffer *p1;

    SetGeomOffset(0xC0, 0x80);

#ifdef APE_NATIVE
    p0 = &D_800EC410_game.db[0];
    p1 = &D_800EC410_game.db[1];
    hdr = &D_800EC410_game;
#else
    p0 = &D_800EC420_gameDb[0];
    p1 = &D_800EC420_gameDb[1];
    hdr = (Game *)((u8 *)p0 - offsetof(Game, db));
#endif

    SetDefDrawEnv(p0, 0, 0, 0x180, 0x100);
    SetDefDrawEnv(p1, 0, 0x100, 0x180, 0x100);
    SetDefDispEnv(&p0->disp, 0, 0x100, 0x180, 0x100);
    SetDefDispEnv(&p1->disp, 0, 0, 0x180, 0x100);

    hdr->db[0].draw.dtd = hdr->db[1].draw.dtd = 1;
    hdr->db[0].disp.screen.x = hdr->db[1].disp.screen.x = 4;
    hdr->db[0].disp.screen.y = hdr->db[1].disp.screen.y = 0x14;
    hdr->db[0].draw.isbg = hdr->db[1].draw.isbg = 0;
    hdr->db[0].disp.isinter = hdr->db[1].disp.isinter = 0;
    hdr->db[0].disp.screen.h = hdr->db[1].disp.screen.h = 0x100;
#ifdef APE_NATIVE
    extern u8 native_prim_buf[2][0x30000];
    hdr->db[0].primBase = native_prim_buf[0];
    hdr->db[1].primBase = native_prim_buf[1];
#else
    hdr->db[0].primBase = (void *)PSX_RAM_PTR(0x801A8000);
    hdr->db[1].primBase = (void *)PSX_RAM_PTR(0x801D0000);
#endif
    p0->draw.r0 = 0;
    p0->draw.g0 = 0;
    p0->draw.b0 = 0;
    p1->draw.r0 = 0;
    p1->draw.g0 = 0;
    p1->draw.b0 = 0;
    SetDispMask(1);
    return 0;
}

// ---- Transitions and exits -----------------------------------------------

// Starts a transition: stores `mode` as the exit reason D_800EC410_game+0x8134 and
// runs its setup. The in-game loop (Game_InGame_8005BF90) keeps running until
// the transition completes, then maps the reason to the next game mode.
// Reasons seen in game or followed through the code:
//   1 enter a room, 3 playing, 7 leave to the level select (Time Station pad,
//   pause QUIT), 0x13 -> 0x14 -> 8 reached the stage exit/goal, 10 death
//   (takes a life; at 0 lives -> 9, game over), 0xB respawn, 0x18/0x19 stage
//   arrival, 16 monkey caught (+0x816E++), 0x1C pause Retry, 0x20 / 0x22 attract demo ended / interrupted.
// While the reason is 0x20 or 0x22 further requests are ignored.
s32 Game_Transition_8005D130(s32 mode, s32 room, s32 entrance) {
    RECT r;

    r = D_800A59C0_transitionClearRect;

    if ((u8)D_800EC410_game.transitionReq.h == TRANSITION_DEMO_END || (u8)D_800EC410_game.transitionReq.h == TRANSITION_DEMO_ABORT) {
        return 0;
    }

    D_800EC410_game.transitionReq.h = mode;

    switch (mode & 0xFF) {
    case TRANSITION_STAGE_ENTER:
        D_800E3950_cd.exitPending = -1;
        D_800E3950_cd.loadPhase = CD_LOAD_PHASE_WAIT;
        D_800E3950_cd.seekSector = -1;
        StageClock_Stop_8005DD58();
        D_800B02A2_clockHold = 0;
        D_800EC410_game.stageClock = 0;

        if (D_800EC410_game.room != ROOM_AMUSEF9) {
            Stage_EnterRoom_80096794(room);
            Player_Init_8003274C();
        }

        Room_Enter_80031B80(room, entrance);
        D_800EC410_game.transitionKind = TRANSITION_KIND_FADE_IN;
        D_800EC410_game.transitionTimer = 0x30;

        if (D_800EC410_game.stageKind == STAGE_KIND_DSPACE) {
            break;
        }

        if (D_800EC410_game.room == ROOM_AMUSEF1) {
            break;
        }

        if (D_800EC410_game.room == ROOM_AMUSEF9) {
            break;
        }

        if (D_800EC410_game.stage == STAGE_ATTRACT_DEMO) {
            break;
        }

#ifdef APE_NATIVE
        Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
#else
        Player_SetMode_8007B3D4(PLAYER_MODE_WARP_IN);
#endif
        break;
    case TRANSITION_DOOR_ENTERED:
        ClearImage(&r, 0, 0, 0);
        DrawSync(0);
        StageClock_Start_8005DD48();
        Room_RestoreStateOnEnter_800973C0(room);

        if (room == 0x35 || room == 0x18) {
            Sound_StopAndUnload_800870A8(SOUND_UNLOAD_NONE);
        }

        if (Sound_RoomSwapsBGM_80086FD8(room, D_800EC410_game.room)) {
            Sound_StopAndUnload_800870A8(SOUND_UNLOAD_BGM);
        }

        if ((u32)(room - 0x36) < 2 || room == 0x19 || room == 0x49) {
            Sound_StartBGM_80087534();
        }

        Room_Enter_80031B80(room, entrance);
        D_800EC410_game.transitionKind = TRANSITION_KIND_WIPE_IN;
        D_800EC410_game.transitionTimer = 0x18;
        Sound_PlaySE_800878D0(SE_DOOR);
        break;
    case 13:
        StageClock_Start_8005DD48();
        D_800B02A2_clockHold = 0;
        Room_RestoreStateOnEnter_800973C0(room);

        if (room != 0x35 && room != 0x18 && room != 0x57 && room != 0x48) {
            Sound_StartBGM_80087534();
        }

        Player_Init_8003274C();
        Room_Enter_80031B80(room, entrance);
        D_800EC410_game.db[1].draw.isbg = 0;
        D_800EC410_game.db[0].draw.isbg = 0;
        D_800EC410_game.transitionKind = TRANSITION_KIND_FADE_IN;
        D_800EC410_game.transitionTimer = 0x30;
        break;
    case TRANSITION_ARRIVAL:
        Transition_ArrivalInit_80095000();
        break;
    case TRANSITION_STAGE_START:
        Transition_StageStartInit_80095028();
        break;
    case 27:
        Save_SetProgressByte_80096440(0xA, SAVE_PROGRESS_DONE);
    case TRANSITION_LEVEL_SELECT:
        Stage_StoreProgress_80096EEC();
    case TRANSITION_ARCADE:
    case TRANSITION_CARD_MENU:
    case TRANSITION_RETRY:
    case TRANSITION_GALAXY_MONKEY:
        if ((mode & 0xFF) != 0x1B) {
            Player_SetMode_8007B3D4(PLAYER_MODE_WARP_OUT);
            D_800EC410_game.freezeFlags = (FREEZE_MONKEYS | FREEZE_ZAKO);
        } else {
            Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);
        }
    case 26:
    case 31:
    case TRANSITION_DEMO_END:
    case TRANSITION_DEMO_ABORT:
        Sound_FadeOutBGM_800876E4();
        D_800EC410_game.transitionKind = TRANSITION_KIND_FADE_OUT;
        D_800EC410_game.transitionTimer = 0;
        Camera_ExitLook_80048450();
        Camera_EndSlingshotAim_8004B530();

        if ((mode & 0xFF) == TRANSITION_DEMO_END || (mode & 0xFF) == TRANSITION_DEMO_ABORT) {
            Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);
        }
        break;
    case 29:
        Stage_UpdateClearStatus_80097CDC();
        Save_StoreStageStatus_80096718(D_800EC410_game.stage);
    case TRANSITION_TRAINING_DONE:
        D_800EC410_game.freezeFlags = -1;
        D_800EC2A0_player.moveZ = 0;
        D_800EC2A0_player.moveY = 0;
        D_800EC2A0_player.moveX = 0;
        Sound_FadeOutBGM_800876E4();
        D_800EC410_game.transitionKind = TRANSITION_KIND_FADE_OUT;
        D_800EC410_game.transitionTimer = 0;
        break;
    case TRANSITION_GAME_OVER:
        Sound_FadeOutBGM_800876E4();

        if (++D_800EC410_game.gameOvers >= 0x100) {
            D_800EC410_game.gameOvers = 0xFF;
        }
    case TRANSITION_RESULTS:
        if (D_800EC410_game.stage == STAGE_ATTRACT_DEMO) {
            Game_Transition_8005D130(TRANSITION_DEMO_END, D_800EC410_game.room, D_800EC410_game.entrance);
            break;
        }

        if ((mode & 0xFF) == TRANSITION_RESULTS) {
            Save_StoreStageStatus_80096718(D_800EC410_game.stage);
        }

        Stage_StoreProgress_80096EEC();
        D_800EC410_game.transitionKind = TRANSITION_KIND_FADE_OUT;
        D_800EC410_game.transitionTimer = 0;
        break;
    case TRANSITION_PLAYING:
    case 12:
        D_800E3950_cd.exitPending = -1;
        D_800E3950_cd.seekSector = -1;
        break;
    case TRANSITION_DOOR_ZONE:
        D_800E3960_cdSeekSector = -1;
        Load_SeekRoom_800114D8(room);
        break;
    case TRANSITION_DOOR_LOADING:
        StageClock_Stop_8005DD58();
        Room_StoreStateOnExit_8009708C(room);

        if (Load_StartsAtFirstFile_800115F4(D_800EC410_game.room, room)) {
            Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);
        }

        Sound_PlaySE_800878D0(SE_DOOR);
        Load_ReadCurrent_80011208();
        D_800EC410_game.transitionTimer = 0;

        if (D_800EC410_game.playerMode == PLAYER_MODE_TANK) {
            D_800EC2A0_player.heldGadget = D_800EC2A0_player.prevGadget;
        }

        Gfx_WaitFlip_8005DEBC();
        D_800EC410_game.showCurBufOnce = 1;
        D_800EC410_game.savedBufIdx = D_800EC410_game.bufIdx;
        break;
    case TRANSITION_DEATH:
        StageClock_Stop_8005DD58();

        if (D_800EC410_game.stage == STAGE_ATTRACT_DEMO) {
            Game_Transition_8005D130(TRANSITION_DEMO_END, D_800EC410_game.room, D_800EC410_game.entrance);
            break;
        }

        if (D_800EC410_game.stageKind == STAGE_KIND_DSPACE) {
            Game_Transition_8005D130(0x1A, D_800EC410_game.room, D_800EC410_game.entrance);
            break;
        }

        if ((u16)(D_800EC410_game.stage - STAGE_TIME_STATION) >= 2 && D_800EC410_game.gameMode != GAME_MODE_TIME_ATTACK) {
            D_800EC410_game.lives--;
        }

        if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
            StageClock_Add60Ticks_8005DD74(0xA);
        }

        D_800EC410_game.db[1].draw.isbg = 1;
        D_800EC410_game.db[0].draw.isbg = 1;

        if (D_800EC410_game.lives == 0) {
            Game_Transition_8005D130(TRANSITION_GAME_OVER, D_800EC410_game.room, D_800EC410_game.entrance);
            break;
        }

        D_800E3958_cdLoadPhase = CD_LOAD_PHASE_WAIT;
        Game_Transition_8005D130(TRANSITION_RESPAWN, D_800EC410_game.room, D_800EC410_game.entrance);
        break;
    case TRANSITION_RESPAWN:
        StageClock_Stop_8005DD58();
        D_800E3950_cd.exitPending = -1;
        D_800E3950_cd.loadPhase = CD_LOAD_PHASE_WAIT;
        D_800E3950_cd.seekSector = -1;
        Room_StoreStateOnExit_8009708C(room);
        Sound_FadeOutBGM_800876E4();
        D_800EC388_playerCookies = 0;
        D_800EC410_game.transitionKind = TRANSITION_KIND_FADE_OUT_RESPAWN;
        D_800EC410_game.transitionTimer = 0;
        Load_SeekRoom_800114D8(room);
        break;
    case TRANSITION_CAPTURE:
        D_800EC410_game.monkeysCaught++;
        Player_SetMode_8007B3D4(PLAYER_MODE_CAPTURE);
        break;
    case 17:
        Game_Transition_8005D130(TRANSITION_PLAYING, D_800EC410_game.room, D_800EC410_game.entrance);
        break;
    case TRANSITION_STAGE_CLEAR:
        StageClock_Stop_8005DD58();
        Stage_UpdateClearStatus_80097CDC();
        Transition_StageClearInit_8009551C();
        break;
    case TRANSITION_LEAVE_STAGE:
        Player_SetMode_8007B3D4(PLAYER_MODE_LEAVE_STAGE);
        Transition_LeaveStageInit_8009554C();
        Cd_PlayXA_80011F6C(0x39);
        break;
    case TRANSITION_LEAVE_STAGE_END:
        Transition_LeaveStageEndInit_80095668();
        break;
    case 33:
        func_8013EA24();
        D_800EC410_game.freezeFlags = FREEZE_PLAYER;
        break;
    case TRANSITION_DOOR_READY:
    case 14:
    case 15:
        break;
    }

    return 0;
}

s32 Game_UpdateExit_8005D8C0(void) {
    u16 st;
    s32 flags;
    s32 r;
    s32 t;

    st = D_800EC410_game.transitionReq.h & 0xFF;
    if (st >= 3 && st <= 5) {
        if (D_800EC2FE_playerState == PLAYER_STATE_DEATH_END || D_800EC2FE_playerState == PLAYER_STATE_DROWN_END || D_800EC2FE_playerState == PLAYER_STATE_PIT_FALL)
            Game_Transition_8005D130(TRANSITION_DEATH, D_800EC410_game.room, D_800EC410_game.entrance);
    }

    Cd_Manage_800125B8();
    st = D_800EC410_game.transitionReq.h;
    if ((st & 0xC000) && D_800E3950_cd.state == CD_STATE_IDLE) {
        D_800E3950_cd.exitPending = -1;
        D_800E3950_cd.seekSector = -1;
        D_800E3950_cd.loadPhase = CD_LOAD_PHASE_WAIT;
        D_800EC410_game.transitionReq.h = st & 0x7FFF;
    }

    flags = D_800EC410_game.transitionReq.h & 0x6000;


    switch (D_800EC410_game.transitionReq.h & 0xFF) {
    case TRANSITION_PLAYING:
        r = Room_CheckTriggerZones_80010D80(0);
        if (r >= 0) {
            if (D_800E3950_cd.exitPending < 0) {
                D_800E3950_cd.exitPending = 0;
                D_800E3950_cd.exitZone = r;

                if (D_800E3950_cd.seekSector == Load_RoomStartSector_80010D04(r >> 8))
                    Game_Transition_8005D130(flags | TRANSITION_DOOR_READY, r >> 8, r & 0xFF);
                else
                    Game_Transition_8005D130(flags | TRANSITION_DOOR_ZONE, r >> 8, r & 0xFF);
            }
        } else {
            D_800E3950_cd.exitPending = -1;
        }
        break;
    case TRANSITION_DOOR_ZONE:
        r = Room_CheckTriggerZones_80010D80(0);
        if (r < 0 || D_800E3950_cd.exitZone != r) {
            D_800E3950_cd.exitPending = -1;
            Game_Transition_8005D130(flags | TRANSITION_PLAYING, D_800EC410_game.room, D_800EC410_game.entrance);
            break;
        }

        if (Room_CheckTriggerZones_80010D80(1) >= 0) {
            D_800EC410_game.freezeFlags = -1;
            D_800EC2A0_player.moveZ = 0;
            D_800EC2A0_player.moveY = 0;
            D_800EC2A0_player.moveX = 0;
        }

        if (D_800E3950_cd.state != CD_STATE_IDLE)
            break;

        if (D_800E3950_cd.pos == D_800E3950_cd.seekPos) {
            D_800E3950_cd.loadPhase = CD_LOAD_PHASE_WAIT;
            D_800E3950_cd.seekSector = Load_RoomStartSector_80010D04(r >> 8);
            Game_Transition_8005D130(flags | TRANSITION_DOOR_READY, r >> 8, r & 0xFF);
        } else {
            D_800E3950_cd.exitPending = 0;
            Game_Transition_8005D130(flags | TRANSITION_DOOR_ZONE, r >> 8, r & 0xFF);
        }
        break;
    case TRANSITION_DOOR_READY:
        r = Room_CheckTriggerZones_80010D80(0);
        if (r < 0 || D_800E3950_cd.exitZone != r) {
            D_800E3950_cd.exitPending = -1;
            Game_Transition_8005D130(flags | TRANSITION_PLAYING, D_800EC410_game.room, D_800EC410_game.entrance);
            break;
        }

        r = Room_CheckTriggerZones_80010D80(1);
        if (r < 0)
            break;
        D_800E3950_cd.exitDest = r;
        Game_Transition_8005D130(TRANSITION_DOOR_LOADING, r >> 8, r & 0xFF);
        break;
    case TRANSITION_DOOR_LOADING:
        D_800EC410_game.transitionTimer++;
        Transition_SwapAndWipe_8007A1AC();

        switch (D_800E3950_cd.loadPhase) {
        case CD_LOAD_PHASE_WAIT:
        case 1:
            if (Load_Poll_800116C0() < 0)
                D_800E3950_cd.loadPhase = CD_LOAD_PHASE_DONE;
            break;
        case CD_LOAD_PHASE_DONE:
            t = D_800E3950_cd.exitDest;
            Game_Transition_8005D130(TRANSITION_DOOR_ENTERED, t >> 8, t & 0xFF);
            D_800E3950_cd.exitPending = -1;
            D_800E3950_cd.loadPhase = CD_LOAD_PHASE_WAIT;
            D_800E3950_cd.seekSector = -1;
            break;
        }
        break;
    case TRANSITION_ARRIVAL:
        Transition_ArrivalUpdate_80095020();
        break;
    case TRANSITION_STAGE_START:
        Transition_StageStartUpdate_80095110();
        break;
    case TRANSITION_STAGE_CLEAR:
        Transition_StageClearUpdate_80095544();
        break;
    case TRANSITION_LEAVE_STAGE:
        Transition_LeaveStageUpdate_800955A4();
        break;
    case TRANSITION_LEAVE_STAGE_END:
        D_800EC2A0_player.flags |= PLAYER_FLAG_LEAVE_STAGE;

        if (D_800E3950_cd.state == CD_STATE_IDLE)
            Transition_LeaveStageEnd_800956A8();
        break;
    case TRANSITION_STAGE_ENTER:
    case 33:
        break;
    }

    return 0;
}

s32 Game_PlayerInControl_8005DCA8(void) {
    if ((D_800EC410_game.transitionReq.b - 3) < 3U) {
        if ((D_800EC2A0_player.state != PLAYER_STATE_DEATH_END) && (D_800EC2A0_player.state != PLAYER_STATE_DROWN_END) &&
            (D_800EC2A0_player.state != PLAYER_STATE_PIT_FALL) &&
            ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_DEATH)) {
            return 1;
        }
    }

    return 0;
}

// True unless the exit reason (D_800EC410_game+0x8134) is 7 (leave to the level select, e.g. pause QUIT) or 0x1C (pause Retry);
// Player_Update starts the capture transition (0x10, or 0x21 in room 0x57) and Monkey_Think_800412D0 marks a
// hitKind-8 monkey caught only when this holds.
s32 Game_NoQuitPending_8005DD14(void) {
    u8 x = D_800EC410_game.transitionReq.b;

    if ((x != TRANSITION_LEVEL_SELECT) && (x != TRANSITION_RETRY)) {
        return 1;
    }

    return 0;
}

// ---- Stage clock ---------------------------------------------------------

void StageClock_Start_8005DD48(void) {
    D_800B02A0_clockRunning = 1;
}

void StageClock_Stop_8005DD58(void) {
    D_800B02A0_clockRunning = 0;
}

short StageClock_GetFreeze_8005DD64(void)
{
    return D_800B02A2_clockHold;
}

// adds n * 60 ticks to the stage clock
void StageClock_Add60Ticks_8005DD74(s16 n) {
    D_800EC410_game.stageClock += n * 0x3C;
}

// Each unit holds the clock for 0x3C VSyncs (StageClock_Tick counts the hold down once per VSync):
// 1.2 s on this PAL build's 50 Hz clock.
void StageClock_AddFreeze_8005DDA8(s16 units) {
    D_800B02A2_clockHold += units * 0x3C;
}

s32 StageClock_Tick_8005DDD0(void) {
    if ((D_800B02A0_clockRunning != 0) && (D_800B02A2_clockHold != 0)) {
        D_800B02A2_clockHold = D_800B02A2_clockHold - 1;
        return 0;
    }

    return D_800B02A0_clockRunning;
}

// ---- Buffer flip ---------------------------------------------------------

void Gfx_ResetFlip_8005DE10(void) {
    D_800B9880_vsyncFlip.pending = 0;
    D_800B9880_vsyncFlip.vsyncCount = 0;
}

void Gfx_VSyncFlip_8005DE24(void) {
    s32 count;

    count = D_800B9880_vsyncFlip.vsyncCount + 1;

    if (D_800B9880_vsyncFlip.pending == 0) {
        D_800B9880_vsyncFlip.vsyncCount = count;
        return;
    }

    if (count >= 2) {
#ifdef APE_NATIVE
        PutDispEnv((DISPENV *)D_800B9880_vsyncFlip.dispEnv);
        PutDrawEnv((DRAWENV *)D_800B9880_vsyncFlip.drawEnv);
        DrawOTag((u32 *)D_800B9880_vsyncFlip.ot);

        if (D_800B9880_vsyncFlip.ot2 != 0) {
            DrawOTag((u32 *)D_800B9880_vsyncFlip.ot2);
        }
#else
        PutDispEnv(D_800B9880_vsyncFlip.dispEnv);
        PutDrawEnv(D_800B9880_vsyncFlip.drawEnv);
        DrawOTag(D_800B9880_vsyncFlip.ot);

        if (D_800B9880_vsyncFlip.ot2 != 0) {
            DrawOTag(D_800B9880_vsyncFlip.ot2);
        }
#endif

        count = 0;
        D_800B9880_vsyncFlip.pending = 0;
    }

    D_800B9880_vsyncFlip.vsyncCount = count;
}

void Gfx_WaitFlip_8005DEBC(void) {
    while (D_800B9880_vsyncFlip.pending != 0) {
        VSync(0);
    }

    DrawSync(0);
}

void Gfx_QueueFlip_8005DF10(void *drawEnv, void *dispEnv, void *ot, void *ot2) {
    Gfx_WaitFlip_8005DEBC();
#ifdef APE_NATIVE
    D_800B9880_vsyncFlip.drawEnv = (uintptr_t)drawEnv;
    D_800B9880_vsyncFlip.dispEnv = (uintptr_t)dispEnv;
    D_800B9880_vsyncFlip.ot = (uintptr_t)ot;
    D_800B9880_vsyncFlip.ot2 = (uintptr_t)ot2;
#else
    D_800B9880_vsyncFlip.drawEnv = PTOI(s32, drawEnv);
    D_800B9880_vsyncFlip.dispEnv = PTOI(s32, dispEnv);
    D_800B9880_vsyncFlip.ot = PTOI(s32, ot);
    D_800B9880_vsyncFlip.ot2 = PTOI(s32, ot2);
#endif
    D_800B9880_vsyncFlip.pending = 1;
}

void Gfx_SwapBuffers_8005DF78(void) {
    DrawBuffer *buf;
    s32 idx;

    idx = D_800EC410_game.bufIdx ^ 1;
    D_800EC410_game.bufIdx = idx;
    buf = &D_800EC410_game.db[idx];
    D_800EC410_game.prim = buf->primBase;
    D_800EC410_game.ot = buf->ot;
    buf->otTerm = 0xFFFFFF;
    ClearOTagR(buf->ot, 0x1000);
    buf->ot[0] = (buf->ot[0] & 0xFF000000) | (PTOI(u32, &buf->otTerm)& 0xFFFFFF);
}

// Returns D_800EC410_game.unk8104.
s32 Unused_GetGame8104_8005E00C(void) {
    return D_800EC410_game.unk8104;
}
