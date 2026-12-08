// zako_util.c: the helpers the minor enemies' AI handlers share: movement (walk, chase, flee, wander, orbit, move to a
// point), the ground and sight tests, turning, respawning and placing an enemy, the box tests, attach points, the leap,
// the hit and deflect effects, the frame hooks, the generators (D_800AF654_zakoGenHandlers), the hit spheres and the
// patrol paths, 0x80055390-0x8005871C, Zako_IsOutsideArea .. Zako_FacePathPoint in address order. One of the
// developers' original files, recovered from the link layout of the prototype: retail pads neither edge (both starts
// are 16-byte aligned, so the files before and after happened to end on 16-byte boundaries), but the prototype puts 2
// nop words before its copy of Zako_IsOutsideArea (after its copy of ZakoAI_SetupOnly_80055348) and 1 before its copy
// of Zako_KillAllWithCollider_80058720 (after its copy of Zako_FacePathPoint), the same padding to a 16-byte object
// start that marks every padded edge in retail. The functions
// on each side of the two edges are next to each other in both builds, so the edges carry over. Its data sits between
// zako_ai.c's and zako_debug.c's: D_800AF600_deflectRingEffect (read by Zako_SpawnDeflectRing) and
// D_800AF654_zakoGenHandlers (the generator table: zako.c reads it, but its entries are this file's generators), up to
// the 8 zero bytes before zako_debug.c's 16-byte-aligned D_800AF670_zakoMenuItems. Inside, 18 aligned starts have no
// padding in either build; the prototype rules out 9 of them (its copy of the function starts off a 16-byte boundary
// right after its copy of the one before), and nothing marks a boundary at the other 9 (0x80055480, 0x80055510,
// 0x80055AC0, 0x80056030, 0x80056220, 0x800573C0, 0x800576A0, 0x80057FF0, 0x800585F0). It builds with one setting for
// the whole file, GCC 2.8.1 -O2 -G0 and GNU as. The file name is ours; no string names it.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Zako_MoveGetGround_800527AC
#define DECLARES_Effect_Hit_8006B42C
#define DECLARES_VectorNormalSS
#include "ctx.h"
#include "zako.h"
#include "camera.h"
#include "roomobj.h"
#include "sound.h"
#include "player.h"
#include "collision.h"
#include "effect.h"
#include "game.h"
#include "libc.h"
#include "libgte.h"
#include "matrix.h"

// Declared as returning void and taking v0 as s16 * and v1 as s16 * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalSS(s16 *, s16 *);

typedef struct Struct80055424 {
    u8 pad0[0x24];
    u16 posX;                           // object position (low half)
    u8 pad26[2];
    u16 posY;                           // object position (low half)
    u8 pad2A[2];
    u16 posZ;                           // object position (low half)
} Struct80055424;

typedef struct Vec8 {
    s16 vx;
    s16 unk2;
    s16 vz;
    s16 unk6;
} Vec8;

typedef struct Actor Actor;

typedef struct UnkE78C0 {
    s16 x;                              // attach point position (starts at the zako's, refreshed by Zako_GetBonePoint)
    s16 y;
    s16 z;
    s16 unk6;
    s16 bone;                           // bone index (D_800F47F0_poseMats)
    s16 vertex;                         // vertex index, -1 = the bone origin
} UnkE78C0;

// Zako.hit[i] (0xB4) as base + i * 4 + 0xB4: &z->hit[i] adds in another order; needed for the byte match
#define SLOT(o, i) (*(CollisionShape **)((u8 *)(o) + ((i) << 2) + offsetof(Zako, hit)))

typedef struct {
    u16 pointCount;                     // points in the path (copied to Zako.pathLen)
    s32 pointsOfs;                      // .ZED offset of the points (Zako.path)
} EntryE7898;

typedef struct {
    s16 x;
    s16 pad2;
    s16 z;
    s16 pad6;
} Pos8;

typedef struct PathPointU {
    u16 x;                              // patrol point
    u16 unk2;
    u16 z;                              // patrol point
    u16 unk6;
} PathPointU;

// Declared as taking no arguments (the definition takes 1): the shipped code in this file needs it.
short Zako_MoveGetGround_800527AC(void);

// Declared as taking 2 arguments (the definition takes 1): the shipped code in this file needs it.
void Effect_Hit_8006B42C(s32, s32);

// ---- Movement ------------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
UnkE78C0 D_800E78C0_zakoAttachPoints[16];
RingEffect D_800AF600_deflectRingEffect = {
    { 0 }, 0, 0, 0, 32, 0, 140, 0, 0x7CAC, 40, 168, 31, 23, 4210752, { 0 }, 328965, 0, 40, -16, 11, 0, 0, 0, 0, 0,
};
extern u8 D_800E7865_zakoFrameHookCount;
extern void (*D_800B8DE0_zakoFrameHooks[2])(void);
extern EntryE7898 *D_800E7898_zakoPaths;

// Data other files use too (declared in their headers), defined in the file that owns it.

s32 Zako_IsOutsideArea_80055390(Zako *z, s16 margin) {
    s32 dx;
    s32 dz;
    s32 r;

    dx = z->homeX - (z->posX + z->velX);
    dz = z->homeZ - (z->posZ + z->velZ);
    r = z->areaRadius + margin;
    return (r * r) < (dx * dx) + (dz * dz);
}

void Zako_ShakeCamera_800553EC(Zako *z, void *shake) {
    if (!((z->flags.w >> 2) & 1)) {
        Camera_Shake_80048A20(PTOI(s32, shake));
    }
}

// Plays sound `se` at object `obj`'s position (+0x24/28/2C) with
// Sound_PlaySEAt. 263 callers.
void Obj_PlaySE_80055424(void *object, s32 se) {
    Struct80055424 *obj = (Struct80055424 *)object;
    Vec3u local;
    Vec3u temp;

    temp.x = obj->posX;
    temp.y = obj->posY;
    temp.z = obj->posZ;
    local = temp;
    Sound_PlaySEAt_80087AF8(se, &local);
}

void Zako_WalkSnap_80055480(Zako *z) {
    s16 groundY;

    groundY = Zako_GetGroundY_80056C78(z, z->velX, 0, z->velZ);
    if (groundY >= (z->posY - 0x40)) {
        z->posX += z->velX;
        z->posZ += z->velZ;
    } else {
        z->flags.w &= ~ZAKO_FLAG_GROUND_VALID;
    }

    z->posY = groundY;
}

