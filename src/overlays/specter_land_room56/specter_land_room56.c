// specter_land_room56.c: the final boss (Specter Land room 0x56), 0x8013D000-0x80143C48,
// SpecterLand_Room56Boss_BindPartModel_8013D000 .. SpecterLand_Room56Boss_CameraHook_80143854 in address order (60
// functions). One of the developers' original files, recovered from the link layout: it opens the overlay, at its
// load address; it runs to the end of the overlay's code, where the data begins. Every object
// starts 16-aligned here, so only 13 of its function starts could begin an object unseen (16-aligned, no padding
// before them); the rodata order ties 7 of them to the functions before it and the other 6 show nothing either way,
// so it is one file as far as the layout shows. The file name is ours: no string in the overlay names a source file.
// It builds in 3 parts, because no single setting of this build reproduces the whole file: most of
// it with GCC 2.8.1 -O2 -G0 and gas; SpecterLand_Room56Boss_Init_8013DAE8,
// SpecterLand_Room56Boss_UpdateChargeSparks_8013E22C, SpecterLand_Room56Boss_FireBeam_8013E81C,
// SpecterLand_Room56Boss_UpdateBeams_8013E8D4, SpecterLand_Room56Boss_UpdateMortars_8013F198,
// SpecterLand_Room56Boss_UpdateDrones_8013FAA4, SpecterLand_Room56Boss_Update_80140A60,
// SpecterLand_Room56Boss_UpdateFloorSections_801425EC: GCC 2.8.1 -O2 -G0 -mhard-float with gas;
// SpecterLand_Room56Boss_UpdatePart_8013DD44: GCC 2.8.1 -O2 -G0 with maspsx.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Model_EmitPrims_800180D8
#define DECLARES_SetDrawMove
#define DECLARES_D_800F4810_poseMat1
#include "ctx.h"
#include "game.h"
#include "roomgrid.h"
#include "player.h"
#include "room56boss.h"
#include "inline_n.h"
#include "roommodel.h"
#include "ottag.h"
#include "libgpu.h"
#include "collision.h"
#include "camera.h"
#include "debris.h"
#include "effect.h"
#include "zako.h"
#include "matrix.h"
#include "gadget.h"
#include "card.h"
#include "sound.h"
#include "roomobj.h"
#include "pad.h"
#include "libgte.h"
#include "libc.h"
#include "room.h"

// Declared as taking ot and verts as s32 * and p as PrimHead * (the definition takes void *, union ModelPrims and
// void *): the shipped code in this file needs it.
void Model_EmitPrims_800180D8(s32 *ot, PrimHead *p, s32 *verts);

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawMove(DR_MOVE *p, RECT *rect, int x, int
// y)): the shipped code in this file needs it.
extern void SetDrawMove(u8 *, RECT *, s32, s32);

#define RND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

#define RAND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

#define RAND2() (D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1)

#define RGB(x) ((u8)(x) << 16 | (u8)(x) << 8 | (u8)(x))

typedef struct AnimEntry {
    s8 pad0[0x18]; // 0x00
    s32 modelOfs;                       // .ZED offset of this entry's model data
    s32 animOfs;                        // .ZED offset of this entry's animation block (u16 count at +0, the {start, end} table from +4)
} AnimEntry;

typedef struct AnimTarget {
    s8 pad0[0x18]; // 0x00
    u32 *animData;                      // object header animData (player.h 0x18): the data after the anim table
} AnimTarget;

typedef struct Scratch {
    #ifdef APE_NATIVE
    u32 cols[240];                      // colours the prim emitters read (scratchpad (uintptr_t)psx_scratchpad): GTE-lit model colours, plus the tint when nonzero
    #else
    u32 cols[240];                      // colours the prim emitters read (scratchpad 0x1F800000): GTE-lit model colours, plus the tint when nonzero
    #endif
    s16 fogScale;                       // scratchpad draw block +0x3C0
    s16 fogStart;                       // scratchpad draw block +0x3C2
    s16 clutOffset;                     // scratchpad draw block +0x3C4 (0 here)
    s16 uvOffset;                       // scratchpad draw block +0x3C6 (0 here)
    u8 pad3C8[0x2C];
    u8 emitFlags;                       // scratchpad draw block +0x3F4 (6 here, as Model_DrawWithClut)
} Scratch;

typedef struct {
    u8 pad0[0x14];
    MATRIX *boneMats;                   // matrix per bone (Room56BossPart.boneMats)
    u8 pad18[0xC];
    s32 posX;                           // position (Room56BossPart.posX)
    s32 posY;                           // Room56BossPart.posY
    s32 posZ;                           // Room56BossPart.posZ
    u8 pad30[0x30];
    SVECTOR dir;                        // facing (Room56BossPart.dir)
} Room56BossDrawPartActor;

typedef struct UnkMtx {
    u8 pad0[0x14]; // 0x00
    u16 tx; // 0x14
    u16 txh; // 0x16
    u16 ty; // 0x18
    u16 tyh; // 0x1A
    u16 tz; // 0x1C
    u16 tzh; // 0x1E
} UnkMtx;

typedef struct {
    OtTag tag;
    u32 tpage;
    u32 c0;
    u32 xy0;
    u32 c1;
    u32 xy1;
} LineG2T;

typedef struct {
    s32 a, b, c, d;
} T4;

typedef struct Room56BossReturnToIdleActor {
    u8 pad0[4];
    s16 unk4;
    u8 pad6[0x32 - 0x6];
    u8 unk32;
    u8 unk33;
    u8 pad34[4];
    s32 unk38;
    u8 pad3C[4];
    s32 unk40;
} Room56BossReturnToIdleActor;

typedef struct {
    OtTag tag;
    u32 code;
    u32 xy;
    u32 wh;
} TILE_T;

typedef struct Spad {
    u16 eyeTargetX;                     // eye target x (Camera_EaseEye)
    s16 eyeTargetY;                     // eye target y
    u16 eyeTargetZ;                     // eye target z (clamped to 0x9C4)
    u16 unk6;
    u16 atTargetX;                      // look-at target x (Camera_EaseAt): boss part 0 posX
    u16 atTargetY;                      // look-at target y
    u16 atTargetZ;                      // look-at target z: boss part 0 posZ
    u16 unkE;
    u16 focusX;                         // focus x: Spike
    u16 focusY;                         // focus y: Spike - 0x80
    u16 focusZ;                         // focus z: Spike
} Spad;

// Declared as `UnkMtx D_800F4810_poseMat1` (roommodel.h declares `MATRIX D_800F4810_poseMat1`): the shipped code in
// this file needs it.
extern UnkMtx D_800F4810_poseMat1;

void SpecterLand_Room56Boss_ClearChargeSparks_8013E070(void);
void SpecterLand_Room56Boss_ClearZaps_8013E4A8(void);
void SpecterLand_Room56Boss_ClearBeams_8013E7F8(void);
void SpecterLand_Room56Boss_ClearMortars_8013F080(void);
void SpecterLand_Room56Boss_InitDrones_8013F86C(void);
void SpecterLand_Room56Boss_SetAnim_801406F8(s32 anim);
void SpecterLand_Room56Boss_StartPhase2_80141F70(void);
void SpecterLand_Room56Boss_RestoreFloor_801423E8(void);
void SpecterLand_Room56Boss_BreakFloorAt_80142528(s16 *pos);
void SpecterLand_Room56Boss_InitFloorPieces_801428A4(void);
void SpecterLand_Room56Boss_DropFloorPiece_80142924(s32 index);
void SpecterLand_Room56Boss_UpdatePhase2_80142C40(void);

// ---- Models and hit spheres -----------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern void *D_80144410_partModels[];
extern u16 *D_80144438_partAnims[];
Room56BossShard D_80144C18_shards[80];
extern Room56BossPart D_80144460_bossParts[];
extern Room56BossTipBox D_80144888_armTipBoxes[];
extern Room56BossCtl D_80144BE8_bossCtl;
s32 D_801444E4_bodyAnimTable;
extern u16 D_80144BFA_frameCount;
extern UnkMtx D_800F48B0_poseMat6;
VECTOR D_80143D00_partScale = { 5120, 5120, 5120, 0 };
s16 D_80143D10[] = {
    30, 24576, 5911, 48, 11, 43, 37, 128, 80, 152, 39, 3, 35, 30, 30, 19, 32, 16, 32, 16, 32, 16, 10, 1, 35, 5, 8,
    2, 6, 6, 13, 3, 24, 3686, 3686, 3686, 3, 4,
};
s16 D_80143D5C[] = {
    30, 24576, 5911, 48, 10, 43, 37, 128, 128, 128, 39, 3, 35, 30, 30, 19, 32, 16, 32, 16, 32, 16, 10, 1, 35, 5, 8,
    2, 6, 6, 13, 3, 24, 3686, 3686, 3686, 3, 4,
};
s16 D_80143DA8[] = {
    30, 128, 7967, 48, 2, 43, 37, 52, 52, 48, 39, 3, 9, 64, 32, 64, 32, 64, 32, 35, 100, 100, 19, 64, 32, 80, -50,
    40, 120, 2, 16, 20, 36, 3686, 3686, 12, 24, 3686, 3686, 3686, 23, 0, -8, 0, 3, 4,
};
s16 D_80143E04[] = {
    30, -14336, 13871, 48, 9, 43, 37, 32, 32, 32, 39, 1, 35, 50, 42, 19, 16, 8, 64, 64, 16, 8, 1, 5, 2, 3, 3, 12,
    36, 4014, 4014, 24, 3686, 3686, 3686, 3, 31, 48, 3, 4,
};
s16 D_80143E54[] = {
    30, 30840, 16191, 48, 9, 43, 37, 48, 48, 48, 39, 2, 35, 50, 40, 19, 16, 8, 64, 64, 16, 8, 1, 5, 2, 3, 3, 12, 36,
    4014, 4014, 24, 3686, 3686, 3686, 3, 3, 4,
};
s16 D_80143EA0[] = {
    30, 192, 12079, 48, 0, 43, 37, 110, 110, 110, 40, 2, 2, 9, 512, 256, 250, 20, 512, 256, 35, 70, 84, 19, 256,
    128, 196, 196, 256, 128, 2, 30, 14, 12, 36, 3686, 3686, 24, 3686, 3686, 3686, 23, 0, 0, 9, 3, 4, 0,
};
extern Room56BossPart D_801444F8_bossParts1[];
Room56BossSpark D_80144FD8_chargeSparks[0x20];
Room56BossZap D_801451D8_zaps[16];
u8 D_801452D8_nextZap;
extern Room56BossBeam D_801452E0_beams[];
// One element: a beam of kind 1 spawns ring [1], whose first 0x20 bytes are the last bytes of the overlay
// file and whose rest lies past its end (D_80144014_blastRing follows it there).
// Ends here: those 0x20 bytes are the start of ring [1], cut off by the end of the file.
u8 D_80143F6C_beamRings[][0x54] = {
    {
        0, 0, 0, 0, 0, 0, 0, 0, 208, 255, 0, 0, 0, 0, 32, 0, 128, 0, 0, 0, 165, 255, 236, 126, 40, 168, 31, 14, 70,
        70, 70, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        3, 3, 3, 0, 10, 0, 25, 0, 30, 0, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    },
};
// Indexed by effect kind - 0xC8 (the code spawns 0xC8 + a shard's kind and 0xCB to 0xCD). The three zero words after the
// six entries stay in the disassembly: whether they end the table or pad it is unknown.
s16 *D_80143F00_effectScripts[6] = {
    D_80143D10, D_80143D5C, D_80143DA8, D_80143E04, D_80143E54, D_80143EA0,
};
extern u8 D_8014435C_beamTextures[][8];
extern Room56BossMortar D_80145390_mortars[];
extern u8 D_80144260_mortarMarkRing[];
extern u8 D_8014420C_knockbackRing[];
extern u8 D_80144068_impactRing[];
extern Room56BossDrone D_80144AA8_drones[];
extern u8 D_80144BF7_bossPhase;
extern u8 D_80144014_blastRing[];
T4 D_80143C50 = { 4096, 4096, 4096, 0 };
VECTOR D_80144384_droneScale;
extern s16 D_80144C0C_paletteFlash;
Bytes8 D_80143C7C_burstPoint = { { 128, 0, 0, 205, 184, 15, 0, 0 } };
extern u8 D_80144BF4_bossState;
u8 D_80143F18_facingRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 192, 0, 0, 0, 91, 0, 172, 124, 40, 168, 31, 14, 80, 80, 84, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 0, 0,
    0, 80, 0, 60, 0, 24, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
extern s16 D_80144BF8_stateTimer;
extern u8 D_80144BEE_animBusy;
extern s16 D_801444A4_bodyRadius;
extern u8 D_80144378_armChunks[];
extern u8 D_80144164_slamRing[];
extern u8 D_8014436C_slamChunks[];
extern RingEffect D_801440BC_partLandRing[];
Room56BossPart D_80144A10_coreBox;
extern Room56BossPart D_80144978_phase2Body;
VECTOR D_80144394_phase2BodyScale;
extern Room56BossFloorSection D_80145430_floorSections[];
extern u8 D_801441B8_breakFloorRing[];
u8 D_801443A4_floorPieceModels[12];
char D_801443B0_floorPieceHomes[12][8];
extern Room56BossFloorPiece D_80145458_floorPieces[12];
extern s16 D_800E6A7C_zako0AnimFrame[];
extern RingEffect D_801442B4_deathRings[2];
extern u8 D_80144308_deathRings1[]; // not used by the code: declared for the name of this address

void SpecterLand_Room56Boss_BindPartModel_8013D000(s32 idx, AnimTarget *mdl, u32 **outAnim) {
    AnimEntry *tbl;
    u16 **dst;
    u16 *p;
    u32 *q;

    tbl = D_800EC410_game.zakoData + ((ZedHeader *)D_800EC410_game.zakoData)->spawnsOfs;
    D_80144410_partModels[idx] = D_800EC410_game.zakoData + tbl[idx].modelOfs;
    dst = &D_80144438_partAnims[idx];
    p = D_800EC410_game.zakoData + tbl[idx].animOfs;
    q = (u32 *)(p + 2);
    *dst = p;
    *outAnim = q;
    mdl->animData = q + *p;
    Model_BindAuto_80015BC0((SkinnedModel *)mdl, D_80144410_partModels[idx]);
}

// ModelHdr fields as SpecterLand_Room56Boss_EmitModelTinted_8013D0A0 uses them:
//   colourCount: colour count (Model_BindAuto Hdr.colourCount)
//   colours: CVECTOR colour words after the header (+0xC), lit by the GTE
void SpecterLand_Room56Boss_EmitModelTinted_8013D0A0(s32 *ot, s32 *verts, BoundModel *self, s32 tint) {
    #ifdef APE_NATIVE
    Scratch *sp = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    Scratch *sp = (Scratch *)0x1F800000;
    #endif
    PrimHead *temp = self->prims;
    s32 i;
    u32 *src;
    u32 *dst;

    if (tint == 0) {
        dst = sp->cols;
        src = self->model->colours;

        for (i = 0; i < self->model->colourCount; i++) {
            gte_ldirv(0x1000, 0, 0);
            gte_ldrgb(&src[i]);
            gte_cc();
            gte_strgb(&dst[i]);
        }
    } else {
        dst = sp->cols;
        src = self->model->colours;

        for (i = 0; i < self->model->colourCount; i++) {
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
    Model_EmitPrims_800180D8(ot, temp, verts);
}

s32 SpecterLand_Room56Boss_DrawPart_8013D1FC(Room56BossDrawPartActor *self, void *scale, s32 color) {
    SVECTOR pos;
    s32 screen;
    s32 flags;
    s32 depth;
    s16 x;
    s16 y;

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
    Model_PoseBones_800157A0((SkinnedModel *)self, 3);
    Model_ProjectVerts_80016A80((SkinnedModel *)self);
    SpecterLand_Room56Boss_EmitModelTinted_8013D0A0((s32 *)(D_800EC410_game.db[D_800EC410_game.bufIdx].ot), (s32 *)&D_800E7DC0_projVerts, (BoundModel *)self, color);
    return 0;
}

void SpecterLand_Room56Boss_AddHitSphere_8013D33C(HitSphereObj *em, s32 owner, s32 radius, s16 attack, s16 collFlags) {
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
        Collision_Set_80071EA4(7, em->shape, (void *)owner);
    }
}

void SpecterLand_Room56Boss_AddHitSphereNoAttack_8013D450(int a, int b, int c, s16 d) {
    SpecterLand_Room56Boss_AddHitSphere_8013D33C((HitSphereObj *)a, b, c, 0, d);
}

// ---- Shards ---------------------------------------------------------------

void SpecterLand_Room56Boss_ClearShards_8013D47C(void) {
    s32 i;

    for (i = 0x4F; i >= 0; i--) {
        D_80144C18_shards[i].life = 0;
    }
}

void SpecterLand_Room56Boss_SpawnShardBurst_8013D4A4(void *pos) {
    Vec3u *src = (Vec3u *)pos;
    s32 i;
    u16 x;
    u16 y;
    u16 z;

    x = src->x;
    y = src->y;
    z = src->z;

    for (i = 79; i >= 0; i--) {
        D_80144C18_shards[i].life = ((RND() >> 8) & 0x1F) + 0x28;
        D_80144C18_shards[i].x = x + (((RND() >> 8) - 0x80) * 2);
        D_80144C18_shards[i].y = y - (((RND() >> 8) - 0x80) * 2);
        D_80144C18_shards[i].z = z + (((RND() >> 8) - 0x80) * 2);
        D_80144C18_shards[i].vx = ((RND() >> 8) - 0x80) / 2;
        D_80144C18_shards[i].vy = -((RND() >> 8) & 0x3F) - 0x20;
        D_80144C18_shards[i].vz = ((RND() >> 8) - 0x80) / 2;
    }
}

void SpecterLand_Room56Boss_UpdateShards_8013D60C(void) {
    #ifdef APE_NATIVE
    DebrisScratch *sp = (DebrisScratch *)(uintptr_t)psx_scratchpad;
    #else
    DebrisScratch *sp = (DebrisScratch *)0x1F800000;
    #endif
    Room56BossShard *p;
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
        p = &D_80144C18_shards[i];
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

void SpecterLand_Room56Boss_RumbleStrong_8013D9DC(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xC8, 0xA);
}

void SpecterLand_Room56Boss_RumbleWeak_8013DA04(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x3C, 2);
}

void SpecterLand_Room56Boss_RumbleMid_8013DA2C(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x78, 2);
}

