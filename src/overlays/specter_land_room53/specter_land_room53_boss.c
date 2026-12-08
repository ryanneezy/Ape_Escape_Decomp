// specter_land_room53_boss.c: the Specter Land room 0x53 boss, 0x8013D000-0x80140274,
// SpecterLand_Room53Boss_RumbleStrong_8013D000 .. SpecterLand_Room53Boss_Update_8013FD74 in address order (30
// functions). One of the developers' original files, recovered from the link layout: it opens the overlay, at its
// load address; its object's data (0x80140274-0x80140D60) follows, and this linker puts each object's data right
// behind its code, so the data closes the object. Every object starts 16-aligned here, so
// only 8 of its function starts could begin an object unseen (16-aligned, no padding before them); none of them
// shows anything either way, so it is one file as far as the layout shows. The file name is ours: no string in the
// overlay names a source file. It builds in 2 parts, because no single setting of this build
// reproduces the whole file: most of it with GCC 2.8.1 -O2 -G0 -mhard-float and gas;
// SpecterLand_Room53Boss_UpdateShockwave_8013D860: GCC 2.8.1 -O2 -G0 -mhard-float with maspsx.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Model_EmitPrims_800180D8
#define DECLARES_D_800E6A7E_zako0Status
#include "ctx.h"
#include "zako.h"
#include "game.h"
#include "room53boss.h"
#include "roomgrid.h"
#include "player.h"
#include "inline_n.h"
#include "ottag.h"
#include "libgpu.h"
#include "collision.h"
#include "roommodel.h"
#include "gpuwords.h"
#include "gadget.h"
#include "matrix.h"
#include "camera.h"
#include "sound.h"
#include "effect.h"
#include "pad.h"
#include "libgte.h"
#include "libc.h"

// Declared as `s16 D_800E6A7E_zako0Status[]` (zako.h declares `u16 D_800E6A7E_zako0Status`): the shipped code in this
// file needs it.
extern s16 D_800E6A7E_zako0Status[];

#define ADDP(q) (((OtTag *)(q))->addr = ot[1].addr, ot[1].addr = PTOI(u32, q))

//  ldv0 / stsxy through $t4 ($12) loaded with a constant scratchpad address.
// The li is its own statement so the compiler can schedule the preceding
// load above it; no "$12" clobber, which would keep $t4 out of the later
#ifndef APE_NATIVE
// mult result the original allocates there. Local, gte_extra.h style.
#define gte_li12( a ) __asm__ volatile ( \
        "li     $12, %0"                 \
        : : "i"( a ) )

#define gte_ldv0_12( ) __asm__ volatile ( \
        "lwc2   $0, 0( $12 );"            \
        "lwc2   $1, 4( $12 )" )

#define gte_stsxy_li( a ) __asm__ volatile ( \
        "li     $12, %0;"                    \
        "swc2   $14, 0( $12 )"               \
        : : "i"( a ) : "memory" )
#endif

typedef struct Elem {
    s32 pad[6];
    s32 modelOfs;                       // .ZED offset of this entry's model data
    s32 animOfs;                        // .ZED offset of this entry's animation block (u16 count at +0, the {start, end} table from +4)
} Elem;

typedef struct Scratch {
    #ifdef APE_NATIVE
    u32 cols[240];                      // colours the prim emitters read (scratchpad (uintptr_t)psx_scratchpad): GTE-lit model colours, or the tint itself when tint is nonzero
    #else
    u32 cols[240];                      // colours the prim emitters read (scratchpad 0x1F800000): GTE-lit model colours, or the tint itself when tint is nonzero
    #endif
    s16 fogScale;                       // scratchpad draw block +0x3C0
    s16 fogStart;                       // scratchpad draw block +0x3C2
    s16 clutOffset;                     // scratchpad draw block +0x3C4 (0 here)
    s16 uvOffset;                       // scratchpad draw block +0x3C6 (0 here)
    u8 pad3C8[0x2C];
    u8 emitFlags;                       // scratchpad draw block +0x3F4 (6 here, as Model_DrawWithClut)
} Scratch;

typedef struct {
    char pad0[0xC];
    s32 eyeY;                           // CameraActor.eye.vy (read as a word; only the low half reaches the s16 eyeOfs)
    char pad10[0x1C];
    s32 roll;                           // CameraActor.roll (bossCtl.roll degrees * 4096 / 360)
} Room53BossCameraHookActor;

typedef struct Thing {
    CollisionShape *obj;
    s16 x;
    s16 y;
    s16 z;
} Thing;

typedef struct {
    u32 tag;
    u32 rgbc;
    u32 xy0;
    u32 uv0;
    u32 xy1;
    u32 uv1;
    u32 xy2;
    u16 uv2;
    u16 pad2;
    u32 xy3;
    u16 uv3;
    u16 pad3;
} PFT4;

typedef struct {
    u32 tag;
    u32 mode;
    u32 rgbc;
    u32 xy;
    u32 uv;
    u32 wh;
} SprM;

typedef struct {
    u8 pad[0x2C];
    u32 sxy;
} Scr;

typedef union { Scr *p; u32 i; } SP;

// Declared as taking ot and verts as s32 * and p as PrimHead * (the definition takes void *, union ModelPrims and
// void *): the shipped code in this file needs it.
void Model_EmitPrims_800180D8(s32 *ot, PrimHead *p, s32 *verts);

typedef struct {
    OtTag tag;
    u32 rgbc;
    u32 xy;
} Tile1;

typedef struct {
    OtTag tag;
    u32 mode;
    u32 rgbc;
    u32 xy;
    u32 uvc;
    u32 wh;
} Room53BossDrawHudSprM;

typedef struct {
    OtTag tag;
    u32 c0;
    u32 xy0;
    u32 c1;
    u32 xy1;
    u32 c2;
    u32 xy2;
    u32 c3;
    u32 xy3;
} PolyG4;

typedef struct {
    u8 u;
    u8 v;
    u8 w;
    u8 h;
    s16 x;
    s16 y;
} Icon;

typedef struct {
    OtTag tag;
    u32 code;
    u32 xy0;
    u32 xy1;
} LineW;

typedef struct {
    OtTag tag;
    u32 tpage;
    u32 code;
    u32 xy;
    u32 uvclut;
    u32 wh;
} TSprt;

typedef struct {
    u8 pad0[0x20];
    SVECTOR v;
    u8 pad28[4];
    s32 sxy;
} Room53BossUpdateScr;

void SpecterLand_Room53Boss_ResetShockwave_8013D804(void);
void SpecterLand_Room53Boss_ClearMissiles_8013DE14(void);
void SpecterLand_Room53Boss_ClearZaps_8013E4D8(void);
void SpecterLand_Room53Boss_ClearLockOns_8013E8C0(void);
void SpecterLand_Room53Boss_ClearReadout_8013F4F0(void);

