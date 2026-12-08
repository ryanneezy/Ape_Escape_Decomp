// effect.c: the particle effects: the pool's reset, slot allocation, spawning a script or a composite at
// a position, drawing the particles, stepping the particle scripts, the effect pools' clear and update,
// breaking an object into debris and spawning at the player, 0x80069560-0x8006AC4C, Effects_Init ..
// Effect_SpawnAtPlayer in address order. One of the developers' original files, recovered from the link
// layout (nop padding on both sides: 2 words after Vram_AnimateTextures, 1 before Effect_DrawGlow at
// 0x8006AC50, no boundary in between; its rodata D_800A5CD0_strEffectIllegalCmd .. starts on a 16-byte
// boundary). It builds in two parts, because no single compiler setting of this build reproduces the
// whole file: Effects_Draw needs -mhard-float (the loop-invariant hoisting pin) and from Effects_Update
// on the functions need the default register count (2.8.1 -O2 -G0). Both parts use GNU as.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_800B4E48_playerBodyPoint
#include "ctx.h"
#include "effect.h"
#include "game.h"
#include "player.h"
#include "sound.h"
#include "debris.h"
#include "libgte.h"
#include "libc.h"
#include "roommodel.h"

// Declared as `SVECTOR D_800B4E48_playerBodyPoint` (player.h declares `u8 D_800B4E48_playerBodyPoint[]`): the shipped
// code in this file needs it.
extern SVECTOR D_800B4E48_playerBodyPoint;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
EffectParticle D_800B99C0_effects[100];
u8 D_800BAE10_effectNext;
s16 D_800B1500[] = {
    30, 30840, 16191, 48, 0, 43, 37, 48, 48, 48, 39, 2, 9, 80, 40, 80, 40, 80, 40, 35, 60, 60, 19, 32, 16, 32, 16,
    32, 16, 2, 4, 3, 2, 2, 2, 36, 3891, 3891, 12, 3, 24, 3481, 3481, 3481, 3, 4,
};
s16 D_800B1460[] = {
    30, 14464, 10023, 48, 9, 43, 37, 96, 0, 148, 38, 100, 60, 39, 4, 35, 8, 12, 9, 48, 24, 32, 16, 48, 24, 19, 24,
    12, 24, 36, 24, 12, 2, 3, 1, 12, 31, 40, 23, 0, 3, 0, 36, 3686, 3686, 12, 31, -40, 36, 3686, 3686, 23, 0, 3, 0,
    24, 3686, 3686, 3686, 3, 39, 12, 35, 3, 5, 2, 2, 1, 12, 31, 40, 23, 0, 2, 0, 12, 31, -40, 3, 4,
};
s16 D_800B1404[] = {
    30, 30840, 16191, 48, 11, 43, 37, 48, 48, 48, 39, 2, 9, 48, 24, 48, 24, 48, 24, 35, 60, 40, 19, 32, 16, 32, 16,
    32, 16, 2, 4, 3, 2, 2, 2, 36, 3891, 3891, 12, 3, 24, 3686, 3686, 3686, 3, 4,
};
s16 D_800B13BC[] = {
    30, 192, 12079, 48, 11, 43, 37, 110, 110, 110, 40, 4, 4, 35, 40, 44, 19, 128, 64, 128, 64, 128, 64, 2, 10, 6,
    12, 36, 3481, 3481, 24, 3481, 3481, 3481, 3, 4,
};
s16 D_800B1360[] = {
    30, 30840, 16191, 48, 10, 43, 37, 48, 48, 48, 39, 2, 9, 80, 40, 80, 40, 80, 40, 35, 60, 60, 19, 32, 16, 32, 16,
    32, 16, 2, 4, 3, 2, 2, 2, 36, 3891, 3891, 12, 3, 24, 3481, 3481, 3481, 3, 4,
};
s16 D_800B1318[] = {
    30, 192, 12079, 48, 10, 43, 37, 110, 110, 110, 40, 4, 4, 35, 30, 34, 19, 128, 64, 128, 64, 128, 64, 2, 10, 6,
    12, 36, 3481, 3481, 24, 3481, 3481, 3481, 3, 4,
};
s16 D_800B12BC[] = {
    30, 30840, 16191, 48, 6, 43, 37, 48, 48, 48, 39, 2, 9, 48, 24, 48, 24, 48, 24, 35, 60, 40, 19, 32, 16, 32, 16,
    32, 16, 2, 4, 3, 2, 2, 2, 36, 3891, 3891, 12, 3, 24, 3686, 3686, 3686, 3, 4,
};
s16 D_800B1274[] = {
    30, 192, 12079, 48, 6, 43, 37, 110, 110, 110, 40, 4, 4, 35, 40, 44, 19, 128, 64, 128, 64, 128, 64, 2, 10, 6,
    12, 36, 3481, 3481, 24, 3276, 3276, 3276, 3, 4,
};
s16 D_800B121C[] = {
    30, 192, 12079, 48, 6, 43, 37, 110, 110, 110, 40, 3, 4, 35, 20, 40, 9, 128, 64, 128, 64, 128, 64, 19, 100, 50,
    100, 50, 100, 50, 2, 20, 10, 12, 36, 3768, 3768, 24, 3768, 3768, 3768, 3, 4, 0,
};
s16 D_800B1180[] = {
    30, 14464, 10023, 48, 10, 43, 37, 128, 128, 128, 35, 24, 40, 9, 48, 24, 32, 16, 48, 24, 19, 24, 12, 28, 36, 24,
    12, 39, 2, 2, 5, 4, 12, 31, 40, 23, 0, 2, 0, 36, 3686, 3686, 12, 31, -40, 36, 3686, 3686, 23, 0, 2, 0, 24,
    3686, 3686, 3686, 3, 39, 8, 35, 3, 6, 2, 3, 5, 12, 31, 40, 23, 0, 1, 0, 12, 31, -40, 3, 4, 0,
};
s16 D_800B10DC[] = {
    15, 0, -8, 0, 30, 64, 16191, 43, 48, 0, 37, 96, 96, 96, 35, 140, 4, 10, 1, 35, 80, 4, 10, 1, 44, 35, 80, 4, 10,
    2, 37, 64, 64, 64, 43, 46, 35, 40, 4, 10, 1, 35, 72, 4, 10, 1, 35, 100, 4, 10, 1, 35, 120, 4, 10, 1, 35, 128,
    4, 10, 1, 35, 134, 4, 10, 1, 35, 108, 4, 10, 1, 35, 60, 4, 10, 1, 35, 40, 4, 10, 1, 4,
};
s16 D_800B1080[] = {
    33, 5, 0, 19, 96, 48, 96, 48, 96, 48, 2, 2, 3, 52, 4, 12, 3, 33, 3, 0, 24, 3276, 3276, 3276, 2, 2, 3, 52, 4,
    12, 3, 33, 2, 0, 24, 3276, 3276, 3276, 2, 2, 3, 52, 4, 12, 3, 4,
};
s16 D_800B1038[] = {
    30, 192, 12079, 48, 10, 43, 37, 110, 110, 110, 40, 2, 2, 35, 30, 50, 19, 128, 64, 128, 64, 128, 64, 2, 20, 10,
    12, 36, 3645, 3645, 24, 3686, 3686, 3686, 3, 4,
};
s16 D_800B0FE4[] = {
    19, 8, 4, 20, 0, 8, 4, 30, 14464, 10023, 48, 6, 43, 47, 35, 6, 10, 2, 6, 3, 12, 31, 40, 12, 31, -40, 3, 35, 4,
    4, 2, 4, 2, 12, 31, 40, 12, 31, -40, 3, 4, 0,
};
s16 D_800B0F84[] = {
    19, 4, 2, 10, 8, 4, 2, 30, 8320, 5895, 43, 48, 4, 37, 48, 48, 48, 39, 4, 33, 12, 16, 2, 2, 2, 12, 3, 31, 8, 33,
    16, 40, 2, 3, 2, 12, 3, 31, 8, 33, 12, 24, 2, 2, 2, 12, 3, 4,
};
s16 D_800B0EF4[] = {
    30, 16408, 7959, 48, 2, 43, 37, 48, 56, 64, 39, 1, 34, 10, 22, 16, 24, 19, 4, 2, 8, 16, 4, 2, 9, 32, 16, 48,
    24, 32, 16, 2, 2, 3, 12, 23, 0, 2, 0, 3, 31, 24, 2, 3, 3, 12, 23, 0, 1, 0, 3, 31, 24, 39, 2, 1, 2, 1, 3, 12,
    23, 0, 2, 0, 36, 3932, 3932, 3, 31, 24, 3, 4,
};
s16 D_800B0EAC[] = {
    30, 192, 12079, 48, 6, 43, 37, 110, 110, 110, 40, 4, 4, 35, 12, 16, 19, 64, 32, 64, 32, 64, 32, 2, 8, 5, 12,
    36, 3481, 3481, 24, 3276, 3276, 3276, 3, 4,
};
s16 D_800B0E64[] = {
    19, 0, 0, 20, 10, 0, 0, 30, 192, 12079, 48, 2, 43, 37, 45, 45, 64, 39, 3, 35, 6, 10, 2, 7, 4, 12, 3, 35, 4, 2,
    2, 3, 2, 12, 3, 4,
};
s16 D_800B0E10[] = {
    19, 128, 64, 96, 96, 128, 64, 30, 192, 12079, 48, 2, 43, 37, 30, 66, 180, 35, 12, 14, 2, 8, 6, 12, 24, 3686,
    3686, 3686, 3, 33, 8, 8, 2, 5, 4, 12, 24, 2457, 2457, 2457, 3, 4,
};
s16 D_800B0DBC[] = {
    19, 80, 40, 40, 40, 80, 40, 30, 192, 12079, 48, 2, 43, 37, 110, 50, 90, 35, 10, 10, 2, 8, 6, 12, 24, 3686,
    3686, 3686, 3, 33, 8, 8, 2, 5, 4, 12, 24, 2457, 2457, 2457, 3, 4,
};
s16 D_800B0D7C[] = {
    30, 64, 16191, 48, 0, 44, 37, 100, 100, 100, 35, 24, 4, 10, 1, 43, 35, 18, 4, 10, 1, 35, 24, 8, 10, 1, 35, 14,
    4, 10, 1, 4,
};
s16 D_800B0D38[] = {
    8, 0, 64, 0, 19, 20, 10, 12, 38, 20, 10, 30, 192, 12079, 48, 2, 43, 37, 120, 40, 16, 35, 2, 3, 2, 8, 6, 12, 23,
    0, 4, 0, 3, 4,
};
s16 D_800B0D08[] = { 30, 24672, 5903, 48, 4, 43, 37, 96, 96, 96, 39, 4, 33, 24, 32, 1, 6, 10, 1, 31, 16, 3, 4, 0 };
s16 D_800B0CD0[] = {
    30, 30840, 16191, 48, 2, 43, 37, 32, 32, 28, 39, 1, 35, 20, 16, 2, 4, 2, 1, 3, 36, 4014, 4014, 10, 1, 3, 3, 4,
};
s16 D_800B0C78[] = {
    30, 192, 12079, 48, 11, 43, 37, 96, 80, 64, 40, 2, 3, 35, 6, 16, 9, 64, 32, 64, 32, 64, 32, 19, 32, 16, 32, 16,
    32, 16, 2, 16, 14, 12, 36, 3686, 3686, 24, 3973, 3973, 3973, 3, 4, 0,
};
s16 D_800B0C28[] = {
    30, -22448, 7967, 48, 11, 43, 37, 64, 56, 48, 39, 2, 9, 64, 32, 64, 32, 64, 32, 35, 12, 32, 19, 16, 8, 16, 8,
    16, 8, 2, 4, 2, 1, 3, 12, 36, 4014, 4014, 3, 4,
};
s16 D_800B0BC8[] = {
    30, -14336, 13871, 48, 0, 43, 37, 40, 40, 40, 39, 1, 9, 128, 64, 196, 64, 128, 64, 35, 60, 142, 19, 64, 32, 64,
    64, 64, 32, 1, 5, 2, 3, 6, 12, 36, 4014, 4014, 24, 3686, 3686, 3686, 3, 31, 48, 3, 4, 0,
};
s16 D_800B0B78[] = {
    30, -14336, 13871, 48, 2, 43, 37, 32, 32, 32, 39, 1, 35, 40, 32, 19, 24, 12, 22, 20, 24, 12, 1, 5, 2, 3, 3, 12,
    36, 4014, 4014, 24, 3686, 3686, 3686, 3, 31, 48, 3, 4,
};
s16 D_800B0B28[] = {
    30, -14336, 13871, 48, 2, 43, 37, 22, 26, 36, 39, 2, 35, 26, 28, 19, 16, 8, 24, 18, 16, 8, 1, 5, 2, 2, 2, 12,
    36, 4014, 4014, 24, 3686, 3686, 3686, 3, 31, 48, 3, 4,
};
s16 D_800B0ABC[] = {
    9, 127, 64, 80, 100, 127, 64, 19, 2, 1, 8, 12, 2, 1, 30, 24600, 5911, 48, 7, 43, 37, 56, 0, 64, 38, 48, 16, 39,
    2, 1, 3, 35, 4, 3, 14, 2, 2, 31, 24, 3, 31, -72, 1, 3, 35, 2, 2, 14, 2, 2, 31, 24, 3, 4,
};
s16 D_800B0A30[] = {
    27, 10, 3, 19, 0, 0, 30, 40, 0, 0, 9, 32, 16, 0, 0, 32, 16, 30, 8320, 5895, 43, 48, 4, 37, 60, 72, 80, 39, 4,
    14, 3, 3, 33, 24, 50, 31, 8, 14, 3, 3, 33, 28, 60, 14, 2, 2, 33, 24, 80, 14, 3, 2, 33, 20, 28, 31, 8, 2, 4, 3,
    12, 23, 0, 3, 0, 3, 31, 8, 4, 0,
};
s16 D_800B09D4[] = {
    48, 2, 43, 37, 30, 35, 42, 30, 30840, 16191, 39, 1, 9, 96, 48, 32, 16, 96, 48, 35, 40, 40, 19, 4, 2, 10, 17, 4,
    2, 2, 4, 2, 2, 4, 4, 36, 4034, 4034, 12, 3, 24, 3276, 3276, 3276, 3, 4,
};
s16 D_800B0990[] = {
    19, 8, 4, 32, 8, 8, 4, 30, 24576, 5911, 48, 2, 43, 37, 40, 72, 90, 39, 4, 35, 2, 2, 2, 7, 13, 12, 23, 0, 2, 0,
    51, 3, 4, 0,
};
s16 D_800B0900[] = {
    48, 2, 30, 16408, 7959, 43, 37, 48, 56, 64, 39, 1, 34, 12, 30, 16, 30, 19, 4, 2, 27, 43, 4, 2, 9, 96, 48, 64,
    32, 96, 48, 2, 4, 7, 12, 23, 0, 2, 0, 3, 31, 24, 2, 5, 5, 12, 23, 0, 1, 0, 3, 31, 24, 39, 2, 1, 2, 1, 5, 12,
    23, 0, 2, 0, 36, 3932, 3932, 3, 31, 24, 3, 4,
};
s16 D_800B08B8[] = {
    10, 4, 26, 19, 24, 12, 30, 40, 24, 12, 30, 24576, 5911, 48, 2, 43, 37, 96, 96, 104, 39, 2, 35, 2, 3, 2, 16, 20,
    12, 23, 0, 3, 0, 51, 3, 4,
};
s16 D_800B0878[] = {
    19, 10, 5, 6, 10, 10, 5, 30, 24576, 5911, 48, 2, 43, 37, 40, 72, 90, 39, 4, 35, 2, 1, 2, 8, 5, 12, 23, 0, 1, 0,
    3, 4,
};
s16 D_800B0838[] = {
    30, 8368, 1807, 48, 2, 43, 37, 80, 92, 120, 39, 8, 35, 5, 6, 19, 7, 3, 5, 4, 7, 4, 1, 3, 14, 2, 1, 32, 8, 3, 4,
    0,
};
s16 D_800B0804[] = {
    43, 37, 0, 0, 0, 35, 6, 8, 48, 6, 19, 256, 128, 256, 128, 256, 128, 2, 20, 10, 52, 0, 12, 3, 4, 0,
};
s16 D_800B07D0[] = {
    43, 37, 0, 0, 0, 35, 3, 3, 48, 0, 19, 256, 128, 256, 128, 256, 128, 2, 10, 6, 52, 0, 12, 3, 4, 0,
};
s16 D_800B0788[] = {
    48, 2, 30, 64, 16191, 41, 37, 64, 64, 64, 39, 4, 35, 5, 5, 19, 80, 40, 80, 40, 80, 40, 2, 10, 10, 12, 24, 3686,
    3686, 3686, 23, 0, 1, 0, 3, 4,
};
s16 D_800B073C[] = {
    30, 128, 7967, 48, 2, 43, 37, 52, 52, 48, 39, 2, 35, 24, 12, 19, 12, 6, 8, 8, 12, 6, 2, 18, 10, 36, 3973, 3973,
    14, 1, 1, 24, 3276, 3686, 3276, 3, 4, 0,
};
s16 D_800B06E0_smokeDarkScript[] = {
    30, 30840, 16191, 48, 2, 44, 37, 40, 40, 40, 39, 2, 9, 64, 32, 64, 32, 64, 32, 35, 40, 40, 19, 8, 4, 10, 50, 8,
    4, 2, 4, 4, 2, 2, 3, 36, 3891, 3891, 12, 3, 24, 3891, 3276, 3891, 3, 4,
};
s16 D_800B068C_puffLargeScript[] = {
    30, 128, 7967, 48, 2, 43, 37, 52, 52, 48, 39, 3, 9, 128, 64, 128, 64, 128, 64, 35, 100, 100, 19, 80, 40, 80,
    40, 80, 40, 2, 8, 10, 36, 3686, 3686, 12, 24, 3686, 3686, 3686, 3, 4,
};
s16 D_800B0638_puffScript[] = {
    30, 128, 7967, 48, 2, 43, 37, 52, 52, 48, 39, 5, 9, 38, 24, 48, 24, 48, 24, 35, 46, 64, 19, 24, 12, 24, 12, 24,
    12, 2, 7, 5, 36, 3686, 3686, 12, 24, 3686, 3686, 3686, 3, 4,
};
s16 D_800B05F0_puffSmallScript[] = {
    30, 128, 7967, 48, 2, 43, 37, 52, 52, 48, 39, 5, 35, 24, 12, 19, 16, 8, 12, 12, 16, 8, 2, 6, 3, 36, 3809, 3809,
    12, 24, 3686, 3686, 3686, 3, 4, 0,
};
s16 D_800B059C[] = {
    30, 128, 7967, 48, 2, 45, 37, 80, 80, 80, 39, 4, 9, 20, 10, 20, 10, 20, 10, 35, 48, 26, 19, 32, 16, 32, 16, 32,
    16, 2, 9, 5, 36, 3891, 3891, 12, 24, 3686, 3686, 3686, 3, 4,
};
s16 D_800B0540[] = {
    30, 30840, 16191, 48, 0, 43, 37, 48, 48, 48, 39, 2, 9, 32, 16, 32, 16, 32, 16, 35, 50, 20, 19, 10, 5, 10, 5,
    10, 5, 2, 4, 3, 2, 2, 2, 36, 3891, 3891, 12, 3, 24, 3481, 3481, 3481, 3, 4,
};
// The fixed effect scripts by effect id, up to D_800B1908_effectComposites (entries 0, 1 and 50 are none).
s16 *D_800B183C_effectScripts[51] = {
    0, 0, D_800B0540, D_800B059C, D_800B05F0_puffSmallScript, D_800B0638_puffScript, D_800B068C_puffLargeScript, D_800B06E0_smokeDarkScript, D_800B073C, D_800B073C,
    D_800B0788, D_800B07D0, D_800B0804, D_800B0838, D_800B0878, D_800B08B8, D_800B0900, D_800B0990, D_800B09D4,
    D_800B0A30, D_800B0ABC, D_800B0B28, D_800B0B78, D_800B0BC8, D_800B0C28, D_800B0C78, D_800B0CD0, D_800B0D08,
    D_800B0D38, D_800B0D7C, D_800B0DBC, D_800B0E10, D_800B0E64, D_800B0EAC, D_800B0EF4, D_800B0F84, D_800B0FE4,
    D_800B1038, D_800B1080, D_800B10DC, D_800B1180, D_800B121C, D_800B1274, D_800B12BC, D_800B1318, D_800B1360,
    D_800B13BC, D_800B1404, D_800B1460, D_800B1500, 0,
};
s16 D_800B1808_flashMulticolourComposite[] = { 44, 0, 5, 0, 42, 0, 5, 0, 46, 0, 5, 0, 45, 0, 2, 0, 43, 0, 2, 0, 47, 0, 2, 0, 0, 0 };
s16 D_800B17E4[] = { 24, 24, 5, 4, 25, 24, 6, 6, 3, 24, 2, 3, 38, 24, 3, 1, 0, 0 };
s16 D_800B17C8[] = { 5, 0, 3, 2, 4, 0, 3, 2, 11, 0, 8, 0, 0, 0 };
s16 D_800B17AC[] = { 5, 0, 4, 3, 4, 0, 3, 2, 11, 0, 8, 0, 0, 0 };
s16 D_800B1788[] = { 48, 0, 8, 8, 5, 0, 2, 2, 4, 0, 2, 2, 3, 0, 2, 2, 0, 0 };
s16 D_800B1764_flashPinkComposite[] = { 46, 0, 20, 4, 47, 0, 6, 2, 5, 0, 5, 2, 11, 0, 6, 0, 0, 0 };
s16 D_800B1748_flashYellow2Composite[] = { 44, 0, 12, 4, 45, 0, 6, 2, 11, 0, 6, 0, 0, 0 };
s16 D_800B1734[] = { 33, 0, 7, 3, 3, 0, 3, 2, 0, 0 };
s16 D_800B1718_flashBlueComposite[] = { 42, 0, 12, 4, 43, 0, 6, 2, 11, 0, 6, 0, 0, 0 };
s16 D_800B1704[] = { 4, 0, 4, 0, 11, 0, 6, 0, 0, 0 };
s16 D_800B16F8[] = { 50, 0, 4, 1, 0, 0 };
s16 D_800B16E4[] = { 35, 0, 3, 2, 34, 0, 3, 2, 0, 0 };
s16 D_800B16D0[] = { 28, 0, 3, 4, 29, 0, 1, 0, 0, 0 };
s16 D_800B16A4[] = { 27, 0, 1, 0, 29, 0, 1, 0, 28, 0, 5, 6, 24, 0, 3, 1, 4, 0, 1, 1, 0, 0 };
s16 D_800B1698_rays2Composite[] = { 12, 0, 12, 4, 0, 0 };
s16 D_800B168C_raysComposite[] = { 11, 0, 12, 4, 0, 0 };
s16 D_800B1680_flashWhiteComposite[] = { 6, 0, 5, 3, 0, 0 };
s16 D_800B166C_starBurst2Composite[] = { 40, 16, 10, 3, 3, 0, 5, 0, 0, 0 };
s16 D_800B1650_starBurstComposite[] = { 40, 0, 14, 8, 38, -64, 10, 2, 3, 0, 8, 2, 0, 0 };
s16 D_800B1624_explosion2Composite[] = { 44, -20, 12, 4, 12, 30, 10, 4, 10, -20, 8, 2, 39, 0, 1, 0, 49, 0, 14, 0, 0, 0 };
s16 D_800B15E4_explosionComposite[] = {
    44, -20, 12, 4, 11, 30, 8, 2, 10, -20, 8, 2, 39, 0, 1, 0, 50, 0, 1, 1, 7, 50, 70, 5, 1, 2, 49, 0, 14, 0, 0, 0,
};
s16 D_800B15D0[] = { 13, 0, 1, 0, 14, 0, 1, 2, 0, 0 };
s16 D_800B15A4_splash2Composite[] = { 16, 70, 40, 8, 18, 30, 8, 0, 19, 60, 5, 0, 15, 0, 6, 0, 50, 0, 4, 1, 0, 0 };
s16 D_800B1580_splashComposite[] = { 16, 140, 50, 8, 19, 60, 8, 0, 15, 0, 12, 0, 50, 0, 4, 3, 0, 0 };
s16 D_800B155C_flashYellowComposite[] = { 44, 0, 20, 4, 45, 0, 6, 2, 5, 0, 4, 2, 11, 0, 6, 0, 0, 0 };
s16 *D_800B1908_effectComposites[] = {
    D_800B1580_splashComposite, D_800B15A4_splash2Composite, D_800B15E4_explosionComposite, D_800B1650_starBurstComposite, D_800B166C_starBurst2Composite, D_800B155C_flashYellowComposite, D_800B1680_flashWhiteComposite, D_800B15D0, D_800B168C_raysComposite,
    D_800B1698_rays2Composite, D_800B16A4, D_800B16D0, D_800B17E4, D_800B1624_explosion2Composite, 0, D_800B16E4, D_800B16F8, D_800B1704, D_800B1718_flashBlueComposite,
    D_800B1748_flashYellow2Composite, D_800B1764_flashPinkComposite, D_800B1788, D_800B17AC, D_800B17C8, D_800B1734, D_800B1808_flashMulticolourComposite,
};
// ---- Particle scripts, pools and debris -----------------------------------
char D_800A5CD0_strEffectIllegalCmd[] = "Type[%d] Illegal command...: ";
char D_800A5CF0_strFmtDSpace[] = "%d ";
char D_800A5CF4_strNewline[] = "\n";
char D_800A5CF8_strEffectLoopDepth[] = "*** type[%d] LoopDepth error!! (cmd: %d)\n";
u8 D_800B1F00_waterSurfaceRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16, 0, 10, 0, 0, 0, 85, 5, 172, 125, 40, 120, 23, 23, 60, 60, 60, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 0, 0,
    0, 14, 0, 11, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

