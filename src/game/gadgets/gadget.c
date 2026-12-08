// gadget.c: the gadgets (switching, loadouts, Slingshot lock-on and firing, Stun Club, Magic Punch,
// Water Net shot), Player_SetMode and the capture (net) animation, 0x8007A1E0-0x8007CDB4,
// Gadget_StopSounds .. Gadget_SetShown in address order. One of the developers' original files,
// recovered from the link layout: nop padding closes the text on both sides (3 words after
// Transition_SwapAndWipe, 3 before Target_Clear at 0x8007CDC0) and its rodata starts on a padded
// 16-byte boundary at D_800A5FD0.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Camera_CallVehicleHook_8004B5B0
#define DECLARES_Light_SetMode_80015D78
#define DECLARES_Monkey_CaughtVariant_80032E78
#define DECLARES_Pause_GetState_8007F634
#define DECLARES_Slingshot_DrawLockOnRing_80085ED8
#define DECLARES_Target_FindAlongDir_8007CE5C
#define DECLARES_VectorNormalSS
#define DECLARES_RotTrans
#define DECLARES_D_800EC2C4_playerPosX
#define DECLARES_D_800EC300_playerDir
#define DECLARES_D_800B4E30_idleAnim
#define DECLARES_D_800F47F0_poseMats
#define DECLARES_D_800EC1A0_waterNetModel
#include "ctx.h"
#include "pad.h"
#include "hud.h"
#include "game.h"
#include "camera.h"
#include "player.h"
#include "vehicle.h"
#include "gadget.h"
#include "collision.h"
#include "sound.h"
#include "matrix.h"
#include "effect.h"
#include "mem.h"
#include "roommodel.h"
#include "monkey.h"
#include "libgte.h"
#include "rccar.h"
#include "card.h"

// Declared as taking 2 arguments (the definition takes 3): the shipped code in this file needs it.
void Camera_CallVehicleHook_8004B5B0(int idx, int arg);

// Declared as taking r, g and b as s32 (the definition takes them as s16): the shipped code in this file needs it.
void Light_SetMode_80015D78(s32 mode, s32 r, s32 g, s32 b);

// Declared as returning s32 (the definition returns u16): the shipped code in this file needs it.
s32 Monkey_CaughtVariant_80032E78(void);

// Declared as returning s32 (the definition returns signed char): the shipped code in this file needs it.
s32 Pause_GetState_8007F634(void);

// Declared as taking x and y as s32 (the definition takes them as s16): the shipped code in this file needs it.
void Slingshot_DrawLockOnRing_80085ED8(s32 x, s32 y, s32 n);

// Declared as returning Vec3s * and taking pos and ref as void * (the definition returns SVECTOR * and takes VECTOR *
// and SVECTOR *): the shipped code in this file needs it.
Vec3s *Target_FindAlongDir_8007CE5C(void *pos, void *ref, s32 limit);

// Declared as returning s32 and taking v0 as void * and v1 as void * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern s32 VectorNormalSS(void *, void *);

// Declared as taking flag as VECTOR * (Sony's declaration in libgte.h: void RotTrans(SVECTOR *v0, VECTOR *v1, s32
// *flag)): the shipped code in this file needs it.
extern void RotTrans(SVECTOR *, VECTOR *, VECTOR *);

// The scratchpad as MagicPunch_Update uses it (0x1F800000).
typedef struct PunchScratch {
    u8 pad0[0x28];
    MATRIX m;
    PlayerAnimState *states;    // 0x48 Player_Update's scratch state table (PlayerScratch.states in player.c)
} PunchScratch;

// The player seen from D_800EC2C4_playerPosX (Player.posX, player + 0x24).
typedef struct PlayerFromPos {
    s32 x;
    s32 y;
    s32 z;
    u8 pad0C[0x30];
    Vec3s dir;                        // Player.dir (+0x60)
} PlayerFromPos;

// The idle animation state D_800B4E30_idleAnim points to (player mode 10).
typedef struct IdleAnimBuf {
    u8 pad0[0x80];
    s32 file;                           // 0x80 the 0xA000-byte buffer the idle animation file is read into
    s16 savedGadget;                    // 0x84 heldGadget when mode 10 started; restored when it ends
} IdleAnimBuf;

// The header of the player data file at 0x80103000.
typedef struct PlayerFileHdr {
    u8 pad0[0xB4];
    u16 captureAnimsOfs;                // 0xB4 word offset of the capture animation ranges (D_800B4E60_captureAnims)
    u16 unkB6;
    u16 captureAnimDataOfs;             // 0xB8 word offset of the capture model's animation data
} PlayerFileHdr;

// A capture animation's frame range: D_800B4E60_captureAnims[animId].
typedef struct CaptureAnimRange {
    u16 min;
    u16 max;
    s32 pad;
} CaptureAnimRange;

// The captured monkey's model: D_800F5170_captureModel.
typedef struct CaptureModel {
#ifdef APE_NATIVE
    void *model;                        // (SkinnedModel.model)
    void *colours;                      // (SkinnedModel.colours)
    void *prims;                        // (SkinnedModel.prims)
    void *bones;                        // (SkinnedModel.bones)
    void *verts;                        // (SkinnedModel.verts)
    MATRIX *boneMats;                   // (SkinnedModel.boneMats)
    void *animData;                     // (SkinnedModel.anim)
#else
    u8 pad0[0x14];
    MATRIX *boneMats;                   // 0x14 MATRIX * per bone
    void *animData;                     // 0x18 animation data (object header animData)
#endif
    u8 pad1C[0x24 - 0x1C];
    s32 posX;                           // 0x24 position x
    s32 posY;                           // 0x28 position y
    s32 posZ;                           // 0x2C position z
    u8 pad30[0x5C - 0x30];
    u16 animFrame;                      // 0x5C animation frame, wraps between captureAnims->min and max
    u16 animId;                         // 0x5E index into D_800B4E60_captureAnims (monkey.h animId)
    SVECTOR dir;                        // 0x60 facing direction (first vector of Matrix_FromDirYAxis)
    SVECTOR up;                         // 0x68 Y axis (second vector of Matrix_FromDirYAxis, as Player.yAxis)
} CaptureModel;

// A capture net joint: D_800B2220_captureNetJoints[6] / D_800B2268_captureNetJointsSwim[6].
typedef struct CaptureNetJoint {
    s16 bone;                           // 0x00 D_800E9D20_boneMats index whose matrix projects the point
    s16 vert;                           // 0x02 index of the projected vertex (8 bytes) the point overwrites
    SVECTOR point;                      // 0x04 point in bone space
} CaptureNetJoint;

// D_800EC1A0_waterNetModel read as the start of a run of gadget models: +0x6C is model 14's
// (D_800EC200_captureNetSwimModel) verts.
typedef struct GadgetModelRun {
    u8 pad0[0x6C];
    SVECTOR *unk6C;
} GadgetModelRun;

// Player.dir and Player.yAxis seen from D_800EC300_playerDir.
typedef struct PlayerAxes {
    s32 dir[2];                         // 0x00 Player.dir (0x800EC300 = player + 0x60)
    s32 up[38];                         // 0x08 Player.yAxis (player + 0x68)
} PlayerAxes;

// The translations of pose matrices 15 and 16 in D_800F47F0_poseMats.
typedef struct PoseMatTranslations {
    u8 pad0[0x1F4];
    s32 pose15TransX;                   // translation of D_800F47F0_poseMats[15]
    s32 pose15TransY;                   // translation of D_800F47F0_poseMats[15]
    s32 pose15TransZ;                   // translation of D_800F47F0_poseMats[15]
    u8 pad200[0x14];
    s32 pose16TransX;                   // translation of D_800F47F0_poseMats[16]
    s32 pose16TransY;                   // translation of D_800F47F0_poseMats[16]
    s32 pose16TransZ;                   // translation of D_800F47F0_poseMats[16]
} PoseMatTranslations;

#ifndef APE_NATIVE
// Declared as `PlayerFromPos D_800EC2C4_playerPosX` (player.h declares `s32 D_800EC2C4_playerPosX`): the shipped code
// in this file needs it.
extern PlayerFromPos D_800EC2C4_playerPosX;

// Declared as `PlayerAxes D_800EC300_playerDir` (player.h declares `u8 D_800EC300_playerDir[]`): the shipped code in
// this file needs it.
extern PlayerAxes D_800EC300_playerDir;
#endif

// Declared as `IdleAnimBuf *D_800B4E30_idleAnim` (player.h declares `struct IdleAnim *D_800B4E30_idleAnim`): the
// shipped code in this file needs it.
extern IdleAnimBuf *D_800B4E30_idleAnim;

// Declared as `PoseMatTranslations D_800F47F0_poseMats` (roommodel.h declares `MATRIX D_800F47F0_poseMats[]`): the
// shipped code in this file needs it.
extern PoseMatTranslations D_800F47F0_poseMats;

// Declared as `GadgetModelRun D_800EC1A0_waterNetModel` (gadget.h declares `GadgetModel D_800EC1A0_waterNetModel`): the
// shipped code in this file needs it. Slots 8 to 14 of D_800EC120_gadgetModels.
#ifndef APE_NATIVE
extern GadgetModelRun D_800EC1A0_waterNetModel;
#endif

#ifdef APE_NATIVE
void Slingshot_AddLockOn_8007A4EC(uintptr_t);
#else
void Slingshot_AddLockOn_8007A4EC(s32);
#endif
void Gadget_SaveLoadout_8007CA38(void);

