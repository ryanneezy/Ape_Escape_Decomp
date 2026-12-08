// jungle_river.c: Jungle River's room code: its enemies and the boat, 0x8013D000-0x80142534,
// ZakoAI_Type11_SticksShaken_8013D000 .. JungleRiver_BoatIdleUpdate_801423AC in address order (76 functions). One
// of the developers' original files, recovered from the link layout: it opens the overlay, at its load address; it
// runs to the end of the overlay's code, where the data begins. Every object starts
// 16-aligned here, so only 18 of its function starts could begin an object unseen (16-aligned, no padding before
// them); none of them shows anything either way, so it is one file as far as the layout shows. The file name is
// ours: no string in the overlay names a source file. It builds in 2 parts, because no single
// setting of this build reproduces the whole file: most of it with GCC 2.8.1 -O2 -G0 -mhard-float and gas;
// ZakoAI_Type3E_Init_80140760: GCC 2.8.1 -O2 -G0 -fno-schedule-insns with gas.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Ground_HeightAt_800433D0
#define DECLARES_Zako_SetStateAnim_80056E70
#include "ctx.h"
#include "pad.h"
#include "zako.h"
#include "game.h"
#include "player.h"
#include "libgpu.h"
#include "vehicle.h"
#include "ottag.h"
#include "sound.h"
#include "camera.h"
#include "collision.h"
#include "debris.h"
#include "effect.h"
#include "roommodel.h"
#include "matrix.h"
#include "libgte.h"
#include "libc.h"

// Declared as returning s32 (the definition returns s16): the shipped code in this file needs it.
s32 Ground_HeightAt_800433D0(s32 x, s32 y, s32 z, struct GroundSlope *out);

// Declared as taking state and anim as s32 (the definition takes them as u8): the shipped code in this file needs it.
void Zako_SetStateAnim_80056E70(Zako *z, s32 state, s32 anim);

#define CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))

typedef struct {
    u8 active;
    u8 pad[0x23];
} Type4EClearLeavesEntry;

typedef struct {
    u8 active;                          // 0 = free slot
    u8 tick;                            // counts up each frame
    s16 limit;                          // leaf dies when y passes this
    SVECTOR pos;                        // position x, y, z
    SVECTOR vel;                        // velocity vx, vy, vz
    s16 rotX;                           // rotation (rot.vx in DrawLeaves)
    s16 rotY;                           // rotation (rot.vy in DrawLeaves)
    s16 rotZ;                           // rotation (rot.vz in DrawLeaves)
    s16 unk1A;
    s16 drx;                            // per-frame rot.vx step
    s16 dry;                            // per-frame rot.vy step
    s16 drz;                            // per-frame rot.vz step
    s16 unk22;
} Type4ESpawnLeafEntry;

typedef struct {
    u8 active;                          // 0 = free slot
    u8 tick;                            // counts up each frame
    s16 limit;                          // leaf dies when y passes this
    SVECTOR pos;                        // position x, y, z
    s16 vx;                             // x velocity
    s16 vy;                             // y velocity
    s16 vz;                             // z velocity
    s16 unk12;
    s16 rotX;                           // rotation (rot.vx in DrawLeaves)
    s16 rotY;                           // rotation (rot.vy in DrawLeaves)
    s16 rotZ;                           // rotation (rot.vz in DrawLeaves)
    s16 unk1A;
    s16 drx;                            // per-frame rot.vx step
    s16 dry;                            // per-frame rot.vy step
    s16 drz;                            // per-frame rot.vz step
    s16 unk22;
} Particle;

typedef struct {
    u8 active;
    u8 tick;
    s16 limit;
    s16 x, y, z;
    s16 pad0A;
    s16 vx;
    u16 vy;
    s16 vz;
    s16 pad12;
    SVECTOR rot;
    s16 drx, dry, drz;
    s16 pad22;
} Leaf;

typedef struct {
    s32 unk0;
    s32 otz;
    u32 sxy[4];
    MATRIX base;
    MATRIX out;
} Scratch;

typedef struct Unk8013E688 {
    u16 x;                              // CollisionShape x (low half)
    u16 unk2;
    u16 y;                              // CollisionShape y (low half)
    u16 unk6;
    u16 z;                              // CollisionShape z (low half)
} Unk8013E688;

// the two attach points at 0x74/0x78 (Zako attach0/attach1)
typedef struct AttachPoints {
    SVECTOR *p[2];
} AttachPoints;

typedef struct Pair {
    s16 x0;
    s16 pad0;
    s16 y0;
    s16 pad1;
    s16 x1;
    s16 pad2;
    s16 y1;
    s16 pad3;
} Pair;

typedef struct {
    s32 unk00;     // 0x00
    s32 unk04;                          // 0x04
    s32 unk08;                          // 0x08
    s32 unk0C;   // 0x0C
    s32 life;                           // frames left to draw, 0 = free
} Type52FindFreeBoltEntry;

typedef struct Type52SpawnBoltEntry {
    Bytes8 from;                         // bolt start point
    Bytes8 to;                           // bolt end point
    s32 life;                           // frames left to draw, 0 = free
} Type52SpawnBoltEntry;

typedef struct Sub {
    s16 x;                              // path point 0 x
    s16 unk2;
    s16 z;                              // path point 0 z
    s16 unk6;
    s16 x1;                             // path point 1 x
    s16 unkA;
    s16 z1;                             // path point 1 z
} Sub;

typedef struct Unk80140504 {
    char unk00[0x24];
    char pos[0x58];                     // starts at Zako.posX (+0x24); only its address is used, as the position the looping sound follows (Sound_AddLoopEntry posPtr); char[0x58] pads up to loopSE
    unsigned char loopSE;               // looping sound slot (Zako +0x7C)
} Unk80140504;

typedef struct Unk80140538 {
    s8 unk00[0x7C];
    s8 loopSE;                          // looping sound slot (Zako +0x7C)
} Unk80140538;

typedef struct HwBlk {
    u8 pad00[0xA]; // 0x00
    u16 y;                              // area box y (Room_AreaAt output +0xA); the box spans y - sizeY (top) to y (base)
    u8 pad0C[4]; // 0x0C
    u16 sizeY;                          // area box sizeY (Room_AreaAt output +0x10)
} HwBlk;

typedef struct SpadCam {
    char pad00[0x0A]; // 0x00
    u16 y;                              // area box y (Room_AreaAt output +0xA); the box spans y - sizeY (top) to y (base)
    char pad0C[0x04]; // 0x0C
    s16 sizeY;                          // area box sizeY (Room_AreaAt output +0x10)
} SpadCam;

void ZakoAI_Type50_SpawnLeafBurst_8013F354(Zako *z, Zako *body);
void ZakoAI_Type52_DrawBolts_8013FA20(void);

// ---- Zako type 0x11 -------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s16 D_80142670_type11DeathGlowScript[] = {
    30, 30840, 16191, 48, 2, 43, 37, 32, 20, 12, 39, 2, 35, 40, 60, 19, 32, 16, 8, 32, 32, 16, 2, 5, 2, 2, 2, 3,
    36, 3891, 3891, 12, 3, 24, 4177, 4300, 4177, 3, 4, 0,
};
s16 D_80142620[] = {
    30, 30840, 16191, 48, 2, 43, 37, 24, 24, 24, 39, 2, 35, 60, 80, 19, 32, 73, 8, -100, 24, 96, 2, 5, 2, 2, 2, 3,
    36, 3891, 3891, 12, 3, 24, 4177, 4300, 4177, 3, 4, 0,
};
s16 D_801425D0[] = {
    30, 30840, 16191, 48, 2, 43, 37, 24, 24, 24, 39, 2, 35, 60, 80, 19, 32, 16, 8, -100, 24, -120, 2, 5, 2, 2, 2,
    3, 36, 3891, 3891, 12, 3, 24, 4177, 4300, 4177, 3, 4, 0,
};
s16 *D_801426C0_effectSpawnParams[3] = { D_801425D0, D_80142620, D_80142670_type11DeathGlowScript };
u8 D_801426CC_type11DeathChunks[] = { 8, 1, 6, 18, 183, 60, 24, 0, 129, 0, 64, 64 };
Type4EClearLeavesEntry D_80142860_type4ELeaves[64];
SVECTOR D_801426D8_leafQuadVerts[] = { { -22, 0, -22, 0 }, { 22, 0, -22, 0 }, { -22, 0, 22, 0 } };
SVECTOR D_801426F0_leafQuadVert3 = { 22, 0, 22, 0 };
s32 D_80143160_type4EPartHits;
s32 D_80143164_type4EAttackSide;
s32 D_80143168_type4EHitCooldown;
#ifndef APE_NATIVE
extern s32 D_800EC2D8_playerMoveZ;
#endif
VECTOR D_80143170_type52Collider;
extern Type52FindFreeBoltEntry D_801431B0_type52Bolts[];
ChunkParams D_801426F8_type2EChunks[1] = { { 20, 63, 31, 220, 0x3AF8, 14, 1077936352 } };

s32 ZakoAI_Type11_SticksShaken_8013D000(void) {
    if ((D_800E53E0_pad.rightTravel >= 0x191) || (D_800E53E0_pad.leftTravel >= 0x191)) {
        return 1;
    }

    return 0;
}

s32 ZakoAI_Type11_SticksShakenHard_8013D040(void) {
    if ((D_800E53E0_pad.rightTravel >= 0x641) || (D_800E53E0_pad.leftTravel >= 0x641)) {
        return 1;
    }

    return 0;
}

// ---- Zako type 0x37 -------------------------------------------------------

void ZakoAI_Type37_SetAnim_8013D080(Zako *z, s16 animId) {
    Zako_SetStateAnim_80056E70(z, 2, animId);

    if (animId == 5) {
        z->height = -0xA0;
        z->radius = 0x78;
    } else if (animId == 1) {
        z->height = -0x14A;
        z->radius = 0xA0;
    }
}

