// final_get.c: Final Get (room 0x57), 0x8013D000-0x80141C50, FinalGet_BindModel_8013D000 ..
// FinalGet_BossPhase2Update_80140FFC in address order (44 functions). One of the developers' original files,
// recovered from the link layout: it opens the overlay, at its load address; its object's data
// (0x80141C50-0x80142B40) follows, and this linker puts each object's data right behind its code, so the data
// closes the object. Every object starts 16-aligned here, so only 11 of its function starts
// could begin an object unseen (16-aligned, no padding before them); none of them shows anything either way, so it
// is one file as far as the layout shows. The file name is ours: no string in the overlay names a source file. It
// builds in 3 parts, because no single setting of this build reproduces the whole file: most of it
// with GCC 2.8.1 -O2 -G0 and gas; FinalGet_BossInit_8013DA10, FinalGet_ShockwaveUpdate_8013E120,
// FinalGet_BossUpdate_8013F464, FinalGet_OrbsUpdate_801400F4, FinalGet_FloorDebrisUpdate_801409D4: GCC 2.8.1 -O2
// -G0 -mhard-float with gas; FinalGet_CaptureSequence_8013EA9C: GCC 2.8.1 -O2 -G0 with maspsx.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Ground_GetHeight_80043420
#define DECLARES_Model_EmitPrims_800180D8
#include "ctx.h"
#include "game.h"
#include "finalget.h"
#include "roomgrid.h"
#include "player.h"
#include "zako.h"
#include "inline_n.h"
#include "ottag.h"
#include "libgpu.h"
#include "collision.h"
#include "camera.h"
#include "debris.h"
#include "effect.h"
#include "roommodel.h"
#include "gadget.h"
#include "sound.h"
#include "card.h"
#include "matrix.h"
#include "pad.h"
#include "libgte.h"
#include "room.h"

// Declared as returning s16 and taking x, y and z as s16 (the definition returns s32 and takes them as s32): the
// shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s16 x, s16 y, s16 z);

