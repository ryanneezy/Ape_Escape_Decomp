// results.c: the results screens after a stage (modes 0xC/0x14/0x19), 0x80136000-0x801394C0,
// Results_LookAt_80136000 .. Results_DrawRaceReward_801393F0 in address order (24 functions). One of the
// developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs to
// the end of the overlay's code, where the data begins. Every object starts 16-aligned here,
// so only 5 of its function starts could begin an object unseen (16-aligned, no padding before them); none of them
// shows anything either way, so it is one file as far as the layout shows. The file name is ours: no string in the
// overlay names a source file. It builds in 3 parts, because no single setting of this build
// reproduces the whole file: most of it with GCC 2.8.1 -O2 -G0 -mhard-float and gas; Results_Main_80136208: GCC
// 2.8.1 -O2 -G0 with maspsx; Results_CopyVramTile_80137D1C: GCC 2.8.1 -O2 -G0 -fno-schedule-insns with gas.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_SetDrawStp
#define DECLARES_SetDrawMove
#define DECLARES_VectorNormalSS
#define DECLARES_D_800F4CF0_itemModels
#define DECLARES_D_800E7DC0_projVerts
#include "ctx.h"
#include "scriptctl.h"
#include "roomgrid.h"
#include "game.h"
#include "pad.h"
#include "roommodel.h"
#include "tag24.h"
#include "libgpu.h"
#include "scanline.h"
#include "ottag.h"
#include "sound.h"
#include "cd.h"
#include "zako.h"
#include "matrix.h"
#include "mem.h"
#include "hud.h"
#include "card.h"
#include "libgte.h"
#include "libetc.h"
#include "collision.h"
#include "gadget.h"

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawStp(DR_STP *p, int pbw)): the shipped code
// in this file needs it.
extern void SetDrawStp(u8 *, s32);

// Declared as taking p as void * (Sony's declaration in libgpu.h: void SetDrawMove(DR_MOVE *p, RECT *rect, int x, int
// y)): the shipped code in this file needs it.
extern void SetDrawMove(void *, RECT *, s32, s32);

// Declared as returning void and taking v0 as s16 * and v1 as void * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalSS(s16 *, void *);

// Declared as `u8 D_800E7DC0_projVerts[]` (roommodel.h declares `s32 D_800E7DC0_projVerts[]`): the shipped code in this
// file needs it.
extern u8 D_800E7DC0_projVerts[];

#define ABS(x) ((x) < 0 ? -(x) : (x))

typedef struct {
    s16 unk0;
    u8 pad2[6];
    s16 unk8;
    u8 padA[6];
    s16 unk10;
} Unk801389F4;

typedef struct {
    u16 off;
    u16 x;
} Ent;

typedef struct {
    s32 n;
    Ent ent[1];
} Table;

// ModelPlacement fields as this file use them:
//   model: index into Game.modelTable
//   rot: placement rotation, stored in RoomModel.rotOrMtx
//   x: placement x
//   y: placement y
//   z: placement z
typedef struct Event {
    u16 x;                              // text event x
    u16 y;                              // text event y
    u16 stringIdx;                      // index of the event's string (Results_NthString_801361D8(D_80139980_strings, n); read only by types 0, 1 and 4)
    s8 type;                            // draw kind: 0 Results_DrawText (scale 0x20), 1 Results_PrintAtCursor, 2 Results_DrawMonkeyIcons, 3 Results_DrawBanner, 4 Results_DrawText (scale 0x10), 5 Results_DrawTimeAttack / Results_DrawRaceReward
    s8 enabled;                         // 1 = drawn, 0 = skipped, negative ends the list
} Event;

typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    s16 x, y;
    u16 uv;
    u16 clut;
    s16 w, h;
} TpSprt;

typedef struct {
    s16 x;
    s16 y;
    s32 z;
} Unk80139E78;

typedef struct Cell {
    s32 xy;                             // packed screen x/y word (MESH_POINT.xy in Results_DrawSwirl_80138E74; unused here)
    union {
        u32 w;
        u8 b[4];
    } col;
} Cell;

typedef struct {
    u32 xy;
    u32 rgb;
} MESH_POINT;

typedef struct UnkE7 {
    u8 unk0[0xA];
    u16 unkA;
} UnkE7;

typedef struct UnkF4 {
    UnkE7 *model;                       // model header (RigidModelHdr *); same 0x10-byte entry layout as GadgetModel
    s32 unk4;
    s32 unk8;
    s32 unkC;
} UnkF4;

typedef struct UnkArg {
    s32 unk0;
    s16 x;                              // draw position x
    s16 y;                              // draw position y
    s16 z;                              // draw position z
    u8 unkA[0xB];
    u8 rotY;                            // Y rotation (angle >> 6; << 6 into Matrix_RotateY_80014770)
} UnkArg;

