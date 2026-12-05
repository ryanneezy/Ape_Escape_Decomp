// card_pocket_menu.c: the PocketStation menu loop and its cursor, 0x8013F660-0x8013FB38,
// CardMenu_PocketRunMenu_8013F660 .. CardMenu_PocketDrawCursor_8013FA28 in address order (3 functions). One of the
// developers' original files, recovered from the link layout: it starts right after the data of the object before
// it (0x8013EF10-0x8013F660, card_pocket.c's): this linker places each object's rodata, data and bss right behind
// its code, as Sony's LIBMCX objects in bns.00E000 show, so data between two runs of code ends an object; its own
// data (0x8013FB38-0x8013FB60) follows and closes it. None of its other function starts is
// 16-aligned, and every object starts 16-aligned here, so nothing inside can begin another object.
// The file name is ours: no string in the overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 with
// gas.
#include "ctx.h"
#include "game.h"
#include "tag24.h"
#include "libgpu.h"
#include "ottag.h"
#include "sound.h"
#include "pad.h"
#include "card.h"
#include "libetc.h"
#include "cardmenu.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_8013FB50_pocketMenuCursor = 2;
RECT D_8013FB40_pocketMenuClearRect = { 0, 0, 384, 512 };
u8 D_8013FB54_pocketMenuEnabled[] = { 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0 };

s32 CardMenu_PocketMenuUpdate_8013F838(void);
s32 CardMenu_PocketDrawCursor_8013FA28(s32 row);

s32 CardMenu_PocketRunMenu_8013F660(void) {
    RECT rect;
    s32 screen;
    s32 temp;
    s32 idx;
    s32 i;
    DrawBuffer *p;

    rect = D_8013FB40_pocketMenuClearRect;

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

    D_8013AF90_fadeLevel = 0x1E;
    D_800EC410_game.bufIdx = 0;
    D_8013AF8E_fadeState = 0;
    D_8013FB50_pocketMenuCursor = 2;

    while (1) {
        Pad_Update_80013254(2);
        Gfx_SwapBuffers_8005DF78();

        if (CardMenu_UpdateFade_8013A64C() < 0) {
            break;
        }

        temp = CardMenu_PocketMenuUpdate_8013F838();
        if (temp != 0) {
            screen = temp;
            // Repeated stores preserve GCC loop-invariant scheduling.
            D_8013AF8E_fadeState = 2;
            D_8013AF8E_fadeState = 2;
            D_8013AF8E_fadeState = 2;
        }

        DrawSync(0);
        VSync(0);
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);

    if (screen < 0) {
        return -1;
    }

    D_8013F2B0_pocketScreen = screen;
    return 0;
}

s32 CardMenu_PocketMenuUpdate_8013F838(void) {
    CardMenu_PocketDrawMenu_8013FE14(D_8013FB50_pocketMenuCursor, (short *)D_8013FB54_pocketMenuEnabled);
    CardMenu_DrawIcon_80139484(0, 0xFE, 0xD8);
    CardMenu_DrawIcon_80139484(1, 0x112, 0xD8);
    setDrawTPage(D_800EC410_game.prim, 0, 1, getTPage(0, 0, 448, 256));
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 t = getaddr24(ot);
        setaddr24m(ot, PTOI(u32, D_800EC410_game.prim)<< 8);
        setaddr24(D_800EC410_game.prim, t);
    }

    D_800EC410_game.prim += sizeof(DR_TPAGE);
    CardMenu_PocketDrawCursor_8013FA28(D_8013FB50_pocketMenuCursor - 2);
    CardMenu_DrawMainWindow_80139A54(4);
    CardMenu_DrawBackground_80139A80();

    if (D_8013AF8E_fadeState != 1) {
        return 0;
    }

    if (D_800E5548_padRepeat == PAD_UP) {
        Sound_PlaySE_800878D0(0);
        D_8013FB50_pocketMenuCursor -= 1;
        if (D_8013FB50_pocketMenuCursor < 2) {
            D_8013FB50_pocketMenuCursor = 4;
        }
    }

    if (D_800E5548_padRepeat == PAD_DOWN) {
        Sound_PlaySE_800878D0(0);
        D_8013FB50_pocketMenuCursor += 1;
        if (D_8013FB50_pocketMenuCursor >= 5) {
            D_8013FB50_pocketMenuCursor = 2;
        }
    }

    if (CardMenu_ConfirmPressed_8013A418() != 0) {
        switch (D_8013FB50_pocketMenuCursor) {
        case 2:
            Sound_PlaySE_800878D0(3);
            return -1;
        case 3:
            Sound_PlaySE_800878D0(3);
            return 1;
        case 4:
            Sound_PlaySE_800878D0(3);
            return 2;
        }
    }

    return 0;
}

// Draws a 32x32 sprite (texture 0xA0,0xA0, clut 0x7DEB) at x 0x4C beside menu row `row` (the caller passes
// D_8013FB50_pocketMenuCursor - 2, so rows 0-2 at y 0x51 + row * 25), bobbing up 0-2 pixels with the frame counter,
// then a draw-mode packet (tpage 0x23A).
s32 CardMenu_PocketDrawCursor_8013FA28(s32 row) {
    SPRT *t;

    t = (SPRT *)D_800EC410_game.prim;
    setlen(t, 4);
    t->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    t->x0 = 0x4C;
    t->y0 = row * 25 + 0x51 - (D_800EC410_game.frame / 4) % 3;
    t->clut = 0x7DEB;
    t->u0 = 0xA0;
    t->v0 = 0xA0;
    t->w = 0x20;
    t->h = 0x20;
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 a = getaddr24(ot);
        setaddr24m(ot, PTOI(u32, t)<< 8);
        setaddr24m(t, a);
    }

    t++;
    setDrawTPage(t, 0, 1, getTPage(0, 1, 640, 256));
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 a = getaddr24(ot);
        setaddr24m(ot, PTOI(u32, t)<< 8);
        setaddr24m(t, a);
    }

    D_800EC410_game.prim = (u8 *)t + sizeof(DR_TPAGE);
    return 0;
}
