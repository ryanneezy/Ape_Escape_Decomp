// main.c: the game's top-level loop (Game_Main: the mode table, loading each mode's KKIIDDZZ overlay into the
// overlay slot and calling its handler) and an empty mode handler, 0x8005BDE0-0x8005BF0C, Game_Main ..
// Game_ModeStub04 in address order. One of the developers' original files, recovered from the link layout:
// nop padding closes the text on both sides (1 word after Cutscene_EndRoomFixup, 1 before Gfx_ResetScreen at
// 0x8005BF10); its data (the mode table D_800AFB10_modeTable) starts on a 16-byte boundary after 12 bytes of
// padding. The file name is ours, from Game_Main; no string names it.
#include "ctx.h"
#include "game.h"
#include "cd.h"
#include "debug.h"
#include "libetc.h"

// An entry of the game mode table D_800AFB10_modeTable, indexed by Game.gameMode.
typedef struct GameModeEntry {
    s32 (*handler)(void);               // mode handler
    s32 fileId;                         // KKIIDDZZ overlay read to 0x80136000; < 0 none
} GameModeEntry;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern GameModeEntry D_800AFB10_modeTable[];

// The game's top-level loop, jumped to from the crt0 entry. The current game
// mode is D_800EC410_game+0x8128 (starts at 0). For each mode, D_800AFB10_modeTable
// gives { handler, file id }: a file id >= 0 is a KKIIDDZZ overlay, read to the
// overlay slot 0x80136000 before the handler runs. Handlers set the next mode
// and return. The mode list is GAME_MODE_* in include/game.h.
s32 Game_Main_8005BDE0(void) {
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    s32 unused[2];
    s32 temp;

    Gcc_main_800143D0();
    SetVideoMode(MODE_PAL);
    Game_InitSystem_8005CD70();
    D_800EC410_game.gameMode = GAME_MODE_BOOT;
    do {
#ifdef APE_NATIVE
        { static int prev_mode = -1;
          if (D_800EC410_game.gameMode != prev_mode) {
              extern int fprintf(void *, const char *, ...);
              extern void *__stderrp;
              fprintf(__stderrp, "gameMode: %d\n", D_800EC410_game.gameMode);
              prev_mode = D_800EC410_game.gameMode;
          }
        }
#endif
        temp = D_800AFB10_modeTable[D_800EC410_game.gameMode].fileId;
        if (temp >= 0) {
            Cd_ReadFile_800112E4(temp, 0x80136000);
            Cd_Sync_8001256C(0);
#ifdef APE_NATIVE
            { extern void overlay_mgr_on_load(int, unsigned int);
              overlay_mgr_on_load(temp, 0x80136000); }
#endif
        }

        if (D_800EC410_game.gameMode == GAME_MODE_TIME_STATION) {
            if ((D_800EC410_game.transitionReq.h == TRANSITION_ARCADE) || (D_800EC410_game.transitionReq.h == TRANSITION_GALAXY_MONKEY)) {
                D_800EC410_game.room = ROOM_SELECT4;
            } else {
                D_800EC410_game.room = ROOM_SELECT1;
            }

            Load_StartTable_80011104(LOAD_FROM_ROOM, D_800EC410_game.room);

            while (Load_Poll_800116C0() == 0) {
                Cd_Manage_800125B8();
                VSync(2);
            }
        }

#ifdef APE_NATIVE
        {
            s32 (*fn)(void) = D_800AFB10_modeTable[D_800EC410_game.gameMode].handler;
            uintptr_t a = (uintptr_t)fn;
            if (a != 0 && a < 0x100000000ULL) {
                extern void *psx_dispatch(unsigned int);
                fn = (s32 (*)(void))psx_dispatch((unsigned int)a);
            }
            if (fn == 0 || fn() < 0) { return 0; }
        }
#else
        if (D_800AFB10_modeTable[D_800EC410_game.gameMode].handler() < 0) {
            return 0;
        }
#endif

        Cd_Manage_800125B8();
    } while (1);
}

int Game_ModeStub04_8005BF04(void) {
    return 0;
}
GameModeEntry D_800AFB10_modeTable[] = {
    { (s32 (*)(void))0x80136000, 385 }, { (s32 (*)(void))0x80136000, 385 }, { (s32 (*)(void))0x801368A4, 385 },
    { (s32 (*)(void))0x80136000, 386 }, { Game_ModeStub04_8005BF04, -1 }, { (s32 (*)(void))0x80136000, 387 },
    { DebugMinigameMenu_Main_8008D2D0, -1 }, { (s32 (*)(void))0x80136000, 388 },
    { (s32 (*)(void))0x8013683C, 392 }, { (s32 (*)(void))0x8013606C, 393 }, { (s32 (*)(void))0x8013683C, 392 },
    { Game_InGame_8005BF90, -1 }, { (s32 (*)(void))0x80136208, 391 }, { Game_InGame_8005BF90, -1 },
    { (s32 (*)(void))0x80136AB8, 390 }, { (s32 (*)(void))0x80136208, 394 }, { (s32 (*)(void))0x80136208, 395 },
    { Game_InGame_8005BF90, -1 }, { (s32 (*)(void))0x8013683C, 392 }, { Game_InGame_8005BF90, -1 },
    { (s32 (*)(void))0x80136208, 391 }, { (s32 (*)(void))0x80136AB8, 390 }, { (s32 (*)(void))0x80136AB8, 390 },
    { (s32 (*)(void))0x8013683C, 392 }, { Game_InGame_8005BF90, -1 }, { (s32 (*)(void))0x80136208, 391 },
    { (s32 (*)(void))0x80137B40, 384 }, { (s32 (*)(void))0x801385B0, 428 }, { (s32 (*)(void))0x80136AB8, 429 },
    { (s32 (*)(void))0x80136000, 430 }, { (s32 (*)(void))0x80136000, 430 }, { (s32 (*)(void))0x80136000, 431 },
    { (s32 (*)(void))0x8013668C, 431 }, { (s32 (*)(void))0x80137694, 427 }, { Game_InGame_8005BF90, -1 },
    { (s32 (*)(void))0x80136AB8, 390 }, { Game_InGame_8005BF90, -1 }, { 0 },
};

