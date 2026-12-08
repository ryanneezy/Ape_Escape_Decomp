// player_effect.c: effects around the player and gadgets: glows, the light column, hits, explosions,
// ground impacts, splashes and the water surface, the boat's splashes, hurt flashes, the two-step jump,
// capture, warping in and out, the gadget switch glow, pushing, the propeller's particles and the RC car
// signal, 0x8006AC50-0x8006D518, Effect_DrawGlow .. RCCar_DrawSignal in address order. One of the
// developers' original files, recovered from the link layout (nop padding on both sides: 1 word after
// Effect_SpawnAtPlayer, 2 before Effect_AddPuff at 0x8006D520; its data D_800B1970_glowCluts .. starts on
// a 16-byte boundary but interleaves with the neighbours' data, and nothing decides whether the change of
// subject at Propeller_FlightParticles (0x8006CF50) is a second file). It builds in two parts, because no
// single compiler setting of this build reproduces the whole file: Effect_DrawGlow, Capture_UpdateEffects
// and the warp effects need -mhard-float (the loop-invariant hoisting pin) and RCCar_DrawSignal, the last
// function, the default register count (2.8.1 -O2 -G0). Both parts use GNU as.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_ApplyMatrixSV
#define DECLARES_D_800B1D08_ringTemplate1
#define DECLARES_D_800B4E40_playerFootPoint
#define DECLARES_D_800B4E48_playerBodyPoint
#include "ctx.h"
#include "game.h"
#include "player.h"
#include "effect.h"
#include "pad.h"
#include "vehicle.h"
#include "camera.h"
#include "rccar.h"
#include "sound.h"
#include "debris.h"
#include "collision.h"
#include "gadget.h"
#include "libgte.h"
#include "libc.h"
#include "roommodel.h"

// Declared as returning void and taking m as void *, v0 as void * and v1 as void * (Sony's declaration in libgte.h:
// SVECTOR *ApplyMatrixSV(MATRIX *m, SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void ApplyMatrixSV(void *, void *, void *);

// Declared as `RingEffect D_800B1D08_ringTemplate1` (effect.h declares `u8 D_800B1D08_ringTemplate1[]`): the shipped
// code in this file needs it. It is D_800B1CB4_ringTemplates[1].
extern RingEffect D_800B1D08_ringTemplate1;

// Declared as `u8 D_800B4E40_playerFootPoint[]` (player.h declares `SVECTOR D_800B4E40_playerFootPoint`): the shipped
// code in this file needs it.
extern u8 D_800B4E40_playerFootPoint[];

// Declared as `SVECTOR D_800B4E48_playerBodyPoint` (player.h declares `u8 D_800B4E48_playerBodyPoint[]`): the shipped
// code in this file needs it.
SVECTOR D_800B4E48_playerBodyPoint = { 0 };

// Effect_DrawGlow_8006AC50's scratchpad work area.
typedef struct {
    SVECTOR v;
    s32 c;
    s32 s;
    s32 otz;
    s32 sxy;
} GlowScratch;

// The light column D_800BAE28_lightColumn: its base and the follow-up timer.
typedef struct {
    SVECTOR vec;
    s32 timer;                          // 0x08 frames left, 0x10F from Effect_StartLightColumn_8006B37C
} LightColumn;

// D_800BAE28_lightColumn as Effect_StartLightColumn_8006B37C writes it: the base copied as bytes.
typedef struct {
    Bytes8 pos;                         // 0x00 column base
    s32 timer;                          // 0x08 frames of follow-up effects left (0x10F)
} LightColumnBytes;

// The area box Room_AreaAt_80079858 leaves at 0x1F8003D4.
typedef struct {
    u8 pad0[0xA];
    u16 y;                              // 0x0A area box y, its base (y grows down: the top is y - sizeY)
    u8 padC[4];
    u16 sizeY;                          // 0x10 area box height (the top is y - sizeY)
} AreaBoxScratch;

// The position Capture_StartEffects_8006C704 is given: three words, of which the low halves are read.
typedef struct CapturePosArg {
    s16 x;                              // 0x00 position x (low half of an s32)
    s16 unk2;
    s16 y;                              // 0x04 position y (low half of an s32)
    s16 unk6;
    s16 z;                              // 0x08 position z (low half of an s32)
} CapturePosArg;

// The capture effect state D_800BAE40_captureEffect.
typedef struct {
    u8 timer;                           // 0x00 frames left of the capture effect (0x1E at start, 0 = idle)
    u8 pad1[3];
    SVECTOR pos;
} CaptureEffect;

// The RC car signal state D_800BAE50_rcSignalEmitter.
typedef struct {
    u16 vx;                             // 0x00 emitter position x
    u16 vy;                             // 0x02 emitter position y
    u16 vz;                             // 0x04 emitter position z
    u8 pad6[2];
    u8 unk8;
    u8 phase;                           // strip start step: the strips start k/16 of the way from the emitter to the car, k = phase, advanced (k + 1) % 12 each draw; RCCar_ResetSignal sets 0x10
} RcSignalEmitter;

// D_800B4E48_playerBodyPoint read as unsigned halfwords (Player_GadgetSwitchGlow_8006CE40).
// A MATRIX whose translation words are read as their low halves (RCCar_SetSignalOrigin_8006D01C).
typedef struct TransMatrixHalves {
    u8 unk0[0x14];
    u16 transX;                         // MATRIX translation (low half of t[])
    u16 unk16;
    u16 transY;                         // MATRIX translation (low half of t[])
    u16 unk1A;
    u16 transZ;                         // MATRIX translation (low half of t[])
} TransMatrixHalves;

void Player_UpdateWaterEffects_8006BA8C(void);
void Player_UpdateHurtEffect_8006C394(void);
extern void func_8013F0C0(void);

// ---- Glows, light column and impacts -------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u16 D_800B1970_glowCluts[] = { 0x7C2D, 0x7C6D };
LightColumn D_800BAE28_lightColumn;
RingEffect D_800B1974_lightColumnRings[] = {
    {
        { 0 }, -20, 0, 0, 32, 180, 160, -682, 0x7EAC, 120, 120, 63, 63, 2105376, { 0 }, 131586, -68, 24, 6, 16, 0,
        0, 0, 0, 0,
    },
    {
        { 0 }, 0, 0, 0, 32, 160, 130, 500, 0x7E6C, 0, 0, 63, 63, 3153952, { 0 }, 197122, -100, 20, 6, 16, 0, 0, 0,
        0, 0,
    },
};
WaterEffect D_800BAE38_playerEffect;
// set 0 by Player_ResetEffects_8006B83C; nothing reads it
extern s32 D_800BAE30;
extern u16 D_800BAE3C_waterEffectSurfaceY;
extern u8 D_800BAE3B_playerInWater;
#ifndef APE_NATIVE
extern u32 D_800EC398_playerColourTarget;
#endif
extern u16 D_800BAE3E_hurtEffectTimer;
u8 D_800B1F54_twoStepJumpRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 248, 255, 0, 0, 0, 0, 32, 0, 32, 0, 0, 0, 91, 0, 172, 124, 192, 0, 47, 47, 40, 40, 40,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 4, 0,
    248, 255, 16, 0, 12, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 20, 0,
    0, 0, 0, 0, 172, 126, 40, 168, 31, 14, 64, 64, 64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 5, 5, 0, 4, 0, 50, 0, 42, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
