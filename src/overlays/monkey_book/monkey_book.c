// monkey_book.c: the Monkey Book (mode 0x1C), 0x80136000-0x80138E80, MonkeyBook_DrawText_80136000 ..
// MonkeyBook_UploadPortrait_80138D7C in address order (25 functions). One of the developers' original files,
// recovered from the link layout: it opens the overlay, at its load address; it runs to the end of the overlay's
// code, where the data begins. Every object starts 16-aligned here, so only 6 of its
// function starts could begin an object unseen (16-aligned, no padding before them); the rodata order ties 4 of
// them to the functions before it and the other 2 show nothing either way, so it is one file as far as the layout
// shows. The file name is ours: no string in the overlay names a source file. One setting builds the whole file: GCC
// 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions (tools/data/compiler_assignments.json).

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#include "ctx.h"
#include "game.h"
#include "tag24.h"
#include "libgpu.h"
#include "roomgrid.h"
#include "pad.h"
#include "ottag.h"
#include "sound.h"
#include "cd.h"
#include "monkey.h"
#include "mem.h"
#include "roommodel.h"
#include "matrix.h"
#include "libgte.h"
#include "libetc.h"
#include "libc.h"
#include "card.h"
#include "room.h"

typedef struct {
    u8 tag[3];
    u8 len;
    u32 tpage;
    u8 r0;
    u8 g0;
    u8 b0;
    u8 code;
    s16 x0;
    s16 y0;
    u8 u0;
    u8 v0;
    u16 clut;
    s16 w;
    s16 h;
} SprtT;

typedef struct SourceEntry {
    u16 offset;
    u8 type, pad;
} SourceEntry;

typedef struct Archive {
    u8 count;
    char pad[3];
    SourceEntry entries[1];
} Archive;

typedef struct Model {
    char data[32];
} Model;

typedef struct {
    s16 active;
    u16 id;
    void *ptr;
} Slot;

typedef struct {
    u8 count;
    u8 pad[15];
} Stage;

typedef struct {
    u8 roomCount;                       // rooms in the level (level info table at 0x80102400)
    u8 pad[15];
} UnkA;

typedef struct {
    s16 x;
    s16 y;
    u8 text[0x20];
} Label;

typedef struct {
    s16 active;
    s16 id;
    void *ptr;
} DrawMonkeyGridSlot;

typedef struct {
    u8 pad0[0x1C];
    u16 radarStats;                     // level*1000 + speed*100 + attack*10 + alert
    u8 pad1E[0x5E - 0x1E];
    u8 radarName[0xC];                  // MonParams.radarName: drawn centred at y 0x50
    u8 radarText[0x10];                 // MonParams.radarText: drawn centred at y 0xD8
} DrawMonkeyStatsObj;

typedef struct {
    s16 active;
    u16 id;
    DrawMonkeyStatsObj *ptr;
} DrawMonkeyStatsSlot;

typedef struct {
    unsigned char field0;
    unsigned char count;
    unsigned char pad2[14];
} Entry;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 D_80139230_glyphWidths[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 13, 11, 13, 12, 11, 10, 13, 11, 7, 10, 13, 10, 13, 13, 14, 12,
    13, 12, 12, 11, 11, 12, 15, 12, 12, 10, 0, 0, 0, 0, 0, 0, 11, 11, 10, 11, 11, 7, 11, 10, 6, 6, 10, 6, 14, 10,
    11, 11, 11, 8, 10, 8, 10, 11, 13, 11, 11, 10, 0, 0, 0, 0, 0, 0, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 13, 11, 6, 14, 13, 12, 12, 10, 11, 0, 15, 15, 15, 15, 15, 15, 13, 10, 8, 9, 9, 9, 9, 0, 0, 0,
    15, 15, 15, 15, 15, 15, 14, 10, 7, 9, 9, 9, 12, 13, 15, 0, 15, 15, 15, 15, 15, 15, 10, 10, 7, 9, 11, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 8, 10, 15, 9, 9, 11, 13, 11, 15, 15, 15, 15, 15, 15, 15, 15, 9, 15, 15, 7,
    15, 11, 15, 15, 15, 15, 15, 7, 15, 15, 15, 15, 9, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    9, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 12, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 12, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 7,
};
LoadEntry D_801391C8_loadList[] = { { 82, 1, 0x80158000 }, { 83, 1, 0x80158000 }, { 0, -1, 0 } };
s16 D_801391BA_stageIdx = 0;
RECT D_80138EBC_clearRect = { 0, 0, 384, 512 };
s16 D_801391B6_fadeState = 0;
s16 D_801391AA_showTotal = 0;
s16 D_801391AC_totalMonkeys = 0;
s16 D_801391AE_caughtMonkeys = 0;
s16 D_801391B0_cursor = 0;
s16 D_801391B2_nextMonkey = 0;
s16 D_801391B8_fadeLevel = 0;
s16 D_801391BC_furthestStage = 0;
s16 D_801391BE_stageSlide = 0;
s32 D_801391C0_spinAngle = 0;
s32 D_801391C4_spinSpeed = 0;
u8 D_80139200_stageOrder[] = { 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 15, 16, 17, 20, 21, 22, 24, 25 };
u8 D_80139214_selToStage[] = {
    1, 2, 3, 4, 5, 6, 7, 7, 7, 8, 9, 10, 11, 12, 13, 14, 14, 14, 15, 16, 17, 20, 21, 22, 24, 24, 24, 0,
};
// [level] = 1 when Save_StageStatus >= 2 (levels 1-24; see Stage_UpdateClearStatus_80097CDC for when 2 is set)
u8 D_80139340_stageAllCaught[25];
extern u8 D_80139468_caughtDigits[];
extern u8 D_80139470_totalDigits[];
extern u8 *D_80139478_monkeyData;
Model *D_8013947C_models;
s16 D_801391B4_monkeyCount = 0;
Slot D_80139368_monkeyList[32];
u8 D_801391E0_digitGlyphs[] = { 106, 107, 108, 109, 110, 111, 122, 123, 124, 125, 0, 0 };
short D_801391A8_page = 1;
u8 D_801391EC_stageEra[] = { 0, 0, 0, 1, 1, 1, 3, 3, 3, 4, 4, 4, 6, 6, 6, 7, 7, 7, 8, 0 };
s8 D_80139180_stageNameIndex[] = {
    -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, -1, -1, 17, 18, 19, 19, 20, 20, 20, 20, 20, 20,
    21, -1, -1, -1, -1, -1, -1, -1, -1, 0,
};
u8 D_80139108_eraNames[] = {
    31, 65, 52, 55, 56, 66, 67, 62, 65, 56, 50, 255, 20, 65, 48, 0, 18, 52, 61, 62, 73, 62, 56, 50, 255, 20, 65,
    48, 0, 19, 56, 60, 52, 61, 66, 56, 62, 61, 0, 31, 65, 56, 60, 56, 67, 56, 69, 52, 255, 16, 54, 52, 0, 24, 50,
    52, 255, 48, 54, 52, 0, 19, 56, 60, 52, 61, 66, 56, 62, 61, 0, 33, 52, 50, 52, 61, 67, 255, 31, 48, 66, 67, 0,
    31, 65, 52, 66, 52, 61, 67, 139, 19, 48, 72, 0, 31, 65, 52, 66, 52, 61, 67, 139, 19, 48, 72, 255, 108, 0, 19,
    56, 60, 52, 61, 66, 56, 62, 61, 0, 0,
};
u8 D_80138FC8_stageNames[] = {
    16, 61, 50, 56, 52, 61, 67, 255, 31, 59, 48, 56, 61, 0, 33, 48, 56, 61, 56, 61, 54, 255, 27, 48, 58, 52, 0, 19,
    56, 61, 62, 66, 48, 68, 65, 255, 37, 48, 59, 59, 52, 72, 0, 25, 68, 61, 54, 59, 52, 255, 33, 56, 69, 52, 65, 0,
    19, 48, 65, 58, 255, 33, 68, 56, 61, 66, 0, 18, 65, 72, 63, 67, 56, 50, 255, 33, 52, 59, 56, 50, 66, 0, 17, 68,
    73, 73, 255, 16, 67, 67, 48, 50, 58, 255, 31, 48, 65, 67, 255, 107, 0, 31, 65, 56, 60, 56, 67, 56, 69, 52, 255,
    17, 52, 48, 50, 55, 0, 31, 65, 56, 60, 56, 67, 56, 69, 52, 255, 30, 50, 52, 48, 61, 0, 19, 52, 71, 67, 52, 65,
    187, 66, 255, 24, 66, 59, 48, 61, 51, 0, 21, 65, 62, 73, 52, 61, 255, 62, 50, 52, 48, 61, 0, 24, 50, 56, 50,
    59, 52, 255, 18, 48, 69, 52, 0, 28, 62, 61, 58, 52, 72, 255, 23, 62, 67, 255, 34, 63, 65, 56, 61, 54, 66, 0,
    17, 68, 73, 73, 255, 16, 67, 67, 48, 50, 58, 255, 31, 48, 65, 67, 255, 108, 0, 35, 65, 48, 61, 64, 68, 56, 59,
    255, 35, 52, 60, 63, 59, 52, 0, 35, 55, 52, 255, 22, 65, 52, 48, 67, 255, 38, 48, 59, 59, 0, 35, 65, 56, 50,
    58, 255, 18, 48, 66, 67, 59, 52, 0, 36, 65, 49, 48, 61, 255, 18, 56, 67, 72, 0, 34, 63, 52, 50, 67, 52, 65,
    187, 66, 255, 21, 48, 50, 67, 62, 65, 72, 0, 35, 37, 255, 35, 62, 70, 52, 65, 0, 34, 63, 52, 50, 67, 52, 65,
    255, 27, 48, 61, 51, 0, 21, 56, 61, 48, 59, 255, 22, 52, 67, 0, 0, 0, 0,
};
extern Label D_80138F80_listLabels[];
extern Label D_80138EF0_statLabels[];
s32 D_80139330_statGlow = 0;
s32 D_80139334_statGlowDir = 1;
char D_80138EDC_strTimPmode[] = "Tim Pmode  %d\n";

