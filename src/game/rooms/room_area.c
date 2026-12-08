// room_area.c: the room's ground and grid: the area boxes, ground height and slope queries, the half-size
// room map, drawing the room grid, its depth-cued GT4 and G4 emitters and the area mask at a point,
// 0x800433A0-0x8004635C, Room_SetAreaBoxes .. Room_AreaMaskAt in address order. One of the developers'
// original files, recovered from the link layout (nop padding on both sides: 2 words after
// DebugMenu_MonParamsChanged, 1 before Math_AngleXZ at 0x80046360, no boundary in between; its data
// D_800AF0C0_gridNearUVs0 .. starts on a padded 16-byte boundary). It builds in two parts, because no
// single assembler setting of this build reproduces the whole file: Gfx_EmitDepthCuedGT4 needs GNU as,
// and from Gfx_EmitDepthCuedG4 on the functions need MASPSX. The first part builds with 2.8.1 -O2 -G0
// -mhard-float (the loop-invariant hoisting pin Room_BuildHalfMap and RoomGrid_Draw need), the second
// with 2.8.1 -O2 -G0.
#include "ctx.h"
#include "roomgrid.h"
#include "game.h"
#include "tag24.h"
#include "libgpu.h"
#include "collision.h"
#include "mem.h"
#include "roommodel.h"
#include "libgte.h"
#ifdef APE_NATIVE
#include "ws_cull.h"
#define CULL_X_BOUND ws_cull_x(0x180)
#define CULL_H_MAX   ws_cull_x(0x1001)
#else
#define CULL_X_BOUND 0x180
#define CULL_H_MAX   0x1001
#endif

// gte_stsxy3_s8 / gte_stsz3_s8 / gte_ldsxy3_s8 (include/gte_extra.h): SXY0-2 / SZ1-3 stored to (or SXY0-2 loaded from) three 8-byte SVECTOR slots through one pointer
// gte_ldfc1 (include/gte_extra.h): the same register written to all three far-colour components
// gte_ldsxy3_n (include/gte_extra.h): SXY0, SXY2, SXY1 from general registers with hazard nops between

// An area box of the room file (section type 8).
typedef struct {
    s16 x;
    s16 y;
    s16 z;
    s16 sx;
    s16 sy;
    s16 sz;
    u16 flags;
    s16 pad;
} AreaBox;

// The room's area boxes D_800B4DF0_areaBoxes: a count and the entries.
typedef struct AreaBoxList {
    s32 count;                          // entry count (the data's first word)
    AreaBox *items;                         // the entries after the count
} AreaBoxList;

// The ground hit record at 0x1F8003F0 as Ground_HeightAt_800433D0 reads it (halfwords unsigned).
typedef struct GroundHitU16 {
    u16 unk0;
    u16 unk2;
    u16 unk4;
    u16 unk6;
    u16 unk8;
    u16 unkA;
    u16 slopeX;                         // 0x0C ground slope along x
    u16 slopeZ;                         // 0x0E ground slope along z
} GroundHitU16;

// A ground slope as Ground_HeightAt_800433D0 returns it.
typedef struct GroundSlope {
    u16 slopeX;                         // ground slope along x (from the hit record)
    u16 slopeZ;                         // ground slope along z
} GroundSlope;

// The ground hit record at 0x1F8003F0 (Ground_GetHeight_80043420 fills it).
typedef struct GroundHit {
    s16 source;                         // 0x00 -1 no floor node or room object found (Ground_GetHeight_80043420 resets it; it is left as 0/1 when the heightmap beats the one found), 0 floor node, 1 room object (Ground_FindFloor_8004D8E0)
    s16 index;                          // 0x02 index of the room object or grid node
    s16 shape;                          // 0x04 shape word
    s16 kind;                           // 0x06 RoomObj.kind; 0 for a floor node or the heightmap
    u16 colFlags;                       // 0x08 colFlags of the room object / floor node; for source -1 the heightmap cell word >> 16, bits 0-4 cleared when the point is above the ground (Ground_GetHeight_80043420)
    s16 surface;                        // 0x0A surface code
    s16 slopeX;                         // 0x0C ground slope along x
    s16 slopeZ;                         // 0x0E ground slope along z
} GroundHit;

// The scratchpad (0x1F800000) as RoomGrid_Draw_80043AAC uses it.
typedef struct {
    u32 cols[0x80];
    SVECTOR v[4];
    SVECTOR p[13];
    VECTOR mac;
    u16 uv[5];
    u16 pad2A2;
    u16 w;
    u16 h;
    s32 d0;
    s32 d1;
    s32 otz;
    u32 ci;
    u16 clut;
    u16 tpage;
    u16 code;
    u16 tpage2;
    u16 near;
    u16 far;
    u32 *ot;
    u32 cell;
    s32 tex;
    u16 x;
    u16 z;
    u8 pad2D4[4];
    s32 lim;
} GridDrawScratch;

// A screen position as a word or its halves.
typedef union {
    u32 w;
    struct { s16 x, y; } d;
} SXY;

// A depth as a word or its low half.
typedef union {
    u32 w;
    struct { s16 z, pad; } f;
} SZ;

// A vertex of a quad being emitted.
typedef struct {
    SXY sxy;
    SZ z;
} QuadVert;

// A GT4 quad as Gfx_EmitDepthCuedGT4_80044F14 gathers it (Model_SubdivGT4_8001DB94 splits it).
typedef struct {
    QuadVert v[4];
    u32 col[4];
    u32 t0;
    u32 t1;
    u32 t23;
    u8 code;
} QuadGT4;

// The scratchpad (0x1F800000) as Gfx_EmitDepthCuedGT4_80044F14 uses it.
typedef struct {
    CVECTOR cols[0x80];
    QuadVert v[4];
    u8 pad220[0x298 - 0x220];
    u16 uv[4];
    u8 pad2A0[0x2A8 - 0x2A0];
    s32 d0;
    s32 d1;
    s32 otz;
    u8 ci[4];
    u16 clut;
    u16 tpage;
    u16 code;
    u16 tpage2;
    u16 near;
    u8 pad2C2[2];
    u32 *ot;
    u8 pad2C8[0x2DC - 0x2C8];
    s32 dc;
    u8 pad2E0[0x33C - 0x2E0];
    QuadGT4 q;
    u8 pad37C[0x3F4 - 0x37C];
    u8 depth;
} DepthCuedGT4Scratch;

// A fog POLY_G4 packet with its draw-mode word.
typedef struct {
    u8 tag[3];
    u8 len;
    u32 mode;
    union { u32 w; u8 b[4]; } rgb0;     // b[3] the GPU code
    u32 xy0;
    u32 rgb1;
    u32 xy1;
    u32 rgb2;
    u32 xy2;
    u32 rgb3;
    u32 xy3;
} FogG4;

