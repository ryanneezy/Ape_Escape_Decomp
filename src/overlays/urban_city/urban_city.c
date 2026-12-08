// urban_city.c: Urban City's room code: its enemies and mechanisms, 0x8013D000-0x8014118C,
// Mechanism_DripsInit_8013D000 .. Mechanism_TiltOnceUpdate_80141084 in address order (71 functions). One of the
// developers' original files, recovered from the link layout: it opens the overlay, at its load address; it runs to
// the end of the overlay's code, where the data begins. Every object starts 16-aligned here,
// so only 18 of its function starts could begin an object unseen (16-aligned, no padding before them); none of them
// shows anything either way, so it is one file as far as the layout shows. The file name is ours: no string in the
// overlay names a source file. It builds in 2 parts, because no single setting of this build
// reproduces the whole file: most of it with GCC 2.8.1 -O2 -G0 -mhard-float and gas; ZakoAI_Type3E_Init_8013D9C4:
// GCC 2.8.1 -O2 -G0 -fno-schedule-insns with gas.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Math_PointToLineXZ_800934D8
#define DECLARES_Zako_AddGrabHitSphere_80058344
#define DECLARES_RotMatrixYXZ
#define DECLARES_RotMatrixZYX
#include "ctx.h"
#include "game.h"
#include "pad.h"
#include "zako.h"
#include "player.h"
#include "roommodel.h"
#include "roomobj.h"
#include "ottag.h"
#include "libgpu.h"
#include "collision.h"
#include "debris.h"
#include "effect.h"
#include "sound.h"
#include "libgte.h"
#include "libc.h"
#include "matrix.h"

// Declared as returning u32 (the definition returns s32): the shipped code in this file needs it.
u32 Math_PointToLineXZ_800934D8(Vec2s *a, Vec2s *b, s16 ang, s32 *out);

#define RAND0() (t = D_800AE9D0_rand1 * 5 + 1, D_800AE9D0_rand1 = t, t >> 8)

#define RAND1() (t = D_800AE9D2_rand2 * 5 + 1, D_800AE9D2_rand2 = t, t >> 8)

typedef struct Actor {
    u8 pad0[4];
    s16 unk4;
    u8 pad6[0x32 - 0x6];
    u8 unk32;
    u8 unk33;
    u8 pad34[4];
    s32 unk38;
    u8 pad3C[4];
    s32 unk40;
} Actor;

typedef struct SndEntry {
    s16 unk0; // 0x0
    s16 x;                              // 0x02 drip source position
    s16 y;    // 0x04
    s16 z;    // 0x06
    s16 unk8; // 0x8
    s16 reload;                         // 0x0A frames between drips (copied to the slot's reload)
    s16 unkC; // 0xC
    s16 unkE; // 0xE
} SndEntry;

typedef struct SndHeader {
    u16 magic;                          // 0x00 0x452E (".E"), checked with unk2 == 0x46 ('F'): a ".EF" list
    u8 unk2;                            // must be 0x46 'F' (".EF" with magic), else the init returns 1 with no drips
    u8 unk3; // 0x3
    u8 count;                           // 0x04 drip sources in the list (clamped to 0x20)
    u8 pad5[3]; // 0x5
    SndEntry items[1];                  // 0x08 the 0x10-byte source records
} SndHeader;

typedef struct SndSlot {
    s16 x;                              // 0x00 current position (DripsUpdate Puff.x)
    s16 y;                              // 0x02 (Puff.y)
    s16 z;                              // 0x04 (Puff.z)
    s16 gy;                             // 0x06 ground height under the source (Ground_GetHeight); the drip lands there (Puff.gy)
    s16 sx;                             // 0x08 start position (Puff.sx)
    s16 sy;                             // 0x0A (Puff.sy)
    s16 sz;                             // 0x0C (Puff.sz)
    s8 active;                          // 0x0E 0 = waiting for timer (Puff.active)
    s8 padF[0x18 - 0xF]; // 0x0F
    s16 timer;                          // 0x18 frames until the next drip (Puff.timer)
    s16 reload;                         // 0x1A timer reload (Puff.reload)
    s8 pad1C[4]; // 0x1C
} SndSlot;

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

typedef struct {
    u8 pad0[0x14];
    MATRIX *boneMats;                       // 0x14 Zako.boneMats: the matrix rotated by rx..rz
    u8 pad18[0xC];
    s32 x;
    s32 y;
    s32 z;
    u8 pad30[0x2C];
    s16 animFrame;                      // 0x5C Zako.animFrame offset, 0 at scatter
    u8 pad5E[0x2];
    s16 unk60;
    s16 unk62;
    s16 unk64;
    s16 unk66;
    u8 pad68[0x8];
    s16 vx;                             // 0x70 same field as UpdateParts Obj.vx
    s16 vy;                             // 0x72 same field as UpdateParts Obj.vy
    s16 vz;                             // 0x74 same field as UpdateParts Obj.vz
    s16 rvx;                            // 0x76 same field as UpdateParts Obj.rvx
    s16 rvy;                            // 0x78 same field as UpdateParts Obj.rvy
    s16 rvz;                            // 0x7A same field as UpdateParts Obj.rvz
    s16 rx;                             // 0x7C same field as UpdateParts Obj.rx
    s16 ry;                             // 0x7E same field as UpdateParts Obj.ry
    s16 rz;                             // 0x80 same field as UpdateParts Obj.rz
    s16 active;                         // 0x82 same field as UpdateParts Obj.active
} Deb;

typedef struct {
    u8 pad0[0x8];
    s16 bone;                           // 0x08 bone index (D_800E78C0_zakoAttachPoints record)
    s16 vertex;                         // 0x0A vertex index (-1 = the bone origin); 0xCA/0 when swing, else 0xD7/0xD9
} Sub;

typedef struct {
    u16 x;                              // 0x00 beam point position (AimBeam: midpoint of attach0/attach1)
    u16 y;    // 0x02
    u16 z;    // 0x04
    u16 dirX;                           // 0x06 direction.vx (VectorNormalSS of player - point, in AimBeam), then rescaled *15>>10; UpdateBeam adds it to x
    u16 dirY;                           // 0x08 direction.vy slot for VectorNormalSS; AimBeam then overwrites it with ((dirX*15>>10)*15>>10) (not a y value); UpdateBeam adds it to x
    u16 dirZ;                           // 0x0A direction.vz slot for VectorNormalSS; AimBeam then overwrites it with the same value as dirY (not a z value); UpdateBeam adds it to x
    u8 padC[0x6C];
} Sprite;

typedef struct Prim {
    u8 pad0[0x18];
    s16 unk18;
    u8 pad1A[0x1C - 0x1A];
    s16 unk1C;
} Prim;

// Declared as returning Prim * (the definition returns void): the shipped code in this file needs it.
Prim *Zako_AddGrabHitSphere_80058344(s32 obj, Vec3s *point, s16 radius);

// Declared as taking r as s16 * (Sony's declaration in libgte.h: MATRIX *RotMatrixYXZ(SVECTOR *r, MATRIX *m)): the
// shipped code in this file needs it.
MATRIX *RotMatrixYXZ(s16 *r, MATRIX *m);

// Declared as returning void and taking m as s32 (Sony's declaration in libgte.h: MATRIX *RotMatrixZYX(SVECTOR *r,
// MATRIX *m)): the shipped code in this file needs it.
extern void RotMatrixZYX(SVECTOR *g, s32 arg1);

typedef struct {
    short x, y, z;
    SVECTOR direction;
} Effect;

typedef union U28 {
    u16 h;
    s32 w;
} U28;

typedef union UE0 {
    u32 w;
    u16 h[2];
} UE0;

typedef struct Unk80140B78 {
    s8 unk0[6];
    s16 angle;                          // 0x06 bar angle, zeroed at init
} Unk80140B78;

typedef struct PointXZPad {
    s16 x;
    s16 z;
    s16 unk4;
    s16 unk6;
} PointXZPad;

typedef struct Vec3l {
    s32 x;
    s32 z;
    s32 d;
    s32 unkC;
} Vec3l;

typedef struct Anim {
    s8 pad0[0xC]; // 0x00
} Anim;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern u8 D_801418F0_dripCount;
extern Puff D_801414F0_drips[];
u8 D_801411D0_landingRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 246, 255, 0, 0, 0, 0, 16, 0, 20, 0, 0, 0, 91, 0, 172, 124, 40, 120, 31, 23, 160, 200,
    240, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 8,
    9, 0, 0, 0, 20, 0, 40, 0, 24, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