void SpecterLand_Room56Boss_DropItem_8013DA54(s32 pos) {
    s32 item;

    item = ITEM_COOKIE;

    if (D_800EC388_playerCookies >= 3) {
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        if ((D_800AE9D0_rand1 >> 8) & 1) {
            item = ITEM_FLASH_BULLET;

            if (D_800EC410_game.slingFlashMax == D_800F5281_slingAmmoFlash) {
                item = ITEM_ENERGY_CHIP;
            }
        }
    }

    Items_Drop_80083B78(item, (SVECTOR *)pos, 3, 0);
}

// ---- Init and parts -------------------------------------------------------

// Room 0x56 (AMUSEF9) boss. Once story byte 3 (Save_ProgressByte(3)) is 5 the whole boss is switched off through D_800AF920_bossOff (that 5 means the boss was beaten is unverified).
void SpecterLand_Room56Boss_Init_8013DAE8(void) {
    ZedHeader *hdr;
    u16 *e;
    s32 i;
    Room56BossPart *p;
    Room56BossTipBox *q;

    D_800E6A7E_zako0Status = 0;
    hdr = (ZedHeader *)D_800EC410_game.zakoData;

    if (Save_ProgressByte_8009648C(3) == SAVE_PROGRESS_DONE) {
        D_800AF920_bossOff = 1;
        return;
    }

    e = D_800EC410_game.zakoData + hdr->spawnsOfs;

    for (i = 0, p = D_80144460_bossParts; i < 7; i++, p++) {
        SpecterLand_Room56Boss_BindPartModel_8013D000(i, (AnimTarget *)p, (u32 **)(&p->animTable));
        p->attach = 1;
        p->maxHp = 6;
        p->hp = 6;
        p->unk8D = 0;
        p->unk88 = 0;
        p->posX = 0;
        p->posY = -0x3000;
        p->posZ = 0x10B8;
        p->dir.vx = 0;
        p->dir.vy = 0;
        p->dir.vz = -0x1000;

        if (*e == 0xD4) {
            Collision_Set_80071EA4(5, (CollisionShape *)&p->posX, (CollisionOwner *)p);
            p->hitWord = 0;
            p->collFlags = -0x4000;
            p->radius = 0x258;
            p->height = 0x384;
        }

        e += 0x10;
    }

    for (i = 0, q = D_80144888_armTipBoxes, p = &D_80144460_bossParts[3]; i < 2; i++, p++, q++) {
        Collision_Set_80071EA4(5, (CollisionShape *)&q->posX, (CollisionOwner *)q);
        q->stump.vx = 0x180 - i * 0x300;
        q->collFlags = -0x4000;
        q->hitWord = 0;
        q->radius = 0x62;
        q->height = 0xA0;
        q->stump.vy = -0x3334;
        q->stump.vz = 0x10B8;
        p->maxHp = 2;
        p->hp = 2;
    }

    {
        s32 v = D_801444E4_bodyAnimTable;
        D_80144BE8_bossCtl.animTable = (Room56BossAnimRange *)v;
    }

    SpecterLand_Room56Boss_SetAnim_801406F8(0);
    D_80144BE8_bossCtl.timer = 0x5A;
    D_80144BE8_bossCtl.lastAttack = 3;
    D_80144BE8_bossCtl.recoil = 0;
    D_80144BE8_bossCtl.hitTimer = 0;
    D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_IDLE;
    D_80144BE8_bossCtl.flashTimer = 0;
    D_80144BE8_bossCtl.dormant = 1;
    D_80144BE8_bossCtl.phase = ROOM56_BOSS_PHASE_FIRST;
    D_80144BE8_bossCtl.itemDropped = 0;
    D_80144BE8_bossCtl.paletteFlash = 0;
    SpecterLand_Room56Boss_InitDrones_8013F86C();
    SpecterLand_Room56Boss_ClearZaps_8013E4A8();
    SpecterLand_Room56Boss_ClearShards_8013D47C();
    SpecterLand_Room56Boss_ClearChargeSparks_8013E070();
    SpecterLand_Room56Boss_ClearBeams_8013E7F8();
    SpecterLand_Room56Boss_ClearMortars_8013F080();
}

void SpecterLand_Room56Boss_UpdatePart_8013DD44(Room56BossPart *self) {
    s32 color;
    s32 x;
    UnkMtx *m;
    u8 *base;

    if (D_80144BE8_bossCtl.recoil != 0) {
        if (D_80144BE8_bossCtl.recoilAxis == 0) {
            self->posZ -= D_80144BE8_bossCtl.recoil;
        } else {
            self->posY -= D_80144BE8_bossCtl.recoil;
        }

        D_80144BE8_bossCtl.recoil += D_80144BE8_bossCtl.recoilVel;
        D_80144BE8_bossCtl.recoilVel += 8;

        if (D_80144BE8_bossCtl.recoil > 0) {
            D_80144BE8_bossCtl.recoil = 0;
        }
    }

    color = 0;

    if (D_80144BE8_bossCtl.flashTimer != 0) {
        x = D_80144BE8_bossCtl.frameCount & 0xF;
        if (x >= 8) {
            x = 0xF - x;
        }

        switch (D_80144BE8_bossCtl.flashKind) {
        case 0:
            color = (((x * 12) + 1) << 16) | ((x * 3) << 10) | (x << 4);
            break;
        case 1:
            color = (x << 20) | ((x * 3) << 10) | ((x * 8) + 1);
            break;
        }
    } else if (self->hp == 2 && self->maxHp != 2) {
        x = D_80144BE8_bossCtl.frameCount & 0xF;
        if (x >= 8) {
            x = 0xF - x;
        }

        color = (x << 4) | 0x10000;
    } else if (self->hp < 2) {
        x = D_80144BFA_frameCount & 7;
        if (x >= 4) {
            x = 7 - x;
        }

        color = (x << 5) | 0x10000;
    }

    if (SpecterLand_Room56Boss_DrawPart_8013D1FC((Room56BossDrawPartActor *)self, &D_80143D00_partScale, color) != 0) {
        return;
    }

    if (self == &D_801444F8_bossParts1[0] || self == &D_801444F8_bossParts1[1] || self == &D_801444F8_bossParts1[4] || self == &D_801444F8_bossParts1[5]) {
        ApplyMatrixSV((MATRIX *)&D_800F4810_poseMat1, (SVECTOR *)self->verts + 10, &self->base);
        self->base.vx += D_800F4810_poseMat1.tx;
        self->base.vy += D_800F4810_poseMat1.ty;
        self->base.vz += D_800F4810_poseMat1.tz;
        self->tip = self->base;
    } else if (self == &D_801444F8_bossParts1[2] || self == &D_801444F8_bossParts1[3]) {
        m = &D_800F48B0_poseMat6;
        base = self->verts;
        ApplyMatrixSV((MATRIX *)m, (SVECTOR *)base + 104, &self->base);
        self->base.vx += m->tx;
        self->base.vy += m->ty;
        self->base.vz += m->tz;
        m += 3;
        ApplyMatrixSV((MATRIX *)m, (SVECTOR *)base + 144, &self->tip);
        self->tip.vx += m->tx;
        self->tip.vy += m->ty;
        self->tip.vz += m->tz;
    }
}

// ---- Charge sparks --------------------------------------------------------

void SpecterLand_Room56Boss_ClearChargeSparks_8013E070(void) {
    s32 i;

    for (i = 0x1F; i >= 0; i--) {
        D_80144FD8_chargeSparks[i].life = 0;
    }
}

// Called through a cast where the bytes need it: calls that pass 1 argument; unprototyped calls (no argument
// conversions).
void SpecterLand_Room56Boss_SpawnChargeSparks_8013E098(SVECTOR *pos, s16 unused1, s16 unused2) {
    Vec3u delta;
    Room56BossSpark *p;
    s32 i;
    s32 life;

    i = 0x1F;
    life = 6;

    for (; i >= 0; i--) {
        p = &D_80144FD8_chargeSparks[i];
        p->life = life;
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        p->delay = (D_800AE9D0_rand1 >> 8) & 3;
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        p->x = (u16)pos->vx + (((D_800AE9D0_rand1 >> 8) - 0x80) * 4);
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        p->y = (u16)pos->vy + (((D_800AE9D0_rand1 >> 8) - 0x80) * 4);
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        p->z = (u16)pos->vz + (((D_800AE9D0_rand1 >> 8) - 0x80) * 4);
        delta.x = (u16)pos->vx - p->x;
        delta.y = (u16)pos->vy - p->y;
        delta.z = (u16)pos->vz - p->z;
        p->vx = (s16) delta.x / 6;
        p->vy = (s16) delta.y / 6;
        p->vz = (s16) delta.z / 6;
    }
}