// A POLY_GT4 packet.
typedef struct {
    u8 tag[3];
    u8 len;
    u8 r0, g0, b0, code;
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

// colours are CVECTORs copied as whole words
// colour word read as a struct member: a varying-address struct read, which alias analysis
// keeps apart from a fixed-address scalar store (the *(u32 *)&q->col[0] stores below)
typedef struct { u32 w; } ColourWord;

// three SZ halfwords 8 bytes apart, read by ld_svzyx_m as vz, vy, vx (an asm read: cse can't
// fold the later >> 2 into the sign extension, and reorg won't pull the q constant past it);
// needed for the byte match
typedef struct {
    s16 vz;
    s16 pad0[3];
    s16 vy;
    s16 pad1[3];
    s16 vx;
} ZTrip;

void Gfx_EmitDepthCuedGT4_80044F14(s32 mask);
extern void Gfx_EmitDepthCuedG4_80045C04(void);

// ---- Area boxes and ground height ----------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
AreaBoxList D_800B4DF0_areaBoxes = { 0 };
// Three uv tables, 8 { uv0/uv1, uv2/uv3 } pairs each, picked by ((cell >> 7) & 0xF) * 2; each table ends where the
// next begins.
// Reads past its end: RoomGrid_Draw_80043AAC indexes all three with ((cell >> 7) & 0xF) * 2 (+ 1), up to [0x1F], and
// the room data sets that field to 8-0xF on drawn cells (bit 0 set, textured or not) in 25 of the 82 saved room
// scenes, so drawing such a cell reads 8 more pairs: this table's go on into
// D_800AF100_gridNearUVs1, gridNearUVs1's into D_800AF140_gridFarUVs, gridFarUVs' into D_800AF180_aspectMatrix and
// the words after it.
u32 D_800AF0C0_gridNearUVs0[16] = {
    0x3F00, 0x3F1F1F, 0x3F003F3F, 0x1F1F, 0x3F3F003F, 0x3F001F1F, 0x3F0000, 0x3F3F1F1F, 0x3F3F3F, 0x1F1F,
    0x3F3F3F00, 0x3F1F1F, 0x3F000000, 0x3F3F1F1F, 63, 0x3F001F1F,
};
// Reads past its end: indexed up to [0x1F] like D_800AF0C0_gridNearUVs0 (see there).
u32 D_800AF100_gridNearUVs1[16] = {
    0x1F1F3F00, 0x3F3F3F, 0x1F1F3F3F, 63, 0x1F1F003F, 0x3F000000, 0x1F1F0000, 0x3F3F3F00, 0x1F1F3F3F, 0x3F00,
    0x1F1F3F00, 0x3F0000, 0x1F1F0000, 0x3F3F003F, 0x1F1F003F, 0x3F003F3F,
};
// Reads past its end: indexed up to [0x1F] like D_800AF0C0_gridNearUVs0 (see there).
u32 D_800AF140_gridFarUVs[16] = {
    0x3F00, 0x3F3F3F, 0x3F003F3F, 63, 0x3F3F003F, 0x3F000000, 0x3F0000, 0x3F3F3F00, 0x3F3F3F, 0x3F00, 0x3F3F3F00,
    0x3F0000, 0x3F000000, 0x3F3F003F, 63, 0x3F003F3F,
};

// Data other files use too (declared in their headers), defined in the file that owns it.
RoomGrid D_800EC060_roomGrid;

// Installs the room's area boxes (room-file section type 8, via Room_Enter): count and pointer in
// D_800B4DF0_areaBoxes. NULL clears it (Room_Enter first, and the results, briefing and new-gadget overlays). Their only reader is Room_AreaMaskAt_8004628C, which ORs the flags
// of the boxes containing a point; no ground code reads them (seen in game).
void Room_SetAreaBoxes_800433A0(s32 *data) {
    s32 count;

    if (data == 0) {
        D_800B4DF0_areaBoxes.count = 0;
        return;
    }

    count = *data;
    D_800B4DF0_areaBoxes.items = (AreaBox *)(data + 1);
    D_800B4DF0_areaBoxes.count = count;
}

// Ground height at (x, y, z) from the room's ground data (Ground_GetHeight_80043420), with
// the ground slope (slopeX, slopeZ) copied to *out. Player_Update stores the result as
// Player.groundY (+0x12C): in the running game it stayed -2016 while Spike's y went
// -2016 -> -2208 -> -2028 in a hop.
s16 Ground_HeightAt_800433D0(s32 x, s32 y, s32 z, GroundSlope *out) {
    #ifdef APE_NATIVE
    GroundHitU16 *regs = (GroundHitU16 *)((uintptr_t)psx_scratchpad + 0x3F0);
    #else
    GroundHitU16 *regs = (GroundHitU16 *)0x1F8003F0;
    #endif
    s16 height;

    height = Ground_GetHeight_80043420(x, y, z);
    out->slopeZ = regs->slopeZ;
    out->slopeX = regs->slopeX;
    return height;
}

s32 Ground_GetHeight_80043420(s32 x, s32 y, s32 z) {
    #ifdef APE_NATIVE
    GroundHit *p = (GroundHit *)((uintptr_t)psx_scratchpad + 0x3F0);
    #else
    GroundHit *p = (GroundHit *)0x1F8003F0;
    #endif
    s16 nrm[2];
    s32 h[5];
    s16 res;
    s32 ax;
    u16 w;
    u16 d;
    u16 fx;
    u16 fz;
    s16 cx;
    s16 cz;
    u32 type;
    u32 cell;
    s32 i;
    s32 v;

    res = 0x4000;
    p->source = -1;
    p->index = 0;
    p->shape = 0;
    p->kind = 0;
    p->surface = 0;
    p->colFlags = 0;
    p->slopeZ = 0;
    p->slopeX = 0;

    if (!(D_800EC410_game.roomHeader->flags & ROOMFILE_NO_GROUND_GRID)) {
        w = D_800EC060_roomGrid.w;
        d = D_800EC060_roomGrid.d;
        ax = x + (w << 8);
        cx = ax >> 9;
        cz = (z + (d << 8)) >> 9;
        if (cx >= w || cz >= d || cx < 0 || cz < 0) {
            return 0;
        }

        { s32 tx = ax & 0x1FF; s32 tz;
        fx = tx;
        cell = D_800EC060_roomGrid.cells[cz * w + cx];
        tz = (z + (D_800EC060_roomGrid.d << 8)) & 0x1FF;
        fz = tz;
        type = ((tx < tz) << 1) | (0x200 - tx < tz); }
        p->colFlags = cell >> 16;

        if ((cell >> 11) & 1) {
            type |= 0x80 | ((cell >> 8) & 0x70);
        }

        i = (w + 1) * cz + cx;
        h[0] = D_800EC060_roomGrid.heights[i];
        h[1] = D_800EC060_roomGrid.heights[i + 1];
        i += 1 + w;
        h[2] = D_800EC060_roomGrid.heights[i];
        h[3] = D_800EC060_roomGrid.heights[i + 1];
        h[4] = D_800EC060_roomGrid.heights[(w + 1) * (D_800EC060_roomGrid.d + 1) + cz * w + cx];

        switch (type) {
        case 0:
        case 0x90:
        case 0xA0:
            nrm[0] = h[1] - h[0];
            nrm[1] = (h[4] - nrm[0] / 2 - h[0]) * 2;
            res = h[0] + fx * nrm[0] / 512 + fz * nrm[1] / 512;
            break;
        case 1:
        case 0xA1:
        case 0xB1:
            nrm[1] = h[3] - h[1];
            nrm[0] = (h[1] + nrm[1] / 2 - h[4]) * 2;
            res = h[1] + -nrm[0] * (0x200 - fx) / 512;
            res += fz * nrm[1] / 512;
            break;
        case 2:
        case 0x92:
        case 0xC2:
            nrm[1] = h[2] - h[0];
            nrm[0] = (h[4] - h[0] - nrm[1] / 2) * 2;
            res = h[0] + fx * nrm[0] / 512 + fz * nrm[1] / 512;
            break;
        case 3:
        case 0xB3:
        case 0xC3:
            nrm[0] = h[3] - h[2];
            nrm[1] = (h[2] + nrm[0] / 2 - h[4]) * 2;
            res = h[2] + fx * nrm[0] / 512 + -nrm[1] * (0x200 - fz) / 512;
            break;
        default:
            res = 0x4000;
            nrm[0] = 0;
            nrm[1] = 0;
            break;
        }
    }

    if (y < res) {
        v = (s16)Ground_FindFloor_8004D8E0(x, y, z);
    } else {
        v = (s16)Ground_FindFloor_8004D8E0(x, res, z);
    }

    if (res < v) {
        p->slopeX = nrm[0];
        p->slopeZ = nrm[1];

        if (y < res) {
            p->colFlags &= 0xFFE0;
        }

        return res;
    }

    if (y < v) {
        p->colFlags &= 0xFFE0;
    }

    return v;
}

// ---- The room grid -------------------------------------------------------

// Allocates a half-resolution byte map of the D_800EC060_roomGrid grid: 0xFF where all four cells lack bit 0, else 0; called by Room_Enter.
u8 *Room_BuildHalfMap_80043918(void) {
    u8 *out;
    s32 x;
    s32 y;

    out = Mem_BumpAlloc_8008C298((D_800EC060_roomGrid.w >> 1) * (D_800EC060_roomGrid.d >> 1));

    for (y = 0; y < D_800EC060_roomGrid.d >> 1; y++) {
        for (x = 0; x < D_800EC060_roomGrid.w >> 1; x++) {
            if (!(D_800EC060_roomGrid.cells[x * 2 + y * (D_800EC060_roomGrid.w << 1)] & 1) &&
                !(D_800EC060_roomGrid.cells[x * 2 + y * (D_800EC060_roomGrid.w << 1) + 1] & 1) &&
                !(D_800EC060_roomGrid.cells[x * 2 + (y * 2 + 1) * D_800EC060_roomGrid.w] & 1) &&
                !(D_800EC060_roomGrid.cells[x * 2 + (y * 2 + 1) * D_800EC060_roomGrid.w + 1] & 1)) {
                out[y * D_800EC060_roomGrid.w / 2 + x] = 0xFF;
            } else {
                out[y * D_800EC060_roomGrid.w / 2 + x] = 0;
            }
        }
    }

    return out;
}

#define ABS(x) ((x) < 0 ? -(x) : (x))
// s16 read as the low half of the word at p (lw/sll/sra, which combine turns back into lh); a
// separate expression from the plain field read, so the swap branch's reload of the same field
// is not CSE'd into it (the sibling Model_Emit* functions use the same form)
#define LHW(p) ((s32)(*(u32 *)(p) << 16) >> 16)

void RoomGrid_Draw_80043AAC(void) {
    GridDrawScratch *s;
    u32 *src;
    s32 y;
    s32 x;
    s32 k;
    s32 r;
    s32 c;
    s32 m;
    s32 d;
    s32 x0;
    s32 x2;
    s32 x3;
    s32 mn;

    src = D_800EC060_roomGrid.colours;
    #ifdef APE_NATIVE
    s = (GridDrawScratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (GridDrawScratch *)0x1F800000;
    #endif

    if (D_800EC410_game.roomHeader->flags & ROOMFILE_NO_GRID_DRAW) {
        return;
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
#ifdef APE_NATIVE
#define RELOAD_VIEW_MTX() do { SetRotMatrix(&D_800E7980_viewMatrix); SetTransMatrix(&D_800E7980_viewMatrix); } while(0)
#else
#define RELOAD_VIEW_MTX() ((void)0)
#endif
    gte_ldfc1(0);

    for (y = 0; y < (u32)D_800EC060_roomGrid.colourCount; y++) {
        gte_ldirv(0x1000, 0, 0);
        gte_ldrgb(&src[y]);
        gte_cc();
        gte_strgb(&s->cols[y]);
    }

    s->tpage = 0x18;
    s->w = D_800EC060_roomGrid.w;
    s->h = D_800EC060_roomGrid.d;
    s->lim = D_800EC410_game.roomHeader->unk16;
#ifdef APE_NATIVE
    s->lim = ws_draw_dist_scale(s->lim);
#endif
    s->near = D_800EC060_roomGrid.fogStart;
    s->far = D_800EC060_roomGrid.fogScale;
    s->ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot + 0x28;
    s->z = ((s->h >> 1) - (s->h >> 2)) << 10;
    // w in a scoped temporary: one lhu of s->w feeds all three terms
    { u32 w = s->w; s->x = (((w >> 1) - (w >> 2)) << 10) - (w << 9); }

    for (y = (s->h >> 1) - 1; y >= 0; y--) {
        s->z -= 0x400;
        s->x += s->w << 9;
        for (x = (s->w >> 1) - 1; x >= 0; x--) {
            s->x -= 0x400;
            s->v[0].vy = D_800EC060_roomGrid.heights[x * 2 + (s->w + 1) * (y * 2 + 1) + 1];
            s->v[0].vx = s->x + 0x200;
            s->v[0].vz = s->z + 0x200;
            gte_ldv0(&s->v[0]);
            RELOAD_VIEW_MTX();
            gte_rtv0tr();

            if (D_800EC060_roomGrid.halfMap[y * s->w / 2 + x] == 0xFF) {
                continue;
            }

            gte_stlvnl(&s->mac);
            d = s->mac.vz;
            s->mac.vx = m = ABS(s->mac.vx);
            if (d < m * 2 - 0x800 || s->lim < d || d < -0x200 || m >= CULL_H_MAX) {
                continue;
            }

            k = 2;

            if (d >= 0xC01) {
                k = 1;
            }

            switch (k) {
            case 2:
                s->v[0].vx = s->x;
                s->v[0].vz = s->z;
                s->v[1].vx = s->v[0].vx + 0x200;
                s->v[1].vz = s->v[0].vz;
                s->v[2].vx = s->v[1].vx + 0x200;
                s->v[2].vz = s->v[0].vz;
                k = ((s->w + 1) << 1) * y + x * 2;
                s->v[0].vy = D_800EC060_roomGrid.heights[k];
                s->v[1].vy = D_800EC060_roomGrid.heights[k + 1];
                s->v[2].vy = D_800EC060_roomGrid.heights[k + 2];
                gte_ldv3c(&s->v[0]);
#ifdef APE_NATIVE
                SetRotMatrix(&D_800E7980_viewMatrix);
                SetTransMatrix(&D_800E7980_viewMatrix);
#endif
                gte_rtpt();
                k = k + (s->w + 1);
                s->v[0].vz += 0x200;
                s->v[1].vz += 0x200;
                s->v[2].vz += 0x200;
                s->v[0].vy = D_800EC060_roomGrid.heights[k];
                s->v[1].vy = D_800EC060_roomGrid.heights[k + 1];
                s->v[2].vy = D_800EC060_roomGrid.heights[k + 2];
                gte_stsxy3_s8(&s->p[0]);
                gte_stsz3_s8(&s->p[0].vz);
                gte_ldv3c(&s->v[0]);
                RELOAD_VIEW_MTX();
                gte_rtpt();
                k = k + (s->w + 1);
                s->v[0].vz += 0x200;
                s->v[1].vz += 0x200;
                s->v[2].vz += 0x200;
                s->v[0].vy = D_800EC060_roomGrid.heights[k];
                s->v[1].vy = D_800EC060_roomGrid.heights[k + 1];
                s->v[2].vy = D_800EC060_roomGrid.heights[k + 2];
                gte_stsxy3_s8(&s->p[3]);
                gte_stsz3_s8(&s->p[3].vz);
                gte_ldv3c(&s->v[0]);
                RELOAD_VIEW_MTX();
                gte_rtpt();
                gte_stsxy3(&s->p[6], &s->p[7], &s->p[8]);
                gte_stsz3(&s->p[6].vz, &s->p[7].vz, &s->p[8].vz);
                k = (s->w + 1) * (s->h + 1) + (s->w << 1) * y + x * 2;
                // x first, then z, as the target loads them
                { s32 xx; xx = s->x; xx += 0x100; d = s->z + 0x100; s->v[0].vx = xx; s->v[0].vz = d; }
                s->v[1].vx = s->v[0].vx + 0x200;
                s->v[1].vz = s->v[0].vz;
                s->v[2].vx = s->v[0].vx;
                s->v[2].vz = s->v[0].vz + 0x200;
                s->v[0].vy = D_800EC060_roomGrid.heights[k];
                s->v[1].vy = D_800EC060_roomGrid.heights[k + 1];
                s->v[2].vy = D_800EC060_roomGrid.heights[k + s->w];
                gte_ldv3c(&s->v[0]);
                RELOAD_VIEW_MTX();
                gte_rtpt();
                gte_stsxy3_s8(&s->p[9]);
                gte_stsz3_s8(&s->p[9].vz);
                s->v[1].vz += 0x200;
                s->v[1].vy = D_800EC060_roomGrid.heights[k + s->w + 1];
                gte_ldv0(&s->v[1]);
                RELOAD_VIEW_MTX();
                gte_rtps();
                gte_stsxy(&s->p[12]);
                gte_stsz(&s->p[12].vz);

                for (r = 1; r >= 0; r--) {
                    for (c = 1; c >= 0; c--) {
                        s->cell = D_800EC060_roomGrid.cells[s->w * (y * 2 + r) + x * 2 + c];
                        if (!(s->cell & 1)) {
                            continue;
                        }

                        s->tex = (s->cell >> 3) & 0xF;
                        k = r * 3 + c;
                        s->clut = (s->tex + 0xF0) << 6 | 0x37;
                        s->v[0] = s->p[k];
                        s->v[1] = s->p[k + 3];
                        s->v[2] = s->p[r * 2 + 9 + c];
                        s->v[3] = s->p[k + 4];
                        gte_ldsxy3_s8(&s->v[0]);
                        gte_nclip();
                        gte_stopz(&s->d0);
                        gte_ldsxy0(*(u32 *)&s->v[3]);
                        gte_nclip();
                        gte_stopz(&s->d1);

                        if (s->d0 < 0 && s->d1 > 0) {
                            // goto half2 skips the first half-cell's draw to the second; nesting the three tests changes the register allocation; needed for the byte match
                            goto half2;
                        }

                        // x1 and mx are per-test locals; x0, x2, x3 and mn are shared
                        {
                            s32 x1, mx;
                            x0 = s->v[0].vx;
                            x1 = LHW(&s->v[1].vx);
                            if (x1 < x0) {
                                x1 = x0;
                                x0 = s->v[1].vx;
                            }

                            x2 = s->v[2].vx;
                            x3 = LHW(&s->v[3].vx);
                            if (x3 < x2) {
                                x3 = x2;
                                x2 = s->v[3].vx;
                            }

                            mx = x3;
                            if (mx < x1) mx = x1;
                            mn = x2;
                            if (x0 < mn) mn = x0;
                            if (mx < 0 || mn > CULL_X_BOUND) {
                                goto half2;
                            }
                        }

                        {
                            s32 x1, mx;
                            x0 = s->v[0].vy;
                            x1 = LHW(&s->v[1].vy);
                            if (x1 < x0) {
                                x1 = x0;
                                x0 = s->v[1].vy;
                            }

                            x2 = s->v[2].vy;
                            x3 = LHW(&s->v[3].vy);
                            if (x3 < x2) {
                                x3 = x2;
                                x2 = s->v[3].vy;
                            }

                            mx = x3;
                            if (mx < x1) mx = x1;
                            mn = x2;
                            if (x0 < mn) mn = x0;
                            if (mx < 0 || mn > 0x100) {
                                goto half2;
                            }
                        }

                        s->ci = D_800EC060_roomGrid.colourIndices[(s->w * (y * 2 + r) + x * 2 + c) * 2];

                        if ((s->cell >> 1) & 1) {
                            *(u32 *)&s->uv[0] = D_800AF0C0_gridNearUVs0[((s->cell >> 7) & 0xF) * 2];
                            *(u32 *)&s->uv[2] = D_800AF0C0_gridNearUVs0[((s->cell >> 7) & 0xF) * 2 + 1];
                            // block-local t keeps the texture offset out of x0's register
                            { s32 t; t = (s->tex % 4) << 6 | (s->tex / 4) << 14;
                            t |= t << 16;
                            *(u32 *)&s->uv[0] += t;
                            *(u32 *)&s->uv[2] += t; }
                            Gfx_EmitDepthCuedGT4_80044F14(3);
                        } else {
                            Gfx_EmitDepthCuedG4_80045C04();
                        }

                    half2:
                        s->v[1] = s->p[r * 2 + 9 + c];
                        s->v[2] = s->p[k + 1];
                        gte_ldsxy3_s8(&s->v[0]);
                        gte_nclip();
                        gte_stopz(&s->d0);
                        gte_ldsxy0(*(u32 *)&s->v[3]);
                        gte_nclip();
                        gte_stopz(&s->d1);

                        if (s->d0 < 0 && s->d1 > 0) {
                            continue;
                        }

                        {
                            s32 x1, mx;
                            x0 = s->v[0].vx;
                            x1 = LHW(&s->v[1].vx);
                            if (x1 < x0) {
                                x1 = x0;
                                x0 = s->v[1].vx;
                            }

                            x2 = s->v[2].vx;
                            x3 = LHW(&s->v[3].vx);
                            if (x3 < x2) {
                                x3 = x2;
                                x2 = s->v[3].vx;
                            }

                            mx = x3;
                            if (mx < x1) mx = x1;
                            mn = x2;
                            if (x0 < mn) mn = x0;
                            if (mx < 0 || mn > CULL_X_BOUND) {
                                continue;
                            }
                        }

                        {
                            s32 x1, mx;
                            x0 = s->v[0].vy;
                            x1 = LHW(&s->v[1].vy);
                            if (x1 < x0) {
                                x1 = x0;
                                x0 = s->v[1].vy;
                            }

                            x2 = s->v[2].vy;
                            x3 = LHW(&s->v[3].vy);
                            if (x3 < x2) {
                                x3 = x2;
                                x2 = s->v[3].vy;
                            }

                            mx = x3;
                            if (mx < x1) mx = x1;
                            mn = x2;
                            if (x0 < mn) mn = x0;
                            if (mx < 0 || mn > 0x100) {
                                continue;
                            }
                        }

                        s->ci = D_800EC060_roomGrid.colourIndices[(s->w * (y * 2 + r) + x * 2 + c) * 2 + 1];

                        if ((s->cell >> 1) & 1) {
                            *(u32 *)&s->uv[0] = D_800AF100_gridNearUVs1[((s->cell >> 7) & 0xF) * 2];
                            *(u32 *)&s->uv[2] = D_800AF100_gridNearUVs1[((s->cell >> 7) & 0xF) * 2 + 1];
                            { s32 t; t = (s->tex % 4) << 6 | (s->tex / 4) << 14;
                            t |= t << 16;
                            *(u32 *)&s->uv[0] += t;
                            *(u32 *)&s->uv[2] += t; }
                            Gfx_EmitDepthCuedGT4_80044F14(3);
                        } else {
                            Gfx_EmitDepthCuedG4_80045C04();
                        }
                    }
                }
                break;
            case 1:
                s->v[0].vx = s->x;
                s->v[0].vz = s->z;
                s->v[1].vx = s->v[0].vx + 0x200;
                s->v[1].vz = s->v[0].vz;
                s->v[2].vx = s->v[1].vx + 0x200;
                s->v[2].vz = s->v[0].vz;
                k = ((s->w + 1) << 1) * y + x * 2;
                s->v[0].vy = D_800EC060_roomGrid.heights[k];
                s->v[1].vy = D_800EC060_roomGrid.heights[k + 1];
                s->v[2].vy = D_800EC060_roomGrid.heights[k + 2];
                gte_ldv3(&s->v[0], &s->v[1], &s->v[2]);
                RELOAD_VIEW_MTX();
                gte_rtpt();
                k = k + (s->w + 1);
                s->v[0].vz += 0x200;
                s->v[1].vz += 0x200;
                s->v[2].vz += 0x200;
                s->v[0].vy = D_800EC060_roomGrid.heights[k];
                s->v[1].vy = D_800EC060_roomGrid.heights[k + 1];
                s->v[2].vy = D_800EC060_roomGrid.heights[k + 2];
                gte_stsxy3(&s->p[0], &s->p[1], &s->p[2]);
                gte_stsz3(&s->p[0].vz, &s->p[1].vz, &s->p[2].vz);
                gte_ldv3(&s->v[0], &s->v[1], &s->v[2]);
                RELOAD_VIEW_MTX();
                gte_rtpt();
                k = k + (s->w + 1);
                s->v[0].vz += 0x200;
                s->v[1].vz += 0x200;
                s->v[2].vz += 0x200;
                s->v[0].vy = D_800EC060_roomGrid.heights[k];
                s->v[1].vy = D_800EC060_roomGrid.heights[k + 1];
                s->v[2].vy = D_800EC060_roomGrid.heights[k + 2];
                gte_stsxy3(&s->p[3], &s->p[4], &s->p[5]);
                gte_stsz3(&s->p[3].vz, &s->p[4].vz, &s->p[5].vz);
                gte_ldv3(&s->v[0], &s->v[1], &s->v[2]);
                RELOAD_VIEW_MTX();
                gte_rtpt();
                gte_stsxy3(&s->p[6], &s->p[7], &s->p[8]);
                gte_stsz3(&s->p[6].vz, &s->p[7].vz, &s->p[8].vz);

                for (r = 1; r >= 0; r--) {
                    for (c = 1; c >= 0; c--) {
                        s->cell = D_800EC060_roomGrid.cells[s->w * (y * 2 + r) + x * 2 + c];
                        if (!(s->cell & 1)) {
                            continue;
                        }

                        s->tex = (s->cell >> 3) & 0xF;
                        k = r * 3 + c;
                        s->clut = (s->tex + 0xF0) << 6 | 0x37;

                        switch ((s->cell >> 2) & 1) {
                        case 0:
                            s->v[0] = s->p[k];
                            s->v[1] = s->p[k + 3];
                            s->v[2] = s->p[k + 1];
                            s->v[3] = s->p[k + 4];
                            break;
                        case 1:
                            s->v[0] = s->p[k + 3];
                            s->v[1] = s->p[k + 4];
                            s->v[2] = s->p[k];
                            s->v[3] = s->p[k + 1];
                            break;
                        }

                        gte_ldsxy3_s8(&s->v[0]);
                        gte_nclip();
                        gte_stopz(&s->d0);
                        gte_ldsxy0(*(u32 *)&s->v[3]);
                        gte_nclip();
                        gte_stopz(&s->d1);

                        if (s->d0 < 0 && s->d1 > 0) {
                            continue;
                        }

                        {
                            s32 x1, mx;
                            x0 = s->v[0].vx;
                            x1 = LHW(&s->v[1].vx);
                            if (x1 < x0) {
                                x1 = x0;
                                x0 = s->v[1].vx;
                            }

                            x2 = s->v[2].vx;
                            x3 = LHW(&s->v[3].vx);
                            if (x3 < x2) {
                                x3 = x2;
                                x2 = s->v[3].vx;
                            }

                            mx = x3;
                            if (mx < x1) mx = x1;
                            mn = x2;
                            if (x0 < mn) mn = x0;
                            if (mx < 0 || mn > CULL_X_BOUND) {
                                continue;
                            }
                        }

                        {
                            s32 x1, mx;
                            x0 = s->v[0].vy;
                            x1 = LHW(&s->v[1].vy);
                            if (x1 < x0) {
                                x1 = x0;
                                x0 = s->v[1].vy;
                            }

                            x2 = s->v[2].vy;
                            x3 = LHW(&s->v[3].vy);
                            if (x3 < x2) {
                                x3 = x2;
                                x2 = s->v[3].vy;
                            }

                            mx = x3;
                            if (mx < x1) mx = x1;
                            mn = x2;
                            if (x0 < mn) mn = x0;
                            if (mx < 0 || mn > 0x100) {
                                continue;
                            }
                        }

                        *(u32 *)&s->uv[0] = D_800AF140_gridFarUVs[((s->cell >> 7) & 0xF) * 2];
                        *(u32 *)&s->uv[2] = D_800AF140_gridFarUVs[((s->cell >> 7) & 0xF) * 2 + 1];
                        { s32 t; t = (s->tex % 4) << 6 | (s->tex / 4) << 14;
                        t |= t << 16;
                        *(u32 *)&s->uv[0] += t;
                        *(u32 *)&s->uv[2] += t; }
                        {
                        s32 j = s->w * (y * 2 + r) + x * 2 + c;

                        switch ((s->cell >> 2) & 1) {
                        case 0:
                            s->ci = *(u16 *)&D_800EC060_roomGrid.colourIndices[j * 2];
                            s->ci |= D_800EC060_roomGrid.colourIndices[j * 2 + 1] & 0xFFFF0000;
                            break;
                        case 1: {
                            u32 w0 = D_800EC060_roomGrid.colourIndices[j * 2];
                            u32 w1 = D_800EC060_roomGrid.colourIndices[j * 2 + 1];
                            // rotate the UVs through the spare slot uv[4], stored back after ci
                            s->uv[4] = s->uv[0];
                            s->uv[0] = s->uv[1];
                            s->uv[1] = s->uv[3];
                            s->uv[3] = s->uv[2];
                            s->ci = ((w0 & 0xFF) << 16) | ((w0 & 0xFF00) >> 8) | ((w1 & 0xFF0000) << 8) |
                                    ((w1 >> 16) & 0xFF00);
                            s->uv[2] = s->uv[4];
                            break;
                        }
                        }
                        }

                        if ((s->cell >> 1) & 1) {
                            Gfx_EmitDepthCuedGT4_80044F14(0);
                        } else {
                            Gfx_EmitDepthCuedG4_80045C04();
                        }
                    }
                }
                break;
            }
        }
    }

    // Never runs ((u16)y >> 16 is 0) and combine deletes it, but this second assignment of s
    // stops combine from treating s as the constant 0x1F800000: with s known, combine rewrites
    // s + 0x200 as s | 0x200 and the s16 scratch reads stay lhu/sll/sra instead of lh.
    if ((u16)y >> 16) {
        s = (GridDrawScratch *)x;
        Gfx_EmitDepthCuedGT4_80044F14(PTOI(s32, s));
    }
}

#undef ABS
#undef LHW

#define COLW(i) (((ColourWord *)s)[i].w)
#define COL(i) (*(u32 *)&s->cols[i])
#ifdef APE_NATIVE
#define Q ((QuadGT4 *)((uintptr_t)psx_scratchpad + 0x33C))
#else
#define Q ((QuadGT4 *)0x1F80033C)
#endif
#define PG ((PolyGT4 *)prim)
// volatile s16 read: combine leaves it as lhu + sll/sra instead of folding it into an lh;
// needed for the byte match
#define VH(x) (*(volatile s16 *)&(x))

// The textured counterpart of Gfx_EmitDepthCuedG4_80045C04: emits the ground-grid quad set up in the scratchpad
// (4 vertices, UVs, CLUT/tpage). The signs of the two NCLIP results (d0/d1), masked by `mask`, pick the path:
// both halves -> a GT4 (0x3C) with raw vertex colours; in the fog range it first links a depth-cued G4 (0x3A)
// and then the GT4 as semi-transparent 0x3E with dpcs-cued colours, both in the same OT slot (G4 ahead of the GT4).
// One half only -> that half as a GT3 (0x34). Quads past the d0/d1 limits (5000) go through Model_SubdivGT4_8001DB94.
// Called only by RoomGrid_Draw_80043AAC (also seen in game).
void Gfx_EmitDepthCuedGT4_80044F14(s32 mask) {
    #ifdef APE_NATIVE
    DepthCuedGT4Scratch *s = (DepthCuedGT4Scratch *)(uintptr_t)psx_scratchpad;
    #else
    DepthCuedGT4Scratch *s = (DepthCuedGT4Scratch *)0x1F800000;
    #endif
    s32 m;

    {
        // u8: m = t is then a zero-extension, not a plain copy, so cse keeps t and m apart;
        // needed for the byte match
        u8 t = (s->d0 >> 31) & 2;
        m = t;

        if (s->d1 > 0) {
            m = (t | 1) & mask;
        } else {
            m &= mask;
        }
    }

    switch (m) {
    case 0: {
        u8 *prim = (u8 *)D_800EC414_gamePrim;

        if (mask == 0 || s->d0 - s->d1 < 5000) {
            s32 z0, z1, z2, z3, n;
            u32 a;
            gte_ldsz0_m(&s->v[0].z.w);
            gte_ldsz1_m(&s->v[1].z.w);
            gte_ldsz2_m(&s->v[2].z.w);
            gte_ldsz3_m(&s->v[3].z.w);
            gte_avsz4();
            gte_stotz_m(&s->otz);
            n = s->near << 2;
            gte_ReadSZ4r(z0, z1, z2, z3);
            z0 = (z0 - n) << 2;
            z1 = (z1 - n) << 2;
            z2 = (z2 - n) << 2;
            z3 = (z3 - n) << 2;

            if (z0 < 0) {
                z0 = 0;
            }

            gte_ldszn_r(16, z0);

            if (z1 < 0) {
                z1 = 0;
            }

            gte_ldszn_r(17, z1);

            if (z2 < 0) {
                z2 = 0;
            }

            gte_ldszn_r(18, z2);

            if (z3 < 0) {
                z3 = 0;
            }

            gte_ldszn_r(19, z3);

            if (!((z0 != 0 || z1 != 0 || z2 != 0 || z3 != 0) &&
                (z0 < 0x1001 || z1 < 0x1001 || z2 < 0x1001 || z3 < 0x1001))) {
                s->dc = 0;
            } else {
                s->dc = 1;
            }

            if (s->near < s->otz && s->dc == 0) {
                return;
            }

            {
                s32 t = s->otz;
                if (t >= 0) {
                    if (t < 0xFC0) {
                        a = t;
                    } else {
                        a = 0xFBF;
                    }
                } else {
                    a = 0;
                }
            }

            s->otz = a;

            if (s->dc != 0) {
                FogG4 *f = (FogG4 *)prim;
                u8 *next;
                u16 tp;
                s->code = 0x3E;
                tp = s->tpage;
                s->tpage2 = (tp & 0xFF9F) | 0x20;
                gte_ldRGB(-1);
                gte_stszn_r(16, a);
                gte_lddp_n(a);
                a = s->v[0].sxy.w;
                gte_dpcs();
                f->xy0 = a;
                gte_strgbn_mm(22, &f->rgb0.w);
                gte_stszn_r(17, a);
                gte_lddp_n(a);
                a = s->v[1].sxy.w;
                gte_dpcs();
                f->len = 9;
                f->mode = _get_mode(0, 1, getTPage(0, 2, 0, 0));
                f->rgb0.b[3] = 0x3A;
                f->xy1 = a;
                gte_strgbn_mm(22, &f->rgb1);
                gte_stszn_r(18, a);
                gte_lddp_n(a);
                a = s->v[2].sxy.w;
                gte_dpcs();
                f->xy2 = a;
                gte_strgbn_mm(22, &f->rgb2);
                gte_stszn_r(19, a);
                gte_lddp_n(a);
                a = s->v[3].sxy.w;
                gte_dpcs();
                f->xy3 = a;
                gte_strgbn_mm(22, &f->rgb3);
                {
                    u32 *o = s->ot + s->otz;
                    a = getaddr24(o);
                    next = prim + sizeof(FogG4);
                    setaddr24(o, PTOI(u32, next)<< 8);
                    a = (a >> 8) | 0x0C000000;
                    *(u32 *)next = a;
                }

                addPrim24(s->ot + s->otz, prim);
                prim = next;
            } else {
                u16 tp = s->tpage;
                s->code = 0x3C;
                s->tpage2 = tp;
                {
                    u32 *o = s->ot + s->otz;
                    a = getaddr24(o);
                    setaddr24(o, PTOI(u32, prim)<< 8);
                    a = (a >> 8) | 0x0C000000;
                    *(u32 *)prim = a;
                }
            }

            {
                u32 x0 = s->v[0].sxy.w;
                u32 x1 = s->v[1].sxy.w;
                u32 x2 = s->v[2].sxy.w;
                u32 x3 = s->v[3].sxy.w;
                PG->xy0 = x0;
                PG->xy1 = x1;
                PG->xy2 = x2;
                PG->xy3 = x3;
            }

            if (s->dc != 0) {
                u32 z;
                u32 i;
                i = s->ci[0];
                gte_stszn_r(16, z);
                gte_ldrgb_m(&COL(i));
                gte_lddp_n(z);
                gte_dpcs();
                i = s->ci[1];
                gte_strgbn_mm(22, &PG->r0);
                gte_stszn_r(17, z);
                gte_ldrgb_m(&COL(i));
                gte_lddp_n(z);
                gte_dpcs();
                i = s->ci[2];
                gte_strgbn_mm(22, &PG->rgb1);
                gte_stszn_r(18, z);
                gte_ldrgb_m(&COL(i));
                gte_lddp_n(z);
                gte_dpcs();
                i = s->ci[3];
                gte_strgbn_mm(22, &PG->rgb2);
                gte_stszn_r(19, z);
                gte_ldrgb_m(&COL(i));
                gte_lddp_n(z);
                gte_dpcs();
                gte_strgbn_mm(22, &PG->rgb3);
                // the original assembler left the jump's delay slot empty here; the fence
                // stops gas filling it, needed for the byte match
                gas_fence();
            } else {
                u32 i0, i1;
                i0 = s->ci[0];
                i1 = s->ci[1];
                a = COL(i0);
                i0 = COL(i1);
                *(u32 *)&PG->r0 = a;
                PG->rgb1 = i0;
                i0 = s->ci[2];
                i1 = s->ci[3];
                a = COL(i0);
                i0 = COL(i1);
                PG->rgb2 = a;
                PG->rgb3 = i0;
            }

            PG->uvc0 = s->uv[0] | (s->clut << 16);
            PG->uvt1 = s->uv[1] | (s->tpage2 << 16);
            PG->uv2 = s->uv[2];
            PG->uv3 = s->uv[3];
            PG->code = s->code;
            prim += sizeof(POLY_GT4);
            D_800EC414_gamePrim = prim;
            return;
        } else {
            #ifdef APE_NATIVE
            QuadGT4 *q = (QuadGT4 *)((uintptr_t)psx_scratchpad + 0x33C);
            #else
            QuadGT4 *q = (QuadGT4 *)0x1F80033C;
            #endif
            s32 idx;
            s32 lvl;
            u8 *p;
            {
                s32 z0, z1, z2, z3, m, n;
                z0 = s->v[0].z.f.z;
                ld_svzyx_m((ZTrip *)&s->v[1].z, z1, z2, z3);

                if (z1 < z0) {
                    m = z0;
                } else {
                    m = z1;
                }

                if (z2 < m) {
                    n = m;
                } else {
                    n = z2;
                }

                m = n;

                if (z3 < n) {
                    idx = m >> 2;
                } else {
                    idx = z3 >> 2;
                }
            }

            p = prim;
            lvl = 1;
            {
                u32 i0 = s->ci[0];
                u32 w0 = s->v[0].sxy.w;
                u32 w1 = s->v[0].z.w;
                u32 w2 = s->v[1].sxy.w;
                u32 w3 = s->v[1].z.w;
                u32 w4 = s->v[2].sxy.w;
                u32 w5 = s->v[2].z.w;
                u32 w6 = s->v[3].sxy.w;
                u32 w7 = s->v[3].z.w;
                q->v[0].sxy.w = w0;
                q->v[0].z.w = w1;
                q->v[1].sxy.w = w2;
                q->v[1].z.w = w3;
                q->v[2].sxy.w = w4;
                q->v[2].z.w = w5;
                q->v[3].sxy.w = w6;
                q->v[3].z.w = w7;
                {
                    u8 i1 = s->ci[1];
                    u8 i2 = s->ci[2];
                    u8 i3 = s->ci[3];
                    u32 cl = s->clut;
                    u32 k0 = COL(i0);
                    u32 k1 = COL(i1);
                    u32 k2 = COL(i2);
                    u32 u0 = s->uv[0];
                    u32 k3 = COL(i3);
                    q->col[0] = k0;
                    q->t0 = u0 | (cl << 16);
                    q->col[1] = k1;
                    q->col[2] = k2;
                    q->col[3] = k3;
                }
            }

            q->t1 = s->uv[1] | (s->tpage << 16);
            q->code = GPU_CODE_POLY_GT4;
            s->depth = lvl;
            {
                u32 *o = s->ot + idx;
                q->t23 = s->uv[2] | (s->uv[3] << 16);
                D_800EC414_gamePrim = Model_SubdivGT4_8001DB94(o, p, (struct SubdivQuadGT4 *)q, lvl);
            }

            return;
        }
    }
    case 1: {
        u8 *prim = (u8 *)D_800EC414_gamePrim;

        if (s->d0 < 5000) {
            s32 idx;
            {
                s32 z0, z1, z2;
                s32 mx;
                ld_svzyx_m((ZTrip *)&s->v[0].z, z0, z1, z2);

                if (z1 < z0) {
                    mx = z0;
                } else {
                    mx = z1;
                }

                if (z2 < mx) {
                    idx = mx >> 2;
                } else {
                    idx = z2 >> 2;
                }
            }

            {
                u32 x0 = s->v[0].sxy.w;
                u32 x1 = s->v[1].sxy.w;
                u32 x2 = s->v[2].sxy.w;
                PG->xy0 = x0;
                PG->xy1 = x1;
                PG->xy2 = x2;
            }

            {
                u32 tt = getaddr24(s->ot + idx);
                setaddr24(s->ot + idx, PTOI(u32, prim)<< 8);
                setaddr24(prim, tt);
            }

            {
                u32 c0 = COL(s->ci[0]);
                u32 c1 = COL(s->ci[1]);
                u32 c2 = COL(s->ci[2]);
                *(u32 *)&PG->r0 = c0;
                PG->rgb1 = c1;
                PG->rgb2 = c2;
            }

            PG->uvc0 = s->uv[0] | (s->clut << 16);
            PG->uvt1 = s->uv[1] | (s->tpage << 16);
            {
                u16 u = s->uv[2];
                PG->len = 9;
                PG->code = GPU_CODE_POLY_GT3;
                PG->uv2 = u;
            }

            prim += sizeof(POLY_GT3);
            D_800EC414_gamePrim = prim;
            return;
        } else {
            #ifdef APE_NATIVE
            QuadGT4 *q = (QuadGT4 *)((uintptr_t)psx_scratchpad + 0x33C);
            #else
            QuadGT4 *q = (QuadGT4 *)0x1F80033C;
            #endif
            s32 idx;
            s32 lvl;
            s32 za, zb, xa, xb, ya, yb, sx, sy, n, qx, qy;
            u32 a, b, c, i0, i1, i2;
            {
                s32 z0, z1, z2;
                ld_svzyx_m((ZTrip *)&s->v[0].z, z0, z1, z2);

                if (z1 < z0) {
                    idx = z0;
                } else {
                    idx = z1;
                }

                idx = (z2 < idx) ? idx >> 2 : z2 >> 2;
            }

            {
                a = s->v[0].sxy.w;
                c = s->v[2].sxy.w;
                b = s->v[1].sxy.w;
                q->v[0].sxy.w = a;
                i2 = s->ci[1];
                q->v[2].sxy.w = c;
                a = s->v[0].z.w;
                c = s->v[2].z.w;
                q->v[3].sxy.w = b;
                // scalar store: the COLW load below does not depend on it (scheduling priority)
                *&q->col[0] = COL(s->ci[0]);
                za = VH(s->v[0].z.f.z);
                i1 = COLW(i2);
                i0 = COL(s->ci[2]);
                // stored before the z words: the later q->col[3] read is not forwarded by cse, and
                // reload turns it into a copy of i1 (the target's move + in-place and)
                q->col[3] = i1;
                q->v[0].z.w = a;
                q->v[2].z.w = c;
                b = s->v[1].z.w;
                q->v[3].z.w = b;
                q->col[2] = i0;
                q->col[1] = ((q->col[0] & 0xFEFEFEFE) >> 1) + ((q->col[3] & 0xFEFEFEFE) >> 1);
                zb = VH(s->v[1].z.f.z);
            }

            if (za < 0xA4) {
                za = 0xA4;
            }

            if (zb < 0xA4) {
                zb = 0xA4;
            }

            xa = VH(s->v[0].sxy.d.x);
            sx = xa * za;
            xb = VH(s->v[1].sxy.d.x);
            sy = xb * zb;
            ya = VH(s->v[0].sxy.d.y);
            {
                s32 t = ya * za;
                yb = VH(s->v[1].sxy.d.y);
                sx += sy;
                sy = t + yb * zb;
            }

            if (xb < xa) {
                sy += za + zb;
            }

            if (ya < yb) {
                sx += za + zb;
            }

            n = za + zb;
            // quotients in their own variables: sx/sy die at the divides, which ranks sx above q
            qx = sx / n;
            {
                u8 *p = prim;
                qy = sy / n;
                lvl = 1;
                q->v[1].z.f.z = n / 2;
                q->code = GPU_CODE_POLY_GT4;
                s->depth = lvl;
                {
                    u32 *o = s->ot + idx;
                    q->t0 = (s->clut << 16) | s->uv[0];
                    q->t1 = (s->tpage << 16) | (((s->uv[0] & 0xFEFE) >> 1) + ((s->uv[1] & 0xFEFE) >> 1));
                    q->t23 = (s->uv[1] << 16) | s->uv[2];
                    q->v[1].sxy.d.x = qx;
                    q->v[1].sxy.d.y = qy;
                    D_800EC414_gamePrim = Model_SubdivGT4_8001DB94(o, p, (struct SubdivQuadGT4 *)q, lvl);
                }
            }

            return;
        }
    }
    case 2: {
        u8 *prim = (u8 *)D_800EC414_gamePrim;

        if (s->d1 < -5000) {
            s32 idx;
            {
                s32 z0, z1, z2;
                s32 mx;
                ld_svzyx_m((ZTrip *)&s->v[1].z, z0, z1, z2);

                if (z1 < z0) {
                    mx = z0;
                } else {
                    mx = z1;
                }

                if (z2 < mx) {
                    idx = mx >> 2;
                } else {
                    idx = z2 >> 2;
                }
            }

            {
                u32 x0 = s->v[1].sxy.w;
                u32 x1 = s->v[2].sxy.w;
                u32 x2 = s->v[3].sxy.w;
                PG->xy0 = x0;
                PG->xy1 = x1;
                PG->xy2 = x2;
            }

            {
                u32 tt = getaddr24(s->ot + idx);
                setaddr24(s->ot + idx, PTOI(u32, prim)<< 8);
                setaddr24(prim, tt);
            }

            {
                u32 c0 = COL(s->ci[1]);
                u32 c1 = COL(s->ci[2]);
                u32 c2 = COL(s->ci[3]);
                *(u32 *)&PG->r0 = c0;
                PG->rgb1 = c1;
                PG->rgb2 = c2;
            }

            PG->uvc0 = s->uv[1] | (s->clut << 16);
            PG->uvt1 = s->uv[2] | (s->tpage << 16);
            {
                u16 u = s->uv[3];
                PG->len = 9;
                PG->code = GPU_CODE_POLY_GT3;
                PG->uv2 = u;
            }

            prim += sizeof(POLY_GT3);
            D_800EC414_gamePrim = prim;
            return;
        } else {
            #ifdef APE_NATIVE
            QuadGT4 *q = (QuadGT4 *)((uintptr_t)psx_scratchpad + 0x33C);
            #else
            QuadGT4 *q = (QuadGT4 *)0x1F80033C;
            #endif
            s32 idx;
            s32 lvl;
            s32 za, zb, xa, xb, ya, yb, sx, sy, n, qx, qy;
            {
                s32 z0, z1, z2;
                ld_svzyx_m((ZTrip *)&s->v[1].z, z0, z1, z2);

                if (z1 < z0) {
                    idx = z0;
                } else {
                    idx = z1;
                }

                idx = (z2 < idx) ? idx >> 2 : z2 >> 2;
            }

            {
                u32 a, b, c, i0, i1, i2;
                a = s->v[1].sxy.w;
                c = s->v[2].sxy.w;
                b = s->v[3].sxy.w;
                q->v[0].sxy.w = a;
                a = s->v[1].z.w;
                q->v[2].sxy.w = c;
                q->v[3].sxy.w = b;
                // scalar store: the COLW load below does not depend on it (scheduling priority)
                *&q->col[0] = COL(s->ci[1]);
                c = s->v[2].z.w;
                b = s->v[3].z.w;
                za = VH(s->v[1].z.f.z);
                i0 = COLW(s->ci[2]);
                i2 = s->ci[3];
                i1 = COL(i2);
                q->col[2] = i0;
                q->v[0].z.w = a;
                zb = VH(s->v[3].z.f.z);
                q->col[3] = i1;
                q->col[1] = ((q->col[0] & 0xFEFEFEFE) >> 1) + ((q->col[3] & 0xFEFEFEFE) >> 1);
                q->v[2].z.w = c;
                q->v[3].z.w = b;
            }

            if (za < 0xA4) {
                za = 0xA4;
            }

            if (zb < 0xA4) {
                zb = 0xA4;
            }

            xa = VH(s->v[1].sxy.d.x);
            sx = xa * za;
            xb = VH(s->v[3].sxy.d.x);
            sy = xb * zb;
            ya = VH(s->v[1].sxy.d.y);
            {
                s32 t = ya * za;
                yb = VH(s->v[3].sxy.d.y);
                sx += sy;
                sy = t + yb * zb;
            }

            if (xb < xa) {
                sy += za + zb;
            }

            if (ya < yb) {
                sx += za + zb;
            }

            // (u16)za >> 16 is 0 (combine folds it); the extra za reference lifts za above q in
            // global-alloc priority, so za gets t3 and q t4
            n = za + zb + ((u16)za >> 16);
            // quotients in their own variables: sx/sy die at the divides, which ranks sx above q
            qx = sx / n;
            {
                u8 *p = prim;
                qy = sy / n;
                lvl = 1;
                q->v[1].z.f.z = n / 2;
                q->code = GPU_CODE_POLY_GT4;
                s->depth = lvl;
                {
                    u32 *o = s->ot + idx;
                    q->t0 = (s->clut << 16) | s->uv[1];
                    q->t1 = (s->tpage << 16) | (((s->uv[1] & 0xFEFE) >> 1) + ((s->uv[3] & 0xFEFE) >> 1));
                    q->t23 = (s->uv[3] << 16) | s->uv[2];
                    q->v[1].sxy.d.x = qx;
                    q->v[1].sxy.d.y = qy;
                    D_800EC414_gamePrim = Model_SubdivGT4_8001DB94(o, p, (struct SubdivQuadGT4 *)q, lvl);
                }
            }

            return;
        }
    }
    }

    // Never runs ((u16)mask >> 16 is 0) and is deleted, but the second assignment of s keeps s
    // from being treated as the constant 0x1F800000 (same trick as RoomGrid_Draw_80043AAC): with s known
    // the s16 scratch reads stay lhu/sll/sra and the colour addresses flip their addu operands.
    if ((u16)mask >> 16) {
        s = (DepthCuedGT4Scratch *)mask;
        Model_SubdivGT4_8001DB94((u32 *)s, 0, 0, 0);
    }
}

#undef COLW
#undef COL
#undef Q
#undef PG
#undef VH

// ---- Depth-cued G4 and the area mask -------------------------------------

// A projected vertex: screen xy and a halfword depth.
typedef struct {
    s32 sxy;
    s16 z;
    s16 pad;
} ProjVertS16;

// The scratchpad (0x1F800000) as Gfx_EmitDepthCuedG4_80045C04 uses it.
typedef struct {
    CVECTOR cols[0x80];
    ProjVertS16 v[4];
    u8 pad220[0x88];
    s32 n0;
    s32 n1;
    s32 z;
    u8 ci[4];
} DepthCuedG4Scratch;

// A POLY_G4 packet.
typedef struct {
    u8 tag[3], len;
    u8 r0, g0, b0, code;
    s32 xy0;
    u32 c1;
    s32 xy1;
    u32 c2;
    s32 xy2;
    u32 c3;
    s32 xy3;
} PolyG4;

// gte_lddp_n (include/gte_extra.h): IR0 load after the lwc2 $6 of gte_ldrgb3 -- the original's assembler put a
// hazard nop between the two when nothing was scheduled there
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) >= (hi) + 1 ? (hi) : (x)))

