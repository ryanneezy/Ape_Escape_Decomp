// effect_particle.c: the small effect pools: puffs, the Dash Hoop ring glow, streaks, the textured sphere
// and its glows, water glows, electric bolts and textured strips, 0x8006D520-0x8006FA6C, Effect_AddPuff ..
// Effect_DrawStrip in address order. One of the developers' original files, recovered from the link
// layout: nop padding closes its text on both sides (2 words after RCCar_DrawSignal, 1 before
// Effect_DrawRing at 0x8006FA70), and its data (D_800B1C20_puffNext ..) and bss (D_800BAE60_puffs ..) start
// on 16-byte boundaries.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_800B1C70_boltStripTex
#include "ctx.h"
#include "game.h"
#include "player.h"
#include "gadget.h"
#include "debris.h"
#include "effect.h"
#include "libgte.h"
#include "roommodel.h"

// A puff of D_800BAE60_puffs as Effect_AddPuff_8006D520 copies it in (Puff with its position as bytes).
typedef struct PuffBytes {
    u8 unk0[6];
    u8 life;                            // 0x06 frames left (9 at spawn)
    u8 type;                            // 0x07 variant 0/1/2 (1 holds still, 2 smaller)
} PuffBytes;

// A puff of D_800BAE60_puffs.
typedef struct {
    s16 x, y, z;
    u8 life;
    u8 type;
} Puff;

// Effect_UpdatePuffs_8006D608's scratchpad work area.
typedef struct {
    s32 seed;
    union {
        s32 w;
        struct {
            u16 x;
            s16 y;
        } h;
    } sxy;

    s32 otz;
    SVECTOR v;
} PuffScratch;

// A Dash Hoop ring-glow particle as DashHoop_ClearRingGlow_8006DB28 clears it.
typedef struct {
    unsigned short x;                   // particle position
    unsigned short y;                   // particle position
    unsigned short z;                   // particle position
    unsigned short flags;
} HoopGlowWords;

// A Dash Hoop ring-glow particle of D_800F4F90_hoopRingGlow.
typedef struct {
    s16 x, y, z;
    union {
        u16 w;
        struct {
            u8 timer:5;
            u8 size:3;
            u8 rest;
        } b;
    } f;
} HoopGlow;

// DashHoop_UpdateRingGlow_8006DB58's scratchpad work area.
typedef struct {
    s32 seed;
    s32 otz;
    s32 sxy;
    s32 pad0C;
    s32 dx;
    s32 unk14;
    s32 dz;
    SVECTOR v;
    s32 flag;
    s32 rad;
} HoopGlowScratch;

// A DR_TPAGE word followed by a POLY_G3.
typedef struct {
    OtTag tag;
    u32 tpage;
    u32 c0;
    u32 xy0;
    u32 c1;
    u32 xy1;
    u32 c2;
    u32 xy2;
} PolyG3T;

// A streak of D_800BAF60_streaks.
typedef struct {
    s16 x, y, z;
    s8 life;
    u8 pad7;
    s8 dx, dy, dz;
    u8 padB;
} Spark;

// Effect_UpdateStreaks_8006E220's scratchpad work area.
typedef struct {
    s32 otz;
    s32 sxy[3];
    SVECTOR v[3];
} StreakScratch;

// A DR_MODE packet.
typedef struct {
    OtTag tag;
    u32 code;
    u32 pad;
} DrMode;

// A texture entry of the textured sphere.
typedef struct {
    u16 clut;
    u8 u0;
    u8 v0;
    u8 du;
    u8 dv;
} GlowTex;

// Effect_DrawTexturedSphere_8006E614's scratchpad work area.
typedef struct {
    MATRIX m;
    SVECTOR v;
    s32 otz;
    s32 opz;
    s32 sxy[144];
} SphereScratch;

// A glow of D_800F50D0_glows.
typedef struct {
    Bytes8 pos;                         // 0x00 centre (8-byte copy of Effect_SpawnGlow_8006EDD8's pos argument)
    u16 kind;                           // 0x08 Effect_DrawTexturedSphere_8006E614 kind (& 0xFF texture, 0x100/0x200 shell flags)
    u8 life;                            // 0x0A frames left (0xF at spawn), sets the grey level; 0 = free
    u8 delay;                           // 0x0B frames before the glow starts
    u16 scale;                          // 0x0C Effect_DrawTexturedSphere_8006E614 scale, eased toward targetScale
    u16 targetScale;                    // 0x0E scale eases toward it (radius, or 0 for a shrinking glow)
} Glow;

// A water glow of D_800F4F50_waterGlows.
typedef struct {
    s16 x;                              // position
    s16 y;                              // position
    s16 z;                              // position
    u8 life;                            // 0x06 frames left (12-15), 0 = free
    u8 unk7;
} WaterGlow;

// Effect_DrawWaterGlows_8006EFE8's scratchpad work area.
typedef struct {
    s32 otz;
    s32 pad4;
    SVECTOR v[4];
    s32 sxy[4];
} WaterGlowScratch;

// A strip texture (Effect_DrawStrip_8006F430).
typedef struct TexInfo {
    u16 clut;
    u16 tpage;
    u8 u0;
    u8 v0;
    u8 du;
    u8 dv;
} TexInfo;

// A strip edge's two screen points.
typedef struct {
    s16 x0, y0, x1, y1;
} Edge;

