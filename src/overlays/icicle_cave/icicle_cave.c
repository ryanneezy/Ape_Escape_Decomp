// icicle_cave.c: Icicle Cave's room code: its enemies, mechanisms and the boat, 0x8013D000-0x801417C4,
// ZakoAI_Type38_Leap_8013D000 .. IcicleCave_BoatIdle_8014163C in address order (62 functions). One of the
// developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs to
// the end of the overlay's code, where the data begins. Every object starts 16-aligned here,
// so only 20 of its function starts could begin an object unseen (16-aligned, no padding before them); the rodata
// order ties 5 of them to the functions before it and the other 15 show nothing either way, so it is one file as
// far as the layout shows. The file name is ours: no string in the overlay names a source file. One setting builds
// the whole file: GCC 2.8.1 -O2 -G0 with gas.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Ground_HeightAt_800433D0
#define DECLARES_RotMatrixYXZ
#include "ctx.h"
#include "player.h"
#include "zako.h"
#include "game.h"
#include "zakoshots.h"
#include "roomobj.h"
#include "roommodel.h"
#include "pad.h"
#include "vehicle.h"
#include "ottag.h"
#include "libgpu.h"
#include "sound.h"
#include "camera.h"
#include "debris.h"
#include "effect.h"
#include "matrix.h"
#include "collision.h"
#include "libgte.h"

// Declared as returning s32 (the definition returns s16): the shipped code in this file needs it.
s32 Ground_HeightAt_800433D0(s32 x, s32 y, s32 z, struct GroundSlope *out);

// Declared as taking r as s16 * (Sony's declaration in libgte.h: MATRIX *RotMatrixYXZ(SVECTOR *r, MATRIX *m)): the
// shipped code in this file needs it.
MATRIX *RotMatrixYXZ(s16 *r, MATRIX *m);

#define RND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

#define RAND0() (t = D_800AE9D0_rand1 * 5 + 1, D_800AE9D0_rand1 = t, t >> 8)

#define RAND1() (t = D_800AE9D2_rand2 * 5 + 1, D_800AE9D2_rand2 = t, t >> 8)

#define CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))

typedef struct Type40InitDebrisUnk88 {
    u8 pad[0x5C];
    s16 animFrame;                      // 0x5C animation frame posed by Model_PoseBones_800157A0 (zeroed)
    s16 unk5E;
    s16 unk60;                          // 0x60, where a Zako keeps SVECTOR dir (zako.h); InitDebris sets 0x60-0x66 to (0, 0, 0x1000, 3), but UpdateDebris turns the pieces with rotX..rotZ (RotMatrixYXZ) and nothing in this overlay reads 0x60-0x66
    s16 unk62;
    s16 unk64;                          // 0x64 (dir.vz in a Zako): 0x1000; the local passed is called scale but nothing in this overlay reads the field
    s16 unk66;                          // 0x66 (dir.pad in a Zako): 3; ZakoAI_Type26_LoadModelAtZako_8013DF78 also writes 3 there but then overwrites 0x60-0x67 with the source's dir (u60.blk copy)
    u8 pad68[0x20];
} Type40InitDebrisUnk88;

typedef struct {
    u8 pad0[0x14];
    MATRIX *boneMats;                       // 0x14 MATRIX * per bone
    u8 pad18[0xC];
    s32 x;                              // position x
    s32 y;                              // position y
    s32 z;                              // position z
    u8 pad30[0x40];
    s16 velX;                           // added to x each frame
    s16 velY;                           // added to y; +7 per frame, halved and negated on hitting the floor
    s16 velZ;                           // added to z each frame
    s16 spinX;                          // added to rotX each frame (mod 4096)
    s16 spinY;                          // added to rotY each frame
    s16 spinZ;                          // added to rotZ each frame
    s16 rotX;                           // rotation angles (&rotX is the SVECTOR for RotMatrixYXZ)
    s16 rotY;                           // rotY
    s16 rotZ;                           // rotZ
    u8 owner;                           // the bursting zako's slot (Zako.slot); no reader found
    u8 life;                            // frames left: 0x1E at the burst, -1 per frame; 0 = inactive
    s16 scale;                          // uniform ScaleMatrix factor (0x1000 = 1.0): 0x1000/(i%3+4)
    s16 floorY;                         // y the piece bounces on: the bursting zako's posY - 0x32
} Deb;

typedef struct Obj {
    u8 pad00[0x24];
    s32 posX;                           // 0x24 Zako.posX
    s32 posY;                           // 0x28 Zako.posY
    s32 posZ;                           // 0x2C Zako.posZ
    u8 pad30[0x2C];
    s16 animFrame;                      // 0x5C Zako.animFrame
    s16 unk5E;
    union {
        Bytes8 blk;
        struct {
            s16 a;
            s16 b;
            s16 c;
            s16 d;
        } h;
    } u60;
} Obj;

typedef struct {
    u16 magic;
    u8  unk2;                           // third magic byte: must be 0x46 'F' (".EF" with magic 0x452E)
    u8  unk3;
    u8  count;
    u8  unk5;
    u8  unk6;
    u8  unk7;
} EfHdr;

typedef struct {
    u16 unk0;
    u16 x;                              // 0x02 drop source position
    u16 y;                              // 0x04
    u16 z;                              // 0x06
    u16 unk8;
    u16 reload;                         // 0x0A wait in frames before the next drop (copied to the slot's reload); DripsUpdate counts it down only while no drop is falling or splashing, so it runs from the end of one drop to the start of the next
    u16 unkC;
    u16 unkE;
} EfEntry;

typedef struct {
    u16 x;                              // 0x00 current position (DripsUpdate Puff.x)
    u16 y;                              // 0x02 (Puff.y)
    u16 z;                              // 0x04 (Puff.z)
    s16 gy;                             // 0x06 ground height under the source (Ground_GetHeight); the drop lands there (Puff.gy)
    u16 sx;                             // 0x08 start position (Puff.sx)
    u16 sy;                             // 0x0A (Puff.sy)
    u16 sz;                             // 0x0C (Puff.sz)
    u8  active;                         // 0x0E 0 = waiting for timer (Puff.active)
    u8  unkF;
    u16 unk10;
    u16 unk12;
    u16 unk14;
    u16 unk16;
    s16 timer;                          // 0x18 frames until the next drop (Puff.timer)
    u16 reload;                         // 0x1A timer reload (Puff.reload)
    u16 unk1C;
    u16 unk1E;
} DripSlot;

typedef struct {
    s16 x, y, z;
    s16 gy;
    s16 sx, sy, sz;
    u8 active;
    u8 tick;
    s16 u10;
    s16 size;
    s16 u14;
    u8 phase;               // DRIP_PHASE_*
    u8 pad17;
    s16 timer;
    s16 reload;
    u8 u, v;
    u8 pad1E, pad1F;
} Puff;

// Puff.phase of a drip source (Mechanism_DripsUpdate_80140124; room 0x20's 31 sources at load, room 0x1E none): the
// same two phases as Raining Lake's copy, with a sound at the landing (from the code). Seen in RAM in room 0x20 with no
// input, cookies held at 5 by hand and the camera not held; sources 0-3 read, y grows down.
#define DRIP_PHASE_FALL 0               // from the source's start, 118, 83 and 82, 95 and 94, 130 VSyncs in whole runs
                                        // (sources 0-3); source 0 hung 68 VSyncs, then fell, 2,160 down in y to the
                                        // ground height on DRIP_PHASE_LANDED's first row (sources 1-3: 496, 1,008,
                                        // 2,800)
#define DRIP_PHASE_LANDED 1             // from the row the drop reached the ground height, 6 VSyncs in each of six
                                        // whole runs, then the source went inactive (the value left at 1 until its
                                        // next start)

typedef struct {
    s32 otz;
    s32 sxy;
} Scr;

typedef struct Box {
    s16 x;                              // box centre x = room object x
    s16 y;                              // box base y = room object y + 0x20 (y grows down: the box spans y - sizeY .. y)
    s16 z;                              // box centre z = room object z
    s16 sizeX;                          // half-width = room object sizeX + 0x60
    s16 sizeY;                          // height above y = room object sizeY + 0x40
    s16 sizeZ;                          // half-depth = room object sizeZ + 0x60
} Box;

typedef struct HwBlk {
    u8 pad00[0xA]; // 0x00
    u16 y;                              // area box y (Room_AreaAt output +0xA)
    u8 pad0C[4]; // 0x0C
    u16 sizeY;                          // area box sizeY (Room_AreaAt output +0x10)
} HwBlk;

typedef struct BoatIdleHwBlk {
    u8 pad00[0xA]; // 0x00
    u16 y;                              // area box y (Room_AreaAt output +0xA)
    u8 pad0C[4]; // 0x0C
    s16 sizeY;                          // area box sizeY (Room_AreaAt output +0x10)
} BoatIdleHwBlk;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
RingEffect D_80141850_type38LandRings[1] = {
    {
        { 0 }, -10, 0, 0, 16, 20, 0, 91, 0x7CAC, 40, 120, 31, 23, 15780000, { 0 }, 1183756, 0, 40, 60, 12, 0, 0, 0,
        0, 0,
    },
};
Deb D_80141950_type40Debris[16];
extern ShotModel D_80142270_type26ShotModel[];
extern ZakoType26Shot D_801421D0_type26Shots[];
extern s32 D_801422E0_type12ChaseMinY;
extern Puff D_801422E8_dripSources[];
extern u8 D_801426E8_dripCount;

static inline void setquad(PolyFT4Words *p, s16 x, s16 y, s16 w, s16 h) {
    p->xy0 = (y << 16) | (x & 0xFFFF);
    p->xy1 = (y << 16) | ((x + w) & 0xFFFF);
    p->xy2 = ((y + h) << 16) | (x & 0xFFFF);
    p->xy3 = ((y + h) << 16) | ((x + w) & 0xFFFF);
}

