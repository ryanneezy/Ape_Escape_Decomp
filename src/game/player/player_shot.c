// player_shot.c: the player's shots (D_800BF3C0_playerShots, 4 slots on top of the projectile pool:
// Slingshot bullets, the guided bullets' three rounds, the tank's cannon and machine gun, the kind-6
// blast) and the Slingshot lock-on ring, 0x80085300-0x8008610C, PlayerShots_Clear ..
// Slingshot_DrawLockOnRing in address order. One of the developers' original files, recovered from
// the link layout: nop padding closes the text on both sides (1 word after Projectiles_Move, 1 before
// Sound_Init at 0x80086110), and its data is its own: rodata jtbl_800A62C0, data D_800B2A20_guidedShotAngles (the next
// file's starts on a padded 16-byte boundary at D_800B2A70_roomSoundLoops) and bss D_800BF3C0_playerShots.
#include "ctx.h"
#include "game.h"
#include "player.h"
#include "camera.h"
#include "gadget.h"
#include "collision.h"
#include "sound.h"
#include "pad.h"
#include "effect.h"
#include "matrix.h"
#include "roommodel.h"
#include "libgte.h"

// The lock-on ring's textured quad.
typedef struct {
    u32 addr:24;
    u32 len:8;
    u32 rgbc;
    u32 xy0;
    u32 uv0clut;
    u32 xy1;
    u32 uv1tpage;
    u32 xy2;
    u16 uv2;
    u16 pad2;
    u32 xy3;
    u16 uv3;
    u16 pad3;
} Poly;

// A shot's projectile: the fields of a D_800F5440_projectiles slot (projectile.c's Projectile, 0x34
// bytes) that this file touches.
typedef struct ShotProjectile {
    u8 state;                           // 0x00 Projectile.state, PROJECTILE_* (include/gadget.h)
    u8 pad1[2];
    u8 unk3;
    u8 pad4[4];
    void *owner;                        // 0x08 collision owner of the projectile's shape (Spike)
    u8 padC[0x10];
    s16 velX;                           // 0x1C projectile velocity x
    s16 velY;                           // 0x1E projectile velocity y
    s16 velZ;                           // 0x20 projectile velocity z
    u8 pad22[8];
    s16 unk2A;
    s16 collFlags;                      // 0x2C flags copied into the projectile's collision shape each frame
} ShotProjectile;

// A player shot: D_800BF3C0_playerShots[4], 0x1C bytes each.
typedef struct PlayerShot {
    CollisionShape *shape;              // 0x00 collision shape of the kind-6 blast
    ShotProjectile *proj;               // 0x04 its projectile (D_800F5440_projectiles slot)
    Vec3s *target;                 // 0x08 lock-on target (SlingLockOn.target), 0 = none
    s16 posX;                           // 0x0C shot position x (PlayerShot_Spawn's pos)
    s16 posY;                           // 0x0E shot position y
    s16 posZ;                           // 0x10 shot position z
    u8 kind;                            // 0x12 shot kind (SHOT_*, include/gadget.h), 7 = spent pellet falling, 0 = free
    u8 timer;                           // 0x13 frame counter of kinds 6 and 7
    s16 velX;                           // 0x14 spent pellet velocity x
    s16 velY;                           // 0x16 velocity y (+0xC gravity per frame)
    s16 velZ;                           // 0x18 velocity z
    u8 pad1A[2];
} PlayerShot;

extern void func_8014263C(s16 *, SVECTOR *);
extern void func_8014022C(s16 *, SVECTOR *);