// Data other files use too (declared in their headers), defined in the file that owns it.
u8 D_800B1C58_stripTextures[] = {
    172, 124, 124, 0, 192, 0, 47, 47, 108, 124, 28, 0, 0, 120, 39, 14, 236, 124, 28, 0, 0, 120, 39, 14,
};

// A particle's position (EffectPos, include/effect.h) copied as bytes.
typedef struct {
    u8 unk0;
    u8 unk1;
    u8 unk2;
    u8 unk3;
    u8 unk4;
    u8 unk5;
    u8 fade;                            // EffectPos.fade
    u8 unk7;
} EffectPosBytes;

// A particle as Effect_SpawnOne_8006968C fills it (EffectParticle, include/effect.h).
typedef struct {
    s8 type;                            // EffectParticle.type
    s8 mode;                            // EffectParticle.mode
    s8 unk2;
    s8 sp;                              // EffectParticle.sp
    s32 pc;                             // EffectParticle.pc
    u8 unk8[0xA];
    s8 w;                               // EffectParticle.w
    s8 h;                               // EffectParticle.h
    EffectPosBytes pos;                 // EffectParticle.pos
    u8 unk1C[6];
    s16 wait;                           // EffectParticle.wait
    u8 unk24[6];
    s16 tpage;                          // EffectParticle.tpage
    u8 unk2C[4];
    s32 color;                          // EffectParticle.color
} SpawnedParticle;

