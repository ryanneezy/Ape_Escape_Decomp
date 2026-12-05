// credits.c: the credits (modes 0x1D/0x1E), 0x80136000-0x80137824, Credits_Main_80136000 ..
// Credits_DrawMesh_801376EC in address order (11 functions). One of the developers' original files, recovered from
// the link layout: it opens the overlay, at its load address; it runs to the end of the overlay's code, where the
// data begins. Every object starts 16-aligned here, so only 2 of its function starts could
// begin an object unseen (16-aligned, no padding before them); none of them shows anything either way, so it is one
// file as far as the layout shows. The file name is ours: no string in the overlay names a source file. It builds in
// 3 parts, because no single setting of this build reproduces the whole file: most of it with GCC
// 2.8.1 -O2 -G0 and gas; Credits_Update_80136730, Credits_UpdateParticles_80136E7C,
// Credits_UpdateMeshColours_8013748C: GCC 2.8.1 -O2 -G0 -mhard-float with gas; Credits_Main_80136000: GCC 2.8.1 -O2
// -G0 -mhard-float with maspsx.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#include "ctx.h"
#include "game.h"
#include "libgpu.h"
#include "ottag.h"
#include "sound.h"
#include "cd.h"
#include "pad.h"
#include "mem.h"
#include "libetc.h"
#include "libgte.h"
#include "debug.h"

#define RAND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

#define RND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

#define mesh_setaddr(p, a) (((P_TAG_DRAWMESH *)(p))->addr = PTOI(u32, a))

#define mesh_getaddr(p) ((u32)((P_TAG_DRAWMESH *)(p))->addr)

#define mesh_addPrim(ot, p) (mesh_setaddr(p, mesh_getaddr(ot)), mesh_setaddr(ot, p))

typedef struct {
    u32 addr:24;
    u32 len:8;
    u32 mode;
    u32 code;
    u32 xy;
    u32 uv;
    u32 wh;
} TextPrim;

// The credits state's phase, from the code: Credits_Init_80136590 writes CREDITS_PHASE_SCROLL; Credits_Update_80136730
// writes CREDITS_PHASE_ENDING when its draw of the staff text reaches the text's end above y 0x99, and its one test is
// "== CREDITS_PHASE_ENDING" (any other value scrolls on). Not seen at work.
#define CREDITS_PHASE_ENDING 1          // the scroll stops; endTimer counts: 0x21C starts the fade, 0x258 fades the
                                        // BGM, 0x30D ends the overlay
#define CREDITS_PHASE_SCROLL 2          // the text scrolls up one pixel per update

typedef struct {
    u8 phase;                           // CREDITS_PHASE_*
    s16 scroll;                         // text scroll: the first line is drawn at y 0xF0 - scroll; +1 per frame until
                                        // CREDITS_PHASE_ENDING
    s32 unk4;
    s32 pictureTimer;                   // frames until the next picture: reloaded 0x26C (the pictures cross-fade every 0x26C frames), 0x3C at init, 0x249F00 after the last
    s32 unkC;
    s32 pictureFade;                    // cross-fade counter: 0x10 when a picture changes, counted down to 0; sets the sprite brightness
    s32 nextPicture;                    // index of the next picture for Credits_LoadPicture_80136494 (0-5), +1 after each; 6 starts the last fade, 7 = done
    s32 pictureSlot;                    // VRAM slot 0/1 of the picture shown: toggled before each load, passed as LoadPicture slot, indexes D_80137988_pictureTpages / D_8013798C_pictureCluts
    s32 endTimer;                       // frames since CREDITS_PHASE_ENDING: 0x21C starts fadeOut, 0x258 fades the BGM,
                                        // 0x30D ends the overlay
    s32 fadeOut;                        // screen fade to black: 0x3C at endTimer 0x21C, counted down to 1; a subtractive full-screen tile of 0xFF - fadeOut*4
} Struct801380C0;

typedef struct {
    u32 addr:24;
    u32 len:8;
    u32 code;
    u32 xy;
    u32 wh;
} TilePrim;

