// specters_factory_rooms38_3a.c: Specter's Factory rooms 0x38-0x3A: their enemies, mechanisms and the tank camera,
// 0x8013D000-0x80141368, SpecterFactory_TankCamBoard_8013D000 .. SpecterFactory_TankIdle_80141128 in address order
// (60 functions). One of the developers' original files, recovered from the link layout: it opens the overlay, at
// its load address; it runs to the end of the overlay's code, where the data begins. Every
// object starts 16-aligned here, so only 16 of its function starts could begin an object unseen (16-aligned, no
// padding before them); none of them shows anything either way, so it is one file as far as the layout shows. The
// file name is ours: no string in the overlay names a source file. It builds in 2 parts, because no
// single setting of this build reproduces the whole file: most of it with GCC 2.8.1 -O2 -G0 -mhard-float and gas;
// SpecterFactory_TankCamBoard_8013D000: GCC 2.8.1 -O2 -G0 with maspsx.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Ground_GetHeight_80043420
#define DECLARES_RotTransSV
#include "ctx.h"
#include "player.h"
#include "game.h"
#include "zako.h"
#include "zakoshots.h"
#include "inline_n.h"
#include "roomobj.h"
#include "roommodel.h"
#include "vehicle.h"
#include "pad.h"
#include "camera.h"
#include "ottag.h"
#include "libgpu.h"
#include "sound.h"
#include "effect.h"
#include "debris.h"
#include "collision.h"
#include "matrix.h"
#include "libgte.h"

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);

// Declared as taking v0 as void *, v1 as void * and flag as void * (Sony's declaration in libgte.h: void
// RotTransSV(SVECTOR *v0, SVECTOR *v1, s32 *flag)): the shipped code in this file needs it.
extern void RotTransSV(void *, void *, void *);

#define RAND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

typedef struct {
    u32 tag;
    u32 tpage;                          // GP0 0xE1 draw-mode word
    u32 rgbc;                           // grey level + GP0 code 0x66 (textured sprite)
    u32 xy;                             // screen position (x 0xA4, y 0x70)
    u32 uvClut;                         // u 0xA0, v 0 or 0x20 (frame bit 3), CLUT 0x7CED (Sony SPRT u0,v0,clut word)
    u32 wh;                             // size (w 0x38, h 0x20)
} Prim8013;

typedef struct {
    u32 unk0;
    u32 ot1;                            // ordering-table entry 1 (OtBuf.ot[1])
    u8 unk8[0x4070];
} OtBuf8013;

typedef struct Spad {
    u16 eyeTargetX;                     // eye target x
    u16 eyeTargetY;                     // eye target y
    u16 eyeTargetZ;                     // eye target z
    u16 unk6;
    u16 atTargetX;                      // look-at target x
    u16 atTargetY;                      // look-at target y
    u16 atTargetZ;                      // look-at target z
    u16 unkE;
    u16 focusX;                         // focus x (scratchpad +0x10)
    u16 focusY;                         // focus y
    u16 focusZ;                         // focus z
    u8 pad16[0x40 - 0x16];
    u16 focusDirX;                      // focus direction x (scratchpad +0x40)
    u16 unk42;
    u16 focusDirZ;                      // focus direction z (scratchpad +0x44)
} Spad;

typedef struct UnkDst {
    u8 pad00[0x24];
    s32 posX;                           // 0x24 position
    s32 posY;                           // 0x28
    s32 posZ;                           // 0x2C
    u8 pad30[0x2C];
    s16 animFrame;                      // 0x5C animation frame
    s16 unk5E;
    union {
        Bytes8 raw;
        struct {
            s16 h0;
            s16 h2;
            s16 h4;
            s16 h6;
        } h;
    } dir;                              // 0x60 facing, copied from the zako's dir
} UnkDst;

typedef struct Thing {
    u8 unk00[0x14]; // 0x00
    MATRIX *boneMats;                       // 0x14 MATRIX * per bone (Matrix_FromDir_8001486C target)
    u8 unk18[0x0C]; // 0x18
    u8 pos[0x3C];                       // 0x24 position (posX/Y/Z; the byte array runs on to 0x5F) passed to Obj_IsOffscreen_80051430 as the VECTOR *pos
    u8 dir[0x10];                       // 0x60 facing (Matrix_FromDir_8001486C source)
} Thing;

typedef struct {
    u8 ring0[0x54];                     // first ring template (0x54 bytes)
    u8 ring1[0x54];                     // second ring template (0x54 bytes)
} Type42EmergeEffectThing;

typedef struct Unk80141788 {
    u8 pad00[0x5C];
    u16 animFrame;                      // 0x5C animation frame of part 0 (stepped here as the emerge frame count)
} Unk80141788;

typedef struct Type42DrawAnimPartEntity {
    char pad00[0x24];
    s32 posX;                           // 0x24 position
    s32 posY;                           // 0x28
    s32 posZ;                           // 0x2C
    char pad30[0x5C - 0x30];
    u16 animFrame;                      // 0x5C animation frame
    u16 unk5E;
    Bytes8 dir;                        // 0x60 facing, copied from the zako's dir
    char pad68[0x80 - 0x68];
    u8 unk80;
    char pad81[0xC8 - 0x81];
    u8 unkC8;
    char padC9[0xE0 - 0xC9];
    s32 unkE0;
} Type42DrawAnimPartEntity;

typedef struct Unk8014 {
    u8 unk0[10];
    u8 life;                            // frames left; 0 = free slot
    u8 unkB;
} Unk8014;

typedef struct {
    s16 x;
    s16 y;
    s16 z;
    s16 vy;                             // y velocity
    s8 vx;                              // x velocity
    s8 vz;                              // z velocity
    u8 life;                            // frames left; 0 = free slot
    u8 unkB;
} Particle;

typedef struct ActorList {
    Mechanism entries[1];
} ActorList;

typedef struct { u16 a : 1; u16 b : 3; } Bits;

s32 Mechanism_SwapModel_80140404(s16 model, s16 idx, s16 offModel, s16 onModel);
s32 Mechanism_SwitchOffsetPos_80140454(Mechanism *e, RoomObj *pos, s32 delta);

// ---- Specter Factory ------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern SVECTOR D_80141730_boardDir;
extern Thing D_80141788_type42Parts[];
extern ZakoType42Shot D_80141738_type42Shots[];
extern ShotModel D_801418D8_type42ShellModel;
u8 D_801413F0_chargeStartRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 246, 255, 0, 0, 0, 0, 16, 0, 20, 0, 0, 0, 91, 0, 172, 124, 40, 120, 31, 23, 128, 80,
    80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 4, 4,
    0, 0, 0, 20, 0, 40, 0, 19, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_8014139C_chargeTrailCone[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 140, 0, 0, 0, 0, 0, 8, 0, 0, 0, 40, 0, 114, 254, 44, 124, 8, 0, 47, 59, 128, 90, 50, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 25, 18, 10, 0,
    80, 0, 4, 0, 4, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
extern Type42EmergeEffectThing D_80141444_emergeRings[];
extern Type42DrawAnimPartEntity D_80141868_type42AnimPart;
extern Particle D_80141948_shellShards[];
s32 D_80141718_shellMuzzle[] = { -10682432, 65388 };
s32 D_80141720_gunMuzzle[] = { -10747840, 65388 };
SVECTOR D_80141728_shotDir = { 0, 0, -4096, 0 };

void SpecterFactory_TankCamBoard_8013D000(void)
{
    D_80141730_boardDir = D_800EC2A0_player.dir;
    Camera_ExitLook_80048450();
    Camera_EndRadarView_80048768();
}

// First-person view while riding the tank: adds one textured sprite (0x38 x 0x20 at 0xA4,0x70) whose grey level pulses with the frame counter.
void SpecterFactory_TankFirstPersonSprite_8013D058(void) {
    Prim8013 *p;
    OtBuf8013 *ot;
    s32 t;
    s32 g;
    s32 f;

    f = D_800EC410_game.frame;
    t = f & 0x1F;
    g = f & 8;

    if (t >= 0x10) {
        t = 0x1F - t;
    }

    t = (t << 3) + 0x60;
    p = (Prim8013 *)D_800EC410_game.prim;
    ot = (OtBuf8013 *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    setlen(p, 5);
    p->tpage = _get_mode(0, 1, getTPage(0, 0, 704, 256));
    p->rgbc = (t << 16) | (t << 8) | t | 0x66000000;
    p->xy = 0x7000A4;
    p->wh = 0x200038;
    p->uvClut = (g << 10) | 0x7CED00A0;
    p->tag = (p->tag & 0xFF000000) | (ot->ot1 & 0xFFFFFF);
    ot->ot1 = (ot->ot1 & 0xFF000000) | (PTOI(u32, p)& 0xFFFFFF);
    D_800EC410_game.prim = p + 1;
}

void SpecterFactory_TankCamFollow_8013D148(CameraActor *a) {
    SVECTOR vec;
    MATRIX mtx;
    #ifdef APE_NATIVE
    Spad *sp = (Spad *)(uintptr_t)psx_scratchpad;
    #else
    Spad *sp = (Spad *)0x1F800000;
    #endif
    s32 x;
    s32 y;
    s32 t;
    s32 d;

    Camera_TrackFocus_80048DF0(a);
    a->dist = (a->dist * 3 + 0x400) / 4;
    Camera_ReadDpad_8004925C(a);

    if (!(D_800E5538_padHeld & (PAD_RIGHT | PAD_LEFT))) {
        a->yawDiff = (a->yawDiff * 3) / 4;
    }

    d = a->yawDiff + 0x1000;
    a->yaw = (a->behindYaw + d) % 0x1000;
    a->swingTimer = 0;
    a->recenterTimer = 0;
    Matrix_FromDirYAxis_80014AA4((s32 *)D_800EC300_playerDir, (s32 *)((SVECTOR *)(D_800EC300_playerDir + sizeof(SVECTOR))), &mtx, 0);
    vec.vx = 0;
    vec.vy = 0;
    vec.vz = -a->dist;
    ApplyMatrixSV(&mtx, &vec, &vec);
    x = (s16)sp->focusDirX / 16;
    y = (s16)sp->focusDirZ;
    sp->atTargetX = sp->focusX + x;
    sp->atTargetY = sp->focusY + (vec.vy - 0x3C);
    sp->atTargetZ = sp->focusZ + y / 16;
    t = rcos(a->yaw) * a->dist;
    sp->eyeTargetY = sp->focusY - (vec.vy + 0x140);
    sp->eyeTargetX = sp->atTargetX + (t >> 12);
    sp->eyeTargetZ = sp->atTargetZ + ((rsin(a->yaw) * a->dist) >> 12);
    Camera_EaseAt_80047578(a, 2, 8, 2);
    Camera_EaseEye_80047484(a, 2, 4, 2);
    a->eye.vy += (u16)a->inputEyeY;
    Camera_KeepEyeAboveGround_80048F8C(a);
    a->prevYaw = a->yaw;
}

// ---- Zako types 0x42, 0x4C ------------------------------------------------

void ZakoAI_Type42_4C_LoadModelAtZako_8013D37C(Zako *src, UnkDst *dst, s32 id)
{
    Zako_SetTypeModel_80052058((Zako *)dst, id);
    Zako_GetAnimTable_800520C8((Zako *)dst, id);
    dst->animFrame = 0;
    dst->dir.h.h6 = 3;
    dst->dir.raw = *(Bytes8 *)&src->dir;
    dst->posX = src->posX;
    dst->posY = src->posY;
    dst->posZ = src->posZ;
}

void ZakoAI_Type42_4C_DrawPart_8013D41C(s32 i) {
    Thing *thing;

    thing = &D_80141788_type42Parts[i];
    if (Obj_IsOffscreen_80051430((VECTOR *)thing->pos, 0, 0) == 0) {
        Matrix_FromDir_8001486C((SVECTOR *)thing->dir, thing->boneMats);
        Model_PoseBones_800157A0((SkinnedModel *)thing, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)thing);
        Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, (&D_800E7DC0_projVerts), (SkinnedModel *)thing);
    }
}

