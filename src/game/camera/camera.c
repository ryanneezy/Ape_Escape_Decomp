// camera.c: the camera system's core (the view matrix, the 12 camera actors and which one is current, the
// blend between them, the per-frame update and its focus on Spike or the radar target, the room's camera
// file, look / first-person and radar close-up switching, the shake, the darken fade, and the HUD's
// shoulder-button hints), 0x80046690-0x80048DE4, Camera_LookAt .. Camera_PlaceBehindSpike in address
// order. One of the developers' original files, recovered from the link layout: nop padding closes the
// text on both sides (2 words after func_80046638, 3 before Camera_TrackFocus at 0x80048DF0); its rodata
// (from D_800A4DA0_strCameraNameError) and data (D_800AF1C0_hudIconSprites, D_800AF200_defaultCameraData)
// are its own.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Camera_CallVehicleHook_8004B5B0
#define DECLARES_Camera_FollowBoat_8004B61C
#define DECLARES_Camera_InitFollow_800493F4
#define DECLARES_Camera_InitScripted_8004C304
#define DECLARES_Ground_GetHeight_80043420
#include "ctx.h"
#include "game.h"
#include "camera.h"
#include "hud.h"
#include "gadget.h"
#include "player.h"
#include "pad.h"
#include "monkey.h"
#include "sound.h"
#include "collision.h"
#ifdef APE_NATIVE
#include <stdio.h>
#endif
#include "mem.h"
#include "roommodel.h"
#include "libgte.h"
#include "room.h"
#include "matrix.h"

#ifdef APE_NATIVE
void Camera_FollowBoat_8004B61C(CameraActor *cam);
#else
// Declared as taking 2 arguments (the definition takes 3): the shipped code in this file needs it.
void Camera_CallVehicleHook_8004B5B0(int idx, int arg);
// Declared as taking no arguments (the definition takes 1): the shipped code in this file needs it.
void Camera_FollowBoat_8004B61C(void);
#endif

#ifdef APE_NATIVE
struct FollowInitView;
void Camera_InitFollow_800493F4(struct FollowInitView *cam);
void Camera_InitScripted_8004C304(CameraActor *cam);
#else
// Declared as taking no arguments (the definition takes 1): the shipped code in this file needs it.
void Camera_InitFollow_800493F4(void);
void Camera_InitScripted_8004C304(void);
#endif

#ifdef APE_NATIVE
s32 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);
#else
// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);
#endif

#ifdef APE_NATIVE
#define SCRATCH ((FacingScratch *)(uintptr_t)psx_scratchpad)
#else
#define SCRATCH ((FacingScratch *)0x1F800000)
#endif

// A flat rectangle packet (Screen_Darken_800469B0).
typedef struct {
    u32 addr:24;
    u32 len:8;
    u32 code;
    u32 xy;
    u32 wh;
} PrimTile;

// A sprite packet behind its draw-mode word (Hud_DrawIcon_80046AEC).
typedef struct {
    u32 addr:24;
    u32 len:8;
    u32 tpage;
    u32 code;
    u32 xy;
    u32 uvclut;
    u32 wh;
} PrimSprite;

// A HUD icon: D_800AF1C0_hudIconSprites[].
typedef struct {
    u8 u, v, w, h;
    u16 clut;
    u16 tpage;
} HudIconSprite;

// Game.cameraEye as Camera_GetEye_800470EC copies it: two words.
typedef struct {
    s32 unk0;
    s32 unk4;
} __attribute__((packed)) EyeWords;

// Game as Camera_GetEye_800470EC reads it: cameraEye as two unaligned words.
typedef struct {
    u8 pad[0x8260];
    EyeWords cameraEye;                 // Game.cameraEye
} GameEyeView;

// The camera's scratchpad work area (0x1F800000) as Camera_FocusFacing_80047380 reads it: the focus point
// and direction as words.
typedef struct {
    char pad0[0x10];
    s32 focusX;                         // scratchpad focus x (read as s32; low half used)
    s32 focusZ;                         // scratchpad focus z (read as s32; low half used)
    char pad18[0x28];
    s32 focusDirX;                      // scratchpad focusDir x
    s32 focusDirZ;                      // scratchpad focusDir z
    char pad48[0x2C];
    s32 focusDirCross;                  // (focusDir.vx * n.vz - focusDir.vz * n.vx) / 4096, n = unit XZ vector from the eye to the focus (Camera_FocusFacing, also its return value)
    s32 focusDirDot;                    // -(focusDir . n) / 4096, n = unit XZ vector from the eye to the focus (Camera_FocusFacing); > 0 when focusDir points back toward the eye
} FacingScratch;

// The camera's scratchpad work area (0x1F800000) as the ease functions read it.
typedef struct {
    s16 eyeTargetX;                     // eye x target (Camera_EaseEye eases eye.vx toward it)
    u16 eyeTargetY;                     // eye y target (Camera_EaseEye eases eye.vy toward it)
    u16 eyeTargetZ;                     // eye z target (Camera_EaseEye eases eye.vz toward it)
    u8 pad6[2];
    s16 atTargetX;                      // look-at x target (Camera_EaseAt eases at.vx toward it)
    s16 atTargetY;                      // look-at y target (Camera_EaseAt eases at.vy toward it)
    s16 atTargetZ;                      // look-at z target (Camera_EaseAt eases at.vz toward it)
} EaseScratch;

// The camera's scratchpad work area (0x1F800000) as the focus functions fill it.
typedef struct {
    u8 pad0[0x10];
    SVECTOR focus;                      // 0x10 the focus point: Spike's root bone, or 0x80 above the radar target
    SVECTOR target;                     // 0x18 the focused object's position (Spike, or the radar target)
    u8 pad20[0x2C - 0x20];
    s32 groundY;                        // 0x2C ground height under the focus: Player.groundY (Camera_FocusSpike), or Ground_GetHeight at the radar target's focus (Camera_UpdateRadar)
    u8 pad30[0x40 - 0x30];
    SVECTOR focusDir;                   // 0x40 the focused object's facing
    u8 pad48[0x68 - 0x48];
    s32 moveX;                          // 0x68 focus displacement this frame (Player.moveX, Monkey.moveX)
    s32 moveY;                          // 0x6C
    s32 moveZ;                          // 0x70
} FocusScratch;

// The room's camera file (Game.cameraData, else D_800AF200_defaultCameraData).
typedef struct {
    u16 magic;
    u8 magic2;                          // 0x4D 'M': with magic 0x4143 the header starts "CAM"
    u8 pad3;
    u16 zoneCount;                      // number of CameraZones
    u16 seqCamCount;                    // number of sequence cameras
    u16 eventCamCount;                  // number of event cameras
    u16 seqCamsOfs;                     // byte offset of the sequence cameras from the header
    u16 eventCamsOfs;                   // byte offset of the event cameras from the header
    u16 dataOfs;                        // byte offset of the data script list (u16 count; the entries start 8 bytes after it)
} CameraFileHeader;