static inline void addpDrawText(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addpDrawButtonIcons(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

s32 MonkeyBook_TextWidth_80136120(u8 *str);
s32 MonkeyBook_Init_80136CC4(void);
s32 MonkeyBook_BuildMonkeyList_80136FF0(void);
s32 MonkeyBook_FormatNumber3_8013734C(s16 num, u8 *buf);
int MonkeyBook_Update_80137470(void);
s32 MonkeyBook_ListPage_801374DC(void);
s32 MonkeyBook_DetailPage_801378C4(void);
s32 MonkeyBook_DrawButtonIcons_80137C04(void);
s32 MonkeyBook_DrawClearMarks_80137D40(void);
s32 MonkeyBook_DrawMonkeyGrid_80137EF8(void);
s32 MonkeyBook_DrawMonkeyStats_80138428(void);
s32 MonkeyBook_DrawPortrait_801388A4(void);
s32 MonkeyBook_DrawSpinningModel_80138978(void);
int MonkeyBook_TotalMonkeys_80138ABC(void);
s32 MonkeyBook_UpdateFade_80138AEC(void);
s32 MonkeyBook_DrawFade_80138C44(void);
s32 MonkeyBook_UploadPortrait_80138D7C(void);

// ---- Text, panels and the camera ------------------------------------------

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    DR_TPAGE *tpage;
    SPRT *sprt;
    SprtT *sprtT;
    TILE *tile;
} PacketCursor;

void MonkeyBook_DrawText_80136000(u8 *str, s32 x, s32 y, s32 clutY) {
    PacketCursor prim;
    u32 *ot = D_800EC410_game.ot;
    SprtT *sprt;
    u8 c;

    prim.b = (u8 *)D_800EC410_game.prim;

    if (x < 0) {
        x = 0xC0 - MonkeyBook_TextWidth_80136120(str) / 2;
    }

    for (c = *str; c != 0; c = *str) {
        sprt = prim.sprtT;
        setlen(sprt, 5);
        sprt->tpage = _get_mode(0, 1, getTPage(0, 1, 384, 0));
        sprt->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
        sprt->x0 = x;
        sprt->y0 = y;
        sprt->u0 = (c & 0xF) << 4;
        sprt->v0 = c & 0xF0;
        sprt->clut = ((clutY + 0xF8) << 6) | 0x1C;
        sprt->w = 0x10;
        sprt->h = 0x10;
        addpDrawText(ot, prim.b);
        prim.sprtT++;
        str++;
        x += D_80139230_glyphWidths[c];
    }

    D_800EC410_game.prim = prim.b;
}

s32 MonkeyBook_TextWidth_80136120(u8 *str) {
    s32 sum;

    sum = 0;

    if (*str != 0) {
        do {
            sum += D_80139230_glyphWidths[*str];
            str++;
        } while (*str != 0);
    }

    return sum;
}

// Six Gouraud pieces: the top row and the middle row (y + 8 .. y + h - 8); no bottom edge is drawn.
s32 MonkeyBook_DrawBluePanel_80136160(s32 x, s32 y, s32 w, s32 h) {
    POLY_GT4 *p;
    u32 *ot;
    s32 i;
    s32 wm, hm;

    p = (POLY_GT4 *)D_800EC410_game.prim;
    ot = D_800EC410_game.ot;
    wm = w - 8;
    hm = h - 8;

    for (i = 0; i < 6; i++) {
        setlen(p, 0xC);
        p->code = (GPU_CODE_POLY_GT4 | GPU_CODE_SEMI_TRANS);

        if (i < 3) {
            p->r0 = 0; p->g0 = 0; p->b0 = 0xC8;
            p->r1 = 0; p->g1 = 0; p->b1 = 0xC8;
            p->r2 = 0; p->g2 = 0; p->b2 = 0xC8 - 0x640 / (h + 8);
            p->r3 = 0; p->g3 = 0; p->b3 = 0xC8 - 0x640 / (h + 8);
        } else {
            p->r0 = 0; p->g0 = 0; p->b0 = 0xC8 - 0xC8 / (h + 8);
            p->r1 = 0; p->g1 = 0; p->b1 = 0xC8 - 0xC8 / (h + 8);
            p->r2 = 0; p->g2 = 0; p->b2 = 0xC8 - (h - 16) * 0xC8 / (h + 8);
            p->r3 = 0; p->g3 = 0; p->b3 = 0xC8 - (h - 16) * 0xC8 / (h + 8);
        }

        switch (i) {
        case 0:
            p->x0 = x; p->y0 = y; p->x1 = x + 8; p->y1 = y;
            p->x2 = x; p->y2 = y + 8; p->x3 = x + 8; p->y3 = y + 8;
            p->u0 = 0x80; p->v0 = 0xA0; p->u1 = 0x88; p->v1 = 0xA0;
            p->u2 = 0x80; p->v2 = 0xA8; p->u3 = 0x88; p->v3 = 0xA8;
            break;
        case 1:
            p->x0 = x + w - 8; p->y0 = y; p->x1 = x + w; p->y1 = y;
            p->x2 = x + w - 8; p->y2 = y + 8; p->x3 = x + w; p->y3 = y + 8;
            p->u0 = 0x90; p->v0 = 0xA0; p->u1 = 0x98; p->v1 = 0xA0;
            p->u2 = 0x90; p->v2 = 0xA8; p->u3 = 0x98; p->v3 = 0xA8;
            break;
        case 2:
            p->x0 = x + 8; p->y0 = y; p->x1 = x + wm; p->y1 = y;
            p->x2 = x + 8; p->y2 = y + 8; p->x3 = x + wm; p->y3 = y + 8;
            p->u0 = 0x88; p->v0 = 0xA0; p->u1 = 0x90; p->v1 = 0xA0;
            p->u2 = 0x88; p->v2 = 0xA8; p->u3 = 0x90; p->v3 = 0xA8;
            break;
        case 3:
            p->x0 = x; p->y0 = y + 8; p->x1 = x + 8; p->y1 = y + 8;
            p->x2 = x; p->y2 = y + hm; p->x3 = x + 8; p->y3 = y + hm;
            p->u0 = 0x80; p->v0 = 0xA8; p->u1 = 0x88; p->v1 = 0xA8;
            p->u2 = 0x80; p->v2 = 0xB0; p->u3 = 0x88; p->v3 = 0xB0;
            break;
        case 4:
            p->x0 = x + w - 8; p->y0 = y + 8; p->x1 = x + w; p->y1 = y + 8;
            p->x2 = x + w - 8; p->y2 = y + hm; p->x3 = x + w; p->y3 = y + hm;
            p->u0 = 0x90; p->v0 = 0xA8; p->u1 = 0x98; p->v1 = 0xA8;
            p->u2 = 0x90; p->v2 = 0xB0; p->u3 = 0x98; p->v3 = 0xB0;
            break;
        case 5:
            p->x0 = x + 8; p->y0 = y + 8; p->x1 = x + wm; p->y1 = y + 8;
            p->x2 = x + 8; p->y2 = y + hm; p->x3 = x + wm; p->y3 = y + hm;
            p->u0 = 0x88; p->v0 = 0xA8; p->u1 = 0x90; p->v1 = 0xA8;
            p->u2 = 0x88; p->v2 = 0xB0; p->u3 = 0x90; p->v3 = 0xB0;
            break;
        }

        p->clut = 0x77AB;
        p->tpage = 0x3A;
        addp(ot, p);
        p++;
    }

    (*(POLY_GT4 **)&D_800EC414_gamePrim) = p;
    return 0;
}

// Not called anywhere in the overlay: a nine-piece variant of MonkeyBook_DrawBluePanel.
s32 MonkeyBook_DrawPanel_80136554(s32 x, s32 y, s32 w, s32 h) {
    POLY_FT4 *p;
    u32 *ot;
    s32 i;
    s32 wm = w - 8;
    s32 hm = h - 8;

    p = (POLY_FT4 *)D_800EC410_game.prim;
    ot = D_800EC410_game.ot;

    for (i = 0; i < 9; i++) {
        setlen(p, 9);
        p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SEMI_TRANS);
        p->r0 = 0x40;
        p->g0 = 0x40;
        p->b0 = 0x40;

        switch (i) {
        case 0:
            p->x0 = x; p->y0 = y; p->x1 = x + 8; p->y1 = y;
            p->x2 = x; p->y2 = y + 8; p->x3 = x + 8; p->y3 = y + 8;
            p->u0 = 0x80; p->v0 = 0xA0; p->u1 = 0x88; p->v1 = 0xA0;
            p->u2 = 0x80; p->v2 = 0xA8; p->u3 = 0x88; p->v3 = 0xA8;
            break;
        case 1:
            p->x0 = x + 8; p->y0 = y; p->x1 = x + wm; p->y1 = y;
            p->x2 = x + 8; p->y2 = y + 8; p->x3 = x + wm; p->y3 = y + 8;
            p->u0 = 0x88; p->v0 = 0xA0; p->u1 = 0x90; p->v1 = 0xA0;
            p->u2 = 0x88; p->v2 = 0xA8; p->u3 = 0x90; p->v3 = 0xA8;
            break;
        case 2:
            p->x0 = x + w - 8; p->y0 = y; p->x1 = x + w; p->y1 = y;
            p->x2 = x + w - 8; p->y2 = y + 8; p->x3 = x + w; p->y3 = y + 8;
            p->u0 = 0x90; p->v0 = 0xA0; p->u1 = 0x98; p->v1 = 0xA0;
            p->u2 = 0x90; p->v2 = 0xA8; p->u3 = 0x98; p->v3 = 0xA8;
            break;
        case 3:
            p->x0 = x; p->y0 = y + 8; p->x1 = x + 8; p->y1 = y + 8;
            p->x2 = x; p->y2 = y + hm; p->x3 = x + 8; p->y3 = y + hm;
            p->u0 = 0x80; p->v0 = 0xA8; p->u1 = 0x88; p->v1 = 0xA8;
            p->u2 = 0x80; p->v2 = 0xB0; p->u3 = 0x88; p->v3 = 0xB0;
            break;
        case 4:
            p->x0 = x + 8; p->y0 = y + 8; p->x1 = x + wm; p->y1 = y + 8;
            p->x2 = x + 8; p->y2 = y + hm; p->x3 = x + wm; p->y3 = y + hm;
            p->u0 = 0x88; p->v0 = 0xA8; p->u1 = 0x90; p->v1 = 0xA8;
            p->u2 = 0x88; p->v2 = 0xB0; p->u3 = 0x90; p->v3 = 0xB0;
            break;
        case 5:
            p->x0 = x + w - 8; p->y0 = y + 8; p->x1 = x + w; p->y1 = y + 8;
            p->x2 = x + w - 8; p->y2 = y + hm; p->x3 = x + w; p->y3 = y + hm;
            p->u0 = 0x90; p->v0 = 0xA8; p->u1 = 0x98; p->v1 = 0xA8;
            p->u2 = 0x90; p->v2 = 0xB0; p->u3 = 0x98; p->v3 = 0xB0;
            break;
        case 6:
            p->x0 = x; p->y0 = y + h - 8; p->x1 = x + 8; p->y1 = y + h - 8;
            p->x2 = x; p->y2 = y + h; p->x3 = x + 8; p->y3 = y + h;
            p->u0 = 0x80; p->v0 = 0xB0; p->u1 = 0x88; p->v1 = 0xB0;
            p->u2 = 0x80; p->v2 = 0xB8; p->u3 = 0x88; p->v3 = 0xB8;
            break;
        case 7:
            p->x0 = x + 8; p->y0 = y + h - 8; p->x1 = x + wm; p->y1 = y + h - 8;
            p->x2 = x + 8; p->y2 = y + h; p->x3 = x + wm; p->y3 = y + h;
            p->u0 = 0x88; p->v0 = 0xB0; p->u1 = 0x90; p->v1 = 0xB0;
            p->u2 = 0x88; p->v2 = 0xB8; p->u3 = 0x90; p->v3 = 0xB8;
            break;
        case 8:
            p->x0 = x + w - 8; p->y0 = y + h - 8; p->x1 = x + w; p->y1 = y + h - 8;
            p->x2 = x + w - 8; p->y2 = y + h; p->x3 = x + w; p->y3 = y + h;
            p->u0 = 0x90; p->v0 = 0xB0; p->u1 = 0x98; p->v1 = 0xB0;
            p->u2 = 0x90; p->v2 = 0xB8; p->u3 = 0x98; p->v3 = 0xB8;
            break;
        }

        p->clut = 0x77AB;
        p->tpage = 0x5A;
        addp(ot, p);
        p++;
    }

    (*(POLY_FT4 **)&D_800EC414_gamePrim) = p;
    return 0;
}

