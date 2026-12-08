// monkey_hot_springs.c: Monkey Hot Springs' room code: its enemies and mechanisms, 0x8013D000-0x80141008,
// ZakoAI_Type09_HitEffect_8013D000 .. Mechanism_RandomSEUpdate_80140F94 in address order (57 functions). One of
// the developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs
// to the end of the overlay's code, where the data begins. Every object starts 16-aligned
// here, so only 8 of its function starts could begin an object unseen (16-aligned, no padding before them); the
// rodata order ties 2 of them to the functions before it and the other 6 show nothing either way, so it is one file
// as far as the layout shows. The file name is ours: no string in the overlay names a source file. One setting
// builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_SquareRoot0
#include "ctx.h"
#include "zako.h"
#include "player.h"
#include "game.h"
#include "zakoshots.h"
#include "roomobj.h"
#include "roommodel.h"
#include "collision.h"
#include "effect.h"
#include "sound.h"
#include "pad.h"
#include "camera.h"
#include "matrix.h"
#include "libgte.h"
#include "libc.h"

// Declared as returning u32 and taking a as s32 (Sony's declaration in libgte.h: s32 SquareRoot0(s32 a)): the shipped
// code in this file needs it.
extern u32 SquareRoot0(s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
ChunkParams D_80141164_type09CrashChunks[] = {
    { 10, 31, 25, 126, 0x20B7, 45, 538968192 }, { 10, 31, 25, 189, 0x2177, 44, 538968096 },
};
ChunkParams D_80141158_type09HitChunks[] = { { 8, 5, 12, 25, 0x2177, 44, 538968096 } };
s16 D_80141100[] = {
    30, 18640, 3855, 48, 10, 43, 37, 96, 96, 70, 39, 4, 19, 8, 4, 12, 18, 8, 4, 9, 128, 64, 48, 24, 128, 64, 1, 4,
    35, 8, 10, 14, 2, 4, 24, 4096, 3891, 4096, 3, 4,
};
s16 D_801410B0[] = {
    30, 14544, 3855, 48, 10, 43, 37, 128, 128, 80, 39, 8, 19, 8, 4, 12, 18, 8, 4, 9, 128, 64, 48, 24, 128, 64, 1,
    4, 35, 12, 12, 14, 2, 4, 24, 4096, 3891, 4096, 3, 4,
};
s16 *D_80141150_type09HeadStarEffect[2] = { D_801410B0, D_80141100 };
RingEffect D_8014117C_type38LandRings = {
    { 0 }, -10, 0, 0, 16, 20, 0, 91, 0x7CAC, 40, 120, 31, 23, 15780000, { 0 }, 1183756, 0, 40, 60, 12, 0, 0, 0, 0,
    0,
};
extern ShotModel D_80141380_type26ShotModel[];
extern ZakoType26Shot D_801412E0_type26Shots[];

#define RND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

// ---- Zako type 0x09 -------------------------------------------------------

void ZakoAI_Type09_HitEffect_8013D000(Zako *e, s32 dx, s32 dy, s32 dz) {
    SVECTOR pos;
    SVECTOR dir;
    s32 i;

    pos.vx = e->posX + dx;
    pos.vy = e->posY + dy;
    pos.vz = e->posZ + dz;
    Effect_Spawn_80069918(EFFECT_FLASH_YELLOW_2, &pos);

    for (i = 0; i < 3; i++) {
        dir.vx = ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 4) & 0xFF0;
        dir.vy = ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 4) & 0xFF0;
        dir.vz = ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 4) & 0xFF0;
        Effect_SpawnRings_800702E4(&pos, (RingEffect *)D_800B1D08_ringTemplate1, 1, i * 2, &dir);
    }
}

s32 ZakoAI_Type09_CheckHit_8013D100(Zako *o) {
    if ((o->contact >> 28) != CONTACT_HIT_BY_ATTACK) {
        return 0;
    }

    o->state = ZAKO_T09_STATE_KNOCKED_BACK;
    o->anim = 6;
    o->animFrame = o->animTable[6].start;
    o->velY = -0x78;
    o->flags.w &= ~0x10000;
    o->unkA8 = 0xF0;
    o->orbitAngle = Math_AngleXZ_80046360(o->posX - D_800EC2A0_player.posX, o->posZ - D_800EC2A0_player.posZ) % 0x1000;
    o->heading = (o->orbitAngle + 0x800) % 0x1000;
    o->dir.vx = rcos(o->heading);
    o->dir.vz = rsin(o->heading);
    o->turnLeft = 0;
    ZakoAI_Type09_HitEffect_8013D000(o, 0, -200, 0);
    Obj_PlaySE_80055424(o, 0xB4);
    Sound_PlaySE_800878D0(0x5F);
    Sound_PlaySE_800878D0(0x15);
    return 1;
}

int ZakoAI_Type09_GroundStepAhead_8013D230(Zako *actor)
{
    int x = (rcos(actor->orbitAngle) * 200) >> 12;
    int z = (rsin(actor->orbitAngle) * 200) >> 12;
    short height = Zako_GetGroundY_80056C78(actor, actor->velX + x, 0, actor->velZ + z);
    if (abs(actor->homeY - height) > 200) {
        actor->velX = 0;
        actor->velZ = 0;
        return 1;
    }

    return 0;
}

// declared void, but GroundStepAhead's v0 passes through and SpinSlide tests it
// Called through a cast where the bytes need it: calls that pass s32 where it takes s16; calls that read an s32
// return value.
void ZakoAI_Type09_Slide_8013D2FC(Zako *z, s16 ramp, s32 reverse) {
    Zako_StepSpeedRamp_80056DE4(z, 0, 0, ramp);
    z->velX = (rcos(z->orbitAngle) * (((u16)z->unkA8 << 0x10) >> 0x13)) >> 0xC;
    z->velZ = (rsin(z->orbitAngle) * (((u16)z->unkA8 << 0x10) >> 0x13)) >> 0xC;

    if (reverse != 0) {
        z->velX = z->velX * -1;
        z->velZ = z->velZ * -1;
    }

    ZakoAI_Type09_GroundStepAhead_8013D230(z);
}

s32 ZakoAI_Type09_SpinSlide_8013D3B4(Zako *z) {
    s32 blocked;
    s32 newHeading;
    s32 target;
    s32 diff;

    if ((z->flags.h[1] & 1) == 0) {
        blocked = (((s32 (*)(Zako *, s32, s32))ZakoAI_Type09_Slide_8013D2FC)(z, -1, 0) != 0) * 2;
    } else {
        blocked = 1;
        z->velX = 0;
        z->velZ = 0;
    }

    if (Zako_IsOutsideArea_80055390(z, 0) != 0) {
        blocked = 1;
    }

    if (blocked == 0) {
        Obj_ApplyVelocity_80055510(z);
    }

    newHeading = (z->heading + 0x16) % 0x1000;
    target = z->orbitAngle - 0x1000;
    diff = newHeading - target;
    if ((((diff + 0x800) % 0x1000) - 0x2AA) >= 0xAACU) {
        z->heading = newHeading;
        z->dir.vx = rcos((s16) newHeading);
        z->dir.vz = rsin(z->heading);
    }

    return blocked;
}

void ZakoAI_Type09_Skid_8013D4B8(Zako *z) {
    if (!(z->flags.h[1] & 1)) {
        if (z->anim == 0x10) {
            ZakoAI_Type09_Slide_8013D2FC(z, -5, 0);
        } else {
            ZakoAI_Type09_Slide_8013D2FC(z, -0xA, 1);
        }

        Obj_ApplyVelocity_80055510(z);
    }
}

s32 ZakoAI_Type09_PlayerOutOfRange_8013D520(Zako *z) {
    s32 dx;
    s32 dz;
    s32 r;

    dx = D_800EC2A0_player.posX - z->homeX;
    dz = D_800EC2A0_player.posZ - z->homeZ;
    r = z->searchRadius + 0xC8;
    return (r * r) < ((dx * dx) + (dz * dz));
}