void SpecterLand_Room56Boss_UpdateChargeSparks_8013E22C(void) {
    SVECTOR v;
    u32 sxy0[1];
    s32 otz;
    u32 sxy1[1];
    Room56BossSpark *p;
    LineG2T *prim;
    u32 *ot;
    s32 i;
    s32 c;
    u32 tp;
    u32 xy1;

    for (i = 31; i >= 0; i--) {
        p = &D_80144FD8_chargeSparks[i];
        if (p->life != 0) {
            if (p->delay != 0) {
                p->delay--;
            } else {
                p->life--;
                p->x += p->vx;
                p->y += p->vy;
                p->z += p->vz;
            }
        }
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    prim = (LineG2T *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 31; i >= 0; i--) {
        p = &D_80144FD8_chargeSparks[i];
        if (p->life != 0 && p->delay == 0) {
            gte_ldv0(p);
            gte_rtps();
            gte_stsxy(sxy0);
            gte_stszotz(&otz);

            if ((u32)(otz - 1) >= 0xFFF) {
                break;
            }

            v.vx = p->x - p->vx * 2;
            v.vy = p->y - p->vy * 2;
            v.vz = p->z - p->vz * 2;
            gte_ldv0(&v);
            gte_rtps();
            gte_stsxy(sxy1);
            c = (-0x80 - p->life * 8) & 0xFF;
            setlen(prim, 5);
            tp = _get_mode(0, 1, getTPage(0, 1, 768, 256));
            prim->c0 = (c << 16) | (c << 7) | c | 0x52000000;
            prim->xy0 = sxy0[0];
            prim->c1 = 0;
            xy1 = sxy1[0];
            prim->tpage = tp;
            prim->xy1 = xy1;
            addPrim(&ot[otz], prim);
            prim++;
        }
    }

    D_800EC414_gamePrim = (u8 *)prim;
}

// ---- Zaps -----------------------------------------------------------------

void SpecterLand_Room56Boss_ClearZaps_8013E4A8(void) {
    Room56BossZap *p;
    s32 i;

    i = 15;
    p = D_801451D8_zaps;
    do {
        p->count = 0;
        i--;
        p++;
    } while (i >= 0);

    D_801452D8_nextZap = 0;
}

void SpecterLand_Room56Boss_SpawnZap_8013E4D0(Bytes8 *pos, s32 to) {
    Room56BossZap *e;
    u32 rnd;

    e = &D_801451D8_zaps[D_801452D8_nextZap];
    e->count = 7;
    e->unkD = 1;
    *(Bytes8 *)&e->from = *pos;
    e->to = (SVECTOR *)to;
    rnd = D_800AE9D0_rand1 * 5 + 1;
    D_800AE9D0_rand1 = rnd;
    e->seed = (rnd >> 4) & 0xFF0;
    D_801452D8_nextZap = (D_801452D8_nextZap + 1) % 16;
}

void SpecterLand_Room56Boss_DrawZaps_8013E564(void) {
    SVECTOR buf[9];
    SVECTOR a;
    SVECTOR b;
    Room56BossZap *e;
    SVECTOR *p;
    s32 i;
    s32 j;
    s32 k;
    s32 m;
    s32 span;
    s32 rx;
    s32 ry;
    s32 rz;
    u16 seed;

    i = 15;
    e = D_801451D8_zaps;
    span = 7;

    for (; i >= 0; i--, e++) {
        if (e->count != 0) {
            seed = e->seed;
            b = *e->to;
            a = e->from;
            p = buf;
            for (j = e->count; j > 0; p++, j--) {
                k = j - 1;
                m = span - k;
                p->vx = (a.vx * k + b.vx * m) / 7;
                p->vy = (a.vy * k + b.vy * m) / 7;
                p->vz = (a.vz * k + b.vz * m) / 7;

                if (j >= 2 && j < e->count) {
                    seed = seed * 5 + 1;
                    rx = ((s16)seed >> 8) - 0x80;
                    seed = seed * 5 + 1;
                    ry = ((s16)seed >> 8) - 0x80;
                    seed = seed * 5 + 1;
                    rz = ((s16)seed >> 8) - 0x80;
                    p->vx += rx / 2;
                    p->vy += ry / 2;
                    p->vz += rz / 2;
                }
            }

            Effect_DrawStrip_8006F430(buf, e->count, (struct TexInfo *)D_800B1C70_boltStripTex, 10);
            e->count = e->count - 1;
        }
    }
}

// ---- Beams ----------------------------------------------------------------

void SpecterLand_Room56Boss_ClearBeams_8013E7F8(void) {
    Room56BossBeam *p;
    s32 i;

    i = 3;
    p = D_801452E0_beams;
    do {
        p->state = ROOM56_BEAM_FREE;
        p++;
    } while (--i >= 0);
}

void SpecterLand_Room56Boss_FireBeam_8013E81C(u8 *self, u8 kind) {
    Room56BossBeam *s;
    s32 i;

    s = D_801452E0_beams;
    for (i = 3; i >= 0; i--, s++) {
        if (s->state == ROOM56_BEAM_FREE) {
            s->state = ROOM56_BEAM_CHARGING;
            s->kind = kind;
            s->timer = 0x40;
            s->from = (SVECTOR *)(self + offsetof(Room56BossPart, base));
            s->muzzle = (SVECTOR *)(self + offsetof(Room56BossPart, tip));
            ((void (*)())SpecterLand_Room56Boss_SpawnChargeSparks_8013E098)();

            if (D_80144BE8_bossCtl.phase != ROOM56_BOSS_PHASE_SECOND || s->kind != 0) {
                Sound_PlaySE_800878D0(0x92);
            }

            return;
        }
    }
}

void SpecterLand_Room56Boss_UpdateBeams_8013E8D4(void)
{
  SVECTOR pts[16];
  SVECTOR *pt;
  Room56BossBeam *s;
  s32 i;
  s32 k;
  u8 c;

  for (i = 3, s = D_801452E0_beams; i >= 0; i--, s++)
  {
    if (s->state == ROOM56_BEAM_FREE)
    {
      continue;
    }

    switch (s->state)
    {
      case ROOM56_BEAM_CHARGING:
        s->tail = *s->muzzle;
        s->pos = s->tail;
        s->width = 0x50;
        c = 0x40 - s->timer;
        Effect_DrawTexturedSphere_8006E614(&s->tail, s->timer * 24, s->kind + 3, ((c << 16) | (c << 8)) | c);
        s->timer = (s->timer * 3) / 4;
        if (s->timer != 0)
      {
        break;
      }

        s->vel.vx = s->tail.vx - s->from->vx;
        s->vel.vy = s->tail.vy - s->from->vy;
        s->vel.vz = s->tail.vz - s->from->vz;
        VectorNormalSS(&s->vel, &s->vel);
        s->vel.vx = s->vel.vx / 24;
        s->vel.vy = s->vel.vy / 24;
        s->vel.vz = s->vel.vz / 24;
        s->state = ROOM56_BEAM_FLYING;
        s->flight = 0;
        s->width = 0x16;

        if (s->kind == 0)
      {
        D_80144BE8_bossCtl.recoil = (D_80144BE8_bossCtl.recoilVel = -0x20);
        D_80144BE8_bossCtl.recoilAxis = 0;
      }

        Effect_Spawn_80069918(0x114 - s->kind, &s->tail);
        Effect_SpawnRings_800702E4(&s->tail, (RingEffect *)D_80143F6C_beamRings[s->kind], 1, 0, &s->vel);
        Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);

        if (s->kind == 0)
      {
        D_80144BE8_bossCtl.flashKind = 0;
        D_80144BE8_bossCtl.flashTimer = (((D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1) >> 8) & 7) + 9;
        Sound_PlaySE_800878D0(0x8F);
        Sound_PlaySE_800878D0(0x77);
        Sound_PlaySE_800878D0(0x93);
      }
      else
      {
        Sound_PlaySE_800878D0(0xA0);
      }
        break;

      case ROOM56_BEAM_FLYING:
        s->flight++;

        if (s->kind == 0)
      {
        if (D_80144BE8_bossCtl.phase == ROOM56_BOSS_PHASE_SECOND)
        {
          if (s->width < 0x5C)
          {
            s->width += 8;
          }

          Effect_Spawn_80069918(0x2F, &s->pos);
          Effect_DrawTexturedSphere_8006E614(&s->pos, (((D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1) >> 8) & 0x7F) + 0x50, 3, 0x606060);
        }
        else

          if (s->width < 0x2C)
        {
          s->width += 4;
        }
      }
      else

        if (s->width < 0x22)
      {
        s->width += 3;
      }

        s->pos.vx += s->vel.vx;
        s->pos.vy += s->vel.vy;
        s->pos.vz += s->vel.vz;
        Effect_SpawnFrom_8006974C(s->kind + 0xC8, (Vec3s *)&s->pos, D_80143F00_effectScripts, 0);

        // contact kind 6: this beam's own hit sphere touched a body (ends the beam)
        if (((s->pos.vy >= (-0x3000)) || (s->flight >= 0x20)) || ((s->shape != 0) && ((((CollisionShape *)s->shape)->contact >> 28) == CONTACT_ATTACK_LANDED)))
      {
        if ((((s->pos.vy - (-0x3020)) < 0) ? (-(s->pos.vy - (-0x3020))) : (s->pos.vy - (-0x3020))) < 0x100)
        {
          s->pos.vy = -0x3020;
        }

        s->state = ROOM56_BEAM_ENDED;
        s->timer = s->flight;
        Effect_Spawn_80069918(0x114 - s->kind, &s->pos);
        Effect_SpawnRings_800702E4(&s->pos, (RingEffect *)D_80143F6C_beamRings[s->kind], 1, 0, 0);

        if (s->kind == 1)
        {
          if ((((D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1) >> 8) & 3) < 3)
          {
            D_80144BE8_bossCtl.itemDropped = 1;
            SpecterLand_Room56Boss_DropItem_8013DA54(PTOI(s32, &s->pos));
          }

          if (((D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1) >> 8) & 1)
          {
            D_80144BE8_bossCtl.itemDropped = 1;
            SpecterLand_Room56Boss_DropItem_8013DA54(PTOI(s32, &s->pos));
          }
        }

        if ((D_80144BE8_bossCtl.phase == ROOM56_BOSS_PHASE_SECOND) && (s->kind == 0))
        {
          SpecterLand_Room56Boss_BreakFloorAt_80142528((s16 *)&s->pos);
        }
      }
      else
      {
        SpecterLand_Room56Boss_AddHitSphereNoAttack_8013D450(PTOI(int, s), PTOI(int, D_80144460_bossParts), 0x50, 0x200);
      }
        break;

      case ROOM56_BEAM_ENDED:
        s->tail.vx += s->vel.vx;
        s->tail.vy += s->vel.vy;
        s->tail.vz += s->vel.vz;
        s->width -= 10;
        if (s->width < 8)
      {
        s->width = 8;
      }

        if ((--s->timer) == 0)
      {
        s->state = ROOM56_BEAM_FREE;
      }
        break;

    }

  }

  for (i = 3, s = D_801452E0_beams; i >= 0; i--, s++)
  {
    if (s->state != ROOM56_BEAM_FREE)
    {
      pt = pts;
      *pt = s->tail;
      for (k = 16; k > 0; pt++, k--)
      {
        pt->vx = ((s->tail.vx * k) + (s->pos.vx * (16 - k))) / 16;
        pt->vy = ((s->tail.vy * k) + (s->pos.vy * (16 - k))) / 16;
        pt->vz = ((s->tail.vz * k) + (s->pos.vz * (16 - k))) / 16;
      }

      Effect_DrawStrip_8006F430(pts, 16, (struct TexInfo *)D_8014435C_beamTextures[s->kind], s->width);
    }
  }

}

// ---- Mortars and knockback ------------------------------------------------

void SpecterLand_Room56Boss_ClearMortars_8013F080(void) {
    s32 i;
    Room56BossMortar *ptr;

    i = 7;
    ptr = D_80145390_mortars;
    do {
        ptr->state = ROOM56_MORTAR_FREE;
        i--;
        ptr++;
    } while (i >= 0);
}

void SpecterLand_Room56Boss_LaunchMortar_8013F0A4(Room56BossPart *self) {
    Room56BossMortar *p;
    s32 i;
    u16 r;
    u16 off;
    u8 val;

    p = D_80145390_mortars;
    i = 7;
    val = ROOM56_MORTAR_RISING;

    for (; i >= 0; i--, p++) {
        if (p->state == ROOM56_MORTAR_FREE) {
            p->state = val;
            r = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = r;
            off = (r >> 8) + 0xFF80;
            p->x = self->tip.vx + off;
            p->y = self->tip.vy;
            r = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = r;
            off = (r >> 8) + 0xFF80;
            p->z = self->tip.vz + off;
            p->vx = 0;
            p->vz = 0;
            r = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = r;
            p->vy = 0xFFA0 - ((r >> 8) & 0x3F);
            Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &p->x);
            return;
        }
    }
}

void SpecterLand_Room56Boss_UpdateMortars_8013F198(void) {
    Room56BossMortar *p;
    s32 i;
    s16 t;
    SVECTOR ringPos;
    SVECTOR markPos;

    for (i = 7, p = D_80145390_mortars; i >= 0; i--, p++) {
        if (p->state == ROOM56_MORTAR_FREE) {
            continue;
        }

        switch (p->state) {
        case ROOM56_MORTAR_RISING:
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;

            if (p->y < -0x4200) {
                p->state = ROOM56_MORTAR_FALLING;
                p->vy = 0;
                p->x = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) * 12;
                p->z = ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) * 4 + 0x6CD;
                memset(&markPos, 0, 8);
                markPos.vx = p->x;
                markPos.vy = -0x3020;
                markPos.vz = p->z;
                ringPos = markPos;
                Effect_SpawnRings_800702E4(&ringPos, (RingEffect *)D_80144260_mortarMarkRing, 2, 0x14, 0);
            }
            break;
        case ROOM56_MORTAR_FALLING:
            p->x += p->vx;
            p->y += p->vy;
            t = p->vy;
            t += 7;
            p->vy = t;
            p->z += p->vz;

            if (t >= 0x80) {
                p->vy = 0x80;
            }

            if (p->y >= -0x3000) {
                p->y = -0x3020;
                p->state = ROOM56_MORTAR_LANDED;
                p->timer = 0x28;
                Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &p->x);
                Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
                Sound_PlaySE_800878D0(0x4D);
            }

            SpecterLand_Room56Boss_AddHitSphereNoAttack_8013D450(PTOI(int, p), PTOI(int, D_80144460_bossParts), 0x80, 0x200);
            break;
        case ROOM56_MORTAR_LANDED:
            if (--p->timer == 0) {
                p->state = ROOM56_MORTAR_FREE;

                if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 1) && D_80144BE8_bossCtl.itemDropped == 0) {
                    D_80144BE8_bossCtl.itemDropped = 1;
                    SpecterLand_Room56Boss_DropItem_8013DA54(PTOI(s32, &p->x));
                }
            }

            Effect_SpawnFrom_8006974C(0xCB, (Vec3s *)&p->x, D_80143F00_effectScripts, 0);
            Effect_SpawnFrom_8006974C(0xCC, (Vec3s *)&p->x, D_80143F00_effectScripts, 0);
            SpecterLand_Room56Boss_AddHitSphereNoAttack_8013D450(PTOI(int, p), PTOI(int, D_80144460_bossParts), 0x80, 0x200);
            break;
        }

        if (p->state != ROOM56_MORTAR_LANDED) {
            Effect_DrawTexturedSphere_8006E614((SVECTOR *)&p->x, (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x7F) + 0x40, 5, 0x404040);
            Effect_DrawTexturedSphere_8006E614((SVECTOR *)&p->x, (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F) + 0x30, 1, 0x404040);

            if (p->y >= -0x39FF) {
                p->y += 0x60;
                Effect_SpawnFrom_8006974C(0xCB, (Vec3s *)&p->x, D_80143F00_effectScripts, 0);
                Effect_SpawnFrom_8006974C(0xCC, (Vec3s *)&p->x, D_80143F00_effectScripts, 0);
                Effect_SpawnFrom_8006974C(0xCC, (Vec3s *)&p->x, D_80143F00_effectScripts, 0);
                p->y -= 0x60;
            }
        }
    }
}

void SpecterLand_Room56Boss_KnockbackPlayer_8013F598(Room56BossPart *self) {
    SVECTOR delta;
    SVECTOR ringPos;
    s32 dx;
    s32 dz;
    s32 nz;
    s16 cnt;

    if (D_80144BE8_bossCtl.knockTimer != 0) {
        dx = D_80144BE8_bossCtl.knockX;
        dz = D_80144BE8_bossCtl.knockZ;
        D_80144BE8_bossCtl.knockTimer--;
        D_800EC2A0_player.posX += dx;
        nz = D_800EC2A0_player.posZ + dz;
        D_800EC2A0_player.posZ = nz;
        D_80144BE8_bossCtl.knockX = dx * 7 / 8;
        D_80144BE8_bossCtl.knockZ = dz * 7 / 8;

        if (nz < 0x73A) {
            D_800EC2A0_player.posZ = 0x73A;
        }
    }

    delta.vx = D_800EC2A0_player.posX - self->posX;
    delta.vy = 0;
    delta.vz = D_800EC2A0_player.posZ - self->posZ;

    if (D_80144BE8_bossCtl.knockTimer == 0 && VectorNormalSS(&delta, &delta) <= 0x70E3F) {
        cnt = 0x14;

        if (D_80144BE8_bossCtl.phase == ROOM56_BOSS_PHASE_SECOND) {
            cnt = 4;
        }

        D_80144BE8_bossCtl.knockTimer = cnt;
        D_80144BE8_bossCtl.knockY = 0;
        D_80144BE8_bossCtl.knockX = delta.vx / 20;
        D_80144BE8_bossCtl.knockZ = delta.vz / 20;

        if (D_80144BE8_bossCtl.phase == ROOM56_BOSS_PHASE_FIRST) {
            ringPos.vy = -0x3000;
            ringPos.vx = 0;
            ringPos.vz = 0x10B8;
            Effect_SpawnRings_800702E4(&ringPos, (RingEffect *)D_8014420C_knockbackRing, 1, 0, 0);
            Effect_Spawn_80069918(EFFECT_FLASH_BLUE, D_800B4E48_playerBodyPoint);
            Sound_PlaySE_800878D0(0x82);
            Sound_PlaySE_800878D0(0x4B);
        }
    }
}

// ---- Drones ---------------------------------------------------------------