void ZakoAI_Type40_UpdateDebris_8013DB40(void);

// ---- Zako type 0x38 -------------------------------------------------------

void ZakoAI_Type38_Leap_8013D000(Zako *z) {
    s32 speed;

    z->velY = -(z->unkA8 + 7) * 11;

    if (z->unkA8 != 0) {
        speed = Vec_Length_80046638(D_800EC2A0_player.posX - z->posX, 0, D_800EC2A0_player.posZ - z->posZ) / 22;
    } else {
        speed = 17;
    }

    z->turnLeft = 0;
    z->unkDD = 0;
    z->flags.w = (z->flags.w | ZAKO_FLAG_BOUNCED) & ~ZAKO_FLAG_KB_WALL;
    z->velX = (z->dir.vx * speed) >> 12;
    z->velZ = (z->dir.vz * speed) >> 12;
    Obj_PlaySE_80055424(z, 0x68);
}

void ZakoAI_Type38_AddHitSphere_8013D0EC(Zako *z) {
    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xAA, z->posX, (z->rootTrans[1] - 0x78), z->posZ, 1, 0x202);
}

void ZakoAI_Type38_LandEffect_8013D144(Zako *z) {
    Vec3s pos;

    if (z->anim == 3 && z->animFrame == z->animTable[z->anim].start + 0x1F) {
        pos.x = z->posX;
        pos.y = Zako_GetGroundY_80056C78(z, 0, 0, 0);
        pos.z = z->posZ;
        Effect_SpawnRings_800702E4((SVECTOR *)&pos, D_80141850_type38LandRings, 1, 0, 0);
        Obj_PlaySE_80055424(z, 0x4B);
    }
}

// Called through a cast where the bytes need it: unprototyped calls (no argument conversions).
s32 ZakoAI_Type38_OnGround_8013D1E0(Zako *z) {
    return (u32)(z->animFrame - z->animTable[z->anim].start - 9) >= 0x17;
}

s32 ZakoAI_Type38_PlayerNearHome_8013D210(Zako *z) {
    return Player_WithinXZ_80057114(z->homeX, z->homeZ, z->areaRadius);
}

s32 ZakoAI_Type38_AtHome_8013D240(Zako *z) {
    s32 dx;
    s32 dz;

    dx = z->homeX - z->posX;
    dz = z->homeZ - z->posZ;
    return ((dx * dx) + (dz * dz)) < 0x121;
}

void ZakoAI_Type38_SnapHome_8013D27C(Zako *z) {
    if ((ZakoAI_Type38_PlayerNearHome_8013D210(z) == 0) && (ZakoAI_Type38_AtHome_8013D240(z) != 0)) {
        z->velZ = 0;
        z->velX = 0;
        z->posX = z->homeX;
        z->posZ = z->homeZ;
    }
}

void ZakoAI_Type38_Hop_8013D2D0(Zako *z) {
    if (ZakoAI_Type38_OnGround_8013D1E0(z) != 0) {
        if (ZakoAI_Type38_PlayerNearHome_8013D210(z) != 0) {
            Zako_TurnToPlayer_8005698C(z);
            z->unkA8 = 1;
        } else {
            Obj_TurnToward_8005687C(z, (z->homeX - z->posX), (z->homeZ - z->posZ), 0, z->turnSpeed);
            z->unkA8 = 0;

            if (ZakoAI_Type38_AtHome_8013D240(z) != 0) {
                z->state = ZAKO_T38_STATE_SINK;
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            }
        }

        if (z->animFrame == z->animTable[z->anim].start + 8) {
            ZakoAI_Type38_Leap_8013D000(z);
        }
    } else {
        z->velY = z->velY + z->unkA8;
        ZakoAI_Type38_SnapHome_8013D27C(z);

        if (z->unkDD == 0) {
            if (Zako_UpdateLeap_800572EC(z) != 0) {
                z->unkDD = 1;
            }
        }
    }

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T38_STATE_RETREAT;
        Obj_Countdown_800558AC(z, 30);
    } else {
        ZakoAI_Type38_AddHitSphere_8013D0EC(z);
    }
}

void ZakoAI_Type38_Flee_8013D430(Zako *z) {
    if (((int (*)())ZakoAI_Type38_OnGround_8013D1E0)() != 0) {
        Zako_RunFromPlayer_80056148(z, 0x11);
        return;
    }

    Zako_WalkSnap_80055480(z);
}

void ZakoAI_Type38_UpdateHeight_8013D474(Zako *z) {
    if ((z->flags.w >> 2) & 1) {
        z->height = 0xF0;
        return;
    }

    z->height = ((z->posY - z->rootTrans[1]) + 0x78) * 2;
}

void ZakoAI_Type38_CheckHit_8013D4B4(Zako *z) {
    if (z->state != ZAKO_T38_STATE_BURIED && (z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        z->prevAnim = 3;
        z->anim = 5;
        z->animFrame = z->animTable[5].start;
        ((void (*)(void))Zako_TakeHit_80052600)();
        Zako_PlayHitEffect_80052884(z);
    }
}

void ZakoAI_Type38_Update_8013D51C(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        z->turnSpeed = 0x5B;
        z->shadowSize = 0x64;
        z->radius = 0x64;
        z->collFlags = -0x4000;
        z->life = 0xC;
        z->weight = 7;
        z->size = 6;
        z->drops = 1;
        z->unkDD = 1;
        z->anim = 0;
        z->unkA8 = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->animFrame = z->animTable[0].start;
        Obj_Countdown_800558AC(z, RND() >> 9);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    ZakoAI_Type38_UpdateHeight_8013D474(z);
    Zako_EmptyStub_80058154(z, z->radius);

    if ((z->flags.w >> 20) & 1) {
        z->flags.w &= ~ZAKO_FLAG_KB_DONE;
        z->state = ZAKO_T38_STATE_HOP;
    }

    switch (z->state) {
    case ZAKO_T38_STATE_BURIED:
        if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->searchRadius) != 0) {
            z->state = ZAKO_T38_STATE_RISE;
            z->anim = 2;
            z->animFrame = z->animTable[2].start;
        }

        if (Obj_Countdown_800558AC(z, -1) == 0 && z->animFrame >= z->animTable[z->anim].end) {
            if (z->anim == 0) {
                z->anim = 1;
                z->animFrame = z->animTable[1].start;
            } else {
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                Obj_Countdown_800558AC(z, (RND() >> 9) + 10);
            }
        }
        break;
    case ZAKO_T38_STATE_RISE:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T38_STATE_HOP;
            z->anim = 3;
            z->animFrame = z->animTable[3].start;
        }
        break;
    case ZAKO_T38_STATE_HOP:
        ZakoAI_Type38_Hop_8013D2D0(z);
        break;
    case ZAKO_T38_STATE_RETREAT:
        ZakoAI_Type38_Flee_8013D430(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T38_STATE_HOP;
        }
        break;
    case ZAKO_T38_STATE_SINK:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T38_STATE_BURIED;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Obj_Countdown_800558AC(z, RND() >> 9);
        }
        break;
    }

    ZakoAI_Type38_LandEffect_8013D144(z);
    ZakoAI_Type38_CheckHit_8013D4B4(z);
}

// ---- Zako type 0x40 -------------------------------------------------------

void ZakoAI_Type40_InitDebris_8013D804(void) {
    s32 i;
    s16 scale;
    s16 mode;

    if (Zako_AddFrameHook_800575A8(ZakoAI_Type40_UpdateDebris_8013DB40) == 1) {
        i = 0;
        scale = 0x1000;
        mode = 3;
        do {
            Zako_SetTypeModel_80052058((Zako *)((Zako *)&((Type40InitDebrisUnk88 *)&D_80141950_type40Debris)[i]), 0x40);
            Zako_GetAnimTable_800520C8((Zako *)(&((Type40InitDebrisUnk88 *)&D_80141950_type40Debris)[i]), 0x40);
            ((Type40InitDebrisUnk88 *)&D_80141950_type40Debris)[i].animFrame = 0;
            ((Type40InitDebrisUnk88 *)&D_80141950_type40Debris)[i].unk62 = 0;
            ((Type40InitDebrisUnk88 *)&D_80141950_type40Debris)[i].unk60 = 0;
            ((Type40InitDebrisUnk88 *)&D_80141950_type40Debris)[i].unk64 = scale;
            ((Type40InitDebrisUnk88 *)&D_80141950_type40Debris)[i].unk66 = mode;
            i++;
        } while (i < 16);
    }
}

void ZakoAI_Type40_BurstDebris_8013D89C(Zako *obj) {
    Deb *p;
    s32 i;
    s32 a, b, c, d, e;
    u16 t;
    s32 w;

    for (i = 0; i < 16; i++) {
        p = &D_80141950_type40Debris[i];
        d = RAND1();
        p->x = obj->posX + d - 0x80;
        a = RAND0();
        e = RAND1(); p->y = obj->posY - e;
        b = RAND0();
        c = RAND0();
        p->z = obj->posZ + RAND1() - 0x80;
        p->rotZ = 0;
        p->rotY = 0;
        p->rotX = 0;
        p->velX = (a - 0x80) / 3;
        w = 0x1000 / (i % 3 + 4);
        p->velZ = (b - 0x80) / 3;
        p->velY = -c / 3 - 0x20;
        p->spinX = ((u16)(RAND0() % 4U) << 12) / 360;
        p->spinY = ((u16)(RAND0() % 4U) << 12) / 360;
        p->spinZ = ((u16)(RAND0() % 4U) << 12) / 360;
        p->life = 0x1E;
        p->owner = obj->slot;
        p->floorY = obj->posY - 0x32;
        p->scale = w;
    }
}

