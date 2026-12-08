// specters_factory_rooms3b_3e.c: Specter's Factory rooms 0x3B-0x3E: their enemies and mechanisms,
// 0x8013D000-0x801419D4, SpecterFactory_CameraHook_8013D000 .. Mechanism_RandomSEUpdate_80141960 in address order
// (65 functions). One of the developers' original files, recovered from the link layout: it opens the overlay, at
// its load address; it runs to the end of the overlay's code, where the data begins. Every
// object starts 16-aligned here, so only 17 of its function starts could begin an object unseen (16-aligned, no
// padding before them); none of them shows anything either way, so it is one file as far as the layout shows. The
// file name is ours: no string in the overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2
// -G0 -mhard-float with gas, pinned for each of its functions (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Ground_GetHeight_80043420
#define DECLARES_Sound_ScaleSEVolume_80087C7C
#define DECLARES_Sound_SetSEPosVolume_80087C0C
#define DECLARES_Zako_AddHitSphereAttack800_8005838C
#define DECLARES_Zako_AddHitSphere_8005815C
#define DECLARES_Zako_SpawnDeflectSparks_8005746C
#define DECLARES_RotMatrixYXZ
#include "ctx.h"
#include "camera.h"
#include "player.h"
#include "zako.h"
#include "game.h"
#include "roomobj.h"
#include "roommodel.h"
#include "collision.h"
#include "effect.h"
#include "zakoshots.h"
#include "matrix.h"
#include "sound.h"
#include "gadget.h"
#include "libgte.h"

// Declared as taking unused, handle, num and den as s32 (the definition takes them as s16): the shipped code in this
// file needs it.
s32 Sound_ScaleSEVolume_80087C7C(s32 unused, s32 handle, s32 num, s32 den);

// Declared as returning void and taking handle as void *, range as s32 and position as RoomObj * (the definition
// returns int and takes short, short and void *): the shipped code in this file needs it.
void Sound_SetSEPosVolume_80087C0C(s32 unused, void *handle, s32 range, RoomObj *position);

// Declared as returning s32 and taking radius and collFlags as s32 (the definition returns void and takes them as
// s16): the shipped code in this file needs it.
s32 Zako_AddHitSphereAttack800_8005838C(s32 obj, Vec3s *point, s32 radius, s32 collFlags);

#ifdef APE_NATIVE
#define SP ((ScratchPad *)(uintptr_t)psx_scratchpad)
#else
#define SP ((ScratchPad *)0x1F800000)
#endif

#define RAND0() (t = D_800AE9D0_rand1 * 5 + 1, D_800AE9D0_rand1 = t, t >> 8)

#define RAND1() (t = D_800AE9D2_rand2 * 5 + 1, D_800AE9D2_rand2 = t, t >> 8)

// D_800AE9D2_rand2 reached as the halfword after D_800AE9D0_rand1, as these functions compute it
#define RAND2_VIA_RAND1 ((&D_800AE9D0_rand1)[1])

typedef struct ScratchPad {
    u16 eyeTargetX;                     // eye target x (Camera_EaseEye_80047484)
    u16 eyeTargetY;                     // eye target y
    u16 eyeTargetZ;                     // eye target z
    u8 pad06[2]; // 0x06
    u16 atTargetX;                      // look-at target x (Camera_EaseAt_80047578)
    u16 atTargetY;                      // look-at target y
    u16 atTargetZ;                      // look-at target z
    u8 pad0E[2]; // 0x0E
    u16 focusX;                         // focus x
    u16 focusY;                         // focus y
    u16 focusZ;                         // focus z
    u8 pad16[0x48 - 0x16]; // 0x16
    u16 eyeToFocusX;                    // eye-to-focus vector x (focus - eye, y 0), normalized in place by VectorNormalSS; eyeTargetZ uses its z
    u16 eyeToFocusY;                    // see eyeToFocusX (set 0)
    u16 eyeToFocusZ;                    // see eyeToFocusX; :68 eyeTargetZ = focusZ - eyeToFocusZ / 3
} ScratchPad;

typedef union Blob8U {
    Bytes8 blob;
    struct {
        char pad[6];
        s16 unk6;
    } f;
} Blob8U;

typedef struct Thing {
    char unk00[0x24];
    s32 posX;                           // 0x24 position
    s32 posY;                           // 0x28
    s32 posZ;                           // 0x2C
    char unk30[0x5C - 0x30];
    s16 animFrame;                      // 0x5C animation frame
    s16 unk5E;
    Blob8U dir;                         // 0x60 facing, copied from the zako's dir
} Thing;

typedef struct Unk70 {
    unsigned char unk00[0x14];
    MATRIX *boneMats;                       // 0x14 MATRIX * per bone (Matrix_FromDir_8001486C target)
    unsigned char unk18[0x48];
    SVECTOR dir;                        // 0x60 Zako.dir
    unsigned char unk68[8];
} Unk70;

typedef struct {
    s16 x;
    s16 y;
    s16 z;
    s16 vx;
    s16 vy;
    s16 vz;
    s16 timer;                          // 0x0C frames alive; 0 = free
    s16 owner;
    s16 gravity;                        // 0x10 added to vy every frame
    u8 pad12[0x2];
} Type3FUpdateShotsShot;

typedef struct Shot {
    s16 x;                              // 0x00 position
    s16 y;                              // 0x02
    s16 z;                              // 0x04
    s16 vx;                             // 0x06 velocity
    s16 vy;                             // 0x08
    s16 vz;                             // 0x0A
    u16 timer;                          // 0x0C frames alive; 0 = free
    s16 owner;                          // 0x0E slot of the firing zako (D_800E6A20_zako index)
    s16 gravity;                        // 0x10 added to vy every frame: 0 aimed straight at Spike, 1 lob at long range (> 0x400), 2 lob along the heading, vy from Spike's distance (aimed 0; FirePair, the only caller here, always passes 1)
    s16 mayDropItem;                    // nonzero: when the shot hits the ground, EndShot drops item 1 with a 1 in 2 chance (FireShot's last argument; FirePair passes 1 for the side +0xC8 shot, 0 for -0xC8)
} Shot;

typedef struct { s16 x,y,z; char pad[6]; s16 timer; char pE[4]; s16 mayDropItem; } Type3FEndShotActor; // 0x12 nonzero: a ground hit may drop item 1 (FireShot's last argument)

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);

// Declared as returning s32 and taking radius, attack and collFlags as s32 (the definition returns struct
// CollisionShape * and takes them as s16): the shipped code in this file needs it.
s32 Zako_AddHitSphere_8005815C(Zako *z, s32 radius, s16 px, s16 py, s16 pz, s32 attack, s32 collFlags);

// Declared as taking dx, dy and dz as s16 (the definition takes them as s32): the shipped code in this file needs it.
void Zako_SpawnDeflectSparks_8005746C(Zako *z, s16 dx, s16 dy, s16 dz);

// Declared as taking r as s16 * (Sony's declaration in libgte.h: MATRIX *RotMatrixYXZ(SVECTOR *r, MATRIX *m)): the
// shipped code in this file needs it.
MATRIX *RotMatrixYXZ(s16 *r, MATRIX *m);

typedef struct Unk80141DF0 {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s16 timer;                          // 0x0C frames alive; 0 = free
    s16 unkE;
    s32 unk10;
} Unk80141DF0;

typedef struct {
    u8 pad0[0x14];
    MATRIX *boneMats;                       // 0x14 MATRIX * per bone, rotated by rx/ry/rz
    u8 pad18[0xC];
    s32 x;
    s32 y;
    s32 z;
    u8 pad30[0x2C];
    s16 animFrame;                      // 0x5C animation frame (Zako.animFrame offset)
    u8 pad5E[0x2];
    s16 unk60;
    s16 unk62;
    s16 unk64;
    s16 unk66;
    u8 pad68[0x8];
    s16 vx;                             // 0x70 velocity; UpdateDebris adds 7 to vy per frame
    s16 vy;                             // 0x72
    s16 vz;                             // 0x74
    s16 rvx;                            // 0x76 added to rx per frame (mod 0x1000)
    s16 rvy;                            // 0x78
    s16 rvz;                            // 0x7A
    s16 rx;                             // 0x7C rotation angles (RotMatrixYXZ)
    s16 ry;                             // 0x7E
    s16 rz;                             // 0x80
    s16 active;                         // 0x82 nonzero = moved and drawn; UpdateDebris clears it when the piece falls below the zako's homeY
} Deb;

typedef struct Sub8013F660 {
    u8 pad0[0xC];
    u16 anim3Start;                     // animTable[3].start: first frame of anim 3, set as the jump starts
    u8 padE[0x10 - 0xE];
    u16 anim4Start;                     // animTable[4].start
    u16 anim4End;                       // animTable[4].end
} Sub8013F660;

// first frame of the animation

// x / y / z: low halves of CollisionShape.x / y / z (0x00 / 0x04 / 0x08)

typedef struct Box {
    s16 x;                              // box centre x = room object x (:43)
    s16 y;                              // box base y = room object y + 0x20 (:44); the box spans y - sizeY .. y (y grows down)
    s16 z;                              // box centre z = room object z (:45)
    s16 sizeX;                          // half-width = room object sizeX + 0x60 (:46)
    s16 sizeY;                          // height above y = room object sizeY + 0x40 (:47)
    s16 sizeZ;                          // half-depth = room object sizeZ + 0x60 (:48)
} Box;

typedef struct Unk801417C8 {
    u8 unk00[0x14];
    s16 loopSE7C;                       // Sound_PlayLooped handle of the SE 0x7C loop, -1 = none
    s16 loopSEB0;                       // Sound_PlayLooped handle of the SE 0xB0 loop, -1 = none
} Unk801417C8;

typedef struct Actor801417DC {
    u8 pad0[0xA];
    s16 limitY;                         // y limit for the SE 0xB0 loop: it starts while the player's posY < limitY (above it, y grows down) and posZ < 0xE00; stops when posY > limitY or posZ > 0xE00
    u8 padC[0x8];
    s16 loopSE7C;                       // Sound_PlayLooped handle of the SE 0x7C loop, -1 = none
    s16 loopSEB0;                       // Sound_PlayLooped handle of the SE 0xB0 loop, -1 = none
} Actor801417DC;

s32 Mechanism_DelayedMoverUpdate_80141090(Mechanism *e);
s32 Mechanism_MoverPathStep_80141134(RoomObj *obj);
s32 Mechanism_StartMove_8014173C(s16 idx, s16 state);

// ---- Specter Factory ------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern Unk70 D_80141E40_type3FParts[];
extern Type3FUpdateShotsShot D_80141DF0_type3FShots[];
extern u8 D_800E78B0_zakoTime;
extern ShotModel D_80141F90_type3FShellModel[];
u8 D_80141AA4_chargeStartRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 246, 255, 0, 0, 0, 0, 16, 0, 20, 0, 0, 0, 91, 0, 172, 124, 40, 120, 31, 23, 128, 80,
    80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 4, 4,
    0, 0, 0, 20, 0, 40, 0, 19, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