// The camera shake: D_800E6A10_camShake.
typedef struct {
    s16 ofsX;                           // shake offset x: added to cameraEye.vx and *3/2 to cameraAt.vx, negated each frame
    s16 ofsY;                           // shake offset y: added to cameraEye.vy and *3/2 to cameraAt.vy, negated each frame
    s16 ofsZ;                           // shake offset z: added to cameraEye.vz and *3/2 to cameraAt.vz, negated each frame
    s16 unk6;
    u8 timer;                           // frames of shake left (10 / 11 / 12 by level); offsets halve below 4
    u8 level;                           // strength of the running shake (Camera_Shake arg, 0..2)
} CameraShake;

extern void func_8013D000(CameraActor *);

void Camera_StopShake_80048A0C(void);
void Camera_FocusSpike_80047DC4(void);
void Camera_Blend_80048010(void);
void Camera_UpdateFollow_800482E0(CameraActor *cam);
void Camera_UpdateLook_80048474(CameraActor *cam);
void Camera_UpdateRadar_8004877C(CameraActor *cam);
void Camera_UpdateShake_80048BDC(void);
void Camera_DenyViewChange_800489AC(void);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
HudIconSprite D_800AF1C0_hudIconSprites[] = {
    { 216, 144, 24, 22, 0x7CDD, 55 }, { 24, 176, 22, 16, 0x7C5D, 23 }, { 24, 176, 22, 16, 0x7C9D, 23 },
    { 120, 152, 16, 16, 0x7E1D, 23 }, { 96, 128, 18, 16, 0x7E1D, 23 }, { 176, 128, 18, 16, 0x7C5D, 23 },
    { 136, 128, 16, 16, 0x7E1D, 23 }, { 152, 128, 17, 16, 0x7E5D, 23 },
};
CameraFileHeader D_800AF200_defaultCameraData = { 0x4143, 77, 46, 0, 0, 0, 0, 0, 0 };
char D_800A4DA0_strCameraNameError[] = "CameraName Error %s\n";
#ifndef APE_NATIVE
extern SVECTOR D_800E69A0_camShift;
#endif
CameraShake D_800E6A10_camShake;

// Data other files use too (declared in their headers), defined in the file that owns it.
CameraActor *D_800B4E00_cameras = 0;
void *D_800B4E04_radarTarget = 0;
CamZoneBox D_800E6980_camZoneBox;
CameraCtl D_800E6990_cameraCtl;
MATRIX D_800EC3F0_cameraRot;
HudPanels D_800F4E70_hudPanels;
Gadgets D_800F51E0_gadgets;

// Builds view matrix *m (translation -eye, yaw then pitch towards `at`) and a
// related matrix *m2, with `roll`. The in-game camera passes
// D_800F4670_cameraEye / D_800F4678_cameraAt and D_800E7980_viewMatrix.
void Camera_LookAt_80046690(SVECTOR *eye, SVECTOR *at, MATRIX *m, MATRIX *m2, s16 roll) {
    VECTOR d;
    VECTOR n;
    MATRIX rot;
    s32 x;
    s32 z;
    s32 y;
    s32 r;
    s16 s;
    s16 c;
    m->t[0] = -eye->vx;
    m->t[1] = -eye->vy;
    m->t[2] = -eye->vz;
    d.vx = at->vx - eye->vx;
    d.vy = 0;
    d.vz = at->vz - eye->vz;
    if (d.vx == 0 && d.vz == 0) {
        d.vz = 0x1000;
    }

    VectorNormal(&d, &n);
    x = n.vx;
    z = n.vz;
    d.vy = at->vy - eye->vy;
    VectorNormal(&d, &n);
    y = n.vy;
    r = SquareRoot0(n.vz * n.vz + n.vx * n.vx);
    m->m[0][0] = z;
    m->m[0][1] = 0;
    m->m[0][2] = -x;
    m->m[1][1] = r;
    m->m[2][1] = y;
    m->m[1][0] = (-x * y) >> 12;
    m->m[1][2] = -(y * z) >> 12;
    m->m[2][0] = -(r * -x) >> 12;
    m->m[2][2] = (r * z) >> 12;
    m2->m[2][2] = z;
    m2->m[0][0] = z;
    m2->m[2][1] = 0;
    m2->m[1][2] = 0;
    m2->m[1][0] = 0;
    m2->m[0][1] = 0;
    m2->m[0][2] = x;
    m2->m[2][0] = -x;
    m2->m[1][1] = 0x1000;

    if (roll != 0) {
        s = rcos(roll);
        c = rsin(roll);
        rot.m[0][0] = s;
        rot.m[0][1] = c;
        rot.m[0][2] = 0;
        // do/while(0): keeps these stores ahead of the memset call's argument setup; needed for the byte match
        do {
            rot.m[1][0] = -c;
            rot.m[1][1] = s;
        } while (0);

        rot.m[1][2] = 0;
        rot.m[2][0] = 0;
        rot.m[2][1] = 0;
        rot.m[2][2] = 0x1000;
        memset(rot.t, 0, 12);
        MulMatrix0(&rot, m, m);
    }

    ApplyMatrixLV(m, (VECTOR *)m->t, (VECTOR *)m->t);
    CompMatrix(&D_800AF180_aspectMatrix, m, m);
    MulMatrix0(m, m2, &D_800EC090_viewCameraRotMatrix);
    D_800EC410_game.cameraArea = Room_AreaAt_80079858(eye->vx, eye->vy, eye->vz);
#ifdef APE_NATIVE
    {
        extern void interp_state_capture_camera(const short rot[3][3], const int trans[3],
                                                int geom_screen, unsigned short room, int event_cam_active);
        int32_t trans32[3] = { m->t[0], m->t[1], m->t[2] };
        interp_state_capture_camera(m->m, trans32, D_800E6990_cameraCtl.geomScreen,
                                    D_800EC410_game.room, EventCam_IsPlaying_8004D124());
    }
#endif
}

// True when the Monkey Radar (gadget 2) is held and its L2 close-up can be used
// (Game_PlayerInControl_8005DCA8, not swimming, inputLock != 0xB); never in rooms
// 0x58..0x62 (among them the Time Station hall 0x58 and the gadget training
// rooms 0x5C-0x62). The gadget help text: "Press L2 button for a close-up view"
// (PAL .bin 0xC9D5C).
s32 Radar_CloseUpAvailable_8004690C(void) {
    s32 ok;

    if ((D_800EC410_game.room - 0x58) < 0xBU) {
        return 0;
    }

    if (D_800EC410_game.inputLock == INPUT_LOCKED) {
        return 0;
    }

    if (Player_IsSwimming_80068BDC() != 0) {
        return 0;
    }

    ok = 0;

    if (D_800EC392_heldGadget == GADGET_RADAR) {
        ok = Game_PlayerInControl_8005DCA8() != 0;
    }

    return ok;
}

// empty; radar close-up toggle case radarView == 2 calls it
void Camera_EmptyStub_80046990(void) {
}

void Camera_StartDarkenFade_80046998(s32 count, s32 level, s32 step) {
    D_800E6990_cameraCtl.darkenCount = count;
    D_800E6990_cameraCtl.darkenLevel = level;
    D_800E6990_cameraCtl.darkenStep = step;
}