typedef struct {
    s16 unk0;
    s16 unk2;
    s16 x;                              // draw position x
    s16 y;                              // draw position y
    s16 z;                              // draw position z
    s16 unkA;
    s16 unkC;
    s16 unkE;
    s16 unk10;
    s16 unk12;
    s8  unk14;
    s8  rotY;                           // Y rotation (angle >> 6; << 6 into Matrix_RotateY_80014770)
    s16 unk16;
} Unk80139304;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
RECT D_801394C0_clearRect = { 0, 0, 384, 512 };
ScriptCtl D_80139B70_scriptCtl;
extern s16 D_80139B74_scriptCtlClut;
LoadEntry D_801395D4_loadListRace[] = { { 36, 1, 0x80154000 }, { 38, 0, 0x80154000 }, { 0, -1, 0 } };
LoadEntry D_801395B4_loadListAllCleared[] = {
    { 79, 2, 0x80146000 }, { 44, 1, 0x80154000 }, { 46, 0, 0x80154000 }, { 0, -1, 0 },
};
LoadEntry D_80139594_loadList[] = {
    { 79, 2, 0x80146000 }, { 44, 1, 0x80154000 }, { 45, 0, 0x80154000 }, { 0, -1, 0 },
};
s16 D_80139590_state = 0;
s16 D_80139592_allCleared = 0;
s16 D_80139A00_loading = 1;
s16 D_80139A02_waitTimer = 0;
ScriptModel D_80139BD0_models[5];
s16 D_80139894_scriptRaceWin[] = {
    81, 0, 0, 0, 80, 0, 0, 4096, 64, 0, 200, 512, 1, 128, 0, 0, -4096, 1, 0, 1, 320, 4, 448, 54, 512, 192, 6, 192,
    8, 320, 5, 448, 55, 512, 320, 8, 448, 54, 512, 960, 320, 2, 448, 106, 512, 320, 3, 448, 36, 512, 64, 0, -256,
    0, 10, 448, 30, 512, 16320, 0,
};
s16 D_8013990C_scriptRaceLose[] = {
    81, 0, 0, 0, 80, 0, 0, 4096, 64, 0, 200, 512, 1, 128, 0, 0, -4096, 1, 0, 1, 320, 6, 448, 54, 512, 192, 7, 320,
    7, 448, 54, 512, 320, 9, 448, 54, 512, 960, 320, 2, 448, 125, 512, 320, 3, 448, 36, 512, 64, 0, -256, 0, 10,
    448, 30, 512, 16320, 0,
};
s16 D_80139848_scriptAllStagesCleared[] = {
    64, -800, 0, 0, 1, 128, -4096, 0, 0, 1, 0, 1, 65, 932, 0, 128, 1, 129, 4096, 0, 0, 1, 1, 1, 81, -1084, -236, 0,
    80, 780, -200, 100, 960, 768, 896, 300, 16320, 0,
};
s16 D_801395EC_scriptClear[] = {
    64, -800, 0, 0, 1, 128, -4096, 0, 0, 1, 0, 1, 65, 932, 0, 128, 1, 129, 4096, 0, 0, 1, 1, 1, 81, 1096, -816,
    760, 80, 1180, 0, -680, 448, 15, 512, 83, 1336, -276, 240, 60, 82, -240, 0, -660, 60, 448, 60, 512, 192, 0,
    192, 5, 192, 4, 448, 20, 512, 960, 321, 1, 448, 10, 512, 321, 0, 448, 130, 512, 16320, 0,
};
s16 D_80139678_scriptAllClear[] = {
    64, -800, 0, 0, 1, 128, -4096, 0, 0, 1, 0, 1, 65, 932, 0, 128, 1, 129, 4096, 0, 0, 1, 1, 1, 81, 1096, -816,
    760, 80, 1180, 0, -680, 448, 15, 512, 83, 1336, -276, 240, 60, 82, -240, 0, -660, 60, 448, 60, 512, 192, 0,
    192, 5, 192, 4, 448, 20, 512, 960, 321, 2, 448, 10, 512, 321, 0, 448, 15, 512, 704, 0, 448, 15, 512, 704, 1,
    128, 0, 0, -4096, 30, 448, 30, 512, 128, 4096, 0, 0, 30, 448, 30, 512, 384, 1, 64, -400, 0, 0, 60, 448, 60,
    512, 384, 2, 448, 40, 512, 384, 0, 128, 400, 0, 500, 30, 448, 30, 512, 384, 1, 64, 0, 0, 500, 120, 448, 120,
    512, 128, 456, 0, -780, 30, 448, 30, 512, 64, 856, 0, -280, 130, 448, 130, 512, 384, 2, 448, 40, 512, 384, 0,
    128, 500, 0, -520, 10, 448, 10, 512, 384, 1, 64, 1376, 0, -800, 100, 16320, 0,
};
s16 D_801397C4_scriptTimeAttack[] = {
    64, -800, 0, 0, 1, 128, -4096, 0, 0, 1, 0, 1, 65, 932, 0, 128, 1, 129, 4096, 0, 0, 1, 1, 1, 81, 1096, -816,
    760, 80, 1180, 0, -680, 448, 15, 512, 83, 1336, -276, 240, 60, 82, -240, 0, -660, 60, 448, 60, 512, 192, 0,
    960, 448, 20, 512, 192, 8, 1025, 448, 10, 512, 321, 0, 448, 280, 512, 16320,
};
u8 D_80139A04_glyphWidths[] = {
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
Event D_801399B0_textEvents[] = {
    { 30, 30, 0, 3, 0 }, { 30, 30, 1, 3, 0 }, { 200, 200, 2, 1, 0 }, { 200, 200, 3, 1, 0 }, { 30, 80, 4, 4, 0 },
    { 30, 110, 0, 2, 0 }, { 30, 30, 5, 0, 0 }, { 30, 30, 6, 0, 0 }, { 0, 0, 0, 5, 0 }, { 0, 0, 0, 0, -1 },
};
u8 D_80139980_strings[] = {
    0, 0, 0, 0, 28, 62, 61, 58, 52, 72, 66, 255, 18, 48, 63, 67, 68, 65, 52, 51, 0, 34, 63, 56, 58, 52, 255, 70,
    56, 61, 66, 126, 0, 17, 68, 73, 73, 255, 70, 56, 61, 66, 126, 0, 0, 0, 0, 0,
};
// Results_DrawBanner_80138368 sets it to 1 when it is 0; nothing else reads it
s32 D_80139B04 = 0;
u8 D_80139B08_timeAttackText[] = {
    18, 59, 52, 48, 65, 255, 35, 56, 60, 52, 0, 17, 52, 66, 67, 255, 35, 56, 60, 52, 0, 40, 62, 68, 65, 255, 67,
    56, 60, 52, 255, 65, 48, 61, 58, 52, 51, 0, 22, 62, 59, 51, 0, 34, 56, 59, 69, 52, 65, 0, 17, 65, 62, 61, 73,
    52, 0, 29, 52, 70, 255, 33, 52, 50, 62, 65, 51, 126, 0, 0, 0, 0,
};
extern s32 D_80139BBC_xaTrack;
s32 D_80139B50_jitterTimer = 90;
s8 D_80139B54_allClearStages[] = { 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 15, 16, 17, 20, 21, 22, 24, -1 };
extern Unk80139E78 *D_80139E78_swirlMesh;

// Declared as `UnkF4 D_800F4CF0_itemModels[]` (gadget.h declares `GadgetModel D_800F4CF0_itemModels[]`): the shipped
// code in this file needs it.
extern UnkF4 D_800F4CF0_itemModels[];

static inline void addpUpdate(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpDrawMonkeyIcons(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline u16 rnd(void) {
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    return D_800AE9D0_rand1 >> 8;
}

static inline void addpDrawScanlines(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

s32 Results_Update_801368FC(void);
void Results_RunScript_801374C4(void);
void Results_AddDrawStp_80137CA4(void);
void Results_CopyVramTile_80137D1C(s32 tile);
void Results_DrawMonkeyIcons_80137DC0(void);
void Results_UpdateModels_80137F48(ScriptModel *arr);
void Results_DrawBanner_80138368(void);
void Results_DrawTimeAttack_8013849C(void);
void Results_PlayXA_80138660(void);
void Results_DrawScanlines_801386B8(void);
void Results_CheckAllCleared_80138AF0(void);
void Results_InitSwirlMesh_80138B60(void);
void Results_DrawSwirl_80138E74(void);
void Results_SelectVoiceAndRank_80138F8C(void);
void Results_DrawRaceReward_801393F0(void);

// ---- Helpers --------------------------------------------------------------

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    DR_TPAGE *tpage;
    SPRT *sprt;
} PacketCursor;

void Results_LookAt_80136000(SVECTOR *eye, SVECTOR *target) {
    VECTOR dir;
    VECTOR unit;
    MATRIX scaleMtx;
    VECTOR scale;
    s32 nx, nz, ny;
    s32 r;

    D_800E7980_viewMatrix.t[0] = -eye->vx;
    D_800E7980_viewMatrix.t[1] = -eye->vy;
    D_800E7980_viewMatrix.t[2] = -eye->vz;

    dir.vx = target->vx - eye->vx;
    dir.vy = 0;
    dir.vz = target->vz - eye->vz;
    if (dir.vx == 0 && dir.vz == 0) {
        dir.vz = 0x1000;
    }

    VectorNormal(&dir, &unit);
    nx = -unit.vx;
    nz = unit.vz;
    dir.vy = target->vy - eye->vy;
    VectorNormal(&dir, &unit);
    ny = unit.vy;
    r = SquareRoot0(unit.vz * unit.vz + unit.vx * unit.vx);

    D_800E7980_viewMatrix.m[0][0] = nz;
    D_800E7980_viewMatrix.m[0][1] = 0;
    D_800E7980_viewMatrix.m[0][2] = nx;
    D_800E7980_viewMatrix.m[1][0] = (nx * ny) >> 12;
    D_800E7980_viewMatrix.m[1][1] = r;
    D_800E7980_viewMatrix.m[1][2] = (-(ny * nz)) >> 12;
    D_800E7980_viewMatrix.m[2][0] = (-(r * nx)) >> 12;
    D_800E7980_viewMatrix.m[2][1] = ny;
    D_800E7980_viewMatrix.m[2][2] = (r * nz) >> 12;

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
u8 *Results_NthString_801361D8(u8 *s, s32 n) {
    s32 i = 0;

    if (n > 0) {
        do {
            if (*s == 0) {
                i++;
            }

            s++;
        } while (i < n);
    }

    return s;
}

// ---- Main loop ------------------------------------------------------------

// Stage results (modes 0xC, 0x14, 0x19; overlay bns.01D800). Identified from
// its text ("Monkeys Captured", "Clear Time", "Best Time", "Your time ranked",
// "New Record.", "Spike wins." / "Buzz wins."). Seen in game: leaving
// Raining Lake gave mode 0xC and "ALL CLEAR!", with
// bns.030000 also loaded in the second slot (0x8013D000).
// Afterwards: when allCleared is set it sets room 0xFF and keeps the mode,
// so the results run again with the all-cleared load list; otherwise
// time-attack results (0x14) go to the level select (9) and the rest to the
// Time Station (0xD). After level 6 or 13, while bit 0 of race room 0x13 /
// 0x24's Save_RaceFlags is clear, it goes instead to the Buzz Attack race
// briefing (0x17); after levels 24-29 / 17 it starts cutscene 4 / 1 (mode
// 0x1A) unless Save_CutsceneSeen says that scene was seen.
s32 Results_Main_80136208(void) {
    RECT rect;
    s32 k;
    s32 j;

    rect = D_801394C0_clearRect;
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    ClearImage(&rect, 0, 0, 0);
    SetGeomScreen(0x148);
    Light_SetMode_80015D78(0, 0, 0, 0);
    D_800EC060_roomGrid.fogScale = 0;
    D_800EC060_roomGrid.fogStart = 0x1000;
    D_800EC060_roomGrid.modelFarZ = 0x1000;
    Mem_Init_8008C0FC();
    DrawSync(0);
    D_80139B74_scriptCtlClut = 0x3FDF;

    switch (D_800EC410_game.room) {
    case ROOM_DIMA1:
    case ROOM_DIMB1:
        Load_StartList_80011194(D_801395D4_loadListRace);
        D_80139B74_scriptCtlClut = 0x1B;
        break;
    case 0xFF:
        Load_StartList_80011194(D_801395B4_loadListAllCleared);
        break;
    default:
        Load_StartList_80011194(D_80139594_loadList);
        break;
    }

    D_800EC410_game.bufIdx = 0;
    Results_SelectVoiceAndRank_80138F8C();
    D_80139590_state = 0;
    D_80139B70_scriptCtl.tpage = 0x26;
    D_80139B70_scriptCtl.scale = 0x20;
    D_80139B70_scriptCtl.eye.vz = -0x1000;
    D_80139B70_scriptCtl.eye.vx = 0;
    D_80139B70_scriptCtl.eye.vy = 0;
    D_80139B70_scriptCtl.target.vx = 0;
    D_80139B70_scriptCtl.target.vy = 0;
    D_80139B70_scriptCtl.target.vz = 0;
    D_80139B70_scriptCtl.counterFlags = 0;
    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    D_800EC410_game.db[1].draw.r0 = 0;
    D_800EC410_game.db[0].draw.r0 = 0;
    D_800EC410_game.db[1].draw.g0 = 0;
    D_800EC410_game.db[0].draw.g0 = 0;
    D_800EC410_game.db[1].draw.b0 = 0;
    D_800EC410_game.db[0].draw.b0 = 0;
    Results_InitSwirlMesh_80138B60();

    do {
        Pad_Update_80013254(0);
        D_800EC410_game.frame++;
        Gfx_SwapBuffers_8005DF78();
        D_80139B70_scriptCtl.ot = &D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;

// ScriptModel fields as Results_Update_801368FC and Results_RunScript_801374C4 use them:
//   dirToX: facing lerp destination x
//   dirToY: facing lerp destination y
//   dirToZ: facing lerp destination z
//   posToX: position lerp destination x
//   posToY: position lerp destination y
//   posToZ: position lerp destination z
// ScriptModel fields as Results_Update_801368FC and Results_UpdateModels_80137F48 use them:
//   posX: position x
//   posY: position y
//   posZ: position z
//   dirX: facing direction x
//   dirY: facing direction y
//   dirZ: facing direction z
//   dirToX: facing lerp destination x
//   dirToY: facing lerp destination y
//   dirToZ: facing lerp destination z
//   posToX: position lerp destination x
//   posToY: position lerp destination y
//   posToZ: position lerp destination z
        if (Results_Update_801368FC() < 0) {
            break;
        }

        DrawSync(0);
        VSync(2);

        switch (D_80139590_state) {
        case 1:
            k = D_80139B70_scriptCtl.wipePhase;
            if (k == SCRIPT_WIPE_START) {
                Results_AddDrawStp_80137CA4();
                PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
                PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
                D_80139B70_scriptCtl.wipePhase = SCRIPT_WIPE_RUNNING;
                D_80139B70_scriptCtl.wipeBuf = D_800EC410_game.bufIdx;
            } else if (k == SCRIPT_WIPE_RUNNING) {
                D_800EC410_game.db[1].draw.isbg = 0;
                D_800EC410_game.db[0].draw.isbg = 0;
                PutDispEnv(&D_800EC410_game.db[D_80139B70_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_80139B70_scriptCtl.wipeBuf ^ 1)].draw);
            } else if (k == SCRIPT_WIPE_DONE) {
                PutDispEnv(&D_800EC410_game.db[D_80139B70_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_80139B70_scriptCtl.wipeBuf ^ 1)].draw);
                D_800EC410_game.db[1].draw.isbg = 1;
                D_800EC410_game.db[0].draw.isbg = 1;
                D_80139590_state = k;
            }
            break;
        case 3:
            j = D_80139B70_scriptCtl.wipePhase;
            if (j == SCRIPT_WIPE_START) {
                PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
                PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
                D_800EC410_game.db[1].draw.isbg = 0;
                D_800EC410_game.db[0].draw.isbg = 0;
                D_80139B70_scriptCtl.wipePhase = SCRIPT_WIPE_RUNNING;
                D_80139B70_scriptCtl.wipeBuf = D_800EC410_game.bufIdx;
            } else if (j == SCRIPT_WIPE_RUNNING) {
                PutDispEnv(&D_800EC410_game.db[D_80139B70_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_80139B70_scriptCtl.wipeBuf ^ 1)].draw);
            } else if (j == SCRIPT_WIPE_DONE) {
                PutDispEnv(&D_800EC410_game.db[D_80139B70_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_80139B70_scriptCtl.wipeBuf ^ 1)].draw);
                D_80139590_state = 4;
            }
            break;
        default:
            PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
            PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
            break;
        }

        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
        Cd_Manage_800125B8();
    } while (D_80139590_state != 4);

    DrawSync(0);
    VSync(0);
    Cd_StopXA_8001231C();
    Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);

    if (D_80139592_allCleared != 0) {
        D_800EC410_game.room = 0xFF;
    } else if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK_RESULTS) {
        D_800EC410_game.gameMode = GAME_MODE_LEVEL_SELECT;
    } else {
        D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;

        if (D_800EC410_game.room == 0xFF) {
            return 0;
        }

        switch (D_800EC410_game.stage) {
        case STAGE_CRYPTIC_RELICS:
            if (Save_RaceFlags_80096590(ROOM_DIMA1) & RACE_FLAG_RAN) {
                return 0;
            }

            D_800EC410_game.room = ROOM_DIMA1;
            D_800EC410_game.gameMode = GAME_MODE_RACE_BRIEFING;
            D_800EC410_game.selEra = 2;
            D_800EC410_game.selStage = 0;
            break;
        case STAGE_MONKEY_HOT_SPRINGS:
            if (Save_RaceFlags_80096590(ROOM_DIMB1) & RACE_FLAG_RAN) {
                return 0;
            }

            D_800EC410_game.room = ROOM_DIMB1;
            D_800EC410_game.gameMode = GAME_MODE_RACE_BRIEFING;
            D_800EC410_game.selEra = 5;
            D_800EC410_game.selStage = 0;
            break;
        case STAGE_SPECTER_LAND_A:
        case STAGE_SPECTER_LAND_B:
        case STAGE_SPECTER_LAND_C:
        case STAGE_SPECTER_LAND_D:
        case STAGE_SPECTER_LAND_E:
        case STAGE_SPECTER_LAND_F:
            if (Save_CutsceneSeen_80096648(4)) {
                return 0;
            }

            D_800EC410_game.gameMode = GAME_MODE_CUTSCENE;
            D_800EC410_game.cutscene = CUTSCENE_END1;
            break;
        case STAGE_TRICK_CASTLE:
            if (Save_CutsceneSeen_80096648(1)) {
                return 0;
            }

            D_800EC410_game.gameMode = GAME_MODE_CUTSCENE;
            D_800EC410_game.cutscene = CUTSCENE_INTER;
            break;
        }
    }

    return 0;
}