void ZakoAI_Type09_CheckReturnHome_8013D578(Zako *z) {
    if (ZakoAI_Type09_PlayerOutOfRange_8013D520(z) != 0) {
        z->state = ZAKO_T09_STATE_RETURN_HOME;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
    }
}

void ZakoAI_Type09_SlideUntilCrash_8013D5BC(Zako *e) {
    SVECTOR pos;
    SVECTOR p2;
    s32 i;

    if (ZakoAI_Type09_SpinSlide_8013D3B4(e) == 0) {
        return;
    }

    e->radius = 1;
    pos.vx = e->posX;
    pos.vy = e->posY - e->height / 2;
    pos.vz = e->posZ;
    Zako_AddHitSphereAttack800_8005838C(PTOI(s32, e), (Vec3s *)&pos, 0x12C, 0x204);
    Zako_ShakeCamera_800553EC(e, (void *)CAMERA_SHAKE_LARGE);
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xF0, 5);
    Sound_PlaySE_800878D0(0x80);
    Sound_PlaySE_800878D0(0x79);

    for (i = 0; i < 0x20; i++) {
        p2.vx = pos.vx + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)) >> 8) - 0x80) * 2;
        p2.vy = pos.vy + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)) >> 8) - 0x80);
        p2.vz = pos.vz + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)) >> 8) - 0x80) * 2;
        Effect_Spawn_80069918(EFFECT_PUFF_LARGE, &p2);
    }

    Effect_SpawnRings_800702E4(&pos, (RingEffect *)D_800B1DB0_ringTemplate3, 1, 0, (SVECTOR *)&e->dir.vx);
    Effect_SpawnChunks_80070310(&pos, D_80141164_type09CrashChunks);
    Effect_SpawnChunks_80070310(&pos, &D_80141164_type09CrashChunks[1]);
    e->state = ZAKO_T09_STATE_CRASHED;
    e->anim = 8;
    e->animFrame = e->animTable[8].start;
    e->unkA8 = 0x118;
    e->flags.w &= ~0x10000;
    e->velZ = 0;
    e->velY = 0;
    e->velX = 0;
}

void ZakoAI_Type09_MouthPuff_8013D7AC(Zako *o, SVECTOR *pos) {
    SVECTOR v;
    s32 n;
    s16 t;

    if (o->anim == 2) {
        n = 15;
    } else if (o->anim == 4) {
        n = 60;
    } else {
        n = 30;
    }

    if (D_800EC410_game.frame % n < 5) {
        D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
        t = pos->vx + ((o->dir.vx * 75) >> 11) - 10;
        v.vx = t + (((u32)(D_800AE9D2_rand2 >> 8) * 5) >> 6);
        D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
        v.vy = (((u32)(D_800AE9D2_rand2 >> 8) * 5) >> 6) + 40 + pos->vy;
        D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
        t = pos->vz + ((o->dir.vz * 75) >> 11) - 10;
        v.vz = t + (((u32)(D_800AE9D2_rand2 >> 8) * 5) >> 6);
        Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &v);
    }
}

void ZakoAI_Type09_SelectModel_8013D904(Zako *e) {
    s32 anim;

    if (e->anim == 4) {
        anim = 0x9D;
    } else if ((e->anim == 0xA) && ((D_800EC410_game.frame % 6) < 3) &&
               ((*(u16 *)((u8 *)e->animTable + e->anim * 4) + 0x14) < e->animFrame)) {
        anim = 0x9D;
    } else if ((e->anim == 6) || (e->anim == 0xC) || (e->anim == 8)) {
        anim = 0x9E;
    } else {
        anim = 9;
    }

    if (anim != e->unkDD) {
        Zako_SetTypeModel_80052058(e, anim);
        e->unkDD = anim;
    }
}

void ZakoAI_Type09_FinishOrRewindToAnim_8013D9EC(Zako *z, s32 nextAnim) {
    s32 len = z->animTable[z->anim].end - z->animTable[z->anim].start;
    s32 cur = z->animFrame;
    s32 elapsed = cur - z->animTable[z->anim].start;

    if (len / 2 < elapsed) {
        z->animFrame = cur + 2;
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->anim = nextAnim;
            z->animFrame = z->animTable[z->anim].start;
        }
    } else if (z->animTable[z->anim].start >= cur - 3) {
        z->anim = nextAnim;
        z->animFrame = z->animTable[z->anim].start;
    } else {
        z->animFrame = cur - 3;
    }
}

s32 ZakoAI_Type09_CheckAttack_8013DA9C(Zako *z) {
    if (Zako_SeesPlayer_800567D8(z, 0x5A, 0xB50, 0x300) != 0) {
        z->state = ZAKO_T09_STATE_ATTACK;

        if (z->animFrame == z->animTable[z->anim].end) {
            z->anim = 3;
            z->animFrame = z->animTable[3].start;
        }

        z->turnLeft = 0;
        Obj_PlaySE_80055424(z, 0xB4);
        return 1;
    }

    return 0;
}

void ZakoAI_Type09_Knockback_8013DB2C(Zako *z) {
    SVECTOR pos;
    SVECTOR v;
    s32 x;
    s32 y;
    s32 limit;
    s32 dz;
    s32 dx;
    s32 vz;
    s32 vx;

    Zako_StepSpeedRamp_80056DE4(z, 0, 0, -1);
    vx = (rcos(z->orbitAngle) * (z->unkA8 >> 3)) >> 12;
    vz = (rsin(z->orbitAngle) * (z->unkA8 >> 3)) >> 12;
    x = z->posX + vx;
    dx = x - z->homeX;
    dz = (z->posZ + vz) - z->homeZ;
    if (((dx * dx) + (dz * dz)) < (z->areaRadius * z->areaRadius)) {
        z->posX = x;
        z->posZ = z->posZ + vz;
        memset(&v, 0, 8);
        v.vx = z->posX;
        v.vy = z->posY;
        v.vz = z->posZ;
        pos = v;
        Effect_Spawn_80069918(9, &pos);
    }

    limit = z->homeY;
    y = z->posY + (z->velY >> 3);
    z->posY = y;
    z->velY = z->velY + 0xE;

    if (limit < y) {
        z->unkA8 = 0x140;
        z->posY = limit;
        z->velZ = 0;
        z->velY = 0;
        z->velX = 0;
        z->state = ZAKO_T09_STATE_SLIDE;
        z->flags.w = z->flags.w & 0xFFFEFFFF;
        Obj_PlaySE_80055424(z, 0x2B);

        if (z->anim != 7) {
            z->anim = 7;
            z->animFrame = *(u16 *)((u8 *)z->animTable + z->anim * 4);
        }
    }
}

void ZakoAI_Type09_FootstepShake_8013DD04(Zako *z, s32 frameA, s32 frameB) {
    s32 frame;

    frame = z->animFrame - z->animTable[z->anim].start;
    if ((frame == frameA) || (frame == frameB)) {
        Obj_PlaySE_80055424(z, 0x43);
        Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
    }
}

void ZakoAI_Type09_Init_8013DD5C(Zako *obj) {
    obj->turnSpeed = 0x16;
    obj->attack = 1;
    obj->collFlags = -0x3DFD;
    obj->size = 7;
    obj->radius = 0x118;
    obj->life = 3;
    obj->shadowSize = 400;
    obj->unkDD = 0xFF;
    obj->height = 400;
    obj->velZ = 0;
    obj->velY = 0;
    obj->velX = 0;
    obj->heading = 0;
    obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
    obj->dir.vx = rcos(0);
    obj->dir.vz = rsin(obj->heading);

    if (obj->pathLen != 0) {
        Zako_WarpToPathPoint_80058658(PTOI(int, obj), 0);
        Zako_FacePathPoint_8005868C(obj, 1);
    }

    obj->flags.w |= ZAKO_FLAG_HAS_ATTACH;
    obj->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(obj, 9, 0));
    obj->loopSE = -1;
    obj->anim = 4;
    obj->animFrame = obj->animTable[4].start;
}