// A particle's projected screen position and depth in the scratchpad.
typedef struct {
    u16 sx;
    s16 sy;
    u32 otz;
} ProjectedXY;

// ProjectedXY's address, kept as a pointer or an integer.
typedef union { ProjectedXY *p; u32 i; } ProjectedXYPtr;

void Effects_Init_80069560(void) {
    s32 i;
    EffectParticle *p;

    i = 0x63;
    p = D_800B99C0_effects;
    do {
        p->type = 0;
        i--;
        p++;
    } while (i >= 0);

    D_800BAE10_effectNext = 0;
    Effects_ClearPools_8006AA10();
    Player_ResetEffects_8006B83C();
}

EffectParticle *Effect_Alloc_800695A8(void) {
    s32 i;

    for (i = 99; i >= 0; i--) {
        D_800BAE10_effectNext++;
        if (D_800BAE10_effectNext >= 100) {
            D_800BAE10_effectNext = 0;
        }

        if (D_800B99C0_effects[D_800BAE10_effectNext].type == 0) {
            return &D_800B99C0_effects[D_800BAE10_effectNext];
        }
    }

    for (i = 99; i >= 0; i--) {
        D_800BAE10_effectNext++;
        if (D_800BAE10_effectNext >= 100) {
            D_800BAE10_effectNext = 0;
        }

        if (D_800B99C0_effects[D_800BAE10_effectNext].noEvict == 0) {
            return &D_800B99C0_effects[D_800BAE10_effectNext];
        }
    }

    return &D_800B99C0_effects[0];
}

