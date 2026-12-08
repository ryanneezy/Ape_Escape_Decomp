// projectile.c: the projectile pool (D_800F5440_projectiles, 32 entries), 0x80084B30-0x800852FC,
// Projectiles_Init .. Projectiles_Move in address order. One of the developers' original files,
// recovered from the link layout: nop padding closes the text on both sides (2 words after
// Save_CountCoins, 1 before PlayerShots_Clear at 0x80085300).
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_VectorNormalSS
#include "ctx.h"
#include "collision.h"
#include "sound.h"
#include "gadget.h"
#include "effect.h"
#include "player.h"

// Declared as returning void and taking v0 as void * and v1 as void * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalSS(void *, void *);

// A projectile: D_800F5440_projectiles[32], 0x34 bytes each.
typedef struct Projectile {
    u8 state;                           // PROJECTILE_* (include/gadget.h)
    u8 flags;                           // PROJECTILE_MOTION_MASK / _SURFACE_MASK / _FLAG_TRAIL (include/gadget.h)
    u8 life;                            // frames left; 0 ends the projectile with reason 2
    u8 unk3;
    void (*onEnd)(struct Projectile *, s32); // end callback (p, reason): 0 hit (contact 6 or 0xB), 1 room surface (contact 0xA, written by Collision_UpdateAttack after Collision_QuerySurface), 2 life ran out
#ifdef APE_NATIVE
    uintptr_t owner;                    // collision owner (widened for 64-bit)
#else
    s32 owner;                          // collision owner of the projectile's shape
#endif
    CollisionShape *shape;              // this frame's collision shape (Collision_AllocShape), 0 after Projectile_End
    SVECTOR *pos;                       // position vector passed to Projectile_Set (the player shot's or enemy shot's own position), moved by the velocity each frame
    SVECTOR dir;                        // unit direction of the velocity, copied into the collision shape
    s16 velX;                           // velocity
    s16 velY;                           // velocity
    s16 velZ;                           // velocity
    s8 gravity;                         // added to velY each frame in motion mode 1 (y grows down); after a surface bounce, velY above -gravity ends the projectile
    u8 trailTexture;                    // trail strip texture: index into D_800B1C58_stripTextures (8-byte entries)
    u8 trailWidth;                      // trail strip width (Effect_DrawStrip's k)
    u8 trailLength;                     // trail length: the strip runs from pos back along -dir * trailLength >> 8
    u8 hitSE;                           // SE played at pos when the projectile ends with reason 0 (a hit, contact 6 or 0xB); 0xFF = none (Projectile_HitEffect)
    u8 surfaceSE;                       // SE played at pos when the projectile ends with reason 1 (a room-surface contact, 0xA); 0xFF = none (Projectile_HitEffect)
    u16 area;                           // last Room_AreaAt result; entering area kind (>> 12) 1 (water, as in Player_UpdateWaterEffects) spawns effect 0x100 at the surface, plays SE 0x72 and halves the velocity
    s16 unk2A;                          // copied to the collision shape's attack (1 by default)
    s16 collFlags;                      // copied into the collision shape's flags each frame
    s16 unk2E;
    s16 radius;                         // collision radius (0x40 by default)
    s16 endEffect;                      // Effect_Spawn id at pos when the projectile ends with reason 0 or 1 (Projectile_HitEffect; Projectile_SetHitEffect's first argument)
} Projectile;

// A trail style: D_800B2A10_trailStyles[], 3 bytes each (Projectile_SetTrail_80084C44).
typedef struct TrailStyle {
    u8 texture;                         // strip texture index (Projectile.trailTexture); D_800B2A10_trailStyles entry
    u8 width;                           // strip width (Projectile.trailWidth); D_800B2A10_trailStyles entry
    u8 length;                          // trail length (Projectile.trailLength); D_800B2A10_trailStyles entry
} TrailStyle;

// The area box Room_AreaAt_80079858 leaves in the scratchpad at 0x1F8003D4.
typedef struct ScratchAreaBox {
    u8 unk0[0xA];
    u16 y;                              // area box y (its base; y grows down)
    u8 unkC[4];
    u16 sizeY;                          // area box sizeY
} ScratchAreaBox;

