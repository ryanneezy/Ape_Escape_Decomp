// tranquil_temple.c: Tranquil Temple's room code: its enemies and mechanisms, 0x8013D000-0x8013F670,
// ZakoAI_Type54_CheckHit_8013D000 .. Mechanism_AndGateUpdate_8013F5D4 in address order (33 functions). One of the
// developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs to
// the end of the overlay's code, where the data begins. Every object starts 16-aligned here,
// so only 8 of its function starts could begin an object unseen (16-aligned, no padding before them); none of them
// shows anything either way, so it is one file as far as the layout shows. The file name is ours: no string in the
// overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned
// for each of its functions (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Pad_Vibrate_8001418C
#define DECLARES_Vec_Length_80046638
#include "ctx.h"
#include "effect.h"
#include "zako.h"
#include "player.h"
#include "game.h"
#include "roommodel.h"
#include "roomobj.h"
#include "sound.h"
#include "camera.h"
#include "zakoshots.h"
#include "matrix.h"
#include "collision.h"
#include "pad.h"
#include "libgte.h"

// Declared as returning s32 and taking 4 arguments (the definition returns void and takes 3): the shipped code in
// this file needs it.
s32 Pad_Vibrate_8001418C(s32, s32, s32, Mechanism *);

// Declared as taking 4 arguments (the definition: s32 Vec_Length_80046638(s32 x, s32 y, s32 z)): the shipped code in
// this file needs it.
extern s32 Vec_Length_80046638(s32, s32, s32, s32);

typedef struct {
    Bytes8 pos;                         // position (x, y, z, pad)
    Bytes8 vel;                         // velocity per frame (x, y, z, pad)
    s8 timer;                           // frames left; 0 = free slot
    s8 unk11;
    s8 owner;                           // D_800E6A20_zako slot of the throwing zako; D_800E6A20_zako slot of the throwing zako (-1 = none)
    s8 unk13;
} Thing;

typedef struct {
    s16 x, y, z, pad6;
    s16 vx, vy, vz, padE;
    s8 timer, pad11, owner, type;       // D_800E6A20_zako slot of the throwing zako
} Type16UpdateShotsEntry;

void ZakoAI_Type16_UpdateShots_8013DAFC(void);

// ---- Zako type 0x54 -------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
// Ends here: the word after it (0xB5) is not one of its entries (the code picks [rand & 1]); no name, pointer or relocation in any image reaches them.
s32 D_8013F7F4_type4AChargeSe[2] = { 179, 180 };
extern s32 D_8013F8B0_type16ShotCount;
Thing *D_8013F8B4_type16Shots;
ShotModel D_8013F8B8_type16ShotModel;
s16 D_8013F788[] = {
    30, 192, 12079, 48, 0, 43, 37, 96, 96, 96, 40, 3, 2, 9, 256, 128, 128, 64, 256, 128, 35, 30, 24, 19, 128, 64,
    128, 128, 128, 64, 2, 30, 14, 12, 36, 3686, 3686, 24, 3686, 3686, 3686, 23, 0, 9, 0, 3, 4, 0,
};
s16 D_8013F744[] = {
    30, 192, 12079, 48, 0, 43, 37, 96, 96, 96, 40, 3, 1, 35, 6, 6, 19, 32, 16, 32, 22, 32, 16, 2, 10, 8, 12, 23, 0,
    4, 0, 3, 4, 0,
};
s16 D_8013F6F4[] = {
    30, 30840, 16191, 48, 0, 43, 37, 96, 96, 96, 39, 9, 9, 80, 40, 20, 10, 80, 40, 35, 60, 80, 15, 0, 0, 0, 2, 3,
    2, 2, 2, 1, 36, 3686, 3686, 12, 3, 3, 4, 0,
};
s16 *D_8013F7E8_type2FFlameEffect[3] = { D_8013F6F4, D_8013F744, D_8013F788 };
RingEffect D_8013F6A0_type2FRingEffect = {
    { 0 }, 0, 0, 0, 32, 30, 0, 0, 0x7C2C, 0, 136, 39, 27, 5263440, { 0 }, 263172, 0, 34, 28, 20, 0, 0, 0, 0, 0,
};

void ZakoAI_Type54_CheckHit_8013D000(Zako *z) {
    if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        Zako_SetStateAnim_80056E70(z, 2, 1);
        Obj_PlaySE_80055424(z, 0xAC);
    }
}

// Spawns a type 0x3B companion. A contact of kind 0xB (an attack shape) plays its hit anim (SE 0xAC) and sets status = 1 while it lasts.
void ZakoAI_Type54_Update_8013D04C(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->radius = 0x118;
        obj->collFlags = -0x4000;
        obj->shadowSize = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->height = -0x12C;
        obj->flags.w = (obj->flags.w & ~ZAKO_FLAG_HIT_KIND_MASK) | 0x01000000;
        Zako_SpawnType_80056BE4(0x3B, 0, obj->slot);
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;

        if (obj->pathLen != 0) {
            Zako_FacePathPoint_8005868C(obj, 1);
        }

        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    switch (obj->state) {
    case ZAKO_T54_STATE_IDLE:
        ZakoAI_Type54_CheckHit_8013D000(obj);
        break;
    case ZAKO_T54_STATE_HIT:
        obj->status = 1;

        if (obj->animTable[obj->anim].start + 0x14 < obj->animFrame) {
            ZakoAI_Type54_CheckHit_8013D000(obj);
        }

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T54_STATE_IDLE;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
        }
        break;
    }
}