extern Deb D_80141908_type6AParts[7];
extern u8 D_801418F8_type6ABeam[];
// A RingEffect template (Effect_SpawnRings_800702E4 copies all 0x54 bytes), like its neighbours.
u8 D_80141278_chargeBurstRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 246, 255, 0, 0, 0, 0, 16, 0, 20, 0, 0, 0, 91, 0, 172, 124, 40, 120, 31, 23, 128, 80, 80,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 4, 4, 0,
    0, 0, 20, 0, 40, 0, 19, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_80141224_chargeTrailCone[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 140, 0, 0, 0, 0, 0, 8, 0, 0, 0, 40, 0, 114, 254, 44, 124, 8, 0, 47, 59, 128, 90, 50, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 25, 18, 10, 0,
    80, 0, 4, 0, 4, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
Anim D_801414C8_boxChunks[] = {
    { { 16, 63, 31, -80, 119, 56, 9, 0, 1, 0, 32, 32 } }, { { 16, 63, 31, -80, 119, 62, 9, 0, 65, 0, 32, 32 } },
    { { 16, 63, 31, -80, -9, 56, 9, 0, 64, 0, 32, 32 } },
};

static inline void setquad(PolyFT4Words *p, s16 x, s16 y, s16 w, s16 h) {
    p->xy0 = (y << 16) | (x & 0xFFFF);
    p->xy1 = (y << 16) | ((x + w) & 0xFFFF);
    p->xy2 = ((y + h) << 16) | (x & 0xFFFF);
    p->xy3 = ((y + h) << 16) | ((x + w) & 0xFFFF);
}

// ---- Mechanisms -----------------------------------------------------------

#ifdef APE_NATIVE
__attribute__((weak))
#endif
s32 Mechanism_DripsInit_8013D000(Actor *actor) {
    SndHeader *hdr;
    SndEntry *ent;
    s32 i;
    s16 tmp;

    D_801418F0_dripCount = 0;
    hdr = (SndHeader *)D_800EC410_game.effData;
    ent = hdr->items;

    if ((hdr->magic != 0x452E) || (hdr->unk2 != 0x46)) {
        return 1;
    }

    D_801418F0_dripCount = hdr->count;
    if (D_801418F0_dripCount > 0x20) {
        D_801418F0_dripCount = 0x20;
    }

    for (i = 0; i < D_801418F0_dripCount; i++) {
        D_801414F0_drips[i].active = 0;
        tmp = ent[i].x;
        D_801414F0_drips[i].x = tmp;
        D_801414F0_drips[i].sx = tmp;
        tmp = ent[i].y;
        D_801414F0_drips[i].y = tmp;
        D_801414F0_drips[i].sy = tmp;
        tmp = ent[i].z;
        D_801414F0_drips[i].z = tmp;
        D_801414F0_drips[i].sz = tmp;
        D_801414F0_drips[i].gy = Ground_GetHeight_80043420(ent[i].x, ent[i].y + 0x200, ent[i].z);
        if (D_801414F0_drips[i].gy < ent[i].y) {
            D_801414F0_drips[i].gy = Ground_GetHeight_80043420(ent[i].x, ent[i].y + 0x1000, ent[i].z);
        }

        D_801414F0_drips[i].timer = 1;
        D_801414F0_drips[i].reload = ent[i].reload;
    }

    return 0;
}

#ifdef APE_NATIVE
__attribute__((weak))
#endif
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

    if (D_801418F0_dripCount == 0) {
        return 0;
    }

    e = D_801414F0_drips;
    for (i = 0; i < D_801418F0_dripCount; i++, e++) {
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
                *(u32 *)&D_801414F0_drips[i].u = 0x170F60C0;
            }
        }
    }

    e = D_801414F0_drips;
    for (i = 0; i < D_801418F0_dripCount; i++, e++) {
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
    e = D_801414F0_drips;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    p = (PolyFT4Words *)D_800EC410_game.prim;

    for (i = 0; i < D_801418F0_dripCount; i++, e++) {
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

// ---- Zako type 0x6A -------------------------------------------------------

s32 ZakoAI_Type6A_SticksShakenHard_8013D770(void) {
    if ((D_800E53E0_pad.rightTravel >= 0x641) || (D_800E53E0_pad.leftTravel >= 0x641)) {
        return 1;
    }

    return 0;
}

// ---- Zako type 0x3E -------------------------------------------------------

// Empty. ZakoAI_Type3E_Init calls it; in Jungle River (037800) the same slot starts the type's loop SE, here it does nothing.
void ZakoAI_Type3E_Nop_8013D7B0(void) {

}

// Empty. ZakoAI_Type3E_Die and ZakoAI_Type3E_CheckHit call it, where 037800's Type 0x3E stops its loop SE.
void ZakoAI_Type3E_Nop_8013D7B8(void) {

}

void ZakoAI_Type3E_Die_8013D7C0(Zako *z) {
    ZakoAI_Type3E_Nop_8013D7B8();
    Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
    Obj_PlaySE_80055424(z, 0x5F);
    Zako_Kill_80051EB8(z, 1);
}

void ZakoAI_Type3E_CheckHit_8013D810(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        ZakoAI_Type3E_Nop_8013D7B8();
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
    }
}

void ZakoAI_Type3E_SetVelY_8013D85C(Zako *z, s32 vel, s32 maxVel) {
    Zako_StepOrbitAngle_80055A08(z, 0x3C);

    if (maxVel < abs(vel)) {
        vel = (vel > 0) ? maxVel : -maxVel;
    }

    z->velY = vel + ((rsin(z->orbitAngle) * 0x1E) >> 0xC);
}

void ZakoAI_Type3E_ChasePlayer_8013D8E8(Zako *z) {
    s32 targetY;

    Zako_ChasePlayer_80055C20(z, 0x12);
    targetY = z->posY + 0x100;
    ZakoAI_Type3E_SetVelY_8013D85C(z, (D_800EC2C8_playerPosY - targetY) >> 3, 0x32);
    Obj_ApplyVelocity_80055510(z);
}

void ZakoAI_Type3E_ReturnHome_8013D93C(Zako *z) {
    Obj_TurnToward_8005687C(z, (z->homeX - z->posX), (z->homeZ - z->posZ), 0, z->turnSpeed);
    Zako_SetForwardVel_80056220(z, 0x12);
    ZakoAI_Type3E_SetVelY_8013D85C(z, (z->homeY - z->posY) >> 2, 0x14);
    Obj_ApplyVelocity_80055510(z);
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type3E_Init_8013D9C4(Zako *obj) {
    s32 n = 0x32;

    obj->turnSpeed = 0x7D;
    obj->attack = 1;
    obj->collFlags = COLLSHAPE_KNOCK_SLIDE | 3;
    obj->size = 4;
    obj->radius = 0x1E;
    obj->weight = 0xA;
    obj->shadowSize = n;
    obj->height = n;
    obj->orbitAngle = 0;
    obj->drops = 0;
    obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
    ZakoAI_Type3E_Nop_8013D7B0();
    Zako_InitOrbit_80055F3C(obj, n);
    obj->anim = 0;
    obj->animFrame = obj->animTable[0].start;
}

void ZakoAI_Type3E_Update_8013DA5C(Zako *z) {
    s32 dy;
    u16 rnd;

    if (!((z->flags.w >> 3) & 1)) {
        ((void (*)(void))ZakoAI_Type3E_Init_8013D9C4)(); // takes z; it arrives through a0
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    switch (z->state) {
    case ZAKO_T3E_STATE_CIRCLE:
        Zako_OrbitHome_80055E8C(z, 0x32);
        z->velY = 0;
        Obj_ApplyVelocity_80055510(z);

        if ((z->homeY < D_800EC2C8_playerPosY) && ((D_800EC2C8_playerPosY - z->homeY) < 0x800) &&
            (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0)) {
            z->state = ZAKO_T3E_STATE_CHASE;
            z->turnSpeed = 0x71;
            rnd = (D_800AE9D2_rand2 * 5) + 1;
            D_800AE9D2_rand2 = rnd;
            Obj_Countdown_800558AC(z, ((((u32) rnd >> 8) * 5) >> 6) + 0x28);
        }
        break;
    case ZAKO_T3E_STATE_CHASE:
        ZakoAI_Type3E_ChasePlayer_8013D8E8(z);

        if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
            ZakoAI_Type3E_Die_8013D7C0(z);
            return;
        }

        z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x32, z->posX, z->posY,
                                    z->posZ, z->attack, z->collFlags);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T3E_STATE_RETURN;
        }
        break;
    case ZAKO_T3E_STATE_RETURN:
        ZakoAI_Type3E_ReturnHome_8013D93C(z);

        if (Math_InSquareXZ_80056E9C(z->homeX - z->posX, z->homeZ - z->posZ, z->areaRadius) != 0) {
            dy = z->homeY - z->posY;
            if (dy >= 0 ? dy < 0x14 : (z->posY - z->homeY) < 0x14) {
                z->orbitAngle = (Math_AngleXZ_80046360(z->posX - z->homeX, z->posZ - z->homeZ) + 0x1400) % 0x1000;
                z->state = ZAKO_T3E_STATE_CIRCLE;
                z->velY = 0;
                z->turnSpeed = 0x7D;
                z->posY = z->homeY;
            }
        }
        break;
    }

    ZakoAI_Type3E_CheckHit_8013D810(z);
}

// ---- Zako type 0x6A -------------------------------------------------------