void ZakoAI_Type40_UpdateDebris_8013DB40(void) {
    VECTOR scale;
    SVECTOR pos;
    Deb *e;
    s32 i;
    s16 w;

    for (i = 0; i < 16; i++) {
        if (D_80141950_type40Debris[i].life != 0) {
            D_80141950_type40Debris[i].life--;
            D_80141950_type40Debris[i].x = D_80141950_type40Debris[i].x + D_80141950_type40Debris[i].velX;
            D_80141950_type40Debris[i].y = D_80141950_type40Debris[i].y + D_80141950_type40Debris[i].velY;
            D_80141950_type40Debris[i].z = D_80141950_type40Debris[i].z + D_80141950_type40Debris[i].velZ;
            D_80141950_type40Debris[i].velY = D_80141950_type40Debris[i].velY + 7;

            if (D_80141950_type40Debris[i].y > D_80141950_type40Debris[i].floorY) {
                D_80141950_type40Debris[i].y = D_80141950_type40Debris[i].floorY;
                D_80141950_type40Debris[i].velY = -(D_80141950_type40Debris[i].velY / 2);
                pos.vx = D_80141950_type40Debris[i].x;
                pos.vy = D_80141950_type40Debris[i].y;
                pos.vz = D_80141950_type40Debris[i].z;
            }

            D_80141950_type40Debris[i].rotX = (D_80141950_type40Debris[i].rotX + D_80141950_type40Debris[i].spinX) % 4096;
            D_80141950_type40Debris[i].rotY = (D_80141950_type40Debris[i].rotY + D_80141950_type40Debris[i].spinY) % 4096;
            D_80141950_type40Debris[i].rotZ = (D_80141950_type40Debris[i].rotZ + D_80141950_type40Debris[i].spinZ) % 4096;
            e = &D_80141950_type40Debris[i];
            if (Obj_IsOffscreen_80051430((VECTOR *)&e->x, 0, 0) == 0) {
                RotMatrixYXZ(&e->rotX, e->boneMats);
                w = e->scale;
                scale.vz = w;
                scale.vy = w;
                scale.vx = w;
                ScaleMatrix(e->boneMats, &scale);
                Model_PoseBones_800157A0((SkinnedModel *)e, 3);
                Model_ProjectVerts_80016A80((SkinnedModel *)e);
                Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (SkinnedModel *)e);
            }
        }
    }
}

// Follows its patrol path with a hit sphere (loop SE 0x707C from path point 2), then within 0x64 of the last point spawns debris (BurstDebris), plays SE 0xBD and dies; it decrements D_800E7860_zakoGen.live, the generator's live count.
void ZakoAI_Type40_Update_8013DD40(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->turnSpeed = 0x5B;
        obj->shadowSize = 0x190;
        obj->height = 0x320;
        obj->radius = 1;
        obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        obj->attack = 1;
        obj->velZ = 0;
        obj->velY = 0;
        obj->velX = 0;
        obj->unk8F = 0;
        obj->orbitAngle = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->pathIdx = 1;
        obj->flags.w &= ~ZAKO_FLAG_PATH_BACK;
        Zako_WarpToPathPoint_80058658(PTOI(int, obj), 0);
        Zako_FacePathPoint_8005868C(obj, 2);
        ZakoAI_Type40_InitDebris_8013D804();
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    switch (obj->state) {
    case ZAKO_T40_STATE_DROP:
        if (obj->pathIdx == 2) {
            obj->loopSE = Sound_AddLoopEntry_8008850C(0x707C, 0x1000, &obj->posX);
            obj->state = ZAKO_T40_STATE_ROLL;
            obj->unk8F = 0x11;
        }
    case ZAKO_T40_STATE_ROLL:
        if (obj->unk8F != 0) {
            obj->unk8F--;
        }

        Zako_FollowPath_800585F0(obj, obj->pathIdx == 1 ? 0x6E : 0x28, 0, 1);

        if (Zako_IsNearPathPoint_8005848C(obj, (Vec3i *)&obj->posX, 0x64, (u8)(obj->pathLen - 1)) != 0) {
            obj->state = ZAKO_T40_STATE_BURST;
            break;
        }

        Obj_ApplyVelocity_80055510(obj);
        Zako_AddHitSphereNear_80058240(obj, 0x190, obj->posX, (obj->posY - 0x190), obj->posZ, 0xA01, 0x200);
        obj->turnLeft = 0;
        break;
    case ZAKO_T40_STATE_BURST:
        ZakoAI_Type40_BurstDebris_8013D89C(obj);
        Sound_FreeLoopSlot_800881F8(obj->loopSE);
        Obj_PlaySE_80055424(obj, 0xBD);
        D_800E7860_zakoGen.live--;
        Zako_Kill_80051EB8(obj, 0);
        break;
    }
}

// ---- Zako type 0x26 -------------------------------------------------------

void ZakoAI_Type26_LoadModelAtZako_8013DF78(Obj *src, Obj *dst, void *modelId) {
    Zako_SetTypeModel_80052058((Zako *)dst, PTOI(s32, modelId));
    Zako_GetAnimTable_800520C8((Zako *)dst, PTOI(s32, modelId));
    dst->animFrame = 0;
    dst->u60.h.d = 3;
    dst->u60.blk = src->u60.blk;
    dst->posX = src->posX;
    dst->posY = src->posY;
    dst->posZ = src->posZ;
}

void ZakoAI_Type26_DrawShot_8013E018(s32 idx, s32 scale) {
    s32 scaleVec[3];
    ShotModel *obj = &D_80142270_type26ShotModel[idx];
    if (Obj_IsOffscreen_80051430((VECTOR *)&obj->posX, 0, 0) == 0) {
        scaleVec[2] = scale << 8;
        scaleVec[1] = scale << 8;
        scaleVec[0] = scale << 8;
        Matrix_FromDir_8001486C(&obj->dir, obj->boneMats);
        ScaleMatrix(obj->boneMats, (VECTOR *)scaleVec);
        Model_PoseBones_800157A0((SkinnedModel *)obj, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)obj);
        Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (SkinnedModel *)obj);
    }
}

void ZakoAI_Type26_InitShots_8013E0E0(Zako *z) {
    s32 i;

    ZakoAI_Type26_LoadModelAtZako_8013DF78((Obj *)z, (Obj *)D_80142270_type26ShotModel, (void *)0x83);

    for (i = 7; i >= 0; i--) {
        D_801421D0_type26Shots[i].timer = 0;
    }
}

