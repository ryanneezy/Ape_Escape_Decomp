// camera_follow.c: the follow camera (it tracks Spike's focus and facing, keeps the eye above the ground
// and pulls in when terrain blocks it, d-pad and stick control, the follow step with its look-ahead and
// screen-edge nudges, the RC Car aim camera, the first-person view and the Slingshot aim marker), the
// current camera's look-at point, the forced follow flag, the vehicle camera hooks, the boat follow camera
// and the follow timers' reset, 0x80048DF0-0x8004B898, Camera_TrackFocus .. Camera_ClearFollowTimers in
// address order. One of the developers' original files, recovered from the link layout: nop padding
// closes the text on both sides (3 words after Camera_PlaceBehindSpike, 2 before Camera_GetAimDir at
// 0x8004B8A0, no boundary in between), and its bss (D_800B8D70_aimMarkerTimer) is its own.
// It builds in two parts, because no single assembler setting of this build
// reproduces the whole file: Camera_FollowStep and Camera_FollowAimRCCar need GNU as (its divide trap
// without a nop after mflo), and from Camera_GetCurrentAt on the functions need MASPSX (no store moved
// into the return's delay slot). Both parts use the same compiler flags (2.8.1 -O2 -G0 -mhard-float).
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Ground_GetHeight_80043420
#define DECLARES_RotTransPers
#define DECLARES_D_800E5538_padHeld
#include "ctx.h"
#include "camera.h"
#include "pad.h"
#include "player.h"
#include "game.h"
#include "rccar.h"
#include "libgpu.h"
#include "sound.h"
#include "collision.h"
#include "matrix.h"
#include "gadget.h"
#include "libgte.h"
#include "libc.h"
#include "effect.h"
#include "room.h"
#include "roommodel.h"

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);

// Declared as returning s32 and taking sxy as void *, p as s32 * and flag as s32 * (Sony's declaration in libgte.h: s32
// RotTransPers(SVECTOR *v0, s32 *sxy, s32 *p, s32 *flag)): the shipped code in this file needs it.
extern s32 RotTransPers(SVECTOR *, void *, s32 *, s32 *);

#ifdef APE_NATIVE
#undef D_800E5538_padHeld
#define D_800E5538_padHeld D_800E53E0_pad
#else
// Declared as `Pad D_800E5538_padHeld` (pad.h declares `s32 D_800E5538_padHeld`): the shipped code in this file needs
// it.
extern Pad D_800E5538_padHeld;
#endif

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
#ifndef APE_NATIVE
extern u32 D_800E5560_padLeftMag;
#endif
#ifndef APE_NATIVE
extern u16 D_800E6996_camCurType;
#endif
u8 D_800B8D70_aimMarkerTimer;
#ifndef APE_NATIVE
extern struct CameraActor *D_800E6998_camCur;
extern u8 D_800E69D2_camForceFollow;
#endif
extern VehicleCamFn D_80141390_specterFactoryTankCams[];
extern VehicleCamFn D_8014440C_tvTowerTankCams[];

#define ABS(x) ((x) < 0 ? -(x) : (x))

// The camera's scratchpad work area (0x1F800000) as the follow camera reads it (halfwords unsigned).
typedef struct {
    u16 eyeTargetX;                     // 0x00 eye x target
    u16 eyeTargetY;                     // 0x02 eye y target
    u16 eyeTargetZ;                     // 0x04 eye z target
    u8 pad6[2];
    u16 atTargetX;                      // 0x08 look-at x target
    u16 atTargetY;                      // 0x0A look-at y target
    u16 atTargetZ;                      // 0x0C look-at z target
    u8 padE[2];
    u16 focusX;                         // 0x10 scratchpad focus (an SVECTOR)
    u16 unk12;
    u16 focusZ;                         // 0x14
    u8 pad16[2];
    u16 posX;                           // 0x18 focus object's position (s16): Player.posX or the radar target's posX
    u16 posY;                           // 0x1A Player.posY (Camera_FocusSpike), or the radar target's posY, +0x180 when its height is negative (Camera_FocusRadarTarget)
    u16 posZ;                           // 0x1C
    u8 pad1E[0x2C - 0x1E];
    s32 groundY;                        // 0x2C ground height under the focus: Player.groundY (Camera_FocusSpike), or Ground_GetHeight at the radar target's focus (Camera_UpdateRadar)
    u8 pad30[0x40 - 0x30];
    u16 focusDirX;                      // 0x40 scratchpad focusDir (an SVECTOR)
    u16 focusDirY;                      // 0x42
    u16 focusDirZ;                      // 0x44
    u8 pad46[0x60 - 0x46];
    s32 screenX;                        // 0x60 screen x of (focusX, posY - 0x80, focusZ): RotTransPers sxy & 0xFFFF
    s32 screenY;                        // 0x64 screen y of (focusX, posY - 0x80, focusZ): RotTransPers sxy >> 16; compared with 0x20/0x30 (top) and 0xE0 (bottom)
    s32 moveX;                          // 0x68 focus displacement this frame
    s32 moveY;                          // 0x6C
    s32 moveZ;                          // 0x70
    u8 pad74[4];
    s32 focusDirDot;                    // 0x78 -(focusDir . n) / 4096, n = unit XZ vector from the eye to the focus (Camera_FocusFacing); > 0 when focusDir points back toward the eye
} FollowScratch;

// The eye target of the scratchpad work area as Camera_ProbeGroundBlock_8004908C reads it (signed).
typedef struct {
    s16 eyeTargetX;                     // eye x target
    s16 eyeTargetY;                     // eye y target
    s16 eyeTargetZ;                     // eye z target
} EyeTargetScratch;

// RotTransPers' screen position and depth (Camera_FollowAimRCCar_8004AA78).
typedef struct {
    u16 x;
    u16 y;
    s32 a;
} ScreenPos;

// RotTransPers' screen position and depth (Slingshot_AimMarker_8004AF98: y signed).
typedef struct {
    struct {
        u16 vx;
        s16 vy;
    } s;

    s32 z;
} AimScreenPos;

typedef struct {
    u32 tag;
    u32 code;
    u32 xy0;
    u32 uv0;
    u32 xy1;
    u32 uv1;
    u32 xy2;
    u16 uv2;
    u16 pad2;
    u32 xy3;
    u16 uv3;
    u16 pad3;
} PolyFT4;

typedef struct {
    u32 tag;
    u32 code;
    u32 xy0;
    u32 xy1;
} LineF2;

// The tpage packet after the cross is libgpu.h's DR_TPAGE; both are linked with its addPrim.

