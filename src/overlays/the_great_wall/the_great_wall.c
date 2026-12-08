// the_great_wall.c: The Great Wall's room code: its enemies, mechanisms and camera hooks, 0x8013D000-0x80141AC0,
// GreatWall_CameraArcHook_8013D000 .. Mechanism_Room28StepPlatformUpdate_80141874 in address order (64 functions).
// One of the developers' original files, recovered from the link layout: it opens the overlay, at its load address; it
// runs to the end of the overlay's code, where the data begins. Every object starts 16-aligned
// here, so only 16 of its function starts could begin an object unseen (16-aligned, no padding before them); none
// of them shows anything either way, so it is one file as far as the layout shows. The file name is ours: no string
// in the overlay names a source file. It builds in 2 parts, because no single setting of this build
// reproduces the whole file: most of it with GCC 2.8.1 -O2 -G0 and gas; Mechanism_ShuttleUpdate_8013EDD0: GCC 2.8.1
// -O2 -G0 with maspsx.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Collision_AllocShape_80072280
#define DECLARES_Sound_PlaySE_800878D0
#include "ctx.h"
#include "camera.h"
#include "collision.h"
#include "player.h"
#include "zako.h"
#include "game.h"
#include "roomobj.h"
#include "roommodel.h"
#include "matrix.h"
#include "effect.h"
#include "sound.h"
#include "pad.h"
#include "libgte.h"
#include "libc.h"

// Declared as taking 4 arguments (the definition takes none): the shipped code in this file needs it.
CollisionShape *Collision_AllocShape_80072280(s32, s32, s32, s32);

// Declared as taking 2 arguments (the definition takes 1): the shipped code in this file needs it.
s32 Sound_PlaySE_800878D0(s32, RoomObj *);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 D_80141B54_hitRings[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 192, 0, 0, 0, 91, 0, 172, 124, 40, 168, 31, 14, 80, 80, 84, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 0, 0,
    0, 32, 0, 44, 0, 24, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_80141B00_type3DLandRings[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 64, 0, 128, 0, 0, 0, 172, 124, 0, 136, 39, 27, 86, 86, 86, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 5, 5, 0, 0,
    0, 40, 0, 60, 0, 17, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
s32 D_80141BA8_type34Se[2] = { 182, 183 };

typedef struct SPad {
    u16 eyeTargetX;                     // eye target x (Camera_EaseEye_80047484 reads scratchpad +0)
    u16 eyeTargetY;                     // eye target y
    u16 eyeTargetZ;                     // eye target z
    u16 unk6;
    u16 atTargetX;                      // look-at target x (Camera_EaseAt_80047578 reads scratchpad +8)
    u16 atTargetY;                      // look-at target y
    u16 atTargetZ;                      // look-at target z
    u16 unkE;
    u16 focusX;                         // focus x (scratchpad +0x10 block)
    u16 focusY;                         // focus y
    u16 focusZ;                         // focus z
} SPad;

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

typedef struct Sub8013D6F0 Sub8013D6F0;

typedef struct Vec6 {
    s16 x;
    s16 y;
    s16 z;
    s16 a;
    s16 b;
    s16 c;
} Vec6;

typedef struct Thing {
    char pad0[6];
    u16 timer;                          // frame counter of the sequence
    char pad8[2];
    s16 duration;                       // length of the sequence in 2-frame units
    u16 objIds01;                       // room objects 0 (high byte) and 1 (low byte) to reveal, 0xFF = none
    u16 objIds23;                       // room objects 2 and 3 to reveal, 0xFF = none
    u16 objIds45;                       // room objects 4 and 5 to reveal, 0xFF = none
    u16 objIds67;                       // room objects 6 and 7 to reveal, 0xFF = none
    u16 interval;                       // reveal interval in 2-frame units (duration / object count); the first reveal comes half an interval in
} Thing;

typedef struct RotateBarInitEntry {
    u8 pad0[0x18];
    u16 unk18;
    u8 pad1A[0x1E];
} RotateBarInitEntry;

s32 GreatWall_ExtendPairHit_8013FC68(s16 targetScale, Vec3s *pos, s32 side, s32 scale);
s32 GreatWall_RaiseTiltApply_8014019C(Mechanism *self);
s32 GreatWall_CountGrowApply_801404B0(RoomObj *obj, Mechanism *ctl);

// ---- Great Wall -----------------------------------------------------------

// Camera motion hook through D_800AF220_camMotionHooks[1/4/5/6/10/12]; the same address is a different function in other overlays (e.g. PrimitiveBeach_CameraHook_8013D000).
void GreatWall_CameraArcHook_8013D000(s32 cam) {
    #ifdef APE_NATIVE
    SPad *sp = (SPad *)(uintptr_t)psx_scratchpad;
    #else
    SPad *sp = (SPad *)0x1F800000;
    #endif
    u16 aim[3];
    s32 angle;
    s32 ofs;
    s32 max;

    sp->focusX = D_800EC2A0_player.posX;
    sp->focusY = D_800EC2A0_player.posY;
    sp->focusZ = D_800EC2A0_player.posZ;
    Camera_GetAimPoint_8004B914((CameraActor *)cam, 2, (SVECTOR *)aim);
    ofs = (D_800E6980_camZoneBox.centre.vx - (s16)sp->focusX) + D_800E6980_camZoneBox.half.vx;
    max = D_800E6980_camZoneBox.half.vx * 2;
    aim[1] += D_800E6980_camZoneBox.half.vy;

    if (max < ofs) {
        ofs = max - 1;
    } else if (ofs < 0) {
        ofs = 0;
    }

    angle = (ofs << 11) / (D_800E6980_camZoneBox.half.vx * 2);
    // the arc look-at X/Z are overwritten by the player position on the next two lines
    sp->atTargetX = aim[0] + ((rcos(angle) * D_800E6980_camZoneBox.half.vx) / 8 >> 12);
    sp->atTargetZ = aim[2] - ((rsin(angle) * D_800E6980_camZoneBox.half.vz) / 8 >> 12);
    sp->atTargetX = D_800EC2A0_player.posX;
    sp->atTargetZ = D_800EC2A0_player.posZ;
    sp->atTargetY = aim[1] - 0x1EA;
    Camera_EaseAt_80047578((CameraActor *)cam, 4, 4, 4);
    sp->eyeTargetX = aim[0] + ((rcos(angle) * D_800E6980_camZoneBox.half.vx) >> 12);
    sp->eyeTargetZ = aim[2] - ((rsin(angle) * D_800E6980_camZoneBox.half.vz) >> 12);
    sp->eyeTargetY = aim[1] - 0x400;
    Camera_EaseEye_80047484((CameraActor *)cam, 4, 4, 4);
}

void GreatWall_CameraSideHook_8013D20C(MyActor *cam) {
    #ifdef APE_NATIVE
    SVECTOR *sp = (SVECTOR *)(uintptr_t)psx_scratchpad;
    #else
    SVECTOR *sp = (SVECTOR *)0x1F800000;
    #endif
    SVECTOR pos;
    SVECTOR dir;
    MATRIX mtx;
    s32 radius;

    sp[2].vx = D_800EC2A0_player.posX;
    sp[2].vy = D_800EC2A0_player.posY;
    sp[2].vz = D_800EC2A0_player.posZ;
    Camera_GetAimPoint_8004B914((CameraActor *)cam, 2, &pos);
    dir.vy = 0;
    dir.vx = (u16)sp[2].vz - (u16)pos.vz;
    dir.vz = (u16)pos.vx - (u16)sp[2].vx;
    VectorNormalSS(&dir, &dir);
    Matrix_Identity_8004639C(&mtx);
    RotMatrixY(0x5B, &mtx);
    ApplyMatrixSV(&mtx, &dir, &dir);
    radius = 0x514;
    sp[1].vy = (u16)sp[2].vy + 0x100;
    sp[0].vy = (u16)sp[2].vy - 0x3E8;
    sp[1].vx = (u16)sp[2].vx + ((dir.vx * radius) >> 12);
    sp[1].vz = (u16)sp[2].vz + ((dir.vz * radius) >> 12);
    sp[0].vx = (u16)sp[2].vx - ((dir.vx * radius) >> 12);
    sp[0].vz = (u16)sp[2].vz - ((dir.vz * radius) >> 12);
    Camera_EaseAt_80047578((CameraActor *)cam, 2, 0x10, 2);
    Camera_EaseEye_80047484((CameraActor *)cam, 2, 0x10, 2);
}

// Also called by main Mechanism_Signal_8005B8A0 (cmd 2) when the room is 0x29.
void GreatWall_HitEffect_8013D358(s16 x, s32 y, s16 z) {
    s16 pos[3];
    s16 dir[3];

    pos[0] = x;
    pos[1] = y - 0x80;
    dir[2] = -0x1000;
    pos[2] = z;
    dir[0] = 0;
    dir[1] = 0;
    Effect_SpawnRings_800702E4((SVECTOR *)pos, (RingEffect *)D_80141B54_hitRings, 1, 4, (SVECTOR *)dir);
    Effect_Spawn_80069918(EFFECT_FLASH_BLUE, pos);
}

// ---- Zako type 0x3D -------------------------------------------------------

void ZakoAI_Type3D_LandDust_8013D3BC(s16 x, s16 y, s16 z) {
    Vec3s pos;
    s16 by;
    int i;

    by = Ground_GetHeight_80043420(x, y, z) - 0x10;
    pos.x = x;
    pos.y = by;
    pos.z = z;
    Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)D_80141B00_type3DLandRings, 1, 4, 0);

    for (i = 0x18; i >= 0; i--) {
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        pos.x = x + (((D_800AE9D0_rand1 >> 8) - 0x80) * 2);
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        pos.y = by + (D_800AE9D0_rand1 >> 0xB);
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        pos.z = z + (((D_800AE9D0_rand1 >> 8) - 0x80) * 2);
        Effect_Spawn_80069918(0x16, &pos);
    }
}

// ---- Zako type 0x0D -------------------------------------------------------

void ZakoAI_Type0D_MoveShot_8013D4F0(Zako *z) {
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

void ZakoAI_Type0D_FireShot_8013D5C0(Zako *z) {
    if (!((z->flags.w >> 2) & 1)) {
        if (z->anim == 2) {
            if (z->animFrame == z->animTable[z->anim].start + 7) {
                z->velX = ((z->dir.vx * 0xF) >> 0xB);
                z->velY = ((z->dir.vy * 0xF) >> 0xB);
                z->velZ = ((z->dir.vz * 0xF) >> 0xB);
                z->unkBC = z->posX + (z->velX * 2);
                z->unkBE = z->posY + (z->velY * 2);
                z->unkC0 = z->posZ + (z->velZ * 2);
                Obj_PlaySE_80055424(z, 0x4D);
                z->unk8F = 1;
                z->flags.w |= 1;
            }
        }
    }
}

s32 ZakoAI_Type0D_PlayerInRange_8013D6BC(Zako *z) {
    return Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->searchRadius) == 0;
}

void ZakoAI_Type0D_StartAttack_8013D6F0(Zako *z) {
    if (ZakoAI_Type0D_PlayerInRange_8013D6BC(z) != 0) {
        z->state = ZAKO_T0D_STATE_ATTACK;
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
        Obj_PlaySE_80055424(z, SE_ZAKO_START_ATTACK);
        z->unk8F = 0;
    }
}

