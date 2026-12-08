// dark_ruins.c: Dark Ruins' room code: its enemies and mechanisms, 0x8013D000-0x80141150,
// ZakoAI_Type67to69_InitSize_8013D000 .. Mechanism_StepSE_801410F4 in address order (69 functions). One of the
// developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs to
// the end of the overlay's code, where the data begins. Every object starts 16-aligned here,
// so only 13 of its function starts could begin an object unseen (16-aligned, no padding before them); none of them
// shows anything either way, so it is one file as far as the layout shows. The file name is ours: no string in the
// overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 with gas.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Obj_ApplyVelocity_80055510
#define DECLARES_Sound_SetSEPosVolume_80087C0C
#define DECLARES_RotMatrixZYX
#define DECLARES_Vec_Length_80046638
#include "ctx.h"
#include "zako.h"
#include "zakoshots.h"
#include "game.h"
#include "player.h"
#include "roomobj.h"
#include "roommodel.h"
#include "monkey.h"
#include "sound.h"
#include "camera.h"
#include "pad.h"
#include "collision.h"
#include "effect.h"
#include "libgte.h"
#include "libc.h"
#include "matrix.h"

// Declared as returning int and unprototyped (no argument conversions) (the definition returns void and takes Zako
// *): the shipped code in this file needs it.
int Obj_ApplyVelocity_80055510();

// Declared as taking handle and range as s32 (the definition takes them as short): the shipped code in this file
// needs it.
int Sound_SetSEPosVolume_80087C0C(int unused, s32 handle, s32 range, void *position);

// Declared as returning void and taking m as s32 (Sony's declaration in libgte.h: MATRIX *RotMatrixZYX(SVECTOR *r,
// MATRIX *m)): the shipped code in this file needs it.
extern void RotMatrixZYX(SVECTOR *, s32);

// Declared as taking 4 arguments (the definition: s32 Vec_Length_80046638(s32 x, s32 y, s32 z)): the shipped code in
// this file needs it.
extern s32 Vec_Length_80046638(s32, s32, s32, s32);

#define RAND0() (t = D_800AE9D0_rand1 * 5 + 1, D_800AE9D0_rand1 = t, t >> 8)

typedef struct Unk90 {
    s16 point0X;                        // path point 0 x
    s16 point0Y;                        // path point 0 y
    s16 point0Z;                        // path point 0 z
    s16 unk6; // 0x06
    u16 point1X;                        // path point 1 x
    u16 unkA; // 0x0A
    u16 point1Z;                        // path point 1 z
} Unk90;

typedef struct Particle {
    s16 x;
    s16 y;
    s16 z;                              // 0x04 ZakoType1AShot.z
    u8  unk6;
    u8  active;
    s32 vel;
    u8  pad[6];
    s8  index;
} Particle;

typedef struct {
    s32 hitState;                       // +0x00 of D_801413F0_type20Stack: ZAKO_T20_STACK_* (zako.h)
    s32 hitCooldown;                    // +0x04 of D_801413F0_type20Stack: frames during which segment hits are ignored
    s32 dropVel;                        // +0x08 of D_801413F0_type20Stack: fall speed of the segments above a knocked-out one (+4 per frame; reversed to -dropVel/4 each time dropOffset reaches 0x118)
    s32 dropOffset;                     // +0x0C of D_801413F0_type20Stack: y offset of the segments above the knocked-out one, up to 0x118 (one segment)
    s32 hitSegment;                     // +0x10 of D_801413F0_type20Stack: segment number (Zako.unk8F) of the segment hit last
    s32 newHit;                         // +0x14 of D_801413F0_type20Stack: 1 when a segment hit has not been handled yet
    s32 spinAngle;                      // +0x18 of D_801413F0_type20Stack: stack spin angle, 0-4095 (alias D_80141408_type20StackSpin)
    s32 unk1C;
    s32 spinAdd;                        // +0x20 of D_801413F0_type20Stack: degrees per frame added to the base spin of 3; +2 after each knockout
} Type20Stack;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 D_80141248_type1FDeathChunks[] = { 20, 12, 31, 94, 248, 58, 14, 0, 224, 0, 64, 64 };
extern ZakoType1AShot D_80141418_type1AShots[];
ChunkParams D_80141254_type1ADeathChunks[1] = { { 20, 12, 31, 94, 0x3AF8, 14, 1077936352 } };
Type20Stack D_801413F0_type20Stack;
extern s32 D_80141408_type20StackSpin;
s32 D_801413E8_fanSe = -1;
s16 D_801411F0[] = {
    30, 30840, 16191, 48, 2, 43, 37, 52, 52, 52, 39, 2, 35, 60, 80, 19, 32, 16, 8, 20, 24, 150, 2, 5, 2, 2, 2, 3,
    36, 3891, 3891, 12, 3, 24, 4177, 4300, 4177, 3, 4, 0,
};
s16 D_801411A0[] = {
    30, 30840, 16191, 48, 2, 43, 37, 52, 52, 52, 39, 2, 35, 60, 80, 19, 64, 32, 8, 20, 40, 280, 2, 5, 2, 2, 2, 3,
    36, 3891, 3891, 12, 3, 24, 4300, 4300, 4300, 3, 4, 0,
};
s16 *D_80141240_fanPuffEffect[2] = { D_801411A0, D_801411F0 };

static inline void set_y(RoomObj *o, s16 y) {
    o->y = y;

    if (o->model >= 0) {
        D_800B4E24_roomModels[o->model].posY = y;
    }
}

void ZakoAI_Type20_UpdateShots_8013DDD8(void);
s32 Mechanism_MoverPathStep_80140368(RoomObj *obj);
s32 Mechanism_MonkeyOnBox_80141034(s16 *box);

// ---- Zako types 0x67-0x69 -------------------------------------------------

void ZakoAI_Type67to69_InitSize_8013D000(Zako *z) {
    s32 type;

    Zako_SetTypeModel_80052058(z, 0x69);
    Zako_SetAnimSet_80052154(z, 0x69);
    type = z->type;
    z->turnSpeed = 0x5B;
    z->hitAnim = 2;
    z->attack = 1;

    switch (type) {
    case 0x67:
        z->size = 0x10;
        z->radius = 0x6E;
        z->shadowSize = 0x50;
        z->collFlags = -0x7DFD;
        z->life = 0x1E;
        z->state = ZAKO_T67to69_STATE_CHASE;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        break;
    case 0x68:
        z->size = 0xC;
        z->radius = 0x37;
        z->shadowSize = 0x28;
        z->collFlags = -0x7DFE;
        z->life = 0x14;
        z->state = ZAKO_T67to69_STATE_SPLIT_HOP;
        z->anim = 2;
        z->animFrame = z->animTable[2].start;
        break;
    case 0x69:
        z->size = 7;
        z->radius = 0x1B;
        z->shadowSize = 0x14;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        z->life = 2;
        z->drops = 0;
        z->state = ZAKO_T67to69_STATE_SPLIT_HOP;
        z->anim = 2;
        z->animFrame = z->animTable[2].start;
        break;
    }
}

Zako *ZakoAI_Type67to69_FindTwin_8013D130(Zako *self, s32 type, s32 active) {
    s32 i;
    Zako *z;

    for (i = 0; i < D_800E78A0_zakoCount; i++) {
        z = &D_800E6A20_zako[i];

        if (self->slot == i) continue;

        if (z->type != type) continue;

        if (((z->flags.w >> 4) & 1) != active) continue;

        if (z->homeX != self->homeX) continue;

        if (*(s32 *)&z->homeY != *(s32 *)&self->homeY) continue;
        return z;
    }

    return 0;
}

// A type-0x68 slot whose type-0x67 twin at the same home is still active is a reserve slot, so ZakoAI_Type67to69_Update kills it at init.
// Called through a cast where the bytes need it: calls that pass no arguments.
s32 ZakoAI_Type67to69_ParentAlive_8013D1CC(Zako *z) {
    if (z->type == 0x68) {
        return PTOI(s32, ZakoAI_Type67to69_FindTwin_8013D130(z, 0x67, 1));
    }

    return 0;
}

void ZakoAI_Type67to69_Launch_8013D200(Zako *z, s16 velX, s16 velZ) {
    z->velY = -0x2D;
    z->velX = velX;
    z->velZ = velZ;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_KB_WALL) | ZAKO_FLAG_BOUNCED;
}

void ZakoAI_Type67to69_SplitInto_8013D228(Zako *z, s32 type) {
    s32 velX;
    s32 velZ;
    Zako *twin;

    velX = (z->dir.vz * -15) >> 12;
    velZ = (z->dir.vx * 15) >> 12;
    twin = ZakoAI_Type67to69_FindTwin_8013D130(z, type, 0);
    if (twin != 0) {
        Zako_Respawn_80056B04(twin, (Vec3i *)&z->posX, z->slot);
        ZakoAI_Type67to69_Launch_8013D200(twin, velX, velZ);
    }

    z->type = type;
    ZakoAI_Type67to69_Launch_8013D200(z, -velX, -velZ);
    ZakoAI_Type67to69_InitSize_8013D000(z);
}

void ZakoAI_Type67to69_Split_8013D2DC(Zako *z) {
    s32 nextType;
    u8 type;

    type = z->type;
    if (type == 0x67) {
        nextType = 0x68;
        ZakoAI_Type67to69_SplitInto_8013D228(z, nextType);
    } else if (type == 0x68) {
        nextType = 0x69;
        ZakoAI_Type67to69_SplitInto_8013D228(z, nextType);
    }

    Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
}

void ZakoAI_Type67to69_Die_8013D33C(Zako *z) {
    Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
    Zako_Kill_80051EB8(z, 1);
}

void ZakoAI_Type67to69_UpdateHeight_8013D378(Zako *z) {
    s32 base;

    if (z->type == 0x67) {
        base = 0x118;
    } else if (z->type == 0x68) {
        base = 0x8C;
    } else {
        base = 0x46;
    }

    if ((z->flags.w >> 2) & 1) {
        z->height = base;
        return;
    }

    z->height = (z->posY - z->rootTrans[1]) * 2 + base;
}