RingEffect D_80141A50_chargeTrailCone = {
    { 0 }, 140, 0, 0, 8, 0, 40, -398, 0x7C2C, 8, 0, 47, 59, 3299968, { 0 }, 659993, 80, 4, 4, 5, 0, 0, 0, 0, 0,
};
Deb D_80142008_type3FDebris[6];
RingEffect D_80141B10_landRings[] = {
    {
        { 0 }, -10, 0, 0, 32, 200, 0, 91, 0x7CAC, 40, 120, 31, 23, 15780000, { 0 }, 789000, -14, 80, 90, 19, 1, 0,
        0, 0, 0,
    },
    {
        { 0 }, -10, 0, 0, 32, 200, 0, 91, 0x7CAC, 40, 168, 31, 14, 15780000, { 0 }, 789000, 0, 80, 20, 19, 0, 0, 0,
        0, 0,
    },
};
Bytes8 D_801419E0 = { { 0, 0, 0, 240, 0, 0, 0, 0 } };
extern void D_80141BB8_jetRing;
ChunkParams D_80141AF8_explodeChunks[] = {
    { 4, 63, 31, 63, 0x3FA0, 8, 269484225 }, { 4, 63, 31, 63, 0x3A60, 8, 269484097 },
};
extern s32 D_80142000_hitSphereCooldown;
void *D_80142320_platformLoopSE;

// Stage camera motion hook at 0x8013D000 (D_800AF220_camMotionHooks entries 1/4/5/6/10/12): a follow-camera step: at eased toward Spike - 0x100 in y; eye eased toward x = 7/8 of Camera_GetAimPoint point 2 + 1/8 of Spike's x, y = that point's y - camZoneBox.half.vy, z = Spike's z - 1/3 of the unit eye-to-Spike z.
void SpecterFactory_CameraHook_8013D000(CameraActor *cam) {
    SVECTOR aim;

    SP->focusX = D_800EC2A0_player.posX;
    SP->focusY = D_800EC2A0_player.posY;
    SP->focusZ = D_800EC2A0_player.posZ;
    Camera_GetAimPoint_8004B914(cam, 2, &aim);
    aim.vy += D_800E6980_camZoneBox.half.vy;
    SP->atTargetX = SP->focusX;
    SP->atTargetY = D_800EC2A0_player.posY - 0x100;
    SP->atTargetZ = SP->focusZ;
    Camera_EaseAt_80047578(cam, 6, 6, 6);
    SP->eyeTargetX = (aim.vx * 7 + (s16) SP->focusX) / 8;
    SP->eyeTargetY = aim.vy - D_800E6980_camZoneBox.half.vy * 2;
    SP->eyeToFocusX = SP->focusX - cam->eye.vx;
    SP->eyeToFocusY = 0;
    SP->eyeToFocusZ = SP->focusZ - cam->eye.vz;
    VectorNormalSS((SVECTOR *)&SP->eyeToFocusX, (SVECTOR *)&SP->eyeToFocusX);
    SP->eyeTargetZ = SP->focusZ - (s16) SP->eyeToFocusZ / 3;
    Camera_EaseEye_80047484(cam, 6, 6, 6);
}

// ---- Zako type 0x3F -------------------------------------------------------

void ZakoAI_Type3F_LoadModelAtZako_8013D168(Zako *src, Thing *dst, void *model) {
    Zako_SetTypeModel_80052058((Zako *)dst, PTOI(s32, model));
    Zako_GetAnimTable_800520C8((Zako *)dst, PTOI(s32, model));
    dst->animFrame = 0;
    dst->dir.f.unk6 = 3;
    dst->dir.blob = *(Bytes8 *)&src->dir;
    dst->posX = src->posX;
    dst->posY = src->posY;
    dst->posZ = src->posZ;
}

void ZakoAI_Type3F_DrawPart_8013D208(s32 i) {
    Unk70 *part;

    part = &D_80141E40_type3FParts[i];
    if (Obj_IsOffscreen_80051430((VECTOR *)(&part->boneMats + 4), 0, 0) == 0) {
        Matrix_FromDir_8001486C(&part->dir, part->boneMats);
        Model_PoseBones_800157A0((SkinnedModel *)part, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)part);
        Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, (&D_800E7DC0_projVerts), (SkinnedModel *)part);
    }
}