// CameraActor as Camera_InitFollow_800493F4 writes it, with the halfwords CameraActor leaves as padding
// (0x50, 0x54, 0x58, 0x5C).
typedef struct FollowInitView {
    u8 pad0[0xA];
    s16 eyeX;                           // CameraActor.eye.vx
    s16 eyeY;                           // CameraActor.eye.vy
    s16 eyeZ;                           // CameraActor.eye.vz
    s16 unk10;
    s16 atX;                            // CameraActor.at.vx
    s16 atY;                            // CameraActor.at.vy
    s16 atZ;                            // CameraActor.at.vz
    s16 unk18;
    s16 lastFocusX;                     // CameraActor.lastFocusX
    s16 lastPosY;                       // CameraActor.lastPosY
    s16 lastFocusZ;                     // CameraActor.lastFocusZ
    u8 pad20[0x30 - 0x20];
    s8 stillFrames;                     // CameraActor.stillFrames
    s8 moveFrames;                      // CameraActor.moveFrames
    s8 recenterTimer;                   // CameraActor.recenterTimer
    s8 snap;                            // CameraActor.snap (1 here)
    s8 swingTimer;                      // CameraActor.swingTimer
    s8 blockHold;                       // CameraActor.blockHold
    s8 blockFrames;                     // CameraActor.blockFrames
    s8 clearFrames;                     // CameraActor.clearFrames
    s32 dist;                           // CameraActor.dist (0x460)
    s32 unk3C;
    s32 yaw;                            // CameraActor.yaw
    s32 prevYaw;                        // CameraActor.prevYaw
    u8 pad48[0x50 - 0x48];
    s16 unk50;
    s16 eyeNudgeY;                      // CameraActor.eyeNudgeY
    s16 unk54;
    s16 unk56;
    s16 unk58;
    s16 atNudgeY;                       // CameraActor.atNudgeY
    s16 unk5C;
    s16 unk5E;
    u8 pad60[0x6E - 0x60];
    s16 inputYaw;                         // CameraActor.inputYaw
    u8 pad70[0x80 - 0x70];
    s8 rcSwing;                         // CameraActor.rcSwing
    s8 rcAim;                           // CameraActor.rcAim (1 here)
} FollowInitView;

void Camera_TrackFocus_80048DF0(CameraActor *cam) {
    FollowScratch *sc;

    #ifdef APE_NATIVE
    sc = (FollowScratch *)(uintptr_t)psx_scratchpad;
    #else
    sc = (FollowScratch *)0x1F800000;
    #endif
    cam->behindYaw = Math_AngleXZ_80046360(-(s16)sc->focusDirX, -(s16)sc->focusDirZ);
    cam->yawDiff = (cam->yaw - cam->behindYaw + 0x1000) % 0x1000;
    if (cam->yawDiff > 0x800) {
        cam->yawDiff -= 0x1000;
    }

    Camera_FocusFacing_80047380(cam);

    if ((u16)D_800E5560_padLeftMag >= 0x65) {
        cam->moveFrames += (cam->moveFrames < 0xFF);
    } else {
        cam->moveFrames = 0;
    }

    if (D_800E5560_padLeftMag == 0 && cam->lastFocusX == (s16)sc->focusX &&
        cam->lastPosY == (s16)sc->posY && cam->lastFocusZ == (s16)sc->focusZ) {
        cam->stillFrames += (cam->stillFrames < 0xFF);
    } else {
        cam->stillFrames = 0;
    }

    cam->turnRate = ((s16)sc->focusDirZ * cam->prevFocusDir.vx -
                   (s16)sc->focusDirX * cam->prevFocusDir.vz) >> 12;
    cam->prevFocusDir = *(SVECTOR *)&sc->focusDirX;
}

void Camera_KeepEyeAboveGround_80048F8C(CameraActor *cam) {
    FollowScratch *sc;
    Vec3u dir;
    s32 ground;
    s32 top;

    #ifdef APE_NATIVE
    sc = (FollowScratch *)(uintptr_t)psx_scratchpad;
    #else
    sc = (FollowScratch *)0x1F800000;
    #endif
    dir.x = sc->posX - cam->eye.vx;
    dir.y = cam->eye.vy;
    dir.z = sc->posZ - cam->eye.vz;
    VectorNormalSS((SVECTOR *)&dir, (SVECTOR *)&dir);
    ground = Ground_GetHeight_80043420(cam->eye.vx + ((s16) dir.x >> 5), cam->eye.vy, cam->eye.vz + ((s16) dir.z >> 5));
    top = ground - 0x80;
    if (top < cam->eye.vy && cam->eye.vy < ground + 0x110) {
        if ((s16) sc->posY < ground + 0x100) {
            cam->eye.vy = top;
        }

        if (cam->eye.vy < (s16) sc->posY - 0x400) {
            cam->eye.vy = sc->posY - 0x400;
        }
    }
}

// Probes the ground from the eye toward the scratchpad eye target (Ground_GetHeight at (dir*step)>>10 and >>11, dir normalised, step = distance capped at 0x40: at most 0x100 and 0x80 units out); ground rising more than 0x100 above the eye target (y grows down) sets blockHold = 6, clears clearFrames, counts blockFrames and restores prevYaw (if restoreYaw and swingTimer is 0); else clears blockFrames once blockHold is 0 and counts clearFrames while stillFrames is 0.
void Camera_ProbeGroundBlock_8004908C(CameraActor *cam, s32 restoreYaw) {
    SVECTOR dir;
    EyeTargetScratch *sc;
    s32 step;
    s16 h1;
    s16 h2;

    #ifdef APE_NATIVE
    sc = (EyeTargetScratch *)(uintptr_t)psx_scratchpad;
    #else
    sc = (EyeTargetScratch *)0x1F800000;
    #endif
    dir.vx = sc->eyeTargetX - cam->eye.vx;
    dir.vy = 0;
    dir.vz = sc->eyeTargetZ - cam->eye.vz;
    step = SquareRoot0(VectorNormalSS(&dir, &dir));
    if (step >= 0x41) {
        step = 0x40;
    }

    h1 = Ground_GetHeight_80043420(cam->eye.vx + ((dir.vx * step) >> 10), cam->eye.vy,
                            cam->eye.vz + ((dir.vz * step) >> 10));
    h2 = Ground_GetHeight_80043420(cam->eye.vx + ((dir.vx * step) >> 11), cam->eye.vy,
                            cam->eye.vz + ((dir.vz * step) >> 11));

    if (h1 < sc->eyeTargetY - 0x100 || h2 < sc->eyeTargetY - 0x100) {
        if (restoreYaw != 0 && cam->swingTimer == 0) {
            cam->yaw = cam->prevYaw;
        }

        cam->clearFrames = 0;

        if (cam->blockFrames < 0xFF) {
            cam->blockFrames++;
        }

        cam->blockHold = 6;
    } else {
        if (cam->blockHold == 0) {
            cam->blockFrames = 0;
        }

        if (cam->stillFrames == 0) {
            if (cam->clearFrames < 0xFF) {
                cam->clearFrames++;
            }
        }
    }
}

