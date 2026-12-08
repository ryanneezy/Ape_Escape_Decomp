// specter_land_rooms48_4c.c: Specter Land rooms 0x48-0x4C: their enemies, mechanisms and the ride camera,
// 0x8013D000-0x801429AC, SpecterLand_RideCamFollow_8013D000 .. SpecterLand_RidePlayerUpdate_80142808 in address
// order (68 functions). One of the developers' original files, recovered from the link layout: it opens the overlay,
// at its load address; it runs to the end of the overlay's code, where the data begins. Every
// object starts 16-aligned here, so only 17 of its function starts could begin an object unseen (16-aligned, no
// padding before them); the rodata order ties 4 of them to the functions before it and the other 13 show nothing
// either way, so it is one file as far as the layout shows. The file name is ours: no string in the overlay names a
// source file. It builds in 2 parts, because no single setting of this build reproduces the whole
// file: most of it with GCC 2.8.1 -O2 -G0 -mhard-float and gas; SpecterLand_RideUpdate_8013FE4C: GCC 2.8.1 -O2 -G0
// with maspsx.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Game_PlayerInControl_8005DCA8
#define DECLARES_Mechanism_GetState_8005BB7C
#define DECLARES_Save_ProgressByte_8009648C
#define DECLARES_Sound_FindLoopHandle_80088358
#define DECLARES_Zako_AddHitSphere_8005815C
#define DECLARES_Zako_WalkToXZ_80055AC0
#define DECLARES_RotMatrixYXZ
#define DECLARES_ApplyMatrix
#include "ctx.h"
#include "zako.h"
#include "player.h"
#include "game.h"
#include "specterride.h"
#include "roomobj.h"
#include "ridecar.h"
#include "roommodel.h"
#include "pad.h"
#include "collision.h"
#include "camera.h"
#include "effect.h"
#include "card.h"
#include "sound.h"
#include "cd.h"
#include "libgte.h"
#include "libc.h"
#include "matrix.h"
#include "hud.h"

// Declared as taking 1 argument (the definition takes none): the shipped code in this file needs it.
s32 Game_PlayerInControl_8005DCA8(Game *);

// Declared as returning s32 (the definition returns s16): the shipped code in this file needs it.
s32 Mechanism_GetState_8005BB7C(s32 idx);

// Declared as returning s32 (the definition returns u32): the shipped code in this file needs it.
s32 Save_ProgressByte_8009648C(u32 idx);

// Declared as returning s32 and taking sound as s32 (the definition returns s16 and takes s16): the shipped code in
// this file needs it.
s32 Sound_FindLoopHandle_80088358(s32 sound);

// Declared as returning s32 and taking z, radius, pz, attack and collFlags as s32 (the definition returns struct
// CollisionShape * and takes Zako *, s16, s16, s16 and s16): the shipped code in this file needs it.
s32 Zako_AddHitSphere_8005815C(s32 z, s32 radius, s16 px, s16 py, s32 pz, s32 attack, s32 collFlags);

// Declared as returning void and taking targetX, targetZ and step as s16 (the definition returns s32 and takes them
// as s32): the shipped code in this file needs it.
void Zako_WalkToXZ_80055AC0(Zako *z, s16 targetX, s16 targetZ, s16 step);

// Declared as returning void and taking r as void * and m as void * (Sony's declaration in libgte.h: MATRIX
// *RotMatrixYXZ(SVECTOR *r, MATRIX *m)): the shipped code in this file needs it.
extern void RotMatrixYXZ(void *, void *);

// Declared as returning void and unprototyped (no argument conversions) (Sony's declaration in libgte.h: VECTOR
// *ApplyMatrix(MATRIX *m, SVECTOR *v0, VECTOR *v1)): the shipped code in this file needs it.
extern void ApplyMatrix();

#define ABS(x) ((x) < 0 ? -(x) : (x))

#define RND() ((u16)(D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8)

typedef struct {
    s16 x, y, z;
    s16 rx, ry, rz;
} Obj;

typedef struct {
    s16 unk0;
    s16 unk2;                           // RoomObj.unk34 of the ride (RideGetNode returns &unk32); half of it is added to the eye target y. In this overlay only SpecterLand_RideInit_8013FC00 writes it (0), and it stays 0 over full rides in rooms 0x49 and 0x4A (no RoomObj_LinkTrigger_8008BA60 call) (seen in game)
} Obj2;

typedef struct {
    u8 pad0[0x1A];
    SVECTOR prevDir;                    // 0x1A (CameraActor.lastFocusX..Z slot) last frame's view direction d; the cross product with this frame's gives the roll term
    u8 pad22[0x2C - 0x22];
    s32 roll;                           // 0x2C CameraActor.roll: eased turn term, clamped +-0x2BC
    u8 pad30[0x40 - 0x30];
    s32 yaw;                            // 0x40 CameraActor.yaw (Math_AngleXZ of the node angle, mod 0x1000)
} Cam;

typedef struct {
    #ifdef APE_NATIVE
    s16 eyeTargetX, eyeTargetY, eyeTargetZ, pad0; // eye target (scratchpad (uintptr_t)psx_scratchpad, eased toward by Camera_EaseEye_80047484)
    #else
    s16 eyeTargetX, eyeTargetY, eyeTargetZ, pad0; // eye target (scratchpad 0x1F800000, eased toward by Camera_EaseEye_80047484)
    #endif
    #ifdef APE_NATIVE
    s16 atTargetX, atTargetY, atTargetZ, pad1; // look-at target (scratchpad ((uintptr_t)psx_scratchpad + 0x8), eased toward by Camera_EaseAt_80047578)
    #else
    s16 atTargetX, atTargetY, atTargetZ, pad1; // look-at target (scratchpad 0x1F800008, eased toward by Camera_EaseAt_80047578)
    #endif
} Scr;

typedef struct {
    s16 prevPitch;                      // pitch of SE 0x50AD set last frame
    s16 pitch;                          // pitch of SE 0x50AD (0..0x1FFF), passed to Sound_SetSEPitch_80087D00
} Pair;

typedef struct Glob {
    u8 pad0[0x220];
    LinkNode *links;                        // Game.links (D_800F4410_gameHi + 0x220 = 0x800EC410 + 0x8220)
} Glob;

typedef struct { s16 p0,state,index,timer,start,end,value; } Actor;

typedef struct LinkRunInitGlob {
u8 pad0[0x214]; // 0x000
RoomObj *roomObjs;                      // Game.roomObjs (D_800F4410_gameHi + 0x214 = 0x800EC410 + 0x8214)
u8 pad218[0x228 - 0x218]; // 0x218
Mechanism *mechanisms;               // Game.mechanisms (0x8228)
} LinkRunInitGlob;

void ZakoAI_Type60_UpdateDebris_8013F618(void);
s32 SpecterLand_RideGetNode_8013FA8C(void **outNode, void **outUnk32);
s32 SpecterLand_RideStep_80140430(RoomObj *o);
s32 SpecterLand_RideFall_801408CC(RoomObj *self);
// Called through a cast where the bytes need it: calls that pass 1 argument.
s32 SpecterLand_RideFallStep_80140988(void);
s32 SpecterLand_RideReadMarkers_801409E8(RoomObj *obj, s32 *out);

// ---- Specter Land ---------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
ZakoDebris D_80142C40_type60Debris[16];
RideSndLoop D_801434C0_rideLoopSE_50AD;
RideSndLoop D_801434C4_rideLoopSE_50AE;
RideSndLoop D_801434C8_boardSE;
extern RideCar D_800E7940_rideCar;
extern Pair D_800B4E70_rideSEPitch;
s16 D_801434CC_crashed;
s16 D_801434CE_crashPitch;
s16 D_801434D0_crashRoll;
short D_801434D2_noHop;
extern s32 D_800E7958_rideCarPitch;
s16 D_80142C3C_vibeStrength;
s16 D_80142C3E_vibeLength;
extern s32 D_800E7948_rideCarOffY;

// Follow camera while riding (Game.playerMode == 2 in rooms 0x48-0x4C, Camera_IsSpecterLandRide_8004A960; called from Camera_UpdateFollow_800482E0): eases the look-at point toward d/4 ahead of the ride's current path node (0x12C up) and the eye toward d/3 behind it (0x226 up), d being the node's rotated direction; the roll eases with the turn, clamped +-0x2BC.
void SpecterLand_RideCamFollow_8013D000(Cam *cam) {
    #ifdef APE_NATIVE
    Scr *sc = (Scr *)(uintptr_t)psx_scratchpad;
    #else
    Scr *sc = (Scr *)0x1F800000;
    #endif
    SVECTOR v;
    SVECTOR ang;
    SVECTOR d;
    MATRIX m;
    Obj *a;
    Obj2 *b;
    s32 t;
    s32 x;

    SpecterLand_RideGetNode_8013FA8C((void **)&a, (void **)&b);
    v.vx = a->rx;
    v.vy = a->ry;
    v.vz = a->rz;
    VectorNormalSS(&v, &v);
    t = Math_AngleXZ_80046360(-a->rx, -a->rz) + 0x1000;
    cam->yaw = t % 0x1000;
    ang.vx = -(a->rx << 12) / 36000;
    ang.vy = -(a->ry << 12) / 36000;
    ang.vz = -(a->rz << 12) / 36000;
    RotMatrixZYX(&ang, &m);
    Matrix_RotateY_80014770(0x400, &m);
    d.vx = 0;
    d.vy = 0;
    d.vz = -0x1000;
    ApplyMatrixSV(&m, &d, &d);
    sc->atTargetX = a->x + d.vx / 4;
    sc->atTargetY = a->y + d.vy / 3 - 0x12C;
    sc->atTargetZ = a->z + d.vz / 4;
    Camera_EaseAt_80047578((CameraActor *)cam, 4, 2, 4);
    sc->eyeTargetX = a->x - d.vx / 3;
    sc->eyeTargetY = a->y - d.vy / 3 - 0x226;
    sc->eyeTargetY += b->unk2 / 2;
    sc->eyeTargetZ = a->z - d.vz / 3;
    Camera_EaseEye_80047484((CameraActor *)cam, 2, 4, 2);
    x = -((d.vz * cam->prevDir.vx - d.vx * cam->prevDir.vz) >> 12) / 8;
    x = (x < -10) ? -10 : (x > 10) ? 10 : x;
    cam->roll = cam->roll * 7 / 8 + x;
    cam->roll = (cam->roll < -0x2BC) ? -0x2BC : (cam->roll > 0x2BC) ? 0x2BC : cam->roll;
    cam->prevDir = d;
}

// ---- Zako type 0x0D -------------------------------------------------------

void ZakoAI_Type0D_MoveShot_8013D374(Zako *z) {
    SVECTOR pos;

    if (z->unk8F != 0) {
        z->unk8F++;
        z->unkBC += z->velX;
        z->unkBE += z->velY;
        z->unkC0 += z->velZ;
        pos.vx = z->unkBC;
        pos.vy = z->unkBE;
        pos.vz = z->unkC0;
        Effect_SpawnPuffStill_8006D5C8((struct PuffBytes *)&pos);
        z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x50, pos.vx, pos.vy, pos.vz, z->attack, z->collFlags);

        if (z->unk8F >= 0x33) {
            z->unk8F = 0;
        }
    }
}

void ZakoAI_Type0D_FireShot_8013D444(Zako *z) {
    if (!((z->flags.w >> 2) & 1)) {
        if ((z->anim == 2) && (z->animFrame == z->animTable[z->anim].start + 7)) {
            z->velX = (z->dir.vx * 15) >> 11;
            z->velY = (z->dir.vy * 15) >> 11;
            z->velZ = (z->dir.vz * 15) >> 11;
            z->unkBC = z->posX + (z->velX * 2);
            z->unkBE = z->posY + (z->velY * 2);
            z->unkC0 = z->posZ + (z->velZ * 2);
            Obj_PlaySE_80055424(z, 0x4D);
            z->unk8F = 1;
            z->flags.w |= 1;
        }
    }
}

// Called through a cast where the bytes need it: calls that pass no arguments.
s32 ZakoAI_Type0D_PlayerInRange_8013D540(Zako *z) {
    return Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, z->searchRadius) == 0;
}

void ZakoAI_Type0D_StartAttack_8013D574(Zako *z) {
    if (((int (*)(void))ZakoAI_Type0D_PlayerInRange_8013D540)() != 0) {
        z->state = ZAKO_T0D_STATE_ATTACK;
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
        Obj_PlaySE_80055424(z, SE_ZAKO_START_ATTACK);
        z->unk8F = 0;
    }
}

void ZakoAI_Type0D_AimAtPlayer_8013D5C8(Zako *z) {
    SVECTOR *dir;

    z->dir.vx = D_800EC2A0_player.posX - z->posX;
    z->dir.vy = D_800EC2A0_player.posY - z->posY;
    z->dir.vz = D_800EC2A0_player.posZ - z->posZ;
    dir = &z->dir;
    VectorNormalSS(dir, dir);
}