void MonkeyBook_LookAt_801368E8(SVECTOR *a, SVECTOR *b)
{
    VECTOR d;
    VECTOR n;
    int cy;
    int sy;
    int ny;
    int r;

    D_800E7980_viewMatrix.t[0] = -a->vx;
    D_800E7980_viewMatrix.t[1] = -a->vy;
    D_800E7980_viewMatrix.t[2] = -a->vz;

    d.vx = b->vx - a->vx;
    d.vy = 0;
    d.vz = b->vz - a->vz;
    if (d.vx == 0 && d.vz == 0) {
        d.vz = 0x1000;
    }

    VectorNormal(&d, &n);
    cy = n.vz;
    sy = -n.vx;
    d.vy = b->vy - a->vy;
    VectorNormal(&d, &n);
    ny = n.vy;
    r = SquareRoot0(n.vz * n.vz + n.vx * n.vx);
    D_800E7980_viewMatrix.m[0][0] = cy;
    D_800E7980_viewMatrix.m[0][1] = 0;
    D_800E7980_viewMatrix.m[0][2] = sy;
    D_800E7980_viewMatrix.m[1][0] = (sy * ny) >> 12;
    D_800E7980_viewMatrix.m[1][1] = r;
    D_800E7980_viewMatrix.m[1][2] = (-(ny * cy)) >> 12;
    D_800E7980_viewMatrix.m[2][0] = (-(r * sy)) >> 12;
    D_800E7980_viewMatrix.m[2][1] = ny;
    D_800E7980_viewMatrix.m[2][2] = (r * cy) >> 12;
    ApplyMatrixLV(&D_800E7980_viewMatrix, (VECTOR *)D_800E7980_viewMatrix.t, (VECTOR *)D_800E7980_viewMatrix.t);
    CompMatrix(&D_800AF180_aspectMatrix, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
}

u8 *MonkeyBook_NthString_80136A88(u8 *p, s32 n) {
    s32 i;

    i = 0;

    if (n > 0) {
        do {
            if (*p == 0) {
                i++;
            }

            p++;
        } while (i < n);
    }

    return p;
}

// ---- Main loop ------------------------------------------------------------

s32 MonkeyBook_Main_80136AB8(void) {
    RECT rect;
    s32 idx;
    s32 i;
    DrawBuffer *buf;

    rect = D_80138EBC_clearRect;
    Load_StartList_80011194(D_801391C8_loadList);

    while (Load_Poll_800116C0() >= 0) {
        Cd_Manage_800125B8();
    }

    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);

    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    // i = 0 / i = 1 and &db[i], not &db[0] / &db[1]: the constant index changes the code; needed for the byte match
    i = 0;
    buf = &D_800EC410_game.db[i];
    buf->draw.r0 = 0;
    buf->draw.g0 = 0;
    buf->draw.b0 = 0;
    i = 1;
    buf = &D_800EC410_game.db[i];
    buf->draw.r0 = 0;
    buf->draw.g0 = 0;
    buf->draw.b0 = 0;

    D_800EC410_game.bufIdx = 0;
    MonkeyBook_Init_80136CC4();

    while (1) {
        Pad_Update_80013254(2);
        Gfx_SwapBuffers_8005DF78();

        if (MonkeyBook_UpdateFade_80138AEC() < 0) {
            break;
        }

        if (MonkeyBook_Update_80137470() < 0) {
            // Repeated stores preserve GCC loop-invariant scheduling.
            D_801391B6_fadeState = 2;
            D_801391B6_fadeState = 2;
            D_801391B6_fadeState = 2;
        }

        DrawSync(0);
        VSync(0);
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    D_800EC410_game.monkeyBookStageIdx = D_801391BA_stageIdx;
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    D_800EC410_game.gameMode = GAME_MODE_CARD_MENU;
    return 0;
}

s32 MonkeyBook_Init_80136CC4(void) {
    Archive *archive;
    s32 i;
    s16 count;

    archive = (Archive *)PSX_RAM_PTR(0x80154000);
    D_801391AA_showTotal = 0;

    if (Save_StageStatus_80096660(STAGE_SPECTER_LAND_A) > 0) {
        D_801391AA_showTotal = 1;
    }

    D_801391AC_totalMonkeys = MonkeyBook_TotalMonkeys_80138ABC();
    D_801391AE_caughtMonkeys = Save_TotalMonkeysCaught_80096390(0);
    MonkeyBook_FormatNumber3_8013734C(D_801391AE_caughtMonkeys, D_80139468_caughtDigits);

    if (D_801391AA_showTotal != 0) {
        MonkeyBook_FormatNumber3_8013734C(D_801391AC_totalMonkeys, D_80139470_totalDigits);
    } else {
        D_80139470_totalDigits[0] = 0x7F;
        D_80139470_totalDigits[1] = 0x7F;
        D_80139470_totalDigits[2] = 0;
    }

    D_801391BC_furthestStage = 1;

    for (i = 1; i < 25; i++) {
        D_80139340_stageAllCaught[i] = 0;

        if (Save_StageStatus_80096660(i) >= 2) {
            D_80139340_stageAllCaught[i] = 1;
        }

        if (Save_StageStatus_80096660(i) > 0) {
            D_801391BC_furthestStage = i;
        }
    }

    D_801391B0_cursor = 0;
    D_801391B2_nextMonkey = 0;
    D_801391BE_stageSlide = 0;
    D_801391BA_stageIdx = 0;

    for (i = 0; D_80139200_stageOrder[i] < 25; i++) {
        if (D_80139214_selToStage[D_800F4410_gameHi.selStage + D_800F4410_gameHi.selEra * 3] == D_80139200_stageOrder[i]) {
            D_801391BA_stageIdx = i;
            break;
        }
    }
    while (D_80139200_stageOrder[D_801391BA_stageIdx] > D_801391BC_furthestStage) {
        D_801391BA_stageIdx--;
    }

    D_801391B6_fadeState = 0;
    D_801391B8_fadeLevel = 0x1E;
    MonkeyBook_BuildMonkeyList_80136FF0();
    Mem_Init_8008C0FC();
    count = archive->count;
    D_8013947C_models = (Model *)Mem_Smalloc_8008C17C(count * 32);

    for (i = 1; i <= count; i++) {
        if (((SourceEntry *)archive)[i].type == 2) {
            RoomModel_Bind_80015C54((RoomModel *)&D_8013947C_models[i - 1],
                         (RoomModelHdr *)((u32 *)archive + ((SourceEntry *)archive)[i].offset));
        }
    }

    SetGeomScreen(0xA4);
    Light_SetMode_80015D78(0, 0, 0, 0);
    D_800EC060_roomGrid.fogScale = 0;
    D_800EC060_roomGrid.fogStart = 4096;
    D_800EC060_roomGrid.modelFarZ = 4096;
    *(s32 *)&D_800EC060_roomGrid.fogColour = 0;
    Room_ApplyFog_80032418();
    Matrix_Identity_8004639C(&D_800E7980_viewMatrix);
    D_801391C0_spinAngle = 0;
    D_801391C4_spinSpeed = 16;
    D_80139478_monkeyData = Mem_Smalloc_8008C17C(0x4800);
    return 0;
}

// ---- Monkey list ----------------------------------------------------------

s32 MonkeyBook_BuildMonkeyList_80136FF0(void) {
    MonParams *base;
    Stage *lv;
    u8 *types;
    s32 first;
    s32 n;
    s32 i, j, k;
    s32 id;

    D_801391B0_cursor = 0;
    D_801391B2_nextMonkey = 0;
    D_801391B4_monkeyCount = 0;

    for (i = 0; i < 32; i++) {
        D_80139368_monkeyList[i].ptr = 0;
        D_80139368_monkeyList[i].active = 0;
        D_80139368_monkeyList[i].id = 0;
    }

    lv = (Stage *)PSX_RAM_PTR(0x80102400);
    id = D_80139200_stageOrder[D_801391BA_stageIdx];
    n = lv[id].count;

    if (id == 0x18) {
        for (i = 0x19; i < 0x1E; i++) {
            n += lv[i].count;
        }
    }

    base = (MonParams *)PSX_RAM_PTR(0x80158000);
    first = Stage_FirstRoom_8009772C(D_80139200_stageOrder[D_801391BA_stageIdx]);
    types = (u8 *)Save_GetRoomMonkeyStates_80096384();

    for (i = 0; i < n; i++) {
        for (j = 0; j < 8; j++) {
            k = (first + i) * 8 + j;
            if (base[k].variant == 0x7B) { // 0x7B ends a room's list
                break;
            }

            if ((u8)(types[k] - 2) < 2) {
                D_80139368_monkeyList[D_801391B4_monkeyCount].active = 1;
            }

            D_80139368_monkeyList[D_801391B4_monkeyCount].id = base[k].variant;
            D_80139368_monkeyList[D_801391B4_monkeyCount].ptr = &base[k];

            if (++D_801391B4_monkeyCount >= 0x19) {
                D_801391B4_monkeyCount = 0x18;
            }
        }
    }

    return 0;
}

s32 MonkeyBook_MonkeyRecordIndex_801371C0(s32 monkey) {
    UnkA *tblA = (UnkA *)PSX_RAM_PTR(0x80102400);
    MonParams *tblB = (MonParams *)PSX_RAM_PTR(0x80158000);
    s32 count;
    s32 i;
    s32 j;
    s32 k;
    s32 base;
    s32 total;
    u8 idx;

    count = 0;

    for (i = 0; i < D_801391BA_stageIdx; i++) {
        idx = D_80139200_stageOrder[i];
        total = tblA[idx].roomCount;

        if (idx == 0x18) {
            for (j = 0x19; j < 0x1E; j++) {
                total += tblA[j].roomCount;
            }
        }

        base = Stage_FirstRoom_8009772C(D_80139200_stageOrder[i]);

        for (j = 0; j < total; j++) {
            for (k = 0; k < 8; k++) {
                if (tblB[(base + j) * 8 + k].variant == 0x7B) {
                    break;
                }

                count++;
            }
        }
    }

    return count + monkey;
}

s32 MonkeyBook_LoadMonkeyData_80137308(s32 monkey)
{
    s32 record;

    D_801391B6_fadeState = 4;
    record = MonkeyBook_MonkeyRecordIndex_801371C0(monkey);
    Cd_ReadSectors_800113CC(0x54, record * 7, 7, (void *)((*(s32 *)&D_80139478_monkeyData)));
    return 0;
}

s32 MonkeyBook_FormatNumber3_8013734C(s16 num, u8 *buf) {
    int first;
    u8 second;

    buf[0] = D_801391E0_digitGlyphs[(num / 100)];
    if (buf[0] == 0x6A) {
        buf[0] = 0xEF;
    }

    first = buf[0];
    second = D_801391E0_digitGlyphs[((num % 100) / 10)];
    buf[1] = second;

    if (first == 0xEF) {
        if (second == 0x6A) {
            buf[1] = first;
        }
    }

    buf[2] = D_801391E0_digitGlyphs[(num % 10)];
    buf[3] = 0;
    return 0;
}

// ---- Pages ----------------------------------------------------------------

int MonkeyBook_Update_80137470(void) {
    switch (D_801391A8_page) {
    case 0:
        break;
    case 1:
        if (MonkeyBook_ListPage_801374DC() < 0) {
            return -1;
        }
        break;
    case 2:
        MonkeyBook_DetailPage_801378C4();
        break;
    }

    return 0;
}

s32 MonkeyBook_ListPage_801374DC(void) {
    s32 a;
    s32 b;
    u32 pad;

    a = PTOI(s32, MonkeyBook_NthString_80136A88(D_80139108_eraNames, D_801391EC_stageEra[D_801391BA_stageIdx]));
    b = PTOI(s32, MonkeyBook_NthString_80136A88(D_80138FC8_stageNames, D_80139180_stageNameIndex[D_80139200_stageOrder[D_801391BA_stageIdx]]));
    MonkeyBook_DrawText_80136000((u8 *)a, 0xC0 - MonkeyBook_TextWidth_80136120((u8 *)a) / 2, 0x18, 1);
    MonkeyBook_DrawText_80136000((u8 *)b, 0xC0 - MonkeyBook_TextWidth_80136120((u8 *)b) / 2, 0x2A, 0);
    MonkeyBook_DrawButtonIcons_80137C04();
    MonkeyBook_DrawText_80136000(D_80138F80_listLabels[0].text, D_80138F80_listLabels[0].x, D_80138F80_listLabels[0].y, 0);
    MonkeyBook_DrawText_80136000(D_80138F80_listLabels[1].text, D_80138F80_listLabels[1].x, D_80138F80_listLabels[1].y, 0);
    MonkeyBook_DrawClearMarks_80137D40();
    MonkeyBook_DrawMonkeyGrid_80137EF8();
    MonkeyBook_DrawBluePanel_80136160(0xC, 0x40, 0x160, 0x90);
    MonkeyBook_DrawSpinningModel_80138978();

    if (D_801391B6_fadeState != 1) {
        return 0;
    }

    if (D_801391BE_stageSlide != 0) {
        if (D_801391BE_stageSlide > 0) {
            D_801391BE_stageSlide--;
        }

        if (D_801391BE_stageSlide < 0) {
            D_801391BE_stageSlide++;
        }

        if (abs(D_801391BE_stageSlide) == 15) {
            MonkeyBook_BuildMonkeyList_80136FF0();
        }

        return 0;
    }

    pad = D_800E53E0_pad.changed & D_800E53E0_pad.held;
    if (pad & PAD_START) {
        Sound_PlaySE_800878D0(1);
        return -1;
    }

    if (pad & PAD_CIRCLE) {
        if (D_80139368_monkeyList[D_801391B0_cursor].active == 1) {
            Sound_PlaySE_800878D0(3);
            MonkeyBook_LoadMonkeyData_80137308(D_801391B0_cursor);
            return 0;
        }

        Sound_PlaySE_800878D0(0x30);
        return 0;
    }

    if (D_800E53E0_pad.repeat == PAD_L1) {
        if (--D_801391BA_stageIdx < 0) {
            D_801391BA_stageIdx = 0;
        } else {
            Sound_PlaySE_800878D0(0xB);
            D_801391BE_stageSlide = -0x1E;
        }
    }

    if (D_800E5548_padRepeat == PAD_R1 && D_801391BE_stageSlide == 0 && D_80139200_stageOrder[D_801391BA_stageIdx + 1] <= D_801391BC_furthestStage) {
        D_801391BA_stageIdx++;
        Sound_PlaySE_800878D0(0xB);
        D_801391BE_stageSlide = 0x1E;
    }

    if (D_800E5548_padRepeat == PAD_LEFT) {
        if (--D_801391B0_cursor < 0) {
            D_801391B0_cursor = 0;
        } else {
            Sound_PlaySE_800878D0(0);
        }
    } else if (D_800E5548_padRepeat == PAD_UP) {
        D_801391B0_cursor -= 8;
        if (D_801391B0_cursor < 0) {
            D_801391B0_cursor += 8;
        } else {
            Sound_PlaySE_800878D0(0);
        }
    } else if (D_800E5548_padRepeat == PAD_RIGHT) {
        if (++D_801391B0_cursor >= D_801391B4_monkeyCount) {
            D_801391B0_cursor = D_801391B4_monkeyCount - 1;
        } else {
            Sound_PlaySE_800878D0(0);
        }
    } else if (D_800E5548_padRepeat == PAD_DOWN) {
        D_801391B0_cursor += 8;
        if (D_801391B0_cursor >= D_801391B4_monkeyCount) {
            D_801391B0_cursor -= 8;
        } else {
            Sound_PlaySE_800878D0(0);
        }
    }

    return 0;
}

s32 MonkeyBook_DetailPage_801378C4(void) {
    s32 a;
    s32 b;
    s32 i;
    u32 pad;

    a = PTOI(s32, MonkeyBook_NthString_80136A88(D_80139108_eraNames, D_801391EC_stageEra[D_801391BA_stageIdx]));
    b = PTOI(s32, MonkeyBook_NthString_80136A88(D_80138FC8_stageNames, D_80139180_stageNameIndex[D_80139200_stageOrder[D_801391BA_stageIdx]]));
    MonkeyBook_DrawText_80136000((u8 *)a, 0xC0 - MonkeyBook_TextWidth_80136120((u8 *)a) / 2, 0x18, 1);
    MonkeyBook_DrawText_80136000((u8 *)b, 0xC0 - MonkeyBook_TextWidth_80136120((u8 *)b) / 2, 0x2A, 0);
    MonkeyBook_DrawClearMarks_80137D40();
    MonkeyBook_DrawMonkeyStats_80138428();
    MonkeyBook_DrawPortrait_801388A4();
    MonkeyBook_DrawBluePanel_80136160(0xC, 0x40, 0x160, 0xA0);
    MonkeyBook_DrawSpinningModel_80138978();

    if (D_801391B6_fadeState != 1) {
        return 0;
    }

    pad = D_800E53E0_pad.changed & D_800E53E0_pad.held;
    if (pad & PAD_RIGHT) {
        i = D_801391B0_cursor + 1;
        D_801391B2_nextMonkey = D_801391B4_monkeyCount;

        for (; i < D_801391B4_monkeyCount; i++) {
            if (D_80139368_monkeyList[i].active == 1) {
                D_801391B2_nextMonkey = i;
                break;
            }
        }

        if (D_801391B2_nextMonkey >= D_801391B4_monkeyCount) {
            Sound_PlaySE_800878D0(0);

            if (D_80139200_stageOrder[D_801391BA_stageIdx + 1] <= D_801391BC_furthestStage) {
                D_801391BA_stageIdx++;
                MonkeyBook_BuildMonkeyList_80136FF0();
                D_801391B2_nextMonkey = 0;
                D_801391B0_cursor = 0;
            } else {
                D_801391B0_cursor = D_801391B2_nextMonkey = D_801391B4_monkeyCount - 1;
            }

            D_801391A8_page = 1;
            return 0;
        }

        Sound_PlaySE_800878D0(0);
        MonkeyBook_LoadMonkeyData_80137308(D_801391B2_nextMonkey);
    } else if (pad & PAD_LEFT) {
        D_801391B2_nextMonkey = -1;

        for (i = D_801391B0_cursor - 1; i >= 0; i--) {
            if (D_80139368_monkeyList[i].active == 1) {
                D_801391B2_nextMonkey = i;
                break;
            }
        }

        if (D_801391B2_nextMonkey < 0) {
            Sound_PlaySE_800878D0(0);

            if (--D_801391BA_stageIdx >= 0) {
                MonkeyBook_BuildMonkeyList_80136FF0();
                D_801391B0_cursor = D_801391B2_nextMonkey = D_801391B4_monkeyCount - 1;
            } else {
                D_801391BA_stageIdx = 0;
                D_801391B2_nextMonkey = 0;
                D_801391B0_cursor = 0;
            }

            D_801391A8_page = 1;
            return 0;
        }

        Sound_PlaySE_800878D0(0);
        MonkeyBook_LoadMonkeyData_80137308(D_801391B2_nextMonkey);
    } else if (pad & 0xFFFF) {
        Sound_PlaySE_800878D0(1);
        D_801391A8_page = 1;
    }

    return 0;
}

// ---- Drawing --------------------------------------------------------------

s32 MonkeyBook_DrawButtonIcons_80137C04(void) {
    SPRT *t;

    t = (SPRT *)D_800EC410_game.prim;
    setlen(t, 4);
    t->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    t->clut = 0x7C5D;
    t->x0 = 0x64;
    t->y0 = 0xE0;
    t->w = 0x13;
    t->h = 0x11;
    t->u0 = 0;
    t->v0 = 0x98;
    addpDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
    t++;
    setlen(t, 4);
    t->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    t->clut = 0x7C1D;
    t->x0 = 0xDC;
    t->y0 = 0xE0;
    t->w = 0x13;
    t->h = 0x11;
    t->u0 = 0;
    t->v0 = 0x80;
    addpDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
    t++;
    setDrawTPage(t, 0, 1, getTPage(0, 0, 448, 256));
    addpDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
    t = (SPRT *)((u8 *)t + sizeof(DR_TPAGE));
    D_800EC410_game.prim = t;
    return 0;
}

// Two 48x48 marks (x 0x32 and 0x11E, y 0x10) drawn on 21 of every 40 frames, only while the shown level's Save_StageStatus is
// >= 2 (completed: every monkey caught, except levels 0x11, 0x16 and 0x18-0x1D, where the required ones are enough, and 0x1E,
// which is 2 on any clear; Stage_UpdateClearStatus_80097CDC).
s32 MonkeyBook_DrawClearMarks_80137D40(void) {
    SPRT *t;

    t = (SPRT *)D_800EC410_game.prim;

    if (Save_StageStatus_80096660(D_80139200_stageOrder[D_801391BA_stageIdx]) < 2) {
        return 0;
    }

    if (D_800EC410_game.frame % 40 > 20) {
        return 0;
    }

    {
        setlen(t, 4);
        t->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        t->clut = 0x3F9C;
        t->x0 = 0x32;
        t->y0 = 0x10;
        t->w = 0x30;
        t->h = 0x30;
        t->u0 = 0;
        t->v0 = 0;
        addpDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
        t++;
        setlen(t, 4);
        t->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        t->clut = 0x3F9C;
        t->x0 = 0x11E;
        t->y0 = 0x10;
        t->w = 0x30;
        t->h = 0x30;
        t->u0 = 0;
        t->v0 = 0;
        addpDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
        t++;
        setDrawTPage(t, 0, 1, getTPage(0, 0, 448, 0));
        addpDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
        t = (SPRT *)((u8 *)t + sizeof(DR_TPAGE));
        D_800EC410_game.prim = t;
    }

    return 0;
}

s32 MonkeyBook_DrawMonkeyGrid_80137EF8(void) {
    PacketCursor p;
    SPRT *s;
    s32 off;
    s32 i;
    s32 j;
    DrawMonkeyGridSlot *slot;

    p.b = (u8 *)D_800EC414_gamePrim;

    if (D_801391BE_stageSlide == 0) {
        off = 0;
    } else if (D_801391BE_stageSlide >= 16) {
        off = (D_801391BE_stageSlide - 30) * 24;
    } else if (D_801391BE_stageSlide < -15) {
        off = (30 - abs(D_801391BE_stageSlide)) * 24;
    } else {
        off = D_801391BE_stageSlide * 24;
    }

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 8; j++) {
            if (i * 8 + j >= D_801391B4_monkeyCount) {
                // goto done leaves both loops; a break plus a test after the inner loop adds a compare; needed for the byte match
                goto done;
            }

            s = p.sprt;
            setlen(s, 4);
            s->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
            s->clut = 0x3FDC;
            s->x0 = j * 42 + (s16)(off + 24);
            s->y0 = i * 48 + 0x49;
            s->w = 0x20;
            s->h = 0x1E;
            slot = &((DrawMonkeyGridSlot *)&D_80139368_monkeyList)[i * 8 + j];
            if (slot->active == 0) {
                s->u0 = (D_800EC410_game.frame & 1) * 32 + 0x40;
                s->v0 = 0x3C;
            } else {
                switch (slot->id) {
                case 0:
                    s->u0 = 0x60;
                    s->v0 = 0;
                    break;
                case 0x40:
                    s->u0 = 0x20;
                    s->v0 = 0x1E;
                    break;
                case 0x80:
                    s->u0 = 0x20;
                    s->v0 = 0;
                    break;
                case 0xC0:
                    s->u0 = 0x40;
                    s->v0 = 0;
                    break;
                case 0x100:
                    s->u0 = 0x20;
                    s->v0 = 0x3C;
                    break;
                case 0x140:
                    s->u0 = 0x40;
                    s->v0 = 0x1E;
                    break;
                case 0x180:
                    s->u0 = 0x60;
                    s->v0 = 0x1E;
                    break;
                }
            }

            addp(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p.b);
            p.sprt++;
        }
    }
