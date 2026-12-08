// specter_land_room46_boss.c: the Specter Land room 0x46 boss, 0x8013D440-0x80141368,
// SpecterLand_BindModel_8013D440 .. SpecterLand_Room46Boss_Update_8013FA2C in address order (36 functions). One of
// the developers' original files, recovered from the link layout: it starts right after the data of the object
// before it (0x8013D3EC-0x8013D440): this linker places each object's rodata, data and bss right behind its code,
// as Sony's LIBMCX objects in bns.00E000 show, so data between two runs of code ends an object; it runs to the end
// of the overlay's code, where the data begins. Every object starts 16-aligned here, so only
// 7 of its function starts could begin an object unseen (16-aligned, no padding before them); none of them shows
// anything either way, so it is one file as far as the layout shows. The file name is ours: no string in the overlay
// names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each
// of its functions (tools/data/compiler_assignments.json).
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Camera_ResetFollowToEye_80049534
#define DECLARES_Model_EmitPrims_800180D8
#define DECLARES_D_800AE9D0_rand1
#include "ctx.h"
#include "game.h"
#include "roomgrid.h"
#include "player.h"
#include "zako.h"
#include "room46boss.h"
#include "inline_n.h"
#include "ottag.h"
#include "libgpu.h"
#include "collision.h"
#include "debris.h"
#include "effect.h"
#include "roommodel.h"
#include "matrix.h"
#include "gadget.h"
#include "sound.h"
#include "card.h"
#include "roomobj.h"
#include "camera.h"
#include "pad.h"
#include "libgte.h"
#include "room.h"

// Declared as taking 1 argument (the definition takes none): the shipped code in this file needs it.
void Camera_ResetFollowToEye_80049534(Room46BossCtl *);

// Declared as taking ot and verts as s32 * and p as PrimHead * (the definition takes void *, union ModelPrims and
// void *): the shipped code in this file needs it.
void Model_EmitPrims_800180D8(s32 *ot, PrimHead *p, s32 *verts);

// Declared as `u16 D_800AE9D0_rand1[]` (game.h declares `u16 D_800AE9D0_rand1`): the shipped code in this file needs
// it.
extern u16 D_800AE9D0_rand1[];

#define RND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

// RND as SpecterLand_Room46Boss_DebrisBurst_8013D8E4 uses it
#define RND_ROOM46BOSSDEBRISBURST() ((*(u16 *)&D_800AE9D0_rand1) = (*(u16 *)&D_800AE9D0_rand1) * 5 + 1)

#define RAND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

#define ABS(x) ((x) < 0 ? -(x) : (x))

// RAND as SpecterLand_Room46Boss_SeekersUpdate_8013E2BC uses it
#define RAND_ROOM46BOSSSEEKERSUPDATE() ((*(u16 *)&D_800AE9D0_rand1) = (*(u16 *)&D_800AE9D0_rand1) * 5 + 1)

// RND as SpecterLand_Room46Boss_Update_8013FA2C uses it
#define RND_ROOM46BOSSUPDATE() ((*(u16 *)&D_800AE9D0_rand1) = (*(u16 *)&D_800AE9D0_rand1) * 5 + 1)

typedef struct AnimEntry {
    u8 pad00[0x18]; // 0x00
    s32 modelOfs;                       // .ZED offset of this entry's model data
    s32 animOfs;                        // .ZED offset of this entry's animation block (u16 count, then {start, end})
} AnimEntry;

typedef struct AnimObj {
    u8 pad00[0x18]; // 0x00
    void *animData;                     // animation data past the {start, end} table
} AnimObj;

typedef struct Scratch {
    #ifdef APE_NATIVE
    u32 colours[240];                   // lit colours (scratchpad (uintptr_t)psx_scratchpad)
    #else
    u32 colours[240];                   // lit colours (scratchpad 0x1F800000)
    #endif
    s16 fogScale;                       // depth-cue scale (D_800EC060_roomGrid.fogScale)
    s16 fogStart;                       // depth-cue start (D_800EC060_roomGrid.fogStart)
    s16 clutOffset;                     // added to each textured prim's clut (0 here)
    s16 uvOffset;                       // scratchpad +0x3C6 (0 here)
    u8 pad3C8[0x2C];
    u8 emitFlags;                       // model emitters' flags byte
} Scratch;

typedef struct {
    u8 pad0[0x14];
    MATRIX *boneMats;                   // MATRIX * per bone
    u8 pad18[0xC];
    s32 posX;                           // position x
    s32 posY;                           // position y
    s32 posZ;                           // position z
    u8 pad30[0x30];
    SVECTOR dir;                        // facing
} DrawModelActor;

typedef struct Holder {
    CollisionShape *obj;
    s16 x;
    s16 y;
    s16 z;
} Holder;

typedef struct Unk8013E034 {
    u8 unk00[0x70];
    u8 unk70;
    u8 unk71[0xC];
    u8 unk7D;
} Unk8013E034;

typedef struct {
    SVECTOR eyeTarget;                  // camera eye target (Camera_EaseEye_80047484 reads scratchpad 0x00)
    SVECTOR atTarget;                   // camera look-at target (Camera_EaseAt_80047578 reads scratchpad 0x08)
    SVECTOR focus;                      // focus point (Spike, z capped at the boss)
} CamScratch;

typedef struct {
    s32 w[4];
} Tbl;

typedef struct {
    u8 pad[4];
    s16 x;
    s16 y;
    s16 z;
} Pos4;

void SpecterLand_Room46Boss_SeekersInit_8013E14C(void);
void SpecterLand_Room46Boss_FlungDriverInit_8013EC5C(void);
void SpecterLand_Room46Boss_SetState_8013EF00(s8 state);
void SpecterLand_Room46Boss_SetAnim_8013EF0C(Room46BossBody *self, s32 anim);
void SpecterLand_Room46Boss_MissilesInit_8013F544(void);

// ---- Models and hit spheres -----------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern void *D_80142240_actorModels[];
extern ZakoAnimBlock *D_80142250_actorAnims[];
extern Room46BossDebris D_80142368_debris[];
extern s32 D_80142728_loopSE;
extern Room46BossBody D_80142260_bossBody;
Room46BossWeakPoint D_801422F8_weakPoint;
Room46BossCtl D_80141880_bossCtl;
extern Room46BossSeeker D_80141D20_seekers[];
extern Room46BossFlungDriver D_801421C0_flungDriver;
VECTOR D_80141384_flungDriverScale = { 4096, 4096, 4096, 0 };
extern u8 D_80141881_bossState;
s32 D_80141870_glowPhase;
u8 D_80141860_bossScale[] = { 0, 32, 0, 0, 0, 32, 0, 0, 0, 32, 0, 0 };
s16 D_801415E0[] = {
    30, 192, 12079, 48, 0, 43, 37, 110, 110, 110, 40, 2, 2, 9, 512, 256, 250, 20, 512, 256, 35, 60, 64, 19, 256,
    128, 196, 196, 256, 128, 2, 30, 14, 12, 36, 3686, 3686, 24, 3686, 3686, 3686, 23, 0, 9, 0, 3, 4, 0,
};
s16 D_80141598[] = {
    30, 192, 12079, 48, 6, 43, 37, 110, 110, 110, 40, 4, 4, 35, 10, 10, 19, 64, 32, 64, 52, 64, 32, 2, 6, 6, 12,
    36, 3686, 3686, 24, 3276, 3276, 3276, 3, 4,
};
s16 D_80141564[] = {
    45, 37, 0, 0, 0, 35, 3, 2, 48, 0, 19, 384, 192, 192, 192, 384, 192, 2, 8, 6, 52, 0, 12, 3, 4, 0,
};
s16 D_8014152C[] = {
    30, 30840, 16191, 48, 2, 43, 37, 36, 36, 32, 39, 1, 35, 22, 18, 2, 4, 2, 1, 3, 36, 4014, 4014, 10, 1, 3, 3, 4,
};
s16 D_801414E4[] = {
    19, 64, 32, 64, 32, 64, 32, 30, 192, 12079, 48, 0, 43, 37, 64, 64, 64, 39, 2, 35, 8, 8, 2, 14, 6, 12, 36, 4014,
    4014, 24, 3686, 3686, 3686, 3, 4, 0,
};
s16 D_8014149C[] = {
    30, 64, 16191, 48, 0, 44, 37, 100, 100, 100, 35, 48, 10, 10, 1, 43, 37, 48, 48, 48, 39, 4, 35, 80, 40, 10, 1,
    1, 8, 10, 1, 36, 3276, 3276, 3, 4,
};
s16 D_80141440[] = {
    30, 30840, 16191, 48, 6, 43, 37, 48, 48, 48, 39, 2, 9, 80, 40, 80, 40, 80, 40, 35, 60, 60, 19, 32, 16, 32, 16,
    32, 16, 2, 4, 3, 2, 2, 2, 36, 3891, 3891, 12, 3, 24, 3481, 3481, 3481, 3, 4,
};
s16 D_80141410[] = {
    30, 64, 16191, 48, 6, 43, 37, 48, 48, 48, 39, 4, 35, 40, 16, 1, 12, 10, 1, 36, 3686, 3686, 3, 4,
};
s16 *D_80141640_effectScripts[8] = {
    D_80141410, D_80141440, D_8014149C, D_801414E4, D_8014152C, D_80141564, D_80141598, D_801415E0,
};
Room46BossMissile D_801418A0_missiles[8];
Tbl D_80141394_missileScale = { { 8192, 8192, 8192, 0 } };
extern s32 D_8014231C_weakPointShape;
extern s32 D_8014188C_stateTimer;
extern s32 D_80141890_farTimer;
Pos4 D_80142730_chargeHitPoint;
u8 D_80141708_chargeStartRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 60, 0, 0, 0, 0, 0, 172, 124, 40, 168, 31, 23, 64, 64, 64, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 4, 0, 0,
    0, 20, 0, 24, 0, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_80141660_jetRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 192, 255, 0, 0, 0, 0, 16, 0, 192, 0, 0, 0, 182, 0, 172, 125, 64, 0, 63, 31, 80, 80, 80,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 8, 0,
    176, 255, 30, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_80141858_jetTexture[] = { 172, 125, 60, 0, 0, 136, 39, 27 };