// Reacts to status == 2 (SE 0xB9), contact kind 1, and monkeySignal monkey signals 1 (toggle) and 3 (random anim 3/4); always clears monkeySignal.
void ZakoAI_Type37_HandleSignals_8013D0EC(Zako *e) {
    s32 flags;
    s32 sel;
    u8 t;

    if ((u16)e->status == 2) {
        t = e->anim;
        if (t != 5) {
            if ((t == 0) || (t == 7)) {
                ZakoAI_Type37_SetAnim_8013D080(e, 7);
            } else {
                ZakoAI_Type37_SetAnim_8013D080(e, 5);
            }

            Obj_PlaySE_80055424(e, 0xB9);
            e->monkeySignal = 0;
            return;
        }
    }

    if ((e->state == ZAKO_T37_STATE_IDLE) && ((e->contact >> 28) == CONTACT_PLAYER)) {
        sel = (e->anim == 0) ? 6 : 3;
        ZakoAI_Type37_SetAnim_8013D080(e, sel);
        e->monkeySignal = 0;
        return;
    }

    switch (e->monkeySignal) {
    case ZAKO_SIGNAL_MONKEY_ENTER_NODE:
        flags = e->flags.w;
        if (!(flags & 1)) {
            e->flags.w = flags | 1;
            ZakoAI_Type37_SetAnim_8013D080(e, 1);
        } else {
            e->flags.w = flags & ~1;

            if ((e->anim - 2) < 2U) {
                ZakoAI_Type37_SetAnim_8013D080(e, 5);
            }
        }
        break;
    case ZAKO_SIGNAL_MONKEY_IN_PLACE:
        if ((e->anim - 3) >= 2U) {
            D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
            sel = ((s32) (((u32) (D_800AE9D2_rand2 >> 8) * 5) >> 7) < 5) ? 3 : 4;
            ZakoAI_Type37_SetAnim_8013D080(e, sel);
        }
        break;
    }

    e->monkeySignal = 0;
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type37_Init_8013D274(Zako *obj) {
    obj->height = -0x12C;
    // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
    obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
    obj->shadowSize = 0xA0;
    obj->height = -0x14A;
    obj->radius = 0xA0;
    obj->attack = 0;
    obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
    obj->flags.w &= ~1;

    if (obj->pathLen != 0) {
        Zako_FacePathPoint_8005868C(obj, 1);
    }

    obj->anim = 2;
    obj->animFrame = obj->animTable[2].start;
}

// ZAKO type 0x37 (D_800AF430_zakoHandlers[0x37]): animation-only enemy driven by hits (status 2), Spike's touch (contact kind 1), Spike leaving 0x400 of its home, and monkey signals in monkeySignal (Zako_SignalBySpawn_80052CC0).
void ZakoAI_Type37_Update_8013D300(Zako *z) {
    u8 animId;

    if (((z->flags.w >> 3) & 1) == 0) {
        ((void (*)(void))ZakoAI_Type37_Init_8013D274)();
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    ZakoAI_Type37_HandleSignals_8013D0EC(z);

    switch (z->state) {
    case ZAKO_T37_STATE_IDLE:
        if (z->anim == 0) {
            if (Player_WithinXZ_80057114(z->homeX, z->homeZ, 0x400) == 0) {
                ZakoAI_Type37_SetAnim_8013D080(z, 1);
            }
        }
        break;
    case ZAKO_T37_STATE_ANIM:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T37_STATE_IDLE;
            animId = z->anim;
            if (animId == 5 || animId == 7 || animId == 6) {
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
            } else {
                z->anim = 2;
                z->animFrame = z->animTable[2].start;
            }
        }
        break;
    }
}

// ---- Zako type 0x11 -------------------------------------------------------

void ZakoAI_Type11_AddHitSphere_8013D430(Zako *z, s32 back, s16 attack, s16 collFlags) {
    z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0xC8,
                                 z->posX - ((z->dir.vx * back) >> 12),
                                 z->posY,
                                 z->posZ - ((z->dir.vz * back) >> 12),
                                 attack, collFlags);
}

// declared int but has no return statement
int ZakoAI_Type11_CheckGrab_8013D4C8(Zako *z) {
    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T11_STATE_GRAB;
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
        Zako_DisableCollision_80051E54(z);
        z->turnLeft = 0;
    }
}

// declared s32 but has no return statement
s32 ZakoAI_Type11_UpdateHitSpheres_8013D520(Zako *obj) {
    if (!((obj->flags.w >> 11) & 1)) {
        switch (obj->state) {
        case ZAKO_T11_STATE_RELEASE:
            if (obj->animFrame == obj->animTable[obj->anim].start + 2) {
                ZakoAI_Type11_AddHitSphere_8013D430(obj, 0x32, 1, 0x203);
            }
            break;
        case ZAKO_T11_STATE_NEAR_HOME:
            ZakoAI_Type11_CheckGrab_8013D4C8(obj);

            if (Player_WithinXZ_80057114(obj->posX, obj->posZ, 0x400)) {
                ZakoAI_Type11_AddHitSphere_8013D430(obj, 0, 0xB01, 0x200);
            }
            break;
        case ZAKO_T11_STATE_SHRINK:
        case ZAKO_T11_STATE_AFTER_RELEASE:
        case ZAKO_T11_STATE_GONE:
        case ZAKO_T11_STATE_REGROW:
            break;
        default:
            ZakoAI_Type11_AddHitSphere_8013D430(obj, 0, 0xB01, 0x200);
            break;
        }
    }
}

void ZakoAI_Type11_StartDeath_8013D608(Zako *z) {
    z->state = ZAKO_T11_STATE_SHRINK;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    Zako_DisableCollision_80051E54(z);
    Obj_PlaySE_80055424(z, SE_ZAKO_TYPE11_DEATH);
    Obj_Countdown_800558AC(z, 0xC);
    z->turnLeft = 0;
}

s32 ZakoAI_Type11_SpawnDeathGlow_8013D660(Zako *obj, s32 chunks) {
    SVECTOR pos;
    s32 i;
    u16 r;

    for (i = 4; i != 0; i--) {
        r = (D_800AE9D0_rand1 * 5) + 1;
        D_800AE9D0_rand1 = r;
        pos.vx = obj->posX + (((r >> 8) - 0x80) / 2);
        pos.vy = obj->posY;
        r = (D_800AE9D0_rand1 * 5) + 1;
        D_800AE9D0_rand1 = r;
        pos.vz = obj->posZ + (((r >> 8) - 0x80) / 2);
        Effect_SpawnFrom_8006974C(0xCA, (Vec3s *)&pos, D_801426C0_effectSpawnParams, 0);
    }

    if (chunks != 0 && !(D_800EC410_game.frame & 1)) {
        pos.vx = obj->posX;
        pos.vy = obj->posY;
        pos.vz = obj->posZ;
        Effect_SpawnChunks_80070310(&pos, (ChunkParams *)D_801426CC_type11DeathChunks);
    }
}

void ZakoAI_Type11_ChaseNearHome_8013D790(Zako *this) {
    s32 dx;
    s32 dy;
    s32 dist;
    u16 frame;
    AnimRange *entry;
    s16 ret;
    u32 tmp;

    dx = this->homeX - D_800EC2A0_player.posX;
    dy = this->homeZ - D_800EC2A0_player.posZ;
    dist = (dx * dx) + (dy * dy);
    if (dist < (this->areaRadius * this->areaRadius)) {
        frame = this->animFrame + 3;
        entry = (AnimRange *) (this->anim * sizeof(AnimRange) + PTOI(u32, this->animTable));
        this->animFrame = frame;

        if (frame >= entry->end) {
            this->animFrame = entry->start;
            Obj_PlaySE_80055424(this, 0xBB);
        }

        Zako_MoveTowardPlayer_800555F8(this, 0x13);
        Zako_WalkOnGround_80056364(this, 0x40);
        return;
    }

    if (dist >= 0x641) {
        ret = Zako_AnimPhaseWave_80056030(this, 0x28, 2, 0);
        Zako_MoveToPoint_80055738(this, this->homeX, 0, this->homeZ, ret);
        Zako_WalkOnGround_80056364(this, 0x40);

        if (this->animFrame == (this->animTable + this->anim)->end - 1) {
            tmp = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = tmp;

            if (((tmp >> 8) & 0xF) == 0) {
                this->animFrame = (this->animTable + this->anim)->start;
            }
        }
    }
}

// ZAKO type 0x11 (D_800AF430_zakoHandlers[0x11]): grabs Spike on touch; shaking the sticks (Pad travel >= 0x191, then >= 0x641) breaks free and kills it (state 7 shrinks it on a 0xC countdown); state 9 then waits through one immediate step and four 0x3C countdowns before it regrows at home (state 10, countdown 0x19).
void ZakoAI_Type11_Update_8013D914(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        z->radius = 0x8C;
        z->shadowSize = 0xC8;
        z->height = 0x78;
        z->collFlags = -0x4000;
        z->size = 0x19;
        z->weight = 10;
        z->hitAnim = 7;
        z->drops = 1;
        z->flags.w &= ~0x800;
        z->anim = 0;
        z->animFrame = z->animTable[z->anim].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    ZakoAI_Type11_UpdateHitSpheres_8013D520(z);

    switch (z->state) {
    case ZAKO_T11_STATE_NEAR_HOME:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);
        ZakoAI_Type11_ChaseNearHome_8013D790(z);
        break;
    case ZAKO_T11_STATE_GRAB:
        if (z->animFrame == z->animTable[z->anim].start + 7) {
            Obj_PlaySE_80055424(z, 0x69);
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T11_STATE_HOLD;
            z->anim = 3;
            z->animFrame = z->animTable[z->anim].start;
            Obj_Countdown_800558AC(z, 0x3C);
        }
        break;
    case ZAKO_T11_STATE_HOLD:
        if ((s16)ZakoAI_Type11_SticksShaken_8013D000() != 0) {
            z->state = ZAKO_T11_STATE_STRUGGLE;
            Obj_PlaySE_80055424(z, SE_ZAKO_TYPE11_SHAKE);
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T11_STATE_GIVE_UP;
            z->anim = 3;
            z->animFrame = z->animTable[z->anim].start;
            Obj_Countdown_800558AC(z, 2);
        }
        break;
    case ZAKO_T11_STATE_STRUGGLE:
        if ((z->animFrame - z->animTable[z->anim].start) % 10 == 0) {
            Obj_PlaySE_80055424(z, SE_ZAKO_TYPE11_SHAKE);
        }

        if ((s16)ZakoAI_Type11_SticksShakenHard_8013D040() != 0) {
            z->state = ZAKO_T11_STATE_RELEASE;
            z->anim = 2;
            z->animFrame = z->animTable[z->anim].start;
            z->flags.w |= 0x800;
        } else if ((s16)ZakoAI_Type11_SticksShaken_8013D000() == 0) {
            z->state = ZAKO_T11_STATE_HOLD;
        }
        break;
    case ZAKO_T11_STATE_GIVE_UP:
        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T11_STATE_RELEASE;
            z->anim = 2;
            z->animFrame = z->animTable[z->anim].start;
        }
        break;
    case ZAKO_T11_STATE_RELEASE:
        if (z->animFrame >= z->animTable[z->anim].end) {
            if ((z->flags.w >> 11) & 1) {
                ZakoAI_Type11_StartDeath_8013D608(z);
                z->flags.w &= ~0x800;
            } else {
                Zako_EnableCollision_80051DEC(z);
                z->state = ZAKO_T11_STATE_AFTER_RELEASE;
                z->anim = 0;
                z->animFrame = z->animTable[z->anim].start;
                Obj_Countdown_800558AC(z, 0x1E);
            }
        }
        break;
    case ZAKO_T11_STATE_AFTER_RELEASE:
        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T11_STATE_NEAR_HOME;
        }
        break;
    case ZAKO_T11_STATE_SHRINK:
        z->heading = (z->heading + 0xB6) % 0x1000;
        z->dir.vx = rcos(z->heading);
        z->dir.vz = rsin(z->heading);

        if (z->countdown != 0) {
            z->countdown--;
            z->size = z->countdown * 2;

            if (z->countdown < 13) {
                z->shadowSize -= 10;
            }

            ZakoAI_Type11_SpawnDeathGlow_8013D660(z, z->countdown >= 6);
        } else {
            z->size = 0;
            z->state = ZAKO_T11_STATE_GONE;
            z->unk8F = 0;
        }
        break;
    case ZAKO_T11_STATE_GONE:
        if (z->shadowSize != 0) {
            z->shadowSize -= 10;
            Shadow_Draw_8001F624(&z->posX, Zako_GetGroundY_80056C78(z, 0, 0, 0), z->shadowSize, z->groundTilt);
        }

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (++z->unk8F == 5) {
                z->state = ZAKO_T11_STATE_REGROW;
                Obj_Countdown_800558AC(z, 0x19);
                z->posX = z->homeX;
                z->posY = z->homeY;
                z->posZ = z->homeZ;
            } else {
                Obj_Countdown_800558AC(z, 0x3C);
            }
        }
        break;
    case ZAKO_T11_STATE_REGROW:
        z->size = 0x19 - z->countdown;
        z->shadowSize = (0x19 - z->countdown) * 8;

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            Zako_EnableCollision_80051DEC(z);
            z->height = 0;
            z->size = 0x19;
            z->state = ZAKO_T11_STATE_NEAR_HOME;
        }
        break;
    }
}