void ZakoAI_Type0D_AimAtPlayer_8013D744(Zako *z) {
    SVECTOR *vec;

    z->dir.vx = D_800EC2A0_player.posX - z->posX;
    z->dir.vy = D_800EC2A0_player.posY - z->posY;
    z->dir.vz = D_800EC2A0_player.posZ - z->posZ;
    vec = &z->dir;
    VectorNormalSS(vec, vec);
}

void ZakoAI_Type0D_Update_8013D7AC(Zako *z) {
    u16 homeY;
    int state;
    int anim;

    if (z->flags.bits.init == 0) {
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
        z->posY = (s16) homeY;
        z->flags.bits.rotMode = ZAKO_ROT_MODE_DIR;
        z->animFrame = z->animTable[0].start;
        z->flags.bits.init = 1;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    ZakoAI_Type0D_AimAtPlayer_8013D744(z);
    state = z->state;
    switch (state) {
    case ZAKO_T0D_STATE_WAIT:
        if (z->countdown == 0) {
            ZakoAI_Type0D_StartAttack_8013D6F0(z);
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            if (z->countdown != 0) {
                z->countdown = z->countdown - 1;
            }
        }
        break;
    case ZAKO_T0D_STATE_ATTACK:
        ZakoAI_Type0D_FireShot_8013D5C0(z);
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

    ZakoAI_Type0D_MoveShot_8013D4F0(z);
    Zako_PlayCycleSE_80054240(z);
}

// ---- Zako type 0x45 -------------------------------------------------------

void ZakoAI_Type45_AddHitSphere_8013D98C(Zako *z) {
    Zako_AddHitSphereNear_80058240(z, 0x12C, z->posX, (z->posY - 0x12C), z->posZ, 0xA01, 0x200);
}

void ZakoAI_Type45_Update_8013D9D8(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 0x190;
        obj->velZ = 0;
        obj->velY = 0;
        obj->velX = 0;
        obj->unk8F = 0;
        obj->radius = 1;
        obj->height = 0x320;
        obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        obj->attack = 1;
        obj->orbitAngle = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->pathIdx = 1;
        obj->flags.w &= ~ZAKO_FLAG_PATH_BACK;
        Zako_WarpToPathPoint_80058658(PTOI(int, obj), 0);
        Zako_FacePathPoint_8005868C(obj, 1);
        obj->velY = 0x64;
        obj->homeY = obj->posY;
        obj->posY += 0x3E8;
        obj->state = ZAKO_T45_STATE_RISE;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    switch (obj->state) {
    case ZAKO_T45_STATE_RISE:
        obj->velY -= 7;
        obj->posY += obj->velY;
        if (obj->homeY >= obj->posY) {
            obj->posY = obj->homeY;
            obj->state = ZAKO_T45_STATE_WAIT;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
        }

        ZakoAI_Type45_AddHitSphere_8013D98C(obj);
        break;
    case ZAKO_T45_STATE_WAIT:
        ZakoAI_Type45_AddHitSphere_8013D98C(obj);

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->loopSE = Sound_AddLoopEntry_8008850C(0x707C, 0x1000, &obj->posX);
            obj->state = ZAKO_T45_STATE_FOLLOW_PATH;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
        }
        break;
    case ZAKO_T45_STATE_FOLLOW_PATH:
        Zako_FollowPath_800585F0(obj, 0x28, 0, 1);

        if (obj->pathIdx == 0) {
            obj->state = ZAKO_T45_STATE_FALL;
            obj->velY = 0;
            obj->turnLeft = 0;
            Obj_Countdown_800558AC(obj, 0x14);
        } else {
            Obj_ApplyVelocity_80055510(obj);
        }

        ZakoAI_Type45_AddHitSphere_8013D98C(obj);
        break;
    case ZAKO_T45_STATE_FALL:
        obj->velY += 8;
        Obj_ApplyVelocity_80055510(obj);

        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            Sound_FreeLoopSlot_800881F8(obj->loopSE);
            D_800E7860_zakoGen.live--;
            Zako_Kill_80051EB8(obj, 0);
        }
        break;
    }
}

// ---- Zako type 0x3D -------------------------------------------------------

void ZakoAI_Type3D_Update_8013DC64(Zako *e) {
    s32 state;
    u32 flags;
    u16 frame;
    u16 base;

    if (!((e->flags.w >> 3) & 1)) {
        e->attack = 1;
        e->collFlags = -0x7DFD;
        e->radius = 0xC8;
        e->shadowSize = 0xC8;
        e->anim = 0;
        e->flags.w &= ~ZAKO_FLAG_HITTABLE;
        e->animFrame = e->animTable[0].start;
        e->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(e, e->radius);
    state = e->state;
    switch (state) {
    case ZAKO_T3D_STATE_LOWER:
        if (e->animFrame >= e->animTable[e->anim].end) {
            e->state = ZAKO_T3D_STATE_DOWN;
            e->anim = state;
            e->animFrame = e->animTable[1].start;
            Obj_PlaySE_80055424(e, 0x79);
            e->flags.w &= ~1;
            e->hit[0] = Zako_AddHitSphereNear_80058240(e, 0xFA, e->posX, e->posY, e->posZ, 0xA01, 0x203);
            ZakoAI_Type3D_LandDust_8013D3BC(e->posX, e->posY, e->posZ);
        }
        break;
    case ZAKO_T3D_STATE_DOWN:
        if (Zako_PopHitResult_8005830C(e, 0) == CONTACT_ATTACK_LANDED) {
            e->flags.w |= 1;
        }

        flags = e->flags.w;
        if (!(flags & 1)) {
            base = e->animTable[e->anim].start;
            frame = e->animFrame;
            if (frame == base + 1) {
                e->flags.w = flags | (ZAKO_FLAG_COLL_OFF | ZAKO_FLAG_HAS_COLL);
                Zako_EnableCollision_80051DEC(e);
            } else if (frame == base + 0x2A) {
                Zako_DisableCollision_80051E54(e);
                e->flags.w &= ~ZAKO_FLAG_HAS_COLL;
                e->flags.w &= ~ZAKO_FLAG_COLL_OFF;
            }
        }

        if (e->animFrame >= e->animTable[e->anim].end) {
            Zako_Kill_80051EB8(e, 0);
            D_800E7860_zakoGen.live--;
        }
        break;
    }
}

// ---- Zako type 0x34 -------------------------------------------------------

void ZakoAI_Type34_AttackNear_8013DE8C(Zako *actor)
{
    if (actor->anim == 4) {
        if (actor->animFrame == actor->animTable[actor->anim].end) {
            actor->anim = 2;
            actor->animFrame = actor->animTable[2].start;
        }
    } else if (Player_WithinXZ_80057114(actor->posX, actor->posZ, 200)) {
        actor->anim = 4;
        actor->animFrame = actor->animTable[4].start;
    }

    Zako_AddHitSphereNear_80058240(actor, 100, actor->posX, actor->rootTrans[1],
                  actor->posZ, 1, 0x202);
}

void ZakoAI_Type34_Patrol_8013DF50(Zako *z) {
    s32 len;
    s32 idx;
    s32 cur;

    if (Zako_MoveToPathPoint_80058420(z, z->pathIdx, 1, 0x32) != 0) {
        if ((z->flags.w >> 6) & 1) {
            idx = z->pathIdx;
            if ((idx & 0xFF) == 0) {
                z->pathIdx = idx + 1;
                z->state = ZAKO_T34_STATE_PATH_END;
                z->anim = 3;
                z->flags.w &= ~ZAKO_FLAG_PATH_BACK;
                z->animFrame = z->animTable[3].start;
                return;
            }

            z->pathIdx = idx - 1;
        } else {
            len = z->pathLen;
            cur = z->pathIdx;
            if (cur == len - 1) {
                z->pathIdx = len - 2;
                z->state = ZAKO_T34_STATE_PATH_END;
                z->anim = 3;
                z->flags.w |= ZAKO_FLAG_PATH_BACK;
                z->animFrame = z->animTable[3].start;
                return;
            }

            z->pathIdx = cur + 1;
        }
    }

    Obj_ApplyVelocity_80055510(z);
}

s32 ZakoAI_Type34_SeesPlayer_8013E044(Zako *z) {
    s32 seen;

    seen = 0;

    if (Player_WithinXZ_80057114(z->posX, z->posZ, 0x1200) != 0) {
        seen = Zako_IsInViewCone_800565E4(z, 0x5A, 0xB50,
                               (s16) (D_800EC2A0_player.posX - z->posX),
                               (s16) (D_800EC2A0_player.posZ - z->posZ)) != 0;
    }

    return seen;
}

void ZakoAI_Type34_Update_8013E0D0(Zako *z) {
    s16 *p;
    s16 *q;
    u32 r;
    AnimRange *e;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x16;
        e = z->animTable;
        // four nested do/while(0) (fewer is not enough): keep z->path loaded here and reloaded for q; needed for the byte match
        do { do { do { do { p = (s16 *)(z->path); } while (0); } while (0); } while (0); } while (0);
        z->pathIdx = 0;
        z->anim = 0;
        z->animFrame = e->start;
        z->posX = p[0];
        z->posY = p[1];
        z->posZ = p[2];
        q = (s16 *)z->path;
        Obj_TurnToward_8005687C(z, q[4] - z->posX, q[6] - z->posZ, 0, z->turnSpeed);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    switch (z->state) {
    case ZAKO_T34_STATE_WATCH:
        if (ZakoAI_Type34_SeesPlayer_8013E044(z)) {
            z->state = ZAKO_T34_STATE_NOTICE;
            z->anim = 1;
            z->animFrame = z->animTable[1].start;
        }
        break;
    case ZAKO_T34_STATE_NOTICE:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T34_STATE_MOVE;
            z->anim = 2;
            z->animFrame = z->animTable[2].start;
        }
        break;
    case ZAKO_T34_STATE_MOVE:
        ZakoAI_Type34_AttackNear_8013DE8C(z);
        ZakoAI_Type34_Patrol_8013DF50(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            { s32 *tb = D_80141BA8_type34Se; r = D_800AE9D0_rand1 * 5 + 1; D_800AE9D0_rand1 = r; Obj_PlaySE_80055424(z, tb[(r >> 8) & 1]); }
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            Obj_Countdown_800558AC(z, (D_800AE9D0_rand1 >> 11) + 0x1E);
        }
        break;
    case ZAKO_T34_STATE_PATH_END:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T34_STATE_TURN;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Obj_TurnToward_8005687C(z, -z->dir.vx, -z->dir.vz, 0, z->turnSpeed);
        }
        break;
    case ZAKO_T34_STATE_TURN:
        if (z->turnLeft == 0) {
            z->state = ZAKO_T34_STATE_WATCH;
        }
        break;
    }
}

// ---- Zako type 0x25 -------------------------------------------------------

void ZakoAI_Type25_BuzzSE_8013E358(Zako *z) {
    if (Player_WithinXZ_80057114(z->posX, z->posZ, 0x800) != 0) {
        if ((D_800EC410_game.frame & 3) == 0) {
            Obj_PlaySE_80055424(z, 0x12);
        }
    }
}

