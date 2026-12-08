// frozen_ocean.c: Frozen Ocean's room code: its enemies, mechanisms and the snow, 0x8013D000-0x80140988,
// FrozenOcean_CameraHook_8013D000 .. Mechanism_CarrierUpdate_80140938 in address order (47 functions). One of the
// developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs to
// the end of the overlay's code, where the data begins. Every object starts 16-aligned here,
// so only 12 of its function starts could begin an object unseen (16-aligned, no padding before them); none of them
// shows anything either way, so it is one file as far as the layout shows. The file name is ours: no string in the
// overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned
// for each of its functions (tools/data/compiler_assignments.json).
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Camera_SetAllZonesPersistent_8004BD2C
#define DECLARES_RotMatrixYXZ
#define DECLARES_RotMatrixZYX
#define DECLARES_D_800EC2F8_playerFloorObj
#include "ctx.h"
#include "player.h"
#include "zakoshots.h"
#include "zako.h"
#include "game.h"
#include "inline_n.h"
#include "roommodel.h"
#include "roomobj.h"
#include "ottag.h"
#include "libgpu.h"
#include "collision.h"
#include "effect.h"
#include "gpuwords.h"
#include "camera.h"
#include "matrix.h"
#include "pad.h"
#include "sound.h"
#include "libgte.h"

// Declared as taking 1 argument (the definition takes none): the shipped code in this file needs it.
void Camera_SetAllZonesPersistent_8004BD2C(RoomObj *);

// Declared as returning void and taking r as void * and m as void * (Sony's declaration in libgte.h: MATRIX
// *RotMatrixYXZ(SVECTOR *r, MATRIX *m)): the shipped code in this file needs it.
extern void RotMatrixYXZ(void *, void *);

// Declared as returning void and taking m as s32 (Sony's declaration in libgte.h: MATRIX *RotMatrixZYX(SVECTOR *r,
// MATRIX *m)): the shipped code in this file needs it.
extern void RotMatrixZYX(SVECTOR *, s32);

#define RAND0() (t = D_800AE9D0_rand1 * 5 + 1, D_800AE9D0_rand1 = t, t >> 8)

#define RAND1() (t = D_800AE9D2_rand2 * 5 + 1, D_800AE9D2_rand2 = t, t >> 8)

#define RND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

typedef struct MyActor {
    u8 pad0[0x24];
    u8 unk24[0x3C];
    s16 unk60;
    s16 unk62;
    s16 unk64;
    u8 pad66[0x18];
    u8 unk7E;
    u8 pad7F[0x4C];
    s8 unkCB;
} MyActor;

typedef struct {
    u8 pad0[0x14];   // 0x00
    void *boneMats;                     // the matrix rotated by rotX..Z (RotMatrixYXZ)
    u8 pad18[0xC];                      // 0x18
    s32 x;                              // position (named x/y/z in BurstDebris's copy, Deb)
    s32 y;                              // position y
    s32 z;                              // position z
    u8 pad30[0x2C];                     // 0x30
    s16 animFrame;                      // animation frame posed by Model_PoseBones_800157A0 (BurstDebris sets 0)
    u8 pad5E[0x2];
    s16 unk60;
    s16 unk62;
    s16 unk64;
    s16 unk66;
    u8 pad68[0x8];
    s16 velX;                           // added to x each frame
    s16 velY;                           // added to y; +7 per frame, halved and negated on hitting the floor
    s16 velZ;                           // added to z each frame
    s16 spinX;                          // added to rotX each frame (mod 4096)
    s16 spinY;                          // added to rotY each frame
    s16 spinZ;                          // added to rotZ each frame
    s16 rotX;                           // rotation angles (&rotX is the SVECTOR for RotMatrixYXZ)
    s16 rotY;                           // rotY
    s16 rotZ;                           // rotZ
    u8 owner;                           // the bursting walker's zako slot (its homeY/posY are the floor)
    u8 life;                            // frames left: 0x3C at the burst, -1 per frame; 0 = inactive
} Deb;

typedef union HalfWord {
    u32 w;
    u16 h;
} HalfWord;

typedef struct {
    u8 pad0[8];
    s32 sx;
    s32 sy;
    s32 otz;
    u32 sxy;
    u8 pad18[4];
    u16 seed0;
    u16 seed1;
    SVECTOR pos;
    SVECTOR cam;
} Scratch;

typedef struct {
    s16 x;
    s16 y;
    s16 z;
    s8 flag;                            // DROP_*
    u8 speed;
} Drop;

// Drop.flag of a snowflake (FrozenOcean_DrawSnow_8013F678); the snow uses only these two of Raining Lake's rain-drop
// values. Seen in RAM in room 0x1D with no input (eight of the 230 flakes over 200 VSyncs, cookies held at 5 by hand).
#define DROP_FREE 0     // set when a flake is more than 0x200 below the camera, or on screen at a depth out of range
                        // (from the code); 9 times, 2 VSyncs each, then falling again higher up (one flake's y 520 ->
                        // -1103 relative to the camera; y grows down) (seen in RAM)
#define DROP_FALLING 1  // y grows by its speed plus the fall step each update (from the code); one flake 12 per update
                        // (seen in RAM)

typedef union { u16 u; s16 s; } H16;

typedef struct {
    H16 dx;                             // x of the push area's per-frame move (RoomObjKind09_AreaPush dx = unk2A * unk1C); -3 = none, DrawSnow resets it every frame; DrawSnow adds it x4 (clamped +-0x40) to every flake's x
    H16 dz;                             // z of the push area's per-frame move (AreaPush dz = unk2E * unk1C); -3 = none (see dx)
} Wind;

typedef struct Unk80141B38 {
    s16 dx;                             // x of the push area's per-frame move (RoomObjKind09_AreaPush dx = unk2A * unk1C); -3 = none, DrawSnow resets it every frame; DrawSnow adds it x4 (clamped +-0x40) to every flake's x
    s16 dz;                             // z of the push area's per-frame move (AreaPush dz = unk2E * unk1C); -3 = none (see dx)
} Unk80141B38;

typedef struct { s16 v; } S16w;

typedef struct XZ {
    s16 x;
    s16 z;
} XZ;

#ifndef APE_NATIVE
// Declared as `S16w D_800EC2F8_playerFloorObj` (player.h declares `s16 D_800EC2F8_playerFloorObj`): the shipped code in
// this file needs it.
extern S16w D_800EC2F8_playerFloorObj;
#endif

void ZakoAI_Type07_UpdateDebris_8013D488(void);