extern Vec3s D_800BAE44_captureEffectPos;
CaptureEffect D_800BAE40_captureEffect;
RingEffect D_800B1B6C_tiltedRingsTemplate = {
    { 0 }, 0, 0, 0, 32, 700, 10, -91, 0x7DAC, 64, 0, 63, 63, 7882310, { 0 }, 656902, 0, -60, 0, 10, 0, 0, 0, 0, 0,
};
RingEffect D_800B1BC0_captureStartRing = {
    { 0 }, 0, 0, 0, 32, 900, 300, -91, 0x7E6C, 64, 0, 63, 63, 8413280, { 0 }, 525830, 0, -80, -32, 16, 0, 0, 0, 0,
    0,
};
RingEffect D_800B1B18_lateRingsTemplate = {
    { 0 }, 0, 0, 0, 32, 200, 0, -91, 0x7DAC, 64, 0, 63, 63, 5258300, { 0 }, 525830, 0, 48, 53, 10, 0, 0, 0, 0, 0,
};
// The capture-end column's two ring templates; [1] is also the warp-out column (D_800B1A70_warpOutColumn).
// Ends here: the 0x54 bytes after it hold one more RingEffect-shaped template that no code in any image reaches.
RingEffect D_800B1A1C_captureEndColumn[2] = {
    {
        { 0 }, -200, 0, 0, 32, 128, 128, -2730, 0x7EEC, 40, 120, 31, 23, 4737096, { 0 }, 263172, -120, -16, -16,
        16, 0, 0, 0, 0, 0,
    },
    {
        { 0 }, 0, 0, 0, 32, 128, 128, -2730, 0x7DAC, 40, 120, 31, 22, 5263440, { 0 }, 328965, -270, -18, -18, 16,
        0, 0, 0, 0, 0,
    },
};
SVECTOR D_800BAE20_warpInBoltPos;
extern RingEffect D_800B1A70_warpOutColumn;
RcSignalEmitter D_800BAE50_rcSignalEmitter;
#ifndef APE_NATIVE
extern SVECTOR *D_800EC19C_rcRemoteVerts;
#endif
u8 D_800B1C80_signalStripTex[] = { 172, 126, 60, 0, 72, 152, 47, 15, 0, 0, 0, 0, 0, 0, 0, 0 };

// Data other files use too (declared in their headers), defined in the file that owns it.
u8 D_800B1E04_waterRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 30, 0, 0, 0, 85, 5, 172, 125, 0, 136, 39, 27, 60, 60, 60, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 0, 0,
    0, 28, 0, 26, 0, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 240, 255, 0, 0, 0, 0, 8, 0, 60, 0, 55,
    0, 29, 251, 44, 124, 64, 0, 63, 51, 128, 90, 50, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 6, 3, 0, 206, 255, 18, 0, 14, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 216, 255, 0, 0, 0, 0, 16, 0, 40, 0, 20, 0, 29, 255, 172, 125, 16, 0, 31, 59, 80, 89, 96, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 5, 5, 0, 211,
    255, 18, 0, 10, 0, 17, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
// Named by offset: Effect_Explosion_8006B450's second ring template is written &D_800B1FFC_explosionDisc[-0x24C], which is
// D_800B1CB4_ringTemplates[3] (0x800B1DB0); the code reaches it through this name, as its comment says.
u8 D_800B1FFC_explosionDisc[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 20, 0, 0, 0, 0, 0, 172, 126, 0, 0, 63, 63, 66, 96, 80, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 6, 5, 0, 0, 0,
    80, 0, 22, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 240, 255, 0, 0, 0, 0, 16, 0, 60, 0, 20, 0,
    0, 248, 44, 124, 64, 0, 63, 63, 128, 128, 80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 5, 0, 230, 255, 39, 0, 20, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
s16 D_800B4E50_waterSurfaceY = 0;

// Draws screen-aligned textured quads 0xD6 above pos (y grows down): 1 layer, or 4 when flag is set and the camera eye is within 0x335 of pos vertically; each layer is a pair of quads offset to either side along a direction that turns with the frame counter, randomly sized and tinted by mode (0 blue, 1 yellow-orange, 2 red). Callers: Title_DrawScene, Monkey_UpdateLamp_80039C58 and zako types 0x10/0x1B/0x30/0x42 in stage overlays.
void Effect_DrawGlow_8006AC50(SVECTOR *pos, s32 mode, s32 flag) {
    #ifdef APE_NATIVE
    GlowScratch *scr = (GlowScratch *)(uintptr_t)psx_scratchpad;
    #else
    GlowScratch *scr = (GlowScratch *)0x1F800000;
    #endif
    PolyFT4Words *p;
    OtTag *ot;
    Game *gc;
    s32 n, i, j;
    s32 a;
    u16 sx;
    s16 sy;
    s32 sz, w, h;
    s32 dx, dy;
    u32 r, g, b;
    u32 r4, ra, rb; s16 r5;
    u32 xy0, xy1, xy2, xy3;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    gc = &D_800EC410_game;
    a = (gc->frame & 0xF) << 8;
    scr->c = rcos(a) * 48 >> 12;
    scr->s = rsin(a) * 48 >> 12;

    if (!flag || ((pos->vy - gc->cameraEye.vy) >= 0 ? (pos->vy - gc->cameraEye.vy) : (gc->cameraEye.vy - pos->vy)) >= 0x335) {
        n = 1;
    } else {
        n = 4;
    }

    p = (PolyFT4Words *)D_800EC410_game.prim;
    ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 0; i < n; i++) {
        for (j = -1; j < 2; j += 2) {
            scr->v.vx = pos->vx + scr->c * i * j;
            scr->v.vy = pos->vy - 0xD6;
            scr->v.vz = pos->vz + scr->s * i * j;
            gte_ldv0(&scr->v);
            gte_rtps();
            gte_stsxy(&scr->sxy);
            gte_stszotz(&scr->otz);
            sy = scr->sxy >> 16;
            sx = scr->sxy;
            if ((u32)(scr->otz - 1) < 0xFFF && (u16)(sx + 0x20) < 0x1C1 && sy >= -0x20 && sy < 0x121) {
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                sz = i * 4 + (s16)(((D_800AE9D0_rand1 >> 8) & 7) + 6);
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                w = sz + ((D_800AE9D0_rand1 >> 8) & 0xF) * i / 4;
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                h = sz + ((D_800AE9D0_rand1 >> 8) & 0xF) * i / 4;
                dx = (u32)(h * 23930880) / 92160 / scr->otz;
                dy = (u32)(w * 328) / scr->otz;
                r4 = D_800AE9D0_rand1 * 5 + 1;
                D_800AE9D0_rand1 = r4;
                r4 >>= 8;
                r5 = D_800AE9D2_rand2 * 5 + 1;
                xy0 = ((sy - (s16)dx) << 16) | (((s16)sx - (s16)dy) & 0xFFFF);
                xy1 = ((sy - (s16)dx) << 16) | ((s16)sx + (s16)dy);
                xy2 = ((sy + (s16)dx) << 16) | (((s16)sx - (s16)dy) & 0xFFFF);
                xy3 = ((sy + (s16)dx) << 16) | ((s16)sx + (s16)dy);
                D_800AE9D2_rand2 = r5;
                r5 >>= 8;
                rb = r5 & 0x1F;
                ra = r4 & 0x1F;

                switch (mode) {
                case 0:
                default:
                    r = 0x18;
                    g = rb + 0x18;
                    b = ra + 0x40;
                    break;
                case 1:
                    r = ra + 0x28;
                    g = rb + 0x20;
                    b = 0x10;
                    break;
                case 2:
                    r = ra + 0x38;
                    g = 0x14;
                    b = (rb >> 1) + 8;
                    break;
                }

                if (n >= 2) {
                    r = (r >> 2) + ((r * (n - i + 1)) >> 2);
                    g = (g >> 2) + ((g * (n - i + 1)) >> 2);
                    b = (b >> 2) + ((b * (n - i + 1)) >> 2);
                }

                p->tag.len = 9;
                p->c0 = (b << 16) | (g << 8) | r | 0x2E000000;
                p->xy0 = xy0;
                p->xy1 = xy1;
                p->xy2 = xy2;
                p->xy3 = xy3;
                p->uv0 = D_800B1970_glowCluts[(i & 3) == 2] << 16;
                p->uv1 = 0x3B003F;
                p->uv2 = 0x3F00;
                p->uv3 = 0x3F3F;
                p->tag.addr = ot[scr->otz].addr;
                ot[scr->otz].addr = PTOI(u32, p);
                p++;
            }
        }
    }

    D_800EC410_game.prim = p;
}