// ZAKO type 0x0D (level 27): sits 0xC8 above its spawn, aims at Spike and fires a shot (SE 0x62 windup, SE 0x4D) that travels for 0x32 frames.
void ZakoAI_Type0D_Update_8013D630(Zako *z) {
    s32 state;
    s32 anim;
    s32 countdown;
    s16 y;

    if (!z->flags.bits.init) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->radius = 0x3C;
        z->attack = 0x201;
        z->collFlags = -0x7DFE;
        z->height = 0x64;
        z->hitAnim = 3;
        z->drops = 5;
        z->countdown = 0;
        z->anim = 0;
        y = z->homeY - 0xC8;
        z->homeY = y;
        z->posY = y;
        z->flags.bits.rotMode = ZAKO_ROT_MODE_DIR;
        z->animFrame = z->animTable[0].start;
        z->flags.bits.init = 1;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    ZakoAI_Type0D_AimAtPlayer_8013D5C8(z);
    state = z->state;
    switch (state) {
    case ZAKO_T0D_STATE_WAIT:
        if (z->countdown == 0) {
            ZakoAI_Type0D_StartAttack_8013D574(z);
        }

        if (z->animFrame >= z->animTable[z->anim].end) {
            countdown = z->countdown;
            if (countdown != 0) {
                z->countdown = countdown - 1;
            }
        }
        break;
    case ZAKO_T0D_STATE_ATTACK:
        ZakoAI_Type0D_FireShot_8013D444(z);
        anim = z->anim;
        if (z->animFrame >= z->animTable[anim].end) {
            if (anim == state) {
                z->state = ZAKO_T0D_STATE_WAIT;
                z->anim = 0;
                z->animFrame = z->animTable[0].start;
                z->countdown = 5;
            } else {
                z->anim = state;
                z->animFrame = z->animTable[2].start;
            }
        }
        break;
    }

    ZakoAI_Type0D_MoveShot_8013D374(z);
    Zako_PlayCycleSE_80054240(z);
}

// ---- Zako type 0x47 -------------------------------------------------------

// ZAKO type 0x47 (level 27): waits at home y + 0x32 (0x32 below home, y grows down); when Spike is below home (by less than 0x800) and it sees him it chases him with a sine bob for 40-59 frames, or until its hit sphere touches a body (SE 0x70/0x71), then returns home. The room 0x33 test is shared with Trick Castle's copy (identical C body).
void ZakoAI_Type47_Update_8013D810(Zako *a) {
    s32 d;

    if (((a->flags.w >> 3) & 1) == 0) {
        a->shadowSize = 0x32;
        a->turnSpeed = 0x71;
        a->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 1;
        a->orbitAngle = 0;
        a->attack = 0;
        a->size = 6;
        a->drops = 0;
        a->posY = a->homeY + 0x32;
        Zako_InitOrbit_80055F3C(a, 0x12);
        a->anim = 1;
        a->animFrame = a->animTable[1].start;
        a->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(a, a->radius);

    switch (a->state) {
    case ZAKO_T47_STATE_WAIT:
        if (D_800EC410_game.room != ROOM_CASTLE7 || D_800E78A2_zakoGenTrigger == 1) {
            if (a->homeY < D_800EC2C8_playerPosY && D_800EC2C8_playerPosY - a->homeY < 0x800) {
                if (Zako_SeesPlayer_800567D8(a, 0x168, -0x1000, 0x400) != 0) {
                    a->state = ZAKO_T47_STATE_CHASE;
                    a->anim = 0;
                    a->animFrame = a->animTable[0].start;
                    D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
                    Obj_Countdown_800558AC(a, ((u32)(((D_800AE9D2_rand2 & 0xFFFF) >> 8) * 5) >> 6) + 0x28);
                }
            }
        }
        break;
    case ZAKO_T47_STATE_CHASE:
        Zako_ChasePlayer_80055C20(a, 0x12);
        a->orbitAngle = (a->orbitAngle + 0xAA) % 0x1000;
        {
            s32 t = a->posY + 0x100;
            d = (D_800EC2C8_playerPosY - t) >> 3;
        }

        if (ABS(d) > 0x32) {
            d = (d > 0) ? 0x32 : -0x32;
        }

        a->velY = d + ((rsin(a->orbitAngle) * 30) >> 12);
        Obj_ApplyVelocity_80055510(a);

        if (Zako_PopHitResult_8005830C(a, 0) != CONTACT_ATTACK_LANDED) {
            a->hit[0] = Zako_AddHitSphereNear_80058240(a, 0x32, a->posX, a->posY, a->posZ, a->attack, a->collFlags);

            if (a->animFrame == a->animTable[a->anim].start) {
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                if ((D_800AE9D0_rand1 >> 8) & 1) {
                    Obj_PlaySE_80055424(a, 0x70);
                } else {
                    Obj_PlaySE_80055424(a, 0x71);
                }
            }

            if (Obj_Countdown_800558AC(a, -1) != 0) {
                break;
            }
        }

        a->state = ZAKO_T47_STATE_RETURN;
        break;
    case ZAKO_T47_STATE_RETURN:
        d = (a->homeY - a->posY) >> 2;
        if (Math_InSquareXZ_80056E9C(a->homeX - a->posX, a->homeZ - a->posZ, 0x32) != 0 && ABS(d) < 0x14) {
            a->state = ZAKO_T47_STATE_WAIT;
            a->anim = 1;
            a->velY = 0;
            a->posY = a->homeY + 0x32;
            a->animFrame = a->animTable[1].start;
            break;
        }

        Zako_WalkToXZ_80055AC0(a, a->homeX, a->homeZ, 0x12);
        a->orbitAngle = (a->orbitAngle + 0xAA) % 0x1000;

        if (ABS(d) > 0x14) {
            d = (d > 0) ? 0x14 : -0x14;
        }

        a->velY = d + ((rsin(a->orbitAngle) * 30) >> 12);
        Obj_ApplyVelocity_80055510(a);
        break;
    }
}

// ---- Zako types 0x35, 0x62 ------------------------------------------------

// ZAKO types 0x35 and 0x62: stands turning toward Spike; removed once progress byte 5 reaches 5, or in room 0x4C once spawn entry 6's state reaches 5.
void ZakoAI_Type35_62_Update_8013DC1C(Zako *self) {
    if (((self->flags.w >> 3) & 1) == 0) {
        self->shadowSize = 0x64;
        self->turnSpeed = 0x5B;
        self->anim = 0;
        self->flags.w &= ~ZAKO_FLAG_HITTABLE;
        self->animFrame = self->animTable[0].start;
        self->flags.w |= ZAKO_FLAG_INIT;
    }

    if ((Save_ProgressByte_8009648C(5) >= 5) ||
        ((Mechanism_GetState_8005BB7C(6) >= 5) && (D_800EC410_game.room == ROOM_AMUSED5))) {
        Zako_Kill_80051EB8(self, 0);
    } else {
        Zako_TurnToPlayer_8005698C(self);
    }
}

// ---- Zako type 0x55 -------------------------------------------------------

// ZAKO type 0x55: at setup warps to path point 0 and faces point 1; monkeySignal 1 plays anim 4 and SE 0x77 and, in state 1 only, spawns a type 0x6F 0x190 up and ahead; signal 3 plays anim 3 unless it is in state 1.
void ZakoAI_Type55_Update_8013DCE4(Zako *z) {
    s32 pos[3];
    s32 anim;

    if (!((z->flags.w >> 3) & 1)) {
        z->attack = 0;
        // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
        z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
        z->shadowSize = 0;

        if (z->pathLen != 0) {
            Zako_WarpToPathPoint_80058658(PTOI(int, z), 0);
            Zako_FacePathPoint_8005868C(z, 1);
        }

        z->anim = 2;
        z->animFrame = z->animTable[2].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);

    switch (z->monkeySignal) {
    case ZAKO_SIGNAL_MONKEY_ENTER_NODE:
        if (z->state == ZAKO_T55_STATE_CLOSED) {
            pos[0] = z->posX + ((z->dir.vx * 25) >> 9);
            pos[1] = z->posY - 0x190;
            pos[2] = z->posZ + ((z->dir.vz * 25) >> 9);
            Zako_SpawnType_80056BE4(0x6F, PTOI(s32, pos), z->slot);
        }

        Zako_SetStateAnim_80056E70(z, 2, 4);
        Obj_PlaySE_80055424(z, 0x77);
        break;
    case ZAKO_SIGNAL_MONKEY_IN_PLACE:
        if (z->state != ZAKO_T55_STATE_CLOSED) {
            Zako_SetStateAnim_80056E70(z, 2, 3);
        }
        break;
    }

    z->monkeySignal = 0;

    if (z->state == ZAKO_T55_STATE_OPEN) {
        anim = z->anim;
        if (z->animFrame >= z->animTable[anim].end) {
            switch (anim) {
            case 1:
            case 3:
                z->state = ZAKO_T55_STATE_CLOSED;
                z->anim = 2;
                z->animFrame = z->animTable[2].start;
                break;
            case 4:
                z->anim = 1;
                z->animFrame = z->animTable[1].start;
                break;
            }
        }
    }
}

// ---- Zako type 0x6F -------------------------------------------------------

void ZakoAI_Type6F_SpawnEffect2B_8013DEEC(Zako *z, s32 count) {
    s32 n;

    n = count;
    if (n > 0) {
        do {
            Zako_SpawnEffect_80057524(z, 0x2B, 0, 0, 0);
            n -= 1;
        } while (n > 0);
    }
}

void ZakoAI_Type6F_Die_8013DF40(Zako *z) {
    z->state = ZAKO_T6F_STATE_HIT;
    z->anim = 1;
    z->animFrame = z->animTable[1].start;
    Obj_TurnToward_8005687C(z, (D_800EC2A0_player.posX - z->posX), (D_800EC2A0_player.posZ - z->posZ), 0, 0x1000);
    Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
    Sound_PlaySE_800878D0(0x5F);
    Sound_PlaySE_800878D0(0x15);
    Obj_PlaySE_80055424(z, 0xB6);
}

s32 ZakoAI_Type6F_CheckHit_8013DFEC(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        ZakoAI_Type6F_Die_8013DF40(z);
    } else if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        ZakoAI_Type6F_Die_8013DF40(z);
        z->drops = ZAKO_DROPS_NONE;
    } else {
        return 0;
    }

    return 1;
}

void ZakoAI_Type6F_CirclePlayer_8013E05C(Zako *z) {
    s32 dist;
    s32 ang;
    s32 rad;
    s32 scale;
    s32 base;

    dist = Math_AngleXZ_80046360(z->posX - D_800EC2A0_player.posX, z->posZ - D_800EC2A0_player.posZ);
    ang = rsin(z->orbitAngle) / 32;

    if (z->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(z, 0x28, 0x14, 0);
    }

    rad = (dist + 0x200) % 4096;
    scale = ang + 0x12C;
    Zako_WalkToXZ_80055AC0(z,
                  D_800EC2A0_player.posX + ((rcos(rad) * scale) >> 12),
                  D_800EC2A0_player.posZ + ((rsin(rad) * scale) >> 12),
                  z->unkA8 >> 3);
    Zako_StepOrbitAngle_80055A08(z, 0x10);
    base = z->posY + 0xB4;
    z->velY = (D_800EC2A0_player.posY - base - ang) >> 3;
    Obj_ApplyVelocity_80055510(z);
}