void ZakoAI_Type67to69_HopEffects_8013D3D8(Zako *z) {
    s32 frame;

    if (z->state != ZAKO_T67to69_STATE_SPLIT_HOP) {
        frame = z->animFrame - z->animTable[z->anim].start;
        if (frame == 6) {
            if (Player_WithinXZ_80057114(z->posX, z->posZ, 0x800) != 0) {
                Obj_PlaySE_80055424(z, 0x68);
                return;
            }
        }

        if (frame == 0x15) {
            Zako_SpawnEffect_80057524(z, EFFECT_PUFF, 0, 0, 0);
        }
    }
}

// ZAKO types 0x67/0x68/0x69 (level 5): a splitting enemy; when its knockback ends (flags bit 20) a 0x67 becomes a 0x68 and respawns a reserve 0x68 twin, a 0x68 likewise two 0x69 (ZakoAI_Type67to69_Split_8013D2DC); touching Spike (hit result 6) kills a 0x69 and sends a 0x67/0x68 running from him for 60 frames.
void ZakoAI_Type67to69_Update_8013D484(Zako *entity) {
    if (((entity->flags.w >> 3) & 1) == 0) {
        if (((s32 (*)(void))ZakoAI_Type67to69_ParentAlive_8013D1CC)() != 0) {
            Zako_Kill_80051EB8(entity, 0);
            return;
        }

        ZakoAI_Type67to69_InitSize_8013D000(entity);
        entity->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(entity, entity->radius);

    if (((entity->flags.w >> 20) & 1) != 0) {
        ZakoAI_Type67to69_Split_8013D2DC(entity);
        entity->flags.w &= ~ZAKO_FLAG_KB_DONE;
    }

    ZakoAI_Type67to69_UpdateHeight_8013D378(entity);

    switch (entity->state) {
    case ZAKO_T67to69_STATE_CHASE:
        if (Zako_IsPlayerOutOfRange_8005656C(entity, entity->homeX, entity->posY, entity->homeZ, entity->searchRadius) == 0) {
            Zako_ChasePlayer_80055C20(entity, 0xE);
        } else {
            Zako_Wander_80055DE0((struct Actor *)entity, 0xE, 0);
        }

        Zako_WalkSnap_80055480(entity);

        if (Zako_PopHitResult_8005830C(entity, 0) == CONTACT_ATTACK_LANDED) {
            if (entity->type == 0x69) {
                ZakoAI_Type67to69_Die_8013D33C(entity);
            } else {
                entity->state = ZAKO_T67to69_STATE_RUN_AWAY;
                Obj_Countdown_800558AC(entity, 0x3C);
            }
        } else {
            entity->hit[0] = Zako_AddHitSphereNear_80058240(entity, entity->radius + 0x32, entity->posX,
                                          entity->posY - (entity->height >> 1), entity->posZ,
                                          entity->attack, entity->collFlags);
        }
        break;
    case ZAKO_T67to69_STATE_RUN_AWAY:
        Zako_RunFromPlayer_80056148(entity, 0xE);
        Zako_WalkSnap_80055480(entity);

        if (Obj_Countdown_800558AC(entity, -1) == 0) {
            entity->state = ZAKO_T67to69_STATE_CHASE;
        }
        break;
    case ZAKO_T67to69_STATE_SPLIT_HOP:
        if (Zako_UpdateLeap_800572EC(entity) != 0) {
            entity->velZ = 0;
            entity->velY = 0;
            entity->velX = 0;
            entity->state = ZAKO_T67to69_STATE_CHASE;
            entity->anim = 0;
            entity->animFrame = entity->animTable[0].start;
        }
        break;
    }

    ZakoAI_Type67to69_HopEffects_8013D3D8(entity);
}

// ---- Zako type 0x1F -------------------------------------------------------

void ZakoAI_Type1F_StartReturn_8013D6CC(Zako *self) {
    self->state = ZAKO_T1F_STATE_RETURN;
    self->anim = 1;
    self->animFrame = self->animTable[1].start;
}

void ZakoAI_Type1F_RandomSE_8013D6EC(s32 self) {
    u16 rnd;

    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;

    if (((rnd >> 8) & 7) == 0) {
        Obj_PlaySE_80055424((void *)self, 0xB1);
    }
}

void ZakoAI_Type1F_Move_8013D738(s32 self) {
    Obj_ApplyVelocity_80055510();
    ZakoAI_Type1F_RandomSE_8013D6EC(self);
}

void ZakoAI_Type1F_ReturnToStart_8013D764(Zako *self) {
    Unk90 *pt;
    u16 frame;
    AnimRange *anim;

    pt = (Unk90 *)self->path;
    if (Zako_MoveToPoint_80055738(self, pt->point0X, pt->point0Y, pt->point0Z, 0xC) != 0) {
        pt = (Unk90 *)self->path;
        Obj_TurnToward_8005687C(self, (pt->point1X - self->posX), (pt->point1Z - self->posZ), 0, self->turnSpeed);
        self->state = ZAKO_T1F_STATE_PAUSE;
    }

    ZakoAI_Type1F_Move_8013D738(PTOI(s32, self));
    frame = self->animFrame + 1;
    anim = (AnimRange *)(self->anim * 4 + PTOI(u32, self->animTable));
    self->animFrame = frame;

    if (anim->end < frame) {
        self->animFrame = anim->start;
    }
}

void ZakoAI_Type1F_HitSE_8013D834(Zako *self) {
    if ((self->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        Obj_PlaySE_80055424(self, 0x15);
    }
}

void ZakoAI_Type1F_Die_8013D868(Zako *self) {
    SVECTOR pos;

    Obj_PlaySE_80055424(self, 0x4D);
    pos.vx = self->posX;
    pos.vy = self->posY;
    pos.vz = self->posZ;
    Effect_SpawnChunks_80070310(&pos, (ChunkParams *)D_80141248_type1FDeathChunks);
    Zako_DropItems_8005218C(self);
    Zako_Kill_80051EB8(self, 1);
}

// ZAKO type 0x1F (D_800AF430_zakoHandlers[0x1F]): runs along its path with a hit sphere when Spike comes within searchRadius of home; at the path end, or after its hit sphere touches a body (hit result 6: anim 2, SE 0xB1), it walks back to its start and waits 60 frames.
void ZakoAI_Type1F_Update_8013D8CC(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 0x50;
        obj->turnSpeed = 0x5B;
        obj->collFlags = -0x4000;
        obj->radius = 0x50;
        obj->hitAnim = 3;
        obj->kbIndex = 2;
        obj->size = 0xF;
        obj->life = 3;
        obj->weight = 0xA;
        obj->drops = 0;
        obj->anim = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
        obj->animFrame = obj->animTable[0].start;

        if (obj->pathLen != 0) {
            Zako_WarpToPathPoint_80058658(PTOI(int, obj), 0);
            Zako_FacePathPoint_8005868C(obj, 1);
        }

        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    if (obj->kbMode != ZAKO_KB_NONE) {
        return;
    }

    if ((obj->flags.w >> 20) & 1) {
        obj->flags.w &= ~ZAKO_FLAG_KB_DONE;

        if (obj->life == 0) {
            ZakoAI_Type1F_Die_8013D868(obj);
            return;
        }
    }

    ZakoAI_Type1F_HitSE_8013D834(obj);

    switch (obj->state) {
    case ZAKO_T1F_STATE_WAIT:
        if (Zako_IsPlayerOutOfRange_8005656C(obj, obj->homeX, obj->posY, obj->homeZ, obj->searchRadius) == 0) {
            obj->state = ZAKO_T1F_STATE_RUN;
            obj->anim = 1;
            obj->animFrame = obj->animTable[obj->anim].start;
            obj->pathIdx = 1;
            obj->flags.w |= ZAKO_FLAG_HITTABLE;
        }
        break;
    case ZAKO_T1F_STATE_RUN:
        if (Zako_FollowPath_800585F0(obj, 0x32, 0, 1) != 0) {
            ZakoAI_Type1F_StartReturn_8013D6CC(obj);
        } else {
            ZakoAI_Type1F_Move_8013D738(PTOI(s32, obj));
        }

        if (Zako_PopHitResult_8005830C(obj, 0) == CONTACT_ATTACK_LANDED) {
            obj->state = ZAKO_T1F_STATE_HIT_SPIKE;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
            Obj_PlaySE_80055424(obj, 0xB1);
        } else {
            obj->hit[0] = Zako_AddHitSphereNear_80058240(obj, 0x82, obj->posX, obj->posY - 0x64, obj->posZ, 1, 0x202);
        }
        break;
    case ZAKO_T1F_STATE_HIT_SPIKE:
        ZakoAI_Type1F_RandomSE_8013D6EC(PTOI(s32, obj));

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            ZakoAI_Type1F_StartReturn_8013D6CC(obj);
        }
        break;
    case ZAKO_T1F_STATE_RETURN:
        ZakoAI_Type1F_ReturnToStart_8013D764(obj);
        break;
    case ZAKO_T1F_STATE_PAUSE:
        if (obj->turnLeft == 0 && obj->anim != 0) {
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
            Obj_Countdown_800558AC(obj, 0x3C);
            obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        }

        if (Obj_Countdown_800558AC(obj, -1) == 0 && obj->anim == 0) {
            obj->state = ZAKO_T1F_STATE_WAIT;
        }
        break;
    }
}

// ---- Zako type 0x20 -------------------------------------------------------

void ZakoAI_Type20_ClearShots_8013DBF8(void) {
    s32 i;

    for (i = 31; i >= 0; i--) {
        D_80141418_type1AShots[i].life = 0;
    }

    Zako_AddFrameHook_800575A8(ZakoAI_Type20_UpdateShots_8013DDD8);
}

// ---- Zako type 0x1A -------------------------------------------------------

s32 ZakoAI_Type1A_FindFreeShot_8013DC3C(void) {
    s32 i;

    for (i = 31; i >= 0; i--) {
        if (D_80141418_type1AShots[i].life == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type1A_SpawnShot_8013DC78(SVECTOR *from, SVECTOR *vel, s8 owner) {
    s32 idx;
    ZakoType1AShot *shot;

    idx = ZakoAI_Type1A_FindFreeShot_8013DC3C();
    if (idx != -1) {
        shot = &D_80141418_type1AShots[idx];
        shot->x = from->vx;
        shot->y = from->vy;
        shot->z = from->vz;
        shot->vx = vel->vx;
        shot->vy = vel->vy;
        shot->vz = vel->vz;
        shot->life = 6;
        shot->owner = owner;
    }
}

// ---- Zako type 0x20 -------------------------------------------------------

void ZakoAI_Type20_ShotHitTest_8013DD24(Particle *p) {
    Zako *t;
    s16 temp;
    s32 d;

    t = &D_800E6A20_zako[p->index];

    if (Player_WithinXZ_80057114(p->x, p->z, 0xC8) != 0) {
        temp = p->y;
        d = (temp - D_800EC2C8_playerPosY) + 0x7D;
        if (d < 0) {
            d = -d;
        }

        if (d < 0xC9) {
            Zako_AddHitSphere_8005815C(t, 0x64, p->x, temp, p->z, 0x201, 0x202);
        }
    }
}

void ZakoAI_Type20_UpdateShots_8013DDD8(void) {
    s32 i;

    for (i = 31; i >= 0; i--) {
        ZakoType1AShot *p = &D_80141418_type1AShots[i];
        if (p->life != 0) {
            p->life = p->life - 1;
            p->x = p->x + p->vx;
            p->y = p->y + p->vy;
            p->z = p->z + p->vz;
            Effect_SpawnPuff_8006D5A8((struct PuffBytes *)p);
            ZakoAI_Type20_ShotHitTest_8013DD24((Particle *)p);
        }
    }
}

// ---- Zako type 0x1A -------------------------------------------------------

// SVECTOR (now SVECTOR): vx = SVECTOR.vx; vy = SVECTOR.vy; vz = SVECTOR.vz
void ZakoAI_Type1A_Die_8013DE6C(Zako *self) {
    SVECTOR pos;
    SVECTOR posTmp;

    memset(&posTmp, 0, 8);
    posTmp.vx = self->posX;
    posTmp.vy = self->posY;
    posTmp.vz = self->posZ;
    pos = posTmp;
    Effect_SpawnChunks_80070310(&pos, D_80141254_type1ADeathChunks);
    Obj_PlaySE_80055424(self, 0x4D);
    Zako_DropItems_8005218C(self);
    Zako_Kill_80051EB8(self, 1);
}

// ---- Zako type 0x20 -------------------------------------------------------

void ZakoAI_Type20_SignalCleared_8013DF08(void) {
    Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_ADVANCE, 3, 0);
    Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_EVENT_CAM, 0x11, 0);
}

// ---- Zako type 0x1A -------------------------------------------------------

void ZakoAI_Type1A_Fire_8013DF40(Zako *e) {
    Vec3s pos;
    Vec3s vel;

    vel.x = e->dir.vx / 48;
    vel.y = 0;
    vel.z = e->dir.vz / 48;
    pos.x = e->posX + ((e->dir.vx * 85) >> 11);
    pos.y = e->posY - 90;
    pos.z = e->posZ + ((e->dir.vz * 85) >> 11);
    ZakoAI_Type1A_SpawnShot_8013DC78((SVECTOR *)&pos, (SVECTOR *)&vel, e->slot);
}

void ZakoAI_Type1A_CheckHit_8013E020(Zako *self) {
    CollisionShape *t;

    if (self->state == ZAKO_T1A_STATE_WAIT || self->state == ZAKO_T1A_STATE_STARTING) {
        return;
    }

    if (D_801413F0_type20Stack.hitCooldown != 0) {
        return;
    }

    if (D_801413F0_type20Stack.hitState == ZAKO_T20_STACK_KNOCKOUT) {
        return;
    }

    if ((self->contact >> 28) != CONTACT_HIT_BY_ATTACK) {
        return;
    }

    t = Collision_GetShape_800721D0((u16)self->contact & CONTACT_NODE_MASK);
    if ((t->attack & 0xFF00) == 0xD00) {
        return;
    }

    Zako_TakeDamage_800525C0(self, t);

    if (self->life == 0) {
        Zako_ApplyKnockback_8005242C(self, t);
        D_801413F0_type20Stack.hitState = ZAKO_T20_STACK_KNOCKOUT;
        D_801413F0_type20Stack.dropVel = 0;
        D_801413F0_type20Stack.dropOffset = 0;
        D_800E7860_zakoGen.live--;
    } else {
        D_801413F0_type20Stack.hitState = ZAKO_T20_STACK_HIT;
    }

    D_801413F0_type20Stack.hitSegment = self->unk8F;
    D_801413F0_type20Stack.hitCooldown = 0x14;
    D_801413F0_type20Stack.newHit = 1;
    self->hitFlash = 0x14;
    Zako_SpawnHitEffect_800573C0(self, (s16)(*(u16 *)&t->x - self->posX), (s16)(*(u16 *)&t->y - self->posY), (s16)(*(u16 *)&t->z - self->posZ));
    Obj_PlaySE_80055424(self, 0x15);
    Obj_PlaySE_80055424(self, 0xB1);
}

void ZakoAI_Type1A_ApplyStackState_8013E1A0(Zako *self) {
    switch (D_801413F0_type20Stack.hitState) {
    case ZAKO_T20_STACK_NONE:
        self->state = ZAKO_T1A_STATE_SPIN;
        self->anim = 2;
        self->animFrame = self->animTable[2].start;
        break;
    case ZAKO_T20_STACK_HIT:
        self->state = ZAKO_T1A_STATE_STACK_HIT;
        self->anim = 3;
        self->animFrame = self->animTable[3].start;
        self->animFrame = self->animFrame + self->unk8F;
        break;
    case ZAKO_T20_STACK_KNOCKOUT:
        self->state = ZAKO_T1A_STATE_STACK_KNOCKOUT;
        self->anim = 3;
        self->animFrame = self->animTable[3].start;
        self->animFrame = self->animFrame + self->unk8F;
        break;
    }
}

void ZakoAI_Type1A_SetHeading_8013E22C(Zako *self, Zako *base) {
    s32 angle;

    if ((self->flags.w >> 0x13) & 1) {
        angle = base->heading + D_80141408_type20StackSpin;
    } else {
        angle = base->heading + 0x1000 - D_80141408_type20StackSpin;
    }

    // volatile: forces heading to be re-read from memory for the sin/cos calls; needed for the byte match
    *(volatile s16 *)&self->heading = angle % 0x1000;
    self->dir.vx = rcos(self->heading);
    self->dir.vz = rsin(self->heading);
}

// ZAKO type 0x1A (D_800AF430_zakoHandlers[0x1A] and [0x2B]: both main-EXE table slots hold 0x8013E2BC): one segment of the type-0x20 stack; spins with it and fires shots (D_80141418_type1AShots, 32 x 0x14).
void ZakoAI_Type1A_Update_8013E2BC(Zako *obj) {
    Zako *o = &D_800E6A20_zako[obj->parent];
    u32 f;

    if (!((obj->flags.w >> 3) & 1)) {
        obj->turnSpeed = 0x16;
        obj->size = 0x10;
        obj->life = 0x12;
        obj->radius = 0x8C;
        obj->height = 0x118;
        obj->shadowSize = 0;
        obj->drops = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
        obj->life = 0xC;
        f = obj->flags.w;
        f &= ~ZAKO_FLAG_ORBIT_REV;
        f |= (obj->unk8F & 1) << 19;
        obj->flags.w = f;
        ZakoAI_Type1A_SetHeading_8013E22C(obj, o);
        obj->state = ZAKO_T1A_STATE_WAIT;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    if (obj->kbMode != ZAKO_KB_NONE) {
        return;
    }

    if ((obj->flags.w >> 20) & 1) {
        ZakoAI_Type1A_Die_8013DE6C(obj);
        return;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);
    ZakoAI_Type1A_CheckHit_8013E020(obj);

    switch (obj->state) {
    case ZAKO_T1A_STATE_WAIT:
        if (o->state == ZAKO_T1A_STATE_STARTING) {
            obj->state = o->state;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
        }
        break;
    case ZAKO_T1A_STATE_STARTING:
        if (o->state == ZAKO_T1A_STATE_SPIN) {
            obj->state = o->state;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
        }
        break;
    case ZAKO_T1A_STATE_SPIN:
        ZakoAI_Type1A_SetHeading_8013E22C(obj, o);
        ZakoAI_Type1A_Fire_8013DF40(obj);

        if (D_801413F0_type20Stack.hitState != ZAKO_T20_STACK_NONE) {
            ZakoAI_Type1A_ApplyStackState_8013E1A0(obj);
        }
        break;
    case ZAKO_T1A_STATE_STACK_HIT:
        Zako_ClampAnimFrame_800570F4(obj, obj->animTable[obj->anim].end);
        ZakoAI_Type1A_SetHeading_8013E22C(obj, o);
        ZakoAI_Type1A_Fire_8013DF40(obj);

        if (D_801413F0_type20Stack.hitState != ZAKO_T20_STACK_HIT) {
            ZakoAI_Type1A_ApplyStackState_8013E1A0(obj);
        }
        break;
    case ZAKO_T1A_STATE_STACK_KNOCKOUT:
        ZakoAI_Type1A_Fire_8013DF40(obj);

        if (D_801413F0_type20Stack.hitSegment < obj->unk8F) {
            obj->posY = obj->homeY + D_801413F0_type20Stack.dropOffset;
        }

        if (D_801413F0_type20Stack.hitState == ZAKO_T20_STACK_NONE) {
            obj->state = ZAKO_T1A_STATE_SPIN;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
        }
        break;
    }
}

// ---- Zako type 0x20 -------------------------------------------------------

void ZakoAI_Type20_StartLoopSE_8013E57C(Zako *z) {
    if (z->loopSE == -1) {
        z->loopSE = Sound_AddLoopEntry_8008850C(0x70B0, 0x1000, &z->posX);
    }
}

void ZakoAI_Type20_StopLoopSE_8013E5BC(Zako *z) {
    s8 slot;

    slot = z->loopSE;
    if (slot != -1) {
        Sound_FreeLoopSlot_800881F8(slot);
    }

    z->loopSE = -1;
}

void ZakoAI_Type20_ResetSegmentHomes_8013E600(void) {
    s32 i;

    for (i = D_800E78A0_zakoCount - 1; i >= 0; i--) {
        if (D_800E6A20_zako[i].type == 0x1A && ((D_800E6A20_zako[i].flags.w >> 4) & 1)) {
            D_800E6A20_zako[i].homeY = D_800E6A20_zako[i].posY;
        }
    }
}

void ZakoAI_Type20_HandleHit_8013E680(Zako *self) {
    if (D_801413F0_type20Stack.newHit != 0) {
        D_801413F0_type20Stack.newHit = 0;

        switch (D_801413F0_type20Stack.hitState) {
        case ZAKO_T20_STACK_HIT:
            self->state = ZAKO_T20_STATE_STACK_HIT;
            Obj_Countdown_800558AC(self, 0x14);
            Obj_PlaySE_80055424(self, 0xB1);
            ZakoAI_Type20_StopLoopSE_8013E5BC(self);
            break;
        case ZAKO_T20_STACK_KNOCKOUT:
            self->state = ZAKO_T20_STATE_STACK_KNOCKOUT;

            if (D_800E7861_zakoGenLive == 0) {
                Obj_Countdown_800558AC(self, 0x50);
                Zako_DisableCollision_80051E54(self);
            } else {
                Obj_Countdown_800558AC(self, 5);
                self->unk8F = 0;
                ZakoAI_Type20_ResetSegmentHomes_8013E600();
            }

            ZakoAI_Type20_StopLoopSE_8013E5BC(self);
            break;
        }
    }
}

void ZakoAI_Type20_SpawnSegments_8013E74C(Zako *self) {
    s32 pos[3];
    s32 i;

    pos[0] = self->posX;
    pos[1] = self->posY - 0xAA;
    pos[2] = self->posZ;
    Zako_SpawnType_80056BE4(0x1A, PTOI(s32, pos), self->slot)->unk8F = 0;

    for (i = 0; i < D_800E7860_zakoGen.live - 1; i++) {
        pos[1] -= 0x118;
        Zako_SpawnType_80056BE4(0x1A, PTOI(s32, pos), self->slot)->unk8F = i + 1;
    }
}

// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type20_Spin_8013E810(void) {
    s32 temp;

    temp = D_801413F0_type20Stack.spinAngle + (((D_801413F0_type20Stack.spinAdd + 3) << 12) / 360);
    D_801413F0_type20Stack.spinAngle = temp % 4096;
}

// ZAKO type 0x20 (D_800AF430_zakoHandlers[0x20]): controller of a spinning stack of type-0x1A segments sharing D_801413F0_type20Stack; knocking out a segment drops the ones above and speeds the stack up; clearing it signals the room's mechanisms.
void ZakoAI_Type20_Update_8013E86C(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 0x32;
        obj->turnSpeed = 0x5B;
        obj->size = 0x10;
        obj->radius = 0xC8;
        obj->height = 0x12C;
        obj->loopSE = -1;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        ZakoAI_Type20_SpawnSegments_8013E74C(obj);
        D_801413F0_type20Stack.hitState = ZAKO_T20_STACK_NONE;
        D_801413F0_type20Stack.newHit = 0;
        D_801413F0_type20Stack.hitCooldown = 0;
        D_801413F0_type20Stack.unk1C = 0;
        D_801413F0_type20Stack.spinAngle = 0;
        D_801413F0_type20Stack.spinAdd = 0;
        ZakoAI_Type20_ClearShots_8013DBF8();

        if (obj->pathLen != 0) {
            Zako_FacePathPoint_8005868C(obj, 1);
        }

        obj->state = ZAKO_T20_STATE_WAIT;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    if (D_801413F0_type20Stack.hitCooldown != 0) {
        D_801413F0_type20Stack.hitCooldown--;
    }

    ZakoAI_Type20_HandleHit_8013E680(obj);

    switch (obj->state) {
    case ZAKO_T20_STATE_WAIT:
        if (Zako_IsPlayerOutOfRange_8005656C(obj, obj->posX, obj->posY, obj->posZ, 0x300) == 0) {
            obj->state = ZAKO_T20_STATE_STARTING;
            Obj_Countdown_800558AC(obj, 0x1E);
        }
        break;
    case ZAKO_T20_STATE_STARTING:
        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            obj->state = ZAKO_T20_STATE_SPIN;
            ZakoAI_Type20_StartLoopSE_8013E57C(obj);
        }
        break;
    case ZAKO_T20_STATE_SPIN:
        ((void (*)(Zako *))ZakoAI_Type20_Spin_8013E810)(obj);
        break;
    case ZAKO_T20_STATE_STACK_HIT:
        ((void (*)(Zako *))ZakoAI_Type20_Spin_8013E810)(obj);

        if (D_800EC410_game.frame % 5 == 0) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            if ((D_800AE9D0_rand1 >> 8) & 1) {
                Obj_PlaySE_80055424(obj, 0xB1);
            }
        }

        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            D_801413F0_type20Stack.hitState = ZAKO_T20_STACK_NONE;
            obj->state = ZAKO_T20_STATE_SPIN;
            ZakoAI_Type20_StartLoopSE_8013E57C(obj);
        }
        break;
    case ZAKO_T20_STATE_STACK_KNOCKOUT:
        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            if (D_800E7860_zakoGen.live != 0) {
                D_801413F0_type20Stack.dropVel += 4;
                D_801413F0_type20Stack.dropOffset += D_801413F0_type20Stack.dropVel;
                if (D_801413F0_type20Stack.dropOffset >= 0x118) {
                    obj->unk8F++;
                    D_801413F0_type20Stack.dropOffset = 0x118;

                    if (D_800E7860_zakoGen.live != 0) {
                        Obj_PlaySE_80055424(obj, 0xB1);
                    }

                    if (obj->unk8F >= 4) {
                        D_801413F0_type20Stack.hitState = ZAKO_T20_STACK_NONE;
                        obj->state = ZAKO_T20_STATE_SPIN;
                        D_801413F0_type20Stack.hitCooldown = 2;
                        D_801413F0_type20Stack.spinAdd += 2;

                        if (D_800E7860_zakoGen.live != 0) {
                            ZakoAI_Type20_StartLoopSE_8013E57C(obj);
                        }
                    } else {
                        D_801413F0_type20Stack.dropVel = -(D_801413F0_type20Stack.dropVel / 4);
                    }
                }
            } else {
                ZakoAI_Type20_SignalCleared_8013DF08();
                D_801413F0_type20Stack.hitState = ZAKO_T20_STACK_NONE;
                obj->state = ZAKO_T20_STATE_SPIN;
            }
        }
        break;
    }
}

