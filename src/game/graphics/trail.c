// trail.c: assorted drawing: skipping empty ordering-table runs, the underwater wobble, clamping points to a
// circle, the drop shadow, the Stun Club trail, the held gadget's smoothed points, the player's debug
// vectors, glow lines, a model drawn in screen space, flat colours and the projection setting,
// 0x8001F3C0-0x80020AC8, Ot_SkipEmptyRuns .. Gte_SetProjection in address order. One of the developers'
// original files, recovered from the link layout: nop padding closes its text on both sides (1 word after
// Model_SubdivFT4, 2 before Sony's MemCardStart at 0x80020AD0) and its data (D_800AE990_heldGadgetProjSlots
// ..) and bss (D_800B8B70_trail ..) start on 16-byte boundaries; nothing in the data
// decides whether the change of subject at Player_DebugDrawVectors (0x80020030) is a second file.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Model_EmitPrims_800180D8
#define DECLARES_VectorNormalSS
#define DECLARES_RotTransSV
#define DECLARES_D_800E7DC0_projVerts
#include "ctx.h"
#include "game.h"
#include "gadget.h"
#include "player.h"
#include "tag24.h"
#include "libgpu.h"
#include "libgte.h"

// Declared as taking p as void * (the definition takes union ModelPrims): the shipped code in this file needs it.
void Model_EmitPrims_800180D8(void *ot, void *p, void *verts);

// Declared as returning s32 and taking v0 as void * and v1 as void * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern s32 VectorNormalSS(void *, void *);

// Declared as taking flag as SVECTOR * (Sony's declaration in libgte.h: void RotTransSV(SVECTOR *v0, SVECTOR *v1, s32
// *flag)): the shipped code in this file needs it.
extern void RotTransSV(SVECTOR *, SVECTOR *, SVECTOR *);

#undef addPrim                          // this file links with its own tag24.h addPrim below, not the SDK macro
#include "roomgrid.h"
#include "roommodel.h"
#include "matrix.h"

#ifndef APE_NATIVE
// Memory-operand forms (offsets folded into the lwc2/swc2), gte_extra.h style
#define gte_ldv2_m( r0 ) __asm__ volatile (                     \
        "lwc2   $4, %0;"                                        \
        "lwc2   $5, %1"                                         \
        :                                                       \
        : "m"( (r0)->vx ), "m"( (r0)->vz ) )
#define gte_ldv01_m( r0, r1 ) __asm__ volatile (                \
        "lwc2   $0, %0;"                                        \
        "lwc2   $1, %1;"                                        \
        "lwc2   $2, %2;"                                        \
        "lwc2   $3, %3"                                         \
        :                                                       \
        : "m"( (r0)->vx ), "m"( (r0)->vz ),                     \
          "m"( (r1)->vx ), "m"( (r1)->vz ) )
#define gte_stsxy3_m( r0, r1, r2 ) __asm__ volatile (           \
        "swc2   $12, %0;"                                       \
        "swc2   $13, %1;"                                       \
        "swc2   $14, %2"                                        \
        : "=m"( *(long *)(r0) ), "=m"( *(long *)(r1) ),         \
          "=m"( *(long *)(r2) ) )
#define gte_stsxy02_m( r0, r1 ) __asm__ volatile (              \
        "swc2   $12, %0;"                                       \
        "swc2   $14, %1"                                        \
        : "=m"( *(long *)(r0) ), "=m"( *(long *)(r1) ) )
#define gte_stsxy0_m( r0 ) __asm__ volatile (                   \
        "swc2   $12, %0"                                        \
        : "=m"( *(long *)(r0) ) )
#define gte_stsxy1_m( r0 ) __asm__ volatile (                   \
        "swc2   $13, %0"                                        \
        : "=m"( *(long *)(r0) ) )
//  Memory-operand forms of gte_ldv3 / gte_stsxy3 (offsets folded into the
// lwc2/swc2), same idea as gte_ldv0_m / gte_stsxy_m in gte_extra.h
#define gte_ldv3_m( r0, r1, r2 ) __asm__ volatile (             \
        "lwc2   $0, %0;"                                        \
        "lwc2   $1, %1;"                                        \
        "lwc2   $2, %2;"                                        \
        "lwc2   $3, %3;"                                        \
        "lwc2   $4, %4;"                                        \
        "lwc2   $5, %5"                                         \
        :                                                       \
        : "m"( (r0)->vx ), "m"( (r0)->vz ),                     \
          "m"( (r1)->vx ), "m"( (r1)->vz ),                     \
          "m"( (r2)->vx ), "m"( (r2)->vz ) )
