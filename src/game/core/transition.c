// transition.c: the screen transition between rooms and stages (the per-frame update that runs the fade or
// the wipe and then the requested Game_Transition, the fade, the spiral wipe), 0x80079B70-0x8007A1D4,
// Transition_Update .. Transition_SwapAndWipe in address order. One of the developers' original files,
// recovered from the link layout: nop padding closes the text on both sides (2 words after
// Collision_ShapeFilter, 3 before Gadget_StopSounds at 0x8007A1E0); its rodata (the clear rectangle
// D_800A5FB0_transitionUpdateClearRect) starts on a 16-byte boundary after 12 bytes of padding and ends in 4
// bytes of padding before 0x800A5FD0. The file name is ours, from the Transition_
// prefix; no string names it.
#include "ctx.h"
#include "cd.h"
#include "game.h"
#include "tag24.h"
#include "libgpu.h"                     // RECT (ClearImage)
#include "sound.h"
#include "libetc.h"
#include "libgte.h"
#include "card.h"
#include "hud.h"
#include "camera.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
RECT D_800A5FB0_transitionUpdateClearRect = { 0, 0, 384, 512 };

// A POLY_F4 (one wedge of the wipe).
typedef struct {
    u8 tag[3], len;
    u32 color;
    s16 x0, y0;
    s16 x1, y1;
    s16 x2, y2;
    s16 x3, y3;
} PolyF4;

void Transition_DrawFade_80079ED8(void);
s32 Transition_DrawWipe_80079F2C(void);

static inline void addp1(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

s32 Transition_Update_80079B70(void) {
    RECT v;
    u8 m;

    v = D_800A5FB0_transitionUpdateClearRect;

    switch (D_800EC410_game.transitionKind) {
    case TRANSITION_KIND_NONE:
        break;
    case TRANSITION_KIND_FADE_IN:
        m = D_800EC410_game.transitionReq.b;
        if (m != TRANSITION_STAGE_ENTER && m != 13 && m != TRANSITION_DOOR_ENTERED) {
            D_800EC410_game.transitionKind = TRANSITION_KIND_NONE;
            break;
        }

        Transition_DrawFade_80079ED8();

        if (--D_800EC410_game.transitionTimer > 0) {
            return 0;
        }

        D_800EC410_game.transitionTimer = 0;
        D_800EC410_game.transitionKind = TRANSITION_KIND_NONE;

        switch (D_800EC410_game.transitionReq.b) {
        case TRANSITION_STAGE_ENTER:
            if (Stage_IsTimed_80097758() == 0 && D_800EC410_game.stage != STAGE_ATTRACT_DEMO) {
                Game_Transition_8005D130(TRANSITION_ARRIVAL, D_800EC410_game.room, D_800EC410_game.entrance);
            } else {
                Game_Transition_8005D130(TRANSITION_STAGE_START, D_800EC410_game.room, D_800EC410_game.entrance);
            }
            break;
        case 13:
            Game_Transition_8005D130(TRANSITION_PLAYING, D_800EC410_game.room, D_800EC410_game.entrance);
            Hud_ShowLivesPanel_800956E0(0, 0);
            Hud_ShowMonkeyPanel_80095324(0);
            Hud_ShowCookies_8005E45C(0);
            return 0;
        default:
            Game_Transition_8005D130(TRANSITION_PLAYING, D_800EC410_game.room, D_800EC410_game.entrance);
            break;
        }
        break;
    case TRANSITION_KIND_WIPE_IN:
        Transition_DrawWipe_80079F2C();

        if (--D_800EC410_game.transitionTimer > 0) {
            return 0;
        }

        D_800EC410_game.transitionTimer = 0;
        D_800EC410_game.transitionKind = TRANSITION_KIND_NONE;
        Game_Transition_8005D130(TRANSITION_PLAYING, D_800EC410_game.room, D_800EC410_game.entrance);
        break;
    case TRANSITION_KIND_FADE_OUT:
        Transition_DrawFade_80079ED8();

        if (++D_800EC410_game.transitionTimer < 48) {
            return 0;
        }

        D_800EC410_game.transitionKind = TRANSITION_KIND_NONE;
        D_800EC410_game.transitionTimer = 0;
        ClearImage(&v, 0, 0, 0);
        DrawSync(0);
        return -1;
    case TRANSITION_KIND_FADE_OUT_RESPAWN:
        Transition_DrawFade_80079ED8();

        if (++D_800EC410_game.transitionTimer < 48) {
            return 0;
        }

        D_800EC410_game.transitionKind = TRANSITION_KIND_NONE;
        D_800EC410_game.transitionTimer = 0;
        Sound_StopAndUnload_800870A8(SOUND_UNLOAD_NONE);
        ClearImage(&v, 0, 0, 0);
        DrawSync(0);

        while (D_800E3950_cd.state != CD_STATE_IDLE) {
            D_800EC410_game.frame++;
            Cd_Manage_800125B8();
            VSync(2);
        }

        Load_ReadCurrent_80011208();

        while (Load_Poll_800116C0() >= 0) {
            Cd_Manage_800125B8();
            VSync(2);
        }

        Game_Transition_8005D130(0xD, D_800EC410_game.room, D_800EC410_game.entrance);
        break;
    }

    return 0;
}

void Transition_DrawFade_80079ED8(void) {
    Screen_Darken_800469B0((D_800EC410_game.transitionTimer * 255) / 48);
}

s32 Transition_DrawWipe_80079F2C(void) {
    PolyF4 *p;
    s32 a;
    s32 s;
    s32 c;
    s32 r;
    s32 j;
    s32 b;
    s32 ns;
    s32 nc;
    s32 nr;
    u32 *ot;

    p = (PolyF4 *)D_800EC410_game.prim;

    if (D_800EC410_game.transitionTimer >= 25) {
        D_800EC410_game.transitionTimer = 24;
    }

    a = 0x2000 - (D_800EC410_game.transitionTimer << 13) / 24;
    s = rsin(a);
    c = rcos(a) * 320 / 384;
    r = a * 384 / 8192;

    for (j = 0x80; j <= 0x1000; j += 0x80) {
        b = a - j;
        ns = rsin(b);
        nc = rcos(b) * 320 / 384;

        if (b < 0) {
            nr = 0;
        } else {
            nr = b * 384 / 8192;
            if (nr > 256) {
                nr = 256;
            }
        }

        p->len = 5;
        p->color = 0;
        setcode(p, GPU_CODE_POLY_F4);
        p->x0 = (s >> 4) + 0xC0;
        p->y0 = (c >> 4) + 0x80;
        p->x1 = (ns >> 4) + 0xC0;
        p->y1 = (nc >> 4) + 0x80;
        p->x2 = ((s * r) >> 12) + 0xC0;
        p->y2 = ((c * r) >> 12) + 0x80;
        p->x3 = ((ns * nr) >> 12) + 0xC0;
        p->y3 = ((nc * nr) >> 12) + 0x80;
        ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].otTerm;
        addp1(ot, p);
        p++;
        s = ns;
        c = nc;
        r = nr;
    }

    D_800EC414_gamePrim = p;
    return 0;
}

// Gfx_SwapBuffers_8005DF78 then Transition_DrawWipe; Game_UpdateExit_8005D8C0 draws it every frame of exit reason 6.
void Transition_SwapAndWipe_8007A1AC(void) {
    s32 pad[2];
    Gfx_SwapBuffers_8005DF78();
    Transition_DrawWipe_80079F2C();
}
