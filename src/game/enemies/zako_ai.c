// zako_ai.c: the minor enemies' AI handlers in the boot EXE (entries of D_800AF430_zakoHandlers): types 0x03/0x0E/0x49
// (wander, watch, chase, hop, go home), types 0x05/0x21/0x31 (spot, spin up, charge, return home), then the smaller
// handlers from type 0x4D to 0x06, many of which hand over to the stage overlay's own handler, the breakable type
// 0x3A/0x43 and the setup-only handler, 0x80052D90-0x8005538C, ZakoAI_Type03_0E_49_WalkHome .. ZakoAI_SetupOnly in
// address order. One of the developers' original files, recovered from the link layout: nop padding opens its text (1
// word after zako.c's Zako_GetHomeBySpawn_80052D24) and its rodata starts on a 16-byte boundary with jtbl_800A5060, 4
// bytes after zako.c's string. Retail pads no end: Zako_IsOutsideArea_80055390, the next file's first function
// (zako_util.c), starts on a 16-byte boundary. The prototype's link layout shows the edge: there 2 nop words pad its
// copy of ZakoAI_SetupOnly to its copy of Zako_IsOutsideArea, the padding to a 16-byte object start that marks every
// padded edge in retail; the two functions are next to each other in both builds. Its last jump table is jtbl_800A5280
// (ZakoAI_Type19_80054D00); its data, D_800AF430_zakoHandlers (whose
// entries are this file's handlers and the overlays'), is followed by zako_util.c's D_800AF600_deflectRingEffect.
// Inside the file, 11 aligned starts have no data on one side to test (0x800530F0, 0x80053460, 0x80053570, 0x80053AE0,
// 0x800547A0, 0x80054810, 0x80054870, 0x80054D00, 0x80054F40, 0x80054F80, 0x80055020); the prototype has no padding
// between its copies of these functions either, and nothing marks a boundary at any of them.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_VectorNormalSS
#include "ctx.h"
#include "zako.h"
#include "player.h"
#include "game.h"
#include "collision.h"
#include "roomobj.h"
#include "gadget.h"
#include "libgte.h"
#include "matrix.h"
#include "seids.h"
#include "effect.h"

// Declared as returning void and taking v0 as s16 * and v1 as s16 * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalSS(s16 *, s16 *);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern s8 D_800E78AD_zakoValue3[];
extern s8 D_800E78B1_zakoHoming;
extern s8 D_800E78AB_zakoSearchLen;

// Data other files use too (declared in their headers), defined in the file that owns it.

extern void func_8013D2BC(void);
extern void func_8013D630(void);
extern void func_801424D4(void);
extern void func_8013D7AC(void);
extern void func_8013F408(void);
extern void func_80140984(void);
extern void func_80141760(void);
extern void func_801405CC(void);
extern void func_8013E150(void);
extern void func_8013E074(void);
extern void func_8013E02C(void);
extern void func_8013F2E0(void);
extern void func_8013F460(void);
extern void func_80140348(void);
extern void func_8013EF54(void);
extern void func_8013F08C(void);
extern void func_8013F7E0(void);
extern void func_8013E778(void);
extern void func_8013FAEC(void);
extern void func_8013DF54(void);
extern void func_80140880(void);
extern void func_8014116C(void);
extern void func_8013F504(void);
extern void func_8013FCE0(void);
extern void func_80141CFC(void);
extern void func_8013FB20(void);
extern void func_8013D810(void);
extern void func_8013DB38(void);
extern void func_801403E0(void);
extern void func_8013D714(void);
extern void func_80141FDC(void);
extern void func_8013EA6C(void);
extern void func_80140264(void);
extern void func_8013EED0(void);
extern void func_8013FF9C(void);
extern void func_8013D1BC(void);
extern void func_8013D67C(void);
extern void func_8013E8B4(void);
extern void func_8013D484(void);
extern void func_8013FE8C(void);
extern void func_8013EFBC(void);
extern void func_8013E340(void);
extern void ZakoAI_Type59to5E_Update_8013D770(void);
extern void func_8013F4F4(void);
extern void func_80140800(void);
extern void func_8013FC98(void);
extern void func_8013EA38(void);
extern void ZakoAI_Type2F_Update_8013DAEC(void);
extern void func_80140F9C(void);
extern void func_8013DE74(void);
extern void func_8013ED60(void);
extern void func_8013EB9C(void);
extern void func_8013E774(void);
extern void func_8013FA2C(void);
extern void func_8013EA4C(void);
extern void func_801407F8(void);
extern void func_8013DA5C(void);
extern void func_8013E38C(void);
extern void func_8013EF7C(void);
extern void func_8013EA18(void);
extern void func_8013D51C(void);
extern void func_8013ECD4(void);
extern void func_8013F71C(void);
extern void func_801402E8(void);
extern void func_8013F740(void);
extern void func_8013E200(void);
extern void func_801411B8(void);
extern void func_8013EAF8(void);
extern void func_8013FF2C(void);
extern void func_8013E6BC(void);
extern void func_801407DC(void);
extern void func_8013EEB4(void);
extern void func_801412FC(void);
// two overlay entry points that share one load address (Game.room 0x51 / 0x52)
extern void D_8013D6B8_room51BreakBurst(s32, s32, s32);
extern void D_8013D6B8_room52BreakBurst(s32, s32, s32);
extern void D_80141418_type3A_43BreakBurst(s32, s32, s32);

// ---- Types 0x03, 0x0E, 0x49 ----------------------------------------------

// ZakoAI types 0x03/0x0E/0x49 state 5: walk back home (speed 8), state 1 when within 0x20
void ZakoAI_Type03_0E_49_WalkHome_80052D90(Zako *z) {
    s32 dx;
    s32 dz;

    Zako_WalkToXZ_80055AC0(z, z->homeX, z->homeZ, 8);
    Zako_WalkOnGround_80056364(z, 0x40);
    dx = z->homeX - z->posX;
    dz = z->homeZ - z->posZ;
    if (((dx * dx) + (dz * dz)) < 0x400) {
        z->state = ZAKO_T03_0E_49_STATE_WANDER;
        z->velZ = 0;
        z->velY = 0;
        z->velX = 0;
    }
}

