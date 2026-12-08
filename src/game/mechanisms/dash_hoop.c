// dash_hoop.c: the Dash Hoop gadget (right-stick spin charges it; past 0x140 it dashes, spawning three
// attack shapes round Spike), 0x800987C0-0x80099088, DashHoop_Update and DashHoop_Draw. One of the
// developers' original files, recovered from the link layout: nop padding closes the text on both sides
// (1 word after Countdown_Draw, 2 before TimeNet_InitModel at 0x80099090); no data of its own.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Sound_ScaleSEVolume_80087C7C
#include "ctx.h"
#include "pad.h"
#include "player.h"
#include "game.h"
#include "gadget.h"
#include "collision.h"
#include "sound.h"
#include "matrix.h"
#include "effect.h"
#include "roommodel.h"
#include "libgte.h"
#include "libc.h"

// Declared as taking unused, handle, num and den as s32 (the definition takes them as s16): the shipped code in this
// file needs it.
s32 Sound_ScaleSEVolume_80087C7C(s32 unused, s32 handle, s32 num, s32 den);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
#ifndef APE_NATIVE
extern RigidModelHdr *D_800EC160_dashHoopModel; // D_800EC120_gadgetModels[4].model
#endif

// The scratchpad as DashHoop_Update uses it (0x1F800000).
typedef struct HoopScratch {
    u8 pad0[0x28];
    MATRIX m;
    u8 pad48[0x1E];
    u16 rightMag;                       // copy of pad.rightMag (0 when Game.inputLock == 0xB or with no cookies)
    u8 pad68[0x10];
    s16 rightSpin;                      // copy of pad.rightSpin
    u8 pad7A[2];
    u16 rightTravel;                    // copy of pad.rightTravel
} HoopScratch;

// The scratchpad as DashHoop_Draw uses it (0x1F800000).
typedef struct HoopDrawScratch {
    u8 pad0[0x18];
    VECTOR v;
    MATRIX m;
} HoopDrawScratch;

void DashHoop_Draw_80098EAC(void);

static inline CollisionShape *spawn(s32 ang) {
    CollisionShape *o;
    s32 sn;
    s32 cs;
    s32 m;

    o = Collision_AllocShape_80072280();
    if (o != 0) {
        sn = rsin(ang);
        cs = rcos(ang);
        m = D_800F51E0_gadgets.u.dashHoop.charge;
        o->dir.vx = cs;
        o->dir.vy = 0;
        o->dir.vz = sn;
        o->x = D_800EC2A0_player.posX + ((cs * m) >> 14);
        o->y = D_800EC2A0_player.posY - 0x80;
        o->z = D_800EC2A0_player.posZ + ((sn * m) >> 14);
        o->radius = 0x80;
        o->attack = 0x12;
        o->flags = COLLSHAPE_KNOCK_AIRBORNE | 1;
        Collision_Set_80071EA4(6, o, (CollisionOwner *)&D_800EC2A0_player);
    }

    return o;
}

