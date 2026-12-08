// enemy_shot.c: the enemies' shots (D_800B8DF0_enemyShots, 16 slots: missiles, bananas, bombs, bouncing
// rocks, and shots carried by a projectile), spawned, moved, given hit spheres and drawn,
// 0x80059300-0x8005AB14, EnemyShots_Init .. EnemyShots_Update in address order. One of the developers'
// original files, recovered from the link layout: nop padding closes the text on both sides (2 words
// after Zako_DebugDrawBox, 3 before Boss_RoomId at 0x8005AB20); its rodata (jump tables from
// jtbl_800A53F0), data (D_800AF8E0_missileLaunchProfiles) and bss (D_800B8DF0_enemyShots) are its own.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_RotTransPers
#include "ctx.h"
#include "player.h"
#include "game.h"
#include "collision.h"
#include "sound.h"
#include "camera.h"
#include "gpuwords.h"
#include "zako.h"
#include "matrix.h"
#include "gadget.h"
#include "effect.h"
#include "roommodel.h"
#include "libgte.h"

#define RND() (D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1)

// The head of a projectile (projectile.c's Projectile, 0x38 bytes), as far as the enemy shots touch it.
typedef struct {
    u8 state;                           // 0x00 0 free, 3 flying, 1 ended, 2 timed out (1 and 2 end the shot)
    u8 pad1[7];
    s32 owner;                          // 0x08 collision owner of the projectile's shape
    u8 padC[0x22 - 0xC];
    s8 gravity;                         // 0x22 added to the y velocity each frame (motion mode 1)
    u8 pad23[0x2A - 0x23];
    s16 unk2A;                          // 0x2A copied to the collision shape's attack each frame; 0xC01 here
} Projectile;

// An enemy shot: D_800B8DF0_enemyShots[16], 0x30 bytes each.
typedef struct EnemyShot {
    CollisionShape *shape;              // 0x00 hit shape from EnemyShot_AddHitSphere, 0 at spawn
#ifdef APE_NATIVE
    uintptr_t owner;                    // 0x04 owning object (widened for 64-bit)
#else
    s32 owner;                          // 0x04 owning object (EnemyShot_Spawn owner), passed to Collision_Set
#endif
    Projectile *projectile;             // 0x08 the projectile of kinds 1, 2 and 10 (Projectile_Alloc_80084B98)
    u8 type;                            // 0x0C shot kind; 0 = free slot
    u8 steerDelay;                      // 0x0D missile: frames before it starts homing on Spike (effect 0x10B when it reaches 0)
    u8 startDelay;                      // 0x0E frames the shot stays hidden and still before it moves
    u8 nearSpike;                       // 0x0F missile: 1 once within ~0xC4 of Spike; then it stops homing and drops (vy += 2)
    u8 model;                           // 0x10 D_800F4CF0_itemModels index drawn for kinds 6 and up
    u8 frame;                           // 0x11 banana: texture frame (u = frame * 32)
    u8 frameTimer;                      // 0x12 banana: frames until the next texture frame (reload 2)
    u8 hide;                            // 0x13 nonzero: not drawn this frame (start delay, banana flicker)
    u8 u;                               // 0x14 FT4 texture u (banana: frame << 5)
    u8 v;                               // 0x15 FT4 texture v (banana 0x40)
    u8 w;                               // 0x16 FT4 sprite width in texels (banana 0x1F)
    u8 h;                               // 0x17 FT4 sprite height in texels (banana 0x1F)
    u16 clut;                           // 0x18 FT4 clut word (banana 0x7CAD)
    u16 tpage;                          // 0x1A FT4 tpage word (banana 0x5B)
    s16 x;                              // 0x1C position
    s16 y;                              // 0x1E
    s16 z;                              // 0x20
    s16 unk22;                          // 0x22
    s16 vx;                             // 0x24 velocity, added to the position each frame by kinds 5-9 (kind 5 only while airborne);
    s16 vy;                             // 0x26 also the direction the model of kinds 6 and up is drawn along (EnemyShots_Draw)
    s16 vz;                             // 0x28
    s16 ground;                         // 0x2A ground height under the shot (Ground_GetHeight_80043420)
    u8 pad2C[2];
    u16 timer;                          // 0x2E frame counter, cleared at spawn (kind 5, the banana, jumps it to 0x3C when it pops up; kinds 7-9 to 0x400 on the first bounce)
} EnemyShot;