// While D_800BAE28_lightColumn.timer counts down (0x10F from Effect_StartLightColumn_8006B37C), spawns effects 5 / 0x2B at a random point up to 0x1FE above it (y grows down) and, every 4th frame, the two ring templates D_800B1974_lightColumnRings (Effect_SpawnRings_800702E4) at D_800BAE28_lightColumn's fixed position with a random height offset. Called each frame by Player_UpdateEffects_8006B860.
void Effect_UpdateLightColumn_8006B1C8(void) {
    SVECTOR pos;

    if (D_800BAE28_lightColumn.timer != 0) {
        pos = D_800BAE28_lightColumn.vec;
        D_800BAE28_lightColumn.timer--;
        if ((D_800BAE28_lightColumn.timer & 3) == 0) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            pos.vy = D_800BAE28_lightColumn.vec.vy - (D_800AE9D0_rand1 >> 9);
            Effect_SpawnRings_800702E4(&pos, &D_800B1974_lightColumnRings[0], 1, 0, 0);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            pos.vy = D_800BAE28_lightColumn.vec.vy - (D_800AE9D0_rand1 >> 9);
            Effect_SpawnRings_800702E4(&pos, &D_800B1974_lightColumnRings[1], 1, 0, 0);
        }

        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.vx = D_800BAE28_lightColumn.vec.vx + ((D_800AE9D0_rand1 >> 8) - 128);
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.vy = D_800BAE28_lightColumn.vec.vy - ((D_800AE9D0_rand1 >> 8) * 2);
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.vz = D_800BAE28_lightColumn.vec.vz + ((D_800AE9D0_rand1 >> 8) - 128);
        Effect_Spawn_80069918(EFFECT_PUFF, &pos);
        Effect_Spawn_80069918(0x2B, &pos);
    }
}

// Was Effect_BigBurst. Starts the light column at a point (in game, Jungle River: a tall blue-white column of
// light rises from the type-0x19 platform for 0x10F frames; seen in game): 40 x effect 0x29, effect 0x112, 2 copies of ring template D_800B1D08_ringTemplate1, starts Effect_UpdateLightColumn_8006B1C8's 0x10F-frame timer, Camera_Shake(1), SE 0xA7.
void Effect_StartLightColumn_8006B37C(Bytes8 *pos) {
    s32 i;

    i = 0;
    do {
        Effect_Spawn_80069918(0x29, pos);
        i++;
    } while (i < 0x28);

    Effect_Spawn_80069918(EFFECT_FLASH_BLUE, pos);
    Effect_SpawnRings_800702E4((SVECTOR *)pos, &D_800B1D08_ringTemplate1, 2, 0, 0);
    ((LightColumnBytes *)&D_800BAE28_lightColumn)->pos = *pos;
    D_800BAE28_lightColumn.timer = 0x10F;
    Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
    Sound_PlaySE_800878D0(SE_LIGHT_COLUMN);
}

// Effect 0x113 at the given point.
void Effect_Hit_8006B42C(s32 pos) {
    Effect_Spawn_80069918(EFFECT_FLASH_YELLOW_2, (void *)pos);
}

// Explosion at (x, y, z): effect 0x10D, a kind-0 glow (Effect_SpawnGlow_8006EDD8, radius 0x320), two ring templates (Effect_SpawnRings_800702E4): D_800B1FFC_explosionDisc, then 0x20 higher D_800B1CB4_ringTemplates[3], written as explosionDisc[-0x24C], 16 x effect 0x17, 16 scattered effect 7, Camera_Shake(1). Callers include Monkey_Explode_80036CA4, Player_SetMode_8007B3D4 (mode 1 with D_800B4E84_vehicle's hp at 0), the tank idle updates, the Specter Land / TV Tower / Final Get bosses, zako types 0x3F/0x42/0x6A/0x6B and Cryptic Relics' breakable mechanism.
void Effect_Explosion_8006B450(s16 x, s16 y, s16 z) {
    SVECTOR pos;
    s32 i;

    pos.vx = x;
    pos.vy = y;
    pos.vz = z;
    Effect_Spawn_80069918(EFFECT_EXPLOSION_2, &pos);
    Effect_SpawnGlow_8006EDD8((Bytes8 *)&pos, 0, 0x320, 0);
    Effect_SpawnRings_800702E4(&pos, (RingEffect *)&D_800B1FFC_explosionDisc[0], 1, 0, 0);
    pos.vy -= 0x20;
    Effect_SpawnRings_800702E4(&pos, (RingEffect *)&D_800B1FFC_explosionDisc[-0x24C], 1, 0, 0);
    i = 0;
    do {
        Effect_Spawn_80069918(0x17, &pos);
        i++;
    } while (i < 0x10);

    for (i = 0; i < 0x10; i++) {
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.vx = (x + (D_800AE9D0_rand1 >> 8)) - 0x80;
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.vy = y - (D_800AE9D0_rand1 >> 8);
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.vz = (z + (D_800AE9D0_rand1 >> 8)) - 0x80;
        Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &pos);
    }

    Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
}

// Ground impact at (x, z), 0x10 above the ground height under (x, y, z): ring template D_800B1CB4_ringTemplates (Effect_SpawnRings_800702E4, laid flat), Camera_Shake(1), 25 scattered effect 0x16.
void Effect_GroundImpact_8006B5D0(s16 x, s16 y, s16 z) {
    SVECTOR pos;
    s16 gy;
    s32 i;

    gy = Ground_GetHeight_80043420(x, y, z) - 0x10;
    pos.vx = x;
    pos.vy = gy;
    pos.vz = z;
    Effect_SpawnRings_800702E4(&pos, (RingEffect *)&D_800B1CB4_ringTemplates, 1, 4, 0);
    Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
    i = 0x18;
    do {
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.vx = x + ((D_800AE9D0_rand1 >> 8) + 0xFF80);
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.vy = gy + (D_800AE9D0_rand1 >> 10);
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.vz = z + ((D_800AE9D0_rand1 >> 8) + 0xFF80);
        Effect_Spawn_80069918(0x16, &pos);
    } while (--i >= 0);
}

// ---- Ground, puffs and water ---------------------------------------------

