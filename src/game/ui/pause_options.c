// pause_options.c: the pause menu's OPTIONS page (vibration, stereo / mono, the music and SFX volumes,
// default settings) and its helpers, 0x80082E10-0x80083538, Pause_OptionsInit .. Pause_DrawVolumeBar in
// address order. One of the developers' original files, recovered from the link layout: nop padding closes
// the text on both sides (2 words after Pause_HubStatusScreen, 2 before Items_SpawnRoom at 0x80083540); its
// rodata (the jump table jtbl_800A6220) ends in 12 bytes of padding before 0x800A6240, and its data
// (D_800B2900_optionsIconUVs ..) and bss (D_800BF050_pauseOptions) are its own. The
// file name is ours, from the Pause_Options functions; no string names it. It builds in two parts: Str_Nth
// only reproduces under GCC 2.7.2 -G8 with MASPSX, the rest under the 2.8.1 default
// (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Sound_SetStereo_80087D3C
#include "ctx.h"
#include "tag24.h"
#include "libgpu.h"
#include "game.h"
#include "pad.h"
#include "sound.h"
#include "hud.h"

// Declared as taking stereo as s32 (the definition takes s16): the shipped code in this file needs it.
s32 Sound_SetStereo_80087D3C(s32 stereo);

// A SPRT primitive.
typedef struct {
    u8 tag[3], len;
    u8 r, g, b, code;
    s16 x, y;
    u32 uvclut;
    s16 w, h;
} Sprt;

// A SPRT_16 primitive (code 0x7D: a 16 x 16 sprite, no size words).
typedef struct {
    u8 tag[3], len;
    u8 r, g, b, code;
    s16 x, y;
    u32 uvclut;
} Sprt16;

// The draw-mode primitive is libgpu.h's DR_TPAGE.

// The options page D_800BF050_pauseOptions: the cursor row and the two volumes it edits.
typedef struct {
    s32 sel;
    s32 seVol;                          // SFX volume (SoundState.seVol), 0..0x7F
    s32 bgmVol;                         // music volume (SoundState.bgmVol), 0..0x7F
} OptionsMenu;

// A POLY_G4 primitive.
typedef struct {
    u8 tag[3], len;
    u32 rgb0;
    s16 x0, y0;
    u32 rgb1;
    s16 x1, y1;
    u32 rgb2;
    s16 x2, y2;
    u32 rgb3;
    s16 x3, y3;
} PolyG4;

unsigned char *Str_Nth_800833CC(unsigned char *s, int n);
void Pause_DrawVolumeBar_800833FC(s32 x, s32 y, s32 n);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
OptionsMenu D_800BF050_pauseOptions;
u32 D_800B2918_optionsCursorUV = 0x7DEBA0A0;
u32 D_800B2900_optionsIconUVs[] = { 0x7D2BB0F0, 0x7D6BA0C0, 0x7DABA0D0, 0x7CEBA0F0, 0x7CABC0A0, 0x7C6B50F0 };
u8 D_800B2924_optionsStrings[] = {
    37, 56, 49, 65, 48, 67, 56, 62, 61, 0, 34, 62, 68, 61, 51, 0, 28, 68, 66, 56, 50, 0, 34, 21, 39, 0, 19, 52, 53,
    48, 68, 59, 67, 255, 34, 52, 67, 67, 56, 61, 54, 66, 0, 30, 61, 0, 30, 53, 53, 0, 34, 67, 52, 65, 52, 62, 0,
    28, 62, 61, 62, 0,
};
u32 D_800B291C_volumeBarUVs[] = { 0x7F6BC0C0, 0x7F6BC0D0 };

static inline void addp5(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    DR_TPAGE *tpage;
    PolyG4 *polyG4;
    Sprt *sprt;
    Sprt16 *sprt16;
} PacketCursor;

void Pause_OptionsInit_80082E10(void) {
    D_800BF050_pauseOptions.sel = 0;
    Sound_GetVolume_8008658C((struct VolumeOut *)&D_800BF050_pauseOptions.seVol);
}