void SpecterLand_Room56Boss_SetDroneAnim_8013F75C(Room56BossDrone *obj, s32 idx) {
    if (obj->animIdx != idx) {
        obj->animIdx = idx;
        obj->animFrame = obj->anims[idx].start;
    }
}

void SpecterLand_Room56Boss_DetachPart_8013F78C(Room56BossPart *part, s16 velX, s16 velY, s16 velZ) {
    s16 dir[3];
    void *pos;

    pos = &part->base;
    part->velX = velX;
    part->velY = velY;
    part->velZ = velZ;
    part->attach = 2;
    part->fallFrames = 0;
    Effect_SpawnGlow_8006EDD8(pos, 0, 0x300, 0);
    dir[0] = ((D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1) >> 4) & 0xFF0;
    dir[1] = ((D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1) >> 4) & 0xFF0;
    dir[2] = ((D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1) >> 4) & 0xFF0;
    Effect_SpawnRings_800702E4(pos, (RingEffect *)D_80144068_impactRing, 1, 0, (SVECTOR *)dir);
    Effect_Spawn_80069918(EFFECT_RAYS_2, pos);
}

void SpecterLand_Room56Boss_InitDrones_8013F86C(void) {
    s32 i;
    Room56BossDrone *p;
    s32 a;
    s32 b;

    i = 0;
    p = D_80144AA8_drones;
    a = -0x3200;
    b = 0xBD2;
    do {
        SpecterLand_Room56Boss_BindPartModel_8013D000(8, (AnimTarget *)p, (u32 **)&p->anims);
        SpecterLand_Room56Boss_SetDroneAnim_8013F75C(p, 0);
        p->vel.pad = i * 0x41C - 0x20E;
        p->state = ROOM56_DRONE_STATE_HIDDEN;
        p->posX = (s16)(i * 0x41C - 0x20E);
        p->posY = a;
        p->posZ = b;
        p->timer = 0;
        i++;
        p++;
    } while (i < 2);
}

void SpecterLand_Room56Boss_DronesAppear_8013F930(void) {
    s32 i;
    Room56BossDrone *p = D_80144AA8_drones;
    for (i = 0; i < 2; i++, p++) {
        p->state = ROOM56_DRONE_STATE_APPEAR;
        p->timer = 0;
    }
}

void SpecterLand_Room56Boss_DronesAttack_8013F964(void) {
    Room56BossDrone *p;
    s32 i;
    u8 mode;

    mode = D_80144BF7_bossPhase;
    if (mode == 1) {
        p = &D_80144AA8_drones[0];

        if (D_800EC2C4_playerPosX > 0) {
            p++;
        }

        if (p->state == ROOM56_DRONE_STATE_HOVER) {
            p->state = ROOM56_DRONE_STATE_ATTACK;
            p->timer = 0;
            p->culled = mode;
        }
    } else {
        i = 0;
        p = &D_80144AA8_drones[0];

        for (; i < 2; i++) {
            if (p->state == ROOM56_DRONE_STATE_HOVER) {
                p->state = ROOM56_DRONE_STATE_ATTACK;
                p->timer = 0;
                p->culled = 1;
            }

            p++;
        }
    }
}

void SpecterLand_Room56Boss_ExplodeDrones_8013F9FC(void) {
    s32 i;
    s32 j;
    Room56BossDrone *p;

    i = 0;
    p = D_80144AA8_drones;
    do {
        Effect_Spawn_80069918(EFFECT_EXPLOSION, &p->base);
        Effect_SpawnGlow_8006EDD8((Bytes8 *)&p->base, 0, 0x200, 0);

        for (j = 0; j < 0xC; j++) {
            Effect_SpawnFrom_8006974C(0xCD, (Vec3s *)&p->base, D_80143F00_effectScripts, 0);
        }

        i++;
        p++;
    } while (i < 2);

    Sound_PlaySE_800878D0(0xBA);
}

void SpecterLand_Room56Boss_UpdateDrones_8013FAA4(void) {
    SVECTOR v;
    T4 t;
    Room56BossDrone *o;
    Room56BossAnimRange *r;
    s32 i;
    s32 k;
    u8 c;

    for (i = 0, o = D_80144AA8_drones; i < 2; i++, o++) {
        o->cur.vx = o->posX;
        o->cur.vy = o->posY;
        o->cur.vz = o->posZ;
        o->animFrame++;
        r = (Room56BossAnimRange *)(o->animIdx * 4 + PTOI(s32, o->anims));
        if (r->end < o->animFrame) {
            o->animFrame = r->start;
        }

        switch (o->state) {
        case ROOM56_DRONE_STATE_HIDDEN:
            break;
        case ROOM56_DRONE_STATE_APPEAR:
            if ((o->timer & 3) == 0) {
                v.vx = o->cur.vx + (((RAND() >> 8) - 0x80) << 3);
                v.vy = o->cur.vy - ((RAND() >> 5) & 0x7F8);
                v.vz = ((RAND() >> 5) & 0x7F8) + 0x7D2;
                SpecterLand_Room56Boss_SpawnZap_8013E4D0((Bytes8 *)&v, PTOI(s32, &o->cur));
            }

            if ((o->timer & 7) == 0) {
                Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &o->cur);
            }

            if (o->timer >= 9) {
                for (k = 0x14; k > 0; k--) {
                    Effect_Spawn_80069918(EFFECT_PUFF_LARGE, &o->cur);
                }

                Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &o->cur);
                Effect_SpawnRings_800702E4(&o->cur, (RingEffect *)D_80144014_blastRing, 1, 0, &o->dir);
                o->state = ROOM56_DRONE_STATE_MATERIALISE;
                o->timer = 0;
                Sound_PlaySE_800878D0(0x74);
            }
            break;
        case ROOM56_DRONE_STATE_MATERIALISE:
            if ((o->timer & 3) == 0) {
                Sound_PlaySE_800878D0(0x5B);
            }

            if (o->timer >= 0x1F) {
                o->state = ROOM56_DRONE_STATE_HOVER;
                o->vel.pad = i * 0xC58 - 0x62C;
                Sound_PlaySE_800878D0(0x2E);
            }

            if (o->timer < 0x14 && (o->timer & 3) == 0) {
                v.vx = o->cur.vx + (((RAND() >> 8) - 0x80) << 1);
                v.vy = o->cur.vy - (((RAND() >> 8) - 0x80) << 1);
                v.vz = ((RAND() >> 7) & 0x1FE) + 0xAD2;
                SpecterLand_Room56Boss_SpawnZap_8013E4D0((Bytes8 *)&v, PTOI(s32, &o->cur));
            }
            break;
        case ROOM56_DRONE_STATE_HOVER:
        default:
            if (((RAND2() >> 8) & 0x3F) < 3) {
                o->vel.vx = ((RAND() >> 8) - 0x80) / 2;
                o->vel.vy = ((RAND() >> 8) - 0x80) / 2;
                o->vel.vz = ((RAND() >> 8) - 0x80) / 2;
            }

            o->posX += o->vel.vx;
            o->posY += o->vel.vy;
            o->posZ += o->vel.vz;
            v.vx = o->vel.pad - o->posX;
            v.vy = -0x3300 - o->posY;
            v.vz = 0xBD2 - o->posZ;

            if (VectorNormalSS(&v, &v) > 0x4000) {
                o->posX += v.vx / 128;
                o->posY += v.vy / 128;
                o->posZ += v.vz / 128;
            }

            o->vel.vx = o->vel.vx * 63 / 64;
            o->vel.vy = o->vel.vy * 63 / 64;
            o->vel.vz = o->vel.vz * 63 / 64;
            break;
        case ROOM56_DRONE_STATE_ATTACK:
            if (o->culled == 0) {
                o->state = ROOM56_DRONE_STATE_CHARGE;
                SpecterLand_Room56Boss_SetDroneAnim_8013F75C(o, 1);
                o->timer = 0;
            }
            break;
        case ROOM56_DRONE_STATE_CHARGE:
            if (o->timer < 0x46 && ((RAND() >> 8) & 3) == 0) {
                Sound_PlaySE_800878D0(0x5B);
            }

            if (o->timer < 0x50 && (o->timer & 3) == 0) {
                v.vx = o->cur.vx + (((RAND() >> 8) - 0x80) << 1);
                v.vy = o->cur.vy - (((RAND() >> 8) - 0x80) << 1);
                v.vz = ((RAND() >> 7) & 0x1FE) + 0xAD2;
                SpecterLand_Room56Boss_SpawnZap_8013E4D0((Bytes8 *)&v, PTOI(s32, &o->cur));
            }

            if (o->timer == 0x50) {
                SpecterLand_Room56Boss_FireBeam_8013E81C((u8 *)o, 1);
                o->state = ROOM56_DRONE_STATE_FIRED;
                o->timer = 0;
            }
            break;
        case ROOM56_DRONE_STATE_FIRED:
            if (o->timer >= 0x3C) {
                o->state = ROOM56_DRONE_STATE_HOVER;
                SpecterLand_Room56Boss_SetDroneAnim_8013F75C(o, 0);
            }
            break;
        }

        if ((u8)(o->state - 4) < 2) {
            v.vx = D_800EC2A0_player.posX - o->posX;
            v.vy = -0x3320 - o->posY;
            v.vz = D_800EC2A0_player.posZ - o->posZ;
            VectorNormalSS(&v, &v);
            o->posX += v.vx / 256;
            o->posY += v.vy / 256;
            o->posZ += v.vz / 256;
        }

        v.vx = o->posX - o->vel.pad;
        v.vy = o->posY + 0x3300;
        v.vz = o->posZ - 0xBD2;

        if (VectorNormalSS(&v, &v) > 0x15F900) {
            o->posX = o->vel.pad + (v.vx * 75 >> 8);
            o->posY = (v.vy * 75 >> 8) - 0x3300;
            o->posZ = (v.vz * 75 >> 8) + 0xBD2;
        }

        if (o->posY > -0x3080) {
            o->posY = -0x3080;
        }

        if (o->state != ROOM56_DRONE_STATE_FIRED) {
            o->dir.vx = D_800EC2A0_player.posX - o->posX;
            o->dir.vy = D_800EC2A0_player.posY - o->posY;
            o->dir.vz = D_800EC2A0_player.posZ - o->posZ;
            VectorNormalSS(&o->dir, &o->dir);
            o->base.vx = o->posX;
            o->base.vy = o->posY;
            o->base.vz = o->posZ;
            o->tip.vx = o->posX + o->dir.vx / 64;
            o->tip.vy = o->posY + o->dir.vy / 64;
            o->tip.vz = o->posZ + o->dir.vz / 64;
        }

        switch (o->state) {
        case ROOM56_DRONE_STATE_HIDDEN:
        case ROOM56_DRONE_STATE_APPEAR:
            break;
        default:
            o->culled = SpecterLand_Room56Boss_DrawPart_8013D1FC((Room56BossDrawPartActor *)o, &D_80144384_droneScale, 0);
            Shadow_Draw_8001F624(&o->posX, -0x3010, 0x80, 0);
            break;
        case ROOM56_DRONE_STATE_MATERIALISE:
            c = (o->timer & 1) * 255;
            t = D_80143C50;

            if (o->timer < 8) {
                t.a = o->timer * 16;
                t.b = (8 - o->timer) * 4096 + 0x1000;
                t.c = 0x1000;
            }

            SpecterLand_Room56Boss_DrawPart_8013D1FC((Room56BossDrawPartActor *)o, &t, ((u8)~c << 16) | c);
            break;
        }

        o->timer++;
    }
}

// ---- Palette --------------------------------------------------------------

void SpecterLand_Room56Boss_CopyClutRowBD_80140498(s32 row) {
    u8 *prim;
    OtTagBuf *buf;
    RECT r;

    // empty do/while(0): keeps the global base load out of the prologue saves; needed for the byte match
    do {} while (0);
    prim = (u8 *)D_800EC410_game.prim;
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    r.x = 0x200;
    r.y = row + 0xBE;
    r.w = 0x10;
    r.h = 1;
    SetDrawMove(prim, &r, 0x200, 0xBD);
    addPrim(&buf->ot[0xFFF], prim);
    prim += sizeof(DR_MOVE);
    D_800EC410_game.prim = prim;
}

void SpecterLand_Room56Boss_CopyClutRowC1_80140564(s32 row) {
    u8 *prim;
    OtTagBuf *buf;
    RECT r;

    // empty do/while(0): keeps the global base load out of the prologue saves; needed for the byte match
    do {} while (0);
    prim = (u8 *)D_800EC410_game.prim;
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    r.x = 0x200;
    r.y = row + 0xC2;
    r.w = 0x10;
    r.h = 1;
    SetDrawMove(prim, &r, 0x200, 0xC1);
    addPrim(&buf->ot[0xFFF], prim);
    prim += sizeof(DR_MOVE);
    D_800EC410_game.prim = prim;
}

void SpecterLand_Room56Boss_SetPaletteFlash_80140630(s16 flash) {
    D_80144C0C_paletteFlash = flash;
}

void SpecterLand_Room56Boss_UpdatePaletteCycle_8014063C(void) {
    s32 val;

    if (D_80144BE8_bossCtl.paletteFlash == 0) {
        val = (D_800EC410_game.frame / 6) % 10;
    } else {
        D_80144BE8_bossCtl.paletteFlash = D_80144BE8_bossCtl.paletteFlash - 1;
        val = D_80144BE8_bossCtl.paletteFlash % 10;
    }

    if (val >= 5) {
        val = 9 - val;
    }

    SpecterLand_Room56Boss_CopyClutRowC1_80140564(val);
}

// ---- The fight ------------------------------------------------------------

void SpecterLand_Room56Boss_SetAnim_801406F8(s32 anim) {
    s16 temp;

    if (D_80144BE8_bossCtl.anim != anim) {
        D_80144BE8_bossCtl.anim = anim;
        temp = D_80144BE8_bossCtl.animTable[anim].start;
        D_80144BE8_bossCtl.animPlaying = 1;
        D_80144BE8_bossCtl.animHold = 0;
        D_80144BE8_bossCtl.animFrame = temp;
    }
}

void SpecterLand_Room56Boss_AdvanceAnim_80140738(void) {
    u16 prev;
    u16 frame;
    Room56BossAnimRange *entry;

    prev = D_80144BE8_bossCtl.animFrame;
    frame = prev + 1;
    D_80144BE8_bossCtl.animFrame = frame;
    entry = (Room56BossAnimRange *)((D_80144BE8_bossCtl.anim * 4) + PTOI(u32, D_80144BE8_bossCtl.animTable));
    if (frame == entry->end) {
        D_80144BE8_bossCtl.animPlaying = 0;
    }

    if (entry->end < frame) {
        if (D_80144BE8_bossCtl.animHold == 1) {
            D_80144BE8_bossCtl.animFrame = prev;
            return;
        }

        D_80144BE8_bossCtl.animFrame = entry->start;
    }
}

void SpecterLand_Room56Boss_SelectArm_801407B4(s32 arm) {
    if (D_80144460_bossParts[arm + 3].attach != 1) {
        arm ^= 1;
    }

    D_80144BE8_bossCtl.arm = arm;
    D_80144BE8_bossCtl.armPart = &D_80144460_bossParts[arm + 3];
}