// ---- Frozen Ocean ---------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
ZakoType07Collider D_80140B80_type07BackCollider;
Deb D_80140BC8_type07Debris[16];
RingEffect D_801409C0_type07StompRings[] = {
    {
        { 0 }, -10, 0, 0, 32, 200, 0, 91, 0x7CAC, 40, 120, 31, 23, 15780000, { 0 }, 394500, -14, 140, 150, 39, 1,
        0, 0, 0, 0,
    },
    {
        { 0 }, -10, 0, 0, 32, 200, 0, 91, 0x7CAC, 40, 168, 31, 14, 15780000, { 0 }, 394500, 0, 150, 50, 39, 0, 0,
        0, 0, 0,
    },
};
u8 D_80140A68_type07StompChunks[] = { 16, 6, 31, 63, 248, 58, 14, 0, 224, 0, 64, 64 };
SVECTOR D_80140BB8_type07BackTarget;
s32 D_80140BC0_type07BackTargetOn;
u8 D_80140A74_type38LandRings[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 246, 255, 0, 0, 0, 0, 16, 0, 20, 0, 0, 0, 91, 0, 172, 124, 40, 120, 31, 23, 160, 200,
    240, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 12, 16,
    18, 0, 0, 0, 40, 0, 60, 0, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
ChunkParams D_80140AC8_type23Chunks[1] = { { 16, 63, 31, 176, 0x3C77, 24, 1077936128 } };
extern Wind D_80141B38_snowWind;
extern Drop D_80141408_snowFlakes[];
s16 D_80141B3C_room1DCountMoveSe;

// Stage camera motion hook at 0x8013D000 (D_800AF220_camMotionHooks entries 1/4/5/6/10/12, run by Camera_CallMotionHook_8004D8A0 when a camera script sets motionHook): eases the target 0x190 above Spike and the eye 0x400 above him, behind the aim point (Camera_GetAimPoint_8004B914) rotated by 0x111.
void FrozenOcean_CameraHook_8013D000(MyActor *cam) {
    #ifdef APE_NATIVE
    SVECTOR *scratch = (SVECTOR *)(uintptr_t)psx_scratchpad;
    #else
    SVECTOR *scratch = (SVECTOR *)0x1F800000;
    #endif
    SVECTOR aim;
    SVECTOR dir;
    MATRIX mtx;

    scratch[2].vx = D_800EC2A0_player.posX;
    scratch[2].vy = D_800EC2A0_player.posY;
    scratch[2].vz = D_800EC2A0_player.posZ;
    Camera_GetAimPoint_8004B914((CameraActor *)cam, 2, &aim);
    scratch[1].vx = scratch[2].vx;
    scratch[1].vy = (u16)scratch[2].vy - 0x190;
    scratch[1].vz = scratch[2].vz;
    Camera_EaseAt_80047578((CameraActor *)cam, 0x10, 8, 0x10);
    dir.vy = 0;
    dir.vx = (u16)aim.vx - (u16)scratch[2].vx;
    dir.vz = (u16)aim.vz - (u16)scratch[2].vz;
    VectorNormalSS(&dir, &dir);
    Matrix_Identity_8004639C(&mtx);
    RotMatrixY(0x111, &mtx);
    ApplyMatrixSV(&mtx, &dir, &dir);
    scratch[0].vx = (u16)aim.vx - ((dir.vx * 0x39D) >> 11);
    scratch[0].vz = (u16)aim.vz - ((dir.vz * 0x39D) >> 11);
    scratch[0].vy = (u16)scratch[2].vy - 0x400;
    Camera_EaseEye_80047484((CameraActor *)cam, 0x10, 0x10, 0x10);
}

// ---- Zako type 0x07 -------------------------------------------------------

void ZakoAI_Type07_BurstDebris_8013D16C(Zako *obj) {
    Deb *p;
    s32 i;
    u16 t;
    ZakoType07Collider *v;

    for (i = 0; i < 16; i++) {
        p = &D_80140BC8_type07Debris[i];
        // Called through a cast where the bytes need it: calls that read an s32 return value.
        ((s32 (*)(Deb *, s32))Zako_SetTypeModel_80052058)(p, (i & 1) + 0xA1);
        Zako_GetAnimTable_800520C8((Zako *)p, (i & 1) + 0xA1);
        v = &D_80140B80_type07BackCollider;
        p->unk64 = 0x1000;
        p->animFrame = 0;
        p->unk62 = 0;
        p->unk60 = 0;
        p->unk66 = 3;
        p->x = v->x + RAND1() - 0x80;
        p->y = v->y - RAND1();
        p->z = v->z + RAND1() - 0x80;
        p->velX = (RAND0() - 0x80) / 4;
        p->velZ = (RAND0() - 0x80) / 4;
        p->velY = -RAND0() / 4 - 0x40;
        p->spinX = ((u16)(RAND0() % 20U) << 12) / 360;
        p->spinY = ((u16)(RAND0() % 20U) << 12) / 360;
        p->spinZ = ((u16)(RAND0() % 20U) << 12) / 360;
        p->rotZ = 0;
        p->rotY = 0;
        p->rotX = 0;
        p->life = 0x3C;
        p->owner = obj->slot;
    }

    Zako_AddFrameHook_800575A8(ZakoAI_Type07_UpdateDebris_8013D488);
}

void ZakoAI_Type07_UpdateDebris_8013D488(void) {
    SVECTOR pos;
    Deb *base;
    Deb *p;
    Zako *z;
    s32 i;

    base = D_80140BC8_type07Debris;

    for (i = 0; i < 16; i++) {
        p = &base[i];
        if (p->life == 0) {
            continue;
        }

        p->life--;
        p->x += p->velX;
        p->y += p->velY;
        p->z += p->velZ;
        p->velY += 7;
        z = &D_800E6A20_zako[p->owner];
        if (z->homeY < p->y) {
            // volatile: re-reads velY after the +7 store instead of reusing the register; needed for the byte match
            {
                s16 v = -(*(volatile s16 *)&p->velY / 2);
                s32 w = z->posY;
                s16 x = p->x;
                p->velY = v;
                p->y = w;
                pos.vx = x;
            }

            pos.vy = p->y;
            pos.vz = p->z;
        }

        p->rotX = (p->rotX + p->spinX) % 4096;
        p->rotY = (p->rotY + p->spinY) % 4096;
        p->rotZ = (p->rotZ + p->spinZ) % 4096;

        if (Obj_IsOffscreen_80051430((VECTOR *)&p->x, 0, 0) == 0) {
            RotMatrixYXZ(&p->rotX, p->boneMats);
            Model_PoseBones_800157A0((SkinnedModel *)p, 3);
            Model_ProjectVerts_80016A80((SkinnedModel *)p);
            Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (SkinnedModel *)p);
        }
    }
}

void ZakoAI_Type07_StompEffect_8013D6A4(Zako *e) {
    s16 pos[3];

    pos[0] = e->posX + ((e->dir.vx * 0x19) >> 8);
    pos[1] = e->posY - 0x40;
    pos[2] = e->posZ + ((e->dir.vz * 0x19) >> 8);
    Effect_SpawnRings_800702E4((SVECTOR *)pos, D_801409C0_type07StompRings, 1, 0, 0);
    Effect_SpawnRings_800702E4((SVECTOR *)pos, &D_801409C0_type07StompRings[1], 1, 0, 0);
    Effect_SpawnChunks_80070310((SVECTOR *)pos, (ChunkParams *)D_80140A68_type07StompChunks);
    Zako_ShakeCamera_800553EC(e, (void *)CAMERA_SHAKE_LARGE);
    Obj_PlaySE_80055424(e, 0x79);
}

// Called through a cast where the bytes need it: unprototyped calls (no argument conversions).
void ZakoAI_Type07_WalkShake_8013D780(Zako *z) {
    s32 frame;

    frame = z->animFrame - z->animTable[z->anim].start;
    if ((Math_InSquareXZ_80056E9C(z->posX - D_800EC2A0_player.posX, z->posZ - D_800EC2A0_player.posZ, 0xFA0) != 0) && ((frame == 0xF) || (frame == 0x31))) {
        Zako_ShakeCamera_800553EC(z, (void *)CAMERA_SHAKE_MEDIUM);
        Obj_PlaySE_80055424(z, 0xAC);
    }
}

void ZakoAI_Type07_RemoveBackTarget_8013D81C(Zako *z) {
    Collision_Remove_80072078((CollisionShape *)&D_80140B80_type07BackCollider);
    Target_Remove_8007CE24(&D_80140BB8_type07BackTarget);
    Zako_SetTypeModel_80052058(z, 0x80);
    z->status = 1;
    D_80140BC0_type07BackTargetOn = 0;
}

void ZakoAI_Type07_CheckBackHit_8013D870(Zako *z) {
    if (z->life != 0) {
        ZakoType07Collider *col = &D_80140B80_type07BackCollider;

        if ((col->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
            if (Zako_TakeDamage_800525C0(z, Collision_GetShape_800721D0((u16)col->contact & 0xFFF)) != 0) {
                ZakoAI_Type07_BurstDebris_8013D16C(z);
                Obj_PlaySE_80055424(z, 0x4D);
                ZakoAI_Type07_RemoveBackTarget_8013D81C(z);
                return;
            }

            z->state = ZAKO_T07_STATE_BACK_HIT;
            Obj_Countdown_800558AC(z, 0x1E);
            Obj_PlaySE_80055424(z, 0x6A);
        }
    }
}

void ZakoAI_Type07_UpdateBackTarget_8013D918(Zako *z) {
    u32 flags;
    SVECTOR *a;
    SVECTOR *b;

    flags = z->flags.w;
    a = (SVECTOR *)z->attach0;
    b = (SVECTOR *)z->attach1;

    if ((flags >> 2) & 1) {
        z->flags.w = flags & ~0x2000;
        a->vx = z->posX;
        a->vz = z->posZ;
        b->vx = z->posX;
        b->vz = z->posZ;
    } else {
        z->flags.w = flags | 0x2000;
    }

    D_80140BB8_type07BackTarget.vx = (a->vx + b->vx) / 2;
    D_80140B80_type07BackCollider.x = D_80140BB8_type07BackTarget.vx;
    D_80140BB8_type07BackTarget.vy = (a->vy + b->vy) / 2;
    D_80140B80_type07BackCollider.y = D_80140BB8_type07BackTarget.vy;
    D_80140BB8_type07BackTarget.vz = (a->vz + b->vz) / 2;
    D_80140B80_type07BackCollider.radius = 0x96;
    D_80140B80_type07BackCollider.height = 0x12C;
    D_80140B80_type07BackCollider.z = D_80140BB8_type07BackTarget.vz;

    if (D_800E78A5_zakoAreaDisp >= 2) {
        Zako_DebugDrawBox_800590EC((VECTOR *)&D_80140B80_type07BackCollider, 0x96, 0x12C);
    }
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type07_Init_8013DA40(Zako *z) {
    z->shadowSize = 0x258;
    z->radius = 0x1F4;
    z->height = 0x44C;
    z->turnSpeed = 0xB;
    z->life = 0xA;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_HITTABLE) | ZAKO_FLAG_WIDE_CULL;
    Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
    Zako_FacePathPoint_8005868C(z, 1);
    z->state = ZAKO_T07_STATE_WALK;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w |= ZAKO_FLAG_HAS_ATTACH;
    z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 3, 0x2A));
    z->attach1 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 3, 0x2D));
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_EULER;
    z->unkBE = z->posY;
    D_80140B80_type07BackCollider.radius = 0x96;
    D_80140B80_type07BackCollider.height = 0x12C;
    D_80140B80_type07BackCollider.attack = 0;
    D_80140B80_type07BackCollider.collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
    D_80140BB8_type07BackTarget.vx = z->posX;
    D_80140B80_type07BackCollider.x = D_80140BB8_type07BackTarget.vx;
    D_80140BB8_type07BackTarget.vy = z->posY - 0x4B0;
    D_80140B80_type07BackCollider.y = D_80140BB8_type07BackTarget.vy;
    D_80140BB8_type07BackTarget.vz = z->posZ;
    D_80140B80_type07BackCollider.z = D_80140BB8_type07BackTarget.vz;
    Collision_Set_80071EA4(4, (CollisionShape *)&D_80140B80_type07BackCollider, (CollisionOwner *)z);
    Target_Add_8007CDE8((&D_80140BB8_type07BackTarget));
    Zako_SpawnType_80056BE4(0x1B, 0, z->slot);
    D_80140BC0_type07BackTargetOn = 1;
}