// Pad.held through its absolute alias D_800E5538_padHeld (a struct: a plain u32 schedules differently).
void Camera_ReadDpad_8004925C(CameraActor *cam) {
    s32 stickX;
    s32 stickY;
    s16 limit;
    u16 *scratch;

    #ifdef APE_NATIVE
    scratch = (u16 *)(uintptr_t)psx_scratchpad;
    #else
    scratch = (u16 *)0x1F800000;
    #endif
    stickX = 0;
    stickY = 0;

    if (Game_PlayerInControl_8005DCA8() != 0) {
        if ((D_800E69C8_camRadarView == 1) && (D_800E53E0_pad.leftMag >= 0x65)) {
            stickX = D_800E53E0_pad.stick.b[2];
            stickY = D_800E53E0_pad.stick.b[3];
        }

        cam->inputYaw = 0;

        if ((stickX != 0) || ((cam->swingTimer == 0) && (cam->recenterTimer == 0))) {
            if (((u32)D_800E5538_padHeld.samples[0].w & PAD_RIGHT) || (stickX > 0)) {
                cam->inputYaw = 0x22;
                cam->stillFrames = 0;
                cam->clearFrames = 0;
            } else if (((u32)D_800E5538_padHeld.samples[0].w & PAD_LEFT) || (stickX < 0)) {
                cam->inputYaw = -0x22;
                cam->stillFrames = 0;
                cam->clearFrames = 0;
            }
        }

        cam->inputEyeY = 0;

        if (((u32)D_800E5538_padHeld.samples[0].w & PAD_UP) || (stickY > 0)) {
            limit = scratch[0xD] - 0x404;
            cam->inputEyeY = -0x30;

            if ((cam->eye.vy - 0x30) < limit) {
                cam->inputEyeY = limit - cam->eye.vy;
            }
        }

        if (((u32)D_800E5538_padHeld.samples[0].w & PAD_DOWN) || (stickY < 0)) {
            limit = scratch[0xD] + 0x100;
            cam->inputEyeY = 0x30;

            if ((cam->eye.vy + 0x30) > limit) {
                cam->inputEyeY = limit - cam->eye.vy;
            }
        }
    }
}

void Camera_InitFollow_800493F4(FollowInitView *cam) {
    cam->yaw = Math_AngleXZ_80046360(-D_800EC2A0_player.dir.vx, -D_800EC2A0_player.dir.vz);
    cam->dist = 0x460;
    cam->inputYaw = 0;
    cam->stillFrames = 0;
    cam->moveFrames = 0;
    cam->recenterTimer = 0;
    cam->swingTimer = 0;
    cam->clearFrames = 0;
    cam->blockFrames = 0;
    cam->blockHold = 0;
    cam->rcSwing = 0;
    cam->rcAim = 1;
    cam->prevYaw = cam->yaw;
    cam->lastFocusX = D_800EC2A0_player.posX;
    cam->lastPosY = D_800EC2A0_player.posY;
    cam->lastFocusZ = D_800EC2A0_player.posZ;
    cam->unk50 = 0;
    cam->eyeNudgeY = 0;
    cam->unk54 = 0;
    cam->unk58 = 0;
    cam->atNudgeY = 0;
    cam->unk5C = 0;
    cam->eyeX = D_800EC2A0_player.posX - (D_800EC2A0_player.dir.vx >> 1);
    cam->eyeY = D_800EC2A0_player.posY - 0x172;
    cam->eyeZ = D_800EC2A0_player.posZ - (D_800EC2A0_player.dir.vz >> 1);
    cam->atX = D_800EC2A0_player.posX + (D_800EC2A0_player.dir.vx >> 2);
    cam->atY = D_800EC2A0_player.posY - 0x6E;
    cam->atZ = D_800EC2A0_player.posZ + (D_800EC2A0_player.dir.vz >> 2);
    cam->snap = 1;
}

void Camera_ResetFollowToEye_80049534(void) {
    SVECTOR dir;
    CameraActor *cam;

    cam = &D_800B4E00_cameras[D_800E69A8_camFollowCam];
    cam->snap = 1;
    cam->recenterTimer = 0;
    cam->eye = D_800EC410_game.cameraEye;
    cam->stillFrames = 0;
    cam->dist = 0x460;
    cam->baseDist = 0x460;
    dir.vx = D_800EC2A0_player.posX - cam->eye.vx;
    dir.vy = 0;
    dir.vz = D_800EC2A0_player.posZ - cam->eye.vz;
    VectorNormalSS(&dir, &dir);
    cam->yaw = Math_AngleXZ_80046360(-dir.vx, -dir.vz);
}