// ---- Zako type 0x2D -------------------------------------------------------

void ZakoAI_Type2D_ApproachY_8013DE24(Zako *z, s16 targetY, s16 maxSpeed) {
    s32 diff;
    s32 magnitude;

    targetY -= z->posY;
    diff = targetY;
    magnitude = abs(diff);
    if (maxSpeed < magnitude) {
        z->velY = maxSpeed;

        if (diff <= 0) {
            z->velY = -maxSpeed;
        }
    } else {
        z->velY = targetY;
    }
}

// ZAKO type 0x2D (D_800AF430_zakoHandlers[0x2D]): follows a point that circles its home and eases to home height.
void ZakoAI_Type2D_Update_8013DE78(Zako *actor) {
    if (((actor->flags.w >> 3) & 1) == 0) {
        actor->shadowSize = 0x32;
        actor->turnSpeed = 0x5B;
        actor->attack = 2;
        actor->collFlags = COLLSHAPE_KNOCK_SLIDE | 3;
        actor->turnSpeed = 0x16;
        actor->radius = 0xDC;
        actor->height = 0xA0;
        Zako_InitOrbit_80055F3C(actor, 0x13);
        actor->anim = 0;
        actor->animFrame = actor->animTable[0].start;
        actor->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(actor, actor->radius);

    if (actor->state == ZAKO_T2D_STATE_SWIM) {
        Zako_OrbitHome_80055E8C(actor, 0x13);
        ZakoAI_Type2D_ApproachY_8013DE24(actor, actor->homeY, 0x1C);
        Obj_ApplyVelocity_80055510(actor);
    }
}

// ---- Zako type 0x4E -------------------------------------------------------

Type4EClearLeavesEntry *ZakoAI_Type4E_ClearLeaves_8013DF48(void)
{
    Type4EClearLeavesEntry *entry = D_80142860_type4ELeaves;
    s32 i;

    for (i = 0; i < 64; i++, entry++) {
        entry->active = 0;
    }

    return entry;
}

void ZakoAI_Type4E_SpawnLeaf_8013DF6C(SVECTOR *pos, SVECTOR *vel, s16 limit) {
    Type4ESpawnLeafEntry *e;
    s32 i;

    i = 0;
    e = ((Type4ESpawnLeafEntry *)&D_80142860_type4ELeaves);

    while (i < 64) {
        if (e->active == 0) {
            e->active = 1;
            e->pos = *pos;
            e->vel = *vel;
            e->tick = 0;
            e->limit = limit;
            e->rotX = 0;
            e->rotY = 0;
            e->rotZ = 0;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            e->drx = D_800AE9D0_rand1 >> 8;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            e->dry = D_800AE9D0_rand1 >> 8;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            e->drz = D_800AE9D0_rand1 >> 8;
            return;
        }

        i++;
        e++;
    }
}

void ZakoAI_Type4E_SpawnLeafBurst_8013E068(SVECTOR *pos, s16 limit) {
    Particle *p;
    s32 i;
    s32 count;
    s32 one;

    count = 20;
    i = 0;
    p = ((Particle *)&D_80142860_type4ELeaves);
    one = 1;

    for (; i < 0x40; i++, p++) {
        if (p->active == 0) {
            p->active = one;
            p->pos = *pos;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->vx = ((D_800AE9D0_rand1 >> 8) - 0x80) / 8;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->vy = (D_800AE9D0_rand1 >> 10) - 0x34;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->vz = ((D_800AE9D0_rand1 >> 8) - 0x80) / 8;
            p->tick = 0;
            p->limit = limit;
            p->rotX = 0;
            p->rotY = 0;
            p->rotZ = 0;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->drx = (D_800AE9D0_rand1 >> 8) + 0x40;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->dry = D_800AE9D0_rand1 >> 8;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            p->drz = (D_800AE9D0_rand1 >> 8) + 0x40;
            count--;
            if (count == 0) {
                return;
            }
        }
    }
}

// Frame hook: steps all 64 entries of D_80142860_type4ELeaves (0x24 bytes each: velocity, gravity +1 per frame held at 0xC, spin) without
// reading active, clears active once an entry's y passes its limit, and draws each entry still above its limit that is on screen as a POLY_FT4.
void ZakoAI_Type4E_DrawLeaves_8013E1E0(void) {
    MATRIX m;
    #ifdef APE_NATIVE
    Scratch *sp = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    Scratch *sp = (Scratch *)0x1F800000;
    #endif
    Leaf *p;
    PolyFT4Words *prim;
    u32 *ot;
    s32 i;
    s32 sy;
    s32 xy;

    prim = (PolyFT4Words *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    sp->base = D_800E7980_viewMatrix;

    for (i = 0, p = ((Leaf *)&D_80142860_type4ELeaves); i < 64; i++, p++) {
        p->tick++;
        p->x += p->vx;
        p->y += p->vy;
        p->z += p->vz;
        p->vy++;
        if (p->vy >= 0xC && p->vy < 0x10) {
            p->vy = 0xC;
        }

        if (p->y > p->limit) {
            p->active = 0;
            continue;
        }

        p->rot.vx = (p->rot.vx + p->drx) & 0xFFF;
        p->rot.vy = (p->rot.vy + p->dry) & 0xFFF;
        p->rot.vz = (p->rot.vz + p->drz) & 0xFFF;
        RotMatrixZYX(&p->rot, &m);
        m.t[0] = p->x;
        m.t[1] = p->y;
        m.t[2] = p->z;
        CompMatrix(&sp->base, &m, &sp->out);
        SetRotMatrix(&sp->out);
        SetTransMatrix(&sp->out);
        gte_ldv3c(D_801426D8_leafQuadVerts);
        gte_rtpt();
        gte_stsxy3c(&sp->sxy[0]);
        gte_stszotz(&sp->otz);

        if ((u32)(sp->otz - 1) >= 0xFFF) {
            continue;
        }

        xy = sp->sxy[0];
        if ((u32)((s16)xy + 0x20) >= 0x1C1) {
            continue;
        }

        sy = xy >> 16;
        if (sy < -0x20) {
            continue;
        }

        if (sy > 0x120) {
            continue;
        }

        gte_ldv0(&D_801426F0_leafQuadVert3);
        gte_rtps();
        gte_stsxy(&sp->sxy[3]);
        setlen(prim, 9);
        prim->c0 = 0x2D000000;
        prim->xy0 = sp->sxy[0];
        prim->xy1 = sp->sxy[1];
        prim->xy2 = sp->sxy[2];
        prim->xy3 = sp->sxy[3];
        prim->uv0 = 0x7DEDC0E0;
        prim->uv1 = 0x1BC0F7;
        prim->uv2 = 0xE7E0;
        prim->uv3 = 0xE7F7;
        addPrim(&ot[sp->otz], prim);
        prim++;
    }

    D_800EC410_game.prim = prim;
}

void ZakoAI_Type4E_Blow_8013E560(Zako *z) {
    Vec3s pos;
    s32 vx;
    s32 vz;

    if ((z->unkA8 != 0) || (Zako_SeesPlayer_800567D8(z, 0x5A, 0xB50, 0x400) != 0)) {
        vx = z->dir.vx;
        vz = z->dir.vz;
        pos.x = z->posX + ((vx * 15) >> 10);
        pos.y = z->posY - 0x2C6;
        pos.z = z->posZ + ((vz * 15) >> 10);

        if (D_800EC410_game.room == ROOM_JUNGLE4) {
            Effect_SpawnFrom_8006974C(0xC9, &pos, D_801426C0_effectSpawnParams, 0);
            Effect_SpawnFrom_8006974C(0xC9, &pos, D_801426C0_effectSpawnParams, 0);
        } else {
            Effect_SpawnFrom_8006974C(0xC8, &pos, D_801426C0_effectSpawnParams, 0);
            Effect_SpawnFrom_8006974C(0xC8, &pos, D_801426C0_effectSpawnParams, 0);
        }

        if (z->loopSE == -1) {
            z->loopSE = Sound_AddLoopEntry_8008850C(0x7065, 0x1000, &z->posX);
            z->unkA8 = 0x78;
        }
    }
}

void ZakoAI_Type4E_CheckHit_8013E688(Zako *z) {
    u16 pos[3];
    Unk8013E688 *shape;

    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        shape = (Unk8013E688 *)Collision_GetShape_800721D0((u16) z->contact & CONTACT_NODE_MASK);
        pos[0] = shape->x;
        pos[1] = shape->y;
        pos[2] = shape->z;
        Effect_Hit_8006B42C(PTOI(s32, pos));
        Obj_PlaySE_80055424(z, 0xB7);
        Zako_TakeDamage_800525C0(z, Collision_GetShape_800721D0((u16) z->contact & CONTACT_NODE_MASK));
        z->hitFlash = 0x14;

        if (z->life == 0) {
            z->state = ZAKO_T4E_STATE_DEFEATED;
            z->anim = 4;
            z->animFrame = z->animTable[4].start;
            Zako_SetTypeModel_80052058(z, 0x78);
            Obj_PlaySE_80055424(z, 0xB8);
        } else {
            Obj_PlaySE_80055424(z, 0xB6);
        }
    }
}

s32 ZakoAI_Type4E_CheckPartHit_8013E768(Zako *z) {
    s32 ret;

    ret = 0;

    switch (D_80143160_type4EPartHits) {
    case 1:
        z->state = ZAKO_T4E_STATE_PART_HIT;
        z->anim = 2;
        z->animFrame = z->animTable[2].start;
        Obj_PlaySE_80055424(z, 0xB6);
        ret = 1;
        break;
    case 2:
        z->state = ZAKO_T4E_STATE_PART_HIT;
        z->anim = 3;
        z->animFrame = z->animTable[3].start;
        Obj_PlaySE_80055424(z, 0xB6);
        ret = 1;
        break;
    }

    return ret;
}

void ZakoAI_Type4E_EnterBlowState_8013E7EC(Zako *z) {
    u16 r;

    z->state = ZAKO_T4E_STATE_BLOW;
    z->anim = 1;
    r = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = r;
    z->animFrame = z->animTable[1].start;
    Obj_Countdown_800558AC(z, (r >> 0xA) + 0x1E);
}

void ZakoAI_Type4E_EndHitReaction_8013E848(Zako *z) {
    if ((z->anim - 2) < 2U) {
        ZakoAI_Type4E_EnterBlowState_8013E7EC(z);
    } else {
        z->state = ZAKO_T4E_STATE_TRUNK_HITTABLE;
        z->anim = 9;
        z->animFrame = z->animTable[9].start;
        Obj_Countdown_800558AC(z, 0x3C);
    }

    D_80143160_type4EPartHits = 0;
}

// Spawns the two type-0x50 parts, sets attach points attach0/attach1 and registers the leaf draw hook.
void ZakoAI_Type4E_Init_8013E8A8(Zako *z) {
    z->shadowSize = 0x15E;
    z->radius = 0x12C;
    z->height = 0x30C;
    // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
    z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE;
    z->attack = 0;
    z->flags.w &= ~ZAKO_FLAG_HITTABLE;
    z->life = 0x24;
    z->flags.w &= ~0x8000;
    z->loopSE = -1;
    z->flags.w |= ZAKO_FLAG_HAS_ATTACH;
    z->attach0 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 0xA, 0x78));
    z->attach1 = PTOI(s32, Zako_AllocAttachPoint_80057160(z, 9, 0x6F));
    Zako_SpawnType_80056BE4(0x50, 0, z->slot);
    Zako_SpawnType_80056BE4(0x50, 0, z->slot);
    D_80143164_type4EAttackSide = 0;
    D_80143160_type4EPartHits = 0;
    D_80143168_type4EHitCooldown = 0;
    z->unkA8 = 0;

    if (z->pathLen != 0) {
        Zako_FacePathPoint_8005868C(z, 1);
    }

    z->state = ZAKO_T4E_STATE_DORMANT;
    z->anim = 4;
    z->animFrame = z->animTable[4].end - 1;
    Zako_SetTypeModel_80052058(z, 0x78);
    ZakoAI_Type4E_ClearLeaves_8013DF48();
    Zako_AddFrameHook_800575A8(ZakoAI_Type4E_DrawLeaves_8013E1E0);
}

