// primitive_beach.c: Primitive Beach's room code: its enemies and mechanisms, 0x8013D000-0x8013E80C,
// PrimitiveBeach_CameraHook_8013D000 .. Mechanism_TimedSEUpdate_8013E76C in address order (24 functions). One of
// the developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs
// to the end of the overlay's code, where the data begins. Every object starts 16-aligned
// here, so only 3 of its function starts could begin an object unseen (16-aligned, no padding before them); none of
// them shows anything either way, so it is one file as far as the layout shows. The file name is ours: no string in
// the overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 with gas.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Zako_Wander_80055DE0
#include "ctx.h"
#include "camera.h"
#include "player.h"
#include "zako.h"
#include "game.h"
#include "roomobj.h"
#include "collision.h"
#include "roommodel.h"
#include "sound.h"
#include "pad.h"
#include "effect.h"
#include "libgte.h"

// Declared as returning s16 and taking headingOffset as int (the definition returns int and takes s16): the shipped
// code in this file needs it.
s16 Zako_Wander_80055DE0(struct Actor *actor, s16 speed, int headingOffset);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s16 D_8013E9A4_ambientSePhase;
s16 D_8013E9A6_ambientSeTimer;

typedef struct Scratch {
    s16 eyeTargetX;                     // eye target x (Camera_EaseEye_80047484)
    s16 eyeTargetY;                     // eye target y
    s16 eyeTargetZ;                     // eye target z
    s16 unk6;
    s16 atTargetX;                      // look-at target x (Camera_EaseAt_80047578)
    s16 atTargetY;                      // look-at target y
    s16 atTargetZ;                      // look-at target z
    s16 unkE;
    u16 focusX;                         // focus x
    u16 focusY;                         // focus y
    u16 focusZ;                         // focus z
    s8 pad16[0x48 - 0x16];
    s16 eyeToFocusX;                    // eye-to-focus vector x (focus - eye, y 0), normalized in place by VectorNormalSS
    s16 eyeToFocusY;                    // see eyeToFocusX (set 0)
    u16 eyeToFocusZ;                    // see eyeToFocusX; eyeTargetZ = focusZ - eyeToFocusZ / 3
} Scratch;

// The part of Game (from 0x8000) PrimitiveBeach_AmbientSE_8013E0F4 reads, through a pointer it builds.
typedef struct {
    u8 pad0[0x134];
    u8 transitionReq;                   // Game.transitionReq's low byte (TRANSITION_*)
    u8 pad135[0x12B];
    s16 cameraEyeX;                     // Game.cameraEye.vx
} Extra;

// ---- Primitive Beach ------------------------------------------------------

void PrimitiveBeach_CameraHook_8013D000(CameraActor *actor) {
    #ifdef APE_NATIVE
    Scratch *sc = (Scratch *) (uintptr_t)psx_scratchpad;
    #else
    Scratch *sc = (Scratch *) 0x1F800000;
    #endif
    DVECTOR aim;
    u16 px;

    sc->focusX = D_800EC2A0_player.posX;
    sc->focusY = D_800EC2A0_player.posY;
    sc->focusZ = D_800EC2A0_player.posZ;
    Camera_GetAimPoint_8004B914(actor, 2, (SVECTOR *)&aim);
    aim.vy += D_800E6980_camZoneBox.half.vy;
    sc->atTargetX = sc->focusX;
    sc->atTargetY = D_800EC2A0_player.posY - 0x100;
    sc->atTargetZ = sc->focusZ;
    Camera_EaseAt_80047578(actor, 6, 6, 6);
    px = sc->focusX;
    sc->eyeTargetX = (aim.vx * 7 + (s16) px) / 8;
    sc->eyeTargetY = aim.vy - D_800E6980_camZoneBox.half.vy * 2;
    sc->eyeToFocusX = px - actor->eye.vx;
    sc->eyeToFocusY = 0;
    sc->eyeToFocusZ = sc->focusZ - actor->eye.vz;
    #ifdef APE_NATIVE
    VectorNormalSS((void *) ((uintptr_t)psx_scratchpad + 0x48), (void *) ((uintptr_t)psx_scratchpad + 0x48));
    #else
    VectorNormalSS((void *) 0x1F800048, (void *) 0x1F800048);
    #endif
    sc->eyeTargetZ = sc->focusZ - (s16) sc->eyeToFocusZ / 3;
    Camera_EaseEye_80047484(actor, 6, 6, 6);
}