// Burst of 20 effect-0xCA particles (D_80143F00_effectScripts template) at the fixed point D_80143C7C_burstPoint, Camera_Shake(1), SE 0x28 and 0x80. Callers: StartDroneAttack, Update (on a random half of the phase-1 attack picks, and at timer 0x14 of the arm-exposed state 10) and UpdatePhase2 (each charge start in states 0 and 2, and state 4 -> 5).
void SpecterLand_Room56Boss_FixedPointBurst_8014081C(void) {
    Bytes8 pos;
    s32 i;

    pos = D_80143C7C_burstPoint;

    for (i = 0; i < 20; i++) {
        Effect_SpawnFrom_8006974C(0xCA, (Vec3s *)&pos, D_80143F00_effectScripts, 0);
    }

    Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
    Sound_PlaySE_800878D0(0x28);
    Sound_PlaySE_800878D0(0x80);
}

void SpecterLand_Room56Boss_ReturnToIdle_801408AC(s32 base, s32 range) {
    u16 r;

    D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_IDLE;
    SpecterLand_Room56Boss_SetAnim_801406F8(0); // SetAnim takes an s32 anim: this is anim 0
    r = (D_800AE9D0_rand1 * 5) + 1;
    D_80144BE8_bossCtl.timer = base + (((r >> 8) * range) >> 8);
    D_800AE9D0_rand1 = r;
}

void SpecterLand_Room56Boss_StartDroneAttack_8014092C(void) {
    s16 sp[4];
    Room56BossPart *p;

    p = D_80144460_bossParts;
    D_80144BF4_bossState = ROOM56_BOSS_STATE_DRONE_ATTACK;
    SpecterLand_Room56Boss_SetAnim_801406F8(1);
    SpecterLand_Room56Boss_FixedPointBurst_8014081C();
    sp[1] = -0x3300;
    sp[0] = 0;
    sp[2] = 0xEB8;
    Effect_SpawnRings_800702E4((SVECTOR *)sp, (RingEffect *)D_80143F18_facingRing, 1, 0, &p->dir);
    Sound_PlaySE_800878D0(0x81);
    Sound_PlaySE_800878D0(0x82);
}

void SpecterLand_Room56Boss_ExposeArm_801409AC(void) {
    D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_ARM_DOWN;
    D_80144BE8_bossCtl.timer = 0x5A;
    SpecterLand_Room56Boss_SetAnim_801406F8(D_80144BE8_bossCtl.arm + 9);
    Effect_SpawnRings_800702E4(&D_80144BE8_bossCtl.armPart->tip, (RingEffect *)&D_80143F18_facingRing, 1, 0, &D_80144BE8_bossCtl.armPart->dir);
    Sound_PlaySE_800878D0(0x27);
    Sound_PlaySE_800878D0(0x28);
}

// Only caller is in segment 0B7000 (loaded at 0x80144000 with this overlay), room 0x56's mechanism 0 update.
void SpecterLand_Room56Boss_StartFight_80140A20(void) {
    SpecterLand_Room56Boss_StartDroneAttack_8014092C();
    D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_START;
    D_80144BE8_bossCtl.timer = 0;
    D_80144BE8_bossCtl.dormant = 0;
    SpecterLand_Room56Boss_SetPaletteFlash_80140630(0x32);
}

// Phase 1: a 7-part body whose two arms (parts 3/4) fire beams, launch mortars and slam; each arm tip takes 2 attack hits, only while exposed (states 10/11). With both arms gone the body explodes into phase 2 (SpecterLand_Room56Boss_UpdatePhase2).
void SpecterLand_Room56Boss_Update_80140A60(void) {
    // Effect points named by each slot's main use; states reuse the slots, and a memset/fill/copy builds a point in one slot and copies it into another before the call.
    SVECTOR fxOrigin;
    SVECTOR tipPos;
    SVECTOR blastPos;
    SVECTOR ringDir;
    SVECTOR toPlayer;
    SVECTOR *v;
    Room56BossPart *o;
    Room56BossPart *p0;
    Room56BossCtl *c;
    Room56BossPart *arm6;
    Room56BossPart *arm7;
    Room56BossTipBox *q;
    SVECTOR *pv;
    SVECTOR *pv6;
    SVECTOR *pv7;
    CollisionShape *h;
    s32 i;
    s32 j;
    s32 n;
    s32 k2;
    u8 k;
    u8 prev;

    #ifdef APE_NATIVE
    v = (SVECTOR *)(uintptr_t)psx_scratchpad;
    #else
    v = (SVECTOR *)0x1F800000;
    #endif

    if (D_80144BE8_bossCtl.phase == ROOM56_BOSS_PHASE_SECOND) {
        if (D_80144BE8_bossCtl.dormant == 0) {
            SpecterLand_Room56Boss_UpdatePhase2_80142C40();
        }

        return;
    }

    switch (D_80144BE8_bossCtl.state) {
    case ROOM56_BOSS_STATE_START:
        if (++D_80144BE8_bossCtl.timer < 0x30 && (D_80144BE8_bossCtl.timer % 8) == 0) {
            Sound_PlaySE_800878D0(0x6A);
        }

        if (D_80144BE8_bossCtl.animPlaying == 0) {
            SpecterLand_Room56Boss_ReturnToIdle_801408AC(0x1E, 0xA);
        }

        if (D_80144BE8_bossCtl.timer == 0x32) {
            SpecterLand_Room56Boss_DronesAppear_8013F930();
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
            Sound_PlaySE_800878D0(0xC);
            Sound_PlaySE_800878D0(0x80);
        }
        break;
    case ROOM56_BOSS_STATE_IDLE:
        SpecterLand_Room56Boss_SetAnim_801406F8(0);

        if (D_80144BE8_bossCtl.dormant == 0 && --D_80144BE8_bossCtl.timer == 0) {
            c = &D_80144BE8_bossCtl;
            prev = c->lastAttack;

            for (n = 0x40; n > 0; n--) {
                k = (RND() >> 8) & 3;
                if (prev != k) {
                    break;
                }
            }

            SpecterLand_Room56Boss_SelectArm_801407B4(c->arm ^ 1);

            if ((D_80144460_bossParts[3].attach != 1 || D_80144460_bossParts[4].attach != 1) && k == 2) {
                k = 0;
            }

            D_80144BE8_bossCtl.lastAttack = k;
            D_80144BE8_bossCtl.itemDropped = 0;
            SpecterLand_Room56Boss_SetPaletteFlash_80140630(0x1E);

            switch (k) {
            case 0:
                SpecterLand_Room56Boss_SetAnim_801406F8(D_80144BE8_bossCtl.arm + 3);
                D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_BEAMS;
                Sound_PlaySE_800878D0(0x74);
                Sound_PlaySE_800878D0(0x8E);
                break;
            case 1:
                SpecterLand_Room56Boss_SetAnim_801406F8(D_80144BE8_bossCtl.arm + 5);
                D_80144BE8_bossCtl.animHold = 1;
                D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_MORTAR_CHARGE;
                D_80144BE8_bossCtl.timer = 0;
                Sound_PlaySE_800878D0(0x74);
                Sound_PlaySE_800878D0(0x8E);
                break;
            case 2:
                SpecterLand_Room56Boss_SetAnim_801406F8(2);
                D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_SLAM;
                Sound_PlaySE_800878D0(0x82);
                break;
            case 3:
                SpecterLand_Room56Boss_StartDroneAttack_8014092C();
                D_80144BE8_bossCtl.timer = 0;
                break;
            }

            if ((RND() >> 8) & 1) {
                SpecterLand_Room56Boss_FixedPointBurst_8014081C();
            }

            SpecterLand_Room56Boss_CopyClutRowBD_80140498(2);
        }
        break;
    case ROOM56_BOSS_STATE_DRONE_ATTACK:
        D_80144BE8_bossCtl.timer++;

        if (D_80144BE8_bossCtl.animPlaying == 0) {
            SpecterLand_Room56Boss_ReturnToIdle_801408AC(0x46, 0x1E);
        }

        if (D_80144BE8_bossCtl.timer < 0x30 && (D_80144BE8_bossCtl.timer % 8) == 0) {
            Sound_PlaySE_800878D0(0x6A);
        }

        if (D_80144BF8_stateTimer == 0x1E) {
            SpecterLand_Room56Boss_DronesAttack_8013F964();
        }
        break;
    case ROOM56_BOSS_STATE_SLAM:
        if (++D_80144BE8_bossCtl.timer < 0x2D) {
            for (i = 0; i < 2; i++) {
                *v = D_80144460_bossParts[i + 3].tip;
                Effect_Spawn_80069918(EFFECT_PUFF_LARGE, v);

                if (((RND() >> 8) & 3) == 0) {
                    Effect_SpawnChunks_80070310(v, (ChunkParams *)D_80144378_armChunks);
                }
            }
        } else if (D_80144BE8_bossCtl.timer == 0x2D) {
            for (j = 0; j < 2; j++) {
                *v = D_80144460_bossParts[j + 3].tip;
                v->vy = -0x3010;
                Effect_SpawnRingsStep_80070190(v, (RingEffect *)D_80144164_slamRing, 2, 1, 2, 0);
                v->vy += 0x80;
                Effect_SpawnChunks_80070310(v, (ChunkParams *)D_8014436C_slamChunks);
            }

            for (j = 0; j < 0x30; j++) {
                v->vx = ((RND() >> 8) - 0x7F) << 4;
                v->vy = -0x3000;
                v->vz = 0xEB8 - ((RND() >> 5) & 0x7F8);
                Effect_Spawn_80069918(EFFECT_PUFF_LARGE, v);
            }

            v->vy = -0x3000;
            v->vx = 0;
            v->vz = 0xADC;
            SpecterLand_Room56Boss_SpawnShardBurst_8013D4A4(v);
            Camera_Shake_80048A20(CAMERA_SHAKE_LARGE);
            Sound_PlaySE_800878D0(0x80);
            Sound_PlaySE_800878D0(0x79);
            Sound_PlaySE_800878D0(0x60);
            SpecterLand_Room56Boss_RumbleStrong_8013D9DC();
        }

        if (D_80144BE8_bossCtl.timer >= 0x35) {
            SpecterLand_Room56Boss_RumbleWeak_8013DA04();
        }

        if (D_80144BE8_bossCtl.animPlaying == 0) {
            SpecterLand_Room56Boss_ReturnToIdle_801408AC(0x28, 0x14);
        }
        break;
    case ROOM56_BOSS_STATE_BEAMS:
        D_80144BE8_bossCtl.animHold = 1;

        if ((u16)RND() >> 8 < 0x20) {
            SpecterLand_Room56Boss_FireBeam_8013E81C((u8 *)D_80144BE8_bossCtl.armPart, 0);
        }

        if (D_80144BE8_bossCtl.animPlaying == 0) {
            SpecterLand_Room56Boss_ExposeArm_801409AC();
        }
        break;
    case ROOM56_BOSS_STATE_MORTAR_CHARGE:
        arm6 = D_80144BE8_bossCtl.armPart;
        D_80144BE8_bossCtl.timer++;
        pv6 = &arm6->tip;

        if (D_80144BE8_bossCtl.timer & 1) {
            { u8 cc = D_80144BE8_bossCtl.timer * 2 + 0x20; Effect_DrawTexturedSphere_8006E614(pv6, D_80144BE8_bossCtl.timer * 24, 5, (cc << 16) | (cc << 8) | cc); }
        }

        if (!(D_80144BE8_bossCtl.timer & 1)) {
            v->vx = pv6->vx + (((u16)RND() >> 8) - 0x80) * 16;
            v->vy = pv6->vy + (((u16)RND() >> 8) - 0x80) * 16;
            v->vz = pv6->vz + (((u16)RND() >> 8) - 0x80) * 16;
            SpecterLand_Room56Boss_SpawnZap_8013E4D0((Bytes8 *)v, PTOI(s32, pv6));
            D_80144BE8_bossCtl.flashKind = 1;
            D_80144BE8_bossCtl.flashTimer = ((RND() >> 8) & 7) + 9;
        }

        if (!(D_80144BE8_bossCtl.timer & 1)) {
            Sound_PlaySE_800878D0(0x58);
        }

        if (D_80144BE8_bossCtl.animPlaying == 0) {
            D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_MORTAR_LAUNCH;
            D_80144BE8_bossCtl.timer = (((RND() >> 8) & 3) + 4) * 4;
        }
        break;
    case ROOM56_BOSS_STATE_MORTAR_LAUNCH:
        D_80144BE8_bossCtl.timer--;
        arm7 = D_80144BE8_bossCtl.armPart;
        pv7 = &arm7->tip;

        if ((D_80144BE8_bossCtl.timer & 3) == 0) {
            SpecterLand_Room56Boss_LaunchMortar_8013F0A4(arm7);
            D_80144BE8_bossCtl.recoilVel = -0x18;
            D_80144BE8_bossCtl.recoil = -0x18;
            D_80144BE8_bossCtl.recoilAxis = 1;
            v->vx = pv7->vx + (((u16)RND() >> 8) - 0x80) * 4;
            v->vy = pv7->vy + (((u16)RND() >> 8) - 0x80) * 4;
            v->vz = pv7->vz + (((u16)RND() >> 8) - 0x80) * 4;
            SpecterLand_Room56Boss_SpawnZap_8013E4D0((Bytes8 *)v, PTOI(s32, pv7));
            Sound_PlaySE_800878D0(0x77);
        }

        if (D_80144BE8_bossCtl.timer == 0) {
            D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_MORTAR_RECOVER;
            SpecterLand_Room56Boss_SetAnim_801406F8(D_80144BE8_bossCtl.arm + 7);
            D_80144BE8_bossCtl.animHold = 1;
        }
        break;
    case ROOM56_BOSS_STATE_MORTAR_RECOVER:
        if (D_80144BEE_animBusy == 0) {
            SpecterLand_Room56Boss_ReturnToIdle_801408AC(0x1E, 0x3C);
        }
        break;
    case ROOM56_BOSS_STATE_ARM_DOWN:
        if (--D_80144BE8_bossCtl.timer == 0x43) {
            SpecterLand_Room56Boss_CopyClutRowBD_80140498(0);
        }

        if (D_80144BE8_bossCtl.timer == 0x14) {
            SpecterLand_Room56Boss_FixedPointBurst_8014081C();
        }

        if (D_80144BE8_bossCtl.timer == 0) {
            SpecterLand_Room56Boss_SetAnim_801406F8(D_80144BE8_bossCtl.arm + 0xD);
            D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_ARM_RAISE;
            SpecterLand_Room56Boss_CopyClutRowBD_80140498(1);
        }
        break;
    case ROOM56_BOSS_STATE_ARM_RAISE:
        if (D_80144BEE_animBusy == 0) {
            SpecterLand_Room56Boss_ReturnToIdle_801408AC(0x1E, 0x3C);
        }
        break;
    case ROOM56_BOSS_STATE_ARM_HIT:
        if (D_80144BE8_bossCtl.animPlaying == 0 && D_80144BE8_bossCtl.hitTimer == 0) {
            SpecterLand_Room56Boss_ReturnToIdle_801408AC(0x3C, 0x3C);
        }
        break;
    case ROOM56_BOSS_STATE_ARMS_GONE:
        if (--D_80144BE8_bossCtl.timer == 0) {
            fxOrigin.vy = -0x3300;
            fxOrigin.vx = 0;
            fxOrigin.vz = 0xEB8;
            Effect_Spawn_80069918(EFFECT_FLASH_YELLOW, &fxOrigin);
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&fxOrigin, 0, 0x3E8, 0);
            SpecterLand_Room56Boss_SpawnShardBurst_8013D4A4(&fxOrigin);
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
            memset(&blastPos, 0, 8);
            blastPos.vx = D_800EC2A0_player.posX - fxOrigin.vx;
            blastPos.vy = D_800EC2A0_player.posY - fxOrigin.vy;
            blastPos.vz = D_800EC2A0_player.posZ - fxOrigin.vz;
            tipPos = blastPos;
            Effect_SpawnRings_800702E4(&fxOrigin, (RingEffect *)D_80144014_blastRing, 1, 0, &tipPos);
            Sound_PlaySE_800878D0(0x82);
            Sound_PlaySE_800878D0(0xBA);
            SpecterLand_Room56Boss_DetachPart_8013F78C(&D_80144460_bossParts[1], 0x1E, -0x94, -0x1E);
            SpecterLand_Room56Boss_DetachPart_8013F78C(&D_80144460_bossParts[2], -0x19, -0x41, -0x28);
            SpecterLand_Room56Boss_DetachPart_8013F78C(&D_80144460_bossParts[5], 0x1C, -0x6E, -0x3C);
            SpecterLand_Room56Boss_DetachPart_8013F78C(&D_80144460_bossParts[6], -0x24, -0x50, -0xC);
            Sound_PlaySE_800878D0(0x79);
            D_80144BE8_bossCtl.timer = 0x3C;
            D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_BODY_BREAKS;
            p0 = D_80144460_bossParts;
            SpecterLand_Room56Boss_BindPartModel_8013D000(7, (AnimTarget *)p0, (u32 **)(&p0->animTable));
            D_80144BE8_bossCtl.animTable = p0->animTable;
            D_80144BE8_bossCtl.animFrame = D_80144BE8_bossCtl.animTable->start;
            D_80144BE8_bossCtl.animHold = 0;
            SpecterLand_Room56Boss_RumbleStrong_8013D9DC();
        }
        break;
    case ROOM56_BOSS_STATE_BODY_BREAKS:
        if (--D_80144BE8_bossCtl.timer == 0) {
            blastPos.vy = -0x3370;
            blastPos.vx = 0;
            blastPos.vz = 0xEB8;
            Effect_Spawn_80069918(EFFECT_FLASH_YELLOW, &blastPos);
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&blastPos, 0, 0x640, 0);
            SpecterLand_Room56Boss_SpawnShardBurst_8013D4A4(&blastPos);
            Effect_Spawn_80069918(EFFECT_RAYS_2, &blastPos);
            Camera_Shake_80048A20(CAMERA_SHAKE_LARGE);
            SpecterLand_Room56Boss_RumbleStrong_8013D9DC();
            memset(&toPlayer, 0, 8);
            toPlayer.vx = D_800EC2A0_player.posX - blastPos.vx;
            toPlayer.vy = D_800EC2A0_player.posY - blastPos.vy;
            toPlayer.vz = D_800EC2A0_player.posZ - blastPos.vz;
            ringDir = toPlayer;
            Effect_SpawnRings_800702E4(&blastPos, (RingEffect *)D_80144014_blastRing, 1, 0, &ringDir);
            Sound_PlaySE_800878D0(0x82);
            Sound_PlaySE_800878D0(0xBA);
            D_801444A4_bodyRadius = 0xC8;
            SpecterLand_Room56Boss_StartPhase2_80141F70();
        }
        break;
    }

    SpecterLand_Room56Boss_AdvanceAnim_80140738();

    for (i = 0, o = D_80144460_bossParts; i < 7; i++, o++) {
        o->animFrame = D_80144BE8_bossCtl.animFrame;

        if (i == 0) {
            SpecterLand_Room56Boss_UpdatePart_8013DD44(o);
            o->posY = -0x3000;
            o->posX = 0;
            o->posZ = 0x10B8;
            continue;
        }

        if (o->attach == 2) {
            o->animFrame = 2;
            o->posX += o->velX;
            o->posY += o->velY;
            o->posZ += o->velZ;
            o->velY += 0xB;
            Effect_Spawn_80069918(EFFECT_PUFF_LARGE, &o->base);

            if (D_80144BE8_bossCtl.frameCount & 1) {
                Effect_SpawnFrom_8006974C(0xCD, (Vec3s *)&o->base, D_80143F00_effectScripts, 0);
            }

            if (o->velY > 0 && o->posY >= -0x2DFF) {
                o->attach = 0;
                *v = o->tip;
                v->vy = -0x3010;

                if ((u32)(i - 3) < 2) {
                    for (j = 0; j < 3; j++) {
                        Items_Drop_80083B78(ITEM_COOKIE, v, 3, 0);
                    }

                    for (j = 0; j < 2; j++) {
                        Items_Drop_80083B78(ITEM_ENERGY_CHIP, v, 3, 0);
                    }

                    Items_Drop_80083B78(ITEM_ENERGY_CHIP_5, v, 3, 0);
                }

                SpecterLand_Room56Boss_SpawnShardBurst_8013D4A4(v);
                v->vy -= ((u16)RND() >> 9) + 0x60;
                Effect_SpawnRings_800702E4(v, D_801440BC_partLandRing, 1, (RND() >> 8) & 7, 0);
                v->vy -= 0x60;
                Effect_SpawnRings_800702E4(v, &D_801440BC_partLandRing[-1], 2, (RND() >> 8) & 3, 0); // = D_80144068_impactRing
                Effect_SpawnGlow_8006EDD8((Bytes8 *)v, 0, 0x578, 0);
                Effect_Spawn_80069918(EFFECT_RAYS_2, &o->base);

                for (j = 0; j < 0xF; j++) {
                    Effect_SpawnFrom_8006974C(0xCD, (Vec3s *)v, D_80143F00_effectScripts, 0);
                }

                Camera_Shake_80048A20(CAMERA_SHAKE_LARGE);
                Sound_PlaySE_800878D0(0xBA);
                SpecterLand_Room56Boss_RumbleStrong_8013D9DC();

                if ((u32)(D_80144BE8_bossCtl.state - 0xD) >= 2 && D_80144460_bossParts[3].attach == 0 && D_80144460_bossParts[4].attach == 0) {
                    D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_ARMS_GONE;
                    D_80144BE8_bossCtl.timer = 0x1E;
                }
            }

            v->vx = 0xB;
            v->vy = 0;
            v->vz = 0;
            RotMatrix(v, (MATRIX *)(v + 1));
            ApplyMatrixSV((MATRIX *)(v + 1), &o->dir, &o->dir);
            pv = &o->dir;
            VectorNormalSS(pv, pv);
            o->fallFrames++;
        }

        if (o->attach == 1) {
            o->posY = -0x3000;
            o->posX = 0;
            o->posZ = 0x10B8;
        }

        if (o->attach != 0) {
            SpecterLand_Room56Boss_UpdatePart_8013DD44(o);
        }
    }

    for (i = 0, q = D_80144888_armTipBoxes, o = &D_80144460_bossParts[3]; i < 2; i++, o++, q++) {
        if (o->attach != 1) {
            fxOrigin.vx = q->stump.vx + (((u16)RND() >> 8) + 0xFF80);
            fxOrigin.vy = q->stump.vy + (((u16)RND() >> 8) + 0xFF80);
            fxOrigin.vz = q->stump.vz + (((u16)RND() >> 8) + 0xFF80);

            if (((RND() >> 8) & 7) == 0) {
                SpecterLand_Room56Boss_SpawnZap_8013E4D0((Bytes8 *)&fxOrigin, PTOI(s32, &q->stump));
            }

            if (!((RND() >> 8) & 1)) {
                Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &fxOrigin);
                Effect_Spawn_80069918(0x31, &fxOrigin);
            }

            if (D_80144BE8_bossCtl.frameCount & 1) {
                Effect_DrawTexturedSphere_8006E614(&q->stump, ((u16)RND() >> 9) | 0x80, 0, 0x303030);
            }
        }

        if (o->hp != 0 && D_80144BE8_bossCtl.hitTimer == 0) {
            q->posX = o->tip.vx;
            q->posY = o->tip.vy + 0x50;
            q->posZ = o->tip.vz;

            if ((q->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
                h = Collision_GetShape_800721D0(*(u16 *)&q->contact & 0xFFF);
                k2 = Collision_GetType_80072214(*(u16 *)&o->contact & 0xFFF);

                if (o != D_80144BE8_bossCtl.armPart || (h->attack & 0xFF00) == 0xD00 || (h->attack & 0xFF00) == 0xF00
                    || (u32)(D_80144BE8_bossCtl.state - 0xA) >= 2 || k2 != 1) {
                    D_80144BE8_bossCtl.hitTimer = 0xC;
                    Effect_Spawn_80069918(EFFECT_RAYS_2, &o->tip);
                    Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
                    Sound_PlaySE_800878D0(0x60);
                    SpecterLand_Room56Boss_RumbleStrong_8013D9DC();
                } else {
                    memset(&blastPos, 0, 8);
                    blastPos.vx = o->tip.vx;
                    blastPos.vy = o->tip.vy;
                    blastPos.vz = o->tip.vz;
                    tipPos = blastPos;
                    SpecterLand_Room56Boss_SetAnim_801406F8(i + 0xB);
                    D_80144BE8_bossCtl.hitTimer = 0x1E;
                    D_80144BE8_bossCtl.state = ROOM56_BOSS_STATE_ARM_HIT;
                    Effect_Spawn_80069918(EFFECT_FLASH_YELLOW, &tipPos);
                    Effect_SpawnGlow_8006EDD8((Bytes8 *)&tipPos, 0, 0x300, 0);
                    SpecterLand_Room56Boss_SpawnShardBurst_8013D4A4(&tipPos);
                    Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
                    memset(&ringDir, 0, 8);
                    ringDir.vx = D_800EC2A0_player.posX - tipPos.vx;
                    ringDir.vy = D_800EC2A0_player.posY - tipPos.vy;
                    ringDir.vz = D_800EC2A0_player.posZ - tipPos.vz;
                    blastPos = ringDir;
                    Effect_SpawnRings_800702E4(&tipPos, (RingEffect *)D_80144014_blastRing, 1, 0, &blastPos);
                    Sound_PlaySE_800878D0(0x4D);
                    Sound_PlaySE_800878D0(0x82);
                    SpecterLand_Room56Boss_SetPaletteFlash_80140630(0x32);
                    SpecterLand_Room56Boss_RumbleStrong_8013D9DC();

                    if (--o->hp == 0) {
                        Collision_Remove_80072078((CollisionShape *)&q->posX);
                        SpecterLand_Room56Boss_DetachPart_8013F78C(o, i * -0x28 + 0x14, -0x50, -8);
                        Sound_PlaySE_800878D0(0x79);
                    }
                }
            }
        }
    }

    if (D_80144BE8_bossCtl.hitTimer != 0) {
        D_80144BE8_bossCtl.hitTimer--;
    }

    if (D_80144BE8_bossCtl.flashTimer != 0) {
        D_80144BE8_bossCtl.flashTimer--;
    }

    D_80144BE8_bossCtl.frameCount++;
    SpecterLand_Room56Boss_UpdateDrones_8013FAA4();
    SpecterLand_Room56Boss_UpdateBeams_8013E8D4();
    SpecterLand_Room56Boss_UpdateMortars_8013F198();
    SpecterLand_Room56Boss_UpdateShards_8013D60C();
    SpecterLand_Room56Boss_UpdateChargeSparks_8013E22C();
    SpecterLand_Room56Boss_DrawZaps_8013E564();
    SpecterLand_Room56Boss_UpdatePaletteCycle_8014063C();
    SpecterLand_Room56Boss_KnockbackPlayer_8013F598(D_80144460_bossParts);
}