void Projectiles_Move_80084D64(void);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
Projectile D_800F5440_projectiles[32];
TrailStyle D_800B2A10_trailStyles[] = { { 0, 7, 16 }, { 1, 7, 8 }, { 2, 5, 16 }, { 0 }, { 0 } };

void Projectiles_Init_80084B30(void) {
    s32 i;

    for (i = 31; i >= 0; i--) {
        D_800F5440_projectiles[i].state = PROJECTILE_FREE;
    }

    PlayerShots_Clear_80085300();
}

void Projectiles_UpdateAll_80084B70(void) {
    Projectiles_Move_80084D64();
    PlayerShots_Update_800857CC();
}

Projectile *Projectile_Alloc_80084B98(void) {
    s32 i;
    Projectile *p;

    for (i = 0; i < 0x20; i++) {
        p = &D_800F5440_projectiles[i];
        if (p->state == PROJECTILE_FREE) {
            p->onEnd = 0;
            p->flags = 0;
            p->life = 0x80;
            p->unk3 = 0;
            p->state = PROJECTILE_FLYING;
            p->owner = 0;
            p->shape = 0;
            p->unk2A = 1;
            p->collFlags = COLLSHAPE_KNOCK_AIRBORNE;
            p->radius = 0x40;
            p->surfaceSE = 0xFF;
            p->hitSE = 0xFF;
            return p;
        }
    }

    return 0;
}

void Projectile_Set_80084C18(Projectile *p, SVECTOR *pos, s16 *vel, u8 flags) {
    p->flags = flags;
    p->pos = pos;
    p->velX = vel[0];
    p->velY = vel[1];
    p->velZ = vel[2];
}

void Projectile_SetTrail_80084C44(Projectile *p, s32 trail) {
    p->flags |= PROJECTILE_FLAG_TRAIL;
    p->trailTexture = D_800B2A10_trailStyles[trail].texture;
    p->trailWidth = D_800B2A10_trailStyles[trail].width;
    p->trailLength = D_800B2A10_trailStyles[trail].length;
}

void Projectile_SetLife_80084C88(char *proj, char life)
{
    proj[2] = life;
}

void Projectile_End_80084C90(Projectile *p, s32 reason) {
    if (p->onEnd != 0) {
        p->onEnd(p, reason);
    }

    p->state = PROJECTILE_ENDED;
    p->shape = 0;
}

void Projectile_HitEffect_80084CD4(Projectile *p, s32 reason) {
    if (reason != 2) {
        Effect_Spawn_80069918(p->endEffect, p->pos);

        if (reason == 0) {
            if (p->hitSE != 0xFF) {
                Sound_PlaySEAt_80087AF8(p->hitSE, (Vec3u *)p->pos);
            }
        } else {
            if (p->surfaceSE != 0xFF) {
                Sound_PlaySEAt_80087AF8(p->surfaceSE, (Vec3u *)p->pos);
            }
        }
    }
}

void Projectile_SetHitEffect_80084D48(Projectile *p, s16 effect, u8 hitSE, u8 surfaceSE) {
    p->onEnd = Projectile_HitEffect_80084CD4;
    p->endEffect = effect;
    p->hitSE = hitSE;
    p->surfaceSE = surfaceSE;
}