// ---- Player shots ------------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
PlayerShot D_800BF3C0_playerShots[4];
s32 D_800B2A20_guidedShotAngles[] = { 0, -170, 170 };
u8 D_800B2A2C_playerShotModels[20] = { 0, 0, 11, 1, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

void PlayerShots_Clear_80085300(void) {
    PlayerShot *e;
    s32 i;

    i = 3;
    e = &D_800BF3C0_playerShots[0];
    do {
        e->kind = 0;
        i--;
        e++;
    } while (i >= 0);
}

#ifdef APE_NATIVE
s32 PlayerShot_Spawn_80085324(SVECTOR *pos, void *dir, s32 kind, uintptr_t lockOn) {
#else
s32 PlayerShot_Spawn_80085324(SVECTOR *pos, void *dir, s32 kind, s32 lockOn) {
#endif
    SVECTOR v;
    PlayerShot *e;
    ShotProjectile *o;
    s32 i;
    s32 da = 0, db = 1; // dead: flow deletes these; they only raise loop.c's insn count so the jump-table address is not hoisted

    e = D_800BF3C0_playerShots;
    for (i = 3; i >= 0; i--, e++) {
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;
        da += db; db += da;

        if (e->kind != 0) {
            continue;
        }

        o = (ShotProjectile *)Projectile_Alloc_80084B98();
        if (o == 0) {
            break;
        }

        e->proj = o;
        e->target = (Vec3s *)lockOn;
        e->kind = kind;
        Projectile_SetLife_80084C88((char *)o, 0x1E);
        e->posX = pos->vx;
        e->posY = pos->vy;
        e->posZ = pos->vz;

        if (D_800E6990_cameraCtl.slingshotAim == 1) {
            e->posX = D_800F4410_gameHi.cameraEye.vx;
            e->posZ = D_800F4410_gameHi.cameraEye.vz;
            e->posY = D_800F4410_gameHi.cameraEye.vy;

            if (kind == SHOT_CANNON) {
                e->posY = D_800F4410_gameHi.cameraEye.vy + 0x20;
            }
        }

        VectorNormalSS(dir, &v);
        v.vx = v.vx / 20;
        v.vy = v.vy / 20;
        v.vz = v.vz / 20;
        Projectile_Set_80084C18((struct Projectile *)o, (SVECTOR *)&e->posX, (s16 *)&v, 0);

        switch (kind) {
        case SHOT_MACHINE_GUN:
            Sound_PlaySE_800878D0(SE_MACHINE_GUN_SHOT);

            if (D_800E6990_cameraCtl.slingshotAim != 1) {
                Effect_Spawn_80069918(0x10B, &e->posX);
            }

            o->unk2A = 0xD04;
            o->collFlags = COLLSHAPE_KNOCK_AIRBORNE | 1;
            Projectile_SetHitEffect_80084D48((struct Projectile *)o, 0x111, 0x5F, 0x22);
            Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x6E, 4);
            break;
        default:
        case SHOT_NORMAL:
            o->unk2A = 0xD02;
            o->collFlags = COLLSHAPE_KNOCK_AIRBORNE | 1;
            Projectile_SetHitEffect_80084D48((struct Projectile *)o, 0x111, 0x5F, 0x22);
            Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x6E, 4);
            break;
        case SHOT_CANNON:
            o->unk2A = 0x836;
            o->collFlags = COLLSHAPE_KNOCK_AIRBORNE | 3;
            Sound_PlaySE_800878D0(0x77);
            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xF0, 5);
            Projectile_SetHitEffect_80084D48((struct Projectile *)o, 4, 0x79, 0x79);
            Projectile_SetLife_80084C88((char *)o, 0x1E);
            o->velY -= 0x20;
            break;
        case SHOT_FLASH:
            o->unk2A = 0xE36;
            o->collFlags = COLLSHAPE_KNOCK_AIRBORNE | 3;
            Projectile_SetHitEffect_80084D48((struct Projectile *)o, 4, 0x79, 0x79);
            Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x6E, 4);
            break;
        case SHOT_GUIDED:
            o->unk2A = 0xF24;
            o->collFlags = COLLSHAPE_KNOCK_AIRBORNE | 2;
            Projectile_SetHitEffect_80084D48((struct Projectile *)o, 0x112, 0x4F, 0x4F);

            if (lockOn != 0) {
                o->velY = -0x3C;
                Projectile_SetLife_80084C88((char *)o, 0x5A);
            }

            Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x6E, 4);
            break;
        case 6:
            o->unk2A = 0xE36;
            o->collFlags = COLLSHAPE_KNOCK_AIRBORNE | 3;
            Projectile_SetHitEffect_80084D48((struct Projectile *)o, 0, 0xFF, 0xFF);
            e->timer = 0;
            Effect_SpawnGlow_8006EDD8((Bytes8 *)pos, 0, 0x1D6, 0);
            break;
        }

        if (D_800E6990_cameraCtl.slingshotAim != 1) {
            Projectile_SetTrail_80084C44((struct Projectile *)o, 0);
        }

        o->owner = &D_800EC2A0_player;
        o->unk3 = 2;
        return 1;
    }

    return 0;
}

