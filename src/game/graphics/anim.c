// anim.c: matrices and skeletal animation: rotation and direction matrices, decoding and blending packed
// animation frames, the root translation, bone matrices for a pose, binding a model's data words from its
// header (skinned, wide, rigid, room models) and the light mode, 0x80014770-0x80015F88, Matrix_RotateY ..
// Matrix_Copy in address order. One of the developers' original files, recovered from the link layout
// (nop padding on both sides: 3 words after Sony's ratan2, 2 before Model_CopyNthFace at 0x80015F90, no
// boundary in between; no data on either side, and nothing decides whether the change from Matrix_* to
// Anim_* at 0x80014D90 is a second file). It builds in two parts, because no single assembler setting of
// this build reproduces the whole file: Anim_SampleTable and Anim_SampleEntry need GNU as, and from
// Model_GetRootTrans on the functions need MASPSX (Model_GetRootTrans built alone with 2.7.2 -O2 -G8
// MASPSX and builds the same with 2.8.1). Both parts use 2.8.1 -O2 -G0.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_VectorNormalSS
#include "ctx.h"
#include "game.h"
#include "roommodel.h"
#include "gadget.h"
#include "monkey.h"
#include "matrix.h"
#include "libgte.h"

// Declared as returning void and taking v0 as void * and v1 as void * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalSS(void *, void *);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
MATRIX D_800EC0B0_lightColor;
MATRIX D_800E79A0_lightColorSaved;

// Data other files use too (declared in their headers), defined in the file that owns it.
MATRIX D_800AE920_identityMatrix = { { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } }, { 0 } };
MATRIX D_800E9D20_boneMats[32];
MATRIX D_800F47F0_poseMats[32];
SVECTOR D_800F4BF0_boneAngles[32];

// A monkey as Anim_SampleTable_80014E54 reads it (its one caller, monkey.c, passes the current monkey): the model
// words, then Monkey.animTable at 0x16C.
typedef struct AnimModel {
    SkinnedModel m;
#ifdef APE_NATIVE
    u8 pad60[0x108];
#else
    u8 pad60[0x10C];
#endif
    MonkeyAnim *animTable;  // 0x16C {start, end, ...} per animation id; Anim_SampleEntry_80014F10 takes its entry as an
                            //       argument instead
} AnimModel;

// ---- Matrices ------------------------------------------------------------

void Matrix_RotateY_80014770(s32 angle, MATRIX *out) {
    MATRIX mtx;

    mtx.m[0][0] = rcos(angle);
    mtx.m[0][1] = 0;
    mtx.m[0][2] = -rsin(angle);
    mtx.m[1][0] = 0;
    mtx.m[1][1] = 0x1000;
    mtx.m[1][2] = 0;
    mtx.m[2][0] = rsin(angle);
    mtx.m[2][1] = 0;
    mtx.m[2][2] = rcos(angle);
    MulMatrix(out, &mtx);
}

void Matrix_FromScale_800147F0(unsigned short *in, unsigned short *out) {
    out[0] = in[0];
    out[1] = 0;
    out[2] = 0;
    out[4] = in[1];
    out[3] = 0;
    out[5] = 0;
    out[8] = in[2];
    out[6] = 0;
    out[7] = 0;
}

void Matrix_FromDirXZ_80014824(u16 *dir, u16 *m) {
    u16 temp;
    u16 temp2;

    temp = -dir[2];
    m[8] = temp;
    m[0] = temp;
    m[2] = -dir[0];
    temp2 = dir[0];
    m[4] = 0x1000;
    m[7] = 0;
    m[5] = 0;
    m[3] = 0;
    m[1] = 0;
    m[6] = temp2;
}