// Adds the object's velocity (+0x94/96/98) to its position (+0x24/28/2C).
void Obj_ApplyVelocity_80055510(Zako *z) {
    z->posX += z->velX;
    z->posY += z->velY;
    z->posZ += z->velZ;
}

void Zako_SetMoveDir_80055544(Zako *z, s16 *dir, s32 speed, s16 headingOffset) {
    // Called with one argument (VectorNormalSS takes a source and a destination): the shipped code passes only dir.
    ((void (*)(s16 *))VectorNormalSS)(dir);
    z->velX = (dir[0] * speed) >> 12;
    z->velY = (dir[1] * speed) >> 12;
    z->velZ = (dir[2] * speed) >> 12;
    Obj_TurnToward_8005687C(z, dir[0], dir[2], headingOffset, z->turnSpeed);
}

void Zako_MoveTowardPlayer_800555F8(Zako *z, s32 speed) {
    Vec8 d;
    Vec8 tmp;

    memset(&tmp, 0, 8);
    tmp.vx = D_800EC2A0_player.posX - z->posX;
    tmp.vz = D_800EC2A0_player.posZ - z->posZ;
    d = tmp;
    Zako_SetMoveDir_80055544(z, (s16 *)&d, speed, 0);
}

void Zako_MoveTowardHome_80055694(Zako *z, s32 speed, s32 headingOffset) {
    Vec8 d;
    Vec8 tmp;

    memset(&tmp, 0, 8);
    tmp.vx = z->homeX - z->posX;
    tmp.vz = z->homeZ - z->posZ;
    d = tmp;
    Zako_SetMoveDir_80055544(z, (s16 *)&d, speed, headingOffset);
}

s32 Zako_MoveToPoint_80055738(Zako *z, s16 x, s16 y, s16 zPos, s32 speed) {
    SVECTOR d;
    SVECTOR tmp;

    memset(&tmp, 0, 8);
    tmp.vx = x - z->posX;
    tmp.vy = y - z->posY;
    tmp.vz = zPos - z->posZ;
    d = tmp;
    if (((d.vx * d.vx) + (d.vy * d.vy) + (d.vz * d.vz)) < (speed * speed)) {
        z->velX = d.vx;
        z->velY = d.vy;
        z->velZ = d.vz;

        if ((d.vx != 0) || (d.vz != 0)) {
            Obj_TurnToward_8005687C(z, d.vx, d.vz, 0, z->turnSpeed);
        }

        return 1;
    }

    Zako_SetMoveDir_80055544(z, &d.vx, speed, 0);
    return 0;
}

// Per-object countdown at +0xC9: `count` >= 0 sets it (returns 0); a negative
// `count` ticks it down and returns 1 while it is still running.
s32 Obj_Countdown_800558AC(Zako *z, s32 count) {
    if (count < 0) {
        if (z->countdown != 0) {
            z->countdown--;
            return 1;
        }

        return 0;
    }

    z->countdown = count;
    return 0;
}

// No callers: 3D twin of Zako_SeesPlayerFromHome_80056694 - player within searchRadius of home and normalised (player - pos) . dir > minDot (viewAngle = fovDeg degrees)
s32 Zako_SeesPlayerFromHome3D_800558E4(Zako *z, s32 fovDeg, s32 minDot) {
    SVECTOR d;
    s32 dot;

    if (Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->searchRadius) != 0) {
        return 0;
    }

    z->viewAngle = (fovDeg << 12) / 360;
    d.vx = D_800EC2A0_player.posX - *(u16 *)&z->posX;
    d.vy = D_800EC2A0_player.posY - z->posY;
    d.vz = D_800EC2A0_player.posZ - *(u16 *)&z->posZ;
    VectorNormalSS(&d.vx, &d.vx);
    dot = (d.vx * z->dir.vx) + (d.vy * z->dir.vy) + (d.vz * z->dir.vz);
    return minDot < (dot / 4096);
}

void Zako_StepOrbitAngle_80055A08(Zako *z, s16 speed) {
    if ((z->flags.w >> 19) & 1) {
        z->orbitAngle = (z->orbitAngle - (speed << 12) / 1440 + 0x1000) % 0x1000;
    } else {
        z->orbitAngle = (z->orbitAngle + (speed << 12) / 1440) % 0x1000;
    }
}

s32 Zako_WalkToXZ_80055AC0(Zako *z, s32 targetX, s32 targetZ, s32 step) {
    s16 dx;
    s16 dz;

    dx = targetX - z->posX;
    dz = targetZ - z->posZ;
    Obj_TurnToward_8005687C(z, dx, dz, 0, z->turnSpeed);

    if (((dx * dx) + (dz * dz)) < (step * step)) {
        z->velX = dx;
        z->velZ = dz;

        if ((dx != 0) || (dz != 0)) {
            if (z->turnLeft < 3) {
                z->turnLeft = 0;
            }
        }

        return 1;
    }

    Zako_SetForwardVel_80056220(z, step);
    return 0;
}

s32 Zako_ReturnToHomeY_80055BBC(Zako *z, s16 speed) {
    s32 diff;
    s32 magnitude;

    diff = (s16)(z->posY - z->homeY);
    magnitude = abs(diff);
    if (speed >= magnitude) {
        z->velY = 0;
        z->posY = z->homeY;
        return 1;
    }

    if (diff > 0) {
        z->velY = -speed;
    } else {
        z->velY = speed;
    }

    return 0;
}

void Zako_ChasePlayer_80055C20(Zako *z, s16 speed) {
    Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, z->turnSpeed);
    Zako_SetForwardVel_80056220(z, speed);
}

s32 Zako_FleePlayer_80055C9C(Zako *z, s16 speed) {
    Obj_TurnToward_8005687C(z, z->posX - D_800EC2A0_player.posX, z->posZ - D_800EC2A0_player.posZ, 0, z->turnSpeed);
    Zako_SetForwardVel_80056220(z, speed);

    if (Zako_IsOutsideArea_80055390(z, 0) != 0) {
        Zako_MoveTowardHome_80055694(z, speed, 0);
        return 0;
    }

    return 1;
}

void Zako_SetRandomDir_80055D48(Zako *z, s16 speed, s16 headingOffset) {
    z->velY = 0;
    D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
    z->velX = (u32)((D_800AE9D2_rand2 >> 8) * 3) / 32 - 12;
    D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
    z->velZ = (u32)((D_800AE9D2_rand2 >> 8) * 3) / 32 - 12;
    Zako_SetMoveDir_80055544(z, &z->velX, speed, headingOffset);
}