// Effect_DrawStrip_8006F430's scratchpad work area.
typedef struct {
    SVECTOR d;
    s32 sxy;
    s32 otz[16];
    s32 w[16];
    s16 sx[16];
    s16 sy[16];
    Edge e[16];
} StripScratch;

// Declared as `TexInfo D_800B1C70_boltStripTex` (effect.h declares `u8 D_800B1C70_boltStripTex[]`): the shipped code in
// this file needs it.
// Ends here: the 8 bytes after it hold one more TexInfo-shaped entry (0x7EAC, ...); no name, pointer or relocation in any image reaches them.
TexInfo D_800B1C70_boltStripTex = { 0x7E2C, 60, 0, 136, 39, 27 };

// ---- Puffs ---------------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
PuffBytes D_800BAE60_puffs[32];
HoopGlow D_800F4F90_hoopRingGlow[40];
Spark D_800BAF60_streaks[8];
Glow D_800F50D0_glows[8];
WaterGlow D_800F4F50_waterGlows[8];
u8 D_800B1C20_puffNext = 0;
u8 D_800B1C21_streakNext = 0;
GlowTex D_800B1C24_sphereTextures[] = {
    { 0x7C2C, 136, 136, 31, 31 }, { 0x7DAC, 0, 0, 63, 63 }, { 0x7D6C, 72, 184, 47, 31 },
    { 0x7EEC, 72, 120, 47, 31 }, { 0x7EAC, 120, 120, 63, 63 }, { 0x7E6C, 72, 120, 47, 31 },
    { 0x7EEC, 72, 152, 47, 31 }, { 0x7DAC, 0, 136, 32, 27 },
};
u8 D_800B1C54_glowNext = 0;

// Adds a puff {pos, life 9, variant} to the 32-slot ring D_800BAE60_puffs drawn by Effect_UpdatePuffs_8006D608. Wrapped by Effect_SpawnPuff_8006D5A8 (0), Effect_SpawnPuffStill_8006D5C8 (1) and Effect_SpawnPuffSmall_8006D5E8 (2).
void Effect_AddPuff_8006D520(PuffBytes *pos, s32 variant) {
    *(D_800B1C20_puffNext + D_800BAE60_puffs) = *pos;
    (D_800B1C20_puffNext + D_800BAE60_puffs)->life = 9;
    (D_800B1C20_puffNext + D_800BAE60_puffs)->type = variant;
    D_800B1C20_puffNext = (D_800B1C20_puffNext + 1) % 32;
}

// Effect_AddPuff_8006D520(pos, 0). Callers: RoomModels_Draw_80016F54 and 21 call sites in stage overlays (bosses, tanks, zako types).
void Effect_SpawnPuff_8006D5A8(PuffBytes *pos) {
    Effect_AddPuff_8006D520(pos, 0);
}

// Effect_AddPuff_8006D520(arg, 1). Callers: the zako type 0x0D shot in four stage overlays and zako type 0x6B's puffs (Specter Land rooms 4E-55).
void Effect_SpawnPuffStill_8006D5C8(PuffBytes *pos) {
    Effect_AddPuff_8006D520(pos, 1);
}

// Effect_AddPuff_8006D520(pos, 2). Only caller Player_UpdateHurtEffect_8006C394.
void Effect_SpawnPuffSmall_8006D5E8(PuffBytes *pos) {
    Effect_AddPuff_8006D520(pos, 2);
}

// Ages and draws the D_800BAE60_puffs puffs as three screen-aligned textured FT4s each, modulated by a near-grey colour (red = c + 8, green = blue = c) and additively blended (5 texture frames: the texture sets the look; seen in the running game as soft pale yellow-white puffs, and in room 0x0C as an orange-white plume trailing a small creature); variants other than 1 jitter and rise, variant 2 is drawn smaller. Called by Effects_UpdatePools_8006AA58.
void Effect_UpdatePuffs_8006D608(void) {
    #ifdef APE_NATIVE
    PuffScratch *scr = (PuffScratch *)(uintptr_t)psx_scratchpad;
    #else
    PuffScratch *scr = (PuffScratch *)0x1F800000;
    #endif
    Puff *e;
    PolyFT4Words *p;
    OtTag *ot;
    s32 i, j;
    u32 c;
    s32 k;
    s32 tp;
    s32 xy;
    s32 sx;
    s16 sy;
    u8 w, h;
    s16 x0, y0;
    u32 col;
    u32 uvb;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    p = (PolyFT4Words *)D_800EC410_game.prim;
    ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    scr->seed = D_800AE9D0_rand1;

    for (i = 31, e = (Puff *)D_800BAE60_puffs; i >= 0; i--, e++) {
        if (e->life == 0) {
            continue;
        }

        c = (u8)(e->life * 2 + 0x10);
        col = (c << 16) | (c << 8) | (c + 8);
        tp = 0x3C;

        if (e->type != 1) {
            { s32 d = ((scr->seed = scr->seed * 5 + 1) & 0xF) + (u16)-7; e->x += d; }
            { s32 d = ((scr->seed = scr->seed * 5 + 1) & 0xF) + (u16)-0x1C; e->y += d; }
            { s32 d = ((scr->seed = scr->seed * 5 + 1) & 0xF) + (u16)-7; e->z += d; }
        }

        if (e->type == 2) {
            k = e->life * 2 + 4;
        } else {
            k = e->life * 3 + 0x10;
        }

        for (j = 2; j >= 0; j--) {
            scr->v.vx = e->x + ((scr->seed = scr->seed * 5 + 1) & 0xF) - 7;
            scr->v.vy = e->y + ((scr->seed = scr->seed * 5 + 1) & 0x1F) - 0x10;
            scr->v.vz = e->z + ((scr->seed = scr->seed * 5 + 1) & 0xF) - 7;
            gte_ldv0(&scr->v);
            gte_rtps();
            gte_stsxy(&scr->sxy.w);
            gte_stszotz(&scr->otz);
            xy = scr->sxy.w;
            sx = scr->sxy.h.x;
            sy = xy >> 16;

            if ((u16)(sx + 0x20) >= 0x1C1) {
                continue;
            }

            if (sy < -0x20) {
                continue;
            }

            if (sy > 0x120) {
                continue;
            }

            if ((u32)(scr->otz - 1) >= 0xFFF) {
                continue;
            }

            w = k * 0x3D80 / 48 / scr->otz;
            h = k * 0x16D2800 / 0x16800 / scr->otz;
            p->tag.len = 9;
            p->c0 = col | 0x2E000000;
            uvb = (tp << 16) | 0xC800;
            x0 = sx - (w >> 1);
            y0 = sy - (h >> 1);
            p->xy0 = (y0 << 16) | (x0 & 0xFFFF);
            p->xy1 = (y0 << 16) | (x0 + w);
            p->xy2 = ((y0 + h) << 16) | (x0 & 0xFFFF);
            p->xy3 = ((y0 + h) << 16) | (x0 + w);
            p->uv0 = ((4 - (e->life >> 1)) * 48) | 0x7C2CC800;
            p->uv1 = ((4 - (e->life >> 1)) * 48 + 0x2F) | uvb;
            p->uv2 = ((4 - (e->life >> 1)) * 48) | 0xFE00;
            p->uv3 = ((4 - (e->life >> 1)) * 48 + 0x2F) | 0xFE00;
            p->tag.addr = ot[scr->otz].addr;
            ot[scr->otz].addr = PTOI(u32, p);
            p++;
        }

        e->life--;
    }

    D_800EC410_game.prim = p;
}