// ZAKO type 0x4E (D_800AF430_zakoHandlers[0x4E]): enemy woken by a monkey signal (monkeySignal == 1); its blow pushes Spike (moveZ = unkA8, or moveX/moveZ = -unkA8/2 in room 9) while unkA8 counts down from 0x78 by 10, and it attacks with its two type-0x50 parts, flinching when a part is hit.
void ZakoAI_Type4E_Update_8013E9D8(Zako *z) {
    s32 d;

    if (((z->flags.w >> 3) & 1) == 0) {
        ZakoAI_Type4E_Init_8013E8A8(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    if (D_80143168_type4EHitCooldown != 0) {
        D_80143168_type4EHitCooldown--;
    }

    if (z->unkA8 != 0) {
        z->unkA8 -= 10;

        if (D_800EC410_game.room == ROOM_JUNGLE4) {
            D_800EC2A0_player.moveX = -z->unkA8 / 2;
            D_800EC2A0_player.moveZ = -z->unkA8 / 2 - 10;
        } else {
            D_800EC2D8_playerMoveZ = z->unkA8;
        }

        if (z->unkA8 == 0) {
            if (z->loopSE != -1) {
                Sound_FreeLoopSlot_800881F8(z->loopSE);
                z->loopSE = -1;
            }
        }
    }

    switch (z->state) {
    case ZAKO_T4E_STATE_DORMANT:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);

        if (z->monkeySignal == ZAKO_SIGNAL_MONKEY_ENTER_NODE) {
            z->state = ZAKO_T4E_STATE_WAKE;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Zako_SetTypeModel_80052058(z, 0x4E);
            z->monkeySignal = 0;
        }
        break;
    case ZAKO_T4E_STATE_WAKE:
        if (z->animTable[z->anim].end - 2 < z->animFrame) {
            z->state = ZAKO_T4E_STATE_PRE_BLOW;
            Obj_Countdown_800558AC(z, 10);
        }
        break;
    case ZAKO_T4E_STATE_PRE_BLOW:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type4E_EnterBlowState_8013E7EC(z);
        }
        break;
    case ZAKO_T4E_STATE_BLOW:
        ZakoAI_Type4E_Blow_8013E560(z);

        if (ZakoAI_Type4E_CheckPartHit_8013E768(z) == 0 && Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T4E_STATE_PART_ATTACK;
            z->anim = 5;
            z->animFrame = z->animTable[z->anim].start;
            D_80143164_type4EAttackSide = 0;
        }
        break;
    case ZAKO_T4E_STATE_PART_HIT:
        if ((z->anim == 2 || z->anim == 3) && D_80143160_type4EPartHits == 3) {
            z->animFrame += 3;
            if (z->animFrame >= z->animTable[z->anim].start + 0x1F) {
                if (z->anim == 2) {
                    z->anim = 8;
                    z->animFrame = z->animTable[z->anim].start;
                } else {
                    z->anim = 7;
                    z->animFrame = z->animTable[z->anim].start;
                }
            }
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            ZakoAI_Type4E_EndHitReaction_8013E848(z);
        }
        break;
    case ZAKO_T4E_STATE_TRUNK_HITTABLE:
        ZakoAI_Type4E_CheckHit_8013E688(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T4E_STATE_SWING;

            if (D_800EC410_game.frame & 1) {
                z->anim = 10;
                z->animFrame = z->animTable[z->anim].start;
                D_80143164_type4EAttackSide = 1;
            } else {
                z->anim = 11;
                z->animFrame = z->animTable[z->anim].start;
                D_80143164_type4EAttackSide = 0;
            }
        }
        break;
    case ZAKO_T4E_STATE_SWING:
        d = z->animFrame - z->animTable[z->anim].start;
        if (d == 0x1B) {
            Obj_PlaySE_80055424(z, 0x1A);
        } else if (d == 0x10 || d == 0x11) {
            ZakoAI_Type4E_Blow_8013E560(z);
        }

        if (ZakoAI_Type4E_CheckPartHit_8013E768(z) == 0 && z->animFrame >= z->animTable[z->anim].end) {
            ZakoAI_Type4E_EnterBlowState_8013E7EC(z);
        }
        break;
    case ZAKO_T4E_STATE_PART_ATTACK:
        ZakoAI_Type4E_Blow_8013E560(z);

        if (ZakoAI_Type4E_CheckPartHit_8013E768(z) == 0 && z->animFrame >= z->animTable[z->anim].end) {
            if (z->anim == 5) {
                z->anim = 6;
                z->animFrame = z->animTable[z->anim].start;
                D_80143164_type4EAttackSide = 1;
            } else {
                ZakoAI_Type4E_EnterBlowState_8013E7EC(z);
            }
        }
        break;
    case ZAKO_T4E_STATE_DEFEATED:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);
        z->status = 1;
        break;
    }
}

// ---- Zako type 0x50 -------------------------------------------------------

void ZakoAI_Type50_Slam_8013EEB8(Zako *obj) {
    Vec3s pos;
    s32 i;

    Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
    pos.x = obj->posX;
    pos.y = obj->posY;
    pos.z = obj->posZ;
    Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)D_800B1CB4_ringTemplates, 1, 4, 0);

    for (i = 0x14; i >= 0; i--) {
        pos.x = obj->posX + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) + 0xFF80);
        pos.y = obj->posY + ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 10);
        pos.z = obj->posZ + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) + 0xFF80);
        Effect_Spawn_80069918(0x16, &pos);
    }

    Obj_PlaySE_80055424(obj, 0x51);
}

void ZakoAI_Type50_Die_8013EFDC(s32 z) {
    Zako_SpawnHitEffect_800573C0((Zako *)z, 0, 0, 0);
    Zako_DropItems_8005218C((Zako *)z);
    Zako_Kill_80051EB8((Zako *)z, 1);
}