int Zako_Wander_80055DE0(Actor *actor, s16 speed, s16 headingOffset)
{
    if (Zako_IsOutsideArea_80055390((Zako *)actor, 0) != 0) {
        Zako_MoveTowardHome_80055694((Zako *)actor, speed, headingOffset);
        return 1;
    }

    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    if (((D_800AE9D0_rand1 >> 8) & 31) == 0) {
        Zako_SetRandomDir_80055D48((Zako *)actor, speed, headingOffset);
        return 1;
    }

    return 0;
}

void Zako_OrbitHome_80055E8C(Zako *z, s16 speed) {
    s16 x;
    s16 zPos;

    x = z->homeX + ((rcos(z->orbitAngle) * z->areaRadius) >> 12);
    zPos = z->homeZ + ((rsin(z->orbitAngle) * z->areaRadius) >> 12);
    Zako_StepOrbitAngle_80055A08(z, z->orbitStep);
    Zako_WalkToXZ_80055AC0(z, x, zPos, speed);
}

void Zako_InitOrbit_80055F3C(Zako *z, s32 speed) {
    s32 angle;
    u16 r;

    r = D_800AE9D0_rand1 * 5 + 1;
    D_800AE9D0_rand1 = r;
    angle = ((r >> 8) << 12) / 255;
    z->orbitAngle = angle % 0x1000;
    r = D_800AE9D0_rand1 * 5 + 1;
    D_800AE9D0_rand1 = r;
    z->flags.bits.orbitRev = r >> 8;
    z->orbitStep = (speed * 3960) / (z->areaRadius * 10);
}

// returns a sine wave between a and b (a at the crest) driven by the current animation's frame phase (+offset), two periods per loop of the animation
s16 Zako_AnimPhaseWave_80056030(Zako *z, s16 a, s16 b, s32 offset) {
    AnimRange *p;
    s32 len;
    s32 t;

    p = (AnimRange *)(z->anim * 4 + PTOI(u32, z->animTable));
    len = p->end - p->start;
    t = (((z->animFrame - p->start + offset) % len) << 13) / len;
    // Called with an s16 angle (this file declares rsin with an s32 one): the shipped code narrows the angle first.
    return ((((s32 (*)(s16))rsin)((t + 0xC00) % 0x1000) * (a - b)) >> 13) + ((a + b) / 2);
}

void Zako_RunFromPlayer_80056148(Zako *z, s16 speed) {
    s16 d[3];
    s16 dx;
    s16 dz;
    s16 r;

    dx = z->posX - z->homeX;
    d[1] = 0;
    d[0] = dx;
    dz = z->posZ - z->homeZ;
    d[2] = dz;
    r = z->areaRadius;
    if (((dx * dx) + (dz * dz)) < (r * r)) {
        d[0] = z->posX - D_800EC2A0_player.posX;
        d[1] = 0;
        d[2] = z->posZ - D_800EC2A0_player.posZ;
        Zako_SetMoveDir_80055544(z, d, speed, 0);
        return;
    }

    z->velX = 0;
    z->velZ = 0;
}

void Zako_SetForwardVel_80056220(Zako *z, s16 speed) {
    z->velX = (z->dir.vx * speed) >> 12;
    z->velZ = (z->dir.vz * speed) >> 12;
}

void Zako_OrbitPoint_80056258(Zako *z, s16 cx, s16 cz, s16 radius, s16 step) {
    Zako_StepOrbitAngle_80055A08(z, step);
    z->posX = cx + ((rcos(z->orbitAngle) * radius) >> 12);
    z->posZ = cz + ((rsin(z->orbitAngle) * radius) >> 12);

    if ((z->flags.w >> 19) & 1) {
        z->heading = (z->orbitAngle + 0xC00) % 0x1000;
    } else {
        z->heading = (z->orbitAngle + 0x400) % 0x1000;
    }

    z->dir.vx = rcos(z->heading);
    z->dir.vz = rsin(z->heading);
}

// ---- Ground and sight tests ----------------------------------------------

s16 Zako_WalkOnGround_80056364(Zako *z, s16 maxDrop) {
    s16 groundY;

    groundY = Zako_GetGroundY_80056C78(z, z->velX, 0, z->velZ);
    if (groundY >= z->posY - maxDrop) {
        z->posY = groundY;
        z->posX += z->velX;
        z->posZ += z->velZ;
        return 1;
    }

    z->flags.w &= ~ZAKO_FLAG_GROUND_VALID;
    return 0;
}

s16 Zako_MoveAboveGround_80056400(Zako *z, s16 height) {
    s16 y;

    z->posX += z->velX;
    z->posZ += z->velZ;
    z->posY += z->velY;
    y = Zako_GetGroundY_80056C78(z, 0, 0, 0) - height;
    if (z->posY >= y) {
        z->posY = y;
        return 0;
    }

    z->flags.w &= ~ZAKO_FLAG_GROUND_VALID;
    return 1;
}

s32 Zako_FallToGround_800564AC(Zako *z) {
    s32 groundY;
    s32 y;

    groundY = Zako_GetGroundY_80056C78(z, 0, 0, 0);
    y = z->posY + z->velY;
    if (y < groundY) {
        z->posY = y;
        return 0;
    }

    z->posY = groundY;
    return 1;
}

s32 Zako_IsPlayerOutOfRangeY_8005650C(Zako *z, s32 y) {
    s32 ret;
    s32 diff;

    ret = 0;

    if (((z->flags.w >> 2) & 1) == 0) {
        diff = D_800EC2C8_playerPosY - y;
        if (diff >= 0 ? diff >= 0x601 : (y - D_800EC2C8_playerPosY) >= 0x601) {
            ret = 1;
        }
    } else {
        ret = 1;
    }

    return ret;
}

s32 Zako_IsPlayerOutOfRange_8005656C(Zako *z, s32 x, s32 y, s32 zPos, s16 radius) {
    s32 ret;

    ret = 0;

    if (Zako_IsPlayerOutOfRangeY_8005650C(z, y) != 0) {
        ret = 1;
    } else if (radius != 0) {
        if (Player_WithinXZ_80057114(x, zPos, radius) == 0) {
            ret = 1;
        }
    }

    return ret;
}