// emits a POLY_G4 (or a POLY_G3 when one half is back-facing, NCLIP) from 4 scratchpad screen vertices, vertex colours from the scratchpad colour array (CVECTOR cols[], indexed by ci[]), depth-cued (DPCT) by D_800EC060_roomGrid +0x24/+0x28; called 3 times from RoomGrid_Draw_80043AAC
void Gfx_EmitDepthCuedG4_80045C04(void) {
    #ifdef APE_NATIVE
    DepthCuedG4Scratch *s = (DepthCuedG4Scratch *)(uintptr_t)psx_scratchpad;
    #else
    DepthCuedG4Scratch *s = (DepthCuedG4Scratch *)0x1F800000;
    #endif
    s32 k;

    gte_ldsxy3_n(s->v[0].sxy, s->v[1].sxy, s->v[2].sxy);
    gte_nclip();
    gte_stopz(&s->n0);
    gte_ldsxy0(s->v[3].sxy);
    gte_nclip();
    gte_stopz(&s->n1);
    k = ((s->n0 >> 31) & 2) | (s->n1 > 0);
    switch (k) {
    case 0:
        s->z = MAX(s->v[0].z, s->v[1].z);
        s->z = MAX(s->z, s->v[2].z);
        s->z = s->z > s->v[3].z ? s->z >> 2 : s->v[3].z >> 2;
        ((PolyG4 *)D_800EC410_game.prim)->xy0 = s->v[0].sxy;
        ((PolyG4 *)D_800EC410_game.prim)->xy1 = s->v[1].sxy;
        ((PolyG4 *)D_800EC410_game.prim)->xy2 = s->v[2].sxy;
        ((PolyG4 *)D_800EC410_game.prim)->xy3 = s->v[3].sxy;
        s->z = CLAMP(s->z, 0, 0xFFF);
        { u32 *o = D_800EC410_game.db[D_800EC410_game.bufIdx].ot; addPrim24m(&o[s->z], D_800EC410_game.prim); }
        s->z = ((s->z - D_800EC060_roomGrid.fogStart) * D_800EC060_roomGrid.fogScale) >> 12;
        s->z = CLAMP(s->z, 0, 0x1000);
        gte_ldrgb3(&s->cols[s->ci[0]], &s->cols[s->ci[1]], &s->cols[s->ci[2]]);
        gte_lddp_n(s->z);
        gte_dpct();
        gte_strgb3(&((PolyG4 *)D_800EC410_game.prim)->r0, &((PolyG4 *)D_800EC410_game.prim)->c1, &((PolyG4 *)D_800EC410_game.prim)->c2);
        gte_ldrgb(&s->cols[s->ci[3]]);
        gte_dpcs();
        gte_strgb(&((PolyG4 *)D_800EC410_game.prim)->c3);
        ((PolyG4 *)D_800EC410_game.prim)->len = 8;
        ((PolyG4 *)D_800EC410_game.prim)->code = GPU_CODE_POLY_G4;
        D_800EC410_game.prim = (PolyG4 *)D_800EC410_game.prim + 1;
        return;
    case 1:
        s->z = MAX(s->v[0].z, s->v[1].z);
        s->z = s->z > s->v[2].z ? s->z >> 2 : s->v[2].z >> 2;
        ((PolyG4 *)D_800EC410_game.prim)->xy0 = s->v[0].sxy;
        ((PolyG4 *)D_800EC410_game.prim)->xy1 = s->v[1].sxy;
        ((PolyG4 *)D_800EC410_game.prim)->xy2 = s->v[2].sxy;
        s->z = CLAMP(s->z, 0, 0xFFF);
        { u32 *o = D_800EC410_game.db[D_800EC410_game.bufIdx].ot; addPrim24m(&o[s->z], D_800EC410_game.prim); }
        s->z = ((s->z - D_800EC060_roomGrid.fogStart) * D_800EC060_roomGrid.fogScale) >> 12;
        s->z = CLAMP(s->z, 0, 0x1000);
        gte_ldrgb3(&s->cols[s->ci[0]], &s->cols[s->ci[1]], &s->cols[s->ci[2]]);
        gte_lddp_n(s->z);
        gte_dpct();
        gte_strgb3(&((PolyG4 *)D_800EC410_game.prim)->r0, &((PolyG4 *)D_800EC410_game.prim)->c1, &((PolyG4 *)D_800EC410_game.prim)->c2);
        ((PolyG4 *)D_800EC410_game.prim)->len = 6;
        ((PolyG4 *)D_800EC410_game.prim)->code = GPU_CODE_POLY_G3;
        D_800EC410_game.prim = (POLY_G3 *)D_800EC410_game.prim + 1;
        return;

    case 2:
        s->z = MAX(s->v[1].z, s->v[2].z);
        s->z = s->z > s->v[3].z ? s->z >> 2 : s->v[3].z >> 2;
        ((PolyG4 *)D_800EC410_game.prim)->xy0 = s->v[1].sxy;
        ((PolyG4 *)D_800EC410_game.prim)->xy1 = s->v[2].sxy;
        ((PolyG4 *)D_800EC410_game.prim)->xy2 = s->v[3].sxy;
        s->z = CLAMP(s->z, 0, 0xFFF);
        { u32 *o = D_800EC410_game.db[D_800EC410_game.bufIdx].ot; { u32 _t = getaddr24(&o[s->z]); setaddr24m(&o[s->z], PTOI(u32, D_800EC410_game.prim)<< 8); setaddr24(D_800EC410_game.prim, _t); } }
        gte_ldrgb3(&s->cols[s->ci[1]], &s->cols[s->ci[2]], &s->cols[s->ci[3]]);
        s->z = ((s->z - D_800EC060_roomGrid.fogStart) * D_800EC060_roomGrid.fogScale) >> 12;
        s->z = CLAMP(s->z, 0, 0x1000);
        gte_lddp(s->z);
        gte_dpct();
        gte_strgb3(&((PolyG4 *)D_800EC410_game.prim)->r0, &((PolyG4 *)D_800EC410_game.prim)->c1, &((PolyG4 *)D_800EC410_game.prim)->c2);
        ((PolyG4 *)D_800EC410_game.prim)->len = 6;
        ((PolyG4 *)D_800EC410_game.prim)->code = GPU_CODE_POLY_G3;
        D_800EC410_game.prim = (POLY_G3 *)D_800EC410_game.prim + 1;
        return;

    }
}

#undef MAX
#undef CLAMP

s32 Room_AreaMaskAt_8004628C(s32 x, s32 y, s32 z, s32 defaultAll) {
    s32 i;
    s32 result;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 count;
    AreaBox *p;

    result = 0;
    count = D_800B4DF0_areaBoxes.count;
    p = D_800B4DF0_areaBoxes.items;

    for (i = 0; i < count; i++) {
        dx = p->x - x;
        dy = p->y - y;
        dz = p->z - z;

        if (dx < 0) {
            dx = -dx;
        }

        if (dy < 0) {
            // dy takes -dx here (in the original code, byte-identical)
            dy = -dx;
        }

        if (dz < 0) {
            dz = -dz;
        }

        if (dx < p->sx && dy < p->sy && dz < p->sz) {
            result |= p->flags;
        }

        p++;
    }

    if (result == 0) {
        result = 0xFFFF;

        if (defaultAll == 0) {
            result = 0x8000;
        }
    }

    return result;
}