void ZakoAI_Type6A_LandingRing_8013DCD4(Zako *self) {
    Vec3s pos;

    pos.x = self->posX;
    pos.y = self->posY - 0x1E;
    pos.z = self->posZ;
    Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)D_801411D0_landingRing, 1, 0, 0);
}

void ZakoAI_Type6A_ScatterParts_8013DD24(Zako *obj) {
    Deb *p;
    s32 i;
    u16 t;

    for (i = 0; i < 7; i++) {
        p = &D_80141908_type6AParts[i];
        // Called through a cast where the bytes need it: calls that read an s32 return value.
        ((s32 (*)(Deb *, s32))Zako_SetTypeModel_80052058)(p, i + 0x8F);
        Zako_GetAnimTable_800520C8((Zako *)p, i + 0x8F);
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
        p->active = 1;
    }
}

void ZakoAI_Type6A_UpdateParts_8013E010(Zako *self) {
    SVECTOR pos;
    s32 i;
    Deb *parts;

    parts = D_80141908_type6AParts;

    for (i = 0; i < 7; i++) {
        Deb *o = parts + i;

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

        if (self->homeY < o->y) {
            o->active = 0;
            pos.vy = self->homeY - 0x32;
            Effect_Spawn_80069918(EFFECT_EXPLOSION, &pos);
            Obj_PlaySE_80055424(self, 0x6E);
            continue;
        }

        o->rx = (o->rx + o->rvx) % 0x1000;
        o->ry = (o->ry + o->rvy) % 0x1000;
        o->rz = (o->rz + o->rvz) % 0x1000;

        if (Obj_IsOffscreen_80051430((VECTOR *)&o->x, 0, 0) == 0) {
            RotMatrixYXZ(&o->rx, o->boneMats);
            Model_PoseBones_800157A0((SkinnedModel *)o, 3);
            Model_ProjectVerts_80016A80((SkinnedModel *)o);
            Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (SkinnedModel *)o);
            Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &pos);
            Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&pos);
        }
    }
}

void ZakoAI_Type6A_StartLoopSE_8013E220(Zako *z) {
    if (z->loopSE == -1) {
        z->loopSE = Sound_AddLoopEntry_8008850C(0x7066, 0x1000, &z->posX);
    }
}

void ZakoAI_Type6A_StopLoopSE_8013E260(Zako *z) {
    s8 slot;

    slot = z->loopSE;
    if (slot != -1) {
        Sound_FreeLoopSlot_800881F8(slot);
    }

    z->loopSE = -1;
}

void ZakoAI_Type6A_SetAttachPoints_8013E2A4(Zako *z, s32 swing) {
    if (swing != 0) {
        ((Sub *)z->attach0)->bone = 0x10;
        ((Sub *)z->attach0)->vertex = 0xCA;
        ((Sub *)z->attach1)->bone = 0x11;
        ((Sub *)z->attach1)->vertex = 0;
    } else {
        ((Sub *)z->attach0)->bone = 0x11;
        ((Sub *)z->attach0)->vertex = 0xD7;
        ((Sub *)z->attach1)->bone = 0x11;
        ((Sub *)z->attach1)->vertex = 0xD9;
    }
}

void ZakoAI_Type6A_BeamGlow_8013E310(Zako *z, Sprite *sprite, s32 scale, s32 hitRadius) {
    Effect_DrawTexturedSphere_8006E614((SVECTOR *)sprite, scale, 4, 0x645050);

    if (hitRadius != 0) {
        sprite->y += 0x80;
        z->hit[0] = PTOI(s32, Zako_AddGrabHitSphere_80058344(PTOI(s32, z), (Vec3s *)sprite, hitRadius));
        ((Prim *)z->hit[0])->unk18 = -z->dir.vx;
        ((Prim *)z->hit[0])->unk1C = -z->dir.vz;
        sprite->y -= 0x80;
    }
}

void ZakoAI_Type6A_AimBeam_8013E3B4(Zako *actor)
{
    SVECTOR *a = ((SVECTOR *)actor->attach0);
    SVECTOR *b = ((SVECTOR *)actor->attach1);
    short x, y, z;
    short step;

    x = (a->vx + b->vx) / 2;
    ((Effect *)&D_801418F8_type6ABeam)->x = x;
    y = (a->vy + b->vy) / 2;
    ((Effect *)&D_801418F8_type6ABeam)->y = y;
    z = (a->vz + b->vz) / 2;
    ((Effect *)&D_801418F8_type6ABeam)->z = z;
    y += 125;
    ((Effect *)&D_801418F8_type6ABeam)->direction.vx = D_800EC2A0_player.posX - x;
    ((Effect *)&D_801418F8_type6ABeam)->direction.vy = D_800EC2A0_player.posY - y;
    ((Effect *)&D_801418F8_type6ABeam)->direction.vz = D_800EC2A0_player.posZ - z;
    VectorNormalSS(&((Effect *)&D_801418F8_type6ABeam)->direction, &((Effect *)&D_801418F8_type6ABeam)->direction);
    // only the x component survives: vy/vz are rewritten from it, and UpdateBeam adds all three to x
    step = (((Effect *)&D_801418F8_type6ABeam)->direction.vx * 15) >> 10;
    ((Effect *)&D_801418F8_type6ABeam)->direction.vx = step;
    ((Effect *)&D_801418F8_type6ABeam)->direction.vy = (step * 15) >> 10;
    ((Effect *)&D_801418F8_type6ABeam)->direction.vz = (step * 15) >> 10;
}

void ZakoAI_Type6A_UpdateBeam_8013E49C(Zako *z, void *from) {
    if (z->animFrame == z->animTable[z->anim].end) {
        // all three steps go to x (true to the bytes): y and z never move
        ((Sprite *)&D_801418F8_type6ABeam)->x += ((Sprite *)&D_801418F8_type6ABeam)->dirX;
        ((Sprite *)&D_801418F8_type6ABeam)->x += ((Sprite *)&D_801418F8_type6ABeam)->dirY;
        ((Sprite *)&D_801418F8_type6ABeam)->x += ((Sprite *)&D_801418F8_type6ABeam)->dirZ;
    } else {
        ZakoAI_Type6A_AimBeam_8013E3B4(z);
    }

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T6A_STATE_BEAM_HOLD;
        z->flags.w |= 1;
    }

    ZakoAI_Type6A_BeamGlow_8013E310(z, ((Sprite *)&D_801418F8_type6ABeam), 0x78, 0x78);
    Effect_DrawBolt_8006F2D4(from, (SVECTOR *)D_801418F8_type6ABeam, (u16)D_800EC410_game.frame);
}

void ZakoAI_Type6A_Beam_8013E580(Zako *o) {
    SVECTOR v;
    SVECTOR *a;
    SVECTOR *b;

    a = ((SVECTOR *)o->attach0);
    b = ((SVECTOR *)o->attach1);
    v.vx = (a->vx + b->vx) / 2;
    v.vy = (a->vy + b->vy) / 2;
    v.vz = (a->vz + b->vz) / 2;

    switch (o->state) {
    case ZAKO_T6A_STATE_BEAM_CHARGE:
        ZakoAI_Type6A_BeamGlow_8013E310(o, (Sprite *)&v, 0x78 - o->countdown * 24, 0x78 - o->countdown * 24);
        o->flags.w &= ~1;
        break;
    case ZAKO_T6A_STATE_FIRE_BEAM:
        ZakoAI_Type6A_UpdateBeam_8013E49C(o, &v);
        break;
    default:
        if (o->flags.w & 1) {
            if (Zako_PopHitResult_8005830C(o, 0) == CONTACT_ATTACK_LANDED && (s16)ZakoAI_Type6A_SticksShakenHard_8013D770() == 0) {
                ZakoAI_Type6A_BeamGlow_8013E310(o, (Sprite *)D_801418F8_type6ABeam, 0x78, 0x78);
                Effect_DrawBolt_8006F2D4(&v, (SVECTOR *)D_801418F8_type6ABeam, (u16)D_800EC410_game.frame);
                break;
            }

            ZakoAI_Type6A_StopLoopSE_8013E260(o);
            o->flags.w &= ~1;
        }
        break;
    }
}

void ZakoAI_Type6A_HammerSlam_8013E6F4(Zako *z) {
    s16 pos[3];

    if (z->animFrame < z->animTable[z->anim].start + 0x3F) {
        Zako_TurnToPlayer_8005698C(z);
        return;
    }

    if (z->animFrame < z->animTable[z->anim].end - 0x14) {
        z->flags.w &= ~1;
        pos[0] = z->posX;
        pos[1] = z->posY;
        pos[2] = z->posZ;
        Zako_AddHitSphereNear_80058240(z, 0x258, pos[0], pos[1], pos[2], 1, 0x203);

        if (z->animFrame == z->animTable[z->anim].end - 0x16) {
            pos[1] += 0x50;
            Effect_Spawn_80069918(0x117, pos);
            Sound_PlaySE_800878D0(0x67);
        }
    }
}

void ZakoAI_Type6A_StartSwing_8013E804(Zako *z) {
    z->state = ZAKO_T6A_STATE_SWING;
    z->anim = 9;
    z->animFrame = z->animTable[9].start;
}