// ---- Dash Hoop ring glow -------------------------------------------------

// Clears the timers (low 5 bits) of the 40 Dash Hoop ring-glow particles D_800F4F90_hoopRingGlow. Called by Effects_ClearPools_8006AA10 and Gadget_Switch_8007ACC4.
void DashHoop_ClearRingGlow_8006DB28(void)
{
    int count = 39;
    HoopGlowWords *entry = (HoopGlowWords *)D_800F4F90_hoopRingGlow;
    do {
        entry->flags &= 0xFFE0;
        entry++;
    } while (--count >= 0);
}

// Dash Hoop ring glow: with gadget 4 held and the player in control, counts down and draws the 40 D_800F4F90_hoopRingGlow particles; while u.dashHoop.dashing == 1 it respawns expired ones on a circle of radius u.dashHoop.charge/6 + 0x5A around Spike. Seen in the running game as a white-cyan glow band on the hoop's ring. Called by Effects_UpdatePools_8006AA58.
void DashHoop_UpdateRingGlow_8006DB58(void) {
    #ifdef APE_NATIVE
    HoopGlowScratch *scr = (HoopGlowScratch *)(uintptr_t)psx_scratchpad;
    #else
    HoopGlowScratch *scr = (HoopGlowScratch *)0x1F800000;
    #endif
    HoopGlow *p;
    PolyFT4Words *prim;
    OtTag *ot;
    s32 i;
    s32 a;
    s32 xy;
    s32 sy;
    s32 k;
    s32 w, h;
    s32 x0, y0;

    if (D_800EC2A0_player.heldGadget != GADGET_DASH_HOOP) {
        return;
    }

    if (Game_PlayerInControl_8005DCA8() == 0) {
        return;
    }

    scr->flag = 0;

    if (D_800F51E0_gadgets.u.dashHoop.dashing != 1) {
        scr->flag = 1;
    }

    scr->dx = D_800EC2A0_player.moveX * 2 / 3;
    scr->dz = D_800EC2A0_player.moveZ * 2 / 3;
    scr->seed = D_800AE9D0_rand1;
    scr->unk14 = D_800EC2A0_player.moveY;
    scr->v = *(SVECTOR *)D_800EC2A0_player.rootTrans;
    scr->rad = D_800F51E0_gadgets.u.dashHoop.charge / 6 + 0x5A;
    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    p = D_800F4F90_hoopRingGlow;
    prim = (PolyFT4Words *)D_800EC410_game.prim;
    ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 39; i >= 0; i--, p++) {
        if ((p->f.w & 0x1F) == 0) {
            if (scr->flag != 0) {
                continue;
            }

            p->f.b.timer = ((scr->seed = scr->seed * 5 + 1) & 7) + 3;
            a = (scr->seed = scr->seed * 5 + 1) & 0xFFF;
            p->x = D_800EC2A0_player.posX + rcos(a) * scr->rad / 4096;
            p->y = scr->v.vy;
            p->z = D_800EC2A0_player.posZ + rsin(a) * scr->rad / 4096;
            p->f.b.size = ((scr->seed = scr->seed * 5 + 1) & 1) + 1;
        } else {
            p->f.b.timer--;
            if (p->f.b.timer < 3) {
                p->f.b.size = 3;
            }

            p->x += scr->dx;
            p->y = scr->v.vy;
            p->z += scr->dz;
        }

        gte_ldv0(p);
        gte_rtps();
        gte_stsxy(&scr->sxy);
        gte_stszotz(&scr->otz);
        xy = scr->sxy;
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

        if ((u32)(scr->otz - 1) >= 0xFFF) {
            continue;
        }

        k = p->f.b.size * scr->otz;
        if (k == 0) {
            continue;
        }

        w = 0x3D80 / k;
        h = 0x30B0 / k;
        x0 = xy & 0xFFFF;
        x0 -= w / 2;
        y0 = sy - h / 2;
        scr->sxy = (y0 << 16) | (x0 & 0xFFFF);
        prim->tag.len = 9;
        prim->c0 = 0x2F000000;
        prim->xy0 = scr->sxy;
        prim->xy1 = (y0 << 16) | (x0 + w);
        prim->xy2 = ((y0 + h) << 16) | (x0 & 0xFFFF);
        prim->xy3 = ((y0 + h) << 16) | (x0 + w);
        prim->uv0 = 0x7E2C4800;
        prim->uv1 = 0x7C4817;
        prim->uv2 = 0x5F00;
        prim->uv3 = 0x5F17;
        prim->tag.addr = ot[scr->otz].addr;
        ot[scr->otz].addr = PTOI(u32, prim);
        prim++;
    }

    D_800EC410_game.prim = prim;
}