s32 ZakoAI_Type42_4C_FindFreeShot_8013D4C0(void) {
    s32 i;

    for (i = 3; i >= 0; i--) {
        if (D_80141738_type42Shots[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type42_4C_FireShot_8013D4FC(Zako *o, s16 ox, s16 oy, s16 oz, s32 mode) {
    SVECTOR v;
    ZakoType42Shot *b;
    s32 idx;
    s32 ang;
    s16 cs, sn;
    s32 d;
    s32 t;
    s32 dy;
    s32 p1, p2, p3, p4;

    idx = ZakoAI_Type42_4C_FindFreeShot_8013D4C0();
    if (idx == -1) {
        return;
    }

    b = &D_80141738_type42Shots[idx];
    { s32 _k = 0x1000; ang = (o->heading + (o->turnStep + _k)) % 0x1000; }
    cs = rcos(ang);
    sn = rsin(ang);
    p1 = cs * oz >> 12;
    p2 = sn * ox >> 12;
    b->x = p2 + (o->posX + p1);
    b->y = o->posY - oy;
    p3 = sn * oz >> 12;
    p4 = -(cs * ox) >> 12;
    b->z = p4 + (o->posZ + p3);
    b->timer++;
    d = Vec_Length_80046638(D_800EC2A0_player.posX - b->x, 0, D_800EC2A0_player.posZ - b->z);

    if (mode != 0) {
        if (d > 0x400) {
            v.vx = D_800EC2A0_player.posX - b->x;
            v.vy = 0;
            v.vz = D_800EC2A0_player.posZ - b->z;
            VectorNormalSS(&v, &v);
            b->vx = v.vx / 72;
            b->vz = v.vz / 72;
            b->gravity = 1;
            t = d / 56;
            if (t == 0) {
                b->vy = 0;
            } else {
                { s32 _k = 0x80; b->vy = (D_800EC2A0_player.posY - (b->y + _k)) / t - t / 2; }
            }
        } else {
            v.vx = D_800EC2A0_player.posX - b->x;
            { s32 _k = 0x80; v.vy = D_800EC2A0_player.posY - (b->y + _k); }
            v.vz = D_800EC2A0_player.posZ - b->z;
            VectorNormalSS(&v, &v);
            b->vx = v.vx / 72;
            b->vy = v.vy / 72;
            b->vz = v.vz / 72;
            b->gravity = 0;
        }
    } else {
        t = d / 85;
        b->gravity = 2;
        b->vx = cs / 48;
        b->vz = sn / 48;

        if (t == 0) {
            b->vy = 0;
        } else {
            { s32 _k = 0x80; dy = D_800EC2A0_player.posY - (b->y + _k); }
            if (dy < -0x64) {
                dy = -0x64;
            }

            b->vy = dy / t - t;
        }
    }

    b->owner = o->slot;
    Obj_PlaySE_80055424(o, 0x77);
}

s32 ZakoAI_Type42_4C_ShotHitGround_8013D948(s16 *pos) {
    return Ground_GetHeight_80043420(pos[0], pos[1], pos[2]) < pos[1];
}

void ZakoAI_Type42_4C_ShotTrail_8013D98C(ZakoType42Shot *pos) {
    Vec3s v;

    v.x = pos->x;
    v.y = pos->y;
    v.z = pos->z;
    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &v);
}

void ZakoAI_Type42_4C_ShotBurst_8013D9CC(ZakoType42Shot *pos) {
    Vec3u v;

    v.x = pos->x;
    v.y = pos->y;
    v.z = pos->z;
    Effect_Spawn_80069918(EFFECT_EXPLOSION, &v);
}

void ZakoAI_Type42_4C_UpdateShots_8013DA0C(void) {
    Vec3s pos;
    Vec3s tmp;
    ZakoType42Shot *p;
    Zako *owner;
    s32 i;
    s32 res;
    ShotModel *g = &D_801418D8_type42ShellModel;

    for (i = 3; i >= 0; i--) {
        p = &D_80141738_type42Shots[i];
        if (p->timer != 0) {
            p->timer++;
            p->vy += p->gravity;
            owner = &D_800E6A20_zako[p->owner];
            ZakoAI_Type42_4C_ShotTrail_8013D98C(p);
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            res = Zako_PopHitResult_8005830C(owner, 0);
            if (ZakoAI_Type42_4C_ShotHitGround_8013D948((s16 *)p) != 0 || owner->posY + 0x600 < p->y || res == CONTACT_ATTACK_LANDED) {
                tmp.x = p->x;
                tmp.y = p->y;
                tmp.z = p->z;
                pos = tmp;
                Sound_PlaySEAt_80087AF8(0x4D, (Vec3u *)&pos);
                p->timer = 0;
                ZakoAI_Type42_4C_ShotBurst_8013D9CC(p);
            } else {
                g->posX = p->x;
                g->posY = p->y;
                g->posZ = p->z;
                g->dir.vx = p->vx;
                g->dir.vy = p->vy;
                g->dir.vz = p->vz;
                VectorNormalSS(&g->dir, &g->dir);
                ZakoAI_Type42_4C_DrawPart_8013D41C(3);
                owner->hit[0] = PTOI(s32, Zako_AddHitSphere_8005815C(owner, 0x64, p->x, p->y, p->z, 0x201, 0x203));
            }
        }
    }
}

void ZakoAI_Type42_4C_InitShots_8013DC14(void) {
    s32 i;

    for (i = 3; i >= 0; i--) {
        D_80141738_type42Shots[i].timer = 0;
    }

    Zako_AddFrameHook_800575A8(ZakoAI_Type42_4C_UpdateShots_8013DA0C);
}

// ---- Zako types 0x10, 0x4B ------------------------------------------------

void ZakoAI_Type10_4B_ChargeStartEffect_8013DC58(Zako *z) {
    s32 pos;
    SVECTOR *dir;

    pos = z->attach1;
    dir = &z->dir;
    Effect_SpawnRings_800702E4((SVECTOR *)pos, (RingEffect *)D_801413F0_chargeStartRing, 1, 0, dir);
}

void ZakoAI_Type10_4B_ChargeTrailEffect_8013DC94(Zako *z) {
    s32 pos = z->attach1;

    if (D_800EC410_game.frame & 1) {
        Effect_SpawnRings_800702E4((SVECTOR *)pos, (RingEffect *)D_8014139C_chargeTrailCone, 1, 0, &z->dir);
    }
}

void ZakoAI_Type10_4B_Sparks_8013DCE0(Zako *z) {
    u16 rnd;

    if (!((z->flags.w >> 2) & 1)) {
        Effect_SpawnZigzag_80070BD0(&z->posX, 1, 0, 0x64);
    }

    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;

    if (!((rnd >> 8) & 0xF)) {
        Obj_PlaySE_80055424(z, 0x5B);
    }
}

void ZakoAI_Type10_4B_DrawGlow_8013DD60(Zako *self) {
    Vec3s pos;
    Vec3s *pt;

    pt = (Vec3s *)self->attach0;
    pos.x = pt->x;
    pos.y = pt->y + 0xDC;
    pos.z = pt->z;
    Effect_DrawGlow_8006AC50((SVECTOR *)&pos, 2, 1);
}

// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type10_4B_StartReturn_8013DDAC(Zako *z, Zako *unused) {
    s32 temp;

    z->state = ZAKO_T10_4B_GLOW_STATE_RETURN;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_ROT_MODE;
    temp = Math_AngleXZ_80046360(z->homeX - z->posX, z->homeZ - z->posZ);
    z->orbitAngle = (temp + 0x1000) % 0x1000;
}

void ZakoAI_Type10_4B_StartWindup_8013DE38(Zako *z) {
    z->state = ZAKO_T10_4B_GLOW_STATE_WINDUP;
    Obj_PlaySE_80055424(z, 0x6F);
    z->flags.w &= ~1;
    Obj_Countdown_800558AC(z, 0xA);
}

void ZakoAI_Type10_4B_KeepAboveGround_8013DE84(int z) {
    Zako_MoveAboveGround_80056400((Zako *)z, 0x14); // also adds the velocity to the position
}

void ZakoAI_Type10_4B_Return_8013DEA4(Zako *z) {
    u16 x;

    x = z->homeX + ((rcos(z->orbitAngle) * z->areaRadius) >> 12);
    if (Zako_MoveToPoint_80055738(z, x, z->posY,
                      (z->homeZ + ((rsin(z->orbitAngle) * z->areaRadius) >> 12)),
                      0x14) != 0) {
        z->state = ZAKO_T10_4B_GLOW_STATE_ORBIT;
        Obj_Countdown_800558AC(z, 0x1E);
    }

    Zako_ReturnToHomeY_80055BBC(z, 8);
    ZakoAI_Type10_4B_KeepAboveGround_8013DE84(PTOI(int, z));
}

// Other code than the ZakoAI_Type10_4B_Charge of Dark Ruins, Primitive Ocean and Dexter's Island (from the code), so
// its own name, as the glow handler's states have their own prefix.
void ZakoAI_Type10_4B_GlowCharge_8013DF68(Zako *z) {
    u16 *dir;

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        Obj_PlaySE_80055424(z, 0x5F);
        ((void (*)(Zako *))ZakoAI_Type10_4B_StartReturn_8013DDAC)(z);
        return;
    }

    if (z->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(z, 0x53, 0x37, 0);
    }

    if (Zako_MoveToPoint_80055738(z, z->unkBC, z->unkBE, z->unkC0, ((u16)z->unkA8 << 0x10) >> 0x13) != 0) {
        ((void (*)(Zako *))ZakoAI_Type10_4B_StartReturn_8013DDAC)(z);
    } else {
        z->dir.vx = z->velX;
        dir = (u16 *)&z->dir;
        dir[1] = z->velY;
        dir[2] = z->velZ;
        z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_DIR;
        VectorNormalSS((SVECTOR *)dir, (SVECTOR *)dir);
        Obj_ApplyVelocity_80055510(z);
        z->hit[0] = Zako_AddHitSphereNear_80058240(z, (z->radius + 0x32), z->posX, (z->posY - 0x1E), z->posZ, 0x401, COLLSHAPE_KNOCK_SLIDE | 3);
    }

    if (Zako_GetGroundY_80056C78(z, 0, 0, 0) < z->posY) {
        ((void (*)(Zako *))ZakoAI_Type10_4B_StartReturn_8013DDAC)(z);
    }
}

s32 ZakoAI_Type10_4B_CheckSpikeHit_8013E0CC(Zako *z) {
    s32 ret;

    if ((z->contact >> 0x1C) != CONTACT_HIT_BY_ATTACK) {
        ret = 0;
    } else {
        z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
        z->prevAnim = z->anim;
        z->anim = z->hitAnim;
        z->animFrame = z->animTable[z->anim].start;
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
        ret = 1;
    }

    return ret;
}

// ZAKO type 0x10/0x4B (level 21, rooms 0x38-0x3A): orbits home, locks Spike's position and moves to that point (Charge), then returns. Same states as 03E000's type 0x10, but not the same code: here the windup is a 10-frame timer with SE 0x6F (03E000: anim-driven, SE 0x62), the charge normalises dir and its hit sphere uses attack 0x401 (03E000: 1), and it adds the DrawGlow / Sparks / Charge*Effect calls.
void ZakoAI_Type10_4B_Update_8013E150(Zako *z) {
    s16 y;

    if (z->flags.bits.init == 0) {
        z->turnSpeed = 0x5B;
        y = z->homeY - 0xC8;
        z->homeY = y;
        z->posY = y;
        z->shadowSize = 0x64;
        z->flags.bits.hittable = 0;
        z->flags.bits.b24 = 2;
        z->radius = 0x3C;
        z->attack = 0x201;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        z->height = 0x64;
        z->anim = 0;
        z->hitAnim = 1;
        z->drops = 1;
        z->animFrame = z->animTable[0].start;
        z->flags.bits.hasAttach = 1;
        z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 0xA, 0x9C));
        z->attach1 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 6, 0x70));
        Zako_InitOrbit_80055F3C(z, 8);
        z->flags.bits.init = 1;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (ZakoAI_Type10_4B_CheckSpikeHit_8013E0CC(z) != 0) {
        return;
    }

    switch (z->state) {
    case ZAKO_T10_4B_GLOW_STATE_ORBIT:
        Zako_OrbitHome_80055E8C(z, 8);
        Zako_ReturnToHomeY_80055BBC(z, 8);
        ZakoAI_Type10_4B_KeepAboveGround_8013DE84(PTOI(int, z));

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                ZakoAI_Type10_4B_StartWindup_8013DE38(z);
            }
        }
        break;
    case ZAKO_T10_4B_GLOW_STATE_WINDUP:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);
        ZakoAI_Type10_4B_DrawGlow_8013DD60(z);
        ZakoAI_Type10_4B_Sparks_8013DCE0(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T10_4B_GLOW_STATE_CHARGE;
            z->unkA8 = 0;
            z->flags.bits.b16 = 1;
            z->unkBC = D_800EC2A0_player.posX;
            z->unkC0 = D_800EC2A0_player.posZ;
            z->unkBE = D_800EC2A0_player.posY - 0xC8;
            z->unk8F = 0;
            ZakoAI_Type10_4B_ChargeStartEffect_8013DC58(z);
        }
        break;
    case ZAKO_T10_4B_GLOW_STATE_CHARGE:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);

        if (z->unk8F < 3) {
            z->unk8F++;
            if (z->unk8F == 3) {
                Obj_PlaySE_80055424(z, 0xA6);
            }
        }

        ZakoAI_Type10_4B_GlowCharge_8013DF68(z);
        ZakoAI_Type10_4B_DrawGlow_8013DD60(z);
        ZakoAI_Type10_4B_Sparks_8013DCE0(z);
        ZakoAI_Type10_4B_ChargeTrailEffect_8013DC94(z);
        break;
    case ZAKO_T10_4B_GLOW_STATE_RETURN:
        ZakoAI_Type10_4B_Return_8013DEA4(z);
        break;
    }
}