done:
    p.b[3] = 1;
    p.tpage->code[0] = _get_mode(0, 1, getTPage(1, 0, 448, 0));
    addp(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p.b);
    p.tpage++;

    if (D_801391BE_stageSlide == 0) {
        s = p.sprt;
        setlen(s, 4);
        s->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        s->clut = 0x3F9D;
        s->x0 = (D_801391B0_cursor % 8) * 42 + 15;
        s->y0 = (D_801391B0_cursor / 8) * 48 + 0x3C;
        s->w = 0x30;
        s->h = 0x30;
        s->u0 = 0;
        s->v0 = 0x80;
        addp(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p.b);
        p.sprt++;
    }

    if (D_801391BA_stageIdx > 0) {
        s = p.sprt;
        setlen(s, 4);
        s->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        s->clut = 0x3F9E;
        s->x0 = 0x12;
        s->y0 = 0xE0;
        s->w = 0x20;
        s->h = 0x10;
        s->u0 = 0;
        s->v0 = 0x40;
        addp(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p.b);
        p.sprt++;
    }

    if (D_80139200_stageOrder[D_801391BA_stageIdx] < D_801391BC_furthestStage) {
        s = p.sprt;
        setlen(s, 4);
        s->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        s->clut = 0x3F9E;
        s->x0 = 0x146;
        s->y0 = 0xE0;
        s->w = 0x20;
        s->h = 0x10;
        s->u0 = 0;
        s->v0 = 0x30;
        addp(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p.b);
        p.sprt++;
    }

    p.b[3] = 1;
    p.tpage->code[0] = _get_mode(0, 1, getTPage(0, 0, 448, 0));
    addp(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p.b);
    p.tpage++;
    D_800EC410_game.prim = p.b;
    return 0;
}

