// card_pocket.c: the PocketStation screens: the download and transfer flow, 0x8013C810-0x8013EF10,
// CardMenu_RunPocketStation_8013C810 .. CardMenu_PocketDrawDownloadProgress_8013ED44 in address order (32
// functions). One of the developers' original files, recovered from the link layout: it starts right after the data
// of the object before it (0x8013C7D8-0x8013C810, card_now_working.c's): this linker places each object's rodata,
// data and bss right behind its code, as Sony's LIBMCX objects in bns.00E000 show, so data between two runs of code
// ends an object; its object's data (0x8013EF10-0x8013F660) follows and closes it. Every
// object starts 16-aligned here, so only 6 of its function starts could begin an object unseen (16-aligned, no
// padding before them); the rodata order ties 1 of them to the functions before it and the other 5 show nothing
// either way, so it is one file as far as the layout shows. The file name is ours: no string in the overlay names a
// source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its
// functions (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Card_Request_80010000
#include "ctx.h"
#include "game.h"
#include "gadget.h"
#include "card.h"
#include "pad.h"
#include "tag24.h"
#include "libgpu.h"
#include "ottag.h"
#include "sound.h"
#include "libetc.h"
#include "cardmenu.h"

// Declared as unprototyped (no argument conversions) (the definition takes s32 and s32): the shipped code in this
// file needs it.
s32 Card_Request_80010000();

typedef struct {
    u8 pad[0x110];
    s32 counts[7];                      // PocketStation counts (same layout as D_800E1A50_cardFilePocketCounts = card buffer +0x110): [0] lives, [1] slingAmmoGuided, [2] slingAmmoFlash, [3] slingGuidedMax, [4] slingFlashMax, [5] unknown (copied through), [6] monkeys caught
} Unk394C;

typedef struct Unk8013E034 {
    u8 unk00[0x70];
    u8 unk70;
    u8 unk71[0xC];
    u8 unk7D;
} Unk8013E034;

typedef struct UnkStruct8013E1A8 {
    char unk0[0x110];
    s32 lives;                          // PKT count added to Game.lives on item transfer
    s32 slingAmmoGuided;                // PocketStation count moved into Gadgets.slingAmmoGuided
    s32 slingAmmoFlash;                 // PocketStation count moved into Gadgets.slingAmmoFlash
    s32 slingGuidedMax;                 // PocketStation count moved into Game.slingGuidedMax
    s32 slingFlashMax;                  // PocketStation count moved into Game.slingFlashMax; the reset loop zeroes +0x110..+0x120 from here down
    s32 unk124;
    s32 monkeysCaught;                  // total monkeys caught (D_8013F614_counts[0] = Save_TotalMonkeysCaught_80096390(0)), sent to the PocketStation
} UnkStruct8013E1A8;

typedef struct {
    s16 row;                            // transfer row the sprite belongs to (0 monkeys, 1 items); lit when it equals D_8013F2B8_transferRow in state 0x1D
    s16 tpageX;                         // texture page VRAM x (getTPage x)
    s16 tpageY;                         // texture page VRAM y (getTPage y)
    u16 clutX;                          // CLUT VRAM x (getClut x)
    u16 clutY;                          // CLUT VRAM y (getClut y)
    u16 x;                              // screen x
    u16 y;                              // screen y (drawn at +0x10)
    u16 w;                              // sprite width
    u16 h;                              // sprite height
    u8 u;                               // texture u
    u8 pad13;
    u8 v;                               // texture v (CardMenu_PocketAnimateIcons_8013EB4C rewrites it for icons 4, 5, 8 and 9 each time their animation frame advances)
    u8 pad15;
} Ent;

typedef struct {
    u8 taD_8013F5C4[3];
    u8 len;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    u8 u0, v0;
    u16 clut;
    s16 w, h;
} PocketDrawCountsSprt;

typedef struct {
    s16 row;                            // transfer row the sprite belongs to (0 monkeys, 1 items); lit when it equals D_8013F2B8_transferRow in state 0x1D
    s16 tpageX;                         // texture page VRAM x (getTPage x)
    s16 tpageY;                         // texture page VRAM y (getTPage y)
    u16 clutX;                          // CLUT VRAM x (getClut x)
    u16 clutY;                          // CLUT VRAM y (getClut y)
    s16 x;                              // screen x
    u16 y;                              // screen y (drawn at +0x10)
    s16 w;                              // sprite width
    s16 h;                              // sprite height
    u8 u;                               // texture u
    u8 pad13;
    u8 v;                               // texture v (CardMenu_PocketAnimateIcons_8013EB4C rewrites it for icons 4, 5, 8 and 9 each time their animation frame advances)
    u8 pad15;
} Item;

typedef struct {
    u8 u;
    u8 pad1;
    u8 v;
    u8 pad3;
    s16 w;
} Glyph;

typedef struct AnimEntry {
    s16 icon;                           // index into D_8013F2CC_pocketIcons
    u16 vStep;                          // v distance between frames
    u16 frame;                          // current frame, wraps at frameCount
    s16 frameCount;                     // number of frames
    u16 timer;                          // frame timer: +1 per call, back to 0 once it exceeds delay
    s16 delay;                          // the frame advances when timer exceeds it (delay + 1 calls per frame)
    u16 baseV;                          // v of frame 0
} AnimEntry;

typedef struct AnimTarget {
    u8 unk0[0x14];
    s16 v;                              // texture v of the pocket icon record (D_8013F2CC_pocketIcons)
} AnimTarget;

