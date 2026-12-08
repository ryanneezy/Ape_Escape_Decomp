// level_select.c: the level select (mode 9), 0x80136000-0x801389AC, LevelSelect_ClearScreen_80136000 ..
// Unused_SinCosNudge_80138918 in address order (15 functions). One of the developers' original files, recovered
// from the link layout: it opens the overlay, at its load address; it runs to the end of the overlay's code, where
// the data begins. Every object starts 16-aligned here, so only 1 of its function starts
// could begin an object unseen (16-aligned, no padding before it); the rodata order ties it to the functions
// before, so it is one file as far as the layout shows. The file name is ours: no string in the overlay names a
// source file. It builds in 2 parts, because no single setting of this build reproduces the whole
// file: most of it with GCC 2.8.1 -O2 -G0 -mhard-float and gas; LevelSelect_ClearScreen_80136000: GCC 2.8.1 -O2 -G0
// with maspsx.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Model_EmitPrims_800180D8
#define DECLARES_SetDrawTPage
#define DECLARES_D_800EC060_roomGrid
#define DECLARES_D_800E7DC0_projVerts
#include "ctx.h"
#include "inline_n.h"
#include "tag24.h"
#include "game.h"
#include "pad.h"
#include "libgpu.h"
#include "ottag.h"
#include "sound.h"
#include "cd.h"
#include "scriptctl.h"
#include "roommodel.h"
#include "mem.h"
#include "matrix.h"
#include "card.h"
#include "hud.h"
#include "debug.h"
#include "libgte.h"
#include "libetc.h"
#include "room.h"
#include "player.h"

// Declared as taking p as void * and verts as MATRIX * (the definition takes union ModelPrims and void *): the
// shipped code in this file needs it.
void Model_EmitPrims_800180D8(void *ot, void *p, MATRIX *verts);

// Declared as taking p as void * (Sony's declaration in libgpu.h: void SetDrawTPage(DR_TPAGE *p, int dfe, int dtd, int
// tpage)): the shipped code in this file needs it.
extern void SetDrawTPage(void *, s32, s32, s32);

// Declared as `MATRIX D_800E7DC0_projVerts` (roommodel.h declares `s32 D_800E7DC0_projVerts[]`): the shipped code in
// this file needs it.
extern MATRIX D_800E7DC0_projVerts;

#define addPrim24MM(ot, prim) ({ u32 *_o = (u32 *)(ot); u32 _t = getaddr24(_o); setaddr24m(_o, PTOI(u32, prim) << 8); setaddr24m(prim, _t); })

#define addPrim24M(ot, prim) ({ u32 *_o = (u32 *)(ot); u32 _t = getaddr24(_o); setaddr24m(_o, PTOI(u32, prim) << 8); setaddr24(prim, _t); })

#define addPrim24Main(ot, prim) ({ u32 *_o = (u32 *)(ot); u32 _t = getaddr24(_o); setaddr24(_o, PTOI(u32, prim) << 8); setaddr24(prim, _t); })

#define addPrimX(ot, prim) ({ void *_o = (ot); u32 _t = getaddr24(_o); setaddr24m(_o, PTOI(u32, prim) << 8); setaddr24(prim, _t); })

#define PAD (D_800E53E0_pad.changed & D_800E53E0_pad.held)

typedef struct { u32 w[4]; } Unk16;

typedef struct { u8 d[0x20]; } MainModel;

typedef struct {
    u8 unk0;                            // index into the era table's roomIds of the level's first room: LevelSelect_Update enters it (game.room = roomIds[firstRoom])
    u8 firstRoom;                       // index into the era table's roomIds of the level's first room: LevelSelect_Update enters it (game.room = roomIds[firstRoom]); index into the era table's roomIds of the level's first room
} Pair;

typedef struct {
    Pair pairs[4];            // per-level pairs
    u8 pad;
} MainStructA;

typedef struct {
    s16 pad[150];
    s16 roomIds[24];                    // also read as arr
} Blob;

typedef struct {
    u8 pad0[0x1C];
    s32 fogColour;
    s32 unk20;
    s32 fogScale;
    s32 fogStart;
    s32 unk2C;
} RoomGridView;

typedef struct {
    u16 off;
    u8 type;
    u8 pad;
} Entry;

typedef struct {
    u8 tag[3], len;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    u16 uv0, clut;
    s16 x1, y1;
    u16 uv1, tpage;
    s16 x2, y2;
    u16 uv2, pad2;
    s16 x3, y3;
    u16 uv3, pad3;
} PolyFT4;

typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    s16 x, y;
    u8 u, v;
    u16 clut, w, h;
} Sprt;

typedef struct {
    u8 tag[3], len;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    u32 rgb1;
    s16 x1, y1;
} LineG2;

typedef struct {
    u8  pad_00[0x3C4];
    #ifdef APE_NATIVE
    s16 clutOffset;                     // scratchpad draw block ((uintptr_t)psx_scratchpad + 0x3C4)
    #else
    s16 clutOffset;                     // scratchpad draw block 0x1F8003C4
    #endif
    #ifdef APE_NATIVE
    s16 uvOffset;                       // scratchpad draw block ((uintptr_t)psx_scratchpad + 0x3C6)
    #else
    s16 uvOffset;                       // scratchpad draw block 0x1F8003C6
    #endif
    u8  pad_3C8[0x2C];
    #ifdef APE_NATIVE
    u8  emitFlags;                      // scratchpad draw block ((uintptr_t)psx_scratchpad + 0x3F4)
    #else
    u8  emitFlags;                      // scratchpad draw block 0x1F8003F4
    #endif
} Scratch;

typedef struct { u8 pad[0xE]; u16 count; } Header;

typedef struct { Header *header; CVECTOR *colors; void *data; } Model;

typedef struct {
    u8 unk0[0xE];
    // volatile: keeps the load as lhu + sll/sra instead of lh; needed for the byte match
    volatile u16 coinTotal;             // Info.coinTotal of Stage_GetInfo_80097DEC: coins in the level (level table byte 3; levels 0x18-0x1D summed)
} AllCoinsPad;

typedef struct {
    u8 tag[3], len;
    u32 mode;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x, y;
    u8 u, v;
    u16 clut, w, h;
} Packet;

typedef struct {
    u8 tag[3], len;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x, y;
} Dot;

// Declared as `RoomGridView D_800EC060_roomGrid` (roomgrid.h declares `RoomGrid D_800EC060_roomGrid`): the shipped code
// in this file needs it.
extern RoomGridView D_800EC060_roomGrid;

void LevelSelect_DrawStageModel_8013759C(SVECTOR *pos, void *rot, Model *model, s32 shade);
void LevelSelect_DrawModel_801376F0(SVECTOR *pos, void *rot, Model *model, s32 shade);
// Called through a cast where the bytes need it: calls that pass 4 arguments.
void LevelSelect_DrawEnvMapModel_80137848(SVECTOR *pos, void *rot, void *model);
s32 LevelSelect_Update_8013792C(void);
s32 LevelSelect_IsUnlocked_801382B4(s32 era, s32 level);
// Called through a cast where the bytes need it: calls that read an s32 return value.
void LevelSelect_ClearStatus_801383C8(s32 era, s32 level);
s32 LevelSelect_AllCoins_80138444(s32 era, s32 level);
void LevelSelect_LookAt_8013853C(SVECTOR *a, SVECTOR *b);
void LevelSelect_DrawText_801386DC(u8 *text);
u8 *LevelSelect_NthString_801387D8(u8 *p, s32 n);
s32 LevelSelect_TextWidth_80138808(u8 *str);