// ---- Zako types 0x30, 0x3B ------------------------------------------------

// Shared by types 0x30 and 0x3B (from the code).
void ZakoAI_Type30_3B_Update_8013D1BC(Zako *obj) {
    Zako *o = &D_800E6A20_zako[obj->parent];

    if (!((obj->flags.w >> 3) & 1)) {
        obj->turnSpeed = 0x44;
        obj->flags.w |= (ZAKO_FLAG_HAS_ATTACH | ZAKO_FLAG_NO_FALL_KILL);
        obj->shadowSize = 0;
        obj->size = 0;
        obj->anim = 3;
        obj->flags.w &= ~1;
        obj->animFrame = obj->animTable[3].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    if (obj->monkeySignal == ZAKO_SIGNAL_MONKEY_ENTER_NODE) {
        if (obj->flags.w & 1) {
            obj->size = 0;
        } else {
            obj->size = 10;
        }

        obj->monkeySignal = 0;
        obj->flags.w = (obj->flags.w & ~1) | ((obj->flags.w & 1) ^ 1);
    }

    if (o->state == ZAKO_T54_STATE_HIT) {
        obj->size = 0;
    }
}

// ---- Zako type 0x4A -------------------------------------------------------

void ZakoAI_Type4A_AimHeading_8013D2B0(Zako *e) {
    if (Player_WithinXZ_80057114(e->homeX, e->homeZ, e->areaRadius - 0x32) != 0) {
        e->heading = (Math_AngleXZ_80046360(D_800EC2A0_player.posX - e->posX, D_800EC2A0_player.posZ - e->posZ) + 0x1000) % 0x1000;
    } else {
        e->heading = (Math_AngleXZ_80046360(e->homeX - e->posX, e->homeZ - e->posZ) + 0x1100) % 0x1000;
    }
}

void ZakoAI_Type4A_Update_8013D368(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->radius = 0x78;
        z->height = 0x118;
        z->hitAnim = 2;
        z->life = 0xC;
        z->drops = 0xA;
        z->unkA8 = 0;
        z->size = 0;
        z->attack = 1;
        z->collFlags = -0x7DFD;
        z->state = ZAKO_T4A_STATE_WAIT;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        Zako_DisableCollision_80051E54(z);
        Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
        Zako_FacePathPoint_8005868C(z, 1);
        z->pathIdx = 1;
        z->flags.w &= ~ZAKO_FLAG_PATH_BACK;
        z->unk8F = 0;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    switch (z->state) {
    case ZAKO_T4A_STATE_WAIT:
        if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->searchRadius) != 0) {
            z->state = ZAKO_T4A_STATE_FOLLOW_PATH;
            z->size = 6;
            z->unk8F = 0;
            Zako_EnableCollision_80051DEC(z);
        }
        break;
    case ZAKO_T4A_STATE_FOLLOW_PATH:
        if (Zako_FollowPath_800585F0(z, 0x28, 0, 0) != 0) {
            z->turnLeft = 0;
            ZakoAI_Type4A_AimHeading_8013D2B0(z);
            z->state = ZAKO_T4A_STATE_CHARGE;
        } else {
            Zako_WalkSnap_80055480(z);
        }
        break;
    case ZAKO_T4A_STATE_CHARGE:
        if (z->animFrame == z->animTable[z->anim].start) {
            Obj_PlaySE_80055424(z, D_8013F7F4_type4AChargeSe[((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 1]);
        }

        Zako_SetForwardVel_80056220(z, 0x28);
        Zako_WalkSnap_80055480(z);

        if (Obj_Countdown_800558AC(z, -1) == 0 && Zako_IsOutsideArea_80055390(z, -0x1F4) != 0) {
            z->state = ZAKO_T4A_STATE_SKID;
            z->anim = 1;
            z->animFrame = z->animTable[1].start;
            Obj_PlaySE_80055424(z, 0x98);
            z->unkA8 = 0x140;
        }
        break;
    case ZAKO_T4A_STATE_SKID:
        if (z->unkA8 != 0) {
            z->unkA8 -= 10;
            if (z->unkA8 < 0) {
                z->unkA8 = 0;
            }

            Zako_SetForwardVel_80056220(z, z->unkA8 >> 3);
            Zako_WalkOnGround_80056364(z, 0x64);
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T4A_STATE_CHARGE;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            ZakoAI_Type4A_AimHeading_8013D2B0(z);
            z->dir.vx = rcos(z->heading);
            z->dir.vz = rsin(z->heading);
            Obj_Countdown_800558AC(z, 0x1E);
        }
        break;
    }

    if (z->state != ZAKO_T4A_STATE_WAIT) {
        Zako_SpawnEffect_80057524(z, EFFECT_PUFF, -((z->dir.vx * 25) >> 9), 0, -((z->dir.vz * 25) >> 9));

        if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
            Zako_DisableCollision_80051E54(z);
            z->unk8F = 0x3C;
        }

        if (z->unk8F != 0) {
            if (--z->unk8F == 0) {
                Zako_EnableCollision_80051DEC(z);
            }
        } else if (((z->flags.w >> 2) & 1) == 0) {
            // Called through a cast where the bytes need it: calls that pass s16 where it takes s32; calls that pass s32 where it takes s16.
            z->hit[0] = ((s32 (*)(Zako *, s16, s32, s32, s32, s32, s32))Zako_AddHitSphereNear_80058240)(z, z->radius + 0x32, z->rootTrans[0], z->rootTrans[1], z->rootTrans[2], z->attack, z->collFlags);
        }
    }
}