s32 Zako_IsInViewCone_800565E4(Zako *z, s32 fovDeg, s32 minDot, s32 dx, s32 dz) {
    s16 v[3];
    s32 dot;

    z->viewAngle = (fovDeg << 12) / 360;
    v[0] = dx;
    v[1] = 0;
    v[2] = dz;
    VectorNormalSS(v, v);
    dot = (v[0] * z->dir.vx) + (v[2] * z->dir.vz);
    return minDot < (dot / 0x1000);
}

s32 Zako_SeesPlayerFromHome_80056694(Zako *z, s32 fovDeg, s32 minDot) {
    if (Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->searchRadius) != 0) {
        return 0;
    }

    return Zako_IsInViewCone_800565E4(z, fovDeg, minDot, (s16) (D_800EC2A0_player.posX - z->posX), (s16) (D_800EC2A0_player.posZ - z->posZ));
}

s32 Zako_PlayerBehind_80056734(Zako *z, s32 fovDeg, s32 minDot, s16 radius) {
    Zako *p;

    if (Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, radius) != 0) {
        return 0;
    }

    p = z;
    return Zako_IsInViewCone_800565E4(p, fovDeg, minDot, (s16) (p->posX - D_800EC2A0_player.posX), (s16) (p->posZ - D_800EC2A0_player.posZ));
}

s32 Zako_SeesPlayer_800567D8(Zako *z, s32 fovDeg, s32 minDot, s16 radius) {
    if (Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, radius) != 0) {
        return 0;
    }

    return Zako_IsInViewCone_800565E4(z, fovDeg, minDot,
                         (s16)(D_800EC2A0_player.posX - z->posX),
                         (s16)(D_800EC2A0_player.posZ - z->posZ));
}

// ---- Turning, respawning and placement -----------------------------------

// Sets up a turn of object `z` (heading +0xAC) toward direction (dx, dz) plus
// `offset`, the short way round: turnStep (+0xB2) = signed step of at most
// maxStep, turnLeft (+0xAE) = angle difference / step. Leaves the heading unchanged.
void Obj_TurnToward_8005687C(Zako *z, s16 dx, s16 dz, s16 offset, s16 maxStep) {
    s32 diff;
    s32 sign;
    s32 mag;
    s32 step;

    diff = ((Math_AngleXZ_80046360(dx, dz) + offset + 0x2000) % 0x1000) - z->heading;
    if (diff != 0) {
        sign = -1;

        if (diff > 0) {
            sign = 1;
        }

        mag = abs(diff);
        if (mag > 0x800) {
            mag = 0x1000 - mag;
            sign = -sign;
        }

        step = mag;

        if (mag >= maxStep) {
            step = maxStep;
        }

        z->turnStep = sign * step;
        z->turnLeft = mag / step;
    }
}

void Zako_TurnToPlayer_8005698C(Zako *z) {
    Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, z->turnSpeed);
}

s32 Zako_FindSlotByType_800569E4(s16 type, s16 active) {
    s32 count;
    s32 idx;
    u16 r;
    Zako *z;

    if (D_800E7890_zakoCtl.count == 0) {
        return -1;
    }

    count = D_800E7890_zakoCtl.count;
    r = (D_800AE9D2_rand2 * 5 + 1);
    idx = (r >> 8) % count;
    D_800AE9D2_rand2 = r;

    while (count > 0) {
        z = &D_800E6A20_zako[idx];
        if ((z->type == type) && (((z->flags.w >> 4) & 1) == active)) {
            return idx;
        }

        count--;
        idx = (idx + 1) % D_800E7890_zakoCtl.count;
    }

    return -1;
}

void Zako_Respawn_80056B04(Zako *z, Vec3i *pos, s16 parent) {
    z->flags.w |= ZAKO_FLAG_ACTIVE;

    if (pos != 0) {
        z->posX = pos->x;
        z->posY = pos->y;
        z->posZ = pos->z;
    } else {
        z->posX = z->homeX;
        z->posY = z->homeY;
        z->posZ = z->homeZ;
    }

    z->state = 1;
    z->life = 1;
    z->parent = parent;
    z->flags.w &= ~ZAKO_FLAG_INIT;
    z->animFrame = 0;
    z->anim = 0;
    z->flags.w &= ~ZAKO_FLAG_COLL_OFF;
    if ((z->flags.w >> 14) & 1) {
        Collision_Set_80071EA4(4, (CollisionShape *)&z->posX, (CollisionOwner *)z);

        if ((z->flags.w >> 27) & 1) {
            Target_Add_8007CDE8(&z->rootTrans);
        }
    }
}

Zako *Zako_SpawnType_80056BE4(s16 type, s32 pos, s16 parent) {
    s16 slot;
    Zako *z;

    slot = Zako_FindSlotByType_800569E4(type, 0);
    if (slot == -1) {
        return 0;
    }

    z = &D_800E6A20_zako[slot];
    Zako_Respawn_80056B04(z, (Vec3i *)pos, parent);
    return z;
}

s16 Zako_GetGroundY_80056C78(Zako *z, s16 dx, s16 dy, s16 dz) {
    if (!((z->flags.w >> 8) & 1)) {
        z->groundY = Ground_GetHeight_80043420(z->posX + dx, z->posY + dy, z->posZ + dz);
        #ifdef APE_NATIVE
        z->groundTilt = *(s32 *)((uintptr_t)psx_scratchpad + 0x3FC);
        #else
        z->groundTilt = *(s32 *)0x1F8003FC;
        #endif
        z->flags.w |= ZAKO_FLAG_GROUND_VALID;
    }

    return z->groundY;
}

void Zako_PlaceRandomAroundHome_80056D00(Zako *z, s16 radius) {
    s32 angle;

    D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
    angle = (((D_800AE9D0_rand1 >> 8) << 12) / 255) % 4096;
    z->posX = z->homeX + ((rsin(angle) * radius) >> 12);
    z->posZ = z->homeZ + ((rcos(angle) * radius) >> 12);
    z->posY = z->homeY;
}

// speed ramp on unkA8: with flags bit 16 add accel up to maxSpeed*8 then clear the bit; otherwise add decel and on <= 0 set the bit and return 1
s32 Zako_StepSpeedRamp_80056DE4(Zako *z, s16 maxSpeed, s32 accel, s32 decel) {
    if (!((z->flags.w >> 16) & 1)) {
        z->unkA8 += decel;
        if (z->unkA8 <= 0) {
            z->flags.w |= 0x10000;
            return 1;
        }
    } else {
        z->unkA8 += accel;
        if (z->unkA8 > maxSpeed * 8) {
            z->unkA8 = maxSpeed << 3;
            z->flags.w &= ~0x10000;
        }
    }

    return 0;
}