// ---- Gadget sounds --------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
#ifndef APE_NATIVE
extern u8 D_800EC2BC_playerRootTrans;
#endif
extern s16 D_800F51E6_punchReach;
extern s16 D_800F5234_captureTimer;
extern s8 D_800F526B_gadgetButtonCross;
extern u8 D_800F5283_gadgetShown;
#ifndef APE_NATIVE
extern u16 D_800E555A_padRightState;
extern u16 D_800E555E_padRightFlick;
#endif
// (0, 0, -0x200, 0), copied by MagicPunch_Update_8007A574 into a local it never reads
SVECTOR D_800A5FD0 = { 0, 0, -512, 0 };
#ifndef APE_NATIVE
extern SVECTOR *D_800EC13C_timeNetVerts;
extern GadgetModel D_800EC130_timeNetModel;
extern GadgetModel D_800EC170_magicPunchArmModel;
extern GadgetModel D_800EC1C0_magicPunchFistModel;
extern s32 D_800EC1F0_waterNetShotModel[];
extern GadgetModel D_800EC200_captureNetSwimModel;
#endif
CaptureAnimRange *D_800B4E60_captureAnims = 0;
extern s32 D_800F5194_captureModelPos[];
CaptureNetJoint D_800B2268_captureNetJointsSwim[] = {
    { 16, 1, { 48, 0, 0, 0 } }, { 17, 7, { 48, 0, 0, 0 } }, { 6, 15, { -32, 96, -32, 0 } },
    { 6, 9, { -32, 96, 32, 0 } }, { 6, 0, { 32, 96, -32, 0 } }, { 6, 6, { 32, 96, 32, 0 } },
};
CaptureNetJoint D_800B2220_captureNetJoints[] = {
    { 16, 74, { 48, 0, 0, 0 } }, { 17, 79, { 48, 0, 0, 0 } }, { 6, 83, { -32, 96, -32, 0 } },
    { 6, 86, { -32, 96, 32, 0 } }, { 6, 82, { 32, 96, -32, 0 } }, { 6, 87, { 32, 96, 32, 0 } },
};

// Data other files use too (declared in their headers), defined in the file that owns it.
// The gadget model pool (gadget.h). The code binds and walks D_800EC410_game.gadgetModelCount entries, read from the
// player data file; 24 is the layout's: the pool runs to the next object, D_800EC2A0_player. The slots with names of
// their own (D_800EC130_timeNetModel .. D_800EC240_propellerFlyModel) are entries of this array, not objects.
GadgetModel D_800EC120_gadgetModels[24];
SlingLockOn D_800F5150_slingLockOns[3];
struct CaptureModel D_800F5170_captureModel;
GadgetModel D_800F4CF0_itemModels[24];

// Stops the sounds `gadget` left running (voices stored in
// D_800F51E0_gadgets, e.g. +0x48 for the Stun Club, +0x14/+0x16 for the Monkey
// Radar) with Sound_StopSE, then for any gadget the swim voice D_800F5290_swim.
// Callers: Gadget_Switch, Pause_Update (for the held gadget), Player_Draw and
// PlayerCond_EnterWater.
void Gadget_StopSounds_8007A1E0(s32 gadget) {
    switch (gadget) {
    case GADGET_PROPELLER:
        if (D_800F51E0_gadgets.u.propeller.playing != 0) {
            if (D_800F51E0_gadgets.u.propeller.playing & 1) {
                Sound_StopSE_80088144(SE_PROPELLER_1, D_800F51E0_gadgets.u.propeller.voiceA);
            }

            if (D_800F51E0_gadgets.u.propeller.playing & 2) {
                Sound_StopSE_80088144(SE_PROPELLER_2, D_800F51E0_gadgets.u.propeller.voiceB);
            }

            D_800F51E0_gadgets.u.propeller.playing = 0;
        }
        break;
    case GADGET_STUN_CLUB:
        if (D_800F51E0_gadgets.u.stunClub.voice != -1) {
            Sound_StopSE_80088144(SE_STUN_CLUB, D_800F51E0_gadgets.u.stunClub.voice);
            D_800F51E0_gadgets.u.stunClub.voice = -1;
        }
        break;
    case GADGET_RADAR:
        if (D_800F51E0_gadgets.u.radar.voiceSearch != -1) {
            Sound_StopSE_80088144(SE_RADAR_NO_SIGNAL, D_800F51E0_gadgets.u.radar.voiceSearch);
            D_800F51E0_gadgets.u.radar.voiceSearch = -1;
        }

        if (D_800F51E0_gadgets.u.radar.voiceSignal != -1) {
            Sound_StopSE_80088144(SE_RADAR_SIGNAL, D_800F51E0_gadgets.u.radar.voiceSignal);
            D_800F51E0_gadgets.u.radar.voiceSignal = -1;
        }
        break;
    case GADGET_DASH_HOOP:
        if (D_800F51E0_gadgets.u.dashHoop.voiceSpin != -1) {
            Sound_StopSE_80088144(SE_DASH_HOOP_1, D_800F51E0_gadgets.u.dashHoop.voiceSpin);
            D_800F51E0_gadgets.u.dashHoop.voiceSpin = -1;
        }

        if (D_800F51E0_gadgets.u.dashHoop.voiceDash != -1) {
            Sound_StopSE_80088144(SE_DASH_HOOP_1, D_800F51E0_gadgets.u.dashHoop.voiceDash);
            D_800F51E0_gadgets.u.dashHoop.voiceDash = -1;
        }
        break;
    }

    if (D_800F5290_swim.voice != -1) {
        Sound_StopSE_80088144(D_800F5290_swim.voiceSe, D_800F5290_swim.voice);
        D_800F5290_swim.voice = -1;
        D_800F5290_swim.voiceSe = -1;
    }
}

// ---- Slingshot lock-on ----------------------------------------------------

void Slingshot_ClearLockOns_8007A364(void) {
    SlingLockOn *p;
    s32 i;
    SlingLockOn *base;

    i = 2;
    base = D_800F5150_slingLockOns;
    p = base + 2;
    do {
        p->target = 0;
        i -= 1;
        p--;
    } while (i >= 0);
}

void Slingshot_UpdateLockOn_8007A38C(void) {
    SVECTOR aimDir;
    s32 sxy;
    s32 depth;
    s32 i;
#ifdef APE_NATIVE
    uintptr_t target;
#else
    s32 target;
#endif

    if (D_800E69D6_camSlingshotAim == 1) {
        Camera_GetCurrentAt_8004B56C((struct AtWords *)&aimDir);
        aimDir.vx -= D_800EC2A0_player.posX;
        aimDir.vy -= D_800EC2A0_player.posY;
        aimDir.vz -= D_800EC2A0_player.posZ;
        VectorNormalSS(&aimDir, &aimDir);
    } else {
        aimDir = D_800EC2A0_player.dir;
    }

    target = PTOI(s32, Target_FindAlongDir_8007CE5C((VECTOR *)&D_800EC2C4_playerPosX, &aimDir, 0x190));
    if (target != 0) {
        Slingshot_AddLockOn_8007A4EC(target);
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);

    for (i = 0; i < 3; i++) {
        if (D_800F5150_slingLockOns[i].target != 0) {
            if (D_800F5150_slingLockOns[i].ring > 0) {
                D_800F5150_slingLockOns[i].ring--;
            }

            RotTransPers((void *)D_800F5150_slingLockOns[i].target, &sxy, &depth, &depth);
            Slingshot_DrawLockOnRing_80085ED8(sxy & 0xFFFF, sxy >> 16, D_800F5150_slingLockOns[i].ring);
        }
    }
}