// ---- Main loop ------------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
// {0, 0, 384, 512}
RECT D_801389B0_clearRect = { 0, 0, 384, 512 };
// 16 bytes (words 0x4000, 0x4000, 0x4000, 0) copied by LevelSelect_Main_8013606C into a local it never reads
Unk16 D_801389B8 = { { 0x4000, 0x4000, 0x4000, 0 } };
ScriptCtl D_80139CD0_textCursor;
LoadEntry D_80139B80_loadList[] = {
    { 80, 2, 0x80146000 }, { 42, 1, 0x80154000 }, { 43, 0, 0x80154000 }, { 0, -1, 0 },
};
// set 0 by LevelSelect_Main_8013606C; nothing reads it
s32 D_80139BA0 = 0;
s32 D_80139BA4_selEra = 0;
s32 D_80139BA8_selRoom = 0;
s32 D_80139BAC_selStage = 0;
s32 D_80139BB0_selStageAngle = 0;
s32 D_80139BB4_slideX = 0;
s32 D_80139BB8_slidePhase = 0;
s32 D_80139BBC_menuState = 0;
s32 D_80139BC0_statusBlinkTimer = 0;
MainStructA D_801398F4_eraStages[] = {
    { { { 3, 0 }, { 1, 1 }, { 1, 2 }, { 3, 0 } }, 0 }, { { { 3, 0 }, { 5, 5 }, { 4, 9 }, { 4, 0 } }, 0 },
    { { { 1, 0 }, { 1, 0 }, { 0 }, { 0 } }, 0 }, { { { 3, 0 }, { 2, 2 }, { 2, 4 }, { 5, 0 } }, 0 },
    { { { 3, 0 }, { 1, 1 }, { 3, 4 }, { 3, 0 } }, 0 }, { { { 1, 0 }, { 1, 0 }, { 0 }, { 0 } }, 0 },
    { { { 3, 0 }, { 3, 3 }, { 5, 8 }, { 7, 0 } }, 0 }, { { { 3, 0 }, { 3, 3 }, { 7, 10 }, { 6, 0 } }, 0 },
    { { { 1, 0 }, { 18, 0 }, { 0 }, { 0 } }, 0 }, { { { 1, 0 }, { 1, 0 }, { 0 }, { 0 } }, 0 },
    { { { 1, 9 }, { 0 }, { 0 }, { 0 } }, 0 },
};
s8 D_80139958_stageNameIndex[][4] = {
    { 0, 1, 2, -1 }, { 3, 4, 5, -1 }, { 6, -1, -1, -1 }, { 7, 8, 9, -1 }, { 10, 11, 12, -1 }, { 13, -1, -1, -1 },
    { 14, 15, 16, -1 }, { 17, 18, 19, -1 }, { 20, -1, -1, -1 }, { 21, -1, -1, -1 }, { -1, -1, -1, -1 },
    { 21, -1, -1, -1 },
};
Blob D_80138A00_eraTable[] = {
    {
        {
            17741, 20307, 20314, 17225, 0, 0, 22337, 21071, 17484, 49, 0, 0, 18756, 20302, 16727, 49, 0, 0, 18756,
            20302, 16983, 49, 0, 0, 18756, 20302, 16983, 50, 0, 0, 18756, 20302, 16983, 51, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0,
        },
        { 1, 2, 3, 4, 5, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    },
    {
        {
            17731, 20302, 20314, 17225, 0, 0, 21834, 18254, 17740, 49, 0, 0, 21834, 18254, 17740, 50, 0, 0, 21834,
            18254, 17740, 51, 0, 0, 21834, 18254, 17740, 52, 0, 0, 21834, 18254, 17740, 53, 0, 0, 21842, 20041,
            16723, 49, 0, 0, 21842, 20041, 16723, 50, 0, 0, 21842, 20041, 16723, 51, 0, 0, 21842, 20041, 16723, 52,
            0, 0, 21842, 20041, 16979, 49, 0, 0, 21842, 20041, 16979, 50, 0, 0, 21842, 20041, 16979, 51, 0, 0,
            21842, 20041, 16979, 52, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0,
        },
        { 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    },
    {
        {
            21316, 16720, 17731, 49, 0, 0, 18756, 16717, 49, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        },
        { 19, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    },
    {
        {
            21072, 19785, 21577, 22089, 69, 0, 16715, 18249, 20033, 49, 0, 0, 16715, 18249, 20033, 50, 0, 0, 21843,
            17225, 21849, 49, 0, 0, 21843, 17225, 21849, 50, 0, 0, 20311, 19794, 19528, 49, 0, 0, 20311, 19794,
            19528, 50, 0, 0, 20311, 19794, 19528, 51, 0, 0, 20311, 19794, 19528, 52, 0, 0, 20311, 19794, 19528, 53,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        },
        { 20, 21, 22, 23, 24, 25, 26, 27, 28, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    },
    {
        {
            17225, 22341, 21071, 17484, 0, 0, 20051, 22351, 16729, 49, 0, 0, 20051, 22351, 16985, 49, 0, 0, 20051,
            22351, 16985, 50, 0, 0, 20051, 22351, 16985, 51, 0, 0, 20051, 22351, 17241, 49, 0, 0, 20051, 22351,
            17241, 50, 0, 0, 20051, 22351, 17241, 51, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        },
        { 29, 30, 31, 32, 33, 34, 35, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    },
    {
        {
            21316, 16720, 17731, 50, 0, 0, 18756, 16973, 49, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        },
        { 36, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    },
    {
        {
            21072, 18255, 17746, 21331, 0, 0, 18755, 18774, 16716, 49, 0, 0, 18755, 18774, 16716, 50, 0, 0, 18755,
            18774, 16716, 51, 0, 0, 18755, 18774, 16972, 49, 0, 0, 18755, 18774, 16972, 50, 0, 0, 18755, 18774,
            16972, 51, 0, 0, 18755, 18774, 16972, 52, 0, 0, 18755, 18774, 16972, 53, 0, 0, 16707, 21587, 17740, 49,
            0, 0, 16707, 21587, 17740, 50, 0, 0, 16707, 21587, 17740, 51, 0, 0, 16707, 21587, 17740, 52, 0, 0,
            16707, 21587, 17740, 53, 0, 0, 16707, 21587, 17740, 54, 0, 0, 16707, 21587, 17740, 55, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        },
        { 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, -2, 0, 0, 0, 0, 0, 0, 0, 0 },
    },
    {
        {
            20563, 17221, 20308, 82, 0, 0, 16717, 18499, 16713, 49, 0, 0, 16717, 18499, 16713, 50, 0, 0, 16717,
            18499, 16713, 51, 0, 0, 19536, 20033, 16980, 49, 0, 0, 19536, 20033, 16980, 50, 0, 0, 19536, 20033,
            16980, 51, 0, 0, 19536, 20033, 16980, 52, 0, 0, 19536, 20033, 16980, 53, 0, 0, 19536, 20033, 16980, 54,
            0, 0, 19536, 20033, 16980, 55, 0, 0, 21826, 19529, 16708, 49, 0, 0, 21826, 19529, 16708, 50, 0, 0,
            21826, 19529, 16708, 51, 0, 0, 21826, 19529, 16708, 52, 0, 0, 21826, 19529, 17220, 49, 0, 0, 21826,
            19529, 17220, 50, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        },
        { 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, -2, 0, 0, 0, 0, 0, 0, 0 },
    },
    {
        {
            19777, 16720, 19282, 0, 0, 0, 19777, 21333, 16709, 49, 0, 0, 19777, 21333, 16965, 49, 0, 0, 19777,
            21333, 17221, 49, 0, 0, 19777, 21333, 17477, 49, 0, 0, 19777, 21333, 17477, 50, 0, 0, 19777, 21333,
            17477, 51, 0, 0, 19777, 21333, 17477, 52, 0, 0, 19777, 21333, 17477, 53, 0, 0, 19777, 21333, 17733, 49,
            0, 0, 19777, 21333, 17989, 49, 0, 0, 19777, 21333, 17989, 50, 0, 0, 19777, 21333, 17989, 51, 0, 0,
            19777, 21333, 17989, 52, 0, 0, 19777, 21333, 17989, 53, 0, 0, 19777, 21333, 17989, 54, 0, 0, 19777,
            21333, 17989, 55, 0, 0, 19777, 21333, 17989, 56, 0, 0, 19777, 21333, 17989, 57, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        },
        { 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, -2, 0, 0, 0, 0, 0 },
    },
    {
        {
            22597, 21587, 18241, 69, 0, 0, 22597, 21587, 12615, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        },
        { 87, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    },
    {
        {
            21573, 67, 0, 0, 0, 0, 17747, 17740, 21571, 49, 0, 0, 17747, 17740, 21571, 51, 0, 0, 17747, 17740,
            21571, 52, 0, 0, 21844, 20308, 49, 0, 0, 0, 21844, 20308, 50, 0, 0, 0, 21844, 20308, 51, 0, 0, 0,
            21844, 20308, 52, 0, 0, 0, 21844, 20308, 53, 0, 0, 0, 21844, 20308, 54, 0, 0, 0, 21844, 20308, 55, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        },
        { 88, 90, 91, 92, 93, 94, 95, 96, 97, 98, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    },
};
u8 D_801399C8_stageNames[] = {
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
u8 D_80139BC4_cursorFlash = 8;
s32 D_80139BC8_lastRoom = 0;
u8 D_801389E8_debugTitle[] = "`4SELECT MENU ";
u8 D_801389F8_strFmtS[] = "%s";
u8 D_80139B08_eraTitles[] = {
    31, 65, 52, 55, 56, 66, 67, 62, 65, 56, 50, 255, 20, 65, 48, 0, 18, 52, 61, 62, 73, 62, 56, 50, 255, 20, 65,
    48, 0, 19, 56, 60, 52, 61, 66, 56, 62, 61, 0, 31, 65, 56, 60, 56, 67, 56, 69, 52, 255, 16, 54, 52, 0, 24, 50,
    52, 255, 48, 54, 52, 0, 19, 56, 60, 52, 61, 66, 56, 62, 61, 0, 33, 52, 50, 52, 61, 67, 255, 31, 48, 66, 67, 0,
    31, 65, 52, 66, 52, 61, 67, 139, 19, 48, 72, 0, 31, 65, 52, 66, 52, 61, 67, 139, 19, 48, 72, 255, 108, 0, 19,
    56, 60, 52, 61, 66, 56, 62, 61, 0, 0,
};
s8 D_80139988_unlockStages[] = {
    0, 1, 2, -1, 3, 4, 5, -1, 6, -1, -1, -1, 6, 8, 9, -1, 10, 11, 12, -1, 13, -1, -1, -1, 13, 15, 16, -1, 17, 20,
    21, -1, 22, -1, -1, -1, 24, -1, -1, -1, -1, -1, -1, -1,
};
s8 D_801399B4_finalGetStages[] = { 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 15, 16, 17, 20, 21, 22, 24, -1 };
u8 D_80139BD0_glyphWidths[] = {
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

// Run first by LevelSelect_Main_8013606C: Gfx_InitBuffers, ResetGraph(1), clear VRAM (0,0)-(384,512) to
// black with ClearImage, then DrawSync(0). (SDK names from psyq_names.json.)
int LevelSelect_ClearScreen_80136000(void)
{
    RECT rectangle = D_801389B0_clearRect;

    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    ClearImage(&rectangle, 0, 0, 0);
    DrawSync(0);
    return 0;
}

// The level select's main loop (game mode 9): resets memory and the screen, loads and binds the model pack at
// 0x80154000, restores the cursor from Game.selEra / selStage, then each update reads the pad, swaps buffers, draws
// the rotating room model and side models, the era's level models on a ring, badges, the level name and a band of
// random-brightness horizontal lines (y 0x20-0x5B), and calls LevelSelect_Update_8013792C until it returns a negative code, which is
// turned into the next Game.gameMode. Seen in game: LevelSelect_Update returns to 0x80137360, inside this loop.
s32 LevelSelect_Main_8013606C(void) {
    MATRIX m;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    SVECTOR stackPad;
    SVECTOR pos;
    SVECTOR rot;
    Unk16 unusedCopy;
    SVECTOR target;
    SVECTOR eye;
    SVECTOR target2;
    SVECTOR eye2;
    s32 sz0;
    s32 sz1;
    s32 speed;
    u8 *base;
    Entry *e;
    MainModel *models;
    MainModel *mp;
    s32 n;
    s32 i;
    s32 j;
    s32 k;
    s32 ang;
    s32 fp;

    s32 w;
    s32 h;
    s32 res;
    s32 ret;
    u8 *s;
    PolyFT4 *p;
    LineG2 *l;
    u32 *ot;
    u32 r;
    Sprt *sprt;
    s32 w2;
    s32 h2;
    PolyFT4 *p2;
    u32 *ot3;
    u32 *ot2;

    // unusedCopy is never read, but the original performs this copy; needed for the byte match
    unusedCopy = D_801389B8;
    Mem_Init_8008C0FC();
    LevelSelect_ClearScreen_80136000();
    D_80139CD0_textCursor.clut = 0x3F63;
    D_80139CD0_textCursor.tpage = 0x26;
    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    D_800EC410_game.bufIdx = 0;
    SetGeomScreen(0xA4);
    Light_SetMode_80015D78(0, 0, 0, 0);
    D_800EC060_roomGrid.fogScale = 0;
    D_800EC060_roomGrid.fogStart = 0x1000;
    D_800EC060_roomGrid.unk2C = 0x1000;
    D_800EC060_roomGrid.fogColour = 0;
    Room_ApplyFog_80032418();
    Load_StartList_80011194(D_80139B80_loadList);

    while (Load_Poll_800116C0() >= 0) {
        Cd_Manage_800125B8();
        VSync(2);
    }

    Vram_MoveList_80069148(0);
    base = (u8 *)PSX_RAM_PTR(0x80154000);
    n = *base;
    models = (MainModel *)Mem_Smalloc_8008C17C(n << 5);

    for (i = 1; i <= n; i++) {
        e = &((Entry *)base)[i];
        switch (e->type) {
        case 2:
            RoomModel_Bind_80015C54((RoomModel *)&models[i - 1], (RoomModelHdr *)(base + e->off * 4));
            break;
        case 1:
            Model_BindRigid_80015D30((struct GadgetModel *)&models[i - 1], (struct RigidModelHdr *)(base + e->off * 4));
            break;
        case 0xE:
            Vram_MoveList_80069148((struct VramMoveEntry *)(base + e->off * 4));
            break;
        }
    }

    // p is reloaded before use; this dead load is needed for the byte match (register allocation)
    p = (PolyFT4 *)D_800EC410_game.prim;
    ang = 0;
    speed = 0x10;
    fp = 0;
    D_80139BA0 = 0;
    D_80139BA8_selRoom = 0;
    D_80139BBC_menuState = 3;
    D_80139BA4_selEra = D_800F4410_gameHi.selEra;
    D_80139BAC_selStage = D_800F4410_gameHi.selStage;
    D_80139BB0_selStageAngle = -D_800F4410_gameHi.selStage << 9;
    D_800F4410_gameHi.debugText |= 2;
    Sound_StopSEResetVolume_80086248();
    Player_Init_8003274C();
    Matrix_Identity_8004639C(&D_800E7980_viewMatrix);

    while (1) {
        // Dead stores that never reach the output: they make loop.c hoist
        // %hi(D_800EC410_game) and &D_800EC410_game.buf[0].ot (from the pre-loop
        // D_800EC410_game pointer) ahead of D_800F4410_gameHi, which sets the original
        // preheader schedule and its v1 lo_sum. Needed for the byte match
        // (without them the lo_sum lands in v0).
        ot = (u32 *)(&D_800EC410_game);
        ot = D_800EC410_game.db[0].ot + i;
        Pad_Update_80013254(2);

        if ((s8)D_800F4410_gameHi.selAdvance != 0) {
            D_800F4410_gameHi.selAdvance = 0;
            (&D_800E53E0_pad)->repeat |= PAD_RIGHT;
        }

        Gfx_SwapBuffers_8005DF78();
        DebugText_Reset_8008C470();
        target.vy = 0;
        target.vx = 0;
        target.vz = 0xA40;
        eye.vz = 0;
        eye.vx = 0;
        eye.vy = 0;
        LevelSelect_LookAt_8013853C(&eye, &target);

        if (D_80139BBC_menuState != 1) {
            Vram_AnimateTextures_80069258();
            SetGeomScreen(0xA4);
            Matrix_Identity_8004639C(&m);
            RotMatrixZ(ang / 8, &m);
            RotMatrixY(ang / 8, &m);
            RotMatrixX(ang / 8, &m);
            RoomModel_Project_8001610C((RoomModel *)models, &m, (s32 *)&D_800E7DC0_projVerts);
            Model_DrawFlags7_8001A434(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF], &D_800E7DC0_projVerts, (RoomModel *)models);
            SetGeomScreen(0x520);
            pos.vx = -0x2EE;
            pos.vy = -0x1CC;
            pos.vz = 0x1EA0;
            rot.vx = 0;
            rot.vy = ang;
            rot.vz = 0;
            LevelSelect_DrawModel_801376F0(&pos, &rot, (Model *)&models[8], 0x1000);
            pos.vx = -0x2EE;
            pos.vy = -0x1CC;
            pos.vz = 0x1EA0;
            rot.vx = 0;
            rot.vy = 0;

            if (D_80139BB4_slideX == 0) {
                speed = Math_StepToward_800463C4(speed, 0x10, 0x20);
                ang += speed;
            } else {
                speed = Math_StepToward_800463C4(speed, 0xF0, 0x20);
                ang += speed;
            }

            rot.vz = ang;
            LevelSelect_DrawModel_801376F0(&pos, &rot, (Model *)&models[7], 0x1000);
            pos.vx = -0x2EE;
            pos.vy = -0x1CC;
            pos.vz = 0x1EA0;
            rot.vx = ang * 2;
            rot.vy = ang * 3;
            rot.vz = ang;
            ((void (*)(SVECTOR *, SVECTOR *, void *, s32))LevelSelect_DrawEnvMapModel_80137848)(&pos, &rot, &models[2], 0x1000);
            pos.vx = 0x2EE;
            pos.vy = -0x230;
            pos.vz = 0x1EA0;
            rot.vx = 0;
            rot.vy = -ang;
            rot.vz = 0;
            LevelSelect_DrawModel_801376F0(&pos, &rot, (Model *)&models[5], 0x1000);
            pos.vx = 0x2EE;
            pos.vy = -0x168;
            pos.vz = 0x1EA0;
            rot.vx = 0;
            rot.vy = -ang;
            rot.vz = 0;
            LevelSelect_DrawModel_801376F0(&pos, &rot, (Model *)&models[6], 0x1000);
            pos.vx = 0x2EE;
            pos.vy = -0x1CC;
            pos.vz = 0x1EA0;
            rot.vx = 0;
            rot.vy = ang;
            rot.vz = 0;
            LevelSelect_DrawModel_801376F0(&pos, &rot, (Model *)&models[4], 0x1000);
            SetGeomScreen(0xA4);

            if (D_80139BAC_selStage == 0 && D_80139BA4_selEra != 0 && D_80139BA4_selEra != 9) {
                pos.vx = -0x60C;
                pos.vy = 0x320;
                pos.vz = (rcos((&D_800EC410_game)->frame << 4) >> 4) + 0x800;
                rot.vx = 0;
                rot.vy = 0x800;
                rot.vz = 0;
                LevelSelect_DrawModel_801376F0(&pos, &rot, (Model *)&models[1], 0x1000);
            }

            if (D_80139BAC_selStage == D_801398F4_eraStages[D_80139BA4_selEra].pairs[0].unk0 - 1 && D_80139BA4_selEra < 10 && LevelSelect_IsUnlocked_801382B4(D_80139BA4_selEra + 1, 0)) {
                pos.vx = 0x60C;
                pos.vy = 0x320;
                pos.vz = (rcos((&D_800EC410_game)->frame << 4) >> 4) + 0x800;
                rot.vx = 0;
                rot.vy = 0;
                rot.vz = 0;
                LevelSelect_DrawModel_801376F0(&pos, &rot, (Model *)&models[1], 0x1000);
            }

            target2.vy = 0;
            target2.vx = 0;
            target2.vz = 0xA40;
            eye2.vz = 0;
            eye2.vx = 0;
            eye2.vy = fp;
            LevelSelect_LookAt_8013853C(&eye2, &target2);

            if (D_80139BA4_selEra == 7 && D_80139BAC_selStage == 2) {
                if (fp < -0x577) {
                    fp = -0x578;
                } else {
                    fp -= 0x32;
                }
            } else if (fp >= 0) {
                fp = 0;
            } else {
                fp += 0x32;
            }

            if (D_80139958_stageNameIndex[D_80139BA4_selEra][0] >= 0) {
                mp = &models[D_80139958_stageNameIndex[D_80139BA4_selEra][0] + 9];
            } else {
                mp = &models[4];
            }

            if (D_80139BB0_selStageAngle < (-D_80139BAC_selStage << 9) - 0x80) {
                D_80139BB0_selStageAngle += 0x80;
            } else if ((-D_80139BAC_selStage << 9) + 0x80 < D_80139BB0_selStageAngle) {
                D_80139BB0_selStageAngle -= 0x80;
            } else {
                D_80139BB0_selStageAngle = -D_80139BAC_selStage << 9;
            }

            for (i = 0; i < D_801398F4_eraStages[D_80139BA4_selEra].pairs[0].unk0; i++) {
                pos.vx = D_80139BB4_slideX + (rsin(D_80139BB0_selStageAngle + (i << 9)) >> 1);
                pos.vy = (rcos(D_80139BB0_selStageAngle + (i << 9)) >> 2) - 0x12C;
                pos.vz = 0xED8 - (rcos(D_80139BB0_selStageAngle + (i << 9)) >> 1);
                rot.vx = 0x80;
                rot.vy = -(u16)(&D_800EC410_game)->frame * 8;
                rot.vz = 0;
                LevelSelect_DrawStageModel_8013759C(&pos, &rot, (Model *)&mp[i], LevelSelect_IsUnlocked_801382B4(D_80139BA4_selEra, i) ? 0x1000 : 0x200);
                k = ((s32 (*)(s32, s32))LevelSelect_ClearStatus_801383C8)(D_80139BA4_selEra, i);
                if (k == 1 || (k == 2 && (((&D_800EC410_game)->frame / 15) & 1))) {
                    p = (PolyFT4 *)D_800EC410_game.prim;
                    pos.vz = 0;
                    pos.vx = 0;
                    pos.vy = -0x400;
                    ot2 = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
                    gte_ldv0(&pos);
                    gte_rtps();
                    setlen(p, 9);
                    p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
                    gte_stsxy(&pos);
                    gte_stsz(&sz0);

                    switch (k) {
                    case 1:
                        w = 0xE6A0 / sz0;
                        h = 0x6680 / sz0;
                        p->x0 = pos.vx - w;
                        p->y0 = pos.vy;
                        p->x1 = pos.vx + w;
                        p->y1 = pos.vy;
                        p->x2 = pos.vx - w;
                        p->y2 = pos.vy + h;
                        p->x3 = pos.vx + w;
                        p->y3 = pos.vy + h;
                        p->uv1 = 0x47;
                        p->uv2 = 0xF00;
                        p->uv3 = 0xF47;
                        p->uv0 = 0;
                        p->clut = 0x3763;
                        break;
                    case 2:
                        w = 0xE6A0 / sz0;
                        h = 0x6680 / sz0;
                        p->x0 = pos.vx - w;
                        p->y0 = pos.vy;
                        p->x1 = pos.vx + w;
                        p->y1 = pos.vy;
                        p->x2 = pos.vx - w;
                        p->y2 = pos.vy + h;
                        p->x3 = pos.vx + w;
                        p->y3 = pos.vy + h;
                        p->uv0 = 0x1000;
                        p->uv1 = 0x1047;
                        p->uv2 = 0x1F00;
                        p->uv3 = 0x1F47;
                        p->clut = 0x3763;
                        break;
                    }

                    p->tpage = 0x27;
                    addPrim24Main(ot2, p);
                    p++;
                    D_800EC410_game.prim = p;
                }

                if (LevelSelect_AllCoins_80138444(D_80139BA4_selEra, i)) {
                    p2 = (PolyFT4 *)D_800EC410_game.prim;
                    pos.vz = 0;
                    pos.vx = 0;
                    pos.vy = -0x200;
                    ot3 = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
                    gte_ldv0(&pos);
                    gte_rtps();
                    setlen(p2, 9);
                    p2->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
                    gte_stsxy(&pos);
                    gte_stsz(&sz1);
                    w2 = 0x6BA0 / sz1;
                    h2 = 0xC2C0 / sz1;
                    p2->x0 = pos.vx - w2;
                    p2->y0 = pos.vy;
                    p2->x1 = pos.vx + w2;
                    p2->y1 = pos.vy;
                    p2->x2 = pos.vx - w2;
                    p2->y2 = pos.vy + h2;
                    p2->x3 = pos.vx + w2;
                    p2->y3 = pos.vy + h2;
                    p2->uv0 = 0x6080;
                    p2->uv1 = 0x60A0;
                    p2->uv2 = 0x7F80;
                    p2->uv3 = 0x7FA0;
                    p2->clut = 0x7177;
                    p2->tpage = 0x3D;
                    addPrim24Main(ot3, p2);
                    p2++;
                    D_800EC410_game.prim = p2;
                }
            }

            i = D_80139958_stageNameIndex[D_80139BA4_selEra][D_80139BAC_selStage];
            if (i != -1) {
                s = LevelSelect_NthString_801387D8(D_801399C8_stageNames, i);
                w = LevelSelect_TextWidth_80138808(s);
                D_80139CD0_textCursor.x = 0xC0 - w / 2;
                D_80139CD0_textCursor.y = 0x40;
                D_80139CD0_textCursor.clut = 0x3F63;
                D_80139CD0_textCursor.ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
                LevelSelect_DrawText_801386DC(s);
            }

            switch (D_80139BB8_slidePhase) {
            case -1:
                D_80139BB4_slideX -= 0x320;
                if (D_80139BB4_slideX < -0x1F40) {
                    D_80139BAC_selStage = 0;
                    D_80139BB0_selStageAngle = 0;
                    D_80139BB4_slideX = 0x1F40;
                    D_80139BB8_slidePhase = -2;
                    D_80139BA4_selEra = (D_80139BA4_selEra + 1) % 11;
                }
                break;
            case -2:
                D_80139BB4_slideX -= 0x320;
                if (D_80139BB4_slideX < 0) {
                    D_80139BB4_slideX = 0;
                    D_80139BB8_slidePhase = 0;
                }
                break;
            case 1:
                D_80139BB4_slideX += 0x320;
                if (D_80139BB4_slideX > 0x1F40) {
                    D_80139BA4_selEra = (D_80139BA4_selEra + 10) % 11;
                    D_80139BAC_selStage = D_801398F4_eraStages[D_80139BA4_selEra].pairs[0].unk0 - 1;
                    D_80139BB4_slideX = -0x1F40;
                    D_80139BB8_slidePhase = 2;
                    D_80139BB0_selStageAngle = -D_80139BAC_selStage << 9;
                }
                break;
            case 2:
                D_80139BB4_slideX += 0x320;
                if (D_80139BB4_slideX > 0) {
                    D_80139BB4_slideX = 0;
                    D_80139BB8_slidePhase = 0;
                }
                break;
            }

            sprt = (Sprt *)D_800EC410_game.prim;
            sprt->mode = _get_mode(0, 1, getTPage(0, 0, 448, 0));
            setlen(sprt, 5);
            sprt->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
            sprt->x = 0xCA;
            sprt->y = 0xB4;
            sprt->u = 0x80;
            sprt->v = (((&D_800EC410_game)->frame >> 2) % 3 << 6) + 0x40;
            sprt->w = 0x80;
            sprt->h = 0x40;
            sprt->clut = 0x7F27;
            addPrim24MM(D_800EC410_game.ot, sprt);
            sprt++;
            sprt->mode = _get_mode(0, 1, getTPage(0, 0, 576, 256));
            sprt->x = 0xBC;
            sprt->v = 0xC0;
            sprt->w = 0xC0;
            setlen(sprt, 5);
            sprt->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
            sprt->y = 0xB4;
            sprt->u = 0;
            sprt->h = 0x40;
            sprt->clut = 0x7F67;
            addPrim24MM(D_800EC410_game.ot, sprt);
            sprt++;
            D_800EC410_game.prim = sprt;
            res = Room_Stage_80010CC0(D_80138A00_eraTable[D_80139BA4_selEra].roomIds[D_801398F4_eraStages[D_80139BA4_selEra].pairs[D_80139BAC_selStage].firstRoom]);
            #ifdef APE_NATIVE
            Stage_GetInfo_80097DEC(res, (void *)(uintptr_t)psx_scratchpad);
            #else
            Stage_GetInfo_80097DEC(res, (void *)0x1F800000);
            #endif
            #ifdef APE_NATIVE
            D_800F4410_gameHi.bestTime = *(s32 *)(uintptr_t)psx_scratchpad;
            #else
            D_800F4410_gameHi.bestTime = *(s32 *)0x1F800000;
            #endif

            if (((s32 (*)(s32, s32))LevelSelect_ClearStatus_801383C8)(D_80139BA4_selEra, D_80139BAC_selStage) == 2 && res != STAGE_FINAL_GET) {
                if (((*(u32 *)&D_80139BC0_statusBlinkTimer)++ >> 6) & 1) {
                    Sprt *sp;
                    sp = (Sprt *)D_800EC410_game.prim;
                    sp->mode = _get_mode(0, 1, getTPage(0, 1, 448, 0));
                    sp->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
                    sp->y = 0xAC;
                    sp->x = 0x10;
                    setlen(sp, 5);
                    sp->w = 0x80;
                    sp->h = 0x40;
                    sp->clut = 0x3623;
                    sp->u = 0;
                    sp->v = 0x40;
                    addPrim24M(D_800EC410_game.ot, sp);
                    sp++;
                    D_800EC410_game.prim = sp;
                } else {
                    Sprt *sp;
                    sp = (Sprt *)D_800EC410_game.prim;
                    sp->mode = _get_mode(0, 1, getTPage(0, 1, 448, 0));
                    sp->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
                    sp->x = 0x28;
                    sp->y = 0xBA;
                    sp->w = 0x48;
                    sp->h = 0x20;
                    sp->clut = 0x3023;
                    sp->u = 0x60;
                    setlen(sp, 5);
                    sp->v = 0x10;
                    addPrim24M(D_800EC410_game.ot, sp);
                    sp++;
                    D_800EC410_game.prim = sp;
                    Hud_DrawTime_8005F9A8(0x2C, 0xD4, D_800F4410_gameHi.bestTime);
                    Hud_DrawRankIcon_8005F6BC(0x18, 0xC4, D_800F4410_gameHi.bestTime, TimeAttack_RankTimes_80097F40(res));
                }
            }

            ot = &D_800EC410_game.db[D_800EC410_game.bufIdx].ot[1];
            l = (LineG2 *)D_800EC410_game.prim;

            for (j = 0x20; j < 0x5C; j++) {
                r = (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) & 0x7F00;
                *(u32 *)&l->r0 = 0;
                l->rgb1 = r;
                setlen(l, 4);
                l->code = (GPU_CODE_LINE_G2 | GPU_CODE_SEMI_TRANS);
                l->x0 = 0;
                l->y0 = j;
                l->x1 = 0xC0;
                l->y1 = j;
                addPrim24Main(ot, l);
                l++;
                *(u32 *)&l->r0 = r;
                l->rgb1 = 0;
                setlen(l, 4);
                l->code = (GPU_CODE_LINE_G2 | GPU_CODE_SEMI_TRANS);
                l->x0 = 0xC1;
                l->y0 = j;
                l->x1 = 0x180;
                l->y1 = j;
                addPrim24Main(ot, l);
                l++;
            }

            SetDrawTPage(l, 0, 1, 0);
            addPrim24Main(ot, l);
            D_800EC410_game.prim = (u8 *)l + sizeof(DR_TPAGE);
        }

        ret = LevelSelect_Update_8013792C();
        if (ret < 0) {
            break;
        }

        DrawSync(0);
        VSync(2);
        (&D_800EC410_game)->frame++;
        PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
        Cd_Manage_800125B8();
    }

    {
        u8 *str = LevelSelect_NthString_801387D8(D_801399C8_stageNames, D_80139958_stageNameIndex[D_80139BA4_selEra][D_80139BAC_selStage]);
        s32 c;
        for (c = 0; c < 0x10; c++) {
            D_800EC410_game.stageName[c] = str[c];
        }
    }

    DrawSync(0);
    VSync(0);

    switch (ret) {
    case -2:
        D_800EC410_game.gameMode = GAME_MODE_STAGE;
        break;
    case -1:
        D_800EC410_game.gameMode = GAME_MODE_BOOT;
        break;
    case -3:
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING_FIRST;
        break;
    case -4:
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING;
        break;
    case -8:
        D_800EC410_game.gameMode = GAME_MODE_TIME_ATTACK_BRIEFING;
        break;
    case -6:
        D_800EC410_game.gameMode = GAME_MODE_NEW_GADGET;
        break;
    case -7:
        D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
        break;
    }

    Save_StoreStageCursor_80095F2C();
    return 0;
}

// ---- Models ---------------------------------------------------------------

// Draws a lit model at `pos` with rotation `rot`; shade scales its vertex
// colours through the GTE (0x1000 = full; LevelSelect_Main passes 0x200 to DrawStageModel
// to dim locked levels, 0x1000 everywhere else). LevelSelect_DrawStageModel_8013759C and
// LevelSelect_DrawModel_801376F0 differ only in the byte written to scratchpad 0x1F8003F4
// (0 vs 1), the model emitters' flags byte (bit 1 is tested by every Model_Emit*).
void LevelSelect_DrawStageModel_8013759C(SVECTOR *pos, void *rot, Model *model, s32 shade) {
    MATRIX m;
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
    m.t[2] = pos->vz;
    m.t[0] = pos->vx;
    m.t[1] = pos->vy;
    RotMatrix(rot, &m);
    CompMatrix(&D_800E7980_viewMatrix, &m, &m);
    RoomModel_Project_8001610C((RoomModel *)model, &m, (s32 *)&D_800E7DC0_projVerts);
    count = model->header->count;
    colors = model->colors;

    for (i = 0; i < count; i++) {
        gte_ldirv(shade, 0, 0);
        gte_ldrgb(&colors[i]);
        gte_cc();
        gte_strgb(&dst[i]);
    }

    Model_EmitPrims_800180D8(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, data, &D_800E7DC0_projVerts);
}

// Draws a lit model at `pos` with rotation `rot`; shade scales its vertex
// colours through the GTE (0x1000 = full; LevelSelect_Main passes 0x200 to DrawStageModel
// to dim locked levels, 0x1000 everywhere else). LevelSelect_DrawStageModel_8013759C and
// LevelSelect_DrawModel_801376F0 differ only in the byte written to scratchpad 0x1F8003F4
// (0 vs 1), the model emitters' flags byte (bit 1 is tested by every Model_Emit*).
void LevelSelect_DrawModel_801376F0(SVECTOR *pos, void *rot, Model *model, s32 shade) {
    MATRIX m;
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

    sp->emitFlags = 1;
    sp->uvOffset = 0;
    sp->clutOffset = 0;
    Matrix_Identity_8004639C(&m);
    m.t[2] = pos->vz;
    m.t[0] = pos->vx;
    m.t[1] = pos->vy;
    RotMatrix(rot, &m);
    CompMatrix(&D_800E7980_viewMatrix, &m, &m);
    RoomModel_Project_8001610C((RoomModel *)model, &m, (s32 *)&D_800E7DC0_projVerts);
    count = model->header->count;
    colors = model->colors;

    for (i = 0; i < count; i++) {
        gte_ldirv(shade, 0, 0);
        gte_ldrgb(&colors[i]);
        gte_cc();
        gte_strgb(&dst[i]);
    }

    Model_EmitPrims_800180D8(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, data, &D_800E7DC0_projVerts);
}

// Like LevelSelect_DrawModel_801376F0 but draws through a different main-EXE path
// (Model_ProjectRigid_800161E0 / Model_DrawEnvMap_8001CE74); LevelSelect_Main draws models[2] with it.
void LevelSelect_DrawEnvMapModel_80137848(SVECTOR *pos, void *rot, void *model) {
    MATRIX m;
    #ifdef APE_NATIVE
    Scratch *sp = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    Scratch *sp = (Scratch *)0x1F800000;
    #endif

    sp->emitFlags = 1;
    sp->uvOffset = 0;
    sp->clutOffset = 0;
    Matrix_Identity_8004639C(&m);
    m.t[2] = pos->vz;
    m.t[0] = pos->vx;
    m.t[1] = pos->vy;
    RotMatrix(rot, &m);
    CompMatrix(&D_800E7980_viewMatrix, &m, &m);
    Model_ProjectRigid_800161E0(model, &m, (s32 *)&D_800E7DC0_projVerts);
    Model_EnvMapUVsRigid_80016D80(model);
    Model_DrawEnvMap_8001CE74(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, (struct ProjVertXY *)&D_800E7DC0_projVerts, model);
}

// D_80138A00_eraTable: 11 records of 0x15C bytes. From the data: char name[12]
// ("MESOZOIC", "CENOZOIC", ... "ETC"), then char rooms[24][12] (internal room
// names such as "JUNGLE1"), then s16 roomIds[24] at +0x12C, ended by -2.
// D_801398F4_eraStages: per era, byte 0 = number of levels, then {first room, room count}
// per level; pairs[k].firstRoom below is level k's first room.

// ---- Input ----------------------------------------------------------------

// Per-frame input and state step of the level select, called by the overlay's
// main loop (LevelSelect_Main_8013606C). Returns 0 to keep running, or a negative
// code that LevelSelect_Main_8013606C turns into the next game mode.
//
// D_80139BBC_menuState:
//   0  debug era picker: "SELECT MENU" and the 11 era codes printed in a 3x4
//      grid; d-pad moves, Start picks, L2+R2 exits (-1).
//   1  returns -2 once main's Load_Poll_800116C0 goes negative.
//      Nothing in this overlay sets 0 or 1: LevelSelect_Main_8013606C starts in state 3.
//   3  the level select: draws the era title (eras 0-9), then Triangle/Square back out
//      (-7), Circle/Cross pick the level (Start only when LevelSelect_EntryKind_80097798
//      returns 3, Time Attack, and the room is not 0x57), Left/Right step between
//      levels and past the ends change era, L1/R1 change era.
// Buttons use the standard PS1 pad bits (0x10 Triangle, 0x20 Circle, 0x40 Cross,
// 0x80 Square, 0x800 Start, 0x1000 Up, 0x2000 Right, 0x4000 Down, 0x8000 Left,
// 1 L2, 2 R2, 4 L1, 8 R1). D_800E5548_padRepeat is Pad.repeat: newly pressed plus d-pad auto-repeat.
// Menu sounds: Sound_PlaySE 0 = cursor move, 2 = debug pick, 3 = confirm,
// 1 = back, 0xB = era change. D_80139BB8_slidePhase / D_80139BB4_slideX drive the sideways
// slide when the era changes (LevelSelect_Main_8013606C animates it).
s32 LevelSelect_Update_8013792C(void) {
    s32 i;
    s32 t;
    s32 r;
    u8 *s;
    s32 idx;
    s32 u;

    switch (D_80139BBC_menuState) {
    case 0:
        if ((PAD & (PAD_L2 | PAD_R2)) == (PAD_L2 | PAD_R2)) {
            Sound_StopAndUnload_800870A8(SOUND_UNLOAD_ALL);
            return -1;
        }

        if (PAD & PAD_START) {
            Sound_PlaySE_800878D0(2);

            if (D_80139BA4_selEra < 0xB) {
                D_80139BBC_menuState = 3;
                D_80139BA8_selRoom = 0;
                D_80139BC8_lastRoom = 0;

                while (1) { // lastRoom ends on the era's last roomIds index; nothing reads it afterwards

                    if (D_80138A00_eraTable[D_80139BA4_selEra].roomIds[D_80139BC8_lastRoom] == -2) {
                        D_80139BC8_lastRoom--;
                        break;
                    }

                    D_80139BC8_lastRoom++;
                }
            }
        } else if (PAD & PAD_DOWN) {
            Sound_PlaySE_800878D0(0);
            D_80139BC4_cursorFlash = 8;
            D_80139BA4_selEra += 3;
            if (D_80139BA4_selEra >= 0xB) {
                D_80139BA4_selEra %= 3;
            }
        } else if (PAD & PAD_UP) {
            Sound_PlaySE_800878D0(0);
            D_80139BC4_cursorFlash = 8;
            D_80139BA4_selEra -= 3;
            if (D_80139BA4_selEra < 0) {
                D_80139BA4_selEra = (D_80139BA4_selEra + 3) % 3 + 9;
                if (D_80139BA4_selEra >= 0xB) {
                    D_80139BA4_selEra = (D_80139BA4_selEra - 9) + 6;
                }
            }
        } else if (PAD & (PAD_L1 | PAD_LEFT)) {
            Sound_PlaySE_800878D0(0);
            D_80139BC4_cursorFlash = 8;
            D_80139BA4_selEra = (D_80139BA4_selEra / 3) * 3 + (D_80139BA4_selEra + 2) % 3;
            if (D_80139BA4_selEra >= 0xB) {
                D_80139BA4_selEra = 0xA;
            }
        } else if (PAD & (PAD_R1 | PAD_RIGHT)) {
            Sound_PlaySE_800878D0(0);
            D_80139BC4_cursorFlash = 8;
            D_80139BA4_selEra = (D_80139BA4_selEra / 3) * 3 + (D_80139BA4_selEra + 4) % 3;
            if (D_80139BA4_selEra >= 0xB) {
                D_80139BA4_selEra = 0xA;
            }
        }
draw:
        DebugText_SetPos_8008C4A0(0x82, 0xA);
        DebugText_Printf_8008C7D0((s8 *)D_801389E8_debugTitle);

        for (i = 0; i < 0xB; i++) {
            if (i == D_80139BA4_selEra) {
                t = 5 - D_80139BC4_cursorFlash;
            } else {
                t = 0;
            }

            // u is never read; the assignment in the argument is needed for the byte match
            DebugText_SetPos_8008C4A0((i % 3) * 80 + (u = t / 2 + 0x82), (i / 3) * 15 + 0x1C);
            DebugText_Printf_8008C7D0((s8 *)D_801389F8_strFmtS, &D_80138A00_eraTable[i]);
        }

        setlen(D_800EC410_game.prim, 8);
        ((POLY_G4 *)D_800EC410_game.prim)->code = GPU_CODE_POLY_G4;
        ((POLY_G4 *)D_800EC410_game.prim)->code |= 2;
        ((POLY_G4 *)D_800EC410_game.prim)->x0 = (D_80139BA4_selEra % 3) * 80 + 0x7C;
        ((POLY_G4 *)D_800EC410_game.prim)->y0 = (D_80139BA4_selEra / 3) * 15 + 0x1E;
        ((POLY_G4 *)D_800EC410_game.prim)->x1 = (D_80139BA4_selEra % 3) * 80 + 0xBA;
        ((POLY_G4 *)D_800EC410_game.prim)->y1 = (D_80139BA4_selEra / 3) * 15 + 0x1E;
        ((POLY_G4 *)D_800EC410_game.prim)->x2 = (D_80139BA4_selEra % 3) * 80 + 0x7C;
        ((POLY_G4 *)D_800EC410_game.prim)->y2 = (D_80139BA4_selEra / 3) * 15 + 0x25;
        ((POLY_G4 *)D_800EC410_game.prim)->x3 = (D_80139BA4_selEra % 3) * 80 + 0xBA;
        ((POLY_G4 *)D_800EC410_game.prim)->y3 = (D_80139BA4_selEra / 3) * 15 + 0x25;
        ((POLY_G4 *)D_800EC410_game.prim)->r0 = 0xF5;
        ((POLY_G4 *)D_800EC410_game.prim)->g0 = 0xDC;
        ((POLY_G4 *)D_800EC410_game.prim)->b0 = 0xC8;
        ((POLY_G4 *)D_800EC410_game.prim)->r1 = 0xE6;
        ((POLY_G4 *)D_800EC410_game.prim)->g1 = 0x46;
        ((POLY_G4 *)D_800EC410_game.prim)->b1 = 0x28;
        ((POLY_G4 *)D_800EC410_game.prim)->r2 = 0xC4;
        ((POLY_G4 *)D_800EC410_game.prim)->g2 = 0x46;
        ((POLY_G4 *)D_800EC410_game.prim)->b2 = 0x3C;
        ((POLY_G4 *)D_800EC410_game.prim)->r3 = 0x5F;
        ((POLY_G4 *)D_800EC410_game.prim)->g3 = 0xA;
        ((POLY_G4 *)D_800EC410_game.prim)->b3 = 8;
        addPrimX(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800EC410_game.prim);
        D_800EC410_game.prim = D_800EC410_game.prim + sizeof(POLY_G4);
        D_80139BC4_cursorFlash >>= 1;
        break;
    case 1:
        if (Load_Poll_800116C0() < 0) {
            return -2;
        }
        break;
    case 3:
        if (D_80139BA4_selEra < 0xA) {
            s = LevelSelect_NthString_801387D8(D_80139B08_eraTitles, D_80139BA4_selEra);
            D_80139CD0_textCursor.x = 0xC0 - LevelSelect_TextWidth_80138808(s) / 2;
            D_80139CD0_textCursor.y = 0x2B;
            D_80139CD0_textCursor.clut = 0x3FA3;
            D_80139CD0_textCursor.ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
            LevelSelect_DrawText_801386DC(s);
        }

        if (D_80139BB8_slidePhase != 0) {
            break;
        }

        switch (D_800E5548_padRepeat) {
        case PAD_SQUARE:
        case PAD_TRIANGLE:
            Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);
            Sound_PlaySE_800878D0(1);
            return -7;
        case PAD_CIRCLE:
        case PAD_CROSS:
        case PAD_START:
            if (D_80139958_stageNameIndex[D_80139BA4_selEra][D_80139BAC_selStage] == -1) {
                break;
            }

            idx = D_801398F4_eraStages[D_80139BA4_selEra].pairs[D_80139BAC_selStage].firstRoom;
            // room id of the chosen level's first room
            D_800EC410_game.room = D_80138A00_eraTable[D_80139BA4_selEra].roomIds[idx];
            D_80139BA8_selRoom = idx; // an index into roomIds, not a room id; never read
            r = LevelSelect_EntryKind_80097798(D_80138A00_eraTable[D_80139BA4_selEra].roomIds[idx], D_800E53E0_pad.repeat);

            if (D_800E53E0_pad.repeat == PAD_START) {
                if (r != 3) {
                    break;
                }

                if (D_800EC410_game.room == ROOM_EXSTG1) {
                    break;
                }
            }

            Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);
            Sound_PlaySE_800878D0(3);
            // remembered cursor: LevelSelect_Main_8013606C restores it from the same
            // address (0x800F46E4 / 0x800F46E5) the next time it opens
            D_800EC410_game.selEra = D_80139BA4_selEra;
            D_800EC410_game.selStage = D_80139BAC_selStage;
            // kind 1 -> -4 (mode 0xA, the briefing; seen in game for Circle),
            // kind 3 -> -8 (mode 0x12, the Time Attack
            // briefing); both load bns.021800 (seen in game)
            if (r == 0) {
                return -3;
            }

            if (r == 2) {
                return -6;
            }

            if (r == 3) {
                return -8;
            }

            return -4;
        case PAD_RIGHT:
            if (D_801398F4_eraStages[D_80139BA4_selEra].pairs[0].unk0 > D_80139BAC_selStage + 1 && LevelSelect_IsUnlocked_801382B4(D_80139BA4_selEra, D_80139BAC_selStage + 1) != 0) {
                D_80139BC0_statusBlinkTimer = 0;
                D_80139BAC_selStage++;
                Sound_PlaySE_800878D0(0);
                break;
            }

            if (D_80139BA4_selEra < 9 && LevelSelect_IsUnlocked_801382B4(D_80139BA4_selEra + 1, 0) != 0) {
                D_80139BB8_slidePhase = -1;
                D_80139BB4_slideX = 0;
                D_80139BC0_statusBlinkTimer = 0;
                Sound_PlaySE_800878D0(0xB);
            }
            break;
        case PAD_LEFT:
            if (D_80139BAC_selStage > 0) {
                D_80139BAC_selStage--;
                D_80139BC0_statusBlinkTimer = 0;
                Sound_PlaySE_800878D0(0);
            } else if (D_80139BA4_selEra != 0) {
                D_80139BB4_slideX = 0;
                D_80139BB8_slidePhase = 1;
                D_80139BC0_statusBlinkTimer = 0;
                Sound_PlaySE_800878D0(0xB);
            }
            break;
        case PAD_L1:
            if (D_80139BA4_selEra != 0) {
                D_80139BB4_slideX = 0;
                D_80139BB8_slidePhase = 1;
                D_80139BC0_statusBlinkTimer = 0;
                Sound_PlaySE_800878D0(0xB);
            }
            break;
        case PAD_R1:
            if (D_80139BA4_selEra < 9 && LevelSelect_IsUnlocked_801382B4(D_80139BA4_selEra + 1, 0) != 0) {
                D_80139BB8_slidePhase = -1;
                D_80139BB4_slideX = 0;
                D_80139BC0_statusBlinkTimer = 0;
                Sound_PlaySE_800878D0(0xB);
            }
            break;
        case PAD_SELECT:
        case PAD_UP:
        case PAD_DOWN:
            break;
        }
        break;
    }

    return 0;
}

// D_80138A00_eraTable: 11 records of 0x15C bytes. From the data: char name[12]
// ("MESOZOIC", "CENOZOIC", ... "ETC"), then char rooms[24][12] (internal room
// names such as "JUNGLE1"), then s16 roomIds[24] at +0x12C, ended by -2.
// D_801398F4_eraStages: per era, byte 0 = number of levels, then {first room, room count}
// per level; pairs[k].firstRoom below is level k's first room.

// ---- Level status ---------------------------------------------------------

// Nonzero when level `level` of era `era` may be selected: its model is drawn
// full-bright (else dimmed), and Right / R1 only move onto unlocked levels.
s32 LevelSelect_IsUnlocked_801382B4(s32 era, s32 level) {
    s32 ret;
    s32 i;

    if (Room_Stage_80010CC0(D_80138A00_eraTable[era].roomIds[D_801398F4_eraStages[era].pairs[level].firstRoom]) == STAGE_ANCIENT_PLAIN) {
        return 1;
    }

    // D_80139988_unlockStages[era][level] / D_801399B4_finalGetStages hold level ids for main's
    // Save_StageStatus_80096660 (clear status, CLEAR_STATUS_*): eras 0-8 need the listed level's
    // status > 0; eras 9 and 10 need status 2 for every level in finalGetStages
    if (era < 9) {
        return Save_StageStatus_80096660(D_80139988_unlockStages[level + (era * 4)]) > 0;
    }

    ret = 1;
    i = 0;
    while (D_801399B4_finalGetStages[i] > 0) {
        if (Save_StageStatus_80096660(D_801399B4_finalGetStages[i]) < 2) {
            ret = 0;
            break;
        }

        i++;
    }

    return ret;
}

// Per-level clear status: main's Save_StageStatus_80096660 on the Room_Stage of the level's
// first room (CLEAR_STATUS_*, include/game.h: 1 cleared, 2 every monkey caught). LevelSelect_Main
// draws a badge above the level for 1 (texture v 0..0xF) and, blinking every 15 frames, for 2
// (v 0x10..0x1F); for the cursor level at 2 it also alternates two bottom-left sprites, one with
// the best time and rank icon. The badge is a steady 'Clear' for 1 and a blinking 'All Clear' for 2
// (seen in game).
// Declared void, but Save_StageStatus's v0 passes through and LevelSelect_Main reads it.
void LevelSelect_ClearStatus_801383C8(s32 era, s32 level) {
    Save_StageStatus_80096660(Room_Stage_80010CC0(D_80138A00_eraTable[era].roomIds[D_801398F4_eraStages[era].pairs[level].firstRoom]));
}

// Nonzero when the level's second badge is drawn: the yellow coin face (seen in the
// running game). Save_StageCoins_80098090(id) is compared with the coin total
// Stage_GetInfo_80097DEC wrote to the scratchpad, so it means every coin collected.
// Room_Stage_80010CC0 gives the level number of the level's first room; 7 and 14
// ("Buzz Attack Part 1/2" in the level names) test race flag bit 0x10 instead,
// and 30 never shows it.
s32 LevelSelect_AllCoins_80138444(s32 era, s32 level) {
    s32 id;

    id = Room_Stage_80010CC0(D_80138A00_eraTable[era].roomIds[D_801398F4_eraStages[era].pairs[level].firstRoom]);
    #ifdef APE_NATIVE
    Stage_GetInfo_80097DEC(id, (struct StageInfo *)(uintptr_t)psx_scratchpad);
    #else
    Stage_GetInfo_80097DEC(id, (struct StageInfo *)0x1F800000);
    #endif

    switch (id) {
    case STAGE_BUZZ_ATTACK_1:
        return Save_RaceFlags_80096590(ROOM_DIMA1) & RACE_FLAG_WON;
    case STAGE_BUZZ_ATTACK_2:
        return Save_RaceFlags_80096590(ROOM_DIMB1) & RACE_FLAG_WON;
    case STAGE_FINAL_GET:
        return 0;
    default:
        #ifdef APE_NATIVE
        return Save_StageCoins_80098090(id) == (s16)((AllCoinsPad *)(uintptr_t)psx_scratchpad)->coinTotal;
        #else
        return Save_StageCoins_80098090(id) == (s16)((AllCoinsPad *)0x1F800000)->coinTotal;
        #endif
    }
}

// ---- Camera, text and dots ------------------------------------------------

// Points the view matrix D_800E7980_viewMatrix from `a` towards `b`: yaw from the XZ
// direction, then pitch, with the translation set to -a and rotated into view
// space. Finally combined with D_800AF180_aspectMatrix (unknown).
void LevelSelect_LookAt_8013853C(SVECTOR *a, SVECTOR *b) {
    VECTOR dir;
    VECTOR nrm;
    s32 x1;
    s32 z1;
    s32 y;
    s32 len;

    D_800E7980_viewMatrix.t[0] = -a->vx;
    D_800E7980_viewMatrix.t[1] = -a->vy;
    D_800E7980_viewMatrix.t[2] = -a->vz;

    dir.vx = b->vx - a->vx;
    dir.vy = 0;
    dir.vz = b->vz - a->vz;
    if (dir.vx == 0 && dir.vz == 0) {
        dir.vz = 0x1000;
    }

    VectorNormal(&dir, &nrm);
    x1 = -nrm.vx;
    z1 = nrm.vz;
    dir.vy = b->vy - a->vy;
    VectorNormal(&dir, &nrm);
    y = nrm.vy;
    len = SquareRoot0(nrm.vz * nrm.vz + nrm.vx * nrm.vx);

    D_800E7980_viewMatrix.m[0][0] = z1;
    D_800E7980_viewMatrix.m[0][1] = 0;
    D_800E7980_viewMatrix.m[0][2] = x1;
    D_800E7980_viewMatrix.m[1][1] = len;
    D_800E7980_viewMatrix.m[2][1] = y;
    D_800E7980_viewMatrix.m[1][0] = (x1 * y) >> 12;
    D_800E7980_viewMatrix.m[1][2] = (-(y * z1)) >> 12;
    D_800E7980_viewMatrix.m[2][0] = (-(len * x1)) >> 12;
    D_800E7980_viewMatrix.m[2][2] = (len * z1) >> 12;

    ApplyMatrixLV(&D_800E7980_viewMatrix, (VECTOR *)D_800E7980_viewMatrix.t, (VECTOR *)D_800E7980_viewMatrix.t);
    CompMatrix(&D_800AF180_aspectMatrix, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
}

// Draws a NUL-terminated string at D_80139CD0_textCursor as 16x16 sprites from
// a font texture page: glyph c sits at u = (c & 15) * 16, v = c & 0xF0, and the
// pen advances by D_80139BD0_glyphWidths[c]. Strings in this overlay are stored
// as glyph indices, which read as ASCII after adding 0x31. Each glyph is
// nudged up by one pixel at random, giving a slight jitter.
void LevelSelect_DrawText_801386DC(u8 *text) {
    Packet *p = (Packet *)D_800EC414_gamePrim;
    u32 ch;

    while ((ch = *text) != 0) {
        u32 *ot;
        u32 random, mode;

        setlen(p, 5);
        mode = _get_mode(0, 1, D_80139CD0_textCursor.tpage);
        p->color.b[3] = 0x67;
        random = (D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1);
        p->mode = mode;
        p->x = D_80139CD0_textCursor.x;
        p->y = D_80139CD0_textCursor.y - ((random >> 8) & 1);
        p->u = (ch & 15) << 4;
        p->v = ch & 0xF0;
        p->clut = D_80139CD0_textCursor.clut;
        p->w = 16;
        p->h = 16;
        ot = D_80139CD0_textCursor.ot;
        addPrim24(ot, p);
        p++;
        D_80139CD0_textCursor.x += D_80139BD0_glyphWidths[ch];
        text++;
    }

    D_800EC414_gamePrim = p;
}

// Returns the n-th string (0-based) of a list of NUL-terminated strings
// stored back to back, e.g. D_801399C8_stageNames / D_80139B08_eraTitles.
u8 *LevelSelect_NthString_801387D8(u8 *p, s32 n) {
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

// Pixel width of a glyph string, using the same width table as DrawText.
s32 LevelSelect_TextWidth_80138808(u8 *str) {
    s32 total;

    total = 0;

    if (*str != 0) {
        do {
            total += D_80139BD0_glyphWidths[*str];
            str += 1;
        } while (*str != 0);
    }

    return total;
}

// Draws 300 white 1x1 tiles at positions from a 9-bit LCG (x, y in 0..511,
// the same sequence every call), at ot[4095]. Nothing in this overlay calls it.
void LevelSelect_DrawDots_80138848(void) {
    s32 state = 0, i = 0;
    Dot *p = (Dot *)D_800EC410_game.prim;
    OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    OtTag *ot = &buf->ot[4095];

    do {
        s32 x;

        state = (state * 87 + 1) & 511;
        x = state;
        state = (state * 87 + 1) & 511;
        p->color.w = 0xFFFFFF;
        setlen(p, 2);
        setcode(p, GPU_CODE_TILE_1);
        p->x = x;
        p->y = state;
        addPrim24(ot, p);
        p++;
        i++;
    } while (i < 300);

    (*(Dot **)&D_800EC414_gamePrim) = p;
}

// Returns (x + (rsin(a) >> 16), y + (rcos(a) >> 16)) packed as a DVECTOR, a = 32 x the distance
// from (x, y) to (0xC0, 0x80). rsin/rcos stay within +-4096, so each offset is 0 or -1. Nothing in this overlay calls it.
s32 Unused_SinCosNudge_80138918(s32 x, s32 y) {
    SVECTOR d;
    DVECTOR out;
    s32 ang;

    d.vx = 0xC0 - x;
    d.vy = 0x80 - y;
    d.vz = 0;
    ang = SquareRoot0(VectorNormalSS(&d, &d)) << 5;
    out.vx = x + (rsin(ang) >> 16);
    out.vy = y + (rcos(ang) >> 16);
    return *(s32 *)&out;
}