u8 D_801416B4_crashRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 220, 0, 0, 0, 0, 0, 172, 124, 40, 168, 31, 23, 64, 64, 64, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 0, 0,
    0, 80, 0, 40, 0, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
// Named by offset: the boss's death burst spawns &D_80141804_deathRings[-1] three times, the 0x54-byte template
// before this array: the second half of D_8014175C_hitRing (its bytes 0x54-0xA7).
RingEffect D_80141804_deathRings[] = {
    {
        { 0 }, -256, 0, 0, 16, 120, 80, -398, 0x7C2C, 8, 0, 47, 59, 3299968, { 0 }, 66308, -320, 110, 90, 30, 0, 0,
        0, 0, 0,
    },
};
u8 D_8014175C_hitRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 0, 0, 0, 0, 32, 0, 158, 2, 88, 2, 165, 255, 172, 124, 40, 168, 31, 14, 48, 70,
    160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 3,
    6, 0, 212, 254, 0, 0, 0, 0, 13, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 216, 255, 0, 0, 0, 0, 16, 0,
    0, 2, 0, 0, 228, 254, 44, 124, 8, 0, 47, 59, 166, 90, 50, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 2, 1, 0, 236, 255, 200, 0, 24, 1, 38, 0, 0, 0, 0, 0, 0, 0, 0,
    0,
};

void SpecterLand_BindModel_8013D440(s32 idx, AnimObj *obj, Room46BossAnimRange **anims) {
    ZedHeader *file;
    AnimEntry *table;
    ZakoAnimBlock *ptr;
    void *next;

    file = (ZedHeader *)D_800EC410_game.zakoData;
    D_80142240_actorModels[idx] = (u8 *)file + (table = (AnimEntry *)((u8 *)file + file->spawnsOfs))[idx].modelOfs;
    D_80142250_actorAnims[idx] = ptr = (D_800EC410_game.zakoData + table[idx].animOfs);
    next = ptr->ranges;
    *anims = (Room46BossAnimRange *)next;
    obj->animData = (AnimRange *)next + ptr->count;
    Model_BindAuto_80015BC0((SkinnedModel *)obj, D_80142240_actorModels[idx]);
}

// Lights the model vertex colours with the GTE at full (tint 0) or half intensity plus the tint, then emits the prims.
// ModelHdr fields as SpecterLand_EmitModelTinted_8013D4E0 uses them:
//   colourCount: colours lit by the GTE loop
//   colours: the model's colours (header + 0xC)
void SpecterLand_EmitModelTinted_8013D4E0(s32 *ot, s32 *verts, BoundModel *actor, s32 tint) {
    #ifdef APE_NATIVE
    Scratch *sp = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    Scratch *sp = (Scratch *)0x1F800000;
    #endif
    PrimHead *temp = actor->prims;
    s32 i;
    u32 *src;
    u32 *dst;

    if (tint == 0) {
        dst = sp->colours;
        src = actor->model->colours;

        for (i = 0; i < actor->model->colourCount; i++) {
            gte_ldirv(0x1000, 0, 0);
            gte_ldrgb(&src[i]);
            gte_cc();
            gte_strgb(&dst[i]);
        }
    } else {
        dst = sp->colours;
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
    Model_EmitPrims_800180D8(ot, temp, verts);
}

s32 SpecterLand_DrawModel_8013D63C(DrawModelActor *actor, void *scale, s32 tint) {
    SVECTOR pos;
    s32 screen;
    s32 flags;
    s32 depth;
    s16 x;
    s16 y;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    pos.vx = actor->posX;
    pos.vy = actor->posY;
    pos.vz = actor->posZ;
    depth = RotTransPers(&pos, &screen, &flags, &flags);
    x = screen;
    y = screen >> 16;

    if (x < -0x80 || x > 0x200 ||
        y < -0x80 || y > 0x1C8 || depth > 0x1000 || depth <= 0) {
        return 1;
    }

    Matrix_FromDir_8001486C(&actor->dir, actor->boneMats);
    ScaleMatrix(actor->boneMats, scale);
    Model_PoseBones_800157A0((SkinnedModel *)actor, 3);
    Model_ProjectVerts_80016A80((SkinnedModel *)actor);
    SpecterLand_EmitModelTinted_8013D4E0((s32 *)(D_800EC410_game.db[D_800EC410_game.bufIdx].ot), (s32 *)&D_800E7DC0_projVerts, (BoundModel *)actor, tint);
    return 0;
}

void SpecterLand_AddHitSphereEx_8013D77C(Holder *h, s32 owner, s32 radius, s16 attack, s16 collFlags) {
    s32 dx;
    s32 dz;

    dx = D_800EC2A0_player.posX - h->x;
    dz = D_800EC2A0_player.posZ - h->z;
    if (((dx * dx) + (dz * dz)) > 0x24000) {
        h->obj = 0;
        return;
    }

    h->obj = Collision_AllocShape_80072280();
    if (h->obj != 0) {
        h->obj->x = h->x;
        h->obj->y = h->y;
        h->obj->z = h->z;
        h->obj->radius = radius;
        h->obj->attack = attack | 1;
        h->obj->flags = collFlags;
        Collision_Set_80071EA4(7, h->obj, (void *)owner);
    }
}

void SpecterLand_AddHitSphere_8013D890(int a, int b, int c, s16 d) {
    SpecterLand_AddHitSphereEx_8013D77C((Holder *)a, b, c, 0, d);
}

// ---- Debris ---------------------------------------------------------------

void SpecterLand_Room46Boss_DebrisClear_8013D8BC(void) {
    s32 i;

    for (i = 79; i >= 0; i--) {
        D_80142368_debris[i].life = 0;
    }
}

void SpecterLand_Room46Boss_DebrisBurst_8013D8E4(Vec3u *pos) {
    s32 i;
    Room46BossDebris *p;
    u16 x;
    u16 y;
    u16 z;

    x = pos->x;
    y = pos->y;
    z = pos->z;

    for (i = 0x4F; i >= 0; i--) {
        p = &D_80142368_debris[i];
        p->life = ((RND_ROOM46BOSSDEBRISBURST() >> 8) & 0x1F) + 0x28;
        p->x = x + (((RND_ROOM46BOSSDEBRISBURST() >> 8) - 0x80) * 2);
        p->y = y - (((RND_ROOM46BOSSDEBRISBURST() >> 8) - 0x80) * 2);
        p->z = z + (((RND_ROOM46BOSSDEBRISBURST() >> 8) - 0x80) * 2);
        p->vx = (((RND_ROOM46BOSSDEBRISBURST() >> 8) - 0x80)) / 2;
        p->vy = -((RND_ROOM46BOSSDEBRISBURST() >> 8) & 0x3F) - 0x20;
        p->vz = (((RND_ROOM46BOSSDEBRISBURST() >> 8) - 0x80)) / 2;
    }
}

void SpecterLand_Room46Boss_DebrisUpdate_8013DA4C(void) {
    #ifdef APE_NATIVE
    DebrisScratch *sp = (DebrisScratch *)(uintptr_t)psx_scratchpad;
    #else
    DebrisScratch *sp = (DebrisScratch *)0x1F800000;
    #endif
    Room46BossDebris *p;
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
        p = &D_80142368_debris[i];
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

void SpecterLand_Room46Boss_RumbleHit_8013DE1C(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xC8, 0xA);
}

void SpecterLand_Room46Boss_RumbleLow_8013DE44(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x3C, 2);
}

void SpecterLand_Room46Boss_RumbleHigh_8013DE6C(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x78, 2);
}

void SpecterLand_SeekerDropItem_8013DE94(int pos) {
    int item;
    unsigned int temp;

    item = ITEM_COOKIE;

    if (D_800EC388_playerCookies >= 3) {
        temp = ((*(unsigned short *)&D_800AE9D0_rand1) * 5) + 1;
        (*(unsigned short *)&D_800AE9D0_rand1) = temp;

        if ((temp >> 8) & 1) {
            item = ITEM_FLASH_BULLET;

            if (D_800EC410_game.slingFlashMax == D_800F5281_slingAmmoFlash) {
                item = ITEM_ENERGY_CHIP;
            }
        }
    }

    Items_Drop_80083B78(item, (void *)pos, 3, 0);
}

// ---- Looping sound --------------------------------------------------------

void SpecterLand_Room46Boss_LoopSEReset_8013DF28(void) {
    D_80142728_loopSE = -1;
}

void SpecterLand_Room46Boss_LoopSEStart_8013DF38(s32 se) {
    D_80142728_loopSE = Sound_PlayLooped_800879B8(0, se);
}

// se is the SE number (0xB1 / 0xB2 from BossUpdate) despite its pointer type; the handle is not reset to -1.
s32 SpecterLand_Room46Boss_LoopSEStop_8013DF60(Unk8013E034 *se) {
    if (D_80142728_loopSE != -1) {
        Sound_StopSE_80088144(PTOI(s32, se), D_80142728_loopSE);
    }
}

// ---- Init -----------------------------------------------------------------