// Declared as taking ot and verts as s32 * and p as PrimHead * (the definition takes void *, union ModelPrims and
// void *): the shipped code in this file needs it.
void Model_EmitPrims_800180D8(s32 *ot, PrimHead *p, s32 *verts);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
// One element: FinalGet_BindModel_8013D000 is also called with idx 1 (for the phase-2 boss), and that write lands
// on the next object, D_80142334_bossAnims[0]; the shipped tables have one slot each.
void *D_80142330_bossModels[1] = { 0 };
// One element: with idx 1 FinalGet_BindModel_8013D000's write lands on the next object, D_80142338_boss's first
// word.
ZakoAnimBlock *D_80142334_bossAnims[1] = { 0 };
FinalGetChunk D_801423D8_chunks[80] = { 0 };
s32 D_80142798_loopSE = 0;
FinalGetBoss D_80142338_boss = { 0 };
SVECTOR D_80141CC0_teleportPoints[] = {
    { -2636, -3180, -2636, 0 }, { -256, -3180, -3656, 0 }, { 2124, -3180, -2636, 0 }, { -3656, -3180, -256, 0 },
    { 3144, -3180, -256, 0 }, { -2636, -3180, 2124, 0 }, { -256, -3180, 3144, 0 }, { 2124, -3180, 2124, 0 },
};
FinalGetCtl D_80142320_bossCtl = { 0 };
s32 D_80141D00_glowPhase = 0;
s16 D_80141F30[] = {
    30, 18640, 3855, 48, 10, 43, 37, 96, 96, 70, 39, 4, 19, 8, 4, 8, 10, 8, 4, 9, 64, 32, 0, 64, 64, 32, 8, 0, -64,
    0, 1, 4, 35, 6, 5, 14, 2, 4, 24, 4096, 3891, 4096, 3, 4,
};
s16 D_80141EE0[] = {
    30, 14544, 3855, 48, 10, 43, 37, 128, 128, 80, 39, 8, 19, 8, 4, 8, 10, 8, 4, 9, 64, 32, 0, 64, 64, 32, 1, 4,
    35, 8, 6, 14, 2, 4, 24, 4096, 3891, 4096, 3, 4,
};
s16 D_80141EB0_chargeLinesScript[] = {
    30, 192, 12079, 48, 6, 43, 37, 96, 96, 96, 39, 10, 35, 20, 32, 1, 8, 10, 1, 36, 3481, 3481, 3, 4,
};
s16 D_80141E80[] = {
    30, 192, 12079, 48, 6, 43, 37, 32, 32, 32, 39, 2, 35, 160, 90, 1, 10, 10, 1, 36, 3686, 3686, 3, 4,
};
s16 D_80141E4C[] = {
    45, 37, 0, 0, 0, 35, 3, 2, 48, 11, 19, 384, 192, 256, 256, 384, 192, 2, 10, 4, 52, 0, 12, 3, 4, 0,
};
s16 D_80141E0C[] = {
    30, 192, 12079, 48, 9, 43, 37, 128, 128, 128, 39, 9, 35, 30, 54, 19, 8, 4, 8, 4, 8, 4, 2, 7, 2, 12, 36, 3481,
    3481, 3, 4, 0,
};
s16 D_80141DCC[] = {
    30, 192, 12079, 48, 11, 43, 37, 80, 80, 80, 39, 8, 35, 30, 24, 19, 8, 4, 8, 4, 8, 4, 2, 7, 2, 12, 36, 3481,
    3481, 3, 4, 0,
};
s16 D_80141D98[] = {
    45, 37, 0, 0, 0, 35, 8, 3, 48, 6, 19, 256, 128, 256, 128, 256, 128, 2, 20, 10, 52, 0, 12, 3, 4, 0,
};
s16 D_80141D50[] = {
    30, 192, 12079, 48, 6, 43, 37, 110, 110, 110, 40, 2, 2, 35, 70, 84, 19, 256, 128, 256, 128, 256, 128, 2, 20,
    10, 12, 36, 3481, 3481, 24, 3686, 3686, 3686, 3, 4,
};
s16 D_80141D04[] = {
    30, 192, 12079, 48, 6, 43, 37, 80, 0, 120, 38, 80, 80, 40, 4, 4, 35, 96, 20, 19, 64, 32, 64, 32, 64, 32, 1, 15,
    12, 36, 3481, 3481, 24, 3686, 3686, 3686, 3, 4,
};
s16 *D_80141F88_effectScripts[10] = {
    D_80141D04, D_80141D50, D_80141D98, D_80141DCC, D_80141E0C, D_80141E4C, D_80141E80, D_80141EB0_chargeLinesScript, D_80141EE0,
    D_80141F30,
};
FinalGetShockwave D_801427A0_shockwave[1] = { 0 };
u8 D_80141FB0_shockwaveLandRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 128, 0, 0, 0, 85, 5, 172, 125, 64, 0, 63, 31, 70, 70, 70, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 0, 0,
    0, 250, 0, 170, 0, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_80142004_shockwaveRings[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 128, 0, 0, 0, 142, 3, 172, 125, 40, 168, 23, 15, 80, 160, 128,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 0,
    0, 0, 155, 0, 130, 0, 32, 1, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 128, 0,
    0, 0, 142, 3, 172, 125, 40, 168, 23, 15, 80, 160, 128, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 0, 0, 0, 120, 0, 110, 0, 32, 1, 0, 4, 0, 0, 0, 0, 0, 0,
};
SVECTOR D_801422F8_captureEyeOffsets[] = { { 0 }, { -1048, -1048, -2000, 0 }, { 3048, -2048, 400, 0 } };
RingEffect D_80142250_captureRings[] = {
    { { 0 }, 0, 0, 0, 32, 128, 0, 182, 0x7E6C, 64, 0, 63, 63, 8421504, { 0 }, 263172, 0, 70, 50, 32, 0, 0, 0, 0, 0 },
    {
        { 0 }, -80, 0, 0, 32, 128, 110, 182, 0x7DAC, 0, 0, 63, 63, 6316128, { 0 }, 263172, -90, 20, 18, 24, 0, 0,
        0, 0, 0,
    },
};
FinalGetChargeLine D_801427C0_chargeLines[32] = { 0 };
extern u8 D_80142321_bossState;
SVECTOR D_80142310_bossCenter = { 0 };
u8 D_80142100_teleportOutRings[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 128, 0, 0, 0, 91, 0, 172, 124, 40, 168, 31, 23, 80, 80, 80, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 4, 0, 0,
    0, 10, 0, 100, 0, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_801420AC_burstRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 128, 0, 0, 0, 182, 0, 172, 125, 64, 0, 63, 63, 70, 70, 70, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 0, 0,
    0, 150, 0, 86, 0, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_80142154_teleportInRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 224, 4, 44, 1, 182, 0, 172, 125, 64, 0, 63, 63, 70, 70, 70, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 0, 0,
    0, 156, 255, 174, 255, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_801421A8_chargeRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 188, 2, 200, 0, 91, 0, 172, 125, 40, 168, 31, 23, 40, 60, 50,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 3, 2, 0,
    0, 0, 176, 255, 226, 255, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
FinalGetOrb D_80142940_orbs[4] = { 0 };
u8 D_801421FC_orbBurstRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 236, 255, 0, 0, 0, 0, 16, 0, 40, 0, 20, 0, 0, 248, 108, 126, 64, 0, 63, 32, 80, 80, 80,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 5, 5, 0,
    228, 255, 30, 0, 20, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
FinalGetDebris D_801429C0_floorDebris[32] = { 0 };
extern s8 D_80142322_orbLaunchSE;
extern u8 D_80142323_drawDefeated;
SVECTOR D_80142318_bossCenterP2 = { 0 };

#define RND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

#ifdef APE_NATIVE
#define SCR ((CameraFollowScratch *)(uintptr_t)psx_scratchpad)
#else
#define SCR ((CameraFollowScratch *)0x1F800000)
#endif

typedef struct ModelEntry {
    s8 pad0[0x18]; // 0x00
    s32 modelOfs;                       // .ZED offset of this type's model data
    s32 animOfs;                        // .ZED offset of this type's animation block (u16 count, then the {start, end} table)
} ModelEntry;

typedef struct DrawModelTintedScratch {
    #ifdef APE_NATIVE
    u32 cols[240];                      // colours the prim emitters read (scratchpad (uintptr_t)psx_scratchpad): the model colours through the GTE at full intensity, or at half (0x800) plus the tint when tint is nonzero
    #else
    u32 cols[240];                      // colours the prim emitters read (scratchpad 0x1F800000): the model colours through the GTE at full intensity, or at half (0x800) plus the tint when tint is nonzero
    #endif
    s16 fogScale;                       // copy of D_800EC060_roomGrid.fogScale
    s16 fogStart;                       // copy of D_800EC060_roomGrid.fogStart
    s16 clutOffset;                     // clut offset (0 here)
    s16 uvOffset;                       // uv offset (0 here)
    u8 pad3C8[0x2C];
    u8 emitFlags;                       // Model_EmitPrims emit flags (6 here)
} DrawModelTintedScratch;

typedef struct Unk8013E730 {
    u8 unk00[0x1C];
    s16 unk1C;
    s16 unk1E;
    s16 unk20;
    s16 unk22;
    u16 unk24;
    u16 unk26;
    u16 unk28;
    u16 unk2A;
    u16 unk2C;
    u8 unk2E[0x73 - 0x2E];
    u8 unk73;
    u8 unk74[0x10];
} Unk8013E730;

typedef struct {
    u8 pad0[8];
    s16 x, y, z;
} Start;

typedef struct {
    u8 pad[6];
    u16 vertCount;                      // model header vertex count, read here from Spike's model (D_800EC2A0_player.model, :72), not the boss's, as the rainbow colour count
} CamInfo;

typedef struct UnkVec {
    u16 x;
    u16 y;
    u16 z;
    u16 w;
} UnkVec;

typedef struct {
    s16 x;
    s16 y;
    s16 z;
    s16 pad;
    s16 tx;
    s16 ty;
    s16 tz;
} CameraFollowScratch;

typedef struct {
    OtTag tag;
    u32 tpage;
    u32 c0;
    u32 xy0;
    u32 c1;
    u32 xy1;
} LineG2T;

void FinalGet_ShockwaveClear_8013E020(void);
s32 FinalGet_CameraPhase2_8013E8A8(s32 cam);
void FinalGet_CaptureSequence_8013EA9C(CameraActor *c);
void FinalGet_ChargeLinesClear_8013EE9C(void);
void FinalGet_SetBossState_8013F398(s8 state);
void FinalGet_SetBossAnim_8013F3A4(FinalGetBoss *actor, s32 idx);
void FinalGet_FloorDebrisClear_801407BC(void);
void FinalGet_FloorDebrisUpdate_801409D4(void);
void FinalGet_BossPhase2Init_80140E70(void);
void FinalGet_BossPhase2Update_80140FFC(void);

// ---- Models and hit spheres -----------------------------------------------

void FinalGet_BindModel_8013D000(s32 idx, FinalGetBoss *self, FinalGetAnim **animOut) {
    ModelEntry *entries;
    ZakoAnimBlock **p334;
    ZakoAnimBlock *ptr;
    AnimRange *next;

    entries = D_800EC410_game.zakoData + ((ZedHeader *)D_800EC410_game.zakoData)->spawnsOfs;
    D_80142330_bossModels[idx] = D_800EC410_game.zakoData + entries[idx].modelOfs;
    p334 = &D_80142334_bossAnims[idx];
    ptr = D_800EC410_game.zakoData + entries[idx].animOfs;
    *p334 = ptr;
    next = ptr->ranges;
    *animOut = (FinalGetAnim *)next;
    self->animData = (u16 *)(next + ptr->count);
    Model_BindAuto_80015BC0((SkinnedModel *)self, D_80142330_bossModels[idx]);
}

// ModelHdr fields as FinalGet_DrawModelTinted_8013D0A0 uses them:
//   colourCount: colour count (Model_BindAuto Hdr.colourCount): CVECTOR words lit into the scratchpad
//   colours: CVECTOR colour words after the header (+0xC), lit by the GTE
void FinalGet_DrawModelTinted_8013D0A0(s32 *ot, s32 *out, BoundModel *actor, s32 tint) {
    #ifdef APE_NATIVE
    DrawModelTintedScratch *sp = (DrawModelTintedScratch *)(uintptr_t)psx_scratchpad;
    #else
    DrawModelTintedScratch *sp = (DrawModelTintedScratch *)0x1F800000;
    #endif
    PrimHead *model = actor->prims;
    s32 i;
    u32 *src;
    u32 *dst;

    if (tint == 0) {
        dst = sp->cols;
        src = actor->model->colours;

        for (i = 0; i < actor->model->colourCount; i++) {
            gte_ldirv(0x1000, 0, 0);
            gte_ldrgb(&src[i]);
            gte_cc();
            gte_strgb(&dst[i]);
        }
    } else {
        dst = sp->cols;
        src = actor->model->colours;

        for (i = 0; i < actor->model->colourCount; i++) {
            gte_ldirv(0x800, 0, 0);
            gte_ldrgb(&src[i]);
            gte_cc();
            gte_strgb(&dst[i]);
            dst[i] += tint;
        }
    }

    sp->uvOffset = 0;
    sp->clutOffset = 0;
    sp->emitFlags = EMIT_FLAG_NO_SUBDIV | EMIT_FLAG_NO_FOG_BLEND;
    sp->fogScale = D_800EC060_roomGrid.fogScale;
    sp->fogStart = D_800EC060_roomGrid.fogStart;
    Model_EmitPrims_800180D8(ot, model, out);
}

void FinalGet_AddHitSphere_8013D1FC(HitSphereObj *em, s32 owner, s32 radius, s16 attack, s16 collFlags) {
    s32 dx;
    s32 dz;
    CollisionShape *obj;

    dx = D_800EC2A0_player.posX - em->x;
    dz = D_800EC2A0_player.posZ - em->z;
    if (((dx * dx) + (dz * dz)) > 0x24000) {
        em->shape = 0;
        return;
    }

    obj = Collision_AllocShape_80072280();
    em->shape = obj;

    if (obj != 0) {
        obj->x = em->x;
        em->shape->y = em->y;
        em->shape->z = em->z;
        em->shape->radius = radius;
        em->shape->attack = attack | 1;
        em->shape->flags = collFlags;
        Collision_Set_80071EA4(7, em->shape, (CollisionOwner *)owner);
    }
}

void FinalGet_OrbHitSphere_8013D310(int a, int b, int c, s16 d) {
    FinalGet_AddHitSphere_8013D1FC((HitSphereObj *)a, b, c, 0, d);
}

// ---- Chunks ---------------------------------------------------------------

void FinalGet_ChunksClear_8013D33C(void) {
    s32 i;

    for (i = 0x4F; i >= 0; i--) {
        D_801423D8_chunks[i].life = 0;
    }
}

void FinalGet_ChunksBurst_8013D364(Vec3u *src) {
    s32 i;
    u16 x;
    u16 y;
    u16 z;

    x = src->x;
    y = src->y;
    z = src->z;

    for (i = 79; i >= 0; i--) {
        D_801423D8_chunks[i].life = ((RND() >> 8) & 0x1F) + 0x28;
        D_801423D8_chunks[i].x = x + (((RND() >> 8) - 0x80) * 2);
        D_801423D8_chunks[i].y = y - (((RND() >> 8) - 0x80) * 2);
        D_801423D8_chunks[i].z = z + (((RND() >> 8) - 0x80) * 2);
        D_801423D8_chunks[i].vx = (((RND() >> 8) - 0x80)) / 2;
        D_801423D8_chunks[i].vy = -((RND() >> 8) & 0x3F) - 0x20;
        D_801423D8_chunks[i].vz = (((RND() >> 8) - 0x80)) / 2;
    }
}

void FinalGet_ChunksUpdate_8013D4CC(void) {
    #ifdef APE_NATIVE
    DebrisScratch *sp = (DebrisScratch *)(uintptr_t)psx_scratchpad;
    #else
    DebrisScratch *sp = (DebrisScratch *)0x1F800000;
    #endif
    FinalGetChunk *p;
    DebrisPacket prim;
    u32 *ot;
    s32 i;
    s32 v;

    sp->base = D_800E7980_viewMatrix;
    prim.polyG3 = (PolyG3Words *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    v = 0x18;
    sp->tri[0].v[0].vx = -v;
    sp->tri[0].v[0].vy = -v;
    sp->tri[0].v[0].vz = 0;
    sp->tri[0].v[1].vx = v;
    sp->tri[0].v[1].vy = -v;
    sp->tri[0].v[1].vz = 0;
    sp->tri[0].v[2].vx = 0;
    sp->tri[0].v[2].vy = v;
    sp->tri[0].v[2].vz = 0;
    sp->tri[1].v[0].vx = -v * 2;
    sp->tri[1].v[0].vy = -v * 2;
    sp->tri[1].v[0].vz = 0;
    sp->tri[1].v[1].vx = v * 2;
    sp->tri[1].v[1].vy = -v * 2;
    sp->tri[1].v[1].vz = 0;
    sp->tri[1].v[2].vx = 0;
    sp->tri[1].v[2].vy = v * 2;
    sp->tri[1].v[2].vz = 0;
    sp->tri[2].v[0].vx = -v / 3;
    sp->tri[2].v[0].vy = -v * 2;
    sp->tri[2].v[0].vz = 0;
    sp->tri[2].v[1].vx = v / 3;
    sp->tri[2].v[1].vy = -v * 2;
    sp->tri[2].v[1].vz = 0;
    sp->tri[2].v[2].vx = 0;
    sp->tri[2].v[2].vy = v * 3;
    sp->tri[2].v[2].vz = 0;
    sp->tri[3].v[0].vx = -v / 2;
    sp->tri[3].v[0].vy = -v / 2;
    sp->tri[3].v[0].vz = 0;
    sp->tri[3].v[1].vx = v / 2;
    sp->tri[3].v[1].vy = -v / 2;
    sp->tri[3].v[1].vz = 0;
    sp->tri[3].v[2].vx = 0;
    sp->tri[3].v[2].vy = v / 2;
    sp->tri[3].v[2].vz = 0;

    for (i = 79; i >= 0; i--) {
        p = &D_801423D8_chunks[i];
        if (p->life != 0) {
            p->life--;
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            p->vy += 3;
            sp->rot.vx = p->life << 7;
            sp->rot.vy = p->life << 7;
            sp->rot.vz = p->life << 7;
            RotMatrixZYX(&sp->rot, &sp->m);
            sp->m.t[0] = p->x;
            sp->m.t[1] = p->y;
            sp->m.t[2] = p->z;
            CompMatrix(&sp->base, &sp->m, &sp->m);
            SetRotMatrix(&sp->m);
            SetTransMatrix(&sp->m);
            gte_ldv3c(&sp->tri[i & 3]);
            gte_rtpt();
            gte_stsxy3c(sp->sxy);
            gte_stszotz(&sp->otz);

            if ((u32)(sp->otz - 1) < 0xFFF) {
                setlen(prim.polyG3, 6);
                prim.polyG3->c0 = 0x32808080;
                prim.polyG3->c1 = 0x404040;
                prim.polyG3->c2 = 0;
                prim.polyG3->xy0 = sp->sxy[0];
                prim.polyG3->xy1 = sp->sxy[1];
                prim.polyG3->xy2 = sp->sxy[2];
                addPrim(&ot[sp->otz], prim.polyG3);
                prim.polyG3++;
            }
        }
    }

    setDrawTPage(prim.tpage, 0, 1, getTPage(0, 0, 0, 0));
    addPrim(ot, prim.polyG3);
    prim.polyG3 = (PolyG3Words *)(prim.tpage + 1);
    D_800EC410_game.prim = prim.polyG3;
}

// ---- Rumble and item drop -------------------------------------------------

void FinalGet_RumbleStrong_8013D89C(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xC8, 0xA);
}

void FinalGet_RumbleFaint_8013D8C4(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x3C, 2);
}