void ZakoAI_Type50_CheckHit_8013F020(Zako *obj) {
    SVECTOR pos;
    SVECTOR r;
    s32 i;
    u16 t;

    if ((obj->contact >> 28) == CONTACT_HIT_BY_ATTACK && D_80143168_type4EHitCooldown == 0) {
        if (obj->unk8F == 0) {
            D_80143160_type4EPartHits |= 1;
        } else {
            D_80143160_type4EPartHits |= 2;
        }

        obj->hitFlash = 0x14;
        D_80143168_type4EHitCooldown = 10;
        Obj_PlaySE_80055424(obj, 0xB7);
        Zako_DisableCollision_80051E54(obj);
        ZakoAI_Type50_SpawnLeafBurst_8013F354(obj, &D_800E6A20_zako[obj->parent]);
        memset(&r, 0, 8);
        r.vx = obj->posX;
        r.vy = obj->posY - 0x80;
        r.vz = obj->posZ;
        pos = r;
        Effect_Spawn_80069918(EFFECT_FLASH_YELLOW_2, &pos);

        for (i = 0; i < 3; i++) {
            t = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = t;
            r.vx = (t >> 4) & 0xFF0;
            t = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = t;
            r.vy = (t >> 4) & 0xFF0;
            t = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = t;
            r.vz = (t >> 4) & 0xFF0;
            Effect_SpawnRings_800702E4(&pos, (RingEffect *)D_800B1D08_ringTemplate1, 1, i, &r);
        }
    }
}

void ZakoAI_Type50_DropLeaf_8013F1F8(Zako *z, Zako *body) {
    SVECTOR pos;
    SVECTOR tmp;
    SVECTOR vel;

    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    if (((D_800AE9D0_rand1 >> 8) & 3) == 0) {
        memset(&tmp, 0, 8);
        tmp.vx = z->posX;
        tmp.vy = z->posY;
        tmp.vz = z->posZ;
        pos = tmp;
        memset(&vel, 0, 8);
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        vel.vx = ((D_800AE9D0_rand1 >> 8) & 0xF) - 7;
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        vel.vy = ((D_800AE9D0_rand1 >> 8) & 0x1F) - 0x10;
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        vel.vz = ((D_800AE9D0_rand1 >> 8) & 0xF) - 7;
        tmp = vel;
        ZakoAI_Type4E_SpawnLeaf_8013DF6C(&pos, &tmp, body->posY);
    }
}

void ZakoAI_Type50_SpawnLeafBurst_8013F354(Zako *z, Zako *body) {
    SVECTOR pos;
    SVECTOR tmp;

    memset(&tmp, 0, 8);
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    tmp.vx = (z->posX + (D_800AE9D0_rand1 >> 8)) - 0x80;
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    tmp.vy = (z->posY - (D_800AE9D0_rand1 >> 8)) - 0x40;
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    tmp.vz = (z->posZ + (D_800AE9D0_rand1 >> 8)) - 0x80;
    pos = tmp;
    ZakoAI_Type4E_SpawnLeafBurst_8013E068(&pos, body->posY);
}

void ZakoAI_Type50_Attack_8013F448(Zako *z, Zako *body, s32 from, s32 to) {
    s32 frame;
    SVECTOR pos;

    frame = body->animFrame - body->animTable[body->anim].start;

    if (D_80143164_type4EAttackSide == z->unk8F) {
        if (frame >= from && to >= frame) {
            pos.vx = z->posX;
            pos.vy = z->posY - 0x12C;
            pos.vz = z->posZ;
            Zako_AddHitSphereNear_80058240(z, z->radius + 0x64, pos.vx, pos.vy, pos.vz, 1, 0x203);
        }

        if (body->state == ZAKO_T4E_STATE_PART_ATTACK) {
            if (frame == 0x1B || frame == 0x2A || frame == 0x3B || frame == 0x4A) {
                ZakoAI_Type50_Slam_8013EEB8(z);
            }
        }

        ZakoAI_Type50_DropLeaf_8013F1F8(z, body);
    }
}

void ZakoAI_Type50_FollowParent_8013F56C(Zako *actor, Zako *parent)
{
    int side = actor->unk8F;
    SVECTOR *position = ((AttachPoints *)&parent->attach0)->p[side];
    int x = (parent->dir.vz * 95) >> 11;
    int z = -((parent->dir.vx * 95) >> 11);

    if (side) {
        actor->posX = position->vx - x;
        actor->posZ = position->vz - z;
    } else {
        actor->posX = position->vx + x;
        actor->posZ = position->vz + z;
    }

    actor->posY = position->vy + 300;
}

void ZakoAI_Type50_Init_8013F608(Zako *z) {
    Pair *p;
    s32 ang;

    z->shadowSize = 0x64;
    z->attack = 1;
    z->collFlags = -0x3DFD;
    z->radius = 0xE6;
    z->height = 0x258;
    z->drops = 7;
    z->size = 0;
    z->countdown = 0;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_HITTABLE;
    z->unk8F = D_800E7860_zakoGen.live;
    D_800E7860_zakoGen.live = D_800E7860_zakoGen.live + 1;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;

    if (z->pathLen != 0) {
        p = (Pair *)z->path;
        ang = Math_AngleXZ_80046360(p->x1 - p->x0, p->y1 - p->y0);
        z->heading = (ang + 0x1400) % 0x1000;
        z->dir.vx = rcos(z->heading);
        z->dir.vz = rsin(z->heading);
        z->dir.vy = 0;
    }

    Zako_DisableCollision_80051E54(z);
}