void Screen_Darken_800469B0(s32 shade) {
    PrimTile *p;
    OtTagBuf *b;

    p = (PrimTile *)D_800EC410_game.prim;
    b = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    p->len = 3;
    p->code = (shade << 16 | shade << 8 | shade) | 0x62000000;
    p->xy = 0;
    p->wh = 0x01000180;
    p->addr = b->ot[0].addr;
    b->ot[0].addr = PTOI(u32, p);
    p++;
    p->len = 1;
    p->code = _get_mode(0, 1, getTPage(0, 2, 0, 0));
    p->addr = b->ot[0].addr;
    b->ot[0].addr = PTOI(u32, p);
    D_800EC410_game.prim = &p->xy;     // the draw-mode packet is two words long
}

void Camera_UpdateDarkenFade_80046A98(void) {
    if (D_800E6990_cameraCtl.darkenCount != 0) {
        D_800E6990_cameraCtl.darkenCount--;
        Screen_Darken_800469B0(D_800E6990_cameraCtl.darkenLevel);
        D_800E6990_cameraCtl.darkenLevel += D_800E6990_cameraCtl.darkenStep;
    }
}

void Hud_DrawIcon_80046AEC(s32 icon, s32 x, s32 y, s32 semi) {
    PrimSprite *p;
    HudIconSprite *d;
    OtTag *ot;
    u32 code;
    u32 xy;
    s32 buf;
    u32 tp = _get_mode(0, 1, getTPage(0, 0, 0, 0));
    u32 mk = 0xFFFFFF;

    d = &D_800AF1C0_hudIconSprites[icon];
    semi = (semi != 0);
    code = (semi << 25) | 0x65000000;
    xy = (y << 16) | (x & 0xFFFF);
    p = (PrimSprite *)D_800EC410_game.prim;
    buf = D_800EC410_game.bufIdx;
    p->len = 5;
    p->tpage = (d->tpage & 0x9FF) | tp;
    p->code = code;
    p->xy = xy;
    p->wh = (d->h << 16) | d->w;
    p->uvclut = (d->v << 8) | d->u | (d->clut << 16);
    ot = (OtTag *)&D_800EC410_game.db[buf].otTerm;
    p->addr = (p->addr & 0xFF000000) | (*(u32 *)ot & mk);
    *(u32 *)ot = (*(u32 *)ot & 0xFF000000) | (PTOI(u32, p)& mk);
    p++;
    D_800EC410_game.prim = p;
}

// Draws the HUD's shoulder-button hint icons (the "L2" corner) with
// Hud_DrawIcon_80046AEC(icon, ...). The L2 icon depends on the gadget: 6 when
// Radar_CloseUpAvailable (radar close-up), 7 with the Slingshot held (its help
// text: "Press L2 button for targeting", PAL .bin 0xC9DF4), otherwise 5.
void Hud_DrawButtonHints_80046BE4(void) {
    s32 base;
    s32 mode;
    s32 markX;
    s32 aiming;
    s32 icon;
    u8 blink;

    base = 0;

    if (D_800F4E70_hudPanels.flags & HUD_LIVES) {
        base = (u16)D_800F4E70_hudPanels.hintsOffsetY;
    }

    base += 0xC8;

    mode = 1;

    if ((D_800EC410_game.frame & 4) && D_800EC392_heldGadget == GADGET_RADAR && D_800F51E0_gadgets.u.radar.hasTarget == 1 && D_800F51E0_gadgets.u.radar.target != 0) {
        mode = 2;
    }

    Hud_DrawIcon_80046AEC(mode, 0x18, (s16) base, 0);

    markX = 0x18;
    aiming = 0;

    if (D_800E6990_cameraCtl.slingshotAim == 1 || D_800E6990_cameraCtl.lookMode == CAMERA_LOOK_ON) {
        markX = 0x2D;
        aiming = 1;
    }

    Hud_DrawIcon_80046AEC(4, 0x19, (s16) (base + 0x10), aiming);

    blink = D_800E6990_cameraCtl.denyBlink;
    if (blink != 0) {
        D_800E6990_cameraCtl.denyBlink = blink + 0xFF;

        if (blink & 1) {
            Hud_DrawIcon_80046AEC(3, 0x2D, (s16) (base + 0x12), 0);
        }
    }

    icon = 5;

    if (Radar_CloseUpAvailable_8004690C() != 0) {
        icon = 6;
    } else if (D_800EC392_heldGadget == GADGET_SLINGSHOT) {
        icon = 7;
    }

    Hud_DrawIcon_80046AEC(icon, 0x2D, (s16) (base + 0x12), aiming ^ 1);
    Hud_DrawIcon_80046AEC(0, markX - 2, (s16) (base + 0xE), 1);
}

void Camera_SetGeomScreen_80046DA0(s16 dist) {
    // volatile: keeps the store from folding %lo into the sh (target builds the full address first); needed for the byte match
    ((volatile CameraCtl *)&D_800E6990_cameraCtl)->geomScreen = dist;
    SetGeomScreen(dist & 0xFFFF);
}

void Camera_SetCurrent_80046DCC(s32 idx) {
    D_800E6990_cameraCtl.curIdx = idx;
    D_800E6990_cameraCtl.curType = D_800B4E00_cameras[idx].type;
    D_800E6990_cameraCtl.cur = &D_800B4E00_cameras[idx];
}

void Camera_Select_80046E08(void) {
    SVECTOR dir;
    CameraActor *to;
    CameraActor *from;
    s32 idx;
    s32 kind;
    s32 mode;
    u8 cur;

    idx = D_800E6990_cameraCtl.followCam;
    kind = 1;

    if (D_800E6990_cameraCtl.scriptCam != 0xFF) {
        idx = D_800E6990_cameraCtl.scriptCam;
        kind = 4;

        if (D_800B4E00_cameras[idx].zoneMode == CAMERA_ZONEMODE_AT_LOAD) {
            kind = 5;
        }
    }

    if (D_800E6990_cameraCtl.forceFollow != 0) {
        idx = D_800E6990_cameraCtl.followCam;
        kind = 1;
    }

    if (D_800E6990_cameraCtl.radarView == 1) {
        idx = D_800E6990_cameraCtl.radarCam;
        kind = 3;
    }

    if ((D_800E6990_cameraCtl.lookMode == CAMERA_LOOK_ON || D_800E6990_cameraCtl.slingshotAim == 1) && Camera_IsSpecterLandRide_8004A960() == 0) {
        idx = D_800E6990_cameraCtl.lookCam;
        kind = 2;
    }

    if (D_800E6990_cameraCtl.forced != 0) {
        idx = D_800E6990_cameraCtl.scriptCam;
        kind = 4;
    }

    cur = D_800E6990_cameraCtl.selIdx;
    if (cur == idx) {
        return;
    }

    mode = CAMERA_BLEND_STEP;

    if (cur == D_800E6990_cameraCtl.lookCam || idx == D_800E6990_cameraCtl.lookCam) {
        mode = CAMERA_BLEND_EASE;
    } else if (kind == 3 || D_800E6990_cameraCtl.selKind == 3) {
        mode = CAMERA_BLEND_CUT;
    } else if (kind == 5) {
        from = &D_800B4E00_cameras[cur];
        to = &D_800B4E00_cameras[idx];
        if (to->snap != 0) {
            mode = CAMERA_BLEND_CUT;
        } else {
            dir.vx = D_800EC2A0_player.posX - from->eye.vx;
            dir.vy = 0;
            dir.vz = D_800EC2A0_player.posZ - from->eye.vz;
            VectorNormalSS(&dir, &dir);

            if (to->lookDir.vx * dir.vx + to->lookDir.vz * dir.vz < 0) {
                return;
            }
        }
    } else if (kind == 1 && (u8)(D_800E6990_cameraCtl.selKind - 4) < 2) {
        mode = CAMERA_BLEND_STEP_EASE;
        Camera_ResetFollowToEye_80049534();
    }

    D_800E6990_cameraCtl.blend = 0x80;
    D_800E6990_cameraCtl.blendMode = mode;

    if (kind == 4 && D_800E6990_cameraCtl.forced != 0) {
        D_800E6990_cameraCtl.blend = 0;
    }

    D_800E6990_cameraCtl.fromEye = D_800EC410_game.cameraEye;
    D_800E6990_cameraCtl.fromAt = D_800EC410_game.cameraAt;
    D_800E6990_cameraCtl.selIdx = idx;
    D_800E6990_cameraCtl.selKind = kind;
    Camera_SetCurrent_80046DCC(idx);
}