// ---- Streaks -------------------------------------------------------------

// Clears the 8 entries of D_800BAF60_streaks. Called by Effects_ClearPools_8006AA10.
void Effect_ClearStreaks_8006E08C(void) {
    s32 i;
    Spark *p;

    i = 7;
    p = D_800BAF60_streaks;
    p = p + 7;
    do {
        p->life = 0;
        i -= 1;
        p--;
    } while (i >= 0);
}

// Fills the next D_800BAF60_streaks entry (8-slot ring) with life 6, a position and the three velocity bytes. Only caller Effect_SpawnStreak_8006E13C.
void Effect_AddStreak_8006E0B4(s16 *pos, s16 *vel) {
    s32 i = D_800B1C21_streakNext;

    // do/while(0): makes the streakNext load issue before the array address; needed for the byte match
    do {
        D_800BAF60_streaks[i].life = 6;
        D_800BAF60_streaks[i].x = pos[0];
        D_800BAF60_streaks[i].y = pos[1];
    } while (0);

    D_800BAF60_streaks[i].z = pos[2];
    D_800BAF60_streaks[i].dx = vel[0];
    D_800BAF60_streaks[i].dy = vel[1];
    D_800BAF60_streaks[i].dz = vel[2];
    i = (i + 1) % 8;
    D_800B1C21_streakNext = i;
}

// Spawns one D_800BAF60_streaks streak at a scattered point (pattern 0: random height above pos; 1: random x/z, 0x80 above). Callers: Effect_UpdateStreaks_8006E220 (Spike in state 6) and Monkey_UpdateSpeed_8003B9E0 (at the monkey, velocity -dir / 16).
void Effect_SpawnStreak_8006E13C(Vec3s *pos, s16 *vel, s32 pattern) {
    Vec3s pt;

    switch (pattern) {
    default:
    case 0:
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pt.x = pos->x;
        pt.y = pos->y - (D_800AE9D0_rand1 >> 8);
        pt.z = pos->z;
        break;
    case 1:
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pt.x = pos->x + (((D_800AE9D0_rand1 >> 8) & 0x7F) - 0x3F);
        pt.y = pos->y - 0x80;
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        pt.z = pos->z + (((D_800AE9D0_rand1 >> 8) & 0x7F) - 0x3F);
        break;
    }

    Effect_AddStreak_8006E0B4((s16 *)&pt, vel);
}

// Updates and draws the 8 D_800BAF60_streaks streaks (two Gouraud triangles each, apex at pos + 6 * velocity, fading to black); while Spike is in state 6 (pushed) spawns one each frame at his position with velocity -move. Called by Effects_UpdatePools_8006AA58.
void Effect_UpdateStreaks_8006E220(void) {
    SVECTOR pos;
    SVECTOR v;
    SVECTOR vel;
    #ifdef APE_NATIVE
    StreakScratch *scr = (StreakScratch *)(uintptr_t)psx_scratchpad;
    #else
    StreakScratch *scr = (StreakScratch *)0x1F800000;
    #endif
    Spark *e;
    PolyG3T *p;
    OtTag *ot;
    s32 i, j;
    s32 s;

    if (D_800EC2A0_player.state == PLAYER_STATE_PUSHED) {
        memset(&v, 0, 8);
        v.vx = D_800EC2A0_player.posX;
        v.vy = D_800EC2A0_player.posY;
        v.vz = D_800EC2A0_player.posZ;
        pos = v;
        memset(&vel, 0, 8);
        vel.vx = -D_800EC2A0_player.moveX;
        vel.vz = -D_800EC2A0_player.moveZ;
        v = vel;
        Effect_SpawnStreak_8006E13C((Vec3s *)&pos, (s16 *)&v, 0);
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    p = (PolyG3T *)D_800EC410_game.prim;
    ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 7; i >= 0; i--) {
        e = &D_800BAF60_streaks[i];
        if (e->life == 0) {
            continue;
        }

        e->x += e->dx;
        e->y += e->dy;
        e->z += e->dz;
        s = e->life + 1;
        e->life--;
        scr->v[0].vx = e->x - s;
        scr->v[0].vy = e->y - s;
        scr->v[0].vz = e->z - s;
        scr->v[1].vx = e->x + s;
        scr->v[1].vy = e->y + s;
        scr->v[1].vz = e->z + s;
        scr->v[2].vx = e->x + e->dx * 6;
        scr->v[2].vy = e->y + e->dy * 6;
        scr->v[2].vz = e->z + e->dz * 6;

        for (j = 2; j > 0; j--) {
            gte_ldv3c(scr->v);
            gte_rtpt();
            gte_stsxy3c(scr->sxy);
            gte_stszotz(&scr->otz);

            if ((u32)(scr->otz - 1) < 0xFFF) {
                p->tag.len = 7;
                p->tpage = _get_mode(0, 1, getTPage(0, 1, 0, 0));
                p->c0 = 0x336E5A3C;
                p->c1 = 0x6E5A3C;
                p->c2 = 0;
                p->xy0 = scr->sxy[0];
                p->xy1 = scr->sxy[1];
                p->xy2 = scr->sxy[2];
                p->tag.addr = ot[scr->otz].addr;
                ot[scr->otz].addr = PTOI(u32, p);
                scr->v[0].vx = D_800BAF60_streaks[i].x + s;
                scr->v[1].vx = D_800BAF60_streaks[i].x - s;
                scr->v[0].vy = D_800BAF60_streaks[i].y + s;
                scr->v[1].vy = D_800BAF60_streaks[i].y - s;
                p++;
            }
        }
    }

    D_800EC410_game.prim = p;
}

