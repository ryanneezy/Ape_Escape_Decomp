// dinosaur_valley.c: Dinosaur Valley's room code: its enemies and mechanisms, 0x8013D000-0x80140EB0,
// ZakoAI_Type00_IsStickShaken_8013D000 .. Mechanism_CounterSEUpdate_80140E40 in address order (72 functions). One
// of the developers' original files, recovered from the link layout: it opens the overlay, at its load address; it
// runs to the end of the overlay's code, where the data begins. Every object starts
// 16-aligned here, so only 15 of its function starts could begin an object unseen (16-aligned, no padding before
// them); the rodata order ties 4 of them to the functions before it and the other 11 show nothing either way, so it
// is one file as far as the layout shows. The file name is ours: no string in the overlay names a source file. One
// setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Ground_GetHeight_80043420
#define DECLARES_Zako_AddGrabHitSphere_80058344
#define DECLARES_Zako_NextPathPoint_800584E8
#define DECLARES_Zako_OrbitPoint_80056258
#include "ctx.h"
#include "effect.h"
#include "pad.h"
#include "zako.h"
#include "player.h"
#include "game.h"
#include "zakoshots.h"
#include "roomobj.h"
#include "sound.h"
#include "camera.h"
#include "collision.h"
#include "matrix.h"
#include "roommodel.h"
#include "libgte.h"

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);

// Declared as returning s32 (the definition returns void): the shipped code in this file needs it.
s32 Zako_AddGrabHitSphere_80058344(s32 obj, Vec3s *point, s16 radius);

// Declared as taking 3 arguments, argument 2 as s32 (the definition takes 2, s8): the shipped code in this file needs
// it.
void Zako_NextPathPoint_800584E8(Zako *, s32, s32);

// Declared as taking cx, cz, radius and step as s32 (the definition takes them as s16): the shipped code in this file
// needs it.
void Zako_OrbitPoint_80056258(Zako *z, s32 cx, s32 cz, s32 radius, s32 step);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
ChunkParams D_80141064_type04SmashChunks[1] = { { 20, 63, 31, 126, 0x3AF8, 14, 1077936352 } };
s32 D_80141154_type04SmashPending;
// set 0 by ZakoAI_Type04_Init_8013D95C; nothing reads it
s32 D_80141150;
s32 D_80141158_type01BombHit;
s32 D_80141160_type01StopAngle;
CollisionShape D_80141168_type01BodyBox;
s32 D_8014115C_type01OrbitRadius;
s16 D_80140FF8[] = {
    30, 192, 12079, 48, 0, 43, 37, 96, 96, 96, 40, 3, 2, 9, 256, 128, 128, 64, 256, 128, 35, 30, 24, 19, 128, 64,
    128, 128, 128, 64, 2, 30, 14, 12, 36, 3686, 3686, 24, 3686, 3686, 3686, 23, 0, 9, 0, 3, 4, 0,
};
s16 D_80140FB4[] = {
    30, 192, 12079, 48, 0, 43, 37, 96, 96, 96, 40, 3, 1, 35, 6, 6, 19, 32, 16, 32, 22, 32, 16, 2, 10, 8, 12, 23, 0,
    4, 0, 3, 4, 0,
};
s16 D_80140F64[] = {
    30, 30840, 16191, 48, 0, 43, 37, 96, 96, 96, 39, 9, 9, 80, 40, 20, 10, 80, 40, 35, 60, 80, 15, 0, 0, 0, 2, 3,
    2, 2, 2, 1, 36, 3686, 3686, 12, 3, 3, 4, 0,
};
s16 *D_80141058_type2FFlameEffect[3] = { D_80140F64, D_80140FB4, D_80140FF8 };
RingEffect D_80140F10_type2FRingEffect = {
    { 0 }, 0, 0, 0, 32, 30, 0, 0, 0x7C2C, 0, 136, 39, 27, 5263440, { 0 }, 263172, 0, 34, 28, 20, 0, 0, 0, 0, 0,
};
extern ShotModel D_80141240_type28ShotModel[];
extern ZakoType28Shot D_801411A0_type28Shots[];

#define ABS(x) ((x) < 0 ? -(x) : (x))

typedef struct Unk88 {
    u8 unk0[0x8];
    u16 anim2Start;                     // animTable[2].start
} Unk88;

typedef struct {
    s32 unk00;
    s32 unk04;
} Struct8013F300;

void ZakoAI_Type28_UpdateShots_801403C0(void);

// ---- Zako type 0x00 -------------------------------------------------------

s16 ZakoAI_Type00_IsStickShaken_8013D000(void) {
    if ((D_800E53E0_pad.rightTravel >= 0x321) || (D_800E53E0_pad.leftTravel >= 0x321)) {
        return 1;
    }

    return 0;
}

// ---- Zako type 0x04 -------------------------------------------------------

void ZakoAI_Type04_SmashEffect_8013D040(Zako *e) {
    SVECTOR pos;
    SVECTOR p2;
    s32 i;

    pos.vx = e->posX + (e->dir.vx * 5 >> 5);
    pos.vy = e->posY;
    pos.vz = e->posZ + (e->dir.vz * 5 >> 5);
    Obj_PlaySE_80055424(e, 0x4D);
    Effect_SpawnChunks_80070310(&pos, D_80141064_type04SmashChunks);
    Camera_Shake_80048A20(CAMERA_SHAKE_LARGE);

    for (i = 0; i < 0x20; i++) {
        p2.vx = pos.vx + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)) >> 8) - 0x80) * 4;
        p2.vy = pos.vy + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)) >> 8) - 0x80) * 4;
        p2.vz = pos.vz + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)) >> 8) - 0x80) * 4;
        Effect_Spawn_80069918(EFFECT_PUFF_LARGE, &p2);
    }

    Effect_Spawn_80069918(EFFECT_FLASH_YELLOW_2, &pos);
    Effect_SpawnRings_800702E4(&pos, (RingEffect *)D_800B1DB0_ringTemplate3, 2, 0, (SVECTOR *)&e->dir.vx);
}

// Empty. ZakoAI_Type04_Update_8013DA44 calls it every frame.
// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type04_Nop_8013D1B0(void) {

}

void ZakoAI_Type04_AddHitSphere_8013D1B8(Zako *z) {
    Vec3s *att;

    att = (Vec3s *)z->attach0;
    z->hit[0] = PTOI(s32, Zako_AddHitSphere_8005815C(z, 0x12C, att->x, att->y, att->z, 1, 0x202));
}

void ZakoAI_Type04_AddHitSphereLowered_8013D208(Zako *z, s16 radius) {
    SVECTOR pos;
    SVECTOR *att;

    att = (SVECTOR *)z->attach1;
    pos.vx = att->vx;
    pos.vy = att->vy + 0x64;
    pos.vz = att->vz;
    z->hit[0] = Zako_AddGrabHitSphere_80058344(PTOI(s32, z), (Vec3s *)&pos, radius);
}

void ZakoAI_Type04_HandleHits_8013D260(Zako *z) {
    SVECTOR fxPos;
    SVECTOR pos;
    s32 hit;

    hit = Zako_PopHitResult_8005830C(z, 0);
    switch (hit) {
    // Hit result 0xA: stop, take a life (SE 0x4E at 0) and play the smash (anim 6, chunks,
    // Camera_Shake(2)). At life 0 ZakoAI_Type04_Update sets status 1, and MonkeyAct_InPlace_8003DC9C tests
    // Zako_GetStatusBySpawn == 1.
    case 0xA:
        z->velZ = 0;
        z->velY = 0;
        z->velX = 0;

        if (z->life != 0) {
            z->life--;
            if (z->life == 0) {
                Obj_PlaySE_80055424(z, 0x4E);
            }
        }

        z->state = ZAKO_T04_STATE_CHARGE_END;
        z->anim = 6;
        z->animFrame = z->animTable[6].start;
        ZakoAI_Type04_SmashEffect_8013D040(z);
        D_80141154_type04SmashPending = 1;
        break;
    case CONTACT_ATTACK_LANDED:
        if (Zako_IsNearPathPoint_8005848C(z, (Vec3i *)&z->posX, 0x2BC, z->pathIdx) != 0) {
            z->state = ZAKO_T04_STATE_CHARGE_END;
            z->anim = 5;
            z->animFrame = z->animTable[5].start;
            D_80141154_type04SmashPending = 1;
            ZakoAI_Type04_SmashEffect_8013D040(z);
        } else if (z->state == ZAKO_T04_STATE_CHARGE) {
            z->state = ZAKO_T04_STATE_GRAB;
            z->anim = 7;
            z->animFrame = z->animTable[7].start;
            ZakoAI_Type04_AddHitSphereLowered_8013D208(z, 0x78);
            memset(&pos, 0, 8);
            pos.vx = z->posX + z->dir.vx / 6;
            pos.vy = z->posY - 0x100;
            pos.vz = z->posZ + z->dir.vz / 6;
            fxPos = pos;
            Effect_Spawn_80069918(EFFECT_FLASH_PINK, &fxPos);
            Sound_PlaySE_800878D0(0x5F);
        }
        break;
    default:
        if (z->state == ZAKO_T04_STATE_CHARGE) {
            ZakoAI_Type04_AddHitSphereLowered_8013D208(z, 0x78);
        } else {
            ZakoAI_Type04_AddHitSphere_8013D1B8(z);
        }
        break;
    }
}

