// card_menu.c: the memory card screens' main part: text and window drawing, the load / save / delete flow, the slot
// pictures and models, 0x80136000-0x8013A9A4, CardMenu_DrawText_80136000 .. CardMenu_DrawModel_8013A81C in address
// order (47 functions). One of the developers' original files, recovered from the link layout: it opens the overlay,
// at its load address; its object's data (0x8013A9A4-0x8013B420) follows, and this linker puts each object's data
// right behind its code, so the data closes the object. Every object starts 16-aligned here,
// so only 8 of its function starts could begin an object unseen (16-aligned, no padding before them); the rodata
// order ties 6 of them to the functions before it and the other 2 show nothing either way, so it is one file as far
// as the layout shows. The file name is ours: no string in the overlay names a source file. It builds in 3 parts
// because no single setting of this build reproduces the whole file: most of it with GCC 2.8.1 -O2
// -G0 and gas; CardMenu_DrawWindow_80136160, CardMenu_DrawDialogBox_80136554, CardMenu_SetState_8013784C,
// CardMenu_CardThread_801382B4, CardMenu_DrawFileScreen_801388A4, CardMenu_DrawSlotCursor_80139588,
// CardMenu_DrawBackground_80139A80: GCC 2.8.1 -O2 -G0 -mhard-float with gas; CardMenu_Main_80136AB8: GCC 2.8.1 -O2
// -G0 -mhard-float with maspsx.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Model_EmitPrims_800180D8
#define DECLARES_Sound_GetBGMSeq_800864E0
#define DECLARES_PadInitDirect
#define DECLARES_D_800E7DC0_projVerts
#define DECLARES_VSyncCallback
#include "ctx.h"
#include "game.h"
#include "tag24.h"
#include "libgpu.h"
#include "pad.h"
#include "roomgrid.h"
#include "card.h"
#include "ottag.h"
#include "sound.h"
#include "cd.h"
#include "mem.h"
#include "roommodel.h"
#include "matrix.h"
#include "libgte.h"
#include "libapi.h"
#include "libetc.h"
#include "libc.h"
#include "cardmenu.h"
#include "room.h"

// Declared as taking p as void * and verts as MATRIX * (the definition takes union ModelPrims and void *): the
// shipped code in this file needs it.
void Model_EmitPrims_800180D8(void *ot, void *p, MATRIX *verts);

// Declared as returning s32 (the definition returns short): the shipped code in this file needs it.
s32 Sound_GetBGMSeq_800864E0(void);

// Declared as taking argument 1 as void * and argument 2 as void * (Sony's declaration in libpad.h: void
// PadInitDirect(u8 *, u8 *)): the shipped code in this file needs it.
extern void PadInitDirect(void *, void *);

// Declared as `MATRIX D_800E7DC0_projVerts` (roommodel.h declares `s32 D_800E7DC0_projVerts[]`): the shipped code in
// this file needs it.
extern MATRIX D_800E7DC0_projVerts;

// Declared as `void *VSyncCallback(void *)` (libetc.h declares `int VSyncCallback(void (*f)(void))`): the shipped code
// in this file needs it.
extern void *VSyncCallback(void *);

#define P ((POLY_FT4 *)D_800EC410_game.prim)

#define OTADD() { \
        OtTag *ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot; \
        u32 t = getaddr24(ot); \
        setaddr24m(ot, PTOI(u32, D_800EC410_game.prim) << 8); \
        setaddr24(D_800EC410_game.prim, t); \
    }

#define E D_8013AFD4_fileScreenTex[0]

#define D_80170000_slotPictureTims ((TimSlot *)0x80170000)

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

typedef struct {
    u8 pad0[0x20];
} Mdl;

typedef struct ColorPair {
    CVECTOR a;
    CVECTOR b;
} ColorPair;

typedef struct {
    unsigned char field0;
    unsigned char count;
    unsigned char pad2[14];
} Entry;

typedef struct {
    s16 monkeysCaught;                  // sum of the slot's monkeysCaught[0..24]
    s16 coins;                          // slot coin count (CardMenu_SlotCoinCount_801377F8)
    s16 monkeyTotal;                    // 0xCC = 204, the total drawn after the caught count
    s16 coinTotal;                      // 0x3C = 60, the total drawn after the coin count
    s16 completion;                     // Save_CompletionScore_8009824C result in tenths of a percent (1000 = 100%)
    s16 lastStage;                      // CardMenu_SlotLastStage_801399FC(slot); -1 = empty slot
    s32 gadgetsOwned;                   // copy of CardSlot.gadgetsOwned; copy of CardSlot.gadgetsOwned, one bit per gadget icon
    u8 monkeysLine[16];                 // text 'caught/204'; the total shows as 0x7F x3 ('???') while slot.stageStatus[0x18] is 0; text 'caught/204' built by CardMenu_SetState_8013784C
    u8 coinsLine[16];                   // text 'coins/60'; the total shows as 0x7F x3 ('???') while slot.stageStatus[0x18] is 0; text 'n/60' built by CardMenu_SetState_8013784C
    u8 energyChipsText[16];             // 0x8C + two digits of the slot's energy chips
    u8 livesText[16];                   // 0x8C + two digits of the slot's lives - 1
    u8 monkeysCaughtText[8];            // digits of monkeysCaught
    u8 coinsText[8];                    // digits of coins
    u8 monkeyTotalText[8];              // digits of monkeyTotal ('204')
    u8 coinTotalText[8];                // digits of coinTotal (' 60')
    u8 completionText[8];               // completion as 'dd.d%' or '100%'
} DrawSlotInfoEntry;

typedef struct { char data[0x7A0]; } Save;

typedef struct {
    u16 clut;
    u8 u;
    u8 v;
} TexEnt;

typedef struct {
    u8 unk0[0xA];
    s16 lastStage;                      // CardMenu_SlotLastStage_801399FC(slot); -1 = empty slot
    u8 unkC[0x78 - 0xC];
} DrawFileScreenEntry;

typedef struct {
    u8 name[0x7A0];
} DrawSlotInfoSave;

typedef struct {u16 clutX,clutY,w,h;u8 u,pad9,v,padB;} Texture;

typedef struct {
    u8 unk0[0x158];
    s32 unk158;
    s32 unk15C;
    s32 unk160;
} UnkE53E0;

typedef struct {
    RECT r[4];
} TRect4;

typedef struct {
    u32 id;
    u32 flag;
    u8 pad[0xA18];
} TimSlot;

typedef struct {
    u8  pad_00[0x3C4];
    s16 clutOffset;                     // scratchpad draw block +0x3C4
    s16 uvOffset;                       // scratchpad draw block +0x3C6
    u8  pad_3C8[0x2C];
    u8  emitFlags;                      // scratchpad draw block +0x3F4
} Scratch;

typedef struct { u8 pad[0xE]; u16 count; } Header;

typedef struct { Header *header; CVECTOR *colors; void *data; } DrawModelModel;