// Not called from this overlay or from main.
void FinalGet_RumbleLight_8013D8EC(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x78, 2);
}

// D_800AF430_zakoHandlers[0x11] also holds 0x8013D914. That entry is Jungle River's ZakoAI_Type11_Update.
void FinalGet_OrbDropItem_8013D914(s32 pos) {
    s32 item;
    u32 rnd;

    item = ITEM_COOKIE;

    if (D_800EC388_playerCookies >= 3) {
        rnd = (D_800AE9D0_rand1 * 5) + 1;
        D_800AE9D0_rand1 = rnd;

        if ((rnd >> 8) & 1) {
            item = ITEM_FLASH_BULLET;

            if (D_800EC410_game.slingFlashMax == D_800F5281_slingAmmoFlash) {
                item = ITEM_ENERGY_CHIP;
            }
        }
    }

    Items_Drop_80083B78(item, (void *)pos, 3, 0);
}

// ---- Looping sound --------------------------------------------------------

// Called through a cast where the bytes need it: calls that pass no arguments.
void FinalGet_LoopSEInit_8013D9A8(Unk8013E730 *unused) {
    D_80142798_loopSE = -1;
}

void FinalGet_LoopSEStart_8013D9B8(s32 se) {
    D_80142798_loopSE = Sound_PlayLooped_800879B8(0, se);
}

// Takes the SE id (BossUpdate passes 0xAE / 0xAF / 0xB0) though declared (void): it stays in a0 and
// becomes Sound_StopSE's first argument, so the call stops that SE.
// Called through a cast where the bytes need it: calls that pass 1 argument.
void FinalGet_LoopSEStop_8013D9E0(void) {
    s32 se;

    if (D_80142798_loopSE != -1) {
        Sound_StopSE_80088144(se, D_80142798_loopSE);
    }
}

// ---- Boss init and drawing ------------------------------------------------

void FinalGet_BossInit_8013DA10(void) {
    s32 i;
    FinalGetBoss *p;

    D_800E6A7E_zako0Status = 0;

    if (Save_ProgressByte_8009648C(0xC) == SAVE_PROGRESS_DONE) {
        D_800AF920_bossOff = 1;
        return;
    }

    for (i = 0, p = (&D_80142338_boss); i < 1; i++, p++) {
        FinalGet_BindModel_8013D000(i, p, &p->anims);
        p->posX = ((Start *)&D_80141CC0_teleportPoints)->x;
        p->posY = ((Start *)&D_80141CC0_teleportPoints)->y;
        p->posZ = ((Start *)&D_80141CC0_teleportPoints)->z;
        p->point = 1;
        p->bob = 0;
        p->hp = 4;
        p->idleMode = 2;
        p->idleTimer = 0x5A;
        p->undefeated = 1;
        p->dir.vx = 0;
        p->dir.vy = 0;
        p->dir.vz = 0x1000;
        FinalGet_SetBossAnim_8013F3A4(p, 0);
        Collision_Set_80071EA4(5, (CollisionShape *)&p->posX, (CollisionOwner *)p);
        p->hitWord = 1;
        p->collFlags = -0x3E00;
        p->radius = 0xB4;
        p->height = 0x320;
    }

    FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_HOVER);
    FinalGet_ShockwaveClear_8013E020();
    FinalGet_ChunksClear_8013D33C();
    FinalGet_FloorDebrisClear_801407BC();
    ((void (*)(void))FinalGet_LoopSEInit_8013D9A8)();
    FinalGet_ChargeLinesClear_8013EE9C();
    D_80142320_bossCtl.inactive = 1;
    D_80142320_bossCtl.capture = 0;
    D_80142320_bossCtl.drawDefeated = 1;
    D_80142320_bossCtl.introTimer = 100;
}

s32 FinalGet_BossDraw_8013DB94(FinalGetBoss *self, void *scale, s32 color) {
    SVECTOR pos;
    MATRIX m;
    VECTOR sc;
    s32 screen;
    s32 flags;
    s32 depth;
    s16 x;
    s16 y;
    s32 t;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    pos.vx = self->posX;
    pos.vy = self->posY;
    pos.vz = self->posZ;
    depth = RotTransPers(&pos, &screen, &flags, &flags);
    x = screen;
    y = screen >> 16;

    if (x < -0x80 || x > 0x200 ||
        y < -0x80 || y > 0x1C8 || depth > 0x1000 || depth <= 0) {
        return 1;
    }

    Matrix_FromDir_8001486C(&self->dir, self->boneMats);
    ScaleMatrix(self->boneMats, scale);

    if (D_80142320_bossCtl.capture != 0) {
        Matrix_Identity_8004639C(&m);
        RotMatrixY(0x71, &m);
        ApplyMatrixSV(&m, &self->dir, &self->dir);

        if (D_80142320_bossCtl.captureRounds == 0) {
            t = D_80142320_bossCtl.captureCount;
            memset(&sc, 0, 0x10);
            sc.vx = 0x1000 - (t << 7);
            sc.vy = (t << 10) + 0x1000;
            sc.vz = 0x1000 - (t << 7);
            ScaleMatrix(self->boneMats, &sc);
            ApplyMatrixSV(&m, &self->dir, &self->dir);
        }
    }

    Model_PoseBones_800157A0((SkinnedModel *)self, 3);
    Model_ProjectVerts_80016A80((SkinnedModel *)self);

    if ((u8)(D_80142320_bossCtl.state - 2) < 3 || D_80142320_bossCtl.capture != 0) {
        Model_RainbowColours_8001D4C8((struct RainbowVert *)&D_800E7DC0_projVerts, ((CamInfo *)D_800EC2A0_player.model)->vertCount);
        Model_DrawRainbow_8001D550(D_800EC418_gameOt, (struct ProjVertS16 *)&D_800E7DC0_projVerts, (struct RainbowModel *)self);
        return 0;
    }

    FinalGet_DrawModelTinted_8013D0A0(D_800EC418_gameOt, (s32 *)&D_800E7DC0_projVerts, (BoundModel *)self, color);
    return 0;
}

void FinalGet_BossDrawScaled_8013DDC4(FinalGetBoss *self) {
    s32 scale[3];
    s32 savedY;
    s32 phase;
    s32 w;
    s16 ang;
    s32 color;

    savedY = self->posY;

    if (D_80142320_bossCtl.state < 0x14) {
        scale[0] = 0x1CCC;
        scale[1] = 0x1CCC;
        scale[2] = 0x1CCC;

        if (D_80142320_bossCtl.state == FINALGET_BOSS_STATE_FALL) {
            scale[0] = 0x1800;
            scale[1] = 0x1800;
            scale[2] = 0x1800;
        } else if (D_80142320_bossCtl.state == FINALGET_BOSS_STATE_TELEPORT_OUT) {
            scale[0] = 0x2000 - (D_80142320_bossCtl.timer << 8);
            scale[1] = 0x2000 + (D_80142320_bossCtl.timer << 8);
            scale[2] = 0x2000 - (D_80142320_bossCtl.timer << 8);
        } else if (D_80142320_bossCtl.state == FINALGET_BOSS_STATE_TELEPORT_IN) {
            w = (D_80142320_bossCtl.timer << 8) + 0x400;
            scale[0] = w;
            scale[1] = 0x8000 - (D_80142320_bossCtl.timer << 10);
            scale[2] = w;
        } else if (D_80142320_bossCtl.state == FINALGET_BOSS_STATE_VANISHED) {
            if (D_80142320_bossCtl.timer >= 8) {
                return;
            }

            scale[0] = 0x2000 - (D_80142320_bossCtl.timer << 10);
            scale[2] = 0x2000 - (D_80142320_bossCtl.timer << 10);
            scale[1] = 0x2000 + (D_80142320_bossCtl.timer << 12);
        }

        ang = (self->bob + 0x44) % 0x1000;
        self->bob = ang;
        self->posY += rsin(ang) >> 6;
    } else {
        scale[0] = 0x1000;
        scale[1] = 0x1000;
        scale[2] = 0x1000;
    }

    color = 0;

    if (self->hp == 2) {
        phase = D_80141D00_glowPhase & 0xF;
        if (phase >= 8) {
            phase = 0xF - phase;
        }

        color = (phase << 4) | 0x10000;
    } else if (self->hp < 2) {
        phase = D_80141D00_glowPhase & 7;
        if (phase >= 4) {
            phase = 7 - phase;
        }

        color = (phase << 5) | 0x10000;
    }

    FinalGet_BossDraw_8013DB94(self, scale, color);
    self->posY = savedY;
    D_80141D00_glowPhase = (D_80141D00_glowPhase + 1) & 0xFF;
}

// ---- Burst and shockwave --------------------------------------------------

void FinalGet_EffectBurst_8013DFB0(s32 pos) {
    s32 n;

    n = 0x10;
    do {
        Effect_SpawnFrom_8006974C(0xC9, (Vec3s *)pos, D_80141F88_effectScripts, 0);
        Effect_SpawnFrom_8006974C(0xCA, (Vec3s *)pos, D_80141F88_effectScripts, 0);
        n -= 1;
    } while (n > 0);
}

void FinalGet_ShockwaveClear_8013E020(void) {
    FinalGetShockwave *p;
    s32 i;

    i = 0;
    p = D_801427A0_shockwave;
    do {
        p->state = FINALGET_SHOCKWAVE_FREE;
        i--;
        p++;
    } while (i >= 0);
}

void FinalGet_ShockwaveFire_8013E044(UnkVec *pos) {
    FinalGetShockwave *wave;
    s32 i;
    s32 flag;
    s32 offXZ;
    s32 offY;

    i = 0;
    flag = 1;
    offXZ = -0x100;
    offY = -0xA00;
    wave = D_801427A0_shockwave;
    for (; i >= 0; i--, wave++) {
        if (wave->state == FINALGET_SHOCKWAVE_FREE) {
            wave->state = flag;
            wave->timer = 0;
            wave->ring = 0;
            wave->pos.vx = pos->x;
            wave->pos.vy = pos->y;
            wave->pos.vz = pos->z;
            *(UnkVec *)&wave->start = *pos;
            wave->vx = offXZ - pos->x;
            wave->vy = offY - pos->y;
            wave->vz = offXZ - pos->z;
            VectorNormalSS((SVECTOR *)&wave->vx, (SVECTOR *)&wave->vx);
            return;
        }
    }
}