s32 CardMenu_PocketDrawDownloadProgress_8013ED44(void);
extern void McxCardType_80144504(s32);
extern s32 McxSync_8014239C(s32 mode, s32 *cmd, s32 *result);
extern void McxAllInfo_8014467C(s32, s16 *);
extern void McxShowTrans_80143F84(s32, s32, s32);
extern void McxHideTrans_801440B4(s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s16 D_8013F2B4_notPocketStation = 1;
s32 D_8013F2B8_transferRow = 0;
short D_8013F614_counts[12] = { 0 };
RECT D_8013EF10_pocketClearRect = { 0, 0, 384, 512 };
s32 D_8013F2C8_downloadStartTime = 0;
extern s32 D_800E1A50_cardFilePocketCounts[];
extern UnkStruct8013E1A8 *D_800E394C_cardPocketImage;
// D_8013F614_counts[6]; set 0 here by CardMenu_PocketSetState_8013CD3C
extern s16 D_8013F620;
s16 D_8013F62C_countDeltas[12] = { 0 };
s16 D_8013F644_countStart[12] = { 0 };
s32 D_8013F2C4_countAnimFrame = 0;
s32 D_8013F2C0_downloadConfirmed = 0;
s16 D_8013F2BC_pocketFormatDelay = 0;
Ent D_8013F2CC_pocketIcons[] = {
    { 0, 614, 0, 0x250, 248, 30, 34, 33, 24, 178, 0, 0, 0 },
    { 1, 614, 0, 0x250, 248, 30, 124, 33, 24, 178, 0, 0, 0 },
    { 0, 576, 0, 0x240, 248, 78, 30, 112, 32, 0, 0, 0, 0 },
    { 1, 576, 0, 0x240, 248, 172, 120, 112, 32, 0, 0, 40, 0 },
    { 0, 576, 80, 0x260, 248, 218, 38, 64, 16, 0, 0, 80, 0 },
    { 1, 576, 80, 0x260, 248, 90, 128, 64, 16, 0, 0, 144, 0 },
    { 0, 614, 0, 0x250, 248, 0x12E, 34, 24, 24, 152, 0, 0, 0 },
    { 1, 614, 0, 0x250, 248, 0x12E, 124, 24, 24, 152, 0, 0, 0 },
    { 0, 606, 0, 0x270, 248, 60, 70, 32, 32, 120, 0, 0, 0 },
    { 0, 606, 0, 0x270, 248, 220, 70, 32, 32, 120, 0, 0, 0 },
    { 1, 618, 112, 0x270, 249, 40, 158, 17, 16, 176, 0, 120, 0 },
    { 1, 618, 112, 0x270, 249, 200, 158, 17, 16, 176, 0, 120, 0 },
    { 1, 618, 180, 0x250, 249, 40, 176, 20, 24, 176, 0, 86, 0 },
    { 1, 618, 180, 0x250, 249, 200, 176, 20, 24, 176, 0, 86, 0 },
    { 1, 626, 180, 0x260, 249, 40, 194, 20, 24, 208, 0, 86, 0 },
    { 1, 626, 180, 0x260, 249, 200, 194, 20, 24, 208, 0, 86, 0 },
    { 1, 634, 0, 0x250, 250, 106, 178, 16, 16, 232, 0, 0, 0 },
    { 1, 634, 0, 0x250, 250, 0x10A, 178, 16, 16, 232, 0, 0, 0 },
    { 1, 630, 0, 0x240, 250, 106, 196, 16, 16, 216, 0, 0, 0 },
    { 1, 630, 0, 0x240, 250, 0x10A, 196, 16, 16, 216, 0, 0, 0 },
};
Item D_8013F484_countItems[] = {
    { 0, 600, 80, 0x240, 249, 100, 82, 15, 15, 96, 0, 80, 0 },
    { 1, 600, 80, 0x240, 249, 64, 162, 15, 15, 96, 0, 80, 0 },
    { 1, 600, 80, 0x240, 249, 64, 180, 15, 15, 96, 0, 80, 0 },
    { 1, 600, 80, 0x240, 249, 64, 198, 15, 15, 96, 0, 80, 0 },
    { 1, 600, 80, 0x240, 249, 128, 180, 15, 15, 96, 0, 80, 0 },
    { 1, 600, 80, 0x240, 249, 128, 198, 15, 15, 96, 0, 80, 0 },
    { 0, 600, 80, 0x240, 249, 260, 82, 15, 15, 96, 0, 80, 0 },
    { 1, 600, 80, 0x240, 249, 224, 162, 15, 15, 96, 0, 80, 0 },
    { 1, 600, 80, 0x240, 249, 224, 180, 15, 15, 96, 0, 80, 0 },
    { 1, 600, 80, 0x240, 249, 224, 198, 15, 15, 96, 0, 80, 0 },
    { 1, 600, 80, 0x240, 249, 288, 180, 15, 15, 96, 0, 80, 0 },
    { 1, 600, 80, 0x240, 249, 288, 198, 15, 15, 96, 0, 80, 0 },
};
Glyph D_8013F5C4_countGlyphs[] = {
    { 0, 0, 0, 0, 10 }, { 10, 0, 0, 0, 10 }, { 20, 0, 0, 0, 10 }, { 0, 0, 15, 0, 10 }, { 10, 0, 15, 0, 10 },
    { 20, 0, 15, 0, 12 }, { 0, 0, 30, 0, 10 }, { 10, 0, 30, 0, 10 }, { 20, 0, 30, 0, 12 }, { 0, 0, 45, 0, 9 },
    { 9, 0, 45, 0, 10 }, { 19, 0, 45, 0, 14 }, { 0, 0, 60, 0, 10 },
};
AnimEntry D_8013F58C_iconAnims[] = {
    { 8, 32, 1, 2, 0, 10, 0 }, { 9, 32, 0, 2, 0, 10, 0 }, { 4, 16, 2, 4, 0, 6, 80 }, { 5, 16, 0, 4, 0, 6, 144 },
};

static inline void addp(OtTag *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpPocketDrawCounts(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addpPocketDrawButtonIcons(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

int CardMenu_PocketGetStats_8013C908(void);
s32 CardMenu_PocketRunDownload_8013C974(void);
s32 CardMenu_PocketRunTransfer_8013CB50(void);
s32 CardMenu_PocketStartCheck_8013D1BC(void);
s32 CardMenu_PocketDownloadUpdate_8013D218(void);
s32 CardMenu_PocketTransferUpdate_8013D238(void);
s32 CardMenu_PocketUpdate_8013D258(void);
void CardMenu_PocketDownloadThread_8013D6A8(void);
void CardMenu_PocketTransferThread_8013D784(void);
s32 CardMenu_PocketOnDownloadCheck_8013D854(void);
s32 CardMenu_PocketOnTransferCheck_8013D94C(void);
s32 CardMenu_PocketOnPollCard_8013DA20(void);
s32 CardMenu_PocketOnDownloadNoCard_8013DA9C(void);
s32 CardMenu_PocketOnTransferNoCard_8013DB68(void);
s32 CardMenu_PocketOnDownloading_8013DC10(void);
// Called through a cast where the bytes need it: calls that pass no arguments.
s32 CardMenu_PocketOnDownloadConfirm_8013DC98(Unk8013E034 *unused);
s32 CardMenu_PocketOnLoading_8013DE10(void);
s32 CardMenu_PocketOnLoadDone_8013DED4(void);
// Called through a cast where the bytes need it: calls that pass no arguments.
s32 CardMenu_PocketOnFormat_8013DF60(Unk8013E034 *unused);
s32 CardMenu_PocketCheckType_8013E0B8(void);
s32 CardMenu_PocketAppRunning_8013E134(void);
s32 CardMenu_PocketShowTransfer_8013E1A8(s32 reset);
// Called through a cast where the bytes need it: calls that pass 1 argument.
s32 CardMenu_PocketHideTransfer_8013E24C(void);
s32 CardMenu_PocketDrawTransferScreen_8013E2B0(void);
s32 CardMenu_PocketTransferInput_8013E32C(void);
s32 CardMenu_PocketDrawIcons_8013E458(void);
s32 CardMenu_PocketDrawCounts_8013E628(void);
// Called through a cast where the bytes need it: calls that pass 1 argument.
s32 CardMenu_PocketAnimateIcons_8013EB4C(void);
s32 CardMenu_PocketDrawButtonIcons_8013EC08(void);

// ---- PocketStation flow ---------------------------------------------------

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    DR_TPAGE *tpage;
    SPRT *sprt;
} PacketCursor;

s32 CardMenu_RunPocketStation_8013C810(void) {
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    D_8013AF7E_state = 0xE;
    D_8013F2B0_pocketScreen = 0;
    D_8013F2B4_notPocketStation = 1;
    D_8013F2B8_transferRow = 0;
    CardMenu_PocketGetStats_8013C908();

    while (1) {
        switch (D_8013F2B0_pocketScreen) {
        case 0:
            if (CardMenu_PocketRunMenu_8013F660() < 0) {
                // goto done leaves the loop from inside the switch; a return with the tail copied, or an if chain, changes the code; needed for the byte match
                goto done;
            }
            break;
        case 1:
            CardMenu_PocketRunDownload_8013C974();
            break;
        case 2:
            CardMenu_PocketRunTransfer_8013CB50();
            break;
        }
    }
done:
    D_800EC410_game.gameMode = GAME_MODE_CARD_MENU;
    return 0;
}

int CardMenu_PocketGetStats_8013C908(void) {
    D_8013F614_counts[0] = Save_TotalMonkeysCaught_80096390(0);
    D_8013F614_counts[1] = D_800EC410_game.lives;
    D_8013F614_counts[2] = D_800EC410_game.slingFlashMax;
    D_8013F614_counts[3] = D_800EC410_game.slingGuidedMax;
    D_8013F614_counts[4] = D_800F51E0_gadgets.slingAmmoFlash;
    D_8013F614_counts[5] = D_800F51E0_gadgets.slingAmmoGuided;
    return 0;
}

s32 CardMenu_PocketRunDownload_8013C974(void) {
    RECT rect;
    s32 idx;
    s32 i;
    DrawBuffer *p;

    rect = D_8013EF10_pocketClearRect;

    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    // i = 0 / i = 1 and &db[i], not &db[0] / &db[1]: the constant index changes the code; needed for the byte match
    i = 0;
    p = &D_800EC410_game.db[i];
    p->draw.r0 = 0;
    p->draw.g0 = 0;
    p->draw.b0 = 0;
    i = 1;
    p = &D_800EC410_game.db[i];
    p->draw.r0 = 0;
    p->draw.g0 = 0;
    p->draw.b0 = 0;

    D_800EC410_game.bufIdx = 0;
    CardMenu_PocketStartCheck_8013D1BC();
    CardMenu_ThreadStart_80141A40(PTOI(s32, CardMenu_PocketDownloadThread_8013D6A8));
    D_8013AF8E_fadeState = 0;
    D_8013AF90_fadeLevel = 0x1E;

    while (1) {
        Pad_Update_80013254(2);
        Gfx_SwapBuffers_8005DF78();

        if (CardMenu_UpdateFade_8013A64C() < 0) {
            break;
        }

        if (CardMenu_PocketDownloadUpdate_8013D218() != 0) {
            // Repeated stores preserve GCC loop-invariant scheduling.
            D_8013AF8E_fadeState = 2;
            D_8013AF8E_fadeState = 2;
            D_8013AF8E_fadeState = 2;
        }

        CardMenu_ThreadRun_80141B30();
        DrawSync(0);
        VSync(0);
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    CardMenu_ThreadStop_80141AE4();
    Card_Request_80010000(CARD_OP_CLEAR_CALLBACK, 0);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    D_8013F2B0_pocketScreen = 0;
    return 0;
}

s32 CardMenu_PocketRunTransfer_8013CB50(void) {
    RECT rect;
    s32 idx;
    s32 i;
    DrawBuffer *p;

    rect = D_8013EF10_pocketClearRect;

    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    // i = 0 / i = 1 and &db[i], not &db[0] / &db[1]: the constant index changes the code; needed for the byte match
    i = 0;
    p = &D_800EC410_game.db[i];
    p->draw.r0 = 0;
    p->draw.g0 = 0;
    p->draw.b0 = 0;
    i = 1;
    p = &D_800EC410_game.db[i];
    p->draw.r0 = 0;
    p->draw.g0 = 0;
    p->draw.b0 = 0;

    D_800EC410_game.bufIdx = 0;
    CardMenu_PocketStartCheck_8013D1BC();
    CardMenu_ThreadStart_80141A40(PTOI(s32, CardMenu_PocketTransferThread_8013D784));
    D_8013AF90_fadeLevel = 0x1E;
    D_8013AF8E_fadeState = 0;
    D_8013F2B8_transferRow = 0;

    while (1) {
        Pad_Update_80013254(2);
        Gfx_SwapBuffers_8005DF78();

        if (CardMenu_UpdateFade_8013A64C() < 0) {
            break;
        }

        if (CardMenu_PocketTransferUpdate_8013D238() != 0) {
            // Repeated stores preserve GCC loop-invariant scheduling.
            D_8013AF8E_fadeState = 2;
            D_8013AF8E_fadeState = 2;
            D_8013AF8E_fadeState = 2;
        }

        CardMenu_ThreadRun_80141B30();
        DrawSync(0);
        VSync(0);
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    CardMenu_ThreadStop_80141AE4();
    Card_Request_80010000(CARD_OP_CLEAR_CALLBACK, 0);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    Save_PackHeader_80095E24();
    D_8013F2B0_pocketScreen = 0;
    return 0;
}

s32 CardMenu_PocketSetState_8013CD3C(s32 state, s32 keepCounts) {
    s32 i;
    s32 *p;
    s32 *q;
    Unk394C *u;

    D_8013AF7E_state = state;

    switch (state) {
    case CARDMENU_STATE_POCKET_DOWNLOADING:
        D_8013F2C8_downloadStartTime = VSync(-1);
        break;
    case CARDMENU_STATE_POCKET_LOADING:
        q = D_800E1A50_cardFilePocketCounts;
        u = (*(Unk394C **)&D_800E394C_cardPocketImage);
        p = u->counts;

        if (D_8013F2B8_transferRow == 0) {
            D_8013F620 = 0;

            for (i = 0; i < 6; i++) {
                p[i] = q[i];
            }

            p[6] = D_8013F614_counts[0];
            break;
        }

        for (i = 0; i < 12; i++) {
            D_8013F644_countStart[i] = D_8013F614_counts[i];
        }

        if (D_8013F614_counts[1] + D_8013F614_counts[7] > 100) {
            D_8013F62C_countDeltas[1] = 100 - D_8013F614_counts[1];
        } else {
            D_8013F62C_countDeltas[1] = D_8013F614_counts[7];
        }

        D_8013F62C_countDeltas[7] = D_8013F62C_countDeltas[1];

        for (i = 2; i < 4; i++) {
            if (D_8013F614_counts[i] + D_8013F614_counts[i + 6] >= 100) {
                D_8013F62C_countDeltas[i] = 99 - D_8013F614_counts[i];

                if (i != 1) {
                    D_8013F62C_countDeltas[i + 6] = D_8013F644_countStart[i + 6];
                } else {
                    D_8013F62C_countDeltas[7] = D_8013F62C_countDeltas[1];
                }
            } else {
                D_8013F62C_countDeltas[i + 6] = D_8013F62C_countDeltas[i] = D_8013F614_counts[i + 6];
            }
        }

        for (i = 4; i < 6; i++) {
            if (D_8013F614_counts[i] + D_8013F614_counts[i + 6] > D_8013F614_counts[i - 2] + D_8013F62C_countDeltas[i - 2]) {
                D_8013F62C_countDeltas[i] = (D_8013F614_counts[i - 2] + D_8013F62C_countDeltas[i - 2]) - D_8013F614_counts[i];
            } else if (D_8013F614_counts[i] + D_8013F614_counts[i + 6] >= 100) {
                D_8013F62C_countDeltas[i] = 99 - D_8013F614_counts[i];
            } else {
                D_8013F62C_countDeltas[i] = D_8013F614_counts[i + 6];
            }

            D_8013F62C_countDeltas[i + 6] = D_8013F62C_countDeltas[i];
        }

        p[0] = D_8013F644_countStart[7] - D_8013F62C_countDeltas[7];
        p[1] = D_8013F644_countStart[11] - D_8013F62C_countDeltas[11];
        p[2] = D_8013F644_countStart[10] - D_8013F62C_countDeltas[10];
        p[3] = D_8013F644_countStart[9] - D_8013F62C_countDeltas[9];
        p[4] = D_8013F644_countStart[8] - D_8013F62C_countDeltas[8];
        p[5] = q[5];
        p[6] = q[6];
        break;
    case CARDMENU_STATE_POCKET_TRANSFER_SCREEN:
        if (keepCounts == 0) {
            q = D_800E1A50_cardFilePocketCounts;
            D_8013F614_counts[6] = q[6];
            D_8013F614_counts[7] = q[0];
            D_8013F614_counts[8] = q[4];
            D_8013F614_counts[9] = q[3];
            D_8013F614_counts[10] = q[2];
            D_8013F614_counts[11] = q[1];
            D_8013F2B8_transferRow = 0;
        }
        break;
    case CARDMENU_STATE_POCKET_LOAD_DONE:
        D_8013F2C4_countAnimFrame = 0;

        if (D_8013F2B8_transferRow != 0) {
            D_800EC410_game.lives += D_8013F62C_countDeltas[1];
            D_800EC410_game.slingFlashMax += D_8013F62C_countDeltas[2];
            D_800EC410_game.slingGuidedMax += D_8013F62C_countDeltas[3];
            D_800F51E0_gadgets.slingAmmoFlash += D_8013F62C_countDeltas[4];
            D_800F51E0_gadgets.slingAmmoGuided += D_8013F62C_countDeltas[5];
        }

        u = (*(Unk394C **)&D_800E394C_cardPocketImage);
        p = u->counts;

        for (i = 0; i < 7; i++) {
            D_800E1A50_cardFilePocketCounts[i] = p[i];
        }
        break;
    case CARDMENU_STATE_POCKET_FORMAT_PROMPT:
    case CARDMENU_STATE_POCKET_DOWNLOAD_MONKEY_CONFIRM:
    case CARDMENU_STATE_POCKET_UPLOAD_ITEM_CONFIRM:
        D_8013AF82_yesNoCursor = 1;
        break;
    case CARDMENU_STATE_POCKET_OVERWRITE_CONFIRM:
    case CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_NEW:
    case CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_EXISTING:
        D_8013F2C0_downloadConfirmed = 0;
        D_8013AF82_yesNoCursor = 1;
        break;
    case CARDMENU_STATE_POCKET_FORMATTING:
        D_8013F2BC_pocketFormatDelay = 0;
        break;
    case CARDMENU_STATE_POCKET_NO_CARD:
    case CARDMENU_STATE_POCKET_NO_GAME_DATA:
    case CARDMENU_STATE_POCKET_NOT_POCKETSTATION:
    case CARDMENU_STATE_POCKET_DOWNLOAD_DONE:
        D_800E3944_cardOp = CARD_OP_EXIST_PKT;
        break;
    case 14: case CARDMENU_STATE_NAME_ENTRY: case CARDMENU_STATE_NAME_CONFIRM: case CARDMENU_STATE_RENAME_WRITE: case CARDMENU_STATE_POCKET_CHECKING: case CARDMENU_STATE_POCKET_APP_RUNNING: case 22: case CARDMENU_STATE_POCKET_NO_SPACE:
    case 27: case 28: case CARDMENU_STATE_POCKET_LOADING_WRITE: case CARDMENU_STATE_SAVE_PROMPT: case CARDMENU_STATE_BAD_CARD: case CARDMENU_STATE_FORMAT_FAILED: case CARDMENU_STATE_SAVE_FAILED: case CARDMENU_STATE_RENAME_FAILED:
    case CARDMENU_STATE_DELETE_FAILED: case CARDMENU_STATE_POCKET_DOWNLOAD_FAILED: case CARDMENU_STATE_POCKET_UPLOAD_FAILED: case 48: case CARDMENU_STATE_POCKET_NO_CHANGE_MONKEY:
        break;
    }

    return 0;
}

s32 CardMenu_PocketStartCheck_8013D1BC(void) {
    D_8013AF7E_state = CARDMENU_STATE_POCKET_CHECKING;
    (Card_Request_80010000)(CARD_OP_SET_CALLBACK, 0);
    D_800E3940_card.pktData = (void *)PSX_RAM_PTR(0x80158000);
    D_800E3940_card.status = CARD_STATUS_BUSY;
    D_800E3940_card.retries = 0;
    Card_Request_80010000(CARD_OP_ACCEPT_PKT, 0, &D_800E3940_card);
    return 0;
}

s32 CardMenu_PocketDownloadUpdate_8013D218(void) {
    return CardMenu_PocketUpdate_8013D258() != 0;
}

s32 CardMenu_PocketTransferUpdate_8013D238(void) {
    return CardMenu_PocketUpdate_8013D258() != 0;
}

// Per-frame PocketStation state machine; returns 1 to leave the sub-screen.
s32 CardMenu_PocketUpdate_8013D258(void) {
    s32 r;
    s32 i;

    switch (D_8013AF7E_state) {
    case CARDMENU_STATE_POCKET_CHECKING:
    case 28:
        CardMenu_DrawChecking_8013FF2C(0);
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();
        break;
    case 14:
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();
        return 1;
    case CARDMENU_STATE_POCKET_TRANSFER_SCREEN:
        CardMenu_PocketDrawTransferScreen_8013E2B0();

        if (CardMenu_PocketTransferInput_8013E32C()) {
            return 1;
        }
        break;
    case CARDMENU_STATE_POCKET_DOWNLOAD_MONKEY_CONFIRM:
    case CARDMENU_STATE_POCKET_UPLOAD_ITEM_CONFIRM:
        CardMenu_DrawStateMessages_8014019C();
        r = CardMenu_YesNoInput_80139F20();
        CardMenu_DrawDialogBox_80136554(0x60, 0x50, 0xC0, 0x84);
        CardMenu_PocketDrawTransferScreen_8013E2B0();

        if (r == 0) {
            break;
        }

        if (r == 2) {
            CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_TRANSFER_SCREEN, 1);
            break;
        }

        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_LOADING, 0);
        break;
    case CARDMENU_STATE_POCKET_NO_CHANGE_MONKEY:
        CardMenu_DrawStateMessages_8014019C();
        CardMenu_DrawDialogBox_80136554(0x60, 0x50, 0xC0, 0x84);
        CardMenu_PocketDrawTransferScreen_8013E2B0();

        if (!CardMenu_ConfirmPressed_8013A418()) {
            break;
        }

        Sound_PlaySE_800878D0(3);
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_TRANSFER_SCREEN, 1);
        break;
    case CARDMENU_STATE_POCKET_LOAD_DONE:
        if (++D_8013F2C4_countAnimFrame >= 0x5B) {
            CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_TRANSFER_SCREEN, 1);
        } else if (D_8013F2B8_transferRow == 0) {
            D_8013F614_counts[6] = D_8013F614_counts[0] * D_8013F2C4_countAnimFrame / 90;
        } else {
            for (i = 1; i < 6; i++) {
                D_8013F614_counts[i] = D_8013F644_countStart[i] + D_8013F62C_countDeltas[i] * D_8013F2C4_countAnimFrame / 90;
            }

            for (i = 7; i < 12; i++) {
                D_8013F614_counts[i] = D_8013F644_countStart[i] - D_8013F62C_countDeltas[i] * D_8013F2C4_countAnimFrame / 90;
            }
        }
    case CARDMENU_STATE_POCKET_LOADING:
    case CARDMENU_STATE_POCKET_LOADING_WRITE:
        CardMenu_DrawStateMessages_8014019C();
        CardMenu_DrawDialogBox_80136554(0x60, 0x50, 0xC0, 0x84);
        CardMenu_PocketDrawTransferScreen_8013E2B0();
        break;
    case CARDMENU_STATE_POCKET_NO_CARD:
    case CARDMENU_STATE_POCKET_NO_GAME_DATA:
        if (D_800E3944_cardOp != CARD_OP_EXIST_PKT) {
            CardMenu_DrawChecking_8013FF2C(0);
        } else {
            CardMenu_DrawStateMessages_8014019C();
        }

        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (D_800E3944_cardOp != CARD_OP_EXIST_PKT) {
            break;
        }

        if (!CardMenu_ConfirmPressed_8013A418()) {
            break;
        }

        Sound_PlaySE_800878D0(3);
        return 1;
    case CARDMENU_STATE_POCKET_DOWNLOADING:
    case 48:
        CardMenu_DrawStateMessages_8014019C();
        CardMenu_PocketDrawDownloadProgress_8013ED44();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();
        break;
    case CARDMENU_STATE_POCKET_APP_RUNNING:
    case CARDMENU_STATE_POCKET_NO_SPACE:
    case CARDMENU_STATE_POCKET_NOT_POCKETSTATION:
    case CARDMENU_STATE_POCKET_DOWNLOAD_DONE:
    case CARDMENU_STATE_BAD_CARD:
    case CARDMENU_STATE_FORMAT_FAILED:
    case CARDMENU_STATE_POCKET_DOWNLOAD_FAILED:
    case CARDMENU_STATE_POCKET_UPLOAD_FAILED:
        CardMenu_DrawStateMessages_8014019C();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (!CardMenu_ConfirmPressed_8013A418()) {
            break;
        }

        Sound_PlaySE_800878D0(3);
        return 1;
    case CARDMENU_STATE_POCKET_FORMAT_PROMPT:
        CardMenu_DrawStateMessages_8014019C();
        r = CardMenu_YesNoInput_80139F20();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (r == 0) {
            break;
        }

        if (r == 2) {
            return 1;
        }

        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_FORMATTING, 0);
        return 0;
    case CARDMENU_STATE_POCKET_OVERWRITE_CONFIRM:
    case CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_NEW:
    case CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_EXISTING:
        CardMenu_DrawStateMessages_8014019C();
        r = CardMenu_YesNoInput_80139F20();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (r == 0) {
            break;
        }

        if (D_8013F2C0_downloadConfirmed != 0) {
            break;
        }

        if (r == 2) {
            return 1;
        }

        D_8013F2C0_downloadConfirmed = 1;
        break;
    case CARDMENU_STATE_POCKET_FORMATTING:
        CardMenu_DrawStateMessages_8014019C();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();
        return 0;
    }

    return 0;
}

