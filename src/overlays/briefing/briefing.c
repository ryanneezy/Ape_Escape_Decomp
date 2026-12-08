// briefing.c: the briefing before a stage (modes 8/0xA/0x12/0x17), 0x80136000-0x8013AE30, Briefing_LookAt_80136000
// .. Briefing_DrawWireTunnel_8013AC58 in address order (34 functions). One of the developers' original files,
// recovered from the link layout: it opens the overlay, at its load address; it runs to the end of the overlay's
// code, where the data begins. Every object starts 16-aligned here, so only 5 of its
// function starts could begin an object unseen (16-aligned, no padding before them); none of them shows anything
// either way, so it is one file as far as the layout shows. The file name is ours: no string in the overlay names a
// source file. It builds in 2 parts, because no single setting of this build reproduces the whole
// file: most of it with GCC 2.8.1 -O2 -G0 -mhard-float and gas; Briefing_Screen_801375B4: GCC 2.8.1 -O2 -G0
// -mhard-float with maspsx.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_SetDrawMove
#define DECLARES_SetDrawStp
#define DECLARES_VectorNormalSS
#include "ctx.h"
#include "game.h"
#include "tag24.h"
#include "scriptctl.h"
#include "roomgrid.h"
#include "pad.h"
#include "roommodel.h"
#include "libgpu.h"
#include "scanline.h"
#include "ottag.h"
#include "sound.h"
#include "cd.h"
#include "zako.h"
#include "matrix.h"
#include "card.h"
#include "mem.h"
#include "hud.h"
#include "libgte.h"
#include "libetc.h"
#include "debug.h"
#include "player.h"
#include "collision.h"

// Declared as taking p as void * (Sony's declaration in libgpu.h: void SetDrawMove(DR_MOVE *p, RECT *rect, int x, int
// y)): the shipped code in this file needs it.
extern void SetDrawMove(void *, RECT *, s32, s32);

// Declared as taking p as void * (Sony's declaration in libgpu.h: void SetDrawStp(DR_STP *p, int pbw)): the shipped
// code in this file needs it.
extern void SetDrawStp(void *, s32);

// Declared as returning void and taking v0 as s16 * and v1 as void * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalSS(s16 *, void *);

#define TILE_HEAD(p) \
    (p)->b0 = 0; \
    (p)->g0 = 0; \
    (p)->r0 = 0; \
    setlen(p, 3); \
    (p)->code = 0x60

#define FMT(buf, N, M)                                  \
    do {                                                \
        s32 n_ = (N);                                   \
        s32 q_;                                         \
        s32 m_;                                         \
        q_ = n_ / 10;                                   \
        n_ = n_ % 10;                                   \
        buf[0] = q_ ? q_ + 0x6A : 0xFF;                 \
        buf[1] = n_ < 6 ? n_ + 0x6A : n_ + 0x74;        \
        m_ = (M);                                       \
        buf[2] = 0x8D;                                  \
        if (m_ >= 10) {                                 \
            q_ = m_ / 10;                               \
            m_ = m_ % 10;                               \
            buf[3] = q_ + 0x6A;                         \
            buf[4] = m_ < 6 ? m_ + 0x6A : m_ + 0x74;    \
            buf[5] = 0;                                 \
        } else {                                        \
            buf[3] = m_ < 6 ? m_ + 0x6A : m_ + 0x74;    \
            buf[4] = 0;                                 \
        }                                               \
    } while (0)

#define FMT2(buf, N, M)                                  \
    {                                                   \
        s32 n_ = (N);                                   \
        s32 q_;                                         \
        s32 m_;                                         \
        q_ = n_ / 10;                                   \
        n_ = n_ % 10;                                   \
        buf[0] = q_ ? q_ + 0x6A : 0xFF;                 \
        buf[1] = n_ < 6 ? n_ + 0x6A : n_ + 0x74;        \
        m_ = (M);                                       \
        buf[2] = 0x8D;                                  \
        if (m_ >= 10) {                                 \
            q_ = m_ / 10;                               \
            m_ = m_ % 10;                               \
            buf[3] = q_ + 0x6A;                         \
            buf[4] = m_ < 6 ? m_ + 0x6A : m_ + 0x74;    \
            buf[5] = 0;                                 \
        } else {                                        \
            buf[3] = m_ < 6 ? m_ + 0x6A : m_ + 0x74;    \
            buf[4] = 0;                                 \
        }                                               \
    }

#define ABS(x) ((x) < 0 ? -(x) : (x))

typedef struct {
    u8 tag[3], len;
    u32 rgbc;
    u32 xy;
    u32 wh;
} TileW;

typedef struct {
    DRAWENV draw;
    u8 disp[0x14];
    u32 ot[0x1001];
    u8 pad[4];
} ScreenDrawBuf;


typedef struct {
    s16 bronzeTime;                     // rank time [0] (Bronze)
    s16 silverTime;                     // rank time [1] (Silver)
    s16 goldTime;                       // rank time [2] (Gold)
    s16 ultraTime;                      // fourth time, the 'Ultra time'
} Range;

typedef struct {
    u8 pad0[4];
    s16 unk4;                           // text event 0's +4 field (Event.unk4 in Briefing_RunScript_801385B0); written here only, nothing in the briefing reads it
    u8 pad6[6];
    s16 unkC;                           // text event 1's +4 field (Event.unk4 in Briefing_RunScript_801385B0); written here only, nothing in the briefing reads it
    u8 padE[6];
    s16 unk14;                          // text event 2's +4 field (Event.unk4 in Briefing_RunScript_801385B0); written here only, nothing in the briefing reads it
    u8 pad16[8];
    s8 event3Type;                      // type of text event 3 (-1 = draw nothing)
} Cfg;

typedef struct Unk80154000 {
    u32 words[14];                      // the file's word table (low half = word offset of a section)
    u16 extraModelOfs;                  // low half of the file word table entry 14: word offset of the room model bound into D_800B4E24_roomModels[4]
} Unk80154000;

typedef struct {
    u8 unk00[0x34];
    u16 unk34;
} Struct80154000;

// ModelPlacement fields as this file use them:
//   model: index into Game.modelTable
//   rot: placement rotation, stored in RoomModel.rotOrMtx
//   x: placement x
//   y: placement y
//   z: placement z
typedef struct Event {
    u16 x;                              // text event x
    u16 y;                              // text event y
    u16 unk4;
    s8 type;                            // 0 = Briefing_DrawStageInfo, 2 = Briefing_DrawBanner (blinking), 1 = nothing
    s8 enabled;                         // 1 = drawn (script op 0xC0), 0 = skipped, negative ends the list
} Event;

typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    s16 x, y;
    u8 u, v;
    u16 clut;
    s16 w, h;
} TpSprt;

typedef struct {
    u8 pad0[4];
    s16 monkeysCaught;                  // monkeys caught in the level
    u8 pad6[2];
    s16 stageMonkeys;                   // monkeys in the level
    u8 padA[4];
    s16 coinTotal;                      // coins in the level (level table byte 3; Specter Land sums 0x18-0x1D)
    u8 buf[8];
} Scratch;

typedef struct {
    s16 message;                        // index into D_8013B4CC_messages; negative ends the list
    s16 x;                              // line x
    s16 y;                              // line y
} TriEntry;

typedef struct {
    u16 unk0;
    u16 unk2;
    u16 monkeysCaught;                  // monkeys caught in the level
    u16 monkeysToCatch;                 // monkeys required to clear (level table byte 2)
    u16 stageMonkeys;                   // monkeys in the level (Stage_MonkeyCount)
    u16 monkeysToCatchTimeAttack;       // Time Attack monkeys to catch (level table byte 4)
    u16 padC[2];
    u16 clearStatus;                    // CLEAR_STATUS_* of the level
    u16 pad12;
    u8 stage18[0x10];                   // second Stage_GetInfo_80097DEC record, filled for level 0x18 (first Specter Land level) on the CLEARED path
    u16 stage18Status;                  // clear status of level 0x18 (the +0x14 record's +0x10)
} DrawStageInfoScratch;

typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    u32 xy;
    u16 uv;
    u16 clut;
    u32 wh;
} DrawBannerTpSprt;

typedef struct {
    u8 tag[3], len;
    u32 mode;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x, y;
    u8 u, v;
    u16 clut, w, h;
} Packet;

typedef struct Vtx3 {
    u16 sx;                             // projected screen x
    u16 sy;                             // projected screen y
    u16 sz;                             // projected depth (low half of SZ)
    u16 unk6;
} Vtx3;

typedef struct {
    s16 x;
    s16 y;
    s32 rgb;                            // point colour (PolyG4 colour word)
} MeshPoint;

typedef struct Cell {
    s32 xy;                             // packed screen x/y
    union {
        u32 w;
        u8 b[4];
    } col;
} Cell;