s32 ZakoAI_Type26_FindFreeShot_8013E128(void) {
    s32 i;

    for (i = 7; i >= 0; i--) {
        if (D_801421D0_type26Shots[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type26_SpawnShot_8013E164(Zako *actor, s32 height, s16 dist) {
    ZakoType26Shot *shot;
    s32 idx;
    s16 cosA;
    s16 sinA;

    idx = ZakoAI_Type26_FindFreeShot_8013E128();
    if (idx != -1) {
        shot = &D_801421D0_type26Shots[idx];
        cosA = rcos(actor->heading);
        sinA = rsin(actor->heading);
        shot->x = actor->posX + ((cosA * dist) >> 12);
        shot->y = actor->posY - height;
        shot->z = actor->posZ + ((sinA * dist) >> 12);
        shot->vx = cosA / 48;
        shot->vz = sinA / 48;
        shot->vy = -0x28;
        shot->timer++;
        shot->owner = actor->slot;
        Obj_PlaySE_80055424(actor, 0x77);
    }
}

s32 ZakoAI_Type26_ShotInGround_8013E2A4(ZakoType26Shot *pos) {
    return Ground_GetHeight_80043420(pos->x, pos->y, pos->z) < pos->y;
}

void ZakoAI_Type26_ShotTrail_8013E2E0(SVECTOR *pos) {
    SVECTOR v;

    v.vx = pos->vx;
    v.vy = pos->vy;
    v.vz = pos->vz;
    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &v);
}

void ZakoAI_Type26_ShotBurst_8013E320(SVECTOR *pos) {
    SVECTOR v;

    v.vx = pos->vx;
    v.vy = pos->vy;
    v.vz = pos->vz;
    Effect_Spawn_80069918(EFFECT_EXPLOSION, &v);
}

void ZakoAI_Type26_UpdateShots_8013E360(Zako *self) {
    ZakoType26Shot *p;
    s32 i;
    s32 res;

    for (i = 7; i >= 0; i--) {
        p = &D_801421D0_type26Shots[i];
        if (p->timer != 0 && p->owner == self->slot) {
            p->timer++;
            p->vy += 4;
            ZakoAI_Type26_ShotTrail_8013E2E0((SVECTOR *)p);
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            res = Zako_PopHitResult_8005830C(self, 0);
            if (ZakoAI_Type26_ShotInGround_8013E2A4(p) != 0 || self->posY + 0x600 < p->y || res == CONTACT_ATTACK_LANDED) {
                p->timer = 0;
                ZakoAI_Type26_ShotBurst_8013E320((SVECTOR *)p);
                Obj_PlaySE_80055424(self, 0x4D);
            } else {
                D_80142270_type26ShotModel[0].posX = p->x;
                D_80142270_type26ShotModel[0].posY = p->y;
                D_80142270_type26ShotModel[0].posZ = p->z;
                D_80142270_type26ShotModel[0].dir.vx = p->vx;
                D_80142270_type26ShotModel[0].dir.vy = p->vy;
                D_80142270_type26ShotModel[0].dir.vz = p->vz;
                VectorNormalSS(&D_80142270_type26ShotModel[0].dir, &D_80142270_type26ShotModel[0].dir);
                ZakoAI_Type26_DrawShot_8013E018(0, 3);
                self->hit[0] = PTOI(s32, Zako_AddHitSphere_8005815C(self, 0x1E, p->x, p->y, p->z, 1, 0x203));
            }
        }
    }
}

void ZakoAI_Type26_BurrowEffect_8013E528(int z) {
    Zako_SpawnEffect_80057524((Zako *)z, EFFECT_FLASH_WHITE, 0, 0, 0);
}

void ZakoAI_Type26_CheckSpikeHit_8013E554(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        if (((z->flags.w >> 1) & 1) == 0) {
            z->prevAnim = z->anim;
            z->anim = z->hitAnim;
            z->animFrame = z->animTable[z->anim].start;
            Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
            Zako_TakeHit_80052600(z);
            Zako_PlayHitEffect_80052884(z);
        }
    }
}

void ZakoAI_Type26_StartEmerge_8013E5E4(Zako *z) {
    u16 frame;

    z->state = ZAKO_T26_STATE_EMERGE;
    z->anim = 1;
    frame = z->animTable[1].start;
    z->velZ = 0;
    z->velY = 0;
    z->velX = 0;
    z->animFrame = frame;
    ZakoAI_Type26_BurrowEffect_8013E528(PTOI(int, z));
    Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);
}

void ZakoAI_Type26_Fire_8013E674(Zako *z) {
    ZakoAI_Type26_SpawnShot_8013E164(z, 0x46, 0xA0);
}

void ZakoAI_Type26_Init_8013E698(Zako *actor)
{
    short x = actor->homeX;
    actor->hitAnim = 5;
    actor->radius = 200;
    actor->turnSpeed = 91;
    actor->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
    actor->weight = 8;
    actor->size = 14;
    actor->anim = 1;
    actor->drops = 5;
    actor->shadowSize = 0;
    actor->attack = 0;
    actor->flags.w &= ~ZAKO_FLAG_HITTABLE;
    actor->animFrame = actor->animTable[1].start;
    Obj_Countdown_800558AC(actor, (x % 60) + 60);
    ZakoAI_Type26_InitShots_8013E0E0(actor);
    Zako_DisableCollision_80051E54(actor);
}

// Moves away from Spike with collision off and no shadow; Emerge then turns collision on and the shadow grows. It looks for
// him and fires shots (8 slots in D_801421D0_type26Shots, model 0x83), then shrinks the shadow, turns collision off and
// repeats. BurrowEffect plays at Emerge, at the end of state 6, and when state 6 starts from states 4 and 8, from state 5's
// anim-end test or from flag bit 20; state 2's anim-end time-out and state 5's first test start state 6 without it.
void ZakoAI_Type26_Update_8013E778(Zako *a) {
    if(!((a->flags.w>>3)&1)) {
        ZakoAI_Type26_Init_8013E698(a);
        a->flags.w|=ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(a,a->radius);

    if((a->flags.w>>20)&1) {
        a->flags.w&=~ZAKO_FLAG_KB_DONE;
        a->state=ZAKO_T26_STATE_BURROW;
        a->anim=0;
        a->animFrame=a->animTable[0].start;
        ZakoAI_Type26_BurrowEffect_8013E528(PTOI(int, a));
    }

    switch(a->state) {
    case ZAKO_T26_STATE_UNDERGROUND:
        a->animFrame=a->animTable[a->anim].start;
        Zako_FleePlayer_80055C9C(a,60);
        Zako_WalkSnap_80055480(a);

        if(!Obj_Countdown_800558AC(a,-1)) {
            ZakoAI_Type26_StartEmerge_8013E5E4(a);
            Zako_EnableCollision_80051DEC(a);
        }
        break;
    case ZAKO_T26_STATE_EMERGE:
        a->shadowSize+=5;

        if(a->animFrame>=a->animTable[a->anim].end) {
            a->state=ZAKO_T26_STATE_LOOK_AROUND;
            a->anim=2;
            a->animFrame=a->animTable[2].start;
        }
        break;
    case ZAKO_T26_STATE_LOOK_AROUND:
        if(Zako_SeesPlayer_800567D8(a,360,-0x1000,0x800)) {
            a->state=ZAKO_T26_STATE_FIRE_WINDUP;
            a->anim=4;
            a->animFrame=a->animTable[4].start;
            Obj_PlaySE_80055424(a,0x61);
        }
        else {
            if(Zako_SeesPlayer_800567D8(a,180,0,0x300)) {
                a->state=8;
                a->anim=4;
                a->animFrame=a->animTable[4].start;
            }

            if(a->animFrame>=a->animTable[a->anim].end) {
                a->state=ZAKO_T26_STATE_BURROW;
                a->anim=0;
                a->animFrame=a->animTable[0].start;
            }
        }
        break;
    case 8:
        Zako_TurnToPlayer_8005698C(a);

        if(a->animFrame>=a->animTable[a->anim].end) {
            a->state=ZAKO_T26_STATE_BURROW;
            a->anim=0;
            a->animFrame=a->animTable[0].start;
            ZakoAI_Type26_BurrowEffect_8013E528(PTOI(int, a));
        }
        break;
    case ZAKO_T26_STATE_FIRE_WINDUP:
        Zako_TurnToPlayer_8005698C(a);

        if(a->animFrame>=a->animTable[a->anim].end) {
            a->state=ZAKO_T26_STATE_SHOOT;
            a->anim=3;
            a->animFrame=a->animTable[3].start;
        }
        break;
    case ZAKO_T26_STATE_SHOOT:
        Zako_TurnToPlayer_8005698C(a);

        if((a->contact>>28)==CONTACT_ATTACK_LANDED || !Zako_SeesPlayer_800567D8(a,180,0,0x800) || Zako_SeesPlayer_800567D8(a,180,0,0x300)) {
            a->state=ZAKO_T26_STATE_BURROW;
            a->anim=0;
            a->animFrame=a->animTable[0].start;
            ZakoAI_Type26_BurrowEffect_8013E528(PTOI(int, a));
        }
        else if(a->animFrame==a->animTable[a->anim].start+20) ZakoAI_Type26_Fire_8013E674(a);
        break;
    case 5:
        if(Zako_SeesPlayer_800567D8(a,180,0,0x300) || !Zako_SeesPlayer_800567D8(a,180,0,0x800) || !Zako_IsSpikeInBoxXZ_80057084(a,(void *)0x600)) {
            a->state=ZAKO_T26_STATE_BURROW;
            a->anim=0;
            a->animFrame=a->animTable[0].start;
        }

        if(a->animFrame>=a->animTable[a->anim].end) {
            if(Zako_SeesPlayer_800567D8(a,180,0,0x800)) {
                a->state=ZAKO_T26_STATE_SHOOT;
                a->anim=3;
                a->animFrame=a->animTable[3].start;
                Zako_TurnToPlayer_8005698C(a);
            }
            else {
                a->state=ZAKO_T26_STATE_BURROW;
                a->anim=0;
                a->animFrame=a->animTable[0].start;
                ZakoAI_Type26_BurrowEffect_8013E528(PTOI(int, a));
            }
        }
        break;
    case ZAKO_T26_STATE_BURROW:
        if(a->shadowSize) a->shadowSize-=5;
        Zako_DisableCollision_80051E54(a);

        if(a->animFrame>=a->animTable[a->anim].end) {
            a->shadowSize=0;
            Obj_Countdown_800558AC(a,45);
            a->state=ZAKO_T26_STATE_UNDERGROUND;
            a->anim=1;
            a->animFrame=a->animTable[1].start;
            Zako_SetRandomDir_80055D48(a,60,0);
            ZakoAI_Type26_BurrowEffect_8013E528(PTOI(int, a));
        }
        break;
    }

    ZakoAI_Type26_CheckSpikeHit_8013E554(a);
    ZakoAI_Type26_UpdateShots_8013E360(a);
}

// ---- Zako type 0x19 -------------------------------------------------------

void ZakoAI_Type19_StartLoopSE_8013EC60(Zako *z) {
    if (z->loopSE == -1) {
        z->loopSE = Sound_AddLoopEntry_8008850C(0x705D, 0x1000, &z->posX);
    }
}

void ZakoAI_Type19_StopLoopSE_8013ECA0(Zako *z) {
    s8 slot;

    slot = z->loopSE;
    if (slot != -1) {
        Sound_FreeLoopSlot_800881F8(slot);
    }

    z->loopSE = -1;
}

void ZakoAI_Type19_StartLightColumn_8013ECE4(Zako *z) {
    SVECTOR pos;
    SVECTOR v;

    memset(&v, 0, 8);
    v.vx = z->posX;
    v.vy = z->posY;
    v.vz = z->posZ;
    pos = v;
    Effect_StartLightColumn_8006B37C((Bytes8 *)&pos);
}

// Woken by a monkey entering its node (monkeySignal == 1): collision on, model 0x84, SE 0x5C, anim 1. At the end of anim 1 it starts the light column (ZakoAI_Type19_StartLightColumn; the column's own timer is 0x10F frames) and loop SE 0x705D; about 300 frames later (scaleX counts 0x12C down) it stops the loop, plays SE 0x5E and anim 3, then goes dormant again (model 0x19, collision off).
void ZakoAI_Type19_Update_8013ED60(Zako *z) {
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
            ZakoAI_Type19_StartLoopSE_8013EC60(z);
            ZakoAI_Type19_StartLightColumn_8013ECE4(z);
        }
        break;
    case ZAKO_T19_STATE_LIGHT:
        if (z->scaleX != 0) {
            z->scaleX--;
        } else {
            z->state = ZAKO_T19_STATE_CLOSING;
            z->anim = state;
            z->animFrame = z->animTable[3].start;
            ZakoAI_Type19_StopLoopSE_8013ECA0(z);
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

// ---- Zako type 0x44 -------------------------------------------------------

void ZakoAI_Type44_Update_8013EF7C(Zako *z) {
    int state;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->radius = 0x118;
        z->collFlags = -0x4000;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->flags.w = (z->flags.w & ~ZAKO_FLAG_HIT_KIND_MASK) | 0x1000000;
        z->shadowSize = 0;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;

        if (z->pathLen != 0) {
            Zako_FacePathPoint_8005868C(z, 1);
        }

        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->monkeySignal == ZAKO_SIGNAL_MONKEY_ENTER_NODE) {
        Zako_SetStateAnim_80056E70(z, 2, 1);
        z->countdown = 0x32;
    }

    if (z->countdown != 0) {
        z->countdown--;
        if (z->countdown == 0) {
            Zako_SetStateAnim_80056E70(z, 2, 3);
        }
    }

    state = z->state;
    z->monkeySignal = 0;

    if ((state == ZAKO_T44_STATE_RAISE_OR_LOWER) && (z->animFrame >= z->animTable[z->anim].end)) {
        z->state = ZAKO_T44_STATE_HOLD;

        if (z->anim == 3) {
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
        } else {
            z->anim = state;
            z->animFrame = z->animTable[2].start;
        }
    }
}

// ---- Zako type 0x13 -------------------------------------------------------

void ZakoAI_Type13_StartReturn_8013F0EC(Zako *z) {
    s32 angle;
    s32 shifted;
    s32 biased;

    z->state = ZAKO_T13_STATE_RETURN;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_ROT_MODE;
    angle = Math_AngleXZ_80046360(z->homeX - z->posX, z->homeZ - z->posZ);
    shifted = angle + 0x1000;
    biased = shifted;

    if (shifted < 0) {
        biased = angle + 0x1FFF;
    }

    z->orbitAngle = shifted - ((biased >> 12) << 12);
}

void ZakoAI_Type13_StartAttack_8013F178(Zako *z) {
    z->state = ZAKO_T13_STATE_WIND_UP;
    z->anim = 2;
    z->animFrame = z->animTable[2].start;
    Obj_PlaySE_80055424(z, SE_ZAKO_START_ATTACK);
}

void ZakoAI_Type13_ReturnHome_8013F1B0(Zako *z) {
    s16 x;

    x = z->homeX + ((rcos(z->orbitAngle) * z->areaRadius) >> 12);
    if (Zako_MoveToPoint_80055738(z, x, z->posY,
                      (z->homeZ + ((rsin(z->orbitAngle) * z->areaRadius) >> 12)),
                      0x14) != 0) {
        z->state = ZAKO_T13_STATE_CIRCLE;
        Obj_Countdown_800558AC(z, 0x1E);
    }

    Zako_ReturnToHomeY_80055BBC(z, 8);
    Zako_MoveAboveGround_80056400(z, 0x14);
}

void ZakoAI_Type13_Charge_8013F278(Zako *z) {
    s16 *dst;

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        Obj_PlaySE_80055424(z, 0x5F);
        ZakoAI_Type13_StartReturn_8013F0EC(z);
        return;
    }

    if (z->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(z, 0x53, 0x37, 0);
    }

    if (Zako_MoveToPoint_80055738(z, z->unkBC, z->unkBE, z->unkC0, (((u16)z->unkA8 << 16) >> 19)) != 0) {
        ZakoAI_Type13_StartReturn_8013F0EC(z);
        return;
    }

    dst = &z->dir.vx;
    dst[0] = z->velX;
    dst[1] = z->velY;
    dst[2] = z->velZ;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_DIR;
    Obj_ApplyVelocity_80055510(z);
    z->hit[0] = Zako_AddHitSphereNear_80058240(z, (z->radius + 0x32), z->posX, (z->posY - 0x1E), z->posZ, 1, COLLSHAPE_KNOCK_SLIDE | 3);
}

void ZakoAI_Type13_StartCharge_8013F39C(Zako *z) {
    z->state = ZAKO_T13_STATE_DIVE;
    z->unkA8 = 0;
    z->flags.w |= 0x10000;
    z->unkBC = D_800EC2A0_player.posX;
    z->unkC0 = D_800EC2A0_player.posZ;
    z->unkBE = D_800EC2A0_player.posY - 0xC8;
    z->unk8F = 0;
}

void ZakoAI_Type13_EndKnockback_8013F3EC(Zako *obj) {
    if (obj->life == 0) {
        obj->flags.w &= ~ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    } else if (obj->velY >= 0x39) {
        obj->kbMode = ZAKO_KB_NONE;
        obj->unk8F = 0;
        obj->anim = 0;
        obj->flags.w &= ~ZAKO_FLAG_KB_DONE;
        obj->animFrame = obj->animTable[0].start;
        obj->state = ZAKO_T13_STATE_AFTER_HIT;
    }
}

void ZakoAI_Type13_Update_8013F460(Zako *z) {
    s16 y;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->radius = 0x3C;
        z->attack = 0x201;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        z->height = 0x64;
        z->hitAnim = 1;
        z->life = 6;
        z->drops = 8;
        y = z->homeY - 0xC8;
        z->homeY = y;
        z->posY = y;
        z->anim = 0;
        z->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
        z->animFrame = z->animTable[0].start;
        Zako_InitOrbit_80055F3C(z, 8);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->kbMode != ZAKO_KB_NONE) {
        z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
        ZakoAI_Type13_EndKnockback_8013F3EC(z);
        return;
    }

    switch (z->state) {
    case ZAKO_T13_STATE_CIRCLE:
        Zako_OrbitHome_80055E8C(z, 8);
        Zako_ReturnToHomeY_80055BBC(z, 8);
        Zako_MoveAboveGround_80056400(z, 0x14);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                ZakoAI_Type13_StartAttack_8013F178(z);
            }
        }
        break;
    case ZAKO_T13_STATE_WIND_UP:
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);

        if (z->animFrame >= z->animTable[z->anim].end - 0xA) {
            ZakoAI_Type13_StartCharge_8013F39C(z);
        }
        break;
    case ZAKO_T13_STATE_DIVE:
        if (z->unk8F < 3) {
            z->unk8F++;
            if (z->unk8F == 3) {
                Obj_PlaySE_80055424(z, 0xA6);
            }
        }

        ZakoAI_Type13_Charge_8013F278(z);

        if (Zako_GetGroundY_80056C78(z, 0, 0, 0) < z->posY) {
            ZakoAI_Type13_StartReturn_8013F0EC(z);
        } else if (z->animFrame >= z->animTable[z->anim].end) {
            if (z->anim != 4) {
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            }
        }
        break;
    case ZAKO_T13_STATE_RETURN:
        ZakoAI_Type13_ReturnHome_8013F1B0(z);
        break;
    case ZAKO_T13_STATE_AFTER_HIT:
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);

        if (z->animFrame >= z->animTable[z->anim].end) {
            if (++z->unk8F == 3) {
                if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                    ZakoAI_Type13_StartAttack_8013F178(z);
                } else {
                    z->state = ZAKO_T13_STATE_CIRCLE;
                    z->countdown = 0;
                }
            }
        }
        break;
    }

    Zako_PlayCycleSE_80054240(z);
}

