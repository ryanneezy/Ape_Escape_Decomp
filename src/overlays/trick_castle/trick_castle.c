// trick_castle.c: Trick Castle's room code: its enemies, mechanisms and the boss room, 0x8013D000-0x801448C4,
// TrickCastle_RemoveCutsceneActors_8013D000 .. Mechanism_LoopSEUpdate_80144870 in address order (117 functions).
// One of the developers' original files, recovered from the link layout: it opens the overlay, at its load address;
// it runs to the end of the overlay's code, where the data begins. Every object starts
// 16-aligned here, so only 24 of its function starts could begin an object unseen (16-aligned, no padding before
// them); the rodata order ties 7 of them to the functions before it and the other 17 show nothing either way, so it
// is one file as far as the layout shows. The file name is ours: no string in the overlay names a source file. One
// setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Mechanism_GetState_8005BB7C
#define DECLARES_Save_ProgressByte_8009648C
#define DECLARES_Zako_StepSpeedRamp_80056DE4
#define DECLARES_RotMatrixYXZ
#include "ctx.h"
#include "zako.h"
#include "game.h"
#include "player.h"
#include "roomobj.h"
#include "zakoshots.h"
#include "roommodel.h"
#include "ottag.h"
#include "libgpu.h"
#include "collision.h"
#include "effect.h"
#include "card.h"
#include "matrix.h"
#include "sound.h"
#include "gadget.h"
#include "camera.h"
#include "libgte.h"

// Declared as returning int (the definition returns s16): the shipped code in this file needs it.
int Mechanism_GetState_8005BB7C(s32 idx);

// Declared as returning int (the definition returns u32): the shipped code in this file needs it.
int Save_ProgressByte_8009648C(u32 idx);

// Declared as taking maxSpeed as s32 and accel and decel as s16 (the definition takes s16, s32 and s32): the shipped
// code in this file needs it.
s32 Zako_StepSpeedRamp_80056DE4(Zako *z, s32 maxSpeed, s16 accel, s16 decel);

// Declared as taking r as s16 * (Sony's declaration in libgte.h: MATRIX *RotMatrixYXZ(SVECTOR *r, MATRIX *m)): the
// shipped code in this file needs it.
MATRIX *RotMatrixYXZ(s16 *r, MATRIX *m);

#define RND() ((((s32)((u32)(u16)(D_800AE9D0_rand1 = (u16)(D_800AE9D0_rand1 * 5 + 1)) >> 8)) - 0x80) / 4)

#define RAND0() (t = D_800AE9D0_rand1 * 5 + 1, D_800AE9D0_rand1 = t, t >> 8)

#define RAND1() (t = D_800AE9D2_rand2 * 5 + 1, D_800AE9D2_rand2 = t, t >> 8)

#define ABS(x) ((x) < 0 ? -(x) : (x))

#define ABS_SIDEHAZARDUPDATE(x) __builtin_abs(x)

typedef struct InitEffectSlotsEntry {
    u8 unk00[0x10];
    u8 timer;                           // frames left, 0 = free slot
    u8 prev;                            // slot of the previous entry of the trail (the ribbon draws a quad to it)
    s8 zakoSlot;                        // D_800E6A20_zako slot that owns the entry, -1 = none
    u8 type;                            // index into D_80144950_effectHandlers: 0 ribbon, 1 drift, 2 ring
} InitEffectSlotsEntry;

typedef struct {
    OtTag tag;
    u32 c0;
    u32 xy0;
    u32 c1;
    u32 xy1;
    u32 c2;
    u32 xy2;
    u32 c3;
    u32 xy3;
} PolyG4;

typedef struct {
    Bytes8 pos;                          // first 8 bytes: the position (ring centre, drift position, ribbon's first edge point)
    Bytes8 unk08;
    s8 timer;                           // frames left, 0 = free; frames left (8, or 0x10 for kind 2)
    s8 prev;                            // the `prev` argument: slot the ribbon joins
    s8 zakoSlot;                        // owning zako slot (index into D_800E6A20_zako)
    s8 type;                            // handler index (0 ribbon, 1 drift, 2 ring)
} AddEffectEntry;

typedef struct Anim {
    Bytes8 h[2];
    s8 timer;                           // frames left; passed (minus 1) as the fade of each edge
    s8 prev;                            // slot of the entry the ribbon joins
    s8 zakoSlot;                        // owning zako slot (type 0x3C draws mode 8)
    s8 unk13;
} Anim;

typedef struct Unk8013D740 {
    u16 x;                              // position, passed to Effect_Spawn(0x2B)
    u16 y;                              // see x
    u16 z;                              // see x
    u16 unk6;
    u16 moveX;                          // added to x per frame
    u16 moveY;                          // added to y per frame
    u16 moveZ;                          // added to z per frame
} Unk8013D740;

typedef struct {
    s16 x, y, z;
    u8 pad6[0x10 - 6];
    s8 size;
} Ring;

typedef struct Unk80144F38 {
    char pad0[0x24];
    s32 posX;                           // 0x24 position (object header posX)
    s32 posY;                           // 0x28 posY
    s32 posZ;                           // 0x2C posZ
    char pad30[0x5C - 0x30];
    s16 animFrame;                      // 0x5C animFrame
    char pad5E[2];
    Bytes8 dir;                          // 0x60 facing, copied from the zako's dir
    char pad68[0x70 - 0x68];
    s16 velX;                           // velocity x, added to posX per frame (halved on each bounce)
    s16 velY;                           // velocity y: +4 per frame (gravity), negated / 3 on a bounce
    s16 velZ;                           // velocity z
    s16 bounces;                        // ground hits so far; the piece stops at 2
} Unk80144F38;

typedef struct Entity {
    u8 pad0[0x14];
    MATRIX *boneMats;                       // 0x14 per-bone matrices
    u8 pad18[4];
    u8 rootTrans[8];                    // 0x1C root-bone translation (Model_PoseBones_800157A0 writes it from bone 1's pose matrix); used as the dust / effect position
    s32 posX;                           // 0x24 posX
    s32 posY;                           // 0x28 posY
    s32 posZ;                           // 0x2C posZ
    u8 pad30[0x30];
    u8 dir[0x10];                       // 0x60 facing (Matrix_FromDirXZ input)
    s16 velX;                           // velocity x
    s16 velY;                           // velocity y, +4 per frame
    s16 velZ;                           // velocity z
    s16 bounces;                        // ground hits; 2 = stopped and not drawn
} Entity;

typedef struct Particle {
    u16 x;
    u16 y;
    u16 z;
    u16 pad[5];
} Particle;

typedef struct Unk80145D40 {
    u16 x;                              // point x (the zako's posX)
    u16 y;                              // point y (posY + 0x12C)
    u16 z;                              // point z
    char pad6[10];
} Unk80145D40;

typedef struct SubA {
    char pad0[0xC];
    u16 unkC;
} SubA;

typedef struct SubB {
    u8 unk00[4];
    u16 unk04;
} SubB;

typedef struct {
    s16 unk00;
    s16 unk02;
    s16 unk04;
    s16 unk06;
    s16 unk08;
    s16 unk0A;
    s16 unk0C;
    s16 unk0E;
    s16 unk10;
} Actor;

typedef struct {
    short field0, state, object, counter, entry, fieldA, offsetZ, value;
} Task;

typedef struct {
    s16 unk0, state, index, counter, channel, kind, value;
} SpinRampInitTask;

typedef struct {
    u8 pad0[0xC];
    s16 scale;
    u8 padE[4];
    u16 flags12;
    u8 pad14[4];
    u16 flags18;
    u8 pad1A[2];
    s16 state;
    u8 pad1E[14];
    s16 unk2C, unk2E;
    u8 pad30[6];
    s16 unk36;
} SpinRampInitEntry;

typedef struct {
    s16 unk0, state;
    u8 pad4[20];
} Channel;

typedef struct {
    u8 pad0[0x214];
    SpinRampInitEntry *entries;
    u8 pad218[0x10];
    Channel *channels;
} Extra;

typedef struct HideOnFlagInitEntry {
    s32 type;                           // 0x00 trigger zone type (Room_CheckTriggerZones' Zone.type); type-3 zones are disabled (set to 0) once D_800AFB00_slideZFlag is set
    u8 pad4[0x24];
} HideOnFlagInitEntry;

typedef struct HideOnFlagInitActor {
    u8 pad0[0xC];
    s16 model;                          // index into D_800B4E24_roomModels hidden (areaMask 0) when the flag is set, < 0 = none
} HideOnFlagInitActor;

typedef struct { s16 p0,state,p4,timer,p8,pA,index,limit,ready; } BossRoomUpdateActor;

typedef struct {
    s16 unk0, state, unk4, timer, index1, index2;
    u8 padC[8];
    s16 active;
} Object;

typedef struct {
    u8 pad0[0x228];
    Channel *entries;
} Context;

typedef struct Cmd {
    s8 pad0[6];
    s16 scale;                          // current scale, 0x1000 = size 1
    s16 axis;                           // 0 x, 1 z, else y
} Cmd;

typedef struct Room33WobbleOnHitUpdateActor {
    s16 unk0;
    s16 state;
    s16 idx;
    s16 timer;
    s16 unk8;
    s16 unkA;                           // used both as the wobble length in frames (timer start and divisor, :40/:55) and as the first room model index (rotated by +angle, :60-65)
    s16 model2;                         // room model wobbled the opposite way (-angle), < 0 = none
    s16 unkE;
} Room33WobbleOnHitUpdateActor;

typedef struct { s16 v; } S16w;

typedef struct Unk8014483C {
    s32 unk0;
    s32 unk4;
    s16 loopSE;                         // handle of loop SE 0xB1
} Unk8014483C;

void TrickCastle_UpdateEffectSlots_8013DAFC(void);
void ZakoAI_Type57_UpdateDebris_8013F4B4(void);
s32 TrickCastle_CountGrowApply_80143E94(RoomObj *obj, Cmd *cmd);

// ---- Trick Castle ---------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_80144F30_effectSlotCount;
InitEffectSlotsEntry *D_80144F34_effectSlots;
extern s16 *D_801449D4_effectScripts[1];
s32 D_8014495C_pieceAngles[7] = { 1024, 682, 0, 2730, 3413, 2730, 2048 };
s16 D_80144978_pieceDustScript[] = {
    30, 30840, 16191, 48, 6, 43, 37, 48, 48, 48, 39, 2, 9, 48, 24, 48, 24, 48, 24, 35, 60, 40, 19, 32, 16, 32, 70,
    32, 16, 2, 4, 3, 2, 2, 2, 36, 3891, 3891, 12, 3, 24, 3686, 3686, 3686, 3, 4,
};
Entity D_80144F38_type3CPieces[7];
s32 D_80145D20_type1EPhase;
s32 D_80145D24_type1EPowerTimer;
s32 D_80145D28_type1EFlinch;
s32 D_80145D38_type1ECharged;
ZakoType57Debris D_80145280_type57Debris[20];
u8 D_801449D8_slamChunks[] = { 20, 6, 31, 63, 183, 52, 11, 0, 0, 0, 32, 32 };
RingEffect D_801449F0_slamRings[] = {
    {
        { 0 }, -10, 0, 0, 32, 50, 0, 91, 0x7CAC, 40, 120, 31, 23, 15780000, { 0 }, 789000, -7, 70, 75, 19, 0, 0, 0,
        0, 0,
    },
    {
        { 0 }, -10, 0, 0, 32, 50, 0, 91, 0x7CAC, 40, 168, 31, 14, 15780000, { 0 }, 789000, 0, 75, 25, 19, 0, 0, 0,
        0, 0,
    },
    { { 0 }, -10, 0, 0, 32, 70, 0, 91, 0x7CAC, 40, 120, 31, 23, 0, { 0 }, 0, -7, 70, 70, 19, 1, 0x400, 0, 0, 0 },
};
s16 D_80145D30_type1EArcPoint[3];
ChunkParams D_801449E4_appearChunks = { 8, 6, 18, 31, 0x34B7, 11, 538968064 };
RingEffect D_80144AEC_growInRings[4] = {
    {
        { 0 }, -20, 0, 0, 32, 360, 320, -682, 0x7EAC, 120, 120, 63, 63, 4210752, { 0 }, 263172, -68, 24, 6, 16, 0,
        0, 0, 0, 0,
    },
    {
        { 0 }, 0, 0, 0, 32, 320, 260, 500, 0x7E6C, 0, 0, 63, 63, 4214848, { 0 }, 263428, -100, 20, 6, 16, 0, 0, 0,
        0, 0,
    },
    {
        { 0 }, -10, 0, 0, 32, 320, 260, 91, 0x7CAC, 40, 168, 31, 14, 15780000, { 0 }, 789000, 0, 300, 100, 19, 0,
        0, 0, 0, 0,
    },
    {
        { 0 }, -256, 0, 0, 32, 200, 200, -91, 0x7CAC, 40, 168, 31, 14, 10503728, { 0 }, 393986, -300, 60, 47, 13,
        0, 0, 0, 0, 0,
    },
};
extern u8 D_80145D48_boltStrikePoints[];
extern u8 D_80145D40_emitterPoints[];
extern s32 (*D_80144950_effectHandlers[])(AddEffectEntry *);

s16 *D_801449D4_effectScripts[1] = { D_80144978_pieceDustScript };

// Reached only from main Cutscene_EndRoomFixup_8005BC30 (room 0x30) after a cutscene; types 0x51/0x64/0x65 all run ZakoAI_Type51_64_65_Update_80141C90.
void TrickCastle_RemoveCutsceneActors_8013D000(s32 unused) {
    s32 slot;

    slot = Zako_FindSlotByType_800569E4(0x64, 1);
    if (slot != -1) {
        Zako_Kill_80051EB8(&D_800E6A20_zako[slot], 0);
    }

    slot = Zako_FindSlotByType_800569E4(0x65, 1);
    if (slot != -1) {
        Zako_Kill_80051EB8(&D_800E6A20_zako[slot], 0);
    }

    slot = Zako_FindSlotByType_800569E4(0x51, 1);
    if (slot != -1) {
        Zako_Kill_80051EB8(&D_800E6A20_zako[slot], 0);
    }
}

s32 TrickCastle_BossIntroDone_8013D0C8(void) {
    s32 ret = 0;

    if ((Save_ProgressByte_8009648C(1) >= 2) || (Mechanism_GetState_8005BB7C(1) >= 2)) {
        ret = 1;
    }

    return ret;
}

// Save_ProgressByte(1) == 5; ZakoAI_Type1E_CheckAppear does not wake the boss when it is true. 5 is the final state of Mechanism_BossRoom; byte 1 is "boss already beaten": beating the boss sets byte 1 from 2 to 5 after the stage clear, and with 5 the boss does not wake (seen in game, with the boss's defeat forced and, for the second part, byte 1 set to 5 by hand).
s32 TrickCastle_BossDefeated_8013D118(void) {
    return Save_ProgressByte_8009648C(1) == SAVE_PROGRESS_DONE;
}

void TrickCastle_InitEffectSlots_8013D13C(void) {
    s32 i;

    D_80144F30_effectSlotCount = (16 - D_800E78A0_zakoCount) * sizeof(Zako) / sizeof(InitEffectSlotsEntry);
    D_80144F34_effectSlots = (InitEffectSlotsEntry *)&D_800E6A20_zako[D_800E78A0_zakoCount];

    if (D_80144F30_effectSlotCount > 32) {
        D_80144F30_effectSlotCount = 32;
    }

    for (i = D_80144F30_effectSlotCount - 1; i >= 0; i--) {
        D_80144F34_effectSlots[i].timer = 0;
        D_80144F34_effectSlots[i].prev = 0;
        D_80144F34_effectSlots[i].zakoSlot = -1;
    }

    Zako_AddFrameHook_800575A8(&TrickCastle_UpdateEffectSlots_8013DAFC);
}