void Camera_GetEye_800470EC(EyeWords *out) {
    *out = ((GameEyeView *)&D_800EC410_game)->cameraEye;
}

void Camera_InitActor_80047124(CameraActor *cam, s32 kind) {
    cam->eyeOfsY = -0x172;
    cam->atOfsY = -0x6E;
    cam->baseDist = 0x460;
    cam->eye = D_800EC410_game.cameraEye;
    cam->at = D_800EC410_game.cameraAt;
    cam->dist = 0x460;
    cam->roll = 0;
    cam->inputEyeY = 0;
    switch (kind) {
    case 1:
    case 3:
#ifdef APE_NATIVE
        Camera_InitFollow_800493F4((struct FollowInitView *)cam);
#else
        Camera_InitFollow_800493F4();
#endif
        break;
    case 4:
    case 5:
#ifdef APE_NATIVE
        Camera_InitScripted_8004C304(cam);
#else
        Camera_InitScripted_8004C304();
#endif
        break;
    }
}

s32 Camera_Create_80047204(s32 kind, SVECTOR *pos) {
    CameraActor *cams;
    s32 i;
    cams = D_800B4E00_cameras;

    for (i = 0; i < 12; i++) {
        if (cams[i].type == 0) {
            cams[i].type = kind;
            cams[i].eye = *pos;
            cams[i].slot = i;
            cams[i].zoneIdx = 0xFF;
            Camera_InitActor_80047124(&cams[i], kind);
            D_800E6990_cameraCtl.camCount++;
            return i;
        }
    }

    return 0;
}

void Camera_Free_800472B0(s32 idx) {
    CameraActor *cam;

    cam = &D_800B4E00_cameras[idx];

    if (D_800E6990_cameraCtl.forced != 0) {
        D_800E6990_cameraCtl.forced = 0;
    }

    if (cam->zoneIdx != 0xFF) {
        D_800E6990_cameraCtl.zones[cam->zoneIdx].flags &= ~CAMZONE_CAMERA_MASK;
    }

    D_800E6990_cameraCtl.camCount--;

    if ((cam->type - 4) < 2U && D_800E6990_cameraCtl.scriptCam == idx) {
        D_800E6990_cameraCtl.scriptCam = 0xFF;
        D_800E6990_cameraCtl.zoneDelay = 0;
        D_800E6990_cameraCtl.zone = 0xFF;
    }

    if (D_800E6990_cameraCtl.curIdx == idx) {
        D_800E6990_cameraCtl.selIdx = idx;
    }

    cam->type = 0;
}

// scratch +0x78 = -(focusDir . unit(eye->focus)) and +0x74 = their cross product (returned): how far the focus faces toward / across the camera; callers Camera_StartRecenter, Camera_TrackFocus, Camera_FollowBoat_8004B61C
s32 Camera_FocusFacing_80047380(CameraActor *cam) {
    SVECTOR norm;
    SVECTOR delta;
    s32 p0;
    s32 p1;

    memset(&delta, 0, 8);
    delta.vx = SCRATCH->focusX - cam->eye.vx;
    delta.vz = SCRATCH->focusZ - cam->eye.vz;
    norm = delta;
    VectorNormalSS(&norm, &norm);
    p0 = (s16)SCRATCH->focusDirX * norm.vx;
    p1 = (s16)SCRATCH->focusDirZ * norm.vz;
    SCRATCH->focusDirDot = -(p0 + p1) / 4096;
    SCRATCH->focusDirCross = (((s16)SCRATCH->focusDirX * norm.vz) - ((s16)SCRATCH->focusDirZ * norm.vx)) / 4096;
    return SCRATCH->focusDirCross;
}

void Camera_EaseEye_80047484(CameraActor *cam, s32 nx, s32 ny, s32 nz) {
    #ifdef APE_NATIVE
    EaseScratch *sp = (EaseScratch *)(uintptr_t)psx_scratchpad;
    #else
    EaseScratch *sp = (EaseScratch *)0x1F800000;
    #endif

    cam->eye.vx = ((cam->eye.vx * (nx - 1)) + sp->eyeTargetX) / nx;
    cam->eye.vy = ((cam->eye.vy * (ny - 1)) + (s16)sp->eyeTargetY) / ny;
    cam->eye.vz = ((cam->eye.vz * (nz - 1)) + (s16)sp->eyeTargetZ) / nz;
}

void Camera_EaseAt_80047578(CameraActor *cam, s32 nx, s32 ny, s32 nz) {
    #ifdef APE_NATIVE
    EaseScratch *p = (EaseScratch *)(uintptr_t)psx_scratchpad;
    #else
    EaseScratch *p = (EaseScratch *)0x1F800000;
    #endif

    cam->at.vx = ((cam->at.vx * (nx - 1)) + p->atTargetX) / nx;
    cam->at.vy = ((cam->at.vy * (ny - 1)) + p->atTargetY) / ny;
    cam->at.vz = ((cam->at.vz * (nz - 1)) + p->atTargetZ) / nz;
}

void Camera_StartRecenter_80047674(CameraActor *cam) {
    Camera_FocusFacing_80047380(cam);
    cam->recenterTimer = 0x18;
    cam->recenterYaw = cam->yaw;
    cam->recenterTo = cam->behindYaw;
}

void Camera_MoveCurrent_800476B0(s32 dx, s32 dy, s32 dz) {
    CameraActor *cam = D_800E6990_cameraCtl.cur;

    if (D_800E6990_cameraCtl.radarView != 1 && !(D_800EC410_game.freezeFlags & FREEZE_PLAYER)) {
        cam->eye.vx += dx;
        cam->eye.vy += dy;
        cam->eye.vz += dz;
        cam->at.vx += dx;
        cam->at.vy += dy;
        cam->at.vz += dz;
    }
}