void Zako_SetStateAnim_80056E70(Zako *z, u8 state, u8 anim) {
    u32 temp;
    AnimRange *tbl;

    temp = z->anim;
    tbl = z->animTable;
    z->state = state;
    z->anim = anim;
    z->prevAnim = temp;
    temp = anim;
    z->animFrame = tbl[temp].start;
}

// ---- Box tests -----------------------------------------------------------

// returns |x| < half && |z| < half (square XZ test)
s32 Math_InSquareXZ_80056E9C(s32 x, s32 z, s32 half) {
    s32 ret;

    if (x < 0) {
        x = -x;
    }

    ret = 0;
    x = x < half;
    if (x) {
        ret = abs(z) < half;
    }

    return ret;
}

// Naming: the Archipelago randomiser labels the USA addresses 0x800EC204/08/0C as
// Spike_X/Y/Z_PosAddress; ported to PAL (+0xC0 for that object, measured -- see
// `ape.py usa-symbols`) those are exactly the D_800EC2C4_playerPosX/C8/CC this function
// reads, which are Player.posX/Y/Z of D_800EC2A0_player (seen in game).
//
// What the body demonstrably does, independent of the name: given an object
// whose X/Y/Z sit at +0x24/+0x28/+0x2C and a tolerance `range`, it returns 1
// only when the global position differs from the object's by less than `range`
// on ALL THREE axes, else 0. That is a per-axis box test, not a radius: the
// accepted region is a cube of side 2*range, so a corner is further away than
// an edge. The comparisons are written as explicit two-branch absolute values
// rather than an abs().
s32 Player_IsWithinBoxXYZ_80056ECC(Zako *z, s32 range) {
    s32 ret;

    ret = 0;

    if (((D_800EC2C4_playerPosX - z->posX) < 0 ? (z->posX - D_800EC2C4_playerPosX)
                                               : (D_800EC2C4_playerPosX - z->posX)) < range &&
        ((D_800EC2C8_playerPosY - z->posY) < 0 ? (z->posY - D_800EC2C8_playerPosY)
                                               : (D_800EC2C8_playerPosY - z->posY)) < range &&
        ((D_800EC2CC_playerPosZ - z->posZ) < 0 ? (z->posZ - D_800EC2CC_playerPosZ)
                                               : (D_800EC2CC_playerPosZ - z->posZ)) < range) {
        ret = 1;
    }

    return ret;
}

// See Player_IsWithinBoxXYZ_80056ECC above for the naming evidence; this function reads
// the same globals (Player.posX / posZ).
//
// What the body demonstrably does: the same per-axis box test as
// Player_IsWithinBoxXYZ_80056ECC, minus the Y axis -- it compares only
// D_800EC2C4_playerPosX (X) and D_800EC2CC_playerPosZ (Z) against the object's +0x24 and +0x2C.
// Height is ignored, so the accepted region is a square column of side
// 2*range extending infinitely up and down: a ground-plane proximity test.
//
s32 Player_IsWithinBoxXZ_80056F8C(Zako *z, s32 range) {
    s32 d;
    s32 ret;

    ret = 0;
    d = D_800EC2C4_playerPosX - z->posX;
    if (d >= 0 ? d < range : (z->posX - D_800EC2C4_playerPosX) < range) {
        d = D_800EC2CC_playerPosZ - z->posZ;
        if (d >= 0 ? d < range : (z->posZ - D_800EC2CC_playerPosZ) < range) {
            ret = 1;
        }
    }

    return ret;
}

s32 Zako_IsSpikeInBoxXYZ_80057014(Zako *z, s32 box) {
    s32 ret;

    ret = 0;

    if (Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, z->searchRadius) == 0) {
        ret = Player_IsWithinBoxXYZ_80056ECC(z, box) != 0;
    }

    return ret;
}

s32 Zako_IsSpikeInBoxXZ_80057084(Zako *z, void *box) {
    s32 ret;

    ret = 0;

    if (Zako_IsPlayerOutOfRange_8005656C(z, z->posX, z->posY, z->posZ, z->searchRadius) == 0) {
        ret = Player_IsWithinBoxXZ_80056F8C(z, PTOI(s32, box)) != 0;
    }

    return ret;
}

void Zako_ClampAnimFrame_800570F4(Zako *z, s32 n) {
    if (z->animFrame >= n) {
        z->animFrame = n - 1;
    }
}

// True when Spike is within horizontal radius `radius` of point (x, z).
s32 Player_WithinXZ_80057114(s32 x, s32 z, s32 radius) {
    s32 dx;
    s32 dz;

    dx = D_800EC2A0_player.posX - x;
    dz = D_800EC2A0_player.posZ - z;
    return ((dx * dx) + (dz * dz)) < (radius * radius);
}

// ---- Attach points, leaps and effects ------------------------------------

// Takes the next of 10 D_800E78C0_zakoAttachPoints attach-point records (count zakoCtl+0x23): position = the zako's, +8/+A = bone/vertex (for Zako_GetBonePoint); BNS store it in attach0/attach1
UnkE78C0 *Zako_AllocAttachPoint_80057160(Zako *z, s16 bone, s16 vertex) {
    UnkE78C0 *p;

    if (D_800E7890_zakoCtl.attachCount < 10) {
        p = &D_800E78C0_zakoAttachPoints[D_800E7890_zakoCtl.attachCount];
        p->bone = bone;
        p->vertex = vertex;
        p->x = z->posX;
        p->y = z->posY;
        p->z = z->posZ;
        D_800E7890_zakoCtl.attachCount++;
        return p;
    }

    return 0;
}

void Zako_LeapAtPlayer_800571E4(Zako *z) {
    s16 angle;
    s32 hspeed;
    s32 speed;

    angle = (Math_AngleXZ_80046360(D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ) + 0x1000) % 0x1000;
    z->heading = angle;
    z->dir.vx = rcos(angle);
    z->dir.vz = rsin(z->heading);
    speed = 50;
    z->velY = -((rsin(0x238) * speed * 2) >> 12);
    hspeed = (rcos(0x238) * speed * 2) >> 12;
    z->flags.w = (z->flags.w & ~ZAKO_FLAG_KB_WALL) | ZAKO_FLAG_BOUNCED;
    z->velX = (z->dir.vx * hspeed) >> 12;
    z->velZ = (z->dir.vz * hspeed) >> 12;
}