// ---- Threads and callbacks ------------------------------------------------

void CardMenu_PocketDownloadThread_8013D6A8(void) {
    while (1) {
        switch (D_8013AF7E_state) {
        case CARDMENU_STATE_POCKET_CHECKING:
            CardMenu_PocketOnDownloadCheck_8013D854();

            if (D_800E3940_card.op != CARD_OP_CREATE_PKT) {
                Card_Request_80010000(CARD_OP_EXIST_PKT, 0);
            }
            break;
        case 14:
        case CARDMENU_STATE_POCKET_APP_RUNNING:
        case CARDMENU_STATE_POCKET_NO_SPACE:
        case CARDMENU_STATE_POCKET_FORMAT_PROMPT:
        case CARDMENU_STATE_POCKET_NOT_POCKETSTATION:
            CardMenu_PocketOnPollCard_8013DA20();
            Card_Request_80010000(CARD_OP_EXIST_PKT, 0);
            break;
        case CARDMENU_STATE_POCKET_OVERWRITE_CONFIRM:
        case CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_NEW:
        case CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_EXISTING:
        case 48:
            ((void (*)(void))CardMenu_PocketOnDownloadConfirm_8013DC98)();
            Card_Request_80010000(CARD_OP_EXIST_PKT, 0);
            break;
        case CARDMENU_STATE_POCKET_NO_CARD:
            CardMenu_PocketOnDownloadNoCard_8013DA9C();

            if (D_800E3940_card.op != CARD_OP_CREATE_PKT) {
                Card_Request_80010000(CARD_OP_EXIST_PKT, 0);
            }
            break;
        case CARDMENU_STATE_POCKET_DOWNLOADING:
            CardMenu_PocketOnDownloading_8013DC10();
            break;
        case CARDMENU_STATE_POCKET_FORMATTING:
            ((void (*)(void))CardMenu_PocketOnFormat_8013DF60)();
            break;
        }
    }
}