void ZakoAI_Type25_Fire_8013E3AC(Zako *z) {
    SVECTOR pos;

    pos.vx = z->posX + ((z->dir.vx * 65) >> 10);
    pos.vy = z->posY + 0x64;
    pos.vz = z->posZ + ((z->dir.vz * 65) >> 10);
    EnemyShot_Spawn_80059324(&pos, z, 0xA, 1);
    Obj_PlaySE_80055424(z, 0x64);
    Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &pos);
}

s32 ZakoAI_Type25_ClampMag_8013E43C(s32 value, s32 limit) {
    s32 magnitude;

    magnitude = abs(value);
    if (limit >= magnitude) {
        return value;
    }

    if (value > 0) {
        return limit;
    }

    return -limit;
}

void ZakoAI_Type25_Accelerate_8013E46C(s16 *vel, s16 *out, s32 delta, s32 maxVel, s32 step) {
    s16 v;

    *vel = v = *vel + ZakoAI_Type25_ClampMag_8013E43C(delta, step);
    if (v > maxVel) {
        *vel = maxVel;
    } else if (v < -maxVel) {
        *vel = -maxVel;
    }

    *out = *vel;

    if (*vel < 0) {
        *vel = *vel + 1;
    } else if (*vel > 0) {
        *vel = *vel - 1;
    }
}

void ZakoAI_Type25_BobToY_8013E51C(Zako* self, s32 targetY) {
    s32 bob;

    bob = (rsin(((D_800EC410_game.frame % 60) * 4096 / 60)) * 50) >> 12;
    ZakoAI_Type25_Accelerate_8013E46C(&self->unkA8, &self->velY, targetY - self->posY + bob, 0x14, 4);
}

void ZakoAI_Type25_StartOrbit_8013E5C4(Zako *z) {
    z->state = ZAKO_T25_STATE_WAIT;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->turnSpeed = 0x5B;
    Obj_Countdown_800558AC(z, 0x3C);
}

s32 ZakoAI_Type25_CheckGiveUp_8013E604(Zako *z) {
    Player *p;

    if (Math_InSquareXZ_80056E9C(z->posX - z->homeX, z->posZ - z->homeZ, z->areaRadius + 0x400) != 0) {
        p = &D_800EC2A0_player;
        if (Zako_GetGroundY_80056C78(z, 0, 0, 0) >= p->posY) {
            if (z->homeY < p->posY) {
                return 0;
            }
        }
    }

    ZakoAI_Type25_StartOrbit_8013E5C4(z);
    return 1;
}

void ZakoAI_Type25_RampSpeed_8013E6A8(s16 *speed, s32 maxSpeed, s32 accel) {
    if (accel != 0) {
        if (*speed < maxSpeed * 8) {
            *speed += 10;
        }
    } else {
        *speed -= 5;
        if (*speed < 0) {
            *speed = 0;
        }
    }
}

void ZakoAI_Type25_Chase_8013E6F8(Zako *z) {
    s32 dx;
    s32 dz;
    s32 limit;

    limit = 0x9C3F;
    dx = D_800EC2A0_player.posX - z->posX;
    dz = D_800EC2A0_player.posZ - z->posZ;
    if (((dx * dx) + (dz * dz)) <= limit) {
        ZakoAI_Type25_RampSpeed_8013E6A8(&z->scaleZ, 0x14, 0);

        if (z->state != ZAKO_T25_STATE_ATTACK) {
            z->state = ZAKO_T25_STATE_ATTACK;
            Obj_Countdown_800558AC(z, 0x3C);
        }
    } else {
        ZakoAI_Type25_RampSpeed_8013E6A8(&z->scaleZ, 0x14, 1);
        Obj_TurnToward_8005687C(z, dx, dz, 0, z->turnSpeed);
    }

    Zako_SetForwardVel_80056220(z, ((u16)z->scaleZ << 0x10) >> 0x13);
}

void ZakoAI_Type25_Update_8013E7E8(Zako *actor) {
    Player *ptr;

    if (((actor->flags.w >> 3) & 1) == 0) {
        actor->attack = 1;
        actor->collFlags = COLLSHAPE_KNOCK_SLIDE | 3;
        actor->shadowSize = 0x32;
        actor->radius = 0x96;
        actor->height = 0x82;
        actor->turnSpeed = 0x5B;
        actor->hitAnim = 2;
        actor->drops = 5;
        actor->unkA8 = 0;
        Zako_InitOrbit_80055F3C(actor, 0xC);
        ZakoAI_Type25_StartOrbit_8013E5C4(actor);
        actor->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(actor, actor->radius);
    ZakoAI_Type25_BuzzSE_8013E358(actor);

    switch (actor->state) {
    case ZAKO_T25_STATE_WAIT:
        Zako_OrbitHome_80055E8C(actor, 0xC);
        ZakoAI_Type25_BobToY_8013E51C(actor, actor->homeY);
        Obj_ApplyVelocity_80055510(actor);

        if (Obj_Countdown_800558AC(actor, -1) == 0) {
            if (Player_WithinXZ_80057114(actor->posX, actor->posZ, 0x500) != 0) {
                ptr = &D_800EC2A0_player;
                if (Zako_GetGroundY_80056C78(actor, 0, 0, 0) >= ptr->posY) {
                    if (actor->posY < ptr->posY) {
                        actor->state = ZAKO_T25_STATE_CHASE;
                        actor->scaleZ = 0;
                    }
                }
            }
        }
        break;
    case ZAKO_T25_STATE_CHASE:
        ZakoAI_Type25_Chase_8013E6F8(actor);
        ZakoAI_Type25_BobToY_8013E51C(actor, D_800EC2C8_playerPosY - 0x200);
        Obj_ApplyVelocity_80055510(actor);
        ZakoAI_Type25_CheckGiveUp_8013E604(actor);
        break;
    case ZAKO_T25_STATE_ATTACK:
        ZakoAI_Type25_Chase_8013E6F8(actor);
        ZakoAI_Type25_BobToY_8013E51C(actor, D_800EC2C8_playerPosY - 0x200);
        Obj_ApplyVelocity_80055510(actor);

        if (ZakoAI_Type25_CheckGiveUp_8013E604(actor) == 0) {
            if (Obj_Countdown_800558AC(actor, -1) == 0) {
                if (actor->anim == 1) {
                    if (actor->animFrame == actor->animTable[actor->anim].start + 0x13) {
                        ZakoAI_Type25_Fire_8013E3AC(actor);
                    }

                    if (actor->animFrame >= actor->animTable[actor->anim].end) {
                        ZakoAI_Type25_StartOrbit_8013E5C4(actor);
                    }
                } else {
                    if (actor->animFrame >= actor->animTable[actor->anim].end) {
                        actor->anim = 1;
                        actor->animFrame = actor->animTable[1].start;
                    }
                }
            }
        }
        break;
    }
}

// ---- Zako type 0x19 -------------------------------------------------------

void ZakoAI_Type19_StartLoopSE_8013EA9C(Zako *obj) {
    if (obj->loopSE == -1) {
        obj->loopSE = Sound_AddLoopEntry_8008850C(0x705D, 0x1000, &obj->posX);
    }
}

void ZakoAI_Type19_StopLoopSE_8013EADC(Zako *z) {
    s8 slot;

    slot = z->loopSE;
    if (slot != -1) {
        Sound_FreeLoopSlot_800881F8(slot);
    }

    z->loopSE = -1;
}

void ZakoAI_Type19_StartLightColumn_8013EB20(Zako *z) {
    SVECTOR fxPos;
    SVECTOR pos;

    memset(&pos, 0, 8);
    pos.vx = z->posX;
    pos.vy = z->posY;
    pos.vz = z->posZ;
    fxPos = pos;
    Effect_StartLightColumn_8006B37C((Bytes8 *)&fxPos);
}

void ZakoAI_Type19_Update_8013EB9C(Zako *z) {
    s32 state;

    if (!((z->flags.w >> 3) & 1)) {
        z->radius = 0xFA;
        z->height = 0x200;
        z->loopSE = -1;
        z->state = ZAKO_T19_STATE_IDLE;
        z->shadowSize = 0;
        z->anim = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->animFrame = z->animTable[0].start;
        Zako_DisableCollision_80051E54(z);
        Zako_SetTypeModel_80052058(z, 0x84);
        z->scaleX = 0;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    if (z->monkeySignal == ZAKO_SIGNAL_MONKEY_ENTER_NODE) {
        z->state = ZAKO_T19_STATE_OPENING;
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
        Zako_EnableCollision_80051DEC(z);
        Zako_SetTypeModel_80052058(z, 0x84);
        Obj_PlaySE_80055424(z, 0x5C);
    }

    z->monkeySignal = 0;
    Zako_EmptyStub_80058154(z, z->radius);
    state = z->state;
    switch (state) {
    case ZAKO_T19_STATE_IDLE:
        break;
    case ZAKO_T19_STATE_OPENING:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T19_STATE_LIGHT;
            z->anim = state;
            z->animFrame = z->animTable[2].start;
            z->scaleX = 0x12C;
            ZakoAI_Type19_StartLoopSE_8013EA9C(z);
            ZakoAI_Type19_StartLightColumn_8013EB20(z);
        }
        break;
    case ZAKO_T19_STATE_LIGHT:
        if (z->scaleX != 0) {
            z->scaleX--;
        } else {
            z->state = ZAKO_T19_STATE_CLOSING;
            z->anim = state;
            z->animFrame = z->animTable[3].start;
            ZakoAI_Type19_StopLoopSE_8013EADC(z);
            Obj_PlaySE_80055424(z, 0x5E);
        }
        break;
    case ZAKO_T19_STATE_CLOSING:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T19_STATE_IDLE;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Zako_SetTypeModel_80052058(z, 0x19);
            Zako_DisableCollision_80051E54(z);
        }
        break;
    }
}

// ---- Mechanisms -----------------------------------------------------------

// Mechanism fields as Mechanism_ShuttleInit_8013EDB8 uses them:
//   unk16 (loopSE): Sound_PlayLooped handle for SE 0x7D, -1 = none
s32 Mechanism_ShuttleInit_8013EDB8(Mechanism *self) {
    self->unk16 = -1;
    self->state = SHUTTLE_OUT;
    self->unk6 = 0;
    return 0;
}