// Per-frame step: 0 wait for the load and set up models and script, 1 open wipe, 2 run the script until a button or its end, 3 close wipe.
s32 Results_Update_801368FC(void) {
    s16 i;
    Table *base;
    RoomModel **pp;
    RoomModel *o;
    ScriptModel *t;
    s32 *q;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    s32 unused[2];

    switch (D_80139590_state) {
    case 0:
        if (D_80139A00_loading != 0 && Load_Poll_800116C0() < 0) {
            Sound_StopSEResetVolume_80086248();
            D_80139A00_loading = 0;
        }

        D_80139A02_waitTimer += 2;
        if (D_80139A02_waitTimer < 0x79) {
            return 0;
        }

        if (D_80139A00_loading != 0) {
            return 0;
        }

        D_80139A02_waitTimer = 0;
        Room_SetAreaBoxes_800433A0(0);
        base = (Table *)PSX_RAM_PTR(0x80154000);
        pp = &D_800B4E24_roomModels;
        D_800EC410_game.modelTable = (u8 *)base + base->ent[10].off * 4;
        D_800EC410_game.modelPlacements = (struct ModelPlacement *)(void *)((s32 *)base + base->ent[11].off + 1);
        D_800EC410_game.modelCount = ((s32 *)base)[base->ent[11].off];
        *pp = (RoomModel *)Mem_Smalloc_8008C17C(D_800EC410_game.modelCount * ROOMMODEL_STRIDE);

        for (i = 0; i < D_800EC410_game.modelCount; i++) {
            D_800B4E24_roomModels[i].posX = D_800EC410_game.modelPlacements[i].x;
            D_800B4E24_roomModels[i].posZ = D_800EC410_game.modelPlacements[i].z;
            D_800B4E24_roomModels[i].posY = D_800EC410_game.modelPlacements[i].y;
            D_800B4E24_roomModels[i].areaMask = 0;
            RoomModel_Bind_80015C54(&D_800B4E24_roomModels[i], D_800EC410_game.modelTable + ((u16 *)D_800EC410_game.modelTable)[D_800EC410_game.modelPlacements[i].model * 2 + 2] * 4);
            D_800B4E24_roomModels[i].rotOrMtx = D_800EC410_game.modelPlacements[i].rot;
            o = &D_800B4E24_roomModels[i];
            o->model->flags &= ~(ROOMMODEL_FRAME_BY_CODE | ROOMMODEL_BIND_NO_STEP | ROOMMODEL_BIND_HOLD_LAST);
            o->areaMask = 0xFFFF;
        }

        for (i = 0; i < 2; i++) {
            t = &D_80139BD0_models[i];
            Model_Bind_80015AE0((SkinnedModel *)t, (u8 *)base + ((u16 *)base)[i * 2 + 2] * 4);
            q = (s32 *)(((u16 *)base)[i * 2 + 12] * 4 + PTOI(u32, base));
            t->animData = (u32 *)(q + *q + 1);
            t->anims = (AnimRange *)((s32 *)base + ((u16 *)base)[i * 2 + 12] + 1);
            t->animFrame = 0;
            t->anim = 0;
            t->loopAnim = 0;
            t->flags = 0;
        }

        if (D_800EC410_game.room == 0xFF) {
            D_80139B70_scriptCtl.pc = D_80139848_scriptAllStagesCleared;
            D_80139B70_scriptCtl.counterLimits = (u8 *)PSX_RAM_PTR(0x80154000) + ((Table *)PSX_RAM_PTR(0x80154000))->ent[12].off * 4;
        } else {
            switch (D_800EC410_game.gameMode) {
            case GAME_MODE_RESULTS:
                if (Save_StageStatus_80096660(D_800EC410_game.stage) >= 2) {
                    D_80139B70_scriptCtl.pc = D_80139678_scriptAllClear;
                    Results_CheckAllCleared_80138AF0();
                } else {
                    D_80139B70_scriptCtl.pc = D_801395EC_scriptClear;
                    D_800EC410_game.selAdvance = 1;
                }
                break;
            case GAME_MODE_TIME_ATTACK_RESULTS:
                D_80139B70_scriptCtl.pc = D_801397C4_scriptTimeAttack;
                break;
            case GAME_MODE_RACE_RESULTS:
                if (D_800EC410_game.transitionReq.h == TRANSITION_RESULTS) {
                    D_80139B70_scriptCtl.pc = D_80139894_scriptRaceWin;
                } else {
                    D_80139B70_scriptCtl.pc = D_8013990C_scriptRaceLose;
                }
                break;
            }
        }

        D_80139B70_scriptCtl.counter = 0;
        Results_RunScript_801374C4();
        Results_LookAt_80136000(&D_80139B70_scriptCtl.eye, &D_80139B70_scriptCtl.target);
        RoomModels_Draw_80016F54();
        Results_UpdateModels_80137F48(D_80139BD0_models);
        D_80139590_state = 1;
        D_80139B70_scriptCtl.wipePhase = SCRIPT_WIPE_START;
        D_80139B70_scriptCtl.wipeStep = 0;
        Sound_PlaySE_800878D0(0xAC);
        return 0;
    case 1:
        {
        OtBuf *buf;
        POLY_FT4 *p;
        s32 x, y;
        buf = (OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        p = (POLY_FT4 *)D_800EC410_game.prim;

        if (D_80139B70_scriptCtl.wipeStep < 6) {
            x = D_80139B70_scriptCtl.wipeStep * 3 * 64 / 5;
            if (x > 0xC0) {
                x = 0xC0;
            }

            y = 2;
        } else {
            y = (D_80139B70_scriptCtl.wipeStep - 5) * 30;
            x = 0xC0;

            if (y > 0x80) {
                y = 0x80;
            }
        }

        setlen(p, 9);
        p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
        p->x0 = 0xC0;
        p->y0 = 0x80 - y;
        p->x1 = x + 0xC0;
        p->y1 = 0x80 - y;
        p->x2 = 0xC0;
        p->y2 = y + 0x80;
        p->x3 = x + 0xC0;
        p->y3 = y + 0x80;
        p->tpage = D_80139B70_scriptCtl.wipeBuf ? 0x193 : 0x183;
        p->u0 = 0;
        p->v0 = 0;
        p->u1 = 0xC0;
        p->v1 = 0;
        p->u2 = 0;
        p->v2 = 0xFF;
        p->u3 = 0xC0;
        p->v3 = 0xFF;
        addpUpdate(&buf->ot[4095], p);
        p++;
        setlen(p, 9);
        p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
        p->x0 = 0xC0 - x;
        p->y0 = 0x80 - y;
        p->x1 = 0xC0;
        p->y1 = 0x80 - y;
        p->x2 = 0xC0 - x;
        p->y2 = y + 0x80;
        p->x3 = 0xC0;
        p->y3 = y + 0x80;
        p->tpage = D_80139B70_scriptCtl.wipeBuf ? 0x190 : 0x180;
        p->u0 = 0;
        p->v0 = 0;
        p->u1 = 0xC0;
        p->v1 = 0;
        p->u2 = 0;
        p->v2 = 0xFF;
        p->u3 = 0xC0;
        p->v3 = 0xFF;
        addpUpdate(&buf->ot[4095], p);
        p++;
        D_800EC410_game.prim = p;

        if (++D_80139B70_scriptCtl.wipeStep >= 0xB) {
            D_80139B70_scriptCtl.wipePhase = SCRIPT_WIPE_DONE;
        }

        return 0;
        }
    case 2:
        Results_RunScript_801374C4();
        Results_LookAt_80136000(&D_80139B70_scriptCtl.eye, &D_80139B70_scriptCtl.target);
        RoomModels_Draw_80016F54();
        Results_UpdateModels_80137F48(D_80139BD0_models);

        if (D_800EC410_game.gameMode == GAME_MODE_RACE_RESULTS) {
            Results_DrawSwirl_80138E74();
        } else {
            Results_DrawScanlines_801386B8();
        }

        if ((D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) || (s16)*D_80139B70_scriptCtl.pc == 0x3FC0) {
            Sound_PlaySE_800878D0(0xAD);
            D_80139590_state = 3;
            D_80139B70_scriptCtl.wipePhase = SCRIPT_WIPE_START;
            D_80139B70_scriptCtl.wipeStep = 10;
        }

        return 0;
    case 3:
        {
        OtBuf *buf;
        POLY_FT4 *p;
        s32 x, y;
        buf = (OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        p = (POLY_FT4 *)D_800EC410_game.prim;

        if (D_80139B70_scriptCtl.wipeStep < 6) {
            x = D_80139B70_scriptCtl.wipeStep * 3 * 64 / 5;
            if (x > 0xC0) {
                x = 0xC0;
            }

            y = 2;
        } else {
            x = 0xC0;
            y = (D_80139B70_scriptCtl.wipeStep - 5) * 30;
            if (y > 0x80) {
                y = 0x80;
            }
        }

        setlen(p, 9);
        p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
        p->x0 = 0xC0 - x;
        p->y0 = 0x80 - y;
        p->x1 = 0xC0;
        p->y1 = 0x80 - y;
        p->x2 = 0xC0 - x;
        p->y2 = y + 0x80;
        p->x3 = 0xC0;
        p->y3 = y + 0x80;
        p->tpage = D_80139B70_scriptCtl.wipeBuf ? 0x190 : 0x180;
        p->u0 = 0;
        p->v0 = 0;
        p->u1 = 0xC0;
        p->v1 = 0;
        p->u2 = 0;
        p->v2 = 0xFF;
        p->u3 = 0xC0;
        p->v3 = 0xFF;
        addpUpdate(&buf->ot[4095], p);
        p++;
        p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
        setlen(p, 9);
        p->x0 = 0xC0;
        p->y0 = 0x80 - y;
        p->x1 = x + 0xC0;
        p->y1 = 0x80 - y;
        p->x2 = 0xC0;
        p->y2 = y + 0x80;
        p->x3 = x + 0xC0;
        p->y3 = y + 0x80;
        p->tpage = D_80139B70_scriptCtl.wipeBuf ? 0x193 : 0x183;
        p->u0 = 0;
        p->v0 = 0;
        p->u1 = 0xC0;
        p->v1 = 0;
        p->u2 = 0;
        p->v2 = 0xFF;
        p->u3 = 0xC0;
        p->v3 = 0xFF;
        addpUpdate(&buf->ot[4095], p);
        p++;
        *(u32 *)&p->r0 = 0;
        setlen(p, 3);
        p->code = GPU_CODE_TILE;
        p->x0 = 0;
        p->y0 = 0;
        ((TILE *)p)->w = 0x180;
        ((TILE *)p)->h = 0x80 - y;
        addpUpdate(&buf->ot[4095], p);
        p++;
        *(u32 *)&p->r0 = 0;
        setlen(p, 3);
        p->code = GPU_CODE_TILE;
        p->x0 = 0;
        p->y0 = y + 0x80;
        ((TILE *)p)->w = 0x180;
        ((TILE *)p)->h = 0x80 - y;
        addpUpdate(&buf->ot[4095], p);
        p++;
        *(u32 *)&p->r0 = 0;
        setlen(p, 3);
        p->code = GPU_CODE_TILE;
        p->x0 = 0;
        p->y0 = 0;
        ((TILE *)p)->w = 0xC0 - x;
        ((TILE *)p)->h = 0x100;
        addpUpdate(&buf->ot[4095], p);
        p++;
        *(u32 *)&p->r0 = 0;
        setlen(p, 3);
        p->code = GPU_CODE_TILE;
        p->x0 = x + 0xC0;
        p->y0 = 0;
        ((TILE *)p)->w = 0xC0 - x;
        ((TILE *)p)->h = 0x100;
        addpUpdate(&buf->ot[4095], p);
        p++;
        D_800EC410_game.prim = p;

        if (--D_80139B70_scriptCtl.wipeStep < 0) {
            D_80139B70_scriptCtl.wipePhase = SCRIPT_WIPE_DONE;
        }
        break;
        }
    }

    return 0;
}

// ---- Text -----------------------------------------------------------------

// Draws a glyph string as textured quads scaled to D_80139B70_scriptCtl.scale
// pixels per glyph (16 = normal size).
void Results_DrawText_801372CC(u8 *text) {
    POLY_FT4 *p = (POLY_FT4 *)D_800EC414_gamePrim;
    s32 x = D_80139B70_scriptCtl.x, y = D_80139B70_scriptCtl.y;
    s32 scale = D_80139B70_scriptCtl.scale;
    u32 ch;

    for (; (ch = *text) != 0; text++) {
        s32 u, v;

        p->x1 = x + scale - 1;
        p->x3 = x + scale - 1;
        u = (ch & 0xF) << 4;
        v = ch & 0xF0;
        p->u0 = u;
        p->u2 = u;
        p->v0 = v;
        p->v1 = v;
        setlen(p, 9);
        p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
        p->x0 = x;
        p->x2 = x;
        p->y0 = y;
        p->y1 = y;
        p->y2 = y + scale - 1;
        p->y3 = y + scale - 1;
        p->u1 = u + 15;
        p->u3 = u + 15;
        p->v2 = v + 15;
        p->v3 = v + 15;
        p->clut = D_80139B70_scriptCtl.clut;
        p->tpage = D_80139B70_scriptCtl.tpage;
        addp(D_80139B70_scriptCtl.ot, p);
        p++;
        x += (D_80139A04_glyphWidths[ch] * scale) / 16;
    }

    D_80139B70_scriptCtl.x = x;
    D_800EC414_gamePrim = p;
}

void Results_PrintAtCursor_801373F4(int str) {
    Text_SetPos_8008DE90(D_80139B70_scriptCtl.x, D_80139B70_scriptCtl.y);
    Text_Print_8008DEA8((void *)str);
}

s32 Results_CenterTextX_80137434(u8 *text) {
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

// ---- Script ---------------------------------------------------------------

// Runs the u16 results script until the 0x3FC0 end op or an op that waits (0x200 wait, 0x380 counter wait, 0x280 loop jump), steps the eye/target lerps, then draws every enabled text event.
void Results_RunScript_801374C4(void) {
    ScriptCtl *s;
    u16 *pc;
    u16 op;
    s16 n;
    s32 k;
    s32 d;
    s32 v;
    Event *e;

    s = &D_80139B70_scriptCtl;
    pc = s->pc;

    if (s->counterFlags & SCRIPT_COUNTER_RUN) {
        v = s->counter;
        if (v < 0xFFFF) {
            v++;
        }

        s->counter = v;
        s->counterFlags |= 2;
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
                D_80139BD0_models[n].posToX = *pc++;
                D_80139BD0_models[n].posToY = *pc++;
                D_80139BD0_models[n].posToZ = *pc++;
                D_80139BD0_models[n].posSteps = *pc;
                break;
            case 17:
                pc++;
                D_80139B70_scriptCtl.eye.vx = *pc++;
                D_80139B70_scriptCtl.eye.vy = *pc++;
                D_80139B70_scriptCtl.eye.vz = *pc;
                break;
            case 16:
                pc++;
                D_80139B70_scriptCtl.target.vx = *pc++;
                D_80139B70_scriptCtl.target.vy = *pc++;
                D_80139B70_scriptCtl.target.vz = *pc;
                break;
            case 19:
                pc++;
                D_80139B70_scriptCtl.eyeToX = *pc++;
                D_80139B70_scriptCtl.eyeToY = *pc++;
                D_80139B70_scriptCtl.eyeToZ = *pc++;
                D_80139B70_scriptCtl.eyeSteps = *pc;
                break;
            case 18:
                pc++;
                D_80139B70_scriptCtl.targetToX = *pc++;
                D_80139B70_scriptCtl.targetToY = *pc++;
                D_80139B70_scriptCtl.targetToZ = *pc++;
                D_80139B70_scriptCtl.targetSteps = *pc;
                break;
            }
            break;
        case 0x80:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                D_80139BD0_models[n].dirToX = *pc++;
                D_80139BD0_models[n].dirToY = *pc++;
                D_80139BD0_models[n].dirToZ = *pc++;
                D_80139BD0_models[n].dirSteps = *pc;
            }
            break;
        case 0x0:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                D_80139BD0_models[n].flags = *pc;
            }
            break;
        case 0x140:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                D_80139BD0_models[n].loopAnim = *pc;
            }
            break;
        case 0x400:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                D_80139BD0_models[n].loopAnim = D_80139B70_scriptCtl.resultLoopAnim;
            }
            break;
        case 0x180:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                k = (s16)*pc;
                D_80139BD0_models[n].anim = k;
                D_80139BD0_models[n].animFrame = D_80139BD0_models[n].anims[k].start;
                D_80139BD0_models[n].loopAnim = k;
            }
            break;
        case 0x1C0:
            pc++;
            D_80139B70_scriptCtl.wait = (s16)*pc;
            break;
        case 0x200:
            if (D_80139B70_scriptCtl.wait != 0) {
                D_80139B70_scriptCtl.wait--;
                // goto done leaves the script loop from inside the switch; a flag or a copied tail changes the code; needed for the byte match
                goto done;
            }
            break;
        case 0x380:
            if ((u32)D_80139B70_scriptCtl.counter < (s16)pc[1]) {
                goto done;
            }

            pc++;
            break;
        case 0xC0:
            pc++;
            D_801399B0_textEvents[(s16)*pc].enabled = 1;
            break;
        case 0x240:
            D_80139B70_scriptCtl.loopPc = pc + 1;
            break;
        case 0x280:
            pc = D_80139B70_scriptCtl.loopPc;
            goto done;
        case 0x2C0:
            pc++;
            Results_CopyVramTile_80137D1C((s16)*pc++);
            continue;
        case 0x3C0:
            pc++;
            Results_PlayXA_80138660();
            continue;
        case 0x300:
            D_80139B70_scriptCtl.counterFlags = SCRIPT_COUNTER_RUN;
            break;
        }

        pc++;
    }