void Camera_FollowStep_80049614(CameraActor *cam, s32 mode) {
    #ifdef APE_NATIVE
    FollowScratch *sc = (FollowScratch *)(uintptr_t)psx_scratchpad;
    #else
    FollowScratch *sc = (FollowScratch *)0x1F800000;
    #endif
    SVECTOR v;
    SVECTOR n;
    SVECTOR s;
    SVECTOR t;
    s32 sxy;
    s32 flag;
    s16 dist;
    s16 ofsB;
    s16 ofsA;
    s32 flg;
    s32 k;
    s32 m;
    s32 d;
    s32 r;
    s32 dx;
    s32 dz;
    s16 px;
    s16 py;
    s16 pz;
    s16 sx;
    s16 sy;
    s16 sz;
    s32 i;
    Pad *pd;

    if (D_800E6990_cameraCtl.followDone != 0) {
        return;
    }

    D_800E6990_cameraCtl.followDone = 1;
    v.vx = sc->focusX;
    v.vy = sc->posY - 0x80;
    v.vz = sc->focusZ;
    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    RotTransPers(&v, &sxy, &flag, &flag);
    sc->screenX = sxy & 0xFFFF;
    sc->screenY = sxy >> 16;
    ofsA = cam->atOfsY;
    ofsB = cam->eyeOfsY;
    dist = cam->baseDist;

    if (mode == 0) {
        if (D_800E6990_cameraCtl.useEyeY != 0) {
            ofsB = D_800E6990_cameraCtl.eyeYOverride;
        }

        if (D_800E6990_cameraCtl.useDist != 0) {
            dist = D_800E6990_cameraCtl.distOverride;
        }

        if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_COVER) {
            ofsB = -0xDC;
            dist = 0x26C;
        }

        if (D_800EC410_game.playerMode == PLAYER_MODE_IDLE_ANIM) {
            dist = 0x2F8;
            ofsA = -0x32;
            ofsB = -0x64;
        } else if (Player_IsUnderwater_8006BA58() != 0) {
            dist = 0x294;
            {
                s32 q = sc->moveY;
                ofsA = q << 5;
                ofsB = -(q << 3);
            }
        }
    } else if (D_800E6990_cameraCtl.radarHeightNeg == 1) {
        ofsB = 0;
        ofsA = -0x8C;
    }

    Camera_TrackFocus_80048DF0(cam);

    if (mode == 1) {
        if (sc->moveX | sc->moveY | sc->moveZ) {
            cam->stillFrames = 0;
            cam->moveFrames += (cam->moveFrames < 0xFF);
        } else {
            cam->moveFrames = 0;
            cam->stillFrames += (cam->stillFrames < 0xFF);
        }
    }

    Camera_ReadDpad_8004925C(cam);

    if (sc->focusDirDot >= -0xF9F && sc->focusDirDot < 0xF3C && ABS(cam->turnRate) < 0x640 && cam->moveFrames != 0 &&
        cam->recenterTimer == 0) {
        cam->yawDiff = cam->yawDiff * 63 / 64;
    }

    if (cam->rcSwing != 0 && RCCar_UseAimCamera_8004A998() != 0) {
        k = cam->rcSwing;
        if (k > 0) {
            if (k < 0x31) {
                m = k;
            } else {
                m = 0x30;
            }
        } else {
            m = 1;
        }

        k = 0x40 - m;
        cam->yawDiff = cam->yawDiff * k / (k + 1);
    } else if (cam->stillFrames >= 0x12 && sc->focusDirDot < 0xF3C && D_800EC410_game.playerMode != PLAYER_MODE_IDLE_ANIM) {
        k = cam->stillFrames - 0x12;
        if (k > 0) {
            if (k < 0x31) {
                m = k;
            } else {
                m = 0x30;
            }
        } else {
            m = 1;
        }

        k = 0x40 - m;
        cam->yawDiff = cam->yawDiff * k / (k + 1);
    }

    if (cam->swingTimer != 0) {
        cam->swingTimer--;
        cam->yawDiff = cam->yawDiff * 15 / 16;
        if (ABS(cam->yawDiff) < 0xB) {
            cam->swingTimer = 0;
        }
    }

    if (cam->recenterTimer != 0 && (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_COVER) {
        cam->dist += dist - 0x80;
        cam->dist /= 2;
    } else if (D_800EC410_game.playerMode == PLAYER_MODE_IDLE_ANIM) {
        cam->dist = (cam->dist * 7 + dist) / 8;
    } else {
        if (cam->dist > dist + 0x100) {
            s32 t = cam->dist * 3 + 0x100;
            cam->dist = (t + dist) / 4;
        }

        if (cam->dist < dist - 0x100) {
            s32 t = cam->dist * 3 - 0x100;
            cam->dist = (t + dist) / 4;
        }
    }

    {
        s32 t = cam->yawDiff + 0x1000;
        cam->yaw = (cam->behindYaw + t + cam->inputYaw) % 0x1000;
    }

    if (cam->recenterTimer != 0) {
        cam->recenterTimer--;
        d = (cam->recenterYaw - cam->recenterTo + 0x1000) % 0x1000;
        if (d > 0x800) {
            d -= 0x1000;
        }

        d = d * 7 / 8;
        if (ABS(d) < 0xB) {
            cam->recenterTimer = 0;
        }

        {
            s32 t = d + 0x1000;
            cam->yaw = cam->recenterYaw = (cam->recenterTo + t) % 0x1000;
        }
    }

    flg = 0;

    if (sc->focusDirDot < 0x3E8 && ABS(sc->groundY - cam->eye.vy) < 0x800) {
        pd = &D_800E53E0_pad;
        if (abs(pd->stick.b[2]) >= 0x33) {
        n.vx = cam->eye.vx - sc->focusX;
        n.vy = 0;
        n.vz = cam->eye.vz - sc->focusZ;
        VectorNormalSS(&n, &n);

        if (pd->stick.b[2] > 0) {
            s.vx = -n.vz;
            s.vz = n.vx;
        } else {
            s.vx = n.vz;
            s.vz = -n.vx;
        }

        px = sc->focusX + s.vx / 12;
        pz = sc->focusZ + s.vz / 12;
        py = sc->posY - 0x80;
        sx = (cam->eye.vx - (s16)sc->focusX) / 4;
        sy = (cam->eye.vy - py) / 4;
        sz = (cam->eye.vz - (s16)sc->focusZ) / 4;

        for (i = 0; i < 3; i++) {
            if (Ground_GetHeight_80043420(px, py, pz) < py - 0xC0) {
                flg = 1;
                break;
            }

            px += sx;
            py += sy;
            pz += sz;
        }
        }
    }

    if (sc->focusDirDot > 0x7D0 && cam->moveFrames != 0) {
        memset(&t, 0, 8);
        t.vx = sc->focusX - cam->eye.vx;
        t.vz = sc->focusZ - cam->eye.vz;
        s = t;
        VectorNormalSS(&s, &s);

        if (Ground_GetHeight_80043420(cam->eye.vx - s.vx / 32, cam->eye.vy, cam->eye.vz - s.vz / 32) < cam->eye.vy) {
            cam->swingTimer = 5;
            cam->blockFrames = 0;
            cam->blockHold = 0;
            cam->clearFrames = 0xFF;
        }
    }

    if (flg != 0 && sc->focusDirDot < 0xDAC) {
        cam->swingTimer = 8;
        cam->blockFrames = 0;
        cam->blockHold = 0;
        cam->dist -= 0x258;
        if (cam->dist < 0) {
            cam->dist = 0;
        }

        cam->dist = cam->dist * 7 / 8 + 0x258;
    }

    if (flg == 0) {
        s16 e = sc->posY - cam->lastPosY;
        if (e != 0 && abs(e) < 0x60 &&
            ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_WALK ||
             (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_RUN ||
             (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_SLIDE ||
             D_800EC2A0_player.state == PLAYER_STATE_PUSHED)) {
            if (sc->focusDirDot > 0 && e < 0) {
                e = -e * 4;
            }

            cam->eyeNudgeY = -e / 2;
            cam->atNudgeY = e / 3;
        }
    }

    sc->atTargetY = sc->posY + (ofsA - 0x80);
    d = SquareRoot0(sc->moveX * sc->moveX + sc->moveZ * sc->moveZ);
    if (d > 0x20) {
        d = 0x20;
    }

    {
        s32 bx, bz;
        dx = (s16)sc->focusDirX / 16 * d / 32;
        bx = dx;
        dz = (s16)sc->focusDirZ / 16 * d / 32;
        bz = dz;

        if (mode == 1) {
            bx = -dx;
            bz = -dz;
        }

        sc->atTargetX = sc->focusX + bx + sc->moveX * d;
        sc->atTargetZ = sc->focusZ + bz + sc->moveZ * d;
        // dead copies: keep dx/dz live so bx/bz get their own registers; needed for the byte match
        k = dx;
        m = dz;
    }

    if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_FLY && (r = sc->moveY) > 0) {
        sc->atTargetY += r << 6;
    }

    if (sc->screenY > 0xE0 && sc->moveY > 0x20 && (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_JUMP && sc->focusDirDot < 0) {
        cam->dist = cam->dist * 7 / 8;
        if (cam->dist < 0x200) {
            cam->dist = 0x200;
        }
    }

    if ((s16)sc->atTargetY > 0 && D_800EC410_game.room != ROOM_JUNGLE2) {
        sc->atTargetY = 0;
    }

    sc->eyeTargetX = cam->at.vx + (rcos(cam->yaw) * cam->dist >> 12);
    sc->eyeTargetZ = cam->at.vz + (rsin(cam->yaw) * cam->dist >> 12);
    sc->eyeTargetY = sc->posY + (ofsB - 0x80);

    if (D_800EC392_heldGadget == GADGET_SLINGSHOT && D_800E69D6_camSlingshotAim != 1) {
        Slingshot_AimMarker_8004AF98(cam);
    }

    if (cam->blockHold != 0) {
        cam->blockHold--;
    }

    Camera_ProbeGroundBlock_8004908C(cam, 0);

    if (cam->blockHold != 0) {
        if (cam->blockFrames >= 5) {
            cam->dist -= 0x30;
            if (cam->dist < 0x180) {
                cam->dist = 0x180;

                if (cam->eye.vy < (s16)sc->posY - 0x60) {
                    cam->eyeNudgeY = 8;
                }
            }

            cam->baseDist = cam->dist;
        }

        sc->eyeTargetX = cam->at.vx + (rcos(cam->yaw) * cam->dist >> 12);
        sc->eyeTargetZ = cam->at.vz + (rsin(cam->yaw) * cam->dist >> 12);
        Camera_ProbeGroundBlock_8004908C(cam, 1);
    }

    if (cam->swingTimer == 0 && cam->baseDist < 0x460 && cam->clearFrames >= 0xD) {
        cam->baseDist = (cam->baseDist * 3 + 0x460) / 4;
    }

    if (!(D_800EC410_game.freezeFlags & FREEZE_PLAYER) && cam->swingTimer == 0) {
        sc->eyeTargetX += sc->moveX * 3 / 2;
        sc->eyeTargetZ += sc->moveZ * 3 / 2;
    }

    if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_FLY && (r = sc->moveY) > 0) {
        sc->eyeTargetY -= r << 6;
    }

    if ((s16)sc->eyeTargetY > 0) {
        sc->eyeTargetY = 0;
    }

    if (D_800EC2FE_playerState == PLAYER_STATE_PIT_FALL) {
        sc->eyeTargetX = sc->focusX - (s16)sc->focusDirX / 64;
        sc->eyeTargetZ = sc->focusZ - (s16)sc->focusDirZ / 64;
    }

    if (cam->snap != 0) {
        cam->at.vx = sc->focusX + (s16)sc->focusDirX / 16;
        cam->at.vy = (u16)(sc->posY + (ofsA - 0x80));
        cam->at.vz = sc->focusZ + (s16)sc->focusDirZ / 16;
    }

    cam->at.vx = ((s16)sc->atTargetX + cam->at.vx * 31) / 32;
    cam->at.vz = ((s16)sc->atTargetZ + cam->at.vz * 31) / 32;

    if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_JUMP) {
        cam->at.vy = ((s16)sc->atTargetY + cam->at.vy * 31) / 32;
    } else {
        cam->at.vy = ((s16)sc->atTargetY + cam->at.vy * 15) / 16;
    }

    if (sc->screenY < ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_FLY ? 0x30 : 0x20)) {
        if (sc->moveY < 0) {
            cam->atNudgeY = sc->moveY - 8;
        }
    }

    if (sc->screenY > 0xE0 && sc->moveY > 0) {
        cam->atNudgeY += sc->moveY / 2;
        if (cam->atNudgeY > 0x60) {
            cam->atNudgeY = 0x60;
        }
    }

    cam->at.vy += cam->atNudgeY;
    cam->atNudgeY = cam->atNudgeY * 7 / 8;

    if (cam->snap != 0) {
        *(SVECTOR *)&cam->eye.vx = *(SVECTOR *)sc;
        n.vx = cam->at.vx - cam->eye.vx;
        n.vy = 0;
        n.vz = cam->at.vz - cam->eye.vz;
        VectorNormalSS(&n, &n);
        cam->yaw = Math_AngleXZ_80046360(-n.vx, -n.vz);
    } else {
        cam->eye.vx = ((s16)sc->eyeTargetX + cam->eye.vx) / 2;
        cam->eye.vz = ((s16)sc->eyeTargetZ + cam->eye.vz) / 2;

        if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_JUMP) {
            cam->eye.vy = ((s16)sc->eyeTargetY + cam->eye.vy * 63) / 64;
        } else {
            cam->eye.vy = ((s16)sc->eyeTargetY + cam->eye.vy * 31) / 32;
        }

        cam->eye.vy += cam->inputEyeY;
        cam->eye.vy += cam->eyeNudgeY;
        cam->eyeNudgeY = cam->eyeNudgeY * 7 / 8;
    }

    if (D_800EC2FE_playerState != PLAYER_STATE_PIT_FALL) {
        Camera_KeepEyeAboveGround_80048F8C(cam);
    }

    {
        s32 x = cam->at.vx - cam->eye.vx;
        s32 z = cam->at.vz - cam->eye.vz;
        cam->lastFocusX = sc->focusX;
        cam->lastPosY = sc->posY;
        cam->lastFocusZ = sc->focusZ;
        cam->dist = SquareRoot0(x * x + z * z);
    }

    cam->snap = 0;
    cam->prevYaw = cam->yaw;
}

