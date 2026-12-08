// primitive_ocean.c: Primitive Ocean's room code: its enemies and mechanisms, 0x8013D000-0x801411A8,
// Mechanism_DripsInit_8013D000 .. Mechanism_FlipPoleUpdate_80140EF8 in address order (67 functions). One of
// the developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs
// to the end of the overlay's code, where the data begins. Every object starts 16-aligned
// here, so only 13 of its function starts could begin an object unseen (16-aligned, no padding before them); none
// of them shows anything either way, so it is one file as far as the layout shows. The file name is ours: no string
// in the overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas,
// pinned for each of its functions (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Zako_StepSpeedRamp_80056DE4
#define DECLARES_Zako_Wander_80055DE0
#include "ctx.h"
#include "game.h"
#include "zako.h"
#include "player.h"
#include "roomobj.h"
#include "ottag.h"
#include "libgpu.h"
#include "sound.h"
#include "zakoshots.h"
#include "collision.h"
#include "camera.h"
#include "debris.h"
#include "effect.h"
#include "matrix.h"
#include "roommodel.h"
#include "libgte.h"

// Declared as taking maxSpeed as s32 and accel and decel as s16 (the definition takes s16, s32 and s32): the shipped
// code in this file needs it.
s32 Zako_StepSpeedRamp_80056DE4(Zako *z, s32 maxSpeed, s16 accel, s16 decel);

// Declared as returning s16 and taking headingOffset as int (the definition returns int and takes s16): the shipped
// code in this file needs it.
s16 Zako_Wander_80055DE0(struct Actor *actor, s16 speed, int headingOffset);

#define RAND1() (t = D_800AE9D2_rand2 * 5 + 1, D_800AE9D2_rand2 = t, t >> 8)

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
    u16 x;                              // 0x02 drip source position
    u16 y;                              // 0x04
    u16 z;                              // 0x06
    u16 unk8;
    u16 reload;                         // 0x0A frames between drips (copied to the slot's reload)
    u16 unkC;
    u16 unkE;
} EfEntry;