// Knockback hook of Type 0x6A. It sets prevAnim (+0xCE) to 4 when life is 0, else to 9. ZakoAI_Type6A_Update calls it while kbMode is set.
void ZakoAI_Type6A_SetPostKnockbackAnim_8013E824(Zako *p) {
    if (p->life == 0) {
        p->prevAnim = 4;
    } else {
        p->prevAnim = 9;
    }
}

s32 ZakoAI_Type6A_CheckHit_8013E848(Zako *z) {
    u32 flags;
    CollisionShape *obj;
    s32 kind;

    flags = z->flags.w;
    if ((flags >> 20) & 1) {
        z->flags.w = flags & 0xFFEFFFFF;

        if (z->life == 0) {
            z->state = ZAKO_T6A_STATE_DYING;
            z->anim = 4;
            z->animFrame = z->animTable[4].start;
            Obj_Countdown_800558AC(z, 0x1E);
            return 0;
        }

        ZakoAI_Type6A_StartSwing_8013E804(z);
        return 0;
    }

    if (z->unkDD != 0) {
        if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
            obj = Collision_GetShape_800721D0((u16) z->contact & CONTACT_NODE_MASK);
            kind = Collision_GetType_80072214((u16) z->contact & CONTACT_NODE_MASK);
            if (((obj->attack & 0xFF00) != 0xD00) && (kind != 2)) {
                z->prevAnim = z->anim;
                z->anim = z->hitAnim;
                z->animFrame = z->animTable[z->anim].start;
                Zako_TakeHit_80052600(z);
                Zako_PlayHitEffect_80052884(z);
                z->unkDD = 0;
                return 1;
            }

            return 0;
        }

        return 0;
    }

    return 0;
}

void ZakoAI_Type6A_ToIdle_8013E980(Zako *z) {
    z->state = ZAKO_T6A_STATE_IDLE;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
}

void ZakoAI_Type6A_ChooseAttack_8013E99C(Zako *z) {
    if (Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, 0x400) == 0) {
        ZakoAI_Type6A_StartSwing_8013E804(z);
        return;
    }

    if (Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, 0x800) == 0) {
        z->state = ZAKO_T6A_STATE_BEAM_WINDUP;
        z->anim = 6;
        z->animFrame = z->animTable[6].start;
        ZakoAI_Type6A_SetAttachPoints_8013E2A4(z, 0);
        z->turnLeft = 0;
    }
}

void ZakoAI_Type6A_StepSE_8013EA38(Zako *z) {
    u16 *p;

    if (z->turnLeft == 0) {
        // Called through a cast where the bytes need it: calls that pass no arguments.
        ((void (*)(void))Zako_WalkSnap_80055480)(); // takes z; it arrives through a0
    }

    p = (u16 *)(z->anim * 4 + PTOI(u32, z->animTable));
    if ((z->animFrame == p[0]) || (z->animFrame == ((p[0] + p[1]) >> 1))) {
        Obj_PlaySE_80055424(z, 0x4B);
    }
}

// The C returns nothing; callers use the value Math_InSquareXZ_80056E9C leaves in v0.
// Called through a cast where the bytes need it: calls that read an s32 return value.
void ZakoAI_Type6A_IsAtHome_8013EABC(Zako *e) {
    Math_InSquareXZ_80056E9C(e->posX - e->homeX, e->posZ - e->homeZ, 0x32);
}

void ZakoAI_Type6A_WalkHome_8013EAF4(Zako *z) {
    Zako_WalkToXZ_80055AC0(z, z->homeX, z->homeZ, Zako_AnimPhaseWave_80056030(z, 0x3C, 0, 0));
    ZakoAI_Type6A_StepSE_8013EA38(z);

    if (((s32 (*)(Zako *))ZakoAI_Type6A_IsAtHome_8013EABC)(z) != 0) {
        z->state = ZAKO_T6A_STATE_LANDED;
    }
}

void ZakoAI_Type6A_NextChaseAnim_8013EB58(Zako *z) {
    switch (z->anim) {
    case 6:
        z->anim = 5;
        z->animFrame = z->animTable[5].start;
        break;
    case 5:
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
        break;
    case 1:
        z->anim = 2;
        z->animFrame = z->animTable[2].start;
        break;
    }
}

void ZakoAI_Type6A_Chase_8013EBD4(Zako *z) {
    if (z->anim == 2) {
        Zako_ChasePlayer_80055C20(z, Zako_AnimPhaseWave_80056030(z, 0x3C, 0, 0));
        ZakoAI_Type6A_StepSE_8013EA38(z);
    }

    if (Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, 0x200) == 0) {
        z->state = ZAKO_T6A_STATE_HAMMER_SLAM;
        z->anim = 3;
        z->animFrame = z->animTable[3].start + 0x23;
    }

    if (!(z->flags.w & 1)) {
        ZakoAI_Type6A_ToIdle_8013E980(z);
    }
}

void ZakoAI_Type6A_SwingHitSpheres_8013EC88(Zako *z) {
    SVECTOR midA;
    SVECTOR midB;
    SVECTOR *a;
    SVECTOR *b;
    u8 anim;

    anim = z->anim;
    if (anim == 9) {
        z->animFrame = z->animFrame + 1;
        return;
    }

    if (anim == 7) {
        return;
    }

    a = ((SVECTOR *)z->attach0);
    b = ((SVECTOR *)z->attach1);
    midA.vx = (z->posX + a->vx) / 2;
    midA.vy = a->vy;
    midA.vz = (z->posZ + a->vz) / 2;
    midB.vx = (z->posX + b->vx) / 2;
    midB.vy = b->vy;
    midB.vz = (z->posZ + b->vz) / 2;

    Zako_AddHitSphereNear_80058240(z, 0xC8, a->vx, a->vy, a->vz, 1, 0x203);
    Zako_AddHitSphereNear_80058240(z, 0xC8, b->vx, b->vy, b->vz, 1, 0x203);
    Zako_AddHitSphereNear_80058240(z, 0xC8, midA.vx, midA.vy, midA.vz, 1, 0x203);
    Zako_AddHitSphereNear_80058240(z, 0xC8, midB.vx, midB.vy, midB.vz, 1, 0x203);

    if (z->animFrame == ((z->animTable[z->anim].start + z->animTable[z->anim].end) >> 1)) {
        Obj_PlaySE_80055424(z, 0x14);
    }
}

void ZakoAI_Type6A_SwingNextAnim_8013EE4C(Zako *z) {
    switch (z->anim) {
    case 9:
        z->anim = 8;
        z->animFrame = z->animTable[8].start;
        z->size = 0xC;
        z->unkDD = 1;
        z->unk8F = 0;
        ZakoAI_Type6A_SetAttachPoints_8013E2A4(z, 1);
        Obj_PlaySE_80055424(z, 0x14);
        break;
    case 8:
        z->unk8F++;
        if (z->unk8F == 1) {
            z->anim = 7;
            z->animFrame = z->animTable[7].start;
        }
        break;
    case 7:
        ZakoAI_Type6A_ToIdle_8013E980(z);
        break;
    }
}

void ZakoAI_Type6A_DamageSmoke_8013EF18(Zako *z) {
    SVECTOR pos;
    s32 angle;

    D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
    angle = (z->heading + ((((D_800AE9D0_rand1 >> 8) << 12) / 510)) + 0xC00) % 0x1000;
    pos.vx = z->posX + ((rcos(angle) << 8) >> 12);
    D_800AE9D2_rand2 = (D_800AE9D2_rand2 * 5) + 1;
    pos.vy = (z->posY - (D_800AE9D2_rand2 >> 8)) - 0x12C;
    pos.vz = z->posZ + ((rsin(angle) << 8) >> 12);
    Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &pos);
}

void ZakoAI_Type6A_DamageZigzag_8013F01C(Zako *z) {
    u16 rnd;

    Effect_SpawnZigzag_80070BD0(&z->posX, 1, 0, 0x12C);
    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;

    if (((rnd >> 8) & 0xF) == 0) {
        Obj_PlaySE_80055424(z, 0x5B);
    }
}

void ZakoAI_Type6A_DamagePuffs_8013F084(Zako *z) {
    SVECTOR pos;
    s32 angle;
    s32 t;
    u16 r;

    r = D_800AE9D0_rand1 * 5 + 1;
    D_800AE9D0_rand1 = r;
    t = z->heading + (((r >> 8) << 12) / 510);
    angle = (t + 0xC00) % 0x1000;

    pos.vx = z->posX + ((rcos(angle) * 0x100) >> 12);
    D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
    pos.vy = z->posY - (D_800AE9D2_rand2 >> 9) - 0xC8;
    pos.vz = z->posZ + ((rsin(angle) * 0x100) >> 12);
    Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&pos);
}