// Script callback D_800B035C_playerScriptCallbacks[2]: effect 5 on the ground below Spike.
void Player_SpawnGroundEffect_8006B710(void) {
    u16 buf[3];

    buf[0] = D_800EC2A0_player.posX;
    buf[1] = Ground_GetHeight_80043420(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);
    buf[2] = D_800EC2A0_player.posZ;
    Effect_Spawn_80069918(EFFECT_PUFF, buf);
}

// Script callback D_800B035C_playerScriptCallbacks[4]: empty.
void PlayerScript_Empty_8006B764(void) {
}

// Script callback D_800B035C_playerScriptCallbacks[3] (also Player_Update): every other frame, effect 4 (the generic puff BNS overlays also use for shot trails and debris) behind the body centre (pos - move * 2, y - 0x20); in room 2 calls func_8013F0C0 instead. Player_Update calls it only while velSettled is 0, i.e. while Spike's speed is changing: in the running game a run from standing calls it twice early on and never after, so it is a kick-up puff on acceleration, not footstep dust.
void Player_SpawnPuff_8006B76C(void) {
    SVECTOR effectPos;
    SVECTOR pos;

    if (D_800EC410_game.room == ROOM_DINOWA1) {
        func_8013F0C0();
        return;
    }

    if (D_800EC410_game.frame & 1) {
        memset(&pos, 0, 8);
        pos.vx = D_800EC2A0_player.posX - (D_800EC2A0_player.moveX * 2);
        pos.vy = D_800EC2A0_player.posY - 0x20;
        pos.vz = D_800EC2A0_player.posZ - (D_800EC2A0_player.moveZ * 2);
        effectPos = pos;
        Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &effectPos);
    }
}

// Clears the player effect state D_800BAE38_playerEffect (splash and drip timers, in-water flag, hurt-effect timer; hurtKind is left as it is) and D_800BAE30. Called by Effects_Init.
void Player_ResetEffects_8006B83C(void) {
    D_800BAE38_playerEffect.splashTimer = 0;
    D_800BAE38_playerEffect.dripTimer = 0;
    D_800BAE38_playerEffect.inWater = 0;
    D_800BAE38_playerEffect.hurtTimer = 0;
    D_800BAE30 = 0;
}

// Per-frame player effects (last pass of Effects_UpdatePools_8006AA58): Effect_UpdateLightColumn_8006B1C8, then while Game_PlayerInControl the water effects, the hurt effect and Effect_DrawWaterGlows_8006EFE8.
void Player_UpdateEffects_8006B860(void) {
    Effect_UpdateLightColumn_8006B1C8();

    if (Game_PlayerInControl_8005DCA8() != 0) {
        Player_UpdateWaterEffects_8006BA8C();
        Player_UpdateHurtEffect_8006C394();
        Effect_DrawWaterGlows_8006EFE8();
    }
}

void Player_SplashIn_8006B8A8(void) {
    #ifdef APE_NATIVE
    AreaBoxScratch *p = (AreaBoxScratch *)((uintptr_t)psx_scratchpad + 0x3D4);
    #else
    AreaBoxScratch *p = (AreaBoxScratch *)0x1F8003D4;
    #endif
    SVECTOR pos;
    SVECTOR tmp;
    s16 temp;

    if (D_800BAE38_playerEffect.splashTimer == 0) {
        Room_AreaAt_80079858(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);
        temp = p->y - p->sizeY;
        D_800BAE38_playerEffect.surfaceY = temp;
        D_800B4E50_waterSurfaceY = temp;
        memset(&tmp, 0, 8);
        tmp.vx = D_800EC2A0_player.posX;
        tmp.vy = D_800BAE38_playerEffect.surfaceY;
        tmp.vz = D_800EC2A0_player.posZ;
        pos = tmp;
        Effect_Spawn_80069918(EFFECT_SPLASH, &pos);
        Sound_PlaySE_800878D0(SE_SPLASH);
        D_800BAE38_playerEffect.dripTimer = 0;
        D_800BAE38_playerEffect.splashTimer = D_800EC2A0_player.moveY / 2;
        if (D_800BAE38_playerEffect.splashTimer >= 0x15) {
            D_800BAE38_playerEffect.splashTimer = 0x14;
        }
    }
}

void Player_SplashOut_8006B9B0(void) {
    SVECTOR pos;
    s32 speed;
    s32 se;

    pos.vx = D_800EC2A0_player.posX;
    pos.vy = D_800BAE3C_waterEffectSurfaceY;
    pos.vz = D_800EC2A0_player.posZ;
    Effect_Spawn_80069918(EFFECT_SPLASH_2, &pos);
    speed = D_800EC2A0_player.moveY;
    if (speed < 0) {
        speed = -speed;
    }

    se = 0x74;

    if ((speed >= 0x11) && ((D_800EC2A0_player.groundY - D_800EC2A0_player.posY) < 0xC0)) {
        se = 0x9D;
    }

    Sound_PlaySE_800878D0(se);
    D_800BAE38_playerEffect.dripTimer = 0x34;
    D_800BAE38_playerEffect.splashTimer = 0;
}

// Returns 1 when Spike is in a water zone (D_800BAE3B_playerInWater) with the surface more than 0x100 above posY; Camera_FollowStep then uses the underwater distance 0x294.
s32 Player_IsUnderwater_8006BA58(void) {
    s32 ret;

    ret = 0;

    if (D_800BAE3B_playerInWater != 0) {
        ret = D_800EC2A0_player.posY - 0x100;
        ret = D_800EC2A0_player.waterY < ret;
    }

    return ret;
}

