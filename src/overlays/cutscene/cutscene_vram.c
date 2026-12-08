// cutscene_vram.c: the cutscene's model draw and the saved VRAM rectangles, 0x8013BA20-0x8013BF60,
// Cutscene_DrawModel_8013BA20 .. Cutscene_FadeSavedVramRects_8013BD8C in address order (6 functions). One of the
// developers' original files, recovered from the link layout: 3 nop words of padding after
// Cutscene_SetPrimFlags_8013B940 end the object before it; it runs to the end of the overlay's code, where the data
// begins. Every object starts 16-aligned here, so only 1 of its function starts could begin
// an object unseen (16-aligned, no padding before it); it shows nothing either way, so it is one file as far as the
// layout shows. The file name is ours: no string in the overlay names a source file. One setting builds the whole
// file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Model_EmitPrims_800180D8
#define DECLARES_SetDrawMove
#define DECLARES_SetDrawStp
#include "ctx.h"
#include "roomgrid.h"
#include "cutscene.h"
#include "tag24.h"
#include "game.h"
#include "libgpu.h"
#include "roommodel.h"

// Declared as taking p as void * (the definition takes union ModelPrims): the shipped code in this file needs it.
void Model_EmitPrims_800180D8(void *ot, void *p, void *verts);

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawMove(DR_MOVE *p, RECT *rect, int x, int
// y)): the shipped code in this file needs it.
extern void SetDrawMove(u8 *, RECT *, s32, s32);

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawStp(DR_STP *p, int pbw)): the shipped code
// in this file needs it.
extern void SetDrawStp(u8 *, s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_8013C850_savedVramRectCount;
RECT D_8013C820_savedVramRects[] = {
    { 384, 256, 64, 256 }, { 640, 256, 64, 256 }, { 896, 0, 64, 256 }, { 960, 0, 64, 256 }, { 896, 256, 64, 256 },
    { 960, 256, 64, 256 },
};
RECT D_8013C810_vramStripRect = { 0, 0, 64, 256 };

typedef struct UnkBA20Arg3 {
    u16 uvOffset;                       // see CutDrawParams.uvOffset
    u16 clutOffset;                     // see CutDrawParams.clutOffset
    u8 emitFlags;                       // see CutDrawParams.emitFlags
} UnkBA20Arg3;

typedef struct ScratchBA20 {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // scratchpad draw block +0x3C0
    u16 fogStart;                       // scratchpad draw block +0x3C2
    u16 clutOffset;                     // scratchpad draw block +0x3C4
    u16 uvOffset;                       // scratchpad draw block +0x3C6
    s8 pad3C8[0x3F4 - 0x3C8];
    u8 emitFlags;                       // scratchpad draw block +0x3F4
} ScratchBA20;

static inline void addp(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addq(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

// ModelHdr fields as Cutscene_DrawModel_8013BA20 uses them:
//   colourCount: colours to light
void Cutscene_DrawModel_8013BA20(void *ot, void *verts, BoundModel *obj, UnkBA20Arg3 *params) {
    ScratchBA20 *s;
    CVECTOR *src;
    void *p;
    s32 i;
    BoundModel *a;

    a = obj;
    #ifdef APE_NATIVE
    s = (ScratchBA20 *)(uintptr_t)psx_scratchpad;
    #else
    s = (ScratchBA20 *)0x1F800000;
    #endif
    p = a->prims;
    src = a->colours;

    for (i = 0; i < a->model->colourCount; i++) {
        gte_ldirv(0x1000, 0, 0);
        gte_ldrgb(&src[i]);
        gte_cc();
        gte_strgb(&s->cols[i]);
    }

    s->fogScale = D_800EC060_roomGrid.fogScale;
    s->fogStart = D_800EC060_roomGrid.fogStart;
    s->uvOffset = params->uvOffset;
    s->clutOffset = params->clutOffset;
    s->emitFlags = params->emitFlags;
    Model_EmitPrims_800180D8(ot, p, verts);
}

void Cutscene_SaveRestoreVram_8013BAF0(s32 restore) {
    u32 *p = (u32 *)PSX_RAM_PTR(0x80196000);
    s32 i;

    D_8013C850_savedVramRectCount = 6;

    if (restore == 0) {
        i = 0;
        do {
            StoreImage(&D_8013C820_savedVramRects[i], p);
            p += D_8013C820_savedVramRects[i].w * D_8013C820_savedVramRects[i].h / 2;
            i++;
        } while (i < D_8013C850_savedVramRectCount);
    } else {
        i = 0;
        do {
            LoadImage(&D_8013C820_savedVramRects[i], p);
            p += D_8013C820_savedVramRects[i].w * D_8013C820_savedVramRects[i].h / 2;
            i++;
        } while (i < D_8013C850_savedVramRectCount);
    }
}

s32 Cutscene_VramRectCount_8013BBFC(void) {
    return 6;
}

RECT *Cutscene_GetVramRect_8013BC04(s32 idx) {
    return &D_8013C820_savedVramRects[idx];
}

// No caller: SetDrawMove of the six 64-wide rects D_8013C820_savedVramRects into draw-area columns i * 64 (y = draw offset), then SetDrawStp(1).
void Cutscene_DrawSavedVramRects_8013BC18(void) {
    u8 *prim;
    RECT r;
    s32 i;

    prim = (u8 *)D_800EC410_game.prim;
    r = D_8013C810_vramStripRect;
    r.y = D_800EC410_game.db[D_800EC410_game.bufIdx].draw.ofs[1];

    for (i = 0; i < D_8013C850_savedVramRectCount; i++) {
        r.x = i << 6;
        SetDrawMove(prim, &r, D_8013C820_savedVramRects[i].x, D_8013C820_savedVramRects[i].y);
        addp(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, prim);
        prim += sizeof(DR_MOVE);
    }

    SetDrawStp(prim, 1);
    addp(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, prim);
    D_800EC410_game.prim = prim + sizeof(DR_STP);
}

// No caller: six 64x256 semi-transparent SPRTs from the D_8013C820_savedVramRects rects with grey fade - 0x7F, then a subtractive full-screen tile of 2 * fade - 0xFF; returns via D_800EC414_gamePrim.
void Cutscene_FadeSavedVramRects_8013BD8C(u32 *ot, s32 fade) {
    SPRT *sp;
    DR_TPAGE *tp;
    TILE *t;
    u8 *p;
    s32 i;
    s32 c;
    RECT *tx;
    s16 xx;

    c = (fade & 0xFF) * 2 - 0xFF;
    p = (u8 *)D_800EC414_gamePrim;
    tx = D_8013C820_savedVramRects;

    for (i = 0; i < D_8013C850_savedVramRectCount; i++) {
        sp = (SPRT *)p;
        setlen(sp, 4);
        sp->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS);
        sp->r0 = fade - 0x7F;
        sp->g0 = fade - 0x7F;
        sp->b0 = fade - 0x7F;
        sp->x0 = i << 6;
        sp->y0 = 0;
        sp->u0 = tx[i].x % 256;
        sp->v0 = 0;
        sp->w = 0x40;
        sp->h = 0x100;
        addq(ot, sp);
        tp = (DR_TPAGE *)(p + sizeof(SPRT));
        xx = tx[i].x / 256 * 256;
        setlen(tp, 1);
        tp->code[0] = _get_mode(0, 1, getTPage(2, 1, xx, tx[i].y));
        addq(ot, tp);
        p += sizeof(SPRT) + sizeof(DR_TPAGE);

    }

    t = (TILE *)(tp + 1);
    setlen(t, 3);
    t->code = (GPU_CODE_TILE | GPU_CODE_SEMI_TRANS);

    if ((s16)c < 0) {
        c = 0;
    }

    t->w = 0x180;
    t->r0 = c;
    t->g0 = c;
    t->b0 = c;
    t->x0 = 0;
    t->y0 = 0;
    t->h = 0x100;
    addq(ot, t);
    tp = (DR_TPAGE *)(t + 1);
    setDrawTPage(tp, 0, 1, getTPage(2, 2, 256, 256));
    addq(ot, tp);
    D_800EC414_gamePrim = (u8 *)t; // the tile itself, not the end of the tpage after it (no caller)
}