// Mechanism fields as Mechanism_ShuttleUpdate_8013EDD0 uses them:
//   unkA (steps): flip point: the run reverses when the box's unk32 step counter reaches steps * 2 + 1
//   unk16 (loopSE): Sound_PlayLooped handle for SE 0x7D, -1 = none
s32 Mechanism_ShuttleUpdate_8013EDD0(Mechanism *self) {
    RoomObj *obj;
    SVECTOR pos;
    s32 t;

    obj = &D_800EC410_game.roomObjs[self->roomObj];

    switch (self->state) {
    case SHUTTLE_OUT:
        if (obj->unk32 >= self->unkA * 2 + 1) {
            t = -obj->unk2A;
            obj->unk2A = t;
            self->state = SHUTTLE_BACK;
        }
        break;
    case SHUTTLE_BACK:
        if (obj->unk32 == 1) {
            t = -obj->unk2A;
            obj->unk2A = t;
            self->state = SHUTTLE_OUT;
        }
        break;
    }

    if (D_800EC410_game.transitionReq.b == TRANSITION_ARRIVAL || D_800E69C8_camRadarView == 1) {
        pos = D_800EC410_game.cameraEye;
    } else {
        pos.vx = D_800EC2A0_player.posX;
        pos.vy = D_800EC2A0_player.posY;
        pos.vz = D_800EC2A0_player.posZ;
    }

    if (Vec_Length_80046638(pos.vx - obj->x, pos.vy - obj->y, pos.vz - obj->z) < 0x1800) {
        if (self->unk16 < 0) {
            self->unk16 = Sound_PlayLooped_800879B8(1, SE_SHUTTLE);
        } else {
            Sound_SetSEPosVolume_80087C0C(SE_SHUTTLE, self->unk16, 0x1800, obj);
        }
    } else if (self->unk16 >= 0) {
        Sound_StopSE_80088144(SE_SHUTTLE, self->unk16);
        self->unk16 = -1;
    }

    return 0;
}

// Mechanism fields as Mechanism_WobbleOnHitInit_8013EFA0 uses them:
//   unk6 (timer): wobble countdown, loaded from unkA on a hit
s32 Mechanism_WobbleOnHitInit_8013EFA0(Mechanism *self) {
    self->state = WOBBLEONHIT_STILL;
    self->unk6 = 0;
    return 0;
}

// Zako_TriggerGenerator_80052D0C(1) arms the ZAKO generator (D_800E78A2_zakoGenTrigger); this overlay's types 0x3D and 0x45 decrement D_800E7860_zakoGen.live when they remove themselves (0x3D at the end of its ZAKO_T3D_STATE_DOWN animation, 0x45 after its path); in room 0x29 (generator mode 3) the hit triggers Zako_Generator3, which spawns type 0x3D in pairs (seen in game).
s32 Mechanism_WobbleOnHitUpdate_8013EFB0(Mechanism *se) {
    MATRIX mtx;
    SVECTOR rot;
    RoomObj *obj;
    s32 angle;

    angle = 0;
    obj = &D_800EC410_game.roomObjs[se->roomObj];

    switch (se->state) {
    case WOBBLEONHIT_STILL:
        if (obj->contact >= 0) {
            se->state = WOBBLEONHIT_WOBBLE;
            se->unk6 = se->unkA;
            Sound_PlaySEAt_80087AF8(0xAC, (Vec3u *)obj);
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            GreatWall_HitEffect_8013D358(obj->x, obj->y, obj->z);
            Zako_TriggerGenerator_80052D0C(1);
        }
        break;
    case WOBBLEONHIT_WOBBLE:
        se->unk6 = se->unk6 - 1;
        if (se->unk6 < 0) {
            se->state = WOBBLEONHIT_STILL;
            se->unk6 = 0;
        }

        angle = ((-(se->unk6 << 9) / se->unkA) *
                  rsin((se->unk6 << 13) / se->unkA)) / 4096;
        break;
    }

    if (se->unkC >= 0) {
        rot.vy = 0;
        rot.vz = 0;
        rot.vx = angle;
        RotMatrixZYX(&rot, &mtx);
        *(MATRIX *)D_800B4E24_roomModels[se->unkC].rotOrMtx = mtx;
    }

    return 0;
}

// Mechanism fields as Mechanism_CarriedHazardInit_8013F1C0 uses them:
//   unkA (carrier): room object it follows (index into roomObjs)
//   unkC (carrierStartX): the carrier's x copied at init and never updated; every frame Update adds carrier x - this to the object and its model
//   unkE (carrierStartY): the carrier's y copied at init and never updated; every frame Update adds carrier y - this to the object and its model
//   unk10 (carrierStartZ): the carrier's z copied at init and never updated; every frame Update adds carrier z - this to the object and its model
//   unk14 (loopSE): Sound_PlayLooped handle for SE 0xB2
s32 Mechanism_CarriedHazardInit_8013F1C0(Mechanism *self) {
    RoomObj *carrier;

    carrier = D_800EC410_game.roomObjs;
    self->state = 0;
    self->unk6 = 0;
    carrier += self->unkA;
    self->unkC = carrier->x;
    self->unkE = carrier->y;
    self->unk10 = carrier->z;
    self->unk14 = Sound_PlayLooped_800879B8(1, 0xB2);
    return 0;
}

// Mechanism fields as Mechanism_CarriedHazardUpdate_8013F240 uses them:
//   unkA (carrier): room object it follows (index into roomObjs)
//   unkC (carrierStartX): the carrier's x copied at init and never updated; every frame Update adds carrier x - this to the object and its model
//   unkE (carrierStartY): the carrier's y copied at init and never updated; every frame Update adds carrier y - this to the object and its model
//   unk10 (carrierStartZ): the carrier's z copied at init and never updated; every frame Update adds carrier z - this to the object and its model
//   unk14 (loopSE): Sound_PlayLooped handle for SE 0xB2
s32 Mechanism_CarriedHazardUpdate_8013F240(Mechanism *self, s32 unused) {
    Vec6 box;
    RoomObj *objs;
    RoomObj *obj;
    RoomObj *carrier;
    s32 kind;

    objs = D_800EC410_game.roomObjs;
    obj = &objs[self->roomObj];
    carrier = &objs[self->unkA];
    obj->x += carrier->x - self->unkC;
    obj->y += carrier->y - self->unkE;
    obj->z += carrier->z - self->unk10;

    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].posX += carrier->x - self->unkC;
        D_800B4E24_roomModels[obj->model].posY += carrier->y - self->unkE;
        D_800B4E24_roomModels[obj->model].posZ += carrier->z - self->unk10;
    }

    Sound_SetSEPosVolume_80087C0C(0xB2, self->unk14, 0x1000, obj);
    kind = 3;

    if (obj->z < D_800EC2CC_playerPosZ) {
        kind = 2;
    }

    box.x = obj->x;
    box.y = obj->y + obj->sizeY;
    box.z = obj->z;
    box.a = obj->sizeX + 0x60;
    box.b = obj->sizeY * 2;
    box.c = obj->sizeZ + 0x60;
    Mechanism_HazardBox_80091E04(kind, (struct HazardArea *)&box, 0x80);
    return 0;
}

// Mechanism fields as Mechanism_PassCaptureInit_8013F3F8 uses them:
//   unk6 (inside): 1 while Spike is within radius of the pass entry's object
//   unk8 (watchEntry): spawn entry whose unk6 != 0 during a capture (playerMode 8) moves state 1 -> 2; already non-zero at init skips to state 3
//   unkA (passEntry): spawn entry whose object Spike passes; set to state 2 when passed, 5 at the end
//   unkC (target): first spawn entry started at the end (state 1, links running, model shown)
//   unkE (target2): second spawn entry started at the end
//   unk10 (radius): distance from the pass object that counts as near
s32 Mechanism_PassCaptureInit_8013F3F8(Mechanism *self) {
    s32 sub;
    s32 flag;
    Mechanism *entry;
    s32 idx;
    RoomObj *obj;

    sub = self->unk8;
    flag = 0;
    self->state = PASSCAPTURE_WAIT;
    self->unk6 = 0;

    if (sub >= 0) {
        entry = &D_800EC410_game.mechanisms[sub];
        flag = entry->unk6;
    }

    if (flag != 0) {
        idx = self->unkC;
        if (idx >= 0) {
            entry = &D_800EC410_game.mechanisms[idx];
            entry->state = MOVESTEPS_RUN;
            obj = &D_800EC410_game.roomObjs[entry->roomObj];
            sub = obj->model;
            if (sub >= 0) {
                D_800B4E24_roomModels[sub].areaMask = 0xFFFF;
            }

            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        }

        idx = self->unkE;
        if (idx >= 0) {
            entry = &D_800EC410_game.mechanisms[idx];
            entry->state = MOVESTEPS_RUN;
            obj = &D_800EC410_game.roomObjs[entry->roomObj];
            sub = obj->model;
            if (sub >= 0) {
                D_800B4E24_roomModels[sub].areaMask = 0xFFFF;
            }

            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        }

        Camera_SetAllZonesPersistent_8004BD2C();
        self->state = PASSCAPTURE_DONE;
    }

    return 0;
}

// Mechanism fields as Mechanism_PassCaptureUpdate_8013F584 uses them:
//   unk6 (inside): 1 while Spike is within radius of the pass entry's object
//   unk8 (watchEntry): spawn entry whose unk6 != 0 during a capture (playerMode 8) moves state 1 -> 2; already non-zero at init skips to state 3
//   unkA (passEntry): spawn entry whose object Spike passes; set to state 2 when passed, 5 at the end
//   unkC (target): first spawn entry started at the end (state 1, links running, model shown)
//   unkE (target2): second spawn entry started at the end
//   unk10 (radius): distance from the pass object that counts as near
s32 Mechanism_PassCaptureUpdate_8013F584(Mechanism *self) {
    Mechanism *entry;
    RoomObj *obj;
    s16 idx;
    s16 objZ;
    s32 dx;
    s32 dz;
    s32 dist;
    s16 r;

    switch (self->state) {
    case PASSCAPTURE_WAIT:
        idx = self->unkA;
        if (idx < 0) {
            break;
        }

        entry = &D_800EC410_game.mechanisms[idx];
        obj = &D_800EC410_game.roomObjs[entry->roomObj];
        dx = obj->x - D_800EC2A0_player.posX;
        objZ = obj->z;
        dz = objZ - D_800EC2A0_player.posZ;
        dist = (dx * dx) + (dz * dz);

        if (self->unk6 == 0) {
            r = self->unk10;
            if (dist < (r * r)) {
                self->unk6 = 1;
            }
        } else {
            r = self->unk10;
            if ((r * r) < dist) {
                if (objZ < D_800EC2A0_player.posZ) {
                    entry->state = DOOR_RETURNING;

                    if (obj->model >= 0) {
                        D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
                    }

                    self->state = PASSCAPTURE_PASSED;
                }

                self->unk6 = 0;
            }
        }
        break;
    case PASSCAPTURE_PASSED:
        idx = self->unk8;
        if (idx < 0) {
            break;
        }

        entry = &D_800EC410_game.mechanisms[idx];
        if (entry->unk6 == 0) {
            break;
        }

        if (D_800EC410_game.playerMode != PLAYER_MODE_CAPTURE) {
            break;
        }

        self->state = PASSCAPTURE_REACHED;
        self->unk6 = 0;
        break;
    case PASSCAPTURE_REACHED:
        if (D_800EC410_game.playerMode != PLAYER_MODE_NORMAL) {
            break;
        }

        idx = self->unkC;
        if (idx >= 0) {
            entry = &D_800EC410_game.mechanisms[idx];
            entry->state = MOVESTEPS_RUN;
            obj = &D_800EC410_game.roomObjs[entry->roomObj];
            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
            }

            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        }

        idx = self->unkE;
        if (idx >= 0) {
            entry = &D_800EC410_game.mechanisms[idx];
            entry->state = MOVESTEPS_RUN;
            obj = &D_800EC410_game.roomObjs[entry->roomObj];
            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
            }

            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        }

        idx = self->unkA;
        if (idx >= 0) {
            entry = &D_800EC410_game.mechanisms[idx];
            entry->state = DOOR_MOVING;
        }

        Camera_SetAllZonesPersistent_8004BD2C();
        self->state = PASSCAPTURE_DONE;

        if (D_800EC410_game.gameMode != GAME_MODE_TIME_ATTACK) {
            EventCam_Start_8004D3BC(0);
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
        }
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_ExtendPairInit_8013F8D4 uses them:
//   unk6: the target scale while extending (0x2AA pulse, 0x1000 thrust; Update states 1/3 stop at it) and a countdown in states 5/6; GreatWall_ExtendPairHit only acts while it is 0x1000 and the model's scale is not 0x100, i.e. through the whole thrust, out and back
//   unkE (scaleZ1): z scale of the first model (Update's arr[3]), 0x100 at rest
//   unk10 (scaleZ2): z scale of the second model (Update's arr[4]), 0x100 at rest
//   unk12 (step): scale change per frame
//   unk14: which model moves next: case 0 copies it to state (1 = first model, 3 = second); after a pulse it holds k (3 or 4) and case 5 starts the same model's thrust (3 -> state 1, else state 3); after a thrust it is set to the other model's state (3 or 1), so the two models alternate
s32 Mechanism_ExtendPairInit_8013F8D4(Mechanism *self) {
    self->unkE = 0x100;
    self->unk10 = 0x100;
    self->unk14 = 1;
    self->state = EXTENDPAIR_START;
    self->unk6 = 0;
    self->unk12 = 0;
    return 0;
}