// ---- Phase 2 --------------------------------------------------------------

void SpecterLand_Room56Boss_StartPhase2_80141F70(void) {
    Room56BossPart *a;
    Room56BossCtl *s;

    a = &D_80144A10_coreBox;
    a->unk88 = 0;
    a->posX = 0;
    a->posY = -0x3200;
    a->posZ = 0xF28;
    a->dir.vx = 0;
    a->dir.vy = 0;
    a->dir.vz = -0x1000;
    Collision_Set_80071EA4(5, (CollisionShape *)&a->posX, (CollisionOwner *)a);
    a->collFlags = -0x4000;
    a->radius = 0x100;
    a->height = 0x100;
    a->hitWord = 0;
    a = &D_80144978_phase2Body;
    SpecterLand_Room56Boss_BindPartModel_8013D000(7, (AnimTarget *)a, (u32 **)&a->animTable);
    a->maxHp = 3;
    a->hp = 3;
    a->attach = 1;
    a->unk8D = 0;
    a->unk88 = 0;
    a->posX = 0;
    a->posY = -0x3000;
    a->posZ = 0x10B8;
    a->radius = 0x200;
    a->dir.vx = 0;
    a->dir.vy = 0;
    a->dir.vz = -0x1000;
    a->base.vx = 0;
    a->base.vy = -0x3200;
    a->base.vz = 0xEB8;
    a->tip.vx = 0;
    a->tip.vy = -0x3100;
    a->tip.vz = 0xEB8;
    s = &D_80144BE8_bossCtl;
    s->phase = ROOM56_BOSS_PHASE_SECOND;
    s->animTable = a->animTable;
    s->state = ROOM56_BOSS_P2_STATE_IDLE;
    SpecterLand_Room56Boss_SetAnim_801406F8(0);
    s->recoil = 0;
    s->hitTimer = 0;
    s->timer = 0x5A;
    s->flashTimer = 0;
    s->frameCount = 0;
    s->itemDropped = 0;
    s->phase2BodyGone = 0;
    SpecterLand_Room56Boss_RestoreFloor_801423E8();
    SpecterLand_Room56Boss_InitFloorPieces_801428A4();
}

void SpecterLand_Room56Boss_DrawPhase2Body_801420BC(Room56BossPart *self) {
    s32 color;
    s32 x;

    if (D_80144BE8_bossCtl.phase2BodyGone != 0) {
        return;
    }

    if (D_80144BE8_bossCtl.recoil != 0) {
        if (D_80144BE8_bossCtl.recoilAxis == 0) {
            self->posZ -= D_80144BE8_bossCtl.recoil;
        } else {
            self->posY -= D_80144BE8_bossCtl.recoil;
        }

        D_80144BE8_bossCtl.recoil += D_80144BE8_bossCtl.recoilVel;
        D_80144BE8_bossCtl.recoilVel += 8;

        if (D_80144BE8_bossCtl.recoil > 0) {
            D_80144BE8_bossCtl.recoil = 0;
        }
    }

    color = 0;

    if (D_80144BE8_bossCtl.flashTimer != 0) {
        x = D_80144BE8_bossCtl.frameCount & 0xF;
        if (x >= 8) {
            x = 0xF - x;
        }

        switch (D_80144BE8_bossCtl.flashKind) {
        case 0:
            color = 0x808000 | ((x * 8) + 0x80);
            break;
        case 1:
            color = (((x * 8) + 0x80) << 16) | ((x + 0x80) << 8) | 0x80;
            break;
        }
    } else if (self->hp == 2) {
        x = D_80144BE8_bossCtl.frameCount & 0xF;
        if (x >= 8) {
            x = 0xF - x;
        }

        color = (x << 4) | 0x10000;
    } else if (self->hp < 2) {
        x = D_80144BE8_bossCtl.frameCount & 7;
        if (x >= 4) {
            x = 7 - x;
        }

        color = (x << 5) | 0x10000;
    }

    if (SpecterLand_Room56Boss_DrawPart_8013D1FC((Room56BossDrawPartActor *)self, &D_80144394_phase2BodyScale, color) != 0) {
        return;
    }

    ApplyMatrixSV((MATRIX *)&D_800F48B0_poseMat6, (SVECTOR *)self->verts + 256, &self->base);
    self->base.vx += D_800F48B0_poseMat6.tx;
    self->base.vy += D_800F48B0_poseMat6.ty;
    self->base.vz += D_800F48B0_poseMat6.tz;
    ApplyMatrixSV((MATRIX *)&D_800F48B0_poseMat6, (SVECTOR *)self->verts + 234, &self->tip);
    self->tip.vx += D_800F48B0_poseMat6.tx;
    self->tip.vy += D_800F48B0_poseMat6.ty;
    self->tip.vz += D_800F48B0_poseMat6.tz;
}