// True while Spike rides (playerMode 2) in rooms 0x48-0x4C: Camera_UpdateFollow then runs bns.09C000's SpecterLand_RideCamFollow_8013D000 and Camera_Select refuses the look camera.
s32 Camera_IsSpecterLandRide_8004A960(void) {
    s32 ret;
    u32 tmp;

    ret = 0;

    if (D_800EC410_game.playerMode == PLAYER_MODE_SPECTER_RIDE) {
        tmp = D_800EC410_game.room - 0x48;
        ret = tmp < 5U;
    }

    return ret;
}

// True when Camera_UpdateFollow uses Camera_FollowAimRCCar_8004AA78: no boss hook for the room,
// gadget 7 held, D_800F5B50_rcCarActive set, D_800EC410_game.playerMode == 0, and not in rooms
// 0x35, 0x36, 0x3A, 0x50, 0x52, 0x54 or 0x61.
s32 RCCar_UseAimCamera_8004A998(void) {
    if (Boss_RoomId_8005AB20() != BOSS_NONE) {
        return 0;
    }

    return (D_800EC392_heldGadget == GADGET_RC_CAR) && (D_800F5B50_rcCarActive != 0) && (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) &&
           (D_800EC410_game.room != ROOM_PLANTB3) && (D_800EC410_game.room != ROOM_MACHIA1) &&
           (D_800EC410_game.room != ROOM_MACHIA2) && (D_800EC410_game.room != ROOM_AMUSEF3) &&
           (D_800EC410_game.room != ROOM_AMUSEF5) && (D_800EC410_game.room != ROOM_AMUSEF7) &&
           (D_800EC410_game.room != ROOM_TUTO6);
}