// A missile launch profile: D_800AF8E0_missileLaunchProfiles[5], 12 bytes each.
typedef struct {
    SVECTOR dir;                        // launch velocity, turned to face Spike (ApplyMatrixSV)
    u8 startDelay;                      // copied to the missile's startDelay
    u8 steerDelay;                      // copied to the missile's steerDelay
    u8 padA[2];
} MissileLaunchProfile;

// RotTransPers' screen position and depth.
typedef struct {
    union { struct { s16 x; s16 y; } s; u32 xy; } u;
    s32 z;
} ScreenPos;

typedef struct {
    s32 unk0[4];
} Model;

typedef union { VECTOR v; SVECTOR sv; } VecUnion;

// Declared as returning s32 and taking sxy as ScreenPos *, p as s32 * and flag as s32 * (Sony's declaration in
// libgte.h: s32 RotTransPers(SVECTOR *v0, s32 *sxy, s32 *p, s32 *flag)): the shipped code in this file needs it.
extern s32 RotTransPers(SVECTOR *, ScreenPos *, s32 *, s32 *);

void EnemyShots_Draw_80059B74(void);
void EnemyShots_Update_80059FC4(void);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
EnemyShot D_800B8DF0_enemyShots[16];
MissileLaunchProfile D_800AF8E0_missileLaunchProfiles[] = {
    { { 0, -40, 0, 0 }, 0, 4, { 0 } }, { { -28, -10, -11, 0 }, 0, 1, { 0 } }, { { 23, -15, -15, 0 }, 0, 2, { 0 } },
    { { -14, -22, 5, 0 }, 0, 9, { 0 } }, { { 17, -25, 7, 0 }, 0, 7, { 0 } },
};

void EnemyShots_Init_80059300(void) {
    EnemyShot *p;
    s32 i;

    i = 0xF;
    p = D_800B8DF0_enemyShots;
    do {
        p->type = 0;
        i -= 1;
        p++;
    } while (i >= 0);
}