void DashHoop_Update_800987C0(void) {
    SVECTOR v;
    HoopScratch *sc;
    Gadgets *f;
    Player *p;
    CollisionShape *o;
    s32 d;
    s32 a;
    s32 flag;
    Gadgets *g;
    s32 e;
    s32 ang;
    s32 cs;

    #ifdef APE_NATIVE
    sc = (HoopScratch *)(uintptr_t)psx_scratchpad;
    #else
    sc = (HoopScratch *)0x1F800000;
    #endif

    if (D_800EC410_game.freezeFlags & FREEZE_PLAYER) {
        DashHoop_Draw_80098EAC();
        return;
    }

    if (D_800EC410_game.inputLock == INPUT_LOCKED || D_800EC388_playerCookies == 0) {
        sc->rightMag = 0;
        sc->rightTravel = 0;
        sc->rightSpin = 0;
    } else {
        sc->rightMag = D_800E53E0_pad.rightMag;
        sc->rightSpin = D_800E53E0_pad.rightSpin;
        sc->rightTravel = D_800E53E0_pad.rightTravel;
    }

    f = &D_800F51E0_gadgets;
    switch (f->u.dashHoop.dashing) {
    default:
    case 0:
        if (f->u.dashHoop.voiceSpin != -1) {
            Sound_StopSE_80088144(SE_DASH_HOOP_1, f->u.dashHoop.voiceSpin);
            f->u.dashHoop.voiceSpin = -1;
        }

        if (f->u.dashHoop.voiceDash != -1) {
            Sound_StopSE_80088144(SE_DASH_HOOP_2, f->u.dashHoop.voiceDash);
            f->u.dashHoop.voiceDash = -1;
        }

        Matrix_Identity_8004639C(&sc->m);
        f->u.dashHoop.dashStart = 0;

        if (Gadget_CanUse_8007CAA8(4)) {
            f->u.dashHoop.stickX = (D_800E53E0_pad.rightWorld.vx * sc->rightMag) >> 13;
            sc->m.t[0] = f->u.dashHoop.stickX;
            f->u.dashHoop.stickZ = (D_800E53E0_pad.rightWorld.vz * sc->rightMag) >> 13;
            sc->m.t[2] = f->u.dashHoop.stickZ;
            d = f->u.dashHoop.charge;
            a = abs(sc->rightSpin);

            if (d > 0x140) {
                f->u.dashHoop.dashing = 1;
                f->u.dashHoop.dashStart = 1;

                if (f->u.dashHoop.voiceSpin == -1) {
                    f->u.dashHoop.voiceSpin = Sound_PlayLooped_800879B8(0, SE_DASH_HOOP_1);
                }
            }

            d = d + a - 8;
            if (d < 0) {
                d = 0;
            }

            D_800F51E0_gadgets.u.dashHoop.charge = d;
        } else {
            f->u.dashHoop.stickX = 0;
            f->u.dashHoop.stickZ = 0;
        }

        D_800F51E0_gadgets.u.dashHoop.unk1A = 0;
        CompMatrix(&sc->m, &D_800F47F0_poseMats[D_800EC160_dashHoopModel->bone], &sc->m);

        switch (D_800EC2FE_playerState) {
        case PLAYER_STATE_PRETEND:
        case PLAYER_STATE_PRETEND_HOLD:
        case PLAYER_STATE_PRETEND_END:
            Gadget_SetShown_8007CD6C(0);
            break;
        default:
            Gadget_SetShown_8007CD6C(1);
            DashHoop_Draw_80098EAC();
            break;
        }
        break;
    case 1:
        if (D_800EC2FE_playerState == 0x8D && f->u.dashHoop.voiceDash == -1) {
            f->u.dashHoop.voiceDash = Sound_PlayLooped_800879B8(0, SE_DASH_HOOP_2);
        }

        p = &D_800EC2A0_player;
        v.vx = p->posX;
        v.vy = p->posY;
        v.vz = p->posZ;
        Effect_Spawn_80069918(9, &v);
        flag = 0;
        o = (CollisionShape *)D_800F51E0_gadgets.u.dashHoop.hoops[0];
        if (o != 0 && (o->contact >> 28)) {
            flag = 1;
            p->velX -= o->dir.vx << 5;
            p->velZ -= o->dir.vz << 5;
            D_800F51E0_gadgets.u.dashHoop.charge -= 0x3C;
        }

        o = (CollisionShape *)D_800F51E0_gadgets.u.dashHoop.hoops[1];
        if (o != 0 && (o->contact >> 28)) {
            flag = 1;
            D_800EC2A0_player.velX -= o->dir.vx << 5;
            D_800EC2A0_player.velZ -= o->dir.vz << 5;
            D_800F51E0_gadgets.u.dashHoop.charge -= 0x3C;
        }

        o = (CollisionShape *)D_800F51E0_gadgets.u.dashHoop.hoops[2];
        if (o != 0 && (o->contact >> 28)) {
            flag = 1;
            D_800EC2A0_player.velX -= o->dir.vx << 5;
            D_800EC2A0_player.velZ -= o->dir.vz << 5;
            D_800F51E0_gadgets.u.dashHoop.charge -= 0x3C;
        }

        if (flag) {
            D_800EC2A0_player.velY += -0x8000;
            Player_SetState_80064268(PLAYER_STATE_FALL);
        }

        switch (D_800EC2FE_playerState) {
        case PLAYER_STATE_PRETEND:
        case PLAYER_STATE_PRETEND_HOLD:
        case PLAYER_STATE_PRETEND_END:
            Gadget_SetShown_8007CD6C(0);
            D_800F51E0_gadgets.u.dashHoop.charge = 0;
            break;
        default:
            Gadget_SetShown_8007CD6C(1);
            DashHoop_Draw_80098EAC();
            break;
        }

        e = D_800F51E0_gadgets.u.dashHoop.charge;
        e -= 3;
        if (e < 0) {
            D_800F51E0_gadgets.u.dashHoop.dashing = 0;
        } else {
            if (D_800F51E0_gadgets.u.dashHoop.voiceSpin != -1) {
                Sound_ScaleSEVolume_80087C7C(SE_DASH_HOOP_1, D_800F51E0_gadgets.u.dashHoop.voiceSpin, e * 8 + 0x200, 0x1000);
            }

            cs = (e << 8) / 320;
            if (cs > 0x78) {
                cs = 0x78;
            }

            Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, cs, 2);
        }

        g = &D_800F51E0_gadgets;
        g->u.dashHoop.charge = e;
        ang = D_800EC410_game.frame << 8;
        g->u.dashHoop.hoops[0] = spawn(ang);
        ang += 0x514;
        g->u.dashHoop.hoops[1] = spawn(ang);
        ang += 0x514;
        g->u.dashHoop.hoops[2] = spawn(ang);
        break;
    }
}