// ---- Textured sphere and glows -------------------------------------------

// Draws a textured sphere (the D_800F50D0_glows glows, Player_Draw and stage-overlay bosses / zakos): a 12x12 lat/long sphere of scale around pos, spun about Y with the frame counter and projected through the GTE,
// then (kind & 0x100 clear) a textured shell of FT4s at its depth and (kind & 0x200) a back-facing
// shell between two GPU 0xE6 (mask-bit) command packets. kind & 0xFF indexes D_800B1C24_sphereTextures for the texture.
void Effect_DrawTexturedSphere_8006E614(SVECTOR *pos, u32 scale, s32 kind, u32 color) {
    #ifdef APE_NATIVE
    SphereScratch *scr = (SphereScratch *)(uintptr_t)psx_scratchpad;
    #else
    SphereScratch *scr = (SphereScratch *)0x1F800000;
    #endif
    s32 *sxy;
    s32 i, j, n;
    s32 angle, cosA;
    PolyFT4Words *p;
    OtTag *ot;
    u16 clut;
    u16 baseU, baseV;
    u8 du;
    u8 dv;
    u8 v, nv;
    u8 u;
    u8 nu;
    s32 k, m;

    scr->m = D_800AE920_identityMatrix;
    scr->m.m[2][2] = scale;
    scr->m.m[1][1] = scale;
    scr->m.m[0][0] = scale;
    RotMatrixY(-((D_800EC410_game.frame << 6) & 0xFFF), &scr->m);
    scr->m.t[0] = pos->vx;
    scr->m.t[1] = pos->vy;
    scr->m.t[2] = pos->vz;
    CompMatrix(&D_800E7980_viewMatrix, &scr->m, &scr->m);
    SetRotMatrix(&scr->m);
    SetTransMatrix(&scr->m);
    sxy = scr->sxy;

    for (i = 0; i < 12; i++) {
        angle = (i << 11) / 11 - 0x400;
        cosA = rcos(angle);
        scr->v.vy = rsin(angle);

        for (j = 0; j < 12; j++) {
            angle = (j << 12) / 11;
            scr->v.vx = rcos(angle) * cosA / 4096;
            scr->v.vz = rsin(angle) * cosA / 4096;
            gte_ldv0(&scr->v);
            gte_rtps();
            gte_stsxy(sxy);
            sxy++;
        }
    }

    gte_stszotz(&scr->otz);
    scr->otz -= scale >> 2;
    if (scr->otz <= 0) {
        scr->otz = 1;
    }

    if (scr->otz >= 0x800) {
        return;
    }

    clut = D_800B1C24_sphereTextures[kind & 0xFF].clut;
    baseU = D_800B1C24_sphereTextures[kind & 0xFF].u0;
    baseV = D_800B1C24_sphereTextures[kind & 0xFF].v0;
    du = D_800B1C24_sphereTextures[kind & 0xFF].du;
    dv = D_800B1C24_sphereTextures[kind & 0xFF].dv;
    p = (PolyFT4Words *)D_800EC410_game.prim;
    ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    if (!(kind & 0x100)) {
        k = 0;
        v = baseV;

        for (i = 0; i < 0x84; i += 12) {
            k++;
            nv = baseV + dv * k / 11;
            u = baseU;
            m = 0;

            for (j = i; j < i + 12; j++) {
                n = j + 1;
                if (n >= i + 12) {
                    n = i;
                }

                gte_ldsxy3(scr->sxy[j], scr->sxy[n], scr->sxy[j + 12]);
                gte_nclip();
                gte_stopz(&scr->opz);
                m++;
                nu = baseU + du * m / 11;
                p->tag.len = 9;
                p->c0 = color | 0x2E000000;
                p->xy0 = scr->sxy[j];
                p->xy1 = scr->sxy[n];
                p->xy2 = scr->sxy[j + 12];
                p->xy3 = scr->sxy[n + 12];
                p->uv0 = (v << 8) | u | (clut << 16);
                p->uv1 = (v << 8) | (nu - 1) | 0x3C0000;
                p->uv2 = u | ((nv - 1) << 8);
                p->uv3 = ((nv - 1) << 8) | (nu - 1);
                p->tag.addr = ot[scr->otz].addr;
                ot[scr->otz].addr = PTOI(u32, p);
                p++;
                u = nu;
            }

            v = nv;
        }
    }

    if (kind & 0x200) {
        DrMode *d;
        u8 r2;
        u16 tpage;

        if (D_800EC41C_gameBufIdx != 0) {
            tpage = 0x112;
        } else {
            tpage = 0x102;
        }

        r2 = 0;
        d = (DrMode *)p;
        setDrawStp(d, 0);
        d->tag.addr = ot[1].addr;
        ot[1].addr = PTOI(u32, d);
        p = (PolyFT4Words *)(d + 1);

        for (i = 0; i < 0x84; r2 += 0x15, i += 12) {
            for (m = 0, j = i; j < i + 12; m += 0x15, j++) {
                n = j + 1;
                if (n >= i + 12) {
                    n = i;
                }

                gte_ldsxy3(scr->sxy[j], scr->sxy[n], scr->sxy[j + 12]);
                gte_nclip();
                gte_stopz(&scr->opz);

                if (scr->opz < 0) {
                    p->tag.len = 9;
                    p->c0 = 0x2F000000;
                    p->xy0 = scr->sxy[j];
                    p->xy1 = scr->sxy[n];
                    p->xy2 = scr->sxy[j + 12];
                    p->xy3 = scr->sxy[n + 12];
                    p->uv0 = (r2 << 8) | (u8)m;
                    p->uv1 = (r2 << 8) | ((u8)m + 0x14) | (tpage << 16);
                    p->uv2 = (u8)m | ((r2 + 0x14) << 8);
                    p->uv3 = ((r2 + 0x14) << 8) | ((u8)m + 0x14);
                    p->tag.addr = ot[1].addr;
                    ot[1].addr = PTOI(u32, p);
                    p++;
                }
            }
        }

        d = (DrMode *)p;
        setDrawStp(d, 1);
        d->tag.addr = ot[1].addr;
        ot[1].addr = PTOI(u32, d);
        p = (PolyFT4Words *)(d + 1);
    }

    D_800EC414_gamePrim = p;
}

