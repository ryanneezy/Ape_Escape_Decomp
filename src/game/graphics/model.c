// model.c: drawing models: copying a face into a packet, projecting room, rigid, turned, morphing and
// skinned models' vertices, the env-map UVs, room model frame stepping and the env-or-lit choice, drawing
// the room's models, lighting a model's colours (plain, with a CLUT offset, unlit), drawing a room model,
// walking a prim list, the G3 / G4 / F3 / F4 / FT3 / GT3 / FT4 / GT4 emitters, the screen-space drawers
// (textured, wireframe, env-mapped, rainbow) and the quad subdivision of near textured quads,
// 0x80015F90-0x8001F3BC, Model_CopyNthFace .. Model_SubdivFT4 in address order. One of the developers'
// original files, recovered from the link layout (nop padding on both sides: 2 words after Matrix_Copy,
// 1 before Ot_SkipEmptyRuns at 0x8001F3C0, no boundary in between). It builds in two parts, because no
// single setting of this build reproduces all of it: RoomModels_Draw and Model_EmitG4 need MASPSX
// (RoomModels_Draw also the default register count; RoomModels_Draw .. Model_EmitG4 build with 2.8.1 -O2
// -G0 and MASPSX), while Model_CopyNthFace and the FT3/GT3/FT4/GT4 emitters need -mhard-float (the
// loop-invariant hoisting pin) with GNU as (every other function, 2.8.1 -O2 -G0 -mhard-float).
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_800EA120_vertWork
#define DECLARES_D_800E7DC0_projVerts
#include "ctx.h"
#include "gte_extra.h"
#include "game.h"
#include "roommodel.h"
#include "gadget.h"
#include "player.h"
#include "roomgrid.h"
#include "tag24.h"
#include "libgpu.h"
#include "effect.h"
#include "libc.h"
#include "libgte.h"
#include "collision.h"
#ifdef APE_NATIVE
#include "ws_cull.h"
#define MODEL_CULL_X ws_cull_x(0x180)
#else
#define MODEL_CULL_X 0x180
#endif

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_800AE940_rainbowColours[20] = {
    16777215, 8092671, 1842431, 10751, 31231, 52479, 455906, 1629846, 2738763, 3847168, 7455744, 11523072,
    16506880, 13071360, 11089408, 9634572, 10682971, 12190148, 13510398, 14976767,
};

// Data other files use too (declared in their headers), defined in the file that owns it.
// Ends here: the 8 bytes after it start another matrix (diagonal 0x1000, 0x1435, 0x1000), which the code
// reaches only at 0x800AF1A8.
MATRIX D_800AF180_aspectMatrix = { { { 4096, 0, 0 }, { 0, 3242, 0 }, { 0, 0, 4096 } }, { 0 } };
RoomModel *D_800B4E24_roomModels = 0;
MATRIX D_800EC090_viewCameraRotMatrix;
// Named by offset: RoomModels_Draw_80016F54 reaches D_800E7DC0_projVerts as &D_800E7980_viewMatrix +
// VIEW_MATRIX_BLOCK_LEN, the way its shipped code computes it (see there).
MATRIX D_800E7980_viewMatrix;

// gte_ldVXY012 / gte_ldVZ012r (include/gte_extra.h): VXY0-VXY2 written from general registers (with the hazard
// nops between the writes), and VZ0-VZ2 loaded from an SVECTOR[3]
// gte_stsxysz3c (include/gte_extra.h): SXY0/SZ1, SXY1/SZ2, SXY2/SZ3 stored interleaved

#ifndef APE_NATIVE
//  VXY0-VXY2 written from general registers (with the hazard nops between the
// writes), and VZ0-VZ2 loaded from an SVECTOR[3] -- local, gte_extra.h style
#define gte_ldVXY012( r0, r1, r2 ) __asm__ volatile ( \
        "mtc2   %0, $0;"                              \
        "nop;"                                        \
        "mtc2   %1, $2;"                              \
        "nop;"                                        \
        "mtc2   %2, $4"                               \
        :                                             \
        : "r"( r0 ), "r"( r1 ), "r"( r2 ) )
#define gte_ldVZ012r( r0 ) __asm__ volatile ( \
        "lwc2   $1, 4( %0 );"                 \
        "lwc2   $3, 12( %0 );"                \
        "lwc2   $5, 20( %0 )"                 \
        :                                     \
        : "r"( r0 ) )
// SXY0/SZ1, SXY1/SZ2, SXY2/SZ3 stored interleaved
#define gte_stsxysz3c( r0 ) __asm__ volatile ( \
        "swc2   $12, 0( %0 );"                 \
        "swc2   $17, 4( %0 );"                 \
        "swc2   $13, 8( %0 );"                 \
        "swc2   $18, 12( %0 );"                \
        "swc2   $14, 16( %0 );"                \
        "swc2   $19, 20( %0 )"                 \
        :                                      \
        : "r"( r0 )                            \
        : "memory" )
#endif

// A screen point, or the word it makes.
typedef union { DVECTOR d; u32 w; } SxyWord;

// Four bytes, or the word they make.
typedef union { u8 b[4]; u32 w; } ByteWord;

// An F3 prim record (code 0x20) as Model_EmitF3_80018EC0 reads it.
typedef struct {
    PrimHead h;
    u8 unkC;                            // index into the scratchpad's lit colours
    u8 padD[3];
} PrimF3;

// An F4, G3 or G4 prim record (codes 0x28, 0x30, 0x38): the head, then four colour indices.
typedef struct {
    PrimHead h;
    ByteWord unkC;                        // indices into the scratchpad's lit colours, copied as one word
} PrimHeadCI;

// A textured prim record (FT3 0x24, FT4 0x2C): the head, the texture words, then four colour indices.
typedef struct {
    PrimHead h;
    union { u32 w; u16 h[2]; } unkC;    // the packet's u0/v0/clut word (clut offset added)
    union { u32 w; u16 h[2]; } unk10;   // the packet's u1/v1 halfword, then the texture page (into the scratchpad's tpage)
    union { u32 w; u16 h[2]; } unk14;   // the packet's u2/v2 and u3/v3 halfwords
    ByteWord unk18;                       // indices into the scratchpad's lit colours, copied as one word
} PrimTex;

// A model's prim list: one record after another, of several kinds, each starting with a PrimHead.
typedef union ModelPrims {
    u8 *b;
    PrimHead *h;
    PrimF3 *f3;
    PrimHeadCI *ci;
    PrimTex *tex;
    PrimIdx *idx;
    struct ModelPrim *face;
    u32 *w;
} ModelPrims;

// A POLY_G3 packet with its colours and points as words.
typedef struct {
    u8 tag[3];
    u8 len;
    union { u32 w; struct { u8 r0, g0, b0, code; } c; } rgbc;
    u32 xy0;
    u32 rgb1;
    u32 xy1;
    u32 rgb2;
    u32 xy2;
} PolyG3Words;

// A POLY_G4 packet with its colours and points as words.
typedef struct {
    u8 tag[3];
    u8 len;
    union { u32 w; struct { u8 r0, g0, b0, code; } c; } rgbc;
    u32 xy0;
    u32 rgb1;
    u32 xy1;
    u32 rgb2;
    u32 xy2;
    u32 rgb3;
    u32 xy3;
} PolyG4Words;

// A POLY_F3 packet with its points as words.
typedef struct {
    u8 tag[3];
    u8 len;
    u8 r0, g0, b0, code;
    u32 xy0;
    u32 xy1;
    u32 xy2;
} PolyF3Words;

// A POLY_FT3 packet with its points and texture words as words.
typedef struct {
    u8 tag[3];
    u8 len;
    union { u32 w; struct { u8 r0, g0, b0, code; } c; } rgbc;
    u32 xy0;
    u32 uvc0;
    u32 xy1;
    u32 uvt1;
    u32 xy2;
    u16 uv2;
    u16 pad2;
} PolyFT3Words;

// A POLY_GT3 packet with its points and texture words as words.
typedef struct {
    u8 tag[3];
    u8 len;
    union { u32 w; struct { u8 r0, g0, b0, code; } c; } rgbc;
    u32 xy0;
    u32 uvc0;
    u32 rgb1;
    u32 xy1;
    u32 uvt1;
    u32 rgb2;
    u32 xy2;
    u16 uv2;
    u16 pad2;
} PolyGT3Words;

// A POLY_G3 packet behind a draw-mode word (len 7), with its points as words.
typedef struct {
    u8 tag[3];
    u8 len;
    u32 mode;
    u8 r0, g0, b0, code;
    u32 xy0;
    u32 rgb1;
    u32 xy1;
    u32 rgb2;
    u32 xy2;
} PolyG3Mode;

// A POLY_G4 packet behind a draw-mode word (len 9), with its points as words.
typedef struct {
    u8 tag[3];
    u8 len;
    u32 mode;
    u8 r0, g0, b0, code;
    u32 xy0;
    u32 rgb1;
    u32 xy1;
    u32 rgb2;
    u32 xy2;
    u32 rgb3;
    u32 xy3;
} PolyG4Mode;

// A POLY_F4 packet with its points as words.
typedef struct {
    u8 tag[3];
    u8 len;
    u8 r0, g0, b0, code;
    u32 xy0;
    u32 xy1;
    u32 xy2;
    u32 xy3;
} PolyF4Words;

// The packet buffer the emitters write: one packet after another, of several kinds.
typedef union {
    u8 *b;
    u32 *w;
    POLY_F3 *f3;
    PolyF3Words *f3w;
    PolyF4Words *f4w;
    POLY_G3 *g3;
    POLY_G4 *g4;
    PolyFT3Words *ft3w;
    PolyGT3Words *gt3w;
    PolyG3Mode *g3m;
    PolyG4Mode *g4m;
    struct PolyGT4 *gt4w;
    struct PolyFT4Halves *ft4h;
    POLY_FT3 *ft3;
    POLY_FT4 *ft4;
    struct LineF4 *lf4;
    struct LineF5 *lf5;
    struct PolyFT3Halves *ft3h;
    struct PolyFT4Words *ft4w;
    PolyG3Words *g3w;
    PolyG4Words *g4w;
} PacketPtr;

// A model header as Model_CopyNthFace_80015F90 reads it: the prim count.
typedef struct {
    u8 pad0[0x16];
    u16 primCount;                      // prims in the list
} FaceModelHdr;

// A prim record of a model's prim list.
typedef struct ModelPrim {
    u8 unk0;
    u8 len;                             // prim length in words
    u8 unk2;
    u8 code;                            // GPU code (0x2C FT4, 0x3C GT4)
    u8 pad4[8];
    s32 uv0;                            // UV word 0 copied to the packet
    s32 uv1;                            // UV word 1 copied to the packet
    u16 uv2;                            // UV word 2 copied to the packet
    u16 uv3;                            // UV word 3 copied to the packet
    u8 ci0;                             // colour index of vertex 0
    u8 ci1;                             // colour index of vertex 1
    u8 ci2;                             // colour index of vertex 2
    u8 ci3;                             // colour index of vertex 3
} ModelPrim;

// A model's words as Model_CopyNthFace_80015F90 reads them.
typedef struct {
    FaceModelHdr *model;                // model header
    s32 *colours;                       // colour words, indexed by the prim's colour indices
    ModelPrim *prims;                   // prim list
} FaceModel;

// The POLY_FT4 words Model_CopyNthFace_80015F90 writes.
typedef struct {
    s32 tag;
    s32 rgb0;                           // POLY_FT4 +4 colour word
    s32 pad8;
    s32 uv0;
    s32 xy1;
    s32 uv1;
    s32 xy2;
    u16 uv2;
    u16 pad1E;
    s32 pad20;
    u16 uv3;
} FacePktFT4;

// The POLY_GT4 words Model_CopyNthFace_80015F90 writes.
typedef struct {
    s32 tag;
    s32 rgb0;                           // POLY_GT4 colour word
    s32 pad8;
    s32 uv0;
    s32 rgb1;                           // POLY_GT4 colour word
    s32 pad14;
    s32 uv1;
    s32 rgb2;                           // POLY_GT4 colour word
    s32 pad20;
    u16 uv2;
    u16 pad26;
    s32 rgb3;                           // POLY_GT4 colour word
    s32 pad2C;
    u16 uv3;
} FacePktGT4;

// The packet Model_CopyNthFace_80015F90 fills: an FT4 or a GT4.
typedef union {
    FacePktFT4 ft4;
    FacePktGT4 gt4;
} FacePkt;

// A projected vertex (D_800E7DC0_projVerts): screen xy and depth.
typedef struct ProjVert {
    u32 sxy;
    s32 sz;
} ProjVert;

// The scratchpad work area of RoomModel_ProjectTurned_800162B4 (0x1F8003C8).
typedef struct {
    s16 x, y, z, pad;
    SVECTOR v[3];
} TurnScratch;

// TurnScratch's address, kept as a pointer or an integer.
#ifdef APE_NATIVE
typedef union { TurnScratch *p; uintptr_t i; } TurnScratchPtr;
#else
typedef union { TurnScratch *p; u32 i; } TurnScratchPtr;
#endif

// The scratchpad work vector of RoomModel_ProjectMorph_800168E8 (0x1F8003C8).
typedef struct {
    SVECTOR base;
    SVECTOR cur;
} MorphScratch;

// An entry of D_800EA120_vertWork as the env-map UV functions write it.
typedef struct {
    u8 pad0[6];
    u16 uv;
} VertWorkUV;

struct ProjVertXY;

// D_800EA120_vertWork: a work buffer with one entry per vertex, written as env-map UVs or as one colour word each.
typedef union {
    VertWorkUV uv[0];
    u32 col[0];
} VertWork;

// Declared as `VertWork D_800EA120_vertWork` (roommodel.h declares `s32 D_800EA120_vertWork`): the shipped code in this
// file needs it.
extern VertWork D_800EA120_vertWork;

// Declared as `ProjVert D_800E7DC0_projVerts[]` (roommodel.h declares `s32 D_800E7DC0_projVerts[]`): the shipped code
// in this file needs it.
extern ProjVert D_800E7DC0_projVerts[];

static inline s32 clamp(s32 t) {
    s32 r;
    s32 c;
    if (t >= 0) { c = t; } else { c = t; }
    if (c >= 0) {
        r = t;
        if (c >= 0x40) r = 0x3F;
    } else {
        r = 0;
    }

    return r;
}

static inline s32 clampRigid(s32 t) {
    s32 r;

    if (t >= 0) {
        if (t < 0x40) r = t;
        else r = 0x3F;
    } else {
        r = 0;
    }

    return r;
}

// ---- Faces ---------------------------------------------------------------

// Finds the n-th prim with code `code` (0x2C FT4 or 0x3C GT4) in the model's prim list and copies its colour words (from obj->colours by the prim's colour indices) and uv words into a GPU packet; returns 1 if found. No callers.
s32 Model_CopyNthFace_80015F90(FaceModel *obj, FacePkt *pkt, s32 code, s32 n) {
    s32 k;
    s32 i;
    ModelPrims p;
    s32 cnt;
    s32 *v;

    k = 0;
    p.face = obj->prims;
    cnt = obj->model->primCount;
    v = obj->colours;

    for (i = 0; i < cnt; i++) {
        if (p.face->code == code) {
            if (k == n) {
                switch (code & 0xFC) {
                case 0x2C:
                    pkt->ft4.rgb0 = v[p.face->ci0];
                    pkt->ft4.uv0 = p.face->uv0;
                    pkt->ft4.uv1 = p.face->uv1;
                    pkt->ft4.uv2 = p.face->uv2;
                    pkt->ft4.uv3 = p.face->uv3;
                    return 1;
                case 0x3C:
                    pkt->gt4.rgb0 = v[p.face->ci0];
                    pkt->gt4.rgb1 = v[p.face->ci1];
                    pkt->gt4.rgb2 = v[p.face->ci2];
                    pkt->gt4.rgb3 = v[p.face->ci3];
                    pkt->gt4.uv0 = p.face->uv0;
                    pkt->gt4.uv1 = p.face->uv1;
                    pkt->gt4.uv2 = p.face->uv2;
                    pkt->gt4.uv3 = p.face->uv3;
                    return 1;
                }

                return 0;
            }

            k++;
        }

        p.w += p.face->len;
    }

    return 0;
}

// ---- Projection ----------------------------------------------------------

void RoomModel_Project_8001610C(RoomModel *model, MATRIX *m, s32 *out) {
    s32 i;
    s32 n;
    RoomVert *v;
    s32 xy0, xy1, xy2;

    i = 0;
    n = model->model->nverts;
    v = model->verts;
    gte_SetRotMatrix(m);
    gte_SetTransMatrix(m);
    xy0 = v[0].w.xy;
    xy1 = v[1].w.xy;
    xy2 = v[2].w.xy;

    for (; i < n; i += 3) {
        gte_ldVXY012(xy0, xy1, xy2);
        gte_ldVZ012r(&v[i]);
        gte_rtpt();
        xy0 = v[i + 3].w.xy;
        xy1 = v[i + 4].w.xy;
        xy2 = v[i + 5].w.xy;
        gte_stsxysz3c(out);
        out += 6;
    }
}

// A rigid model header as Model_ProjectRigid_800161E0 reads it: the vertex count.
void Model_ProjectRigid_800161E0(GadgetModel *mdl, MATRIX *m, s32 *out) {
    s32 i;
    s32 n;
    ProjVert *v;
    s32 xy0, xy1, xy2;

    i = 0;
    v = (ProjVert *)mdl->verts;
    gte_SetRotMatrix(m);
    gte_SetTransMatrix(m);
    n = mdl->model->vertCount;
    xy0 = v[0].sxy;
    xy1 = v[1].sxy;
    xy2 = v[2].sxy;

    for (; i < n; i += 3) {
        gte_ldVXY012(xy0, xy1, xy2);
        gte_ldVZ012r(&v[i]);
        gte_rtpt();
        xy0 = v[i + 3].sxy;
        xy1 = v[i + 4].sxy;
        xy2 = v[i + 5].sxy;
        gte_stsxysz3c(out);
        out += 6;
    }
}

#define SV1(d, qq) { SVECTOR *q = (qq); d.vx = x + (q)->vz; d.vy = y + (q)->vy; d.vz = z - (q)->vx; }
#define SV2(d, qq) { SVECTOR *q = (qq); d.vx = x - (q)->vx; d.vy = (q)->vy + y; d.vz = z - (q)->vz; }
#define SV3(d, qq) { SVECTOR *q = (qq); d.vx = x - (q)->vz; d.vy = (q)->vy + y; d.vz = (q)->vx + z; }
#define D1(d, q) { s32 a = (q)->vz, b = (q)->vy, c = (q)->vx; d.vx = x + a; d.vy = y + b; d.vz = z - c; }
#define D1A(d, q) { s32 a, b, c; ld_svzyx_m(q, a, b, c); d.vx = x + a; d.vy = y + b; d.vz = z - c; }
#define D2(d, q) d.vx = x - (q)->vx; d.vy = (q)->vy + y; d.vz = z - (q)->vz;
#define D3(d, q) d.vx = x - (q)->vz; d.vy = (q)->vy + y; d.vz = (q)->vx + z;
#define STORE(o) gte_stsxy3sz3_s8(o);
#define EP(d, qq, wofs) { w = *(s32 *)(wofs); vz = (qq)->vz; hi = w >> 16; w = (w << 16) >> 16; d.vx = x + w; d.vy = y + hi; d.vz = z + vz; }
#define EL(d, qq, wofs) { w2 = *(s32 *)(wofs); vz2 = (qq)->vz; hi2 = w2 >> 16; w2 = (w2 << 16) >> 16; w2 += x; d.vx = w2; w2 = hi2 + y; d.vy = w2; w2 = vz2 + z; d.vz = w2; }
#define s (sp.p)

void RoomModel_ProjectTurned_800162B4(RoomModel *o, ProjVert *out) {
    #ifdef APE_NATIVE
    TurnScratchPtr sp = { (TurnScratch *)((uintptr_t)psx_scratchpad + 0x3C8) };
    #else
    TurnScratchPtr sp = { (TurnScratch *)0x1F8003C8 };
    #endif
    SVECTOR *p;
    s32 n;
    s32 x, y, z;
    s32 i;
    s32 w, hi, vz;
    s32 w2, hi2, vz2;

    p = &o->verts->v;
    n = o->model->nverts;
    // dead store: the extra definition of x makes GCC load s->x..z as lhu + sign-extend
    // and changes the scheduling; needed for the byte match
    if (p) x = 0;
    x = s->x;
    y = s->y;
    z = s->z;
    // empty do/while(0): scheduling barrier that keeps the o->rotOrMtx load after the x/y/z loads; needed for the byte match
    do {} while (0);

    switch ((o->rotOrMtx >> 10) & 3) {
    case 1:
        D1(s->v[0], &p[0]);
        D1(s->v[1], &p[1]);
        D1A(s->v[2], &p[2]);

        for (i = 0; i < n; i += 3) {
            gte_ldv3_m(&s->v[0], &s->v[1], &s->v[2]);
            gte_rtpt();
            SV1(s->v[0], p + 3);
            SV1(s->v[1], p + 4);
            SV1(s->v[2], p + 5);
            STORE(out);
            out += 3;
            p += 3;
        }
        break;
    case 2:
        D2(s->v[0], &p[0]);
        D2(s->v[1], &p[1]);
        D2(s->v[2], &p[2]);

        for (i = 0; i < n; i += 3) {
            gte_ldv3_m(&s->v[0], &s->v[1], &s->v[2]);
            gte_rtpt();
            SV2(s->v[0], p + 3);
            SV2(s->v[1], p + 4);
            SV2(s->v[2], p + 5);
            STORE(out);
            out += 3;
            p += 3;
        }
        break;
    case 3:
        D3(s->v[0], &p[0]);
        D3(s->v[1], &p[1]);
        D3(s->v[2], &p[2]);

        for (i = 0; i < n; i += 3) {
            gte_ldv3_m(&s->v[0], &s->v[1], &s->v[2]);
            gte_rtpt();
            SV3(s->v[0], p + 3);
            SV3(s->v[1], p + 4);
            SV3(s->v[2], p + 5);
            STORE(out);
            out += 3;
            p += 3;
        }
        break;
    default:
        i = 0;
        EP(s->v[0], &p[0], &p[0].vx);
        EP(s->v[1], &p[1], &p[1].vx);
        EP(s->v[2], &p[2], &p[2].vx);

        for (; i < n; i += 3) {
            gte_ldv3c(&s->v[0]);
            gte_rtpt();
            EL(s->v[0], &p[i + 3], &p[i + 3].vx);
            EL(s->v[1], &p[i + 4], &p[i + 4].vx);
            EL(s->v[2], &p[i + 5], &p[i + 5].vx);
            STORE(out);
            out += 3;
        }
        break;
    }
}

#undef SV1
#undef SV2
#undef SV3
#undef D1
#undef D1A
#undef D2
#undef D3
#undef STORE
#undef EP
#undef EL
#undef s

void RoomModel_ProjectMorph_800168E8(RoomModel *a, s32 *out) {
    #ifdef APE_NATIVE
    MorphScratch *s = (MorphScratch *)((uintptr_t)psx_scratchpad + 0x3C8);
    #else
    MorphScratch *s = (MorphScratch *)0x1F8003C8;
    #endif
    RoomModelHdr *h;
    s32 n;
    u32 frame;
    u16 key;
    SVECTOR *p0;
    SVECTOR *p1;
    s32 i;
    s32 x, y, d;

    h = a->model;
    n = h->nverts;

    if (h->flags & ROOMMODEL_FRAME_BY_CODE) {
        frame = a->frame;
        key = frame >> 12;
        p0 = &a->verts[key * n].v;

        if (key == h->nkeys - 1) {
            p1 = &a->verts->v;
        } else {
            p1 = p0 + n;
        }
    } else {
        { u16 *tbl = (u16 *)((u32 *)h + h->tblofs); frame = tbl[a->frame + 1]; }
        key = frame >> 12;
        p0 = &a->verts[key * n].v;

        if (key == h->nkeys - 1) {
            p1 = &a->verts->v;
        } else {
            p1 = p0 + n;
        }
    }

    frame &= 0xFFF;

    for (i = 0; i < n; i++) {
        x = p0[i].vx;
        y = p1[i].vx;
        gte_lddp(frame);
        d = y - x;
        s->cur.vx = s->base.vx + x;
        gte_ldir1(d);
        x = p0[i].vy;
        y = p1[i].vy;
        d = y - x;
        s->cur.vy = s->base.vy + x;
        gte_ldir2(d);
        x = p0[i].vz;
        y = p1[i].vz;
        d = y - x;
        s->cur.vz = s->base.vz + x;
        gte_ldir3(d);
        gte_gpf12();
        gte_stmacv(x, y, d);
        s->cur.vx += x;
        s->cur.vy += y;
        s->cur.vz += d;
        gte_ldv0(&s->cur);
        gte_rtps();
        gte_stsxy(out);
        gte_stsz(out + 1);
        out += 2;
    }
}

// Projects the model's vertices to the screen with the GTE (RTPT), one bone
// group at a time with that bone's matrix, into D_800E7DC0_projVerts.
void Model_ProjectVerts_80016A80(SkinnedModel *mdl) {
    s32 i;
    s32 j;
    s32 n;
    s32 end;
    ProjVert *v;
    MATRIX *mats;
    ModelBone *g;
    ProjVert *out;
    s32 xy0;
    s32 xy1;
    s32 xy2;

    out = D_800E7DC0_projVerts;
    mats = mdl->boneMats;
    v = (ProjVert *)mdl->verts;
    n = mdl->model->boneCount;
    g = mdl->bones;

    for (j = 0; j < n; j++) {
        gte_SetRotMatrix(&mats[j + 1]);
        gte_SetTransMatrix(&mats[j + 1]);
        i = g[j].vertStart;
        end = i + g[j].vertCount;
        xy0 = v[i].sxy;
        xy1 = v[i + 1].sxy;
        xy2 = v[i + 2].sxy;

        for (; i < end; i += 3) {
            gte_ldVXY012(xy0, xy1, xy2);
            gte_ldVZ012r(&v[i]);
            gte_rtpt();
            xy0 = v[i + 3].sxy;
            xy1 = v[i + 4].sxy;
            xy2 = v[i + 5].sxy;
            //  three identical arms on ONE line (line notes would stop jump2
            // merging them); they raise the out pointer's alloc priority
            if (xy1 != 0) { gte_stsxysz3c(&out[i]); } else if (xy2 != 0) { gte_stsxysz3c(&out[i]); } else { gte_stsxysz3c(&out[i]); }
        }
    }
}

// ---- Env-map UVs ---------------------------------------------------------

void Model_EnvMapUVs_80016BB4(SkinnedModel *mdl) {
    VertWorkUV *out;
    SVECTOR *v;
    MATRIX *mats;
    s32 i, j, k, end;
    s32 x, y, z;
    s32 u, w, t;
    s32 q;

    out = D_800EA120_vertWork.uv;
    // the normals follow the vertices
    v = &mdl->verts[mdl->model->vertCount];
    mats = mdl->boneMats;

    for (j = 0; j < mdl->model->boneCount; j++) {
        gte_SetRotMatrix(&mats[j + 1]);
        gte_SetTransMatrix(&mats[j + 1]);
        k = mdl->bones[j].vertStart;
        end = k + mdl->bones[j].vertCount;
        for (i = k; i < end; i++) {
            gte_ldv0(&v[i]);
            gte_rtv0();
            gte_ReadMac3(z);
            gte_ReadMac2(y);
            gte_ReadMac1(x);
            z = abs(z);
            t = ((z * -(y * 40)) >> 24) + 31;
            q = clamp(t);
            t = x * 40;
            w = ((z * t) >> 24) + 31;
            { s32 r, c;

            if (w >= 0) { c = w; } else { c = w; }
            u = q;

            if (c >= 0) { r = w; if (c >= 0x40) r = 0x3F; } else { r = 0; }
            w = r; }
            out[i].uv = w | (u << 8);
        }
    }
}

void Model_EnvMapUVsRigid_80016D80(GadgetModel *mdl) {
    SVECTOR *v;
    VertWorkUV *out;
    s32 i;
    s32 x, y, z;
    s32 u, w, t;

    i = 0;
    out = D_800EA120_vertWork.uv;
    v = (SVECTOR *)((u32 *)mdl->model + *(u16 *)&mdl->model->normalOfs);

    for (; i < mdl->model->vertCount; i++) {
        gte_ldv0(&v[i]);
        gte_rtv0();
        gte_ReadMac3(z);
        gte_ReadMac2(y);
        gte_ReadMac1(x);
        z = abs(z);
        u = ((z * -(y * 40)) >> 24) + 31;
        u = clampRigid(u);
        t = x * 40;
        t = ((z * t) >> 24) + 31;
        w = clampRigid(t);
        out[i].uv = (u << 8) | w;
    }
}

// ---- Frames and the draw choice ------------------------------------------