#ifdef APE_NATIVE
void Slingshot_AddLockOn_8007A4EC(uintptr_t target) {
#else
void Slingshot_AddLockOn_8007A4EC(s32 target) {
#endif
    s32 i;

    for (i = 2; i >= 0; i--) {
        if (D_800F5150_slingLockOns[i].target == target) {
            return;
        }
    }

    for (i = 0; i < 3; i++) {
        if (D_800F5150_slingLockOns[i].target == 0) {
            D_800F5150_slingLockOns[i].target = target;
            D_800F5150_slingLockOns[i].ring = 8;
            Sound_PlaySE_800878D0(0x18);
            return;
        }
    }
}

// ---- Magic Punch ----------------------------------------------------------

void MagicPunch_Update_8007A574(void) {
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    u8 unused[0x50];
    SVECTOR sv;
    #ifdef APE_NATIVE
    PunchScratch *sc = (PunchScratch *)(uintptr_t)psx_scratchpad;
    #else
    PunchScratch *sc = (PunchScratch *)0x1F800000;
    #endif
    Gadgets *p;
    Gadgets *pa;
    Gadgets *pb;
    Gadgets *pc;
    CollisionShape *o;
    MATRIX *mm;
    s32 st;
    s32 t;
    s32 snd;
    s32 y;

    // sv is never read, but the original performs this copy; needed for the byte match
    sv = D_800A5FD0;
    sc->states = D_800F4EA0_playerAnimSets[5].states;

    pa = &D_800F51E0_gadgets;
    st = pa->u.magicPunch.state;
    if (st == MAGICPUNCH_HIT_SURFACE) {
        pa->u.magicPunch.reachTarget = 0x400;

        if (D_800E555A_padRightState == 0) {
            pa->u.magicPunch.state = MAGICPUNCH_IDLE;
        }

        if (D_800EC2FE_playerState == PLAYER_PUNCH_HOLD) {
            Player_SetState_80064268(PLAYER_STATE_IDLE_HOLDING);
        }
    } else {
        switch (D_800EC2A0_player.state) {
        case PLAYER_PUNCH_THROW:
            switch (D_800EC2A0_player.animFrame) {
            case 0:
                if (D_800E53E0_pad.rightMag < 0x79) {
                    pa->u.magicPunch.state = MAGICPUNCH_IDLE;
                    pa->u.magicPunch.reachTarget = 0x400;
                } else {
                    pa->u.magicPunch.state = MAGICPUNCH_PUNCHING;
                    // volatile: forces the reload of rightMag after the compare; needed for the byte match
                    pa->u.magicPunch.reachTarget = *(volatile u16 *)&D_800E53E0_pad.rightMag << 5;
                }
                break;
            case 0xD:
                if (st != MAGICPUNCH_IDLE) {
                    pa->u.magicPunch.state = MAGICPUNCH_IDLE;
                    pa->u.magicPunch.reachTarget = (D_800E53E0_pad.rightMag << 3) + 0x400;

                    if (D_800E53E0_pad.state.s.right != PAD_RIGHT_IDLE) {
                        D_800EC2A0_player.animFrame--;
                    }
                }
                break;
            }
            break;
        case PLAYER_PUNCH_HOLD:
            pa->u.magicPunch.state = MAGICPUNCH_IDLE;
            pa->u.magicPunch.reachTarget = (D_800E5562_padRightMag << 3) + 0x400;
            break;
        case PLAYER_PUNCH_COVER_THROW:
            t = D_800EC2A0_player.animFrame - 0x13;
            if (t == 0) {
                pa->u.magicPunch.state = MAGICPUNCH_PUNCHING;
                pa->u.magicPunch.reachTarget = 0x1000;
            } else if (t >= 0xE) {
                pa->u.magicPunch.state = MAGICPUNCH_IDLE;
                pa->u.magicPunch.reachTarget = 0x400;
            }
            break;
        default:
            D_800F51E0_gadgets.u.magicPunch.reachTarget = 0x400;
            D_800F51E0_gadgets.u.magicPunch.state = MAGICPUNCH_IDLE;
            D_800F51E0_gadgets.u.magicPunch.fistShape = 0;
            break;
        }
    }

    pb = &D_800F51E0_gadgets;
    snd = 0;

    if (pb->u.magicPunch.fistShape != 0) {
        if ((((CollisionShape *)pb->u.magicPunch.fistShape)->contact >> 28) == 0xA) {
            snd = 0x1C;
            pb->u.magicPunch.reachTarget = 0x400;
            pb->u.magicPunch.state = MAGICPUNCH_HIT_SURFACE;
            Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xC8, 4);
        }

        pb->u.magicPunch.fistShape = 0;
    }

    pc = &D_800F51E0_gadgets;
    if (pc->u.magicPunch.armShape != 0) {
        if ((((CollisionShape *)pc->u.magicPunch.fistShape)->contact >> 28) == 0xA) {
            snd = 0x1C;
            pc->u.magicPunch.reachTarget = 0x400;
            pc->u.magicPunch.state = MAGICPUNCH_HIT_SURFACE;
            Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xC8, 4);
        }

        pc->u.magicPunch.armShape = 0;
    }

    if (snd != 0) {
        Sound_PlaySE_800878D0(snd);
    }

    D_800F51E0_gadgets.u.magicPunch.reach = (D_800F51E0_gadgets.u.magicPunch.reach + D_800F51E0_gadgets.u.magicPunch.reachTarget) / 2;

    switch (D_800EC2FE_playerState) {
    case PLAYER_STATE_LEDGE_HANG:
    case PLAYER_STATE_LEDGE_CLIMB:
    case PLAYER_STATE_PRETEND:
    case PLAYER_STATE_PRETEND_HOLD:
    case PLAYER_STATE_PRETEND_END:
    case PLAYER_STATE_CLIMB_START:
    case PLAYER_STATE_CLIMB_HOLD:
    case PLAYER_STATE_CLIMB_UP:
    case PLAYER_STATE_CLIMB_DOWN_START:
    case PLAYER_STATE_CLIMB_DOWN:
    case PLAYER_STATE_SEGMENT_START:
    case 0x3E:
    case 0x3F:
    case 0x40:
    case 0x41:
        Gadget_SetShown_8007CD6C(0);
        return;
    }

    Gadget_SetShown_8007CD6C(1);

    mm = &sc->m;

    if ((D_800EC310_playerStateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_COVER) {
        Matrix_Identity_8004639C(mm);
        sc->m.t[2] = -0x30;
        sc->m.t[1] = 0x20;
        CompMatrix(&D_800F4810_poseMat1, mm, mm);
        MagicPunch_Draw_8007CB40(mm, D_800F51E6_punchReach, 1);
    } else {
        MagicPunch_Draw_8007CB40(&D_800F4810_poseMat1, D_800F51E6_punchReach, 1);
    }

    p = &D_800F51E0_gadgets;
    if (p->u.magicPunch.state == MAGICPUNCH_PUNCHING ||
        (D_800EC2FE_playerState == PLAYER_PUNCH_HOLD && D_800E53E0_pad.rightMag >= 0x79 &&
         D_800E53E0_pad.rightFwd < 0xE10)) {
        o = Collision_AllocShape_80072280();
        if (o != 0) {
            o->dir = D_800EC2A0_player.dir;
            o->x = p->u.magicPunch.fist.vx;
            y = p->u.magicPunch.fist.vy;

            if (D_800EC2A0_player.state == PLAYER_PUNCH_COVER_THROW) {
                y -= 0x40;
            }

            o->y = y;
            t = p->u.magicPunch.fist.vz;
            o->z = t;
            o->radius = 0x96;
            o->attack = 0x836;
            o->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
            p->u.magicPunch.fistShape = o;
            Collision_Set_80071EA4(COLLISION_PUNCH_FIST, o, (CollisionOwner *)&D_800EC2A0_player);
        }

        o = Collision_AllocShape_80072280();
        if (o != 0) {
            o->dir = D_800EC2A0_player.dir;
            o->x = (D_800EC2A0_player.posX + D_800F51E0_gadgets.u.magicPunch.fist.vx) >> 1;
            y = D_800F51E0_gadgets.u.magicPunch.fist.vy;

            if (D_800EC2A0_player.state == PLAYER_PUNCH_COVER_THROW) {
                y -= 0x40;
            }

            o->y = y;
            o->z = (D_800EC2A0_player.posZ + D_800F51E0_gadgets.u.magicPunch.fist.vz) >> 1;
            o->radius = 0x96;
            o->attack = 0x836;
            o->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
            D_800F51E0_gadgets.u.magicPunch.armShape = o;
            Collision_Set_80071EA4(COLLISION_PUNCH_ARM, o, (CollisionOwner *)&D_800EC2A0_player);
        }
    }
}

// ---- Stun Club ------------------------------------------------------------

// State-script op 4 entry 6 (D_800B035C_playerScriptCallbacks): sets angle gadgets+0x28 = 0 (despite the name a stretch: StunClub_Update passes min(angle, 0x800) + 0x800 to StunClub_DrawModel as the club's y scale), speed +0x2A = 0x190 / 0x320 and accel +0x2C = -0x40 / -0x80 by D_800E555E_padRightFlick & 8 (StunClub_Update_8009A8E0 integrates them). Which in-game move this is has not been checked; the 360 spin of the help text is driven by spinHold (PlayerAct_ClubSpinStart).
void StunClub_InitSpin_8007AA7C(void) {
    Gadgets *p;
    s16 value;

    if (D_800E555E_padRightFlick & 8) {
        p = &D_800F51E0_gadgets;
        value = 0x190;
        p->u.stunClub.stretchSpeed = value;
        value = -0x40;
    } else {
        p = &D_800F51E0_gadgets;
        value = 0x320;
        p->u.stunClub.stretchSpeed = value;
        value = -0x80;
    }

    p->u.stunClub.stretch = 0;
    p->u.stunClub.accel = value;
}

// Resets the Stun Club state gadgets+0x24..+0x50 (angle/speed/accel +0x28..+0x2C = 0, +0x48 = -1, +0x4A = 0x1000); Gadget_Switch runs it when switching to gadget 0 from another gadget.
void StunClub_ResetState_8007AAC4(void) {
    D_800F51E0_gadgets.u.stunClub.voice = -1;
    D_800F51E0_gadgets.u.stunClub.unk24 = 0;
    D_800F51E0_gadgets.u.stunClub.stretch = 0;
    D_800F51E0_gadgets.u.stunClub.stretchSpeed = 0;
    D_800F51E0_gadgets.u.stunClub.accel = 0;
    D_800F51E0_gadgets.u.stunClub.unk4A = 0x1000;
    D_800F51E0_gadgets.u.stunClub.hitA = 0;
    D_800F51E0_gadgets.u.stunClub.hitB = 0;
}

// ---- Slingshot firing -----------------------------------------------------