typedef struct {
    u32 xy;
    u32 rgb;
} MESH_POINT;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s16 D_8013AF4C_boxWipe = 0;
RECT D_8013AE30_clearRect = { 0, 0, 384, 512 };
s32 D_8013AEE0_state = 0;
extern s32 D_8013BA20_scriptCtlExtraModel;
s8 D_8013B48C_stageNameIndex[] = {
    -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, -1, -1, 17, 18, 19, 19, 20, 20, 20, 20, 20, 20,
    21, -1, -1, -1, -1, -1, -1, -1, -1, 0,
};
// 22 names, NUL-terminated and back to back: Briefing_NthString_801361D8 counts NULs up to the index
// D_8013B48C_stageNameIndex gives (0 to 21).
u8 D_8013AF50_stageNames[] = {
    16, 61, 50, 56, 52, 61, 67, 255, 31, 59, 48, 56, 61, 0,
    33, 48, 56, 61, 56, 61, 54, 255, 27, 48, 58, 52, 0,
    19, 56, 61, 62, 66, 48, 68, 65, 255, 37, 48, 59, 59, 52, 72, 0,
    25, 68, 61, 54, 59, 52, 255, 33, 56, 69, 52, 65, 0,
    19, 48, 65, 58, 255, 33, 68, 56, 61, 66, 0,
    18, 65, 72, 63, 67, 56, 50, 255, 33, 52, 59, 56, 50, 66, 0,
    17, 68, 73, 73, 255, 16, 67, 67, 48, 50, 58, 255, 31, 48, 65, 67, 255, 107, 0,
    31, 65, 56, 60, 56, 67, 56, 69, 52, 255, 17, 52, 48, 50, 55, 0,
    31, 65, 56, 60, 56, 67, 56, 69, 52, 255, 30, 50, 52, 48, 61, 0,
    19, 52, 71, 67, 52, 65, 187, 66, 255, 24, 66, 59, 48, 61, 51, 0,
    21, 65, 62, 73, 52, 61, 255, 62, 50, 52, 48, 61, 0,
    24, 50, 56, 50, 59, 52, 255, 18, 48, 69, 52, 0,
    28, 62, 61, 58, 52, 72, 255, 23, 62, 67, 255, 34, 63, 65, 56, 61, 54, 66, 0,
    17, 68, 73, 73, 255, 16, 67, 67, 48, 50, 58, 255, 31, 48, 65, 67, 255, 108, 0,
    35, 65, 48, 61, 64, 68, 56, 59, 255, 35, 52, 60, 63, 59, 52, 0,
    35, 55, 52, 255, 22, 65, 52, 48, 67, 255, 38, 48, 59, 59, 0,
    35, 65, 56, 50, 58, 255, 18, 48, 66, 67, 59, 52, 0,
    36, 65, 49, 48, 61, 255, 18, 56, 67, 72, 0,
    34, 63, 52, 50, 67, 52, 65, 187, 66, 255, 21, 48, 50, 67, 62, 65, 72, 0,
    35, 37, 255, 35, 62, 70, 52, 65, 0,
    34, 63, 52, 50, 67, 52, 65, 255, 27, 48, 61, 51, 0,
    21, 56, 61, 48, 59, 255, 22, 52, 67, 0,
};
ScriptCtl D_8013B9D8_scriptCtl;
u8 D_8013B2B0_introScriptDefault[] = {
    64, 0, 188, 2, 0, 0, 0, 0, 1, 0, 128, 0, 0, 240, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 81, 0, 20, 1, 236, 254, 0, 0,
    80, 0, 4, 11, 240, 0, 236, 255, 192, 3, 192, 1, 15, 0, 0, 2, 0, 3, 64, 1, 255, 255, 128, 3, 171, 4, 192, 63,
};
u8 D_8013B2EC_introScriptKind2[] = {
    64, 0, 188, 2, 0, 0, 0, 0, 1, 0, 128, 0, 0, 240, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 81, 0, 20, 1, 236, 254, 0, 0,
    80, 0, 4, 11, 240, 0, 236, 255, 192, 3, 192, 1, 15, 0, 0, 2, 0, 3, 64, 1, 255, 255, 128, 3, 10, 5, 192, 63,
};
u8 D_8013B328_introScriptKind4[] = {
    64, 0, 188, 2, 0, 0, 0, 0, 1, 0, 128, 0, 0, 240, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 81, 0, 20, 1, 236, 254, 0, 0,
    80, 0, 4, 11, 240, 0, 236, 255, 192, 3, 192, 1, 15, 0, 0, 2, 0, 3, 64, 1, 255, 255, 128, 3, 8, 2, 192, 63,
};
u8 D_8013B364_introScriptKind5[] = {
    64, 0, 188, 2, 0, 0, 0, 0, 1, 0, 128, 0, 0, 240, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 81, 0, 20, 1, 236, 254, 0, 0,
    80, 0, 4, 11, 240, 0, 236, 255, 192, 3, 192, 1, 15, 0, 0, 2, 0, 3, 64, 1, 255, 255, 128, 3, 68, 2, 192, 63,
};
u8 D_8013B3A0_introScriptKind7[] = {
    64, 0, 188, 2, 0, 0, 0, 0, 1, 0, 128, 0, 0, 240, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 81, 0, 20, 1, 236, 254, 0, 0,
    80, 0, 4, 11, 240, 0, 236, 255, 192, 3, 192, 1, 15, 0, 0, 2, 0, 3, 64, 1, 255, 255, 128, 3, 58, 2, 192, 63,
};
u8 D_8013B3DC_introScriptKind10[] = {
    64, 0, 188, 2, 0, 0, 128, 255, 1, 0, 128, 0, 0, 240, 0, 0, 0, 4, 1, 0, 0, 0, 1, 0, 81, 0, 80, 1, 236, 254, 216,
    255, 80, 0, 64, 11, 240, 0, 88, 253, 192, 3, 192, 1, 15, 0, 0, 2, 0, 3, 64, 1, 255, 255, 128, 3, 138, 2, 83, 0,
    20, 1, 236, 254, 0, 0, 30, 0, 82, 0, 4, 11, 240, 0, 236, 255, 30, 0, 128, 3, 168, 2, 65, 0, 188, 2, 182, 255,
    64, 0, 1, 0, 129, 0, 0, 240, 0, 0, 0, 0, 1, 0, 1, 0, 1, 0, 65, 1, 1, 0, 128, 3, 185, 5, 192, 63,
};
u8 D_8013B450_introScriptPark[] = {
    64, 0, 0, 0, 192, 255, 0, 0, 1, 0, 128, 0, 0, 0, 0, 0, 0, 240, 1, 0, 0, 0, 1, 0, 81, 0, 0, 0, 181, 254, 242,
    253, 80, 0, 0, 0, 202, 254, 234, 255, 192, 3, 192, 1, 15, 0, 0, 2, 0, 3, 64, 1, 255, 255, 128, 3, 32, 3, 192,
    63,
};
// The intro's file list: entries 1 and 2 get the era offset n (picked by Room_Kind: 0/2/4/6/8/0xA/0xC) added to
// their file ids before it loads.
LoadEntry D_8013AF04_introLoadList[] = {
    { 81, 2, 0x80146000 }, { 54, 1, 0x80154000 }, { 55, 0, 0x80154000 }, { 0, -1, 0 },
};
extern s32 D_8013BA34_scriptCtlCounter;
s16 D_8013B4B4_introLoading = 1;
s16 D_8013B4B6_introWaitTimer = 0;
extern ScriptModel D_8013B730_models[];
u8 D_8013B090_script[] = {
    81, 0, 100, 0, 0, 255, 120, 254, 80, 0, 56, 255, 168, 255, 16, 4, 64, 0, 128, 0, 0, 0, 0, 0, 1, 0, 128, 0, 0,
    0, 0, 0, 0, 240, 1, 0, 0, 0, 1, 0, 128, 1, 2, 0, 192, 1, 20, 0, 0, 2, 64, 1, 3, 0, 192, 1, 30, 0, 0, 2, 192, 0,
    0, 0, 192, 0, 1, 0, 192, 0, 2, 0, 192, 0, 3, 0, 64, 1, 4, 0, 65, 0, 0, 255, 32, 0, 0, 1, 1, 0, 129, 0, 0, 0, 0,
    0, 0, 240, 1, 0, 1, 0, 3, 0, 192, 1, 1, 0, 0, 2, 129, 0, 0, 16, 0, 0, 0, 0, 60, 0, 192, 1, 60, 0, 0, 2, 129, 0,
    0, 0, 0, 0, 0, 16, 60, 0, 192, 1, 60, 0, 0, 2, 129, 0, 0, 240, 0, 0, 0, 0, 60, 0, 192, 1, 30, 0, 0, 2, 192, 63,
};
u8 D_8013B1D0_scriptRace[] = {
    81, 0, 204, 252, 0, 255, 236, 2, 80, 0, 76, 255, 8, 255, 8, 2, 64, 0, 0, 2, 0, 0, 0, 2, 1, 0, 128, 0, 0, 240,
    0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 65, 0, 0, 254, 0, 0, 0, 2, 1, 0, 129, 0, 0, 16, 0, 0, 0, 0, 1, 0, 1, 0, 1, 0,
    192, 1, 54, 0, 0, 2, 83, 0, 252, 3, 0, 255, 144, 255, 60, 0, 82, 0, 100, 0, 8, 255, 8, 2, 60, 0, 192, 1, 54, 0,
    0, 2, 192, 0, 0, 0, 192, 0, 1, 0, 192, 1, 30, 0, 0, 2, 192, 3, 64, 1, 1, 0, 192, 1, 150, 0, 0, 2, 64, 1, 2, 0,
    192, 1, 38, 0, 0, 2, 64, 1, 3, 0, 192, 1, 10, 0, 0, 2, 128, 0, 0, 0, 0, 0, 0, 240, 10, 0, 192, 1, 16, 0, 0, 2,
    64, 0, 32, 3, 0, 255, 0, 254, 10, 0, 65, 1, 1, 0, 192, 1, 38, 0, 0, 2, 65, 1, 2, 0, 192, 1, 10, 0, 0, 2, 129,
    0, 0, 16, 0, 0, 0, 240, 10, 0, 192, 1, 16, 0, 0, 2, 65, 0, 32, 3, 0, 255, 0, 254, 10, 0, 192, 1, 60, 0, 0, 2,
    192, 63, 0, 0,
};
u8 D_8013B130_scriptNotCleared[] = {
    81, 0, 100, 0, 0, 255, 120, 254, 80, 0, 56, 255, 168, 255, 16, 4, 64, 0, 128, 0, 0, 0, 0, 0, 1, 0, 128, 0, 0,
    0, 0, 0, 0, 240, 1, 0, 0, 0, 1, 0, 128, 1, 2, 0, 192, 1, 20, 0, 0, 2, 64, 1, 3, 0, 192, 1, 30, 0, 0, 2, 192, 0,
    0, 0, 192, 0, 1, 0, 192, 0, 2, 0, 192, 0, 3, 0, 64, 1, 4, 0, 65, 0, 0, 255, 192, 0, 0, 1, 1, 0, 129, 0, 0, 0,
    0, 0, 0, 240, 1, 0, 1, 0, 3, 0, 192, 1, 1, 0, 0, 2, 129, 0, 0, 16, 0, 0, 0, 0, 60, 0, 192, 1, 60, 0, 0, 2, 129,
    0, 0, 0, 0, 0, 0, 16, 60, 0, 192, 1, 60, 0, 0, 2, 129, 0, 0, 240, 0, 0, 0, 0, 60, 0, 192, 1, 30, 0, 0, 2, 192,
    63,
};
// The screen's file list: entries 0 and 2 get other file ids in some rooms before it loads.
LoadEntry D_8013AEE4_screenLoadList[] = {
    { 28, 2, 0x80146000 }, { 36, 1, 0x80154000 }, { 37, 0, 0x80154000 }, { 0, -1, 0 },
};
s16 D_8013B4BC_loading = 1;
s16 D_8013B4BE_waitTimer = 0;
#ifdef APE_NATIVE
#define D_8013AF24_textEvents      ((Event *)PSX_RAM_PTR(0x8013AF24))
#define D_8013AF24_textEvents_CFG  ((Cfg *)PSX_RAM_PTR(0x8013AF24))
#else
extern Event D_8013AF24_textEvents[];
#define D_8013AF24_textEvents_CFG  D_8013AF24_textEvents_CFG
#endif
extern u32 *D_8013BA08_scriptCtlCounterLimits;
s16 D_8013B4C8_blinkTimer = 0;
s16 D_8013B4C6_blinkRow = 0;
u16 D_8013B4C0_blinkX[] = { 224, 200, 230 };
u8 D_8013B4CC_messages[] = {
    18, 48, 63, 67, 68, 65, 52, 0, 60, 62, 61, 58, 52, 72, 66, 0, 60, 62, 61, 58, 52, 72, 66, 0, 65, 52, 60, 48,
    56, 61, 56, 61, 54, 0, 35, 55, 56, 66, 255, 66, 67, 48, 54, 52, 255, 55, 48, 66, 255, 49, 52, 52, 61, 0, 18,
    27, 20, 16, 33, 20, 19, 0, 60, 62, 65, 52, 255, 60, 62, 61, 58, 52, 72, 66, 0, 18, 30, 28, 31, 27, 20, 35, 20,
    19, 0, 17, 52, 48, 67, 255, 67, 55, 52, 255, 49, 52, 66, 67, 255, 67, 56, 60, 52, 126, 0, 139, 33, 36, 27, 20,
    139, 0, 21, 56, 65, 66, 67, 255, 67, 62, 255, 54, 62, 48, 59, 255, 70, 56, 61, 66, 172, 0, 22, 62, 255, 50, 48,
    67, 50, 55, 255, 34, 63, 52, 50, 67, 52, 65, 126, 0, 28, 62, 61, 58, 52, 72, 0, 34, 63, 52, 50, 67, 52, 65,
    255, 18, 62, 56, 61, 0, 0, 0,
};
TriEntry D_8013B608_linesRaceRule[] = { { 9, 60, 168 }, { 10, 60, 184 }, { -1, 0, 0 } };
TriEntry D_8013B5D2_linesCatchSpecter[] = {
    { 11, 96, 88 }, { -1, 0, 0 }, { -1, 0, 0 }, { -1, 0, 0 }, { -1, 0, 0 }, { -1, 0, 0 }, { 8, 32, 192 },
    { -1, 0, 0 }, { -1, 0, 0 },
};
TriEntry D_8013B58A_linesRemaining[] = { { 2, 116, 104 }, { 3, 200, 104 }, { -1, 0, 0 } };
TriEntry D_8013B578_linesCapture[] = { { 0, 48, 88 }, { 1, 192, 104 }, { -1, 0, 0 } };
TriEntry D_8013B5AE_linesCaptureMore[] = { { 0, 32, 88 }, { 6, 224, 104 }, { -1, 0, 0 } };
TriEntry D_8013B59C_linesCleared[] = { { 4, 64, 88 }, { 5, 160, 136 }, { -1, 0, 0 } };
TriEntry D_8013B5C0_linesCompleted[] = { { 4, 64, 88 }, { 7, 96, 136 }, { -1, 0, 0 } };
extern s16 D_8013B82A_model1Flags;
u8 D_8013B61C_glyphWidths[] = {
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
s32 D_8013B71C_countUp = 0;
s32 D_8013B720_jitterTimer = 90;
MeshPoint *D_8013BA38_swirlMesh;

static inline void addpDrawBackgroundImage(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpDrawIconRow(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpDrawBoxWipe(OtTag *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpIntroUpdate(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addp(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline u16 rnd(void) {
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    return D_800AE9D0_rand1 >> 8;
}

s32 Briefing_Intro_80136A1C(void);
s32 Briefing_IntroUpdate_80137198(void);
s32 Briefing_Screen_801375B4(void);
s32 Briefing_ScreenUpdate_80137C88(void);
void Briefing_BindExtraModel_801380DC(void);
void Briefing_SetCounterLimits_80138118(void);
s32 Briefing_LoadModels_80138138(s32 n);
void Briefing_RunScript_801385B0(void);
void Briefing_DrawStageInfo_80139248(void);
void Briefing_DrawBanner_80139508(void);
void Briefing_DrawText_80139660(u8 *text);
void Briefing_DrawBlackBackground_80139748(void);
void Briefing_DrawBigNumber_8013982C(s32 x, s32 y, s32 n);
void Briefing_UpdateModels_801399DC(ScriptModel *arr);
void Briefing_CopySplitRow_80139E44(s32 row);
void Briefing_ClampVertsY_80139F18(s32 mode, s32 count, s32 limit);
void Briefing_DrawOpenWipe_80139FF0(s32 x, s32 y);
void Briefing_DrawCloseWipe_8013A144(s32 x, s32 y);
void Briefing_DrawScanlines_8013A3F4(void);
void Briefing_InitSwirlMesh_8013A82C(void);
void Briefing_DrawSwirl_8013AB40(void);

// ---- Helpers --------------------------------------------------------------

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    POLY_FT4 *ft4;
    TILE *tile;
} PacketCursor;

void Briefing_LookAt_80136000(SVECTOR *eye, SVECTOR *target)
{
    VECTOR dir;
    VECTOR out;
    MATRIX scaleMtx;
    VECTOR scale;
    long a, b, c, r;

    D_800E7980_viewMatrix.t[0] = -eye->vx;
    D_800E7980_viewMatrix.t[1] = -eye->vy;
    D_800E7980_viewMatrix.t[2] = -eye->vz;

    dir.vx = target->vx - eye->vx;
    dir.vy = 0;
    dir.vz = target->vz - eye->vz;
    if (dir.vx == 0 && dir.vz == 0) {
        dir.vz = 0x1000;
    }

    VectorNormal(&dir, &out);
    a = -out.vx;
    c = out.vz;
    dir.vy = target->vy - eye->vy;
    VectorNormal(&dir, &out);
    b = out.vy;
    r = SquareRoot0(out.vz * out.vz + out.vx * out.vx);

    D_800E7980_viewMatrix.m[0][0] = c;
    D_800E7980_viewMatrix.m[0][1] = 0;
    D_800E7980_viewMatrix.m[0][2] = a;
    D_800E7980_viewMatrix.m[1][0] = (a * b) >> 12;
    D_800E7980_viewMatrix.m[1][1] = r;
    D_800E7980_viewMatrix.m[1][2] = -(b * c) >> 12;
    D_800E7980_viewMatrix.m[2][0] = -(r * a) >> 12;
    D_800E7980_viewMatrix.m[2][1] = b;
    D_800E7980_viewMatrix.m[2][2] = (r * c) >> 12;

    ApplyMatrixLV(&D_800E7980_viewMatrix, (VECTOR *)&D_800E7980_viewMatrix.t[0], (VECTOR *)&D_800E7980_viewMatrix.t[0]);
    CompMatrix(&D_800AF180_aspectMatrix, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);

    Matrix_Identity_8004639C(&scaleMtx);
    scale.vx = 0x2000;
    scale.vy = 0x2000;
    scale.vz = 0x2000;
    ScaleMatrixL(&scaleMtx, &scale);
    CompMatrix(&scaleMtx, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
}

// n-th string (0-based) of a list of NUL-terminated strings stored back to back.
u8 *Briefing_NthString_801361D8(u8 *p, s32 n) {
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

// ---- Background, icons and wipe -------------------------------------------

s32 Briefing_DrawBackgroundImage_80136208(void) {
    Game *g = &D_800EC410_game;
    u8 *p = (u8 *)g->prim;
    u8 *q;

    *(u32 *)&((SPRT *)p)->r0 = 0x808080;
    setlen(p, 4);
    ((SPRT *)p)->code = GPU_CODE_SPRT;
    ((SPRT *)p)->x0 = 0;
    ((SPRT *)p)->y0 = 0;
    ((SPRT *)p)->u0 = 0;
    ((SPRT *)p)->v0 = 0;
    ((SPRT *)p)->w = 0xFF;
    ((SPRT *)p)->h = 0xF0;
    ((SPRT *)p)->clut = 0x3C5C;
    { OtBuf *bb = (OtBuf *)g->db[0].ot; u32 *ot = &bb[g->bufIdx].ot[4095]; addPrim24(ot, p); }
    q = p + sizeof(SPRT); p = 0;
    setDrawTPage(q, 0, 1, getTPage(2, 0, 448, 0));
    { OtBuf *bb = (OtBuf *)g->db[0].ot; u32 *ot = &bb[g->bufIdx].ot[4095]; addPrim24(ot, q); }
    p = q + sizeof(DR_TPAGE); q = 0;
    *(u32 *)&((SPRT *)p)->r0 = 0x808080;
    setlen(p, 4);
    ((SPRT *)p)->code = GPU_CODE_SPRT;
    ((SPRT *)p)->x0 = 0xFF;
    ((SPRT *)p)->y0 = 0;
    ((SPRT *)p)->u0 = 0;
    ((SPRT *)p)->v0 = 0;
    ((SPRT *)p)->w = 0x80;
    ((SPRT *)p)->h = 0xF0;
    ((SPRT *)p)->clut = 0x3C5C;
    { OtBuf *bb = (OtBuf *)g->db[0].ot; u32 *ot = &bb[g->bufIdx].ot[4095]; addPrim24(ot, p); }
    q = p + sizeof(SPRT); p = 0;
    setDrawTPage(q, 0, 1, getTPage(2, 0, 704, 0));
    { OtBuf *bb = (OtBuf *)g->db[0].ot; u32 *ot = &bb[g->bufIdx].ot[4095]; addPrim24(ot, q); }
    p = q + sizeof(DR_TPAGE); q = 0;
    g->prim = p;
    return 0;
}

// Unreferenced: draws n 24x24 icons 16 px apart, the first k with u 0x80 and the rest with u 0xA0; the texture row flips between v 0 and v 0x20 on a 16-frame cycle (frame & 0xF >= 9).
s32 Briefing_DrawIconRow_80136394(s32 x, s32 y, s32 n, s16 k) {
    s32 i;
    POLY_FT4 *p;
    s32 y0;

    i = 0;
    p = (POLY_FT4 *)D_800EC410_game.prim;
    n = (s16)n;
    y0 = y;

    if (i < n) {
        y += 0x18;
        do {
        s32 xx = x + i * 16;
        *(u32 *)&p->r0 = 0x808080;
        setlen(p, 9);
        p->code = GPU_CODE_POLY_FT4;
        p->x0 = xx;
        p->y0 = y0;
        p->x1 = xx + 0x18;
        p->y1 = y0;
        p->x2 = xx;
        p->y2 = y;
        p->x3 = xx + 0x18;
        p->y3 = y;

        if ((D_800EC410_game.frame & 0xF) >= 9) {
            p->u0 = (i < k) ? 0x80 : 0xA0;
            p->v0 = 0x20;
            p->u1 = (i < k) ? 0xA0 : 0xC0;
            p->v1 = 0x20;
            p->u2 = (i < k) ? 0x80 : 0xA0;
            p->v2 = 0x40;
            p->u3 = (i < k) ? 0xA0 : 0xC0;
            p->v3 = 0x40;
        } else {
            p->u0 = (i < k) ? 0x80 : 0xA0;
            p->v0 = 0;
            p->u1 = (i < k) ? 0xA0 : 0xC0;
            p->v1 = 0;
            p->u2 = (i < k) ? 0x80 : 0xA0;
            p->v2 = 0x20;
            p->u3 = (i < k) ? 0xA0 : 0xC0;
            p->v3 = 0x20;
        }

        p->clut = 0x18B4;
        p->tpage = 0xD;
        {
            OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
            OtTag *ot = buf->ot;
            addpDrawIconRow(ot, p);
        }

        p++;
        } while (++i < n);
    }

    (*(POLY_FT4 **)&D_800EC414_gamePrim) = p;
    return 0;
}

s32 Briefing_DrawBoxWipe_80136588(s16 d) {
    s32 dir = d;
    TILE *p = (TILE *)D_800EC410_game.prim;
    s32 off;
    s32 q;

    off = (dir < 0) ? 0x100 : 0;
    TILE_HEAD(p);
    p->x0 = 0;
    p->w = 0x180;
    p->y0 = off + (D_8013AF4C_boxWipe + 0x6A);
    p->h = 0x88 - D_8013AF4C_boxWipe;
    {
        OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        OtTag *ot = buf->ot;
        addpDrawBoxWipe(ot, p);
    }

    p++;
    TILE_HEAD(p);
    p->x0 = 0;
    p->y0 = off;
    p->w = 0x180;
    p->h = 0x6A - D_8013AF4C_boxWipe;
    {
        OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        OtTag *ot = buf->ot;
        addpDrawBoxWipe(ot, p);
    }

    p++;
    TILE_HEAD(p);
    p->x0 = 0;
    p->y0 = off;
    p->h = 0x100;
    p->w = 0xC0 - (D_8013AF4C_boxWipe * 384) / 152;
    {
        OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        OtTag *ot = buf->ot;
        addpDrawBoxWipe(ot, p);
    }

    p++;
    TILE_HEAD(p);
    q = (D_8013AF4C_boxWipe * 384) / 152;
    p->y0 = off;
    p->h = 0x100;
    p->x0 = q + 0xC0;
    p->w = 0xC0 - q;
    {
        OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        OtTag *ot = buf->ot;
        addpDrawBoxWipe(ot, p);
    }

    p++;
    D_800EC410_game.prim = p;

    switch (dir) {
    case 0:
        D_8013AF4C_boxWipe = 0;
        break;
    case 1:
        D_8013AF4C_boxWipe += 2;
        if (D_8013AF4C_boxWipe >= 0x4D) {
            D_8013AF4C_boxWipe = 0x4C;
            return 1;
        }
        break;
    case -1:
        D_8013AF4C_boxWipe -= 2;
        if (D_8013AF4C_boxWipe < 0) {
            D_8013AF4C_boxWipe = 0;
            return -1;
        }
        break;
    }

    return 0;
}

// ---- Main loop, intro and the briefing screen -----------------------------

// Stage briefing before a stage (modes 8, 0xA, 0x12, 0x17; overlay bns.021800).
// Seen in game: 0xA "This stage has been COMPLETED" with monkeys and coin
// counts, 0x12 "TIME ATTACK! Capture N monkeys, Beat the best time", and mode 8
// after the NEW GAME intro (room 1). Mode 8 (first visit) first runs
// Briefing_Intro_80136A1C, then carries on as 0xA. Next mode: 0x12 -> 0x13 (time attack
// play), 0x17 -> 0x18 (Buzz Attack race), otherwise 0xB (normal play).
s32 Briefing_Main_8013683C(void) {
    RECT rect;
    s32 id;
    s8 c;
    u8 *src;
    u8 *dst;

    rect = D_8013AE30_clearRect;
    D_8013AEE0_state = 0;

    if (D_800EC410_game.gameMode == GAME_MODE_BRIEFING_FIRST) {
        Briefing_Intro_80136A1C(); // first visit only: an extra screen before the briefing
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING;
        D_8013AEE0_state = 0;
        D_8013BA20_scriptCtlExtraModel = 0;
    }

    if (D_800EC410_game.room == ROOM_JUNGLE1) {
        if (Save_ProgressByte_8009648C(0xB) != SAVE_PROGRESS_DONE) {
            ClearImage(&rect, 0, 0, 0);
            DrawSync(0);
            D_800EC410_game.gameMode = GAME_MODE_CUTSCENE;
            D_800EC410_game.cutscene = CUTSCENE_JUNGLE;
            return 0;
        }
    }

    Briefing_Screen_801375B4();

    if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK_BRIEFING) {
        D_800EC410_game.gameMode = GAME_MODE_TIME_ATTACK;
    } else if (D_800EC410_game.gameMode == GAME_MODE_RACE_BRIEFING) {
        D_800EC410_game.gameMode = GAME_MODE_RACE;
    } else {
        D_800EC410_game.gameMode = GAME_MODE_STAGE;
    }

    // copy the stage name into D_800EC410_game+0x8108 (the level select writes its
    // chosen level's name there too)
    id = Room_Stage_80010CC0(D_800EC410_game.room);
    c = D_8013B48C_stageNameIndex[id];
    if (c != -1) {
        src = Briefing_NthString_801361D8(D_8013AF50_stageNames, c);
        dst = D_800F4518_stageName;

        while (*src != 0) {
            *dst++ = *src++;
        }

        *dst = 0;
    }

    #ifdef APE_NATIVE
    Stage_GetInfo_80097DEC(id, (void *)(uintptr_t)psx_scratchpad);
    #else
    Stage_GetInfo_80097DEC(id, (void *)0x1F800000);
    #endif
    #ifdef APE_NATIVE
    D_800EC410_game.bestTime = *(s32 *)(uintptr_t)psx_scratchpad;
    #else
    D_800EC410_game.bestTime = *(s32 *)0x1F800000;
    #endif
    DrawSync(0);
    VSync(0);
    return 0;
}

// The mode-8 intro screen Briefing_Main runs before the briefing. On exit it sets this room's Room_Kind bit in
// D_800DFEB8_briefedEras (Save_SetEraBriefed_800965BC); LevelSelect_EntryKind_80097798 returns 0 only while that bit is clear and the
// room's level is D_800B38B0_briefingStageByKind[kind].
s32 Briefing_Intro_80136A1C(void) {
    RECT rect;
    s32 n;
    s32 k;

    rect = D_8013AE30_clearRect;
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    ClearImage(&rect, 0, 0, 0);
    SetGeomScreen(0x148);
    Light_SetMode_80015D78(0, 0, 0, 0);
    D_800EC060_roomGrid.fogScale = 0;
    D_800EC060_roomGrid.fogStart = 0x1000;
    D_800EC060_roomGrid.modelFarZ = 0x1000;
    DrawSync(0);
    Mem_Init_8008C0FC();
    D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B2B0_introScriptDefault;
    D_8013B9D8_scriptCtl.u.briefing.extraModel = 0;
    n = 0;

    switch (Room_Kind_80010CA4(D_800EC410_game.room)) {
    case STAGE_KIND_CENOZOIC:
        n = 2;
        D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B2EC_introScriptKind2;
        break;
    case STAGE_KIND_PRIMITIVE:
        n = 4;
        D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B328_introScriptKind4;
        break;
    case STAGE_KIND_ICEWORLD:
        n = 6;
        D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B364_introScriptKind5;
        break;
    case STAGE_KIND_PROGRESS:
        n = 8;
        D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B3A0_introScriptKind7;
        break;
    case STAGE_KIND_SPECTOR:
        n = 0xA;
        D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B3DC_introScriptKind10;
        break;
    case STAGE_KIND_AMPARK:
        n = 0xC;
        D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B450_introScriptPark;
        D_8013B9D8_scriptCtl.u.briefing.extraModel = 1;
        break;
    }

    D_8013AF04_introLoadList[1].file += n;
    D_8013AF04_introLoadList[2].file += n;
    Load_StartList_80011194(D_8013AF04_introLoadList);
    D_8013B9D8_scriptCtl.clut = 0x3FDF;
    D_8013B9D8_scriptCtl.tpage = 6;
    D_8013B9D8_scriptCtl.scale = 0x10;
    // DRAWENV isbg (0x18) and r0/g0/b0 (0x19-0x1B)
    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    D_800EC410_game.db[1].draw.r0 = 0;
    D_800EC410_game.db[0].draw.r0 = 0;
    D_800EC410_game.db[1].draw.g0 = 0;
    D_800EC410_game.db[0].draw.g0 = 0;
    D_800EC410_game.db[1].draw.b0 = 8;
    D_800EC410_game.db[0].draw.b0 = 8;

    while (1) {
        Pad_Update_80013254(0);
        Gfx_SwapBuffers_8005DF78();
        DebugText_Reset_8008C470();

// ScriptModel fields as Briefing_IntroUpdate_80137198, Briefing_ScreenUpdate_80137C88, Briefing_LoadModels_80138138 and Briefing_RunScript_801385B0 use them:
//   loopAnim: animation started when the current one ends; -1 holds
//   flags: bit 0 = active, bit 1 = half wireframe
//   dirToY: facing lerp destination y
//   dirToZ: facing lerp destination z
//   posToY: position lerp destination y
//   posToZ: position lerp destination z
// ScriptModel fields as Briefing_IntroUpdate_80137198, Briefing_ScreenUpdate_80137C88 and Briefing_UpdateModels_801399DC use them:
//   posY: position y
//   posZ: position z
//   dirY: facing direction y
//   dirZ: facing direction z
//   dirToY: facing lerp destination y
//   dirToZ: facing lerp destination z
//   posToY: position lerp destination y
//   posToZ: position lerp destination z
        if (Briefing_IntroUpdate_80137198() < 0) {
            break;
        }

        DrawSync(0);
        VSync(2);
        D_800EC410_game.frame++;

        if (D_8013AEE0_state == 1 || D_8013AEE0_state == 3) {
            k = D_8013B9D8_scriptCtl.wipePhase;
            if (k == SCRIPT_WIPE_START) {
                Briefing_DrawBlackBackground_80139748();
                PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
                PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
                D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_RUNNING;
                D_8013B9D8_scriptCtl.wipeBuf = D_800EC410_game.bufIdx;
            } else if (k == SCRIPT_WIPE_RUNNING) {
                D_800EC410_game.db[1].draw.isbg = 0;
                D_800EC410_game.db[0].draw.isbg = 0;
                PutDispEnv(&D_800EC410_game.db[D_8013B9D8_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_8013B9D8_scriptCtl.wipeBuf ^ 1)].draw);
            } else if (k == SCRIPT_WIPE_DONE) {
                PutDispEnv(&D_800EC410_game.db[D_8013B9D8_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_8013B9D8_scriptCtl.wipeBuf ^ 1)].draw);
                D_800EC410_game.db[1].draw.isbg = 1;
                D_800EC410_game.db[0].draw.isbg = 1;
                D_8013AEE0_state = k;
            }
        } else {
            PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
            PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        }

        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
        Cd_Manage_800125B8();
    }

    Save_SetEraBriefed_800965BC(D_800EC410_game.room);
    return 0;
}

void Briefing_AnimateFaceTexture_80136EAC(void) {
    RECT r;
    u8 *p;
    OtTag *ot;
    s32 t;
    s32 k;
    OtTagBuf *buf;

    p = (u8 *)D_800EC410_game.prim;
    t = D_8013BA34_scriptCtlCounter;
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    ot = &buf->ot[0xFFF];

    if (t == 4) {
        r.w = 0x10;
        r.h = 0x30;
        r.x = 0x1E0;
        r.y = 0x40;
        SetDrawMove(p, &r, 0x1C0, 0xD0);
        {
            u32 tt = getaddr24(ot);
            setaddr24m(ot, PTOI(u32, p)<< 8);
            setaddr24(p, tt);
        }

        p += sizeof(DR_MOVE);
        r.w = 0x10;
        r.h = 0x10;
        r.x = 0x1E0;
        r.y = 0x70;
        SetDrawMove(p, &r, 0x1E0, 0xC0);
        {
            u32 tt = getaddr24(ot);
            setaddr24m(ot, PTOI(u32, p)<< 8);
            setaddr24(p, tt);
        }

        p += sizeof(DR_MOVE);
        D_800EC410_game.prim = p;
        return;
    }

    k = 0;

    if ((u32)(t - 6) < 0x72A) {
        switch (t % 15) {
        case 0:
            k = 1;
            break;
        case 7:
            k = 2;
            break;
        }

        if (k != 0) {
            r.w = 0x10;
            r.h = 0x10;
            r.y = 0xC0;

            switch (k) {
            case 1:
                r.x = 0x1D0;
                break;
            case 2:
                r.x = 0x1E0;
                break;
            }

            SetDrawMove(p, &r, 0x1E0, 0x70);
            {
                u32 tt = getaddr24(ot);
                setaddr24m(ot, PTOI(u32, p)<< 8);
                setaddr24(p, tt);
            }

            p += sizeof(DR_MOVE);
        }

        k = 0;

        switch (t % 60) {
        case 7:
        case 13:
            k = 1;
            break;
        case 10:
            k = 2;
            break;
        case 16:
            k = 3;
            break;
        }

        if (k != 0) {
            r.w = 0x10;
            r.h = 0x30;
            r.y = 0xD0;

            switch (k) {
            case 1:
                r.x = 0x1D0;
                break;
            case 2:
                r.x = 0x1E0;
                break;
            case 3:
                r.x = 0x1C0;
                break;
            }

            SetDrawMove(p, &r, 0x1E0, 0x40);
            {
                u32 tt = getaddr24(ot);
                setaddr24m(ot, PTOI(u32, p)<< 8);
                setaddr24(p, tt);
            }

            p += sizeof(DR_MOVE);
        }
    }

    D_800EC414_gamePrim = p;
}

s32 Briefing_IntroUpdate_80137198(void) {
    s32 n;
    s32 x;
    s32 y;
    TileW *t;

    switch (D_8013AEE0_state) {
    case 0:
        if (D_8013B4B4_introLoading != 0 && Load_Poll_800116C0() < 0) {
            Sound_StopSEResetVolume_80086248();
            D_8013B4B4_introLoading = 0;
        }

        D_8013B4B6_introWaitTimer += 2;
        if (D_8013B4B6_introWaitTimer < 0x79) {
            return 0;
        }

        if (D_8013B4B4_introLoading != 0) {
            return 0;
        }

        D_8013B4B6_introWaitTimer = 0;

        if (Room_Kind_80010CA4(D_800EC410_game.room) == STAGE_KIND_SPECTOR) {
            n = 2;
        } else {
            n = 1;
        }

        Briefing_LoadModels_80138138(n);

        if (D_8013B9D8_scriptCtl.u.briefing.extraModel != 0) {
            Briefing_BindExtraModel_801380DC();
        }

        Briefing_SetCounterLimits_80138118();
        Briefing_RunScript_801385B0();
        Briefing_LookAt_80136000(&D_8013B9D8_scriptCtl.eye, &D_8013B9D8_scriptCtl.target);
        RoomModels_Draw_80016F54();
        Briefing_UpdateModels_801399DC(D_8013B730_models);
        D_8013AEE0_state = 1;
        D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_START;
        D_8013B9D8_scriptCtl.wipeStep = 0;
        Sound_PlaySE_800878D0(0xAC);
        return 0;
    case 1:
        y = D_8013B9D8_scriptCtl.wipeStep;
        if (y < 6) {
            x = y * 192 / 5;
            if (x > 0xC0) {
                x = 0xC0;
            }

            y = 2;
        } else {
            x = 0xC0;
            y = (y - 5) * 30;
            if (y > 0x80) {
                y = 0x80;
            }
        }

        Briefing_DrawOpenWipe_80139FF0(x, y);

        if (++D_8013B9D8_scriptCtl.wipeStep >= 11) {
            D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_DONE;
        }

        return 0;
    case 2:
#ifdef APE_NATIVE
        { static int _iwait = 0; if (++_iwait > 50) { _iwait = 0;
            Sound_PlaySE_800878D0(0xAD);
            D_8013B4B4_introLoading = 1;
            D_8013AEE0_state = 3;
            D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_START;
            D_8013B9D8_scriptCtl.wipeStep = 10;
            break;
        } }
#endif
        if ((D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) || (s16)*D_8013B9D8_scriptCtl.pc == 0x3FC0) {
            Sound_PlaySE_800878D0(0xAD);
            D_8013B4B4_introLoading = 1;
            D_8013AEE0_state = 3;
            D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_START;
            D_8013B9D8_scriptCtl.wipeStep = 10;
        }
        break;
    case 3:
        if (D_8013B9D8_scriptCtl.wipePhase < SCRIPT_WIPE_DONE) {
            y = D_8013B9D8_scriptCtl.wipeStep;
            if (y < 6) {
                x = y * 192 / 5;
                if (x > 0xC0) {
                    x = 0xC0;
                }

                y = 2;
            } else {
                x = 0xC0;
                y = (y - 5) * 30;
                if (y > 0x80) {
                    y = 0x80;
                }
            }

            Briefing_DrawCloseWipe_8013A144(x, y);
        }

        if (--D_8013B9D8_scriptCtl.wipeStep < 0) {
            Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);
            return -1;
        }

        return 0;
    }

    Briefing_RunScript_801385B0();
    Briefing_LookAt_80136000(&D_8013B9D8_scriptCtl.eye, &D_8013B9D8_scriptCtl.target);
    RoomModels_Draw_80016F54();
    Briefing_UpdateModels_801399DC(D_8013B730_models);

    if (Room_Kind_80010CA4(D_800EC410_game.room) == STAGE_KIND_SPECTOR) {
        Briefing_AnimateFaceTexture_80136EAC();
    }

    t = (TileW *)D_800EC410_game.prim;
    setlen(t, 3);
    t->rgbc = 0;
    setcode(t, GPU_CODE_TILE);
    t->xy = 0;
    t->wh = 0x1000180;
    { OtBuf *b = (OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot; addpIntroUpdate(&b->ot[4095], t); }
    t++;
    D_800EC410_game.prim = t;
    Briefing_DrawScanlines_8013A3F4();
    return 0;
}

// The briefing screen loop (Natalie, seen in game). Runs for every briefing
// mode; the game shows "This stage has been COMPLETED" with monkey and coin
// counts (mode 0xA), "TIME ATTACK! Capture N monkeys, Beat the best time"
// (0x12) and "-RULE- First to goal wins." (race). Per-frame work is
// Briefing_ScreenUpdate_80137C88.
s32 Briefing_Screen_801375B4(void) {
    RECT rect;
    s32 k;
    s32 j;
    s32 a;
    Range *r;
    s32 v;

    rect = D_8013AE30_clearRect;
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    ClearImage(&rect, 0, 0, 0);
    SetGeomScreen(0x148);
    Light_SetMode_80015D78(0, 0, 0, 0);
    D_800EC060_roomGrid.fogScale = 0;
    D_800EC060_roomGrid.fogStart = 0x1000;
    D_800EC060_roomGrid.modelFarZ = 0x1000;
    DrawSync(0);
    Mem_Init_8008C0FC();
    Briefing_InitSwirlMesh_8013A82C();

    switch (D_800EC410_game.room) {
    case ROOM_DIMA1:
    case ROOM_DIMB1:
        D_8013AEE4_screenLoadList[0].file = 0x1B;
        D_8013AEE4_screenLoadList[2].file = 0x26;
        D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B1D0_scriptRace;
        break;
    case ROOM_CASTLE1:
    case ROOM_BUILDA1:
    case ROOM_AMUSEA1:
    case ROOM_EXSTG1:
        if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK_BRIEFING || Save_StageStatus_80096660(Room_Stage_80010CC0(D_800EC410_game.room)) > 0) {
            D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B090_script;
        } else {
            D_8013AEE4_screenLoadList[2].file = 0x27;
            D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B130_scriptNotCleared;
        }
        break;
    default:
        D_8013B9D8_scriptCtl.pc = (u16 *)D_8013B090_script;
        break;
    }

    Load_StartList_80011194(D_8013AEE4_screenLoadList);
    D_800EC410_game.bufIdx = 0;
    D_8013B9D8_scriptCtl.clut = 0x1B;
    D_8013B9D8_scriptCtl.tpage = 0x26;
    D_8013B9D8_scriptCtl.scale = 0x10;
    D_8013B9D8_scriptCtl.counterFlags = 0;
    // DRAWENV isbg (0x18) and r0/g0/b0 (0x19-0x1B)
    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    D_800EC410_game.db[1].draw.r0 = 0;
    D_800EC410_game.db[0].draw.r0 = 0;
    D_800EC410_game.db[1].draw.g0 = 0;
    D_800EC410_game.db[0].draw.g0 = 0;
    D_800EC410_game.db[1].draw.b0 = 8;
    D_800EC410_game.db[0].draw.b0 = 8;
    D_800EC410_game.ultraTime = -1;

    if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK_BRIEFING) {
        a = Room_Stage_80010CC0(D_800EC410_game.room);
        r = (Range *)TimeAttack_RankTimes_80097F40(a);
        #ifdef APE_NATIVE
        Stage_GetInfo_80097DEC(a, (void *)(uintptr_t)psx_scratchpad);
        #else
        Stage_GetInfo_80097DEC(a, (void *)0x1F800000);
        #endif
        D_800EC410_game.nextRankTime = r->bronzeTime;
        #ifdef APE_NATIVE
        v = *(s32 *)(uintptr_t)psx_scratchpad;
        #else
        v = *(s32 *)0x1F800000;
        #endif
        if (v != -1) {
            if (r->goldTime >= v) {
                D_800EC410_game.nextRankTime = -1;
                D_800EC410_game.ultraTime = r->ultraTime;
            } else if (r->silverTime >= v) {
                D_800EC410_game.nextRankTime = r->goldTime;
            } else if (r->bronzeTime >= v) {
                D_800EC410_game.nextRankTime = r->silverTime;
            }
        }
    } else {
        D_800EC410_game.nextRankTime = -1;
    }
    while (1) {
        Pad_Update_80013254(0);
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
        Gfx_SwapBuffers_8005DF78();
        D_8013B9D8_scriptCtl.ot = &D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;
        D_800EC410_game.frame++;
        DebugText_Reset_8008C470();
        Player_SetEyeTexture_80067C68(0);

        if (Briefing_ScreenUpdate_80137C88() < 0) {
            break;
        }

        DrawSync(0);
        VSync(2);

        switch (D_8013AEE0_state) {
        case 1:
            k = D_8013B9D8_scriptCtl.wipePhase;
            if (k == SCRIPT_WIPE_START) {
                Briefing_DrawBlackBackground_80139748();
                PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
                PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
                D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_RUNNING;
                D_8013B9D8_scriptCtl.wipeBuf = D_800EC410_game.bufIdx;
            } else if (k == SCRIPT_WIPE_RUNNING) {
                D_800EC410_game.db[1].draw.isbg = 0;
                D_800EC410_game.db[0].draw.isbg = 0;
                PutDispEnv(&D_800EC410_game.db[D_8013B9D8_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_8013B9D8_scriptCtl.wipeBuf ^ 1)].draw);
            } else if (k == SCRIPT_WIPE_DONE) {
                PutDispEnv(&D_800EC410_game.db[D_8013B9D8_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_8013B9D8_scriptCtl.wipeBuf ^ 1)].draw);
                D_800EC410_game.db[1].draw.isbg = 1;
                D_800EC410_game.db[0].draw.isbg = 1;
                D_8013AEE0_state = k;
            }
            break;
        case 3:
            j = D_8013B9D8_scriptCtl.wipePhase;
            if (j == SCRIPT_WIPE_START) {
                PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
                PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
                D_800EC410_game.db[1].draw.isbg = 0;
                D_800EC410_game.db[0].draw.isbg = 0;
                D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_RUNNING;
                D_8013B9D8_scriptCtl.wipeBuf = D_800EC410_game.bufIdx;
            } else if (j == SCRIPT_WIPE_RUNNING) {
                PutDispEnv(&D_800EC410_game.db[D_8013B9D8_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_8013B9D8_scriptCtl.wipeBuf ^ 1)].draw);
            } else if (j == SCRIPT_WIPE_DONE) {
                PutDispEnv(&D_800EC410_game.db[D_8013B9D8_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_8013B9D8_scriptCtl.wipeBuf ^ 1)].draw);
            }
            break;
        default:
            PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
            PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
            break;
        }

        DrawOTag(&((ScreenDrawBuf *)((u8 *)&D_800EC410_game + D_800EC410_game.bufIdx * sizeof(ScreenDrawBuf)))->ot[0xFFF + 4]);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm);
        Cd_Manage_800125B8();
    }

    DrawSync(0);
    VSync(0);
    return 0;
}