// ---- Rumble and item drop -------------------------------------------------

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    DR_TPAGE *tpage;
    LineW *lineW;
    PFT4 *pFT4;
    PolyFT4Words *polyFT4;
    PolyG4 *polyG4;
    Room53BossDrawHudSprM *room53BossDrawHudSprM;
    SprM *sprM;
    TSprt *tSprt;
    Tile1 *tile1;
} PacketCursor;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 *D_80140870_partModels[8] = { 0 };
ZakoAnimBlock *D_80140898_partAnims[8] = { 0 };
Room53BossPart D_80140470_bossParts[8] = { 0 };
Room53BossCtl D_801408C0_bossCtl = { 0 };
extern u8 D_80140944_shockwaveActive;
Room53BossShockwave D_80140900_shockwave = { 0 };
extern s32 D_801408C4_lockOnWait;
// Effect scripts for Effect_SpawnFrom_8006974C, indexed by effect kind - 0xC8; each runs to the next.
s16 D_80140290[] = {
    30, 192, 12079, 48, 10, 43, 37, 64, 64, 64, 39, 3, 35, 8, 8, 19, 48, 24, 48, 24, 32, 32, 1, 20, 12, 36, 3645,
    3645, 24, 3686, 3686, 3686, 3, 4,
};
s16 D_801402D4[] = {
    30, 192, 12079, 48, 0, 43, 37, 110, 110, 110, 40, 2, 2, 9, 512, 256, 250, 20, 512, 256, 35, 30, 34, 19, 64, 32,
    128, 128, 64, 48, 2, 30, 14, 12, 36, 3686, 3686, 24, 3686, 3686, 3686, 23, 0, 0, 9, 3, 4, 0,
};
s16 D_80140334[] = {
    30, 192, 12079, 48, 0, 43, 37, 110, 110, 64, 40, 2, 2, 9, 512, 256, 250, 20, 512, 256, 35, 10, 11, 19, 64, 32,
    128, 128, 32, 24, 2, 30, 14, 12, 36, 3686, 3686, 24, 3686, 3686, 3686, 23, 0, 0, 9, 3, 4, 0,
};
s16 *D_80140394_effectScripts[3] = { D_80140290, D_801402D4, D_80140334 };
Room53BossMissile D_80140948_missiles[4] = { 0 };
u8 D_801403A0_missileTrailRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 32, 0, 0, 0, 165, 255, 172, 126, 0, 0, 63, 63, 60, 60, 60, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 0, 0,
    0, 18, 0, 19, 0, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_80140448_missileTrailTexture[] = { 172, 126, 60, 0, 192, 0, 47, 47 };
Room53BossZap D_80140AB8_zaps[16] = { 0 };
u8 D_80140CF8_nextZap = 0;
Room53BossLockOn D_80140D00_lockOns[4] = { 0 };
SVECTOR D_80140280 = { 0, -13824, 4792, 0 };
extern s32 D_801408CC_hitTimer;
// One element: its draw loop (i = 0; i >= 0; i--) visits only [0].
Icon D_80140450_hudSprites[] = { { 0, 128, 47, 39, 169, 109 } };
extern SVECTOR D_801408E4_muzzlePoint;
Room53BossReadout D_80140D30_readout = { 0 };
extern SVECTOR D_801408EC_zapPoint;
RingEffect D_801403F4_knockbackRing = {
    { 0 }, 0, 0, 0, 32, 1370, 1300, -91, 0x7CAC, 40, 168, 31, 14, 10503728, { 0 }, 196865, -700, 0, 0, 32, 0, 0, 0,
    0, 0,
};
extern Room53BossPart D_801407F0_bossPart7[]; // D_80140470_bossParts[7]
u8 D_80140458_dormantScale[] = { 0, 20, 0, 0, 0, 20, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

void SpecterLand_Room53Boss_RumbleStrong_8013D000(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xC8, 0xA);
}

// No caller in this overlay or in main. bns.0B0000 has the same Pad_Vibrate wrapper (SpecterLand_Room56Boss_RumbleWeak) and does call it.
void SpecterLand_Room53Boss_RumbleWeak_8013D028(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x3C, 2);
}

// No caller in this overlay or in main. bns.0B0000 has the same Pad_Vibrate wrapper (SpecterLand_Room56Boss_RumbleMid) and does call it.
void SpecterLand_Room53Boss_RumbleMid_8013D050(void) {
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x78, 2);
}

void SpecterLand_Room53Boss_DropItem_8013D078(s32 pos) {
    s32 item;
    u16 temp;

    item = ITEM_COOKIE;

    if (D_800EC388_playerCookies >= 3) {
        temp = (D_800AE9D0_rand1 * 5) + 1;
        D_800AE9D0_rand1 = temp;

        if ((temp >> 8) & 1) {
            item = ITEM_FLASH_BULLET;

            if (D_800EC410_game.slingFlashMax == D_800F5281_slingAmmoFlash) {
                item = ITEM_ENERGY_CHIP;
            }
        }
    }

    Items_Drop_80083B78(item, (void *)pos, 3, 0);
}

// ---- Init, models and the camera ------------------------------------------

void SpecterLand_Room53Boss_BindPartModel_8013D10C(s32 idx, Room53BossPart *mdl, void **outAnim) {
    ZedHeader *h;
    Elem *e;
    ZakoAnimBlock *p;
    AnimRange *q;
    u8 *base;

    h = (ZedHeader *)D_800EC410_game.zakoData;
    base = (u8 *)h + h->spawnsOfs;
    D_80140870_partModels[idx] = (u8 *)h + ((Elem *)(base + (idx * 0x20)))->modelOfs;
    e = (Elem *)(base + (idx * 0x20));
    D_80140898_partAnims[idx] = p = (D_800EC410_game.zakoData + e->animOfs);
    q = p->ranges;
    *outAnim = q;
    mdl->animData = q + p->count;
    Model_BindAuto_80015BC0((SkinnedModel *)mdl, D_80140870_partModels[idx]);
}

// Room 0x53 (AMUSEF6) boss. The boss starts dormant (D_801408C0_bossCtl.dormant = 1) with 6 hits (hp); Mechanism_BossTriggerUpdate wakes it through SpecterLand_Room53Boss_Activate.
void SpecterLand_Room53Boss_Init_8013D1AC(void) {
    s32 i;
    Room53BossPart *a;
    ZakoSpawn *e;
    ZedHeader *h;

    i = 0;
    a = D_80140470_bossParts;
    h = (ZedHeader *)D_800EC410_game.zakoData;
    D_800E6A7E_zako0Status[0] = 0;
    e = (ZakoSpawn *)((u8 *)h + h->spawnsOfs);

    for (; i < 8; i++, a++) {
        SpecterLand_Room53Boss_BindPartModel_8013D10C(i, a, &a->anims);
        a->posY = -0x3600;
        a->unk74 = 0;
        a->posX = 0;
        a->posZ = 0x12B8;
        a->dir.vx = 0;
        a->dir.vy = 0;
        a->dir.vz = -0x1000;

        if (e[i].type == 0xD4) {
            Collision_Set_80071EA4(5, (CollisionShape *)&a->posX, (CollisionOwner *)a);
            a->hitWord = 0;
            a->collFlags = -0x4000;
            a->radius = 0x230;
            a->height = 0x384;
        }
    }

    D_801408C0_bossCtl.unk8 = 1;
    D_801408C0_bossCtl.frame = 0;
    D_801408C0_bossCtl.lockOnWait = 0;
    D_801408C0_bossCtl.hitTimer = 0;
    D_801408C0_bossCtl.roll = 0;
    D_801408C0_bossCtl.recoil = 0;
    D_801408C0_bossCtl.knockTimer = 0;
    D_801408C0_bossCtl.dormant = 1;
    D_801408C0_bossCtl.hp = 6;
    D_801408C0_bossCtl.lockOnCount = 0;
    SpecterLand_Room53Boss_ClearReadout_8013F4F0();
    SpecterLand_Room53Boss_ClearLockOns_8013E8C0();
    SpecterLand_Room53Boss_ClearMissiles_8013DE14();
    SpecterLand_Room53Boss_ClearZaps_8013E4D8();
    SpecterLand_Room53Boss_ResetShockwave_8013D804();
}