void ZakoAI_Type6A_DamageEffects_8013F184(Zako *z) {
    u8 life;

    if (z->state == ZAKO_T6A_STATE_EXPLODED) {
        return;
    }

    if ((D_800EC410_game.frame & 1) == 0) {
        return;
    }

    life = z->life;
    if (life < 5U) {
        ZakoAI_Type6A_DamageSmoke_8013EF18(z);
        ZakoAI_Type6A_DamageSmoke_8013EF18(z);
        ZakoAI_Type6A_DamageSmoke_8013EF18(z);
        ZakoAI_Type6A_DamagePuffs_8013F084(z);
        ZakoAI_Type6A_DamagePuffs_8013F084(z);
        ZakoAI_Type6A_DamageZigzag_8013F01C(z);
    } else if (life < 0xAU) {
        ZakoAI_Type6A_DamageSmoke_8013EF18(z);
        ZakoAI_Type6A_DamageSmoke_8013EF18(z);
        ZakoAI_Type6A_DamagePuffs_8013F084(z);
        ZakoAI_Type6A_DamageZigzag_8013F01C(z);
    } else if (life < 0xFU) {
        ZakoAI_Type6A_DamageSmoke_8013EF18(z);
        ZakoAI_Type6A_DamageZigzag_8013F01C(z);
    } else if (life < 0x14U) {
        ZakoAI_Type6A_DamageSmoke_8013EF18(z);
    }
}

void ZakoAI_Type6A_DeathBursts_8013F264(Zako *z) {
    Vec3s pos;
    s32 base;
    s32 ang;

    if ((D_800EC410_game.frame % 5) == 0 || (D_800EC410_game.frame % 17) == 0) {
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        base = z->heading + ((((D_800AE9D0_rand1 >> 8)) << 12) / 510);
        ang = (base + 0xC00) % 0x1000;
        pos.x = z->posX + ((rcos(ang) << 8) >> 12);
        D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
        pos.y = z->posY - ((D_800AE9D0_rand1 >> 9) + 0xFA);
        pos.z = z->posZ + ((rsin(ang) << 8) >> 12);
        Effect_Spawn_80069918(EFFECT_EXPLOSION, &pos);
        Obj_PlaySE_80055424(z, 0x4D);
        Obj_PlaySE_80055424(z, 0x6C);
    }
}

void ZakoAI_Type6A_Init_8013F3D0(Zako *z) {
    z->shadowSize = 0xE6;
    z->turnSpeed = 0x5B;
    z->radius = 0x118;
    z->height = 0x1E0;
    z->hitAnim = 4;
    z->drops = 6;
    z->weight = 7;
    z->unkDD = 1;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_HIT_KIND_MASK) | 0x1000000;
    z->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    z->size = 0;
    z->flags.w &= ~ZAKO_FLAG_HITTABLE;
    z->life = 0x14;
    z->flags.w |= ZAKO_FLAG_HAS_ATTACH;
    z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 0x11, 0xD7));
    z->attach1 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 0x11, 0xD9));

    if (z->pathLen != 0) {
        Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
        Zako_FacePathPoint_8005868C(z, 1);
    }

    z->loopSE = -1;
    z->state = ZAKO_T6A_STATE_WAIT;
    z->anim = 0xA;
    z->posY = z->posY - 0xBB8;
    z->animFrame = z->animTable[10].start;
    Zako_DisableCollision_80051E54(z);
}

// Life 20; waits 0xBB8 above its path start and drops when Spike comes near. Within 0x400 it
// swings (0xC8 hit spheres on attach0 and attach1 and at the x/z midpoints between the body and each); within 0x800 it fires the beam
// (states 5-7). A beam hit sends it to the chase (state 2), where the bolt stays drawn while the
// hit holds and no stick has travelled >= 0x641; from the chase it slams a hammer down (0x258 sphere) once
// Spike is within 0x200. Below life 20 it spawns more sparks, puffs and zigzags as life falls;
// on death it scatters 7 parts (models 0x8F-0x95).
void ZakoAI_Type6A_Update_8013F4F4(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        ZakoAI_Type6A_Init_8013F3D0(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    ZakoAI_Type6A_DamageEffects_8013F184(z);

    if (z->kbMode != ZAKO_KB_NONE) {
        ZakoAI_Type6A_StopLoopSE_8013E260(z);
        ZakoAI_Type6A_SetPostKnockbackAnim_8013E824(z);
        return;
    }

    if (ZakoAI_Type6A_CheckHit_8013E848(z) != 0) {
        return;
    }

    switch (z->state) {
    case ZAKO_T6A_STATE_DYING:
        if (z->animTable[z->anim].start + 2 < z->animFrame) {
            z->animFrame = z->animTable[z->anim].start;
        }

        ZakoAI_Type6A_DeathBursts_8013F264(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T6A_STATE_EXPLODED;
            Zako_DisableCollision_80051E54(z);
            Obj_Countdown_800558AC(z, 0x3C);
            ZakoAI_Type6A_ScatterParts_8013DD24(z);
            z->size = 0;
            Zako_DropItems_8005218C(z);
            Obj_PlaySE_80055424(z, 0x4D);
            Effect_Explosion_8006B450(z->posX, z->posY, z->posZ);
        }
        break;
    case ZAKO_T6A_STATE_EXPLODED:
        ZakoAI_Type6A_UpdateParts_8013E010(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            Zako_Kill_80051EB8(z, 1);
        }
        break;
    case ZAKO_T6A_STATE_WAIT:
        if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->searchRadius) != 0) {
            if (((z->homeY - D_800EC2C8_playerPosY) < 0 ? -(z->homeY - D_800EC2C8_playerPosY) : (z->homeY - D_800EC2C8_playerPosY)) < 200) {
                z->state = ZAKO_T6A_STATE_DROP;
                z->anim = 10;
                z->animFrame = z->animTable[z->anim].start;
                z->size = 12;
                z->velY = 0;
                Zako_EnableCollision_80051DEC(z);
            }
        }
        break;
    case ZAKO_T6A_STATE_DROP:
        Zako_TurnToPlayer_8005698C(z);
        z->velY += 7;
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].start + 0x28);

        if (Zako_FallToGround_800564AC(z) != 0) {
            z->state = ZAKO_T6A_STATE_LANDED;
            Obj_PlaySE_80055424(z, 0x4B);
            Obj_PlaySE_80055424(z, 0x8D);
            ZakoAI_Type6A_LandingRing_8013DCD4(z);
        }
        break;
    case ZAKO_T6A_STATE_LANDED:
        Zako_TurnToPlayer_8005698C(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            ZakoAI_Type6A_ToIdle_8013E980(z);
        }
        break;
    case ZAKO_T6A_STATE_IDLE:
        if (((s32 (*)(Zako *))ZakoAI_Type6A_IsAtHome_8013EABC)(z) == 0) {
            z->state = ZAKO_T6A_STATE_WALK_HOME;
            z->anim = 2;
            z->animFrame = z->animTable[z->anim].start;
        } else {
            Zako_TurnToPlayer_8005698C(z);
            ZakoAI_Type6A_ChooseAttack_8013E99C(z);
        }
        break;
    case ZAKO_T6A_STATE_WALK_HOME:
        ZakoAI_Type6A_WalkHome_8013EAF4(z);
        break;
    case ZAKO_T6A_STATE_BEAM_WINDUP:
        Zako_TurnToPlayer_8005698C(z);

        if (z->animFrame >= z->animTable[z->anim].end - 0x12) {
            z->state = ZAKO_T6A_STATE_BEAM_CHARGE;
            Obj_Countdown_800558AC(z, 5);
            Obj_PlaySE_80055424(z, 0x8E);
        }
        break;
    case ZAKO_T6A_STATE_BEAM_CHARGE:
        Zako_TurnToPlayer_8005698C(z);
        ZakoAI_Type6A_Beam_8013E580(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T6A_STATE_FIRE_BEAM;
            Obj_Countdown_800558AC(z, 0x22);
            ZakoAI_Type6A_StartLoopSE_8013E220(z);
            ZakoAI_Type6A_AimBeam_8013E3B4(z);
        }
        break;
    case ZAKO_T6A_STATE_FIRE_BEAM:
        ZakoAI_Type6A_Beam_8013E580(z);
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type6A_ToIdle_8013E980(z);
            ZakoAI_Type6A_StopLoopSE_8013E260(z);
        }
        break;
    case ZAKO_T6A_STATE_BEAM_HOLD:
        ZakoAI_Type6A_Beam_8013E580(z);
        ZakoAI_Type6A_Chase_8013EBD4(z);

        if (z->anim != 2) {
            z->animFrame++;
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            ZakoAI_Type6A_NextChaseAnim_8013EB58(z);
        }
        break;
    case ZAKO_T6A_STATE_HAMMER_SLAM:
        z->animFrame++;
        ZakoAI_Type6A_HammerSlam_8013E6F4(z);
        ZakoAI_Type6A_Beam_8013E580(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            ZakoAI_Type6A_StopLoopSE_8013E260(z);
            ZakoAI_Type6A_ToIdle_8013E980(z);
            ZakoAI_Type6A_StopLoopSE_8013E260(z);
        }
        break;
    case ZAKO_T6A_STATE_SWING:
        ZakoAI_Type6A_SwingHitSpheres_8013EC88(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            ZakoAI_Type6A_SwingNextAnim_8013EE4C(z);
        }
        break;
    }
}