s32 Briefing_ScreenUpdate_80137C88(void) {
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    SVECTOR sv;
    s32 x;
    s32 y;

    switch (D_8013AEE0_state) {
    case 0:
        if (D_8013B4BC_loading != 0 && Load_Poll_800116C0() < 0) {
            Sound_StopSEResetVolume_80086248();
            D_8013B4BC_loading = 0;
        }

        D_8013B4BE_waitTimer += 2;
        if (D_8013B4BE_waitTimer < 0x79) {
            return 0;
        }

        if (D_8013B4BC_loading != 0) {
            return 0;
        }

        D_8013B4BE_waitTimer = 0;
        Briefing_LoadModels_80138138(2);

        switch (D_800EC410_game.gameMode) {
        case GAME_MODE_STAGE:
            break;
        case GAME_MODE_TIME_ATTACK_BRIEFING:
            D_8013AF24_textEvents_CFG->unk4 = 3;
            break;
        case GAME_MODE_RACE_BRIEFING:
            D_8013AF24_textEvents_CFG->unk4 = 4;
            D_8013AF24_textEvents_CFG->unkC = 5;
            D_8013AF24_textEvents_CFG->unk14 = 6;
            D_8013AF24_textEvents_CFG->event3Type = -1;

            switch (D_800EC410_game.stage) {
            case STAGE_BUZZ_ATTACK_1:
                D_800EC410_game.selEra = 2;
                D_800EC410_game.selStage = 0;
                break;
            case STAGE_BUZZ_ATTACK_2:
                D_800EC410_game.selEra = 5;
                D_800EC410_game.selStage = 0;
                break;
            }
            break;
        }

        Briefing_RunScript_801385B0();
        Briefing_LookAt_80136000(&D_8013B9D8_scriptCtl.eye, &D_8013B9D8_scriptCtl.target);
        Briefing_UpdateModels_801399DC(D_8013B730_models);
        D_8013AEE0_state = 1;
        D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_START;
        D_8013B9D8_scriptCtl.wipeStep = 0;
        Sound_PlaySE_800878D0(0xAC);
        return 0;
    case 1:
        y = D_8013B9D8_scriptCtl.wipeStep;
        if (y < 6) {
            x = y * 192 / 5;
            if (x > 0xC0) {
                x = 0xC0;
            }

            y = 2;
        } else {
            x = 0xC0;
            y = (y - 5) * 30;
            if (y > 0x80) {
                y = 0x80;
            }
        }

        Briefing_DrawOpenWipe_80139FF0(x, y);

        if (++D_8013B9D8_scriptCtl.wipeStep >= 11) {
            D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_DONE;
        }

        return 0;
    case 2:
#ifdef APE_NATIVE
        { static int _bwait = 0; if (++_bwait > 50) { _bwait = 0;
            Sound_PlaySE_800878D0(0xAD);
            D_8013B4BC_loading = 2;
            D_8013AEE0_state = 3;
            D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_START;
            D_8013B9D8_scriptCtl.wipeStep = 10;
            break;
        } }
#endif
        if ((D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) || (s16)*D_8013B9D8_scriptCtl.pc == 0x3FC0) {
            Sound_PlaySE_800878D0(0xAD);
            D_8013B4BC_loading = 2;
            D_8013AEE0_state = 3;
            D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_START;
            D_8013B9D8_scriptCtl.wipeStep = 10;
        }
        break;
    case 3:
        if (D_8013B4BC_loading == 1 && Load_Poll_800116C0() < 0) {
            D_8013B4BC_loading = 0;
        }

        if (D_8013B9D8_scriptCtl.wipePhase < SCRIPT_WIPE_DONE) {
            y = D_8013B9D8_scriptCtl.wipeStep;
            if (y < 6) {
                x = y * 192 / 5;
                if (x > 0xC0) {
                    x = 0xC0;
                }

                y = 2;
            } else {
                x = 0xC0;
                y = (y - 5) * 30;
                if (y > 0x80) {
                    y = 0x80;
                }
            }

            Briefing_DrawCloseWipe_8013A144(x, y);

            if (--D_8013B9D8_scriptCtl.wipeStep < 0) {
                D_8013B9D8_scriptCtl.wipePhase = SCRIPT_WIPE_DONE;
                Load_StartTable_80011104(LOAD_FROM_ROOM, D_800EC410_game.room);
                D_8013B4BC_loading = 1;

                if (D_800EC410_game.room != ROOM_DIMA1 && D_800EC410_game.room != ROOM_DIMB1) {
                    Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);
                }
            }
        }

        if (D_8013B4BC_loading == 0) {
            D_8013B4BC_loading = 1;
            return -1;
        }

        return 0;
    }

    Briefing_RunScript_801385B0();
    Briefing_LookAt_80136000(&D_8013B9D8_scriptCtl.eye, &D_8013B9D8_scriptCtl.target);
    Briefing_UpdateModels_801399DC(D_8013B730_models);
    Briefing_DrawSwirl_8013AB40();
    return 0;
}