void Slingshot_Fire_8007AAF8(void) {
    Vec3s toTarget;
    Vec3s aimDir;
    s32 mode;
    Vec3s *target;
    Player *p;

    mode = SHOT_NORMAL;

    switch (D_800F51E0_gadgets.slingAmmoType) {
    case 1:
        if (D_800F51E0_gadgets.slingAmmoFlash != 0) {
            mode = SHOT_FLASH;

            if (D_800EC410_game.stage != STAGE_TRAINING && D_800EC410_game.gameMode != GAME_MODE_TIME_ATTACK) {
                D_800F51E0_gadgets.slingAmmoFlash--;
            }
        }
        break;
    case 2:
        if (D_800F51E0_gadgets.slingAmmoGuided != 0) {
            mode = SHOT_GUIDED;

            if (D_800EC410_game.stage != STAGE_TRAINING && D_800EC410_game.gameMode != GAME_MODE_TIME_ATTACK) {
                D_800F51E0_gadgets.slingAmmoGuided--;
            }
        }
        break;
    }

    if (D_800E69D6_camSlingshotAim == 1) {
        aimDir.x = D_800EC410_game.cameraAt.vx - D_800EC410_game.cameraEye.vx;
        aimDir.y = D_800EC410_game.cameraAt.vy - D_800EC410_game.cameraEye.vy;
        aimDir.z = D_800EC410_game.cameraAt.vz - D_800EC410_game.cameraEye.vz;
        VectorNormalSS(&aimDir, &aimDir);
        PlayerShot_Fire_80085700(&D_800EC2BC_playerRootTrans, &aimDir, mode);
    } else {
#ifdef APE_NATIVE
        target = Target_FindAlongDir_8007CE5C(&D_800EC2A0_player.posX, (SVECTOR *)&D_800EC2A0_player.dir, 0x190);
        if (target != 0) {
            p = &D_800EC2A0_player;
            toTarget.x = target->x - p->posX;
            toTarget.y = target->y - p->posY;
            toTarget.z = target->z - p->posZ;
            VectorNormalSS(&toTarget, &toTarget);
            PlayerShot_Fire_80085700(D_800EC2A0_player.rootTrans, &toTarget, mode);
        } else {
            PlayerShot_Fire_80085700(D_800EC2A0_player.rootTrans, (SVECTOR *)&D_800EC2A0_player.dir, mode);
        }
#else
        target = Target_FindAlongDir_8007CE5C(&D_800EC2C4_playerPosX, &D_800EC2C4_playerPosX.dir, 0x190);
        if (target != 0) {
            p = (Player *)((u8 *)&D_800EC2C4_playerPosX - offsetof(Player, posX));
            toTarget.x = target->x - p->posX;
            toTarget.y = target->y - p->posY;
            toTarget.z = target->z - p->posZ;
            VectorNormalSS(&toTarget, &toTarget);
            PlayerShot_Fire_80085700(((Player *)((u8 *)&D_800EC2C4_playerPosX - offsetof(Player, posX)))->rootTrans, &toTarget, mode);
        } else {
            PlayerShot_Fire_80085700(((Player *)((u8 *)&D_800EC2C4_playerPosX - offsetof(Player, posX)))->rootTrans, &D_800EC2C4_playerPosX.dir, mode);
        }
#endif
    }
}

// ---- Switching and room loadouts ------------------------------------------

// Switches from gadget `b` to gadget `a`: releases what `b` had running
// (Gadget_StopSounds) and sets up `a`; returns 1 when the gadget changed.
// With a == b it acts on the held gadget instead: the Slingshot cycles its
// ammo row, the RC Car is spawned (unless stateFlags & 0xF0 is 0xC0).
// Callers: Gadget_SwitchOnPress, Pause_Run (the gadget screen),
// Gadget_SetupOnRoomEnter, Player_SetMode, Player_Update, Save_Load and
// Slingshot_UpdateGadget.
s32 Gadget_Switch_8007ACC4(s32 a, s32 b) {
    switch (b) {
    case GADGET_PROPELLER:
        if (a != b) Gadget_StopSounds_8007A1E0(GADGET_PROPELLER);
        break;
    case GADGET_STUN_CLUB:
        if (a != GADGET_STUN_CLUB) Gadget_StopSounds_8007A1E0(GADGET_STUN_CLUB);
        break;
    case GADGET_RADAR:
        if (a != b) Gadget_StopSounds_8007A1E0(GADGET_RADAR);
        break;
    case GADGET_DASH_HOOP:
        Gadget_StopSounds_8007A1E0(GADGET_DASH_HOOP);
        break;
    }

    switch (a) {
    case GADGET_STUN_CLUB:
        if (b != GADGET_STUN_CLUB) {
            StunClub_ResetState_8007AAC4();
            Trail_Clear_8001F8A4();
        }
        break;
    case GADGET_PROPELLER:
        if (b != GADGET_PROPELLER) {
            D_800F51E0_gadgets.u.propeller.playing = 0;
        }
        break;
    case GADGET_SLINGSHOT:
        if (D_800EC392_heldGadget == a) {
            D_800F51E0_gadgets.ammoCycleTimer = 28;
            D_800F51E0_gadgets.slingAmmoType = (D_800F51E0_gadgets.slingAmmoType + 1) % 3;
            Sound_PlaySE_800878D0(3);
            Slingshot_ClearLockOns_8007A364();
        } else {
            D_800F51E0_gadgets.ammoPanelIn = 1;
            D_800F51E0_gadgets.ammoPanelX = 400;
            D_800F51E0_gadgets.slingAmmoType = 0;
            D_800F51E0_gadgets.u.slingshot.pouchSet = 0;
        }

        if (D_800E69C2_camLookMode == 1) {
            Camera_StartSlingshotAim_8004B4D8();
        }
        break;
    case GADGET_RC_CAR:
        if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_SWIM && b == a) {
            RCCar_Spawn_80099440(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);
            Camera_AimAtRCCar_8004AA44();
            Sound_PlaySE_800878D0(0x2E);
        }

        if (D_800E69D6_camSlingshotAim == 1) {
            Camera_EndSlingshotAim_8004B530();
        }
        break;
    case GADGET_DASH_HOOP:
        D_800F51E0_gadgets.u.dashHoop.dashing = 0;
        D_800F51E0_gadgets.u.dashHoop.charge = 0;
        D_800F51E0_gadgets.u.dashHoop.hoops[0] = 0;
        D_800F51E0_gadgets.u.dashHoop.hoops[1] = 0;
        D_800F51E0_gadgets.u.dashHoop.hoops[2] = 0;
        D_800F51E0_gadgets.u.dashHoop.voiceSpin = -1;
        D_800F51E0_gadgets.u.dashHoop.voiceDash = -1;
        DashHoop_ClearRingGlow_8006DB28();
        break;
    case GADGET_RADAR:
        if (b != GADGET_RADAR) {
            Radar_ResetGadget_80099E00();
        }
        break;
    case GADGET_MAGIC_PUNCH:
        D_800F51E0_gadgets.u.magicPunch.reachTarget = 0x400;
        D_800F51E0_gadgets.u.magicPunch.state = MAGICPUNCH_IDLE;
        D_800F51E0_gadgets.u.magicPunch.fistShape = 0;
        D_800F51E0_gadgets.u.magicPunch.armShape = 0;
        D_800F51E0_gadgets.u.magicPunch.reach = 0x400;
        break;
    case GADGET_TIME_NET:
        break;
    }

    D_800EC2A0_player.heldGadget = a;
    D_800EC2A0_player.prevGadget = b;

    if (a != GADGET_SLINGSHOT && D_800E69D6_camSlingshotAim == 1) {
        Camera_EndSlingshotAim_8004B530();
    }

    if (b != a) {
        if (b != -1 && a != 9) {
            Sound_PlaySE_800878D0(0x24);
        }

        if (D_800EC2A0_player.state >= 0x80) {
            Player_SetState_80064268(D_800EC2A0_player.groundY > D_800EC2A0_player.posY ? PLAYER_STATE_FALL : PLAYER_STATE_IDLE);
        }

        Player_SwapStateForGadget_80067A7C();

        if (Pause_GetState_8007F634() == 0) {
            Player_GadgetSwitchGlow_8006CE40();
        }

        if (a == GADGET_RC_CAR) {
            RCCar_ResetSignal_8006D004();
        }

        return 1;
    }

    return 0;
}

// Room_Enter: clears D_800F51E0_gadgets.vehicleFlags.
void Vehicle_ClearFlags_8007B018(void) {
    D_800F51E0_gadgets.vehicleFlags = 0;
}