s32 MonkeyBook_DrawMonkeyStats_80138428(void) {
    DrawMonkeyStatsObj *obj;
    s32 v;
    s32 k;
    u8 s[2];
    POLY_G4 *p;
    s32 i;
    s32 j;
    s32 n;
    s32 c;
    s32 c2;

    obj = (DrawMonkeyStatsObj *)D_80139368_monkeyList[D_801391B0_cursor].ptr;
    v = (s16)obj->radarStats;
    k = v / 1000;
    MonkeyBook_DrawText_80136000(obj->radarName, 0x10B - MonkeyBook_TextWidth_80136120(obj->radarName) / 2, 0x50, 0);
    MonkeyBook_DrawText_80136000(obj->radarText, 0xC6 - MonkeyBook_TextWidth_80136120(obj->radarText) / 2, 0xD8, 0);
    MonkeyBook_DrawText_80136000(D_80138EF0_statLabels[0].text, D_80138EF0_statLabels[0].x, D_80138EF0_statLabels[0].y, 0);
    MonkeyBook_DrawText_80136000(D_80138EF0_statLabels[1].text, D_80138EF0_statLabels[1].x, D_80138EF0_statLabels[1].y, 0);
    MonkeyBook_DrawText_80136000(D_80138EF0_statLabels[2].text, D_80138EF0_statLabels[2].x, D_80138EF0_statLabels[2].y, 0);
    MonkeyBook_DrawText_80136000(D_80138EF0_statLabels[3].text, D_80138EF0_statLabels[3].x, D_80138EF0_statLabels[3].y, 0);
    s[0] = D_801391E0_digitGlyphs[k];
    s[1] = 0;
    MonkeyBook_DrawText_80136000(s, 0x150, 0x74, 0);
    p = *(POLY_G4 **)&D_800EC414_gamePrim;

    if (D_80139334_statGlowDir == 1) {
        D_80139330_statGlow += 4;
        if (D_80139330_statGlow > 0xD0) {
            D_80139334_statGlowDir = -1;
        }
    } else {
        D_80139330_statGlow -= 4;
        if (D_80139330_statGlow < 0) {
            D_80139334_statGlowDir = 1;
        }
    }

    for (i = 0; i < 3; i++) {
        if (i == 2) {
            n = v % 10;
        } else if (i == 1) {
            n = v % 100 / 10;
        } else {
            n = v % 1000 / 100;
        }

        for (j = 0; j < 5; j++) {
            setlen(p, 8);
            p->code = GPU_CODE_POLY_G4;

            if (j >= n) {
                c = 0;
                c2 = 0;
            } else {
                c = 0xF0 - D_80139330_statGlow;
                c2 = D_80139330_statGlow + 0x20;
            }

            if (i == 0) {
                p->r0 = 0; p->g0 = 0; p->b0 = c;
                p->r1 = 0; p->g1 = 0; p->b1 = c;
                p->r2 = 0; p->g2 = 0; p->b2 = c2;
                p->r3 = 0; p->g3 = 0; p->b3 = c2;
            } else if (i == 1) {
                p->r0 = c; p->g0 = 0; p->b0 = 0;
                p->r1 = c; p->g1 = 0; p->b1 = 0;
                p->r2 = c2; p->g2 = 0; p->b2 = 0;
                p->r3 = c2; p->g3 = 0; p->b3 = 0;
            } else {
                p->r0 = c; p->g0 = c; p->b0 = 0;
                p->r1 = c; p->g1 = c; p->b1 = 0;
                p->r2 = c2; p->g2 = c2; p->b2 = 0;
                p->r3 = c2; p->g3 = c2; p->b3 = 0;
            }

            p->x0 = j * 12 + 0x120;
            p->y0 = i * 16 + 0x8D;
            p->x1 = j * 12 + 0x128;
            p->y1 = i * 16 + 0x8D;
            p->x2 = j * 12 + 0x120;
            p->y2 = i * 16 + 0x9C;
            p->x3 = j * 12 + 0x128;
            p->y3 = i * 16 + 0x9C;
            addp(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p);
            p++;
        }
    }

    (*(POLY_G4 **)&D_800EC414_gamePrim) = p;
    return 0;
}