// Lead, not proof: room 0x23's letter (message 28, PAL .bin 0x2A62AA / 0x2A62DE) says an ice column breaks if
// something heavy is launched into it. Room 0x23 has three type 0x09 (zako slots 0-2, seen in game); its
// five Breakables (objects 0x12-0x16, 0x400 tall) have unk8[0] = 1, so only contact codes (& 0xFF00) == 0x800
// break them, and the crash sphere of ZakoAI_Type09_SlideUntilCrash_8013D5BC (Zako_AddHitSphereAttack800_8005838C) is attack 0x800.
// It waits with a loop SE (0x70B3) until Spike is inside its area box, then chases him; state 5 swings a hit sphere ahead of it on anim 3 frames 24 and 37. A hit puts it into knockback (state 6), then SlideUntilCrash (state 7) until the ground 200 units ahead differs from homeY by more than 200 (a step up or a drop) or it leaves its area. Nothing in this overlay sets state 12, so 12, 13 and 17 (a 120-frame down time that resets life to 3) are not reached from here. In the punch state, a kind-6 contact on frames 25 and 38 (outside player states 0x1D0-0x210) spawns chunks, effect 0x112 and rings at D_800B4E48_playerBodyPoint.
void ZakoAI_Type09_Update_8013DE5C(Zako *z) {
    Vec3s v;
    s32 frame;
    s32 phase;

    if (((z->flags.w >> 3) & 1) == 0) {
        ZakoAI_Type09_Init_8013DD5C(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->anim == 2) {
        z->turnSpeed = 0x2D;
    } else {
        z->turnSpeed = 0x16;
    }

    ZakoAI_Type09_MouthPuff_8013D7AC(z, (SVECTOR *)z->attach0);

    switch (z->state) {
    case ZAKO_T09_STATE_WAIT:
        if (z->loopSE == -1) {
            z->loopSE = Sound_AddLoopEntry_8008850C(0x70B3, 0x1000, &z->posX);
        }

        if (Zako_IsSpikeInBoxXZ_80057084(z, (void *)z->areaRadius) != 0) {
            z->state = ZAKO_T09_STATE_WAKE;
            z->anim = 5;
            z->animFrame = z->animTable[z->anim].start;

            if (z->loopSE != -1) {
                Sound_FreeLoopSlot_800881F8(z->loopSE);
            }

            z->loopSE = -1;
            Obj_PlaySE_80055424(z, 0xB4);
        }
        break;
    case ZAKO_T09_STATE_WAKE:
        z->animFrame++;
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T09_STATE_WALK;
            z->anim = 0;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T09_STATE_WALK:
        ZakoAI_Type09_FootstepShake_8013DD04(z, 0x10, 0x38);
        Zako_ChasePlayer_80055C20(z, 5);
        Obj_ApplyVelocity_80055510(z);

        if (ZakoAI_Type09_CheckAttack_8013DA9C(z) == 0 && ZakoAI_Type09_CheckHit_8013D100(z) == 0 && z->animFrame >= z->animTable[z->anim].end) {
            if (Zako_IsSpikeInBoxXZ_80057084(z, (void *)0x600) != 0) {
                z->state = ZAKO_T09_STATE_RUN_WINDUP;
                z->anim = 15;
                z->animFrame = z->animTable[z->anim].start;
            }

            ZakoAI_Type09_CheckReturnHome_8013D578(z);
        }
        break;
    case ZAKO_T09_STATE_RUN_WINDUP:
        Zako_ChasePlayer_80055C20(z, 5);
        Obj_ApplyVelocity_80055510(z);

        if (ZakoAI_Type09_CheckAttack_8013DA9C(z) == 0 && ZakoAI_Type09_CheckHit_8013D100(z) == 0 && z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T09_STATE_RUN;
            z->anim = 2;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T09_STATE_RUN:
        ZakoAI_Type09_FootstepShake_8013DD04(z, 9, 0x10);
        Zako_ChasePlayer_80055C20(z, 0x1E);
        Obj_ApplyVelocity_80055510(z);
        ZakoAI_Type09_CheckAttack_8013DA9C(z);
        ZakoAI_Type09_CheckHit_8013D100(z);
        ZakoAI_Type09_CheckReturnHome_8013D578(z);
        break;
    case ZAKO_T09_STATE_ATTACK:
        Zako_TurnToPlayer_8005698C(z);

        if (ZakoAI_Type09_CheckHit_8013D100(z) == 0) {
            if (z->anim != 3) {
                ZakoAI_Type09_FinishOrRewindToAnim_8013D9EC(z, 3);
            } else {
                frame = z->animFrame - z->animTable[z->anim].start;
                if (frame == 20 || frame == 33) {
                    Obj_PlaySE_80055424(z, 0x6D);
                }

                if (frame == 24 || frame == 37) {
                    Zako_AddHitSphereNear_80058240(z, 200, z->posX + ((z->dir.vx * 125) >> 10), z->posY - z->height / 2,
                                  z->posZ + ((z->dir.vz * 125) >> 10), z->attack, z->collFlags);
                }

                if ((frame == 25 || frame == 38) && (z->contact >> 28) == CONTACT_ATTACK_LANDED && (D_800EC2FE_playerState < 0x1D0 || D_800EC2FE_playerState > 0x210)) {
                    Effect_SpawnChunks_80070310((SVECTOR *)D_800B4E48_playerBodyPoint, D_80141158_type09HitChunks);
                    Effect_Spawn_80069918(EFFECT_FLASH_BLUE, D_800B4E48_playerBodyPoint);
                    Effect_SpawnRings_800702E4((SVECTOR *)D_800B4E48_playerBodyPoint, (RingEffect *)D_800B1CB4_ringTemplates, 1, 0, &z->dir);
                }

                if (z->animFrame >= z->animTable[z->anim].end) {
                    z->state = ZAKO_T09_STATE_ATTACK_END;
                    z->anim = 1;
                    z->animFrame = z->animTable[z->anim].start;
                }
            }
        }
        break;
    case ZAKO_T09_STATE_ATTACK_END:
        if (ZakoAI_Type09_CheckHit_8013D100(z) == 0 && z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T09_STATE_WALK;
            z->anim = 0;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T09_STATE_KNOCKED_BACK:
        if (z->animFrame == z->animTable[z->anim].end && z->anim != 7) {
            z->anim = 7;
            z->animFrame = z->animTable[z->anim].start;
        }

        ZakoAI_Type09_Knockback_8013DB2C(z);
        break;
    case ZAKO_T09_STATE_SLIDE:
        ZakoAI_Type09_SlideUntilCrash_8013D5BC(z);
        break;
    case ZAKO_T09_STATE_CRASHED:
        ZakoAI_Type09_Skid_8013D4B8(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            z->radius = 0x118;
            z->state = ZAKO_T09_STATE_BLINK;
            z->anim = 10;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T09_STATE_BLINK:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T09_STATE_AFTER_BLINK;
            z->anim = 9;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T09_STATE_AFTER_BLINK:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T09_STATE_WALK;
            z->anim = 0;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T09_STATE_RETURN_HOME:
        if (z->anim == 0) {
            ZakoAI_Type09_FootstepShake_8013DD04(z, 0x10, 0x38);

            if (ZakoAI_Type09_PlayerOutOfRange_8013D520(z) == 0) {
                z->state = ZAKO_T09_STATE_RUN_WINDUP;
                z->anim = 15;
                z->animFrame = z->animTable[z->anim].start;
            } else {
                Zako_WalkToXZ_80055AC0(z, z->homeX, z->homeZ, 5);
            }
        } else {
            Zako_WalkToXZ_80055AC0(z, z->homeX, z->homeZ, 0x1E);
        }

        Obj_ApplyVelocity_80055510(z);

        if (Math_InSquareXZ_80056E9C(z->homeX - z->posX, z->homeZ - z->posZ, 200) != 0) {
            z->state = ZAKO_T09_STATE_AT_HOME;
        }

        ZakoAI_Type09_CheckHit_8013D100(z);
        break;
    case ZAKO_T09_STATE_AT_HOME:
        Obj_ApplyVelocity_80055510(z);
        ZakoAI_Type09_CheckHit_8013D100(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            if (ZakoAI_Type09_PlayerOutOfRange_8013D520(z) != 0) {
                z->state = ZAKO_T09_STATE_WAKE_REVERSED;
                z->anim = 5;
                z->animFrame = z->animTable[z->anim].start;
                z->animFrame = z->animTable[z->anim].end - 1;
            } else {
                z->state = ZAKO_T09_STATE_WALK;
                z->anim = 0;
                z->animFrame = z->animTable[z->anim].start;
            }
        }
        break;
    case ZAKO_T09_STATE_WAKE_REVERSED:
        z->animFrame -= 2;
        if (z->animFrame <= z->animTable[z->anim].start) {
            z->state = ZAKO_T09_STATE_WAIT;
            z->anim = 4;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case 12:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->radius = 0x118;
            z->state = 13;
            z->anim = 12;
            z->animFrame = z->animTable[z->anim].start;
            Obj_Countdown_800558AC(z, 0x78);
        }
        break;
    case 13:
        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = 17;
            z->anim = 13;
            z->animFrame = z->animTable[z->anim].start;
            z->life = 3;
            Obj_PlaySE_80055424(z, 0xB4);
        }
        break;
    case 17:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T09_STATE_BLINK;
            z->anim = 10;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    }

    ZakoAI_Type09_SelectModel_8013D904(z);

    if (z->anim == 12 || z->anim == 8) {
        phase = D_800EC410_game.frame & 3;
        v.x = z->posX + z->dir.vx / 16;
        v.y = z->posY - 0x1B8;
        v.z = z->posZ + z->dir.vz / 16;

        if (phase == 0) {
            Effect_SpawnFrom_8006974C(200, &v, D_80141150_type09HeadStarEffect, 0);
        } else if (phase == 2) {
            Effect_SpawnFrom_8006974C(201, &v, D_80141150_type09HeadStarEffect, 0);
        }
    }
}

// ---- Zako type 0x38 -------------------------------------------------------

void ZakoAI_Type38_Leap_8013E7B8(Zako *z) {
    s32 speed;

    z->velY = -(z->unkA8 + 7) * 11;

    if (z->unkA8 != 0) {
        speed = Vec_Length_80046638(D_800EC2A0_player.posX - z->posX, 0, D_800EC2A0_player.posZ - z->posZ) / 22;
    } else {
        speed = 0x11;
    }

    z->turnLeft = 0;
    z->unkDD = 0;
    z->flags.w = (z->flags.w | ZAKO_FLAG_BOUNCED) & ~ZAKO_FLAG_KB_WALL;
    z->velX = (z->dir.vx * speed) >> 12;
    z->velZ = (z->dir.vz * speed) >> 12;
    Obj_PlaySE_80055424(z, 0x68);
}

void ZakoAI_Type38_AddHitSphere_8013E8A4(Zako *z) {
    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xAA, z->posX, (z->rootTrans[1] - 0x78), z->posZ, 1, 0x202);
}

void ZakoAI_Type38_LandEffect_8013E8FC(Zako *z) {
    s16 pos[3];

    if (z->anim == 3) {
        if (z->animFrame == z->animTable[z->anim].start + 0x1F) {
            pos[0] = z->posX;
            pos[1] = Zako_GetGroundY_80056C78(z, 0, 0, 0);
            pos[2] = z->posZ;
            Effect_SpawnRings_800702E4((SVECTOR *)pos, &D_8014117C_type38LandRings, 1, 0, 0);
            Obj_PlaySE_80055424(z, 0x4B);
        }
    }
}

// Called through a cast where the bytes need it: unprototyped calls (no argument conversions).
s32 ZakoAI_Type38_OnGround_8013E998(Zako *z) {
    return ((z->animFrame - z->animTable[z->anim].start - 9) < 0x17U) ^ 1;
}

// declared void, but Player_WithinXZ's v0 passes through and Hop / SnapHome test it
// Called through a cast where the bytes need it: calls that read an s32 return value.
void ZakoAI_Type38_PlayerNearHome_8013E9C8(Zako *z) {
    Player_WithinXZ_80057114(z->homeX, z->homeZ, z->areaRadius);
}

s32 ZakoAI_Type38_AtHome_8013E9F8(Zako *z) {
    s32 dx;
    s32 dz;

    dx = z->homeX - z->posX;
    dz = z->homeZ - z->posZ;
    return ((dx * dx) + (dz * dz)) < 0x121;
}

void ZakoAI_Type38_SnapHome_8013EA34(Zako *z) {
    if (((s32 (*)(Zako *))ZakoAI_Type38_PlayerNearHome_8013E9C8)(z) == 0) {
        if (ZakoAI_Type38_AtHome_8013E9F8(z) != 0) {
            z->velZ = 0;
            z->velX = 0;
            z->posX = z->homeX;
            z->posZ = z->homeZ;
        }
    }
}

void ZakoAI_Type38_Hop_8013EA88(Zako *z) {
    if (ZakoAI_Type38_OnGround_8013E998(z) != 0) {
        if (((s32 (*)(Zako *))ZakoAI_Type38_PlayerNearHome_8013E9C8)(z) != 0) {
            Zako_TurnToPlayer_8005698C(z);
            z->unkA8 = 1;
        } else {
            Obj_TurnToward_8005687C(z, (z->homeX - z->posX), (z->homeZ - z->posZ), 0, z->turnSpeed);
            z->unkA8 = 0;

            if (ZakoAI_Type38_AtHome_8013E9F8(z) != 0) {
                z->state = ZAKO_T38_STATE_SINK;
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            }
        }

        if (z->animFrame == z->animTable[z->anim].start + 8) {
            ZakoAI_Type38_Leap_8013E7B8(z);
        }
    } else {
        z->velY = z->velY + z->unkA8;
        ZakoAI_Type38_SnapHome_8013EA34(z);

        if (z->unkDD == 0) {
            if (Zako_UpdateLeap_800572EC(z) != 0) {
                z->unkDD = 1;
            }
        }
    }

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T38_STATE_RETREAT;
        Obj_Countdown_800558AC(z, 0x1E);
        return;
    }

    ZakoAI_Type38_AddHitSphere_8013E8A4(z);
}

void ZakoAI_Type38_Flee_8013EBE8(Zako *z) {
    if (((int (*)())ZakoAI_Type38_OnGround_8013E998)() != 0) { // called without z: a0 still holds it
        Zako_RunFromPlayer_80056148(z, 0x11);
        return;
    }

    Zako_WalkSnap_80055480(z);
}

void ZakoAI_Type38_UpdateHeight_8013EC2C(Zako *z) {
    if ((z->flags.w >> 2) & 1) {
        z->height = 0xF0;
        return;
    }

    z->height = ((z->posY - z->rootTrans[1]) + 0x78) * 2;
}

void ZakoAI_Type38_CheckHit_8013EC6C(Zako *z) {
    if ((z->state != ZAKO_T38_STATE_BURIED) && ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK)) {
        z->prevAnim = 3;
        z->anim = 5;
        z->animFrame = z->animTable[5].start;
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
    }
}

