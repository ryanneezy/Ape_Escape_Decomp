// new_gadget.c: the new gadget screen (mode 0x10), 0x80136000-0x801388B4, NewGadget_LookAt_80136000 ..
// NewGadget_DrawScanlines_8013848C in address order (16 functions). One of the developers' original files,
// recovered from the link layout: it opens the overlay, at its load address; it runs to the end of the overlay's
// code, where the data begins. Every object starts 16-aligned here, so only 4 of its
// function starts could begin an object unseen (16-aligned, no padding before them); the rodata order ties 3 of
// them to the functions before it and the other one shows nothing either way, so it is one file as far as the
// layout shows. The file name is ours: no string in the overlay names a source file. It builds in 3 parts
// because no single setting of this build reproduces the whole file: most of it with GCC 2.8.1 -O2
// -G0 -mhard-float and gas; NewGadget_Main_80136208: GCC 2.8.1 -O2 -G0 with maspsx;
// NewGadget_CopyVramTile_80137D48: GCC 2.8.1 -O2 -G0 -fno-schedule-insns with gas.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_SetDrawMove
#define DECLARES_SetDrawStp
#define DECLARES_VectorNormalSS
#include "ctx.h"
#include "scriptctl.h"
#include "roomgrid.h"
#include "game.h"
#include "gadget.h"
#include "pad.h"
#include "roommodel.h"
#include "tag24.h"
#include "libgpu.h"
#include "scanline.h"
#include "ottag.h"
#include "zako.h"
#include "matrix.h"
#include "cd.h"
#include "mem.h"
#include "sound.h"
#include "hud.h"
#include "libgte.h"
#include "libetc.h"
#include "collision.h"

// Declared as taking p as void * (Sony's declaration in libgpu.h: void SetDrawMove(DR_MOVE *p, RECT *rect, int x, int
// y)): the shipped code in this file needs it.
extern void SetDrawMove(void *, RECT *, s32, s32);

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawStp(DR_STP *p, int pbw)): the shipped code
// in this file needs it.
extern void SetDrawStp(u8 *, s32);

// Declared as returning void and taking v0 as s16 * and v1 as void * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalSS(s16 *, void *);

#define ABS(x) ((x) < 0 ? -(x) : (x))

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
typedef struct TEnt {
    s16 unk0;
    s16 unk2;
    s16 unk4;
    s16 unk6;
} TEnt;

typedef struct TTab {
    s32 count;
    TEnt ents[1];
} TTab;

typedef struct Event {
    u16 x;                              // text event x
    u16 y;                              // text event y
    u16 stringIdx;                      // index of the event's string (NewGadget_NthString_801361D8; read only by types 0 and 1)
    s8 type;                            // draw kind: 0 NewGadget_DrawText, 1 NewGadget_PrintBold, 2 NewGadget_DrawGadget
    s8 enabled;                         // 1 = drawn, 0 = skipped, negative ends the list
} Event;

typedef struct Sys {
    u8 pad0[0x128];
    u16 unk128;
} Sys;