// MechanismList fields as Mechanism_ExtendPairUpdate_8013F8FC uses them:
//   unk6: the target scale while extending (states 1/3 stop at it) and a countdown in states 5/6
//   list[5] (step): scale change per frame
//   list[6]: which model moves next (see Mechanism_ExtendPairInit_8013F8D4)
s32 Mechanism_ExtendPairUpdate_8013F8FC(MechanismList *c) {
    SVECTOR v;
    RoomObj *obj;
    s32 k;

    obj = &D_800EC410_game.roomObjs[c->roomObj];
    D_800B4E24_roomModels[c->list[1]].posX = obj->x;
    D_800B4E24_roomModels[c->list[1]].posY = obj->y - obj->sizeY;
    D_800B4E24_roomModels[c->list[1]].posZ = obj->z + obj->sizeX;
    D_800B4E24_roomModels[c->list[2]].posX = obj->x;
    D_800B4E24_roomModels[c->list[2]].posY = obj->y - obj->sizeY;
    D_800B4E24_roomModels[c->list[2]].posZ = obj->z - obj->sizeX;

    switch (c->state) {
    case EXTENDPAIR_START:
        c->unk6 = 0x2AA;
        c->list[5] = 0x2A;
        c->state = c->list[6];
        break;
    case EXTENDPAIR_FIRST_OUT:
    case EXTENDPAIR_SECOND_OUT:
        k = (c->state == EXTENDPAIR_FIRST_OUT) ? 3 : 4;
        c->list[k] += c->list[5];
        if (c->list[k] >= c->unk6) {
            c->list[k] = c->unk6;

            if (k == 3) {
                c->state = EXTENDPAIR_FIRST_BACK;
            } else {
                c->state = EXTENDPAIR_SECOND_BACK;
            }
        }
        break;
    case EXTENDPAIR_FIRST_BACK:
    case EXTENDPAIR_SECOND_BACK:
        k = (c->state == EXTENDPAIR_FIRST_BACK) ? 3 : 4;
        c->list[k] -= c->list[5];
        if (c->list[k] <= 0x100) {
            c->list[k] = 0x100;

            if (c->unk6 == 0x2AA) {
                c->state = EXTENDPAIR_PAUSE;
                c->unk6 = 0x14;
                c->list[6] = k;
            } else {
                c->state = EXTENDPAIR_REST;
                c->unk6 = 0x23;
                c->list[6] = (k == 3) ? 3 : 1;
            }
        }
        break;
    case EXTENDPAIR_PAUSE:
        if (--c->unk6 < 0) {
            c->state = (c->list[6] == 3) ? EXTENDPAIR_FIRST_OUT : EXTENDPAIR_SECOND_OUT;
            c->unk6 = 0x1000;
            c->list[5] = 0x199;
            Sound_PlaySEAt_80087AF8(0xAD, (Vec3u *)obj);
        }
        break;
    case EXTENDPAIR_REST:
        if (--c->unk6 < 0) {
            c->state = EXTENDPAIR_START;
            c->unk6 = 0;
        }
        break;
    }

    GreatWall_ExtendPairHit_8013FC68(c->unk6, (Vec3s *)&D_800B4E24_roomModels[c->list[1]].posX, -1, c->list[3]);
    GreatWall_ExtendPairHit_8013FC68(c->unk6, (Vec3s *)&D_800B4E24_roomModels[c->list[2]].posX, 1, c->list[4]);
    v.vy = 0x1000;
    v.vx = 0x1000;
    v.vz = c->list[3];
    Matrix_FromScale_800147F0((unsigned short *)&v, (unsigned short *)(D_800B4E24_roomModels[c->list[1]].rotOrMtx));
    v.vz = c->list[4];
    Matrix_FromScale_800147F0((unsigned short *)&v, (unsigned short *)(D_800B4E24_roomModels[c->list[2]].rotOrMtx));
    return 0;
}

// ---- Great Wall -----------------------------------------------------------

s32 GreatWall_ExtendPairHit_8013FC68(s16 targetScale, Vec3s *pos, s32 side, s32 scale) {
    s32 half;
    s32 zpos;
    s16 ypos;
    CollisionShape *shape;
    SVECTOR rot;

    if (scale != 0x100 && targetScale == 0x1000) {
        half = scale / 8;
        zpos = pos->z + side * half;

        if ((pos->x - 0x300) < D_800EC2A0_player.posX && D_800EC2A0_player.posX < (pos->x + 0x300)) {
            ypos = pos->y;
            if (D_800EC2A0_player.posY < (ypos + 0x40) && (ypos - 0x200) < D_800EC2A0_player.posY &&
                ((zpos - half) - 0x40) < D_800EC2A0_player.posZ && D_800EC2A0_player.posZ < (zpos + half + 0x40)) {
                rot.vx = rot.vy = 0;
                rot.vz = side << 12;
                shape = Collision_AllocShape_80072280(D_800EC2A0_player.posX, ypos, zpos, half);
                if (shape != 0) {
                    shape->dir = rot;
                    shape->x = D_800EC2A0_player.posX;
                    shape->y = D_800EC2A0_player.posY - 0x80;
                    shape->z = D_800EC2A0_player.posZ - (side << 7);
                    shape->radius = 0x80;
                    shape->attack = 1;
                    shape->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
                    Collision_Set_80071EA4(6, shape, 0);
                    return 0;
                }
            }
        }
    }

    return 0;
}

// ---- Mechanisms -----------------------------------------------------------