typedef struct {
    u16 x;                              // 0x00 current position (DripsUpdate Puff.x)
    u16 y;                              // 0x02 (Puff.y)
    u16 z;                              // 0x04 (Puff.z)
    s16 gy;                             // 0x06 ground height under the source; the drip lands there (Puff.gy)
    u16 sx;                             // 0x08 start position (Puff.sx)
    u16 sy;                             // 0x0A (Puff.sy)
    u16 sz;                             // 0x0C (Puff.sz)
    u8  active;                         // 0x0E 0 = waiting for timer (Puff.active)
    u8  unkF;
    u16 unk10;
    u16 unk12;
    u16 unk14;
    u16 unk16;
    s16 timer;                          // 0x18 frames until the next drip (Puff.timer)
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

// Puff.phase of a drip source: the same code as Raining Lake's copy, named and described there.
#define DRIP_PHASE_FALL 0
#define DRIP_PHASE_LANDED 1

typedef struct {
    s32 otz;
    s32 sxy;
} Scr;

// memory order is x, y, z: the field named z is the y slot and the one named y the z slot
typedef struct {
    s16 x;
    s16 z;                              // also read as y
    s16 y;                              // also read as z
} Pos3;

typedef struct SubA {
    char pad0[0x4];
    u16 anim1Start;                     // animTable[1].start
} SubA;

typedef struct EntitySub {
    char pad0[4];
    s16 anim1Start;                     // animTable[1].start
} EntitySub;

typedef struct Unk80141200 {
    char unk0[0xC];
} Unk80141200;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
Puff D_80141350_dripSources[0x20];
extern u8 D_80141750_dripCount;
extern ShotModel D_801417F8_type28ShotModel[];
extern ZakoType28Shot D_80141758_type28Shots[];
Unk80141200 D_80141200_type36WreckChunks[2] = {
    { { 8, 18, 31, 63, -96, 63, 8, 0, -95, 0, 32, 32 } }, { { 8, 12, 31, 63, -96, 62, 8, 0, -63, 0, 32, 32 } },
};
extern s32 D_80141868_type36FireSignal;

static inline void setquad(PolyFT4Words *p, s16 x, s16 y, s16 w, s16 h) {
    p->xy0 = (y << 16) | (x & 0xFFFF);
    p->xy1 = (y << 16) | ((x + w) & 0xFFFF);
    p->xy2 = ((y + h) << 16) | (x & 0xFFFF);
    p->xy3 = ((y + h) << 16) | ((x + w) & 0xFFFF);
}

void ZakoAI_Type28_UpdateShots_8013F044(void);

// ---- Primitive Ocean ------------------------------------------------------

s32 Mechanism_DripsInit_8013D000(void) {
    EfHdr *hdr;
    EfEntry *ent;
    EfEntry *e;
    DripSlot *d;
    s32 i;
    s16 groundY;
    u16 t;

    D_80141750_dripCount = 0;
    hdr = (EfHdr *)D_800EC410_game.effData;
    ent = (EfEntry *)(hdr + 1);

    if (hdr->magic != 0x452E || hdr->unk2 != 0x46) {
        return 1;
    }

    D_80141750_dripCount = hdr->count;
    if (D_80141750_dripCount > 0x20) {
        D_80141750_dripCount = 0x20;
    }

    for (i = 0; i < D_80141750_dripCount; i++) {
        d = &((DripSlot *)&D_80141350_dripSources)[i];
        e = &ent[i];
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

s32 Mechanism_DripsUpdate_8013D15C(void) {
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

    if (D_80141750_dripCount == 0) {
        return 0;
    }

    e = D_80141350_dripSources;
    for (i = 0; i < D_80141750_dripCount; i++, e++) {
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
                *(u32 *)&D_80141350_dripSources[i].u = 0x170F60C0;
            }
        }
    }

    e = D_80141350_dripSources;
    for (i = 0; i < D_80141750_dripCount; i++, e++) {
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
    e = D_80141350_dripSources;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    p = (PolyFT4Words *)D_800EC410_game.prim;

    for (i = 0; i < D_80141750_dripCount; i++, e++) {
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

// ---- Zako types 0x0A, 0x58 ------------------------------------------------

void ZakoAI_Type0A_58_NextTarget_8013D770(Zako *e) {
    SVECTOR *frame;
    s32 angle;

    if (e->pathLen != 0) {
        e->pathIdx ^= 1;
        frame = ((SVECTOR *)e->path) + e->pathIdx;
        e->unkBC = frame->vx;
        e->unkC0 = frame->vz;
        return;
    }

    angle = (e->heading + 0x100) % 0x1000;
    e->unkBC = e->homeX + ((rcos(angle) * e->areaRadius) >> 12);
    e->unkC0 = e->homeZ + ((rsin(angle) * e->areaRadius) >> 12);
}

void ZakoAI_Type0A_58_TurnAround_8013D850(Zako *z) {
    s16 angle;

    angle = (z->heading + 0x800) % 0x1000;
    z->heading = angle;
    z->dir.vx = rcos(angle);
    z->dir.vz = rsin(z->heading);
    ZakoAI_Type0A_58_NextTarget_8013D770(z);
}

s32 ZakoAI_Type0A_58_CanCharge_8013D8BC(Zako *z) {
    s32 dy;

    if (Zako_SeesPlayer_800567D8(z, 0x5A, 0xB50, 0x400) != 0) {
        if (Zako_SeesPlayer_800567D8(z, 0x5A, 0xB50, 0x100) == 0) {
            dy = D_800EC2C8_playerPosY - z->posY;
            if (dy < 0) {
                dy = z->posY - D_800EC2C8_playerPosY;
            }

            if (dy < 0x401) {
                if ((z->pathLen != 0) || (Zako_IsOutsideArea_80055390(z, 0) == 0)) {
                    return 1;
                }

                return 0;
            }

            return 0;
        }

        return 0;
    }

    return 0;
}

s32 ZakoAI_Type0A_58_Clamp_8013D968(s32 *p, s32 hi, s32 lo) {
    s32 value = *p;

    if (value < lo) {
        *p = lo;
        return 0;
    }

    if (hi < value) {
        *p = hi;
        return 0;
    }

    return 1;
}

// Type0A height (only caller: ZakoAI_Type0A_58_Bob_8013DAD8, with the player-height step clamped to -5..5 and a target y): y = target + step; if Room_AreaAt(x, y, z) >> 12 == 1 and |velY + step| < 0x300, posY = min(ground - 0x96, y + 0x12C) (velY += step when y + 0x12C is used); otherwise, on frames where frame % 30 is 0 or 5 (twice per 30 frames), spawns Effect_SpawnRings_800702E4(D_800B1E04_waterRing) at (x, -0x8E4, z). ZakoAI_Type0A_58_FrontEffect uses the same -0x8E4 height.
void ZakoAI_Type0A_58_SetHeight_8013D9A4(Zako *actor, s32 step, s32 targetY) {
    Vec3s pos;
    s32 y;
    s32 dv;
    s32 groundY;
    s32 maxY;
    u32 m;

    y = targetY + step;
    if ((u32) (Room_AreaAt_80079858(actor->posX, y, actor->posZ) & 0xFFFF) >> 12 == 1) {
        dv = actor->velY + step;
        if (dv < 0) {
            dv = -dv;
        }

        if (dv < 0x300) {
            groundY = Zako_GetGroundY_80056C78(actor, 0, 0, 0) - 0x96;
            maxY = y + 0x12C;
            if (groundY < maxY) {
                actor->posY = groundY;
                return;
            }

            actor->posY = maxY;
            actor->velY = actor->velY + step;
        }
    } else {
        m = D_800EC410_game.frame;
        m = m % 30;
        if (m == 0 || m == 5) {
            pos.x = actor->posX;
            pos.y = -0x8E4;
            pos.z = actor->posZ;
            Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)&D_800B1E04_waterRing, 1, 0, 0);
        }
    }
}

void ZakoAI_Type0A_58_Bob_8013DAD8(Zako *z) {
    s32 dy;
    s32 bob;

    dy = D_800EC2C8_playerPosY - z->posY;
    Zako_StepOrbitAngle_80055A08(z, 8);
    bob = (rsin(z->orbitAngle) * 200) >> 12;
    ZakoAI_Type0A_58_Clamp_8013D968(&dy, 5, -5);
    ZakoAI_Type0A_58_SetHeight_8013D9A4(z, dy, z->homeY + z->velY + bob);
}

void ZakoAI_Type0A_58_StartDecelerate_8013DB6C(Zako *z) {
    z->state = ZAKO_T0A_58_STATE_SLOW;
    z->anim = 3;
    z->animFrame = z->animTable[3].start;
    z->turnLeft = 0;
    z->unkA8 = 0x108;
    z->flags.w = z->flags.w & 0xFFFEFFFF;
}

s32 ZakoAI_Type0A_58_MoveToPathPoint_8013DBAC(Zako *z, s16 speed) {
    s32 dy;
    SVECTOR *pt;

    pt = (SVECTOR *)z->path + z->pathIdx;
    dy = pt->vy - z->posY;
    ZakoAI_Type0A_58_Clamp_8013D968(&dy, 0xA, -0xA);
    z->velY = dy;
    return Zako_WalkToXZ_80055AC0(z, pt->vx, pt->vz, speed) != 0;
}

s32 ZakoAI_Type0A_58_Patrol_8013DC34(Zako *z, s16 speed) {
    s32 arrived;

    arrived = 0;

    if (z->pathLen != 0) {
        if (ZakoAI_Type0A_58_MoveToPathPoint_8013DBAC(z, speed) != 0) {
            ZakoAI_Type0A_58_StartDecelerate_8013DB6C(z);
            arrived = 1;
        }

        Obj_ApplyVelocity_80055510(z);
    } else {
        if (Zako_WalkToXZ_80055AC0(z, z->unkBC, z->unkC0, speed) != 0) {
            ZakoAI_Type0A_58_StartDecelerate_8013DB6C(z);
            arrived = 1;
        }

        ZakoAI_Type0A_58_Bob_8013DAD8(z);
        z->posX = z->posX + z->velX;
        z->posZ = z->posZ + z->velZ;
    }

    return arrived;
}

// Called through a cast where the bytes need it: calls that pass 4 arguments.
s32 ZakoAI_Type0A_58_CheckStopMove_8013DCF8(Zako *z, s32 radius) {
    s32 dx;
    s32 dz;
    s32 hit;
    s32 ret;

    ret = 0;

    if (z->pathLen != 0) {
        dx = z->unkBC - z->posX;
        dz = z->unkC0 - z->posZ;
        hit = ((dx * dx) + (dz * dz)) < (radius * radius);
    } else {
        ZakoAI_Type0A_58_Bob_8013DAD8(z);
        hit = Zako_IsOutsideArea_80055390(z, 0);
    }

    if (hit != 0) {
        ZakoAI_Type0A_58_StartDecelerate_8013DB6C(z);
        ret = 1;
    }

    return ret;
}

// declared void, but CheckStopMove's v0 passes through and ZakoAI_Type0A_58_Update tests it
// Called through a cast where the bytes need it: calls that read an s32 return value.
void ZakoAI_Type0A_58_Lunge_8013DDA8(Zako *z, s16 speed) {
    s32 vx;
    s32 vz;
    s32 newX;
    s32 newZ;

    Zako_SetForwardVel_80056220(z, speed);
    vx = z->velX;
    newX = z->posX + vx;
    vz = z->velZ;
    newZ = z->posZ + vz;
    z->posX = newX;
    z->posZ = newZ;
    ((void (*)(Zako *, s32, s32, s32))ZakoAI_Type0A_58_CheckStopMove_8013DCF8)(z, speed, vx, vz);
}

void ZakoAI_Type0A_58_HitSphereAhead_8013DE0C(Zako *z, s32 dist, s32 radius) {
    Vec3s pos;

    pos.x = z->posX + ((z->dir.vx * dist) >> 12);
    pos.y = z->posY;
    pos.z = z->posZ + ((z->dir.vz * dist) >> 12);
    Zako_AddHitSphereNear_80058240(z, radius, pos.x, pos.y, pos.z, z->attack, z->collFlags);
}

void ZakoAI_Type0A_58_AttackSE_8013DEA8(Zako *z) {
    s32 frame;
    s32 se;

    frame = z->animFrame - z->animTable[z->anim].start;
    if (frame == 0x14) {
        se = 0xB4;
        Obj_PlaySE_80055424(z, se);
        return;
    }

    se = 0x69;

    if (frame == 0x19) {
        Obj_PlaySE_80055424(z, se);
    }
}

void ZakoAI_Type0A_58_FrontEffect_8013DF04(Zako *z) {
    Pos3 pos;

    pos.x = z->posX + ((z->dir.vx * 0x19) >> 9);
    pos.z = -0x8E4;
    pos.y = z->posZ + ((z->dir.vz * 0x19) >> 9);
    Effect_Spawn_80069918(EFFECT_SPLASH, &pos);
    Obj_PlaySE_80055424(z, SE_ZAKO_TYPE0A_58_FRONT_EFFECT);
}

void ZakoAI_Type0A_58_Decelerate_8013DF8C(Zako *z) {
    s32 speed;

    Zako_StepSpeedRamp_80056DE4(z, 0, 0, -4);
    speed = ((u16)z->unkA8 << 0x10) >> 0x13;
    z->posX += (z->dir.vx * speed) >> 0xC;
    z->posZ += (z->dir.vz * speed) >> 0xC;
}

void ZakoAI_Type0A_58_BackOff_8013E004(Zako *actor)
{
    int speed;
    int x;
    int z;

    if (actor->unkA8 != 0)
        actor->unkA8 -= 20;
    speed = (actor->unkA8 >> 3) + 33;
    x = actor->dir.vx * speed;
    z = actor->dir.vz * speed;
    actor->posX -= x >> 12;
    actor->posZ -= z >> 12;
}

// Shared by types 0x0A and 0x58 (from the code).
void ZakoAI_Type0A_58_Update_8013E068(Zako *obj) {
    s32 d;
    s32 k;

    if (!((obj->flags.w >> 3) & 1)) {
        obj->turnSpeed = 0x16;
        obj->shadowSize = 0x64;
        obj->radius = 0xC8;
        obj->attack = 1;
        // class 0x100 stays a number: the shark's hit spheres copy this word and meet Spike only in the water, where
        // Player_HandleContact_80067028 reads it as the swim hurt, the same as class 0x200 (from the code)
        obj->collFlags = -0x7EFF;
        obj->height = 0;
        obj->heading = 0;
        obj->unkA8 = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->flags.w |= ZAKO_FLAG_WIDE_CULL;
        obj->searchRadius = obj->areaRadius;
        obj->areaRadius -= 0x190;
        obj->flags.w &= ~ZAKO_FLAG_ORBIT_REV;

        if (obj->pathLen != 0) {
            Zako_WarpToPathPoint_80058658(PTOI(int, obj), 0);
            Zako_FacePathPoint_8005868C(obj, 1);
            obj->pathIdx = 0;
            obj->turnSpeed = 0x5B;
        }

        ZakoAI_Type0A_58_TurnAround_8013D850(obj);
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    switch (obj->state) {
    case ZAKO_T0A_58_STATE_PATROL:
        if (obj->unkA8 != 0) {
            obj->unkA8 -= 20;
        }

        if (ZakoAI_Type0A_58_Patrol_8013DC34(obj, (obj->unkA8 >> 3) + 0x21) == 0 && ZakoAI_Type0A_58_CanCharge_8013D8BC(obj) != 0) {
            obj->state = ZAKO_T0A_58_STATE_ATTACK;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
        }
        break;
    case ZAKO_T0A_58_STATE_ATTACK:
        d = obj->animTable[obj->anim].end;
        if (obj->animFrame < d - 0x19) {
            if (obj->pathLen == 0) {
                Obj_TurnToward_8005687C(obj, D_800EC2A0_player.posX - obj->posX, D_800EC2A0_player.posZ - obj->posZ, 0, 0x5B);
            }
        } else {
            k = obj->animFrame < d - 0xF ? (d - obj->animFrame) * 3 + 0x21 : 0x21;
            if (((s32 (*)(Zako *, s16))ZakoAI_Type0A_58_Lunge_8013DDA8)(obj, k) != 0) {
                break;
            }

            ZakoAI_Type0A_58_HitSphereAhead_8013DE0C(obj, 0x190, 0xC8);
        }

        ZakoAI_Type0A_58_AttackSE_8013DEA8(obj);

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T0A_58_STATE_SWIM_ON;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
        }
        break;
    case ZAKO_T0A_58_STATE_SWIM_ON:
        ZakoAI_Type0A_58_Lunge_8013DDA8(obj, 0x21);
        break;
    case ZAKO_T0A_58_STATE_SLOW:
        ZakoAI_Type0A_58_Decelerate_8013DF8C(obj);

        if (obj->animFrame >= obj->animTable[obj->anim].start + 0x23) {
            ZakoAI_Type0A_58_FrontEffect_8013DF04(obj);
            obj->state = ZAKO_T0A_58_STATE_BACK_OFF;
            obj->unkA8 = 0x280;
        }
        break;
    case ZAKO_T0A_58_STATE_BACK_OFF:
        ZakoAI_Type0A_58_BackOff_8013E004(obj);

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            ZakoAI_Type0A_58_TurnAround_8013D850(obj);
            obj->state = ZAKO_T0A_58_STATE_PATROL;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
        }
        break;
    }
}

// ---- Zako type 0x1D -------------------------------------------------------

void ZakoAI_Type1D_EnterHitState_8013E3A0(Zako *actor) {
    actor->state = ZAKO_T1D_STATE_FLIPPED;
    actor->anim = 1;
    actor->animFrame = actor->animTable[1].start;
    actor->unkA8 = 0x14;
    actor->velZ = 0;
    actor->velY = 0;
    actor->velX = 0;
    actor->animFrame = actor->animTable[actor->anim].start + 0xA;
}

void ZakoAI_Type1D_CheckHits_8013E3F4(Zako *z) {
    s32 state;

    if (z->state == 6) {
        return;
    }

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        ZakoAI_Type1D_EnterHitState_8013E3A0(z);
    }

    state = z->state;
    switch (state) {
    case ZAKO_T1D_STATE_SIDE_WALK:
    case ZAKO_T1D_STATE_SIDE_DASH:
        z->hit[0] = Zako_AddHitSphereNear_80058240(z, 100, z->posX, z->posY, z->posZ, z->attack, z->collFlags);
        // fall through
    default:
        if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
            Obj_PlaySE_80055424(z, 0x67);
            Zako_SpawnDeflectSparks_8005746C(z, 0, 0, 0);
            ZakoAI_Type1D_EnterHitState_8013E3A0(z);
        }
        break;
    case ZAKO_T1D_STATE_FLIPPED:
    case ZAKO_T1D_STATE_ON_BACK:
    case ZAKO_T1D_STATE_RIGHT_ITSELF:
        if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
            if ((z->flags.b[0] >> 7) == 0) {
                Zako_TakeHit_80052600(z);
                Zako_PlayHitEffect_80052884(z);
            }
        }
        break;
    }
}

