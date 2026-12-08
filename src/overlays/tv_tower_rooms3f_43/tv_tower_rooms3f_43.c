// tv_tower_rooms3f_43.c: TV Tower rooms 0x3F-0x43: their enemies, mechanisms and the tank, 0x8013D000-0x801440C4,
// Mechanism_TVTowerCountEventInit_8013D000 .. TVTower_BoatIdle_80143F38 in address order (93 functions). One of the
// developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs to
// the end of the overlay's code, where the data begins. Every object starts 16-aligned here,
// so only 27 of its function starts could begin an object unseen (16-aligned, no padding before them); none of them
// shows anything either way, so it is one file as far as the layout shows. The file name is ours: no string in the
// overlay names a source file. It builds in 2 parts, because no single setting of this build
// reproduces the whole file: most of it with GCC 2.8.1 -O2 -G0 -mhard-float and gas; TVTower_TankCamBoard_8013F000:
// GCC 2.8.1 -O2 -G0 with maspsx.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Collision_GetShape_800721D0
#define DECLARES_Ground_GetHeight_80043420
#define DECLARES_Sound_ScaleSEVolume_80087C7C
#define DECLARES_Zako_SpawnDeflectSparks_8005746C
#define DECLARES_RotTransSV
#include "ctx.h"
#include "game.h"
#include "roomobj.h"
#include "roommodel.h"
#include "player.h"
#include "zako.h"
#include "zakoshots.h"
#include "inline_n.h"
#include "vehicle.h"
#include "pad.h"
#include "camera.h"
#include "ottag.h"
#include "libgpu.h"
#include "sound.h"
#include "effect.h"
#include "collision.h"
#include "debris.h"
#include "matrix.h"
#include "libgte.h"

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);

// Declared as taking unused, handle, num and den as s32 (the definition takes them as s16): the shipped code in this
// file needs it.
s32 Sound_ScaleSEVolume_80087C7C(s32 unused, s32 handle, s32 num, s32 den);

// Declared as taking dx, dy and dz as s16 (the definition takes them as s32): the shipped code in this file needs it.
void Zako_SpawnDeflectSparks_8005746C(Zako *z, s16 dx, s16 dy, s16 dz);

// Declared as taking v0 as void *, v1 as void * and flag as void * (Sony's declaration in libgte.h: void
// RotTransSV(SVECTOR *v0, SVECTOR *v1, s32 *flag)): the shipped code in this file needs it.
extern void RotTransSV(void *, void *, void *);

#define RND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

#define RAND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

#define CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))

typedef struct Unk8013DD64_Obj {
    char pad0[8];
    s16 modelCount;                     // models in the display
    s16 watchEntry;                     // spawn entry whose count is shown
    s16 firstModel;                     // first room model of the display
    s16 mesh;                           // mesh bound to the counted models
    s16 countOffset;                    // subtracted from the watched count before it is compared with the model index
} Unk8013DD64_Obj;

typedef struct {
    unsigned char pad0[0x30];
    short link;
    unsigned char pad32[6];
} Object;

typedef struct {
    unsigned char pad0[0x214];
    Object *objects;
    unsigned char pad218[8];
    LinkNode *links;
    unsigned char pad224[4];
    Mechanism *entries;
} Engine;

typedef struct {
    u32 tag;
    u32 code[5];
} Prim24;

typedef struct Spad {
    u16 eyeTargetX;                     // eye target x: Camera_EaseEye_80047484 eases the eye toward scratchpad +0/+2/+4
    u16 eyeTargetY;                     // eye target y
    u16 eyeTargetZ;                     // eye target z
    u16 unk6;
    u16 atTargetX;                      // look-at target x: Camera_EaseAt_80047578 eases the look-at toward scratchpad +8/+A/+C
    u16 atTargetY;                      // look-at target y
    u16 atTargetZ;                      // look-at target z
    u16 unkE;
    u16 focusX;                         // focus x (scratchpad +0x10 block; Camera_TrackFocus_80048DF0 compares +0x10/+0x14 with lastFocusX/Z)
    u16 focusY;                         // focus y (scratchpad +0x10 block; Camera_TrackFocus_80048DF0 compares +0x10/+0x14 with lastFocusX/Z)
    u16 focusZ;                         // focus z (scratchpad +0x10 block; Camera_TrackFocus_80048DF0 compares +0x10/+0x14 with lastFocusX/Z)
    u8 pad16[0x40 - 0x16];
    u16 focusDirX;                      // focus direction x (scratchpad +0x40; Camera_TrackFocus copies it to prevFocusDir)
    u16 unk42;
    u16 focusDirZ;                      // focus direction z (scratchpad +0x40; Camera_TrackFocus copies it to prevFocusDir)
} Spad;

typedef struct ScratchPad {
    u16 eyeTargetX;                     // eye target x: Camera_EaseEye_80047484 eases the eye toward scratchpad +0/+2/+4
    u16 eyeTargetY;                     // eye target y
    u16 eyeTargetZ;                     // eye target z
    u16 unk06;
    u16 atTargetX;                      // look-at target x: Camera_EaseAt_80047578 eases the look-at toward scratchpad +8/+A/+C
    u16 atTargetY;                      // look-at target y
    u16 atTargetZ;                      // look-at target z
    u16 unk0E;
    u16 focusX;                         // focus x (scratchpad +0x10 block; Camera_TrackFocus_80048DF0 compares +0x10/+0x14 with lastFocusX/Z)
    u16 focusY;                         // focus y (scratchpad +0x10 block; Camera_TrackFocus_80048DF0 compares +0x10/+0x14 with lastFocusX/Z)
    u16 focusZ;                         // focus z (scratchpad +0x10 block; Camera_TrackFocus_80048DF0 compares +0x10/+0x14 with lastFocusX/Z)
} ScratchPad;

typedef struct LocalVec {
    s16 x;
    u16 y;
    s16 z;
} LocalVec;

typedef struct UnkD80144690 {
    u8 unk00[0x24];
    s32 posX;                           // position (the zako's)
    s32 posY;                           // position
    s32 posZ;                           // position
    u8 unk30[0x2C];
    s16 animFrame;                      // animation frame
    u8 unk5E[2];
    Bytes8 dir;                      // facing (copied from the zako's dir)
    s16 unk68;
    u8 unk6A[6];
} UnkD80144690;

typedef struct Obj70 {
    s32 unk00[5];
    MATRIX *boneMats;                       // MATRIX * per bone
    s32 unk18[3];
    s32 pos[15];                        // position (posX/Y/Z as s32)
    s32 dir[4];                         // facing
} Obj70;

typedef struct Type42LoadPartsUnkD80144690 {
    u8 unk00[0x70];
} Type42LoadPartsUnkD80144690;

typedef struct Globals {
    u8 unk00[0x5C];
    u16 animFrame;                      // part 0's animation frame; Emerge also uses it as its timer (to 0x37)
} Globals;

typedef struct Type42DrawAnimPartThing {
    char pad00[0x24];
    s32 posX;                           // position (the zako's)
    s32 posY;                           // position
    s32 posZ;                           // position
    char pad30[0x5C - 0x30];
    u16 animFrame;                      // animation frame, cycled 0-3 (4-0x12 in state 5)
    u16 unk5E;
    Bytes8 dir;                           // facing (the zako's)
    char pad68[0x80 - 0x68];
    u8 unk80;
    char pad81[0xC8 - 0x81];
    u8 unkC8;
    char padC9[0xE0 - 0xC9];
    u32 unkE0;
} Type42DrawAnimPartThing;

typedef struct EntityInfo {
    char unk00[0x24];
    s16 unk24;
} EntityInfo;

// Declared as returning EntityInfo * and taking id as s32 (the definition returns CollisionShape * and takes s16):
// the shipped code in this file needs it.
EntityInfo *Collision_GetShape_800721D0(s32 id);

typedef struct SubA {
    s16 unk0;
    u16 y;                              // attach point y
} SubA;

typedef struct Unk80144858 {
    u8 unk0[10];
    u8 life;                            // frames left, 0 = free slot
    u8 unkB;
} Unk80144858;

typedef struct {
    s16 x;                              // position
    s16 y;                              // position
    s16 z;                              // position
    s16 vy;                             // y velocity (+3 per frame in the update)
    s8 vx;                              // x velocity
    s8 vz;                              // z velocity
    u8 life;                            // frames left, 0 = free slot
    u8 unkB;
} Particle;

typedef struct { u16 a : 1; u16 b : 3; } Bits;

typedef struct HwBlk {
    u8 pad00[0xA]; // 0x00
    u16 y;                              // area box y (Room_AreaAt output +0xA)
    u8 pad0C[4]; // 0x0C
    u16 sizeY;                          // area box sizeY (Room_AreaAt output +0x10)
} HwBlk;

typedef struct HwStruct {
    u16 unk00[5];
    u16 y;                              // area box y (Room_AreaAt output +0xA)
    s16 unk0C[2];
    s16 sizeY;                          // area box sizeY (Room_AreaAt output +0x10)
} HwStruct;

s32 Mechanism_MoverPathStep_8013D94C(RoomObj *obj);
s32 Mechanism_PathSkipNode_8013ED24(RoomObj *obj);
// Called through a cast where the bytes need it: calls that pass 1 argument.
void Mechanism_SpinEaseEffects_801426B0(void);