void CardMenu_PocketTransferThread_8013D784(void) {
    while (1) {
        switch (D_8013AF7E_state) {
        case CARDMENU_STATE_POCKET_CHECKING:
            CardMenu_PocketOnTransferCheck_8013D94C();

            if (D_800E3940_card.op != CARD_OP_CREATE_PKT) {
                Card_Request_80010000(CARD_OP_EXIST_PKT, 0);
            }
            break;
        case CARDMENU_STATE_POCKET_LOADING:
            CardMenu_PocketOnLoading_8013DE10();
            break;
        case CARDMENU_STATE_POCKET_LOADING_WRITE:
            CardMenu_PocketOnLoadDone_8013DED4();
            break;
        case CARDMENU_STATE_POCKET_NO_CARD:
            CardMenu_PocketOnTransferNoCard_8013DB68();
            Card_Request_80010000(CARD_OP_EXIST_PKT, 0);
            break;
        case CARDMENU_STATE_POCKET_TRANSFER_SCREEN:
        case CARDMENU_STATE_POCKET_NO_GAME_DATA:
        case CARDMENU_STATE_POCKET_DOWNLOAD_MONKEY_CONFIRM:
        case CARDMENU_STATE_POCKET_LOAD_DONE:
        case CARDMENU_STATE_POCKET_NOT_POCKETSTATION:
        case CARDMENU_STATE_POCKET_UPLOAD_ITEM_CONFIRM:
        case CARDMENU_STATE_POCKET_NO_CHANGE_MONKEY:
            CardMenu_PocketOnPollCard_8013DA20();
            Card_Request_80010000(CARD_OP_EXIST_PKT, 0);
            break;
        }
    }
}