void ZakoAI_Type1D_Wander_8013E518(Zako *z) {
    s32 nx;
    s32 nz;
    s16 vx;

    if (Zako_Wander_80055DE0((struct Actor *)z, z->unkA8, 0x400) != 0) {
        z->state = ZAKO_T1D_STATE_SIDE_DASH;
    }

    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    if (((D_800AE9D0_rand1 >> 8) & 0x1F) == 0) {
        nx = z->velX;
        nz = z->velZ;
        z->velX = -nx;
        z->velZ = -nz;
    }

    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    if (((D_800AE9D0_rand1 >> 8) & 0x1F) == 0) {
        z->velZ = 0;
        z->velY = 0;
        z->velX = 0;
    }

    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    if (((D_800AE9D0_rand1 >> 8) & 0x1F) == 0) {
        if (z->unkA8 == 0x14) {
            z->unkA8 = 0x23;
            z->velX = (u16)z->velX * 2;
            z->velZ = (u16)z->velZ * 2;
        } else {
            vx = z->velX;
            z->unkA8 = 0x14;

            if ((vx * vx) + (z->velZ * z->velZ) >= 0x1A) {
                z->velX = vx >> 1;
                z->velZ = z->velZ >> 1;
            }
        }
    }

    Zako_WalkSnap_80055480(z);
}

// Type1D state 4, same as 044800 ZakoAI_Type1D_NearSpikeImmune_8013D444: height -0x3C / 0x3C by the 0x96 Spike box, flags bit 7 within 0x64 (ZakoAI_Type1D_CheckHits then skips Zako_TakeHit).
void ZakoAI_Type1D_NearSpikeImmune_8013E67C(Zako *z) {
    if (Player_IsWithinBoxXYZ_80056ECC(z, 0x96) != 0) {
        z->height = -0x3C;
    } else {
        z->height = 0x3C;
    }

    if (Player_IsWithinBoxXYZ_80056ECC(z, 0x64) != 0) {
        z->flags.w |= 0x80;
    } else {
        z->flags.w &= ~0x80;
    }
}

// turnLeft is used here as a strafe timer (speed scales by turnLeft / 10 below 11) and turnStep only for its sign (side)
void ZakoAI_Type1D_Strafe_8013E6E4(Zako *z) {
    SVECTOR step;
    s16 speed;
    s16 timer;

    timer = z->turnLeft;
    if (timer != 0) {
        if (timer >= 11) {
            speed = z->unkA8 * 2;
        } else {
            speed = (z->unkA8 * timer / 10) * 2;
        }

        if (z->turnStep > 0) {
            step.vx = (z->dir.vz * speed) >> 12;
            step.vz = (-(z->dir.vx * speed)) >> 12;
        } else {
            step.vx = (-(z->dir.vz * speed)) >> 12;
            step.vz = (z->dir.vx * speed) >> 12;
        }

        if (Zako_IsOutsideArea_80055390(z, 0) == 0) {
            z->posX += step.vx;
            z->posZ += step.vz;
            z->posY = Zako_GetGroundY_80056C78(z, 0, 0, 0);
        }
    } else {
        z->state = ZAKO_T1D_STATE_SIDE_WALK;
    }
}

void ZakoAI_Type1D_InitStats_8013E834(Zako *obj) {
    obj->shadowSize = 50;
    obj->turnSpeed = 91;
    obj->radius = 50;
    // class 0x200 stays a number on a body only Spike touches (collision.h)
    obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x204;
    obj->attack = 0x600;
    obj->height = 60;
    obj->flags.w &= ~0x10000;
    obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
    obj->hitAnim = 2;
    obj->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    obj->drops = 0;
    obj->anim = 0;
    obj->animFrame = obj->animTable[0].start;
    obj->unkA8 = 35;
}