done:
    D_80139B70_scriptCtl.pc = pc;
    d = D_80139B70_scriptCtl.eyeSteps;
    if (d > 0) {
        s32 dx, dy, dz;
        dx = (D_80139B70_scriptCtl.eyeToX - D_80139B70_scriptCtl.eye.vx) / d;
        dy = (D_80139B70_scriptCtl.eyeToY - D_80139B70_scriptCtl.eye.vy) / d;
        dz = (D_80139B70_scriptCtl.eyeToZ - D_80139B70_scriptCtl.eye.vz) / d;
        D_80139B70_scriptCtl.eyeSteps = --d;
        D_80139B70_scriptCtl.eye.vx += dx;
        D_80139B70_scriptCtl.eye.vy += dy;
        D_80139B70_scriptCtl.eye.vz += dz;
    }

    d = D_80139B70_scriptCtl.targetSteps;
    if (d > 0) {
        s32 dx, dy, dz;
        dx = (D_80139B70_scriptCtl.targetToX - D_80139B70_scriptCtl.target.vx) / d;
        dy = (D_80139B70_scriptCtl.targetToY - D_80139B70_scriptCtl.target.vy) / d;
        dz = (D_80139B70_scriptCtl.targetToZ - D_80139B70_scriptCtl.target.vz) / d;
        D_80139B70_scriptCtl.targetSteps = --d;
        D_80139B70_scriptCtl.target.vx += dx;
        D_80139B70_scriptCtl.target.vy += dy;
        D_80139B70_scriptCtl.target.vz += dz;
    }

    for (e = D_801399B0_textEvents; e->enabled >= 0; e++) {
        if (e->enabled == 0) {
            continue;
        }

        D_80139B70_scriptCtl.x = e->x;
        D_80139B70_scriptCtl.y = e->y;

        switch (e->type) {
        case 0:
            D_80139B70_scriptCtl.scale = 0x20;
            Results_DrawText_801372CC(Results_NthString_801361D8(D_80139980_strings, e->stringIdx));
            break;
        case 1:
            Results_PrintAtCursor_801373F4(PTOI(int, (Results_NthString_801361D8(D_80139980_strings, e->stringIdx))));
            break;
        case 2:
            Results_DrawMonkeyIcons_80137DC0();
            break;
        case 3:
            Results_DrawBanner_80138368();
            break;
        case 4:
            D_80139B70_scriptCtl.scale = 0x10;
            Results_DrawText_801372CC(Results_NthString_801361D8(D_80139980_strings, e->stringIdx));
            break;
        case 5:
            if (D_800F4410_gameHi.gameMode == GAME_MODE_RACE_RESULTS) {
                Results_DrawRaceReward_801393F0();
            } else {
                Results_DrawTimeAttack_8013849C();
            }
            break;
        }
    }
}