s32 ZakoAI_Type3F_FindFreeShot_8013D2AC(void) {
    s32 i;

    for (i = 3; i >= 0; i--) {
        if (D_80141DF0_type3FShots[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type3F_FireShot_8013D2E8(Zako *z, s16 side, s16 height, s16 fwd, s32 aimed, s32 mayDropItem) {
    Vec3s v;
    Shot *p;
    Player *pl;
    s32 idx;
    s32 ang;
    s16 s;
    s16 c;
    s32 dist;
    s32 speed;
    s32 t;
    s32 n;
    s32 d;

    idx = ZakoAI_Type3F_FindFreeShot_8013D2AC();
    if (idx == -1) {
        return;
    }

    p = &((Shot *)&D_80141DF0_type3FShots)[idx];
    { s32 _k = z->turnStep + 0x1000; ang = (z->heading + _k) % 0x1000; }
    s = rcos(ang);
    c = rsin(ang);
    { s32 p1 = s * fwd >> 12; s32 p2 = c * side >> 12;
    p->x = p2 + (z->posX + p1); }
    p->y = z->posY - height;
    { s32 p3 = c * fwd >> 12; s32 p4 = -(s * side) >> 12;
    p->z = p4 + (z->posZ + p3); }
    p->timer++;
    pl = &D_800EC2A0_player;
    dist = Vec_Length_80046638(pl->posX - p->x, 0, pl->posZ - p->z);

    if (aimed != 0) {
        if (dist > 0x400) {
            speed = 100;

            if (((D_800E78B0_zakoTime + 6) << 9) < dist) { // the ZAKO menu's "time" byte, used as a distance here
                speed = 50;
            }

            v.x = pl->posX - p->x;
            v.y = 0;
            v.z = pl->posZ - p->z;
            VectorNormalSS((SVECTOR *)&v, (SVECTOR *)&v);
            p->vx = v.x / speed;
            t = 0x1000 / speed;
            p->vz = v.z / speed;
            n = dist / t;
            p->gravity = 1;

            if (n == 0) {
                p->vy = 0;
            } else {
                p->vy = (-(p->y + 0x80) + pl->posY) / n - n / 2;
            }
        } else {
            v.x = pl->posX - p->x;
            v.y = -(p->y + 0x80) + pl->posY;
            v.z = pl->posZ - p->z;
            VectorNormalSS((SVECTOR *)&v, (SVECTOR *)&v);
            p->vx = v.x / 100;
            p->vy = v.y / 100;
            p->vz = v.z / 100;
            p->gravity = 0;
        }
    } else {
        n = dist / 85;
        p->gravity = 2;
        p->vx = s / 48;
        p->vz = c / 48;

        if (n == 0) {
            p->vy = 0;
        } else {
            d = -(p->y + 0x80) + pl->posY;
            if (d < -100) {
                d = -100;
            }

            p->vy = d / n - n;
        }
    }

    p->owner = z->slot;
    p->mayDropItem = mayDropItem;
    Obj_PlaySE_80055424(z, 0x77);
}

s32 ZakoAI_Type3F_ShotHitGround_8013D7CC(Type3FUpdateShotsShot *pos) {
    return Ground_GetHeight_80043420(pos->x, pos->y, pos->z) < pos->y;
}

void ZakoAI_Type3F_ShotTrail_8013D810(Type3FUpdateShotsShot *pos) {
    SVECTOR v;

    v.vx = pos->x;
    v.vy = pos->y;
    v.vz = pos->z;
    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &v);
}

void ZakoAI_Type3F_ShotBurst_8013D850(Vec3s *pos) {
    Vec3s v;

    v.x = pos->x;
    v.y = pos->y;
    v.z = pos->z;
    Effect_Spawn_80069918(EFFECT_EXPLOSION, &v);
}

void ZakoAI_Type3F_EndShot_8013D890(Type3FEndShotActor* actor,s32 enabled) {
    Vec3s pos = {actor->x,actor->y,actor->z};
    SVECTOR p;
    actor->timer=0;
    ZakoAI_Type3F_ShotBurst_8013D850((Vec3s *)actor);
    Sound_PlaySEAt_80087AF8(0x4D,(Vec3u *)&pos);

    if (enabled && actor->mayDropItem) {
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        if ((D_800AE9D0_rand1 >> 8) < 0x80) {
            p.vx=actor->x;
            p.vy=actor->y;
            p.vz=actor->z;
            Items_Drop_80083B78(ITEM_COOKIE,&p,3,0);
        }
    }
}

void ZakoAI_Type3F_UpdateShots_8013D974(void) {
    Type3FUpdateShotsShot *p;
    Zako *owner;
    s32 i;
    ShotModel *g = D_80141F90_type3FShellModel;

    for (i = 3; i >= 0; i--) {
        p = &D_80141DF0_type3FShots[i];
        if (p->timer != 0) {
            p->timer++;
            p->vy += p->gravity;
            owner = &D_800E6A20_zako[p->owner];
            ZakoAI_Type3F_ShotTrail_8013D810(p);
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;

            if (Zako_PopHitResult_8005830C(owner, 0) == CONTACT_ATTACK_LANDED || owner->posY + 0x600 < p->y) {
                ZakoAI_Type3F_EndShot_8013D890((Type3FEndShotActor*)p, 0);
            }

            if (ZakoAI_Type3F_ShotHitGround_8013D7CC(p) != 0) {
                ZakoAI_Type3F_EndShot_8013D890((Type3FEndShotActor*)p, 1);
                continue;
            }

            g->posX = p->x;
            g->posY = p->y;
            g->posZ = p->z;
            g->dir.vx = p->vx;
            g->dir.vy = p->vy;
            g->dir.vz = p->vz;
            VectorNormalSS(&g->dir, &g->dir);
            ZakoAI_Type3F_DrawPart_8013D208(3);
            owner->hit[0] = Zako_AddHitSphere_8005815C(owner, 0x64, p->x, p->y, p->z, 0x201, 0x203);
        }
    }
}

void ZakoAI_Type3F_InitShots_8013DB38(void) {
    s32 i;

    for (i = 3; i >= 0; i--) {
        D_80141DF0_type3FShots[i].timer = 0;
    }

    Zako_AddFrameHook_800575A8(ZakoAI_Type3F_UpdateShots_8013D974);
}

// ---- Zako types 0x10, 0x4B ------------------------------------------------

void ZakoAI_Type10_4B_ChargeStartEffect_8013DB7C(Zako *z) {
    void *pos = (void *)z->attach1;
    Effect_SpawnRings_800702E4(pos, (RingEffect *)D_80141AA4_chargeStartRing, 1, 0, &z->dir);
}

void ZakoAI_Type10_4B_ChargeTrailEffect_8013DBB8(Zako *z) {
    int pos = z->attach1;

    if (D_800EC410_game.frame & 1) {
        Effect_SpawnRings_800702E4((SVECTOR *)pos, &D_80141A50_chargeTrailCone, 1, 0, &z->dir);
    }
}

void ZakoAI_Type10_4B_Sparks_8013DC04(Zako *z) {
    u32 rnd;

    if (((z->flags.w >> 2) & 1) == 0) {
        Effect_SpawnZigzag_80070BD0(&z->posX, 1, 0, 0x64);
    }

    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;

    if (((rnd >> 8) & 0xF) == 0) {
        Obj_PlaySE_80055424(z, 0x5B);
    }
}

void ZakoAI_Type10_4B_DrawGlow_8013DC84(Zako *z) {
    Vec3u pos;
    Vec3u *attach;

    attach = (Vec3u *)z->attach0;
    pos.x = attach->x;
    pos.y = attach->y + 0xDC;
    pos.z = attach->z;
    Effect_DrawGlow_8006AC50((SVECTOR *)&pos, 2, 1);
}

void ZakoAI_Type10_4B_StartReturn_8013DCD0(Zako *z) {
    s32 angle;

    z->state = ZAKO_T10_4B_GLOW_STATE_RETURN;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
    angle = Math_AngleXZ_80046360(z->homeX - z->posX, z->homeZ - z->posZ) + 0x1000;
    z->orbitAngle = angle % 0x1000;
}

void ZakoAI_Type10_4B_StartWindup_8013DD5C(Zako *z) {
    z->state = ZAKO_T10_4B_GLOW_STATE_WINDUP;
    Obj_PlaySE_80055424(z, 0x6F);
    z->flags.w &= ~1;
    Obj_Countdown_800558AC(z, 0xA);
}

void ZakoAI_Type10_4B_KeepAboveGround_8013DDA8(int z) {
    Zako_MoveAboveGround_80056400((Zako *)z, 0x14);
}

void ZakoAI_Type10_4B_Return_8013DDC8(Zako *z) {
    s16 tx;
    s16 tz;

    tx = z->homeX + ((rcos(z->orbitAngle) * z->areaRadius) >> 12);
    tz = z->homeZ + ((rsin(z->orbitAngle) * z->areaRadius) >> 12);
    if (Zako_MoveToPoint_80055738(z, tx, z->posY, tz, 0x14) != 0) {
        z->state = ZAKO_T10_4B_GLOW_STATE_ORBIT;
        Obj_Countdown_800558AC(z, 0x1E);
    }

    Zako_ReturnToHomeY_80055BBC(z, 8);
    ZakoAI_Type10_4B_KeepAboveGround_8013DDA8(PTOI(int, z));
}

// Other code than the ZakoAI_Type10_4B_Charge of Dark Ruins, Primitive Ocean and Dexter's Island (from the code), so
// its own name, as the glow handler's states have their own prefix.
void ZakoAI_Type10_4B_GlowCharge_8013DE8C(Zako *e) {
    s16 *v;

    if (Zako_PopHitResult_8005830C(e, 0) == CONTACT_ATTACK_LANDED) {
        Obj_PlaySE_80055424(e, 0x5F);
        ZakoAI_Type10_4B_StartReturn_8013DCD0(e);
        return;
    }

    if (e->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(e, 0x53, 0x37, 0);
    }

    if (Zako_MoveToPoint_80055738(e, e->unkBC, e->unkBE, e->unkC0, ((u16)e->unkA8 << 16) >> 19) != 0) {
        ZakoAI_Type10_4B_StartReturn_8013DCD0(e);
    } else {
        e->dir.vx = e->velX;
        v = &e->dir.vx;
        v[1] = e->velY;
        v[2] = e->velZ;
        e->flags.w = (e->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_DIR;
        VectorNormalSS((SVECTOR *)v, (SVECTOR *)v);
        Obj_ApplyVelocity_80055510(e);
        e->hit[0] = Zako_AddHitSphereNear_80058240(e, (e->radius + 0x32), e->posX, (e->posY - 0x1E), e->posZ, 0x401, COLLSHAPE_KNOCK_SLIDE | 3);
    }

    if (Zako_GetGroundY_80056C78(e, 0, 0, 0) < e->posY) {
        ZakoAI_Type10_4B_StartReturn_8013DCD0(e);
    }
}

s32 ZakoAI_Type10_4B_CheckSpikeHit_8013DFF0(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
        z->prevAnim = z->anim;
        z->anim = z->hitAnim;
        z->animFrame = z->animTable[z->anim].start;
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
        return 1;
    }

    return 0;
}

// ZAKO type 0x10/0x4B (level 21, rooms 0x3B-0x3E): same code as 078000's ZakoAI_Type10_4B_Update_8013E150.
void ZakoAI_Type10_4B_Update_8013E074(Zako *z) {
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

    if (ZakoAI_Type10_4B_CheckSpikeHit_8013DFF0(z) != 0) {
        return;
    }

    switch (z->state) {
    case ZAKO_T10_4B_GLOW_STATE_ORBIT:
        Zako_OrbitHome_80055E8C(z, 8);
        Zako_ReturnToHomeY_80055BBC(z, 8);
        ZakoAI_Type10_4B_KeepAboveGround_8013DDA8(PTOI(int, z));

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                ZakoAI_Type10_4B_StartWindup_8013DD5C(z);
            }
        }
        break;
    case ZAKO_T10_4B_GLOW_STATE_WINDUP:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);
        ZakoAI_Type10_4B_DrawGlow_8013DC84(z);
        ZakoAI_Type10_4B_Sparks_8013DC04(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T10_4B_GLOW_STATE_CHARGE;
            z->unkA8 = 0;
            z->flags.bits.b16 = 1;
            z->unkBC = D_800EC2A0_player.posX;
            z->unkC0 = D_800EC2A0_player.posZ;
            z->unkBE = D_800EC2A0_player.posY - 0xC8;
            z->unk8F = 0;
            ZakoAI_Type10_4B_ChargeStartEffect_8013DB7C(z);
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

        ZakoAI_Type10_4B_GlowCharge_8013DE8C(z);
        ZakoAI_Type10_4B_DrawGlow_8013DC84(z);
        ZakoAI_Type10_4B_Sparks_8013DC04(z);
        ZakoAI_Type10_4B_ChargeTrailEffect_8013DBB8(z);
        break;
    case ZAKO_T10_4B_GLOW_STATE_RETURN:
        ZakoAI_Type10_4B_Return_8013DDC8(z);
        break;
    }
}

// ---- Zako type 0x3F -------------------------------------------------------

void ZakoAI_Type3F_SpawnDebris_8013E388(Zako *obj) {
    Deb *p;
    s32 i;
    u16 t;

    for (i = 0; i < 6; i++) {
        p = &D_80142008_type3FDebris[i];
        // Called through a cast where the bytes need it: calls that read an s32 return value.
        ((s32 (*)(Deb *, s32))Zako_SetTypeModel_80052058)(p, i + 0x72);
        Zako_GetAnimTable_800520C8((Zako *)p, PTOI(s32, ((void *)(i + 0x72))));
        p->unk64 = 0x1000;
        p->animFrame = 0;
        p->unk62 = 0;
        p->unk60 = 0;
        p->unk66 = 3;
        p->x = obj->posX + RAND1() - 0x80;
        p->y = obj->posY - RAND1();
        p->z = obj->posZ + RAND1() - 0x80;
        p->vx = (RAND0() - 0x80) / 4;
        p->vz = (RAND0() - 0x80) / 4;
        p->vy = -RAND0() / 4 - 0x40;
        p->rvx = ((u16)(RAND0() % 6U) << 12) / 360;
        p->rvy = ((u16)(RAND0() % 6U) << 12) / 360;
        p->rvz = ((u16)(RAND0() % 6U) << 12) / 360;
        p->rz = 0;
        p->ry = 0;
        p->rx = 0;
        p->active = 2;
    }
}

void ZakoAI_Type3F_UpdateDebris_8013E674(Zako *z) {
    SVECTOR pos;
    s32 i;
    Deb *base;

    base = D_80142008_type3FDebris;

    for (i = 0; i < 6; i++) {
        Deb *o = base + i;

        if (o->active == 0) {
            continue;
        }

        o->x += o->vx;
        o->y += o->vy;
        o->z += o->vz;
        o->vy += 7;
        pos.vx = o->x;
        pos.vy = o->y;
        pos.vz = o->z;

        if (z->homeY < o->y) {
            o->active = 0;
            pos.vy = z->homeY - 0x32;
            Effect_Spawn_80069918(EFFECT_EXPLOSION, &pos);
            Obj_PlaySE_80055424(z, 0x6E);
            continue;
        }

        o->rx = (o->rx + o->rvx) % 0x1000;
        o->ry = (o->ry + o->rvy) % 0x1000;
        o->rz = (o->rz + o->rvz) % 0x1000;

        if (Obj_IsOffscreen_80051430((VECTOR *)&o->x, 0, 0) == 0) {
            RotMatrixYXZ(&o->rx, o->boneMats);
            Model_PoseBones_800157A0((SkinnedModel *)o, 3);
            Model_ProjectVerts_80016A80((SkinnedModel *)o);
            Model_DrawEnvOrLit_80016EDC((D_800EC410_game.db[D_800EC410_game.bufIdx].ot), D_800E7DC0_projVerts, (SkinnedModel *)o);
            Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &pos);
            Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&pos);
        }
    }
}

void ZakoAI_Type3F_StartLoopSE_8013E884(Zako *z) {
    if (z->loopSE == -1) {
        z->loopSE = Sound_AddLoopEntry_8008850C(0x7065, 0x1000, &z->posX);
    }
}

void ZakoAI_Type3F_StopLoopSE_8013E8C4(Zako *z) {
    s8 slot;

    slot = z->loopSE;
    if (slot != -1) {
        Sound_FreeLoopSlot_800881F8(slot);
    }

    z->loopSE = -1;
}

void ZakoAI_Type3F_LandEffect_8013E908(Zako *z) {
    SVECTOR pos;

    pos.vx = z->posX;
    pos.vy = z->posY - 0x40;
    pos.vz = z->posZ;
    Effect_SpawnRings_800702E4(&pos, D_80141B10_landRings, 1, 0, 0);
    Effect_SpawnRings_800702E4(&pos, &D_80141B10_landRings[1], 1, 0, 0);
}

void ZakoAI_Type3F_EmitJet_8013E97C(SVECTOR *pos) {
    Bytes8 dir;

    dir = D_801419E0;
    Effect_SpawnRings_800702E4(pos, &D_80141BB8_jetRing, 1, 0, (SVECTOR *)&dir);
}

void ZakoAI_Type3F_JetEffect_8013E9D8(Zako *self) {
    SVECTOR pos;
    s16 a;
    s16 b;
    s32 x;
    s32 z;
    s32 dx;
    s32 dz;

    if (!(D_800EC410_game.frame & 1)) {
        a = self->dir.vx;
        b = self->dir.vz;
        x = (u16)self->posX - ((a * 0x23) >> 9);
        z = (u16)self->posZ - ((b * 0x23) >> 9);
        dx = (b * 0x41) >> 11;
        dz = ((-a) * 0x41) >> 11;
        pos.vx = x + dx;
        pos.vy = (self->posY + self->velY) - 0x12C;
        pos.vz = z + dz;
        ZakoAI_Type3F_EmitJet_8013E97C(&pos);
        pos.vx = x - dx;
        pos.vy = (self->posY + self->velY) - 0x12C;
        pos.vz = z - dz;
        ZakoAI_Type3F_EmitJet_8013E97C(&pos);
    }
}