void ZakoAI_Type1D_Update_8013E8B4(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        ZakoAI_Type1D_InitStats_8013E834(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (z->kbMode != ZAKO_KB_NONE) {
        if (((z->flags.w >> 10) & 1) == 0) {
            z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_EULER;
            z->rotX = (z->rotX + 0x1B8) % 0x1000;
        } else {
            z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
        }

        return;
    }

    if ((z->flags.w >> 20) & 1) {
        z->flags.w &= ~ZAKO_FLAG_KB_DONE;
        Obj_PlaySE_80055424(z, 0x15);
        Zako_Defeat_80051F3C(z);
    }

    ZakoAI_Type1D_CheckHits_8013E3F4(z);

    switch (z->state) {
    case ZAKO_T1D_STATE_SIDE_WALK:
        ZakoAI_Type1D_Wander_8013E518(z);
        break;
    case ZAKO_T1D_STATE_SIDE_DASH:
        ZakoAI_Type1D_Strafe_8013E6E4(z);
        break;
    case ZAKO_T1D_STATE_FLIPPED:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T1D_STATE_ON_BACK;
            z->anim = 2;
            z->animFrame = z->animTable[2].start;
        }
        break;
    case ZAKO_T1D_STATE_ON_BACK:
        ZakoAI_Type1D_NearSpikeImmune_8013E67C(z);

        if (Zako_IsSpikeInBoxXYZ_80057014(z, 0x200) == 0) {
            z->state = ZAKO_T1D_STATE_RIGHT_ITSELF;
            z->anim = 3;
            z->animFrame = z->animTable[3].start;
            z->flags.w &= ~0x80;
            z->height = 0x3C;
        }
        break;
    case ZAKO_T1D_STATE_RIGHT_ITSELF:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T1D_STATE_SIDE_WALK;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Zako_MoveTowardHome_80055694(z, z->unkA8, 0x400);
        }
        break;
    }
}

// ---- Zako type 0x32 -------------------------------------------------------

void ZakoAI_Type32_Update_8013EAF8(Zako *z) {
    u8 state;

    if (!((z->flags.w >> 3) & 1)) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->unkA8 = 0;
        z->unk8F = 0;
        z->anim = 0;
        z->flags.w |= 0x10000;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    Zako_OrbitPoint_80056258(z, z->homeX, z->homeZ, z->areaRadius, (z->unkA8 >> 3) + 4);
    state = z->state;
    switch (state) {
    case ZAKO_T32_STATE_CIRCLE:
        if (Zako_IsSpikeInBoxXYZ_80057014(z, 0x15E) != 0) {
            z->state = ZAKO_T32_STATE_DART;
        }
        break;
    case ZAKO_T32_STATE_DART:
        if (Zako_StepSpeedRamp_80056DE4(z, 0x14, D_800E7890_zakoCtl.value1 + 0x50, -6 - D_800E7890_zakoCtl.value2) != 0) {
            z->unkA8 = 0;
            z->state = ZAKO_T32_STATE_CIRCLE;
        }
        break;
    }
}

// ---- Zako type 0x28 -------------------------------------------------------

void ZakoAI_Type28_LoadModelAtZako_8013EC38(Zako *src, ShotModel *dst, void *model) {
    Zako_SetTypeModel_80052058((Zako *)dst, PTOI(s32, model));
    Zako_GetAnimTable_800520C8((Zako *)dst, PTOI(s32, model));
    dst->animFrame = 0;
    dst->dir.pad = 3;
    *(Bytes8 *)&dst->dir = *(Bytes8 *)&src->dir;     // a byte-aligned 8-byte copy, not an SVECTOR assignment
    dst->posX = src->posX;
    dst->posY = src->posY;
    dst->posZ = src->posZ;
}

void ZakoAI_Type28_DrawShot_8013ECD8(s32 slot, s32 size) {
    VECTOR scale;
    ShotModel *self;

    self = &D_801417F8_type28ShotModel[slot];
    if (Obj_IsOffscreen_80051430((VECTOR *)&self->posX, 0, 0) == 0) {
        scale.vx = scale.vy = scale.vz = size << 8;
        Matrix_FromDir_8001486C(&self->dir, self->boneMats);
        ScaleMatrix(self->boneMats, &scale);
        Model_PoseBones_800157A0((SkinnedModel *)self, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)self);
        Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (SkinnedModel *)self);
    }
}

void ZakoAI_Type28_InitShots_8013EDA0(Zako *z) {
    s32 i;

    ZakoAI_Type28_LoadModelAtZako_8013EC38(z, D_801417F8_type28ShotModel, (void *)0x83);

    for (i = 7; i >= 0; i--) {
        D_80141758_type28Shots[i].timer = 0;
    }

    Zako_AddFrameHook_800575A8(ZakoAI_Type28_UpdateShots_8013F044);
}

