// raining_lake.c: Raining Lake's room code: its enemies and mechanisms, 0x8013D000-0x8013F1B4,
// ZakoAI_Type0B_EmitBehind_8013D000 .. RainingLake_SpikeAccelEffect_8013F0C0 in address order (28 functions). One
// of the developers' original files, recovered from the link layout: it opens the overlay, at its load address; it
// runs to the end of the overlay's code, where the data begins. Every object starts
// 16-aligned here, so only 10 of its function starts could begin an object unseen (16-aligned, no padding before
// them); none of them shows anything either way, so it is one file as far as the layout shows. The file name is
// ours: no string in the overlay names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0
// -mhard-float with gas, pinned for each of its functions (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Room_AreaAt_80079858
#define DECLARES_Zako_AddHitSphere_8005815C
#define DECLARES_rsin
#include "ctx.h"
#include "effect.h"
#include "zako.h"
#include "game.h"
#include "roomobj.h"
#include "player.h"
#include "inline_n.h"
#include "ottag.h"
#include "libgpu.h"
#include "zakoshots.h"
#include "debris.h"
#include "matrix.h"
#include "roommodel.h"
#include "collision.h"
#include "libc.h"
#include "libgte.h"
#include "camera.h"

// Declared as returning u16 (the definition returns s32): the shipped code in this file needs it.
u16 Room_AreaAt_80079858(s32 x, s32 y, s32 z);

// Declared as returning s32 and taking radius, attack and collFlags as s32 (the definition returns struct
// CollisionShape * and takes them as s16): the shipped code in this file needs it.
s32 Zako_AddHitSphere_8005815C(Zako *z, s32 radius, s16 px, s16 py, s16 pz, s32 attack, s32 collFlags);

// Declared as taking a as s16 (Sony's declaration in libgte.h: int rsin(int a)): the shipped code in this file needs
// it.
extern s32 rsin(s16 arg0);

typedef struct {
    s16 x;                              // 0x00 current position (DripsUpdate Puff.x)
    s16 y;                              // 0x02 (Puff.y)
    s16 z;                              // 0x04 (Puff.z)
    s16 gy;                             // 0x06 ground height under the source; the drip lands there (Puff.gy)
    s16 sx;                             // 0x08 start position (Puff.sx)
    s16 sy;                             // 0x0A (Puff.sy)
    s16 sz;                             // 0x0C (Puff.sz)
    s8  active;                         // 0x0E 0 = waiting for timer (Puff.active)
    s8  unkF;
    s16 unk10;
    s16 unk12;
    s16 unk14;
    s16 unk16;
    s16 timer;                          // 0x18 frames until the next drip (Puff.timer)
    s16 reload;                         // 0x1A timer reload (Puff.reload)
    s16 unk1C;
    s16 unk1E;
} Dst;

typedef struct {
    s16 unk0;
    s16 x;                              // 0x02 drip source position (same 0x10-byte record as Primitive Ocean's EfEntry and Urban City's SndEntry)
    s16 y;                              // 0x04
    s16 z;                              // 0x06
    s16 unk8;
    s16 reload;                         // 0x0A wait in frames before the next drip; DripsUpdate counts it down only while no drip is falling or splashing, so it runs from the end of one drip to the start of the next
    s16 unkC;
    s16 unkE;
} Src;

typedef struct {
    u16 magic;
    u8 ver;
    u8 pad3;
    u8 count;
    u8 pad5;
    u8 pad6;
    u8 pad7;
    Src items[1];
} Hdr;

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

// Puff.phase of a drip source (Mechanism_DripsUpdate), seen in Raining Lake room 0x02 with the camera eye held by hand
// at a fixed point 500 from source 0 in x, looking at the point midway between it and the ground below it, and
// cookies held at 5 by hand. Four of the room's 21 sources read: each phase 0 run and its drop differ by source, and
// phase 1 was 6 VSyncs in every whole run. Primitive Ocean's and Urban City's copies are the same code (from the
// code); Icicle Cave's adds a sound at the landing and was seen in its own room (icicle_cave.c).
#define DRIP_PHASE_FALL 0               // from the source's start: 78, 126, 94 and 118 VSyncs. Source 0 hung 68 VSyncs,
                                        // then fell 225 in y in its last 10 VSyncs (the rest of the 310 to the ground
                                        // height on DRIP_PHASE_LANDED's first row); in the
                                        // shots a small blue drop at the top of the view, lower in each shot from 84
                                        // to 92 (seen in game; the shots trail the rows by a few VSyncs)
