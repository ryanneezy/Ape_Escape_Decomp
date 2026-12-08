// dexters_island.c: Dexter's Island's room code: its enemies and mechanisms, 0x8013D000-0x801429E0,
// DextersIsland_CameraHook_8013D000 .. Mechanism_EffectColumn_80142810 in address order (87 functions). One of the
// developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs to
// the end of the overlay's code, where the data begins. Every object starts 16-aligned here,
// so only 16 of its function starts could begin an object unseen (16-aligned, no padding before them); the rodata
// order ties 6 of them to the functions before it and the other 10 show nothing either way, so it is one file as
// far as the layout shows. The file name is ours: no string in the overlay names a source file. One setting builds
// the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Ground_GetHeight_80043420
#define DECLARES_Zako_AddHitSphere_8005815C
#define DECLARES_RotMatrixYXZ
#include "ctx.h"
#include "player.h"
#include "zako.h"
#include "game.h"
#include "roomobj.h"
#include "zakoshots.h"
#include "roommodel.h"
#include "sound.h"
#include "camera.h"
#include "collision.h"
#include "effect.h"
#include "matrix.h"
#include "libgte.h"

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);

// Declared as returning s32 and taking radius, attack and collFlags as s32 (the definition returns struct
// CollisionShape * and takes them as s16): the shipped code in this file needs it.
s32 Zako_AddHitSphere_8005815C(Zako *z, s32 radius, s16 px, s16 py, s16 pz, s32 attack, s32 collFlags);

// Declared as taking r as s16 * (Sony's declaration in libgte.h: MATRIX *RotMatrixYXZ(SVECTOR *r, MATRIX *m)): the
// shipped code in this file needs it.
MATRIX *RotMatrixYXZ(s16 *r, MATRIX *m);

#define RAND0() (t = D_800AE9D0_rand1 * 5 + 1, D_800AE9D0_rand1 = t, t >> 8)

#define RAND1() (t = D_800AE9D2_rand2 * 5 + 1, D_800AE9D2_rand2 = t, t >> 8)

#define ABS(x) ((x) < 0 ? -(x) : (x))

typedef struct { u16 x,y,z,pad,x2,y2,z2,pad2,x3,y3,z3; } Scratch;

typedef struct Unk8013D454Sub {
    u16 pt0X;                           // path point 0 x
    u16 unk02;
    u16 pt0Z;                           // path point 0 z
    u16 unk06;
    u16 unk08;
    u16 unk0A;
    u16 unk0C;
    u16 unk0E;
    u16 pt2X;                           // path point 2 x
    u16 unk12;
    u16 pt2Z;                           // path point 2 z
} Unk8013D454Sub;

typedef struct Unk8013 {
    u8 unk00[0x5C];
    s16 animFrame;                      // 0x5C animation frame (Zako.animFrame offset)
    s16 unk5E;
    s16 unk60;
    s16 unk62;
    s16 unk64;
    s16 unk66;
    u8 unk68[0x20];
} Unk8013;

typedef struct {
    u8 pad0[0x14];
    MATRIX *boneMats;                       // 0x14 MATRIX *
    u8 pad18[0xC];
    s32 posX;                           // 0x24 position; also read as x
    s32 posY;                           // 0x28; also read as y
    s32 posZ;                           // 0x2C; also read as z
    u8 pad30[0x2C];
    s16 animFrame;                      // 0x5C animation frame (Zako.animFrame offset)
    u8 pad5E[0x2];
    s16 unk60;
    s16 unk62;
    s16 unk64;
    s16 unk66;
    u8 pad68[0x8];
    s16 velX;                           // 0x70 velocity; UpdateDebris adds 7 to velY per frame
    s16 velY;                           // 0x72
    s16 velZ;                           // 0x74
    s16 spinX;                          // 0x76 added to rotX..Z per frame (mod 0x1000)
    s16 spinY;                          // 0x78
    s16 spinZ;                          // 0x7A
    s16 rotX;                           // 0x7C rotation angles (RotMatrixYXZ)
    s16 rotY;                           // 0x7E
    s16 rotZ;                           // 0x80
    u8 owner;                           // 0x82 slot of the zako that burst
    u8 life;                            // 0x83 frames left (0x3C); 0 = not drawn
} Type71ScatterDebrisDeb;

typedef struct {
    u8 pad0[0x228];
    Mechanism *entries;
} Context;

typedef struct UnkArg1 {
    s16 rangeX;                         // x half-range around baseX
    s16 rangeZ;                         // z half-range around baseZ
} UnkArg1;

typedef struct {
    short field0;
    short state;
    short field4;
    short counter;
    short field8;
    short limit;
} CounterState;

typedef struct ScratchVec {
    u8 unk0[0x10]; // 0x00
    s16 vx; // 0x10
    s16 vy; // 0x12
    s16 vz; // 0x14
} ScratchVec;

void ZakoAI_Type57_Room19UpdateDebris_8013DE2C(void);
void ZakoAI_Type71_UpdateDebris_8013FAB8(void);
void ZakoAI_Type28_UpdateShots_80140CAC(void);
s32 Mechanism_PlayerNearBase_801426D4(RoomObj *obj, UnkArg1 *range);

// ---- Dexters Island -------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_80142A60_type71CamFlag = 0;
extern Zako D_800E6E94_zako5;
extern u32 D_80142CA0_type15BodyShape[];
extern SVECTOR D_80142CD8_type15Target;
ZakoType57Debris D_80142CE0_type57Debris[20];
s32 D_8014389C_childrenAway;
extern s32 D_80143898_childrenCleared;
extern CollisionShape D_80143780_bodyBoxes[];
s32 D_801438A0_nextBodyBox;
Type71ScatterDebrisDeb D_801438B0_type71Debris[16];
SVECTOR D_801438A8_type71Target;
ChunkParams D_80142A64_shatterChunks[1] = { { 20, 63, 31, 157, 0x3FE0, 8, 538968273 } };
extern ShotModel D_80144190_type28ShotModel[];
extern ZakoType28Shot D_801440F0_type28Shots[];

void DextersIsland_CameraHook_8013D000(s32 actor) {
    #ifdef APE_NATIVE
    Scratch* s = (Scratch*)(uintptr_t)psx_scratchpad;
    #else
    Scratch* s = (Scratch*)0x1F800000;
    #endif
    s32 height;
    s->x3 = D_800EC2A0_player.posX;
    s->y3 = D_800EC2A0_player.posY;
    s->z3 = D_800EC2A0_player.posZ;
    height = D_800EC2A0_player.moveY;
    s->x2 = s->x3 - 0x100;
    s->y2 = s->y3 - (height + 0x60);
    s->z2 = s->z3;
    s->x = s->x3 + 0x100;
    s->y = s->y3 - (height * 4 + 0x60);
    s->z = s->z3;
    Camera_EaseAt_80047578((CameraActor *)actor,3,3,3);
    Camera_EaseEye_80047484((CameraActor *)actor,3,3,3);
}

// ---- Zako type 0x71 -------------------------------------------------------

void ZakoAI_Type71_ClearCamFlag_8013D0A0(void) {
    D_80142A60_type71CamFlag = 0;
}

void ZakoAI_Type71_SetCamFlag_8013D0AC(void) {
    D_80142A60_type71CamFlag = 1;
}

// identical to ZakoAI_Type71_ClearCamFlag_8013D0A0
void ZakoAI_Type71_ClearCamFlag_8013D0BC(void) {
    D_80142A60_type71CamFlag = 0;
}

// ---- Dexters Island -------------------------------------------------------

// D_800AF220_camMotionHooks[13] (062800 also has a function at 0x8013D0C8). This one belongs with ZakoAI_Type71 because it reads the D_80142A60_type71CamFlag flag that Type71 sets. While that flag is set and zako slot 5 (D_800E6E94_zako5) is active it follows slot 5's posY. Slot 5 holds the type 0x30 rider, which rises with the type 0x71 machine (room 0x1B) (seen in game).
void DextersIsland_CameraFixedXZ_8013D0C8(CameraActor *cam) {
    s16 rel[3];
    Zako *p;
    s32 temp;
    s32 val;
    s32 base;
    s32 val2;

    p = &D_800E6E94_zako5;

    #ifdef APE_NATIVE
    ((ScratchVec *)(uintptr_t)psx_scratchpad)->vx = D_800EC2A0_player.posX;
    #else
    ((ScratchVec *)0x1F800000)->vx = D_800EC2A0_player.posX;
    #endif
    #ifdef APE_NATIVE
    ((ScratchVec *)(uintptr_t)psx_scratchpad)->vy = D_800EC2A0_player.posY;
    #else
    ((ScratchVec *)0x1F800000)->vy = D_800EC2A0_player.posY;
    #endif
    #ifdef APE_NATIVE
    ((ScratchVec *)(uintptr_t)psx_scratchpad)->vz = D_800EC2A0_player.posZ;
    #else
    ((ScratchVec *)0x1F800000)->vz = D_800EC2A0_player.posZ;
    #endif
    rel[0] = D_800EC2A0_player.posX - 0x4C4;
    rel[1] = D_800EC2A0_player.posY + 0x10D6;
    rel[2] = D_800EC2A0_player.posZ - 0xA4F;

    VectorNormalSS((SVECTOR *)rel, (SVECTOR *)rel);

    cam->at.vy = (cam->at.vy * 7 + (cam->eye.vy + (rel[1] + 0xA3E) / 2)) / 8;

    if (((p->flags.w >> 4) & 1) && (D_80142A60_type71CamFlag != 0)) {
        temp = cam->eye.vy * 3 - 0x320;
        cam->eye.vy = (temp + p->posY) / 4;
        if (cam->eye.vy < -0x1156) {
            cam->eye.vy = -0x1156;
        }

        val = cam->at.vy;
        base = p->posY;
        if (base - 0x80 < val) {
            val2 = val - 0x80;
            cam->at.vy = (val2 + base) / 2;
        }

        if (cam->at.vy < -0x1256) {
            cam->at.vy = -0x1256;
        }
    } else {
        cam->eye.vy = (cam->eye.vy * 3 - 0x1156) / 4;
    }

    cam->eye.vx = 0x4C4;
    cam->eye.vz = 0xA4F;
    cam->at.vx = (u16)cam->eye.vx + (rel[0] - 0x7C2) / 2;
    cam->at.vz = (u16)cam->eye.vz + (rel[2] + 0x98B) / 2;
}

// ---- Zako type 0x29 -------------------------------------------------------

s16 ZakoAI_Type29_AnimSineSpeed_8013D2B8(Zako *z, s16 hi, s16 lo) {
    u16 *frames;
    s32 range;
    s32 base;
    s32 phase;

    frames = (u16 *)(z->anim * 4 + PTOI(s32, z->animTable));
    range = frames[1];
    base = frames[0];
    range -= base;
    phase = (((z->animFrame - base + 0x1A) % range) << 12) / range + 0xC00;
    return ((rsin((s16)(phase % 0x1000)) * (hi - lo)) >> 13) + (hi + lo) / 2;
}

void ZakoAI_Type29_SetRidePoint_8013D3D0(Zako *z) {
    D_800E7860_zakoGen.rideY = z->rootTrans[1] - 0xAA;
    D_800E7860_zakoGen.rideX = z->posX;
    D_800E7860_zakoGen.rideZ = z->posZ;
}

s32 ZakoAI_Type29_IsSpikeAboard_8013D3FC(Zako *z) {
    s32 ret;
    s32 limit;

    ret = 0;
    limit = D_800EC2C8_playerPosY + 0xAA;
    if ((z->rootTrans[1] - limit) < 0x32U) {
        ret = Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, 0xC8) == 0;
    }

    return ret;
}