// ---- Zako type 0x16 -------------------------------------------------------

// The shot pool reuses the unused tail of the ZAKO array: 20-byte entries from slot D_800E78A0_zakoCount on.
// D_8013F8B8_type16ShotModel.dir.vy is zeroed here; Matrix_FromDirXZ_80014824 reads only dir.vx / dir.vz.
void ZakoAI_Type16_InitShots_8013D77C(void) {
    s32 i;

    D_8013F8B4_type16Shots = (Thing *)&((u8 *)&D_800E6A20_zako)[D_800E78A0_zakoCount * 0xE4];
    D_8013F8B0_type16ShotCount = (u32)((0x10 - D_800E78A0_zakoCount) * 0xE4) / 20;
    if (D_8013F8B0_type16ShotCount >= 0x21) {
        D_8013F8B0_type16ShotCount = 0x20;
    }

    for (i = D_8013F8B0_type16ShotCount - 1; i >= 0; i--) {
        D_8013F8B4_type16Shots[i].timer = 0;
        D_8013F8B4_type16Shots[i].unk11 = 0;
        D_8013F8B4_type16Shots[i].owner = -1;
    }

    Zako_SetTypeModel_80052058((Zako *)&D_8013F8B8_type16ShotModel, 0x6D);
    Zako_GetAnimTable_800520C8((Zako *)&D_8013F8B8_type16ShotModel, 0x6D);
    D_8013F8B8_type16ShotModel.animFrame = 0;
    D_8013F8B8_type16ShotModel.dir.pad = 3;
    D_8013F8B8_type16ShotModel.dir.vy = 0;
    Zako_AddFrameHook_800575A8(ZakoAI_Type16_UpdateShots_8013DAFC);
}