// Per-frame water effects: tracks entering a water zone (area >> 12 == 1; splash 0x101 + SE 0x9D when |moveY| >= 0x11 with the ground 0x31-0x8F below), splash effects 0x12/0x15 while splashTimer runs, droplets 0x11 while dripTimer runs, Player_SplashOut, water glows (Effect_SpawnWaterGlow) and rings at waterY, and wake 0x14 at the feet while moving.
void Player_UpdateWaterEffects_8006BA8C(void) {
    #ifdef APE_NATIVE
    AreaBoxScratch *p = (AreaBoxScratch *)((uintptr_t)psx_scratchpad + 0x3D4);
    #else
    AreaBoxScratch *p = (AreaBoxScratch *)0x1F8003D4;
    #endif
    SVECTOR pos;
    SVECTOR pos2;
    SVECTOR ringPos;
    SVECTOR ringTmp;
    s16 temp;
    s32 flag;
    s32 flag2;
    s32 v;
    s32 d;
    s32 n;
    u32 rnd;

    flag = (D_800EC2A0_player.area >> 12) == 1;
    if (flag != D_800BAE38_playerEffect.inWater && flag != 0) {
        Room_AreaAt_80079858(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);
        temp = p->y - p->sizeY;
        D_800BAE38_playerEffect.surfaceY = temp;
        D_800B4E50_waterSurfaceY = temp;
        v = abs(D_800EC2A0_player.moveY);
        if (v >= 0x11) {
            d = D_800EC2A0_player.groundY - D_800EC2A0_player.posY;
            if (d < 0x90) {
                if (d >= 0x31) {
                    memset(&pos2, 0, 8);
                    pos2.vx = D_800EC2A0_player.posX;
                    pos2.vy = D_800BAE38_playerEffect.surfaceY;
                    pos2.vz = D_800EC2A0_player.posZ;
                    pos = pos2;
                    Effect_Spawn_80069918(EFFECT_SPLASH_2, &pos);
                    Sound_PlaySE_800878D0(0x9D);
                    D_800BAE38_playerEffect.dripTimer = 0;
                }
            }
        }
    }

    D_800BAE38_playerEffect.inWater = flag;

    if (D_800E69C2_camLookMode == 1) {
        return;
    }

    if (D_800BAE38_playerEffect.splashTimer != 0) {
        D_800BAE38_playerEffect.splashTimer--;
        pos.vx = D_800EC2A0_player.posX;
        pos.vy = D_800EC2A0_player.posY - 0x80;
        pos.vz = D_800EC2A0_player.posZ;
        Effect_Spawn_80069918(0x12, &pos);
        Effect_Spawn_80069918(0x15, &pos);
    }

    if (D_800BAE38_playerEffect.dripTimer != 0) {
        n = 3;

        if ((D_800EC310_playerStateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_JUMP ||
            D_800BAE38_playerEffect.dripTimer < 10) {
            n = 1;
        }

        for (; n > 0; n--) {
            pos2.vx = D_800EC2A0_player.posX + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x7F) - 0x3F;
            pos2.vy = D_800EC2A0_player.posY - (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x7F);
            pos2.vz = D_800EC2A0_player.posZ + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x7F) - 0x3F;
            Effect_Spawn_80069918(0x11, &pos2);
        }

        D_800BAE38_playerEffect.dripTimer--;
    }

    if (D_800BAE38_playerEffect.inWater != 0) {
        flag2 = (D_800EC2A0_player.moveX != 0) | (D_800EC2A0_player.moveZ != 0);

        if (D_800EC2A0_player.posY - 0x100 < D_800EC2A0_player.waterY && D_800EC2A0_player.waterY < D_800EC2A0_player.posY - 0x40) {
            if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_JUMP && D_800EC2A0_player.moveY < 0 && D_800BAE38_playerEffect.dripTimer == 0 &&
                D_800EC2A0_player.posY - D_800EC2A0_player.waterY < 0xC8) {
                Player_SplashOut_8006B9B0();
            }

            if (!(D_800EC410_game.frame & 1)) {
                memset(&ringTmp, 0, 8);
                ringTmp.vx = D_800EC2A0_player.posX;
                ringTmp.vy = D_800EC2A0_player.waterY;
                ringTmp.vz = D_800EC2A0_player.posZ;
                ringPos = ringTmp;
                Effect_SpawnWaterGlow_8006EF68((Vec3s *)&ringPos);
                rnd = D_800AE9D0_rand1 * 5 + 1;
                D_800AE9D0_rand1 = rnd;

                if (((rnd >> 8) & 3) == 0) {
                    Effect_SpawnRings_800702E4(&ringPos, (RingEffect *)D_800B1E04_waterRing, 1, 0, 0);
                }

                if (flag2 || D_800BAE38_playerEffect.splashTimer) {
                    Effect_Spawn_80069918(0x14, D_800B4E40_playerFootPoint);
                }
            }
        }

        if (D_800EC2A0_player.posY - 0x80 < D_800EC2A0_player.waterY) {
            rnd = D_800AE9D2_rand2 * 5 + 1;
            D_800AE9D2_rand2 = rnd;

            if (((rnd >> 8) & 0x1F) == 0) {
                ringPos.vx = D_800EC2A0_player.posX;
                ringPos.vy = D_800BAE3C_waterEffectSurfaceY;
                ringPos.vz = D_800EC2A0_player.posZ;
                Effect_SpawnRings_800702E4(&ringPos, (RingEffect *)D_800B1E04_waterRing, 1, 0, 0);
            }
        }

        if (D_800EC2A0_player.waterY < D_800EC2A0_player.posY - 0x80) {
            if (flag2 || D_800BAE38_playerEffect.splashTimer) {
                Effect_Spawn_80069918(0x14, D_800B4E40_playerFootPoint);
            }
        }
    }
}

// Swim-boost effects 0x14 (small bubbles, seen in game from Monkey_SpawnSwimBubbles_80039220) and 0x15 just behind Spike (dir / 64) at y - 0x30. Player_Update calls it while the boost timer D_800F5290_swim.boostEffectTimer >= 0xB.
void Player_SwimBoostWake_8006BF70(void) {
    s16 buf[3];

    buf[0] = D_800EC2A0_player.posX - (((u16)D_800EC2A0_player.dir.vx << 16) >> 22);
    buf[1] = D_800EC2A0_player.posY - 0x30;
    buf[2] = D_800EC2A0_player.posZ - (((u16)D_800EC2A0_player.dir.vz << 16) >> 22);
    Effect_Spawn_80069918(0x14, buf);
    Effect_Spawn_80069918(0x15, buf);
}

// Script callback D_800B035C_playerScriptCallbacks[1]: Effect_GroundImpact_8006B5D0 (ground impact) at Spike's position. Also called by PlayerAct_Land (long falls and the hip-drop landing state 0x45), Player_Update, Player_HandleContact and Player_SetMode_8007B3D4.
void Player_GroundImpact_8006BFE4(void) {
    Effect_GroundImpact_8006B5D0(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);
}

// ---- Boat splashes -------------------------------------------------------

// Boat splashes (the three BoatRidden callbacks): every other frame a water glow (Effect_SpawnWaterGlow) behind the ridden object D_800B4E84_vehicle, plus a water ring D_800B1E04_waterRing at it every 8th frame (every 16th while a stick is pushed); and splash 0x10F + water ring at an offset to either side (perpendicular to the player's dir) for each of u.boat.leftStroke/rightStroke with bit 0x10 set (a stroke starting or ending).
void Boat_UpdateSplashes_8006C018(void) {
    Vec3s pos;
    Vehicle *boat;
    s32 mask;

    boat = D_800B4E84_vehicle;
    pos.y = boat->posY + 0x20;

    if (!(D_800EC410_game.frame & 1)) {
        mask = ((D_800E53E0_pad.leftMag | D_800E53E0_pad.rightMag) != 0) * 8;
        pos.x = boat->posX - (D_800EC2A0_player.dir.vx / 64);
        pos.z = boat->posZ - (D_800EC2A0_player.dir.vz / 64);
        Effect_SpawnWaterGlow_8006EF68(&pos);

        if (!(D_800EC410_game.frame & (mask + 7))) {
            pos.x = boat->posX;
            pos.z = boat->posZ;
            Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)D_800B1E04_waterRing, 1, 0, 0);
        }
    }

    pos.y = boat->posY;

    if (D_800B4E84_vehicle->u.boat.leftStroke & 0x10) {
        pos.x = boat->posX - (D_800EC2A0_player.dir.vz / 20);
        pos.z = boat->posZ + (D_800EC2A0_player.dir.vx / 20);
        Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)D_800B1E04_waterRing, 1, 0, 0);
        Effect_Spawn_80069918(0x10F, &pos);
    }

    if (D_800B4E84_vehicle->u.boat.rightStroke & 0x10) {
        pos.x = boat->posX + (D_800EC2A0_player.dir.vz / 20);
        pos.z = boat->posZ - (D_800EC2A0_player.dir.vx / 20);
        Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)D_800B1E04_waterRing, 1, 0, 0);
        Effect_Spawn_80069918(0x10F, &pos);
    }
}

// ---- Hurt, jump, capture and warp ----------------------------------------