s32 ZakoAI_Type28_FindFreeShot_8013EDF4(void) {
    s32 i;

    for (i = 7; i >= 0; i--) {
        if (D_80141758_type28Shots[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type28_FireShot_8013EE30(Zako *z, s32 height, s16 dist) {
    ZakoType28Shot *shot;
    s32 slot;
    s16 sn;
    s16 cs;

    slot = ZakoAI_Type28_FindFreeShot_8013EDF4();
    if (slot != -1) {
        shot = &((ZakoType28Shot *)&D_80141758_type28Shots)[slot];
        sn = rcos(z->heading);
        cs = rsin(z->heading);
        shot->x = z->posX + ((sn * dist) >> 12);
        shot->y = z->posY - height;
        shot->z = z->posZ + ((cs * dist) >> 12);
        shot->vx = sn / 48;
        shot->vz = cs / 48;
        shot->vy = -0x28;
        shot->timer = (u16)shot->timer + 1;
        shot->owner = z->slot;
    }
}

s32 ZakoAI_Type28_ShotInGround_8013EF68(ZakoType28Shot *pos) {
    return Ground_GetHeight_80043420(pos->x, pos->y, pos->z) < pos->y;
}

void ZakoAI_Type28_ShotTrail_8013EFA4(Pos3 *src) {
    Pos3 pos;

    pos.x = src->x;
    pos.z = src->z;
    pos.y = src->y;
    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &pos);
}

void ZakoAI_Type28_ShotBurst_8013EFE4(ZakoType28Shot *pos) {
    u16 fxPos[3];
    s32 i;

    i = 0;
    do {
        i += 1;
        fxPos[0] = pos->x;
        fxPos[1] = pos->y;
        fxPos[2] = pos->z;
        Effect_Spawn_80069918(0xA, fxPos);
    } while (i < 0x20);
}

void ZakoAI_Type28_UpdateShots_8013F044(void) {
    ZakoType28Shot *p;
    Zako *owner;
    s32 i;
    ShotModel *g = D_801417F8_type28ShotModel;

    for (i = 7; i >= 0; i--) {
        p = &D_80141758_type28Shots[i];
        if (p->timer != 0) {
            p->timer++;
            p->vy += 4;
            owner = &D_800E6A20_zako[p->owner];
            ZakoAI_Type28_ShotTrail_8013EFA4((Pos3 *)p);
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;

            if (Zako_PopHitResult_8005830C(owner, 0) == CONTACT_ATTACK_LANDED) {
                p->timer = 0;
                ZakoAI_Type28_ShotBurst_8013EFE4(p);
                Obj_PlaySE_80055424(owner, 0x6B);
                continue;
            }

            if (ZakoAI_Type28_ShotInGround_8013EF68(p) != 0 || owner->posY + 0x600 < p->y) {
                p->timer = 0;
                ZakoAI_Type28_ShotBurst_8013EFE4(p);
                continue;
            }

            g->posX = p->x;
            g->posY = p->y;
            g->posZ = p->z;
            g->dir.vx = p->vx;
            g->dir.vy = p->vy;
            g->dir.vz = p->vz;
            VectorNormalSS(&g->dir, &g->dir);
            ZakoAI_Type28_DrawShot_8013ECD8(0, 3);
            owner->hit[0] = PTOI(s32, Zako_AddHitSphere_8005815C(owner, 0x1E, p->x, p->y, p->z, 1, 0x203));
        }
    }
}

void ZakoAI_Type28_BurrowEffect_8013F220(int z) {
    Zako_SpawnEffect_80057524((Zako *)z, EFFECT_FLASH_WHITE, 0, 0, 0);
}

void ZakoAI_Type28_CheckSpikeHit_8013F24C(Zako *e) {
    if ((e->contact >> 28) == CONTACT_HIT_BY_ATTACK && ((e->flags.w >> 1) & 1) == 0) {
        e->prevAnim = e->anim;
        e->anim = e->hitAnim;
        e->animFrame = e->animTable[e->anim].start;
        Zako_SpawnHitEffect_800573C0(e, 0, 0, 0);
        Zako_TakeHit_80052600(e);
        Zako_PlayHitEffect_80052884(e);
    }
}

void ZakoAI_Type28_StartEmerge_8013F2DC(Zako *z) {
    u16 frame;

    z->state = ZAKO_T28_STATE_EMERGE;
    z->anim = 1;
    frame = z->animTable[1].start;
    z->velZ = 0;
    z->velY = 0;
    z->velX = 0;
    z->animFrame = frame;
    ZakoAI_Type28_BurrowEffect_8013F220(PTOI(int, z));
    Obj_TurnToward_8005687C(z, (D_800EC2A0_player.posX - z->posX), (D_800EC2A0_player.posZ - z->posZ), 0, 0x1000);
}

void ZakoAI_Type28_Fire_8013F36C(Zako *z) {
    z->unk8F++;
    if (z->unk8F < 2) {
        ZakoAI_Type28_FireShot_8013EE30(z, 0x46, 0xA0);
        Obj_PlaySE_80055424(z, 0x4B);
    } else {
        Obj_PlaySE_80055424(z, 0x48);
    }
}

void ZakoAI_Type28_InitStats_8013F3D0(Zako *z) {
    s16 hx;

    hx = z->homeX;
    z->radius = 0xC8;
    z->turnSpeed = 0x5B;
    z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
    z->hitAnim = 5;
    z->weight = 8;
    z->size = 0xE;
    z->drops = 1;
    z->anim = 1;
    z->shadowSize = 0;
    z->attack = 0;
    z->flags.w &= ~ZAKO_FLAG_HITTABLE;
    z->animFrame = z->animTable[1].start;
    Obj_Countdown_800558AC(z, (hx % 60) + 0x3C);
    Zako_DisableCollision_80051E54(z);
}

s32 ZakoAI_Type28_CheckShotHit_8013F4A8(Zako *z) {
    u32 contact;

    Zako_TurnToPlayer_8005698C(z);
    contact = z->contact >> 0x1C;
    if (contact == CONTACT_ATTACK_LANDED) {
        z->state = contact;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        ZakoAI_Type28_BurrowEffect_8013F220(PTOI(int, z));
        return 1;
    }

    return 0;
}

void ZakoAI_Type28_Update_8013F504(Zako *z) {
    s32 state;
    s32 anim;

    if (!((z->flags.w >> 3) & 1)) {
        ZakoAI_Type28_InitStats_8013F3D0(z);
        z->shadowSize = 0x64;
        z->size = 0;
        z->countdown = 0;
        z->flags.w = z->flags.w & ~1;
        ZakoAI_Type28_InitShots_8013EDA0(z);
        z->flags.w = z->flags.w | ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    state = z->state;
    switch (state) {
    case ZAKO_T28_STATE_HIDDEN:
        z->size = 0;
        Shadow_Draw_8001F624(&z->posX, Zako_GetGroundY_80056C78(z, 0, 0, 0), z->shadowSize, z->groundTilt);

        if ((Obj_Countdown_800558AC(z, -1) == 0) &&
            (Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, 0x5DC) == 0)) {
            ZakoAI_Type28_StartEmerge_8013F2DC(z);
            z->size = 0xE;
            Zako_EnableCollision_80051DEC(z);
        }
        break;
    case ZAKO_T28_STATE_EMERGE:
        Zako_TurnToPlayer_8005698C(z);
        anim = z->anim;
        if (z->animFrame >= z->animTable[anim].end) {
            if (anim == 1) {
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            } else {
                z->state = ZAKO_T28_STATE_FIRE;
                z->anim = state;
                z->animFrame = z->animTable[3].start;
                z->unk8F = 0;
            }
        }
        break;
    case ZAKO_T28_STATE_FIRE:
        if (ZakoAI_Type28_CheckShotHit_8013F4A8(z) == 0) {
            if (z->animFrame == z->animTable[z->anim].start + 0x14) {
                ZakoAI_Type28_Fire_8013F36C(z);
            }

            if (z->unk8F >= 3) {
                z->state = ZAKO_T28_STATE_SINK;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                ZakoAI_Type28_BurrowEffect_8013F220(PTOI(int, z));
            }
        }
        break;
    case ZAKO_T28_STATE_SINK:
        Zako_DisableCollision_80051E54(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T28_STATE_HIDDEN;
            z->anim = 1;
            z->animFrame = z->animTable[1].start;
            ZakoAI_Type28_BurrowEffect_8013F220(PTOI(int, z));
            Obj_Countdown_800558AC(z, 0x3C);
        }
        break;
    }

    ZakoAI_Type28_CheckSpikeHit_8013F24C(z);
}

// ---- Zako type 0x36 -------------------------------------------------------

// From the code: a sphere of radius 0x96 in front of the boat, an attack shape with attack 0 and collision flags 0x100.
// Player_HandleContact_80067028 takes no cookie for it (Player_Damage_8005E720 gets 0), shows no hit flash and, Spike
// on foot (not swimming, climbing or on a segment), puts him in PLAYER_STATE_STAGGER, knocked back; the seventh contact
// taken while he is still in 0x1B / 0x1C becomes class 0x200, row 2: PLAYER_STATE_HURT. After a contact lands
// (CONTACT_ATTACK_LANDED) no sphere for 10 updates (unkDE).
void ZakoAI_Type36_PushSphere_8013F790(Zako *z) {
    u8 cooldown;

    if (z->state == ZAKO_T36_STATE_WRECKED) {
        return;
    }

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
        (z->posX + ((z->dir.vx * 25) >> 9)),
        (z->posY - 0xBE),
        (z->posZ + ((z->dir.vz * 25) >> 9)),
        0, COLLSHAPE_KNOCK_SLIDE);
}

void ZakoAI_Type36_FireShot_8013F878(Zako *z, s32 phase) {
    SVECTOR pos;
    SVECTOR vel;

    if (phase == 0) {
        vel.vx = z->dir.vx / 32;
        vel.vy = z->dir.vy / 32;
        vel.vz = z->dir.vz / 32;
        pos.vx = z->posX + ((z->dir.vx * 45) >> 9);
        pos.vy = z->posY - 0xBE;
        pos.vz = z->posZ + ((z->dir.vz * 45) >> 9);
        Obj_PlaySE_80055424(z, 0x58);
        EnemyShot_Spawn_80059324(&pos, z, 1, PTOI(s32, &vel));
    } else if (phase == 2) {
        Obj_PlaySE_80055424(z, 0x58);
    }
}

void ZakoAI_Type36_Wreck_8013F984(Zako *z) {
    z->state = ZAKO_T36_STATE_WRECKED;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    Zako_SetTypeModel_80052058(z, 0x9F);
    z->status = 1;
    Zako_DisableCollision_80051E54(z);
}

void ZakoAI_Type36_WreckEffect_8013F9D4(Zako *z) {
    SVECTOR pos;

    pos.vx = z->posX;
    pos.vy = z->posY - 0x64;
    pos.vz = z->posZ;
    Effect_SpawnChunks_80070310(&pos, (ChunkParams *)&D_80141200_type36WreckChunks[0]);
    Effect_SpawnChunks_80070310(&pos, (ChunkParams *)&D_80141200_type36WreckChunks[1]);
    Zako_ShakeCamera_800553EC(z, CAMERA_SHAKE_SMALL);
    Obj_PlaySE_80055424(z, 0x79);
}

s32 ZakoAI_Type36_CheckSpikeHit_8013FA50(Zako *z) {
    CollisionShape *shape;

    if ((z->contact >> 0x1C) != CONTACT_HIT_BY_ATTACK) {
        return 0;
    }

    shape = Collision_GetShape_800721D0((u16)z->contact & CONTACT_NODE_MASK);
    Zako_TakeDamage_800525C0(z, shape);
    Zako_SpawnHitEffect_800573C0(z, (s16) (*(u16 *)&shape->x - z->posX), (s16) (z->posY - *(u16 *)&shape->y), (s16) (*(u16 *)&shape->z - z->posZ));
    Obj_PlaySE_80055424(z, 0x60);

    if (z->life != 0) {
        z->hitFlash = 0x14;
        z->state = ZAKO_T36_STATE_HIT;
        z->anim = 2;
        z->animFrame = z->animTable[2].start;
    } else {
        ZakoAI_Type36_Wreck_8013F984(z);
        ZakoAI_Type36_WreckEffect_8013F9D4(z);
    }

    return 1;
}

void ZakoAI_Type36_CheckSignal_8013FB40(Zako *z) {
    if (z->monkeySignal == ZAKO_SIGNAL_MONKEY_RESTORE) {
        ZakoAI_Type36_Wreck_8013F984(z);
        z->monkeySignal = 0;
    }
}

void ZakoAI_Type36_Update_8013FB7C(Zako *obj) {
    SVECTOR v;
    u16 t;

    if (!((obj->flags.w >> 3) & 1)) {
        obj->turnSpeed = 0x16;
        obj->radius = 0xC8;
        obj->height = 0x190;
        obj->weight = 0xA;
        obj->shadowSize = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->life = 0x14;
        obj->flags.w |= ZAKO_FLAG_HAS_ATTACH;
        obj->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(obj, 1, 1));
        Zako_SpawnType_80056BE4(0x3B, 0, obj->slot);
        obj->state = ZAKO_T36_STATE_REST;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->unkDE = 0;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);
    ZakoAI_Type36_CheckSignal_8013FB40(obj);

    switch (obj->state) {
    case ZAKO_T36_STATE_REST:
        Zako_TurnToPlayer_8005698C(obj);

        if (ZakoAI_Type36_CheckSpikeHit_8013FA50(obj) == 0 && Obj_Countdown_800558AC(obj, -1) == 0 &&
            Zako_IsPlayerOutOfRange_8005656C(obj, obj->posX, obj->posY, obj->posZ, 0xC00) == 0) {
            obj->state = ZAKO_T36_STATE_WAIT_FIRE;
            D_80141868_type36FireSignal = 0;
        }
        break;
    case ZAKO_T36_STATE_WAIT_FIRE:
        Zako_TurnToPlayer_8005698C(obj);

        if (ZakoAI_Type36_CheckSpikeHit_8013FA50(obj) == 0 && D_80141868_type36FireSignal != 0) {
            obj->state = ZAKO_T36_STATE_FIRE;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
            obj->unk8F = 0;
        }
        break;
    case ZAKO_T36_STATE_FIRE:
        Zako_TurnToPlayer_8005698C(obj);
        ZakoAI_Type36_FireShot_8013F878(obj, obj->animFrame - obj->animTable[obj->anim].start - 1);

        if (ZakoAI_Type36_CheckSpikeHit_8013FA50(obj) == 0 && obj->animFrame >= obj->animTable[obj->anim].end) {
            if (++obj->unk8F >= 3) {
                obj->state = ZAKO_T36_STATE_REST;
                obj->anim = 0;
                obj->animFrame = obj->animTable[0].start;
                Obj_Countdown_800558AC(obj, 0x5A);
            }
        }
        break;
    case ZAKO_T36_STATE_WRECKED:
        obj->status = 1;

        if (D_800EC410_game.frame % 40 < 5) {
            v.vx = (u16)obj->posX + (RAND1() - 0x80) * 2;
            v.vy = (u16)obj->posY - RAND1() - 0x64;
            v.vz = (u16)obj->posZ + (RAND1() - 0x80) * 2;
            Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &v);
        }
        break;
    case ZAKO_T36_STATE_HIT:
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T36_STATE_REST;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
        }
        break;
    }

    ZakoAI_Type36_PushSphere_8013F790(obj);
}