// Not in any handler table or call: when the spawn entry in its +0xC field (watchEntry) reaches state 1 it sets its object's flags 0x8000, sets its own state to 2 and calls Pad_Vibrate, and if the object has a model hides it, spawns Effect_Break_8006AAC0(variant 1) debris and calls Camera_Shake(0). Mechanism_BreakOnTriggerUpdate_801412C4 is the same break except that it reads the watched entry from +8, sets state 1 and shakes the camera even without a model.
// Mechanism fields as Mechanism_BreakOnTriggerAltUpdate_8013FDC8 uses them:
//   state: 0 until the watched entry reaches state 1, then 2 (the Mechanism.state slot of the twin Mechanism_BreakOnTriggerUpdate)
//   unkC (watchEntry): spawn entry whose state 1 breaks this object
s32 Mechanism_BreakOnTriggerAltUpdate_8013FDC8(Mechanism *a) {
    RoomObj *obj;
    Mechanism *entry;
    s16 model;

    if (a->state == 0) {
        entry = D_800EC410_game.mechanisms + a->unkC;
        if (entry->state == 1) {
            obj = &D_800EC410_game.roomObjs[a->roomObj];
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            a->state = 2;
            // Called through a cast where the bytes need it: calls that pass 4 arguments.
            ((void (*)(s32, s32, s32, Mechanism *))Pad_Vibrate_8001418C)(PAD_MOTOR_ON_OFF, 1, 3, a);
            model = obj->model;
            if (model >= 0) {
                D_800B4E24_roomModels[model].areaMask = 0;
                Effect_Break_8006AAC0(obj, obj->model, 1);
                Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            }
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_LowerOnCountInit_8013FEA4 uses them:
//   unk6: zeroed by Init; neither function reads it
//   unk8 (steps): the run ends when the box's unk32 step counter reaches steps * 2 + 1
//   unkA (watchEntry): spawn entry whose count is compared with threshold
//   unkC (threshold): count that starts the lowering
//   unk14: non-zero starts it in state 2 (already lowered); room 0x2C's entry 3 is type 10, so Mechanism_SaveState_8005B150 saves it on exit and Mechanisms_RestoreStates_8005AF6C writes 1 here on re-entry before this init (seen in game)
int Mechanism_LowerOnCountInit_8013FEA4(Mechanism *task)
{
    RoomObj *object = &D_800EC410_game.roomObjs[task->roomObj];
    Mechanism *entry;

    if (task->unk14 == 0) {
        entry = &D_800EC410_game.mechanisms[task->unkA];
        if (entry->unk16 < task->unkC) {
            object->flags = (object->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            task->state = LOWERONCOUNT_WAIT;
            task->unk6 = 0;
        } else {
            task->state = LOWERONCOUNT_LOWER;
        }
    } else {
        task->state = LOWERONCOUNT_LOWER;
    }

    return 0;
}

// Mechanism fields as Mechanism_LowerOnCountUpdate_8013FF40 uses them:
//   unk8 (steps): run ends when the box's unk32 step counter reaches steps * 2 + 1
//   unkA (watchEntry): spawn entry whose count is compared with threshold
//   unkC (threshold): count that starts the lowering (at the end of a capture)
//   unkE (eventCam): event camera number + 1 (0 = none)
s32 Mechanism_LowerOnCountUpdate_8013FF40(Mechanism *self) {
    RoomObj *obj;
    Mechanism *counter;
    s16 camId;

    obj = D_800EC410_game.roomObjs + self->roomObj;

    switch (self->state) {
    case LOWERONCOUNT_WAIT:
        counter = D_800EC410_game.mechanisms + self->unkA;
        if ((counter->unk16 >= self->unkC) && (D_800EC410_game.playerMode == PLAYER_MODE_CAPTURE)) {
            self->state = LOWERONCOUNT_REACHED;
        }
        break;
    case LOWERONCOUNT_REACHED:
        if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            self->state = LOWERONCOUNT_LOWER;
            Sound_PlaySE_800878D0(0x9C, obj);
            camId = self->unkE;
            if (camId > 0) {
                EventCam_Start_8004D3BC(camId - 1);
                D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            }
        }
        break;
    case LOWERONCOUNT_LOWER:
        if (obj->unk32 >= ((self->unk8 * 2) + 1)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            self->state = LOWERONCOUNT_LOWERED;
        }
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_RaiseTiltInit_801400A4 uses them:
//   unk6 (angle): tilt, 0 .. 0x4AA; the z rotation is angle * angleScale
s32 Mechanism_RaiseTiltInit_801400A4(Mechanism *self) {
    self->state = RAISETILT_REST;
    self->unk6 = 0;
    return 0;
}

// Mechanism fields as Mechanism_RaiseTiltUpdate_801400B8 and GreatWall_RaiseTiltApply_8014019C use them:
//   unk6 (angle): tilt, 0 .. 0x4AA; z rotation = angle * angleScale (not a position)
//   unk8 (angleScale): multiplier: rot.z = angle * angleScale
//   unkA (velUp)
//   unkC (model): room model it rotates (D_800B4E24_roomModels index)
//   unkE (velDown)
s32 Mechanism_RaiseTiltUpdate_801400B8(Mechanism *self) {
    u8 *obj;
    s16 st;

    obj = (u8 *)D_800EC410_game.roomObjs + self->roomObj * 0x38;
    st = self->state;
    if (st != 2) {
        if ((st < 3) || (st == 4) || (st != 5)) {
            // goto end skips the apply to the shared return; a return 0 or a switch on the state changes the code; needed for the byte match
            goto end;
        }

        self->unk6 += self->unkA;
        if (self->unk6 >= 0x4AB) {
            self->unk6 = 0x4AA;
            self->state = RAISETILT_LOWER;
            // Called through a cast where the bytes need it: calls that pass 3 arguments.
            ((void (*)(s32, void *, s32))Sound_PlaySEAt_80087AF8)(0xB1, obj, 2);
        }
    } else {
        self->unk6 -= self->unkE;
        if (self->unk6 < 0) {
            self->unk6 = 0;
            self->state = RAISETILT_REST;
        }
    }

    GreatWall_RaiseTiltApply_8014019C(self);
end:
    return 0;
}

// ---- Great Wall -----------------------------------------------------------

s32 GreatWall_RaiseTiltApply_8014019C(Mechanism *self) {
    Vec3s rot;

    if ((D_800B4E24_roomModels[self->unkC].model->flags & ROOMMODEL_MATRIX_TYPE_MASK) == ROOMMODEL_TYPE_OWN_MATRIX) {
        rot.y = 0;
        rot.x = 0;
        rot.z = self->unk6 * self->unk8;
        RotMatrixZYX((SVECTOR *)&rot, (MATRIX *)D_800B4E24_roomModels[self->unkC].rotOrMtx);
        return 0;
    }

    return 0;
}

// ---- Mechanisms -----------------------------------------------------------

// Mechanism fields as Mechanism_CountGrowInit_80140224 uses them:
//   unk6 (holdTimer): hold countdown (state 1), zeroed at init
//   unk8 (watchEntry): spawn entry whose count drives the growth
//   unkA (threshold): count at which the scale stops and holds (the scale is clamped to it); Init also writes it into the watched entry's unk6, the slot Mechanism_TouchTurnerUpdate_80090ADC uses as its turn cap (turnMax); in room 0x2B the watched entries 6/7 are the TouchTurners, and entry 6's turn drives CountGrow 8 (seen in game)
//   unk12 (scale): current scale value passed to GreatWall_CountGrowApply
//   unk14 (loopSE): Sound_PlayLooped handle for SE 0x7F, -1 = none
int Mechanism_CountGrowInit_80140224(Mechanism *task)
{
    RoomObj *object = &D_800EC410_game.roomObjs[task->roomObj];
    short x;
    short y;
    short z;
    Mechanism *entry;

    object->flags = (object->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    task->state = COUNTGROW_FOLLOW;
    task->unk6 = 0;
    task->unk12 = 0;
    task->unk14 = -1;
    x = object->sizeX;
    y = object->sizeY;
    z = object->sizeZ;
    object->unk32 = x;
    object->unk34 = y;
    object->unk36 = z;

    if (task->unk8 >= 0) {
        entry = &D_800EC410_game.mechanisms[task->unk8];
        entry->unk6 = task->unkA;
    }

    return 0;
}

// Mechanism fields as Mechanism_CountGrowUpdate_801402C0 and GreatWall_CountGrowApply_801404B0 use them:
//   unk6 (holdTimer): frames left at full size (state 1); state 2 when < 0
//   unk8 (watchEntry): spawn entry whose count drives the growth (< 0 = none, count 0)
//   unkA (threshold): count at which the scale stops (clamped to it) and holds; Init writes it into the watched entry's unk6
//   unkC (holdFrames): frames the full size is held
//   unkE (decayStep): amount scale drops per frame in state 2
//   unk10 (axis): 0 = x, 1 = z, else y (GreatWall_CountGrowApply)
//   unk12 (scale): current scale (follows the count, clamped to threshold), x/0x1000 in GreatWall_CountGrowApply
//   unk14 (loopSE): Sound_PlayLooped handle for SE 0x7F, -1 = none
s32 Mechanism_CountGrowUpdate_801402C0(Mechanism *self) {
    RoomObj *obj;
    Mechanism *counter;
    s32 count;
    u16 prev;

    count = 0;
    obj = &D_800EC410_game.roomObjs[self->roomObj];

    if (self->unk8 >= 0) {
        counter = &D_800EC410_game.mechanisms[self->unk8];
        count = counter->unk16;
    }

    switch (self->state) {
    case COUNTGROW_FOLLOW:
        prev = self->unk12;

        if (count < self->unk12) {
            self->state = COUNTGROW_RETURN;
            self->unk12 = prev - self->unkE;
        } else {
            self->unk12 = count;

            if (count >= self->unkA) {
                self->unk12 = self->unkA;
                self->state = COUNTGROW_HELD;
                self->unk6 = self->unkC;
            }
        }
        break;
    case COUNTGROW_HELD:
        self->unk6 = self->unk6 - 1;
        if (self->unk6 < 0) {
            self->state = COUNTGROW_RETURN;
        }
        break;
    case COUNTGROW_RETURN:
        self->unk12 = self->unk12 - self->unkE;
        if (self->unk12 < count) {
            self->unk12 = count;

            if (count >= self->unkA) {
                self->unk12 = self->unkA;
                self->state = COUNTGROW_HELD;
                self->unk6 = self->unkC;
            } else {
                self->state = COUNTGROW_FOLLOW;
            }
        } else if (self->unk12 < 0) {
            self->unk12 = 0;
            self->state = COUNTGROW_FOLLOW;
        }
        break;
    }

    if (self->unk12 != 0) {
        if (self->unk14 < 0) {
            self->unk14 = Sound_PlayLooped_800879B8(1, 0x7F);
        } else {
            Sound_SetSEPosVolume_80087C0C(0x7F, self->unk14, 0x1000, obj);
        }
    } else {
        if (self->unk14 >= 0) {
            Sound_StopSE_80088144(0x7F, self->unk14);
            self->unk14 = -1;
        }
    }

    GreatWall_CountGrowApply_801404B0(obj, self);
    return 0;
}

// ---- Great Wall -----------------------------------------------------------

// RoomObj (now RoomObj): sizeX = 0x06 RoomObj.sizeX; sizeY = 0x08 RoomObj.sizeY; sizeZ = 0x0A RoomObj.sizeZ; model = 0x0E RoomObj.model
s32 GreatWall_CountGrowApply_801404B0(RoomObj *obj, Mechanism *ctl) {
    Vec3s scale;
    s32 val;
    s16 temp;

    temp = ctl->unk10;
    if (temp == 0) {
        val = (obj->unk32 * ctl->unk12) / 0x1000;
        obj->sizeX = val;
        scale.x = ctl->unk12;
        scale.z = 0x1000;
        scale.y = 0x1000;
    } else if (temp == 1) {
        scale.y = 0x1000;
        scale.x = 0x1000;
        scale.z = ctl->unk12;
        val = (obj->unk36 * ctl->unk12) / 0x1000;
        obj->sizeZ = val;
    } else {
        scale.z = 0x1000;
        scale.x = 0x1000;
        scale.y = ctl->unk12;
        val = (obj->unk34 * ctl->unk12) / 0x1000;
        obj->sizeY = val;
    }

    temp = obj->model;
    if (temp >= 0) {
        Matrix_FromScale_800147F0((unsigned short *)&scale, (unsigned short *)D_800B4E24_roomModels[temp].rotOrMtx);
    }

    return 0;
}

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_SinkRiseInit_801405C4(Mechanism *se) {
    RoomObj *obj;
    s16 idx;

    obj = &D_800EC410_game.roomObjs[se->roomObj];
    idx = obj->model;
    if (idx >= 0) {
        D_800B4E24_roomModels[idx].model->flags |= ROOMMODEL_FRAME_BY_CODE;
    }

    obj->unk32 = obj->sizeX;
    obj->unk34 = obj->sizeY;
    obj->unk36 = obj->sizeZ;

    if (se->unk8 == 0) {
        se->state = SINKRISE_SINKING;
        se->unk6 = 0;
    } else {
        se->state = SINKRISE_RISING;
        se->unk6 = 0x1000;
    }

    return 0;
}

// The same steps as Icicle Cave's SinkRise; this copy plays SEs 0xAE / 0xAF (from the code).
s32 Mechanism_SinkRiseUpdate_8014066C(Mechanism *se) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[se->roomObj];

    switch (se->state) {
    case SINKRISE_SINKING:
        se->unk6 = se->unk6 + se->unkA;
        if (se->unk6 > 0x1000) {
            se->unk6 = 0;
            se->state = SINKRISE_SUNK;
        } else {
            obj->sizeY = obj->unk34 - ((obj->unk34 * se->unk6) / 0x1000);

            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].frame = se->unk6;
            }
        }
        break;
    case SINKRISE_SUNK:
        se->unk6 = se->unk6 + 1;
        if (se->unkC < se->unk6) {
            se->unk6 = 0x1000;
            se->state = SINKRISE_RISING;
            Sound_PlaySEAt_80087AF8(0xAE, (Vec3u *)obj);
        }

        obj->sizeY = 0;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].frame = 0x1000;
        }
        break;
    case SINKRISE_RISING:
        se->unk6 = se->unk6 - se->unkE;
        if (se->unk6 < 0) {
            se->unk6 = 0;
            se->state = SINKRISE_RAISED;
        } else {
            obj->sizeY = obj->unk34 - ((obj->unk34 * se->unk6) / 0x1000);

            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].frame = se->unk6;
            }
        }
        break;
    case SINKRISE_RAISED:
        se->unk6 = se->unk6 + 1;
        if (se->unk10 < se->unk6) {
            se->unk6 = 0;
            se->state = SINKRISE_SINKING;
            Sound_PlaySEAt_80087AF8(0xAF, (Vec3u *)obj);
        }

        obj->sizeY = obj->unk34;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].frame = 0;
        }
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_RevealSeqInit_8014087C uses them:
//   unk6 (timer): frame counter of the sequence
//   unkA (duration): length of the sequence in 2-frame units
//   unkC (objIds01): room objects 0 (high byte) and 1 (low byte) to reveal, 0xFF = none
//   unkE (objIds23): room objects 2 and 3 to reveal, 0xFF = none
//   unk10 (objIds45): room objects 4 and 5 to reveal, 0xFF = none
//   unk12 (objIds67): room objects 6 and 7 to reveal, 0xFF = none
//   unk14 (interval): reveal interval in 2-frame units (duration / object count); the first reveal comes half an interval in
s32 Mechanism_RevealSeqInit_8014087C(Mechanism *self) {
    s16 ids[8];
    s16 i;
    s16 count;
    s16 idx;
    s16 model;
    RoomObj *e;

    ids[0] = (u16)self->unkC >> 8;
    ids[1] = (u16)self->unkC & 0xFF;
    ids[2] = (u16)self->unkE >> 8;
    ids[3] = (u16)self->unkE & 0xFF;
    ids[4] = (u16)self->unk10 >> 8;
    ids[5] = (u16)self->unk10 & 0xFF;
    ids[6] = (u16)self->unk12 >> 8;
    ids[7] = (u16)self->unk12 & 0xFF;

    i = 0;
    count = 0;

    for (; i < 8; i++) {
        idx = ids[i];
        if (idx >= 0 && idx != 0xFF) {
            e = D_800F4410_gameHi.roomObjs + idx;
            count++;
            e->flags = (e->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            model = (u16)e->model + i;
            e->model = model;
            D_800B4E24_roomModels[model].areaMask = 0;
        }
    }

    self->state = 0;
    self->unk6 = 0;
    self->unk14 = self->unkA / count;
    return 0;
}

s32 Mechanism_RevealSeqUpdate_801409C8(Thing *self) {
    s16 ids[8];
    s32 elapsed;
    s32 interval;
    RoomObj *obj;

    self->timer = self->timer + 1;
    if ((s16)self->timer < self->duration * 2) {
        if ((s16)self->timer >= ((s16)self->interval / 2) * 2) {
            ids[0] = self->objIds01 >> 8;
            ids[1] = (u8)self->objIds01;
            ids[2] = self->objIds23 >> 8;
            ids[3] = (u8)self->objIds23;
            ids[4] = self->objIds45 >> 8;
            ids[5] = (u8)self->objIds45;
            ids[6] = self->objIds67 >> 8;
            ids[7] = (u8)self->objIds67;
            elapsed = (s16)self->timer - ((s16)self->interval / 2) * 2;
            interval = (s16)self->interval * 2;
            if ((elapsed % interval) == 0) {
                obj = &D_800EC410_game.roomObjs[ids[elapsed / interval]];
                obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
                D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
            }
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_RotateBarInit_80140B58 uses them:
//   unk6 (angle): model rotation, 0 / 0x400 / 0x800, +0x20 per frame while turning
//   unk8 (dir): direction for RoomModel_RotateByDir (picks the rotation axis/sign)
//   unkA: non-zero starts it already turned (state 2, angle 0x400); Mechanisms_RestoreStates_8005AF6C writes the saved state into it on re-entry (room 0x2B) (seen in game)
//   unkC (boxIds): room objects solid at angle 0 (high byte) and at 0x400 (low byte)
//   unkE (touchIds1): pair of room objects (high/low byte) whose attack-shape hit (RoomObj.contact) starts the turn 0 -> 0x400
//   unk10 (touchIds2): pair of room objects whose attack-shape hit starts the turn 0x400 -> 0x800
//   unk12 (model): room model it turns
s32 Mechanism_RotateBarInit_80140B58(Mechanism *self) {
    s32 t;
    s32 u;
    s32 c0 = (u16)self->unkC >> 8;
    s32 c1 = (u16)self->unkC & 0xFF;
    s32 e0 = (u16)self->unkE >> 8;
    s32 e1 = (u16)self->unkE & 0xFF;
    s32 g0 = (u16)self->unk10 >> 8;
    s32 g1 = (u16)self->unk10 & 0xFF;
    RotateBarInitEntry *e;

    if (self->unkA == 0) {
        self->state = 0;
        t = c0;
        if (t >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + t * 0x38);
            e->unk18 = (e->unk18 & 0xFFF0) | 1;
        }

        t = c1;
        if (t >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + t * 0x38);
            e->unk18 |= 0x8000;
        }

        t = e0;
        if (t >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + t * 0x38);
            e->unk18 = (e->unk18 & 0xFFF0) | 1;
        }

        t = e1;
        if (t >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + t * 0x38);
            e->unk18 = (e->unk18 & 0xFFF0) | 1;
        }

        u = g0;
        if (u >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + u * 0x38);
            e->unk18 |= 0x8000;
        }

        u = g1;
        if (u >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + u * 0x38);
            e->unk18 |= 0x8000;
        }

        self->unk6 = 0;
    } else {
        self->state = 2;
        t = c0;
        if (t >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + t * 0x38);
            e->unk18 |= 0x8000;
        }

        t = c1;
        if (t >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + t * 0x38);
            e->unk18 = (e->unk18 & 0xFFF0) | 1;
        }

        t = e0;
        if (t >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + t * 0x38);
            e->unk18 |= 0x8000;
        }

        t = e1;
        if (t >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + t * 0x38);
            e->unk18 |= 0x8000;
        }

        u = g0;
        if (u >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + u * 0x38);
            e->unk18 = (e->unk18 & 0xFFF0) | 1;
        }

        u = g1;
        if (u >= 0) {
            e = (RotateBarInitEntry *)((u8 *)D_800EC410_game.roomObjs + u * 0x38);
            e->unk18 = (e->unk18 & 0xFFF0) | 1;
        }

        self->unk6 = 0x400;
        RoomModel_RotateByDir_80091CE4(self->unk8, self->unk12, 0x400);
    }

    return 0;
}