void SpecterLand_Room56Boss_DrawScreenFlash_80142310(u32 rgb) {
    TILE_T *tile;
    DR_TPAGE *tp;
    u32 *ot;
    u8 *p;

    p = (u8 *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    tile = (TILE_T *)p;
    setlen(tile, 3);
    tile->code = rgb | 0x62000000;
    tile->xy = 0;
    tile->wh = 0x01000180;
    addPrim(ot, tile);
    p += sizeof(TILE_T);

    tp = (DR_TPAGE *)p;
    setDrawTPage(tp, 0, 1, getTPage(0, 1, 0, 0));
    addPrim(ot, tp);
    p += sizeof(DR_TPAGE);

    D_800EC410_game.prim = p;
}

// ---- The floor ------------------------------------------------------------

void SpecterLand_Room56Boss_RestoreFloor_801423E8(void) {
    s32 i;
    Room56BossFloorSection *p1;
    Room56BossFloorSection *p2;

    for (i = 0; i < 3; i++) {
        D_80145430_floorSections[i].state = ROOM56_FLOOR_INTACT;
        Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_SET_STATE, i + 1, 0);
    }

    D_80145430_floorSections[0].x = 0;
    D_80145430_floorSections[0].y = -0x3000;
    D_80145430_floorSections[0].z = 0x8FC;
    D_80145430_floorSections[1].x = -0x708;
    p1 = &D_80145430_floorSections[1];
    p1->y = -0x3000;
    p1->z = 0xCD0;
    D_80145430_floorSections[2].x = 0x708;
    p2 = &D_80145430_floorSections[2];
    p2->y = -0x3000;
    p2->z = 0xCD0;
}

// Called through a cast where the bytes need it: calls that pass s16 where it takes s32.
s32 SpecterLand_Room56Boss_FloorSectionAt_801424A0(s16 x, s32 z) {
    s16 threshold;

    threshold = z - 0x1000;

    if (x > 0) {
        if (threshold > -x) {
            return 2;
        }
    }

    if (x < 0) {
        if (x < threshold) {
            return 1;
        }
    }

    return 0;
}

void SpecterLand_Room56Boss_SetFloorSectionState_80142508(s32 idx, s8 state) {
    Room56BossFloorSection *p;
    p = D_80145430_floorSections + idx;
    p->state = state;
}

void SpecterLand_Room56Boss_BreakFloorAt_80142528(s16 *pos) {
    s16 x;
    s32 idx;

    x = *pos;
    idx = 0;

    if (x < -0x3E8) {
        idx = 1;
    } else if (x >= 0x3E9) {
        idx = 2;
    }

    SpecterLand_Room56Boss_SetFloorSectionState_80142508(idx, ROOM56_FLOOR_BREAKING);
    D_80145430_floorSections[idx].blink = 0x32;
    Effect_SpawnRings_800702E4((SVECTOR *)pos, (RingEffect *)D_801441B8_breakFloorRing, 1, 0, 0);
    SpecterLand_Room56Boss_SpawnShardBurst_8013D4A4(pos);
    Camera_Shake_80048A20(CAMERA_SHAKE_LARGE);
    Sound_PlaySE_800878D0(0x80);
    Sound_PlaySE_800878D0(0x6C);
    Sound_PlaySE_800878D0(0x60);
}

void SpecterLand_Room56Boss_UpdateFloorSections_801425EC(void) {
    SVECTOR v;
    Room56BossFloorSection *e;
    s32 i;
    s32 k;

    for (i = 0, e = D_80145430_floorSections; i < 3; i++, e++) {
        switch (e->state) {
        case ROOM56_FLOOR_BROKEN:
            if (--e->brokenTimer == 0) {
                e->state = ROOM56_FLOOR_RESTORING;
                e->blink = 0x1E;
            }
            break;
        case ROOM56_FLOOR_INTACT:
            break;
        case ROOM56_FLOOR_BREAKING:
            if (--e->blink == 0) {
                Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_SET_STATE, i + 1, 3);
                e->state = ROOM56_FLOOR_BROKEN;
                e->brokenTimer = 0xB4;

                switch (i) {
                case 0:
                    for (k = 6; k < 12; k++) {
                        SpecterLand_Room56Boss_DropFloorPiece_80142924(k);
                    }
                    break;
                case 1:
                    for (k = 0; k < 3; k++) {
                        SpecterLand_Room56Boss_DropFloorPiece_80142924(k);
                    }
                    break;
                case 2:
                    for (k = 3; k < 6; k++) {
                        SpecterLand_Room56Boss_DropFloorPiece_80142924(k);
                    }
                    break;
                }

                Sound_PlaySE_800878D0(0x6C);
            } else {
                Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_SET_STATE, i + 1, e->blink & 1);

                for (k = 0; k < 4; k++) {
                    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                    v.vx = e->x + ((D_800AE9D0_rand1 >> 8) - 0x80) * 12;
                    v.vy = e->y;
                    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                    v.vz = e->z + ((D_800AE9D0_rand1 >> 8) - 0x80) * 12;
                    Effect_Spawn_80069918(EFFECT_PUFF_LARGE, &v);
                }
            }
            break;
        case ROOM56_FLOOR_RESTORING:
            if (--e->blink == 0) {
                Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_SET_STATE, i + 1, 0);
                e->state = ROOM56_FLOOR_INTACT;
            } else {
                Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_SET_STATE, i + 1, (e->blink & 1) | 2);
            }
            break;
        }
    }
}

void SpecterLand_Room56Boss_InitFloorPieces_801428A4(void) {
    s32 i;
    Room56BossFloorPiece *p;

    for (i = 0, p = D_80145458_floorPieces; i < 12; i++, p++) {
        p->active = 0;
        p->model = &D_800B4E24_roomModels[D_801443A4_floorPieceModels[i]];
        memcpy(p->home, D_801443B0_floorPieceHomes[i], 8);
    }
}

