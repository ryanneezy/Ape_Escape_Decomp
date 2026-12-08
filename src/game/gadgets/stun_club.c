// stun_club.c: the Stun Club gadget (the right-stick spin stretches the club; its two tip points
// feed the trail), 0x8009A8E0-0x8009AE38, StunClub_Update, Unused_StunClubUpdate_8009AB08 and StunClub_DrawModel. One
// of the developers' original files, recovered from the link layout: nop padding closes the text on
// both sides (1 word after Radar_DrawGadgetModel, 2 before Slingshot_UpdateGadget at 0x8009AE40); no
// data of its own.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_RotTransSV
#include "ctx.h"
#include "game.h"
#include "gadget.h"
#include "sound.h"
#include "roommodel.h"
#include "libc.h"
#include "libgte.h"
#include "player.h"
#include "pad.h"

// Declared as taking v0 as void * and flag as SVECTOR * (Sony's declaration in libgte.h: void RotTransSV(SVECTOR *v0,
// SVECTOR *v1, s32 *flag)): the shipped code in this file needs it.
extern void RotTransSV(void *, SVECTOR *, SVECTOR *);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
#ifndef APE_NATIVE
extern s16 D_800E5594_padRightSpin;
#endif

void StunClub_Update_8009A8E0(void) {
    SVECTOR sv;
    SVECTOR *pv;
    Gadgets *f;
    s32 v;
    s32 z;
    s32 k;

    if (D_800EC410_game.freezeFlags & FREEZE_PLAYER) {
        StunClub_DrawModel_8009ACD4(&D_800E9F00_gadgetBoneMat, &D_800F49D0_gadgetPoseMat, D_800F51E0_gadgets.u.stunClub.stretch + 0x800);
        return;
    }

    v = D_800EC2FE_playerState;
    if (v < 0x8C) {
        if (v >= 0x8A && D_800F51E0_gadgets.u.stunClub.stretch < 0x2000) {
            D_800F51E0_gadgets.u.stunClub.accel = -0x40;
            D_800F51E0_gadgets.u.stunClub.stretchSpeed += abs(D_800E5594_padRightSpin) * 4;
        }
    }

    D_800F51E0_gadgets.u.stunClub.stretch += D_800F51E0_gadgets.u.stunClub.stretchSpeed;
    D_800F51E0_gadgets.u.stunClub.stretchSpeed += D_800F51E0_gadgets.u.stunClub.accel;

    if (D_800F51E0_gadgets.u.stunClub.stretch < 0) {
        D_800F51E0_gadgets.u.stunClub.stretch = 0;
        D_800F51E0_gadgets.u.stunClub.stretchSpeed = 0;
        D_800F51E0_gadgets.u.stunClub.accel = 0;
    }

    k = D_800F51E0_gadgets.u.stunClub.spinHold;
    if (k > 0) {
        if (k > 5) {
            k = 5;
        }

        D_800F51E0_gadgets.u.stunClub.spinHold = k - 1;
    }

    f = &D_800F51E0_gadgets;
    z = f->u.stunClub.stretch;
    if (z > 0x800) {
        z = 0x800;
    }

    StunClub_DrawModel_8009ACD4(&D_800E9F00_gadgetBoneMat, &D_800F49D0_gadgetPoseMat, z + 0x800);
    SetRotMatrix(&f->u.stunClub.mat);
    SetTransMatrix(&f->u.stunClub.mat);
    RotTransSV(&D_800EC120_gadgetModels[9].verts[8], &f->u.stunClub.outer, pv = &sv);
    RotTransSV(&D_800EC120_gadgetModels[9].verts[9], &f->u.stunClub.inner, pv);
    v = D_800EC2FE_playerState;
    // goto end: keeps the two state tests separate; as one if (v < 0x8E && v >= 0x8A) / else, combine folds
    // them into a single range check. Needed for the byte match
    if (v < 0x8E) {
        if (v >= 0x8A) {
            if (f->u.stunClub.voice == -1) {
                f->u.stunClub.voice = Sound_PlayLooped_800879B8(0, SE_STUN_CLUB);
            }

            Trail_Push_8001F8D0();
            goto end;
        }
    }

    if (D_800F51E0_gadgets.u.stunClub.voice != -1) {
        Sound_StopSE_80088144(SE_STUN_CLUB, D_800F51E0_gadgets.u.stunClub.voice);
        D_800F51E0_gadgets.u.stunClub.voice = -1;
    }
end:
    Trail_Draw_8001F974();
}