s32 Gadget_PresetForRoom_8007B024(s32 heldGadget) {
    s32 ret;

    ret = heldGadget;
    Gadget_SaveLoadout_8007CA38();
    D_800F51E0_gadgets.buttons[0] = -1;
    D_800F51E0_gadgets.buttons[1] = -1;
    D_800F51E0_gadgets.buttons[2] = -1;
    D_800F51E0_gadgets.buttons[3] = -1;

    switch (D_800EC410_game.room) {
    case ROOM_TUTO1:
        D_800F526B_gadgetButtonCross = 2;
        ret = 2;
        break;
    case ROOM_TUTO2:
        D_800F526B_gadgetButtonCross = 3;
        ret = 3;
        break;
    case ROOM_TUTO3:
        D_800F526B_gadgetButtonCross = 4;
        ret = 4;
        break;
    case ROOM_TUTO4:
        D_800F526B_gadgetButtonCross = 5;
        ret = 5;
        break;
    case ROOM_TUTO5:
        D_800F526B_gadgetButtonCross = 6;
        ret = 6;
        break;
    case ROOM_TUTO6:
        D_800F526B_gadgetButtonCross = 7;
        ret = 7;
        break;
    case ROOM_TUTO7:
        D_800F526B_gadgetButtonCross = 0;
        ret = 0;
        break;
    case 0x63:
    case 0x64:
        ret = 0;
        D_800F51E0_gadgets.buttons[0] = GADGET_STUN_CLUB;
        D_800F51E0_gadgets.buttons[3] = GADGET_TIME_NET;
        break;
    case 0x65:
        ret = 0;
        D_800F51E0_gadgets.buttons[1] = GADGET_SLINGSHOT;
        D_800F51E0_gadgets.buttons[2] = GADGET_RC_CAR;
        D_800F51E0_gadgets.buttons[3] = GADGET_TIME_NET;
        D_800F51E0_gadgets.slingAmmoFlash = 9;
        D_800F51E0_gadgets.buttons[0] = GADGET_STUN_CLUB;
        D_800F51E0_gadgets.slingAmmoGuided = 5;
        break;
    case 0x66:
        ret = 0;
        D_800F51E0_gadgets.buttons[1] = GADGET_RADAR;
        D_800F51E0_gadgets.buttons[2] = GADGET_DASH_HOOP;
        D_800F51E0_gadgets.buttons[0] = GADGET_STUN_CLUB;
        D_800F51E0_gadgets.buttons[3] = GADGET_TIME_NET;
        break;
    case 0x67:
        ret = 0;
        D_800F51E0_gadgets.buttons[1] = GADGET_PROPELLER;
        D_800F51E0_gadgets.buttons[2] = GADGET_RC_CAR;
        D_800F51E0_gadgets.buttons[0] = GADGET_STUN_CLUB;
        D_800F51E0_gadgets.buttons[3] = GADGET_TIME_NET;
        break;
    }

    return ret;
}

void Gadget_SetupOnRoomEnter_8007B1CC(void) {
    s32 r;

    r = D_800EC392_heldGadget;

    switch (D_800EC410_game.transitionReq.b) {
    case 0:
    case TRANSITION_LEVEL_SELECT:
    case TRANSITION_RESULTS:
        r = 0;
        D_800F51E0_gadgets.buttons[1] = -1;
        D_800F51E0_gadgets.buttons[2] = -1;
        D_800F51E0_gadgets.buttons[3] = GADGET_TIME_NET;
        D_800F51E0_gadgets.buttons[0] = GADGET_STUN_CLUB;
        D_800F51E0_gadgets.owned = 3;
        Gadget_SaveLoadout_8007CA38();
        break;
    case TRANSITION_STAGE_ENTER:
        switch (D_800EC410_game.stageKind) {
        case STAGE_KIND_ATTRACT_DEMO:
            r = Gadget_PresetForRoom_8007B024(r);
            break;
        case STAGE_KIND_TRAINING:
            r = Gadget_PresetForRoom_8007B024(r);
            break;
        case STAGE_KIND_DSPACE:
            Gadget_SaveLoadout_8007CA38();
            D_800F51E0_gadgets.buttons[0] = -1;
            D_800F51E0_gadgets.buttons[1] = -1;
            D_800F51E0_gadgets.buttons[2] = -1;

            if (D_800EC410_game.room == ROOM_DIMA1) {
                D_800F51E0_gadgets.buttons[3] = -1;
                r = 9;
            } else {
                D_800F51E0_gadgets.buttons[3] = GADGET_PROPELLER;
                r = 6;
            }
            break;
        }
        break;
    case TRANSITION_DOOR_ENTERED:
        if (D_800EC410_game.room == ROOM_SELECT3 && D_800EC410_game.entrance != 0) {
            Gadget_RestoreLoadout_8007CA70();
            r = D_800EC392_heldGadget;
        } else if (D_800EC410_game.room >= 92 && D_800EC410_game.room < 99) {
            r = Gadget_PresetForRoom_8007B024(r);
        }
        break;
    case TRANSITION_PLAYING:
    case TRANSITION_DOOR_ZONE:
    case TRANSITION_DOOR_READY:
    case TRANSITION_DOOR_LOADING:
        break;
    }

    D_800EC392_heldGadget = 9;
    D_800F5290_swim.voice = -1;
    D_800F5290_swim.voiceSe = -1;
    D_800F5283_gadgetShown = 1;
    Gadget_Switch_8007ACC4(r, -1);
    Hud_ResetGadgetCursor_80081A10();
}

void Gadget_Give_8007B3B8(s32 mask) {
    D_800F51E0_gadgets.owned = D_800F51E0_gadgets.owned | mask;
}

// ---- Player mode ----------------------------------------------------------