// ---- Zako types 0x42, 0x4C ------------------------------------------------

void ZakoAI_Type42_4C_LoadParts_8013E464(Zako *z) {
    ZakoAI_Type42_4C_LoadModelAtZako_8013D37C(z, (UnkDst *)&D_80141788_type42Parts[0], 0x85);
    ZakoAI_Type42_4C_LoadModelAtZako_8013D37C(z, (UnkDst *)&D_80141788_type42Parts[1], 0x86);
    ZakoAI_Type42_4C_LoadModelAtZako_8013D37C(z, (UnkDst *)&D_80141788_type42Parts[2], 0xB4);
    ZakoAI_Type42_4C_LoadModelAtZako_8013D37C(z, (UnkDst *)&D_80141788_type42Parts[3], 0x87);
    z->unk8F = 0;
    ZakoAI_Type42_4C_InitShots_8013DC14();
}

void ZakoAI_Type42_4C_EmergeEffect_8013E4D8(Zako *z, s32 i) {
    SVECTOR pos;
    SVECTOR v;

    if ((D_800EC410_game.frame & 3) == 0) {
        memset(&v, 0, 8);
        v.vx = z->homeX;
        v.vy = z->homeY;
        v.vz = z->homeZ;
        pos = v;
        Effect_SpawnRings_800702E4(&pos, (RingEffect *)D_80141444_emergeRings[i].ring0, 1, 0, 0);
        Effect_SpawnRings_800702E4(&pos, (RingEffect *)D_80141444_emergeRings[i].ring1, 1, 0, 0);
    }
}