// ModelHdr fields as SpecterLand_Room53Boss_EmitModelTinted_8013D324 uses them:
//   colourCount: colour count (Model_BindAuto Hdr.colourCount)
//   colours: CVECTOR colour words after the header (+0xC), lit by the GTE
void SpecterLand_Room53Boss_EmitModelTinted_8013D324(s32 *ot, s32 *verts, BoundModel *mdl, s32 tint) {
    #ifdef APE_NATIVE
    Scratch *sp = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    Scratch *sp = (Scratch *)0x1F800000;
    #endif
    PrimHead *temp = mdl->prims;
    s32 i;
    u32 *src;
    u32 *dst;

    if (tint == 0) {
        dst = sp->cols;
        src = mdl->model->colours;

        for (i = 0; i < mdl->model->colourCount; i++) {
            gte_ldirv(0x1000, 0, 0);
            gte_ldrgb(&src[i]);
            gte_cc();
            gte_strgb(&dst[i]);
        }
    } else {
        dst = sp->cols;

        for (i = 0; i < mdl->model->colourCount; i++) {
            dst[i] = tint;
        }
    }

    sp->uvOffset = 0;
    sp->clutOffset = 0;
    sp->emitFlags = EMIT_FLAG_NO_SUBDIV | EMIT_FLAG_NO_FOG_BLEND;
    sp->fogScale = D_800EC060_roomGrid.fogScale;
    sp->fogStart = D_800EC060_roomGrid.fogStart;
    Model_EmitPrims_800180D8(ot, temp, verts);
}

s32 SpecterLand_Room53Boss_DrawPart_8013D43C(Room53BossPart *part, void *scale, s32 tint) {
    SVECTOR pos;
    s32 screen;
    s32 flags;
    s32 depth;
    s16 x;
    s16 y;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    pos.vx = part->posX;
    pos.vy = part->posY;
    pos.vz = part->posZ;
    depth = RotTransPers(&pos, &screen, &flags, &flags);
    x = screen;
    y = screen >> 16;

    if (x < -0x80 || x > 0x200 ||
        y < -0x80 || y > 0x1C8 || depth > 0x1000 || depth <= 0) {
        return 1;
    }

    Matrix_FromDir_8001486C(&part->dir, part->boneMats);
    ScaleMatrix(part->boneMats, scale);
    Model_PoseBones_800157A0((SkinnedModel *)part, 3);
    Model_ProjectVerts_80016A80((SkinnedModel *)part);
    SpecterLand_Room53Boss_EmitModelTinted_8013D324((s32 *)(D_800EC410_game.db[D_800EC410_game.bufIdx].ot), (s32 *)&D_800E7DC0_projVerts, (BoundModel *)part, tint);
    return 0;
}

// Off (returns 0) while dormant. Otherwise the eye target is boss part 0 raised by Spike's XZ distance / 8 + 0x280 and the look-at target is Spike (y - 0x80), so the camera looks down at Spike from above the boss; DrawHud / DrawReadout draw a screen overlay on top. The camera roll follows bossCtl.roll.
s32 SpecterLand_Room53Boss_CameraHook_8013D57C(Room53BossCameraHookActor *cam) {
    #ifdef APE_NATIVE
    SVECTOR *p = (SVECTOR *)(uintptr_t)psx_scratchpad;
    #else
    SVECTOR *p = (SVECTOR *)0x1F800000;
    #endif
    Room53BossPart *obj = D_80140470_bossParts;
    SVECTOR d;
    s32 dist;
    s32 h;

    if (D_801408C0_bossCtl.dormant != 0) {
        return 0;
    }

    cam->roll = (D_801408C0_bossCtl.roll << 12) / 360;

    p[2].vx = D_800EC2A0_player.posX;
    p[2].vy = D_800EC2A0_player.posY - 0x80;
    p[2].vz = D_800EC2A0_player.posZ;
    p[1].vx = D_800EC2A0_player.posX;
    p[1].vy = D_800EC2A0_player.posY - 0x80;
    p[1].vz = D_800EC2A0_player.posZ;

    d.vx = D_800EC2A0_player.posX - obj->posX;
    d.vy = 0;
    d.vz = D_800EC2A0_player.posZ - obj->posZ;

    dist = SquareRoot0(d.vx * d.vx + d.vz * d.vz);

    p[0].vx = obj->posX;
    h = dist / 8 + 0x280;
    p[0].vy = obj->posY - h;
    if (p[0].vy > obj->posY - 0x280) {
        p[0].vy = obj->posY - 0x280;
    }

    p[0].vz = obj->posZ;

    Camera_EaseAt_80047578((CameraActor *)cam, 0x10, 0x10, 0x10);
    Camera_EaseEye_80047484((CameraActor *)cam, 8, 0x10, 8);
    D_801408C0_bossCtl.eyeOfs = cam->eyeY + 0x3690;
    return 1;
}

void SpecterLand_Room53Boss_AddHitSphere_8013D708(Thing *part, s32 owner, s16 radius) {
    s32 dx;
    s32 dz;
    CollisionShape *obj;

    dx = D_800EC2A0_player.posX - part->x;
    dz = D_800EC2A0_player.posZ - part->z;
    if (((dx * dx) + (dz * dz)) > 0x24000) {
        part->obj = 0;
        return;
    }

    obj = Collision_AllocShape_80072280();
    part->obj = obj;
    if (obj != 0) {
        part->obj->x = part->x;
        part->obj->y = part->y;
        part->obj->z = part->z;
        part->obj->radius = radius;
        part->obj->attack = 1;
        part->obj->flags = COLLSHAPE_KNOCK_AIRBORNE;
        Collision_Set_80071EA4(7, part->obj, (CollisionOwner *)owner);
    }
}

// ---- Shockwave ------------------------------------------------------------

void SpecterLand_Room53Boss_ResetShockwave_8013D804(void) {
    D_80140944_shockwaveActive = 0;
}

// ZakoAI_Type47_80054810 case 0x1B also calls an 0x8013D810; that is level 27 (bns.09C000), not this overlay.
void SpecterLand_Room53Boss_StartShockwave_8013D810(Bytes8 *pos) {
    if (D_80140900_shockwave.state == ROOM53_SHOCKWAVE_OFF) {
        D_80140900_shockwave.state = ROOM53_SHOCKWAVE_WAIT;
        D_80140900_shockwave.timer = 0x32;
        *(Bytes8 *)&D_80140900_shockwave.pos = *pos;
    }
}