void Matrix_FromDir_8001486C(SVECTOR *dir, MATRIX *m) {
    SVECTOR c;
    SVECTOR b;
    SVECTOR a;

    VectorNormalSS(dir, &a);
    a.vx = -a.vx;
    a.vy = -a.vy;
    a.vz = -a.vz;
    if (a.vx == 0 && a.vz == 0) {
        b.vy = 0;
        b.vx = 0;
        b.vz = 0x1000;
    } else {
        b.vz = 0;
        b.vx = 0;
        b.vy = 0x1000;
    }

    c.vx = ((b.vy * a.vz) - (b.vz * a.vy)) / 4096;
    c.vy = ((b.vz * a.vx) - (b.vx * a.vz)) / 4096;
    c.vz = ((b.vx * a.vy) - (b.vy * a.vx)) / 4096;
    VectorNormalSS(&c, &c);
    b.vx = ((a.vy * c.vz) - (a.vz * c.vy)) / 4096;
    b.vy = ((a.vz * c.vx) - (a.vx * c.vz)) / 4096;
    b.vz = ((a.vx * c.vy) - (a.vy * c.vx)) / 4096;
    m->m[0][0] = c.vx;
    m->m[1][0] = c.vy;
    m->m[2][0] = c.vz;
    m->m[0][1] = b.vx;
    m->m[1][1] = b.vy;
    m->m[2][1] = b.vz;
    m->m[0][2] = a.vx;
    m->m[1][2] = a.vy;
    m->m[2][2] = a.vz;
}

// Builds a rotation matrix from a facing direction (Z column, negated) and a Y-axis vector (Y column); mode
// 0 re-derives the facing, mode 1 the Y axis, to keep them perpendicular. Was Matrix_FromDirUp: the Y axis
// points world-DOWN at rest (y grows down) - in game, holding Spike's at (0,-0x1000,0) draws him upside down.
void Matrix_FromDirYAxis_80014AA4(s32 *dir, s32 *up, MATRIX *m, s32 mode) {
    SVECTOR c;
    SVECTOR b;
    SVECTOR a;

    VectorNormalSS(dir, &a);
    VectorNormalSS(up, &b);
    a.vx = -a.vx;
    a.vy = -a.vy;
    a.vz = -a.vz;
    c.vx = ((b.vy * a.vz) - (b.vz * a.vy)) / 4096;
    c.vy = ((b.vz * a.vx) - (b.vx * a.vz)) / 4096;
    c.vz = ((b.vx * a.vy) - (b.vy * a.vx)) / 4096;
    VectorNormalSS(&c, &c);

    switch (mode) {
    case 0:
        a.vx = ((c.vy * b.vz) - (c.vz * b.vy)) / 4096;
        a.vy = ((c.vz * b.vx) - (c.vx * b.vz)) / 4096;
        a.vz = ((c.vx * b.vy) - (c.vy * b.vx)) / 4096;
        break;
    case 1:
        b.vx = ((a.vy * c.vz) - (a.vz * c.vy)) / 4096;
        b.vy = ((a.vz * c.vx) - (a.vx * c.vz)) / 4096;
        b.vz = ((a.vx * c.vy) - (a.vy * c.vx)) / 4096;
        break;
    }

    m->m[0][0] = c.vx;
    m->m[1][0] = c.vy;
    m->m[2][0] = c.vz;
    m->m[0][1] = b.vx;
    m->m[1][1] = b.vy;
    m->m[2][1] = b.vz;
    m->m[0][2] = a.vx;
    m->m[1][2] = a.vy;
    m->m[2][2] = a.vz;
}

// ---- Animation frames ----------------------------------------------------

void Anim_DecodeFrame_80014D90(SkinnedModel *anim) {
    PackedXYZ *p;
    s32 i;
    u16 count;

    count = anim->model->boneCount;
    p = anim->anim.frames + (count + 2) * anim->animFrame;

    for (i = 0; i < count; i++) {
        D_800F4BF0_boneAngles[i].vx = p[i + 2].x * 4;
        D_800F4BF0_boneAngles[i].vy = p[i + 2].y * 4;
        D_800F4BF0_boneAngles[i].vz = p[i + 2].z * 4;
    }

    anim->bones->x = p[1].x;
    anim->bones->z = p[1].z;
    anim->bones->y = p[1].y;
}

// An animation of an object's animTable.
// MonkeyAnim fields as Anim_SampleTable_80014E54 and Anim_SampleEntry_80014F10 use them:
//   start: first animFrame of the animation
//   end: last animFrame
//   framesPerKey: animFrames per animData key: key = (animFrame - start) / framesPerKey, blend = remainder * 0x1000 / framesPerKey
//   firstKey: animData key of the animation's first frame
void Anim_SampleTable_80014E54(AnimModel *anim) {
    MonkeyAnim *entry;
    s32 time;
    s32 total;
    s32 frac;

    entry = &anim->animTable[anim->m.animId];
    time = anim->m.animFrame - entry->start;
    total = (time << 12) / entry->framesPerKey;
    frac = total;

    if (total < 0) {
        frac = total + 0xFFF;
    }

    time = (time / entry->framesPerKey) + entry->firstKey;
    Anim_BlendFrames_80014FC0(&anim->m, time, time + 1, total - ((frac >> 12) << 12));
}