// ---- Zako type 0x14 -------------------------------------------------------

// also spawns a puff (Effect_SpawnPuff) at the point on every call
void ZakoAI_Type14_AddBodyHitSphere_8013EBBC(Zako *self, s16 x, s16 y, s16 z) {
    s16 pos[3];

    pos[0] = x;
    pos[1] = y;
    pos[2] = z;
    Effect_SpawnPuff_8006D5A8((struct PuffBytes *)pos);
    Zako_AddHitSphereNear_80058240(self, (self->radius + 0x32), pos[0], pos[1], pos[2], self->attack, self->collFlags);
}

s32 ZakoAI_Type14_ExplosionStep_8013EC28(Zako *self, s32 steps, s32 step) {
    Vec3s pos;

    if (step == 2) {
        Obj_PlaySE_80055424(self, 0x79);
    }

    pos.x = self->rootTrans[0];
    pos.y = self->rootTrans[1];
    pos.z = self->rootTrans[2];
    Zako_AddHitSphereNear_80058240(self, ((step * 0x118) / steps), pos.x, pos.y, pos.z, self->attack, self->collFlags);
    return step == steps;
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type14_Init_8013ED0C(Zako *obj) {
    obj->shadowSize = 0x32;
    obj->turnSpeed = 0x88;
    obj->radius = 0x3C;
    obj->size = 6;
    obj->attack = 0x201;
    obj->collFlags = -0x7DFD;
    obj->hitAnim = 1;
    obj->drops = 2;
    obj->state = ZAKO_T14_STATE_CIRCLE;
    obj->height = 0;
    obj->unkA8 = 0;
    obj->anim = 0;
    obj->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    obj->animFrame = obj->animTable[0].start;
}

void ZakoAI_Type14_StartExplode_8013ED7C(Zako *self) {
    Vec3u pos;
    u32 temp;

    self->state = ZAKO_T14_STATE_EXPLODE;
    self->anim = 3;
    self->animFrame = self->animTable[3].start;
    self->kbMode = ZAKO_KB_NONE;
    temp = self->flags.w & ~ZAKO_FLAG_KB_DONE;
    self->flags.w = temp & ~ZAKO_FLAG_HITTABLE;
    self->unk8F = 0;
    Obj_TurnToward_8005687C(self, (D_800EC2A0_player.posX - self->posX), (D_800EC2A0_player.posZ - self->posZ), 0, 0x1000);
    pos.x = self->posX;
    pos.y = self->posY;
    pos.z = self->posZ;
    Effect_SpawnGlow_8006EDD8((Bytes8 *)&pos, 0, 0x1B0, 0xC);
    pos.y -= 0x80;
    Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)D_800B1D08_ringTemplate1, 1, 0xC, 0);
}