// Room 0x46 boss init: skipped (D_800AF920_bossOff = 1) once Save_ProgressByte(8) == 5; the boss stays dormant until Mechanism_BossGateUpdate calls SpecterLand_Room46Boss_StartFight (after cutscene 7, or at once from gate state 2).
void SpecterLand_Room46Boss_Init_8013DF90(void) {
    s32 i;
    Room46BossBody *p;

    if (Save_ProgressByte_8009648C(8) == SAVE_PROGRESS_DONE) {
        D_800AF920_bossOff = 1;
        return;
    }

    D_800E6A7E_zako0Status = 0;

    for (i = 0, p = (&D_80142260_bossBody); i < 1; i++, p++) {
        SpecterLand_BindModel_8013D440(i, (AnimObj *)p, &p->anims);
        p->unk87 = 5;
        p->hp = 5;
        p->active = 1;
        p->posX = 0x600;
        p->posY = -0xA00;
        p->posZ = -0x1B40;
        p->dir.vx = 0;
        p->dir.vy = 0;
        p->dir.vz = 0x1000;
        SpecterLand_Room46Boss_SetAnim_8013EF0C(p, 0);
        p->spin = 0;
        p->recoil = 0;
        p->weakHitCooldown = 0;
        p->bodyHitCooldown = 0;
        Collision_Set_80071EA4(5, (CollisionShape *)&p->posX, (CollisionOwner *)p);
        p->attack = 1;
        p->collFlags = -0x3E00;
        p->radius = 0x1C2;
        p->height = 0x168;
    }

    D_80141880_bossCtl.dormant = 1;
    SpecterLand_Room46Boss_SetState_8013EF00(0);
    D_80141880_bossCtl.farTimer = 0;
    D_80141880_bossCtl.itemDropped = 0;
    D_80141880_bossCtl.bodyGone = 0;
    D_80141880_bossCtl.camReleased = 0;
    Collision_Set_80071EA4(5, (CollisionShape *)&D_801422F8_weakPoint.posX, (CollisionOwner *)&D_801422F8_weakPoint);
    // 0x4000 stays a number: the weak point is not a net target, so nothing reads it (collision.h)
    D_801422F8_weakPoint.collFlags = 0x4000;
    D_801422F8_weakPoint.radius = 0x50;
    D_801422F8_weakPoint.attack = 0;
    D_801422F8_weakPoint.height = 0x80;
    SpecterLand_Room46Boss_MissilesInit_8013F544();
    SpecterLand_Room46Boss_SeekersInit_8013E14C();
    SpecterLand_Room46Boss_FlungDriverInit_8013EC5C();
    SpecterLand_Room46Boss_DebrisClear_8013D8BC();
    SpecterLand_Room46Boss_LoopSEReset_8013DF28();
}

// ---- Seekers --------------------------------------------------------------

void SpecterLand_Room46Boss_SeekersInit_8013E14C(void) {
    s32 i;
    Room46BossSeeker *p;

    i = 7;
    p = D_80141D20_seekers;
    do {
        SpecterLand_BindModel_8013D440(2, (AnimObj *)p, &p->anims);
        p->state = ROOM46_SEEKER_FREE;
        i--;
        p++;
    } while (i >= 0);
}

void SpecterLand_Room46Boss_SeekersClear_8013E1AC(void) {
    s32 i;
    Room46BossSeeker *p;

    i = 7;
    p = D_80141D20_seekers;
    do {
        p->state = ROOM46_SEEKER_FREE;
        i--;
        p++;
    } while (i >= 0);
}

// Called through a cast where the bytes need it: calls that pass 3 arguments.
void SpecterLand_Room46Boss_SeekerSpawn_8013E1D0(s16 *pos, s32 type) {
    Room46BossSeeker *p;
    s32 i;

    p = D_80141D20_seekers;
    for (i = 0; i < 8; i++, p++) {
        if (p->state == ROOM46_SEEKER_FREE) {
            p->state = ROOM46_SEEKER_APPEARING;
            p->delay = i << 5;
            p->shape = 0;
            p->timer = 0;
            p->pos.vx = pos[0];
            p->pos.vy = pos[1];
            p->pos.vz = pos[2];
            p->vel.vx = 0;
            p->vel.vy = 0;
            p->vel.vz = 0;
            p->limit = 0xFFFF;
            p->knockTimer = 0;
            p->modeTimer = 0;
            p->hp = 2;
            p->mode = type;

            switch (type) {
            case 0:
                break;
            case 2:
                break;
            case 4:
                p->vel.dash = 0;
                (*D_800AE9D0_rand1) = (*D_800AE9D0_rand1) * 5 + 1;
                p->vel.dashWait = (((*D_800AE9D0_rand1) >> 8) & 0xF) + 8;
                break;
            }

            p->animFrame = 0;
            return;
        }
    }
}