// ---- Zako type 0x1D -------------------------------------------------------

void ZakoAI_Type1D_EnterHitState_8013D168(Zako *e) {
    e->state = ZAKO_T1D_STATE_FLIPPED;
    e->anim = 1;
    e->animFrame = e->animTable[1].start;
    e->unkA8 = 0x14;
    e->velZ = 0;
    e->velY = 0;
    e->velX = 0;
    e->animFrame = e->animTable[e->anim].start + 0xA;
}

void ZakoAI_Type1D_CheckHits_8013D1BC(Zako *z) {
    if (z->state == 6) {
        return;
    }

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        ZakoAI_Type1D_EnterHitState_8013D168(z);
    }

    switch (z->state) {
    case ZAKO_T1D_STATE_SIDE_WALK:
    case ZAKO_T1D_STATE_SIDE_DASH:
        z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x64, z->posX, z->posY, z->posZ, z->attack, z->collFlags);
        // fall through
    default:
        if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
            Obj_PlaySE_80055424(z, 0x67);
            Zako_SpawnDeflectSparks_8005746C(z, 0, 0, 0);
            ZakoAI_Type1D_EnterHitState_8013D168(z);
        }
        break;
    case ZAKO_T1D_STATE_FLIPPED:
    case ZAKO_T1D_STATE_ON_BACK:
    case ZAKO_T1D_STATE_RIGHT_ITSELF:
        if (((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) && ((z->flags.b[0] >> 7) == 0)) {
            Zako_TakeHit_80052600(z);
            Zako_PlayHitEffect_80052884(z);
        }
        break;
    }
}

void ZakoAI_Type1D_Wander_8013D2E0(Zako *z) {
    u16 rnd;
    u16 vx;
    s32 vz;
    s32 nx;
    s32 nz;

    if (Zako_Wander_80055DE0((struct Actor *)z, z->unkA8, 0x400) != 0) {
        z->state = ZAKO_T1D_STATE_SIDE_DASH;
    }

    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;

    if (((rnd >> 8) & 0x1F) == 0) {
        nx = z->velX;
        nz = z->velZ;
        z->velX = -nx;
        z->velZ = -nz;
    }

    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;

    if (((rnd >> 8) & 0x1F) == 0) {
        z->velZ = 0;
        z->velY = 0;
        z->velX = 0;
    }

    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;

    if (((rnd >> 8) & 0x1F) == 0) {
        if (z->unkA8 == 0x14) {
            z->unkA8 = 0x23;
            z->velX = z->velX << 1;
            z->velZ = z->velZ << 1;
        } else {
            vx = z->velX;
            vz = z->velZ;
            z->unkA8 = 0x14;

            if (((s16)vx * (s16)vx) + (vz * vz) >= 0x1A) {
                z->velX = (s16)vx >> 1;
                z->velZ = z->velZ >> 1;
            }
        }
    }

    Zako_WalkSnap_80055480(z);
}

// Type1D state 4 of ZakoAI_Type1D_Update_8013D67C: height = -0x3C while Spike is within the 0x96 box (Player_IsWithinBoxXYZ) else 0x3C; flags bit 7 while within 0x64, which makes ZakoAI_Type1D_CheckHits skip Zako_TakeHit. Same as 046800 ZakoAI_Type1D_NearSpikeImmune_8013E67C.
void ZakoAI_Type1D_NearSpikeImmune_8013D444(Zako *z) {
    s32 radius;

    radius = Player_IsWithinBoxXYZ_80056ECC(z, 0x96);
    if (radius == 0) {
        radius = 0x3C;
    } else {
        radius = -0x3C;
    }

    z->height = radius;

    if (Player_IsWithinBoxXYZ_80056ECC(z, 0x64) != 0) {
        z->flags.w = z->flags.w | 0x80;
    } else {
        z->flags.w = z->flags.w & ~0x80;
    }
}