// ---- Zako types 0x12, 0x17 ------------------------------------------------

void ZakoAI_Type12_17_Spark_8013F7F8(Zako *z, s32 useModel12) {
    if (useModel12 != 0) {
        Zako_SetTypeModel_80052058(z, 0x12);
    } else {
        Zako_SetTypeModel_80052058(z, 0xA7);
    }

    Effect_SpawnZigzag_80070BD0(&z->posX, 1, 0, 0xC8);

    if (Player_WithinXZ_80057114(z->posX, z->posZ, 0x600) != 0) {
        if (D_800EC410_game.frame == (D_800EC410_game.frame / 5) * 5) {
            Obj_PlaySE_80055424(z, 0x5B);
        } else {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            if (((D_800AE9D0_rand1 >> 8) & 3) == 0) {
                Obj_PlaySE_80055424(z, 0x5B);
            }
        }
    }
}

s32 ZakoAI_Type12_17_ShouldChase_8013F8BC(Zako *z) {
    s32 result;

    result = 0;

    if (Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->areaRadius) == 0) {
        result = (D_800EC2C8_playerPosY < D_801422E0_type12ChaseMinY) ^ 1;
    }

    return result;
}

s32 ZakoAI_Type12_17_PlayerInBox_8013F91C(Zako *z, s32 range) {
    s32 inside;
    s32 dy;

    inside = 0;

    if ((D_800EC2C4_playerPosX - z->posX) >= 0 ? (D_800EC2C4_playerPosX - z->posX) < range : (z->posX - D_800EC2C4_playerPosX) < range) {
        dy = D_800EC2A0_player.posY - z->posY + 0xD7;
        if (dy < 0) {
            dy = -dy;
        }

        if (dy < range) {
            if ((D_800EC2A0_player.posZ - z->posZ) >= 0 ? (D_800EC2A0_player.posZ - z->posZ) < range : (z->posZ - D_800EC2A0_player.posZ) < range) {
                inside = 1;
            }
        }
    }

    return inside;
}

void ZakoAI_Type12_17_Rest_8013F9D4(Zako *z) {
    u16 rnd;

    z->state = ZAKO_T12_17_STATE_HOVER;
    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;
    Obj_Countdown_800558AC(z, (rnd >> 9) + 0x40);
}

void ZakoAI_Type12_17_StartChase_8013FA20(Zako *z) {
    z->state = ZAKO_T12_17_STATE_CHASE;
    z->unkA8 = 0;
    z->flags.w |= 0x10000;
}

s32 ZakoAI_Type12_17_Sign_8013FA40(s32 value) {
    if (value == 0) {
        return 0;
    }

    if (value > 0) {
        return 1;
    }

    return -1;
}