void ZakoAI_Type38_Update_8013ECD4(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        z->turnSpeed = 0x5B;
        z->shadowSize = 0x64;
        z->radius = 0x64;
        z->collFlags = -0x4000;
        z->life = 0xC;
        z->weight = 7;
        z->size = 6;
        z->drops = 1;
        z->unkDD = 1;
        z->anim = 0;
        z->unkA8 = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->animFrame = z->animTable[0].start;
        Obj_Countdown_800558AC(z, RND() >> 9);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    ZakoAI_Type38_UpdateHeight_8013EC2C(z);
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
        ZakoAI_Type38_Hop_8013EA88(z);
        break;
    case ZAKO_T38_STATE_RETREAT:
        ZakoAI_Type38_Flee_8013EBE8(z);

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

    ZakoAI_Type38_LandEffect_8013E8FC(z);
    ZakoAI_Type38_CheckHit_8013EC6C(z);
}

// ---- Zako types 0x59-0x5E -------------------------------------------------

// Nothing is drawn for the zako itself here: unless flags bit 2 is set it only adds a hit sphere (radius 0x78) and draws a
// shadow, both circling it at 797 units with the angle taken from its anim frame.
// Shared by types 0x59 to 0x5E (from the code).
void ZakoAI_Type59to5E_Update_8013EFBC(Zako *obj) {
    VECTOR v;
    s32 a;
    s32 s;
    s32 c;
    s32 t;

    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 0x3C;
        obj->turnSpeed = 0x5B;
        obj->radius = 100;
        // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
        obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
        obj->attack = 0;
        obj->posY = obj->homeY - 0xD7;
        obj->flags.w |= ZAKO_FLAG_WIDE_CULL;
        obj->anim = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->animFrame = obj->animTable[0].start;
        // this handler also serves other types: only 0x59..0x5B set flags bit 19 and start mid-anim
        if ((u8)(obj->type - 0x59) < 3) {
            obj->flags.w |= ZAKO_FLAG_ORBIT_REV;
            obj->animFrame = (obj->animTable[obj->anim].start + obj->animTable[obj->anim].end) >> 1;
        } else {
            obj->flags.w &= ~ZAKO_FLAG_ORBIT_REV;
        }

        Obj_Countdown_800558AC(obj, 0);
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    if (obj->countdown != 0) {
        obj->countdown--;
    } else {
        Obj_Countdown_800558AC(obj, 0x16);

        if (Player_WithinXZ_80057114(obj->homeX, obj->homeZ, 0x800) != 0) {
            Obj_PlaySE_80055424(obj, 0x81);
        }
    }

    if ((obj->flags.w >> 19) & 1) {
        t = obj->animFrame - 2;
        if (t < obj->animTable[obj->anim].start) {
            s32 d = obj->animTable[obj->anim].start - t;
            s32 n = obj->animTable[obj->anim].end + 1;
            t = n - d;
        }

        obj->animFrame = t;
    }

    if (!((obj->flags.w >> 2) & 1)) {
        a = ((obj->animFrame - obj->animTable[obj->anim].start) << 12) / (obj->animTable[obj->anim].end - obj->animTable[obj->anim].start + 1);
        a = (a + 0x5FA) % 4096;
        s = (rcos(a) * 797) >> 12;
        c = (rsin(a) * 797) >> 12;
        Zako_AddHitSphereNear_80058240(obj, 0x78, obj->posX + s, obj->posY, obj->posZ + c, 1, 0x203);
        v.vx = obj->posX + s;
        v.vy = obj->posY;
        v.vz = obj->posZ + c;
        #ifdef APE_NATIVE
        Shadow_Draw_8001F624((s32 *)&v, Ground_GetHeight_80043420(v.vx, v.vy, v.vz), 100, *(s32 *)((uintptr_t)psx_scratchpad + 0x3FC));
        #else
        Shadow_Draw_8001F624((s32 *)&v, Ground_GetHeight_80043420(v.vx, v.vy, v.vz), 100, *(s32 *)0x1F8003FC);
        #endif
    }
}