// Circles home (Zako_OrbitPoint) and plays SE 0x2B when orbitAngle has moved more than 0x800 since the last update
// (its wrap), from the code; the Specter's Factory and Tranquil Temple ZakoAI_Type14_Circle plays no SE.
void ZakoAI_Type14_CircleSE_8013EE70(Zako *actor) {
    s16 hx;
    s16 range;
    s32 dist;
    s32 speed;

    hx = actor->homeX;
    dist = Vec_Length_80046638(D_800EC2A0_player.posX - hx, 0, D_800EC2A0_player.posZ - actor->homeZ, hx);
    range = actor->areaRadius;
    speed = (dist > range + 0x600) ? 8 : ((dist < range) ? 0x20 : (((0x600 - dist) / 64) + 8));
    Zako_OrbitPoint_80056258(actor, actor->homeX, actor->homeZ, actor->areaRadius, speed);

    if (abs(actor->orbitAngle - actor->rotX) > 0x800) {
        Obj_PlaySE_80055424(actor, 0x2B);
    }

    actor->rotX = actor->orbitAngle;
}

// ZAKO type 0x14 (level 5: D_800A8290_rooms gives level 5 for rooms 0x0B-0x0E; the explosion seen in game in Dark Ruins, with the knockback forced): circles home; once velY > 0 during knockback it runs StartExplode, then each time its
// animation reaches the last frame (it is put back one frame) runs one ExplosionStep, a hit sphere of radius
// step * 0x118 / 8; after step 8 it is killed and drops its items.
void ZakoAI_Type14_Update_8013EF54(Zako *self) {
    u16 endFrame;

    if (!((self->flags.w >> 3) & 1)) {
        ((void (*)(void))ZakoAI_Type14_Init_8013ED0C)();
        self->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(self, self->radius);

    if (!((self->flags.w >> 2) & 1)) {
        ZakoAI_Type14_AddBodyHitSphere_8013EBBC(self, self->rootTrans[0], self->rootTrans[1], self->rootTrans[2]);
    }

    if (self->kbMode != ZAKO_KB_NONE) {
        if (self->velY > 0) {
            ZakoAI_Type14_StartExplode_8013ED7C(self);
        }

        return;
    }

    switch (self->state) {
    case ZAKO_T14_STATE_CIRCLE:
        ZakoAI_Type14_CircleSE_8013EE70(self);
        return;
    case ZAKO_T14_STATE_EXPLODE:
        endFrame = self->animTable[self->anim].end;
        if (self->animFrame == endFrame) {
            self->unk8F++;
            self->animFrame = endFrame - 1;

            if (ZakoAI_Type14_ExplosionStep_8013EC28(self, 8, self->unk8F) != 0) {
                Zako_Kill_80051EB8(self, 1);
                Zako_DropItems_8005218C(self);
            }
        }

        return;
    }
}

// ---- Zako types 0x10, 0x4B ------------------------------------------------

void ZakoAI_Type10_4B_StartReturn_8013F0A0(Zako *self) {
    s32 angle;

    self->state = ZAKO_T10_4B_STATE_RETURN;
    self->anim = 0;
    self->animFrame = self->animTable[0].start;
    self->flags.w &= ~ZAKO_FLAG_ROT_MODE;
    angle = Math_AngleXZ_80046360(self->homeX - self->posX, self->homeZ - self->posZ) + 0x1000;
    self->orbitAngle = angle % 0x1000;
}

void ZakoAI_Type10_4B_StartAttack_8013F12C(Zako *self) {
    self->state = ZAKO_T10_4B_STATE_WINDUP;
    self->anim = 2;
    self->animFrame = self->animTable[2].start;
    Obj_PlaySE_80055424(self, SE_ZAKO_START_ATTACK);
    self->flags.w &= ~1;
}

// Zako_MoveAboveGround also applies the velocity to the position before the ground clamp
void ZakoAI_Type10_4B_KeepAboveGround_8013F17C(int self) {
    Zako_MoveAboveGround_80056400((Zako *)self, 0x14);
}

void ZakoAI_Type10_4B_Return_8013F19C(Zako *self) {
    s16 x;

    x = self->homeX + ((rcos(self->orbitAngle) * self->areaRadius) >> 12);
    // Called through a cast where the bytes need it: calls that pass s16 where it takes s32.
    if (((s32 (*)(Zako *, s16, s16, s16, s32))Zako_MoveToPoint_80055738)(self, x, self->posY,
                      (self->homeZ + ((rsin(self->orbitAngle) * self->areaRadius) >> 12)),
                      0x14) != 0) {
        self->state = ZAKO_T10_4B_STATE_ORBIT;
        Obj_Countdown_800558AC(self, 0x1E);
    }

    Zako_ReturnToHomeY_80055BBC(self, 8);
    ZakoAI_Type10_4B_KeepAboveGround_8013F17C(PTOI(int, self));
}

void ZakoAI_Type10_4B_Charge_8013F260(Zako *actor) {
    s16 *ptr;

    if (Zako_PopHitResult_8005830C(actor, 0) == CONTACT_ATTACK_LANDED) {
        Obj_PlaySE_80055424(actor, 0x5F);
        ZakoAI_Type10_4B_StartReturn_8013F0A0(actor);
        return;
    }

    if (actor->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(actor, 0x53, 0x37, 0);
    }

    if (Zako_MoveToPoint_80055738(actor, actor->unkBC, actor->unkBE, actor->unkC0, (actor->unkA8) >> 3) != 0) {
        ZakoAI_Type10_4B_StartReturn_8013F0A0(actor);
        return;
    }

    ptr = &actor->dir.vx;
    actor->dir.vx = actor->velX;
    ptr[1] = actor->velY;
    ptr[2] = actor->velZ;
    actor->flags.w = (actor->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_DIR;
    Obj_ApplyVelocity_80055510(actor);
    actor->hit[0] = Zako_AddHitSphereNear_80058240(actor, (actor->radius + 0x32), actor->posX, (actor->posY - 0x1E), actor->posZ, 1, COLLSHAPE_KNOCK_SLIDE | 3);
}

s32 ZakoAI_Type10_4B_CheckSpikeHit_8013F384(Zako *self) {
    if ((self->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        self->flags.w = self->flags.w & ~ZAKO_FLAG_ROT_MODE;
        self->prevAnim = self->anim;
        self->anim = self->hitAnim;
        self->animFrame = self->animTable[self->anim].start;
        Zako_TakeHit_80052600(self);
        Zako_PlayHitEffect_80052884(self);
        return 1;
    }

    return 0;
}

// ZAKO types 0x10/0x4B (main's ZakoAI_Type10_4B runs this for both at level 5): flier that orbits home, locks Spike's position and charges at a point 200 above his feet.
void ZakoAI_Type10_4B_Update_8013F408(Zako *actor) {
    u8 state;
    u8 count;
    u8 idx;

    if (!((actor->flags.w >> 3) & 1)) {
        actor->shadowSize = 0x32;
        actor->turnSpeed = 0x5B;
        actor->radius = 0x3C;
        actor->attack = 0x201;
        actor->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        actor->height = 0x64;
        actor->hitAnim = 1;
        actor->drops = 1;
        actor->homeY -= 0xC8;
        actor->posY = actor->homeY;
        actor->anim = 0;
        actor->flags.w &= ~ZAKO_FLAG_HITTABLE;
        actor->animFrame = actor->animTable[0].start;
        Zako_InitOrbit_80055F3C(actor, 8);
        actor->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(actor, actor->radius);

    if (ZakoAI_Type10_4B_CheckSpikeHit_8013F384(actor) == 0) {
        state = actor->state;
        switch (state) {
        case ZAKO_T10_4B_STATE_ORBIT:
            Zako_OrbitHome_80055E8C(actor, 8);
            Zako_ReturnToHomeY_80055BBC(actor, 8);
            ZakoAI_Type10_4B_KeepAboveGround_8013F17C(PTOI(int, actor));

            if (Obj_Countdown_800558AC(actor, -1) == 0) {
                if (Zako_SeesPlayer_800567D8(actor, 0x168, -0x1000, 0x400) != 0) {
                    ZakoAI_Type10_4B_StartAttack_8013F12C(actor);
                }
            }
            break;
        case ZAKO_T10_4B_STATE_WINDUP:
            Obj_TurnToward_8005687C(actor, (D_800EC2A0_player.posX - actor->posX), (D_800EC2A0_player.posZ - actor->posZ), 0, 0x1000);

            if (actor->animFrame >= (actor->animTable[actor->anim].end - 0xA)) {
                actor->state = ZAKO_T10_4B_STATE_CHARGE;
                actor->unkA8 = 0;
                actor->flags.w |= 0x10000;
                actor->unkBC = D_800EC2A0_player.posX;
                actor->unkC0 = D_800EC2A0_player.posZ;
                actor->unkBE = D_800EC2A0_player.posY - 0xC8;
                actor->unk8F = 0;
            }
            break;
        case ZAKO_T10_4B_STATE_CHARGE:
            count = actor->unk8F;
            if (count < 3) {
                actor->unk8F = count + 1;

                if ((u8) (count + 1) == state) {
                    Obj_PlaySE_80055424(actor, 0xA6);
                }
            }

            ZakoAI_Type10_4B_Charge_8013F260(actor);

            if (Zako_GetGroundY_80056C78(actor, 0, 0, 0) < actor->posY) {
                ZakoAI_Type10_4B_StartReturn_8013F0A0(actor);
            } else {
                idx = actor->anim;
                if (actor->animFrame >= actor->animTable[idx].end) {
                    if (idx == 2) {
                        actor->anim = 4;
                        actor->animFrame = actor->animTable[4].start;
                    }
                }
            }
            break;
        case ZAKO_T10_4B_STATE_RETURN:
            ZakoAI_Type10_4B_Return_8013F19C(actor);
            break;
        }

        Zako_PlayCycleSE_80054240(actor);
    }
}

// ---- Mechanisms -----------------------------------------------------------

// Tips its room object over by 90 degrees (unk6 += 0x80 per frame to 0x400) once unk34 / unk36 (a kind-1 box's
// last x / z move) become non-zero, and re-lays the collision box on its side. It always tips in direction 7 (it sets
// unk8 = 7 when it starts; cases 2, 3 and 6 are reached only if something else writes unk8). It is the pushable
// block of room 0x0B's letter (message 79, PAL .bin 0x2C3735 / 0x2C3777, "Try pushing a block that looks out of
// place"): Spike pushing the green hand-print block starts it and it tips the block over (seen in game). In room 0x0B its box (object 0x50) is kind 1, 0x100 x 0x200 x 0x100, and the BreakOnContact
// entry (box 0x3C, unkA = 0x50) breaks when that object enters its box.
s32 Mechanism_ToppleUpdate_8013F6FC(Mechanism *g) {
    RoomObj *e;
    u16 oldSize;

    e = &D_800EC410_game.roomObjs[g->roomObj];

    switch (g->state) {
    case TOPPLE_WAIT:
        if ((e->unk34 != 0) || (e->unk36 != 0)) {
            g->state = TOPPLE_TIP;
            g->unk6 = 0;
            e->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            e->z -= e->sizeZ / 2;
            g->unk8 = 7;
        }
        break;
    case TOPPLE_TIP:
        g->unk6 += 0x80;
        if (g->unk6 >= 0x400) {
            g->unk6 = 0x400;
            g->state = TOPPLE_TIPPED;

            switch (g->unk8) {
            case 6:
                oldSize = e->sizeZ;
                e->sizeZ = e->sizeY / 2;
                e->z += e->sizeY / 2;
                e->y += oldSize;
                e->sizeY = (s16)oldSize * 2;
                break;
            case 2:
                oldSize = e->sizeX;
                e->sizeX = e->sizeY / 2;
                e->x -= e->sizeY / 2;
                e->y += oldSize;
                e->sizeY = (s16)oldSize * 2;
                break;
            case 7:
                oldSize = e->sizeZ;
                e->sizeZ = e->sizeY / 2;
                e->z -= e->sizeY / 2;
                e->y += oldSize;
                e->sizeY = (s16)oldSize * 2;
                break;
            case 3:
                oldSize = e->sizeX;
                e->sizeX = e->sizeY / 2;
                e->x += e->sizeY / 2;
                e->y += oldSize;
                e->sizeY = (s16)oldSize * 2;
                break;
            }

            e->unk1C = 0x20;
        }
    case TOPPLE_TIPPED:
        RoomModel_RotateByDir_80091CE4(g->unk8, e->model, g->unk6);
        break;
    }

    return 0;
}

s32 Mechanism_BreakOnContactInit_8013F9C0(Mechanism *g) {
    RoomObj *e;
    RoomObj *e2;

    e = &D_800EC410_game.roomObjs[g->roomObj];

    if (g->unk8 == 0) {
        g->state = BREAKONCONTACT_ARMED;
        g->unk6 = 0;
    } else {
        g->state = BREAKONCONTACT_BROKEN;

        if (e->model >= 0) {
            D_800B4E24_roomModels[e->model].areaMask = 0;
        }

        e->flags |= ROOMOBJ_FLAG_NO_COLLISION;

        if (g->unkA >= 0) {
            e2 = &D_800EC410_game.roomObjs[g->unkA];
            e2->flags |= ROOMOBJ_FLAG_NO_COLLISION;

            if (e2->model >= 0) {
                D_800B4E24_roomModels[e2->model].areaMask = 0;
            }
        }
    }

    return 0;
}

// Breaks two room objects once room object roomObj2 comes within roomObj's x/z half-sizes and sizeY + 0x80 in y (state 1, camera shake, pad vibration; both get flags 0x8000, their models hidden and Effect_Break).
// Seen in the running game in room 0x0B: the block with the green hand print and the floor panel it sits in burst apart
// and leave a hole. It gets there by falling off the walkway's end after Spike pushes it: Mechanism_ToppleUpdate_8013F6FC tips it over the edge first, but with Topple stubbed the pushed block still slides off upright, falls onto the panel and breaks it (seen in game).
// Mechanism fields as Mechanism_BreakOnContactUpdate_8013FA8C uses them:
//   state: 0 armed, 1 broken
//   unkA (roomObj2): the second room object: both break when it comes within roomObj's x/z half-sizes and within sizeY + 0x80 in y (-1 = none)
s32 Mechanism_BreakOnContactUpdate_8013FA8C(Mechanism *g) {
    s16 idx;
    RoomObj *a;
    RoomObj *b;
    s32 dx;
    s32 dz;
    s32 dy;

    idx = g->unkA;
    if (idx >= 0 &&
        (a = D_800EC410_game.roomObjs + g->roomObj,
         b = D_800EC410_game.roomObjs + idx,
         g->state == BREAKONCONTACT_ARMED)) {
        dx = b->x - a->x;
        if (((dx < 0) ? -dx : dx) >= a->sizeX) {
            return 0;
        }

        dz = b->z - a->z;
        if (((dz < 0) ? -dz : dz) >= a->sizeZ) {
            return 0;
        }

        dy = b->y - a->y;
        if (((dy < 0) ? -dy : dy) >= a->sizeY + 0x80) {
            return 0;
        }

        g->state = BREAKONCONTACT_BROKEN;
        Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
        Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 3);

        a->flags |= ROOMOBJ_FLAG_NO_COLLISION;

        if (a->model >= 0) {
            D_800B4E24_roomModels[a->model].areaMask = 0;
        }

        Effect_Break_8006AAC0(a, a->model, 1);

        b->flags |= ROOMOBJ_FLAG_NO_COLLISION;

        if (b->model >= 0) {
            D_800B4E24_roomModels[b->model].areaMask = 0;
        }

        Effect_Break_8006AAC0(b, b->model, 1);
    }

    return 0;
}

s32 Mechanism_FanInit_8013FC18(Mechanism *g) {
    RoomObj *e;

    e = &D_800EC410_game.roomObjs[g->roomObj];
    g->state = FAN_OFF;
    g->unk6 = 0;
    g->unk14 = 0;
    D_801413E8_fanSe = -1;
    e->unk1C = 0;
    return 0;
}

// A fan: while either linked entry (watchEntry / watchEntry2; in room 0x0C floor switches: Spike landing on switch 0 starts it, seen in game) is in state 1 it
// ramps the spin up over rampFrames, holds topSpeed for holdFrames and ramps down, spinning room model `model` about z
// with loop SE 0xAD and puff effects. Room object unk1C = spd * pushAtTop / topSpeed is the push strength that
// RoomObjKind09_AreaPush_8008A590 multiplies: in room 0x0C's data the fan box (object 0x16) is a kind-9 area box, kind word
// 0x309. The game's help text names it (PAL .bin 0x2A34AA / 0x2A34DD, room 0x0C's letter, message 23): the
// monkey turns on the fan if they see you, and the wind is strong enough to blow you away.
// Mechanism fields as Mechanism_FanUpdate_8013FC64 uses them:
//   unk6 (timer): frames into the ramp up / hold; counts down during the ramp down
//   unk8 (watchEntry): spawn entry whose state 1 starts the fan (-1 = none)
//   unkA (watchEntry2): second spawn entry whose state 1 starts the fan (-1 = none)
//   unkC (model): room model spun about z (D_800B4E24_roomModels index)
//   unkE (topSpeed): spin speed (degrees per frame) at full power
//   unk10 (rampFrames): frames to ramp up / down
//   unk12 (holdFrames): frames held at topSpeed
//   unk14 (angle): spin angle in degrees (wraps at 360)
//   unk16 (pushAtTop): room object unk1C (area push strength) at topSpeed
s32 Mechanism_FanUpdate_8013FC64(Mechanism *c) {
    SVECTOR rot;
    SVECTOR pos;
    RoomObj *obj;
    RoomModel *node;
    s32 a, b;
    s32 spd;
    u16 t;

    obj = &D_800EC410_game.roomObjs[c->roomObj];

    if (c->unk8 >= 0) {
        a = D_800EC410_game.mechanisms[c->unk8].state;
    }

    if (c->unkA >= 0) {
        b = D_800EC410_game.mechanisms[c->unkA].state;
    }

    if (a == 1 || b == 1) {
        if (c->state == FAN_FULL) {
            c->unk6 = 0;
        } else {
            c->state = FAN_SPIN_UP;

            if (D_801413E8_fanSe < 0) {
                D_801413E8_fanSe = Sound_PlayLooped_800879B8(1, 0xAD);
            }
        }
    }

    pos.vz = 0x1400;
    pos.vx = (RAND0() - 0x80) * 3 - 0x300;
    pos.vy = (RAND0() - 0x80) * 3 - 0xC00;

    switch (c->state) {
    case FAN_OFF:
        spd = 0;
        break;
    case FAN_SPIN_UP:
        if (c->unk10 < ++c->unk6) {
            spd = c->unkE;
            c->unk6 = 0;
            c->state = FAN_FULL;
            break;
        }

        spd = c->unkE * c->unk6 / c->unk10;
        Sound_SetSEPosVolume_80087C0C(0xAD, D_801413E8_fanSe, 0x1000, &D_800B4E24_roomModels[c->unkC].posX);
        Effect_SpawnFrom_8006974C(0xC9, (Vec3s *)&pos, D_80141240_fanPuffEffect, 0);
        break;
    case FAN_FULL:
        spd = c->unkE;

        if (c->unk12 < ++c->unk6) {
            c->state = FAN_SPIN_DOWN;
            c->unk6 = c->unk10;
        }

        Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&pos, D_80141240_fanPuffEffect, 0);
        break;
    case FAN_SPIN_DOWN:
        if (--c->unk6 < 0) {
            spd = 0;
            c->unk6 = 0;
            c->state = FAN_OFF;
            Sound_StopSE_80088144(0xAD, D_801413E8_fanSe);
            D_801413E8_fanSe = -1;
            break;
        }

        spd = c->unkE * c->unk6 / c->unk10;
        Sound_SetSEPosVolume_80087C0C(0xAD, D_801413E8_fanSe, 0x1000, &D_800B4E24_roomModels[c->unkC].posX);
        Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&pos, D_80141240_fanPuffEffect, 0);
        break;
    }

    c->unk14 += spd;
    if (c->unk14 > 360) {
        c->unk14 -= 360;
    }

    rot.vy = 0;
    rot.vx = 0;
    rot.vz = (c->unk14 << 12) / 360;
    node = (RoomModel *)((c->unkC * ROOMMODEL_STRIDE) + PTOI(u32, D_800B4E24_roomModels));
    if ((node->model->flags & ROOMMODEL_MATRIX_TYPE_MASK) == ROOMMODEL_TYPE_OWN_MATRIX) {
        RotMatrixZYX(&rot, node->rotOrMtx);
    }

    obj->unk1C = spd * c->unk16 / c->unkE;
    return 0;
}

s32 Mechanism_RideLiftInit_80140098(Mechanism *g) {
    RoomObj *e;

    e = &D_800EC410_game.roomObjs[g->roomObj];
    e->flags = (e->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    g->unk6 = 0;
    g->state = RIDELIFT_TOP;
    return 0;
}

// D_800EC2F8_playerFloorObj is player.floorObj (+0x58), the room object Spike stands on. In state 0, if Spike is at
// posY >= -0xBFF and posZ >= -0x1FFF, the platform is stepped straight to the end of its outbound run (state 2).
// Mechanism fields as Mechanism_RideLiftUpdate_801400E4 uses them:
//   unk6 (steppedOn): 1 once Spike has stood on it; cleared when he stands on no room object; a run starts only from 0
//   unkC (endStep): the outbound run stops when RoomObj.unk32 reaches endStep * 2 + 1
//   unk16 (loopSE): handle of loop SE 0x7C while it moves
s32 Mechanism_RideLiftUpdate_801400E4(Mechanism *g) {
    RoomObj *obj;
    s16 idx;

    idx = g->roomObj;
    obj = &D_800EC410_game.roomObjs[idx];

    switch (g->state) {
    case RIDELIFT_TOP:
        if (D_800EC2A0_player.posY >= -0xBFF && D_800EC2A0_player.posZ >= -0x1FFF) {
            g->state = RIDELIFT_BOTTOM;

            while (obj->unk32 < g->unkC * 2 + 1) {
                Mechanism_MoverPathStep_80140368(obj);
            }
        } else if ((D_800EC2F8_playerFloorObj == g->roomObj) && (g->unk6 == 0)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            g->unk6 = 1;
            g->state = RIDELIFT_DESCEND;
            Sound_PlaySEAt_80087AF8(0x80, (Vec3u *)obj);
            g->unk16 = Sound_PlayLooped_800879B8(0, 0x7C);
        } else if ((D_800EC2F8_playerFloorObj < 0) && (g->unk6 != 0)) {
            g->unk6 = 0;
        }
        break;
    case RIDELIFT_DESCEND:
        if (obj->unk32 >= g->unkC * 2 + 1) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            g->state = RIDELIFT_BOTTOM;
            Sound_PlaySEAt_80087AF8(0x80, (Vec3u *)obj);
            Sound_StopSE_80088144(0x7C, g->unk16);
            g->unk6 = (D_800EC2F8_playerFloorObj == g->roomObj);
        }
        break;
    case RIDELIFT_BOTTOM:
        if ((D_800EC2F8_playerFloorObj == idx) && (g->unk6 == 0)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            g->state = RIDELIFT_ASCEND;
            g->unk6 = 1;
            Sound_PlaySEAt_80087AF8(0x80, (Vec3u *)obj);
            g->unk16 = Sound_PlayLooped_800879B8(0, 0x7C);
        } else if ((D_800EC2F8_playerFloorObj < 0) && (g->unk6 != 0)) {
            g->unk6 = 0;
        }
        break;
    case RIDELIFT_ASCEND:
        if (obj->unk32 == 1) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            g->state = RIDELIFT_TOP;
            Sound_PlaySEAt_80087AF8(0x80, (Vec3u *)obj);
            Sound_StopSE_80088144(0x7C, g->unk16);
            g->unk6 = (D_800EC2F8_playerFloorObj == g->roomObj);
        }
        break;
    }

    return 0;
}