void ZakoAI_Type6F_ResetWhenAway_8013E1B4(Zako *z) {
    if (z->flags.w & 1) {
        if (Player_WithinXZ_80057114(z->homeX, z->homeZ, z->searchRadius) == 0) {
            z->flags.w &= ~1;
        }
    }
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type6F_UpdatePlaced_8013E214(Zako *a) {
    if (((a->flags.w >> 3) & 1) == 0) {
        a->shadowSize = 0x32;
        a->turnSpeed = 0x2D;
        a->radius = 0x78;
        a->height = 0x96;
        a->size = 0;
        a->countdown = 0;
        a->drops = 1;
        a->flags.w &= ~ZAKO_FLAG_HITTABLE;
        a->flags.w &= ~1;
        Zako_DisableCollision_80051E54(a);
        a->anim = 2;
        a->state = ZAKO_T6F_STATE_WAIT;
        a->animFrame = a->animTable[2].start;
        a->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(a, a->radius);
    ZakoAI_Type6F_ResetWhenAway_8013E1B4(a);

    switch (a->state) {
    case ZAKO_T6F_STATE_WAIT:
        Zako_TurnToPlayer_8005698C(a);

        if (!(a->flags.w & 1)) {
            if (Zako_IsPlayerOutOfRange_8005656C(a, a->homeX, a->posY, a->homeZ, a->searchRadius) == 0) {
                a->state = ZAKO_T6F_STATE_PRE_GROW;
                Obj_Countdown_800558AC(a, 0x28);
                a->flags.w |= 1;
            }
        }
        break;
    case ZAKO_T6F_STATE_PRE_GROW:
        Zako_TurnToPlayer_8005698C(a);
        ZakoAI_Type6F_SpawnEffect2B_8013DEEC(a, 1);

        if (a->countdown != 0) {
            if (--a->countdown == 1) {
                a->state = ZAKO_T6F_STATE_GROW;
                Obj_Countdown_800558AC(a, 8);
            }
        }
        break;
    case ZAKO_T6F_STATE_GROW:
        Zako_TurnToPlayer_8005698C(a);
        ZakoAI_Type6F_SpawnEffect2B_8013DEEC(a, 2);
        a->size = (8 - a->countdown) / 2;

        if (Obj_Countdown_800558AC(a, -1) == 0) {
            a->state = ZAKO_T6F_STATE_CIRCLE;
            a->size = 4;
            Zako_EnableCollision_80051DEC(a);
            a->unkA8 = 0;
            a->orbitAngle = 0;
            a->flags.w |= 0x10000;
            Obj_PlaySE_80055424(a, 0xB5);
            Obj_Countdown_800558AC(a, 0xF0);
        }
        break;
    case ZAKO_T6F_STATE_CIRCLE:
        ZakoAI_Type6F_CirclePlayer_8013E05C(a);
        ZakoAI_Type6F_SpawnEffect2B_8013DEEC(a, 2);

        if (ZakoAI_Type6F_CheckHit_8013DFEC(a) == 0) {
            a->hit[0] = Zako_AddHitSphereNear_80058240(a, 0xAA, a->posX, a->posY, a->posZ, 1, 0x201);

            if (Obj_Countdown_800558AC(a, -1) == 0) {
                a->state = ZAKO_T6F_STATE_WAIT;
                Obj_Countdown_800558AC(a, 0x28);
                a->size = 0;
                a->posX = a->homeX;
                a->posY = a->homeY;
                a->posZ = a->homeZ;
                Zako_DisableCollision_80051E54(a);
            }
        }
        break;
    case 5:
        break;
    case ZAKO_T6F_STATE_HIT:
        ZakoAI_Type6F_SpawnEffect2B_8013DEEC(a, 2);

        if (a->animFrame >= a->animTable[a->anim].end) {
            Zako_Kill_80051EB8(a, 1);
            Zako_DropItems_8005218C(a);
        }
        break;
    }
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type6F_UpdateSpawned_8013E52C(Zako *a) {
    if (((a->flags.w >> 3) & 1) == 0) {
        a->shadowSize = 0x32;
        a->turnSpeed = 0x2D;
        a->radius = 0x78;
        a->height = 0x96;
        a->size = 0;
        a->countdown = 0;
        a->drops = 1;
        a->flags.w &= ~ZAKO_FLAG_HITTABLE;
        a->size = 4;
        a->flags.w |= 0x10000;
        a->unkA8 = 0;
        a->orbitAngle = 0;
        a->dir = D_800E6A20_zako[a->parent].dir;
        a->heading = D_800E6A20_zako[a->parent].heading;
        Obj_PlaySE_80055424(a, 0xB5);
        Obj_Countdown_800558AC(a, 0x14);
        a->anim = 2;
        a->state = ZAKO_T6F_STATE_SPAWN_WAIT;
        a->animFrame = a->animTable[2].start;
        a->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(a, a->radius);

    switch (a->state) {
    case ZAKO_T6F_STATE_SPAWN_WAIT:
        ZakoAI_Type6F_SpawnEffect2B_8013DEEC(a, 2);

        if (Obj_Countdown_800558AC(a, -1) == 0) {
            a->state = ZAKO_T6F_STATE_CIRCLE;
            Obj_Countdown_800558AC(a, 0xF0);
        }
        break;
    case ZAKO_T6F_STATE_CIRCLE:
        ZakoAI_Type6F_CirclePlayer_8013E05C(a);
        ZakoAI_Type6F_SpawnEffect2B_8013DEEC(a, 2);

        if (ZakoAI_Type6F_CheckHit_8013DFEC(a) == 0) {
            a->hit[0] = Zako_AddHitSphereNear_80058240(a, 0xAA, a->posX, a->posY, a->posZ, 1, 0x201);

            if (Obj_Countdown_800558AC(a, -1) == 0) {
                Zako_Kill_80051EB8(a, 0);
            }
        }
        break;
    case ZAKO_T6F_STATE_HIT:
        ZakoAI_Type6F_SpawnEffect2B_8013DEEC(a, 2);

        if (a->animFrame >= a->animTable[a->anim].end) {
            Zako_Kill_80051EB8(a, 1);
            Zako_DropItems_8005218C(a);
        }
        break;
    }
}

// ZAKO type 0x6F: a flier that circles Spike for 0xF0 frames with a hit sphere, trailing effect 0x2B. Room 0x4C uses the spawned form (from type 0x55), other rooms the placed form that appears when Spike comes in range.
void ZakoAI_Type6F_Update_8013E7A4(void) {
    if (D_800EC410_game.room == ROOM_AMUSED5) {
        ((void (*)(void))ZakoAI_Type6F_UpdateSpawned_8013E52C)();
    } else {
        ((void (*)(void))ZakoAI_Type6F_UpdatePlaced_8013E214)();
    }
}

// ---- Zako type 0x0F -------------------------------------------------------

s32 ZakoAI_Type0F_CanDrop_8013E7F4(Zako *z) {
    s32 ret;
    s16 groundY;

    groundY = Zako_GetGroundY_80056C78(z, 0, 0, 0);
    ret = 0;

    if (D_800EC2C8_playerPosY <= groundY) {
        if (D_800EC2C8_playerPosY > z->posY) {
            ret = Player_WithinXZ_80057114(z->homeX, z->homeZ, 0x600) != 0;
        }
    }

    return ret;
}

void ZakoAI_Type0F_Circle_8013E86C(Zako *z) {
    s16 angle;
    s32 s;
    s32 c;

    angle = (z->orbitAngle + 0x22) % 0x1000;
    z->orbitAngle = angle;
    s = (rcos(angle) * z->areaRadius) >> 12;
    z->velX = z->homeX + s - z->posX;
    c = (rsin(z->orbitAngle) * z->areaRadius) >> 12;
    z->velY = z->homeY - z->posY;
    z->velZ = z->homeZ + c - z->posZ;
    Zako_SetMoveDir_80055544(z, &z->velX, 0x3C, 0);
    Zako_WalkOnGround_80056364(z, 0x40);
}

void ZakoAI_Type0F_ResetWhenFar_8013E948(Zako *z) {
    u16 frame;

    if ((Player_WithinXZ_80057114(z->homeX, z->homeZ, 0xA00) == 0) && ((z->flags.w >> 2) & 1)) {
        z->state = ZAKO_T0F_STATE_WAIT;
        z->anim = 0;
        frame = z->animTable[0].start;
        z->posX = z->homeX;
        z->posY = z->homeY + 0x100;
        z->posZ = z->homeZ;
        z->animFrame = frame;
    }
}

void ZakoAI_Type0F_HitCheck_8013E9C8(Zako *z) {
    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        z->state = ZAKO_T0F_STATE_ATTACK_LANDED;
        z->anim = 3;
        z->animFrame = z->animTable[3].start;
        Obj_PlaySE_80055424(z, 0x51);
    } else {
        z->hit[0] = Zako_AddHitSphereNear_80058240(z, 0x96, z->posX,
            (z->posY - (z->height >> 1)),
            z->posZ, z->attack, z->collFlags);
    }
}

// ZAKO type 0x0F (level 27): starts at spawn y + 0x100; when Spike is below it (CanDrop) it drops (velY 4, +6 per frame) until Zako_MoveAboveGround reports ground (SE 0xA2), then circles home; resets when Spike is beyond 0xA00.
void ZakoAI_Type0F_Update_8013EA6C(Zako *obj) {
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
        if (ZakoAI_Type0F_CanDrop_8013E7F4(obj)) {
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
        ZakoAI_Type0F_HitCheck_8013E9C8(obj);
        ZakoAI_Type0F_Circle_8013E86C(obj);
        ZakoAI_Type0F_ResetWhenFar_8013E948(obj);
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

// ---- Zako type 0x18 -------------------------------------------------------

void ZakoAI_Type18_EmergeEffect_8013ECA8(Zako *z, s32 step) {
    SVECTOR pos;

    pos.vx = z->posX;
    pos.vy = (z->posY - step * 11) - 0xC8;
    pos.vz = z->posZ;
    Effect_Spawn_80069918(0x2D, &pos);
}

void ZakoAI_Type18_AttackHit_8013ED00(Zako *z, s32 parent) {
    s32 frame;

    frame = z->animFrame - z->animTable[z->anim].start;
    if (frame == 0x2A) {
        Obj_PlaySE_80055424(z, 0x1A);
    }

    if (!(z->flags.w & 1) && (frame >= 0x30) && (frame < 0x36)) {
        if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
            z->flags.w |= 1;
            return;
        }

        z->hit[0] = Zako_AddHitSphere_8005815C(parent, 0x12C,
            (z->posX + ((z->dir.vx * 25) >> 9)),
            (z->posY - 0xC8),
            (s16) (z->posZ + ((z->dir.vz * 25) >> 9)), 1, 0x203);
    }
}

void ZakoAI_Type18_CheckRange_8013EE30(Zako *z, Zako *parent) {
    Player *pl = &D_800EC2A0_player;
    s32 dx, dz, d, near;

    dx = pl->posX - z->posX;
    dz = pl->posZ - z->posZ;
    d = dx * dx + dz * dz;
    if (d > 0x240000 || parent->life == 0) {
        z->state = ZAKO_T18_STATE_VANISH;
        z->unk8F = 0;
        return;
    }

    near = 0x40000;
    if (z->state != ZAKO_T18_STATE_ATTACK && d < near) {
        z->state = ZAKO_T18_STATE_ATTACK;
        z->anim = 2;
        z->animFrame = z->animTable[2].start;
        z->flags.w &= ~1;
        z->flags.w &= ~0x10000;
    }
}

void ZakoAI_Type18_Fly_8013EEF4(Zako *z, s32 rampFlag, s32 chase) {
    if ((z->flags.h[1] & 1) == rampFlag) {
        Zako_StepSpeedRamp_80056DE4(z, 0x32, 0xA, 0);
    }

    if (chase != 0) {
        Zako_WalkToXZ_80055AC0(z, (s16)D_800EC2A0_player.posX, (s16)D_800EC2A0_player.posZ, ((u16)z->unkA8 << 0x10) >> 0x13);
        z->velY = (D_800EC2A0_player.posY - z->posY) >> 2;
    } else {
        z->velY = 0;
        z->turnLeft = 0;
    }

    Obj_ApplyVelocity_80055510(z);
}

void ZakoAI_Type18_EmergeModels_8013EF94(Zako *z) {
    s32 frame;
    s32 end;

    end = z->animTable[z->anim].end;
    frame = z->animFrame;
    if (frame == end - 0xA) {
        Zako_SetTypeModel_80052058(z, 0xB1);
    } else if (frame == end - 8) {
        Zako_SetTypeModel_80052058(z, 0x18);
    } else if (frame == end - 2) {
        Zako_SetTypeModel_80052058(z, 0xB3);
    }
}

// ZAKO type 0x18: comes out of its type-0x60 spawner (models 0xB2, 0xB1, 0x18, 0xB3, then 0xB0, with effect 0x2D each frame), flies at Spike, attacks when within 0x200 (SE 0x1A, hit sphere 0x12C), and after the attack, or when Spike is beyond 0x600 or the spawner's life is 0, steps through models 0xB0-0xB2 and is killed, which re-arms the spawner.
void ZakoAI_Type18_Update_8013EFF8(Zako *actor) {
    s32 state;
    Zako *other;
    u8 tmp;
    s32 phase;
    s32 frame;

    other = &D_800E6A20_zako[actor->parent];

    if (!((actor->flags.w >> 3) & 1)) {
        actor->shadowSize = 0x32;
        actor->turnSpeed = 0x44;
        actor->state = ZAKO_T18_STATE_EMERGE;
        actor->anim = 0;
        actor->animFrame = actor->animTable[0].start;
        Zako_SetTypeModel_80052058(actor, 0xB2);
        actor->posX = other->posX;
        actor->posZ = other->posZ;
        actor->posY = other->posY - 0x96;
        actor->unk8F = 0;
        actor->size = 0xA;
        Obj_TurnToward_8005687C(actor,
                      (D_800EC2A0_player.posX - actor->posX),
                      (D_800EC2A0_player.posZ - actor->posZ),
                      0, 0x1000);
        Obj_PlaySE_80055424(actor, 0xB6);
        actor->flags.w |= ZAKO_FLAG_INIT;
    }

    state = actor->state;
    switch (state) {
    case ZAKO_T18_STATE_EMERGE:
        Zako_TurnToPlayer_8005698C(actor);
        tmp = actor->unk8F;
        actor->unk8F = tmp + 2;
        ZakoAI_Type18_EmergeEffect_8013ECA8(actor, (u8) (tmp + 1));
        ZakoAI_Type18_EmergeModels_8013EF94(actor);

        if (actor->animFrame >= actor->animTable[actor->anim].end) {
            actor->state = ZAKO_T18_STATE_CHASE;
            actor->anim = state;
            frame = actor->animTable[1].start;
            actor->unkA8 = 0;
            actor->flags.w |= 0x10000;
            actor->animFrame = frame;
            ((void (*)(Zako *, s32, s32))Obj_Countdown_800558AC)(actor, 0x14, frame);
            Zako_SetTypeModel_80052058(actor, 0xB0);
        }
        break;
    case ZAKO_T18_STATE_CHASE:
        ZakoAI_Type18_Fly_8013EEF4(actor, 1, 1);
        ZakoAI_Type18_CheckRange_8013EE30(actor, other);
        break;
    case ZAKO_T18_STATE_ATTACK:
        if (actor->unkA8 != 0) {
            ZakoAI_Type18_Fly_8013EEF4(actor, 0,
                          actor->animFrame < actor->animTable[actor->anim].start + 0x2A);
        } else {
            Zako_TurnToPlayer_8005698C(actor);
        }

        ZakoAI_Type18_AttackHit_8013ED00(actor, PTOI(s32, other));
        ZakoAI_Type18_CheckRange_8013EE30(actor, other);

        if (actor->animFrame >= actor->animTable[actor->anim].end) {
            actor->state = ZAKO_T18_STATE_VANISH;
            actor->anim = 1;
            actor->animFrame = actor->animTable[1].start;
        }
        break;
    case ZAKO_T18_STATE_VANISH:
        phase = (actor->unk8F + 1) % 4;
        actor->unk8F = phase;

        switch ((u8) phase) {
        case 0:
            actor->size = 0xA;
            Zako_SetTypeModel_80052058(actor, 0xB0);
            break;
        case 1:
            Zako_SetTypeModel_80052058(actor, 0xB1);
            break;
        case 2:
            Zako_SetTypeModel_80052058(actor, 0xB2);
            break;
        case 3:
            Zako_Kill_80051EB8(actor, 0);
            other->flags.w |= 1;
            break;
        }
        break;
    }
}

// ---- Zako type 0x60 -------------------------------------------------------

void ZakoAI_Type60_InitDebris_8013F380(void) {
    s32 i;
    s16 scale;
    s16 mode;

    if (Zako_AddFrameHook_800575A8(&ZakoAI_Type60_UpdateDebris_8013F618) == 1) {
        i = 0;
        scale = 0x1000;
        mode = 3;

        for (; i < 0x10; i++) {
            Zako_SetTypeModel_80052058((Zako *)&D_80142C40_type60Debris[i], 0xB5);
            Zako_GetAnimTable_800520C8((Zako *)&D_80142C40_type60Debris[i], 0xB5);
            D_80142C40_type60Debris[i].animFrame = 0;
            D_80142C40_type60Debris[i].unk62 = 0;
            D_80142C40_type60Debris[i].unk60 = 0;
            D_80142C40_type60Debris[i].unk64 = scale;
            D_80142C40_type60Debris[i].unk66 = mode;
        }
    }
}

void ZakoAI_Type60_BurstDebris_8013F418(Zako *s) {
    ZakoDebris *p;
    s32 i;

    for (i = 0; i < 16; i++) {
        p = &D_80142C40_type60Debris[i];
        p->posX = s->posX;
        p->posY = s->posY;
        p->posZ = s->posZ;
        p->velX = (RND() - 128) / 8;
        p->velZ = (RND() - 128) / 8;
        p->velY = -RND() / 5 - 32;
        p->spinX = ((RND() & 0xF) * 4096) / 360;
        p->spinY = ((RND() & 0xF) * 4096) / 360;
        p->spinZ = ((RND() & 0xF) * 4096) / 360;
        p->rotZ = 0;
        p->rotY = 0;
        p->rotX = 0;
        p->life = 30;
        p->owner = s->slot;
        p->floorY = s->posY - 50;
        p->scale = 4096 / (i % 4 + 1);
    }
}

void ZakoAI_Type60_UpdateDebris_8013F618(void) {
    VECTOR scale;
    SVECTOR pos;
    ZakoDebris *base;
    ZakoDebris *p;
    s32 i;
    s16 s;

    base = D_80142C40_type60Debris;

    for (i = 0; i < 16; i++) {
        p = &base[i];
        if (p->life == 0) {
            continue;
        }

        p->life--;
        p->posX += p->velX;
        p->posY += p->velY;
        p->posZ += p->velZ;
        p->velY += 7;

        if (p->floorY < p->posY) {
            p->posY = p->floorY;
            p->velY = -(p->velY / 2);
            pos.vx = p->posX;
            pos.vy = p->posY;
            pos.vz = p->posZ;
        }

        p->rotX = (p->rotX + p->spinX) % 4096;
        p->rotY = (p->rotY + p->spinY) % 4096;
        p->rotZ = (p->rotZ + p->spinZ) % 4096;

        if (Obj_IsOffscreen_80051430((VECTOR *)&p->posX, 0, 0) == 0) {
            RotMatrixYXZ(&p->rotX, p->boneMats);
            s = p->scale;
            scale.vz = s;
            scale.vy = s;
            scale.vx = s;
            ScaleMatrix(p->boneMats, &scale);
            Model_PoseBones_800157A0((SkinnedModel *)p, 3);
            Model_ProjectVerts_80016A80((SkinnedModel *)p);
            Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (SkinnedModel *)p);
        }
    }
}

void ZakoAI_Type60_CheckHit_8013F818(Zako *z) {
    if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        if ((Collision_GetShape_800721D0((u16)z->contact & CONTACT_NODE_MASK)->attack & 0xFF00) != 0xD00) {
            Obj_PlaySE_80055424(z, 0x15);
            ZakoAI_Type60_BurstDebris_8013F418(z);
            Zako_Defeat_80051F3C(z);
            Obj_PlaySE_80055424(z, 0x69);
            z->life = 0;
        }
    }
}

// ZAKO type 0x60 (level 27): when Spike is within 0x600 (xz) it plays anim 1 and at its end spawns a type 0x18, then waits until the 0x18 re-arms it (flag bit 0). It is set up with life 6, but any attack-shape contact (kind 0xB) whose shape's unk24 & 0xFF00 is not 0xD00 sets life 0 and breaks it into 16 model-0xB5 pieces (SE 0x15, 0x69).
void ZakoAI_Type60_Update_8013F894(Zako *z) {
    s32 state;
    s32 angle;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->size = 5;
        z->radius = 0x50;
        z->height = 0xE6;
        z->life = 6;
        z->weight = 9;
        z->drops = 1;
        z->flags.w &= ~1;
        angle = z->heading + 0x800;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->heading = angle % 0x1000;
        z->dir.vx = rcos(z->heading);
        z->dir.vz = rsin(z->heading);
        ZakoAI_Type60_InitDebris_8013F380();
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    state = z->state;
    switch (state) {
    case ZAKO_T60_STATE_WAIT:
        if (Player_WithinXZ_80057114(z->posX, z->posZ, 0x600) != 0) {
            z->state = ZAKO_T60_STATE_SPAWN;
            z->anim = state;
            z->animFrame = z->animTable[1].start;
        }
        break;
    case ZAKO_T60_STATE_SPAWN:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T60_STATE_SPAWNED;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Zako_SpawnType_80056BE4(0x18, 0, z->slot);
            z->flags.w &= ~1;
        }
        break;
    case ZAKO_T60_STATE_SPAWNED:
        if (z->flags.w & 1) {
            z->state = ZAKO_T60_STATE_WAIT;
        }
        break;
    }

    ZakoAI_Type60_CheckHit_8013F818(z);
}

// ---- Specter Land ---------------------------------------------------------

s32 SpecterLand_RideGetNode_8013FA8C(void **outNode, void **outUnk32) {
    RoomObj *obj;
    s16 idx;

    obj = &D_800EC410_game.roomObjs[RoomObj_Kind13Index_80088A84()];
    if (((u8)obj->kind) != 0xD) {
        return 0;
    }

    idx = obj->unk22;
    if (idx < 0) {
        return 0;
    }

    *outNode = &D_800EC410_game.pathNodes[idx];
    *outUnk32 = &obj->unk32;
    return 1;
}

// Pause hook (level 0x1B only): resume 0 mutes the ride loops 0xAD/0xAE/0xAC, resume 1 restores them.
s32 SpecterLand_PauseRideSounds_8013FB20(s32 resume) {
    if (resume == 0) {
        if (D_801434C0_rideLoopSE_50AD.handle >= 0) {
            Sound_ScaleSEVolume_80087C7C(0xAD, D_801434C0_rideLoopSE_50AD.handle, 0, 0x3C);
        }

        if (D_801434C4_rideLoopSE_50AE.handle >= 0) {
            Sound_ScaleSEVolume_80087C7C(0xAE, D_801434C4_rideLoopSE_50AE.handle, 0, 0x3C);
        }

        if (D_801434C8_boardSE.handle >= 0) {
            Sound_ScaleSEVolume_80087C7C(0xAC, D_801434C8_boardSE.handle, 0, 0x3C);
        }
    } else {
        if (D_801434C0_rideLoopSE_50AD.handle >= 0) {
            Sound_ScaleSEVolume_80087C7C(0xAD, D_801434C0_rideLoopSE_50AD.handle, 1, 1);
        }

        if (D_801434C4_rideLoopSE_50AE.handle >= 0) {
            Sound_ScaleSEVolume_80087C7C(0xAE, D_801434C4_rideLoopSE_50AE.handle, 1, 1);
        }

        if (D_801434C8_boardSE.handle >= 0) {
            Sound_ScaleSEVolume_80087C7C(0xAC, D_801434C8_boardSE.handle, 1, 1);
        }
    }

    return 0;
}

// Kind-13 room object setup (from RoomObjs_Init). Rooms 0x49, 0x4A and 0x4B (entrance 0) start already riding. Clears the ride state block D_800E7940_rideCar and reads the 'P'/'S'/'E' markers.
s32 SpecterLand_RideInit_8013FC00(s32 objIdx) {
    s16 handle;

    if (D_800EC410_game.transitionReq.b == TRANSITION_STAGE_ENTER) {
        D_801434C0_rideLoopSE_50AD.handle = -1;
        D_801434C0_rideLoopSE_50AD.active = 0;
        D_801434C4_rideLoopSE_50AE.handle = -1;
        D_801434C4_rideLoopSE_50AE.active = 0;
        D_800B4E70_rideSEPitch.prevPitch = 0x1000;
        D_800B4E70_rideSEPitch.pitch = 0x1000;
        D_800E7940_rideCar.prevDist = 0;
        D_800E7940_rideCar.dist = 0;
    } else {
        handle = Sound_FindLoopHandle_80088358(0x50AD);
        D_801434C0_rideLoopSE_50AD.handle = handle;
        if (handle >= 0) {
            D_801434C0_rideLoopSE_50AD.active = 1;
        } else {
            D_801434C0_rideLoopSE_50AD.active = 0;
        }

        handle = Sound_FindLoopHandle_80088358(0x50AE);
        D_801434C4_rideLoopSE_50AE.handle = handle;
        if (handle >= 0) {
            D_801434C4_rideLoopSE_50AE.active = 1;
        } else {
            D_801434C4_rideLoopSE_50AE.active = 0;
        }
    }

    D_801434C8_boardSE.handle = -1;
    D_801434C8_boardSE.active = 0;

    if ((D_800EC410_game.room == ROOM_AMUSED2) || (D_800EC410_game.room == ROOM_AMUSED3) ||
        ((D_800EC410_game.room == ROOM_AMUSED4) && (D_800EC410_game.entrance == 0))) {
        D_800EC410_game.playerMode = PLAYER_MODE_SPECTER_RIDE;

        if (D_801434C0_rideLoopSE_50AD.handle < 0) {
            D_801434C0_rideLoopSE_50AD.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AD);
            D_801434C0_rideLoopSE_50AD.active = 1;
        }

        if (D_801434C4_rideLoopSE_50AE.handle < 0) {
            D_801434C4_rideLoopSE_50AE.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AE);
            D_801434C4_rideLoopSE_50AE.active = 1;
        }
    }

    D_801434CC_crashed = 0;
    D_801434CE_crashPitch = 0;
    D_800EC410_game.roomObjs[objIdx].unk32 = D_800EC410_game.roomObjs[objIdx].phase;
    D_801434D0_crashRoll = 0;
    D_800EC410_game.roomObjs[objIdx].unk34 = 0;
    D_801434D2_noHop = 0;
    D_800EC410_game.roomObjs[objIdx].unk36 = 0;
    D_800E7940_rideCar.offX = 0;
    D_800E7940_rideCar.offY = 0;
    D_800E7940_rideCar.offZ = 0;
    D_800E7940_rideCar.driftX = 0;
    D_800E7940_rideCar.velY = 0;
    D_800E7940_rideCar.driftZ = 0;
    D_800E7940_rideCar.pitch = 0;
    D_800E7940_rideCar.markS = 0;
    D_800E7940_rideCar.markE = 0xFFFF;
    D_800E7940_rideCar.branchState = -1;
    SpecterLand_RideReadMarkers_801409E8(&D_800EC410_game.roomObjs[objIdx], &D_800E7940_rideCar.branchStart);
    return 0;
}