void ZakoAI_Type04_AttackHit_8013D468(Zako *z) {
    s32 angle;
    u16 base;

    base = z->animTable[z->anim].start;
    if (z->animFrame < (base + 0x2C)) {
        ZakoAI_Type04_AddHitSphereLowered_8013D208(z, 300);
        return;
    }

    if (z->animFrame == base + 0x2D) {
        angle = Math_AngleXZ_80046360(z->dir.vx, z->dir.vz);
        angle = (angle + 0x1638) % 4096;
        Zako_AddHitSphere_8005815C(z, 300,
                      (s16) (D_800EC2A0_player.posX - ((rcos(angle) * 100) >> 12)),
                      (s16) (D_800EC2A0_player.posY + 100),
                      (s16) (D_800EC2A0_player.posZ - ((rsin(angle) * 100) >> 12)),
                      0, COLLSHAPE_KNOCK_SLIDE);
    }
}

void ZakoAI_Type04_StepSounds_8013D5A4(Zako *z) {
    u16 *entry;
    s32 diff;

    if (z->anim < 2) {
        Zako_ShakeCamera_800553EC(z, CAMERA_SHAKE_SMALL);
        entry = (u16 *)(z->anim * 4 + PTOI(s32, z->animTable));
        diff = z->animFrame - entry[0];
        if (diff == 5) {
            Obj_PlaySE_80055424(z, 0xAC);
        } else if (diff == ((entry[1] - entry[0]) / 2) + 5) {
            Obj_PlaySE_80055424(z, 0xAD);
        }
    }
}

s32 ZakoAI_Type04_CheckSight_8013D648(s32 z, s16 radius, s32 checkBehind) {
    s32 sight;

    sight = Zako_SeesPlayer_800567D8((Zako *)z, 0x5A, 0xB50, radius);

    if (checkBehind != 0) {
        sight |= Zako_PlayerBehind_80056734((Zako *)z, 0x5A, 0xB50, radius) * 2;
    }

    return sight;
}

s16 ZakoAI_Type04_ChasePath_8013D6C4(Zako *z, s16 speed, s16 range, s8 use3D) {
    Zako_FollowPath_800585F0(z, speed, 0, use3D);
    Obj_ApplyVelocity_80055510(z);
    return Zako_IsNearPathPoint_8005848C(z, (Vec3i *)&z->posX, range, z->pathIdx);
}

// Called through a cast where the bytes need it: unprototyped calls (no argument conversions).
void ZakoAI_Type04_TurnToPathPoint_8013D730(Zako *z, s32 away) {
    SVECTOR *node;

    node = &((SVECTOR *)z->path)[z->pathIdx];

    if (away != 0) {
        Obj_TurnToward_8005687C(z, (z->posX - (u16)node->vx), (z->posZ - (u16)node->vz), 0, z->turnSpeed);
    } else {
        Obj_TurnToward_8005687C(z, ((u16)node->vx - z->posX), ((u16)node->vz - z->posZ), 0, z->turnSpeed);
    }
}

// z and the away flag pass through a0/a1; with away != 0 TurnToPathPoint turns AWAY from the point
// Called through a cast where the bytes need it: calls that pass 2 arguments.
void ZakoAI_Type04_FacePathPoint_8013D7B4(void) {
    ((int (*)())ZakoAI_Type04_TurnToPathPoint_8013D730)();
}

void ZakoAI_Type04_StartAlert_8013D7D4(Zako *z) {
    z->state = ZAKO_T04_STATE_ALERT;
    z->anim = 2;
    z->animFrame = z->animTable[2].start;
    Obj_PlaySE_80055424(z, 0xAE);
}

void ZakoAI_Type04_StartBrake_8013D80C(Zako *p) {
    s32 n;
    s32 temp;
    s32 halfVelX;

    n = CAMERA_SHAKE_MEDIUM;
    p->state = ZAKO_T04_STATE_BRAKE;
    p->anim = 8;
    temp = p->animTable[8].start;
    halfVelX = p->velX / 2;
    p->velX = halfVelX;
    p->velZ = p->velZ / 2;
    p->animFrame = temp;
    // Called through a cast where the bytes need it: it passes 4 arguments to a function that takes 2.
    ((void (*)(Zako *, void *, s32, s32))Zako_ShakeCamera_800553EC)(p, (void *)n, halfVelX, temp);
    Obj_PlaySE_80055424(p, 0x98);
    Obj_PlaySE_80055424(p, 0xB4);
    Obj_Countdown_800558AC(p, 0x1F);
}

void ZakoAI_Type04_LookForSpike_8013D8AC(Zako *z) {
    s32 sight;
    u32 flags;
    s32 frame;

    sight = ZakoAI_Type04_CheckSight_8013D648(PTOI(s32, z), 0x600, 1);
    if (sight & 1) {
        ZakoAI_Type04_StartAlert_8013D7D4(z);
        ((void (*)(Zako *, s32))ZakoAI_Type04_FacePathPoint_8013D7B4)(z, 0);
        return;
    }

    if (sight & 2) {
        z->state = ZAKO_T04_STATE_TURN_ABOUT;
        z->anim = 4;
        flags = z->flags.w;
        frame = z->animTable[4].start;
        z->flags.w = (flags & ~0x40) | ((((flags >> 6) & 1) ^ 1) << 6);
        z->animFrame = frame;
        Zako_NextPathPoint_800584E8(z, 0, frame);
        ((void (*)(Zako *, s32))ZakoAI_Type04_FacePathPoint_8013D7B4)(z, 1);
    }
}

void ZakoAI_Type04_Init_8013D95C(Zako *obj) {
    obj->turnSpeed = 0x2D;
    obj->collFlags = -0x4000;
    obj->height = 0x3E8;
    obj->shadowSize = 300;
    obj->life = 4;
    obj->radius = 300;
    obj->attack = 0;
    obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
    obj->flags.w &= ~0x8000;
    obj->unk8F = 0;
    obj->pathIdx = 0;
    obj->flags.w &= ~ZAKO_FLAG_PATH_BACK;
    D_80141154_type04SmashPending = 0;
    obj->flags.w |= (ZAKO_FLAG_WIDE_CULL | ZAKO_FLAG_HAS_ATTACH);
    obj->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(obj, 0xD, -1));
    obj->attach1 = PTOI(s32, Zako_AllocAttachPoint_80057160(obj, 6, 0x3E));
    Zako_WarpToPathPoint_80058658(PTOI(int, obj), 0);
    Zako_FacePathPoint_8005868C(obj, 1);
    D_80141150 = 0;
    obj->anim = 0;
    obj->animFrame = obj->animTable[0].start;
}