void ZakoAI_Type29_FaceAlongPath_8013D454(Zako *z) {
    Unk8013D454Sub *sub = (Unk8013D454Sub *)z->path;

    Obj_TurnToward_8005687C(z, sub->pt2X - sub->pt0X, sub->pt2Z - sub->pt0Z, 0, z->turnSpeed);
}

void ZakoAI_Type29_Restart_8013D4A8(Zako *z) {
    z->pathIdx = 2;
    z->turnLeft = 0;
    z->state = ZAKO_T29_STATE_TO_STOP;
}

// A path-following carrier. Like 030000's Type 0x0B it writes a ride point to D_800E7860_zakoGen, but at its own x/z and rootTrans y - 0xAA (Type 0x0B's is 150 behind it, y - 0xB4). It waits for the ZAKO generator trigger D_800E78A2_zakoGenTrigger (set by Zako_TriggerGenerator; callers include Mechanism_GeneratorTriggerUpdate), stops on reaching path point 2 (pathIdx then 3) until Spike is aboard, then follows the path to its last point and heads back to point 2.
void ZakoAI_Type29_Update_8013D4BC(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->turnSpeed = 0x16;
        obj->collFlags = -0x4000;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->pathIdx = 0;
        obj->radius = 0;
        obj->attack = 0;

        if (obj->pathLen != 0) {
            Zako_WarpToPathPoint_80058658(PTOI(int, obj), 0);
            Zako_FacePathPoint_8005868C(obj, 1);
            obj->homeY = obj->posY -= 0x64;
        }

        obj->state = ZAKO_T29_STATE_WAIT_TRIGGER;
        obj->flags.w &= ~ZAKO_FLAG_PATH_BACK;
        D_800EC410_game.roomObjs[obj->roomObj].sizeX = 0xFA;
        D_800EC410_game.roomObjs[obj->roomObj].sizeZ = 0xFA;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    switch (obj->state) {
    case ZAKO_T29_STATE_WAIT_TRIGGER:
        if (D_800E78A2_zakoGenTrigger == 1) {
            obj->state = ZAKO_T29_STATE_TO_STOP;
            Obj_Countdown_800558AC(obj, 0x28);
        }
        break;
    case ZAKO_T29_STATE_TO_STOP:
        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            if (Zako_FollowPath_800585F0(obj, ZakoAI_Type29_AnimSineSpeed_8013D2B8(obj, 0x34, 8), 0, 0) != 0 && obj->pathIdx == 3) {
                obj->state = ZAKO_T29_STATE_WAIT_RIDER;
                ZakoAI_Type29_FaceAlongPath_8013D454(obj);
            }

            Obj_ApplyVelocity_80055510(obj);
        }
        break;
    case ZAKO_T29_STATE_WAIT_RIDER:
        if (ZakoAI_Type29_IsSpikeAboard_8013D3FC(obj) != 0) {
            obj->state = ZAKO_T29_STATE_BOARDED;
            Obj_Countdown_800558AC(obj, 0x1E);
        }
        break;
    case ZAKO_T29_STATE_BOARDED:
        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            obj->state = ZAKO_T29_STATE_CARRY;
        }
        break;
    case ZAKO_T29_STATE_CARRY:
        Zako_FollowPath_800585F0(obj, ZakoAI_Type29_AnimSineSpeed_8013D2B8(obj, 0x34, 8), 0, 0);

        if (obj->pathIdx == 0) {
            ZakoAI_Type29_Restart_8013D4A8(obj);
        }

        Obj_ApplyVelocity_80055510(obj);
        break;
    }

    ZakoAI_Type29_SetRidePoint_8013D3D0(obj);
}

// ---- Zako type 0x15 -------------------------------------------------------

void ZakoAI_Type15_AddBodyBox_8013D72C(Zako *obj) {
    CollisionShape *effect = ((CollisionShape *)&D_80142CA0_type15BodyShape);
    s32 dz = obj->dir.vz;
    s32 dx = obj->dir.vx;

    effect->x = obj->posX + ((dx * 25) >> 6);
    effect->y = obj->posY;
    effect->z = obj->posZ + ((dz * 25) >> 6);
    effect->attack = 0;
    effect->flags = -0x4000;
    effect->radius = 700;
    effect->height = 1436;
    Collision_Set_80071EA4(4, effect, (CollisionOwner *)obj);

    D_80142CD8_type15Target.vx = effect->x;
    D_80142CD8_type15Target.vy = effect->y - 718;
    D_80142CD8_type15Target.vz = effect->z;
    Target_Add_8007CDE8(&D_80142CD8_type15Target);
}

void ZakoAI_Type15_CheckSpikeHit_8013D7FC(Zako *z) {
    if ((((CollisionShape *)&D_80142CA0_type15BodyShape)->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        Collision_Remove_80072078((CollisionShape *)&D_80142CA0_type15BodyShape);
        Target_Remove_8007CE24(&D_80142CD8_type15Target);
        z->state = ZAKO_T15_STATE_OPENING;
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
        Sound_PlaySE_800878D0(0xAC);
        Sound_PlaySE_800878D0(0xAD);
        Sound_FreeLoopSlot_800881F8(z->loopSE);
    }
}

// A large collision box (radius 700, height 1436) with a slingshot target. A hit (contact kind 0xB on the box) opens it; after the opening anim it stays open for 240 frames and then closes once Spike is not within 0x600 (x/z). Loop SE 0x70B5 plays while it is closed.
void ZakoAI_Type15_Update_8013D884(Zako *z) {
    u16 frame;

    if (!((z->flags.w >> 3) & 1)) {
        z->radius = 1;
        z->height = -0x64;
        z->size = 0x19;
        z->shadowSize = 0;
        z->flags.w = (z->flags.w & ~ZAKO_FLAG_HITTABLE) | ZAKO_FLAG_WIDE_CULL;
        Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
        Zako_FacePathPoint_8005868C(z, 1);
        ZakoAI_Type15_AddBodyBox_8013D72C(z);
        z->loopSE = Sound_AddLoopEntry_8008850C(0x70B5, 0x1F40, D_80142CA0_type15BodyShape);
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    switch (z->state) {
    case ZAKO_T15_STATE_CLOSED:
        ZakoAI_Type15_CheckSpikeHit_8013D7FC(z);
        break;
    case ZAKO_T15_STATE_OPENING:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T15_STATE_OPEN;
            z->anim = 2;
            z->animFrame = z->animTable[2].start;
            Obj_Countdown_800558AC(z, 0xF0);
        }
        break;
    case ZAKO_T15_STATE_OPEN:
        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Player_WithinXZ_80057114(D_80142CA0_type15BodyShape[0], D_80142CA0_type15BodyShape[2], 0x600) == 0) {
                z->state = ZAKO_T15_STATE_CLOSING;
                z->anim = 1;
                z->animFrame = z->animTable[1].end - 2;
                ZakoAI_Type15_AddBodyBox_8013D72C(z);
                Sound_PlaySE_800878D0(0xAD);
            }
        }
        break;
    case ZAKO_T15_STATE_CLOSING:
        frame = z->animFrame - 2;
        z->animFrame = frame;

        if (z->animTable[z->anim].start >= frame) {
            z->state = ZAKO_T15_STATE_CLOSED;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            z->loopSE = Sound_AddLoopEntry_8008850C(0x70B5, 0x1F40, D_80142CA0_type15BodyShape);
        }
        break;
    }
}

// ---- Zako type 0x57 -------------------------------------------------------

// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type57_InitDebris_8013DA9C(void) {
    s32 v;
    s32 i;
    s32 scale;
    s32 mode;

    if (Zako_AddFrameHook_800575A8(ZakoAI_Type57_Room19UpdateDebris_8013DE2C) == 1) {
        i = 0;
        scale = 0x1000;
        mode = 3;
        do {
            Unk8013 *p = &((Unk8013 *)&D_80142CE0_type57Debris)[i];
            v = (i & 1) + 0xA1;
            Zako_SetTypeModel_80052058((Zako *)p, v);
            Zako_GetAnimTable_800520C8((Zako *)p, v);
            p->animFrame = 0;
            p->unk62 = 0;
            p->unk60 = 0;
            p->unk64 = scale;
            p->unk66 = mode;
            i++;
        } while (i < 0x14);
    }
}

void ZakoAI_Type57_ScatterDebris_8013DB44(Zako *obj) {
    ZakoType57Debris *p;
    s32 i;
    s32 a;
    u16 t;

    for (i = 0; i < 20; i++) {
        p = &D_80142CE0_type57Debris[i];
        p->posX = obj->posX + RAND1() - 0x80;
        p->posY = obj->posY - RAND1();
        p->posZ = obj->posZ + RAND1() - 0x80;
        a = RAND0() - 0x80;
        p->velX = a / 4 + ((obj->dir.vx * 5) >> 11);
        p->velZ = (RAND0() - 0x80) / 4 + ((obj->dir.vz * 5) >> 11);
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

// Other code than Trick Castle's ZakoAI_Type57_UpdateDebris (from the code: each piece bounces on its floorY, its velY
// halved and reversed). Room 0x19 places this overlay's 0x57.
void ZakoAI_Type57_Room19UpdateDebris_8013DE2C(void) {
    VECTOR scale;
    SVECTOR pos;
    ZakoType57Debris *e;
    s32 i;
    s16 w;

    for (i = 0; i < 20; i++) {
        if (D_80142CE0_type57Debris[i].life != 0) {
            D_80142CE0_type57Debris[i].life--;
            D_80142CE0_type57Debris[i].posX = D_80142CE0_type57Debris[i].posX + D_80142CE0_type57Debris[i].velX;
            D_80142CE0_type57Debris[i].posY = D_80142CE0_type57Debris[i].posY + D_80142CE0_type57Debris[i].velY;
            D_80142CE0_type57Debris[i].posZ = D_80142CE0_type57Debris[i].posZ + D_80142CE0_type57Debris[i].velZ;
            D_80142CE0_type57Debris[i].velY = D_80142CE0_type57Debris[i].velY + 7;

            if (D_80142CE0_type57Debris[i].posY > D_80142CE0_type57Debris[i].floorY) {
                D_80142CE0_type57Debris[i].posY = D_80142CE0_type57Debris[i].floorY;
                D_80142CE0_type57Debris[i].velY = -(D_80142CE0_type57Debris[i].velY / 2);
                pos.vx = D_80142CE0_type57Debris[i].posX;
                pos.vy = D_80142CE0_type57Debris[i].posY;
                pos.vz = D_80142CE0_type57Debris[i].posZ;
            }

            D_80142CE0_type57Debris[i].rotX = (D_80142CE0_type57Debris[i].rotX + D_80142CE0_type57Debris[i].spinX) % 4096;
            D_80142CE0_type57Debris[i].rotY = (D_80142CE0_type57Debris[i].rotY + D_80142CE0_type57Debris[i].spinY) % 4096;
            D_80142CE0_type57Debris[i].rotZ = (D_80142CE0_type57Debris[i].rotZ + D_80142CE0_type57Debris[i].spinZ) % 4096;
            e = &D_80142CE0_type57Debris[i];
            if (Obj_IsOffscreen_80051430((VECTOR *)&e->posX, 0, 0) == 0) {
                RotMatrixYXZ(&e->rotX, e->boneMats);
                w = e->scale;
                scale.vz = w;
                scale.vy = w;
                scale.vx = w;
                ScaleMatrix(e->boneMats, &scale);
                Model_PoseBones_800157A0((SkinnedModel *)e, 3);
                Model_ProjectVerts_80016A80((SkinnedModel *)e);
                Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (SkinnedModel *)e);
            }
        }
    }
}

void ZakoAI_Type57_Sway_8013E02C(Zako *z, s16 speed, s32 amp, s32 vertical) {
    s32 prev;
    s32 delta;

    prev = (rsin(z->orbitAngle) * amp) >> 0xC;
    Zako_StepOrbitAngle_80055A08(z, speed);

    if (vertical == 0) {
        delta = ((rsin(z->orbitAngle) * amp) >> 0xC) - prev;
        z->velX = z->velX + ((z->dir.vz * delta) >> 0xC);
        z->velZ = z->velZ - ((z->dir.vx * delta) >> 0xC);
    } else {
        z->velY = (rsin(z->orbitAngle) * amp) >> 0xC;
    }
}

void ZakoAI_Type57_Explode_8013E11C(Zako *z) {
    Zako_SpawnEffect_80057524(z, EFFECT_PUFF_LARGE, 0, 0x80, 0);
    ZakoAI_Type57_ScatterDebris_8013DB44(z);
    Obj_PlaySE_80055424(z, 0x4D);
    D_800E7860_zakoGen.live--;
    Zako_Kill_80051EB8(z, 0);

    if (z->loopSE != -1) {
        Sound_FreeLoopSlot_800881F8(z->loopSE);
    }
}

void ZakoAI_Type57_AddHitSphere_8013E19C(Zako *z) {
    s32 hitFlags;

    hitFlags = 0;

    if (z->unkDD != 0) {
        hitFlags = 0xA00;
    }

    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xC8, z->rootTrans[0], z->rootTrans[1], z->rootTrans[2], hitFlags | 1, 0x201);
}

