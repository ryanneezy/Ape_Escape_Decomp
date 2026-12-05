// cutscene_split.c: the split-screen command, 0x8013A020-0x8013A4CC, Cutscene_CmdSetSplitSpeed_8013A020 ..
// Cutscene_CmdSplitScreen_8013A038 in address order (2 functions). One of the developers' original files, recovered
// from the link layout: 1 nop word of padding after Cutscene_PrimListSpan_80139FEC end the object before it; 1 nop
// word pad it out to a 16-byte boundary, ending the object. None of its other function
// starts is 16-aligned, and every object starts 16-aligned here, so nothing inside can begin another object. The
// file name is ours: no string in the overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2
// -G0 with gas.
#include "ctx.h"
#include "game.h"
#include "libgpu.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 D_8013C5F0_splitSpeed = 0;
s16 D_8013C5F2_splitOffset = 0;

typedef struct Struct8013A020Arg {
    u8 unk0[4];
    u8 speed;                           // packet data byte 0: split speed
} Struct8013A020Arg;

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

void Cutscene_CmdSetSplitSpeed_8013A020(Struct8013A020Arg *cmd) {
    u8 speed = cmd->speed;

    D_8013C5F2_splitOffset = 0;
    D_8013C5F0_splitSpeed = speed;
}

void Cutscene_CmdSplitScreen_8013A038(void) {
    RECT *r;
    SPRT *s;
    POLY_FT4 *p;
    s32 tp;
    s32 code;

    D_8013C5F2_splitOffset += D_8013C5F0_splitSpeed;
    if (D_8013C5F2_splitOffset > 0xC0) {
        D_8013C5F2_splitOffset = D_8013C5F0_splitSpeed;
    }

    s = (SPRT *)D_800EC410_game.prim;
    r = (RECT *)&D_800EC410_game.db[D_800EC410_game.bufIdx].disp;
    setlen(s, 4);
    s->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    s->x0 = 0;
    s->y0 = 0;
    s->w = 0xC0 - D_8013C5F2_splitOffset;
    s->h = 0x100;
    s->u0 = D_8013C5F0_splitSpeed;
    s->v0 = 0;
    addp(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0], s);
    // each packet advances the cursor by sizeof() counted in words, so by 4 x the packet's size (0x50 for a SPRT,
    // 0xA0 for a POLY_FT4): both steps in this file are exactly that, and the rest of the space goes unused
    D_800EC410_game.prim = (u32 *)D_800EC410_game.prim + sizeof(SPRT);
    p = (POLY_FT4 *)D_800EC410_game.prim;
    setlen(p, 9);
    p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    p->x0 = 0xC0 - D_8013C5F2_splitOffset;
    p->y0 = 0x5D;
    p->x1 = 0xD0 - D_8013C5F2_splitOffset;
    p->y1 = 0x67;
    p->x2 = 0xC0 - D_8013C5F2_splitOffset;
    p->y2 = 0xA3;
    p->x3 = 0xD0 - D_8013C5F2_splitOffset;
    p->y3 = 0x99;
    p->u0 = D_8013C5F0_splitSpeed - (D_8013C5F2_splitOffset + 0x40);
    p->v0 = 0x5D;
    p->u1 = D_8013C5F0_splitSpeed - (D_8013C5F2_splitOffset + 0x30);
    p->v1 = 0x67;
    p->u2 = D_8013C5F0_splitSpeed - (D_8013C5F2_splitOffset + 0x40);
    p->v2 = 0xA3;
    p->u3 = D_8013C5F0_splitSpeed - (D_8013C5F2_splitOffset + 0x30);
    p->v3 = 0x99;
    p->tpage = GetTPage(2, 0, 0, r->y);
    addp(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0], p);
    D_800EC410_game.prim = (u32 *)D_800EC410_game.prim + sizeof(POLY_FT4);
    s = (SPRT *)D_800EC410_game.prim;
    setlen(s, 4);
    s->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    s->x0 = D_8013C5F2_splitOffset + 0xD0;
    s->y0 = 0;
    s->u0 = (D_8013C5F2_splitOffset + 0x10) - D_8013C5F0_splitSpeed;
    s->w = 0xB0;
    s->v0 = 0;
    s->h = 0x100;
    addp(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0], s);
    D_800EC410_game.prim = (u32 *)D_800EC410_game.prim + sizeof(SPRT);
    p = (POLY_FT4 *)D_800EC410_game.prim;
    setlen(p, 9);
    p->code = code;
    p->x0 = D_8013C5F2_splitOffset + 0xC0;
    p->y0 = 0;
    p->x1 = D_8013C5F2_splitOffset + 0xD0;
    p->y1 = 0;
    p->x2 = D_8013C5F2_splitOffset + 0xC0;
    p->y2 = 0x5D;
    p->x3 = D_8013C5F2_splitOffset + 0xD0;
    p->y3 = 0x67;
    p->u0 = D_8013C5F2_splitOffset - D_8013C5F0_splitSpeed;
    p->v0 = 0;
    p->u1 = D_8013C5F2_splitOffset - D_8013C5F0_splitSpeed + 0x10;
    p->v1 = 0;
    p->u2 = D_8013C5F2_splitOffset - D_8013C5F0_splitSpeed;
    p->v2 = 0x5D;
    p->u3 = D_8013C5F2_splitOffset - D_8013C5F0_splitSpeed + 0x10;
    p->v3 = 0x67;
    tp = GetTPage(2, 0, 0xC0, r->y);
    p->tpage = tp;
    addp(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0], p);
    D_800EC410_game.prim = (u32 *)D_800EC410_game.prim + sizeof(POLY_FT4);
    p = (POLY_FT4 *)D_800EC410_game.prim;
    setlen(p, 9);
    p->code = code;
    p->x0 = D_8013C5F2_splitOffset + 0xC0;
    p->y0 = 0xA3;
    p->x1 = D_8013C5F2_splitOffset + 0xD0;
    p->y1 = 0x99;
    p->x2 = D_8013C5F2_splitOffset + 0xC0;
    p->y2 = 0x100;
    p->x3 = D_8013C5F2_splitOffset + 0xD0;
    p->y3 = 0x100;
    p->u0 = D_8013C5F2_splitOffset - D_8013C5F0_splitSpeed;
    p->v0 = 0xA3;
    p->u1 = D_8013C5F2_splitOffset - D_8013C5F0_splitSpeed + 0x10;
    p->v1 = 0x99;
    p->u2 = D_8013C5F2_splitOffset - D_8013C5F0_splitSpeed;
    p->v2 = 0;
    p->u3 = D_8013C5F2_splitOffset - D_8013C5F0_splitSpeed + 0x10;
    p->v3 = 0;
    p->tpage = tp;
    addp(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0], p);
    D_800EC410_game.prim = (u32 *)D_800EC410_game.prim + sizeof(POLY_FT4);
}