void Player_SetMode_8007B3D4(s32 mode) {
    SVECTOR v;
    Player *c10;
    Player *c11;
    Player *c16;
    Player *c17;
    Player *c21;
    Player *c4;
    Player *c5;
    Player *c7;
    Player *c8;
    Player *c9;
    Vehicle *e16;
    Vehicle *e17;
    Vehicle *e4;
    Vehicle *e5;
    s32 d1;
    s32 d2;
    s32 t;

    if (mode == PLAYER_MODE_LOCK_FREEZE || mode == PLAYER_MODE_LOCK) {
        D_800EC410_game.inputLock = INPUT_LOCKED;
        D_800F4E70_hudPanels.flags &= ~HUD_COOKIES;

        if (mode == PLAYER_MODE_LOCK_FREEZE) {
            D_800EC410_game.freezeFlags = (FREEZE_MONKEYS | FREEZE_ZAKO | FREEZE_ROOM_OBJS);
        }

        D_800EC2A0_player.moveX = 0;
        D_800EC2A0_player.moveY = 0;
        D_800EC2A0_player.moveZ = 0;

        if (D_800EC2A0_player.heldGadget == GADGET_DASH_HOOP && D_800F51E0_gadgets.u.dashHoop.dashing != 0) {
            D_800F51E0_gadgets.u.dashHoop.dashing = 0;
            D_800F51E0_gadgets.u.dashHoop.charge = 0;
        }

        return;
    }

    switch (D_800EC410_game.playerMode) {
    case PLAYER_MODE_NORMAL:
    case PLAYER_MODE_CLIMB:
    case PLAYER_MODE_SEGMENT:
        switch (mode) {
        case PLAYER_MODE_TANK:
            e4 = D_800B4E84_vehicle;
            c4 = &D_800EC2A0_player;
            c4->posX = e4->posX;
            c4->posY = e4->posY;
            c4->posZ = e4->posZ;
            c4->dir = e4->dir;
            e4->roomObj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            c4->moveX = 0;
            c4->moveY = 0;
            c4->moveZ = 0;

            D_800EC410_game.playerMode = PLAYER_MODE_TANK;
            Camera_CallVehicleHook_8004B5B0(0, 0);

            if (D_800EC410_game.room != ROOM_AMUSEF5) {
                Sound_PlaySE_800878D0(0xAC);
            }

            Gadget_Switch_8007ACC4(9, c4->heldGadget);
            Player_GroundImpact_8006BFE4();
            break;
        case PLAYER_MODE_BOAT:
            e5 = D_800B4E84_vehicle;
            c5 = &D_800EC2A0_player;
            c5->posX = e5->posX;
            c5->posY = e5->posY;
            c5->posZ = e5->posZ;
            c5->dir = e5->dir;
            e5->roomObj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            c5->moveX = 0;
            c5->moveY = 0;
            c5->moveZ = 0;

            D_800EC410_game.playerMode = PLAYER_MODE_BOAT;
            Sound_PlaySE_800878D0(0xAF);
            Gadget_Switch_8007ACC4(9, c5->heldGadget);
            break;
        case PLAYER_MODE_CAPTURE:
            D_800EC410_game.playerMode = PLAYER_MODE_CAPTURE;
            D_800F5234_captureTimer = 0x26;
            break;
        case PLAYER_MODE_CLIMB:
            D_800EC410_game.playerMode = mode;
            Player_SetState_80064268(PLAYER_STATE_CLIMB_START);
            c7 = &D_800EC2A0_player;
            c7->targetDir.vy = 0;
            c7->targetDir.vx = c7->climbX - c7->posX;
            c7->targetDir.vz = c7->climbZ - c7->posZ;
            VectorNormalSS(&c7->targetDir, &c7->targetDir);
            break;
        case PLAYER_MODE_SEGMENT:
            D_800EC410_game.playerMode = mode;
            Player_SetState_80064268(PLAYER_STATE_SEGMENT_START);
            c8 = &D_800EC2A0_player;
            d1 = Vec_Length_80046638(c8->posX - c8->segAX, 0, c8->posZ - c8->segAZ);
            d2 = Vec_Length_80046638(c8->posX - c8->segBX, 0, c8->posZ - c8->segBZ);
            t = (d2 << 12) / (d1 + d2);

            v.vx = c8->segBX - c8->segAX;
            v.vy = c8->segBY - c8->segAY;
            v.vz = c8->segBZ - c8->segAZ;
            c8->segPos = t;
            c8->segLen = Math_Sqrt_800465A4(VectorNormalSS(&v, &c8->segDir));
            break;
        case PLAYER_MODE_IDLE_ANIM:
            D_800EC410_game.playerMode = mode;
            c9 = &D_800EC2A0_player;
            D_800B4E30_idleAnim->savedGadget = c9->heldGadget;
            Gadget_Switch_8007ACC4(9, c9->heldGadget);
            c9->state = PLAYER_IDLE_ANIM_START;
            c9->animFrame = 0;

            if (D_800E6990_cameraCtl.slingshotAim == 1) {
                Camera_EndSlingshotAim_8004B530();
            }

            if (D_800E6990_cameraCtl.lookMode == CAMERA_LOOK_ON) {
                D_800E6990_cameraCtl.lookMode = CAMERA_LOOK_OFF;
            }

            Player_SetIdleAnim_80032AFC((struct ObjFileHdr *)D_800B4E30_idleAnim->file);
            break;
        case PLAYER_MODE_LEAVE_STAGE:
            D_800EC410_game.playerMode = mode;
            Player_SetState_80064268(PLAYER_STATE_LEAVE_STAGE);
            c10 = &D_800EC2A0_player;
            c10->prevVelZ = 0;
            c10->prevVelX = 0;
            c10->moveZ = 0;
            c10->moveX = 0;
            D_800F4E90_hudPanelFlags = 0;
            Camera_EndSlingshotAim_8004B530();
            Camera_ExitLook_80048450();
            break;
        case PLAYER_MODE_WARP_IN:
            D_800EC410_game.playerMode = mode;
            c11 = &D_800EC2A0_player;
            c11->flyWarpTimer = 0x1E;
            c11->posY -= 0x200;
            Player_SetState_80064268(PLAYER_STATE_FALL);
            c11->blendTimer = 0;
            break;
        case PLAYER_MODE_GRABBED:
            D_800EC410_game.playerMode = mode;
            Player_SetState_80064268(PLAYER_STATE_GRABBED);
            break;
        case PLAYER_MODE_NORMAL:
            D_800EC410_game.playerMode = mode;
            D_800EC410_game.inputLock = 0;
            D_800EC410_game.freezeFlags = 0;
            break;
        case PLAYER_MODE_WARP_OUT:
            D_800EC410_game.playerMode = mode;
            D_800EC3A0_playerFlyTimer = 0;
            break;
        default:
            D_800EC410_game.playerMode = mode;
            break;
        }
        break;
    case PLAYER_MODE_TANK:
        D_800EC410_game.playerMode = mode;
        e16 = D_800B4E84_vehicle;
        if (e16->hp <= 0) {
            Sound_PlaySE_800878D0(0x79);
            Effect_Explosion_8006B450(e16->rootTrans[0], e16->rootTrans[1], e16->rootTrans[2]);
            D_800B4E90_tankIdleCb(1);
        } else {
            e16->roomObj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
            e16->roomObj->x = D_800EC2A0_player.posX;
            e16->roomObj->y = D_800EC2A0_player.posY;
            e16->roomObj->z = D_800EC2A0_player.posZ;
            e16->dir = D_800EC2A0_player.dir;
            e16->yAxis = D_800EC2A0_player.yAxis;
        }

        e16->remountDelay = 10;
        Player_SetState_80064268(PLAYER_STATE_JUMP);
        c16 = &D_800EC2A0_player;
        c16->moveY = -0x1E;
        c16->velY = 0xFFFE2000;
        c16->prevVelY = 0xFFFE2000;
        c16->flags = 0;
        c16->posY -= 0xA2;

        if (D_800E69D6_camSlingshotAim == 1) {
            Camera_EndSlingshotAim_8004B530();
        }

        Gadget_Switch_8007ACC4(c16->prevGadget, c16->heldGadget);
        break;
    case PLAYER_MODE_BOAT:
        D_800EC410_game.playerMode = mode;
        Player_SetState_80064268(PLAYER_STATE_JUMP);
        e17 = D_800B4E84_vehicle;
        c17 = &D_800EC2A0_player;
        e17->roomObj->x = c17->posX;
        e17->roomObj->y = c17->posY + 0x80;
        e17->roomObj->z = c17->posZ;
        e17->dir = c17->dir;
        e17->roomObj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
        e17->remountDelay = 10;

        c17->moveY = -0x1E;
        c17->velY = 0xFFFE2000;
        c17->prevVelY = 0xFFFE2000;
        c17->flags = 0;
        c17->posY -= 2;
        c17->dir.vx = -c17->dir.vx;
        c17->dir.vz = -c17->dir.vz;

        Gadget_Switch_8007ACC4(c17->prevGadget, c17->heldGadget);
        break;
    case PLAYER_MODE_CAPTURE:
        switch (mode) {
        case PLAYER_MODE_NORMAL:
        default:
            D_800EC410_game.freezeFlags = 0;

            if (D_800EC410_game.stage == STAGE_TRAINING) {
                Game_Transition_8005D130(TRANSITION_PLAYING, D_800EC410_game.room, D_800EC410_game.entrance);
                D_800EC410_game.playerMode = mode;
            } else if (Stage_CaptureGoalMet_80097B40() != 0) {
                Game_Transition_8005D130(TRANSITION_STAGE_CLEAR, D_800EC410_game.room, D_800EC410_game.entrance);
            } else {
                Game_Transition_8005D130(TRANSITION_PLAYING, D_800EC410_game.room, D_800EC410_game.entrance);
                Hud_ShowMonkeyPanel_80095324(0);
                D_800EC410_game.playerMode = mode;
            }
            break;
        case PLAYER_MODE_LEAVE_STAGE:
            D_800EC410_game.playerMode = mode;
            Player_SetState_80064268(PLAYER_STATE_LEAVE_STAGE);
            c21 = &D_800EC2A0_player;
            c21->prevVelZ = 0;
            c21->prevVelX = 0;
            c21->moveZ = 0;
            c21->moveX = 0;
            D_800F4E90_hudPanelFlags = 0;
            break;
        }
        break;
    case PLAYER_MODE_IDLE_ANIM:
        D_800EC410_game.playerMode = mode;
        Gadget_Switch_8007ACC4(D_800B4E30_idleAnim->savedGadget, -1);
        Mem_Sfree_8008C144((void *)D_800B4E30_idleAnim->file);
        Mem_Sfree_8008C144(D_800B4E30_idleAnim);
        Player_SetIdleAnim_80032AFC(0);
        Player_SetState_80064268(PLAYER_STATE_IDLE);
        D_800EC32C_playerBlendTimer = 0;
        break;
    default:
        if (mode == PLAYER_MODE_WARP_OUT) {
            D_800EC410_game.playerMode = mode;
            D_800EC3A0_playerFlyTimer = 0;
        } else {
            D_800EC410_game.playerMode = mode;
        }
        break;
    }
}

// Clears Game.inputLock, the 0xB lock Player_SetMode sets for modes 0xB and 0xE; MessageObj_DrawAll_80071A58 calls it when the hint-object playback (MessageObj_Activate_80071814) ends.
void Player_EndFreeze_8007BCFC(void) {
    D_800EC410_game.inputLock = 0;
}

// ---- Capture net ----------------------------------------------------------

void Capture_InitModel_8007BD14(void) {
    PlayerFileHdr *p = (PlayerFileHdr *)PSX_RAM_PTR(0x80103000);

    if (D_800EC410_game.stage != STAGE_TRAINING) {
        Model_Bind_80015AE0((SkinnedModel *)&D_800F5170_captureModel, (u8 *)D_800EC410_game.monkeyLods[0]);
        D_800F5170_captureModel.animData = ((u32 *)p + p->captureAnimDataOfs);
        D_800B4E60_captureAnims = (CaptureAnimRange *)(void *)((u32 *)p + p->captureAnimsOfs);
    }
}