s32 ZakoAI_Type42_4C_Emerge_8013E5C0(Zako *z) {
    Unk80141788 *p = ((Unk80141788 *)&D_80141788_type42Parts);
    u16 count;

    switch (z->unk8F) {
    case 0:
        count = p->animFrame + 1;
        p->animFrame = count;

        if (count == 1) {
            z->loopSE = Sound_AddLoopEntry_8008850C(0x70AE, 0x1000, &z->posX);
        } else if (count == 0x18) {
            Sound_FreeLoopSlot_800881F8(z->loopSE);
            Obj_PlaySE_80055424(z, 0x5C);
        }

        if (p->animFrame < 0x14) {
            ZakoAI_Type42_4C_EmergeEffect_8013E4D8(z, 0);
        } else {
            ZakoAI_Type42_4C_EmergeEffect_8013E4D8(z, 1);
        }

        if (p->animFrame >= 0x27) {
            z->size = 0xA;
            z->unk8F = 1;
            z->loopSE = Sound_AddLoopEntry_8008850C(0x70AE, 0x1000, &z->posX);
            Zako_EnableCollision_80051DEC(z);
            Obj_Countdown_800558AC(z, 0xD);
        }

        return 0;
    case 1:
        ZakoAI_Type42_4C_EmergeEffect_8013E4D8(z, 1);
        z->posY -= 8;

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            Sound_FreeLoopSlot_800881F8(z->loopSE);
            z->unk8F = 2;
        }

        return 0;
    case 2:
        if (p->animFrame >= 0x37) {
            return 1;
        }

        count = p->animFrame + 1;
        p->animFrame = count;

        if (count == 0x18) {
            Obj_PlaySE_80055424(z, 0x5E);
        }

        return 0;
    }

    return 0;
}

void ZakoAI_Type42_4C_DrawAnimPart_8013E77C(Zako *z) {
    Type42DrawAnimPartEntity *p = &D_80141868_type42AnimPart;
    u16 frame;
    s32 next;

    if (z->size != 0 && (z->flags.w & 1) && (u16)z->status != 1) {
        p->posX = z->posX;
        p->posY = z->posY;
        p->posZ = z->posZ;
        p->dir = *(Bytes8 *)&z->dir;
        frame = p->animFrame;
        next = frame + 1;
        p->animFrame = next;

        if (z->state == ZAKO_T42_4C_STATE_HIT) {
            if ((u16)(frame - 2) >= 0x10) {
                p->animFrame = 4;
            }
        } else if ((u16)next >= 4) {
            p->animFrame = 0;
        }

        ZakoAI_Type42_4C_DrawPart_8013D41C(2);
    }
}

// Called through a cast where the bytes need it: calls that pass no arguments.
s32 ZakoAI_Type42_4C_CheckValidHit_8013E864(Zako *self) {
    if ((self->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        if (Player_WithinXZ_80057114(self->posX, self->posZ, 0x1200) != 0) {
            if ((Collision_GetShape_800721D0(((u16) self->contact) & CONTACT_NODE_MASK)->attack & 0xFF00) == 0x800) {
                return 1;
            }

            Obj_PlaySE_80055424(self, 0x67);
            return 0;
        }
    }

    return 0;
}

void ZakoAI_Type42_4C_HandleSignal_8013E8E4(Zako *z) {
    if (z->life != 0) {
        if (z->monkeySignal == ZAKO_SIGNAL_MONKEY_ENTER_NODE) {
            if (!(z->flags.w & 1)) {
                z->flags.w |= 1;
                z->state = ZAKO_T42_4C_STATE_RISE_OR_HIDE;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
            } else {
                z->flags.w &= ~1;
                z->state = ZAKO_T42_4C_STATE_RISE_OR_HIDE;
                z->anim = 1;
                z->animFrame = z->animTable[1].start;
            }
        }
    } else {
        z->status = 2;
    }
}

s32 ZakoAI_Type42_4C_TakeHit_8013E970(Zako *e) {
    SVECTOR pos;
    SVECTOR v;

    // CheckValidHit takes the zako; e reaches it through a0
    if (e->state != ZAKO_T42_4C_STATE_HIT && e->state != ZAKO_T42_4C_STATE_RISE_OR_HIDE && ((s32 (*)(void))ZakoAI_Type42_4C_CheckValidHit_8013E864)() != 0) {
        memset(&v, 0, 8);
        v.vx = e->posX;
        v.vy = e->posY;
        v.vz = e->posZ;
        pos = v;
        Effect_Spawn_80069918(EFFECT_PUFF, &pos);
        Effect_Spawn_80069918(EFFECT_RAYS, &pos);

        e->status = 0;

        if (e->life != 0) {
            e->life--;
            if (e->life != 0 && (e->flags.w & 1)) {
                e->state = ZAKO_T42_4C_STATE_HIT;
                e->anim = 4;
                e->animFrame = e->animTable[4].start;
                Obj_PlaySE_80055424(e, 0x78);
            } else {
                e->life = 0;
                Zako_SpawnEffect_80057524(e, EFFECT_EXPLOSION, 0, 0x12C, 0);
                Obj_PlaySE_80055424(e, 0x79);
                e->status = 2;
                e->velY = -0x5A;
                e->state = ZAKO_T42_4C_STATE_BLOWN_UP;
                e->rotZ = 0;
                e->rotX = 0;
                e->flags.w &= ~1;
                e->anim = 1;
                e->flags.w = (e->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_EULER;
                e->animFrame = e->animTable[1].start;
                Zako_SetTypeModel_80052058(e, 0x8D);
            }

            Obj_TurnToward_8005687C(e, (D_800EC2A0_player.posX - e->posX), (D_800EC2A0_player.posZ - e->posZ), 0, 0x1000);
            return 1;
        }

        Obj_PlaySE_80055424(e, 0x60);
        return 1;
    }

    return 0;
}

void ZakoAI_Type42_4C_DrawGlow_8013EB7C(Zako *z, s32 flag) {
    u16 pos[3];
    Vec3u *sub;

    sub = (Vec3u *)z->attach0;
    pos[0] = z->posX;
    pos[1] = sub->y + 0xF0;
    pos[2] = z->posZ;
    Effect_DrawGlow_8006AC50((SVECTOR *)pos, 2, flag != 0);
}

s32 ZakoAI_Type42_4C_ReloadTime_8013EBC4(Zako *z) {
    s32 dist;
    s32 ret;

    dist = Vec_Length_80046638(D_800EC2A0_player.posX - z->posX, 0, D_800EC2A0_player.posZ - z->posZ);
    if (dist >= 0x400) {
        ret = (dist * 50) / 3584;
    } else {
        ret = 30;
    }

    return ret;
}

void ZakoAI_Type42_4C_AddBodyHitSphere_8013EC50(Zako *z) {
    u8 cooldown;

    if ((z->size != 0) && (z->state != ZAKO_T42_4C_STATE_WRECKED)) {
        cooldown = z->unkDE;
        if (cooldown != 0) {
            z->unkDE = cooldown - 1;
            return;
        }

        if (Zako_PopHitResult_8005830C(z, 1) == CONTACT_ATTACK_LANDED) {
            z->unkDE = 0xA;
            return;
        }

        z->hit[1] = Zako_AddHitSphereNear_80058240(z, 0x96,
            (z->posX + ((z->dir.vx * 0x7D) >> 0xB)),
            (z->posY - 0xC8),
            (z->posZ + ((z->dir.vz * 0x7D) >> 0xB)),
            0, COLLSHAPE_KNOCK_SLIDE);
    }
}

void ZakoAI_Type42_4C_DeathBursts_8013ED48(Zako *self) {
    Vec3s pos;
    s32 t;
    s32 ang;

    if ((D_800EC410_game.frame % 5 == 0) || (D_800EC410_game.frame % 17 == 0)) {
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        t = self->heading + (((D_800AE9D0_rand1 >> 8) << 12) / 510);
        ang = (t + 0xC00) % 0x1000;
        pos.x = self->posX + ((rcos(ang) << 8) >> 12);
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pos.y = self->posY - ((D_800AE9D0_rand1 >> 9) + 0xFA);
        pos.z = self->posZ + ((rsin(ang) << 8) >> 12);
        Effect_Spawn_80069918(EFFECT_EXPLOSION, &pos);
        Obj_PlaySE_80055424(self, 0x4D);
        Obj_PlaySE_80055424(self, 0x6C);
    }
}

// ZAKO type 0x42/0x4C (level 21): hides in the floor until a monkey signal (monkeySignal == 1) raises it (the next signal lowers it again); turns to Spike and lobs shells. Hits count only outside states 2/5 and while Spike is within 0x1200 (XZ): those whose shape has unk24 & 0xFF00 == 0x800 cost one of 5 life, others play SE 0x67.
void ZakoAI_Type42_4C_Update_8013EEB4(Zako *z) {
    Vec3s pos;

    if (((z->flags.w >> 3) & 1) == 0) {
        // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
        z->life = 5;
        z->attack = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->flags.w &= ~ZAKO_FLAG_HIT_KIND_MASK;
        z->flags.w |= 0x1000000;
        z->flags.w &= ~0x8000;
        z->flags.w &= ~1;
        z->radius = 0xFA;
        z->flags.w &= ~1;
        z->height = 0x1EA;
        z->size = 0;
        z->flags.w |= ZAKO_FLAG_HAS_ATTACH;
        z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 7, 0xD9));
        Zako_DisableCollision_80051E54(z);
        z->unkDE = 0;

        if (z->pathLen != 0) {
            Zako_FacePathPoint_8005868C(z, 1);
        }

        z->anim = 2;
        z->posY = z->homeY;
        z->homeY -= 0x68;
        z->animFrame = z->animTable[2].start;
        ZakoAI_Type42_4C_LoadParts_8013E464(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (ZakoAI_Type42_4C_TakeHit_8013E970(z) == 0) {
        ZakoAI_Type42_4C_HandleSignal_8013E8E4(z);
        z->monkeySignal = 0;

        switch (z->state) {
        case ZAKO_T42_4C_STATE_HIT:
            if (z->animFrame >= z->animTable[z->anim].end) {
                z->state = ZAKO_T42_4C_STATE_AIM;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                Obj_Countdown_800558AC(z, 0);
            }
            break;
        case ZAKO_T42_4C_STATE_BLOWN_UP:
            z->status = 2;
            z->velY += 7;
            z->posY += z->velY;
            z->rotX += 5;
            z->rotZ += 5;
            ZakoAI_Type42_4C_DeathBursts_8013ED48(z);
            Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);

            if (z->homeY + 100 < z->posY) {
                z->posY = z->homeY + 100;
                z->state = ZAKO_T42_4C_STATE_WRECKED;
                Obj_PlaySE_80055424(z, 0x4D);
                Effect_Explosion_8006B450(z->posX, z->posY, z->posZ);
            }
            break;
        case ZAKO_T42_4C_STATE_WRECKED:
            z->status = 2;
            Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);

            if (D_800EC410_game.frame % 20 < 5) {
                D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
                pos.x = z->posX + (((D_800AE9D2_rand2 >> 8) - 0x80) * 2);
                D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
                pos.y = z->posY - (D_800AE9D2_rand2 >> 8) - 0x12C;
                D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
                pos.z = z->posZ + (((D_800AE9D2_rand2 >> 8) - 0x80) * 2);
                Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &pos);
                Effect_SpawnZigzag_80070BD0(&z->posX, 1, 0, 0x100);
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                if (((D_800AE9D0_rand1 >> 8) & 0xF) == 0) {
                    Obj_PlaySE_80055424(z, 0x5B);
                }
            }
            break;
        case ZAKO_T42_4C_STATE_RISE_OR_HIDE:
            if (!(z->flags.w & 1)) {
                z->size = 0;
                z->posY = z->homeY + 0x68;
                Zako_DisableCollision_80051E54(z);
                z->unkDE = 0;
                ZakoAI_Type42_4C_LoadParts_8013E464(z);

                if (z->loopSE != -1) {
                    Sound_FreeLoopSlot_800881F8(z->loopSE);
                }

                z->loopSE = -1;
            } else if (ZakoAI_Type42_4C_Emerge_8013E5C0(z) != 0) {
                z->state = ZAKO_T42_4C_STATE_AIM;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                Obj_Countdown_800558AC(z, 0xF);
            }
            break;
        case ZAKO_T42_4C_STATE_AIM:
            Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, z->turnSpeed);
            ZakoAI_Type42_4C_DrawGlow_8013EB7C(z, 0);

            if (Obj_Countdown_800558AC(z, -1) == 0 && Zako_SeesPlayer_800567D8(z, 0x5A, 0xB50, 0x1200) != 0) {
                z->state = ZAKO_T42_4C_STATE_FIRE;
                z->anim = 3;
                z->animFrame = z->animTable[3].start;
            }
            break;
        case ZAKO_T42_4C_STATE_FIRE:
            Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, z->turnSpeed);

            if (z->animFrame == z->animTable[z->anim].start + 0xF) {
                ZakoAI_Type42_4C_FireShot_8013D4FC(z, 0, 0xC8, 0x1C2, 0);
            }

            ZakoAI_Type42_4C_DrawGlow_8013EB7C(z, 1);

            if (z->animFrame >= z->animTable[z->anim].end) {
                z->state = ZAKO_T42_4C_STATE_AIM;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                Obj_Countdown_800558AC(z, ZakoAI_Type42_4C_ReloadTime_8013EBC4(z));
            }
            break;
        }

        ZakoAI_Type42_4C_AddBodyHitSphere_8013EC50(z);
    }

    ZakoAI_Type42_4C_DrawPart_8013D41C(0);
    ZakoAI_Type42_4C_DrawPart_8013D41C(1);
    ZakoAI_Type42_4C_DrawAnimPart_8013E77C(z);
}