// ---- Mechanisms -----------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_80144630_liftLoopSE;
SVECTOR D_80144638_boardDir;
extern u16 D_800E698A_camZoneHalfY;
extern Type42LoadPartsUnkD80144690 D_80144690_type42Parts[4];
extern ZakoType42Shot D_80144640_type42Shots[];
extern ShotModel D_801447E0_type42ShellModel;
// Four RingEffect records of 0x54 bytes, two per phase ([phase * 0xA8] and [phase * 0xA8 + 0x54]).
u8 D_80144418_emergeRings[4 * 0x54] = {
    0, 0, 0, 0, 0, 0, 0, 0, 236, 255, 0, 0, 0, 0, 32, 0, 180, 0, 160, 0, 86, 253, 172, 126, 120, 120, 63, 63, 32,
    32, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2,
    2, 0, 188, 255, 24, 0, 6, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0,
    160, 0, 130, 0, 244, 1, 108, 126, 0, 0, 63, 63, 32, 32, 48, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 3, 0, 156, 255, 20, 0, 6, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 236, 255, 0, 0, 0, 0, 32, 0, 104, 1, 64, 1, 86, 253, 172, 126, 120, 120, 63, 63, 64,
    64, 64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4,
    4, 0, 188, 255, 24, 0, 6, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 64,
    1, 4, 1, 244, 1, 108, 126, 0, 0, 63, 63, 64, 80, 64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 5, 4, 0, 156, 255, 20, 0, 6, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
s16 D_80144568[] = {
    30, 30840, 16191, 48, 2, 43, 37, 70, 70, 70, 39, 3, 35, 80, 100, 19, 280, 40, 8, 20, 64, 32, 2, 4, 1, 2, 2, 3,
    36, 3891, 3891, 12, 3, 24, 4300, 4300, 4300, 3, 4, 0,
};
s16 D_801445B8[] = {
    30, 30840, 16191, 48, 2, 43, 37, 52, 52, 52, 39, 2, 35, 60, 80, 19, 32, 16, 8, 20, 24, 150, 2, 5, 2, 2, 2, 3,
    36, 3891, 3891, 12, 3, 24, 4177, 4300, 4177, 3, 4, 0,
};
extern Type42DrawAnimPartThing D_80144770_type42AnimPart;
s32 D_80144850_type12HeightGate;
extern Particle D_80144858_shellShards[];
s16 *D_80144608_effectScripts[2] = { D_80144568, D_801445B8 };
s32 D_80144610_shellMuzzle[] = { -10682432, 65388 };
s32 D_80144618_gunMuzzle[] = { -10747840, 65388 };
SVECTOR D_80144620_shotDir = { 0, 0, -4096, 0 };

// Mechanism fields as Mechanism_TVTowerCountEventInit_8013D000, Mechanism_TVTowerCountEventUpdate_8013D08C, Mechanism_TriggerOnCountInit_8013EDA0 and Mechanism_TriggerOnCountUpdate_8013EE2C use them:
//   unk8 (watchEntry): spawn entry whose count is compared with threshold
//   unkA (threshold): the count must exceed this
//   unkC (eventCam): event camera number + 1 (0 = none); event camera number + 1 (0 = none); started by the Update
//   unkE (target1): first spawn entry triggered
//   unk10 (target2): second spawn entry triggered
// TV Tower's count event (rooms 0x40-0x42), a hybrid: the init is TriggerOnCount's (it fires both targets at once
// when the count is already past), the update Specter's Factory's count event but for setting the freeze only with a
// camera (from the code).
s32 Mechanism_TVTowerCountEventInit_8013D000(Mechanism *g) {
    Mechanism *e = &D_800EC410_game.mechanisms[g->unk8];

    if (e->unk16 > g->unkA) {
        Mechanism_Trigger_8008FD10(g->unkE, g);
        Mechanism_Trigger_8008FD10(g->unk10, g);
        g->state = COUNTEVENT_DONE;
    } else {
        g->state = COUNTEVENT_WAIT;
    }

    return 0;
}

// Mechanism fields as Mechanism_TVTowerCountEventUpdate_8013D08C uses them:
//   unk16 (count)
s32 Mechanism_TVTowerCountEventUpdate_8013D08C(Mechanism *g) {
    Mechanism *p;

    switch (g->state) {
    case COUNTEVENT_WAIT:
        p = (Mechanism *)((char *)D_800EC410_game.mechanisms + g->unk8 * 0x18);
        if (p->unk16 > g->unkA && D_800EC410_game.playerMode == PLAYER_MODE_CAPTURE) {
            g->state = COUNTEVENT_REACHED;
        }
        break;
    case COUNTEVENT_REACHED:
        if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
            Mechanism_Trigger_8008FD10(g->unkE, g);
            Mechanism_Trigger_8008FD10(g->unk10, g);
            g->state = COUNTEVENT_DONE;

            if (D_800EC410_game.gameMode != GAME_MODE_TIME_ATTACK) {
                if (g->unkC > 0) {
                    EventCam_Start_8004D3BC(g->unkC - 1);
                    D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
                }
            }
        }
        break;
    case COUNTEVENT_DONE:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_SinkAndHideInit_8013D19C uses them:
//   unk6 (offsetY): y offset added to startY
//   unk8 (watchEntry): spawn entry whose state starts the move
//   unkC (model): room model moved and hidden (D_800B4E24_roomModels index)
s32 Mechanism_SinkAndHideInit_8013D19C(Mechanism *g) {
    s16 model;
    Mechanism *e;

    g->unk6 = 0;
    e = &D_800EC410_game.mechanisms[g->unk8];
    if (e->state == TOUCHSWITCH_UNHIT) {
        g->state = SINKANDHIDE_WAIT;
    } else {
        g->state = SINKANDHIDE_HIDDEN;
        model = g->unkC;
        if (model >= 0) {
            D_800B4E24_roomModels[model].areaMask = 0;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_SinkAndHideUpdate_8013D210 uses them:
//   unk6 (offsetY): y offset added to startY
//   unk8 (watchEntry): spawn entry whose state 1 starts the move
//   unkA (startY): the model's posY when the move started
//   unkC (model): room model moved and hidden (D_800B4E24_roomModels index)
//   unkE (stepY): added to offsetY per frame
//   unk10 (maxOffsetY): once offsetY passes it the model is hidden
s32 Mechanism_SinkAndHideUpdate_8013D210(Mechanism *actor) {
    Mechanism *entry;
    s16 state;
    s32 next;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    s32 unused[2];

    entry = &D_800EC410_game.mechanisms[actor->unk8];
    state = actor->state;
    if (state != 1) {
        if (state < 2) {
            if (state == 0) {
                next = entry->state;
                if (next == TOUCHSWITCH_HIT) {
                    actor->state = next;
                    actor->unk6 = 0;
                    actor->unkA = D_800B4E24_roomModels[actor->unkC].posY;
                }
            }
        }
    } else {
        actor->unk6 = actor->unk6 + actor->unkE;
        if (actor->unk10 < actor->unk6) {
            actor->state = SINKANDHIDE_HIDDEN;

            if (actor->unkC >= 0) {
                D_800B4E24_roomModels[actor->unkC].areaMask = 0;
            }
        }

        D_800B4E24_roomModels[actor->unkC].posY = actor->unkA + actor->unk6;
    }

    return 0;
}

// Mechanism fields as Mechanism_ModelSwapInit_8013D31C and Mechanism_ModelSwapUpdate_8013D3C4 use them:
//   unk8 (watchEntry): spawn entry whose state 1 swaps the model
//   unkC (model): room model swapped (D_800B4E24_roomModels index, < 0 = none)
//   unkE (mesh): table mesh bound to it; < 0 hides the model instead
s32 Mechanism_ModelSwapInit_8013D31C(Mechanism *g) {
    s32 idx;
    s32 sub;
    Mechanism *e;

    g->unk6 = 0;
    e = &D_800EC410_game.mechanisms[g->unk8];
    if (e->state == TOUCHSWITCH_UNHIT) {
        g->state = MODELSWAP_WAIT;
    } else {
        idx = g->unkC;
        g->state = MODELSWAP_SWAPPED;

        if (idx >= 0) {
            sub = g->unkE;
            if (sub >= 0) {
                RoomModel_BindFromTable_80015CE8(&D_800B4E24_roomModels[idx], sub);
            } else {
                D_800B4E24_roomModels[idx].areaMask = 0;
            }
        }
    }

    return 0;
}

s32 Mechanism_ModelSwapUpdate_8013D3C4(Mechanism *g) {
    Mechanism *entry;
    s32 state;
    s32 idx;
    s32 sub;

    entry = &D_800EC410_game.mechanisms[g->unk8];

    if (g->state == MODELSWAP_WAIT) {
        state = entry->state;
        if (state == TOUCHSWITCH_HIT) {
            g->state = state;
            idx = g->unkC;
            if (idx >= 0) {
                sub = g->unkE;
                if (sub >= 0) {
                    RoomModel_BindFromTable_80015CE8(&D_800B4E24_roomModels[idx], sub);
                } else {
                    D_800B4E24_roomModels[idx].areaMask = 0;
                }
            }
        }
    }

    return 0;
}

// Room 0x41 mechanism init: if entry unk8's state is already nonzero, clears this mechanism's own room object's motion bits (kind &= 0xFF) and sets flag 0x8000 on the room objects of entries unkC / unkE.
// MechanismList fields as Mechanism_StopOnTriggerInit_8013D46C and Mechanism_StopOnTriggerUpdate_8013D548 use them:
//   unk6: zeroed by Init; neither function reads it
int Mechanism_StopOnTriggerInit_8013D46C(MechanismList *task)
{
    RoomObj *object = D_800EC410_game.roomObjs;
    Mechanism *entry;
    int i;
    task->unk6 = 0;
    entry = &D_800EC410_game.mechanisms[task->list[0]];
    object += task->roomObj;

    if (entry->state == TOUCHSWITCH_UNHIT) {
        task->state = STOPONTRIGGER_WAIT;
    } else {
        task->state = STOPONTRIGGER_STOPPED;
        object->kind &= 0xFF;

        for (i = 0; i < 2; i++) {
            if (task->list[i + 2] >= 0) {
                Mechanism *linked = &D_800EC410_game.mechanisms[task->list[i + 2]];
                object = &D_800EC410_game.roomObjs[linked->roomObj];
                object->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            }
        }
    }

    return 0;
}

// Room 0x41 mechanism update: when entry unk8's state becomes 1, clears this mechanism's own room object's motion bits (kind &= 0xFF) and sets flag 0x8000 on the room objects of entries unkC / unkE.
int Mechanism_StopOnTriggerUpdate_8013D548(MechanismList *task)
{
    RoomObj *object = &D_800EC410_game.roomObjs[task->roomObj];
    Mechanism *entry = &D_800EC410_game.mechanisms[task->list[0]];
    int i;

    if (task->state == STOPONTRIGGER_WAIT && entry->state == TOUCHSWITCH_HIT) {
        task->state = STOPONTRIGGER_STOPPED;
        object->kind &= 0xFF;

        for (i = 0; i < 2; i++) {
            if (task->list[i + 2] >= 0) {
                Mechanism *linked = &D_800EC410_game.mechanisms[task->list[i + 2]];
                object = &D_800EC410_game.roomObjs[linked->roomObj];
                object->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            }
        }
    }

    return 0;
}

s32 Mechanism_StepPathLiftInit_8013D620(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    e->state = STEPPATHLIFT_IDLE;
    e->unk6 = 0;

    if (obj->unk32 < ((e->unkA * 2) + 1)) {
        do {
            Mechanism_MoverPathStep_8013D94C(obj);
        } while (obj->unk32 < ((e->unkA * 2) + 1));
    }

    return 0;
}

// Mechanism fields as Mechanism_StepPathLiftUpdate_8013D6D0 uses them:
//   unk6 (steppedOn): 1 once the player has stood on it (playerFloorObj == the room object); cleared when he stands on no room object; a run starts only from 0
//   unkC (endStep): the run stops when RoomObj.unk32 reaches endStep * 2 + 1 (SE 0x9C when the run starts, at the halfway step and when it stops)
//   unkE (targetEntry): spawn entry whose state this sets: DOOR_RETURNING when a run starts (its room object's model is
//   shown), DOOR_MOVING when it ends; in room 0x42, the only room that places it, both targets are type-101
//   RiseOnActor doors (load printout)
s32 Mechanism_StepPathLiftUpdate_8013D6D0(Mechanism *c) {
    RoomObj *obj = &D_800EC410_game.roomObjs[c->roomObj];
    Mechanism *e;

    switch (c->state) {
    case STEPPATHLIFT_IDLE:
        break;
    case STEPPATHLIFT_READY:
        if (c->unk6 == 0 && D_800EC2F8_playerFloorObj == c->roomObj) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            c->unk6 = 1;
            c->state = STEPPATHLIFT_RUN;
            e = &D_800EC410_game.mechanisms[c->unkE];
            e->state = DOOR_RETURNING;
            obj = &D_800EC410_game.roomObjs[e->roomObj];
            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
            }

            Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
        } else if (D_800EC2F8_playerFloorObj < 0 && c->unk6 != 0) {
            c->unk6 = 0;
        }
        break;
    case STEPPATHLIFT_RUN:
        if (obj->unk32 == ((c->unkC / 2) * 2 | 1)) {
            Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
        }

        if (obj->unk32 >= c->unkC * 2 + 1) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            e = &D_800EC410_game.mechanisms[c->unkE];
            e->state = DOOR_MOVING;
            c->state = STEPPATHLIFT_READY;
            Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
            c->unk6 = (D_800EC2F8_playerFloorObj == c->roomObj);
        }
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_StepPathLiftInitReady_8013D8D8, Mechanism_AppearOnSignalUpdate_8013E20C and Mechanism_EventCamOnTriggerUpdate_8013EF7C use them:
//   unk8 (watchEntry): spawn entry whose nonzero state shows the object; spawn entry whose state 1 starts event camera 3
//   unkE (targetEntry): spawn entry whose state this sets: DOOR_MOVING here (StepPathLift only; in room 0x42 its
//   target is a type-101 RiseOnActor door, load printout); the Update sets DOOR_RETURNING when a run starts (showing
//   its room object's model) and DOOR_MOVING when it ends
s32 Mechanism_StepPathLiftInitReady_8013D8D8(Mechanism *g) {
    RoomObj *obj;
    Mechanism *e;

    obj = &D_800EC410_game.roomObjs[g->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    e = &D_800EC410_game.mechanisms[g->unkE];
    e->state = DOOR_MOVING;
    g->state = STEPPATHLIFT_READY;
    g->unk6 = 0;
    return 0;
}

s32 Mechanism_MoverPathStep_8013D94C(RoomObj *obj) {
    PathNode *anim;
    RoomModel *node;
    s16 t;
    s16 idx;
    s32 denom;
    s32 nx;
    s32 ny;
    s32 nz;

    if (obj->unk22 < 0) {
        return 0;
    }

    anim = &(D_800EC410_game.pathNodes)[obj->unk22];
    t = obj->phase;
    denom = anim->duration * 2;
    nx = (u16)obj->baseX + t * (anim->x - obj->baseX) / denom;
    ny = (u16)obj->baseY + t * (anim->y - obj->baseY) / denom;
    nz = (u16)obj->baseZ + t * (anim->z - obj->baseZ) / denom;
    idx = obj->model;

    if (idx >= 0) {
        node = D_800B4E24_roomModels;
        node[idx].posX = nx;
        node[obj->model].posY = ny;
        node[obj->model].posZ = nz;
    }

    obj->z = nz;
    obj->x = nx;
    obj->y = ny;
    obj->areaMask = RoomObj_AreaMask_80088ACC(obj);
    obj->phase++;
    obj->unk32++;

    if (obj->phase >= anim->duration * 2) {
        obj->phase = 0;
        obj->unk22 = anim->next;
        if ((D_800EC410_game.pathNodes)[obj->unk22].duration <= 0) {
            obj->baseX = (D_800EC410_game.pathNodes)[obj->unk22].x;
            obj->baseY = (D_800EC410_game.pathNodes)[obj->unk22].y;
            obj->baseZ = (D_800EC410_game.pathNodes)[obj->unk22].z;
            obj->unk22 = (D_800EC410_game.pathNodes)[obj->unk22].next;
            obj->unk32 = 0;
        } else {
            obj->baseX = anim->x;
            obj->baseY = anim->y;
            obj->baseZ = anim->z;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_TriggerCamSEInit_8013DBF0 uses them:
//   unk8 (watchEntry): spawn entry whose state 1 starts the camera
//   unk14: nonzero starts in state 2 (done); Mechanisms_RestoreStates_8005AF6C writes it from the saved state on room re-entry (the entry's type is 42; 7 was the table index), so a finished camera stays done (seen in game)
s32 Mechanism_TriggerCamSEInit_8013DBF0(Mechanism *g) {
    Mechanism *e;
    s32 state;

    g->unk6 = 0;

    if (g->unk14 == 0) {
        e = &D_800EC410_game.mechanisms[g->unk8];
        state = e->state;
        if (state == TOUCHSWITCH_HIT) {
            g->state = state;
        } else {
            g->state = TRIGGERCAMSE_WAIT;
        }
    } else {
        g->state = TRIGGERCAMSE_DONE;
    }

    return 0;
}

// Mechanism fields as Mechanism_TriggerCamSEUpdate_8013DC5C uses them:
//   unk6 (timer): frames since the camera started; the SE stops at 0x3D
//   unk8 (watchEntry): spawn entry whose state 1 starts the camera (< 0 = disabled)
//   unkC (eventCam): event camera number + 1
//   unk12 (loopSE): loop SE 0xB9 handle
s32 Mechanism_TriggerCamSEUpdate_8013DC5C(Mechanism *g) {
    s16 slot;
    s32 state;
    Mechanism *e;

    slot = g->unk8;
    if (slot < 0) {
        return 0;
    }

    switch (g->state) {
    case TRIGGERCAMSE_WAIT:
        e = D_800EC410_game.mechanisms;
        e += slot;
        state = e->state;
        if (state == TOUCHSWITCH_HIT) {
            g->unk12 = Sound_PlayLooped_800879B8(0, 0xB9);
            EventCam_Start_8004D3BC(g->unkC - 1);
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            D_800EC2F8_playerFloorObj = -1;
            g->state = state;
            g->unk6 = 0;
        }
        break;
    case TRIGGERCAMSE_RUN:
        g->unk6 += 1;
        if (g->unk6 >= 0x3D) {
            Sound_StopSE_80088144(0xB9, g->unk12);
            g->state = TRIGGERCAMSE_DONE;
        }
        break;
    case TRIGGERCAMSE_DONE:
        break;
    }

    return 0;
}

s32 Mechanism_CountModels_8013DD64(Unk8013DD64_Obj *obj) {
    s16 idx;
    s32 lim;
    s32 i;
    Mechanism *p;

    idx = obj->watchEntry;
    if ((idx >= 0) && (obj->firstModel >= 0) && (obj->mesh >= 0)) {
        p = &D_800EC410_game.mechanisms[idx];
        lim = p->unk16;

        for (i = 0; i < obj->modelCount; i++) {
            if (i < lim - obj->countOffset) {
                RoomModel_BindFromTable_80015CE8((RoomModel *)((*(u8 **)&D_800B4E24_roomModels) + ((obj->firstModel + i) * ROOMMODEL_STRIDE)), obj->mesh);
            }
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_CamZonesPersistentInit_8013DE4C uses them:
//   unk8 (watchEntry): spawn entry whose count is compared with threshold
//   unkA (threshold): count at which every camera zone is set to CAMZONE_MODE_OFF
// Mechanism fields as Mechanism_CamZonesPersistentInit_8013DE4C uses them:
//   unk16 (count)
s32 Mechanism_CamZonesPersistentInit_8013DE4C(Mechanism *g) {
    s32 slot;
    s32 cond;
    Mechanism *p;

    slot = g->unk8;
    p = (Mechanism *)((s8 *)D_800EC410_game.mechanisms + slot * 0x18);
    cond = p->unk16 < g->unkA;
    g->state = CAMZONESPERSISTENT_WAIT;

    if (!cond) {
        g->state = CAMZONESPERSISTENT_DONE;
        ((s32 (*)(s32, Mechanism *))Camera_SetAllZonesPersistent_8004BD2C)(slot, g);
    }

    return 0;
}

// Mechanism fields as Mechanism_CamZonesPersistentUpdate_8013DEB4 uses them:
//   unk16 (count)
// Mechanism fields as Mechanism_CamZonesPersistentUpdate_8013DEB4 uses them:
//   state: 0 waiting, 1 count reached, 2 done
//   unk8 (watchEntry): spawn entry whose count is compared with threshold
//   unkA (threshold): count at which every camera zone is set to CAMZONE_MODE_OFF
s32 Mechanism_CamZonesPersistentUpdate_8013DEB4(Mechanism *p) {
    Mechanism *e;

    switch (p->state) {
    case CAMZONESPERSISTENT_WAIT:
        e = (Mechanism *)((u8 *)D_800EC410_game.mechanisms + p->unk8 * 0x18);
        if (e->unk16 >= p->unkA) {
            if (D_800EC410_game.playerMode == PLAYER_MODE_CAPTURE) {
                p->state = CAMZONESPERSISTENT_REACHED;
            }
        }
        break;
    case CAMZONESPERSISTENT_REACHED:
        if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
            p->state = CAMZONESPERSISTENT_DONE;
            Camera_SetAllZonesPersistent_8004BD2C();
        }
        break;
    case CAMZONESPERSISTENT_DONE:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_SignalMoverInit_8013DF6C uses them:
//   unk8 (watchEntry): spawn entry whose state 2 starts the path
//   unk16 (sound): loop SE 0xB1 handle (-1 = none)
s32 Mechanism_SignalMoverInit_8013DF6C(Mechanism *g) {
    RoomObj *obj;
    Mechanism *e;

    obj = &D_800EC410_game.roomObjs[g->roomObj];
    e = &D_800EC410_game.mechanisms[g->unk8];
    if (e->state == CAMZONESPERSISTENT_DONE) {
        g->state = SIGNALMOVER_MOVE;
        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
    } else {
        g->state = SIGNALMOVER_WAIT;
        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    }

    g->unk16 = -1;
    g->unk6 = 0;
    return 0;
}

// Mechanism fields as Mechanism_SignalMoverUpdate_8013E004 uses them:
//   unk8 (watchEntry): spawn entry whose state 2 starts the path
//   unkC (endStep): the path run stops when RoomObj.unk32 reaches endStep * 2
//   unk16 (sound)
s32 Mechanism_SignalMoverUpdate_8013E004(Mechanism *g) {
    RoomObj *obj;
    Mechanism *e;
    int state;

    obj = &D_800EC410_game.roomObjs[g->roomObj];

    switch (g->state) {
    case SIGNALMOVER_WAIT:
        e = &D_800EC410_game.mechanisms[g->unk8];
        state = e->state;
        if (state == CAMZONESPERSISTENT_DONE) {
            g->state = SIGNALMOVER_MOVE;
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            EventCam_Start_8004D3BC(2);
            g->unk6 = 0;
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            g->unk16 = Sound_PlayLooped_800879B8(0, 0xB1);
        }
        break;
    case SIGNALMOVER_MOVE:
        if (obj->unk32 >= g->unkC * 2) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            g->state = SIGNALMOVER_DONE;
            Sound_StopSE_80088144(0xB1, g->unk16);
            D_800EC410_game.freezeFlags = 0;
        }
        break;
    case SIGNALMOVER_DONE:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_AppearOnSignalInit_8013E120 uses them:
//   unk8 (watchEntry): spawn entry whose nonzero state shows the object (one already flagged 0x8000 at init is hidden instead)
s32 Mechanism_AppearOnSignalInit_8013E120(Mechanism *g) {
    RoomObj *obj;
    Mechanism *ent;
    int i;
    int j;
    int k;

    obj = &D_800EC410_game.roomObjs[g->roomObj];
    ent = &D_800EC410_game.mechanisms[g->unk8];
    if (ent->state != CAMZONESPERSISTENT_WAIT) {
        g->state = APPEARONSIGNAL_DONE;

        if (obj->flags & ROOMOBJ_FLAG_NO_COLLISION) {
            i = obj->model;
            if (i >= 0) {
                D_800B4E24_roomModels[i].areaMask = 0;
            }
        } else {
            obj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
            j = obj->model;
            if (j >= 0) {
                D_800B4E24_roomModels[j].areaMask = 0xFFFF;
            }
        }
    } else {
        g->state = APPEARONSIGNAL_WAIT;
        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        k = obj->model;
        if (k >= 0) {
            D_800B4E24_roomModels[k].areaMask = 0;
        }
    }

    g->unk6 = 0;
    return 0;
}

s32 Mechanism_AppearOnSignalUpdate_8013E20C(Mechanism *g) {
    RoomObj *obj;
    Mechanism *e;
    s32 idx;

    obj = D_800EC410_game.roomObjs + g->roomObj;

    if (g->state == APPEARONSIGNAL_WAIT) {
        e = D_800EC410_game.mechanisms + g->unk8;
        if (e->state != CAMZONESPERSISTENT_WAIT) {
            g->state = APPEARONSIGNAL_DONE;
            idx = obj->model;
            obj->flags = obj->flags & ~ROOMOBJ_FLAG_NO_COLLISION;

            if (idx >= 0) {
                D_800B4E24_roomModels[idx].areaMask = 0xFFFF;
            }
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_SpinEaseInit_8013E2A8 uses them:
//   unk8 (watchEntry): spawn entry whose nonzero state starts the ease
//   unkA (easeTarget): value both room objects' unk2A are eased to over 30 frames: their spin period (roomobj.h unk2A for spin shapes; seen in the running game, the spin phase wraps at the new value after the ease)
//   unk12 (loopSE): loop SE 0xB4 handle
//   unk14 (easeStart0): roomObjs[roomObj].unk2A at room start, the start of the ease
//   unk16 (easeStart1): roomObjs[roomObj + 1].unk2A at room start, the start of the ease
s32 Mechanism_SpinEaseInit_8013E2A8(Mechanism *g) {
    Mechanism *e = &D_800EC410_game.mechanisms[g->unk8];
    RoomObj *obj;

    if (e->state != BREAKABLE_INTACT) {
        g->state = SPINEASE_DONE;
        obj = &D_800EC410_game.roomObjs[g->roomObj];
        obj->unk2A = g->unkA;
        obj = &D_800EC410_game.roomObjs[g->roomObj + 1];
        obj->unk2A = g->unkA;
    } else {
        g->state = SPINEASE_WAIT;
        obj = &D_800EC410_game.roomObjs[g->roomObj];
        g->unk14 = obj->unk2A;
        g->unk16 = D_800EC410_game.roomObjs[g->roomObj + 1].unk2A;
        g->unk12 = Sound_PlayLooped_800879B8(0, 0xB4);
    }

    g->unk6 = 0;
    return 0;
}

// Mechanism fields as Mechanism_SpinEaseUpdate_8013E3A4 uses them:
//   unk6 (timer): frames into the 30-frame ease
//   unk8 (watchEntry): spawn entry whose nonzero state starts the ease
//   unkA (easeTarget): value both room objects' unk2A are eased to over 30 frames: their spin period (roomobj.h unk2A for spin shapes; seen in the running game, the spin phase wraps at the new value after the ease)
//   unk12 (loopSE): loop SE 0xB4 handle
//   unk14 (easeStart0): roomObjs[roomObj].unk2A at room start, the start of the ease
//   unk16 (easeStart1): roomObjs[roomObj + 1].unk2A at room start, the start of the ease
s32 Mechanism_SpinEaseUpdate_8013E3A4(Mechanism *g) {
    RoomObj *obj;
    Mechanism *e;
    s16 slot;

    if (g->state != SPINEASE_EASE) {
        if (g->state < 2) {
            if (g->state == SPINEASE_WAIT) {
                slot = g->unk8;
                e = D_800EC410_game.mechanisms + slot;
                if (e->state != BREAKABLE_INTACT) {
                    g->state = SPINEASE_EASE;
                    g->unk6 = 0;
                }

                ((void (*)(s32))Mechanism_SpinEaseEffects_801426B0)(slot);
            }
        }
    } else {
        g->unk6++;
        if (g->unk6 >= 30) {
            g->state = SPINEASE_DONE;
            Sound_StopSE_80088144(0xB4, g->unk12);
            obj = D_800EC410_game.roomObjs + g->roomObj;
            obj->unk2A = g->unkA;
            obj = &D_800EC410_game.roomObjs[g->roomObj + 1];
            obj->unk2A = g->unkA;
        } else {
            Sound_ScaleSEVolume_80087C7C(0xB4, g->unk12, 30 - g->unk6, 30);
            obj = D_800EC410_game.roomObjs + g->roomObj;
            obj->unk2A = g->unk14 + (g->unkA - g->unk14) * g->unk6 / 30;
            obj = &D_800EC410_game.roomObjs[g->roomObj + 1];
            obj->unk2A = g->unk16 + (g->unkA - g->unk16) * g->unk6 / 30;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_LinkValueOnSignalInit_8013E59C and Mechanism_LinkValueOnSignalUpdate_8013E64C use them:
//   unk6: zeroed by Init; neither function reads it
//   unk8 (entry)
//   unkA (value)
// LinkNode fields as Mechanism_LinkValueOnSignalInit_8013E59C and Mechanism_LinkValueOnSignalUpdate_8013E64C use them:
//   unk4 (value)
int Mechanism_LinkValueOnSignalInit_8013E59C(Mechanism *task)
{
    Mechanism *entry = &D_800EC410_game.mechanisms[task->unk8];
    RoomObj *object;
    LinkNode *link;

    if (entry->state != BREAKABLE_INTACT) {
        task->state = LINKVALUEONSIGNAL_DONE;
        object = &D_800EC410_game.roomObjs[task->roomObj];
        if (object->link >= 0) {
            link = &(D_800EC410_game.links)[object->link];
            if (link->type == 3 && link->letter == 90) {
                link->unk4 = task->unkA;
            }
        }
    } else {
        task->state = LINKVALUEONSIGNAL_WAIT;
    }

    task->unk6 = 0;
    return 0;
}

int Mechanism_LinkValueOnSignalUpdate_8013E64C(Mechanism *task)
{
    u32 base = PTOI(u32, (&D_800EC410_game));
    Engine *engine;
    Mechanism *entry;
    Object *object;
    LinkNode *link;
    engine = (Engine *)(base + 0x8000);

    if (task->state == LINKVALUEONSIGNAL_WAIT) {
        entry = &engine->entries[task->unk8];
        if (entry->state != BREAKABLE_INTACT) {
            task->state = LINKVALUEONSIGNAL_DONE;
            object = &engine->objects[task->roomObj];
            if (object->link >= 0) {
                link = &engine->links[object->link];
                if (link->type == 3 && link->letter == 90) {
                    link->unk4 = task->unkA;
                }
            }
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_RideSinkInit_8013E704 uses them:
//   unk6 (timer): frames before it returns after Spike leaves
//   unk10 (prevX): room object x last carried (Mechanism_CarryLinked prevPos)
//   unk12 (prevY): room object y last carried (Mechanism_CarryLinked prevPos)
//   unk14 (prevZ): room object z last carried (Mechanism_CarryLinked prevPos)
s32 Mechanism_RideSinkInit_8013E704(Mechanism *g) {
    RoomObj *obj;

    obj = D_800EC410_game.roomObjs + g->roomObj;
    g->state = RIDESINK_IDLE;
    g->unk6 = 0;
    g->unk10 = obj->x;
    g->unk12 = obj->y;
    g->unk14 = obj->z;
    D_80144630_liftLoopSE = -1;
    obj->baseY = obj->y;
    return 0;
}

// Lift that sinks (y grows, up to rideLimit) while Spike stands on it or its linked chain is ridden,
// and rises back to baseY at half returnStep once a 30-frame timer runs below 0 after he leaves (at full returnStep while the watched entry's state is 1). Does nothing while playerMode is 8 or mechanisms[18].state is 1. Shares one loop-SE handle (D_80144630_liftLoopSE) across all instances.
// Mechanism fields as Mechanism_RideSinkUpdate_8013E774 uses them:
//   unk6 (timer): frames before it returns after Spike leaves
//   unk8 (linked): linked spawn entry (-1 = none): ridden chain test and carried entry
//   unkA (rideLimit): largest y offset from baseY while ridden
//   unkC (returnStep): subtracted from y per frame on the way back (half in state 4)
//   unkE (rideStep): added to y (and Spike's moveY) per frame while ridden
//   unk10 (prevPos): room object position last carried (Mechanism_CarryLinked prevPos)
//   unk16 (watchEntry): spawn entry whose state 1 sends it back to baseY
s32 Mechanism_RideSinkUpdate_8013E774(Mechanism *g) {
    Mechanism *e;
    RoomObj *obj;

    if (D_800EC410_game.playerMode == PLAYER_MODE_CAPTURE) {
        return 0;
    }

    if (D_800EC410_game.mechanisms[18].state == SIGNALMOVER_MOVE) {
        return 0;
    }

    obj = &D_800EC410_game.roomObjs[g->roomObj];
    e = &D_800EC410_game.mechanisms[g->unk16];
    if (e->state == FLOORSWITCH_PRESSED) {
        g->state = RIDESINK_SWITCH_RISE;

        if (D_80144630_liftLoopSE < 0) {
            D_80144630_liftLoopSE = Sound_PlayLooped_800879B8(0, 0xB1);
        }
    } else if (D_800EC2F8_playerFloorObj == g->roomObj || Mechanism_ChainRidden_80094B28(g->unk8) != 0) {
        g->state = RIDESINK_RIDDEN;

        if (D_80144630_liftLoopSE < 0) {
            D_80144630_liftLoopSE = Sound_PlayLooped_800879B8(0, 0xB1);
        }
    } else if (g->state != RIDESINK_RISE) {
        g->state = RIDESINK_LEFT;

        if (D_80144630_liftLoopSE >= 0) {
            Sound_StopSE_80088144(0xB1, D_80144630_liftLoopSE);
            D_80144630_liftLoopSE = -1;
        }
    }

    switch (g->state) {
    case RIDESINK_IDLE:
        break;
    case RIDESINK_SWITCH_RISE:
        g->unk6 = 0x1E;
        obj->y -= g->unkC;
        if (obj->y < obj->baseY) {
            obj->y = obj->baseY;

            if (D_80144630_liftLoopSE >= 0) {
                Sound_StopSE_80088144(0xB1, D_80144630_liftLoopSE);
                D_80144630_liftLoopSE = -1;
            }
        }
        break;
    case RIDESINK_RIDDEN:
        g->unk6 = 0x1E;
        D_800EC2A0_player.moveY += g->unkE;
        obj->y += g->unkE;
        if (obj->baseY + g->unkA < obj->y) {
            obj->y = obj->baseY + g->unkA;

            if (D_80144630_liftLoopSE >= 0) {
                Sound_StopSE_80088144(0xB1, D_80144630_liftLoopSE);
                D_80144630_liftLoopSE = -1;
            }
        }
        break;
    case RIDESINK_LEFT:
        g->unk6--;
        if (g->unk6 < 0) {
            g->state = RIDESINK_RISE;
        }
        break;
    case RIDESINK_RISE:
        obj->y -= g->unkC / 2;
        if (obj->y < obj->baseY) {
            obj->y = obj->baseY;

            if (D_80144630_liftLoopSE >= 0) {
                Sound_StopSE_80088144(0xB1, D_80144630_liftLoopSE);
                D_80144630_liftLoopSE = -1;
            }
        }
        break;
    }

    if (g->state == RIDESINK_IDLE) {
        return 0;
    }

    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].posY = obj->y;
    }

    if (g->unk8 >= 0) {
        Mechanism_CarryLinked_80094C4C(g->unk8, (Vec3s *)obj, (Vec3s *)&g->unk10);
    }

    return 0;
}

// Mechanism fields as Mechanism_PathAppearInit_8013EA44 uses them:
//   unkA (watchEntry): spawn entry whose state 1 starts the object (< 0 = none)
//   unkC (endStep): step count at which the path run stops (Init fast-forwards to it with Mechanism_PathSkipNode)
//   unkE (useSE): > 0: loop SE 0xB1 while it runs, plus SE 0x9B when it starts and when it stops (Update)
s32 Mechanism_PathAppearInit_8013EA44(Mechanism *g) {
    SVECTOR scale;
    RoomObj *obj;
    Mechanism *e;
    s32 idx;
    s32 slot;

    obj = &D_800EC410_game.roomObjs[g->roomObj];
    idx = obj->model;
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;

    if (idx >= 0) {
        D_800B4E24_roomModels[idx].areaMask = 0;
    }

    slot = g->unkA;
    g->unk6 = 0;

    if (slot < 0) {
        // goto fail: both checks share the failure tail; early returns with the tail copied change the code; needed for the byte match
        goto fail;
    }

    e = &D_800EC410_game.mechanisms[slot];
    if (e->state != TOUCHSWITCH_HIT) {
        goto fail;
    }

    idx = obj->model;
    if (idx >= 0) {
        D_800B4E24_roomModels[idx].areaMask = 0xFFFF;
    }

    g->state = PATHAPPEAR_DONE;
    // tested at the top on every pass (a plain while loop gets rotated); needed for the byte match
    while (1) {
        if (obj->unk32 >= g->unkC) {
            break;
        }

        Mechanism_PathSkipNode_8013ED24(obj);
    }

    if (obj->model >= 0) {
        scale.vx = 0x1000;
        scale.vy = 0x1000;
        scale.vz = 0x1000;
        Matrix_FromScale_800147F0((unsigned short *)&scale, (unsigned short *)D_800B4E24_roomModels[obj->model].rotOrMtx);
    }

    return 0;
fail:
    g->state = PATHAPPEAR_WAIT;
    return 0;
}

// Mechanism fields as Mechanism_PathAppearUpdate_8013EB94 uses them:
//   unk6 (timer): frames since the signal; appears at 11
//   unkA (watchEntry): spawn entry whose state 1 starts the object (< 0 = none)
//   unkC (endStep): step count at which the path run stops (Init fast-forwards to it with Mechanism_PathSkipNode)
//   unkE (useSE): > 0: loop SE 0xB1 while it runs, plus SE 0x9B when it starts and when it stops
//   unk14 (loopSE): loop SE 0xB1 handle
s32 Mechanism_PathAppearUpdate_8013EB94(Mechanism *g) {
    RoomObj *obj;
    Mechanism *e;
    s32 state;
    s32 idx;

    obj = &D_800EC410_game.roomObjs[g->roomObj];

    switch (g->state) {
    case PATHAPPEAR_WAIT:
        if (g->unkA >= 0) {
            e = &D_800EC410_game.mechanisms[g->unkA];
            state = e->state;
            if (state == TOUCHSWITCH_HIT) {
                g->state = state;
                g->unk6 = 0;
            }
        }
        break;
    case PATHAPPEAR_DELAY:
        g->unk6 = g->unk6 + 1;
        if (g->unk6 >= 0xB) {
            idx = obj->model;
            if (idx >= 0) {
                D_800B4E24_roomModels[idx].areaMask = 0xFFFF;
            }

            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            g->state = PATHAPPEAR_RUN;

            if (g->unkE > 0) {
                g->unk14 = Sound_PlayLooped_800879B8(0, 0xB1);
                Sound_PlaySE_800878D0(0x9B);
            }
        }
        break;
    case PATHAPPEAR_RUN:
        if (obj->unk32 >= g->unkC) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            g->state = PATHAPPEAR_DONE;

            if (g->unkE > 0) {
                Sound_StopSE_80088144(0xB1, g->unk14);
                Sound_PlaySE_800878D0(0x9B);
            }
        }
        break;
    }

    return 0;
}

// PathNode fields as Mechanism_PathSkipNode_8013ED24 uses them:
//   unk6: with unk8/unkA: copied into RoomObj.sizeX/Y/Z here; RoomObjKind08_PathStep_80089E4C (room_obj.c) copies them to sizeX/Y/Z for kind 12 but reads them as rotations in degrees*100 for kind 8 and as scale numerators for the other kinds, so the role depends on the kind
s32 Mechanism_PathSkipNode_8013ED24(RoomObj *obj) {
    PathNode *frame;
    s16 next;

    if (obj->unk22 < 0) {
        return 0;
    }

    frame = &(D_800EC410_game.pathNodes)[obj->unk22];
    obj->sizeX = frame->unk6;
    obj->sizeY = frame->unk8;
    obj->sizeZ = frame->unkA;
    next = (D_800EC410_game.pathNodes)[obj->unk22].next;
    obj->unk32 = obj->unk32 + 1;
    obj->unk22 = next;
    return 0;
}

s32 Mechanism_TriggerOnCountInit_8013EDA0(Mechanism *g) {
    Mechanism *e;

    e = D_800EC410_game.mechanisms + g->unk8;
    if (e->unk16 > g->unkA) {
        Mechanism_Trigger_8008FD10(g->unkE, g);
        Mechanism_Trigger_8008FD10(g->unk10, g);
        g->state = TRIGGERONCOUNT_DONE;
    } else {
        g->state = TRIGGERONCOUNT_WAIT;
    }

    return 0;
}

s32 Mechanism_TriggerOnCountUpdate_8013EE2C(Mechanism *g) {
    s16 t;

    t = g->state;
    if (t != TRIGGERONCOUNT_REACHED) {
        if (t < TRIGGERONCOUNT_DONE) {
            if (t == TRIGGERONCOUNT_WAIT) {
                Mechanism *e;

                e = (Mechanism *)((u8 *)D_800EC410_game.mechanisms + g->unk8 * sizeof(Mechanism));
                if (e->unk16 > g->unkA) {
                    if (D_800EC410_game.playerMode == PLAYER_MODE_CAPTURE) {
                        g->state = TRIGGERONCOUNT_REACHED;
                    }
                }
            }
        }
    } else {
        if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
            Mechanism_Trigger_8008FD10(g->unkE, g);
            Mechanism_Trigger_8008FD10(g->unk10, g);

            if (g->unkC > 0) {
                EventCam_Start_8004D3BC(g->unkC - 1);
                D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            }

            g->state = TRIGGERONCOUNT_DONE;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_EventCamOnTriggerInit_8013EF2C uses them:
//   unk8 (watchEntry): spawn entry whose state 1 starts event camera 3
s32 Mechanism_EventCamOnTriggerInit_8013EF2C(Mechanism *g) {
    Mechanism *e;
    s32 state;

    e = D_800EC410_game.mechanisms + g->unk8;
    state = e->state;
    if (state == TOUCHSWITCH_HIT) {
        g->state = state;
    } else {
        g->state = EVENTCAMONTRIGGER_WAIT;
    }

    return 0;
}

s32 Mechanism_EventCamOnTriggerUpdate_8013EF7C(Mechanism *g) {
    s32 state;
    Mechanism *e;

    if (g->state == EVENTCAMONTRIGGER_WAIT) {
        e = (Mechanism *)((u8 *)D_800EC410_game.mechanisms + g->unk8 * sizeof(Mechanism));
        state = e->state;
        if (state == TOUCHSWITCH_HIT) {
            g->state = state;
            EventCam_Start_8004D3BC(3);
            g->unk6 = 0;
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
        }
    }

    return 0;
}

// ---- TV Tower -------------------------------------------------------------

void TVTower_TankCamBoard_8013F000(void)
{
    D_80144638_boardDir = D_800EC2A0_player.dir;
    Camera_ExitLook_80048450();
    Camera_EndRadarView_80048768();
}

void TVTower_TankFirstPersonSprite_8013F058(void) {
    s32 idx;
    u32 bit;
    Prim24 *p;
    OtBuf *e;

    idx = D_800EC410_game.frame & 0x1F;
    bit = D_800EC410_game.frame & 8;

    if (idx >= 0x10) {
        idx = 0x1F - idx;
    }

    idx = idx * 8 + 0x60;
    p = (Prim24 *)D_800EC410_game.prim;
    e = (OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    setlen(p, 5);
    p->code[0] = _get_mode(0, 1, getTPage(0, 0, 704, 256));
    p->code[1] = (idx << 16) | (idx << 8) | idx | 0x66000000;
    p->code[2] = 0x7000A4;
    p->code[4] = 0x200038;
    p->code[3] = (bit << 10) | 0x7CED00A0;
    p->tag = (p->tag & 0xFF000000) | (e->ot[1] & 0x00FFFFFF);
    e->ot[1] = (e->ot[1] & 0xFF000000) | (PTOI(u32, p)& 0x00FFFFFF);
    D_800EC410_game.prim = p + 1;
}

void TVTower_TankCamFollow_8013F148(CameraActor *a) {
    SVECTOR vec;
    MATRIX mtx;
    #ifdef APE_NATIVE
    Spad *sp = (Spad *)(uintptr_t)psx_scratchpad;
    #else
    Spad *sp = (Spad *)0x1F800000;
    #endif
    s32 x;
    s32 y;
    s32 t;
    s32 d;

    Camera_TrackFocus_80048DF0(a);
    a->dist = (a->dist * 3 + 0x400) / 4;
    Camera_ReadDpad_8004925C(a);

    if (!(D_800E5538_padHeld & (PAD_RIGHT | PAD_LEFT))) {
        a->yawDiff = (a->yawDiff * 3) / 4;
    }

    d = a->yawDiff + 0x1000;
    a->yaw = (a->behindYaw + d) % 0x1000;
    a->swingTimer = 0;
    a->recenterTimer = 0;
    Matrix_FromDirYAxis_80014AA4((s32 *)D_800EC300_playerDir, (s32 *)((SVECTOR *)(D_800EC300_playerDir + sizeof(SVECTOR))), &mtx, 0);
    vec.vx = 0;
    vec.vy = 0;
    vec.vz = -a->dist;
    ApplyMatrixSV(&mtx, &vec, &vec);
    x = (s16)sp->focusDirX / 16;
    y = (s16)sp->focusDirZ;
    sp->atTargetX = sp->focusX + x;
    sp->atTargetY = sp->focusY + (vec.vy - 0x3C);
    sp->atTargetZ = sp->focusZ + y / 16;
    t = rcos(a->yaw) * a->dist;
    sp->eyeTargetY = sp->focusY - (vec.vy + 0x140);
    sp->eyeTargetX = sp->atTargetX + (t >> 12);
    sp->eyeTargetZ = sp->atTargetZ + ((rsin(a->yaw) * a->dist) >> 12);
    Camera_EaseAt_80047578(a, 2, 8, 2);
    Camera_EaseEye_80047484(a, 2, 4, 2);
    a->eye.vy += (u16)a->inputEyeY;
    Camera_KeepEyeAboveGround_80048F8C(a);
    a->prevYaw = a->yaw;
}

// Stage camera motion hook (D_800AF220_camMotionHooks entry 9 = 0x8013F37C): at = midpoint of Spike and the camera aim point in x/z, 0x190 above Spike; eye 0x800 to Spike's +x, 3/4 of the way from Spike to the aim point in z, another 0x190 up.
void TVTower_CameraHook_8013F37C(s32 cam) {
    ScratchPad *sp;
    LocalVec vec;

    #ifdef APE_NATIVE
    sp = (ScratchPad *)(uintptr_t)psx_scratchpad;
    #else
    sp = (ScratchPad *)0x1F800000;
    #endif
    sp->focusX = D_800EC2A0_player.posX;
    sp->focusY = D_800EC2A0_player.posY;
    sp->focusZ = D_800EC2A0_player.posZ;
    Camera_GetAimPoint_8004B914((CameraActor *)cam, 2, (SVECTOR *)&vec);
    vec.y += D_800E698A_camZoneHalfY;
    sp->atTargetX = (vec.x + (s16)sp->focusX) / 2;
    sp->atTargetY = D_800EC2A0_player.posY - 0x190;
    sp->atTargetZ = (vec.z + (s16)sp->focusZ) / 2;
    Camera_EaseAt_80047578((CameraActor *)cam, 6, 6, 6);
    sp->eyeTargetX = sp->focusX + 0x800;
    sp->eyeTargetZ = (vec.z * 3 + (s16)sp->focusZ) / 4;
    sp->eyeTargetY = sp->atTargetY - 0x190;
    Camera_EaseEye_80047484((CameraActor *)cam, 6, 2, 6);
}

// ---- Zako types 0x42, 0x4C ------------------------------------------------

void ZakoAI_Type42_4C_LoadModelAtZako_8013F4B0(Zako *z, UnkD80144690 *part, s32 model) {
    Zako_SetTypeModel_80052058((Zako *)part, model);
    Zako_GetAnimTable_800520C8((Zako *)part, model);
    part->animFrame = 0;
    *(s16 *)&part->dir.b[6] = 3;
    part->dir = *(Bytes8 *)&z->dir;
    part->posX = z->posX;
    part->posY = z->posY;
    part->posZ = z->posZ;
}

void ZakoAI_Type42_4C_DrawPart_8013F550(s32 idx) {
    Obj70 *obj;

    obj = &((Obj70 *)&D_80144690_type42Parts)[idx];
    if (Obj_IsOffscreen_80051430((VECTOR *)obj->pos, 0, 0) == 0) {
        Matrix_FromDir_8001486C((SVECTOR *)obj->dir, obj->boneMats);
        Model_PoseBones_800157A0((SkinnedModel *)obj, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)obj);
        Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (SkinnedModel *)obj);
    }
}

s32 ZakoAI_Type42_4C_FindFreeShot_8013F5F4(void) {
    s32 i;

    for (i = 3; i >= 0; i--) {
        if (D_80144640_type42Shots[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type42_4C_FireShot_8013F630(Zako *o, s16 ox, s16 oy, s16 oz, s32 mode) {
    SVECTOR v;
    ZakoType42Shot *b;
    s32 idx;
    s32 ang;
    s16 cs, sn;
    s32 d;
    s32 t;
    s32 dy;
    s32 p1, p2, p3, p4;

    idx = ZakoAI_Type42_4C_FindFreeShot_8013F5F4();
    if (idx == -1) {
        return;
    }

    b = &D_80144640_type42Shots[idx];
    { s32 _k = 0x1000; ang = (o->heading + (o->turnStep + _k)) % 0x1000; }
    cs = rcos(ang);
    sn = rsin(ang);
    p1 = cs * oz >> 12;
    p2 = sn * ox >> 12;
    b->x = p2 + (o->posX + p1);
    b->y = o->posY - oy;
    p3 = sn * oz >> 12;
    p4 = -(cs * ox) >> 12;
    b->z = p4 + (o->posZ + p3);
    b->timer++;
    d = Vec_Length_80046638(D_800EC2A0_player.posX - b->x, 0, D_800EC2A0_player.posZ - b->z);

    if (mode != 0) {
        if (d > 0x400) {
            v.vx = D_800EC2A0_player.posX - b->x;
            v.vy = 0;
            v.vz = D_800EC2A0_player.posZ - b->z;
            VectorNormalSS(&v, &v);
            b->vx = v.vx / 72;
            b->vz = v.vz / 72;
            b->gravity = 1;
            t = d / 56;
            if (t == 0) {
                b->vy = 0;
            } else {
                { s32 _k = 0x80; b->vy = (D_800EC2A0_player.posY - (b->y + _k)) / t - t / 2; }
            }
        } else {
            v.vx = D_800EC2A0_player.posX - b->x;
            { s32 _k = 0x80; v.vy = D_800EC2A0_player.posY - (b->y + _k); }
            v.vz = D_800EC2A0_player.posZ - b->z;
            VectorNormalSS(&v, &v);
            b->vx = v.vx / 72;
            b->vy = v.vy / 72;
            b->vz = v.vz / 72;
            b->gravity = 0;
        }
    } else {
        t = d / 85;
        b->gravity = 2;
        b->vx = cs / 48;
        b->vz = sn / 48;

        if (t == 0) {
            b->vy = 0;
        } else {
            { s32 _k = 0x80; dy = D_800EC2A0_player.posY - (b->y + _k); }
            if (dy < -0x64) {
                dy = -0x64;
            }

            b->vy = dy / t - t;
        }
    }

    b->owner = o->slot;
    Obj_PlaySE_80055424(o, 0x77);
}

s32 ZakoAI_Type42_4C_ShotHitGround_8013FA7C(ZakoType42Shot *pos) {
    return Ground_GetHeight_80043420(pos->x, pos->y, pos->z) < pos->y;
}

void ZakoAI_Type42_4C_ShotTrail_8013FAC0(short *shot) {
    short pos[3];

    pos[0] = shot[0];
    pos[1] = shot[1];
    pos[2] = shot[2];
    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, pos);
}

void ZakoAI_Type42_4C_ShotBurst_8013FB00(ZakoType42Shot *shot) {
    u16 pos[3];

    pos[0] = shot->x;
    pos[1] = shot->y;
    pos[2] = shot->z;
    Effect_Spawn_80069918(EFFECT_EXPLOSION, pos);
}

void ZakoAI_Type42_4C_UpdateShots_8013FB40(void) {
    Vec3s pos;
    Vec3s tmp;
    ZakoType42Shot *p;
    Zako *owner;
    s32 i;
    s32 res;
    ShotModel *g = &D_801447E0_type42ShellModel;

    for (i = 3; i >= 0; i--) {
        p = &D_80144640_type42Shots[i];
        if (p->timer != 0) {
            p->timer++;
            p->vy += p->gravity;
            owner = &D_800E6A20_zako[p->owner];
            ZakoAI_Type42_4C_ShotTrail_8013FAC0((short *)p);
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            res = Zako_PopHitResult_8005830C(owner, 0);
            if (ZakoAI_Type42_4C_ShotHitGround_8013FA7C(p) != 0 || owner->posY + 0x600 < p->y || res == CONTACT_ATTACK_LANDED) {
                tmp.x = p->x;
                tmp.y = p->y;
                tmp.z = p->z;
                pos = tmp;
                Sound_PlaySEAt_80087AF8(0x4D, (Vec3u *)&pos);
                p->timer = 0;
                ZakoAI_Type42_4C_ShotBurst_8013FB00(p);
            } else {
                g->posX = p->x;
                g->posY = p->y;
                g->posZ = p->z;
                g->dir.vx = p->vx;
                g->dir.vy = p->vy;
                g->dir.vz = p->vz;
                VectorNormalSS(&g->dir, &g->dir);
                ZakoAI_Type42_4C_DrawPart_8013F550(3);
                owner->hit[0] = PTOI(s32, Zako_AddHitSphere_8005815C(owner, 0x64, p->x, p->y, p->z, 0x201, 0x203));
            }
        }
    }
}

void ZakoAI_Type42_4C_InitShots_8013FD48(void) {
    s32 i;

    for (i = 3; i >= 0; i--) {
        D_80144640_type42Shots[i].timer = 0;
    }

    Zako_AddFrameHook_800575A8(ZakoAI_Type42_4C_UpdateShots_8013FB40);
}

void ZakoAI_Type42_4C_LoadParts_8013FD8C(Zako *z) {
    ZakoAI_Type42_4C_LoadModelAtZako_8013F4B0(z, (UnkD80144690 *)&D_80144690_type42Parts[0], 0x85);
    ZakoAI_Type42_4C_LoadModelAtZako_8013F4B0(z, (UnkD80144690 *)&D_80144690_type42Parts[1], 0x86);
    ZakoAI_Type42_4C_LoadModelAtZako_8013F4B0(z, (UnkD80144690 *)&D_80144690_type42Parts[2], 0xB4);
    ZakoAI_Type42_4C_LoadModelAtZako_8013F4B0(z, (UnkD80144690 *)&D_80144690_type42Parts[3], 0x87);
    z->unk8F = 0;
    ZakoAI_Type42_4C_InitShots_8013FD48();
}

void ZakoAI_Type42_4C_EmergeEffect_8013FE00(Zako *z, s32 phase) {
    SVECTOR spawnPos;
    SVECTOR pos;

    if ((D_800EC410_game.frame & 3) == 0) {
        memset(&pos, 0, 8);
        pos.vx = z->homeX;
        pos.vy = z->homeY;
        pos.vz = z->homeZ;
        spawnPos = pos;
        Effect_SpawnRings_800702E4(&spawnPos, (RingEffect *)&D_80144418_emergeRings[phase * 0xA8], 1, 0, 0);
        Effect_SpawnRings_800702E4(&spawnPos, (RingEffect *)&D_80144418_emergeRings[phase * 0xA8 + 0x54], 1, 0, 0);
    }
}

s32 ZakoAI_Type42_4C_Emerge_8013FEE8(Zako *z) {
    Globals *g = ((Globals *)&D_80144690_type42Parts);

    switch (z->unk8F) {
    case 0:
        g->animFrame++;
        if (g->animFrame == 1) {
            z->loopSE = Sound_AddLoopEntry_8008850C(0x70AE, 0x1000, &z->posX);
        } else if (g->animFrame == 0x18) {
            Sound_FreeLoopSlot_800881F8(z->loopSE);
            Obj_PlaySE_80055424(z, 0x5C);
        }

        if (g->animFrame < 0x14) {
            ZakoAI_Type42_4C_EmergeEffect_8013FE00(z, 0);
        } else {
            ZakoAI_Type42_4C_EmergeEffect_8013FE00(z, 1);
        }

        if (g->animFrame >= 0x27) {
            z->size = 0xA;
            z->unk8F = 1;
            z->loopSE = Sound_AddLoopEntry_8008850C(0x70AE, 0x1000, &z->posX);
            Zako_EnableCollision_80051DEC(z);
            Obj_Countdown_800558AC(z, 0xD);
            return 0;
        }

        return 0;
    case 1:
        ZakoAI_Type42_4C_EmergeEffect_8013FE00(z, 1);
        z->posY -= 8;

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            Sound_FreeLoopSlot_800881F8(z->loopSE);
            z->unk8F = 2;
        }

        return 0;
    case 2:
        if (g->animFrame >= 0x37) {
            return 1;
        }

        g->animFrame++;
        if (g->animFrame == 0x18) {
            Obj_PlaySE_80055424(z, 0x5E);
        }

        return 0;
    }

    return 0;
}

void ZakoAI_Type42_4C_DrawAnimPart_801400A4(Zako *z) {
    Type42DrawAnimPartThing *p = &D_80144770_type42AnimPart;
    u16 old;
    s32 nw;

    if ((z->size != 0) && (z->flags.w & 1) && ((u16)z->status != 1)) {
        p->posX = z->posX;
        p->posY = z->posY;
        p->posZ = z->posZ;
        p->dir = *(Bytes8 *)&z->dir;
        old = p->animFrame;
        nw = old + 1;
        p->animFrame = nw;

        if (z->state == ZAKO_T42_4C_STATE_HIT) {
            if ((u16)(old - 2) >= 0x10) {
                p->animFrame = 4;
            }
        } else if ((u16)nw >= 4) {
            p->animFrame = 0;
        }

        ZakoAI_Type42_4C_DrawPart_8013F550(2);
    }
}

// Called through a cast where the bytes need it: calls that pass no arguments.
s32 ZakoAI_Type42_4C_CheckValidHit_8014018C(Zako *z) {
    if (((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) && (Player_WithinXZ_80057114(z->posX, z->posZ, 0x1200) != 0)) {
        if ((Collision_GetShape_800721D0((u16)z->contact & CONTACT_NODE_MASK)->unk24 & 0xFF00) == 0x800) {
            return 1;
        }

        Obj_PlaySE_80055424(z, 0x67);
        return 0;
    }

    return 0;
}

void ZakoAI_Type42_4C_HandleSignal_8014020C(Zako *z) {
    if (z->life != 0) {
        if (z->monkeySignal == ZAKO_SIGNAL_MONKEY_ENTER_NODE) {
            if (!(z->flags.w & 1)) {
                z->flags.w |= 1;
                z->state = ZAKO_T42_4C_STATE_RISE_OR_HIDE;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
            } else {
                z->flags.w &= ~1;
                z->state = ZAKO_T42_4C_STATE_RISE_OR_HIDE;
                z->anim = 1;
                z->animFrame = z->animTable[1].start;
            }
        }
    } else {
        z->status = 2;
    }
}

// SVECTOR fields as ZakoAI_Type42_4C_TakeHit_80140298 uses them:
//   pad (w)
s32 ZakoAI_Type42_4C_TakeHit_80140298(Zako *self) {
    SVECTOR spawnPos;
    SVECTOR pos;
    s32 life;
    s32 left;

    // CheckValidHit takes the zako; self reaches it through a0
    if ((self->state != ZAKO_T42_4C_STATE_HIT) && (self->state != ZAKO_T42_4C_STATE_RISE_OR_HIDE) && (((s32 (*)(void))ZakoAI_Type42_4C_CheckValidHit_8014018C)() != 0)) {
        memset(&pos, 0, 8);
        pos.vx = self->posX;
        pos.vy = self->posY;
        pos.vz = self->posZ;
        spawnPos = pos;
        Effect_Spawn_80069918(EFFECT_PUFF, &spawnPos);
        Effect_Spawn_80069918(EFFECT_RAYS, &spawnPos);
        life = self->life;
        self->status = 0;

        if (life != 0) {
            left = life - 1;
            self->life = left;

            if (((left & 0xFF) != 0) && ((self->flags.w & 1) != 0)) {
                self->state = ZAKO_T42_4C_STATE_HIT;
                self->anim = 4;
                self->animFrame = self->animTable[4].start;
                Obj_PlaySE_80055424(self, 0x78);
            } else {
                self->life = 0;
                Zako_SpawnEffect_80057524(self, EFFECT_EXPLOSION, 0, 0x12C, 0);
                Obj_PlaySE_80055424(self, 0x79);
                self->status = 2;
                self->velY = -0x5A;
                self->state = ZAKO_T42_4C_STATE_BLOWN_UP;
                self->rotZ = 0;
                self->rotX = 0;
                self->flags.w &= ~1;
                self->anim = 1;
                self->flags.w = (self->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_EULER;
                self->animFrame = self->animTable[1].start;
                Zako_SetTypeModel_80052058(self, 0x8D);
            }

            Obj_TurnToward_8005687C(self, D_800EC2A0_player.posX - self->posX, D_800EC2A0_player.posZ - self->posZ, 0, 0x1000);
            return 1;
        }

        Obj_PlaySE_80055424(self, 0x60);
        return 1;
    }

    return 0;
}

void ZakoAI_Type42_4C_DrawGlow_801404A4(Zako *z, s32 flag) {
    u16 pos[3];
    SubA *p;

    p = (SubA *)z->attach0;
    pos[0] = z->posX;
    pos[1] = p->y + 0xF0;
    pos[2] = z->posZ;
    Effect_DrawGlow_8006AC50((SVECTOR *)pos, 2, flag != 0);
}

s32 ZakoAI_Type42_4C_ReloadTime_801404EC(Zako *self) {
    s32 dist;
    s32 ret;

    dist = Vec_Length_80046638(D_800EC2A0_player.posX - self->posX, 0, D_800EC2A0_player.posZ - self->posZ);
    if (dist >= 0x400) {
        ret = (dist * 50) / 3584;
    } else {
        ret = 30;
    }

    return ret;
}

void ZakoAI_Type42_4C_AddBodyHitSphere_80140578(Zako *z) {
    u8 cooldown;

    if (z->size != 0) {
        if (z->state != ZAKO_T42_4C_STATE_WRECKED) {
            cooldown = z->unkDE;
            if (cooldown != 0) {
                z->unkDE = cooldown - 1;
                return;
            }

            if (Zako_PopHitResult_8005830C(z, 1) == CONTACT_ATTACK_LANDED) {
                z->unkDE = 0xA;
                return;
            }

            z->hit[1] = Zako_AddHitSphereNear_80058240(z, 0x96,
                (z->posX + ((z->dir.vx * 0x7D) >> 0xB)),
                (z->posY - 0xC8),
                (z->posZ + ((z->dir.vz * 0x7D) >> 0xB)),
                0, COLLSHAPE_KNOCK_SLIDE);
        }
    }
}

void ZakoAI_Type42_4C_DeathBursts_80140670(Zako *self) {
    Vec3s pos;
    s32 base;
    s32 angle;

    if ((D_800EC410_game.frame == ((D_800EC410_game.frame / 5) * 5)) || (D_800EC410_game.frame == ((D_800EC410_game.frame / 17) * 17))) {
        base = self->heading + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) << 12) / 510);
        angle = (base + 0xC00) % 0x1000;
        pos.x = self->posX + ((rcos(angle) << 8) >> 12);
        pos.y = self->posY - (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 9) + 0xFA);
        pos.z = self->posZ + ((rsin(angle) << 8) >> 12);
        Effect_Spawn_80069918(EFFECT_EXPLOSION, &pos);
        Obj_PlaySE_80055424(self, 0x4D);
        Obj_PlaySE_80055424(self, 0x6C);
    }
}

// Shared by types 0x42 and 0x4C (from the code).
void ZakoAI_Type42_4C_Update_801407DC(Zako *a) {
    Vec3s v;

    if (((a->flags.w >> 3) & 1) == 0) {
        // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
        a->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
        a->life = 5;
        a->flags.bits.hittable = 0;
        a->flags.bits.b24 = 1;
        a->flags.bits.b15 = 0;
        a->flags.bits.b0 = 0;
        a->radius = 0xFA;
        a->flags.bits.b0 = 0;
        a->height = 0x1EA;
        a->attack = 0;
        a->size = 0;
        a->flags.bits.hasAttach = 1;
        a->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(a, 7, 0xD9));
        Zako_DisableCollision_80051E54(a);
        a->unkDE = 0;

        if (a->pathLen != 0) {
            Zako_FacePathPoint_8005868C(a, 1);
        }

        a->anim = 2;
        a->posY = a->homeY;
        a->homeY -= 0x68;
        a->animFrame = a->animTable[2].start;
        ZakoAI_Type42_4C_LoadParts_8013FD8C(a);
        a->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(a, a->radius);

    if (ZakoAI_Type42_4C_TakeHit_80140298(a) == 0) {
        ZakoAI_Type42_4C_HandleSignal_8014020C(a);
        a->monkeySignal = 0;

        switch (a->state) {
        case ZAKO_T42_4C_STATE_HIT:
            if (a->animFrame >= a->animTable[a->anim].end) {
                a->state = ZAKO_T42_4C_STATE_AIM;
                a->anim = 0;
                a->animFrame = a->animTable[0].start;
                Obj_Countdown_800558AC(a, 0);
            }
            break;
        case ZAKO_T42_4C_STATE_BLOWN_UP:
            a->status = 2;
            a->velY += 7;
            a->posY += a->velY;
            a->rotX += 5;
            a->rotZ += 5;
            ZakoAI_Type42_4C_DeathBursts_80140670(a);
            Zako_ClampAnimFrame_800570F4(a, a->animTable[a->anim].end);

            if (a->homeY + 100 < a->posY) {
                a->posY = a->homeY + 100;
                a->state = ZAKO_T42_4C_STATE_WRECKED;
                Obj_PlaySE_80055424(a, 0x4D);
                Effect_Explosion_8006B450(a->posX, a->posY, a->posZ);
            }
            break;
        case ZAKO_T42_4C_STATE_WRECKED:
            a->status = 2;
            Zako_ClampAnimFrame_800570F4(a, a->animTable[a->anim].end);

            if (D_800EC410_game.frame % 20 < 5) {
                v.x = a->posX + ((((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1)) >> 8) - 0x80) * 2;
                v.y = a->posY - (((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1)) >> 8) - 0x12C;
                v.z = a->posZ + ((((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1)) >> 8) - 0x80) * 2;
                Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &v);
                Effect_SpawnZigzag_80070BD0(&a->posX, 1, 0, 0x100);

                if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0xF) == 0) {
                    Obj_PlaySE_80055424(a, 0x5B);
                }
            }
            break;
        case ZAKO_T42_4C_STATE_RISE_OR_HIDE:
            if (!(a->flags.w & 1)) {
                a->size = 0;
                a->posY = a->homeY + 0x68;
                Zako_DisableCollision_80051E54(a);
                a->unkDE = 0;
                ZakoAI_Type42_4C_LoadParts_8013FD8C(a);

                if (a->loopSE != -1) {
                    Sound_FreeLoopSlot_800881F8(a->loopSE);
                }

                a->loopSE = -1;
            } else if (ZakoAI_Type42_4C_Emerge_8013FEE8(a) != 0) {
                a->state = ZAKO_T42_4C_STATE_AIM;
                a->anim = 0;
                a->animFrame = a->animTable[0].start;
                Obj_Countdown_800558AC(a, 0xF);
            }
            break;
        case ZAKO_T42_4C_STATE_AIM:
            Obj_TurnToward_8005687C(a, D_800EC2A0_player.posX - a->posX, D_800EC2A0_player.posZ - a->posZ, 0, a->turnSpeed);
            ZakoAI_Type42_4C_DrawGlow_801404A4(a, 0);

            if (Obj_Countdown_800558AC(a, -1) == 0) {
                if (Zako_SeesPlayer_800567D8(a, 0x5A, 0xB50, 0x1200) != 0) {
                    a->state = ZAKO_T42_4C_STATE_FIRE;
                    a->anim = 3;
                    a->animFrame = a->animTable[3].start;
                }
            }
            break;
        case ZAKO_T42_4C_STATE_FIRE:
            Obj_TurnToward_8005687C(a, D_800EC2A0_player.posX - a->posX, D_800EC2A0_player.posZ - a->posZ, 0, a->turnSpeed);

            if (a->animFrame == a->animTable[a->anim].start + 15) {
                ZakoAI_Type42_4C_FireShot_8013F630(a, 0, 0xC8, 0x1C2, 0);
            }

            ZakoAI_Type42_4C_DrawGlow_801404A4(a, 1);

            if (a->animFrame >= a->animTable[a->anim].end) {
                a->state = ZAKO_T42_4C_STATE_AIM;
                a->anim = 0;
                a->animFrame = a->animTable[0].start;
                Obj_Countdown_800558AC(a, ZakoAI_Type42_4C_ReloadTime_801404EC(a));
            }
            break;
        }

        ZakoAI_Type42_4C_AddBodyHitSphere_80140578(a);
    }

    ZakoAI_Type42_4C_DrawPart_8013F550(0);
    ZakoAI_Type42_4C_DrawPart_8013F550(1);
    ZakoAI_Type42_4C_DrawAnimPart_801400A4(a);
}

// ---- Zako type 0x48 -------------------------------------------------------

void ZakoAI_Type48_CheckHit_80140DAC(Zako *z) {
    CollisionShape *shape;

    if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        shape = (CollisionShape *)Collision_GetShape_800721D0(((u16) z->contact) & CONTACT_NODE_MASK);
        if ((shape->attack & 0xFF00) == 0x800) {
            z->prevAnim = z->anim;
            z->anim = z->hitAnim;
            z->animFrame = z->animTable[z->anim].start;
            Zako_TakeHit_80052600(z);
            Zako_PlayHitEffect_80052884(z);
            return;
        }

        Obj_PlaySE_80055424(z, 0x67);
        Zako_SpawnDeflectSparks_8005746C(z, (*(u16 *)&shape->x - z->posX), (z->posY - *(u16 *)&shape->y), (*(u16 *)&shape->z - z->posZ));
    }
}

// ZAKO type 0x48 (D_800AF430_zakoHandlers direct): follows its path with 30 life; only hits whose shape has unk24 & 0xFF00 == 0x800 hurt it, others play SE 0x67 and spawn deflect sparks.
void ZakoAI_Type48_Update_80140E94(Zako *z) {
    if (!((z->flags.w >> 3) & 1)) {
        z->turnSpeed = 0x5B;
        z->shadowSize = 0xDC;
        z->radius = 0xDC;
        z->height = 0x1AE;
        z->size = 0xD;
        z->life = 0x1E;
        z->hitAnim = 1;
        z->drops = 1;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 1;
        z->weight = 0xA;
        z->attack = 0;
        z->anim = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->state == ZAKO_T48_STATE_PATROL) {
        Zako_FollowPath_800585F0(z, Zako_AnimPhaseWave_80056030(z, 0x12, 2, 0), 0, 0);

        if (z->turnLeft == 0) {
            Obj_ApplyVelocity_80055510(z);
        }
    }

    ZakoAI_Type48_CheckHit_80140DAC(z);
}

// ---- Zako type 0x06 -------------------------------------------------------

s32 ZakoAI_Type06_PlayerInRange_80140FA0(Zako *z) {
    return Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->searchRadius) == 0;
}

s32 ZakoAI_Type06_CheckAlert_80140FD4(Zako *z) {
    if (ZakoAI_Type06_PlayerInRange_80140FA0(z) != 0) {
        z->state = ZAKO_T06_STATE_ALERT;
        z->unk8F = 0;
        Obj_Countdown_800558AC(z, 0x1E);
        Obj_PlaySE_80055424(z, SE_ZAKO_TYPE06_ALERT);
    } else {
        return 0;
    }

    return 1;
}

void ZakoAI_Type06_SetFlashModel_8014102C(Zako *z, s32 flash) {
    if (flash != 0) {
        Zako_SetTypeModel_80052058(z, 0xC);
    } else {
        Zako_SetTypeModel_80052058(z, 6);
    }
}

void ZakoAI_Type06_ShootAtPlayer_8014105C(Zako *z, s32 yOfs, s32 fwd) {
    SVECTOR pos;
    SVECTOR dir;
    SVECTOR *p;
    s32 speed;
    s32 dx;
    s32 dz;

    speed = 0x20;

    if (D_800E78AC_zakoValue2 != 0) {
        speed = D_800E78AC_zakoValue2;
    }

    dir.vx = D_800EC2A0_player.posX - *(u16 *)&z->posX;
    p = &dir;
    dir.vy = yOfs + (D_800EC2A0_player.posY - (*(u16 *)&z->posY + 0x80));
    dir.vz = D_800EC2A0_player.posZ - *(u16 *)&z->posZ;
    VectorNormalSS(p, p);
    dir.vx = dir.vx / speed;
    dir.vy = dir.vy / speed;
    dir.vz = dir.vz / speed;
    dx = z->dir.vx * (s16)fwd;
    dz = z->dir.vz * (s16)fwd;
    pos.vx = *(u16 *)&z->posX + (dx >> 12);
    pos.vy = *(u16 *)&z->posY - yOfs;
    pos.vz = *(u16 *)&z->posZ + (dz >> 12);
    EnemyShot_Spawn_80059324(&pos, z, 2, PTOI(s32, p));
}

void ZakoAI_Type06_Fire_80141214(Zako *z) {
    ZakoAI_Type06_ShootAtPlayer_8014105C(z, 0, 0);
    Obj_PlaySE_80055424(z, 0xA0);
}

void ZakoAI_Type06_CheckHit_8014124C(Zako *actor) {
    if ((actor->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        ((void (*)(void))Zako_TakeHit_80052600)();
        Zako_PlayHitEffect_80052884(actor);
    }
}

void ZakoAI_Type06_ResetModel_80141290(Zako *z) {
    Zako_SetTypeModel_80052058(z, 6);
    z->unk8F = 0;
}

s32 ZakoAI_Type06_CheckPlayerLeft_801412BC(Zako *z) {
    if (ZakoAI_Type06_PlayerInRange_80140FA0(z) == 0) {
        ZakoAI_Type06_ResetModel_80141290(z);
        z->state = ZAKO_T06_STATE_PATROL;
        return 1;
    }

    return 0;
}

// ZAKO type 6 (level 22 only): follows its path; at each path point it stops, turns toward Spike, sweeps its heading back and forth and turns to the next point (states 2/4/5/6). Only while stopped, if Spike is within searchRadius of its home (SE 0x9E), it turns to him, flashes between models 6 and 0xC for 30 frames and fires one EnemyShot_Spawn kind-2 shot (SE 0xA0).
void ZakoAI_Type06_Update_801412FC(Zako *self) {
    SVECTOR *p;
    s16 d;

    if (((self->flags.w >> 3) & 1) == 0) {
        self->shadowSize = 0x64;
        self->turnSpeed = 0x5B;
        self->radius = 0x96;
        self->size = 0xA;
        self->weight = 0xA;
        self->attack = 0x201;
        self->collFlags = -0x7DFD;
        self->drops = 3;
        self->loopSE = -1;
        self->height = 0;
        self->unkA8 = 0;
        self->pathIdx = 0;
        self->flags.w &= ~ZAKO_FLAG_HITTABLE;
        self->flags.w &= ~ZAKO_FLAG_HIT_KIND_MASK;
        self->flags.w |= ZAKO_FLAG_DEFEAT_EXPLOSION;
        Zako_WarpToPathPoint_80058658(PTOI(int, self), 0);
        self->anim = 0;
        self->posY = self->homeY - 0x1A4;
        self->animFrame = self->animTable[0].start;
        self->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(self, self->radius);

    switch (self->state) {
    case ZAKO_T06_STATE_PATROL:
        if (self->countdown != 0) {
            self->countdown--;
        }

        if (Zako_FollowPath_800585F0(self, 0x28, 1, 0) != 0 && self->countdown == 0) {
            self->state = ZAKO_T06_STATE_STOP;
            Obj_Countdown_800558AC(self, 0x28);
            self->turnLeft = 0;
        } else if (self->turnLeft == 0) {
            Obj_ApplyVelocity_80055510(self);
        }
        break;
    case ZAKO_T06_STATE_STOP:
        if (ZakoAI_Type06_CheckAlert_80140FD4(self) == 0 && Obj_Countdown_800558AC(self, -1) == 0) {
            self->state = ZAKO_T06_STATE_TURN;
            Obj_TurnToward_8005687C(self, D_800EC2A0_player.posX - self->posX, D_800EC2A0_player.posZ - self->posZ, 0, self->turnSpeed);
        }
        break;
    case ZAKO_T06_STATE_TURN:
        if (self->turnLeft == 0) {
            self->state = ZAKO_T06_STATE_SWEEP;
            self->orbitAngle = 0;
            self->turnStep = self->heading;
        }

        ZakoAI_Type06_CheckAlert_80140FD4(self);
        break;
    case ZAKO_T06_STATE_SWEEP:
        self->orbitAngle += 0x5B;
        if (self->orbitAngle > 0x1000) {
            self->orbitAngle = self->orbitAngle % 0x1000;
            self->state = ZAKO_T06_STATE_TURN_ON;
            p = &((SVECTOR *)self->path)[self->pathIdx];
            Obj_TurnToward_8005687C(self, (u16)p->vx - self->posX, (u16)p->vz - self->posZ, 0, self->turnSpeed);
        } else {
            d = (((rsin(self->orbitAngle) << 10) >> 12) + 0x1000) % 0x1000;
            self->heading = (self->turnStep + d + 0x1000) % 0x1000;
            self->dir.vx = rcos(self->heading);
            self->dir.vz = rsin(self->heading);
            ZakoAI_Type06_CheckAlert_80140FD4(self);
        }
        break;
    case ZAKO_T06_STATE_TURN_ON:
        if (self->turnLeft == 0) {
            self->state = ZAKO_T06_STATE_PATROL;
        }

        ZakoAI_Type06_CheckAlert_80140FD4(self);
        break;
    case ZAKO_T06_STATE_ALERT:
        self->unk8F ^= 1;
        ZakoAI_Type06_SetFlashModel_8014102C(self, self->unk8F);
        Obj_TurnToward_8005687C(self, D_800EC2A0_player.posX - self->posX, D_800EC2A0_player.posZ - self->posZ, 0, 0xB6);

        if (ZakoAI_Type06_CheckPlayerLeft_801412BC(self) == 0 && Obj_Countdown_800558AC(self, -1) == 0) {
            self->state = ZAKO_T06_STATE_SHOT_FIRED;
            ZakoAI_Type06_Fire_80141214(self);
            ZakoAI_Type06_ResetModel_80141290(self);
        }
        break;
    case ZAKO_T06_STATE_SHOT_FIRED:
        if ((self->contact >> 28) == CONTACT_ATTACK_LANDED) {
            self->state = ZAKO_T06_STATE_PATROL;
            Obj_Countdown_800558AC(self, 0x2D);
        } else if (Zako_FollowPath_800585F0(self, 0x28, 1, 0) != 0) {
            self->state = ZAKO_T06_STATE_STOP;
            Obj_Countdown_800558AC(self, 0x28);
            self->turnLeft = 0;
        } else {
            Obj_ApplyVelocity_80055510(self);
        }
        break;
    }

    ZakoAI_Type06_CheckHit_8014124C(self);
}

// ---- Zako types 0x12, 0x17 ------------------------------------------------

// The Room40 helpers are other code than Icicle Cave's helpers of the same role (from the code), so they take the
// room, as ZAKO_T12_17_ROOM40_STATE_* do; room 0x40 holds this overlay's only 0x17s.
void ZakoAI_Type12_17_Room40Spark_8014173C(Zako *e, s32 mode) {
    u32 temp;

    switch (mode) {
    case 0:
        Zako_SetTypeModel_80052058(e, 0xA8);
        break;
    case 1:
        Zako_SetTypeModel_80052058(e, 0x17);
        break;
    case 2:
        Zako_SetTypeModel_80052058(e, 0xA9);
        break;
    }

    Effect_SpawnZigzag_80070BD0(&e->posX, 1, 0, 0xC8);

    if (Player_WithinXZ_80057114(e->posX, e->posZ, 0x600) != 0) {
        if (D_800EC410_game.frame % 5 != 0) {
            temp = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = temp;

            if (((temp >> 8) & 3) != 0) {
                return;
            }
        }

        Obj_PlaySE_80055424(e, 0x5B);
    }
}

s32 ZakoAI_Type12_17_Room40ShouldChase_80141840(Zako *z, s32 bySight) {
    u32 ret;
    u32 pastGate;
    u8 pastGateByte;

    pastGate = (D_800EC2C8_playerPosY < D_80144850_type12HeightGate) ^ 1;
    pastGateByte = pastGate;

    if (bySight != 0) {
        ret = 0;

        if (Zako_SeesPlayerFromHome_80056694(z, 0x5A, 0xB50) != 0) {
            ret = ret < pastGate;
        }

        return ret;
    }

    ret = 0;

    if (Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->areaRadius) == 0) {
        ret = ret < pastGateByte;
    }

    return ret;
}

s32 ZakoAI_Type12_17_Room40PlayerInBox_801418D8(Zako *z, s32 range) {
    s32 ret = 0;

    if (((D_800EC2C4_playerPosX - z->posX) >= 0 ? (D_800EC2C4_playerPosX - z->posX) < range : (z->posX - D_800EC2C4_playerPosX) < range) &&
        ((D_800EC2C8_playerPosY - z->posY) >= 0 ? (D_800EC2C8_playerPosY - z->posY) < range : (z->posY - D_800EC2C8_playerPosY) < range) &&
        ((D_800EC2CC_playerPosZ - z->posZ) >= 0 ? (D_800EC2CC_playerPosZ - z->posZ) < range : (z->posZ - D_800EC2CC_playerPosZ) < range)) {
        ret = 1;
    }

    return ret;
}

void ZakoAI_Type12_17_Room40Rest_80141998(Zako *actor) {
    u16 random;
    actor->state = ZAKO_T12_17_ROOM40_STATE_IDLE;
    actor->anim = 0;
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    random = D_800AE9D0_rand1;
    actor->animFrame = actor->animTable[0].start;
    Obj_Countdown_800558AC(actor, (random >> 9) + 0x40);
}

void ZakoAI_Type12_17_Room40StartChase_801419F0(Zako *z) {
    z->state = ZAKO_T12_17_ROOM40_STATE_CHASE;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->unkA8 = 0;
    z->flags.w |= 0x10000;
}

int ZakoAI_Type12_17_Sign_80141A20(int value)
{
    if (value == 0) {
        return 0;
    }

    if (value > 0) {
        return 1;
    }

    return -1;
}

void ZakoAI_Type12_17_EaseTilt_80141A40(s16 *p, s32 a) {
    if (*p > 0) {
        *p -= 5;
        if (*p > a) {
            *p = a;
        }
    } else if (*p < 0) {
        *p += 5;
        if (*p < -a) {
            *p = -a;
        }
    }
}

// scaleX (0xC2) is reused here to hold last frame's unkA8, not a scale.
void ZakoAI_Type12_17_Room40Tilt_80141A98(Zako *z) {
    z->rotX += ZakoAI_Type12_17_Sign_80141A20(z->unkA8 - z->scaleX) * 20;
    ZakoAI_Type12_17_EaseTilt_80141A40(&z->rotX, 0x17C);
    z->scaleX = z->unkA8;
}

// Called through a cast where the bytes need it: calls that pass s32 where it takes s16.
void ZakoAI_Type12_17_Room40MoveTo_80141AF8(Zako *self, s16 x, s16 y, s16 z) {
    if (self->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(self, 0x1E, 0x14, 0);
    }

    Zako_MoveToPoint_80055738(self, x, y, z, ((u16)self->unkA8 << 0x10) >> 0x13);
    Zako_TurnToPlayer_8005698C(self);

    if (Zako_IsOutsideArea_80055390(self, 0) == 0) {
        Obj_ApplyVelocity_80055510(self);
    }
}

void ZakoAI_Type12_17_TurnStep_80141BB0(Zako *z) {
    s16 h;

    h = (z->heading + z->turnSpeed) % 0x1000;
    z->heading = h;
    z->dir.vx = rcos(h);
    z->dir.vz = rsin(z->heading);
    z->turnLeft = 0;
}

void ZakoAI_Type12_17_Room40ReturnHome_80141C1C(Zako *z) {
    if (Zako_MoveToPoint_80055738(z, z->homeX, z->homeY, z->homeZ, 0xA) == 0) {
        Obj_ApplyVelocity_80055510(z);
        return;
    }

    ZakoAI_Type12_17_TurnStep_80141BB0(z);
}

void ZakoAI_Type12_17_Room40AddHitSphere_80141C74(Zako *z) {
    if (!(z->flags.w & 1)) {
        if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
            z->flags.w |= 1;
            return;
        }

        z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xC8, z->posX, z->posY, z->posZ, 0x401, 0x202);
    }
}

// Shared by types 0x12 and 0x17 (from the code).
void ZakoAI_Type12_17_Update_80141CFC(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        z->turnSpeed = 0x5B;
        D_80144850_type12HeightGate = -0x365;
        z->shadowSize = 0;
        z->scaleX = 0;
        z->unkA8 = 0;
        z->anim = 0;
        z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_EULER;
        z->animFrame = z->animTable[0].start;
        z->animFrame = (z->animTable[z->anim].end * (RND() >> 8)) / 255;
        Zako_SetTypeModel_80052058(z, 0xA9);
        Obj_Countdown_800558AC(z, (RND() >> 9) + 0x40);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    switch (z->state) {
    case ZAKO_T12_17_ROOM40_STATE_IDLE:
        if (ZakoAI_Type12_17_Room40ShouldChase_80141840(z, 1) != 0) {
            ZakoAI_Type12_17_Room40StartChase_801419F0(z);
        } else {
            ZakoAI_Type12_17_Room40ReturnHome_80141C1C(z);
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T12_17_ROOM40_STATE_SPARK;
            z->anim = 1;
            z->animFrame = z->animTable[1].start;
            Obj_Countdown_800558AC(z, 0xF);
        }
        break;
    case ZAKO_T12_17_ROOM40_STATE_SPARK:
        if (ZakoAI_Type12_17_Room40ShouldChase_80141840(z, 1) != 0) {
            ZakoAI_Type12_17_Room40StartChase_801419F0(z);
            ZakoAI_Type12_17_Room40Spark_8014173C(z, 2);
        } else {
            ZakoAI_Type12_17_Room40Spark_8014173C(z, D_800EC410_game.frame & 1);
            ZakoAI_Type12_17_Room40ReturnHome_80141C1C(z);
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type12_17_Room40Rest_80141998(z);
            ZakoAI_Type12_17_Room40Spark_8014173C(z, 2);
        }
        break;
    case ZAKO_T12_17_ROOM40_STATE_CHASE:
        if (ZakoAI_Type12_17_Room40ShouldChase_80141840(z, 0) == 0) {
            z->state = ZAKO_T12_17_ROOM40_STATE_REST;
            Obj_Countdown_800558AC(z, 0xA);
        } else {
            ((void (*)(Zako *, s32, s32, s32))ZakoAI_Type12_17_Room40MoveTo_80141AF8)(z, D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);

            if (ZakoAI_Type12_17_Room40PlayerInBox_801418D8(z, 0x96) != 0) {
                z->state = ZAKO_T12_17_ROOM40_STATE_ZAP;
                z->anim = 1;
                z->animFrame = z->animTable[1].start;
                z->flags.w &= ~1;
                Obj_Countdown_800558AC(z, 0x1E);
                z->unkA8 = 0;
            }
        }
        break;
    case ZAKO_T12_17_ROOM40_STATE_ZAP:
        ZakoAI_Type12_17_Room40Spark_8014173C(z, D_800EC410_game.frame & 1);
        ZakoAI_Type12_17_Room40AddHitSphere_80141C74(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T12_17_ROOM40_STATE_REST;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            ZakoAI_Type12_17_Room40Spark_8014173C(z, 2);
            Obj_Countdown_800558AC(z, 0x3C);
        }
        break;
    case ZAKO_T12_17_ROOM40_STATE_REST:
        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type12_17_Room40Rest_80141998(z);
        }
        break;
    }

    ZakoAI_Type12_17_Room40Tilt_80141A98(z);
}

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_ShellShardsInit_80142058(void) {
    s32 i;

    for (i = 0x3F; i >= 0; i--) {
        D_80144858_shellShards[i].life = 0;
    }

    return 0;
}

// ---- TV Tower -------------------------------------------------------------

void TVTower_AddShards_80142080(u16 *pos, s32 count) {
    Particle *p;
    s32 i;
    u16 x;
    u16 y;
    u16 z;

    x = pos[0];
    y = pos[1];
    z = pos[2];

    for (i = 0x3F; i >= 0; i--) {
        p = &D_80144858_shellShards[i];
        if (p->life == 0) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->life = ((D_800AE9D0_rand1 >> 8) & 0x1F) + 0x28;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->x = x + ((D_800AE9D0_rand1 >> 8) - 0x80);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->y = y - ((D_800AE9D0_rand1 >> 8) - 0x80);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->z = z + ((D_800AE9D0_rand1 >> 8) - 0x80);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->vx = (((D_800AE9D0_rand1 >> 8) - 0x80)) / 4;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->vy = -((D_800AE9D0_rand1 >> 8) & 0x3F) - 8;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->vz = (((D_800AE9D0_rand1 >> 8) - 0x80)) / 4;

            if (--count == 0) {
                break;
            }
        }
    }
}

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_ShellShardsUpdate_80142200(void) {
    #ifdef APE_NATIVE
    DebrisScratch *sp = (DebrisScratch *)(uintptr_t)psx_scratchpad;
    #else
    DebrisScratch *sp = (DebrisScratch *)0x1F800000;
    #endif
    Particle *p;
    DebrisPacket prim;
    u32 *ot;
    s32 i;
    s32 v;

    sp->base = D_800E7980_viewMatrix;
    v = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0xF) + 8;
    sp->tri[0].v[0].vx = -v;
    sp->tri[0].v[0].vy = -v;
    sp->tri[0].v[0].vz = 0;
    sp->tri[0].v[1].vx = v;
    sp->tri[0].v[1].vy = -v;
    sp->tri[0].v[1].vz = 0;
    sp->tri[0].v[2].vx = 0;
    sp->tri[0].v[2].vy = v;
    sp->tri[0].v[2].vz = 0;
    sp->tri[1].v[0].vx = -v * 2;
    sp->tri[1].v[0].vy = -v * 2;
    sp->tri[1].v[0].vz = 0;
    sp->tri[1].v[1].vx = v * 2;
    sp->tri[1].v[1].vy = -v * 2;
    sp->tri[1].v[1].vz = 0;
    sp->tri[1].v[2].vx = 0;
    sp->tri[1].v[2].vy = v * 2;
    sp->tri[1].v[2].vz = 0;
    sp->tri[2].v[0].vx = -v / 3;
    sp->tri[2].v[0].vy = -v * 2;
    sp->tri[2].v[0].vz = 0;
    sp->tri[2].v[1].vx = v / 3;
    sp->tri[2].v[1].vy = -v * 2;
    sp->tri[2].v[1].vz = 0;
    sp->tri[2].v[2].vx = 0;
    sp->tri[2].v[2].vy = v * 3;
    sp->tri[2].v[2].vz = 0;
    sp->tri[3].v[0].vx = -v / 2;
    sp->tri[3].v[0].vy = -v / 2;
    sp->tri[3].v[0].vz = 0;
    sp->tri[3].v[1].vx = v / 2;
    sp->tri[3].v[1].vy = -v / 2;
    sp->tri[3].v[1].vz = 0;
    sp->tri[3].v[2].vx = 0;
    sp->tri[3].v[2].vy = v / 2;
    sp->tri[3].v[2].vz = 0;
    prim.polyG3 = (PolyG3Words *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 63; i >= 0; i--) {
        p = &D_80144858_shellShards[i];
        if (p->life != 0) {
            p->life--;
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            p->vy += 3;
            sp->rot.vx = (p->life << 7) & 0xFFF;
            sp->rot.vy = (p->life << 7) & 0xFFF;
            sp->rot.vz = (p->life << 7) & 0xFFF;
            RotMatrixZYX(&sp->rot, &sp->m);
            sp->m.t[0] = p->x;
            sp->m.t[1] = p->y;
            sp->m.t[2] = p->z;
            CompMatrix(&sp->base, &sp->m, &sp->m);
            SetRotMatrix(&sp->m);
            SetTransMatrix(&sp->m);
            gte_ldv3c(&sp->tri[i & 3]);
            gte_rtpt();
            gte_stsxy3c(sp->sxy);
            gte_stszotz(&sp->otz);

            if ((u32)(sp->otz - 1) < 0xFFF) {
                setlen(prim.polyG3, 6);
                prim.polyG3->c0 = 0x32648080;
                prim.polyG3->c1 = 0x405050;
                prim.polyG3->c2 = 0x182020;
                prim.polyG3->xy0 = sp->sxy[0];
                prim.polyG3->xy1 = sp->sxy[1];
                prim.polyG3->xy2 = sp->sxy[2];
                addPrim(&ot[sp->otz], prim.polyG3);
                prim.polyG3++;
                setDrawTPage(prim.tpage, 0, 1, getTPage(0, 1, 0, 0));
                addPrim(&ot[sp->otz], prim.polyG3);
                prim.polyG3 = (PolyG3Words *)(prim.tpage + 1);
            }
        }
    }

    D_800EC414_gamePrim = (u8 *)prim.polyG3;
    return 0;
}

// ---- TV Tower -------------------------------------------------------------

void TVTower_TankShellImpact_8014263C(s32 pos, s32 dir) {
    TVTower_AddShards_80142080((u16 *)pos, 0x20);
    Effect_SpawnRings_800702E4((SVECTOR *)pos, &D_800B1D5C_ringTemplate2[0], 1, 0, (SVECTOR *)dir);
    Effect_SpawnRings_800702E4((SVECTOR *)pos, &D_800B1D5C_ringTemplate2[8], 1, 0, (SVECTOR *)dir);
}

// ---- Mechanisms -----------------------------------------------------------

// Called by Mechanism_SpinEaseUpdate every frame until signalled: spawns effect 0xC8 three times at x -0x1000 with random y/z; the y band depends on whether Spike is above y -0x794.
void Mechanism_SpinEaseEffects_801426B0(void) {
    SVECTOR v;
    s32 i;

    if (D_800EC2C8_playerPosY < -0x794) {
        for (i = 0; i < 3; i++) {
            v.vx = -0x1000;
            v.vy = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) * 6 - 0xD5B;
            v.vz = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) * 6 + 0x12C;
            Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&v, D_80144608_effectScripts, 0);
        }
    } else {
        for (i = 0; i < 3; i++) {
            v.vx = -0x1000;
            v.vy = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) * 6 - 0x17F;
            v.vz = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) * 6 + 0x12C;
            Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&v, D_80144608_effectScripts, 0);
        }
    }
}

// ---- TV Tower -------------------------------------------------------------

void TVTower_TankReset_8014283C(void) {
    Vehicle *p = D_800B4E84_vehicle;

    p->posX = (p->roomObj->x = p->savedX);
    p->posY = (p->roomObj->y = p->savedY);
    p->posZ = (p->roomObj->z = p->savedZ);
    p->roomObj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
    p->dir = p->savedDir;
    p->yAxis.vy = 0x1000;
    p->yAxis.vx = 0;
    p->yAxis.vz = 0;
    p->hp = 6;
}

// Kind-1 vehicle (tank) ridden callback, room 0x42; same code as Specter's Factory's tank.
void TVTower_TankRidden_801428E4(void) {
    SVECTOR v;
    SVECTOR w;
    MATRIX m;
    SVECTOR r;
    SVECTOR d;
    s32 flag[2];
    Vehicle *tank;
    s32 ang;
    s32 pressed;

    tank = D_800B4E84_vehicle;
    D_800EC2A0_player.groundY = (s16)Ground_HeightAt_800433D0(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ, (struct GroundSlope *)&D_800EC2A0_player.slopeX);
    D_800EC2A0_player.prevVelX = (D_800EC2A0_player.moveX << 12) + D_800EC2A0_player.accelX;
    D_800EC2A0_player.prevVelZ = (D_800EC2A0_player.moveZ << 12) + D_800EC2A0_player.accelZ;
    D_800EC2A0_player.prevArea = D_800EC2A0_player.area;
    D_800EC2A0_player.area = Room_AreaAt_80079858(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);
    D_800EC2A0_player.velZ = 0;
    D_800EC2A0_player.velX = 0;
    D_800EC2A0_player.stateFlags = PLAYER_SIGHT_WALK;
    D_800EC2A0_player.accelY += 0x7000;
    D_800EC2A0_player.velY = D_800EC2A0_player.prevVelY = (D_800EC2A0_player.moveY << 12) + D_800EC2A0_player.accelY;
    D_800EC2A0_player.accelZ = 0;
    D_800EC2A0_player.accelY = 0;
    D_800EC2A0_player.accelX = 0;

    if (D_800E6990_cameraCtl.slingshotAim != 1 && D_800EC2A0_player.groundY <= D_800EC2A0_player.posY) {
        ang = (-D_800E53E0_pad.stick.b[3] + D_800E53E0_pad.stick.b[1]) / 4;
        m.m[0][0] = rcos(ang);
        m.m[0][1] = 0;
        m.m[0][2] = -rsin(ang);
        m.m[1][0] = 0;
        m.m[1][1] = 0x1000;
        m.m[1][2] = 0;
        m.m[2][0] = rsin(ang);
        m.m[2][1] = 0;
        m.m[2][2] = rcos(ang);

        if (D_800EC410_game.inputLock != INPUT_LOCKED) {
            ApplyMatrixSV(&m, &D_800EC2A0_player.dir, &D_800EC2A0_player.dir);
        }

        Matrix_FromDirXZ_80014824((u16 *)&D_800EC2A0_player.dir, (u16 *)&m);
        v.vy = 0;
        v.vx = 0;
        v.vz = -(D_800E53E0_pad.stick.b[3] + D_800E53E0_pad.stick.b[1]) / 2;
        ApplyMatrixSV(&m, &v, &v);

        if (D_800EC410_game.inputLock != INPUT_LOCKED) {
            D_800EC2A0_player.accelX += v.vx << 10;
            D_800EC2A0_player.accelZ += v.vz << 10;
        }
    }

    v.vy = 0x200;
    v.vx = -D_800EC2A0_player.slopeX;
    v.vz = -D_800EC2A0_player.slopeZ;
    VectorNormalSS(&v, &v);
    v.vx = Math_StepToward_800463C4(D_800EC2A0_player.yAxis.vx, v.vx, 0x40);
    v.vy = Math_StepToward_800463C4(D_800EC2A0_player.yAxis.vy, v.vy, 0x40);
    v.vz = Math_StepToward_800463C4(D_800EC2A0_player.yAxis.vz, v.vz, 0x40);
    D_800EC2A0_player.velX += D_800EC2A0_player.accelX;
    D_800EC2A0_player.velY += D_800EC2A0_player.accelY;
    D_800EC2A0_player.velZ += D_800EC2A0_player.accelZ;
    D_800EC2A0_player.moveX = D_800EC2A0_player.velX / 4096;
    D_800EC2A0_player.moveY = D_800EC2A0_player.velY / 4096;
    D_800EC2A0_player.moveZ = D_800EC2A0_player.velZ / 4096;
    D_800EC2A0_player.accelX = D_800EC2A0_player.velX - (D_800EC2A0_player.moveX << 12);
    D_800EC2A0_player.accelY = D_800EC2A0_player.velY - (D_800EC2A0_player.moveY << 12);
    D_800EC2A0_player.accelZ = D_800EC2A0_player.velZ - (D_800EC2A0_player.moveZ << 12);
    D_800EC2A0_player.prevVelX = D_800EC2A0_player.moveX;
    D_800EC2A0_player.prevVelZ = D_800EC2A0_player.moveZ;
    D_800EC2A0_player.prevVelY = D_800EC2A0_player.moveY;
    VectorNormalSS(&v, &D_800EC2A0_player.yAxis);

    if (D_800E6990_cameraCtl.slingshotAim != 1) {
        Matrix_FromDirYAxis_80014AA4((s32 *)&D_800EC2A0_player.dir, (s32 *)&D_800EC2A0_player.yAxis, tank->boneMats, 0);
        tank->posX = D_800EC2A0_player.posX;
        tank->posY = D_800EC2A0_player.posY;
        tank->posZ = D_800EC2A0_player.posZ;
        D_800EC2A0_player.rootTrans[0] = tank->rootTrans[0] = D_800EC2A0_player.posX;
        D_800EC2A0_player.rootTrans[1] = tank->rootTrans[1] = D_800EC2A0_player.posY - 0x80;
        D_800EC2A0_player.rootTrans[2] = tank->rootTrans[2] = D_800EC2A0_player.posZ;
        D_800F4BF0_boneAngles[0].vx = 0;
        D_800F4BF0_boneAngles[0].vy = 0;
        D_800F4BF0_boneAngles[0].vz = 0;
        D_800F4BF0_boneAngles[1].vx = 0;
        D_800F4BF0_boneAngles[1].vy = 0;
        D_800F4BF0_boneAngles[1].vz = 0;
        Model_BuildBoneMats_80015524((SkinnedModel *)tank, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)tank);
        Model_Draw_80017CF4(&D_800EC410_game.ot[0x20], (&D_800E7DC0_projVerts), (BoundModel *)tank);
        Matrix_Identity_8004639C(&m);
        m.t[2] = 0x20;
        m.t[1] = -0xC8;
        CompMatrix(D_800E9D20_boneMats, &m, &m);
        Model_ProjectRigid_800161E0((struct GadgetModel *)tank->extra.subModel, &m, (s32 *)((&D_800E7DC0_projVerts)));
        Model_Draw_80017CF4(D_800EC410_game.ot, (&D_800E7DC0_projVerts), (BoundModel *)tank->extra.subModel);
    }

    if (tank->hp < 5 && D_800E6990_cameraCtl.slingshotAim != 1) {
        r.vx = tank->rootTrans[0] + ((RAND() >> 8) + 0xFF80); r.vy = tank->rootTrans[1] - (RAND() >> 9); r.vz = tank->rootTrans[2] + ((RAND() >> 8) + 0xFF80);
        Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &r);

        if (tank->hp < 3) {
            Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&r);
        }
    }

    if (D_800EC410_game.inputLock != INPUT_LOCKED) {
        if (D_800E6990_cameraCtl.slingshotAim != 1) {
            if ((D_800E5538_padHeld & PAD_R3) && tank->u.tank.cannonReload >= 0x1F) {
                SetRotMatrix(D_800F47F0_poseMats);
                SetTransMatrix(D_800F47F0_poseMats);
                RotTransSV(D_80144610_shellMuzzle, &v, flag);
                ApplyMatrixSV(D_800F47F0_poseMats, &D_80144620_shotDir, &w);
                PlayerShot_Fire_80085700(&v, &w, 5);
                tank->u.tank.cannonReload = 0;
            } else {
                tank->u.tank.cannonReload++;
            }

            if ((D_800E5538_padHeld & PAD_L3) && tank->u.tank.machineGunReload >= 6) {
                SetRotMatrix(D_800F47F0_poseMats);
                SetTransMatrix(D_800F47F0_poseMats);
                RotTransSV(D_80144618_gunMuzzle, &v, flag);
                ApplyMatrixSV(D_800F47F0_poseMats, &D_80144620_shotDir, &w);
                PlayerShot_Fire_80085700(&v, &w, 4);
                tank->u.tank.machineGunReload = 0;
            } else {
                tank->u.tank.machineGunReload++;
            }
        } else {
            d.vx = D_800EC410_game.cameraAt.vx - D_800EC410_game.cameraEye.vx;
            d.vy = D_800EC410_game.cameraAt.vy - D_800EC410_game.cameraEye.vy;
            d.vz = D_800EC410_game.cameraAt.vz - D_800EC410_game.cameraEye.vz;
            VectorNormalSS(&d, &d);

            if ((D_800E5538_padHeld & PAD_R3) && tank->u.tank.cannonReload >= 0x1F) {
                PlayerShot_Fire_80085700(&tank->rootTrans[0], &d, 5);
                tank->u.tank.cannonReload = 0;
            } else {
                tank->u.tank.cannonReload++;
            }

            if ((D_800E5538_padHeld & PAD_L3) && tank->u.tank.machineGunReload >= 6) {
                PlayerShot_Fire_80085700(&tank->rootTrans[0], &d, 4);
                tank->u.tank.machineGunReload = 0;
            } else {
                tank->u.tank.machineGunReload++;
            }
        }
    }

    if (D_800EC2A0_player.posY >= D_800EC2A0_player.groundY) {
        #ifdef APE_NATIVE
        u16 h = *(u16 *)((uintptr_t)psx_scratchpad + 0x3F8); u16 k;
        #else
        u16 h = *(u16 *)0x1F8003F8; u16 k;
        #endif
        k = h >> 1; h &= 1; k &= 7; if (h && k == 0) {
            tank->hp = 0;
        }
    }

    if ((D_800EC2A0_player.contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        { s32 n = Collision_GetShape_800721D0(*(u16 *)&D_800EC2A0_player.contact & 0xFFF)->unk24 & 0xF; tank->hp -= n; }
        Sound_PlaySE_800878D0(0x78);
    }

    if (tank->hp <= 0) {
        Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
    } else if (D_800E6990_cameraCtl.slingshotAim != 1 && D_800EC410_game.inputLock != INPUT_LOCKED) {
        pressed = D_800E53E0_pad.held & D_800E53E0_pad.changed;
        if (pressed & (PAD_R2 | PAD_R1)) {
            Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
            Camera_ClearFollowTimers_8004B85C();
        } else if (pressed & PAD_L2) {
            Camera_StartSlingshotAim_8004B4D8();
            Camera_EndRadarView_80048768();
        }
    } else {
        if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_L2) {
            Camera_EndSlingshotAim_8004B530();
        }
    }
}

void TVTower_TankIdle_801431B0(s32 mode) {
    s16 pos[3];
    Vehicle *e;
    s32 tgt;
    s32 cur;
    u32 hw;
    u32 tmp;

    e = D_800B4E84_vehicle;

    if (mode == 1) {
        TVTower_TankReset_8014283C();
        return;
    }

    D_800EC410_game.floorIgnoreObj = e->roomObjIdx;
    tgt = Ground_GetHeight_80043420(e->posX, e->posY, e->posZ);
    cur = e->posY;
    if (cur < tgt) {
        if ((tgt - cur) > 0x20) {
            e->posY = cur + 0x20;
        } else {
            e->posY = tgt;
        }

        e->roomObj->y = e->posY;
    } else {
        #ifdef APE_NATIVE
        hw = *(u16 *)((uintptr_t)psx_scratchpad + 0x3F8);
        #else
        hw = *(u16 *)0x1F8003F8;
        #endif
        tmp = hw >> 1;
        hw &= 1;
        if (hw != 0) {
            tmp &= 7;
            if (tmp == 0) {
                e->hp = 0;
            }
        }

        e->posY = tgt;
        e->roomObj->y = e->posY;
    }

    e->rootTrans[0] = e->posX;
    e->rootTrans[1] = e->posY - 0x80;
    e->rootTrans[2] = e->posZ;
    Matrix_FromDirYAxis_80014AA4((s32 *)&e->dir, (s32 *)&e->yAxis, e->boneMats, 0);
    D_800F4BF0_boneAngles[0].vx = 0;
    D_800F4BF0_boneAngles[0].vy = 0;
    D_800F4BF0_boneAngles[0].vz = 0;
    Model_BuildBoneMats_80015524((SkinnedModel *)e, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)e);
    Model_Draw_80017CF4(D_800EC418_gameOt, &D_800E7DC0_projVerts, (BoundModel *)e);

    if (e->hp <= 0) {
        Sound_PlaySE_800878D0(0x79);
        Effect_Explosion_8006B450(e->rootTrans[0], e->rootTrans[1], e->rootTrans[2]);
        TVTower_TankReset_8014283C();
        return;
    }

    if (e->hp < 5) {
        pos[0] = e->rootTrans[0] + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80);
        pos[1] = e->rootTrans[1] - ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 9);
        pos[2] = e->rootTrans[2] + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80);
        Effect_Spawn_80069918(EFFECT_SMOKE_DARK, pos);

        if (e->hp < 3) {
            Effect_SpawnPuff_8006D5A8((struct PuffBytes *)pos);
        }
    }
}