// ---- Zako types 0x67-0x69 -------------------------------------------------

void ZakoAI_Type67to69_InitSize_8013FA08(Zako *z) {
    int type;

    Zako_SetTypeModel_80052058(z, 0x69);
    Zako_SetAnimSet_80052154(z, 0x69);
    type = z->type;
    z->turnSpeed = 0x5B;
    z->hitAnim = 2;
    z->attack = 1;

    switch (type) {
    case 0x67:
        z->size = 0x10;
        z->radius = 0x6E;
        z->shadowSize = 0x50;
        z->collFlags = -0x7DFD;
        z->life = 0x1E;
        z->state = ZAKO_T67to69_STATE_CHASE;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        break;
    case 0x68:
        z->size = 0xC;
        z->radius = 0x37;
        z->shadowSize = 0x28;
        z->collFlags = -0x7DFE;
        z->life = 0x14;
        z->state = ZAKO_T67to69_STATE_SPLIT_HOP;
        z->anim = 2;
        z->animFrame = z->animTable[2].start;
        break;
    case 0x69:
        z->size = 7;
        z->radius = 0x1B;
        z->shadowSize = 0x14;
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        z->life = 2;
        z->drops = 0;
        z->state = ZAKO_T67to69_STATE_SPLIT_HOP;
        z->anim = 2;
        z->animFrame = z->animTable[2].start;
        break;
    }
}

Zako *ZakoAI_Type67to69_FindTwin_8013FB38(Zako *z, s32 type, s32 active) {
    s32 i;
    Zako *other;

    for (i = 0; i < D_800E78A0_zakoCount; i++) {
        other = &D_800E6A20_zako[i];

        if (z->slot == i) continue;

        if (other->type != type) continue;

        if (((other->flags.w >> 4) & 1) != active) continue;

        if (other->homeX != z->homeX) continue;

        if (*(s32 *)&other->homeY != *(s32 *)&z->homeY) continue;
        return other;
    }

    return 0;
}

// Called through a cast where the bytes need it: calls that pass no arguments.
s32 ZakoAI_Type67to69_ParentAlive_8013FBD4(Zako *z) {
    if (z->type == 0x68) {
        return PTOI(s32, ZakoAI_Type67to69_FindTwin_8013FB38(z, 0x67, 1));
    }

    return 0;
}

void ZakoAI_Type67to69_Launch_8013FC08(Zako *z, s16 vx, s16 vz) {
    z->velY = -0x2D;
    z->velX = vx;
    z->velZ = vz;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_KB_WALL) | ZAKO_FLAG_BOUNCED;
}

void ZakoAI_Type67to69_SplitInto_8013FC30(Zako *z, s32 type) {
    s32 vz;
    s32 vx;
    void *twin;

    vx = (z->dir.vz * -15) >> 12;
    vz = (z->dir.vx * 15) >> 12;
    twin = ZakoAI_Type67to69_FindTwin_8013FB38(z, type, 0);
    if (twin != 0) {
        Zako_Respawn_80056B04(twin, (Vec3i *)&z->posX, z->slot);
        ZakoAI_Type67to69_Launch_8013FC08(twin, vx, vz);
    }

    z->type = type;
    ZakoAI_Type67to69_Launch_8013FC08(z, -vx, -vz);
    ZakoAI_Type67to69_InitSize_8013FA08(z);
}

void ZakoAI_Type67to69_Split_8013FCE4(Zako *z) {
    u8 type;

    type = z->type;
    if (type == 0x67) {
        ZakoAI_Type67to69_SplitInto_8013FC30(z, 0x68);
    } else if (type == 0x68) {
        ZakoAI_Type67to69_SplitInto_8013FC30(z, 0x69);
    }

    Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
}

void ZakoAI_Type67to69_Die_8013FD44(Zako *z) {
    Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
    Zako_Kill_80051EB8(z, 1);
}

void ZakoAI_Type67to69_UpdateHeight_8013FD80(Zako *obj) {
    s32 base;

    if (obj->type == 0x67) {
        base = 0x118;
    } else if (obj->type == 0x68) {
        base = 0x8C;
    } else {
        base = 0x46;
    }

    if (obj->flags.bits.offscreen) {
        obj->height = base;
    } else {
        obj->height = (obj->posY - obj->rootTrans[1]) * 2 + base;
    }
}

void ZakoAI_Type67to69_HopEffects_8013FDE0(Zako *z) {
    s32 frame;

    if (z->state != ZAKO_T67to69_STATE_SPLIT_HOP) {
        frame = z->animFrame - z->animTable[z->anim].start;
        if (frame == 6) {
            if (Player_WithinXZ_80057114(z->posX, z->posZ, 0x800) != 0) {
                Obj_PlaySE_80055424(z, 0x68);
                return;
            }
        }

        if (frame == 0x15) {
            Zako_SpawnEffect_80057524(z, EFFECT_PUFF, 0, 0, 0);
        }
    }
}

// Shared by types 0x67, 0x68 and 0x69 (from the code).
void ZakoAI_Type67to69_Update_8013FE8C(Zako *z) {
    u8 state;

    if (!((z->flags.w >> 3) & 1)) {
        if (((s32 (*)(void))ZakoAI_Type67to69_ParentAlive_8013FBD4)() != 0) { // takes z; it arrives through a0
            Zako_Kill_80051EB8(z, 0);
            return;
        }

        ZakoAI_Type67to69_InitSize_8013FA08(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if ((z->flags.w >> 0x14) & 1) {
        ZakoAI_Type67to69_Split_8013FCE4(z);
        z->flags.w &= ~ZAKO_FLAG_KB_DONE;
    }

    ZakoAI_Type67to69_UpdateHeight_8013FD80(z);
    state = z->state;
    switch (state) {
    case ZAKO_T67to69_STATE_CHASE:
        if (Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->searchRadius) == 0) {
            Zako_ChasePlayer_80055C20(z, 0xE);
        } else {
            Zako_Wander_80055DE0((Actor *)z, 0xE, 0);
        }

        Zako_WalkSnap_80055480(z);

        if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
            if (z->type == 0x69) {
                ZakoAI_Type67to69_Die_8013FD44(z);
            } else {
                z->state = ZAKO_T67to69_STATE_RUN_AWAY;
                Obj_Countdown_800558AC(z, 0x3C);
            }
        } else {
            z->hit[0] = Zako_AddHitSphereNear_80058240(z, (z->radius + 0x32), z->posX,
                                        (z->posY - (z->height >> 1)),
                                        z->posZ, z->attack, z->collFlags);
        }
        break;
    case ZAKO_T67to69_STATE_RUN_AWAY:
        Zako_RunFromPlayer_80056148(z, 0xE);
        Zako_WalkSnap_80055480(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T67to69_STATE_CHASE;
        }
        break;
    case ZAKO_T67to69_STATE_SPLIT_HOP:
        if (Zako_UpdateLeap_800572EC(z) != 0) {
            z->velZ = 0;
            z->velY = 0;
            z->velX = 0;
            z->state = ZAKO_T67to69_STATE_CHASE;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
        }
        break;
    }

    ZakoAI_Type67to69_HopEffects_8013FDE0(z);
}

// ---- Zako types 0x10, 0x4B ------------------------------------------------

void ZakoAI_Type10_4B_ChargeStartEffect_801400D4(Zako *z) {
    int attach;
    attach = z->attach1;
    Effect_SpawnRings_800702E4((SVECTOR *)attach, (RingEffect *)D_80141278_chargeBurstRing, 1, 0, &z->dir);
}

void ZakoAI_Type10_4B_ChargeTrailEffect_80140110(Zako *z) {
    Zako *p = z;
    int attach = p->attach1;

    if (D_800EC410_game.frame & 1) {
        Effect_SpawnRings_800702E4((SVECTOR *)attach, (RingEffect *)D_80141224_chargeTrailCone, 1, 0, &p->dir);
    }
}

void ZakoAI_Type10_4B_Sparks_8014015C(Zako *z) {
    u32 rnd;

    if (!((z->flags.w >> 2) & 1)) {
        Effect_SpawnZigzag_80070BD0(&z->posX, 1, 0, 0x64);
    }

    rnd = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = rnd;

    if (!((rnd >> 8) & 0xF)) {
        Obj_PlaySE_80055424(z, 0x5B);
    }
}

void ZakoAI_Type10_4B_DrawGlow_801401DC(Zako *z) {
    Vec3s pos;
    Vec3s *attach;

    attach = (Vec3s *)z->attach0;
    pos.x = attach->x;
    pos.y = attach->y + 0xDC;
    pos.z = attach->z;
    Effect_DrawGlow_8006AC50((SVECTOR *)&pos, 2, 1);
}