// ---- Zako type 0x26 -------------------------------------------------------

void ZakoAI_Type26_LoadModelAtZako_8013F2EC(Zako *src, ShotModel *dst, void *asset) {
    Zako_SetTypeModel_80052058((Zako *)dst, PTOI(s32, asset));
    Zako_GetAnimTable_800520C8((Zako *)dst, PTOI(s32, asset));
    dst->animFrame = 0;
    dst->dir.pad = 3;
    dst->dir = src->dir;
    dst->posX = src->posX;
    dst->posY = src->posY;
    dst->posZ = src->posZ;
}

void ZakoAI_Type26_DrawShot_8013F38C(s32 idx, s32 scale) {
    VECTOR scaleVec;
    ShotModel *model;
    s32 s;

    model = &D_80141380_type26ShotModel[idx];
    if (Obj_IsOffscreen_80051430((VECTOR *)&model->posX, 0, 0) == 0) {
        s = scale << 8;
        scaleVec.vz = s;
        scaleVec.vy = s;
        scaleVec.vx = s;
        Matrix_FromDir_8001486C(&model->dir, model->boneMats);
        ScaleMatrix(model->boneMats, &scaleVec);
        Model_PoseBones_800157A0((SkinnedModel *)model, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)model);
        Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (SkinnedModel *)model);
    }
}

void ZakoAI_Type26_InitShots_8013F454(void *z) {
    s32 i;

    ZakoAI_Type26_LoadModelAtZako_8013F2EC(z, D_80141380_type26ShotModel, (void *)0x83);

    for (i = 7; i >= 0; i--) {
        D_801412E0_type26Shots[i].timer = 0;
    }
}