void FinalGet_ShockwaveUpdate_8013E120(void) {
    SVECTOR v;
    FinalGetShockwave *e;
    s32 i, k, s;

    i = 0;
    e = D_801427A0_shockwave;
    for (; i >= 0; i--, e++) {
        if (e->state == FINALGET_SHOCKWAVE_FREE) {
            continue;
        }

        switch (e->state) {
        case FINALGET_SHOCKWAVE_FALLING:
            e->pos.vx += e->vx / 32;
            e->pos.vy += e->vy / 32;
            e->pos.vz += e->vz / 32;
            v.vx = e->pos.vx + e->vx / 16;
            v.vy = e->pos.vy + e->vy / 16;
            v.vz = e->pos.vz + e->vz / 16;

            for (k = 3; k >= 0; k--) {
                Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&v, D_80141F88_effectScripts, 0);
            }

            e->timer++;

            if (e->pos.vy >= -0xA00) {
                e->pos.vy = -0xA80;
                e->state = FINALGET_SHOCKWAVE_LANDED;
                e->timer = 0x41;
                Effect_SpawnGlow_8006EDD8((Bytes8 *)&e->pos, 1, 0x400, 0);
                Camera_Shake_80048A20(CAMERA_SHAKE_LARGE);
                Effect_SpawnRings_800702E4((SVECTOR *)&e->pos, (RingEffect *)D_80141FB0_shockwaveLandRing, 1, 0, 0);
                FinalGet_ChunksBurst_8013D364((Vec3u *)&e->pos);
                FinalGet_EffectBurst_8013DFB0(PTOI(s32, &e->pos));
                Sound_PlaySE_800878D0(0xB1);
                FinalGet_RumbleStrong_8013D89C();
            }
            break;
        case FINALGET_SHOCKWAVE_LANDED:
            s = 400;

            if (e->timer < 20) {
                s = e->timer * 20;
            }

            Effect_DrawTexturedSphere_8006E614((SVECTOR *)&e->pos, s + 0x70, 5, 0x808080);
            Effect_DrawTexturedSphere_8006E614((SVECTOR *)&e->pos, s + ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 9), 1, 0x808080);
            FinalGet_AddHitSphere_8013D1FC((HitSphereObj *)e, PTOI(s32, &D_80142338_boss), s, 0x400, 0x200);
            e->timer--;
            if (e->timer == 0) {
                e->state = FINALGET_SHOCKWAVE_FREE;
                Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &e->pos);
            } else if ((e->timer % 16) == 0) {
                for (k = 16; k > 0; k--) {
                    Effect_SpawnFrom_8006974C(0xCA, (Vec3s *)&e->pos, D_80141F88_effectScripts, 0);
                }

                Effect_SpawnRings_800702E4((SVECTOR *)&e->pos, (RingEffect *)&D_80142004_shockwaveRings[e->ring * 84], 1, 0, 0);
                e->ring = 1;
                Sound_PlaySE_800878D0(0xB1);
            }

            if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 3) == 0) {
                Effect_SpawnZigzag_80070BD0(&e->pos, 0, 0x101, 0x1000);
            }

            FinalGet_RumbleFaint_8013D8C4();
            break;
        }
    }
}

// ---- Camera ---------------------------------------------------------------

// The intro orbit (while bossCtl.inactive and Spike's posY < -0xA20) writes Spike's posX, not posZ, into the target z (sp->tz).
s32 FinalGet_CameraFollow_8013E4B4(s32 cam) {
    #ifdef APE_NATIVE
    CameraFollowScratch *sp = (CameraFollowScratch *)(uintptr_t)psx_scratchpad;
    #else
    CameraFollowScratch *sp = (CameraFollowScratch *)0x1F800000;
    #endif
    FinalGetBoss *obj = &D_80142338_boss;
    FinalGetCtl *st = &D_80142320_bossCtl;
    s16 dir[4];
    s32 t, ang, r;

    if (st->state >= 20) {
        return FinalGet_CameraPhase2_8013E8A8(cam);
    }

    if (st->inactive != 0 && D_800EC2A0_player.posY < -0xA20) {
        t = st->introTimer;
        ang = (t * 48 + 0x400) % 0x1000;
        sp->tx = D_800EC2A0_player.posX;
        sp->ty = D_800EC2A0_player.posY - 0x40;
        sp->tz = D_800EC2A0_player.posX;
        r = (t << 5) + 0x320;
        sp->x = sp->tx + ((rcos(ang) * r) >> 12);
        sp->y = sp->ty - (s16)((t << 5) + 0x1F4);
        sp->z = sp->tz + ((rsin(ang) * r) >> 12);
        Camera_EaseAt_80047578((CameraActor *)cam, 2, 2, 2);
        Camera_EaseEye_80047484((CameraActor *)cam, 2, 2, 2);

        if (st->introTimer != 0) {
            st->introTimer--;
        }

        if (st->introTimer < 0x33) {
            Camera_StartZoomBlur_8004CEC8(4);
        }

        return 1;
    }

    dir[0] = obj->posX - D_800EC2A0_player.posX;
    dir[1] = obj->posY - D_800EC2A0_player.posY;
    dir[2] = obj->posZ - D_800EC2A0_player.posZ;
    VectorNormalSS((SVECTOR *)dir, (SVECTOR *)dir);
    sp->x = D_800EC2A0_player.posX - ((dir[0] * 45) >> 8);
    sp->y = D_800EC2A0_player.posY - 0x104;
    sp->z = D_800EC2A0_player.posZ - ((dir[2] * 45) >> 8);
    sp->tx = obj->posX;
    sp->ty = obj->posY;
    sp->tz = obj->posZ;

    if ((u8)(D_80142320_bossCtl.state - 0xC) < 2) {
        sp->x = D_800EC2A0_player.posX - dir[0] / 4;
        sp->z = D_800EC2A0_player.posZ - dir[2] / 4;

        if (D_80142320_bossCtl.state == FINALGET_BOSS_STATE_FIRE) {
            sp->x = obj->posX - ((dir[0] * 225) >> 10);
            sp->y = obj->posY - 0x5F4;
            sp->z = obj->posZ - ((dir[2] * 225) >> 10);
            sp->tx = obj->posX;
            sp->ty = obj->posY - 0x12C;
            sp->tz = obj->posZ;
        } else {
            sp->y -= 0x978;
            sp->tx = (obj->posX + D_800EC2A0_player.posX * 3) / 4;
            sp->ty += 0x960;
            sp->tz = (obj->posZ + D_800EC2A0_player.posZ * 3) / 4;
        }
    }

    if (D_800EC392_heldGadget == GADGET_SLINGSHOT && D_800E69D6_camSlingshotAim != 1) {
        Slingshot_AimMarker_8004AF98((CameraActor *)cam);
    }

    Camera_EaseAt_80047578((CameraActor *)cam, 8, 0x10, 8);
    Camera_EaseEye_80047484((CameraActor *)cam, 8, 0x10, 8);
    return 1;
}

s32 FinalGet_CameraPhase2_8013E8A8(s32 cam) {
    s32 a = cam;
    #ifdef APE_NATIVE
    CameraFollowScratch *sp = (CameraFollowScratch *)(uintptr_t)psx_scratchpad;
    #else
    CameraFollowScratch *sp = (CameraFollowScratch *)0x1F800000;
    #endif
    FinalGetBoss *obj = &D_80142338_boss;
    FinalGetCtl *st = &D_80142320_bossCtl;
    SVECTOR dir;
    s32 x;
    s32 z;

    if (st->capture != 0) {
        FinalGet_CaptureSequence_8013EA9C((CameraActor *)cam);
        return 1;
    }

    dir.vx = obj->posX - D_800EC2A0_player.posX;
    dir.vy = obj->posY - D_800EC2A0_player.posY;
    dir.vz = obj->posZ - D_800EC2A0_player.posZ;
    VectorNormalSS(&dir, &dir);
    x = dir.vx;
    z = dir.vz;
    sp->x = D_800EC2A0_player.posX - ((x * 381) >> 10);
    sp->y = D_800EC2A0_player.posY - 0x52C;
    sp->z = D_800EC2A0_player.posZ - ((z * 381) >> 10);
    sp->tx = obj->posX;
    sp->ty = obj->posY;
    sp->tz = obj->posZ;

    if ((u8)(st->state - 0x16) < 5) {
        sp->x = x;
        sp->x = D_800EC2A0_player.posX - (sp->x >> 3);
        sp->y = D_800EC2A0_player.posY - 0x12C;
        sp->z = z;
        sp->z = D_800EC2A0_player.posZ - (sp->z >> 3);
    }

    Camera_EaseAt_80047578((CameraActor *)a, 0xC, 0x10, 0xC);
    Camera_EaseEye_80047484((CameraActor *)a, 0xC, 0x10, 0xC);
    return 1;
}

// ---- Capture --------------------------------------------------------------

void FinalGet_CaptureStart_8013EA24(void) {
    FinalGetBoss *b = &D_80142338_boss;
    FinalGetCtl *a = &D_80142320_bossCtl;

    if (a->capture == 0) {
        Collision_Remove_80072078((CollisionShape *)&b->posX);
        a->capture = 1;
        a->captureRounds = 2;
        a->captureFrames = 0x10;
        Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xC8, 3);
        Sound_PlaySE_800878D0(0x37);
        Sound_PlaySE_800878D0(SE_CAPTURE_3);
    }
}

void FinalGet_CaptureSequence_8013EA9C(CameraActor *c) {
    SVECTOR sv;
    VECTOR vb;
    VECTOR va;
    FinalGetBoss *o = &D_80142338_boss;

    if (D_80142320_bossCtl.captureFrames == 16) {
        o->posX = D_800EC2A0_player.posX + (((u16)D_800EC2A0_player.dir.vx << 16) >> 20);
        o->posY = D_800EC2A0_player.posY;
        o->posZ = D_800EC2A0_player.posZ + (((u16)D_800EC2A0_player.dir.vz << 16) >> 20);
        sv.vx = o->posX;
        sv.vy = o->posY;
        sv.vz = o->posZ;
        Effect_Spawn_80069918(EFFECT_FLASH_YELLOW_2, &sv);
        Effect_SpawnRings_800702E4(&sv, D_80142250_captureRings, 1, 0, 0);
        Effect_SpawnRings_800702E4(&sv, &D_80142250_captureRings[1], 2, 3, 0);
        Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
        Sound_PlaySE_800878D0(SE_CAPTURE_1);
        Sound_PlaySE_800878D0(SE_CAPTURE_4);
        Sound_PlaySE_800878D0(0x3B);
        Sound_PlaySE_800878D0(0x6C);
        c->eye.vx = o->posX + (u16)D_801422F8_captureEyeOffsets[D_80142320_bossCtl.captureRounds].vx;
        c->eye.vy = o->posY + (u16)D_801422F8_captureEyeOffsets[D_80142320_bossCtl.captureRounds].vy;
        c->eye.vz = o->posZ + (u16)D_801422F8_captureEyeOffsets[D_80142320_bossCtl.captureRounds].vz;
        c->at.vx = o->posX;
        c->at.vy = o->posY - 0x80;
        c->at.vz = o->posZ;
    }

    if (D_80142320_bossCtl.captureRounds != 0) {
        c->eye.vx = (c->eye.vx * 7 + c->at.vx) / 8;
        c->eye.vy = (c->eye.vy * 7 + c->at.vy) / 8;
        c->eye.vz = (c->eye.vz * 7 + c->at.vz) / 8;
    }

    if (D_80142320_bossCtl.captureCount < 0x32 && D_80142320_bossCtl.captureFrames % 5 == 4) {
        Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xC8, 3);
    }

    if (--D_80142320_bossCtl.captureFrames == 0) {
        D_80142320_bossCtl.captureFrames = 16;

        if (--D_80142320_bossCtl.captureRounds == 0) {
            memset(&va, 0, 16);
            va.vx = D_800EC2A0_player.posX + D_800EC2A0_player.dir.vx / 16;
            va.vy = D_800EC2A0_player.posY;
            va.vz = D_800EC2A0_player.posZ + D_800EC2A0_player.dir.vz / 16;
            vb = va;
            Camera_StartCaptureShot_8004BCBC();
            Capture_StartEffects_8006C704((struct CapturePosArg *)&vb);
            Sound_PlaySE_800878D0(0x6C);
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
            D_80142320_bossCtl.captureFrames = 0xFFFF;
            D_80142320_bossCtl.captureCount = 0;
        }
    }

    if (D_80142320_bossCtl.captureRounds == 0) {
        D_80142320_bossCtl.captureCount++;

        if (D_80142320_bossCtl.captureFrames == 0xFFD3) {
            Game_Transition_8005D130(0x1D, D_800EC410_game.room, D_800EC410_game.entrance);
        } else if (D_80142320_bossCtl.captureFrames == 0xFFD5) {
            D_800E6A7E_zako0Status = 1;
        } else if (D_80142320_bossCtl.captureFrames == 0xFFDF) {
            D_80142320_bossCtl.drawDefeated = 0;
        }
    }
}