// Drops in 0x7D0 above path point 0 and follows the path; its end point breaks it into 20 debris pieces (models 0xA1/0xA2).
// Each type-0x57 zako picks unkDD at random: 0 lands at once and shakes the camera whenever its animFrame is 0;
// 1 hits the ground 5 times (bouncing back up after the first 4, camera shake on each), then starts loop SE 0x707C.
void ZakoAI_Type57_Update_8013E200(Zako *z) {
    s16 groundY;
    s32 hitFlags;
    s32 height;
    s32 state;
    s32 mode;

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
        z->velX = (z->dir.vx * 0x31) >> 12;
        z->velZ = (z->dir.vz * 0x31) >> 12;
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        z->unkDD = (D_800AE9D0_rand1 >> 8) & 1;
        z->loopSE = -1;
        ((void (*)(Zako *))ZakoAI_Type57_InitDebris_8013DA9C)(z);
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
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
        Obj_PlaySE_80055424(z, 0xAF);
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
            mode = z->unkDD;
            z->unk8F = z->unk8F + 1;

            switch (mode) {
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
                Obj_PlaySE_80055424(z, 0xAF);
                Zako_ShakeCamera_800553EC(z, CAMERA_SHAKE_SMALL);

                if (z->unk8F == 5) {
                    z->velZ = 0;
                    z->velY = 0;
                    z->velX = 0;
                    z->state = ZAKO_T57_STATE_FOLLOW_PATH;
                    z->anim = mode;
                    z->animFrame = z->animTable[1].start;
                    z->loopSE = Sound_AddLoopEntry_8008850C(0x707C, 0x1000, &z->posX);
                } else {
                    z->velY = -z->velY / 2;
                }

                hitFlags = 0xA00;
                break;
            }
        }

        Zako_AddHitSphereNear_80058240(z, 0xC8, z->rootTrans[0], z->rootTrans[1], z->rootTrans[2], hitFlags | 1, 0x201);
        break;
    case ZAKO_T57_STATE_FOLLOW_PATH:
        Zako_FollowPath_800585F0(z, 0x31, 0, 1);

        if (Zako_IsNearPathPoint_8005848C(z, (Vec3i *)&z->posX, 0xC8, (u8)(z->pathLen - 1)) != 0) {
            ZakoAI_Type57_Explode_8013E11C(z);
        } else {
            if (z->unkDD == 0) {
                ZakoAI_Type57_Sway_8013E02C(z, 0x10, 0xC8, 0);
            }

            Obj_ApplyVelocity_80055510(z);
        }

        if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
            Obj_Countdown_800558AC(z, 0xA);
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type57_AddHitSphere_8013E19C(z);
        }
        break;
    }
}

// ---- Zako type 0x27 -------------------------------------------------------

// Called through a cast where the bytes need it: unprototyped calls (no argument conversions).
void ZakoAI_Type27_StopLoopSE_8013E5FC(Zako *z) {
    Sound_FreeLoopSlot_800881F8(z->loopSE);
}

void ZakoAI_Type27_Die_8013E620(Zako *z) {
    ((int (*)())ZakoAI_Type27_StopLoopSE_8013E5FC)();
    Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
    Obj_PlaySE_80055424(z, 0x5F);
    Zako_Kill_80051EB8(z, 1);
}

void ZakoAI_Type27_CheckSpikeHit_8013E670(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        ((void (*)(void))Zako_TakeHit_80052600)();
        Zako_PlayHitEffect_80052884(z);
        ZakoAI_Type27_StopLoopSE_8013E5FC(z);
    }
}

void ZakoAI_Type27_Update_8013E6BC(Zako *a) {

    if (((a->flags.w >> 3) & 1) == 0) {
        a->shadowSize = 0x32;
        a->turnSpeed = 0x7D;
        a->attack = 1;
        a->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        a->size = 4;
        a->height = 0x64;
        a->orbitAngle = 0;
        a->drops = 0;
        a->flags.w &= ~ZAKO_FLAG_HITTABLE;
        a->loopSE = Sound_AddLoopEntry_8008850C(0x70BA, 0x600, &a->posX);
        Zako_InitOrbit_80055F3C(a, 0x32);
        a->anim = 0;
        a->animFrame = a->animTable[0].start;
        a->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(a, a->radius);

    switch (a->state) {
    case ZAKO_T27_STATE_CIRCLE:
        Zako_OrbitHome_80055E8C(a, 0x32);
        a->velY = 0;
        Obj_ApplyVelocity_80055510(a);

        if (a->homeY < D_800EC2A0_player.posY && D_800EC2A0_player.posY - a->homeY < 0x800) {
            if (Zako_GetGroundY_80056C78(a, 0, 0, 0) >= D_800EC2A0_player.posY) {
                if (Zako_SeesPlayer_800567D8(a, 0x168, -0x1000, 0x400) != 0) {
                    a->state = ZAKO_T27_STATE_CHASE;
                    a->turnSpeed = 0x71;
                    D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
                    Obj_Countdown_800558AC(a, ((u32)(((D_800AE9D2_rand2 & 0xFFFF) >> 8) * 5) >> 6) + 0x28);
                }
            }
        }
        break;
    case ZAKO_T27_STATE_CHASE: {
        s32 d;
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

        if (Zako_PopHitResult_8005830C(a, 0) == CONTACT_ATTACK_LANDED) {
            ZakoAI_Type27_Die_8013E620(a);
            return;
        }

        a->hit[0] = Zako_AddHitSphereNear_80058240(a, 0x32, a->posX, a->posY, a->posZ, a->attack, a->collFlags);

        if (Zako_GetGroundY_80056C78(a, 0, 0, 0) < a->posY) {
            a->state = ZAKO_T27_STATE_RETURN;
        }

        if (Obj_Countdown_800558AC(a, -1) == 0) {
            a->state = ZAKO_T27_STATE_RETURN;
        }
        break;
    }
    case ZAKO_T27_STATE_RETURN: {
        s32 d;
        Obj_TurnToward_8005687C(a, a->homeX - a->posX, a->homeZ - a->posZ, 0, a->turnSpeed);
        Zako_SetForwardVel_80056220(a, 0x12);
        a->orbitAngle = (a->orbitAngle + 0xAA) % 0x1000;
        d = (a->homeY - a->posY) >> 2;
        if (ABS(d) > 0x14) {
            d = (d > 0) ? 0x14 : -0x14;
        }

        a->velY = d + ((rsin(a->orbitAngle) * 30) >> 12);
        Obj_ApplyVelocity_80055510(a);

        if (Math_InSquareXZ_80056E9C(a->homeX - a->posX, a->homeZ - a->posZ, a->areaRadius) != 0) {
            if (ABS(a->homeY - a->posY) < 0x14) {
                a->orbitAngle = (Math_AngleXZ_80046360(a->posX - a->homeX, a->posZ - a->homeZ) + 0x1400) % 0x1000;
                a->state = ZAKO_T27_STATE_CIRCLE;
                a->velY = 0;
                a->turnSpeed = 0x7D;
                a->posY = a->homeY;
            }
        }
        break;
    }
    }

    ZakoAI_Type27_CheckSpikeHit_8013E670(a);
}

// ---- Zako types 0x2C, 0x70 ------------------------------------------------

void ZakoAI_Type2C_70_SpawnBodyEffects_8013EB6C(Zako *z) {
    Vec3s pos;
    Vec3s *base;
    s32 i;
    s32 angle;
    s32 radius;

    base = (Vec3s *)z->attach0;
    i = 8;
    do {
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        angle = ((D_800AE9D0_rand1 >> 8) << 12) / 255;
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        radius = (D_800AE9D0_rand1 >> 10) + 180;
        pos.x = base->x + ((rcos(angle) * radius) >> 12);
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        pos.y = base->y - ((D_800AE9D0_rand1 >> 8) * 7);
        pos.z = base->z + ((rsin(angle) * radius) >> 12);
        i--;
        Effect_Spawn_80069918(0x2B, &pos);
    } while (i > 0);
}

// ---- Dexters Island -------------------------------------------------------

void DextersIsland_DrawShadow_8013EC9C(Vec3i *pos, s32 size) {
    s16 groundY;
    groundY = Ground_GetHeight_80043420(pos->x, pos->y, pos->z);
    // Called through a cast where the bytes need it: calls that pass s32 where it takes s16.
    #ifdef APE_NATIVE
    ((void (*)(Vec3i *, s32, s32, s32))Shadow_Draw_8001F624)(pos, groundY, size, *(s32 *)((uintptr_t)psx_scratchpad + 0x3FC));
    #else
    ((void (*)(Vec3i *, s32, s32, s32))Shadow_Draw_8001F624)(pos, groundY, size, *(s32 *)0x1F8003FC);
    #endif
}

// ---- Zako types 0x2C, 0x70 ------------------------------------------------

void ZakoAI_Type2C_70_UpdateBody_8013ECF8(Zako *z) {
    Vec3i center;
    Vec3s *pos;
    CollisionShape *out;
    s32 cur;
    s32 start;

    pos = (Vec3s *)z->attach0;
    out = (CollisionShape *)z->hit[0];
    out->x = pos->x;
    out->y = pos->y + 0x19;
    out->z = pos->z;
    if (z->state == ZAKO_T2C_70_STATE_ATTACK && !((z->flags.w >> 2) & 1)) {
        start = z->animTable[z->anim].start;
        cur = z->animFrame;
        if (start + 0x10 < cur && cur < start + 0x16) {
            Zako_AddHitSphere_8005815C(z, 0xC8, pos->x, pos->y, pos->z, 1, 0x203);
        }
    }

    DextersIsland_DrawShadow_8013EC9C((Vec3i *)out, 0xB4);

    if (D_800E78A5_zakoAreaDisp >= 2) {
        center.x = out->x;
        center.y = out->y;
        center.z = out->z;
        Zako_DebugDrawBox_800590EC((VECTOR *)&center, out->radius, out->height);
    }
}

s32 ZakoAI_Type2C_70_CheckSpikeHit_8013EE1C(Zako *z) {
    SVECTOR pos;
    CollisionShape *box;

    box = (CollisionShape *)z->hit[0];

    if (z->hitFlash != 0) {
        return 0;
    }

    if ((box->contact >> 0x1C) != CONTACT_HIT_BY_ATTACK) {
        return 0;
    }

    Obj_TurnToward_8005687C(z, (D_800EC2A0_player.posX - z->posX), (D_800EC2A0_player.posZ - z->posZ), 0, 0x1000);

    if (Zako_TakeDamage_800525C0(z, Collision_GetShape_800721D0((u16) box->contact & CONTACT_NODE_MASK)) != 0) {
        if (z->type == 0x2C) {
            z->state = ZAKO_T2C_70_STATE_DEFEATED;
        } else {
            z->state = ZAKO_T2C_70_STATE_KNOCKED_UP;
            z->anim = 2;
            z->animFrame = z->animTable[2].start;
            z->life = 4;
            z->velY = -0xA0;
            D_8014389C_childrenAway += 1;
            if (D_8014389C_childrenAway == 4) {
                D_80143898_childrenCleared = 1;
            }
        }
    } else {
        z->state = ZAKO_T2C_70_STATE_HIT;
        z->anim = 3;
        z->animFrame = z->animTable[3].start;
    }

    pos.vx = box->x;
    pos.vy = box->y;
    pos.vz = box->z;
    Effect_Hit_8006B42C(PTOI(s32, &pos));
    Obj_PlaySE_80055424(z, 0x15);
    Obj_PlaySE_80055424(z, 0xB8);
    z->hitFlash = 0x14;
    // falls off the end with no return value; Update tests the result
}

// ---- Dexters Island -------------------------------------------------------

void DextersIsland_AddBodyBox_8013EF98(Zako *actor, s32 idx) {
    CollisionShape *e;

    e = &D_80143780_bodyBoxes[idx];
    e->x = actor->posX;
    e->y = actor->posY;
    e->z = actor->posZ;
    e->flags = -0x4000;
    e->radius = 0x96;
    e->attack = 0;
    e->height = 0xFA;
    actor->hit[0] = PTOI(s32, e);
    Collision_Set_80071EA4(4, e, (CollisionOwner *)actor);
}

// ---- Zako types 0x2C, 0x70 ------------------------------------------------

void ZakoAI_Type2C_70_RandomizeFacing_8013F010(Zako *actor)
{
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    actor->heading = (((D_800AE9D0_rand1 >> 8) * 4096) / 255) % 4096;
    actor->dir.vx = rcos(actor->heading);
    actor->dir.vz = rsin(actor->heading);
    actor->animFrame = actor->animTable[actor->anim].start +
        (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) *
         (actor->animTable[actor->anim].end - actor->animTable[actor->anim].start)) / 255;
}