s32 MonkeyBook_DrawPortrait_801388A4(void) {
    SPRT *t;

    t = (SPRT *)D_800EC410_game.prim;
    setlen(t, 4);
    t->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    t->clut = 0x3F5C;
    t->x0 = 0x28;
    t->y0 = 0x58;
    t->w = 0x80;
    t->h = 0x60;
    t->u0 = 0;
    t->v0 = 0;
    addpDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
    t = (SPRT *)((u8 *)t + sizeof(SPRT));
    setDrawTPage(t, 0, 1, getTPage(1, 0, 576, 0));
    addpDrawButtonIcons(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, t);
    t = (SPRT *)((u8 *)t + sizeof(DR_TPAGE));
    D_800EC410_game.prim = t;
    return 0;
}

s32 MonkeyBook_DrawSpinningModel_80138978(void) {
    MATRIX m;
    SVECTOR a;
    SVECTOR b;
    s32 t;
    OtTagBuf *buf;

    b.vy = 0;
    b.vx = 0;
    b.vz = 0xA40;
    a.vy = 0;
    a.vz = 0;
    a.vx = 0;
    MonkeyBook_LookAt_801368E8(&a, &b);
    SetGeomScreen(0xA4);
    Matrix_Identity_8004639C(&m);
    RotMatrixZ(D_801391C0_spinAngle / 8, &m);
    RotMatrixY(D_801391C0_spinAngle / 8, &m);
    RotMatrixX(D_801391C0_spinAngle / 8, &m);
    RoomModel_Project_8001610C((RoomModel *)((*(s32 *)&D_8013947C_models)), &m, (s32 *)D_800E7DC0_projVerts);
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    Model_DrawFlags7_8001A434(&buf->ot[0xFFF], D_800E7DC0_projVerts, (RoomModel *)((*(s32 *)&D_8013947C_models)));
    t = Math_StepToward_800463C4(D_801391C4_spinSpeed, 0x10, 0x20);
    D_801391C4_spinSpeed = t;
    D_801391C0_spinAngle += t;
    return 0;
}