// Mechanism fields as Mechanism_RotateBarUpdate_80140EB0 uses them:
//   unk6 (angle): model rotation, 0 / 0x400 / 0x800, +0x20 per frame while turning
//   unk8 (dir): direction for RoomModel_RotateByDir (picks the rotation axis/sign)
//   unkC (boxIds): room objects solid at angle 0 (high byte) and at 0x400 (low byte)
//   unkE (touchIds1): pair of room objects (high/low byte) whose attack-shape hit (RoomObj.contact) starts the turn 0 -> 0x400
//   unk10 (touchIds2): pair of room objects whose attack-shape hit starts the turn 0x400 -> 0x800
//   unk12 (model): room model it turns
s32 Mechanism_RotateBarUpdate_80140EB0(Mechanism *ctrl) {
    RoomObj *a;
    RoomObj *b;
    s32 c0 = (u16)ctrl->unkC >> 8;
    s32 c1 = (u16)ctrl->unkC & 0xFF;
    s32 e0 = (u16)ctrl->unkE >> 8;
    s32 e1 = (u16)ctrl->unkE & 0xFF;
    s32 g0 = (u16)ctrl->unk10 >> 8;
    s32 g1 = (u16)ctrl->unk10 & 0xFF;

    switch (ctrl->state) {
    case 0:
        a = &D_800EC410_game.roomObjs[e0];
        b = &D_800EC410_game.roomObjs[e1];
        if (a->contact >= 0 || b->contact >= 0) {
            ctrl->state = 1;
            a->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            b->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            a = &D_800EC410_game.roomObjs[c0];
            a->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            ctrl->unk6 = 0;

            if (a->contact >= 0) {
                Sound_PlaySEAt_80087AF8(0xB4, (Vec3u *)a);
            } else {
                Sound_PlaySEAt_80087AF8(0xB4, (Vec3u *)b);
            }
        }
        break;
    case 1:
        RoomModel_RotateByDir_80091CE4(ctrl->unk8, ctrl->unk12, ctrl->unk6);
        ctrl->unk6 += 0x20;
        if (ctrl->unk6 > 0x400) {
            ctrl->state = 2;
            a = &D_800EC410_game.roomObjs[g0];
            a->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
            b = &D_800EC410_game.roomObjs[g1];
            b->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
            a = &D_800EC410_game.roomObjs[c1];
            a->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
        }
        break;
    case 2:
        a = &D_800EC410_game.roomObjs[g0];
        b = &D_800EC410_game.roomObjs[g1];
        if (a->contact >= 0 || b->contact >= 0) {
            ctrl->state = 3;
            a->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            b->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            a = &D_800EC410_game.roomObjs[c1];
            a->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            ctrl->unk6 = 0x400;

            if (a->contact >= 0) {
                Sound_PlaySEAt_80087AF8(0xB4, (Vec3u *)a);
            } else {
                Sound_PlaySEAt_80087AF8(0xB4, (Vec3u *)b);
            }
        }
        break;
    case 3:
        RoomModel_RotateByDir_80091CE4(ctrl->unk8, ctrl->unk12, ctrl->unk6);
        ctrl->unk6 += 0x20;
        if (ctrl->unk6 > 0x800) {
            ctrl->state = 0;
            a = &D_800EC410_game.roomObjs[e0];
            a->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
            b = &D_800EC410_game.roomObjs[e1];
            b->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
            a = &D_800EC410_game.roomObjs[c0];
            a->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
        }
        break;
    }

    return 0;
}

s32 Mechanism_BreakOnTriggerInit_80141240(Mechanism *se) {
    RoomObj *obj;
    s16 idx;

    obj = &D_800EC410_game.roomObjs[se->roomObj];

    if (se->unkA == 0) {
        se->state = BREAKONTRIGGER_WHOLE;
    } else {
        se->state = BREAKONTRIGGER_BROKEN;
        idx = obj->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].areaMask = 0;
        }

        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    }

    return 0;
}

// Mechanism fields as Mechanism_BreakOnTriggerUpdate_801412C4 uses them:
//   unk8 (watchEntry): spawn entry whose state 1 breaks this object
s32 Mechanism_BreakOnTriggerUpdate_801412C4(Mechanism *self) {
    RoomObj *obj;
    Mechanism *trigger;
    s32 trigState;

    obj = &D_800EC410_game.roomObjs[self->roomObj];

    if (self->state == BREAKONTRIGGER_WHOLE) {
        trigger = &D_800EC410_game.mechanisms[self->unk8];
        trigState = trigger->state;
        if (trigState == 1) {
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 3);
            self->state = trigState;
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0;
                Effect_Break_8006AAC0(obj, obj->model, 1);
            }
        }
    }

    return 0;
}

s32 Mechanism_TriggeredMoveUpdate_801413AC(Mechanism *se) {
    RoomObj *obj;
    s16 state;

    obj = &D_800EC410_game.roomObjs[se->roomObj];
    state = se->state;
    if (state == TRIGGEREDMOVE_MOVING) {
        if (obj->unk32 == state) {
            se->unk8 = Sound_PlayLooped_800879B8(0, 0x7C);
        }

        if (obj->unk32 >= (se->unkC * 2) + 1) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            se->state = TRIGGEREDMOVE_DONE;
            Sound_StopSE_80088144(0x7C, se->unk8);
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_RiseOnSignalInit_8014146C uses them:
//   unk6 (raised): how far above baseY it has risen (y grows down: y = baseY - raised)
//   unk8 (watchEntry): spawn entry whose PASSCAPTURE_REACHED raises it (PASSCAPTURE_DONE at init: already raised); room
//   0x29 is the only room that places it, watching its PassCapture entry 9 (load printout)
s32 Mechanism_RiseOnSignalInit_8014146C(Mechanism *self) {
    RoomObj *obj;
    Mechanism *signal;

    obj = &D_800EC410_game.roomObjs[self->roomObj];
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;
    signal = &D_800EC410_game.mechanisms[self->unk8];
    if (signal->state == PASSCAPTURE_DONE) {
        self->state = RISEONSIGNAL_RAISED;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].posY -= obj->sizeY;
        }

        obj->y -= obj->sizeY;
    } else {
        self->state = RISEONSIGNAL_WAIT;
        self->unk6 = 0;
    }

    return 0;
}