s32 Zako_UpdateLeap_800572EC(Zako *e) {
    s32 ret;
    s16 angle;

    e->velY += 7;
    ret = Zako_KnockbackBounce_800526A8(e, Zako_MoveGetGround_800527AC());

    if ((e->flags.w >> 5) & 1) {
        e->posX += e->velX;
        e->posZ += e->velZ;
        angle = (e->heading + 0x800) % 0x1000;
        e->heading = angle;
        e->dir.vx = rcos(angle);
        e->dir.vz = rsin(e->heading);
        ret = 0;
        e->flags.w &= ~ZAKO_FLAG_KB_WALL;
    }

    return ret;
}

// Effect 0x113 (Effect_Hit_8006B42C) at pos + (dx, -(dy+0x80), dz); the hit effect of Zako_PlayHitEffect_80052884 and 19 BNS hit/die/split handlers
void Zako_SpawnHitEffect_800573C0(Zako *z, s32 dx, s32 dy, s32 dz) {
    Vec3s pos;
    s32 height;

    pos.x = z->posX + dx;
    height = dy + 0x80;
    pos.y = z->posY - height;
    pos.z = z->posZ + dz;
    Effect_Hit_8006B42C(PTOI(s32, &pos), dx);
}

// Spawns the D_800AF600_deflectRingEffect effect template once (Effect_SpawnRings_800702E4) at pos, aimed away from the player in XZ; only caller Zako_SpawnDeflectSparks_8005746C (deflect sparks)
void Zako_SpawnDeflectRing_8005740C(Vec3u *pos) {
    s16 dir[3];

    dir[0] = pos->x - D_800EC2A0_player.posX;
    dir[1] = 0;
    dir[2] = pos->z - D_800EC2A0_player.posZ;
    Effect_SpawnRings_800702E4((SVECTOR *)pos, &D_800AF600_deflectRingEffect, 1, 0, (SVECTOR *)dir);
}

// Deflected-hit sparks: the Zako_SpawnDeflectRing_8005740C ring burst, then effect 0x117, at pos + (dx, -dy, dz); every caller pairs it with SE 0x67 on an attack hit (contact kind 0xB) that does no damage
void Zako_SpawnDeflectSparks_8005746C(Zako *z, s32 dx, s32 dy, s32 dz) {
    SVECTOR burstPos;
    SVECTOR pos;

    memset(&pos, 0, 8);
    pos.vx = z->posX + dx;
    pos.vy = z->posY - dy;
    pos.vz = z->posZ + dz;
    burstPos = pos;
    Zako_SpawnDeflectRing_8005740C((Vec3u *)&burstPos);
    Effect_Spawn_80069918(0x117, &burstPos);
}

void Zako_SpawnEffect_80057524(Zako *z, s16 effectId, s32 dx, s32 dy, s32 dz) {
    Vec3s pos;

    pos.x = z->posX + dx;
    pos.y = z->posY - dy;
    pos.z = z->posZ + dz;
    Effect_Spawn_80069918(effectId, &pos);
}

// ---- Frame hooks ---------------------------------------------------------

void Zako_ClearFrameHooks_80057578(void) {
    u32 *p;
    s32 i;
    u32 *base;

    D_800E7865_zakoFrameHookCount = 0;
    i = 1;
    base = (u32 *)D_800B8DE0_zakoFrameHooks;
    p = base + 1;
    do {
        *p = 0;
        i -= 1;
        p -= 1;
    } while (i >= 0);
}

s32 Zako_AddFrameHook_800575A8(void *hook) {
    s32 i;

    if (D_800E7865_zakoFrameHookCount >= 2) {
        return 0;
    }

    for (i = 1; i >= 0; i--) {
        if (PTOI(s32, D_800B8DE0_zakoFrameHooks[i] == PTOI(s32, hook))) {
            return 2;
        }
    }

    D_800B8DE0_zakoFrameHooks[D_800E7860_zakoGen.hookCount] = (void (*)(void))hook;
    D_800E7860_zakoGen.hookCount++;
    return 1;
}

void Zako_RunFrameHooks_8005762C(void) {
    s32 i;

    for (i = 0; i < D_800E7860_zakoGen.hookCount; i++) {
        D_800B8DE0_zakoFrameHooks[i]();
    }
}

// ---- Generators ----------------------------------------------------------

void Zako_GeneratorNone_800576A0(void)
{
}

void Zako_Generator1Spawn_800576A8(s32 type, s32 genX, s32 genZ) {
    s32 pos[3];
    s16 x;
    s16 z;
    s16 angle;
    s32 dist;

    x = genX;
    z = genZ;

    if (Math_InSquareXZ_80056E9C(D_800EC2A0_player.posX - x, D_800EC2A0_player.posZ - z, D_800E6A20_zako[D_800E7860_zakoGen.slot].searchRadius) != 0) {
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        angle = (((D_800AE9D0_rand1 >> 8) << 12) / 255) % 4096;
        D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
        dist = (D_800AE9D2_rand2 >> 8) + 400;
        pos[0] = D_800EC2A0_player.posX + ((rsin(angle) * dist) >> 12);
        pos[2] = D_800EC2A0_player.posZ + ((rcos(angle) * dist) >> 12);
        pos[1] = D_800EC2A0_player.posY - 0xFA0;
    } else {
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        angle = (((D_800AE9D0_rand1 >> 8) << 12) / 255) % 4096;
        pos[0] = x + ((rsin(angle) * D_800E6A20_zako[D_800E7860_zakoGen.slot].searchRadius) >> 12);
        pos[2] = z + ((rcos(angle) * D_800E6A20_zako[D_800E7860_zakoGen.slot].searchRadius) >> 12);
        pos[1] = D_800EC2A0_player.posY - 0xFA0;
    }

    if (Zako_SpawnType_80056BE4((s16) type, PTOI(s32, pos), D_800E7860_zakoGen.slot) != 0) {
        D_800E7860_zakoGen.live++;
    }
}