// ---- Totals, fades and portraits ------------------------------------------

int MonkeyBook_TotalMonkeys_80138ABC(void)
{
    int total = 0;
    int index = 0;
    Entry *entry = (Entry *)PSX_RAM_PTR(0x80102400);

    for (index = 0; index < 30; index++) {
        total += entry[index].count;
    }

    return total;
}

s32 MonkeyBook_UpdateFade_80138AEC(void) {
    switch (D_801391B6_fadeState) {
    case 0:
    case 3:
        MonkeyBook_DrawFade_80138C44();

        if (--D_801391B8_fadeLevel < 0) {
            D_801391B6_fadeState=1;
            D_801391B8_fadeLevel=0;
        }
        break;
    case 2:
        MonkeyBook_DrawFade_80138C44();

        if (++D_801391B8_fadeLevel > 30) {
            D_801391B6_fadeState=1;
            D_801391B8_fadeLevel=0;
            return -1;
        }
        break;
    case 4:
        Cd_Manage_800125B8();
        MonkeyBook_DrawFade_80138C44();

        if (++D_801391B8_fadeLevel > 15) {
            if (D_801391A8_page == 2) D_801391B0_cursor=D_801391B2_nextMonkey;
            D_801391A8_page=2;
            Cd_Sync_8001256C(0);
            MonkeyBook_UploadPortrait_80138D7C();
            D_801391B6_fadeState=3;
            D_801391B8_fadeLevel=15;
            return 0;
        }
        break;
    case 1: break;
    }

    return 0;
}