// turnLeft is used here as a strafe timer (speed scales by turnLeft / 10 below 11) and turnStep only for its sign (side)
void ZakoAI_Type1D_Strafe_8013D4AC(Zako *actor) {
    SVECTOR vel;
    s16 speed;
    s16 timer;

    timer = actor->turnLeft;
    if (timer != 0) {
        if (timer >= 11) {
            speed = actor->unkA8 * 2;
        } else {
            speed = actor->unkA8 * timer / 10 * 2;
        }

        if (actor->turnStep > 0) {
            vel.vx = (actor->dir.vz * speed) >> 12;
            vel.vz = -(actor->dir.vx * speed) >> 12;
        } else {
            vel.vx = -(actor->dir.vz * speed) >> 12;
            vel.vz = (actor->dir.vx * speed) >> 12;
        }

        if (Zako_IsOutsideArea_80055390(actor, 0) == 0) {
            actor->posX += vel.vx;
            actor->posZ += vel.vz;
            actor->posY = Zako_GetGroundY_80056C78(actor, 0, 0, 0);
        }
    } else {
        actor->state = ZAKO_T1D_STATE_SIDE_WALK;
    }
}

void ZakoAI_Type1D_InitStats_8013D5FC(Zako *obj) {
    obj->shadowSize = 50;
    obj->turnSpeed = 91;
    obj->radius = 50;
    // class 0x200 stays a number on a body only Spike touches (collision.h)
    obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x204;
    obj->attack = 0x600;
    obj->height = 60;
    obj->flags.w &= ~0x10000;
    obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
    obj->hitAnim = 2;
    obj->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    obj->drops = 0;
    obj->anim = 0;
    obj->animFrame = obj->animTable[0].start;
    obj->unkA8 = 35;
}

void ZakoAI_Type1D_Update_8013D67C(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        ZakoAI_Type1D_InitStats_8013D5FC(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->kbMode != ZAKO_KB_NONE) {
        if (((z->flags.w >> 10) & 1) == 0) {
            z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_EULER;
            z->rotX = (z->rotX + 0x1B8) % 0x1000;
        } else {
            z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
        }

        return;
    }

    if ((z->flags.w >> 20) & 1) {
        z->flags.w &= ~ZAKO_FLAG_KB_DONE;
        Obj_PlaySE_80055424(z, 0x15);
        Zako_Defeat_80051F3C(z);
    }

    ZakoAI_Type1D_CheckHits_8013D1BC(z);

    switch (z->state) {
    case ZAKO_T1D_STATE_SIDE_WALK:
        ZakoAI_Type1D_Wander_8013D2E0(z);
        break;
    case ZAKO_T1D_STATE_SIDE_DASH:
        ZakoAI_Type1D_Strafe_8013D4AC(z);
        break;
    case ZAKO_T1D_STATE_FLIPPED:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T1D_STATE_ON_BACK;
            z->anim = 2;
            z->animFrame = z->animTable[2].start;
        }
        break;
    case ZAKO_T1D_STATE_ON_BACK:
        ZakoAI_Type1D_NearSpikeImmune_8013D444(z);

        if (Zako_IsSpikeInBoxXYZ_80057014(z, 0x200) == 0) {
            z->state = ZAKO_T1D_STATE_RIGHT_ITSELF;
            z->anim = 3;
            z->animFrame = z->animTable[3].start;
            z->flags.w &= ~0x80;
            z->height = 0x3C;
        }
        break;
    case ZAKO_T1D_STATE_RIGHT_ITSELF:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T1D_STATE_SIDE_WALK;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Zako_MoveTowardHome_80055694(z, z->unkA8, 0x400);
        }
        break;
    }
}

// ---- Zako type 0x0F -------------------------------------------------------

s32 ZakoAI_Type0F_CanDrop_8013D8C0(Zako *z) {
    s16 groundY;
    s32 playerY;
    s32 ret;

    groundY = Zako_GetGroundY_80056C78(z, 0, 0, 0);
    playerY = D_800EC2C8_playerPosY;
    ret = 0;

    if (groundY >= playerY) {
        if (z->posY < playerY) {
            ret = Player_WithinXZ_80057114(z->homeX, z->homeZ, 0x600) != 0;
        }
    }

    return ret;
}