void TrickCastle_DrawFadeQuad_8013D230(Bytes8 *v, s32 a, s32 b, s32 n) {
    u32 sxy[4];
    s32 otz[1];
    PolyG4 *p;
    DR_TPAGE *t;
    u8 c1, c2;
    u8 h1, h2;
    u32 *ot;
    s32 idx;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    gte_ldv3c(v);
    gte_rtpt();
    gte_stsxy3c(sxy);
    gte_stszotz(otz);
    gte_ldv0(&v[3]);
    gte_rtps();
    gte_stsxy(&sxy[3]);

    if ((u32)(otz[0] - 1) < 0xFFF) {
        c1 = ((a * 255) & 0xFF) / n;
        c2 = ((b * 255) & 0xFF) / n;
        p = (PolyG4 *)D_800EC410_game.prim;
        idx = D_800EC410_game.bufIdx;

        setlen(p, 8);
        h1 = c1 >> 1;
        p->c0 = (h1 << 16) | (h1 << 8) | h1 | 0x3B000000;
        p->xy0 = sxy[0];
        p->c1 = (c1 << 16) | (c1 << 8) | c1;
        p->xy1 = sxy[1];
        h2 = c2 >> 1;
        p->c2 = (h2 << 16) | (h2 << 8) | h2;
        p->xy2 = sxy[2];
        p->c3 = (c2 << 16) | (c2 << 8) | c2;
        p->xy3 = sxy[3];
        ot = D_800EC410_game.db[idx].ot;
        { OtTag *q = (OtTag *)((otz[0] * 4) + PTOI(u32, ot)); addPrim(q, p); }
        ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        p++;
        D_800EC410_game.prim = p;
        t = (DR_TPAGE *)p;
        setDrawTPage(t, 0, 1, getTPage(0, 1, 0, 0));
        { OtTag *q = (OtTag *)((otz[0] * 4) + PTOI(u32, ot)); addPrim(q, t); }
        t++;
        D_800EC410_game.prim = t;
    }
}

s32 TrickCastle_FindFreeEffectSlot_8013D4F8(void) {
    s32 i;
    s32 n;
    AddEffectEntry *p;

    i = 0;

    if (D_80144F30_effectSlotCount > 0) {
        n = D_80144F30_effectSlotCount;
        p = (*(AddEffectEntry **)&D_80144F34_effectSlots);
        do {
            if (p->timer == 0) {
                return i;
            }

            i++;
            p++;
        } while (i < n);
    }

    return -1;
}

s32 TrickCastle_AddEffect_8013D54C(s32 type, s32 zakoSlot, Bytes8 *p0, Bytes8 *p1, s32 prev) {
    s32 slot;
    AddEffectEntry *fx;

    slot = TrickCastle_FindFreeEffectSlot_8013D4F8();
    if (slot == -1) {
        return -1;
    }

    fx = &(*(AddEffectEntry **)&D_80144F34_effectSlots)[slot];
    fx->timer = 8;
    fx->pos = *p0;
    fx->unk08 = *p1;
    fx->prev = prev;
    fx->zakoSlot = zakoSlot;
    fx->type = type;
    if (type == 2) {
        fx->timer = 0x10;
    }

    return slot;
}

void TrickCastle_EffectRibbon_8013D628(Anim *fx) {
    Bytes8 quad[4];
    Anim *other;
    s32 mode;

    other = &(*(Anim **)&D_80144F34_effectSlots)[fx->prev];
    mode = 4;

    if (other->timer != 0) {
        quad[0] = fx->h[0];
        quad[1] = fx->h[1];
        quad[2] = other->h[0];
        quad[3] = other->h[1];

        if (D_800E6A20_zako[fx->zakoSlot].type == 0x3C) {
            mode = 8;
        }

        TrickCastle_DrawFadeQuad_8013D230(quad, fx->timer - 1, other->timer - 1, mode);
    }
}

void TrickCastle_EffectDrift_8013D740(Unk8013D740 *fx) {
    fx->x = fx->x + fx->moveX;
    fx->y = fx->y + fx->moveY;
    fx->z = fx->z + fx->moveZ;
    Effect_Spawn_80069918(0x2B, fx);
}

void TrickCastle_EffectRing_8013D794(Ring *r) {
    u32 c;
    u32 cc;
    u32 xy[4];
    SVECTOR v;
    u32 sxy;
    s32 otz;
    s32 cx, cy;
    s32 r1, r2;
    s32 i;
    s32 a;
    s32 b;
    s32 x;
    PolyG4 *p;
    DR_TPAGE *t;
    u32 *ot;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    v.vx = r->x;
    v.vy = r->y;
    v.vz = r->z;
    gte_ldv0(&v);
    gte_rtps();
    gte_stsxy(&sxy);
    gte_stszotz(&otz);
    cx = sxy & 0xFFFF;
    cy = sxy >> 16;

    if ((u32)(otz - 1) < 0xFFF) {
        c = 0x404040;
        cc = 0x3B000000;
        i = 16;
        r1 = r->size << 4;
        r2 = r1 + 16;
        p = (PolyG4 *)D_800EC410_game.prim;
        ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        do {
            b = (i - 1) << 8;
            a = i << 8;
            x = ((rcos(a) * r1) >> 12) + cx;
            xy[0] = ((((rsin(a) * r1) >> 12) + cy) << 16) | x;
            x = ((rcos(a) * r2) >> 12) + cx;
            xy[1] = ((((rsin(a) * r2) >> 12) + cy) << 16) | x;
            x = ((rcos(b) * r1) >> 12) + cx;
            xy[2] = ((((rsin(b) * r1) >> 12) + cy) << 16) | x;
            x = ((rcos(b) * r2) >> 12) + cx;
            xy[3] = ((((rsin(b) * r2) >> 12) + cy) << 16) | x;
            setlen(p, 8);
            p->c0 = cc;
            p->xy0 = xy[0];
            p->c1 = c;
            p->xy1 = xy[1];
            p->c2 = 0;
            p->xy2 = xy[2];
            p->c3 = c;
            p->xy3 = xy[3];
            addPrim(&ot[otz], p);
            p++;
            i--;
        } while (i > 0);

        { u32 *o2 = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        D_800EC410_game.prim = p;
        t = (DR_TPAGE *)D_800EC410_game.prim;
        setDrawTPage(t, 0, 1, getTPage(0, 2, 0, 0));
        addPrim(&o2[otz], t); }
        D_800EC410_game.prim = t + 1;
    }
}

// D_80144950_effectHandlers = {TrickCastle_EffectRibbon, TrickCastle_EffectDrift, TrickCastle_EffectRing}, indexed by the slot's kind byte (+0x13).
void TrickCastle_UpdateEffectSlots_8013DAFC(void) {
    s32 i = 0;

    if (i < D_80144F30_effectSlotCount) {
        do {
            AddEffectEntry *entry = &(*(AddEffectEntry **)&D_80144F34_effectSlots)[i];

            if (entry->timer != 0) {
                entry->timer--;
                if (entry->timer != 0 && !((D_800E6A20_zako[entry->zakoSlot].flags.w >> 2) & 1)) {
                    D_80144950_effectHandlers[entry->type](entry);
                }
            }

            i++;
        } while (i < D_80144F30_effectSlotCount);
    }
}

// ---- Zako type 0x3C -------------------------------------------------------

void ZakoAI_Type3C_PieceDust_8013DC04(Vec3u *pos) {
    Vec3u dust;
    s32 i;

    Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)pos, D_801449D4_effectScripts, 0);
    Effect_Spawn_80069918(0x2A, pos);

    for (i = 0; i < 6; i++) {
        dust.x = pos->x + RND();
        dust.y = pos->y + RND();
        dust.z = pos->z + RND();
        Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&dust, D_801449D4_effectScripts, 0);
        Effect_Spawn_80069918(0x2A, &dust);
    }
}

void ZakoAI_Type3C_PieceEffect_8013DD40(u8 *pos) {
    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, pos);
}

void ZakoAI_Type3C_InitPieces_8013DD64(Zako *z) {
    s32 i;
    s32 id;
    Unk80144F38 *p;

    for (i = 0; i < 7; i++) {
        p = &((Unk80144F38 *)&D_80144F38_type3CPieces)[i];
        id = i + 0x79;
        Zako_SetTypeModel_80052058((Zako *)p, id);
        Zako_GetAnimTable_800520C8((Zako *)p, id);
        p->animFrame = 0;
        p->dir = *(Bytes8 *)&z->dir;
        p->posX = z->posX;
        p->posY = z->posY;
        p->posZ = z->posZ;

        if (id == 0x7B) {
            p->velX = 0;
            p->velZ = 0;
        } else {
            p->velX = (rcos(D_8014495C_pieceAngles[i]) * ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 2)) >> 12;
            p->velZ = (rsin(D_8014495C_pieceAngles[i]) * ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 2)) >> 12;
        }

        p->bounces = 0;
        p->velY = -((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) / 6 - 0x10;
    }
}

void ZakoAI_Type3C_UpdatePieces_8013DF2C(Zako *obj) {
    SVECTOR pos;
    Entity *e;
    s32 i;

    for (i = 0; i < 7; i++) {
        if (D_80144F38_type3CPieces[i].bounces != 2) {
            D_80144F38_type3CPieces[i].posX = D_80144F38_type3CPieces[i].posX + D_80144F38_type3CPieces[i].velX;
            D_80144F38_type3CPieces[i].posY = D_80144F38_type3CPieces[i].posY + D_80144F38_type3CPieces[i].velY;
            D_80144F38_type3CPieces[i].posZ = D_80144F38_type3CPieces[i].posZ + D_80144F38_type3CPieces[i].velZ;
            D_80144F38_type3CPieces[i].velY = D_80144F38_type3CPieces[i].velY + 4;
            e = &D_80144F38_type3CPieces[i];

            if (obj->posY < D_80144F38_type3CPieces[i].posY) {
                D_80144F38_type3CPieces[i].posY = obj->posY;
                D_80144F38_type3CPieces[i].bounces++;
                ZakoAI_Type3C_PieceDust_8013DC04((Vec3u *)e->rootTrans);

                if (i % 3 == 0) {
                    Obj_PlaySE_80055424(obj, 0x60);
                }

                D_80144F38_type3CPieces[i].velX = D_80144F38_type3CPieces[i].velX / 2;
                D_80144F38_type3CPieces[i].velY = D_80144F38_type3CPieces[i].velY / -3;
                D_80144F38_type3CPieces[i].velZ = D_80144F38_type3CPieces[i].velZ / 2;
                pos.vx = D_80144F38_type3CPieces[i].posX;
                pos.vy = D_80144F38_type3CPieces[i].posY;
                pos.vz = D_80144F38_type3CPieces[i].posZ;
            }

            if (Obj_IsOffscreen_80051430((VECTOR *)&e->posX, 0, 0) == 0) {
                Matrix_FromDirXZ_80014824((u16 *)e->dir, (u16 *)e->boneMats);
                Model_PoseBones_800157A0((SkinnedModel *)e, 3);
                Model_ProjectVerts_80016A80((SkinnedModel *)e);
                Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (SkinnedModel *)e);
                ZakoAI_Type3C_PieceEffect_8013DD40(e->rootTrans);
            }
        }
    }
}

// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type3C_SignalDefeat_8013E134(void) {
    Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_SET_STATE_1, 6, 0);
}

void ZakoAI_Type3C_BreakSE_8013E15C(Zako *entity) {
    Obj_PlaySE_80055424(entity, 0x60);
}

void ZakoAI_Type3C_StartBreakApart_8013E17C(Zako *z) {
    ZakoAI_Type3C_BreakSE_8013E15C(z);
    z->state = ZAKO_T3C_STATE_BREAK_APART;
    z->size = 0;
    Obj_Countdown_800558AC(z, 0x5A);
    ZakoAI_Type3C_InitPieces_8013DD64(z);
    Zako_DropItems_8005218C(z);
    Zako_DisableCollision_80051E54(z);
}

void ZakoAI_Type3C_TakeHit_8013E1D0(Zako *obj) {
    obj->prevAnim = obj->anim;
    Zako_TakeHit_80052600(obj);
}

void ZakoAI_Type3C_CheckHit_8013E1F4(Zako *z, s32 swinging) {
    u32 contact;

    contact = z->contact >> 0x1C;
    if (contact == CONTACT_HIT_BY_ATTACK) {
        if ((Zako_SeesPlayer_800567D8(z, 0xB4, 0, 0) != 0) && (swinging == 0)) {
            z->state = contact;
            z->anim = 8;
            z->animFrame = z->animTable[8].start;
            Zako_DisableCollision_80051E54(z);
            Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);
            Obj_PlaySE_80055424(z, 0x67);
            z->flags.w = z->flags.w & ~1;
            return;
        }

        Zako_PlayHitEffect_80052884(z);
        z->state = ZAKO_T3C_STATE_HIT;
        z->anim = 6;
        z->animFrame = z->animTable[6].start;
        ZakoAI_Type3C_TakeHit_8013E1D0(z);
    }
}

// Called through a cast where the bytes need it: calls that pass no arguments; calls that read the return value as
// s32.
s16 ZakoAI_Type3C_MoveSpeed_8013E308(s32 z) {
    return Zako_AnimPhaseWave_80056030((Zako *)z, 0x19, 4, 0);
}

// ZakoAI_Type3C_SwordHitSpheres calls this with no argument (a0 still holds z there); ZakoAI_Type3C_SwingFrame passes z
// Called through a cast where the bytes need it: calls that pass no arguments.
s32 ZakoAI_Type3C_SwordHitResult_8013E334(Zako *z) {
    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED || Zako_PopHitResult_8005830C(z, 1) == CONTACT_ATTACK_LANDED) {
        return 1;
    }

    return 0;
}

void ZakoAI_Type3C_SwordHitSpheres_8013E384(Zako *z, Vec3s *from, Vec3s *to) {
    s32 flag;

    // (s32): a no-op for the != test, but GCC 2.8.1 compiles the unsigned form differently; needed for the byte match
    if (((s32)z->flags.w & 1) != (flag = 1)) {
        if (((s32 (*)(void))ZakoAI_Type3C_SwordHitResult_8013E334)() != 0) {
            z->flags.w = z->flags.w | flag;
            return;
        }

        z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xC8, from->x, from->y, from->z, flag, 0x203);
        z->hit[1] = Zako_AddHitSphereNear_80058240(z, 0xC8,
            ((from->x + to->x * 2) / 3),
            ((from->y + to->y * 2) / 3),
            ((from->z + to->z * 2) / 3), flag, 0x203);
    }
}

void ZakoAI_Type3C_StartAttack_8013E4C4(Zako *z, u8 anim) {
    z->anim = anim;
    z->state = ZAKO_T3C_STATE_ATTACK;
    z->animFrame = z->animTable[z->anim].start;
    z->flags.w = z->flags.w & ~1;
    z->unk8F = 0;
}

s32 ZakoAI_Type3C_SwingFrame_8013E500(Zako *z, s32 turnUntil, s32 seFrame, s32 hitEnd, s32 se) {
    s32 seAt;
    s32 base;
    s32 frame;

    if ((z->animFrame < (z->animTable[z->anim].start + turnUntil)) || (turnUntil == 0)) {
        Obj_TurnToward_8005687C(z, (D_800EC2A0_player.posX - z->posX),
                      (D_800EC2A0_player.posZ - z->posZ), 0, z->turnSpeed);
    }

    base = z->animTable[z->anim].start;
    frame = z->animFrame;
    seAt = base + seFrame;
    if (frame == seAt) {
        Obj_PlaySE_80055424(z, se);
        return 0;
    }

    if (seAt < frame) {
        if (frame < (base + hitEnd)) {
            ZakoAI_Type3C_SwordHitSpheres_8013E384(z, (Vec3s *)z->attach1, (Vec3s *)z->attach0);
        }

        if (z->animFrame == (z->animTable[z->anim].start + hitEnd)) {
            if (ZakoAI_Type3C_SwordHitResult_8013E334(z) != 0) {
                z->flags.w |= 1;
            }
        }

        return 1;
    }

    return 0;
}

void ZakoAI_Type3C_FrameSE_8013E654(Zako *z, s32 frameA, s32 frameB) {
    s32 frame;

    frame = z->animFrame - z->animTable[z->anim].start;
    if ((frame == frameA) || (frame == frameB)) {
        Obj_PlaySE_80055424(z, 0xB8);
    }
}

void ZakoAI_Type3C_Attack_8013E6A4(Zako *e) {
    s32 swinging;

    if (e->anim == 0xB) {
        swinging = ZakoAI_Type3C_SwingFrame_8013E500(e, 0x14, 0x1F, 0x23, 0x14);

        if (e->animFrame == e->animTable[e->anim].start + 0x23) {
            if (!(e->flags.w & 1)) {
                Obj_PlaySE_80055424(e, 0x67);
            }
        }

        ZakoAI_Type3C_FrameSE_8013E654(e, -1, 0x1F);
    } else {
        swinging = 1;
        ZakoAI_Type3C_SwingFrame_8013E500(e, 0, 0x24, 0x2B, 0x1A);
        ZakoAI_Type3C_FrameSE_8013E654(e, 0x23, -1);
    }

    e->unkDE = TrickCastle_AddEffect_8013D54C(0, e->slot, (Bytes8 *)e->attach1, (Bytes8 *)e->attach0, e->unkDE);
    ZakoAI_Type3C_CheckHit_8013E1F4(e, swinging);
}