// Up to 8 seekers: modes 0-3 steer toward Spike, mode 4 dashes from side to side while drifting toward +z; each
// bursts once timer > limit or at z >= -0xC3F. Two attack-shape contacts (contact kind 0xB) destroy one; the
// first knocks it away from Spike.
void SpecterLand_Room46Boss_SeekersUpdate_8013E2BC(void) {
    VECTOR sc;
    SVECTOR v;
    SVECTOR d;
    Room46BossSeeker *o;
    s32 i;
    s32 c;
    s32 len;
    u16 r;

    for (i = 7, o = D_80141D20_seekers; i >= 0; i--, o++) {
        if (o->state == ROOM46_SEEKER_FREE) {
            continue;
        }

        if (o->delay != 0) {
            o->delay--;
            continue;
        }

        v.vx = o->pos.vx;
        v.vy = o->pos.vy;
        v.vz = o->pos.vz;
        sc.vx = 0x1800;
        sc.vy = 0x1800;
        sc.vz = 0x1800;

        if (o->state == ROOM46_SEEKER_APPEARING) {
            Effect_Spawn_80069918(EFFECT_FLASH_YELLOW_2, &v);
            Sound_PlaySE_800878D0(0x18);
            o->state = ROOM46_SEEKER_FLYING;
            Collision_Set_80071EA4(4, (CollisionShape *)&o->pos, (CollisionOwner *)&D_80142260_bossBody);
            o->attack = 1;
            o->collFlags = 0x200; // a body only Spike touches: the class stays a number (collision.h)
            o->radius = 0x60;
            o->height = 0x40;
            Target_Add_8007CDE8(&o->cur);
        } else if (o->state == ROOM46_SEEKER_EXPLODING) {
            o->state = ROOM46_SEEKER_FREE;
            Collision_Remove_80072078((CollisionShape *)&o->pos);
            Target_Remove_8007CE24(&o->cur);
        } else {
            o->pos.vx += o->vel.vx;
            o->pos.vy += o->vel.vy;
            o->pos.vz += o->vel.vz;

            if (o->timer & 1) {
                Effect_Spawn_80069918(9, &v);
            }

            if (o->pos.vz >= -0xC3F || o->timer > o->limit) {
                Effect_Spawn_80069918(EFFECT_EXPLOSION, &v);
                Sound_PlaySE_800878D0(0x4D);
                o->timer = 0;
                o->state = ROOM46_SEEKER_EXPLODING;
            } else if (o->state == ROOM46_SEEKER_FLYING && (o->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
                if (--o->hp == 0) {
                    Effect_Spawn_80069918(EFFECT_EXPLOSION, &v);
                    Sound_PlaySE_800878D0(0x4D);
                    o->timer = 0;
                    o->state = ROOM46_SEEKER_EXPLODING;

                    if (D_80141880_bossCtl.itemDropped == 0 && !((RAND_ROOM46BOSSSEEKERSUPDATE() >> 8) & 1)) {
                        SpecterLand_SeekerDropItem_8013DE94(PTOI(int, &v));
                        D_80141880_bossCtl.itemDropped = 1;
                    }
                } else {
                    o->state = ROOM46_SEEKER_KNOCKED_AWAY;
                    Effect_Spawn_80069918(EFFECT_FLASH_YELLOW_2, &v);
                    o->knockTimer = 0x20;
                    o->vel.vx = o->pos.vx - D_800EC2A0_player.posX;
                    o->vel.vy = 0;
                    o->vel.vz = o->pos.vz - D_800EC2A0_player.posZ;
                    VectorNormalSS((SVECTOR *)&o->vel, (SVECTOR *)&o->vel);
                    o->vel.vx >>= 5;
                    o->vel.vz >>= 5;
                    o->mode = (RAND_ROOM46BOSSSEEKERSUPDATE() >> 8) & 1;
                    Sound_PlaySE_800878D0(0x67);
                }
            }

            if (o->state == ROOM46_SEEKER_KNOCKED_AWAY) {
                o->vel.vx = o->vel.vx * 3 / 4;
                o->vel.vz = o->vel.vz * 3 / 4;

                if (--o->knockTimer == 0) {
                    o->state = ROOM46_SEEKER_FLYING;
                }

                if ((o->timer & 3) == 0) {
                    Effect_SpawnZigzag_80070BD0(&o->cur, 1, 0, 0x20);
                }
            }

            d.vx = D_800EC2A0_player.posX - o->pos.vx;
            d.vy = D_800EC2A0_player.posY - (s16)(o->pos.vy + 0x80);
            d.vz = D_800EC2A0_player.posZ - o->pos.vz;
            len = VectorNormalSS(&d, &d);

            if (o->knockTimer == 0) {
                switch (o->mode) {
                case ROOM46_SEEKER_MODE_HOMING:
                    if (len <= 0x3FFFF && o->limit == 0xFFFF) {
                        o->limit = 0xF0;
                    }

                    o->vel.vx = (o->vel.vx * 31 >> 5) + (d.vx >> 10);
                    o->vel.vz = (o->vel.vz * 31 >> 5) + (d.vz >> 10);
                    o->vel.vx = o->vel.vx < -0x1C ? -0x1C : (o->vel.vx > 0x1C ? 0x1C : o->vel.vx);
                    o->vel.vz = o->vel.vz < -0x1C ? -0x1C : (o->vel.vz > 0x1C ? 0x1C : o->vel.vz);

                    if (((RAND_ROOM46BOSSSEEKERSUPDATE() >> 8) & 0x1F) == 0) {
                        Sound_PlaySE_800878D0(SE_ROOM46_BOSS_SEEKER);
                    }
                    break;
                case ROOM46_SEEKER_MODE_CREEP:
                    o->vel.vx = d.vx >> 9;
                    o->vel.vz = d.vz >> 9;

                    if (++o->modeTimer > 0x10) {
                        o->modeTimer = 0;
                        o->vel.vx = d.vx >> 6;
                        o->vel.vz = d.vz >> 6;
                        o->mode = ROOM46_SEEKER_MODE_DASH;
                        Sound_PlaySE_800878D0(SE_ROOM46_BOSS_SEEKER);
                    }
                    break;
                case ROOM46_SEEKER_MODE_DASH:
                    if (len <= 0x3FFFF && o->limit == 0xFFFF) {
                        o->limit = 0xF0;
                    }

                    if (++o->modeTimer >= 0x1F || len <= 0x9C3F) {
                        o->modeTimer = 10;
                        o->mode = ROOM46_SEEKER_MODE_BRAKE;
                    }
                    break;
                case ROOM46_SEEKER_MODE_BRAKE:
                    o->vel.vx = o->vel.vx * 15 / 16;
                    o->vel.vz = o->vel.vz * 15 / 16;

                    if (--o->modeTimer == 0) {
                        o->modeTimer = 0;
                        o->mode = ROOM46_SEEKER_MODE_CREEP;
                    }
                    break;
                case ROOM46_SEEKER_MODE_DRIFT:
                    if (o->vel.dashWait != 0 && o->vel.dash == 0) {
                        if (--o->vel.dashWait == 0) {
                            r = RAND_ROOM46BOSSSEEKERSUPDATE();
                            o->vel.dash = ((RAND_ROOM46BOSSSEEKERSUPDATE() >> 8) & 0xF) + 0x14;
                            o->vel.vx = ((r >> 8) & 2) - 1;
                            o->vel.dashWait = ((RAND_ROOM46BOSSSEEKERSUPDATE() >> 8) & 0xF) + 8;
                        }
                    }

                    if (o->vel.dash < 5) {
                        o->vel.vz += 3;
                        o->vel.vx = o->vel.vx * 3 / 4;
                    }

                    if (o->vel.dash != 0) {
                        o->vel.dash--;

                        if (o->vel.vx >= 0) {
                            o->vel.vx += 3;
                        } else {
                            o->vel.vx -= 3;
                        }

                        o->vel.vz = o->vel.vz * 3 / 4;
                    }

                    o->vel.vx = o->vel.vx < -0x20 ? -0x20 : (o->vel.vx > 0x20 ? 0x20 : o->vel.vx);
                    o->vel.vz = o->vel.vz < -0x40 ? -0x40 : (o->vel.vz > 0x40 ? 0x40 : o->vel.vz);

                    if (o->pos.vx < -0x180) {
                        o->pos.vx = -0x180;
                    }

                    if (o->pos.vx > 0xD80) {
                        o->pos.vx = 0xD80;
                    }
                    break;
                }
            }
        }

        o->timer++;
        o->cur.vx = o->pos.vx;
        o->cur.vy = o->pos.vy;
        o->cur.vz = o->pos.vz;

        if (o->state == ROOM46_SEEKER_FLYING) {
            if (ABS(D_800EC2A0_player.posX - o->pos.vx) < 0x200 && ABS(D_800EC2A0_player.posZ - o->pos.vz) < 0x200) {
                SpecterLand_AddHitSphere_8013D890(PTOI(int, &o->shape), PTOI(int, &D_80142260_bossBody), 0x50, 0x200);
            }
        }

        {
            Room46BossAnimRange *a = o->anims;
            if (a->end < ++o->animFrame) {
                o->animFrame = a->start;
            }
        }

        c = 0;

        if (o->state == ROOM46_SEEKER_KNOCKED_AWAY) {
            if (o->timer & 1) {
                c = 0x141E80;
            }
        } else {
            VectorNormalSS((SVECTOR *)&o->vel, &o->dir);
        }

        SpecterLand_DrawModel_8013D63C((DrawModelActor *)o, &sc, c);
    }
}

// ---- The flung driver -----------------------------------------------------

void SpecterLand_Room46Boss_FlungDriverInit_8013EC5C(void) {
    SpecterLand_BindModel_8013D440(3, (AnimObj *)&D_801421C0_flungDriver, &D_801421C0_flungDriver.anims);
    D_801421C0_flungDriver.timer = 0;
}

void SpecterLand_Room46Boss_FlungDriverLaunch_8013EC94(s16 x, s16 y, s16 z) {
    D_801421C0_flungDriver.timer = 0x14;
    D_801421C0_flungDriver.pos.vx = x;
    D_801421C0_flungDriver.pos.vy = y;
    D_801421C0_flungDriver.pos.vz = z;
    D_801421C0_flungDriver.velY = -0x5A;
}

void SpecterLand_Room46Boss_FlungDriverUpdate_8013ECD4(void) {
    VECTOR scale;
    SVECTOR fxPos;
    SVECTOR pos;
    s32 angle;
    u16 frame;

    scale = D_80141384_flungDriverScale;

    if (D_801421C0_flungDriver.timer != 0) {
        frame = D_801421C0_flungDriver.animFrame + 1;
        D_801421C0_flungDriver.animFrame = frame;

        if (D_801421C0_flungDriver.anims->end < frame) {
            D_801421C0_flungDriver.animFrame = D_801421C0_flungDriver.anims->start;
        }

        angle = (D_801421C0_flungDriver.timer << 9) % 4096;
        D_801421C0_flungDriver.dir.vx = rcos(angle);
        D_801421C0_flungDriver.dir.vy = 0;
        D_801421C0_flungDriver.dir.vz = rsin(angle);
        SpecterLand_DrawModel_8013D63C((DrawModelActor *)&D_801421C0_flungDriver, &scale, 0);
        memset(&pos, 0, 8);
        pos.vx = D_801421C0_flungDriver.pos.vx;
        pos.vy = D_801421C0_flungDriver.pos.vy - 0x40;
        pos.vz = D_801421C0_flungDriver.pos.vz;
        fxPos = pos;
        Effect_Spawn_80069918(EFFECT_PUFF, &fxPos);
        Effect_Spawn_80069918(EFFECT_PUFF, &fxPos);
        Effect_Spawn_80069918(0x28, &fxPos);
        Effect_Spawn_80069918(0x30, &fxPos);
        D_801421C0_flungDriver.pos.vy += D_801421C0_flungDriver.velY;
        D_801421C0_flungDriver.velY += 2;
        D_801421C0_flungDriver.timer--;
    }
}

// ---- States and animation -------------------------------------------------

void SpecterLand_Room46Boss_ToIdle_8013EE74(void) {
    SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_IDLE);
    SpecterLand_Room46Boss_SetAnim_8013EF0C(&D_80142260_bossBody, 0);
    D_80141880_bossCtl.idleTimer = 0x1E;
    D_80141880_bossCtl.farTimer = 0;
}

void SpecterLand_Room46Boss_StartFight_8013EEB8(void) {
    D_80141880_bossCtl.dormant = 0;
    SpecterLand_Room46Boss_ToIdle_8013EE74();
    D_80141880_bossCtl.attacks = 0;
    D_80141880_bossCtl.idleTimer = 0x5A;
    SpecterLand_Room46Boss_LoopSEStart_8013DF38(0xB1);
    Sound_PlaySE_800878D0(4);
}

void SpecterLand_Room46Boss_SetState_8013EF00(s8 state) {
    D_80141881_bossState = state;
}

void SpecterLand_Room46Boss_SetAnim_8013EF0C(Room46BossBody *self, s32 anim) {
    if (self->animIdx != anim) {
        u16 frame;

        self->animIdx = anim;
        frame = self->anims[anim].start;
        self->animPlaying = 1;
        self->animHold = 0;
        self->animFrame = frame;
    }
}

void SpecterLand_Room46Boss_StepAnim_8013EF44(Room46BossBody *self) {
    self->animFrame++;
    if (self->animFrame == self->anims[self->animIdx].end) {
        self->animPlaying = 0;
    }

    if (self->anims[self->animIdx].end < self->animFrame) {
        if (self->animHold == 1) {
            self->animFrame = self->animFrame - 1;
        } else {
            self->animFrame = self->anims[self->animIdx].start;
        }
    }
}

// ---- Drawing, the push and the camera -------------------------------------

void SpecterLand_Room46Boss_Draw_8013EFCC(Room46BossBody *a) {
 s32 light;
 s32 phase;

 if(a->recoil) {
  a->posZ -= a->recoil;
  a->recoil += a->recoilStep;
  a->recoilStep += 8;

  if(a->recoil > 0) a->recoil=0;
 }

 light=0;
 if(a->hp==0) { phase=(D_800EC410_game.frame&1)*240; light=phase|0x10000; }
 else if(a->hp==2) { phase=D_80141870_glowPhase&15; if(phase>=8) phase=15-phase; light=(phase<<4)|0x10000; }
 else if(a->hp<2) { phase=D_80141870_glowPhase&7; if(phase>=4) phase=7-phase; light=(phase<<5)|0x10000; }
 SpecterLand_DrawModel_8013D63C((DrawModelActor *)a,D_80141860_bossScale,light);
 D_80141870_glowPhase=(D_80141870_glowPhase+1)&255;
}