// Kind-2 vehicle (boat) ridden callback; same code as Icicle Cave's and Jungle River's boat.
void TVTower_BoatRidden_801433F0(void) {
    Vehicle *a;
    s32 v;
    s32 ang;
    s32 dx;
    s32 dz;
    s32 saved;
    MATRIX m;
    PadSampleBytes *pad;
    s32 t;

    a = D_800B4E84_vehicle;
    D_800EC2A0_player.groundY = (s16)Ground_HeightAt_800433D0(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ, (struct GroundSlope *)&D_800EC2A0_player.slopeX);
    pad = &D_800E5480_padStick;
    a->extra.oar.sticks = *pad;
    D_800EC2A0_player.prevArea = D_800EC2A0_player.area;
    D_800EC2A0_player.area = Room_AreaAt_80079858(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);
    D_800EC2A0_player.velZ = 0;
    D_800EC2A0_player.velX = 0;
    D_800EC2A0_player.stateFlags = PLAYER_SIGHT_RUN;

    if ((D_800EC2A0_player.area >> 12) == 1) {
        #ifdef APE_NATIVE
        D_800EC2A0_player.waterBoxY = ((HwBlk *)((uintptr_t)psx_scratchpad + 0x3D4))->y;
        #else
        D_800EC2A0_player.waterBoxY = ((HwBlk *)0x1F8003D4)->y;
        #endif
        #ifdef APE_NATIVE
        D_800EC2A0_player.waterY = ((HwBlk *)((uintptr_t)psx_scratchpad + 0x3D4))->y - ((HwBlk *)((uintptr_t)psx_scratchpad + 0x3D4))->sizeY;
        #else
        D_800EC2A0_player.waterY = ((HwBlk *)0x1F8003D4)->y - ((HwBlk *)0x1F8003D4)->sizeY;
        #endif
        if (D_800EC2A0_player.posY - D_800EC2A0_player.waterY > 0x20) {
            D_800EC2A0_player.accelY -= 0x3000;
        } else if (D_800EC2A0_player.moveY < 0) {
            D_800EC2A0_player.moveY = 0;
            D_800EC2A0_player.accelY = 0;
        }

        a->savedX = D_800EC2A0_player.posX;
        a->savedY = D_800EC2A0_player.posY;
        a->savedZ = D_800EC2A0_player.posZ;
    } else {
        if (D_800EC2A0_player.groundY <= D_800EC2A0_player.posY) {
            D_800EC2A0_player.posX = a->savedX;
            D_800EC2A0_player.posY = a->savedY;
            D_800EC2A0_player.posZ = a->savedZ;
            D_800EC2A0_player.moveX = -D_800EC2A0_player.prevVelX;
            D_800EC2A0_player.moveZ = -D_800EC2A0_player.prevVelZ;
            D_800EC2A0_player.moveY = 0;
        }

        D_800EC2A0_player.accelY += D_800EC0D4_gravt << 7;
    }

    D_800EC2A0_player.moveX = CLAMP(D_800EC2A0_player.moveX, -0x20, 0x20);
    D_800EC2A0_player.moveZ = CLAMP(D_800EC2A0_player.moveZ, -0x20, 0x20);
    D_800EC2A0_player.prevVelX = (D_800EC2A0_player.moveX << 12) + D_800EC2A0_player.accelX;
    D_800EC2A0_player.prevVelZ = (D_800EC2A0_player.moveZ << 12) + D_800EC2A0_player.accelZ;
    D_800EC2A0_player.velY = D_800EC2A0_player.prevVelY = (D_800EC2A0_player.moveY << 12) + D_800EC2A0_player.accelY;
    D_800EC2A0_player.accelZ = 0;
    D_800EC2A0_player.accelY = 0;
    D_800EC2A0_player.accelX = 0;
    D_800EC2A0_player.velY = CLAMP(D_800EC2A0_player.velY, -0x1E000, 0x1E000);

    dx = 0;

    if (D_800E69C2_camLookMode != 1) {
        dz = 0;

        if (pad->rightY > 100) {
            a->extra.oar.rightHold++;
        } else if (pad->rightY < -100) {
            a->extra.oar.rightHold--;
        } else {
            a->extra.oar.rightHold = 0;
            a->extra.oar.rightAngle = 0;
        }

        if (pad->leftY > 100) {
            a->extra.oar.leftHold++;
        } else if (pad->leftY < -100) {
            a->extra.oar.leftHold--;
        } else {
            a->extra.oar.leftHold = 0;
        }

        if ((a->extra.oar.rightHold >= 0x10 && a->extra.oar.leftHold >= 0x10) || (a->extra.oar.rightHold < -0xF && a->extra.oar.leftHold < -0xF)) {
            a->extra.oar.leftAngle = a->extra.oar.rightAngle;
        }

        if (a->extra.oar.rightHold >= 0xF) {
            a->extra.oar.rightHold = 0xF;
            ang = a->extra.oar.rightAngle + 0x100;
            v = -rsin(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.rightY = t;
            v = rcos(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.rightX = t;
            a->extra.oar.rightAngle = ang & 0xFFF;
        } else if (a->extra.oar.rightHold < -0xE) {
            a->extra.oar.rightHold = -0xF;
            ang = a->extra.oar.rightAngle + 0xF00;
            v = -rsin(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.rightY = t;
            v = rcos(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.rightX = t;
            a->extra.oar.rightAngle = ang & 0xFFF;
        }

        if (a->extra.oar.sticks.rightX > 0x50) {
            if (a->extra.oar.rightHold >= 0xF) {
                dx -= 0x20;
                dz += 0x100;
            } else if (a->extra.oar.rightHold < -0xE) {
                dx += 0x20;
                dz -= 0x100;
            } else {
                dx -= D_800E5584_padRightTurn >> 6;
                dz += D_800E5584_padRightTurn >> 4;
            }

            if (!(a->u.boat.rightStroke & 1)) {
                a->u.boat.rightStroke = 0x11;
                Sound_PlaySE_800878D0(0xB0);
            } else {
                a->u.boat.rightStroke = 1;
            }
        } else {
            if (a->u.boat.rightStroke & 1) {
                a->u.boat.rightStroke = 0x10;
            } else {
                a->u.boat.rightStroke = 0;
            }
        }

        if (a->extra.oar.leftHold >= 0xF) {
            a->extra.oar.leftHold = 0xF;
            ang = a->extra.oar.leftAngle + 0x100;
            v = -rsin(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.leftY = t;
            v = -rcos(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.leftX = t;
            a->extra.oar.leftAngle = ang & 0xFFF;
        } else if (a->extra.oar.leftHold < -0xE) {
            a->extra.oar.leftHold = -0xF;
            ang = a->extra.oar.leftAngle + 0xF00;
            v = -rsin(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.leftY = t;
            v = -rcos(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.leftX = t;
            a->extra.oar.leftAngle = ang & 0xFFF;
        }

        if (a->extra.oar.sticks.leftX < -0x50) {
            if (a->extra.oar.leftHold >= 0xF) {
                dx += 0x20;
                dz += 0x100;
            } else if (a->extra.oar.leftHold < -0xE) {
                dx -= 0x20;
                dz -= 0x100;
            } else {
                dx -= D_800E5588_padLeftTurn >> 6;
                dz -= D_800E5588_padLeftTurn >> 4;
            }

            if (!(a->u.boat.leftStroke & 1)) {
                a->u.boat.leftStroke = 0x11;
                Sound_PlaySE_800878D0(0xB0);
            } else {
                a->u.boat.leftStroke = 1;
            }
        } else {
            if (a->u.boat.leftStroke & 1) {
                a->u.boat.leftStroke = 0x10;
            } else {
                a->u.boat.leftStroke = 0;
            }
        }

        Matrix_Identity_8004639C(&m);
        RotMatrixY(dx, &m);
        ApplyMatrixSV(&m, &D_800EC2A0_player.dir, &D_800EC2A0_player.dir);
        D_800EC2A0_player.accelX += (D_800EC2A0_player.dir.vx * dz) >> 2;
        D_800EC2A0_player.accelZ += (D_800EC2A0_player.dir.vz * dz) >> 2;
    }

    D_800EC2A0_player.velX += D_800EC2A0_player.accelX;
    D_800EC2A0_player.velY += D_800EC2A0_player.accelY;
    D_800EC2A0_player.velZ += D_800EC2A0_player.accelZ;
    D_800EC2A0_player.velX = CLAMP(D_800EC2A0_player.velX, -0x14000, 0x14000);
    D_800EC2A0_player.velZ = CLAMP(D_800EC2A0_player.velZ, -0x14000, 0x14000);
    Player_LimitVelChangeXZ_800669FC(dz == 0 ? 0x2AA : 0x3000);
    D_800EC2A0_player.moveX = D_800EC2A0_player.velX / 4096;
    D_800EC2A0_player.moveY = D_800EC2A0_player.velY / 4096;
    D_800EC2A0_player.moveZ = D_800EC2A0_player.velZ / 4096;
    D_800EC2A0_player.accelX = D_800EC2A0_player.velX - (D_800EC2A0_player.moveX << 12);
    D_800EC2A0_player.accelY = D_800EC2A0_player.velY - (D_800EC2A0_player.moveY << 12);
    D_800EC2A0_player.accelZ = D_800EC2A0_player.velZ - (D_800EC2A0_player.moveZ << 12);
    D_800EC2A0_player.prevVelX = D_800EC2A0_player.moveX;
    D_800EC2A0_player.prevVelZ = D_800EC2A0_player.moveZ;
    D_800EC2A0_player.prevVelY = D_800EC2A0_player.moveY;
    Matrix_FromDirXZ_80014824((u16 *)&D_800EC2A0_player.dir, (u16 *)a->boneMats);
    a->posX = D_800EC2A0_player.posX;
    a->posY = D_800EC2A0_player.posY + (rsin(D_800EC410_game.frame << 6) >> 9);
    a->posZ = D_800EC2A0_player.posZ;
    D_800F4BF0_boneAngles[0].vx = 0;
    D_800F4BF0_boneAngles[0].vy = 0x800;
    D_800F4BF0_boneAngles[0].vz = 0;
    D_800F4BF0_boneAngles[1].vx = 0x400 - (a->extra.oar.sticks.leftY << 2);
    D_800F4BF0_boneAngles[1].vy = 0;
    D_800F4BF0_boneAngles[1].vz = (a->extra.oar.sticks.leftX << 2) - 0x480;
    D_800F4BF0_boneAngles[2].vx = (a->extra.oar.sticks.rightY << 2) + 0x400;
    D_800F4BF0_boneAngles[2].vy = 0;
    D_800F4BF0_boneAngles[2].vz = (a->extra.oar.sticks.rightX << 2) - 0x380;
    Model_BuildBoneMats_80015524((SkinnedModel *)a, 3);
    Model_ProjectVerts_80016A80((SkinnedModel *)a);
    Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)a);

    if (++D_800EC2A0_player.animFrame >= 0x1E) {
        D_800EC2A0_player.animFrame = 0;
    }

    Matrix_FromDirXZ_80014824((u16 *)&D_800EC2A0_player.dir, (u16 *)D_800EC2A0_player.boneMats);
    RotMatrixY(0x800, D_800EC2A0_player.boneMats);
    saved = D_800EC2A0_player.animData;
    D_800EC2A0_player.animData = a->animData;
    Anim_DecodeFrame_80014D90((SkinnedModel *)&D_800EC2A0_player);
    D_800EC2A0_player.animData = saved;
    D_800F4BF0_boneAngles[4].vz -= a->extra.oar.sticks.leftX << 2;
    D_800F4BF0_boneAngles[5].vz += a->extra.oar.sticks.rightX << 2;
    D_800F4BF0_boneAngles[8].vz -= a->extra.oar.sticks.leftX << 1;
    D_800F4BF0_boneAngles[9].vz += a->extra.oar.sticks.rightX << 1;
    D_800F4BF0_boneAngles[8].vy += a->extra.oar.sticks.leftY << 2;
    D_800F4BF0_boneAngles[9].vy -= a->extra.oar.sticks.rightY << 2;
    Model_BuildBoneMats_80015524((SkinnedModel *)&D_800EC2A0_player, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)&D_800EC2A0_player);
    Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)&D_800EC2A0_player);

    if (D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_R2 | PAD_R1)) {
        Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
        Camera_ClearFollowTimers_8004B85C();
    }

    Boat_UpdateSplashes_8006C018();
}

void TVTower_BoatIdle_80143F38(void) {
    Vehicle *actor;
    s32 ground;
    s32 base;
    s32 newY;
    s32 savedY;
    HwStruct *hw;

    actor = D_800B4E84_vehicle;
    ground = Ground_GetHeight_80043420(actor->posX, actor->posY, actor->posZ);

    if (((Room_AreaAt_80079858(actor->posX, actor->posY, actor->posZ) & 0xFFFF) >> 12) == 1) {
        #ifdef APE_NATIVE
        hw = (HwStruct *) ((uintptr_t)psx_scratchpad + 0x3D4);
        #else
        hw = (HwStruct *) 0x1F8003D4;
        #endif
        base = (s16) hw->y - hw->sizeY;
        if ((actor->posY - base) < 0x21) {
            newY = base + 0x20;
        } else {
            newY = actor->posY - 0xC;
        }

        actor->posY = newY;
        actor->savedX = actor->posX;
        actor->savedY = actor->posY;
        actor->savedZ = actor->posZ;
    } else if (actor->posY >= ground) {
        actor->posX = actor->savedX;
        actor->posY = actor->savedY;
        actor->posZ = actor->savedZ;
    }

    Matrix_FromDirXZ_80014824((u16 *)&actor->dir, (u16 *)actor->boneMats);
    savedY = actor->posY;
    actor->posY += rsin(D_800EC410_game.frame << 6) >> 9;
    D_800F4BF0_boneAngles[0].vx = 0;
    D_800F4BF0_boneAngles[0].vy = 0x800;
    D_800F4BF0_boneAngles[0].vz = 0;
    D_800F4BF0_boneAngles[1].vx = 0x400;
    D_800F4BF0_boneAngles[1].vy = 0;
    D_800F4BF0_boneAngles[1].vz = -0x480;
    D_800F4BF0_boneAngles[2].vx = 0x400;
    D_800F4BF0_boneAngles[2].vy = 0;
    D_800F4BF0_boneAngles[2].vz = -0x380;
    Model_BuildBoneMats_80015524((SkinnedModel *)actor, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)actor);
    Model_Draw_80017CF4(D_800EC410_game.ot, &D_800E7DC0_projVerts, (BoundModel *)actor);
    actor->posY = savedY;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x3F (D_800AF948_mechanismTables).
MechanismHandler D_80144190[] = {
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { 0 },
};

// Room 0x40 (D_800AF948_mechanismTables).
MechanismHandler D_801441B4[] = {
    { Mechanism_VehiclePlaceInit_80090FEC, Mechanism_VehiclePlaceUpdate_80091060, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { Mechanism_TVTowerCountEventInit_8013D000, Mechanism_TVTowerCountEventUpdate_8013D08C, 0 },
    { 0 },
};

// Room 0x41 (D_800AF948_mechanismTables).
MechanismHandler D_801441F0[] = {
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { Mechanism_LinkRunInit_80094930, Mechanism_LinkRunUpdate_800949F8, 0 },
    { (s32 (*)(Mechanism *))Mechanism_StopOnTriggerInit_8013D46C, (s32 (*)(Mechanism *))Mechanism_StopOnTriggerUpdate_8013D548, 0 },
    { Mechanism_ModelSwapInit_8013D31C, Mechanism_ModelSwapUpdate_8013D3C4, 0 },
    { Mechanism_SinkAndHideInit_8013D19C, Mechanism_SinkAndHideUpdate_8013D210, 0 },
    { Mechanism_TriggerCamSEInit_8013DBF0, Mechanism_TriggerCamSEUpdate_8013DC5C, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { Mechanism_TVTowerCountEventInit_8013D000, Mechanism_TVTowerCountEventUpdate_8013D08C, 0 },
    { CountDisplay_Update_80092F54, CountDisplay_Update_80092F54, 0 },
    { 0 },
};

// Room 0x42 (D_800AF948_mechanismTables).
#ifdef APE_NATIVE
__attribute__((weak))
#endif
MechanismHandler D_80144280[] = {
    { Mechanism_VehiclePlaceInit_80090FEC, Mechanism_VehiclePlaceUpdate_80091060, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { Mechanism_StepPathLiftInit_8013D620, Mechanism_StepPathLiftUpdate_8013D6D0, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { Mechanism_StepPathLiftInitReady_8013D8D8, Mechanism_StepPathLiftUpdate_8013D6D0, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { Mechanism_TVTowerCountEventInit_8013D000, Mechanism_TVTowerCountEventUpdate_8013D08C, 0 },
    { (s32 (*)(Mechanism *))Mechanism_CountModels_8013DD64, (s32 (*)(Mechanism *))Mechanism_CountModels_8013DD64, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { (s32 (*)(Mechanism *))Mechanism_ShellShardsInit_80142058, (s32 (*)(Mechanism *))Mechanism_ShellShardsUpdate_80142200, 0 },
    { 0 },
};

// Room 0x43 (D_800AF948_mechanismTables).
MechanismHandler D_8014431C[] = {
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { Mechanism_RideSinkInit_8013E704, Mechanism_RideSinkUpdate_8013E774, 0 },
    { Mechanism_HideIfUnk8ZeroInit_80091768, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_800917DC, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { Mechanism_PathAppearInit_8013EA44, Mechanism_PathAppearUpdate_8013EB94, 0 },
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { CamOnTrigger_Init_80093184, CamOnTrigger_Update_800931F0, 0 },
    { Mechanism_PathAppearInit_8013EA44, Mechanism_PathAppearUpdate_8013EB94, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { Mechanism_CamZonesPersistentInit_8013DE4C, Mechanism_CamZonesPersistentUpdate_8013DEB4, 0 },
    { Mechanism_SignalMoverInit_8013DF6C, Mechanism_SignalMoverUpdate_8013E004, 0 },
    { Mechanism_AppearOnSignalInit_8013E120, Mechanism_AppearOnSignalUpdate_8013E20C, 0 },
    { Mechanism_SpinEaseInit_8013E2A8, Mechanism_SpinEaseUpdate_8013E3A4, 0 },
    { Mechanism_LinkValueOnSignalInit_8013E59C, Mechanism_LinkValueOnSignalUpdate_8013E64C, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { Mechanism_TriggerOnCountInit_8013EDA0, Mechanism_TriggerOnCountUpdate_8013EE2C, 0 },
    { Mechanism_EventCamOnTriggerInit_8013EF2C, Mechanism_EventCamOnTriggerUpdate_8013EF7C, 0 },
    { 0 },
};