void ZakoAI_Type3F_Explode_8013EADC(Zako *z) {
    SVECTOR pos;

    pos.vx = z->posX;
    pos.vy = z->posY;
    pos.vz = z->posZ;
    Effect_SpawnChunks_80070310(&pos, D_80141AF8_explodeChunks);
    Effect_SpawnChunks_80070310(&pos, &D_80141AF8_explodeChunks[1]);
    Obj_PlaySE_80055424(z, 0x4D);
    Effect_Explosion_8006B450(z->posX, z->posY, z->posZ);
    z->state = ZAKO_T3F_STATE_EXPLODED;
    z->size = 0;
    z->status = 1;
    Obj_Countdown_800558AC(z, 0x3C);
    ZakoAI_Type3F_SpawnDebris_8013E388(z);
    Zako_DropItems_8005218C(z);
    Zako_DisableCollision_80051E54(z);
}

void ZakoAI_Type3F_StartJump_8013EB94(Zako *z, s32 scale) {
    Sub8013F660 *anims;

    anims = (Sub8013F660 *)z->animTable;
    z->velZ = 0;
    z->velY = 0;
    z->velX = 0;
    z->anim = 3;
    z->animFrame = anims->anim3Start;
    z->velY = -(scale * (s16) ((anims->anim4End + 5) - anims->anim4Start - 1)) / 2;
}

void ZakoAI_Type3F_LocalToWorld_8013EBF4(Zako *actor, SVECTOR *vector)
{
    int sinZ = actor->dir.vx * vector->vz;
    int cosZ = actor->dir.vz * vector->vz;
    int cosX = actor->dir.vz * vector->vx;
    int sinX = -actor->dir.vx * vector->vx;

    short x = actor->posX;
    short y = actor->posY;
    short z = actor->posZ;

    vector->vy = y - vector->vy;
    x += (sinZ >> 12);
    x += (cosX >> 12);
    z += (cosZ >> 12);
    vector->vx = x;
    z += (sinX >> 12);
    vector->vz = z;
}

void ZakoAI_Type3F_EffectPair_8013EC78(void *self, s16 x, s16 y, s16 z, void *effect) {
    Vec3s v;

    v.x = x;
    v.y = y;
    v.z = z;
    ZakoAI_Type3F_LocalToWorld_8013EBF4(self, (SVECTOR *)&v);
    Effect_Spawn_80069918(PTOI(s32, effect), &v);
    v.x = -x;
    v.y = y;
    v.z = z;
    ZakoAI_Type3F_LocalToWorld_8013EBF4(self, (SVECTOR *)&v);
    Effect_Spawn_80069918(PTOI(s32, effect), &v);
}

void ZakoAI_Type3F_SideEffectStep_8013ED10(Zako *z, s16 frame) {
    ZakoAI_Type3F_EffectPair_8013EC78(z, ((frame * 0x32) + 0x104), (0x1F4 - (frame * 0xA)), -0x14, (void *)5);
}

void ZakoAI_Type3F_SideEffectAnim_8013ED7C(Zako *z) {
    s16 frame;

    frame = z->animFrame - z->animTable[z->anim].start;
    if (frame < 5) {
        if (frame == 1) {
            Obj_PlaySE_80055424(z, 0x82);
        }

        ZakoAI_Type3F_EffectPair_8013EC78(z, ((frame * 0x32) + 0x104), (0x190 - (frame * 0xA)), -0x14, (void *)5);
    }
}

void ZakoAI_Type3F_FirePair_8013EE38(Zako *z, s16 height) {
    ZakoAI_Type3F_FireShot_8013D2E8(z, 0xC8, height, 0xC8, 1, 1);
    ZakoAI_Type3F_FireShot_8013D2E8(z, -0xC8, height, 0xC8, 1, 0);
}

void ZakoAI_Type3F_DashHitSphere_8013EEA8(Zako *z) {
    s16 pos[3];

    if (!(z->flags.w & 1)) {
        if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
            z->flags.w |= 1;
            return;
        }

        pos[0] = z->posX;
        pos[1] = z->posY - 0x190;
        pos[2] = z->posZ;
        z->hit[0] = Zako_AddHitSphereAttack800_8005838C(PTOI(s32, z), (Vec3s *)pos, 0x104, 0x201);
    }
}

void ZakoAI_Type3F_AddBodyHitSphere_8013EF34(Zako *z) {
    s32 collFlags;
    s32 attack;

    if (D_80142000_hitSphereCooldown != 0) {
        D_80142000_hitSphereCooldown -= 1;
        return;
    }

    if (Zako_PopHitResult_8005830C(z, 1) == CONTACT_ATTACK_LANDED) {
        if (z->state != ZAKO_T3F_STATE_CHARGE) {
            D_80142000_hitSphereCooldown = 0xA;
        }

        return;
    }

    if (((z->flags.w >> 1) & 1) != 0) {
        return;
    }

    collFlags = COLLSHAPE_KNOCK_SLIDE | 1;

    if (z->state == ZAKO_T3F_STATE_CHARGE) {
        collFlags = 0x203;
        attack = 0x801;
    } else {
        attack = 0x800;
    }

    // Called through a cast where the bytes need it: calls that pass s32 where it takes s16; calls that read an s32 return value.
    z->hit[1] = ((s32 (*)(Zako *, s32, s32, s32, s32, s32, s32))Zako_AddHitSphere_8005815C)(z, 0x104, (s16)z->posX, (s16)(z->posY - 0x190), (s16)z->posZ, attack, collFlags);
}

void ZakoAI_Type3F_KnockbackBlink_8013F010(Zako *z) {
    u8 timer;
    s32 model;

    timer = z->unk8F;
    if (timer < 0x3D) {
        z->unk8F = timer + 1;
        model = 0x8E;

        if ((z->unk8F & 1) != 0) {
            model = 0x3F;
        }
    } else {
        model = 0x3F;
    }

    Zako_SetTypeModel_80052058(z, model);
}

void ZakoAI_Type3F_DamageEffect7_8013F058(Zako *actor, s32 behind) {
    s16 pos[3];
    s32 angle;
    u16 r;

    if (behind != 0) {
        r = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = r;
        angle = (actor->heading + (((r >> 8) << 12) / 1020) + 0x600) % 0x1000;
    } else {
        r = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = r;
        angle = (actor->heading + (((r >> 8) << 12) / 510) + 0xC00) % 0x1000;
    }

    pos[0] = actor->posX + ((rcos(angle) * 256) >> 12);
    r = RAND2_VIA_RAND1 * 5 + 1;
    RAND2_VIA_RAND1 = r;
    pos[1] = actor->posY - (r >> 8) - 0xC8;
    pos[2] = actor->posZ + ((rsin(angle) * 256) >> 12);
    Effect_Spawn_80069918(EFFECT_SMOKE_DARK, pos);
}

void ZakoAI_Type3F_DamageSparks_8013F1C0(Zako *z) {
    u32 rnd;

    if (!((z->flags.w >> 2) & 1)) {
        Effect_SpawnZigzag_80070BD0(z->rootTrans, 0, 0, 0x12C);
    }

    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;

    if (!((rnd >> 8) & 0xF)) {
        Obj_PlaySE_80055424(z, 0x5B);
    }
}

void ZakoAI_Type3F_DamagePuffs_8013F240(Zako *z, s32 behind) {
    Vec3s pos;
    s32 ang;

    if (behind != 0) {
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        ang = (z->heading + ((D_800AE9D0_rand1 >> 8) << 12) / 1020 + 0x600) % 4096;
    } else {
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        ang = (z->heading + ((D_800AE9D0_rand1 >> 8) << 12) / 510 + 0xC00) % 4096;
    }

    pos.x = z->posX + ((rcos(ang) << 8) >> 12);
    RAND2_VIA_RAND1 = RAND2_VIA_RAND1 * 5 + 1;
    pos.y = z->posY - (RAND2_VIA_RAND1 >> 9) - 0x12C;
    pos.z = z->posZ + ((rsin(ang) << 8) >> 12);
    Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&pos);
}

void ZakoAI_Type3F_DamageEffect_8013F3A4(Zako *z) {
    u8 life;

    if ((z->state != ZAKO_T3F_STATE_EXPLODED) && (D_800EC410_game.frame & 1)) {
        life = z->life;
        if (life < 5U) {
            ZakoAI_Type3F_DamageEffect7_8013F058(z, 1);
            ZakoAI_Type3F_DamageEffect7_8013F058(z, 1);
            ZakoAI_Type3F_DamageEffect7_8013F058(z, 0);
            ZakoAI_Type3F_DamagePuffs_8013F240(z, 1);
            ZakoAI_Type3F_DamagePuffs_8013F240(z, 0);
            ZakoAI_Type3F_DamageSparks_8013F1C0(z);
            ZakoAI_Type3F_DamageSparks_8013F1C0(z);
            return;
        }

        if (life < 0xAU) {
            ZakoAI_Type3F_DamageEffect7_8013F058(z, 1);
            ZakoAI_Type3F_DamageEffect7_8013F058(z, 0);
            ZakoAI_Type3F_DamagePuffs_8013F240(z, 1);
            ZakoAI_Type3F_DamageSparks_8013F1C0(z);
            return;
        }

        if (life < 0xFU) {
            ZakoAI_Type3F_DamageEffect7_8013F058(z, 1);
            ZakoAI_Type3F_DamagePuffs_8013F240(z, 1);
            return;
        }

        if (life < 0x14U) {
            ZakoAI_Type3F_DamageEffect7_8013F058(z, 1);
        }
    }
}

void ZakoAI_Type3F_CheckHit_8013F4B4(Zako *z) {
    CollisionShape *shape;

    if ((z->contact >> 28) != CONTACT_HIT_BY_ATTACK) {
        return;
    }

    if (z->life == 0) {
        return;
    }

    if (z->state == ZAKO_T3F_STATE_HIT_TAKEOFF) {
        return;
    }

    shape = Collision_GetShape_800721D0((u16)z->contact & CONTACT_NODE_MASK);

    if (Collision_GetType_80072214((u16)z->contact & CONTACT_NODE_MASK) != 2 && Zako_PlayerBehind_80056734(z, 0xB4, 0, 0) != 0) {
        z->unk8F = 0;
        z->turnSpeed = 0x5B;
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
        ZakoAI_Type3F_StopLoopSE_8013E8C4(z);

        if (z->life != 0) {
            z->state = ZAKO_T3F_STATE_HIT;
            z->anim = z->hitAnim;
            z->animFrame = z->animTable[z->anim].start;
            z->prevAnim = z->anim;
        } else {
            z->state = ZAKO_T3F_STATE_DEATH;
            Obj_Countdown_800558AC(z, 0x1E);
            z->kbMode = ZAKO_KB_NONE;
        }

        Obj_TurnToward_8005687C(z, (z->posX - D_800EC2A0_player.posX), (z->posZ - D_800EC2A0_player.posZ), 0, 0x1000);
        return;
    }

    Sound_PlaySE_800878D0(0x67);
    Zako_SpawnDeflectSparks_8005746C(z, (*(u16 *)&shape->x - z->posX), (z->posY - *(u16 *)&shape->y), (*(u16 *)&shape->z - z->posZ));
}