void Projectiles_Move_80084D64(void) {
    SVECTOR splash;
    SVECTOR tmp;
    SVECTOR trailEnd;
    SVECTOR prevPos;
    ScratchAreaBox *sc;
    Projectile *p;
    SVECTOR *pos;
    s32 i;
    s32 type;
    s32 mode;
    s32 kind;
    u16 res;

    i = 0;
    #ifdef APE_NATIVE
    sc = (ScratchAreaBox *)((uintptr_t)psx_scratchpad + 0x3D4);
    #else
    sc = (ScratchAreaBox *)0x1F8003D4;
    #endif

    for (; i < 32; i++) {
        p = &D_800F5440_projectiles[i];
        if (p->state == PROJECTILE_FREE) {
            continue;
        }

        if ((u32)(p->state - 1) < 2) {
            p->state = PROJECTILE_FREE;
            continue;
        }

        p->life = p->life - 1;
        if (p->life == 0) {
            Projectile_End_80084C90(p, 2);
            p->state = PROJECTILE_TIMED_OUT;
            continue;
        }

        if (p->shape != 0) {
            type = p->shape->contact >> 28;
            if (type == CONTACT_ATTACK_LANDED || type == CONTACT_HIT_BY_ATTACK) {
                Projectile_End_80084C90(p, 0);
                continue;
            }

            if (type == 0xA) {
                mode = p->flags & PROJECTILE_SURFACE_MASK;
                if (mode == 0) {
                    p->pos->vx -= p->velX;
                    p->pos->vy -= p->velY;
                    p->pos->vz -= p->velZ;
                    Projectile_End_80084C90(p, 1);
                    continue;
                }

                if (p->velY > 0) {
                    if (mode == PROJECTILE_SURFACE_BOUNCE) {
                        p->velY = p->velY * -7 / 8;
                    } else {
                        p->velY = -p->velY / 2;
                        p->velX = p->velX / 2;
                        p->velZ = p->velZ / 2;
                    }
                }

                if (-p->gravity < p->velY) {
                    Projectile_End_80084C90(p, 1);
                    continue;
                }

                if (p->velY < -0x14) {
                    Sound_PlaySE_800878D0(0x51);
                    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, p->pos);
                }
            }
        }

        pos = p->pos;
        res = Room_AreaAt_80079858(pos->vx, pos->vy, pos->vz);
        kind = res >> 12;
        if (kind == 1 && (p->area >> 12) != kind) {
            memset(&tmp, 0, 8);
            tmp.vx = pos->vx;
            tmp.vy = sc->y - sc->sizeY;
            tmp.vz = pos->vz;
            splash = tmp;
            Effect_Spawn_80069918(EFFECT_SPLASH, &splash);
            p->velX = p->velX / 2;
            p->velY = p->velY / 2;
            p->velZ = p->velZ / 2;
            Sound_PlaySE_800878D0(SE_SPLASH);
        }

        p->area = res;

        switch (p->flags & PROJECTILE_MOTION_MASK) {
        case 0:
        default:
            pos->vx += p->velX;
            pos->vy += p->velY;
            pos->vz += p->velZ;
            break;
        case PROJECTILE_MOTION_GRAVITY:
            pos->vx += p->velX;
            pos->vy += p->velY;
            pos->vz += p->velZ;
            p->velY += p->gravity;
            break;
        }

        p->dir.vx = p->velX;
        p->dir.vy = p->velY;
        p->dir.vz = p->velZ;
        VectorNormalSS(&p->dir, &p->dir);

        p->shape = Collision_AllocShape_80072280();
        if (p->shape != 0) {
            p->shape->dir = p->dir;
            p->shape->x = pos->vx;
            p->shape->y = pos->vy;
            p->shape->z = pos->vz;
            p->shape->radius = p->radius;
            p->shape->attack = p->unk2A;
            p->shape->flags = p->collFlags;
            Collision_Set_80071EA4(7, p->shape, (CollisionOwner *)p->owner);
        }

        if (p->flags & PROJECTILE_FLAG_TRAIL) {
            // prevPos is never read, but the original performs this copy; needed for the byte match
            prevPos = *pos;
            VectorNormalSS(&p->velX, &trailEnd);
            trailEnd.vx = pos->vx + ((-trailEnd.vx * p->trailLength) >> 8);
            trailEnd.vy = pos->vy + ((-trailEnd.vy * p->trailLength) >> 8);
            trailEnd.vz = pos->vz + ((-trailEnd.vz * p->trailLength) >> 8);
            Effect_DrawStrip_8006F430(&trailEnd, 2, (struct TexInfo *)&D_800B1C58_stripTextures[p->trailTexture * 8], p->trailWidth);
        }
    }
}
