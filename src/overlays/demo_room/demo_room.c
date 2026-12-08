// demo_room.c: the demo-room handler, 0x80136000-0x8013621C, DemoRoom_Main_80136000 alone. One of the developers'
// original files, a one-function file, recovered from the link layout: it opens the overlay, at its load address; it
// runs to the end of the overlay's code, where the data begins. The file name is ours: no
// string in the overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 with gas.
#include "ctx.h"
#include "game.h"
#include "cd.h"
#include "monkey.h"
#include "player.h"
#include "camera.h"
#include "gadget.h"
#include "zako.h"
#include "mem.h"
#include "libetc.h"
#include "pad.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
// File lists for rooms 0x63..0x67 (switch cases 0..4); entry [3] (dest 0x801A0800) is redirected to the
// recorded-input buffer.
LoadEntry D_80136240_room63LoadList[] = {
    { 98, 2, 0x80146000 }, { 0x127, 1, 0x80154000 }, { 0x18D, 0, 0x8013D000 }, { 0x128, 0, 0x801A0800 },
    { 0x129, 0, 0x80154000 }, { 0, -1, 0 },
};
LoadEntry D_80136270_room64LoadList[] = {
    { 108, 2, 0x80146000 }, { 0x12A, 1, 0x80154000 }, { 0x18E, 0, 0x8013D000 }, { 0x12B, 0, 0x801A0800 },
    { 0x12C, 0, 0x80154000 }, { 0, -1, 0 },
};
LoadEntry D_801362A0_room65LoadList[] = {
    { 124, 2, 0x80146000 }, { 0x12D, 1, 0x80154000 }, { 0x190, 0, 0x8013D000 }, { 0x12E, 0, 0x801A0800 },
    { 0x12F, 0, 0x80154000 }, { 0, -1, 0 },
};
LoadEntry D_801362D0_room66LoadList[] = {
    { 133, 2, 0x80146000 }, { 0x130, 1, 0x80154000 }, { 0x191, 0, 0x8013D000 }, { 0x131, 0, 0x801A0800 },
    { 0x132, 0, 0x80154000 }, { 0, -1, 0 },
};
// Ends here: its end entry is the overlay file's last word (file 0, kind -1); the entry's dest word would lie
// past the end of the file.
LoadEntry D_80136300_room67LoadList[] = {
    { 206, 2, 0x80146000 }, { 0x133, 1, 0x80154000 }, { 0x19A, 0, 0x8013D000 }, { 0x134, 0, 0x801A0800 },
    { 0x135, 0, 0x80154000 },
};

// Entry of overlay file 0x1B0, which no mode-table row loads (forced in the running game: room 0x63 gameplay). Plays
// demo room 0x63 + game.cutscene (+0x8162, not demoIdx) with this overlay's own load lists, allocating the
// recorded-input buffer like Game_ResetActors; Room_Enter starts input replay for rooms 0x63-0x67. Returns to
// the title (mode 3).
s32 DemoRoom_Main_80136000(void) {
    LoadEntry *list;
    void *buf;
    s32 i;
    Monkey *m;
    Zako *zako;

    VSync(4);

    switch (D_800EC410_game.cutscene) {
    case 0:
        D_800EC410_game.room = 0x63;
        list = D_80136240_room63LoadList;
        break;
    case 1:
        D_800EC410_game.room = 0x64;
        list = D_80136270_room64LoadList;
        break;
    case 2:
        D_800EC410_game.room = 0x65;
        list = D_801362A0_room65LoadList;
        break;
    case 3:
        D_800EC410_game.room = 0x66;
        list = D_801362D0_room66LoadList;
        break;
    case 4:
        D_800EC410_game.room = 0x67;
        list = D_80136300_room67LoadList;
        break;
    }

    buf = (void *)Mem_GetBufBelowBumpPtrVar_8008C0E0(0x7800);
    list[3].dest = PTOI(s32, buf);
    D_800A8B30_demoInput = buf;
    i = 0;
    m = D_800E55C0_monkeys;

    while (i < 8) {
#ifdef APE_NATIVE
        Mem_ZeroWords_80032728((int *)m, sizeof(Monkey) / 4);
#else
        Mem_ZeroWords_80032728((int *)m, 0x94);
#endif
        i++;
        m++;
    }

#ifdef APE_NATIVE
    Mem_ZeroWords_80032728((int *)&D_800EC2A0_player, sizeof(Player) / 4);
#else
    Mem_ZeroWords_80032728((int *)&D_800EC2A0_player, 0x53);
#endif
    i = 0;
    zako = D_800E6A20_zako;

    while (i < 0x10) {
#ifdef APE_NATIVE
        Mem_ZeroWords_80032728((int *)zako, sizeof(Zako) / 4);
#else
        Mem_ZeroWords_80032728((int *)zako, 0x39);
#endif
        i++;
        zako++;
    }

    Mem_ZeroWords_80032728((int *)&D_800E6990_cameraCtl, 0x1F);
    Mem_ZeroWords_80032728((int *)&D_800E6980_camZoneBox, 4);
    Mem_ZeroWords_80032728((int *)&D_800F51E0_gadgets, 0x2A);
    Load_StartList_80011194(list);

    while (Load_Poll_800116C0() == 0) {
        Cd_Manage_800125B8();
        VSync(2);
    }

    Game_InGame_8005BF90();
    D_800EC410_game.gameMode = GAME_MODE_TITLE;
    return 0;
}