// type 0x70 tests its parent's life, type 0x2C its own
void ZakoAI_Type2C_70_RemoveBodyOnDeath_8013F138(Zako *z) {
    Zako *parent;
    u8 type;

    parent = &D_800E6A20_zako[z->parent];
    type = z->type;
    if (((type == 0x70) && (parent->life == 0)) || ((type == 0x2C) && (z->life == 0))) {
        Collision_Remove_80072078((void *)z->hit[0]);
        Target_Remove_8007CE24((void *)z->attach0);
    }
}

void ZakoAI_Type2C_70_Init_8013F1D0(Zako *z) {
    z->turnSpeed = 0x16;
    z->height = -0xAF0;
    z->homeY = z->homeY - 0x28A;
    z->shadowSize = 0;
    z->velY = 0;

    if (z->type == 0x2C) {
        z->life = 0xC;
        z->size = 0xF;
        z->state = ZAKO_T2C_70_STATE_WAIT;
        z->posY = z->homeY;
    } else {
        z->life = 4;
        z->size = 0;
        z->state = ZAKO_T2C_70_STATE_WAIT_PARENT_RAISED;
        z->posY = z->homeY - 0xC30;
    }

    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w = z->flags.w | ZAKO_FLAG_HAS_ATTACH;
    z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 0xB, -1));
    DextersIsland_AddBodyBox_8013EF98(z, D_801438A0_nextBodyBox);
    D_801438A0_nextBodyBox += 1;
    Target_Add_8007CDE8((SVECTOR *)z->attach0);
    ZakoAI_Type2C_70_RandomizeFacing_8013F010(z);
    z->scaleX = 0;
}

// Shared by types 0x2C and 0x70. The four type-0x70 children of Type 0x71 drop in from above (each after a random delay) once their parent has risen away. A hit that takes a child's life knocks it back up (life reset to 4; other hits only play the hit anim), and when all four are knocked away (D_8014389C_childrenAway back to 4) D_80143898_childrenCleared brings the parent down. Type 0x2C is a stand-alone variant with life 0xC that signals mechanism entry 2 (Mechanism_Signal(12, 2, 0)) at the end of its death rise.
void ZakoAI_Type2C_70_Update_8013F2CC(Zako *a) {
    if(!((a->flags.w>>3)&1)) {
        ZakoAI_Type2C_70_Init_8013F1D0(a);
        a->flags.w|=ZAKO_FLAG_INIT;
    }

    switch(a->state) {
    case ZAKO_T2C_70_STATE_WAIT:
        Zako_TurnToPlayer_8005698C(a);

        if(!ZakoAI_Type2C_70_CheckSpikeHit_8013EE1C(a) && !Obj_Countdown_800558AC(a,-1) && Player_WithinXZ_80057114(a->homeX,a->homeZ,0x400)) a->state=ZAKO_T2C_70_STATE_ATTACK;
        break;
    case ZAKO_T2C_70_STATE_ATTACK:
        if(!a->anim) {
            a->animFrame++;
            if(a->animFrame<a->animTable[a->anim].end) break;
            a->anim=1;
            a->animFrame=a->animTable[1].start;
        }

        if(!ZakoAI_Type2C_70_CheckSpikeHit_8013EE1C(a)) {
            if(a->animFrame==a->animTable[a->anim].start+16) Obj_PlaySE_80055424(a,0x1A);

            if(a->animFrame>=a->animTable[a->anim].end) {
                a->state=ZAKO_T2C_70_STATE_WAIT;
                a->anim=0;
                a->animFrame=a->animTable[0].start;
                Obj_Countdown_800558AC(a,60);
            }
        }
        break;
    case ZAKO_T2C_70_STATE_HIT:
        if(a->animFrame>=a->animTable[a->anim].end) {
            a->state=ZAKO_T2C_70_STATE_WAIT;
            a->anim=0;
            a->animFrame=a->animTable[0].start;
        }
        break;
    case ZAKO_T2C_70_STATE_KNOCKED_UP:
        a->velY+=4;
        if(a->velY>0) {
            a->state=ZAKO_T2C_70_STATE_DROP_WAIT;
            a->anim=0;
            a->animFrame=a->animTable[0].start;
            a->velY=0;
            a->size=0;
            a->scaleX=600;
        }
        else a->posY+=a->velY;
        break;
    case ZAKO_T2C_70_STATE_DROP_WAIT:
        if(D_80143898_childrenCleared) a->state=ZAKO_T2C_70_STATE_WAIT_PARENT_RAISED;
        else if(a->scaleX) a->scaleX--;
        else {
            D_8014389C_childrenAway--;
            a->state=ZAKO_T2C_70_STATE_DROP;
            a->anim=4;
            a->animFrame=a->animTable[4].start;
            a->size=15;
            a->hitFlash=0;
            ZakoAI_Type2C_70_RandomizeFacing_8013F010(a);
        }
        break;
    case ZAKO_T2C_70_STATE_WAIT_PARENT_RAISED:
        if(!D_80143898_childrenCleared) {
            a->state=ZAKO_T2C_70_STATE_DROP_WAIT;
            a->scaleX=(((D_800AE9D0_rand1=D_800AE9D0_rand1*5+1)>>8)*60)/255;
        }
        break;
    case ZAKO_T2C_70_STATE_DROP:
        a->velY+=4;
        a->posY+=a->velY;
        if(a->posY>a->homeY) {
            a->posY=a->homeY;
            a->state=ZAKO_T2C_70_STATE_WAIT;
            a->anim=0;
            a->animFrame=a->animTable[0].start;
            Obj_PlaySE_80055424(a,0xB7);
        }
        break;
    case ZAKO_T2C_70_STATE_DEFEATED:
        a->hitFlash=1;

        if(a->animFrame>=a->animTable[a->anim].end) {
            Zako_SetTypeModel_80052058(a,0xA6);
            a->state=ZAKO_T2C_70_STATE_DEFEATED_HOLD;
            Obj_PlaySE_80055424(a,0x3B);
            Obj_Countdown_800558AC(a,40);
            a->animFrame--;
        }
        break;
    case ZAKO_T2C_70_STATE_DEFEATED_HOLD:
        Zako_ClampAnimFrame_800570F4(a,a->animTable[a->anim].end);

        if(a->countdown>20) ZakoAI_Type2C_70_SpawnBodyEffects_8013EB6C(a);

        if(!Obj_Countdown_800558AC(a,-1)) {
            a->state=ZAKO_T2C_70_STATE_RISE_AWAY;
            a->velY=0;
        }
        break;
    case ZAKO_T2C_70_STATE_RISE_AWAY:
        Zako_ClampAnimFrame_800570F4(a,a->animTable[a->anim].end);
        a->velY-=2;
        a->posY+=a->velY;
        if(a->posY<a->homeY-3120) {
            Zako_Kill_80051EB8(a,1);
            Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_COLUMN_GONE,2,0);
        }
        break;
    }

    ZakoAI_Type2C_70_UpdateBody_8013ECF8(a);
    ZakoAI_Type2C_70_RemoveBodyOnDeath_8013F138(a);
}

// ---- Zako type 0x71 -------------------------------------------------------

// Called through a cast where the bytes need it: unprototyped calls (no argument conversions).
void ZakoAI_Type71_ScatterDebris_8013F78C(Zako *obj) {
    Type71ScatterDebrisDeb *p;
    s32 i;
    u16 t;
    Vec3i *v = ((Vec3i *)&D_80143780_bodyBoxes);

    for (i = 0; i < 16; i++) {
        p = &D_801438B0_type71Debris[i];
        // Called through a cast where the bytes need it: calls that read an s32 return value.
        ((s32 (*)(Type71ScatterDebrisDeb *, s32))Zako_SetTypeModel_80052058)(p, (i & 1) + 0xA3);
        Zako_GetAnimTable_800520C8((Zako *)p, (i & 1) + 0xA3);
        p->unk64 = 0x1000;
        p->animFrame = 0;
        p->unk62 = 0;
        p->unk60 = 0;
        p->unk66 = 3;
        p->posX = v->x + RAND1() - 0x80;
        p->posY = v->y - RAND1();
        p->posZ = v->z + RAND1() - 0x80;
        p->velX = (RAND0() - 0x80) / 6;
        p->velZ = (RAND0() - 0x80) / 6;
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

    Zako_AddFrameHook_800575A8(ZakoAI_Type71_UpdateDebris_8013FAB8);
}

void ZakoAI_Type71_UpdateDebris_8013FAB8(void) {
    s32 i;
    Type71ScatterDebrisDeb *base;
    Type71ScatterDebrisDeb *p;

    base = D_801438B0_type71Debris;

    for (i = 0; i < 16; i++) {
        p = base + i;
        if (p->life != 0) {
            p->life--;
            p->posX += p->velX;
            p->posY += p->velY;
            p->posZ += p->velZ;
            p->velY += 7;

            if (p->posY >= -0xA00) {
                p->posY = -0xA00;
                p->velY = -(p->velY / 2);
            }

            p->rotX = (p->rotX + p->spinX) % 0x1000;
            p->rotY = (p->rotY + p->spinY) % 0x1000;
            p->rotZ = (p->rotZ + p->spinZ) % 0x1000;

            if (Obj_IsOffscreen_80051430((VECTOR *)&p->posX, 0, 0) == 0) {
                RotMatrixYXZ(&p->rotX, p->boneMats);
                Model_PoseBones_800157A0((SkinnedModel *)p, 3);
                Model_ProjectVerts_80016A80((SkinnedModel *)p);
                Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (SkinnedModel *)p);
            }
        }
    }
}

