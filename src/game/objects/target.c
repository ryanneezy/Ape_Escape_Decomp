// target.c: the target table (D_800F52B0_targets: 32 position pointers that monkeys and enemies add,
// searched by the Slingshot lock-on), 0x8007CDC0-0x8007D148, Target_Clear .. Target_DrawMarkers in
// address order. One of the developers' original files, recovered from the link layout: nop padding
// closes the text on both sides (3 words after Gadget_SetShown, 2 before DebugMenu_Reset at 0x8007D150);
// no data of its own.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_SetRotMatrix
#define DECLARES_SetTransMatrix
#define DECLARES_RotTransPers
#define DECLARES_D_800E7980_viewMatrix
#include "ctx.h"
#include "game.h"
#include "libgpu.h"
#include "roomobj.h"
#include "libgte.h"
#include "matrix.h"

// Declared as taking m as void * (Sony's declaration in libgte.h: void SetRotMatrix(MATRIX *m)): the shipped code in
// this file needs it.
extern void SetRotMatrix(void *);

// Declared as taking m as void * (Sony's declaration in libgte.h: void SetTransMatrix(MATRIX *m)): the shipped code in
// this file needs it.
extern void SetTransMatrix(void *);

// Declared as returning void and taking v0 as void *, sxy as DVECTOR *, p as DVECTOR * and flag as DVECTOR * (Sony's
// declaration in libgte.h: s32 RotTransPers(SVECTOR *v0, s32 *sxy, s32 *p, s32 *flag)): the shipped code in this file
// needs it.
extern void RotTransPers(void *, DVECTOR *, DVECTOR *, DVECTOR *);

// Declared as `u8 D_800E7980_viewMatrix[]` (roommodel.h declares `MATRIX D_800E7980_viewMatrix`): the shipped code in
// this file needs it.
extern u8 D_800E7980_viewMatrix[];

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
SVECTOR *D_800F52B0_targets[32];

// The marker drawn over each target is libgpu.h's POLY_F3 (a flat triangle), linked with its P_TAG macros.

// One draw buffer seen from its ordering table: ot[1]'s tag, then the rest of the buffer (0x4078 bytes).
typedef struct {
    u32 ot;
    u8 pad4[0x4074];
} OtTagEntry;

void Target_Clear_8007CDC0(void) {
    s32 i;

    i = 0x1F;
    do {
        D_800F52B0_targets[i] = 0;
        i -= 1;
    } while (i >= 0);
}

s32 Target_Add_8007CDE8(void *target) {
    s32 i;

    for (i = 0; i < 32; i++) {
        if (D_800F52B0_targets[i] != 0) {
            continue;
        }

        D_800F52B0_targets[i] = (SVECTOR *)target;
        return i;
    }

    return -1;
}

void Target_Remove_8007CE24(void *target) {
    SVECTOR **p;
    s32 i;

    i = 0;
    p = D_800F52B0_targets;
    do {
        if (*p == (SVECTOR *)target) {
            *p = 0;
        }

        i++;
        p++;
    } while (i < 32);
}

SVECTOR *Target_FindAlongDir_8007CE5C(VECTOR *pos, SVECTOR *ref, s32 limit) {
    SVECTOR v;
    s32 i;
    s32 d;
    s32 best;
    s32 idx;
    SVECTOR **tbl;

    i = 0;
    best = 0x40000000;
    idx = -1;
    tbl = D_800F52B0_targets;
    // goto loop: as a for/do-while loop, loop.c strength-reduces tbl[i] into a walking pointer; needed for the byte match
loop:
    if (tbl[i] != 0) {
        v.vx = tbl[i]->vx - pos->vx;
        v.vy = tbl[i]->vy - pos->vy;
        v.vz = tbl[i]->vz - pos->vz;
        d = VectorNormalSS(&v, &v);
        if (Vec_Length_80046638(v.vx - ref->vx, (v.vy - ref->vy) >> 1, v.vz - ref->vz) < limit && d < best) {
            // do/while(0): shifts register allocation priority (best/idx get s2/s3); needed for the byte match
            do {
                best = d;
            } while (0);

            idx = i;
        }
    }

    i++;
    if (i < 32) goto loop;

    if (idx != -1) {
        return D_800F52B0_targets[idx];
    }

    return 0;
}

void Target_DrawMarkers_8007CFB4(void) {
    DVECTOR scr[2];
    POLY_F3 *poly;
    OtTagEntry *entries;
    s32 i;
    s32 idx;
    s32 x;
    s32 y;

    poly = (POLY_F3 *)D_800EC410_game.prim;
    SetRotMatrix(D_800E7980_viewMatrix);
    SetTransMatrix(D_800E7980_viewMatrix);

    for (i = 0; i < 0x20; i++) {
        if (D_800F52B0_targets[i] != 0) {
            RotTransPers(D_800F52B0_targets[i], &scr[0], &scr[1], &scr[1]);
            setlen(poly, 4);
            poly->code = GPU_CODE_POLY_F3;
            poly->r0 = 0xFF;
            poly->g0 = 0;
            poly->b0 = 0;
            x = scr[0].vx;
            y = scr[0].vy;
            poly->x0 = x;
            poly->y0 = y;
            poly->x1 = x - 8;
            poly->y1 = y - 8;
            poly->x2 = x + 8;
            poly->y2 = y - 8;
            idx = D_800EC410_game.bufIdx;
            entries = (OtTagEntry *)&D_800EC410_game.db[0].ot[1];
            setaddr(poly, getaddr(&entries[idx].ot));
            setaddr(&entries[D_800EC410_game.bufIdx].ot, poly);
            poly++;
        }
    }

    D_800EC414_gamePrim = poly;
}