// ---- Zako type 0x14 -------------------------------------------------------

void ZakoAI_Type14_AddBodyHitSphere_8013F484(Zako *self, s16 x, s16 y, s16 z) {
    SVECTOR pos;

    pos.vx = x;
    pos.vy = y;
    pos.vz = z;
    Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&pos); // a puff on every call, not only the sphere
    Zako_AddHitSphereNear_80058240(self, (self->radius + 0x32), pos.vx, pos.vy, pos.vz, self->attack, self->collFlags);
}

s32 ZakoAI_Type14_ExplosionStep_8013F4F0(Zako *self, s32 steps, s32 step) {
    Vec3u pos;

    if (step == 2) {
        Obj_PlaySE_80055424(self, 0x79);
    }

    pos.x = self->rootTrans[0];
    pos.y = self->rootTrans[1];
    pos.z = self->rootTrans[2];
    Zako_AddHitSphereNear_80058240(self, ((step * 0x118) / steps), pos.x, pos.y, pos.z, self->attack, self->collFlags);
    return step == steps;
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type14_Init_8013F5D4(Zako *obj) {
    obj->shadowSize = 0x32;
    obj->turnSpeed = 0x88;
    obj->radius = 0x3C;
    obj->size = 6;
    obj->attack = 0x201;
    obj->collFlags = -0x7DFD;
    obj->hitAnim = 1;
    obj->drops = 2;
    obj->state = ZAKO_T14_STATE_CIRCLE;
    obj->height = 0;
    obj->unkA8 = 0;
    obj->anim = 0;
    obj->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    obj->animFrame = obj->animTable[0].start;
}

void ZakoAI_Type14_StartExplode_8013F644(Zako *self) {
    Vec3s pos;

    self->state = ZAKO_T14_STATE_EXPLODE;
    self->anim = 3;
    self->animFrame = self->animTable[3].start;
    self->kbMode = ZAKO_KB_NONE;
    self->flags.w &= ~ZAKO_FLAG_KB_DONE;
    self->flags.w &= ~ZAKO_FLAG_HITTABLE;
    self->unk8F = 0;
    Obj_TurnToward_8005687C(self, (D_800EC2A0_player.posX - self->posX), (D_800EC2A0_player.posZ - self->posZ), 0, 0x1000);
    pos.x = self->posX;
    pos.y = self->posY;
    pos.z = self->posZ;
    Effect_SpawnGlow_8006EDD8((Bytes8 *)&pos, 0, 0x1B0, 0xC);
    pos.y -= 0x80;
    Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)&D_800B1D08_ringTemplate1, 1, 0xC, 0);
}

void ZakoAI_Type14_Circle_8013F738(Zako *z) {
    s32 dist;
    s16 speed;
    s32 t;

    dist = Vec_Length_80046638(D_800EC2A0_player.posX - z->homeX, 0, D_800EC2A0_player.posZ - z->homeZ);
    if ((z->areaRadius + 0x600) < dist) {
        speed = 8;
    } else if (dist < z->areaRadius) {
        speed = 0x20;
    } else {
        t = 0x600 - dist;
        speed = (t / 64) + 8;
    }

    Zako_OrbitPoint_80056258(z, z->homeX, z->homeZ, z->areaRadius, speed);
}

