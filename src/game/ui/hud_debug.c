// hud_debug.c: an empty stub and an unused debug bar, 0x8005E030-0x8005E114, EmptyStub .. Hud_DebugBar in
// address order. One of the developers' original files, recovered from the link layout: nop padding closes
// the text on both sides (2 words after Unused_GetGame8104, 3 before Hud_Draw at 0x8005E120); no data of its
// own. The file name is ours, from Hud_DebugBar; no string names it.
#include "ctx.h"
#include "game.h"
#include "libgpu.h"
#include "hud.h"

// A TILE primitive (Hud_DebugBar fills it at the game's primitive pointer): libgpu.h's TILE.

// Empty. Player_Draw calls it with (1, 0xFFFFFF), Zako_Update and Unused_CallEmptyStub_8005C9AC also call it.
void EmptyStub_8005E030(s32 unused0, s32 unused1) {
}

// Debug bar at y 0xE6, 4 px tall, width = the argument; blue under 200, yellow under 400, red above. Nothing in the game calls it (no call or pointer in any image); redirecting Countdown_Draw's call to it drew the bar in the running game.
void Hud_DebugBar_8005E038(s32 width) {
    TILE *p;
    u32 *ot;

    p = (TILE *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    setlen(p, 3);
    p->code = GPU_CODE_TILE;
    p->y0 = 0xE6;
    p->h = 4;
    p->r0 = 0;
    p->g0 = 0;
    p->b0 = 0;
    p->x0 = 0;
    p->w = width;

    if (width < 200) {
        p->b0 = 255;
    } else if (width < 400) {
        p->r0 = 255;
        p->g0 = 255;
    } else {
        p->r0 = 255;
    }

    p->tag = (p->tag & 0xFF000000) | (*ot & 0x00FFFFFF);
    *ot = (*ot & 0xFF000000) | (PTOI(u32, p)& 0x00FFFFFF);
    p++;
    D_800EC414_gamePrim = p;
}