// ---- Zako types 0x30, 0x3B ------------------------------------------------

void ZakoAI_Type30_3B_AttachEffect_8013FEF8(Zako *z) {
    Vec3s glow;
    Vec3s *pos;

    pos = (Vec3s *)z->attach0;
    glow.x = pos->x;
    glow.y = pos->y + 0xDC;
    glow.z = pos->z;
    Effect_DrawGlow_8006AC50((SVECTOR *)&glow, 2, 0);
}

// From the code: copies the parent's attach point, dir and heading; Dexter's Island's ZakoAI_Type30_3B_FollowParent
// copies only the point, 0xBE lower (y + 0xBE; y grows down). Room 0x17 places this overlay's 0x3B.
void ZakoAI_Type30_3B_Room17FollowParent_8013FF44(Zako *destination, Zako *source)
{
    SVECTOR *position = (SVECTOR *)source->attach0;

    destination->posX = position->vx;
    destination->posY = position->vy;
    destination->posZ = position->vz;
    destination->dir = source->dir;
    destination->heading = source->heading;
}

// serves types 0x30 and 0x3B (main's ZakoAI_Type30_3B handler slot); ZakoAI_Type36_Update spawns it as 0x3B
void ZakoAI_Type30_3B_Update_8013FF9C(Zako *z) {
    Zako *parent;

    parent = &D_800E6A20_zako[z->parent];

    if (!((z->flags.w >> 3) & 1)) {
        z->turnSpeed = 0x44;
        z->shadowSize = 0;
        z->flags.w |= (ZAKO_FLAG_HAS_ATTACH | ZAKO_FLAG_NO_FALL_KILL);
        z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 6, 0x45));
        z->state = ZAKO_T30_3B_ROOM17_STATE_WAIT;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    if (parent->state == ZAKO_T36_STATE_WRECKED) {
        Zako_Kill_80051EB8(z, 0);
    }

    ZakoAI_Type30_3B_Room17FollowParent_8013FF44(z, parent);
    ZakoAI_Type30_3B_AttachEffect_8013FEF8(z);

    switch (z->state) {
    case ZAKO_T30_3B_ROOM17_STATE_WAIT:
        if (parent->state == ZAKO_T36_STATE_WAIT_FIRE) {
            z->state = ZAKO_T30_3B_ROOM17_STATE_SIGNAL;
            z->anim = 2;
            z->animFrame = z->animTable[2].start;
            Obj_PlaySE_80055424(z, 0x52);
        }
        break;
    case ZAKO_T30_3B_ROOM17_STATE_SIGNAL:
        if (z->animFrame >= z->animTable[z->anim].end) {
            D_80141868_type36FireSignal = 1;
            z->state = ZAKO_T30_3B_ROOM17_STATE_FIRING;
            z->anim = 1;
            z->animFrame = z->animTable[1].start;
        }
        break;
    case ZAKO_T30_3B_ROOM17_STATE_FIRING:
        if (parent->state != ZAKO_T36_STATE_FIRE) {
            z->state = ZAKO_T30_3B_ROOM17_STATE_WAIT;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
        }
        break;
    }
}

// ---- Zako type 0x0F -------------------------------------------------------

s32 ZakoAI_Type0F_CanDrop_80140168(Zako *z) {
    s16 groundY;
    s32 playerY;
    s32 ret;

    groundY = Zako_GetGroundY_80056C78(z, 0, 0, 0);
    playerY = D_800EC2C8_playerPosY;
    ret = 0;

    if ((groundY >= playerY) && (z->posY < playerY)) {
        ret = Player_WithinXZ_80057114(z->homeX, z->homeZ, 0x600) != 0;
    }

    return ret;
}

void ZakoAI_Type0F_Circle_801401E0(Zako *z) {
    s32 offZ;

    z->orbitAngle = (z->orbitAngle + 0x22) % 0x1000;
    z->velX = (z->homeX + ((rcos(z->orbitAngle) * z->areaRadius) >> 12)) - z->posX;
    offZ = (rsin(z->orbitAngle) * z->areaRadius) >> 12;
    z->velY = z->homeY - z->posY;
    z->velZ = (z->homeZ + offZ) - z->posZ;
    Zako_SetMoveDir_80055544(z, &z->velX, 0x3C, 0);
    Zako_WalkOnGround_80056364(z, 0x40);
}