// Ten effect 0x12 (the water effect of Player_UpdateWaterEffects and WaterNet_ShotUpdate_8007C72C) around Spike's body (random x/z within +-0x40, y - 0x80); in game a large pale white-blue cloud round Spike, not discrete bubbles. Player_HandleContact, for the knockback in stateFlags class 0xC0 (state 0x4C; seen in game when Spike was hit while swimming, state 0x46 -> 0x4C).
void Player_SpawnSwimKnockbackEffect_8006C264(void) {
    s32 i;
    Player *p;
    s16 pos[3];

    i = 0;
    p = &D_800EC2A0_player;
    do {
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        pos[0] = (p->posX + ((D_800AE9D0_rand1 >> 8) & 0x7F)) - 0x40;
        pos[1] = p->posY - 0x80;
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        pos[2] = (p->posZ + ((D_800AE9D0_rand1 >> 8) & 0x7F)) - 0x40;
        Effect_Spawn_80069918(0x12, pos);
        i++;
    } while (i < 10);
}

// Effect 0x10C at Spike's body point D_800B4E48_playerBodyPoint (posY - 0x80). Called only by Player_HandleContact, on a kind-11 hit (shape unk24 high byte not 0x6/0xA/0xB) whose shape flags & 0x3FFF are not 0x100.
// Was Player_HitBurst. In game a bright white-yellow ball of light on Spike's back
// that fades out over a few screenshots when he is hit; stubbed, it is gone.
void Player_HitFlash_8006C320(void) {
    Effect_Spawn_80069918(0x10C, &D_800B4E48_playerBodyPoint);
}

// Starts the hurt effect of kind n (D_800BAE38_playerEffect.hurtKind = n, hurtTimer = 50 frames); kind 1 sets colourTarget D_800EC398_playerColourTarget to 0xFF0000, kinds 2/3 to 0. From Player_HandleContact (0x300 -> 1, 0x200 -> 2, 0x400 -> 3) and Player_Update's hazard surfaces 1-3.
void Player_StartHurtEffect_8006C348(int kind) {
    WaterEffect *p = &D_800BAE38_playerEffect;

    p->hurtKind = kind;
    p->hurtTimer = 0x32;

    switch (kind) {
    case PLAYER_HURT_FLAMES:
    case PLAYER_HURT_ZIGZAGS:
        D_800EC398_playerColourTarget = 0;
        break;
    case PLAYER_HURT_BLUE_SPARKLES:
        D_800EC398_playerColourTarget = 0xFF0000;
        break;
    default:
        kind = 0; // dead store, but it shapes the switch code; needed for the byte match
        break;
    }
}

// Runs the hurt effect started by Player_StartHurtEffect_8006C348 while hurtTimer counts down (kind 1: two each of effects 0x24 and 3 around the body; kind 2: effects 2 and 0x1C / 7 plus Effect_SpawnPuffSmall every 4th frame; kind 3: a zigzag at the foot point every 4th frame), then restores colourTarget to 0xFFFFFF.
void Player_UpdateHurtEffect_8006C394(void) {
    Vec3s pos;
    Player *p;
    s32 i;
    s32 id;

    if (D_800BAE38_playerEffect.hurtTimer == 0) {
        D_800EC398_playerColourTarget = 0xFFFFFF;
        return;
    }

    D_800BAE38_playerEffect.hurtTimer--;

    switch (D_800BAE38_playerEffect.hurtKind) {
    case PLAYER_HURT_BLUE_SPARKLES:
        i = 0;
        p = &D_800EC2A0_player;

        for (; i < 2; i++) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            pos.x = (p->posX + ((D_800AE9D0_rand1 >> 8) & 0x7F)) - 0x40;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            pos.y = p->posY - ((D_800AE9D0_rand1 >> 10) + 0x40);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            pos.z = (p->posZ + ((D_800AE9D0_rand1 >> 8) & 0x7F)) - 0x40;
            Effect_Spawn_80069918(0x24, &pos);
            Effect_Spawn_80069918(3, &pos);
        }
        break;
    case PLAYER_HURT_FLAMES:
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.x = (D_800EC2A0_player.posX + ((D_800AE9D0_rand1 >> 8) & 0x3F)) - 0x20;
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.y = D_800EC2A0_player.posY - (((D_800AE9D0_rand1 >> 8) & 0x3F) + 0x20);
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.z = (D_800EC2A0_player.posZ + ((D_800AE9D0_rand1 >> 8) & 0x3F)) - 0x20;
        Effect_Spawn_80069918(2, &pos);
        id = 0x1C;

        if (D_800BAE38_playerEffect.hurtTimer & 1) {
            id = EFFECT_SMOKE_DARK;
        }

        Effect_Spawn_80069918(id, &pos);

        if ((D_800BAE3E_hurtEffectTimer & 3) == 0) {
            Effect_SpawnPuffSmall_8006D5E8((struct PuffBytes *)&pos);
        }
        break;
    case PLAYER_HURT_ZIGZAGS:
        if ((D_800BAE38_playerEffect.hurtTimer & 3) == 0) {
            Effect_SpawnZigzag_80070BD0(D_800B4E40_playerFootPoint, 0, 0, 0x40);
        }
        break;
    }
}

// 2-step jump burst: emitter D_800B1F54_twoStepJumpRing moving with Spike plus two each of effects 4 and 3, all 0x50 above his position (posY - 0x50). Called by PlayerCond_TwoStepJumpPressed when it fires.
void Player_TwoStepJumpBurst_8006C5EC(void) {
    SVECTOR pos;
    SVECTOR vec;
    SVECTOR move;
    s32 i;

    memset(&vec, 0, 8);
    vec.vx = D_800EC2A0_player.posX;
    vec.vy = D_800EC2A0_player.posY - 0x50;
    vec.vz = D_800EC2A0_player.posZ;
    pos = vec;
    memset(&move, 0, 8);
    move.vx = D_800EC2A0_player.moveX;
    move.vy = D_800EC2A0_player.moveY;
    move.vz = D_800EC2A0_player.moveZ;
    vec = move;
    Effect_SpawnRings_800702E4(&pos, (RingEffect *)D_800B1F54_twoStepJumpRing, 1, 0, &vec);
    i = 0;
    do {
        Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &pos);
        Effect_Spawn_80069918(3, &pos);
        i++;
    } while (i < 2);
}

// Arms the 0x1E-frame capture effect D_800BAE40_captureEffect at a point 0x40 above arg. Called by Capture_Update_8007C300 as a capture starts (D_800F5234_captureTimer == 0x26) and bns FinalGet_CaptureSequence.
void Capture_StartEffects_8006C704(CapturePosArg *pos) {
    D_800BAE44_captureEffectPos.x = pos->x;
    D_800BAE44_captureEffectPos.y = pos->y - 0x40;
    * &((CaptureEffect *)((u8 *)&D_800BAE44_captureEffectPos - offsetof(CaptureEffect, pos)))->timer = 0x1E; // D_800BAE40_captureEffect.timer through the position's symbol (one address load for both), as a plain byte store; needed for the byte match
    D_800BAE44_captureEffectPos.z = pos->z;
}