void SpecterLand_Room53Boss_UpdateShockwave_8013D860(void) {
    SVECTOR v;
    Room53BossShockwave *b;
    Room53BossShockwave *p;
    s32 i;
    s32 j;
    s32 ang;
    s32 sw;
    s32 sh;
    u32 sc;

    b = &D_80140900_shockwave;
    if (b->state == ROOM53_SHOCKWAVE_WAIT) {
        if (--b->timer == 0) {
            b->state = ROOM53_SHOCKWAVE_CHARGE;
            Sound_PlaySE_800878D0(0x8E);
            Sound_PlaySE_800878D0(0x92);
            Sound_PlaySE_800878D0(0x95);
        }
    }

    if (b->state == ROOM53_SHOCKWAVE_CHARGE) {
        if (++b->timer >= 0x1F) {
            b->state = ROOM53_SHOCKWAVE_RING;
            b->addShape = 1;
            b->n = 0x20;
            b->angle = 0x38E;
            b->clut = 0x7C2C;
            b->timer = 0;
            b->cy = 0;
            b->cx = 0;
            b->uv = 0x3F2F0008;
            b->color = 0x909090;
            b->m = D_800B1C90_rotX90Matrix;
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
            SpecterLand_Room53Boss_ClearLockOns_8013E8C0();
            D_801408C4_lockOnWait = 0x3C;
            Sound_PlaySE_800878D0(0x94);
            Sound_PlaySE_800878D0(0x95);
        } else {
            for (j = 0; j < 4; j++) {
                v.vx = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) * 4;
                v.vy = -0x3800;
                v.vz = 0x10B8;
                Effect_SpawnFrom_8006974C(j / 2 + 0xC9, (Vec3s *)&v, D_80140394_effectScripts, 0);
            }

            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
        }
    }

    if (b->state == ROOM53_SHOCKWAVE_RING) {
        b->outerZ = -0x200;
        b->r1 = b->timer * 96 + 0x100 + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 2;
        b->r2 = b->timer * 96 + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 2;
        b->m = D_800B1C90_rotX90Matrix;
        b->color += 0xFFFDFDFE;
        p = b;

        if (b->shape != 0 && (b->shape->contact >> 28) == CONTACT_ATTACK_LANDED) {
            b->addShape = 0;
        } else if (b->addShape != 0) {
            b->shape = (Room53BossShape *)Collision_AllocShape_80072280();
            if (b->shape != 0) {
                s16 d = p->r1 - p->r2;
                ((CollisionShape *)b->shape)->x = p->pos.vx;
                ((CollisionShape *)b->shape)->y = p->pos.vy - 0x80;
                ((CollisionShape *)b->shape)->z = p->pos.vz;
                ((CollisionShape *)b->shape)->radius = p->r1;   // the ring radius
                ((CollisionShape *)b->shape)->height = abs(d);  // the ring half width (|r1 - r2|)
                ((CollisionShape *)b->shape)->attack = 0x201;
                ((CollisionShape *)b->shape)->flags = 0x200;
                Collision_Set_80071EA4(COLLISION_RING, (CollisionShape *)b->shape, 0);
            }
        }

        Effect_DrawRing_8006FA70((RingEffect *)p);
        sw = p->r1;
        sh = p->r2;
        sc = p->color;
        p->r1 += (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 2 - 0x100;
        p->color = (p->color & 0xFEFEFE) >> 1;
        p->r2 += (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 2 - 0x100;
        Effect_DrawRing_8006FA70((RingEffect *)p);
        p->r1 = sw;
        p->r2 = sh;
        p->color = sc;
        ang = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0xFF) * 8 + 0x800;

        for (i = 0; i < 8; i++) {
            v.vx = (rcos(ang) * p->r1) >> 12;
            v.vy = -0x3680;
            v.vz = ((rsin(ang) * p->r1) >> 12) + 0x12B8;
            Effect_SpawnFrom_8006974C(i / 4 + 0xC9, (Vec3s *)&v, D_80140394_effectScripts, 0);
        }

        if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x1F) == 0) {
            Sound_PlaySE_800878D0(0x95);
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
        }

        if (++b->timer >= 0x29) {
            b->state = ROOM53_SHOCKWAVE_OFF;
        }
    }
}

// ---- Missiles -------------------------------------------------------------

void SpecterLand_Room53Boss_ClearMissiles_8013DE14(void) {
    s32 i;
    Room53BossMissile *p;

    i = 3;
    p = D_80140948_missiles;
    do {
        p->state = ROOM53_MISSILE_FREE;
        i--;
        p++;
    } while (i >= 0);
}

void SpecterLand_Room53Boss_SpawnMissile_8013DE38(s32 unused, SVECTOR *src) {
    Room53BossMissile *p;
    s32 i;
    s32 n;

    n = 3;
    p = D_80140948_missiles;
    do {
        if (p->state == ROOM53_MISSILE_FREE) {
            p->state = 1;
            p->timer = 1;
            p->target = *src;
            p->target.vy += 0xC0;

            for (i = 0; i < 8; i++) {
                p->trail[i] = D_801408C0_bossCtl.muzzle;
            }

            return;
        }

        p++;
    } while (--n >= 0);
}

void SpecterLand_Room53Boss_UpdateMissiles_8013DEEC(void) {
    SVECTOR d;
    Vec3i v2;
    Vec3i v;
    Room53BossMissile *q;
    s32 i;
    s32 j;
    s32 k;
    s32 n;
    u8 c;

    for (i = 3, q = D_80140948_missiles; i >= 0; i--, q++) {
        if (q->state == ROOM53_MISSILE_FREE) {
            continue;
        }

        for (j = 6; j >= 0; j--) {
            q->trail[j + 1] = q->trail[j];
        }

        switch (q->state) {
        case 1:
            q->size = 1;
            c = 0x40 - q->timer;
            Effect_DrawTexturedSphere_8006E614(&q->trail[0], q->timer * 24, 4, (c << 16) | (c << 8) | c);
            q->timer = q->timer * 3 / 4;
            if (q->timer == 0) {
                n = ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80;
                q->vy = -((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 11) - 0x18;
                q->vx = n / 3;
                q->vz = -((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) / 4;
                q->state = ROOM53_MISSILE_FLYING;
                q->count = 0;
                Effect_SpawnRings_800702E4(&q->trail[0], (RingEffect *)D_801403A0_missileTrailRing, 1, 0, (SVECTOR *)&q->vx);
                Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
                Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &q->trail[0]);

                for (k = 0; k < 5; k++) {
                    Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&q->trail[0], D_80140394_effectScripts, 0);
                }

                Sound_PlaySE_800878D0(0x8F);
                Sound_PlaySE_800878D0(0x77);
            }
            break;
        case ROOM53_MISSILE_FLYING:
            q->count++;

            if (q->size < 0x14) {
                q->size += 2;
            }

            d.vx = q->target.vx - q->trail[0].vx;
            d.vy = q->target.vy - q->trail[0].vy;
            d.vz = q->target.vz - q->trail[0].vz;

            if (VectorNormalSS(&d, &d) <= 0x960F || q->count >= 0x40 ||
                (q->shape != 0 && (q->shape->contact >> 28) == CONTACT_ATTACK_LANDED)) {
                q->trail[0].vy = -0x3620;
                q->state = ROOM53_MISSILE_ENDED;
                q->timer = q->count;
                Effect_Spawn_80069918(EFFECT_FLASH_YELLOW_2, &q->trail[0]);
                Effect_SpawnRings_800702E4(&q->trail[0], (RingEffect *)D_801403A0_missileTrailRing, 1, 0, 0);
            } else {
                SpecterLand_Room53Boss_AddHitSphere_8013D708((Thing *)q, PTOI(s32, D_80140470_bossParts), 0x80);
            }

            q->vx = (q->vx * 925) >> 10;
            q->vy = (q->vy * 925) >> 10;
            q->vz = (q->vz * 925) >> 10;
            q->vx = q->vx + (d.vx >> 8);
            { u16 t = q->vy + 4; q->vy = t + (d.vy >> 8); }
            q->vz = q->vz + (d.vz >> 8);
            q->trail[0].vx += q->vx;
            q->trail[0].vy += q->vy;
            q->trail[0].vz += q->vz;
            q->vx = q->vx < -0xC4 ? -0xC4 : (q->vx > 0xC4 ? 0xC4 : q->vx);
            q->vy = q->vy < -0xC4 ? -0xC4 : (q->vy > 0xC4 ? 0xC4 : q->vy);
            q->vz = q->vz < -0xC4 ? -0xC4 : (q->vz > 0xC4 ? 0xC4 : q->vz);

            if (q->trail[0].vy >= -0x3640) {
                q->trail[0].vy = -0x3640;
            }

            v.x = q->trail[0].vx;
            v.y = q->trail[0].vy;
            v.z = q->trail[0].vz;
            v2 = v;
            Shadow_Draw_8001F624((s32 *)&v2, -0x3610, 0x40, 0);
            break;
        case ROOM53_MISSILE_ENDED:
            if (--q->timer == 0) {
                q->state = ROOM53_MISSILE_FREE;

                if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0xF) == 0) {
                    SpecterLand_Room53Boss_DropItem_8013D078(PTOI(s32, &q->trail[0]));
                }
            }
            break;
        }
    }

    for (i = 3, q = D_80140948_missiles; i >= 0; i--, q++) {
        if (q->state != ROOM53_MISSILE_FREE) {
            Effect_DrawStrip_8006F430(&q->trail[0], 7, (struct TexInfo *)D_80140448_missileTrailTexture, q->size);
        }
    }
}