// ZakoAI types 0x03/0x0E/0x49: radius 0x78 hit sphere each frame; on result 6 (its sphere touched a body) enters state 6 (slides back from unkA8 0x140, SE 0x5F, countdown from debug 'value 3' or 0x32 for the run-away state 7)
void ZakoAI_Type03_0E_49_UpdateHitSphere_80052E1C(Zako *z) {
    s32 result;
    s32 timer;

    result = Zako_PopHitResult_8005830C(z, 0);
    if (result == CONTACT_ATTACK_LANDED) {
        z->state = result;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w &= ~0x10000;
        z->unkA8 = 0x140;
        Obj_PlaySE_80055424(z, 0x5F);
        timer = 0x32;

        if (D_800E78AD_zakoValue3[0] != 0) {
            timer = D_800E78AD_zakoValue3[0];
        }

        Obj_Countdown_800558AC(z, timer);
    }

    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x78, z->posX, (z->posY - (z->height >> 1)), z->posZ, z->attack, z->collFlags);
}

// ZakoAI types 0x03/0x0E/0x49: enter state 5 (return home) with countdown D_800E78AD_zakoValue3 or 0x32
void ZakoAI_Type03_0E_49_EnterGoHome_80052EF4(Zako *z) {
    s32 timer;

    z->state = ZAKO_T03_0E_49_STATE_GO_HOME;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    timer = 0x32;

    if (D_800E78AD_zakoValue3[0] != 0) {
        timer = D_800E78AD_zakoValue3[0];
    }

    Obj_Countdown_800558AC(z, timer);
}

// ZakoAI types 0x03/0x0E/0x49: SE 0x45 + effect 4 on frames 0/4/8/12 (type 0x03) or 3/11 (0x0E, 0x49) of the current anim; called from the chase
void ZakoAI_Type03_0E_49_Footsteps_80052F48(Zako *z) {
    s32 frame;
    s32 period;
    s32 phase;

    frame = z->animFrame - z->animTable[z->anim].start;

    if (z->type == 3) {
        period = 4;
        phase = 0;
    } else {
        period = 8;
        phase = 3;
    }

    if ((frame < 0xD) && ((frame % period) == phase)) {
        Obj_PlaySE_80055424(z, 0x45);
        Zako_SpawnEffect_80057524(z, EFFECT_PUFF_SMALL, 0, 0, 0);
    }
}

// ZakoAI types 0x03/0x0E/0x49 state 3: chase the player at unkA8, return home when outside area or speed ramp ends (type 0x49 ramps to 0x14 instead of 0x28, and skips the ramp while flags bit 16, 0x10000, is clear)
void ZakoAI_Type03_0E_49_Chase_80053008(Zako *z) {
    s32 speed;

    speed = 0x28;
    Zako_ChasePlayer_80055C20(z, z->unkA8 >> 3);
    Zako_WalkOnGround_80056364(z, 0x40);
    ZakoAI_Type03_0E_49_Footsteps_80052F48(z);

    if (Zako_IsOutsideArea_80055390(z, 0) != 0) {
        z->state = ZAKO_T03_0E_49_STATE_LEFT_AREA;
    }

    if (z->type == 0x49) {
        if ((z->flags.h[1] & 1) == 0) {
            return;
        }

        speed = 0x14;
    }

    if (Zako_StepSpeedRamp_80056DE4(z, speed, (s16)(D_800E7890_zakoCtl.value1 + 0xA), (s16)(-0x15 - D_800E7890_zakoCtl.value2)) != 0) {
        ZakoAI_Type03_0E_49_EnterGoHome_80052EF4(z);
    }
}

// ZakoAI types 0x03/0x0E/0x49 handler, in practice type 0x49 (only caller: state 10, which EndKnockback sets for type 0x49 only): enter state 11 (anim 4, leap at player, SE 0x68, smaller hit size)
void ZakoAI_Type03_0E_49_StartLeap_800530F0(Zako *z) {
    z->state = ZAKO_T49_STATE_LEAP;
    z->anim = 4;
    z->animFrame = z->animTable[4].start;
    Zako_LeapAtPlayer_800571E4(z);
    Obj_PlaySE_80055424(z, 0x68);
    z->flags.w &= ~1;
    Zako_SpawnEffect_80057524(z, EFFECT_PUFF_SMALL, 0, 0, 0);
    z->radius = 0x2D;
    z->height = 0x72;
}

// ZakoAI types 0x03/0x0E/0x49 state 2: face player and fall; on landing start the chase (state 3) with turnSpeed from debug 'Homing' (+9 degrees for type 0x49, +3 for the others)
void ZakoAI_Type03_0E_49_Hop_80053174(Zako *z) {
    Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0xB6);

    if (Zako_FallToGround_800564AC(z) != 0) {
        z->unkA8 = 0;
        z->flags.w = z->flags.w | 0x10000;

        if (z->type == 0x49) {
            z->turnSpeed = ((D_800E78B1_zakoHoming + 9) << 12) / 360;
        } else {
            z->turnSpeed = ((D_800E78B1_zakoHoming + 3) << 12) / 360;
        }

        z->state = ZAKO_T03_0E_49_STATE_CHASE;
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
    }

    z->velY += 0xA;
}

void Zako_SetVelY_8005327C(Zako *z, s16 vy) {
    z->velY = vy;
}