void ZakoAI_Type10_4B_StartReturn_80140228(Zako *z) {
    s32 angle;
    s32 wrapped;
    s32 rounded;

    z->state = ZAKO_T10_4B_GLOW_STATE_RETURN;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_ROT_MODE;
    angle = Math_AngleXZ_80046360(z->homeX - z->posX, z->homeZ - z->posZ);
    wrapped = angle + 0x1000;
    rounded = wrapped;

    if (wrapped < 0) {
        rounded = angle + 0x1FFF;
    }

    z->orbitAngle = wrapped - ((rounded >> 12) << 12);
}

void ZakoAI_Type10_4B_StartWindup_801402B4(Zako *z) {
    z->state = ZAKO_T10_4B_GLOW_STATE_WINDUP;
    Obj_PlaySE_80055424(z, 0x6F);
    z->flags.w &= ~1;
    Obj_Countdown_800558AC(z, 0xA);
}

void ZakoAI_Type10_4B_KeepAboveGround_80140300(int z) {
    Zako_MoveAboveGround_80056400((Zako *)z, 0x14); // also adds the velocity to the position
}

void ZakoAI_Type10_4B_Return_80140320(Zako *self) {
    s16 x;
    s16 z;

    x = self->homeX + ((rcos(self->orbitAngle) * self->areaRadius) >> 12);
    z = self->homeZ + ((rsin(self->orbitAngle) * self->areaRadius) >> 12);
    if (Zako_MoveToPoint_80055738(self, x, self->posY, z, 0x14) != 0) {
        self->state = ZAKO_T10_4B_GLOW_STATE_ORBIT;
        Obj_Countdown_800558AC(self, 0x1E);
    }

    Zako_ReturnToHomeY_80055BBC(self, 8);
    ZakoAI_Type10_4B_KeepAboveGround_80140300(PTOI(int, self));
}

// Other code than the ZakoAI_Type10_4B_Charge of Dark Ruins, Primitive Ocean and Dexter's Island (from the code), so
// its own name, as the glow handler's states have their own prefix.
void ZakoAI_Type10_4B_GlowCharge_801403E4(Zako *z) {
    SVECTOR *dir;

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        Obj_PlaySE_80055424(z, 0x5F);
        ZakoAI_Type10_4B_StartReturn_80140228(z);
        return;
    }

    if (z->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(z, 0x53, 0x37, 0);
    }

    if (Zako_MoveToPoint_80055738(z, z->unkBC, z->unkBE, z->unkC0, z->unkA8 >> 3) != 0) {
        ZakoAI_Type10_4B_StartReturn_80140228(z);
    } else {
        z->dir.vx = z->velX;
        dir = &z->dir;
        dir->vy = z->velY;
        dir->vz = z->velZ;
        z->flags.w = (z->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_DIR;
        VectorNormalSS(dir, dir);
        Obj_ApplyVelocity_80055510(z);
        z->hit[0] = Zako_AddHitSphereNear_80058240(z, (z->radius + 0x32), z->posX, (z->posY - 0x1E), z->posZ, 0x401, COLLSHAPE_KNOCK_SLIDE | 3);
    }

    if (Zako_GetGroundY_80056C78(z, 0, 0, 0) < z->posY) {
        ZakoAI_Type10_4B_StartReturn_80140228(z);
    }
}

s32 ZakoAI_Type10_4B_CheckSpikeHit_80140548(Zako *e) {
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
void ZakoAI_Type10_4B_Update_801405CC(Zako *z) {
    s16 homeY;

    if (z->flags.bits.init == 0) {
        z->turnSpeed = 0x5B;
        homeY = z->homeY - 0xC8;
        z->homeY = homeY;
        z->posY = homeY;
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

    if (ZakoAI_Type10_4B_CheckSpikeHit_80140548(z) != 0) {
        return;
    }

    switch (z->state) {
    case ZAKO_T10_4B_GLOW_STATE_ORBIT:
        Zako_OrbitHome_80055E8C(z, 8);
        Zako_ReturnToHomeY_80055BBC(z, 8);
        ZakoAI_Type10_4B_KeepAboveGround_80140300(PTOI(int, z));

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                ZakoAI_Type10_4B_StartWindup_801402B4(z);
            }
        }
        break;
    case ZAKO_T10_4B_GLOW_STATE_WINDUP:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);
        ZakoAI_Type10_4B_DrawGlow_801401DC(z);
        ZakoAI_Type10_4B_Sparks_8014015C(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T10_4B_GLOW_STATE_CHARGE;
            z->unkA8 = 0;
            z->flags.bits.b16 = 1;
            z->unkBC = D_800EC2A0_player.posX;
            z->unkC0 = D_800EC2A0_player.posZ;
            z->unkBE = D_800EC2A0_player.posY - 0xC8;
            z->unk8F = 0;
            ZakoAI_Type10_4B_ChargeStartEffect_801400D4(z);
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

        ZakoAI_Type10_4B_GlowCharge_801403E4(z);
        ZakoAI_Type10_4B_DrawGlow_801401DC(z);
        ZakoAI_Type10_4B_Sparks_8014015C(z);
        ZakoAI_Type10_4B_ChargeTrailEffect_80140110(z);
        break;
    case ZAKO_T10_4B_GLOW_STATE_RETURN:
        ZakoAI_Type10_4B_Return_80140320(z);
        break;
    }
}

// ---- Mechanisms -----------------------------------------------------------

// Mechanism fields as Mechanism_TipUpInit_801408E0 and Mechanism_TipUpUpdate_801409F8 use them:
//   unk6 (angle): turn about z, 0 .. 0x400 (rot.vz = -angle)
//   unk8 (angleStep): added to the angle per frame while turning
//   unkC (model): room model turned (-1 = none)
//   unk12 (watchEntry): spawn entry whose non-zero unk6 starts the turn
s32 Mechanism_TipUpInit_801408E0(Mechanism *g) {
    SVECTOR rot;
    RoomObj *obj;
    Mechanism *spawn;

    obj = &D_800EC410_game.roomObjs[g->roomObj];
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;
    spawn = D_800EC410_game.mechanisms + g->unk12;
    if (spawn->unk6 != 0) {
        g->unk6 = 0x400;
        g->state = TIPUP_UP;
        obj->x = obj->baseX - obj->sizeX + 0x40;
        obj->sizeY = obj->sizeY + obj->sizeX * 2;
        obj->sizeX = 0x40;
        rot.vx = rot.vy = 0;
        rot.vz = -g->unk6;

        if (g->unkC >= 0) {
            RotMatrixZYX(&rot, D_800B4E24_roomModels[g->unkC].rotOrMtx);
        }
    } else {
        g->state = TIPUP_WAIT;
        g->unk6 = 0;
    }

    return 0;
}

s32 Mechanism_TipUpUpdate_801409F8(Mechanism *g) {
    SVECTOR rot;
    RoomObj *obj;
    Mechanism *spawn;

    obj = &D_800EC410_game.roomObjs[g->roomObj];

    switch (g->state) {
    case TIPUP_WAIT:
        spawn = D_800EC410_game.mechanisms + g->unk12;
        if (spawn->unk6 != 0) {
            g->state = TIPUP_TURN;
        }
        break;
    case TIPUP_TURN:
        g->unk6 += g->unk8;
        if (g->unk6 == g->unk8 * 3) {
            Sound_PlaySE_800878D0(0xB7);
        }

        if (g->unk6 > 0x400) {
            g->unk6 = 0x400;
            g->state = TIPUP_UP;
            obj->x = obj->baseX - obj->sizeX + 0x40;
            obj->sizeY = obj->sizeY + obj->sizeX * 2;
            obj->sizeX = 0x40;
            obj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;
        }

        rot.vx = rot.vy = 0;
        rot.vz = -g->unk6;

        if (g->unkC >= 0) {
            RotMatrixZYX(&rot, D_800B4E24_roomModels[g->unkC].rotOrMtx);
        }
        break;
    case 3:
        break;
    }

    return 0;
}

// Rooms 0x37 and 0x67's two-bar spinner (their shared handler table, D_80141480). Not main's SpinBar_Init / Update,
// which turns one bar about y (from the code).
s32 Mechanism_Room37_67SpinBarXInit_80140B78(Unk80140B78 *bar) {
    bar->angle = 0;
    return 0;
}