s32 CardMenu_PocketOnDownloadCheck_8013D854(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 3:
        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_NEW,0);
        break;
    case 8:
        if (D_800E3944_cardOp == CARD_OP_ACCEPT_PKT) { Card_Request_80010000(CARD_OP_READ_PKT,0); break; }
        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_EXISTING,0);
        break;
    case 1: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CARD,0); break;
    case 0:
        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_FORMAT_PROMPT,0);
        break;
    case 6:
    case 7: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_BAD_CARD,0); break;
    case 2:
    case 4:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_PocketOnTransferCheck_8013D94C(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 8:
        if (D_800E3944_cardOp == CARD_OP_ACCEPT_PKT) {
            Card_Request_80010000(CARD_OP_READ_PKT,0);
            break;
        }

        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_TRANSFER_SCREEN,0);
        break;
    case 1: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CARD,0); break;
    case 0:
    case 3:
        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_GAME_DATA,0);
        break;
    case 6:
    case 7: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_BAD_CARD,0); break;
    case 2:
    case 4:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_PocketOnPollCard_8013DA20(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 1:
        if (D_8013AF7E_state == CARDMENU_STATE_POCKET_DOWNLOAD_DONE) break;
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CARD,0);
        break;
    case 6:
    case 7: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_BAD_CARD,0); break;
    case 0:
    case 2:
    case 3:
    case 4:
    case 5:
    case 8:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_PocketOnDownloadNoCard_8013DA9C(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 3:
        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_NEW,0);
        break;
    case 8:
        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_EXISTING,0);
        break;
    case 0:
        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_FORMAT_PROMPT,0);
        break;
    case 6:
    case 7: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_BAD_CARD,0); break;
    case 1:
    case 2:
    case 4:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_PocketOnTransferNoCard_8013DB68(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 8:
        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_TRANSFER_SCREEN,0);
        break;
    case 0:
    case 3:
        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_GAME_DATA,0);
        break;
    case 6:
    case 7: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_BAD_CARD,0); break;
    case 1:
    case 2:
    case 4:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_PocketOnDownloading_8013DC10(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 8: ((void (*)(s32))CardMenu_PocketHideTransfer_8013E24C)(0); CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOAD_DONE,0); break;
    case 4: ((void (*)(s32))CardMenu_PocketHideTransfer_8013E24C)(-4); CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_SPACE,0); break;
    case 1: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CARD,0); break;
    case 6:
    case 7: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOAD_FAILED,0); break;
    case 0:
    case 2:
    case 3:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_PocketOnDownloadConfirm_8013DC98(Unk8013E034 *unused) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 8:
        if (D_8013F2C0_downloadConfirmed == 0) break;

        if (D_8013AF7E_state == CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_EXISTING) {
            CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_OVERWRITE_CONFIRM, 0);
            break;
        }

        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) {
            CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION, 0);
            break;
        }

        if (CardMenu_PocketAppRunning_8013E134() != 0) {
            CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_APP_RUNNING, 0);
            break;
        }

        CardMenu_PocketShowTransfer_8013E1A8(1);

        if (D_8013AF7E_state == CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_NEW) {
            CardMenu_PocketSetState_8013CD3C(0x30, 0);
            Card_Request_80010000(CARD_OP_CREATE_PKT, 0);

            if (D_800E3940_card.status == CARD_STATUS_OK) {
                D_800E3940_card.status = CARD_STATUS_BUSY;
            } else if (D_800E3940_card.status == CARD_STATUS_FULL) {
                ((void (*)(s32))CardMenu_PocketHideTransfer_8013E24C)(-4);
                CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_SPACE, 0);
                break;
            } else if (D_800E3940_card.status == CARD_STATUS_NO_CARD) {
                ((void (*)(s32))CardMenu_PocketHideTransfer_8013E24C)(-7);
                CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CARD, 0);
                break;
            } else if ((u16)(D_800E3940_card.status + 2) < 2) {
                ((void (*)(s32))CardMenu_PocketHideTransfer_8013E24C)(-1);
                CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOAD_FAILED, 0);
                break;
            }
        } else {
            Card_Request_80010000(CARD_OP_WRITE_PKT, 0);
        }

        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOADING, 0);
        break;
    case 1:
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CARD, 0);
        break;
    case 6:
    case 7:
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOAD_FAILED, 0);
        break;
    case 0:
    case 2:
    case 3:
    case 4:
    case 5:
    case 9:
        break;
    }

    return 0;
}