void Camera_AddShift_80047740(s32 dx, s32 dy, s32 dz) {
    D_800E6990_cameraCtl.shift.vx = (D_800E6990_cameraCtl.shift.vx + dx);
    D_800E6990_cameraCtl.shift.vy = (D_800E6990_cameraCtl.shift.vy + dy);
    D_800E6990_cameraCtl.shift.vz = (D_800E6990_cameraCtl.shift.vz + dz);
}

void Camera_InitRoom_80047774(void) {
    SVECTOR sv;
    u8 *q;
    SVECTOR *d;
    s32 k;
    s32 off;
    s32 j;
    CameraFileHeader *hdr;
    u8 *base;
    u16 *cnt;
    CameraScriptRef *list;
    CameraScriptRef *l;
    CameraZone *e;
    CameraZone *ent;
    CameraZone *e2;
    u16 f;
    s32 *ek;
    s32 *lk;
    s32 r;
    q = (u8 *)&D_800E6990_cameraCtl;

    for (k = 0; k < sizeof(D_800E6990_cameraCtl); k++) {
        *q++ = 0;
    }

    d = &D_800E6990_cameraCtl.shift;
    d->vx = 0;
    d->vy = 0;
    d->vz = 0;
    D_800E6990_cameraCtl.zoneCount = 0;
    D_800E6990_cameraCtl.scriptCam = 0xFF;
    D_800E6990_cameraCtl.zone = 0xFF;
    D_800E6990_cameraCtl.unk43 = 0;
    D_800E6990_cameraCtl.unk44 = 0;
    D_800E6990_cameraCtl.lookMode = CAMERA_LOOK_OFF;
    D_800E6990_cameraCtl.unk33 = 0;
    D_800E6990_cameraCtl.locked = 0;
    D_800E6990_cameraCtl.forced = 0;
    D_800E6990_cameraCtl.forceFollow = 0;
    D_800E6990_cameraCtl.useEyeY = 0;
    D_800E6990_cameraCtl.useDist = 0;
    D_800E6990_cameraCtl.denyBlink = 0;
    D_800E6990_cameraCtl.radarView = 0;
    D_800E6990_cameraCtl.zoneDelay = 0;
    D_800E6990_cameraCtl.geomScreen = 0x148;
    Camera_SetGeomScreen_80046DA0(0x148);
    D_800E6990_cameraCtl.blend = 0;
    D_800E6990_cameraCtl.blendMode = CAMERA_BLEND_STEP;
    Camera_EndSlingshotAim_8004B530();
    hdr = (CameraFileHeader *)D_800EC410_game.cameraData;
    D_800E6990_cameraCtl.tblBase = PTOI(s32, D_800EC410_game.cameraTable);
    base = (u8 *)hdr;
    D_800E6990_cameraCtl.tblList = D_800EC410_game.cameraTable->unk8;

    if (hdr != (CameraFileHeader *)PSX_RAM_PTR(0x80154000) && hdr->magic == 0x4143 && hdr->magic2 == 0x4D) {
        *(u8 *)hdr = 0x78;
    } else {
        hdr = &D_800AF200_defaultCameraData;
    }

    //  Keep the count load before the entries store and publish the count last.
    // The scopes preserve GCC 2.8.1's register weights and scheduling boundaries.
    D_800E6990_cameraCtl.zoneCount = ({
        u16 count = hdr->zoneCount;
        CameraZone *entries = (CameraZone *)(base + sizeof(CameraFileHeader)); // the zones follow the header
        do {
            do {
                do {
                    do {
                        do {
                            do {
                                do {
                                    D_800E6990_cameraCtl.zones = entries;
                                } while (0);
                            } while (0);
                        } while (0);
                    } while (0);
                } while (0);
            } while (0);
        } while (0);

        count;
    });

    D_800E6990_cameraCtl.dataBase = (u16 *)(base + hdr->dataOfs);
    D_800E6990_cameraCtl.dataList = (CameraScriptRef *)(D_800E6990_cameraCtl.dataBase + 4);
    D_800E6990_cameraCtl.eventCamCount = hdr->eventCamCount;
    D_800E6990_cameraCtl.eventCams = (u8 *)D_800EC410_game.cameraData + hdr->eventCamsOfs;
    D_800E6990_cameraCtl.seqCamCount = hdr->seqCamCount;
    D_800E6990_cameraCtl.seqCams = (u8 *)D_800EC410_game.cameraData + hdr->seqCamsOfs;
    ent = D_800E6990_cameraCtl.zones;
    cnt = D_800E6990_cameraCtl.dataBase;
    list = D_800E6990_cameraCtl.dataList;

    for (k = 0; k < D_800E6990_cameraCtl.zoneCount; k++) {
        j = 0;
        ek = ent[k].name;

        if (*cnt != 0) {
            e = &ent[k];
            l = list;
            // the do/while(0) wrappers in this search keep GCC's register weights and scheduling, and the
            // search loop is a goto loop (a do/while gets loop-optimized); needed for the byte match
        loop:
            do { lk = l->name; } while (0);
            if (ek[0] != lk[0] || ek[1] != lk[1] || ek[2] != lk[2] || ek[3] != lk[3] ||
                ek[4] != lk[4] || ek[5] != lk[5] || ek[6] != lk[6] || ek[7] != lk[7]) {
                do { do { if (j == *cnt - 1) { printf(D_800A4DA0_strCameraNameError, ek); } } while (0); } while (0);
            } else {
                do { do { e->script = j; e->flags = l->flags; } while (0); } while (0);
                continue;
            }

            l++;
            j++;
            if (j < *cnt) {
                goto loop;
            }
        }
    }

    D_800E6990_cameraCtl.camCount = 0;
    D_800B4E00_cameras = (CameraActor *)Mem_BumpAlloc_8008C298(0x840);

    for (k = 0; k < 12; k++) {
        D_800B4E00_cameras[k].type = 0;
    }

    sv = D_800EC410_game.cameraEye;
    e2 = D_800E6990_cameraCtl.zones;
    D_800E6990_cameraCtl.followCam = Camera_Create_80047204(1, &sv);
    D_800E6990_cameraCtl.lookCam = Camera_Create_80047204(2, &sv);
    D_800E6990_cameraCtl.radarCam = Camera_Create_80047204(3, &sv);

    for (k = 0; k < D_800E6990_cameraCtl.zoneCount; k++) {
        f = e2[k].flags;
        e2[k].flags = f & ~CAMZONE_CAMERA_MASK;

        if ((f & CAMZONE_MODE_MASK) == CAMZONE_MODE_AT_LOAD) {
            r = Camera_Create_80047204(5, (SVECTOR *)&e2[k].x);
            off = r & 0xF;
            e2[k].flags = (e2[k].flags & ~CAMZONE_CAMERA_MASK) | off;
            Camera_SetScript_8004BAF8(r, e2[k].script, (e2[k].flags >> 13) & 3, 1);
        }
    }

    D_800E6990_cameraCtl.selIdx = D_800E6990_cameraCtl.followCam;
    Camera_SetCurrent_80046DCC(D_800E6990_cameraCtl.followCam);
    Camera_LookAt_80046690(&D_800F4670_cameraEye[0], &D_800F4670_cameraEye[1], &D_800E7980_viewMatrix, &D_800EC3F0_cameraRot, 0);
    D_800B4E04_radarTarget = 0;
    Camera_StopShake_80048A0C();
    EventCam_Clear_8004D110();
}