// ---- Charge lines ---------------------------------------------------------

void FinalGet_ChargeLinesClear_8013EE9C(void) {
    s32 i;
    FinalGetChargeLine *p;

    i = 0x1F;
    p = D_801427C0_chargeLines;
    do {
        p->life = 0;
        i--;
        p++;
    } while (i >= 0);
}

void FinalGet_ChargeLinesSpawn_8013EEC0(FinalGetBoss *src, s32 big) {
    s32 i;
    s16 t;
    FinalGetChargeLine *p;
    s32 life;
    s32 k;

    i = 31;
    p = D_801427C0_chargeLines;
    life = 0x20;

    for (; i >= 0; i--, p++) {
        p->life = life;
        p->effect = (RND() >> 8) & 1;
        p->delay = (RND() >> 8) & 0xF;
        k = -0x24E;

        if (big != 0) {
            p->x = src->posX + (((RND() >> 8) - 0x80) << 4);
            t = ((RND() >> 4) & 0xFF0) - 0xA4E;
            p->y = src->posY + t;
            p->z = src->posZ + (((RND() >> 8) - 0x80) << 4);
            p->dy = k;
        } else {
            p->x = src->posX + (((RND() >> 8) - 0x80) << 3);
            p->y = src->posY - ((RND() >> 6) & 0x3FC);
            p->z = src->posZ + (((RND() >> 8) - 0x80) << 3);
            p->dy = -0x40;
        }
    }
}

void FinalGet_ChargeLinesUpdate_8013F06C(FinalGetBoss *o) {
    u32 t;
    u32 xy1;
    u32 tpage;
    SVECTOR v;
    u32 sxy0[1];
    s32 otz;
    u32 sxy1[1];
    FinalGetChargeLine *p;
    LineG2T *prim;
    u32 *ot;
    s32 i;

    for (i = 31, p = D_801427C0_chargeLines; i >= 0; i--, p++) {
        if (p->life != 0) {
            if (p->delay != 0) {
                p->delay--;
            } else {
                p->life--;
                p->x = (o->posX + p->x * 7) / 8;
                p->y = (o->posY + p->dy + p->y * 7) / 8;
                p->z = (o->posZ + p->z * 7) / 8;
            }
        }
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    prim = (LineG2T *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 31, p = D_801427C0_chargeLines; i >= 0; i--, p++) {
        if (p->life != 0 && p->delay == 0) {
            gte_ldv0(p);
            gte_rtps();
            gte_stsxy(sxy0);
            gte_stszotz(&otz);

            if ((u32)(otz - 1) >= 0xFFF) {
                break;
            }

            if (p->effect == 0) {
                v.vx = o->posX;
                v.vy = o->posY + p->dy;
                v.vz = o->posZ;
                gte_ldv0(&v);
                gte_rtps();
                gte_stsxy(sxy1);
                tpage = _get_mode(0, 1, getTPage(0, 1, 0, 0));
                setlen(prim, 5);
                prim->c0 = 0x52A05A28;
                t = sxy0[0];
                prim->c1 = 0x1E140A;
                prim->xy0 = t;
                xy1 = sxy1[0];
                prim->tpage = tpage;
                prim->xy1 = xy1;
                addPrim(&ot[otz], prim);
                prim++;
            } else {
                // tpage is never read here; setting it on both paths keeps the draw-mode word from being hoisted out of the loop, needed for the byte match
                tpage = _get_mode(0, 1, getTPage(0, 1, 0, 0));
                Effect_SpawnFrom_8006974C(0xCF, (Vec3s *)p, D_80141F88_effectScripts, 0);
            }
        }
    }

    D_800EC414_gamePrim = (u8 *)prim;
}

// ---- The fight ------------------------------------------------------------

// Called by Mechanism_BossStartUpdate_80142B54 (final_get_mechanism.c, room 0x57's mechanism handler), after cutscene
// 0xD or straight away from state 2. BossInit leaves the boss inactive (D_80142320_bossCtl.inactive = 1), and this is
// the only code that clears that flag (the in-game records forced the boss active with a BossInit patch instead).
void FinalGet_BossStartFight_8013F370(void) {
    D_80142320_bossCtl.inactive = 0;
    FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_HOVER);
}

void FinalGet_SetBossState_8013F398(s8 state) {
    D_80142321_bossState = state;
}

void FinalGet_SetBossAnim_8013F3A4(FinalGetBoss *actor, s32 idx) {
    s16 temp;

    if (actor->anim != idx) {
        actor->anim = idx;
        temp = actor->anims[idx].start;
        actor->animPlaying = 1;
        actor->animHold = 0;
        actor->animFrame = temp;
    }
}

void FinalGet_StepBossAnim_8013F3DC(FinalGetBoss *obj) {
    obj->animFrame++;
    if (obj->animFrame == obj->anims[obj->anim].end) {
        obj->animPlaying = 0;
    }

    if (obj->anims[obj->anim].end < obj->animFrame) {
        if (obj->animHold == 1) {
            obj->animFrame = obj->animFrame - 1;
        } else {
            obj->animFrame = obj->anims[obj->anim].start;
        }
    }
}