void SpecterLand_Room46Boss_PushSpike_8013F0E0(void) {
    s32 x;
    s32 y;

    if (D_80141880_bossCtl.pushTime != 0) {
        x = D_80141880_bossCtl.pushX;
        y = D_80141880_bossCtl.pushZ;
        D_80141880_bossCtl.pushTime--;
        D_800EC2A0_player.moveX = x;
        D_800EC2A0_player.moveZ = y;

        if (D_800EC2A0_player.posZ >= -0xC3F) {
            D_800EC2A0_player.posZ = -0xC40;
        }

        if (D_800EC2A0_player.posZ < -0x1FA4) {
            D_800EC2A0_player.posZ = -0x1FB8;
        }

        D_80141880_bossCtl.pushX = (x * 7) / 8;
        D_80141880_bossCtl.pushZ = (y * 7) / 8;
        Effect_SpawnFrom_8006974C(0xCE, (Vec3s *)&D_800B4E48_playerBodyPoint, D_80141640_effectScripts, 0);
    }
}

// Room 0x46 boss camera hook: frames Spike and the boss during the fight; returns 0 (normal camera) while the boss is dormant, and once the boss is gone from the frame Spike is at x < -0x180 (SE 4, Camera_ResetFollowToEye).
s32 SpecterLand_Room46Boss_Camera_8013F1AC(s32 cam) {
    #ifdef APE_NATIVE
    CamScratch *scr = (CamScratch *)(uintptr_t)psx_scratchpad;
    #else
    CamScratch *scr = (CamScratch *)0x1F800000;
    #endif
    Room46BossBody *ctx = &D_80142260_bossBody;
    s32 ofs;

    if (D_80141880_bossCtl.dormant != 0) {
        return 0;
    }

    if (ctx->active == 0) {
        if (D_80141880_bossCtl.camReleased != 0) {
            return 0;
        }

        if (D_800EC2C4_playerPosX < -0x180) {
            D_80141880_bossCtl.camReleased = 1;
            Camera_ResetFollowToEye_80049534(&D_80141880_bossCtl);
            Sound_PlaySE_800878D0(4);
        }
    }

    if (D_80141880_bossCtl.camReleased != 0) {
        return 0;
    }

    scr->focus.vx = D_800EC2A0_player.posX;
    scr->focus.vy = D_800EC2A0_player.posY - 0x80;
    scr->focus.vz = D_800EC2A0_player.posZ;

    if (ctx->posZ < D_800EC2A0_player.posZ) {
        scr->focus.vz = ctx->posZ;
    }

    scr->atTarget.vy = -0xA00;
    scr->eyeTarget.vx = ((D_800EC2A0_player.posX - 0x600) * 3) / 2 + 0x600;
    scr->eyeTarget.vy = ctx->posY - 0x44C;
    scr->eyeTarget.vz = scr->focus.vz - 0x640;
    scr->atTarget.vx = (D_800EC2A0_player.posX - 0x600) / 2 + 0x600;
    scr->atTarget.vz = scr->eyeTarget.vz + 0xBB8;

    if (D_80141880_bossCtl.state == ROOM46_BOSS_STATE_CHARGE) {
        scr->eyeTarget.vz = scr->eyeTarget.vz + 0x320;
    } else if (((D_80141880_bossCtl.state == ROOM46_BOSS_STATE_MISSILES) || (D_80141880_bossCtl.state == ROOM46_BOSS_STATE_SEEKERS)) &&
               (ctx->posZ < D_800EC2A0_player.posZ)) {
        scr->eyeTarget.vz = scr->eyeTarget.vz + 0x400;
        scr->atTarget.vz = scr->atTarget.vz + 0x400;
        scr->atTarget.vy = scr->atTarget.vy + 0x258;
    } else if (D_80141880_bossCtl.state == ROOM46_BOSS_STATE_RETURN) {
        scr->eyeTarget.vz = scr->eyeTarget.vz - 0x400;
    } else if (D_80141880_bossCtl.state == ROOM46_BOSS_STATE_HIT) {
        ofs = -0x258;

        if (ctx->posX < D_800EC2C4_playerPosX) {
            ofs = 0x258;
        }

        (*(u16 *)&D_800AE9D0_rand1) = (*D_800AE9D0_rand1) * 5 + 1;
        scr->atTarget.vx = scr->atTarget.vx + ((ofs - ctx->velX * 8) + (((*D_800AE9D0_rand1) >> 8) - 0x80));
        (*(u16 *)&D_800AE9D0_rand1) = (*D_800AE9D0_rand1) * 5 + 1;
        scr->eyeTarget.vx = scr->eyeTarget.vx + ((ctx->velX * 8 - ofs) + (((*D_800AE9D0_rand1) >> 8) - 0x80));
        (*D_800AE9D0_rand1) = (*D_800AE9D0_rand1) * 5 + 1;
        scr->eyeTarget.vz = scr->eyeTarget.vz + ((*D_800AE9D0_rand1) >> 8);
    } else if (D_80141880_bossCtl.state == ROOM46_BOSS_STATE_DEFEATED) {
        if (D_80141880_bossCtl.stateTimer >= 0x49) {
            scr->eyeTarget.vz = scr->eyeTarget.vz + 0x400;
            scr->atTarget.vy = scr->atTarget.vy - 0x100;
        } else {
            scr->eyeTarget.vz = scr->eyeTarget.vz - 0x200;
        }
    }

    scr->eyeTarget.vx = (scr->eyeTarget.vx < 0x80) ? 0x80 : ((scr->eyeTarget.vx > 0xB80) ? 0xB80 : scr->eyeTarget.vx);

    if ((D_800EC392_heldGadget == GADGET_SLINGSHOT) && (D_800E69D6_camSlingshotAim != 1)) {
        Slingshot_AimMarker_8004AF98((CameraActor *)cam);
    }

    Camera_EaseAt_80047578((CameraActor *)cam, 8, 0x18, 0x10);
    Camera_EaseEye_80047484((CameraActor *)cam, 8, 0x18, 8);
    return 1;
}

// ---- Missiles -------------------------------------------------------------

void SpecterLand_Room46Boss_MissilesInit_8013F544(void) {
    Room46BossMissile *p;
    s32 i;

    i = 0;
    p = D_801418A0_missiles;
    do {
        SpecterLand_BindModel_8013D440(1, (AnimObj *)p, &p->anims);
        p->active = 0;
        i++;
        p++;
    } while (i < 8);
}

void SpecterLand_Room46Boss_MissileFire_8013F5A8(s16 *pos) {
    s32 i;
    s32 n;
    u16 r;
    u32 nv;
    u32 r2;
    s16 d;

    Player *cam;
    Room46BossMissile *p = D_801418A0_missiles;
    for (i = 0; i < 8; i++, p++) {
        if (p->active == 0) {
            cam = &D_800EC2A0_player;
            p->active = 1;
            p->posX = pos[0];
            p->posY = pos[1];
            r = D_800AE9D0_rand1[0];
            { s32 z = pos[2]; r = r * 5 + 1; p->posZ = z; }
            D_800AE9D0_rand1[0] = r;
            r = (r >> 8) & 0x1F;
            d = (cam->posX - pos[0]) / 24;
            r2 = D_800AE9D0_rand1[0] * 5 + 1; D_800AE9D0_rand1[0] = r2;
            nv = r;
            p->velX = d + nv - 15;
            p->velY = -16;
            p->velZ = ((r2 >> 8) & 0xF) + 30;
            Effect_SpawnFrom_8006974C(0xCA, (Vec3s *)pos, D_80141640_effectScripts, 0);

            for (n = 8; n > 0; n--) {
                Effect_SpawnFrom_8006974C(0xCB, (Vec3s *)pos, D_80141640_effectScripts, 0);
            }

            Sound_PlaySE_800878D0(0x4B);
            return;
        }
    }
}

void SpecterLand_Room46Boss_MissilesUpdate_8013F6F8(void) {
    Tbl t;
    SVECTOR a;
    SVECTOR b;
    s32 i;
    u16 r;
    Room46BossMissile *p;

    t = D_80141394_missileScale;
    i = 0;
    p = D_801418A0_missiles;
    for (; i < 8; i++, p++) {
        if (p->active != 0) {
            if (p->posZ >= -0x1917 || D_800EC2A0_player.posZ - 0x400 < p->posZ) {
                r = (*D_800AE9D0_rand1) * 5 + 1;
                (*D_800AE9D0_rand1) = r;
                r >>= 8;
                p->velY += (r & 3) + 5;
                r = (*(u16 *)&D_800AE9D0_rand1) * 5 + 1;
                (*(u16 *)&D_800AE9D0_rand1) = r;
                r >>= 8;
                p->velZ += (r & 1) + 1;
            }

            p->posX += p->velX + (D_800EC2A0_player.posX - p->posX) / 64;
            p->posY += p->velY;
            p->posZ += p->velZ;
            p->velY++;
            p->velZ += 3;

            if (p->posY >= -0xA20) {
                a.vx = p->posX;
                a.vy = -0xA40;
                a.vz = p->posZ;
                Effect_Spawn_80069918(EFFECT_EXPLOSION, &a);
                Sound_PlaySE_800878D0(0x4D);
                Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
                p->active = 0;
            }

            b.vx = p->posX;
            b.vy = p->posY;
            b.vz = p->posZ + 0x20;
            Effect_SpawnFrom_8006974C(0xCC, (Vec3s *)&b, D_80141640_effectScripts, 0);
            p->cur.vx = p->posX;
            p->cur.vy = p->posY;
            p->cur.vz = p->posZ;
            SpecterLand_AddHitSphere_8013D890(PTOI(int, &p->shape), PTOI(int, &D_80142260_bossBody), 0x50, 0x200);
            VectorNormalSS((SVECTOR *)&p->velX, &p->dir);
            p->animFrame = 0;
            SpecterLand_DrawModel_8013D63C((DrawModelActor *)p, &t, 0);
        }
    }
}

// ---- The fight ------------------------------------------------------------