// Clears the 8 glow entries of D_800F50D0_glows and the cursor D_800B1C54_glowNext. Called by Effects_ClearPools_8006AA10.
void Effect_ClearGlows_8006EDAC(void) {
    s32 i;
    Glow *base;
    Glow *p;

    i = 7;
    base = D_800F50D0_glows;
    p = base + 7;
    do {
        p->life = 0;
        i -= 1;
        p -= 1;
    } while (i >= 0);

    D_800B1C54_glowNext = 0;
}

// Starts a glow in the next D_800F50D0_glows slot (8-slot ring): kind, delay, and a scale that grows from radius / 4 toward radius, or for a negative radius shrinks from -radius toward 0; Effect_UpdateGlows_8006EE9C draws it with Effect_DrawTexturedSphere_8006E614. Callers: Effect_SpawnFrom_8006974C's composite command 0x33, Effect_Explosion_8006B450 and about 40 other call sites (bosses, zako bursts, warp-in, capture).
void Effect_SpawnGlow_8006EDD8(Bytes8 *pos, s32 shape, s32 radius, s32 delay) {
    Glow *p;
    Glow *q;
    s32 val;

    D_800F50D0_glows[D_800B1C54_glowNext].life = 0xF;
    p = &D_800F50D0_glows[D_800B1C54_glowNext];
    p->delay = delay;
    p->kind = shape;
    D_800F50D0_glows[D_800B1C54_glowNext].pos = *pos;

    if (radius >= 0) {
        val = radius >> 2;
        q = &D_800F50D0_glows[D_800B1C54_glowNext];
        q->targetScale = radius;
        q->scale = val;
    } else {
        val = -radius;
        q = &D_800F50D0_glows[D_800B1C54_glowNext];
        q->targetScale = 0;
        q->scale = val;
    }

    D_800B1C54_glowNext = (D_800B1C54_glowNext + 1) % 8;
}

// Updates the 8 D_800F50D0_glows entries, drawing each as a textured sphere with Effect_DrawTexturedSphere_8006E614 in a fading grey. Called by Effects_UpdatePools_8006AA58.
void Effect_UpdateGlows_8006EE9C(void) {
    s32 i;
    s32 r;
    u8 c;

    for (i = 0; i < 8; i++) {
        if (D_800F50D0_glows[i].life != 0) {
            if (D_800F50D0_glows[i].delay != 0) {
                D_800F50D0_glows[i].delay = D_800F50D0_glows[i].delay - 1;
            } else {
                c = D_800F50D0_glows[i].life * 6;
                D_800F50D0_glows[i].life = D_800F50D0_glows[i].life - 1;
                Effect_DrawTexturedSphere_8006E614((SVECTOR *)&D_800F50D0_glows[i], D_800F50D0_glows[i].scale, D_800F50D0_glows[i].kind, (c << 16) | (c << 8) | c);
                r = D_800F50D0_glows[i].scale * 7 + D_800F50D0_glows[i].targetScale;
                if (r < 0) {
                    r += 7;
                }

                D_800F50D0_glows[i].scale = r >> 3;
            }
        }
    }
}

// ---- Water glows ---------------------------------------------------------