// Nothing calls it (no jal and no pointer to it in any image): StunClub_Update's stretch integration and model draw
// with stretch clamped to 0x960 and passed unclamped to the draw, the tip points, and none of the loop SE or trail
// pushes.
void Unused_StunClubUpdate_8009AB08(void) {
    SVECTOR sv;
    SVECTOR *pv;
    Gadgets *f;
    s32 v;
    s32 k;

    if (D_800EC410_game.freezeFlags & FREEZE_PLAYER) {
        StunClub_DrawModel_8009ACD4(&D_800E9F00_gadgetBoneMat, &D_800F49D0_gadgetPoseMat, D_800F51E0_gadgets.u.stunClub.stretch + 0x800);
        return;
    }

    v = D_800EC2FE_playerState;
    if (v < 0x8C) {
        if (v >= 0x8A && D_800F51E0_gadgets.u.stunClub.stretch < 0x2000) {
            D_800F51E0_gadgets.u.stunClub.accel = -0x40;
            D_800F51E0_gadgets.u.stunClub.stretchSpeed += abs(D_800E5594_padRightSpin) * 4;
        }
    }

    D_800F51E0_gadgets.u.stunClub.stretch += D_800F51E0_gadgets.u.stunClub.stretchSpeed;
    D_800F51E0_gadgets.u.stunClub.stretchSpeed += D_800F51E0_gadgets.u.stunClub.accel;

    if (D_800F51E0_gadgets.u.stunClub.stretch < 0) {
        D_800F51E0_gadgets.u.stunClub.stretch = 0;
        D_800F51E0_gadgets.u.stunClub.stretchSpeed = 0;
        D_800F51E0_gadgets.u.stunClub.accel = 0;
    } else if (D_800F51E0_gadgets.u.stunClub.stretch > 0x960) {
        D_800F51E0_gadgets.u.stunClub.stretch = 0x960;
        D_800F51E0_gadgets.u.stunClub.stretchSpeed = 0;
    }

    k = D_800F51E0_gadgets.u.stunClub.spinHold;
    if (k > 0) {
        if (k > 5) {
            k = 5;
        }

        D_800F51E0_gadgets.u.stunClub.spinHold = k - 1;
    }

    StunClub_DrawModel_8009ACD4(&D_800E9F00_gadgetBoneMat, &D_800F49D0_gadgetPoseMat, D_800F51E0_gadgets.u.stunClub.stretch + 0x800);
    f = &D_800F51E0_gadgets;
    SetRotMatrix(&f->u.stunClub.mat);
    SetTransMatrix(&f->u.stunClub.mat);
    RotTransSV(&D_800EC120_gadgetModels[9].verts[8], &f->u.stunClub.outer, pv = &sv);
    RotTransSV(&D_800EC120_gadgetModels[9].verts[9], &f->u.stunClub.inner, pv);
    Trail_Draw_8001F974();
}

void StunClub_DrawModel_8009ACD4(MATRIX *mtx, MATRIX *poseMat, s32 stretch) {
    MATRIX clubMtx;
    u32 *ot;
    GadgetModel *p;
    u32 glow;

    p = D_800EC120_gadgetModels;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    clubMtx.m[0][0] = 0x1000;
    clubMtx.m[0][1] = 0;
    clubMtx.m[0][2] = 0;
    clubMtx.m[1][0] = 0;
    clubMtx.m[1][1] = stretch;
    clubMtx.m[1][2] = 0;
    clubMtx.m[2][0] = 0;
    clubMtx.m[2][1] = 0;
    clubMtx.m[2][2] = 0x1000;
    clubMtx.t[0] = 0x10;
    clubMtx.t[1] = 0x4A;
    clubMtx.t[2] = -8;
    Model_ProjectRigid_800161E0(p, mtx, D_800E7DC0_projVerts);
    Model_Draw_80017CF4(ot, D_800E7DC0_projVerts, (BoundModel *)p);

    if (poseMat != 0) {
        CompMatrix(poseMat, &clubMtx, &D_800F51E0_gadgets.u.stunClub.mat);
    }

    CompMatrix(mtx, &clubMtx, &clubMtx);
    p += 9;
    Model_ProjectRigid_800161E0(p, &clubMtx, D_800E7DC0_projVerts);
    Model_Draw_80017CF4(ot, D_800E7DC0_projVerts, (BoundModel *)p);
    glow = D_800EC410_game.frame & 0x1F;
    if (glow > 0x10) {
        glow = 0x20 - glow;
    }

    Effect_DrawGlowLine_8002022C((SVECTOR *)&D_800E7DC0_projVerts[0x10], (SVECTOR *)&D_800E7DC0_projVerts[0x12], glow + 0x18, 0xFF8080);
}