// Called through a cast where the bytes need it: unprototyped calls (no argument conversions).
// Zako fields as ZakoAI_Type07_TiltOnSlope_8013DBC4 and ZakoAI_Type07_Walk_8013DC58 use them:
//   pathIdx: no tilt at path points 5 and 6
//   unkBE (prevY): posY at the end of the previous call (Init seeds it with posY); diff = posY - prevY drives the tilt
//   rotX: +-10 per call toward the slope (while |rotX| < 0x71), eased back by 10 per call when diff is 0
void ZakoAI_Type07_TiltOnSlope_8013DBC4(Zako *a) {
    int diff;

    diff = (u32)a->posY - a->unkBE;

    if ((a->pathIdx - 5) < 2U) {
        diff = 0;
    }

    if (diff == 0) {
        if (a->rotX > 0) {
            a->rotX -= 10;
        } else if (a->rotX < 0) {
            a->rotX += 10;
        }
    } else {
        int v;

        v = a->rotX;
        if (v < 0) {
            v = -v;
        }

        if (v < 0x71) {
            if (diff > 0) {
                a->rotX += 10;
            } else {
                a->rotX -= 10;
            }
        }
    }

    a->unkBE = *(u16 *)&a->posY;
}

void ZakoAI_Type07_Walk_8013DC58(Zako *z) {
    ((int (*)())ZakoAI_Type07_WalkShake_8013D780)();
    Zako_FollowPath_800585F0(z, 0xA, 0, 0);
    Zako_WalkSnap_80055480(z);
    ((int (*)())ZakoAI_Type07_TiltOnSlope_8013DBC4)(z);
}

// A large path walker (a mammoth with the rider's basket on its back, seen in the running game) with a collision shape
// and a target shape on its back (D_80140B80_type07BackCollider / D_80140BB8_type07BackTarget). Only hits on the back
// shape take life. The rider (type 0x1B) turns to Spike when this enters ZAKO_T07_STATE_BACK_HIT and shoots for 0x1E
// frames after it leaves it.
void ZakoAI_Type07_Update_8013DCA0(Zako *e) {
    s32 frame;
    s32 start;
    u8 idx;

    if (((e->flags.w >> 3) & 1) == 0) {
        ((void (*)(void))ZakoAI_Type07_Init_8013DA40)();
        e->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(e, e->radius);

    if (e->monkeySignal == ZAKO_SIGNAL_MONKEY_RESTORE) {
        ZakoAI_Type07_RemoveBackTarget_8013D81C(e);
        e->monkeySignal = 0;
        return;
    }

    if (D_80140BC0_type07BackTargetOn == 0) {
        e->status = 1;
    }

    switch (e->state) {
    case ZAKO_T07_STATE_WALK:
        ZakoAI_Type07_CheckBackHit_8013D870(e);
        ZakoAI_Type07_Walk_8013DC58(e);

        if ((e->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
            e->state = ZAKO_T07_STATE_STOMP;
        }
        break;
    case ZAKO_T07_STATE_STOMP:
        if (e->anim == 0) {
            e->animFrame = e->animFrame + 1;
            ZakoAI_Type07_Walk_8013DC58(e);
        } else {
            start = e->animTable[e->anim].start;
            frame = e->animFrame;
            if (frame == start + 0x20) {
                Obj_PlaySE_80055424(e, 0xAE);
            } else if (frame == start + 0x41) {
                ZakoAI_Type07_StompEffect_8013D6A4(e);
            }
        }

        idx = e->anim;
        if (e->animFrame >= e->animTable[idx].end) {
            if (idx == 0) {
                e->anim = 2;
                e->animFrame = e->animTable[2].start;
            } else {
                e->state = ZAKO_T07_STATE_WALK;
                e->anim = 0;
                e->animFrame = e->animTable[0].start;
            }
        }
        break;
    case ZAKO_T07_STATE_BACK_HIT:
        if (e->countdown & 1) {
            Zako_SetTypeModel_80052058(e, 7);
        } else {
            Zako_SetTypeModel_80052058(e, 0x81);
        }

        ZakoAI_Type07_Walk_8013DC58(e);

        if (Obj_Countdown_800558AC(e, -1) == 0) {
            Zako_SetTypeModel_80052058(e, 7);
            e->state = ZAKO_T07_STATE_WALK;
        }
        break;
    }

    ZakoAI_Type07_UpdateBackTarget_8013D918(e);
}

// ---- Zako type 0x1B -------------------------------------------------------

void ZakoAI_Type1B_RideHost_8013DED0(Zako *z) {
    z->posX = D_80140B80_type07BackCollider.x;
    z->posY = D_80140B80_type07BackCollider.y - 0x32;
    z->posZ = D_80140B80_type07BackCollider.z;
}

void ZakoAI_Type1B_DrawLight_8013DEFC(Zako *z, s32 lit) {
    Vec3s glowPos;
    u32 flags;
    Vec3s *pos;

    flags = z->flags.w;
    pos = (Vec3s *)z->attach0;

    if ((flags >> 2) & 1) {
        z->flags.w = flags & ~0x2000;
        pos->x = z->posX;
        pos->z = z->posZ;
    } else {
        z->flags.w = flags | 0x2000;
    }

    glowPos.x = pos->x;
    glowPos.y = pos->y + 0xDC;
    glowPos.z = pos->z;
    Effect_DrawGlow_8006AC50((SVECTOR *)&glowPos, 2, lit != 0);
}

void ZakoAI_Type1B_Shoot_8013DF80(Zako *z) {
    s16 pos[3];
    s16 vel[3];
    s32 dz;
    u8 phase;

    phase = z->countdown % 5;
    if (phase == 0) {
        vel[0] = (D_800EC2A0_player.posX + ((rcos((D_800EC410_game.frame << 12) / 100) * 400) / 4096)) - z->posX;
        dz = (rsin((D_800EC410_game.frame << 12) / 100) * 400) / 4096;
        vel[2] = (D_800EC2A0_player.posZ + dz) - z->posZ;
        vel[1] = D_800EC2A0_player.posY - ((u16)z->posY + 0x7D);
        ((void (*)(s16 *, s16 *, s32))VectorNormalSS)(vel, vel, dz);
        vel[0] = vel[0] / 32;
        vel[1] = vel[1] / 32;
        vel[2] = vel[2] / 32;
        pos[0] = z->posX + (vel[0] * 3);
        pos[1] = (z->posY + (vel[1] * 2)) - 100;
        pos[2] = z->posZ + (vel[2] * 3);
        Obj_PlaySE_80055424(z, 0x58);
        EnemyShot_Spawn_80059324((SVECTOR *)pos, z, 1, PTOI(s32, vel));
    } else if (phase == 2) {
        Obj_PlaySE_80055424(z, 0x58);
    }
}

// The type-7 walker's rider, spawned by ZakoAI_Type07_Init with the host's slot in parent; killed when the host's status is 1 (Type07 sets it once its back target is off).
void ZakoAI_Type1B_Update_8013E174(Zako *z, s32 unused1, s32 unused2) {
    Zako *host;
    s32 state;

    host = &D_800E6A20_zako[z->parent];

    if (!((z->flags.w >> 3) & 1)) {
        z->shadowSize = 0;
        z->turnSpeed = 0x1000;
        z->flags.w |= ZAKO_FLAG_HAS_ATTACH;
        z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 6, 0x47));
        z->state = ZAKO_T1B_STATE_WAIT;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    if ((u16)host->status == 1) {
        Zako_Kill_80051EB8(z, 0);
        return;
    }

    ZakoAI_Type1B_RideHost_8013DED0(z);
    state = z->state;
    switch (state) {
    case ZAKO_T1B_STATE_WAIT:
        Obj_TurnToward_8005687C(z, host->dir.vx, host->dir.vz, 0, z->turnSpeed);
        ZakoAI_Type1B_DrawLight_8013DEFC(z, 0);

        if (host->state == ZAKO_T07_STATE_BACK_HIT) {
            z->state = ZAKO_T1B_STATE_AIM;
            z->anim = 1;
            z->animFrame = z->animTable[1].start;
            Zako_TurnToPlayer_8005698C(z);
            Obj_PlaySE_80055424(z, 0x54);
        }
        break;
    case ZAKO_T1B_STATE_AIM:
        ZakoAI_Type1B_DrawLight_8013DEFC(z, 1);

        if (host->state != ZAKO_T07_STATE_BACK_HIT) {
            z->state = ZAKO_T1B_STATE_SHOOT;
            z->anim = state;
            z->animFrame = z->animTable[2].start;
            Obj_Countdown_800558AC(z, 0x1E);
        }
        break;
    case ZAKO_T1B_STATE_SHOOT:
        Zako_TurnToPlayer_8005698C(z);
        ZakoAI_Type1B_Shoot_8013DF80(z);
        ZakoAI_Type1B_DrawLight_8013DEFC(z, 1);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T1B_STATE_WAIT;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
        }
        break;
    }
}