void RoomModel_StepFrame_80016E88(RoomModel *rm) {
    RoomModelHdr *inner;
    u16 *ptr;
    u16 frame;
    u16 flags;
    u32 next;

    inner = rm->model;
    frame = rm->frame;
    flags = rm->animFlags;
    ptr = (u16 *)((u32 *)inner + inner->tblofs);
    next = frame + 1;

    if (!(flags & ROOMMODEL_ANIM_NO_STEP)) {
        if (*ptr < next) {
            next = 1;

            if (flags & ROOMMODEL_ANIM_HOLD_LAST) {
                next = frame;
            }
        }

        rm->frame = next;
    }
}

// The draw functions take the model's first three words (BoundModel, the start of SkinnedModel).
void Model_DrawEnvOrLit_80016EDC(void *ot, void *verts, SkinnedModel *mdl) {
    if (mdl->model->unkA != 0) {
        Model_EnvMapUVs_80016BB4(mdl);
        Model_DrawEnvMap_8001CE74(ot, verts, (BoundModel *)mdl);
    } else {
        Model_Draw_80017CF4(ot, verts, (BoundModel *)mdl);
    }
}

// ---- Room models, lighting and the G3 / G4 emitters ----------------------

// gte_SetTransVectorI (include/gte_extra.h): gte_SetTransVector with the SetTransMatrix interleave (lw,lw,ctc2,lw,ctc2,ctc2)
// gte_strgb_r (include/gte_extra.h): SWC2 RGB2 through a register operand, no memory clobber

#ifndef APE_NATIVE
//  RFC/GFC/BFC (control regs 21-23) written one at a time from a general
// register -- local, gte_extra.h style (gte_ldfcdir writes all three at once)
#define gte_ldRFC( r0 ) __asm__ volatile ( \
        "ctc2   %0, $21"                    \
        :                                   \
        : "r"( r0 ) )
#define gte_ldGFC( r0 ) __asm__ volatile ( \
        "ctc2   %0, $22"                    \
        :                                   \
        : "r"( r0 ) )
#define gte_ldBFC( r0 ) __asm__ volatile ( \
        "ctc2   %0, $23"                    \
        :                                   \
        : "r"( r0 ) )
#define gte_ldsxy012( r0, r1, r2 ) __asm__ volatile ( \
        "mtc2   %0, $12;"                             \
        "nop;"                                        \
        "mtc2   %1, $13;"                             \
        "nop;"                                        \
        "mtc2   %2, $14"                              \
        :                                             \
        : "r"( r0 ), "r"( r1 ), "r"( r2 ) )
#define gte_ldsz1_m( r0 ) __asm__ volatile ( "lwc2   $17, %0" : : "m"( *(r0) ) )
#define gte_ldsz2_m( r0 ) __asm__ volatile ( "lwc2   $18, %0" : : "m"( *(r0) ) )
#define gte_ldsz3_m( r0 ) __asm__ volatile ( "lwc2   $19, %0" : : "m"( *(r0) ) )
#define gte_ldrgb0_m( r0 ) __asm__ volatile ( "lwc2   $20, %0" : : "m"( *(r0) ) )
#define gte_ldrgb1_m( r0 ) __asm__ volatile ( "lwc2   $21, %0" : : "m"( *(r0) ) )
#define gte_ldrgb2_m( r0 ) __asm__ volatile ( "lwc2   $22, %0" : : "m"( *(r0) ) )
#define gte_stotz_m( r0 ) __asm__ volatile ( "swc2   $7, %0" : "=m"( *(r0) ) )
#endif

// The scratchpad (0x1F800000) as RoomModels_Draw_80016F54 sets it up for the emitters.
typedef struct RoomDrawScratch {
    u8 pad0[0x3C0];
    u16 fogScale;                       // copy of D_800EC060_roomGrid.fogScale for the prim emitters
    u16 fogStart;                       // copy of D_800EC060_roomGrid.fogStart
    u16 unk3C4;                         // clut offset the emitters add to textured prims (0 here)
    u16 unk3C6;
    union {
        SVECTOR s;
        struct { u32 xy; u32 zm; } w;   // a room model's position words: x/y, then z and its area mask
        struct { s16 x, y, z; u16 mask; } h;
    } v;

    VECTOR p;
    MATRIX m;
} RoomDrawScratch;

// The scratchpad (0x1F800000) as Model_Draw_80017CF4 and Model_DrawWithClut_80017DB4 fill it: the lit colours, then the emitters' settings.
typedef struct EmitScratch {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u16 clutOffset;                     // added into each textured prim's clut (clutOffset << 16 onto the u0/v0/clut word) by the emitters
    u16 uvOffset;                       // added to each vertex's u/v halfword by Model_EmitGT4 (low byte u, high byte v; Radar_UpdateGadget scrolls v by the frame counter)
    s8 pad3C8[0x3F4 - 0x3C8];
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
} EmitScratch;

// The scratchpad (0x1F800000) as Model_DrawFlags0_80017E7C sets it.
typedef struct {
    u8 pad0[0x3C4];
    u16 clutOffset;                     // added into each textured prim's clut (clutOffset << 16 onto the u0/v0/clut word) by the emitters
    u16 uvOffset;                       // added to each vertex's u/v halfword by Model_EmitGT4 (low byte u, high byte v; Radar_UpdateGadget scrolls v by the frame counter)
    u8 pad1[0x2C];
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
} Flags0Scratch;

// The scratchpad (0x1F800000) as RoomModel_Draw_80017F1C fills it.
typedef struct {
    u32 cols[0xF0];
    u16 fogScale;                       // copy of D_800EC060_roomGrid.fogScale for the prim emitters
    u16 fogStart;                       // copy of D_800EC060_roomGrid.fogStart
    u16 unk3C4;                         // clut offset the emitters add to textured prims (0 here)
    u16 unk3C6;
    s8 pad3C8[0x3F4 - 0x3C8];
    u8 unk3F4;                          // emit flags the prim emitters test (arg3 here)
} RoomColourScratch;

// A face's fog treatment, from the code: EmitTex3Scratch.mode in Model_EmitFT3 / GT3 and the clip byte of the G4 / FT4
// / GT4 scratch. NONE: drawn as a plain prim; it is NONE when every vertex z is at or before the fog start, when every
// one is fully fogged, or when emit bit 1 is set, and while bit 1 is clear a NONE face past fogStart is not drawn.
// SHADE: in the fog band, drawn as a depth-cued gouraud prim (FT3 / GT3 / FT4 / GT4 also make it semi-transparent
// unless EMIT_FLAG_NO_FOG_BLEND is set or the face already is). OVERLAY (tested as & 2, never set alone): a
// semi-transparent depth-cued fog polygon is also drawn over it; FT3 / GT3 / FT4 / GT4 set it with SHADE only when
// EMIT_FLAG_NO_FOG_BLEND is clear, the face is not semi-transparent and its data byte (the one that picks its blend
// mode) is nonzero. Model_EmitG4 sets only NONE and SHADE.
#define EMIT_FOG_NONE 0
#define EMIT_FOG_SHADE 1
#define EMIT_FOG_OVERLAY 2

// The scratchpad (0x1F800000) as Model_EmitG3_80018270 uses it.
typedef struct {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u8 pad3C4[4];
    ByteWord ci;
    SxyWord sxy[3];
    u8 pad3D8[4];
    s32 otz;
    s32 opz;
    u8 pad3E4[4];
    ByteWord w0;
    union { volatile u16 h[4]; u32 w[2]; } idx; // volatile: each read is a fresh lhu sign-extended with sll/sra (combine cannot fold a volatile load into lh); needed for the byte match
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
} EmitG3Scratch;

// EmitG3Scratch's address, kept as a pointer or an integer.
#ifdef APE_NATIVE
typedef union { EmitG3Scratch *p; uintptr_t i; } EmitG3ScratchPtr;
#else
typedef union { EmitG3Scratch *p; u32 i; } EmitG3ScratchPtr;
#endif

// The scratchpad (0x1F800000) as Model_EmitG4_80018624 uses it.
typedef struct {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u8 pad3C4[4];
    ByteWord ci;
    SxyWord sxy[4];
    s32 otz;
    s32 opz;
    s32 opz2;
    ByteWord w0;
    union { volatile u16 h[4]; u32 w[2]; } idx; // volatile: each read is a fresh lhu sign-extended with sll/sra (combine cannot fold a volatile load into lh); needed for the byte match
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
    u8 clip;                            // EMIT_FOG_* (the face's fog treatment)
} EmitG4Scratch;

// EmitG4Scratch's address, kept as a pointer or an integer.
#ifdef APE_NATIVE
typedef union { EmitG4Scratch *p; uintptr_t i; } EmitG4ScratchPtr;
#else
typedef union { EmitG4Scratch *p; u32 i; } EmitG4ScratchPtr;
#endif

// The MATRIX block in front of D_800E7DC0_projVerts: D_800E7980_viewMatrix, D_800E79A0_lightColorSaved and the
// 32 D_800E79C0_roomModelMats, so projVerts - VIEW_MATRIX_BLOCK_LEN matrices is the view matrix again.
#define VIEW_MATRIX_BLOCK_LEN 34
struct ProjVertZ;

PrimHeadCI *Model_EmitG3_80018270(u32 *ot0, PrimHeadCI *p, ProjVert *v);
PrimHeadCI *Model_EmitG4_80018624(u32 *ot, PrimHeadCI *p, ProjVert *v);
PrimF3 *Model_EmitF3_80018EC0(u32 *ot, PrimF3 *p, ProjVert *v);
PrimTex *Model_EmitFT3_8001980C(u32 *ot, PrimTex *p, ProjVert *v);
PrimHeadCI *Model_EmitF4_800191F8(u32 *ot, PrimHeadCI *p, ProjVert *v);
PrimTex *Model_EmitFT4_8001A5B8(u32 *ot, PrimTex *p, struct ProjVertZ *v);
PrimTex *Model_EmitGT3_80019DFC(u32 *ot, PrimTex *p, ProjVert *v);
PrimTex *Model_EmitGT4_8001B3EC(u32 *ot, PrimTex *p, struct ProjVertZ *v);