// Sets the follow camera's rcAim = 1 (Gadget_Switch): the RC-car camera turns focusDir toward the car.
void Camera_AimAtRCCar_8004AA44(void) {
    CameraActor *p = D_800B4E00_cameras + D_800E69A8_camFollowCam;
    p->rcAim = 1;
}

void Camera_FollowAimRCCar_8004AA78(CameraActor *a) {
    #ifdef APE_NATIVE
    FollowScratch *sp = (FollowScratch *)(uintptr_t)psx_scratchpad;
    #else
    FollowScratch *sp = (FollowScratch *)0x1F800000;
    #endif
    SVECTOR v;
    ScreenPos o;
    s16 x;
    s16 y;
    s16 z;
    s32 d;
    s32 dx;
    s32 dz;
    s32 q;
    s32 t;
    s32 u;
    s32 r;

    x = D_800F5AE0_rcCar.posX;
    y = D_800F5AE0_rcCar.posY;
    v.vx = x + D_800F5AE0_rcCar.moveX * 4;
    v.vy = y;
    z = D_800F5AE0_rcCar.posZ;
    v.vz = z + D_800F5AE0_rcCar.moveZ * 4;
    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    d = RotTransPers(&v, &o, &o.a, &o.a);
    if (d <= 0) {
        d = 1;
    }

    dx = x - D_800EC2A0_player.posX;
    dz = z - D_800EC2A0_player.posZ;
    q = 0x2900 / d;
    r = SquareRoot0(dx * dx + dz * dz);
    a->rcSwing = 0;

    if (r > 0x180 && D_800E5562_padRightMag != 0) {
        t = q + 0x10;
        if (t > 0) {
            u = 0x28;

            if (t < 0x29) {
                u = t;
            }
        } else {
            u = 1;
        }

        t = u * 0x28 / 32;
        if (t >= 0x10) {
            u = 0x28;

            if (t < 0x29) {
                u = t;
            }
        } else {
            u = 0x10;
        }

        a->rcSwing = u;
    }

    if (D_800E5562_padRightMag > 20) {
        a->rcAim = 1;
    }

    if (D_800E6996_camCurType == 1 && a->rcAim != 0) {
        sp->focusDirX = x - D_800EC2A0_player.posX;
        sp->focusDirY = y - D_800EC2A0_player.posY;
        sp->focusDirZ = z - D_800EC2A0_player.posZ;
        VectorNormalSS((SVECTOR *)&sp->focusDirX, (SVECTOR *)&sp->focusDirX);
    }

    Camera_FollowStep_80049614(a, 0);
}

void Camera_FirstPerson_8004ACA4(CameraActor *actor) {
    MATRIX mat;
    #ifdef APE_NATIVE
    FollowScratch *sp = (FollowScratch *)(uintptr_t)psx_scratchpad;
    #else
    FollowScratch *sp = (FollowScratch *)0x1F800000;
    #endif
    s32 yOfs;
    s32 angle;
    s32 rot;
    s32 pitch;
    s16 limit;
    s16 temp;

    if (D_800E6990_cameraCtl.slingshotAim == 1) {
        D_800E6990_cameraCtl.lookMode = CAMERA_LOOK_OFF;
    }

    if (D_800E6990_cameraCtl.curType != 2) {
        Camera_PlaceBehindSpike_80048D30(actor, (SVECTOR *)&sp->focusX, actor->dist);
        actor->at.vy = sp->posY - 0x12C;
        actor->eye.vy = sp->posY - 0x12C;
        actor->dist = (actor->dist + 0xE00) / 8;
        return;
    }

    yOfs = 0;

    if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_COVER) {
        yOfs = 0x50;
    }

    angle = D_800E53E0_pad.stick.b[2] / 4;

    if (D_800E53E0_pad.held & PAD_LEFT) {
        angle -= 0x18;
    }

    rot = angle;

    if (D_800E53E0_pad.held & PAD_RIGHT) {
        rot += 0x18;
    }

    Matrix_Identity_8004639C(&mat);
    RotMatrixY(rot, &mat);
    ApplyMatrixSV(&mat, &D_800EC2A0_player.dir, &D_800EC2A0_player.dir);
    VectorNormalSS(&D_800EC2A0_player.dir, &D_800EC2A0_player.dir);

    temp = D_800EC2A0_player.posX + D_800EC2A0_player.dir.vx / 2;
    actor->at.vx = temp;
    sp->atTargetX = temp;

    temp = D_800EC2A0_player.posZ + D_800EC2A0_player.dir.vz / 2;
    actor->at.vz = temp;
    sp->atTargetZ = temp;

    pitch = actor->at.vy + D_800E53E0_pad.stick.b[3] * 2;

    if (D_800E53E0_pad.held & PAD_UP) {
        pitch += 0x100;
    }

    if (D_800E53E0_pad.held & PAD_DOWN) {
        pitch -= 0x100;
    }

    sp->atTargetY = pitch;

    limit = actor->eye.vy + 0x400;

    if (D_800E6990_cameraCtl.slingshotAim != 1) {
        limit = actor->eye.vy + 0x734;
    }

    if (limit < (s16)sp->atTargetY) {
        sp->atTargetY = limit;
    }

    if ((s16)sp->atTargetY < actor->eye.vy - 0xABC) {
        sp->atTargetY = actor->eye.vy - 0xABC;
    }

    sp->eyeTargetX = D_800EC2A0_player.posX;
    sp->eyeTargetY = D_800EC2A0_player.posY + (yOfs - 0xC8);
    sp->eyeTargetZ = D_800EC2A0_player.posZ;
    Camera_EaseAt_80047578(actor, 4, 3, 4);
    Camera_EaseEye_80047484(actor, 4, 3, 4);

    D_800E6990_cameraCtl.unk33 = 0;
    Camera_PlaceBehindSpike_80048D30(&D_800B4E00_cameras[D_800E6990_cameraCtl.followCam], (SVECTOR *)&sp->focusX, 0x333);

    if (D_800EC410_game.playerMode == PLAYER_MODE_TANK) {
        ((void (*)(s32, CameraActor *))Camera_CallVehicleHook_8004B5B0)(2, actor);
        return;
    }

    if (D_800E6990_cameraCtl.slingshotAim == 1) {
        Slingshot_AimMarker_8004AF98(actor);
    }
}