void ZakoAI_Type3F_FellOff_8013F660(Zako *z) {
    if (z->state != ZAKO_T3F_STATE_FELL_RISE) {
        z->state = ZAKO_T3F_STATE_FELL_RISE;
        z->anim = 3;
        z->animFrame = z->animTable[3].start;
        z->velZ = 0;
        z->velY = 0;
        z->velX = 0;
        Zako_SetTypeModel_80052058(z, 0x3F);
        z->kbMode = ZAKO_KB_NONE;
        z->turnSpeed = 0x5B;
        z->posY = z->homeY + 0x538;
        ZakoAI_Type3F_StartJump_8013EB94(z, 5);
        Obj_TurnToward_8005687C(z, z->homeX - z->posX, z->homeZ - z->posZ, 0, z->turnSpeed);
        Obj_Countdown_800558AC(z, 0x14);
    }
}

void ZakoAI_Type3F_StartDash_8013F724(Zako *z, s32 speed) {
    z->unkA8 = speed * 8;
    z->flags.w &= 0xFFFEFFFF;
    Obj_PlaySE_80055424(z, 0xA8);
}

s32 ZakoAI_Type3F_Dash_8013F760(Zako *z, s16 decel) {
    s32 speed;

    if (Zako_StepSpeedRamp_80056DE4(z, 0, 0, decel) != 0) {
        return 1;
    }

    speed = ((u16)z->unkA8 << 0x10) >> 0x13;
    z->posX = z->posX + ((z->dir.vx * speed) >> 0xC);
    z->posZ = z->posZ + ((z->dir.vz * speed) >> 0xC);

    if (speed >= 0xB) {
        ZakoAI_Type3F_EffectPair_8013EC78(z, 0xB4, 0x32, 0, (void *)5);
    }

    return 0;
}

// Called through a cast where the bytes need it: calls that read an s32 return value.
void ZakoAI_Type3F_GrabHitSphere_8013F80C(Zako *z) {
    s32 attach;

    attach = z->attach0;
    Effect_DrawTexturedSphere_8006E614((SVECTOR *)attach, 0xC8, 4, 0x645050);
    Zako_AddGrabHitSphere_80058344(PTOI(s32, z), (Vec3s *)attach, 0xC8);
}

void ZakoAI_Type3F_DeathBursts_8013F860(Zako *z) {
    Vec3s pos;
    s32 angle;
    s32 t;

    if ((D_800EC410_game.frame == (D_800EC410_game.frame / 5) * 5) || (D_800EC410_game.frame == (D_800EC410_game.frame / 17) * 17)) {
        t = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) << 12) / 510;
        angle = (z->heading + t + 0xC00) % 0x1000;
        pos.x = z->posX + ((rcos(angle) << 8) >> 12);
        pos.y = z->posY - (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 9) + 0xFA);
        pos.z = z->posZ + ((rsin(angle) << 8) >> 12);
        Effect_Spawn_80069918(EFFECT_EXPLOSION, &pos);
        Obj_PlaySE_80055424(z, 0x4D);
    }
}

// Called through a cast where the bytes need it: calls that read an s32 return value.
void ZakoAI_Type3F_SpikeInTerritory_8013F9C0(Zako *z, s32 margin) {
    Player_WithinXZ_80057114(z->homeX, z->homeZ, z->areaRadius + margin); // its v0 is the result Update reads
}

void ZakoAI_Type3F_LoadShotModel_8013F9F4(void *z) {
    ZakoAI_Type3F_LoadModelAtZako_8013D168(z, (Thing *)D_80141F90_type3FShellModel, (void *)0xA0);
    ZakoAI_Type3F_InitShots_8013DB38();
}

void ZakoAI_Type3F_Init_8013FA24(Zako *z) {
    s32 t;

    z->shadowSize = 0xC8;
    z->turnSpeed = 0x5B;
    z->life = 0x14;
    z->radius = 0xC8;
    z->weight = 0xA;
    z->height = 0x2BC;
    z->attack = 0x800;
    // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
    z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
    z->hitAnim = 1;
    z->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    z->drops = 6;
    z->flags.bits.b24 = 1;
    z->flags.w |= ZAKO_FLAG_HAS_ATTACH;
    z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 0x16, 0x14E));
    z->searchRadius = 0x320;
    z->loopSE = -1;
    z->pathIdx = 1;
    D_80142000_hitSphereCooldown = 0;
    z->flags.w &= ~ZAKO_FLAG_PATH_BACK;
    t = z->pathLen;
    z->flags.w &= ~ZAKO_FLAG_HITTABLE;

    if (t != 0) {
        Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
        Zako_FacePathPoint_8005868C(z, 1);
    }

    ZakoAI_Type3F_LoadShotModel_8013F9F4(z);
}