void Capture_Draw_8007BD98(void) {
    MATRIX m;
    SVECTOR a;
    SVECTOR b;
    SVECTOR c;
    SVECTOR mid;
    SVECTOR d1;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    SVECTOR unused;
    SVECTOR d2;
    VECTOR sc;
    s32 flag;
    SVECTOR *pts;
    s32 i0;
    s32 i1;
    s32 i2;
    s32 k;
    s32 t;
    GadgetModel *mdl;
    GadgetModel *mdl2;
    CaptureNetJoint *j;
    s32 i;

    if (Player_IsSwimming_80068BDC() != 0) {
        Model_ProjectRigid_800161E0((GadgetModel *)&D_800EC1A0_waterNetModel, &D_800E9F00_gadgetBoneMat, D_800E7DC0_projVerts);
        Model_Draw_80017CF4(D_800EC418_gameOt, D_800E7DC0_projVerts, (BoundModel *)&D_800EC1A0_waterNetModel);
        i1 = 0xC;
        i2 = 0xB;
        Matrix_FromDir_8001486C(&D_800F5290_swim.dir, &m);
        m.t[0] = D_800F5290_swim.x;
        m.t[1] = D_800F5290_swim.y;
        m.t[2] = D_800F5290_swim.z;
        SetRotMatrix(&m);
        SetTransMatrix(&m);
        CompMatrix(&D_800E7980_viewMatrix, &m, &m);
#ifdef APE_NATIVE
        pts = D_800EC120_gadgetModels[14].verts;
#else
        pts = D_800EC1A0_waterNetModel.unk6C;
#endif
        i0 = 2;
    } else {
        m = D_800E9D20_boneMats[15];
        SetRotMatrix(&D_800F49D0_gadgetPoseMat);
        SetTransMatrix(&D_800F49D0_gadgetPoseMat);
        i0 = 0;
        i1 = 0x51;
        i2 = 8;
        pts = D_800EC13C_timeNetVerts;
    }

    if (D_800EC410_game.stage == STAGE_TRAINING) {
        return;
    }

    RotTransSV(&pts[i0], &a, &flag);
    RotTransSV(&pts[i1], &b, &flag);
    RotTransSV(&pts[i2], &c, &flag);

    D_800F5170_captureModel.animId = 0;
    mid.vx = (a.vx + c.vx) / 2;
    mid.vy = (a.vy + c.vy) / 2;
    mid.vz = (a.vz + c.vz) / 2;
    D_800F5170_captureModel.posX = mid.vx;
    D_800F5170_captureModel.posY = mid.vy;
    D_800F5170_captureModel.posZ = mid.vz;
    d1.vx = mid.vx - b.vx;
    d1.vy = mid.vy - b.vy;
    d1.vz = mid.vz - b.vz;
    d2.vx = a.vx - mid.vx;
    d2.vy = a.vy - mid.vy;
    d2.vz = a.vz - mid.vz;

    D_800F5170_captureModel.animFrame++;
    if (D_800F5170_captureModel.animFrame < D_800B4E60_captureAnims->min || D_800B4E60_captureAnims->max < D_800F5170_captureModel.animFrame) {
        D_800F5170_captureModel.animFrame = D_800B4E60_captureAnims->min;
    }

    VectorNormalSS(&d1, &D_800F5170_captureModel.up);
    VectorNormalSS(&d2, &D_800F5170_captureModel.dir);
    Matrix_FromDirYAxis_80014AA4((s32 *)&D_800F5170_captureModel.dir, (s32 *)&D_800F5170_captureModel.up, D_800F5170_captureModel.boneMats, 0);

    if (D_800F5234_captureTimer > 0) {
        if (D_800F5234_captureTimer < 9) {
            k = (D_800F5234_captureTimer << 12) / 9;
            sc.vz = k;
            sc.vx = k;
            sc.vy = 0x2000 - k;
            ScaleMatrixL(D_800F5170_captureModel.boneMats, &sc);
            RotMatrixY(k * 2, D_800F5170_captureModel.boneMats);
        }

        Anim_SampleEntry_80014F10((SkinnedModel *)&D_800F5170_captureModel, (MonkeyAnim *)&D_800B4E60_captureAnims[D_800F5170_captureModel.animId]);
        Model_BuildBoneMats_80015524((SkinnedModel *)&D_800F5170_captureModel, 1);
        Model_ProjectVerts_80016A80((SkinnedModel *)&D_800F5170_captureModel);
        t = Monkey_CaughtVariant_80032E78();
        Model_DrawWithClut_80017DB4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)&D_800F5170_captureModel, t);
        mdl2 = &D_800F46F0_monkeyAttachModels[D_800AECD8_variantAttachModel[t >> 6]];
        Model_ProjectRigid_800161E0(mdl2, &D_800E9D20_boneMats[mdl2->model->bone], D_800E7DC0_projVerts);
        Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)mdl2);
    }

    if (Player_IsSwimming_80068BDC() != 0) {
        mdl = &D_800EC200_captureNetSwimModel;
        j = D_800B2268_captureNetJointsSwim;
    } else {
        mdl = &D_800EC130_timeNetModel;
        j = D_800B2220_captureNetJoints;
    }

    if (D_800F5234_captureTimer < 9) {
        Model_ProjectRigid_800161E0(mdl, &m, D_800E7DC0_projVerts);
        Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)mdl);
    } else {
        Model_ProjectRigid_800161E0(mdl, &m, D_800E7DC0_projVerts);

        for (i = 0; i < 6; i++) {
            SetRotMatrix(&D_800E9D20_boneMats[j[i].bone]);
            SetTransMatrix(&D_800E9D20_boneMats[j[i].bone]);
            RotTransPers(&j[i].point, &D_800E7DC0_projVerts[j[i].vert * 2], &flag, &flag);
        }

        Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)mdl);
    }
}

void Capture_Update_8007C300(void) {
    s32 *base;
    Player *p;

#ifdef APE_NATIVE
    p = &D_800EC2A0_player;
    base = (s32 *)&p->dir;
    Matrix_FromDirYAxis_80014AA4(base, (s32 *)&p->yAxis, p->boneMats, 0);
#else
    base = D_800EC300_playerDir.dir;
    p = (Player *)((u8 *)base - offsetof(Player, dir));
    Matrix_FromDirYAxis_80014AA4(base, D_800EC300_playerDir.up, p->boneMats, 0);
#endif
    Anim_DecodeFrame_80014D90((SkinnedModel *)p);
    Model_BuildBoneMats_80015524((SkinnedModel *)p, 3);
    Model_ProjectVerts_80016A80((SkinnedModel *)p);
    Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)p);
    Capture_Draw_8007BD98();

    if (D_800F5234_captureTimer >= 13) {
        if ((D_800F5234_captureTimer % 5) == 0) {
            Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xC8, 3);
        }
    } else if (D_800F5234_captureTimer >= 4) {
        Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 1);
    }

    switch (D_800F5234_captureTimer) {
    case 0x26:
        Player_PlaySE_800689CC(5);
        Camera_StartCaptureShot_8004BCBC();
        Capture_StartEffects_8006C704((struct CapturePosArg *)D_800F5194_captureModelPos);
        break;
    case 0x25:
        D_800EC410_game.freezeFlags |= (FREEZE_MONKEYS | FREEZE_ZAKO | FREEZE_ROOM_OBJS);
        break;
    case 9:
        Player_PlaySE_800689CC(6);
        break;
    }

    D_800F51E0_gadgets.captureTimer--;
    if (D_800F51E0_gadgets.captureTimer == 0) {
        Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
    }
}

// ---- Stun Club hit spheres ------------------------------------------------

// The first parameter is unused (Player_RunStateScript passes &sv). The two spheres sit between the u.stunClub inner and outer points, 1/8 and 5/8 of the way out; the first is 0x20 wider.
void Gadget_SpawnHitSpheres_8007C4C8(s32 unused, s16 radius, s16 attack, s16 collFlags) {
    CollisionShape *shape;

    shape = Collision_AllocShape_80072280();
    if (shape != 0) {
        shape->x = (D_800F51E0_gadgets.u.stunClub.outer.vx + D_800F51E0_gadgets.u.stunClub.inner.vx * 7) >> 3;
        shape->y = (D_800F51E0_gadgets.u.stunClub.outer.vy + D_800F51E0_gadgets.u.stunClub.inner.vy * 7) >> 3;
        shape->z = (D_800F51E0_gadgets.u.stunClub.outer.vz + D_800F51E0_gadgets.u.stunClub.inner.vz * 7) >> 3;
        shape->radius = radius + 0x20;
        shape->dir = D_800EC2A0_player.dir;
        shape->attack = attack;
        shape->flags = collFlags;
        D_800F51E0_gadgets.u.stunClub.hitA = shape;
        Collision_Set_80071EA4(6, shape, (CollisionOwner *)&D_800EC2A0_player);
    }

    shape = Collision_AllocShape_80072280();
    if (shape != 0) {
        shape->x = (D_800F51E0_gadgets.u.stunClub.outer.vx * 5 + D_800F51E0_gadgets.u.stunClub.inner.vx * 3) >> 3;
        shape->y = (D_800F51E0_gadgets.u.stunClub.outer.vy * 5 + D_800F51E0_gadgets.u.stunClub.inner.vy * 3) >> 3;
        shape->z = (D_800F51E0_gadgets.u.stunClub.outer.vz * 5 + D_800F51E0_gadgets.u.stunClub.inner.vz * 3) >> 3;
        shape->radius = radius;
        shape->dir = D_800EC2A0_player.dir;
        shape->attack = attack;
        shape->flags = collFlags;
        D_800F51E0_gadgets.u.stunClub.hitB = shape;
        Collision_Set_80071EA4(6, shape, (CollisionOwner *)&D_800EC2A0_player);
    }
}

// ---- Water Net shot -------------------------------------------------------

// Starts the Water Net shot (Player_Draw: R3 newly pressed while swimming, with cookies, when no shot is
// running). The game's help text says R3 in the water will "launch the net" (PAL .bin 0x2AA2F9), and
// Capture_Draw_8007BD98 draws the water net at the shot position.
void WaterNet_ShotStart_8007C678(void) {
    s32 shift = 1;

    D_800F5290_swim.dir = D_800EC2A0_player.swimDir;
    D_800F5290_swim.shotTimer = shift;
    D_800F5290_swim.scale = 0x200;
    D_800F5290_swim.x = (D_800F47F0_poseMats.pose15TransX + D_800F47F0_poseMats.pose16TransX) >> shift;
    D_800F5290_swim.y = (D_800F47F0_poseMats.pose15TransY + D_800F47F0_poseMats.pose16TransY) >> shift;
    D_800F5290_swim.z = (D_800F47F0_poseMats.pose15TransZ + D_800F47F0_poseMats.pose16TransZ) >> shift;
    Pad_Vibrate_8001418C(shift, 0xFF, 6);
    Sound_PlaySE_800878D0(0x28);
}