// ZAKO type 0x50: one of the two parts of type 0x4E (side unk8F), riding the parent's attach point and acting on the parent's state.
void ZakoAI_Type50_Update_8013F71C(Zako *z) {
    Zako *body;

    body = &D_800E6A20_zako[z->parent];

    if (!((z->flags.w >> 3) & 1)) {
        ZakoAI_Type50_Init_8013F608(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    ZakoAI_Type50_FollowParent_8013F56C(z, body);

    switch (body->state) {
    case ZAKO_T4E_STATE_WAKE:
        z->size = 10;
        break;
    case ZAKO_T4E_STATE_SWING:
        ZakoAI_Type50_Attack_8013F448(z, body, 0x1B, 0x23);
        ZakoAI_Type50_CheckHit_8013F020(z);
        break;
    case ZAKO_T4E_STATE_PART_ATTACK:
        ZakoAI_Type50_Attack_8013F448(z, body, 0x18, 0x50);
        ZakoAI_Type50_CheckHit_8013F020(z);
        break;
    case ZAKO_T4E_STATE_BLOW:
        Zako_EnableCollision_80051DEC(z);
        ZakoAI_Type50_CheckHit_8013F020(z);
        break;
    case ZAKO_T4E_STATE_PART_HIT:
        ZakoAI_Type50_CheckHit_8013F020(z);
        break;
    case ZAKO_T4E_STATE_DEFEATED:
        ZakoAI_Type50_Die_8013EFDC(PTOI(s32, z));
        break;
    }
}

// ---- Zako type 0x52 -------------------------------------------------------

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type52_UpdateCollider_8013F844(Zako *self) {
    s32 x;
    s32 z;

    x = self->dir.vx;
    z = self->dir.vz;
    D_80143170_type52Collider.vx = self->posX + ((x * 75) >> 9);
    D_80143170_type52Collider.vy = self->posY + 0x212;
    D_80143170_type52Collider.vz = self->posZ + ((z * 75) >> 9);
}

void ZakoAI_Type52_RegisterCollider_8013F8A4(s32 owner) {
    ((CollisionShape *)&D_80143170_type52Collider)->flags = -0x4000;
    ((CollisionShape *)&D_80143170_type52Collider)->radius = 0x258;
    ((CollisionShape *)&D_80143170_type52Collider)->attack = 0;
    ((CollisionShape *)&D_80143170_type52Collider)->height = 0x320;
    ((void (*)(void))ZakoAI_Type52_UpdateCollider_8013F844)();
    Collision_Set_80071EA4(4, ((CollisionShape *)&D_80143170_type52Collider), (CollisionOwner *)owner);
}

void ZakoAI_Type52_ClearBolts_8013F904(void) {
    s32 i;

    for (i = 11; i >= 0; i--) {
        D_801431B0_type52Bolts[i].life = 0;
    }

    Zako_AddFrameHook_800575A8(ZakoAI_Type52_DrawBolts_8013FA20);
}

s32 ZakoAI_Type52_FindFreeBolt_8013F948(void) {
    s32 i;

    for (i = 11; i >= 0; i--) {
        if (D_801431B0_type52Bolts[i].life == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type52_SpawnBolt_8013F984(Bytes8 *from, Bytes8 *to) {
    s32 idx;
    Type52SpawnBoltEntry *p;

    idx = ZakoAI_Type52_FindFreeBolt_8013F948();
    if (idx != -1) {
        p = &((Type52SpawnBoltEntry *)&D_801431B0_type52Bolts)[idx];
        p->from = *from;
        p->to = *to;
        p->life = 3;
    }
}

void ZakoAI_Type52_DrawBolts_8013FA20(void) {
    s32 i;
    Type52FindFreeBoltEntry *p;

    for (i = 11; i >= 0; i--) {
        p = &D_801431B0_type52Bolts[i];
        if (p->life != 0) {
            p->life = p->life - 1;
            Effect_DrawBolt_8006F2D4((SVECTOR *)p, (SVECTOR *)(((u8 *)p + offsetof(Type52FindFreeBoltEntry, unk08))), D_800EC410_game.frame);
        }
    }
}

void ZakoAI_Type52_MuzzlePos_8013FA90(Zako *self, Vec3s *out) {
    out->x = self->posX + ((self->dir.vx * 195) >> 9);
    out->y = self->posY - 100;
    out->z = self->posZ + ((self->dir.vz * 195) >> 9);
}

void ZakoAI_Type52_Zap_8013FAF4(Zako *obj, SVECTOR *pos) {
    SVECTOR v;
    s32 i;
    s32 scale;
    u16 t;

    if (D_800EC410_game.frame % 5 == 0 || (t = D_800AE9D0_rand1 * 5 + 1, D_800AE9D0_rand1 = t, ((t >> 8) & 3) == 0)) {
        Obj_PlaySE_80055424(obj, 0x5B);
    }

    if (!(obj->flags.w & 1) && D_800EC410_game.frame % 3 == 0) {
        v.vx = D_800EC2A0_player.posX;
        v.vy = D_800EC2A0_player.posY;
        v.vz = D_800EC2A0_player.posZ;
        ZakoAI_Type52_SpawnBolt_8013F984((Bytes8 *)pos, (Bytes8 *)&v);
    }

    for (i = 8; i > 0; i--) {
        t = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = t;
        v.vx = (t >> 8) - 0x80;
        t = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = t;
        v.vy = (t >> 8) - 0x80;
        t = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = t;
        v.vz = (t >> 8) - 0x80;
        VectorNormalSS(&v, &v);
        t = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = t;
        scale = ((t >> 8) << 10) / 255;
        v.vx = pos->vx + ((v.vx * scale) >> 12);
        v.vy = pos->vy + ((v.vy * scale) >> 12);
        v.vz = pos->vz + ((v.vz * scale) >> 12);
        ZakoAI_Type52_SpawnBolt_8013F984((Bytes8 *)pos, (Bytes8 *)&v);
    }

    if (!(obj->flags.w & 1)) {
        if (Zako_PopHitResult_8005830C(obj, 0) == CONTACT_ATTACK_LANDED) {
            obj->flags.w |= 1;
            Obj_Countdown_800558AC(obj, 0x1E);
        } else {
            // class 0x100 stays a number: the zap hurts Spike only while he swims, where Player_HandleContact_80067028
            // reads it as the swim hurt, the same as class 0x200 (from the code)
            obj->hit[0] = Zako_AddHitSphereNear_80058240(obj, 0x400, pos->vx, pos->vy, pos->vz, 0x401, 0x103);
        }
    }
}

void ZakoAI_Type52_SwitchAnimAtEnd_8013FD9C(Zako *actor, int animation)
{
    if (actor->anim != animation &&
        actor->animFrame == actor->animTable[actor->anim].end) {
        actor->anim = animation;
        actor->animFrame = actor->animTable[actor->anim].start;
    }
}

void ZakoAI_Type52_CheckPlayerInArea_8013FDF0(Zako *z) {
    if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->searchRadius) != 0) {
        z->state = ZAKO_T52_STATE_CHARGE;
        z->unkA8 = 0x280;
        z->flags.w = z->flags.w & 0xFFFEFFFF;
    }
}

void ZakoAI_Type52_StopZap_8013FE4C(Zako *self) {
    Zako_SetTypeModel_80052058(self, 0x52);
    self->state = ZAKO_T52_STATE_ZAP_END;
    self->anim = 3;
    self->animFrame = self->animTable[3].start;
}

void ZakoAI_Type52_ZapIfPlayerNear_8013FE94(Zako *self) {
    SVECTOR muzzle;

    ZakoAI_Type52_MuzzlePos_8013FA90(self, (Vec3s *)&muzzle);

    if (Player_WithinXZ_80057114(muzzle.vx, muzzle.vz, 0x400) != 0) {
        ZakoAI_Type52_Zap_8013FAF4(self, &muzzle);

        if (D_800EC410_game.frame & 1) {
            Zako_SetTypeModel_80052058(self, 0x52);
        } else {
            Zako_SetTypeModel_80052058(self, 0x8A);
        }
    } else {
        ZakoAI_Type52_StopZap_8013FE4C(self);
    }
}

void ZakoAI_Type52_TurnToPlayer_8013FF1C(Zako *self) {
    s32 angle;
    s32 rem;
    s32 diff;

    Obj_TurnToward_8005687C(self, (D_800EC2A0_player.posX - self->posX),
                  (D_800EC2A0_player.posZ - self->posZ), 0, self->turnSpeed);

    if (self->turnLeft != 0) {
        angle = (self->heading + self->turnStep) + 0x1000;
        rem = angle % 0x1000;
        diff = self->orbitAngle - rem;
        if (diff >= 0 ? diff >= 0x2AB : (rem - self->orbitAngle) >= 0x2AB) {
            self->turnLeft = 0;
        }
    }

    if (Player_WithinXZ_80057114(self->homeX, self->homeZ, self->searchRadius) == 0) {
        self->state = ZAKO_T52_STATE_RETURN;

        if (self->anim != 0) {
            self->anim = 3;
            self->animFrame = self->animTable[3].start;
        }

        self->turnSpeed = 0x16;
        Zako_SetTypeModel_80052058(self, 0x52);
    }
}

s32 ZakoAI_Type52_PastPathPoint1_80140044(Zako *self) {
    Sub *pt;
    s16 x;
    s16 y;
    s32 dx;
    s32 dy;
    s32 ex;
    s32 ey;

    pt = (Sub *)self->path;
    x = pt->x;
    dx = x - self->posX;
    y = pt->z;
    dy = y - self->posZ;
    ex = x - pt->x1;
    ey = y - pt->z1;
    return ((dx * dx) + (dy * dy)) > ((ex * ex) + (ey * ey));
}

void ZakoAI_Type52_Charge_801400B0(Zako *e) {
    if (Zako_StepSpeedRamp_80056DE4(e, 0x50, 0, -10) != 0 || ZakoAI_Type52_PastPathPoint1_80140044(e) != 0) {
        e->state = ZAKO_T52_STATE_TURN_TO_SPIKE;
        e->orbitAngle = e->heading;
        return;
    }

    e->velX = (e->dir.vx * (e->unkA8 >> 3)) >> 12;
    e->velZ = (e->dir.vz * (e->unkA8 >> 3)) >> 12;
    Obj_ApplyVelocity_80055510(e);
}

void ZakoAI_Type52_ReturnToStart_80140150(Zako *self) {
    SVECTOR delta;
    SVECTOR *target;
    s16 dx;
    s16 dz;

    target = (SVECTOR *)self->path;
    dx = target->vx - self->posX;
    delta.vx = dx;
    delta.vy = 0;
    dz = target->vz - self->posZ;
    delta.vz = dz;
    // dz * 2, not dz * dz: that is what the matched code computes
    if (dz * 2 + dx * dx < 0x190) {
        self->pathIdx = 1;
        self->flags.w &= ~ZAKO_FLAG_PATH_BACK;
        self->posX = target->vx;
        self->posZ = target->vz;
        self->state = ZAKO_T52_STATE_WAIT;
    } else {
        Zako_SetMoveDir_80055544(self, (s16 *)&delta, 0x14, 0x800);
        Obj_ApplyVelocity_80055510(self);
    }
}

void ZakoAI_Type52_Init_80140214(Zako *self) {
    self->shadowSize = 0x12C;
    self->turnSpeed = 0x16;
    self->size = 0x1B;
    self->attack = 0x400;
    // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
    self->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
    self->height = 0x12C;
    self->radius = 0x10E;
    self->flags.w |= 0x10000;
    self->unkA8 = 0;
    self->flags.w |= ZAKO_FLAG_WIDE_CULL;
    self->unk8F = 0;
    self->flags.w &= ~ZAKO_FLAG_PATH_BACK;
    self->pathIdx = 1;

    if (self->pathLen != 0) {
        Zako_WarpToPathPoint_80058658(PTOI(int, self), 0);
        Zako_FacePathPoint_8005868C(self, 1);
    }

    ZakoAI_Type52_ClearBolts_8013F904();
    self->state = ZAKO_T52_STATE_WAIT;
    self->anim = 0;
    self->animFrame = self->animTable[0].start;
    ZakoAI_Type52_RegisterCollider_8013F8A4(PTOI(s32, self));
}

// ZAKO type 0x52 (level 4 / 0x21): once Spike is within searchRadius of home it runs Charge along its facing (Init faces path
// point 1) until its speed ramps to 0 or it passes path point 1, then turns to Spike; when he is within 0x400 of its muzzle it
// winds up (state 4), then calls Zap (D_801431B0_type52Bolts, 12 x 0x14) each frame he stays in range, stopping 0x1E frames after
// its hit sphere connects; it returns to path point 0 when he leaves its search area. Seen in the running game: Zap draws
// blue-white lightning bolts from it to Spike and hurts him. Message 22 (PAL .bin
// 0x2A2B6A / 0x2A2BAD) warns of a strange fish in the river that shocks Spike if he is swimming; it is room 0x08's letter,
// and type 0x52 is that fish: it zaps and hurts Spike while he swims, but its zaps do not hurt him in the boat (the code
// has no swim test; the boat state stops the damage) (seen in game). Room 0x08's .ZED: 52 8A 11 32 32 32 (0x8A is a generator
// entry: zakoHandlers[0x8A] = Zako_Generator1_8005795C).
void ZakoAI_Type52_Update_801402E8(Zako *obj) {
    SVECTOR v;

    if (!((obj->flags.w >> 3) & 1)) {
        ZakoAI_Type52_Init_80140214(obj);
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);
    ZakoAI_Type52_UpdateCollider_8013F844(obj);

    switch (obj->state) {
    case ZAKO_T52_STATE_WAIT:
        ZakoAI_Type52_CheckPlayerInArea_8013FDF0(obj);
        break;
    case ZAKO_T52_STATE_CHARGE:
        ZakoAI_Type52_Charge_801400B0(obj);
        break;
    case ZAKO_T52_STATE_TURN_TO_SPIKE:
        ZakoAI_Type52_TurnToPlayer_8013FF1C(obj);

        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            ZakoAI_Type52_MuzzlePos_8013FA90(obj, (Vec3s *)&v);

            if (Player_WithinXZ_80057114(v.vx, v.vz, 0x400) != 0) {
                obj->state = ZAKO_T52_STATE_ZAP_WINDUP;
                obj->anim = 2;
                obj->animFrame = obj->animTable[2].start;
                obj->turnSpeed = 5;
                obj->flags.w &= ~1;
            }
        }
        break;
    case ZAKO_T52_STATE_ZAP_WINDUP:
        ZakoAI_Type52_TurnToPlayer_8013FF1C(obj);

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T52_STATE_ZAP;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
        }
        break;
    case ZAKO_T52_STATE_ZAP:
        ZakoAI_Type52_ZapIfPlayerNear_8013FE94(obj);
        ZakoAI_Type52_TurnToPlayer_8013FF1C(obj);

        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            if (obj->flags.w & 1) {
                ZakoAI_Type52_StopZap_8013FE4C(obj);
            }
        }
        break;
    case ZAKO_T52_STATE_ZAP_END:
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T52_STATE_TURN_TO_SPIKE;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
            Obj_Countdown_800558AC(obj, 0x3C);
        }
        break;
    case ZAKO_T52_STATE_RETURN:
        ZakoAI_Type52_SwitchAnimAtEnd_8013FD9C(obj, 0);
        ZakoAI_Type52_ReturnToStart_80140150(obj);
        ZakoAI_Type52_CheckPlayerInArea_8013FDF0(obj);
        break;
    }
}

// ---- Zako type 0x3E -------------------------------------------------------

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type3E_StartLoopSE_80140504(Unk80140504 *z) {
    z->loopSE = Sound_AddLoopEntry_8008850C(0x70B4, 0x1000, &z->pos);
}