typedef struct {
    u8 unk00[0x1C];
    u16 unk1C;
} Thing;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
RECT D_801388C0_clearRect = { 0, 0, 384, 512 };
ScriptCtl D_80138CE0_scriptCtl;
// The screen's file list: entry 2's file id (also reached as D_80138A04_gadgetFile) is the new gadget's, entry 1's
// changes for one of them.
LoadEntry D_801389F4_loadList[] = {
    { 79, 2, 0x80146000 }, { 44, 1, 0x80154000 }, { 47, 0, 0x80154000 }, { 0, -1, 0 },
};
s16 D_801389F0_state = 0;
extern s16 D_80138A04_gadgetFile;
extern s32 D_80138D28_gadgetId;
s16 D_80138BCC_loading = 1;
s16 D_80138BCE_waitTimer = 0;
extern ScriptModel D_80138D40_models[];
s16 D_80138AA4_scriptGadget7[] = {
    64, -64, 0, -256, 1, 128, 512, 0, -4096, 1, 0, 1, 81, 0, -256, -600, 80, -40, -160, 1920, 768, 960, 448, 110,
    512, 448, 30, 512, 192, 0, 832, 448, 60, 512, 16320, 0,
};
s16 D_80138A14_script[] = {
    64, 900, 0, -340, 1, 128, 1400, 0, 700, 1, 0, 1, 65, 932, 0, 128, 1, 129, 4096, 0, 0, 1, 1, 1, 81, 1276, -336,
    40, 80, 400, 0, 240, 385, 1, 768, 960, 448, 110, 512, 83, 1156, -276, -220, 20, 82, 120, -160, -420, 20, 448,
    30, 512, 192, 0, 320, 1, 448, 60, 512, 320, 2, 448, 120, 512, 320, 0, 832, 448, 60, 512, 16320, 0,
};
u8 D_80138BD0_glyphWidths[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 12, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 13, 15, 15, 15, 13, 13, 15, 15, 15, 15, 15, 15,
    13, 15, 15, 15, 15, 15, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 11, 11, 15, 15, 15, 13, 13, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 12, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 13, 13, 13, 13, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 13, 13, 13, 13, 15,
};
extern s32 D_80138D3C_scriptCtlCounter;
Event D_80138BBC_textEvents[] = { { 0, 0, 0, 2, 0 }, { 0, 0, 0, 0, -1 } };
u8 D_80138AEC_strings[] = {
    26, 48, 56, 67, 62, 126, 0, 24, 187, 69, 52, 255, 56, 61, 69, 52, 61, 67, 52, 51, 255, 48, 255, 61, 52, 70,
    255, 54, 48, 51, 54, 52, 67, 172, 0, 24, 67, 187, 66, 255, 50, 48, 59, 59, 52, 51, 255, 38, 48, 67, 52, 65,
    255, 29, 52, 67, 172, 0, 24, 67, 187, 66, 255, 50, 48, 59, 59, 52, 51, 255, 28, 62, 61, 58, 52, 72, 255, 33,
    48, 51, 48, 65, 172, 0, 24, 67, 187, 66, 255, 50, 48, 59, 59, 52, 51, 255, 34, 59, 56, 61, 54, 34, 55, 62, 67,
    172, 0, 24, 67, 187, 66, 255, 50, 48, 59, 59, 52, 51, 255, 19, 48, 66, 55, 255, 23, 62, 62, 63, 172, 0, 24, 67,
    187, 66, 255, 50, 48, 59, 59, 52, 51, 255, 31, 65, 62, 63, 52, 59, 59, 52, 65, 172, 0, 24, 67, 187, 66, 255,
    50, 48, 59, 59, 52, 51, 255, 33, 18, 255, 18, 48, 65, 172, 0, 35, 65, 72, 255, 56, 67, 255, 62, 68, 67, 255,
    56, 61, 255, 67, 55, 52, 255, 67, 65, 48, 56, 61, 56, 61, 54, 255, 65, 62, 62, 60, 172, 0, 0, 0,
};
extern u32 *D_80138D10_scriptCtlCounterLimits;
extern void *D_80138D2C_xaTrack;
s32 D_80138CD0_jitterTimer = 90;

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addpDrawText(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline u16 rnd(void) {
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    return D_800AE9D0_rand1 >> 8;
}

static inline void addpDrawScanlines(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

s32 NewGadget_Update_80136954(void);
void NewGadget_RunScript_801374CC(void);
void NewGadget_AddDrawStp_80137CD0(void);
void NewGadget_CopyVramTile_80137D48(s32 tile);
void NewGadget_UpdateModels_80137DEC(ScriptModel *arr);
void NewGadget_DrawGadget_801380D4(void);
void NewGadget_SetCounterLimits_801383B4(void);
void NewGadget_PlayXA_80138464(void);
void NewGadget_DrawScanlines_8013848C(void);

// ---- Helpers --------------------------------------------------------------

void NewGadget_LookAt_80136000(SVECTOR *eye, SVECTOR *target) {
    VECTOR dir;
    VECTOR unit;
    MATRIX scaleMtx;
    VECTOR scale;
    s32 x0;
    s32 z0;
    s32 y1;
    s32 n;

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
    x0 = -unit.vx;
    z0 = unit.vz;
    dir.vy = target->vy - eye->vy;
    VectorNormal(&dir, &unit);
    y1 = unit.vy;
    n = SquareRoot0(unit.vz * unit.vz + unit.vx * unit.vx);
    D_800E7980_viewMatrix.m[0][0] = z0;
    D_800E7980_viewMatrix.m[0][1] = 0;
    D_800E7980_viewMatrix.m[0][2] = x0;
    D_800E7980_viewMatrix.m[1][0] = (x0 * y1) >> 12;
    D_800E7980_viewMatrix.m[1][1] = n;
    D_800E7980_viewMatrix.m[1][2] = (-(y1 * z0)) >> 12;
    D_800E7980_viewMatrix.m[2][0] = (-(n * x0)) >> 12;
    D_800E7980_viewMatrix.m[2][1] = y1;
    D_800E7980_viewMatrix.m[2][2] = (n * z0) >> 12;
    ApplyMatrixLV(&D_800E7980_viewMatrix, (VECTOR *)D_800E7980_viewMatrix.t, (VECTOR *)D_800E7980_viewMatrix.t);
    CompMatrix(&D_800AF180_aspectMatrix, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
    Matrix_Identity_8004639C(&scaleMtx);
    scale.vx = 0x2000;
    scale.vy = 0x2000;
    scale.vz = 0x2000;
    ScaleMatrixL(&scaleMtx, &scale);
    CompMatrix(&scaleMtx, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
}

u8 *NewGadget_NthString_801361D8(u8 *p, s32 n) {
    s32 i;
    s32 t;

    i = 0;

    if (n > 0) {
        do {
            if (*p == 0) {
                i++;
            }

            t = i < n;
            p++;
        } while (t != 0);
    }

    return p;
}

// ---- Main loop ------------------------------------------------------------

// The new-gadget scene (mode 0x10; overlay bns.02D000). Its text: "I've
// invented a new gadget," "It's called Water Net / Monkey Radar / SlingShot /
// Dash Hoop / Propeller / RC Car," "Try it out in the training room." It sets
// mode 0x11 and, from the room it was entered with (2, 6, 15, 20, 30, 53, any
// other), loads room 0x62 / 0x5C / 0x5D / 0x5E / 0x60 / 0x61 / 0x5F. Reached
// from the level select when LevelSelect_EntryKind_80097798 returns 2. Seen in
// the running game: a level-select pick went mode 9 -> 0x10 -> 0x11 in room
// 0x5F, the training room.
s32 NewGadget_Main_80136208(void) {
    RECT rect;
    s32 k;
    s32 j;

    rect = D_801388C0_clearRect;
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    ClearImage(&rect, 0, 0, 0);
    SetGeomScreen(0x148);
    Light_SetMode_80015D78(0, 0, 0, 0);
    D_800EC060_roomGrid.fogScale = 0;
    D_800EC060_roomGrid.fogStart = 0x1000;
    D_800EC060_roomGrid.modelFarZ = 0x1000;
    DrawSync(0);
    D_80138D28_gadgetId = 0;

    switch (D_800EC410_game.room) {
    case ROOM_DINOWA1:
        D_800EC410_game.room = ROOM_TUTO7;
        D_80138CE0_scriptCtl.u.newGadget.gadgetId = 8;
        D_80138CE0_scriptCtl.xaTrack = 0x18;
        break;
    case ROOM_JUNGLE1:
        D_800EC410_game.room = ROOM_TUTO1;
        D_80138CE0_scriptCtl.u.newGadget.gadgetId = 2;
        D_80138A04_gadgetFile = 0x30;
        D_80138CE0_scriptCtl.xaTrack = 0x19;
        break;
    case ROOM_RUINSB1:
        D_800EC410_game.room = ROOM_TUTO2;
        D_80138CE0_scriptCtl.u.newGadget.gadgetId = 3;
        D_800F51E0_gadgets.slingAmmoFlash = 7;
        D_800F51E0_gadgets.slingAmmoGuided = 3;
        D_80138A04_gadgetFile = 0x31;
        D_80138CE0_scriptCtl.xaTrack = 0x1A;
        break;
    case ROOM_KAIGAN1:
        D_800EC410_game.room = ROOM_TUTO3;
        D_80138CE0_scriptCtl.u.newGadget.gadgetId = 4;
        D_80138A04_gadgetFile = 0x32;
        D_80138CE0_scriptCtl.xaTrack = 0x1B;
        break;
    case ROOM_SNOWYB1:
        D_800EC410_game.room = ROOM_TUTO5;
        D_80138CE0_scriptCtl.u.newGadget.gadgetId = 6;
        D_80138A04_gadgetFile = 0x33;
        D_80138CE0_scriptCtl.xaTrack = 0x1C;
        break;
    case ROOM_MACHIA1:
        D_800EC410_game.room = ROOM_TUTO6;
        D_80138CE0_scriptCtl.u.newGadget.gadgetId = 7;
        D_801389F4_loadList[1].file = 0x24;
        D_801389F4_loadList[2].file = 0x34;
        D_80138CE0_scriptCtl.xaTrack = 0x1D;
        break;
    default:
        D_800EC410_game.room = ROOM_TUTO4;
        D_80138CE0_scriptCtl.u.newGadget.gadgetId = 5;
        D_80138A04_gadgetFile = 0x35;
        D_80138CE0_scriptCtl.xaTrack = 0x1E;
        break;
    }

    Load_StartList_80011194(D_801389F4_loadList);
    D_800EC410_game.bufIdx = 0;
    D_80138CE0_scriptCtl.clut = 0x3FDF;
    D_80138CE0_scriptCtl.tpage = 0x26;
    D_80138CE0_scriptCtl.scale = 0x20;
    D_80138CE0_scriptCtl.eye.vz = -0x1000;
    D_801389F0_state = 0;
    D_80138CE0_scriptCtl.eye.vx = 0;
    D_80138CE0_scriptCtl.eye.vy = 0;
    D_80138CE0_scriptCtl.target.vx = 0;
    D_80138CE0_scriptCtl.target.vy = 0;
    D_80138CE0_scriptCtl.target.vz = 0;
    D_800EC410_game.db[1].draw.isbg = 1; // DRAWENV isbg
    D_800EC410_game.db[0].draw.isbg = 1; // DRAWENV isbg
    D_800EC410_game.db[1].draw.r0 = 0; // DRAWENV r0
    D_800EC410_game.db[0].draw.r0 = 0; // DRAWENV r0
    D_800EC410_game.db[1].draw.g0 = 0; // DRAWENV g0
    D_800EC410_game.db[0].draw.g0 = 0; // DRAWENV g0
    D_800EC410_game.db[1].draw.b0 = 8; // DRAWENV b0
    D_800EC410_game.db[0].draw.b0 = 8; // DRAWENV b0
    D_800EC410_game.gameMode = GAME_MODE_TRAINING;

    do {
        Pad_Update_80013254(0);
        D_800EC410_game.frame++;
        Gfx_SwapBuffers_8005DF78();
        D_80138CE0_scriptCtl.ot = &D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;

// ScriptModel fields as NewGadget_Update_80136954 and NewGadget_RunScript_801374CC use them:
//   dirToX: facing lerp destination x
//   dirToY: facing lerp destination y
//   dirToZ: facing lerp destination z
//   posToX: position lerp destination x
//   posToY: position lerp destination y
//   posToZ: position lerp destination z
// ScriptModel fields as NewGadget_Update_80136954 and NewGadget_UpdateModels_80137DEC use them:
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
        if (NewGadget_Update_80136954() < 0) {
            break;
        }

        DrawSync(0);
        VSync(2);

        switch (D_801389F0_state) {
        case 1:
            k = D_80138CE0_scriptCtl.wipePhase;
            if (k == SCRIPT_WIPE_START) {
                NewGadget_AddDrawStp_80137CD0();
                PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
                PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
                D_80138CE0_scriptCtl.wipePhase = SCRIPT_WIPE_RUNNING;
                D_80138CE0_scriptCtl.wipeBuf = D_800EC410_game.bufIdx;
            } else if (k == SCRIPT_WIPE_RUNNING) {
                D_800EC410_game.db[1].draw.isbg = 0; // DRAWENV isbg
                D_800EC410_game.db[0].draw.isbg = 0; // DRAWENV isbg
                PutDispEnv(&D_800EC410_game.db[D_80138CE0_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_80138CE0_scriptCtl.wipeBuf ^ 1)].draw);
            } else if (k == SCRIPT_WIPE_DONE) {
                PutDispEnv(&D_800EC410_game.db[D_80138CE0_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_80138CE0_scriptCtl.wipeBuf ^ 1)].draw);
                D_800EC410_game.db[1].draw.isbg = 1; // DRAWENV isbg
                D_800EC410_game.db[0].draw.isbg = 1; // DRAWENV isbg
                D_801389F0_state = k;
            }
            break;
        case 3:
            j = D_80138CE0_scriptCtl.wipePhase;
            if (j == SCRIPT_WIPE_START) {
                PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
                PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
                D_800EC410_game.db[1].draw.isbg = 0; // DRAWENV isbg
                D_800EC410_game.db[0].draw.isbg = 0; // DRAWENV isbg
                D_80138CE0_scriptCtl.wipePhase = SCRIPT_WIPE_RUNNING;
                D_80138CE0_scriptCtl.wipeBuf = D_800EC410_game.bufIdx;
            } else if (j == SCRIPT_WIPE_RUNNING) {
                PutDispEnv(&D_800EC410_game.db[D_80138CE0_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_80138CE0_scriptCtl.wipeBuf ^ 1)].draw);
            } else if (j == SCRIPT_WIPE_DONE) {
                PutDispEnv(&D_800EC410_game.db[D_80138CE0_scriptCtl.wipeBuf].disp);
                PutDrawEnv(&D_800EC410_game.db[(D_80138CE0_scriptCtl.wipeBuf ^ 1)].draw);
                D_801389F0_state = 4;
            }
            break;
        default:
            PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
            PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
            break;
        }

        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
        Cd_Manage_800125B8();
    } while (D_801389F0_state != 4);

    DrawSync(0);
    VSync(0);
    Cd_StopXA_8001231C();
    Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);
    Load_StartTable_80011104(LOAD_FROM_ROOM, D_800EC410_game.room);

    while (!Load_Poll_800116C0()) {
        Cd_Manage_800125B8();
    }

    return 0;
}