void FinalGet_BossUpdate_8013F464(void) {
    FinalGetBoss *o;
    SVECTOR toPlayer;
    SVECTOR vec; // ring direction, puff point, then the direction to (-0x100, -0x100)
    SVECTOR burstPos;
    s32 i;
    u8 prev;
    s32 r;
    u8 s;

    o = &D_80142338_boss;

    if (D_80142320_bossCtl.inactive != 0) {
        return;
    }

    if (D_80142320_bossCtl.state >= 0x14) {
        FinalGet_BossPhase2Update_80140FFC();
        return;
    }

    D_80142310_bossCenter.vx = o->posX;
    D_80142310_bossCenter.vy = o->posY - 0x24E;
    D_80142310_bossCenter.vz = o->posZ;

    if (D_80142320_bossCtl.state != FINALGET_BOSS_STATE_FALL) {
        toPlayer.vx = D_800EC2A0_player.posX - D_80142310_bossCenter.vx;
        toPlayer.vy = 0;
        toPlayer.vz = D_800EC2A0_player.posZ - D_80142310_bossCenter.vz;
        VectorNormalSS(&toPlayer, &o->dir);
    }

    switch (D_80142320_bossCtl.state) {
    case FINALGET_BOSS_STATE_HOVER:
        FinalGet_SetBossAnim_8013F3A4(o, 0);

        if (o->idleMode == 0) {
            if (((RND() >> 8) & 0x3F) == 0) {
                FinalGet_SetBossState_8013F398(0xA);
                FinalGet_SetBossAnim_8013F3A4(o, 2);
                FinalGet_LoopSEStart_8013D9B8(0xAE);
            }
        } else if (o->idleTimer != 0) {
            if (--o->idleTimer == 0) {
                o->idleMode--;
                FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_TELEPORT_OUT);
                FinalGet_SetBossAnim_8013F3A4(o, 7);
                o->animHold = 1;
                D_80142320_bossCtl.timer = 0;
                Effect_SpawnGlow_8006EDD8((Bytes8 *)&D_80142310_bossCenter, 1, -0x44C, 8);
                Effect_SpawnGlow_8006EDD8((Bytes8 *)&D_80142310_bossCenter, 1, -0x1C2, 0);

                for (i = 3; i > 0; i--) {
                    vec.vx = (RND() >> 4) & 0xFF0;
                    vec.vy = (RND() >> 4) & 0xFF0;
                    vec.vz = (RND() >> 4) & 0xFF0;
                    Effect_SpawnRings_800702E4(&D_80142310_bossCenter, (RingEffect *)D_80142100_teleportOutRings, 1, i * 2, &vec);
                }

                Sound_PlaySE_800878D0(0xAD);
                o->invuln = 0;
            }
        }
        break;
    case FINALGET_BOSS_STATE_TELEPORT_OUT:
        if (++D_80142320_bossCtl.timer >= 0xC) {
            FinalGet_EffectBurst_8013DFB0(PTOI(s32, &D_80142310_bossCenter));
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_VANISHED);
            Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &D_80142310_bossCenter);
            D_80142320_bossCtl.timer = 0;
            Effect_SpawnRings_800702E4(&D_80142310_bossCenter, (RingEffect *)D_801420AC_burstRing, 2, 6, 0);
        }
        break;
    case FINALGET_BOSS_STATE_VANISHED:
        if (++D_80142320_bossCtl.timer >= 0x1E) {
            prev = o->point;
            do {
                r = (RND() >> 8) & 7;
            } while (prev == r);

            o->point = r;
            o->posX = D_80141CC0_teleportPoints[r].vx;
            o->posY = D_80141CC0_teleportPoints[r].vy;
            o->posZ = D_80141CC0_teleportPoints[r].vz;
            D_80142320_bossCtl.timer = 0;
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_TELEPORT_IN);
            FinalGet_SetBossAnim_8013F3A4(o, 8);
            o->animHold = 1;
            Sound_PlaySE_800878D0(0xAC);
        }
        break;
    case FINALGET_BOSS_STATE_TELEPORT_IN:
        if (++D_80142320_bossCtl.timer == 1) {
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&D_80142310_bossCenter, 1, 0x400, 8);
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&D_80142310_bossCenter, 1, 0x258, 0);
            Effect_SpawnRings_800702E4(&D_80142310_bossCenter, (RingEffect *)D_80142154_teleportInRing, 2, 6, 0);
        }

        if (D_80142320_bossCtl.timer >= 0x10) {
            FinalGet_EffectBurst_8013DFB0(PTOI(s32, &D_80142310_bossCenter));
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_HOVER);
            o->idleMode = 0;
        }
        break;
    case 10:
        if (o->animPlaying == 0) {
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_CHARGE);
            FinalGet_SetBossAnim_8013F3A4(o, 3);
            D_80142320_bossCtl.timer = 0x28;
            FinalGet_ChargeLinesSpawn_8013EEC0(o, 1);
        }
        break;
    case FINALGET_BOSS_STATE_CHARGE:
        if (--D_80142320_bossCtl.timer == 0) {
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_FIRE);
            FinalGet_SetBossAnim_8013F3A4(o, 4);
            D_80142320_bossCtl.timer = 0;
            ((void (*)(s32))FinalGet_LoopSEStop_8013D9E0)(0xAE);
            FinalGet_LoopSEStart_8013D9B8(0xAF);
            Sound_PlaySE_800878D0(0xB2);
        }
        break;
    case FINALGET_BOSS_STATE_FIRE:
        D_80142320_bossCtl.timer++;

        if (o->animPlaying == 0) {
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_SHOT_FALL);
            FinalGet_SetBossAnim_8013F3A4(o, 5);
            D_80142320_bossCtl.timer = 0x78;
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&D_80142310_bossCenter, 1, 0x136, 0);
            FinalGet_ShockwaveFire_8013E044((UnkVec *)&D_80142310_bossCenter);
            Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &D_80142310_bossCenter);
            Effect_SpawnRings_800702E4(&D_80142310_bossCenter, (RingEffect *)D_801420AC_burstRing, 1, 0, &o->dir);
            ((void (*)(s32))FinalGet_LoopSEStop_8013D9E0)(0xAF);
            FinalGet_LoopSEStart_8013D9B8(0xB0);
        }
        break;
    case FINALGET_BOSS_STATE_SHOT_FALL:
        if (--D_80142320_bossCtl.timer == 0) {
            FinalGet_SetBossState_8013F398(0xE);
            FinalGet_SetBossAnim_8013F3A4(o, 6);
            ((void (*)(s32))FinalGet_LoopSEStop_8013D9E0)(0xB0);
        }
        break;
    case 14:
        if (o->animPlaying == 0) {
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_HOVER);
            FinalGet_SetBossAnim_8013F3A4(o, 0);
            o->idleMode = 1;
            o->idleTimer = ((RND() >> 8) & 0x1F) + 0x3C;
        }
        break;
    case FINALGET_BOSS_STATE_HIT:
        if (o->animPlaying == 0) {
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_HOVER);
            FinalGet_SetBossAnim_8013F3A4(o, 0);
        }
        break;
    case FINALGET_BOSS_STATE_FALL:
        o->radius = 1;
        o->height = 1;
        vec.vx = D_80142310_bossCenter.vx + ((RND() >> 8) - 0x80);
        vec.vy = D_80142310_bossCenter.vy + (((RND() >> 8) - 0x80) << 1);
        vec.vz = D_80142310_bossCenter.vz + ((RND() >> 8) - 0x80);
        Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&vec);
        Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &vec);

        if (((RND() >> 8) & 7) == 0) {
            Effect_Spawn_80069918(EFFECT_EXPLOSION, &vec);
            Sound_PlaySE_800878D0(0x6C);
        }

        vec.vy = 0;
        vec.vx = -0x100 - o->posX;
        vec.vz = -0x100 - o->posZ;
        VectorNormalSS(&vec, &vec);
        o->posY += o->velY;
        o->posX += (vec.vx / 96);
        o->posZ += (vec.vz / 96);

        if (o->velY < 0x20) {
            o->velY += 2;
        }

        o->bob = 0;

        if (o->posY >= -0x980) {
            burstPos.vx = o->posX;
            burstPos.vy = -0xA40;
            burstPos.vz = o->posZ;
            Effect_Explosion_8006B450(burstPos.vx, -0xA40, burstPos.vz);
            FinalGet_ChunksBurst_8013D364((Vec3u *)&burstPos);
            Camera_Shake_80048A20(CAMERA_SHAKE_LARGE);
            Sound_PlaySE_800878D0(0x6C);
            FinalGet_RumbleStrong_8013D89C();
            FinalGet_BossPhase2Init_80140E70();
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_PHASE2_START);
            o->velX = vec.vx / 128;
            o->velY = -0x30;
            o->velZ = vec.vz / 128;
            o->invuln = 0;
        }
        break;
    }

    if (D_80142320_bossCtl.state == FINALGET_BOSS_STATE_CHARGE || D_80142320_bossCtl.state == FINALGET_BOSS_STATE_FIRE) {
        if (D_80142320_bossCtl.state == FINALGET_BOSS_STATE_CHARGE) {
            if (D_80142320_bossCtl.timer & 1) {
                vec.vx = (RND() >> 4) & 0xFF0;
                vec.vy = (RND() >> 4) & 0xFF0;
                vec.vz = (RND() >> 4) & 0xFF0;
                Effect_SpawnRings_800702E4(&D_80142310_bossCenter, (RingEffect *)D_801421A8_chargeRing, 1, 0, &vec);
            }

            if ((D_80142320_bossCtl.timer & 3) == 0) { // the teleport-in template also serves the charge state
                vec.vx = (RND() >> 4) & 0xFF0;
                vec.vy = (RND() >> 4) & 0xFF0;
                vec.vz = (RND() >> 4) & 0xFF0;
                Effect_SpawnRings_800702E4(&D_80142310_bossCenter, (RingEffect *)D_80142154_teleportInRing, 1, 0, &vec);
            }
        }

        Effect_SpawnZigzag_80070BD0(&D_80142310_bossCenter, 0, 0x101, 0xBB8);
    }

    if (o->invuln != 0) {
        o->invuln--;
    }

    if ((o->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        s = D_80142321_bossState;
        if (s == FINALGET_BOSS_STATE_HOVER && o->invuln == 0) {
            FinalGet_ChunksBurst_8013D364((Vec3u *)&D_80142310_bossCenter);
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);

            if (--o->hp == 0) {
                Sound_PlaySE_800878D0(0xB3);
                Sound_PlaySE_800878D0(0x6C);
                FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_FALL);
                o->velY = -0x1E;
            } else {
                Effect_Explosion_8006B450(D_80142310_bossCenter.vx, D_80142310_bossCenter.vy, D_80142310_bossCenter.vz);
                FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_HIT);
                FinalGet_SetBossAnim_8013F3A4(o, 1);
                o->animHold = s;
                Sound_PlaySE_800878D0(0x6C);
                Sound_PlaySE_800878D0(0xB3);
            }

            o->invuln = 0xFFFF;
            FinalGet_RumbleStrong_8013D89C();
        } else {
            Effect_Spawn_80069918(0x117, &D_80142310_bossCenter);
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            Sound_PlaySE_800878D0(0x60);
            FinalGet_RumbleStrong_8013D89C();

            if (o->invuln < 0x10) {
                o->invuln = 0x10;
            }
        }
    }

    FinalGet_StepBossAnim_8013F3DC(o);
    FinalGet_BossDrawScaled_8013DDC4(o);
    FinalGet_ShockwaveUpdate_8013E120();
    FinalGet_ChunksUpdate_8013D4CC();
    FinalGet_FloorDebrisUpdate_801409D4();
    FinalGet_ChargeLinesUpdate_8013F06C(o);
}

// ---- Orbs -----------------------------------------------------------------

void FinalGet_OrbsClear_8013FFFC(void) {
    s32 i;
    FinalGetOrb *p;

    i = 3;
    p = D_80142940_orbs;
    do {
        p->state = FINALGET_ORB_FREE;
        i--;
        p++;
    } while (i >= 0);
}

s32 FinalGet_OrbSpawn_80140020(void) {
    FinalGetOrb *orb;
    s32 i;
    u8 flag;

    i = 3;
    orb = D_80142940_orbs;
    flag = 1;

    for (; i >= 0; i--, orb++) {
        if (orb->state == FINALGET_ORB_FREE) {
            orb->state = flag;
            orb->timer = 0;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            orb->angB = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            orb->dAngB = ((D_800AE9D0_rand1 >> 2) & 0xC0) - 0x60;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            orb->angA = (D_800AE9D0_rand1 >> 4) & 0xFF0;
            orb->shape = 0;
            Sound_PlaySE_800878D0(0x8E);
            return 0;
        }
    }

    return 1;
}

void FinalGet_OrbsUpdate_801400F4(void) {
    SVECTOR d;
    VECTOR vb;
    VECTOR va;
    FinalGetOrb *p;
    FinalGetBoss *o = &D_80142338_boss;
    s32 i;
    s32 r;
    s32 t;
    s32 n;

    for (i = 3, p = D_80142940_orbs; i >= 0; i--, p++) {
        if (p->state == FINALGET_ORB_FREE) {
            continue;
        }

        switch (p->state) {
        case FINALGET_ORB_CIRCLING:
            p->angB = (p->angB + p->dAngB) % 0x1000;
            p->angA = (p->angA + 0xAA) % 0x1000;
            r = p->timer & 0x1F;
            if (r >= 16) {
                r = 31 - r;
            }

            r = r * 8 + 0x100;
            p->pos.vx = o->posX + ((rcos(p->angB) * r) >> 12);
            t = ((rsin(p->angA) * r) >> 13) + 0x100;
            p->pos.vy = o->posY - t;
            p->pos.vz = o->posZ + ((rsin(p->angB) * r) >> 12);
            Effect_SpawnFrom_8006974C(0xCB, (Vec3s *)&p->pos, D_80141F88_effectScripts, 0);

            if (p->timer > 0x80) {
                p->state = FINALGET_ORB_HOMING;
                p->vx = (p->pos.vx - o->posX) / 8;
                p->vy = (p->pos.vy - o->posY) / 8 - 0x30;
                p->vz = (p->pos.vz - o->posZ) / 8;
                Sound_PlaySE_800878D0(0x8F);

                if (D_80142320_bossCtl.orbLaunchSE != 0) {
                    Sound_PlaySE_800878D0(0xB2);
                    D_80142320_bossCtl.orbLaunchSE = 0;
                }
            }

            p->bright = p->timer + 0x18;
            if (p->bright > 0x60) {
                p->bright = 0x60;
            }

            if (p->timer < 0x10) {
                p->size = (0x10 - p->timer) * 8 + 0x10;
            } else {
                p->size = p->timer + 0x10;
                if (p->size > 0x60) {
                    p->size = 0x60;
                }
            }
            break;
        case FINALGET_ORB_HOMING:
            p->pos.vx += p->vx;
            p->pos.vy += p->vy;
            p->pos.vz += p->vz;
            p->vx = p->vx * 7 / 8;
            p->vy = p->vy * 7 / 8;
            p->vz = p->vz * 7 / 8;
            d.vx = D_800EC2A0_player.posX - p->pos.vx;
            d.vy = D_800EC2A0_player.posY - (s16)(p->pos.vy + 0x10);
            d.vz = D_800EC2A0_player.posZ - p->pos.vz;
            VectorNormalSS(&d, &d);
            p->vx += d.vx / 256;
            p->vz += d.vz / 256;

            if ((p->pos.vx - D_800EC2A0_player.posX) * (p->pos.vx - D_800EC2A0_player.posX) +
                (p->pos.vz - D_800EC2A0_player.posZ) * (p->pos.vz - D_800EC2A0_player.posZ) <= 0xFFFF || p->timer >= 0xB5) {
                p->vy += 8;
            } else {
                p->vy += d.vy / 256;
            }

            p->vx = p->vx < -0x30 ? -0x30 : (p->vx > 0x30 ? 0x30 : p->vx);
            p->vz = p->vz < -0x30 ? -0x30 : (p->vz > 0x30 ? 0x30 : p->vz);
            Effect_SpawnFrom_8006974C(0xCC, (Vec3s *)&p->pos, D_80141F88_effectScripts, 0);

            if (p->pos.vy >= -0xA20 || (p->shape != 0 && (p->shape->contact >> 28) == CONTACT_ATTACK_LANDED)) {
                p->state = FINALGET_ORB_FREE;
                p->pos.vy = -0xA20;
                Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
                Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &p->pos);
                Effect_SpawnGlow_8006EDD8((Bytes8 *)&p->pos, 5, 0x12C, 0);
                Effect_SpawnRings_800702E4((SVECTOR *)&p->pos, (RingEffect *)D_801421FC_orbBurstRing, 1, 0, 0);
                Sound_PlaySE_800878D0(0x93);

                if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 7) == 0) {
                    FinalGet_OrbDropItem_8013D914(PTOI(s32, &p->pos));
                }

                continue;
            }

            FinalGet_OrbHitSphere_8013D310(PTOI(int, p), PTOI(int, &D_80142338_boss), 0x50, 0x200);
            break;
        }

        if (p->timer < 0xFF) {
            p->timer++;
        }

        n = 3;
        r = (p->bright << 16) | (p->bright << 8) | p->bright;

        if (p->state == FINALGET_ORB_HOMING) {
            n = 5;
        }

        Effect_DrawTexturedSphere_8006E614((SVECTOR *)&p->pos, p->size, n, r);
        Effect_DrawTexturedSphere_8006E614((SVECTOR *)&p->pos, p->size / 2, 1, r);
        memset(&va, 0, 16);
        va.vx = p->pos.vx;
        va.vy = p->pos.vy;
        va.vz = p->pos.vz;
        vb = va;
        Shadow_Draw_8001F624((s32 *)&vb, -0xA10, 0x40, 0);
    }
}