void Anim_SampleEntry_80014F10(SkinnedModel *anim, MonkeyAnim *e) {
    MonkeyAnim *entry = e;
    s32 time;
    s32 total;
    s32 frac;

    time = anim->animFrame - entry->start;
    total = (time << 12) / entry->framesPerKey;
    frac = total;

    if (total < 0) {
        frac = total + 0xFFF;
    }

    time = (time / entry->framesPerKey) + entry->firstKey;
    Anim_BlendFrames_80014FC0(anim, time, time + 1, total - ((frac >> 12) << 12));
}

void Anim_BlendFrames_80014FC0(SkinnedModel *anim, s32 frameA, s32 frameB, s32 t) {
    PackedXYZ *p1;
    PackedXYZ *p2;
    s32 i;
    s32 a;
    s32 b;
    s32 count;

    count = anim->model->boneCount;
    p1 = anim->anim.frames + (count + 2) * frameA;
    p2 = anim->anim.frames + (count + 2) * frameB;

    for (i = 0; i < count; i++) {
        a = p1[i + 2].x * 4;
        b = p2[i + 2].x * 4;
        if (b - a > 0x800) {
            a += 0x1000;
        } else if (b - a < -0x800) {
            b += 0x1000;
        }

        D_800F4BF0_boneAngles[i].vx = (a * (0x1000 - t) + b * t) / 0x1000;

        a = p1[i + 2].y * 4;
        b = p2[i + 2].y * 4;
        if (b - a > 0x800) {
            a += 0x1000;
        } else if (b - a < -0x800) {
            b += 0x1000;
        }

        D_800F4BF0_boneAngles[i].vy = (a * (0x1000 - t) + b * t) / 0x1000;

        a = p1[i + 2].z * 4;
        b = p2[i + 2].z * 4;
        if (b - a > 0x800) {
            a += 0x1000;
        } else if (b - a < -0x800) {
            b += 0x1000;
        }

        D_800F4BF0_boneAngles[i].vz = (a * (0x1000 - t) + b * t) / 0x1000;
    }

    anim->bones->x = (p1[1].x * (0x1000 - t) + p2[1].x * t) / 0x1000;
    anim->bones->z = (p1[1].z * (0x1000 - t) + p2[1].z * t) / 0x1000;
    anim->bones->y = (p1[1].y * (0x1000 - t) + p2[1].y * t) / 0x1000;
}

int *Anim_FramePtr_80015260(void **obj, int i) {
    unsigned short *p = (unsigned short *)obj[0];
    return (int *)obj[6] + (p[2] + 2) * i;
}

void Anim_BlendFramePtrs_8001528C(SkinnedModel *anim, PackedXYZ *p1, PackedXYZ *p2, s32 t) {
    s32 i;
    s32 count;
    s32 a;
    s32 b;

    count = anim->model->boneCount;
    for (i = 0; i < count; i++) {
        a = p1[i + 2].x * 4;
        b = p2[i + 2].x * 4;
        if (b - a > 0x800) {
            a += 0x1000;
        } else if (b - a < -0x800) {
            b += 0x1000;
        }

        D_800F4BF0_boneAngles[i].vx = (a * (0x1000 - t) + b * t) / 0x1000;

        a = p1[i + 2].y * 4;
        b = p2[i + 2].y * 4;
        if (b - a > 0x800) {
            a += 0x1000;
        } else if (b - a < -0x800) {
            b += 0x1000;
        }

        D_800F4BF0_boneAngles[i].vy = (a * (0x1000 - t) + b * t) / 0x1000;

        a = p1[i + 2].z * 4;
        b = p2[i + 2].z * 4;
        if (b - a > 0x800) {
            a += 0x1000;
        } else if (b - a < -0x800) {
            b += 0x1000;
        }

        D_800F4BF0_boneAngles[i].vz = (a * (0x1000 - t) + b * t) / 0x1000;
    }

    anim->bones->x = (p1[1].x * (0x1000 - t) + p2[1].x * t) / 0x1000;
    anim->bones->z = (p1[1].z * (0x1000 - t) + p2[1].z * t) / 0x1000;
    anim->bones->y = (p1[1].y * (0x1000 - t) + p2[1].y * t) / 0x1000;
}