// ---- Zako type 0x44 -------------------------------------------------------

void ZakoAI_Type44_Update_8013E38C(Zako *e) {
    s32 temp;

    if (((e->flags.w >> 3) & 1) == 0) {
        e->radius = 0x118;
        e->collFlags = -0x4000;
        e->shadowSize = 0;
        e->anim = 0;
        e->flags.w &= ~ZAKO_FLAG_HITTABLE;
        e->flags.w &= ~ZAKO_FLAG_HIT_KIND_MASK;
        e->flags.w |= 0x01000000;
        e->animFrame = e->animTable[0].start;

        if (e->pathLen != 0) {
            Zako_FacePathPoint_8005868C(e, 1);
        }

        e->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(e, e->radius);

    if (e->monkeySignal == ZAKO_SIGNAL_MONKEY_ENTER_NODE) {
        Zako_SetStateAnim_80056E70(e, 2, 1);
        e->countdown = 0x32;
    }

    if (e->countdown != 0) {
        e->countdown--;
        if (e->countdown == 0) {
            Zako_SetStateAnim_80056E70(e, 2, 3);
        }
    }

    temp = e->state;
    e->monkeySignal = 0;

    if (temp == ZAKO_T44_STATE_RAISE_OR_LOWER) {
        if (e->animFrame >= e->animTable[e->anim].end) {
            e->state = ZAKO_T44_STATE_HOLD;

            if (e->anim == 3) {
                e->anim = 0;
                e->animFrame = e->animTable[0].start;
            } else {
                e->anim = temp;
                e->animFrame = e->animTable[2].start;
            }
        }
    }
}

// ---- Zako type 0x38 -------------------------------------------------------

void ZakoAI_Type38_Leap_8013E4FC(Zako *actor) {
    s32 speed;

    actor->velY = -(actor->unkA8 + 7) * 11;

    if (actor->unkA8 != 0) {
        speed = Vec_Length_80046638(D_800EC2A0_player.posX - actor->posX, 0, D_800EC2A0_player.posZ - actor->posZ) / 22;
    } else {
        speed = 0x11;
    }

    actor->turnLeft = 0;
    actor->unkDD = 0;
    actor->flags.w = (actor->flags.w | ZAKO_FLAG_BOUNCED) & ~ZAKO_FLAG_KB_WALL;
    actor->velX = (actor->dir.vx * speed) >> 12;
    actor->velZ = (actor->dir.vz * speed) >> 12;
    Obj_PlaySE_80055424(actor, 0x68);
}

void ZakoAI_Type38_AddHitSphere_8013E5E8(Zako *z) {
    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xAA, z->posX, (z->rootTrans[1] - 0x78), z->posZ, 1, 0x202);
}

void ZakoAI_Type38_LandEffect_8013E640(Zako *z) {
    s16 pos[3];

    if (z->anim == 3) {
        if (z->animFrame == *(u16 *)((u8 *)z->animTable + z->anim * 4) + 0x1F) {
            pos[0] = z->posX;
            pos[1] = Zako_GetGroundY_80056C78(z, 0, 0, 0);
            pos[2] = z->posZ;
            Effect_SpawnRings_800702E4((SVECTOR *)pos, (RingEffect *)D_80140A74_type38LandRings, 1, 0, 0);
            Obj_PlaySE_80055424(z, 0x4B);
        }
    }
}

// Called through a cast where the bytes need it: unprototyped calls (no argument conversions).
s32 ZakoAI_Type38_OnGround_8013E6DC(Zako *z) {
    return (((z->animFrame - z->animTable[z->anim].start) - 9) < 0x17U) ^ 1;
}

// declared void, but Player_WithinXZ's v0 passes through and Hop / SnapHome test it
// Called through a cast where the bytes need it: calls that read an s32 return value.
void ZakoAI_Type38_PlayerNearHome_8013E70C(Zako *z) {
    Player_WithinXZ_80057114(z->homeX, z->homeZ, z->areaRadius);
}

s32 ZakoAI_Type38_AtHome_8013E73C(Zako *z) {
    s32 dx;
    s32 dz;

    dx = z->homeX - z->posX;
    dz = z->homeZ - z->posZ;
    return ((dx * dx) + (dz * dz)) < 0x121;
}

void ZakoAI_Type38_SnapHome_8013E778(Zako *z) {
    if ((((s32 (*)(Zako *))ZakoAI_Type38_PlayerNearHome_8013E70C)(z) == 0) && (ZakoAI_Type38_AtHome_8013E73C(z) != 0)) {
        z->velZ = 0;
        z->velX = 0;
        z->posX = z->homeX;
        z->posZ = z->homeZ;
    }
}

void ZakoAI_Type38_Hop_8013E7CC(Zako *z) {
    if (ZakoAI_Type38_OnGround_8013E6DC(z) != 0) {
        if (((s32 (*)(Zako *))ZakoAI_Type38_PlayerNearHome_8013E70C)(z) != 0) {
            Zako_TurnToPlayer_8005698C(z);
            z->unkA8 = 1;
        } else {
            Obj_TurnToward_8005687C(z, (z->homeX - z->posX), (z->homeZ - z->posZ), 0, z->turnSpeed);
            z->unkA8 = 0;

            if (ZakoAI_Type38_AtHome_8013E73C(z) != 0) {
                z->state = ZAKO_T38_STATE_SINK;
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            }
        }

        if (z->animFrame == z->animTable[z->anim].start + 8) {
            ZakoAI_Type38_Leap_8013E4FC(z);
        }
    } else {
        z->velY = z->velY + z->unkA8;
        ZakoAI_Type38_SnapHome_8013E778(z);

        if (z->unkDD == 0) {
            if (Zako_UpdateLeap_800572EC(z) != 0) {
                z->unkDD = 1;
            }
        }
    }

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T38_STATE_RETREAT;
        Obj_Countdown_800558AC(z, 0x1E);
    } else {
        ZakoAI_Type38_AddHitSphere_8013E5E8(z);
    }
}

void ZakoAI_Type38_Flee_8013E92C(Zako *z) {
    if (((int (*)())ZakoAI_Type38_OnGround_8013E6DC)() != 0) {
        Zako_RunFromPlayer_80056148(z, 0x11);
        return;
    }

    Zako_WalkSnap_80055480(z);
}