#define DRIP_PHASE_LANDED 1             // from the row the drop reached the ground height, 6 VSyncs, then the source
                                        // went inactive (the value left at 1 until its next start); a spray of pale
                                        // blue dots on the ground below in shots 94-96, rows where the source was
                                        // already inactive (seen in game; the shots trail the rows)

typedef struct {
    s32 otz;
    s32 sxy;
} Scr;

typedef struct {
    OtTag tag;
    u32 mode;
    u32 rgb0;
    u32 xy0;
    u32 rgb1;
    u32 xy1;
} LineG2M;

typedef struct {
    u8 pad0[8];
    s32 sx;
    s32 sy;
    s32 otz;
    u32 sxy;
    u32 sxy2;
    u16 seed0;
    u16 seed1;
    SVECTOR pos;
    SVECTOR cam;
} Scratch;

typedef struct {
    s16 x;
    s16 y;
    s16 z;
    s8 flag;                            // DROP_*; 3-5 the splash sprite's frame
    u8 speed;
} Drop;

// Drop.flag, a rain drop's state (Mechanism_RainUpdate_8013E950). Seen in RAM in room 0x02 with no input (eight of the
// 230 drops over 200 VSyncs, cookies held at 5 by hand).
#define DROP_FREE 0     // set falling again on the next update, 0x258 above a point a quarter of the way from the
                        // camera eye to its target, and freed again in that same update if it is out of view (from
                        // the code); 2 to 16 VSyncs between falls (seen in RAM)
#define DROP_FALLING 1  // y grows by the drop's speed each update and it is drawn as a streak (from the code); one drop
                        // fell 136 per update; falls of 6 to 13 VSyncs, 74 ending at 0 (from the code, below the
                        // splash height outside the splash box, or out of view) and 30 in a splash (seen in RAM)
#define DROP_SPLASH 2   // written where a drop reaches the splash height within 0x400 of the camera in x and z (from
                        // the code); the same update's draw steps it to 3 when it is in view and frees it when it is
                        // not, so no row read 2: the 30 splashes read 3, 4 and 5 (the sprite's frames, a count; 2
                        // VSyncs each but for one 4 of 1 and one 5 of 5 VSyncs), then 0; one more read 5 on the first
                        // row (seen in RAM)

typedef union { u16 u; s16 s; } H16;

typedef struct {
    H16 x;                              // x step added to every drop each frame (read, then reset to -3)
    H16 z;                              // z step added to every drop each frame (read, then reset to -3)
} Wind;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
RingEffect D_8013F1C0_type0BRingEffect = {
    { 0 }, 0, 0, 0, 16, 200, 170, 0, 0x7CAC, 0, 136, 39, 27, 4604992, { 0 }, 131586, 0, 28, 26, 30, 0, 0, 0, 0, 0,
};
extern ShotModel D_8013F340_type28ShotModel[];
extern ZakoType28Shot D_8013F2A0_type28Shots[];
extern u8 D_8013F7B0_dripCount[1];
extern Puff D_8013F3B0_dripSources[];
extern Wind D_8013FEE8_rainWind;
extern Drop D_8013F7B8_rainDrops[];
s16 D_8013F214_spikeAccelScript[] = {
    30, 8368, 1806, 48, 4, 45, 47, 33, 12, 12, 19, 7, 3, 31, 27, 7, 4, 1, 3, 14, 2, 1, 32, 8, 3, 4,
};
s16 *D_8013F248_spikeAccelEffect[1] = { D_8013F214_spikeAccelScript };

static inline void setquad(PolyFT4Words *p, s16 x, s16 y, s16 w, s16 h) {
    p->xy0 = (y << 16) | (x & 0xFFFF);
    p->xy1 = (y << 16) | ((x + w) & 0xFFFF);
    p->xy2 = ((y + h) << 16) | (x & 0xFFFF);
    p->xy3 = ((y + h) << 16) | ((x + w) & 0xFFFF);
}

void ZakoAI_Type28_UpdateShots_8013DA94(void);

// ---- Zako type 0x0B -------------------------------------------------------