void ZakoAI_Type71_BreakApart_8013FC78(Zako *z) {
    ((int (*)())ZakoAI_Type71_ScatterDebris_8013F78C)();
    Zako_ShakeCamera_800553EC(z, (void *)CAMERA_SHAKE_LARGE);
    Obj_PlaySE_80055424(z, 0xB6);
}

void ZakoAI_Type71_Wreck_8013FCB4(Zako *z) {
    Zako_SetTypeModel_80052058(z, 0x82);
    Collision_Remove_80072078((void *)z->hit[0]);
    Target_Remove_8007CE24(&D_801438A8_type71Target);
    z->state = ZAKO_T71_STATE_DEFEATED;
    z->velY = 0;
}

s32 ZakoAI_Type71_CheckSpikeHit_8013FD00(Zako *z) {
    SVECTOR pos;
    CollisionShape *entry = (CollisionShape *)z->hit[0];

    if (entry->contact >> 28 != CONTACT_HIT_BY_ATTACK) {
        return 0;
    }

    if (z->hitFlash != 0) {
        return 0;
    }

    pos.vx = entry->x;
    pos.vy = entry->y;
    pos.vz = entry->z;
    Effect_Hit_8006B42C(PTOI(s32, &pos));
    Obj_PlaySE_80055424(z, 0x15);
    Obj_PlaySE_80055424(z, 0xB9);
    z->hitFlash = 0x14;

    if (Zako_TakeDamage_800525C0(z, Collision_GetShape_800721D0((u16)entry->contact & CONTACT_NODE_MASK))) {
        ZakoAI_Type71_BreakApart_8013FC78(z);
        ZakoAI_Type71_Wreck_8013FCB4(z);
    }

    return 1;
}

void ZakoAI_Type71_UpdateBody_8013FDD0(Zako *actor)
{
    VECTOR position;
    SVECTOR *source = (SVECTOR *)actor->attach0;
    CollisionShape *effect;
    effect = (CollisionShape *)actor->hit[0];
    D_801438A8_type71Target.vx = effect->x = source->vx;
    D_801438A8_type71Target.vy = effect->y = source->vy + 190;
    D_801438A8_type71Target.vz = effect->z = source->vz;
    D_801438A8_type71Target.vy -= 200;
    DextersIsland_DrawShadow_8013EC9C((Vec3i *)effect, 380);

    if (D_800E78A5_zakoAreaDisp >= 2) {
        position.vx = effect->x;
        position.vy = effect->y;
        position.vz = effect->z;
        Zako_DebugDrawBox_800590EC(&position, effect->radius, effect->height);
    }
}

void ZakoAI_Type71_Init_8013FE88(Zako *z) {
    s32 i;

    z->turnSpeed = 0x5B;
    z->size = 0xC;
    z->height = -0x960;
    z->life = 0x18;
    D_80143898_childrenCleared = 1;
    D_8014389C_childrenAway = 4;
    z->shadowSize = 0;
    D_801438A0_nextBodyBox = 1;
    z->homeY -= 0x1F4;
    z->posY = z->homeY;
    DextersIsland_AddBodyBox_8013EF98(z, 0);
    ((CollisionShape *)z->hit[0])->radius = 0x10E;
    ((CollisionShape *)z->hit[0])->height = 0x1D6;
    z->flags.w |= ZAKO_FLAG_HAS_ATTACH;
    z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 9, -1));
    Target_Add_8007CDE8(&D_801438A8_type71Target);

    for (i = 0; i < 4; i++) {
        Zako_SpawnType_80056BE4(0x70, 0, z->slot);
    }

    Zako_SpawnType_80056BE4(0x30, 0, z->slot);
    z->state = ZAKO_T71_STATE_WAIT;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
}

// Life 0x18. When Spike comes within 0x800 (x/z) it rises to homeY - 2000 (y grows down: 2000 above home) and waits there until its four type-0x70 children have all been knocked away (D_80143898_childrenCleared); then it drops to home and is open to hits for 150 frames before it rises again. The hit that takes its last life breaks it into 16 pieces (models 0xA3/0xA4) and makes it model 0x82 (Wreck); in state 6 it calls Mechanism_Signal(13, 0, 0) every frame.
void ZakoAI_Type71_Update_8013FFA8(Zako *a) {
    if (!((a->flags.w >> 3) & 1)) {
        ZakoAI_Type71_Init_8013FE88(a);
        ZakoAI_Type71_ClearCamFlag_8013D0A0();
        a->flags.w |= ZAKO_FLAG_INIT;
    }

    if (a->monkeySignal == ZAKO_SIGNAL_MONKEY_RESTORE) {
        a->life = 0;
        ZakoAI_Type71_Wreck_8013FCB4(a);
        a->posY = -0xA00;
        a->monkeySignal = 0;
    } else {
        switch (a->state) {
        case ZAKO_T71_STATE_WAIT:
            if (Player_WithinXZ_80057114(a->posX, a->posZ, 0x800)) {
                ZakoAI_Type71_SetCamFlag_8013D0AC();
                a->state = ZAKO_T71_STATE_RISE;
            }
            break;
        case ZAKO_T71_STATE_WAIT_RAISED:
            if (D_80143898_childrenCleared) {
                a->state = ZAKO_T71_STATE_DROP;
                a->size = 12;
            }
            break;
        case ZAKO_T71_STATE_DROP:
            a->velY += 3;
            a->posY += a->velY;
            if (a->posY > a->homeY) {
                a->posY = a->homeY;
                a->velY = 0;
                a->state = ZAKO_T71_STATE_LOWERED;
                Obj_Countdown_800558AC(a, 150);
                Obj_PlaySE_80055424(a, 0xB7);
                ZakoAI_Type71_SetCamFlag_8013D0AC();
                Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
            }
            break;
        case ZAKO_T71_STATE_LOWERED:
            if (!ZakoAI_Type71_CheckSpikeHit_8013FD00(a) && !Obj_Countdown_800558AC(a, -1)) {
                a->state = ZAKO_T71_STATE_RISE;
            }
            break;
        case ZAKO_T71_STATE_RISE: {
            s32 bottom;
            a->velY -= 2;
            a->posY += a->velY;
            bottom = a->homeY - 2000;
            if (a->posY < bottom) {
                a->state = ZAKO_T71_STATE_WAIT_RAISED;
                a->posY = bottom;
                D_80143898_childrenCleared = 0;
                a->size = 0;
                ZakoAI_Type71_ClearCamFlag_8013D0BC();
            }
            break;
        }
        case ZAKO_T71_STATE_DEFEATED:
            if (a->posY > a->homeY - 2000) {
                a->velY -= 2;
                a->posY += a->velY;
            } else {
                a->posY = a->homeY - 2000;
            }

            Mechanism_Signal_8005B8A0(13, 0, 0);
            a->status = 1;
            break;
        }

        ZakoAI_Type71_UpdateBody_8013FDD0(a);
    }
}

// ---- Zako types 0x30, 0x3B ------------------------------------------------

void ZakoAI_Type30_3B_AttachEffect_801401E8(Zako *z) {
    SVECTOR pos;
    Vec3s *attach;

    attach = (Vec3s *)z->attach0;
    pos.vx = attach->x;
    pos.vy = attach->y + 0xDC;
    pos.vz = attach->z;
    Effect_DrawGlow_8006AC50(&pos, 2, 0);
}

void ZakoAI_Type30_3B_FollowParent_80140234(Zako *z, Zako *parent) {
    Vec3s *attach;

    attach = (Vec3s *)parent->attach0;
    z->posX = attach->x;
    z->posY = attach->y + 0xBE;
    z->posZ = attach->z;
}

// Shared by types 0x30 and 0x3B (from the code).
void ZakoAI_Type30_3B_Update_80140264(Zako *z) {
    Zako *parent;
    u32 rnd;
    s32 n;

    parent = &D_800E6A20_zako[z->parent];

    if (!((z->flags.w >> 3) & 1)) {
        z->turnSpeed = 0x44;
        z->shadowSize = 0;
        z->size = 0xC;
        z->flags.w |= (ZAKO_FLAG_HAS_ATTACH | ZAKO_FLAG_NO_FALL_KILL);
        z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 6, 0x45));
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    if (parent->size != 0) {
        z->size = 0xA;
    } else {
        z->size = 0;
    }

    if (parent->state == ZAKO_T71_STATE_DEFEATED) {
        Zako_Kill_80051EB8(z, 0);
    }

    Zako_TurnToPlayer_8005698C(z);
    ZakoAI_Type30_3B_FollowParent_80140234(z, parent);
    ZakoAI_Type30_3B_AttachEffect_801401E8(z);

    if (z->countdown != 0) {
        z->countdown--;
        return;
    }

    if (z->animFrame == z->animTable[z->anim].end) {
        rnd = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = rnd;
        n = (rnd >> 8) & 3;
        switch (n) {
        case 0:
            z->anim = 2;
            z->animFrame = z->animTable[2].start;
            Obj_Countdown_800558AC(z, 0x14);
            break;
        case 1:
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Obj_Countdown_800558AC(z, 0x14);
            break;
        case 2:
            z->anim = 1;
            z->animFrame = z->animTable[1].start;
            Obj_Countdown_800558AC(z, 0x14);
            break;
        default:
            z->anim = 3;
            z->animFrame = z->animTable[3].start;
            Obj_Countdown_800558AC(z, 0x14);
            break;
        }
    }
}

// ---- Zako type 0x1C -------------------------------------------------------

void ZakoAI_Type1C_CheckHit_8014045C(Zako *z) {
    u32 kind;

    kind = z->contact >> 0x1C;
    if ((kind == CONTACT_HIT_BY_ATTACK) || (kind == CONTACT_PLAYER) || (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED)) {
        z->state = ZAKO_T1C_STATE_SHATTER;
        Zako_DisableCollision_80051E54(z);
    }

    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x190, z->posX, (z->posY - 0x190), z->posZ, 0xA01, 0x200);
}

void ZakoAI_Type1C_Shatter_801404FC(Zako *z) {
    SVECTOR pos;
    SVECTOR src;

    memset(&src, 0, 8);
    src.vx = z->posX;
    src.vy = z->posY;
    src.vz = z->posZ;
    pos = src;
    Effect_SpawnChunks_80070310(&pos, D_80142A64_shatterChunks);
    Sound_FreeLoopSlot_800881F8(z->loopSE);
    Obj_PlaySE_80055424(z, 0x4D);
}

void ZakoAI_Type1C_Respawn_80140590(Zako *ent) {
    u16 temp;
    s32 val;

    ent->state = ZAKO_T1C_STATE_DROP;
    ent->velZ = 0;
    ent->velY = 0;
    ent->velX = 0;
    Zako_WarpToPathPoint_80058658(PTOI(int, ent), 0);
    ent->homeY = ent->posY;
    temp = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = temp;
    val = ent->posY - 0xBB8;
    ent->unk8F = 0;
    ent->pathIdx = 1;
    ent->posY = val - ((temp >> 6) & 0x3FC);
    ent->flags.w = ent->flags.w & ~ZAKO_FLAG_PATH_BACK;
}