// ---- Floor debris ---------------------------------------------------------

void FinalGet_RumbleMid_80140794(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xAA, 6);
}

void FinalGet_FloorDebrisClear_801407BC(void) {
    s32 i;

    for (i = 31; i >= 0; i--) {
        D_801429C0_floorDebris[i].life = 0;
    }
}

void FinalGet_FloorDebrisSpawn_801407E4(Vec3u *pos, s32 count) {
    s32 i;
    s16 groundY;
    u16 x;
    u16 y;
    u16 z;

    x = pos->x;
    y = pos->y;
    z = pos->z;
    groundY = Ground_GetHeight_80043420(pos->x, pos->y, pos->z);

    for (i = 0x1F; i >= 0; i--) {
        if (D_801429C0_floorDebris[i].life == 0) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            D_801429C0_floorDebris[i].life = ((D_800AE9D0_rand1 >> 8) & 0x1F) + 0x28;
            D_801429C0_floorDebris[i].floor = groundY;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            D_801429C0_floorDebris[i].x = x + (((D_800AE9D0_rand1 >> 8) - 0x80) / 2);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            D_801429C0_floorDebris[i].y = y - (((D_800AE9D0_rand1 >> 8) - 0x80) / 2);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            D_801429C0_floorDebris[i].z = z + (((D_800AE9D0_rand1 >> 8) - 0x80) / 2);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            D_801429C0_floorDebris[i].vx = ((D_800AE9D0_rand1 >> 8) - 0x80) / 4;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            D_801429C0_floorDebris[i].vy = -((D_800AE9D0_rand1 >> 8) & 0x1F) - 0x18;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            D_801429C0_floorDebris[i].vz = ((D_800AE9D0_rand1 >> 8) - 0x80) / 4;
            count--;
            if (count == 0) {
                return;
            }
        }
    }
}

void FinalGet_FloorDebrisUpdate_801409D4(void) {
    #ifdef APE_NATIVE
    DebrisScratch *sp = (DebrisScratch *)(uintptr_t)psx_scratchpad;
    #else
    DebrisScratch *sp = (DebrisScratch *)0x1F800000;
    #endif
    FinalGetDebris *p;
    DebrisPacket prim;
    u32 *ot;
    s32 i;
    s32 v;

    sp->base = D_800E7980_viewMatrix;
    v = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x1F) + 0xB;
    sp->tri[0].v[0].vx = -v;
    sp->tri[0].v[0].vy = -v;
    sp->tri[0].v[0].vz = 0;
    sp->tri[0].v[1].vx = v;
    sp->tri[0].v[1].vy = -v;
    sp->tri[0].v[1].vz = 0;
    sp->tri[0].v[2].vx = 0;
    sp->tri[0].v[2].vy = v;
    sp->tri[0].v[2].vz = 0;
    sp->tri[1].v[0].vx = -v * 2;
    sp->tri[1].v[0].vy = -v * 2;
    sp->tri[1].v[0].vz = 0;
    sp->tri[1].v[1].vx = v * 2;
    sp->tri[1].v[1].vy = -v * 2;
    sp->tri[1].v[1].vz = 0;
    sp->tri[1].v[2].vx = 0;
    sp->tri[1].v[2].vy = v * 2;
    sp->tri[1].v[2].vz = 0;
    sp->tri[2].v[0].vx = -v / 3;
    sp->tri[2].v[0].vy = -v * 2;
    sp->tri[2].v[0].vz = 0;
    sp->tri[2].v[1].vx = v / 3;
    sp->tri[2].v[1].vy = -v * 2;
    sp->tri[2].v[1].vz = 0;
    sp->tri[2].v[2].vx = 0;
    sp->tri[2].v[2].vy = v * 3;
    sp->tri[2].v[2].vz = 0;
    sp->tri[3].v[0].vx = -v / 2;
    sp->tri[3].v[0].vy = -v / 2;
    sp->tri[3].v[0].vz = 0;
    sp->tri[3].v[1].vx = v / 2;
    sp->tri[3].v[1].vy = -v / 2;
    sp->tri[3].v[1].vz = 0;
    sp->tri[3].v[2].vx = 0;
    sp->tri[3].v[2].vy = v / 2;
    sp->tri[3].v[2].vz = 0;
    prim.polyG3 = (PolyG3Words *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 31; i >= 0; i--) {
        p = &D_801429C0_floorDebris[i];
        if (p->life != 0) {
            p->life--;
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            p->vy += 4;

            if (p->y > p->floor) {
                p->y = p->floor;
                p->vy = -p->vy / 3;
                if (p->vy >= -0xB) {
                    p->life = 0;
                    continue;
                }
            }

            sp->rot.vx = (p->life << 7) & 0xFFF;
            sp->rot.vy = (p->life << 7) & 0xFFF;
            sp->rot.vz = (p->life << 7) & 0xFFF;
            RotMatrixZYX(&sp->rot, &sp->m);
            sp->m.t[0] = p->x;
            sp->m.t[1] = p->y;
            sp->m.t[2] = p->z;
            CompMatrix(&sp->base, &sp->m, &sp->m);
            SetRotMatrix(&sp->m);
            SetTransMatrix(&sp->m);
            gte_ldv3c(&sp->tri[i & 3]);
            gte_rtpt();
            gte_stsxy3c(sp->sxy);
            gte_stszotz(&sp->otz);

            if ((u32)(sp->otz - 1) < 0xFFF) {
                setlen(prim.polyG3, 6);
                prim.polyG3->c0 = 0x32EE9628;
                prim.polyG3->c1 = 0xB86E14;
                prim.polyG3->c2 = 0x3A1E00;
                prim.polyG3->xy0 = sp->sxy[0];
                prim.polyG3->xy1 = sp->sxy[1];
                prim.polyG3->xy2 = sp->sxy[2];
                addPrim(&ot[sp->otz], prim.polyG3);
                prim.polyG3++;
                setDrawTPage(prim.tpage, 0, 1, getTPage(0, 1, 0, 0));
                addPrim(&ot[sp->otz], prim.polyG3);
                prim.polyG3 = (PolyG3Words *)(prim.tpage + 1);
            }
        }
    }

    D_800EC414_gamePrim = (u8 *)prim.polyG3;
}

// ---- Phase 2 --------------------------------------------------------------

void FinalGet_BossPhase2Init_80140E70(void) {
    FinalGet_BindModel_8013D000(1, &D_80142338_boss, &D_80142338_boss.anims);
    D_80142338_boss.posY = -0xA00;
    D_80142338_boss.hp = 5;
    D_80142338_boss.undefeated = 1;
    D_80142338_boss.shield = 0xF;
    D_80142338_boss.timer = 0x78;
    D_80142338_boss.targetX = -0x100;
    D_80142338_boss.targetZ = -0x100;
    D_80142338_boss.radius = 0x80;
    D_80142338_boss.bob = 0;
    D_80142338_boss.invuln = 0;
    D_80142338_boss.knockZ = 0;
    D_80142338_boss.knockX = 0;
    D_80142338_boss.targetY = 0;
    D_80142338_boss.height = 0x100;
    FinalGet_OrbsClear_8013FFFC();
    D_80142322_orbLaunchSE = 0;
}

void FinalGet_ShieldBreak_80140F08(FinalGetBoss *boss, SVECTOR *pos) {
    boss->timer = 0x168;
    boss->shield = 0;
    boss->radius = 0x80;
    FinalGet_FloorDebrisSpawn_801407E4((Vec3u *)pos, 0x20);
    Effect_Spawn_80069918(EFFECT_FLASH_BLUE, pos);
    Sound_PlaySE_800878D0(0x92);
    Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
}

void FinalGet_ShieldRestore_80140F68(FinalGetBoss *boss, void *pos) {
    s32 i;

    i = 3;
    do {
        Effect_SpawnZigzag_80070BD0(pos, 0, 0x101, 0x800);
        i -= 1;
    } while (i > 0);

    FinalGet_EffectBurst_8013DFB0(PTOI(s32, pos));
    boss->shield = 0xF;
    boss->timer = 0x1E;
    FinalGet_ChargeLinesSpawn_8013EEC0(boss, 0);
    Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
    Sound_PlaySE_800878D0(0x27);
    Sound_PlaySE_800878D0(0x92);
}