#ifdef APE_NATIVE
s32 EnemyShot_Spawn_80059324(SVECTOR *pos, void *owner, s32 type, uintptr_t param) {
#else
s32 EnemyShot_Spawn_80059324(SVECTOR *pos, void *owner, s32 type, s32 param) {
#endif
    SVECTOR v;
    MATRIX m;
    SVECTOR t;
    SVECTOR u;
    EnemyShot *e;
    MissileLaunchProfile *tb;
    s32 i;
    s32 n;
    s32 floor;
    s32 k;
    s16 c;
    u8 k8;
    s16 t16;

    if (type == 6) {
        n = 0;
        i = 15;
        e = D_800B8DF0_enemyShots;
        for (; i >= 0; i--, e++) {
            if (e->type == 6) {
                n++;
            }
        }

        if (n >= 4) {
            return 1;
        }
    }

    floor = Ground_GetHeight_80043420(pos->vx, pos->vy, pos->vz);
    i = 15;
    e = D_800B8DF0_enemyShots;
    for (; i >= 0; i--, e++) {
        if (e->type != 0) {
            continue;
        }

        e->timer = 0;
        e->shape = 0;
        e->owner = PTOI(s32, owner);
        e->x = pos->vx;
        e->y = pos->vy;
        e->z = pos->vz;
        e->frameTimer = 1;
        e->steerDelay = 0;
        e->ground = floor;
        e->frame = 0;
        e->hide = 0;
        e->unk22 = 0;
        e->startDelay = 0;
        e->nearSpike = 0;

        switch (type) {
        case 6:
            k8 = param;
            if (k8 >= 5) {
                k8 = 0;
            }

            v.vx = D_800EC2A0_player.posX - pos->vx;
            v.vy = 0;
            v.vz = D_800EC2A0_player.posZ - pos->vz;
            tb = &D_800AF8E0_missileLaunchProfiles[k8];
            VectorNormalSS(&v, &v);
            Matrix_FromDirXZ_80014824((u16 *)&v, (u16 *)&m);
            ApplyMatrixSV(&m, &tb->dir, &v);
            e->vx = v.vx;
            e->vy = v.vy;
            e->vz = v.vz;
            e->startDelay = tb->startDelay;
            e->steerDelay = tb->steerDelay;
            e->model = 1;
            Sound_PlaySE_800878D0(SE_MISSILE_LAUNCH);
            break;
        case 7:
            e->model = 3;
            t16 = (D_800EC2A0_player.posY - pos->vy) / 3;
            if (t16 < -0x400) {
                c = -0x400;
            } else if (t16 > 0x400) {
                c = 0x400;
            } else {
                c = t16;
            }

            t.vx = D_800EC2A0_player.posX + D_800EC2A0_player.moveX * 16 - pos->vx;
            t.vy = 0;
            t.vz = D_800EC2A0_player.posZ + D_800EC2A0_player.moveZ * 16 - pos->vz;
            t.vx = t.vx * (0x400 - c) >> 10;
            t.vz = t.vz * (0x400 - c) >> 10;
            e->vx = t.vx / 24;
            e->vz = t.vz / 24;
            e->vy = -0x30;
            break;
        case 8:
            e->model = 4;
            memset(&u, 0, 8);
            u.vx = D_800EC2A0_player.posX - pos->vx;
            u.vz = D_800EC2A0_player.posZ - pos->vz;
            t = u;
            e->vx = t.vx / 128;
            e->vz = t.vz / 128;
            e->vy = -6;
            break;
        case 9:
            e->model = 4;
            memset(&u, 0, 8);
            u.vx = D_800EC2A0_player.posX - pos->vx;
            u.vz = D_800EC2A0_player.posZ - pos->vz;
            t = u;
            e->vx = t.vx / 32;
            e->vz = t.vz / 32;
            e->vy = -0xF;
            break;
        case 5:
            e->vy = -0x14;
            e->tpage = 0x5B;
            e->clut = 0x7CAD;
            e->frameTimer = 3;
            e->vx = 0;
            e->vz = 0;
            e->w = 0x1F;
            e->h = 0x1F;
            break;
        case 1:
            t.vx = ((SVECTOR *)param)->vx;
            t.vy = ((SVECTOR *)param)->vy;
            t.vz = ((SVECTOR *)param)->vz;

            if ((e->projectile = (Projectile *)Projectile_Alloc_80084B98()) == 0) {
                return 1;
            }

            Projectile_SetLife_80084C88((char *)e->projectile, 0x38);
            Projectile_Set_80084C18((struct Projectile *)e->projectile, (SVECTOR *)&e->x, (s16 *)&t, 0);
            Projectile_SetTrail_80084C44((struct Projectile *)e->projectile, 1);
            Projectile_SetHitEffect_80084D48((struct Projectile *)e->projectile, 0x10A, 0x6B, 0x59);
            e->projectile->owner = e->owner;
            Effect_Spawn_80069918(0x10B, &e->x);
            break;
        case 10:
            e->model = 0xC;
            memset(&u, 0, 8);
            u.vx = D_800EC2A0_player.posX - e->x;
            u.vz = D_800EC2A0_player.posZ - e->z;
            t = u;
            VectorNormalSS(&t, &t);

            switch (param) {
            case 0:
            default:
                t.vx /= 128;
                t.vz /= 128;
                k = PROJECTILE_SURFACE_BOUNCE | PROJECTILE_MOTION_GRAVITY;
                t.vy = 0x2E;
                break;
            case 1:
                t.vx /= 128;
                t.vz /= 128;
                k = 0x41;
                t.vy = 0x2E;
                break;
            }

            e->vx = t.vx;
            e->vy = t.vy;
            e->vz = t.vz;

            if ((e->projectile = (Projectile *)Projectile_Alloc_80084B98()) == 0) {
                return 1;
            }

            Projectile_Set_80084C18((struct Projectile *)e->projectile, (SVECTOR *)&e->x, (s16 *)&t, k);
            e->projectile->owner = e->owner;
            e->projectile->gravity = 8;
            e->projectile->unk2A = 0xC01;
            break;
        case 2:
            u.vx = ((SVECTOR *)param)->vx;
            u.vy = ((SVECTOR *)param)->vy;
            u.vz = ((SVECTOR *)param)->vz;

            if ((e->projectile = (Projectile *)Projectile_Alloc_80084B98()) == 0) {
                return 1;
            }

            Projectile_Set_80084C18((struct Projectile *)e->projectile, (SVECTOR *)&e->x, (s16 *)&u, 0);
            Projectile_SetTrail_80084C44((struct Projectile *)e->projectile, 2);
            Projectile_SetHitEffect_80084D48((struct Projectile *)e->projectile, 0x112, 0x5A, 0xFF);
            e->projectile->owner = e->owner;
            Effect_Spawn_80069918(0x118, &e->x);
            break;
        case 3:
        case 4:
            e->vx = 0;
            e->vy = 0;
            e->vz = 0;
            break;
        }

        e->type = type;
        return 0;
    }

    return 1;
}

void EnemyShot_AddHitSphere_80059A74(EnemyShot *w, s16 radius, s16 attack, s16 collFlags) {
    CollisionShape *p;

    p = Collision_AllocShape_80072280();
    w->shape = p;

    if (p != 0) {
        p->x = w->x;
        w->shape->y = w->y - 0x40;
        w->shape->z = w->z;
        w->shape->radius = radius;
        w->shape->attack = attack;
        w->shape->flags = collFlags;
        Collision_Set_80071EA4(6, w->shape, (void *)w->owner);
    }
}

void EnemyShots_UpdateAndDraw_80059B28(void) {
    if (!(D_800EC410_game.freezeFlags & (FREEZE_MONKEYS | FREEZE_ZAKO))) {
        EnemyShots_Update_80059FC4();
    }

    EnemyShots_Draw_80059B74();
}

// PolyFT4Words fields as EnemyShots_Draw_80059B74 uses them:
//   +0x0 (addr)
//   +0x3 (len)
void EnemyShots_Draw_80059B74(void) {
    MATRIX m;
    VECTOR v2;
    VecUnion u;
    ScreenPos o;
    EnemyShot *e;
    s32 i;
    s32 d;
    s16 x;
    s32 y;
    s32 x1;
    u32 xl;
    s16 w;
    s16 h;
    s16 x0;
    s32 y0;
    PolyFT4Words *p;
    OtTag *ot;

    // dead store (y is set before every use); needed for the byte match
    y = 0;
    i = 15;
    e = D_800B8DF0_enemyShots;
    for (; i >= 0; i--, e++) {
        if (e->type == 0 || e->hide != 0 || e->type < 5) {
            continue;
        }

        if (e->type >= 6) {
            memset(&u, 0, 0x10);
            u.v.vx = e->x;
            u.v.vy = e->y;
            u.v.vz = e->z;
            v2 = u.v;
            Shadow_Draw_8001F624((s32 *)&v2, e->ground, 0x20, 0);
            Matrix_FromDir_8001486C((SVECTOR *)&e->vx, &m);
            m.t[0] = e->x;
            m.t[1] = e->y;
            m.t[2] = e->z;
            CompMatrix(&D_800E7980_viewMatrix, &m, &m);
            Model_ProjectRigid_800161E0((GadgetModel *)&D_800F4CF0_itemModels[e->model], &m, D_800E7DC0_projVerts);
            Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)&D_800F4CF0_itemModels[e->model]);
            continue;
        }

        SetRotMatrix(&D_800E7980_viewMatrix);
        SetTransMatrix(&D_800E7980_viewMatrix);
        u.sv.vx = e->x;
        u.sv.vy = e->y;
        u.sv.vz = e->z;
        d = RotTransPers(&u.sv, &o, &o.z, &o.z);
        if (d <= 0 || d >= 0x1000) {
            continue;
        }

        x = o.u.s.x;
        {
            // yy: y is loaded ahead of the x test but copied after it; needed for the byte match
            s32 yy = o.u.s.y;

            if ((u16)(x + 0x20) > 0x1C0 || (y = yy) < -0x20 || y > 0x120) {
                continue;
            }
        }

        w = e->w * 0x148 / d;
        h = e->h * 0x148 * 0x11D00 / 0x16800 / d;
        p = (PolyFT4Words *)D_800EC410_game.prim;
        x0 = x - w / 2;
        xl = x0 & 0xFFFF; x1 = x0 + w;
        y0 = y - h;
        o.u.xy = (y0 << 16) | xl;
        ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        p->tag.len = 9;
        p->c0 = 0x2D000000;
        p->xy0 = o.u.xy;
        p->xy1 = (y0 << 16) | x1;
        p->xy2 = (y << 16) | xl;
        p->xy3 = (y << 16) | x1;
        p->uv0 = ((e->v << 8) | e->u) | (e->clut << 16);
        p->uv1 = ((e->v << 8) | (e->u + e->w)) | (e->tpage << 16);
        p->uv2 = e->u | ((e->v + e->h) << 8);
        p->uv3 = ((e->v + e->h) << 8) | (e->u + e->w);
        p->tag.addr = ot[d].addr;
        ot[d].addr = PTOI(u32, p);
        p++; D_800EC410_game.prim = p;
    }
}