// Starts one particle script `id` (scripts[id], or scripts[id - 200] for id >= 200) at the given position in the slot Effect_Alloc_800695A8 returns (a free one, else the next one with noEvict clear, else slot 0).
void Effect_SpawnOne_8006968C(s32 id, EffectPosBytes *pos, s32 *scripts) {
    SpawnedParticle *p;

    p = (SpawnedParticle *)Effect_Alloc_800695A8();
    p->type = id;
#ifdef APE_NATIVE
    memset(&p->pos, 0, sizeof(p->pos));
    memcpy(&p->pos, pos, 6);
#else
    p->pos = *pos;
#endif

    if (id < 200) {
        p->pc = scripts[id];
    } else {
        p->pc = scripts[id - 200];
    }

    p->sp = -1;
    p->color = 0x2C000000;
    p->mode = EFFECT_PARTICLE_MOVING;
    p->wait = 0;
    p->w = 0;
    p->h = 0;
    p->pos.fade = 0;
    p->unk2 = 0;
    p->tpage = 0x7C;
}

// Effect ids < 0x100 start one particle (Effect_SpawnOne); ids >= 0x100 are composites from table (entry
// id - 0x100, or id - 0x1C8 from 0x1C8 up): a 0-terminated list of {cmd, height offset, args}. cmd 0x32 spawns
// ring templates (Effect_SpawnRings), 0x33 a glow (Effect_SpawnGlow), any other cmd starts particle cmd
// count + random extra times.
void Effect_SpawnFrom_8006974C(s32 id, Vec3s *pos, void *scripts, s16 **table) {
    Vec3s pt;
    s16 *p;
    u16 cmd;
    s32 count;
    s32 idx;
    s32 a;
    s32 b;
    s32 c;

    if (id < 0x100) {
#ifdef APE_NATIVE
        { EffectPosBytes epb = {0};
          memcpy(&epb, pos, 6);
          Effect_SpawnOne_8006968C(id, &epb, scripts);
        }
#else
        Effect_SpawnOne_8006968C(id, (EffectPosBytes *)pos, scripts);
#endif
        return;
    }

    if (id < 0x1C8) {
        p = table[id - 0x100];
    } else {
        p = table[id - 0x1C8];
    }

    cmd = *p++;
    while (cmd != 0) {
        pt.x = pos->x;
        pt.y = pos->y + *p;
        pt.z = pos->z;
        p++;

        switch (cmd) {
        default:
            count = *p++;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            count += ((D_800AE9D0_rand1 >> 8) * *p++) >> 8;
            while (count > 0) {
#ifdef APE_NATIVE
                { EffectPosBytes epb2 = {0};
                  memcpy(&epb2, &pt, 6);
                  Effect_SpawnOne_8006968C(cmd, &epb2, scripts);
                }
#else
                Effect_SpawnOne_8006968C(cmd, (EffectPosBytes *)&pt, scripts);
#endif
                count--;
            }
            break;
        case 0x32:
            idx = *p++;
            b = *p++;
            c = *p++;
            Effect_SpawnRings_800702E4((SVECTOR *)&pt, &D_800B1CB4_ringTemplates[idx], b, c, 0);
            break;
        case 0x33:
            a = *p++;
            b = *p++;
            c = *p++;
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&pt, a, b, c);
            break;
        }

        cmd = *p++;
    }
}