void RoomModels_Draw_80016F54(void) {
    u32 *base;
    s32 far;
    s32 fl;
    s32 i;
    s32 mask;
    u32 w;
    void *cam;
    s32 r;
    s32 z;
    s32 d;
    s32 t;
    void *pv;
#ifdef APE_NATIVE
    Game *st;
#else
    GameHi *st;
#endif
    MATRIX *vm; // the view matrix for case 3; never gets a register, so each use reloads the constant

    base = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    far = D_800EC060_roomGrid.modelFarZ;
#ifdef APE_NATIVE
    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
#else
    SetRotMatrix((MATRIX *)D_800E7DC0_projVerts - VIEW_MATRIX_BLOCK_LEN);
    SetTransMatrix((MATRIX *)D_800E7DC0_projVerts - VIEW_MATRIX_BLOCK_LEN);
#endif
    {
    #ifdef APE_NATIVE
    RoomDrawScratch *sc = (RoomDrawScratch *)(uintptr_t)psx_scratchpad;
    #else
    RoomDrawScratch *sc = (RoomDrawScratch *)0x1F800000;
    #endif
    sc->unk3C6 = 0;
    sc->unk3C4 = 0;
    i = D_800EC410_game.modelCount - 1;
    sc->fogScale = D_800EC060_roomGrid.fogScale;
    sc->fogStart = D_800EC060_roomGrid.fogStart;
    mask = Room_AreaMaskAt_8004628C(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ, 1);
    mask |= Room_AreaMaskAt_8004628C(D_800EC410_game.cameraEye.vx, D_800EC410_game.cameraEye.vy, D_800EC410_game.cameraEye.vz, 1);
    fl = D_800EC410_game.roomHeader->flags & ROOMFILE_NO_FOG_BLEND;

    while (i >= 0) {
        // set per model so loop.c hoists its %hi first (the case 3 %hi then merges into it)
        vm = &D_800E7980_viewMatrix;
        w = D_800B4E24_roomModels[i].model->flags;

        if (!(D_800B4E24_roomModels[i].areaMask & mask)) {
            i--;
            continue;
        }

        switch (w & ROOMMODEL_TYPE_MASK) {
        case ROOMMODEL_TYPE_CAMERA_XZ:
        case ROOMMODEL_TYPE_CAMERA:
            {
            void *cam45;
            s32 four;
            four = ROOMMODEL_TYPE_CAMERA_XZ;
            st = &D_800F4410_gameHi;
            // the do/while(0) nest only shifts loop.c's hoisting thresholds; needed for the byte match
#ifdef APE_NATIVE
            do { do { cam45 = D_800E7DC0_projVerts; } while (0); } while (0);
#else
            do { do { cam45 = &D_800E7980_viewMatrix + VIEW_MATRIX_BLOCK_LEN; } while (0); } while (0);
#endif

            do {
                gte_SetTransMatrix(&D_800AE920_identityMatrix);
                sc->v.s.vz = 0;
                sc->v.s.vy = 0;
                sc->v.s.vx = 0;

                if ((w & ROOMMODEL_TYPE_MASK) == four) {
                    sc->v.s.vy = -(u16)st->cameraEye.vy;
                } else {
                    sc->v.s.vy = 0;
                }

                sc->fogScale = 0;
                RoomModel_ProjectTurned_800162B4(&D_800B4E24_roomModels[i], cam45);
                Model_DrawFlags7_8001A434(base + 0xFFF, cam45, &D_800B4E24_roomModels[i]);
                // same address as &D_800E7980_viewMatrix; the other symbol keeps this %hi local (built in a0)
#ifdef APE_NATIVE
                SetTransMatrix(&D_800E7980_viewMatrix);
#else
                SetTransMatrix((MATRIX *)D_800E7DC0_projVerts - VIEW_MATRIX_BLOCK_LEN);
#endif
                i--;
                if (i < 0) {
                    break;
                }

                w = D_800B4E24_roomModels[i].model->flags;
            } while ((w & ROOMMODEL_TYPE_MASK) - ROOMMODEL_TYPE_CAMERA_XZ < 2);

            sc->fogScale = D_800EC084_fogScale;
            }
            break;
        case 0:
        default:
            do { void *camL;

                sc->v.w.zm = *(u32 *)&D_800B4E24_roomModels[i].posZ;

                if (sc->v.h.mask & mask) {
                    sc->v.w.xy = *(u32 *)&D_800B4E24_roomModels[i].posX;
                    gte_ldv0(&sc->v);
                    gte_rtv0tr();
                    // do/while(0) nest: loop depth only, for loop.c's hoisting thresholds; needed for the byte match
                    if (w & 0x1000) {
                        #ifdef APE_NATIVE
                        do { do { camL = (void *)((uintptr_t)psx_scratchpad + 0x80); } while (0); } while (0);
                        #else
                        do { do { camL = (void *)0x1F800080; } while (0); } while (0);
                        #endif
                    } else {
                        camL = D_800E7DC0_projVerts;
                    }

                    gte_stlvnl(&sc->p);
                    { s32 z;
                    r = (w >> 28) << 9;
                    t = r + 0x200;
                    z = sc->p.vz;
                    d = z + t;
                    if (d >= 0 && d >= sc->p.vx * 2 && d >= -sc->p.vx * 2 && d >= sc->p.vy * 3 &&
                        d >= -sc->p.vy * 3 && (far >= z - r || (w & 0xF00) == 0xF00)) {
                        if ((w & (ROOMMODEL_COLOR_ANIM | ROOMMODEL_MORPH)) && !(w & ROOMMODEL_FRAME_BY_CODE)) {
                            RoomModel_StepFrame_80016E88(&D_800B4E24_roomModels[i]);
                        }

                        if (w & ROOMMODEL_MORPH) {
                            RoomModel_ProjectMorph_800168E8(&D_800B4E24_roomModels[i], camL);
                        } else {
                            RoomModel_ProjectTurned_800162B4(&D_800B4E24_roomModels[i], camL);
                        }

                        RoomModel_Draw_80017F1C(base + ((w >> 14) & 0x3C), camL, &D_800B4E24_roomModels[i], fl | ((w >> 24) & 0xF));
                    }
                    }
                }

                i--;
                if (i < 0) {
                    break;
                }

                w = D_800B4E24_roomModels[i].model->flags;
            } while ((w & ROOMMODEL_TYPE_MASK) == 0);
            break;
        case 7: {
            s32 off = i * ROOMMODEL_STRIDE;
            do {

                sc->v.w.zm = *(u32 *)&(*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posZ;

                if (sc->v.h.mask & mask) {
                    sc->v.w.xy = *(u32 *)&(*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posX;
                    gte_ldv0(&sc->v);
                    gte_rtv0tr();
                    gte_stlvnl(&sc->p);
                    z = sc->p.vz;
                    d = z + ((w >> 28) << 9);
                    // goto next7: folding these tests into the frustum if inverts the
                    // first branch (bgez/j instead of bltz) -- needed for the byte match
                    if ((w & 0xF00) == 0xF00) {
                        if (d < 0) {
                            goto next7;
                        }
                    } else if (d < 0 || far < z) {
                        goto next7;
                    }

                    if (d >= sc->p.vx * 2 && d >= -sc->p.vx * 2 && d >= sc->p.vy * 3 && d >= -sc->p.vy * 3) {
                        if (w & 0x1000) {
                            #ifdef APE_NATIVE
                            cam = (void *)((uintptr_t)psx_scratchpad + 0x80);
                            #else
                            cam = (void *)0x1F800080;
                            #endif
                        } else {
                            cam = D_800E7DC0_projVerts;
                        }

                        RoomModel_ProjectTurned_800162B4((RoomModel *)((u8 *)D_800B4E24_roomModels + off), cam);
                        RoomModel_Draw_80017F1C(base + 4, cam, (RoomModel *)((u8 *)D_800B4E24_roomModels + off), fl);
                    }
                }

            next7:
                off -= ROOMMODEL_STRIDE;
                i--;
                if (i < 0) {
                    break;
                }

                w = (*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).model->flags;
            } while ((w & ROOMMODEL_TYPE_MASK) == 0);
            }
            break;
        case 1:
            pv = &sc->p;
            { s32 off = i * ROOMMODEL_STRIDE;
            do {

                sc->v.w.zm = *(u32 *)&(*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posZ;

                if (sc->v.h.mask & mask) {
                    sc->v.w.xy = *(u32 *)&(*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posX;
                    gte_ldv0(&sc->v);
                    gte_rtv0tr();
                    gte_stlvnl(pv);
                    d = sc->p.vz + ((w >> 28) << 9);
                    if (d >= 0 && far >= d && d >= sc->p.vx * 2 && d >= -sc->p.vx * 2 &&
                        d >= sc->p.vy * 3 && d >= -sc->p.vy * 3) {
                        gte_SetRotMatrix(&D_800AF180_aspectMatrix);
                        gte_SetTransVectorI(pv);
                        sc->v.s.vz = 0;
                        sc->v.s.vy = 0;
                        sc->v.s.vx = 0;

                        if (w & 0x1000) {
                            #ifdef APE_NATIVE
                            cam = (void *)((uintptr_t)psx_scratchpad + 0x80);
                            #else
                            cam = (void *)0x1F800080;
                            #endif
                        } else {
                            cam = D_800E7DC0_projVerts;
                        }

                        RoomModel_ProjectTurned_800162B4((RoomModel *)((u8 *)D_800B4E24_roomModels + off), cam);
                        RoomModel_Draw_80017F1C(base, cam, (RoomModel *)((u8 *)D_800B4E24_roomModels + off), fl | ((w >> 24) & 0xF));
                        gte_SetRotMatrix(&D_800E7980_viewMatrix);
                        gte_SetTransMatrix(&D_800E7980_viewMatrix);
                    }
                }

                off -= ROOMMODEL_STRIDE;
                i--;
                if (i < 0) {
                    break;
                }

                w = (*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).model->flags;
            } while ((w & ROOMMODEL_TYPE_MASK) == 1);
            }
            break;
        case 8:
            pv = &sc->p;
            { s32 off = i * ROOMMODEL_STRIDE;
            do {

                sc->v.w.zm = *(u32 *)&(*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posZ;

                if (sc->v.h.mask & mask) {
                    sc->v.w.xy = *(u32 *)&(*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posX;
                    gte_ldv0(&sc->v);
                    gte_rtv0tr();
                    gte_stlvnl(pv);
                    { s32 zz = sc->p.vz;
                    d = zz + ((w >> 28) << 9);
                    if (d >= 0 && far >= zz && d >= sc->p.vx * 2 && d >= -sc->p.vx * 2 &&
                        d >= sc->p.vy * 3 && d >= -sc->p.vy * 3) {
                        gte_SetRotMatrix(&D_800EC090_viewCameraRotMatrix);
                        gte_SetTransVectorI(pv);
                        sc->v.s.vz = 0;
                        sc->v.s.vy = 0;
                        sc->v.s.vx = 0;

                        if (w & 0x1000) {
                            #ifdef APE_NATIVE
                            cam = (void *)((uintptr_t)psx_scratchpad + 0x80);
                            #else
                            cam = (void *)0x1F800080;
                            #endif
                        } else {
                            cam = D_800E7DC0_projVerts;
                        }

                        RoomModel_ProjectTurned_800162B4((RoomModel *)((u8 *)D_800B4E24_roomModels + off), cam);
                        RoomModel_Draw_80017F1C(base, cam, (RoomModel *)((u8 *)D_800B4E24_roomModels + off), fl | ((w >> 24) & 0xF));
                        gte_SetRotMatrix(&D_800E7980_viewMatrix);
                        gte_SetTransMatrix(&D_800E7980_viewMatrix);
                    }
                }
                }

                off -= ROOMMODEL_STRIDE;
                i--;
                if (i < 0) {
                    break;
                }

                w = (*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).model->flags;
            } while ((w & ROOMMODEL_TYPE_MASK) == 8);
            }
            break;
        case ROOMMODEL_TYPE_OWN_MATRIX:
            pv = &sc->m;
            { s32 off = i * ROOMMODEL_STRIDE;
            do {

                sc->v.w.zm = *(u32 *)&(*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posZ;

                if (sc->v.h.mask & mask) {
                    sc->v.w.xy = *(u32 *)&(*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posX;
                    gte_ldv0(&sc->v);
                    gte_rtv0tr();
                    gte_stlvnl(&sc->p);
                    { s32 zz = sc->p.vz;
                    d = zz + ((w >> 28) << 9);
                    if (d >= 0 && far >= zz && d >= sc->p.vx * 2 && d >= -sc->p.vx * 2 &&
                        d >= sc->p.vy * 3 && d >= -sc->p.vy * 3) {
                        sc->m = *(MATRIX *)(*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).rotOrMtx;
                        sc->m.t[0] = (*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posX;
                        sc->m.t[1] = (*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posY;
                        sc->m.t[2] = (*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).posZ;
                        CompMatrix(&D_800E7980_viewMatrix, pv, pv);

                        if ((w & (ROOMMODEL_COLOR_ANIM | ROOMMODEL_FRAME_BY_CODE)) == ROOMMODEL_COLOR_ANIM) {
                            RoomModel_StepFrame_80016E88((RoomModel *)((u8 *)D_800B4E24_roomModels + off));
                        }

                        if (w & 0x1000) {
                            #ifdef APE_NATIVE
                            cam = (void *)((uintptr_t)psx_scratchpad + 0x80);
                            #else
                            cam = (void *)0x1F800080;
                            #endif
                        } else {
                            cam = D_800E7DC0_projVerts;
                        }

                        RoomModel_Project_8001610C((RoomModel *)((u8 *)D_800B4E24_roomModels + off), &sc->m, cam);
                        RoomModel_Draw_80017F1C(base + ((w >> 14) & 0x3C), cam, (RoomModel *)((u8 *)D_800B4E24_roomModels + off), fl | ((w >> 24) & 0xF));
                        SetRotMatrix(vm);
                        SetTransMatrix(vm);
                    }
                }
                }

                off -= ROOMMODEL_STRIDE;
                i--;
                if (i < 0) {
                    break;
                }

                w = (*(RoomModel *)(off + PTOI(u32, D_800B4E24_roomModels))).model->flags;
            } while ((w & ROOMMODEL_TYPE_MASK) == ROOMMODEL_TYPE_OWN_MATRIX);
            }
            break;
        case 16:
            pv = &sc->v;
            do { s32 *gp0;
                sc->v.w.zm = *(u32 *)&D_800B4E24_roomModels[i].posZ;
                gp0 = (s32 *)&D_800EC410_game.frame;
                sc->v.w.xy = *(u32 *)&D_800B4E24_roomModels[i].posX;
                gte_ldv0(pv);
                gte_rtv0tr();
                gte_stlvnl(&sc->p);
                { s32 zz = sc->p.vz;
                d = zz + ((w >> 28) << 9);
                if (d >= 0 && far >= zz && d >= sc->p.vx * 2 && d >= -sc->p.vx * 2 &&
                    d >= sc->p.vy * 3 && d >= -sc->p.vy * 3 && (*gp0 & 1)) {
                    Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&D_800B4E24_roomModels[i].posX);
                }
                }

                i--;
                if (i < 0) {
                    break;
                }

                w = D_800B4E24_roomModels[i].model->flags;
            } while ((w & ROOMMODEL_TYPE_MASK) == 16);
            break;
        }
    }
    }
}

// Lights the model's vertex colours (GTE colour calc into the scratchpad) and
// emits its polygons into ordering table `ot` via Model_EmitPrims.
// A model header as Model_Draw_80017CF4 and Model_DrawWithClut_80017DB4 read it: the colour count.
// ModelHdr fields as Model_Draw_80017CF4 and Model_DrawWithClut_80017DB4 use them:
//   colourCount: colour count
void Model_Draw_80017CF4(void *ot, void *verts, BoundModel *mdl) {
    EmitScratch *s;
    CVECTOR *src;
    ModelPrims p;
    s32 i;
    s32 n;

    #ifdef APE_NATIVE
    s = (EmitScratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (EmitScratch *)0x1F800000;
    #endif
    n = mdl->model->colourCount;
    p.h = mdl->prims;
    src = mdl->colours;

    for (i = 0; i < n; i++) {
        gte_ldirv(0x1000, 0, 0);
        gte_ldrgb(&src[i]);
        gte_cc();
        gte_strgb(&s->cols[i]);
    }

    s->uvOffset = 0;
    s->clutOffset = 0;
    s->emitFlags = EMIT_FLAG_NO_SUBDIV;
    s->fogScale = D_800EC060_roomGrid.fogScale;
    s->fogStart = D_800EC060_roomGrid.fogStart;
    Model_EmitPrims_800180D8(ot, p, verts);
}

// Model_Draw_80017CF4 with emit flags 6 (scratch +0x3F4) and clut offset clut (scratch +0x3C4, added into each textured prim's clut word). Callers: Monkey_Draw (lampClut + variant, or 0 at lod 3), Capture_Draw, Title_DrawScene, MessageObj_DrawAll_80071A58.
void Model_DrawWithClut_80017DB4(void *ot, void *verts, BoundModel *mdl, s32 clut) {
    EmitScratch *s;
    CVECTOR *src;
    ModelPrims p;
    s32 i;
    s32 n;

    #ifdef APE_NATIVE
    s = (EmitScratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (EmitScratch *)0x1F800000;
    #endif
    p.h = mdl->prims;
    s->uvOffset = 0;
    s->clutOffset = clut;
    s->emitFlags = EMIT_FLAG_NO_SUBDIV | EMIT_FLAG_NO_FOG_BLEND;
    s->fogScale = D_800EC060_roomGrid.fogScale;
    s->fogStart = D_800EC060_roomGrid.fogStart;
    n = mdl->model->colourCount;
    src = mdl->colours;

    for (i = 0; i < n; i++) {
        gte_ldirv(0x1000, 0, 0);
        gte_ldrgb(&src[i]);
        gte_cc();
        gte_strgb(&s->cols[i]);
    }

    Model_EmitPrims_800180D8(ot, p, verts);
}

// Like RoomModel_Draw's non-animated path: lights header +0xE vertex colours into the scratchpad with emit mode 0, then Model_EmitPrims. Callers: Effect_UpdateDebris, bns.0B0000.
void Model_DrawFlags0_80017E7C(void *ot, MATRIX *verts, RoomModel *model) {
    Flags0Scratch *scr;
    u32 *src;
    u32 *dst;
    s32 i;
    s32 n;
    ModelPrims prims;

    prims.h = model->prims;
    #ifdef APE_NATIVE
    scr = (Flags0Scratch *)(uintptr_t)psx_scratchpad;
    #else
    scr = (Flags0Scratch *)0x1F800000;
    #endif
    scr->emitFlags = 0;
    scr->uvOffset = 0;
    scr->clutOffset = 0;

    n = model->model->count;
    src = model->colors;
#ifdef APE_NATIVE
    if (!src || (uintptr_t)src < 0x100000000ULL) src = model->model->colours;
#endif
    #ifdef APE_NATIVE
    dst = (u32 *)(uintptr_t)psx_scratchpad;
    #else
    dst = (u32 *)0x1F800000;
    #endif

    for (i = 0; i < n; i++) {
        gte_ldirv(0x1000, 0, 0);
        gte_ldrgb(&src[i]);
        gte_cc();
        gte_strgb(&dst[i]);
    }

    Model_EmitPrims_800180D8(ot, prims, verts);
}

void RoomModel_Draw_80017F1C(void *ot, void *verts, RoomModel *m, s32 emitFlags) {
    RoomColourScratch *s;
    RoomModelHdr *h;
    ModelPrims prims;
    u32 *a;
    u32 *b;
    u32 c;
    u32 k;
    u16 f;
    s32 i;
    s32 n;

    prims.h = m->prims;
    h = m->model;
    #ifdef APE_NATIVE
    s = (RoomColourScratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (RoomColourScratch *)0x1F800000;
    #endif
    #ifdef APE_NATIVE
    ((RoomColourScratch *)(uintptr_t)psx_scratchpad)->unk3F4 = emitFlags;
    #else
    ((RoomColourScratch *)0x1F800000)->unk3F4 = emitFlags;
    #endif
    s->unk3C6 = 0;
    s->unk3C4 = 0;

    if (h->flags & ROOMMODEL_COLOR_ANIM) {
        u16 *tbl = (u16 *)((u32 *)h + h->tblofs);
        u32 fr = m->frame;

        if (h->flags & ROOMMODEL_FRAME_BY_CODE) {
            k = fr;
        } else {
            k = tbl[fr + 1];
        }

        f = k >> 12;
        a = &m->colors[f * h->count];

        if (f == h->nframes - 1) {
            b = m->colors;
        } else {
            b = &a[h->count];
        }

        k &= 0xFFF;
        n = h->count;
        for (i = 0; i < n; i++) {
            c = *b;
            gte_ldRGB(*a);
            { u32 t; t = (c << 4) & 0xFF0; gte_ldRFC(t);
            t = (c >> 4) & 0xFF0; gte_ldGFC(t);
            t = (c >> 12) & 0xFF0; gte_ldBFC(t); }
            gte_lddp_n(k);
            gte_dpcs();
            a++;
            b++;
            gte_strgb(&s->cols[i]);
        }

        gte_ldRFC(D_800EC060_roomGrid.fogColour.r);
        gte_ldGFC(D_800EC060_roomGrid.fogColour.g);
        gte_ldBFC(D_800EC060_roomGrid.fogColour.b);
    } else {
        {
        u32 *cc = m->colors;
#ifdef APE_NATIVE
        if (!cc || (uintptr_t)cc < 0x100000000ULL) {
            cc = m->model->colours;
        }
#endif

        for (i = 0; i < h->count; i++) {
            gte_ldirv(0x1000, 0, 0);
            gte_ldrgb(&cc[i]);
            gte_cc();
            gte_strgb_r(&s->cols[i]);
        }
        }
    }

    Model_EmitPrims_800180D8(ot, prims, verts);
}

// Emits a model's polygons from projected vertices into an ordering table.
void Model_EmitPrims_800180D8(void *ot, ModelPrims p, void *verts) {
    s32 code;

    code = p.h->w0.b.code & 0xFC;
    gte_ldRFC(0);
    gte_ldGFC(0);
    gte_ldBFC(0);

    if (code == 0x24) {
        p.tex = Model_EmitFT3_8001980C(ot, p.tex, verts);
        code = p.h->w0.b.code & 0xFC;
    }

    if (code == 0x2C) {
        p.tex = Model_EmitFT4_8001A5B8(ot, p.tex, verts);
        code = p.h->w0.b.code & 0xFC;
    }

    if (code == 0x34) {
        p.tex = Model_EmitGT3_80019DFC(ot, p.tex, verts);
        code = p.h->w0.b.code & 0xFC;
    }

    if (code == 0x3C) {
        p.tex = Model_EmitGT4_8001B3EC(ot, p.tex, verts);
        code = p.h->w0.b.code & 0xFC;
    }

    gte_ldRFC(D_800EC060_roomGrid.fogColour.r);
    gte_ldGFC(D_800EC060_roomGrid.fogColour.g);
    gte_ldBFC(D_800EC060_roomGrid.fogColour.b);

    if (code == 0x20) {
        p.f3 = Model_EmitF3_80018EC0(ot, p.f3, verts);
        code = p.h->w0.b.code & 0xFC;
    }

    if (code == 0x28) {
        p.ci = Model_EmitF4_800191F8(ot, p.ci, verts);
        code = p.h->w0.b.code & 0xFC;
    }

    if (code == 0x30) {
        p.ci = Model_EmitG3_80018270(ot, p.ci, verts);
        code = p.h->w0.b.code & 0xFC;
    }

    if (code == 0x38) {
        Model_EmitG4_80018624(ot, p.ci, verts);
    }
}

#define s (sp.p)

// Where field f of packet type T lies from the packet's code byte, which the gouraud emitters keep their cursor cp at
// (the tag's len byte is AT_CODE(T, tag) + 3). With a draw-mode word in front, cp moves one word on and the poly
// follows it, the word standing in its r0 slot.
#define AT_CODE(T, f) ((s32)offsetof(T, f) - (s32)offsetof(T, code))

PrimHeadCI *Model_EmitG3_80018270(u32 *ot0, PrimHeadCI *p, ProjVert *v) {
    #ifdef APE_NATIVE
    EmitG3ScratchPtr sp = { (EmitG3Scratch *)(uintptr_t)psx_scratchpad };
    #else
    EmitG3ScratchPtr sp = { (EmitG3Scratch *)0x1F800000 };
    #endif
    PacketPtr prim;
    u8 *cp; // the packet's code byte (prim + 7): the packet is written at offsets from it, as the register held that address; needed for the byte match
    u32 w0, w1;
    u32 a, b, c;
    s32 x0; s16 x2;
    s16 y2; s32 y0;
    s32 mn, mx;
    s32 t;
    s32 i0, i1, i2;
    s32 c0, c1, c2;

    prim.b = (u8 *)D_800EC414_gamePrim;
    cp = &prim.g3->code;
    // the primitive loop is built from goto loop / goto test rather than while/do-while,
    // so loop.c does not strength-reduce it; needed for the byte match
loop:
    do {
        w0 = p->h.w1;
        w1 = p->h.w2;
        a = w0 & 0xFFFF;
        b = w0 >> 16;
        s->idx.w[0] = w0;
        a = v[a].sxy;
        b = v[b].sxy;
        c = w1 & 0xFFFF;
        s->idx.w[1] = w1;
        c = v[c].sxy;
        gte_ldsxy012(a, b, c);
        s->sxy[0].w = a;
        s->sxy[1].w = b;
        s->sxy[2].w = c;
        gte_nclip_b();
        x0 = s->sxy[0].d.vx;
        i0 = s->sxy[1].d.vx;
        x2 = s->sxy[2].d.vx;
        mn = x2;

        if (i0 < x0) {
            mx = mn;
            if (mx < x0) mx = x0;

            if (i0 < mn) mn = i0;
        } else {
            mx = mn;
            if (mx < i0) mx = i0;

            if (x0 < mn) mn = x0;
        }

        if (mx < 0 || mn > MODEL_CULL_X) goto skip;
        x0 = s->sxy[0].d.vy;
        i0 = s->sxy[1].d.vy;
        y2 = s->sxy[2].d.vy;
        mn = y2;

        if (i0 < x0) {
            mx = mn;
            if (mx < x0) mx = x0;

            if (i0 < mn) mn = i0;
        } else {
            mx = mn;
            if (mx < i0) mx = i0;

            if (x0 < mn) mn = x0;
        }

        if (mx < 0 || mn > 0x100) goto skip;
        gte_stopz(&s->opz);
        i0 = (s16)s->idx.h[0];
        i1 = (s16)s->idx.h[1];
        i2 = (s16)s->idx.h[2];
        gte_ldsz1_m(&v[i0].sz);
        gte_ldsz2_m(&v[i1].sz);
        gte_ldsz3_m(&v[i2].sz);
        gte_avsz3();
        gte_stotz_m(&s->otz);

        if (s->opz < 0) goto skip;

        if (s->otz < 0x1B) goto skip;

        if (!(s->emitFlags & 1) && s->otz - s->fogStart > 0x100) {
        skip:
            p++;
            goto test;
        }

        s->w0.w = p->h.w0.w;
        s->ci.w = p->unkC.w;
        y0 = s->ci.b[0];
        c1 = s->ci.b[1];
        c2 = s->ci.b[2];
        gte_ldrgb0_m(&s->cols[y0]);
        gte_ldrgb1_m(&s->cols[c1]);
        gte_ldrgb2_m(&s->cols[c2]);

        if (!(s->emitFlags & EMIT_FLAG_NO_FOG_BLEND) && s->fogStart < s->otz) {
            s->w0.b[3] |= 2;
            s->w0.b[2] &= 0x60;
        }

        if (s->otz >= 0xFC0) {
            s->otz = 0xFBF;
        }

        b = PTOI(u32, ot0);

        if (!(s->emitFlags & 1)) {
            b += s->otz << 2;
        }

        t = getaddr24(b);
        setaddr24m(b, PTOI(u32, prim.b)<< 8);
        setaddr24m(cp + AT_CODE(POLY_G3, tag), t);
        mn = ((s->otz - s->fogStart) * s->fogScale) >> 12;
        s->otz = mn;

        if (mn >= 0) {
            if (mn < 0x1001) {
                x0 = mn;
            } else {
                x0 = 0x1000;
            }
        } else {
            x0 = 0;
        }

        s->otz = x0;

        if (s->fogScale != 0) {
            gte_lddp(x0);
            gte_dpct();
        }

        if (s->w0.b[3] & 2) {
            c0 = s->w0.b[2];
            cp[AT_CODE(POLY_G3, tag) + 3] = 7;
            *(u32 *)(cp + AT_CODE(POLY_G3, r0)) = (c0 << 2) | 0xE1000200;
            cp += sizeof(u32);
            prim.w++;
        } else {
            cp[AT_CODE(POLY_G3, tag) + 3] = 6;
        }

        p++;
        gte_strgb3_g3(prim.g3);
        gte_stsxy3_g3(prim.g3);
        prim.g3++;
        *cp = s->w0.b[3];
        cp += sizeof(POLY_G3);
        t = mx; // dead: keeps mx canonical over mn in cse; needed for the byte match
    } while (0); // loop notes: weights refs without loop.c strength reduction
test:
    if ((p->h.w0.b.code & 0xFC) == 0x30) goto loop;
    D_800EC414_gamePrim = prim.b;
    return p;
}

#undef s

#define s (sp.p)

PrimHeadCI *Model_EmitG4_80018624(u32 *ot, PrimHeadCI *p, ProjVert *v) {
    #ifdef APE_NATIVE
    EmitG4ScratchPtr sp = { (EmitG4Scratch *)(uintptr_t)psx_scratchpad };
    #else
    EmitG4ScratchPtr sp = { (EmitG4Scratch *)0x1F800000 };
    #endif
    PacketPtr prim;
    u8 *cp; // the packet's code byte (prim + 7): the packet is written at offsets from it, as the register held that address; needed for the byte match
    u32 w0, w1;
    u32 a, b;
    u32 *o0, *o1, *o2;
    s32 x0, x1, x2, x3;
    s32 mn, mx;
    s32 z0, z1, z2, z3, nr;
    s32 i0, i1;
    u32 t;
    u32 ec;
    u8 k7;

    prim.b = (u8 *)D_800EC414_gamePrim;
    ec = _get_mode(0, 1, getTPage(0, 0, 0, 0));
    k7 = 7;
    cp = &prim.g4->code;
loop:
    // do/while(0) around the loop body: its loop notes change register allocation; needed for the byte match
    do {
        w0 = p->h.w1;
        w1 = p->h.w2;
        a = w0 & 0xFFFF;
        b = w0 >> 16;
        s->idx.w[0] = w0;
        w0 = w1 & 0xFFFF;
        a = v[a].sxy;
        b = v[b].sxy;
        gte_ldsxy01r(a, b);
        s->idx.w[1] = w1;
        w1 = w1 >> 16;
        w0 = v[w0].sxy;
        w1 = v[w1].sxy;
        s->sxy[0].w = a;
        s->sxy[1].w = b;
        gte_ldsxy2r(w0);
        s->sxy[2].w = w0;
        s->sxy[3].w = w1;
        gte_nclip_b();
        // do/while(0) around the screen-bounds test: changes scheduling/allocation of the tests; needed for the byte match
        do {
        x0 = s->sxy[0].d.vx;
        //  high half of the (never stored) unaligned word at sxy[0].vy: lh with no HI temp,
        //            so the then-branch reload of sxy[1].vx survives cse
        x1 = *(s32 *)&s->sxy[0].d.vy >> 16;
        if (x1 < x0) {
            x1 = x0;
            x0 = s->sxy[1].d.vx;
        }

        x2 = s->sxy[2].d.vx;
        x3 = *(s32 *)&s->sxy[2].d.vy >> 16;
        if (x3 < x2) {
            x3 = x2;
            x2 = s->sxy[3].d.vx;
        }

        mx = x3;
        if (mx < x1) mx = x1;
        mn = x2;
        if (x0 < mn) mn = x0;
        if (mx < 0 || mn > MODEL_CULL_X) goto skip;
        gte_stopz_m(&s->opz);
        gte_ldsxy0_m(&s->sxy[3]);
        gte_nclip();
        x0 = s->sxy[0].d.vy;
        x1 = (s32)(*(u32 *)&s->sxy[1].d.vy << 16) >> 16;
        if (x1 < x0) {
            x1 = x0;
            x0 = s->sxy[1].d.vy;
        }

        x2 = s->sxy[2].d.vy;
        x3 = (s32)(*(u32 *)&s->sxy[3].d.vy << 16) >> 16;
        if (x3 < x2) {
            x3 = x2;
            x2 = s->sxy[3].d.vy;
        }

        mx = x3;
        if (mx < x1) mx = x1;
        mn = x2;
        if (x0 < mn) mn = x0;
        if (mx < 0 || mn > 0x100) goto skip;
        } while (0);

        gte_stopz(&s->opz2);
        i1 = (s16)s->idx.h[1];
        i0 = (s16)s->idx.h[0];
        gte_ldsz0_m(&v[i0].sz);
        gte_ldsz1_m(&v[i1].sz);
        i1 = (s16)s->idx.h[3];
        i0 = (s16)s->idx.h[2];
        gte_ldsz2_m(&v[i0].sz);
        gte_ldsz3_m(&v[i1].sz);
        gte_avsz4();
        gte_stotz_m(&s->otz);

        if (s->otz < 0x1B) goto skip;
        nr = s->fogStart << 2;
        gte_ReadSZ4r(z0, z1, z2, z3);
        z0 = (z0 - nr) << 2;
        z1 = (z1 - nr) << 2;
        z2 = (z2 - nr) << 2;
        z3 = (z3 - nr) << 2;

        if (z0 < 0) z0 = 0;
        gte_ldszn_r(16, z0);

        if (z1 < 0) z1 = 0;
        gte_ldszn_r(17, z1);

        if (z2 < 0) z2 = 0;
        gte_ldszn_r(18, z2);

        if (z3 < 0) z3 = 0;
        gte_ldszn_r(19, z3);

        if (!(z0 != 0 || z1 != 0 || z2 != 0 || z3 != 0)
            || !(z0 < 0x1001 || z1 < 0x1001 || z2 < 0x1001 || z3 < 0x1001)
            || (s->emitFlags & 1)) {
            s->clip = EMIT_FOG_NONE;
        } else {
            s->clip = EMIT_FOG_SHADE;
        }

        if (!(s->emitFlags & 1) && s->fogStart < s->otz && !s->clip) goto skip;

        if (s->otz >= 0xFC0) {
            s->otz = 0xFBF;
        }

        s->w0.w = p->h.w0.w;

        if (!(s->emitFlags & EMIT_FLAG_NO_FOG_BLEND) && s->fogStart < s->otz) {
            s->w0.b[3] |= 2;
            s->w0.b[2] &= 0x60;
        }

        switch (((s->opz >> 31) & 2) | (s->opz2 > 0)) {
        case 0:
            o0 = ot;
            s->ci.w = p->unkC.w;

            if (!(s->emitFlags & 1)) {
                o0 = ot + s->otz;
            }

            t = getaddr24(o0);
            setaddr24m(o0, PTOI(u32, prim.b)<< 8);
            setaddr24m(cp + AT_CODE(POLY_G4, tag), t);

            if (s->w0.b[3] & 2) {
                prim.w++;
                *(u32 *)(cp + AT_CODE(POLY_G4, r0)) = ((s->w0.b[2] << 2) & 0x9FF) | ec;
                cp[AT_CODE(POLY_G4, tag) + 3] = 9;
                cp += sizeof(u32);
            } else {
                cp[AT_CODE(POLY_G4, tag) + 3] = 8;
            }

            if (s->clip) {
                s32 zz, c0;
                c0 = s->ci.b[0];
                gte_stszn_r(16, zz);
                gte_ldrgb_m(&s->cols[c0]);
                gte_lddp_n(zz);
                gte_dpcs();
                c0 = s->ci.b[1];
                gte_strgb_m(cp + AT_CODE(POLY_G4, r0));
                gte_stszn_r(17, zz);
                gte_ldrgb_m(&s->cols[c0]);
                gte_lddp_n(zz);
                gte_dpcs();
                c0 = s->ci.b[2];
                gte_strgb_m(cp + AT_CODE(POLY_G4, r1));
                gte_stszn_r(18, zz);
                gte_ldrgb_m(&s->cols[c0]);
                gte_lddp_n(zz);
                gte_dpcs();
                c0 = s->ci.b[3];
                gte_strgb_m(cp + AT_CODE(POLY_G4, r2));
                gte_stszn_r(19, zz);
                gte_ldrgb_m(&s->cols[c0]);
                gte_lddp_n(zz);
                gte_dpcs();
                gte_strgb_m(cp + AT_CODE(POLY_G4, r3));
            } else {
                s32 c0, c1;
                c0 = s->ci.b[0];
                c1 = s->ci.b[1];
                gte_ldrgb0_m(&s->cols[c0]);
                gte_ldrgb1_m(&s->cols[c1]);
                c0 = s->ci.b[2];
                c1 = s->ci.b[3];
                gte_strgbn_mm(20, cp + AT_CODE(POLY_G4, r0));
                gte_strgbn_mm(21, cp + AT_CODE(POLY_G4, r1));
                gte_ldrgb0_m(&s->cols[c0]);
                gte_ldrgb1_m(&s->cols[c1]);
                gte_strgbn_nmm(20, cp + AT_CODE(POLY_G4, r2));
                gte_strgbn_mm(21, cp + AT_CODE(POLY_G4, r3));
            }

            *(u32 *)(cp + AT_CODE(POLY_G4, x0)) = s->sxy[0].w;
            p++;
            *cp = s->w0.b[3];
            gte_stsxy_mm(12, &prim.g4->x3);
            gte_stsxy_mm(13, &prim.g4->x1);
            gte_stsxy_mm(14, &prim.g4->x2);
            cp += sizeof(POLY_G4);
            prim.g4++;
            break;
        case 1:
            o1 = ot;
            s->ci.w = p->unkC.w;

            if (!(s->emitFlags & 1)) {
                o1 = ot + s->otz;
            }

            t = getaddr24(o1);
            setaddr24m(o1, PTOI(u32, prim.b)<< 8);
            setaddr24m(cp + AT_CODE(POLY_G3, tag), t);

            if (s->w0.b[3] & 2) {
                prim.w++;
                *(u32 *)(cp + AT_CODE(POLY_G3, r0)) = ((s->w0.b[2] << 2) & 0x9FF) | ec;
                cp[AT_CODE(POLY_G3, tag) + 3] = k7;
                cp += sizeof(u32);
            } else {
                cp[AT_CODE(POLY_G3, tag) + 3] = 6;
            }

            if (s->clip) {
                s32 zz, c0;
                c0 = s->ci.b[0];
                gte_stszn_r(16, zz);
                gte_ldrgb_m(&s->cols[c0]);
                gte_lddp_n(zz);
                gte_dpcs();
                c0 = s->ci.b[1];
                gte_strgb_m(cp + AT_CODE(POLY_G3, r0));
                gte_stszn_r(17, zz);
                gte_ldrgb_m(&s->cols[c0]);
                gte_lddp_n(zz);
                gte_dpcs();
                c0 = s->ci.b[2];
                gte_strgb_m(cp + AT_CODE(POLY_G3, r1));
                gte_stszn_r(18, zz);
                gte_ldrgb_m(&s->cols[c0]);
                gte_lddp_n(zz);
                gte_dpcs();
                gte_strgb_m(cp + AT_CODE(POLY_G3, r2));
            } else {
                s32 c0, c1, c2;
                c0 = s->ci.b[0];
                c1 = s->ci.b[1];
                c2 = s->ci.b[2];
                gte_ldrgb0_m(&s->cols[c0]);
                gte_ldrgb1_m(&s->cols[c1]);
                gte_ldrgb2_m(&s->cols[c2]);
                gte_strgbn_nmm(20, cp + AT_CODE(POLY_G3, r0));
                gte_strgbn_mm(21, cp + AT_CODE(POLY_G3, r1));
                gte_strgbn_mm(22, cp + AT_CODE(POLY_G3, r2));
            }

            *(u32 *)(cp + AT_CODE(POLY_G3, x0)) = s->sxy[0].w;
            p++;
            gte_stsxy_mm(13, cp + AT_CODE(POLY_G3, x1));
            gte_stsxy_mm(14, cp + AT_CODE(POLY_G3, x2));
            prim.g3++;
            *cp = s->w0.b[3] ^ 8;
            cp += sizeof(POLY_G3);
            break;
        case 2:
            o2 = ot;
            s->ci.w = p->unkC.w;

            if (!(s->emitFlags & 1)) {
                o2 += s->otz;
            }

            t = getaddr24(o2);
            setaddr24m(o2, PTOI(u32, prim.b)<< 8);
            setaddr24m(cp + AT_CODE(POLY_G3, tag), t);

            if (s->w0.b[3] & 2) {
                prim.w++;
                *(u32 *)(cp + AT_CODE(POLY_G3, r0)) = ((s->w0.b[2] << 2) & 0x9FF) | ec;
                cp[AT_CODE(POLY_G3, tag) + 3] = k7;
                cp += sizeof(u32);
            } else {
                cp[AT_CODE(POLY_G3, tag) + 3] = 6;
            }

            if (s->clip) {
                s32 zz, c0;
                c0 = s->ci.b[1];
                gte_stszn_r(16, zz);
                gte_ldrgb_m(&s->cols[c0]);
                gte_lddp_n(zz);
                gte_dpcs();
                c0 = s->ci.b[2];
                gte_strgb_m(cp + AT_CODE(POLY_G3, r0));
                gte_stszn_r(17, zz);
                gte_ldrgb_m(&s->cols[c0]);
                gte_lddp_n(zz);
                gte_dpcs();
                c0 = s->ci.b[3];
                gte_strgb_m(cp + AT_CODE(POLY_G3, r1));
                gte_stszn_r(18, zz);
                gte_ldrgb_m(&s->cols[c0]);
                gte_lddp_n(zz);
                gte_dpcs();
                gte_strgb_m(cp + AT_CODE(POLY_G3, r2));
            } else {
                s32 c0, c1, c2;
                c0 = s->ci.b[1];
                c1 = s->ci.b[2];
                c2 = s->ci.b[3];
                gte_ldrgb0_m(&s->cols[c0]);
                gte_ldrgb1_m(&s->cols[c1]);
                gte_ldrgb2_m(&s->cols[c2]);
                gte_strgbn_nmm(20, cp + AT_CODE(POLY_G3, r0));
                gte_strgbn_mm(21, cp + AT_CODE(POLY_G3, r1));
                gte_strgbn_mm(22, cp + AT_CODE(POLY_G3, r2));
            }

            p++;
            gte_stsxy_mm(12, cp + AT_CODE(POLY_G3, x2));
            gte_stsxy_mm(13, cp + AT_CODE(POLY_G3, x0));
            gte_stsxy_mm(14, cp + AT_CODE(POLY_G3, x1));
            prim.g3++;
            *cp = s->w0.b[3] ^ 8;
            cp += sizeof(POLY_G3);
            break;
        case 3:
        // culled quads from the bounds/depth/fog tests above jump here; a break or continue there would need the
        // do/while(0) wrappers as targets, which is no plainer
        skip:
            p++;
            break;
        }
    } while (0);

    // goto rather than a do/while on this test: a real loop's notes change register allocation (byte match)
    if ((p->h.w0.b.code & 0xFC) == 0x38) goto loop;
    D_800EC414_gamePrim = prim.b;
    return p;
}

#undef s

// ---- Prim emitters -------------------------------------------------------

// Some addresses below stay integer sums or byte offsets ((c << 2) + (u32)s, (u32)ot + (otz << 2), the
// D_800E7DC0_projVerts - VIEW_MATRIX_BLOCK_LEN alias of the view matrix): the typed forms (&s->cols[c], ot + otz,
// &D_800E7980_viewMatrix) add in the other operand order or reschedule; needed for the byte match.

// GTE macros from include/gte_extra.h: gte_nclip_bm (nclip + "memory" clobber, so cse does not forward the
// sxy word stores into the lw after it); avsz2_cpu / avsz3_cpu / avsz4_cpu (CPU-side average of the vertex sz
// words: the `add`s can only come from asm); gte_ldsxy3_m (SXY0-2 loaded from three memory operands),
// gte_stsxy3_nmm (SXY0-2 stored with the load->store hazard nop in front), and gte_ldL11L12 / gte_ldL31L32,
// the light-matrix rows (ctc2 $8 / $11) that the subdivision midpoint code borrows for mvmva sums.

#ifndef APE_NATIVE
// local, gte_extra.h style
#define gte_ldrgb_m( r0 ) __asm__ volatile ( "lwc2   $6, %0" : : "m"( *(r0) ) )
#define gte_stsxy3_m( r0, r1, r2 ) __asm__ volatile (           \
        "swc2   $12, %0;"                                       \
        "swc2   $13, %1;"                                       \
        "swc2   $14, %2"                                        \
        : "=m"( *(long *)(r0) ), "=m"( *(long *)(r1) ),         \
          "=m"( *(long *)(r2) ) )
//  LINE_F4 / LINE_F5 point stores at fixed offsets from the prim pointer --
// local, in the style of inline_n.h's gte_stsxy3_f3
#define gte_stsxy3_lf4( r0 ) __asm__ volatile (                 \
        "swc2   $12, 8( %0 );"                                  \
        "swc2   $13, 12( %0 );"                                 \
        "swc2   $14, 16( %0 );"                                 \
        "swc2   $12, 20( %0 )"                                  \
        :                                                       \
        : "r"( r0 )                                             \
        : "memory" )
#define gte_stsxy3_lf5( r0 ) __asm__ volatile (                 \
        "swc2   $12, 8( %0 );"                                  \
        "swc2   $13, 12( %0 );"                                 \
        "swc2   $14, 20( %0 );"                                 \
        "swc2   $12, 24( %0 )"                                  \
        :                                                       \
        : "r"( r0 )                                             \
        : "memory" )
#endif

// The scratchpad (0x1F800000) as Model_EmitF3_80018EC0 uses it.
typedef struct {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u8 pad3C4[0x3CC - 0x3C4];
    SxyWord sxy[3];
    u8 pad3D8[4];
    s32 otz;
    s32 opz;
    u8 pad3E4[8];
    union { volatile u16 h[4]; u32 w[2]; } idx; // volatile: each read is a fresh lhu sign-extended with sll/sra (combine cannot fold a volatile load into lh); needed for the byte match
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
} EmitF3Scratch;

// EmitF3Scratch's address, kept as a pointer or an integer.
#ifdef APE_NATIVE
typedef union { EmitF3Scratch *p; uintptr_t i; } EmitF3ScratchPtr;
#else
typedef union { EmitF3Scratch *p; u32 i; } EmitF3ScratchPtr;
#endif

// The scratchpad (0x1F800000) as Model_EmitF4_800191F8 uses it.
typedef struct {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u16 clutOffset;                     // added into each textured prim's clut (clutOffset << 16 onto the u0/v0/clut word) by the emitters
    u8 pad3C6[2];
    ByteWord ci;
    SxyWord sxy[4];
    s32 otz;
    s32 opz;
    s32 opz2;
    ByteWord w0;
    union { volatile u16 h[4]; u32 w[2]; } idx; // volatile: each read is a fresh lhu sign-extended with sll/sra (combine cannot fold a volatile load into lh); needed for the byte match
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
    u8 mode;                            // EMIT_FOG_* (the face's fog treatment)
    u16 tpage;
} EmitF4Scratch;

// EmitF4Scratch's address, kept as a pointer or an integer.
#ifdef APE_NATIVE
typedef union { EmitF4Scratch *p; uintptr_t i; } EmitF4ScratchPtr;
#else
typedef union { EmitF4Scratch *p; u32 i; } EmitF4ScratchPtr;
#endif

// The scratchpad (0x1F800000) as Model_EmitFT3_8001980C and Model_EmitGT3_80019DFC use it.
typedef struct {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u16 clutOffset;                     // added into each textured prim's clut (clutOffset << 16 onto the u0/v0/clut word) by the emitters
    u8 pad3C6[2];
    ByteWord ci;
    SxyWord sxy[3];
    u8 pad3D8[4];
    s32 otz;
    s32 opz;
    u8 pad3E4[4];
    ByteWord w0;
    union { volatile u16 h[4]; u32 w[2]; } idx; // volatile: each read is a fresh lhu sign-extended with sll/sra (combine cannot fold a volatile load into lh); needed for the byte match
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
    u8 mode;                            // EMIT_FOG_* (the face's fog treatment)
    u16 tpage;
} EmitTex3Scratch;

// EmitTex3Scratch's address, kept as a pointer or an integer.
#ifdef APE_NATIVE
typedef union { EmitTex3Scratch *p; uintptr_t i; } EmitTex3ScratchPtr;
#else
typedef union { EmitTex3Scratch *p; u32 i; } EmitTex3ScratchPtr;
#endif

// The scratchpad (0x1F800000) as Model_DrawFlags7_8001A434 sets it.
typedef struct {
    CVECTOR cols[0xF0];
    u16 unk3C0;
    u16 unk3C2;
    u16 unk3C4;
    u16 unk3C6;
    s8 pad3C8[0x3F4 - 0x3C8];
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
} Flags7Scratch;

// A projected vertex as the FT4/GT4 emitters read it: its depth as a word or a halfword.
typedef struct ProjVertZ {
    u32 sxy;
    union {
        s32 sz;
        struct { u16 z, pad; } h;
    } z;
} ProjVertZ;

// A texture coordinate pair.
typedef struct {
    u8 u, v;
} TexUV;

// A vertex of a quad being emitted: screen xy and depth.
typedef struct {
    union {
        u32 w;
        struct { s16 x, y; } d;
    } sxy;

    union {
        u32 w;
        struct { s16 z, pad; } f;
    } zz;
} QuadVert;

// An FT4 quad as Model_EmitFT4_8001A5B8 gathers it.
typedef struct QuadFT4 {
    QuadVert v[4];
    u32 rgb;
    u32 uvc0;
    u32 uvt1;
    u32 uv23;
    u8 code;
} QuadFT4;

// The scratchpad (0x1F800000) as Model_EmitFT4_8001A5B8 uses it.
typedef struct {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u16 clutOffset;                     // added into each textured prim's clut (clutOffset << 16 onto the u0/v0/clut word) by the emitters
    u8 pad3C6[2];
    ByteWord ci;
    SxyWord sxy[4];
    s32 otz;
    s32 opz;
    s32 opz2;
    ByteWord w0;
    union { volatile u16 h[4]; u32 w[2]; } idx; // volatile: each read is a fresh lhu sign-extended with sll/sra (combine cannot fold a volatile load into lh); needed for the byte match
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
    u8 clip;                            // EMIT_FOG_* (the face's fog treatment)
    u16 tpage;
} EmitFT4Scratch;

// EmitFT4Scratch's address, kept as a pointer or an integer.
#ifdef APE_NATIVE
typedef union { EmitFT4Scratch *p; uintptr_t i; } EmitFT4ScratchPtr;
#else
typedef union { EmitFT4Scratch *p; u32 i; } EmitFT4ScratchPtr;
#endif

// A GT4 quad as Model_EmitGT4_8001B3EC gathers it.
typedef struct QuadGT4 {
    QuadVert v[4];
    u32 col[4];
    u32 uvc0;
    u32 uvt1;
    u32 uv23;
    u8 code;
} QuadGT4;

// The scratchpad (0x1F800000) as Model_EmitGT4_8001B3EC uses it.
typedef struct {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u16 clutOffset;                     // added into each textured prim's clut (clutOffset << 16 onto the u0/v0/clut word) by the emitters
    u16 uvOffset;                       // added to each vertex's u/v halfword by Model_EmitGT4 (low byte u, high byte v; Radar_UpdateGadget scrolls v by the frame counter)
    ByteWord ci;
    SxyWord sxy[4];
    s32 otz;
    s32 opz;
    s32 opz2;
    ByteWord w0;
    union { volatile u16 h[4]; u32 w[2]; } idx; // volatile: each read is a fresh lhu sign-extended with sll/sra (combine cannot fold a volatile load into lh); needed for the byte match
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
    u8 clip;                            // EMIT_FOG_* (the face's fog treatment)
    u16 tpage;
} EmitGT4Scratch;

// EmitGT4Scratch's address, kept as a pointer or an integer.
#ifdef APE_NATIVE
typedef union { EmitGT4Scratch *p; uintptr_t i; } EmitGT4ScratchPtr;
#else
typedef union { EmitGT4Scratch *p; u32 i; } EmitGT4ScratchPtr;
#endif

// A projected vertex with a halfword depth.
typedef struct ProjVertS16 {
    u32 sxy;
    s16 sz;
    s16 pad;
} ProjVertS16;

// The scratchpad as Model_DrawScreenTex_8001C308 and Model_DrawWireframe_8001C938 use it.
typedef struct {
    u8 pad0[0x3C4];
    u32 sxy[4];
    s32 otz;
    s32 opz;
    s16 idx[4];
} ScreenTexScratch;

// The POLY_FT3 and POLY_FT4 packets are libgpu.h's.

// A LINE_F4 packet.
typedef struct LineF4 {
    u8 tag[3];
    u8 len;
    u8 r0, g0, b0, code;
    u32 xy0;
    u32 xy1;
    u32 xy2;
    u32 xy3;
    u32 term;
} LineF4;

// A LINE_F5 packet.
typedef struct LineF5 {
    u8 tag[3];
    u8 len;
    u8 r0, g0, b0, code;
    u32 xy0;
    u32 xy1;
    u32 xy2;
    u32 xy3;
    u32 xy4;
    u32 term;
} LineF5;

// A projected vertex as Model_DrawEnvMap_8001CE74 reads it.
typedef struct ProjVertXY {
    union { Vec2s p; u32 w; } sxy;
    s16 sz;
    s16 pad;
} ProjVertXY;

// The scratchpad as Model_DrawEnvMap_8001CE74 uses it.
typedef struct {
    u8 pad0[0x3CC];
    union { Vec2s p; u32 w; } sxy[4];
    s32 otz;
    s32 opz;
    s32 opz2;
    u8 pad3E8[4];
    s16 idx[4];
    u8 pad3F4[0];
    u8 flags;
} EnvMapScratch;

// An entry of D_800EA126_vertWorkUV: the env-map UV the UV functions wrote.
typedef struct {
    u16 uv;
    u16 pad[3];
} VertWorkUVAt6;

// A POLY_FT3 packet written a word or halfword at a time.
typedef struct PolyFT3Halves {
    u8 tag[3];
    u8 len;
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
} PolyFT3Halves;

// A POLY_FT4 packet written a word or halfword at a time.
typedef struct PolyFT4Words {
    u8 tag[3];
    u8 len;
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
} PolyFT4Words;

// A projected vertex as Model_RainbowColours_8001D4C8 reads it.
typedef struct RainbowVert {
    s16 unk0;
    s16 sy;                             // projected screen y
    s16 unk4;
    s16 unk6;
} RainbowVert;

// A model's words as Model_DrawRainbow_8001D550 reads them: the prim list.
typedef struct RainbowModel {
    u8 pad[8];
    PrimHead *p;
} RainbowModel;

// The scratchpad (0x1F800000) as Model_DrawRainbow_8001D550 uses it.
typedef struct {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u8 pad3C4[4];
    ByteWord ci;
    SxyWord sxy[4];
    s32 otz;
    s32 opz;
    s32 opz2;
    ByteWord w0;
    union { volatile u16 h[4]; u32 w[2]; } idx; // volatile: each read is a fresh lhu sign-extended with sll/sra (combine cannot fold a volatile load into lh); needed for the byte match
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
} RainbowScratch;

// RainbowScratch's address, kept as a pointer or an integer.
#ifdef APE_NATIVE
typedef union { RainbowScratch *p; uintptr_t i; } RainbowScratchPtr;
#else
typedef union { RainbowScratch *p; u32 i; } RainbowScratchPtr;
#endif

// A texture coordinate pair, or the halfword it makes.
typedef union {
    struct { u8 u, v; } c;
    u16 h;
} TexUVHalf;

// A GT4 quad as Model_SubdivGT4_8001DB94 splits it.
typedef struct SubdivQuadGT4 {
    QuadVert v[4];
    u32 col[4];
    union { struct { TexUVHalf uv; u16 clut; } f; u32 w; } t0;
    union { struct { TexUVHalf uv; u16 tpage; } f; u32 w; } t1;
    union { TexUVHalf uv; u16 h; } t2;
    union { TexUVHalf uv; u16 h; } t3;
    u8 code;
} SubdivQuadGT4;

// A POLY_GT4 packet.
typedef struct PolyGT4 {
    u8 tag[3];
    u8 len;
    union { u32 w; struct { u8 r, g, b, code; } b; } rc0;
    u32 xy0;
    u32 uvc0;
    u32 rgb1;
    u32 xy1;
    u32 uvt1;
    u32 rgb2;
    u32 xy2;
    u16 uv2;
    u16 pad2;
    u32 rgb3;
    u32 xy3;
    u16 uv3;
    u16 pad3;
} PolyGT4;

// The scratchpad (0x1F800000) as Model_SubdivGT4_8001DB94 and Model_SubdivFT4_8001E848 use it.
typedef struct {
    CVECTOR cols[0xF0];
    u16 fogScale;                       // depth-cue scale: copied from D_800EC060_roomGrid.fogScale; the emitters compute ((otz - fogStart) * fogScale) >> 12
    u16 fogStart;                       // depth-cue start: copied from D_800EC060_roomGrid.fogStart; the emitters subtract it from otz (and fogStart * 4 from each SZ)
    u8 pad3C4[4];
    ByteWord ci;
    SxyWord sxy[4];
    s32 otz;
    s32 opz;
    s32 opz2;
    ByteWord w0;
    union { u16 h[4]; u32 w[2]; } idx;
    u8 emitFlags;                       // emitter flags byte: bit 1 tested by every Model_Emit* and Model_Subdiv*, bit 4 by the FT3/G3/GT3/FT4/G4/GT4 emitters, bit 2 by FT4/GT4, bit 8 by FT3
} SubdivScratch;

// SubdivScratch's address, kept as a pointer or an integer.
#ifdef APE_NATIVE
typedef union { SubdivScratch *p; uintptr_t i; } SubdivScratchPtr;
#else
typedef union { SubdivScratch *p; u32 i; } SubdivScratchPtr;
#endif

// An FT4 quad as Model_SubdivFT4_8001E848 splits it.
typedef struct SubdivQuadFT4 {
    QuadVert v[4];
    union { CVECTOR rgb; u32 rgbw; } c;
    union { struct { TexUV uv0; u16 clut; } f; u32 uvc0; } t0;
    union { struct { TexUV uv1; u16 tpage; } f; u32 uvt1; } t1;
    union { TexUV uv2; u16 uv2h; } t2;
    union { TexUV uv3; u16 uv3h; } t3;
    u8 code;
} SubdivQuadFT4;

// A POLY_FT4 packet as Model_SubdivFT4_8001E848 writes it.
typedef struct PolyFT4Halves {
    u8 tag[3];
    u8 len;
    union { u32 w; struct { u8 r, g, b, code; } b; } rc;
    u32 xy0;
    u32 uvc0_;
    u32 xy1;
    u32 uvt1_;
    u32 xy2;
    u16 uv2_;
    u16 pad2;
    u32 xy3;
    u16 uv3_;
    u16 pad3;
} PolyFT4Halves;

extern VertWorkUVAt6 D_800EA126_vertWorkUV[];

void *Model_SubdivFT4_8001E848(u32 *ot, void *prim, SubdivQuadFT4 *p, s32 depth);

static inline void addp(u32 *o, void *q) { u32 t = getaddr24(o); setaddr24m(o, PTOI(u32, q)<< 8); setaddr24m(q, t); }

#define s (sp.p)

PrimF3 *Model_EmitF3_80018EC0(u32 *ot, PrimF3 *p, ProjVert *v) {
    #ifdef APE_NATIVE
    EmitF3ScratchPtr sp = { (EmitF3Scratch *)(uintptr_t)psx_scratchpad };
    #else
    EmitF3ScratchPtr sp = { (EmitF3Scratch *)0x1F800000 };
    #endif
    PacketPtr prim;
    u32 w0, w1;
    u32 a, b, c;
    s32 x0, x1; s16 x2;
    s32 mn, mx;
    s32 t, fogDepth;
    s32 i0, i1, i2;
    s32 my; s16 y2;

    prim.b = (u8 *)D_800EC414_gamePrim;

    do {
        w0 = p->h.w1;
        w1 = p->h.w2;
        a = w0 & 0xFFFF;
        b = w0 >> 16;
        s->idx.w[0] = w0;
        a = v[a].sxy;
        b = v[b].sxy;
        c = w1 & 0xFFFF;
        s->idx.w[1] = w1;
        c = v[c].sxy;
        gte_ldsxy012(a, b, c);
        s->sxy[0].w = a;
        s->sxy[1].w = b;
        s->sxy[2].w = c;
        gte_nclip_b();
        x0 = s->sxy[0].d.vx;
        x1 = s->sxy[1].d.vx;
        x2 = s->sxy[2].d.vx;
        mn = x2;

        if (x1 < x0) {
            mx = mn;
            if (mx < x0) mx = x0;

            if (x1 < mn) mn = x1;
        } else {
            mx = mn;
            if (mx < x1) mx = x1;

            if (x0 < mn) mn = x0;
        }

        if (mx < 0 || mn > MODEL_CULL_X) {
            p++;
            continue;
        }

        x0 = s->sxy[0].d.vy;
        x1 = s->sxy[1].d.vy;
        y2 = s->sxy[2].d.vy;
        mn = y2;

        if (x1 < x0) {
            my = mn;
            if (my < x0) my = x0;

            if (x1 < mn) mn = x1;
        } else {
            my = mn;
            if (my < x1) my = x1;

            if (x0 < mn) mn = x0;
        }

        if (my < 0 || mn > 0x100) {
            p++;
            continue;
        }

        gte_stopz(&s->opz);
        t = mx; // dead: keeps mx/my canonical over mn in cse; needed for the byte match
        t = my;
        i0 = (s16)s->idx.h[0];
        i1 = (s16)s->idx.h[1];
        i2 = (s16)s->idx.h[2];
        gte_ldsz1_m(&v[i0].sz);
        gte_ldsz2_m(&v[i1].sz);
        gte_ldsz3_m(&v[i2].sz);
        gte_avsz3();
        gte_stotz_m(&s->otz);

        if (s->opz < 0 || s->otz < 0x1B || (!(s->emitFlags & 1) && s->otz - s->fogStart > 0x100)) {
            p++;
            continue;
        }

        if (s->otz >= 0xFC0) {
            s->otz = 0xFBF;
        }

        b = PTOI(u32, ot);

        if (!(s->emitFlags & 1)) {
            b += s->otz << 2;
        }

        {
            u32 t;
            t = getaddr24(b);
            setaddr24m(b, PTOI(u32, prim.b)<< 8);
            setaddr24m(prim.b, t);
        }

        x0 = ((s->otz - s->fogStart) * s->fogScale) >> 12;
        s->otz = x0;
        gte_ldrgb_m(&s->cols[p->unkC]);
        w1 = x0 >= 0;
        if (w1) {
            if (x0 < 0x1001) {
                fogDepth = x0;
            } else {
                fogDepth = 0x1000;
            }
        } else {
            fogDepth = 0;
        }

        s->otz = fogDepth;
        gte_lddp(fogDepth);
        gte_dpcs();

        if (p->h.w0.b.code & 2) {
            t = p->h.w0.b.b2;
            setlen(prim.f3, 5);
            prim.w[1] = (t << 2) | 0xE1000200;
            prim.w++;
        } else {
            setlen(prim.f3, 4);
        }

        gte_strgb(&prim.f3->r0);
        gte_stsxy3_f3(prim.f3);
        prim.f3->code = p->h.w0.b.code;
        prim.f3++;
        p++;
    } while ((p->h.w0.b.code & 0xFC) == 0x20);

    D_800EC414_gamePrim = prim.b;
    return p;
}

#undef s

#define s (sp.p)

PrimHeadCI *Model_EmitF4_800191F8(u32 *ot, PrimHeadCI *p, ProjVert *v) {
    #ifdef APE_NATIVE
    EmitF4ScratchPtr sp = { (EmitF4Scratch *)(uintptr_t)psx_scratchpad };
    #else
    EmitF4ScratchPtr sp = { (EmitF4Scratch *)0x1F800000 };
    #endif
    PacketPtr prim;
    u32 w0, w1;
    u32 a, b;
    u32 *o0, *o1, *o2;
    s32 x0, x1, x2, x3;
    s32 mn, mx;
    s32 z, t;
    s32 i0, i1;

    prim.b = (u8 *)D_800EC414_gamePrim;

    do {
        w0 = p->h.w1;
        w1 = p->h.w2;
        a = w0 & 0xFFFF;
        b = w0 >> 16;
        s->idx.w[0] = w0;
        w0 = w1 & 0xFFFF;
        a = v[a].sxy;
        b = v[b].sxy;
        gte_ldsxy01r(a, b);
        s->idx.w[1] = w1;
        w1 = w1 >> 16;
        w0 = v[w0].sxy;
        w1 = v[w1].sxy;
        s->sxy[0].w = a;
        s->sxy[1].w = b;
        gte_ldsxy2r(w0);
        s->sxy[2].w = w0;
        s->sxy[3].w = w1;
        gte_nclip_bm();
        // do/while(0): loop-depth weight steers the scratch base into t2; needed for the byte match.
        // The two goto skip jump out of it (a continue inside would only end the do/while(0))
        do {
        x0 = s->sxy[0].d.vx;
        // word load + shifts (combine -> lh): no HI temp, so the then-branch reload survives cse
        x1 = (s32)(*(u32 *)&s->sxy[1].d.vx << 16) >> 16;
        if (x1 < x0) {
            x1 = x0;
            x0 = s->sxy[1].d.vx;
        }

        x2 = s->sxy[2].d.vx;
        x3 = (s32)(*(u32 *)&s->sxy[3].d.vx << 16) >> 16;
        if (x3 < x2) {
            x3 = x2;
            x2 = s->sxy[3].d.vx;
        }

        mx = x3;
        if (mx < x1) mx = x1;
        mn = x2;
        if (x0 < mn) mn = x0;
        if (mx < 0 || mn > MODEL_CULL_X) goto skip;
        x0 = s->sxy[0].d.vy;
        x1 = (s32)(*(u32 *)&s->sxy[1].d.vy << 16) >> 16;
        if (x1 < x0) {
            x1 = x0;
            x0 = s->sxy[1].d.vy;
        }

        x2 = s->sxy[2].d.vy;
        x3 = (s32)(*(u32 *)&s->sxy[3].d.vy << 16) >> 16;
        if (x3 < x2) {
            x3 = x2;
            x2 = s->sxy[3].d.vy;
        }

        mx = x3;
        if (mx < x1) mx = x1;
        mn = x2;
        if (x0 < mn) mn = x0;
        if (mx < 0 || mn > 0x100) goto skip;
        } while (0);

        gte_stopz_m(&s->opz);
        gte_ldsxy0_m(&s->sxy[3]);
        gte_nclip();
        gte_stopz(&s->opz2);
        i1 = (s16)s->idx.h[1];
        i0 = (s16)s->idx.h[0];
        gte_ldsz0_m(&v[i0].sz);
        gte_ldsz1_m(&v[i1].sz);
        i1 = (s16)s->idx.h[3];
        i0 = (s16)s->idx.h[2];
        gte_ldsz2_m(&v[i0].sz);
        gte_ldsz3_m(&v[i1].sz);
        gte_avsz4();
        gte_stotz_m(&s->otz);
        z = s->otz;
        if (z < 0x1B) { p++; continue; }
        if (!(s->emitFlags & 1) && z - s->fogStart > 0x100) { p++; continue; }

        if (s->otz >= 0xFC0) {
            s->otz = 0xFBF;
        }

        switch (((s->opz >> 31) & 2) | (s->opz2 > 0)) {
        case 0:
            o0 = ot;

            if (!(s->emitFlags & 1)) {
                o0 = ot + s->otz;
            }

            {
                u32 t;
                t = getaddr24(o0);
                setaddr24m(o0, PTOI(u32, prim.b)<< 8);
                setaddr24m(prim.b, t);
            }

            if (p->h.w0.b.code & 2) {
                prim.w[1] = _get_mode(0, 1, p->h.w0.b.b2 << 2);
                setlen(prim.f4w, 6);
                prim.w++;
            } else {
                setlen(prim.f4w, 5);
            }

            z = ((s->otz - s->fogStart) * s->fogScale) >> 12;
            s->ci.w = p->unkC.w;
            s->otz = z;

            if (z >= 0) {
                if (z < 0x1001) {
                    t = z;
                } else {
                    t = 0x1000;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            gte_ldrgb_m((CVECTOR *)((u8 *)s + (s->ci.b[0] << 2)));
            gte_lddp_n(t);
            gte_dpcs();
            gte_strgb(&prim.f4w->r0);
            prim.f4w->xy0 = s->sxy[0].w;
            gte_stsxy3_f4x(prim.f4w);
            prim.f4w->code = p->h.w0.b.code;
            prim.f4w++;
            p++;
            break;
        case 1:
            o1 = ot;

            if (!(s->emitFlags & 1)) {
                o1 = ot + s->otz;
            }

            {
                u32 t;
                t = getaddr24(o1);
                setaddr24m(o1, PTOI(u32, prim.b)<< 8);
                setaddr24m(prim.b, t);
            }

            if (s->w0.b[3] & 2) {
                prim.w[1] = _get_mode(0, 1, s->w0.b[2] << 2);
                setlen(prim.f4w, 5);
                prim.w++;
            } else {
                setlen(prim.f3w, 4);
            }

            z = ((s->otz - s->fogStart) * s->fogScale) >> 12;
            s->ci.w = p->unkC.w;
            s->otz = z;

            if (z >= 0) {
                if (z < 0x1001) {
                    t = z;
                } else {
                    t = 0x1000;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            gte_ldrgb_m((CVECTOR *)((u8 *)s + (s->ci.b[0] << 2)));
            gte_lddp_n(t);
            gte_dpcs();
            {
            u32 q;
            q = s->sxy[0].w;
            gte_stsxy_mm(13, &prim.f3w->xy1);
            gte_stsxy_mm(14, &prim.f3w->xy2);
            prim.f3w->xy0 = q;
            }

            gte_strgb(&prim.f4w->r0);
            prim.f3w->code = GPU_CODE_POLY_F3;
            prim.f3w++;
            { p++; continue; }
        case 2:
            o2 = ot;

            if (!(s->emitFlags & 1)) {
                o2 += s->otz;
            }

            {
                u32 t;
                t = getaddr24(o2);
                setaddr24m(o2, PTOI(u32, prim.b)<< 8);
                setaddr24m(prim.b, t);
            }

            if (s->w0.b[3] & 2) {
                prim.w[1] = _get_mode(0, 1, s->w0.b[2] << 2);
                setlen(prim.f4w, 5);
                prim.w++;
            } else {
                setlen(prim.f3w, 4);
            }

            z = ((s->otz - s->fogStart) * s->fogScale) >> 12;
            s->ci.w = p->unkC.w;
            s->otz = z;

            if (z >= 0) {
                if (z < 0x1001) {
                    t = z;
                } else {
                    t = 0x1000;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            gte_ldrgb_m((CVECTOR *)((u8 *)s + (s->ci.b[0] << 2)));
            gte_lddp_n(t);
            gte_dpcs();
            gte_stsxy_mm(12, &prim.f3w->xy2);
            gte_stsxy_mm(13, &prim.f3w->xy0);
            gte_stsxy_mm(14, &prim.f3w->xy1);
            gte_strgb(&prim.f4w->r0);
            prim.f3w->code = GPU_CODE_POLY_F3;
            prim.f3w++;
            { p++; continue; }
        case 3:
        skip:
            p++;
            break;
        }
    } while ((p->h.w0.b.code & 0xFC) == 0x28);

    D_800EC414_gamePrim = prim.b;
    return p;
}

#undef s

#define s (sp.p)

PrimTex *Model_EmitFT3_8001980C(u32 *ot, PrimTex *p, ProjVert *v) {
    #ifdef APE_NATIVE
    EmitTex3ScratchPtr sp = { (EmitTex3Scratch *)(uintptr_t)psx_scratchpad };
    #else
    EmitTex3ScratchPtr sp = { (EmitTex3Scratch *)0x1F800000 };
    #endif
    PacketPtr prim;
    u32 w0, w1;
    u32 a, b, c;
    s32 x0, x1; s16 x2;
    s32 mn, mx;
    s32 t;
    s32 i0, i1, i2;
    s32 my; s16 y2;
    s32 zb, zc, nr;
    u8 fl;

    prim.b = (u8 *)D_800EC414_gamePrim;

    do {
        w0 = p->h.w1;
        w1 = p->h.w2;
        a = w0 & 0xFFFF;
        b = w0 >> 16;
        s->idx.w[0] = w0;
        a = v[a].sxy;
        b = v[b].sxy;
        c = w1 & 0xFFFF;
        s->idx.w[1] = w1;
        c = v[c].sxy;
        gte_ldsxy012(a, b, c);
        s->sxy[0].w = a;
        s->sxy[1].w = b;
        s->sxy[2].w = c;
        gte_nclip_b();
        x0 = s->sxy[0].d.vx;
        x1 = s->sxy[1].d.vx;
        x2 = s->sxy[2].d.vx;
        mn = x2;

        if (x1 < x0) {
            mx = mn;
            if (mx < x0) mx = x0;

            if (x1 < mn) mn = x1;
        } else {
            mx = mn;
            if (mx < x1) mx = x1;

            if (x0 < mn) mn = x0;
        }

        if (mx < 0 || mn > MODEL_CULL_X) {
            p++;
            continue;
        }

        gte_stopz(&s->opz);

        if (s->opz < 0) {
            p++;
            continue;
        }

        x0 = s->sxy[0].d.vy;
        x1 = s->sxy[1].d.vy;
        y2 = s->sxy[2].d.vy;
        mn = y2;

        if (x1 < x0) {
            my = mn;
            if (my < x0) my = x0;

            if (x1 < mn) mn = x1;
        } else {
            my = mn;
            if (my < x1) my = x1;

            if (x0 < mn) mn = x0;
        }

        if (my < 0 || mn > 0x100) {
            p++;
            continue;
        }

        t = mx; // dead: keeps mx/my canonical over mn in cse; needed for the byte match
        t = my;
        i0 = (s16)s->idx.h[0];
        i1 = (s16)s->idx.h[1];
        i2 = (s16)s->idx.h[2];
        gte_ldsz1_m(&v[i0].sz);
        gte_ldsz2_m(&v[i1].sz);
        gte_ldsz3_m(&v[i2].sz);
        gte_avsz3();
        gte_stotz_m(&s->otz);

        if (s->otz < 0x1B) {
            p++;
            continue;
        }

        nr = s->fogStart << 2;
        s->w0.w = p->h.w0.w;
        gte_ReadSZ123(x0, zb, zc);
        x0 = (x0 - nr) << 2;
        zb = (zb - nr) << 2;
        zc = (zc - nr) << 2;

        if (x0 < 0) x0 = 0;
        gte_ldsz1r(x0);

        if (zb < 0) zb = 0;
        gte_ldsz2r(zb);

        if (zc < 0) zc = 0;
        gte_ldsz3r(zc);

        if ((x0 == 0 && zb == 0 && zc == 0) || (x0 > 0x1000 && zb > 0x1000 && zc > 0x1000) || ((fl = s->emitFlags) & 1)) {
            s->mode = EMIT_FOG_NONE;
        } else if ((fl & EMIT_FLAG_NO_FOG_BLEND) || (s->w0.b[3] & 2) || !s->w0.b[2]) {
            s->mode = EMIT_FOG_SHADE;
        } else {
            s->mode = EMIT_FOG_SHADE | EMIT_FOG_OVERLAY;
        }

        if (!(s->emitFlags & 1) && s->fogStart < s->otz && s->mode == EMIT_FOG_NONE) {
            p++;
            continue;
        }

        if (s->otz >= 0xFC0) {
            s->otz = 0xFBF;
        }

        s->tpage = p->unk10.h[1];
        s->ci.w = p->unk18.w;

        if (s->mode != EMIT_FOG_NONE) {
            if (!(s->emitFlags & EMIT_FLAG_NO_FOG_BLEND)) {
                x0 = s->w0.b[3];
                if (!(x0 & 2)) {
                    s->w0.b[3] = x0 | 2;

                    if (s->emitFlags & 8) {
                        s->tpage = s->tpage & 0xFF9F;
                    } else {
                        s->tpage = (s->tpage & 0xFF9F) | 0x20;
                    }
                }
            }

            gte_ReadSZ1(t);
            gte_ldrgb_m(&s->cols[s->ci.b[0]]);
            gte_lddp_n(t);
            gte_dpcs();
            gte_strgb_m(&prim.gt3w->rgbc);
            gte_ReadSZ2(t);
            gte_lddp(t);
            gte_dpcs();
            gte_strgb_m(&prim.gt3w->rgb1);
            gte_ReadSZ3r(t);
            gte_stsxy1_mm(&prim.gt3w->xy1);
            gte_lddp(t);
            gte_dpcs();
            gte_strgb_m(&prim.gt3w->rgb2);
            gte_stsxy2_mm(&prim.gt3w->xy2);
            prim.gt3w->xy0 = s->sxy[0].w;
            prim.gt3w->uvc0 = p->unkC.w + (s->clutOffset << 16);
            prim.gt3w->uvt1 = p->unk10.h[0] | (s->tpage << 16);
            prim.gt3w->uv2 = p->unk14.h[0];
            setlen(prim.gt3w, 9);
            prim.gt3w->rgbc.c.code = (s->w0.b[3] & 3) | 0x34;
            addp((u32 *)(PTOI(u32, ot)+ (s->otz << 2)), prim.b);
            prim.gt3w++;

            if (s->mode & EMIT_FOG_OVERLAY) {
                gte_ldRGB(-1);
                gte_ReadSZ1(t);
                gte_lddp(t);
                t = s->sxy[0].w;
                gte_dpcs();
                prim.g3m->xy0 = t;
                gte_strgb_m(&prim.g3m->r0);
                gte_ReadSZ2(t);
                gte_lddp(t);
                t = s->sxy[1].w;
                gte_dpcs();
                prim.g3m->mode = _get_mode(0, 1, getTPage(0, 2, 0, 0));
                setlen(prim.g3m, 7);
                prim.g3m->code = (GPU_CODE_POLY_G3 | GPU_CODE_SEMI_TRANS);
                prim.g3m->xy1 = t;
                gte_strgb_m(&prim.g3m->rgb1);
                gte_ReadSZ3r(t);
                gte_lddp(t);
                t = s->sxy[2].w;
                gte_dpcs();
                prim.g3m->xy2 = t;
                gte_strgb_m(&prim.g3m->rgb2);
                addp((u32 *)(PTOI(u32, ot)+ (s->otz << 2)), prim.b);
                prim.g3m++;
            }
        } else {
            prim.ft3w->rgbc.w = *(u32 *)&s->cols[p->unk18.b[0]];
            prim.ft3w->xy0 = s->sxy[0].w;
            gte_stsxy1_mm(&prim.ft3w->xy1);
            gte_stsxy2_mm(&prim.ft3w->xy2);
            prim.ft3w->uvc0 = p->unkC.w + (s->clutOffset << 16);
            prim.ft3w->uvt1 = p->unk10.h[0] | (s->tpage << 16);
            prim.ft3w->uv2 = p->unk14.h[0];
            setlen(prim.ft3w, 7);
            prim.ft3w->rgbc.c.code = s->w0.b[3];
            b = PTOI(u32, ot);

            if (!(s->emitFlags & 1)) {
                b += s->otz << 2;
            }

            {
                u32 t;
                t = getaddr24(b);
                setaddr24m(b, PTOI(u32, prim.b)<< 8);
                setaddr24m(prim.b, t);
            }

            prim.ft3w++;
        }

        p++;
    } while ((p->h.w0.b.code & 0xFC) == 0x24);

    D_800EC414_gamePrim = prim.b;
    return p;
}

#undef s

#define s (sp.p)

PrimTex *Model_EmitGT3_80019DFC(u32 *ot, PrimTex *p, ProjVert *v) {
    #ifdef APE_NATIVE
    EmitTex3ScratchPtr sp = { (EmitTex3Scratch *)(uintptr_t)psx_scratchpad };
    #else
    EmitTex3ScratchPtr sp = { (EmitTex3Scratch *)0x1F800000 };
    #endif
    PacketPtr prim;
    u32 w0, w1;
    u32 a, b, c;
    s32 x0, x1; s16 x2;
    s32 mn, mx;
    s32 t;
    s32 i0, i1, i2;
    s32 my; s16 y2;
    s32 zb, zc, nr;
    u8 fl;
    s32 k1, k2;

    prim.b = (u8 *)D_800EC414_gamePrim;

    do {
        w0 = p->h.w1;
        w1 = p->h.w2;
        a = w0 & 0xFFFF;
        b = w0 >> 16;
        s->idx.w[0] = w0;
        a = v[a].sxy;
        b = v[b].sxy;
        c = w1 & 0xFFFF;
        s->idx.w[1] = w1;
        c = v[c].sxy;
        gte_ldsxy012(a, b, c);
        s->sxy[0].w = a;
        s->sxy[1].w = b;
        s->sxy[2].w = c;
        gte_nclip_b();
        x0 = s->sxy[0].d.vx;
        x1 = s->sxy[1].d.vx;
        x2 = s->sxy[2].d.vx;
        mn = x2;

        if (x1 < x0) {
            mx = mn;
            if (mx < x0) mx = x0;

            if (x1 < mn) mn = x1;
        } else {
            mx = mn;
            if (mx < x1) mx = x1;

            if (x0 < mn) mn = x0;
        }

        if (mx < 0 || mn > MODEL_CULL_X) { p++; continue; }
        gte_stopz(&s->opz);

        if (s->opz < 0) { p++; continue; }
        x0 = s->sxy[0].d.vy;
        x1 = s->sxy[1].d.vy;
        y2 = s->sxy[2].d.vy;
        mn = y2;

        if (x1 < x0) {
            my = mn;
            if (my < x0) my = x0;

            if (x1 < mn) mn = x1;
        } else {
            my = mn;
            if (my < x1) my = x1;

            if (x0 < mn) mn = x0;
        }

        if (my < 0 || mn > 0x100) { p++; continue; }
        t = mx; // dead: keeps mx/my canonical over mn in cse; needed for the byte match
        t = my;
        i0 = (s16)s->idx.h[0];
        i1 = (s16)s->idx.h[1];
        i2 = (s16)s->idx.h[2];
        gte_ldsz1_m(&v[i0].sz);
        gte_ldsz2_m(&v[i1].sz);
        gte_ldsz3_m(&v[i2].sz);
        gte_avsz3();
        gte_stotz_m(&s->otz);

        if (s->otz < 0x1B) { p++; continue; } // own copy: p's ref count decides p/prim regs
        {
        u32 w_; u16 tp_;
        w_ = p->h.w0.w;
        tp_ = p->unk10.h[1];
        s->w0.w = w_;
        nr = s->fogStart << 2;
        s->tpage = tp_;
        }

        gte_ReadSZ123(x0, zb, zc);
        x0 = (x0 - nr) << 2;
        zb = (zb - nr) << 2;
        zc = (zc - nr) << 2;

        if (x0 < 0) x0 = 0;
        gte_ldsz1r(x0);

        if (zb < 0) zb = 0;
        gte_ldsz2r(zb);

        if (zc < 0) zc = 0;
        gte_ldsz3r(zc);

        if ((x0 == 0 && zb == 0 && zc == 0) || (x0 > 0x1000 && zb > 0x1000 && zc > 0x1000) || ((fl = s->emitFlags) & 1)) {
            s->mode = EMIT_FOG_NONE;
        } else if ((fl & EMIT_FLAG_NO_FOG_BLEND) || (s->w0.b[3] & 2) || !s->w0.b[2]) {
            s->mode = EMIT_FOG_SHADE;
        } else {
            s->mode = EMIT_FOG_SHADE | EMIT_FOG_OVERLAY;
        }

        if (!(s->emitFlags & 1) && s->fogStart < s->otz && s->mode == EMIT_FOG_NONE) {
            p++;
            continue;
        }

        s->ci.w = p->unk18.w;

        if (s->otz >= 0xFC0) {
            s->otz = 0xFBF;
        }

        if (s->mode != EMIT_FOG_NONE) {
            if (!(s->emitFlags & EMIT_FLAG_NO_FOG_BLEND)) {
                x0 = s->w0.b[3];
                if (!(x0 & 2)) {
                    s->w0.b[3] = x0 | 2;
                    if (s->w0.b[2] != 0) {
                        s->tpage = (s->tpage & 0xFF9F) | 0x20;
                    } else {
                        s->tpage = s->tpage & 0xFF9F;
                    }
                }
            }

            gte_ReadSZ1(t);
            gte_ldrgb_m(&s->cols[s->ci.b[0]]);
            gte_lddp_n(t);
            t = s->sxy[0].w;
            gte_dpcs();
            k1 = s->ci.b[1];
            prim.gt3w->xy0 = t;
            gte_strgb_m(&prim.gt3w->rgbc.w);
            gte_ReadSZ2(t);
            gte_ldrgb_m(&s->cols[k1]);
            gte_lddp_n(t);
            t = s->sxy[1].w;
            gte_dpcs();
            k2 = s->ci.b[2];
            prim.gt3w->len = 9;
            prim.gt3w->xy1 = t;
            gte_strgb_m(&prim.gt3w->rgb1);
            gte_ReadSZ3r(t);
            gte_ldrgb_m(&s->cols[k2]);
            gte_lddp_n(t);
            t = s->sxy[2].w;
            gte_dpcs();
            prim.gt3w->rgbc.c.code = s->w0.b[3];
            prim.gt3w->xy2 = t;
            gte_strgb_m(&prim.gt3w->rgb2);
            {
            u32 tp_, c_, w_, u_, u2_, j_, k_;
            c_ = s->clutOffset;
            w_ = p->unkC.w;
            u_ = p->unk10.h[0];
            tp_ = s->tpage;
            u2_ = p->unk14.h[0];

            do {} while (0); // sched1 barrier; needed for the byte match
            j_ = w_ + (c_ << 16);
            k_ = u_ | (tp_ << 16);
            do {} while (0); // sched1 barrier; needed for the byte match
            prim.gt3w->uvc0 = j_;
            prim.gt3w->uvt1 = k_;
            prim.gt3w->uv2 = u2_;
            }

            addp((u32 *)(PTOI(u32, ot)+ (s->otz << 2)), prim.b);
            prim.gt3w++;

            if (s->mode & EMIT_FOG_OVERLAY) {
                s32 t_;
                gte_ldRGB(-1);
                gte_ReadSZ1(t_);
                gte_lddp(t_);
                t_ = s->sxy[0].w;
                gte_dpcs();
                prim.g3m->xy0 = t_;
                gte_strgb_m(&prim.g3m->r0);
                gte_ReadSZ2(t_);
                gte_lddp(t_);
                t_ = s->sxy[1].w;
                gte_dpcs();
                prim.g3m->len = 7;
                prim.g3m->mode = _get_mode(0, 1, getTPage(0, 2, 0, 0));
                prim.g3m->code = (GPU_CODE_POLY_G3 | GPU_CODE_SEMI_TRANS);
                prim.g3m->xy1 = t_;
                gte_strgb_m(&prim.g3m->rgb1);
                gte_ReadSZ3r(t_);
                gte_lddp(t_);
                t_ = s->sxy[2].w;
                gte_dpcs();
                prim.g3m->xy2 = t_;
                gte_strgb_m(&prim.g3m->rgb2);
                addp((u32 *)(PTOI(u32, ot)+ (s->otz << 2)), prim.b);
                prim.g3m++;
                p++;
                continue;
            }
        } else {
            gte_stsxy3_mm(&prim.gt3w->xy0, &prim.gt3w->xy1, &prim.gt3w->xy2);
            {
            s32 k0, k1, k2;
            u32 c1_, c2_;
            k0 = s->ci.b[0];
            k1 = s->ci.b[1];
            k2 = s->ci.b[2];
            prim.gt3w->rgbc.w = *(u32 *)&s->cols[k0];
            c2_ = *(u32 *)&s->cols[k2];
            c1_ = *(u32 *)&s->cols[k1];
            prim.gt3w->len = 9;
            prim.gt3w->rgb1 = c1_;
            prim.gt3w->rgb2 = c2_;
            }

            prim.gt3w->rgbc.c.code = s->w0.b[3];
            {
            u32 tp_, c_, w_, u_, u2_, j_, k_;
            c_ = s->clutOffset;
            w_ = p->unkC.w;
            u_ = p->unk10.h[0];
            tp_ = s->tpage;
            u2_ = p->unk14.h[0];

            do {} while (0); // sched1 barrier; needed for the byte match
            j_ = w_ + (c_ << 16);
            k_ = u_ | (tp_ << 16);
            do {} while (0); // sched1 barrier; needed for the byte match
            prim.gt3w->uvc0 = j_;
            prim.gt3w->uvt1 = k_;
            prim.gt3w->uv2 = u2_;
            }

            b = PTOI(u32, ot);

            if (!(s->emitFlags & 1)) {
                b += s->otz << 2;
            }

            {
                u32 t = getaddr24(b);
                setaddr24m(b, PTOI(u32, prim.b)<< 8);
                setaddr24m(prim.b, t);
            }

            prim.gt3w++;
            p++;
            continue;
        }

        p++;
    } while ((p->h.w0.b.code & 0xFC) == 0x34);

    D_800EC414_gamePrim = prim.b;
    return p;
}

#undef s

// Flags7Model draw with emit mode 7: lights the colours, then the Model_EmitPrims prim-code dispatch inlined as a loop. Callers: RoomModels_Draw_80016F54 (room drawing) and three BNS segments.
void Model_DrawFlags7_8001A434(void *ot, void *verts, RoomModel *model) {
    ModelPrims p;
    Flags7Scratch *s;
    u32 *src;
    s32 i;
    s32 n;

    #ifdef APE_NATIVE
    s = (Flags7Scratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (Flags7Scratch *)0x1F800000;
    #endif
    p.h = model->prims;
    #ifdef APE_NATIVE
    ((Flags7Scratch *)(uintptr_t)psx_scratchpad)->emitFlags = 7;
    #else
    ((Flags7Scratch *)0x1F800000)->emitFlags = 7;
    #endif
    n = model->model->count;
    src = model->colors;

    for (i = 0; i < n; i++) {
        gte_ldirv(0x1000, 0, 0);
        gte_ldrgb(&src[i]);
        gte_cc();
        gte_strgb(&s->cols[i]);
    }
    while (1) {
        switch (p.h->w0.b.code & 0xFC) {
        case 0x20:
            p.f3 = Model_EmitF3_80018EC0(ot, p.f3, verts);
            break;
        case 0x24:
            p.tex = Model_EmitFT3_8001980C(ot, p.tex, verts);
            break;
        case 0x28:
            p.ci = Model_EmitF4_800191F8(ot, p.ci, verts);
            break;
        case 0x2C:
            p.tex = Model_EmitFT4_8001A5B8(ot, p.tex, verts);
            break;
        case 0x30:
            p.ci = Model_EmitG3_80018270(ot, p.ci, verts);
            break;
        case 0x34:
            p.tex = Model_EmitGT3_80019DFC(ot, p.tex, verts);
            break;
        case 0x38:
            p.ci = Model_EmitG4_80018624(ot, p.ci, verts);
            break;
        case 0x3C:
            p.tex = Model_EmitGT4_8001B3EC(ot, p.tex, verts);
            break;
        default:
            return;
        }
    }
}

#define s (sp.p)
#define WK w
#define addp(o, p) { \
    u32 _t = getaddr24(o); \
    setaddr24m(o, PTOI(u32, p) << 8); \
    setaddr24m(p, _t); \
}

PrimTex *Model_EmitFT4_8001A5B8(u32 *ot, PrimTex *p, ProjVertZ *v) {
    #ifdef APE_NATIVE
    EmitFT4ScratchPtr sp = { (EmitFT4Scratch *)(uintptr_t)psx_scratchpad };
    #else
    EmitFT4ScratchPtr sp = { (EmitFT4Scratch *)0x1F800000 };
    #endif
    PacketPtr prim;

    QuadFT4 *w;
    u32 w0, w1;
    u32 a, b;
    s32 x0, x1, x2, x3;
    s32 mn, mx;
    s32 z0, z1, z2, z3, nr;
    s32 i0, i1;
    s32 depth;
    u32 *o0, *o1, *o2;
    u32 t, gt4Uv3, ft4Uv3, ft3Uv2;

    prim.b = (u8 *)D_800EC414_gamePrim;

    do {
        w0 = p->h.w1;
        w1 = p->h.w2;
        a = w0 & 0xFFFF;
        b = w0 >> 16;
        s->idx.w[0] = w0;
        w0 = w1 & 0xFFFF;
        a = v[a].sxy;
        b = v[b].sxy;
        gte_ldsxy01r(a, b);
        s->idx.w[1] = w1;
        w1 = w1 >> 16;
        w0 = v[w0].sxy;
        w1 = v[w1].sxy;
        s->sxy[0].w = a;
        s->sxy[1].w = b;
        gte_ldsxy2r(w0);
        s->sxy[2].w = w0;
        s->sxy[3].w = w1;
        gte_nclip_b();
        // do/while(0): loop-depth weight steers register allocation; needed for the byte match.
        // Inside it a continue would only leave the block, hence the goto skip.
        do {
        x0 = s->sxy[0].d.vx;
        x1 = *(s32 *)&s->sxy[0].d.vy >> 16;
        if (x1 < x0) {
            x1 = x0;
            x0 = s->sxy[1].d.vx;
        }

        x2 = s->sxy[2].d.vx;
        x3 = *(s32 *)&s->sxy[2].d.vy >> 16;
        if (x3 < x2) {
            x3 = x2;
            x2 = s->sxy[3].d.vx;
        }

        mx = x3;
        if (mx < x1) mx = x1;
        mn = x2;
        if (x0 < mn) mn = x0;
        if (mx < 0 || mn > MODEL_CULL_X) goto skip;
        gte_stopz(&s->opz);
        gte_ldsxy0_p(&s->sxy[3]);
        gte_nclip();
        x0 = s->sxy[0].d.vy;
        x1 = (s32)(*(u32 *)&s->sxy[1].d.vy << 16) >> 16;
        if (x1 < x0) {
            x1 = x0;
            x0 = s->sxy[1].d.vy;
        }

        x2 = s->sxy[2].d.vy;
        x3 = (s32)(*(u32 *)&s->sxy[3].d.vy << 16) >> 16;
        if (x3 < x2) {
            x3 = x2;
            x2 = s->sxy[3].d.vy;
        }

        mx = x3;
        if (mx < x1) mx = x1;
        mn = x2;
        if (x0 < mn) mn = x0;
        if (mx < 0 || mn > 0x100) goto skip;
        } while (0);

        {
        u32 r0, r1;
        r0 = p->h.w0.w;
        r1 = p->unk10.h[1];
        s->w0.w = r0;
        s->tpage = r1;
        }

        gte_stopz(&s->opz2);
        i1 = (s16)s->idx.h[1];
        i0 = (s16)s->idx.h[0];
        gte_ldsz0_m(&v[i0].z.sz);
        gte_ldsz1_m(&v[i1].z.sz);
        i1 = (s16)s->idx.h[3];
        i0 = (s16)s->idx.h[2];
        gte_ldsz2_m(&v[i0].z.sz);
        gte_ldsz3_m(&v[i1].z.sz);
        gte_avsz4();
        gte_stotz_m(&s->otz);

        if (s->otz < 0x1B) { p++; continue; }
        nr = s->fogStart << 2;
        gte_ReadSZ4r(z0, z1, z2, z3);
        z0 = (z0 - nr) << 2;
        z1 = (z1 - nr) << 2;
        z2 = (z2 - nr) << 2;
        z3 = (z3 - nr) << 2;

        if (z0 < 0) z0 = 0;
        gte_ldszn_r(16, z0);

        if (z1 < 0) z1 = 0;
        gte_ldszn_r(17, z1);

        if (z2 < 0) z2 = 0;
        gte_ldszn_r(18, z2);

        if (z3 < 0) z3 = 0;
        gte_ldszn_r(19, z3);

        if (!(z0 != 0 || z1 != 0 || z2 != 0 || z3 != 0)
            || !(z0 < 0x1001 || z1 < 0x1001 || z2 < 0x1001 || z3 < 0x1001)
            || (s->emitFlags & 1)) {
            s->clip = EMIT_FOG_NONE;
        } else if (s->emitFlags & EMIT_FLAG_NO_FOG_BLEND) {
            s->clip = EMIT_FOG_SHADE;
        } else if (s->w0.b[3] & 2) {
            s->clip = EMIT_FOG_SHADE;
        } else if (s->w0.b[2] != 0) {
            s->clip = EMIT_FOG_SHADE | EMIT_FOG_OVERLAY;
        } else {
            s->clip = EMIT_FOG_SHADE;
        }

        if (!(s->emitFlags & 1) && s->fogStart < s->otz && !s->clip) { p++; continue; }

        if (s->otz >= 0xFC0) {
            s->otz = 0xFBF;
        }

        if (s->opz > 0) {
            if (s->opz2 < 0) {
                if (s->clip) {
                    if (!(s->emitFlags & EMIT_FLAG_NO_FOG_BLEND) && !(s->w0.b[3] & 2)) {
                        s->w0.b[3] |= 2;
                        if (s->w0.b[2]) {
                            s->tpage = (s->tpage & 0xFF9F) | 0x20;
                        } else {
                            s->tpage &= 0xFF9F;
                        }
                    }

                    {
                        s32 zz;
                        s->ci.w = p->unk18.w;
                        gte_stszn_r(16, zz);
                        gte_ldrgb((CVECTOR *)((s->ci.b[0] << 2) + PTOI(u32, s)));
                        gte_lddp_n(zz);
                        gte_dpcs();
                        gte_strgb_m(&prim.gt4w->rc0.w);
                        gte_stszn_r(17, zz);
                        gte_stsxy_mm(12, &prim.gt4w->xy3);
                        gte_lddp(zz);
                        gte_dpcs();
                        gte_strgb_m(&prim.gt4w->rgb1);
                        gte_stszn_r(18, zz);
                        gte_stsxy_mm(13, &prim.gt4w->xy1);
                        gte_lddp(zz);
                        gte_dpcs();
                        gte_strgb_m(&prim.gt4w->rgb2);
                        gte_stszn_r(19, zz);
                        gte_stsxy_mm(14, &prim.gt4w->xy2);
                        gte_lddp(zz);
                        gte_dpcs();
                        gte_strgb_m(&prim.gt4w->rgb3);
                    }

                    prim.gt4w->xy0 = s->sxy[0].w;
                    prim.gt4w->uvc0 = p->unkC.w + (s->clutOffset << 16);
                    prim.gt4w->uvt1 = p->unk10.h[0] | (s->tpage << 16);
                    prim.gt4w->uv2 = p->unk14.h[0];
                    gt4Uv3 = p->unk14.h[1];
                    prim.gt4w->len = 0xC;
                    prim.gt4w->uv3 = gt4Uv3;
                    prim.gt4w->rc0.b.code = s->w0.b[3] | 0x10;
                    addp(ot + s->otz, prim.b);
                    prim.gt4w++;

                    if (!(s->clip & EMIT_FOG_OVERLAY)) { p++; continue; }
                    {
                        s32 zz;
                        gte_ldRGB(-1);
                        gte_stszn_r(16, zz);
                        gte_lddp_n(zz);
                        zz = s->sxy[0].w;
                        gte_dpcs();
                        prim.g4m->xy0 = zz;
                        gte_strgb_m(&prim.g4m->r0);
                        gte_stszn_r(17, zz);
                        gte_lddp_n(zz);
                        zz = s->sxy[1].w;
                        gte_dpcs();
                        prim.g4m->mode = _get_mode(0, 1, getTPage(0, 2, 0, 0));
                        prim.g4m->len = 9;
                        prim.g4m->code = (GPU_CODE_POLY_G4 | GPU_CODE_SEMI_TRANS);
                        prim.g4m->xy1 = zz;
                        gte_strgb_m(&prim.g4m->rgb1);
                        gte_stszn_r(18, zz);
                        gte_lddp_n(zz);
                        zz = s->sxy[2].w;
                        gte_dpcs();
                        prim.g4m->xy2 = zz;
                        gte_strgb_m(&prim.g4m->rgb2);
                        gte_stszn_r(19, zz);
                        gte_lddp_n(zz);
                        zz = s->sxy[3].w;
                        gte_dpcs();
                        prim.g4m->xy3 = zz;
                        gte_strgb_m(&prim.g4m->rgb3);
                    }

                    addp(ot + s->otz, prim.b);
                    prim.g4m++;
                    { p++; continue; }
                }

                if (s->opz - s->opz2 < 0x1388 || (s->w0.b[3] & 2) || (s->emitFlags & EMIT_FLAG_NO_SUBDIV)) {
                    prim.ft4h->rc.w = *(u32 *)&s->cols[p->unk18.b[0]];
                    prim.ft4h->xy0 = s->sxy[0].w;
                    gte_stsxy_mm(12, &prim.ft4h->xy3);
                    gte_stsxy_mm(13, &prim.ft4h->xy1);
                    gte_stsxy_mm(14, &prim.ft4h->xy2);
                    prim.ft4h->uvc0_ = p->unkC.w + (s->clutOffset << 16);
                    prim.ft4h->uvt1_ = p->unk10.h[0] | (s->tpage << 16);
                    prim.ft4h->uv2_ = p->unk14.h[0];
                    ft4Uv3 = p->unk14.h[1];
                    prim.ft4h->len = 9;
                    prim.ft4h->uv3_ = ft4Uv3;
                    prim.ft4h->rc.b.code = s->w0.b[3];
                    o0 = ot;
                    if (!(s->emitFlags & 1)) o0 = ot + s->otz;
                    addp(o0, prim.b);
                    prim.ft4h++;
                    { p++; continue; }
                }

                    w = (QuadFT4 *)(sp.i | 0x280);
                    {
                    s32 za, zd;
                    i0 = (s16)s->idx.h[2];
                    za = v[i0].z.h.z;
                    i1 = (s16)s->idx.h[3];
                    WK->v[2].zz.f.z = za;
                    za = v[i1].z.h.z;
                    i0 = (s16)s->idx.h[0];
                    WK->v[3].zz.f.z = za;
                    za = v[i0].z.h.z;
                    i1 = (s16)s->idx.h[1];
                    WK->v[0].zz.f.z = za;
                    {
                        u32 q2, q3, q0, q1;
                        q2 = s->sxy[2].w;
                        q3 = s->sxy[3].w;
                        q0 = s->sxy[0].w;
                        q1 = s->sxy[1].w;
                        zd = v[i1].z.h.z;
                        WK->v[2].sxy.w = q2;
                        WK->v[3].sxy.w = q3;
                        WK->v[0].sxy.w = q0;
                        WK->v[1].sxy.w = q1;
                        WK->v[1].zz.f.z = zd;
                    }

                    WK->rgb = *(u32 *)&s->cols[p->unk18.b[0]];
                    }

                    WK->uvc0 = p->unkC.w;
                    WK->uvt1 = p->unk10.w;
                    depth = 1;
                    {
                    s32 oz;
                    t = p->unk14.w;
                    oz = s->opz;
                    WK->code = s->w0.b[3];
                    WK->uv23 = t;

                    if (oz >= 0x4E21) depth = 2;
                    }

                    #ifdef APE_NATIVE
                    prim.b = (u8 *)Model_SubdivFT4_8001E848(ot, prim.b, (SubdivQuadFT4 *)((uintptr_t)psx_scratchpad + 0x280), depth);
                    #else
                    prim.b = (u8 *)Model_SubdivFT4_8001E848(ot, prim.b, (SubdivQuadFT4 *)0x1F800280, depth);
                    #endif
                    { p++; continue; }
            }

            if (s->clip) {
                if (!(s->emitFlags & EMIT_FLAG_NO_FOG_BLEND) && !(s->w0.b[3] & 2)) {
                    s->w0.b[3] |= 2;
                    if (s->w0.b[2]) {
                        s->tpage = (s->tpage & 0xFF9F) | 0x20;
                    } else {
                        s->tpage &= 0xFF9F;
                    }
                }

                {
                    s32 zz;
                    s->ci.w = p->unk18.w;
                    gte_stszn_r(16, zz);
                    gte_ldrgb((CVECTOR *)((s->ci.b[0] << 2) + PTOI(u32, s)));
                    gte_lddp_n(zz);
                    gte_dpcs();
                    gte_strgb_m(&prim.gt3w->rgbc.w);
                    gte_stszn_r(17, zz);
                    gte_lddp_n(zz);
                    gte_dpcs();
                    gte_strgb_m(&prim.gt3w->rgb1);
                    gte_stszn_r(18, zz);
                    gte_stsxy_mm(13, &prim.gt3w->xy1);
                    gte_lddp(zz);
                    gte_dpcs();
                    gte_strgb_m(&prim.gt3w->rgb2);
                    gte_stsxy_mm(14, &prim.gt3w->xy2);
                }

                prim.gt3w->xy0 = s->sxy[0].w;
                prim.gt3w->uvc0 = p->unkC.w + (s->clutOffset << 16);
                prim.gt3w->uvt1 = p->unk10.h[0] | (s->tpage << 16);
                prim.gt3w->uv2 = p->unk14.h[0];
                prim.gt3w->len = 9;
                prim.gt3w->rgbc.c.code = (s->w0.b[3] & 3) | 0x34;
                addp(ot + s->otz, prim.b);
                prim.gt3w++;

                if (!(s->clip & EMIT_FOG_OVERLAY)) { p++; continue; }
                {
                    s32 zz;
                    gte_ldRGB(-1);
                    gte_stszn_r(16, zz);
                    gte_lddp_n(zz);
                    zz = s->sxy[0].w;
                    gte_dpcs();
                    prim.g3m->xy0 = zz;
                    gte_strgb_m(&prim.g3m->r0);
                    gte_stszn_r(17, zz);
                    gte_lddp_n(zz);
                    zz = s->sxy[1].w;
                    gte_dpcs();
                    prim.g3m->mode = _get_mode(0, 1, getTPage(0, 2, 0, 0));
                    prim.g3m->len = 7;
                    prim.g3m->code = (GPU_CODE_POLY_G3 | GPU_CODE_SEMI_TRANS);
                    prim.g3m->xy1 = zz;
                    gte_strgb_m(&prim.g3m->rgb1);
                    gte_stszn_r(18, zz);
                    gte_lddp_n(zz);
                    zz = s->sxy[2].w;
                    gte_dpcs();
                    prim.g3m->xy2 = zz;
                    gte_strgb_m(&prim.g3m->rgb2);
                }

                addp(ot + s->otz, prim.b);
                prim.g3m++;
                { p++; continue; }
            }

            prim.ft3w->rgbc.w = *(u32 *)&s->cols[p->unk18.b[0]];
            prim.ft3w->xy0 = s->sxy[0].w;
            gte_stsxy_mm(13, &prim.ft3w->xy1);
            gte_stsxy_mm(14, &prim.ft3w->xy2);
            prim.ft3w->uvc0 = p->unkC.w + (s->clutOffset << 16);
            prim.ft3w->uvt1 = p->unk10.h[0] | (s->tpage << 16);
            ft3Uv2 = p->unk14.h[0];
            prim.ft3w->len = 7;
            prim.ft3w->uv2 = ft3Uv2;
            prim.ft3w->rgbc.c.code = s->w0.b[3] ^ 8;
            o1 = ot;
            if (!(s->emitFlags & 1)) o1 = ot + s->otz;
            addp(o1, prim.b);
            prim.ft3w++;
            { p++; continue; }
        }

        if (s->opz2 >= 0) { p++; continue; }

        if (s->clip) {
            if (!(s->emitFlags & EMIT_FLAG_NO_FOG_BLEND) && !(s->w0.b[3] & 2)) {
                s->w0.b[3] |= 2;
                if (s->w0.b[2]) {
                    s->tpage = (s->tpage & 0xFF9F) | 0x20;
                } else {
                    s->tpage &= 0xFF9F;
                }
            }

            {
                s32 zz;
                s->ci.w = p->unk18.w;
                gte_stszn_r(17, zz);
                gte_ldrgb((CVECTOR *)((s->ci.b[0] << 2) + PTOI(u32, s)));
                gte_lddp_n(zz);
                gte_dpcs();
                gte_strgb_m(&prim.gt3w->rgbc.w);
                gte_stszn_r(18, zz);
                gte_lddp_n(zz);
                gte_dpcs();
                gte_strgb_m(&prim.gt3w->rgb1);
                gte_stszn_r(19, zz);
                gte_stsxy_mm(13, &prim.gt3w->xy0);
                gte_lddp(zz);
                gte_dpcs();
                gte_strgb_m(&prim.gt3w->rgb2);
                gte_stsxy_mm(14, &prim.gt3w->xy1);
                gte_stsxy_mm(12, &prim.gt3w->xy2);
            }

            { u32 y1, y2, y3;
            y1 = p->unk10.h[0] | (p->unkC.h[1] << 16);
            y2 = p->unk14.h[0] | (s->tpage << 16);
            y1 += s->clutOffset << 16;
            y3 = p->unk14.h[1];
            prim.gt3w->len = 9;
            prim.gt3w->uvc0 = y1;
            prim.gt3w->uvt1 = y2;
            prim.gt3w->uv2 = y3;
            }

            prim.gt3w->rgbc.c.code = (s->w0.b[3] & 3) | 0x34;
            addp(ot + s->otz, prim.b);
            prim.gt3w++;

            if (!(s->clip & EMIT_FOG_OVERLAY)) { p++; continue; }
            {
                s32 zz;
                gte_ldRGB(-1);
                gte_stszn_r(17, zz);
                gte_lddp_n(zz);
                zz = s->sxy[1].w;
                gte_dpcs();
                prim.g3m->xy0 = zz;
                gte_strgb_m(&prim.g3m->r0);
                gte_stszn_r(18, zz);
                gte_lddp_n(zz);
                zz = s->sxy[2].w;
                gte_dpcs();
                prim.g3m->mode = _get_mode(0, 1, getTPage(0, 2, 0, 0));
                prim.g3m->len = 7;
                prim.g3m->code = (GPU_CODE_POLY_G3 | GPU_CODE_SEMI_TRANS);
                prim.g3m->xy1 = zz;
                gte_strgb_m(&prim.g3m->rgb1);
                gte_stszn_r(19, zz);
                gte_lddp_n(zz);
                zz = s->sxy[3].w;
                gte_dpcs();
                prim.g3m->xy2 = zz;
                gte_strgb_m(&prim.g3m->rgb2);
            }

            addp(ot + s->otz, prim.b);
            prim.g3m++;
            { p++; continue; }
        }

        prim.ft3w->rgbc.w = *(u32 *)&s->cols[p->unk18.b[0]];
        gte_stsxy_mm(13, &prim.ft3w->xy0);
        gte_stsxy_mm(14, &prim.ft3w->xy1);
        gte_stsxy_mm(12, &prim.ft3w->xy2);
        { u32 x1, x2, x3;
        x1 = p->unk10.h[0] | (p->unkC.h[1] << 16);
        x2 = p->unk14.h[0] | (s->tpage << 16);
        x1 += s->clutOffset << 16;
        x3 = p->unk14.h[1];
        prim.ft3w->len = 7;
        prim.ft3w->uvc0 = x1;
        prim.ft3w->uvt1 = x2;
        prim.ft3w->uv2 = x3;
        }

        prim.ft3w->rgbc.c.code = s->w0.b[3] ^ 8;
        o2 = ot;
        if (!(s->emitFlags & 1)) o2 += s->otz;
        addp(o2, prim.b);
        prim.ft3w++;
    skip:
        p++;
    } while ((p->h.w0.b.code & 0xFC) == 0x2C);

    D_800EC414_gamePrim = prim.b;
    return p;
}

#undef s
#undef WK
#undef addp

#define s (sp.p)
#define WK w
#define addp(o, p) { \
    u32 _t = getaddr24(o); \
    setaddr24m(o, PTOI(u32, p) << 8); \
    setaddr24m(p, _t); \
}
#define COL(k) ((CVECTOR *)((s->ci.b[k] << 2) + PTOI(u32, s)))

PrimTex *Model_EmitGT4_8001B3EC(u32 *ot, PrimTex *p, ProjVertZ *v) {
    #ifdef APE_NATIVE
    EmitGT4ScratchPtr sp = { (EmitGT4Scratch *)(uintptr_t)psx_scratchpad };
    #else
    EmitGT4ScratchPtr sp = { (EmitGT4Scratch *)0x1F800000 };
    #endif
    PacketPtr prim;
    QuadGT4 *w;
    u32 w0, w1;
    u32 a, b;
    s32 x0, x1, x2, x3;
    s32 mn, mx;
    s32 z0, z1, z2, z3, nr;
    s32 i0, i1;
    s32 depth;
    u32 *o0, *o1;
    u32 o2;
    u32 t;

    prim.b = (u8 *)D_800EC414_gamePrim;

    do {
        w0 = p->h.w1;
        w1 = p->h.w2;
        a = w0 & 0xFFFF;
        b = w0 >> 16;
        s->idx.w[0] = w0;
        w0 = w1 & 0xFFFF;
        a = v[a].sxy;
        b = v[b].sxy;
        gte_ldsxy01r(a, b);
        s->idx.w[1] = w1;
        w1 = w1 >> 16;
        w0 = v[w0].sxy;
        w1 = v[w1].sxy;
        s->sxy[0].w = a;
        s->sxy[1].w = b;
        gte_ldsxy2r(w0);
        s->sxy[2].w = w0;
        s->sxy[3].w = w1;
        gte_nclip_b();
        // do/while(0) around the screen-bounds test: changes scheduling of the tests; needed for the byte match
        // (its two off-screen tests leave it with goto skip, since continue would only end the do/while(0))
        do {
        x0 = s->sxy[0].d.vx;
        x1 = *(s32 *)&s->sxy[0].d.vy >> 16;
        if (x1 < x0) {
            x1 = x0;
            x0 = s->sxy[1].d.vx;
        }

        x2 = s->sxy[2].d.vx;
        x3 = *(s32 *)&s->sxy[2].d.vy >> 16;
        if (x3 < x2) {
            x3 = x2;
            x2 = s->sxy[3].d.vx;
        }

        mx = x3;
        if (mx < x1) mx = x1;
        mn = x2;
        if (x0 < mn) mn = x0;
        if (mx < 0 || mn > MODEL_CULL_X) goto skip;
        gte_stopz_m(&s->opz);
        gte_ldsxy0_m(&s->sxy[3]);
        gte_nclip();
        x0 = s->sxy[0].d.vy;
        x1 = (s32)(*(u32 *)&s->sxy[1].d.vy << 16) >> 16;
        if (x1 < x0) {
            x1 = x0;
            x0 = s->sxy[1].d.vy;
        }

        x2 = s->sxy[2].d.vy;
        x3 = (s32)(*(u32 *)&s->sxy[3].d.vy << 16) >> 16;
        if (x3 < x2) {
            x3 = x2;
            x2 = s->sxy[3].d.vy;
        }

        mx = x3;
        if (mx < x1) mx = x1;
        mn = x2;
        if (x0 < mn) mn = x0;
        if (mx < 0 || mn > 0x100) goto skip;
        } while (0);

        {
        u32 r0, r1;
        r0 = p->h.w0.w;
        r1 = p->unk10.h[1];
        s->w0.w = r0;
        s->tpage = r1;
        }

        gte_stopz_m(&s->opz2);
        i1 = (s16)s->idx.h[1];
        i0 = (s16)s->idx.h[0];
        gte_ldsz0_m(&v[i0].z.sz);
        gte_ldsz1_m(&v[i1].z.sz);
        i1 = (s16)s->idx.h[3];
        i0 = (s16)s->idx.h[2];
        gte_ldsz2_m(&v[i0].z.sz);
        gte_ldsz3_m(&v[i1].z.sz);
        gte_avsz4();
        gte_stotz_m(&s->otz);

        if (s->otz < 0x1B) { p++; continue; }
        nr = s->fogStart << 2;
        gte_ReadSZ4r(z0, z1, z2, z3);
        z0 = (z0 - nr) << 2;
        z1 = (z1 - nr) << 2;
        z2 = (z2 - nr) << 2;
        z3 = (z3 - nr) << 2;

        if (z0 < 0) z0 = 0;
        gte_ldszn_r(16, z0);

        if (z1 < 0) z1 = 0;
        gte_ldszn_r(17, z1);

        if (z2 < 0) z2 = 0;
        gte_ldszn_r(18, z2);

        if (z3 < 0) z3 = 0;
        gte_ldszn_r(19, z3);

        if (!(z0 != 0 || z1 != 0 || z2 != 0 || z3 != 0)
            || !(z0 < 0x1001 || z1 < 0x1001 || z2 < 0x1001 || z3 < 0x1001)
            || (s->emitFlags & 1)) {
            s->clip = EMIT_FOG_NONE;
        } else if (s->emitFlags & EMIT_FLAG_NO_FOG_BLEND) {
            s->clip = EMIT_FOG_SHADE;
        } else if (s->w0.b[3] & 2) {
            s->clip = EMIT_FOG_SHADE;
        } else if (s->w0.b[2] != 0) {
            s->clip = EMIT_FOG_SHADE | EMIT_FOG_OVERLAY;
        } else {
            s->clip = EMIT_FOG_SHADE;
        }

        if (!(s->emitFlags & 1) && s->fogStart < s->otz && !s->clip) { p++; continue; }

        if (s->otz >= 0xFC0) {
            s->otz = 0xFBF;
        }

        s->ci.w = p->unk18.w;

        if (s->opz > 0) {
            if (s->opz2 < 0) {
                if (s->clip) {
                    if (!(s->emitFlags & EMIT_FLAG_NO_FOG_BLEND) && !(s->w0.b[3] & 2)) {
                        s->w0.b[3] |= 2;
                        if (s->w0.b[2]) {
                            s->tpage = (s->tpage & 0xFF9F) | 0x20;
                        } else {
                            s->tpage &= 0xFF9F;
                        }
                    }

                    {
                        u32 c; u32 ta0, ta1, ta2; u32 tb0, tb1, tb2, tb3; u32 tc2; s32 zz;
                        c = s->ci.b[0];
                        gte_stszn_r(16, zz);
                        gte_ldrgb((CVECTOR *)((c << 2) + PTOI(u32, s)));
                        gte_lddp_n(zz);
                        // nested do/while(0): sched1 barrier, keeps this load ahead of the sxy[0] load; needed for the byte match
                        do { do { ta0 = p->unkC.w; } while (0); } while (0);
                        tb0 = s->sxy[0].w;
                        gte_nop();
                        gte_dpcs_b();
                        tb3 = s->uvOffset;
                        c = s->ci.b[1];
                        prim.gt4w->uvc0 = ta0 + tb3 + (s->clutOffset << 16);
                        prim.gt4w->xy0 = tb0;
                        gte_strgb_m(&prim.gt4w->rc0.w);
                        gte_stszn_r(17, zz);
                        gte_ldrgb((CVECTOR *)((c << 2) + PTOI(u32, s)));
                        gte_lddp_n(zz);
                        ta1 = p->unk10.h[0];
                        tb1 = s->uvOffset;
                        gte_nop();
                        gte_dpcs_b();
                        c = s->ci.b[2];
                        prim.gt4w->uvt1 = (ta1 + tb1) | (s->tpage << 16);
                        gte_strgb_m(&prim.gt4w->rgb1);
                        gte_stszn_r(18, zz);
                        gte_ldrgb((CVECTOR *)((c << 2) + PTOI(u32, s)));
                        gte_lddp_n(zz);
                        ta2 = p->unk14.w;
                        tb2 = s->uvOffset;
                        gte_nop();
                        gte_dpcs_b();
                        c = s->ci.b[3];
                        tc2 = ta2 >> 16;
                        ta2 = ta2 & 0xFFFF;
                        prim.gt4w->uv2 = ta2 + tb2;
                        prim.gt4w->uv3 = tc2 + tb2;
                        gte_strgb_m(&prim.gt4w->rgb2);
                        gte_stszn_r(19, zz);
                        gte_ldrgb((CVECTOR *)((c << 2) + PTOI(u32, s)));
                        prim.gt4w->len = 0xC;
                        gte_lddp(zz);
                        prim.gt4w->rc0.b.code = s->w0.b[3];
                        gte_dpcs_b();
                    }

                    addp(ot + s->otz, prim.b);
                    gte_strgb_m(&prim.gt4w->rgb3);
                    gte_stsxy_mm(12, &prim.gt4w->xy3);
                    gte_stsxy_mm(13, &prim.gt4w->xy1);
                    gte_stsxy_mm(14, &prim.gt4w->xy2);
                    prim.gt4w++;

                    if (!(s->clip & EMIT_FOG_OVERLAY)) { p++; continue; }
                    {
                        s32 zz; u32 q1;
                        gte_ldRGB(-1);
                        gte_stszn_r(16, zz);
                        gte_lddp_n(zz);
                        zz = s->sxy[0].w;
                        q1 = s->sxy[1].w;
                        gte_nop();
                        gte_dpcs_b();
                        prim.g4m->xy0 = zz;
                        prim.g4m->xy1 = q1;
                        gte_strgb_m(&prim.g4m->r0);
                        gte_stszn_r(17, zz);
                        gte_lddp_n(zz);
                        zz = s->sxy[2].w;
                        q1 = s->sxy[3].w;
                        gte_nop();
                        gte_dpcs_b();
                        prim.g4m->mode = _get_mode(0, 1, getTPage(0, 2, 0, 0));
                        prim.g4m->len = 9;
                        prim.g4m->code = (GPU_CODE_POLY_G4 | GPU_CODE_SEMI_TRANS);
                        prim.g4m->xy2 = zz;
                        prim.g4m->xy3 = q1;
                        gte_strgb_m(&prim.g4m->rgb1);
                        gte_stszn_r(18, zz);
                        gte_lddp_n(zz);
                        gte_dpcs();
                        gte_strgb_m(&prim.g4m->rgb2);
                        gte_stszn_r(19, zz);
                        gte_lddp_n(zz);
                        gte_dpcs();
                    }

                    addp(ot + s->otz, prim.b);
                    gte_strgb_m(&prim.g4m->rgb3);
                    prim.g4m++;
                    { p++; continue; }
                }

                if (s->opz - s->opz2 < 0x1388 || (s->w0.b[3] & 2) || (s->emitFlags & EMIT_FLAG_NO_SUBDIV)) {
                    {
u32 k0,k1; u32 ca, cb;
k0 = s->ci.b[0]; k1 = s->ci.b[1];
ca = *(u32 *)((k0<<2)+PTOI(u32, s));
cb = *(u32 *)((k1<<2)+PTOI(u32, s));
prim.gt4w->rc0.w = ca;
prim.gt4w->rgb1 = cb;
k0 = s->ci.b[2]; k1 = s->ci.b[3];
ca = *(u32 *)((k0<<2)+PTOI(u32, s));
cb = *(u32 *)((k1<<2)+PTOI(u32, s));
prim.gt4w->rgb2 = ca;
prim.gt4w->rgb3 = cb;
                    }

                    {
                        u32 uo, c0, c1, xy;
                        uo = s->uvOffset;
                        c0 = p->unkC.w + uo + (s->clutOffset << 16);
                        xy = s->sxy[0].w;
                        c1 = (p->unk10.h[0] + uo) | (s->tpage << 16);
                        prim.gt4w->uvc0 = c0;
                        prim.gt4w->uvt1 = c1;
                        prim.gt4w->xy0 = xy;
                    }

                    {
                        u32 uo, uv;
                        uo = s->uvOffset;
                        uv = p->unk14.w;
                        gte_stsxy_mm(12, &prim.gt4w->xy3);
                        gte_stsxy_mm(13, &prim.gt4w->xy1);
                        gte_stsxy_mm(14, &prim.gt4w->xy2);
                        // do/while(0): sched1 barrier around the uv3 / code stores; needed for the byte match
                        do {
                        prim.gt4w->uv3 = (uv >> 16) + uo;
                        prim.gt4w->len = 0xC;
                        } while (0);

                        prim.gt4w->uv2 = uv + uo;
                    }

                    prim.gt4w->rc0.b.code = s->w0.b[3];
                    o0 = ot;
                    if (!(s->emitFlags & 1)) o0 = ot + s->otz;
                    addp(o0, prim.b);
                    prim.gt4w++;
                    { p++; continue; }
                }

                    w = (QuadGT4 *)(sp.i | 0x280);
                    {
                    s32 za, zd, zb;
                    u32 ca, cb;
                    u32 k0, k1;
                    u32 *pa, *pb;
                    u16 *zp;
                    u32 ka, kb;
                    u32 x2, x3;
                    s32 off;
                    s32 z2;
                    k0 = s->ci.b[0];
                    k1 = s->ci.b[1];
                    x2 = s->idx.h[2];
                    // empty do/while: scheduling barrier between the loads and the address math
                    do {} while (0);
                    // corner 2/3 z: vertex index (s16) * 8 as a byte offset into v, +4 = z
                    ka = k0 << 2;
                    kb = k1 << 2;
                    off = (s32)(x2 << 16) >> 13;
                    zp = (u16 *)(off + PTOI(u32, v)+ 4);
                    pa = (u32 *)(ka + PTOI(u32, s));
                    pb = (u32 *)(kb + PTOI(u32, s));
                    // do/while(0) wrappers: scheduling barriers
                    do { k0 = s->ci.b[2]; } while (0);
                    z2 = *zp;
                    x3 = s->idx.h[3];
                    do { k1 = s->ci.b[3]; } while (0);
                    zp = (u16 *)(((s32)(x3 << 16) >> 13) + PTOI(u32, v)+ 4);
                    WK->v[2].zz.f.z = z2;
                    zb = *zp;
                    WK->v[3].zz.f.z = zb;
                    ca = *pa;
                    cb = *pb;
                    WK->col[0] = ca;
                    ca = *(u32 *)((k0 << 2) + PTOI(u32, s));
                    WK->col[1] = cb;
                    i0 = (s16)s->idx.h[0];
                    cb = *(u32 *)((k1 << 2) + PTOI(u32, s));
                    za = v[i0].z.h.z;
                    i1 = (s16)s->idx.h[1];
                    WK->v[0].zz.f.z = za;
                    {
                        u32 q2, q3, q0, q1;
                        q2 = s->sxy[2].w;
                        q3 = s->sxy[3].w;
                        q0 = s->sxy[0].w;
                        q1 = s->sxy[1].w;
                        zd = v[i1].z.h.z;
                        WK->col[2] = ca;
                        WK->col[3] = cb;
                        WK->v[2].sxy.w = q2;
                        WK->v[3].sxy.w = q3;
                        WK->v[0].sxy.w = q0;
                        WK->v[1].sxy.w = q1;
                        WK->v[1].zz.f.z = zd;
                    }
                    }

                    WK->uvc0 = p->unkC.w;
                    WK->uvt1 = p->unk10.w;
                    depth = 1;
                    {
                    s32 oz;
                    t = p->unk14.w;
                    oz = s->opz;
                    WK->code = s->w0.b[3];
                    WK->uv23 = t;

                    if (oz >= 0x4E21) depth = 2;
                    }

                    #ifdef APE_NATIVE
                    prim.b = (u8 *)Model_SubdivGT4_8001DB94(ot, prim.b, (SubdivQuadGT4 *)((uintptr_t)psx_scratchpad + 0x280), depth);
                    #else
                    prim.b = (u8 *)Model_SubdivGT4_8001DB94(ot, prim.b, (SubdivQuadGT4 *)0x1F800280, depth);
                    #endif
                    { p++; continue; }
            }

            if (s->clip) {
                if (!(s->emitFlags & EMIT_FLAG_NO_FOG_BLEND) && !(s->w0.b[3] & 2)) {
                    s->w0.b[3] |= 2;
                    if (s->w0.b[2]) {
                        s->tpage = (s->tpage & 0xFF9F) | 0x20;
                    } else {
                        s->tpage &= 0xFF9F;
                    }
                }

                {
                    s32 zz; u32 ta, c; u32 a1_, b1_, c1_; u32 a3_;
                    c = s->ci.b[0];
                    gte_stszn_r(16, zz);
                    gte_ldrgb((CVECTOR *)((c << 2) + PTOI(u32, s)));
                    gte_lddp_n(zz);
                    a1_ = s->sxy[0].w;
                    b1_ = s->sxy[1].w;
                    gte_nop();
                    gte_dpcs_b();
                    c = s->ci.b[1];
                    c1_ = s->sxy[2].w;
                    prim.gt3w->xy0 = a1_;
                    prim.gt3w->xy1 = b1_;
                    prim.gt3w->xy2 = c1_;
                    gte_strgb_m(&prim.gt3w->rgbc.w);
                    gte_stszn_r(17, zz);
                    gte_ldrgb((CVECTOR *)((c << 2) + PTOI(u32, s)));
                    prim.gt3w->len = 9;
                    gte_lddp(zz);
                    ta = p->unkC.w + (s->clutOffset << 16);
                    gte_dpcs_b();
                    ta += s->uvOffset;
                    c = s->ci.b[2];
                    prim.gt3w->uvc0 = ta;
                    gte_strgb_m(&prim.gt3w->rgb1);
                    gte_stszn_r(18, zz);
                    gte_ldrgb((CVECTOR *)((c << 2) + PTOI(u32, s)));
                    gte_lddp_n(zz);
                    a3_ = p->unk10.h[0];
                    c = s->uvOffset;
                    gte_nop();
                    gte_dpcs_b();
                    a3_ = a3_ | (s->tpage << 16);
                    o2 = p->unk14.h[0];
                    a3_ += c;
                    o2 += c;
                    prim.gt3w->uvt1 = a3_;
                    prim.gt3w->uv2 = o2;
                    gte_strgb_m(&prim.gt3w->rgb2);
                }

                prim.gt3w->rgbc.c.code = s->w0.b[3] ^ 8;
                addp(ot + s->otz, prim.b);
                prim.gt3w++;

                if (!(s->clip & EMIT_FOG_OVERLAY)) { p++; continue; }
                {
                    s32 zz; u32 q1, q2;
                    gte_ldRGB(-1);
                    gte_stszn_r(16, zz);
                    gte_lddp_n(zz);
                    zz = s->sxy[0].w;
                    q1 = s->sxy[1].w;
                    gte_nop();
                    gte_dpcs_b();
                    q2 = s->sxy[2].w;
                    prim.g3m->xy0 = zz;
                    prim.g3m->xy1 = q1;
                    prim.g3m->xy2 = q2;
                    gte_strgb_m(&prim.g3m->r0);
                    gte_stszn_r(17, zz);
                    gte_lddp_n(zz);
                    gte_dpcs();
                    prim.g3m->len = 7;
                    prim.g3m->mode = _get_mode(0, 1, getTPage(0, 2, 0, 0));
                    prim.g3m->code = (GPU_CODE_POLY_G3 | GPU_CODE_SEMI_TRANS);
                    gte_strgb_m(&prim.g3m->rgb1);
                    gte_stszn_r(18, zz);
                    gte_lddp_n(zz);
                    gte_dpcs();
                }

                addp(ot + s->otz, prim.b);
                gte_strgb_m(&prim.g3m->rgb2);
                prim.g3m++;
                { p++; continue; }
            }

            {
                u32 k0, k1, k2; u32 ca, cb;
                k0 = s->ci.b[0];
                k1 = s->ci.b[1];
                ca = *(u32 *)((k0 << 2) + PTOI(u32, s));
                k2 = s->ci.b[2];
                prim.gt3w->rgbc.w = ca;
                ca = *(u32 *)((k2 << 2) + PTOI(u32, s));
                cb = *(u32 *)((k1 << 2) + PTOI(u32, s));
                prim.gt3w->rgb1 = cb;
                prim.gt3w->rgb2 = ca;
            }

            {
                u32 xy = s->sxy[0].w;
                gte_stsxy_mm(13, &prim.gt3w->xy1);
                gte_stsxy_mm(14, &prim.gt3w->xy2);
                prim.gt3w->xy0 = xy;
            }

            {
                u32 x1_, x2_, x3_;
                x1_ = p->unkC.w;
                x2_ = p->unk10.h[0] | (s->tpage << 16);
                x1_ += s->clutOffset << 16;
                x3_ = p->unk14.h[0];
                prim.gt3w->len = 9;
                prim.gt3w->uvc0 = x1_;
                prim.gt3w->uvt1 = x2_;
                prim.gt3w->uv2 = x3_;
            }

            prim.gt3w->rgbc.c.code = s->w0.b[3] ^ 8;
            o1 = ot;
            if (!(s->emitFlags & 1)) o1 = ot + s->otz;
            addp(o1, prim.b);
            prim.gt3w++;
            { p++; continue; }
        }

        if (s->opz2 >= 0) { p++; continue; }

        if (s->clip) {
            if (!(s->emitFlags & EMIT_FLAG_NO_FOG_BLEND) && !(s->w0.b[3] & 2)) {
                s->w0.b[3] |= 2;
                if (s->w0.b[2]) {
                    s->tpage = (s->tpage & 0xFF9F) | 0x20;
                } else {
                    s->tpage &= 0xFF9F;
                }
            }

            {
                s32 zz; u32 ta, tb, tc, c;
                c = s->ci.b[1];
                gte_stszn_r(17, zz);
                gte_ldrgb((CVECTOR *)((c << 2) + PTOI(u32, s)));
                gte_lddp_n(zz);
                ta = s->sxy[1].w;
                tb = s->sxy[2].w;
                gte_nop();
                gte_dpcs_b();
                c = s->ci.b[2];
                tc = s->sxy[3].w;
                prim.gt3w->xy0 = ta;
                prim.gt3w->xy1 = tb;
                prim.gt3w->xy2 = tc;
                gte_strgb_m(&prim.gt3w->rgbc.w);
                gte_stszn_r(18, zz);
                gte_ldrgb((CVECTOR *)((c << 2) + PTOI(u32, s)));
                gte_lddp_n(zz);
                {
                    u32 y1, y2, y3;
                    y1 = p->unk10.h[0] | (p->unkC.h[1] << 16);
                    gte_dpcs_b();
                    y1 += s->clutOffset << 16;
                    y2 = p->unk14.h[0] | (s->tpage << 16);
                    y3 = p->unk14.h[1];
                    prim.gt3w->uvc0 = y1;
                    prim.gt3w->uvt1 = y2;
                    prim.gt3w->uv2 = y3;
                }

                c = s->ci.b[3];
                gte_strgb_m(&prim.gt3w->rgb1);
                gte_stszn_r(19, zz);
                gte_ldrgb((CVECTOR *)((c << 2) + PTOI(u32, s)));
                prim.gt3w->len = 9;
                gte_lddp(zz);
                prim.gt3w->rgbc.c.code = s->w0.b[3] ^ 8;
                gte_dpcs_b();
            }

            addp(ot + s->otz, prim.b);
            gte_strgb_m(&prim.gt3w->rgb2);
            prim.gt3w++;

            if (!(s->clip & EMIT_FOG_OVERLAY)) { p++; continue; }
            {
                s32 zz; u32 q1;
                gte_ldRGB(-1);
                gte_stszn_r(17, zz);
                gte_lddp_n(zz);
                zz = s->sxy[1].w;
                q1 = s->sxy[2].w;
                gte_nop();
                gte_dpcs_b();
                prim.g3m->xy0 = zz;
                prim.g3m->xy1 = q1;
                gte_strgb_m(&prim.g3m->r0);
                gte_stszn_r(18, zz);
                gte_lddp_n(zz);
                zz = s->sxy[3].w;
                gte_dpcs();
prim.g3m->len = 7;
prim.g3m->mode = _get_mode(0, 1, getTPage(0, 2, 0, 0));
prim.g3m->code = (GPU_CODE_POLY_G3 | GPU_CODE_SEMI_TRANS);
prim.g3m->xy2 = zz;
                gte_strgb_m(&prim.g3m->rgb1);
                gte_stszn_r(19, zz);
                gte_lddp_n(zz);
                gte_dpcs();
            }

            addp(ot + s->otz, prim.b);
            gte_strgb_m(&prim.g3m->rgb2);
            prim.g3m++;
            { p++; continue; }
        }

        {
            u32 k0, k1, k2; u32 ca, cb;
            k0 = s->ci.b[1];
            k1 = s->ci.b[2];
            ca = *(u32 *)((k0 << 2) + PTOI(u32, s));
            k2 = s->ci.b[3];
            prim.gt3w->rgbc.w = ca;
            ca = *(u32 *)((k2 << 2) + PTOI(u32, s));
            cb = *(u32 *)((k1 << 2) + PTOI(u32, s));
            prim.gt3w->rgb1 = cb;
            prim.gt3w->rgb2 = ca;
        }

        gte_stsxy_mm(13, &prim.gt3w->xy0);
        gte_stsxy_mm(14, &prim.gt3w->xy1);
        gte_stsxy_mm(12, &prim.gt3w->xy2);
        { u32 x1, x2, x3;
        x1 = p->unk10.h[0] | (p->unkC.h[1] << 16);
        x2 = p->unk14.h[0] | (s->tpage << 16);
        x1 += s->clutOffset << 16;
        x3 = p->unk14.h[1];
        prim.gt3w->len = 9;
        prim.gt3w->uvc0 = x1;
        prim.gt3w->uvt1 = x2;
        prim.gt3w->uv2 = x3;
        }

        prim.gt3w->rgbc.c.code = s->w0.b[3] ^ 8;
        o2 = PTOI(u32, ot);
        if (!(s->emitFlags & 1)) o2 += s->otz << 2;
        addp((u32 *)o2, prim.b);
        prim.gt3w++;
    skip:
        p++;
    } while ((p->h.w0.b.code & 0xFC) == 0x3C);

    D_800EC414_gamePrim = prim.b;
    return p;
}

// ---- Screen-space drawers ------------------------------------------------

#undef s
#undef WK
#undef addp
#undef COL

// Emits each visible face (faces with every vertex past x 0x180 or y 0x100, back-facing ones and ones whose first vertex
// has sz < 0x1B are skipped) as FT3/FT4 textured from the framebuffer being drawn into (tpage 0x101/0x111 = VRAM y
// 0/0x100 for bufIdx 0/1, db[bufIdx]'s draw area per Gfx_InitBuffers; u = screen x / 2 + 0x20, v = screen y). Stops at
// the first prim code outside 0x20-0x3C. No callers.
void Model_DrawScreenTex_8001C308(u32 *ot, ProjVertS16 *v, BoundModel *m) {
    ScreenTexScratch *s;
    ModelPrims p;
    PacketPtr prim;
    s32 z;
    s32 zq;
    s32 t;
    s32 tp;

    #ifdef APE_NATIVE
    s = (ScreenTexScratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (ScreenTexScratch *)0x1F800000;
    #endif
    prim.b = (u8 *)D_800EC410_game.prim;
    tp = 0x101;
    p.h = m->prims;

    if (D_800EC410_game.bufIdx != 0) {
        tp = 0x111;
    }

    for (;;) {
        switch (p.h->w0.b.code & 0xFC) {
        case 0x20:
        case 0x24:
        case 0x30:
        case 0x34:
            s->idx[0] = p.idx->unk4[0];
            s->sxy[0] = v[s->idx[0]].sxy;
            s->idx[1] = p.idx->unk4[1];
            s->sxy[1] = v[s->idx[1]].sxy;
            s->idx[2] = p.idx->unk4[2];
            s->sxy[2] = v[s->idx[2]].sxy;
            gte_ldsxy3c(s->sxy);
            gte_nclip();

            if (((s->sxy[0] & 0xFFFF) > 0x180) & ((s->sxy[1] & 0xFFFF) > 0x180) & ((s->sxy[2] & 0xFFFF) > 0x180) ||
                ((s->sxy[0] >> 16) > 0x100) & ((s->sxy[1] >> 16) > 0x100) & ((s->sxy[2] >> 16) > 0x100)) {
                p.w += p.h->w0.b.len;
                continue;
            }

            gte_stopz(&s->opz);

            if (s->opz < 0 || v[s->idx[0]].sz < 0x1B) {
                p.w += p.h->w0.b.len;
                continue;
            }

            z = ((v[s->idx[0]].sz >> 2) + (v[s->idx[1]].sz >> 2) + (v[s->idx[2]].sz >> 2)) / 3;
            s->otz = z;

            if (z >= 0) {
                if (z < 0xFC0) {
                    t = z;
                } else {
                    t = 0xFBF;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            addp((u32 *)((u8 *)ot + (t << 2)), prim.b);
            gte_stsxy3_ft3(prim.ft3);
            setlen(prim.ft3, 7);
            prim.ft3->code = (GPU_CODE_POLY_FT3 | GPU_CODE_SHADE_TEX);
            prim.ft3->tpage = tp;
            prim.ft3->u0 = prim.ft3->x0 / 2 + 0x20;
            prim.ft3->v0 = prim.ft3->y0;
            prim.ft3->u1 = prim.ft3->x1 / 2 + 0x20;
            prim.ft3->v1 = prim.ft3->y1;
            prim.ft3->u2 = prim.ft3->x2 / 2 + 0x20;
            prim.ft3->v2 = prim.ft3->y2;
            prim.ft3++;
            p.w += p.h->w0.b.len;
            continue;
        case 0x28:
        case 0x2C:
        case 0x38:
        case 0x3C:
            s->idx[0] = p.idx->unk4[0];
            s->sxy[0] = v[s->idx[0]].sxy;
            s->idx[1] = p.idx->unk4[1];
            s->sxy[1] = v[s->idx[1]].sxy;
            s->idx[2] = p.idx->unk4[2];
            s->sxy[2] = v[s->idx[2]].sxy;
            s->idx[3] = p.idx->unk4[3];
            s->sxy[3] = v[s->idx[3]].sxy;
            gte_ldsxy3c(s->sxy);
            gte_nclip();

            if (((s->sxy[0] & 0xFFFF) > 0x180) & ((s->sxy[1] & 0xFFFF) > 0x180) & ((s->sxy[2] & 0xFFFF) > 0x180) & ((s->sxy[3] & 0xFFFF) > 0x180) ||
                ((s->sxy[0] >> 16) > 0x100) & ((s->sxy[1] >> 16) > 0x100) & ((s->sxy[2] >> 16) > 0x100) & ((s->sxy[3] >> 16) > 0x100)) {
                p.w += p.h->w0.b.len;
                continue;
            }

            gte_stopz(&s->opz);

            if (s->opz < 0 || v[s->idx[0]].sz < 0x1B) {
                p.w += p.h->w0.b.len;
                continue;
            }

            zq = (v[s->idx[0]].sz >> 4) + (v[s->idx[1]].sz >> 4) + (v[s->idx[2]].sz >> 4) + (v[s->idx[3]].sz >> 4);
            s->otz = zq;

            if (zq >= 0) {
                if (zq < 0xFC0) {
                    t = zq;
                } else {
                    t = 0xFBF;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            addp((u32 *)((u8 *)ot + (t << 2)), prim.b);
            gte_stsxy3_ft4(prim.ft4);
            prim.ft4h->xy3 = s->sxy[3];
            setlen(prim.ft4, 9);
            prim.ft4->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
            prim.ft4->tpage = tp;
            prim.ft4->u0 = prim.ft4->x0 / 2 + 0x20;
            prim.ft4->v0 = prim.ft4->y0;
            prim.ft4->u1 = prim.ft4->x1 / 2 + 0x20;
            prim.ft4->v1 = prim.ft4->y1;
            prim.ft4->u2 = prim.ft4->x2 / 2 + 0x20;
            prim.ft4->v2 = prim.ft4->y2;
            prim.ft4->u3 = prim.ft4->x3 / 2 + 0x20;
            prim.ft4->v3 = prim.ft4->y3;
            prim.ft4++;
            p.w += p.h->w0.b.len;
            continue;
        }

        break;
    }

    D_800EC414_gamePrim = prim.b;
}

void Model_DrawWireframe_8001C938(u32 *ot, ProjVertS16 *v, BoundModel *m) {
    ScreenTexScratch *s;
    ModelPrims p;
    PacketPtr prim;
    s32 z;
    s32 zq;
    s32 t;

    #ifdef APE_NATIVE
    s = (ScreenTexScratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (ScreenTexScratch *)0x1F800000;
    #endif
    prim.b = (u8 *)D_800EC414_gamePrim;
    p.h = m->prims;

    for (;;) {
        switch (p.h->w0.b.code & 0xFC) {
        case 0x20:
        case 0x24:
        case 0x30:
        case 0x34:
            s->idx[0] = p.idx->unk4[0];
            s->sxy[0] = v[s->idx[0]].sxy;
            s->idx[1] = p.idx->unk4[1];
            s->sxy[1] = v[s->idx[1]].sxy;
            s->idx[2] = p.idx->unk4[2];
            s->sxy[2] = v[s->idx[2]].sxy;
            gte_ldsxy3c(s->sxy);
            gte_nclip();

            if (((s->sxy[0] & 0xFFFF) > 0x180) & ((s->sxy[1] & 0xFFFF) > 0x180) & ((s->sxy[2] & 0xFFFF) > 0x180) ||
                ((s->sxy[0] >> 16) > 0x100) & ((s->sxy[1] >> 16) > 0x100) & ((s->sxy[2] >> 16) > 0x100)) {
                p.w += p.h->w0.b.len;
                continue;
            }

            gte_stopz(&s->opz);

            if (s->opz < 0 || v[s->idx[0]].sz < 0x1B) {
                p.w += p.h->w0.b.len;
                continue;
            }

            z = ((v[s->idx[0]].sz >> 2) + (v[s->idx[1]].sz >> 2) + (v[s->idx[2]].sz >> 2)) / 3;
            s->otz = z;

            if (z >= 0) {
                if (z < 0xFC0) {
                    t = z;
                } else {
                    t = 0xFBF;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            addp((u32 *)((u8 *)ot + (t << 2)), prim.b);
            gte_stsxy3_lf4(prim.lf4);
            prim.lf4->len = 6;
            prim.lf4->code = GPU_CODE_LINE_F4;
            prim.lf4->term = 0x55555555;
            prim.lf4->r0 = 0;
            prim.lf4->g0 = 0xFF;
            prim.lf4->b0 = 0;
            prim.lf4++;
            p.w += p.h->w0.b.len;
            continue;
        case 0x28:
        case 0x2C:
        case 0x38:
        case 0x3C:
            s->idx[0] = p.idx->unk4[0];
            s->sxy[0] = v[s->idx[0]].sxy;
            s->idx[1] = p.idx->unk4[1];
            s->sxy[1] = v[s->idx[1]].sxy;
            s->idx[2] = p.idx->unk4[2];
            s->sxy[2] = v[s->idx[2]].sxy;
            s->idx[3] = p.idx->unk4[3];
            s->sxy[3] = v[s->idx[3]].sxy;
            gte_ldsxy3c(s->sxy);
            gte_nclip();

            if (((s->sxy[0] & 0xFFFF) > 0x180) & ((s->sxy[1] & 0xFFFF) > 0x180) & ((s->sxy[2] & 0xFFFF) > 0x180) & ((s->sxy[3] & 0xFFFF) > 0x180) ||
                ((s->sxy[0] >> 16) > 0x100) & ((s->sxy[1] >> 16) > 0x100) & ((s->sxy[2] >> 16) > 0x100) & ((s->sxy[3] >> 16) > 0x100)) {
                p.w += p.h->w0.b.len;
                continue;
            }

            gte_stopz(&s->opz);

            if (s->opz < 0 || v[s->idx[0]].sz < 0x1B) {
                p.w += p.h->w0.b.len;
                continue;
            }

            zq = (v[s->idx[0]].sz >> 4) + (v[s->idx[1]].sz >> 4) + (v[s->idx[2]].sz >> 4) + (v[s->idx[3]].sz >> 4);
            s->otz = zq;

            if (zq >= 0) {
                if (zq < 0xFC0) {
                    t = zq;
                } else {
                    t = 0xFBF;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            addp((u32 *)((u8 *)ot + (t << 2)), prim.b);
            prim.lf5->r0 = 0;
            prim.lf5->g0 = 0xFF;
            prim.lf5->b0 = 0;
            gte_stsxy3_lf5(prim.lf5);
            prim.lf5->xy2 = s->sxy[3];
            prim.lf5->len = 7;
            prim.lf5->code = GPU_CODE_LINE_F4;
            prim.lf5->term = 0x55555555;
            prim.lf5++;
            p.w += p.h->w0.b.len;
            continue;
        }

        break;
    }

    D_800EC414_gamePrim = prim.b;
}

void Model_DrawEnvMap_8001CE74(u32 *ot, ProjVertXY *v, BoundModel *m) {
    ModelPrims p;
    EnvMapScratch *s;
    PacketPtr prim;
    u32 *o;
    s32 z;
    s32 zq;
    s32 t;
    s32 tq;
    s32 tp;
    s32 cl;

    p.h = m->prims;
    prim.b = (u8 *)D_800EC414_gamePrim;
    #ifdef APE_NATIVE
    s = (EnvMapScratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (EnvMapScratch *)0x1F800000;
    #endif
    tp = 0x3D;
    cl = 0x7037;

    for (;;) {
        switch (p.h->w0.b.code & 0xFC) {
        case 0x20:
        case 0x24:
        case 0x30:
        case 0x34:
            s->idx[0] = p.idx->unk4[0];
            *(u32 *)&s->sxy[0] = *(u32 *)&v[s->idx[0]].sxy;
            s->idx[1] = p.idx->unk4[1];
            *(u32 *)&s->sxy[1] = *(u32 *)&v[s->idx[1]].sxy;
            s->idx[2] = p.idx->unk4[2];
            s->sxy[2].w = *(u32 *)&v[s->idx[2]].sxy;
            gte_ldsxy3c(s->sxy);
            gte_nclip();

            if ((s->sxy[0].p.x > 0x180) & (s->sxy[1].p.x > 0x180) & (s->sxy[2].p.x > 0x180) ||
                (s->sxy[0].p.y > 0x100) & (s->sxy[1].p.y > 0x100) & (s->sxy[2].p.y > 0x100)) {
                p.w += p.h->w0.b.len;
                continue;
            }

            gte_stopz(&s->opz);

            if (s->opz < 0 || v[s->idx[0]].sz < 0x1B) {
                p.w += p.h->w0.b.len;
                continue;
            }

            z = ((v[s->idx[0]].sz >> 2) + (v[s->idx[1]].sz >> 2) + (v[s->idx[2]].sz >> 2)) / 3;
            s->otz = z;

            if (z >= 0) {
                if (z < 0xFC0) {
                    t = z;
                } else {
                    t = 0xFBF;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            addp((s->flags & 1) ? ot : ot + t, prim.b);
            gte_stsxy3_ft3(prim.ft3h);
            prim.ft3h->len = 7;
            prim.ft3h->code = (GPU_CODE_POLY_FT3 | GPU_CODE_SHADE_TEX);
            prim.ft3h->tpage = tp;
            prim.ft3h->clut = cl;
            prim.ft3h->uv0 = D_800EA126_vertWorkUV[s->idx[0]].uv;
            prim.ft3h->uv1 = D_800EA126_vertWorkUV[s->idx[1]].uv;
            prim.ft3h->uv2 = D_800EA126_vertWorkUV[s->idx[2]].uv;
            prim.ft3h++;
            p.w += p.h->w0.b.len;
            continue;
        case 0x28:
        case 0x2C:
        case 0x38:
        case 0x3C:
            s->idx[0] = p.idx->unk4[0];
            *(u32 *)&s->sxy[0] = *(u32 *)&v[s->idx[0]].sxy;
            s->idx[1] = p.idx->unk4[1];
            *(u32 *)&s->sxy[1] = *(u32 *)&v[s->idx[1]].sxy;
            s->idx[2] = p.idx->unk4[2];
            *(u32 *)&s->sxy[2] = *(u32 *)&v[s->idx[2]].sxy;
            s->idx[3] = p.idx->unk4[3];
            s->sxy[3].w = *(u32 *)&v[s->idx[3]].sxy;
            gte_ldsxy3c(s->sxy);
            gte_nclip();

            if ((s->sxy[0].p.x > 0x180) & (s->sxy[1].p.x > 0x180) & (s->sxy[2].p.x > 0x180) & (s->sxy[3].p.x > 0x180) ||
                (s->sxy[0].p.y > 0x100) & (s->sxy[1].p.y > 0x100) & (s->sxy[2].p.y > 0x100) & (s->sxy[3].p.y > 0x100)) {
                p.w += p.h->w0.b.len;
                continue;
            }

            gte_stopz(&s->opz);
            gte_ldsxy0(s->sxy[3].w);
            gte_nclip();

            if (v[s->idx[0]].sz < 0x1B) {
                p.w += p.h->w0.b.len;
                continue;
            }

            gte_stopz(&s->opz2);

            if (s->opz < 0 && s->opz2 > 0) {
                p.w += p.h->w0.b.len;
                continue;
            }

            zq = (v[s->idx[0]].sz >> 4) + (v[s->idx[1]].sz >> 4) + (v[s->idx[2]].sz >> 4) + (v[s->idx[3]].sz >> 4);
            s->otz = zq;

            if (zq >= 0) {
                if (zq < 0xFC0) {
                    tq = zq;
                } else {
                    tq = 0xFBF;
                }
            } else {
                tq = 0;
            }

            s->otz = tq;
            o = ot;

            if (!(s->flags & 1)) {
                o += tq;
            }

            addp(o, prim.b);
            prim.ft4w->xy0 = *(u32 *)&s->sxy[0];
            gte_stsxy3(&prim.ft4w->xy3, &prim.ft4w->xy1, &prim.ft4w->xy2);
            prim.ft4w->len = 9;
            prim.ft4w->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
            prim.ft4w->tpage = tp;
            prim.ft4w->clut = cl;
            prim.ft4w->uv0 = D_800EA126_vertWorkUV[s->idx[0]].uv;
            prim.ft4w->uv1 = D_800EA126_vertWorkUV[s->idx[1]].uv;
            prim.ft4w->uv2 = D_800EA126_vertWorkUV[s->idx[2]].uv;
            prim.ft4w->uv3 = D_800EA126_vertWorkUV[s->idx[3]].uv;
            prim.ft4w++;
            p.w += p.h->w0.b.len;
            continue;
        }

        break;
    }

    D_800EC414_gamePrim = prim.b;
}

void Model_RainbowColours_8001D4C8(RainbowVert *vtx, s32 count) {
    s32 i;
    u32 *dst;
    s32 base;
    s32 v;

    dst = D_800EA120_vertWork.col;
    base = D_800EC410_game.frame;

    for (i = 0; i < count; i++) {
        v = base + vtx->sy;
        vtx++;
        v = v % 20;
        *dst = D_800AE940_rainbowColours[v];
        dst++;
    }
}

#define s (sp.p)

void Model_DrawRainbow_8001D550(u32 *ot, ProjVertS16 *v, RainbowModel *obj) {
    #ifdef APE_NATIVE
    RainbowScratchPtr sp = { (RainbowScratch *)(uintptr_t)psx_scratchpad };
    #else
    RainbowScratchPtr sp = { (RainbowScratch *)0x1F800000 };
    #endif
    PacketPtr prim;
    ModelPrims p;
    u32 w0, w1;
    u32 a, b, c;
    s32 x0, x1, x2, x3;
    s32 mn, mx;
    s16 y2; s16 x2t;
    s32 z, za, t;
    u32 o;
    u32 u1;

    prim.b = (u8 *)D_800EC414_gamePrim;
    p.h = obj->p;

    for (;;) {
        switch ((p.h->w0.b.code & 0xFC) - 0x20) {
        case 0:
        case 4:
        case 16:
        case 20:
            c = p.h->w1;
            w0 = p.h->w2;
            a = c & 0xFFFF;
            w1 = c >> 16;
            s->idx.w[0] = c;
            a = v[a].sxy;
            w1 = v[w1].sxy;
            c = w0 & 0xFFFF;
            s->idx.w[1] = w0;
            c = v[c].sxy;
            gte_ldsxy012(a, w1, c);
            s->sxy[0].w = a;
            s->sxy[1].w = w1;
            s->sxy[2].w = c;
            gte_nclip_b();
            z = s->sxy[0].d.vx;
            mx = s->sxy[1].d.vx;
            x2t = s->sxy[2].d.vx;
            x3 = x2t;

            if (mx < z) {
                x0 = x3;
                if (x0 < z) x0 = z;

                if (mx < x3) x3 = mx;
            } else {
                x0 = x3;
                if (x0 < mx) x0 = mx;

                if (z < x3) x3 = z;
            }

            if (x0 < 0 || x3 > 0x180) { p.w += p.h->w0.b.len; continue; }
            z = s->sxy[0].d.vy;
            mx = s->sxy[1].d.vy;
            y2 = s->sxy[2].d.vy;
            x3 = y2;

            if (mx < z) {
                x0 = x3;
                if (x0 < z) x0 = z;

                if (mx < x3) x3 = mx;
            } else {
                x0 = x3;
                if (x0 < mx) x0 = mx;

                if (z < x3) x3 = z;
            }

            if (x0 < 0 || x3 > 0x100) { p.w += p.h->w0.b.len; continue; }
            gte_stopz(&s->opz);

            if (s->opz < 0 || v[(s16)s->idx.h[0]].sz < 0x1B) { p.w += p.h->w0.b.len; continue; }
            {
                ProjVertS16 *q0, *q1, *q2;
                q0 = (ProjVertS16 *)(s->idx.h[0] << 3);
                q1 = (ProjVertS16 *)(s->idx.h[1] << 3);
                q2 = (ProjVertS16 *)(s->idx.h[2] << 3);
                q0 = (ProjVertS16 *)(PTOI(u32, q0)+ PTOI(u32, v));
                q1 = (ProjVertS16 *)(PTOI(u32, q1)+ PTOI(u32, v));
                q2 = (ProjVertS16 *)(PTOI(u32, q2)+ PTOI(u32, v));
                avsz3_cpu(q0, q1, q2, s->otz);
            }

            za = s->otz;
            if (za >= 0) {
                if (za < 0xFC0) {
                    t = za;
                } else {
                    t = 0xFBF;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            o = PTOI(u32, ot)+ (t << 2);
            z = getaddr24(o);
            setaddr24m(o, PTOI(u32, prim.b)<< 8);
            setaddr24m(prim.b, z);
            gte_stsxy_mm(12, &prim.g3w->xy0);
            gte_stsxy_mm(13, &prim.g3w->xy1);
            gte_stsxy_mm(14, &prim.g3w->xy2);
            prim.g3w->rgbc.w = D_800EA120_vertWork.col[(s16)s->idx.h[0]];
            prim.g3w->rgb1 = D_800EA120_vertWork.col[(s16)s->idx.h[1]];
            t = D_800EA120_vertWork.col[(s16)s->idx.h[2]];
            prim.g3w->len = 6;
            prim.g3w->rgbc.c.code = GPU_CODE_POLY_G3;
            prim.g3w->rgb2 = t;
            prim.g3w++;
            p.w += p.h->w0.b.len;
            continue;
        case 8:
        case 12:
        case 24:
        case 28:
            w0 = p.h->w1;
            w1 = p.h->w2;
            a = w0 & 0xFFFF;
            b = w0 >> 16;
            s->idx.w[0] = w0;
            w0 = w1 & 0xFFFF;
            a = v[a].sxy;
            b = v[b].sxy;
            gte_ldsxy01r(a, b);
            s->idx.w[1] = w1;
            w1 = w1 >> 16;
            w0 = v[w0].sxy;
            w1 = v[w1].sxy;
            s->sxy[0].w = a;
            s->sxy[1].w = b;
            gte_ldsxy2r(w0);
            s->sxy[2].w = w0;
            s->sxy[3].w = w1;
            gte_nclip_b();
            x0 = s->sxy[0].d.vx;
            //  high half of the (never stored) unaligned word at sxy[0].vy: lh with no HI temp,
            //            so the then-branch reload of sxy[1].vx survives cse
        x1 = *(s32 *)&s->sxy[0].d.vy >> 16;
            if (x1 < x0) {
                x1 = x0;
                x0 = s->sxy[1].d.vx;
            }

            x2 = s->sxy[2].d.vx;
            x3 = *(s32 *)&s->sxy[2].d.vy >> 16;
            if (x3 < x2) {
                x3 = x2;
                x2 = s->sxy[3].d.vx;
            }

            mx = x3;
            if (mx < x1) mx = x1;
            mn = x2;
            if (x0 < mn) mn = x0;
            if (mx < 0 || mn > MODEL_CULL_X) { p.w += p.h->w0.b.len; continue; }
            gte_stopz_m(&s->opz);
            gte_ldsxy0_m(&s->sxy[3]);
            gte_nclip();
            x0 = s->sxy[0].d.vy;
            x1 = (s32)(*(u32 *)&s->sxy[1].d.vy << 16) >> 16;
            if (x1 < x0) {
                x1 = x0;
                x0 = s->sxy[1].d.vy;
            }

            x2 = s->sxy[2].d.vy;
            x3 = (s32)(*(u32 *)&s->sxy[3].d.vy << 16) >> 16;
            if (x3 < x2) {
                x3 = x2;
                x2 = s->sxy[3].d.vy;
            }

            mx = x3;
            if (mx < x1) mx = x1;
            mn = x2;
            if (x0 < mn) mn = x0;
            if (mx < 0 || mn > 0x100) { p.w += p.h->w0.b.len; continue; }
            if (v[(s16)s->idx.h[0]].sz < 0x1B) { p.w += p.h->w0.b.len; continue; }
            gte_stopz(&s->opz2);

            if (s->opz < 0 && s->opz2 > 0) { p.w += p.h->w0.b.len; continue; }
            {
                ProjVertS16 *q0, *q1, *q2, *q3;
                q0 = (ProjVertS16 *)(s->idx.h[0] << 3);
                q1 = (ProjVertS16 *)(s->idx.h[1] << 3);
                q0 = (ProjVertS16 *)(PTOI(u32, q0)+ PTOI(u32, v));
                q1 = (ProjVertS16 *)(PTOI(u32, q1)+ PTOI(u32, v));
                avsz2_cpu(q0, q1);
                q2 = (ProjVertS16 *)(s->idx.h[2] << 3);
                q3 = (ProjVertS16 *)(s->idx.h[3] << 3);
                q2 = (ProjVertS16 *)(PTOI(u32, q2)+ PTOI(u32, v));
                q3 = (ProjVertS16 *)(PTOI(u32, q3)+ PTOI(u32, v));
                avsz4_cpu(q0, q1, q2, q3, s->otz);
            }

            z = s->otz;
            if (z >= 0) {
                if (z < 0xFC0) {
                    t = z;
                } else {
                    t = 0xFBF;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            u1 = PTOI(u32, ot)+ (t << 2);
            w1 = getaddr24(u1);
            setaddr24m(u1, PTOI(u32, prim.b)<< 8);
            setaddr24m(prim.b, w1);
            prim.g4w->xy0 = s->sxy[0].w;
            gte_stsxy_mm(12, &prim.g4w->xy3);
            gte_stsxy_mm(13, &prim.g4w->xy1);
            gte_stsxy_mm(14, &prim.g4w->xy2);
            prim.g4w->rgbc.w = D_800EA120_vertWork.col[(s16)s->idx.h[0]];
            prim.g4w->rgb1 = D_800EA120_vertWork.col[(s16)s->idx.h[1]];
            prim.g4w->rgb2 = D_800EA120_vertWork.col[(s16)s->idx.h[2]];
            t = D_800EA120_vertWork.col[(s16)s->idx.h[3]];
            prim.g4w->len = 8;
            prim.g4w->rgb3 = t;
            prim.g4w->rgbc.c.code = GPU_CODE_POLY_G4;
            prim.g4w++;
            p.w += p.h->w0.b.len;
            continue;
        default:
            D_800EC414_gamePrim = prim.b;
            return;
        }
    }
}

#undef s

// ---- Quad subdivision ----------------------------------------------------

#define s (sp.p)
#define CAVG(a, b) ((((a) & 0xFEFEFEFE) >> 1) + (((b) & 0xFEFEFEFE) >> 1))

void *Model_SubdivGT4_8001DB94(u32 *ot, void *prim, SubdivQuadGT4 *p, s32 depth) {
    #ifdef APE_NATIVE
    SubdivScratchPtr sp = { (SubdivScratch *)(uintptr_t)psx_scratchpad };
    #else
    SubdivScratchPtr sp = { (SubdivScratch *)0x1F800000 };
    #endif
    s32 x0, x1, x2, x3, mn, mx;
    s32 a, b;
    s32 t;
    u32 pk; // function-scope pack temp: global pseudo, so the andi/sll locals swap regs
    u32 *o;
    PolyGT4 *q;
    u32 w0, w1, w2, w3;

    gte_ldsxy3_m(&p->v[0].sxy.w, &p->v[1].sxy.w, &p->v[2].sxy.w);
    gte_stsxy3_nmm(&s->sxy[0], &s->sxy[1], &s->sxy[2]);
    s->sxy[3].w = p->v[3].sxy.w;
    gte_nclip_b();
    // dead store: any conditional here works (its label gives combine a new label_tick, so the
    // sxy loads below stay lh); needed for the byte match
    if (prim) x0 = 0;
    x0 = s->sxy[0].d.vx;
    x1 = *(s32 *)&s->sxy[0].d.vy >> 16;
    if (x1 < x0) {
        x1 = x0;
        x0 = s->sxy[1].d.vx;
    }

    x2 = s->sxy[2].d.vx;
    x3 = *(s32 *)&s->sxy[2].d.vy >> 16;
    if (x3 < x2) {
        x3 = x2;
        x2 = s->sxy[3].d.vx;
    }

    mx = x3;
    if (mx < x1) mx = x1;
    mn = x2;
    // do/while(0) here and below: loop notes shift register allocation (scratch base a3, x0 a2); needed for the byte match
    do {
        if (x0 < mn) mn = x0;
    } while (0);

    if (mx < 0 || mn > MODEL_CULL_X) return prim;
    x0 = s->sxy[0].d.vy;
    x1 = (s32)(*(u32 *)&s->sxy[1].d.vy << 16) >> 16;
    if (x1 < x0) {
        x1 = x0;

        do {
            x0 = s->sxy[1].d.vy;
        } while (0);
    }

    x2 = s->sxy[2].d.vy;
    x3 = (s32)(*(u32 *)&s->sxy[3].d.vy << 16) >> 16;
    if (x3 < x2) {
        x3 = x2;
        x2 = s->sxy[3].d.vy;
    }

    mx = x3;
    if (mx < x1) mx = x1;
    mn = x2;
    if (x0 < mn) mn = x0;
    if (mx < 0 || mn > 0x100) return prim;
    gte_stopz_m(&s->opz);

    if (depth == 0) {
        t = (p->v[0].zz.f.z >> 4) + (p->v[1].zz.f.z >> 4) + (p->v[2].zz.f.z >> 4) + (p->v[3].zz.f.z >> 4);
        if (t < 0x1C) return prim;

        if (t >= 0xFC1) t = 0xFC0;
        o = ot;
        if (!(s->emitFlags & 1)) o = ot + t;
        addp(o, prim);
        q = (PolyGT4 *)prim;
        w3 = p->v[3].sxy.w;
        gte_stsxy3_mm(&q->xy0, &q->xy1, &q->xy2);
        q->xy3 = w3;
        w0 = p->col[0];
        w1 = p->col[1];
        w2 = p->col[2];
        w3 = p->col[3];
        q->rc0.w = w0;
        q->rgb1 = w1;
        q->rgb2 = w2;
        q->rgb3 = w3;
        w0 = p->t0.w;
        w1 = p->t1.w;
        w2 = p->t2.h;
        w3 = p->t3.h;
        q->len = 0xC;
        q->uvc0 = w0;
        q->uvt1 = w1;
        q->uv2 = w2;
        q->uv3 = w3;
        q->rc0.b.code = p->code;
        prim = q + 1;
    } else {
        p[1].v[0].sxy.w = p->v[0].sxy.w;
        p[1].v[0].zz.w = p->v[0].zz.w;
        p[1].col[0] = p->col[0];
        p[1].t0.w = p->t0.w;
        p[1].t1.f.tpage = p->t1.f.tpage;
        a = p->v[0].zz.f.z;
        b = p->v[1].zz.f.z;

        if (a < 0xA4) a = 0xA4;

        if (b < 0xA4) b = 0xA4;
        {
            s32 X, Y, c0, c1, d0, d1;
            gte_ldir1(a);
            gte_ldir2(b);
            gte_ldir3(0); // reload puts the 0 in a spill reg the ternary inherits
            c0 = p->v[0].sxy.d.x;
            c1 = p->v[1].sxy.d.x;
            gte_ldL11L12((c0 & 0xFFFF) | (c1 << 16));
            c0 = (c1 < c0) ? a + b : 0;
            d0 = p->v[0].sxy.d.y;
            d1 = p->v[1].sxy.d.y;
            gte_ldL31L32((d0 & 0xFFFF) | (d1 << 16));
            d0 = (d0 < d1) ? a + b : 0;
            gte_mvmva(0, 1, 3, 3, 1);
            p[1].col[1] = CAVG(p->col[0], p->col[1]);
            gte_ReadMac1(X);
            gte_ReadMac3(Y);
            p[1].v[1].sxy.d.x = (X + d0) / (a + b);
            p[1].v[1].sxy.d.y = (Y + c0) / (a + b);
            p[1].v[1].zz.f.z = (a + b) / 2;
        }

        b = p->v[2].zz.f.z;
        p[1].t1.f.uv.c.v = (p->t0.f.uv.c.v + p->t1.f.uv.c.v) >> 1;
        p[1].t1.f.uv.c.u = (p->t0.f.uv.c.u + p->t1.f.uv.c.u) >> 1;

        if (b < 0xA4) b = 0xA4;
        {
            s32 X, Y, c0, c1, d0, d1;
            gte_ldir1(a);
            gte_ldir2(b);
            gte_ldir3(0);
            c0 = p->v[0].sxy.d.x;
            c1 = p->v[2].sxy.d.x;
            pk = (c0 & 0xFFFF) | (c1 << 16);
            gte_ldL11L12(pk);
            c0 = (c0 < c1) ? a + b : 0;
            d0 = p->v[0].sxy.d.y;
            d1 = p->v[2].sxy.d.y;
            pk = (d0 & 0xFFFF) | (d1 << 16);
            gte_ldL31L32(pk);
            d0 = (d1 < d0) ? a + b : 0;
            gte_mvmva(0, 1, 3, 3, 1);
            p[1].col[2] = CAVG(p->col[0], p->col[2]);
            gte_ReadMac1(X);
            gte_ReadMac3(Y);
            p[1].v[2].sxy.d.x = (X + d0) / (a + b);
            p[1].v[2].sxy.d.y = (Y + c0) / (a + b);
            p[1].v[2].zz.f.z = (a + b) / 2;
        }

        a = p->v[1].zz.f.z;
        p[1].t2.uv.c.u = (p->t0.f.uv.c.u + p->t2.uv.c.u) >> 1;
        p[1].t2.uv.c.v = (p->t0.f.uv.c.v + p->t2.uv.c.v) >> 1;

        if (a < 0xA4) a = 0xA4;
        {
            s32 X, Y;
            gte_ldir1(a);
            gte_ldir2(b);
            gte_ldir3(0);
            gte_ldL11L12((p->v[1].sxy.d.x & 0xFFFF) | (p->v[2].sxy.d.x << 16));
            gte_ldL31L32((p->v[1].sxy.d.y & 0xFFFF) | (p->v[2].sxy.d.y << 16));
            gte_mvmva(0, 1, 3, 3, 1);
            p[1].col[3] = CAVG(p->col[1], p->col[2]);
            gte_ReadMac1(X);
            gte_ReadMac3(Y);
            p[1].v[3].sxy.d.x = X / (a + b);
            p[1].v[3].sxy.d.y = Y / (a + b);
            p[1].v[3].zz.f.z = (a + b) / 2;
        }

        p[1].t3.uv.c.u = (p->t1.f.uv.c.u + p->t2.uv.c.u) >> 1;
        p[1].t3.uv.c.v = (p->t1.f.uv.c.v + p->t2.uv.c.v) >> 1;
        p[1].code = p->code;
        prim = Model_SubdivGT4_8001DB94(ot, prim, p + 1, depth - 1);

        a = p->v[1].zz.f.z;
        b = p->v[3].zz.f.z;
        p[1].t0.f.clut = p->t0.f.clut;
        p[1].t1.f.tpage = p->t1.f.tpage;
        p[1].v[0].sxy.w = p[1].v[1].sxy.w;
        p[1].v[0].zz.w = p[1].v[1].zz.w;
        p[1].col[0] = p[1].col[1];
        p[1].t0.f.uv.h = p[1].t1.f.uv.h;
        p[1].v[1].sxy.w = p->v[1].sxy.w;
        p[1].v[1].zz.w = p->v[1].zz.w;
        p[1].col[1] = p->col[1];
        p[1].t1.f.uv.h = p->t1.f.uv.h;
        p[1].v[2].sxy.w = p[1].v[3].sxy.w;
        p[1].v[2].zz.w = p[1].v[3].zz.w;
        p[1].col[2] = p[1].col[3];
        p[1].t2.uv.h = p[1].t3.uv.h;

        if (a < 0xA4) a = 0xA4;

        if (b < 0xA4) b = 0xA4;
        {
            s32 X, Y, c0, c1, d0, d1;
            gte_ldir1(a);
            gte_ldir2(b);
            gte_ldir3(0);
            c0 = p->v[1].sxy.d.x;
            c1 = p->v[3].sxy.d.x;
            pk = (c0 & 0xFFFF) | (c1 << 16);
            gte_ldL11L12(pk);
            c0 = (c1 < c0) ? a + b : 0;
            d0 = p->v[1].sxy.d.y;
            d1 = p->v[3].sxy.d.y;
            pk = (d0 & 0xFFFF) | (d1 << 16);
            gte_ldL31L32(pk);
            d0 = (d0 < d1) ? a + b : 0;
            gte_mvmva(0, 1, 3, 3, 1);
            p[1].col[3] = CAVG(p->col[1], p->col[3]);
            gte_ReadMac1(X);
            gte_ReadMac3(Y);
            p[1].v[3].sxy.d.x = (X + d0) / (a + b);
            p[1].v[3].sxy.d.y = (Y + c0) / (a + b);
            p[1].v[3].zz.f.z = (a + b) / 2;
        }

        p[1].t3.uv.c.u = (p->t1.f.uv.c.u + p->t3.uv.c.u) >> 1;
        p[1].t3.uv.c.v = (p->t1.f.uv.c.v + p->t3.uv.c.v) >> 1;
        prim = Model_SubdivGT4_8001DB94(ot, prim, p + 1, depth - 1);

        a = p->v[2].zz.f.z;
        b = p->v[3].zz.f.z;
        p[1].t0.f.clut = p->t0.f.clut;
        p[1].t1.f.tpage = p->t1.f.tpage;
        p[1].v[0].sxy.w = p[1].v[2].sxy.w;
        p[1].v[0].zz.w = p[1].v[2].zz.w;
        p[1].col[0] = p[1].col[2];
        p[1].t0.f.uv.h = p[1].t2.uv.h;
        p[1].v[1].sxy.w = p[1].v[3].sxy.w;
        p[1].v[1].zz.w = p[1].v[3].zz.w;
        p[1].col[1] = p[1].col[3];
        p[1].t1.f.uv.h = p[1].t3.uv.h;

        if (a < 0xA4) a = 0xA4;

        if (b < 0xA4) b = 0xA4;
        {
            s32 X, Y, c0, c1, d0, d1;
            gte_ldir1(a);
            gte_ldir2(b);
            gte_ldir3(0);
            c0 = p->v[2].sxy.d.x;
            c1 = p->v[3].sxy.d.x;
            pk = (c0 & 0xFFFF) | (c1 << 16);
            gte_ldL11L12(pk);
            c0 = (c0 < c1) ? a + b : 0;
            d0 = p->v[2].sxy.d.y;
            d1 = p->v[3].sxy.d.y;
            pk = (d0 & 0xFFFF) | (d1 << 16);
            gte_ldL31L32(pk);
            d0 = (d1 < d0) ? a + b : 0;
            gte_mvmva(0, 1, 3, 3, 1);
            p[1].col[2] = CAVG(p->col[2], p->col[3]);
            gte_ReadMac1(X);
            gte_ReadMac3(Y);
            p[1].v[2].sxy.d.x = (X + d0) / (a + b);
            p[1].v[2].sxy.d.y = (Y + c0) / (a + b);
            p[1].v[2].zz.f.z = (a + b) / 2;
        }

        p[1].t2.uv.c.u = (p->t2.uv.c.u + p->t3.uv.c.u) >> 1;
        p[1].t2.uv.c.v = (p->t2.uv.c.v + p->t3.uv.c.v) >> 1;
        p[1].v[3].sxy.w = p->v[3].sxy.w;
        p[1].v[3].zz.w = p->v[3].zz.w;
        p[1].col[3] = p->col[3];
        p[1].t3.h = p->t3.h;
        prim = Model_SubdivGT4_8001DB94(ot, prim, p + 1, depth - 1);

        a = p->v[0].zz.f.z;
        p[1].t0.f.clut = p->t0.f.clut;
        p[1].t1.f.tpage = p->t1.f.tpage;
        p[1].v[1].sxy.w = p[1].v[0].sxy.w;
        p[1].v[1].zz.w = p[1].v[0].zz.w;
        p[1].col[1] = p[1].col[0];
        p[1].t1.f.uv.h = p[1].t0.f.uv.h;
        p[1].v[3].sxy.w = p[1].v[2].sxy.w;
        p[1].v[3].zz.w = p[1].v[2].zz.w;
        p[1].col[3] = p[1].col[2];
        p[1].t3.uv.h = p[1].t2.uv.h;
        p[1].v[2].sxy.w = p->v[2].sxy.w;
        p[1].v[2].zz.w = p->v[2].zz.w;
        p[1].col[2] = p->col[2];
        p[1].t2.uv.h = p->t2.uv.h;

        if (a < 0xA4) a = 0xA4;
        b = p->v[2].zz.f.z;
        if (b < 0xA4) b = 0xA4;
        {
            s32 X, Y, c0, c1, d0, d1;
            gte_ldir1(a);
            gte_ldir2(b);
            gte_ldir3(0);
            c0 = p->v[0].sxy.d.x;
            c1 = p->v[2].sxy.d.x;
            pk = (c0 & 0xFFFF) | (c1 << 16);
            gte_ldL11L12(pk);
            c0 = (c0 < c1) ? a + b : 0;
            d0 = p->v[0].sxy.d.y;
            d1 = p->v[2].sxy.d.y;
            pk = (d0 & 0xFFFF) | (d1 << 16);
            gte_ldL31L32(pk);
            d0 = (d1 < d0) ? a + b : 0;
            gte_mvmva(0, 1, 3, 3, 1);
            p[1].col[0] = CAVG(p->col[0], p->col[2]);
            gte_ReadMac1(X);
            gte_ReadMac3(Y);
            p[1].v[0].sxy.d.x = (X + d0) / (a + b);
            p[1].v[0].sxy.d.y = (Y + c0) / (a + b);
            p[1].v[0].zz.f.z = (a + b) / 2;
        }

        p[1].t0.f.uv.c.u = (p->t0.f.uv.c.u + p->t2.uv.c.u) >> 1;
        p[1].t0.f.uv.c.v = (p->t0.f.uv.c.v + p->t2.uv.c.v) >> 1;
        prim = Model_SubdivGT4_8001DB94(ot, prim, p + 1, depth - 1);
    }

    return prim;
}

#undef s
#undef CAVG

#define zw zz.w
#define rgb c.rgb
#define rgbw c.rgbw
#define uv0 t0.f.uv0
#define clut t0.f.clut
#define uvc0 t0.uvc0
#define uv1 t1.f.uv1
#define tpage t1.f.tpage
#define uvt1 t1.uvt1
#define uv2 t2.uv2
#define uv2h t2.uv2h
#define uv3 t3.uv3
#define uv3h t3.uv3h
#define s (sp.p)

void *Model_SubdivFT4_8001E848(u32 *ot, void *prim, SubdivQuadFT4 *p, s32 depth) {
    #ifdef APE_NATIVE
    SubdivScratchPtr sp = { (SubdivScratch *)(uintptr_t)psx_scratchpad };
    #else
    SubdivScratchPtr sp = { (SubdivScratch *)0x1F800000 };
    #endif
    s32 x0, x1, x2, x3, mn, mx;
    s32 a, b;
    s32 t;
    u32 *o;
    PolyFT4Halves *q;
    u32 w1;

    s->sxy[0].w = p->v[0].sxy.w;
    s->sxy[1].w = p->v[1].sxy.w;
    s->sxy[2].w = p->v[2].sxy.w;
    gte_ldsxy3c(s->sxy);
    gte_nclip();
    s->sxy[3].w = p->v[3].sxy.w;
    // dead (flow deletes it), but its label survives until combine
    // and starts a new label_tick: the scratch loads below then narrow to lh;
    // needed for the byte match
    if (prim) x0 = 0;
    x0 = s->sxy[0].d.vx;
    x1 = *(s32 *)&s->sxy[0].d.vy >> 16;
    if (x1 < x0) {
        x1 = x0;
        x0 = s->sxy[1].d.vx;
    }

    x2 = s->sxy[2].d.vx;
    x3 = *(s32 *)&s->sxy[2].d.vy >> 16;
    if (x3 < x2) {
        x3 = x2;
        x2 = s->sxy[3].d.vx;
    }

    mx = x3;
    if (mx < x1) mx = x1;
    mn = x2;
    do { // loop note doubles these refs: x0 outranks x1 in global-alloc

        if (x0 < mn) mn = x0;
    } while (0);

    if (mx < 0 || mn > MODEL_CULL_X) return prim;
    x0 = s->sxy[0].d.vy;
    x1 = (s32)(*(u32 *)&s->sxy[1].d.vy << 16) >> 16;
    if (x1 < x0) {
        x1 = x0;
        x0 = s->sxy[1].d.vy;
    }

    x2 = s->sxy[2].d.vy;
    x3 = (s32)(*(u32 *)&s->sxy[3].d.vy << 16) >> 16;
    if (x3 < x2) {
        x3 = x2;
        x2 = s->sxy[3].d.vy;
    }

    mx = x3;
    if (mx < x1) mx = x1;
    mn = x2;
    if (x0 < mn) mn = x0;
    if (mx < 0 || mn > 0x100) return prim;
    gte_stopz(&s->opz);

    if (depth == 0) {
        t = (p->v[0].zz.f.z >> 4) + (p->v[1].zz.f.z >> 4) + (p->v[2].zz.f.z >> 4) + (p->v[3].zz.f.z >> 4);
        if (t >= 0) {
            if (t < 0xFC1) {
                x3 = t;
            } else {
                x3 = 0xFC0;
            }
        } else {
            x3 = 0;
        }

        t = x3;
        o = ot;
        if (!(s->emitFlags & 1)) o = ot + t;
        addp(o, prim);
        q = (PolyFT4Halves *)prim;
        mn = p->v[0].sxy.w;
        w1 = p->v[1].sxy.w;
        q->xy0 = mn;
        q->xy1 = w1;
        mn = p->v[2].sxy.w;
        w1 = p->v[3].sxy.w;
        q->xy2 = mn;
        q->xy3 = w1;
        mn = p->rgbw;
        w1 = p->uvc0;
        q->rc.w = mn;
        q->uvc0_ = w1;
        mn = p->uvt1;
        w1 = p->uv2h;
        q->uvt1_ = mn;
        mn = p->uv3h;
        q->uv2_ = w1;
        q->len = 9;
        q->uv3_ = mn;
        q->rc.b.code = p->code;
        prim = q + 1;
    } else {
    p[1].v[0].sxy.w = p->v[0].sxy.w;
    p[1].v[0].zw = p->v[0].zw;
    p[1].rgb = p->rgb;
    p[1].uvc0 = p->uvc0;
    p[1].tpage = p->tpage;
    a = p->v[0].zz.f.z;
    b = p->v[1].zz.f.z;

    if (a < 0xA4) a = 0xA4;

    if (b < 0xA4) b = 0xA4;
    {
        s32 X, Y;
        X = p->v[0].sxy.d.x * a + p->v[1].sxy.d.x * b;
        Y = p->v[0].sxy.d.y * a + p->v[1].sxy.d.y * b;
        if (p->v[1].sxy.d.x < p->v[0].sxy.d.x) Y += a + b;

        if (p->v[0].sxy.d.y < p->v[1].sxy.d.y) X += a + b;
        p[1].v[1].sxy.d.x = X / (a + b);
        p[1].v[1].sxy.d.y = Y / (a + b);
    }

    p[1].v[1].zz.f.z = (a + b) / 2;
    p[1].uv1.u = (p->uv0.u + p->uv1.u) >> 1;
    p[1].uv1.v = (p->uv0.v + p->uv1.v) >> 1;
    b = p->v[2].zz.f.z;
    if (b < 0xA4) b = 0xA4;
    {
        s32 X, Y;
        X = p->v[0].sxy.d.x * a + p->v[2].sxy.d.x * b;
        Y = p->v[0].sxy.d.y * a + p->v[2].sxy.d.y * b;
        if (p->v[0].sxy.d.x < p->v[2].sxy.d.x) Y += a + b;

        if (p->v[2].sxy.d.y < p->v[0].sxy.d.y) X += a + b;
        p[1].v[2].sxy.d.x = X / (a + b);
        p[1].v[2].sxy.d.y = Y / (a + b);
    }

    p[1].v[2].zz.f.z = (a + b) / 2;
    p[1].uv2.u = (p->uv0.u + p->uv2.u) >> 1;
    p[1].uv2.v = (p->uv0.v + p->uv2.v) >> 1;
    a = p->v[1].zz.f.z;
    if (a < 0xA4) a = 0xA4;
    p[1].v[3].sxy.d.x = (p->v[1].sxy.d.x * a + p->v[2].sxy.d.x * b) / (a + b);
    p[1].v[3].sxy.d.y = (p->v[1].sxy.d.y * a + p->v[2].sxy.d.y * b) / (a + b);
    p[1].v[3].zz.f.z = (a + b) / 2;
    p[1].uv3.u = (p->uv1.u + p->uv2.u) >> 1;
    p[1].uv3.v = (p->uv1.v + p->uv2.v) >> 1;
    p[1].code = p->code;
    prim = Model_SubdivFT4_8001E848(ot, prim, p + 1, depth - 1);

    a = p->v[1].zz.f.z;
    b = p->v[3].zz.f.z;
    p[1].clut = p->clut;
    p[1].tpage = p->tpage;
    p[1].v[0].sxy.w = p[1].v[1].sxy.w;
    p[1].v[0].zw = p[1].v[1].zw;
    p[1].uv0.u = p[1].uv1.u;
    p[1].uv0.v = p[1].uv1.v;
    p[1].v[1].sxy.w = p->v[1].sxy.w;
    p[1].v[1].zw = p->v[1].zw;
    p[1].uv1.u = p->uv1.u;
    p[1].uv1.v = p->uv1.v;
    p[1].v[2].sxy.w = p[1].v[3].sxy.w;
    p[1].v[2].zw = p[1].v[3].zw;
    p[1].uv2.u = p[1].uv3.u;
    p[1].uv2.v = p[1].uv3.v;

    if (a < 0xA4) a = 0xA4;

    if (b < 0xA4) b = 0xA4;
    {
        s32 X, Y;
        X = p->v[1].sxy.d.x * a + p->v[3].sxy.d.x * b;
        Y = p->v[1].sxy.d.y * a + p->v[3].sxy.d.y * b;
        if (p->v[3].sxy.d.x < p->v[1].sxy.d.x) Y += a + b;

        if (p->v[1].sxy.d.y < p->v[3].sxy.d.y) X += a + b;
        p[1].v[3].sxy.d.x = X / (a + b);
        p[1].v[3].sxy.d.y = Y / (a + b);
    }

    p[1].v[3].zz.f.z = (a + b) / 2;
    p[1].uv3.u = (p->uv1.u + p->uv3.u) >> 1;
    p[1].uv3.v = (p->uv1.v + p->uv3.v) >> 1;
    prim = Model_SubdivFT4_8001E848(ot, prim, p + 1, depth - 1);

    a = p->v[2].zz.f.z;
    b = p->v[3].zz.f.z;
    p[1].clut = p->clut;
    p[1].tpage = p->tpage;
    p[1].v[0].sxy.w = p[1].v[2].sxy.w;
    p[1].v[0].zw = p[1].v[2].zw;
    p[1].uv0.u = p[1].uv2.u;
    p[1].uv0.v = p[1].uv2.v;
    p[1].v[1].sxy.w = p[1].v[3].sxy.w;
    p[1].v[1].zw = p[1].v[3].zw;
    p[1].uv1.u = p[1].uv3.u;
    p[1].uv1.v = p[1].uv3.v;

    if (a < 0xA4) a = 0xA4;

    if (b < 0xA4) b = 0xA4;
    {
        s32 X, Y;
        X = p->v[2].sxy.d.x * a + p->v[3].sxy.d.x * b;
        Y = p->v[2].sxy.d.y * a + p->v[3].sxy.d.y * b;
        if (p->v[2].sxy.d.x < p->v[3].sxy.d.x) Y += a + b;

        if (p->v[3].sxy.d.y < p->v[2].sxy.d.y) X += a + b;
        p[1].v[2].sxy.d.x = X / (a + b);
        p[1].v[2].sxy.d.y = Y / (a + b);
    }

    p[1].v[2].zz.f.z = (a + b) / 2;
    p[1].uv2.u = (p->uv2.u + p->uv3.u) >> 1;
    p[1].uv2.v = (p->uv2.v + p->uv3.v) >> 1;
    p[1].v[3].sxy.w = p->v[3].sxy.w;
    p[1].v[3].zw = p->v[3].zw;
    p[1].uv3.u = p->uv3.u;
    p[1].uv3.v = p->uv3.v;
    prim = Model_SubdivFT4_8001E848(ot, prim, p + 1, depth - 1);

    a = p->v[0].zz.f.z;
    p[1].clut = p->clut;
    p[1].tpage = p->tpage;
    p[1].v[1].sxy.w = p[1].v[0].sxy.w;
    p[1].v[1].zw = p[1].v[0].zw;
    p[1].uv1.u = p[1].uv0.u;
    p[1].uv1.v = p[1].uv0.v;
    p[1].v[3].sxy.w = p[1].v[2].sxy.w;
    p[1].v[3].zw = p[1].v[2].zw;
    p[1].uv3.u = p[1].uv2.u;
    p[1].uv3.v = p[1].uv2.v;
    p[1].v[2].sxy.w = p->v[2].sxy.w;
    p[1].v[2].zw = p->v[2].zw;
    p[1].uv2.u = p->uv2.u;
    p[1].uv2.v = p->uv2.v;

    if (a < 0xA4) a = 0xA4;
    b = p->v[2].zz.f.z;
    if (b < 0xA4) b = 0xA4;
    {
        s32 X, Y;
        X = p->v[0].sxy.d.x * a + p->v[2].sxy.d.x * b;
        Y = p->v[0].sxy.d.y * a + p->v[2].sxy.d.y * b;
        if (p->v[0].sxy.d.x < p->v[2].sxy.d.x) Y += a + b;

        if (p->v[2].sxy.d.y < p->v[0].sxy.d.y) X += a + b;
        p[1].v[0].sxy.d.x = X / (a + b);
        p[1].v[0].sxy.d.y = Y / (a + b);
    }

    p[1].v[0].zz.f.z = (a + b) / 2;
    p[1].uv0.u = (p->uv0.u + p->uv2.u) >> 1;
    p[1].uv0.v = (p->uv0.v + p->uv2.v) >> 1;
    prim = Model_SubdivFT4_8001E848(ot, prim, p + 1, depth - 1);
    }

    return prim;
}

#undef zw
#undef rgb
#undef rgbw
#undef uv0
#undef clut
#undef uvc0
#undef uv1
#undef tpage
#undef uvt1
#undef uv2
#undef uv2h
#undef uv3
#undef uv3h
#undef s