// Runs the capture effect armed by Capture_StartEffects_8006C704: rings, effects 0x112/0x108, a glow and SE 0x36/0x37 at 30, SE 0x38 at 18, SE 0x39 at 14, rings at 5, and a 20 x effect 0x29 burst with SE 0x3A-0x3C at 1.
void Capture_UpdateEffects_8006C734(void) {
    SVECTOR pos;
    SVECTOR v;
    s32 timer;
    s32 i;

    timer = D_800BAE40_captureEffect.timer;
    if (timer == 0) {
        return;
    }

    pos = D_800BAE40_captureEffect.pos;

    if (timer == 30) {
        for (i = 0; i < 3; i++) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            v.vx = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            v.vy = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            v.vz = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            Effect_SpawnRings_800702E4(&pos, &D_800B1B6C_tiltedRingsTemplate, 1, i, &v);
        }

        Effect_SpawnRings_800702E4(&pos, &D_800B1BC0_captureStartRing, 1, 0, 0);
        Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &pos);
        Effect_Spawn_80069918(EFFECT_RAYS, &pos);
        Effect_SpawnGlow_8006EDD8((Bytes8 *)&pos, 1, -600, 0);
        Sound_PlaySE_800878D0(SE_CAPTURE_1);
        Sound_PlaySE_800878D0(0x37);
    }

    if (timer == 18) {
        Sound_PlaySE_800878D0(SE_CAPTURE_3);
    }

    if (timer == 14) {
        Sound_PlaySE_800878D0(SE_CAPTURE_4);
    }

    if (timer == 5) {
        Effect_SpawnRings_800702E4(&pos, &D_800B1B18_lateRingsTemplate, 2, 3, 0);
    }

    if (timer == 1) {
        for (i = 0; i < 20; i++) {
            Effect_Spawn_80069918(0x29, &pos);
        }

        Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &pos);
        Effect_Spawn_80069918(EFFECT_RAYS_2, &pos);
        Effect_Spawn_80069918(EFFECT_RAYS, &pos);
        Effect_SpawnRings_800702E4(&pos, &D_800B1A1C_captureEndColumn[0], 1, 2, 0);
        Effect_SpawnRings_800702E4(&pos, &D_800B1A1C_captureEndColumn[1], 1, 0, 0);
        Sound_PlaySE_800878D0(SE_CAPTURE_5);
        Sound_PlaySE_800878D0(0x3B);
        Sound_PlaySE_800878D0(SE_CAPTURE_7);
    }

    timer--;
    D_800BAE40_captureEffect.timer = timer;
}

// Warp-in effects for player mode 12 (arriving in a stage room, dropped from 0x200 above), keyed on flyWarpTimer: zigzags (and effect 0x112 every 4th frame) at 17-29, SE 8 + 9 at 29, rings at 20, glow + ring at 18 and at 10 (with SE 0xC), 40 x effect 0x29 and SE 0xB at 6, SE 10 at 1.
void Player_WarpInEffects_8006C98C(void) {
    SVECTOR v;
    s32 t;
    s32 i;
    SVECTOR *p;

    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    t = D_800EC2A0_player.flyWarpTimer;
    D_800BAE20_warpInBoltPos.vx = D_800EC2A0_player.posX + ((D_800AE9D0_rand1 >> 8) - 0x80) / 4;
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    D_800BAE20_warpInBoltPos.vy = D_800EC2A0_player.posY - ((D_800AE9D0_rand1 >> 11) + 0x60);
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    D_800BAE20_warpInBoltPos.vz = D_800EC2A0_player.posZ + ((D_800AE9D0_rand1 >> 8) - 0x80) / 4;
    p = &D_800B4E48_playerBodyPoint;

    if (t == 29) {
        Sound_PlaySE_800878D0(8);
        Sound_PlaySE_800878D0(9);
    }

    if (t >= 17 && t <= 29) {
        for (i = 0; i < 2; i++) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            Effect_SpawnZigzag_80070BD0(&D_800BAE20_warpInBoltPos, 0, 0x101, ((D_800AE9D0_rand1 >> 4) & 0xFF0) + 0x400);
        }

        if ((t & 3) == 0) {
            Effect_Spawn_80069918(EFFECT_FLASH_BLUE, p);
        }
    }

    if (t == 20) {
        for (i = 0; i < 3; i++) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            v.vx = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            v.vy = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            v.vz = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            Effect_SpawnRings_800702E4(p, &D_800B1B6C_tiltedRingsTemplate, 1, i * 2, &v);
        }
    }

    if (t == 18) {
        Effect_SpawnGlow_8006EDD8((Bytes8 *)p, 1, -230, 0);
        Effect_SpawnRings_800702E4(p, &D_800B1D08_ringTemplate1, 1, 0, (SVECTOR *)&D_800EC300_playerDir);
    }

    if (t == 10) {
        Effect_SpawnGlow_8006EDD8((Bytes8 *)p, 1, 0xF0, 0);
        Effect_SpawnRings_800702E4(p, &D_800B1B18_lateRingsTemplate, 1, 4, 0);
        Sound_PlaySE_800878D0(0xC);
    }

    if (t == 6) {
        for (i = 0; i < 40; i++) {
            Effect_Spawn_80069918(0x29, p);
        }

        Sound_PlaySE_800878D0(0xB);
    }

    if (t == 1) {
        Sound_PlaySE_800878D0(10);
    }
}

// Warp-out effects for player mode 13 (leaving the stage), keyed on the mode timer D_800EC3A0_playerFlyTimer (flyWarpTimer): effect 0x112 at 0 and 4, rings, glow and SE 0xC at 1, 40 x effect 0x29, the column ring D_800B1A70_warpOutColumn and SE 10 at 7.
void Player_WarpOutEffects_8006CC88(void) {
    SVECTOR v;
    s32 t;
    s32 i;
    SVECTOR *p;

    t = D_800EC3A0_playerFlyTimer;
    p = &D_800B4E48_playerBodyPoint;

    if (t < 8 && (t & 3) == 0) {
        Effect_Spawn_80069918(EFFECT_FLASH_BLUE, p);
    }

    if (t == 1) {
        for (i = 0; i < 4; i++) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            v.vx = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            v.vy = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            v.vz = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            Effect_SpawnRings_800702E4(p, &D_800B1B6C_tiltedRingsTemplate, 1, i * 2, &v);
        }

        Effect_SpawnGlow_8006EDD8((Bytes8 *)p, 1, 0xE0, 0);
        Effect_SpawnRings_800702E4(p, &D_800B1B18_lateRingsTemplate, 2, 4, 0);
        Effect_SpawnRings_800702E4(p, &D_800B1D08_ringTemplate1, 1, 0, (SVECTOR *)&D_800EC300_playerDir);
        Sound_PlaySE_800878D0(0xC);
    }

    if (t == 7) {
        for (i = 0; i < 40; i++) {
            Effect_Spawn_80069918(0x29, p);
        }

        Effect_SpawnRings_800702E4(p, &D_800B1A70_warpOutColumn, 1, 0, 0);
        Sound_PlaySE_800878D0(10);
    }
}

// ---- Gadgets -------------------------------------------------------------