// H (projection distance, control reg 26) read into a general register
#define gte_ReadH( r0 ) __asm__ volatile ( \
        "cfc2   %0, $26"                   \
        : "=r"( r0 ) )
// H (control reg 26) read into a general register -- local, gte_extra.h style
#define gte_ReadGeomScreen_r( r0 ) __asm__ volatile ( \
        "cfc2   %0, $26"                              \
        : "=r"( r0 ) )
#endif

// A projected vertex as Model_WobbleBelowWater_8001F454 reads it.
typedef struct ScreenVert {
    s16 sx;                             // projected screen x
    s16 sy;                             // projected screen y
    s16 sz;                             // projected screen z
    s16 unk6;
} ScreenVert;

// The scratchpad as Vec_ClampPointsToCircle_8001F4F4 uses it.
typedef struct {
    u8 unk0[0x10];
    #ifdef APE_NATIVE
    u16 vx;                             // SVECTOR at ((uintptr_t)psx_scratchpad + 0x10) (VectorNormalSS)
    #else
    u16 vx;                             // SVECTOR at 0x1F800010 (VectorNormalSS)
    #endif
    #ifdef APE_NATIVE
    u16 vy;                             // SVECTOR at ((uintptr_t)psx_scratchpad + 0x10) (VectorNormalSS)
    #else
    u16 vy;                             // SVECTOR at 0x1F800010 (VectorNormalSS)
    #endif
    #ifdef APE_NATIVE
    u16 vz;                             // SVECTOR at ((uintptr_t)psx_scratchpad + 0x10) (VectorNormalSS)
    #else
    u16 vz;                             // SVECTOR at 0x1F800010 (VectorNormalSS)
    #endif
} ClampScratch;

// Shadow_Draw_8001F624's work area.
typedef struct {
    MATRIX m;
    SVECTOR a;
    SVECTOR b;
    SVECTOR c;
    SVECTOR d;
    SVECTOR e;
} ShadowWork;

// A POLY_FT4 packet.
typedef struct {
    u32 tag;
    u8 r0, g0, b0, code;
    u32 xy0;
    u16 uv0;
    u16 clut;
    u32 xy1;
    u16 uv1;
    u16 tpage;
    u32 xy2;
    u16 uv2;
    u16 pad2;
    u32 xy3;
    u16 uv3;
    u16 pad3;
} PolyFT4;

// A trail point as Trail_Push_8001F8D0 copies it in (TrailPt as bytes).
typedef struct {
    Bytes8 lo;
    Bytes8 hi;
    s32 life;                           // 0x10 0xFF when pushed, Trail_Draw fades it
} TrailPtBytes;

// D_800B8B70_trail as Trail_Push_8001F8D0 writes it.
typedef struct {
    s32 count;                          // index of the newest item (Trail_Draw's head)
    TrailPtBytes items[12];
} TrailBytes;

// the Stun Club points u.stunClub.outer / inner, copied as unaligned bytes
typedef struct {
    u8 pad[0x34];
    Bytes8 outer;
    Bytes8 inner;
} StunClubPts;

// A trail point: the Stun Club's outer and inner points and their fade.
typedef struct {
    SVECTOR a;
    SVECTOR b;
    s32 life;
} TrailPt;

// The Stun Club trail D_800B8B70_trail: a ring of 12 points.
typedef struct {
    s32 head;
    TrailPt pt[12];
} Trail;

// A DR_TPAGE word followed by a POLY_G4 (Trail_Draw_8001F974).
typedef struct {
    u32 tag;
    u32 tpage;
    u8 r0, g0, b0, code;
    u32 xy0;
    u32 rgb1;
    u32 xy1;
    u32 rgb2;
    u32 xy2;
    u32 rgb3;
    u32 xy3;
} TpagePolyG4;

// An entry of D_800AE990_heldGadgetProjSlots: the D_800E7DC0_projVerts slot a held-gadget point projects into.
typedef struct {
    s16 unk0;
    s16 unk2;
} ProjSlot;

// A projected vertex (D_800E7DC0_projVerts): screen xy and depth.
typedef struct {
    DVECTOR xy;
    s32 z;
} ProjVert;

// A DR_TPAGE word followed by a POLY_G4 with its vertices as x/y halves (Effect_DrawGlowLine_8002022C).
typedef struct {
    u32 tag;
    u32 tpage;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    u32 rgb1;
    s16 x1, y1;
    u32 rgb2;
    s16 x2, y2;
    u32 rgb3;
    s16 x3, y3;
} TpagePolyG4XY;