// ZakoAI types 0x03/0x0E/0x49 idle: player inside home area and within 'Search len' -> state 2, hop toward player (SE 0x61)
void ZakoAI_Type03_0E_49_WatchForPlayer_80053284(Zako *z) {
    if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->areaRadius) != 0) {
        if (Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, (D_800E78AB_zakoSearchLen * 0x19) + 0x271) == 0) {
            z->state = ZAKO_T03_0E_49_STATE_HOP;
            Zako_MoveTowardPlayer_800555F8(z, 1);
            Obj_PlaySE_80055424(z, 0x61);
            Zako_SetVelY_8005327C(z, -0x2A);
        }
    }
}

// ZakoAI types 0x03/0x0E/0x49 state 1: wander (Zako_Wander_80055DE0); turn back when the ground ahead rises more than 0x40 (Zako_WalkOnGround fails)
void ZakoAI_Type03_0E_49_Wander_80053324(Zako *z) {
    s32 vx, vz;

    Zako_Wander_80055DE0((struct Actor *)z, 8, 0);

    if (Zako_WalkOnGround_80056364(z, 0x40) == 0) {
        vx = z->velX;
        vz = z->velZ;
        z->velX = -vx;
        z->velZ = -vz;
        Obj_TurnToward_8005687C(z, z->velX, -vz, 0, z->turnSpeed);
    }
}

void ZakoAI_Type03_0E_49_Init_8005339C(Zako *z) {
    s32 type;

    z->shadowSize = 0x32;
    z->unkA8 = 8;
    z->turnSpeed = 0x5B;
    z->attack = 1;
    // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
    z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 3;
    z->radius = 0x5A;
    z->height = 0xE4;
    type = z->type;
    z->hitAnim = 2;
    z->flags.w |= 0x10000;

    switch (type) {
    case 0xE:
        z->attack = 0;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
        break;
    case 0x49:
        z->size = 5;
        z->life = 5;
        z->drops = 2;
        break;
    case 0x3:
        z->drops = 0;
        break;
    }

    z->anim = 0;
    z->animFrame = z->animTable[0].start;
}

// ZakoAI types 0x03/0x0E/0x49: once the knockback has ended (flags bit 20, set by Zako_UpdateKnockback) clear it and restore the hit size; a type 0x49 that sees the player hops toward it (state 10: two hops, then the leap), every other case returns home
void ZakoAI_Type03_0E_49_EndKnockback_80053460(Zako *z) {
    u32 flags;

    flags = z->flags.w;
    if ((flags >> 0x14) & 1) {
        z->flags.w = flags & 0xFFEFFFFF;
        z->radius = 0x5A;
        z->height = 0xE4;

        if ((Zako_SeesPlayer_800567D8(z, 0x5A, 0xB50, 0x600) != 0) && (z->type == 0x49)) {
            z->state = ZAKO_T49_STATE_HOPS;
            z->unk8F = 0;
            Zako_SetVelY_8005327C(z, -0x2A);
            return;
        }

        ZakoAI_Type03_0E_49_EnterGoHome_80052EF4(z);
        z->turnSpeed = 0x5B;
    }
}

// ZakoAI types 0x03/0x0E/0x49: go home (state 5) when outside the area unless in states 5/10/11/12
void ZakoAI_Type03_0E_49_LeashToArea_80053508(Zako *z) {
    u8 state;

    if (Zako_IsOutsideArea_80055390(z, 0) != 0) {
        state = z->state;
        if ((state != ZAKO_T03_0E_49_STATE_GO_HOME) && (state != ZAKO_T49_STATE_HOPS) && (state != ZAKO_T49_STATE_LEAP) && (state != ZAKO_T49_STATE_LEAP_END)) {
            ZakoAI_Type03_0E_49_EnterGoHome_80052EF4(z);
            z->turnSpeed = 0x5B;
        }
    }
}