// ---- Zaps -----------------------------------------------------------------

void SpecterLand_Room53Boss_ClearZaps_8013E4D8(void) {
    s32 i;
    Room53BossZap *p;

    i = 15;
    p = D_80140AB8_zaps;

    for (; i >= 0; i--) {
        p->count = 0;
        p++;
    }

    D_80140CF8_nextZap = 0;
}

// Called through a cast where the bytes need it: calls that pass s32 where it takes s8.
void SpecterLand_Room53Boss_SpawnZap_8013E500(SVECTOR *pos, SVECTOR *to, s32 randomOffset, s8 unk20, s8 unk21) {
    Room53BossZap *p;
    u32 r;

    p = &D_80140AB8_zaps[D_80140CF8_nextZap];
    p->count = 8;
    p->unk1D = 1;
    p->from = *pos;
    p->to = to;
    r = D_800AE9D0_rand1 * 5 + 1;
    D_800AE9D0_rand1 = r;
    p->seed = (r >> 4) & 0xFF0;
    p->unk20 = unk20;
    p->unk21 = unk21;

    if (randomOffset == 0) {
        p->unkC.vx = 0;
        p->unkC.vy = 0;
        p->unkC.vz = 0;
    } else {
        r = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = r;
        p->unkC.vx = ((r >> 8) & 0x1F) - 0x10;
        r = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = r;
        p->unkC.vy = ((r >> 8) & 0xF) - 7;
        r = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = r;
        p->unkC.vz = ((r >> 8) & 0x1F) - 0x10;
    }

    p->unk14 = p->unkC;
    D_80140CF8_nextZap = (D_80140CF8_nextZap + 1) % 16;
}

void SpecterLand_Room53Boss_DrawZaps_8013E650(void) {
    SVECTOR buf[9];
    SVECTOR a;
    SVECTOR b;
    Room53BossZap *e;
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
    e = D_80140AB8_zaps;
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
                {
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

            Effect_DrawStrip_8006F430(buf, e->count, (struct TexInfo *)D_800B1C70_boltStripTex, 8);
            e->count = e->count - 1;
        }
    }
}

// ---- Lock-ons -------------------------------------------------------------

void SpecterLand_Room53Boss_ClearLockOns_8013E8C0(void) {
    s32 i;
    Room53BossLockOn *p;

    i = 3;
    p = D_80140D00_lockOns;
    do {
        p->active = 0;
        i--;
        p++;
    } while (i >= 0);
}

void SpecterLand_Room53Boss_StartLockOn_8013E8E4(void) {
    s32 i = 3;
    Room53BossLockOn *p = D_80140D00_lockOns;
    s32 flag = 1;
    s32 type = 0x1B;
    Player *src = &D_800EC2A0_player;
    s32 alpha = 0x40;

    do {
        i--;

        if (p->active == 0) {
            p->active = flag;
            p->timer = type;
            p->x = src->posX;
            p->y = src->posY - 0x40;
            p->z = src->posZ;
            p->size = alpha;
            // Called through a cast where the bytes need it: calls that pass 4 arguments.
            ((void (*)(s32, s32, Player *, s32))Sound_PlaySE_800878D0)(0x18, i, src, flag);
            return;
        }

        p++;
    } while (i >= 0);
}

// Each active lock-on marker is drawn at the spot StartLockOn recorded (Spike's position then, not his current one), its size * 3 / 4 per frame; after 0x1B frames SpawnMissile fires a homing missile at that spot, and once the lock-on count exceeds 0x11 + rand(0..7) StartShockwave runs.
void SpecterLand_Room53Boss_UpdateLockOns_8013E97C(void) {
    SVECTOR v;
    SVECTOR tv;
    Room53BossLockOn *e;
    PacketCursor p;
    u32 *ot;
    s32 i;
    s32 j;
    s32 col;
    s32 sz;
    s32 h;
    s32 x0, x1, y0, y1;
    s32 w;
    s16 sx;
    s16 sy;
    s32 u;
    Room53BossCtl *b;
    u8 c;
    #ifdef APE_NATIVE
    Scr *scr = (Scr *)(uintptr_t)psx_scratchpad;
    #else
    Scr *scr = (Scr *)0x1F800000;
    #endif

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    p.pFT4 = (PFT4 *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 3, e = D_80140D00_lockOns; i >= 0; i--, e++) {
        if (e->active == 0) {
            continue;
        }

        v.vx = e->x;
        v.vy = e->y - 0x80;
        v.vz = e->z;
        gte_ldv0(&v);
        gte_rtps();
        gte_stsxy(&scr->sxy);
        sy = scr->sxy >> 16;
        sx = scr->sxy;
        e->size = e->size * 3 / 4;

        if (e->timer < 9) {
            u = (e->timer & 1) * 96;
        } else {
            u = (e->timer & 2) * 24;
        }

        col = 0x78;
        sz = e->size;

        for (j = 3; j >= 0; j--) {
            if (e->timer >= 20) {
                col = j * 16 + 16;
            } else {
                j = 0;
            }

            setlen(p.pFT4, 9);
            p.pFT4->rgbc = ((col & 0xFF) << 16) | ((col & 0xFF) << 8) | (col & 0xFF) | 0x2E000000;
            h = sz + 0x13;
            y0 = (sy - h) << 16;
            w = sz + 0x17;
            x0 = (sx - w) & 0xFFFF;
            p.pFT4->xy0 = y0 | x0;
            x1 = (sx + w) & 0xFFFF;
            p.pFT4->xy1 = y0 | x1;
            y1 = (sy + h) << 16;
            p.pFT4->xy2 = y1 | x0;
            p.pFT4->xy3 = y1 | x1;
            p.pFT4->uv0 = ((u16)u + 0x30) | 0x38778000;
            p.pFT4->uv1 = ((u16)u + 0x5F) | 0x288000;
            p.pFT4->uv2 = (u + 0x30) | 0xA700;
            p.pFT4->uv3 = (u + 0x5F) | 0xA700;
            addPrim(&ot[1], p.pFT4);
            p.pFT4++;
            sz = sz * 4 / 3;
        }

        if (e->timer < 20 && (e->timer & 1)) {
            SprM *s = p.sprM;
            setlen(s, 5);
            s->mode = _get_mode(0, 1, getTPage(0, 0, 512, 0));
            s->rgbc = 0x67000000;
            s->xy = ((sy << 16) + 0xFFE00000) | ((sx - 0x40) & 0xFFFF);
            s->wh = 0x100030;
            s->uv = 0x3877A800;
            addPrim(&ot[1], s);
            p.pFT4 = (PFT4 *)(s + 1);
        }

        if (--e->timer == 0) {
            SpecterLand_Room53Boss_SpawnMissile_8013DE38(PTOI(s32, D_80140470_bossParts), (SVECTOR *)e);
            b = &D_801408C0_bossCtl;
            e->active = 0;
            b->recoil = 0x10;
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            c = ++b->lockOnCount;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            if (c > ((D_800AE9D0_rand1 >> 8) & 7) + 0x11) {
                tv = D_80140280;
                b->lockOnCount = 0;
                SpecterLand_Room53Boss_StartShockwave_8013D810((Bytes8 *)&tv);
            }
        }
    }

    D_800EC410_game.prim = p.pFT4;
}