// Fires a shot of `kind` (SHOT_*, include/gadget.h). A guided bullet (SHOT_GUIDED) is three rounds: one shot per
// lock-on in D_800F5150_slingLockOns, each turned by the next angle of D_800B2A20_guidedShotAngles.
s32 PlayerShot_Fire_80085700(void *pos, void *dir, s32 kind) {
    MATRIX mtx;
    SVECTOR vec;
    SVECTOR *out;
    s32 *ang;
    SlingLockOn *lock;
    s32 i;

    if (kind != SHOT_GUIDED) {
        return PlayerShot_Spawn_80085324(pos, dir, kind, 0);
    }

    i = 0;
    out = &vec;
    lock = D_800F5150_slingLockOns;
    ang = D_800B2A20_guidedShotAngles;
    do {
        Matrix_Identity_8004639C(&mtx);
        RotMatrixY(*ang, &mtx);
        ang++;
        i++;
        ApplyMatrixSV(&mtx, dir, out);
        PlayerShot_Spawn_80085324(pos, out, SHOT_GUIDED, lock->target);
        lock++;
    } while (i < 3);

    return 0;
}

void PlayerShots_Update_800857CC(void) {
    MATRIX m;
    MATRIX m2;
    SVECTOR v;
    PlayerShot *e;
    s32 i;
    s32 y;
    s16 t;
    CollisionShape *p;
    u16 k;

    Matrix_Identity_8004639C(&m2);
    RotMatrixZ((D_800EC410_game.frame & 0xF) << 8, &m2);
    e = D_800BF3C0_playerShots;
    for (i = 3; i >= 0; i--, e++) {
        if (e->kind == 0) {
            continue;
        }

        if ((u8)(e->proj->state - 1) < 2) {
            switch (e->kind) {
            case 5:
                e->kind = 0;
                Effect_Spawn_80069918(EFFECT_EXPLOSION_2, &e->posX);
                v.vx = D_800EC2A0_player.posX - e->posX;
                v.vy = 0;
                v.vz = D_800EC2A0_player.posZ - e->posZ;
                k = D_800EC410_game.room;
                if (k == ROOM_BUILDA4) {
                    func_8014263C(&e->posX, &v);
                } else if (k == ROOM_PLANTB1) {
                    func_8014022C(&e->posX, &v);
                }
                break;
            case 2:
                Effect_Spawn_80069918(EFFECT_EXPLOSION, &e->posX);
                e->velZ = 0;
                e->velY = 0;
                e->velX = 0;
                PlayerShot_Fire_80085700(&e->posX, &e->velX, 6);
                Effect_Spawn_80069918(EFFECT_FLASH_YELLOW_2, &e->posX);
                e->kind = 0;
                break;
            default:
                e->kind = 0;
                break;
            case 1:
                if (e->proj->state == PROJECTILE_TIMED_OUT) {
                    e->kind = 0;
                    break;
                }

                e->kind = 7;
                e->timer = 0;
                e->velX = -e->proj->velX / 8;
                e->velZ = -e->proj->velZ / 8;
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                e->velY = -((D_800AE9D0_rand1 >> 8) & 0x3F);
                break;
            }

            continue;
        }

        switch (e->kind) {
        case 7:
            e->posX += e->velX;
            e->posY += e->velY;
            e->posZ += e->velZ;
            e->timer++;
            e->velY += 0xC;
            y = Ground_GetHeight_80043420(e->posX, e->posY, e->posZ) - 0x20;
            if (e->posY >= (s16)y) {
                e->posY = y;
                e->velX /= 2;
                t = -e->velY / 3;
                e->velY = t;
                e->velZ /= 2;

                if (t >= -0x13) {
                    e->kind = 0;
                } else {
                    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &e->posX);
                }
            }

            if (e->timer >= 0x3C) {
                e->kind = 0;
            }
            break;
        case 5:
            Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &e->posX);
            e->proj->velY += 4;
            break;
        case 3:
            if (e->target != 0) {
                e->proj->velX = e->proj->velX * 925 >> 10;
                e->proj->velY = e->proj->velY * 925 >> 10;
                e->proj->velZ = e->proj->velZ * 925 >> 10;
                v.vx = e->target->x - e->posX;
                v.vy = e->target->y - (s16)(e->posY + 0x40);
                v.vz = e->target->z - e->posZ;
                VectorNormalSS(&v, &v);
                e->proj->velX += v.vx >> 8;
                e->proj->velY += v.vy >> 8;
                e->proj->velZ += v.vz >> 8;
                e->proj->velX = e->proj->velX < -0x60 ? -0x60 : (e->proj->velX > 0x60 ? 0x60 : e->proj->velX);
                e->proj->velY = e->proj->velY < -0x60 ? -0x60 : (e->proj->velY > 0x60 ? 0x60 : e->proj->velY);
                e->proj->velZ = e->proj->velZ < -0x60 ? -0x60 : (e->proj->velZ > 0x60 ? 0x60 : e->proj->velZ);
            }
            break;
        case 6:
            if (++e->timer >= 10) {
                e->kind = 0;
                break;
            }

            e->shape = p = Collision_AllocShape_80072280();
            if (p != 0) {
                p->x = e->posX;
                e->shape->y = e->posY;
                e->shape->z = e->posZ;
                e->shape->radius = e->timer * 48;
                e->shape->attack = 0xE36;
                e->shape->flags = COLLSHAPE_KNOCK_AIRBORNE | 3;
                Collision_Set_80071EA4(COLLISION_PLAYER_SHOT, e->shape, (CollisionOwner *)&D_800EC2A0_player);
            }
            break;
        }

        if (e->kind != 6) {
            Matrix_FromDir_8001486C((SVECTOR *)&e->proj->velX, &m);
            m.t[0] = e->posX;
            m.t[1] = e->posY;
            m.t[2] = e->posZ;
            CompMatrix(&m, &m2, &m);
            CompMatrix(&D_800E7980_viewMatrix, &m, &m);
            { GadgetModel *mp; s32 k; k = D_800B2A2C_playerShotModels[e->kind]; mp = D_800F4CF0_itemModels; Model_ProjectRigid_800161E0(&mp[k], &m, D_800E7DC0_projVerts); }
            { Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)(&D_800F4CF0_itemModels[D_800B2A2C_playerShotModels[e->kind]])); }
        }
    }
}