void EnemyShots_Update_80059FC4(void) {
    EnemyShot *p;
    s32 i;
    s32 d;
    s32 g;
    SVECTOR dir;
    SVECTOR toPlayer;

    for (i = 15, p = D_800B8DF0_enemyShots; i >= 0; i--, p++) {
        if (p->type == 0) {
            continue;
        }

        if (p->startDelay != 0) {
            p->startDelay--;
            p->hide = 1;
            continue;
        }

        p->hide = 0;

        switch (p->type) {
        case 5:
            p->frameTimer--;

            if (p->ground > p->y) {
                p->x += p->vx;
                p->y += p->vy;
                p->z += p->vz;
                p->vy += 6;

                if (p->frameTimer == 0) {
                    p->frameTimer = 2;

                    if (p->frame < 4) {
                        p->frame++;
                    }
                }

                if (p->y >= p->ground) {
                    p->y = p->ground;
                    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &p->x);
                }
            } else {
                if (p->frameTimer == 0) {
                    p->frameTimer = 2;

                    if (p->frame < 7) {
                        p->frame++;
                    }
                }

                if (++p->timer >= 0x5A) {
                    p->type = 0;
                }

                if (p->timer >= 0x3C) {
                    if (p->timer & 1) {
                        p->hide = 1;
                    }
                } else if ((p->x - D_800EC2A0_player.posX) * (p->x - D_800EC2A0_player.posX) + (p->y - D_800EC2A0_player.posY) * (p->y - D_800EC2A0_player.posY) +
                               (p->z - D_800EC2A0_player.posZ) * (p->z - D_800EC2A0_player.posZ) < 0x1900) {
                    p->frame = 0;
                    p->vy = -0x20;
                    p->timer = 0x3C;
                    p->vx = ((RND() >> 8) & 0x1F) - 0x10;
                    p->y += p->vy;
                    p->vz = ((RND() >> 8) & 0x1F) - 0x10;
                    p->frameTimer = 4;
                    EnemyShot_AddHitSphere_80059A74(p, 0x80, 0x600, 0);
                }
            }

            p->v = 0x40;
            p->u = (p->frame & 7) << 5;
            continue;
        case 6:
            p->timer++;
            D_800EC410_game.queryMode = GAME_QUERY_PAIRED;

            if (p->timer & 1) {
                p->ground = Ground_GetHeight_80043420(p->x, p->y, p->z);
            }

            if (p->ground - 0x40 < p->y || p->timer >= 0x5B || (p->shape != 0 && (p->shape->contact >> 28) == CONTACT_ATTACK_LANDED)) {
                p->type = 0;

                if ((p->y - p->ground >= 0 ? p->y - p->ground : -(p->y - p->ground)) < 0x154) {
                    p->y = p->ground;
                }

                Effect_Spawn_80069918(EFFECT_EXPLOSION, &p->x);
                Sound_PlaySE_800878D0(0x4D);
                Camera_Shake_80048A20(CAMERA_SHAKE_MEDIUM);
                continue;
            }

            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            Effect_Spawn_80069918(0x1A, &p->x);

            if (!(p->timer & 3)) {
                Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &p->x);
            }

            if (p->steerDelay != 0 && --p->steerDelay == 0) {
                Effect_Spawn_80069918(0x10B, &p->x);
            }

            if (p->nearSpike == 0) {
                if (p->steerDelay == 0) {
                memset(&toPlayer, 0, 8);
                toPlayer.vx = D_800EC2A0_player.moveX * 4 + D_800EC2A0_player.posX - p->x;
                toPlayer.vy = (D_800EC2A0_player.moveY * 2 - 0x80) + D_800EC2A0_player.posY - p->y;
                toPlayer.vz = D_800EC2A0_player.moveZ * 4 + D_800EC2A0_player.posZ - p->z;
                dir = toPlayer;
                VectorNormalSS(&dir, &dir);
                p->vx = (p->vx * 475) >> 9;
                p->vy = (p->vy * 475) >> 9;
                p->vz = (p->vz * 475) >> 9;
                p->vx += dir.vx >> 8;
                p->vy += dir.vy >> 8;
                p->vz += dir.vz >> 8;
                p->vx = (p->vx < -0x1C) ? -0x1C : (p->vx > 0x1C) ? 0x1C : p->vx;
                p->vy = (p->vy < -0x1A) ? -0x1A : (p->vy > 0x1A) ? 0x1A : p->vy;
                p->vz = (p->vz < -0x1C) ? -0x1C : (p->vz > 0x1C) ? 0x1C : p->vz;
                }
            } else {
                p->vy += 2;
            }

            g = p->y + 0x80;
            d = (p->x - D_800EC2A0_player.posX) * (p->x - D_800EC2A0_player.posX) + (g - D_800EC2A0_player.posY) * (g - D_800EC2A0_player.posY) +
                (p->z - D_800EC2A0_player.posZ) * (p->z - D_800EC2A0_player.posZ);

            if (d <= 0x960F) {
                p->nearSpike = 1;
            }

            if (d < 0x4000) {
                EnemyShot_AddHitSphere_80059A74(p, 0x28, 1, 0x200);
            }

            continue;
        case 7:
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;

            if (p->timer < 0x400) {
                p->vy += 4;
                if (p->vy >= 0x180) {
                    p->vy = 0x180;
                }

                if (p->vy > 0) {
                    p->ground = Ground_GetHeight_80043420(p->x, p->y, p->z);
                    if (p->y >= p->ground) {
                        p->y = p->ground;
                        p->vy = -0x14;
                        p->vx /= 4;
                        p->vz /= 4;
                        p->timer = 0x400;
                        Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &p->x);
                    }
                }

                if (p->shape != 0 && (p->shape->contact >> 28) == CONTACT_ATTACK_LANDED) {
                    p->vx = -p->vx / 4;
                    p->vz = -p->vz / 4;
                    p->vy = -0x16;
                    p->timer = 0x400;
                    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &p->x);
                    p->ground = Ground_GetHeight_80043420(p->x, p->y, p->z);
                }

                if (SquareRoot0((p->x - D_800EC2A0_player.posX) * (p->x - D_800EC2A0_player.posX) + (p->z - D_800EC2A0_player.posZ) * (p->z - D_800EC2A0_player.posZ)) < 0x80) {
                    EnemyShot_AddHitSphere_80059A74(p, 0x20, 1, 0);
                }
            } else {
                p->vy += 8;

                if (p->y >= p->ground) {
                    p->vy = -p->vy / 2;
                    if (p->vy >= -7) {
                        p->type = 0;
                    } else if (p->vy < -0xA) {
                        Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &p->x);
                    }
                }
            }

            p->timer++;
            continue;
        case 8:
        case 9:
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            p->vy += 4;

            if (p->timer < 0x400) {
                if (p->vy > 0) {
                    p->ground = Ground_GetHeight_80043420(p->x, p->y, p->z);
                    if (p->y >= p->ground) {
                        p->y = p->ground;
                        p->vy = -0x14;

                        if (p->type == 8) {
                            p->vx = p->vx * 4;
                            p->vz = p->vz * 4;
                        }

                        p->timer = 0x400;
                        Effect_Spawn_80069918(EFFECT_PUFF, &p->x);
                    }

                    if (SquareRoot0((p->x - D_800EC2A0_player.posX) * (p->x - D_800EC2A0_player.posX) + (p->z - D_800EC2A0_player.posZ) * (p->z - D_800EC2A0_player.posZ)) < 0x80) {
                        EnemyShot_AddHitSphere_80059A74(p, 0x50, 0, 0);
                    }
                }
            } else {
                if (p->y >= p->ground) {
                    p->vy = -p->vy / 2;
                    if (p->vy >= -7) {
                        p->type = 0;
                    } else if (p->vy < -0xA) {
                        Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &p->x);
                    }
                }
            }

            p->timer++;
            continue;
        case 10:
            if (p->projectile->state - 1 < 2U) {
                p->type = 0;
                Effect_Spawn_80069918(EFFECT_EXPLOSION, &p->x);
                Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
                Sound_PlaySE_800878D0(0x4D);
            }

            continue;
        case 1:
        case 2:
            if (p->projectile->state - 1 < 2U) {
                p->type = 0;
            }

            continue;
        case 3:
            if (p->timer == 0) {
                EnemyShot_AddHitSphere_80059A74(p, 0xC8, 0, 0x102);
            }

            if (p->timer == 1) {
                p->type = 0;
            }

            p->timer++;
            continue;
        case 4:
            if (p->timer == 0) {
                EnemyShot_AddHitSphere_80059A74(p, 0xC8, 1, 0x201);
            }

            if (p->timer == 1) {
                p->type = 0;
            }

            p->timer++;
            continue;
        default:
            continue;
        }
    }
}