// The handler for zako types 0x03, 0x0E, 0x49: D_800AF430_zakoHandlers[0x03], [0x0E], [0x49] all point here.
void ZakoAI_Type03_0E_49_80053570(Zako *p) {
    s32 v;
    AnimRange *r;
    s32 a;

    if (!((p->flags.w >> 3) & 1)) {
        ZakoAI_Type03_0E_49_Init_8005339C(p);
        p->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(p, p->radius);
    ZakoAI_Type03_0E_49_LeashToArea_80053508(p);
    ZakoAI_Type03_0E_49_EndKnockback_80053460(p);

    switch (p->state) {
    case ZAKO_T03_0E_49_STATE_WANDER:
        ZakoAI_Type03_0E_49_Wander_80053324(p);
        ZakoAI_Type03_0E_49_WatchForPlayer_80053284(p);
        break;
    case ZAKO_T03_0E_49_STATE_HOP:
        ZakoAI_Type03_0E_49_Hop_80053174(p);
        break;
    case ZAKO_T03_0E_49_STATE_CHASE:
        ZakoAI_Type03_0E_49_Chase_80053008(p);
        ZakoAI_Type03_0E_49_UpdateHitSphere_80052E1C(p);
        break;
    case ZAKO_T03_0E_49_STATE_LEFT_AREA:
        ZakoAI_Type03_0E_49_EnterGoHome_80052EF4(p);
        p->turnSpeed = 0x5B;
        break;
    case ZAKO_T03_0E_49_STATE_GO_HOME:
        ZakoAI_Type03_0E_49_WalkHome_80052D90(p);

        if (Obj_Countdown_800558AC(p, -1) == 0) {
            ZakoAI_Type03_0E_49_WatchForPlayer_80053284(p);
        }
        break;
    case ZAKO_T03_0E_49_STATE_SLIDE_BACK:
        v = D_800E78AC_zakoValue2;
        if (v != 0) {
            v = -v;
        } else {
            v = -0x1E;
        }

        Zako_StepSpeedRamp_80056DE4(p, 0, 0, v);

        if (!(p->flags.h[1] & 1)) {
            p->posX -= (p->dir.vx * (p->unkA8 >> 3)) >> 12;
            p->posZ -= (p->dir.vz * (p->unkA8 >> 3)) >> 12;
            p->posY = Zako_GetGroundY_80056C78(p, 0, 0, 0);
        } else {
            p->state = ZAKO_T03_0E_49_STATE_RUN_AWAY;
        }

        if (p->countdown != 0) {
            p->countdown--;
        }
        break;
    case ZAKO_T03_0E_49_STATE_RUN_AWAY:
        Zako_RunFromPlayer_80056148(p, 8);
        Zako_WalkOnGround_80056364(p, 0x40);

        if (Obj_Countdown_800558AC(p, -1) == 0) {
            p->turnSpeed = 0x5B;
            p->state = ZAKO_T03_0E_49_STATE_WANDER;
        }
        break;
    case ZAKO_T49_STATE_HOPS:
        Zako_TurnToPlayer_8005698C(p);

        if (Zako_FallToGround_800564AC(p) != 0) {
            p->unk8F++;
            Obj_PlaySE_80055424(p, 0x45);

            if (p->unk8F < 2) {
                Zako_SetVelY_8005327C(p, -0x34);
            } else {
                ZakoAI_Type03_0E_49_StartLeap_800530F0(p);
            }
        }

        p->velY += 10;
        break;
    case ZAKO_T49_STATE_LEAP:
        Zako_ClampAnimFrame_800570F4(p, p->animTable[p->anim].end);

        if (Zako_PopHitResult_8005830C(p, 0) == CONTACT_ATTACK_LANDED) {
            p->flags.w |= 1;
            Zako_DisableCollision_80051E54(p);
        }

        if (!(p->flags.w & 1)) {
            p->hit[0] = Zako_AddHitSphereNear_80058240(p, 0x5F, p->rootTrans[0], p->rootTrans[1], p->rootTrans[2], 1, 0x202);
        }

        if (Zako_UpdateLeap_800572EC(p) != 0) {
            r = p->animTable;
            p->state = ZAKO_T49_STATE_LEAP_END;
            p->anim = 3;
            a = r[3].start;
            p->turnSpeed = 0x5B;
            p->flags.w &= ~1;
            p->unkA8 = 0x50;
            p->animFrame = a;
            p->flags.w &= ~0x10000;
            Zako_EnableCollision_80051DEC(p);
            Obj_PlaySE_80055424(p, 0x45);
            Zako_SpawnEffect_80057524(p, EFFECT_PUFF_SMALL, 0, 0, 0);
            p->radius = 0x5A;
            p->height = 0xE4;
        }
        break;
    case ZAKO_T49_STATE_LEAP_END:
        if (!(p->flags.h[1] & 1)) {
            Zako_StepSpeedRamp_80056DE4(p, 0, 0, 2);
            Zako_SetForwardVel_80056220(p, p->unkA8 >> 3);
            Zako_WalkSnap_80055480(p);
        }

        if (p->animFrame >= p->animTable[p->anim].end) {
            ZakoAI_Type03_0E_49_EnterGoHome_80052EF4(p);
        }
        break;
    }

    if (p->type == 0x49 && p->state != ZAKO_T49_STATE_LEAP && p->homeY + 0x266 < p->posY) {
        Zako_Defeat_80051F3C(p);
    }
}

// ---- Types 0x05, 0x21, 0x31 ----------------------------------------------

// ZakoAI types 0x05/0x21/0x31: SE 0xA1 once each time unkA8 turns positive (orbitAngle is the latch)
void ZakoAI_Type05_21_31_ChargeSE_800539D4(Zako *z) {
    if (z->unkA8 > 0) {
        if (z->orbitAngle == 0) {
            Obj_PlaySE_80055424(z, SE_ZAKO_TYPE05_21_31_CHARGE);
            z->orbitAngle = 1;
        }
    } else if (z->orbitAngle != 0) {
        z->orbitAngle = 0;
    }
}

// ZakoAI types 0x05/0x21/0x31: spin-up (spinUp!=0, +0x22 to 0x2AA) or spin-down (-0x16 to 0) of turnStep, keeps turnLeft=1
void ZakoAI_Type05_21_31_Spin_80053A3C(Zako *z, s32 spinUp) {
    z->turnLeft = 1;

    if (spinUp != 0) {
        if (z->turnStep < 0x2AA) {
            z->turnStep += 0x22;
        }
    } else {
        z->turnStep -= 0x16;
        if (z->turnStep < 0) {
            z->turnStep = 0;
        }
    }
}

// ZakoAI types 0x05/0x21/0x31: accelerate unkA8 by 10 (+10*unk8F once positive), cap 0x190
void ZakoAI_Type05_21_31_Accelerate_80053A8C(Zako *z) {
    s16 speed;

    speed = z->unkA8 + 0xA;
    z->unkA8 = speed;

    if (speed > 0) {
        z->unkA8 = speed + z->unk8F * 0xA;
    }

    if (z->unkA8 >= 0x191) {
        z->unkA8 = 0x190;
    }
}

// ZakoAI types 0x05/0x21/0x31: radius 0xA0 hit sphere at posY-0x72; on result 6 makes a positive unkA8 negative and adds no sphere that frame
void ZakoAI_Type05_21_31_UpdateHitSphere_80053AE0(Zako *z) {
    s32 speed;

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        speed = z->unkA8;
        if (speed > 0) {
            z->unkA8 = -speed;
        }

        return;
    }

    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xA0, z->posX, (z->posY - 0x72), z->posZ, z->attack, z->collFlags);
}

void Zako_SetVelTowardPlayer_80053B64(Zako *z, s32 speed) {
    s16 dir[3];

    dir[0] = D_800EC2A0_player.posX - z->posX;
    dir[1] = 0;
    dir[2] = D_800EC2A0_player.posZ - z->posZ;
    VectorNormalSS(dir, dir);
    z->velX = (dir[0] * speed) >> 12;
    z->velZ = (dir[2] * speed) >> 12;
}