extern void McxStartCom_80141BC0(void);
extern void McxStopCom_80141C30(void);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 D_8013B04C_glyphWidths[] = {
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
RECT D_8013A9EC_clearRect = { 0, 0, 384, 512 };
s16 D_8013AF92_caller = 0;
void *D_8013B230_savedVSyncCallback = 0;
LoadEntry D_8013AFA4_loadListBgm[] = { { 0x136, 2, 0x80146000 } };
LoadEntry D_8013AFAC_loadList[] = {
    { 26, 0, 0x80154000 }, { 23, 1, 0x80158000 }, { 25, 0, 0x80158000 }, { 24, 0, 0x80170000 }, { 0, -1, 0 },
};
Mdl *D_8013B234_models = 0;
s32 D_8013AF98_spinAngle = 0;
s32 D_8013AF9C_spinSpeed = 0;
s16 D_8013AF7A_actionCursor = 0;
s16 D_8013AF94_pocketEnabled = 0;
s32 D_8013AFA0_carouselAngle = 0;
s16 D_8013AF7C_choosingSlot = 0;
// set 0 by CardMenu_RunFileScreen_8013758C; nothing reads it
s16 D_8013AF88 = 0;
// set 0 by CardMenu_RunFileScreen_8013758C; nothing reads it
s16 D_8013AF8A = 0;
s16 D_8013AF84_formatDelay = 0;
s16 D_8013B010_actionEnabled[] = { 1, 1, 1, 1, 1, 1 };
extern DrawSlotInfoEntry D_8013B238_slotInfo[];
u8 D_8013B040_digitGlyphs[] = { 106, 107, 108, 109, 110, 111, 122, 123, 124, 125, 0, 0 };
// 5 in the overlay's data, never written; passed as CardMenu_SetState_8013784C(0x10, ...)'s fileListMode, which state 0x10 does not use
s16 D_8013AF80 = 5;
s16 D_8013AF8C_unformatted = 0;
extern Save D_800E1AC0_cardSaves[];
TexEnt D_8013AFD4_fileScreenTex[] = {
    { 0x3EDE, 112, 0 }, { 0x3EDD, 80, 0 }, { 0x3EDC, 0, 0 }, { 0x3F5B, 144, 128 }, { 0x3F18, 0, 176 },
    { 0x3F98, 0, 64 }, { 0x3FD8, 0, 0 }, { 0x3FD9, 64, 0 }, { 0x3FDA, 128, 0 }, { 0x3FDB, 192, 0 },
    { 0x3F98, 0, 64 }, { 0x3F1C, 0, 0 }, { 0x3F5C, 64, 0 }, { 0x3F9C, 0, 32 }, { 0x3FDC, 64, 32 },
};
s16 D_8013AF86_infoPage = 0;
s8 D_8013AF50_stageNameIndex[] = {
    -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, -1, -1, 17, 18, 19, 19, 20, 20, 20, 20, 20, 20,
    21, -1, -1, -1, -1, -1, -1, -1, -1, 0,
};
u8 D_8013AE10_stageNames[] = {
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
extern DrawSlotInfoSave D_800E1AD8_cardSlotNames[];
Texture D_8013B14C_iconTextures[] = {
    { 0x1D0, 0x1F0, 19, 18, 54, 0, 128, 0 }, { 0x1D0, 0x1F0, 19, 18, 0, 0, 128, 0 },
    { 0x1D0, 0x1F0, 19, 18, 18, 0, 128, 0 }, { 0x1D0, 0x1F0, 19, 18, 36, 0, 128, 0 },
    { 0x1D0, 0x1F1, 21, 16, 0, 0, 176, 0 }, { 0x1D0, 0x1F1, 21, 16, 48, 0, 176, 0 },
    { 0x1D0, 0x1F1, 19, 17, 0, 0, 152, 0 }, { 0x220, 64, 16, 16, 0, 0, 64, 0 },
    { 0x220, 65, 16, 16, 16, 0, 64, 0 }, { 0x220, 66, 16, 16, 32, 0, 64, 0 }, { 0x220, 67, 16, 16, 48, 0, 64, 0 },
    { 0x220, 68, 16, 16, 64, 0, 64, 0 }, { 0x220, 69, 16, 16, 80, 0, 64, 0 }, { 0x220, 70, 16, 16, 96, 0, 64, 0 },
    { 0x220, 71, 16, 16, 112, 0, 64, 0 }, { 0x220, 72, 16, 16, 0, 0, 80, 0 }, { 0x220, 73, 16, 16, 16, 0, 80, 0 },
    { 0x220, 74, 16, 16, 32, 0, 80, 0 }, { 0x220, 75, 16, 16, 48, 0, 80, 0 },
};
TRect4 D_8013ADC8_slotPictureRects = {
    { { 448, 0, 32, 32 }, { 480, 0, 32, 32 }, { 448, 32, 32, 32 }, { 480, 32, 32, 32 } },
};
u8 D_8013B01C_stagePicture[] = {
    0, 0, 1, 2, 3, 4, 5, 5, 6, 7, 8, 9, 10, 11, 11, 12, 13, 14, 14, 14, 15, 16, 17, 17, 18, 18, 18, 18, 18, 18, 18,
    18, 18, 18, 0, 0,
};
char D_8013ADE8_strTimPmode[] = "Tim Pmode  %d\n";
VECTOR D_8013ADF8_modelScale = { 12288, 12288, 12288, 0 };

static inline void addpDrawText(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

void CardMenu_VSyncCallback_80136D58(void);
s32 CardMenu_Init_80136D90(void);
s32 CardMenu_RunMenu_80136ED8(void);
s32 CardMenu_RunSavePrompt_80137104(void);
s32 CardMenu_MenuInit_8013730C(void);
int CardMenu_TotalMonkeyCount_80137424(void);
// Called through a cast where the bytes need it: calls that read the return value as s32.
s16 CardMenu_MenuUpdate_80137454(void);
s32 CardMenu_RunFileScreen_8013758C(s32 caller);
s32 CardMenu_FormatNumber_80137C9C(s16 value, u8 *buf);
s32 CardMenu_StartCheck_80137DC0(s32 keepState);
s32 CardMenu_FileScreenUpdate_80137E34(void);
s32 CardMenu_FileScreenStep_80137E64(void);
void CardMenu_CardThread_801382B4(void);
void CardMenu_MenuPollThread_80138388(void);
s32 CardMenu_OnCheck_801383F8(void);
s32 CardMenu_OnPollCard_801384D4(void);
s32 CardMenu_OnSaveCheck_8013853C(void);
s32 CardMenu_OnSaveWrite_80138604(void);
s32 CardMenu_OnDelete_801386E4(void);
s32 CardMenu_OnNoCard_8013875C(void);
s32 CardMenu_OnFormat_80138814(void);
s32 CardMenu_DrawFileScreen_801388A4(void);
s32 CardMenu_DrawSlotInfo_80138DD8(s32 single, s32 idx);
s32 CardMenu_DrawSavedSlot_801391C8(void);
s32 CardMenu_DrawSlotCursor_80139588(s32 x, s32 y);
s32 CardMenu_SlotLastStage_801399FC(s32 slot);
s32 CardMenu_DrawMenuSprite_80139D08(void);
s32 CardMenu_FileScreenInput_80139FE0(void);
s32 CardMenu_CancelPressed_8013A454(void);
// Called through a cast where the bytes need it: calls that pass 2 arguments.
s32 CardMenu_LoadSlotPicture_8013A490(s32 slotNo);
s32 CardMenu_DrawFade_8013A724(void);
void CardMenu_DrawModel_8013A81C(SVECTOR *pos, void *rot, DrawModelModel *model, s32 light);

// ---- Text, windows and the camera -----------------------------------------

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    SprtT *sprtT;
} PacketCursor;

void CardMenu_DrawText_80136000(u8 *str, s32 x, s32 y, s32 clutY) {
    PacketCursor prim;
    u32 *ot = D_800EC410_game.ot;
    SprtT *sprt;
    u8 c;

    prim.b = (u8 *)D_800EC410_game.prim;

    if (x < 0) {
        x = 0xC0 - CardMenu_TextWidth_80136120(str) / 2;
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
        x += D_8013B04C_glyphWidths[c];
    }

    D_800EC410_game.prim = prim.b;
}

s32 CardMenu_TextWidth_80136120(u8 *str) {
    s32 sum;

    sum = 0;

    if (*str != 0) {
        do {
            sum += D_8013B04C_glyphWidths[*str];
            str++;
        } while (*str != 0);
    }

    return sum;
}

s32 CardMenu_DrawWindow_80136160(s32 x, s32 y, s32 w, s32 h) {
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

s32 CardMenu_DrawDialogBox_80136554(s32 x, s32 y, s32 w, s32 h) {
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

    D_800EC414_gamePrim = p;
    return 0;
}

void CardMenu_LookAt_801368E8(SVECTOR *eye, SVECTOR *target) {
    VECTOR dir;
    VECTOR nrm;
    s32 x;
    s32 z;
    s32 y;
    s32 ret;

    D_800E7980_viewMatrix.t[0] = -eye->vx;
    D_800E7980_viewMatrix.t[1] = -eye->vy;
    D_800E7980_viewMatrix.t[2] = -eye->vz;

    dir.vx = target->vx - eye->vx;
    dir.vy = 0;
    dir.vz = target->vz - eye->vz;
    if (dir.vx == 0 && dir.vz == 0) {
        dir.vz = 0x1000;
    }

    VectorNormal(&dir, &nrm);
    x = -nrm.vx;
    z = nrm.vz;
    dir.vy = target->vy - eye->vy;
    VectorNormal(&dir, &nrm);
    y = nrm.vy;
    ret = SquareRoot0(nrm.vz * nrm.vz + nrm.vx * nrm.vx);

    D_800E7980_viewMatrix.m[0][0] = z;
    D_800E7980_viewMatrix.m[0][1] = 0;
    D_800E7980_viewMatrix.m[0][2] = x;
    D_800E7980_viewMatrix.m[1][0] = (x * y) >> 12;
    D_800E7980_viewMatrix.m[1][1] = ret;
    D_800E7980_viewMatrix.m[1][2] = -(y * z) >> 12;
    D_800E7980_viewMatrix.m[2][0] = -(ret * x) >> 12;
    D_800E7980_viewMatrix.m[2][1] = y;
    D_800E7980_viewMatrix.m[2][2] = (ret * z) >> 12;

    ApplyMatrixLV(&D_800E7980_viewMatrix, (VECTOR *)&D_800E7980_viewMatrix.t[0], (VECTOR *)&D_800E7980_viewMatrix.t[0]);
    CompMatrix(&D_800AF180_aspectMatrix, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
}

u8 *CardMenu_NthString_80136A88(u8 *str, s32 count) {
    s32 i;

    i = 0;

    if (count > 0) {
        do {
            if (*str == 0) {
                i++;
            }

            str++;
        } while (i < count);
    }

    return str;
}

// ---- Main loop ------------------------------------------------------------

// Overlay entry for game modes 0xE, 0x15, 0x16 and 0x23; runs each mode's frame loop until gameMode becomes 0, 3, 0xD or 0x1C.
s32 CardMenu_Main_80136AB8(void) {
    RECT rect;

    rect = D_8013A9EC_clearRect;
    PadStopCom();
    McxStartCom_80141BC0();
    PadInitDirect(&D_800E5390_padBufs[0], &D_800E5390_padBufs[1]);
    PadStartCom();
    ChangeClearPAD(0);
    Pad_Setup_80012CA0(0);
    D_800E55A0_padActionStickMode = PAD_ACTION_STICK_OBJECTIVE;

    if (Sound_GetBGMSeq_800864E0() < 0) {
        Load_StartList_80011194(D_8013AFA4_loadListBgm);
    } else {
        Load_StartList_80011194(D_8013AFAC_loadList);
    }
    while (Load_Poll_800116C0() >= 0) {
        Cd_Manage_800125B8();
        VSync(2);
    }

    CardMenu_ThreadReset_80141B20();
    D_8013B230_savedVSyncCallback = VSyncCallback(CardMenu_VSyncCallback_80136D58);
    ResetGraph(1);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    Sound_StopSEResetVolume_80086248();
    CardMenu_Init_80136D90();
if (D_800EC410_game.gameMode == GAME_MODE_CARD_MENU) { D_8013AF92_caller = GAME_MODE_CARD_MENU; CardMenu_RunMenu_80136ED8(); } else if (D_800EC410_game.gameMode == GAME_MODE_CARD_SAVE_PROMPT) { D_8013AF92_caller = GAME_MODE_CARD_SAVE_PROMPT; CardMenu_RunSavePrompt_80137104(); }

    while (1) {
        switch (D_800EC410_game.gameMode) {
        case GAME_MODE_BOOT:
        case GAME_MODE_TITLE:
        case GAME_MODE_TIME_STATION:
        case GAME_MODE_MONKEY_BOOK:
            // goto end leaves the menu loop from inside the switch; a flag or a copied tail changes the code; needed for the byte match
            goto end;
        case GAME_MODE_CARD_FILES:
            CardMenu_RunFileScreen_8013758C(D_8013AF92_caller);
            break;
        case GAME_MODE_POCKETSTATION:
            CardMenu_RunPocketStation_8013C810();
            break;
        case GAME_MODE_CARD_MENU:
            CardMenu_RunMenu_80136ED8();
            break;
        case GAME_MODE_CARD_SAVE_PROMPT:
            CardMenu_RunSavePrompt_80137104();
            break;
        }
    }
end:
    PadStopCom();
    McxStopCom_80141C30();
    PadInitDirect(&D_800E5390_padBufs[0], &D_800E5390_padBufs[1]);
    PadStartCom();
    ChangeClearPAD(0);
    Pad_Setup_80012CA0(0);
    D_800E55A0_padActionStickMode = PAD_ACTION_STICK_OBJECTIVE;
if (D_800EC410_game.gameMode != GAME_MODE_MONKEY_BOOK) { if (D_800EC410_game.gameMode == GAME_MODE_BOOT) Sound_StopAndUnload_800870A8(SOUND_UNLOAD_ALL); else Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0); }
    VSyncCallback(D_8013B230_savedVSyncCallback);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    return 0;
}

void CardMenu_VSyncCallback_80136D58(void) {
    Pad_ReadSticks_8001300C();
    Snd_Tick_8009BB70();
    Sound_ClearFrameSE_80088650();
    CardMenu_ThreadVSync_80141B64();
}

s32 CardMenu_Init_80136D90(void) {
    Archive *archive;
    s16 count;
    s32 i;

    archive = (Archive *)PSX_RAM_PTR(0x80154000);
    Mem_Init_8008C0FC();
    count = archive->count;
    D_8013B234_models = (Mdl *)Mem_Smalloc_8008C17C(count * 32);

    for (i = 1; i <= count; i++) {
        if (((SourceEntry *)archive)[i].type == 2) {
            RoomModel_Bind_80015C54((RoomModel *)&D_8013B234_models[i - 1],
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
    D_8013AF98_spinAngle = 0;
    D_8013AF9C_spinSpeed = 16;
    D_8013AF92_caller = -1;
    D_8013AF8E_fadeState = 0;
    D_8013AF90_fadeLevel = 30;
    return 0;
}

// ---- Menu -----------------------------------------------------------------

s32 CardMenu_RunMenu_80136ED8(void) {
    RECT rect;
    s16 nextMode;
    s32 temp;
    s32 idx;
    s32 i;
    DrawBuffer *p;

    rect = D_8013A9EC_clearRect;
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);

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
    CardMenu_MenuInit_8013730C();

    while (1) {
        Pad_Update_80013254(2);
        Gfx_SwapBuffers_8005DF78();

        if (CardMenu_UpdateFade_8013A64C() < 0) {
            break;
        }

        temp = ((s32 (*)(void))CardMenu_MenuUpdate_80137454)();
        if (temp >= 0) {
            switch (temp) {
            case 0: nextMode = GAME_MODE_POCKETSTATION; break;
            case 1: nextMode = GAME_MODE_CARD_FILES; break;
            case 2: nextMode = GAME_MODE_MONKEY_BOOK; break;
            case 3: nextMode = GAME_MODE_TIME_STATION; break;
            }

            // Repeated store preserves GCC loop-invariant scheduling.
            D_8013AF8E_fadeState = 2;
            D_8013AF8E_fadeState = 2;
        }

        DrawSync(0);
        VSync(2);
        CardMenu_ThreadRun_80141B30();
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    D_800EC410_game.gameMode = nextMode;
    CardMenu_ThreadStop_80141AE4();
    Card_Request_80010000(CARD_OP_CLEAR_CALLBACK, 0);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    return 0;
}

s32 CardMenu_RunSavePrompt_80137104(void) {
    RECT rect;
    s16 nextMode;
    s32 temp;
    s32 idx;
    s32 i;
    DrawBuffer *p;

    rect = D_8013A9EC_clearRect;
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);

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

    D_8013AF8E_fadeState = 0;
    D_8013AF90_fadeLevel = 0x1E;
    D_800EC410_game.bufIdx = 0;
    D_8013AF7E_state = CARDMENU_STATE_SAVE_PROMPT;

    while (1) {
        Pad_Update_80013254(2);
        Gfx_SwapBuffers_8005DF78();

        if (CardMenu_UpdateFade_8013A64C() < 0) {
            break;
        }

        CardMenu_DrawStateMessages_8014019C();
        temp = CardMenu_YesNoInput_80139F20();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (temp != 0) {
            if (temp == 2) {
                nextMode = GAME_MODE_BOOT;
            } else {
                nextMode = GAME_MODE_CARD_FILES;
            }

            D_8013AF8E_fadeState = 2;
        }

        DrawSync(0);
        VSync(2);
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    D_800EC410_game.gameMode = nextMode;
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    return 0;
}

s32 CardMenu_MenuInit_8013730C(void) {
    CVECTOR caughtText;
    CVECTOR totalText;
    s32 flag;
    s16 id;
    ColorPair *ptr;

    flag = Save_StageStatus_80096660(STAGE_SPECTER_LAND_A) > 0;
    id = CardMenu_TotalMonkeyCount_80137424();
    CardMenu_FormatNumber_80137C9C(Save_TotalMonkeysCaught_80096390(0), (u8 *)&caughtText);

    if (flag != 0) {
        CardMenu_FormatNumber_80137C9C(id, (u8 *)&totalText);
    } else {
        u8 c = 0x7F;
        totalText.r = c;
        totalText.g = c;
        totalText.b = 0;
    }

    ptr = (ColorPair *)CardMenu_GetMonkeyBookText_8013FC50();
    ptr->a.r = caughtText.r;
    ptr->a.g = caughtText.g;
    ptr->a.b = caughtText.b;
    ptr->b.r = totalText.r;
    ptr->b.g = totalText.g;
    ptr->b.b = totalText.b;
    ptr->b.cd = 0;
    D_8013AF7A_actionCursor = 1;
    D_8013AFA0_carouselAngle = -0x200;
    D_8013AF8E_fadeState = 0;
    D_8013AF90_fadeLevel = 0x1E;
    D_8013AF94_pocketEnabled = 0;
    CardMenu_StartCheck_80137DC0(1);
    CardMenu_ThreadStart_80141A40(PTOI(s32, CardMenu_MenuPollThread_80138388));
    return 0;
}

int CardMenu_TotalMonkeyCount_80137424(void)
{
    int total = 0;
    int index = 0;
    Entry *entry = (Entry *)PSX_RAM_PTR(0x80102400);

    for (index = 0; index < 30; index++) {
        total += entry[index].count;
    }

    return total;
}

s16 CardMenu_MenuUpdate_80137454(void) {
    s16 minCursor;
    s16 prev;
    s16 next;

    CardMenu_DrawMenuTitle_8013FB60(D_8013AF7A_actionCursor);
    CardMenu_DrawMenuSprite_80139D08();
    CardMenu_DrawBackground_80139A80();

    if (D_8013AF8E_fadeState == 1) {
        if (CardMenu_CancelPressed_8013A454() != 0) {
            Sound_PlaySE_800878D0(1);
            return 3;
        }

        if (CardMenu_ConfirmPressed_8013A418() != 0) {
            Sound_PlaySE_800878D0(3);
            return D_8013AF7A_actionCursor;
        }

        minCursor = D_8013AF94_pocketEnabled == 0; // pocketEnabled is only ever set to 0 in this build; held at 1 the PocketStation entry (cursor 0) becomes selectable (seen in the running game)

        if (D_800E5548_padRepeat == PAD_LEFT) {
            prev = D_8013AF7A_actionCursor - 1;
            D_8013AF7A_actionCursor = prev;

            if (prev < minCursor) {
                D_8013AF7A_actionCursor = minCursor;
            } else {
                Sound_PlaySE_800878D0(0);
            }
        }

        if (D_800E5548_padRepeat == PAD_RIGHT) {
            next = D_8013AF7A_actionCursor + 1;
            D_8013AF7A_actionCursor = next;

            if (next >= 3) {
                D_8013AF7A_actionCursor = 2;
            } else {
                Sound_PlaySE_800878D0(0);
            }
        }

        return -1;
    }

    return -1;
}

// ---- File screen ----------------------------------------------------------

s32 CardMenu_RunFileScreen_8013758C(s32 caller) {
    s16 nextMode;
    s32 temp;
    s32 idx;
    s32 i;
    DrawBuffer *p;

    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);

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

    D_8013AF7A_actionCursor = 0;
    D_8013AF78_fileListMode = 5;
    D_8013AF7C_choosingSlot = 0;
    D_8013AF88 = 0;
    D_800EC410_game.bufIdx = 0;
    D_8013AF8A = 0;
    CardMenu_StartCheck_80137DC0(0);
    CardMenu_ThreadStart_80141A40(PTOI(s32, CardMenu_CardThread_801382B4));
    D_8013AF8E_fadeState = 0;
    D_8013AF90_fadeLevel = 0x1E;

    while (1) {
        Pad_Update_80013254(2);
        Gfx_SwapBuffers_8005DF78();

        if (CardMenu_UpdateFade_8013A64C() < 0) {
            break;
        }

        temp = CardMenu_FileScreenUpdate_80137E34();
        if (temp < 0) {
            switch (temp) {
            case -4:
                if (caller < 0) nextMode = GAME_MODE_TITLE;
                else if (caller == GAME_MODE_CARD_SAVE_PROMPT) nextMode = GAME_MODE_CARD_SAVE_PROMPT;
                else nextMode = GAME_MODE_CARD_MENU;
                break;
            case -1:
                if (caller < 0) nextMode = GAME_MODE_TIME_STATION;
                else if (caller == GAME_MODE_CARD_SAVE_PROMPT) nextMode = GAME_MODE_BOOT;
                else nextMode = GAME_MODE_CARD_MENU;
                break;
            case -2: nextMode = GAME_MODE_TITLE; break;
            case -5: nextMode = GAME_MODE_BOOT; break;
            }

            // Repeated stores preserve GCC loop-invariant scheduling.
            D_8013AF8E_fadeState = 2;
            D_8013AF8E_fadeState = 2;
            D_8013AF8E_fadeState = 2;
        }

        DrawSync(0);
        VSync(0);
        CardMenu_ThreadRun_80141B30();
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    D_800EC410_game.gameMode = nextMode;
    CardMenu_ThreadStop_80141AE4();
    Card_Request_80010000(CARD_OP_CLEAR_CALLBACK, 0);
    return 0;
}

// Coin-table entries plus 5 for each race won (RACE_FLAG_WON in either race's byte).
int CardMenu_SlotCoinCount_801377F8(u16 *entry, int flags)
{
    int count = 0;
    int i = count;
    int terminator = 0xFF;

    for (; i < 128; i++, entry++) {
        if ((u8)*entry == terminator) // the entry's low byte is the room; 0xFF ends
            break;
        count++;
    }

    if (flags & RACE_FLAG_WON)
        count += 5;

    if (flags & (RACE_FLAG_WON << 8))
        count += 5;
    return count;
}

// Sets the file-screen state D_8013AF7E_state (CARDMENU_STATE_*), which picks the message shown.
s32 CardMenu_SetState_8013784C(s32 state, s32 fileListMode) {
    s32 i;
    s32 j;
    s16 v;

    D_8013AF7E_state = state;

    switch (state) {
    case CARDMENU_STATE_FILE_SCREEN:
        j = 1;
        D_8013AF78_fileListMode = fileListMode;
        D_8013AF7C_choosingSlot = 0;

        for (i = 4; i >= 0; i--) {
            D_8013B010_actionEnabled[i] = j;
        }

        if (D_8013AF92_caller < 0) {
            D_8013B010_actionEnabled[4] = -1;
            D_8013B010_actionEnabled[3] = -1;
            D_8013B010_actionEnabled[1] = -1;
        } else if (D_8013AF92_caller == GAME_MODE_CARD_SAVE_PROMPT || fileListMode == 2) {
            D_8013B010_actionEnabled[4] = -1;
            D_8013B010_actionEnabled[3] = -1;
            D_8013B010_actionEnabled[2] = -1;
        }
    case CARDMENU_STATE_COMPLETED:
        D_8013AF82_yesNoCursor = 0;

        for (i = 0; i < 4; i++) {
            D_8013B238_slotInfo[i].monkeyTotal = 0xCC;
            D_8013B238_slotInfo[i].coinTotal = 0x3C;
            D_8013B238_slotInfo[i].monkeysCaught = 0;
            D_8013B238_slotInfo[i].lastStage = -1;

            if (D_800E1940_cardFile.slot[i].room >= 0) {
                D_8013B238_slotInfo[i].lastStage = CardMenu_SlotLastStage_801399FC(i);
                ((void (*)(s16, s16))CardMenu_LoadSlotPicture_8013A490)(i, D_800E1940_cardFile.slot[i].room);
            }

            for (j = 0; j < 25; j++) {
                D_8013B238_slotInfo[i].monkeysCaught += D_800E1940_cardFile.slot[i].monkeysCaught[j];
            }

            D_8013B238_slotInfo[i].coins = CardMenu_SlotCoinCount_801377F8(D_800E1940_cardFile.slot[i].coinTable, D_800E1940_cardFile.slot[i].raceFlags);
            v = Save_CompletionScore_8009824C((struct CardSlotScore *)&D_800E1940_cardFile.slot[i].room);
            D_8013B238_slotInfo[i].completion = v;

            if (v == 1000) {
                D_8013B238_slotInfo[i].completionText[0] = 0x6B;
                D_8013B238_slotInfo[i].completionText[1] = 0x6A;
                D_8013B238_slotInfo[i].completionText[2] = 0x6A;
                D_8013B238_slotInfo[i].completionText[3] = 0xBC;
                D_8013B238_slotInfo[i].completionText[4] = 0;
            } else {
                CardMenu_FormatNumber_80137C9C(v, D_8013B238_slotInfo[i].completionText);

                if (D_8013B238_slotInfo[i].completionText[0] == 0xEF && D_8013B238_slotInfo[i].completionText[1] == D_8013B238_slotInfo[i].completionText[0]) {
                    D_8013B238_slotInfo[i].completionText[1] = 0x6A;
                }

                { u8 t = D_8013B238_slotInfo[i].completionText[2];
                D_8013B238_slotInfo[i].completionText[2] = 0xAC;
                D_8013B238_slotInfo[i].completionText[4] = 0xBC;
                D_8013B238_slotInfo[i].completionText[5] = 0;
                D_8013B238_slotInfo[i].completionText[3] = t; }
            }

            CardMenu_FormatNumber_80137C9C(D_8013B238_slotInfo[i].monkeysCaught, D_8013B238_slotInfo[i].monkeysCaughtText);
            CardMenu_FormatNumber_80137C9C(D_8013B238_slotInfo[i].monkeyTotal, D_8013B238_slotInfo[i].monkeyTotalText);
            CardMenu_FormatNumber_80137C9C(D_8013B238_slotInfo[i].coins, D_8013B238_slotInfo[i].coinsText);
            CardMenu_FormatNumber_80137C9C(D_8013B238_slotInfo[i].coinTotal, D_8013B238_slotInfo[i].coinTotalText);
            CardMenu_FormatNumber_80137C9C(D_8013B238_slotInfo[i].monkeysCaught, D_8013B238_slotInfo[i].monkeysLine);
            D_8013B238_slotInfo[i].monkeysLine[3] = 0x8D;

            if (D_800E1940_cardFile.slot[i].stageStatus[STAGE_SPECTER_LAND_A] != CLEAR_STATUS_NONE) {
                D_8013B238_slotInfo[i].monkeysLine[4] = D_8013B238_slotInfo[i].monkeyTotalText[0];
                D_8013B238_slotInfo[i].monkeysLine[5] = D_8013B238_slotInfo[i].monkeyTotalText[1];
                D_8013B238_slotInfo[i].monkeysLine[6] = D_8013B238_slotInfo[i].monkeyTotalText[2];
            } else {
                D_8013B238_slotInfo[i].monkeysLine[4] = 0x7F;
                D_8013B238_slotInfo[i].monkeysLine[5] = 0x7F;
                D_8013B238_slotInfo[i].monkeysLine[6] = 0x7F;
            }

            D_8013B238_slotInfo[i].monkeysLine[7] = 0;
            CardMenu_FormatNumber_80137C9C(D_8013B238_slotInfo[i].coins, D_8013B238_slotInfo[i].coinsLine);
            D_8013B238_slotInfo[i].coinsLine[3] = 0x8D;

            if (D_800E1940_cardFile.slot[i].stageStatus[STAGE_SPECTER_LAND_A] != CLEAR_STATUS_NONE) {
                D_8013B238_slotInfo[i].coinsLine[4] = D_8013B238_slotInfo[i].coinTotalText[0];
                D_8013B238_slotInfo[i].coinsLine[5] = D_8013B238_slotInfo[i].coinTotalText[1];
                D_8013B238_slotInfo[i].coinsLine[6] = D_8013B238_slotInfo[i].coinTotalText[2];
            } else {
                D_8013B238_slotInfo[i].coinsLine[4] = 0x7F;
                D_8013B238_slotInfo[i].coinsLine[5] = 0x7F;
                D_8013B238_slotInfo[i].coinsLine[6] = 0x7F;
            }

            D_8013B238_slotInfo[i].coinsLine[7] = 0;
            D_8013B238_slotInfo[i].energyChipsText[0] = 0x8C;
            CardMenu_FormatNumber_80137C9C(D_800E1940_cardFile.slot[i].livesChipsPacked >> 8, &D_8013B238_slotInfo[i].energyChipsText[1]);
            D_8013B238_slotInfo[i].energyChipsText[1] = D_8013B238_slotInfo[i].energyChipsText[2];
            D_8013B238_slotInfo[i].energyChipsText[2] = D_8013B238_slotInfo[i].energyChipsText[3];
            D_8013B238_slotInfo[i].energyChipsText[3] = 0;
            D_8013B238_slotInfo[i].livesText[0] = 0x8C;
            CardMenu_FormatNumber_80137C9C((D_800E1940_cardFile.slot[i].livesChipsPacked - 1) & 0xFF, &D_8013B238_slotInfo[i].livesText[1]);
            D_8013B238_slotInfo[i].livesText[1] = D_8013B238_slotInfo[i].livesText[2];
            D_8013B238_slotInfo[i].livesText[2] = D_8013B238_slotInfo[i].livesText[3];
            D_8013B238_slotInfo[i].livesText[3] = 0;
            D_8013B238_slotInfo[i].gadgetsOwned = D_800E1940_cardFile.slot[i].gadgetsOwned;
        }

        D_8013AF7A_actionCursor = 0;
        break;
    case CARDMENU_STATE_FORMAT_PROMPT:
    case CARDMENU_STATE_LOAD_CONFIRM:
    case CARDMENU_STATE_DELETE_CONFIRM:
    case CARDMENU_STATE_OVERWRITE_CONFIRM:
    case CARDMENU_STATE_NAME_CONFIRM:
        D_8013AF82_yesNoCursor = 1;
        break;
    case CARDMENU_STATE_FORMATTING:
        D_8013AF84_formatDelay = 0;
        break;
    case CARDMENU_STATE_NAME_ENTRY:
        CardMenu_NameEntryInit_8013B570();
        break;
    case CARDMENU_STATE_CHECKING: case CARDMENU_STATE_NO_CARD: case 3: case CARDMENU_STATE_SAVE_CHECK: case CARDMENU_STATE_SAVE_WRITE: case CARDMENU_STATE_CARD_FULL: case CARDMENU_STATE_DELETING: case 14:
    case CARDMENU_STATE_RENAME_WRITE: case CARDMENU_STATE_POCKET_NO_CARD: case CARDMENU_STATE_POCKET_CHECKING: case CARDMENU_STATE_POCKET_APP_RUNNING: case CARDMENU_STATE_POCKET_DOWNLOADING: case 22: case CARDMENU_STATE_POCKET_NO_SPACE: case CARDMENU_STATE_POCKET_FORMAT_PROMPT:
    case CARDMENU_STATE_POCKET_FORMATTING: case CARDMENU_STATE_POCKET_OVERWRITE_CONFIRM: case 27: case 28: case CARDMENU_STATE_POCKET_TRANSFER_SCREEN: case CARDMENU_STATE_POCKET_NO_GAME_DATA: case CARDMENU_STATE_POCKET_DOWNLOAD_MONKEY_CONFIRM: case CARDMENU_STATE_POCKET_LOADING:
    case CARDMENU_STATE_POCKET_LOADING_WRITE: case CARDMENU_STATE_POCKET_LOAD_DONE: case CARDMENU_STATE_SAVE_PROMPT: case CARDMENU_STATE_POCKET_NOT_POCKETSTATION: case CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_NEW: case CARDMENU_STATE_POCKET_DOWNLOAD_DONE: case CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_EXISTING: case CARDMENU_STATE_POCKET_UPLOAD_ITEM_CONFIRM:
    case CARDMENU_STATE_BAD_CARD: case CARDMENU_STATE_FORMAT_FAILED: case CARDMENU_STATE_SAVE_FAILED: case CARDMENU_STATE_RENAME_FAILED: case CARDMENU_STATE_DELETE_FAILED:
        break;
    }

    return 0;
}

s32 CardMenu_FormatNumber_80137C9C(s16 value, u8 *buf) {
    s32 a;
    u8 b;

    buf[0] = D_8013B040_digitGlyphs[(value / 100)];
    if (buf[0] == 0x6A) {
        buf[0] = 0xEF;
    }

    a = buf[0];
    b = D_8013B040_digitGlyphs[((value % 100) / 10)];
    buf[1] = b;

    if (a == 0xEF) {
        if (b == 0x6A) {
            buf[1] = a;
        }
    }

    buf[2] = D_8013B040_digitGlyphs[(value % 10)];
    buf[3] = 0;
    return 0;
}

s32 CardMenu_StartCheck_80137DC0(s32 keepState) {
    s32 request;

    Card_Request_80010000(CARD_OP_SET_CALLBACK, 0);
    Card_Request_80010000(CARD_OP_CLEAR_SLOTS, 0);
    D_800E3940_card.slot = 0;
    D_800E3940_card.retries = 0;
    D_800E3940_card.status = CARD_STATUS_BUSY;

    if (keepState == 0) {
        D_8013AF7E_state = CARDMENU_STATE_CHECKING;
        request = CARD_OP_ACCEPT_SYS;
    } else {
        request = CARD_OP_ACCEPT;
    }

    Card_Request_80010000(request, 0);
    return 0;
}

s32 CardMenu_FileScreenUpdate_80137E34(void) {
    s32 v = CardMenu_FileScreenStep_80137E64();
    if (v != 0) {
        return v;
    }

    return 0;
}

// Per-frame file-screen state machine; the card thread (CardMenu_CardThread) advances the states that wait on a card result.
s32 CardMenu_FileScreenStep_80137E64(void) {
    s32 r;
    s32 k;

    // L1/L2/L3/L5 are tails shared with later cases through goto; writing each case out in full lays the
    // blocks out differently. Needed for the byte match
    switch (D_8013AF7E_state) {
    case CARDMENU_STATE_CHECKING:
        if (D_800E3940_card.op == CARD_OP_READ_SYS) {
            CardMenu_DrawChecking_8013FF2C(1);
        }

        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();
        break;
    case CARDMENU_STATE_FILE_SCREEN:
        CardMenu_DrawFileScreen_801388A4();
        {
            s32 q = CardMenu_FileScreenInput_80139FE0();
            if (q < 0) {
                return q;
            }
        }
        break;
    case CARDMENU_STATE_NO_CARD:
        if (D_800E3940_card.op != CARD_OP_EXIST_SYS) {
            CardMenu_DrawChecking_8013FF2C(1);
        } else {
            CardMenu_DrawStateMessages_8014019C();
        }

        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (D_800E3940_card.op == CARD_OP_EXIST_SYS && CardMenu_ConfirmPressed_8013A418() != 0) {
            Sound_PlaySE_800878D0(3);
            return -4;
        }
        break;
    case CARDMENU_STATE_FORMAT_PROMPT:
        if (D_800E3940_card.op != CARD_OP_EXIST_SYS && D_800E3940_card.status != CARD_STATUS_BUSY) {
            CardMenu_DrawChecking_8013FF2C(1);
            r = 0;
        } else {
            CardMenu_DrawStateMessages_8014019C();
            r = CardMenu_YesNoInput_80139F20();
        }

        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (r == 0) {
            break;
        }

        if (r != 2) {
            k = 0xA;
            goto L3;
        }

    L1:
        CardMenu_SetState_8013784C(CARDMENU_STATE_FILE_SCREEN, 2);
        k = 7;
    L2:
        Card_Request_80010000(k, 0);
        break;
    L3:
        CardMenu_SetState_8013784C(k, 0);
        break;
    case CARDMENU_STATE_CARD_FULL:
    case CARDMENU_STATE_BAD_CARD:
    case CARDMENU_STATE_FORMAT_FAILED:
    case CARDMENU_STATE_SAVE_FAILED:
    case CARDMENU_STATE_RENAME_FAILED:
    case CARDMENU_STATE_DELETE_FAILED:
        if (D_800E3940_card.op != CARD_OP_EXIST_SYS && D_800E3940_card.status != CARD_STATUS_BUSY) {
            CardMenu_DrawChecking_8013FF2C(1);
            r = 0;
        } else {
            CardMenu_DrawStateMessages_8014019C();
            r = CardMenu_ConfirmPressed_8013A418();
        }

        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (r == 0) {
            break;
        }

        Sound_PlaySE_800878D0(3);

        if (D_8013AF7E_state != CARDMENU_STATE_BAD_CARD) {
            goto L1;
        }

        Sound_PlaySE_800878D0(3);
        return -4;
    case CARDMENU_STATE_LOAD_CONFIRM:
        CardMenu_DrawStateMessages_8014019C();
        r = CardMenu_YesNoInput_80139F20();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (r == 0) {
            break;
        }

        if (r == 1) {
            Save_Load_80095F60();
            return -1;
        }

    L5:
        CardMenu_SetState_8013784C(CARDMENU_STATE_FILE_SCREEN, 5);
        break;
    case CARDMENU_STATE_COMPLETED:
        if (D_8013AF92_caller == GAME_MODE_CARD_SAVE_PROMPT) {
            CardMenu_DrawMainWindow_80139A54(4);
            CardMenu_DrawBackground_80139A80();
            return -5;
        }

        CardMenu_DrawStateMessages_8014019C();
        CardMenu_DrawSavedSlot_801391C8();
        r = CardMenu_YesNoInput_80139F20();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (r == 0) {
            break;
        }

        if (r == 1) {
            return -1;
        }

        return -2;
    case CARDMENU_STATE_DELETE_CONFIRM:
        CardMenu_DrawStateMessages_8014019C();
        r = CardMenu_YesNoInput_80139F20();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (r == 0) {
            break;
        }

        if (r == 1) {
            D_800E1940_cardFile.slot[D_800E3940_card.slot].room = -1;
            D_800E1940_cardFile.slot[D_800E3940_card.slot].name[0] = 0;
            Card_Request_80010000(CARD_OP_WRITE_SYS, 0);
            k = 0xC;
            goto L3;
        }

        goto L5;

    case CARDMENU_STATE_SAVE_CHECK:
    case CARDMENU_STATE_SAVE_WRITE:
    case CARDMENU_STATE_FORMATTING:
    case CARDMENU_STATE_DELETING:
    case CARDMENU_STATE_RENAME_WRITE:
        CardMenu_DrawStateMessages_8014019C();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();
        break;
    case CARDMENU_STATE_OVERWRITE_CONFIRM:
        CardMenu_DrawStateMessages_8014019C();
        r = CardMenu_YesNoInput_80139F20();
        CardMenu_DrawMainWindow_80139A54(4);
        CardMenu_DrawBackground_80139A80();

        if (r == 0) {
            break;
        }

        if (r == 1) {
            CardMenu_SetState_8013784C(CARDMENU_STATE_SAVE_WRITE, 0);
            Card_StoreSave_8001078C((CardSlot *)&D_800E1940_cardFile.slot[D_800E3940_card.slot].room);
            k = 2;
            goto L2;
        }

        goto L5;

    case CARDMENU_STATE_NAME_ENTRY:
        CardMenu_DrawNameEntry_8013BC84();

        if (CardMenu_NameEntryInput_8013B6E4() == 0) {
            break;
        }

        CardMenu_SetState_8013784C(CARDMENU_STATE_NAME_CONFIRM, D_8013AF80);
        break;
    case CARDMENU_STATE_NAME_CONFIRM:
        CardMenu_ConfirmName_8013B49C();
        break;
    }

    return 0;
}

// ---- Card thread and callbacks --------------------------------------------

// Thread body: never returns; CardMenu_ThreadRun switches into it once per frame.
void CardMenu_CardThread_801382B4(void) {
    for (;;) {
        switch (D_8013AF7E_state) {
        case CARDMENU_STATE_CHECKING:
            CardMenu_OnCheck_801383F8();
            Card_Request_80010000(CARD_OP_EXIST_SYS, 0);
            break;
        case CARDMENU_STATE_NO_CARD:
            CardMenu_OnNoCard_8013875C();
            Card_Request_80010000(CARD_OP_EXIST_SYS, 0);
            break;
        case CARDMENU_STATE_SAVE_CHECK:
            CardMenu_OnSaveCheck_8013853C();
            break;
        case CARDMENU_STATE_SAVE_WRITE:
            CardMenu_OnSaveWrite_80138604();
            break;
        case CARDMENU_STATE_RENAME_WRITE:
            CardMenu_OnRenameWrite_8013B420();
            break;
        case CARDMENU_STATE_FORMATTING:
            CardMenu_OnFormat_80138814();
            break;
        case CARDMENU_STATE_DELETING:
            CardMenu_OnDelete_801386E4();
            break;
        case CARDMENU_STATE_FILE_SCREEN: case CARDMENU_STATE_FORMAT_PROMPT: case CARDMENU_STATE_LOAD_CONFIRM: case CARDMENU_STATE_DELETE_CONFIRM: case CARDMENU_STATE_CARD_FULL: case CARDMENU_STATE_COMPLETED: case CARDMENU_STATE_OVERWRITE_CONFIRM: case CARDMENU_STATE_NAME_ENTRY: case CARDMENU_STATE_NAME_CONFIRM:
            CardMenu_OnPollCard_801384D4();
            Card_Request_80010000(CARD_OP_EXIST_SYS, 0);
            break;
        case 3:
        case 14:
        case CARDMENU_STATE_POCKET_NO_CARD:
        case CARDMENU_STATE_POCKET_CHECKING:
        case CARDMENU_STATE_POCKET_APP_RUNNING:
        case CARDMENU_STATE_POCKET_DOWNLOADING:
        case 22:
        case CARDMENU_STATE_POCKET_NO_SPACE:
        case CARDMENU_STATE_POCKET_FORMAT_PROMPT:
        case CARDMENU_STATE_POCKET_FORMATTING:
        case CARDMENU_STATE_POCKET_OVERWRITE_CONFIRM:
        case 27:
        case 28:
        case CARDMENU_STATE_POCKET_TRANSFER_SCREEN:
        case CARDMENU_STATE_POCKET_NO_GAME_DATA:
        case CARDMENU_STATE_POCKET_DOWNLOAD_MONKEY_CONFIRM:
        case CARDMENU_STATE_POCKET_LOADING:
        case CARDMENU_STATE_POCKET_LOADING_WRITE:
        case CARDMENU_STATE_POCKET_LOAD_DONE:
        case CARDMENU_STATE_SAVE_PROMPT:
        case CARDMENU_STATE_POCKET_NOT_POCKETSTATION:
        case CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_NEW:
        case CARDMENU_STATE_POCKET_DOWNLOAD_DONE:
        case CARDMENU_STATE_POCKET_DOWNLOAD_CONFIRM_EXISTING:
        case CARDMENU_STATE_POCKET_UPLOAD_ITEM_CONFIRM:
        case CARDMENU_STATE_BAD_CARD:
        case CARDMENU_STATE_FORMAT_FAILED:
        case CARDMENU_STATE_SAVE_FAILED:
        case CARDMENU_STATE_RENAME_FAILED:
        case CARDMENU_STATE_DELETE_FAILED:
            break;
        }
    }
}

void CardMenu_MenuPollThread_80138388(void) {
    for (;;) {
        switch ((s16)(D_800E3940_card.status + 8)) {
        case 0:
        case 1:
        case 3:
        case 4:
        case 6:
        case 7:
        case 8:
            D_8013AF94_pocketEnabled = 0;
        case 2:
        case 5:
        case 9:
            break;
        }

        Card_Request_80010000(CARD_OP_EXIST, 0);
    }
}

s32 CardMenu_OnCheck_801383F8(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 8:
        D_8013AF8C_unformatted = 0;

        if (D_800E3944_cardOp == CARD_OP_ACCEPT_SYS) {
            Card_Request_80010000(CARD_OP_READ_SYS,0);
            break;
        }

        CardMenu_SetState_8013784C(CARDMENU_STATE_FILE_SCREEN,5);
        break;
    case 3:
    case 4:
        D_8013AF8C_unformatted = 0;
        CardMenu_SetState_8013784C(CARDMENU_STATE_FILE_SCREEN,2);
        break;
    case 0:
        D_8013AF8C_unformatted = 1;
        CardMenu_SetState_8013784C(CARDMENU_STATE_FILE_SCREEN,2);
        break;
    case 1:
        D_8013AF8C_unformatted = 0;
        CardMenu_SetState_8013784C(CARDMENU_STATE_NO_CARD,0);
        break;
    case 6:
    case 7:
        D_8013AF8C_unformatted = 0;
        CardMenu_SetState_8013784C(CARDMENU_STATE_BAD_CARD,0);
        break;
    case 2:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_OnPollCard_801384D4(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 1: CardMenu_SetState_8013784C(CARDMENU_STATE_NO_CARD,0); break;
    case 6:
    case 7: CardMenu_SetState_8013784C(CARDMENU_STATE_BAD_CARD,0); break;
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

s32 CardMenu_OnSaveCheck_8013853C(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 8:
        CardMenu_SetState_8013784C(CARDMENU_STATE_SAVE_WRITE,0);
        Card_StoreSave_8001078C((CardSlot *)&D_800E1AC0_cardSaves[D_800E3946_cardSlot]);
        Card_Request_80010000(CARD_OP_WRITE_SYS,0);
        break;
    case 1: CardMenu_SetState_8013784C(CARDMENU_STATE_NO_CARD,0); break;
    case 0: CardMenu_SetState_8013784C(CARDMENU_STATE_FORMAT_PROMPT,0); break;
    case 4: CardMenu_SetState_8013784C(CARDMENU_STATE_CARD_FULL,0); break;
    case 6:
    case 7: CardMenu_SetState_8013784C(CARDMENU_STATE_SAVE_FAILED,0); break;
    case 2:
    case 3:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_OnSaveWrite_80138604(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 3: Card_Request_80010000(CARD_OP_CREATE_SYS,0); break;
    case 8:
        if (D_800E3940_card.op == CARD_OP_CREATE_SYS) {
            Card_StoreSave_8001078C((CardSlot *)&D_800E1AC0_cardSaves[D_800E3940_card.slot]);
            Card_Request_80010000(CARD_OP_WRITE_SYS,0);
            break;
        }

        CardMenu_SetState_8013784C(CARDMENU_STATE_COMPLETED,0);
        break;
    case 1: CardMenu_SetState_8013784C(CARDMENU_STATE_NO_CARD,0); break;
    case 0: CardMenu_SetState_8013784C(CARDMENU_STATE_FORMAT_PROMPT,0); break;
    case 4: CardMenu_SetState_8013784C(CARDMENU_STATE_CARD_FULL,0); break;
    case 6:
    case 7: CardMenu_SetState_8013784C(CARDMENU_STATE_SAVE_FAILED,0); break;
    case 2:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_OnDelete_801386E4(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 8: CardMenu_SetState_8013784C(CARDMENU_STATE_FILE_SCREEN,5); break;
    case 1: CardMenu_SetState_8013784C(CARDMENU_STATE_NO_CARD,0); break;
    case 6:
    case 7: CardMenu_SetState_8013784C(CARDMENU_STATE_DELETE_FAILED,0); break;
    case 0:
    case 2:
    case 3:
    case 4:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_OnNoCard_8013875C(void) {
    switch ((s16)(D_800E3940_card.status + 8)) {
    case 8:
        D_8013AF8C_unformatted=0;
        CardMenu_SetState_8013784C(CARDMENU_STATE_FILE_SCREEN,5);
        break;
    case 3:
        D_8013AF8C_unformatted=0;
        CardMenu_SetState_8013784C(CARDMENU_STATE_FILE_SCREEN,2);
        Card_Request_80010000(CARD_OP_CLEAR_SLOTS,0);
        break;
    case 0:
        D_8013AF8C_unformatted=1;
        CardMenu_SetState_8013784C(CARDMENU_STATE_FILE_SCREEN,2);
        Card_Request_80010000(CARD_OP_CLEAR_SLOTS,0);
        break;
    case 6:
    case 7:
        D_8013AF8C_unformatted=0;
        CardMenu_SetState_8013784C(CARDMENU_STATE_BAD_CARD,0);
        break;
    case 1:
    case 2:
    case 4:
    case 5:
    case 9: break;
    }

    return 0;
}

s32 CardMenu_OnFormat_80138814(void) {
    D_8013AF84_formatDelay++;
    if (D_8013AF84_formatDelay >= 3) {
        Card_Request_80010000(CARD_OP_FORMAT, 0);

        if (D_800E3940_card.status == -2 || D_800E3940_card.status == CARD_STATUS_FAILED) {
            CardMenu_SetState_8013784C(CARDMENU_STATE_FORMAT_FAILED, 0);
        } else if (D_800E3940_card.status != CARD_STATUS_OK) {
            CardMenu_SetState_8013784C(CARDMENU_STATE_NO_CARD, 0);
        } else {
            Card_Request_80010000(CARD_OP_EXIST_SYS, 0);
            CardMenu_SetState_8013784C(CARDMENU_STATE_SAVE_CHECK, 0);
        }

        return 0;
    }

    return 0;
}

// ---- Drawing --------------------------------------------------------------

s32 CardMenu_DrawFileScreen_801388A4(void) {
    s32 i;

    CardMenu_DrawActionList_8013FC5C(D_8013AF7A_actionCursor, D_8013B010_actionEnabled);

    for (i = 0; i < 4; i++) {
        if (D_800E1940_cardFile.slot[i].room < 0) {
            CardMenu_DrawEmptySlot_80140124(i);
        } else {
            CardMenu_DrawSlotInfo_80138DD8(0, i);
        }
    }

    CardMenu_DrawButtonHelp_801400A4(D_8013AF7C_choosingSlot);
    CardMenu_DrawIcon_80139484(0, 0x19, 0x7C);
    CardMenu_DrawIcon_80139484(1, 0x2D, 0x7C);

    if (D_8013AF7C_choosingSlot == 1) {
        CardMenu_DrawIcon_80139484(2, 0x19, 0xAA);
        CardMenu_DrawIcon_80139484(3, 0x2D, 0xAA);
    } else {
        CardMenu_DrawIcon_80139484(4, 0x19, 0xAA);
        CardMenu_DrawIcon_80139484(5, 0x32, 0xAA);
    }

    setDrawTPage(D_800EC410_game.prim, 0, 1, getTPage(0, 0, 448, 256));
    OTADD();
    D_800EC410_game.prim += sizeof(DR_TPAGE);

    if (D_8013AF7C_choosingSlot == 1) {
        CardMenu_DrawSlotCursor_80139588(0x60, D_800E3946_cardSlot * 48 + 0x18);
    }

    for (i = 0; i < 4; i++) {
        if (D_8013B238_slotInfo[i].lastStage >= 0 && D_800E1940_cardFile.slot[i].room >= 0) {
            setlen(P, 9);
            P->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
            P->clut = D_8013AFD4_fileScreenTex[i + 0xB].clut;
            P->tpage = 0x87;
            P->x0 = 0x120;
            P->y0 = i * 48 + 0x20;
            P->x1 = 0x160;
            P->y1 = i * 48 + 0x20;
            P->x2 = 0x120;
            P->y2 = i * 48 + 0x40;
            P->x3 = 0x160;
            P->y3 = i * 48 + 0x40;
            P->u0 = D_8013AFD4_fileScreenTex[i + 0xB].u;
            P->v0 = D_8013AFD4_fileScreenTex[i + 0xB].v;
            P->u1 = D_8013AFD4_fileScreenTex[i + 0xB].u + 0x3F;
            P->v1 = D_8013AFD4_fileScreenTex[i + 0xB].v;
            P->u2 = D_8013AFD4_fileScreenTex[i + 0xB].u;
            P->v2 = D_8013AFD4_fileScreenTex[i + 0xB].v + 0x1F;
            P->u3 = D_8013AFD4_fileScreenTex[i + 0xB].u + 0x3F;
            P->v3 = D_8013AFD4_fileScreenTex[i + 0xB].v + 0x1F;
            OTADD();
            D_800EC410_game.prim += sizeof(POLY_FT4);
        }
    }

    for (i = 0; i < 15; i++) {
        setlen(P, 9);
        P->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
        P->clut = D_8013AFD4_fileScreenTex[2].clut;
        P->tpage = 8;
        P->x0 = 0x118;
        P->y0 = i * 16;
        P->x1 = 0x168;
        P->y1 = i * 16;
        P->x2 = 0x118;
        P->y2 = i * 16 + 0x10;
        P->x3 = 0x168;
        P->y3 = i * 16 + 0x10;
        P->u0 = D_8013AFD4_fileScreenTex[2].u;
        P->v0 = D_8013AFD4_fileScreenTex[2].v;
        P->u1 = D_8013AFD4_fileScreenTex[2].u + 0x4F;
        P->v1 = D_8013AFD4_fileScreenTex[2].v;
        P->u2 = D_8013AFD4_fileScreenTex[2].u;
        P->v2 = D_8013AFD4_fileScreenTex[2].v + 0xF;
        P->u3 = D_8013AFD4_fileScreenTex[2].u + 0x4F;
        P->v3 = D_8013AFD4_fileScreenTex[2].v + 0xF;
        OTADD();
        D_800EC410_game.prim += sizeof(POLY_FT4);
    }

    CardMenu_DrawMainWindow_80139A54(0);
    CardMenu_DrawBackground_80139A80();
    return 0;
}

s32 CardMenu_DrawSlotInfo_80138DD8(s32 single, s32 idx) {
    s32 x;
    s32 y;
    u8 *s;
    s32 mode;
    s32 w;

    if (single == 0) {
        x = 0x96;
        y = idx * 48 + 0x20;
    } else {
        x = 0x6E;
        y = 0x50;
    }

    mode = D_8013AF86_infoPage;
    if (mode == 1) {
        CardMenu_DrawIcon_80139484(0x11, x - 0x24, y);
        CardMenu_DrawIcon_80139484(0x10, x - 0x24, y + 0x10);
        setlen(D_800EC410_game.prim, mode);
        ((DR_TPAGE *)D_800EC410_game.prim)->code[0] = _get_mode(0, 1, getTPage(0, 0, 512, 0));
        {
            u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
            u32 t = getaddr24(ot);
            setaddr24m(ot, PTOI(u32, D_800EC410_game.prim)<< 8);
            setaddr24(D_800EC410_game.prim, t);
        }

        D_800EC410_game.prim += sizeof(DR_TPAGE);
        CardMenu_DrawText_80136000(D_8013B238_slotInfo[idx].monkeysLine, x + 0x1E, y, 1);
        CardMenu_DrawText_80136000(D_8013B238_slotInfo[idx].coinsLine, x + 0x1E, y + 0x10, 1);
    } else if (mode == 2) {
        CardMenu_DrawIcon_80139484(0xF, x - 0x24, y + 0x10);
        CardMenu_DrawIcon_80139484(0x12, x + 0x34, y + 0x10);

        if (D_8013B238_slotInfo[idx].gadgetsOwned & 1) {
            CardMenu_DrawIcon_80139484(8, x - 0x24, y);
        }

        if (D_8013B238_slotInfo[idx].gadgetsOwned & 2) {
            CardMenu_DrawIcon_80139484(7, x - 0x12, y);
        }

        if (D_8013B238_slotInfo[idx].gadgetsOwned & 4) {
            CardMenu_DrawIcon_80139484(0xC, x, y);
        }

        if (D_8013B238_slotInfo[idx].gadgetsOwned & 8) {
            CardMenu_DrawIcon_80139484(0xB, x + 0x12, y);
        }

        if (D_8013B238_slotInfo[idx].gadgetsOwned & 0x10) {
            CardMenu_DrawIcon_80139484(9, x + 0x24, y);
        }

        if (D_8013B238_slotInfo[idx].gadgetsOwned & 0x40) {
            CardMenu_DrawIcon_80139484(0xE, x + 0x36, y);
        }

        if (D_8013B238_slotInfo[idx].gadgetsOwned & 0x80) {
            CardMenu_DrawIcon_80139484(0xD, x + 0x48, y);
        }

        if (D_8013B238_slotInfo[idx].gadgetsOwned & 0x20) {
            CardMenu_DrawIcon_80139484(0xA, x + 0x5A, y);
        }

        setDrawTPage(D_800EC410_game.prim, 0, 1, getTPage(0, 0, 512, 0));
        {
            u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
            u32 t = getaddr24(ot);
            setaddr24m(ot, PTOI(u32, D_800EC410_game.prim)<< 8);
            setaddr24(D_800EC410_game.prim, t);
        }

        D_800EC410_game.prim += sizeof(DR_TPAGE);
        CardMenu_DrawText_80136000(D_8013B238_slotInfo[idx].energyChipsText, x + 0x48, y + 0x10, 1);
        CardMenu_DrawText_80136000(D_8013B238_slotInfo[idx].livesText, x - 0x10, y + 0x10, 1);
    } else {
        s = CardMenu_NthString_80136A88(D_8013AE10_stageNames, D_8013AF50_stageNameIndex[CardMenu_SlotLastStage_801399FC(idx)]);
        CardMenu_DrawText_80136000(D_800E1AD8_cardSlotNames[idx].name, x - 0x2E, y, 1);
        CardMenu_DrawText_80136000(s, x - 0x1E, y + 0x10, 0);
        w = CardMenu_TextWidth_80136120(D_8013B238_slotInfo[idx].completionText) - 0x7E;
        CardMenu_DrawText_80136000(D_8013B238_slotInfo[idx].completionText, x - w, y, 0);
    }

    return 0;
}

s32 CardMenu_DrawSavedSlot_801391C8(void) {
    s32 held;

    held = D_800E53E0_pad.held;
    D_8013AF86_infoPage = 0;

    if (held & PAD_L1) {
        D_8013AF86_infoPage = 1;

        if (D_800E53E0_pad.changed & held & PAD_L1) {
            Sound_PlaySE_800878D0(4);
        }
    } else if (held & PAD_R1) {
        D_8013AF86_infoPage = 2;

        if (D_800E53E0_pad.changed & held & PAD_R1) {
            Sound_PlaySE_800878D0(4);
        }
    }

    CardMenu_DrawSlotInfo_80138DD8(1, D_800E3940_card.slot);
    CardMenu_DrawSlotCursor_80139588(0x38, 0x48);
    setlen(P, 9);
    P->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    P->clut = D_8013AFD4_fileScreenTex[D_800E3940_card.slot + 0xB].clut;
    P->tpage = 0x87;
    P->x0 = 0xF8;
    P->y0 = 0x50;
    P->x1 = 0x138;
    P->y1 = 0x50;
    P->x2 = 0xF8;
    P->y2 = 0x70;
    P->x3 = 0x138;
    P->y3 = 0x70;
    P->u0 = D_8013AFD4_fileScreenTex[D_800E3940_card.slot + 0xB].u;
    P->v0 = D_8013AFD4_fileScreenTex[D_800E3940_card.slot + 0xB].v;
    P->u1 = D_8013AFD4_fileScreenTex[D_800E3940_card.slot + 0xB].u + 0x3F;
    P->v1 = D_8013AFD4_fileScreenTex[D_800E3940_card.slot + 0xB].v;
    P->u2 = D_8013AFD4_fileScreenTex[D_800E3940_card.slot + 0xB].u;
    P->v2 = D_8013AFD4_fileScreenTex[D_800E3940_card.slot + 0xB].v + 0x1F;
    P->u3 = D_8013AFD4_fileScreenTex[D_800E3940_card.slot + 0xB].u + 0x3F;
    P->v3 = D_8013AFD4_fileScreenTex[D_800E3940_card.slot + 0xB].v + 0x1F;
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 t = getaddr24(ot);
        setaddr24m(ot, PTOI(u32, D_800EC410_game.prim)<< 8);
        setaddr24(D_800EC410_game.prim, t);
    }

    D_800EC410_game.prim += sizeof(POLY_FT4);
    return 0;
}

s32 CardMenu_DrawIcon_80139484(s32 texture,s32 x,s32 y) {
 OtBuf *buf;
 u32 *ot;
 setlen(D_800EC410_game.prim, 4);
 ((SPRT *)D_800EC410_game.prim)->code=(GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
 ((SPRT *)D_800EC410_game.prim)->x0=x;
 ((SPRT *)D_800EC410_game.prim)->y0=y;
 ((SPRT *)D_800EC410_game.prim)->clut=(D_8013B14C_iconTextures[texture].clutY<<6)|((D_8013B14C_iconTextures[texture].clutX>>4)&63);
 ((SPRT *)D_800EC410_game.prim)->w=D_8013B14C_iconTextures[texture].w;
 ((SPRT *)D_800EC410_game.prim)->h=D_8013B14C_iconTextures[texture].h;
 ((SPRT *)D_800EC410_game.prim)->u0=D_8013B14C_iconTextures[texture].u;
 ((SPRT *)D_800EC410_game.prim)->v0=D_8013B14C_iconTextures[texture].v;
 buf=(OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
 ot=buf->ot;
 addPrim24(ot,D_800EC410_game.prim);
 D_800EC410_game.prim = (SPRT *)D_800EC410_game.prim + 1;
 return 0;
}

// DrawFileScreen draws it at the chosen slot; DrawSavedSlot also uses it as a fixed frame at (0x38, 0x48).
s32 CardMenu_DrawSlotCursor_80139588(s32 x, s32 y) {
    s32 i;

    setlen(P, 9);
    P->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    P->clut = E.clut;
    P->tpage = 8;
    P->x0 = x;
    P->y0 = y;
    P->x1 = x + 8;
    P->y1 = y;
    P->x2 = x;
    P->y2 = y + 0x30;
    P->x3 = x + 8;
    P->y3 = y + 0x30;
    P->u0 = E.u;
    P->v0 = E.v;
    P->u1 = E.u + 7;
    P->v1 = E.v;
    P->u2 = E.u;
    P->v2 = E.v + 0x2F;
    P->u3 = E.u + 7;
    P->v3 = E.v + 0x2F;
    OTADD();
    D_800EC410_game.prim += sizeof(POLY_FT4);

    for (i = 0; i < 16; i++) {
        setlen(P, 9);
        P->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
        P->clut = E.clut;
        P->tpage = 8;
        P->x0 = x + 8 + i * 16;
        P->y0 = y;
        P->x1 = x + 8 + i * 16 + 0x10;
        P->y1 = y;
        P->x2 = x + 8 + i * 16;
        P->y2 = y + 0x30;
        P->x3 = x + 8 + i * 16 + 0x10;
        P->y3 = y + 0x30;
        P->u0 = E.u + 8;
        P->v0 = E.v;
        P->u1 = E.u + 0x17;
        P->v1 = E.v;
        P->u2 = E.u + 8;
        P->v2 = E.v + 0x2F;
        P->u3 = E.u + 0x17;
        P->v3 = E.v + 0x2F;
        OTADD();
        D_800EC410_game.prim += sizeof(POLY_FT4);
    }

    setlen(P, 9);
    P->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    P->clut = E.clut;
    P->tpage = 8;
    P->x0 = x + 0x108;
    P->y0 = y;
    P->x1 = x + 0x110;
    P->y1 = y;
    P->x2 = x + 0x108;
    P->y2 = y + 0x30;
    P->x3 = x + 0x110;
    P->y3 = y + 0x30;
    P->u0 = E.u + 0x18;
    P->v0 = E.v;
    P->u1 = E.u + 0x1F;
    P->v1 = E.v;
    P->u2 = E.u + 0x18;
    P->v2 = E.v + 0x2F;
    P->u3 = E.u + 0x1F;
    P->v3 = E.v + 0x2F;
    OTADD();
    D_800EC410_game.prim += sizeof(POLY_FT4);
    return 0;
}

s32 CardMenu_SlotLastStage_801399FC(s32 slot) {
    s32 ret;
    s32 i;

    ret = 1;

    for (i = 0; i < 0x19; i++) {
        if (D_800E1940_cardFile.slot[slot].stageStatus[i] != CLEAR_STATUS_NONE) {
            ret = i;
        }
    }

    return ret;
}

// Callers pass one argument (0, 3 or 4); it is not read.
s32 CardMenu_DrawMainWindow_80139A54(s32 unused) {
    CardMenu_DrawWindow_80136160(0xC, 0x14, 0x160, 0xC4);
    return 0;
}

s32 CardMenu_DrawBackground_80139A80(void) {
    MATRIX m;
    SVECTOR a;
    SVECTOR b;
    SVECTOR pos;
    SVECTOR rot;
    s32 t;
    s32 lim;
    s32 i;
    OtTagBuf *buf;
    Game *g;

    b.vy = 0;
    b.vx = 0;
    b.vz = 0xA40;
    a.vy = 0;
    a.vz = 0;
    a.vx = 0;
    CardMenu_LookAt_801368E8(&a, &b);
    SetGeomScreen(0xA4);
    Matrix_Identity_8004639C(&m);
    RotMatrixZ(D_8013AF98_spinAngle / 8, &m);
    RotMatrixY(D_8013AF98_spinAngle / 8, &m);
    RotMatrixX(D_8013AF98_spinAngle / 8, &m);
    RoomModel_Project_8001610C((RoomModel *)D_8013B234_models, &m, (s32 *)&D_800E7DC0_projVerts);
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    g = &D_800EC410_game;
    Model_DrawFlags7_8001A434(&buf->ot[0xFFF], ((u8 *)&D_800E7DC0_projVerts), (RoomModel *)D_8013B234_models);

    if (g->gameMode == GAME_MODE_CARD_MENU) { // also the mode-0x15 carousel of models[1..3]; models[1] (the PocketStation, seen in the running game) only while pocketEnabled
        lim = -D_8013AF7A_actionCursor << 9;
        if (D_8013AFA0_carouselAngle < lim - 0x80) {
            D_8013AFA0_carouselAngle += 0x80;
        } else if (lim + 0x80 < D_8013AFA0_carouselAngle) {
            D_8013AFA0_carouselAngle -= 0x80;
        } else {
            D_8013AFA0_carouselAngle = lim;
        }

        for (i = 0; i < 3; i++) {
            pos.vx = rsin(D_8013AFA0_carouselAngle + (i << 9)) >> 1;
            pos.vy = (rcos(D_8013AFA0_carouselAngle + (i << 9)) >> 2) - 0xC8;
            pos.vz = 0xED8 - (rcos(D_8013AFA0_carouselAngle + (i << 9)) >> 1);
            rot.vx = 0x80;
            rot.vz = 0;
            rot.vy = -D_800EC410_game.frame << 3;

            if (i != 0 || D_8013AF94_pocketEnabled != 0) {
                CardMenu_DrawModel_8013A81C(&pos, &rot, (DrawModelModel *)(&D_8013B234_models[i + 1]), 0x1000);
            }
        }
    }

    t = Math_StepToward_800463C4(D_8013AF9C_spinSpeed, 0x10, 0x20);
    D_8013AF9C_spinSpeed = t;
    D_8013AF98_spinAngle += t;
    return 0;
}

// Mode 0x15 menu only: draws a 3-frame animated 48x64 sprite at (0x10A, 0xBE) (frame = frame counter / 4 % 3) and a static 80x64 panel at the same spot. Both go to the head of ot[0]; the panel is added second, so it is drawn first and the animated sprite lies over it.
s32 CardMenu_DrawMenuSprite_80139D08(void) {
    POLY_FT4 *p = (POLY_FT4 *)D_800EC410_game.prim;

    setlen(p, 9);
    p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    p->clut = 0x3EE0;
    p->tpage = 8;
    p->x0 = 0x10A;
    p->y0 = 0xBE;
    p->x1 = 0x13A;
    p->y1 = 0xBE;
    p->x2 = 0x10A;
    p->y2 = 0xFE;
    p->x3 = 0x13A;
    p->y3 = 0xFE;
    p->u0 = 0xD0;
    p->v0 = (D_800EC410_game.frame >> 2) % 3 << 6;
    p->u1 = 0xFF;
    p->v1 = (D_800EC410_game.frame >> 2) % 3 << 6;
    p->u2 = 0xD0;
    p->v2 = ((D_800EC410_game.frame >> 2) % 3 << 6) + 0x3F;
    p->u3 = 0xFF;
    p->v3 = ((D_800EC410_game.frame >> 2) % 3 << 6) + 0x3F;
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 t = getaddr24(ot);
        setaddr24m(ot, PTOI(u32, p)<< 8);
        setaddr24(p, t);
    }

    p++;
    p->clut = 0x3EDF;
    p->x1 = 0x15A;
    p->x3 = 0x15A;
    p->v0 = 0x80;
    p->v1 = 0x80;
    setlen(p, 9);
    p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    p->tpage = 8;
    p->x0 = 0x10A;
    p->y0 = 0xBE;
    p->y1 = 0xBE;
    p->x2 = 0x10A;
    p->y2 = 0xFE;
    p->y3 = 0xFE;
    p->u0 = 0;
    p->u1 = 0x50;
    p->u2 = 0;
    p->v2 = 0xBF;
    p->u3 = 0x50;
    p->v3 = 0xBF;
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 t = getaddr24(ot);
        setaddr24m(ot, PTOI(u32, p)<< 8);
        setaddr24(p, t);
    }

    p++;
    D_800EC410_game.prim = p;
    return 0;
}

// ---- Input ----------------------------------------------------------------

s32 CardMenu_YesNoInput_80139F20(void) {
    s32 ret;

    CardMenu_DrawYesNo_8014001C(D_8013AF82_yesNoCursor);

    if (D_8013AF8E_fadeState != 1) {
        ret = 0;
    } else {
        if (D_800E53E0_pad.repeat == PAD_UP) {
            Sound_PlaySE_800878D0(0);
            D_8013AF82_yesNoCursor = D_8013AF82_yesNoCursor == 0;
        }

        if (D_800E53E0_pad.repeat == PAD_DOWN) {
            Sound_PlaySE_800878D0(0);
            D_8013AF82_yesNoCursor = D_8013AF82_yesNoCursor == 0;
        }

        if (CardMenu_ConfirmPressed_8013A418() == 0) {
            ret = 0;
        } else {
            Sound_PlaySE_800878D0(3);
            ret = D_8013AF82_yesNoCursor + 1;
        }
    }

    return ret;
}

s32 CardMenu_FileScreenInput_80139FE0(void) {
    s32 nextState;

    if (D_8013AF8E_fadeState != 1) {
        return 0;
    }

    D_8013AF86_infoPage = 0;

    if (D_800E53E0_pad.held & PAD_L1) {
        D_8013AF86_infoPage = 1;

        if (D_800E53E0_pad.changed & D_800E53E0_pad.held & PAD_L1) {
            Sound_PlaySE_800878D0(0xB);
        }
    } else if (D_800E53E0_pad.held & PAD_R1) {
        D_8013AF86_infoPage = 2;

        if (D_800E53E0_pad.changed & D_800E53E0_pad.held & PAD_R1) {
            Sound_PlaySE_800878D0(0xB);
        }
    }

    if (D_8013AF7C_choosingSlot == 0) {
        if (D_800E5548_padRepeat == PAD_UP) {
            Sound_PlaySE_800878D0(0);

            do {
                D_8013AF7A_actionCursor--;
                if (D_8013AF7A_actionCursor < 0) {
                    D_8013AF7A_actionCursor = 4;
                }
            } while (D_8013B010_actionEnabled[D_8013AF7A_actionCursor] != 1);
        } else if (D_800E5548_padRepeat == PAD_DOWN) {
            Sound_PlaySE_800878D0(0);

            do {
                D_8013AF7A_actionCursor++;
                if (D_8013AF7A_actionCursor >= 5) {
                    D_8013AF7A_actionCursor = 0;
                }
            } while (D_8013B010_actionEnabled[D_8013AF7A_actionCursor] != 1);
        }

        if (D_8013AF7A_actionCursor == 0) {
            if (CardMenu_ConfirmPressed_8013A418() != 0) {
                Sound_PlaySE_800878D0(3);
                return -4;
            }

            return 0;
        }

        if (D_8013AF7A_actionCursor < 0) {
            return 0;
        }

        if (D_8013AF7A_actionCursor >= 5) {
            return 0;
        }

        if (CardMenu_ConfirmPressed_8013A418() != 0) {
            D_8013AF7C_choosingSlot = 1;
            D_800E3946_cardSlot = 0;
            Sound_PlaySE_800878D0(3);
        }

        return 0;
    }

    if (CardMenu_CancelPressed_8013A454() != 0) {
        D_8013AF7C_choosingSlot = 0;
        Sound_PlaySE_800878D0(1);
        return 0;
    }

    if (CardMenu_ConfirmPressed_8013A418() != 0) {
        if (D_8013AF7A_actionCursor == 1) {
            Sound_PlaySE_800878D0(3);

            if (D_800E1940_cardFile.slot[D_800E3946_cardSlot].room >= 0) {
                nextState = CARDMENU_STATE_OVERWRITE_CONFIRM;
            } else if (D_8013AF8C_unformatted != 0) {
                nextState = CARDMENU_STATE_FORMAT_PROMPT;
            } else {
                Card_Request_80010000(CARD_OP_ACCEPT_SYS, 0);
                nextState = CARDMENU_STATE_SAVE_CHECK;
            }
        } else if (D_8013AF7A_actionCursor == 2) {
            if (D_800E1940_cardFile.slot[D_800E3946_cardSlot].room < 0) {
                // goto bad: the three empty-slot cases share the error beep; a copy in each case orders the blocks differently; needed for the byte match
                goto bad;
            }

            Sound_PlaySE_800878D0(3);
            nextState = CARDMENU_STATE_LOAD_CONFIRM;
        } else if (D_8013AF7A_actionCursor == 3) {
            if (D_800E1940_cardFile.slot[D_800E3946_cardSlot].room < 0) {
                goto bad;
            }

            Sound_PlaySE_800878D0(3);
            nextState = CARDMENU_STATE_NAME_ENTRY;
        } else if (D_8013AF7A_actionCursor == 4) {
            if (D_800E1940_cardFile.slot[D_800E3946_cardSlot].room < 0) {
                goto bad;
            }

            Sound_PlaySE_800878D0(3);
            nextState = CARDMENU_STATE_DELETE_CONFIRM;
        } else {
            return 0;
        }

        CardMenu_SetState_8013784C(nextState, 0);
        return 0;
bad:
        Sound_PlaySE_800878D0(0x30);
        return 0;
    }

    if (D_800E5548_padRepeat == PAD_UP) {
        Sound_PlaySE_800878D0(0);
        D_800E3940_card.slot--;
        if (D_800E3940_card.slot < 0) {
            D_800E3940_card.slot = 3;
        }
    } else if (D_800E5548_padRepeat == PAD_DOWN) {
        Sound_PlaySE_800878D0(0);
        D_800E3940_card.slot++;
        if (D_800E3940_card.slot >= 4) {
            D_800E3940_card.slot = 0;
        }
    }

    return 0;
}

s32 CardMenu_ConfirmPressed_8013A418(void) {
    if (D_8013AF8E_fadeState != 1) {
        return 0;
    }

    return (D_800E53E0_pad.changed & D_800E53E0_pad.held & (PAD_CIRCLE | PAD_CROSS)) != 0;
}

s32 CardMenu_CancelPressed_8013A454(void) {
    if (D_8013AF8E_fadeState != 1) {
        return 0;
    }

    return (D_800E53E0_pad.changed & D_800E53E0_pad.held & (PAD_TRIANGLE | PAD_SQUARE)) != 0;
}

// ---- Pictures, fades and models -------------------------------------------

// SetState also passes the slot's room as a second argument; it is not read.
s32 CardMenu_LoadSlotPicture_8013A490(s32 slotNo) {
    TRect4 rects;
    RECT rect2;
    u32 *p;
    u32 type;
    s32 idx;
    s32 pic;

    rects = D_8013ADC8_slotPictureRects;
    idx = (s16)slotNo;
    pic = CardMenu_SlotLastStage_801399FC(idx);
    pic = D_8013B01C_stagePicture[pic];
    rect2.x = 0x1C0;
    rect2.y = slotNo + 0xFC;
    rect2.w = 0x100;
    rect2.h = 1;

    p = &D_80170000_slotPictureTims[pic].id;
    if (*p == 0x10) {
        p++;
        type = *p & 0xF;
        switch (type) {
        case 2:
            LoadImage2(&rects.r[idx], p + 4);
            break;
        case 8:
        case 9:
            p++;
            LoadImage2(&rect2, p + 3);
            p += (*p >> 2);
            LoadImage2(&rects.r[idx], p + 3);
            break;
        default:
            printf(D_8013ADE8_strTimPmode, *p);
            break;
        }
    }

    return 0;
}

s32 CardMenu_UpdateFade_8013A64C(void) {
    s16 temp;

    switch (D_8013AF8E_fadeState) {
    case 0:
        CardMenu_DrawFade_8013A724();
        temp = D_8013AF90_fadeLevel - 1;
        D_8013AF90_fadeLevel = temp;

        if (temp < 0) {
            D_8013AF8E_fadeState = 1;
            D_8013AF90_fadeLevel = 0;
        }

        return 0;
    case 1:
        return 0;
    case 2:
        CardMenu_DrawFade_8013A724();
        temp = D_8013AF90_fadeLevel + 1;
        D_8013AF90_fadeLevel = temp;

        if (temp >= 0x1F) {
            D_8013AF8E_fadeState = 1;
            D_8013AF90_fadeLevel = 0;
            return -1;
        }

        return 0;
    }

    return 0;
}

s32 CardMenu_DrawFade_8013A724(void) {
    u8 *prim = (u8 *)D_800EC410_game.prim;
    s32 c = D_8013AF90_fadeLevel * 255 / 30;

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

void CardMenu_DrawModel_8013A81C(SVECTOR *pos, void *rot, DrawModelModel *model, s32 light) {
    MATRIX m;
    VECTOR scale;
    #ifdef APE_NATIVE
    Scratch *sp = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    Scratch *sp = (Scratch *)0x1F800000;
    #endif

    void *data = model->data;
    s32 count, i;
    CVECTOR *colors;
    #ifdef APE_NATIVE
    CVECTOR *dst = (CVECTOR *)(uintptr_t)psx_scratchpad;
    #else
    CVECTOR *dst = (CVECTOR *)0x1F800000;
    #endif

    sp->emitFlags = 0;
    sp->uvOffset = 0;
    sp->clutOffset = 0;
    Matrix_Identity_8004639C(&m);
    RotMatrix(rot, &m);
    scale = D_8013ADF8_modelScale;
    ScaleMatrix(&m, &scale);
    m.t[2] = pos->vz;
    m.t[0] = pos->vx;
    m.t[1] = pos->vy;
    CompMatrix(&D_800E7980_viewMatrix, &m, &m);
    RoomModel_Project_8001610C((RoomModel *)model, &m, (s32 *)&D_800E7DC0_projVerts);
    count = model->header->count;
    colors = model->colors;

    for (i = 0; i < count; i++) {
        gte_ldirv(light, 0, 0);
        gte_ldrgb(&colors[i]);
        gte_cc();
        gte_strgb(&dst[i]);
    }

    Model_EmitPrims_800180D8(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, data, &D_800E7DC0_projVerts);
}