s32 CardMenu_PocketOnLoading_8013DE10(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 8:
        CardMenu_PocketCheckType_8013E0B8();

        if (D_8013F2B4_notPocketStation != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION,0); break; }

        if (CardMenu_PocketAppRunning_8013E134() != 0) { CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_APP_RUNNING,0); break; }

        if (D_8013F2B8_transferRow == 0) CardMenu_PocketShowTransfer_8013E1A8(0);
        Card_Request_80010000(CARD_OP_WRITE_PKT_HEAD,0);
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_LOADING_WRITE,0); break;
    case 1: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CARD,0); break;
    case 6:
    case 7: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_UPLOAD_FAILED,0); break;
    case 0:
    case 2:
    case 3:
    case 4:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_PocketOnLoadDone_8013DED4(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 8:
        if (D_8013F2B8_transferRow == 0) ((void (*)(s32))CardMenu_PocketHideTransfer_8013E24C)(0);
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_LOAD_DONE,0); break;
    case 1: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CARD,0); break;
    case 6:
    case 7: CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_UPLOAD_FAILED,0); break;
    case 0:
    case 2:
    case 3:
    case 4:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_PocketOnFormat_8013DF60(Unk8013E034 *unused) {
    D_8013F2BC_pocketFormatDelay = D_8013F2BC_pocketFormatDelay + 1;
    if (D_8013F2BC_pocketFormatDelay < 3) {
        return 0;
    }

    Card_Request_80010000(CARD_OP_FORMAT, 0);

    if ((u16) (D_800E3940_card.status + 2) < 2) {
        CardMenu_SetState_8013784C(CARDMENU_STATE_FORMAT_FAILED, 0);
        return 0;
    }

    if (D_800E3940_card.status != CARD_STATUS_OK) {
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CARD, 0);
        return 0;
    }

    CardMenu_PocketCheckType_8013E0B8();

    if (D_8013F2B4_notPocketStation != 0) {
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NOT_POCKETSTATION, 0);
        return 0;
    }

    if (CardMenu_PocketAppRunning_8013E134() != 0) {
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_APP_RUNNING, 0);
        return 0;
    }

    CardMenu_PocketShowTransfer_8013E1A8(1);
    CardMenu_PocketSetState_8013CD3C(0x30, 0);
    Card_Request_80010000(CARD_OP_CREATE_PKT, 0);

    if (D_800E3940_card.status == CARD_STATUS_OK) {
        D_800E3940_card.status = CARD_STATUS_BUSY;
    } else if (D_800E3940_card.status == CARD_STATUS_FULL) {
        ((void (*)(s32))CardMenu_PocketHideTransfer_8013E24C)(-4);
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_SPACE, 0);
        return 0;
    } else if (D_800E3940_card.status == CARD_STATUS_NO_CARD) {
        ((void (*)(s32))CardMenu_PocketHideTransfer_8013E24C)(-7);
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CARD, 0);
        return 0;
    } else if ((u16) (D_800E3940_card.status + 2) < 2) {
        ((void (*)(s32))CardMenu_PocketHideTransfer_8013E24C)(-1);
        CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOAD_FAILED, 0);
        return 0;
    }

    CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOADING, 0);
    return 0;
}