// Spawns effect `a` at position `b` with the default script tables D_800B183C_effectScripts / D_800B1908_effectComposites (311 call sites in 172 files).
void Effect_Spawn_80069918(s32 id, void *pos) {
    Effect_SpawnFrom_8006974C(id, pos, &D_800B183C_effectScripts, (s16 **)&D_800B1908_effectComposites);
}

void Effect_SpawnXYZ_80069944(int id, s16 x, s16 y, s16 z) {
    Vec3s local;
    local.x = x;
    local.y = y;
    local.z = z;
    Effect_SpawnFrom_8006974C(id, &local, &D_800B183C_effectScripts, (s16 **)&D_800B1908_effectComposites);
}

#define scr (sp.p)

void Effects_Draw_80069980(void) {
    #ifdef APE_NATIVE
    ProjectedXYPtr sp = { (ProjectedXY *)(uintptr_t)psx_scratchpad };
    #else
    ProjectedXYPtr sp = { (ProjectedXY *)0x1F800000 };
    #endif
    EffectParticle *e;
    PolyFT4Words *p;
    OtTag *ot;
    s32 i;
    u16 sx;
    s32 sy;
    s16 y;
    u32 w;
    s32 h;
    s16 x0;
    s16 y0;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    i = 99;
    e = D_800B99C0_effects;
    ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    p = (PolyFT4Words *)D_800EC410_game.prim;

    for (; i >= 0; i--, e++) {
        if (e->type == 0) {
            continue;
        }

        if (e->w == 0) {
            continue;
        }

        gte_ldv0(&e->pos);
        gte_rtps();
        gte_stsxy(scr);
        sx = scr->sx;
        sy = scr->sy;

        if ((u16)(sx + 0x20) >= 0x1C1) {
            continue;
        }

        y = sy;
        if (y < -0x20) {
            continue;
        }

        if (y > 0x120) {
            continue;
        }

        gte_stszotz(&scr->otz);

        if (scr->otz - 1 >= 0xFFF) {
            continue;
        }

        w = (e->w * 328) / scr->otz;
        h = (u32)(e->h * 23930880) / 92160 / scr->otz;
        y = 9;
        p->tag.len = y;
        p->c0 = e->color.w;
        x0 = sx - (w >> 1);
        y0 = sy - h / 2;
        p->xy0 = (y0 << 16) | (x0 & 0xFFFF);
        p->xy1 = (y0 << 16) | ((x0 + w) & 0xFFFF);
        p->xy2 = ((y0 + h) << 16) | (x0 & 0xFFFF);
        p->xy3 = ((y0 + h) << 16) | ((x0 + w) & 0xFFFF);
        p->uv0 = *(u32 *)&e->uv0;
        p->uv1 = *(u32 *)&e->uv1;
        p->uv2 = e->uv2.w;
        p->uv3 = e->uv3.w;
        p->tag.addr = ot[scr->otz].addr;
        ot[scr->otz].addr = PTOI(u32, p);
        p++;
    }

    D_800EC414_gamePrim = (u8 *)p;
}

