#include "ctx.h"
#include "banana.h"
#include "libetc.h"
#include "libgte.h"
#include "libc.h"
#include "libapi.h"
#include "mini3_libcd.h"

// main(): Crt0_Start_801075F4 jumps here, and like any GCC main it first calls __main (Gcc_main_80107628). The three
// game objects are locals of this frame (pad at sp+0x30, display at sp+0xA8, the 0x85F4-byte game at sp+0x218). It
// runs the frame loop until pad 1 holds START or SELECT (0x900), then destroys the objects (flag 2), stops the four
// root counters and the callbacks.
s32 Banana_Main_80100DB8(void) {
    BananaPad pad;
    BananaDisp disp;
    BananaGame game;

    Gcc_main_80107628();
    ResetCallback();
    InitGeom();
    CdInit_8010DD20();
    CdSetDebug_8010DEF8(0);
    Banana_PadCreate_80101450(&pad);
    Banana_DispCreate_80100FA4(&disp);
    Banana_GameCreate_80105014(&game);
    Banana_PadInit_80101514(&pad, 1, 1);
    Banana_DispInit_801010C0(&disp, 0x180, 0x100, 0x2C0, 0x100, 0x140, 0xF0, 1, 0, 0, 0);
    Banana_DispSetClearBg_80101294(&disp, 0);
    Banana_GameInit_80105184(&game);
    Banana_LoadDebugFont_80100F40();

    do {
        Banana_PadUpdate_801018A8(&pad);
        Banana_GameUpdate_8010527C(&game, &pad, PTOI(s32, &disp));
        Banana_DispFlip_80101368(&disp);
        srand(VSync(-1));
    } while (!(pad.held[0] & (PAD_SELECT | PAD_START)));

    Banana_GameDestroy_801050A4(&game, 2);
    Banana_DispDestroy_80101060(&disp, 2);
    Banana_PadDestroy_801014C0(&pad, 2);
    StopRCnt(RCntCNT0);
    StopRCnt(RCntCNT1);
    StopRCnt(RCntCNT2);
    StopRCnt(RCntCNT3);
    StopCallback();
    return 0;
}