// Camera update, called by Game_InGame on every non-exit frame (transitionReq != 6). D_800B4E00_cameras holds 12 camera
// actors: types 4 and 5 run camera scripts (CameraScript_Run, event cameras),
// type 1 goes to Camera_UpdateFollow_800482E0, type 2 to Camera_UpdateLook_80048474 (handles the shoulder
// buttons; Slingshot / radar aware), type 3 to Camera_UpdateRadar_8004877C. It then produces the
// final D_800F4670_cameraEye / D_800F4678_cameraAt.
void Camera_Update_80047BF0(void) {
    CameraActor *p;
    s32 i;
    s16 dx, dy, dz;
    SVECTOR *p0;
    s16 t;
    SVECTOR *p1;
    Camera_FocusSpike_80047DC4();

    if (D_800E6990_cameraCtl.locked == 0) {
        Camera_UpdateZone_8004BF40();
    }

    Camera_Select_80046E08();
    i = 11;
    p = D_800B4E00_cameras;
    D_800E6990_cameraCtl.followDone = 0;

    for (; i >= 0; i--, p++) {
        if ((u32)(p->type - 4) < 2) {
            CameraScript_Run_8004C338(p);
            Camera_MoveScripted_8004CA90(p);
        }
    }

    i = 11;
    p = D_800B4E00_cameras;
    for (; i >= 0; i--, p++) {
        if (p->type != 0) {
            switch (p->type) {
            default:
            case 1:
                Camera_UpdateFollow_800482E0(p);
                break;
            case 2:
                Camera_UpdateLook_80048474(p);
                break;
            case 3:
                Camera_UpdateRadar_8004877C(p);
                break;
            case 4:
            case 5:
                break;
            }
        }
    }

    Camera_Blend_80048010();
    Camera_UpdateShake_80048BDC();
    EventCam_UpdateSequence_8004D7C0();
    EventCam_Update_8004D42C();
    Camera_DrawZoomBlur_8004CED4();
    p0 = &D_800F4670_cameraEye[0];
    p1 = &D_800F4670_cameraEye[1];
    t = p0->vx;
    dx = D_800E69A0_camShift.vx;
    dy = D_800E69A0_camShift.vy;
    dz = D_800E69A0_camShift.vz;
    D_800E69A0_camShift.vx = 0;
    D_800E69A0_camShift.vy = 0;
    D_800E69A0_camShift.vz = 0;
    p0->vx = t + dx;
    p0->vy += dy;
    p0->vz += dz;
    p1->vx += dx;
    p1->vy += dy;
    p1->vz += dz;
    // the current camera through the CameraCtl that holds camShift (D_800E6990_cameraCtl.cur): the load reuses
    // camShift's address register; needed for the byte match
#ifdef APE_NATIVE
    Camera_LookAt_80046690(p0, p1, &D_800E7980_viewMatrix, &D_800EC3F0_cameraRot, D_800E6990_cameraCtl.cur->roll);
#else
    Camera_LookAt_80046690(p0, p1, &D_800E7980_viewMatrix, &D_800EC3F0_cameraRot, ((CameraCtl *)((u8 *)&D_800E69A0_camShift - offsetof(CameraCtl, shift)))->cur->roll);
#endif
    Camera_UpdateDarkenFade_80046A98();
}

void Camera_FocusSpike_80047DC4(void) {
    FocusScratch *sp;

    #ifdef APE_NATIVE
    Model_GetRootTrans_800154FC((SkinnedModel *)&D_800EC2A0_player, (Bytes8 *)((uintptr_t)psx_scratchpad + 0x10));
    #else
    Model_GetRootTrans_800154FC((SkinnedModel *)&D_800EC2A0_player, (Bytes8 *)0x1F800010);
    #endif
    #ifdef APE_NATIVE
    *(SVECTOR *)((uintptr_t)psx_scratchpad + 0x40) = D_800EC2A0_player.dir;
    #else
    *(SVECTOR *)0x1F800040 = D_800EC2A0_player.dir;
    #endif
    #ifdef APE_NATIVE
    sp = (FocusScratch *)(uintptr_t)psx_scratchpad;
    #else
    sp = (FocusScratch *)0x1F800000;
    #endif
    sp->target.vx = D_800EC2A0_player.posX;
    sp->target.vy = D_800EC2A0_player.posY;
    sp->target.vz = D_800EC2A0_player.posZ;
    sp->moveX = D_800EC2A0_player.moveX;
    sp->moveY = D_800EC2A0_player.moveY;
    sp->moveZ = D_800EC2A0_player.moveZ;
    sp->groundY = D_800EC2A0_player.groundY;
    #ifdef APE_NATIVE
    D_800E6990_cameraCtl.focus = *(SVECTOR *)((uintptr_t)psx_scratchpad + 0x10);
    #else
    D_800E6990_cameraCtl.focus = *(SVECTOR *)0x1F800010;
    #endif
    #ifdef APE_NATIVE
    D_800E6990_cameraCtl.focusDir = *(SVECTOR *)((uintptr_t)psx_scratchpad + 0x40);
    #else
    D_800E6990_cameraCtl.focusDir = *(SVECTOR *)0x1F800040;
    #endif
}

void Camera_SetRadarTarget_80047EAC(void) {
    if ((Radar_CloseUpAvailable_8004690C() == 0) || (D_800F51E0_gadgets.u.radar.hasTarget == 0)) {
        D_800B4E04_radarTarget = 0;
        return;
    }

    D_800B4E04_radarTarget = D_800F51E0_gadgets.u.radar.target;
}

void Camera_FocusRadarTarget_80047F00(void) {
    #ifdef APE_NATIVE
    FocusScratch *sp = (FocusScratch *)(uintptr_t)psx_scratchpad;
    #else
    FocusScratch *sp = (FocusScratch *)0x1F800000;
    #endif
    Monkey *o = (Monkey *)D_800B4E04_radarTarget;

    if (o != 0) {
        D_800E6990_cameraCtl.radarHeightNeg = 0;
        sp->focusDir.vx = -o->dir.vx;
        sp->focusDir.vy = o->dir.vy;
        sp->focusDir.vz = -o->dir.vz;
        sp->target.vx = o->posX;
        sp->target.vy = o->posY;

        if (o->height < 0) {
            sp->target.vy += 0x180;
            D_800E6990_cameraCtl.radarHeightNeg = 1;
        }

        sp->target.vz = o->posZ;
        sp->focus.vx = sp->target.vx;
        sp->focus.vy = sp->target.vy - 0x80;
        sp->focus.vz = sp->target.vz;
        sp->moveX = o->moveX;
        sp->moveY = o->moveY;
        sp->moveZ = o->moveZ;
    }

    D_800E6990_cameraCtl.focus = sp->focus;
    D_800E6990_cameraCtl.focusDir = sp->focusDir;
}