#undef scr

#define RAND(n) ((u16)((((seed = seed * 5 + 1) & 0xFFFF) >> 8) * (n) >> 8))
#define RANDS(n) ((((seed = seed * 5 + 1) & 0xFFFF) >> 8) * (n) >> 8)

// Per-frame effects update (called by Game_InGame on non-exit frames, GalaxyMonkey's Play / HowTo and the cutscene players): anchors
// D_800B4E40_playerFootPoint / D_800B4E48_playerBodyPoint at Spike's position and 0x80 above, draws the particles
// (Effects_Draw_80069980), then steps each of the 100 particles in
// D_800B99C0_effects through its bytecode (waits, random waits, loops, ...). A
// bad opcode prints "Type[%d] Illegal command...", too-deep loops "*** type[%d]
// LoopDepth error!! (cmd: %d)".
void Effects_Update_80069C4C(void) {
    SVECTOR spawnPos;
    SVECTOR groundPos; // built and copied into spawnPos; later the copy of surfacePos the ring is spawned at
    SVECTOR surfacePos;
    SVECTOR stripPt0;
    SVECTOR stripPt1;
    u16 seed;
    s32 i;
    s32 run;
    s16 *pc;
    EffectParticle *p;
    s32 k;
    s32 a35;
    s32 a30;
    s32 a31;
    s32 a32;
    s32 a38;
    s32 a40;
    s32 a49;
    s32 t30;

    seed = D_800AE9D0_rand1;
    D_800B4E40_playerFootPoint.vx = D_800EC2A0_player.posX;
    D_800B4E40_playerFootPoint.vy = D_800EC2A0_player.posY;
    D_800B4E40_playerFootPoint.vz = D_800EC2A0_player.posZ;
    D_800B4E48_playerBodyPoint.vx = D_800EC2A0_player.posX;
    D_800B4E48_playerBodyPoint.vy = D_800EC2A0_player.posY - 0x80;
    D_800B4E48_playerBodyPoint.vz = D_800EC2A0_player.posZ;
    Effects_Draw_80069980();
    p = D_800B99C0_effects;
    for (i = 99; i >= 0; i--, p++) {
        if (p->type == 0) {
            continue;
        }

        run = 1;
        pc = p->pc;

        do {
            if (p->wait > 0) {
                p->wait--;
                break;
            }

            switch (*pc++) {
            default:
                printf(D_800A5CD0_strEffectIllegalCmd, p->type);

                for (k = -1; k < 5; k++) {
                    printf(D_800A5CF0_strFmtDSpace, pc[k]);
                }

                printf(D_800A5CF4_strNewline);
                run = 0;
                break;
            case 12:
                run = 0;
                p->mode = EFFECT_PARTICLE_MOVING;
                p->wait = 0;
                break;
            case 13:
                p->mode = EFFECT_PARTICLE_MOVING;
                p->wait = *pc++ - 1;
                run = 0;
                break;
            case 14:
                p->mode = EFFECT_PARTICLE_MOVING;
                p->wait = *pc++;
                p->wait += RAND(*pc++) + 0xFFFF;
                run = 0;
                break;
            case 10:
                p->mode = EFFECT_PARTICLE_STILL;
                p->wait = *pc++ - 1;
                run = 0;
                break;
            case 11:
                p->mode = EFFECT_PARTICLE_STILL;
                p->wait = *pc++;
                p->wait += RAND(*pc++) + 0xFFFF;
                run = 0;
                break;
            case 1:
                p->sp++;
                if (p->sp >= 2) {
                    printf(D_800A5CF8_strEffectLoopDepth, p->type, pc[-1]);
                }

                p->ret[p->sp] = pc + 1;
                p->cnt[p->sp] = *pc;
                pc++;
                break;
            case 2:
                p->sp++;
                if (p->sp >= 2) {
                    printf(D_800A5CF8_strEffectLoopDepth, p->type, pc[-1]);
                }

                p->ret[p->sp] = pc + 2;
                p->cnt[p->sp] = *pc;
                pc++;
                p->cnt[p->sp] += RAND(*pc++);
                break;
            case 3:
                if (p->cnt[p->sp] != 0) {
                    p->cnt[p->sp]--;
                }

                if (p->cnt[p->sp] == 0) {
                    p->sp--;
                } else {
                    pc = p->ret[p->sp];
                }
                break;
            case 8:
                p->pos.vx += *pc++;
                p->pos.vy += *pc++;
                p->pos.vz += *pc++;
                break;
            case 9:
                p->pos.vx += RAND(*pc++);
                p->pos.vx -= *pc++;
                p->pos.vy += RAND(*pc++);
                p->pos.vy -= *pc++;
                p->pos.vz += RAND(*pc++);
                p->pos.vz -= *pc++;
                break;
            case 16:
                p->vx = *pc++;
                break;
            case 17:
                p->vy = *pc++;
                break;
            case 15:
                p->vx = *pc++;
                p->vy = *pc++;
                p->vz = *pc++;
                break;
            case 18:
                p->vz = *pc++;
                break;
            case 20:
                p->vx = RAND(*pc++);
                p->vx -= *pc++;
                break;
            case 21:
                p->vy = RAND(*pc++);
                p->vy -= *pc++;
                break;
            case 19:
                p->vx = RAND(*pc++);
                p->vx -= *pc++;
                p->vy = RAND(*pc++);
                p->vy -= *pc++;
            case 22:
                p->vz = RAND(*pc++);
                p->vz -= *pc++;
                break;
            case 23:
                p->vx += *pc++;
                p->vy += *pc++;
                p->vz += *pc++;
                break;
            case 24:
                p->vx = p->vx * *pc++ >> 12;
                p->vy = p->vy * *pc++ >> 12;
                p->vz = p->vz * *pc++ >> 12;
                break;
            case 25:
                p->noEvict = 0;
                break;
            case 26:
                p->noEvict = 1;
                break;
            case 27:
                p->noEvict = 2;
                break;
            case 33:
                p->w = *pc;
                pc++;
                p->h = *pc;
                pc++;
                break;
            case 34:
                p->w = *pc;
                pc++;
                p->w += RAND(*pc++);
                p->h = *pc;
                pc++;
                p->h += RAND(*pc++);
                break;
            case 35:
                a35 = *(u8 *)pc;
                pc++;
                p->w = a35;
                a35 += RANDS(*pc++);
                p->w = a35;
                p->h = a35;
                break;
            case 36:
                p->w = p->w * *pc++ >> 12;
                p->h = p->h * *pc++ >> 12;
                break;
            case 30:
                t30 = (u16)*pc++;
                a30 = (u16)*pc++;
                p->uv1.w = t30 + (a30 & 0xFF00);
                p->uv0.w = t30;
                p->uv2.w = t30 + (a30 & 0xFF);
                p->uv3.w = t30 + a30;
                break;
            case 31:
                a31 = *(u8 *)pc;
                pc++;
                p->uv0.b[0] += a31;
                p->uv1.b[0] += a31;
                p->uv2.b[0] += a31;
                p->uv3.b[0] += a31;
                break;
            case 32:
                a32 = *(u8 *)pc;
                pc++;
                p->uv0.b[1] += a32;
                p->uv1.b[1] += a32;
                p->uv2.b[1] += a32;
                p->uv3.b[1] += a32;
                break;
            case 37:
                p->color.w &= 0xFF000000;
                p->color.w |= *pc++;
                p->color.w |= *pc++ << 8;
                p->color.w |= *pc++ << 16;
                break;
            case 38:
                p->color.w &= 0xFFFF00FF;
                a38 = *pc++;
                p->color.w |= (a38 + (u16)RAND(*pc++)) << 8;
                break;
            case 39:
                p->pos.fade = *pc;
                pc++;
                break;
            case 40:
                a40 = *(u8 *)pc;
                pc++;
                p->pos.fade = a40;
                p->pos.fade = a40 + RAND(*pc++);
                break;
            case 41:
                p->color.b[3] &= 0xFD;
                break;
            case 42:
                p->tpage = 0x1C;
                p->color.b[3] |= 2;
                break;
            case 43:
                p->tpage = 0x3C;
                p->color.b[3] |= 2;
                break;
            case 44:
                p->tpage = 0x5C;
                p->color.b[3] |= 2;
                break;
            case 45:
                p->tpage = 0x7C;
                p->color.b[3] |= 2;
                break;
            case 46:
                p->color.b[3] &= 0xFE;
                break;
            case 47:
                p->color.b[3] |= 1;
                break;
            case 48:
                p->clut = ((*pc++ + 0x1F0) << 6) | 0x2C;
                break;
            case 49:
                a49 = *pc++;
                a49 += (u16)RAND(*pc++);
                p->clut = ((a49 + 0x1F0) << 6) | 0x2C;
                break;
            case 51:
                if (D_800EC2A0_player.groundY < p->pos.vy) {
                    memset(&groundPos, 0, 8);
                    groundPos.vx = p->pos.vx;
                    groundPos.vy = D_800EC2A0_player.groundY;
                    groundPos.vz = p->pos.vz;
                    spawnPos = groundPos;
                    Effect_Spawn_80069918(0x107, &spawnPos);
                    run = 0;
                    p->type = 0;
                } else if (D_800B4E50_waterSurfaceY < p->pos.vy) {
                    D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
                    memset(&surfacePos, 0, 8);
                    run = 0;
                    surfacePos.vx = p->pos.vx;
                    surfacePos.vy = D_800B4E50_waterSurfaceY;
                    surfacePos.vz = p->pos.vz;
                    groundPos = surfacePos;
                    Effect_SpawnRings_800702E4(&groundPos, (RingEffect *)D_800B1F00_waterSurfaceRing, 1, 0, 0);
                    p->type = 0;
                }
                break;
            case 52:
                stripPt0 = *(SVECTOR *)&p->pos;
                stripPt1.vx = p->pos.vx + p->vx * 3;
                stripPt1.vy = p->pos.vy + p->vy * 3;
                stripPt1.vz = p->pos.vz + p->vz * 3;
                Effect_DrawStrip_8006F430(&stripPt0, 2, (struct TexInfo *)(D_800B1C58_stripTextures + *pc++ * 8), p->w);
                break;
            case 4:
                p->type = 0;
                run = 0;
                break;
            }
        } while (run);

        p->pc = pc;

        if (p->type == 0) {
            continue;
        }

        if (p->mode == EFFECT_PARTICLE_MOVING) {
            p->pos.vx += p->vx;
            p->pos.vy += p->vy;
            p->pos.vz += p->vz;
        }

        if (p->pos.fade > 0) {
            s32 r;
            s32 g;
            s32 b;
            r = p->color.b[0];
            g = p->color.b[1];
            b = p->color.b[2];
            r -= p->pos.fade;
            r = r < 0 ? 0 : (r > 0xFF ? 0xFF : r);
            g -= p->pos.fade;
            g = g < 0 ? 0 : (g > 0xFF ? 0xFF : g);
            b -= p->pos.fade;
            b = b < 0 ? 0 : (b > 0xFF ? 0xFF : b);
            p->color.w = (p->color.w & 0xFF000000) | (r | (g << 8) | (b << 16));
            p->color.b[0] = r;
            p->color.b[1] = g;
            p->color.b[2] = b;
        }
    }

    D_800AE9D0_rand1 = seed;
}

