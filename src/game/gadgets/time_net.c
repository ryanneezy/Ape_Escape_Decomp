// time_net.c: the Time Net model (bound to the player's bone matrices; TimeNet_Draw bends it by the
// net's lag), 0x80099090-0x80099438, TimeNet_InitModel and TimeNet_Draw. One of the developers' original
// files, recovered from the link layout: nop padding closes the text on both sides (2 words after
// DashHoop_Draw, 2 before RCCar_Spawn at 0x80099440); its rodata (D_800A6910_timeNetHeadOffset, 16-aligned) and bss
// (D_800E0890_timeNetModel) are its own.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_RotTransSV
#include "ctx.h"
#include "gadget.h"
#include "roommodel.h"
#include "matrix.h"
#include "libgte.h"
#include "game.h"

// Declared as taking flag as SVECTOR * (Sony's declaration in libgte.h: void RotTransSV(SVECTOR *v0, SVECTOR *v1, s32
// *flag)): the shipped code in this file needs it.
extern void RotTransSV(SVECTOR *, SVECTOR *, SVECTOR *);

// The Time Net's model (D_800E0890_timeNetModel, 0x100 bytes; Model_Bind_80015AE0).
typedef struct TimeNetModel {
#ifdef APE_NATIVE
    void *model;                        // (SkinnedModel.model)
    void *colours;                      // (SkinnedModel.colours)
    void *prims;                        // (SkinnedModel.prims)
    void *bones;                        // (SkinnedModel.bones)
    void *verts;                        // (SkinnedModel.verts)
    MATRIX *boneMats;                   // (SkinnedModel.boneMats)
    uintptr_t animData;                 // (SkinnedModel.anim)
    u8 pad_rest[0xC8];
#else
    u8 pad0[0x14];
    MATRIX *boneMats;                   // per-bone MATRIX array (D_800E9D20_boneMats)
    u8 pad18[0xE8];
#endif
} TimeNetModel;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
TimeNetModel D_800E0890_timeNetModel;
SVECTOR D_800A6910_timeNetHeadOffset = { 0, 192, 0, 0 };
SVECTOR D_800A6918_timeNetModelRot = { 0, 0, 2048, 0 };
extern s16 D_800F5240_netPosX;

#ifdef APE_NATIVE
void TimeNet_InitModel_80099090(uintptr_t model) {
#else
void TimeNet_InitModel_80099090(s32 model) {
#endif
    Model_Bind_80015AE0((SkinnedModel *)&D_800E0890_timeNetModel, (u8 *)model);
    D_800E0890_timeNetModel.boneMats = D_800E9D20_boneMats;
}

void TimeNet_Draw_800990CC(void) {
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR flag;
    s32 x;
    s32 y;
    s32 z;

    pos = D_800A6910_timeNetHeadOffset;
    SetRotMatrix(&D_800F49D0_gadgetPoseMat);
    SetTransMatrix(&D_800F49D0_gadgetPoseMat);
    RotTransSV(&pos, &pos, &flag);

    x = (D_800F5240_netPosX - pos.vx) << 6;
    if (x < -0x1000) {
        x = -0x1000;
    } else if (x > 0x1000) {
        x = 0x1000;
    }

    D_800F51E0_gadgets.netSwing.vx = x;

    y = (D_800F51E0_gadgets.netPos.vy - pos.vy) << 6;
    y += 0x400;
    if (y < -0x1000) {
        y = -0x1000;
    } else if (y > 0x1000) {
        y = 0x1000;
    }

    D_800F51E0_gadgets.netSwing.vy = y;

    z = (D_800F51E0_gadgets.netPos.vz - pos.vz) << 6;
    if (z < -0x1000) {
        z = -0x1000;
    } else if (z > 0x1000) {
        z = 0x1000;
    }

    D_800F51E0_gadgets.netSwing.vz = z;

    D_800F51E0_gadgets.netPos.vx = pos.vx;
    D_800F51E0_gadgets.netPos.vy = pos.vy;
    D_800F51E0_gadgets.netPos.vz = pos.vz;

    D_800E0890_timeNetModel.boneMats[1] = D_800E9D20_boneMats[15];

    rot = D_800A6918_timeNetModelRot;
    RotMatrixZYX(&rot, &D_800E0890_timeNetModel.boneMats[2]);

    D_800E0890_timeNetModel.boneMats[2].t[0] = 0x18;
    D_800E0890_timeNetModel.boneMats[2].t[1] = 0xB8;
    D_800E0890_timeNetModel.boneMats[2].t[2] = 0;

    CompMatrix(&D_800F49D0_gadgetPoseMat, &D_800E0890_timeNetModel.boneMats[2], &D_800E0890_timeNetModel.boneMats[2]);

    D_800E0890_timeNetModel.boneMats[2].m[0][0] += D_800F51E0_gadgets.netSwing.vx;
    D_800E0890_timeNetModel.boneMats[2].m[1][0] += D_800F51E0_gadgets.netSwing.vy;
    D_800E0890_timeNetModel.boneMats[2].m[2][0] += D_800F51E0_gadgets.netSwing.vz;

    MatrixNormal(&D_800E0890_timeNetModel.boneMats[2], &D_800E0890_timeNetModel.boneMats[2]);
    Matrix_Identity_8004639C(&D_800E0890_timeNetModel.boneMats[3]);

    D_800E0890_timeNetModel.boneMats[3].t[0] = 0x60;
    D_800E0890_timeNetModel.boneMats[3].t[1] = 0;
    D_800E0890_timeNetModel.boneMats[3].t[2] = 0;

    CompMatrix(&D_800E0890_timeNetModel.boneMats[2], &D_800E0890_timeNetModel.boneMats[3], &D_800E0890_timeNetModel.boneMats[3]);

    D_800E0890_timeNetModel.boneMats[3].m[0][0] += D_800F51E0_gadgets.netSwing.vx >> 1;
    D_800E0890_timeNetModel.boneMats[3].m[1][0] += D_800F51E0_gadgets.netSwing.vy >> 1;
    D_800E0890_timeNetModel.boneMats[3].m[2][0] += D_800F51E0_gadgets.netSwing.vz >> 1;

    MatrixNormal(&D_800E0890_timeNetModel.boneMats[3], &D_800E0890_timeNetModel.boneMats[3]);

    CompMatrix(&D_800E7980_viewMatrix, &D_800E0890_timeNetModel.boneMats[2], &D_800E0890_timeNetModel.boneMats[2]);
    CompMatrix(&D_800E7980_viewMatrix, &D_800E0890_timeNetModel.boneMats[3], &D_800E0890_timeNetModel.boneMats[3]);

    Model_ProjectVerts_80016A80((SkinnedModel *)&D_800E0890_timeNetModel);
    Model_Draw_80017CF4(D_800EC418_gameOt, &D_800E7DC0_projVerts, (BoundModel *)&D_800E0890_timeNetModel);
}