void ZakoAI_Type0F_Circle_8013D938(Zako *z) {
    s16 angle;
    s32 offX;
    s32 offZ;

    angle = (z->orbitAngle + 0x22) % 0x1000;
    z->orbitAngle = angle;
    offX = (rcos(angle) * z->areaRadius) >> 12;
    z->velX = (z->homeX + offX) - z->posX;
    offZ = (rsin(z->orbitAngle) * z->areaRadius) >> 12;
    z->velY = z->homeY - z->posY;
    z->velZ = (z->homeZ + offZ) - z->posZ;
    Zako_SetMoveDir_80055544(z, &z->velX, 0x3C, 0);
    Zako_WalkOnGround_80056364(z, 0x40);
}

void ZakoAI_Type0F_ResetWhenFar_8013DA14(Zako *e) {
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

void ZakoAI_Type0F_HitCheck_8013DA94(Zako *z) {
    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T0F_STATE_ATTACK_LANDED;
        z->anim = 3;
        z->animFrame = z->animTable[3].start;
        Obj_PlaySE_80055424(z, 0x51);
        return;
    }

    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x96, z->posX, (z->posY - (z->height >> 1)), z->posZ, z->attack, z->collFlags);
}

void ZakoAI_Type0F_Update_8013DB38(Zako *obj) {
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
        if (ZakoAI_Type0F_CanDrop_8013D8C0(obj)) {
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
        ZakoAI_Type0F_HitCheck_8013DA94(obj);
        ZakoAI_Type0F_Circle_8013D938(obj);
        ZakoAI_Type0F_ResetWhenFar_8013DA14(obj);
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

// ---- Zako type 0x19 -------------------------------------------------------

void ZakoAI_Type19_StartLoopSE_8013DD74(Zako *z) {
    if (z->loopSE == -1) {
        z->loopSE = Sound_AddLoopEntry_8008850C(0x705D, 0x1000, &z->posX);
    }
}

void ZakoAI_Type19_StopLoopSE_8013DDB4(Zako *z) {
    s8 slot;

    slot = z->loopSE;
    if (slot != -1) {
        Sound_FreeLoopSlot_800881F8(slot);
    }

    z->loopSE = -1;
}

void ZakoAI_Type19_StartLightColumn_8013DDF8(Zako *z) {
    SVECTOR pos;
    SVECTOR tmp;

    memset(&tmp, 0, 8);
    tmp.vx = z->posX;
    tmp.vy = z->posY;
    tmp.vz = z->posZ;
    pos = tmp;
    Effect_StartLightColumn_8006B37C((Bytes8 *)&pos);
}

void ZakoAI_Type19_Update_8013DE74(Zako *z) {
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
            ZakoAI_Type19_StartLoopSE_8013DD74(z);
            ZakoAI_Type19_StartLightColumn_8013DDF8(z);
        }
        break;
    case ZAKO_T19_STATE_LIGHT:
        if (z->scaleX != 0) {
            z->scaleX--;
        } else {
            z->state = ZAKO_T19_STATE_CLOSING;
            z->anim = state;
            z->animFrame = z->animTable[3].start;
            ZakoAI_Type19_StopLoopSE_8013DDB4(z);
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

// ---- Zako type 0x46 -------------------------------------------------------

void ZakoAI_Type46_Update_8013E090(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 50;
        obj->turnSpeed = 91;
        obj->size = 7;
        obj->attack = 1;
        obj->collFlags = COLLSHAPE_KNOCK_SLIDE | 3;
        obj->state = ZAKO_T46_STATE_IDLE;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }
}

// ---- Primitive Beach ------------------------------------------------------

s32 PrimitiveBeach_AmbientSE_8013E0F4(void) {
    SVECTOR pos;
    u32 base = PTOI(u32, &D_800EC410_game);
    Extra *extra;

    extra = (Extra *)(base + 0x8000);
    if (extra->transitionReq == TRANSITION_ARRIVAL || D_800E69C8_camRadarView == 1) {
        pos.vx = extra->cameraEyeX;
    } else {
        pos.vx = D_800EC2C4_playerPosX;
    }

    pos.vy = -2048;
    pos.vz = -4608;

    if (D_8013E9A4_ambientSePhase == 0) {
        if (D_8013E9A6_ambientSeTimer == 120) {
            // Called through a cast where the bytes need it: calls that read an s32 return value.
            ((s32 (*)(s32, SVECTOR *))Sound_PlaySEAt_80087AF8)(172, &pos);
            D_8013E9A4_ambientSePhase = 1;
            D_8013E9A6_ambientSeTimer = 0;
        }
    } else {
        if (D_8013E9A6_ambientSeTimer == 70) {
            // Called through a cast where the bytes need it: calls that read an s32 return value.
            ((s32 (*)(s32, SVECTOR *))Sound_PlaySEAt_80087AF8)(173, &pos);
            D_8013E9A4_ambientSePhase = 0;
            D_8013E9A6_ambientSeTimer = 0;
        }
    }

    D_8013E9A6_ambientSeTimer++;
    return 0;
}

// ---- Mechanisms -----------------------------------------------------------

// Mechanism fields as Mechanism_CycleTiltInit_8013E1E4 and Mechanism_CycleTiltUpdate_8013E278 use them:
//   state: 0 falls, 1 holds at 0, 2 rises
//   unk6 (holdTimer): frames held at angle 0 (state 1)
//   unk8 (dir): TiltPanel_UpdateBox_80092404 dir, 0-7 (it shapes the box differently for 0-3 / 4-7 and switches on all eight); not read in this file, which always rotates with RotateByDir dir 3
//   unkA (angleMax): largest tilt angle
//   unkC (model): room model rotated (RoomModel_RotateByDir idx)
//   unkE (angleUpStep): added to angle per frame while it rises
//   unk12 (holdFrames): frames held at angle 0
//   unk14 (angleDownStep): subtracted from angle per frame while it falls
//   unk16 (angle): here the tilt angle (RoomModel_RotateByDir angle)
// Mechanism fields as Mechanism_CycleTiltInit_8013E1E4 uses them:
//   unk6 (holdTimer): frames held at angle 0 (state 1)
//   unkA (angleMax): largest tilt angle
//   unk16 (angle): here the tilt angle (RoomModel_RotateByDir angle)
s32 Mechanism_CycleTiltInit_8013E1E4(Mechanism *e) {
    RoomObj *obj;

    obj = D_800EC410_game.roomObjs + e->roomObj;
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;
    obj->unk32 = obj->sizeX;
    obj->unk34 = obj->sizeY;
    obj->unk36 = obj->sizeZ;
    e->state = CYCLETILT_RETURN;
    e->unk6 = 0;
    e->unk16 = e->unkA;
    obj->shape = (s32)TiltPanel_UpdateBox_80092404(e, obj);
    return 0;
}

s32 Mechanism_CycleTiltUpdate_8013E278(Mechanism *e) {
    RoomObj *obj;

    obj = D_800EC410_game.roomObjs + e->roomObj;

    switch (e->state) {
    case CYCLETILT_RETURN:
        e->unk16 -= e->unk14;
        if (e->unk16 < 0) {
            e->unk16 = 0;
            e->state = CYCLETILT_FLAT;
            e->unk6 = 0;
        }
        break;
    case CYCLETILT_FLAT:
        e->unk6++;
        if (e->unk12 < e->unk6) {
            e->state = CYCLETILT_TILT;

            if (D_800EC2A0_player.posX >= 0 || D_800EC2A0_player.posZ < -0x7FF) {
                Sound_PlaySEAt_80087AF8(0xB2, (Vec3u *)obj);
            }
        }
        break;
    case CYCLETILT_TILT:
        e->unk16 += e->unkE;
        if (e->unkA < e->unk16) {
            e->unk16 = e->unkA;
            e->state = CYCLETILT_RETURN;
        }
        break;
    }

done:
    obj->shape = TiltPanel_UpdateBox_80092404(e, obj);

    if (e->unkA / 2 < e->unk16) {
        obj->colFlags = COLFLAG_SLIDE;
    } else {
        obj->colFlags = 6;
    }

    RoomModel_RotateByDir_80091CE4(3, e->unkC, e->unk16);
    return 0;
}

s32 Mechanism_SquashPairInit_8013E424(Mechanism *e) {
    RoomObj *p1;
    RoomObj *p2;
    s16 model;

    p1 = &D_800EC410_game.roomObjs[e->roomObj];
    p1->baseY = p1->sizeY;
    p2 = &D_800EC410_game.roomObjs[e->unkA];
    p2->baseY = p2->sizeY;
    model = p1->model;
    if (model >= 0) {
        D_800B4E24_roomModels[model].model->flags |= ROOMMODEL_FRAME_BY_CODE;
    }

    if (e->unk14 == 0) {
        e->state = SQUASHPAIR_WHOLE;
        e->unk6 = 0;
    } else {
        e->state = SQUASHPAIR_FLAT;
        e->unk6 = 0;
        model = p1->model;
        if (model >= 0) {
            D_800B4E24_roomModels[model].frame = 0x2000;
        }

        p1->sizeY = 0;
        p1->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        p2->sizeY = 0;
        p2->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    }

    return 0;
}

s32 Mechanism_SquashPairUpdate_8013E52C(Mechanism *e) {
    RoomObj *a = &D_800EC410_game.roomObjs[e->roomObj];
    RoomObj *b = &D_800EC410_game.roomObjs[e->unkA];

    switch (e->state) {
    case SQUASHPAIR_WHOLE:
        if (a->contact >= 0 || b->contact >= 0) {
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 3);
            e->state = SQUASHPAIR_SINK_HALF;
            e->unk6 = 0;
        }
        break;
    case SQUASHPAIR_SINK_HALF:
        e->unk6 += e->unkC;
        if (e->unk6 > 0x1000) {
            e->unk6 = 0x1000;
            e->state = SQUASHPAIR_HALF;
        }

        // goto common: case 1 joins case 2's shared tail; a copy of the tail changes the code; needed for the byte match
        goto common;
    case SQUASHPAIR_HALF:
        if (a->contact >= 0 || b->contact >= 0) {
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 3);
            e->state = SQUASHPAIR_SINK_FLAT;
        }
        break;
    case SQUASHPAIR_SINK_FLAT:
        e->unk6 += e->unkC;
        if (e->unk6 > 0x2000) {
            e->unk6 = 0x2000;
            e->state = SQUASHPAIR_FLAT;
            a->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            a = &D_800EC410_game.roomObjs[e->unkA];
            a->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        }

    common:
        if (a->model >= 0) {
            D_800B4E24_roomModels[a->model].frame = e->unk6;
        }

        a->sizeY = ((0x2000 - e->unk6) * a->baseY) / 0x2000;
        b->sizeY = ((0x2000 - e->unk6) * b->baseY) / 0x2000;
        break;
    case SQUASHPAIR_FLAT:
        break;
    }

    return 0;
}