s32 ZakoAI_Type26_FindFreeShot_8013F49C(void) {
    s32 i;

    for (i = 7; i >= 0; i--) {
        if (D_801412E0_type26Shots[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type26_SpawnShot_8013F4D8(Zako *z, s32 height, s16 dist) {
    ZakoType26Shot *shot;
    s32 idx;
    s16 cosA;
    s16 sinA;

    idx = ZakoAI_Type26_FindFreeShot_8013F49C();
    if (idx != -1) {
        shot = &D_801412E0_type26Shots[idx];
        cosA = rcos(z->heading);
        sinA = rsin(z->heading);
        shot->x = z->posX + ((cosA * dist) >> 12);
        shot->y = z->posY - height;
        shot->z = z->posZ + ((sinA * dist) >> 12);
        shot->vx = cosA / 48;
        shot->vz = sinA / 48;
        shot->vy = -0x28;
        shot->timer = shot->timer + 1;
        shot->owner = z->slot;
        Obj_PlaySE_80055424(z, 0x77);
    }
}

s32 ZakoAI_Type26_ShotInGround_8013F618(ZakoType26Shot *shot) {
    return Ground_GetHeight_80043420(shot->x, shot->y, shot->z) < shot->y;
}

void ZakoAI_Type26_ShotTrail_8013F654(ZakoType26Shot *shot) {
    Vec3s pos;

    pos.x = shot->x;
    pos.y = shot->y;
    pos.z = shot->z;
    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &pos);
}

// D_800AF430_zakoHandlers[0] also holds 0x8013F694; that entry belongs to Dinosaur Valley (bns.033000), not to this helper.
void ZakoAI_Type26_ShotBurst_8013F694(ZakoType26Shot *shot) {
    Vec3s pos;

    pos.x = shot->x;
    pos.y = shot->y;
    pos.z = shot->z;
    Effect_Spawn_80069918(EFFECT_EXPLOSION, &pos);
}

void ZakoAI_Type26_UpdateShots_8013F6D4(Zako *self) {
    ZakoType26Shot *p;
    s32 i;
    s32 res;

    for (i = 7; i >= 0; i--) {
        p = &D_801412E0_type26Shots[i];
        if (p->timer != 0 && p->owner == self->slot) {
            p->timer++;
            p->vy += 4;
            ZakoAI_Type26_ShotTrail_8013F654(p);
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            res = Zako_PopHitResult_8005830C(self, 0);
            if (ZakoAI_Type26_ShotInGround_8013F618(p) != 0 || self->posY + 0x600 < p->y || res == CONTACT_ATTACK_LANDED) {
                p->timer = 0;
                ZakoAI_Type26_ShotBurst_8013F694(p);
                Obj_PlaySE_80055424(self, 0x4D);
            } else {
                D_80141380_type26ShotModel[0].posX = p->x;
                D_80141380_type26ShotModel[0].posY = p->y;
                D_80141380_type26ShotModel[0].posZ = p->z;
                D_80141380_type26ShotModel[0].dir.vx = p->vx;
                D_80141380_type26ShotModel[0].dir.vy = p->vy;
                D_80141380_type26ShotModel[0].dir.vz = p->vz;
                VectorNormalSS(&D_80141380_type26ShotModel[0].dir, &D_80141380_type26ShotModel[0].dir);
                ZakoAI_Type26_DrawShot_8013F38C(0, 3);
                self->hit[0] = PTOI(s32, Zako_AddHitSphere_8005815C(self, 0x1E, p->x, p->y, p->z, 1, 0x203));
            }
        }
    }
}

void ZakoAI_Type26_BurrowEffect_8013F89C(int z) {
    Zako_SpawnEffect_80057524((Zako *)z, EFFECT_FLASH_WHITE, 0, 0, 0);
}

void ZakoAI_Type26_CheckSpikeHit_8013F8C8(Zako *a) {
    if (((a->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) && !((a->flags.w >> 1) & 1)) {
        a->prevAnim = a->anim;
        a->anim = a->hitAnim;
        a->animFrame = a->animTable[a->anim].start;
        Zako_SpawnHitEffect_800573C0(a, 0, 0, 0);
        Zako_TakeHit_80052600(a);
        Zako_PlayHitEffect_80052884(a);
    }
}

void ZakoAI_Type26_StartEmerge_8013F958(Zako *z) {
    z->state = ZAKO_T26_STATE_EMERGE;
    z->anim = 1;
    z->animFrame = z->animTable[1].start;
    z->velZ = 0;
    z->velY = 0;
    z->velX = 0;
    ZakoAI_Type26_BurrowEffect_8013F89C(PTOI(int, z));
    Obj_TurnToward_8005687C(z, (D_800EC2A0_player.posX - z->posX), (D_800EC2A0_player.posZ - z->posZ), 0, 0x1000);
}

void ZakoAI_Type26_Fire_8013F9E8(Zako *z) {
    ZakoAI_Type26_SpawnShot_8013F4D8(z, 0x46, 0xA0);
}

void ZakoAI_Type26_Init_8013FA0C(Zako *actor)
{
    short x = actor->homeX;
    actor->hitAnim = 5;
    actor->radius = 200;
    actor->turnSpeed = 91;
    actor->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
    actor->weight = 8;
    actor->size = 14;
    actor->anim = 1;
    actor->drops = 5;
    actor->shadowSize = 0;
    actor->attack = 0;
    actor->flags.w &= ~ZAKO_FLAG_HITTABLE;
    actor->animFrame = actor->animTable[1].start;
    Obj_Countdown_800558AC(actor, (x % 60) + 60);
    ZakoAI_Type26_InitShots_8013F454(actor);
    Zako_DisableCollision_80051E54(actor);
}

void ZakoAI_Type26_Update_8013FAEC(Zako *a) {
    if(!((a->flags.w>>3)&1)) {
        ZakoAI_Type26_Init_8013FA0C(a);
        a->flags.w|=ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(a,a->radius);

    if((a->flags.w>>20)&1) {
        a->flags.w&=~ZAKO_FLAG_KB_DONE;
        a->state=ZAKO_T26_STATE_BURROW;
        a->anim=0;
        a->animFrame=a->animTable[0].start;
        ZakoAI_Type26_BurrowEffect_8013F89C(PTOI(int, a));
    }

    switch(a->state) {
    case ZAKO_T26_STATE_UNDERGROUND:
        a->animFrame=a->animTable[a->anim].start;
        Zako_FleePlayer_80055C9C(a,60);
        Zako_WalkSnap_80055480(a);

        if(!Obj_Countdown_800558AC(a,-1)) {
            ZakoAI_Type26_StartEmerge_8013F958(a);
            Zako_EnableCollision_80051DEC(a);
        }
        break;
    case ZAKO_T26_STATE_EMERGE:
        a->shadowSize+=5;

        if(a->animFrame>=a->animTable[a->anim].end) {
            a->state=ZAKO_T26_STATE_LOOK_AROUND;
            a->anim=2;
            a->animFrame=a->animTable[2].start;
        }
        break;
    case ZAKO_T26_STATE_LOOK_AROUND:
        if(Zako_SeesPlayer_800567D8(a,360,-0x1000,0x800)) {
            a->state=ZAKO_T26_STATE_FIRE_WINDUP;
            a->anim=4;
            a->animFrame=a->animTable[4].start;
            Obj_PlaySE_80055424(a,0x61);
        }
        else {
            if(Zako_SeesPlayer_800567D8(a,180,0,0x300)) {
                a->state=8;
                a->anim=4;
                a->animFrame=a->animTable[4].start;
            }

            if(a->animFrame>=a->animTable[a->anim].end) {
                a->state=ZAKO_T26_STATE_BURROW;
                a->anim=0;
                a->animFrame=a->animTable[0].start;
            }
        }
        break;
    case 8:
        Zako_TurnToPlayer_8005698C(a);

        if(a->animFrame>=a->animTable[a->anim].end) {
            a->state=ZAKO_T26_STATE_BURROW;
            a->anim=0;
            a->animFrame=a->animTable[0].start;
            ZakoAI_Type26_BurrowEffect_8013F89C(PTOI(int, a));
        }
        break;
    case ZAKO_T26_STATE_FIRE_WINDUP:
        Zako_TurnToPlayer_8005698C(a);

        if(a->animFrame>=a->animTable[a->anim].end) {
            a->state=ZAKO_T26_STATE_SHOOT;
            a->anim=3;
            a->animFrame=a->animTable[3].start;
        }
        break;
    case ZAKO_T26_STATE_SHOOT:
        Zako_TurnToPlayer_8005698C(a);

        if((a->contact>>28)==CONTACT_ATTACK_LANDED || !Zako_SeesPlayer_800567D8(a,180,0,0x800) || Zako_SeesPlayer_800567D8(a,180,0,0x300)) {
            a->state=ZAKO_T26_STATE_BURROW;
            a->anim=0;
            a->animFrame=a->animTable[0].start;
            ZakoAI_Type26_BurrowEffect_8013F89C(PTOI(int, a));
        }
        else if(a->animFrame==a->animTable[a->anim].start+20) ZakoAI_Type26_Fire_8013F9E8(a);
        break;
    case 5:
        if(Zako_SeesPlayer_800567D8(a,180,0,0x300) || !Zako_SeesPlayer_800567D8(a,180,0,0x800) || !Zako_IsSpikeInBoxXZ_80057084(a,(void *)0x600)) {
            a->state=ZAKO_T26_STATE_BURROW;
            a->anim=0;
            a->animFrame=a->animTable[0].start;
        }

        if(a->animFrame>=a->animTable[a->anim].end) {
            if(Zako_SeesPlayer_800567D8(a,180,0,0x800)) {
                a->state=ZAKO_T26_STATE_SHOOT;
                a->anim=3;
                a->animFrame=a->animTable[3].start;
                Zako_TurnToPlayer_8005698C(a);
            }
            else {
                a->state=ZAKO_T26_STATE_BURROW;
                a->anim=0;
                a->animFrame=a->animTable[0].start;
                ZakoAI_Type26_BurrowEffect_8013F89C(PTOI(int, a));
            }
        }
        break;
    case ZAKO_T26_STATE_BURROW:
        if(a->shadowSize) a->shadowSize-=5;
        Zako_DisableCollision_80051E54(a);

        if(a->animFrame>=a->animTable[a->anim].end) {
            a->shadowSize=0;
            Obj_Countdown_800558AC(a,45);
            a->state=ZAKO_T26_STATE_UNDERGROUND;
            a->anim=1;
            a->animFrame=a->animTable[1].start;
            Zako_SetRandomDir_80055D48(a,60,0);
            ZakoAI_Type26_BurrowEffect_8013F89C(PTOI(int, a));
        }
        break;
    }

    ZakoAI_Type26_CheckSpikeHit_8013F8C8(a);
    ZakoAI_Type26_UpdateShots_8013F6D4(a);
}

// ---- Zako type 0x13 -------------------------------------------------------

void ZakoAI_Type13_StartReturn_8013FFD4(Zako *z) {
    z->state = ZAKO_T13_STATE_RETURN;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
    z->orbitAngle = (Math_AngleXZ_80046360(z->homeX - z->posX, z->homeZ - z->posZ) + 0x1000) % 0x1000;
}

void ZakoAI_Type13_StartAttack_80140060(Zako *z) {
    z->state = ZAKO_T13_STATE_WIND_UP;
    z->anim = 2;
    z->animFrame = z->animTable[2].start;
    Obj_PlaySE_80055424(z, SE_ZAKO_START_ATTACK);
}

void ZakoAI_Type13_ReturnHome_80140098(Zako *z) {
    s16 tx;
    s16 tz;

    tx = z->homeX + ((rcos(z->orbitAngle) * z->areaRadius) >> 12);
    tz = z->homeZ + ((rsin(z->orbitAngle) * z->areaRadius) >> 12);
    if (Zako_MoveToPoint_80055738(z, tx, z->posY, tz, 0x14) != 0) {
        z->state = ZAKO_T13_STATE_CIRCLE;
        Obj_Countdown_800558AC(z, 0x1E);
    }

    Zako_ReturnToHomeY_80055BBC(z, 8);
    Zako_MoveAboveGround_80056400(z, 0x14);
}

void ZakoAI_Type13_Charge_80140160(Zako *z) {
    Vec3s *dst;

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        Obj_PlaySE_80055424(z, 0x5F);
        ZakoAI_Type13_StartReturn_8013FFD4(z);
        return;
    }

    if (z->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(z, 0x53, 0x37, 0);
    }

    if (Zako_MoveToPoint_80055738(z, z->unkBC, z->unkBE, z->unkC0, (z->unkA8) >> 3) != 0) {
        ZakoAI_Type13_StartReturn_8013FFD4(z);
        return;
    }

    dst = (Vec3s *) &z->dir;
    dst->x = z->velX;
    dst->y = z->velY;
    dst->z = z->velZ;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_DIR;
    Obj_ApplyVelocity_80055510(z);
    z->hit[0] = Zako_AddHitSphereNear_80058240(z, (z->radius + 0x32), z->posX, (z->posY - 0x1E), z->posZ, 1, COLLSHAPE_KNOCK_SLIDE | 3);
}

void ZakoAI_Type13_StartCharge_80140284(Zako *z) {
    z->state = ZAKO_T13_STATE_DIVE;
    z->unkA8 = 0;
    z->flags.w |= 0x10000;
    z->unkBC = D_800EC2A0_player.posX;
    z->unkC0 = D_800EC2A0_player.posZ;
    z->unkBE = D_800EC2A0_player.posY - 0xC8;
    z->unk8F = 0;
}

void ZakoAI_Type13_EndKnockback_801402D4(Zako *obj) {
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

void ZakoAI_Type13_Update_80140348(Zako *z) {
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
        ZakoAI_Type13_EndKnockback_801402D4(z);
        return;
    }

    switch (z->state) {
    case ZAKO_T13_STATE_CIRCLE:
        Zako_OrbitHome_80055E8C(z, 8);
        Zako_ReturnToHomeY_80055BBC(z, 8);
        Zako_MoveAboveGround_80056400(z, 0x14);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                ZakoAI_Type13_StartAttack_80140060(z);
            }
        }
        break;
    case ZAKO_T13_STATE_WIND_UP:
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);

        if (z->animFrame >= z->animTable[z->anim].end - 0xA) {
            ZakoAI_Type13_StartCharge_80140284(z);
        }
        break;
    case ZAKO_T13_STATE_DIVE:
        if (z->unk8F < 3) {
            z->unk8F++;
            if (z->unk8F == 3) {
                Obj_PlaySE_80055424(z, 0xA6);
            }
        }

        ZakoAI_Type13_Charge_80140160(z);

        if (Zako_GetGroundY_80056C78(z, 0, 0, 0) < z->posY) {
            ZakoAI_Type13_StartReturn_8013FFD4(z);
        } else if (z->animFrame >= z->animTable[z->anim].end) {
            if (z->anim != 4) {
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            }
        }
        break;
    case ZAKO_T13_STATE_RETURN:
        ZakoAI_Type13_ReturnHome_80140098(z);
        break;
    case ZAKO_T13_STATE_AFTER_HIT:
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);

        if (z->animFrame >= z->animTable[z->anim].end) {
            if (++z->unk8F == 3) {
                if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                    ZakoAI_Type13_StartAttack_80140060(z);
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

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_Room21FallingFloorInit_801406E0(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    obj->baseY = obj->y;
    e->state = ROOM21FALLINGFLOOR_WAIT;
    e->unk6 = 0;
    return 0;
}

// Once Spike stands on its object (playerFloorObj) it waits delayFrames + 1 frames, plays SE 0xB1 and falls (speed unk6 grows
// by fallAccel per frame until it passes fallEndSpeed), then hides at baseY with collision off; it comes back once Spike is
// further than resetDist away (3D distance). In room 0x21 its 17 entries (delayFrames = 2, resetDist = 0x19CE-0x1D52, read
// from a saved state of room 0x21) sit in the room that has the letter at PAL .bin 0x2B9AF5 / 0x2B9B42 ("a bridge made of
// ice ahead ... before the ice breaks under your feet"; message 62 = room 0x21's MessageObj entry 24); these entries
// are that bridge: ice blocks over the water that drop away under Spike (seen in game).
// Mechanism fields as Mechanism_Room21FallingFloorUpdate_80140730 uses them:
//   unk8 (delayFrames): state 1 (stood on) lasts delayFrames + 1 frames before the drop
//   unkA (fallAccel): added to the fall speed (unk6) per frame
//   unkC (fallEndSpeed): state 2 ends once the per-frame drop unk6 (added to y each frame) passes this: collision off (flags bit 15), y back to baseY, model areaMask 0
//   unkE (resetDist): the floor re-arms (state 0) once the player is farther than this from it (SquareRoot0 of the squared 3D distance)
s32 Mechanism_Room21FallingFloorUpdate_80140730(Mechanism *ctrl) {
    RoomObj *o = &D_800EC410_game.roomObjs[ctrl->roomObj];
    s32 dx, dy, dz;
    s32 d;
    s16 v;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    u8 unused[8];

    switch (ctrl->state) {
    case ROOM21FALLINGFLOOR_WAIT:
        if (D_800EC2F8_playerFloorObj == ctrl->roomObj) {
            ctrl->state = ROOM21FALLINGFLOOR_STOOD_ON;
            ctrl->unk6 = 0;
        }
        break;
    case ROOM21FALLINGFLOOR_STOOD_ON:
        ctrl->unk6++;
        if (ctrl->unk8 < ctrl->unk6) {
            ctrl->state = ROOM21FALLINGFLOOR_FALL;
            ctrl->unk6 = 0;
            Sound_PlaySEAt_80087AF8(0xB1, (Vec3u *)o);
        }
        break;
    case ROOM21FALLINGFLOOR_FALL:
        ctrl->unk6 += ctrl->unkA;
        if (ctrl->unkC < ctrl->unk6) {
            ctrl->state = ROOM21FALLINGFLOOR_GONE;
            ctrl->unk6 = 0;
            o->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            v = o->baseY;
            o->y = v;

            if (o->model >= 0) {
                D_800B4E24_roomModels[o->model].posY = v;
                D_800B4E24_roomModels[o->model].areaMask = 0;
            }
        } else {
            o->y += ctrl->unk6;

            if (o->model >= 0) {
                D_800B4E24_roomModels[o->model].posY = o->y;
            }
        }
        break;
    case ROOM21FALLINGFLOOR_GONE:
        dx = D_800EC2A0_player.posX - o->x;
        dy = D_800EC2A0_player.posY - o->y;
        dz = D_800EC2A0_player.posZ - o->z;
        d = SquareRoot0(dx * dx + dy * dy + dz * dz);
        if (ctrl->unkE < d) {
            ctrl->state = ROOM21FALLINGFLOOR_WAIT;
            ctrl->unk6 = 0;
            o->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;

            if (o->model >= 0) {
                D_800B4E24_roomModels[o->model].areaMask = 0xFFFF;
            }
        }
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_GeyserInit_80140968 uses them:
//   unk6 (timer): frame counter
//   unk8 (x): base position (Update Ent.x/y/z: effects, SE position, hit test); not read here
//   unkA (y): (Update Ent.y); not read here
//   unkC (z): (Update Ent.z); not read here
//   unk12 (loopSE): Sound_PlayLooped handle of the SE 0xB2 loop (-1 = none)
//   unk14 (waitFrames): frames state 0 lasts (state 1 once timer passes it); random 0-7 x 30, re-rolled when state 3 ends
s32 Mechanism_GeyserInit_80140968(Mechanism *ent) {
    u16 rnd;

    ent->state = GEYSER_IDLE;
    ent->unk6 = 0;
    ent->unk12 = -1;
    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;
    ent->unk14 = ((rnd >> 8) & 7) * 0x1E;
    return 0;
}

// Mechanism fields as Mechanism_GeyserUpdate_801409B0 uses them:
//   unk6 (timer)
//   unk8 (x)
//   unkA (y)
//   unkC (z)
//   unk12 (loopSE): Sound_PlayLooped handle of the SE 0xB2 loop
//   unk14 (waitFrames): frames state 0 lasts (state 1 once timer passes it); random 0-7 x 30, re-rolled when state 3 ends
s32 Mechanism_GeyserUpdate_801409B0(Mechanism *ent) {
    SVECTOR pos;
    SVECTOR dir;
    s32 i;
    s32 dx;
    s32 dz;
    s16 y;
    CollisionShape *obj;

    switch (ent->state) {
    case GEYSER_IDLE:
        ent->unk6++;
        if (ent->unk14 < ent->unk6) {
            ent->unk6 = 0;
            ent->state = GEYSER_BUBBLE;
        }
        break;
    case GEYSER_BUBBLE:
        ent->unk6++;
        if (ent->unk6 >= 0x15) {
            ent->unk6 = 0;
            ent->state = GEYSER_ERUPT;
            ent->unk12 = Sound_PlayLooped_800879B8(1, 0xB2);
        }

        pos.vx = ent->unk8 + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F);
        pos.vy = ent->unkA - ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F) + 0x20);
        pos.vz = ent->unkC + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F);
        Effect_Spawn_80069918(EFFECT_PUFF, &pos);
        break;
    case GEYSER_ERUPT:
        ent->unk6++;
        if (ent->unk6 >= 0xD) {
            ent->state = GEYSER_SUBSIDE;
            break;
        }

        Sound_SetSEPosVolume_80087C0C(0xB2, ent->unk12, 0x1000, &ent->unk8);

        for (i = 0; i < ent->unk6; i++) {
            pos.vx = ent->unk8 + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F);
            pos.vy = (ent->unkA - ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F) + 0x20)) - (i << 7);
            pos.vz = ent->unkC + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F);
            Effect_Spawn_80069918(EFFECT_PUFF, &pos);
        }

        dx = D_800EC2A0_player.posX - ent->unk8;
        dz = D_800EC2A0_player.posZ - ent->unkC;
        if (SquareRoot0(dx * dx + dz * dz) < 0xC0) {
            y = ent->unkA;
            if (D_800EC2A0_player.posY < y + 0x40 && (y - (ent->unk6 << 7)) < D_800EC2A0_player.posY) {
                dir.vx = D_800EC2A0_player.posX - ent->unk8;
                dir.vy = D_800EC2A0_player.posY - ent->unkA;
                dir.vz = D_800EC2A0_player.posZ - ent->unkC;
                VectorNormalSS(&dir, &dir);
                obj = Collision_AllocShape_80072280();
                if (obj != 0) {
                    // the unit vector from the geyser base to Spike; nothing reads it during the eruption, which pushes
                    // Spike without it, so it looks write-only (seen in game)
                    obj->dir = dir;
                    obj->x = ent->unk8;
                    obj->y = ent->unkA;
                    obj->z = ent->unkC;
                    obj->radius = 0x80;
                    obj->attack = 1;
                    obj->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
                    Collision_Set_80071EA4(6, obj, 0);
                }
            }
        }
        break;
    case GEYSER_SUBSIDE:
        ent->unk6 -= 2;
        if (ent->unk6 < 0) {
            ent->unk6 = 0;
            ent->state = GEYSER_IDLE;
            ent->unk14 = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 7) * 30;
            Sound_StopSE_80088144(0xB2, ent->unk12);
            break;
        }

        Sound_SetSEPosVolume_80087C0C(0xB2, ent->unk12, 0x1000, &ent->unk8);

        for (i = 0; i < ent->unk6; i++) {
            pos.vx = ent->unk8 + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F);
            pos.vy = (ent->unkA - ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F) + 0x20)) - (i << 7);
            pos.vz = ent->unkC + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F);
            Effect_Spawn_80069918(EFFECT_PUFF, &pos);
        }

        dx = D_800EC2A0_player.posX - ent->unk8;
        dz = D_800EC2A0_player.posZ - ent->unkC;
        if (SquareRoot0(dx * dx + dz * dz) < 0xC0) {
            y = ent->unkA;
            if (D_800EC2A0_player.posY < y + 0x40 && (y - (ent->unk6 << 7)) < D_800EC2A0_player.posY) {
                dir.vx = D_800EC2A0_player.posX - ent->unk8;
                dir.vy = D_800EC2A0_player.posY - ent->unkA;
                dir.vz = D_800EC2A0_player.posZ - ent->unkC;
                VectorNormalSS(&dir, &dir);
                obj = Collision_AllocShape_80072280();
                if (obj != 0) {
                    obj->dir = dir;
                    obj->x = ent->unk8;
                    obj->y = D_800EC2A0_player.posY;
                    obj->z = ent->unkC;
                    obj->radius = 0xC4;
                    obj->attack = 1;
                    obj->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
                    Collision_Set_80071EA4(6, obj, 0);
                }
            }
        }
        break;
    }

    return 0;
}