// ---- Models ---------------------------------------------------------------

void Briefing_BindExtraModel_801380DC(void) {
    Unk80154000 *s = (Unk80154000 *)PSX_RAM_PTR(0x80154000);

    RoomModel_Bind_80015C54(&D_800B4E24_roomModels[4], (RoomModelHdr *)&s->words[s->extraModelOfs]);
}

// Stores the 0x80154000 file's section at word 13 in D_8013BA08_scriptCtlCounterLimits; nothing else in the overlay reads it.
void Briefing_SetCounterLimits_80138118(void) {
    Struct80154000 *p = (Struct80154000 *)PSX_RAM_PTR(0x80154000);
    D_8013BA08_scriptCtlCounterLimits = (u32 *)(PTOI(u32, p)+ (p->unk34 << 2));
}

// ScriptModel fields as Briefing_LoadModels_80138138 uses them:
//   dirY: facing direction y
//   dirZ: facing direction z
//   loopAnim: animation started when the current one ends
//   flags: bit 0 active, bit 1 half wireframe
s32 Briefing_LoadModels_80138138(s32 n) {
    u32 *base = (u32 *)PSX_RAM_PTR(0x80154000);
    u32 *q;
    s32 i;
    RoomModel *nd;
    RoomModel *arr;

    D_800EC410_game.modelTable = base + (u16)base[11];
    D_800EC410_game.modelPlacements = (struct ModelPlacement *)(void *)(base + (u16)base[12] + 1);
    D_800EC410_game.modelCount = *(base + (u16)base[12]);
#ifdef APE_NATIVE
    {
        static struct RoomFileHdr s_briefingHdr = {0};
        D_800EC410_game.roomHeader = &s_briefingHdr;
    }
#endif
    Room_SetAreaBoxes_800433A0(0);
    // arr is never read; the extra temp changes register allocation, needed for the byte match
    D_800B4E24_roomModels = arr = (RoomModel *)Mem_Smalloc_8008C17C((D_800EC410_game.modelCount + 1) * ROOMMODEL_STRIDE);

    for (i = 0; i < D_800EC410_game.modelCount; i++) {
        D_800B4E24_roomModels[i].posX = D_800EC410_game.modelPlacements[i].x;
        D_800B4E24_roomModels[i].posZ = D_800EC410_game.modelPlacements[i].z;
        D_800B4E24_roomModels[i].posY = D_800EC410_game.modelPlacements[i].y;
        D_800B4E24_roomModels[i].areaMask = 0;
        RoomModel_Bind_80015C54(&D_800B4E24_roomModels[i], (RoomModelHdr *)((u32 *)D_800EC410_game.modelTable + (u16)((u32 *)D_800EC410_game.modelTable)[D_800EC410_game.modelPlacements[i].model + 1]));
        nd = (RoomModel *)((i * ROOMMODEL_STRIDE) + PTOI(u32, D_800B4E24_roomModels));
        nd->rotOrMtx = D_800EC410_game.modelPlacements[i].rot;
        nd->model->flags &= ~(ROOMMODEL_FRAME_BY_CODE | ROOMMODEL_BIND_NO_STEP | ROOMMODEL_BIND_HOLD_LAST);
        nd->areaMask = 0xFFFF;
    }

    for (i = 0; i < n; i++) {
        Model_Bind_80015AE0((SkinnedModel *)&D_8013B730_models[i], (u8 *)(base + (u16)base[i + 1]));
        q = (u32 *)(((u16)base[i + 6] << 2) + PTOI(u32, base));
        D_8013B730_models[i].animData = q + *q + 1;
        D_8013B730_models[i].anims = (AnimRange *)(base + (u16)base[i + 6] + 1);
        D_8013B730_models[i].animFrame = 0;
        D_8013B730_models[i].anim = 0;
        D_8013B730_models[i].loopAnim = 0;
        D_8013B730_models[i].flags = 0;
        D_8013B730_models[i].dirX = 0;
        D_8013B730_models[i].dirY = 0;
        D_8013B730_models[i].dirZ = -0x1000;
    }

    return 0;
}