// Called through a cast where the bytes need it: calls that pass no arguments; unprototyped calls (no argument
// conversions).
void ZakoAI_Type3E_StopLoopSE_80140538(Unk80140538 *z) {
    Sound_FreeLoopSlot_800881F8(z->loopSE);
}

void ZakoAI_Type3E_Die_8014055C(s32 z) {
    ((int (*)())ZakoAI_Type3E_StopLoopSE_80140538)();
    Zako_SpawnHitEffect_800573C0((Zako *)z, 0, 0, 0);
    Obj_PlaySE_80055424((void *)z, 0x5F);
    Zako_Kill_80051EB8((Zako *)z, 1);
}

void ZakoAI_Type3E_CheckHit_801405AC(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        ((void (*)(void))ZakoAI_Type3E_StopLoopSE_80140538)();
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
    }
}

void ZakoAI_Type3E_SetVelY_801405F8(Zako *z, s32 vy, s32 maxSpeed) {
    s32 clamped;

    Zako_StepOrbitAngle_80055A08(z, 0x3C);

    if (maxSpeed < abs(vy)) {
        clamped = maxSpeed;

        if (vy <= 0) {
            clamped = -clamped;
        }

        vy = clamped;
    }

    z->velY = vy + ((rsin(z->orbitAngle) * 0x1E) >> 0xC);
}

void ZakoAI_Type3E_ChasePlayer_80140684(Zako *z) {
    s32 y;
    Zako_ChasePlayer_80055C20(z, 0x12);
    y = z->posY + 0x100;
    ZakoAI_Type3E_SetVelY_801405F8(z, (D_800EC2C8_playerPosY - y) >> 3, 0x32);
    Obj_ApplyVelocity_80055510(z);
}

void ZakoAI_Type3E_ReturnHome_801406D8(Zako *e) {
    Obj_TurnToward_8005687C(e, (e->homeX - e->posX), (e->homeZ - e->posZ), 0, e->turnSpeed);
    Zako_SetForwardVel_80056220(e, 0x12);
    ZakoAI_Type3E_SetVelY_801405F8(e, (e->homeY - e->posY) >> 2, 0x14);
    Obj_ApplyVelocity_80055510(e);
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type3E_Init_80140760(Zako *obj) {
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
    ((void (*)(void))ZakoAI_Type3E_StartLoopSE_80140504)();
    Zako_InitOrbit_80055F3C(obj, n);
    obj->anim = 0;
    obj->animFrame = obj->animTable[0].start;
}

// ZAKO type 0x3E (level 4): flier with a loop SE that circles home and swoops at Spike when he is below it (homeY < Spike's y; y grows down).
void ZakoAI_Type3E_Update_801407F8(Zako *z) {
    s32 dy;
    u16 r;

    if (!((z->flags.w >> 3) & 1)) {
        ((void (*)(void))ZakoAI_Type3E_Init_80140760)();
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
            r = (D_800AE9D2_rand2 * 5) + 1;
            D_800AE9D2_rand2 = r;
            Obj_Countdown_800558AC(z, ((((u32) r >> 8) * 5) >> 6) + 0x28);
        }
        break;
    case ZAKO_T3E_STATE_CHASE:
        ZakoAI_Type3E_ChasePlayer_80140684(z);

        if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
            ZakoAI_Type3E_Die_8014055C(PTOI(s32, z));
            return;
        }

        z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x32, z->posX, z->posY,
                                    z->posZ, z->attack, z->collFlags);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T3E_STATE_RETURN;
        }
        break;
    case ZAKO_T3E_STATE_RETURN:
        ZakoAI_Type3E_ReturnHome_801406D8(z);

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

    ZakoAI_Type3E_CheckHit_801405AC(z);
}

// ---- Zako type 0x2E -------------------------------------------------------

// Update calls this with z alone, so divisor is whatever a1 holds at the call
// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type2E_SpawnTrail_80140A70(Zako *z, s32 divisor) {
    SVECTOR pos;
    s32 dx;
    s32 dz;

    dx = ((z->dir.vx * 25) >> 9) / divisor;
    dz = ((z->dir.vz * 25) >> 9) / divisor;

    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    pos.vx = z->posX - dx + (((D_800AE9D0_rand1 >> 8) - 0x80) / 2);
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    pos.vy = z->posY - (D_800AE9D0_rand1 >> 8);
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    pos.vz = z->posZ - dz + (((D_800AE9D0_rand1 >> 8) - 0x80) / 2);
    Effect_Spawn_80069918(EFFECT_PUFF, &pos);
}

// ZAKO type 0x2E (D_800AF430_zakoHandlers[0x2E]): runs along its path with a big hit sphere and a trail, and bursts at the end of the path.
void ZakoAI_Type2E_Update_80140BC8(Zako *obj) {
    SVECTOR b;
    SVECTOR a;
    s32 i;

    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 0x190;
        obj->turnSpeed = 0x5B;
        obj->height = 0x320;
        obj->radius = 1;
        obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
        obj->attack = 1;
        obj->velZ = 0;
        obj->velY = 0;
        obj->velX = 0;
        obj->orbitAngle = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->pathIdx = 1;
        obj->flags.w &= ~ZAKO_FLAG_PATH_BACK;
        Zako_WarpToPathPoint_80058658(PTOI(int, obj), 0);
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    switch (obj->state) {
    case ZAKO_T2E_STATE_DESCEND:
        if (obj->pathIdx == 2) {
            obj->loopSE = Sound_AddLoopEntry_8008850C(0x707C, 0x1000, &obj->posX);
            obj->state = ZAKO_T2E_STATE_ROLL;
        }
    case ZAKO_T2E_STATE_ROLL:
        Zako_FollowPath_800585F0(obj, 0x3C, 0, 1);

        if (obj->pathIdx >= 2 && obj->anim == 0 && obj->animFrame == obj->animTable[obj->anim].end) {
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
        }

        if (obj->pathIdx == 0) {
            obj->state = ZAKO_T2E_STATE_BURST;
            break;
        }

        Obj_ApplyVelocity_80055510(obj);
        Zako_AddHitSphereNear_80058240(obj, 0x190, obj->posX, obj->posY - 0x190, obj->posZ, 0xA01, 0x200);

        if (!((obj->flags.w >> 2) & 1)) {
            ((void (*)(Zako *))ZakoAI_Type2E_SpawnTrail_80140A70)(obj);
        }
        break;
    case ZAKO_T2E_STATE_BURST:
        memset(&a, 0, 8);
        a.vx = obj->posX;
        a.vy = obj->posY;
        a.vz = obj->posZ;
        b = a;
        Effect_SpawnChunks_80070310(&b, D_801426F8_type2EChunks);
        b.vy -= 0x80;

        for (i = 0; i < 9; i++) {
            Effect_Spawn_80069918(EFFECT_PUFF_LARGE, &b);
        }

        Sound_FreeLoopSlot_800881F8(obj->loopSE);
        Obj_PlaySE_80055424(obj, 0x4D);
        D_800E7860_zakoGen.live--;
        Zako_Kill_80051EB8(obj, 0);
        break;
    }
}

// ---- Zako type 0x19 -------------------------------------------------------

void ZakoAI_Type19_StartLoopSE_80140E9C(Zako *z) {
    if (z->loopSE == -1) {
        z->loopSE = Sound_AddLoopEntry_8008850C(0x705D, 0x1000, &z->posX);
    }
}

void ZakoAI_Type19_StopLoopSE_80140EDC(Zako *z) {
    s8 slot;

    slot = z->loopSE;
    if (slot != -1) {
        Sound_FreeLoopSlot_800881F8(slot);
    }

    z->loopSE = -1;
}

void ZakoAI_Type19_StartLightColumn_80140F20(Zako *z) {
    SVECTOR pos;
    SVECTOR v;

    memset(&v, 0, 8);
    v.vx = z->posX;
    v.vy = z->posY;
    v.vz = z->posZ;
    pos = v;
    Effect_StartLightColumn_8006B37C((Bytes8 *)&pos);
}

// ZAKO type 0x19 (level 4): collision off until a monkey signal (monkeySignal == 1); then plays anim 1 (SE 0x5C), starts a light column and loop SE 0x705D, holds while scaleX counts down from 0x12C (300), then retracts (SE 0x5E) and goes back to model 0x19 with collision off.
void ZakoAI_Type19_Update_80140F9C(Zako *p) {
    s32 state;

    if (!((p->flags.w >> 3) & 1)) {
        p->radius = 0xFA;
        p->height = 0x200;
        p->loopSE = -1;
        p->state = ZAKO_T19_STATE_IDLE;
        p->shadowSize = 0;
        p->anim = 0;
        p->flags.w = p->flags.w & ~ZAKO_FLAG_HITTABLE;
        p->animFrame = p->animTable[0].start;
        Zako_DisableCollision_80051E54(p);
        Zako_SetTypeModel_80052058(p, 0x84);
        p->scaleX = 0;
        p->flags.w = p->flags.w | ZAKO_FLAG_INIT;
    }

    if (p->monkeySignal == ZAKO_SIGNAL_MONKEY_ENTER_NODE) {
        p->state = ZAKO_T19_STATE_OPENING;
        p->anim = 1;
        p->animFrame = p->animTable[1].start;
        Zako_EnableCollision_80051DEC(p);
        Zako_SetTypeModel_80052058(p, 0x84);
        Obj_PlaySE_80055424(p, 0x5C);
    }

    p->monkeySignal = 0;
    Zako_EmptyStub_80058154(p, p->radius);
    state = p->state;
    switch (state) {
    case ZAKO_T19_STATE_IDLE:
        break;
    case ZAKO_T19_STATE_OPENING:
        if (p->animFrame >= p->animTable[p->anim].end) {
            p->state = ZAKO_T19_STATE_LIGHT;
            p->anim = state;
            p->animFrame = p->animTable[2].start;
            p->scaleX = 0x12C;
            ZakoAI_Type19_StartLoopSE_80140E9C(p);
            ZakoAI_Type19_StartLightColumn_80140F20(p);
        }
        break;
    case ZAKO_T19_STATE_LIGHT:
        if (p->scaleX != 0) {
            p->scaleX = p->scaleX - 1;
        } else {
            p->state = ZAKO_T19_STATE_CLOSING;
            p->anim = state;
            p->animFrame = p->animTable[3].start;
            ZakoAI_Type19_StopLoopSE_80140EDC(p);
            Obj_PlaySE_80055424(p, 0x5E);
        }
        break;
    case ZAKO_T19_STATE_CLOSING:
        if (p->animFrame >= p->animTable[p->anim].end) {
            p->state = ZAKO_T19_STATE_IDLE;
            p->anim = 0;
            p->animFrame = p->animTable[0].start;
            Zako_SetTypeModel_80052058(p, 0x19);
            Zako_DisableCollision_80051E54(p);
        }
        break;
    }
}