void ZakoAI_Type0B_EmitBehind_8013D000(Zako *z) {
    SVECTOR pos;
    u16 temp;

    temp = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = temp;

    if (((temp >> 8) & 0x3F) == 0) {
        pos.vx = z->posX - ((z->dir.vx * 25) >> 9);
        pos.vy = z->posY;
        pos.vz = z->posZ - ((z->dir.vz * 25) >> 9);
        Effect_SpawnRings_800702E4(&pos, &D_8013F1C0_type0BRingEffect, 1, 0, 0);
    }
}

s16 ZakoAI_Type0B_AnimSineSpeed_8013D0B0(Zako *z, s16 hi, s16 lo) {
    AnimRange *range;
    s32 span;
    s32 t;

    range = (AnimRange *) (z->anim * 4 + PTOI(s32, z->animTable));
    span = range->end - range->start;
    t = (((z->animFrame - range->start) % span) << 12) / span;
    return (((rsin(((t + 0xC00) % 0x1000)) * (hi - lo)) >> 13) + ((hi + lo) / 2));
}

// Called through a cast where the bytes need it: calls that pass 1 argument.
s32 ZakoAI_Type0B_IsSpikeOnRidePoint_8013D1C4(void)
{
    s32 distance;
    s32 result;

    distance = abs(D_800E7860_zakoGen.rideY - D_800EC2C8_playerPosY);
    result = 0;

    if (distance < 50) {
        result = Player_WithinXZ_80057114(D_800E7860_zakoGen.rideX, D_800E7860_zakoGen.rideZ, 200) != 0;
    }

    return result;
}

s32 ZakoAI_Type0B_IsSpikeOffRidePoint_8013D224(void) {
    s32 result;

    if ((abs(D_800E7860_zakoGen.rideY - D_800EC2C8_playerPosY) >= 0x33) ||
        (result = 0, Player_WithinXZ_80057114(D_800E7860_zakoGen.rideX, D_800E7860_zakoGen.rideZ, 0xFA) == 0)) {
        result = 1;
    }

    return result;
}

void ZakoAI_Type0B_ReactToRider_8013D294(Zako *e) {
    if (e->flags.w & 1) {
        if (ZakoAI_Type0B_IsSpikeOffRidePoint_8013D224() != 0) {
            if (e->anim != 1) {
                e->anim = 1;
                e->animFrame = e->animTable[1].start;
            }

            e->flags.w = e->flags.w & ~1;
        }
    } else if (((s32 (*)(Zako *))ZakoAI_Type0B_IsSpikeOnRidePoint_8013D1C4)(e) != 0) {
        if (e->anim != 1) {
            e->anim = 1;
            e->animFrame = e->animTable[1].start;
        }

        e->flags.w = e->flags.w | 1;
    }

    if (e->anim == 1) {
        if (e->animFrame == e->animTable[e->anim].start + 0xF) {
            Obj_PlaySE_80055424(e, 0xAD);
        } else if (e->animFrame == e->animTable[e->anim].end) {
            e->anim = 0;
            e->animFrame = e->animTable[0].start;
        }
    }
}

void ZakoAI_Type0B_SetRidePoint_8013D3B8(Zako *z) {
    D_800E7860_zakoGen.rideY = z->rootTrans[1] - 0xB4;
    D_800E7860_zakoGen.rideX = z->posX + (-(z->dir.vx * 150) >> 12);
    D_800E7860_zakoGen.rideZ = z->posZ + (-(z->dir.vz * 150) >> 12);
}

void ZakoAI_Type0B_AddFrontHitSphere_8013D430(Zako *obj) {
    u8 temp;

    temp = obj->unk8F;
    if (temp != 0) {
        obj->unk8F = temp - 1;
        return;
    }

    if (Zako_PopHitResult_8005830C(obj, 0) == CONTACT_ATTACK_LANDED) {
        obj->unk8F = 0xA;
        return;
    }

    obj->hit[0] = Zako_AddHitSphere_8005815C(obj, 0xC8,
                               obj->posX + ((obj->dir.vx * 175) >> 11),
                               obj->posY - 0xFA,
                               obj->posZ + ((obj->dir.vz * 175) >> 11),
                               0, 0x101);
}

