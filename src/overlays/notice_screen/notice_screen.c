// notice_screen.c: the notice screens of modes 0x1F/0x20, 0x80136000-0x80136CE0, NoticeScreen_MainNotice_80136000
// .. NoticeScreen_DrawGlyphText_80136BF8 in address order (7 functions). One of the developers' original files,
// recovered from the link layout: it opens the overlay, at its load address; it runs to the end of the overlay's
// code, where the data begins. Every object starts 16-aligned here, so only 1 of its
// function starts could begin an object unseen (16-aligned, no padding before it); it shows nothing either way, so
// it is one file as far as the layout shows. The file name is ours: no string in the overlay names a source file.
// One setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_SetDrawTPage
#include "ctx.h"
#include "game.h"
#include "pad.h"
#include "tag24.h"
#include "libgpu.h"
#include "ottag.h"
#include "sound.h"
#include "cd.h"
#include "hud.h"
#include "libetc.h"

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawTPage(DR_TPAGE *p, int dfe, int dtd, int
// tpage)): the shipped code in this file needs it.
extern void SetDrawTPage(u8 *, s32, s32, s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
LoadEntry D_80136CF8_noticeLoadList[] = { { 32, 1, 0x80154000 }, { 0, -1, 0 } };
s16 D_80136CF0_page = 0;
s16 D_80136CF4_fadeLevel = 0;
RECT D_80136CE0_clearRect = { 0, 0, 384, 512 };
s16 D_80136CF2_fadeState = 0;
char D_80136D18_noticeWords[][0x20] = {
    "#0:4", "0", "B=40:", "?44:", "0C", "C7A44", ">C74A", "60364CB", "8=", "C74", "#A08=8=6", "!>><~",
};
LoadEntry D_80136D08_pictureLoadList[] = { { 33, 1, 0x80154000 }, { 0, -1, 0 } };
u8 D_80136E98_glyphWidths[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 12, 13, 15, 10, 10,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 15, 9, 11, 15, 11, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 12, 15, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 10, 12, 13, 15, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 12, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 13, 15, 15, 15, 13, 13, 15, 15, 15, 15, 15, 15,
    13, 15, 15, 15, 15, 15, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 11, 11, 15, 15, 15, 13, 13, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 5, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 12, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 13, 13, 13, 13, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 13, 13, 13, 13, 5,
};

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addp2(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

s32 NoticeScreen_DrawNoticePages_801362B8(void);
s32 NoticeScreen_DrawPicture_8013690C(void);
s32 NoticeScreen_UpdateFade_80136A28(void);
s32 NoticeScreen_DrawFade_80136B00(void);

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    SPRT_16 *sprt16;
} PacketCursor;

s32 NoticeScreen_MainNotice_80136000(void) {
    RECT rect;
    s32 idx;
    s32 i;
    DrawBuffer *p;

    rect = D_80136CE0_clearRect;
    Load_StartList_80011194(D_80136CF8_noticeLoadList);

    while (Load_Poll_800116C0() >= 0) {
        Cd_Manage_800125B8();
        VSync(2);
    }

    DrawSync(0);
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);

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
    D_800EC410_game.debugText |= 2;
    D_80136CF2_fadeState = 0;
    D_80136CF4_fadeLevel = 0x1E;

    while (1) {
        Pad_Update_80013254(2);
        Gfx_SwapBuffers_8005DF78();

        if (NoticeScreen_UpdateFade_80136A28() < 0) {
            if (D_80136CF0_page == 1) {
                break;
            }

            D_80136CF0_page = 1;
            D_80136CF2_fadeState = 0;
            D_80136CF4_fadeLevel = 0x1E;
        }

        if (D_80136CF2_fadeState == 1 && (D_800E53E0_pad.changed & D_800E53E0_pad.held & (PAD_CIRCLE | PAD_CROSS | PAD_START))) {
            Sound_PlaySE_800878D0(2);
            D_80136CF2_fadeState = 2;
            D_80136CF4_fadeLevel = 0;
        }

        NoticeScreen_DrawNoticePages_801362B8();
        DrawSync(0);
        VSync(2);
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    return 0;
}

s32 NoticeScreen_DrawNoticePages_801362B8(void) {
    SPRT *t;
    s32 x;

    t = (SPRT *)D_800EC410_game.prim;

    if (D_80136CF0_page == 0) {
        x = 0x28;
        Text_SetPos_8008DE90(x, 0x46);
        Text_Print_8008DEA8(D_80136D18_noticeWords[0]);
        x += Text_Width_8008DEFC((u8 *)D_80136D18_noticeWords[0]) + 8;
        Text_SetPos_8008DE90(x, 0x46);
        Text_Print_8008DEA8(D_80136D18_noticeWords[1]);
        x += Text_Width_8008DEFC((u8 *)D_80136D18_noticeWords[1]) + 8;
        Text_SetPos_8008DE90(x, 0x46);
        Text_Print_8008DEA8(D_80136D18_noticeWords[2]);
        x += Text_Width_8008DEFC((u8 *)D_80136D18_noticeWords[2]) + 8;
        Text_SetPos_8008DE90(x, 0x46);
        Text_Print_8008DEA8(D_80136D18_noticeWords[3]);
        x = 0x28;
        Text_SetPos_8008DE90(x, 0x5A);
        Text_Print_8008DEA8(D_80136D18_noticeWords[4]);
        x += Text_Width_8008DEFC((u8 *)D_80136D18_noticeWords[4]) + 8;
        Text_SetPos_8008DE90(x, 0x5A);
        Text_Print_8008DEA8(D_80136D18_noticeWords[5]);
        x += Text_Width_8008DEFC((u8 *)D_80136D18_noticeWords[5]) + 8;
        Text_SetPos_8008DE90(x, 0x5A);
        Text_Print_8008DEA8(D_80136D18_noticeWords[6]);
        x += Text_Width_8008DEFC((u8 *)D_80136D18_noticeWords[6]) + 8;
        Text_SetPos_8008DE90(x, 0x5A);
        Text_Print_8008DEA8(D_80136D18_noticeWords[7]);
        x = 0x28;
        Text_SetPos_8008DE90(x, 0x6E);
        Text_Print_8008DEA8(D_80136D18_noticeWords[8]);
        x += Text_Width_8008DEFC((u8 *)D_80136D18_noticeWords[8]) + 8;
        Text_SetPos_8008DE90(x, 0x6E);
        Text_Print_8008DEA8(D_80136D18_noticeWords[9]);
        x += Text_Width_8008DEFC((u8 *)D_80136D18_noticeWords[9]) + 8;
        Text_SetPos_8008DE90(x, 0x6E);
        Text_Print_8008DEA8(D_80136D18_noticeWords[10]);
        x += Text_Width_8008DEFC((u8 *)D_80136D18_noticeWords[10]) + 12;
        Text_SetPos_8008DE90(x, 0x6E);
        Text_Print_8008DEA8(D_80136D18_noticeWords[11]);
        t = (SPRT *)D_800EC410_game.prim;
        *(u32 *)&t->r0 = 0x808080;
        setlen(t, 4);
        t->code = GPU_CODE_SPRT;
        t->x0 = 0xC0;
        t->y0 = 0x80;
        t->w = 0xC0;
        t->h = 0x80;
        t->clut = 0x3FD8;
        t->u0 = 0;
        t->v0 = 0;
        addp2(D_800EC410_game.ot, t);
        t++;
        setDrawTPage(t, 0, 1, getTPage(1, 0, 384, 0));
        addp2(D_800EC410_game.ot, t);
        t = (SPRT *)((u8 *)t + sizeof(DR_TPAGE));
    } else {
        *(u32 *)&t->r0 = 0x808080;
        setlen(t, 4);
        t->code = GPU_CODE_SPRT;
        t->x0 = 0x20;
        t->y0 = 0x10;
        t->w = 0xFF;
        t->h = 0xF0;
        t->clut = 0x3F98;
        t->u0 = 0;
        t->v0 = 0;
        addp(D_800EC410_game.ot, t);
        t++;
        setDrawTPage(t, 0, 1, getTPage(1, 0, 512, 0));
        addp(D_800EC410_game.ot, t);
        t = (SPRT *)((u8 *)t + sizeof(DR_TPAGE));
        *(u32 *)&t->r0 = 0x808080;
        setlen(t, 4);
        t->code = GPU_CODE_SPRT;
        t->x0 = 0x11F;
        t->y0 = 0x10;
        t->w = 0x40;
        t->h = 0xF0;
        t->clut = 0x3F98;
        t->u0 = 0;
        t->v0 = 0;
        addp(D_800EC410_game.ot, t);
        t++;
        setDrawTPage(t, 0, 1, getTPage(1, 0, 640, 0));
        addp(D_800EC410_game.ot, t);
        t = (SPRT *)((u8 *)t + sizeof(DR_TPAGE));
    }

    D_800EC414_gamePrim = (u8 *)t;
    return 0;
}

s32 NoticeScreen_MainPicture_8013668C(void) {
    RECT rect;
    s32 idx;
    s32 i;
    DrawBuffer *p;

    rect = D_80136CE0_clearRect;
    Load_StartList_80011194(D_80136D08_pictureLoadList);

    while (Load_Poll_800116C0() >= 0) {
        Cd_Manage_800125B8();
        VSync(2);
    }

    DrawSync(0);
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);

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
    D_800EC410_game.debugText |= 2;
    D_80136CF2_fadeState = 0;
    D_80136CF4_fadeLevel = 0x1E;

    while (1) {
        Pad_Update_80013254(0);
        Gfx_SwapBuffers_8005DF78();

        if (NoticeScreen_UpdateFade_80136A28() < 0) {
            break;
        }

        if (D_80136CF2_fadeState == 1 && (D_800E53E0_pad.changed & D_800E53E0_pad.held & (PAD_CIRCLE | PAD_CROSS | PAD_START))) {
            Sound_PlaySE_800878D0(2);
            D_80136CF2_fadeState = 2;
            D_80136CF4_fadeLevel = 0;
        }

        NoticeScreen_DrawPicture_8013690C();
        DrawSync(0);
        VSync(2);
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    D_800EC410_game.gameMode = GAME_MODE_TITLE;
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    return 0;
}

s32 NoticeScreen_DrawPicture_8013690C(void) {
    SPRT *t;

    t = (SPRT *)D_800EC410_game.prim;
    *(u32 *)&t->r0 = 0x808080;
    setlen(t, 4);
    t->code = GPU_CODE_SPRT;
    t->x0 = 0;
    t->y0 = 0x10;
    t->w = 0xFF;
    t->h = 0xF0;
    t->clut = 0;
    t->u0 = 0;
    t->v0 = 0;
    addp(D_800EC410_game.ot, t);
    t++;
    setDrawTPage(t, 0, 1, getTPage(2, 0, 384, 0));
    addp(D_800EC410_game.ot, t);
    t = (SPRT *)((u8 *)t + sizeof(DR_TPAGE));
    *(u32 *)&t->r0 = 0x808080;
    setlen(t, 4);
    t->code = GPU_CODE_SPRT;
    t->x0 = 0xFF;
    t->y0 = 0x10;
    t->w = 0xC0;
    t->h = 0xF0;
    t->clut = 0;
    t->u0 = 0;
    t->v0 = 0;
    addp(D_800EC410_game.ot, t);
    t++;
    setDrawTPage(t, 0, 1, getTPage(2, 0, 640, 0));
    addp(D_800EC410_game.ot, t);
    t = (SPRT *)((u8 *)t + sizeof(DR_TPAGE));
    D_800EC410_game.prim = t;
    return 0;
}

s32 NoticeScreen_UpdateFade_80136A28(void) {
    switch (D_80136CF2_fadeState) {
    case 0:
        NoticeScreen_DrawFade_80136B00();
        D_80136CF4_fadeLevel--;
        if (D_80136CF4_fadeLevel < 0) {
            D_80136CF2_fadeState = 1;
            D_80136CF4_fadeLevel = 0;
        }
        break;
    case 1:
        break;
    case 2:
        NoticeScreen_DrawFade_80136B00();
        D_80136CF4_fadeLevel++;
        if (D_80136CF4_fadeLevel >= 0x1F) {
            D_80136CF2_fadeState = 1;
            D_80136CF4_fadeLevel = 0;
            return -1;
        }
        break;
    }

    return 0;
}

s32 NoticeScreen_DrawFade_80136B00(void) {
    u8 *prim = (u8 *)D_800EC410_game.prim;
    s32 c = D_80136CF4_fadeLevel * 255 / 30;

    setlen(prim, 3);
    ((TILE *)prim)->code = (GPU_CODE_TILE | GPU_CODE_SEMI_TRANS);
    ((TILE *)prim)->w = 0x180;
    ((TILE *)prim)->x0 = 0;
    ((TILE *)prim)->y0 = 0;
    ((TILE *)prim)->h = 0x100;
    ((TILE *)prim)->r0 = ((TILE *)prim)->g0 = ((TILE *)prim)->b0 = c;
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 t = getaddr24(ot);
        setaddr24(ot, PTOI(u32, prim)<< 8);
        setaddr24(prim, t);
    }

    prim += sizeof(TILE);
    setDrawTPage(prim, 0, 1, getTPage(0, 2, 0, 0));
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 t = getaddr24(ot);
        setaddr24(ot, PTOI(u32, prim)<< 8);
        setaddr24(prim, t);
    }

    prim += sizeof(DR_TPAGE);
    D_800EC410_game.prim = prim;
    return 0;
}

// Not called anywhere in the overlay.
void NoticeScreen_DrawGlyphText_80136BF8(u8 *str, s32 x, s32 y, s32 clutY) {
    PacketCursor prim;
    u32 *ot = D_800EC410_game.ot;
    SPRT_16 *sprt;
    u8 c;

    prim.b = (u8 *)D_800EC410_game.prim;

    for (c = *str; c != 0; c = *str) {
        sprt = prim.sprt16;
        setlen(sprt, 3);
        sprt->code = (GPU_CODE_SPRT_16 | GPU_CODE_SHADE_TEX);
        sprt->x0 = x;
        sprt->y0 = y;
        sprt->u0 = (c & 0xF) << 4;
        sprt->v0 = c & 0xF0;
        sprt->clut = ((clutY + 0x100) << 6) | 0x1B;
        addPrim24(ot, prim.b);
        prim.sprt16++;
        str++;
        x += D_80136E98_glyphWidths[c];
    }

    SetDrawTPage(prim.b, 0, 1, 0x16);
    addPrim24(ot, prim.b);
    prim.b += sizeof(DR_TPAGE);
    D_800EC410_game.prim = prim.b;
}