// ZAKO type 0x14 (level 21): circles home; once knocked back and falling (velY > 0) it runs StartExplode / ExplosionStep (a growing hit sphere), then dies and drops its items.
void ZakoAI_Type14_Update_8013F7E0(Zako *z) {
    u16 end;

    if (!((z->flags.w >> 3) & 1)) {
        ((void (*)(void))ZakoAI_Type14_Init_8013F5D4)(); // takes z; it arrives through a0
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (!((z->flags.w >> 2) & 1)) {
        ZakoAI_Type14_AddBodyHitSphere_8013F484(z, z->rootTrans[0], z->rootTrans[1], z->rootTrans[2]);
    }

    if (z->kbMode != ZAKO_KB_NONE) {
        if (z->velY > 0) {
            ZakoAI_Type14_StartExplode_8013F644(z);
        }

        return;
    }

    switch (z->state) {
    case ZAKO_T14_STATE_CIRCLE:
        ZakoAI_Type14_Circle_8013F738(z);
        return;
    case ZAKO_T14_STATE_EXPLODE:
        end = z->animTable[z->anim].end;
        if (z->animFrame == end) {
            z->unk8F++;
            z->animFrame = end - 1;

            if (ZakoAI_Type14_ExplosionStep_8013F4F0(z, 8, z->unk8F) != 0) {
                Zako_Kill_80051EB8(z, 1);
                Zako_DropItems_8005218C(z);
            }
        }

        return;
    }
}

// ---- Zako type 0x19 -------------------------------------------------------

void ZakoAI_Type19_StartLoopSE_8013F92C(Zako *z) {
    if (z->loopSE == -1) {
        z->loopSE = Sound_AddLoopEntry_8008850C(0x705D, 0x1000, &z->posX);
    }
}

void ZakoAI_Type19_StopLoopSE_8013F96C(Zako *z) {
    s8 slot;

    slot = z->loopSE;
    if (slot != -1) {
        Sound_FreeLoopSlot_800881F8(slot);
    }

    z->loopSE = -1;
}

void ZakoAI_Type19_StartLightColumn_8013F9B0(Zako *self) {
    SVECTOR b;
    SVECTOR a;

    memset(&a, 0, 8);
    a.vx = self->posX;
    a.vy = self->posY;
    a.vz = self->posZ;
    b = a;
    Effect_StartLightColumn_8006B37C((Bytes8 *)&b);
}

void ZakoAI_Type19_Update_8013FA2C(Zako *z) {
    s32 state;

    if (!((z->flags.w >> 3) & 1)) {
        z->radius = 0xFA;
        z->height = 0x200;
        z->loopSE = -1;
        z->state = ZAKO_T19_STATE_IDLE;
        z->shadowSize = 0;
        z->anim = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->animFrame = z->animTable[0].start;
        Zako_DisableCollision_80051E54(z);
        Zako_SetTypeModel_80052058(z, 0x84);
        z->scaleX = 0;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    if (z->monkeySignal == ZAKO_SIGNAL_MONKEY_ENTER_NODE) {
        z->state = ZAKO_T19_STATE_OPENING;
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
        Zako_EnableCollision_80051DEC(z);
        Zako_SetTypeModel_80052058(z, 0x84);
        Obj_PlaySE_80055424(z, 0x5C);
    }

    z->monkeySignal = 0;
    Zako_EmptyStub_80058154(z, z->radius);
    state = z->state;
    switch (state) {
    case ZAKO_T19_STATE_IDLE:
        break;
    case ZAKO_T19_STATE_OPENING:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T19_STATE_LIGHT;
            z->anim = state;
            z->animFrame = z->animTable[2].start;
            z->scaleX = 0x12C;
            ZakoAI_Type19_StartLoopSE_8013F92C(z);
            ZakoAI_Type19_StartLightColumn_8013F9B0(z);
        }
        break;
    case ZAKO_T19_STATE_LIGHT:
        if (z->scaleX != 0) {
            z->scaleX--;
        } else {
            z->state = ZAKO_T19_STATE_CLOSING;
            z->anim = state;
            z->animFrame = z->animTable[3].start;
            ZakoAI_Type19_StopLoopSE_8013F96C(z);
            Obj_PlaySE_80055424(z, 0x5E);
        }
        break;
    case ZAKO_T19_STATE_CLOSING:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T19_STATE_IDLE;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Zako_SetTypeModel_80052058(z, 0x19);
            Zako_DisableCollision_80051E54(z);
        }
        break;
    }
}

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_ShellShardsInit_8013FC48(void) {
    s32 i;

    for (i = 0x3F; i >= 0; i--) {
        D_80141948_shellShards[i].life = 0;
    }

    return 0;
}

// ---- Specter Factory ------------------------------------------------------

void SpecterFactory_AddShards_8013FC70(u16 *pos, s32 count) {
    Particle *p;
    s32 i;
    u16 x, y, z;

    x = pos[0];
    y = pos[1];
    z = pos[2];

    for (i = 0x3F; i >= 0; i--) {
        p = &D_80141948_shellShards[i];
        if (p->life == 0) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->life = ((D_800AE9D0_rand1 >> 8) & 0x1F) + 0x28;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->x = x + ((D_800AE9D0_rand1 >> 8) - 0x80);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->y = y - ((D_800AE9D0_rand1 >> 8) - 0x80);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->z = z + ((D_800AE9D0_rand1 >> 8) - 0x80);
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->vx = ((D_800AE9D0_rand1 >> 8) - 0x80) / 4;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->vy = -((D_800AE9D0_rand1 >> 8) & 0x3F) - 8;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->vz = ((D_800AE9D0_rand1 >> 8) - 0x80) / 4;

            if (--count == 0) {
                break;
            }
        }
    }
}

// ---- Mechanisms -----------------------------------------------------------

// Draws the shard pool D_80141948_shellShards (large pale see-through triangles in the running game) that the tank's R3 shells fill on impact (SpecterFactory_TankShellImpact).
s32 Mechanism_ShellShardsUpdate_8013FDF0(void) {
    #ifdef APE_NATIVE
    DebrisScratch *sp = (DebrisScratch *)(uintptr_t)psx_scratchpad;
    #else
    DebrisScratch *sp = (DebrisScratch *)0x1F800000;
    #endif
    Particle *p;
    DebrisPacket prim;
    u32 *ot;
    s32 i;
    s32 v;

    sp->base = D_800E7980_viewMatrix;
    v = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0xF) + 8;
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

    for (i = 63; i >= 0; i--) {
        p = &D_80141948_shellShards[i];
        if (p->life != 0) {
            p->life--;
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            p->vy += 3;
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
                prim.polyG3->c0 = 0x32648080;
                prim.polyG3->c1 = 0x405050;
                prim.polyG3->c2 = 0x182020;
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
    return 0;
}

// ---- Specter Factory ------------------------------------------------------

void SpecterFactory_TankShellImpact_8014022C(void *pos, void *dir) {
    SpecterFactory_AddShards_8013FC70(pos, 0x20);
    Effect_SpawnRings_800702E4(pos, &D_800B1D5C_ringTemplate2[0], 1, 0, dir);
    Effect_SpawnRings_800702E4(pos, &D_800B1D5C_ringTemplate2[8], 1, 0, dir);
}

// ---- Mechanisms -----------------------------------------------------------

// Mechanism fields as Mechanism_ShiftSwitchInit_801402A0 and Mechanism_SpecterFactoryCountEventUpdate_80140590 use
// them:
//   state: Mechanism.state: 0 waiting, 1 count passed while playerMode was 8 (capture), 2 fired (or passed already at Init)
//   unk8 (watchEntry): spawn entry whose count is compared with threshold; 0x08
//   unkA (startState): start state: 0 = state 0 (mesh0 bound); nonzero = state 1 (target triggered, mesh1 bound); it is the restored saved state (Mechanisms_RestoreStates_8005AF6C writes it on re-entry) (seen in game); the count must exceed this; also read as threshold
//   unkC (target): entry triggered by the first touch; event camera number + 1 (0 = none); also read as eventCam
//   unkE (mesh0): mesh bound in state 0 (RoomModel_BindFromTable index); no bind unless mesh0 and mesh1 are both >= 0; first spawn entry triggered; also read as target1
//   unk10 (mesh1): mesh bound in state 1 (RoomModel_BindFromTable index); no bind unless mesh0 and mesh1 are both >= 0; second spawn entry triggered; also read as target2
// Mechanism fields as Mechanism_ShiftSwitchInit_801402A0, Mechanism_ShiftSwitchUpdate_80140350 and Mechanism_SwitchOffsetPos_80140454 use them:
//   state: the ShiftSwitch's own (its Init and Update are the only callers): SHIFTSWITCH_WAIT moves -delta, else +delta
//   unk8 (subType): Mechanism sub-type: 0x28 moves z, 0x29 x, 0x33 y
s32 Mechanism_ShiftSwitchInit_801402A0(Mechanism *e) {
    RoomObj *obj;
    s32 idx;

    obj = D_800EC410_game.roomObjs + e->roomObj;

    if (e->unkA == 0) {
        idx = e->unkE;
        e->state = SHIFTSWITCH_WAIT;
    } else {
        idx = e->unk10;
        Mechanism_Trigger_8008FD10(e->unkC, e);
        e->state = SHIFTSWITCH_SHIFTED;
    }

    Mechanism_SwapModel_80140404(obj->model, idx, e->unkE, e->unk10);
    Mechanism_SwitchOffsetPos_80140454(e, obj, 0x80);
    return 0;
}

s32 Mechanism_ShiftSwitchUpdate_80140350(Mechanism *e) {
    RoomObj *obj;
    s16 model;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    if ((e->state == SHIFTSWITCH_WAIT) && (obj->contact >= 0)) {
        Mechanism_Trigger_8008FD10(e->unkC, e);
        e->state = SHIFTSWITCH_SHIFTED;
        Mechanism_SwitchOffsetPos_80140454(e, obj, 0x100);
        Sound_PlaySEAt_80087AF8(0x75, (Vec3u *)obj);
        model = e->unk10;
        Mechanism_SwapModel_80140404(obj->model, model, e->unkE, model);
    }

    return 0;
}

s32 Mechanism_SwapModel_80140404(s16 model, s16 idx, s16 offModel, s16 onModel) {
    if ((offModel >= 0) && (onModel >= 0) && (model >= 0)) {
        RoomModel_BindFromTable_80015CE8(&D_800B4E24_roomModels[model], idx);
    }

    return 0;
}

s32 Mechanism_SwitchOffsetPos_80140454(Mechanism *e, RoomObj *pos, s32 delta) {
    switch (e->unk8) {
    case 0x28:
        if (e->state == SHIFTSWITCH_WAIT) {
            pos->z -= delta;
        } else {
            pos->z += delta;
        }
        break;
    case 0x29:
        if (e->state == SHIFTSWITCH_WAIT) {
            pos->x -= delta;
        } else {
            pos->x += delta;
        }
        break;
    case 0x33:
        pos->y = (e->state == SHIFTSWITCH_WAIT) ? pos->y - delta : pos->y + delta;
        break;
    default:
        return 0;
    }

    return 0;
}

// Mechanism fields as Mechanism_SpecterFactoryCountEventInit_80140538 uses them:
//   unk8 (watchEntry): spawn entry whose count is compared with threshold
//   unkA (threshold): the count must exceed this
// Mechanism fields as Mechanism_SpecterFactoryCountEventInit_80140538 uses them:
//   unk16 (count)
// Specter's Factory's count event (rooms 0x38-0x3A); TV Tower's is other code, so each has its stage name (from
// the code).
s32 Mechanism_SpecterFactoryCountEventInit_80140538(Mechanism *e) {
    ActorList *list;

    list = (ActorList *)D_800EC410_game.mechanisms;
    if (list->entries[e->unk8].unk16 > e->unkA) {
        e->state = COUNTEVENT_DONE;
    } else {
        e->state = COUNTEVENT_WAIT;
    }

    return 0;
}

// Like CamOnCount_Update_8009309C, but the count must exceed threshold (CamOnCount: reach it), there is no negative-watchEntry check, it also triggers target1 / target2 (unkE / unk10), eventCam 0 starts no camera, and in gameMode 0x13 it skips the camera and the freeze.
s32 Mechanism_SpecterFactoryCountEventUpdate_80140590(Mechanism *e)
{
    Mechanism *counter;
    s16 cam;

    switch (e->state) {
    case COUNTEVENT_WAIT:
        counter = &D_800EC410_game.mechanisms[e->unk8];
        if (counter->unk16 > e->unkA) {
            if (D_800EC410_game.playerMode == PLAYER_MODE_CAPTURE) {
                e->state = COUNTEVENT_REACHED;
            }
        }
        break;
    case COUNTEVENT_REACHED:
        if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
            Mechanism_Trigger_8008FD10(e->unkE, e);
            Mechanism_Trigger_8008FD10(e->unk10, e);
            e->state = COUNTEVENT_DONE;

            if (D_800EC410_game.gameMode != GAME_MODE_TIME_ATTACK) {
                cam = e->unkC;
                if (cam > 0) {
                    EventCam_Start_8004D3BC(cam - 1);
                }

                D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            }
        }
        break;
    case COUNTEVENT_DONE:
        break;
    }

    return 0;
}