// Type 0x0B in Raining Lake follows its patrol path at a speed that swings between 8 and 20 with the animation. It carries its room object (sizeX/Z 0xFA), and it reacts (anim 1, SE 0xAD) when Spike steps onto or off the point 150 units behind its centre.
void ZakoAI_Type0B_Update_8013D518(Zako *z) {
    if (!((z->flags.w >> 3) & 1)) {
        z->collFlags = -0x4000;
        z->pathIdx = 0;
        z->radius = 0;
        z->attack = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->flags.w &= ~1;

        if (z->pathLen != 0) {
            Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
            Zako_FacePathPoint_8005868C(z, 1);
        }

        z->flags.w |= ZAKO_FLAG_PATH_BACK;
        D_800EC410_game.roomObjs[z->roomObj].sizeX = 0xFA;
        D_800EC410_game.roomObjs[z->roomObj].sizeZ = 0xFA;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    ZakoAI_Type0B_SetRidePoint_8013D3B8(z);
    ZakoAI_Type0B_EmitBehind_8013D000(z);
    Zako_FollowPath_800585F0(z, ZakoAI_Type0B_AnimSineSpeed_8013D0B0(z, 0x14, 8), 0, 0);
    Obj_ApplyVelocity_80055510(z);
    ZakoAI_Type0B_ReactToRider_8013D294(z);
    ZakoAI_Type0B_AddFrontHitSphere_8013D430(z);
}

// ---- Zako type 0x28 -------------------------------------------------------

void ZakoAI_Type28_LoadModelAtZako_8013D660(Zako *src, ShotModel *model, s32 modelId) {
    Zako_SetTypeModel_80052058((Zako *)model, modelId);
    Zako_GetAnimTable_800520C8((Zako *)model, modelId);
    model->animFrame = 0;
    model->dir.pad = 3;
    *(Bytes8 *)&model->dir = *(Bytes8 *)&src->dir;     // a byte-aligned 8-byte copy, not an SVECTOR assignment
    model->posX = src->posX;
    model->posY = src->posY;
    model->posZ = src->posZ;
}

void ZakoAI_Type28_DrawShot_8013D700(s32 idx, s32 scale) {
    VECTOR scaleVec;
    ShotModel *e;

    e = &D_8013F340_type28ShotModel[idx];
    if (Obj_IsOffscreen_80051430((VECTOR *)&e->posX, 0, 0) == 0) {
        scaleVec.vz = scale << 8;
        scaleVec.vy = scale << 8;
        scaleVec.vx = scale << 8;
        Matrix_FromDir_8001486C(&e->dir, e->boneMats);
        ScaleMatrix(e->boneMats, &scaleVec);
        Model_PoseBones_800157A0((SkinnedModel *)e, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)e);
        Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (SkinnedModel *)e);
    }
}

void ZakoAI_Type28_InitShots_8013D7C8(Zako *owner) {
    s32 i;

    ZakoAI_Type28_LoadModelAtZako_8013D660(owner, D_8013F340_type28ShotModel, 0x83);

    for (i = 7; i >= 0; i--) {
        D_8013F2A0_type28Shots[i].timer = 0;
    }

    Zako_AddFrameHook_800575A8(&ZakoAI_Type28_UpdateShots_8013DA94);
}