s32 ZakoAI_Type16_FindFreeShot_8013D8A4(void) {
    s32 i;

    for (i = 0; i < D_8013F8B0_type16ShotCount; i++) {
        if (D_8013F8B4_type16Shots[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

s32 ZakoAI_Type16_SpawnShot_8013D8F8(s32 slot, Bytes8 *pos, Bytes8 *vel) {
    s32 idx;
    s8 owner;

    owner = slot;
    idx = ZakoAI_Type16_FindFreeShot_8013D8A4();
    if (idx != -1) {
        D_8013F8B4_type16Shots[idx].timer = 0x14;
        D_8013F8B4_type16Shots[idx].pos = *pos;
        D_8013F8B4_type16Shots[idx].vel = *vel;
        D_8013F8B4_type16Shots[idx].owner = owner;
        return idx;
    }

    return -1;
}

void ZakoAI_Type16_DrawShot_8013D9C4(s32 owner, SVECTOR *pos, s16 timer) {
    s16 spin;
    s32 angle;

    D_8013F8B8_type16ShotModel.posX = pos->vx;
    D_8013F8B8_type16ShotModel.posY = pos->vy;
    D_8013F8B8_type16ShotModel.posZ = pos->vz;

    if (Obj_IsOffscreen_80051430((VECTOR *)&D_8013F8B8_type16ShotModel.posX, 0, 0) != 0) {
        return;
    }

    spin = timer % 8;
    angle = spin << 9;
    D_8013F8B8_type16ShotModel.dir.vx = rcos(angle);
    D_8013F8B8_type16ShotModel.dir.vz = rsin(angle);
    Matrix_FromDirXZ_80014824((u16 *)&D_8013F8B8_type16ShotModel.dir.vx, (u16 *)D_8013F8B8_type16ShotModel.boneMats);
    Model_PoseBones_800157A0((SkinnedModel *)&D_8013F8B8_type16ShotModel, 3);
    Model_ProjectVerts_80016A80((SkinnedModel *)&D_8013F8B8_type16ShotModel);
    Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (SkinnedModel *)&D_8013F8B8_type16ShotModel);
    Zako_AddHitSphereNear_80058240((Zako *)owner, 0x32, pos->vx, pos->vy, pos->vz, 1, 0x202);
}

void ZakoAI_Type16_UpdateShots_8013DAFC(void) {
    s32 i = 0;

    if (i < D_8013F8B0_type16ShotCount) {
        do {
            Type16UpdateShotsEntry *e = &(*(Type16UpdateShotsEntry **)&D_8013F8B4_type16Shots)[i];

            if (e->timer != 0) {
                e->timer--;
                if (e->timer != 0) {
                    e->x += e->vx;
                    e->y += e->vy;
                    e->z += e->vz;
                    ZakoAI_Type16_DrawShot_8013D9C4(PTOI(s32, &D_800E6A20_zako[e->owner]), (SVECTOR *)e, e->timer);
                }
            }

            i++;
        } while (i < D_8013F8B0_type16ShotCount);
    }
}

s32 ZakoAI_Type16_CheckAttack_8013DBF4(Zako *z) {
    if ((Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, 0x300) == 0) ||
        (Zako_SeesPlayer_800567D8(z, 0x5A, 0xB50, 0x600) != 0)) {
        z->state = ZAKO_T16_STATE_PLAY_ANIM;
        z->anim = 4;
        z->animFrame = z->animTable[4].start;
        return 1;
    }

    return 0;
}

void ZakoAI_Type16_BurstEffect_8013DC70(s16 x, s16 y, s16 z) {
    s16 pos[3];
    s32 i;
    u16 r;

    pos[0] = x;
    pos[1] = y;
    pos[2] = z;
    Effect_Spawn_80069918(EFFECT_PUFF_LARGE, pos);

    for (i = 3; i > 0; i--) {
        r = (D_800AE9D0_rand1 * 5) + 1;
        D_800AE9D0_rand1 = r;
        pos[0] = x + (((r >> 8) - 0x80) / 2);
        r = (D_800AE9D0_rand1 * 5) + 1;
        D_800AE9D0_rand1 = r;
        pos[1] = y + (((r >> 8) - 0x80) / 2);
        r = (D_800AE9D0_rand1 * 5) + 1;
        D_800AE9D0_rand1 = r;
        pos[2] = z + (((r >> 8) - 0x80) / 2);
        Effect_Spawn_80069918(EFFECT_PUFF_LARGE, pos);
    }
}

void ZakoAI_Type16_PlaceNearPlayer_8013DD94(Zako *z) {
    SVECTOR dir;

    dir.vx = z->homeX - D_800EC2A0_player.posX;
    dir.vy = 0;
    dir.vz = z->homeZ - D_800EC2A0_player.posZ;
    VectorNormalSS(&dir, &dir);
    z->posX = D_800EC2A0_player.posX + (((dir.vx << 16) >> 16) >> 2);
    z->posZ = D_800EC2A0_player.posZ + (((dir.vz << 16) >> 16) >> 2);
    z->posY = Zako_GetGroundY_80056C78(z, 0, 0, 0) - 0x400;
    z->velZ = 0;
    z->velY = 0;
    z->velX = 0;
}

// Type 0x16 in ZAKO_T16_STATE_THROW: a contact of kind 6 (CONTACT_ATTACK_LANDED) would send it to
// ZAKO_T16_STATE_PLAY_ANIM with anim 7. From the code that test can only pass on an update where its life reads 0:
// ZakoAI_Type16_CheckHit_8013E058 returns the contact kind itself for any kind but 0xB, so Update returns before its
// switch whenever the kind is not 0, and this runs only with the kind 0. Seen in RAM in room 0x26 (Spike placed 600
// from it in x at load, cookies held at 5, no input): its contact read kind 6 in four throws and it stayed in THROW;
// through each of the four kind-6 spans before its third shot its countdown held, and after two later spans the
// throw's end (to PLAY_ANIM, anim 7) came the row after the kind went 0. Spike was knocked down in four of the five
// throws (what hit him not told apart).
void ZakoAI_Type16_EndThrowOnContact_8013DE4C(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T16_STATE_PLAY_ANIM;
        z->anim = 7;
        z->animFrame = z->animTable[7].start;
    }
}

void ZakoAI_Type16_ThrowShot_8013DE84(Zako *e) {
    Vec3s a;
    Vec3s b;

    if (e->unk8F < 3) {
        a.x = e->posX;
        a.y = e->posY - 0x82;
        a.z = e->posZ;
        b.x = (e->dir.vx * 5) >> 8;
        b.y = (D_800EC2C8_playerPosY - e->posY) / 20;
        b.z = (e->dir.vz * 5) >> 8;
        ZakoAI_Type16_SpawnShot_8013D8F8(e->slot, (Bytes8 *)&a, (Bytes8 *)&b);
        e->unk8F++;
        Obj_PlaySE_80055424(e, 0xB2);
    }
}

void ZakoAI_Type16_StartHurt_8013DF60(Zako *z) {
    ZakoAI_Type16_BurstEffect_8013DC70(z->posX, z->posY, z->posZ);
    Obj_PlaySE_80055424(z, 0xB1);
    z->state = ZAKO_T16_STATE_HURT;
    Obj_Countdown_800558AC(z, 0x3C);
    Zako_SetTypeModel_80052058(z, 0x6E);
    Zako_SetAnimSet_80052154(z, 0x6E);
    z->rotX = 0xC00;
    z->size = 0;
    z->velY = 0;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_EULER;
    z->posY -= 0x1F4;
}

void ZakoAI_Type16_StepSE_8013E004(Zako *z) {
    s32 frame;

    frame = z->animFrame - z->animTable[z->anim].start;
    if ((frame == 2) || (frame == 8)) {
        Obj_PlaySE_80055424(z, 0xB4);
    }
}

// Returns 0 at life 0 and in ZAKO_T16_STATE_WAIT / _HURT. Otherwise, for any contact kind but 0xB it falls off its
// end, and the compiled code returns the kind (contact >> 28) left in v0: 0 with no contact, else the kind.
s32 ZakoAI_Type16_CheckHit_8013E058(Zako *z) {
    s32 shape;

    if (z->life == 0 || z->state == ZAKO_T16_STATE_WAIT || z->state == ZAKO_T16_STATE_HURT) {
        return 0;
    }

    if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        shape = PTOI(s32, Collision_GetShape_800721D0((u16)z->contact & CONTACT_NODE_MASK));
        Zako_DisableCollision_80051E54(z);

        if (Zako_TakeDamage_800525C0(z, (CollisionShape *)shape) != 0) {
            Zako_ApplyKnockback_8005242C(z, (CollisionShape *)shape);
            Zako_PlayHitEffect_80052884(z);
            z->anim = 2;
            z->animFrame = z->animTable[2].start;
            z->contact = 0;
            return 1;
        }

        ZakoAI_Type16_StartHurt_8013DF60(z);
        z->contact = 0;
        return 0;
    }
}