// Draws the Dash Hoop (called from DashHoop_Update_800987C0): model 4 on the right-stick
// offset while idle, model 12 spun by the frame counter and scaled by the charge while dashing. While dashing a green
// ring is seen round Spike; it stays when DashHoop_UpdateRingGlow is stubbed, so it is this model's; the help text calls it a shield: "Spin the Dash Hoop round and round to create a shield" (PAL .bin 0xC9E20).
void DashHoop_Draw_80098EAC(void) {
    #ifdef APE_NATIVE
    HoopDrawScratch *sc = (HoopDrawScratch *)(uintptr_t)psx_scratchpad;
    #else
    HoopDrawScratch *sc = (HoopDrawScratch *)0x1F800000;
    #endif
    Gadgets *g = &D_800F51E0_gadgets;
    GadgetModel *m;
    s32 scale;

    switch (g->u.dashHoop.dashing) {
    case 0:
        Matrix_Identity_8004639C(&sc->m);
        sc->m.t[0] = g->u.dashHoop.stickX;
        sc->m.t[1] = 0;
        sc->m.t[2] = g->u.dashHoop.stickZ;
        CompMatrix(&sc->m, &D_800F47F0_poseMats[D_800EC120_gadgetModels[4].model->bone], &sc->m);
        CompMatrix(&D_800E7980_viewMatrix, &sc->m, &sc->m);
        m = &D_800EC120_gadgetModels[4];
        break;
    case 1:
        sc->m = D_800E9D20_boneMats[D_800EC120_gadgetModels[4].model->bone];
        Matrix_RotateY_80014770(D_800EC410_game.frame * 250, &sc->m);
        scale = (g->u.dashHoop.charge << 2) + 0x1000;
        m = &D_800EC120_gadgetModels[12];
        sc->v.vx = scale;
        sc->v.vy = scale;
        sc->v.vz = scale;
        ScaleMatrixL(&sc->m, &sc->v);
        break;
    }

    Model_ProjectRigid_800161E0(m, &sc->m, D_800E7DC0_projVerts);
    Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)m);
}