// ---- Script ---------------------------------------------------------------

// Unreferenced: blinks a 56x13 sprite at one of three random rows (y 0x3C + 40*i), re-picked every 20-220 frames.
s32 Briefing_DrawBlinkSprite_80138370(void) {
    u8 *p;
    s32 k;
    s16 t;
    u16 r;

    if (D_8013B4C8_blinkTimer > 0) {
        t = D_8013B4C8_blinkTimer - 1;
        D_8013B4C8_blinkTimer = t;

        if (t % 10 >= 6) {
            return 0;
        }
    } else {
        r = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = r;
        D_8013B4C6_blinkRow = (r >> 8) % 3U;
        r = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = r;
        D_8013B4C8_blinkTimer = (((r >> 8) % 11U) + 1) * 20;
    }

    k = D_8013B4C6_blinkRow + 2;
    if (k >= 3) {
        k = D_8013B4C6_blinkRow - 1;
    }

    p = (u8 *)D_800EC410_game.prim;
    *(u32 *)&((SPRT *)p)->r0 = 0x808080;
    setlen(p, 4);
    ((SPRT *)p)->code = GPU_CODE_SPRT;
    ((SPRT *)p)->x0 = D_8013B4C0_blinkX[D_8013B4C6_blinkRow];
    ((SPRT *)p)->y0 = D_8013B4C6_blinkRow * 40 + 0x3C;
    ((SPRT *)p)->v0 = k * 13 - 0x50;
    ((SPRT *)p)->w = 0x38;
    ((SPRT *)p)->h = 0xD;
    ((SPRT *)p)->u0 = 0;
    ((SPRT *)p)->clut = 0x5B;
    {
        OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        OtTag *ot = buf->ot;
        addp(ot, p);
    }

    p += sizeof(SPRT);
    setDrawTPage(p, 0, 1, getTPage(0, 0, 832, 0));
    {
        OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        OtTag *ot = buf->ot;
        addp(ot, p);
    }

    D_800EC410_game.prim = p + sizeof(DR_TPAGE);
    return 0;
}