// Kind-13 room object update (D_800B3404_roomObjHandlers[13]). unk22 = current path node, unk32 = node counter, unk36 = mode (0 ride, 1 fall + death, 2 fall, 3 stopped, 4 running empty). D_800E7940_rideCar: +0/+4/+8 x/z/y offset, +0xC/+0x10 drift, +0x14 vertical speed, +0x18 pitch, +0x1C on-branch flag, +0x20.. marker values.
// RoomObj fields as SpecterLand_RideUpdate_8013FE4C, SpecterLand_RideStep_80140430 and SpecterLand_RideFall_801408CC use them:
//   unk22 (node): kind 13: current path node; 0x22 RoomObj.unk22, kind 13: current path node (index into Game.pathNodes), < 0 = none
//   unk32 (nodeCounter): kind 13: ride node counter (+1 per node, 0 at a node with duration <= 0)
//   unk36 (rideMode): kind 13: ride mode; set to 2 once the fall passes y offset 0x800 (with Game_Transition 0xA); 0x36 RoomObj.unk36, kind 13: ride mode (4 = runs empty); 0x36 RoomObj.unk36, kind 13: ride mode (0 ride, 1 falling, 2 fall step, 3 stopped, 4 runs empty)
// PathNode fields as SpecterLand_RideUpdate_8013FE4C uses them:
//   unk6 (rx)
//   unk8 (ry)
//   unkA (rz)
s32 SpecterLand_RideUpdate_8013FE4C(RoomObj *o) {
    SVECTOR rot;
    MATRIX m1;
    MATRIX m2;
    PathNode *t;
    MATRIX *m;
    u16 x;
    u16 y;
    u16 z;

    if (o->unk22 < 0) {
        return 0;
    }

    t = &(D_800EC410_game.pathNodes)[o->unk22];
    x = (u16)t->x + D_800E7940_rideCar.offX;
    y = (u16)t->y + D_800E7940_rideCar.offY;
    z = (u16)t->z + D_800E7940_rideCar.offZ;

    if (o->model >= 0) {
        D_800B4E24_roomModels[o->model].posX = x;
        D_800B4E24_roomModels[o->model].posY = y;
        D_800B4E24_roomModels[o->model].posZ = z;

        if ((D_800B4E24_roomModels[o->model].model->flags & ROOMMODEL_MATRIX_TYPE_MASK) == ROOMMODEL_TYPE_OWN_MATRIX) {
            if (o->unk36 != 4) {
                D_800EC2A0_player.posX = (s16)x;
                D_800EC2A0_player.posY = (s16)y;
                D_800EC2A0_player.posZ = (s16)z;
            }

            rot.vx = ((-t->unk6 / 100) << 12) / 360;
            rot.vy = ((-t->unk8 / 100) << 12) / 360;
            rot.vz = ((-t->unkA / 100) << 12) / 360;
            m = (MATRIX *)D_800B4E24_roomModels[o->model].rotOrMtx;
            RotMatrixZYX(&rot, m);
            rot.vx = 0;
            rot.vy = 0;
            rot.vz = 0;

            if (D_801434CC_crashed == 0) {
                if (D_800E7940_rideCar.velY != 0) {
                    rot.vz = ((D_800E7940_rideCar.velY * 30 / 128) << 12) / 360;
                }

                if (D_800E7940_rideCar.pitch != 0) {
                    rot.vx = D_800E7940_rideCar.pitch;
                }
            } else {
                rot.vz = (D_801434D0_crashRoll << 12) / 360;
                rot.vx = (D_801434CE_crashPitch << 12) / 360;
                D_801434D0_crashRoll += 30;
                D_801434CE_crashPitch += 10;
            }

            RotMatrixZYX(&rot, &m1);
            MulMatrix2(m, &m1);
            m2.m[2][2] = 0x1000;
            m2.m[0][0] = 0x1000;
            m2.m[0][1] = 0;
            m2.m[2][0] = 0;
            m2.m[0][2] = 0;
            m2.m[1][0] = 0;
            m2.m[1][2] = 0;
            m2.m[2][1] = D_800E7958_rideCarPitch * 6;
            m2.m[1][1] = 0x1000 - abs(D_800E7958_rideCarPitch * 2);
            MulMatrix(&m1, &m2);
            *m = m1;

            if (o->unk36 != 4) {
                Player_SetRootMatrix_80066E0C((struct MatrixRot *)m, 0, -o->sizeY, 0);
            }
        }
    }

    o->x = x;
    o->y = y;
    o->z = z;
    o->areaMask = RoomObj_AreaMask_80088ACC(o);

    switch (o->unk36) {
    case 0:
    case 4:
        SpecterLand_RideStep_80140430(o);
        return 0;
    case 1:
        SpecterLand_RideFall_801408CC(o);
        return 0;
    case 2:
        ((void (*)(RoomObj *))SpecterLand_RideFallStep_80140988)(o);
        break;
    case 3:
        break;
    }

    return 0;
}