// ---- Bones ---------------------------------------------------------------

// Copies the 8 bytes at +0x1C: the x/y/z translation of bone 1 (poseMats[1]) that Model_PoseBones stores there, plus pad.
void Model_GetRootTrans_800154FC(SkinnedModel *mdl, Bytes8 *out) {
    *out = *(Bytes8 *)mdl->rootTrans;
}

void Model_BuildBoneMats_80015524(SkinnedModel *mdl, s32 flags) {
    MATRIX *m;
    s32 n;
    ModelBone *b;
    ModelBone *c;
    s32 i;

    m = mdl->boneMats;
    n = mdl->model->boneCount;

    if (flags & 4) {
        m->t[0] += mdl->posX;
        m->t[1] += mdl->posY;
        m->t[2] += mdl->posZ;
    } else {
        m->t[0] = mdl->posX;
        m->t[1] = mdl->posY;
        m->t[2] = mdl->posZ;
    }

    if (flags & 2) {
        b = mdl->bones;
        D_800F47F0_poseMats[0] = *m;

        for (i = 0; i < n; i++) {
            RotMatrixZYX(&D_800F4BF0_boneAngles[i], &D_800F47F0_poseMats[i + 1]);
            D_800F47F0_poseMats[i + 1].t[0] = b->x;
            D_800F47F0_poseMats[i + 1].t[1] = b->y;
            D_800F47F0_poseMats[i + 1].t[2] = b->z;
            CompMatrix(&D_800F47F0_poseMats[b->parent], &D_800F47F0_poseMats[i + 1], &D_800F47F0_poseMats[i + 1]);
            b++;
        }

        mdl->rootTrans[0] = D_800F47F0_poseMats[1].t[0];
        mdl->rootTrans[1] = D_800F47F0_poseMats[1].t[1];
        mdl->rootTrans[2] = D_800F47F0_poseMats[1].t[2];
    }

    if (flags & 1) {
        c = mdl->bones;
        CompMatrix(&D_800E7980_viewMatrix, m, m);

        for (i = 0; i < n; i++) {
            RotMatrixZYX(&D_800F4BF0_boneAngles[i], &m[i + 1]);
            m[i + 1].t[0] = c->x;
            m[i + 1].t[1] = c->y;
            m[i + 1].t[2] = c->z;
            CompMatrix(&m[c->parent], &m[i + 1], &m[i + 1]);
            c++;
        }
    }
}

// Builds a model's bone matrices for its current animation frame (+0x5C):
// per-bone rotation (type 1, identity if none), translation (type 2, else the bone's rest
// offset) and scale (type 3) keys; with flags & 2 also the model-space D_800F47F0_poseMats.
// bone 0 is placed at the model position (+0x24) in view space.
void Model_PoseBones_800157A0(SkinnedModel *mdl, s32 flags) {
    SVECTOR r;
    VECTOR s;
    PoseKeys *a;
    MATRIX *m;
    s32 n;
    ModelBone *b;
    PoseKey *k;
    PackedXYZ *d;
    s32 i;

    a = mdl->anim.pose;
    k = a->keys;
    d = (PackedXYZ *)k + a->count * (mdl->animFrame + 1);
    m = mdl->boneMats;
    n = mdl->model->boneCount;
    b = mdl->bones;
    m->t[0] = mdl->posX;
    m->t[1] = mdl->posY;
    m->t[2] = mdl->posZ;
    D_800F47F0_poseMats[0] = *m;
    CompMatrix(&D_800E7980_viewMatrix, m, m);

    for (i = 0; i < n; i++) {
        if (k->bone == i + 1 && k->type == 1) {
            r.vx = d->x * 4;
            r.vy = d->y * 4;
            r.vz = d->z * 4;
            RotMatrixZYX(&r, &m[i + 1]);
            k++;
            d++;
        } else {
            Matrix_Identity_8004639C(&m[i + 1]);
        }

        if (k->bone == i + 1 && k->type == 2) {
            m[i + 1].t[0] = d->x;
            m[i + 1].t[1] = d->y;
            m[i + 1].t[2] = d->z;
            k++;
            d++;
        } else {
            m[i + 1].t[0] = b->x;
            m[i + 1].t[1] = b->y;
            m[i + 1].t[2] = b->z;
        }

        if (k->bone == i + 1 && k->type == 3) {
            s.vx = d->x << 4;
            s.vy = d->y << 4;
            s.vz = d->z << 4;
            ScaleMatrix(&m[i + 1], &s);
            k++;
            d++;
        }

        if (flags & 2) {
            CompMatrix(&D_800F47F0_poseMats[b->parent], &m[i + 1], &D_800F47F0_poseMats[i + 1]);
        }

        CompMatrix(&m[b->parent], &m[i + 1], &m[i + 1]);
        b++;
    }

    mdl->rootTrans[0] = D_800F47F0_poseMats[1].t[0];
    mdl->rootTrans[1] = D_800F47F0_poseMats[1].t[1];
    mdl->rootTrans[2] = D_800F47F0_poseMats[1].t[2];
}