// ---- HUD ------------------------------------------------------------------

void SpecterLand_Room53Boss_DrawHud_8013EE04(void) {
    Scr *scr;
    PacketCursor p;
    OtTag *ot;
    s32 i;
    s32 col;
    s16 y;
    u16 sx;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    i = D_801408C0_bossCtl.frame % 3;
    p.b = (u8 *)D_800EC410_game.prim;
    #ifdef APE_NATIVE
    scr = (Scr *)(uintptr_t)psx_scratchpad;
    #else
    scr = (Scr *)0x1F800000;
    #endif
    ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (; i < 0xB8; i += 3) {
        setlen(p.b, 2);
        p.tile1->rgbc = 0x69FFFFFF;
        p.tile1->xy = (i & 0xFFFF) | 0x800000;
        ADDP(p.b);
        p.tile1++;
        setlen(p.b, 2);
        p.tile1->rgbc = 0x69FFFFFF;
        p.tile1->xy = ((0x180 - i) & 0xFFFF) | 0x800000;
        ADDP(p.b);
        p.tile1++;
    }

    for (i = D_801408C0_bossCtl.frame % 3; i < 0x78; i += 3) {
        setlen(p.b, 2);
        p.tile1->rgbc = 0x69FFFFFF;
        p.tile1->xy = (i << 16) | 0xC0;
        ADDP(p.b);
        p.tile1++;
        setlen(p.b, 2);
        p.tile1->rgbc = 0x69FFFFFF;
        p.tile1->xy = ((0x100 - i) << 16) | 0xC0;
        ADDP(p.b);
        p.tile1++;
    }

    for (i = 0; i >= 0; i--) {
        if ((D_801408C0_bossCtl.lockOnWait & 7) < 5) {
            setlen(p.b, 5);
            p.room53BossDrawHudSprM->mode = _get_mode(0, 1, getTPage(0, 0, 512, 0));
            p.room53BossDrawHudSprM->rgbc = 0x67000000;
            p.room53BossDrawHudSprM->xy = (D_80140450_hudSprites[i].y << 16) | (u16)D_80140450_hudSprites[i].x;
            p.room53BossDrawHudSprM->wh = (D_80140450_hudSprites[i].h << 16) | D_80140450_hudSprites[i].w;
            p.room53BossDrawHudSprM->uvc = (D_80140450_hudSprites[i].v << 8) | D_80140450_hudSprites[i].u | 0x38770000;
            ADDP(p.b);
            p.room53BossDrawHudSprM++;
        }
    }

    setlen(p.b, 5);
    p.room53BossDrawHudSprM->mode = _get_mode(0, 1, getTPage(0, 0, 512, 0));
    p.room53BossDrawHudSprM->rgbc = 0x67000000;
    p.room53BossDrawHudSprM->xy = ((D_801408C0_bossCtl.spikeSY - 0x20) << 16) | ((D_801408C0_bossCtl.spikeSX - 0x40) & 0xFFFF);
    p.room53BossDrawHudSprM->wh = 0x100030;
    p.room53BossDrawHudSprM->uvc = 0x3877A830;
    ADDP(p.b);
    p.room53BossDrawHudSprM++;

    if (D_801408C0_bossCtl.dist < 0x47C && (D_801408C0_bossCtl.frame & 7) < 3) {
        setlen(p.b, 9);
        p.polyFT4->c0 = 0x2E000040;
        p.polyFT4->xy0 = 0x400058;
        p.polyFT4->xy1 = 0x400128;
        p.polyFT4->xy2 = 0xC00058;
        p.polyFT4->xy3 = 0xC00128;
        p.polyFT4->uv0 = 0x3877C000;
        p.polyFT4->uv1 = 0x28C068;
        p.polyFT4->uv2 = 0xD300;
        p.polyFT4->uv3 = 0xD368;
        ADDP(p.b);
        p.polyFT4++;
    }

    col = D_801408CC_hitTimer;
    col = ((0xAA - col * 4) << 16) | ((0x3C - col * 2) << 8) | (col * 6 + 0x28);

    if (D_80140900_shockwave.state == ROOM53_SHOCKWAVE_CHARGE) {
        col = D_80140900_shockwave.timer & 0xF;
        if (col >= 8) {
            col = 15 - col;
        }

        col = ((0xAA - col * 8) << 16) | ((0x40 - col * 4) << 8) | (col * 12 + 0x28);
    }

    setlen(p.b, 8);
    p.polyG4->c0 = 0x3A000000;
    p.polyG4->xy0 = 0;
    p.polyG4->c1 = col;
    p.polyG4->xy1 = 0x180;
    p.polyG4->c2 = col;
    p.polyG4->xy2 = 0x1000000;
    p.polyG4->c3 = 0;
    p.polyG4->xy3 = 0x1000180;
    ADDP(p.b);
    p.polyG4++;
    setDrawTPage(p.tpage, 0, 1, getTPage(0, 1, 0, 0));
    ADDP(p.b);
    p.tpage++;
    gte_ldv0(&D_801408E4_muzzlePoint);
    gte_rtps();
    gte_stsxy(&scr->sxy);
    y = ((s32)scr->sxy >> 16) - 0x20;
    sx = scr->sxy;

    if (y < 0x92) {
        y = 0x92;
    }

    setlen(p.b, 5);
    p.room53BossDrawHudSprM->mode = _get_mode(0, 1, getTPage(1, 0, 384, 0));
    p.room53BossDrawHudSprM->rgbc = 0x65000000;
    p.room53BossDrawHudSprM->xy = ((y + D_801408C0_bossCtl.roll + D_801408C0_bossCtl.recoil) << 16) | (((s16)sx - 0x2E + D_801408C0_bossCtl.roll * 4) & 0xFFFF);
    p.room53BossDrawHudSprM->wh = 0x71005C;
    p.room53BossDrawHudSprM->uvc = 0x3FE04852;
    ADDP(p.b);
    p.room53BossDrawHudSprM++;
    D_800EC410_game.prim = p.b;
}

void SpecterLand_Room53Boss_ClearReadout_8013F4F0(void) {
    s32 i;

    for (i = 0; i < 0x12; i++) {
        D_80140D30_readout.len[i] = 0;
        D_80140D30_readout.cur = 0;
        D_80140D30_readout.timer = 0;
    }
}