// Unreferenced: sets the room object's mode to 2, state 1, and saves its x/y/z in unkE/unk10/unk12 (the fields Mechanism_CarryLinkedUpdate reads).
// An Init by shape only: room 0x39 pairs CarryLinkedUpdate with Mechanism_DefaultInit.
s32 Mechanism_CarryLinkedInit_801406A0(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
    e->state = CARRYLINKED_CARRY;
    e->unk6 = 0;
    e->unkE = obj->x;
    e->unk10 = obj->y;
    e->unk12 = obj->z;
    return 0;
}

s32 Mechanism_CarryLinkedUpdate_80140714(Mechanism *e) {
    RoomObj *obj;
    s16 state;
    s16 unk32;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    state = e->state;
    if (state != CARRYLINKED_WAIT) {
        if (state == CARRYLINKED_CARRY) {
            unk32 = obj->unk32;
            if (unk32 == 0x55 || unk32 == 0xBD) {
                Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
            }

            Mechanism_CarryLinked_80094C4C(e->unkA, (Vec3s *)obj, (Vec3s *)&e->unkE);
        }
    }

    return 0;
}

// ---- Specter Factory ------------------------------------------------------

void SpecterFactory_TankReset_801407B4(void) {
    Vehicle *p;

    p = D_800B4E84_vehicle;
    p->posX = p->roomObj->x = p->savedX;
    p->posY = p->roomObj->y = p->savedY;
    p->posZ = p->roomObj->z = p->savedZ;
    p->roomObj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
    p->dir = p->savedDir;
    p->yAxis.vy = 0x1000;
    p->yAxis.vx = 0;
    p->yAxis.vz = 0;
    p->hp = 6;
}

void SpecterFactory_TankRidden_8014085C(void) {
    SVECTOR v;
    SVECTOR w;
    MATRIX m;
    SVECTOR r;
    SVECTOR d;
    s32 gteFlag[2];
    Vehicle *tank;
    s32 ang;
    s32 pressed;

    tank = D_800B4E84_vehicle;
    D_800EC2A0_player.groundY = (s16)Ground_HeightAt_800433D0(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ, (struct GroundSlope *)&D_800EC2A0_player.slopeX);
    D_800EC2A0_player.prevVelX = (D_800EC2A0_player.moveX << 12) + D_800EC2A0_player.accelX;
    D_800EC2A0_player.prevVelZ = (D_800EC2A0_player.moveZ << 12) + D_800EC2A0_player.accelZ;
    D_800EC2A0_player.prevArea = D_800EC2A0_player.area;
    D_800EC2A0_player.area = Room_AreaAt_80079858(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);
    D_800EC2A0_player.velZ = 0;
    D_800EC2A0_player.velX = 0;
    D_800EC2A0_player.stateFlags = PLAYER_SIGHT_WALK;
    D_800EC2A0_player.accelY += 0x7000;
    D_800EC2A0_player.velY = D_800EC2A0_player.prevVelY = (D_800EC2A0_player.moveY << 12) + D_800EC2A0_player.accelY;
    D_800EC2A0_player.accelZ = 0;
    D_800EC2A0_player.accelY = 0;
    D_800EC2A0_player.accelX = 0;

    if (D_800E6990_cameraCtl.slingshotAim != 1 && D_800EC2A0_player.groundY <= D_800EC2A0_player.posY) {
        ang = (-D_800E53E0_pad.stick.b[3] + D_800E53E0_pad.stick.b[1]) / 4;
        m.m[0][0] = rcos(ang);
        m.m[0][1] = 0;
        m.m[0][2] = -rsin(ang);
        m.m[1][0] = 0;
        m.m[1][1] = 0x1000;
        m.m[1][2] = 0;
        m.m[2][0] = rsin(ang);
        m.m[2][1] = 0;
        m.m[2][2] = rcos(ang);

        if (D_800EC410_game.inputLock != INPUT_LOCKED) {
            ApplyMatrixSV(&m, &D_800EC2A0_player.dir, &D_800EC2A0_player.dir);
        }

        Matrix_FromDirXZ_80014824((u16 *)&D_800EC2A0_player.dir, (u16 *)&m);
        v.vy = 0;
        v.vx = 0;
        v.vz = -(D_800E53E0_pad.stick.b[3] + D_800E53E0_pad.stick.b[1]) / 2;
        ApplyMatrixSV(&m, &v, &v);

        if (D_800EC410_game.inputLock != INPUT_LOCKED) {
            D_800EC2A0_player.accelX += v.vx << 10;
            D_800EC2A0_player.accelZ += v.vz << 10;
        }
    }

    v.vy = 0x200;
    v.vx = -D_800EC2A0_player.slopeX;
    v.vz = -D_800EC2A0_player.slopeZ;
    VectorNormalSS(&v, &v);
    v.vx = Math_StepToward_800463C4(D_800EC2A0_player.yAxis.vx, v.vx, 0x40);
    v.vy = Math_StepToward_800463C4(D_800EC2A0_player.yAxis.vy, v.vy, 0x40);
    v.vz = Math_StepToward_800463C4(D_800EC2A0_player.yAxis.vz, v.vz, 0x40);
    D_800EC2A0_player.velX += D_800EC2A0_player.accelX;
    D_800EC2A0_player.velY += D_800EC2A0_player.accelY;
    D_800EC2A0_player.velZ += D_800EC2A0_player.accelZ;
    D_800EC2A0_player.moveX = D_800EC2A0_player.velX / 4096;
    D_800EC2A0_player.moveY = D_800EC2A0_player.velY / 4096;
    D_800EC2A0_player.moveZ = D_800EC2A0_player.velZ / 4096;
    D_800EC2A0_player.accelX = D_800EC2A0_player.velX - (D_800EC2A0_player.moveX << 12);
    D_800EC2A0_player.accelY = D_800EC2A0_player.velY - (D_800EC2A0_player.moveY << 12);
    D_800EC2A0_player.accelZ = D_800EC2A0_player.velZ - (D_800EC2A0_player.moveZ << 12);
    D_800EC2A0_player.prevVelX = D_800EC2A0_player.moveX;
    D_800EC2A0_player.prevVelZ = D_800EC2A0_player.moveZ;
    D_800EC2A0_player.prevVelY = D_800EC2A0_player.moveY;
    VectorNormalSS(&v, &D_800EC2A0_player.yAxis);

    if (D_800E6990_cameraCtl.slingshotAim != 1) {
        Matrix_FromDirYAxis_80014AA4((s32 *)&D_800EC2A0_player.dir, (s32 *)&D_800EC2A0_player.yAxis, tank->boneMats, 0);
        tank->posX = D_800EC2A0_player.posX;
        tank->posY = D_800EC2A0_player.posY;
        tank->posZ = D_800EC2A0_player.posZ;
        D_800EC2A0_player.rootTrans[0] = tank->rootTrans[0] = D_800EC2A0_player.posX;
        D_800EC2A0_player.rootTrans[1] = tank->rootTrans[1] = D_800EC2A0_player.posY - 0x80;
        D_800EC2A0_player.rootTrans[2] = tank->rootTrans[2] = D_800EC2A0_player.posZ;
        D_800F4BF0_boneAngles[0].vx = 0;
        D_800F4BF0_boneAngles[0].vy = 0;
        D_800F4BF0_boneAngles[0].vz = 0;
        D_800F4BF0_boneAngles[1].vx = 0;
        D_800F4BF0_boneAngles[1].vy = 0;
        D_800F4BF0_boneAngles[1].vz = 0;
        Model_BuildBoneMats_80015524((SkinnedModel *)tank, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)tank);
        Model_Draw_80017CF4(D_800EC410_game.ot + 0x20, &D_800E7DC0_projVerts, (BoundModel *)tank);
        Matrix_Identity_8004639C(&m);
        m.t[2] = 0x20;
        m.t[1] = -0xC8;
        CompMatrix(D_800E9D20_boneMats, &m, &m);
        Model_ProjectRigid_800161E0((struct GadgetModel *)tank->extra.subModel, &m, (s32 *)&D_800E7DC0_projVerts);
        Model_Draw_80017CF4(D_800EC410_game.ot, &D_800E7DC0_projVerts, (BoundModel *)tank->extra.subModel);
    }

    if (tank->hp < 5 && D_800E6990_cameraCtl.slingshotAim != 1) {
        r.vx = tank->rootTrans[0] + ((RAND() >> 8) + 0xFF80); r.vy = tank->rootTrans[1] - (RAND() >> 9); r.vz = tank->rootTrans[2] + ((RAND() >> 8) + 0xFF80);
        Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &r);

        if (tank->hp < 3) {
            Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&r);
        }
    }

    if (D_800EC410_game.inputLock != INPUT_LOCKED) {
        if (D_800E6990_cameraCtl.slingshotAim != 1) {
            if ((D_800E5538_padHeld & PAD_R3) && tank->u.tank.cannonReload >= 0x1F) {
                SetRotMatrix(D_800F47F0_poseMats);
                SetTransMatrix(D_800F47F0_poseMats);
                RotTransSV(D_80141718_shellMuzzle, &v, gteFlag);
                ApplyMatrixSV(D_800F47F0_poseMats, &D_80141728_shotDir, &w);
                PlayerShot_Fire_80085700(&v, &w, 5);
                tank->u.tank.cannonReload = 0;
            } else {
                tank->u.tank.cannonReload++;
            }

            if ((D_800E5538_padHeld & PAD_L3) && tank->u.tank.machineGunReload >= 6) {
                SetRotMatrix(D_800F47F0_poseMats);
                SetTransMatrix(D_800F47F0_poseMats);
                RotTransSV(D_80141720_gunMuzzle, &v, gteFlag);
                ApplyMatrixSV(D_800F47F0_poseMats, &D_80141728_shotDir, &w);
                PlayerShot_Fire_80085700(&v, &w, 4);
                tank->u.tank.machineGunReload = 0;
            } else {
                tank->u.tank.machineGunReload++;
            }
        } else {
            d.vx = D_800EC410_game.cameraAt.vx - D_800EC410_game.cameraEye.vx;
            d.vy = D_800EC410_game.cameraAt.vy - D_800EC410_game.cameraEye.vy;
            d.vz = D_800EC410_game.cameraAt.vz - D_800EC410_game.cameraEye.vz;
            VectorNormalSS(&d, &d);

            if ((D_800E5538_padHeld & PAD_R3) && tank->u.tank.cannonReload >= 0x1F) {
                PlayerShot_Fire_80085700(&tank->rootTrans[0], &d, 5);
                tank->u.tank.cannonReload = 0;
            } else {
                tank->u.tank.cannonReload++;
            }

            if ((D_800E5538_padHeld & PAD_L3) && tank->u.tank.machineGunReload >= 6) {
                PlayerShot_Fire_80085700(&tank->rootTrans[0], &d, 4);
                tank->u.tank.machineGunReload = 0;
            } else {
                tank->u.tank.machineGunReload++;
            }
        }
    }

    if (D_800EC2A0_player.posY >= D_800EC2A0_player.groundY) {
        #ifdef APE_NATIVE
        u16 h = *(u16 *)((uintptr_t)psx_scratchpad + 0x3F8); u16 k;
        #else
        u16 h = *(u16 *)0x1F8003F8; u16 k;
        #endif
        k = h >> 1; h &= 1; k &= 7; if (h && k == 0) {
            tank->hp = 0;
        }
    }

    if ((D_800EC2A0_player.contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        { s32 n = Collision_GetShape_800721D0(*(u16 *)&D_800EC2A0_player.contact & 0xFFF)->attack & 0xF; tank->hp -= n; }
        Sound_PlaySE_800878D0(0x78);
    }

    if (tank->hp <= 0) {
        Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
    } else if (D_800E6990_cameraCtl.slingshotAim != 1 && D_800EC410_game.inputLock != INPUT_LOCKED) {
        pressed = D_800E53E0_pad.held & D_800E53E0_pad.changed;
        if (pressed & (PAD_R2 | PAD_R1)) {
            Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
            Camera_ClearFollowTimers_8004B85C();
        } else if (pressed & PAD_L2) {
            Camera_StartSlingshotAim_8004B4D8();
            Camera_EndRadarView_80048768();
        }
    } else {
        if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_L2) {
            Camera_EndSlingshotAim_8004B530();
        }
    }
}