void ZakoAI_Type12_17_EaseTilt_8013FA60(s16 *tilt, s32 limit) {
    if (*tilt > 0) {
        *tilt -= 5;
        if (*tilt > limit) {
            *tilt = limit;
        }
    } else if (*tilt < 0) {
        *tilt += 5;
        if (*tilt < -limit) {
            *tilt = -limit;
        }
    }
}

void ZakoAI_Type12_17_Tilt_8013FAB8(Zako *actor) {
    actor->rotX += ZakoAI_Type12_17_Sign_8013FA40(actor->posX - actor->unkBC) * 10;
    actor->rotZ += ZakoAI_Type12_17_Sign_8013FA40(actor->posZ - actor->unkC0) * 10;
    ZakoAI_Type12_17_EaseTilt_8013FA60(&actor->rotX, 0x17C);
    ZakoAI_Type12_17_EaseTilt_8013FA60(&actor->rotZ, 0x17C);
    actor->unkBC = actor->posX;
    actor->unkC0 = actor->posZ;
}

// Called through a cast where the bytes need it: calls that pass s32 where it takes s16.
void ZakoAI_Type12_17_MoveTo_8013FB54(Zako *z, s16 tx, s16 ty, s16 tz) {
    if (z->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(z, 0x1E, 0x14, 0);
    }

    Zako_MoveToPoint_80055738(z, tx, ty, tz, (((u16)z->unkA8 << 16) >> 19));

    if (Zako_IsOutsideArea_80055390(z, 0) == 0) {
        Obj_ApplyVelocity_80055510(z);
    }
}

void ZakoAI_Type12_17_ReturnHome_8013FC04(Zako *z) {
    if (Zako_MoveToPoint_80055738(z, z->homeX, z->homeY, z->homeZ, 0xA) == 0) {
        Obj_ApplyVelocity_80055510(z);
    }
}

void ZakoAI_Type12_17_AddHitSphere_8013FC4C(Zako *z) {
    if (!(z->flags.w & 1)) {
        if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
            z->flags.w |= 1;
            return;
        }

        z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xC8, z->posX, (z->posY - 0xD7), z->posZ, 0x401, 0x202);
    }
}

// Floats near home and flickers between models 0x12 and 0xA7 with zigzag sparks; moves to Spike's posY + 0xD7 (which puts its posY - 0xD7 hit sphere at his posY) and attacks with a hit sphere for 30 frames.
// Shared by types 0x12 and 0x17 (from the code).
void ZakoAI_Type12_17_Update_8013FCE0(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        z->turnSpeed = 0x5B;
        D_801422E0_type12ChaseMinY = -0x764;
        z->shadowSize = 0;
        z->anim = 0;
        z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_EULER;
        z->animFrame = z->animTable[0].start;
        z->animFrame = (z->animTable[z->anim].end * (RND() >> 8)) / 255;
        Obj_Countdown_800558AC(z, (RND() >> 9) + 0x40);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    switch (z->state) {
    case ZAKO_T12_17_STATE_HOVER:
        if (ZakoAI_Type12_17_ShouldChase_8013F8BC(z) != 0) {
            ZakoAI_Type12_17_StartChase_8013FA20(z);
        } else {
            ZakoAI_Type12_17_ReturnHome_8013FC04(z);
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T12_17_STATE_SPARK;
            Obj_Countdown_800558AC(z, 0xF);
        }
        break;
    case ZAKO_T12_17_STATE_SPARK:
        if (ZakoAI_Type12_17_ShouldChase_8013F8BC(z) != 0) {
            ZakoAI_Type12_17_StartChase_8013FA20(z);
            ZakoAI_Type12_17_Spark_8013F7F8(z, 1);
        } else {
            ZakoAI_Type12_17_Spark_8013F7F8(z, D_800EC410_game.frame & 1);
            ZakoAI_Type12_17_ReturnHome_8013FC04(z);
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type12_17_Rest_8013F9D4(z);
            ZakoAI_Type12_17_Spark_8013F7F8(z, 1);
        }
        break;
    case ZAKO_T12_17_STATE_CHASE:
        if (ZakoAI_Type12_17_ShouldChase_8013F8BC(z) != 0) {
            ((void (*)(Zako *, s32, s32, s32))ZakoAI_Type12_17_MoveTo_8013FB54)(z, D_800EC2A0_player.posX, D_800EC2A0_player.posY + 0xD7, D_800EC2A0_player.posZ);

            if (ZakoAI_Type12_17_PlayerInBox_8013F91C(z, 0x96) != 0) {
                z->state = ZAKO_T12_17_STATE_ZAP;
                z->flags.w &= ~1;
                Obj_Countdown_800558AC(z, 0x1E);
            }
        } else {
            ZakoAI_Type12_17_Rest_8013F9D4(z);
        }
        break;
    case ZAKO_T12_17_STATE_ZAP:
        ZakoAI_Type12_17_Spark_8013F7F8(z, D_800EC410_game.frame & 1);
        ZakoAI_Type12_17_AddHitSphere_8013FC4C(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T12_17_STATE_REST;
            ZakoAI_Type12_17_Spark_8013F7F8(z, 1);
            Obj_Countdown_800558AC(z, 0x3C);
        }
        break;
    case ZAKO_T12_17_STATE_REST:
        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type12_17_Rest_8013F9D4(z);
        }
        break;
    }

    z->turnLeft = 0;
    ZakoAI_Type12_17_Tilt_8013FAB8(z);
}

// ---- Icicle Cave ----------------------------------------------------------

// Room 0x20 only (SNOWYB3). Room 0x1E has no handler table and room 0x1F only the vehicle placer.
s32 Mechanism_DripsInit_8013FFC8(void) {
    EfHdr *hdr;
    EfEntry *entries;
    EfEntry *e;
    DripSlot *d;
    s32 i;
    s16 groundY;
    u16 t;

    D_801426E8_dripCount = 0;
    hdr = (EfHdr *)D_800EC410_game.effData;
    entries = (EfEntry *)(hdr + 1);

    if (hdr->magic != 0x452E || hdr->unk2 != 0x46) {
        return 1;
    }

    D_801426E8_dripCount = hdr->count;
    if (D_801426E8_dripCount > 0x20) {
        D_801426E8_dripCount = 0x20;
    }

    for (i = 0; i < D_801426E8_dripCount; i++) {
        d = &((DripSlot *)&D_801422E8_dripSources)[i];
        e = &entries[i];
        d->active = 0;
        t = e->x;
        d->x = t;
        d->sx = t;
        t = e->y;
        d->y = t;
        d->sy = t;
        t = e->z;
        d->z = t;
        d->sz = t;
        groundY = Ground_GetHeight_80043420((s16)e->x, (s16)e->y + 0x200, (s16)e->z);
        d->gy = groundY;

        if (groundY < (s16)e->y) {
            d->gy = Ground_GetHeight_80043420((s16)e->x, (s16)e->y + 0x1000, (s16)e->z);
        }

        d->timer = 1;
        d->reload = e->reload;
    }

    return 0;
}