// ---- Knockback and the readout --------------------------------------------

void SpecterLand_Room53Boss_UpdatePlayerKnockback_8013F520(void) {
    SVECTOR pos;
    Room53BossCtl *p;
    s32 c;
    s32 t;
    s16 timer;
    u16 u;
    s16 px;
    s16 py;
    s16 pz;

    px = D_800EC2A0_player.posX;
    py = D_800EC2A0_player.posY;
    pz = D_800EC2A0_player.posZ;
    D_801408EC_zapPoint.vx = px;
    D_801408EC_zapPoint.vy = py - 0x80;
    D_801408EC_zapPoint.vz = pz;
    p = (Room53BossCtl *) ((u8 *) &D_801408EC_zapPoint - offsetof(Room53BossCtl, zapPoint));
    timer = p->knockTimer;
    u = p->knockTimer;

    if (timer != 0) {
        c = u - 1;
        t = p->knockX;
        p->knockTimer = c;
        D_800EC2A0_player.moveX = t / 2;
        D_800EC2A0_player.moveZ = p->knockZ;
        p->knockX = t * 7 / 8;
        p->knockY = p->knockY * 7 / 8;
        p->knockZ = p->knockZ * 7 / 8;

        if ((c & 3) == 0) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            pos.vx = px + (((D_800AE9D0_rand1 >> 8) - 0x80) * 2);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            pos.vy = py - (D_800AE9D0_rand1 >> 8);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            pos.vz = pz + (((D_800AE9D0_rand1 >> 8) - 0x80) * 2);
            SpecterLand_Room53Boss_SpawnZap_8013E500(&pos, &D_801408EC_zapPoint, 1, 8, 0x20);
        }
    }
}

// D_800AF430_zakoHandlers[0] also holds 0x8013F694; that entry belongs to Dinosaur Valley (bns.033000), not to this function.
void SpecterLand_Room53Boss_KnockbackPlayer_8013F694(Room53BossPart *self, s32 div) {
    Vec3s v;
    s32 x;
    s32 y;
    s32 z;
    s32 tmp;

    if (D_801408C0_bossCtl.knockTimer == 0) {
        v.x = D_800EC2A0_player.posX - self->posX;
        v.y = 0;
        v.z = D_800EC2A0_player.posZ - self->posZ;
        VectorNormalSS((SVECTOR *)&v, (SVECTOR *)&v);
        x = v.x / div;
        y = v.y / div;
        z = v.z / div;
        D_801408C0_bossCtl.knockTimer = 0x14;
        tmp = (u16)D_800EC2A0_player.posX;
        v.x = tmp;
        v.y = D_800EC2A0_player.posY - 0x80;
        tmp = (u16)D_800EC2A0_player.posZ;
        v.z = tmp;
        D_801408C0_bossCtl.knockX = x;
        D_801408C0_bossCtl.knockY = y;
        D_801408C0_bossCtl.knockZ = z;
        // Called through a cast where the bytes need it: calls that pass 4 arguments.
        ((void (*)(s32, Vec3s *, s32, s32))Effect_Spawn_80069918)(EFFECT_FLASH_BLUE, &v, tmp, y);
        v.x = self->posX;
        v.y = D_800EC2A0_player.posY;
        v.z = self->posZ;
        Effect_SpawnRings_800702E4((SVECTOR *)&v, &D_801403F4_knockbackRing, 1, 0, 0);
        Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
        Sound_PlaySE_800878D0(0x82);
        Sound_PlaySE_800878D0(0x4B);
        SpecterLand_Room53Boss_RumbleStrong_8013D000();
    }
}

void SpecterLand_Room53Boss_DrawReadout_8013F848(void) {
    PacketCursor p;
    u32 *ot;
    s32 i;
    s32 j;
    s32 n;
    u16 r;

    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    p.b = (u8 *)D_800EC410_game.prim;

    if ((D_801408C0_bossCtl.frame & 7) < 4) {
        p.b[3] = 3;
        p.lineW->code = 0x420C280A;
        p.lineW->xy0 = ((D_80140D30_readout.cur * 6 + 0x5C) << 16) | (D_80140D30_readout.len[D_80140D30_readout.cur] * 3 + 0xFC);
        p.lineW->xy1 = ((D_80140D30_readout.cur * 6 + 0x5C) << 16) | (D_80140D30_readout.len[D_80140D30_readout.cur] * 3 + 0xFF);
        addPrim(&ot[1], p.b);
        p.lineW++;
    }

    for (i = 0; i < 0x12; i++) {
        r = D_80140D30_readout.seed[i];

        for (j = 0; j < D_80140D30_readout.len[i]; j++) {
            r = r * 5 + 1;
            p.b[3] = 5;
            p.tSprt->tpage = _get_mode(0, 1, getTPage(0, 1, 512, 0));
            p.tSprt->code = 0x660C280A;
            p.tSprt->xy = ((i * 6 + 0x58) << 16) | (u16)(j * 3 + 0xFC);
            p.tSprt->wh = 0x50002;
            p.tSprt->uvclut = 0x3877B800 | ((r & 7) << 2);
            addPrim(&ot[1], p.b);
            p.tSprt++;
        }
    }

    n = 0;

    if (D_80140D30_readout.timer != 0) {
        if (--D_80140D30_readout.timer == 0) {
            n = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 1) + 1;
        }
    } else {
        D_80140D30_readout.len[D_80140D30_readout.cur]++;
        if (D_80140D30_readout.len[D_80140D30_readout.cur] >= 6 && (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0xF) == 0) {
            D_80140D30_readout.timer = ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x3F;
        }

        if (D_80140D30_readout.len[D_80140D30_readout.cur] >= 0x1E) {
            n = 1;
        }
    }
    while (n != 0) {
        {
        s32 k;
        k = D_800AE9D0_rand1;
        D_80140D30_readout.cur++;
        k = D_800AE9D0_rand1 = k * 5 + 1;
        if (((k >> 8) & 0x1F) == 0) {
            D_80140D30_readout.cur = 0;
            {
                u8 *q;
                // clears len[17..0] through a byte cursor at the readout + row; len[i] in a plain loop is strength-reduced
                // differently; needed for the byte match
                for (i = 0x11, q = (u8 *)&D_80140D30_readout + i; i >= 0; i--, q--) {
                    q[offsetof(Room53BossReadout, len)] = 0;
                }
            }
        } else if (D_80140D30_readout.cur >= 0x12) {
            D_80140D30_readout.cur--;

            for (i = 0; i < 0x11; i++) {
                D_80140D30_readout.seed[i] = D_80140D30_readout.seed[i + 1];
                D_80140D30_readout.len[i] = D_80140D30_readout.len[i + 1];
            }
        }
        }

        D_80140D30_readout.len[D_80140D30_readout.cur] = 0;
        n--;
        D_80140D30_readout.seed[D_80140D30_readout.cur] = (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8;
    }

    D_800EC414_gamePrim = p.b;
}

// ---- The fight ------------------------------------------------------------

void SpecterLand_Room53Boss_Activate_8013FC74(void) {
    D_801408C0_bossCtl.dormant = 0;
    D_801408C0_bossCtl.lockOnWait = 0x1E;
}