// Thrower. PlaceNearPlayer puts it 0x400 above the ground near Spike and state 2 drops it onto the ground with gravity; it throws three shots (one every 10 frames) whose y step is (Spike's y - its y) / 20 and that live 20 frames, then flees him. A non-lethal hit (StartHurt) switches it to model 0x6E for 60 frames.
void ZakoAI_Type16_Update_8013E134(Zako *z) {
    s16 ground;
    s32 floorY;
    s32 next;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x46;
        z->turnSpeed = 0xB6;
        z->hitAnim = 2;
        z->height = 0x104;
        z->radius = 0x5A;
        z->life = 12;
        z->drops = 10;
        z->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
        z->size = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        Zako_DisableCollision_80051E54(z);
        ZakoAI_Type16_InitShots_8013D77C();
        z->anim = 9;
        z->animFrame = z->animTable[z->anim].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->kbMode != ZAKO_KB_NONE) {
        if (z->life == 0 && z->anim == 2 && z->animFrame == z->animTable[z->anim].start + 5) {
            z->anim = 3;
            z->animFrame = z->animTable[z->anim].start;
            z->flags.w &= ~ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
        }

        return;
    }

    if (ZakoAI_Type16_CheckHit_8013E058(z) != 0) {
        return;
    }

    switch (z->state) {
    case ZAKO_T16_STATE_WAIT:
        z->size = 0;

        if (Obj_Countdown_800558AC(z, -1) == 0 && Player_WithinXZ_80057114(z->homeX, z->homeZ, z->searchRadius) != 0) {
            z->state = ZAKO_T16_STATE_DROP;
            z->anim = 1;
            z->animFrame = z->animTable[z->anim].start + 15;
            ZakoAI_Type16_PlaceNearPlayer_8013DD94(z);
            ZakoAI_Type16_BurstEffect_8013DC70(z->posX, z->posY, z->posZ);
            Zako_EnableCollision_80051DEC(z);
            z->size = 5;
        }
        break;
    case ZAKO_T16_STATE_DROP:
        Zako_TurnToPlayer_8005698C(z);
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);
        ground = Zako_GetGroundY_80056C78(z, 0, 0, 0);
        z->velY += 14;
        z->posY += z->velY;
        if (z->posY >= ground) {
            z->posY = ground;
            Obj_PlaySE_80055424(z, 0xB4);

            if (ZakoAI_Type16_CheckAttack_8013DBF4(z) == 0) {
                z->state = ZAKO_T16_STATE_IDLE_PAUSE;
                Obj_Countdown_800558AC(z, 0x1E);
            }
        }
        break;
    case ZAKO_T16_STATE_PLAY_ANIM:
        if (z->anim == 4) {
            if (z->animFrame == z->animTable[z->anim].start + 14) {
                Obj_PlaySE_80055424(z, 0x68);
            }

            if (z->animFrame >= z->animTable[z->anim].end - 0x17) {
                z->anim = 5;
                z->animFrame = z->animTable[z->anim].start;
                Obj_PlaySE_80055424(z, 0xB4);
            }
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            switch (z->anim) {
            case 5:
                z->state = ZAKO_T16_STATE_THROW;
                z->anim = 6;
                z->animFrame = z->animTable[z->anim].start;
                Obj_Countdown_800558AC(z, 0x3C);
                z->unk8F = 0;
                break;
            case 7:
                z->state = ZAKO_T16_STATE_FLEE;
                z->anim = 0;
                z->animFrame = z->animTable[z->anim].start;
                Obj_Countdown_800558AC(z, 0x2D);
                break;
            }
        }
        break;
    case ZAKO_T16_STATE_THROW:
        ZakoAI_Type16_EndThrowOnContact_8013DE4C(z);

        if (z->countdown % 10 == 0 && !((z->flags.w >> 2) & 1)) {
            ZakoAI_Type16_ThrowShot_8013DE84(z);
        }

        Zako_TurnToPlayer_8005698C(z);

        if (z->unk8F >= 3) {
            if (z->animFrame < z->animTable[z->anim].end) {
                break;
            }

            z->state = ZAKO_T16_STATE_PLAY_ANIM;
            z->anim = 7;
            z->animFrame = z->animTable[z->anim].start;
        }

        Obj_Countdown_800558AC(z, -1);
        break;
    case ZAKO_T16_STATE_FLEE:
        if (Zako_FleePlayer_80055C9C(z, 0x32) != 0) {
            Zako_WalkSnap_80055480(z);
            ZakoAI_Type16_StepSE_8013E004(z);
        } else {
            z->state = ZAKO_T16_STATE_JUMP_HOME;
            z->anim = 1;
            z->animFrame = z->animTable[z->anim].start;
            Obj_TurnToward_8005687C(z, z->homeX - z->posX, z->homeZ - z->posZ, 0, 0x1000);
            z->velY = z->areaRadius * -7 / 100;
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T16_STATE_IDLE_ANIM;
            z->anim = 9;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T16_STATE_JUMP_HOME:
        if (z->countdown != 0) {
            z->countdown--;
        }

        if (z->animFrame >= z->animTable[z->anim].start + 15) {
            Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);

            if (z->turnLeft == 0) {
                z->velY += 7;
                Obj_ApplyVelocity_80055510(z);
                ground = Zako_GetGroundY_80056C78(z, 0, 0, 0);
                if (z->posY >= ground) {
                    z->posY = ground;
                    z->velZ = 0;
                    z->velY = 0;
                    z->velX = 0;
                    z->state = ZAKO_T16_STATE_FLEE;
                    z->anim = 0;
                    z->animFrame = z->animTable[z->anim].start;
                    Obj_PlaySE_80055424(z, 0xB4);
                }
            }
        }
        break;
    case ZAKO_T16_STATE_IDLE_ANIM:
        Zako_TurnToPlayer_8005698C(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            next = z->anim + 1;
            if (next >= 15) {
                z->state = ZAKO_T16_STATE_LEAP_UP;
                z->anim = 4;
                z->animFrame = z->animTable[z->anim].start;
                Zako_DisableCollision_80051E54(z);
            } else {
                z->anim = next;
                z->animFrame = z->animTable[z->anim].start;

                if (next == 10 || next == 13) {
                    z->state = ZAKO_T16_STATE_IDLE_PAUSE;
                    Obj_Countdown_800558AC(z, 0x1E);
                }
            }
        }
        break;
    case ZAKO_T16_STATE_IDLE_PAUSE:
        Zako_TurnToPlayer_8005698C(z);

        if (ZakoAI_Type16_CheckAttack_8013DBF4(z) == 0 && Obj_Countdown_800558AC(z, -1) == 0 && z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T16_STATE_IDLE_ANIM;
            z->anim++;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T16_STATE_LEAP_UP:
        if (z->animFrame >= z->animTable[z->anim].end - 0x17) {
            ZakoAI_Type16_BurstEffect_8013DC70(z->posX, z->posY, z->posZ);
            z->state = ZAKO_T16_STATE_WAIT;
            Obj_Countdown_800558AC(z, 0x3C);
        }
        break;
    case ZAKO_T16_STATE_HURT:
        floorY = Zako_GetGroundY_80056C78(z, 0, 0, 0);
        z->posY += z->velY;
        z->velY += 14;

        if (floorY - 0x96 < z->posY) {
            z->posY = floorY - 0x96;
        }

        if (z->countdown >= 0x39) {
            ZakoAI_Type16_BurstEffect_8013DC70(z->posX, floorY - (0x3C - z->countdown) * 100, z->posZ);
        }

        if (z->countdown < 20 && !(z->countdown & 1)) {
            z->size = 0;
        } else {
            z->size = 15;
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T16_STATE_WAIT;
            Obj_Countdown_800558AC(z, 0x3C);
            Zako_SetTypeModel_80052058(z, 0x16);
            Zako_SetAnimSet_80052154(z, 0x16);
            z->rotX = 0;
            z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
        }
        break;
    }
}