// Places a water-glow quad (life 12-15) in a free D_800F4F50_waterGlows slot (was SpawnRipple: in game the quad is a soft glow patch, not a ring). Called by the water effects Player_UpdateWaterEffects_8006BA8C, the boat Boat_UpdateSplashes_8006C018 and bns Mechanism_FallingFloorUpdate.
void Effect_SpawnWaterGlow_8006EF68(Vec3s *pos) {
    s32 i;

    for (i = 7; i >= 0; i--) {
        if (D_800F4F50_waterGlows[i].life == 0) {
            D_800AE9D0_rand1 = (D_800AE9D0_rand1 * 5) + 1;
            D_800F4F50_waterGlows[i].life = ((D_800AE9D0_rand1 >> 8) & 3) + 12;
            D_800F4F50_waterGlows[i].x = pos->x;
            D_800F4F50_waterGlows[i].y = pos->y;
            D_800F4F50_waterGlows[i].z = pos->z;
            return;
        }
    }
}

// Draws the D_800F4F50_waterGlows slots as flat textured quads: in game a soft pale patch of light on the water
// (under the boat; with this stubbed the patch goes and the ring effects stay; seen in game). Was DrawRipples; the half-size (t*12 + 0x18) and the colour both shrink as the life t counts down. Called by Player_UpdateEffects_8006B860.
void Effect_DrawWaterGlows_8006EFE8(void) {
    WaterGlowScratch *scr;
    PolyFT4Words *p;
    OtTag *ot;
    s32 i;
    s32 t;
    s32 r;
    s32 xy;
    s16 y;

    #ifdef APE_NATIVE
    scr = (WaterGlowScratch *)(uintptr_t)psx_scratchpad;
    #else
    scr = (WaterGlowScratch *)0x1F800000;
    #endif
    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    i = 7;
    ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    p = (PolyFT4Words *)D_800EC410_game.prim;

    for (; i >= 0; i--) {
        if (D_800F4F50_waterGlows[i].life == 0) {
            continue;
        }

        t = D_800F4F50_waterGlows[i].life;
        D_800F4F50_waterGlows[i].life = t - 1;
        r = t * 12 + 0x18;
        scr->v[0].vx = D_800F4F50_waterGlows[i].x - r;
        scr->v[0].vy = D_800F4F50_waterGlows[i].y;
        scr->v[0].vz = D_800F4F50_waterGlows[i].z - r;
        scr->v[1].vx = D_800F4F50_waterGlows[i].x + r;
        scr->v[1].vy = D_800F4F50_waterGlows[i].y;
        scr->v[1].vz = D_800F4F50_waterGlows[i].z - r;
        scr->v[2].vx = D_800F4F50_waterGlows[i].x - r;
        scr->v[2].vy = D_800F4F50_waterGlows[i].y;
        scr->v[2].vz = D_800F4F50_waterGlows[i].z + r;
        scr->v[3].vx = D_800F4F50_waterGlows[i].x + r;
        scr->v[3].vy = D_800F4F50_waterGlows[i].y;
        scr->v[3].vz = D_800F4F50_waterGlows[i].z + r;
        gte_ldv3c(&scr->v[0]);
        gte_rtpt();
        gte_stsxy3c(&scr->sxy[0]);
        gte_ldv0(&scr->v[3]);
        gte_rtps();
        gte_stsxy(&scr->sxy[3]);
        gte_stszotz(&scr->otz);
        xy = scr->sxy[3];
        if ((u32)((s16)xy + 0x20) >= 0x1C1) {
            continue;
        }

        y = xy >> 16;
        if (y < -0x20) {
            continue;
        }

        if (y > 0x120) {
            continue;
        }

        if ((u32)(scr->otz - 1) >= 0xFFF) {
            continue;
        }

        {
        s32 c = D_800F4F50_waterGlows[i].life;
        p->tag.len = 9;
        p->c0 = (c << 20) | ((c * 3) << 10) | (c << 3) | 0x2E000000;
        }

        p->xy0 = scr->sxy[0];
        p->xy1 = scr->sxy[1];
        p->xy2 = scr->sxy[2];
        p->xy3 = scr->sxy[3];
        p->uv0 = 0x7CAC00C0;
        p->uv1 = 0x7C00EF;
        p->uv2 = 0x2FC0;
        p->uv3 = 0x2FEF;
        p->tag.addr = ot[scr->otz].addr;
        ot[scr->otz].addr = PTOI(u32, p);
        p++;
    }

    D_800EC414_gamePrim = p;
}

// ---- Bolts and strips ----------------------------------------------------

// Electric bolt: 17 points from `from` to `to`, all but the last two jittered vertically by the seed, drawn with Effect_DrawStrip_8006F430 (16 points, texture D_800B1C70_boltStripTex, width 16). Callers include the shock fence, the zap barriers, zako types 0x08/0x24/0x52/0x6A and the cutscene jitter-line command.
void Effect_DrawBolt_8006F2D4(SVECTOR *from, SVECTOR *to, u16 seed) {
    SVECTOR pts[17];
    SVECTOR *p;
    s32 i;
    s32 n;
    s32 r;

    p = pts;
    pts[0] = *from;

    for (i = 16, n = 16; i >= 0; i--) {
        p->vx = ((from->vx * i) + (to->vx * (n - i))) / 16;
        p->vy = ((from->vy * i) + (to->vy * (n - i))) / 16;
        p->vz = ((from->vz * i) + (to->vz * (n - i))) / 16;

        if (i >= 2) {
            r = seed * 5 + 1;
            seed = r;
            p->vy += (s8)((u16)r >> 8) / 2;
        }

        p++;
    }

    Effect_DrawStrip_8006F430(pts, 16, &D_800B1C70_boltStripTex, 16);
}