// The scratchpad (0x1F800000) as Model_DrawScreen_800207D4 sets it for the emitters.
typedef struct {
    u32 cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u16 clutOffset;                     // added into each textured prim's clut (clutOffset << 16 onto the u0/v0/clut word) by the emitters
    u16 uvOffset;                       // added to each vertex's u/v halfword by Model_EmitGT4 (low byte u, high byte v; Radar_UpdateGadget scrolls v by the frame counter)
    s32 drawMode;                       // Model_DrawScreen mode (SCREEN_DRAW_*)
    s8 pad3CC[0x3F4 - 0x3CC];
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
} ScreenDrawScratch;

// The scratchpad (0x1F800000) as Model_SetFlatColour_80020A40 fills it.
typedef struct FlatColourScratch {
    u32 cols[240];                      // scratchpad colour table
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u16 clutOffset;                     // added into each textured prim's clut (clutOffset << 16 onto the u0/v0/clut word) by the emitters
    u16 uvOffset;                       // added to each vertex's u/v halfword by Model_EmitGT4 (low byte u, high byte v; Radar_UpdateGadget scrolls v by the frame counter)
    char pad3C8[0x2C];
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
} FlatColourScratch;

// Declared as `ProjVert D_800E7DC0_projVerts[]` (roommodel.h declares `s32 D_800E7DC0_projVerts[]`): the shipped code
// in this file needs it.
extern ProjVert D_800E7DC0_projVerts[];

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
Trail D_800B8B70_trail;
SVECTOR D_800B8D28_heldGadgetPts[7];
s16 D_800AE9C0_heldGadgetVertIdx[6] = { 90, 91, 92, 89, 88, 87 };
SVECTOR D_800B8C68_heldGadgetSmoothPts[2][12];
// One slot per smoothed point: the projection loop below runs over 12.
ProjSlot D_800AE990_heldGadgetProjSlots[12] = {
    { 70, 90 }, { 73, 91 }, { 76, 92 }, { 79, 89 }, { 82, 88 }, { 85, 87 }, { 69, 70 }, { 72, 73 }, { 75, 76 },
    { 78, 79 }, { 81, 82 }, { 84, 85 },
};

// Links a packet into an ordering table entry. The four forms differ only in which tag24.h setters they use
// (the "m" memory-operand forms or the plain ones) and whether they index the table themselves; each
// function uses the form its bytes need.
static inline void addPrimAtZ(u32 *ot0, s32 z, void *p) {
    u32 *ot = &ot0[z];
    u32 t = getaddr24(ot);
    setaddr24m(ot, PTOI(u32, p)<< 8);
    setaddr24m(p, t);
}

static inline void addPrim(u32 *ot, void *p) {
    u32 t = getaddr24(ot);
    setaddr24m(ot, PTOI(u32, p)<< 8);
    setaddr24m(p, t);
}