// ZakoAI types 0x05/0x21/0x31: state 1, anim 0, head home at speed 8
void ZakoAI_Type05_21_31_EnterReturnHome_80053BF8(Zako *z) {
    z->state = ZAKO_T05_21_31_STATE_WALK_HOME;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    Zako_MoveTowardHome_80055694(z, 8, 0);
}

// ZakoAI types 0x05/0x21/0x31 hit check: on contact kind 0xB only a hitter with (attack & 0xFF00) == 0x800 hurts (Zako_TakeHit_80052600 + Zako_PlayHitEffect_80052884); other attack hits spark (Zako_SpawnDeflectSparks_8005746C), SE 0x67, push it back (unkA8 = -0x140) and add 1 to unk8F
s32 ZakoAI_Type05_21_31_CheckHit_80053C34(Zako *z) {
    if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        if ((Collision_GetShape_800721D0(z->contact & CONTACT_NODE_MASK)->attack & 0xFF00) == 0x800) {
            Zako_TakeHit_80052600(z);
            Zako_PlayHitEffect_80052884(z);
            return 1;
        }

        Zako_SpawnDeflectSparks_8005746C(z, 0, 0x72, 0);
        Obj_PlaySE_80055424(z, 0x67);
        z->unkA8 = -0x140;
        z->unk8F++;
        return 0;
    }

    return 0;
}

// ZakoAI types 0x05/0x21/0x31: enter state 3 (charge, anim 2), reset turnStep/unkA8/unk8F/orbitAngle
void ZakoAI_Type05_21_31_EnterCharge_80053CD4(Zako *z) {
    u16 frame;
    z->state = ZAKO_T05_21_31_STATE_CHARGE;
    z->anim = 2;
    frame = z->animTable[2].end;
    z->turnStep = 0;
    z->unkA8 = 0;
    z->unk8F = 0;
    z->orbitAngle = 0;
    z->animFrame = frame - 1;
}

// ZakoAI types 0x05/0x21/0x31: if the player is inside the home area enter state 2 (delayCharge) or state 3 facing the player; SE 0x6F/0x63
s32 ZakoAI_Type05_21_31_SpotPlayer_80053D08(Zako *z, s32 delayCharge) {
    if (Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->areaRadius) != 0) {
        return 0;
    }

    if (delayCharge != 0) {
        z->state = ZAKO_T05_21_31_STATE_WIND_UP;
        z->anim = 5;
        z->animFrame = z->animTable[5].start;
    } else {
        ZakoAI_Type05_21_31_EnterCharge_80053CD4(z);
        z->heading = Math_AngleXZ_80046360(D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ);
        z->dir.vx = rcos(z->heading);
        z->dir.vz = rsin(z->heading);
    }

    if ((z->flags.b[3] & 3) == 2) {
        Obj_PlaySE_80055424(z, 0x6F);
    } else {
        Obj_PlaySE_80055424(z, SE_ZAKO_TYPE05_21_31_SPOT);
    }

    z->flags.w &= ~ZAKO_FLAG_HITTABLE;
    return 1;
}

// ZakoAI types 0x05/0x21/0x31: flags |= 0x1000, state 8 (spin down)
void ZakoAI_Type05_21_31_EnterSpinDown_80053E04(Zako *z) {
    z->flags.w |= ZAKO_FLAG_HITTABLE;
    z->state = ZAKO_T05_21_31_STATE_SPIN_DOWN;
}

void ZakoAI_Type05_21_31_Init_80053E1C(Zako *z) {
    z->shadowSize = 0x32;
    z->turnSpeed = 0xB6;
    z->collFlags = -0x7DFE;
    z->radius = 100;
    z->height = 0xE4;
    z->attack = 1;
    z->loopSE = -1;
    z->drops = 2;
    z->flags.w &= ~ZAKO_FLAG_HITTABLE;
    z->hitAnim = 1;

    if (z->type == 0x31) {
        z->flags.w = (z->flags.w & ~ZAKO_FLAG_HIT_KIND_MASK) | ZAKO_FLAG_DEFEAT_EXPLOSION;
    }

    z->state = ZAKO_T05_21_31_STATE_IDLE;
    z->anim = 4;
    z->animFrame = z->animTable[4].start;
}