// ---- Card state -----------------------------------------------------------

s32 CardMenu_PocketCheckType_8013E0B8(void) {
    s32 cmd;
    s32 result;

    MemCardSync(0, &cmd, &result);
    McxCardType_80144504(0);
    McxSync_8014239C(0, &cmd, &result);

    if (result == 0) {
        D_8013F2B4_notPocketStation = 0;
    } else {
        D_8013F2B4_notPocketStation = 1;
    }

    return 0;
}

s32 CardMenu_PocketAppRunning_8013E134(void) {
    s16 status[16];
    s32 cmd;
    s32 result;
    s32 ret;

    if (D_8013F2B4_notPocketStation == 0) {
        MemCardSync(0, &cmd, &result);
        McxAllInfo_8014467C(0, status);
        McxSync_8014239C(0, &cmd, &result);
        ret = status[0];
    } else {
        ret = 0;
    }

    return ret;
}

s32 CardMenu_PocketShowTransfer_8013E1A8(s32 reset) {
    s32 cmd;
    s32 result;
    s32 *p;
    s32 i;

    if (reset != 0) {
        p = &D_800E394C_cardPocketImage->slingFlashMax;
        D_800E394C_cardPocketImage->monkeysCaught = (*(s16 *)&D_8013F614_counts);

        for (i = 4; i >= 0; i--) {
            *p-- = 0;
        }
    }

    if (D_8013F2B4_notPocketStation != 0) {
        return 0;
    }

    MemCardSync(0, &cmd, &result);
    McxShowTrans_80143F84(0, 1, 0x3C);
    McxSync_8014239C(0, &cmd, &result);
    return 0;
}

// Callers pass a value (0, -1, -4, -7); it is not read.
s32 CardMenu_PocketHideTransfer_8013E24C(void) {
    s32 cmd;
    s32 result;

    if (D_8013F2B4_notPocketStation != 0) {
        return 0;
    }

    MemCardSync(0, &cmd, &result);
    McxHideTrans_801440B4(0);
    McxSync_8014239C(0, &cmd, &result);
    return 0;
}

// ---- Drawing --------------------------------------------------------------

s32 CardMenu_PocketDrawTransferScreen_8013E2B0(void) {
    CardMenu_PocketDrawIcons_8013E458();
    CardMenu_PocketDrawCounts_8013E628();

    if (D_8013AF7E_state == CARDMENU_STATE_POCKET_TRANSFER_SCREEN) {
        CardMenu_PocketDrawButtonIcons_8013EC08();
        CardMenu_PocketDrawButtonLabels_8013FED0();
    }

    CardMenu_DrawWindow_80136160(0xC, 0x14, 0x160, 0x5E);
    CardMenu_DrawWindow_80136160(0xC, 0x7E, 0x160, 0x6A);
    CardMenu_DrawBackground_80139A80();
    return 0;
}

s32 CardMenu_PocketTransferInput_8013E32C(void) {
    s16 fade;
    s32 flags;

    fade = D_8013AF8E_fadeState;
    if (fade != 1) {
        return 0;
    }

    if (D_800E5548_padRepeat == PAD_UP) {
        Sound_PlaySE_800878D0(0);
        D_8013F2B8_transferRow -= 1;
        if (D_8013F2B8_transferRow < 0) {
            D_8013F2B8_transferRow = fade;
        }
    }

    if (D_800E5548_padRepeat == PAD_DOWN) {
        Sound_PlaySE_800878D0(0);
        D_8013F2B8_transferRow += 1;
        if (D_8013F2B8_transferRow >= 2) {
            D_8013F2B8_transferRow = 0;
        }
    }

    flags = D_800E53E0_pad.changed & D_800E53E0_pad.held;
    if (flags & PAD_START) {
        Sound_PlaySE_800878D0(1);
        return 1;
    }

    if (flags & PAD_CIRCLE) {
        Sound_PlaySE_800878D0(3);

        if (D_8013F2B8_transferRow == 0) {
            if (D_8013F614_counts[0] > D_8013F614_counts[6]) {
                CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_DOWNLOAD_MONKEY_CONFIRM, 0);
            } else {
                CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_NO_CHANGE_MONKEY, 0);
            }
        } else {
            CardMenu_PocketSetState_8013CD3C(CARDMENU_STATE_POCKET_UPLOAD_ITEM_CONFIRM, 0);
        }
    }

    return 0;
}

s32 CardMenu_PocketDrawIcons_8013E458(void) {
    PacketCursor p;
    s32 i;
    s32 t;

    p.b = (u8 *)D_800EC410_game.prim;

    for (i = 0; i < 20; i++) {
        if (D_8013F2CC_pocketIcons[i].row == D_8013F2B8_transferRow && D_8013AF7E_state == CARDMENU_STATE_POCKET_TRANSFER_SCREEN) {
            setlen(p.b, 4);
            p.sprt->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        } else {
            setlen(p.b, 4);
            p.sprt->code = GPU_CODE_SPRT;
            p.sprt->r0 = 0x30;
            p.sprt->g0 = 0x30;
            p.sprt->b0 = 0x30;
        }

        p.sprt->clut = (D_8013F2CC_pocketIcons[i].clutY << 6) | ((D_8013F2CC_pocketIcons[i].clutX >> 4) & 0x3F);
        p.sprt->x0 = D_8013F2CC_pocketIcons[i].x;
        p.sprt->y0 = D_8013F2CC_pocketIcons[i].y + 0x10;
        p.sprt->w = D_8013F2CC_pocketIcons[i].w;
        t = D_8013F2CC_pocketIcons[i].h;
        p.sprt->h = t;
        p.sprt->u0 = D_8013F2CC_pocketIcons[i].u;
        p.sprt->v0 = D_8013F2CC_pocketIcons[i].v;
        {
            u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
            u32 t = getaddr24(ot);
            setaddr24(ot, PTOI(u32, p.b)<< 8);
            setaddr24(p.b, t);
        }

        p.sprt++;
        setDrawTPage(p.tpage, 0, 1, getTPage(0, 0, D_8013F2CC_pocketIcons[i].tpageX, D_8013F2CC_pocketIcons[i].tpageY));
        {
            u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
            u32 t = getaddr24(ot);
            setaddr24(ot, PTOI(u32, p.b)<< 8);
            setaddr24(p.b, t);
        }

        p.tpage++;
    }

    D_800EC414_gamePrim = p.b;
    ((void (*)(s32))CardMenu_PocketAnimateIcons_8013EB4C)(1);
    return 0;
}