s32 NewGadget_Update_80136954(void) {
    s16 i;
    Table *base;
    RoomModel **pp;
    RoomModel *o;
    ScriptModel *t;
    s32 *q;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    s32 unused[2];

    switch (D_801389F0_state) {
    case 0:
        if (D_80138BCC_loading != 0 && Load_Poll_800116C0() < 0) {
            Sound_StopSEResetVolume_80086248();
            D_80138BCC_loading = 0;
        }

        D_80138BCE_waitTimer += 2;
        if (D_80138BCE_waitTimer < 0x79) {
            return 0;
        }

        if (D_80138BCC_loading != 0) {
            return 0;
        }

        D_80138BCE_waitTimer = 0;
        Room_SetAreaBoxes_800433A0(0);
        base = (Table *)PSX_RAM_PTR(0x80154000);
        pp = &D_800B4E24_roomModels;
        D_800EC410_game.modelTable = ((u8 *)base + base->ent[4].off * 4);
        D_800EC410_game.modelPlacements = (struct ModelPlacement *)(void *)((s32 *)base + base->ent[5].off + 1);
        D_800EC410_game.modelCount = ((s32 *)base)[base->ent[5].off];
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
            t = &D_80138D40_models[i];
            Model_Bind_80015AE0((SkinnedModel *)t, (u8 *)base + ((u16 *)base)[i * 2 + 2] * 4);
            q = (s32 *)(((u16 *)base)[i * 2 + 6] * 4 + PTOI(u32, base));
            t->animData = (u32 *)(q + *q + 1);
            t->anims = (AnimRange *)((s32 *)base + ((u16 *)base)[i * 2 + 6] + 1);
            t->animFrame = 0;
            t->anim = 0;
            t->loopAnim = 0;
            t->flags = 0;
        }

        NewGadget_SetCounterLimits_801383B4();

        if (D_80138CE0_scriptCtl.u.newGadget.gadgetId == 7) {
            D_80138CE0_scriptCtl.pc = D_80138AA4_scriptGadget7;
        } else {
            D_80138CE0_scriptCtl.pc = D_80138A14_script;
        }

        NewGadget_RunScript_801374CC();
        NewGadget_LookAt_80136000(&D_80138CE0_scriptCtl.eye, &D_80138CE0_scriptCtl.target);
        RoomModels_Draw_80016F54();
        NewGadget_UpdateModels_80137DEC(D_80138D40_models);
        D_801389F0_state = 1;
        D_80138CE0_scriptCtl.wipePhase = SCRIPT_WIPE_START;
        D_80138CE0_scriptCtl.wipeStep = 0;
        Sound_PlaySE_800878D0(0xAC);
        return 0;
    case 1:
        {
        OtBuf *buf;
        POLY_FT4 *p;
        s32 x, y;
        buf = (OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        p = (POLY_FT4 *)D_800EC410_game.prim;

        if (D_80138CE0_scriptCtl.wipeStep < 6) {
            x = D_80138CE0_scriptCtl.wipeStep * 3 * 64 / 5;
            if (x > 0xC0) {
                x = 0xC0;
            }

            y = 2;
        } else {
            y = (D_80138CE0_scriptCtl.wipeStep - 5) * 30;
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
        p->tpage = D_80138CE0_scriptCtl.wipeBuf ? 0x193 : 0x183;
        p->u0 = 0;
        p->v0 = 0;
        p->u1 = 0xC0;
        p->v1 = 0;
        p->u2 = 0;
        p->v2 = 0xFF;
        p->u3 = 0xC0;
        p->v3 = 0xFF;
        addp(&buf->ot[4095], p);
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
        p->tpage = D_80138CE0_scriptCtl.wipeBuf ? 0x190 : 0x180;
        p->u0 = 0;
        p->v0 = 0;
        p->u1 = 0xC0;
        p->v1 = 0;
        p->u2 = 0;
        p->v2 = 0xFF;
        p->u3 = 0xC0;
        p->v3 = 0xFF;
        addp(&buf->ot[4095], p);
        p++;
        D_800EC410_game.prim = p;

        if (++D_80138CE0_scriptCtl.wipeStep >= 0xB) {
            D_80138CE0_scriptCtl.wipePhase = SCRIPT_WIPE_DONE;
        }

        return 0;
        }
    case 2:
        NewGadget_RunScript_801374CC();
        NewGadget_LookAt_80136000(&D_80138CE0_scriptCtl.eye, &D_80138CE0_scriptCtl.target);
        RoomModels_Draw_80016F54();
        NewGadget_UpdateModels_80137DEC(D_80138D40_models);
        NewGadget_DrawScanlines_8013848C();

        if ((D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) || (s16)*D_80138CE0_scriptCtl.pc == 0x3FC0) {
            Sound_PlaySE_800878D0(0xAD);
            D_801389F0_state = 3;
            D_80138CE0_scriptCtl.wipePhase = SCRIPT_WIPE_START;
            D_80138CE0_scriptCtl.wipeStep = 10;
        }

        return 0;
    case 3:
        {
        OtBuf *buf;
        POLY_FT4 *p;
        s32 x, y;
        buf = (OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        p = (POLY_FT4 *)D_800EC410_game.prim;

        if (D_80138CE0_scriptCtl.wipeStep < 6) {
            x = D_80138CE0_scriptCtl.wipeStep * 3 * 64 / 5;
            if (x > 0xC0) {
                x = 0xC0;
            }

            y = 2;
        } else {
            x = 0xC0;
            y = (D_80138CE0_scriptCtl.wipeStep - 5) * 30;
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
        p->tpage = D_80138CE0_scriptCtl.wipeBuf ? 0x190 : 0x180;
        p->u0 = 0;
        p->v0 = 0;
        p->u1 = 0xC0;
        p->v1 = 0;
        p->u2 = 0;
        p->v2 = 0xFF;
        p->u3 = 0xC0;
        p->v3 = 0xFF;
        addp(&buf->ot[4095], p);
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
        p->tpage = D_80138CE0_scriptCtl.wipeBuf ? 0x193 : 0x183;
        p->u0 = 0;
        p->v0 = 0;
        p->u1 = 0xC0;
        p->v1 = 0;
        p->u2 = 0;
        p->v2 = 0xFF;
        p->u3 = 0xC0;
        p->v3 = 0xFF;
        addp(&buf->ot[4095], p);
        p++;
        *(u32 *)&p->r0 = 0;
        setlen(p, 3);
        p->code = GPU_CODE_TILE;
        p->x0 = 0;
        p->y0 = 0;
        ((TILE *)p)->w = 0x180;
        ((TILE *)p)->h = 0x80 - y;
        addp(&buf->ot[4095], p);
        p++;
        *(u32 *)&p->r0 = 0;
        setlen(p, 3);
        p->code = GPU_CODE_TILE;
        p->x0 = 0;
        p->y0 = y + 0x80;
        ((TILE *)p)->w = 0x180;
        ((TILE *)p)->h = 0x80 - y;
        addp(&buf->ot[4095], p);
        p++;
        *(u32 *)&p->r0 = 0;
        setlen(p, 3);
        p->code = GPU_CODE_TILE;
        p->x0 = 0;
        p->y0 = 0;
        ((TILE *)p)->w = 0xC0 - x;
        ((TILE *)p)->h = 0x100;
        addp(&buf->ot[4095], p);
        p++;
        *(u32 *)&p->r0 = 0;
        setlen(p, 3);
        p->code = GPU_CODE_TILE;
        p->x0 = x + 0xC0;
        p->y0 = 0;
        ((TILE *)p)->w = 0xC0 - x;
        ((TILE *)p)->h = 0x100;
        addp(&buf->ot[4095], p);
        p++;
        D_800EC410_game.prim = p;

        if (--D_80138CE0_scriptCtl.wipeStep < 0) {
            D_80138CE0_scriptCtl.wipePhase = SCRIPT_WIPE_DONE;
        }
        break;
        }
    }

    return 0;
}

// ---- Text -----------------------------------------------------------------

void NewGadget_DrawText_80137210(u8 *text) {
    POLY_FT4 *p = *(POLY_FT4 **)&D_800EC414_gamePrim;
    s32 x = D_80138CE0_scriptCtl.x, y = D_80138CE0_scriptCtl.y;
    s32 scale = D_80138CE0_scriptCtl.scale;
    u32 ch;

    for (; (ch = *text) != 0; text++) {
        s32 u, v;

        p->x1 = x + scale;
        p->x3 = x + scale;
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
        p->y2 = y + scale;
        p->y3 = y + scale;
        p->u1 = u + 15;
        p->u3 = u + 15;
        p->v2 = v + 15;
        p->v3 = v + 15;
        p->clut = D_80138CE0_scriptCtl.clut;
        p->tpage = D_80138CE0_scriptCtl.tpage;
        addpDrawText(D_80138CE0_scriptCtl.ot, p);
        p++;
        x += (D_80138BD0_glyphWidths[ch] * scale) / 16;
    }

    D_80138CE0_scriptCtl.x = x;
    (*(POLY_FT4 **)&D_800EC414_gamePrim) = p;
}

void NewGadget_PrintBold_80137330(s32 str) {
    Text_SetPos_8008DE90(D_80138CE0_scriptCtl.x, D_80138CE0_scriptCtl.y);
    Text_Print_8008DEA8((void *)str);
    Text_SetPos_8008DE90((D_80138CE0_scriptCtl.x + 1), D_80138CE0_scriptCtl.y);
    Text_Print_8008DEA8((void *)str);
}

// ---- Script ---------------------------------------------------------------

void NewGadget_AnimateTexture_801373A0(void) {
    s32 n = D_80138D3C_scriptCtlCounter;
    s32 k = 0;
    u8 *prim;
    OtTagBuf *buf;
    OtTag *ot;
    RECT r;

    if (n >= 6 && n < 100) {
        switch (n % 15) {
        case 0:
            k = 1;
            break;
        case 7:
            k = 2;
            break;
        }
    }

    if (k != 0) {
        prim = (u8 *)D_800EC410_game.prim;
        r.w = 0x10;
        r.h = 0x10;
        r.x = 0x230;
        buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        ot = &buf->ot[0xFFF];

        switch (k) {
        case 1:
            r.y = 0x70;
            break;
        case 2:
            r.y = 0xB0;
            break;
        }

        SetDrawMove(prim, &r, 0x230, 0x30);
        addPrim24(ot, prim);
        prim += sizeof(DR_MOVE);
        D_800EC414_gamePrim = prim;
    }
}

void NewGadget_RunScript_801374CC(void) {
    ScriptCtl *s;
    u16 *pc;
    u16 op;
    s16 n;
    s32 k;
    s32 d;
    s32 i;
    s32 v;
    Event *e;
    s32 found;
    s32 cnt;
    TEnt *t;

    s = &D_80138CE0_scriptCtl;
    pc = s->pc;
    found = 0;

    if (s->counterFlags & SCRIPT_COUNTER_RUN) {
        v = s->counter;
        cnt = ((TTab *)s->counterLimits)->count;
        t = ((TTab *)s->counterLimits)->ents;

        if (v <= 0xFFFE) {
            v++;
        }

        for (i = 0; i < cnt; i++) {
            if (t[i].unk2 >= v) {
                found = 1;
            }
        }

        D_80138CE0_scriptCtl.counter = v;

        if (!found) {
            D_80138CE0_scriptCtl.counterFlags |= SCRIPT_COUNTER_RELEASE;
        }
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
                D_80138D40_models[n].posToX = *pc++;
                D_80138D40_models[n].posToY = *pc++;
                D_80138D40_models[n].posToZ = *pc++;
                D_80138D40_models[n].posSteps = *pc;
                break;
            case 17:
                pc++;
                D_80138CE0_scriptCtl.eye.vx = *pc++;
                D_80138CE0_scriptCtl.eye.vy = *pc++;
                D_80138CE0_scriptCtl.eye.vz = *pc;
                break;
            case 16:
                pc++;
                D_80138CE0_scriptCtl.target.vx = *pc++;
                D_80138CE0_scriptCtl.target.vy = *pc++;
                D_80138CE0_scriptCtl.target.vz = *pc;
                break;
            case 19:
                pc++;
                D_80138CE0_scriptCtl.eyeToX = *pc++;
                D_80138CE0_scriptCtl.eyeToY = *pc++;
                D_80138CE0_scriptCtl.eyeToZ = *pc++;
                D_80138CE0_scriptCtl.eyeSteps = *pc;
                break;
            case 18:
                pc++;
                D_80138CE0_scriptCtl.targetToX = *pc++;
                D_80138CE0_scriptCtl.targetToY = *pc++;
                D_80138CE0_scriptCtl.targetToZ = *pc++;
                D_80138CE0_scriptCtl.targetSteps = *pc;
                break;
            }
            break;
        case 0x80:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                D_80138D40_models[n].dirToX = *pc++;
                D_80138D40_models[n].dirToY = *pc++;
                D_80138D40_models[n].dirToZ = *pc++;
                D_80138D40_models[n].dirSteps = *pc;
            }
            break;
        case 0x0:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                D_80138D40_models[n].flags = *pc;
            }
            break;
        case 0x140:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                D_80138D40_models[n].loopAnim = *pc;
            }
            break;
        case 0x180:
            n = op & 0x3F;
            if (n < 5) if (n >= 0) {
                pc++;
                k = (s16)*pc;
                D_80138D40_models[n].anim = k;
                D_80138D40_models[n].animFrame = D_80138D40_models[n].anims[k].start;
                D_80138D40_models[n].loopAnim = k;
            }
            break;
        case 0x1C0:
            pc++;
            D_80138CE0_scriptCtl.wait = (s16)*pc;
            break;
        case 0x200:
            if (D_80138CE0_scriptCtl.wait != 0) {
                D_80138CE0_scriptCtl.wait--;
                // goto done leaves the script loop from inside the switch; a flag or a copied tail changes the code; needed for the byte match
                goto done;
            }
            break;
        case 0xC0:
            pc++;
            D_80138BBC_textEvents[(s16)*pc].enabled = 1;
            break;
        case 0x100:
            pc++;
            D_80138BBC_textEvents[(s16)*pc].enabled = 0;
            break;
        case 0x240:
            D_80138CE0_scriptCtl.loopPc = pc + 1;
            break;
        case 0x280:
            pc = D_80138CE0_scriptCtl.loopPc;
            goto done;
        case 0x2C0:
            pc++;
            NewGadget_CopyVramTile_80137D48((s16)*pc++);
            continue;
        case 0x300:
            D_80138CE0_scriptCtl.counterFlags = SCRIPT_COUNTER_RUN;
            break;
        case 0x340:
            if (!(D_80138CE0_scriptCtl.counterFlags & SCRIPT_COUNTER_RELEASE)) {
                D_80138CE0_scriptCtl.wait--;
                goto done;
            }
            break;
        case 0x3C0:
            NewGadget_PlayXA_80138464();
            break;
        }

        pc++;
    }