// The debug lines are libgpu.h's LINE_F2.
static inline void addPrimLine(u32 *ot, LINE_F2 *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addPrimGlow(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

// ---- Ordering table and helpers ------------------------------------------

void Ot_SkipEmptyRuns_8001F3C0(u32 ot) {
    u32 base;
    u32 *ptr;
    u32 *found;

    base = ot & 0xFFFFFF;
    found = 0;

    for (ptr = (u32 *)(base + 0x3FFC); base < PTOI(u32, ptr); ptr--) {
        if (found == 0) {
            if ((*ptr & 0xFFFFFF) == PTOI(u32, (ptr - 1))) {
                found = ptr;
            }
        } else if ((*ptr & 0xFFFFFF) != PTOI(u32, (ptr - 1))) {
            *found = (*found & 0xFF000000) | (PTOI(u32, ptr)& 0xFFFFFF);
            found = 0;
        }
    }
}

// Projected verts whose screen y is greater than waterY get a frame-based 0..7 triangle-wave offset. Only caller Player_Draw passes the player model's verts and the screen y of the player's (posX, waterY, posZ) point, when the player's area kind (area >> 12) is 1 and the camera's is not.
void Model_WobbleBelowWater_8001F454(ScreenVert *verts, s32 count, s32 waterY) {
    s32 i;
    s32 v;
    s16 t;
    s32 base;

    base = D_800EC410_game.frame;

    for (i = 0; i < count; i++) {
        t = verts[i].sy;
        if (waterY < t) {
            v = (base + verts[i].sz / 64 + t / 4) & 0xF;
            if (v >= 8) {
                v = 0xF - v;
            }

            verts[i].sx += v >> 1;
            verts[i].sy += v >> 2;
        }
    }
}

// Pulls each 2D point (8-byte stride) outside radius radius of centre center (packed x/y) back onto the circle. No callers.
void Vec_ClampPointsToCircle_8001F4F4(u16 *pts, s32 count, s32 center, s32 radius) {
    ClampScratch *sp;
    s32 sq;
    s32 i;
    s32 x;
    s32 y;

    #ifdef APE_NATIVE
    sp = (ClampScratch *)(uintptr_t)psx_scratchpad;
    #else
    sp = (ClampScratch *)0x1F800000;
    #endif
    x = (s16)center;
    y = center >> 16;
    sp->vz = 0;
    sq = radius * radius;

    for (i = 0; i < count; i++) {
        sp->vx = pts[0] - x;
        sp->vy = pts[1] - y;

        if (sq < VectorNormalSS(&sp->vx, &sp->vx)) {
            pts[0] = x + (((s16)sp->vx * radius) >> 12);
            pts[1] = y + (((s16)sp->vy * radius) >> 12);
        }

        pts += 4;
    }
}

// ---- Shadow --------------------------------------------------------------

void Shadow_Draw_8001F624(s32 *pos, s32 floorY, s32 size, s32 rot) {
    ShadowWork *w;
    PolyFT4 *p;
    s32 d;
    s32 n;
    s32 otz;

    #ifdef APE_NATIVE
    w = (ShadowWork *)((uintptr_t)psx_scratchpad + 0x280);
    #else
    w = (ShadowWork *)0x1F800280;
    #endif

    if (floorY < pos[1]) {
        return;
    }

    d = floorY - pos[1];
    if (d != 0) {
        size -= d / 20;
    }

    if (size <= 0) {
        return;
    }

    w->a.vx = 0;
    w->a.vy = 0;
    w->a.vz = 0x1000;
    w->b.vx = -(rot << 16 >> 16);
    w->b.vy = 0x200;
    w->b.vz = -(rot >> 16);
    Matrix_FromDirYAxis_80014AA4((s32 *)&w->a, (s32 *)&w->b, &w->m, 0);
    w->m.t[0] = pos[0];
    w->m.t[1] = floorY;
    w->m.t[2] = pos[2];
    CompMatrix(&D_800E7980_viewMatrix, &w->m, &w->m);
    SetRotMatrix(&w->m);
    SetTransMatrix(&w->m);
    w->c.vx = 0;
    w->c.vy = 0;
    w->c.vz = 0;
    gte_ldv2_m(&w->c);
    n = -size;
    w->a.vx = n;
    w->a.vy = 0;
    w->a.vz = size;
    w->b.vx = size;
    w->b.vy = 0;
    w->b.vz = size;
    gte_ldv01_m(&w->a, &w->b);
    w->d.vx = size;
    w->d.vy = 0;
    w->d.vz = n;
    gte_rtpt_b();
    p = (PolyFT4 *)D_800EC410_game.prim;
    w->e.vx = n;
    w->e.vy = 0;
    w->e.vz = n;
    gte_ReadSZ3(otz);
    otz >>= 2;

    if ((u32)(otz - 1) >= 0x800) {
        return;
    }

    gte_stsxy3_m(&p[0].xy0, &p[0].xy1, &p[0].xy2);
    gte_stsxy02_m(&p[1].xy0, &p[1].xy1);
    gte_ldv01_m(&w->d, &w->e);
    setlen(p, 9);
    p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
    gte_rtpt_b();
    p->uv0 = 0x40E0;
    p->uv1 = 0x40FF;
    p->uv2 = 0x4FEF;
    p->uv3 = 0x5FFF;
    p->clut = 0x3D3F;
    p->tpage = 0x4F;
    gte_stsxy0_m(&p->xy3);
    addPrimAtZ(D_800EC410_game.ot, otz, p);
    p++;
    gte_stsxy0_m(&p->xy3);
    gte_stsxy1_m(&p->xy2);
    setlen(p, 9);
    p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
    p->uv0 = 0x40E0;
    p->uv1 = 0x4FEF;
    p->uv2 = 0x5FE0;
    p->uv3 = 0x5FFF;
    p->clut = 0x3D3F;
    p->tpage = 0x4F;
    addPrimAtZ(D_800EC410_game.ot, otz, p);
    p++;
    D_800EC410_game.prim = p;
}

// ---- Stun Club trail -----------------------------------------------------

void Trail_Clear_8001F8A4(void) {
    s32 i;

    D_800B8B70_trail.head = 0;
    i = 0xB;
    do {
        D_800B8B70_trail.pt[i].life = 0;
        i -= 1;
    } while (i >= 0);
}

void Trail_Push_8001F8D0(void) {
    s32 idx;

    idx = (D_800B8B70_trail.head + 1) % 12;
    ((TrailBytes *)&D_800B8B70_trail)->items[idx].lo = ((StunClubPts *)&D_800F51E0_gadgets)->outer;
    ((TrailBytes *)&D_800B8B70_trail)->items[idx].hi = ((StunClubPts *)&D_800F51E0_gadgets)->inner;
    ((TrailBytes *)&D_800B8B70_trail)->items[idx].life = 0xFF;
    D_800B8B70_trail.head = idx;
}

void Trail_Draw_8001F974(void) {
    TrailPt *e;
    TrailPt *n;
    TpagePolyG4 *p;
    u32 *ot;
    s32 idx;
    s32 h;
    s32 life;

    h = D_800B8B70_trail.head;
    e = &D_800B8B70_trail.pt[h];
    idx = h;

    if (e->life <= 0) {
        return;
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    p = (TpagePolyG4 *)D_800EC410_game.prim;
    ot = D_800EC410_game.ot;

    while (e->life > 0) {
        n = &D_800B8B70_trail.pt[(idx + 11) % 12];
        if (n->life <= 0) {
            if (e->life < 0x40) {
                e->life = 0;
            }
            break;
        }

        gte_ldv3_m(&e->a, &e->b, &n->a);
        gte_rtpt();
        life = e->life;
        *(u32 *)&p->r0 = life << 16;

        if (life > 0x10) {
            p->rgb1 = (life - 0x10) << 16;
        } else {
            p->rgb1 = 0;
        }

        if (life > 0x20) {
            p->rgb2 = (life - 0x20) << 16;
        } else {
            p->rgb2 = 0;
        }

        if (life > 0x30) {
            p->rgb3 = (life - 0x30) << 16;
        } else {
            p->rgb3 = 0;
        }

        gte_stsxy3_m(&p->xy0, &p->xy1, &p->xy2);
        gte_ldv0_m(&n->b);
        gte_rtps();
        setlen(p, 9);
        p->tpage = _get_mode(0, 1, getTPage(0, 1, 0, 0));
        p->code = (GPU_CODE_POLY_G4 | GPU_CODE_SEMI_TRANS);
        addPrim(ot, p);
        gte_stsxy_m(&p->xy3);
        p++;
        e->life -= 0x20;
        if (e->life <= 0) {
            e->life = 0;
        }

        idx = (idx + 11) % 12;
        e = &D_800B8B70_trail.pt[idx];
    }

    D_800EC414_gamePrim = p;
}

// ---- Held gadget points --------------------------------------------------

// Takes 6 vertices of the held gadget's model (D_800EC120_gadgetModels[heldGadget]), averages them with last frame's (+0x50 on y), derives 6 trailing points (averaged with last frame's, +0x40 on y, pulled 1/3 toward their centre) and writes the 12 projections into D_800E7DC0_projVerts. No callers.
void Gadget_SmoothAndProjectHeldPts_8001FBB8(void) {
    SVECTOR avg;
    SVECTOR tmp;
    s32 i;
    s32 cur;
    s32 prev;

    cur = D_800EC410_game.frame & 1;
    SetRotMatrix(&D_800F47F0_poseMats[D_800EC120_gadgetModels[D_800EC2A0_player.heldGadget].model->bone]);
    prev = cur ^ 1;
    SetTransMatrix(&D_800F47F0_poseMats[D_800EC120_gadgetModels[D_800EC2A0_player.heldGadget].model->bone]);

    for (i = 0; i < 6; i++) {
        RotTransSV(&D_800EC120_gadgetModels[D_800EC2A0_player.heldGadget].verts[D_800AE9C0_heldGadgetVertIdx[i]], &D_800B8D28_heldGadgetPts[i], &tmp);
    }

    for (i = 0; i < 6; i++) {
        D_800B8C68_heldGadgetSmoothPts[cur][i].vx = (D_800B8C68_heldGadgetSmoothPts[prev][i].vx + D_800B8D28_heldGadgetPts[i].vx) / 2;
        D_800B8C68_heldGadgetSmoothPts[cur][i].vy = (D_800B8C68_heldGadgetSmoothPts[prev][i].vy + D_800B8D28_heldGadgetPts[i].vy + 0x50) / 2;
        D_800B8C68_heldGadgetSmoothPts[cur][i].vz = (D_800B8C68_heldGadgetSmoothPts[prev][i].vz + D_800B8D28_heldGadgetPts[i].vz) / 2;
    }

    for (i = 0; i < 6; i++) {
        D_800B8C68_heldGadgetSmoothPts[cur][i + 6].vx = (D_800B8C68_heldGadgetSmoothPts[prev][i + 6].vx + D_800B8C68_heldGadgetSmoothPts[cur][i].vx) / 2;
        D_800B8C68_heldGadgetSmoothPts[cur][i + 6].vy = (D_800B8C68_heldGadgetSmoothPts[prev][i + 6].vy + D_800B8C68_heldGadgetSmoothPts[cur][i].vy + 0x40) / 2;
        D_800B8C68_heldGadgetSmoothPts[cur][i + 6].vz = (D_800B8C68_heldGadgetSmoothPts[prev][i + 6].vz + D_800B8C68_heldGadgetSmoothPts[cur][i].vz) / 2;
    }

    avg.vx = (D_800B8C68_heldGadgetSmoothPts[cur][6].vx + D_800B8C68_heldGadgetSmoothPts[cur][7].vx + D_800B8C68_heldGadgetSmoothPts[cur][8].vx +
              D_800B8C68_heldGadgetSmoothPts[cur][9].vx + D_800B8C68_heldGadgetSmoothPts[cur][10].vx + D_800B8C68_heldGadgetSmoothPts[cur][11].vx) / 6;
    avg.vy = (D_800B8C68_heldGadgetSmoothPts[cur][6].vy + D_800B8C68_heldGadgetSmoothPts[cur][7].vy + D_800B8C68_heldGadgetSmoothPts[cur][8].vy +
              D_800B8C68_heldGadgetSmoothPts[cur][9].vy + D_800B8C68_heldGadgetSmoothPts[cur][10].vy + D_800B8C68_heldGadgetSmoothPts[cur][11].vy) / 6;
    avg.vz = (D_800B8C68_heldGadgetSmoothPts[cur][6].vz + D_800B8C68_heldGadgetSmoothPts[cur][7].vz + D_800B8C68_heldGadgetSmoothPts[cur][8].vz +
              D_800B8C68_heldGadgetSmoothPts[cur][9].vz + D_800B8C68_heldGadgetSmoothPts[cur][10].vz + D_800B8C68_heldGadgetSmoothPts[cur][11].vz) / 6;

    for (i = 6; i < 12; i++) {
        D_800B8C68_heldGadgetSmoothPts[cur][i].vx = ((D_800B8C68_heldGadgetSmoothPts[cur][i].vx * 2) + avg.vx) / 3;
        D_800B8C68_heldGadgetSmoothPts[cur][i].vy = ((D_800B8C68_heldGadgetSmoothPts[cur][i].vy * 2) + avg.vy) / 3;
        D_800B8C68_heldGadgetSmoothPts[cur][i].vz = ((D_800B8C68_heldGadgetSmoothPts[cur][i].vz * 2) + avg.vz) / 3;
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);

    for (i = 0; i < 12; i++) {
        gte_ldv0(&D_800B8C68_heldGadgetSmoothPts[cur][i]);
        gte_rtps();
        gte_stsxy(&D_800E7DC0_projVerts[D_800AE990_heldGadgetProjSlots[i].unk0].xy);
        gte_stsz(&D_800E7DC0_projVerts[D_800AE990_heldGadgetProjSlots[i].unk0].z);
    }
}

// ---- Debug vectors and glow lines ----------------------------------------

void Player_DebugDrawVectors_80020030(void) {
    SVECTOR v;
    LINE_F2 *p;

    p = (LINE_F2 *)D_800EC410_game.prim;
    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);

    setlen(p, 3);
    p->code = GPU_CODE_LINE_F2;
    p->r0 = 0xFF;
    p->g0 = 0;
    p->b0 = 0;
    v.vx = D_800EC2A0_player.posX;
    v.vy = D_800EC2A0_player.posY;
    v.vz = D_800EC2A0_player.posZ;
    gte_ldv0(&v);
    gte_rtps();
    gte_stsxy(&p->x0);
    v.vx += D_800EC2A0_player.targetDir.vx >> 3;
    v.vz += D_800EC2A0_player.targetDir.vz >> 3;
    gte_ldv0(&v);
    gte_rtps();
    gte_stsxy(&p->x1);
    addPrimLine(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p);
    p++;

    setlen(p, 3);
    p->code = GPU_CODE_LINE_F2;
    p->r0 = 0xFF;
    p->g0 = 0xFF;
    p->b0 = 0;
    v.vx = D_800EC2A0_player.posX;
    v.vy = D_800EC2A0_player.posY;
    v.vz = D_800EC2A0_player.posZ;
    gte_ldv0(&v);
    gte_rtps();
    gte_stsxy(&p->x0);
    v.vx += D_800EC2A0_player.dir.vx >> 3;
    v.vz += D_800EC2A0_player.dir.vz >> 3;
    gte_ldv0(&v);
    gte_rtps();
    gte_stsxy(&p->x1);
    addPrimLine(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p);
    p++;
    D_800EC410_game.prim = p;
}

void Effect_DrawGlowLine_8002022C(SVECTOR *a, SVECTOR *b, s32 w, u32 color) {
    SVECTOR d;
    TpagePolyG4XY *p;
    u32 *ot;
    s32 za, zb;
    s32 z;
    s32 h;
    s32 px, py;
    s32 ax, ay;
    s32 bx, by;
    s32 ax14, ay14, bx12, by12;

    p = (TpagePolyG4XY *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    d.vx = b->vx - a->vx;
    d.vy = b->vy - a->vy;
    d.vz = 0;
    VectorNormalSS(&d, &d);
    za = a->vz;
    zb = b->vz;
    if (zb < za) {
        z = zb >> 2;
    } else {
        z = za >> 2;
    }

    if (z >= 0x15) {
        z -= 0x14;
    }

    if ((u32)(z - 1) >= 0x800) {
        return;
    }

    ot += z;
    gte_ReadH(h);

    if (za < 0xA4) {
        za = 0xA4;
    }

    if (zb < 0xA4) {
        zb = 0xA4;
    }

    px = w * d.vx * h;
    ax = px * 3 / za;
    py = w * d.vy * h;
    ay = py * 3 / za;
    by = py / zb;
    bx = px / zb;

    p->rgb1 = 0;
    p->rgb3 = 0;
    *(u32 *)&p->r0 = color;
    p->rgb2 = color;
    setlen(p, 9);
    p->tpage = _get_mode(0, 1, getTPage(0, 1, 0, 0));
    p->code = (GPU_CODE_POLY_G4 | GPU_CODE_SEMI_TRANS);
    *(u32 *)&p->x0 = *(u32 *)a;
    *(u32 *)&p->x2 = *(u32 *)b;
    ay14 = ay >> 14;
    p->x1 = a->vx - ay14;
    ax14 = ax >> 14;
    p->y1 = a->vy + ax14;
    by12 = by >> 12;
    p->x3 = b->vx - by12;
    bx12 = bx >> 12;
    p->y3 = b->vy + bx12;
    addPrimGlow(ot, p);
    p++;

    p->rgb1 = 0;
    p->rgb3 = 0;
    *(u32 *)&p->r0 = color;
    p->rgb2 = color;
    setlen(p, 9);
    p->tpage = _get_mode(0, 1, getTPage(0, 1, 0, 0));
    p->code = (GPU_CODE_POLY_G4 | GPU_CODE_SEMI_TRANS);
    *(u32 *)&p->x0 = *(u32 *)a;
    *(u32 *)&p->x2 = *(u32 *)b;
    p->x1 = a->vx + ay14;
    p->y1 = a->vy - ax14;
    p->x3 = b->vx + by12;
    p->y3 = b->vy - bx12;
    addPrimGlow(ot, p);
    p++;

    p->rgb1 = 0;
    p->rgb3 = 0;
    *(u32 *)&p->r0 = 0;
    p->rgb2 = color;
    setlen(p, 9);
    p->tpage = _get_mode(0, 1, getTPage(0, 1, 0, 0));
    p->code = (GPU_CODE_POLY_G4 | GPU_CODE_SEMI_TRANS);
    *(u32 *)&p->x2 = *(u32 *)a;
    ax >>= 15;
    p->x0 = a->vx - ax;
    ay >>= 15;
    p->y0 = a->vy - ay;
    p->x1 = p->x0 - ay;
    p->y1 = p->y0 + ax;
    p->x3 = a->vx - ay14;
    p->y3 = a->vy + ax14;
    addPrimGlow(ot, p);
    p++;

    p->rgb1 = 0;
    p->rgb3 = 0;
    *(u32 *)&p->r0 = 0;
    p->rgb2 = color;
    setlen(p, 9);
    p->tpage = _get_mode(0, 1, getTPage(0, 1, 0, 0));
    p->code = (GPU_CODE_POLY_G4 | GPU_CODE_SEMI_TRANS);
    *(u32 *)&p->x2 = *(u32 *)a;
    p->x0 = a->vx - ax;
    p->y0 = a->vy - ay;
    p->x1 = p->x0 + ay;
    p->y1 = p->y0 - ax;
    p->x3 = a->vx + ay14;
    p->y3 = a->vy - ax14;
    addPrimGlow(ot, p);
    p++;

    p->rgb1 = color;
    p->rgb3 = 0;
    *(u32 *)&p->r0 = 0;
    p->rgb2 = 0;
    setlen(p, 9);
    p->tpage = _get_mode(0, 1, getTPage(0, 1, 0, 0));
    p->code = (GPU_CODE_POLY_G4 | GPU_CODE_SEMI_TRANS);
    *(u32 *)&p->x1 = *(u32 *)b;
    p->x0 = b->vx + by12;
    p->y0 = b->vy - bx12;
    bx >>= 13;
    p->x3 = b->vx + bx;
    by >>= 13;
    p->y3 = b->vy + by;
    p->x2 = p->x3 + by;
    p->y2 = p->y3 - bx;
    addPrimGlow(ot, p);
    p++;

    p->rgb1 = color;
    p->rgb3 = 0;
    *(u32 *)&p->r0 = 0;
    p->rgb2 = 0;
    setlen(p, 9);
    p->tpage = _get_mode(0, 1, getTPage(0, 1, 0, 0));
    p->code = (GPU_CODE_POLY_G4 | GPU_CODE_SEMI_TRANS);
    *(u32 *)&p->x1 = *(u32 *)b;
    p->x0 = b->vx - by12;
    p->y0 = b->vy + bx12;
    p->x3 = b->vx + bx;
    p->y3 = b->vy + by;
    p->x2 = p->x3 - by;
    p->y2 = p->y3 + bx;
    addPrimGlow(ot, p);
    p++;
    D_800EC414_gamePrim = p;
}

// ---- Screen-space models -------------------------------------------------

void Model_DrawScreen_800207D4(GadgetModel *m, SVECTOR *pos, SVECTOR *rot, VECTOR *scale) {
    MATRIX mt;
    ScreenDrawScratch *s;
    u8 *p;
    s32 h;
    s32 i;
    u32 *src;

    p = m->prims;
    Matrix_Identity_8004639C(&mt);
    mt.t[0] = pos->vx - 0xC0;
    mt.t[1] = pos->vy - 0x80;
    mt.t[2] = pos->vz;
    RotMatrixZYX(rot, &mt);
    ScaleMatrix(&mt, scale);
    #ifdef APE_NATIVE
    s = (ScreenDrawScratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (ScreenDrawScratch *)0x1F800000;
    #endif
    gte_ReadGeomScreen_r(h);
    gte_SetGeomScreen(0x148);
    Model_ProjectRigid_800161E0(m, &mt, (s32 *)&D_800E7DC0_projVerts);
    gte_SetGeomScreen(h);

    switch (s->drawMode) {
    case SCREEN_DRAW_COLOURS:
        src = m->model->colours;

        for (i = 0; i < m->model->colourCount; i++) {
            s->cols[i] = src[i];
        }
        break;
    case SCREEN_DRAW_DIM:
        src = m->model->colours;

        for (i = 0; i < m->model->colourCount; i++) {
            s->cols[i] = (src[i] & 0xFCFCFC) >> 2;
        }
        break;
    case SCREEN_DRAW_ENV_MAP:
        MatrixNormal(&mt, &mt);
        SetRotMatrix(&mt);
        Model_EnvMapUVsRigid_80016D80(m);
        s->emitFlags = 1;
        Model_DrawEnvMap_8001CE74(&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm, (struct ProjVertXY *)&D_800E7DC0_projVerts, (BoundModel *)m);
        return;
    }

    s->uvOffset = 0;
    s->clutOffset = 0;
    s->emitFlags = 7;
    s->fogScale = D_800EC060_roomGrid.fogScale;
    s->fogStart = D_800EC060_roomGrid.fogStart;
    Model_EmitPrims_800180D8(&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm, p, &D_800E7DC0_projVerts);
}

// Fills the scratchpad colour table with one colour (colour) for the model's colour count and sets uv offset +0x3C6 = uvOffset, clut offset +0x3C4 = clut, emit flags +0x3F4 = flags and the fog pair. Only caller Radar_UpdateGadget_80099E50 (flags 6).
// A model header as Model_SetFlatColour_80020A40 reads it: the colour count.
// ModelHdr fields as Model_SetFlatColour_80020A40 uses them:
//   colourCount: colour count
void Model_SetFlatColour_80020A40(ModelHdr **mdl, u16 uvOffset, u16 clut, u8 flags, u32 colour) {
    #ifdef APE_NATIVE
    FlatColourScratch *s = (FlatColourScratch *)(uintptr_t)psx_scratchpad;
    #else
    FlatColourScratch *s = (FlatColourScratch *)0x1F800000;
    #endif
    s32 i;

    for (i = 0; i < (*mdl)->colourCount; i++) {
        s->cols[i] = colour;
    }

    s->uvOffset = uvOffset;
    s->clutOffset = clut;
    s->emitFlags = flags;
    s->fogScale = D_800EC060_roomGrid.fogScale;
    s->fogStart = D_800EC060_roomGrid.fogStart;
}

// GTE projection setup: screen distance H = 0x148, and the AVSZ3/AVSZ4 averaging
// scales 0x155/0x100 (both give OTZ = mean Z / 4; they do not depend on H).
void Gte_SetProjection_80020AA8(void) {
    gte_SetGeomScreen(0x148);
    gte_SetZScaleFactor4(0x100);
    gte_SetZScaleFactor3(0x155);
}