s32 CardMenu_PocketDrawCounts_8013E628(void) {
    s32 d[3];
    PocketDrawCountsSprt *p;
    s32 i, j, n, x;
    s16 v;

    p = (PocketDrawCountsSprt *)D_800EC410_game.prim;

    for (i = 0; i < 12; i++) {
        if (D_8013F484_countItems[i].row == D_8013F2B8_transferRow && D_8013AF7E_state == CARDMENU_STATE_POCKET_TRANSFER_SCREEN) {
            p->len = 4;
            p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        } else {
            p->len = 4;
            p->code = GPU_CODE_SPRT;
            p->r0 = 0x30;
            p->g0 = 0x30;
            p->b0 = 0x30;
        }

        p->clut = (D_8013F484_countItems[i].clutY << 6) | ((D_8013F484_countItems[i].clutX >> 4) & 0x3F);
        p->x0 = D_8013F484_countItems[i].x;

        if (D_8013F484_countItems[i].row == 0) {
            p->y0 = D_8013F484_countItems[i].y + 3;
            p->w = D_8013F5C4_countGlyphs[12].w;
            p->h = 9;
            p->u0 = D_8013F484_countItems[i].u + D_8013F5C4_countGlyphs[12].u;
            p->v0 = D_8013F484_countItems[i].v + D_8013F5C4_countGlyphs[12].v;
        } else {
            p->y0 = D_8013F484_countItems[i].y;
            p->w = D_8013F5C4_countGlyphs[10].w;
            p->h = 0xF;
            p->u0 = D_8013F484_countItems[i].u + D_8013F5C4_countGlyphs[10].u;
            p->v0 = D_8013F484_countItems[i].v + D_8013F5C4_countGlyphs[10].v;
        }

        p->y0 += 0x10;
        addpPocketDrawCounts(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0], p);
        p++;
        v = D_8013F614_counts[i];

        if (i == 1) {
            v--;
        }

        d[0] = (v % 10);
        if (d[0] == 0) {
            d[0] = 10;
        }

        d[0]--;
        d[1] = ((v % 100) / 10);
        if (d[1] == 0) {
            d[1] = 10;
        }

        d[1]--;
        d[2] = (v / 100);
        if (d[2] == 0) {
            d[2] = 10;
        }

        d[2]--;

        if (i == 0 || i == 6) {
            n = 3;
            x = D_8013F484_countItems[i].x + 0x34;
        } else {
            n = 2;
            x = D_8013F484_countItems[i].x + 0x26;
        }

        for (j = 0; j < n; j++) {
            if (D_8013F484_countItems[i].row == D_8013F2B8_transferRow && D_8013AF7E_state == CARDMENU_STATE_POCKET_TRANSFER_SCREEN) {
                p->len = 4;
                p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
            } else {
                p->len = 4;
                p->code = GPU_CODE_SPRT;
                p->r0 = 0x30;
                p->g0 = 0x30;
                p->b0 = 0x30;
            }

            p->clut = (D_8013F484_countItems[i].clutY << 6) | ((D_8013F484_countItems[i].clutX >> 4) & 0x3F);
            p->x0 = x - D_8013F5C4_countGlyphs[d[j]].w;
            p->y0 = D_8013F484_countItems[i].y + 0x10;
            p->w = D_8013F5C4_countGlyphs[d[j]].w;
            p->h = 0xF;
            p->u0 = D_8013F484_countItems[i].u + D_8013F5C4_countGlyphs[d[j]].u;
            p->v0 = D_8013F484_countItems[i].v + D_8013F5C4_countGlyphs[d[j]].v;
            addpPocketDrawCounts(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0], p);
            p++;
            { s32 t = x - 2; x = t - D_8013F5C4_countGlyphs[d[j]].w; }
        }
    }

    p->len = 1;
    ((DR_TPAGE *)p)->code[0] = _get_mode(0, 1, getTPage(0, 0, 576, 0));
    addpPocketDrawCounts(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0], p);
    p = (PocketDrawCountsSprt *)((u8 *)p + sizeof(DR_TPAGE));
    D_800EC410_game.prim = p;
    return 0;
}

// PocketDrawIcons passes 1; it is not read.
s32 CardMenu_PocketAnimateIcons_8013EB4C(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        D_8013F58C_iconAnims[i].timer++;
        if ((s16) D_8013F58C_iconAnims[i].timer > D_8013F58C_iconAnims[i].delay) {
            D_8013F58C_iconAnims[i].timer = 0;
            D_8013F58C_iconAnims[i].frame++;
            if ((s16) D_8013F58C_iconAnims[i].frame >= D_8013F58C_iconAnims[i].frameCount) {
                D_8013F58C_iconAnims[i].frame = 0;
            }

            ((AnimTarget *)&D_8013F2CC_pocketIcons)[D_8013F58C_iconAnims[i].icon].v =
                D_8013F58C_iconAnims[i].baseV + D_8013F58C_iconAnims[i].vStep * D_8013F58C_iconAnims[i].frame;
        }
    }

    return 0;
}

s32 CardMenu_PocketDrawButtonIcons_8013EC08(void) {
    SPRT *t;

    t = (SPRT *)D_800EC410_game.prim;
    setlen(t, 4);
    t->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    t->clut = 0x7C5D;
    t->x0 = 0x64;
    t->y0 = 0xE8;
    t->w = 0x13;
    t->h = 0x11;
    t->u0 = 0;
    t->v0 = 0x98;
    addpPocketDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
    t++;
    setlen(t, 4);
    t->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    t->clut = 0x7C1D;
    t->x0 = 0xDC;
    t->y0 = 0xE8;
    t->w = 0x13;
    t->h = 0x11;
    t->u0 = 0;
    t->v0 = 0x80;
    addpPocketDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
    t++;
    setDrawTPage(t, 0, 1, getTPage(0, 0, 448, 256));
    addpPocketDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
    t = (SPRT *)((u8 *)t + sizeof(DR_TPAGE));
    D_800EC410_game.prim = t;
    return 0;
}

// The download meter of state 21 (and 48): ten 32x32 sprites in a row at y 0xD0 (x 0x2A + 30 * i). Sprite i is lit
// (raw texture, code 0x65) once more than (i + 1) * 150 VSyncs have passed since D_8013F2C8_downloadStartTime while
// the state is 21, and the lit ones switch texture row (v 0 / 0x20) every 20 VSyncs; the others are drawn dimmed
// (code 0x64, colour 0x30). Each sprite is followed by a draw-mode packet (tpage 0x209).
s32 CardMenu_PocketDrawDownloadProgress_8013ED44(void) {
    PacketCursor t;
    s32 now;
    s32 i;
    s32 v;

    t.sprt = (SPRT *)D_800EC410_game.prim;
    now = VSync(-1);

    for (i = 0; i < 10; i++) {
        v = 0;

        if (now - D_8013F2C8_downloadStartTime > (i + 1) * 150 && D_8013AF7E_state == CARDMENU_STATE_POCKET_DOWNLOADING) {
            setlen(t.sprt, 4);
            t.sprt->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
            v = (now % 40 > 20) ? 0x20 : 0;
        } else {
            setlen(t.sprt, 4);
            t.sprt->code = GPU_CODE_SPRT;
            t.sprt->r0 = 0x30;
            t.sprt->g0 = 0x30;
            t.sprt->b0 = 0x30;
        }

        t.sprt->clut = 0x3E27;
        t.sprt->y0 = 0xD0;
        t.sprt->x0 = i * 30 + 0x2A;
        t.sprt->w = 0x20;
        t.sprt->h = 0x20;
        t.sprt->u0 = 0x78;
        t.sprt->v0 = v;
        addpPocketDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t.sprt);
        t.sprt++;
        setDrawTPage(t.tpage, 0, 1, getTPage(0, 0, 576, 0));
        addpPocketDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t.sprt);
        t.sprt = (SPRT *)((u8 *)t.sprt + sizeof(DR_TPAGE));
    }

    D_800EC410_game.prim = t.sprt;
    return 0;
}