// A path walker (life 4) that charges Spike on sight. The help text says the T-Rex "won't be hurt by your
// weapons" (PAL .bin 0x2AB55B), and here only hit result 0xA takes a life (ZakoAI_Type04_HandleHits_8013D260).
// This type is the T-Rex: in room 0x04 it charges and rams its head into the rock step, and HandleHits plays the
// smash (seen in game). The room data agrees: the
// T-Rex letter (message 37) is room 0x04's MessageObj and room 0x04's .ZED places only type 0x04 plus three type 0x2F.
// At life 0 it sets status 1.
void ZakoAI_Type04_Update_8013DA44(Zako *obj) {
    s32 t;
    s32 negVz;

    if (!((obj->flags.w >> 3) & 1)) {
        ZakoAI_Type04_Init_8013D95C(obj);
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    if (obj->monkeySignal == ZAKO_SIGNAL_MONKEY_RESTORE) {
        obj->life = 0;
        obj->monkeySignal = 0;
    }

    obj->turnSpeed = 0x2D;
    ZakoAI_Type04_StepSounds_8013D5A4(obj);
    ((void (*)(Zako *))ZakoAI_Type04_Nop_8013D1B0)(obj);

    switch (obj->state) {
    case ZAKO_T04_STATE_WALK:
        Zako_FollowPath_800585F0(obj, 0x14, 0, 1);
        Obj_ApplyVelocity_80055510(obj);

        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            ZakoAI_Type04_LookForSpike_8013D8AC(obj);
        }
        break;
    case ZAKO_T04_STATE_TURN_ABOUT:
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            t = -obj->dir.vx;
            negVz = -obj->dir.vz;
            obj->dir.vx = t;
            obj->dir.vz = negVz;
            obj->heading = (obj->heading + 0x800) % 0x1000;
            ZakoAI_Type04_StartAlert_8013D7D4(obj);
        }
        break;
    case ZAKO_T04_STATE_ALERT:
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T04_STATE_CHARGE;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
        }
        break;
    case ZAKO_T04_STATE_CHARGE:
        if (ZakoAI_Type04_ChasePath_8013D6C4(obj, 0x3E, 0x12C, 0) != 0 || ZakoAI_Type04_CheckSight_8013D648(PTOI(s32, obj), 0xA00, 0) == 0) {
            ZakoAI_Type04_StartBrake_8013D80C(obj);
        } else {
            ZakoAI_Type04_HandleHits_8013D260(obj);
        }
        break;
    case ZAKO_T04_STATE_BRAKE:
        ZakoAI_Type04_HandleHits_8013D260(obj);
        Obj_ApplyVelocity_80055510(obj);
        Zako_SpawnEffect_80057524(obj, EFFECT_PUFF_LARGE, 0, 0, 0);

        if (obj->anim == 8 && obj->animFrame == obj->animTable[obj->anim].end) {
            obj->anim = 3;
            obj->animFrame = obj->animTable[3].start;
        }

        if (obj->countdown == 0 || --obj->countdown == 0 || Zako_IsNearPathPoint_8005848C(obj, (Vec3i *)&obj->posX, 0x32, obj->pathIdx) != 0) {
            obj->state = ZAKO_T04_STATE_CHARGE_END;
            obj->velZ = 0;
            obj->velY = 0;
            obj->velX = 0;
            obj->anim = 9;
            obj->animFrame = obj->animTable[9].start;
        }
        break;
    case ZAKO_T04_STATE_CHARGE_END:
        if (obj->anim == 9) {
            ZakoAI_Type04_HandleHits_8013D260(obj);
        }

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T04_STATE_WALK;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;

            if (D_80141154_type04SmashPending != 0) {
                D_80141154_type04SmashPending = 0;
                Obj_Countdown_800558AC(obj, 0x5A);
            }
        }
        break;
    case ZAKO_T04_STATE_GRAB:
        ZakoAI_Type04_AttackHit_8013D468(obj);

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T04_STATE_WALK;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
        }
        break;
    }

    if (obj->life == 0) {
        obj->status = 1;
    }
}

// ---- Zako type 0x01 -------------------------------------------------------

void ZakoAI_Type01_TakeBombHit_8013DDF8(Zako *z) {
    Unk88 *anims;
    s32 life;
    u8 left;

    if ((D_80141158_type01BombHit != 0) && (z->state != ZAKO_T01_STATE_REAR)) {
        anims = (Unk88 *)z->animTable;
        life = z->life;
        z->state = ZAKO_T01_STATE_REAR;
        z->anim = 2;
        z->animFrame = anims->anim2Start;
        z->status = 2;

        if (life != 0) {
            left = life - 1;
            z->life = left;

            if (left == 0) {
                D_80141160_type01StopAngle = (z->orbitAngle + 0x800) % 0x1000;
                Obj_PlaySE_80055424(z, 0x4E);
            }
        }
    }

    D_80141158_type01BombHit = 0;
}

void ZakoAI_Type01_PlaceBodyBox_8013DE98(Zako *z) {
    D_80141168_type01BodyBox.x = z->posX + ((z->dir.vx * 115) >> 10);
    D_80141168_type01BodyBox.y = z->posY - 0x104;
    D_80141168_type01BodyBox.z = z->posZ + ((z->dir.vz * 115) >> 10);

    if (D_800E78A5_zakoAreaDisp >= 2) {
        Zako_DebugDrawBox_800590EC((VECTOR *)&D_80141168_type01BodyBox, D_80141168_type01BodyBox.radius, D_80141168_type01BodyBox.height);
    }
}

// Zako fields as ZakoAI_Type01_LocalToWorld_8013DF3C and ZakoAI_Type01_SpawnPuffAt_8013DFC4 use them:
//   dir (rotation): read as a direction (vx, vz) scaled by 0x1000
void ZakoAI_Type01_LocalToWorld_8013DF3C(Zako *actor, SVECTOR *vector)
{
    int rxVz = (actor->dir.vx * vector->vz) >> 12;
    int rzVz = (actor->dir.vz * vector->vz) >> 12;
    int rzVx = (actor->dir.vz * vector->vx) >> 12;
    int rxVx = (actor->dir.vx * vector->vx) >> 12;

    vector->vx = actor->posX + rxVz - rzVx;
    vector->vy = actor->posY + vector->vy;
    vector->vz = actor->posZ + rzVz + rxVx;
}

void ZakoAI_Type01_SpawnPuffAt_8013DFC4(Zako *z, s32 step, s16 offX, s32 offZ) {
    Vec3s pos;
    s32 temp;

    temp = step * 20;
    pos.x = offX;
    pos.y = temp - 0x32;
    pos.z = offZ - temp;
    ZakoAI_Type01_LocalToWorld_8013DF3C(z, (SVECTOR *)&pos);
    Effect_Spawn_80069918(EFFECT_PUFF, &pos);
}

void ZakoAI_Type01_StepPuff_8013E010(Zako *z) {
    u8 mode;
    s32 diff;
    u32 step;

    mode = z->anim;
    diff = z->animFrame - z->animTable[mode].start;

    switch (mode) {
    case 1:
        step = diff - 4;
        if (step < 5U) {
            ZakoAI_Type01_SpawnPuffAt_8013DFC4(z, step, 0xBE, -0x6E);
            ZakoAI_Type01_SpawnPuffAt_8013DFC4(z, step, -0xBE, 0xE6);
        } else {
            step = diff - 0x11;
            if (step < 5U) {
                ZakoAI_Type01_SpawnPuffAt_8013DFC4(z, step, -0xBE, -0x6E);
                ZakoAI_Type01_SpawnPuffAt_8013DFC4(z, step, 0xBE, 0xE6);
            }
        }
        break;
    case 2:
        step = diff - 0x46;
        if (step < 5U) {
            ZakoAI_Type01_SpawnPuffAt_8013DFC4(z, step, -0xBE, 0xE6);
            ZakoAI_Type01_SpawnPuffAt_8013DFC4(z, step, 0xBE, 0xE6);
        }
        break;
    case 4:
        ZakoAI_Type01_SpawnPuffAt_8013DFC4(z, 0, -0xBE, 0xE6);
        ZakoAI_Type01_SpawnPuffAt_8013DFC4(z, 0, 0xBE, 0xE6);
        ZakoAI_Type01_SpawnPuffAt_8013DFC4(z, 0, -0xBE, -0x6E);
        ZakoAI_Type01_SpawnPuffAt_8013DFC4(z, 0, 0xBE, -0x6E);
        break;
    }
}

// SE 0xAC at animation frame frame1, 0xAD at frame2; frame1 is reused for the SE number.
void ZakoAI_Type01_PlayStepSE_8013E174(Zako *z, s32 frame1, s32 frame2) {
    s32 frame;

    frame = z->animFrame - z->animTable[z->anim].start;
    if (frame == frame1) {
        frame1 = 0xAC;
    } else if (frame == frame2) {
        frame1 = 0xAD;
    } else {
        return;
    }

    Obj_PlaySE_80055424(z, frame1);
}

void ZakoAI_Type01_StepSounds_8013E1C4(Zako *z) {
    switch (z->anim) {
    case 0:
        ZakoAI_Type01_PlayStepSE_8013E174(z, 0x10, 0x2E);
        break;
    case 1:
        ZakoAI_Type01_PlayStepSE_8013E174(z, 5, 0x12);
        break;
    }
}

void ZakoAI_Type01_AddBodyHitSphere_8013E214(Zako *z) {
    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        z->countdown = 0;
        return;
    }

    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x12C, D_80141168_type01BodyBox.x, D_80141168_type01BodyBox.y, D_80141168_type01BodyBox.z, 1, 0x203);
}

void ZakoAI_Type01_Orbit_8013E284(Zako *z) {
    s32 phase;
    phase = Zako_AnimPhaseWave_80056030(z, 5, 2, 6);
    Zako_OrbitPoint_80056258(z, z->homeX, z->homeZ, D_8014115C_type01OrbitRadius, phase);
}