// ZAKO type 0x3F (level 21, rooms 0x3B-0x3E): 20 life, hurt only from behind; dashes (SE 0xA8), grabs Spike (attack 0xB00) and carries him toward home, then throws him and he lands hurt (seen in game, with its chase state forced), jumps on jets (loop SE 0x7065) and stomps (SE 0x95), fires shell pairs; dies in 6 debris pieces.
void ZakoAI_Type3F_Update_8013FB34(Zako *a) {
    s32 t;
    s32 y;
    s32 d;
    s32 m;
    u16 u0;

    if (((a->flags.w >> 3) & 1) == 0) {
        ZakoAI_Type3F_Init_8013FA24(a);
        a->state = ZAKO_T3F_STATE_WAIT;
        a->anim = 9;
        a->animFrame = a->animTable[9].start;
        a->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(a, a->radius);

    if (a->monkeySignal == ZAKO_SIGNAL_MONKEY_RESTORE) {
        Zako_Kill_80051EB8(a, 1);
        return;
    }

    if (a->kbMode != ZAKO_KB_NONE) {
        ZakoAI_Type3F_KnockbackBlink_8013F010(a);
        return;
    }

    switch (a->state) {
    case ZAKO_T3F_STATE_WAIT:
        Zako_WalkSnap_80055480(a);

        if (Zako_IsPlayerOutOfRange_8005656C(a, a->homeX, a->posY, a->homeZ, a->areaRadius) == 0 && D_800EC2A0_player.posY - a->posY < 0xC8) {
            a->state = ZAKO_T3F_STATE_DASH;
            a->anim = 9;
            a->animFrame = a->animTable[9].start;
            ZakoAI_Type3F_StartDash_8013F724(a, 0x55);
            a->flags.w &= ~1;
        }
        break;
    case ZAKO_T3F_STATE_DASH:
        if (ZakoAI_Type3F_Dash_8013F760(a, -0xA) != 0) {
            a->state = ZAKO_T3F_STATE_DASH_END;
            a->anim = 0xA;
            a->animFrame = a->animTable[0xA].start;
            a->flags.w &= ~1;
        } else {
            ZakoAI_Type3F_DashHitSphere_8013EEA8(a);
        }
        break;
    case ZAKO_T3F_STATE_DASH_END:
        ZakoAI_Type3F_SideEffectAnim_8013ED7C(a);
        Zako_ChasePlayer_80055C20(a, 8);
        Zako_WalkSnap_80055480(a);

        if (a->animFrame >= a->animTable[a->anim].end) {
            a->state = ZAKO_T3F_STATE_CHASE;
            a->anim = 0;
            a->animFrame = a->animTable[0].start;
        }
        break;
    case ZAKO_T3F_STATE_CHASE:
        if ((a->animFrame - a->animTable[a->anim].start) % ((a->animTable[a->anim].end - a->animTable[a->anim].start) / 2) == 2) {
            Obj_PlaySE_80055424(a, 0xA9);
            Zako_ShakeCamera_800553EC(a, CAMERA_SHAKE_SMALL);
        }

        if (Zako_IsOutsideArea_80055390(a, -0x64) != 0) {
            if (((s32 (*)(Zako *, s32))ZakoAI_Type3F_SpikeInTerritory_8013F9C0)(a, 0) != 0) {
                Zako_WalkToXZ_80055AC0(a, a->homeX, a->homeZ, 8);
            } else {
                a->state = ZAKO_T3F_STATE_LEFT_AREA;
                a->anim = 0xA;
                a->animFrame = a->animTable[0xA].end - 1;
                a->turnSpeed = 0x5B;
            }
        } else {
            Zako_ChasePlayer_80055C20(a, 8);

            if (Zako_SeesPlayer_800567D8(a, 0xB4, 0, 0) != 0) {
                if (Zako_IsPlayerOutOfRange_8005656C(a, a->posX, a->posY, a->posZ, 0x400) != 0) {
                    a->state = ZAKO_T3F_STATE_CHARGE_WINDUP;
                    a->anim = 0xA;
                    a->animFrame = a->animTable[0xA].end - 1;
                    a->turnSpeed = 0x5B;
                    Obj_Countdown_800558AC(a, 0x3C);
                } else if (Zako_SeesPlayer_800567D8(a, 0x78, 0x804, 0x200) != 0) {
                    a->state = ZAKO_T3F_STATE_GRAB;
                    a->anim = 6;
                    a->turnLeft = 0;
                    a->flags.w &= ~1;
                    a->animFrame = a->animTable[6].start;
                    Obj_PlaySE_80055424(a, 0x53);
                }
            }
        }

        Zako_WalkSnap_80055480(a);
        break;
    case ZAKO_T3F_STATE_CHARGE_WINDUP:
        if (a->anim == 0xA) {
            Zako_TurnToPlayer_8005698C(a);
            a->animFrame -= 3;
            if (a->animFrame < a->animTable[a->anim].start + 0x14) {
                a->anim = 9;
                a->animFrame = a->animTable[9].start;
                Obj_PlaySE_80055424(a, 0x37);
            }
        } else {
            if (a->countdown >= 0x15) {
                Zako_TurnToPlayer_8005698C(a);
            }

            if (Obj_Countdown_800558AC(a, -1) == 0) {
                a->state = ZAKO_T3F_STATE_CHARGE;
                ZakoAI_Type3F_StartDash_8013F724(a, 0x82);
                a->turnLeft = 0;
            }
        }
        break;
    case ZAKO_T3F_STATE_CHARGE:
        if (Zako_IsOutsideArea_80055390(a, 0) != 0 || ZakoAI_Type3F_Dash_8013F760(a, -0x1E) != 0) {
            a->state = ZAKO_T3F_STATE_CHARGE_END;
            a->radius = 0xC8;
            Obj_Countdown_800558AC(a, 0x5A);
        }
        break;
    case ZAKO_T3F_STATE_CHARGE_END:
        switch (a->anim) {
        case 9:
            ZakoAI_Type3F_SideEffectAnim_8013ED7C(a);

            if (Obj_Countdown_800558AC(a, -1) == 0) {
                if (((s32 (*)(Zako *, s32))ZakoAI_Type3F_SpikeInTerritory_8013F9C0)(a, 0) != 0) {
                    a->anim = 0xA;
                    a->animFrame = a->animTable[0xA].start;
                } else {
                    a->state = ZAKO_T3F_STATE_FIRE_SHELLS;
                }
            }
            break;
        case 10:
            if (++a->animFrame >= a->animTable[a->anim].end) {
                a->state = ZAKO_T3F_STATE_JUMP_WINDUP;
                a->anim = 3;
                a->animFrame = a->animTable[3].start;
                ZakoAI_Type3F_StartJump_8013EB94(a, 2);
            }
            break;
        }
        break;
    case ZAKO_T3F_STATE_LEFT_AREA:
        Zako_TurnToPlayer_8005698C(a);
        a->animFrame -= 3;
        if (a->animFrame < a->animTable[a->anim].start + 0x14) {
            a->anim = 9;
            a->animFrame = a->animTable[9].start;
            a->state = ZAKO_T3F_STATE_FIRE_SHELLS;
        }
        break;
    case ZAKO_T3F_STATE_FIRE_SHELLS:
        Zako_TurnToPlayer_8005698C(a);

        switch (a->anim) {
        case 9:
            m = D_800EC410_game.frame % 60;

            if (((s32 (*)(Zako *, s32))ZakoAI_Type3F_SpikeInTerritory_8013F9C0)(a, 0) != 0) {
                a->anim = 0xA;
                a->animFrame = a->animTable[0xA].start;
            } else if (((s32 (*)(Zako *, s32))ZakoAI_Type3F_SpikeInTerritory_8013F9C0)(a, 0) == 0) {
                if (m == 0) {
                    ZakoAI_Type3F_FirePair_8013EE38(a, 0x122);
                } else if (m < 0xA) {
                    ZakoAI_Type3F_SideEffectStep_8013ED10(a, m);
                }
            }
            break;
        case 10:
            if (a->animFrame >= a->animTable[a->anim].end) {
                a->state = ZAKO_T3F_STATE_CHASE;
                a->anim = 0;
                a->animFrame = a->animTable[0].start;
            }
            break;
        }
        break;
    case ZAKO_T3F_STATE_JUMP_WINDUP:
        if (a->animTable[a->anim].end - 5 < a->animFrame) {
            Obj_ApplyVelocity_80055510(a);
            ZakoAI_Type3F_JetEffect_8013E9D8(a);
            a->velY += 2;
            Obj_TurnToward_8005687C(a, D_800EC2A0_player.posX - a->posX, D_800EC2A0_player.posZ - a->posZ, 0, a->turnSpeed);
        }

        if (a->animFrame >= a->animTable[a->anim].end) {
            a->state = ZAKO_T3F_STATE_JET_RISE;
            a->anim = 4;
            a->animFrame = a->animTable[4].start;
            Obj_PlaySE_80055424(a, 0x8D);
            ZakoAI_Type3F_StartLoopSE_8013E884(a);
        }
        break;
    case ZAKO_T3F_STATE_JET_RISE:
        Obj_TurnToward_8005687C(a, D_800EC2A0_player.posX - a->posX, D_800EC2A0_player.posZ - a->posZ, 0, a->turnSpeed);
        ZakoAI_Type3F_JetEffect_8013E9D8(a);
        Obj_ApplyVelocity_80055510(a);
        a->velY += 2;
        if (a->velY >= 0) {
            Obj_Countdown_800558AC(a, 0x2D);
            a->state = ZAKO_T3F_STATE_JET_HOVER;
            a->velZ = 0;
            a->velY = 0;
            a->velX = 0;
        }
        break;
    case ZAKO_T3F_STATE_JET_HOVER:
        Zako_ClampAnimFrame_800570F4(a, a->animTable[a->anim].end);

        if (a->countdown != 0) {
            ZakoAI_Type3F_JetEffect_8013E9D8(a);

            if (a->countdown >= 0xB) {
                Obj_TurnToward_8005687C(a, D_800EC2A0_player.posX - a->posX, D_800EC2A0_player.posZ - a->posZ, 0, a->turnSpeed);
            } else if (a->countdown == 0xA) {
                ZakoAI_Type3F_FirePair_8013EE38(a, 0x1A4);
            } else if (a->countdown >= 6) {
                ZakoAI_Type3F_SideEffectStep_8013ED10(a, 0xA - a->countdown);
            }
        } else {
            ZakoAI_Type3F_StopLoopSE_8013E8C4(a);
        }

        if (Obj_Countdown_800558AC(a, -1) == 0) {
            a->velY += 7;
            y = Zako_GetGroundY_80056C78(a, 0, 0, 0);
            if (y < a->posY + a->velY) {
                a->posY = y;
                a->state = ZAKO_T3F_STATE_STOMP_LAND;
                a->anim = 5;
                a->animFrame = a->animTable[5].start;
                Obj_PlaySE_80055424(a, 0x95);
                Zako_ShakeCamera_800553EC(a, CAMERA_SHAKE_SMALL);
            } else {
                a->posY += a->velY;
            }
        }
        break;
    case ZAKO_T3F_STATE_HIT:
        Zako_SetTypeModel_80052058(a, 0x3F);
        ZakoAI_Type3F_StartJump_8013EB94(a, 5);
        a->state = ZAKO_T3F_STATE_HIT_TAKEOFF;
        a->contact = 0;
        break;
    case ZAKO_T3F_STATE_HIT_TAKEOFF:
        if (a->animTable[a->anim].end - 5 < a->animFrame) {
            a->posY += a->velY;
            a->velY += 5;
        }

        if (a->animFrame >= a->animTable[a->anim].end) {
            a->state = ZAKO_T3F_STATE_HIT_LEAP_HOME;
            a->anim = 4;
            a->animFrame = a->animTable[4].start;
            Obj_PlaySE_80055424(a, 0x8D);
            a->radius = 1;
        }
        break;
    case ZAKO_T3F_STATE_HIT_LEAP_HOME:
        Zako_WalkToXZ_80055AC0(a, a->homeX, a->homeZ, 0x1E);
        Obj_ApplyVelocity_80055510(a);
        a->velY += 5;
        Zako_AddHitSphere_8005815C(a, 0xC8, a->posX, a->posY - 0x15E, a->posZ, 0x801, 0x201);

        if (a->animFrame >= a->animTable[a->anim].end) {
            a->state = ZAKO_T3F_STATE_STOMP_LAND;
            a->anim = 5;
            a->animFrame = a->animTable[5].start;
            Obj_PlaySE_80055424(a, 0x95);
            Zako_ShakeCamera_800553EC(a, CAMERA_SHAKE_SMALL);
            Zako_WalkSnap_80055480(a);
            ZakoAI_Type3F_LandEffect_8013E908(a);
        }
        break;
    case ZAKO_T3F_STATE_STOMP_LAND:
        if (a->animFrame >= a->animTable[a->anim].end) {
            a->state = ZAKO_T3F_STATE_CHASE;
            a->anim = 0;
            a->animFrame = a->animTable[0].start;
            a->radius = 0xC8;
        }
        break;
    case ZAKO_T3F_STATE_GRAB:
        u0 = a->animTable[a->anim].start;
        if (a->animFrame > u0 + 0x14 && a->animFrame < u0 + 0x18) {
            if (a->animFrame == u0 + 0x15) {
                Obj_PlaySE_80055424(a, 0x6D);
            }

            a->radius = 1;

            if (Zako_PopHitResult_8005830C(a, 0) == CONTACT_ATTACK_LANDED) {
                a->flags.w |= 1;
            }

            a->hit[0] = ((s32 (*)(Zako *))ZakoAI_Type3F_GrabHitSphere_8013F80C)(a);
        } else if (a->flags.w & 1) {
            ZakoAI_Type3F_GrabHitSphere_8013F80C(a);
        }

        d = Zako_GetGroundY_80056C78(a, a->velX, 0, a->velZ);
        if ((a->posY - d >= 0 ? a->posY - d : -(a->posY - d)) < 0xC8) {
            Zako_WalkSnap_80055480(a);
        }

        if (a->animFrame >= a->animTable[a->anim].end) {
            if ((a->flags.w & 1) && D_800EC410_game.playerMode == PLAYER_MODE_GRABBED) {
                a->state = ZAKO_T3F_STATE_CARRY;
                a->anim = 7;
                a->animFrame = a->animTable[7].start;
                a->turnSpeed = 0x5B;
            } else {
                a->state = ZAKO_T3F_STATE_CHASE;
                a->anim = 0;
                a->animFrame = a->animTable[0].start + 0x14;
                a->radius = 0xC8;
                a->turnSpeed = 0x16;
            }

            a->flags.w &= ~1;
        }
        break;
    case ZAKO_T3F_STATE_CARRY:
        Obj_TurnToward_8005687C(a, a->homeX - a->posX, a->homeZ - a->posZ, 0, a->turnSpeed);
        ZakoAI_Type3F_GrabHitSphere_8013F80C(a);

        if (a->animFrame >= a->animTable[a->anim].end) {
            a->state = ZAKO_T3F_STATE_THROW;
            a->velY = 0;
            a->anim = 8;
            a->animFrame = a->animTable[8].start;
        }
        break;
    case ZAKO_T3F_STATE_THROW:
        u0 = a->animTable[a->anim].start;
        if (a->animFrame < u0 + 0x14) {
            ZakoAI_Type3F_GrabHitSphere_8013F80C(a);
        } else if (a->animFrame == u0 + 0x20) {
            Zako_AddHitSphere_8005815C(a, 0x12C, a->posX + ((a->dir.vx * 25) >> 9), a->posY - 0x190, a->posZ + ((a->dir.vz * 25) >> 9), 0x801, 0x204);
        }

        if (a->animFrame >= a->animTable[a->anim].end) {
            a->radius = 0xC8;
            a->state = ZAKO_T3F_STATE_CHASE;
            a->anim = 0;
            a->animFrame = a->animTable[0].start;
        }
        break;
    case ZAKO_T3F_STATE_FELL_RISE:
        if (Obj_Countdown_800558AC(a, -1) == 0) {
            Obj_ApplyVelocity_80055510(a);
            ZakoAI_Type3F_JetEffect_8013E9D8(a);

            if (a->posY < a->homeY - 0x400) {
                Zako_WalkToXZ_80055AC0(a, a->homeX, a->homeZ, 0x50);
                a->state = ZAKO_T3F_STATE_FELL_DROP;
            }
        }
        break;
    case ZAKO_T3F_STATE_FELL_DROP:
        Zako_ClampAnimFrame_800570F4(a, a->animTable[a->anim].end);

        if (Obj_Countdown_800558AC(a, -1) == 0) {
            a->velY += 7;
            t = Zako_GetGroundY_80056C78(a, 0, 0, 0);
            if (t < a->posY + a->velY) {
                a->posY = t;
                a->state = ZAKO_T3F_STATE_STOMP_LAND;
                a->anim = 5;
                a->animFrame = a->animTable[5].start;
                Obj_PlaySE_80055424(a, 0x95);
                Zako_ShakeCamera_800553EC(a, CAMERA_SHAKE_SMALL);
            } else {
                Zako_WalkToXZ_80055AC0(a, a->homeX, a->homeZ, 0x50);
                Obj_ApplyVelocity_80055510(a);
            }
        }
        break;
    case ZAKO_T3F_STATE_DEATH:
        if (a->countdown < 0x14) {
            ZakoAI_Type3F_DeathBursts_8013F860(a);

            if (a->animTable[a->anim].start + 2 < a->animFrame) {
                a->animFrame = a->animTable[a->anim].start;
            }
        } else {
            a->animFrame--;

            if (a->countdown == 0x14) {
                a->anim = 2;
                a->animFrame = a->animTable[2].start;
            }
        }

        if (Obj_Countdown_800558AC(a, -1) == 0) {
            ZakoAI_Type3F_Explode_8013EADC(a);
        }
        break;
    case ZAKO_T3F_STATE_EXPLODED:
        ZakoAI_Type3F_UpdateDebris_8013E674(a);

        if (Obj_Countdown_800558AC(a, -1) == 0) {
            Zako_Kill_80051EB8(a, 1);
        }
        break;
    }

    ZakoAI_Type3F_AddBodyHitSphere_8013EF34(a);
    ZakoAI_Type3F_DamageEffect_8013F3A4(a);
    ZakoAI_Type3F_CheckHit_8013F4B4(a);
}

// ---- Mechanisms -----------------------------------------------------------

// Mechanism fields as Mechanism_ObjHazardUpdate_80140BD0 uses them:
//   unk8 (mode): push direction mode for Mechanism_HazardBox_80091E04; modes 0-1 skip when the room object's sizeX < 0x40, modes 2-3 when its sizeZ < 0x40
s32 Mechanism_ObjHazardUpdate_80140BD0(Mechanism *e) {
    Box box;
    RoomObj *obj;
    s16 t;

    obj = D_800EC410_game.roomObjs + e->roomObj;
    obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    t = e->unk8;
    if (t >= 0) {
        if (t < 2) {
            if (obj->sizeX < 0x40) {
                return 0;
            }
        } else if (t < 4) {
            if (obj->sizeZ < 0x40) {
                return 0;
            }
        }
    }

    box.x = obj->x;
    box.y = obj->y + 0x20;
    box.z = obj->z;
    box.sizeX = obj->sizeX + 0x60;
    box.sizeY = obj->sizeY + 0x40;
    box.sizeZ = obj->sizeZ + 0x60;
    Mechanism_HazardBox_80091E04(e->unk8, (struct HazardArea *)&box, 0x80);
    return 0;
}

// Mechanism fields as Mechanism_CountMoveInit_80140CDC uses them:
//   roomObj: 22 roomObjs[it]
//   unk6 (holdTimer): hold countdown (state 1), zeroed at init (:32)
//   unk8 (watchEntry): spawn entry whose count the level follows (:35-37)
//   unkA (threshold): count at which the level stops and holds; also written into the watched entry's unk6 (:37)
//   unk12 (level): current level, zeroed at init (:33); Update: y = baseY + levelStepY * level
//   unk16 (loopSE): Sound_PlayLooped handle for SE 0x7F, -1 = none (:34; Update :83-90)
int Mechanism_CountMoveInit_80140CDC(Mechanism *task)
{
    RoomObj *object = &D_800EC410_game.roomObjs[task->roomObj];
    short x = object->x;
    short y = object->y;
    short z = object->z;
    Mechanism *entry;

    object->baseX = x;
    object->baseY = y;
    object->baseZ = z;
    task->state = COUNTMOVE_FOLLOW;
    task->unk6 = 0;
    task->unk12 = 0;
    task->unk16 = -1;

    if (task->unk8 >= 0) {
        entry = &D_800EC410_game.mechanisms[task->unk8];
        entry->unk6 = task->unkA;
    }

    return 0;
}

// A platform whose height (up or down, by the sign of levelStepY) follows another entry's count: y = baseY + levelStepY * level, level capped at threshold and held there until holdTimer (from holdFrames) runs below 0, then lowered by decayStep per frame until it meets the count again (or 0); loops SE 0x7F while level > 0.
// Mechanism fields as Mechanism_CountMoveUpdate_80140D60 uses them:
//   state: 0 follow the count, 1 hold at threshold, 2 decay by decayStep
//   unk6 (holdTimer): hold countdown at the threshold level (state 1); state 2 when < 0
//   unk8 (watchEntry): spawn entry whose count the platform's level follows (-1 = none, count 0)
//   unkA (threshold): count at which the level stops (clamped to it) and holds for holdFrames; Init writes it into the watched entry's unk6
//   unkC (holdFrames): hold length, loaded into holdTimer when the level reaches threshold
//   unkE (decayStep): amount level drops per frame in state 2 (and on the frame the count falls below level in state 0, :47)
//   unk10 (levelStepY): y offset per level: y = baseY + levelStepY * level (added to y, which grows down; sign not shown)
//   unk12 (level): current level (follows the watched count, clamped to threshold, 0 = rest); y = baseY + levelStepY * level
//   unk16 (loopSE): Sound_PlayLooped handle of the SE 0x7F loop, -1 = none
s32 Mechanism_CountMoveUpdate_80140D60(Mechanism *e) {
    RoomObj *obj;
    Mechanism *pb;
    s32 count;
    u16 level;

    count = 0;
    obj = &D_800EC410_game.roomObjs[e->roomObj];

    if (e->unk8 >= 0) {
        pb = &D_800EC410_game.mechanisms[e->unk8];
        count = pb->unk16;
    }

    switch (e->state) {
    case COUNTMOVE_FOLLOW:
        level = e->unk12;

        if (count < e->unk12) {
            e->state = COUNTMOVE_RETURN;
            e->unk12 = level - e->unkE;
        } else {
            e->unk12 = count;

            if (count >= e->unkA) {
                e->unk12 = e->unkA;
                e->state = COUNTMOVE_HELD;
                e->unk6 = e->unkC;
            }
        }
        break;
    case COUNTMOVE_HELD:
        e->unk6 = e->unk6 - 1;
        if (e->unk6 < 0) {
            e->state = COUNTMOVE_RETURN;
        }
        break;
    case COUNTMOVE_RETURN:
        e->unk12 = e->unk12 - e->unkE;
        if (e->unk12 < count) {
            e->unk12 = count;

            if (count >= e->unkA) {
                e->unk12 = e->unkA;
                e->state = COUNTMOVE_HELD;
                e->unk6 = e->unkC;
            } else {
                e->state = COUNTMOVE_FOLLOW;
            }
        } else if (e->unk12 < 0) {
            e->unk12 = 0;
            e->state = COUNTMOVE_FOLLOW;
        }
        break;
    }

    if (e->unk12 > 0) {
        if (e->unk16 < 0) {
            e->unk16 = Sound_PlayLooped_800879B8(1, 0x7F);
        } else {
            // Called through a cast where the bytes need it: calls that pass a pointer as an integer (or the reverse); calls that read an s32 return value.
            ((s32 (*)(s32, s32, s32, RoomObj *))Sound_SetSEPosVolume_80087C0C)(0x7F, e->unk16, 0x1800, obj);
        }
    } else {
        if (e->unk16 >= 0) {
            Sound_StopSE_80088144(0x7F, e->unk16);
            e->unk16 = -1;
        }
    }

    obj->y = obj->baseY + e->unk10 * e->unk12;

    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].posY = obj->baseY + e->unk10 * e->unk12;
    }

    return 0;
}