void ZakoAI_Type3C_EndAttack_8013E7A8(Zako *obj) {
    if (obj->anim == 11) {
        obj->state = ZAKO_T3C_STATE_ATTACK_END;

        switch (obj->flags.w & 1) {
        case 1:
            obj->anim = 12;
            obj->animFrame = obj->animTable[12].start;
            break;
        default:
            obj->anim = 13;
            obj->animFrame = obj->animTable[13].start;
        }
    } else {
        obj->state = ZAKO_T3C_STATE_APPROACH;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
    }
}

void ZakoAI_Type3C_Approach_8013E814(Zako *z) {
    Zako_MoveTowardPlayer_800555F8(z, ((s32 (*)(void))ZakoAI_Type3C_MoveSpeed_8013E308)());

    if (Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, 0x2BC) == 0) {
        ZakoAI_Type3C_StartAttack_8013E4C4(z, 0xB);
    }

    Obj_ApplyVelocity_80055510(z);
    ZakoAI_Type3C_FrameSE_8013E654(z, 0, 0x12);
}

s32 ZakoAI_Type3C_PlayerInArea_8013E888(Zako *z) {
    if ((Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->searchRadius) == 0) && ((z->posY - 0x12C) < D_800EC2C8_playerPosY)) {
        return 1;
    }

    return 0;
}

void ZakoAI_Type3C_ResumeIfPlayerNear_8013E8EC(Zako *z) {
    if (ZakoAI_Type3C_PlayerInArea_8013E888(z) != 0) {
        z->state = ZAKO_T3C_STATE_APPROACH;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
    }
}

void ZakoAI_Type3C_Init_8013E930(Zako *z) {
    z->turnSpeed = 0x5B;
    z->life = 0x10;
    z->height = 0x2BC;
    z->shadowSize = 0xC8;
    z->size = 0xB;
    z->radius = 0xC8;
    z->weight = 8;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_HIT_KIND_MASK) | 0x01000000;
    z->drops = 6;
    z->flags.w = z->flags.w | (ZAKO_FLAG_HAS_ATTACH | ZAKO_FLAG_HANDLER_IN_KNOCKBACK);
    z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 0x12, 0xE7));
    z->attach1 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 0x12, 0xD2));
    z->collFlags = -0x4000;
    z->flags.w &= ~ZAKO_FLAG_HITTABLE;
    z->pathIdx = 1;
    z->flags.w &= ~ZAKO_FLAG_PATH_BACK;

    if (z->pathLen != 0) {
        Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
        Zako_FacePathPoint_8005868C(z, 1);
    }

    TrickCastle_InitEffectSlots_8013D13C();
    z->unkDE = 0;
    z->anim = 3;
    z->animFrame = z->animTable[3].start;
}

void ZakoAI_Type3C_Update_8013EA4C(Zako *z) {
    Vec3s pos;
    Vec3s vel;

    if (((z->flags.w >> 3) & 1) == 0) {
        ZakoAI_Type3C_Init_8013E930(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->kbMode != ZAKO_KB_NONE) {
        return;
    }

    if ((z->flags.w >> 20) & 1) {
        z->flags.w &= ~ZAKO_FLAG_KB_DONE;

        if (z->life == 0) {
            z->state = ZAKO_T3C_STATE_COLLAPSE;
            z->anim = 14;
            z->animFrame = z->animTable[z->anim].start;
            Obj_PlaySE_80055424(z, 0x3B);
        }
    }

    switch (z->state) {
    case ZAKO_T3C_STATE_AT_HOME:
        if (D_800EC410_game.room == ROOM_CASTLE6 && D_800EC410_game.mechanisms[6].unk14 != 0) {
            Zako_Kill_80051EB8(z, 0);
        } else if (ZakoAI_Type3C_PlayerInArea_8013E888(z) != 0) {
            z->state = ZAKO_T3C_STATE_WAKE;
            z->anim = 4;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T3C_STATE_WAKE:
        ZakoAI_Type3C_FrameSE_8013E654(z, 0x20, -1);

        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T3C_STATE_WALK_OUT;
            z->anim = 0;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T3C_STATE_WALK_OUT:
        if (Zako_FollowPath_800585F0(z, ZakoAI_Type3C_MoveSpeed_8013E308(PTOI(s32, z)), 0, 1) != 0) {
            z->state = ZAKO_T3C_STATE_APPROACH;
        }

        Obj_ApplyVelocity_80055510(z);
        ZakoAI_Type3C_FrameSE_8013E654(z, 0, 0x12);
        break;
    case ZAKO_T3C_STATE_APPROACH:
        if (ZakoAI_Type3C_PlayerInArea_8013E888(z) == 0) {
            z->state = ZAKO_T3C_STATE_WALK_BACK;
            z->pathIdx = 0;
            z->flags.w |= ZAKO_FLAG_PATH_BACK;
        } else {
            ZakoAI_Type3C_Approach_8013E814(z);
        }

        ZakoAI_Type3C_CheckHit_8013E1F4(z, 0);
        break;
    case ZAKO_T3C_STATE_ATTACK:
        ZakoAI_Type3C_Attack_8013E6A4(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            ZakoAI_Type3C_EndAttack_8013E7A8(z);
        }
        break;
    case ZAKO_T3C_STATE_ATTACK_END:
        ZakoAI_Type3C_CheckHit_8013E1F4(z, 1);

        if (z->animFrame >= z->animTable[z->anim].end) {
            switch (z->anim) {
            case 12:
                z->state = ZAKO_T3C_STATE_APPROACH;
                z->anim = 0;
                z->animFrame = z->animTable[z->anim].start;
                break;
            case 13:
                z->anim = 12;
                z->animFrame = z->animTable[z->anim].start;
                break;
            }
        }
        break;
    case ZAKO_T3C_STATE_COUNTER:
        if (z->animFrame < z->animTable[z->anim].start + 3 && z->anim == 8 && !(z->flags.w & 1)) {
            if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
                z->flags.w |= 1;
            } else {
                z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x1F4, z->posX, z->posY, z->posZ, 0, COLLSHAPE_KNOCK_SLIDE);
            }
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            Zako_EnableCollision_80051DEC(z);

            if (z->anim == 8) {
                z->anim = 9;
                z->animFrame = z->animTable[z->anim].start;
            } else if (z->anim == 9) {
                z->anim = 10;
                z->animFrame = z->animTable[z->anim].start;
            } else if (z->flags.w & 1) {
                ZakoAI_Type3C_StartAttack_8013E4C4(z, 2);
            } else {
                z->state = ZAKO_T3C_STATE_APPROACH;
                z->anim = 0;
                z->animFrame = z->animTable[z->anim].start;
            }
        }
        break;
    case ZAKO_T3C_STATE_HIT:
        z->state = ZAKO_T3C_STATE_APPROACH;
        z->anim = 0;
        z->animFrame = z->animTable[z->anim].start;
        break;
    case ZAKO_T3C_STATE_COLLAPSE:
        if (z->anim == 14) {
            if (!(D_800EC410_game.frame & 1)) {
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                pos.x = z->posX + ((D_800AE9D0_rand1 >> 8) - 0x80);
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                pos.y = z->posY - (D_800AE9D0_rand1 >> 8);
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                pos.z = z->posZ + ((D_800AE9D0_rand1 >> 8) - 0x80);
                vel.x = 0;
                vel.y = -0x46;
                vel.z = 0;
                TrickCastle_AddEffect_8013D54C(1, z->slot, (Bytes8 *)&pos, (Bytes8 *)&vel, 0);
            }

            if (z->animFrame >= z->animTable[z->anim].end) {
                z->anim = 5;
                z->animFrame = z->animTable[z->anim].start;
            }
        } else if (z->animFrame >= z->animTable[z->anim].end - 13) {
            ZakoAI_Type3C_StartBreakApart_8013E17C(z);
        }
        break;
    case ZAKO_T3C_STATE_BREAK_APART:
        ZakoAI_Type3C_UpdatePieces_8013DF2C(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ((void (*)(Zako *))ZakoAI_Type3C_SignalDefeat_8013E134)(z);
            Zako_Kill_80051EB8(z, 1);
        }
        break;
    case ZAKO_T3C_STATE_WALK_BACK:
        ZakoAI_Type3C_ResumeIfPlayerNear_8013E8EC(z);

        if (Zako_FollowPath_800585F0(z, ZakoAI_Type3C_MoveSpeed_8013E308(PTOI(s32, z)), 0, 1) != 0) {
            z->state = ZAKO_T3C_STATE_TURN_AT_HOME;
            Obj_TurnToward_8005687C(z, (u16)((SVECTOR *)z->path)[1].vx - z->posX, (u16)((SVECTOR *)z->path)[1].vz - z->posZ, 0, z->turnSpeed);
        }

        Obj_ApplyVelocity_80055510(z);
        ZakoAI_Type3C_FrameSE_8013E654(z, 0, 0x12);
        ZakoAI_Type3C_CheckHit_8013E1F4(z, 0);
        break;
    case ZAKO_T3C_STATE_TURN_AT_HOME:
        ZakoAI_Type3C_ResumeIfPlayerNear_8013E8EC(z);
        ZakoAI_Type3C_CheckHit_8013E1F4(z, 0);

        if (z->turnLeft == 0) {
            z->state = ZAKO_T3C_STATE_RETURN_END;
            z->anim = 4;
            z->animFrame = z->animTable[z->anim].start;
            z->animFrame = z->animTable[z->anim].end - 2;
        }
        break;
    case ZAKO_T3C_STATE_RETURN_END:
        z->animFrame -= 2;
        if (z->animFrame <= z->animTable[z->anim].start) {
            z->anim = 3;
            z->animFrame = z->animTable[z->anim].start;
            z->state = ZAKO_T3C_STATE_AT_HOME;
        }
        break;
    }
}

// ---- Zako type 0x57 -------------------------------------------------------

// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type57_InitDebris_8013F124(void) {
    s32 mode;
    s32 i;
    s16 scale;
    s16 flag;

    if (Zako_AddFrameHook_800575A8(ZakoAI_Type57_UpdateDebris_8013F4B4) == 1) {
        i = 0;
        scale = 0x1000;
        flag = 3;
        do {
            mode = (i & 1) + 0xA1;
            Zako_SetTypeModel_80052058((Zako *)&D_80145280_type57Debris[i], mode);
            Zako_GetAnimTable_800520C8((Zako *)&D_80145280_type57Debris[i], mode);
            D_80145280_type57Debris[i].animFrame = 0;
            D_80145280_type57Debris[i].unk60.vy = 0;
            D_80145280_type57Debris[i].unk60.vx = 0;
            D_80145280_type57Debris[i].unk60.vz = scale;
            D_80145280_type57Debris[i].unk60.pad = flag;
            i++;
        } while (i < 20);
    }
}

void ZakoAI_Type57_BurstDebris_8013F1CC(Zako *obj) {
    ZakoType57Debris *p;
    s32 i;
    s32 a;
    u16 t;

    for (i = 0; i < 20; i++) {
        p = &D_80145280_type57Debris[i];
        p->posX = obj->posX + RAND1() - 0x80;
        p->posY = obj->posY - RAND1();
        p->posZ = obj->posZ + RAND1() - 0x80;
        a = RAND0() - 0x80;
        p->velX = a / 4 + ((obj->dir.vx * 15) >> 11);
        p->velZ = (RAND0() - 0x80) / 4 + ((obj->dir.vz * 15) >> 11);
        p->velY = -RAND0() / 4 - 0x20;
        p->spinX = ((u16)(RAND0() % 20U) << 12) / 360;
        p->spinY = ((u16)(RAND0() % 20U) << 12) / 360;
        p->spinZ = ((u16)(RAND0() % 20U) << 12) / 360;
        p->rotZ = 0;
        p->rotY = 0;
        p->rotX = 0;
        p->life = 0x1E;
        p->owner = obj->slot;
        p->floorY = obj->posY - 0x32;
        p->scale = (i % 3 + 2) << 12;
    }
}

void ZakoAI_Type57_UpdateDebris_8013F4B4(void) {
    VECTOR scale;
    ZakoType57Debris *base;
    ZakoType57Debris *e;
    s32 i;
    s32 t;

    base = D_80145280_type57Debris;

    for (i = 0; i < 20; i++) {
        e = &base[i];
        if (e->life != 0) {
            e->life--;
            e->posX += e->velX;
            e->posY += e->velY;
            e->posZ += e->velZ;
            e->velY += 7;
            e->rotX = (e->rotX + e->spinX) % 4096;
            e->rotY = (e->rotY + e->spinY) % 4096;
            e->rotZ = (e->rotZ + e->spinZ) % 4096;

            if (Obj_IsOffscreen_80051430((VECTOR *)&e->posX, 0, 0) == 0) {
                RotMatrixYXZ(&e->rotX, e->boneMats);
                t = e->scale;
                scale.vz = t;
                scale.vy = t;
                scale.vx = t;
                ScaleMatrix(e->boneMats, &scale);
                Model_PoseBones_800157A0((SkinnedModel *)e, 3);
                Model_ProjectVerts_80016A80((SkinnedModel *)e);
                Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (SkinnedModel *)e);
            }
        }
    }
}

void ZakoAI_Type57_Burst_8013F65C(Zako *z) {
    Zako_SpawnEffect_80057524(z, EFFECT_PUFF_LARGE, 0, 0x80, 0);
    ZakoAI_Type57_BurstDebris_8013F1CC(z);
    Obj_PlaySE_80055424(z, 0x4D);
    D_800E7860_zakoGen.live = D_800E7860_zakoGen.live - 1;
    Zako_Kill_80051EB8(z, 0);

    if (z->loopSE != -1) {
        Sound_FreeLoopSlot_800881F8(z->loopSE);
    }
}

void ZakoAI_Type57_AddHitSphere_8013F6DC(Zako *z) {
    s32 hitFlags;

    hitFlags = 0;

    if (z->unkDD != 0) {
        hitFlags = 0xA00;
    }

    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xC8, z->rootTrans[0], z->rootTrans[1], z->rootTrans[2], hitFlags | 1, 0x201);
}

void ZakoAI_Type57_Update_8013F740(Zako *z) {
    s16 groundY;
    s32 hitFlags;
    s32 height;
    s32 bouncy;
    s32 state;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x12C;
        z->unk8F = 0;
        z->radius = 1;
        z->height = 0x320;
        z->attack = 1;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        z->pathIdx = 1;
        z->flags.w = z->flags.w & ~ZAKO_FLAG_PATH_BACK;
        Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
        Zako_FacePathPoint_8005868C(z, 1);
        z->size = 8;
        z->velY = 0;
        z->unk8F = 0;
        z->orbitAngle = 0;
        z->turnLeft = 0;
        z->posY -= 0x7D0;
        z->velX = (z->dir.vx * 0x23) >> 13;
        z->velZ = (z->dir.vz * 0x23) >> 13;
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        z->unkDD = (D_800AE9D0_rand1 >> 8) & 1;
        z->loopSE = -1;
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
        ((void (*)(Zako *))ZakoAI_Type57_InitDebris_8013F124)(z);
        z->flags.w = z->flags.w | ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    height = (z->posY - z->rootTrans[1]) * 100;
    if (height < 0) {
        height += 0x3FF;
    }

    z->shadowSize = 0x12C - (height >> 10);

    if ((z->unkDD == 0) && (z->animFrame == 0)) {
        Zako_SpawnEffect_80057524(z, EFFECT_PUFF_LARGE, 0, 0, 0);
        Obj_PlaySE_80055424(z, 0xB2);
        Zako_ShakeCamera_800553EC(z, CAMERA_SHAKE_SMALL);
    }

    state = z->state;
    switch (state) {
    case ZAKO_T57_STATE_DROP:
        hitFlags = 0;
        z->velY = z->velY + 7;
        Obj_ApplyVelocity_80055510(z);
        groundY = Zako_GetGroundY_80056C78(z, 0, 0, 0);
        if (groundY < z->posY) {
            z->posY = groundY;
            bouncy = z->unkDD;
            z->unk8F = z->unk8F + 1;

            switch (bouncy) {
            case 0:
                z->velZ = 0;
                z->velY = 0;
                z->velX = 0;
                z->state = ZAKO_T57_STATE_FOLLOW_PATH;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                break;
            case 1:
                Zako_SpawnEffect_80057524(z, EFFECT_PUFF_LARGE, 0, 0, 0);
                Obj_PlaySE_80055424(z, 0xB2);
                Zako_ShakeCamera_800553EC(z, CAMERA_SHAKE_SMALL);

                if (z->unk8F == 2) {
                    z->velZ = 0;
                    z->velY = 0;
                    z->velX = 0;
                    z->state = ZAKO_T57_STATE_FOLLOW_PATH;
                    z->anim = bouncy;
                    z->animFrame = z->animTable[1].start;
                    z->loopSE = Sound_AddLoopEntry_8008850C(0x707C, 0x1000, &z->posX);
                } else {
                    z->velY = -z->velY / 4;
                }

                hitFlags = 0xA00;
                break;
            }
        }

        Zako_AddHitSphereNear_80058240(z, 0xC8, z->rootTrans[0], z->rootTrans[1], z->rootTrans[2], hitFlags | 1, 0x201);
        break;
    case ZAKO_T57_STATE_FOLLOW_PATH:
        Zako_FollowPath_800585F0(z, 0x23, 0, 1);

        if (Zako_IsNearPathPoint_8005848C(z, (Vec3i *)&z->posX, 0xC8, (u8)(z->pathLen - 1)) != 0) {
            ZakoAI_Type57_Burst_8013F65C(z);
        } else {
            Obj_ApplyVelocity_80055510(z);
        }

        if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
            Obj_Countdown_800558AC(z, 0xA);
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type57_AddHitSphere_8013F6DC(z);
        }
        break;
    }
}