done:
    D_80138CE0_scriptCtl.pc = pc;

    if (D_80138CE0_scriptCtl.u.newGadget.gadgetId != 7) {
        NewGadget_AnimateTexture_801373A0();
    }

    d = D_80138CE0_scriptCtl.eyeSteps;
    if (d > 0) {
        s32 dx, dy, dz;
        dx = (D_80138CE0_scriptCtl.eyeToX - D_80138CE0_scriptCtl.eye.vx) / d;
        dy = (D_80138CE0_scriptCtl.eyeToY - D_80138CE0_scriptCtl.eye.vy) / d;
        dz = (D_80138CE0_scriptCtl.eyeToZ - D_80138CE0_scriptCtl.eye.vz) / d;
        D_80138CE0_scriptCtl.eyeSteps = --d;
        D_80138CE0_scriptCtl.eye.vx += dx;
        D_80138CE0_scriptCtl.eye.vy += dy;
        D_80138CE0_scriptCtl.eye.vz += dz;
    }

    d = D_80138CE0_scriptCtl.targetSteps;
    if (d > 0) {
        s32 dx, dy, dz;
        dx = (D_80138CE0_scriptCtl.targetToX - D_80138CE0_scriptCtl.target.vx) / d;
        dy = (D_80138CE0_scriptCtl.targetToY - D_80138CE0_scriptCtl.target.vy) / d;
        dz = (D_80138CE0_scriptCtl.targetToZ - D_80138CE0_scriptCtl.target.vz) / d;
        D_80138CE0_scriptCtl.targetSteps = --d;
        D_80138CE0_scriptCtl.target.vx += dx;
        D_80138CE0_scriptCtl.target.vy += dy;
        D_80138CE0_scriptCtl.target.vz += dz;
    }

    // do/while(0): the extra loop depth swaps the registers of e and the cursor base (s1/s2); needed for the byte match
    do {
    for (e = D_80138BBC_textEvents; e->enabled >= 0; e++) {
        if (e->enabled == 0) {
            continue;
        }

        D_80138CE0_scriptCtl.x = e->x;
        D_80138CE0_scriptCtl.y = e->y;

        switch (e->type) {
        case 0:
            NewGadget_DrawText_80137210(NewGadget_NthString_801361D8(D_80138AEC_strings, e->stringIdx));
            break;
        case 1:
            NewGadget_PrintBold_80137330(PTOI(s32, (NewGadget_NthString_801361D8(D_80138AEC_strings, e->stringIdx))));
            break;
        case 2:
            NewGadget_DrawGadget_801380D4();
            break;
        }
    }
    } while (0);
}