void SpecterLand_Room53Boss_UpdateDormant_8013FC8C(void) {
    s32 i;
    SVECTOR v;
    Room53BossPart *o;

    for (i = 0; i < 1; i++) {
        D_801407F0_bossPart7[i].animFrame = 0;
        SpecterLand_Room53Boss_DrawPart_8013D43C(&D_801407F0_bossPart7[i], D_80140458_dormantScale, 0);
    }

    o = D_801407F0_bossPart7;
    v.vy = 0;
    v.vx = D_800EC2A0_player.posX - o->posX;
    v.vz = D_800EC2A0_player.posZ - o->posZ;
    if (v.vx * v.vx + v.vz * v.vz <= 0x19C98F) {
        SpecterLand_Room53Boss_KnockbackPlayer_8013F694(o, 0x14);
    }

    SpecterLand_Room53Boss_UpdatePlayerKnockback_8013F520();
    SpecterLand_Room53Boss_DrawZaps_8013E650();
}

// When hp reaches 0 (6 counted hits) it sets D_800E6A7E_zako0Status (zako slot 0 status) = 1, which Mechanism_BossTriggerUpdate waits for, and goes dormant again. Spike is kept inside radius 0xF00 of (0, 0x1000).
void SpecterLand_Room53Boss_Update_8013FD74(void) {
    #ifdef APE_NATIVE
    Room53BossUpdateScr *scr = (Room53BossUpdateScr *)(uintptr_t)psx_scratchpad;
    #else
    Room53BossUpdateScr *scr = (Room53BossUpdateScr *)0x1F800000;
    #endif
    Room53BossPart *obj = D_80140470_bossParts;
    Room53BossCtl *b = &D_801408C0_bossCtl;
    SVECTOR v;
    SVECTOR w;
    CollisionShape *o;
    s32 k;
    s16 sx;
    s32 sy;
    s32 t;
    s32 i;
    s16 tx;

    if (b->dormant != 0) {
        SpecterLand_Room53Boss_UpdateDormant_8013FC8C();
        return;
    }

    v.vx = D_800EC2A0_player.posX;
    v.vy = 0;
    v.vz = D_800EC2A0_player.posZ - 0x1000;

    if (VectorNormalSS(&v, &v) > 0xE10000) {
        D_800EC2A0_player.posX = (v.vx * 15) >> 4;
        D_800EC2A0_player.posZ = ((v.vz * 15) >> 4) + 0x1000;
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    tx = D_800EC2A0_player.posX;
    #ifdef APE_NATIVE
    gte_li12(((uintptr_t)psx_scratchpad + 0x20));
    #else
    gte_li12(0x1F800020);
    #endif
    scr->v.vx = tx;
    scr->v.vy = D_800EC2A0_player.posY - 0x80;
    scr->v.vz = D_800EC2A0_player.posZ;
    gte_ldv0_12();
    gte_rtps();
    #ifdef APE_NATIVE
    gte_stsxy_li(((uintptr_t)psx_scratchpad + 0x2C));
    #else
    gte_stsxy_li(0x1F80002C);
    #endif
    sx = scr->sxy;
    b->spikeSX = sx;
    sy = scr->sxy >> 16;
    b->spikeSY = sy;
    if (b->lockOnWait == 0 && b->spikeSX > 0xA0 && b->spikeSX < 0xE0 && b->spikeSY > 0x68 && b->spikeSY < 0x98 && D_800EC2A0_player.posZ > 0) {
        SpecterLand_Room53Boss_StartLockOn_8013E8E4();
        b->lockOnWait = 0xF;
    }

    if ((obj->contact >> 28) == CONTACT_HIT_BY_ATTACK && D_801408C0_bossCtl.hitTimer == 0) {
        o = Collision_GetShape_800721D0(*(u16 *)&obj->contact & 0xFFF);
        k = Collision_GetType_80072214(*(u16 *)&obj->contact & 0xFFF);
        if ((o->attack & 0xFF00) != 0xD00 && (o->attack & 0xFF00) != 0xF00 && k != 2) {
            D_801408C0_bossCtl.hitTimer = 0x20;
            SpecterLand_Room53Boss_ClearLockOns_8013E8C0();

            if ((o->attack & 0xFF00) != 0xE00) {
                SpecterLand_Room53Boss_KnockbackPlayer_8013F694(obj, 0xC);
            }

            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
            Sound_PlaySE_800878D0(0x79);
            SpecterLand_Room53Boss_RumbleStrong_8013D000();

            if (--D_801408C0_bossCtl.hp == 0) {
                (*D_800E6A7E_zako0Status) = 1;
                D_801408C0_bossCtl.dormant = 1;
            }
        }
    }

    D_801408C0_bossCtl.frame++;

    if (D_801408C0_bossCtl.lockOnWait != 0) {
        D_801408C0_bossCtl.lockOnWait--;
    }

    if (D_801408C0_bossCtl.recoil != 0) {
        D_801408C0_bossCtl.recoil = D_801408C0_bossCtl.recoil * 7 / 8;
    }

    D_801408C0_bossCtl.roll = 0;

    if (D_801408C0_bossCtl.hitTimer != 0) {
        D_801408C0_bossCtl.hitTimer--;
    }

    if (D_801408C0_bossCtl.hitTimer > 0x10) {
        t = D_801408C0_bossCtl.hitTimer - 0x14;
        D_801408C0_bossCtl.roll = t * ((t & 2) - 1);
    }

    v.vx = D_800EC2A0_player.posX - obj->posX;
    v.vy = 0;
    v.vz = D_800EC2A0_player.posZ - obj->posZ;
    VectorNormalSS(&v, &v);
    D_801408C0_bossCtl.muzzle.vy = obj->posY + D_801408C0_bossCtl.eyeOfs;
    w.vx = D_800EC2A0_player.posX - obj->posX;
    w.vy = 0;
    w.vz = D_800EC2A0_player.posZ - obj->posZ;
    D_801408C0_bossCtl.muzzle.vx = obj->posX + v.vx / 22;
    D_801408C0_bossCtl.muzzle.vz = obj->posZ + v.vz / 22;
    D_801408C0_bossCtl.dist = SquareRoot0(w.vx * w.vx + w.vz * w.vz);
    if (D_801408C0_bossCtl.knockTimer == 0 && D_801408C0_bossCtl.dist < 0x300) {
        SpecterLand_Room53Boss_KnockbackPlayer_8013F694(obj, 0x18);
        SpecterLand_Room53Boss_ClearLockOns_8013E8C0();
        Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
        w.vy = 0;
        w.vx = obj->posX - 0x800;
        w.vz = obj->posZ - 0x384;

        for (i = 0; i < 6; i++) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            w.vy = obj->posY - ((D_800AE9D0_rand1 >> 5) & 0x7F8) - 0x100;
            ((void (*)(SVECTOR *, void *, s32, s32, s32))SpecterLand_Room53Boss_SpawnZap_8013E500)(&w, &D_801408EC_zapPoint, 1, 0x10, 0x80);
            w.vx = -w.vx;
        }
    }

    SpecterLand_Room53Boss_UpdatePlayerKnockback_8013F520();
    SpecterLand_Room53Boss_UpdateLockOns_8013E97C();
    SpecterLand_Room53Boss_UpdateMissiles_8013DEEC();
    SpecterLand_Room53Boss_DrawZaps_8013E650();
    SpecterLand_Room53Boss_UpdateShockwave_8013D860();
    SpecterLand_Room53Boss_DrawReadout_8013F848();
    SpecterLand_Room53Boss_DrawHud_8013EE04();
}