s32 Mechanism_DripsUpdate_80140124(void) {
    Scr *scr;
    Puff *e;
    PolyFT4Words *p;
    u32 *ot;
    s32 i;
    u16 sx;
    s16 sy;
    s16 w, h;
    s16 x0;
    s16 y0;

    #ifdef APE_NATIVE
    scr = (Scr *)(uintptr_t)psx_scratchpad;
    #else
    scr = (Scr *)0x1F800000;
    #endif

    if (D_801426E8_dripCount == 0) {
        return 0;
    }

    e = D_801422E8_dripSources;
    for (i = 0; i < D_801426E8_dripCount; i++, e++) {
        if (e->active == 0) {
            if (--e->timer == 0) {
                e->tick = 0;
                e->active = 1;
                e->timer = e->reload;
                e->x = e->sx;
                e->u14 = 0;
                e->u10 = 0;
                e->size = 0;
                e->y = e->sy;
                e->z = e->sz;
                e->phase = DRIP_PHASE_FALL;
                *(u32 *)&D_801422E8_dripSources[i].u = 0x170F60C0;
            }
        }
    }

    e = D_801422E8_dripSources;
    for (i = 0; i < D_801426E8_dripCount; i++, e++) {
        if (e->active != 0) {
            switch (e->phase) {
            case DRIP_PHASE_FALL:
                if (e->tick == 10) {
                    e->u += 0x10;
                }

                if (e->tick == 0x22) {
                    e->u += 0x10;
                }

                if (e->tick >= 0x22) {
                    e->size += 0xF;
                    if (e->size > 0x60) {
                        e->size = 0x60;
                    }

                    e->y += e->size;
                    if (e->gy < e->y) {
                        e->y = e->gy;
                        e->tick = 0;
                        *(u32 *)&e->u = 0x070F20B0;
                        e->phase++;
                        Sound_PlaySEAt_80087AF8(0xB3, (Vec3u *)e);
                    }
                }
                break;
            case DRIP_PHASE_LANDED:
                e->v += 8;

                if (e->tick >= 3) {
                    e->active = 0;
                }
                break;
            }

            e->tick++;
        }
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    e = D_801422E8_dripSources;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    p = (PolyFT4Words *)D_800EC410_game.prim;

    for (i = 0; i < D_801426E8_dripCount; i++, e++) {
        if (e->active == 0) {
            continue;
        }

        gte_ldv0(e);
        gte_rtps();
        gte_stsxy(&scr->sxy);
        gte_stszotz(&scr->otz);

        if ((u32)(scr->otz - 1) >= 0x7FF) {
            continue;
        }

        sx = scr->sxy;
        sy = scr->sxy >> 16;

        if ((u16)(sx + 0x20) >= 0x1C1) {
            continue;
        }

        if (sy < -0x20) {
            continue;
        }

        if (sy > 0x120) {
            continue;
        }

        w = 0xCD0 / scr->otz;
        h = 0xC2C / scr->otz;
        x0 = sx - w / 2;
        y0 = sy - h / 2;

        switch (e->phase) {
        case DRIP_PHASE_FALL:
            setlen(p, 9);
            p->c0 = 0x2E5A3728;
            setquad(p, x0, y0, w, h);
            p->uv0 = ((e->v << 8) | e->u) | 0x7CAC0000;
            p->uv1 = ((e->v << 8) | (e->u + 0xF)) | 0x3C0000;
            p->uv2 = e->u | ((e->v + 0x17) << 8);
            p->uv3 = ((e->v + 0x17) << 8) | (e->u + 0xF);
            addPrim(&ot[scr->otz], p);
            p++;
            break;
        case DRIP_PHASE_LANDED:
            setlen(p, 9);
            p->c0 = 0x2E6E4B3C;
            setquad(p, x0, y0, w, h);
            p->uv0 = ((e->v << 8) | e->u) | 0x7CAC0000;
            p->uv1 = ((e->v << 8) | (e->u + 0xF)) | 0x3C0000;
            p->uv2 = e->u | ((e->v + 7) << 8);
            p->uv3 = ((e->v + 7) << 8) | (e->u + 0xF);
            addPrim(&ot[scr->otz], p);
            p++;
            break;
        }
    }

    D_800EC414_gamePrim = (u8 *)p;
    return 0;
}

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_HazardUpdate_80140738(Mechanism *e) {
    Box box;
    RoomObj *obj;
    s16 kind;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

    if (obj->unk22 == 0x64) {
        Sound_PlaySEAt_80087AF8(0xB7, (Vec3u *)obj);
    }

    kind = e->unk8;
    if (kind >= 0) {
        if (kind < 2) {
            if (obj->sizeX < 0x40) {
                return 0;
            }
        } else if (kind < 4) {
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

s32 Mechanism_SinkRiseInit_80140864(Mechanism *e) {
    RoomObj *obj;
    s16 idx;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    idx = obj->model;
    if (idx >= 0) {
        D_800B4E24_roomModels[idx].model->flags |= ROOMMODEL_FRAME_BY_CODE;
    }

    obj->unk32 = obj->sizeX;
    obj->unk34 = obj->sizeY;
    obj->unk36 = obj->sizeZ;

    if (e->unk8 == 0) {
        e->state = SINKRISE_SINKING;
        e->unk6 = 0;
    } else {
        e->state = SINKRISE_RISING;
        e->unk6 = 0x1000;
    }

    return 0;
}

// The same steps as The Great Wall's SinkRise; this copy plays SEs 0xB4 / 0xB5 and has an empty case 4 (from the
// code).
s32 Mechanism_SinkRiseUpdate_8014090C(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];

    switch (e->state) {
    case SINKRISE_SINKING:
        e->unk6 = e->unk6 + e->unkA;
        if (e->unk6 > 0x1000) {
            e->unk6 = 0;
            e->state = SINKRISE_SUNK;
        } else {
            obj->sizeY = obj->unk34 - ((obj->unk34 * e->unk6) / 0x1000);

            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].frame = e->unk6;
            }
        }
        break;
    case SINKRISE_SUNK:
        e->unk6 = e->unk6 + 1;
        if (e->unkC < e->unk6) {
            e->unk6 = 0x1000;
            e->state = SINKRISE_RISING;
            Sound_PlaySEAt_80087AF8(0xB4, (Vec3u *)obj);
        }

        obj->sizeY = 0;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].frame = 0x1000;
        }
        break;
    case SINKRISE_RISING:
        e->unk6 = e->unk6 - e->unkE;
        if (e->unk6 < 0) {
            e->unk6 = 0;
            e->state = SINKRISE_RAISED;
        } else {
            obj->sizeY = obj->unk34 - ((obj->unk34 * e->unk6) / 0x1000);

            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].frame = e->unk6;
            }
        }
        break;
    case SINKRISE_RAISED:
        e->unk6 = e->unk6 + 1;
        if (e->unk10 < e->unk6) {
            e->unk6 = 0;
            e->state = SINKRISE_SINKING;
            Sound_PlaySEAt_80087AF8(0xB5, (Vec3u *)obj);
        }

        obj->sizeY = obj->unk34;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].frame = 0;
        }
        break;
    case 4:
        break;
    }

    return 0;
}

// ---- Icicle Cave ----------------------------------------------------------