// Slingshot aim marker. Camera_FirstPerson calls it in the target view (camSlingshotAim); Camera_FollowStep and
// four stage-overlay cameras call it outside it with the Slingshot held. In the target view it draws a textured
// sprite (the same quad twice) at the screen centre (0xC0, 0x80), pulsing in player states 0x82-0x84 / 0x86.
// Otherwise, only in those states, the left stick turns the camera actor's yaw (o->yaw) and its Y moves
// scratchpad[1], and the sprite is drawn at half size at a point ahead of Spike and 0x80 above his feet, with
// a short line at the ground below it.
void Slingshot_AimMarker_8004AF98(CameraActor *o) {
    #ifdef APE_NATIVE
    s16 *scr = (s16 *)(uintptr_t)psx_scratchpad;
    #else
    s16 *scr = (s16 *)0x1F800000;
    #endif
    SVECTOR v;
    AimScreenPos out;
    s32 sx;
    s32 sy;
    s32 mode;
    s32 half;
    s16 x;
    s16 y;
    s32 i;
    s16 w;
    s16 h;
    s32 t;
    Pad *pad;
    PolyFT4 *p;
    u8 *pp;
    u32 *ot;

    mode = 1;
    half = 0;

    if (EventCam_IsPlaying_8004D124() != 0) {
        return;
    }

    if (D_800E69D6_camSlingshotAim != 0) {
        x = 0xC0;
        y = 0x80;

        switch (D_800EC2FE_playerState) {
        case 0x82:
        case 0x83:
        case 0x84:
        case 0x86:
            mode = 2;
            break;
        }
    } else {
        half = 1;

        switch (D_800EC2FE_playerState) {
        case 0x82:
        case 0x83:
        case 0x84:
        case 0x86:
            break;
        default:
            // goto end, not return or a case body: both change the code; needed for the byte match
            mode = 0;
            goto end;
        }

        {
            pad = (Pad *)&D_800E53E0_pad;
            mode = 2;

            if ((pad->leftMag >= 0x33) && (Boss_RoomId_8005AB20() == BOSS_NONE)) {
                if (pad->stick.b[2] > 0) {
                    o->yaw = (o->yaw + 0xFEA) % 0x1000;
                    o->stillFrames = 0;
                } else {
                    o->yaw = (o->yaw + 0x1016) % 0x1000;
                    o->stillFrames = 0;
                }

                if (D_800E5483_padStickLeftY < (-0x50)) {
                    scr[1] += *(u16 *)&o->dist;
                    {
                        s32 nv = scr[1];

                        if ((D_800EC2A0_player.posY - 0x40) < nv) {
                            scr[1] = D_800EC2A0_player.posY - 0x40;
                        }
                    }
                } else if (D_800E5483_padStickLeftY > 0x50) {
                    scr[1] -= *(u16 *)&o->dist;
                }
            }

            SetRotMatrix(&D_800E7980_viewMatrix);
            SetTransMatrix(&D_800E7980_viewMatrix);
            v.vy = D_800EC2A0_player.posY - 0x80;
            v.vx = D_800EC2A0_player.posX + (D_800EC2A0_player.dir.vx / 3);
            v.vz = D_800EC2A0_player.posZ + (D_800EC2A0_player.dir.vz / 3);
            RotTransPers(&v, &out.s, &out.z, &out.z);
            x = out.s.vx;
            y = out.s.vy;
            v.vy = Ground_GetHeight_80043420(v.vx, v.vy, v.vz);
            RotTransPers(&v, &out.s, &out.z, &out.z);
            pp = (u8 *)D_800EC410_game.prim;
            {
                // block-local ot: a single-set pseudo, separate from the loop's ot below
                u32 *ot;
                s32 idx;
                u16 ux;

                ux = out.s.vx;
                sy = out.s.vy << 16;
                idx = D_800EC410_game.bufIdx;
                pp[3] = 3;
                sx = (s16)ux;
                ((LineF2 *)pp)->code = 0x43010101;
                ((LineF2 *)pp)->xy0 = sy | ((sx - 7) & 0xFFFF);
                ((LineF2 *)pp)->xy1 = sy | ((sx + 7) & 0xFFFF);
                ot = D_800EC410_game.db[idx].ot;
                addPrim(&ot[2], pp);
                pp += sizeof(LineF2);
                pp[3] = 1;
                ((DR_TPAGE *)pp)->code[0] = _get_mode(0, 1, getTPage(0, 0, 0, 0));
                addPrim(&ot[2], pp);
            }

            pp += sizeof(DR_TPAGE);
            D_800EC410_game.prim = pp;
        }
    }

end:
    if (mode == 0) {
        return;
    }

    for (i = 2; i > 0; i--) {
        if (mode == 2) {
            t = D_800B8D70_aimMarkerTimer & 0x1F;
            if (t >= 0x10) {
                t = 0x1F - t;
            }

            w = t + 0xC;
            h = t + 0xC;
        } else {
            D_800B8D70_aimMarkerTimer = 0x13;
            w = 0x18;
            h = w;
        }

        ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        p = (PolyFT4 *)D_800EC410_game.prim;

        if (half) {
            w = w >> 1;
            h = h >> 1;
        }

        setlen(p, 9);
        p->code = 0x2F000000;
        p->xy0 = ((y - h) << 16) | ((x - w) & 0xFFFF);
        p->xy1 = ((y - h) << 16) | ((x + w) & 0xFFFF);
        p->xy2 = ((y + h) << 16) | ((x - w) & 0xFFFF);
        p->xy3 = ((y + h) << 16) | ((x + w) & 0xFFFF);
        p->uv0 = 0x7D2D0040;
        p->uv1 = 0x1B006F;
        p->uv2 = 0x3040;
        p->uv3 = 0x306F;
        addPrim(&ot[1], p);
        p++;
        D_800EC410_game.prim = p;
    }

    D_800B8D70_aimMarkerTimer++;
}