// ---- VRAM helpers ---------------------------------------------------------

void NewGadget_AddDrawStp_80137CD0(void) {
    u8 *prim = (u8 *)D_800EC410_game.prim;
    OtTagBuf *buf;
    OtTag *ot;

    SetDrawStp(prim, 1);
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    ot = &buf->ot[0xFFF];
    addPrim24(ot, prim);
    D_800EC410_game.prim = prim + sizeof(DR_STP);
}

void NewGadget_CopyVramTile_80137D48(s32 tile) {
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

// ---- The gadget model -----------------------------------------------------

void NewGadget_UpdateModels_80137DEC(ScriptModel *arr) {
    u8 m[8];
    s32 i;
    s32 dx, dy, dz;
    s32 n;
    s32 m1;
    AnimRange *tbl;
    ScriptModel *p;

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
            p->animFrame = tbl[p->loopAnim].start;
            p->anim = p->loopAnim;
        }

        Model_PoseBones_800157A0((SkinnedModel *)p, 1);
        Model_ProjectVerts_80016A80((SkinnedModel *)p);
        Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)p);
    }
}

// Draws the gadget being handed over (id = D_80138D28_gadgetId, i.e. D_80138CE0_scriptCtl.u.newGadget.gadgetId at 0x80138CE0 + 0x48, set from the room in NewGadget_Main).
void NewGadget_DrawGadget_801380D4(void) {
    MATRIX m;
    SVECTOR v2;
    SVECTOR v;
    MATRIX m2;
    s32 state;
    u32 *elem;
    s32 f;

    D_800E7980_viewMatrix = D_800AF180_aspectMatrix;
    m = D_800AE920_identityMatrix;
    m.t[0] = 0x40;
    m.t[1] = 0x10;
    m.t[2] = 0x148;
    state = D_80138D28_gadgetId;
    elem = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    RotMatrixZ(0x8C8, &m);
    RotMatrixY(D_800EC410_game.frame << 4, &m);

    switch (state) {
    case 2:
        f = D_800EC410_game.frame << 6;
        memset(&v, 0, 8);
        v.vx = rsin(f);
        v.vz = rcos(f);
        v2 = v;
        m.t[1] = 0x56;
        m.t[2] = 0x200;
        Radar_DrawGadgetModel_8009A654(&m, &m, &v2, D_800EC410_game.frame << 7);
        return;
    case 7:
        m.t[2] = 0x200;
        Model_ProjectRigid_800161E0(&D_800EC190_rcRemoteModel[0], &m, D_800E7DC0_projVerts);
        Model_Draw_80017CF4(elem, D_800E7DC0_projVerts, (BoundModel *)&D_800EC190_rcRemoteModel[0]);
        m.t[0] += 0x40;
        m.t[1] += 0x40;
        RotMatrixX(0x800, &m);
        Model_ProjectRigid_800161E0(&D_800EC190_rcRemoteModel[4], &m, D_800E7DC0_projVerts);
        Model_Draw_80017CF4(elem, D_800E7DC0_projVerts, (BoundModel *)&D_800EC190_rcRemoteModel[4]);
        return;
    case 5:
        Matrix_Identity_8004639C(&m2);
        m2.t[1] = -0xC8;
        v.vx = 0x400;
        v.vy = 0;
        v.vz = 0;
        RotMatrixZYX(&v, &m2);
        CompMatrix(&m, &m2, &m2);
        MagicPunch_Draw_8007CB40(&m2, 0x555, 0);
        return;
    default:
        Model_ProjectRigid_800161E0(&D_800EC120_gadgetModels[state], &m, D_800E7DC0_projVerts);
        Model_Draw_80017CF4(elem, D_800E7DC0_projVerts, (BoundModel *)&D_800EC120_gadgetModels[state]);
        break;
    }
}