// Called through a cast where the bytes need it: calls that pass 1 argument.
// RoomObj fields as SpecterLand_RideStop_801402D8, Mechanism_RideTripUpdate_80140D18, Mechanism_RideArriveInit_80140F30 and Mechanism_RideArriveUpdate_80140FE0 use them:
//   unk36 (rideMode): kind 13: ride mode; 3 = stopped
s32 SpecterLand_RideStop_801402D8(RoomObj *e, s32 unused) {
    e->unk36 = 3;
    e->flags = (e->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    return 0;
}

// Also zeroes the ride car's offsets, drift, velY and pitch.
s32 SpecterLand_RideStopSounds_801402F8(void) {
    Sound_StopLoop_800881A8(0x50AD, D_801434C0_rideLoopSE_50AD.handle);
    D_801434C0_rideLoopSE_50AD.active = 0;
    Sound_StopLoop_800881A8(0x50AE, D_801434C4_rideLoopSE_50AE.handle);
    D_801434C4_rideLoopSE_50AE.active = 0;
    D_800E7940_rideCar.offX = 0;
    D_800E7940_rideCar.offY = 0;
    D_800E7940_rideCar.offZ = 0;
    D_800E7940_rideCar.driftX = 0;
    D_800E7940_rideCar.velY = 0;
    D_800E7940_rideCar.driftZ = 0;
    D_800E7940_rideCar.pitch = 0;
    return 0;
}

// RoomObj fields as SpecterLand_RideRunEmpty_80140374 and Mechanism_RideArriveUpdate_80140FE0 use them:
//   unk36 (rideMode): kind 13: ride mode; 4 = runs without the player
s16 SpecterLand_RideRunEmpty_80140374(RoomObj *e) {
    e->unk36 = 4;
    e->flags = (e->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
    D_801434C0_rideLoopSE_50AD.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AD);
    D_801434C0_rideLoopSE_50AD.active = 1;
    D_801434C4_rideLoopSE_50AE.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AE);
    D_801434C4_rideLoopSE_50AE.active = 1;
    D_800E7940_rideCar.offX = 0;
    D_800E7940_rideCar.offY = 0;
    D_800E7940_rideCar.offZ = 0;
    D_800E7940_rideCar.driftX = 0;
    D_800E7940_rideCar.velY = 0;
    D_800E7940_rideCar.driftZ = 0;
    D_800E7940_rideCar.pitch = 0;
    D_800E7940_rideCar.prevDist = 0;
    D_800B4E70_rideSEPitch.prevPitch = 0x1000;
    D_800B4E70_rideSEPitch.pitch = 0x1000;
    return D_801434C0_rideLoopSE_50AD.handle;
}

// One node per frame. An R1/R2 press while riding (moveY < 0, set by RidePlayerUpdate) hops the car unless noHop is set or the car runs empty (mode 4): y offset -0x80 then gravity 0x10/frame, loops 0x50AD/0x50AE stop in the air and restart on landing (SE 0x19, Camera_Shake). Being in the air while the node counter is within branchStart..branchStart+15 (the 'P' marker) takes the branch track, whose end returns to the marker's branchReturn node.
// PathNode fields as SpecterLand_RideStep_80140430 and Mechanism_RideTripInit_80140AC4 use them:
//   unk6 (rx): path node x angle (degrees * 100)
//   unk8 (ry): path node y angle (degrees * 100)
//   unkA (rz): path node z angle (degrees * 100)
s32 SpecterLand_RideStep_80140430(RoomObj *o) {
    PathNode *cur;
    PathNode *nxt;
    s32 d;
    s32 n;
    s32 i;

    if (D_80142C3E_vibeLength == 0) {
        D_80142C3C_vibeStrength = 0x6E;
        D_80142C3E_vibeLength = 2;
    } else {
        D_80142C3C_vibeStrength = 0;
        D_80142C3E_vibeLength--;
    }

    i = o->unk22;
    cur = &(D_800EC410_game.pathNodes)[i];
    nxt = &(D_800EC410_game.pathNodes)[o->unk22 = cur->next];
    o->unk32++;

    if (D_800E7940_rideCar.branchState == -1) {
        if (nxt->duration <= 0) {
            o->unk32 = 0;
        } else if (o->unk32 >= D_800E7940_rideCar.branchStart && D_800E7940_rideCar.branchStart + 15 >= o->unk32 &&
                   D_800E7940_rideCar.branchStart >= 0 && D_800E7940_rideCar.offY != 0) {
            D_80142C3C_vibeStrength = 0xF0;
            D_80142C3E_vibeLength = 5;
            o->unk22 = D_800E7940_rideCar.branchNode;
            D_800E7940_rideCar.branchState = 0;
        }
    } else if (nxt->duration <= 0) {
        D_80142C3C_vibeStrength = 0xF0;
        o->unk22 = D_800E7940_rideCar.branchReturn;
        D_800E7940_rideCar.branchState = -1;
        D_80142C3E_vibeLength = 5;
        d = (s16)((D_800EC410_game.pathNodes)[o->unk22].y - (D_800EC410_game.pathNodes)[i].y);
        if (d > 0) {
            D_800E7940_rideCar.offY -= d;
        }
    }

    if (D_801434C0_rideLoopSE_50AD.active != 0 && D_800E7940_rideCar.offY == 0) {
        n = SquareRoot0((cur->x - nxt->x) * (cur->x - nxt->x) + (cur->y - nxt->y) * (cur->y - nxt->y) +
                          (cur->z - nxt->z) * (cur->z - nxt->z));
        D_800E7940_rideCar.dist = n;
        D_800B4E70_rideSEPitch.pitch = D_800B4E70_rideSEPitch.prevPitch + (n - D_800E7940_rideCar.prevDist) * 12;
        if (D_800B4E70_rideSEPitch.pitch >= 0x2000) {
            D_800B4E70_rideSEPitch.pitch = 0x1FFF;
        }

        if (D_800B4E70_rideSEPitch.pitch < 0) {
            D_800B4E70_rideSEPitch.pitch = 0;
        }

        if (D_800B4E70_rideSEPitch.prevPitch != D_800B4E70_rideSEPitch.pitch) {
            Sound_SetSEPitch_80087D00(0xAD, D_801434C0_rideLoopSE_50AD.handle, D_800B4E70_rideSEPitch.pitch);
        }

        D_800E7940_rideCar.prevDist = D_800E7940_rideCar.dist;
        D_800B4E70_rideSEPitch.prevPitch = D_800B4E70_rideSEPitch.pitch;
    }

    if (D_800E7940_rideCar.offY < 0) {
        D_80142C3C_vibeStrength = 0;
        D_800E7940_rideCar.velY += 0x10;
        D_800E7940_rideCar.offY += D_800E7940_rideCar.velY;
        if (D_800E7940_rideCar.offY >= 0) {
            D_800E7940_rideCar.offY = 0;
            D_800E7940_rideCar.velY = 0;

            if (D_801434C0_rideLoopSE_50AD.active == 0) {
                D_801434C0_rideLoopSE_50AD.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AD);
                Sound_SetSEPitch_80087D00(0xAD, D_801434C0_rideLoopSE_50AD.handle, D_800B4E70_rideSEPitch.pitch);
                D_801434C0_rideLoopSE_50AD.active = 1;
                D_800B4E70_rideSEPitch.prevPitch = 0x1000;
                D_800B4E70_rideSEPitch.pitch = 0x1000;
                D_800E7940_rideCar.prevDist = 0;
            }

            if (D_801434C4_rideLoopSE_50AE.active == 0) {
                D_801434C4_rideLoopSE_50AE.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AE);
                D_801434C4_rideLoopSE_50AE.active = 1;
            }

            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            Sound_PlaySE_800878D0(SE_RIDE_CAR_LAND);
            D_80142C3C_vibeStrength = 0xF0;
            D_80142C3E_vibeLength = 5;
        }
    } else if (D_800EC2D4_playerMoveY < 0 && D_801434D2_noHop == 0 && o->unk36 != 4) {
        D_800E7940_rideCar.velY = -0x80;
        D_800E7940_rideCar.offY = -0x80;

        if (D_801434C0_rideLoopSE_50AD.active != 0) {
            Sound_StopLoop_800881A8(0x50AD, D_801434C0_rideLoopSE_50AD.handle);
            D_801434C0_rideLoopSE_50AD.active = 0;
        }

        if (D_801434C4_rideLoopSE_50AE.active != 0) {
            Sound_StopLoop_800881A8(0x50AE, D_801434C4_rideLoopSE_50AE.handle);
            D_801434C4_rideLoopSE_50AE.active = 0;
        }
    } else {
        D_800E7940_rideCar.offY = 0;
    }

    if (D_80142C3C_vibeStrength > 0 && D_800EC410_game.playerMode == PLAYER_MODE_SPECTER_RIDE) {
        Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, D_80142C3C_vibeStrength, D_80142C3E_vibeLength);
    }

    if (o->unk36 != 4) {
        D_800EC2D4_playerMoveY = 0;
    }

    return 0;
}