void ZakoAI_Type38_UpdateHeight_8013E970(Zako *z) {
    if ((z->flags.w >> 2) & 1) {
        z->height = 0xF0;
        return;
    }

    z->height = ((z->posY - z->rootTrans[1]) + 0x78) * 2;
}

void ZakoAI_Type38_CheckHit_8013E9B0(Zako *z) {
    if ((z->state != ZAKO_T38_STATE_BURIED) && ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK)) {
        z->prevAnim = 3;
        z->anim = 5;
        z->animFrame = z->animTable[5].start;
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
    }
}

void ZakoAI_Type38_Update_8013EA18(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        z->turnSpeed = 0x5B;
        z->shadowSize = 0x64;
        z->radius = 0x64;
        z->collFlags = -0x4000;
        z->life = 0xC;
        z->size = 6;
        z->drops = 1;
        z->weight = 7;
        z->unkDD = 1;
        z->anim = 0;
        z->unkA8 = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->animFrame = z->animTable[0].start;
        Obj_Countdown_800558AC(z, RND() >> 9);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    ZakoAI_Type38_UpdateHeight_8013E970(z);
    Zako_EmptyStub_80058154(z, z->radius);

    if ((z->flags.w >> 20) & 1) {
        z->flags.w &= ~ZAKO_FLAG_KB_DONE;
        z->state = ZAKO_T38_STATE_HOP;
    }

    switch (z->state) {
    case ZAKO_T38_STATE_BURIED:
        if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->searchRadius) != 0) {
            z->state = ZAKO_T38_STATE_RISE;
            z->anim = 2;
            z->animFrame = z->animTable[2].start;
        }

        if (Obj_Countdown_800558AC(z, -1) == 0 && z->animFrame >= z->animTable[z->anim].end) {
            if (z->anim == 0) {
                z->anim = 1;
                z->animFrame = z->animTable[1].start;
            } else {
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                Obj_Countdown_800558AC(z, (RND() >> 9) + 10);
            }
        }
        break;
    case ZAKO_T38_STATE_RISE:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T38_STATE_HOP;
            z->anim = 3;
            z->animFrame = z->animTable[3].start;
        }
        break;
    case ZAKO_T38_STATE_HOP:
        ZakoAI_Type38_Hop_8013E7CC(z);
        break;
    case ZAKO_T38_STATE_RETREAT:
        ZakoAI_Type38_Flee_8013E92C(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T38_STATE_HOP;
        }
        break;
    case ZAKO_T38_STATE_SINK:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T38_STATE_BURIED;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Obj_Countdown_800558AC(z, RND() >> 9);
        }
        break;
    }

    ZakoAI_Type38_LandEffect_8013E640(z);
    ZakoAI_Type38_CheckHit_8013E9B0(z);
}

// ---- Zako type 0x23 -------------------------------------------------------

// A falling hazard: its shadow grows for 50 frames, then it drops to the ground and breaks into chunks. On breaking it decrements the generator's live count (D_800E7860_zakoGen.live).
void ZakoAI_Type23_Update_8013ED00(Zako *obj) {
    SVECTOR b;
    SVECTOR a;
    s16 y;

    if (!((obj->flags.w >> 3) & 1)) {
        obj->velY = 0x96;
        obj->radius = 1;
        obj->collFlags = -0x7DFD;
        obj->attack = 1;
        obj->shadowSize = 0;
        obj->velZ = 0;
        obj->velX = 0;
        obj->unk8F = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->homeY = obj->posY;
        Obj_Countdown_800558AC(obj, 0x32);
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    switch (obj->state) {
    case 1:
        obj->size = 0;
        obj->shadowSize += 6;

        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            obj->size = 10;
            obj->state = 2;
        }
        break;
    case 2:
        obj->velY += 6;
        obj->posY += obj->velY;
        y = Zako_GetGroundY_80056C78(obj, 0, 0, 0);
        if (y < obj->posY) {
            obj->posY = y;
            obj->state = 3;
            obj->unk8F++;
        }

        if (Zako_IsSpikeInBoxXYZ_80057014(obj, 0x1F4) != 0) {
            Zako_AddHitSphereNear_80058240(obj, 0x190, obj->posX, obj->posY + 0x64, obj->posZ, 0xA01, 0x203);
        } else if (obj->posY < y - 0x2BC) {
            Zako_AddHitSphereNear_80058240(obj, 0x190, obj->posX, obj->posY, obj->posZ, 1, COLLSHAPE_KNOCK_SLIDE | 1);
        }
        break;
    case 3:
        memset(&a, 0, 8);
        a.vx = obj->posX;
        a.vy = obj->posY;
        a.vz = obj->posZ;
        b = a;
        Effect_SpawnChunks_80070310(&b, D_80140AC8_type23Chunks);
        Zako_Kill_80051EB8(obj, 0);
        D_800E7860_zakoGen.live--;
        break;
    }
}

// ---- Zako type 0x13 -------------------------------------------------------

void ZakoAI_Type13_StartReturn_8013EF6C(Zako *z) {
    s32 angle;
    s32 shifted;
    s32 biased;

    z->state = ZAKO_T13_STATE_RETURN;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_ROT_MODE;
    angle = Math_AngleXZ_80046360(z->homeX - z->posX, z->homeZ - z->posZ);
    shifted = angle + 0x1000;
    biased = shifted;

    if (shifted < 0) {
        biased = angle + 0x1FFF;
    }

    z->orbitAngle = shifted - ((biased >> 12) << 12);
}

void ZakoAI_Type13_StartAttack_8013EFF8(Zako *z) {
    z->state = ZAKO_T13_STATE_WIND_UP;
    z->anim = 2;
    z->animFrame = z->animTable[2].start;
    Obj_PlaySE_80055424(z, SE_ZAKO_START_ATTACK);
}

void ZakoAI_Type13_ReturnHome_8013F030(Zako *z) {
    s16 x;

    x = z->homeX + ((rcos(z->orbitAngle) * z->areaRadius) >> 12);
    if (Zako_MoveToPoint_80055738(z, x, z->posY,
                      (z->homeZ + ((rsin(z->orbitAngle) * z->areaRadius) >> 12)),
                      0x14) != 0) {
        z->state = ZAKO_T13_STATE_CIRCLE;
        Obj_Countdown_800558AC(z, 0x1E);
    }

    Zako_ReturnToHomeY_80055BBC(z, 8);
    Zako_MoveAboveGround_80056400(z, 0x14);
}