void SpecterLand_ScreenFlash_8013F954(u32 color) {
    u32 *p;
    u32 *ot;

    p = (u32 *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    setlen(p, 3);
    p[1] = color | 0x62000000;
    p[3] = 0x01000180;
    p[2] = 0;
    addPrim(ot, p);

    p += 4;
    setlen(p, 1);
    p[1] = _get_mode(0, 1, getTPage(0, 1, 0, 0));
    addPrim(ot, p);

    D_800EC410_game.prim = p + 2;
}

// Room 0x46 boss (boss update hook 4): fires missile volleys and homing seekers and charges into the wall at z -0xE80; a hit on the weak point D_801422F8_weakPoint in the states after the crash (0xE, 0x10), by an attack whose word is not 0xDxx/0xFxx, costs 1 of its 5 hp.
void SpecterLand_Room46Boss_Update_8013FA2C(void) {
    // Effect points named by each slot's main use; states reuse the slots, and a memset/fill/copy builds a point in one slot and copies it into another before the call.
    SVECTOR chargeRingPos;
    SVECTOR *pv;
    SVECTOR missilePos;
    SVECTOR seekerPos;
    SVECTOR glowPos;
    SVECTOR scriptFxPos;
    SVECTOR jetStart;
    SVECTOR jetEnd;
    SVECTOR jetFxPos;
    SVECTOR jetRingDir;
    SVECTOR crashPos;
    SVECTOR fx6Pos;
    SVECTOR fx6Pos2;
    SVECTOR crashRingPos;
    SVECTOR fxPos;
    SVECTOR weakFxPos;
    SVECTOR burstPos;
    SVECTOR burstStage;
    MATRIX mA0;
    Room46BossBody *o;
    Room46BossWeakPoint *q;
    CollisionShape *h;
    s32 i;
    s32 t;
    s32 k;
    s32 d;

    o = &D_80142260_bossBody;
    if (o->active == 0) {
        return;
    }

    if (D_80141880_bossCtl.dormant == 0 && D_800EC2A0_player.posZ >= -0x11F7 && D_800EC2A0_player.posX >= -0x180
        && (D_80141880_bossCtl.state == ROOM46_BOSS_STATE_IDLE || D_80141880_bossCtl.state == ROOM46_BOSS_STATE_CHARGE_WINDUP)) {
        D_80141880_bossCtl.farTimer++;
    } else {
        D_80141890_farTimer = 0;
    }

    switch (D_80141881_bossState) {
    case 0:
        break;
    case ROOM46_BOSS_STATE_IDLE:
        o->dir.vz = 0x1000;
        o->spin = 0;
        o->dir.vx = 0;
        o->dir.vy = 0;
        o->posZ = -0x1B40;

        if (D_80141880_bossCtl.farTimer >= 0x32 && D_80141880_bossCtl.attacks > 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_CHARGE_WINDUP);
            D_80141880_bossCtl.stateTimer = 0x3C;
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 1);
            o->animHold = 1;
            chargeRingPos.vx = o->posX;
            chargeRingPos.vy = o->posY - 0xC4;
            chargeRingPos.vz = o->posZ - 0x1CC;
            Effect_SpawnRings_800702E4(&chargeRingPos, (RingEffect *)D_80141708_chargeStartRing, 1, 0, &o->dir);
            Sound_PlaySE_800878D0(0xAC);
        }

        if (D_80141880_bossCtl.idleTimer != 0 && --D_80141880_bossCtl.idleTimer != 0) {
            break;
        }

        if (D_80141880_bossCtl.attacks != 0 && D_80141880_bossCtl.farTimer >= 0x19) {
            break;
        }

        if (D_80141880_bossCtl.attacks == 0 || ((RND_ROOM46BOSSUPDATE() >> 8) & 3) == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(7);
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 0x11);
            Sound_PlaySE_800878D0(0xB3);
        } else {
            SpecterLand_Room46Boss_SetState_8013EF00(2);
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 0xB);
            Sound_PlaySE_800878D0(0xB4);
        }

        D_80141880_bossCtl.idleTimer = 0x1E;
        D_80141880_bossCtl.itemDropped = 0;
        D_80141880_bossCtl.attacks++;
        break;
    case 2:
        if (o->animPlaying == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(3);
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 0xE);
        }
        break;
    case 3:
        if (o->animPlaying == 0) {
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 0xF);
            o->animHold = 1;
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_MISSILES);
            D_8014188C_stateTimer = 0x5A;
        }
        break;
    case ROOM46_BOSS_STATE_MISSILES:
        D_80141880_bossCtl.stateTimer--;
        o->posZ = -0x1B40;
        t = D_80141880_bossCtl.stateTimer;
        if (t % 10 == 0) {
            { u16 x = o->posX;
            missilePos.vx = x - 0xDC;
            missilePos.vy = o->posY - 0x240;
            missilePos.vz = o->posZ - 0x40;

            if (t & 8) {
                missilePos.vx = x + 0xDC;
            } }

            SpecterLand_Room46Boss_MissileFire_8013F5A8((s16 *)&missilePos);
            o->recoilStep = 0x20;
            o->recoil = 0x20;
        }

        if (D_8014188C_stateTimer == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(5);
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 0x10);
        }
        break;
    case 5:
        o->posZ = -0x1B40;

        if (o->animPlaying == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(6);
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 0xD);
            Sound_PlaySE_800878D0(0xB4);
        }
        break;
    case 7:
        if (o->animPlaying == 0) {
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 0x12);
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_SEEKERS);
            D_8014188C_stateTimer = 0xF0;
        }
        break;
    case ROOM46_BOSS_STATE_SEEKERS:
        D_80141880_bossCtl.stateTimer--;
        o->posZ = -0x1B40;

        if (D_80141880_bossCtl.stateTimer == 0xE4) {
            seekerPos.vy = -0xA00;
            seekerPos.vx = o->posX;
            seekerPos.vz = o->posZ + 0x320;
            // the third argument is not read: SeekerSpawn delays each seeker by its slot index (i << 5)
            ((void (*)(SVECTOR *, s32, s32))SpecterLand_Room46Boss_SeekerSpawn_8013E1D0)(&seekerPos, 1, 0);
            ((void (*)(SVECTOR *, s32, s32))SpecterLand_Room46Boss_SeekerSpawn_8013E1D0)(&seekerPos, 0, 0x20);
            ((void (*)(SVECTOR *, s32, s32))SpecterLand_Room46Boss_SeekerSpawn_8013E1D0)(&seekerPos, 4, 0x40);
            ((void (*)(SVECTOR *, s32, s32))SpecterLand_Room46Boss_SeekerSpawn_8013E1D0)(&seekerPos, 4, 0x60);
        }

        if (D_80141880_bossCtl.stateTimer == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(9);
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 0x13);
            Sound_PlaySE_800878D0(0xB3);
        }
        break;
    case 6:
    case 9:
        if (o->animPlaying == 0) {
            SpecterLand_Room46Boss_ToIdle_8013EE74();
        }
        break;
    case ROOM46_BOSS_STATE_CHARGE_WINDUP:
        if (D_80141880_bossCtl.farTimer == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_IDLE);
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 3);
            o->animHold = 1;
            break;
        }

        if (--D_80141880_bossCtl.stateTimer == 0) {
            glowPos.vx = o->posX - 0x80;
            glowPos.vy = o->posY - 0xA4;
            glowPos.vz = o->posZ - 0x200;

            for (i = 0; i < 2; i++) {
                Effect_SpawnGlow_8006EDD8((Bytes8 *)&glowPos, 1, 0x400, 0);
                Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &glowPos);
                glowPos.vx += 0x100;
            }

            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_CHARGE);
            o->velX = 0;
            o->velZ = 0x20;
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
            D_8014188C_stateTimer = 0;
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 4);
            SpecterLand_Room46Boss_LoopSEStop_8013DF60((Unk8013E034 *)0xB1);
            SpecterLand_Room46Boss_LoopSEStart_8013DF38(0xB2);
            Sound_PlaySE_800878D0(0xAD);
        }

        scriptFxPos.vx = o->posX - 0x80;
        scriptFxPos.vy = o->posY - 0x40;
        scriptFxPos.vz = o->posZ - 0x200;

        for (i = 0; i < 2; i++) {
            Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&scriptFxPos, D_80141640_effectScripts, 0);
            Effect_SpawnFrom_8006974C(0xC9, (Vec3s *)&scriptFxPos, D_80141640_effectScripts, 0);
            scriptFxPos.vx += 0x100;
        }

        Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
        break;
    case ROOM46_BOSS_STATE_CHARGE:
        D_80141880_bossCtl.stateTimer++;
        VectorNormalSS((SVECTOR *)&o->velX, &o->dir);
        jetRingDir.vx = 0;
        jetRingDir.vy = 0;
        jetRingDir.vz = -0x1000;
        jetStart.vx = o->posX - 0x80;
        jetStart.vy = o->posY - 0xA4;
        jetStart.vz = o->posZ - 0x200;
        jetEnd.vx = o->posX - 0x80;
        jetEnd.vy = o->posY - 0xA4;
        jetEnd.vz = o->posZ - 0x5E8;
        jetFxPos.vx = o->posX - 0x100;
        jetFxPos.vy = o->posY - 0x40;
        jetFxPos.vz = o->posZ - 0x5E8;
        jetEnd.vx -= o->velX;

        for (i = 0, pv = &jetStart; i < 2; i++) {
            k = 0; // dead store (k is set before its read further down); needed for the byte match
            Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &jetFxPos);
            Effect_Spawn_80069918(EFFECT_PUFF, &jetFxPos);

            if ((D_80141880_bossCtl.stateTimer & 3) == 1) {
                Effect_SpawnRings_800702E4(pv, (RingEffect *)D_80141660_jetRing, 1, 0, &jetRingDir);
            }

            Effect_DrawStrip_8006F430(pv, 2, (struct TexInfo *)D_80141858_jetTexture, 0x20 - D_80141880_bossCtl.stateTimer);
            jetStart.vx += 0x100;
            jetEnd.vx += 0x100;
            jetFxPos.vx += 0x200;
        }

        o->posX += o->velX;
        o->posZ += o->velZ - (5 - o->hp) * 2;
        d = (D_800EC2A0_player.posX - o->posX) / 256;
        if ((s16)d >= -3) {
            if ((s16)d > 3) {
                d = 3;
            }
        } else {
            d = -3;
        }

        { s32 w = (u16)o->velX; o->velX = d + w; }

        if (o->posZ >= -0x127F) {
            o->velZ -= 2;
        } else {
            o->velZ += 4;
        }

        if (o->posZ >= -0xE7F) {
            o->posZ = -0xE80;
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_CRASHED);
            D_8014188C_stateTimer = 0x28;
            crashPos.vx = o->posX;
            crashPos.vy = o->posY - 0x80;
            crashPos.vz = o->posZ + 0x200;
            SpecterLand_Room46Boss_DebrisBurst_8013D8E4((Vec3u *)&crashPos);
            Effect_SpawnRings_800702E4(&crashPos, (RingEffect *)D_801416B4_crashRing, 1, 0, &o->dir);
            { s32 i;

            for (i = 0x10; i > 0; i--) {
                Effect_SpawnFrom_8006974C(0xCD, (Vec3s *)&crashPos, D_80141640_effectScripts, 0);
            }
            }

            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 2);
            o->dir.vx = 0;
            o->dir.vy = 0;
            o->dir.vz = 0x1000;
            SpecterLand_Room46Boss_LoopSEStop_8013DF60((Unk8013E034 *)0xB2);
            SpecterLand_Room46Boss_LoopSEStart_8013DF38(0xB1);
            Sound_PlaySE_800878D0(0xAE);
            Sound_PlaySE_800878D0(0x4D);
        }

        D_80142730_chargeHitPoint.x = o->posX;
        D_80142730_chargeHitPoint.y = o->posY + 0x100;
        D_80142730_chargeHitPoint.z = o->posZ + 0x200;
        SpecterLand_AddHitSphere_8013D890(PTOI(int, &D_80142730_chargeHitPoint), PTOI(int, o), 0x200, 0x200);
        break;
    case ROOM46_BOSS_STATE_CRASHED:
        if (--D_80141880_bossCtl.stateTimer == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_AT_WALL);
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 3);
            o->animHold = 1;
            D_80141880_bossCtl.stateTimer = 0x1E;
        }
        break;
    case ROOM46_BOSS_STATE_AT_WALL:
        if (--D_80141880_bossCtl.stateTimer == 0) {
            SpecterLand_Room46Boss_LoopSEStop_8013DF60((Unk8013E034 *)0xB1);
            SpecterLand_Room46Boss_LoopSEStart_8013DF38(0xB2);
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_REVERSE);

            if (o->posX > 0x600) {
                o->spin = 0x2D;
                SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 6);
            } else {
                o->spin = -0x2D;
                SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 5);
            }

            o->animHold = 1;
            D_8014188C_stateTimer = 0x16;
            o->speed = 0x10;
            o->savedSpin = o->spin;
            Sound_PlaySE_800878D0(0xAF);
        }
        break;
    case ROOM46_BOSS_STATE_REVERSE:
        if (o->animPlaying == 0) {
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, o->animIdx + 2);
        }

        if (--D_80141880_bossCtl.stateTimer == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_PAUSE);
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, o->animIdx + 2);
            o->animHold = 1;
            D_80141880_bossCtl.stateTimer = 0xF;
            SpecterLand_Room46Boss_LoopSEStop_8013DF60((Unk8013E034 *)0xB2);
            SpecterLand_Room46Boss_LoopSEStart_8013DF38(0xB1);
        }

        o->posX -= (o->dir.vx * o->speed) >> 12;
        o->posZ -= (o->dir.vz * o->speed) >> 12;

        if (o->speed < 0x40) {
            o->speed += 4;
        }

        fx6Pos.vx = o->posX + o->dir.vx / 8 + (((u16)RND_ROOM46BOSSUPDATE() >> 8) - 0x80) * 2;
        fx6Pos.vy = o->posY - 0x20;
        fx6Pos.vz = o->posZ + o->dir.vz / 8 + (((u16)RND_ROOM46BOSSUPDATE() >> 8) - 0x80) * 2;
        Effect_Spawn_80069918(EFFECT_PUFF_LARGE, &fx6Pos);
        break;
    case ROOM46_BOSS_STATE_PAUSE:
        o->spin = 0;

        if (--D_80141880_bossCtl.stateTimer == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_DRIVE_OFF);
            D_80141880_bossCtl.stateTimer = 0x16;
            o->speed = 0x10;

            if (o->posX < 0x600) {
                SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 5);
            } else {
                SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 6);
            }

            o->animHold = 1;
            o->spin = o->savedSpin;
            SpecterLand_Room46Boss_LoopSEStop_8013DF60((Unk8013E034 *)0xB1);
            SpecterLand_Room46Boss_LoopSEStart_8013DF38(0xB2);
        }
        break;
    case ROOM46_BOSS_STATE_DRIVE_OFF:
        if (--D_80141880_bossCtl.stateTimer == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_RETURN);
            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 4);
            o->velX = (0x600 - o->posX) / 32;
            o->velZ = -0x20;
            o->spin = 0;
        }

        o->posX += (o->dir.vx * o->speed) >> 12;
        o->posZ += (o->dir.vz * o->speed) >> 12;

        if (o->speed < 0x40) {
            o->speed += 4;
        }
        break;
    case ROOM46_BOSS_STATE_RETURN:
        o->posX += o->velX;
        o->posZ += o->velZ;
        if (o->posZ < -0x15D8) {
            for (i = 0; i < 4; i++) {
                fx6Pos2.vx = o->posX + (((u16)RND_ROOM46BOSSUPDATE() >> 8) - 0x80) * 4;
                fx6Pos2.vy = o->posY - 0x80;
                fx6Pos2.vz = o->posZ;
                Effect_Spawn_80069918(EFFECT_PUFF_LARGE, &fx6Pos2);
            }

            o->spin = 0x44;
            o->velZ += 3;
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);

            if (o->animIdx != 0) {
                Sound_PlaySE_800878D0(0xAF);
            }

            SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 0);
        } else {
            o->velZ -= 0xA;
        }

        if (o->posZ < -0x1CB0) {
            o->velZ = 0;
            o->velX = 0;
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_SETTLE);
            o->spin = 0;
            crashRingPos.vx = o->posX;
            crashRingPos.vy = o->posY - 0x60;
            crashRingPos.vz = o->posZ;
            Effect_SpawnRings_800702E4(&crashRingPos, (RingEffect *)D_801416B4_crashRing, 1, 0, 0);
            Sound_PlaySE_800878D0(0xAF);
        }
        break;
    case ROOM46_BOSS_STATE_SETTLE:
        o->posX += o->velX;
        o->posZ += o->velZ;
        o->velZ++;

        if (o->posZ >= -0x1B3F) {
            D_80141880_bossCtl.stateTimer = 0x3C;
            o->posZ = -0x1B40;
            o->spin = 0;
            SpecterLand_Room46Boss_ToIdle_8013EE74();
            D_80141880_bossCtl.attacks = 0;
            SpecterLand_Room46Boss_LoopSEStop_8013DF60((Unk8013E034 *)0xB2);
            SpecterLand_Room46Boss_LoopSEStart_8013DF38(0xB1);
        }

        o->posX += o->dir.vx >> 8;
        o->posZ += o->dir.vz >> 8;
        break;
    case ROOM46_BOSS_STATE_HIT:
        o->posX += o->velX;
        o->velX = o->velX * 3 / 4;
        if (o->velX != 0) {
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
        }

        if (--D_80141880_bossCtl.stateTimer == 0) {
            SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_AT_WALL);
            D_80141880_bossCtl.stateTimer = 0x14;
            SpecterLand_Room46Boss_LoopSEStop_8013DF60((Unk8013E034 *)0xB1);
        }
        break;
    case ROOM46_BOSS_STATE_DEFEATED:
        if (--D_80141880_bossCtl.stateTimer == 0) {
            D_800E6A7E_zako0Status = 1;
            o->active = 0;
        }

        if (D_80141880_bossCtl.stateTimer == 0x76) {
            Effect_Explosion_8006B450(o->posX, o->posY, o->posZ);
            Sound_PlaySE_800878D0(0xB0);
        }

        if (D_80141880_bossCtl.stateTimer == 0x5A) {
            memset(&weakFxPos, 0, 8);
            weakFxPos.vx = o->posX;
            weakFxPos.vy = o->posY - 0x100;
            weakFxPos.vz = o->posZ;
            fxPos = weakFxPos;
            Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &fxPos);
            SpecterLand_Room46Boss_FlungDriverLaunch_8013EC94(o->posX, o->posY - 0x100, o->posZ);
            Effect_GroundImpact_8006B5D0(o->posX, o->posY - 0x100, o->posZ);
            Sound_PlaySE_800878D0(0xA8);
            Sound_PlaySE_800878D0(0x6E);
        }

        if (D_80141880_bossCtl.stateTimer == 0x62) {
            Sound_PlaySE_800878D0(0x94);
            Sound_PlaySE_800878D0(0x95);
        }

        if ((u32)(D_80141880_bossCtl.stateTimer - 0x44) < 5) {
            SpecterLand_ScreenFlash_8013F954(0xE6F0FF);
            D_80141880_bossCtl.bodyGone = 1;
            D_80141880_bossCtl.flash = 0xDC;
        }

        if (D_80141880_bossCtl.stateTimer == 0x50) {
            memset(&burstPos, 0, 8);
            burstPos.vy = -0xA00;
            burstPos.vx = o->posX;
            burstPos.vz = o->posZ;
            weakFxPos = burstPos;

            for (i = 0; i < 0x18; i++) {
                Effect_SpawnFrom_8006974C(0xCF, (Vec3s *)&weakFxPos, D_80141640_effectScripts, 0);
            }

            SpecterLand_Room46Boss_LoopSEStop_8013DF60((Unk8013E034 *)0xB1);
            Sound_PlaySE_800878D0(0xB0);
        }

        if (D_80141880_bossCtl.stateTimer < 0x48) {
            u8 e = D_80141880_bossCtl.flash;
            if (e != 0) {
                SpecterLand_ScreenFlash_8013F954(((e >> 2) << 16) | ((e >> 1) << 8) | e);
                D_80141880_bossCtl.flash -= 4;
            }
        }

        if (D_8014188C_stateTimer == 0x48) {
            memset(&burstStage, 0, 8);
            burstStage.vy = -0xA00;
            burstStage.vx = o->posX;
            burstStage.vz = o->posZ;
            burstPos = burstStage;

            for (i = 0; i < 0x1E; i++) {
                Effect_SpawnFrom_8006974C(0xCF, (Vec3s *)&burstPos, D_80141640_effectScripts, 0);
            }

            SpecterLand_Room46Boss_DebrisBurst_8013D8E4((Vec3u *)&burstPos);
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&burstPos, 0, 0x800, 5);
            Effect_SpawnGlow_8006EDD8((Bytes8 *)&burstPos, 0, 0x52C, 8);
            Effect_SpawnRings_800702E4(&burstPos, D_80141804_deathRings, 3, 0, 0);
            burstPos.vy = -0xA40;
            Effect_SpawnRings_800702E4(&burstPos, &D_80141804_deathRings[-1], 1, 6, 0); // the 0x54-byte template before deathRings: the second half of D_8014175C_hitRing
            burstPos.vy = -0xBA4;
            Effect_SpawnRings_800702E4(&burstPos, &D_80141804_deathRings[-1], 1, 0xD, 0);
            burstPos.vy = -0xD20;
            Effect_SpawnRings_800702E4(&burstPos, &D_80141804_deathRings[-1], 1, 0x16, 0);
            Sound_PlaySE_800878D0(0x6C);
            Sound_PlaySE_800878D0(0x82);
            Collision_Remove_80072078((CollisionShape *)&o->posX);
            Collision_Remove_80072078((CollisionShape *)&D_8014231C_weakPointShape);
        }

        if ((u32)(D_80141880_bossCtl.stateTimer - 0x2F) < 0x15) {
            if ((D_80141880_bossCtl.stateTimer & 7) == 0) {
                Sound_PlaySE_800878D0(0x6C);
            }

            if ((D_80141880_bossCtl.stateTimer & 7) == 3) {
                Sound_PlaySE_800878D0(0x95);
            }
        }

        if (D_8014188C_stateTimer >= 0x1F) {
            Camera_Shake_80048A20(CAMERA_SHAKE_LARGE);
            SpecterLand_Room46Boss_RumbleHigh_8013DE6C();
        } else {
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            SpecterLand_Room46Boss_RumbleLow_8013DE44();
        }
        break;
    }

    {
    s32 w;

    if (o->posX < 0x80) {
        w = 0x80;
    } else if (o->posX > 0xB80) {
        w = 0xB80;
    } else {
        w = o->posX;
    }

    o->posX = w;
    }

    if ((u32)(D_80141881_bossState - 0xE) < 3 || (u32)(o->hp - 1) < 3) {
        for (i = 2; i >= 0; i--) {
            fxPos.vx = o->posX + (((u16)RND_ROOM46BOSSUPDATE() >> 8) - 0x80) * 2;
            fxPos.vy = o->posY - (((RND_ROOM46BOSSUPDATE() >> 8) & 0x7F) + 0x80);
            fxPos.vz = o->posZ + (((u16)RND_ROOM46BOSSUPDATE() >> 8) - 0x80) * 2;

            if (i == 0 && o->hp < 3) {
                Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&fxPos);
            } else {
                Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &fxPos);
            }
        }
    }

    if (D_80141880_bossCtl.state == ROOM46_BOSS_STATE_DEFEATED) {
        if (D_80141880_bossCtl.bodyGone == 0) {
            SpecterLand_Room46Boss_Draw_8013EFCC(o);
        }
    } else {
        SpecterLand_Room46Boss_StepAnim_8013EF44(o);
        Matrix_Identity_8004639C(&mA0);
        RotMatrixY(o->spin, &mA0);
        ApplyMatrixSV(&mA0, &o->dir, &o->dir);
        VectorNormalSS(&o->dir, &o->dir);
        SpecterLand_Room46Boss_Draw_8013EFCC(o);
        D_801422F8_weakPoint.posX = o->posX;
        D_801422F8_weakPoint.posY = o->posY - 0x80;
        D_801422F8_weakPoint.posZ = o->posZ - 0x200;

        if (o->weakHitCooldown != 0) {
            o->weakHitCooldown--;
        }

        if (o->bodyHitCooldown != 0) {
            o->bodyHitCooldown--;
        }
    }

    if (D_80141880_bossCtl.state != ROOM46_BOSS_STATE_DEFEATED) {
        q = &D_801422F8_weakPoint;
        if ((q->contact >> 28) == CONTACT_HIT_BY_ATTACK && o->weakHitCooldown == 0) {
            {
            CollisionShape *hh;
            hh = Collision_GetShape_800721D0((u16)o->contact & 0xFFF);
            weakFxPos.vx = q->posX;
            weakFxPos.vy = q->posY - 0x80;
            weakFxPos.vz = q->posZ - 0x80;

            if ((D_80141880_bossCtl.state == ROOM46_BOSS_STATE_CRASHED || D_80141880_bossCtl.state == ROOM46_BOSS_STATE_AT_WALL) && (hh->attack & 0xFF00) != 0xD00 && (hh->attack & 0xFF00) != 0xF00) {
                SpecterLand_Room46Boss_DebrisBurst_8013D8E4((Vec3u *)&weakFxPos);
                Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
                Effect_Spawn_80069918(EFFECT_EXPLOSION, &weakFxPos);
                Effect_SpawnGlow_8006EDD8((Bytes8 *)&weakFxPos, 0, 0x300, 0);
                SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_HIT);
                SpecterLand_Room46Boss_SetAnim_8013EF0C(o, 3);
                o->animHold = 1;
                D_80141880_bossCtl.stateTimer = 0x14;

                if (o->posX > D_800EC2C4_playerPosX) {
                    o->velX = 0x80;
                } else {
                    o->velX = -0x80;
                }

                Sound_PlaySE_800878D0(0x4D);
                Sound_PlaySE_800878D0(0x82);

                if (--o->hp == 0) {
                    SpecterLand_Room46Boss_SeekersClear_8013E1AC();
                    SpecterLand_Room46Boss_SetState_8013EF00(ROOM46_BOSS_STATE_DEFEATED);
                    D_8014188C_stateTimer = 0x82;
                    Player_SetMode_8007B3D4(PLAYER_MODE_LOCK);
                }
            } else {
                Effect_Spawn_80069918(0x117, &weakFxPos);
                Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
                Sound_PlaySE_800878D0(0x60);
            }
            }

            SpecterLand_Room46Boss_RumbleHit_8013DE1C();
            o->weakHitCooldown = 0x10;
        }

        if (D_80141880_bossCtl.state != ROOM46_BOSS_STATE_DEFEATED && (o->contact >> 28) == CONTACT_HIT_BY_ATTACK && (*(u32 *)&o->recoil & 0xFFFF0000) == 0
            && D_80141880_bossCtl.state != ROOM46_BOSS_STATE_CRASHED && D_80141880_bossCtl.state != ROOM46_BOSS_STATE_HIT) {
            h = Collision_GetShape_800721D0((u16)o->contact & 0xFFF);
            k = Collision_GetType_80072214((u16)o->contact & 0xFFF);
            burstPos.vy = -0xA00;
            burstPos.vx = o->posX;
            burstPos.vz = o->posZ;
            Effect_SpawnRings_800702E4(&burstPos, (RingEffect *)D_8014175C_hitRing, 1, 0, 0);

            if ((h->attack & 0xFF00) != 0xD00 && (h->attack & 0xFF00) != 0xE00 && (h->attack & 0xFF00) != 0xF00 && k != 2) {
                burstStage.vy = 0;
                burstStage.vx = D_800EC2A0_player.posX - o->posX;
                burstStage.vz = D_800EC2A0_player.posZ - o->posZ;
                VectorNormalSS(&burstStage, &burstStage);
                D_80141880_bossCtl.pushTime = 0x14;
                D_80141880_bossCtl.pushX = burstStage.vx / 32;
                D_80141880_bossCtl.pushY = 0;
                D_80141880_bossCtl.pushZ = burstStage.vz / 32;
                Effect_Spawn_80069918(EFFECT_FLASH_BLUE, D_800B4E48_playerBodyPoint);
            }

            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            Sound_PlaySE_800878D0(0x82);
            Sound_PlaySE_800878D0(0x4B);
            SpecterLand_Room46Boss_RumbleHit_8013DE1C();
            o->bodyHitCooldown = 0x10;
        }
    }

    SpecterLand_Room46Boss_DebrisUpdate_8013DA4C();
    SpecterLand_Room46Boss_FlungDriverUpdate_8013ECD4();

    if (D_80141881_bossState != ROOM46_BOSS_STATE_DEFEATED) {
        SpecterLand_Room46Boss_MissilesUpdate_8013F6F8();
        SpecterLand_Room46Boss_SeekersUpdate_8013E2BC();
        SpecterLand_Room46Boss_PushSpike_8013F0E0();
    }
}