void ZakoAI_Type01_CheckRiderCaught_8013E2D8(Zako *z) {
    if (z->monkeySignal == ZAKO_SIGNAL_MONKEY_RESTORE) {
        z->state = ZAKO_T01_STATE_STOPPED;
        z->anim = 5;
        z->animFrame = z->animTable[5].start;
        z->life = 0;
        z->monkeySignal = 0;
        ZakoAI_Type01_Orbit_8013E284(z);
    }
}

void ZakoAI_Type01_Init_8013E320(Zako *z) {
    z->shadowSize = 0x12C;
    z->radius = 0x12C;
    z->height = 0x258;
    z->collFlags = -0x4000;
    z->turnSpeed = 0x16;
    z->life = 3;
    D_80141158_type01BombHit = 0;
    z->attack = 0;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_HITTABLE) | ZAKO_FLAG_WIDE_CULL;
    Zako_PlaceRandomAroundHome_80056D00(z, z->areaRadius);
    D_8014115C_type01OrbitRadius = 0x3E8;
    z->unkA8 = 0;
    D_80141168_type01BodyBox.radius = 0xA0;
    D_80141168_type01BodyBox.height = 0x118;
    D_80141168_type01BodyBox.attack = 1;
    D_80141168_type01BodyBox.flags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
    ZakoAI_Type01_PlaceBodyBox_8013DE98(z);
    Collision_Set_80071EA4(5, &D_80141168_type01BodyBox, (CollisionOwner *)z);
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    Zako_SpawnType_80056BE4(0x30, PTOI(s32, &z->posX), z->slot);
}

// Type 0x01 orbits its home and carries a Collision_Set(5) body box. It spawns a type 0x30 rider, and the rider throws type 0x4F bombs. A bomb that Spike knocks back into the box (contact 5) damages it (life 3).
// The game's help text says to hit the bombs back at "that Triceratops" to knock the monkey off his back
// (PAL .bin 0x2C24D5 / 0x2C24F4). This type is that Triceratops: in room 0x05 a bomb hit (the
// hit forced) makes it rear (seen in game). The room data agrees: the letter (message 77)
// is room 0x05's MessageObj and room 0x05's .ZED places exactly types 0x01, 0x30 and three 0x4F.
// Type 0x30 is a helmeted monkey riding this Triceratops, but a zako, not the catchable monkey: in room 0x05 the
// Monkey slot does not move with the Triceratops (seen in game).
void ZakoAI_Type01_Update_8013E40C(Zako *obj) {
    u16 t;

    if (!((obj->flags.w >> 3) & 1)) {
        ZakoAI_Type01_Init_8013E320(obj);
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);
    ZakoAI_Type01_CheckRiderCaught_8013E2D8(obj);
    ZakoAI_Type01_StepSounds_8013E1C4(obj);
    ZakoAI_Type01_StepPuff_8013E010(obj);
    ZakoAI_Type01_TakeBombHit_8013DDF8(obj);

    if (obj->life == 0) {
        obj->status = 1;
    }

    switch (obj->state) {
    case ZAKO_T01_STATE_WALK:
        ZakoAI_Type01_Orbit_8013E284(obj);

        if (obj->life == 0 && ABS(obj->orbitAngle - D_80141160_type01StopAngle) < 5) {
            obj->state = ZAKO_T01_STATE_STOPPED;
        }
        break;
    case ZAKO_T01_STATE_REAR:
        if (obj->animFrame == obj->animTable[obj->anim].start + 0x1E) {
            Obj_PlaySE_80055424(obj, 0xAF);
        }

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T01_STATE_RUN;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
            Obj_Countdown_800558AC(obj, 0xB4);
        }
        break;
    case ZAKO_T01_STATE_RUN:
        Zako_OrbitPoint_80056258(obj, obj->homeX, obj->homeZ, D_8014115C_type01OrbitRadius, 7);
        ZakoAI_Type01_AddBodyHitSphere_8013E214(obj);

        if (Obj_Countdown_800558AC(obj, -1) == 0 && obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T01_STATE_SLOW;
            obj->anim = 4;
            obj->animFrame = obj->animTable[4].start;
            obj->unkA8 = 0x38;
        }
        break;
    case ZAKO_T01_STATE_SLOW:
        if (obj->unkA8 != 0) {
            obj->unkA8--;
        }

        Zako_OrbitPoint_80056258(obj, obj->homeX, obj->homeZ, D_8014115C_type01OrbitRadius, obj->unkA8 >> 3);

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T01_STATE_WALK;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
        }
        break;
    case ZAKO_T01_STATE_STOPPED:
        switch (obj->anim) {
        case 0:
            ZakoAI_Type01_Orbit_8013E284(obj);
            break;
        case 7:
            if (obj->animFrame == obj->animTable[7].start + 0xA) {
                Obj_PlaySE_80055424(obj, 0xAF);
            }
            break;
        }

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            switch (obj->anim) {
            case 0:
                obj->anim = 6;
                obj->animFrame = obj->animTable[6].start;
                break;
            case 6:
                obj->anim = 5;
                obj->animFrame = obj->animTable[5].start;
                break;
            default:
                t = D_800AE9D0_rand1 * 5 + 1;
                D_800AE9D0_rand1 = t;

                if (((t >> 8) % 10U) < 4) {
                    obj->anim = 7;
                    obj->animFrame = obj->animTable[7].start;
                } else {
                    obj->anim = 5;
                    obj->animFrame = obj->animTable[5].start;
                }
                break;
            }
        }
        break;
    }

    ZakoAI_Type01_PlaceBodyBox_8013DE98(obj);
}

// ---- Zako type 0x4F -------------------------------------------------------

void ZakoAI_Type4F_SpawnFuseSpark_8013E7D8(Zako *z) {
    Vec3s pos;

    if (z->size != 0) {
        pos.x = z->posX;
        pos.y = z->posY - 0xAA;
        pos.z = z->posZ;
        Effect_Spawn_80069918(0x10B, &pos);
    }
}

void ZakoAI_Type4F_Bounce_8013E82C(Zako *z) {
    s16 groundY;

    groundY = Zako_GetGroundY_80056C78(z, 0, 0, 0);
    z->velY += 7;
    Obj_ApplyVelocity_80055510(z);

    if (groundY < z->posY) {
        z->posY = groundY;

        if (z->unk8F == 2) {
            z->state = ZAKO_T4F_STATE_LANDED;
            z->velY = 0;
            Obj_Countdown_800558AC(z, 0x28);
        } else {
            z->velY = -z->velY / 3;
            z->unk8F++;
            z->velX = z->velX / 2;
            z->velZ = z->velZ / 2;
            Obj_PlaySE_80055424(z, 0x51);
        }
    }
}

void ZakoAI_Type4F_PlaceAtThrower_8013E934(Zako *z, Zako *thrower) {
    SVECTOR *hand = (SVECTOR *)thrower->attach0;
    z->posX = hand->vx - (-(thrower->dir.vz * 40) >> 12);
    z->posY = hand->vy;
    z->posZ = hand->vz + (-(thrower->dir.vx * 40) >> 12);
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type4F_Explode_8013E994(Zako *z) {
    s16 pos[3];

    pos[0] = z->posX;
    pos[1] = z->posY;
    pos[2] = z->posZ;
    Effect_Spawn_80069918(EFFECT_EXPLOSION, pos);
    Zako_Kill_80051EB8(z, 0);
    z->kbMode = ZAKO_KB_NONE;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_KB_DONE;
    Obj_PlaySE_80055424(z, 0x6E);
    Zako_AddHitSphereNear_80058240(z, 0x12C, z->posX, z->posY, z->posZ, 0x201, 0x202);
}

void ZakoAI_Type4F_CheckHitMount_8013EA38(Zako *z) {
    if ((z->contact >> 0x1C) == 5) {
        D_80141158_type01BombHit = 1;
        ((void (*)(void))ZakoAI_Type4F_Explode_8013E994)();
        return;
    }

    if (z->state == ZAKO_T4F_STATE_THROW) {
        z->state = ZAKO_T4F_STATE_LANDED;
    }
}

void ZakoAI_Type4F_Init_8013EA8C(Zako *z) {
    Zako *thrower;

    z->shadowSize = 0x64;
    z->attack = 0x800;
    // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
    z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
    z->kbForce = 4;
    z->kbIndex = 2;
    z->radius = 0x50;
    z->height = 0xC8;
    z->life = 0xA;
    z->unk8F = 0;
    z->flags.w &= ~ZAKO_FLAG_HITTABLE;
    thrower = &D_800E6A20_zako[z->parent];
    z->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    ZakoAI_Type4F_PlaceAtThrower_8013E934(z, thrower);
    z->dir = thrower->dir;
    z->size = 0;
    Obj_Countdown_800558AC(z, 0x23);
    z->state = ZAKO_T4F_STATE_THROW;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
}

void ZakoAI_Type4F_KnockBack_8013EB8C(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        Zako_ApplyKnockback_8005242C(z, Collision_GetShape_800721D0(*(u16 *)&z->contact & 0xFFF));
        Sound_PlaySE_800878D0(0x5F);
        Sound_PlaySE_800878D0(0x15);
    }
}