void ZakoAI_Type0F_ResetWhenFar_801402BC(Zako *e) {
    if (Player_WithinXZ_80057114(e->homeX, e->homeZ, 0xA00) == 0) {
        if ((e->flags.w >> 2) & 1) {
            u16 tmp;

            e->state = ZAKO_T0F_STATE_WAIT;
            e->anim = 0;
            tmp = e->animTable[0].start;
            e->posX = e->homeX;
            e->posY = e->homeY + 0x100;
            e->posZ = e->homeZ;
            e->animFrame = tmp;
        }
    }
}

void ZakoAI_Type0F_HitCheck_8014033C(Zako *z) {
    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T0F_STATE_ATTACK_LANDED;
        z->anim = 3;
        z->animFrame = z->animTable[3].start;
        Obj_PlaySE_80055424(z, 0x51);
        return;
    }

    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x96, z->posX,
                                (z->posY - (((u16)z->height << 0x10) >> 0x11)),
                                z->posZ, z->attack, z->collFlags);
}

void ZakoAI_Type0F_Update_801403E0(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->attack = 1;
        obj->shadowSize = 0x32;
        obj->turnSpeed = 0x5B;
        obj->collFlags = -0x7DFD;
        obj->radius = 0x58;
        obj->height = 0x114;
        obj->hitAnim = 4;
        obj->drops = 0;
        obj->state = ZAKO_T0F_STATE_WAIT;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->posY = obj->homeY + 0x100;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    switch (obj->state) {
    case ZAKO_T0F_STATE_WAIT:
        if (ZakoAI_Type0F_CanDrop_80140168(obj)) {
            obj->state = ZAKO_T0F_STATE_DROP;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
            obj->velY = 4;
            obj->hit[0] = Zako_AddHitSphereNear_80058240(obj, 1, obj->posX, obj->posY, obj->posZ, obj->attack, obj->collFlags);
        }
        break;
    case ZAKO_T0F_STATE_DROP:
        if (Zako_MoveAboveGround_80056400(obj, 0) == 0) {
            obj->state = ZAKO_T0F_STATE_CIRCLE;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
            Obj_PlaySE_80055424(obj, 0xA2);
        }

        obj->velY += 6;

        if (obj->anim == 1 && obj->animFrame == obj->animTable[obj->anim].end) {
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
        }
        break;
    case ZAKO_T0F_STATE_CIRCLE:
        ZakoAI_Type0F_HitCheck_8014033C(obj);
        ZakoAI_Type0F_Circle_801401E0(obj);
        ZakoAI_Type0F_ResetWhenFar_801402BC(obj);
        break;
    case ZAKO_T0F_STATE_ATTACK_LANDED:
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T0F_STATE_CIRCLE;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
        }
        break;
    }
}

// ---- Zako types 0x10, 0x4B ------------------------------------------------

void ZakoAI_Type10_4B_StartReturn_8014061C(Zako *z) {
    s32 angle;
    s32 sum;
    s32 rounded;

    z->state = ZAKO_T10_4B_STATE_RETURN;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_ROT_MODE;
    angle = Math_AngleXZ_80046360(z->homeX - z->posX, z->homeZ - z->posZ);
    sum = angle + 0x1000;
    rounded = sum;

    if (sum < 0) {
        rounded = angle + 0x1FFF;
    }

    z->orbitAngle = sum - ((rounded >> 0xC) << 0xC);
}

void ZakoAI_Type10_4B_StartAttack_801406A8(Zako *z) {
    z->state = ZAKO_T10_4B_STATE_WINDUP;
    z->anim = 2;
    z->animFrame = z->animTable[2].start;
    Obj_PlaySE_80055424(z, SE_ZAKO_START_ATTACK);
    z->flags.w &= ~1;
}

void ZakoAI_Type10_4B_KeepAboveGround_801406F8(s32 z) {
    Zako_MoveAboveGround_80056400((Zako *)z, 0x14);
}

void ZakoAI_Type10_4B_Return_80140718(Zako *z) {
    s16 tx;
    s16 tz;

    tx = z->homeX + ((rcos(z->orbitAngle) * z->areaRadius) >> 12);
    tz = z->homeZ + ((rsin(z->orbitAngle) * z->areaRadius) >> 12);
    if (Zako_MoveToPoint_80055738(z, tx, z->posY, tz, 0x14) != 0) {
        z->state = ZAKO_T10_4B_STATE_ORBIT;
        Obj_Countdown_800558AC(z, 0x1E);
    }

    Zako_ReturnToHomeY_80055BBC(z, 8);
    ZakoAI_Type10_4B_KeepAboveGround_801406F8(PTOI(s32, z));
}