// Runs the u16 briefing script, steps the eye/target lerps, then draws the enabled events.
void Briefing_RunScript_801385B0(void) {
    ScriptCtl *s;
    u16 *pc;
    u16 op;
    s16 n;
    s32 k;
    s32 d;
    s32 v;
    Event *e;
    s32 w;
    s32 m;

    s = &D_8013B9D8_scriptCtl;
    pc = s->pc;

    if (s->counterFlags & SCRIPT_COUNTER_RUN) {
        v = s->counter;
        if (v < 0xFFFF) {
            v++;
        }

        s->counter = v;
        s->counterFlags |= SCRIPT_COUNTER_RELEASE;
    }
    while ((s16)*pc != 0x3FC0) {
        op = *pc;
        switch (op & 0x3FC0) {
        case 0x40:
            n = op & 0x3F;
            switch (n) {
            case 0:
            case 1:
            case 2:
            case 3:
            case 4:
                pc++;
                D_8013B730_models[n].posToX = *pc++;
                D_8013B730_models[n].posToY = *pc++;
                D_8013B730_models[n].posToZ = *pc++;
                D_8013B730_models[n].posSteps = *pc;
                break;
            case 17:
                pc++;
                D_8013B9D8_scriptCtl.eye.vx = *pc++;
                D_8013B9D8_scriptCtl.eye.vy = *pc++;
                D_8013B9D8_scriptCtl.eye.vz = *pc;
                break;
            case 16:
                pc++;
                D_8013B9D8_scriptCtl.target.vx = *pc++;
                D_8013B9D8_scriptCtl.target.vy = *pc++;
                D_8013B9D8_scriptCtl.target.vz = *pc;
                break;
            case 19:
                pc++;
                D_8013B9D8_scriptCtl.eyeToX = *pc++;
                D_8013B9D8_scriptCtl.eyeToY = *pc++;
                D_8013B9D8_scriptCtl.eyeToZ = *pc++;
                D_8013B9D8_scriptCtl.eyeSteps = *pc;
                break;
            case 18:
                pc++;
                D_8013B9D8_scriptCtl.targetToX = *pc++;
                D_8013B9D8_scriptCtl.targetToY = *pc++;
                D_8013B9D8_scriptCtl.targetToZ = *pc++;
                D_8013B9D8_scriptCtl.targetSteps = *pc;
                break;
            }
            break;
        case 0x80:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                D_8013B730_models[n].dirToX = *pc++;
                D_8013B730_models[n].dirToY = *pc++;
                D_8013B730_models[n].dirToZ = *pc++;
                D_8013B730_models[n].dirSteps = *pc;
            }
            break;
        case 0x0:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                D_8013B730_models[n].flags = *pc;
            }
            break;
        case 0x140:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                D_8013B730_models[n].loopAnim = *pc;
            }
            break;
        case 0x180:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                k = (s16)*pc;
                D_8013B730_models[n].anim = k;
                D_8013B730_models[n].animFrame = D_8013B730_models[n].anims[k].start;
                D_8013B730_models[n].loopAnim = k;
            }
            break;
        case 0x1C0:
            pc++;
            D_8013B9D8_scriptCtl.wait = (s16)*pc;
            break;
        case 0x200:
            if (D_8013B9D8_scriptCtl.wait != 0) {
                D_8013B9D8_scriptCtl.wait--;
                // goto done leaves the script loop from inside the switch; a flag or a copied tail changes the code; needed for the byte match
                goto done;
            }
            break;
        case 0xC0:
            pc++;
            D_8013AF24_textEvents[(s16)*pc].enabled = 1;
            break;
        case 0x240:
            D_8013B9D8_scriptCtl.loopPc = pc + 1;
            break;
        case 0x280:
            pc = D_8013B9D8_scriptCtl.loopPc;
            goto done;
        case 0x300:
            D_8013B9D8_scriptCtl.counterFlags = SCRIPT_COUNTER_RUN;
            break;
        case 0x340:
            if (!(D_8013B9D8_scriptCtl.counterFlags & SCRIPT_COUNTER_RELEASE)) {
                D_8013B9D8_scriptCtl.wait--;
                goto done;
            }
            break;
        case 0x380:
            if ((u32)D_8013B9D8_scriptCtl.counter < (s16)pc[1]) {
                goto done;
            }

            pc++;
            break;
        case 0x3C0:
            w = D_800EC410_game.room;
            if (w == ROOM_DIMA1 || w == ROOM_DIMB1) {
                Cd_PlayXA_80011F6C(0x28);
            } else {
                m = 0;

                switch (Room_Kind_80010CA4(w)) {
                case STAGE_KIND_CENOZOIC:
                    m = 1;
                    break;
                case STAGE_KIND_PRIMITIVE:
                    m = 2;
                    break;
                case STAGE_KIND_ICEWORLD:
                    m = 3;
                    break;
                case STAGE_KIND_PROGRESS:
                    m = 4;
                    break;
                case STAGE_KIND_SPECTOR:
                    m = 5;
                    break;
                case STAGE_KIND_AMPARK:
                    m = 6;
                    break;
                }

                Cd_PlayXA_80011F6C(m | 0x10);
            }
            break;
        }

        pc++;
    }
done:
    D_8013B9D8_scriptCtl.pc = pc;
    d = D_8013B9D8_scriptCtl.eyeSteps;
    if (d > 0) {
        s32 dx, dy, dz;
        dx = (D_8013B9D8_scriptCtl.eyeToX - D_8013B9D8_scriptCtl.eye.vx) / d;
        dy = (D_8013B9D8_scriptCtl.eyeToY - D_8013B9D8_scriptCtl.eye.vy) / d;
        dz = (D_8013B9D8_scriptCtl.eyeToZ - D_8013B9D8_scriptCtl.eye.vz) / d;
        D_8013B9D8_scriptCtl.eyeSteps = --d;
        D_8013B9D8_scriptCtl.eye.vx += dx;
        D_8013B9D8_scriptCtl.eye.vy += dy;
        D_8013B9D8_scriptCtl.eye.vz += dz;
    }

    d = D_8013B9D8_scriptCtl.targetSteps;
    if (d > 0) {
        s32 dx, dy, dz;
        dx = (D_8013B9D8_scriptCtl.targetToX - D_8013B9D8_scriptCtl.target.vx) / d;
        dy = (D_8013B9D8_scriptCtl.targetToY - D_8013B9D8_scriptCtl.target.vy) / d;
        dz = (D_8013B9D8_scriptCtl.targetToZ - D_8013B9D8_scriptCtl.target.vz) / d;
        D_8013B9D8_scriptCtl.targetSteps = --d;
        D_8013B9D8_scriptCtl.target.vx += dx;
        D_8013B9D8_scriptCtl.target.vy += dy;
        D_8013B9D8_scriptCtl.target.vz += dz;
    }

    for (e = D_8013AF24_textEvents; e->enabled >= 0; e++) {
#ifdef APE_NATIVE
        if ((u8 *)e >= (u8 *)D_8013AF24_textEvents + 0x54) break;
#endif
        if (e->enabled == 0) {
            continue;
        }

        D_8013B9D8_scriptCtl.x = e->x;
        D_8013B9D8_scriptCtl.y = e->y;

        switch (e->type) {
        case 0:
            Briefing_DrawStageInfo_80139248();
            break;
        case 1:
            break;
        case 2:
            if (D_800EC410_game.frame % 30 < 15) {
                Briefing_DrawBanner_80139508();

                if (D_800F4410_gameHi.room != ROOM_DIMA1 && D_800F4410_gameHi.room != ROOM_DIMB1 && D_800EC410_game.frame % 30 == 0) {
                    Sound_PlaySE_800878D0(0xAF);
                }
            }
            break;
        }
    }
}

// ---- Screen parts ---------------------------------------------------------

void Briefing_DrawCounts_80138E04(void) {
    #ifdef APE_NATIVE
    Scratch *sc = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    Scratch *sc = (Scratch *)0x1F800000;
    #endif
    TpSprt *p;
    u8 *buf;
    s16 n;

    n = sc->monkeysCaught;
    buf = sc->buf;
    FMT2(buf, n, sc->stageMonkeys);
    D_8013B9D8_scriptCtl.x = 0x40;
    D_8013B9D8_scriptCtl.y = 0xC8;
    Briefing_DrawText_80139660(buf);
    FMT(buf, Save_StageCoins_80098090(Room_Stage_80010CC0(D_800EC410_game.room)), sc->coinTotal);
    D_8013B9D8_scriptCtl.x = 0xB4;
    D_8013B9D8_scriptCtl.y = 0xC8;
    Briefing_DrawText_80139660(buf);
    p = (TpSprt *)D_800EC410_game.prim;
    setlen(p, 5);
    p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    p->mode = _get_mode(0, 1, getTPage(0, 1, 832, 256));
    p->x = 0x94;
    p->u = 0x80;
    p->y = 0xC0;
    p->v = 0x60;
    p->clut = 0x7177;
    p->w = 0x20;
    p->h = 0x20;
    addp(D_8013B9D8_scriptCtl.ot, p);
    p++;
    p->mode = _get_mode(0, 1, getTPage(0, 1, 960, 0));
    p->u = 0xA0;
    p->v = 0x40;
    setlen(p, 5);
    p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    p->x = 0x20;
    p->y = 0xC0;
    p->clut = 0x3A7F;
    p->w = 0x20;
    p->h = 0x20;
    addp(D_8013B9D8_scriptCtl.ot, p);
    p++;
    D_800EC410_game.prim = p;
}

// Draws up to `n` lines (at most 3), each {message index, x, y}; a negative index ends the
// list. Messages come from D_8013B4CC_messages: 0 "Capture", 1/2 "monkeys",
// 3 "remaining", 4 "This stage has been", 5 "CLEARED", 6 "more monkeys",
// 7 "COMPLETED", 8 "Beat the best time.", 9 "-RULE-", 10 "First to goal wins." (ending in glyph 0xAC,
// which is '.': the EXE's "Now Loading" ends in AC AC AC; 0x7E is '!'), 11 "Go catch Specter.", 12 "Monkey", 13 "Specter Coin".
void Briefing_DrawLines_8013912C(TriEntry *lines, s32 n) {
    if ((n > 0) && (lines[0].message >= 0)) {
        D_8013B9D8_scriptCtl.x = lines[0].x;
        D_8013B9D8_scriptCtl.y = lines[0].y;
        Briefing_DrawText_80139660(Briefing_NthString_801361D8(D_8013B4CC_messages, lines[0].message));

        if ((n >= 2) && (lines[1].message >= 0)) {
            D_8013B9D8_scriptCtl.x = lines[1].x;
            D_8013B9D8_scriptCtl.y = lines[1].y;
            Briefing_DrawText_80139660(Briefing_NthString_801361D8(D_8013B4CC_messages, lines[1].message));

            if ((n >= 3) && (lines[2].message >= 0)) {
                D_8013B9D8_scriptCtl.x = lines[2].x;
                D_8013B9D8_scriptCtl.y = lines[2].y;
                Briefing_DrawText_80139660(Briefing_NthString_801361D8(D_8013B4CC_messages, lines[2].message));
            }
        }
    }
}