typedef struct {
    u8 phase;                           // CREDITS_PHASE_*
    u8 pad1;
    u16 scroll;                         // text scroll: the first line is drawn at y 0xF0 - scroll; +1 per frame until
                                        // CREDITS_PHASE_ENDING
    s32 unk4;
    s32 pictureTimer;                   // frames until the next picture: reloaded 0x26C (the pictures cross-fade every 0x26C frames), 0x3C at init, 0x249F00 after the last
    s32 padC;
    s32 pictureFade;                    // cross-fade counter: 0x10 when a picture changes, counted down to 0; sets the sprite brightness
    s32 nextPicture;                    // index of the next picture for Credits_LoadPicture_80136494 (0-5), +1 after each; 6 starts the last fade, 7 = done
    s32 pictureSlot;                    // VRAM slot 0/1 of the picture shown: toggled before each load, passed as LoadPicture slot, indexes D_80137988_pictureTpages / D_8013798C_pictureCluts
    s32 endTimer;                       // frames since CREDITS_PHASE_ENDING: 0x21C starts fadeOut, 0x258 fades the BGM,
                                        // 0x30D ends the overlay
    s32 fadeOut;                        // screen fade to black: 0x3C at endTimer 0x21C, counted down to 1; a subtractive full-screen tile of 0xFF - fadeOut*4
} Credits;

typedef struct Unk801380E8 {
    u8 unk0[4];
    u8 active;                          // 0 = free particle slot
    u8 unk5[7];
} Unk801380E8;

typedef struct {
    u32 addr:24;
    u32 len:8;
    u32 rgbc;
    u32 xy0;
    u32 uvc0;
    u32 xy1;
    u32 uvt1;
    u32 xy2;
    u16 uv2;
    u16 pad2;
    u32 xy3;
    u16 uv3;
    u16 pad3;
} FT4;

typedef struct {
    s16 x;
    s16 y;
    u8 active;
    u8 size;
    s8 dx;
    s8 dy;
    u8 bright;
    u8 pad[3];
} Particle;

typedef struct {
    s16 x;
    s16 y;
    s32 rgb;                            // vertex colour word (Credits_UpdateMeshColours_8013748C)
} Foo;

typedef struct Cell {
    s32 xy;                             // packed screen x/y (Credits_InitMesh_80137374)
    union {
        u32 w;
        u8 b[4];
    } col;
} Cell;

typedef struct {
    unsigned int addr : 24;
    unsigned char len;
} P_TAG_DRAWMESH;

typedef struct {
    u32 xy;
    u32 rgb;
} MESH_POINT;

void Credits_Init_80136590(void);
s32 Credits_Update_80136730(void);
void Credits_ClearParticles_80136E58(void);
void Credits_UpdateParticles_80136E7C(void);
void Credits_InitMesh_80137374(void);
void Credits_DrawMesh_801376EC(void);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
RECT D_80137830_clearRect = { 0, 0, 384, 512 };
LoadEntry D_80137840_loadListEnd1[] = {
    { 76, 2, 0x80146000 }, { 74, 1, 0x80155000 }, { 75, 0, 0x80155000 }, { 0, -1, 0 },
};
LoadEntry D_80137860_loadListEnd2[] = {
    { 78, 2, 0x80146000 }, { 74, 1, 0x80155000 }, { 77, 0, 0x80155000 }, { 0, -1, 0 },
};
u16 D_80137980_lineCluts[] = { 24, 88, 152, 216 };
u8 D_80137880_glyphWidths[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 12, 13, 14, 10, 10,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 15, 9, 11, 13, 11, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 14,
    14, 12, 15, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 12, 11, 13, 15, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 13, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 13, 15, 15, 15, 13, 13, 15, 15, 15, 15, 15, 15,
    13, 15, 15, 15, 15, 15, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 11, 11, 15, 15, 15, 13, 13, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 5, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 12, 12, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 13, 13, 13, 13, 13, 9, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 13, 13, 13, 13, 5,
};
extern Credits D_801380C0_creditsState;
RECT D_80137838_vramClearRect = { 448, 0, 256, 128 };
extern u8 D_80137990_staffText[];
u16 D_80137988_pictureTpages[] = { 167, 169 };
u16 D_8013798C_pictureCluts[] = { 0x3F9C, 0x3FDC };
extern Particle D_801380E8_particles[];
u16 D_801380B0_particleCluts[] = { 0, 0x7C2C, 0x7CAC, 0x7DAC, 0x7E6C, 0x7EAC, 0x7EEC, 0x7DAC };
extern Cell *D_80138568_mesh;