s32 SpecterLand_RideFall_801408CC(RoomObj *self) {
    Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 2);
    D_800E7940_rideCar.velY += 0x10;
    D_800E7940_rideCar.offY += D_800E7940_rideCar.velY;
    D_800E7940_rideCar.offX += D_800E7940_rideCar.driftX / 2;
    D_800E7940_rideCar.offZ += D_800E7940_rideCar.driftZ / 2;

    if (D_800E7940_rideCar.offY >= 0x801) {
        Game_Transition_8005D130(TRANSITION_DEATH, D_800EC410_game.room, D_800EC410_game.entrance);
        self->unk36 = 2;
    }

    return 0;
}

s32 SpecterLand_RideFallStep_80140988(void) {
    s32 vel;

    vel = D_800E7940_rideCar.velY + 0x10;
    D_800E7940_rideCar.offY = D_800E7940_rideCar.offY + vel;
    D_800E7940_rideCar.velY = vel;
    D_800E7940_rideCar.offX = D_800E7940_rideCar.offX + (D_800E7940_rideCar.driftX / 2);
    D_800E7940_rideCar.offZ = D_800E7940_rideCar.offZ + (D_800E7940_rideCar.driftZ / 2);
    return 0;
}

s32 SpecterLand_RideReadMarkers_801409E8(RoomObj *obj, s32 *out) {
    s16 i;
    LinkNode *n;

    out[0] = -1;
    out[1] = -1;
    out[2] = -1;
    out[3] = -1;
    out[4] = 0xFFFF;
    i = obj->link;
    if (i < 0) {
        return 0;
    }

    do {
        n = &((Glob *)&D_800F4410_gameHi)->links[i];
        if (n->type == 7) {
            if (n->letter == 'P') {
                out[0] = n->unk6;
                out[1] = (s16)n->unk8;
                out[2] = (s16)n->unkA;
            } else if (n->letter == 'S') {
                out[3] = n->unk4;
            } else if (n->letter == 'E') {
                out[4] = n->unk4;
            }
        }

        i = n->next;
    } while (i >= 0);

    return 0;
}

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_RideTripInit_80140AC4(Mechanism *self) {
    SVECTOR rot;
    RoomObj *obj;
    PathNode *node;
    s32 i;

    obj = &D_800EC410_game.roomObjs[self->roomObj];
    self->unk6 = 0;

    if (D_800EC410_game.entrance == 0) {
        D_801434C0_rideLoopSE_50AD.handle = -1;
        D_801434C0_rideLoopSE_50AD.active = 0;
        D_801434C4_rideLoopSE_50AE.handle = -1;
        D_801434C4_rideLoopSE_50AE.active = 0;
        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
        self->state = RIDETRIP_WAIT;
        i = 0;
        self->unkC = obj->unk22;

        if (self->unkA > 0) {
            do {
                node = &(D_800EC410_game.pathNodes)[obj->unk22];
                obj->unk22 = node->next;
                i++;
            } while (i < self->unkA);
        }

        D_800B4E24_roomModels[obj->model].posX = node->x;
        D_800B4E24_roomModels[obj->model].posY = node->y;
        D_800B4E24_roomModels[obj->model].posZ = node->z;
        obj->x = node->x;
        obj->y = node->y;
        obj->z = node->z;
        rot.vx = -(node->unk6 << 12) / 36000;
        rot.vy = -(node->unk8 << 12) / 36000;
        rot.vz = -(node->unkA << 12) / 36000;
        RotMatrixZYX(&rot, (MATRIX *)D_800B4E24_roomModels[obj->model].rotOrMtx);
    } else {
        self->state = RIDETRIP_RIDING;
        obj->unk22 = self->unkC;
        D_800EC410_game.playerMode = PLAYER_MODE_SPECTER_RIDE;

        if (D_801434C0_rideLoopSE_50AD.handle < 0) {
            D_801434C0_rideLoopSE_50AD.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AD);
            D_801434C0_rideLoopSE_50AD.active = 1;
        }

        if (D_801434C4_rideLoopSE_50AE.handle < 0) {
            D_801434C4_rideLoopSE_50AE.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AE);
            D_801434C4_rideLoopSE_50AE.active = 1;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_RideTripUpdate_80140D18 uses them:
//   unk6 (timer): frames since boarding; boardSE stops at 0x21
//   unkA (stopOfs): stop node = startNode + stopOfs; also the nodes RideTripInit walks to place the car
//   unkC (startNode): the car's starting path node: entrance 0 copies it from the car (before walking stopOfs nodes), other entrances put the car back on it
s32 Mechanism_RideTripUpdate_80140D18(Mechanism *e) {
    RoomObj *s;
    s16 idx;

    idx = e->roomObj;
    s = &D_800EC410_game.roomObjs[idx];

    switch (e->state) {
    case RIDETRIP_WAIT:
        if (D_800EC2F8_playerFloorObj == idx) {
            D_800EC410_game.playerMode = PLAYER_MODE_SPECTER_RIDE;
            s->unk36 = 0;
            s->flags = (s->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            e->state = RIDETRIP_BOARDING;
            D_801434C8_boardSE.handle = Sound_PlayLooped_800879B8(0, 0xAC);
            D_801434C8_boardSE.active = 1;
            D_801434C0_rideLoopSE_50AD.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AD);
            D_801434C0_rideLoopSE_50AD.active = 1;
            D_801434C4_rideLoopSE_50AE.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AE);
            D_801434C4_rideLoopSE_50AE.active = 1;
            D_800B4E70_rideSEPitch.prevPitch = 0x1000;
            D_800B4E70_rideSEPitch.pitch = 0x1000;
            D_800E7940_rideCar.prevDist = 0;
            D_800E7940_rideCar.dist = 0;
            e->unk6 = 0;
        }
        break;
    case RIDETRIP_BOARDING:
        e->unk6 = e->unk6 + 1;
        if (e->unk6 >= 0x21) {
            Sound_StopSE_80088144(0xAC, D_801434C8_boardSE.handle);
            D_801434C8_boardSE.active = 0;
            D_801434C8_boardSE.handle = -1;
            e->state = RIDETRIP_RIDING;
        }
        break;
    case RIDETRIP_RIDING:
        if (s->unk22 == e->unkA + e->unkC) {
            e->state = RIDETRIP_STOPPED;
            ((void (*)(RoomObj *))SpecterLand_RideStop_801402D8)(s);
            SpecterLand_RideStopSounds_801402F8();
            Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
            D_800EC2A0_player.posX = s->x;
            D_800EC2A0_player.posY = s->y - s->sizeY;
            D_800EC2A0_player.posZ = s->z;
            D_800EC2A0_player.moveX = 0;
            D_800EC2A0_player.moveY = 0;
            D_800EC2A0_player.moveZ = 0;
        }
        break;
    case RIDETRIP_STOPPED:
        if (D_800EC2F8_playerFloorObj != idx) {
            e->state = RIDETRIP_WAIT;
        }
        break;
    }

    return 0;
}

s32 Mechanism_RideArriveInit_80140F30(Mechanism *self) {
    RoomObj *e;
    s16 idx;

    e = &D_800EC410_game.roomObjs[self->roomObj];

    if (D_800EC410_game.entrance == 0) {
        self->state = RIDEARRIVE_ARRIVING;
        e->flags = (e->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
    } else {
        self->state = RIDEARRIVE_DONE;
        idx = e->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].areaMask = 0;
        }

        SpecterLand_RideStop_801402D8(e, idx);
        SpecterLand_RideStopSounds_801402F8();
    }

    self->unk6 = 0;
    return 0;
}

s32 Mechanism_RideArriveUpdate_80140FE0(Actor* actor) {
    RoomObj* entry = &D_800EC410_game.roomObjs[actor->index];

    switch (actor->state) {
    case RIDEARRIVE_ARRIVING:
        if (actor->start != entry->unk32) break;
        actor->state=RIDEARRIVE_STOPPED;
        ((void (*)(RoomObj*))SpecterLand_RideStop_801402D8)(entry);
        SpecterLand_RideStopSounds_801402F8();
        Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
        D_800EC2A0_player.posX=entry->x;
        D_800EC2A0_player.posY=entry->y-entry->sizeY;
        D_800EC2A0_player.posZ=entry->z;
        D_800EC2A0_player.moveX=0;
        D_800EC2A0_player.moveY=0;
        D_800EC2A0_player.moveZ=0;
        break;
    case RIDEARRIVE_STOPPED:
        if (D_800EC2F8_playerFloorObj == actor->index) break;
        actor->state=RIDEARRIVE_RUN_EMPTY;
        actor->timer=0;
        actor->value=SpecterLand_RideRunEmpty_80140374(entry);
        break;
    case RIDEARRIVE_RUN_EMPTY:
        if (actor->end != entry->unk32) break;
        actor->state=RIDEARRIVE_FADE;

        if (entry->model >= 0) D_800B4E24_roomModels[entry->model].areaMask=0;
        ((void (*)(RoomObj*))SpecterLand_RideStop_801402D8)(entry);
        actor->timer=60;
        break;
    case RIDEARRIVE_FADE:
        Sound_ScaleSEVolume_80087C7C(0xAD,D_801434C0_rideLoopSE_50AD.handle,actor->timer,60);
        Sound_ScaleSEVolume_80087C7C(0xAE,D_801434C4_rideLoopSE_50AE.handle,actor->timer,60);

        if (--actor->timer <= 0) {
            actor->state=RIDEARRIVE_DONE;
            SpecterLand_RideStopSounds_801402F8();
        }
        break;
    case 2:
    case RIDEARRIVE_DONE: break;
    }

    return 0;
}

// Mechanism fields as Mechanism_RideMountInit_8014119C uses them:
//   unk6 (timer): frames since boarding (Mechanism_RideMountUpdate)
s32 Mechanism_RideMountInit_8014119C(Mechanism *self) {
    RoomObj *obj;

    obj = D_800EC410_game.roomObjs + self->roomObj;
    self->unk6 = 0;
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    self->state = RIDEMOUNT_WAIT;
    return 0;
}

// Mechanism fields as Mechanism_RideMountUpdate_801411E8 and Mechanism_RideCueSE_80141CD4 use them:
//   unk6 (timer): frames since boarding; boardSE stops at 0x21
//   unk8 (cueAt): ride node-counter value at which SE 0x78 plays
s32 Mechanism_RideMountUpdate_801411E8(Mechanism *self) {
    RoomObj *e;
    s16 idx;
    s16 state;
    s16 timer;

    idx = self->roomObj;
    state = self->state;
    e = D_800EC410_game.roomObjs + idx;

    if (state != 1) {
        if (state < 2) {
            if (state == 0) {
                if (D_800EC2F8_playerFloorObj == idx) {
                    D_800EC410_game.playerMode = PLAYER_MODE_SPECTER_RIDE;
                    e->flags = (e->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
                    self->state = RIDEMOUNT_BOARDING;
                    D_801434C8_boardSE.handle = Sound_PlayLooped_800879B8(0, 0xAC);
                    D_801434C8_boardSE.active = 1;
                    D_801434C0_rideLoopSE_50AD.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AD);
                    D_801434C0_rideLoopSE_50AD.active = 1;
                    D_801434C4_rideLoopSE_50AE.handle = Sound_PlayLoopedAddSlot_80088590(0, 0x50AE);
                    D_801434C4_rideLoopSE_50AE.active = 1;
                    D_800B4E70_rideSEPitch.prevPitch = 0x1000;
                    D_800B4E70_rideSEPitch.pitch = 0x1000;
                    D_800E7940_rideCar.prevDist = 0;
                    D_800E7940_rideCar.dist = 0;
                    self->unk6 = 0;
                }
            }
        }
    } else {
        timer = self->unk6 + 1;
        self->unk6 = timer;

        if (timer >= 0x21) {
            Sound_StopSE_80088144(0xAC, D_801434C8_boardSE.handle);
            D_801434C8_boardSE.active = 0;
            D_801434C8_boardSE.handle = -1;
            self->state = RIDEMOUNT_RIDING;
        }
    }

    return 0;
}