void Briefing_DrawStageInfo_80139248(void) {
    DrawStageInfoScratch *sc;
    s32 lvl;
    s32 v;
    s32 r;
    s32 g;
    s32 x;
    TriEntry *q;
    u16 m;

    m = D_800EC410_game.room;
    if (m == ROOM_DIMA1 || m == ROOM_DIMB1) {
        Briefing_DrawLines_8013912C(D_8013B608_linesRaceRule, 3);
        return;
    }

    #ifdef APE_NATIVE
    sc = (DrawStageInfoScratch *)(uintptr_t)psx_scratchpad;
    #else
    sc = (DrawStageInfoScratch *)0x1F800000;
    #endif
    lvl = Room_Stage_80010CC0(m);
    Stage_GetInfo_80097DEC(lvl, (struct StageInfo *)sc);

    switch (D_800EC410_game.gameMode) {
    case GAME_MODE_BRIEFING:
        switch ((s16)sc->clearStatus) {
        case CLEAR_STATUS_NONE:
            if (lvl == 0x11 || (u32)(lvl - 0x16) < 9) {
                Briefing_DrawLines_8013912C(D_8013B5D2_linesCatchSpecter, 2);
            } else if ((s16)sc->monkeysCaught > 0) {
                v = (s16)sc->monkeysToCatch - (s16)sc->monkeysCaught;
                Briefing_DrawLines_8013912C(D_8013B58A_linesRemaining, 3);
                Briefing_DrawBigNumber_8013982C(0x30, 0x58, v);
            } else {
                v = (s16)sc->monkeysToCatch;
                Briefing_DrawLines_8013912C(D_8013B578_linesCapture, 3);
                Briefing_DrawBigNumber_8013982C(0x80, 0x58, v);
            }
            break;
        case CLEAR_STATUS_CLEARED:
            Stage_GetInfo_80097DEC(STAGE_SPECTER_LAND_A, (struct StageInfo *)sc->stage18);

            if ((s16)sc->stage18Status > CLEAR_STATUS_NONE) {
                v = (s16)sc->stageMonkeys - (s16)sc->monkeysCaught;
                Briefing_DrawLines_8013912C(D_8013B5AE_linesCaptureMore, 3);
                Briefing_DrawBigNumber_8013982C(0x90, 0x58, v);
            } else {
                Briefing_DrawLines_8013912C(D_8013B59C_linesCleared, 2);
                D_8013B82A_model1Flags = 0;
            }
            break;
        case CLEAR_STATUS_COMPLETED:
            Briefing_DrawLines_8013912C(D_8013B5C0_linesCompleted, 2);
            D_8013B82A_model1Flags = 0;
            break;
        }

        Briefing_DrawCounts_80138E04();
        break;
    case GAME_MODE_TIME_ATTACK_RESULTS:
        break;
    case GAME_MODE_TIME_ATTACK_BRIEFING:
        v = (s16)sc->monkeysToCatchTimeAttack;
        Briefing_DrawLines_8013912C(D_8013B578_linesCapture, 3);
        Briefing_DrawBigNumber_8013982C(0x80, 0x58, v);
        r = PTOI(s32, TimeAttack_RankTimes_80097F40(lvl));
        g = D_800EC410_game.nextRankTime;
        if (g != -1) {
            // the line tables are 3-entry rows back to back from D_8013B578_linesCapture; row 7 (0x8013B5F6) is
            // message 8, "Beat the best time". Reached from linesCapture: its own symbol changes the register
            // allocation; needed for the byte match
            q = &D_8013B578_linesCapture[7 * 3];
            Briefing_DrawLines_8013912C(q, 1);
            x = Font_StringWidth_800822C4(Briefing_NthString_801361D8(D_8013B4CC_messages, D_8013B578_linesCapture[7 * 3].message));
            Hud_DrawTime_8005F9A8(q->x + x + 0x18, 0xC0, g);
            Hud_DrawRankIcon_8005F6BC(q->x + x, 0xB8, g, (s16 *)r);
        }
        break;
    }
}

void Briefing_DrawBanner_80139508(void) {
    DrawBannerTpSprt *p = (DrawBannerTpSprt *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.ot;

    p->xy = 0x1E001E;

    switch (D_800EC410_game.room) {
    case ROOM_DIMA1:
        p->xy = 0x1E003E;
        setlen(p, 5);
        p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
        p->mode = _get_mode(0, 1, getTPage(0, 1, 640, 0));
        p->uv = 0;
        p->clut = 0x3C2B;
        p->wh = 0x3000C0;
        break;
    case ROOM_DIMB1:
        p->xy = 0x1E003E;
        setlen(p, 5);
        p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
        p->uv = 0x4000;
        p->mode = _get_mode(0, 1, getTPage(0, 1, 640, 0));
        p->clut = 0x3C6B;
        p->wh = 0x3000C0;
        break;
    default:
        setlen(p, 5);
        p->mode = _get_mode(0, 1, getTPage(0, 1, 704, 0));
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->wh = 0x200100;
        p->xy = 0x1E001E;

        switch (D_800EC410_game.gameMode) {
        case GAME_MODE_BRIEFING:
            p->uv = 0;
            p->clut = 0x3C37;
            break;
        case GAME_MODE_TIME_ATTACK_BRIEFING:
            p->uv = 0x2000;
            p->clut = 0x3637;
            break;
        }
        break;
    }

    addPrim24(ot, p);
    p++;
    (*(DrawBannerTpSprt **)&D_800EC414_gamePrim) = p;
}

// Draws a glyph string (letters = ASCII - 0x31) at D_8013B9D8_scriptCtl with
// the 16x16 font, advancing by D_8013B61C_glyphWidths.
void Briefing_DrawText_80139660(u8 *text) {
    Packet *p = (*(Packet **)&D_800EC414_gamePrim);
    s32 x = D_8013B9D8_scriptCtl.x, y = D_8013B9D8_scriptCtl.y;
    u32 ch;

    while ((ch = *text) != 0) {
        u32 *ot;

        p->color.w = 0x404040;
        setlen(p, 5);
        p->mode = _get_mode(0, 1, D_8013B9D8_scriptCtl.tpage);
        p->color.b[3] = 0x66;
        p->x = x;
        p->y = y;
        p->u = (ch & 15) << 4;
        p->v = ch & 0xF0;
        p->clut = D_8013B9D8_scriptCtl.clut;
        p->w = 16;
        p->h = 16;
        ot = D_8013B9D8_scriptCtl.ot;
        addPrim24(ot, p);
        p++;
        text++;
        x += D_8013B61C_glyphWidths[ch];
    }

    D_8013B9D8_scriptCtl.x = x;
    (*(Packet **)&D_800EC414_gamePrim) = p;
}

// Full-screen black tile at the back of the ordering table, plus a draw-mode
// packet from main's SetDrawStp.
void Briefing_DrawBlackBackground_80139748(void) {
    TILE *p = (TILE *)D_800EC410_game.prim;

    setlen(p, 3);
    *(u32 *)&p->r0 = 0;
    p->code = GPU_CODE_TILE;
    p->x0 = 0;
    p->y0 = 0;
    p->w = 0x180;
    p->h = 0x100;
    {
        OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        OtTag *ot = &buf->ot[4095];
        u32 t = getaddr24(ot);
        setaddr24(ot, PTOI(u32, p)<< 8);
        setaddr24(p, t);
    }

    p++;
    SetDrawStp(p, 1);
    {
        OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        OtTag *ot = &buf->ot[4095];
        u32 t = getaddr24(ot);
        setaddr24(ot, PTOI(u32, p)<< 8);
        setaddr24(p, t);
    }

    D_800EC410_game.prim = (u8 *)p + sizeof(DR_STP);
}

void Briefing_DrawBigNumber_8013982C(s32 x, s32 y, s32 n) {
    TpSprt *p;
    u32 *ot;
    s32 d;
    s32 q;

    if (D_8013B71C_countUp >> 1 < n) {
        n = D_8013B71C_countUp >> 1;
        D_8013B71C_countUp++;
    }

    p = (TpSprt *)D_800EC410_game.prim;
    ot = D_800EC410_game.ot;
    setlen(p, 5);
    p->mode = _get_mode(0, 1, getTPage(0, 2, 704, 0));
    p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    p->x = x;
    p->y = y;
    p->w = 0x18;
    p->h = 0x20;
    q = n / 10;
    q = q ? q - 1 : 10;
    p->clut = 0x3677;
    p->u = (q % 3) * 24;
    p->v = (q / 3) * 32 + 0x40;
    addpDrawBackgroundImage(ot, p);
    p++;
    x += 0x18;
    setlen(p, 5);
    p->mode = _get_mode(0, 1, getTPage(0, 2, 704, 0));
    p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    p->x = x;
    p->y = y;
    p->w = 0x18;
    p->h = 0x20;
    d = n % 10;
    d = d ? d - 1 : 9;
    p->clut = 0x3677;
    p->u = (d % 3) * 24;
    p->v = (d / 3) * 32 + 0x40;
    addpDrawBackgroundImage(ot, p);
    p++;
    D_800EC410_game.prim = p;
}

// ---- Model animation ------------------------------------------------------

// ModelHdr fields as Briefing_UpdateModels_801399DC uses them:
//   vertCount: model header vertex count
void Briefing_UpdateModels_801399DC(ScriptModel *arr) {
    u8 m[8];
    s32 i;
    s32 dx, dy, dz;
    s32 n;
    s32 m1;
    AnimRange *tbl;
    ScriptModel *p;
    s32 k;

    for (i = 0; i < 5; i++) {
        p = &arr[i];
        if (!(p->flags & SCRIPT_MODEL_ACTIVE)) {
            continue;
        }

        if ((m1 = p->dirSteps) > 0) {
            dx = (p->dirToX - p->dirX) / m1;
            dy = (p->dirToY - p->dirY) / m1;
            dz = (p->dirToZ - p->dirZ) / m1;
            p->dirSteps = --m1;
            p->dirX += dx;
            p->dirY += dy;
            p->dirZ += dz;
        }

        if ((n = p->posSteps) > 0) {
            p->posX += (p->posToX - p->posX) / n;
            p->posY += (p->posToY - p->posY) / n;
            p->posZ += (p->posToZ - p->posZ) / n;
            p->posSteps = --n;
        }

        VectorNormalSS(&p->dirX, m);
        Matrix_FromDirXZ_80014824((u16 *)m, (u16 *)p->boneMats);
        p->animFrame++;
        tbl = p->anims;
        if ((s16)tbl[(u16)p->anim].end < p->animFrame) {
            if (p->loopAnim != -1) {
                p->animFrame = tbl[p->loopAnim].start;
                p->anim = p->loopAnim;
            } else {
                p->animFrame--;
            }
        }

        Model_PoseBones_800157A0((SkinnedModel *)p, 1);
        Model_ProjectVerts_80016A80((SkinnedModel *)p);

        if (p->flags & SCRIPT_MODEL_SPLIT_DRAW) {
            if (D_800EC410_game.gameMode == GAME_MODE_RACE_BRIEFING) {
                continue;
            }

            if (D_8013B9D8_scriptCtl.pc == (u16 *)D_8013B090_script) {
                k = rsin(D_800EC410_game.frame << 4) / 80 + 0x96;
            } else {
                k = rsin(D_800EC410_game.frame << 4) / 50 + 0x8C;
            }

            Briefing_ClampVertsY_80139F18(1, p->model->vertCount, k);
            Model_Draw_80017CF4(D_800EC410_game.ot, &D_800EA120_vertWork, (BoundModel *)p);
            Briefing_ClampVertsY_80139F18(0, p->model->vertCount, k);
            Model_DrawWireframe_8001C938(D_800EC410_game.ot, (struct ProjVertS16 *)&D_800EA120_vertWork, (BoundModel *)p);
            Briefing_CopySplitRow_80139E44(k);
        } else {
            Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)p);

            if (D_8013B9D8_scriptCtl.u.briefing.extraModel != 0) {
                RoomModel_Project_8001610C(&D_800B4E24_roomModels[4], (MATRIX *)&D_800E9D40_boneMat1, D_800E7DC0_projVerts);
                RoomModel_Draw_80017F1C(D_800EC410_game.ot, D_800E7DC0_projVerts, &D_800B4E24_roomModels[4], 0);
            }
        }
    }
}

void Briefing_CopySplitRow_80139E44(s32 row) {
    s32 y;
    Game *g = &D_800EC410_game;
    u8 *p = (u8 *)g->prim;
    u32 *ot = g->ot;
    u32 *o;
    RECT rect;

    y = row;

    if (g->bufIdx != 0) {
        y += 0x100;
    }

    rect.x = 0x18;
    rect.y = y;
    rect.w = 0x80;
    rect.h = 1;
    SetDrawMove(p, &rect, 0x200, 0);
    o = &ot[0xFFE];
    addp(o, p);
    p += sizeof(DR_MOVE);
    rect.x = 0x200;
    rect.y = 0;
    SetDrawMove(p, &rect, 0x18, y);
    addp(ot, p);
    p += sizeof(DR_MOVE);
    g->prim = p;
}

void Briefing_ClampVertsY_80139F18(s32 mode, s32 count, s32 limit) {
    Vtx3 *src;
    Vtx3 *dst;
    s32 i;

    src = ((Vtx3 *)D_800E7DC0_projVerts);
    dst = ((Vtx3 *)&D_800EA120_vertWork);

    switch (mode) {
    case 0:
        for (i = 0; i < count; i++) {
            dst[i].sx = src[i].sx;
            dst[i].sy = ((s16) src[i].sy < limit) ? limit : src[i].sy;
            dst[i].sz = src[i].sz;
        }
        break;
    case 1:
        for (i = 0; i < count; i++) {
            dst[i].sx = src[i].sx;
            dst[i].sy = (limit < (s16) src[i].sy) ? limit : src[i].sy;
            dst[i].sz = src[i].sz;
        }
        break;
    }
}

// ---- Wipes ----------------------------------------------------------------

void Briefing_DrawOpenWipe_80139FF0(s32 x, s32 y) {
    POLY_FT4 *p = (POLY_FT4 *)D_800EC410_game.prim;
    OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    OtTag *ot;
    setlen(p, 9);
    p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    p->x0 = 192;
    p->y0 = 128-y;
    p->x1 = 192+x;
    p->y1 = 128-y;
    p->x2 = 192;
    p->y2 = 128+y;
    p->x3 = 192+x;
    p->y3 = 128+y;
    p->tpage = D_8013B9D8_scriptCtl.wipeBuf ? 0x193 : 0x183;
    p->u0 = 0;
    p->v0 = 0;
    p->u1 = 192;
    p->v1 = 0;
    p->u2 = 0;
    p->v2 = 255;
    p->u3 = 192;
    p->v3 = 255;
    ot = &buf->ot[4095];
    addPrim24(ot, p);
    p++;
    setlen(p, 9);
    p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    p->x0 = 192-x;
    p->y0 = 128-y;
    p->x1 = 192;
    p->y1 = 128-y;
    p->x2 = 192-x;
    p->y2 = 128+y;
    p->x3 = 192;
    p->y3 = 128+y;
    p->tpage = D_8013B9D8_scriptCtl.wipeBuf ? 0x190 : 0x180;
    p->u0 = 0;
    p->v0 = 0;
    p->u1 = 192;
    p->v1 = 0;
    p->u2 = 0;
    p->v2 = 255;
    p->u3 = 192;
    p->v3 = 255;
    addPrim24(ot, p);
    p++;
    D_800EC410_game.prim = p;
}