// Water Net shot, once per frame (timer = swim.shotTimer, 1 at the start): grows and draws
// D_800EC1F0_waterNetShotModel (fading after timer 10, blinking from 0x10). While timer < 0x10 (at most 15
// frames) it moves by dir >> 6; it stops once it leaves the water (area kind 1) or goes below the ground,
// otherwise it registers a type-8 (capture) collision shape of radius shotTimer << 4 (with cookies, and
// inputLock != 0xB). Effects 0x14/0x12/0x15 spawn at it while it moves; the timer is cleared after 0x15.
void WaterNet_ShotUpdate_8007C72C(void) {
    MATRIX mtx;
    MATRIX rotMtx;
    VECTOR scale;
    CollisionShape *shape;
    s32 timer;
    s32 col;
    s32 x;
    s32 y;
    s32 z;
    s32 temp;

    timer = D_800F5290_swim.shotTimer;
    temp = D_800F5290_swim.scale + 0x400;
    scale.vx = temp;
    scale.vy = temp;
    scale.vz = temp;
    D_800F5290_swim.scale = temp;

    Matrix_Identity_8004639C(&rotMtx);
    RotMatrixX(0x400, &rotMtx);
    Matrix_FromDir_8001486C(&D_800F5290_swim.dir, &mtx);
    ScaleMatrix(&mtx, &scale);
    MulMatrix0(&mtx, &rotMtx, &mtx);
    mtx.t[0] = D_800F5290_swim.x;
    mtx.t[1] = D_800F5290_swim.y;
    mtx.t[2] = D_800F5290_swim.z;
    CompMatrix(&D_800E7980_viewMatrix, &mtx, &mtx);
#ifdef APE_NATIVE
    Model_ProjectRigid_800161E0(&D_800EC1F0_waterNetShotModel, &mtx, D_800E7DC0_projVerts);
#else
    Model_ProjectRigid_800161E0((GadgetModel *)D_800EC1F0_waterNetShotModel, &mtx, D_800E7DC0_projVerts);
#endif

    col = 0xFF;

    if (timer - 10 > 0) {
        col = 0xFF - ((timer - 10) * 51);
        if (col < 0) {
            col = 0;
        }
    }

    col <<= 4;
    Light_SetMode_80015D78(2, col, col, col);

    if (timer < 0x10 || (timer & 1)) {
#ifdef APE_NATIVE
        Model_Draw_80017CF4(D_800EC418_gameOt, D_800E7DC0_projVerts, (BoundModel *)&D_800EC1F0_waterNetShotModel);
#else
        Model_Draw_80017CF4(D_800EC418_gameOt, D_800E7DC0_projVerts, (BoundModel *)D_800EC1F0_waterNetShotModel);
#endif
    }

    Light_SetMode_80015D78(3, 0, 0, 0);

    if (timer < 0x10) {
        x = D_800F5290_swim.x + (D_800F5290_swim.dir.vx >> 6);
        y = D_800F5290_swim.y + (D_800F5290_swim.dir.vy >> 6);
        D_800F5290_swim.x = x;
        D_800F5290_swim.y = y;
        z = D_800F5290_swim.z + (D_800F5290_swim.dir.vz >> 6);
        D_800F5290_swim.z = z;

        if (((Room_AreaAt_80079858(x, y + 0x20, z) & 0xFFFF) >> 12) != 1) {
            timer = 0x10;
        } else if (Ground_GetHeight_80043420(x, y, z) < y) {
            timer = 0x10;
        } else if (D_800EC410_game.inputLock != INPUT_LOCKED) {
            if (D_800EC2A0_player.cookies > 0) {
                shape = Collision_AllocShape_80072280();
                if (shape != 0) {
                    shape->dir = D_800F5290_swim.dir;
                    shape->x = D_800F5290_swim.x;
                    shape->y = D_800F5290_swim.y;
                    shape->z = D_800F5290_swim.z;
                    shape->radius = D_800F5290_swim.shotTimer << 4;
                    Collision_Set_80071EA4(COLLISION_NET, shape, (CollisionOwner *)&D_800EC2A0_player);
                    shape->attack = 0x100;
                    shape->flags = 0;
                }
            }
        }
    }

    if (timer++ >= 0x15) {
        D_800F52A0_swimShotTimer = 0;
    } else {
        D_800F52A0_swimShotTimer = timer;
    }

    if (timer < 0x10) {
        Effect_Spawn_80069918(0x14, &D_800F5290_swim);
        Effect_Spawn_80069918(0x12, &D_800F5290_swim);
        Effect_Spawn_80069918(0x15, &D_800F5290_swim);
    }
}

// ---- Loadouts and the use check -------------------------------------------

void Gadget_SaveLoadout_8007CA38(void) {
    D_800F51E0_gadgets.savedButtons[0] = D_800F51E0_gadgets.buttons[0];
    D_800F51E0_gadgets.savedButtons[1] = D_800F51E0_gadgets.buttons[1];
    D_800F51E0_gadgets.savedButtons[2] = D_800F51E0_gadgets.buttons[2];
    D_800F51E0_gadgets.savedButtons[3] = D_800F51E0_gadgets.buttons[3];
    D_800F51E0_gadgets.savedHeld = D_800EC392_heldGadget;
}

void Gadget_RestoreLoadout_8007CA70(void) {
    D_800F51E0_gadgets.buttons[0] = D_800F51E0_gadgets.savedButtons[0];
    D_800F51E0_gadgets.buttons[1] = D_800F51E0_gadgets.savedButtons[1];
    D_800F51E0_gadgets.buttons[2] = D_800F51E0_gadgets.savedButtons[2];
    D_800F51E0_gadgets.buttons[3] = D_800F51E0_gadgets.savedButtons[3];
    D_800EC392_heldGadget = D_800F51E0_gadgets.savedHeld;
}

s32 Gadget_CanUse_8007CAA8(s32 unused) {
    u16 state;

    if (D_800EC2A0_player.cookies <= 0) {
        return 0;
    }

    if (D_800EC410_game.playerMode == PLAYER_MODE_CLIMB) {
        return 0;
    }

    if (D_800EC410_game.playerMode == PLAYER_MODE_SEGMENT) {
        return 0;
    }

    if (D_800EC410_game.inputLock == INPUT_LOCKED) {
        return 0;
    }

    state = D_800EC2A0_player.state;
    if ((state - 0xE) < 2U) {
        return 0;
    }

    if ((state - 0x2F) < 2U) {
        return 0;
    }

    if ((state - 0x42) < 2U) {
        return 0;
    }

    return ((state - 0x1B) < 7U) ^ 1;
}

// ---- Magic Punch drawing --------------------------------------------------

void MagicPunch_Draw_8007CB40(MATRIX *base, s32 stretch, s32 setFist) {
    VECTOR scale;
    SVECTOR rot;
    MATRIX m1;
    MATRIX m2;
    s32 gteFlag[2];
    s32 temp;
    s32 val;

    Matrix_Identity_8004639C(&m1);
    m1.t[1] = -0x10;
    m1.t[2] = -0x40;
    CompMatrix(base, &m1, &m1);

    temp = 0x1000000 / stretch;
    m2 = m1;
    scale.vx = 0x1000;
    scale.vz = stretch;

    if (temp > 0x1000) {
        temp = 0x1000;
    }

    scale.vx = temp;
    ScaleMatrix(&m1, &scale);

    rot.vx = 0;
    rot.vy = 0;
    rot.vz = -0x1AE;
    SetRotMatrix(&m1);
    SetTransMatrix(&m1);
    RotTrans(&rot, (VECTOR *)&m2.t[0], (VECTOR *)gteFlag);

    if (setFist != 0) {
        D_800F51E0_gadgets.u.magicPunch.fist.vx = m2.t[0];
        D_800F51E0_gadgets.u.magicPunch.fist.vy = m2.t[1];
        D_800F51E0_gadgets.u.magicPunch.fist.vz = m2.t[2];
    }

    CompMatrix(&D_800E7980_viewMatrix, &m1, &m1);
    Model_ProjectRigid_800161E0(&D_800EC170_magicPunchArmModel, &m1, D_800E7DC0_projVerts);
    Model_Draw_80017CF4(D_800EC418_gameOt, D_800E7DC0_projVerts, (BoundModel *)&D_800EC170_magicPunchArmModel);

    temp = stretch * 3;
    val = temp < 0x1000 ? 0x1000 : (temp > 0x2000 ? 0x2000 : temp);
    temp = val;
    scale.vx = temp;
    scale.vy = temp;
    scale.vz = temp;

    CompMatrix(&D_800E7980_viewMatrix, &m2, &m2);
    ScaleMatrix(&m2, &scale);
    Model_ProjectRigid_800161E0(&D_800EC1C0_magicPunchFistModel, &m2, D_800E7DC0_projVerts);
    Model_Draw_80017CF4(D_800EC418_gameOt, D_800E7DC0_projVerts, (BoundModel *)&D_800EC1C0_magicPunchFistModel);
}

// ---- Gadget visibility ----------------------------------------------------

// Shows (1) or hides (0) the held gadget: stores it in gadgets+0xA3 and, when it changes, spawns effect 0x115 at Spike's body point (Player_GadgetSwitchGlow_8006CE40). Its callers MagicPunch_Update, DashHoop_Update and Radar_DrawGadget pass 0 in some player states (and skip drawing their gadget) and 1 otherwise.
// No other code reads shown (Gadget_SetupOnRoomEnter only writes 1), so besides the store the only effect is the puff on a change.
void Gadget_SetShown_8007CD6C(s32 shown) {
    if (D_800F51E0_gadgets.shown != shown) {
        Player_GadgetSwitchGlow_8006CE40();
        D_800F51E0_gadgets.shown = shown;
    }
}