s32 Credits_Main_80136000(void) {
    RECT rect;
    s32 idx;
    s32 i;
    DrawBuffer *p;

    rect = D_80137830_clearRect;
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);

    if (D_800EC410_game.gameMode == GAME_MODE_CREDITS_END1) {
        Load_StartList_80011194(D_80137840_loadListEnd1);
    } else {
        Load_StartList_80011194(D_80137860_loadListEnd2);
    }
    while (Load_Poll_800116C0() == 0) {
        Cd_Manage_800125B8();
        VSync(2);
    }

    Sound_StopSEResetVolume_80086248();

    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    // i = 0 / i = 1 and &db[i], not &db[0] / &db[1]: the constant index changes the code; needed for the byte match
    i = 0;
    p = &D_800EC410_game.db[i];
    p->draw.r0 = 0;
    p->draw.g0 = 0;
    p->draw.b0 = 0;
    i = 1;
    p = &D_800EC410_game.db[i];
    p->draw.r0 = 0;
    p->draw.g0 = 0;
    p->draw.b0 = 0;
    D_800EC410_game.bufIdx = 0;
    D_800EC410_game.debugText |= 2;
    Credits_Init_80136590();
    Credits_ClearParticles_80136E58();
    Credits_InitMesh_80137374();

    while (1) {
        Pad_Update_80013254(0);
        Gfx_SwapBuffers_8005DF78();
        DebugText_Reset_8008C470();

// TextPrim fields as Credits_Update_80136730 uses them:
//   +0x0 (addr)
//   +0x3 (len)
        if (Credits_Update_80136730() != 0) {
            break;
        }

        DrawSync(0);
        VSync(2);
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);

    if (D_800EC410_game.gameMode == GAME_MODE_CREDITS_END1) {
        D_800EC410_game.gameMode = GAME_MODE_CUTSCENE;
        D_800EC410_game.cutscene = CUTSCENE_END2;
    } else {
        D_800EC410_game.gameMode = GAME_MODE_CUTSCENE;
        D_800EC410_game.cutscene = CUTSCENE_END3;
    }

    return 0;
}

u8 *Credits_DrawLine_8013626C(u8 *str, s32 x, s16 ypos, s32 flags) {
    s32 y;
    TextPrim *p;
    OtTag *ot;
    u32 semi;
    s32 fade;
    s32 v;
    u32 c;
    u32 c2;
    s32 vis, top, bot;
    s32 cr, len, inv;

    semi = 0;
    fade = 1;

    if (flags & 8) {
        semi = 0x2000000;
        fade = 0;
    }

    flags &= 3;
    cr = 0xD;
    vis = (u16)(ypos + 0x20) <= 0x140;
    y = ypos;
    top = y < 0x10;
    bot = y < 0xE0;
    inv = 0x100 - y;
    len = 5;
    {
        OtTagBuf *b = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        ot = (OtTag *)((fade << 2) + PTOI(u32, b->ot));
    }

    p = (TextPrim *)D_800EC410_game.prim;
    // the exits are gotos: break (or a while condition) lets the loop's invariant setup move
    // above the first test; needed for the byte match
    for (;;) {
        c = *str;
        if (c == 0) {
            goto done;
        }

        if (c == cr) {
            str++;
            goto done;
        }

        if (vis) {
            v = 0x80;

            if (top) {
                v = y * 4;
                semi = 0x2000000;
            }

            if (!bot) {
                v = inv * 4;
            }

            if (fade == 0) {
                v = 0x10;
            }

            v = v < 0 ? 0 : (v > 0xFF ? 0xFF : v);
            p->mode = _get_mode(0, 1, getTPage(0, 1, 384, 0));
            c2 = (v << 16) | (v << 8) | v | 0x64000000;
            p->code = semi | c2;
            p->xy = (y << 16) | (x & 0xFFFF);
            setlen(p, len);
            p->wh = 0x100010;
            p->uv = ((c >> 4) << 12) | ((c & 0xF) << 4) | (D_80137980_lineCluts[flags] << 16);
            addPrim(ot, p);
            p++;
            x += D_80137880_glyphWidths[c];
        }

        str++;
    }
done:
    D_800EC410_game.prim = p;
    return str;
}