void ZakoAI_Type1C_Update_80140624(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        z->turnSpeed = 0x5B;
        z->shadowSize = 0x190;
        z->radius = 0x118;
        z->height = 0x2BC;
        z->attack = 1;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        z->size = 0xA;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->velZ = 0;
        z->velY = 0;
        z->velX = 0;
        z->orbitAngle = 0;
        z->pathIdx = 0;
        z->flags.w = (z->flags.w & ~ZAKO_FLAG_PATH_BACK) | ZAKO_FLAG_NO_FALL_KILL;
        ZakoAI_Type1C_Respawn_80140590(z);
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    switch (z->state) {
    case ZAKO_T1C_STATE_DROP:
        z->animFrame = z->animTable[z->anim].start;
        z->velY += 0xE;
        z->posY += z->velY;
        if (z->homeY < z->posY) {
            z->unk8F++;
            z->posY = z->homeY;
            Obj_PlaySE_80055424(z, 0x4D);

            if (z->unk8F >= 4) {
                z->state = ZAKO_T1C_STATE_ROLL;
                z->loopSE = Sound_AddLoopEntry_8008850C(0x707C, 0x1000, &z->posX);
                return;
            }

            z->velY = z->velY / -3;
        }
        break;
    case ZAKO_T1C_STATE_ROLL:
        Zako_FollowPath_800585F0(z, 0x28, 1, 1);
        Obj_ApplyVelocity_80055510(z);
        ZakoAI_Type1C_CheckHit_8014045C(z);
        break;
    case ZAKO_T1C_STATE_SHATTER:
        D_800E7860_zakoGen.live--;
        ZakoAI_Type1C_Shatter_801404FC(z);
        z->state = ZAKO_T1C_STATE_BROKEN;
        Obj_Countdown_800558AC(z, 0xF0);
        Zako_DisableCollision_80051E54(z);
        z->size = 0;
        break;
    case ZAKO_T1C_STATE_BROKEN:
        z->status = 1;

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            Zako_EnableCollision_80051DEC(z);
            z->size = 0xA;
            ZakoAI_Type1C_Respawn_80140590(z);
        }
        break;
    }
}

// ---- Zako type 0x28 -------------------------------------------------------

void ZakoAI_Type28_LoadModelAtZako_80140898(Zako *src, ShotModel *dst, s32 id) {
    Zako_SetTypeModel_80052058((Zako *)dst, id);
    Zako_GetAnimTable_800520C8((Zako *)dst, id);
    dst->animFrame = 0;
    dst->dir.pad = 3;
    *(Bytes8 *)&dst->dir = *(Bytes8 *)&src->dir;     // a byte-aligned 8-byte copy, not an SVECTOR assignment
    dst->posX = src->posX;
    dst->posY = src->posY;
    dst->posZ = src->posZ;
}

void ZakoAI_Type28_DrawShot_80140938(s32 idx, s32 scale) {
    s32 scl[3];
    ShotModel *shot;

    shot = &D_80144190_type28ShotModel[idx];
    if (Obj_IsOffscreen_80051430((VECTOR *)&shot->posX, 0, 0) == 0) {
        scl[2] = scale << 8;
        scl[1] = scale << 8;
        scl[0] = scale << 8;
        Matrix_FromDir_8001486C(&shot->dir, shot->boneMats);
        ScaleMatrix(shot->boneMats, (VECTOR *)scl);
        Model_PoseBones_800157A0((SkinnedModel *)shot, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)shot);
        Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (SkinnedModel *)shot);
    }
}

void ZakoAI_Type28_InitShots_80140A00(Zako *z) {
    s32 i;

    ZakoAI_Type28_LoadModelAtZako_80140898(z, D_80144190_type28ShotModel, 0x83);

    for (i = 7; i >= 0; i--) {
        D_801440F0_type28Shots[i].timer = 0;
    }

    Zako_AddFrameHook_800575A8(&ZakoAI_Type28_UpdateShots_80140CAC);
}

s32 ZakoAI_Type28_FindFreeShot_80140A54(void) {
    s32 i;

    for (i = 7; i >= 0; i--) {
        if (D_801440F0_type28Shots[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type28_FireShot_80140A90(Zako *ent, s32 height, s16 dist) {
    ZakoType28Shot *shot;
    s16 cs;
    s16 sn;
    s32 idx;

    idx = ZakoAI_Type28_FindFreeShot_80140A54();
    if (idx != -1) {
        shot = &D_801440F0_type28Shots[idx];
        cs = rcos(ent->heading);
        sn = rsin(ent->heading);
        shot->x = ent->posX + ((cs * dist) >> 12);
        shot->y = ent->posY - height;
        shot->z = ent->posZ + ((sn * dist) >> 12);
        shot->vx = cs / 48;
        shot->vz = sn / 48;
        shot->vy = -0x28;
        shot->timer = shot->timer + 1;
        shot->owner = ent->slot;
    }
}

s32 ZakoAI_Type28_ShotHitGround_80140BC8(ZakoType28Shot *pos) {
    return Ground_GetHeight_80043420(pos->x, pos->y, pos->z) < pos->y;
}

void ZakoAI_Type28_ShotTrail_80140C0C(ZakoType28Shot *shot) {
    Vec3u pos;

    pos.x = shot->x;
    pos.y = shot->y;
    pos.z = shot->z;
    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &pos);
}

void ZakoAI_Type28_ShotBurst_80140C4C(ZakoType28Shot *shot) {
    u16 pos[3];
    s32 i;

    i = 0;
    do {
        i += 1;
        pos[0] = shot->x;
        pos[1] = shot->y;
        pos[2] = shot->z;
        Effect_Spawn_80069918(0xA, pos);
    } while (i < 0x20);
}

void ZakoAI_Type28_UpdateShots_80140CAC(void) {
    ZakoType28Shot *p;
    Zako *owner;
    s32 i;
    ShotModel *g = D_80144190_type28ShotModel;

    for (i = 7; i >= 0; i--) {
        p = &D_801440F0_type28Shots[i];
        if (p->timer != 0) {
            p->timer++;
            p->vy += 4;
            owner = &D_800E6A20_zako[p->owner];
            ZakoAI_Type28_ShotTrail_80140C0C(p);
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;

            if (Zako_PopHitResult_8005830C(owner, 0) == CONTACT_ATTACK_LANDED) {
                p->timer = 0;
                ZakoAI_Type28_ShotBurst_80140C4C(p);
                Obj_PlaySE_80055424(owner, 0x6B);
                continue;
            }

            if (ZakoAI_Type28_ShotHitGround_80140BC8(p) != 0 || owner->posY + 0x600 < p->y) {
                p->timer = 0;
                ZakoAI_Type28_ShotBurst_80140C4C(p);
                continue;
            }

            g->posX = p->x;
            g->posY = p->y;
            g->posZ = p->z;
            g->dir.vx = p->vx;
            g->dir.vy = p->vy;
            g->dir.vz = p->vz;
            VectorNormalSS(&g->dir, &g->dir);
            ZakoAI_Type28_DrawShot_80140938(0, 3);
            owner->hit[0] = Zako_AddHitSphere_8005815C(owner, 0x1E, p->x, p->y, p->z, 1, 0x203);
        }
    }
}

void ZakoAI_Type28_BurrowEffect_80140E88(Zako *z) {
    Zako_SpawnEffect_80057524(z, EFFECT_FLASH_WHITE, 0, 0, 0);
}

void ZakoAI_Type28_CheckSpikeHit_80140EB4(Zako *z) {
    if (((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) && !((z->flags.w >> 1) & 1)) {
        z->prevAnim = z->anim;
        z->anim = z->hitAnim;
        z->animFrame = z->animTable[z->anim].start;
        Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
    }
}

void ZakoAI_Type28_StartEmerge_80140F44(Zako *z) {
    z->state = ZAKO_T28_STATE_EMERGE;
    z->anim = 1;
    z->animFrame = z->animTable[1].start;
    z->velZ = 0;
    z->velY = 0;
    z->velX = 0;
    ZakoAI_Type28_BurrowEffect_80140E88(z);
    Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);
}

void ZakoAI_Type28_Fire_80140FD4(Zako *z) {
    u8 count;

    count = z->unk8F + 1;
    z->unk8F = count;

    if (count < 2) {
        ZakoAI_Type28_FireShot_80140A90(z, 0x46, 0xA0);
        Obj_PlaySE_80055424(z, 0x4B);
    } else {
        Obj_PlaySE_80055424(z, 0x48);
    }
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type28_InitStats_80141038(Zako *z) {
    s16 seed;

    seed = z->homeX;
    z->radius = 0xC8;
    z->turnSpeed = 0x5B;
    z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
    z->hitAnim = 5;
    z->weight = 8;
    z->size = 0xE;
    z->drops = 1;
    z->anim = 1;
    z->shadowSize = 0;
    z->attack = 0;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_HITTABLE;
    z->animFrame = z->animTable[1].start;
    Obj_Countdown_800558AC(z, (seed % 60) + 0x3C);
    Zako_DisableCollision_80051E54(z);
}

s32 ZakoAI_Type28_CheckShotHit_80141110(Zako *z) {
    u32 kind;

    Zako_TurnToPlayer_8005698C(z);
    kind = z->contact >> 0x1C;
    if (kind == CONTACT_ATTACK_LANDED) {
        z->state = kind;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        ZakoAI_Type28_BurrowEffect_80140E88(z);
        return 1;
    }

    return 0;
}

void ZakoAI_Type28_Update_8014116C(Zako *z) {
    u8 anim;
    s32 state;

    if (!((z->flags.w >> 3) & 1)) {
        ((void (*)(void))ZakoAI_Type28_InitStats_80141038)();
        z->shadowSize = 0x64;
        z->size = 0;
        z->countdown = 0;
        z->flags.w = z->flags.w & ~1;
        ZakoAI_Type28_InitShots_80140A00(z);
        z->flags.w = z->flags.w | ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    state = z->state;
    switch (state) {
    case ZAKO_T28_STATE_HIDDEN:
        z->size = 0;
        Shadow_Draw_8001F624(&z->posX, Zako_GetGroundY_80056C78(z, 0, 0, 0), z->shadowSize, z->groundTilt);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, 0x5DC) == 0) {
                ZakoAI_Type28_StartEmerge_80140F44(z);
                z->size = 0xE;
                Zako_EnableCollision_80051DEC(z);
            }
        }
        break;
    case ZAKO_T28_STATE_EMERGE:
        Zako_TurnToPlayer_8005698C(z);
        anim = z->anim;
        if (z->animFrame >= z->animTable[anim].end) {
            if (anim == 1) {
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            } else {
                z->state = ZAKO_T28_STATE_FIRE;
                z->anim = state;
                z->animFrame = z->animTable[3].start;
                z->unk8F = 0;
            }
        }
        break;
    case ZAKO_T28_STATE_FIRE:
        if (ZakoAI_Type28_CheckShotHit_80141110(z) == 0) {
            if (z->animFrame == z->animTable[z->anim].start + 0x14) {
                ZakoAI_Type28_Fire_80140FD4(z);
            }

            if (z->unk8F >= 3) {
                z->state = ZAKO_T28_STATE_SINK;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                ZakoAI_Type28_BurrowEffect_80140E88(z);
            }
        }
        break;
    case ZAKO_T28_STATE_SINK:
        Zako_DisableCollision_80051E54(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T28_STATE_HIDDEN;
            z->anim = 1;
            z->animFrame = z->animTable[1].start;
            ZakoAI_Type28_BurrowEffect_80140E88(z);
            Obj_Countdown_800558AC(z, 0x3C);
        }
        break;
    }

    ZakoAI_Type28_CheckSpikeHit_80140EB4(z);
}

// ---- Zako types 0x10, 0x4B ------------------------------------------------

void ZakoAI_Type10_4B_StartReturn_801413F8(Zako *z) {
    s32 angle;

    z->state = ZAKO_T10_4B_STATE_RETURN;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_ROT_MODE;
    angle = Math_AngleXZ_80046360(z->homeX - z->posX, z->homeZ - z->posZ);
    z->orbitAngle = (angle + 0x1000) % 0x1000;
}

void ZakoAI_Type10_4B_StartAttack_80141484(Zako *obj) {
    obj->state = ZAKO_T10_4B_STATE_WINDUP;
    obj->anim = 2;
    obj->animFrame = obj->animTable[2].start;
    Obj_PlaySE_80055424(obj, SE_ZAKO_START_ATTACK);
    obj->flags.w &= ~1;
}

// Zako_MoveAboveGround also applies the velocity to the position before the ground clamp
void ZakoAI_Type10_4B_KeepAboveGround_801414D4(int z) {
    Zako_MoveAboveGround_80056400((Zako *)z, 0x14);
}

void ZakoAI_Type10_4B_Return_801414F4(Zako *self) {
    s16 x;
    s16 z;

    x = self->homeX + ((rcos(self->orbitAngle) * self->areaRadius) >> 12);
    z = self->homeZ + ((rsin(self->orbitAngle) * self->areaRadius) >> 12);
    if (Zako_MoveToPoint_80055738(self, x, self->posY, z, 0x14) != 0) {
        self->state = ZAKO_T10_4B_STATE_ORBIT;
        Obj_Countdown_800558AC(self, 0x1E);
    }

    Zako_ReturnToHomeY_80055BBC(self, 8);
    ZakoAI_Type10_4B_KeepAboveGround_801414D4(PTOI(int, self));
}

void ZakoAI_Type10_4B_Charge_801415B8(Zako *z) {
    s16 *dir;

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        Obj_PlaySE_80055424(z, 0x5F);
        ZakoAI_Type10_4B_StartReturn_801413F8(z);
        return;
    }

    if (z->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(z, 0x53, 0x37, 0);
    }

    if (Zako_MoveToPoint_80055738(z, z->unkBC, z->unkBE, z->unkC0, z->unkA8 >> 3) != 0) {
        ZakoAI_Type10_4B_StartReturn_801413F8(z);
        return;
    }

    dir = &z->dir.vx;
    dir[0] = z->velX;
    dir[1] = z->velY;
    dir[2] = z->velZ;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_DIR;
    Obj_ApplyVelocity_80055510(z);
    z->hit[0] = Zako_AddHitSphereNear_80058240(z, (z->radius + 0x32), z->posX, (z->posY - 0x1E), z->posZ, 1, COLLSHAPE_KNOCK_SLIDE | 3);
}

s32 ZakoAI_Type10_4B_CheckSpikeHit_801416DC(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
        z->prevAnim = z->anim;
        z->anim = z->hitAnim;
        z->animFrame = z->animTable[z->anim].start;
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
        return 1;
    }

    return 0;
}