// ---- Zako type 0x2F -------------------------------------------------------

void ZakoAI_Type2F_PlaySENear_8013E9EC(Zako *z, s32 se) {
    if (Player_WithinXZ_80057114(z->posX, z->posZ, 0xA00) != 0) {
        Obj_PlaySE_80055424(z, se);
    }
}

void ZakoAI_Type2F_Update_8013EA38(Zako *z) {
    SVECTOR pos;
    s32 ground;
    s32 i;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->attack = 0x201;
        z->collFlags = -0x7DFE;
        z->height = 1;
        z->radius = 1;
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
        // Called through a cast where the bytes need it: calls that pass s16 where it takes s32; calls that pass s32 where it takes s16.
        ((s32 (*)(Zako *, s32, s16, s16, s16, s32, s32))Zako_AddHitSphereNear_80058240)(z, 100, z->posX, z->posY, z->posZ, z->attack, z->collFlags);
        Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&pos, D_8013F7E8_type2FFlameEffect, 0);
        Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&pos, D_8013F7E8_type2FFlameEffect, 0);

        if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 7) == 0) {
            Effect_SpawnFrom_8006974C(0xC9, (Vec3s *)&pos, D_8013F7E8_type2FFlameEffect, 0);
        }
    }

    if (z->countdown == 0) {
        if ((ground = Zako_GetGroundY_80056C78(z, 0, 0, 0)) < z->posY) {
            pos.vx = z->posX;
            pos.vy = ground;
            pos.vz = z->posZ;
            Effect_SpawnRings_800702E4(&pos, &D_8013F6A0_type2FRingEffect, 1, 0, 0);
            Effect_SpawnRings_800702E4(&pos, (RingEffect *)D_800B1FFC_explosionDisc, 1, 0, 0);

            for (i = 0; i < 16; i++) {
                Effect_SpawnFrom_8006974C(0xCA, (Vec3s *)&pos, D_8013F7E8_type2FFlameEffect, 0);
            }

            Zako_PlaceRandomAroundHome_80056D00(z, z->areaRadius);
            z->velZ = 0;
            z->velX = 0;
            z->posY = z->homeY;
            z->velY = -0x78 - (s32)((((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 8) * 5U) >> 5);
            Obj_Countdown_800558AC(z, 0x1E);
            ZakoAI_Type2F_PlaySENear_8013E9EC(z, 0x94);
            ZakoAI_Type2F_PlaySENear_8013E9EC(z, 0x43);
        }
    } else {
        z->countdown--;
    }
}

// ---- Zako type 0x14 -------------------------------------------------------