void Briefing_DrawCloseWipe_8013A144(s32 x, s32 y) {
    PacketCursor p;
    OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    OtTag *ot;
    TILE *t;
    p.ft4 = (POLY_FT4 *)D_800EC410_game.prim;
    setlen(p.ft4, 9);
    p.ft4->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    p.ft4->x0 = 192-x;
    p.ft4->y0 = 128-y;
    p.ft4->x1 = 192;
    p.ft4->y1 = 128-y;
    p.ft4->x2 = 192-x;
    p.ft4->y2 = 128+y;
    p.ft4->x3 = 192;
    p.ft4->y3 = 128+y;
    p.ft4->tpage = D_8013B9D8_scriptCtl.wipeBuf ? 0x190 : 0x180;
    p.ft4->u0 = 0;
    p.ft4->v0 = 0;
    p.ft4->u1 = 192;
    p.ft4->v1 = 0;
    p.ft4->u2 = 0;
    p.ft4->v2 = 255;
    p.ft4->u3 = 192;
    p.ft4->v3 = 255;
    ot = &buf->ot[4095];
    addPrim24(ot, p.ft4);
    p.ft4++;
    setlen(p.ft4, 9);
    p.ft4->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    p.ft4->x0 = 192;
    p.ft4->y0 = 128-y;
    p.ft4->x1 = 192+x;
    p.ft4->y1 = 128-y;
    p.ft4->x2 = 192;
    p.ft4->y2 = 128+y;
    p.ft4->x3 = 192+x;
    p.ft4->y3 = 128+y;
    p.ft4->tpage = D_8013B9D8_scriptCtl.wipeBuf ? 0x193 : 0x183;
    p.ft4->u0 = 0;
    p.ft4->v0 = 0;
    p.ft4->u1 = 192;
    p.ft4->v1 = 0;
    p.ft4->u2 = 0;
    p.ft4->v2 = 255;
    p.ft4->u3 = 192;
    p.ft4->v3 = 255;
    addPrim24(ot, p.ft4);
    p.ft4++;
    t = p.tile;
    *(u32 *)&t->r0 = 0;
    setlen(t, 3);
    t->code = GPU_CODE_TILE;
    t->x0 = 0;
    t->y0 = 0;
    t->w = 0x180;
    t->h = 128-y;
    addPrim24(ot, t);
    p.ft4++;
    t = p.tile;
    *(u32 *)&t->r0 = 0;
    setlen(t, 3);
    t->code = GPU_CODE_TILE;
    t->x0 = 0;
    t->y0 = 128+y;
    t->w = 0x180;
    t->h = 128-y;
    addPrim24(ot, t);
    p.ft4++;
    t = p.tile;
    *(u32 *)&t->r0 = 0;
    setlen(t, 3);
    t->code = GPU_CODE_TILE;
    t->x0 = 0;
    t->y0 = 0;
    t->w = 192-x;
    t->h = 0x100;
    addPrim24(ot, t);
    p.ft4++;
    t = p.tile;
    *(u32 *)&t->r0 = 0;
    setlen(t, 3);
    t->code = GPU_CODE_TILE;
    t->x0 = 192+x;
    t->y0 = 0;
    t->w = 192-x;
    t->h = 0x100;
    addPrim24(ot, t);
    p.ft4++;
    D_800EC410_game.prim = p.ft4;
}

// ---- Text and scanlines ---------------------------------------------------

s32 Briefing_CenterTextX_8013A364(u8 *text) {
 s32 width = Text_Width_8008DEFC(text);
 u8 *last = 0;
 s32 next;
 while((next = *text)) {
  if(next == 13) last = text + 1;
  text++;
 }

 if(last) {
  next = Text_Width_8008DEFC(last);
  if(width < next) width = next;
 }

 return (384 - width) >> 1;
}

void Briefing_DrawScanlines_8013A3F4(void) {
    RECT r;
    u8 *p;
    u32 *ot;
    s32 yoff, c, i, j, d, y;
    s32 t, lim, off;
    s32 amp;

    p = (u8 *)D_800EC410_game.prim;
    yoff = (D_800EC410_game.bufIdx != 0) << 8;
    r.x = 0;
    r.y = yoff + 0xFE;
    r.w = 0x180;
    r.h = 1;
    ot = D_800EC410_game.ot;
    SetDrawMove(p, &r, 0, yoff + 0xFF);
    addpDrawIconRow(ot, p);
    p += sizeof(DR_MOVE);
    c = 0x104 - D_800EC410_game.frame % 300;

    for (i = 1; i < 0x100; i += 2) {
        d = c - i;
        if (d < 0) {
            d = -d;
        }

        if (d < 26) {
            ((ScanlineG2 *)p)->c1 = 0x101010;
            ((ScanlineG2 *)p)->c0.w = 0x202020;
        } else {
            ((ScanlineG2 *)p)->c0.w = 0x101010;
            ((ScanlineG2 *)p)->c1 = 0x202020;
        }

        ((ScanlineG2 *)p)->len = 4;
        ((ScanlineG2 *)p)->c0.b[3] = 0x52;
        ((ScanlineG2 *)p)->x0 = 0;
        ((ScanlineG2 *)p)->y0 = i;
        ((ScanlineG2 *)p)->x1 = 0x180;
        ((ScanlineG2 *)p)->y1 = i;
        addpDrawIconRow(ot, p);
        p += sizeof(ScanlineG2);
        setDrawTPage(p, 0, 1, getTPage(0, 2, 0, 0));
        addpDrawIconRow(ot, p);
        p += sizeof(ScanlineMode);
    }

    D_800EC410_game.prim = p;
    t = D_8013B720_jitterTimer;
    D_8013B720_jitterTimer = t - 1;

    if (t >= 11) {
        lim = 0;
        amp = 4;
    } else {
        lim = 10;
        amp = 4;

        if (t <= 0) {
            D_8013B720_jitterTimer = (rnd() % 200) + 20;
        }
    }

    y = (D_800EC410_game.bufIdx != 0) << 8;
    for (j = 0; j < 0x100; j += 2, y += 2) {
        if ((rnd() % 100) <= lim) {
            off = rnd() % amp + amp / 2;
            if (off < 0) {
                r.x = -off;
                r.y = (yoff + 0xFF);
                r.w = off + 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, y);
                addpDrawIconRow(ot, p);
                p += sizeof(DR_MOVE);
                r.x = 0;
                r.y = y;
                r.w = 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, (yoff + 0xFF));
                addpDrawIconRow(ot, p);
                p += sizeof(DR_MOVE);
            }

            if (off > 0) {
                r.x = 0;
                r.y = (yoff + 0xFF);
                r.w = 0x180 - off;
                r.h = 1;
                SetDrawMove(p, &r, off, y);
                addpDrawIconRow(ot, p);
                p += sizeof(DR_MOVE);
                r.x = 0;
                r.y = y;
                r.w = 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, (yoff + 0xFF));
                addpDrawIconRow(ot, p);
                p += sizeof(DR_MOVE);
            }
        }
    }

    D_800EC410_game.prim = p;
}

// ---- Swirl and tunnel -----------------------------------------------------

void Briefing_InitSwirlMesh_8013A82C(void) {
    MeshPoint *p;
    s32 i;
    s32 j;
    s32 ang;
    s32 base;
    s32 r;

    D_8013BA38_swirlMesh = (MeshPoint *)Mem_Smalloc_8008C17C(0x600);
    p = D_8013BA38_swirlMesh;
    base = 0;

    for (i = 0; i < 12; i++) {
        for (j = 0, ang = base; j < 16; j++) {
            r = (i * i * 300) / 144;
            p->x = ((rcos(ang) * r) >> 12) + 0xC0;
            p->y = ((rsin(ang) * r) >> 12) + 0x78;
            p->rgb = 0;
            ang += 0x100;
            p++;
        }

        base += 0x80;
    }
}

void Briefing_UpdateSwirlColors_8013A944(void) {
    Cell *p;
    Cell *c;
    Cell *l;
    Cell *r;
    s32 i;
    s32 x;
    s32 v;

    i = 12;
    p = (*(Cell **)&D_8013BA38_swirlMesh) + 0xB0;
    do {
        x = 0;
        do {
            r = (x == 15) ? p - 15 : p + 1;
            l = (x == 0) ? p + 15 : p - 1;
            p->col.b[0] = ((r - 16)->col.b[0] + (l - 16)->col.b[0] + ((p - 16)->col.b[0] * 2)) >> 2;
            p->col.b[1] = ((r - 16)->col.b[1] + (l - 16)->col.b[1] + ((p - 16)->col.b[1] * 2)) >> 2;
            p->col.b[2] = ((r - 16)->col.b[2] + (l - 16)->col.b[2] + ((p - 16)->col.b[2] * 2)) >> 2;
            p++;
            x++;
        } while (x < 16);

        i--;
        p -= 32;
    } while (i >= 2);

    p = (*(Cell **)&D_8013BA38_swirlMesh);
    c = p + 15;
    i = 15;
    do {
        c->col.w = 0;
        i--;
        c--;
    } while (i >= 0);

    if (D_800EC410_game.frame & 0xFF) {
        v = D_800EC410_game.frame << 5;

        for (i = 0; i < 16; i++) {
            p[i].col.w += (((rsin(v + (i << 8)) + 0x1000) >> 6) & 0xFF) << 8;
        }

        v = (D_800EC410_game.frame << 5) + 0x555;

        for (i = 0; i < 16; i++) {
            p[i].col.w += ((rsin(v + (i << 8)) + 0x1000) >> 6) & 0xFF;
        }

        v = (D_800EC410_game.frame << 5) + 0xAAA;

        for (i = 0; i < 16; i++) {
            p[i].col.w += ((((rsin(v + (i << 8)) + 0x1000) >> 6) & 0xFF) << 16);
        }
    }
}

void Briefing_DrawSwirl_8013AB40(void) {
    POLY_G4 *poly;
    MESH_POINT *src;
    MESH_POINT *next;
    u32 *ot;
    s32 i;
    s32 j;

    poly = (POLY_G4 *)D_800EC410_game.prim;
    src = (*(MESH_POINT **)&D_8013BA38_swirlMesh);
    ot = D_800EC410_game.ot + 0xFFF;
    Briefing_UpdateSwirlColors_8013A944();

    i = 0;

    do {
        j = 0;
        do {
            next = (j == 15) ? src - 15 : src + 1;

            *(u32 *)&poly->r0 = src->rgb;
            *(u32 *)&poly->r1 = next->rgb;
            *(u32 *)&poly->r2 = src[16].rgb;
            *(u32 *)&poly->r3 = next[16].rgb;
            setlen(poly, 8);
            poly->code = GPU_CODE_POLY_G4;
            *(u32 *)&poly->x0 = src->xy;
            *(u32 *)&poly->x1 = next->xy;
            *(u32 *)&poly->x2 = src[16].xy;
            *(u32 *)&poly->x3 = next[16].xy;

            addPrim24(ot, poly);
            poly++;
            src++;
            j++;
        } while (j < 16);

        i++;
    } while (i < 11);

    (*(POLY_G4 **)&D_800EC414_gamePrim) = poly;
}

void Briefing_DrawWireTunnel_8013AC58(void) {
    LINE_F2 *p;
    u32 *ot;
    SVECTOR v;
    SVECTOR w;
    s32 z;
    s32 r;
    s32 k;
    s32 cx, cy;

    p = (LINE_F2 *)D_800EC410_game.prim;
    ot = D_800EC410_game.ot + 0xFFF;
    SetRotMatrix(&D_800AF180_aspectMatrix);
    SetTransMatrix(&D_800AF180_aspectMatrix);

    for (z = ~(D_800EC410_game.frame * 24) & 0xFF; z < 0x1FFF; z += 0x100) {
        r = rsin(z >> 2);
        cx = (rcos(z >> 1) * r) >> 17;
        cy = (rsin(z >> 1) * r) >> 17;
        v.vx = (rcos(0) >> 4) + cx;
        v.vy = (rsin(0) >> 4) + cy;
        v.vz = z;
        gte_ldv0(&v);
        gte_rtps();

        for (k = 0x20; k < 0x1001; k += 0x20) {
            w.vx = (rcos(k) >> 4) + cx;
            w.vy = (rsin(k) >> 4) + cy;
            w.vz = z;
            gte_ldv0(&w);
            gte_rtps();
            *(u32 *)&p->r0 = 0x8000;
            setlen(p, 3);
            p->code = GPU_CODE_LINE_F2;
            gte_stsxy2(&p->x1);
            gte_stsxy1(&p->x0);
            addpIntroUpdate(ot, p);
            p++;
        }
    }

    (*(LINE_F2 **)&D_800EC414_gamePrim) = p;
}