// Shared by types 0x10 and 0x4B (from the code).
void ZakoAI_Type10_4B_Update_80141760(Zako *z) {
    s16 y;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->radius = 0x3C;
        z->attack = 0x201;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        z->height = 0x64;
        z->hitAnim = 1;
        z->drops = 1;
        y = z->homeY - 0xC8;
        z->homeY = y;
        z->posY = y;
        z->anim = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->animFrame = z->animTable[0].start;
        Zako_InitOrbit_80055F3C(z, 8);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (ZakoAI_Type10_4B_CheckSpikeHit_801416DC(z) != 0) {
        return;
    }

    switch (z->state) {
    case ZAKO_T10_4B_STATE_ORBIT:
        Zako_OrbitHome_80055E8C(z, 8);
        Zako_ReturnToHomeY_80055BBC(z, 8);
        ZakoAI_Type10_4B_KeepAboveGround_801414D4(PTOI(int, z));

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                ZakoAI_Type10_4B_StartAttack_80141484(z);
            }
        }
        break;
    case ZAKO_T10_4B_STATE_WINDUP:
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);

        if (z->animFrame >= z->animTable[z->anim].end - 0xA) {
            z->state = ZAKO_T10_4B_STATE_CHARGE;
            z->unkA8 = 0;
            z->flags.w |= 0x10000;
            z->unkBC = D_800EC2A0_player.posX;
            z->unkC0 = D_800EC2A0_player.posZ;
            z->unkBE = D_800EC2A0_player.posY - 0xC8;
            z->unk8F = 0;
        }
        break;
    case ZAKO_T10_4B_STATE_CHARGE:
        if (z->unk8F < 3) {
            z->unk8F++;
            if (z->unk8F == 3) {
                Obj_PlaySE_80055424(z, 0xA6);
            }
        }

        ZakoAI_Type10_4B_Charge_801415B8(z);

        if (Zako_GetGroundY_80056C78(z, 0, 0, 0) < z->posY) {
            ZakoAI_Type10_4B_StartReturn_801413F8(z);
        } else if (z->animFrame >= z->animTable[z->anim].end) {
            if (z->anim == 2) {
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            }
        }
        break;
    case ZAKO_T10_4B_STATE_RETURN:
        ZakoAI_Type10_4B_Return_801414F4(z);
        break;
    }

    Zako_PlayCycleSE_80054240(z);
}

// ---- Mechanisms -----------------------------------------------------------

// Mechanism fields as Mechanism_CountUnlockInit_80141A54 uses them:
//   unk6: zeroed here; nothing in this file reads it
//   unk8 (watchEntry): spawn entry whose count is compared with threshold
//   unkA (threshold): count at which it fires
//   unkE (target): spawn entry set to DOOR_MOVING when the count is already reached here (rooms 0x18-0x1A, the only
//   rooms that place it: a type-101 RiseOnActor door each, load printout)
int Mechanism_CountUnlockInit_80141A54(Mechanism *task)
{
    Mechanism *entry;

    task->unk6 = 0;
    entry = &D_800EC410_game.mechanisms[task->unk8];
    if (entry->unk16 >= task->unkA) {
        task->state = COUNTUNLOCK_DONE;
        entry = &D_800EC410_game.mechanisms[task->unkE];
        entry->state = DOOR_MOVING;
    } else {
        task->state = COUNTUNLOCK_WAIT;
    }

    return 0;
}

// Mechanism fields as Mechanism_CountUnlockUpdate_80141AD0 uses them:
//   unk8 (watchEntry): spawn entry whose count is compared with threshold (< 0 = disabled)
//   unkA (threshold): count at which it fires (while Game.playerMode is 8)
//   unkC (eventCam): event camera number + 1
//   unkE (target): spawn entry set to DOOR_MOVING when it fires
s32 Mechanism_CountUnlockUpdate_80141AD0(Mechanism *self) {
    s16 idx;
    Mechanism *sp;

    idx = self->unk8;
    if (idx < 0) {
        return 0;
    }

    switch (self->state) {
    case COUNTUNLOCK_WAIT:
        sp = (Mechanism *)((u8 *)D_800EC410_game.mechanisms + idx * sizeof(Mechanism));
        if ((sp->unk16 >= self->unkA) && (D_800EC410_game.playerMode == PLAYER_MODE_CAPTURE)) {
            self->state = COUNTUNLOCK_REACHED;
        }
        break;
    case COUNTUNLOCK_REACHED:
        if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
            sp = (Mechanism *)((u8 *)D_800EC410_game.mechanisms + self->unkE * sizeof(Mechanism));
            sp->state = DOOR_MOVING;
            EventCam_Start_8004D3BC(self->unkC - 1);
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            self->state = COUNTUNLOCK_DONE;
            Sound_PlaySE_800878D0(0x80);
        }
        break;
    case COUNTUNLOCK_DONE:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_Room18TriggerCamInit_80141BE4 uses them:
//   unk6 (timer): frames since the camera started; the SE stops at 0x59
//   unk8 (watchEntry): spawn entry whose state 1 starts the camera (< 0 = disabled)
s32 Mechanism_Room18TriggerCamInit_80141BE4(Mechanism *self) {
    s32 state;
    Mechanism *target;

    self->unk6 = 0;
    target = D_800EC410_game.mechanisms + self->unk8;
    state = target->state;
    if (state == TOUCHSWITCH_HIT) {
        self->state = state;
    } else {
        self->state = ROOM18TRIGGERCAM_WAIT;
    }

    return 0;
}

// Mechanism fields as Mechanism_Room18TriggerCamUpdate_80141C38 uses them:
//   unk6 (timer): frames since the camera started; the SE stops at 0x59
//   unk8 (watchEntry): spawn entry whose state 1 starts the camera (< 0 = disabled)
//   unkA (eventCam): event camera number + 1
//   unk16 (loopSE): loop SE 0x7C handle
s32 Mechanism_Room18TriggerCamUpdate_80141C38(Mechanism *p) {
    s16 idx;
    s16 st;
    s32 tmp;
    s16 tmr;
    Mechanism *e;

    idx = p->unk8;
    if (idx < 0) {
        return 0;
    }

    st = p->state;
    if (st != 1) {
        if (st < 2) {
            if (st == 0) {
                e = (Mechanism *)((u8 *)D_800EC410_game.mechanisms + idx * 24);
                tmp = e->state;
                if (tmp == TOUCHSWITCH_HIT) {
                    p->state = tmp;
                    EventCam_Start_8004D3BC(p->unkA - 1);
                    D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS);
                    p->unk6 = 0;
                    p->unk16 = Sound_PlayLooped_800879B8(0, 0x7C);
                    Sound_PlaySE_800878D0(0x74);
                }
            }
        }
    } else {
        tmr = p->unk6 + 1;
        p->unk6 = tmr;

        if (tmr >= 0x59) {
            Sound_StopSE_80088144(0x7C, p->unk16);
            p->state = ROOM18TRIGGERCAM_DONE;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_GeneratorTriggerUpdate_80141D38 uses them:
//   unk8 (index)
s32 Mechanism_GeneratorTriggerUpdate_80141D38(Mechanism *obj) {
    u32 base = PTOI(u32, (&D_800EC410_game));
    Context *ctx;

    ctx = (Context *)(base + 0x8000);

    if (obj->state == GENERATORTRIGGER_WAIT) {
        Mechanism *entry = ctx->entries + obj->unk8;
        s32 state = entry->state;
        if (state == TOUCHSWITCH_HIT) {
            Zako_TriggerGenerator_80052D0C(1);
            obj->state = state;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_RiseLowerInit_80141DB8 uses them:
//   unk6 (raised): how far above baseY it has risen (0 .. sizeY)
//   unkA (frame): model frame written to RoomModel.frame (0 .. 0x2000)
s32 Mechanism_RiseLowerInit_80141DB8(Mechanism *self) {
    RoomObj *obj;
    s16 idx;

    obj = D_800EC410_game.roomObjs + self->roomObj;
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;
    self->state = RISELOWER_DOWN;
    self->unk6 = 0;
    self->unkA = 0;
    idx = obj->model;
    if (idx >= 0) {
        D_800B4E24_roomModels[idx].model->flags |= ROOMMODEL_FRAME_BY_CODE;
    }

    return 0;
}

// Mechanism_Signal cmds 12 and 13 move an entry from state 4 to 5; Type 0x71 sends (13, 0, 0) and Type 0x2C (12, 2, 0). Neither reaches this handler: in room 0x1C entry 2 is Mechanism_Rise, in 0x1B the signal leaves entry 0 alone, and room 0x1A (RiseLower) has no Mechanism_Signal sender (seen in game).
// In room 0x1A its two FloorSwitch entries (unkC 0) drive it through Mechanism_Trigger's type-101 case: a press moves
// it 4 -> 5 and a release 5 or 1 -> 2 (from the code); the rise and lowering followed the switch in the running game
// (seen in RAM only).
s32 Mechanism_RiseLowerUpdate_80141E44(Mechanism *e) {
    RoomObj *obj;
    s16 val;
    s16 div;
    s16 state;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    state = e->state;
    // goto dispatch (2 first, then <3 / 4 / 5): a switch builds a different compare
    // tree and the two bodies share the update tail -- needed for the byte match
    if (state == RISELOWER_LOWER) goto down;

    if (state < 3) goto end;

    if (state == RISELOWER_DOWN) goto end;

    if (state != RISELOWER_RISE) goto end;

    if (e->unk6 == 0) {
        Sound_PlaySEAt_80087AF8(0xAD, (Vec3u *)obj);
    }

    val = e->unk6 + 0x20;
    e->unk6 = val;

    if (obj->sizeY < val) {
        e->unk6 = obj->sizeY;
        e->state = RISELOWER_UP;
        e->unkA = 0x2000;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].areaMask = 0;
        } else {
            goto end;
        }

    } else {
        obj->y -= 0x20;
        div = obj->sizeY / 32;
        e->unkA += 0x2000 / div;
        if (e->unkA > 0x2000) {
            e->unkA = 0x2000;
        }
    }

        goto update;
down:
        if (e->unk6 == obj->sizeY) {
            Sound_PlaySEAt_80087AF8(0xAD, (Vec3u *)obj);
        }

        e->unk6 -= 0x20;
        if (e->unk6 < 0) {
            e->unk6 = 0;
            e->state = RISELOWER_DOWN;
            e->unkA = 0;
        } else {
            obj->y += 0x20;
            div = obj->sizeY / 32;
            e->unkA -= 0x3000 / div;
            if (e->unkA < 0) e->unkA = 0;
        }
update:
    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].frame = e->unkA;
    }
end:
    return 0;
}

// Mechanism fields as Mechanism_RiseInit_80142088 uses them:
//   unk6 (raised): how far above baseY it has risen (0 .. sizeY)
//   unkA (frame): model frame written to RoomModel.frame (0 .. 0x2000)
//   unk14 (startState): 4: start in state 4 (waiting; model header flag 0x2000 = frame set by code); anything else: start in the end state 1 (model hidden, collision off). on room re-entry Mechanisms_RestoreStates_8005AF6C writes the room's saved state here, so a risen entry stays risen (seen in game)
s32 Mechanism_RiseInit_80142088(Mechanism *self) {
    RoomObj *obj;
    int mode;
    int idx;

    obj = D_800EC410_game.roomObjs + self->roomObj;
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;
    mode = self->unk14;
    if (mode == RISE_DOWN) {
        self->state = mode;
        self->unk6 = 0;
        self->unkA = 0;
        idx = obj->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].model->flags |= ROOMMODEL_FRAME_BY_CODE;
        }
    } else {
        self->state = RISE_RISEN;
        idx = obj->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].areaMask = 0;
        }

        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    }

    return 0;
}