void ZakoAI_Type14_AddBodyHitSphere_8013ED30(Zako *z, s16 px, s16 py, s16 pz) {
    SVECTOR pos;

    pos.vx = px;
    pos.vy = py;
    pos.vz = pz;
    Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&pos);
    Zako_AddHitSphereNear_80058240(z, (z->radius + 0x32), pos.vx, pos.vy, pos.vz, z->attack, z->collFlags);
}

s32 ZakoAI_Type14_ExplosionStep_8013ED9C(Zako *actor, s32 frames, s32 frame) {
    Vec3u pos;

    if (frame == 2) {
        Obj_PlaySE_80055424(actor, 0x79);
    }

    pos.x = actor->rootTrans[0];
    pos.y = actor->rootTrans[1];
    pos.z = actor->rootTrans[2];
    Zako_AddHitSphereNear_80058240(actor, (frame * 280 / frames), pos.x, pos.y, (s16) pos.z, actor->attack, actor->collFlags);
    return frame == frames;
}

// Called through a cast where the bytes need it: unprototyped calls (no argument conversions).
void ZakoAI_Type14_Init_8013EE80(Zako *obj) {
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

void ZakoAI_Type14_StartExplode_8013EEF0(Zako *z) {
    Vec3u pos;
    u16 frame;

    z->state = ZAKO_T14_STATE_EXPLODE;
    z->anim = 3;
    frame = z->animTable[3].start;
    z->kbMode = ZAKO_KB_NONE;
    z->flags.w &= ~ZAKO_FLAG_KB_DONE;
    z->flags.w &= ~ZAKO_FLAG_HITTABLE;
    z->unk8F = 0;
    z->animFrame = frame;
    Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);
    pos.x = z->posX;
    pos.y = z->posY;
    pos.z = z->posZ;
    Effect_SpawnGlow_8006EDD8((Bytes8 *)&pos, 0, 0x1B0, 0xC);
    pos.y -= 0x80;
    Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)D_800B1D08_ringTemplate1, 1, 0xC, 0);
}

void ZakoAI_Type14_Circle_8013EFE4(Zako *z) {
    s32 dist;
    s16 h;
    s16 speed;

    dist = Vec_Length_80046638(D_800EC2A0_player.posX - z->homeX, 0, D_800EC2A0_player.posZ - z->homeZ, z->homeX);
    h = z->areaRadius;
    if (h + 0x600 < dist) {
        speed = 8;
    } else if (dist < h) {
        speed = 0x20;
    } else {
        speed = ((0x600 - dist) / 64) + 8;
    }

    Zako_OrbitPoint_80056258(z, z->homeX, z->homeZ, z->areaRadius, speed);
}

// Orbits its home. During knockback, once velY > 0 (falling), it starts the explosion: anim 3 plays to its end, then a hit sphere grows over 8 frames, then it removes itself and drops its items.
void ZakoAI_Type14_Update_8013F08C(Zako *z) {
    u16 end;

    if (((z->flags.w >> 3) & 1) == 0) {
        ((void (*)())ZakoAI_Type14_Init_8013EE80)();
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (((z->flags.w >> 2) & 1) == 0) {
        ZakoAI_Type14_AddBodyHitSphere_8013ED30(z, z->rootTrans[0], z->rootTrans[1], z->rootTrans[2]);
    }

    if (z->kbMode != ZAKO_KB_NONE) {
        if (z->velY > 0) {
            ZakoAI_Type14_StartExplode_8013EEF0(z);
        }

        return;
    }

    switch (z->state) {
    case ZAKO_T14_STATE_CIRCLE:
        ZakoAI_Type14_Circle_8013EFE4(z);
        return;
    case ZAKO_T14_STATE_EXPLODE:
        end = z->animTable[z->anim].end;
        if (z->animFrame == end) {
            z->unk8F = z->unk8F + 1;
            z->animFrame = end - 1;

            if (ZakoAI_Type14_ExplosionStep_8013ED9C(z, 8, z->unk8F) != 0) {
                Zako_Kill_80051EB8(z, 1);
                Zako_DropItems_8005218C(z);
            }
        }

        return;
    }
}

// ---- Mechanisms -----------------------------------------------------------

// Unreferenced: no handler table in this overlay or in main points here.
// Its own states, from the code only (never run): the init's unkA picks the start; the update breaks it on a contact
// whose code has (contact & 0x700) == 0x700 (contact not negative), only while armed.
#define BREAKONHIT_ARMED 0              // waits for that contact (the init's start when unkA is 0)
#define BREAKONHIT_BROKEN 1             // collision off and, with a model, the model hidden (the init's start when
                                        // unkA is not 0; the update also vibrates the pad and, with a model, breaks it
                                        // into debris and shakes the camera small)
s32 Mechanism_BreakOnHitInit_8013F1D8(Mechanism *e) {
    RoomObj *obj;
    s16 idx;

    obj = &D_800EC410_game.roomObjs[e->roomObj];

    if (e->unkA == 0) {
        e->state = BREAKONHIT_ARMED;
        e->unkA = 0;
    } else {
        e->state = BREAKONHIT_BROKEN;
        idx = obj->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].areaMask = 0;
        }

        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    }

    e->unk6 = 0;
    return 0;
}