s32 ZakoAI_Type4F_KillUnlessMountState1_8013EBE8(Zako *z, Zako *thrower) {
    Zako *p;

    p = &D_800E6A20_zako[thrower->parent];
    if (p->state == ZAKO_T01_STATE_WALK && p->life != 0) {
        return 0;
    }

    Zako_Kill_80051EB8(z, 0);
    return 1;
}

// The bomb the type 0x30 rider throws; Spike can knock it back (contact kind 0xB) into the type 0x01 mount's body box
// (contact kind 5). The help text (PAL .bin 0x2C24D5) says to hit the bombs back at the Triceratops; type 0x01 is that
// Triceratops, with this bomb as a black round bomb with a lit fuse that explodes (seen in game in room 0x05; room
// 0x05's .ZED is 01 30 4F 4F 4F).
void ZakoAI_Type4F_Update_8013EC54(Zako *z) {
    Zako *thrower;
    s16 ang;
    s32 rem;
    u8 count;

    thrower = &D_800E6A20_zako[z->parent];

    if (!((z->flags.w >> 3) & 1)) {
        ZakoAI_Type4F_Init_8013EA8C(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->kbMode != ZAKO_KB_NONE) {
        ZakoAI_Type4F_CheckHitMount_8013EA38(z);
        z->hitFlash = 0;
        return;
    }

    if ((z->flags.w >> 20) & 1) {
        z->flags.w &= ~ZAKO_FLAG_KB_DONE;
        ZakoAI_Type4F_Explode_8013E994(z);
    }

    ZakoAI_Type4F_SpawnFuseSpark_8013E7D8(z);
    ZakoAI_Type4F_KnockBack_8013EB8C(z);

    switch (z->state) {
    case ZAKO_T4F_STATE_LANDED:
        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type4F_Explode_8013E994(z);
        }
        break;
    case ZAKO_T4F_STATE_THROW:
        if (ZakoAI_Type4F_KillUnlessMountState1_8013EBE8(z, thrower) == 0) {
            if (z->countdown != 0) {
                ZakoAI_Type4F_PlaceAtThrower_8013E934(z, thrower);
                count = z->countdown - 1;
                z->countdown = count;

                if (count == 0x1B) {
                    z->size = 0xA;
                }

                if (z->countdown == 0) {
                    ang = thrower->heading;
                    rem = (ang + 0x14A) % 0x1000;
                    z->velX = (u32)(rcos(rem) * 5) >> 9;
                    z->velZ = (u32)(rsin(rem) * 5) >> 9;
                    z->velY = -0x38;
                }
            } else {
                ZakoAI_Type4F_Bounce_8013E82C(z);
            }
        }
        break;
    }
}

// ---- Zako types 0x30, 0x3B ------------------------------------------------

void ZakoAI_Type30_3B_DrawLampGlow_8013EE34(Zako *z) {
    Vec3s pos;
    Vec3s *att;

    att = (Vec3s *)z->attach1;
    pos.x = att->x;
    pos.y = att->y + 0xDC;
    pos.z = att->z;
    Effect_DrawGlow_8006AC50((SVECTOR *)&pos, 2, 0);
}

void ZakoAI_Type30_3B_CopyMountPose_8013EE80(Zako *destination, Zako *source)
{
    destination->posX = source->posX;
    destination->posY = source->posY;
    destination->posZ = source->posZ;
    destination->dir = source->dir;
    destination->heading = source->heading;
}

// The rider: copies its mount's (type 0x01, zako[parent]) pose and plays the mount's anim + 4; when it sees Spike
// (tested on the mount's animFrame 0) it spawns a type 0x4F bomb at its hand (SE 0x53); it is killed (not knocked off)
// when the mount's life reaches 0. The help text (PAL .bin 0x2C24F4) puts a monkey on the Triceratops's back; this
// rider is a zako, not that catchable monkey: in room 0x05 the Monkey slot does not move with the Triceratops
// (seen in game). Room 0x05's letter (message 77) and .ZED (types 0x01, 0x30 and
// three 0x4F) are unverified.
// Shared by types 0x30 and 0x3B (from the code).
void ZakoAI_Type30_3B_Update_8013EED0(Zako *e) {
    Zako *other;

    other = &D_800E6A20_zako[e->parent];

    if (!((e->flags.w >> 3) & 1)) {
        e->shadowSize = 0x32;
        e->turnSpeed = 0x5B;
        ZakoAI_Type30_3B_CopyMountPose_8013EE80(e, other);
        e->flags.w |= ZAKO_FLAG_HAS_ATTACH;
        e->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(e, 0x12, -1));
        e->attach1 = PTOI(s32, Zako_AllocAttachPoint_80057160(e, 6, 0x45));
        e->state = ZAKO_T30_3B_STATE_RIDE;
        e->anim = 4;
        e->animFrame = e->animTable[4].start;
        e->flags.w |= ZAKO_FLAG_INIT;
    }

    ZakoAI_Type30_3B_CopyMountPose_8013EE80(e, other);
    ZakoAI_Type30_3B_DrawLampGlow_8013EE34(e);

    if (other->life == 0) {
        Zako_Kill_80051EB8(e, 0);
    }

    switch (e->state) {
    case ZAKO_T30_3B_STATE_RIDE:
        if (e->anim != other->anim + 4) {
            e->anim = other->anim + 4;
            e->animFrame = e->animTable[e->anim].start;
        }

        if (other->animFrame == 0) {
            if (Zako_SeesPlayer_800567D8(e, 0x5A, 0xB50, 0x600) != 0) {
                ZakoAI_Type4F_PlaceAtThrower_8013E934((Zako *)(Zako_SpawnType_80056BE4(0x4F, 0, e->slot)), e);
                e->state = ZAKO_T30_3B_STATE_THROW;
                e->anim = 9;
                e->animFrame = e->animTable[e->anim].start;
                Obj_PlaySE_80055424(e, 0x53);
            }
        }
        break;
    case ZAKO_T30_3B_STATE_THROW:
        if (other->state != ZAKO_T01_STATE_WALK) {
            e->state = ZAKO_T30_3B_STATE_RIDE;
        } else if (e->animFrame >= e->animTable[e->anim].end) {
            e->state = other->state;
        } else {
            break;
        }

        e->anim = other->anim + 4;
        e->animFrame = other->animFrame + e->animTable[4].start;
        break;
    }
}

// ---- Zako type 0x00 -------------------------------------------------------

void ZakoAI_Type00_FlapSE_8013F100(Zako *z) {
    if (z->animFrame == z->animTable[z->anim].start + 5) {
        Obj_PlaySE_80055424(z, 0xB2);
    }
}

void ZakoAI_Type00_Circle_8013F144(Zako *z) {
    s32 dx;
    s16 dy;
    s32 dist;

    z->orbitAngle = (z->orbitAngle + 0xB) % 0x1000;
    dx = (rcos(z->orbitAngle) * z->areaRadius) >> 12;
    z->velX = z->homeX + dx - z->posX;
    z->velZ = z->homeZ + ((rsin(z->orbitAngle) * z->areaRadius) >> 12) - z->posZ;
    dy = (u16)z->homeY + 0x1F4 - z->posY;
    z->velY = dy;
    dist = Math_Sqrt_800465A4(z->velX * z->velX + z->velZ * z->velZ + dy * dy);
    if (dist >= 0x15) {
        dist = 0x14;
    }

    Zako_SetMoveDir_80055544(z, &z->velX, dist, 0);
    Obj_ApplyVelocity_80055510(z);
}

void ZakoAI_Type00_CheckSwoop_8013F26C(Zako *e) {
    if ((e->state - 2) >= 2U) {
        if (Player_WithinXZ_80057114(e->homeX, e->homeZ, e->areaRadius) != 0) {
            e->state = ZAKO_T00_STATE_SWOOP_WINDUP;
            e->anim = 2;
            e->animFrame = e->animTable[2].start;
            Obj_PlaySE_80055424(e, 0xB3);
            e->scaleX = D_800EC2A0_player.posX;
            e->scaleZ = D_800EC2A0_player.posZ;
        }
    }
}