// SVECTOR (now SVECTOR): vx = SVECTOR vx; vy = SVECTOR vy; vz = SVECTOR vz
// Mechanism fields as Mechanism_Room37_67SpinBarXUpdate_80140B84 uses them:
//   unk6 (angle): bar angle about x, 0 .. 0x1000
//   unkA (speed): added to the angle each frame (sign = direction)
//   unkC (model): room model turned (-1 = off)
//   unkE (hitRadius): distance from a bar that hits Spike, and the hit sphere's radius
//   unk10 (length): reach of a bar from its centre
//   unk12 (rangeX): the hit test is skipped while |model posX - player posX| exceeds this
s32 Mechanism_Room37_67SpinBarXUpdate_80140B84(Mechanism *bar) {
    SVECTOR rot;
    Vec3l hit;
    PointXZPad barPos;
    PointXZPad playerPos;
    CollisionShape *shape;
    s16 ang;
    s16 i;

    if (bar->unkC < 0) {
        return 0;
    }

    ang = bar->unk6 + bar->unkA;
    bar->unk6 = ang;

    if (ang > 0x1000) {
        bar->unk6 = ang - 0x1000;
    } else if (ang < 0) {
        bar->unk6 = ang + 0x1000;
    }

    rot.vz = 0;
    rot.vy = 0;
    rot.vx = bar->unk6;
    RotMatrixZYX(&rot, D_800B4E24_roomModels[bar->unkC].rotOrMtx);

    if (bar->unk12 < (D_800B4E24_roomModels[bar->unkC].posX - D_800EC2C4_playerPosX >= 0 ?
        D_800B4E24_roomModels[bar->unkC].posX - D_800EC2C4_playerPosX :
        D_800EC2C4_playerPosX - D_800B4E24_roomModels[bar->unkC].posX)) return 0;

    barPos.x = D_800B4E24_roomModels[bar->unkC].posZ;
    barPos.z = D_800B4E24_roomModels[bar->unkC].posY;
    playerPos.x = D_800EC2A0_player.posZ;
    playerPos.z = D_800EC2A0_player.posY - D_800EC2A0_player.height / 2;

    for (i = 0; i < 2; i++) {
        ang = bar->unk6 + (i * 0x400);
        if (ang > 0x1000) ang -= 0x1000;
        if (Math_PointToLineXZ_800934D8((Vec2s *)&barPos, (Vec2s *)&playerPos, -ang, (s32 *)&hit) > bar->unk10) continue;

        if (hit.d >= bar->unkE) continue;
        rot.vx = D_800EC2A0_player.posX - D_800B4E24_roomModels[bar->unkC].posX;
        rot.vy = D_800EC2A0_player.posY - hit.z;
        rot.vz = D_800EC2A0_player.posZ - hit.x;
        VectorNormalSS(&rot, &rot);

        if (D_800B4E24_roomModels[bar->unkC].posX < D_800EC2A0_player.posX) i = -1;
        else i = 1;
        shape = Collision_AllocShape_80072280();
        if (shape != 0) {
            shape->dir = rot;
            shape->x = D_800EC2A0_player.posX + (i << 6);
            shape->y = D_800EC2A0_player.posY;
            shape->z = D_800EC2A0_player.posZ;
            shape->radius = bar->unkE;
            shape->attack = 1;
            shape->flags = COLLSHAPE_KNOCK_AIRBORNE | 3;
            Collision_Set_80071EA4(6, shape, 0);
        }
        break;
    }

    return 0;
}

// Mechanism init for D_800AF948_mechanismTables[0x37]/[0x67] entry 1. It sets the box mode (flags low nibble) to 1, hides the model (areaMask 0), and sets state 0 and timer 0.
// Mechanism fields as Mechanism_DelayedAppearInit_80140E68 uses them:
//   unk6 (timer): frames counted up in state 0 (see DelayedAppearUpdate)
s32 Mechanism_DelayedAppearInit_80140E68(Mechanism *e) {
    RoomObj *obj;
    s16 model;

    obj = D_800EC410_game.roomObjs + e->roomObj;
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    e->state = DELAYEDAPPEAR_WAIT;
    e->unk6 = 0;
    model = obj->model;
    if (model >= 0) {
        D_800B4E24_roomModels[model].areaMask = 0;
    }

    return 0;
}

// Update paired with Mechanism_DelayedAppearInit_80140E68. After delay frames it shows the model and sets box mode 2 (state 1). Then, whenever the box's unk32 equals unkC*2+1, it spawns Effect_SpawnChunks(D_801414C8_boxChunks[chunkIdx]) with SE 0x4D and 0x5F.
// Mechanism fields as Mechanism_DelayedAppearUpdate_80140ED4 uses them:
//   unk6 (timer): frames counted up in state 0
//   unk8 (delay): frames before the model is shown and the box set to mode 2
//   unkA (chunkIdx): index into D_801414C8_boxChunks, the record given to Effect_SpawnChunks_80070310
//   unkC: chunks spawn when the box's unk32 (path step counter for kinds 2/8/12/14, roomobj.h) equals unkC*2+1
s32 Mechanism_DelayedAppearUpdate_80140ED4(Mechanism *self) {
    Mechanism *msg;
    RoomObj *obj;
    s16 model;
    u16 timer;

    msg = self;
    obj = &D_800EC410_game.roomObjs[msg->roomObj];

    switch (msg->state) {
    case DELAYEDAPPEAR_WAIT:
        timer = msg->unk6 + 1;
        msg->unk6 = timer;

        if (msg->unk8 < (s16)timer) {
            msg->state = DELAYEDAPPEAR_SHOWN;
            model = obj->model;
            if (model >= 0) {
                D_800B4E24_roomModels[model].areaMask = 0xFFFF;
            }

            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        }
        break;
    case DELAYEDAPPEAR_SHOWN:
        if (obj->unk32 == ((msg->unkC * 2) + 1)) {
            Effect_SpawnChunks_80070310((SVECTOR *)obj, (ChunkParams *)&D_801414C8_boxChunks[msg->unkA]);
            Sound_PlaySEAt_80087AF8(0x4D, (Vec3u *)obj);
            Sound_PlaySEAt_80087AF8(0x5F, (Vec3u *)obj);
        }
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_TiltOnceInit_80140FF4 uses them:
//   unk16 (angle): here the tilt angle (TiltPanel_UpdateBox reads it)
// Mechanism fields as Mechanism_TiltOnceInit_80140FF4 and Mechanism_TiltOnceUpdate_80141084 use them:
//   unk8 (dir): direction 0-7 read by TiltPanel_UpdateBox
//   unkA (angleMax): largest tilt; reaching it ends the tilt (state 2)
//   unkC (model): room model tilted (RoomModel_RotateByDir idx)
//   unkE (angleStep): added to the angle each frame in state 1 (TiltPanel's angleStep, at +0x12, is subtracted instead)
//   unk16 (angle): the tilt angle
s32 Mechanism_TiltOnceInit_80140FF4(Mechanism *g) {
    RoomObj *obj;
    s32 sizeX;
    s32 sizeY;

    obj = D_800EC410_game.roomObjs + g->roomObj;
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;
    sizeX = ((u16)obj->sizeX);
    sizeY = ((u16)obj->sizeY);
    obj->unk32 = sizeX;
    obj->unk34 = sizeY;
    obj->unk36 = obj->sizeZ;
    g->state = TILTONCE_WAIT;
    g->unk6 = 0;
    g->unk16 = 0;
    // Called through a cast where the bytes need it: calls that pass 4 arguments; calls that read the return value as s32.
    obj->shape = ((s32 (*)(Mechanism *, RoomObj *, s32, s32))TiltPanel_UpdateBox_80092404)(g, obj, sizeX, sizeY);
    return 0;
}

s32 Mechanism_TiltOnceUpdate_80141084(Mechanism *a) {
    RoomObj *s;

    s = &D_800EC410_game.roomObjs[a->roomObj];

    if (a->state == TILTONCE_TILT) {
        if (a->unk16 == 0) {
            Sound_PlaySE_800878D0(0xB8);
        }

        a->unk16 += a->unkE;
        if (a->unkA < a->unk16) {
            a->unk16 = a->unkA;
            a->state = TILTONCE_TILTED;
        }
    }

    s->shape = TiltPanel_UpdateBox_80092404(a, s);

    if (a->unkA / 2 >= a->unk16) {
        s->colFlags = 6;
    } else {
        s->colFlags = COLFLAG_SLIDE;
    }

    RoomModel_RotateByDir_80091CE4(7, a->unkC, a->unk16);
    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x35 (D_800AF948_mechanismTables).
MechanismHandler D_801413FC[] = {
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { CountDisplay_Update_80092F54, CountDisplay_Update_80092F54, 0 },
    { CamOnCount_Init_80093030, CamOnCount_Update_8009309C, 0 },
    { Mechanism_TipUpInit_801408E0, Mechanism_TipUpUpdate_801409F8, 0 },
    { 0 },
};

// Room 0x36 (D_800AF948_mechanismTables).
MechanismHandler D_80141438[] = {
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { GrowBox_Init_80091950, GrowBox_Update_800919DC, 0 },
    { Mechanism_TiltOnceInit_80140FF4, Mechanism_TiltOnceUpdate_80141084, 0 },
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DripsInit_8013D000, (s32 (*)(Mechanism *))Mechanism_DripsUpdate_8013D15C, 0 },
    { 0 },
};

// Rooms 0x37, 0x67 (D_800AF948_mechanismTables).
MechanismHandler D_80141480[] = {
    { (s32 (*)(Mechanism *))Mechanism_Room37_67SpinBarXInit_80140B78, Mechanism_Room37_67SpinBarXUpdate_80140B84, 0 },
    { Mechanism_DelayedAppearInit_80140E68, Mechanism_DelayedAppearUpdate_80140ED4, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, Mechanism_RiddenLinkRunUpdate_8009476C, 0 },
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { 0 },
};