// Draws a textured ribbon through n (max 16) projected points, k * 164 / otz pixels to each side of the line. Callers include Effect_DrawBolt_8006F2D4, Effect_UpdateZigzags_80070DF4, Effects_Update_80069C4C, Projectiles_Move_80084D64, RCCar_DrawSignal_8006D0A4 and the Specter Land bosses' beams, zaps and missile trails.
void Effect_DrawStrip_8006F430(SVECTOR *v, s32 n, TexInfo *tex, s32 k) {
    #ifdef APE_NATIVE
    StripScratch *scr = (StripScratch *)(uintptr_t)psx_scratchpad;
    #else
    StripScratch *scr = (StripScratch *)0x1F800000;
    #endif
    s32 prev;
    s32 i;
    s32 *pw;
    s16 *pe;
    s16 *sx;
    s16 *sy;
    s32 z;
    s16 a;
    s16 b;
    PolyFT4Words *p;
    OtTag *ot;
    u32 u0;
    u8 u;
    u8 nu;
    u32 vv;
    u16 du;
    u8 dv;
    u32 clut, tpage;

    if (n < 2) {
        return;
    }

    if (n > 16) {
        n = 16;
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    k *= 164;
    {
    SVECTOR *vp;
    s32 *oz = scr->otz;
    s16 *sx = scr->sx;
    s16 *sy = scr->sy;
    prev = 0;

    for (i = n, vp = v; i > 0; i--, vp++) {
        gte_ldv0(vp);
        gte_rtps();
        gte_stsxy(&scr->sxy);

        if (scr->sxy == prev) {
            n--;
            if (n < 2) {
                return;
            }
        } else {
            *sx++ = scr->sxy;
            *sy++ = scr->sxy >> 16;
            gte_stszotz(oz);
            oz++;
        }

        prev = scr->sxy;
    }
    }

    {
    s32 *pz = scr->otz;
    s32 *pw = scr->w;
    s16 *sx = scr->sx;
    s16 *sy = scr->sy;
    for (i = 0; i < n; i++, sx++, sy++, pw++, pz++) {
        z = *pz;
        if (z >= 0x1000) {
            return;
        }

        if ((u16)(*sx + 0x20) >= 0x1C1 || *sy < -0x20 || *sy > 0x120 || z < 2) {
            *pw = 0;
        } else {
            *pw = k / z;
        }
    }
    }

    sx = scr->sx;
    sy = scr->sy;
    scr->d.vz = 0;
    scr->d.vx = sx[1] - sx[0];
    scr->d.vy = sy[1] - sy[0];
    VectorNormalSS(&scr->d, &scr->d);
    pw = scr->w;
    a = scr->d.vy * *pw >> 12;
    b = scr->d.vx * *pw >> 12;
    pw++;
    pe = &scr->e[0].x0;
    *pe++ = *sx - a;
    *pe++ = *sy + b;
    *pe++ = *sx + a;
    *pe++ = *sy - b;

    if (n >= 3) {
        for (i = 0; i < n - 2; i++) {
            scr->d.vx = sx[2] - sx[0];
            scr->d.vy = sy[2] - sy[0];

            if (VectorNormalSS(&scr->d, &scr->d) == 0) {
                scr->d.vx = sx[2] - sx[1];
                scr->d.vy = sy[2] - sy[1];
                VectorNormalSS(&scr->d, &scr->d);
            }

            a = scr->d.vy * *pw >> 12;
            b = scr->d.vx * *pw >> 12;
            sx++;
            sy++;
            pw++;
            *pe++ = *sx - a;
            *pe++ = *sy + b;
            *pe++ = *sx + a;
            *pe++ = *sy - b;
        }
    }

    scr->d.vx = sx[1] - *sx;
    scr->d.vy = sy[1] - *sy;
    VectorNormalSS(&scr->d, &scr->d);
    a = scr->d.vy * *pw >> 12;
    b = scr->d.vx * *pw >> 12;
    sx++;
    sy++;
    *pe++ = *sx - a;
    *pe++ = *sy + b;
    *pe++ = *sx + a;
    *pe++ = *sy - b;
    p = (PolyFT4Words *)D_800EC410_game.prim;
    ot = (OtTag *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    u0 = tex->u0;
    vv = tex->v0;
    du = tex->du;
    dv = tex->dv;
    clut = tex->clut;
    tpage = tex->tpage;
    u = u0;
    {
    Edge *q = scr->e;
    s32 *pw = scr->w;
    s32 *pz = scr->otz;
    for (i = 0; i < n - 1; i++, q++, pw++, pz++) {
        if (*pw != 0) {
            nu = u0 + (i + 1) * du / (n - 1);
            p->tag.len = 9;
            p->c0 = 0x2F000000;
            p->xy0 = *(u32 *)&q[0].x0;
            p->xy1 = *(u32 *)&q[1].x0;
            p->xy2 = *(u32 *)&q[0].x1;
            p->xy3 = *(u32 *)&q[1].x1;
            p->uv0 = (vv << 8) | (u & 0xFF) | (clut << 16);
            p->uv1 = (vv << 8) | (nu & 0xFF) | (tpage << 16);
            p->uv2 = u | ((vv + dv) << 8);
            p->uv3 = nu | ((vv + dv) << 8);
            p->tag.addr = ot[*pz].addr;
            ot[*pz].addr = PTOI(u32, p);
            p++;
            u = nu;
        }
    }
    }

    D_800EC410_game.prim = p;
}