// ---- VRAM helpers ---------------------------------------------------------

void Results_AddDrawStp_80137CA4(void) {
    u8 *prim = (u8 *)D_800EC410_game.prim;
    OtTagBuf *buf;
    OtTag *ot;

    SetDrawStp(prim, 1);
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    ot = &buf->ot[0xFFF];
    addPrim24(ot, prim);
    D_800EC410_game.prim = prim + sizeof(DR_STP);
}

void Results_CopyVramTile_80137D1C(s32 tile) {
    u8 *prim = (u8 *)D_800EC410_game.prim;
    OtTagBuf *buf;
    OtTag *ot;
    RECT r;

    r.w = 0x10;
    r.h = 0x40;
    r.x = 0x230;
    r.y = tile * 64 + 0x40;
    SetDrawMove(prim, &r, 0x230, 0);
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    ot = &buf->ot[0xFFF];
    addPrim24(ot, prim);
    D_800EC410_game.prim = prim + sizeof(DR_MOVE);
}

// ---- Screen parts ---------------------------------------------------------

void Results_DrawMonkeyIcons_80137DC0(void) {
    s32 i;
    s32 n;
    PacketCursor p;
    u32 *ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].otTerm;

    p.sprt = (SPRT *)D_800EC410_game.prim;
    n = D_800EC410_game.monkeysCaught;
    for (i = 0; i < n; i++) {
        s32 x, y;
        x = D_80139B70_scriptCtl.x + (i % 8) * 24;
        y = D_80139B70_scriptCtl.y;
        p.sprt->x0 = x;
        y += (i / 8) * 24;
        p.sprt->y0 = y;
        setlen(p.sprt, 4);
        p.sprt->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
        p.sprt->w = 0x20;
        p.sprt->h = 0x20;
        p.sprt->v0 = (D_800EC410_game.frame % 10 >= 6) ? 0x40 : 0x60;
        p.sprt->u0 = 0xA0;
        p.sprt->clut = 0x3A7F;
        addpDrawMonkeyIcons(ot, p.sprt);
        p.sprt++;
    }

    setDrawTPage(p.tpage, 0, 1, getTPage(0, 2, 960, 0));
    addpDrawMonkeyIcons(ot, p.sprt);
    p.sprt++;
    (*(SPRT **)&D_800EC414_gamePrim) = p.sprt;
}