void SpecterFactory_TankIdle_80141128(s32 mode) {
    s16 pos[3];
    Vehicle *tank;
    s32 ground;
    s32 cur;
    u32 hw;
    u32 tmp;

    tank = D_800B4E84_vehicle;

    if (mode == 1) {
        SpecterFactory_TankReset_801407B4();
        return;
    }

    D_800EC410_game.floorIgnoreObj = tank->roomObjIdx;
    ground = Ground_GetHeight_80043420(tank->posX, tank->posY, tank->posZ);
    cur = tank->posY;
    if (cur < ground) {
        if ((ground - cur) > 0x20) {
            tank->posY = cur + 0x20;
        } else {
            tank->posY = ground;
        }

        tank->roomObj->y = tank->posY;
    } else {
        #ifdef APE_NATIVE
        hw = *(u16 *)((uintptr_t)psx_scratchpad + 0x3F8);
        #else
        hw = *(u16 *)0x1F8003F8;
        #endif
        tmp = hw >> 1;
        hw &= 1;
        if (hw != 0) {
            tmp &= 7;
            if (tmp == 0) {
                tank->hp = 0;
            }
        }

        tank->posY = ground;
        tank->roomObj->y = tank->posY;
    }

    tank->rootTrans[0] = tank->posX;
    tank->rootTrans[1] = tank->posY - 0x80;
    tank->rootTrans[2] = tank->posZ;
    Matrix_FromDirYAxis_80014AA4((s32 *)&tank->dir, (s32 *)&tank->yAxis, tank->boneMats, 0);
    D_800F4BF0_boneAngles[0].vx = 0;
    D_800F4BF0_boneAngles[0].vy = 0;
    D_800F4BF0_boneAngles[0].vz = 0;
    Model_BuildBoneMats_80015524((SkinnedModel *)tank, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)tank);
    Model_Draw_80017CF4(D_800EC418_gameOt, &D_800E7DC0_projVerts, (BoundModel *)tank);

    if (tank->hp <= 0) {
        Sound_PlaySE_800878D0(0x79);
        Effect_Explosion_8006B450(tank->rootTrans[0], tank->rootTrans[1], tank->rootTrans[2]);
        SpecterFactory_TankReset_801407B4();
        return;
    }

    if (tank->hp < 5) {
        pos[0] = tank->rootTrans[0] + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80);
        pos[1] = tank->rootTrans[1] - ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 9);
        pos[2] = tank->rootTrans[2] + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80);
        Effect_Spawn_80069918(EFFECT_SMOKE_DARK, pos);

        if (tank->hp < 3) {
            Effect_SpawnPuff_8006D5A8((struct PuffBytes *)pos);
        }
    }
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x38 (D_800AF948_mechanismTables).
MechanismHandler D_801415D4[] = {
    { Mechanism_VehiclePlaceInit_80090FEC, Mechanism_VehiclePlaceUpdate_80091060, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { Mechanism_SpecterFactoryCountEventInit_80140538, Mechanism_SpecterFactoryCountEventUpdate_80140590, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { (s32 (*)(Mechanism *))Mechanism_ShellShardsInit_8013FC48, (s32 (*)(Mechanism *))Mechanism_ShellShardsUpdate_8013FDF0, 0 },
    { 0 },
};

// Room 0x39 (D_800AF948_mechanismTables).
MechanismHandler D_80141634[] = {
    { (s32 (*)(Mechanism *))Mechanism_TouchTurnerInit_80090A88, (s32 (*)(Mechanism *))Mechanism_TouchTurnerUpdate_80090ADC, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, Mechanism_CarryLinkedUpdate_80140714, 0 },
    { Mechanism_HideIfUnk8ZeroInit_80091768, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_800917DC, 0 },
    { Mechanism_ShiftSwitchInit_801402A0, Mechanism_ShiftSwitchUpdate_80140350, 0 },
    { TiltPanel_Init_80092090, TiltPanel_Update_8009218C, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { CountDisplay_Update_80092F54, CountDisplay_Update_80092F54, 0 },
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_80090F98, 0 },
    { Mechanism_SpecterFactoryCountEventInit_80140538, Mechanism_SpecterFactoryCountEventUpdate_80140590, 0 },
    { 0 },
};

// Room 0x3A (D_800AF948_mechanismTables).
MechanismHandler D_801416B8[] = {
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { GrowBox_Init_80091950, GrowBox_Update_800919DC, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { Mechanism_SpecterFactoryCountEventInit_80140538, Mechanism_SpecterFactoryCountEventUpdate_80140590, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { 0 },
};