// Stores the 0x80154000 file's section at +0x1C in D_80138D10_scriptCtlCounterLimits (D_80138CE0_scriptCtl.counterLimits, read by NewGadget_RunScript_801374CC). Called from NewGadget_Update_80136954.
void NewGadget_SetCounterLimits_801383B4(void) {
    Thing *base = (Thing *)PSX_RAM_PTR(0x80154000);
    D_80138D10_scriptCtlCounterLimits = (u32 *)((u8 *)base + (base->unk1C * 4));
}

// ---- Text, voice and scanlines --------------------------------------------

s32 NewGadget_CenterTextX_801383D4(u8 *text) {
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

void NewGadget_PlayXA_80138464(void) {
    Cd_PlayXA_80011F6C(PTOI(s32, D_80138D2C_xaTrack));
}

void NewGadget_DrawScanlines_8013848C(void) {
    RECT r;
    u8 *p;
    u32 *ot;
    s32 c, i, j, d, y;
    s32 t, lim, off;
    s32 amp;

    p = (u8 *)D_800EC410_game.prim;
    r.x = 0;
    r.y = 0xFE;
    r.w = 0x180;
    r.h = 1;
    ot = D_800EC410_game.ot;
    SetDrawMove(p, &r, 0, 0xFF);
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
    t = D_80138CD0_jitterTimer;
    D_80138CD0_jitterTimer = t - 1;

    if (t >= 11) {
        lim = 0;
        amp = 4;
    } else {
        lim = 10;
        amp = 4;

        if (t <= 0) {
            D_80138CD0_jitterTimer = (rnd() % 200) + 20;
        }
    }

    y = (D_800EC410_game.bufIdx != 0) << 8;
    for (j = 0; j < 0x100; j += 2, y += 2) {
        if ((rnd() % 100) <= lim) {
            off = rnd() % amp + amp / 2;
            if (off < 0) {
                r.x = -off;
                r.y = 0xFF;
                r.w = off + 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, y);
                addpDrawScanlines(ot, p);
                p += sizeof(DR_MOVE);
                r.x = 0;
                r.y = y;
                r.w = 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, 0xFF);
                addpDrawScanlines(ot, p);
                p += sizeof(DR_MOVE);
            }

            if (off > 0) {
                r.x = 0;
                r.y = 0xFF;
                r.w = 0x180 - off;
                r.h = 1;
                SetDrawMove(p, &r, off, y);
                addpDrawScanlines(ot, p);
                p += sizeof(DR_MOVE);
                r.x = 0;
                r.y = y;
                r.w = 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, 0xFF);
                addpDrawScanlines(ot, p);
                p += sizeof(DR_MOVE);
            }
        }
    }

    D_800EC410_game.prim = p;
}