void Zako_Generator1_8005795C(void) {
    u16 x;
    u16 z;

    x = D_800E6A20_zako[D_800E7860_zakoGen.slot].homeX;
    z = D_800E6A20_zako[D_800E7860_zakoGen.slot].homeZ;

    if (D_800E7860_zakoGen.live < 3) {
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        if (((D_800AE9D0_rand1 >> 8) & 0xF) == 0) {
            if (Math_InSquareXZ_80056E9C(D_800EC2A0_player.posX - (s16) x, D_800EC2A0_player.posZ - (s16) z, D_800E6A20_zako[D_800E7860_zakoGen.slot].areaRadius) != 0) {
                Zako_Generator1Spawn_800576A8(0x23, (s16) x, (s16) z);
            }
        }
    }
}

void Zako_Generator2_80057A48(void) {
    Zako *z;
    s32 dist;

    if (D_800E7860_zakoGen.timer != 0) {
        D_800E7860_zakoGen.timer--;
    }

    if (D_800E7860_zakoGen.live < 3 && D_800E7860_zakoGen.timer == 0) {
        z = &D_800E6A20_zako[D_800E7860_zakoGen.slot];
        dist = Vec_Length_80046638(D_800EC2A0_player.posX - z->homeX, 0, D_800EC2A0_player.posZ - z->homeZ);

        if (z->type == 0x2E && Zako_SpawnType_80056BE4(z->type, 0, D_800E7860_zakoGen.slot) != 0) {
            D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
            D_800E7860_zakoGen.timer = (((D_800AE9D2_rand2 >> 8) * 15) >> 7) + 0x1E;
            D_800E7860_zakoGen.live++;
        } else if (dist < z->searchRadius && z->areaRadius < dist &&
                   Zako_SpawnType_80056BE4(z->type, 0, D_800E7860_zakoGen.slot) != 0) {
            if (D_800EC410_game.room == ROOM_CIVILB5) {
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                D_800E7860_zakoGen.timer = (D_800AE9D0_rand1 >> 8) + 0xF0;
            } else {
                D_800E7860_zakoGen.timer = 0;
            }

            D_800E7860_zakoGen.live++;
        }
    }
}

void Zako_Generator4_80057C14(void)
{
    ZakoGen *state = &D_800E7860_zakoGen;
    if (state->timer != 0) {
        state->timer--;
    }

    if (state->timer == 0) {
        if (Zako_SpawnType_80056BE4(D_800E6A20_zako[state->slot].type, 0, state->slot) != 0) {
            state->live++;
            D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
            state->timer = ((((unsigned int)D_800AE9D2_rand2 >> 8) * 5) >> 5) + 40;
        }
    }
}

void Zako_Generator3_80057CD0(void) {
    s32 pos[3];
    Zako *z;
    s16 angle;
    u16 dist;
    u16 cx;
    u16 cz;
    u16 rnd;

    if (D_800E7890_zakoCtl.genTrigger == 1) {
        if (D_800E7860_zakoGen.burstLeft == 0) {
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800E7860_zakoGen.timer = 0;
            D_800E7860_zakoGen.burstLeft = 2;
            D_800AE9D0_rand1 = rnd;
            D_800E7860_zakoGen.altPlaceBurstLeft = (rnd >> 8) % D_800E7860_zakoGen.burstLeft;
        }

        D_800E7890_zakoCtl.genTrigger = 0;
    }

    if (D_800E7860_zakoGen.burstLeft != 0) {
        if (D_800E7860_zakoGen.timer == 0) {
            rnd = D_800AE9D0_rand1 * 5 + 1;
            D_800AE9D0_rand1 = rnd;
            angle = (((rnd >> 8) << 12) / 255) % 4096;
            z = &D_800E6A20_zako[D_800E7860_zakoGen.slot];
            cx = z->homeX;
            cz = z->homeZ;

            if (D_800E7860_zakoGen.burstLeft != D_800E7860_zakoGen.altPlaceBurstLeft) {
                rnd = D_800AE9D2_rand2 * 5 + 1;
                dist = (rnd >> 8) + 0x320;
                D_800AE9D2_rand2 = rnd;
            } else if (Player_WithinXZ_80057114((s16) cx, (s16) cz, z->areaRadius) != 0) {
                dist = z->areaRadius;
            } else if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->searchRadius) != 0) {
                cx = D_800EC2A0_player.posX;
                cz = D_800EC2A0_player.posZ;
                rnd = D_800AE9D2_rand2 * 5 + 1;
                dist = (rnd >> 8) + 0x64;
                D_800AE9D2_rand2 = rnd;
            } else {
                dist = z->searchRadius / 2;
            }

            pos[0] = (s16) cx + ((rsin(angle) * (s16) dist) >> 12);
            pos[2] = (s16) cz + ((rcos(angle) * (s16) dist) >> 12);
            pos[1] = Ground_GetHeight_80043420(pos[0], z->homeY, pos[2]);
            z->groundY = pos[1];
            z->flags.w |= ZAKO_FLAG_GROUND_VALID;

            if (Zako_SpawnType_80056BE4(0x3D, PTOI(s32, pos), D_800E7860_zakoGen.slot) != 0) {
                D_800E7860_zakoGen.live++;
            }

            D_800E7860_zakoGen.timer = 10;
            D_800E7860_zakoGen.burstLeft--;
        }

        D_800E7860_zakoGen.timer--;
    }
}

void Zako_InitGenerator_80057FF0(Zako *z, s32 type, s32 param) {
    z->flags.w |= ZAKO_FLAG_NO_FALL_KILL;

    switch (type) {
    case 0x6F:
        if (D_800EC410_game.room == ROOM_AMUSED5) {
            Zako_Kill_80051EB8(z, 0);
        }
        break;
    case 0x23:
        D_800E7860_zakoGen.slot = param;
        D_800E7860_zakoGen.mode = ZAKO_GEN_DROP;
        break;
    case 0x57:
        D_800E7860_zakoGen.slot = param;
        D_800E7860_zakoGen.mode = ZAKO_GEN_STREAM;
        break;
    case 0x2E:
    case 0x40:
    case 0x45:
        D_800E7860_zakoGen.slot = param;
        D_800E7860_zakoGen.mode = ZAKO_GEN_COPY;
        break;
    case 0x3D:
        D_800E7860_zakoGen.slot = param;
        D_800E7860_zakoGen.mode = ZAKO_GEN_BURST;
        break;
    case 0x1A:
        D_800E7860_zakoGen.live++;
        break;
    default:
        z->flags.w &= ~ZAKO_FLAG_NO_FALL_KILL;
        break;
    }
}