// At hp 0 the boss is re-registered as collision type 3 (monkey). The net's capture contact then reaches Game_Transition(0x21), which runs FinalGet_CaptureStart.
void FinalGet_BossPhase2Update_80140FFC(void) {
    FinalGetBoss *o;
    SVECTOR toPlayer;
    SVECTOR toTarget;
    SVECTOR vec; // offset from (-0x100, -0x100), then the rotated facing
    SVECTOR velDir;
    MATRIX m;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    SVECTOR pad;
    s32 dist;
    s32 dx;
    s32 dz;
    s32 d;
    s32 k;
    s32 w;
    s32 ang;
    s32 i;
    s32 e;
    s32 a;
    s32 b;
    s32 c;

    o = &D_80142338_boss;
    toPlayer.vy = 0;
    D_80142318_bossCenterP2.vx = o->posX;
    D_80142318_bossCenterP2.vy = o->posY - 0x80;
    D_80142318_bossCenterP2.vz = o->posZ;
    toPlayer.vx = D_800EC2A0_player.posX - D_80142318_bossCenterP2.vx;
    toPlayer.vz = D_800EC2A0_player.posZ - D_80142318_bossCenterP2.vz;
    dist = SquareRoot0(VectorNormalSS(&toPlayer, &toPlayer));

    if ((D_80142320_bossCtl.state >= 0x16 && D_80142320_bossCtl.state < 0x19) || (o->undefeated == 0 && D_80142320_bossCtl.capture == 0)) {
        if ((D_800EC410_game.frame & 3) == 0) {
            Effect_SpawnFrom_8006974C(0xD0, (Vec3s *)&D_80142318_bossCenterP2, D_80141F88_effectScripts, 0);
        } else if ((D_800EC410_game.frame & 3) == 2) {
            Effect_SpawnFrom_8006974C(0xD1, (Vec3s *)&D_80142318_bossCenterP2, D_80141F88_effectScripts, 0);
        }
    }

    if (o->undefeated == 0) {
        if (D_80142323_drawDefeated != 0) {
            if ((*(u32 *)&o->anim & 0xFFFFFF) == 5) {
                FinalGet_SetBossAnim_8013F3A4(o, 6);
            }

            FinalGet_StepBossAnim_8013F3DC(o);
            FinalGet_BossDrawScaled_8013DDC4(o);
            Shadow_Draw_8001F624(&o->posX, -0xA00, 0x40, 0);
        }

        return;
    }

    switch (D_80142321_bossState) {
    case FINALGET_BOSS_STATE_P2_HIT:
        if (o->animPlaying == 0) {
            FinalGet_SetBossState_8013F398(0x17);
            FinalGet_SetBossAnim_8013F3A4(o, 2);
            o->animHold = 1;
        }
        break;
    case 0x17:
        if (o->animPlaying == 0) {
            FinalGet_SetBossState_8013F398(0x18);
            FinalGet_SetBossAnim_8013F3A4(o, 3);
            o->animHold = 1;
        }
        break;
    case 0x18:
        if (o->animPlaying == 0) {
            FinalGet_SetBossState_8013F398(0x19);
            FinalGet_SetBossAnim_8013F3A4(o, 4);
            o->animHold = 1;
        }
        break;
    case 0x19:
        if (o->animPlaying == 0) {
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_P2_ROAM);
            FinalGet_SetBossAnim_8013F3A4(o, 0);
            FinalGet_ShieldRestore_80140F68(o, &D_80142318_bossCenterP2);
        }
        break;
    case 0x14:
        FinalGet_SetBossAnim_8013F3A4(o, 0);
        o->posX += o->velX;
        o->posY += o->velY;
        o->posZ += o->velZ;
        o->velY += 6;

        if (o->posY >= -0xA00) {
            o->posY = -0xA00;
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_P2_ROAM);
            FinalGet_SetBossAnim_8013F3A4(o, 0);
            o->timer = 0x78;
        }
        break;
    case FINALGET_BOSS_STATE_P2_ROAM:
        FinalGet_SetBossAnim_8013F3A4(o, 0);
        o->posX += o->knockX;
        o->posZ += o->knockZ;
        o->knockX = o->knockX * 7 / 8;
        o->knockZ = o->knockZ * 7 / 8;

        if (((RND() >> 8) & 0x3F) == 0 ||
            (dx = o->targetX - o->posX, dz = o->targetZ - o->posZ, dx * dx + dz * dz < 0x2400)) {
            o->targetY = 0;
            o->targetX = ((((RND() >> 8) - 0x80) * 19) >> 1) - 0x100;
            o->targetZ = ((((RND() >> 8) - 0x80) * 19) >> 1) - 0x100;
        }

        if (dist < 0x320) {
            d = o->hp * 20;
            e = o->shield * 8 + 0x226;
            d += e;
            if (d < 0x190) {
                d = 0x190;
            }

            o->velX -= toPlayer.vx / d;
            o->velZ -= toPlayer.vz / d;
        } else {
            toTarget.vy = 0;
            toTarget.vx = o->targetX - o->posX;
            toTarget.vz = o->targetZ - o->posZ;
            VectorNormalSS(&toTarget, &toTarget);
            o->velX += toTarget.vx / 800;
            o->velZ += toTarget.vz / 800;
        }

        o->velX = (o->velX < -0x50) ? -0x50 : (o->velX > 0x50) ? 0x50 : o->velX;
        o->velZ = (o->velZ < -0x50) ? -0x50 : (o->velZ > 0x50) ? 0x50 : o->velZ;
        o->posX += o->velX;
        o->posZ += o->velZ;
        o->velX = o->velX * 7 / 8;
        o->velZ = o->velZ * 7 / 8;
        vec.vy = 0;
        vec.vx = o->posX + 0x100;
        vec.vz = o->posZ + 0x100;

        if (VectorNormalSS(&vec, &vec) > 0x240000) {
            o->posX = ((vec.vx * 3) >> 3) - 0x100;
            o->posZ = ((vec.vz * 3) >> 3) - 0x100;
        }

        o->pulse++;

        if (o->shield != 0) {
            k = o->pulse & 0x1F;
            if (k >= 0x10) {
                k = 0x1F - k;
            }

            w = o->shield * 10 + 0x32;

            if (!(o->invuln & 1)) {
                a = k * 4;
                Effect_DrawTexturedSphere_8006E614(&D_80142318_bossCenterP2, w + a, 1, ((a + 0x18) << 16) | ((c = (b = k * 2) + 0x18) << 8) | 0x18);
                Effect_DrawTexturedSphere_8006E614(&D_80142318_bossCenterP2, w + c, 5, ((b + 0x30) << 16) | ((a + 0x30) << 8) | 0x30);
            }

            if (!(o->pulse & 2)) {
                Effect_SpawnZigzag_80070BD0(&D_80142318_bossCenterP2, 0, 0, (w >> 1) + k * 4);
            }

            Effect_SpawnFrom_8006974C(0xCE, (Vec3s *)&D_80142318_bossCenterP2, D_80141F88_effectScripts, 0);
            o->radius = w;
        }
        break;
    }

    if (o->timer != 0 && D_80142321_bossState == FINALGET_BOSS_STATE_P2_ROAM) {
        if (--o->timer == 0 && o->shield == 0) {
            FinalGet_ShieldRestore_80140F68(o, &D_80142318_bossCenterP2);
        }
    }

    if (dist < 0x600 && o->timer == 0) {
        o->timer = 0x14;

        if (FinalGet_OrbSpawn_80140020()) {
            o->timer = 0x12C;
            D_80142322_orbLaunchSE = 1;
        } else {
            for (i = 0x10; i > 0; i--) {
                Effect_SpawnFrom_8006974C(0xCD, (Vec3s *)&D_80142318_bossCenterP2, D_80141F88_effectScripts, 0);
                Effect_Spawn_80069918(0x2E, &D_80142318_bossCenterP2);
            }
        }

        if (--o->shield == 0) {
            FinalGet_ShieldBreak_80140F08(o, &D_80142318_bossCenterP2);
            o->timer = o->hp * 16 + 0x96;
        }
    }

    vec = o->dir;
    velDir.vy = 0;
    velDir.vx = o->velX;
    velDir.vz = o->velZ;
    VectorNormalSS(&velDir, &velDir);

    if (((vec.vx * velDir.vx + vec.vz * velDir.vz) >> 12) < 0xFC2) {
        if (vec.vz * velDir.vx - vec.vx * velDir.vz < 0) {
            ang = -0x71;
        } else {
            ang = 0x71;
        }

        Matrix_Identity_8004639C(&m);
        RotMatrixY(ang, &m);
        ApplyMatrixSV(&m, &vec, &o->dir);
        VectorNormalSS(&o->dir, &o->dir);
    }

    if (o->invuln != 0) {
        o->invuln--;
    }

    if ((o->contact >> 28) == CONTACT_HIT_BY_ATTACK && o->invuln == 0) {
        Collision_GetShape_800721D0(*(u16 *)&o->contact & 0xFFF);
        Collision_GetType_80072214(*(u16 *)&o->contact & 0xFFF);

        if (o->shield == 0) {
            FinalGet_ChunksBurst_8013D364((Vec3u *)&D_80142318_bossCenterP2);
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            Effect_Explosion_8006B450(D_80142318_bossCenterP2.vx, D_80142318_bossCenterP2.vy, D_80142318_bossCenterP2.vz);
            FinalGet_SetBossState_8013F398(FINALGET_BOSS_STATE_P2_HIT);
            FinalGet_SetBossAnim_8013F3A4(o, 1);
            o->animHold = 1;
            D_80142320_bossCtl.timer = 0x1E;
            o->invuln = 0x78;
            o->knockX = -toPlayer.vx / 48;
            o->knockZ = -toPlayer.vz / 48;
            Sound_PlaySE_800878D0(0xB3);
            Sound_PlaySE_800878D0(0x6C);

            if (--o->hp == 0) {
                o->undefeated = 0;
                Collision_Remove_80072078((CollisionShape *)&o->posX);
                FinalGet_SetBossAnim_8013F3A4(o, 5);
                FinalGet_SetBossState_8013F398(0x1A);
                Collision_Set_80071EA4(COLLISION_NET_TARGET, (CollisionShape *)&o->posX, (CollisionOwner *)o);
                o->collFlags = -0x8000;
                o->radius = 0x80;
                o->hitWord = 0;
                o->height = 0x100;
            }

            FinalGet_RumbleStrong_8013D89C();
        } else {
            Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &D_80142318_bossCenterP2);
            Effect_Spawn_80069918(EFFECT_RAYS_2, &D_80142318_bossCenterP2);
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&D_80142318_bossCenterP2, 1, 0x200, 0);
            o->invuln = 0x18;
            o->knockX = -toPlayer.vx / 32;
            o->knockZ = -toPlayer.vz / 32;
            Sound_PlaySE_800878D0(0x60);
            Sound_PlaySE_800878D0(0x69);
            FinalGet_FloorDebrisSpawn_801407E4((Vec3u *)&D_80142318_bossCenterP2, 0x20);

            if (o->shield != 0) {
                o->shield -= 2;
                if (o->shield <= 0) {
                    FinalGet_ShieldBreak_80140F08(o, &D_80142318_bossCenterP2);
                }
            }

            FinalGet_RumbleMid_80140794();
        }
    }

    if (o->hp < 4) {
        Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &D_80142318_bossCenterP2);
    }

    FinalGet_StepBossAnim_8013F3DC(o);
    FinalGet_BossDrawScaled_8013DDC4(o);
    Shadow_Draw_8001F624(&o->posX, -0xA00, 0x40, 0);
    FinalGet_ChunksUpdate_8013D4CC();
    FinalGet_FloorDebrisUpdate_801409D4();
    FinalGet_ChargeLinesUpdate_8013F06C(o);
    FinalGet_OrbsUpdate_801400F4();
}
