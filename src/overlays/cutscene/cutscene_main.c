// cutscene_main.c: the cutscene overlay's entry point (mode 0x1A), 0x80137B40-0x80137D98, Cutscene_Main_80137B40
// alone. One of the developers' original files, a one-function file, recovered from the link layout: 1 nop word of
// padding after Cutscene_ClearScreens_80137AC4 end the object before it; 2 nop words pad it out to a 16-byte
// boundary, ending the object. The file name is ours: no string in the overlay names a source
// file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 with gas.
#include "ctx.h"
#include "game.h"
#include "cd.h"
#include "libetc.h"
#include "cutscene.h"
#include "card.h"
#ifdef APE_NATIVE
#include "native/port_settings.h"
#endif

// Story cutscenes (mode 0x1A; overlay bns.000000). Plays scene D_800EC410_game+0x8162
// with Cutscene_PlayScene_80136074, then routes by scene: 0 -> mode 8 room 1 (NEW GAME
// intro, then the Ancient Plain briefing; seen in game), 1 / 5 ->
// Time Station, 2 -> title (set by the boot sequence), 3 -> play room 0x4E,
// 4 -> mode 0x1D, 6 -> mode 0x23 (memory card), 7 -> mode 0xA room 6 (Jungle
// River), 8 -> play room 0x56.
s32 Cutscene_Main_80137B40(void) {
#ifdef APE_NATIVE
    /* Skip unconditionally: Cutscene_PlayScene uses PTOI(s32, &cmds) which
     * truncates 64-bit pointers. Vanilla-mode guard deferred until the
     * PTOI fix lands. */
    goto cutscene_set_next_mode;
#endif
    VSync(2);
    Cutscene_PlayScene_80136074(D_800EC410_game.cutscene);
    Load_StartTable_80011104(LOAD_FROM_TABLE, 0xC);

    for (;;) {
        if (Load_Poll_800116C0() != 0) {
            break;
        }

        Cd_Manage_800125B8();
        VSync(2);
    }

#ifdef APE_NATIVE
cutscene_set_next_mode:
#endif
    switch (D_800EC410_game.cutscene) {
    case CUTSCENE_OP:
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING_FIRST;
        D_800EC410_game.room = ROOM_AWORLD1;
        break;
    case CUTSCENE_INTER:
        D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
        Save_MarkCutsceneSeen_80096620(1);
        break;
    case CUTSCENE_TITLE:
        D_800EC410_game.gameMode = GAME_MODE_TITLE;
        break;
    case CUTSCENE_TAKEOFF:
        D_800EC410_game.gameMode = GAME_MODE_STAGE;
        D_800EC410_game.room = ROOM_AMUSEF1;
        Load_StartTable_80011104(LOAD_FROM_ROOM, 0x4E);

        for (;;) {
            if (Load_Poll_800116C0() != 0) {
                break;
            }

            Cd_Manage_800125B8();
            VSync(2);
        }
        break;
    case CUTSCENE_END1:
        D_800EC410_game.gameMode = GAME_MODE_CREDITS_END1;
        Save_MarkCutsceneSeen_80096620(4);
        break;
    case CUTSCENE_END2:
        D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
        Save_MarkCutsceneSeen_80096620(5);
        break;
    case CUTSCENE_END3:
        D_800EC410_game.gameMode = GAME_MODE_CARD_SAVE_PROMPT;
        break;
    case CUTSCENE_JUNGLE:
        Save_SetProgressByte_80096440(0xB, SAVE_PROGRESS_DONE);
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING;
        D_800EC410_game.room = ROOM_JUNGLE1;
        break;
    case CUTSCENE_SFIN_D2:
        D_800EC410_game.gameMode = GAME_MODE_STAGE;
        D_800EC410_game.room = ROOM_AMUSEF9;
        Load_StartTable_80011104(LOAD_FROM_ROOM, 0x56);

        for (;;) {
            if (Load_Poll_800116C0() != 0) {
                break;
            }

            Cd_Manage_800125B8();
            VSync(2);
        }
        break;
    }

    return 0;
}