// The handler for zako types 0x05, 0x21, 0x31: D_800AF430_zakoHandlers[0x05], [0x21], [0x31] all point here.
void ZakoAI_Type05_21_31_80053EB8(Zako *o) {
    u16 r;
    u16 t;

    if (!((o->flags.w >> 3) & 1)) {
        ZakoAI_Type05_21_31_Init_80053E1C(o);
        o->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(o, o->radius);

    if (ZakoAI_Type05_21_31_CheckHit_80053C34(o) != 0)
        return;

    switch (o->state) {
    case ZAKO_T05_21_31_STATE_WALK_HOME:
        if (Zako_MoveToPoint_80055738(o, o->homeX, (s16)o->posY, o->homeZ, 8) != 0) {
            o->state = ZAKO_T05_21_31_STATE_IDLE;
            o->anim = 3;
            o->animFrame = o->animTable[o->anim].start;
            o->flags.w &= ~ZAKO_FLAG_HITTABLE;
        }

        Zako_WalkSnap_80055480(o);
        break;
    case ZAKO_T05_21_31_STATE_IDLE:
        if (o->anim == 3) {
            if (o->animFrame < o->animTable[o->anim].end)
                break;
            o->anim = 4;
            t = o->animTable[o->anim].start;
            o->unk8F = 0;
            o->animFrame = t;
            r = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = r;
            Obj_Countdown_800558AC(o, r >> 8);
            break;
        }

        if (ZakoAI_Type05_21_31_SpotPlayer_80053D08(o, 1) != 0)
            break;

        if (o->unk8F == 0) {
            o->animFrame = o->animTable[o->anim].start;
        } else if (o->animFrame == o->animTable[o->anim].end) {
            o->unk8F = 0;
            r = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = r;
            Obj_Countdown_800558AC(o, r >> 8);
        }

        if (Obj_Countdown_800558AC(o, -1) == 0)
            o->unk8F = 1;
        break;
    case ZAKO_T05_21_31_STATE_WIND_UP:
        if (o->animFrame >= o->animTable[o->anim].end)
            ZakoAI_Type05_21_31_EnterCharge_80053CD4(o);
        break;
    case ZAKO_T05_21_31_STATE_CHARGE:
        Zako_SpawnEffect_80057524(o, EFFECT_PUFF_SMALL, 0, 0, 0);
        ZakoAI_Type05_21_31_Accelerate_80053A8C(o);
        Zako_SetVelTowardPlayer_80053B64(o, o->unkA8 >> 3);
        ZakoAI_Type05_21_31_Spin_80053A3C(o, 1);
        ZakoAI_Type05_21_31_ChargeSE_800539D4(o);
        Zako_ClampAnimFrame_800570F4(o, o->animTable[o->anim].end);

        if (Zako_IsOutsideArea_80055390(o, 0x32) != 0)
            ZakoAI_Type05_21_31_EnterSpinDown_80053E04(o);
        else if (Zako_WalkOnGround_80056364(o, 0x40) == 0)
            o->unkA8 *= -1;
        ZakoAI_Type05_21_31_UpdateHitSphere_80053AE0(o);
        break;
    case ZAKO_T05_21_31_STATE_SPIN_DOWN:
        ZakoAI_Type05_21_31_Spin_80053A3C(o, 0);

        if (o->turnStep == 0) {
            o->state = ZAKO_T05_21_31_STATE_UNWIND;
            o->anim = 2;
            o->animFrame = o->animTable[2].end - 2;
        }
        break;
    case ZAKO_T05_21_31_STATE_UNWIND:
        o->animFrame -= 2;
        if (o->animTable[o->anim].start >= o->animFrame)
            ZakoAI_Type05_21_31_EnterReturnHome_80053BF8(o);
        break;
    }
}

// ---- The other handlers --------------------------------------------------

// plays a random SE 0x70/0x71 at frame start+8 of anim 0 while Spike is within the 0x600 box; ZakoAI_Type4D_800542E0 + 10 BNS handlers
void Zako_PlayCycleSE_80054240(Zako *z) {
    u16 r;

    if (z->anim == 0) {
        if (Player_IsWithinBoxXYZ_80056ECC(z, 0x600) != 0) {
            if (z->animFrame == z->animTable[z->anim].start + 8) {
                r = (D_800AE9D0_rand1 * 5) + 1;
                D_800AE9D0_rand1 = r;

                if ((r >> 8) & 1) {
                    Obj_PlaySE_80055424(z, 0x70);
                } else {
                    Obj_PlaySE_80055424(z, 0x71);
                }
            }
        }
    }
}

void ZakoAI_Type4D_800542E0(Zako *z) {
    if (!((z->flags.w >> 3) & 1)) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->radius = 0x5A;
        z->attack = 0x201;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        z->height = 0x1C;
        z->hitAnim = 3;
        z->anim = 0;
        z->homeY -= 0xC8;
        z->posY = z->homeY;
        z->animFrame = z->animTable[0].start;
        Zako_InitOrbit_80055F3C(z, 8);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->state == ZAKO_T4D_STATE_CIRCLE) {
        Zako_OrbitHome_80055E8C(z, 8);
        Zako_ReturnToHomeY_80055BBC(z, 8);
        Zako_MoveAboveGround_80056400(z, 0x14);
    }

    Zako_PlayCycleSE_80054240(z);
}

void ZakoAI_Type0D_800543D0(Zako *z) {
    switch (D_800EC410_game.stage) {
    case STAGE_CRYPTIC_RELICS:
    case STAGE_ATTRACT_DEMO:
        func_8013D2BC();
        break;
    case STAGE_SPECTER_LAND_D:
        func_8013D630();
        break;
    case STAGE_TRICK_CASTLE:
        func_801424D4();
        break;
    case STAGE_GREAT_WALL:
        func_8013D7AC();
        break;
    default:
        ZakoAI_SetupOnly_80055348(z);
        break;
    }
}

// The handler for zako types 0x10, 0x4B: D_800AF430_zakoHandlers[0x10], [0x4B] all point here.
void ZakoAI_Type10_4B_80054474(Zako *z) {
    switch (D_800EC410_game.stage) {
    case STAGE_DARK_RUINS:
        func_8013F408();
        break;
    case STAGE_PRIMITIVE_OCEAN:
        func_80140984();
        break;
    case STAGE_DEXTERS_ISLAND:
        func_80141760();
        break;
    case STAGE_URBAN_CITY:
        func_801405CC();
        break;
    case STAGE_SPECTERS_FACTORY:
        if (D_800EC410_game.room < 0x3B) {
            func_8013E150();
        } else {
            func_8013E074();
        }
        break;
    case STAGE_SPECTER_LAND_F:
        func_8013E02C();
        break;
    default:
        ZakoAI_SetupOnly_80055348(z);
        break;
    }
}

void ZakoAI_Type13_8005456C(Zako *z) {
    switch (D_800EC410_game.stage) {
    case STAGE_FROZEN_OCEAN:
        func_8013F2E0();
        break;
    case STAGE_ICICLE_CAVE:
        func_8013F460();
        break;
    case STAGE_MONKEY_HOT_SPRINGS:
        func_80140348();
        break;
    default:
        ZakoAI_SetupOnly_80055348(z);
        break;
    }
}