s32 Mechanism_RiseUpdate_80142164(Mechanism *e) {
    RoomObj *obj;
    s16 val;
    s16 div;
    s16 state;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    state = e->state;
    switch (state) {
    // states 2 and 4 do nothing here; listing them shapes the compare tree (needed for the byte match)
    case 2:
    case RISE_DOWN:
        break;
    case RISE_RISING:
        if (e->unk6 == 0) {
            ((void (*)(s32, RoomObj *))Sound_PlaySE_800878D0)(0xAD, obj);
        }

        val = e->unk6 + 0x20;
        e->unk6 = val;

        if (obj->sizeY < val) {
            e->unk6 = obj->sizeY;
            e->state = RISE_RISEN;
            e->unkA = 0x2000;

            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0;
            }

            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        } else {
            obj->y -= 0x20;
            div = obj->sizeY / 32;
            e->unkA += 0x2000 / div;
            if (e->unkA > 0x2000) {
                e->unkA = 0x2000;
            }
        }

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].frame = e->unkA;
        }
        break;
    }

    return 0;
}

s32 Mechanism_ProximityRiseInit_801422FC(Mechanism *e) {
    RoomObj *obj;
    s16 idx;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;

    if (e->unkA == 0) {
        e->state = PROXIMITYRISE_WAIT;
        e->unk6 = 0;
        e->unk8 = 0;
        idx = obj->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].model->flags |= ROOMMODEL_FRAME_BY_CODE;
        }

        e->unkE = obj->sizeX * 2;
        e->unk10 = obj->sizeZ + 0x200;
    } else {
        e->state = PROXIMITYRISE_RAISED_FINAL;
        idx = obj->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].areaMask = 0;
        }

        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    }

    return 0;
}

s32 Mechanism_ProximityRiseUpdate_801423F8(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];

    switch (e->state) {
    case PROXIMITYRISE_WAIT:
        if (Mechanism_PlayerNearBase_801426D4(obj, (UnkArg1 *)&e->unkE) != 0) {
            e->state = PROXIMITYRISE_RISING;
            e->unk6 = 0;
        }
        break;
    case PROXIMITYRISE_RISING:
    case PROXIMITYRISE_RISING_AGAIN:
        if (e->unk6 == 0) {
            Sound_PlaySEAt_80087AF8(0xAD, (Vec3u *)obj);
        }

        e->unk6 += 0x40;
        if (obj->sizeY < e->unk6) {
            e->unk6 = obj->sizeY;
            e->unk8 = 0x2000;

            if (e->state == PROXIMITYRISE_RISING_AGAIN) {
                e->state = PROXIMITYRISE_RAISED_FINAL;
            } else {
                e->state = PROXIMITYRISE_RAISED;
            }

            if (obj->model < 0) {
                break;
            }

            D_800B4E24_roomModels[obj->model].areaMask = 0;
        } else {
            obj->y -= 0x40;
            e->unk8 += 0x2000 / (obj->sizeY / 64);
            if (e->unk8 > 0x2000) {
                e->unk8 = 0x2000;
            }
        }

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].frame = e->unk8;
        }
        break;
    case PROXIMITYRISE_RAISED:
        if (Mechanism_PlayerNearBase_801426D4(obj, (UnkArg1 *)&e->unkE) == 0) {
            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
            }

            e->state = PROXIMITYRISE_LOWERING;
        }
        break;
    case PROXIMITYRISE_LOWERING:
        if (e->unk6 == obj->sizeY) {
            Sound_PlaySEAt_80087AF8(0xAD, (Vec3u *)obj);
        }

        e->unk6 -= 0x40;
        if (e->unk6 < 0) {
            e->unk6 = 0;

            if (obj->z < D_800EC2CC_playerPosZ) {
                e->state = PROXIMITYRISE_PASSED;
            } else {
                e->state = PROXIMITYRISE_WAIT;
            }
        } else {
            obj->y += 0x40;
            e->unk8 -= 0x2000 / (obj->sizeY / 64);
            if (e->unk8 < 0) {
                e->unk8 = 0;
            }
        }

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].frame = e->unk8;
        }
        break;
    case PROXIMITYRISE_PASSED:
    case PROXIMITYRISE_RAISED_FINAL:
        break;
    }

    return 0;
}

s32 Mechanism_PlayerNearBase_801426D4(RoomObj *obj, UnkArg1 *range) {
    s32 z = obj->baseZ;
    s32 rz = range->rangeZ;
    s32 tz = D_800EC2CC_playerPosZ - z;

    if (tz >= 0 ? (tz < rz) : (z - D_800EC2CC_playerPosZ < rz)) {
        s32 x = obj->baseX;
        s32 rx = range->rangeX;
        s32 tx = D_800EC2C4_playerPosX - x;

        if (tx >= 0 ? (tx < rx) : (x - D_800EC2C4_playerPosX < rx)) {
            s32 y = obj->baseY;
            s32 h = obj->sizeY;

            if (D_800EC2C8_playerPosY < y + h && y - h < D_800EC2C8_playerPosY) {
                return 1;
            }
        }
    }

    return 0;
}

// Shaped like a mechanism init (takes a Mechanism *, returns 0). Sets the roomObj flag 0x8000 (collision off), then state 0 and unk6 0. No pointer to it was found in the overlay or the main EXE.
s32 Unused_MechanismSetFlag8000_8014277C(Mechanism *spawn) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[spawn->roomObj];
    obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    spawn->state = 0;
    spawn->unk6 = 0;
    return 0;
}

// Shaped like a mechanism update. In state 1 it counts unk6 up to unkA, then goes back to state 0. No pointer to it was found in the overlay or the main EXE.
// Its states, from the code only (never run):
#define UNUSEDCOUNTER_IDLE 0            // nothing; also where the count ends
#define UNUSEDCOUNTER_COUNTING 1        // counter + 1 per call; past limit, back to UNUSEDCOUNTER_IDLE with counter 0
int Unused_MechanismCounter_801427C4(CounterState *object)
{
    if (object->state != UNUSEDCOUNTER_IDLE) {
        if (object->state == UNUSEDCOUNTER_COUNTING) {
            object->counter++;
            if (object->counter > object->limit) {
                object->state = UNUSEDCOUNTER_IDLE;
                object->counter = 0;
            }
        }
    }

    return 0;
}

s32 Mechanism_EffectColumn_80142810(Mechanism *self) {
    SVECTOR pos;
    RoomObj *obj;
    s32 step;
    s32 i;

    obj = D_800EC410_game.roomObjs + self->roomObj;
    step = -0x900 - obj->y;
    if (step > 0x6E8) {
        step = 0x6E8;
    }

    for (i = 0; i < 20; i++) {
        pos.vx = obj->x + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) * obj->sizeX)) / 255 - obj->sizeX / 2;
        pos.vy = 0xF6E0 - (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F) - (i * step) / 20;
        pos.vz = obj->z + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) * obj->sizeZ)) / 255 - obj->sizeZ / 2;
        Effect_Spawn_80069918(EFFECT_PUFF, &pos);
    }

    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x18 (D_800AF948_mechanismTables).
#ifdef APE_NATIVE
__attribute__((weak))
#endif
MechanismHandler D_80142B10[] = {
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, Mechanism_GeneratorTriggerUpdate_80141D38, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { Mechanism_CountUnlockInit_80141A54, Mechanism_CountUnlockUpdate_80141AD0, 0 },
    { Mechanism_Room18TriggerCamInit_80141BE4, Mechanism_Room18TriggerCamUpdate_80141C38, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x19 (D_800AF948_mechanismTables).
MechanismHandler D_80142B88[] = {
    { Bouncer_Init_800939FC, Bouncer_Update_80093A6C, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { Mechanism_CountUnlockInit_80141A54, Mechanism_CountUnlockUpdate_80141AD0, 0 },
    { 0 },
};

// Room 0x1A (D_800AF948_mechanismTables).
MechanismHandler D_80142BC4[] = {
    { Mechanism_RiseLowerInit_80141DB8, Mechanism_RiseLowerUpdate_80141E44, 0 },
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { CountDisplay_Update_80092F54, CountDisplay_Update_80092F54, 0 },
    { Mechanism_CountUnlockInit_80141A54, Mechanism_CountUnlockUpdate_80141AD0, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x1B (D_800AF948_mechanismTables).
MechanismHandler D_80142C24[] = {
    { Mechanism_ProximityRiseInit_801422FC, Mechanism_ProximityRiseUpdate_801423F8, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};