void Credits_LoadPicture_80136494(s32 index, s32 slot) {
    RECT rect;
    u32 *p;

    p = (u32 *)PSX_RAM_PTR(0x80155000);

    if (index != 0) {
        do {
            p += 2;
            p += p[0] >> 2;
            index--;
            p += p[0] >> 2;
        } while (index != 0);
    }

    p += 2;
    rect = *(RECT *)(p + 1);         // the block's VRAM rectangle, after its length word
    rect.x = 0x1C0;
    rect.y = slot + 0xFE;
    LoadImage(&rect, p + 3);
    p += p[0] >> 2;
    rect = *(RECT *)(p + 1);         // the block's VRAM rectangle, after its length word
    rect.x = (slot << 7) + 0x1C0;
    rect.y = 0;
    LoadImage(&rect, p + 3);
}

void Credits_Init_80136590(void) {
    RECT rect;

    (&D_801380C0_creditsState)->phase = CREDITS_PHASE_SCROLL;
    D_801380C0_creditsState.unk4 = 0;
    D_801380C0_creditsState.pictureTimer = 0x3C;
    D_801380C0_creditsState.padC = 0;
    D_801380C0_creditsState.scroll = 0;
    D_801380C0_creditsState.pictureFade = 0;
    D_801380C0_creditsState.nextPicture = 0;
    D_801380C0_creditsState.pictureSlot = 0;
    D_801380C0_creditsState.endTimer = 0;
    D_801380C0_creditsState.fadeOut = 0;
    rect = D_80137838_vramClearRect;
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
}