s32 MonkeyBook_DrawFade_80138C44(void) {
    PacketCursor p;
 s32 tp = getTPage(0, 2, 0, 0);

    p.b = (u8 *)D_800EC414_gamePrim;

    if ((u16)(D_801391B6_fadeState - 3) < 2) {
        p.tile->r0 = p.tile->g0 = p.tile->b0 = D_801391B8_fadeLevel * 17;
    } else {
        p.tile->r0 = p.tile->g0 = p.tile->b0 = D_801391B8_fadeLevel * 255 / 30;
    }

    setlen(p.b, 3);
    p.tile->code = (GPU_CODE_TILE | GPU_CODE_SEMI_TRANS);
    p.tile->w = 0x180;
    p.tile->x0 = 0;
    p.tile->y0 = 0;
    p.tile->h = 0x100;
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 t = getaddr24(ot);
        setaddr24(ot, PTOI(u32, p.b)<< 8);
        setaddr24(p.b, t);
    }

    p.tile++;
    setDrawTPage(p.tpage, 0, 1, tp);
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 t = getaddr24(ot);
        setaddr24(ot, PTOI(u32, p.b)<< 8);
        setaddr24(p.b, t);
    }

    p.tpage++;
    D_800EC410_game.prim = p.b;
    return 0;
}

s32 MonkeyBook_UploadPortrait_80138D7C(void) {
    RECT rect1;
    RECT rect2;
    u32 *p;
    u32 type;

    rect2.x = 0x1C0;
    rect2.y = 0xFD;
    rect2.w = 0x100;
    rect2.h = 1;
    rect1.x = 0x240;
    rect1.y = 0;
    rect1.w = 0x40;
    rect1.h = 0x80;

    p = (*(u32 **)&D_80139478_monkeyData);
    if (*p == 0x10) {
        p++;
        type = *p & 0xF;
        switch (type) {
        case 2:
            LoadImage2(&rect1, p + 4);
            break;
        case 8:
        case 9:
            p++;
            LoadImage2(&rect2, p + 3);
            p += (*p >> 2);
            LoadImage2(&rect1, p + 3);
            break;
        default:
            printf(D_80138EDC_strTimPmode, *p);
            break;
        }
    }

    DrawSync(0);
    return 0;
}