void ZakoAI_Type14_80054608(Zako *z) {
    switch (D_800EC410_game.stage) {
    case STAGE_SPECTERS_FACTORY:
        func_8013F7E0();
        break;
    case STAGE_DARK_RUINS:
        func_8013EF54();
        break;
    case STAGE_TRANQUIL_TEMPLE:
        func_8013F08C();
        break;
    default:
        ZakoAI_SetupOnly_80055348(z);
        break;
    }
}

void ZakoAI_Type26_8005469C(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_ICICLE_CAVE:
        func_8013E778();
        break;
    case STAGE_MONKEY_HOT_SPRINGS:
        func_8013FAEC();
        break;
    }
}

void ZakoAI_Type28_800546FC(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_RAINING_LAKE:
        func_8013DF54();
        break;
    case STAGE_DINOSAUR_VALLEY:
        func_80140880();
        break;
    case STAGE_DEXTERS_ISLAND:
        func_8014116C();
        break;
    case STAGE_PRIMITIVE_OCEAN:
        func_8013F504();
        break;
    }
}

// The handler for zako types 0x12, 0x17: D_800AF430_zakoHandlers[0x12], [0x17] all point here.
void ZakoAI_Type12_17_800547A0(Zako *z) {
    switch (D_800EC410_game.stage) {
    case STAGE_ICICLE_CAVE:
        func_8013FCE0();
        break;
    case STAGE_TV_TOWER:
        func_80141CFC();
        break;
    default:
        ZakoAI_SetupOnly_80055348(z);
        break;
    }
}

void ZakoAI_Type47_80054810(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_TRICK_CASTLE:
        func_8013FB20();
        break;
    case STAGE_SPECTER_LAND_D:
        func_8013D810();
        break;
    }
}

void ZakoAI_Type0F_80054870(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_PRIMITIVE_BEACH:
        func_8013DB38();
        break;
    case STAGE_PRIMITIVE_OCEAN:
        func_801403E0();
        break;
    case STAGE_CRYPTIC_RELICS:
    case STAGE_ATTRACT_DEMO:
        func_8013D714();
        break;
    case STAGE_TRICK_CASTLE:
        func_80141FDC();
        break;
    case STAGE_SPECTER_LAND_D:
        func_8013EA6C();
        break;
    }
}

// The handler for zako types 0x30, 0x3B: D_800AF430_zakoHandlers[0x30], [0x3B] all point here.
void ZakoAI_Type30_3B_80054914(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_DEXTERS_ISLAND:
        func_80140264();
        break;
    case STAGE_DINOSAUR_VALLEY:
        func_8013EED0();
        break;
    case STAGE_PRIMITIVE_OCEAN:
        func_8013FF9C();
        break;
    case STAGE_TRANQUIL_TEMPLE:
        func_8013D1BC();
        break;
    }
}

void ZakoAI_Type1D_800549B8(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_ATTRACT_DEMO:
    case STAGE_PRIMITIVE_BEACH:
        func_8013D67C();
        break;
    case STAGE_PRIMITIVE_OCEAN:
        func_8013E8B4();
        break;
    }
}

// Clears from a room kill mask the spawner bit of the parent of every active type 0x68/0x69 slot; caller Zako_SaveRoomKills_800509EC
void Zako_UnmarkParentKills_80054A28(s32 *killMask) {
    s32 i;

    i = D_800E78A0_zakoCount - 1;
    if (i >= 0) {
        do {
            if (((D_800E6A20_zako[i].flags.w >> 4) & 1) &&
                ((D_800E6A20_zako[i].type - 0x68) < 2U)) {
                *killMask &= ~(1 << D_800E6A20_zako[D_800E6A20_zako[i].parent].spawner);
            }

            i--;
        } while (i >= 0);
    }
}

// The handler for zako types 0x67, 0x68, 0x69: D_800AF430_zakoHandlers[0x67], [0x68], [0x69] all point here. Seen in game: slots of types 0x67 and 0x68 both ran it in room 0x0D.
void ZakoAI_Type67to69_80054ADC(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_DARK_RUINS:
        func_8013D484();
        break;
    case STAGE_URBAN_CITY:
    case STAGE_ATTRACT_DEMO:
        func_8013FE8C();
        break;
    }
}

// The handler for zako types 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E: D_800AF430_zakoHandlers[0x59], [0x5A], [0x5B], [0x5C], [0x5D], [0x5E] all point here. Seen in game: slots of types 0x59 and 0x5C both ran it in room 0x13.
void ZakoAI_Type59to5E_80054B58(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_MONKEY_HOT_SPRINGS:
        func_8013EFBC();
        break;
    case STAGE_SPECTER_LAND_F:
        func_8013E340();
        break;
    case STAGE_BUZZ_ATTACK_1:
    case STAGE_BUZZ_ATTACK_2:
        ZakoAI_Type59to5E_Update_8013D770();
        break;
    }
}

void ZakoAI_Type6A_80054BEC(Zako *z) {
    if (D_800EC410_game.stage == STAGE_URBAN_CITY) {
        func_8013F4F4();
    } else {
        ZakoAI_SetupOnly_80055348(z);
    }
}

void ZakoAI_Type08_80054C3C(void) {
    if (D_800EC410_game.stage == STAGE_SPECTER_LAND_F) {
        func_80140800();
    }
}

void ZakoAI_Type2F_80054C7C(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_DINOSAUR_VALLEY:
    case STAGE_ATTRACT_DEMO:
        func_8013FC98();
        break;
    case STAGE_TRANQUIL_TEMPLE:
        func_8013EA38();
        break;
    case STAGE_BUZZ_ATTACK_1:
    case STAGE_BUZZ_ATTACK_2:
        ZakoAI_Type2F_Update_8013DAEC();
        break;
    }
}