void Camera_StartSlingshotAim_8004B4D8(void) {
    if ((D_800E6990_cameraCtl.slingshotAim != 1) && (Boss_DenySlingshotAim_8005AB8C() == 0)) {
        D_800E6990_cameraCtl.slingshotAim = 1;
        Sound_PlaySE_800878D0(4);
    }
}

void Camera_EndSlingshotAim_8004B530(void) {
    if (D_800E6990_cameraCtl.slingshotAim != 0) {
        D_800E6990_cameraCtl.slingshotAim = 0;
        Sound_PlaySE_800878D0(5);
    }
}

// ---- Look-at, vehicle hooks and the boat camera --------------------------
// CameraActor.at as Camera_GetCurrentAt_8004B56C copies it: two unaligned words.
typedef struct AtWords {
    s32 x;
    s32 y;
} __attribute__((packed)) AtWords;

// The camera's scratchpad work area (0x1F800000) as the boat camera reads it.
typedef struct {
    s16 eyeTargetX;                     // eye x target
    s16 eyeTargetY;                     // eye y target
    s16 eyeTargetZ;                     // eye z target
    s16 unk6;
    s16 atTargetX;                      // look-at x target
    s16 atTargetY;                      // look-at y target
    s16 atTargetZ;                      // look-at z target
    s16 unkE;
    s16 focusX;                         // scratchpad focus x (Spike's position, y - 0x80)
    s16 focusY;                         // scratchpad focus y (Spike's position, y - 0x80)
    s16 focusZ;                         // scratchpad focus z (Spike's position, y - 0x80)
    s16 unk16;
    s32 pad18[23];
    s32 focusDirCross;                  // (focusDir.vx * n.vz - focusDir.vz * n.vx) / 4096, n = unit XZ vector from the eye to the focus (Camera_FocusFacing, also its return value)
} BoatScratch;

void Camera_GetCurrentAt_8004B56C(AtWords *out) {
    AtWords *src = (AtWords *)&D_800E6998_camCur->at;
    *out = *src;
}

void Camera_ForceFollow_8004B5A0(void) {
    D_800E69D2_camForceFollow = 1;
}

// playerMode 1 (riding the kind-1 vehicle) camera: calls D_80141390_specterFactoryTankCams[idx] (room 0x38) or D_8014440C_tvTowerTankCams[idx] (room 0x42), the bns 078000 / 082800 overlays' tables, with arg.
// Callers pass only idx and arg: tbl is never passed, so in any other room the call goes through whatever a2 holds.
void Camera_CallVehicleHook_8004B5B0(int idx, int arg, VehicleCamFn *tbl) {
    if (D_800EC410_game.room == ROOM_PLANTB1) {
        tbl = D_80141390_specterFactoryTankCams;
    } else if (D_800EC410_game.room == ROOM_BUILDA4) {
        tbl = D_8014440C_tvTowerTankCams;
    }

    tbl[idx](arg);
}

// Follow camera while Spike rides the boat (playerMode 3, kind-2 vehicle): orbits him at dist -> 0x464, d-pad left/right or his facing turn it, up/down raise/lower; eases with Camera_EaseAt(8,8,8) / Camera_EaseEye(5,8,5)
void Camera_FollowBoat_8004B61C(CameraActor *cam) {
    #ifdef APE_NATIVE
    BoatScratch *sp = (BoatScratch *)(uintptr_t)psx_scratchpad;
    #else
    BoatScratch *sp = (BoatScratch *)0x1F800000;
    #endif

    sp->focusX = D_800EC2A0_player.posX;
    sp->focusY = D_800EC2A0_player.posY - 0x80;
    sp->focusZ = D_800EC2A0_player.posZ;
    cam->dist = (cam->dist + 0x464) / 2;
    Camera_FocusFacing_80047380(cam);

    if (((u32)D_800E5538_padHeld.samples[0].w & (PAD_RIGHT | PAD_LEFT)) == 0) {
        if (sp->focusDirCross < -0xB6) {
            cam->yaw = (cam->yaw + 0x1016) % 0x1000;
        } else if (sp->focusDirCross >= 0xB7) {
            cam->yaw = (cam->yaw + 0xFEA) % 0x1000;
        }
    } else {
        if ((u32)D_800E5538_padHeld.samples[0].w & PAD_LEFT) {
            cam->yaw = (cam->yaw + 0xFC8) % 0x1000;
        }

        if ((u32)D_800E5538_padHeld.samples[0].w & PAD_RIGHT) {
            cam->yaw = (cam->yaw + 0x1038) % 0x1000;
        }
    }

    sp->atTargetX = sp->focusX;
    sp->atTargetY = sp->focusY;
    sp->atTargetZ = sp->focusZ;
    sp->eyeTargetX = sp->focusX + ((rcos(cam->yaw) * cam->dist) >> 12);
    sp->eyeTargetY = sp->focusY - 0x1E0;
    sp->eyeTargetZ = sp->focusZ + ((rsin(cam->yaw) * cam->dist) >> 12);

    if (D_800E53E0_pad.held & PAD_DOWN) {
        sp->eyeTargetY += 0x180;
    }

    if (D_800E53E0_pad.held & PAD_UP) {
        sp->eyeTargetY -= 0x200;
        sp->atTargetY += 0x100;
    }

    Camera_EaseAt_80047578(cam, 8, 8, 8);
    Camera_EaseEye_80047484(cam, 5, 8, 5);
}

// Clears the follow camera's (D_800E69A8_camFollowCam) follow timers swingTimer/blockHold/blockFrames/clearFrames (0x34-0x37); called by the boat and tank Ridden callbacks when Spike gets off
void Camera_ClearFollowTimers_8004B85C(void) {
    CameraActor *p = D_800B4E00_cameras + D_800E69A8_camFollowCam;
    p->swingTimer = 0;
    p->blockFrames = 0;
    p->blockHold = 0;
    p->clearFrames = 0;
}