// Mechanism fields as Mechanism_RiseOnSignalUpdate_80141538 uses them:
//   unk6 (raised): how far above baseY it has risen (y grows down: y = baseY - raised)
//   unk8 (watchEntry): spawn entry whose PASSCAPTURE_REACHED raises it (y grows down)
s32 Mechanism_RiseOnSignalUpdate_80141538(Mechanism *self) {
    RoomObj *obj;
    Mechanism *signal;
    s16 newY;

    obj = &D_800EC410_game.roomObjs[self->roomObj];

    switch (self->state) {
    case RISEONSIGNAL_WAIT:
        signal = &D_800EC410_game.mechanisms[self->unk8];
        if (signal->state == PASSCAPTURE_REACHED) {
            self->state = RISEONSIGNAL_RISE;
            self->unk6 = 0;
        }
        break;
    case RISEONSIGNAL_RISE:
        self->unk6 += 0x20;
        if (obj->sizeY < self->unk6) {
            self->unk6 = obj->sizeY;
            self->state = RISEONSIGNAL_RAISED;
            // Called through a cast where the bytes need it: calls that pass 1 argument.
            ((void (*)(s32))Sound_PlaySE_800878D0)(0x81);
        }

        newY = obj->baseY - self->unk6;
        obj->y = newY;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].posY = newY;
        }
        break;
    case RISEONSIGNAL_RAISED:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_SegmentLiftUpdate_8014164C uses them:
//   unk6 (riderLatch): set 1 when a run starts; a run starts only while 0; cleared when the player floorObj < 0; at the end of a run = whether the player stands on it
//   unk8 (loopSE): Sound_PlayLooped handle for SE 0xB5
//   unkC (steps): run ends when the box's unk32 step counter reaches steps * 2 + 1
//   unk12: the box's x when a run starts; this handler only writes it (main's StepPlatform_Update_800944C0 passes the same slots to Mechanism_CarryLinked_80094C4C as the box's last position)
//   unk14: the box's y when a run starts; this handler only writes it (main's StepPlatform_Update_800944C0 passes the same slots to Mechanism_CarryLinked_80094C4C as the box's last position)
//   unk16: the box's z when a run starts; this handler only writes it (main's StepPlatform_Update_800944C0 passes the same slots to Mechanism_CarryLinked_80094C4C as the box's last position)
s32 Mechanism_SegmentLiftUpdate_8014164C(Mechanism *self) {
    RoomObj *obj;
    s16 idx;

    idx = self->roomObj;
    obj = &D_800EC410_game.roomObjs[idx];

    switch (self->state) {
    case SEGMENTLIFT_WAIT:
        if ((D_800EC2F8_playerFloorObj == idx) && (D_800EC410_game.playerMode == PLAYER_MODE_SEGMENT) && (self->unk6 == 0)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            self->unk6 = 1;
            self->state = SEGMENTLIFT_RUN;
            self->unk12 = obj->x;
            self->unk14 = obj->y;
            self->unk16 = obj->z;
            self->unk8 = Sound_PlayLooped_800879B8(1, 0xB5);
        } else if ((D_800EC2F8_playerFloorObj < 0) && (self->unk6 != 0)) {
            self->unk6 = 0;
        }
        break;
    case SEGMENTLIFT_RUN:
        if (obj->unk32 >= ((self->unkC * 2) + 1)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            self->state = SEGMENTLIFT_AT_END;
            Sound_StopSE_80088144(0xB5, self->unk8);
            self->unk6 = (D_800EC2F8_playerFloorObj == self->roomObj);
        } else {
            Sound_SetSEPosVolume_80087C0C(0xB5, self->unk8, 0x1000, obj);
        }
        break;
    case SEGMENTLIFT_AT_END:
        if ((D_800EC2F8_playerFloorObj == idx) && (D_800EC410_game.playerMode == PLAYER_MODE_SEGMENT) && (self->unk6 == 0)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            self->state = SEGMENTLIFT_RUN_BACK;
            self->unk6 = 1;
            self->unk12 = obj->x;
            self->unk14 = obj->y;
            self->unk16 = obj->z;
            self->unk8 = Sound_PlayLooped_800879B8(1, 0xB5);
        } else if ((D_800EC2F8_playerFloorObj < 0) && (self->unk6 != 0)) {
            self->unk6 = 0;
        }
        break;
    case SEGMENTLIFT_RUN_BACK:
        if (obj->unk32 == 1) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            self->state = SEGMENTLIFT_WAIT;
            Sound_StopSE_80088144(0xB5, self->unk8);
            self->unk6 = (D_800EC2F8_playerFloorObj == self->roomObj);
        } else {
            Sound_SetSEPosVolume_80087C0C(0xB5, self->unk8, 0x1000, obj);
        }
        break;
    }

    return 0;
}

// Room 0x28's step platform (in that room's table only). The same four steps as main's StepPlatform_Update_800944C0,
// but other code: only Spike starts it (no monkey test), it carries no linked entry and starts none, and it plays
// SE 0x9C at the start, at step count 0xB5 of the run out, at 0xDD of the run back and at the end of the run back.
// Mechanism fields as Mechanism_Room28StepPlatformUpdate_80141874 uses them:
//   unk6 (riderLatch): set 1 when a run starts; a run starts only while 0; cleared when the player floorObj < 0; at the end of a run = whether the player stands on it
//   unkC (steps): run ends when the box's unk32 step counter reaches steps * 2 + 1
//   unk12: the box's x when a run starts; this handler only writes it (main's StepPlatform_Update_800944C0 passes the same slots to Mechanism_CarryLinked_80094C4C as the box's last position)
//   unk14: the box's y when a run starts; this handler only writes it (main's StepPlatform_Update_800944C0 passes the same slots to Mechanism_CarryLinked_80094C4C as the box's last position)
//   unk16: the box's z when a run starts; this handler only writes it (main's StepPlatform_Update_800944C0 passes the same slots to Mechanism_CarryLinked_80094C4C as the box's last position)
s32 Mechanism_Room28StepPlatformUpdate_80141874(Mechanism *self) {
    RoomObj *obj;
    s16 idx;

    idx = self->roomObj;
    obj = &D_800EC410_game.roomObjs[idx];

    switch (self->state) {
    case ROOM28STEPPLATFORM_AT_START:
        if ((D_800EC2F8_playerFloorObj == idx) && (self->unk6 == 0)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            self->unk6 = 1;
            self->state = ROOM28STEPPLATFORM_TO_END;
            self->unk12 = obj->x;
            self->unk14 = obj->y;
            self->unk16 = obj->z;
            Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
            break;
        }

        if ((D_800EC2F8_playerFloorObj < 0) && (self->unk6 != 0)) {
            self->unk6 = 0;
        }
        break;
    case ROOM28STEPPLATFORM_TO_END:
        if (obj->unk32 == 0xB5) {
            Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
        }

        if (obj->unk32 >= ((self->unkC * 2) + 1)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            self->state = ROOM28STEPPLATFORM_AT_END;
            // shares case 3's latch update; a copy here compiles differently -- needed for the byte match
            goto block_24;
        }
        break;
    case ROOM28STEPPLATFORM_AT_END:
        if ((D_800EC2F8_playerFloorObj == idx) && (self->unk6 == 0)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            self->state = ROOM28STEPPLATFORM_TO_START;
            self->unk6 = 1;
            self->unk12 = obj->x;
            self->unk14 = obj->y;
            self->unk16 = obj->z;
            break;
        }

        if ((D_800EC2F8_playerFloorObj < 0) && (self->unk6 != 0)) {
            self->unk6 = 0;
        }
        break;
    case ROOM28STEPPLATFORM_TO_START:
        if (obj->unk32 == 0xDD) {
            Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
        }

        if (obj->unk32 == 1) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            self->state = ROOM28STEPPLATFORM_AT_START;
            Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
block_24:
            self->unk6 = (D_800EC2F8_playerFloorObj == self->roomObj);
        }
        break;
    }

    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x28 (D_800AF948_mechanismTables).
MechanismHandler D_80141BD0[] = {
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { Mechanism_ExtendPairInit_8013F8D4, (s32 (*)(Mechanism *))Mechanism_ExtendPairUpdate_8013F8FC, 0 },
    { Mechanism_ShuttleInit_8013EDB8, Mechanism_ShuttleUpdate_8013EDD0, 0 },
    { Mechanism_SinkRiseInit_801405C4, Mechanism_SinkRiseUpdate_8014066C, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, Mechanism_Room28StepPlatformUpdate_80141874, 0 },
    { 0 },
};

// Room 0x29 (D_800AF948_mechanismTables).
MechanismHandler D_80141C18[] = {
    { Mechanism_WobbleOnHitInit_8013EFA0, Mechanism_WobbleOnHitUpdate_8013EFB0, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { Mechanism_MoveStepsInit_800917E4, Mechanism_MoveStepsUpdate_8009184C, 0 },
    { Mechanism_PassCaptureInit_8013F3F8, Mechanism_PassCaptureUpdate_8013F584, 0 },
    { Mechanism_RaiseTiltInit_801400A4, Mechanism_RaiseTiltUpdate_801400B8, 0 },
    { Mechanism_RiseOnSignalInit_8014146C, Mechanism_RiseOnSignalUpdate_80141538, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x2A (D_800AF948_mechanismTables).
MechanismHandler D_80141C90[] = {
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, Mechanism_TriggeredMoveUpdate_801413AC, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { Mechanism_CarriedHazardInit_8013F1C0, (s32 (*)(Mechanism *))Mechanism_CarriedHazardUpdate_8013F240, 0 },
    { Mechanism_RevealSeqInit_8014087C, (s32 (*)(Mechanism *))Mechanism_RevealSeqUpdate_801409C8, 0 },
    { (s32 (*)(Mechanism *))Mechanism_TouchTurnerInit_80090A88, (s32 (*)(Mechanism *))Mechanism_TouchTurnerUpdate_80090ADC, 0 },
    { TiltPanel_Init_80092090, TiltPanel_Update_8009218C, 0 },
    { Mechanism_BreakOnTriggerInit_80141240, Mechanism_BreakOnTriggerUpdate_801412C4, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x2B (D_800AF948_mechanismTables).
MechanismHandler D_80141D08[] = {
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, (s32 (*)(Mechanism *))HazardBox_Update_80091DD8, 0 },
    { Mechanism_RotateBarInit_80140B58, Mechanism_RotateBarUpdate_80140EB0, 0 },
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { (s32 (*)(Mechanism *))Mechanism_TouchTurnerInit_80090A88, (s32 (*)(Mechanism *))Mechanism_TouchTurnerUpdate_80090ADC, 0 },
    { Mechanism_CountGrowInit_80140224, Mechanism_CountGrowUpdate_801402C0, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};