void ZakoAI_Type19_80054D00(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_JUNGLE_RIVER:
        func_80140F9C();
        break;
    case STAGE_PRIMITIVE_BEACH:
        func_8013DE74();
        break;
    case STAGE_ICICLE_CAVE:
        func_8013ED60();
        break;
    case STAGE_GREAT_WALL:
        func_8013EB9C();
        break;
    case STAGE_SPECTER_LAND_F:
        func_8013E774();
        break;
    case STAGE_SPECTERS_FACTORY:
        func_8013FA2C();
        break;
    }
}

void ZakoAI_Type3C_80054DB4(void) {
    if (D_800EC410_game.stage == STAGE_TRICK_CASTLE) {
        func_8013EA4C();
    }
}

void ZakoAI_Type3E_80054DF4(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_JUNGLE_RIVER:
        func_801407F8();
        break;
    case STAGE_URBAN_CITY:
        func_8013DA5C();
        break;
    }
}

void ZakoAI_Type44_80054E54(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_FROZEN_OCEAN:
        func_8013E38C();
        break;
    case STAGE_ICICLE_CAVE:
        func_8013EF7C();
        break;
    }
}

void ZakoAI_Type38_80054EB4(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_FROZEN_OCEAN:
        func_8013EA18();
        break;
    case STAGE_ICICLE_CAVE:
        func_8013D51C();
        break;
    case STAGE_MONKEY_HOT_SPRINGS:
        func_8013ECD4();
        break;
    }
}

void ZakoAI_Type50_80054F40(void) {
    if (D_800EC410_game.stage == STAGE_JUNGLE_RIVER) {
        func_8013F71C();
    }
}

void ZakoAI_Type52_80054F80(void) {
    if ((D_800EC410_game.stage == STAGE_JUNGLE_RIVER) || (D_800EC410_game.stage == STAGE_ATTRACT_DEMO)) {
        func_801402E8();
    }
}

void ZakoAI_Type57_80054FC8(void) {
    if (D_800EC410_game.stage != STAGE_DEXTERS_ISLAND) {
        if (D_800EC410_game.stage == STAGE_TRICK_CASTLE) {
            func_8013F740();
        }
    } else {
        func_8013E200();
    }
}

void ZakoAI_Type32_80055020(void) {
    switch (D_800EC410_game.stage) {
    case STAGE_JUNGLE_RIVER:
    case STAGE_ATTRACT_DEMO:
        func_801411B8();
        break;
    case STAGE_PRIMITIVE_OCEAN:
        func_8013EAF8();
        break;
    case STAGE_TRICK_CASTLE:
        func_8013FF2C();
        break;
    }
}

void ZakoAI_Type27_800550AC(void) {
    if (D_800EC410_game.stage == STAGE_DEXTERS_ISLAND) {
        func_8013E6BC();
    }
}

// The handler for zako types 0x42, 0x4C: D_800AF430_zakoHandlers[0x42], [0x4C] all point here.
void ZakoAI_Type42_4C_800550EC(void) {
    if (D_800EC410_game.stage != STAGE_SPECTERS_FACTORY) {
        if (D_800EC410_game.stage == STAGE_TV_TOWER) {
            func_801407DC();
        }
    } else {
        func_8013EEB4();
    }
}

void ZakoAI_Type06_80055144(void) {
    if (D_800EC410_game.stage == STAGE_TV_TOWER) {
        func_801412FC();
    } else {
        // Called with no argument (the definition takes the enemy): the shipped code passes none.
        ((void (*)(void))ZakoAI_SetupOnly_80055348)();
    }
}

// The handler for zako types 0x3A, 0x43: D_800AF430_zakoHandlers[0x3A], [0x43] all point here.
void ZakoAI_Type3A_43_80055194(Zako *o) {
    SVECTOR pos;
    SVECTOR v;
    void (*fn)(s32, s32, s32);

    if (!((o->flags.w >> 3) & 1)) {
        if (o->type == 0x43) {
            o->hitAnim = 1;
            o->shadowSize = 100;
            o->height = 0x104;
            o->flags.w &= ~ZAKO_FLAG_HITTABLE;
            o->radius = 100;
        } else {
            o->shadowSize = 0;
            o->flags.w = (o->flags.w & ~ZAKO_FLAG_HITTABLE) | ZAKO_FLAG_WIDE_CULL;
        }

        if (o->pathLen != 0) {
            Zako_WarpToPathPoint_80058658(PTOI(int, o), 0);
            Zako_FacePathPoint_8005868C(o, 1);
        }

        o->anim = 0;
        o->animFrame = o->animTable[0].start;
        o->flags.w |= ZAKO_FLAG_INIT;
    }

    if ((o->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        if (D_800EC410_game.room == ROOM_AMUSEF4) {
            fn = D_8013D6B8_room51BreakBurst;
        } else if (D_800EC410_game.room == ROOM_AMUSEF5) {
            fn = D_8013D6B8_room52BreakBurst;
        } else {
            fn = D_80141418_type3A_43BreakBurst;
        }

        fn((s16)o->posX, (s16)o->posY, (s16)o->posZ);
        Zako_Defeat_80051F3C(o);
        memset(&v, 0, 8);
        v.vx = o->posX;
        v.vy = o->posY - 0x40;
        v.vz = o->posZ;
        pos = v;
        Items_Drop_80083B78(ITEM_LIFE, &pos, 2, 0);
        Obj_PlaySE_80055424(o, 0x69);
        Obj_PlaySE_80055424(o, 0x7A);
    }
}

// The handler for zako types 0x0C, 0x2A, 0x33, 0x53, 0x66, 0x6D, 0x6E, 0x72: D_800AF430_zakoHandlers[0x0C], [0x2A], [0x33], [0x53], [0x66], [0x6D], [0x6E], [0x72] all point here. It only sets the enemy up once (shadow size, turn speed, first animation frame) and does nothing else.
void ZakoAI_SetupOnly_80055348(Zako *z) {
    u16 frame;

    if (!((z->flags.w >> 3) & 1)) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->anim = 0;
        frame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
        z->animFrame = frame;
    }
}