// ---- Zako type 0x47 -------------------------------------------------------

void ZakoAI_Type47_Update_8013FB20(Zako *a) {
    s32 d;

    if (((a->flags.w >> 3) & 1) == 0) {
        a->shadowSize = 0x32;
        a->turnSpeed = 0x71;
        a->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 1;
        a->orbitAngle = 0;
        a->attack = 0;
        a->size = 6;
        a->drops = 0;
        a->posY = a->homeY + 0x32;
        Zako_InitOrbit_80055F3C(a, 0x12);
        a->anim = 1;
        a->animFrame = a->animTable[1].start;
        a->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(a, a->radius);

    switch (a->state) {
    case ZAKO_T47_STATE_WAIT:
        if (D_800EC410_game.room != ROOM_CASTLE7 || D_800E78A2_zakoGenTrigger == 1) {
            if (a->homeY < D_800EC2C8_playerPosY && D_800EC2C8_playerPosY - a->homeY < 0x800) {
                if (Zako_SeesPlayer_800567D8(a, 0x168, -0x1000, 0x400) != 0) {
                    a->state = ZAKO_T47_STATE_CHASE;
                    a->anim = 0;
                    a->animFrame = a->animTable[0].start;
                    D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
                    Obj_Countdown_800558AC(a, ((u32)(((D_800AE9D2_rand2 & 0xFFFF) >> 8) * 5) >> 6) + 0x28);
                }
            }
        }
        break;
    case ZAKO_T47_STATE_CHASE:
        Zako_ChasePlayer_80055C20(a, 0x12);
        a->orbitAngle = (a->orbitAngle + 0xAA) % 0x1000;
        {
            s32 t = a->posY + 0x100;
            d = (D_800EC2C8_playerPosY - t) >> 3;
        }

        if (ABS(d) > 0x32) {
            d = (d > 0) ? 0x32 : -0x32;
        }

        a->velY = d + ((rsin(a->orbitAngle) * 30) >> 12);
        Obj_ApplyVelocity_80055510(a);

        if (Zako_PopHitResult_8005830C(a, 0) != CONTACT_ATTACK_LANDED) {
            a->hit[0] = Zako_AddHitSphereNear_80058240(a, 0x32, a->posX, a->posY, a->posZ, a->attack, a->collFlags);

            if (a->animFrame == a->animTable[a->anim].start) {
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                if ((D_800AE9D0_rand1 >> 8) & 1) {
                    Obj_PlaySE_80055424(a, 0x70);
                } else {
                    Obj_PlaySE_80055424(a, 0x71);
                }
            }

            if (Obj_Countdown_800558AC(a, -1) != 0) {
                break;
            }
        }

        a->state = ZAKO_T47_STATE_RETURN;
        break;
    case ZAKO_T47_STATE_RETURN:
        d = (a->homeY - a->posY) >> 2;
        if (Math_InSquareXZ_80056E9C(a->homeX - a->posX, a->homeZ - a->posZ, 0x32) != 0 && ABS(d) < 0x14) {
            a->state = ZAKO_T47_STATE_WAIT;
            a->anim = 1;
            a->velY = 0;
            a->posY = a->homeY + 0x32;
            a->animFrame = a->animTable[1].start;
            break;
        }

        Zako_WalkToXZ_80055AC0(a, a->homeX, a->homeZ, 0x12);
        a->orbitAngle = (a->orbitAngle + 0xAA) % 0x1000;

        if (ABS(d) > 0x14) {
            d = (d > 0) ? 0x14 : -0x14;
        }

        a->velY = d + ((rsin(a->orbitAngle) * 30) >> 12);
        Obj_ApplyVelocity_80055510(a);
        break;
    }
}

// ---- Zako type 0x32 -------------------------------------------------------

void ZakoAI_Type32_Update_8013FF2C(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->unkA8 = 0;
        z->unk8F = 0;
        z->anim = 0;
        z->flags.w |= 0x10000;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    Zako_OrbitPoint_80056258(z, z->homeX, z->homeZ, z->areaRadius, (z->unkA8 >> 3) + 4);

    switch (z->state) {
    case ZAKO_T32_STATE_CIRCLE:
        if (Zako_IsSpikeInBoxXYZ_80057014(z, 0x15E) != 0) {
            z->state = ZAKO_T32_STATE_DART;
        }
        break;
    case ZAKO_T32_STATE_DART:
        if (Zako_StepSpeedRamp_80056DE4(z, 0x14, (D_800E7890_zakoCtl.value1 + 0x50), (-6 - D_800E7890_zakoCtl.value2)) != 0) {
            z->unkA8 = 0;
            z->state = ZAKO_T32_STATE_CIRCLE;
        }
        break;
    }
}

// ---- Zako type 0x1E -------------------------------------------------------

void ZakoAI_Type1E_StartChase_8014006C(Zako *z) {
    z->state = ZAKO_T1E_STATE_CHASE;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
}

void ZakoAI_Type1E_StartWindUp_80140088(Zako *z, s32 setAnim) {
    z->state = ZAKO_T1E_STATE_WIND_UP;

    if (setAnim != 0) {
        z->anim = 6;
        z->animFrame = z->animTable[6].start;
    }
}

void ZakoAI_Type1E_SlamEffect_801400B4(Zako *z, s32 withRings) {
    Vec3s pos;
    Vec3s *attach;

    attach = (Vec3s *) z->attach0;
    pos.x = attach->x;
    pos.y = z->posY - 0x5A;
    pos.z = attach->z;
    Effect_SpawnChunks_80070310((SVECTOR *)&pos, (ChunkParams *)D_801449D8_slamChunks);
    Obj_PlaySE_80055424(z, 0x79);
    Zako_ShakeCamera_800553EC(z, (void *)CAMERA_SHAKE_LARGE);
    Effect_GroundImpact_8006B5D0(attach->x, attach->y, attach->z);

    if (withRings != 0) {
        Effect_SpawnRings_800702E4((SVECTOR *)&pos, &D_801449F0_slamRings[0], 1, 0, 0);
        Effect_SpawnRings_800702E4((SVECTOR *)&pos, &D_801449F0_slamRings[1], 1, 0, 0);
        Effect_SpawnRings_800702E4((SVECTOR *)&pos, &D_801449F0_slamRings[2], 1, 0, 0);
    }

    D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
    if ((D_800AE9D0_rand1 >> 8) & 1) {
        Items_Drop_80083B78(ITEM_COOKIE, &pos, 3, 0);
    }
}

void ZakoAI_Type1E_TakeHit_801401D4(Zako *z) {
    z->prevAnim = z->anim;
    Zako_TakeHit_80052600(z);
}

// Touching Spike (contact kind 6): state 8, anim 0xA, SE 0xB5. In game the knight stands still flashing for
// 118 VSyncs; it is no easier to hit then, and Spike is hurt by the touch whether or not this runs.
int ZakoAI_Type1E_OnTouchSpike_801401F8(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T1E_STATE_TOUCHED_SPIKE;
        z->anim = 0xA;
        z->animFrame = z->animTable[10].start;
        Obj_PlaySE_80055424(z, 0xB5);
    }
}

s32 ZakoAI_Type1E_CheckHit_80140244(Zako *z) {
    if (D_80145D24_type1EPowerTimer != 0 || (z->contact >> 0x1C) != CONTACT_HIT_BY_ATTACK) {
        return 0;
    }

    Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
    Sound_PlaySE_800878D0(0x60);
    Sound_PlaySE_800878D0(0x15);
    Obj_PlaySE_80055424(z, 0xB4);
    z->anim = 5;
    z->animFrame = z->animTable[5].start;
    ZakoAI_Type1E_TakeHit_801401D4(z);
    return 1;
}

// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type1E_OnDamage_801402D8(Zako *e, s32 idx) {
    u32 temp;
    s32 flag;

    temp = e->flags.w;
    if ((temp >> 0x14) & 1) {
        e->flags.w = temp & 0xFFEFFFFF;

        if (e->life != 0) {
            e->state = ZAKO_T1E_STATE_TOOK_DAMAGE;
            e->anim = 1;
            flag = 1;
            e->animFrame = e->animTable[1].start;
            D_80145D28_type1EFlinch = flag;
            return;
        }

        e->state = ZAKO_T1E_STATE_DEFEATED;
        e->anim = 4;
        e->animFrame = e->animTable[4].start;
    }
}

// Called through a cast where the bytes need it: calls that pass a pointer as an integer (or the reverse); calls that
// read the return value as s32.
s16 ZakoAI_Type1E_MoveSpeed_80140358(s32 z) {
    if (D_80145D24_type1EPowerTimer != 0) {
        return Zako_AnimPhaseWave_80056030((Zako *)z, 0x28, 4, 0);
    }

    return Zako_AnimPhaseWave_80056030((Zako *)z, 0x14, 4, 0);
}

void ZakoAI_Type1E_Zigzag_80140398(s32 obj, s32 scaleAdd) {
    Effect_SpawnZigzag_80070BD0((void *)obj, 0, 0, scaleAdd + 0xFA);
}

void ZakoAI_Type1E_AxeSparks_801403C0(Zako *z) {
    s32 attach1;

    attach1 = z->attach1;
    ZakoAI_Type1E_Zigzag_80140398(z->attach0, 0);
    ZakoAI_Type1E_Zigzag_80140398(attach1, 0);
}

void ZakoAI_Type1E_Attack_801403FC(Zako *self) {
    s32 frame;
    Vec3s *p1;
    Vec3s *p0;

    p0 = (Vec3s *) self->attach0;
    frame = self->animFrame - self->animTable[self->anim].start;
    p1 = (Vec3s *) self->attach1;

    if (D_80145D38_type1ECharged != 0) {
        ZakoAI_Type1E_Zigzag_80140398(PTOI(s32, p0), 0);
        ZakoAI_Type1E_Zigzag_80140398(PTOI(s32, p1), 0);
    }

    if ((frame - 0x30) < 0x1DU) {
        Zako_AddHitSphereNear_80058240(self, 0xFA, (p0->x + p1->x) >> 1, (p0->y + p1->y) >> 1, (p0->z + p1->z) >> 1, 1, 0x203);

        if (frame == 0x37) {
            Obj_PlaySE_80055424(self, 0x1A);
        }

        if (frame == 0x41) {
            ZakoAI_Type1E_SlamEffect_801400B4(self, D_80145D38_type1ECharged);
        }

        self->unkDE = TrickCastle_AddEffect_8013D54C(0, self->slot, (Bytes8 *)p0, (Bytes8 *)p1, self->unkDE);
    }
}

void ZakoAI_Type1E_SetStrikeCentre_80140530(Zako *e) {
    ((Vec3s *)&D_80145D30_type1EArcPoint)->x = e->posX;
    ((Vec3s *)&D_80145D30_type1EArcPoint)->y = e->posY;
    ((Vec3s *)&D_80145D30_type1EArcPoint)->z = e->posZ;
}

void ZakoAI_Type1E_FlickerModel_80140554(s32 z) {
    switch (D_800EC410_game.frame & 3) {
    case 0:
        Zako_SetTypeModel_80052058((Zako *)z, 0x1E);
        break;
    case 1:
        Zako_SetTypeModel_80052058((Zako *)z, 0x89);
        break;
    case 2:
        Zako_SetTypeModel_80052058((Zako *)z, 0x8B);
        break;
    case 3:
        Zako_SetTypeModel_80052058((Zako *)z, 0x8C);
        break;
    }
}

void ZakoAI_Type1E_RandomSE5B_801405BC(Zako *z, u8 mask) {
    u16 rnd;

    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;

    if (((rnd >> 8) & mask) == 0) {
        Obj_PlaySE_80055424(z, 0x5B);
    }
}

void ZakoAI_Type1E_PowerArcs_80140610(Zako *z, s32 blend) {
    s32 t;
    s32 u;
    s16 *p;

    if (blend != 0) {
        t = D_80145D24_type1EPowerTimer;
        u = 30 - t;
        p = (s16 *) z->attach0;
        D_80145D30_type1EArcPoint[0] = (z->posX * t + p[0] * u) / 30;
        D_80145D30_type1EArcPoint[1] = ((z->posY - 0x15E) * t + p[1] * u) / 30;
        D_80145D30_type1EArcPoint[2] = (z->posZ * t + p[2] * u) / 30;
    } else {
        D_80145D30_type1EArcPoint[0] = z->posX;
        D_80145D30_type1EArcPoint[1] = z->posY - 0x15E;
        D_80145D30_type1EArcPoint[2] = z->posZ;
    }

    ZakoAI_Type1E_Zigzag_80140398(PTOI(s32, D_80145D30_type1EArcPoint), 0);
    ZakoAI_Type1E_Zigzag_80140398(PTOI(s32, D_80145D30_type1EArcPoint), 30);
    ZakoAI_Type1E_Zigzag_80140398(PTOI(s32, D_80145D30_type1EArcPoint), 50);
}

void ZakoAI_Type1E_UpdatePower_80140778(Zako *z) {
    u8 state;

    if (D_80145D24_type1EPowerTimer != 0) {
        ZakoAI_Type1E_RandomSE5B_801405BC(z, 0xF);
        ZakoAI_Type1E_PowerArcs_80140610(z, D_80145D24_type1EPowerTimer < 0x1E);
        D_80145D24_type1EPowerTimer -= 1;

        if (z->state != ZAKO_T1E_STATE_TOUCHED_SPIKE) {
            if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
                if (z->state != ZAKO_T1E_STATE_POWER_UP) {
                    D_80145D24_type1EPowerTimer = 0x1F;
                    z->state = ZAKO_T1E_STATE_TOUCHED_SPIKE;
                    z->anim = 0xA;
                    z->animFrame = z->animTable[10].start;
                    Obj_PlaySE_80055424(z, 0xB5);
                }
            } else {
                z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xFA, z->posX, (z->posY - 0x15E), z->posZ, 0x401, 0x203);
            }
        }

        if (D_80145D24_type1EPowerTimer != 0) {
            state = z->state;
            if ((state == ZAKO_T1E_STATE_POWER_UP) || (state == ZAKO_T1E_STATE_TOUCHED_SPIKE)) {
                ZakoAI_Type1E_FlickerModel_80140554(PTOI(s32, z));
                return;
            }
        }

        Zako_SetTypeModel_80052058(z, 0x1E);
        Obj_Countdown_800558AC(z, 0x78);
    }
}

void ZakoAI_Type1E_StepEffect_801408C8(Zako *z, s32 side) {
    Zako_SpawnEffect_80057524(z, EFFECT_PUFF, (s16)(-((z->dir.vz * 65) >> 11) * side), 0,
                  (s16)(((z->dir.vx * 65) >> 11) * side));
    Obj_PlaySE_80055424(z, 0xB7);
    Zako_ShakeCamera_800553EC(z, CAMERA_SHAKE_SMALL);
}

// sidePosFrame / sideNegFrame: anim frames that call StepEffect with side 1 / -1
void ZakoAI_Type1E_StepFrames_8014095C(Zako *z, s32 sidePosFrame, s32 sideNegFrame) {
    s32 diff;

    diff = z->animFrame - z->animTable[z->anim].start;
    if (diff == sidePosFrame) {
        ZakoAI_Type1E_StepEffect_801408C8(z, 1);
    } else if (diff == sideNegFrame) {
        ZakoAI_Type1E_StepEffect_801408C8(z, -1);
    }
}

void ZakoAI_Type1E_StayInArea_801409AC(s32 z, s32 clampTimer) {
    if (Zako_IsOutsideArea_80055390((Zako *)z, 0) == 0) {
        Zako_WalkSnap_80055480((Zako *)z);
        return;
    }

    if ((clampTimer != 0) && (D_80145D24_type1EPowerTimer >= 0x1E)) {
        D_80145D24_type1EPowerTimer = 0x1D;
    }
}