// Effect 0x115 at Spike's body point D_800B4E48_playerBodyPoint pushed ahead by facing and motion, skipped in look / slingshot views. Gadget_Switch after a switch, and Gadget_SetShown_8007CD6C when the gadget's shown flag changes.
// Was Player_GadgetPuff. In game it draws a soft white-green
// glow around Spike's whole body on a gadget switch; stubbed, the glow is gone and nothing else changes.
void Player_GadgetSwitchGlow_8006CE40(void) {
    s16 pos[3];

    if (D_800E6990_cameraCtl.lookMode != CAMERA_LOOK_ON && D_800E6990_cameraCtl.slingshotAim != 1) {
        pos[0] = D_800B4E48_playerBodyPoint.vx + D_800EC2A0_player.dir.vx / 64 + D_800EC2A0_player.moveX * 4;
        pos[1] = D_800B4E48_playerBodyPoint.vy + D_800EC2A0_player.moveY * 4;
        pos[2] = D_800B4E48_playerBodyPoint.vz + D_800EC2A0_player.dir.vz / 64 + D_800EC2A0_player.moveZ * 4;
        Effect_Spawn_80069918(0x115, pos);
    }
}

// Ring D_800B1D08_ringTemplate1 and effect 0x116 at Spike's body point D_800B4E48_playerBodyPoint. Only caller Player_SetPush (state 6, pushed).
void Player_PushEffect_8006CEFC(s32 unused0, s32 unused1, s32 unused2) {
    Effect_SpawnRings_800702E4(&D_800B4E48_playerBodyPoint, &D_800B1D08_ringTemplate1, 1, 0, (SVECTOR *)&D_800EC300_playerDir);
    Effect_Spawn_80069918(0x116, &D_800B4E48_playerBodyPoint);
}

// Propeller flight particles: effect 0x30 randomly around Spike at head height (posY - 0x100), effect 4 every 4th frame. Propeller_Update in states 0x83-0x84.
void Propeller_FlightParticles_8006CF50(void) {
    s16 pos[3];

    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    pos[0] = D_800EC2A0_player.posX + (D_800AE9D0_rand1 >> 8) - 0x80;
    pos[1] = D_800EC2A0_player.posY - 0x100;
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    pos[2] = D_800EC2A0_player.posZ + (D_800AE9D0_rand1 >> 8) - 0x80;
    Effect_Spawn_80069918(0x30, pos);

    if (!(D_800EC410_game.frame & 3)) {
        Effect_Spawn_80069918(EFFECT_PUFF_SMALL, pos);
    }
}

// ---- RC car signal -------------------------------------------------------

// Resets the RC car signal state D_800BAE50_rcSignalEmitter (unk8 = 0, phase = 0x10). Gadget_Switch when switching to gadget 7.
void RCCar_ResetSignal_8006D004(void) {
    D_800BAE50_rcSignalEmitter.unk8 = 0;
    D_800BAE50_rcSignalEmitter.phase = 0x10;
}

// D_800BAE50_rcSignalEmitter = the matrix arg applied to a vector from &D_800EC19C_rcRemoteVerts[12], plus the matrix translation. Called by the gadget-7 (RC car) draw RCCar_DrawRemote_80099D24.
void RCCar_SetSignalOrigin_8006D01C(TransMatrixHalves *mat) {
    ApplyMatrixSV(mat, &D_800EC19C_rcRemoteVerts[12], &D_800BAE50_rcSignalEmitter);
    D_800BAE50_rcSignalEmitter.vx = D_800BAE50_rcSignalEmitter.vx + mat->transX;
    D_800BAE50_rcSignalEmitter.vy = D_800BAE50_rcSignalEmitter.vy + mat->transY;
    D_800BAE50_rcSignalEmitter.vz = D_800BAE50_rcSignalEmitter.vz + mat->transZ;
}

// RCCar_DrawSignal_8006D0A4's scratchpad work area.
typedef struct {
    s32 otz;
    s32 sxy;
} SignalScratch;

// RC car signal: with the RC car held (and not in playerMode 0xA, look mode, swimming or out of control), on odd frames draws two short strips (Effect_DrawStrip_8006F430) stepping along the line from the remote's antenna D_800BAE50_rcSignalEmitter to the car, and on even frames a small sparkle sprite at the antenna (both seen in the running game). Called by RCCar_Draw.
void RCCar_DrawSignal_8006D0A4(void) {
    SVECTOR v[2];
    #ifdef APE_NATIVE
    SignalScratch *scr = (SignalScratch *)(uintptr_t)psx_scratchpad;
    #else
    SignalScratch *scr = (SignalScratch *)0x1F800000;
    #endif
    RCCar *pl;
    PolyFT4Words *p;
    OtTag *ot;
    s32 frame;
    s32 k;
    s32 i, j;
    s32 bi;
    RcSignalEmitter *e;
    s32 z;
    s16 sx;
    s32 sy;
    u8 u;
    s16 hw, hh;

    if (D_800EC392_heldGadget != GADGET_RC_CAR) {
        return;
    }

    if (D_800EC410_game.playerMode == PLAYER_MODE_IDLE_ANIM) {
        return;
    }

    if (D_800E69C2_camLookMode == 1) {
        return;
    }

    if (Game_PlayerInControl_8005DCA8() == 0) {
        return;
    }

    if (Player_IsSwimming_80068BDC() != 0) {
        return;
    }

    e = &D_800BAE50_rcSignalEmitter;
    k = e->phase;
    frame = D_800EC410_game.frame;
    e->phase = (k + 1) % 12;

    if (frame & 1) {
        pl = &D_800F5AE0_rcCar;

        for (j = 0; j < 2; j++) {
            SVECTOR *w = v;
            RCCar *q = pl;

            for (i = 0; i < 2; i++) {
                w[i].vx = (q->posX * k + (s16)e->vx * (16 - k)) / 16;
                w[i].vy = ((q->posY - 0x20) * k + (s16)e->vy * (16 - k)) / 16;
                w[i].vz = (q->posZ * k + (s16)e->vz * (16 - k)) / 16;
                k += 2;
            }

            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            Effect_DrawStrip_8006F430(v, 2, (struct TexInfo *)D_800B1C80_signalStripTex, ((D_800AE9D0_rand1 >> 8) & 3) + 2);
            k = (k + 5) % 14;
        }
    }

    if (frame & 1) {
        return;
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    gte_ldv0(e);
    gte_rtps();
    gte_stsxy(&scr->sxy);
    gte_stszotz(&scr->otz);
    z = scr->otz;
    if ((u32)(z - 1) >= 0xFFF) {
        return;
    }

    hh = 0x5B4 / z;
    u = ((frame >> 1) % 3) * 16 - 0x2F;
    hw = 0x668 / z;
    p = (PolyFT4Words *)D_800EC410_game.prim;
    sx = scr->sxy;
    sy = scr->sxy >> 16;
    bi = D_800EC410_game.bufIdx;
    p->tag.len = 9;
    p->c0 = 0x2F000000;
    p->uv0 = u | 0x7EAC3800;
    p->uv1 = (u + 0xE) | 0x3C3800;
    p->uv2 = u | 0x4600;
    p->uv3 = (u + 0xE) | 0x4600;
    p->xy0 = ((sy - hh) << 16) | ((sx - hw) & 0xFFFF);
    p->xy1 = ((sy - hh) << 16) | ((sx + hw) & 0xFFFF);
    p->xy2 = ((sy + hh) << 16) | ((sx - hw) & 0xFFFF);
    p->xy3 = ((sy + hh) << 16) | ((sx + hw) & 0xFFFF);
    ot = (OtTag *)D_800EC410_game.db[bi].ot;
    p->tag.addr = ot[scr->otz].addr;
    ot[scr->otz].addr = PTOI(u32, p);
    p++;
    D_800EC410_game.prim = p;
}