// Pause OPTIONS page (Vibration, Sound Stereo/Mono, Music, SFX, Default
// Settings). Returns -1 when the player backs out.
s32 Pause_OptionsScreen_80082E3C(void) {
    s32 sel = D_800BF050_pauseOptions.sel;
    u32 *ot = D_800EC410_game.ot;
    PacketCursor p;
    u32 t;
    s32 i;
    u32 btn;
    s32 v;
    u8 *tbl;
    s32 clamped;

    Pause_DrawWindow_80081FAC(0x1E, 0x1E, 0x130, 0xB0);
    p.b = (u8 *)D_800EC410_game.prim;
    p.sprt->len = 4;
    p.sprt->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    t = (D_800EC410_game.frame >> 2) % 3;

    if (sel < 5) {
        p.sprt->x = 0x1C;
        p.sprt->y = sel * 26 - (t - 0x1C);
    } else {
        p.sprt->x = 0xDC;
        p.sprt->y = 0x9E - t;
    }

    p.sprt->uvclut = D_800B2918_optionsCursorUV;
    p.sprt->w = 0x20;
    p.sprt->h = 0x20;
    addPrim24(ot, p.b);
    p.sprt++;

    for (i = 0; i < 5; i++) {
        p.sprt16->len = 3;
        p.sprt16->code = (GPU_CODE_SPRT_16 | GPU_CODE_SHADE_TEX);
        p.sprt16->x = 0x34;
        p.sprt16->y = 0x34 + i * 26;
        p.sprt16->uvclut = D_800B2900_optionsIconUVs[i];
        addPrim24(ot, p.b);
        p.sprt16++;
    }

    D_800EC410_game.prim = p.b;
    Pause_DrawVolumeBar_800833FC(0xA8, 0x68, D_800BF050_pauseOptions.bgmVol);
    Pause_DrawVolumeBar_800833FC(0xA8, 0x82, D_800BF050_pauseOptions.seVol);
    p.b = (u8 *)D_800EC410_game.prim;
    setDrawTPage(p.tpage, 0, 1, getTPage(0, 1, 640, 256));
    addPrim24(ot, p.b);
    p.tpage++;
    D_800EC410_game.prim = p.b;

    for (i = 0; i < 5; i++) {
        Font_DrawString_8008231C(Str_Nth_800833CC(D_800B2924_optionsStrings, i), 0x54, 0x34 + i * 26, 2);
    }

    tbl = D_800B2924_optionsStrings;
    Font_DrawString_8008231C(Str_Nth_800833CC(tbl, 5), 0xB8, 0x34, 1);
    Font_DrawString_8008231C(Str_Nth_800833CC(tbl, 6), 0xF4, 0x34, 1);
    Pause_DrawCursor_800821B0(D_800EC410_game.vibration ? 0xC8 : 0x104, 0x34, 0x40);
    Font_DrawString_8008231C(Str_Nth_800833CC(tbl, 7), 0xB4, 0x4E, 1);
    Font_DrawString_8008231C(Str_Nth_800833CC(tbl, 8), 0x104, 0x4E, 1);
    Pause_DrawCursor_800821B0(D_800EC410_game.stereo ? 0xD4 : 0x124, 0x4E, 0x58);
    Font_DrawString_8008231C(Str_Nth_800833CC(tbl, 9), 0x104, 0xB6, 0);
    Text_SetPos_8008DE90(0xE4, 0xB6);
    Text_Print_8008DEA8(Str_Nth_800833CC(tbl, 0xB));
    btn = D_800E53E0_pad.held & D_800E53E0_pad.changed;

    switch (sel) {
    case 0:
        if (btn & (PAD_FACE | PAD_RIGHT | PAD_LEFT)) {
            D_800EC410_game.vibration ^= 1;
            Sound_PlaySE_800878D0(3);
        }
        break;
    case 1:
        if (btn & (PAD_FACE | PAD_RIGHT | PAD_LEFT)) {
            D_800EC410_game.stereo ^= 1;
            Sound_SetStereo_80087D3C(D_800EC410_game.stereo);
            Sound_PlaySE_800878D0(3);
        }
        break;
    case 2:
        v = D_800BF050_pauseOptions.bgmVol;

        if (btn & PAD_RIGHT) {
            v += 8;
        }

        if (btn & PAD_LEFT) {
            v -= 8;
        }

        if (btn & (PAD_RIGHT | PAD_LEFT)) {
            Sound_PlaySE_800878D0(0x10);
        }

        if (v >= 0) {
            if (v < 0x80) {
                clamped = v;
            } else {
                clamped = 0x7F;
            }
        } else {
            clamped = 0;
        }

        v = clamped;
        D_800BF050_pauseOptions.bgmVol = v;
        Sound_SetVolume_800863BC(D_800BF050_pauseOptions.seVol, v);
        break;
    case 3:
        v = D_800BF050_pauseOptions.seVol;

        if (btn & PAD_RIGHT) {
            v += 8;
        }

        if (btn & PAD_LEFT) {
            v -= 8;
        }

        if (btn & (PAD_RIGHT | PAD_LEFT)) {
            Sound_PlaySE_800878D0(0x10);
        }

        if (v >= 0) {
            if (v < 0x80) {
                clamped = v;
            } else {
                clamped = 0x7F;
            }
        } else {
            clamped = 0;
        }

        v = clamped;
        D_800BF050_pauseOptions.seVol = v;
        Sound_SetVolume_800863BC(v, D_800BF050_pauseOptions.bgmVol);
        break;
    case 4:
        if (btn & PAD_FACE) {
            Sound_ResetVolume_80086500(1);
            Sound_GetVolume_8008658C((struct VolumeOut *)&D_800BF050_pauseOptions.seVol);
            D_800EC410_game.vibration = 1;
            D_800EC410_game.stereo = 1;
            Sound_SetStereo_80087D3C(1);
            Sound_PlaySE_800878D0(3);
        }
        break;
    }

    if (btn & PAD_UP) {
        sel--;
        Sound_PlaySE_800878D0(0);
    }

    if (btn & PAD_DOWN) {
        Sound_PlaySE_800878D0(0);
        sel++;
    }

    sel = (sel + 5) % 5;

    if (btn & PAD_START) {
        Sound_PlaySE_800878D0(1);
        return -1;
    }

    D_800BF050_pauseOptions.sel = sel;
    Pause_DrawLabels_80081DE8();
    return 0;
}