void IcicleCave_BoatRidden_80140AFC(void) {
    Vehicle *a;
    s32 v;
    s32 ang;
    s32 dx;
    s32 dz;
    s32 saved;
    MATRIX m;
    PadSampleBytes *pad;
    s32 t;

    a = D_800B4E84_vehicle;
    D_800EC2A0_player.groundY = Ground_HeightAt_800433D0(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ, (struct GroundSlope *)&D_800EC2A0_player.slopeX);
    pad = &D_800E5480_padStick;
    a->extra.oar.sticks = *pad;
    D_800EC2A0_player.prevArea = D_800EC2A0_player.area;
    D_800EC2A0_player.area = Room_AreaAt_80079858(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);
    D_800EC2A0_player.velZ = 0;
    D_800EC2A0_player.velX = 0;
    D_800EC2A0_player.stateFlags = PLAYER_SIGHT_RUN;

    if ((D_800EC2A0_player.area >> 12) == 1) {
        #ifdef APE_NATIVE
        D_800EC2A0_player.waterBoxY = ((HwBlk *)((uintptr_t)psx_scratchpad + 0x3D4))->y;
        #else
        D_800EC2A0_player.waterBoxY = ((HwBlk *)0x1F8003D4)->y;
        #endif
        #ifdef APE_NATIVE
        D_800EC2A0_player.waterY = ((HwBlk *)((uintptr_t)psx_scratchpad + 0x3D4))->y - ((HwBlk *)((uintptr_t)psx_scratchpad + 0x3D4))->sizeY;
        #else
        D_800EC2A0_player.waterY = ((HwBlk *)0x1F8003D4)->y - ((HwBlk *)0x1F8003D4)->sizeY;
        #endif
        if (D_800EC2A0_player.posY - D_800EC2A0_player.waterY > 0x20) {
            D_800EC2A0_player.accelY -= 0x3000;
        } else if (D_800EC2A0_player.moveY < 0) {
            D_800EC2A0_player.moveY = 0;
            D_800EC2A0_player.accelY = 0;
        }

        a->savedX = D_800EC2A0_player.posX;
        a->savedY = D_800EC2A0_player.posY;
        a->savedZ = D_800EC2A0_player.posZ;
    } else {
        if (D_800EC2A0_player.groundY <= D_800EC2A0_player.posY) {
            D_800EC2A0_player.posX = a->savedX;
            D_800EC2A0_player.posY = a->savedY;
            D_800EC2A0_player.posZ = a->savedZ;
            D_800EC2A0_player.moveX = -D_800EC2A0_player.prevVelX;
            D_800EC2A0_player.moveZ = -D_800EC2A0_player.prevVelZ;
            D_800EC2A0_player.moveY = 0;
        }

        D_800EC2A0_player.accelY += D_800EC0D4_gravt << 7;
    }

    D_800EC2A0_player.moveX = CLAMP(D_800EC2A0_player.moveX, -0x20, 0x20);
    D_800EC2A0_player.moveZ = CLAMP(D_800EC2A0_player.moveZ, -0x20, 0x20);
    D_800EC2A0_player.prevVelX = (D_800EC2A0_player.moveX << 12) + D_800EC2A0_player.accelX;
    D_800EC2A0_player.prevVelZ = (D_800EC2A0_player.moveZ << 12) + D_800EC2A0_player.accelZ;
    D_800EC2A0_player.velY = D_800EC2A0_player.prevVelY = (D_800EC2A0_player.moveY << 12) + D_800EC2A0_player.accelY;
    D_800EC2A0_player.accelZ = 0;
    D_800EC2A0_player.accelY = 0;
    D_800EC2A0_player.accelX = 0;
    D_800EC2A0_player.velY = CLAMP(D_800EC2A0_player.velY, -0x1E000, 0x1E000);

    dx = 0;

    if (D_800E69C2_camLookMode != 1) {
        dz = 0;

        if (pad->rightY > 100) {
            a->extra.oar.rightHold++;
        } else if (pad->rightY < -100) {
            a->extra.oar.rightHold--;
        } else {
            a->extra.oar.rightHold = 0;
            a->extra.oar.rightAngle = 0;
        }

        if (pad->leftY > 100) {
            a->extra.oar.leftHold++;
        } else if (pad->leftY < -100) {
            a->extra.oar.leftHold--;
        } else {
            a->extra.oar.leftHold = 0;
        }

        if ((a->extra.oar.rightHold >= 0x10 && a->extra.oar.leftHold >= 0x10) || (a->extra.oar.rightHold < -0xF && a->extra.oar.leftHold < -0xF)) {
            a->extra.oar.leftAngle = a->extra.oar.rightAngle;
        }

        if (a->extra.oar.rightHold >= 0xF) {
            a->extra.oar.rightHold = 0xF;
            ang = a->extra.oar.rightAngle + 0x100;
            v = -rsin(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.rightY = t;
            v = rcos(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.rightX = t;
            a->extra.oar.rightAngle = ang & 0xFFF;
        } else if (a->extra.oar.rightHold < -0xE) {
            a->extra.oar.rightHold = -0xF;
            ang = a->extra.oar.rightAngle + 0xF00;
            v = -rsin(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.rightY = t;
            v = rcos(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.rightX = t;
            a->extra.oar.rightAngle = ang & 0xFFF;
        }

        if (a->extra.oar.sticks.rightX > 0x50) {
            if (a->extra.oar.rightHold >= 0xF) {
                dx -= 0x20;
                dz += 0x100;
            } else if (a->extra.oar.rightHold < -0xE) {
                dx += 0x20;
                dz -= 0x100;
            } else {
                dx -= D_800E5584_padRightTurn >> 6;
                dz += D_800E5584_padRightTurn >> 4;
            }

            if (!(a->u.boat.rightStroke & 1)) {
                a->u.boat.rightStroke = 0x11;
                Sound_PlaySE_800878D0(0xB0);
            } else {
                a->u.boat.rightStroke = 1;
            }
        } else {
            if (a->u.boat.rightStroke & 1) {
                a->u.boat.rightStroke = 0x10;
            } else {
                a->u.boat.rightStroke = 0;
            }
        }

        if (a->extra.oar.leftHold >= 0xF) {
            a->extra.oar.leftHold = 0xF;
            ang = a->extra.oar.leftAngle + 0x100;
            v = -rsin(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.leftY = t;
            v = -rcos(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.leftX = t;
            a->extra.oar.leftAngle = ang & 0xFFF;
        } else if (a->extra.oar.leftHold < -0xE) {
            a->extra.oar.leftHold = -0xF;
            ang = a->extra.oar.leftAngle + 0xF00;
            v = -rsin(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.leftY = t;
            v = -rcos(ang) >> 5;
            t = CLAMP(v, -0x7F, 0x7F);
            a->extra.oar.sticks.leftX = t;
            a->extra.oar.leftAngle = ang & 0xFFF;
        }

        if (a->extra.oar.sticks.leftX < -0x50) {
            if (a->extra.oar.leftHold >= 0xF) {
                dx += 0x20;
                dz += 0x100;
            } else if (a->extra.oar.leftHold < -0xE) {
                dx -= 0x20;
                dz -= 0x100;
            } else {
                dx -= D_800E5588_padLeftTurn >> 6;
                dz -= D_800E5588_padLeftTurn >> 4;
            }

            if (!(a->u.boat.leftStroke & 1)) {
                a->u.boat.leftStroke = 0x11;
                Sound_PlaySE_800878D0(0xB0);
            } else {
                a->u.boat.leftStroke = 1;
            }
        } else {
            if (a->u.boat.leftStroke & 1) {
                a->u.boat.leftStroke = 0x10;
            } else {
                a->u.boat.leftStroke = 0;
            }
        }

        Matrix_Identity_8004639C(&m);
        RotMatrixY(dx, &m);
        ApplyMatrixSV(&m, &D_800EC2A0_player.dir, &D_800EC2A0_player.dir);
        D_800EC2A0_player.accelX += (D_800EC2A0_player.dir.vx * dz) >> 2;
        D_800EC2A0_player.accelZ += (D_800EC2A0_player.dir.vz * dz) >> 2;
    }

    D_800EC2A0_player.velX += D_800EC2A0_player.accelX;
    D_800EC2A0_player.velY += D_800EC2A0_player.accelY;
    D_800EC2A0_player.velZ += D_800EC2A0_player.accelZ;
    D_800EC2A0_player.velX = CLAMP(D_800EC2A0_player.velX, -0x14000, 0x14000);
    D_800EC2A0_player.velZ = CLAMP(D_800EC2A0_player.velZ, -0x14000, 0x14000);
    Player_LimitVelChangeXZ_800669FC(dz == 0 ? 0x2AA : 0x3000);
    D_800EC2A0_player.moveX = D_800EC2A0_player.velX / 4096;
    D_800EC2A0_player.moveY = D_800EC2A0_player.velY / 4096;
    D_800EC2A0_player.moveZ = D_800EC2A0_player.velZ / 4096;
    D_800EC2A0_player.accelX = D_800EC2A0_player.velX - (D_800EC2A0_player.moveX << 12);
    D_800EC2A0_player.accelY = D_800EC2A0_player.velY - (D_800EC2A0_player.moveY << 12);
    D_800EC2A0_player.accelZ = D_800EC2A0_player.velZ - (D_800EC2A0_player.moveZ << 12);
    D_800EC2A0_player.prevVelX = D_800EC2A0_player.moveX;
    D_800EC2A0_player.prevVelZ = D_800EC2A0_player.moveZ;
    D_800EC2A0_player.prevVelY = D_800EC2A0_player.moveY;
    Matrix_FromDirXZ_80014824((u16 *)&D_800EC2A0_player.dir, (u16 *)a->boneMats);
    a->posX = D_800EC2A0_player.posX;
    a->posY = D_800EC2A0_player.posY + (rsin(D_800EC410_game.frame << 6) >> 9);
    a->posZ = D_800EC2A0_player.posZ;
    D_800F4BF0_boneAngles[0].vx = 0;
    D_800F4BF0_boneAngles[0].vy = 0x800;
    D_800F4BF0_boneAngles[0].vz = 0;
    D_800F4BF0_boneAngles[1].vx = 0x400 - (a->extra.oar.sticks.leftY << 2);
    D_800F4BF0_boneAngles[1].vy = 0;
    D_800F4BF0_boneAngles[1].vz = (a->extra.oar.sticks.leftX << 2) - 0x480;
    D_800F4BF0_boneAngles[2].vx = (a->extra.oar.sticks.rightY << 2) + 0x400;
    D_800F4BF0_boneAngles[2].vy = 0;
    D_800F4BF0_boneAngles[2].vz = (a->extra.oar.sticks.rightX << 2) - 0x380;
    Model_BuildBoneMats_80015524((SkinnedModel *)a, 3);
    Model_ProjectVerts_80016A80((SkinnedModel *)a);
    Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)a);

    if (++D_800EC2A0_player.animFrame >= 0x1E) {
        D_800EC2A0_player.animFrame = 0;
    }

    Matrix_FromDirXZ_80014824((u16 *)&D_800EC2A0_player.dir, (u16 *)D_800EC2A0_player.boneMats);
    RotMatrixY(0x800, D_800EC2A0_player.boneMats);
    saved = D_800EC2A0_player.animData;
    D_800EC2A0_player.animData = a->animData;
    Anim_DecodeFrame_80014D90((SkinnedModel *)&D_800EC2A0_player);
    D_800EC2A0_player.animData = saved;
    D_800F4BF0_boneAngles[4].vz -= a->extra.oar.sticks.leftX << 2;
    D_800F4BF0_boneAngles[5].vz += a->extra.oar.sticks.rightX << 2;
    D_800F4BF0_boneAngles[8].vz -= a->extra.oar.sticks.leftX << 1;
    D_800F4BF0_boneAngles[9].vz += a->extra.oar.sticks.rightX << 1;
    D_800F4BF0_boneAngles[8].vy += a->extra.oar.sticks.leftY << 2;
    D_800F4BF0_boneAngles[9].vy -= a->extra.oar.sticks.rightY << 2;
    Model_BuildBoneMats_80015524((SkinnedModel *)&D_800EC2A0_player, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)&D_800EC2A0_player);
    Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)&D_800EC2A0_player);

    if (D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_R2 | PAD_R1)) {
        Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
        Camera_ClearFollowTimers_8004B85C();
    }

    Boat_UpdateSplashes_8006C018();
}

void IcicleCave_BoatIdle_8014163C(void) {
    Vehicle *obj;
    s32 lim;
    s32 base;
    s32 saved;
    s32 y;

    obj = D_800B4E84_vehicle;
    lim = Ground_GetHeight_80043420(obj->posX, obj->posY, obj->posZ);

    if (((Room_AreaAt_80079858(obj->posX, obj->posY, obj->posZ) & 0xFFFF) >> 12) == 1) {
        y = obj->posY;
        #ifdef APE_NATIVE
        base = (s16) ((BoatIdleHwBlk *) ((uintptr_t)psx_scratchpad + 0x3D4))->y - ((BoatIdleHwBlk *) ((uintptr_t)psx_scratchpad + 0x3D4))->sizeY;
        #else
        base = (s16) ((BoatIdleHwBlk *) 0x1F8003D4)->y - ((BoatIdleHwBlk *) 0x1F8003D4)->sizeY;
        #endif
        if ((y - base) > 0x20) {
            obj->posY = y - 0xC;
        } else {
            obj->posY = base + 0x20;
        }

        obj->savedX = obj->posX;
        obj->savedY = obj->posY;
        obj->savedZ = obj->posZ;
    } else if (obj->posY >= lim) {
        obj->posX = obj->savedX;
        obj->posY = obj->savedY;
        obj->posZ = obj->savedZ;
    }

    Matrix_FromDirXZ_80014824((u16 *)&obj->dir, (u16 *)obj->boneMats);
    saved = obj->posY;
    obj->posY += rsin(D_800EC410_game.frame << 6) >> 9;

    D_800F4BF0_boneAngles[0].vx = 0;
    D_800F4BF0_boneAngles[0].vy = 0x800;
    D_800F4BF0_boneAngles[0].vz = 0;
    D_800F4BF0_boneAngles[1].vx = 0x400;
    D_800F4BF0_boneAngles[1].vy = 0;
    D_800F4BF0_boneAngles[1].vz = -0x480;
    D_800F4BF0_boneAngles[2].vx = 0x400;
    D_800F4BF0_boneAngles[2].vy = 0;
    D_800F4BF0_boneAngles[2].vz = -0x380;

    Model_BuildBoneMats_80015524((SkinnedModel *)obj, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)obj);
    Model_Draw_80017CF4(D_800EC410_game.ot, &D_800E7DC0_projVerts, (BoundModel *)obj);
    obj->posY = saved;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x1F (D_800AF948_mechanismTables).
MechanismHandler D_801418FC[] = {
    { Mechanism_VehiclePlaceInit_80090FEC, Mechanism_VehiclePlaceUpdate_80091060, 0 },
    { 0 },
};