void ZakoAI_Type00_GrabPoint_8013F300(Zako *z, Vec3s *out) {
    Vec3s *att;

    att = (Vec3s *)z->attach0;
    out->x = (z->posX + (att->x * 2)) / 3;
    out->y = z->posY - 0x1A4;
    out->z = (z->posZ + (att->z * 2)) / 3;
}

void ZakoAI_Type00_AddGrabHitSphere_8013F368(Zako *z) {
    Struct8013F300 pt;

    ZakoAI_Type00_GrabPoint_8013F300(z, (Vec3s *)&pt);
    z->hit[0] = Zako_AddGrabHitSphere_80058344(PTOI(s32, z), (Vec3s *)&pt, 0xC8);
}

s32 ZakoAI_Type00_IsSpikeInGrab_8013F3A4(Zako *z) {
    s16 grab[4];
    s32 dx, dy, dz;
    s32 spikeY;
    s32 ret;

    ZakoAI_Type00_GrabPoint_8013F300(z, (Vec3s *)grab);
    ret = 0;
    dx = D_800EC2C4_playerPosX - grab[0];
    if (dx >= 0 ? (dx < 0x80) : ((grab[0] - D_800EC2C4_playerPosX) < 0x80)) {
        spikeY = D_800EC2C8_playerPosY + 0x1F4;
        dy = spikeY - z->posY;
        if (dy >= 0 ? (dy < 0x80) : ((z->posY - spikeY) < 0x80)) {
            dz = D_800EC2CC_playerPosZ - grab[2];
            if (dz >= 0 ? (dz < 0x80) : ((grab[2] - D_800EC2CC_playerPosZ) < 0x80)) {
                ret = 1;
            }
        }
    }

    return ret;
}

// unused1..unused3 are never read; the only caller (Update) passes z alone
// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type00_Swoop_8013F484(Zako *z, s16 unused1, s16 unused2, s16 unused3) {
    s16 dir[3];
    s16 grab[3];
    s32 groundY;
    s32 targetY;
    s32 dy;

    ZakoAI_Type00_GrabPoint_8013F300(z, (Vec3s *)grab);
    groundY = Zako_GetGroundY_80056C78(z, 0, 0, 0);
    targetY = groundY + 0x1F4;
    dy = (targetY - z->posY) >> 2;
    if (dy >= 0x33) {
        dy = 0x32;
    }

    z->velY = dy;
    dir[0] = z->scaleX - grab[0];
    dir[1] = 0;
    dir[2] = z->scaleZ - grab[2];
    if (dir[0] * dir[0] + dir[2] * dir[2] >= 0xE11) {
        VectorNormalSS((SVECTOR *)dir, (SVECTOR *)dir);
        z->velX = (dir[0] * 15) >> 10;
        z->velZ = (dir[2] * 15) >> 10;
    } else {
        z->velX = dir[0];
        z->velZ = dir[2];
    }

    Obj_ApplyVelocity_80055510(z);

    if (ZakoAI_Type00_IsSpikeInGrab_8013F3A4(z) != 0) {
        z->state = ZAKO_T00_STATE_GRAB;
        z->orbitAngle = 0;
        z->flags.w |= 1;
    } else if (groundY < z->posY - 0x1B4) {
        z->state = ZAKO_T00_STATE_GRAB;
        z->flags.w &= ~1;
    }

    ZakoAI_Type00_FlapSE_8013F100(z);
}

void ZakoAI_Type00_UpdateCarry_8013F5FC(Zako *z) {
    if (z->flags.w & 1) {
        if ((z->state == ZAKO_T00_STATE_CARRY) && (ZakoAI_Type00_IsStickShaken_8013D000() != 0)) {
            z->state = ZAKO_T00_STATE_CIRCLE;
            z->anim = 0;
            z->flags.w &= ~1;
            z->animFrame = z->animTable[0].start;
            Obj_Countdown_800558AC(z, 0x3C);
            return;
        }

        ZakoAI_Type00_AddGrabHitSphere_8013F368(z);
    }
}

// Type 0x00 circles below home (homeY + 0x1F4; y grows down). When Spike is in range it swoops to where he stood; if he is in the grab box (flags bit 0) it rises and flies to (-0xEC2, homeY, 0x731), clearing bit 0 on arrival, and UpdateCarry keeps a grab hit sphere on it while bit 0 is set. In state 7, stick travel (rightTravel/leftTravel >= 0x321) clears bit 0 and returns it to circling.
void ZakoAI_Type00_Update_8013F694(Zako *obj) {
    u16 t;

    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 0x64;
        obj->turnSpeed = 0x16;
        t = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = t;
        obj->orbitAngle = (((t >> 8) * 3 << 12) / 360) % 0x1000;
        // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
        obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE;
        obj->attack = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->size = 0x1E;
        obj->flags.w |= ZAKO_FLAG_HAS_ATTACH;
        obj->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(obj, 0x11, 0xA1));
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    switch (obj->state) {
    case ZAKO_T00_STATE_CIRCLE:
        ZakoAI_Type00_Circle_8013F144(obj);

        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            ZakoAI_Type00_CheckSwoop_8013F26C(obj);
        }
        break;
    case ZAKO_T00_STATE_SWOOP_WINDUP:
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T00_STATE_SWOOP;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
        }
        break;
    case ZAKO_T00_STATE_SWOOP:
        ((void (*)(Zako *))ZakoAI_Type00_Swoop_8013F484)(obj);
        break;
    case ZAKO_T00_STATE_GRAB:
        ZakoAI_Type00_FlapSE_8013F100(obj);

        if (ZakoAI_Type00_IsSpikeInGrab_8013F3A4(obj) != 0) {
            obj->orbitAngle = 0;
            obj->flags.w |= 1;
        }

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T00_STATE_RISE;
            obj->anim = 4;
            obj->animFrame = obj->animTable[4].start;
        }
        break;
    case ZAKO_T00_STATE_RISE:
        obj->posY -= 0x32;
        if (obj->posY - 0x1F4 < obj->homeY - 0x334) {
            if (obj->flags.w & 1) {
                obj->state = ZAKO_T00_STATE_CARRY;
                obj->anim = 1;
                obj->animFrame = obj->animTable[1].start;
            } else {
                obj->state = ZAKO_T00_STATE_MISSED;
                obj->anim = 3;
                obj->animFrame = obj->animTable[3].start;
            }
        }

        ZakoAI_Type00_FlapSE_8013F100(obj);
        break;
    case ZAKO_T00_STATE_MISSED:
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T00_STATE_CIRCLE;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
        }
        break;
    case ZAKO_T00_STATE_CARRY:
        ZakoAI_Type00_FlapSE_8013F100(obj);

        if (Zako_MoveToPoint_80055738(obj, -0xEC2, obj->homeY, 0x731, 0x2C) != 0) {
            obj->state = ZAKO_T00_STATE_RELEASE;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
            obj->flags.w &= ~1;
            obj->velY = 0x3E;
        } else {
            Obj_ApplyVelocity_80055510(obj);
        }
        break;
    case ZAKO_T00_STATE_RELEASE:
        obj->posY += obj->velY;
        obj->velY -= 5;

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T00_STATE_CIRCLE;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
        }
        break;
    }

    ZakoAI_Type00_UpdateCarry_8013F5FC(obj);
}

// ---- Zako type 0x41 -------------------------------------------------------

void ZakoAI_Type41_Update_8013FA24(Zako *obj) {
    u16 t;

    if (!((obj->flags.w >> 3) & 1)) {
        // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
        obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
        obj->height = 0xDC;
        obj->radius = 0x78;
        obj->shadowSize = 0x96;
        obj->attack = 0;
        obj->anim = 0;
        obj->flags.w &= ~1;
        obj->size = 0x10;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    if ((obj->contact >> 28) == CONTACT_HIT_BY_ATTACK && obj->anim != 4) {
        obj->flags.w &= ~1;
        Zako_SetStateAnim_80056E70(obj, 2, 4);
        Obj_PlaySE_80055424(obj, 0x15);
    }

    if (obj->state == ZAKO_T41_STATE_IDLE) {
        switch (obj->monkeySignal) {
        case ZAKO_SIGNAL_MONKEY_ENTER_NODE:
            if (!(obj->flags.w & 1)) {
                obj->flags.w |= 1;
                Zako_SetStateAnim_80056E70(obj, 2, 6);
            } else {
                obj->flags.w &= ~1;
                Zako_SetStateAnim_80056E70(obj, 2, 4);
            }
            break;
        case ZAKO_SIGNAL_MONKEY_IN_PLACE:
            t = D_800AE9D2_rand2 * 5 + 1;
            D_800AE9D2_rand2 = t;
            Zako_SetStateAnim_80056E70(obj, 2, (s32)(((t >> 8) * 5U) >> 7) < 5 ? 1 : 3);
            break;
        }
    }

    obj->monkeySignal = 0;

    if (obj->state == ZAKO_T41_STATE_ANIM) {
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T41_STATE_IDLE;

            if (obj->anim == 4) {
                obj->anim = 5;
                obj->animFrame = obj->animTable[5].start;
            } else {
                obj->anim = 0;
                obj->animFrame = obj->animTable[0].start;
            }
        }
    }
}