#undef RAND
#undef RANDS

// Resets the effect pools (Effect_ClearDebris_80071158, Effect_ClearRings_8006FEB4, Effect_ClearZigzags_80070BA8, DashHoop_ClearRingGlow_8006DB28, Effect_ClearGlows_8006EDAC, Effect_ClearStreaks_8006E08C). Called by Effects_Init_80069560 and GalaxyMonkey (Main and ResetRound).
void Effects_ClearPools_8006AA10(void) {
    Effect_ClearDebris_80071158();
    Effect_ClearRings_8006FEB4();
    Effect_ClearZigzags_80070BA8();
    DashHoop_ClearRingGlow_8006DB28();
    Effect_ClearGlows_8006EDAC();
    Effect_ClearStreaks_8006E08C();
}

// Updates and draws those pools each frame (Effect_UpdateDebris_800713D0, Effect_UpdateRings_8006FF48, Effect_UpdateZigzags_80070DF4, DashHoop_UpdateRingGlow_8006DB58, Effect_UpdateGlows_8006EE9C, Effect_UpdateStreaks_8006E220, Effect_UpdateChunks_800705C0, Capture_UpdateEffects_8006C734, Effect_UpdatePuffs_8006D608, Player_UpdateEffects_8006B860). Called by Game_InGame_8005BF90 (on non-exit frames), GalaxyMonkey's Play / HowTo and the cutscene players (Cutscene_PlayScene, Cutscene_PlayInGame).
void Effects_UpdatePools_8006AA58(void) {
    Effect_UpdateDebris_800713D0();
    Effect_UpdateRings_8006FF48();
    Effect_UpdateZigzags_80070DF4();
    DashHoop_UpdateRingGlow_8006DB58();
    Effect_UpdateGlows_8006EE9C();
    Effect_UpdateStreaks_8006E220();
    Effect_UpdateChunks_800705C0();
    Capture_UpdateEffects_8006C734();
    Effect_UpdatePuffs_8006D608();
    Player_UpdateEffects_8006B860();
}