// ---- Binding model data --------------------------------------------------

void Model_Bind_80015AE0(SkinnedModel *o, u8 *p) {
    ModelHdr *h = (ModelHdr *)p;
    o->model = (ModelHdr *)p;
    o->bones = (ModelBone *)(p + (h->colourCount * 4 + 0xC));
    p += (o->model->colourCount + o->model->boneCount * 3) * 4 + 0xC;
    o->verts = (SVECTOR *)p;
    o->prims = (PrimHead *)(p + o->model->vertCount * 8);
    o->colours = (CVECTOR *)o->model->colours;
    o->boneMats = D_800E9D20_boneMats;
}

void Model_BindWide_80015B50(SkinnedModel *o, u8 *p) {
    ModelHdr *h = (ModelHdr *)p;
    o->model = (ModelHdr *)p;
    o->bones = (ModelBone *)(p + (h->colourCount * 4 + 0xC));
    p += (o->model->colourCount + o->model->boneCount * 3) * 4 + 0xC;
    o->verts = (SVECTOR *)p;
    o->prims = (PrimHead *)(p + o->model->vertCount * 16);
    o->colours = (CVECTOR *)o->model->colours;
    o->boneMats = D_800E9D20_boneMats;
}

void Model_BindAuto_80015BC0(SkinnedModel *o, u8 *p) {
    ModelHdr *h = (ModelHdr *)p;
    o->model = (ModelHdr *)p;
    o->bones = (ModelBone *)(p + (h->colourCount * 4 + 0xC));
    p += (o->model->colourCount + o->model->boneCount * 3) * 4 + 0xC;
    o->verts = (SVECTOR *)p;
    o->colours = (CVECTOR *)o->model->colours;

    if (o->model->unkA != 0) {
        o->prims = (PrimHead *)((u8 *)o->verts + o->model->vertCount * 16);
    } else {
        o->prims = (PrimHead *)((u8 *)o->verts + o->model->vertCount * 8);
    }

    o->boneMats = D_800E9D20_boneMats;
}

void RoomModel_Bind_80015C54(RoomModel *rm, RoomModelHdr *hdr) {
    u32 f;

    rm->model = hdr;
    f = rm->model->flags;
    if (!(f & 0xF0)) {
        rm->colors = rm->model->colours;
        rm->verts = (RoomVert *)((u32 *)rm->model + rm->model->vertsOfs);
        rm->prims = (PrimHead *)((u32 *)rm->model + rm->model->primsOfs);

        if (f & (ROOMMODEL_COLOR_ANIM | ROOMMODEL_MORPH)) {
            rm->frame = 0;
            rm->animFlags = 0;

            if (f & ROOMMODEL_BIND_NO_STEP) {
                rm->animFlags = ROOMMODEL_ANIM_NO_STEP;
            }

            if (f & ROOMMODEL_BIND_HOLD_LAST) {
                rm->animFlags |= ROOMMODEL_ANIM_HOLD_LAST;
            }
        }
    }
}

void RoomModel_BindFromTable_80015CE8(RoomModel *rm, s32 idx) {
    idx = ((ModelTableEntry *)((u8 *)D_800EC410_game.modelTable + idx * 4))->hdrOfs;
    RoomModel_Bind_80015C54(rm, (RoomModelHdr *)((u8 *)D_800EC410_game.modelTable + idx * 4));
}