void ZakoAI_Type1E_Init_80140A18(Zako *z) {
    z->shadowSize = 0xFA;
    z->turnSpeed = 0x5B;
    z->life = 0x14;
    z->radius = 0xC8;
    z->height = 0x2BC;
    z->weight = 8;
    z->size = 0;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_HIT_KIND_MASK) | 0x01000000;
    z->collFlags = -0x4000;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_HITTABLE) | ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    z->loopSE = -1;
    z->flags.w = z->flags.w | ZAKO_FLAG_HAS_ATTACH;
    z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 0x12, 0x135));
    z->attach1 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 0x12, 0x12E));
    D_80145D20_type1EPhase = 0;
    D_80145D24_type1EPowerTimer = 0;
    D_80145D38_type1ECharged = 0;
    D_80145D28_type1EFlinch = 1;
    Zako_DisableCollision_80051E54(z);

    if (z->pathLen != 0) {
        Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
        Zako_FacePathPoint_8005868C(z, 1);
    }

    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    TrickCastle_InitEffectSlots_8013D13C();
    z->unkDE = 0;
}

void ZakoAI_Type1E_AppearEffect_80140B40(Zako *z) {
    SVECTOR pos;
    SVECTOR tmp;
    u16 rnd;

    memset(&tmp, 0, 8);
    tmp.vx = z->posX;
    tmp.vy = z->posY;
    rnd = D_800AE9D0_rand1 * 5 + 1;
    D_800AE9D0_rand1 = rnd;
    tmp.vz = z->posZ;
    pos = tmp;

    if (((rnd >> 8) & 0xF) == 0) {
        Obj_PlaySE_80055424(z, 0x5B);
        TrickCastle_AddEffect_8013D54C(2, z->slot, (Bytes8 *)&pos, (Bytes8 *)&pos, 0);
    }

    if (D_800EC410_game.frame % 10 == 0) {
        Effect_GroundImpact_8006B5D0(pos.vx, pos.vy, pos.vz);
        Effect_SpawnChunks_80070310(&pos, &D_801449E4_appearChunks);
    }
}

void ZakoAI_Type1E_GrowIn_80140C54(Zako *z) {
    Vec3s pos;
    s32 t;
    s32 n;
    s32 base;
    s16 v;

    t = z->countdown;
    n = 30 - t;
    base = 0x1800;
    v = ((n * base) / 30) * n / 30;
    z->scaleY = (((t * 0x5000) / 30) + base) * n / 30;
    z->scaleZ = v;
    z->scaleX = v;

    if (z->countdown % 3) {
        return;
    }

    pos.x = z->posX;
    pos.y = z->posY;
    pos.z = z->posZ;
    Effect_SpawnRings_800702E4((SVECTOR *)&pos, &D_80144AEC_growInRings[0], 1, 0, 0);
    Effect_SpawnRings_800702E4((SVECTOR *)&pos, &D_80144AEC_growInRings[1], 1, 0, 0);

    if (z->countdown % 18 == 0) {
        pos.y -= 0x20;
        Effect_SpawnRings_800702E4((SVECTOR *)&pos, &D_80144AEC_growInRings[2], 1, 0, 0);
        Sound_PlaySE_800878D0(9);
    }

    if (z->countdown < 8U) {
        Effect_SpawnRings_800702E4((SVECTOR *)&pos, &D_80144AEC_growInRings[3], 1, 0, 0);
    }

    if (z->countdown < 30U) {
        pos.y -= ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) * 4;
        pos.x += (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) * 4;
        pos.z += (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) * 4;
        Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &pos);
    }
}

void ZakoAI_Type1E_CheckAppear_80140EE0(Zako *z) {
    if (TrickCastle_BossIntroDone_8013D0C8() != 0) {
        if (TrickCastle_BossDefeated_8013D118() == 0) {
            if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->searchRadius) != 0) {
                z->state = ZAKO_T1E_STATE_APPEAR;
                Obj_Countdown_800558AC(z, 0x3C);
                ZakoAI_Type1E_SetStrikeCentre_80140530(z);
                D_80145D20_type1EPhase = 2;
            }
        }
    }
}

void ZakoAI_Type1E_SignalDefeat_80140F5C(void) {
    Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_SET_UNK10, 1, 0);
}

// Shared phase flag D_80145D20_type1EPhase (0 from Init and at the end of states 11, 3 and 8; 2 set by CheckAppear; 1 set in state 3 below) is read by the type 0x24 zakos (ZakoAI_Type24_Update_80141AE0 / ArmTimer); D_80145D24_type1EPowerTimer is the power timer, D_80145D28_type1EFlinch the flinch flag, D_80145D38_type1ECharged set to 1 when the power timer reaches 1 in state 2 (only Init clears it).
void ZakoAI_Type1E_Update_80140F84(Zako *z) {
    Vec3s pos;
    s32 i;
    s32 t;
    s32 hand;

    if (((z->flags.w >> 3) & 1) == 0) {
        ZakoAI_Type1E_Init_80140A18(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->kbMode != ZAKO_KB_NONE) {
        if (Zako_IsOutsideArea_80055390(z, 0) != 0) {
            z->velZ = 0;
            z->velX = 0;
        }

        return;
    }

    ((void (*)(Zako *))ZakoAI_Type1E_OnDamage_801402D8)(z);
    ZakoAI_Type1E_OnTouchSpike_801401F8(z);

    switch (z->state) {
    case ZAKO_T1E_STATE_DORMANT:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);
        ZakoAI_Type1E_CheckAppear_80140EE0(z);
        break;
    case ZAKO_T1E_STATE_APPEAR:
        ZakoAI_Type1E_AppearEffect_80140B40(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T1E_STATE_GROW_IN;
            z->anim = 6;
            z->animFrame = z->animTable[z->anim].start;
            Obj_Countdown_800558AC(z, 0x1E);
            z->size = 0xFF;
            z->flags.w |= ZAKO_FLAG_RAINBOW;
            ZakoAI_Type1E_GrowIn_80140C54(z);
            D_80145D20_type1EPhase = 0;
            Sound_PlaySE_800878D0(8);
        }
        break;
    case ZAKO_T1E_STATE_GROW_IN:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].start);
        ZakoAI_Type1E_GrowIn_80140C54(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type1E_StartWindUp_80140088(z, 1);
            z->size = 15;
            z->flags.w &= ~ZAKO_FLAG_RAINBOW;
            Zako_EnableCollision_80051DEC(z);
            Sound_PlaySE_800878D0(0xC);
        }
        break;
    case ZAKO_T1E_STATE_CHASE:
        Zako_MoveTowardPlayer_800555F8(z, ((s32 (*)(Zako *))ZakoAI_Type1E_MoveSpeed_80140358)(z));
        ZakoAI_Type1E_StayInArea_801409AC(PTOI(s32, z), D_80145D24_type1EPowerTimer);
        ZakoAI_Type1E_StepFrames_8014095C(z, 0x17, 0x39);

        if (D_80145D24_type1EPowerTimer != 0) {
            ZakoAI_Type1E_StepFrames_8014095C(z, 0x16, 0x38);
            z->animFrame++;
            if (z->animTable[z->anim].end < z->animFrame) {
                z->animFrame = z->animTable[z->anim].start;
            }

            t = D_80145D24_type1EPowerTimer;
            if (t == 1) {
                z->state = ZAKO_T1E_STATE_AXE_SWING;
                z->anim = 2;
                z->animFrame = z->animTable[z->anim].start;
                D_80145D38_type1ECharged = t;
                Sound_PlaySE_800878D0(9);
            }
        } else if (z->countdown == 0 || --z->countdown == 0) {
            ZakoAI_Type1E_StartWindUp_80140088(z, z->animFrame == z->animTable[z->anim].end);
        }

        ZakoAI_Type1E_CheckHit_80140244(z);
        break;
    case ZAKO_T1E_STATE_AXE_SWING:
        if (z->countdown != 0) {
            z->countdown--;
        }

        if (z->animFrame < z->animTable[z->anim].start + 0x30) {
            Zako_TurnToPlayer_8005698C(z);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            if (((D_800AE9D0_rand1 >> 8) & 3) == 0) {
                Obj_PlaySE_80055424(z, 0x5B);

                if (z->animFrame < z->animTable[z->anim].start + 0x18) {
                    hand = z->attach0;
                    TrickCastle_AddEffect_8013D54C(2, z->slot, (Bytes8 *)hand, (Bytes8 *)hand, 0);
                }
            }

            ZakoAI_Type1E_FlickerModel_80140554(PTOI(s32, z));
        } else if (z->animFrame == z->animTable[z->anim].start + 0x30) {
            Zako_SetTypeModel_80052058(z, 0x1E);
        }

        ZakoAI_Type1E_Attack_801403FC(z);

        if (ZakoAI_Type1E_CheckHit_80140244(z) == 0) {
            ZakoAI_Type1E_StepFrames_8014095C(z, 0x3B, 0x62);

            if (z->animFrame >= z->animTable[z->anim].end) {
                ZakoAI_Type1E_StartChase_8014006C(z);
            }
        }
        break;
    case ZAKO_T1E_STATE_WIND_UP:
        if (z->anim == 0) {
            Zako_MoveTowardPlayer_800555F8(z, ((s32 (*)(Zako *))ZakoAI_Type1E_MoveSpeed_80140358)(z));
            ZakoAI_Type1E_StayInArea_801409AC(PTOI(s32, z), 0);
            ZakoAI_Type1E_StepFrames_8014095C(z, 0x17, 0x39);
        }

        if (D_80145D28_type1EFlinch != 0 || ZakoAI_Type1E_CheckHit_80140244(z) == 0) {
            if (z->animFrame >= z->animTable[z->anim].end) {
                if (z->anim == 0) {
                    z->anim = 6;
                    z->animFrame = z->animTable[z->anim].start;
                } else {
                    z->state = ZAKO_T1E_STATE_POWER_UP;
                    z->anim = 7;
                    z->animFrame = z->animTable[z->anim].start;
                    Obj_Countdown_800558AC(z, 0x3C);
                    D_80145D28_type1EFlinch = 0;
                }
            }
        }
        break;
    case ZAKO_T1E_STATE_POWER_UP:
        ZakoAI_Type1E_AxeSparks_801403C0(z);
        D_80145D24_type1EPowerTimer = 0xF0;
        D_80145D20_type1EPhase = 1;

        if (z->anim == 9) {
            Zako_MoveTowardPlayer_800555F8(z, 0x14);
            ZakoAI_Type1E_StayInArea_801409AC(PTOI(s32, z), 0);
            z->animFrame++;
            if (z->animFrame >= z->animTable[z->anim].end) {
                z->animFrame = z->animTable[z->anim].end;
                ZakoAI_Type1E_StepFrames_8014095C(z, z->animTable[z->anim].end - z->animTable[z->anim].start, 0);
            }
        }

        if (Obj_Countdown_800558AC(z, -1) == 0 && z->animFrame >= z->animTable[z->anim].end) {
            switch (z->anim) {
            case 7:
                z->anim = 8;
                z->animFrame = z->animTable[z->anim].start;
                break;
            case 8:
                z->anim = 9;
                z->animFrame = z->animTable[z->anim].start;
                break;
            case 9:
                ZakoAI_Type1E_StartChase_8014006C(z);
                Obj_Countdown_800558AC(z, 0x78);
                D_80145D20_type1EPhase = 0;
                break;
            }
        }
        break;
    case ZAKO_T1E_STATE_TOUCHED_SPIKE:
        ZakoAI_Type1E_CheckHit_80140244(z);

        if (D_80145D24_type1EPowerTimer != 0) {
            D_80145D24_type1EPowerTimer = 0x1F;
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            ZakoAI_Type1E_StartChase_8014006C(z);
            Obj_Countdown_800558AC(z, 0x78);
            D_80145D20_type1EPhase = 0;

            if (D_80145D24_type1EPowerTimer != 0) {
                D_80145D24_type1EPowerTimer = 0;
                Zako_SetTypeModel_80052058(z, 0x1E);
            }
        }
        break;
    case ZAKO_T1E_STATE_TOOK_DAMAGE:
        z->animFrame++;
        ZakoAI_Type1E_StepFrames_8014095C(z, 0x12, 1);

        if (z->animFrame >= z->animTable[z->anim].end) {
            ZakoAI_Type1E_StartWindUp_80140088(z, 1);
        }
        break;
    case ZAKO_T1E_STATE_DEFEATED:
        if (z->animFrame == z->animTable[z->anim].start + 0x30) {
            Zako_ShakeCamera_800553EC(z, (void *)CAMERA_SHAKE_LARGE);
            Sound_PlaySE_800878D0(0x79);

            for (i = 0; i < 36; i++) {
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                pos.x = z->posX + (((D_800AE9D0_rand1 >> 8) - 0x80) * 8);
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                pos.y = z->posY - (D_800AE9D0_rand1 >> 8);
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                pos.z = z->posZ + (((D_800AE9D0_rand1 >> 8) - 0x80) * 8);
                Effect_Spawn_80069918(0x16, &pos);
                Effect_Spawn_80069918(EFFECT_PUFF_LARGE, &pos);
            }

            pos.x = z->posX;
            pos.y = z->posY - 0x20;
            pos.z = z->posZ;
            Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)D_800B1DB0_ringTemplate3, 1, 0, 0);
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            ZakoAI_Type1E_SignalDefeat_80140F5C();
            Zako_Kill_80051EB8(z, 1);
        }
        break;
    }

    ZakoAI_Type1E_UpdatePower_80140778(z);
}

// ---- Zako type 0x24 -------------------------------------------------------

void ZakoAI_Type24_PickStrikePoint_8014183C(Zako *z) {
    Particle *p;
    s32 angle;
    u16 seed;

    seed = (D_800AE9D0_rand1 * 5) + 1;
    angle = ((seed >> 8) << 12) / 255;
    p = &((Particle *)&D_80145D48_boltStrikePoints)[z->unk8F];
    D_800AE9D0_rand1 = seed;
    p->x = ((Particle *)&D_80145D30_type1EArcPoint)->x + ((rcos(angle) * 100) >> 12);
    D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
    p->y = ((Particle *)&D_80145D30_type1EArcPoint)->y - (D_800AE9D0_rand1 >> 8);
    p->z = ((Particle *)&D_80145D30_type1EArcPoint)->z + ((rsin(angle) * 100) >> 12);
}

void ZakoAI_Type24_DrawBolt_8014194C(Zako *z) {
    s32 idx;

    idx = z->unk8F * 16;
    Effect_DrawBolt_8006F2D4((SVECTOR *)&D_80145D48_boltStrikePoints[idx], (SVECTOR *)&D_80145D48_boltStrikePoints[idx - 8], D_800EC410_game.frame);
}

void ZakoAI_Type24_Spark_8014198C(Zako *z) {
    if (((z->flags.w >> 2) & 1) == 0) {
        Effect_SpawnZigzag_80070BD0(&D_80145D40_emitterPoints[z->unk8F * 0x10], 0, 0, 100);
    }
}

void ZakoAI_Type24_InitPoint_801419DC(Zako *z) {
    Unk80145D40 *p;

    z->unk8F = D_800E7860_zakoGen.live;
    D_800E7860_zakoGen.live++;
    p = &((Unk80145D40 *)&D_80145D40_emitterPoints)[z->unk8F];
    p->x = z->posX;
    p->y = z->posY + 0x12C;
    p->z = z->posZ;
}

void ZakoAI_Type24_ArmTimer_80141A38(Zako *z) {
    u16 rnd;

    z->state = ZAKO_T24_STATE_SPARK;

    if (D_80145D20_type1EPhase == 2) {
        rnd = (D_800AE9D0_rand1 * 5) + 1;
        D_800AE9D0_rand1 = rnd;
        Obj_Countdown_800558AC(z, (rnd >> 8) % 10);
    } else {
        rnd = (D_800AE9D0_rand1 * 5) + 1;
        D_800AE9D0_rand1 = rnd;
        Obj_Countdown_800558AC(z, rnd >> 11);
    }
}