// Break effect: 0x109 plus Effect_SpawnDebris_80071180, then by variant 0 effects 0x105/0x103 with SE 0x4B/0x5F, 1 SE 0x4D/0x5F, 2 SE 0xB9. Callers: Breakable_Update_800914CC (variants 1/2) and stage-overlay break mechanisms (Great Wall, Tranquil Temple, Dark Ruins, Frozen Ocean incl. its SpinBar, Specter Land room 47; all variant 1); no caller passes variant 0.
void Effect_Break_8006AAC0(void *pos, s32 model, s32 variant) {
    Effect_Spawn_80069918(EFFECT_RAYS_2, pos);
    Effect_SpawnDebris_80071180(pos, model);

    switch (variant) {
    case 0:
    default:
        Effect_Spawn_80069918(EFFECT_FLASH_YELLOW, pos);
        Effect_Spawn_80069918(EFFECT_STAR_BURST, pos);
        Sound_PlaySE_800878D0(0x4B);
        Sound_PlaySE_800878D0(0x5F);
        break;
    case 1:
        Sound_PlaySE_800878D0(0x4D);
        Sound_PlaySE_800878D0(0x5F);
        break;
    case 2:
        Sound_PlaySE_800878D0(0xB9);
        break;
    }
}

// Effects 0x105 and 0x108 0x80 above Spike's position (y grows down), offset by his dir / 12.
// Only caller Mechanism_Room12BreakableUpdate_8013E208 (Cryptic Relics).
void Effect_SpawnAtPlayer_8006AB70(void) {
    SVECTOR pos;
    SVECTOR v;

    memset(&v, 0, 8);
    v.vx = D_800EC2A0_player.posX + (D_800EC2A0_player.dir.vx / 12);
    v.vy = D_800EC2A0_player.posY - 0x80;
    v.vz = D_800EC2A0_player.posZ + (D_800EC2A0_player.dir.vz / 12);
    pos = v;
    Effect_Spawn_80069918(EFFECT_FLASH_YELLOW, &pos);
    Effect_Spawn_80069918(EFFECT_RAYS, &pos);
}