// Mechanism fields as Mechanism_BreakOnHitUpdate_8013F264 uses them:
//   state: BREAKONHIT_*
s32 Mechanism_BreakOnHitUpdate_8013F264(Mechanism *g) {
    RoomObj *obj;
    s16 idx;

    obj = D_800EC410_game.roomObjs + g->roomObj;
    if (g->state == BREAKONHIT_ARMED && obj->contact >= 0 && (obj->contact & 0x700) == 0x700) {
        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        g->state = BREAKONHIT_BROKEN;
        Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 3, g);
        idx = obj->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].areaMask = 0;
            Effect_Break_8006AAC0(obj, obj->model, 1);
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_SlideXInit_8013F330 uses them:
//   state: 0 waiting, 1 sliding, 2 done
//   unk8 (watchEntry): spawn entry whose TOUCHSWITCH_HIT starts the slide (room 0x27, the only room that places it:
//   its TouchSwitch entry 0, load printout)
//   unkA (scale): x per unit of the slide counter
//   unkC (step): slide counter increase per frame
//   unkE (limit): slide counter end value
s32 Mechanism_SlideXInit_8013F330(Mechanism *g) {
    RoomObj *obj;
    Mechanism *trigger;
    s32 idx;
    u16 x;

    obj = &D_800EC410_game.roomObjs[g->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    trigger = &D_800EC410_game.mechanisms[g->unk8];
    if (trigger->state == TOUCHSWITCH_UNHIT) {
        g->state = SLIDEX_WAIT;
        g->unk6 = 0;
        obj->baseX = obj->x;
    } else {
        g->unk6 = 0;
        g->state = SLIDEX_DONE;
        x = obj->x + (g->unkA * g->unkE);
        idx = obj->model;
        obj->x = x;

        if (idx >= 0) {
            D_800B4E24_roomModels[idx].posX = x;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_SlideXUpdate_8013F400 uses them:
//   unk8 (watchEntry): spawn entry whose TOUCHSWITCH_HIT starts the slide (room 0x27, the only room that places it:
//   its TouchSwitch entry 0, load printout)
//   unkA (scale)
//   unkC (step)
//   unkE (limit)
s32 Mechanism_SlideXUpdate_8013F400(Mechanism *g) {
    RoomObj *obj;
    Mechanism *trigger;
    s16 x;

    obj = &D_800EC410_game.roomObjs[g->roomObj];

    switch (g->state) {
    case SLIDEX_WAIT:
        trigger = &D_800EC410_game.mechanisms[g->unk8];
        if (trigger->state == TOUCHSWITCH_HIT) {
            g->state = SLIDEX_SLIDE;
            g->unk6 = 0;
        }
        break;
    case SLIDEX_SLIDE:
        if (g->unk6 % (g->unkE / 4) == 0) {
            Sound_PlaySE_800878D0(0xAE);
        }

        g->unk6 += g->unkC;
        if (g->unkE < g->unk6) {
            g->state = SLIDEX_DONE;
            g->unk6 = g->unkE;
        }

        x = obj->baseX + (u16)g->unkA * (u16)g->unk6;
        obj->x = x;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].posX = x;
        }
        break;
    case SLIDEX_DONE:
        break;
    }

    return 0;
}

// Unreferenced: no handler table in this overlay or in main points here.
// Its own states, from the code only (never run; the 1 it tests and the 5 it writes are other entries' values and keep
// their numbers):
#define ANDGATE_WAIT 0                  // until both watched entries read 1
#define ANDGATE_FIRED 1                 // the target written 5, then nothing (also the init's state with unk14 set)
// Mechanism fields as Mechanism_AndGateInit_8013F574 uses them:
//   state: 0 waiting, 1 fired
//   unk8 (target): spawn entry set to state 5 when it fires
//   unk14: nonzero: starts in state 1 with the target already set to 5 (where the value comes from is unverified)
s32 Mechanism_AndGateInit_8013F574(Mechanism *g) {
    Mechanism *e = g;
    Mechanism *p;

    if (e->unk14 == 0) {
        e->state = ANDGATE_WAIT;
        e->unk14 = 0;
    } else {
        e->state = ANDGATE_FIRED;
        p = &D_800EC410_game.mechanisms[e->unk8];
        p->state = 5;
    }

    e->unk6 = 0;
    return 0;
}

// Mechanism fields as Mechanism_AndGateUpdate_8013F5D4 uses them:
//   state: 0 waiting, 1 fired
//   unk8 (target): spawn entry set to state 5 when it fires
//   unkA (watchEntry): first spawn entry that must be in state 1
//   unkC (watchEntry2): second spawn entry that must be in state 1
s32 Mechanism_AndGateUpdate_8013F5D4(Mechanism *g) {
    u8 *entries;
    Mechanism *p;
    s32 stateA;
    s32 stateB;

    if (g->state == ANDGATE_WAIT) {
        entries = (u8 *)D_800EC410_game.mechanisms;
        p = (Mechanism *)(entries + g->unkA * 24);
        stateA = p->state;
        if (stateA == 1) {
            p = (Mechanism *)(entries + g->unkC * 24);
            stateB = p->state;
            if (stateB == stateA) {
                p = (Mechanism *)(entries + g->unk8 * 24);
                p->state = 5;
                g->state = stateB;
            }
        }
    }

    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x25 (D_800AF948_mechanismTables).
MechanismHandler D_8013F830[] = {
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x26 (D_800AF948_mechanismTables).
MechanismHandler D_8013F848[] = {
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, (s32 (*)(Mechanism *))HazardSphere_Update_800936D0, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};