// Mechanism fields as Mechanism_DelayedMoverInit_80140F9C and Mechanism_DelayedMoverUpdate_80141090 use them:
//   state: DELAYEDMOVER_WAIT, then DELAYEDMOVER_RUN (shown and moving)
//   unk6 (timer): frames counted up in state 0; past delay the model is shown and the object runs
//   unk8 (delay): frames before the model appears (areaMask 0xFFFF) and the room object switches to mode 2 (running)
s32 Mechanism_DelayedMoverInit_80140F9C(Mechanism *e) {
    RoomObj *obj;
    s32 i;
    s16 model;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    model = e->unkC;
    e->state = DELAYEDMOVER_WAIT;
    e->unk6 = 0;
    obj->model = model;
    if (model >= 0) {
        D_800B4E24_roomModels[model].areaMask = 0;
    }

    for (i = 0; i < e->unkA; i++) {
        Mechanism_DelayedMoverUpdate_80141090(e);

        if ((obj->flags & ROOMOBJ_MODE_MASK) != ROOMOBJ_MODE_LINKS_ONLY) {
            Mechanism_MoverPathStep_80141134(obj);
        }
    }

    return 0;
}

s32 Mechanism_DelayedMoverUpdate_80141090(Mechanism *e) {
    RoomObj *obj;
    s16 model;
    u16 count;

    obj = D_800EC410_game.roomObjs + e->roomObj;

    if (e->state == DELAYEDMOVER_WAIT) {
        count = e->unk6 + 1;
        e->unk6 = count;

        if (e->unk8 < (s16)count) {
            e->state = DELAYEDMOVER_RUN;
            model = obj->model;
            if (model >= 0) {
                D_800B4E24_roomModels[model].areaMask = 0xFFFFU;
            }

            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        }
    }

    return 0;
}

s32 Mechanism_MoverPathStep_80141134(RoomObj *obj) {
    PathNode *node;
    RoomModel *bones;
    s32 denom;
    s16 fr;
    s16 x;
    s16 y;
    s16 z;
    s16 next;

    if (obj->unk22 < 0) {
        return 0;
    }

    node = &(D_800EC410_game.pathNodes)[obj->unk22];
    fr = obj->phase;
    denom = node->duration * 2;
    x = obj->baseX + fr * (node->x - obj->baseX) / denom;
    y = obj->baseY + fr * (node->y - obj->baseY) / denom;
    z = obj->baseZ + fr * (node->z - obj->baseZ) / denom;

    if (obj->model >= 0) {
        bones = D_800B4E24_roomModels;
        bones[obj->model].posX = x;
        bones[obj->model].posY = y;
        bones[obj->model].posZ = z;
    }

    obj->x = x;
    obj->y = y;
    obj->z = z;
    obj->areaMask = RoomObj_AreaMask_80088ACC(obj);
    obj->phase = obj->phase + 1;
    obj->unk32 = obj->unk32 + 1;

    if (obj->phase >= node->duration * 2) {
        obj->phase = 0;
        next = node->next;
        obj->unk22 = next;

        if ((D_800EC410_game.pathNodes)[next].duration <= 0) {
            obj->baseX = (D_800EC410_game.pathNodes)[obj->unk22].x;
            obj->baseY = (D_800EC410_game.pathNodes)[obj->unk22].y;
            obj->baseZ = (D_800EC410_game.pathNodes)[obj->unk22].z;
            obj->unk22 = (D_800EC410_game.pathNodes)[obj->unk22].next;
            obj->unk32 = 0;
        } else {
            obj->baseX = node->x;
            obj->baseY = node->y;
            obj->baseZ = node->z;
        }
    }

    return 0;
}