// Called through a cast where the bytes need it: calls that pass 1 argument.
s32 ZakoAI_Type28_FindFreeShot_8013D81C(void) {
    s32 i;

    for (i = 7; i >= 0; i--) {
        if (D_8013F2A0_type28Shots[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type28_FireShot_8013D858(Zako *z, s32 height, s16 dist) {
    s32 idx;
    ZakoType28Shot *p;
    s16 sn;
    s16 cs;

    idx = ((s32 (*)(Zako *))ZakoAI_Type28_FindFreeShot_8013D81C)(z);
    if (idx != -1) {
        p = &D_8013F2A0_type28Shots[idx];
        sn = rcos(z->heading);
        cs = rsin(z->heading);
        p->x = z->posX + ((sn * dist) >> 12);
        p->y = z->posY - height;
        p->z = z->posZ + ((cs * dist) >> 12);
        p->vx = sn / 48;
        p->vz = cs / 48;
        p->vy = -0x28;
        p->timer = p->timer + 1;
        p->owner = z->slot;
    }
}

s32 ZakoAI_Type28_ShotInGround_8013D990(SVECTOR *shot) {
    return Ground_GetHeight_80043420(shot->vx, shot->vy, shot->vz) < shot->vy;
}

void ZakoAI_Type28_ShotTrail_8013D9CC(ZakoType28Shot *shot) {
    short pos[3];

    pos[0] = shot->x;
    pos[1] = shot->y;
    pos[2] = shot->z;
    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, pos);
}

// From the code: 16 effect-0xA spawns with an effect 0x16 on every other one, then EFFECT_PUFF and EFFECT_RAYS
// (Primitive Ocean's and Dexter's Island's ZakoAI_Type28_ShotBurst spawn effect 0xA 32 times and nothing else).
void ZakoAI_Type28_ShotBurstRays_8013DA0C(ZakoType28Shot *shot) {
    u16 pos[4];
    s32 i;

    pos[0] = shot->x;
    pos[1] = shot->y;
    i = 0;
    pos[2] = shot->z;
    do {
        Effect_Spawn_80069918(0xA, pos);

        if (i & 1) {
            Effect_Spawn_80069918(0x16, pos);
        }

        i += 1;
    } while (i < 0x10);

    Effect_Spawn_80069918(EFFECT_PUFF, pos);
    Effect_Spawn_80069918(EFFECT_RAYS, pos);
}

void ZakoAI_Type28_UpdateShots_8013DA94(void) {
    ZakoType28Shot *p;
    Zako *owner;
    s32 i;
    ShotModel *g = D_8013F340_type28ShotModel;

    for (i = 7; i >= 0; i--) {
        p = &D_8013F2A0_type28Shots[i];
        if (p->timer != 0) {
            p->timer++;
            p->vy += 4;
            owner = &D_800E6A20_zako[p->owner];
            ZakoAI_Type28_ShotTrail_8013D9CC(p);
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;

            if (Zako_PopHitResult_8005830C(owner, 0) == CONTACT_ATTACK_LANDED) {
                p->timer = 0;
                ZakoAI_Type28_ShotBurstRays_8013DA0C(p);
                Obj_PlaySE_80055424(owner, 0x6B);
                continue;
            }

            if (ZakoAI_Type28_ShotInGround_8013D990((SVECTOR *)p) != 0 || owner->posY + 0x600 < p->y) {
                p->timer = 0;
                ZakoAI_Type28_ShotBurstRays_8013DA0C(p);
                continue;
            }

            g->posX = p->x;
            g->posY = p->y;
            g->posZ = p->z;
            g->dir.vx = p->vx;
            g->dir.vy = p->vy;
            g->dir.vz = p->vz;
            VectorNormalSS(&g->dir, &g->dir);
            ZakoAI_Type28_DrawShot_8013D700(0, 3);
            owner->hit[0] = (s32)Zako_AddHitSphere_8005815C(owner, 0x1E, p->x, p->y, p->z, 1, 0x203);
        }
    }
}

void ZakoAI_Type28_BurrowEffect_8013DC70(int z) {
    Zako_SpawnEffect_80057524((Zako *)z, EFFECT_FLASH_WHITE, 0, 0, 0);
}

void ZakoAI_Type28_CheckSpikeHit_8013DC9C(Zako *z) {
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

void ZakoAI_Type28_StartEmerge_8013DD2C(Zako *z) {
    u16 frame;

    z->state = ZAKO_T28_STATE_EMERGE;
    z->anim = 1;
    frame = z->animTable[1].start;
    z->velZ = 0;
    z->velY = 0;
    z->velX = 0;
    z->animFrame = frame;
    ZakoAI_Type28_BurrowEffect_8013DC70(PTOI(int, z));
    Obj_TurnToward_8005687C(z, (D_800EC2A0_player.posX - z->posX), (D_800EC2A0_player.posZ - z->posZ), 0, 0x1000);
}

void ZakoAI_Type28_Fire_8013DDBC(Zako *z) {
    u8 temp;

    temp = z->unk8F + 1;
    z->unk8F = temp;

    if (temp < 2) {
        ZakoAI_Type28_FireShot_8013D858(z, 0x46, 0xA0);
        Obj_PlaySE_80055424(z, 0x4B);
    } else {
        Obj_PlaySE_80055424(z, 0x48);
    }
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type28_InitStats_8013DE20(Zako *z) {
    s16 temp;

    temp = z->homeX;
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
    Obj_Countdown_800558AC(z, (temp % 60) + 0x3C);
    Zako_DisableCollision_80051E54(z);
}

s32 ZakoAI_Type28_CheckShotHit_8013DEF8(Zako *z) {
    u32 hitType;

    Zako_TurnToPlayer_8005698C(z);
    hitType = z->contact >> 0x1C;
    if (hitType == CONTACT_ATTACK_LANDED) {
        z->state = hitType;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        ZakoAI_Type28_BurrowEffect_8013DC70(PTOI(int, z));
        return 1;
    }

    return 0;
}

// Type 0x28 hides (size 0, shadow only) until its countdown ends and Spike comes within 0x5DC of home. It then emerges facing him and calls Fire three times (anim 3 frame start + 0x14): the first launches one lobbed shot with SE 0x4B, the other two only play SE 0x48. It hides again after the third call, or at once on contact kind 6 (ZakoAI_Type28_CheckShotHit).
void ZakoAI_Type28_Update_8013DF54(Zako *z) {
    s32 anim;
    s32 state;

    if (!((z->flags.w >> 3) & 1)) {
        ((void (*)(void))ZakoAI_Type28_InitStats_8013DE20)();
        z->shadowSize = 0x64;
        z->size = 0;
        z->countdown = 0;
        z->flags.w = z->flags.w & ~1;
        ZakoAI_Type28_InitShots_8013D7C8(z);
        z->flags.w = z->flags.w | ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    state = z->state;
    switch (state) {
    case ZAKO_T28_STATE_HIDDEN:
        z->size = 0;
        Shadow_Draw_8001F624(&z->posX, Zako_GetGroundY_80056C78(z, 0, 0, 0), z->shadowSize, z->groundTilt);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, 0x5DC) == 0) {
                ZakoAI_Type28_StartEmerge_8013DD2C(z);
                z->size = 0xE;
                Zako_EnableCollision_80051DEC(z);
            }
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
                z->animFrame = z->animTable[state].start;
                z->unk8F = 0;
            }
        }
        break;
    case ZAKO_T28_STATE_FIRE:
        if (ZakoAI_Type28_CheckShotHit_8013DEF8(z) == 0) {
            if (z->animFrame == z->animTable[z->anim].start + 0x14) {
                ZakoAI_Type28_Fire_8013DDBC(z);
            }

            if (z->unk8F >= 3) {
                z->state = ZAKO_T28_STATE_SINK;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                ZakoAI_Type28_BurrowEffect_8013DC70(PTOI(int, z));
            }
        }
        break;
    case ZAKO_T28_STATE_SINK:
        Zako_DisableCollision_80051E54(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T28_STATE_HIDDEN;
            z->anim = 1;
            z->animFrame = z->animTable[1].start;
            ZakoAI_Type28_BurrowEffect_8013DC70(PTOI(int, z));
            Obj_Countdown_800558AC(z, 0x3C);
        }
        break;
    }

    ZakoAI_Type28_CheckSpikeHit_8013DC9C(z);
}

// ---- Mechanisms -----------------------------------------------------------

// The list comes through Game.effData (0x8254). Here it holds a ".EF" list of up to 32 drip sources.
s32 Mechanism_DripsInit_8013E1E0(void) {
    Hdr *hdr;
    Src *items;
    s32 i;
    s16 r;
    s16 t;

    hdr = (Hdr *)D_800EC410_game.effData;
    D_8013F7B0_dripCount[0] = 0;
    items = hdr->items;

    if (hdr->magic != 0x452E) {
        return 1;
    }

    if (hdr->ver != 0x46) {
        return 1;
    }

    D_8013F7B0_dripCount[0] = hdr->count;
    if (D_8013F7B0_dripCount[0] > 0x20) {
        D_8013F7B0_dripCount[0] = 0x20;
    }

    for (i = 0; i < D_8013F7B0_dripCount[0]; i++) {
        D_8013F3B0_dripSources[i].active = 0;
        t = items[i].x;
        D_8013F3B0_dripSources[i].x = t;
        D_8013F3B0_dripSources[i].sx = t;
        t = items[i].y;
        D_8013F3B0_dripSources[i].y = t;
        D_8013F3B0_dripSources[i].sy = t;
        t = items[i].z;
        D_8013F3B0_dripSources[i].z = t;
        D_8013F3B0_dripSources[i].sz = t;
        r = Ground_GetHeight_80043420(items[i].x, items[i].y + 0x200, items[i].z);
        D_8013F3B0_dripSources[i].gy = r;

        if (r < items[i].y) {
            D_8013F3B0_dripSources[i].gy = Ground_GetHeight_80043420(items[i].x, items[i].y + 0x1000, items[i].z);
        }

        D_8013F3B0_dripSources[i].timer = 1;
        D_8013F3B0_dripSources[i].reload = items[i].reload;
    }

    return 0;
}

s32 Mechanism_DripsUpdate_8013E33C(void) {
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

    if ((*D_8013F7B0_dripCount) == 0) {
        return 0;
    }

    e = D_8013F3B0_dripSources;
    for (i = 0; i < (*D_8013F7B0_dripCount); i++, e++) {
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
                *(u32 *)&D_8013F3B0_dripSources[i].u = 0x170F60C0;
            }
        }
    }

    e = D_8013F3B0_dripSources;
    for (i = 0; i < (*D_8013F7B0_dripCount); i++, e++) {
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
    e = D_8013F3B0_dripSources;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    p = (PolyFT4Words *)D_800EC410_game.prim;

    for (i = 0; i < (*D_8013F7B0_dripCount); i++, e++) {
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

// Raining Lake's rain. It is the table's third entry with no init: Mechanisms_StartRoom stops at the null init, but Mechanisms_UpdateRoom keeps going while the update is non-null, and it calls update(0) because grp is 0.
s32 Mechanism_RainUpdate_8013E950(void) {
    #ifdef APE_NATIVE
    Scratch *sp = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    Scratch *sp = (Scratch *)0x1F800000;
    #endif
    PolyFT4Words *p;
    u32 *ot;
    Drop *d;
    s32 i;
    s32 wx;
    s32 wz;
    s16 lim;
    s32 k;
    s32 w;
    s32 h;
    s32 f;
    s32 tx;
    s32 ty;
    u16 r0;
    u16 r1;

    sp->cam = D_800EC410_game.cameraEye;
    sp->pos.vx = D_800EC410_game.cameraAt.vx - sp->cam.vx;
    sp->pos.vy = D_800EC410_game.cameraAt.vy - sp->cam.vy;
    sp->pos.vz = D_800EC410_game.cameraAt.vz - sp->cam.vz;
    wx = D_8013FEE8_rainWind.x.u;
    wz = D_8013FEE8_rainWind.z.u;
    VectorNormalSS(&sp->pos, &sp->pos);
    sp->cam.vx += sp->pos.vx >> 2;
    sp->cam.vy += sp->pos.vy >> 2;
    sp->cam.vz += sp->pos.vz >> 2;
    k = Room_AreaAt_80079858(sp->cam.vx, sp->cam.vy + 0x1F4, sp->cam.vz) >> 12;
    if ((D_800E69C8_camRadarView == 1 && k != 0) || (D_800EC310_playerStateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_SWIM || ((D_800EC310_playerStateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_JUMP && k != 0)) {
        lim = -0x80D;
    } else {
        lim = -0xA0D;
    }

    D_8013FEE8_rainWind.z.s = -3;
    D_8013FEE8_rainWind.x.s = -3;
    sp->seed0 = D_800AE9D0_rand1;
    sp->seed1 = D_800AE9D2_rand2;
    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    i = 0xE5;
    p = (PolyFT4Words *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    d = D_8013F7B8_rainDrops;
    for (; i >= 0; i--, d++) {
        if (d->flag == DROP_FREE) {
            d->flag = DROP_FALLING;
            r0 = sp->seed0 * 5 + 1;
            r1 = sp->seed1 * 5 + 1;
            sp->seed0 = r0;
            sp->seed1 = r1;
            d->x = (((r0 >> 8) - 0x80) << 4) + (((r1 >> 8) - 0x80) << 2);
            r0 = sp->seed0 * 5 + 1;
            r1 = sp->seed1 * 5 + 1;
            sp->seed0 = r0;
            sp->seed1 = r1;
            d->z = (((r0 >> 8) - 0x80) << 4) + (((r1 >> 8) - 0x80) << 2);
            d->y = -0x258;
            r0 = sp->seed0 * 5 + 1;
            sp->seed0 = r0;
            d->speed = ((r0 >> 8) & 0x3F) + 0x80;
        }

        if (d->flag == DROP_FALLING) {
            d->x += wx;
            d->y += d->speed;
            d->z += wz;

            if (lim < sp->cam.vy + d->y) {
                if ((u16)(d->x + 0x3FF) < 0x7FF && d->z >= -0x3FF && d->z < 0x400) {
                    d->y = lim - sp->cam.vy;
                    d->flag = DROP_SPLASH;
                    sp->seed0 = sp->seed0 * 5 + 1;
                    sp->seed1 = sp->seed1 * 5 + 1;
                } else {
                    d->flag = DROP_FREE;
                    continue;
                }
            }
        }

        sp->pos.vx = sp->cam.vx + d->x;
        sp->pos.vy = sp->cam.vy + d->y;
        sp->pos.vz = sp->cam.vz + d->z;
        gte_ldv0(&sp->pos);
        gte_rtps();
        gte_stsxy(&sp->sxy);
        gte_stszotz(&sp->otz);
        ty = sp->sxy;
        tx = ty;
        ty >>= 16;
        tx &= 0xFFFF;
        sp->sy = ty;
        sp->sx = tx;
        if ((u32)(sp->sx + 0xC0) < 0x301 && sp->otz > 0 && sp->otz < 0x800) {
            f = d->flag;
            if (f == DROP_FALLING) {
                LineG2M *l = (LineG2M *)p;
                sp->pos.vx -= wx;
                sp->pos.vy -= (d->speed * 3) >> 1;
                sp->pos.vz -= wz;
                gte_ldv0(&sp->pos);
                gte_rtps();
                gte_stsxy(&sp->sxy2);
                setlen(l, 5);
                l->mode = _get_mode(0, 1, getTPage(0, 3, 768, 256));
                l->rgb0 = 0x53FEB446;
                l->xy0 = sp->sxy;
                l->rgb1 = 0x5A3C28;
                l->xy1 = sp->sxy2;
                addPrim(&ot[sp->otz], l);
                p = (PolyFT4Words *)(l + 1);
            } else if (f >= 5) {
kill:
                d->flag = DROP_FREE;
            } else {
                d->flag = d->flag + 1;
                w = 0xA40 / sp->otz;
                h = 0x7B0 / sp->otz;
                setlen(p, 9);
                p->c0 = 0x2F000000;
                p->xy0 = ((sp->sy - w) << 16) | ((sp->sx - h) & 0xFFFF);
                p->xy1 = ((sp->sy - w) << 16) | ((sp->sx + h) & 0xFFFF);
                p->xy2 = (sp->sy << 16) | ((sp->sx - h) & 0xFFFF);
                p->xy3 = (sp->sy << 16) | ((sp->sx + h) & 0xFFFF);
                p->uv0 = ((d->flag << 11) + 0x800) | 0x7CAC00B0;
                p->uv1 = ((d->flag << 11) + 0x800) | 0x7C00BF;
                p->uv2 = ((d->flag * 0x800) + 0xF00) | 0xB0;
                p->uv3 = ((d->flag * 0x800) + 0xF00) | 0xBF;
                addPrim(&ot[sp->otz], p);
                p++;
            }
        } else {
            // off screen: shares the f >= 5 branch's d->flag = 0, which sits between the
            // other two branches; a separate d->flag = 0 here moves it; needed for the byte match
            goto kill;
        }
    }

    D_800EC410_game.prim = p;
    D_800AE9D0_rand1 = sp->seed0;
    D_800AE9D2_rand2 = sp->seed1;
    return 0;
}

// ---- Raining Lake ---------------------------------------------------------

// The RNG loop runs 3–10 times, but only the last position is used, so it spawns one effect per call.
void RainingLake_SpikeAccelEffect_8013F0C0(void)
{
    int i;
    SVECTOR position;

    for (i = 0; i < (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 7) + 3; i++) {
        position.vx = D_800EC2A0_player.posX + (((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 8) & 127) - 64;
        position.vy = D_800EC2A0_player.posY;
        position.vz = D_800EC2A0_player.posZ + (((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 8) & 127) - 64;
    }

    Effect_SpawnFrom_8006974C(200, (Vec3s *)&position, D_8013F248_spikeAccelEffect, 0);
}