void Model_BindRigid_80015D30(GadgetModel *out, RigidModelHdr *hdr) {
    RigidModelHdr *old;

    out->model = hdr;
    out->prims = (u8 *)&hdr->colours[hdr->vertCount * 2 + hdr->colourCount];
    old = hdr;
    hdr = (RigidModelHdr *)&hdr->colours[hdr->colourCount];
    out->colours = (u8 *)old->colours;
    out->verts = (SVECTOR *)hdr;
}

// ---- Light and matrix copy -----------------------------------------------

void Light_SetMode_80015D78(s32 mode, s16 r, s16 g, s16 b) {
    switch (mode) {
    case 0:
        SetBackColor(0, 0, 0);
        D_800EC0B0_lightColor.m[0][0] = 0x1000;
        D_800EC0B0_lightColor.m[1][0] = 0x1000;
        D_800EC0B0_lightColor.m[2][0] = 0x1000;
        D_800EC0B0_lightColor.m[0][1] = 0x1000;
        D_800EC0B0_lightColor.m[1][1] = 0x1000;
        D_800EC0B0_lightColor.m[2][1] = 0x1000;
        D_800EC0B0_lightColor.m[0][2] = 0;
        D_800EC0B0_lightColor.m[1][2] = 0;
        D_800EC0B0_lightColor.m[2][2] = 0;
        SetColorMatrix(&D_800EC0B0_lightColor);
        break;
    case 1:
        SetBackColor(0, 0, 0);

        if ((D_800EC410_game.cameraArea >> 12) == mode) {
            D_800EC0B0_lightColor.m[0][0] = 0xAAA;
            D_800EC0B0_lightColor.m[1][0] = 0xAAA;
            D_800EC0B0_lightColor.m[2][0] = 0x1000;
        } else {
            D_800EC0B0_lightColor.m[0][0] = 0x1000;
            D_800EC0B0_lightColor.m[1][0] = 0x1000;
            D_800EC0B0_lightColor.m[2][0] = 0x1000;
        }

        D_800EC0B0_lightColor.m[0][1] = 0x1000;
        D_800EC0B0_lightColor.m[1][1] = 0x1000;
        D_800EC0B0_lightColor.m[2][1] = 0x1000;
        D_800EC0B0_lightColor.m[0][2] = 0;
        D_800EC0B0_lightColor.m[1][2] = 0;
        D_800EC0B0_lightColor.m[2][2] = 0;
        SetColorMatrix(&D_800EC0B0_lightColor);
        break;
    case 2:
        Matrix_Copy_80015F44(&D_800E79A0_lightColorSaved, &D_800EC0B0_lightColor);
        SetBackColor(0, 0, 0);
        D_800EC0B0_lightColor.m[0][0] = r;
        D_800EC0B0_lightColor.m[1][0] = g;
        D_800EC0B0_lightColor.m[2][0] = b;
        D_800EC0B0_lightColor.m[0][1] = 0x1000;
        D_800EC0B0_lightColor.m[1][1] = 0x1000;
        D_800EC0B0_lightColor.m[2][1] = 0x1000;
        D_800EC0B0_lightColor.m[0][2] = 0;
        D_800EC0B0_lightColor.m[1][2] = 0;
        D_800EC0B0_lightColor.m[2][2] = 0;
        SetColorMatrix(&D_800EC0B0_lightColor);
        break;
    case 3:
        Matrix_Copy_80015F44(&D_800EC0B0_lightColor, &D_800E79A0_lightColorSaved);
        SetColorMatrix(&D_800E79A0_lightColorSaved);
        break;
    }
}

void Matrix_Copy_80015F44(void *dst, void *src) {
    s32 *d = (s32 *)dst;
    s32 *s = (s32 *)src;
    s32 w0, w1, w2;

    w0 = s[0];
    w1 = s[1];
    w2 = s[2];

    d[0] = w0;
    d[1] = w1;
    d[2] = w2;

    w0 = s[3];
    w1 = s[4];

    d[3] = w0;
    d[4] = w1;

    w0 = s[5];
    w1 = s[6];
    w2 = s[7];

    d[5] = w0;
    d[6] = w1;
    d[7] = w2;
}