// ---- Slingshot lock-on ring --------------------------------------------------

// Draws the lock-on marker centred at screen (x, y): textured squares rotated by i and sized i * 3 + 0x14 for i = n + 4, n + 2, n (just i = 0 when n is 0), the outer two dimmer, so it shrinks as n counts down (in the running game it closes in onto the target). Slingshot_UpdateLockOn_8007A38C calls it for each D_800F5150_slingLockOns entry (the targets PlayerShot_Fire mode 3 aims at).
void Slingshot_DrawLockOnRing_80085ED8(s16 x, s16 y, s32 n) {
    Poly *p;
    OtTagBuf *b;
    s32 i;
    s32 ang;
    s32 c;
    s32 s;

    p = (Poly *)D_800EC410_game.prim;
    b = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    i = n;

    if (n > 0) {
        i = n + 4;
    }

    for (; i >= n; i -= 2) {
        ang = (i << 15) / 360;
        c = (rcos(ang) * (i * 3 + 0x14)) >> 12;
        s = (rsin(ang) * (i * 3 + 0x14)) >> 12;
        p->len = 9;

        if (i == n) {
            p->rgbc = 0x2E808080;
        } else {
            p->rgbc = 0x2E404040;
        }

        p->xy0 = ((y + s) << 16) | ((x + c) & 0xFFFF);
        p->xy1 = ((y - c) << 16) | ((x + s) & 0xFFFF);
        p->xy2 = ((y + c) << 16) | ((x - s) & 0xFFFF);
        p->xy3 = ((y - s) << 16) | ((x - c) & 0xFFFF);
        p->uv0clut = 0x7D6D00D8;

        if (i == n) {
            p->uv1tpage = 0x1B00F6;
        } else {
            p->uv1tpage = 0x7B00F6;
        }

        p->uv2 = 0x1ED8;
        p->uv3 = 0x1EF6;
        p->addr = b->ot[1].addr;
        b->ot[1].addr = PTOI(u32, p);
        p++;
    }

    D_800EC410_game.prim = p;
}