// MechanismList fields as Mechanism_StepHideUpdate_801413D8 uses them:
//   state: STEPHIDE_* (Mechanism_DefaultInit_80090FA0 writes 0)
//   list (hideEntries): up to 7 spawn entries whose room objects are hidden (model areaMask 0, collision off) on the first step; -1 ends the list
// Its states, from the code only (not run: its one room, 0x3C, has no saved scene):
#define STEPHIDE_ARMED 0                // until Spike stands on its own room object (Player's floor object)
#define STEPHIDE_DONE 1                 // after that step hid up to 7 listed entries' objects (each one's
                                        // model areaMask 0 when it has a model; its flags' mode bits set to links
                                        // only and collision off): nothing more
s32 Mechanism_StepHideUpdate_801413D8(MechanismList *e) {
    s32 i;
    RoomObj *c;
    Mechanism *b;
    s16 idx;
    s32 id;

    id = e->roomObj;
    if ((e->state == STEPHIDE_ARMED) && (D_800EC2F8_playerFloorObj == id)) {
        for (i = 0; i < 7; i++) {
            idx = e->list[i];
            if (idx < 0) {
                break;
            }

            b = D_800F4410_gameHi.mechanisms + idx;
            c = D_800F4410_gameHi.roomObjs + b->roomObj;
            if (c->model >= 0) {
                D_800B4E24_roomModels[c->model].areaMask = 0;
            }

            c->flags = (c->flags & 0xFFF1) | ROOMOBJ_FLAG_NO_COLLISION | ROOMOBJ_MODE_LINKS_ONLY;
        }

        e->state = STEPHIDE_DONE;
    }

    return 0;
}

// Two-way path platform: each new step by Spike (D_800EC2F8_playerFloorObj = player.floorObj) sends it to the other end (state 0 -> 1 -> 2 -> 3 -> 0).
// Mechanism fields as Mechanism_RidePlatformUpdate_80141494 uses them:
//   state: 0 at start, 1 outward trip, 2 at the far end, 3 return trip
//   unk6 (riderLatch): set 1 when a trip starts, and a trip starts only while it is 0; cleared when the player stands on no room object; at the end of a trip set to whether he stands on it
//   unk8 (endSE): SE id played at the room object when a trip ends (-1 = none)
//   unkA (linked): spawn entry started with the platform (-1 = none): Mechanism_StartMove(linked, 1 or 3)
//   unkC (steps): the outward trip ends when the room object's path step counter (unk32) reaches steps * 2 + 1
//   unk10 (carryEntry): spawn entry moved along with the platform (-1 = none), via Mechanism_CarryLinked
//   unk12 (prevX): the room object's position at the last carry step (CarryLinked's prevPos)
//   unk14 (prevY): see prevX
//   unk16 (prevZ): see prevX
s32 Mechanism_RidePlatformUpdate_80141494(Mechanism *e) {
    s16 idx;
    RoomObj *obj;

    idx = e->roomObj;
    obj = &D_800EC410_game.roomObjs[idx];

    switch (e->state) {
    case RIDEPLATFORM_AT_START:
        if ((D_800EC2F8_playerFloorObj == idx) && (e->unk6 == 0)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            e->unk6 = 1;
            e->state = RIDEPLATFORM_TO_END;
            e->unk12 = obj->x;
            e->unk14 = obj->y;
            e->unk16 = obj->z;

            if (e->unkA >= 0) {
                Mechanism_StartMove_8014173C(e->unkA, 1);
            }

            D_80142320_platformLoopSE = (void *)Sound_PlayLooped_800879B8(0, 0xB3);
        } else if ((D_800EC2F8_playerFloorObj < 0) && (e->unk6 != 0)) {
            e->unk6 = 0;
        }
        break;
    case RIDEPLATFORM_TO_END:
        if (e->unk10 >= 0) {
            Mechanism_CarryLinked_80094C4C(e->unk10, (Vec3s *)obj, (Vec3s *)&e->unk12);
        }

        if (obj->unk32 >= ((e->unkC * 2) + 1)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            e->state = RIDEPLATFORM_AT_END;

            if (e->unk8 >= 0) {
                Sound_PlaySEAt_80087AF8(e->unk8, (Vec3u *)obj);
            }

            e->unk6 = (D_800EC2F8_playerFloorObj == e->roomObj);
            Sound_StopSE_80088144(0xB3, PTOI(s32, D_80142320_platformLoopSE));
        } else {
            Sound_SetSEPosVolume_80087C0C(0xB3, D_80142320_platformLoopSE, 0x1000, obj);
        }
        break;
    case RIDEPLATFORM_AT_END:
        if ((D_800EC2F8_playerFloorObj == idx) && (e->unk6 == 0)) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            e->state = RIDEPLATFORM_TO_START;
            e->unk6 = 1;
            e->unk12 = obj->x;
            e->unk14 = obj->y;
            e->unk16 = obj->z;

            if (e->unkA >= 0) {
                Mechanism_StartMove_8014173C(e->unkA, 3);
            }

            D_80142320_platformLoopSE = (void *)Sound_PlayLooped_800879B8(0, 0xB3);
        } else if ((D_800EC2F8_playerFloorObj < 0) && (e->unk6 != 0)) {
            e->unk6 = 0;
        }
        break;
    case RIDEPLATFORM_TO_START:
        if (e->unk10 >= 0) {
            Mechanism_CarryLinked_80094C4C(e->unk10, (Vec3s *)obj, (Vec3s *)&e->unk12);
        }

        if (obj->unk32 == 1) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            e->state = RIDEPLATFORM_AT_START;

            if (e->unk8 >= 0) {
                Sound_PlaySEAt_80087AF8(e->unk8, (Vec3u *)obj);
            }

            e->unk6 = (D_800EC2F8_playerFloorObj == e->roomObj);
            Sound_StopSE_80088144(0xB3, PTOI(s32, D_80142320_platformLoopSE));
        } else {
            Sound_SetSEPosVolume_80087C0C(0xB3, D_80142320_platformLoopSE, 0x1000, obj);
        }
        break;
    }

    return 0;
}

s32 Mechanism_StartMove_8014173C(s16 idx, s16 state) {
    Mechanism *e;
    RoomObj *obj;

    e = &D_800EC410_game.mechanisms[idx];
    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
    e->state = state;
    e->unk12 = obj->x;
    e->unk14 = obj->y;
    e->unk16 = obj->z;
    return 0;
}

s32 Mechanism_AmbientLoopsInit_801417C8(Unk801417C8 *e) {
    e->loopSEB0 = -1;
    e->loopSE7C = -1;
    return 0;
}

s32 Mechanism_AmbientLoopsUpdate_801417DC(Actor801417DC *e) {
    s32 slot;
    s32 slot2;

    slot = e->loopSEB0;
    if (slot >= 0) {
        if ((e->limitY < D_800EC2A0_player.posY) || (D_800EC2A0_player.posZ >= 0xE01)) {
            Sound_StopSE_80088144(0xB0, (s32)slot);
            e->loopSEB0 = -1;
        } else if (D_800EC2A0_player.posZ < 0x600) {
            Sound_ScaleSEVolume_80087C7C(0xB0, slot, 0x800, 0x800);
        } else {
            Sound_ScaleSEVolume_80087C7C(0xB0, slot, 0xE00 - D_800EC2A0_player.posZ, 0x800);
        }
    } else if ((D_800EC2A0_player.posY < e->limitY) && (D_800EC2A0_player.posZ < 0xE00)) {
        e->loopSEB0 = Sound_PlayLooped_800879B8(1, 0xB0);
    }

    slot2 = e->loopSE7C;
    if (slot2 >= 0) {
        if ((D_800EC2A0_player.posZ >= 0xE00) || (D_800EC2A0_player.posY < -0xB00)) {
            Sound_StopSE_80088144(0x7C, (s32)slot2);
            e->loopSE7C = -1;
        } else if (D_800EC2A0_player.posZ < 0x600) {
            Sound_ScaleSEVolume_80087C7C(0x7C, slot2, 0x800, 0x800);
        } else {
            Sound_ScaleSEVolume_80087C7C(0x7C, slot2, 0xE00 - D_800EC2A0_player.posZ, 0x800);
        }
    } else if ((D_800EC2A0_player.posY >= -0xAFF) || (D_800EC2A0_player.posZ < 0xE00)) {
        e->loopSE7C = Sound_PlayLooped_800879B8(1, 0x7C);
    }

    return 0;
}

s32 Mechanism_RandomSEUpdate_80141960(s32 self) {
    u32 rnd;

    if (D_800EC410_game.frame == (D_800EC410_game.frame / 10) * 10) {
        rnd = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = rnd;
        Sound_PlaySEAt_80087AF8(((rnd >> 8) & 3) + 0xB6, (Vec3u *)((RoomObj *)(self + 8)));
    }

    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x3B (D_800AF948_mechanismTables).
MechanismHandler D_80141C9C[] = {
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, Mechanism_ObjHazardUpdate_80140BD0, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, StepPlatform_Update_800944C0, 0 },
    { Mechanism_HideIfUnk8ZeroInit_80091768, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_800917DC, 0 },
    { (s32 (*)(Mechanism *))Mechanism_TouchTurnerInit_80090A88, (s32 (*)(Mechanism *))Mechanism_TouchTurnerUpdate_80090ADC, 0 },
    { Mechanism_CountMoveInit_80140CDC, Mechanism_CountMoveUpdate_80140D60, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, (s32 (*)(Mechanism *))Mechanism_RandomSEUpdate_80141960, 0 },
    { 0 },
};

// Room 0x3C (D_800AF948_mechanismTables).
MechanismHandler D_80141D14[] = {
    { (s32 (*)(Mechanism *))Mechanism_TouchTurnerInit_80090A88, (s32 (*)(Mechanism *))Mechanism_TouchTurnerUpdate_80090ADC, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { Pendulum_Init_80092B48, Pendulum_Update_80092BEC, 0 },
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, (s32 (*)(Mechanism *))HazardBox_Update_80091DD8, 0 },
    { Mechanism_CountMoveInit_80140CDC, Mechanism_CountMoveUpdate_80140D60, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, Mechanism_RidePlatformUpdate_80141494, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, (s32 (*)(Mechanism *))Mechanism_StepHideUpdate_801413D8, 0 },
    { (s32 (*)(Mechanism *))Mechanism_AmbientLoopsInit_801417C8, (s32 (*)(Mechanism *))Mechanism_AmbientLoopsUpdate_801417DC, 0 },
    { 0 },
};

// Room 0x3D (D_800AF948_mechanismTables).
MechanismHandler D_80141D80[] = {
    { Mechanism_DelayedMoverInit_80140F9C, Mechanism_DelayedMoverUpdate_80141090, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};