void SpecterLand_Room56Boss_DropFloorPiece_80142924(s32 index) {
    Room56BossFloorPiece *e = &D_80145458_floorPieces[index];

    e->active = 1;
    e->rot[0] = 0;
    e->rot[1] = 0;
    e->rot[2] = 0;
    e->vel[0] = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 63) - 32;
    e->vel[1] = -(((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 63) - 26;
    e->pos[0] = e->home[0];
    e->pos[1] = e->home[1];
    e->pos[2] = e->home[2];
    e->vel[2] = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 63) - 32;
    e->rotVel[0] = (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 9;
    e->rotVel[1] = (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 9;
    e->rotVel[2] = (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 9;
}

void SpecterLand_Room56Boss_UpdateFloorPieces_80142A48(void) {
    MATRIX m;
    Room56BossFloorPiece *p;
    s32 i;
    s32 j;
    u16 r;

    for (i = 0, p = D_80145458_floorPieces; i < 12; i++, p++) {
        if (p->active == 0) {
            continue;
        }

        p->pos[0] += p->vel[0];
        p->pos[1] += p->vel[1];
        p->pos[2] += p->vel[2];
        p->vel[1] += 8;
        r = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = r;

        if (((r >> 8) & 0x1F) == 0) {
            Sound_PlaySE_800878D0(0x60);
        }

        if (p->pos[1] >= -0x2DFF) {
            for (j = 0; j < 16; j++) {
                Effect_SpawnFrom_8006974C(0xCD, (Vec3s *)p->pos, D_80143F00_effectScripts, 0);
            }

            Effect_SpawnRings_800702E4((SVECTOR *)p->pos, (RingEffect *)D_80144068_impactRing, 1, 0, 0);
            Sound_PlaySE_800878D0(0xBA);
            SpecterLand_Room56Boss_RumbleStrong_8013D9DC();
            p->active = 0;
        } else {
            p->rot[0] += p->rotVel[0];
            p->rot[1] += p->rotVel[1];
            p->rot[2] += p->rotVel[2];
            Matrix_Identity_8004639C(&m);
            RotMatrixZYX((SVECTOR *)p->rot, &m);
            m.t[0] = p->pos[0];
            m.t[1] = p->pos[1];
            m.t[2] = p->pos[2];
            CompMatrix(&D_800E7980_viewMatrix, &m, &m);
            RoomModel_Project_8001610C(p->model, &m, (s32 *)D_800E7DC0_projVerts);
            Model_DrawFlags0_80017E7C(D_800EC418_gameOt, (MATRIX *)D_800E7DC0_projVerts, p->model);
        }
    }
}

// ---- Phase 2 update and the camera ----------------------------------------

// Phase 2: the phase-2 body (D_80144978_phase2Body, model 7) charges and fires one beam, or two once it has fewer than 2 hits left, with the anim FloorSectionAt picks from Spike's x/z, but only while that floor section is intact (else it waits 0x5A frames); a boss beam that ends calls BreakFloorAt where its head is. In state 5 the chest orb is open (seen in the running game), and 3 attack hits (hit data not 0xD00/0xF00) on its box D_80144A10_coreBox start the death sequence, which sets D_800E6A7E_zako0Status = 1 after 0xBE frames. Room 0x56's mechanism (bns.0B7000) then plays in-stage cutscene 11 and calls Game_Transition(0x12) (stage clear).
void SpecterLand_Room56Boss_UpdatePhase2_80142C40(void) {
    Room56BossPart *o;
    Room56BossPart *p;
    CollisionShape *h;
    // Effect points named by each slot's main use; states reuse the slots, and a memset/fill/copy builds a point in one slot and copies it into another before the call.
    SVECTOR facingRingPos;
    SVECTOR fxPos;
    SVECTOR scriptFxPos;
    SVECTOR burstPos;
    SVECTOR burstStage;
    s32 r;
    s32 i;
    u8 c;

    o = &D_80144978_phase2Body;
    if (o->hp == 0) {
        Camera_EndSlingshotAim_8004B530();
    }

    switch (D_80144BE8_bossCtl.state) {
    case ROOM56_BOSS_P2_STATE_IDLE:
        SpecterLand_Room56Boss_SetAnim_801406F8(0);

        if (D_80144BE8_bossCtl.timer == 0 || --D_80144BE8_bossCtl.timer == 0) {
            D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_CHARGE;
            SpecterLand_Room56Boss_SetAnim_801406F8(1);
            D_80144BE8_bossCtl.timer = 0x40;
            D_80144BE8_bossCtl.beamsLeft = (o->hp < 2) ? 2 : 1;
            SpecterLand_Room56Boss_SetPaletteFlash_80140630(0x32);
            SpecterLand_Room56Boss_FixedPointBurst_8014081C();
            Sound_PlaySE_800878D0(0x92);
        }
        break;
    case ROOM56_BOSS_P2_STATE_CHARGE:
        if (D_80144BE8_bossCtl.timer != 0) {
            Effect_DrawTexturedSphere_8006E614(&o->tip, D_80144BE8_bossCtl.timer * 24, 3, RGB(0x40 - D_80144BE8_bossCtl.timer));

            if ((D_80144BE8_bossCtl.timer & 7) == 0) {
                ((void (*)(SVECTOR *))SpecterLand_Room56Boss_SpawnChargeSparks_8013E098)(&o->tip);
            }

            D_80144BE8_bossCtl.timer--;
        }

        if (D_80144BE8_bossCtl.animPlaying == 0) {
            r = ((s32 (*)(s16, s16))SpecterLand_Room56Boss_FloorSectionAt_801424A0)(D_800EC2A0_player.posX, D_800EC2A0_player.posZ);
            if (D_80145430_floorSections[r].state == ROOM56_FLOOR_INTACT) {
                switch (r) {
                default:
                    SpecterLand_Room56Boss_SetAnim_801406F8(2);
                    D_80144BE8_bossCtl.timer = 0xA;
                    break;
                case 1:
                    SpecterLand_Room56Boss_SetAnim_801406F8(4);
                    D_80144BE8_bossCtl.timer = 0x10;
                    break;
                case 2:
                    SpecterLand_Room56Boss_SetAnim_801406F8(3);
                    D_80144BE8_bossCtl.timer = 0x10;
                    break;
                }

                D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_BEAM;
                Sound_PlaySE_800878D0(0x81);
                Sound_PlaySE_800878D0(0x82);
            } else {
                D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_IDLE;
                D_80144BE8_bossCtl.timer = 0x5A;
            }
        }
        break;
    case ROOM56_BOSS_P2_STATE_BEAM:
        if (D_80144BE8_bossCtl.timer != 0 && --D_80144BE8_bossCtl.timer == 0) {
            SpecterLand_Room56Boss_FireBeam_8013E81C((u8 *)o, 0);
        }

        if (D_80144BE8_bossCtl.animPlaying == 0) {
            if (--D_80144BE8_bossCtl.beamsLeft != 0) {
                D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_CHARGE;
                SpecterLand_Room56Boss_SetAnim_801406F8(1);
                D_80144BE8_bossCtl.timer = 0x40;
                SpecterLand_Room56Boss_FixedPointBurst_8014081C();
            } else {
                D_80144BE8_bossCtl.timer = 0x1E;
                D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_PAUSE;
                SpecterLand_Room56Boss_SetAnim_801406F8(0);
            }
        }
        break;
    case ROOM56_BOSS_P2_STATE_PAUSE:
        if (--D_80144BE8_bossCtl.timer == 0) {
            D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_CORE_OPENING;
            SpecterLand_Room56Boss_SetAnim_801406F8(7);
        }
        break;
    case ROOM56_BOSS_P2_STATE_CORE_OPENING:
        if (D_80144BE8_bossCtl.animPlaying == 0) {
            facingRingPos.vx = 0;
            facingRingPos.vy = -0x3300;
            facingRingPos.vz = 0xEB8;
            Effect_SpawnRings_800702E4(&facingRingPos, (RingEffect *)D_80143F18_facingRing, 1, 0, &o->dir);
            D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_CORE_OPEN;
            SpecterLand_Room56Boss_SetAnim_801406F8(5);
            SpecterLand_Room56Boss_FixedPointBurst_8014081C();
            D_80144BE8_bossCtl.timer = 0;
        }
        break;
    case ROOM56_BOSS_P2_STATE_CORE_OPEN:
        if (++D_80144BE8_bossCtl.timer == 0x96) {
            D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_CORE_CLOSING;
            SpecterLand_Room56Boss_SetAnim_801406F8(6);
        }

        if (D_80144BE8_bossCtl.timer >= 0x3D) {
            if (((RND() >> 8) & 3) == 0) {
                SpecterLand_Room56Boss_DronesAttack_8013F964();
            }
        }
        break;
    case ROOM56_BOSS_P2_STATE_CORE_CLOSING:
        if (D_80144BE8_bossCtl.animPlaying == 0) {
            D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_IDLE;
            SpecterLand_Room56Boss_SetAnim_801406F8(0);
            D_80144BE8_bossCtl.timer = 0x78;
        }
        break;
    case ROOM56_BOSS_P2_STATE_CORE_HIT:
        if (D_80144BE8_bossCtl.animPlaying == 0) {
            D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_CORE_CLOSING;
            SpecterLand_Room56Boss_SetAnim_801406F8(6);
        }
        break;
    case ROOM56_BOSS_P2_STATE_EXPLODING:
    case ROOM56_BOSS_P2_STATE_BODY_GONE:
        if (D_800EC2A0_player.posY >= -0x2FFF) {
            D_800EC2A0_player.posY = -0x3000;
        }

        if (--D_80144BE8_bossCtl.timer == 0) {
            D_800E6A7C_zako0AnimFrame[1] = 1;
            D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_DEFEATED;
        }

        if (D_80144BE8_bossCtl.timer == 0xB2) {
            Sound_PlaySE_800878D0(0x94);
            Sound_PlaySE_800878D0(0x95);
        }

        if (D_80144BE8_bossCtl.timer >= 0x83) {
            fxPos.vx = o->posX + (((RND() >> 8) - 0x80) * 4);
            fxPos.vy = -0x3000 - (RND() >> 8) * 3;
            fxPos.vz = o->posZ - (RND() >> 8);
            Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&fxPos);
            Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &fxPos);

            if ((D_80144BE8_bossCtl.timer & 7) == 0) {
                Effect_Spawn_80069918(EFFECT_RAYS_2, &fxPos);
            }
        }

        if (D_80144BE8_bossCtl.timer == 0xAA) {
            Sound_PlaySE_800878D0(0xBA);
            Effect_Explosion_8006B450(o->posX, -0x3100, o->posZ);
        }

        if (D_80144BE8_bossCtl.timer == 0xA4) {
            Sound_PlaySE_800878D0(0xBA);
            SpecterLand_Room56Boss_ExplodeDrones_8013F9FC();
        }

        if (D_80144BE8_bossCtl.timer == 0xA0) {
            Sound_PlaySE_800878D0(0xBA);
            Effect_Explosion_8006B450(o->posX, -0x3400, o->posZ);
        }

        if (D_80144BE8_bossCtl.timer == 0x8C) {
            memset(&burstPos, 0, 8);
            burstPos.vx = o->posX;
            burstPos.vy = -0x3000;
            burstPos.vz = o->posZ;
            scriptFxPos = burstPos;

            for (i = 0; i < 0x20; i++) {
                Effect_SpawnFrom_8006974C(0xCD, (Vec3s *)&scriptFxPos, D_80143F00_effectScripts, 0);
            }

            Sound_PlaySE_800878D0(0xBA);
        }

        if ((u16)D_80144BE8_bossCtl.timer - 0x7D < 6U) {
            SpecterLand_Room56Boss_DrawScreenFlash_80142310(0xE6F0FF);
            D_80144BE8_bossCtl.phase2BodyGone = 1;
            D_80144BE8_bossCtl.screenFlash = 0xDC;
            D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_BODY_GONE;
        }

        if (D_80144BE8_bossCtl.screenFlash != 0) {
            c = D_80144BE8_bossCtl.screenFlash;
            SpecterLand_Room56Boss_DrawScreenFlash_80142310(((c >> 2) << 16) | ((c >> 1) << 8) | c);
            D_80144BE8_bossCtl.screenFlash -= 4;
        }

        if (D_80144BE8_bossCtl.timer == 0x7C) {
            memset(&burstStage, 0, 8);
            burstStage.vx = o->posX;
            burstStage.vy = -0x3000;
            burstStage.vz = o->posZ;
            burstPos = burstStage;

            for (i = 0; i < 0x1E; i++) {
                Effect_SpawnFrom_8006974C(0xCD, (Vec3s *)&burstPos, D_80143F00_effectScripts, 0);
            }

            SpecterLand_Room56Boss_SpawnShardBurst_8013D4A4(&burstPos);
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&burstPos, 0, 0x800, 5);
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&burstPos, 0, 0x400, 0xC);
            Effect_SpawnRings_800702E4(&burstPos, &D_801442B4_deathRings[1], 3, 0, 0);
            burstPos.vy = -0x3040;
            Effect_SpawnRings_800702E4(&burstPos, D_801442B4_deathRings, 1, 6, 0);
            burstPos.vy = -0x31A4;
            Effect_SpawnRings_800702E4(&burstPos, D_801442B4_deathRings, 1, 0xD, 0);
            burstPos.vy = -0x3320;
            Effect_SpawnRings_800702E4(&burstPos, D_801442B4_deathRings, 1, 0x16, 0);
            Sound_PlaySE_800878D0(0x6C);
            Sound_PlaySE_800878D0(0x82);
            Sound_PlaySE_800878D0(0xBA);
        }

        if ((u16)D_80144BE8_bossCtl.timer - 0x61 < 0x15U) {
            if ((D_80144BE8_bossCtl.timer & 7) == 0) {
                Sound_PlaySE_800878D0(0x6C);
            }

            if ((D_80144BE8_bossCtl.timer & 7) == 3) {
                Sound_PlaySE_800878D0(0xBA);
            }
        }

        if (D_80144BE8_bossCtl.timer >= 0x1F) {
            Camera_Shake_80048A20(CAMERA_SHAKE_LARGE);
            SpecterLand_Room56Boss_RumbleMid_8013DA2C();
        } else {
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            SpecterLand_Room56Boss_RumbleWeak_8013DA04();
        }
        break;
    case ROOM56_BOSS_P2_STATE_DEFEATED:
        return;
    }

    o->animFrame = D_80144BE8_bossCtl.animFrame;
    SpecterLand_Room56Boss_DrawPhase2Body_801420BC(o);
    o->posY = -0x3000;
    o->posX = 0;
    o->posZ = 0x10B8;
    SpecterLand_Room56Boss_AdvanceAnim_80140738();

    if (D_80144BE8_bossCtl.hitTimer != 0) {
        D_80144BE8_bossCtl.hitTimer--;
    }

    if (D_80144BE8_bossCtl.flashTimer != 0) {
        D_80144BE8_bossCtl.flashTimer--;
    }

    D_80144BE8_bossCtl.frameCount++;
    // state 5 and hitTimer 0, read as one halfword
    if (*(u16 *)&D_80144BE8_bossCtl.state == 5) {
        p = &D_80144A10_coreBox;
        if ((p->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
            h = Collision_GetShape_800721D0(*(u16 *)&p->contact & 0xFFF);
            memset(&scriptFxPos, 0, 8);
            scriptFxPos.vx = p->posX;
            scriptFxPos.vy = p->posY - 0x80;
            scriptFxPos.vz = p->posZ;
            fxPos = scriptFxPos;

            if ((h->attack & 0xFF00) == 0xD00 || (h->attack & 0xFF00) == 0xF00) {
                D_80144BE8_bossCtl.hitTimer = 0x1E;
                Effect_Spawn_80069918(EFFECT_RAYS_2, &fxPos);
                Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
                Sound_PlaySE_800878D0(0x60);
                SpecterLand_Room56Boss_RumbleStrong_8013D9DC();
            } else {
                D_80144BE8_bossCtl.hitTimer = 0x3C;
                D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_CORE_HIT;
                SpecterLand_Room56Boss_SetAnim_801406F8(8);
                Effect_Spawn_80069918(EFFECT_FLASH_YELLOW, &fxPos);
                Effect_SpawnGlow_8006EDD8((Bytes8 *)&fxPos, 0, 0x300, 0);
                SpecterLand_Room56Boss_SpawnShardBurst_8013D4A4(&fxPos);
                Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
                memset(&burstPos, 0, 8);
                burstPos.vx = D_800EC2A0_player.posX - fxPos.vx;
                burstPos.vy = D_800EC2A0_player.posY - fxPos.vy;
                burstPos.vz = D_800EC2A0_player.posZ - fxPos.vz;
                scriptFxPos = burstPos;
                Effect_SpawnRings_800702E4(&fxPos, (RingEffect *)D_80144014_blastRing, 1, 0, &scriptFxPos);
                Sound_PlaySE_800878D0(0x6C);
                Sound_PlaySE_800878D0(0x82);
                SpecterLand_Room56Boss_SetPaletteFlash_80140630(0x32);
                SpecterLand_Room56Boss_RumbleStrong_8013D9DC();

                if (--o->hp == 0) {
                    SpecterLand_Room56Boss_RestoreFloor_801423E8();
                    D_80144BE8_bossCtl.state = ROOM56_BOSS_P2_STATE_EXPLODING;
                    D_80144BE8_bossCtl.timer = 0xBE;
                    Player_SetMode_8007B3D4(PLAYER_MODE_LOCK);
                }
            }
        }
    }

    if (D_80144BE8_bossCtl.state < 8) {
        SpecterLand_Room56Boss_UpdateDrones_8013FAA4();
        SpecterLand_Room56Boss_UpdateBeams_8013E8D4();
        SpecterLand_Room56Boss_UpdateMortars_8013F198();
        SpecterLand_Room56Boss_UpdateShards_8013D60C();
        SpecterLand_Room56Boss_UpdateChargeSparks_8013E22C();
        SpecterLand_Room56Boss_DrawZaps_8013E564();
        SpecterLand_Room56Boss_UpdateFloorSections_801425EC();
        SpecterLand_Room56Boss_UpdateFloorPieces_80142A48();
        SpecterLand_Room56Boss_UpdatePaletteCycle_8014063C();
        SpecterLand_Room56Boss_KnockbackPlayer_8013F598(o);
    }
}

s32 SpecterLand_Room56Boss_CameraHook_80143854(CameraActor *a) {
    SVECTOR v;
    #ifdef APE_NATIVE
    Spad *sp = (Spad *)(uintptr_t)psx_scratchpad;
    #else
    Spad *sp = (Spad *)0x1F800000;
    #endif
    Room56BossPart *o = D_80144460_bossParts;
    s32 d;
    s32 h;
    s32 e;

    if (D_80144BE8_bossCtl.dormant != 0) {
        return 0;
    }

    v.vy = 0;
    sp->focusX = D_800EC2A0_player.posX;
    sp->focusY = D_800EC2A0_player.posY - 0x80;
    sp->focusZ = D_800EC2A0_player.posZ;
    sp->atTargetX = o->posX;
    sp->atTargetZ = o->posZ;
    v.vx = sp->atTargetX - sp->focusX;
    v.vz = sp->atTargetZ - sp->focusZ;
    d = SquareRoot0(VectorNormalSS(&v, &v));
    if (d < 0x600) {
        d = 0x600;
    }

    if (d > 0xA00) {
        d = 0xA00;
    }

    h = d / 2;
    sp->atTargetY = h - 0x3600;
    sp->eyeTargetX = sp->focusX - ((v.vx * a->dist) >> 12);
    e = -0x2F40 - d / 3;
    sp->eyeTargetY = e;
    sp->eyeTargetZ = sp->focusZ - ((v.vz * a->dist) >> 12);
    if ((s16)sp->eyeTargetZ > 0x9C4) {
        sp->eyeTargetZ = 0x9C4;
    }

    if (D_80144BE8_bossCtl.phase == ROOM56_BOSS_PHASE_FIRST) {
        if (D_80144BE8_bossCtl.state == ROOM56_BOSS_STATE_MORTAR_CHARGE) {
            sp->atTargetY = h - 0x3800;
        } else if (D_80144BE8_bossCtl.state == ROOM56_BOSS_STATE_MORTAR_LAUNCH
                   || D_80144BE8_bossCtl.state == ROOM56_BOSS_STATE_MORTAR_RECOVER) {
            d = 0x9C4;
            sp->atTargetY = h - 0x3400;
            sp->eyeTargetY = e - 0x4B0;
        } else if (D_80144BE8_bossCtl.state == ROOM56_BOSS_STATE_BEAMS) {
            d = 0x898;
            sp->atTargetY = h - 0x3470;
            sp->eyeTargetY = e - 0x200;
        } else if (D_80144BE8_bossCtl.state == ROOM56_BOSS_STATE_START
                   || D_80144BE8_bossCtl.state == ROOM56_BOSS_STATE_DRONE_ATTACK) {
            sp->atTargetY = h - 0x3680;
            d = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x7F) * 3 + 0x6A4;
            // the (u16) casts: dropping either one changes GCC 2.8.1's code (clang treats the inner one as a no-op); needed for the byte match
            sp->eyeTargetY = (u16)(e + (u16)(((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)) >> 8) & 0x3F) - 0x20));
        } else if (D_80144BE8_bossCtl.state == ROOM56_BOSS_STATE_ARMS_GONE || D_80144BE8_bossCtl.state == ROOM56_BOSS_STATE_BODY_BREAKS || o[3].attach == 2 || o[4].attach == 2) {
            d = 0xAF0;
            sp->atTargetY += 0x200;
            sp->eyeTargetY -= 0x5DC;
        } else if (D_80144BE8_bossCtl.state == ROOM56_BOSS_STATE_ARM_HIT) {
            d = 0x834;
            sp->eyeTargetX = (s16)sp->eyeTargetX / 4;
            sp->eyeTargetY = -0x30C0;
        }
    } else if (D_80144BE8_bossCtl.phase == ROOM56_BOSS_PHASE_SECOND) {
        if (D_80144BE8_bossCtl.state == ROOM56_BOSS_P2_STATE_CORE_HIT) {
            d = 0x834;
            sp->eyeTargetX = (s16)sp->eyeTargetX / 4;
            sp->eyeTargetY = -0x30C0;
        }

        if (D_80144BE8_bossCtl.state == ROOM56_BOSS_P2_STATE_EXPLODING) {
            d = 0x3E8;
            sp->atTargetY -= 0x80;
            sp->eyeTargetY += 0x80;
        } else if (D_80144BE8_bossCtl.state == ROOM56_BOSS_P2_STATE_BODY_GONE) {
            d = 0xAF0;
            sp->eyeTargetY -= 0x230;
        } else if (D_80144BE8_bossCtl.state >= 1 && D_80144BE8_bossCtl.state <= 4) {
            d = 0xAF0;
            sp->atTargetY += 0x200;
            sp->eyeTargetY -= 0x5DC;
        }
    }

    if (D_800EC392_heldGadget == GADGET_SLINGSHOT && D_800E69D6_camSlingshotAim != 1) {
        Slingshot_AimMarker_8004AF98(a);
    }

    a->dist = (a->dist + (d - 0x12C)) / 2; // eased toward the wanted distance - 0x12C
    Camera_EaseAt_80047578(a, 0x10, 0x18, 0x10);
    Camera_EaseEye_80047484(a, 8, 0x18, 8);
    return 1;
}