// Room 0x15 mechanism update (init is main's empty Mechanism_EmptyInit_80090F90): plays SE 0x9C at the box when its unk32 counter (a per-kind field, include/roomobj.h) is 2, 0x3C, 0x66 or 0xA0, only while the player is at x < 0 and z >= -0x7FF.
s32 Mechanism_TimedSEUpdate_8013E76C(Mechanism *spawn) {
    RoomObj *obj;
    s16 timer;

    if (D_800EC2A0_player.posX >= 0) {
        return 0;
    }

    if (D_800EC2A0_player.posZ < -0x7FF) {
        return 0;
    }

    obj = &D_800EC410_game.roomObjs[spawn->roomObj];
    timer = obj->unk32;
    if (timer != 2 && timer != 0x3C && timer != 0x66 && timer != 0xA0) {
        return 0;
    }

    Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Rooms 0x14, 0x66 (D_800AF948_mechanismTables).
#ifdef APE_NATIVE
__attribute__((weak))
#endif
MechanismHandler D_8013E8C0[] = {
    { Mechanism_SquashPairInit_8013E424, Mechanism_SquashPairUpdate_8013E52C, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { CountDisplay_Update_80092F54, CountDisplay_Update_80092F54, 0 },
    { CamOnCount_Init_80093030, CamOnCount_Update_8009309C, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0, (s32 (*)(Mechanism *))PrimitiveBeach_AmbientSE_8013E0F4, 0 },
    { 0 },
};