void Results_UpdateModels_80137F48(ScriptModel *arr) {
    u8 m[8];
    s32 i;
    s32 dx, dy, dz;
    s32 n;
    s32 m1;
    AnimRange *tbl;
    ScriptModel *p;
    s32 bit;

    for (i = 0; i < 5; i++) {
        p = &arr[i];
        if (!(p->flags & SCRIPT_MODEL_ACTIVE)) {
            continue;
        }

        bit = 1 << i;
        if (D_80139B70_scriptCtl.u.results.hideModels & bit) {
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
            p->animFrame = tbl[p->loopAnim].start;
            p->anim = p->loopAnim;
        }

        Model_PoseBones_800157A0((SkinnedModel *)p, 1);
        Model_ProjectVerts_80016A80((SkinnedModel *)p);
        Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, ((s32 *)&D_800E7DC0_projVerts), (BoundModel *)p);
    }
}

void Results_DrawFrame_80138254(s32 x, s32 y, s32 w, s32 h) {
    s32 i, j;
    s32 u, v;
    SPRT_8 *p = (SPRT_8 *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.ot;

    for (j = 0; j < h; j += 8) {
        for (i = 0; i < w; i += 8) {
            *(u32 *)&p->r0 = 0x606060;
            setlen(p, 3);
            p->code = (GPU_CODE_SPRT_8 | GPU_CODE_SEMI_TRANS);
            p->x0 = x + i;
            p->y0 = y + j;
            p->clut = 0x77AB;

            if (i == 0)
                u = 0x80;
            else if (i + 8 >= w)
                u = 0x90;
            else
                u = 0x88;
            p->u0 = u;

            if (j == 0)
                v = 0xA0;
            else if (j + 8 >= h)
                v = 0xB0;
            else
                v = 0xA8;
            p->v0 = v;
            addPrim24m(ot, p);
            p++;
        }
    }

    setDrawTPage(p, 0, 1, getTPage(0, 2, 640, 256));
    addPrim24m(ot, p);
    p = (SPRT_8 *)((DR_TPAGE *)p + 1);
    (*(SPRT_8 **)&D_800EC414_gamePrim) = p;
}

void Results_DrawBanner_80138368(void) {
    TpSprt *p = (TpSprt *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.ot;
    u16 uv, clut;
    s32 mode;
    s32 r;

    if (D_80139B04 == 0) {
        D_80139B04 = 1;
    }

    mode = D_800EC410_game.gameMode;
    r = Save_StageStatus_80096660(D_800EC410_game.stage);
    setlen(p, 5);
    p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
    p->x = 0x1E;
    p->y = 0x1E;
    p->w = 0x100;
    p->h = 0x20;
    p->mode = _get_mode(0, 1, getTPage(0, 1, 512, 256));
    switch (mode) {
    case GAME_MODE_RESULTS:
        if (r >= 2) {
            uv = 0x2000;
            clut = 0x3FA7;
        } else {
            uv = 0;
            clut = 0x3F67;
        }
        break;
    case GAME_MODE_TIME_ATTACK_RESULTS:
        uv = 0x4000;
        clut = 0x3F27;
        break;
    }

    p->uv = uv;
    p->clut = clut;
    addp(ot, p);
    p++;
    (*(TpSprt **)&D_800EC414_gamePrim) = p;
    Results_DrawFrame_80138254(0x18, 0x16, 0x110, 0x30);
}

// Time-attack block of the results screen (seen in game): "Clear Time"
// (D_800EC410_game+0x8148), "Best Time" (+0x814C), "New Record." when faster, and
// "Your time ranked" Gold / Silver / Bronze from TimeAttack_RankTimes.
void Results_DrawTimeAttack_8013849C(void) {
    s16 *ptr;
    s32 val;

    val = D_800EC410_game.stageClock;
    ptr = (s16 *)TimeAttack_RankTimes_80097F40(D_800EC410_game.stage);
    D_80139B70_scriptCtl.scale = 0x10;
    D_80139B70_scriptCtl.x = 0x20;
    D_80139B70_scriptCtl.y = 0x4A;
    Results_DrawText_801372CC(Results_NthString_801361D8(D_80139B08_timeAttackText, 0));
    Hud_DrawTime_8005F9A8(0x40, 0x5C, val);
    D_80139B70_scriptCtl.x = 0x20;
    D_80139B70_scriptCtl.y = 0x6E;
    Results_DrawText_801372CC(Results_NthString_801361D8(D_80139B08_timeAttackText, 1));
    Hud_DrawTime_8005F9A8(0x40, 0x80, D_800EC410_game.bestTime);

    if (val < (u32)D_800EC410_game.bestTime) {
        D_80139B70_scriptCtl.x = 0x40;
        D_80139B70_scriptCtl.y = 0xD0;
        Results_DrawText_801372CC(Results_NthString_801361D8(D_80139B08_timeAttackText, 6));
    }

    if (ptr[0] >= val) {
        D_80139B70_scriptCtl.x = 0x34;
        D_80139B70_scriptCtl.y = 0x94;
        Results_DrawText_801372CC(Results_NthString_801361D8(D_80139B08_timeAttackText, 2));
        D_80139B70_scriptCtl.x = 0x8C;
        D_80139B70_scriptCtl.y = 0xB4;

        if (ptr[2] >= val) {
            Results_DrawText_801372CC(Results_NthString_801361D8(D_80139B08_timeAttackText, 3));
        } else if (ptr[1] >= val) {
            Results_DrawText_801372CC(Results_NthString_801361D8(D_80139B08_timeAttackText, 4));
        } else {
            Results_DrawText_801372CC(Results_NthString_801361D8(D_80139B08_timeAttackText, 5));
        }

        Hud_DrawRankIcon_8005F6BC(0x7C, 0xAC, val, ptr);
    }
}

// ---- Voice and scanlines --------------------------------------------------

void Results_PlayXA_80138660(void) {
    s32 track;

    if (D_800EC410_game.room == 0xFF) {
        Cd_PlayXA_80011F6C(0x17);
        return;
    }

    track = D_80139BBC_xaTrack;
    if (track != 0) {
        Cd_PlayXA_80011F6C(track);
    }
}

void Results_DrawScanlines_801386B8(void) {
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
    addpDrawScanlines(ot, p);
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
        addpDrawScanlines(ot, p);
        p += sizeof(ScanlineG2);
        setDrawTPage(p, 0, 1, getTPage(0, 2, 0, 0));
        addpDrawScanlines(ot, p);
        p += sizeof(ScanlineMode);
    }

    D_800EC410_game.prim = p;
    t = D_80139B50_jitterTimer;
    D_80139B50_jitterTimer = t - 1;

    if (t >= 11) {
        lim = 0;
        amp = 4;
    } else {
        lim = 10;
        amp = 4;

        if (t <= 0) {
            D_80139B50_jitterTimer = (rnd() % 200) + 20;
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
                addpDrawScanlines(ot, p);
                p += sizeof(DR_MOVE);
                r.x = 0;
                r.y = y;
                r.w = 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, (yoff + 0xFF));
                addpDrawScanlines(ot, p);
                p += sizeof(DR_MOVE);
            }

            if (off > 0) {
                r.x = 0;
                r.y = (yoff + 0xFF);
                r.w = 0x180 - off;
                r.h = 1;
                SetDrawMove(p, &r, off, y);
                addpDrawScanlines(ot, p);
                p += sizeof(DR_MOVE);
                r.x = 0;
                r.y = y;
                r.w = 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, (yoff + 0xFF));
                addpDrawScanlines(ot, p);
                p += sizeof(DR_MOVE);
            }
        }
    }

    D_800EC410_game.prim = p;
}