void Camera_Blend_80048010(void) {
    CameraActor *th;
    SVECTOR a;
    SVECTOR b;
    s32 t;
    s32 inv;

    th = D_800E6990_cameraCtl.cur;

    if (D_800E6990_cameraCtl.blend == 0) {
        D_800EC410_game.cameraEye = th->eye;
        D_800EC410_game.cameraAt = th->at;
#ifdef APE_NATIVE
        D_800F4670_cameraEye[0] = D_800EC410_game.cameraEye;
        D_800F4670_cameraEye[1] = D_800EC410_game.cameraAt;
#endif
        return;
    }

    switch (D_800E6990_cameraCtl.blendMode) {
    case CAMERA_BLEND_STEP:
    default:
        if (D_800E6990_cameraCtl.blend < 0x20) {
            D_800E6990_cameraCtl.blend -= 1;
        } else {
            D_800E6990_cameraCtl.blend -= 3;
        }
        break;
    case CAMERA_BLEND_STEP_EASE:
        if (D_800E6990_cameraCtl.blend < 0x30) {
            D_800E6990_cameraCtl.blend = D_800E6990_cameraCtl.blend * 7 / 8;
        } else {
            D_800E6990_cameraCtl.blend -= 8;
        }
        break;
    case CAMERA_BLEND_EASE:
        D_800E6990_cameraCtl.blend = D_800E6990_cameraCtl.blend * 3 / 4;
        break;
    case CAMERA_BLEND_CUT:
        D_800E6990_cameraCtl.blend = 0;
        break;
    }

    a = th->eye;
    b = th->at;
    t = D_800E6990_cameraCtl.blend;
    inv = 0x80 - t;
    D_800EC410_game.cameraEye.vx = (D_800E6990_cameraCtl.fromEye.vx * t + a.vx * inv) / 128;
    D_800EC410_game.cameraEye.vy = (D_800E6990_cameraCtl.fromEye.vy * t + a.vy * inv) / 128;
    D_800EC410_game.cameraEye.vz = (D_800E6990_cameraCtl.fromEye.vz * t + a.vz * inv) / 128;
    D_800EC410_game.cameraAt.vx = (D_800E6990_cameraCtl.fromAt.vx * t + b.vx * inv) / 128;
    D_800EC410_game.cameraAt.vy = (D_800E6990_cameraCtl.fromAt.vy * t + b.vy * inv) / 128;
    D_800EC410_game.cameraAt.vz = (D_800E6990_cameraCtl.fromAt.vz * t + b.vz * inv) / 128;
#ifdef APE_NATIVE
    D_800F4670_cameraEye[0] = D_800EC410_game.cameraEye;
    D_800F4670_cameraEye[1] = D_800EC410_game.cameraAt;
#endif
}

void Camera_UpdateFollow_800482E0(CameraActor *cam) {
    if (D_800EC410_game.playerMode == PLAYER_MODE_BOAT) {
#ifdef APE_NATIVE
        Camera_FollowBoat_8004B61C(cam);
#else
        Camera_FollowBoat_8004B61C();
#endif
        return;
    }

    if (D_800EC410_game.playerMode == PLAYER_MODE_TANK) {
        Camera_CallVehicleHook_8004B5B0(1, PTOI(int, cam));
        return;
    }

    if (RCCar_UseAimCamera_8004A998() != 0) {
        Camera_FollowAimRCCar_8004AA78(cam);
        return;
    }

    if (Camera_IsSpecterLandRide_8004A960() != 0) {
        func_8013D000(cam);
        return;
    }

    if ((Boss_CameraFollow_8005AC48(PTOI(s32, cam)) == 0) && (D_800E69C8_camRadarView != 1)) {
        Camera_FollowStep_80049614(cam, 0);
    }
}

void Camera_EnterLook_800483B8(void) {
    if ((D_800E6990_cameraCtl.lookMode != CAMERA_LOOK_ON) && (Game_PlayerInControl_8005DCA8() != 0) && (D_800E6990_cameraCtl.locked == 0) && (D_800E6990_cameraCtl.forced == 0)) {
        if (Boss_RoomId_8005AB20() != BOSS_NONE) {
            Camera_DenyViewChange_800489AC();
            return;
        }

        D_800E6990_cameraCtl.lookMode = CAMERA_LOOK_ON;
        Sound_PlaySE_800878D0(4);
    }
}

void Camera_ExitLook_80048450(void) {
    if (D_800E6990_cameraCtl.lookMode == CAMERA_LOOK_ON) {
        D_800E6990_cameraCtl.lookMode = CAMERA_LOOK_OFF;
    }
}

void Camera_UpdateLook_80048474(CameraActor *cam) {
    CameraActor *follow;
    s32 mode;
    s32 pstate;

    if (D_800E69C2_camLookMode == CAMERA_LOOK_ON) {
        if (D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_L2 | PAD_L1)) {
            Camera_ExitLook_80048450();
            cam->dist = cam->baseDist;
            Camera_EndRadarView_80048768();
            Sound_PlaySE_800878D0(5);
        }
    } else if (EventCam_IsPlaying_8004D124() == 0) {
        if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_L2) {
            if (D_800EC410_game.room == ROOM_DIMA1 || D_800EC410_game.room == ROOM_DIMB1) {
                Camera_DenyViewChange_800489AC();
            } else {
                mode = D_800EC410_game.playerMode;
                if (mode != PLAYER_MODE_TANK) {
                    if (mode != PLAYER_MODE_NORMAL && mode < 4) {
                        Camera_DenyViewChange_800489AC();
                    } else if (D_800EC2A0_player.heldGadget != GADGET_RADAR) {
                        if (D_800EC2A0_player.heldGadget == GADGET_SLINGSHOT) {
                            if (D_800E69D6_camSlingshotAim == 1) {
                                Camera_EndSlingshotAim_8004B530();
                            } else {
                                pstate = D_800EC2A0_player.state;
                                switch (pstate) {
                                case 0:
                                case 3:
                                case 5:
                                case 8:
                                case 9:
                                case 10:
                                case 16:
                                case 17:
                                case 19:
                                case 128:
                                case 129:
                                case 130:
                                case 131:
                                case 132:
                                case 133:
                                case 134:
                                case 135:
                                    Camera_StartSlingshotAim_8004B4D8();
                                    break;
                                }
                            }
                        } else {
                            pstate = D_800EC2A0_player.state;
                            if (pstate < 0 || (pstate >= 2 && pstate != 0x46)) {
                                Camera_DenyViewChange_800489AC();
                            } else {
                                Camera_EnterLook_800483B8();
                            }
                        }
                    }
                }
            }
        }

        if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_L1) {
            if (D_800E6990_cameraCtl.slingshotAim == 1) {
                Camera_EndSlingshotAim_8004B530();
            } else if (D_800E6990_cameraCtl.lookMode != CAMERA_LOOK_ON && D_800E6990_cameraCtl.locked == 0 &&
                       D_800E6990_cameraCtl.forced == 0 && D_800EC410_game.playerMode != PLAYER_MODE_TANK &&
                       Game_PlayerInControl_8005DCA8() != 0) {
                follow = &D_800B4E00_cameras[D_800E6990_cameraCtl.followCam];
                if (follow->recenterTimer < 0xF) {
                    Camera_StartRecenter_80047674(follow);
                    follow->rcAim = 0;
                    Sound_PlaySE_800878D0(4);
                }
            }
        }
    }

    Camera_FirstPerson_8004ACA4(cam);
}