void ZakoAI_Type24_Update_80141AE0(Zako *z) {
    u16 rnd;

    if (!((z->flags.w >> 3) & 1)) {
        z->shadowSize = 0;
        z->size = 5;
        ZakoAI_Type24_InitPoint_801419DC(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    switch (z->state) {
    case ZAKO_T24_STATE_IDLE:
        if (D_80145D20_type1EPhase != 0) {
            ZakoAI_Type24_ArmTimer_80141A38(z);
        }
        break;
    case ZAKO_T24_STATE_SPARK:
        rnd = (D_800AE9D0_rand1 * 5) + 1;
        D_800AE9D0_rand1 = rnd;

        if (((rnd >> 8) % 5) == 0) {
            ZakoAI_Type24_Spark_8014198C(z);
        }

        if (D_80145D20_type1EPhase == 0) {
            z->state = ZAKO_T24_STATE_IDLE;
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T24_STATE_BOLT;
            Obj_Countdown_800558AC(z, 4);
            Obj_PlaySE_80055424(z, 0x78);
            ZakoAI_Type24_PickStrikePoint_8014183C(z);
        }
        break;
    case ZAKO_T24_STATE_BOLT:
        if (z->countdown != 0) {
            ZakoAI_Type24_DrawBolt_8014194C(z);
            z->countdown--;
            if (z->countdown == 0) {
                ZakoAI_Type24_ArmTimer_80141A38(z);
            }
        }

        if (D_80145D20_type1EPhase == 0) {
            z->state = ZAKO_T24_STATE_IDLE;
        }
        break;
    }
}

// ---- Zako types 0x51, 0x64, 0x65 ------------------------------------------

// Shared by types 0x51, 0x64 and 0x65 (from the code).
void ZakoAI_Type51_64_65_Update_80141C90(Zako *z) {
    if (!((z->flags.w >> 3) & 1)) {
        z->shadowSize = 0x64;
        z->turnSpeed = 0x5B;
        z->flags.w = (z->flags.w & ~ZAKO_FLAG_HITTABLE) | ZAKO_FLAG_WIDE_CULL;

        if (z->pathLen != 0) {
            Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
            Zako_FacePathPoint_8005868C(z, 1);
        }

        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    if (TrickCastle_BossIntroDone_8013D0C8() != 0) {
        Zako_Kill_80051EB8(z, 0);
        return;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->pathLen == 0) {
        Zako_TurnToPlayer_8005698C(z);
    }
}

// ---- Zako type 0x0F -------------------------------------------------------

s32 ZakoAI_Type0F_CanDrop_80141D64(Zako *z) {
    s32 hit;
    s32 playerY;
    s16 groundY;

    groundY = Zako_GetGroundY_80056C78(z, 0, 0, 0);
    playerY = D_800EC2C8_playerPosY;
    hit = 0;

    if ((groundY >= playerY) && (z->posY < playerY)) {
        hit = Player_WithinXZ_80057114(z->homeX, z->homeZ, 0x600) != 0;
    }

    return hit;
}

void ZakoAI_Type0F_Circle_80141DDC(Zako *z) {
    s16 angle;

    angle = (z->orbitAngle + 0x22) % 0x1000;
    z->orbitAngle = angle;
    z->velX = z->homeX + ((rcos(angle) * z->areaRadius) >> 12) - z->posX;
    z->velZ = z->homeZ + ((rsin(z->orbitAngle) * z->areaRadius) >> 12) - z->posZ;
    z->velY = z->homeY - z->posY;
    Zako_SetMoveDir_80055544(z, &z->velX, 0x3C, 0);
    Zako_WalkOnGround_80056364(z, 0x40);
}

void ZakoAI_Type0F_ResetWhenFar_80141EB8(Zako *e) {
    if (Player_WithinXZ_80057114(e->homeX, e->homeZ, 0xA00) == 0) {
        if ((e->flags.w >> 2) & 1) {
            e->state = ZAKO_T0F_STATE_WAIT;
            e->anim = 0;
            e->animFrame = e->animTable[0].start;
            e->posX = e->homeX;
            e->posY = e->homeY + 0x100;
            e->posZ = e->homeZ;
        }
    }
}

void ZakoAI_Type0F_HitCheck_80141F38(Zako *z) {
    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T0F_STATE_ATTACK_LANDED;
        z->anim = 3;
        z->animFrame = z->animTable[3].start;
        Obj_PlaySE_80055424(z, 0x51);
        return;
    }

    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x96, z->posX, (z->posY - (z->height >> 1)), z->posZ, z->attack, z->collFlags);
}

void ZakoAI_Type0F_Update_80141FDC(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->attack = 1;
        obj->shadowSize = 0x32;
        obj->turnSpeed = 0x5B;
        obj->collFlags = -0x7DFD;
        obj->radius = 0x58;
        obj->height = 0x114;
        obj->hitAnim = 4;
        obj->drops = 0;
        obj->state = ZAKO_T0F_STATE_WAIT;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->posY = obj->homeY + 0x100;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    switch (obj->state) {
    case ZAKO_T0F_STATE_WAIT:
        if (ZakoAI_Type0F_CanDrop_80141D64(obj)) {
            obj->state = ZAKO_T0F_STATE_DROP;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
            obj->velY = 4;
            obj->hit[0] = Zako_AddHitSphereNear_80058240(obj, 1, obj->posX, obj->posY, obj->posZ, obj->attack, obj->collFlags);
        }
        break;
    case ZAKO_T0F_STATE_DROP:
        if (Zako_MoveAboveGround_80056400(obj, 0) == 0) {
            obj->state = ZAKO_T0F_STATE_CIRCLE;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
            Obj_PlaySE_80055424(obj, 0xA2);
        }

        obj->velY += 6;

        if (obj->anim == 1 && obj->animFrame == obj->animTable[obj->anim].end) {
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
        }
        break;
    case ZAKO_T0F_STATE_CIRCLE:
        ZakoAI_Type0F_HitCheck_80141F38(obj);
        ZakoAI_Type0F_Circle_80141DDC(obj);
        ZakoAI_Type0F_ResetWhenFar_80141EB8(obj);
        break;
    case ZAKO_T0F_STATE_ATTACK_LANDED:
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T0F_STATE_CIRCLE;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
        }
        break;
    }
}

// ---- Zako type 0x0D -------------------------------------------------------

void ZakoAI_Type0D_MoveShot_80142218(Zako *z) {
    SVECTOR pos;

    if (z->unk8F != 0) {
        z->unk8F = z->unk8F + 1;
        z->unkBC = z->unkBC + z->velX;
        z->unkBE = z->unkBE + z->velY;
        z->unkC0 = z->unkC0 + z->velZ;
        pos.vx = z->unkBC;
        pos.vy = z->unkBE;
        pos.vz = z->unkC0;
        Effect_SpawnPuffStill_8006D5C8((struct PuffBytes *)&pos);
        z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x50, pos.vx, pos.vy, pos.vz, z->attack, z->collFlags);

        if (z->unk8F >= 0x33) {
            z->unk8F = 0;
        }
    }
}

void ZakoAI_Type0D_FireShot_801422E8(Zako *z) {
    if (((z->flags.w >> 2) & 1) == 0) {
        if ((z->anim == 2) &&
            (z->animFrame == z->animTable[z->anim].start + 7)) {
            z->velX = (z->dir.vx * 15) >> 11;
            z->velY = (z->dir.vy * 15) >> 11;
            z->velZ = (z->dir.vz * 15) >> 11;
            z->unkBC = z->posX + (z->velX * 2);
            z->unkBE = z->posY + (z->velY * 2);
            z->unkC0 = z->posZ + (z->velZ * 2);
            Obj_PlaySE_80055424(z, 0x4D);
            z->unk8F = 1;
            z->flags.w |= 1;
        }
    }
}

s32 ZakoAI_Type0D_PlayerInRange_801423E4(Zako *z) {
    return Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->searchRadius) == 0;
}

void ZakoAI_Type0D_StartAttack_80142418(Zako *z) {
    if (ZakoAI_Type0D_PlayerInRange_801423E4(z) != 0) {
        z->state = ZAKO_T0D_STATE_ATTACK;
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
        Obj_PlaySE_80055424(z, SE_ZAKO_START_ATTACK);
        z->unk8F = 0;
    }
}

void ZakoAI_Type0D_AimAtPlayer_8014246C(Zako *z) {
    z->dir.vx = D_800EC2A0_player.posX - z->posX;
    z->dir.vy = D_800EC2A0_player.posY - z->posY;
    z->dir.vz = D_800EC2A0_player.posZ - z->posZ;
    VectorNormalSS(&z->dir, &z->dir);
}

void ZakoAI_Type0D_Update_801424D4(Zako *z) {
    s32 state;
    s32 anim;
    s32 countdown;
    s16 homeY;

    if (!z->flags.bits.init) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->radius = 0x3C;
        z->attack = 0x201;
        z->collFlags = -0x7DFE;
        z->height = 0x64;
        z->hitAnim = 3;
        z->drops = 5;
        z->countdown = 0;
        z->anim = 0;
        homeY = z->homeY - 0xC8;
        z->homeY = homeY;
        z->posY = homeY;
        z->flags.bits.rotMode = ZAKO_ROT_MODE_DIR;
        z->animFrame = z->animTable[0].start;
        z->flags.bits.init = 1;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    ZakoAI_Type0D_AimAtPlayer_8014246C(z);
    state = z->state;
    switch (state) {
    case ZAKO_T0D_STATE_WAIT:
        if (z->countdown == 0) {
            ZakoAI_Type0D_StartAttack_80142418(z);
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            countdown = z->countdown;
            if (countdown != 0) {
                z->countdown = countdown - 1;
            }
        }
        break;
    case ZAKO_T0D_STATE_ATTACK:
        ZakoAI_Type0D_FireShot_801422E8(z);
        anim = z->anim;
        if (z->animFrame >= z->animTable[anim].end) {
            if (anim == state) {
                z->state = ZAKO_T0D_STATE_WAIT;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                z->countdown = 5;
            } else {
                z->anim = state;
                z->animFrame = z->animTable[2].start;
            }
        }
        break;
    }

    ZakoAI_Type0D_MoveShot_80142218(z);
    Zako_PlayCycleSE_80054240(z);
}

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_TriggerOnCountInit_801426B4(Actor *self) {
    Mechanism *counter;

    counter = &D_800EC410_game.mechanisms[self->unk08];
    if (counter->unk16 > self->unk0A) {
        Mechanism_Trigger_8008FD10(self->unk0E, (Mechanism *)self);
        Mechanism_Trigger_8008FD10(self->unk10, (Mechanism *)self);
        self->unk02 = TRIGGERONCOUNT_DONE;
    } else {
        self->unk02 = TRIGGERONCOUNT_WAIT;
    }

    return 0;
}

// The same steps as TV Tower's and Specter Land's TriggerOnCount, but this copy sets the freeze even when there is no
// event camera (from the code).
s32 Mechanism_TriggerOnCountUpdate_80142740(Actor *self) {
    Mechanism *counter;
    s16 cam;

    switch (self->unk02) {
    case TRIGGERONCOUNT_WAIT:
        counter = D_800EC410_game.mechanisms + self->unk08;
        if (counter->unk16 > self->unk0A) {
            if (D_800EC410_game.playerMode == PLAYER_MODE_CAPTURE) {
                self->unk02 = TRIGGERONCOUNT_REACHED;
            }
        }
        break;
    case TRIGGERONCOUNT_REACHED:
        if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
            Mechanism_Trigger_8008FD10(self->unk0E, (Mechanism *)self);
            Mechanism_Trigger_8008FD10(self->unk10, (Mechanism *)self);
            cam = self->unk0C;
            if (cam > 0) {
                EventCam_Start_8004D3BC(cam - 1);
            }

            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            self->unk02 = TRIGGERONCOUNT_DONE;
        }
        break;
    case TRIGGERONCOUNT_DONE:
        break;
    }

    return 0;
}

int Mechanism_SlidePairInit_80142840(Task *task)
{
    RoomObj *object = &D_800EC410_game.roomObjs[task->object];
    Mechanism *entry = &D_800EC410_game.mechanisms[task->entry];
    if (entry->state == TOUCHSWITCH_HIT) {
        task->state = SLIDEPAIR_DONE;
        object->z += task->offsetZ;
        object->unk2E = task->value;
        object->baseZ = object->z;
        object = &D_800EC410_game.roomObjs[task->object + 1];
        object->z += task->offsetZ;
        object->unk2E = task->value;
        object->baseZ = object->z;

        if (object->model >= 0) {
            D_800B4E24_roomModels[object->model].posZ = object->z;
        }
    } else {
        task->state = SLIDEPAIR_WAIT;
        task->counter = 0;
        object->baseZ = object->z;
        object = &D_800EC410_game.roomObjs[task->object + 1];
        object->baseZ = object->z;
    }

    return 0;
}

// Mechanism fields as Mechanism_SlidePairUpdate_8014296C and Mechanism_EventSeqInit_801432F0 use them:
//   state: 0 waiting, 1 sliding, 2 ramping RoomObj.unk2E, 3 done; 0x02 Mechanism.state
//   unk6 (timer): frame counter of the slide and then of the unk2E ramp; frame counter of the sequence
//   unk8 (watchEntry): spawn entry whose state 1 starts the slide; spawn entry whose state 1 starts the sequence
//   unkA (duration): slide length in frames
//   unkC (offsetZ): z distance both objects slide from baseZ
//   unkE (rampEnd): end value of the RoomObj.unk2E ramp on both objects (runs from 360 down to it); the Init writes it straight in when already triggered; unk2E is a spin period in frames for kinds 2-5 with shape 0x3000 (include/roomobj.h)
//   unk10 (rampDuration): length in frames of the unk2E ramp (state 2; state 3 when the timer passes it)
//   unk14 (loopSE): handle of loop SE 0x7F while sliding
s32 Mechanism_SlidePairUpdate_8014296C(Mechanism *p) {
    RoomObj *ent;
    Mechanism *sb;
    s32 state;
    s32 lim;
    s32 idx;
    s32 idx2;
    s16 pos;
    s16 pos2;

    ent = &D_800EC410_game.roomObjs[p->roomObj];

    switch (p->state) {
    case SLIDEPAIR_WAIT:
        sb = &D_800EC410_game.mechanisms[p->unk8];
        state = sb->state;
        if (state == TOUCHSWITCH_HIT) {
            p->state = state;
            p->unk6 = 0;
            p->unk14 = Sound_PlayLooped_800879B8(0, 0x7F);
        }
        break;
    case SLIDEPAIR_SLIDE:
        lim = p->unkA;
        p->unk6 = p->unk6 + 1;
        if (lim < p->unk6) {
            p->state = SLIDEPAIR_RAMP;
            p->unk6 = 0;
            Sound_StopSE_80088144(0x7F, p->unk14);
            Sound_PlaySE_800878D0(0x6B);
            ent->z = ent->baseZ + p->unkC;
            ent->baseZ = ent->z;
            ent = &D_800EC410_game.roomObjs[p->roomObj + 1];
            pos = ent->baseZ + p->unkC;
            idx = ent->model;
            ent->z = pos;

            if (idx >= 0) {
                D_800B4E24_roomModels[idx].posZ = pos;
            }

            ent->baseZ = ent->z;
        } else {
            ent->z = ent->baseZ + p->unk6 * p->unkC / lim;
            ent = &D_800EC410_game.roomObjs[p->roomObj + 1];
            pos2 = ent->baseZ + p->unk6 * p->unkC / p->unkA;
            idx2 = ent->model;
            ent->z = pos2;

            if (idx2 >= 0) {
                D_800B4E24_roomModels[idx2].posZ = pos2;
            }
        }
        break;
    case SLIDEPAIR_RAMP:
        p->unk6 = p->unk6 + 1;
        if (p->unk10 < p->unk6) {
            p->state = SLIDEPAIR_DONE;
            p->unk6 = p->unk10;
        }

        ent->unk2E = 0x168 - p->unk6 * (0x168 - p->unkE) / p->unk10;
        ent = &D_800EC410_game.roomObjs[p->roomObj + 1];
        ent->unk2E = 0x168 - p->unk6 * (0x168 - p->unkE) / p->unk10;
        break;
    }

    return 0;
}

s32 Mechanism_SpinRampInit_80142CCC(SpinRampInitTask *task) {
    u32 base = PTOI(u32, &D_800EC410_game);
    Extra *extra = (Extra *)(base + 0x8000);
    SpinRampInitEntry *entry = &extra->entries[task->index];
    Channel *channel = extra->channels + task->channel;

    if (channel->state == SLIDEPAIR_DONE) {
        task->state = SPINRAMP_DONE;

        if (task->kind == 1) {
            entry->unk2E = task->value;
        } else if (task->kind == 2) {
            s32 scale = entry->scale;
            scale *= 2;
            entry->unk2C = task->value;
            entry->state = 2;
            entry->unk36 = 0;
            entry->flags12 |= 0x103;
            entry->flags18 = (entry->flags18 & ~15) | 2;
            entry->scale = scale / 360;
        }
    } else {
        task->state = SPINRAMP_WAIT;
        task->counter = 0;
    }

    return 0;
}