void ZakoAI_Type13_Charge_8013F0F8(Zako *e) {
    SVECTOR *p;

    if (Zako_PopHitResult_8005830C(e, 0) == CONTACT_ATTACK_LANDED) {
        Obj_PlaySE_80055424(e, 0x5F);
        ZakoAI_Type13_StartReturn_8013EF6C(e);
        return;
    }

    if (e->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(e, 0x53, 0x37, 0);
    }

    if (Zako_MoveToPoint_80055738(e, e->unkBC, e->unkBE, e->unkC0, e->unkA8 >> 3) != 0) {
        ZakoAI_Type13_StartReturn_8013EF6C(e);
        return;
    }

    p = &e->dir;
    p->vx = e->velX;
    p->vy = e->velY;
    p->vz = e->velZ;
    e->flags.w = (e->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_DIR;
    Obj_ApplyVelocity_80055510(e);
    e->hit[0] = Zako_AddHitSphereNear_80058240(e, (e->radius + 0x32), e->posX, (e->posY - 0x1E), e->posZ, 1, COLLSHAPE_KNOCK_SLIDE | 3);
}

void ZakoAI_Type13_StartCharge_8013F21C(Zako *z) {
    z->state = ZAKO_T13_STATE_DIVE;
    z->unkA8 = 0;
    z->flags.w |= 0x10000;
    z->unkBC = D_800EC2A0_player.posX;
    z->unkC0 = D_800EC2A0_player.posZ;
    z->unkBE = D_800EC2A0_player.posY - 0xC8;
    z->unk8F = 0;
}

void ZakoAI_Type13_EndKnockback_8013F26C(Zako *obj) {
    if (obj->life == 0) {
        obj->flags.w &= ~ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    } else if (obj->velY >= 0x39) {
        obj->kbMode = ZAKO_KB_NONE;
        obj->unk8F = 0;
        obj->anim = 0;
        obj->flags.w &= ~ZAKO_FLAG_KB_DONE;
        obj->animFrame = obj->animTable[0].start;
        obj->state = ZAKO_T13_STATE_AFTER_HIT;
    }
}

void ZakoAI_Type13_Update_8013F2E0(Zako *z) {
    s16 y;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->radius = 0x3C;
        z->attack = 0x201;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        z->height = 0x64;
        z->hitAnim = 1;
        z->life = 6;
        z->drops = 8;
        y = z->homeY - 0xC8;
        z->homeY = y;
        z->posY = y;
        z->anim = 0;
        z->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
        z->animFrame = z->animTable[0].start;
        Zako_InitOrbit_80055F3C(z, 8);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->kbMode != ZAKO_KB_NONE) {
        z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
        ZakoAI_Type13_EndKnockback_8013F26C(z);
        return;
    }

    switch (z->state) {
    case ZAKO_T13_STATE_CIRCLE:
        Zako_OrbitHome_80055E8C(z, 8);
        Zako_ReturnToHomeY_80055BBC(z, 8);
        Zako_MoveAboveGround_80056400(z, 0x14);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                ZakoAI_Type13_StartAttack_8013EFF8(z);
            }
        }
        break;
    case ZAKO_T13_STATE_WIND_UP:
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);

        if (z->animFrame >= z->animTable[z->anim].end - 0xA) {
            ZakoAI_Type13_StartCharge_8013F21C(z);
        }
        break;
    case ZAKO_T13_STATE_DIVE:
        if (z->unk8F < 3) {
            z->unk8F++;
            if (z->unk8F == 3) {
                Obj_PlaySE_80055424(z, 0xA6);
            }
        }

        ZakoAI_Type13_Charge_8013F0F8(z);

        if (Zako_GetGroundY_80056C78(z, 0, 0, 0) < z->posY) {
            ZakoAI_Type13_StartReturn_8013EF6C(z);
        } else if (z->animFrame >= z->animTable[z->anim].end) {
            if (z->anim != 4) {
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            }
        }
        break;
    case ZAKO_T13_STATE_RETURN:
        ZakoAI_Type13_ReturnHome_8013F030(z);
        break;
    case ZAKO_T13_STATE_AFTER_HIT:
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);

        if (z->animFrame >= z->animTable[z->anim].end) {
            if (++z->unk8F == 3) {
                if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                    ZakoAI_Type13_StartAttack_8013EFF8(z);
                } else {
                    z->state = ZAKO_T13_STATE_CIRCLE;
                    z->countdown = 0;
                }
            }
        }
        break;
    }

    Zako_PlayCycleSE_80054240(z);
}

// ---- Frozen Ocean ---------------------------------------------------------