// ---- Zako type 0x2F -------------------------------------------------------

void ZakoAI_Type2F_PlaySENear_8013FC44(Zako *z, s32 se) {
    if (Player_WithinXZ_80057114(z->posX, z->posZ, 0xA00) != 0) {
        Obj_PlaySE_80055424(z, se);
    }
}

// Empty. Nothing in the overlay calls it, and no pointer to it was found in the overlay or the main EXE.
void Unused_EmptyStub_8013FC90(void) {

}

// Type 0x2F is an endless projectile. It is launched upward from near home, lands with emitters, effect 0xCA and SE 0x94/0x43 (played only near Spike), and relaunches at once from a random point around home (the 30-frame countdown only skips the landing test). main's ZakoAI_Type2F_80054C7C calls this address for levels 3 and 33; level 33 (attract demo 0, room 0x63) loads this overlay, bns.033000, and calls it (seen in game).
void ZakoAI_Type2F_Update_8013FC98(Zako *z) {
    SVECTOR pos;
    s32 groundY;
    s32 i;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->attack = 0x201;
        z->collFlags = -0x7DFE;
        Zako_PlaceRandomAroundHome_80056D00(z, 100);
        z->velY = -0x78 - (s32)((((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 8) * 5U) >> 5);
        z->posY += 100;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    z->velY += 4;
    Obj_ApplyVelocity_80055510(z);

    if (((z->flags.w >> 2) & 1) == 0) {
        pos.vx = z->posX;
        pos.vy = z->posY;
        pos.vz = z->posZ;
        Zako_AddHitSphereNear_80058240(z, 100, z->posX, z->posY, z->posZ, z->attack, z->collFlags);
        Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&pos, D_80141058_type2FFlameEffect, 0);
        Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&pos, D_80141058_type2FFlameEffect, 0);

        if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 7) == 0) {
            Effect_SpawnFrom_8006974C(0xC9, (Vec3s *)&pos, D_80141058_type2FFlameEffect, 0);
        }
    }

    if (z->countdown == 0) {
        if ((groundY = Zako_GetGroundY_80056C78(z, 0, 0, 0)) < z->posY) {
            pos.vx = z->posX;
            pos.vy = groundY;
            pos.vz = z->posZ;
            Effect_SpawnRings_800702E4(&pos, &D_80140F10_type2FRingEffect, 1, 0, 0);
            Effect_SpawnRings_800702E4(&pos, (RingEffect *)D_800B1FFC_explosionDisc, 1, 0, 0);

            for (i = 0; i < 16; i++) {
                Effect_SpawnFrom_8006974C(0xCA, (Vec3s *)&pos, D_80141058_type2FFlameEffect, 0);
            }

            Zako_PlaceRandomAroundHome_80056D00(z, z->areaRadius);
            z->velZ = 0;
            z->velX = 0;
            z->posY = z->homeY;
            z->velY = -0x78 - (s32)((((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 8) * 5U) >> 5);
            Obj_Countdown_800558AC(z, 0x1E);
            ZakoAI_Type2F_PlaySENear_8013FC44(z, 0x94);
            ZakoAI_Type2F_PlaySENear_8013FC44(z, 0x43);
        }
    } else {
        z->countdown--;
    }
}

// ---- Zako type 0x28 -------------------------------------------------------

void ZakoAI_Type28_LoadModelAtZako_8013FF84(Zako *src, ShotModel *model, s32 id) {
    Zako_SetTypeModel_80052058((Zako *)model, id);
    Zako_GetAnimTable_800520C8((Zako *)model, id);
    model->animFrame = 0;
    model->dir.pad = 3;
    *(Bytes8 *)&model->dir = *(Bytes8 *)&src->dir;     // a byte-aligned 8-byte copy, not an SVECTOR assignment
    model->posX = src->posX;
    model->posY = src->posY;
    model->posZ = src->posZ;
}

void ZakoAI_Type28_DrawShot_80140024(s32 idx, s32 scale) {
    VECTOR scaleVec;
    ShotModel *model;

    model = &D_80141240_type28ShotModel[idx];
    if (Obj_IsOffscreen_80051430((VECTOR *)&model->posX, 0, 0) == 0) {
        scaleVec.vz = scale << 8;
        scaleVec.vy = scale << 8;
        scaleVec.vx = scale << 8;
        Matrix_FromDir_8001486C(&model->dir, model->boneMats);
        ScaleMatrix(model->boneMats, &scaleVec);
        Model_PoseBones_800157A0((SkinnedModel *)model, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)model);
        Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (SkinnedModel *)model);
    }
}

void ZakoAI_Type28_InitShots_801400EC(Zako *z) {
    s32 i;

    ZakoAI_Type28_LoadModelAtZako_8013FF84(z, D_80141240_type28ShotModel, 0x83);

    for (i = 7; i >= 0; i--) {
        D_801411A0_type28Shots[i].timer = 0;
    }

    Zako_AddFrameHook_800575A8(&ZakoAI_Type28_UpdateShots_801403C0);
}