s32 Mechanism_MoverPathStep_80140368(RoomObj *obj) {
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

s32 Mechanism_ZTriggerInit_8014060C(Mechanism *g) {
    g->unk6 = 0;
    g->state = ZTRIGGER_WAIT;
    return 0;
}

s32 Mechanism_ZTriggerUpdate_8014061C(Mechanism *g) {
    Mechanism *target;
    RoomObj *obj;
    s32 targetIdx;
    s32 modelIdx;

    if (g->state == ZTRIGGER_WAIT && g->unk8 < D_800EC2CC_playerPosZ) {
        targetIdx = g->unkA;
        g->state = ZTRIGGER_DONE;

        if (targetIdx >= 0) {
            target = &D_800EC410_game.mechanisms[targetIdx];
            obj = &D_800EC410_game.roomObjs[target->roomObj];

            if (target->state == DOOR_WAIT_MOVED) {
                target->state = DOOR_RETURNING;
                modelIdx = obj->model;
                if (modelIdx >= 0) {
                    D_800B4E24_roomModels[modelIdx].areaMask = 0xFFFF;
                }
            }
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_CycleTiltInit_801406D4 uses them:
//   unk6 (holdTimer): frames held at angle 0 (state 1)
//   unk8 (dir): box direction 0-7 read by TiltPanel_UpdateBox; not passed to RotateByDir: 1 rotates the model with RotateByDir dir 3 (+vz), any other value with dir 2 (-vz)
//   unkA (angleMax): largest tilt angle
//   unk16 (angle): here the tilt angle (RoomModel_RotateByDir angle)
// Mechanism fields as Mechanism_CycleTiltInit_801406D4, Mechanism_CycleTiltUpdate_80140768, Mechanism_TriggeredTiltInit_8014090C and Mechanism_TriggeredTiltUpdate_801409D8 use them:
//   unk6 (holdTimer): frames held at angle 0 (state 1); 0x06
//   unk8 (dir): box direction 0-7 read by TiltPanel_UpdateBox; not passed to RotateByDir: 1 rotates the model with RotateByDir dir 3 (+vz), any other value with dir 2 (-vz)
//   unkA (angleMax): largest tilt angle
//   unkC (model): room model rotated (RoomModel_RotateByDir idx)
//   unkE (angleUpStep): added to angle per frame while it rises
//   unk12 (holdFrames): frames held at angle 0; 0x12
//   unk14 (angleDownStep): subtracted from angle per frame while it falls
//   unk16 (angle): here the tilt angle (RoomModel_RotateByDir angle)
s32 Mechanism_CycleTiltInit_801406D4(Mechanism *g) {
    RoomObj *obj;

    obj = D_800EC410_game.roomObjs + g->roomObj;
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;
    obj->unk32 = obj->sizeX;
    obj->unk34 = obj->sizeY;
    obj->unk36 = obj->sizeZ;
    g->state = CYCLETILT_RETURN;
    g->unk6 = 0;
    g->unk16 = g->unkA;
    obj->shape = TiltPanel_UpdateBox_80092404(g, obj);
    return 0;
}

s32 Mechanism_CycleTiltUpdate_80140768(Mechanism *g) {
    RoomObj *obj;

    obj = D_800EC410_game.roomObjs + g->roomObj;

    switch (g->state) {
    case CYCLETILT_RETURN:
        g->unk16 -= g->unk14;
        if (g->unk16 < 0) {
            g->unk16 = 0;
            g->state = CYCLETILT_FLAT;
            g->unk6 = 0;
        }
        break;
    case CYCLETILT_FLAT:
        g->unk6++;
        if (g->unk12 < g->unk6) {
            g->state = CYCLETILT_TILT;
            Sound_PlaySEAt_80087AF8(0xAF, (Vec3u *)obj);
        }
        break;
    case CYCLETILT_TILT:
        g->unk16 += g->unkE;
        if (g->unkA < g->unk16) {
            g->unk16 = g->unkA;
            g->state = CYCLETILT_RETURN;
        }
        break;
    }

done:
    obj->shape = TiltPanel_UpdateBox_80092404(g, obj);

    if (g->unkA / 2 < g->unk16) {
        obj->colFlags = COLFLAG_SLIDE;
    } else {
        obj->colFlags = 6;
    }

    if (g->unk8 == 1) {
        RoomModel_RotateByDir_80091CE4(3, g->unkC, g->unk16);
    } else {
        RoomModel_RotateByDir_80091CE4(2, g->unkC, g->unk16);
    }

    return 0;
}

// Mechanism fields as Mechanism_TriggeredTiltInit_8014090C uses them:
//   unk8 (dir): box direction 0-7 read by TiltPanel_UpdateBox; not passed to RotateByDir: 1 rotates the model with RotateByDir dir 3 (+vz), any other value with dir 2 (-vz)
//   unkC (model): room model rotated (RoomModel_RotateByDir idx)
//   unk16 (angle): here the tilt angle (RoomModel_RotateByDir angle)
s32 Mechanism_TriggeredTiltInit_8014090C(Mechanism *g) {
    RoomObj *obj;
    s32 tmp4;
    s32 tmp6;

    obj = D_800EC410_game.roomObjs + g->roomObj;
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    tmp4 = ((u16)obj->z);
    obj->baseZ = tmp4;
    tmp6 = ((u16)obj->sizeX);
    obj->unk32 = tmp6;
    obj->unk34 = obj->sizeY;
    obj->unk36 = obj->sizeZ;
    g->state = TRIGGEREDTILT_WAIT;
    g->unk6 = 0;
    g->unk16 = 0;
    // Called through a cast where the bytes need it: calls that pass 4 arguments.
    obj->shape = ((s16 (*)(Mechanism *, RoomObj *, s32, s32))TiltPanel_UpdateBox_80092404)(g, obj, tmp4, tmp6);

    if (g->unk8 == 1) {
        RoomModel_RotateByDir_80091CE4(3, g->unkC, g->unk16);
    } else {
        RoomModel_RotateByDir_80091CE4(2, g->unkC, g->unk16);
    }

    return 0;
}

s32 Mechanism_TriggeredTiltUpdate_801409D8(Mechanism *g) {
    RoomObj *obj;
    s32 state;

    obj = D_800EC410_game.roomObjs + g->roomObj;
    state = g->state;
    switch (state) {
    case TRIGGEREDTILT_WAIT:
        break;
    case TRIGGEREDTILT_TILT:
        if (g->unk16 == g->unkE) {
            Sound_PlaySEAt_80087AF8(0xAF, (Vec3u *)obj);
        }

        g->unk16 += g->unkE;
        if (g->unkA < g->unk16) {
            g->unk16 = g->unkA;
            g->state = TRIGGEREDTILT_RETURN;
        }
        break;
    case TRIGGEREDTILT_RETURN:
        g->unk16 -= g->unk14;
        if (g->unk16 < 0) {
            g->unk16 = 0;
            g->state = TRIGGEREDTILT_WAIT;
            g->unk6 = 0;
        }
        break;
    }

    obj->shape = TiltPanel_UpdateBox_80092404(g, obj);

    if (g->unkA / 2 < g->unk16) {
        obj->colFlags = COLFLAG_SLIDE;
    } else {
        obj->colFlags = 6;
    }

    if (g->unk8 == 1) {
        RoomModel_RotateByDir_80091CE4(3, g->unkC, g->unk16);
    } else {
        RoomModel_RotateByDir_80091CE4(2, g->unkC, g->unk16);
    }

    return 0;
}

// Room 0x0E's z slide (only that room's table holds it): set to 1 by the type 0x20's signal once its stack is cleared
// (ZakoAI_Type20_SignalCleared_8013DF08, MECHANISM_SIGNAL_EVENT_CAM), it moves its object sizeZ * 2 in z. Trick
// Castle's Mechanism_SlideZ is other code (it watches an entry's state), hence the room in the name.
s32 Mechanism_Room0ESlideZInit_80140B50(Mechanism *g) {
    RoomObj *obj;
    s16 offset;
    u16 newZ;

    obj = &D_800EC410_game.roomObjs[g->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    obj->baseZ = obj->z;

    if (g->unk14 == 0) {
        g->state = ROOM0ESLIDEZ_WAIT;
        g->unk6 = 0;
    } else {
        g->state = ROOM0ESLIDEZ_DONE;
        offset = obj->sizeZ * 2;
        g->unk6 = offset;
        newZ = obj->baseZ + offset;
        obj->z = newZ;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].posZ = newZ;
        }
    }

    return 0;
}

s32 Mechanism_Room0ESlideZUpdate_80140BF4(Mechanism *g) {
    RoomObj *obj;
    s16 newZ;

    obj = &D_800EC410_game.roomObjs[g->roomObj];

    if (g->state == ROOM0ESLIDEZ_SLIDE) {
        g->unk6 += (obj->sizeZ * 2) / g->unkC;
        if (g->unk6 > obj->sizeZ * 2) {
            g->unk6 = obj->sizeZ * 2;
            g->state = ROOM0ESLIDEZ_DONE;
            Sound_PlaySE_800878D0(0x80);
        }

        newZ = obj->baseZ + g->unk6;
        obj->z = newZ;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].posZ = newZ;
        }
    }

    return 0;
}

s32 Mechanism_FallingFloorInit_80140CF8(Mechanism *g) {
    RoomObj *e = &D_800EC410_game.roomObjs[g->roomObj];

    e->flags = (e->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    e->baseY = e->y;
    g->state = FALLINGFLOOR_WAIT;
    g->unk6 = 0;
    g->unk14 = 0;
    return 0;
}

// Mechanism fields as Mechanism_FallingFloorUpdate_80140D4C uses them:
//   unk6: two uses: state 1 frame counter up to delayFrames, state 2 fall speed (+fallAccel per frame)
//   unk8 (delayFrames): frames between being stood on and the drop
//   unkA (fallAccel): added to the fall speed (unk6) per frame
//   unkC (fallDepth): how far it drops below baseY
//   unkE (resetDist): the floor re-arms (state 0) once the player is farther than this from it (SquareRoot0 of the squared 3D distance)
//   unk10: nonzero = when the drop starts it spawns Effect_Spawn 0x100, Effect_SpawnWaterGlow, D_800B1E04_waterRing rings and SE 0x72, and the floor stays at baseY + fallDepth until it resets (y back to baseY); zero = past fallDepth it vanishes (flags 0x8000, model areaMask 0, y back to baseY) and reappears on reset
//   unk14 (fallOffset): current drop below baseY (the Mechanism unk14 slot)
s32 Mechanism_FallingFloorUpdate_80140D4C(Mechanism *ctrl) {
    RoomObj *o = &D_800EC410_game.roomObjs[ctrl->roomObj];
    s32 dx, dy, dz;
    s32 d;
    s16 v;

    switch (ctrl->state) {
    case FALLINGFLOOR_WAIT:
        d = Mechanism_MonkeyOnBox_80141034((s16 *)o);
        if (D_800EC2F8_playerFloorObj == ctrl->roomObj || d != 0) {
            ctrl->state = FALLINGFLOOR_STOOD_ON;
            ctrl->unk6 = 0;
        }
        break;
    case FALLINGFLOOR_STOOD_ON:
        ctrl->unk6++;
        if (ctrl->unk8 < ctrl->unk6) {
            ctrl->state = FALLINGFLOOR_FALL;
            ctrl->unk6 = 0;
            ctrl->unk14 = 0;

            if (ctrl->unk10 != 0) {
                Effect_Spawn_80069918(EFFECT_SPLASH, o);
                Effect_SpawnWaterGlow_8006EF68((Vec3s *)o);
                Effect_SpawnRings_800702E4((SVECTOR *)o, (RingEffect *)D_800B1E04_waterRing, 1, 0, 0);
                Sound_PlaySE_800878D0(SE_SPLASH);
            }
        }
        break;
    case FALLINGFLOOR_FALL:
        ctrl->unk6 += ctrl->unkA;
        ctrl->unk14 += ctrl->unk6;
        if (ctrl->unkC < ctrl->unk14) {
            ctrl->state = FALLINGFLOOR_GONE;
            ctrl->unk6 = 0;

            if (ctrl->unk10 == 0) {
                o->flags |= ROOMOBJ_FLAG_NO_COLLISION;
                v = o->baseY;
                o->y = v;

                if (o->model >= 0) {
                    D_800B4E24_roomModels[o->model].posY = v;
                    D_800B4E24_roomModels[o->model].areaMask = 0;
                }
            } else {
                set_y(o, o->baseY + ctrl->unkC);
            }
        } else {
            set_y(o, o->baseY + ctrl->unk14);
        }
        break;
    case FALLINGFLOOR_GONE:
        dx = D_800EC2A0_player.posX - o->x;
        dy = D_800EC2A0_player.posY - o->y;
        dz = D_800EC2A0_player.posZ - o->z;
        d = SquareRoot0(dx * dx + dy * dy + dz * dz);
        if (ctrl->unkE < d) {
            ctrl->state = FALLINGFLOOR_WAIT;
            ctrl->unk6 = 0;

            if (ctrl->unk10 == 0) {
                o->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;

                if (o->model >= 0) {
                    D_800B4E24_roomModels[o->model].areaMask = 0xFFFF;
                }
            } else {
                set_y(o, o->baseY);
            }
        }
        break;
    }

    return 0;
}

s32 Mechanism_MonkeyOnBox_80141034(s16 *box) {
    s32 i;
    s16 top;
    s32 y;

    for (i = 0; i < 8; i++) {
        if (D_800E55C0_monkeys[i].state == MONKEY_STATE_ACTIVE) {
            if (abs(D_800E55C0_monkeys[i].posZ - box[2]) < box[5]) {
                if (abs(D_800E55C0_monkeys[i].posX - box[0]) < box[3]) {
                    top = box[1];
                    y = D_800E55C0_monkeys[i].posY;
                    if (y >= (top - box[4] - 0x10)) {
                        if (y < top) {
                            return 1;
                        }
                    }
                }
            }
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_StepSE_801410F4 uses them:
//   unk8 (seStep): plays SE 0xAE when the room object's unk32 equals this (unk32 is the path step counter on path kinds 2/8/12/14)
s32 Mechanism_StepSE_801410F4(Mechanism *g) {
    RoomObj *e;

    e = D_800EC410_game.roomObjs + g->roomObj;
    if (e->unk32 == g->unk8) {
        Sound_PlaySEAt_80087AF8(0xAE, (Vec3u *)e);
    }

    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0xB (D_800AF948_mechanismTables).
MechanismHandler D_80141280[] = {
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { Mechanism_BreakOnContactInit_8013F9C0, Mechanism_BreakOnContactUpdate_8013FA8C, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_80090F98, 0 },
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, Mechanism_ToppleUpdate_8013F6FC, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0xC (D_800AF948_mechanismTables).
MechanismHandler D_801412E0[] = {
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { Mechanism_FanInit_8013FC18, Mechanism_FanUpdate_8013FC64, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0xD (D_800AF948_mechanismTables).
MechanismHandler D_80141310[] = {
    { Mechanism_CycleTiltInit_801406D4, Mechanism_CycleTiltUpdate_80140768, 0 },
    { Mechanism_TriggeredTiltInit_8014090C, Mechanism_TriggeredTiltUpdate_801409D8, 0 },
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, Mechanism_RiddenLinkRunUpdate_8009476C, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0xE (D_800AF948_mechanismTables).
MechanismHandler D_80141370[] = {
    { Mechanism_RideLiftInit_80140098, Mechanism_RideLiftUpdate_801400E4, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { GrowBox_Init_80091950, GrowBox_Update_800919DC, 0 },
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { Mechanism_FallingFloorInit_80140CF8, Mechanism_FallingFloorUpdate_80140D4C, 0 },
    { Mechanism_ZTriggerInit_8014060C, Mechanism_ZTriggerUpdate_8014061C, 0 },
    { Mechanism_Room0ESlideZInit_80140B50, Mechanism_Room0ESlideZUpdate_80140BF4, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, Mechanism_StepSE_801410F4, 0 },
    { 0 },
};