// Runs through the handler table's update-only trailing entry (init word 0), not a mechanism entry.
s32 FrozenOcean_DrawSnow_8013F678(void) {
    #ifdef APE_NATIVE
    Scratch *sp = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    Scratch *sp = (Scratch *)0x1F800000;
    #endif
    PolyFT4Words *p;
    u32 *ot;
    Drop *d;
    s32 i;
    s32 wx;
    s32 wz;
    s32 fall;
    s32 ox;
    s32 oz;
    s32 w;
    s32 h;
    s16 a;
    s16 b;
    u32 t;
    s32 tx;
    s32 ty;
    u16 r0;
    u16 r1;

    wx = D_80141B38_snowWind.dx.u;
    wz = D_80141B38_snowWind.dz.u;
    sp->cam = D_800EC410_game.cameraEye;

    if ((s16)wx != -3 && (s16)wz != -3) {
        fall = SquareRoot0((s16)wx * (s16)wx + (s16)wz * (s16)wz) * 2;
        if (fall < 0xC) {
            fall = 0xC;
        }

        a = (s16)wx * 4;
        t = (s16)wx * 4; if (a >= -0x40) { if (a > 0x40) t = 0x40; } else t = -0x40; wx = t;
        b = (s16)wz * 4;
        t = (s16)wz * 4; if (b >= -0x40) { if (b > 0x40) t = 0x40; } else t = -0x40; wz = t;
        sp->cam = D_800EC410_game.cameraAt;
    } else {
        fall = 0xC;
    }

    D_80141B38_snowWind.dz.s = -3;
    D_80141B38_snowWind.dx.s = -3;
    sp->seed0 = D_800AE9D0_rand1;
    sp->seed1 = D_800AE9D2_rand2;
    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    i = 0xE5;
    p = (PolyFT4Words *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    d = D_80141408_snowFlakes;
    ox = (s16)wx << 3;
    oz = (s16)wz << 3;

    for (; i >= 0; i--, d++) {
        if (d->flag == DROP_FREE) {
            d->flag = DROP_FALLING;
            r0 = sp->seed0 * 5 + 1;
            r1 = sp->seed1 * 5 + 1;
            sp->seed0 = r0;
            sp->seed1 = r1;
            d->x = (((r0 >> 8) - 0x80) << 4) + ((r1 >> 6) & 0x3FC) - ox;
            r1 = sp->seed1 * 5 + 1;
            r0 = sp->seed0 * 5 + 1;
            sp->seed1 = r1;
            sp->seed0 = r0;
            d->z = (((r1 >> 8) - 0x80) << 4) + ((r0 >> 6) & 0x3FC) - oz;
            d->y = -0x464;
            r1 = sp->seed1 * 5 + 1;
            sp->seed1 = r1;
            d->speed = (r1 >> 8) & 0xF;
        }

        d->x += wx;
        d->y += d->speed + fall;
        d->z += wz;
        {
        s16 lim; s32 yy; lim = sp->cam.vy + 0x200; yy = sp->cam.vy + d->y; if (lim < yy) {
            d->flag = DROP_FREE;
            continue;
        }
        }

        sp->pos.vx = sp->cam.vx + d->x;
        sp->pos.vy = sp->cam.vy + d->y;
        sp->pos.vz = sp->cam.vz + d->z;
        gte_ldv0(&sp->pos);
        gte_rtps();
        gte_stsxy(&sp->sxy);
        gte_stszotz(&sp->otz);
        ty = sp->sxy;
        tx = ty;
        ty >>= 16;
        tx &= 0xFFFF;
        sp->sy = ty;
        sp->sx = tx;
        if ((u32)(sp->sx + 0x20) < 0x1C1 && sp->sy >= -0x20 && sp->sy < 0x121) {
            if ((u32)(sp->otz - 1) >= 0xFFF) {
                d->flag = DROP_FREE;
            } else {
                w = 0x11F0 / sp->otz;
                h = 0xF60 / sp->otz;
                setlen(p, 9);
                p->c0 = 0x2F000000;
                p->xy0 = sp->sxy;
                p->xy1 = (sp->sy << 16) | ((sp->sx + w) & 0xFFFF);
                p->xy2 = ((sp->sy + h) << 16) | (sp->sx & 0xFFFF);
                p->xy3 = ((sp->sy + h) << 16) | ((sp->sx + w) & 0xFFFF);
                p->uv0 = 0x7CAC00C0;
                p->uv1 = 0x7C00EF;
                p->uv2 = 0x2FC0;
                p->uv3 = 0x2FEF;
                addPrim(&ot[2], p);
                p++;
            }
        }
    }

    D_800EC410_game.prim = p;
    D_800AE9D0_rand1 = sp->seed0;
    D_800AE9D2_rand2 = sp->seed1;
    return 0;
}

void FrozenOcean_SetSnowWind_8013FC18(s16 dx, s16 dz) {
    D_80141B38_snowWind.dx.s = dx;
    D_80141B38_snowWind.dz.s = dz;
}

// ---- Mechanisms -----------------------------------------------------------

// MechanismList fields as Mechanism_HitBreakInit_8013FC2C uses them:
//   state: 0 intact, 1 breaking (90 frames), 2 broken
//   unk6 (counter): state 0: frames touched (RoomObj.contact >= 0; not reset when contact stops), breaks when it exceeds contactLimit; state 1: frames since breaking, state 2 at 0x5B
//   list: [0] nonzero at init = start broken (state 2, model hidden); [1..3] room objects switched to flag mode 1 when broken
//   list[6] (targetEntry): spawn entry whose unkA (Mechanism_Room1DSpinBar speed) this drives: each frame of state 1 it is set to targetEntry - targetEntry * counter / 90 (the formula uses this index itself as the start value), then 0 when broken
s32 Mechanism_HitBreakInit_8013FC2C(MechanismList *self) {
    RoomObj *obj;
    RoomObj *link;
    Mechanism *e;
    s16 tmp;
    s32 i;

    obj = &D_800EC410_game.roomObjs[self->roomObj];

    if (self->list[0] == 0) {
        self->state = HITBREAK_INTACT;
        self->unk6 = 0;
    } else {
        self->state = HITBREAK_BROKEN;
        tmp = obj->model;
        if (tmp >= 0) {
            D_800B4E24_roomModels[tmp].areaMask = 0;
        }

        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

        for (i = 1; i < 4; i++) {
            tmp = self->list[i];
            if (tmp >= 0) {
                link = &D_800EC410_game.roomObjs[tmp];
                link->flags = (link->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            }
        }

        tmp = self->list[6];
        if (tmp >= 0) {
            e = &D_800EC410_game.mechanisms[tmp];
            e->unkA = 0;
        }
    }

    return 0;
}

// Breaking it winds down the linked Mechanism_Room1DSpinBar entry (mechanisms[targetEntry].unkA is the bar's speed) over 90 frames.
// In room 0x1D this entry (4) has targetEntry = 5, the Room1DSpinBar entry; there the machine's panels tumble apart and the
// bar's speed drops 10 -> 5 -> 4 -> 3 (seen in the running game). A letter's text at PAL .bin 0x2A7508 / 0x2A753D reads
// "this machine is moving the Propeller", "destroy this hazardous thing"; it is room 0x1D's letter, message 30 (seen in game).
// MechanismList fields as Mechanism_HitBreakUpdate_8013FD2C uses them:
//   unk6 (counter): state 0: frames touched (RoomObj.contact >= 0; not reset when contact stops), breaks when it exceeds contactLimit; state 1: frames since breaking, state 2 at 0x5B
//   list[6] (targetEntry): spawn entry whose unkA (Mechanism_Room1DSpinBar speed) this drives: each frame of state 1 it is set to targetEntry - targetEntry * counter / 90 (the formula uses this index itself as the start value), then 0 when broken
//   list[7] (contactLimit): frames touched needed: it breaks when counter exceeds this
s32 Mechanism_HitBreakUpdate_8013FD2C(MechanismList *c) {
    RoomObj *obj;
    RoomObj *o2;
    s32 i;
    Mechanism *e;

    obj = &D_800EC410_game.roomObjs[c->roomObj];

    switch (c->state) {
    case HITBREAK_INTACT:
        if (obj->contact >= 0) {
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);

            if (c->list[7] < ++c->unk6) {
                obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
                c->state = HITBREAK_BREAKING;
                c->unk6 = 0;
                Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 3);
                EventCam_Start_8004D3BC(0);
                D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
#ifdef APE_NATIVE
                D_800EC2F8_playerFloorObj = -1;
#else
                D_800EC2F8_playerFloorObj.v = -1;
#endif

                if (obj->model >= 0) {
                    D_800B4E24_roomModels[obj->model].areaMask = 0;
                    Effect_Break_8006AAC0(obj, obj->model, 1);
                }
            }
        } else if (D_800EC410_game.frame % 10 == 0) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            Sound_PlaySEAt_80087AF8(((D_800AE9D0_rand1 >> 8) & 3) + 0xB5, (Vec3u *)obj);
        }
        break;
    case HITBREAK_BREAKING:
        if (++c->unk6 >= 0x5B) {
            c->state = HITBREAK_BROKEN;

            for (i = 1; i < 4; i++) {
                if (c->list[i] >= 0) {
                    o2 = &D_800EC410_game.roomObjs[c->list[i]];
                    o2->flags = (o2->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
                }
            }

            if (c->list[6] >= 0) {
                e = &D_800EC410_game.mechanisms[c->list[6]];
                e->unkA = 0;
            }
        } else {
            for (i = 1; i < 4; i++) {
                if (c->list[i] >= 0) {
                    o2 = &D_800EC410_game.roomObjs[c->list[i]];
                    if (o2->unk2C > 0) {
                        o2->unk2C++;
                    } else {
                        o2->unk2C--;
                    }

                    if (i >= 3) {
                        o2->unk1C++;
                    }
                }
            }

            if (c->list[6] >= 0) {
                e = &D_800EC410_game.mechanisms[c->list[6]];
                e->unkA = c->list[6] - c->list[6] * c->unk6 / 90;
            }
        }
        break;
    case HITBREAK_BROKEN:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_Room1DCountMoveInit_80140048 uses them:
//   state: zeroed at init
//   unk6 (holdTimer): frames left holding at threshold (state 1); state 2 when < 0
//   unk8 (watchEntry): spawn entry whose count the platform's level follows (-1 = none, count 0)
//   unkA (threshold): count at which the level stops and holds; Init writes it into the watched entry's unk6
//   unk12 (level): current level (follows the watched count, clamped to threshold, 0 = rest)
//   unk14 (restY): the room object's y at init; y = restY + levelStepY * level, so the y at level 0 (state 2 decays level to 0)
s32 Mechanism_Room1DCountMoveInit_80140048(Mechanism *self) {
    RoomObj *obj;
    Mechanism *e;
    s32 idx;

    obj = &D_800EC410_game.roomObjs[self->roomObj];
    obj->phase = 0;
    self->state = ROOM1DCOUNTMOVE_FOLLOW;
    self->unk6 = 0;
    self->unk12 = 0;
    D_80141B3C_room1DCountMoveSe = -1;
    self->unk14 = obj->y;
    idx = self->unk8;
    if (idx >= 0) {
        e = &D_800EC410_game.mechanisms[idx];
        e->unk6 = self->unkA;
    }

    return 0;
}

// Mechanism fields as Mechanism_Room1DCountMoveUpdate_801400C4 uses them:
//   state: 0 follow the count, 1 hold at threshold, 2 level decays toward the count / 0
//   unk6 (holdTimer): frames left holding at threshold (state 1); state 2 when < 0
//   unk8 (watchEntry): spawn entry whose count the platform's level follows (-1 = none, count 0)
//   unkA (threshold): count at which the level stops and holds; Init writes it into the watched entry's unk6
//   unkC (holdFrames): frames the platform holds at threshold (loaded into holdTimer)
//   unkE (decayStep): amount level drops per frame in state 2 (and on the first frame the count falls below it)
//   unk10 (levelStepY): y offset per level: y = restY + levelStepY * level (added to y, which grows down; the sign is room data: +1 in room 0x1D, where the platforms go down, seen in the running game)
//   unk12 (level): current level (follows the watched count, clamped to threshold, 0 = rest)
//   unk14 (restY): the room object's y at init; y = restY + levelStepY * level, so the y at level 0 (state 2 decays level to 0)
//   unk16 (carryEntry): spawn entry whose model moves with the platform (-1 = none): that entry's model (its unkC) gets posY = its unk8 + levelStepY * level; Mechanism_Room1DSpinBarInit stores its model's posY in unk8 and its model in unkC, the layout read here; in room 0x1D entry 6 (platform object 33, model 73) carries entry 5, the SpinBar (model 74), and entries 7 / 8 carry nothing (seen in game)
s32 Mechanism_Room1DCountMoveUpdate_801400C4(Mechanism *p) {
    RoomObj *sp;
    Mechanism *ep;
    s32 val;
    s32 idx;
    u16 t;

    val = 0;
    sp = &D_800EC410_game.roomObjs[p->roomObj];

    if (p->unk8 >= 0) {
        ep = &D_800EC410_game.mechanisms[p->unk8];
        val = ep->unk16;
    }

    switch (p->state) {
    case ROOM1DCOUNTMOVE_FOLLOW:
        t = p->unk12;

        if (val < p->unk12) {
            p->state = ROOM1DCOUNTMOVE_RETURN;
            p->unk12 = t - p->unkE;
        } else {
            p->unk12 = val;

            if (val < p->unkA) {
                break;
            }

            p->unk12 = p->unkA;
            p->state = ROOM1DCOUNTMOVE_HELD;
            p->unk6 = p->unkC;
        }
        break;
    case ROOM1DCOUNTMOVE_HELD:
        p->unk6--;
        if (p->unk6 < 0) {
            p->state = ROOM1DCOUNTMOVE_RETURN;
        }
        break;
    case ROOM1DCOUNTMOVE_RETURN:
        p->unk12 -= p->unkE;
        if (p->unk12 < val) {
            p->unk12 = val;

            if (val < p->unkA) {
                p->state = ROOM1DCOUNTMOVE_FOLLOW;
                break;
            }

            p->unk12 = p->unkA;
            p->state = ROOM1DCOUNTMOVE_HELD;
            p->unk6 = p->unkC;
        } else if (p->unk12 < 0) {
            p->unk12 = 0;
            p->state = ROOM1DCOUNTMOVE_FOLLOW;
        }
        break;
    }

    if (p->unk12 > 0) {
        if (D_80141B3C_room1DCountMoveSe < 0) {
            D_80141B3C_room1DCountMoveSe = Sound_PlayLooped_800879B8(1, 0x7F);
        } else {
            Sound_SetSEPosVolume_80087C0C(0x7F, D_80141B3C_room1DCountMoveSe, 0x2000, sp);
        }
    } else if (D_80141B3C_room1DCountMoveSe >= 0) {
        Sound_StopSE_80088144(0x7F, D_80141B3C_room1DCountMoveSe);
        D_80141B3C_room1DCountMoveSe = -1;
    }

    sp->y = p->unk14 + p->unk10 * p->unk12;
    idx = sp->model;
    sp->baseY = p->unk14 + p->unk10 * p->unk12;
    sp->phase = 0;

    if (idx >= 0) {
        D_800B4E24_roomModels[idx].posY = p->unk14 + p->unk10 * p->unk12;
    }

    if (p->unk16 >= 0) {
        ep = &D_800EC410_game.mechanisms[p->unk16];
        idx = ep->unkC;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].posY = ep->unk8 + p->unk10 * p->unk12;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_Room1DSpinBarInit_8014039C uses them:
//   state: 0 spinning, 1 broken
//   unk6 (angle): bar angle (4096 = 360 deg), + speed per frame, wrapped to 0..0x1000
//   unk8 (initY): the model's posY at init; Room1DSpinBar never reads it (Mechanism_Room1DCountMoveUpdate_801400C4 reads an entry's unk8 as the base y of the model it carries)
//   unkA (speed): angle step per frame; 0 = stopped (breaks into debris); wound down by the HitBreak entry
//   unkC (model): index into D_800B4E24_roomModels (the bar's model); < 0 = no update
//   unk14 (loopSEB1): Sound_PlayLooped handle of the SE 0xB1 loop (holds 0 when the bar starts stopped: Init copies speed here first)
//   unk16 (loopSEB2): Sound_PlayLooped handle of the SE 0xB2 loop
s32 Mechanism_Room1DSpinBarInit_8014039C(Mechanism *self) {
    s32 model;
    RoomObj *obj;

    obj = D_800EC410_game.roomObjs + self->roomObj;
    model = self->unkC;
    self->state = ROOM1DSPINBAR_SPIN;
    self->unk6 = 0;

    if (model >= 0) {
        self->unk8 = D_800B4E24_roomModels[model].posY;
    }

    self->unk14 = self->unkA;

    if (self->unkA == 0) {
        self->state = ROOM1DSPINBAR_BROKEN;
        D_800B4E24_roomModels[self->unkC].areaMask = 0;
        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        Camera_SetAllZonesPersistent_8004BD2C(obj);
    } else {
        self->unk14 = Sound_PlayLooped_800879B8(1, 0xB1);
        self->unk16 = Sound_PlayLooped_800879B8(1, 0xB2);
    }

    return 0;
}

// In room 0x1D this is entry 5, which the HitBreak machine (entry 4, targetEntry = 5) winds down when broken
// (seen in game); it is the "Propeller" of the letter text at PAL .bin 0x2A7508, a long
// blade on a hub around the column that slows and breaks apart once the machine breaks (seen in game). Its bar hits Spike through Collision_Set(6, ...).
// Mechanism fields as Mechanism_Room1DSpinBarUpdate_80140484 uses them:
//   unk6 (angle): bar angle (4096 = 360 deg), + speed per frame, wrapped to 0..0x1000
//   unk8 (initY): the model's posY at init; Room1DSpinBar never reads it (Mechanism_Room1DCountMoveUpdate_801400C4 reads an entry's unk8 as the base y of the model it carries)
//   unkA (speed): angle step per frame; 0 = stopped (breaks into debris); wound down by the HitBreak entry
//   unkC (model): index into D_800B4E24_roomModels (the bar's model); < 0 = no update
//   unkE (hitRadius): hit when Spike's perpendicular XZ distance from the bar's line is below this; also the hit shape's radius
//   unk10 (length): bar length: the two debris points are the centre +- (length/2) along the angle; no hit when Spike's foot point is more than length (not length/2) from the centre
//   unk14 (loopSEB1): Sound_PlayLooped handle of the SE 0xB1 loop (holds 0 when the bar starts stopped: Init copies speed here first)
//   unk16 (loopSEB2): Sound_PlayLooped handle of the SE 0xB2 loop
s32 Mechanism_Room1DSpinBarUpdate_80140484(Mechanism *c) {
    SVECTOR v;
    VECTOR w;
    XZ a;
    XZ b;
    RoomObj *obj;
    RoomModel *node;
    CollisionShape *sp;
    s32 dx, dz;
    u32 r;

    if (c->unkC < 0) {
        return 0;
    }

    if (c->state != ROOM1DSPINBAR_SPIN) {
        return 0;
    }

    obj = &D_800EC410_game.roomObjs[c->roomObj];

    if (c->unkA == 0) {
        Sound_StopSE_80088144(0xB1, c->unk14);
        Sound_StopSE_80088144(0xB2, c->unk16);
        Sound_PlaySE_800878D0(0xB3);
        Sound_PlaySE_800878D0(0xB4);
        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        c->state = ROOM1DSPINBAR_BROKEN;
        D_800B4E24_roomModels[c->unkC].areaMask = 0;
        dx = c->unk10 / 2 * rsin(c->unk6) / 4096;
        dz = c->unk10 / 2 * rcos(c->unk6) / 4096;
        v.vx = D_800B4E24_roomModels[c->unkC].posX + dx;
        v.vz = D_800B4E24_roomModels[c->unkC].posZ + dz;
        v.vy = D_800B4E24_roomModels[c->unkC].posY;
        Effect_Break_8006AAC0(&v, c->unkC, 1);
        v.vx = D_800B4E24_roomModels[c->unkC].posX - dx;
        v.vz = D_800B4E24_roomModels[c->unkC].posZ - dz;
        Effect_Break_8006AAC0(&v, c->unkC, 1);
        // Called through a cast where the bytes need it: calls that pass no arguments.
        ((void (*)(void))Camera_SetAllZonesPersistent_8004BD2C)();
        return 0;
    }

    Sound_SetSEPosVolume_80087C0C(0xB1, c->unk14, 0x1800, obj);
    Sound_SetSEPosVolume_80087C0C(0xB2, c->unk16, 0x1800, obj);

    if (c->unkA > 0) {
        obj->unk2C = -0x1000 / c->unkA;
    } else {
        obj->unk2C = 0;
    }

    c->unk6 += c->unkA;
    if (c->unk6 > 0x1000) {
        c->unk6 -= 0x1000;
    } else if (c->unk6 < 0) {
        c->unk6 += 0x1000;
    }

    v.vz = 0;
    v.vx = 0;
    v.vy = c->unk6;
    RotMatrixZYX(&v, D_800B4E24_roomModels[c->unkC].rotOrMtx);
    node = (RoomModel *)((c->unkC * ROOMMODEL_STRIDE) + PTOI(u32, D_800B4E24_roomModels));
    if (node->posY < D_800EC2A0_player.posY - D_800EC2A0_player.height) {
        return 0;
    }

    if (D_800EC2A0_player.posY < node->posY) {
        return 0;
    }

    a.x = node->posX;
    a.z = D_800B4E24_roomModels[c->unkC].posZ;
    b.x = D_800EC2A0_player.posX;
    b.z = D_800EC2A0_player.posZ;
    r = Math_PointToLineXZ_800934D8((Vec2s *)&a, (Vec2s *)&b, -c->unk6, (s32 *)&w);
    if (c->unk10 < r) {
        return 0;
    }

    if (w.vz < c->unkE) {
        v.vy = 0;
        v.vx = D_800EC2A0_player.posX - w.vx;
        v.vz = D_800EC2A0_player.posZ - w.vy;
        VectorNormalSS(&v, &v);
        sp = Collision_AllocShape_80072280();
        if (sp != 0) {
            sp->dir = v;
            sp->x = w.vx;
            sp->y = D_800B4E24_roomModels[c->unkC].posY;
            sp->z = w.vy;
            sp->radius = c->unkE;
            sp->attack = 1;
            sp->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
            Collision_Set_80071EA4(6, sp, 0);
        }
    }

    return 0;
}

s32 Mechanism_CarrierInit_801408E4(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    e->unkE = obj->x;
    e->unk10 = obj->y;
    e->unk12 = obj->z;
    return 0;
}

s32 Mechanism_CarrierUpdate_80140938(Mechanism *e) {
    Mechanism_CarryLinked_80094C4C(e->unk8, (Vec3s *)&D_800EC410_game.roomObjs[e->roomObj], (Vec3s *)&e->unkE);
    return 0;
}