// ---- Zako type 0x32 -------------------------------------------------------

// ZAKO type 0x32 (level 4 / 33): circles home; when Spike is inside its box (0x15E) and its search range it speeds up once (unkA8 up to 0xA0, orbit step (unkA8 >> 3) + 4) and slows back to 0, then waits for him again.
void ZakoAI_Type32_Update_801411B8(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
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
    Zako_OrbitPoint_80056258(z, z->homeX, z->homeZ, z->areaRadius,
                  (((u16) z->unkA8 << 16) >> 19) + 4);

    switch (z->state) {
    case ZAKO_T32_STATE_CIRCLE:
        if (Zako_IsSpikeInBoxXYZ_80057014(z, 0x15E) != 0) {
            z->state = ZAKO_T32_STATE_DART;
        }
        break;
    case ZAKO_T32_STATE_DART:
        if (Zako_StepSpeedRamp_80056DE4(z, 0x14, 0x50, -6) != 0) {
            z->unkA8 = 0;
            z->state = ZAKO_T32_STATE_CIRCLE;
        }
        break;
    }
}

// ---- Zako type 0x02 -------------------------------------------------------

void ZakoAI_Type02_StartLeap_801412C4(Zako *z) {
    s32 dx;
    s32 dz;
    s32 speed;

    z->velY = -0x62;
    z->state = ZAKO_T02_STATE_LEAP;

    if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->areaRadius) != 0) {
        dx = D_800EC2A0_player.posX - z->posX;
        dz = D_800EC2A0_player.posZ - z->posZ;
    } else {
        dx = z->homeX - z->posX;
        dz = z->homeZ - z->posZ;
    }

    // the Vec_Length result is discarded; the velocity below uses the current dir
    if (((dx < 0 ? -dx : dx) >= 0x14) || ((dz < 0 ? -dz : dz) >= 0x14)) {
        Vec_Length_80046638(dx, 0, dz);
    }

    speed = 0xA;
    z->turnLeft = 0;
    z->unk8F = 0;
    z->velX = (z->dir.vx * speed) >> 0xC;
    z->velZ = (z->dir.vz * speed) >> 0xC;
}

void ZakoAI_Type02_PlaySENear_801413AC(Zako *z, s32 se) {
    if (Player_WithinXZ_80057114(z->posX, z->posZ, 0x400) != 0) {
        Obj_PlaySE_80055424(z, se);
    }
}

void ZakoAI_Type02_SnoutPuff_801413F8(Zako *z) {
    s16 dirX;
    s16 dirZ;
    s32 fwdX;
    s32 fwdZ;
    s32 sideX;
    s32 sideZ;
    u16 base;
    u16 frame;

    dirX = z->dir.vx;
    dirZ = z->dir.vz;
    fwdX = (dirX * 0x7D) >> 0xC;
    fwdZ = (dirZ * 0x7D) >> 0xC;
    sideX = ((-dirZ) * 0x19) >> 0xC;
    sideZ = (dirX * 0x19) >> 0xC;
    base = z->animTable[z->anim].start;
    frame = z->animFrame;
    if ((frame != base + 0xA) && (frame != base + 0x11)) {
        return;
    }

    Zako_SpawnEffect_80057524(z, EFFECT_PUFF_SMALL, fwdX + sideX, 0x64, fwdZ + sideZ);
    Zako_SpawnEffect_80057524(z, EFFECT_PUFF_SMALL, fwdX - sideX, 0x64, fwdZ - sideZ);
    ZakoAI_Type02_PlaySENear_801413AC(z, 0xBA);
}

void ZakoAI_Type02_FacePlayerOrHome_80141504(Zako *z) {
    if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->areaRadius) != 0) {
        Zako_TurnToPlayer_8005698C(z);
        return;
    }

    Obj_TurnToward_8005687C(z, (z->homeX - z->posX), (z->homeZ - z->posZ), 0, z->turnSpeed);
}

// ZAKO type 2 (D_800AF430_zakoHandlers[2]): hopper that faces Spike while he is within areaRadius of its home (else turns toward home) and leaps forward along its facing.
void ZakoAI_Type02_Update_80141588(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 100;
        obj->turnSpeed = 0x5B;
        obj->hitAnim = 1;
        obj->radius = 0x5A;
        obj->height = 0xA0;
        obj->size = 5;
        obj->drops = 1;
        obj->state = ZAKO_T02_STATE_IDLE;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->animFrame = obj->animTable[obj->anim].start + (obj->slot * 17) % (obj->animTable[obj->anim].end - obj->animTable[obj->anim].start);
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    switch (obj->state) {
    case ZAKO_T02_STATE_IDLE:
        ZakoAI_Type02_SnoutPuff_801413F8(obj);
        ZakoAI_Type02_FacePlayerOrHome_80141504(obj);

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T02_STATE_LEAP_START;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
        }
        break;
    case ZAKO_T02_STATE_LEAP_START:
        ZakoAI_Type02_FacePlayerOrHome_80141504(obj);

        if (obj->animFrame >= obj->animTable[obj->anim].start + 7) {
            ZakoAI_Type02_StartLeap_801412C4(obj);
        }
        break;
    case ZAKO_T02_STATE_LEAP:
        if (++obj->unk8F == 2) {
            ZakoAI_Type02_PlaySENear_801413AC(obj, 0x68);
        }

        if (Zako_UpdateLeap_800572EC(obj) != 0) {
            obj->state = ZAKO_T02_STATE_LAND;
            obj->velY = 0;
            obj->velX >>= 1;
            obj->velZ >>= 1;
            ZakoAI_Type02_PlaySENear_801413AC(obj, 0x47);
        }

        if (obj->animTable[obj->anim].start + 0x1E < obj->animFrame) {
            Zako_AddHitSphereNear_80058240(obj, 0x6E, obj->posX, obj->posY - 0x50, obj->posZ, 0xA01, 0x203);
        }
        break;
    case ZAKO_T02_STATE_LAND:
        Obj_ApplyVelocity_80055510(obj);

        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = ZAKO_T02_STATE_IDLE;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
        }
        break;
    }
}

// ---- Jungle River ---------------------------------------------------------

// Vehicle kind 2 (the boat) while Spike rides it: installed as D_800B4E80_boatRiddenCb by Vehicle_Init_8009B4AC for level 4 (and 33).
void JungleRiver_BoatRiddenUpdate_8014186C(void) {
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

// Vehicle kind 2 (the boat) when empty: installed as D_800B4E8C_boatIdleCb by Vehicle_Init_8009B4AC for level 4 (and 33).
void JungleRiver_BoatIdleUpdate_801423AC(void) {
    Vehicle *p;
    s32 ground;
    s32 saved;
    s32 y;
    s32 lim;

    p = D_800B4E84_vehicle;
    ground = Ground_GetHeight_80043420(p->posX, p->posY, p->posZ);

    if (((Room_AreaAt_80079858(p->posX, p->posY, p->posZ) & 0xFFFF) >> 12) == 1) {
        y = p->posY;
        #ifdef APE_NATIVE
        lim = (s16)((SpadCam *)((uintptr_t)psx_scratchpad + 0x3D4))->y - ((SpadCam *)((uintptr_t)psx_scratchpad + 0x3D4))->sizeY;
        #else
        lim = (s16)((SpadCam *)0x1F8003D4)->y - ((SpadCam *)0x1F8003D4)->sizeY;
        #endif
        p->posY = ((y - lim) < 0x21) ? (lim + 0x20) : (y - 0xC);
        p->savedX = p->posX;
        p->savedY = p->posY;
        p->savedZ = p->posZ;
    } else if (p->posY >= ground) {
        p->posX = p->savedX;
        p->posY = p->savedY;
        p->posZ = p->savedZ;
    }

    Matrix_FromDirXZ_80014824((u16 *)&p->dir, (u16 *)p->boneMats);
    saved = p->posY;
    p->posY = p->posY + (rsin(D_800EC410_game.frame << 6) >> 9);
    D_800F4BF0_boneAngles[0].vx = 0;
    D_800F4BF0_boneAngles[0].vy = 0x800;
    D_800F4BF0_boneAngles[0].vz = 0;
    D_800F4BF0_boneAngles[1].vx = 0x400;
    D_800F4BF0_boneAngles[1].vy = 0;
    D_800F4BF0_boneAngles[1].vz = -0x480;
    D_800F4BF0_boneAngles[2].vx = 0x400;
    D_800F4BF0_boneAngles[2].vy = 0;
    D_800F4BF0_boneAngles[2].vz = -0x380;
    Model_BuildBoneMats_80015524((SkinnedModel *)p, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)p);
    Model_Draw_80017CF4(D_800EC410_game.ot, &D_800E7DC0_projVerts, (BoundModel *)p);
    p->posY = saved;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x6 (D_800AF948_mechanismTables).
MechanismHandler D_80142774[] = {
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x7 (D_800AF948_mechanismTables).
MechanismHandler D_8014278C[] = {
    { Bouncer_Init_800939FC, Bouncer_Update_80093A6C, 0 },
    { (s32 (*)(Mechanism *))Mechanism_TouchTurnerInit_80090A88, (s32 (*)(Mechanism *))Mechanism_TouchTurnerUpdate_80090ADC, 0 },
    { Mechanism_CountRiseInit_8008F548, Mechanism_CountRiseUpdate_8008F61C, 0 },
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, (s32 (*)(Mechanism *))HazardSphere_Update_800936D0, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Rooms 0x8, 0x64 (D_800AF948_mechanismTables).
MechanismHandler D_801427D4[] = {
    { (s32 (*)(Mechanism *))Mechanism_TouchTurnerInit_80090A88, (s32 (*)(Mechanism *))Mechanism_TouchTurnerUpdate_80090ADC, 0 },
    { Mechanism_CountRiseInit_8008F548, Mechanism_CountRiseUpdate_8008F61C, 0 },
    { Mechanism_VehiclePlaceInit_80090FEC, Mechanism_VehiclePlaceUpdate_80091060, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x9 (D_800AF948_mechanismTables).
MechanismHandler D_8014281C[] = {
    { Mechanism_VehiclePlaceInit_80090FEC, Mechanism_VehiclePlaceUpdate_80091060, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};