// ---- Hit spheres ---------------------------------------------------------

// Empty; 103 enemy handlers (ZakoAI_*) call it with (obj, obj->radius).
void Zako_EmptyStub_80058154(Zako *z, s16 radius) {
}

// Registers a hit sphere (height 0) for the zako as a type-6 collision node, facing along the zako's dir
// (Zako_ApplyKnockback_8005242C hands a hitter shape's dir to Matrix_FromDirXZ_80014824 via Zako_StartKnockback).
// Callers pass attack 0, 1, 0x201, 0x800, 0x801 or 0xB00 (Collision_UpdateAttack_800780E8 shifts a type-6 shape's
// attack << 12 into the hit body's contact word) and collFlags 0x100, 0x101 or 0x200-0x204.
CollisionShape *Zako_AddHitSphere_8005815C(Zako *z, s16 radius, s16 px, s16 py, s16 pz, s16 attack, s16 collFlags) {
    CollisionShape *shape;

    shape = Collision_AllocShape_80072280();
    if (shape != 0) {
        shape->dir = z->dir;
        shape->x = px;
        shape->y = py;
        shape->z = pz;
        shape->radius = radius;
        shape->height = 0;
        shape->attack = attack;
        shape->flags = collFlags;
        Collision_Set_80071EA4(6, shape, (CollisionOwner *)z);
    }

    return shape;
}

s32 Zako_AddHitSphereNear_80058240(Zako *z, s16 radius, s16 px, s16 py, s16 pz, s16 attack, s16 collFlags) {
    if (Zako_IsPlayerOutOfRange_8005656C(z, px, py, pz, (radius + 0x200)) != 0) {
        return 0;
    }

    return PTOI(s32, Zako_AddHitSphere_8005815C(z, radius, px, py, pz, attack, collFlags));
}

u32 Zako_PopHitResult_8005830C(Zako *z, s32 slot) {
    u32 result;

    if (SLOT(z, slot) != 0) {
        result = SLOT(z, slot)->contact >> 0x1C;
    } else {
        result = 0;
    }

    SLOT(z, slot) = 0;
    return result;
}

// Zako_AddHitSphere(obj, radius, point, attack 0xB00, 0x200): attack 0xB00 makes Player_HandleContact grab Spike (player mode 7)
void Zako_AddGrabHitSphere_80058344(s32 obj, Vec3s *point, s16 radius) {
    Zako_AddHitSphere_8005815C((Zako *)obj, radius, point->x, point->y, point->z, ATTACK_GRAB, 0x200);
}

// Zako_AddHitSphere(obj, radius, point, attack 0x800, collFlags); callers are dash / slide-until-crash spheres (0x800 is also the only attack that hurts type 0x05, ZakoAI_Type05_21_31_CheckHit)
void Zako_AddHitSphereAttack800_8005838C(s32 obj, Vec3s *point, s16 radius, s16 collFlags) {
    Zako_AddHitSphere_8005815C((Zako *)obj, radius, point->x, point->y, point->z, 0x800, collFlags);
}

// ---- Patrol paths --------------------------------------------------------

void Zako_SetPath_800583DC(Zako *z, s32 pathId) {
    EntryE7898 *entry;

    entry = &D_800E7898_zakoPaths[pathId & 0xFFFF];
    z->pathLen = entry->pointCount;
    z->path = (void *)(PTOI(s32, D_800EC410_game.zakoData)+ entry->pointsOfs);
}

s16 Zako_MoveToPathPoint_80058420(Zako *z, u8 point, s8 use3D, s16 speed) {
    SVECTOR *p;

    p = &((SVECTOR *)z->path)[point];

    if (use3D == 1) {
        return Zako_MoveToPoint_80055738(z, p->vx, p->vy, p->vz, speed);
    }

    return Zako_MoveToPoint_80055738(z, p->vx, z->posY, p->vz, speed);
}

s16 Zako_IsNearPathPoint_8005848C(Zako *z, Vec3i *pos, s32 radius, u8 point) {
    Pos8 *p = &((Pos8 *)z->path)[point];
    s32 dx = p->x - pos->x;
    s32 dz = p->z - pos->z;
    return (dx * dx + dz * dz) < (radius * radius);
}

void Zako_NextPathPoint_800584E8(Zako *z, s8 pingPong) {
    u32 flags;
    u8 idx;

    if (pingPong == 0) {
        if ((z->flags.w >> 6) & 1) {
            z->pathIdx = ((z->pathIdx + z->pathLen) - 1) % z->pathLen;
        } else {
            z->pathIdx = (z->pathIdx + 1) % z->pathLen;
        }

        return;
    }

    flags = z->flags.w;
    if ((flags >> 6) & 1) {
        idx = z->pathIdx;
        if (idx == 0) {
            z->flags.w = flags & ~0x40;
            z->pathIdx = 1;
            return;
        }

        z->pathIdx = idx - 1;
        return;
    }

    z->pathIdx++;
    if (z->pathIdx == z->pathLen) {
        z->flags.w |= ZAKO_FLAG_PATH_BACK;
        z->pathIdx = z->pathLen - 2;
    }
}

s32 Zako_FollowPath_800585F0(Zako *z, s16 speed, s8 pingPong, s8 use3D) {
    if (Zako_MoveToPathPoint_80058420(z, z->pathIdx, use3D, speed) != 0) {
        Zako_NextPathPoint_800584E8(z, pingPong);
        return 1;
    }

    return 0;
}

void Zako_WarpToPathPoint_80058658(int z, int point)
{
    int p;

    point <<= 16;
    point >>= 13;
    p = *(int *)(z + 0x90);
    p += point;
    *(int *)(z + 0x24) = *(short *)p;
    *(int *)(z + 0x28) = *(short *)(p + 0x2);
    *(int *)(z + 0x2C) = *(short *)(p + 0x4);
}

void Zako_FacePathPoint_8005868C(Zako *z, s16 idx) {
    PathPointU *pt;
    s16 *vec;
    s32 angle;

    pt = &((PathPointU *)z->path)[idx];
    vec = &z->dir.vx;
    z->dir.vx = pt->x - z->posX;
    z->dir.vy = 0;
    z->dir.vz = pt->z - z->posZ;
    VectorNormalSS(vec, vec);
    angle = Math_AngleXZ_80046360(z->dir.vx, z->dir.vz) + 0x1000;
    z->heading = angle % 0x1000;
}