// Mechanism fields as Mechanism_SpinRampUpdate_80142DB0 uses them:
//   state: 0 waiting, 1 ramping, 2 done
//   unk6 (timer): ramp frame counter
//   unk8 (watchEntry): spawn entry whose state 2 starts the ramp
//   unkA (mode): 1 ramps RoomObj.unk2E; 2 also switches the object to kind 3 (kind |= 0x103, mode 2, unk1C = 2, unk36 = 0, phase converted) and ramps unk2C
//   unkC (rampEnd): end value of the ramp (360 down to abs(rampEnd)), negated when rampEnd < 0; the Init writes it straight in when the watched entry is already at state 3; unk2C/unk2E are spin periods in frames for kinds 2-5 with shape 0x3000 (include/roomobj.h)
//   unkE (duration): ramp length in frames
s32 Mechanism_SpinRampUpdate_80142DB0(Mechanism *self) {
    RoomObj *obj;
    Mechanism *trigger;
    s32 angle;
    s32 spin;

    obj = &D_800EC410_game.roomObjs[self->roomObj];

    switch (self->state) {
    case SPINRAMP_WAIT:
        trigger = &D_800EC410_game.mechanisms[self->unk8];
        if (trigger->state == SLIDEPAIR_RAMP) {
            self->state = SPINRAMP_RAMP;
            self->unk6 = 0;

            if (self->unkA == 2) {
                obj->unk1C = 2;
                obj->unk36 = 0;
                obj->kind |= 0x103;
                obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
                angle = obj->phase * 2;
                obj->phase = angle / 360;
            }
        }
        break;
    case SPINRAMP_RAMP:
        self->unk6++;
        if (self->unkE < self->unk6) {
            self->state = SPINRAMP_DONE;
            self->unk6 = self->unkE;
        }

        if (self->unkA == 1) {
            obj->unk2E = 360 - (self->unk6 * (360 - __builtin_abs(self->unkC))) / self->unkE;

            if (self->unkC < 0) {
                spin = obj->unk2E;
                obj->unk2E = -spin;
            }
        } else if (self->unkA == 2) {
            obj->unk2C = 360 - (self->unk6 * (360 - __builtin_abs(self->unkC))) / self->unkE;

            if (self->unkC < 0) {
                spin = obj->unk2C;
                obj->unk2C = -spin;
            }
        }
        break;
    case SPINRAMP_DONE:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_SlideZInit_80142FD8 uses them:
//   unk6 (timer): slide frame counter
//   unk8 (watchEntry): spawn entry whose state 1 starts the slide
//   unkC (offsetZ): z distance of the slide
s32 Mechanism_SlideZInit_80142FD8(Mechanism *self) {
    RoomObj *obj;
    Mechanism *trigger;

    obj = D_800EC410_game.roomObjs + self->roomObj;
    trigger = D_800EC410_game.mechanisms + self->unk8;
    if (trigger->state == TOUCHSWITCH_HIT) {
        self->state = SLIDEZ_DONE;
        obj->z = obj->z + self->unkC;
    } else {
        self->state = SLIDEZ_WAIT;
        self->unk6 = 0;
        obj->baseZ = obj->z;
    }

    return 0;
}

// D_800AFB00_slideZFlag (cleared by Mechanisms_ClearSavedStates, and by Mechanism_HideOnFlagInit when room 0x2D is entered by entrance 0) carries this across rooms: Mechanism_HideOnFlagInit (room 0x2D) and Mechanism_SpinOnFlagInit (room 0x2E) read it.
// Mechanism fields as Mechanism_SlideZUpdate_80143068 uses them:
//   state: 0 waiting, 1 sliding, 2 done
//   unk6 (timer): slide frame counter
//   unk8 (watchEntry): spawn entry whose state 1 starts the slide (and sets D_800AFB00_slideZFlag)
//   unkA (duration): slide length in frames
//   unkC (offsetZ): z distance of the slide from baseZ
s32 Mechanism_SlideZUpdate_80143068(Mechanism *self) {
    RoomObj *obj;
    Mechanism *trigger;
    s32 duration;
    s16 timer;
    s32 state;
    s32 phase;

    obj = &D_800EC410_game.roomObjs[self->roomObj];
    phase = self->state;
    if (phase != 1) {
        if (phase < 2) {
            if (phase == 0) {
                trigger = &D_800EC410_game.mechanisms[self->unk8];
                state = trigger->state;
                if (state == TOUCHSWITCH_HIT) {
                    self->state = state;
                    self->unk6 = 0;
                    D_800AFB00_slideZFlag = state;
                }
            }
        }
    } else {
        duration = self->unkA;
        self->unk6 = self->unk6 + 1;
        timer = self->unk6;
        if (duration < timer) {
            self->state = SLIDEZ_DONE;
            self->unk6 = 0;
            obj->z = obj->baseZ + self->unkC;
        } else {
            obj->z = obj->baseZ + (timer * self->unkC) / duration;
        }
    }

    return 0;
}

s32 Mechanism_HideOnFlagInit_8014318C(HideOnFlagInitActor *self) {
    HideOnFlagInitEntry *zone;
    s32 i;

    if (D_800EC410_game.entrance == 0) {
        D_800AFB00_slideZFlag = 0;
    } else if (D_800AFB00_slideZFlag != 0) {
        i = self->model;
        if (i >= 0) {
            D_800B4E24_roomModels[i].areaMask = 0;
        }

        zone = (HideOnFlagInitEntry *)D_800EC410_game.triggerZones;
        if (zone == 0) {
            return 0;
        }

        for (i = 0; i < D_800EC410_game.triggerZoneCount; i++) {
            if (zone->type == 3) {
                zone->type = 0;
            }

            zone++;
        }
    }

    return 0;
}

// Empty: Mechanism_HideOnFlagInit does all the work when the room loads; this is only the entry's update slot.
s32 Mechanism_HideOnFlagUpdate_80143240(void) {
    return 0;
}

s32 Mechanism_SpinOnFlagInit_80143248(Mechanism *e) {
    RoomObj *obj;
    s32 angle;
    u16 speed;

    obj = &D_800EC410_game.roomObjs[e->roomObj];

    if (D_800AFB00_slideZFlag != 0) {
        angle = obj->phase * 2;
        speed = e->unk8;
        obj->unk1C = 2;
        obj->unk36 = 0;
        obj->unk2C = speed;
        obj->kind |= 0x103;
        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        obj->phase = angle / 360;
    }

    return 0;
}

// Empty: Mechanism_SpinOnFlagInit does all the work when the room loads; this is only the entry's update slot.
s32 Mechanism_SpinOnFlagUpdate_801432E8(void) {
    return 0;
}

s32 Mechanism_EventSeqInit_801432F0(Mechanism *self) {
    Mechanism *e;
    self->unk6 = 0;
    e = D_800EC410_game.mechanisms + self->unk8;
    if (e->state == TOUCHSWITCH_HIT) {
        self->state = EVENTSEQ_DONE;
    } else {
        self->state = EVENTSEQ_WAIT;
    }

    return 0;
}

// Mechanism fields as Mechanism_EventSeqUpdate_80143344 uses them:
//   state: 0 waiting, 1 after camera 0, 2 after camera 1, 3 done
//   unk6 (timer): frame counter of the current step
//   unk8 (watchEntry): spawn entry whose state 1 starts event camera 0 (< 0 = mechanism off)
//   unkA (delay1): frames after camera 0 before camera 1
//   unkC (delay2): frames after camera 1 before camera 2
//   unkE (target1): first spawn entry set to state 1 with camera 1
//   unk10 (target2): second spawn entry set to state 1 with camera 1
//   unk12 (target3): spawn entry set to state 5 with camera 2 and SE 0xB3
s32 Mechanism_EventSeqUpdate_80143344(Mechanism *self) {
    Mechanism *sub;
    s32 state;

    if (self->unk8 >= 0) {
        switch (self->state) {
        case EVENTSEQ_WAIT:
            sub = &D_800EC410_game.mechanisms[self->unk8];
            state = sub->state;
            if (state == TOUCHSWITCH_HIT) {
                EventCam_Start_8004D3BC(0);
                D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
                D_800EC2F8_playerFloorObj = -1;
                self->state = state;
                self->unk6 = 0;
            }

            return 0;
        case EVENTSEQ_FIRST_CAM:
            self->unk6++;
            if (self->unk6 >= self->unkA) {
                EventCam_Start_8004D3BC(1);
                D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
                self->state = EVENTSEQ_SECOND_CAM;
                self->unk6 = 0;
                sub = &D_800EC410_game.mechanisms[self->unkE];
                sub->state = SPINSTART_START;
                sub = &D_800EC410_game.mechanisms[self->unk10];
                sub->state = SPINSTART_START;
            }

            return 0;
        case EVENTSEQ_SECOND_CAM:
            self->unk6++;
            if (self->unk6 >= self->unkC) {
                EventCam_Start_8004D3BC(2);
                D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
                self->state = EVENTSEQ_DONE;
                self->unk6 = 0;
                sub = &D_800EC410_game.mechanisms[self->unk12];
                sub->state = DOOR_MOVING;
                Sound_PlaySE_800878D0(0xB3);
            }

            return 0;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_SpinStartInit_80143524 uses them:
//   unk6 (timer): ramp frame counter (Mechanism_SpinStartUpdate counts it up to unkA)
s32 Mechanism_SpinStartInit_80143524(Mechanism *self) {
    self->state = SPINSTART_IDLE;
    self->unk6 = 0;
    return 0;
}

s32 Mechanism_SpinStartUpdate_80143534(Mechanism *e) {
    RoomObj *obj;
    s32 angle;
    s32 spin;

    obj = &D_800EC410_game.roomObjs[e->roomObj];

    switch (e->state) {
    case SPINSTART_IDLE:
        break;
    case SPINSTART_START:
        e->state = SPINSTART_RAMP;
        e->unk6 = 0;
        obj->unk1C = 2;
        obj->unk36 = 0;
        obj->kind |= 0x103;
        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        angle = obj->phase * 2;
        obj->phase = angle / 360;
        break;
    case SPINSTART_RAMP:
        e->unk6++;
        if (e->unkA < e->unk6) {
            e->state = SPINSTART_DONE;
            e->unk6 = e->unkA;
        }

        obj->unk2C = 360 - (e->unk6 * (360 - __builtin_abs(e->unk8))) / e->unkA;

        if (e->unk8 < 0) {
            spin = obj->unk2C;
            obj->unk2C = -spin;
        }
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_BossRoomInit_801436A8 uses them:
//   unk6 (timer): frame counter of BossRoomUpdate's state 4 (Game_Transition(0x12) once it passes limit)
//   unk8 (startState): state the mechanism starts in (copied to state); 5 sets entry `index` from 4 to 5 and hides that entry's object
//   unkC (index): spawn entry BossRoomUpdate sets from state 4 to 5 (SE 0xB3) once `ready` is set; Init does the same and hides its object when starting in state 5 or in Time Attack (game mode 0x13)
s32 Mechanism_BossRoomInit_801436A8(Mechanism *self) {
    Mechanism *ent;
    RoomObj *obj;
    s32 model;
    s32 model2;
    s32 state;
    u16 raw;

    if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
        ent = &D_800EC410_game.mechanisms[self->unkC];
        if (ent->state == DOOR_WAIT_AT_REST) {
            ent->state = DOOR_MOVING;
        }

        obj = &D_800EC410_game.roomObjs[ent->roomObj];
        model = obj->model;
        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

        if (model >= 0) {
            D_800B4E24_roomModels[model].areaMask = 0;
        }

        self->state = BOSSROOM_DONE;
        return 0;
    }

    raw = self->unk8;
    self->unk6 = 0;
    self->state = raw;
    state = (s16) raw;
    if (state == BOSSROOM_DONE) {
        ent = &D_800EC410_game.mechanisms[self->unkC];
        if (ent->state == DOOR_WAIT_AT_REST) {
            ent->state = state;
        }

        obj = &D_800EC410_game.roomObjs[ent->roomObj];
        model2 = obj->model;
        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

        if (model2 >= 0) {
            D_800B4E24_roomModels[model2].areaMask = 0;
        }
    }

    return 0;
}

s32 Mechanism_BossRoomUpdate_801437E8(BossRoomUpdateActor* actor) {
    if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) return 0;

    switch (actor->state) {
    case BOSSROOM_WAIT:
        if (D_800EC2CC_playerPosZ <= 0x40) return 0;
        actor->state=BOSSROOM_CUTSCENE;
        Sound_StopAndUnload_800870A8(SOUND_UNLOAD_NONE);
        Cutscene_Request_8009B890(0xC);
        return 0;
    case BOSSROOM_CUTSCENE:
        if (Cutscene_IsActive_8009B880() != CUTSCENEREQ_NONE) return 0;
        actor->state=BOSSROOM_FIGHT;
        actor->ready=0;
        Sound_StartBGM_80087534();
        return 0;
    case BOSSROOM_INTRO_SEEN:
        if (D_800EC2CC_playerPosZ <= 0x40) return 0;
        actor->state=BOSSROOM_FIGHT;
        break;
    case BOSSROOM_FIGHT:
        if (actor->ready != 0) {
            Mechanism* entry;
            actor->state=BOSSROOM_DEFEATED;
            entry=&D_800EC410_game.mechanisms[actor->index];
            if (entry->state == DOOR_WAIT_AT_REST) {
                entry->state=DOOR_MOVING;
                Sound_PlaySE_800878D0(0xB3);
            }

            EventCam_Start_8004D3BC(0);
            actor->timer=0;
            D_800EC410_game.freezeFlags=(FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            break;
        }

        if (D_800EC2A0_player.posZ < 0) {
            D_800EC2A0_player.posZ=0;
            D_800EC2A0_player.moveZ=0;
        }

        return 0;
    case BOSSROOM_DEFEATED:
        actor->timer++;
        D_800EC410_game.freezeFlags=(FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);

        if (actor->timer > actor->limit) {
            actor->state=BOSSROOM_DONE;
            Game_Transition_8005D130(TRANSITION_STAGE_CLEAR,D_800EC410_game.room,D_800EC410_game.entrance);
        }
        break;
    case BOSSROOM_DONE: break;
    }

    return 0;
}

s32 Mechanism_OpenPairInit_801439C8(Object *obj) {
    u32 base = PTOI(u32, (&D_800EC410_game));
    Channel *entry;
    Context *ctx = (Context *)(base + 0x8000);

    obj->timer = 0;

    if (obj->active == 0) {
        obj->state = OPENPAIR_WAIT;
    } else {
        entry = ctx->entries + obj->index1;
        if (entry->state == DOOR_WAIT_AT_REST) {
            entry->state = DOOR_MOVING;
        }

        entry = ctx->entries + obj->index2;
        if (entry->state == DOOR_WAIT_AT_REST) {
            entry->state = DOOR_MOVING;
        }

        obj->state = OPENPAIR_OPENED;
    }

    return 0;
}

// Mechanism fields as Mechanism_OpenPairUpdate_80143A64, Mechanism_StartOnStepInit_80143B14 and Mechanism_StartOnStepUpdate_80143B8C use them:
//   state: 0 waiting for Spike, 1 running; 0x02 Mechanism.state: 1 opens both entries, then 2; 0x02 Mechanism.state: 0 waiting, 1 started
//   unk8 (index1): first spawn entry opened (state 4 -> 5)
//   unkA (index2): second spawn entry opened (state 4 -> 5)
//   unk14 (startRunning): 1 = start in object mode 2 (running) with state 1; else mode 1 (links only), state 0 until Spike stands on it
s32 Mechanism_OpenPairUpdate_80143A64(Mechanism *self) {
#ifdef APE_NATIVE
    Game *g = &D_800EC410_game;
#else
    u8 *base = ((u8 *)&D_800EC410_game);
    u32 off = 0x8000;
    GameHi *g = (GameHi *)(base + off);
#endif
    Mechanism *e;

    if (self->state == 1) {
        self->state = OPENPAIR_OPENED;
        e = &g->mechanisms[self->unk8];
        if (e->state == DOOR_WAIT_AT_REST) {
            e->state = DOOR_MOVING;
        }

        e = &g->mechanisms[self->unkA];
        if (e->state == DOOR_WAIT_AT_REST) {
            e->state = DOOR_MOVING;
        }

        EventCam_Start_8004D3BC(0);
        g->freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
    }

    return 0;
}

s32 Mechanism_StartOnStepInit_80143B14(Mechanism *self) {
    RoomObj *obj;
    s32 startOn;

    obj = D_800EC410_game.roomObjs + self->roomObj;
    startOn = self->unk14;
    if (startOn == 1) {
        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        self->state = startOn;
    } else {
        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
        self->state = STARTONSTEP_WAIT;
    }

    return 0;
}

s32 Mechanism_StartOnStepUpdate_80143B8C(Mechanism *self) {
    s16 idx;
    RoomObj *obj;

    idx = self->roomObj;
    obj = D_800EC410_game.roomObjs + idx;

    if ((self->state == STARTONSTEP_WAIT) && (D_800EC2F8_playerFloorObj == idx)) {
        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        self->state = STARTONSTEP_STARTED;
    }

    return 0;
}

// RoomObj fields as Mechanism_Room33CountGrowInit_80143BF8, Mechanism_Room33CountGrowUpdate_80143CC0 and TrickCastle_CountGrowApply_80143E94 use them:
//   unk32 (baseSizeX): sizeX at scale 1 (Mechanism_CountGrowInit copies sizeX here)
//   unk34 (baseSizeY): sizeY at scale 1
//   unk36 (baseSizeZ): sizeZ at scale 1
s32 Mechanism_Room33CountGrowInit_80143BF8(Mechanism *e) {
    RoomObj *obj;
    Mechanism *target;
    s16 targetIdx;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    e->state = ROOM33COUNTGROW_FOLLOW;
    e->unk12 = 0;
    e->unk14 = -1;
    e->unk6 = e->unk10;
    obj->unk32 = obj->sizeX;
    obj->unk34 = obj->sizeY;
    obj->unk36 = obj->sizeZ;
    targetIdx = e->unkA;
    if (targetIdx >= 0) {
        target = D_800EC410_game.mechanisms + targetIdx;
        target->unk6 = 0x1000;
    }

    if (obj->model >= 0) {
        TrickCastle_CountGrowApply_80143E94(obj, (Cmd *)e);
    }

    return 0;
}

// Mechanism fields as Mechanism_Room33CountGrowUpdate_80143CC0 uses them:
//   unk6 (scale): current scale, 0x1000 = full size; passed to the apply function
//   unk8 (axis): 0 scales x (sizeX), 1 z (sizeZ), else y (sizeY)
//   unkA (countEntry): spawn entry whose count drives the scale (< 0 = use the count argument)
//   unkC (holdFrames): hold length loaded on reaching full scale
//   unkE (shrinkStep): subtracted from the scale per frame in state 2
//   unk10 (scaleMin): smallest (rest) scale; the loop SE runs while scale != scaleMin
//   unk12 (timer): hold countdown in state 1
//   unk14 (loopSE): handle of loop SE 0x7F, -1 = none
s32 Mechanism_Room33CountGrowUpdate_80143CC0(Mechanism *self, s32 count) {
    s32 cur;
    RoomObj *obj;
    Mechanism *ent;

    cur = count;
    obj = &D_800EC410_game.roomObjs[self->roomObj];

    if (self->unkA >= 0) {
        ent = &D_800EC410_game.mechanisms[self->unkA];
        cur = ent->unk16;
    }

    switch (self->state) {
    case ROOM33COUNTGROW_FOLLOW:
        if (cur < self->unk6) {
            self->state = ROOM33COUNTGROW_RETURN;
        } else {
            self->unk6 = cur;

            if (cur >= 0x1000) {
                self->unk6 = 0x1000;
                self->state = ROOM33COUNTGROW_HELD;
                self->unk12 = self->unkC;
            }
        }
        break;
    case ROOM33COUNTGROW_HELD:
        if (--self->unk12 < 0) {
            self->state = ROOM33COUNTGROW_RETURN;
        }
        break;
    case ROOM33COUNTGROW_RETURN:
        self->unk6 -= self->unkE;
        if (self->unk6 < cur) {
            self->unk6 = cur;
            self->state = ROOM33COUNTGROW_FOLLOW;
        } else if (self->unk6 < self->unk10) {
            self->unk6 = self->unk10;
            self->state = ROOM33COUNTGROW_FOLLOW;
        }
        break;
    }

    if (self->unk6 != self->unk10) {
        if (self->unk14 < 0) {
            self->unk14 = Sound_PlayLooped_800879B8(1, 0x7F);
        } else {
            Sound_SetSEPosVolume_80087C0C(0x7F, self->unk14, 0x1800, obj);
        }
    } else if (self->unk14 >= 0) {
        Sound_StopSE_80088144(0x7F, self->unk14);
        self->unk14 = -1;
    }

    TrickCastle_CountGrowApply_80143E94(obj, (Cmd *)self);
    return 0;
}

// ---- Trick Castle ---------------------------------------------------------

s32 TrickCastle_CountGrowApply_80143E94(RoomObj *obj, Cmd *cmd) {
    SVECTOR scale;
    s32 size;
    s16 mode;
    s16 model;

    mode = cmd->axis;
    if (mode == 0) {
        size = (obj->unk32 * cmd->scale) / 4096;
        obj->sizeX = size;
        scale.vx = cmd->scale;
        scale.vy = scale.vz = 0x1000;
    } else if (mode == 1) {
        scale.vx = scale.vy = 0x1000;
        scale.vz = cmd->scale;
        size = (obj->unk36 * cmd->scale) / 4096;
        obj->sizeZ = size;
    } else {
        scale.vx = scale.vz = 0x1000;
        scale.vy = cmd->scale;
        size = (obj->unk34 * cmd->scale) / 4096;
        obj->sizeY = size;
    }

    model = obj->model;
    if (model >= 0) {
        Matrix_FromScale_800147F0((unsigned short *)&scale, (unsigned short *)D_800B4E24_roomModels[model].rotOrMtx);
    }

    return 0;
}

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_Room33WobbleOnHitUpdate_80143FA8(Room33WobbleOnHitUpdateActor *self) {
    MATRIX mtx;
    SVECTOR rot;
    RoomObj *obj;
    s32 angle;
    s32 val;

    angle = 0;
    obj = &D_800EC410_game.roomObjs[self->idx];

    switch (self->state) {
    case ROOM33WOBBLEONHIT_STILL:
        if (obj->contact >= 0) {
            self->state = ROOM33WOBBLEONHIT_WOBBLE;
            self->timer = self->unkA;
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            Zako_TriggerGenerator_80052D0C(1);
            Sound_PlaySEAt_80087AF8(0xAF, (Vec3u *)obj);
        }
        break;
    case ROOM33WOBBLEONHIT_WOBBLE:
        self->timer = self->timer - 1;
        if (self->timer < 0) {
            self->state = ROOM33WOBBLEONHIT_STILL;
            self->timer = 0;
        }

        if (self->timer * 2 == self->unkA) {
            Sound_PlaySEAt_80087AF8(0xAF, (Vec3u *)obj);
        }

        val = (-(self->timer << 9) / self->unkA) * rsin((self->timer << 13) / self->unkA);
        angle = val / 0x1000;
        break;
    }

    if (self->unkA >= 0) {
        rot.vy = 0;
        rot.vz = 0;
        rot.vx = angle;
        RotMatrixZYX(&rot, &mtx);
        *(MATRIX *)D_800B4E24_roomModels[self->unkA].rotOrMtx = mtx;
    }

    if (self->model2 >= 0) {
        rot.vy = 0;
        rot.vz = 0;
        rot.vx = -angle;
        RotMatrixZYX(&rot, &mtx);
        *(MATRIX *)D_800B4E24_roomModels[self->model2].rotOrMtx = mtx;
    }

    return 0;
}

s32 Mechanism_SideHazardInit_80144240(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    return 0;
}

s32 Mechanism_SideHazardUpdate_80144280(Mechanism *e) {
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    u8 unused[16];
    SVECTOR rot;
    VECTOR pos;
    RoomObj *obj;
    CollisionShape *shape;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    if (obj->sizeX >= ABS_SIDEHAZARDUPDATE(D_800EC2A0_player.posX - obj->x)) {
        if (obj->sizeZ >= ABS_SIDEHAZARDUPDATE(D_800EC2A0_player.posZ - obj->z)) {
            if (ABS_SIDEHAZARDUPDATE((D_800EC2A0_player.posY - D_800EC2A0_player.height / 2) - (obj->y - obj->sizeY / 2)) <= obj->sizeY / 2 + D_800EC2A0_player.height / 2) {
                rot.vy = 0;
                rot.vz = 0;

                if (D_800EC2A0_player.posX < obj->x) {
                    rot.vx = -0x1000;
                    pos.vx = D_800EC2A0_player.posX + 0x40;
                } else {
                    rot.vx = 0x1000;
                    pos.vx = D_800EC2A0_player.posX - 0x40;
                }

                pos.vy = D_800EC2A0_player.posY;
                pos.vz = D_800EC2A0_player.posZ;
                shape = Collision_AllocShape_80072280();
                if (shape != 0) {
                    shape->dir = rot;
                    shape->x = pos.vx;
                    shape->y = pos.vy;
                    shape->z = pos.vz;
                    shape->radius = 0x80;
                    shape->attack = 1;
                    shape->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
                    Collision_Set_80071EA4(6, shape, 0);
                }
            }
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_GrowInInit_80144438 uses them:
//   unk6 (timer): grow frame counter (the Update compares it with duration)
//   unk8 (watchEntry): spawn entry whose state 1 starts the grow-in
s32 Mechanism_GrowInInit_80144438(Mechanism *self) {
    RoomObj *obj;
    Mechanism *trigger;
    s32 model;

    obj = &D_800EC410_game.roomObjs[self->roomObj];
    trigger = &D_800EC410_game.mechanisms[self->unk8];
    if (trigger->state == TOUCHSWITCH_HIT) {
        self->state = GROWIN_DONE;
    } else {
        model = obj->model;
        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

        if (model >= 0) {
            D_800B4E24_roomModels[model].areaMask = 0;
        }

        self->state = GROWIN_HIDDEN;
        self->unk6 = 0;
        obj->unk32 = obj->sizeX;
        obj->unk34 = obj->sizeY;
        obj->unk36 = obj->sizeZ;
    }

    return 0;
}

// Mechanism fields as Mechanism_GrowInUpdate_801444E4 uses them:
//   state: 0 hidden, waiting for watchEntry; 1 growing; 2 done
//   unk6 (timer): frames grown so far (z scale = timer / duration)
//   unk8 (watchEntry): spawn entry whose state 1 starts the grow-in
//   unkA (duration): grow length in frames
s32 Mechanism_GrowInUpdate_801444E4(Mechanism *self) {
    Vec3s scale;
    RoomObj *obj;
    Mechanism *trigger;
    s16 timer;
    s32 duration;
    s32 model;
    s32 state;

    obj = &D_800EC410_game.roomObjs[self->roomObj];
    state = self->state;
    if (state != 1) {
        if (state < 2) {
            if (state == 0) {
                trigger = &D_800EC410_game.mechanisms[self->unk8];
                if (trigger->state == TOUCHSWITCH_HIT) {
                    self->state = GROWIN_GROW;
                    self->unk6 = 0;
                    model = obj->model;
                    if (model >= 0) {
                        D_800B4E24_roomModels[model].areaMask = 0xFFFFU;
                    }

                    obj->flags = obj->flags & ~ROOMOBJ_FLAG_NO_COLLISION;
                    Sound_PlaySE_800878D0(0x9C);
                    EventCam_Start_8004D3BC(1);
                    D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
                }
            }
        }
    } else {
        duration = self->unkA;
        timer = self->unk6 + 1;
        self->unk6 = timer;

        if (duration < timer) {
            self->state = GROWIN_DONE;
            Sound_PlaySE_800878D0(0x9C);
            obj->sizeZ = obj->unk36;
        } else {
            obj->sizeZ = obj->unk36 * timer / duration;
        }

        scale.y = 0x1000;
        scale.x = 0x1000;
        scale.z = (self->unk6 << 12) / self->unkA;
        model = obj->model;
        if (model >= 0) {
            Matrix_FromScale_800147F0((unsigned short *)&scale, (void *)D_800B4E24_roomModels[model].rotOrMtx);
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_StepLiftUpdate_801446D4 uses them:
//   unk6 (stepLatch): 1 after the lift started until Spike's floor object goes < 0; blocks restarting while he stays on
//   unk8 (loopSE): handle of loop SE 0xAE while it runs
//   unkC (stopStep): the lift stops (mode 1, SE 0xAE stopped) when RoomObj.unk32 reaches stopStep * 2 + 1 (unk32 is the path step counter on kinds 2 and 8/12/14, include/roomobj.h)
//   unkE (startX): object position when it started (written, no reader in this overlay)
//   unk10 (startY): see startX
//   unk12 (startZ): see startX
s32 Mechanism_StepLiftUpdate_801446D4(Mechanism *self) {
    RoomObj *obj;
    s16 state;
    s16 idx;

    idx = self->roomObj;
    state = self->state;
    obj = D_800EC410_game.roomObjs + idx;

    switch (state) {
    case STEPLIFT_IDLE:
        if (self->unk6 == 0 && ((S16w *)&D_800EC2F8_playerFloorObj)->v == idx) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            self->unk6 = 1;
            self->state = STEPLIFT_RUN;
            self->unkE = obj->x;
            self->unk10 = obj->y;
            self->unk12 = obj->z;
            self->unk8 = Sound_PlayLooped_800879B8(1, 0xAE);
        } else if (((S16w *)&D_800EC2F8_playerFloorObj)->v < 0 && self->unk6 != 0) {
            self->unk6 = 0;
        }
        break;
    case STEPLIFT_RUN:
        if (obj->unk32 >= self->unkC * 2 + 1) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            self->state = STEPLIFT_IDLE;
            self->unk6 = (((S16w *)&D_800EC2F8_playerFloorObj)->v == self->roomObj);
            Sound_StopSE_80088144(0xAE, self->unk8);
        } else {
            Sound_SetSEPosVolume_80087C0C(0xAE, self->unk8, 0x1000, obj);
        }
        break;
    }

    return 0;
}

s32 Mechanism_LoopSEInit_8014483C(Unk8014483C *self) {
    self->loopSE = Sound_PlayLooped_800879B8(1, 0xB1);
    return 0;
}

s32 Mechanism_LoopSEUpdate_80144870(Mechanism *e) {
    Sound_SetSEPosVolume_80087C0C(0xB1, e->unk8, 0x1000, &D_800EC410_game.roomObjs[e->roomObj]);
    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x2D (D_800AF948_mechanismTables).
MechanismHandler D_80144CDC[] = {
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { (s32 (*)(Mechanism *))Mechanism_TriggerOnCountInit_801426B4, (s32 (*)(Mechanism *))Mechanism_TriggerOnCountUpdate_80142740, 0 },
    { (s32 (*)(Mechanism *))Mechanism_HideOnFlagInit_8014318C, (s32 (*)(Mechanism *))Mechanism_HideOnFlagUpdate_80143240, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { Mechanism_GrowInInit_80144438, Mechanism_GrowInUpdate_801444E4, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x2E (D_800AF948_mechanismTables).
MechanismHandler D_80144D48[] = {
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { Mechanism_StartOnStepInit_80143B14, Mechanism_StartOnStepUpdate_80143B8C, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { (s32 (*)(Mechanism *))Mechanism_TriggerOnCountInit_801426B4, (s32 (*)(Mechanism *))Mechanism_TriggerOnCountUpdate_80142740, 0 },
    { Mechanism_SpinOnFlagInit_80143248, (s32 (*)(Mechanism *))Mechanism_SpinOnFlagUpdate_801432E8, 0 },
    { CountDisplay_Update_80092F54, CountDisplay_Update_80092F54, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x2F (D_800AF948_mechanismTables).
MechanismHandler D_80144DA8[] = {
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { Mechanism_SideHazardInit_80144240, Mechanism_SideHazardUpdate_80144280, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x30 (D_800AF948_mechanismTables).
MechanismHandler D_80144E08[] = {
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { Mechanism_BossRoomInit_801436A8, (s32 (*)(Mechanism *))Mechanism_BossRoomUpdate_801437E8, 0 },
    { 0 },
};

// Room 0x31 (D_800AF948_mechanismTables).
MechanismHandler D_80144E2C[] = {
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { (s32 (*)(Mechanism *))Mechanism_SlidePairInit_80142840, Mechanism_SlidePairUpdate_8014296C, 0 },
    { (s32 (*)(Mechanism *))Mechanism_SpinRampInit_80142CCC, Mechanism_SpinRampUpdate_80142DB0, 0 },
    { Mechanism_SlideZInit_80142FD8, Mechanism_SlideZUpdate_80143068, 0 },
    { Mechanism_SpinStartInit_80143524, Mechanism_SpinStartUpdate_80143534, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { Mechanism_EventSeqInit_801432F0, Mechanism_EventSeqUpdate_80143344, 0 },
    { 0 },
};

// Room 0x32 (D_800AF948_mechanismTables).
MechanismHandler D_80144E8C[] = {
    { Bouncer_Init_800939FC, Bouncer_Update_80093A6C, 0 },
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, Mechanism_StepLiftUpdate_801446D4, 0 },
    { (s32 (*)(Mechanism *))Mechanism_OpenPairInit_801439C8, Mechanism_OpenPairUpdate_80143A64, 0 },
    { (s32 (*)(Mechanism *))Mechanism_LoopSEInit_8014483C, Mechanism_LoopSEUpdate_80144870, 0 },
    { 0 },
};