void Camera_EndRadarView_80048768(void) {
    D_800B4E04_radarTarget = 0;
    D_800E69C8_camRadarView = 0;
}

void Camera_UpdateRadar_8004877C(CameraActor *cam) {
    #ifdef APE_NATIVE
    FocusScratch *sp = (FocusScratch *)(uintptr_t)psx_scratchpad;
    #else
    FocusScratch *sp = (FocusScratch *)0x1F800000;
    #endif

    if (D_800E69C8_camRadarView == 1) {
        if ((Radar_CloseUpAvailable_8004690C() == 0) || (Radar_CanTrackMonkey_8009A25C(D_800B4E04_radarTarget) == 0)) {
            Camera_EndRadarView_80048768();
            return;
        }
    }

    if (((D_800E53E0_pad.changed & D_800E53E0_pad.held) & PAD_L2) && (Radar_CloseUpAvailable_8004690C() != 0)) {
        Camera_ExitLook_80048450();

        switch (D_800E6990_cameraCtl.radarView) {
        case 0:
            Camera_SetRadarTarget_80047EAC();

            if (D_800B4E04_radarTarget != 0) {
                D_800E6990_cameraCtl.radarView = 1;
                Camera_EndSlingshotAim_8004B530();
                D_800E6990_cameraCtl.lookMode = CAMERA_LOOK_OFF;
                Camera_StartDarkenFade_80046998(3, 0xC8, -0x3C);
                Sound_PlaySE_800878D0(4);
                Camera_FocusRadarTarget_80047F00();
                Camera_PlaceBehindSpike_80048D30(cam, &sp->focus, 0x333);
                cam->yaw = Math_AngleXZ_80046360(-sp->focusDir.vx, -sp->focusDir.vz);
                cam->snap = 1;
                cam->dist = 0x460;
                cam->baseDist = 0x460;
                cam->recenterTimer = 0;
            }
            break;
        case 1:
            Camera_EndRadarView_80048768();
            Camera_StartDarkenFade_80046998(3, 0xC8, -0x3C);
            Sound_PlaySE_800878D0(5);
            break;
        case 2:
            Camera_EmptyStub_80046990();
            break;
        }
    }

    if (D_800E69C8_camRadarView == 1) {
        Camera_FocusRadarTarget_80047F00();
        sp->groundY = Ground_GetHeight_80043420(sp->focus.vx, sp->focus.vy, sp->focus.vz);
        Camera_FollowStep_80049614(cam, 1);
        Radar_DrawMonkeyInfo_80060468(D_800B4E04_radarTarget);
    }
}

void Camera_DenyViewChange_800489AC(void) {
    if ((D_800E6990_cameraCtl.denyBlink == 0) && (D_800E6990_cameraCtl.forced == 0) && (Game_PlayerInControl_8005DCA8() != 0)) {
        D_800E6990_cameraCtl.denyBlink = 0xC;
        Sound_PlaySE_800878D0(0x30);
    }
}

// Cancels any camera shake.
void Camera_StopShake_80048A0C(void) {
    D_800E6A10_camShake.timer = 0;
    D_800E6A10_camShake.level = 0;
}

// Starts a camera shake of strength `level` (0..2; a weaker one does not override
// a stronger one still running): random offsets in D_800E6A10_camShake for 10 /
// 11 / 12 frames. 54 calling functions (94 call sites), main and the overlays.
void Camera_Shake_80048A20(s32 level) {
    u32 rnd;

    if ((D_800E6A10_camShake.timer == 0) || (level >= D_800E6A10_camShake.level)) {
        D_800E6A10_camShake.level = level;
        switch (level) {
        case CAMERA_SHAKE_SMALL:
        default:
            D_800E6A10_camShake.timer = 0xA;
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = rnd;
            D_800E6A10_camShake.ofsX = ((rnd >> 8) & 3) - 2;
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = rnd;
            D_800E6A10_camShake.ofsY = ((rnd >> 8) & 8) - 4;
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = rnd;
            D_800E6A10_camShake.ofsZ = ((rnd >> 8) & 3) - 2;
            break;
        case CAMERA_SHAKE_MEDIUM:
            D_800E6A10_camShake.timer = 0xB;
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = rnd;
            D_800E6A10_camShake.ofsX = ((rnd >> 8) & 7) - 4;
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = rnd;
            D_800E6A10_camShake.ofsY = ((rnd >> 8) & 0x10) - 8;
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = rnd;
            D_800E6A10_camShake.ofsZ = ((rnd >> 8) & 7) - 4;
            break;
        case CAMERA_SHAKE_LARGE:
            D_800E6A10_camShake.timer = 0xC;
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = rnd;
            D_800E6A10_camShake.ofsX = ((rnd >> 8) & 0xF) - 8;
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = rnd;
            D_800E6A10_camShake.ofsY = ((rnd >> 8) & 0x20) - 0x10;
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = rnd;
            D_800E6A10_camShake.ofsZ = ((rnd >> 8) & 0xF) - 8;
            break;
        }
    }
}

// Per frame (Camera_Update): counts the shake down and flips its offsets so the
// camera oscillates.
void Camera_UpdateShake_80048BDC(void) {
    if (D_800E6A10_camShake.timer != 0) {
        D_800E6A10_camShake.timer--;
        D_800E6A10_camShake.ofsX = -D_800E6A10_camShake.ofsX;
        D_800E6A10_camShake.ofsY = -D_800E6A10_camShake.ofsY;
        D_800E6A10_camShake.ofsZ = -D_800E6A10_camShake.ofsZ;

        if (D_800E6A10_camShake.timer < 4) {
            D_800E6A10_camShake.ofsX = D_800E6A10_camShake.ofsX / 2;
            D_800E6A10_camShake.ofsY = D_800E6A10_camShake.ofsY / 2;
            D_800E6A10_camShake.ofsZ = D_800E6A10_camShake.ofsZ / 2;
        }

        D_800EC410_game.cameraEye.vx += D_800E6A10_camShake.ofsX;
        D_800EC410_game.cameraEye.vy += D_800E6A10_camShake.ofsY;
        D_800EC410_game.cameraEye.vz += D_800E6A10_camShake.ofsZ;
        D_800EC410_game.cameraAt.vx += D_800E6A10_camShake.ofsX * 3 / 2;
        D_800EC410_game.cameraAt.vy += D_800E6A10_camShake.ofsY * 3 / 2;
        D_800EC410_game.cameraAt.vz += D_800E6A10_camShake.ofsZ * 3 / 2;
    }
}

void Camera_PlaceBehindSpike_80048D30(CameraActor *cam, SVECTOR *focus, s32 dist) {
    cam->at.vx = focus->vx;
    cam->at.vy = focus->vy + cam->atOfsY;
    cam->at.vz = focus->vz;
    cam->eye.vx = focus->vx - ((D_800EC2A0_player.dir.vx * dist) >> 12);
    cam->eye.vy = focus->vy + cam->eyeOfsY;
    cam->eye.vz = focus->vz - ((D_800EC2A0_player.dir.vz * dist) >> 12);
    cam->yaw = Math_AngleXZ_80046360(-D_800EC2A0_player.dir.vx, -D_800EC2A0_player.dir.vz);
}