s32 ZakoAI_Type28_FindFreeShot_80140140(void) {
    s32 i;

    for (i = 7; i >= 0; i--) {
        if (D_801411A0_type28Shots[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type28_FireShot_8014017C(Zako *z, s32 height, s16 reach) {
    s32 idx;
    ZakoType28Shot *shot;
    s16 c;
    s16 s;

    idx = ZakoAI_Type28_FindFreeShot_80140140();
    if (idx != -1) {
        shot = &D_801411A0_type28Shots[idx];
        c = rcos(z->heading);
        s = rsin(z->heading);
        shot->x = z->posX + ((c * reach) >> 12);
        shot->y = z->posY - height;
        shot->z = z->posZ + ((s * reach) >> 12);
        shot->vx = c / 48;
        shot->vz = s / 48;
        shot->vy = -0x28;
        shot->timer = shot->timer + 1;
        shot->owner = z->slot;
    }
}

s32 ZakoAI_Type28_ShotHitGround_801402B4(ZakoType28Shot *shot) {
    return Ground_GetHeight_80043420(shot->x, shot->y, shot->z) < shot->y;
}

void ZakoAI_Type28_ShotTrail_801402F8(ZakoType28Shot *shot) {
    Vec3s pos;

    pos.x = shot->x;
    pos.y = shot->y;
    pos.z = shot->z;
    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &pos);
}

// The same code as Raining Lake's ZakoAI_Type28_ShotBurstRays (16 effect-0xA spawns, an effect 0x16 on every other
// one, then EFFECT_PUFF and EFFECT_RAYS), other code than Primitive Ocean's ZakoAI_Type28_ShotBurst.
void ZakoAI_Type28_ShotBurstRays_80140338(u16 *shot) {
    u16 pos[3];
    s32 i;

    pos[0] = shot[0];
    pos[1] = shot[1];
    pos[2] = shot[2];
    i = 0;
    do {
        Effect_Spawn_80069918(0xA, pos);

        if (i & 1) {
            Effect_Spawn_80069918(0x16, pos);
        }

        i += 1;
    } while (i < 0x10);

    Effect_Spawn_80069918(EFFECT_PUFF, pos);
    Effect_Spawn_80069918(EFFECT_RAYS, pos);
}

void ZakoAI_Type28_UpdateShots_801403C0(void) {
    ZakoType28Shot *p;
    Zako *owner;
    s32 i;
    ShotModel *g = D_80141240_type28ShotModel;

    for (i = 7; i >= 0; i--) {
        p = &D_801411A0_type28Shots[i];
        if (p->timer != 0) {
            p->timer++;
            p->vy += 4;
            owner = &D_800E6A20_zako[p->owner];
            ZakoAI_Type28_ShotTrail_801402F8(p);
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;

            if (Zako_PopHitResult_8005830C(owner, 0) == CONTACT_ATTACK_LANDED) {
                p->timer = 0;
                ZakoAI_Type28_ShotBurstRays_80140338((u16 *)p);
                Obj_PlaySE_80055424(owner, 0x6B);
                continue;
            }

            if (ZakoAI_Type28_ShotHitGround_801402B4(p) != 0 || owner->posY + 0x600 < p->y) {
                p->timer = 0;
                ZakoAI_Type28_ShotBurstRays_80140338((u16 *)p);
                continue;
            }

            g->posX = p->x;
            g->posY = p->y;
            g->posZ = p->z;
            g->dir.vx = p->vx;
            g->dir.vy = p->vy;
            g->dir.vz = p->vz;
            VectorNormalSS(&g->dir, &g->dir);
            ZakoAI_Type28_DrawShot_80140024(0, 3);
            owner->hit[0] = PTOI(s32, Zako_AddHitSphere_8005815C(owner, 0x1E, p->x, p->y, p->z, 1, 0x203));
        }
    }
}

void ZakoAI_Type28_BurrowEffect_8014059C(Zako *z) {
    Zako_SpawnEffect_80057524(z, EFFECT_FLASH_WHITE, 0, 0, 0);
}

void ZakoAI_Type28_CheckSpikeHit_801405C8(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK && !((z->flags.w >> 1) & 1)) {
        z->prevAnim = z->anim;
        z->anim = z->hitAnim;
        z->animFrame = z->animTable[z->anim].start;
        Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
    }
}

void ZakoAI_Type28_StartEmerge_80140658(Zako *z) {
    z->state = ZAKO_T28_STATE_EMERGE;
    z->anim = 1;
    z->animFrame = z->animTable[1].start;
    z->velZ = 0;
    z->velY = 0;
    z->velX = 0;
    ZakoAI_Type28_BurrowEffect_8014059C(z);
    Obj_TurnToward_8005687C(z, (D_800EC2A0_player.posX - z->posX), (D_800EC2A0_player.posZ - z->posZ), 0, 0x1000);
}

void ZakoAI_Type28_Fire_801406E8(Zako *z) {
    z->unk8F++;
    if (z->unk8F < 2) {
        ZakoAI_Type28_FireShot_8014017C(z, 0x46, 0xA0);
        Obj_PlaySE_80055424(z, 0x4B);
    } else {
        Obj_PlaySE_80055424(z, 0x48);
    }
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type28_InitStats_8014074C(Zako *obj) {
    s16 temp;

    temp = obj->homeX;
    obj->radius = 0xC8;
    obj->turnSpeed = 0x5B;
    obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
    obj->hitAnim = 5;
    obj->weight = 8;
    obj->size = 0xE;
    obj->drops = 1;
    obj->anim = 1;
    obj->shadowSize = 0;
    obj->attack = 0;
    obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
    obj->animFrame = obj->animTable[1].start;
    Obj_Countdown_800558AC(obj, (temp % 60) + 60);
    Zako_DisableCollision_80051E54(obj);
}

s32 ZakoAI_Type28_CheckShotHit_80140824(Zako *z) {
    u32 hit;

    Zako_TurnToPlayer_8005698C(z);
    hit = z->contact >> 0x1C;
    if (hit == CONTACT_ATTACK_LANDED) {
        z->state = hit;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        ZakoAI_Type28_BurrowEffect_8014059C(z);
    } else {
        return 0;
    }

    return 1;
}

void ZakoAI_Type28_Update_80140880(Zako *z) {
    s32 anim;
    s32 state;

    if (!((z->flags.w >> 3) & 1)) {
        ((void (*)(void))ZakoAI_Type28_InitStats_8014074C)();
        z->shadowSize = 0x64;
        z->size = 0;
        z->countdown = 0;
        z->flags.w = z->flags.w & ~1;
        ZakoAI_Type28_InitShots_801400EC(z);
        z->flags.w = z->flags.w | ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    state = z->state;
    switch (state) {
    case 1:
        z->size = 0;
        Shadow_Draw_8001F624(&z->posX, Zako_GetGroundY_80056C78(z, 0, 0, 0), z->shadowSize, z->groundTilt);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, 0x5DC) == 0) {
                ZakoAI_Type28_StartEmerge_80140658(z);
                z->size = 0xE;
                Zako_EnableCollision_80051DEC(z);
            }
        }
        break;
    case 3:
        Zako_TurnToPlayer_8005698C(z);
        anim = z->anim;
        if (z->animFrame >= z->animTable[anim].end) {
            if (anim == 1) {
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            } else {
                z->state = ZAKO_T28_STATE_FIRE;
                z->anim = state;
                z->animFrame = z->animTable[state].start;
                z->unk8F = 0;
            }
        }
        break;
    case 4:
        if (ZakoAI_Type28_CheckShotHit_80140824(z) == 0) {
            if (z->animFrame == z->animTable[z->anim].start + 0x14) {
                ZakoAI_Type28_Fire_801406E8(z);
            }

            if (z->unk8F >= 3) {
                z->state = ZAKO_T28_STATE_SINK;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                ZakoAI_Type28_BurrowEffect_8014059C(z);
            }
        }
        break;
    case 6:
        Zako_DisableCollision_80051E54(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T28_STATE_HIDDEN;
            z->anim = 1;
            z->animFrame = z->animTable[1].start;
            ZakoAI_Type28_BurrowEffect_8014059C(z);
            Obj_Countdown_800558AC(z, 0x3C);
        }
        break;
    }

    ZakoAI_Type28_CheckSpikeHit_801405C8(z);
}

// ---- Dinosaur Valley ------------------------------------------------------

// A camera script selects it with op 23 (CameraActor.motionHook = 11, D_800AF220_camMotionHooks[11]). It eases the eye and look-at onto the line from aim point 2 through Spike. When the eye comes within 1400 of the aim point, it also sets the actor's eye and at X/Z to (aim + dir * 1400) >> 12 and (aim + dir * 350) >> 12; the >> 12 applies to the aim point too, so these land on that line only when the aim point is near (0, 0) (it was (0, 0) in the running game).
void DinosaurValley_CameraFaceZone_80140B0C(CameraActor *cam) {
    SVECTOR pos;
    SVECTOR dir;
    SVECTOR delta;
    SVECTOR diff;
    #ifdef APE_NATIVE
    SVECTOR *sc = (SVECTOR *)(uintptr_t)psx_scratchpad;
    #else
    SVECTOR *sc = (SVECTOR *)0x1F800000;
    #endif
    s32 dist;
    s32 scale;
    s32 len;

    sc[2].vx = D_800EC2A0_player.posX;
    sc[2].vy = D_800EC2A0_player.posY;
    sc[2].vz = D_800EC2A0_player.posZ;
    Camera_GetAimPoint_8004B914(cam, 2, &pos);
    dir.vy = 0;
    dir.vx = pos.vx - sc[2].vx;
    dir.vz = pos.vz - sc[2].vz;
    VectorNormalSS(&dir, &dir);
    memset(&diff, 0, 8);
    diff.vx = sc[2].vx - pos.vx;
    diff.vz = sc[2].vz - pos.vz;
    delta = diff;
    scale = 2000;
    dist = SquareRoot0(delta.vx * delta.vx + delta.vz * delta.vz);
    if (dist >= 1001) {
        scale = dist * 2;
    }

    if (scale >= 0xD49) {
        scale = 0xD48;
    }

    sc[1].vx = pos.vx - ((dir.vx * scale / 4) >> 12);
    sc[1].vy = sc[2].vy - 0x82;
    sc[1].vz = pos.vz - ((dir.vz * scale / 4) >> 12);
    sc[0].vx = pos.vx - ((dir.vx * scale) >> 12);
    sc[0].vy = sc[2].vy - 0x35C;
    sc[0].vz = pos.vz - ((dir.vz * scale) >> 12);
    Camera_EaseAt_80047578(cam, 8, 8, 8);
    Camera_EaseEye_80047484(cam, 8, 0x10, 8);
    memset(&diff, 0, 8);
    diff.vx = cam->eye.vx - pos.vx;
    diff.vz = cam->eye.vz - pos.vz;
    delta = diff;
    len = VectorNormalSS(&delta, &delta);
    if (len < 1960000) {
        cam->at.vx = (pos.vx + delta.vx * 350) >> 12;
        cam->at.vz = (pos.vz + delta.vz * 350) >> 12;
        cam->eye.vx = (pos.vx + delta.vx * 1400) >> 12;
        cam->eye.vz = (pos.vz + delta.vz * 1400) >> 12;
    }
}

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_CounterSEUpdate_80140E40(Mechanism *entry) {
    RoomObj *e;
    s16 id;

    e = &D_800EC410_game.roomObjs[entry->roomObj];
    id = e->unk32;
    if ((id == 1) || (id == 0x3D) || (id == 0xA1) || (id == 0xDD)) {
        Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)e);
    }

    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x3 (D_800AF948_mechanismTables).
MechanismHandler D_801410D0[] = {
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, Mechanism_CounterSEUpdate_80140E40, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Rooms 0x4, 0x63 (D_800AF948_mechanismTables).
MechanismHandler D_801410F4[] = {
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};