// Specter Land's link-run init: main's Mechanism_LinkRunInit_80094930 plus showing the linked chain when it starts
// triggered (other code, so the stage name; from the code).
s32 Mechanism_SpecterLandLinkRunInit_8014134C(Mechanism *e) {
    RoomObj *obj;
    Mechanism *n;
    s32 idx;
    s16 model;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    e->unk6 = 0;
    e->state = e->unk14;

    if (e->unk8 == 0) {
        model = obj->model;
        if (model >= 0) {
            D_800B4E24_roomModels[model].areaMask = 0;
        }
    }

    if (e->unk14 == 1) {
        model = obj->model;
        if (model >= 0) {
            D_800B4E24_roomModels[model].areaMask = 0xFFFF;
        }

        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
        idx = e->unkA;
        e->unkE = obj->x;
        e->unk10 = obj->y;
        e->unk12 = obj->z;

        while (idx >= 0) {
            n = &((LinkRunInitGlob *)&D_800F4410_gameHi)->mechanisms[idx];
            obj = &D_800F4410_gameHi.roomObjs[n->roomObj];
            model = obj->model;
            if (model >= 0) {
                D_800B4E24_roomModels[model].areaMask = 0xFFFF;
            }

            idx = n->unkA;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_LinkRunTrigger_801414A0 uses them:
//   unkA (linked): first linked spawn entry of the chain (each entry's unkA is the next), -1 = none
//   unkE (prevX): room object x as of the last carry step (Mechanism_CarryLinked_80094C4C prevPos)
//   unk10 (prevY): room object y as of the last carry step
//   unk12 (prevZ): room object z as of the last carry step
s32 Mechanism_LinkRunTrigger_801414A0(Mechanism *self) {
    RoomObj *obj;
    Mechanism *node;
    s32 idx;

    if (self->roomObj < 0) {
        return 0;
    }

    EventCam_Start_8004D3BC(0);

    D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
    obj = &D_800EC410_game.roomObjs[self->roomObj];
    self->state = LINKRUN_RUN;

    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
    }

    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
    self->unkE = obj->x;
    idx = self->unkA;
    self->unk10 = obj->y;
    self->unk12 = obj->z;

    if (idx >= 0) {
        do {
            node = &D_800EC410_game.mechanisms[idx];
            obj = &D_800EC410_game.roomObjs[node->roomObj];
            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
            }

            idx = node->unkA;
        } while (idx >= 0);
    }

    return 0;
}

// Mechanism fields as Mechanism_RideObstacleInit_801415D4 uses them:
//   unk6 (timer): frames since the crash (Mechanism_RideObstacleUpdate)
s32 Mechanism_RideObstacleInit_801415D4(Mechanism *self) {
    self->unk6 = 0;
    return 0;
}

// An obstacle on the ride's track: when the node counter reaches unk8 while the car is less than 0x100 up (rideCarOffY >= -0xFF, so early in a hop it still hits) and the player is in control: Player_Damage(1), then SE 0x8B, or at 0 cookies Game_Transition(0xA), XA 0xD or 0xF and the crash (spinning car). Either way room object unkA's model is hidden with effect 0x102 and SE 0x4D/0x5F.
s32 Mechanism_RideObstacleUpdate_801415E0(Mechanism *self) {
    RoomObj *obj;
    s16 mdl;

    obj = &D_800EC410_game.roomObjs[self->roomObj];

    switch (self->state) {
    case RIDEOBSTACLE_ACTIVE:
        if ((obj->unk32 == self->unk8) && (D_800E7948_rideCarOffY >= -0xFF) && (Game_PlayerInControl_8005DCA8(&D_800EC410_game) != 0)) {
            Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 3);
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
            Player_Damage_8005E720(1);

            if (D_800EC388_playerCookies <= 0) {
                self->state = RIDEOBSTACLE_CRASH;
                self->unk6 = 0;
                Game_Transition_8005D130(TRANSITION_DEATH, D_800EC410_game.room, D_800EC410_game.entrance);

                if (D_800EC410_game.frame & 1) {
                    Cd_PlayXA_80011F6C(0xD);
                } else {
                    Cd_PlayXA_80011F6C(0xF);
                }

                D_801434CC_crashed = 1;
                D_801434CE_crashPitch = 0;
                D_801434D0_crashRoll = 0;

                if (D_800E7940_rideCar.offY < 0) {
                    D_800E7940_rideCar.velY -= 0x80;
                } else {
                    D_800E7940_rideCar.velY = -0x80;
                    D_800E7940_rideCar.offY = -0x80;

                    if (D_801434C0_rideLoopSE_50AD.active != 0) {
                        Sound_StopLoop_800881A8(0x50AD, D_801434C0_rideLoopSE_50AD.handle);
                        D_801434C0_rideLoopSE_50AD.active = 0;
                    }

                    if (D_801434C4_rideLoopSE_50AE.active != 0) {
                        Sound_StopLoop_800881A8(0x50AE, D_801434C4_rideLoopSE_50AE.handle);
                        D_801434C4_rideLoopSE_50AE.active = 0;
                    }
                }
            } else {
                Sound_PlaySE_800878D0(0x8B);
            }

            obj = &D_800EC410_game.roomObjs[self->unkA];
            mdl = obj->model;
            if (mdl >= 0) {
                D_800B4E24_roomModels[mdl].areaMask = 0;
                Effect_Spawn_80069918(EFFECT_EXPLOSION, obj);
                Sound_PlaySE_800878D0(0x4D);
                Sound_PlaySE_800878D0(0x5F);
            }
        }
        break;
    case RIDEOBSTACLE_CRASH:
        if ((++self->unk6 % 10) == 0) {
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);

            if (obj->model >= 0) {
                Effect_Spawn_80069918(EFFECT_EXPLOSION, obj);
                Sound_PlaySE_800878D0(0x4D);
                Sound_PlaySE_800878D0(0x5F);
            }
        }

        if (self->unk6 >= 0x1F) {
            self->state = RIDEOBSTACLE_AFTER_CRASH;
        }

        if (D_800E7940_rideCar.offY == 0) {
            D_800E7940_rideCar.velY = -0x80;
            D_800E7940_rideCar.offY = -0x80;

            if (D_801434C0_rideLoopSE_50AD.active != 0) {
                Sound_StopLoop_800881A8(0x50AD, D_801434C0_rideLoopSE_50AD.handle);
                D_801434C0_rideLoopSE_50AD.active = 0;
            }

            if (D_801434C4_rideLoopSE_50AE.active != 0) {
                Sound_StopLoop_800881A8(0x50AE, D_801434C4_rideLoopSE_50AE.handle);
                D_801434C4_rideLoopSE_50AE.active = 0;
            }
        }
        break;
    case RIDEOBSTACLE_AFTER_CRASH:
        if ((++self->unk6 % 10) == 0) {
            Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);

            if (obj->model >= 0) {
                Effect_Spawn_80069918(EFFECT_EXPLOSION, obj);
                Sound_PlaySE_800878D0(0x4D);
                Sound_PlaySE_800878D0(0x5F);
            }
        }

        if (D_800E7940_rideCar.offY == 0) {
            D_800E7940_rideCar.velY = -0x80;
            D_800E7940_rideCar.offY = -0x80;

            if (D_801434C0_rideLoopSE_50AD.active != 0) {
                Sound_StopLoop_800881A8(0x50AD, D_801434C0_rideLoopSE_50AD.handle);
                D_801434C0_rideLoopSE_50AD.active = 0;
            }

            if (D_801434C4_rideLoopSE_50AE.active != 0) {
                Sound_StopLoop_800881A8(0x50AE, D_801434C4_rideLoopSE_50AE.handle);
                D_801434C4_rideLoopSE_50AE.active = 0;
            }
        }
        break;
    }

    return 0;
}

// RoomObj (now RoomObj): model = 0x0E RoomObj.model; flags = 0x18 RoomObj.flags (bit 15 = collision off)
// Room 0x4A randomises its obstacles: keeps keepCount of the entryCount obstacle entries (spawn entries 1..entryCount); the others go to state 3 (which RideObstacleUpdate ignores) and their obstacleObj is hidden. The first loop indexes mechanisms with b[i] (still -1) instead of the new index, so its reset of state goes to entry -1.
// Mechanism fields as Mechanism_RandomObstaclesInit_801419AC uses them:
//   unkA (obstacleObj): room object of the obstacle entry, hidden (flags bit 15, model areaMask 0) with the entry
// Mechanism fields as Mechanism_RandomObstaclesInit_801419AC uses them:
//   unk8 (entryCount): number of candidate obstacle entries (spawn entries 1..entryCount)
//   unkA (keepCount): obstacles left in place; the other entryCount - keepCount go to state 3
s32 Mechanism_RandomObstaclesInit_801419AC(Mechanism *p) {
    s16 a[20];
    s16 b[20];
    s16 i;
    s16 j;
    s16 k;
    s16 r;
    Mechanism *e;
    RoomObj *t;

    for (i = 0; i < 20; i++) {
        b[i] = -1;
        a[i] = -1;
    }

    for (i = 0; i < p->unk8; i++) {
        a[i] = i + 1;
        e = &D_800F4410_gameHi.mechanisms[b[i]];
        e->state = RIDEOBSTACLE_ACTIVE;
    }

    for (i = 0; i < p->unk8 - p->unkA; i++) {
        r = ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) % (p->unk8 - i);
        k = 0;

        for (j = 0; j < p->unk8; j++) {
            if (a[j] >= 0) {
                if (r == k) {
                    k = j;
                    break;
                }

                k++;
            }
        }

        b[i] = a[k];
        a[k] = -1;
    }

    for (i = 0; i < p->unk8 - p->unkA; i++) {
        if (b[i] >= 0) {
            e = &D_800F4410_gameHi.mechanisms[b[i]];
            e->state = RIDEOBSTACLE_REMOVED;

            if (e->unkA >= 0) {
                t = &D_800F4410_gameHi.roomObjs[e->unkA];
                t->flags |= ROOMOBJ_FLAG_NO_COLLISION;

                if (t->model >= 0) {
                    D_800B4E24_roomModels[t->model].areaMask = 0;
                }
            }
        }
    }

    return 0;
}

s32 Mechanism_Nop_80141C68(void) {
    return 0;
}

// Mechanism fields as Mechanism_RideNoHopZone_80141C70 uses them:
//   unk8 (start): first ride node-counter value of the no-hop zone
//   unkA (end): last ride node-counter value of the no-hop zone
int Mechanism_RideNoHopZone_80141C70(Mechanism *arg) {
    RoomObj *e;
    int val;

    e = D_800EC410_game.roomObjs + arg->roomObj;
    val = e->unk32;
    D_801434D2_noHop = 0;

    if ((val >= arg->unk8) && (arg->unkA >= val)) {
        D_801434D2_noHop = 1;
    }

    return 0;
}

s32 Mechanism_RideCueSE_80141CD4(Mechanism *self) {
    s16 idx;
    RoomObj *e;

    idx = self->roomObj;
    e = &D_800EC410_game.roomObjs[idx];
    if (e->unk32 == self->unk8) {
        Sound_PlaySE_800878D0(0x78);
    }

    return 0;
}