// Runs from the room 0x23 table entry whose init is the empty Mechanism_EmptyInit_80090F90.
s32 Mechanism_RandomSEUpdate_80140F94(s32 ent) {
    u32 rnd;

    if (D_800EC410_game.frame % 10 == 0) {
        rnd = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = rnd;
        Sound_PlaySEAt_80087AF8(((rnd >> 8) & 3) + 0xB6, (Vec3u *)((RoomObj *)(ent + 8)));
    }

    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x21 (D_800AF948_mechanismTables).
MechanismHandler D_80141240[] = {
    { Mechanism_Room21FallingFloorInit_801406E0, Mechanism_Room21FallingFloorUpdate_80140730, 0 },
    { Mechanism_GeyserInit_80140968, Mechanism_GeyserUpdate_801409B0, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x22 (D_800AF948_mechanismTables).
MechanismHandler D_80141270[] = {
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x23 (D_800AF948_mechanismTables).
// Ends here: the { 0 } entry stops both loops; the 8 bytes after it (words 0xB01F3F10, 0x000D2337) are not part of it
// and nothing reaches them (0x801412D8 after them is room 0x16's entry in D_800AF948_mechanismTables, Primitive Ocean's).
MechanismHandler D_80141288[] = {
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, (s32 (*)(Mechanism *))Mechanism_RandomSEUpdate_80140F94, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};