// TextPrim fields as Credits_DrawSonyCaption_80136624 uses them:
//   +0x0 (addr)
//   +0x3 (len)
void Credits_DrawSonyCaption_80136624(s32 y) {
    TextPrim *p;
    u32 *ot;

    p = (TextPrim *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    setlen(p, 5);
    p->mode = _get_mode(0, 1, getTPage(0, 0, 448, 0));
    p->code = 0x65000000;
    p->xy = (y << 16) | 0x20;
    p->wh = 0x180100;
    p->uv = 0x3E9CC800;
    addPrim(&ot[2], p);
    p++;

    setlen(p, 5);
    p->mode = _get_mode(0, 1, getTPage(0, 0, 512, 0));
    p->code = 0x65000000;
    p->xy = (y << 16) | 0x120;
    p->wh = 0x180040;
    p->uv = 0x3E9CC800;
    addPrim(&ot[2], p);
    p++;

    D_800EC410_game.prim = p;
}

// Text bytes: a-z = 0x1A-0x5B (row = high nibble, column = low nibble - 0xA), 0xEF space, 0x0D line gap, 1 heading, 2 subheading, 3 the "Sony Computer Entertainment Inc." caption sprite (Credits_DrawSonyCaption), 0 end.
s32 Credits_Update_80136730(void) {
    u8 *s;
    s16 y;
    s32 kind;
    u8 *start;
    s32 n;
    TextPrim *p;
    u32 *ot;
    s32 fade;
    s32 slot;
    s32 c;
    s32 x;
    s32 m;
    u32 shade;

    Credits_UpdateParticles_80136E7C();
    Credits_DrawMesh_801376EC();
    s = D_80137990_staffText;
    y = 0xF0 - D_801380C0_creditsState.scroll;

    while (1) {
        if (*s == 0) {
            if (y < 0x99) {
                D_801380C0_creditsState.phase = CREDITS_PHASE_ENDING;
            }
            break;
        }

        if (*s == 0xD) {
            y += 4;
            s++;
            continue;
        }

        kind = 0;

        if (*s == 1) {
            y += 0x10;
            kind = 1;
            s += kind;
        }

        if (*s == 2) {
            y += 8;
            kind = 2;
            s++;
        }

        if (*s == 3) {
            Credits_DrawSonyCaption_80136624(y);
            s++;
            continue;
        }

        start = s;
        x = 0x10;
        s = Credits_DrawLine_8013626C(start, x, y, kind);

        if (kind != 0) {
            n = 6;

            if (kind == 1) {
                n = 8;
            }

            for (; n > 0; n--) {
                Credits_DrawLine_8013626C(start, x + (((RAND() >> 8) * 5) >> 8) - 2, (y + (((RAND() >> 8) * 5) >> 8) - 2), kind | 8);
            }
        }

        y += 0x18;
        if (y >= 0x121) {
            break;
        }
    }

    if (--D_801380C0_creditsState.pictureTimer == 0) {
        D_801380C0_creditsState.pictureTimer = 0x26C;

        if (D_801380C0_creditsState.nextPicture == 6) {
            D_801380C0_creditsState.pictureFade = 0x10;
            D_801380C0_creditsState.pictureTimer = 0x249F00;
            D_801380C0_creditsState.nextPicture = 7;
        } else if (D_801380C0_creditsState.nextPicture < 6) {
            D_801380C0_creditsState.pictureSlot ^= 1;
            Credits_LoadPicture_80136494(D_801380C0_creditsState.nextPicture, D_801380C0_creditsState.pictureSlot);
            D_801380C0_creditsState.pictureFade = 0x10;
            D_801380C0_creditsState.nextPicture++;
        }
    }

    if (D_801380C0_creditsState.pictureFade != 0) {
        D_801380C0_creditsState.pictureFade--;
    }

    p = (TextPrim *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    slot = D_801380C0_creditsState.pictureSlot;
    fade = D_801380C0_creditsState.pictureFade;
    if (fade != 0 && D_801380C0_creditsState.nextPicture == 7) {
        c = fade << 2;
        setlen(p, 5);
        p->mode = _get_mode(0, 1, D_80137988_pictureTpages[slot]);
        p->code = (c << 16) | (c << 8) | c | 0x66000000;
        p->xy = 0x7000B0;
        p->wh = 0x8000C0;
        p->uv = D_8013798C_pictureCluts[slot] << 16;
        addPrim(&ot[2], p);
        p++;
    } else if (fade == 0) {
        if ((u32)(D_801380C0_creditsState.nextPicture - 1) < 6) {
            setlen(p, 5);
            p->mode = _get_mode(0, 1, D_80137988_pictureTpages[slot]);
            p->code = 0x65000000;
            p->xy = 0x7000B0;
            p->wh = 0x8000C0;
            p->uv = D_8013798C_pictureCluts[slot] << 16;
            addPrim(&ot[2], p);
            p++;
        }
    } else {
        shade = (fade << 3) ^ 0x7F;
        m = 2;

        if (D_801380C0_creditsState.nextPicture == 1) {
            m = 1;
        }
        while (m > 0) {
            s32 k = slot << 1;
            slot ^= 1;
            setlen(p, 5);
            p->mode = _get_mode(0, 1, *(u16 *)((u8 *)D_80137988_pictureTpages + k));
            p->code = (shade << 16) | (shade << 8) | shade | 0x66000000;
            shade ^= 0x7F;
            p->xy = 0x7000B0;
            p->wh = 0x8000C0;
            m--;
            p->uv = *(u16 *)((u8 *)D_8013798C_pictureCluts + k) << 16;
            addPrim(&ot[2], p);
            p++;
        }

        setlen(p, 3);
        ((TilePrim *)p)->xy = 0x7000B0;
        ((TilePrim *)p)->wh = 0x8000C0;
        ((TilePrim *)p)->code = 0x61000000;
        addPrim(&ot[2], p);
        p = (TextPrim *)((TilePrim *)p + 1);
    }

    D_800EC410_game.prim = p;

    if (D_801380C0_creditsState.phase == CREDITS_PHASE_ENDING) {
        if (++D_801380C0_creditsState.endTimer >= 0x30D) {
            return 1;
        }

        if (D_801380C0_creditsState.endTimer == 0x258) {
            Sound_FadeOutBGM_800876E4();
        }

        if (D_801380C0_creditsState.endTimer == 0x21C) {
            D_801380C0_creditsState.fadeOut = 0x3C;
        }

        if (D_801380C0_creditsState.fadeOut != 0) {
            TilePrim *q;
            u32 *o;
            s32 v;

            if (D_801380C0_creditsState.fadeOut >= 2) {
                D_801380C0_creditsState.fadeOut--;
            }

            q = (TilePrim *)D_800EC410_game.prim;
            v = 0xFF - D_801380C0_creditsState.fadeOut * 4;
            o = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
            setlen(q, 3);
            q->code = (v << 16) | (v << 8) | v | 0x62000000;
            q->xy = 0;
            q->wh = 0x1000180;
            addPrim(&o[1], q);
            q++;
            setDrawTPage(q, 0, 1, getTPage(0, 2, 0, 0));
            addPrim(&o[1], q);
            q = (TilePrim *)((DR_TPAGE *)q + 1);
            D_800EC410_game.prim = q;
        }

        return 0;
    }

    D_801380C0_creditsState.unk4++;
    D_801380C0_creditsState.scroll++;
    return 0;
}

void Credits_ClearParticles_80136E58(void) {
    s32 i;
    Unk801380E8 *p;

    i = 0x5F;
    p = ((Unk801380E8 *)&D_801380E8_particles);
    do {
        p->active = 0;
        i--;
        p++;
    } while (i >= 0);
}

void Credits_UpdateParticles_80136E7C(void) {
    s32 i;
    s32 j;
    s32 cy;
    s16 cx;
    OtTagBuf *b2;
    Particle *p;
    FT4 *prim;
    OtTagBuf *b;
    s16 w;
    s16 h;
    s32 t;

    for (i = 0x5F, p = D_801380E8_particles; i >= 0; i--, p++) {
        if (p->active == 0) {
            if ((RND() >> 8) & 3) {
                continue;
            }

            p->active = (RND() >> 8) & 7;
            p->x = ((RND() >> 7) & 0x1FE) + 0x40;
            p->y = -0x40;
            p->dx = 0xFF - ((RND() >> 8) & 7);
            p->dy = ((RND() >> 8) & 0xF) + 2;
            p->size = ((RND() >> 8) & 0x3F) + 4;
            p->bright = ((RND() >> 8) & 0x1F) + 8;
        }

        p->x += p->dx;
        p->y += p->dy;
        if (p->x < -0x20 - p->size || p->y >= 0x121) {
            p->active = 0;
        }
    }

    i = 0x5F;
    p = D_801380E8_particles;
    prim = (FT4 *)D_800EC410_game.prim;
    b = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    do {
        if (p->active != 0) {
            w = p->size;
            h = (u32)((p->size * 285) << 8) / 92160;
            setlen(prim, 9);
            prim->rgbc = (p->bright << 16) | (p->bright << 8) | p->bright | 0x2E000000;
            prim->xy0 = (p->y << 16) | (p->x & 0xFFFF);
            prim->xy1 = (p->y << 16) | ((p->x + w) & 0xFFFF);
            prim->xy2 = ((p->y + h) << 16) | (p->x & 0xFFFF);
            prim->xy3 = ((p->y + h) << 16) | ((p->x + w) & 0xFFFF);
            prim->uvc0 = D_801380B0_particleCluts[p->active] << 16;
            prim->uvt1 = 0x3B003F;
            prim->uv2 = 0x3F00;
            prim->uv3 = 0x3F3F;
            addPrim(&b->ot[0xFF0], prim);
            prim++;
        }

        i--;
        p++;
    } while (i >= 0);

    D_800EC410_game.prim = prim;

    if (D_800EC410_game.gameMode == GAME_MODE_CREDITS_END2) {
        t = D_800EC410_game.frame & 0x1F;
        if (t >= 0x10) {
            t = 0x1F - t;
        }

        t = t / 2 + 0x40;
        cy = 0x80;
        h = (u32)((t * 285) << 8) / 92160;
        j = D_800EC410_game.bufIdx;
        setlen(prim, 9);
        prim->rgbc = 0x2F000000;
        prim->uvc0 = 0x7E2D80C0;
        prim->uvt1 = 0x7B80FF;
        prim->uv2 = 0xBFC0;
        prim->uv3 = 0xBFFF;
        cx = 0x60;
        prim->xy0 = ((cy - h) << 16) | ((cx - (s16)t) & 0xFFFF);
        prim->xy1 = ((cy - h) << 16) | (((s16)t + cx) & 0xFFFF);
        prim->xy2 = ((h + cy) << 16) | ((cx - (s16)t) & 0xFFFF);
        prim->xy3 = ((h + cy) << 16) | (((s16)t + cx) & 0xFFFF);
        b2 = (OtTagBuf *)D_800EC410_game.db[j].ot;
        addPrim(&b2->ot[0xFF0], prim);
        D_800EC410_game.prim = prim + 1;
    }
}

void Credits_InitMesh_80137374(void) {
    Foo *p;
    s32 i;
    s32 j;
    s32 base;
    s32 ang;
    s32 r;

    (* &D_80138568_mesh) = (Cell *)Mem_Smalloc_8008C17C(0x600);
    p = (*(Foo **)&D_80138568_mesh);
    base = 0;
    i = 0;
    do {
        j = 0;
        ang = base;
        do {
            r = (i * i * 300) / 144;
            p->x = ((rcos(ang) * r) >> 12) + 0xC0;
            p->y = ((rsin(ang) * r) >> 12) + 0x78;
            p->rgb = 0;
            ang += 0x100;
            j++;
            p++;
        } while (j < 16);

        i++;
        base += 0x80;
    } while (i < 12);
}

void Credits_UpdateMeshColours_8013748C(void) {
    Cell *p;
    Cell *c;
    Cell *l;
    Cell *r;
    s32 i;
    s32 x;
    s32 v;
    s32 f;

    i = 12;
    p = D_80138568_mesh + 0xB0;
    f = D_800EC410_game.gameMode == GAME_MODE_CREDITS_END2;
    do {
        x = 0;
        do {
            r = (x == 15) ? p - 15 : p + 1;
            l = (x == 0) ? p + 15 : p - 1;

            if (!f) {
                p->col.b[0] = ((r - 16)->col.b[0] + (l - 16)->col.b[0] + ((p - 16)->col.b[0] * 2)) >> 2;
                p->col.b[1] = ((r - 16)->col.b[1] + (l - 16)->col.b[1] + ((p - 16)->col.b[1] * 2)) >> 2;
                p->col.b[2] = ((r - 16)->col.b[2] + (l - 16)->col.b[2] + ((p - 16)->col.b[2] * 2)) >> 2;
            } else {
                p->col.b[0] = ((r - 16)->col.b[0] + (l - 16)->col.b[0] + ((p - 16)->col.b[0] * 2)) >> 4;
                p->col.b[1] = ((r - 16)->col.b[1] + (l - 16)->col.b[1] + ((p - 16)->col.b[1] * 2)) >> 3;
                p->col.b[2] = ((r - 16)->col.b[2] + (l - 16)->col.b[2] + ((p - 16)->col.b[2] * 2)) >> 2;
            }

            p++;
            x++;
        } while (x < 16);

        i--;
        p -= 32;
    } while (i >= 2);

    p = D_80138568_mesh;
    c = p + 15;
    i = 15;
    do {
        c->col.w = 0;
        i--;
        c--;
    } while (i >= 0);

    if (D_800EC410_game.frame & 0xFF) {
        v = D_800EC410_game.frame << 5;

        for (i = 0; i < 16; i++) {
            p[i].col.w += (((rsin(v + (i << 8)) + 0x1000) >> 6) & 0xFF) << 8;
        }

        v = (D_800EC410_game.frame << 5) + 0x555;

        for (i = 0; i < 16; i++) {
            p[i].col.w += ((rsin(v + (i << 8)) + 0x1000) >> 6) & 0xFF;
        }

        v = (D_800EC410_game.frame << 5) + 0xAAA;

        for (i = 0; i < 16; i++) {
            p[i].col.w += ((((rsin(v + (i << 8)) + 0x1000) >> 6) & 0xFF) << 16);
        }
    }
}

void Credits_DrawMesh_801376EC(void) {
    POLY_G4 *poly;
    MESH_POINT *src;
    MESH_POINT *next;
    u32 *ot;
    s32 i;
    s32 j;

    poly = (POLY_G4 *)D_800EC410_game.prim;
    src = (*(MESH_POINT **)&D_80138568_mesh);
    ot = D_800EC410_game.ot + 0xFFF;
    Credits_UpdateMeshColours_8013748C();

    i = 0;

    do {
        j = 0;
        do {
            next = (j == 15) ? src - 15 : src + 1;

            *(u32 *)&poly->r0 = src->rgb;
            *(u32 *)&poly->r1 = next->rgb;
            *(u32 *)&poly->r2 = src[16].rgb;
            *(u32 *)&poly->r3 = next[16].rgb;
            setlen(poly, 8);
            poly->code = GPU_CODE_POLY_G4;
            *(u32 *)&poly->x0 = src->xy;
            *(u32 *)&poly->x1 = next->xy;
            *(u32 *)&poly->x2 = src[16].xy;
            *(u32 *)&poly->x3 = next[16].xy;

            mesh_addPrim(ot, poly);
            poly++;
            src++;
            j++;
        } while (j < 16);

        i++;
    } while (i < 11);

    D_800EC414_gamePrim = poly;
}