unsigned char *Str_Nth_800833CC(unsigned char *s, int n) {
    int count = 0;

    if (n <= 0) {
        return s;
    }

    do {
        if (*s == 0) {
            count++;
        }

        s++;
    } while (count < n);

    return s;
}

void Pause_DrawVolumeBar_800833FC(s32 x, s32 y, s32 n) {
    PacketCursor p;
    u32 *ot = D_800EC410_game.ot;
    s32 i;
    s32 ty;
    s32 t;
    s32 c0;
    u32 *uv = D_800B291C_volumeBarUVs;

    p.b = (u8 *)D_800EC410_game.prim;
    p.sprt16->len = 3;
    p.sprt16->code = (GPU_CODE_SPRT_16 | GPU_CODE_SHADE_TEX);
    p.sprt16->uvclut = uv[0];
    p.sprt16->x = x - 8;
    p.sprt16->y = y;
    addp5(ot, p.b);
    p.sprt16++;
    p.sprt16->len = 3;
    p.sprt16->code = (GPU_CODE_SPRT_16 | GPU_CODE_SHADE_TEX);
    p.sprt16->uvclut = uv[1];

    p.sprt16->x = x + 0x86;
    p.sprt16->y = y;
    addp5(ot, p.b);
    p.sprt16++;
    x += 6;

    for (i = 0; i < n; i += 8) {
        t = y + 16;
        c0 = 0xFFFF - (i << 9);
        ty = (i >> 3) - 15;
        ty = y - ty;
        p.polyG4->rgb1 = 0xFFFF - ((i + 7) << 9);
        p.polyG4->rgb3 = 0xFFFF - ((i + 7) << 9);
        p.polyG4->x0 = x;
        p.polyG4->y0 = ty;
        p.polyG4->x2 = x;
        p.polyG4->y2 = t;
        p.polyG4->rgb0 = c0;
        p.polyG4->rgb2 = 0xFFFF - (i << 9);
        p.polyG4->x1 = x + 7;
        p.polyG4->y1 = ty;
        p.polyG4->x3 = x + 7;
        p.polyG4->y3 = t;
        p.polyG4->len = 8;
        p.b[7] = 0x38;
        addp5(ot, p.b);
        p.polyG4++;
        x += 8;
    }

    D_800EC414_gamePrim = p.b;
}