// Mechanism fields as Mechanism_CountCutsceneInit_80141D30 uses them:
//   unk8 (startState): state the entry starts in
//   unkC (model): index hidden once progress byte 5 is 5
s32 Mechanism_CountCutsceneInit_80141D30(Mechanism *self) {
    s16 model;

    self->unk6 = 0;
    self->state = self->unk8;

    if (Save_ProgressByte_8009648C(5) == SAVE_PROGRESS_DONE) {
        model = self->unkC;
        if (model >= 0) {
            D_800B4E24_roomModels[model].areaMask = 0;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_CountCutsceneUpdate_80141D94 uses them:
//   unkC (model): index hidden when the cutscene starts
//   unkE (threshold): count of the watched entry (watchEntry) that starts Cutscene_Request_8009B890(5)
//   unk10 (hideEntry): spawn entry whose room object is hidden when the cutscene starts
//   unk12 (watchEntry): spawn entry whose count is watched
s32 Mechanism_CountCutsceneUpdate_80141D94(Mechanism *self) {
    s32 state;
    s32 link;
    s32 model;
    s32 modelIdx;
    Mechanism *e;
    RoomObj *obj;

    if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
        return 0;
    }

    state = self->state;
    if (state != COUNTCUTSCENE_CUTSCENE) {
        if (state < 5) {
            if (state >= 0) {
                e = &D_800EC410_game.mechanisms[self->unk12];
                if (e->unk16 >= self->unkE && D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
                    link = self->unk10;
                    self->state = COUNTCUTSCENE_CUTSCENE;
                    self->unk6 = 0;

                    if (link >= 0) {
                        e = &D_800EC410_game.mechanisms[link];
                        obj = &D_800EC410_game.roomObjs[e->roomObj];
                        model = obj->model;
                        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

                        if (model >= 0) {
                            D_800B4E24_roomModels[model].areaMask = 0;
                        }
                    }

                    modelIdx = self->unkC;
                    if (modelIdx >= 0) {
                        D_800B4E24_roomModels[modelIdx].areaMask = 0;
                    }

                    Sound_SetBGMVolume_80086488(2, 0x28);
                    Cutscene_Request_8009B890(5);
                }
            }
        }
    } else {
        if (Cutscene_IsActive_8009B880() == CUTSCENEREQ_NONE) {
            self->state = COUNTCUTSCENE_DONE;
            Camera_SetAllZonesPersistent_8004BD2C();
            Sound_SetBGMVolume_80086488(0, 0);
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_ZoneCutsceneInit_80141F08 uses them:
//   unk8 (startState): state the entry starts in
//   unkC (model): index hidden once progress byte 5 is 5
s32 Mechanism_ZoneCutsceneInit_80141F08(Mechanism *self) {
    s16 mdl;

    self->unk6 = 0;
    self->state = self->unk8;

    if (Save_ProgressByte_8009648C(5) == SAVE_PROGRESS_DONE) {
        mdl = self->unkC;
        if (mdl >= 0) {
            D_800B4E24_roomModels[mdl].areaMask = 0;
        }
    }

    return 0;
}

s32 Mechanism_ZoneCutsceneUpdate_80141F6C(Mechanism *self) {
    s32 state;

    if (D_800EC410_game.gameMode != GAME_MODE_TIME_ATTACK) {
        state = self->state;
        if (state != ZONECUTSCENE_CUTSCENE) {
            if (state >= 5) {
                return 0;
            }

            if (state >= 0) {
                if (D_800EC2A0_player.posX < -0xEFF) {
                    return 0;
                }

                if (D_800EC2A0_player.posY >= -0x5DC) {
                    return 0;
                }

                if (D_800EC2A0_player.posZ < -0x13FF) {
                    return 0;
                }

                self->state = ZONECUTSCENE_CUTSCENE;
                self->unk6 = 0;
                Sound_SetBGMVolume_80086488(2, 0x28);
                Cutscene_Request_8009B890(4);
                return 0;
            }
        } else {
            if (Cutscene_IsActive_8009B880() != CUTSCENEREQ_NONE) {
                return 0;
            }

            self->state = ZONECUTSCENE_DONE;
            Sound_SetBGMVolume_80086488(0, 0);
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_SwingHitInit_80142054 uses them:
//   unk6 (timer): frame counter (see Mechanism_SwingHitUpdate_801420E8)
//   unkC (model): index; < 0 = state 4
//   unkE (restAngle): Z angle in degrees at rest
int Mechanism_SwingHitInit_80142054(Mechanism *task)
{
    SVECTOR rotation;

    if (task->unkC >= 0) {
        task->state = SWINGHIT_REST;
        task->unk6 = 0;
        rotation.vy = 0;
        rotation.vx = 0;
        rotation.vz = -task->unkE * 4096 / 360;
        RotMatrixZYX(&rotation, (MATRIX *)D_800B4E24_roomModels[task->unkC].rotOrMtx);
    } else {
        task->state = 4;
    }

    return 0;
}

// A model that swings about Z (SE 0x1A, then 0x60 at full swing) when Spike is within triggerDist of it in z and at x < -0x200; while he is under it, it places a kind-6
// attack shape (unk24 = 1, radius 0x100) 0x80 beside him in Z each frame.
// Mechanism fields as Mechanism_SwingHitUpdate_801420E8 uses them:
//   unk6 (timer): frame counter of states 1-3
//   unk8 (triggerDist): z distance from the model within which Spike (x < -0x200) starts the swing
//   unkC (model): index of the swinging model; < 0 = no attack shape (and Init puts the entry in state 4)
//   unkE (restAngle): Z angle in degrees at rest (state 0)
//   unk10 (swingAngle): Z angle in degrees held in state 2
//   unk12 (swingFrames): frames of the swing out (state 1) and back (state 3)
//   unk14 (holdFrames): frames held at swingAngle (state 2)
s32 Mechanism_SwingHitUpdate_801420E8(Mechanism *o) {
    SVECTOR rot;
    SVECTOR out;
    MATRIX m;
    s32 a;
    s32 s;
    s32 base;
    s32 h;
    s32 off;
    CollisionShape *e;

    rot.vz = 0;
    rot.vy = 0;
    rot.vx = 0;

    switch (o->state) {
    case SWINGHIT_REST:
        if (ABS(D_800EC2CC_playerPosZ - D_800B4E24_roomModels[o->unkC].posZ) < o->unk8 && D_800EC2C4_playerPosX < -0x200) {
            o->state = SWINGHIT_SWING_OUT;
            o->unk6 = 0;
            Sound_PlaySE_800878D0(0x1A);
        }

        rot.vy = 0;
        rot.vx = 0;
        a = ((-o->unkE) << 12) / 360;
        rot.vz = a;
        RotMatrixZYX(&rot, (MATRIX *)D_800B4E24_roomModels[o->unkC].rotOrMtx);
        break;
    case SWINGHIT_SWING_OUT:
        if (++o->unk6 > o->unk12) {
            a = ((-o->unk10) << 12) / 360;
            o->unk6 = 0;
            o->state = SWINGHIT_HELD;
            Sound_PlaySE_800878D0(0x60);
        } else {
            s = rsin((o->unk6 << 10) / o->unk12);
            a = ((-o->unkE) << 12) / 360 + (ABS(o->unk10 - o->unkE) * s) / 360;
        }

        rot.vy = 0;
        rot.vx = 0;
        rot.vz = a;
        RotMatrixZYX(&rot, (MATRIX *)D_800B4E24_roomModels[o->unkC].rotOrMtx);
        break;
    case SWINGHIT_HELD:
        if (++o->unk6 > o->unk14) {
            o->state = SWINGHIT_SWING_BACK;
            o->unk6 = o->unk12;
        }

        rot.vy = 0;
        rot.vx = 0;
        a = ((-o->unk10) << 12) / 360;
        rot.vz = a;
        RotMatrixZYX(&rot, (MATRIX *)D_800B4E24_roomModels[o->unkC].rotOrMtx);
        break;
    case SWINGHIT_SWING_BACK:
        if (--o->unk6 <= 0) {
            a = ((-o->unkE) << 12) / 360;
            o->state = SWINGHIT_REST;
            o->unk6 = 0;
        } else {
            base = ((-o->unkE) << 12) / 360;
            a = base + (((ABS(o->unk10 - o->unkE) * o->unk6) / o->unk12) << 12) / 360;
        }

        rot.vy = 0;
        rot.vx = 0;
        rot.vz = a;
        RotMatrixZYX(&rot, (MATRIX *)D_800B4E24_roomModels[o->unkC].rotOrMtx);
        break;
    case 4:
        break;
    }

    if (o->unkC < 0) {
        return 0;
    }

    rot.vy = 0;
    rot.vx = 0;
    rot.vz = a;
    RotMatrixZYX(&rot, &m);
    rot.vx = 0;
    rot.vy = 0x980;
    rot.vz = 0;
    ApplyMatrixSV(&m, &rot, &out);

    if (ABS(D_800EC2CC_playerPosZ - D_800B4E24_roomModels[o->unkC].posZ) < 0x80) {
        if (ABS(D_800EC2C4_playerPosX - D_800B4E24_roomModels[o->unkC].posX) < abs(out.vx)) {
            h = D_800B4E24_roomModels[o->unkC].posY - (out.vy * ABS(D_800EC2C4_playerPosX - D_800B4E24_roomModels[o->unkC].posX)) / abs(out.vx);
            if (D_800EC2A0_player.posY < h) {
                return 0;
            }

            if (D_800EC2A0_player.posY - D_800EC2A0_player.height > h + 0x200) {
                return 0;
            }

            rot.vy = 0;
            rot.vx = 0;

            if (D_800B4E24_roomModels[o->unkC].posZ < D_800EC2A0_player.posZ) {
                rot.vz = 0x1000;
                off = -0x80;
            } else {
                rot.vz = -0x1000;
                off = 0x80;
            }

            e = Collision_AllocShape_80072280();
            if (e != 0) {
                e->dir = rot;
                e->x = D_800EC2A0_player.posX;
                e->y = D_800EC2A0_player.posY;
                e->z = D_800EC2A0_player.posZ + off;
                e->radius = 0x100;
                e->attack = 1;
                e->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
                Collision_Set_80071EA4(6, e, 0);
            }
        }
    }

    return 0;
}

s32 Mechanism_HideIfProgressInit_8014277C(Mechanism *e) {
    RoomObj *obj;

    if (Save_ProgressByte_8009648C(5) == SAVE_PROGRESS_DONE) {
        obj = &D_800EC410_game.roomObjs[e->roomObj];
        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].areaMask = 0;
        }
    }

    return 0;
}

s32 Mechanism_Nop_80142800(void) {
    return 0;
}

// ---- Specter Land ---------------------------------------------------------

// Player update for playerMode 2 (Player_Update's case 2): loops anim set 0's first animation, turns a new R1 or R2 press (held & changed & 0xA) into the hop request moveY = -1, and draws Spike on his root matrix (the car's, set by SpecterLand_RideUpdate).
void SpecterLand_RidePlayerUpdate_80142808(void) {
    SVECTOR sv;

    D_800EC2A0_player.state = PLAYER_STATE_IDLE;
    D_800EC2A0_player.blendTimer = 0;
    D_800EC2A0_player.animFrame++;
    D_800EC2A0_player.animData = D_800F4EA0_playerAnimSets[0].frames;

    if ((D_800F4EA0_playerAnimSets[0].states->end < D_800EC2A0_player.animFrame) ||
        (D_800EC2A0_player.animFrame < D_800F4EA0_playerAnimSets[0].states->start)) {
        D_800EC2A0_player.animFrame = D_800F4EA0_playerAnimSets[0].states->start;
    }

    if ((D_800E53E0_pad.held & D_800E53E0_pad.changed) & (PAD_R2 | PAD_R1)) {
        D_800EC2D4_playerMoveY = -1;
    } else {
        D_800EC2D4_playerMoveY = 0;
    }

    Anim_DecodeFrame_80014D90((SkinnedModel *)&D_800EC2A0_player);

    if (D_800EC2A0_player.flags & PLAYER_FLAG_ROOT_MATRIX) {
        *D_800EC2A0_player.boneMats = D_800EC2A0_player.rootMat;
        sv.vx = D_800EC2A0_player.rootMat.t[0];
        sv.vy = D_800EC2A0_player.rootMat.t[1];
        sv.vz = D_800EC2A0_player.rootMat.t[2];
        ApplyMatrix(D_800EC2A0_player.boneMats, &sv, &(D_800EC2A0_player.boneMats)->t[0]);
    }

    Matrix_RotateY_80014770(0x400, D_800EC2A0_player.boneMats);
    Model_BuildBoneMats_80015524((SkinnedModel *)&D_800EC2A0_player, 7);
    Model_ProjectVerts_80016A80((SkinnedModel *)&D_800EC2A0_player);
    Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)&D_800EC2A0_player);
    D_800EC2A0_player.flags = 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x48 (D_800AF948_mechanismTables).
MechanismHandler D_80142AE0[] = {
    { Mechanism_RideTripInit_80140AC4, Mechanism_RideTripUpdate_80140D18, 0 },
    { Mechanism_RideNoHopZone_80141C70, Mechanism_RideNoHopZone_80141C70, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x49 (D_800AF948_mechanismTables).
MechanismHandler D_80142B10[] = {
    { Mechanism_RideObstacleInit_801415D4, Mechanism_RideObstacleUpdate_801415E0, 0 },
    { 0 },
};

// Room 0x4A (D_800AF948_mechanismTables).
MechanismHandler D_80142B28[] = {
    { Mechanism_RandomObstaclesInit_801419AC, (s32 (*)(Mechanism *))Mechanism_Nop_80141C68, 0 },
    { Mechanism_RideObstacleInit_801415D4, Mechanism_RideObstacleUpdate_801415E0, 0 },
    { Mechanism_RideNoHopZone_80141C70, Mechanism_RideNoHopZone_80141C70, 0 },
    { Mechanism_RideCueSE_80141CD4, Mechanism_RideCueSE_80141CD4, 0 },
    { 0 },
};

// Room 0x4B (D_800AF948_mechanismTables).
MechanismHandler D_80142B64[] = {
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { Mechanism_RideArriveInit_80140F30, (s32 (*)(Mechanism *))Mechanism_RideArriveUpdate_80140FE0, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { Mechanism_HideIfUnk8ZeroInit_80091768, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_800917DC, 0 },
    { Mechanism_SpecterLandLinkRunInit_8014134C, Mechanism_LinkRunUpdate_800949F8, 0 },
    { Mechanism_RideNoHopZone_80141C70, Mechanism_RideNoHopZone_80141C70, 0 },
    { Mechanism_ZoneCutsceneInit_80141F08, Mechanism_ZoneCutsceneUpdate_80141F6C, 0 },
    { Mechanism_SwingHitInit_80142054, Mechanism_SwingHitUpdate_801420E8, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};