// ---- All clear and the swirl ----------------------------------------------

void Results_CheckAllCleared_80138AF0(void) {
    s16 ok;
    s32 i;

    ok = 1;

    for (i = 0; D_80139B54_allClearStages[i] > 0; i++) {
        if (Save_StageStatus_80096660(D_80139B54_allClearStages[i]) < 2) {
            ok = 0;
            break;
        }
    }

    D_80139592_allCleared = ok;
}

void Results_InitSwirlMesh_80138B60(void) {
    Unk80139E78 *p;
    s32 i;
    s32 j;
    s32 base;
    s32 r;

    D_80139E78_swirlMesh = (Unk80139E78 *)Mem_Smalloc_8008C17C(0x600);
    p = D_80139E78_swirlMesh;
    base = 0;

    for (i = 0; i < 12; i++) {
        for (j = 0; j < 16; j++) {
            r = (i * i * 300) / 144;
            p->x = ((rcos(base + (j << 8)) * r) >> 12) + 0xC0;
            p->y = ((rsin(base + (j << 8)) * r) >> 12) + 0x78;
            p->z = 0;
            p++;
        }

        base += 0x80;
    }
}

void Results_UpdateSwirlColors_80138C78(void) {
    Cell *p;
    Cell *c;
    Cell *l;
    Cell *r;
    s32 i;
    s32 x;
    s32 v;

    i = 12;
    p = (*(Cell **)&D_80139E78_swirlMesh) + 0xB0;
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

    p = (*(Cell **)&D_80139E78_swirlMesh);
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

void Results_DrawSwirl_80138E74(void) {
    POLY_G4 *poly;
    MESH_POINT *src;
    MESH_POINT *next;
    u32 *ot;
    s32 i;
    s32 j;

    poly = (POLY_G4 *)D_800EC410_game.prim;
    src = (*(MESH_POINT **)&D_80139E78_swirlMesh);
    ot = D_800EC410_game.ot + 0xFFF;
    Results_UpdateSwirlColors_80138C78();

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

// ---- Rank, voice and race reward ------------------------------------------

// Sets the model-hide bits (ctl+0x48), the XA track (ctl+0x4C; D_80139BBC_xaTrack in race mode 0x19) and the time-attack loop animation (ctl+0x50) for this results screen.
void Results_SelectVoiceAndRank_80138F8C(void) {
    s16 *p;
    s32 bestTimeRank;
    s32 clockRank;

    D_80139B70_scriptCtl.u.results.hideModels = 0;
    D_80139B70_scriptCtl.xaTrack = 0;
    D_80139B70_scriptCtl.resultLoopAnim = 0;

    if (D_800EC410_game.gameMode == GAME_MODE_RESULTS || D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK_RESULTS) {
        if (Save_StageStatus_80096660(STAGE_TRICK_CASTLE) > 0) {
            if (Save_ProgressByte_8009648C(4) != SAVE_PROGRESS_DONE) {
                D_80139B70_scriptCtl.u.results.hideModels |= 1;
            }
        }

        if (Save_StageStatus_80096660(STAGE_TRICK_CASTLE) > 0) {
            if (Save_ProgressByte_8009648C(5) != SAVE_PROGRESS_DONE) {
                D_80139B70_scriptCtl.u.results.hideModels |= 2;
            }
        }
    }

    switch (D_800EC410_game.gameMode) {
    case GAME_MODE_RESULTS:
        if (!(D_80139B70_scriptCtl.u.results.hideModels & 2)) {
            if (Save_StageStatus_80096660(D_800EC410_game.stage) >= 2) {
                D_80139B70_scriptCtl.xaTrack = 0x20;
            } else {
                D_80139B70_scriptCtl.xaTrack = 0x1F;
            }
        }
        break;
    case GAME_MODE_TIME_ATTACK_RESULTS:
        p = (s16 *)TimeAttack_RankTimes_80097F40(Room_Stage_80010CC0(D_800EC410_game.room));
        bestTimeRank = 0;
        clockRank = 0;

        if (p[0] < (u32)D_800EC410_game.stageClock) {
            D_80139B70_scriptCtl.resultLoopAnim = 4;

            if (!(D_80139B70_scriptCtl.u.results.hideModels & 2)) {
                D_80139B70_scriptCtl.xaTrack = 0x25;
            }
        } else {
            if (p[0] >= (u32)D_800EC410_game.bestTime) {
                bestTimeRank = 1;

                if (p[1] >= (u32)D_800EC410_game.bestTime) {
                    bestTimeRank = 2;

                    if (p[2] >= (u32)D_800EC410_game.bestTime) {
                        bestTimeRank = 3;
                    }
                }
            }

            if (p[0] >= (u32)D_800EC410_game.stageClock) {
                clockRank = 1;

                if (p[1] >= (u32)D_800EC410_game.stageClock) {
                    clockRank = 2;

                    if (p[2] >= (u32)D_800EC410_game.stageClock) {
                        clockRank = 3;
                    }
                }
            }

            if (bestTimeRank >= clockRank) {
                if ((u32)D_800EC410_game.stageClock < D_800EC410_game.bestTime) {
                    if (!(D_80139B70_scriptCtl.u.results.hideModels & 2)) {
                        D_80139B70_scriptCtl.xaTrack = 0x24;
                    }

                    D_80139B70_scriptCtl.resultLoopAnim = 3;
                } else {
                    D_80139B70_scriptCtl.xaTrack = 0;
                    D_80139B70_scriptCtl.resultLoopAnim = 8;
                }
            } else {
                switch (clockRank) {
                case 1:
                    D_80139B70_scriptCtl.xaTrack = 0x21;
                    D_80139B70_scriptCtl.resultLoopAnim = 5;
                    break;
                case 2:
                    D_80139B70_scriptCtl.xaTrack = 0x22;
                    D_80139B70_scriptCtl.resultLoopAnim = 6;
                    break;
                case 3:
                    D_80139B70_scriptCtl.xaTrack = 0x23;
                    D_80139B70_scriptCtl.resultLoopAnim = 7;
                    break;
                }

                if (D_80139B70_scriptCtl.u.results.hideModels & 2) {
                    D_80139B70_scriptCtl.xaTrack = 0;
                }
            }
        }
        break;
    case GAME_MODE_RACE_RESULTS:
        if (D_800EC410_game.transitionReq.h == TRANSITION_RESULTS) {
            D_80139BBC_xaTrack = 0x2A;
        } else {
            D_80139BBC_xaTrack = 0x29;
        }
        break;
    }
}

void Results_DrawEnvMapModel_80139304(s32 modelId, UnkArg *obj) {
    MATRIX mtx;
    UnkF4 *ptr;
    u8 *verts;

    Matrix_Identity_8004639C(&mtx);
    mtx.t[0] = obj->x;
    mtx.t[1] = obj->y;
    mtx.t[2] = obj->z;
    Matrix_RotateY_80014770(obj->rotY << 6, &mtx);
    CompMatrix(&D_800E7980_viewMatrix, &mtx, &mtx);
    ptr = &D_800F4CF0_itemModels[modelId];
    if (ptr->model->unkA != 0) {
        #ifdef APE_NATIVE
        verts = (u8 *)((uintptr_t)psx_scratchpad + 0x80);
        #else
        verts = (u8 *)0x1F800080;
        #endif
    } else {
        verts = D_800E7DC0_projVerts;
    }

    Model_ProjectRigid_800161E0((struct GadgetModel *)ptr, &mtx, (s32 *)verts);
    Model_EnvMapUVsRigid_80016D80((struct GadgetModel *)ptr);
    *(u8 *)0x1F8003F4 = 2;
    Model_DrawEnvMap_8001CE74(D_800EC418_gameOt, (struct ProjVertXY *)verts, (BoundModel *)ptr);
}

// Five copies of shared model 0xD spin in a row. In rooms 0x13 and 0x24 only once
// race flags 0x18 are both set; in any other room always.
void Results_DrawRaceReward_801393F0(void) {
    Unk80139304 obj;
    s32 i;

    switch (D_800EC410_game.room) {
    case ROOM_DIMA1:
        if ((Save_RaceFlags_80096590(ROOM_DIMA1) & (RACE_FLAG_FIRST_WIN | RACE_FLAG_WON)) != (RACE_FLAG_FIRST_WIN | RACE_FLAG_WON)) {
            return;
        }
        break;
    case ROOM_DIMB1:
        if ((Save_RaceFlags_80096590(ROOM_DIMB1) & (RACE_FLAG_FIRST_WIN | RACE_FLAG_WON)) != (RACE_FLAG_FIRST_WIN | RACE_FLAG_WON)) {
            return;
        }
        break;
    }

    for (i = 0; i < 5; i++) {
        obj.x = (i * 0x100) - 0x200;
        obj.y = 0;
        obj.z = 0x500;
        obj.rotY = D_800EC410_game.frame + i * 8;
        Results_DrawEnvMapModel_80139304(0xD, (UnkArg *)&obj);
    }
}