void ZakoAI_Type10_4B_Charge_801407DC(Zako *entity) {
    s16 *dst;

    if (Zako_PopHitResult_8005830C(entity, 0) == CONTACT_ATTACK_LANDED) {
        Obj_PlaySE_80055424(entity, 0x5F);
        ZakoAI_Type10_4B_StartReturn_8014061C(entity);
        return;
    }

    if (entity->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(entity, 0x53, 0x37, 0);
    }

    if (Zako_MoveToPoint_80055738(entity, entity->unkBC, entity->unkBE, entity->unkC0,
                      ((u16)entity->unkA8 << 16) >> 19) != 0) {
        ZakoAI_Type10_4B_StartReturn_8014061C(entity);
        return;
    }

    dst = &entity->dir.vx;
    dst[0] = entity->velX;
    dst[1] = entity->velY;
    dst[2] = entity->velZ;
    entity->flags.w = (entity->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_DIR;
    Obj_ApplyVelocity_80055510(entity);
    entity->hit[0] = Zako_AddHitSphereNear_80058240(entity, (entity->radius + 0x32), entity->posX,
                                  (entity->posY - 0x1E), entity->posZ, 1, COLLSHAPE_KNOCK_SLIDE | 3);
}

s32 ZakoAI_Type10_4B_CheckSpikeHit_80140900(Zako *e) {
    if ((e->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        e->flags.w &= ~ZAKO_FLAG_ROT_MODE;
        e->prevAnim = e->anim;
        e->anim = e->hitAnim;
        e->animFrame = e->animTable[e->anim].start;
        Zako_TakeHit_80052600(e);
        Zako_PlayHitEffect_80052884(e);
        return 1;
    }

    return 0;
}

// Shared by types 0x10 and 0x4B (from the code).
void ZakoAI_Type10_4B_Update_80140984(Zako *z) {
    s32 y;
    u8 anim;

    if (!((z->flags.w >> 3) & 1)) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->radius = 0x3C;
        z->attack = 0x201;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        z->height = 0x64;
        z->hitAnim = 1;
        z->drops = 1;
        y = (u16)z->homeY - 0xC8;
        z->homeY = y;
        z->posY = (s16) y;
        z->anim = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->animFrame = z->animTable[0].start;
        Zako_InitOrbit_80055F3C(z, 8);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (ZakoAI_Type10_4B_CheckSpikeHit_80140900(z) != 0) {
        return;
    }

    switch (z->state) {
    case ZAKO_T10_4B_STATE_ORBIT:
        Zako_OrbitHome_80055E8C(z, 8);
        Zako_ReturnToHomeY_80055BBC(z, 8);
        ZakoAI_Type10_4B_KeepAboveGround_801406F8(PTOI(s32, z));

        if ((Obj_Countdown_800558AC(z, -1) == 0) && (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0)) {
            ZakoAI_Type10_4B_StartAttack_801406A8(z);
        }
        break;
    case ZAKO_T10_4B_STATE_WINDUP:
        Obj_TurnToward_8005687C(z, (D_800EC2A0_player.posX - z->posX), (D_800EC2A0_player.posZ - z->posZ), 0, 0x1000);

        if (z->animFrame >= (z->animTable[z->anim].end - 0xA)) {
            z->state = ZAKO_T10_4B_STATE_CHARGE;
            z->unkA8 = 0;
            z->flags.w |= 0x10000;
            z->unkBC = D_800EC2A0_player.posX;
            z->unkC0 = D_800EC2A0_player.posZ;
            z->unkBE = D_800EC2A0_player.posY - 0xC8;
            z->unk8F = 0;
        }
        break;
    case ZAKO_T10_4B_STATE_CHARGE:
        if (z->unk8F < 3) {
            z->unk8F = z->unk8F + 1;
            if (z->unk8F == 3) {
                Obj_PlaySE_80055424(z, 0xA6);
            }
        }

        ZakoAI_Type10_4B_Charge_801407DC(z);

        if (Zako_GetGroundY_80056C78(z, 0, 0, 0) < z->posY) {
            ZakoAI_Type10_4B_StartReturn_8014061C(z);
        } else {
            anim = z->anim;
            if ((z->animFrame >= z->animTable[anim].end) && (anim == 2)) {
                z->anim = 4;
                z->animFrame = z->animTable[4].start;
            }
        }
        break;
    case ZAKO_T10_4B_STATE_RETURN:
        ZakoAI_Type10_4B_Return_80140718(z);
        break;
    }

    Zako_PlayCycleSE_80054240(z);
}

// ---- Mechanisms -----------------------------------------------------------

// Mechanism fields as Mechanism_FlipPoleInit_80140C78 uses them:
//   state: 0 at angle 0 (waits for touchBox0), 1 turning to 0x400, 2 at 0x400 (waits for touchBox400), 3 turning back to 0
//   unk6 (angle): rotation of both models (RoomModel_RotateByDir angle): Init sets 0 or 0x400; state 1 applies it then adds 0x20 per frame until it passes 0x400 (left at 0x420), state 3 applies it then subtracts 0x20 until it goes below 0 (left at -0x20); a touch resets it to 0 / 0x400
//   unk8 (dir): direction for RoomModel_RotateByDir (picks the rotation axis/sign)
//   unkA: start position: 0 = state 0 at angle 0, else state 2 at angle 0x400; it is the saved state that Mechanisms_RestoreStates_8005AF6C writes back on re-entry (seen in game)
//   unkC (box0): room object with collision on only at angle 0 (state 0; Init mode 1); collision off (flags bit 15) from the start of the turn to 0x400 until the turn back ends
//   unkE (box400): room object with collision on only at angle 0x400 (state 2); collision off (flags bit 15) at angle 0 and during both turns
//   unk10 (touchBox0): room object whose contact (RoomObj.contact >= 0) in state 0 starts the turn to 0x400 (SE 0x80); collision on only at angle 0, like box0
//   unk12 (touchBox400): room object whose contact (RoomObj.contact >= 0) in state 2 starts the turn back to 0 (SE 0x80); collision on only at angle 0x400, like box400
//   unk14 (model): first room model turned (RoomModel_RotateByDir idx, D_800B4E24_roomModels index)
//   unk16 (model2): second room model turned with the same dir and angle (the Mechanism.unk16 slot)
s32 Mechanism_FlipPoleInit_80140C78(Mechanism *pole) {
    s16 idx;
    RoomObj *obj;

    if (pole->unkA == 0) {
        pole->state = FLIPPOLE_UP;
        idx = pole->unkC;
        if (idx >= 0) {
            obj = (RoomObj *)((u8 *)D_800EC410_game.roomObjs + idx * 0x38);
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
        }

        idx = pole->unkE;
        if (idx >= 0) {
            obj = (RoomObj *)((u8 *)D_800EC410_game.roomObjs + idx * 0x38);
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        }

        idx = pole->unk10;
        if (idx >= 0) {
            obj = (RoomObj *)((u8 *)D_800EC410_game.roomObjs + idx * 0x38);
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
        }

        idx = pole->unk12;
        if (idx >= 0) {
            obj = (RoomObj *)((u8 *)D_800EC410_game.roomObjs + idx * 0x38);
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        }

        pole->unk6 = 0;
    } else {
        pole->state = FLIPPOLE_DOWN;
        idx = pole->unkC;
        if (idx >= 0) {
            obj = (RoomObj *)((u8 *)D_800EC410_game.roomObjs + idx * 0x38);
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        }

        idx = pole->unkE;
        if (idx >= 0) {
            obj = (RoomObj *)((u8 *)D_800EC410_game.roomObjs + idx * 0x38);
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
        }

        idx = pole->unk10;
        if (idx >= 0) {
            obj = (RoomObj *)((u8 *)D_800EC410_game.roomObjs + idx * 0x38);
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        }

        idx = pole->unk12;
        if (idx >= 0) {
            obj = (RoomObj *)((u8 *)D_800EC410_game.roomObjs + idx * 0x38);
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
        }

        pole->unk6 = 0x400;
        RoomModel_RotateByDir_80091CE4(pole->unk8, pole->unk14, 0x400);
        RoomModel_RotateByDir_80091CE4(pole->unk8, pole->unk16, pole->unk6);
    }

    return 0;
}

// Mechanism fields as Mechanism_FlipPoleUpdate_80140EF8 uses them:
//   unk6 (angle): rotation of both models (RoomModel_RotateByDir angle): Init sets 0 or 0x400; state 1 applies it then adds 0x20 per frame until it passes 0x400 (left at 0x420), state 3 applies it then subtracts 0x20 until it goes below 0 (left at -0x20); a touch resets it to 0 / 0x400
//   unk8 (dir): direction for RoomModel_RotateByDir (picks the rotation axis/sign)
//   unkC (box0): room object with collision on only at angle 0 (state 0; Init mode 1); collision off (flags bit 15) from the start of the turn to 0x400 until the turn back ends
//   unkE (box400): room object with collision on only at angle 0x400 (state 2); collision off (flags bit 15) at angle 0 and during both turns
//   unk10 (touchBox0): room object whose contact (RoomObj.contact >= 0) in state 0 starts the turn to 0x400 (SE 0x80); collision on only at angle 0, like box0
//   unk12 (touchBox400): room object whose contact (RoomObj.contact >= 0) in state 2 starts the turn back to 0 (SE 0x80); collision on only at angle 0x400, like box400
//   unk14 (model): first room model turned (RoomModel_RotateByDir idx, D_800B4E24_roomModels index)
//   unk16 (model2): second room model turned with the same dir and angle (the Mechanism.unk16 slot)
s32 Mechanism_FlipPoleUpdate_80140EF8(Mechanism *ctrl) {
    RoomObj *obj;

    switch (ctrl->state) {
    case FLIPPOLE_UP:
        obj = &D_800EC410_game.roomObjs[ctrl->unk10];
        if (obj->contact >= 0) {
            ctrl->state = FLIPPOLE_SWING_DOWN;
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            obj = &D_800EC410_game.roomObjs[ctrl->unkC];
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            ctrl->unk6 = 0;
            Sound_PlaySE_800878D0(0x80);
        }
        break;
    case FLIPPOLE_SWING_DOWN:
        RoomModel_RotateByDir_80091CE4(ctrl->unk8, ctrl->unk14, ctrl->unk6);
        RoomModel_RotateByDir_80091CE4(ctrl->unk8, ctrl->unk16, ctrl->unk6);
        ctrl->unk6 += 0x20;
        if (ctrl->unk6 >= 0x401) {
            ctrl->state = FLIPPOLE_DOWN;
            obj = &D_800EC410_game.roomObjs[ctrl->unkE];
            obj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
            obj = &D_800EC410_game.roomObjs[ctrl->unk12];
            obj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
        }
        break;
    case FLIPPOLE_DOWN:
        obj = &D_800EC410_game.roomObjs[ctrl->unk12];
        if (obj->contact >= 0) {
            ctrl->state = FLIPPOLE_SWING_UP;
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            obj = &D_800EC410_game.roomObjs[ctrl->unkE];
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            ctrl->unk6 = 0x400;
            Sound_PlaySE_800878D0(0x80);
        }
        break;
    case FLIPPOLE_SWING_UP:
        RoomModel_RotateByDir_80091CE4(ctrl->unk8, ctrl->unk14, ctrl->unk6);
        RoomModel_RotateByDir_80091CE4(ctrl->unk8, ctrl->unk16, ctrl->unk6);
        ctrl->unk6 -= 0x20;
        if (ctrl->unk6 < 0) {
            ctrl->state = FLIPPOLE_UP;
            obj = &D_800EC410_game.roomObjs[ctrl->unkC];
            obj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
            obj = &D_800EC410_game.roomObjs[ctrl->unk10];
            obj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
        }
        break;
    }

    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x16 (D_800AF948_mechanismTables).
MechanismHandler D_801412D8[] = {
    { (s32 (*)(Mechanism *))Mechanism_TouchTurnerInit_80090A88, (s32 (*)(Mechanism *))Mechanism_TouchTurnerUpdate_80090ADC, 0 },
    { TiltPanel_Init_80092090, TiltPanel_Update_8009218C, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};
