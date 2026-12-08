// specter_land_rooms4e_50_52_54_55.c: Specter Land rooms 0x4E-0x50, 0x52, 0x54, 0x55: their enemies and mechanisms,
// 0x8013D000-0x80143FF4, Mechanism_DebrisInit_8013D000 .. Mechanism_TriggerLiftUpdate_80143E54 in address order
// (107 functions). One of the developers' original files, recovered from the link layout: it opens the overlay, at
// its load address; it runs to the end of the overlay's code, where the data begins. Every
// object starts 16-aligned here, so only 28 of its function starts could begin an object unseen (16-aligned, no
// padding before them); none of them shows anything either way, so it is one file as far as the layout shows. The
// file name is ours: no string in the overlay names a source file. It builds in 2 parts, because no
// single setting of this build reproduces the whole file: most of it with GCC 2.8.1 -O2 -G0 -mhard-float and gas;
// ZakoAI_Type6B_SetAnim_8013F1F4: GCC 2.8.1 -O2 -G0 with maspsx.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Ground_GetHeight_80043420
#define DECLARES_RoomModel_BindFromTable_80015CE8
#define DECLARES_Sound_GetStartedBGMSeq_800864F0
#define DECLARES_Zako_SpawnDeflectSparks_8005746C
#define DECLARES_RotMatrixYXZ
#include "ctx.h"
#include "inline_n.h"
#include "game.h"
#include "zako.h"
#include "player.h"
#include "zakoshots.h"
#include "roomobj.h"
#include "roommodel.h"
#include "rccar.h"
#include "ottag.h"
#include "libgpu.h"
#include "collision.h"
#include "debris.h"
#include "effect.h"
#include "sound.h"
#include "matrix.h"
#include "camera.h"
#include "card.h"
#include "libgte.h"

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);

// Declared as taking rm as void * (the definition takes RoomModel *): the shipped code in this file needs it.
void RoomModel_BindFromTable_80015CE8(void *rm, s32 idx);

// Declared as returning s32 (the definition returns short): the shipped code in this file needs it.
s32 Sound_GetStartedBGMSeq_800864F0(void);

// Declared as taking dx, dy and dz as s16 (the definition takes them as s32): the shipped code in this file needs it.
void Zako_SpawnDeflectSparks_8005746C(Zako *z, s16 dx, s16 dy, s16 dz);

// Declared as taking r as s16 * (Sony's declaration in libgte.h: MATRIX *RotMatrixYXZ(SVECTOR *r, MATRIX *m)): the
// shipped code in this file needs it.
MATRIX *RotMatrixYXZ(s16 *r, MATRIX *m);

#define RAND0() (t = D_800AE9D0_rand1 * 5 + 1, D_800AE9D0_rand1 = t, t >> 8)

#define RAND1() (t = D_800AE9D2_rand2 * 5 + 1, D_800AE9D2_rand2 = t, t >> 8)

#define ABS(x) ((x) >= 0 ? (x) : -(x))

typedef struct Unk80144590 {
    u8 pad0[0xB];
    u8 life;                            // frames left, 0 = free slot
} Unk80144590;

typedef struct {
    s16 x;                              // debris position
    s16 y;                              // debris position y
    s16 z;                              // debris position z
    s16 floor;                          // ground height the piece bounces on
    s8 vx;                              // x velocity (s8)
    s8 vy;                              // y velocity (s8)
    s8 vz;                              // z velocity (s8)
    u8 life;                            // frames left, 0 = free slot
} Debris;

typedef struct {
    u8 pad0[0x14];                      // 0x00
    MATRIX *boneMats;                       // 0x14 object header boneMats; passed with &rx to RotMatrixYXZ before Model_PoseBones_800157A0
    u8 pad18[0xC];                      // 0x18
    s32 x;                              // 0x24
    s32 y;                              // 0x28
    s32 z;                              // 0x2C
    u8 pad30[0x2C];                     // 0x30
    s16 animFrame;                      // 0x5C object header animFrame
    u8 pad5E[0x2];
    s16 unk60;
    s16 unk62;
    s16 unk64;
    s16 unk66;
    u8 pad68[0x8];
    s16 vx;                             // 0x70; x velocity
    s16 vy;                             // 0x72; y velocity
    s16 vz;                             // 0x74; z velocity
    s16 spinX;                          // added to rx each frame (mod 4096)
    s16 spinY;                          // added to ry each frame
    s16 spinZ;                          // added to rz each frame
    s16 rx;                             // 0x7C; rotation x
    s16 ry;                             // 0x7E; rotation y
    s16 rz;                             // 0x80; rotation z
    s16 flag;                           // 0x82; 1 = live part, 0 = done
} Deb;

typedef struct Type6BScatterPartsObj {
    u8 pad0[0x24];
    s32 x;
    s32 y;
    s32 z;
} Type6BScatterPartsObj;

// An attach point record as ZakoAI_Type6B_SetAnim_8013F1F4 writes it through attach0 / attach1: the record
// Zako_AllocAttachPoint_80057160 hands out (+8 bone, +0xA vertex, -1 = the bone's origin), whose bone point
// Zako_UpdateAttachPoints_800516F8 refreshes (from the code). A bone and a vertex index, not modes.
typedef struct {
    u8 pad[8];
    s16 bone, vertex;
} Type6BSetAnimEntry;

typedef struct Part {
    char pad0[8];
    s16 bone;                           // attach point bone
    s16 vertex;                         // attach point vertex
} Part;

typedef struct SubThing {
    u8 pad0[8];
    s16 bone;                           // attach point bone
    s16 vertex;                         // attach point vertex
} SubThing;

typedef struct Type6BInitThing {
    SubThing attach0;                   // record the zako's attach0 points at
    SubThing attach1;                   // record the zako's attach1 points at
} Type6BInitThing;

typedef struct {
    s32 unk00;
    s32 unk04;
    s32 unk08;
    s32 unk0C;
    s32 timer;                          // frames left to draw, 0 = free slot
} Type08FindFreeBoltEntry;

typedef struct Ent {
    Bytes8 start;                         // bolt start point
    Bytes8 end;                           // bolt end point
    s32 timer;                          // frames left to draw
} Ent;

typedef struct {
    SVECTOR start;
    SVECTOR end;
    s32 timer;
} Type08DrawBoltsEntry;

typedef struct Unk80140380 {
    s32 unk00;
    s32 unk04;
} Unk80140380;

typedef struct AllListedOnObj {
    s8 pad0[0xE];
    s16 count;
    s16 ids[1];
} AllListedOnObj;

typedef struct {
    short field0;
    short state;
    short index;
    short counter;
    short entry;
    short other;
    short value;
    unsigned char padE[4];
    short field12;
    short field14;
    short field16;
} Task;

typedef struct Anim801418DC {
    u8 pad0[0x06]; // 0x00
    s16 timer;                          // frame counter of the sequence
    s16 unk8; // 0x08
    s16 duration;                       // length of the sequence in 2-frame units
    u16 objIds01;                       // room objects 0 (high byte) and 1 (low byte) to reveal, 0xFF = none
    u16 objIds23;                       // room objects 2 and 3 to reveal (high / low byte)
    u16 objIds45;                       // room objects 4 and 5 to reveal (high / low byte)
    u16 objIds67;                       // room objects 6 and 7 to reveal (high / low byte)
    s16 interval;                       // frames between reveals / 2: duration / object count
} Anim801418DC;

typedef struct Anim {
    s16 unk0;
    s16 state;
    s16 id;
    s16 blocked;                        // set when the shrink ends with Spike still on the object; stepping on starts no growth while set; cleared when Spike stands on no room object
    s16 growFrames;                     // frames to full height
    s16 growHeight;                     // height added at full growth
    s16 holdFrames;                     // state 2 (held at full height) ends once holdTimer passes it: holdFrames + 1 frames
    s16 loopSE;                         // handle of loop SE 0xB1
    s16 unk10;
    s16 growFrame;                      // growth frame: up in state 1, down in state 3
    s16 prevSizeY;                      // last frame's sizeY; the difference moves Spike and the camera
    s16 holdTimer;                      // frames held at full height (state 2)
} Anim;

typedef struct {
    SVECTOR rot;
    s32 x, y, z;
} Spawn;

typedef struct AmbientSEInitActor {
    u8 unk00[8]; // 0x00
    s16 loopSE91;                       // handle of loop SE 0x91, -1 = none
    s16 loopSEB7;                       // handle of loop SE 0xB7
    s16 loopSEB8;                       // handle of loop SE 0xB8
    s16 watchEntry;                     // spawn entry whose state gates SE 0x91 in room 0x4E: there its ShrinkAway
                                        // entry 1 (load printout; the room's only AmbientSE entry), SE 0x91 looped
                                        // once it has left SHRINKAWAY_WAIT (from the code)
} AmbientSEInitActor;

typedef struct AmbientSEUpdateObj {
    s32 unk0;
    s32 unk4;
    s16 loopSE91;                       // handle of loop SE 0x91, <0 = none
    s16 loopSEB7;                       // handle of loop SE 0xB7
    s16 loopSEB8;                       // handle of loop SE 0xB8
    s16 watchEntry;                     // spawn entry whose state gates SE 0x91 in room 0x4E
} AmbientSEUpdateObj;

void ZakoAI_Type6B_UpdatePuffs_8013F0CC(void);
void ZakoAI_Type08_DrawBolts_80140310(void);
s32 Mechanism_AllListedOn_80140B7C(AllListedOnObj *self);

// ---- Mechanisms -----------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern Debris D_80144590_debris[];
RingEffect D_801440C4_chargeStartRing = {
    { 0 }, -10, 0, 0, 16, 20, 0, 91, 0x7CAC, 40, 120, 31, 23, 5263488, { 0 }, 263174, 0, 20, 40, 19, 0, 0, 0, 0, 0,
};
RingEffect D_80144070_chargeTrailRing = {
    { 0 }, 140, 0, 0, 8, 0, 40, -398, 0x7C2C, 8, 0, 47, 59, 3299968, { 0 }, 659993, 80, 4, 4, 5, 0, 0, 0, 0, 0,
};
u8 D_80144118_landingRing[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 246, 255, 0, 0, 0, 0, 16, 0, 20, 0, 0, 0, 91, 0, 172, 124, 40, 120, 31, 23, 160, 200,
    240, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 8,
    9, 0, 0, 0, 20, 0, 40, 0, 24, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
extern Deb D_80144688_type6BParts[7];
extern ZakoType6BPuff D_80144A28_type6BPuffs[];
extern s32 D_80144650_type6BDropCount;
extern Type6BInitThing D_80144658_type6BLauncherPorts[];
extern Type08FindFreeBoltEntry D_80144AD0_type08Bolts[];
RingEffect D_8014416C_fireRing[1] = {
    {
        { 0 }, -48, 0, 0, 32, 128, 0, -91, 0x7EAC, 40, 168, 31, 14, 4605510, { 0 }, 197379, 10, 25, 30, 20, 0, 0,
        0, 0, 0,
    },
};
extern u8 *D_800F4638_mechanisms;

#ifdef APE_NATIVE
__attribute__((weak))
#endif
s32 Mechanism_DebrisInit_8013D000(void) {
    s32 i;

    for (i = 15; i >= 0; i--) {
        D_80144590_debris[i].life = 0;
    }

    return 0;
}

// ---- Specter Land ---------------------------------------------------------

void SpecterLand_AddDebris_8013D028(SVECTOR *pos, s32 n) {
    s32 i;
    s32 count;
    u16 x;
    u16 y;
    u16 z;
    s16 groundY;

    count = n;
    x = pos->vx;
    y = pos->vy;
    z = pos->vz;
    groundY = Ground_GetHeight_80043420(pos->vx, pos->vy, pos->vz);

    for (i = 15; i >= 0; i--) {
        if (D_80144590_debris[i].life == 0) {
            D_80144590_debris[i].life = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x1F) + 0x28;
            D_80144590_debris[i].floor = groundY;
            D_80144590_debris[i].x = x + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 4);
            D_80144590_debris[i].y = y - ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 4);
            D_80144590_debris[i].z = z + ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 4);
            D_80144590_debris[i].vx = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 8;
            D_80144590_debris[i].vy = -((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x1F)) - 0x18;
            D_80144590_debris[i].vz = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) - 0x80) / 8;
            count--;
            if (count == 0) {
                break;
            }
        }
    }
}

// ---- Mechanisms -----------------------------------------------------------

#ifdef APE_NATIVE
__attribute__((weak))
#endif
s32 Mechanism_DebrisUpdate_8013D218(void) {
    #ifdef APE_NATIVE
    DebrisScratch *sp = (DebrisScratch *)(uintptr_t)psx_scratchpad;
    #else
    DebrisScratch *sp = (DebrisScratch *)0x1F800000;
    #endif
    Debris *p;
    DebrisPacket prim;
    u32 *ot;
    s32 i;
    s32 v;

    sp->base = D_800E7980_viewMatrix;
    v = 0x1C;
    sp->tri[0].v[0].vx = -v;
    sp->tri[0].v[0].vy = -v;
    sp->tri[0].v[0].vz = 0;
    sp->tri[0].v[1].vx = v;
    sp->tri[0].v[1].vy = -v;
    sp->tri[0].v[1].vz = 0;
    sp->tri[0].v[2].vx = 0;
    sp->tri[0].v[2].vy = v;
    sp->tri[0].v[2].vz = 0;
    sp->tri[1].v[0].vx = -v * 2;
    sp->tri[1].v[0].vy = -v * 2;
    sp->tri[1].v[0].vz = 0;
    sp->tri[1].v[1].vx = v * 2;
    sp->tri[1].v[1].vy = -v * 2;
    sp->tri[1].v[1].vz = 0;
    sp->tri[1].v[2].vx = 0;
    sp->tri[1].v[2].vy = v * 2;
    sp->tri[1].v[2].vz = 0;
    sp->tri[2].v[0].vx = -v / 3;
    sp->tri[2].v[0].vy = -v * 2;
    sp->tri[2].v[0].vz = 0;
    sp->tri[2].v[1].vx = v / 3;
    sp->tri[2].v[1].vy = -v * 2;
    sp->tri[2].v[1].vz = 0;
    sp->tri[2].v[2].vx = 0;
    sp->tri[2].v[2].vy = v * 3;
    sp->tri[2].v[2].vz = 0;
    sp->tri[3].v[0].vx = -v / 2;
    sp->tri[3].v[0].vy = -v / 2;
    sp->tri[3].v[0].vz = 0;
    sp->tri[3].v[1].vx = v / 2;
    sp->tri[3].v[1].vy = -v / 2;
    sp->tri[3].v[1].vz = 0;
    sp->tri[3].v[2].vx = 0;
    sp->tri[3].v[2].vy = v / 2;
    sp->tri[3].v[2].vz = 0;
    prim.polyG3 = (PolyG3Words *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 15; i >= 0; i--) {
        p = &D_80144590_debris[i];
        if (p->life != 0) {
            p->life--;
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            p->vy += 4;

            if (p->y > p->floor) {
                p->y = p->floor;
                p->vy = -p->vy / 3;
                Effect_Spawn_80069918(EFFECT_PUFF_SMALL, p);

                if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 3) == 0) {
                    Sound_PlaySE_800878D0(0x67);
                }

                if (p->vy >= -0xB) {
                    p->life = 0;
                    continue;
                }
            }

            sp->rot.vx = (p->life << 7) & 0xFFF;
            sp->rot.vy = (p->life << 7) & 0xFFF;
            sp->rot.vz = (p->life << 7) & 0xFFF;
            RotMatrixZYX(&sp->rot, &sp->m);
            sp->m.t[0] = p->x;
            sp->m.t[1] = p->y;
            sp->m.t[2] = p->z;
            CompMatrix(&sp->base, &sp->m, &sp->m);
            SetRotMatrix(&sp->m);
            SetTransMatrix(&sp->m);
            gte_ldv3c(&sp->tri[i & 3]);
            gte_rtpt();
            gte_stsxy3c(sp->sxy);
            gte_stszotz(&sp->otz);

            if ((u32)(sp->otz - 1) < 0xFFF) {
                setlen(prim.polyG3, 6);
                prim.polyG3->c0 = 0x323C8028;
                prim.polyG3->c1 = 0x1E4014;
                prim.polyG3->c2 = 0xA1C00;
                prim.polyG3->xy0 = sp->sxy[0];
                prim.polyG3->xy1 = sp->sxy[1];
                prim.polyG3->xy2 = sp->sxy[2];
                addPrim(&ot[sp->otz], prim.polyG3);
                prim.polyG3++;
                setDrawTPage(prim.tpage, 0, 1, getTPage(0, 1, 0, 0));
                addPrim(&ot[sp->otz], prim.polyG3);
                prim.polyG3 = (PolyG3Words *)(prim.tpage + 1);
            }
        }
    }

    D_800EC414_gamePrim = (u8 *)prim.polyG3;
    return 0;
}

// ---- Zako types 0x3A, 0x43 ------------------------------------------------

// Main's handler for types 0x3A and 0x43 (ZakoAI_Type3A_43) calls 0x8013D6B8 in rooms 0x51 and 0x52 and 0x80141418 in other rooms; this overlay's copy runs in room 0x52. bns.0B9000 (room 0x51) has the same function at the same address, and bns.0AB000 has it at 0x80141418.
#ifdef APE_NATIVE
__attribute__((weak))
#endif
void ZakoAI_Type3A_43_BreakBurst_8013D6B8(s16 x, s32 y, s16 z) {
    SVECTOR pos;

    memset(&pos, 0, 8);
    pos.vx = x;
    pos.vy = y - 0x60;
    pos.vz = z;
    SpecterLand_AddDebris_8013D028(&pos, 0x10);
    Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &pos);
    Effect_SpawnGlow_8006EDD8((Bytes8 *)&pos, 5, 0x80, 0);
}

// ---- Zako type 0x6B -------------------------------------------------------

void ZakoAI_Type6B_DamageSmoke_8013D73C(Zako *actor)
{
    int angle;
    SVECTOR position;
    angle = (actor->heading + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) * 4096) / 510 + 3072) % 4096;
    position.vx = actor->posX + ((rcos(angle) * 256) >> 12);
    position.vy = actor->posY - ((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 8) - 300;
    position.vz = actor->posZ + ((rsin(angle) * 256) >> 12);
    Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &position);
}

void ZakoAI_Type6B_DamageZigzag_8013D840(Zako *z) {
    u16 r;

    Effect_SpawnZigzag_80070BD0(&z->posX, 1, 0, 0x12C);
    r = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = r;

    if (((r >> 8) & 0xF) == 0) {
        Obj_PlaySE_80055424(z, 0x5B);
    }
}

// One puff per call (DamageEffects calls it once or twice).
void ZakoAI_Type6B_DamagePuffs_8013D8A8(Zako *actor)
{
    int angle;
    SVECTOR position;
    angle = (actor->heading + (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) * 4096) / 510 + 3072) % 4096;
    position.vx = actor->posX + ((rcos(angle) * 256) >> 12);
    position.vy = actor->posY - ((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 9) - 200;
    position.vz = actor->posZ + ((rsin(angle) * 256) >> 12);
    Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&position);
}

void ZakoAI_Type6B_DyingBlast_8013D9A8(Zako *z) {
    s16 pos[3];
    s32 angle;

    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    angle = (z->heading + (((D_800AE9D0_rand1 & 0xFFFF) >> 8) << 12) / 510 + 0xC00) % 0x1000;
    pos[0] = z->posX + ((rcos(angle) << 8) >> 12);
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    pos[1] = z->posY - (((D_800AE9D0_rand1 & 0xFFFF) >> 9) + 0xFA);
    pos[2] = z->posZ + ((rsin(angle) << 8) >> 12);
    Effect_Spawn_80069918(EFFECT_EXPLOSION, pos);
    Obj_PlaySE_80055424(z, 0x6C);
    Obj_PlaySE_80055424(z, 0x4D);
}

// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type6B_DyingBlasts_8013DAC8(Zako *z, u8 unused1, void *unused2) {
    if (((D_800EC410_game.frame % 5) == 0) || ((D_800EC410_game.frame % 17) == 0)) {
        ZakoAI_Type6B_DyingBlast_8013D9A8(z);
    }
}

// ---- Zako types 0x10, 0x4B ------------------------------------------------

void ZakoAI_Type10_4B_ChargeStartEffect_8013DB34(Zako *z) {
    void *attach = (void *)z->attach1;
    Effect_SpawnRings_800702E4(attach, &D_801440C4_chargeStartRing, 1, 0, &z->dir);
}

void ZakoAI_Type10_4B_ChargeTrailEffect_8013DB70(Zako *self) {
    Zako *z = self;
    s32 attach = z->attach1;

    if (D_800EC410_game.frame & 1) {
        Effect_SpawnRings_800702E4((SVECTOR *)attach, &D_80144070_chargeTrailRing, 1, 0, &z->dir);
    }
}

void ZakoAI_Type10_4B_Sparks_8013DBBC(Zako *z) {
    u32 r;

    if (((z->flags.w >> 2) & 1) == 0) {
        Effect_SpawnZigzag_80070BD0(&z->posX, 1, 0, 0x64);
    }

    r = D_800AE9D0_rand1 * 5 + 1;
    D_800AE9D0_rand1 = r;

    if (((r >> 8) & 0xF) == 0) {
        Obj_PlaySE_80055424(z, 0x5B);
    }
}

void ZakoAI_Type10_4B_DrawGlow_8013DC3C(Zako *z) {
    SVECTOR pos;
    SVECTOR *src;

    src = (SVECTOR *)z->attach0;
    pos.vx = src->vx;
    pos.vy = src->vy + 0xDC;
    pos.vz = src->vz;
    Effect_DrawGlow_8006AC50(&pos, 2, 1);
}

void ZakoAI_Type10_4B_StartReturn_8013DC88(Zako *z) {
    s32 angle;

    z->state = ZAKO_T10_4B_GLOW_STATE_RETURN;
    z->anim = 0;
    z->animFrame = z->animTable[0].start;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_ROT_MODE;
    angle = Math_AngleXZ_80046360(z->homeX - z->posX, z->homeZ - z->posZ) + 0x1000;
    z->orbitAngle = angle % 0x1000;
}

void ZakoAI_Type10_4B_StartWindup_8013DD14(Zako *z) {
    z->state = ZAKO_T10_4B_GLOW_STATE_WINDUP;
    Obj_PlaySE_80055424(z, 0x6F);
    z->flags.w &= ~1;
    Obj_Countdown_800558AC(z, 0xA);
}

// The local is never set: the zako passes through in a0 from the caller.
// Called through a cast where the bytes need it: calls that pass 1 argument.
void ZakoAI_Type10_4B_KeepAboveGround_8013DD60(void) {
    int a;
    Zako_MoveAboveGround_80056400((Zako *)a, 0x14);
}

void ZakoAI_Type10_4B_Return_8013DD80(Zako *z) {
    s16 tx;
    s16 tz;

    tx = z->homeX + ((rcos(z->orbitAngle) * z->areaRadius) >> 12);
    tz = z->homeZ + ((rsin(z->orbitAngle) * z->areaRadius) >> 12);
    if (Zako_MoveToPoint_80055738(z, tx, z->posY, tz, 0x14) != 0) {
        z->state = ZAKO_T10_4B_GLOW_STATE_ORBIT;
        Obj_Countdown_800558AC(z, 0x1E);
    }

    Zako_ReturnToHomeY_80055BBC(z, 8);
    ((void (*)(Zako *))ZakoAI_Type10_4B_KeepAboveGround_8013DD60)(z);
}

// Other code than the ZakoAI_Type10_4B_Charge of Dark Ruins, Primitive Ocean and Dexter's Island (from the code), so
// its own name, as the glow handler's states have their own prefix.
void ZakoAI_Type10_4B_GlowCharge_8013DE44(Zako *z) {
    SVECTOR *dir;

    if (Zako_PopHitResult_8005830C(z, 0) == CONTACT_ATTACK_LANDED) {
        Obj_PlaySE_80055424(z, 0x5F);
        ZakoAI_Type10_4B_StartReturn_8013DC88(z);
        return;
    }

    if (z->flags.h[1] & 1) {
        Zako_StepSpeedRamp_80056DE4(z, 0x53, 0x37, 0);
    }

    if (Zako_MoveToPoint_80055738(z, z->unkBC, z->unkBE, z->unkC0, ((u16) z->unkA8 << 0x10) >> 0x13) != 0) {
        ZakoAI_Type10_4B_StartReturn_8013DC88(z);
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
        ZakoAI_Type10_4B_StartReturn_8013DC88(z);
    }
}

s32 ZakoAI_Type10_4B_CheckSpikeHit_8013DFA8(Zako *z) {
    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
        z->prevAnim = z->anim;
        z->anim = z->hitAnim;
        z->animFrame = z->animTable[z->anim].start;
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
        return 1;
    }

    return 0;
}

// Main's ZakoAI_Type10_4B runs this for types 0x10 and 0x4B at level 29.
void ZakoAI_Type10_4B_Update_8013E02C(Zako *z) {
    s16 y;

    if (z->flags.bits.init == 0) {
        z->turnSpeed = 0x5B;
        y = z->homeY - 0xC8;
        z->homeY = y;
        z->posY = y;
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

    if (ZakoAI_Type10_4B_CheckSpikeHit_8013DFA8(z) != 0) {
        return;
    }

    switch (z->state) {
    case ZAKO_T10_4B_GLOW_STATE_ORBIT:
        Zako_OrbitHome_80055E8C(z, 8);
        Zako_ReturnToHomeY_80055BBC(z, 8);
        ((void (*)(Zako *))ZakoAI_Type10_4B_KeepAboveGround_8013DD60)(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            if (Zako_SeesPlayer_800567D8(z, 0x168, -0x1000, 0x400) != 0) {
                ZakoAI_Type10_4B_StartWindup_8013DD14(z);
            }
        }
        break;
    case ZAKO_T10_4B_GLOW_STATE_WINDUP:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].end);
        Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);
        ZakoAI_Type10_4B_DrawGlow_8013DC3C(z);
        ZakoAI_Type10_4B_Sparks_8013DBBC(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T10_4B_GLOW_STATE_CHARGE;
            z->unkA8 = 0;
            z->flags.bits.b16 = 1;
            z->unkBC = D_800EC2A0_player.posX;
            z->unkC0 = D_800EC2A0_player.posZ;
            z->unkBE = D_800EC2A0_player.posY - 0xC8;
            z->unk8F = 0;
            ZakoAI_Type10_4B_ChargeStartEffect_8013DB34(z);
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

        ZakoAI_Type10_4B_GlowCharge_8013DE44(z);
        ZakoAI_Type10_4B_DrawGlow_8013DC3C(z);
        ZakoAI_Type10_4B_Sparks_8013DBBC(z);
        ZakoAI_Type10_4B_ChargeTrailEffect_8013DB70(z);
        break;
    case ZAKO_T10_4B_GLOW_STATE_RETURN:
        ZakoAI_Type10_4B_Return_8013DD80(z);
        break;
    }
}

// ---- Zako types 0x59-0x5E -------------------------------------------------

// The zako model itself is not drawn here: only a hit sphere and a shadow that circle it, 797 units out, in step with its animation.
// Main's ZakoAI_Type59to5E runs this for types 0x59-0x5E at level 29; types 0x59-0x5B take the branch below.
void ZakoAI_Type59to5E_Update_8013E340(Zako *obj) {
    VECTOR v;
    s32 a;
    s32 s;
    s32 c;
    s32 t;

    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 0x3C;
        obj->turnSpeed = 0x5B;
        obj->radius = 100;
        // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
        obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
        obj->attack = 0;
        obj->posY = obj->homeY - 0xD7;
        obj->flags.w |= ZAKO_FLAG_WIDE_CULL;
        obj->anim = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->animFrame = obj->animTable[0].start;

        if ((u8)(obj->type - 0x59) < 3) {
            obj->flags.w |= ZAKO_FLAG_ORBIT_REV;
            obj->animFrame = (obj->animTable[obj->anim].start + obj->animTable[obj->anim].end) >> 1;
        } else {
            obj->flags.w &= ~ZAKO_FLAG_ORBIT_REV;
        }

        Obj_Countdown_800558AC(obj, 0);
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    if (obj->countdown != 0) {
        obj->countdown--;
    } else {
        Obj_Countdown_800558AC(obj, 0x16);

        if (Player_WithinXZ_80057114(obj->homeX, obj->homeZ, 0x800) != 0) {
            Obj_PlaySE_80055424(obj, 0x81);
        }
    }

    if ((obj->flags.w >> 19) & 1) {
        t = obj->animFrame - 2;
        if (t < obj->animTable[obj->anim].start) {
            s32 d = obj->animTable[obj->anim].start - t;
            s32 n = obj->animTable[obj->anim].end + 1;
            t = n - d;
        }

        obj->animFrame = t;
    }

    if (!((obj->flags.w >> 2) & 1)) {
        a = ((obj->animFrame - obj->animTable[obj->anim].start) << 12) / (obj->animTable[obj->anim].end - obj->animTable[obj->anim].start + 1);
        a = (a + 0x5FA) % 4096;
        s = (rcos(a) * 797) >> 12;
        c = (rsin(a) * 797) >> 12;
        Zako_AddHitSphereNear_80058240(obj, 0x78, obj->posX + s, obj->posY, obj->posZ + c, 1, 0x203);
        v.vx = obj->posX + s;
        v.vy = obj->posY;
        v.vz = obj->posZ + c;
        #ifdef APE_NATIVE
        Shadow_Draw_8001F624((s32 *)&v, Ground_GetHeight_80043420(v.vx, v.vy, v.vz), 100, *(s32 *)((uintptr_t)psx_scratchpad + 0x3FC));
        #else
        Shadow_Draw_8001F624((s32 *)&v, Ground_GetHeight_80043420(v.vx, v.vy, v.vz), 100, *(s32 *)0x1F8003FC);
        #endif
    }
}

// ---- Zako type 0x19 -------------------------------------------------------

void ZakoAI_Type19_StartLoopSE_8013E674(Zako *obj) {
    if (obj->loopSE == -1) {
        obj->loopSE = Sound_AddLoopEntry_8008850C(0x705D, 0x1000, &obj->posX);
    }
}

void ZakoAI_Type19_StopLoopSE_8013E6B4(Zako *z) {
    s8 slot;

    slot = z->loopSE;
    if (slot != -1) {
        Sound_FreeLoopSlot_800881F8(slot);
    }

    z->loopSE = -1;
}

void ZakoAI_Type19_StartLightColumn_8013E6F8(Zako *z) {
    SVECTOR pos;
    SVECTOR base;

    memset(&base, 0, 8);
    base.vx = z->posX;
    base.vy = z->posY;
    base.vz = z->posZ;
    pos = base;
    Effect_StartLightColumn_8006B37C((Bytes8 *)&pos);
}

void ZakoAI_Type19_Update_8013E774(Zako *z) {
    s32 state;

    if (!((z->flags.w >> 3) & 1)) {
        z->radius = 0xFA;
        z->height = 0x200;
        z->loopSE = -1;
        z->state = ZAKO_T19_STATE_IDLE;
        z->shadowSize = 0;
        z->anim = 0;
        z->flags.w &= ~ZAKO_FLAG_HITTABLE;
        z->animFrame = z->animTable[0].start;
        Zako_DisableCollision_80051E54(z);
        Zako_SetTypeModel_80052058(z, 0x84);
        z->scaleX = 0;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    if (z->monkeySignal == ZAKO_SIGNAL_MONKEY_ENTER_NODE) {
        z->state = ZAKO_T19_STATE_OPENING;
        z->anim = 1;
        z->animFrame = z->animTable[1].start;
        Zako_EnableCollision_80051DEC(z);
        Zako_SetTypeModel_80052058(z, 0x84);
        Obj_PlaySE_80055424(z, 0x5C);
    }

    z->monkeySignal = 0;
    Zako_EmptyStub_80058154(z, z->radius);
    state = z->state;
    switch (state) {
    case ZAKO_T19_STATE_IDLE:
        break;
    case ZAKO_T19_STATE_OPENING:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T19_STATE_LIGHT;
            z->anim = state;
            z->animFrame = z->animTable[2].start;
            z->scaleX = 0x12C;
            ZakoAI_Type19_StartLoopSE_8013E674(z);
            ZakoAI_Type19_StartLightColumn_8013E6F8(z);
        }
        break;
    case ZAKO_T19_STATE_LIGHT:
        if (z->scaleX != 0) {
            z->scaleX--;
        } else {
            z->state = ZAKO_T19_STATE_CLOSING;
            z->anim = state;
            z->animFrame = z->animTable[3].start;
            ZakoAI_Type19_StopLoopSE_8013E6B4(z);
            Obj_PlaySE_80055424(z, 0x5E);
        }
        break;
    case ZAKO_T19_STATE_CLOSING:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T19_STATE_IDLE;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
            Zako_SetTypeModel_80052058(z, 0x19);
            Zako_DisableCollision_80051E54(z);
        }
        break;
    }
}

// ---- Zako type 0x6B -------------------------------------------------------

void ZakoAI_Type6B_LandingRing_8013E990(Zako *z) {
    Vec3s pos;

    pos.x = z->posX;
    pos.y = z->posY - 0x1E;
    pos.z = z->posZ;
    Effect_SpawnRings_800702E4((SVECTOR *)&pos, (RingEffect *)D_80144118_landingRing, 1, 0, 0);
}

// Called through a cast where the bytes need it: calls that pass no arguments.
void ZakoAI_Type6B_ScatterParts_8013E9E0(Type6BScatterPartsObj *obj) {
    Deb *p;
    s32 a;
    s32 i;
    u16 t;

    for (i = 0; i < 7; i++) {
        p = &D_80144688_type6BParts[i];
        // Called through a cast where the bytes need it: calls that read an s32 return value.
        ((s32 (*)(Deb *, s32))Zako_SetTypeModel_80052058)(p, i + 0x96);
        Zako_GetAnimTable_800520C8((Zako *)p, i + 0x96);
        p->unk64 = 0x1000;
        p->animFrame = 0;
        p->unk62 = 0;
        p->unk60 = 0;
        p->unk66 = 3;
        p->x = obj->x + RAND1() - 0x80;
        p->y = obj->y - RAND1();
        p->z = obj->z + RAND1() - 0x80;
        a = RAND0() - 0x80;
        p->vx = a / 4;
        p->vz = (RAND0() - 0x80) / 4;
        p->vy = -RAND0() / 4 - 0x40;
        p->spinX = ((u16)(RAND0() % 6U) << 12) / 360;
        p->spinY = ((u16)(RAND0() % 6U) << 12) / 360;
        p->spinZ = ((u16)(RAND0() % 6U) << 12) / 360;
        p->rz = 0;
        p->ry = 0;
        p->rx = 0;
        p->flag = 1;
    }
}

void ZakoAI_Type6B_UpdateParts_8013ECCC(Zako *z) {
    SVECTOR pos;
    Deb *base;
    s32 i;

    base = D_80144688_type6BParts;

    for (i = 0; i < 7; i++) {
        Deb *p = &base[i];

        if (p->flag == 0) {
            continue;
        }

        p->x += p->vx;
        p->y += p->vy;
        p->z += p->vz;
        p->vy += 7;
        pos.vx = p->x;
        pos.vy = p->y;
        pos.vz = p->z;

        if (z->homeY < p->y) {
            p->flag = 0;
            pos.vy = z->homeY - 0x32;
            Effect_Spawn_80069918(EFFECT_EXPLOSION, &pos);
            Obj_PlaySE_80055424(z, 0x6E);
            continue;
        }

        p->rx = (p->rx + p->spinX) % 4096;
        p->ry = (p->ry + p->spinY) % 4096;
        p->rz = (p->rz + p->spinZ) % 4096;

        if (Obj_IsOffscreen_80051430((VECTOR *)&p->x, 0, 0) == 0) {
            RotMatrixYXZ(&p->rx, p->boneMats);
            Model_PoseBones_800157A0((SkinnedModel *)p, 3);
            Model_ProjectVerts_80016A80((SkinnedModel *)p);
            Model_DrawEnvOrLit_80016EDC(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (SkinnedModel *)p);
            Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &pos);
            Effect_SpawnPuff_8006D5A8((struct PuffBytes *)&pos);
        }
    }
}

void ZakoAI_Type6B_ClearPuffs_8013EEDC(void) {
    s32 i;

    for (i = 7; i >= 0; i--) {
        D_80144A28_type6BPuffs[i].life = 0;
    }

    Zako_AddFrameHook_800575A8(&ZakoAI_Type6B_UpdatePuffs_8013F0CC);
}

s32 ZakoAI_Type6B_FindFreePuff_8013EF20(void) {
    s32 i;

    for (i = 7; i >= 0; i--) {
        if (D_80144A28_type6BPuffs[i].life == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type6B_SpawnPuff_8013EF5C(Vec3s *pos, Vec3s *vel, s8 slot, s8 kind) {
    s32 idx;
    ZakoType6BPuff *p;

    idx = ZakoAI_Type6B_FindFreePuff_8013EF20();
    if (idx != -1) {
        p = &D_80144A28_type6BPuffs[idx];
        p->x = pos->x;
        p->y = pos->y;
        p->z = pos->z;
        p->vx = vel->x;
        p->vy = vel->y;
        p->vz = vel->z;
        p->life = 8;
        p->owner = slot;
        p->hurts = kind;
    }
}

// ZakoType6BPuff (now ZakoType6BPuff): x = 0x00 ZakoType6BPuff.x; y = 0x02 ZakoType6BPuff.y; z = 0x04 ZakoType6BPuff.z; unk06 = 0x06; owner = 0x12 ZakoType6BPuff.owner: slot of the emitting zako
void ZakoAI_Type6B_PuffHitTest_8013F018(ZakoType6BPuff *puff) {
    Zako *owner;
    s16 y;
    s32 dy;

    owner = &D_800E6A20_zako[puff->owner];

    if (Player_WithinXZ_80057114(puff->x, puff->z, 0xC8) != 0) {
        y = puff->y;
        dy = (y - D_800EC2C8_playerPosY) + 0x7D;
        if (dy < 0) {
            dy = -dy;
        }

        if (dy < 0xC9) {
            Zako_AddHitSphere_8005815C(owner, 0x64, puff->x, y, puff->z, 0x201, 0x202);
        }
    }
}

void ZakoAI_Type6B_UpdatePuffs_8013F0CC(void) {
    s32 i;
    ZakoType6BPuff *p;

    for (i = 7; i >= 0; i--) {
        p = &D_80144A28_type6BPuffs[i];
        if (p->life != 0) {
            p->life = p->life - 1;
            p->x = p->x + p->vx;
            p->y = p->y + p->vy;
            p->z = p->z + p->vz;
            Effect_SpawnPuffStill_8006D5C8((struct PuffBytes *)p);

            if (p->hurts != 0) {
                ZakoAI_Type6B_PuffHitTest_8013F018(p);
            }
        }
    }
}

void ZakoAI_Type6B_StartLoopSE_8013F170(Zako *z, s32 se) {
    if (z->loopSE == -1) {
        z->loopSE = Sound_AddLoopEntry_8008850C(se | 0x7000, 0x1000, &z->posX);
    }
}

// Called through a cast where the bytes need it: unprototyped calls (no argument conversions).
void ZakoAI_Type6B_StopLoopSE_8013F1B0(Zako *z) {
    s8 slot;

    slot = z->loopSE;
    if (slot != -1) {
        Sound_FreeLoopSlot_800881F8(slot);
    }

    z->loopSE = -1;
}

void ZakoAI_Type6B_SetAnim_8013F1F4(Zako *obj, s32 animation) {
    Type6BSetAnimEntry *att0, *att1;

    obj->anim = animation;
    obj->animFrame = obj->animTable[obj->anim].start;
    att0 = (Type6BSetAnimEntry *)obj->attach0;
    att1 = (Type6BSetAnimEntry *)obj->attach1;

    switch (animation) {
    case 9:
        att1->bone = 7;
        att0->bone = 7;
        att0->vertex = 0x5D;
        att1->vertex = 0x5E;
        return;
    case 8:
        att1->bone = 0x11;
        att0->bone = 0x11;
        att0->vertex = 0xE5;
        att1->vertex = -1;
        return;
    case 5:
        att1->bone = 0x10;
        att0->bone = 0x10;
        att0->vertex = 0xCB;
        att1->vertex = 0xC5;
        return;
    }
}

s32 ZakoAI_Type6B_PlayerDistance_8013F2A4(Zako *z) {
    s32 dist;

    if (Zako_IsPlayerOutOfRangeY_8005650C(z, z->posY) != 0) {
        return -1;
    }

    dist = Vec_Length_80046638(D_800EC2A0_player.posX - z->posX, 0, D_800EC2A0_player.posZ - z->posZ);
    if (dist > 0x1400) {
        return -1;
    }

    return dist;
}

s32 ZakoAI_Type6B_ChooseAttack_8013F318(Zako *z) {
    if (ZakoAI_Type6B_PlayerDistance_8013F2A4(z) == -1) {
        return 0;
    }

    if (z->unk8F != 0) {
        z->state = ZAKO_T6B_STATE_MISSILE_WINDUP;
        ZakoAI_Type6B_SetAnim_8013F1F4(z, 9);
    } else {
        z->state = ZAKO_T6B_STATE_FIRE_SHOTS;
        ZakoAI_Type6B_SetAnim_8013F1F4(z, 8);
    }

    z->unk8F ^= 1;
    return 1;
}

void ZakoAI_Type6B_FireMissile_8013F390(Zako *obj, s32 k, s32 frame) {
    SVECTOR v;
    s16 *a;
    s16 *b;
    s32 w;
    s32 dy;
    u16 t;

    frame++;
    if (obj->animFrame == obj->animTable[obj->anim].start + frame) {
        a = (s16 *)obj->attach0;
        b = (s16 *)obj->attach1;
        w = -(k * 2) + 12;
        dy = (k & 1) * 14 + 10;
        v.vx = (a[0] * w + b[0] * (16 - w)) / 16;
        v.vy = a[1] + dy;
        v.vz = (a[2] * w + b[2] * (16 - w)) / 16;
        t = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D0_rand1 = t;
        EnemyShot_Spawn_80059324(&v, obj, 6, (u16)((t >> 8) % 5));
    }
}

void ZakoAI_Type6B_FireShots_8013F4C8(Zako *obj) {
    SVECTOR v;
    s16 *a;
    s16 *b;
    s32 t;

    t = obj->animFrame - obj->animTable[obj->anim].start;
    if (t >= 5 && t < 31) {
        t = (t - 5) % 5;
        if (t == 0) {
            a = (s16 *)obj->attach0;
            b = (s16 *)obj->attach1;
            v.vx = a[0] - b[0];
            v.vy = 0;
            v.vz = a[2] - b[2];
            VectorNormalSS(&v, &v);
            v.vx /= 48;
            v.vy /= 48;
            v.vz /= 48;
            Obj_PlaySE_80055424(obj, 0x58);
            EnemyShot_Spawn_80059324((SVECTOR *)a, obj, 1, PTOI(s32, &v));
        } else if (t == 2) {
            Obj_PlaySE_80055424(obj, 0x58);
        }
    }
}

void ZakoAI_Type6B_EmitPuff_8013F630(Zako *z) {
    SVECTOR dir;
    SVECTOR *a = (SVECTOR *)z->attach0;
    SVECTOR *b = (SVECTOR *)z->attach1;

    dir.vx = a->vx - b->vx;
    dir.vy = a->vy - b->vy;
    dir.vz = a->vz - b->vz;
    VectorNormalSS(&dir, &dir);
    dir.vx = dir.vx / 64;
    dir.vy = dir.vy / 64;
    dir.vz = dir.vz / 64;

    if (z->anim == 5) {
        ZakoAI_Type6B_SpawnPuff_8013EF5C((Vec3s *)a, (Vec3s *)&dir, z->slot, 0);
    } else {
        ZakoAI_Type6B_SpawnPuff_8013EF5C((Vec3s *)a, (Vec3s *)&dir, z->slot, 1);
    }
}

void ZakoAI_Type6B_DamageEffects_8013F718(Zako *z) {
    u8 life;

    if ((z->state != ZAKO_T6B_STATE_EXPLODED) && (D_800EC410_game.frame & 1)) {
        life = z->life;
        if (life < 5U) {
            ZakoAI_Type6B_DamageSmoke_8013D73C(z);
            ZakoAI_Type6B_DamageSmoke_8013D73C(z);
            ZakoAI_Type6B_DamageSmoke_8013D73C(z);
            ZakoAI_Type6B_DamagePuffs_8013D8A8(z);
            ZakoAI_Type6B_DamagePuffs_8013D8A8(z);
            ZakoAI_Type6B_DamageZigzag_8013D840(z);
            ZakoAI_Type6B_DamageZigzag_8013D840(z);
            return;
        }

        if (life < 0xAU) {
            ZakoAI_Type6B_DamageSmoke_8013D73C(z);
            ZakoAI_Type6B_DamageSmoke_8013D73C(z);
            ZakoAI_Type6B_DamagePuffs_8013D8A8(z);
            ZakoAI_Type6B_DamageZigzag_8013D840(z);
            return;
        }

        if (life < 0xFU) {
            ZakoAI_Type6B_DamageSmoke_8013D73C(z);
            ZakoAI_Type6B_DamageZigzag_8013D840(z);
            return;
        }

        if (life < 0x14U) {
            ZakoAI_Type6B_DamageSmoke_8013D73C(z);
        }
    }
}

void ZakoAI_Type6B_Remove_8013F800(s32 z) {
    s32 left;

    left = D_80144650_type6BDropCount - 1; // after the drop the count doubles as the number left
    D_80144650_type6BDropCount = left;

    if (left == 0) {
        Mechanism_Signal_8005B8A0(0xF, 0x1E, 0);
    }

    Zako_Kill_80051EB8((Zako *)z, 1);
}

void ZakoAI_Type6B_Explode_8013F850(Zako *z) {
    z->state = ZAKO_T6B_STATE_EXPLODED;
    ((void (*)(void))ZakoAI_Type6B_ScatterParts_8013E9E0)(); // takes z; it arrives through a0
    Obj_Countdown_800558AC(z, 0x3C);
    z->size = 0;
    Zako_DisableCollision_80051E54(z);
    Zako_DropItems_8005218C(z);
    Obj_PlaySE_80055424(z, 0x4D);
    Effect_Explosion_8006B450(z->posX, z->posY, z->posZ);
}

s32 ZakoAI_Type6B_CheckHit_8013F8BC(Zako *z) {
    u32 flags;
    CollisionShape *obj;
    s32 kind;

    if (z->kbMode != ZAKO_KB_NONE) {
        ((void (*)())ZakoAI_Type6B_StopLoopSE_8013F1B0)();

        if (z->life != 0) {
            if (Player_WithinXZ_80057114(z->posX, z->posZ, 1000) != 0) {
                Part *a = (Part *)z->attach0;
                Part *b = (Part *)z->attach1;
                b->bone = 0x10;
                a->bone = 0x10;
                a->vertex = 0xCB;
                b->vertex = 0xC5;
                z->prevAnim = 5;
            } else {
                z->prevAnim = 8;
            }
        } else {
            z->prevAnim = 9;
        }

        if (z->homeY + 0x600 < z->posY) {
            ZakoAI_Type6B_Remove_8013F800(PTOI(s32, z));
        }

        return 1;
    }

    flags = z->flags.w;
    if ((flags >> 20) & 1) {
        z->flags.w = flags & 0xFFEFFFFF;

        if (z->life != 0) {
            if (Player_WithinXZ_80057114(z->posX, z->posZ, 1000) != 0) {
                z->state = ZAKO_T6B_STATE_EMIT_PUFFS;
                ZakoAI_Type6B_SetAnim_8013F1F4(z, 5);
                ZakoAI_Type6B_StartLoopSE_8013F170(z, 0x65);
                return 0;
            }

            z->state = ZAKO_T6B_STATE_FIRE_SHOTS;
            ZakoAI_Type6B_SetAnim_8013F1F4(z, 8);
            z->unkDD = 0;
        } else {
            z->state = ZAKO_T6B_STATE_DYING;
            z->anim = 9;
            z->animFrame = z->animTable[9].start;
            Obj_Countdown_800558AC(z, 0x1E);
            z->unkDD = 0;
        }
    } else if (z->unkDD != 0) {
        if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
            obj = Collision_GetShape_800721D0((u16) z->contact & CONTACT_NODE_MASK);
            kind = Collision_GetType_80072214((u16) z->contact & CONTACT_NODE_MASK);
            if (((obj->attack & 0xFF00) != 0xD00) && (kind != 2)) {
                z->prevAnim = z->anim;
                z->anim = z->hitAnim;
                z->animFrame = z->animTable[z->anim].start;
                Zako_TakeHit_80052600(z);
                Zako_PlayHitEffect_80052884(z);
                return 1;
            }
        }
    }

    return 0;
}

s32 ZakoAI_Type6B_CheckPlayerClose_8013FAD4(Zako *z) {
    if (ZakoAI_Type6B_PlayerDistance_8013F2A4(z) < 0x4E3) {
        z->state = ZAKO_T6B_STATE_ATTACK_END;
        z->anim = 0xB;
        z->animFrame = z->animTable[11].start;
        return 1;
    }

    return 0;
}

void ZakoAI_Type6B_AddBodyHitSphere_8013FB24(Zako *z) {
    u8 cooldown;
    u8 state;

    if (z->size == 0) {
        return;
    }

    state = z->state;
    if (state == ZAKO_T6B_STATE_DYING) {
        return;
    }

    if (state == ZAKO_T6B_STATE_EXPLODED) {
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

    z->hit[1] = Zako_AddHitSphereNear_80058240(z, 0x118, z->posX, (z->posY - 0xC8), z->posZ, 0, COLLSHAPE_KNOCK_SLIDE);
}

void ZakoAI_Type6B_Init_8013FBDC(Zako *a) {
    SubThing *p;

    a->shadowSize = 0x12C;
    a->turnSpeed = 0x5B;
    a->radius = 0xE6;
    a->height = 0x190;
    a->hitAnim = 4;
    a->weight = 7;
    a->drops = 6;
    a->loopSE = -1;
    a->flags.w &= ~ZAKO_FLAG_HIT_KIND_MASK;
    a->flags.w |= 0x1000000;
    a->flags.w |= ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    a->size = 0;
    a->unkDD = 1;
    a->flags.w &= ~ZAKO_FLAG_HITTABLE;
    a->life = 0x14;
    a->flags.w |= ZAKO_FLAG_HAS_ATTACH;

    p = &D_80144658_type6BLauncherPorts[D_800E7860_zakoGen.live].attach0;
    a->attach0 = PTOI(s32, p);
    p->bone = 7;
    ((SubThing *)a->attach0)->vertex = 0x5D;

    p = &D_80144658_type6BLauncherPorts[D_800E7860_zakoGen.live].attach1;
    a->attach1 = PTOI(s32, p);
    p->bone = 7;
    ((SubThing *)a->attach1)->vertex = 0x5E;

    ZakoAI_Type6B_ClearPuffs_8013EEDC();

    a->state = ZAKO_T6B_STATE_WAIT;
    a->unkDE = 0;
    a->unk8F = 0;
    a->posY -= 0xBB8;
    Zako_DisableCollision_80051E54(a);
    D_80144650_type6BDropCount = 0;
    D_800E7860_zakoGen.live++;
}

// A big shooter that waits high above its home (posY - 0xBB8). Each one counts itself into D_80144650_type6BDropCount when Spike comes near, and they all drop together once the count reaches D_800E7861_zakoGenLive. It fires missiles (state 7) or shots (state 9); when CheckHit sees flag bit 20 with Spike within 1000 it emits puffs instead (state 10). When the last one is removed, Mechanism_Signal(0xF, 0x1E, 0) advances spawn entry 0x1E.
void ZakoAI_Type6B_Update_8013FD38(Zako *z) {
    if (((z->flags.w >> 3) & 1) == 0) {
        ZakoAI_Type6B_Init_8013FBDC(z);
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(z, z->radius);
    ZakoAI_Type6B_DamageEffects_8013F718(z);

    if (ZakoAI_Type6B_CheckHit_8013F8BC(z) != 0) {
        return;
    }

    Zako_TurnToPlayer_8005698C(z);

    switch (z->state) {
    case ZAKO_T6B_STATE_DYING:
        if (z->animTable[z->anim].start + 3 < z->animFrame) {
            z->animFrame = z->animTable[z->anim].start;
        }

        ((void (*)(Zako *))ZakoAI_Type6B_DyingBlasts_8013DAC8)(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type6B_Explode_8013F850(z);
        }
        break;
    case ZAKO_T6B_STATE_EXPLODED:
        ZakoAI_Type6B_UpdateParts_8013ECCC(z);

        if (Obj_Countdown_800558AC(z, -1) == 0) {
            ZakoAI_Type6B_Remove_8013F800(PTOI(s32, z));
        }
        break;
    case ZAKO_T6B_STATE_WAIT:
        if (Player_WithinXZ_80057114(z->homeX, z->homeZ, 0x800) != 0) {
            if (((z->homeY - D_800EC2C8_playerPosY) < 0 ? -(z->homeY - D_800EC2C8_playerPosY) : (z->homeY - D_800EC2C8_playerPosY)) < 200) {
                D_80144650_type6BDropCount++;
                z->state = ZAKO_T6B_STATE_WAIT_ALL_READY;
            }
        }
        break;
    case ZAKO_T6B_STATE_WAIT_ALL_READY:
        if (D_80144650_type6BDropCount == D_800E7861_zakoGenLive) {
            z->state = ZAKO_T6B_STATE_DROP;
            z->anim = 12;
            z->animFrame = z->animTable[z->anim].start;
            z->size = 12;
            z->velY = 0;
            Zako_EnableCollision_80051DEC(z);
        }
        break;
    case ZAKO_T6B_STATE_DROP:
        Zako_TurnToPlayer_8005698C(z);
        z->velY += 7;
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].start + 0x28);

        if (Zako_FallToGround_800564AC(z) != 0) {
            z->state = ZAKO_T6B_STATE_LAND;
            Obj_PlaySE_80055424(z, 0x4B);
            Obj_PlaySE_80055424(z, 0x8D);
            ZakoAI_Type6B_LandingRing_8013E990(z);
        }
        break;
    case ZAKO_T6B_STATE_LAND:
        Zako_TurnToPlayer_8005698C(z);

        if (z->animFrame < z->animTable[z->anim].end) {
            break;
        }

        z->state = ZAKO_T6B_STATE_CHOOSE_ATTACK;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        break;
    case ZAKO_T6B_STATE_CHOOSE_ATTACK:
        ZakoAI_Type6B_ChooseAttack_8013F318(z);
        break;
    case ZAKO_T6B_STATE_ATTACK_END:
        if (z->animFrame >= z->animTable[z->anim].end && ZakoAI_Type6B_ChooseAttack_8013F318(z) == 0) {
            z->state = ZAKO_T6B_STATE_CHOOSE_ATTACK;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
        }
        break;
    case ZAKO_T6B_STATE_MISSILE_WINDUP:
        if (z->animFrame >= z->animTable[z->anim].end) {
            z->state = ZAKO_T6B_STATE_FIRE_MISSILES;
            z->anim = 10;
            z->animFrame = z->animTable[10].start;
        }
        break;
    case ZAKO_T6B_STATE_FIRE_MISSILES:
        ZakoAI_Type6B_FireMissile_8013F390(z, 0, 0);
        ZakoAI_Type6B_FireMissile_8013F390(z, 4, 0);

        if (z->animFrame >= z->animTable[z->anim].end && ZakoAI_Type6B_CheckPlayerClose_8013FAD4(z) == 0) {
            z->state = ZAKO_T6B_STATE_MISSILE_WAIT;
            Obj_Countdown_800558AC(z, 0x14);
        }
        break;
    case ZAKO_T6B_STATE_MISSILE_WAIT:
        Zako_ClampAnimFrame_800570F4(z, z->animTable[z->anim].start);

        if (ZakoAI_Type6B_CheckPlayerClose_8013FAD4(z) == 0 && Obj_Countdown_800558AC(z, -1) == 0) {
            z->state = ZAKO_T6B_STATE_ATTACK_END;
            z->anim = 11;
            z->animFrame = z->animTable[11].start;
        }
        break;
    case ZAKO_T6B_STATE_FIRE_SHOTS:
        ZakoAI_Type6B_FireShots_8013F4C8(z);

        if (z->animFrame >= z->animTable[z->anim].end - 1) {
            z->unkDD = 1;
            z->state = ZAKO_T6B_STATE_ATTACK_END;
            z->anim = 0;
            z->animFrame = z->animTable[0].start;
        }
        break;
    case ZAKO_T6B_STATE_EMIT_PUFFS:
        ZakoAI_Type6B_EmitPuff_8013F630(z);

        if (z->animFrame >= z->animTable[z->anim].end) {
            if (z->anim == 5) {
                z->anim = 6;
                z->animFrame = z->animTable[6].start;
            } else {
                z->state = ZAKO_T6B_STATE_ATTACK_END;
                z->anim = 7;
                z->animFrame = z->animTable[7].start;
                ZakoAI_Type6B_StopLoopSE_8013F1B0(z);
            }
        }
        break;
    }

    ZakoAI_Type6B_AddBodyHitSphere_8013FB24(z);
}

// ---- Zako type 0x08 -------------------------------------------------------

void ZakoAI_Type08_ClearBolts_801401F4(void) {
    s32 i;

    for (i = 5; i >= 0; i--) {
        D_80144AD0_type08Bolts[i].timer = 0;
    }

    Zako_AddFrameHook_800575A8(&ZakoAI_Type08_DrawBolts_80140310);
}

s32 ZakoAI_Type08_FindFreeBolt_80140238(void) {
    s32 i;

    for (i = 5; i >= 0; i--) {
        if (D_80144AD0_type08Bolts[i].timer == 0) {
            return i;
        }
    }

    return -1;
}

void ZakoAI_Type08_SpawnBolt_80140274(Bytes8 *pos, Bytes8 *end) {
    s32 idx;
    Ent *bolt;

    idx = ZakoAI_Type08_FindFreeBolt_80140238();
    if (idx != -1) {
        bolt = (Ent *)((u8 *)D_80144AD0_type08Bolts + idx * sizeof(Ent));
        bolt->start = *pos;
        bolt->end = *end;
        bolt->timer = 3;
    }
}

void ZakoAI_Type08_DrawBolts_80140310(void)
{
    s32 i;
    Type08DrawBoltsEntry *entry;

    for (i = 5; i >= 0; i--) {
        entry = (Type08DrawBoltsEntry *)((u8 *)D_80144AD0_type08Bolts + i * sizeof(Type08DrawBoltsEntry));
        if (entry->timer != 0) {
            entry->timer--;
            Effect_DrawBolt_8006F2D4(&entry->start, &entry->end, D_800EC410_game.frame);
        }
    }
}

void ZakoAI_Type08_MuzzlePos_80140380(Zako *z, SVECTOR *out, s32 dist) {
    out->vx = z->posX + ((z->dir.vx * dist) >> 12);
    out->vy = (z->posY + ((z->dir.vy * dist) >> 12)) - 0x4C;
    out->vz = z->posZ + ((z->dir.vz * dist) >> 12);
}

void ZakoAI_Type08_ChargeEffect_801403E8(Zako *z) {
    SVECTOR vel;
    Unk80140380 muzzle;
    u8 c;

    c = z->countdown;
    if (c >= 0x41) {
        if ((c & 3) == 0) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            vel.vx = z->velX + ((D_800AE9D0_rand1 >> 8) - 0x80) * 2;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            vel.vy = z->velY - ((D_800AE9D0_rand1 >> 8) - 0x80) * 2;
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            vel.vz = z->velZ + ((D_800AE9D0_rand1 >> 8) - 0x80) * 2;
            ZakoAI_Type08_MuzzlePos_80140380(z, (SVECTOR *)&muzzle, 0x72);
            ZakoAI_Type08_SpawnBolt_80140274((Bytes8 *)&muzzle, (Bytes8 *)&vel);
        }

        if (z->countdown >= 0x4B) {
            D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
            if (((D_800AE9D0_rand1 >> 8) & 3) == 0) {
                Obj_PlaySE_80055424(z, 0x5B);
            }
        }
    } else {
        u8 d;

        d = 0x40 - c;

        if (c == 0x40) {
            Obj_PlaySE_80055424(z, 0x8E);
        }

        Effect_DrawTexturedSphere_8006E614((SVECTOR *)&z->velX, z->countdown * 24, 4, (d << 16) | (d << 8) | d);
        z->countdown = z->countdown * 3 / 4;
    }
}

void ZakoAI_Type08_Fire_80140598(Zako *self) {
    SVECTOR dir;
    int x;
    int y;
    int z;
    int dy;
    void *vel;

    dir.vx = D_800EC2A0_player.posX - self->posX;
    dy = (u16)self->posY;
    dir.vy = D_800EC2A0_player.posY - dy - 0x34;
    dir.vz = D_800EC2A0_player.posZ - self->posZ;
    VectorNormalSS(&dir, &dir);
    x = dir.vx;
    if (x < 0) {
        x += 0xF;
    }

    y = dir.vy;
    dir.vx = x >> 4;

    if (y < 0) {
        y += 0xF;
    }

    z = dir.vz;
    dir.vy = y >> 4;

    if (z < 0) {
        z += 0xF;
    }

    vel = &self->velX;
    dir.vz = z >> 4;
    EnemyShot_Spawn_80059324(vel, self, 2, PTOI(s32, &dir));
    Effect_SpawnRings_800702E4(vel, D_8014416C_fireRing, 1, 0, &self->dir);
    Obj_PlaySE_80055424(self, 0xA0);
}

void ZakoAI_Type08_AimAtPlayer_80140694(Zako *z) {
    SVECTOR *dir;

    z->dir.vx = D_800EC2A0_player.posX - z->posX;
    z->dir.vy = D_800EC2A0_player.posY - z->posY;
    z->dir.vz = D_800EC2A0_player.posZ - z->posZ;
    dir = &z->dir;
    VectorNormalSS(dir, dir);
}

s32 ZakoAI_Type08_PlayerNearHome_801406FC(Zako *z) {
    return Zako_IsPlayerOutOfRange_8005656C(z, z->homeX, z->posY, z->homeZ, 0x800) == 0;
}

s32 ZakoAI_Type08_CheckHit_80140730(Zako *z) {
    CollisionShape *shape;

    if ((z->contact >> 0x1C) == CONTACT_HIT_BY_ATTACK) {
        shape = Collision_GetShape_800721D0((u16)z->contact & CONTACT_NODE_MASK);
        if ((z->state != 1) || ((shape->attack & 0xFF00) == 0x800)) {
            Zako_TakeHit_80052600(z);
            Zako_PlayHitEffect_80052884(z);
            return 1;
        }

        Zako_SpawnDeflectSparks_8005746C(z, (*(u16 *)&shape->x - z->posX), (z->posY - *(u16 *)&shape->y), (*(u16 *)&shape->z - z->posZ));
        Obj_PlaySE_80055424(z, 0x67);
        return 0;
    }

    return 0;
}

void ZakoAI_Type08_Update_80140800(Zako *obj) {
    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 100;
        obj->turnSpeed = 0x5B;
        obj->radius = 0xC8;
        obj->height = 0xC8;
        obj->flags.w = (obj->flags.w & ~ZAKO_FLAG_ROT_MODE) | ZAKO_FLAG_ROT_DIR;
        obj->drops = 4;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->size = 6;
        obj->flags.w = (obj->flags.w & ~ZAKO_FLAG_HIT_KIND_MASK) | ZAKO_FLAG_DEFEAT_EXPLOSION;
        ZakoAI_Type08_ClearBolts_801401F4();
        obj->state = 1;
        obj->anim = 0;
        obj->animFrame = obj->animTable[0].start;
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    if (ZakoAI_Type08_CheckHit_80140730(obj) != 0) {
        return;
    }

    ZakoAI_Type08_AimAtPlayer_80140694(obj);

    switch (obj->state) {
    case 1:
        if (ZakoAI_Type08_PlayerNearHome_801406FC(obj) != 0) {
            obj->state = 2;
            obj->anim = 1;
            obj->animFrame = obj->animTable[1].start;
            Obj_PlaySE_80055424(obj, 0x5C);
        }
        break;
    case 2:
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = 3;
            obj->anim = 2;
            obj->animFrame = obj->animTable[2].start;
            Obj_Countdown_800558AC(obj, 0x90);
        }
        break;
    case 3:
        ZakoAI_Type08_MuzzlePos_80140380(obj, (SVECTOR *)&obj->velX, 0xA2);
        ZakoAI_Type08_ChargeEffect_801403E8(obj);

        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            ZakoAI_Type08_Fire_80140598(obj);
            obj->state = 4;
            Obj_Countdown_800558AC(obj, 0x1E);
        }
        break;
    case 4:
        if (Obj_Countdown_800558AC(obj, -1) == 0) {
            if (ZakoAI_Type08_PlayerNearHome_801406FC(obj) != 0) {
                obj->state = 3;
                Obj_Countdown_800558AC(obj, 0x90);
            } else {
                obj->state = 5;
                obj->anim = 3;
                obj->animFrame = obj->animTable[3].start;
                Obj_PlaySE_80055424(obj, 0x5C);
            }
        }
        break;
    case 5:
        if (obj->animFrame >= obj->animTable[obj->anim].end) {
            obj->state = 1;
            obj->anim = 0;
            obj->animFrame = obj->animTable[0].start;
        }
        break;
    }
}

// ---- Mechanisms -----------------------------------------------------------

// Mechanism fields as Mechanism_AllOnTriggerInit_80140AA0 and Mechanism_AllOnTriggerUpdate_80140AF0 use them:
//   unkA: nonzero starts in state 1 with the target triggered (that it holds a saved state is unverified)
//   unkC (target): spawn entry triggered; spawn entry triggered on each change
// Mechanism fields as Mechanism_AllOnTriggerInit_80140AA0, Mechanism_AllOnTriggerUpdate_80140AF0, Mechanism_PoweredRideUpdate_80142908, Mechanism_TriggerOnCountInit_80142C10 and Mechanism_TriggerOnCountUpdate_80142C9C use them:
//   state: 0 waiting for count > threshold with playerMode 8, 1 waiting for playerMode 0, 2 done
//   unk8 (countEntry): spawn entry whose count is tested
//   unkA (threshold): count that must be exceeded
//   unkC (eventCam): event camera number + 1, 0 = none
//   unkE (target): first spawn entry triggered
//   unk10 (target2): second spawn entry triggered
s32 Mechanism_AllOnTriggerInit_80140AA0(Mechanism *self) {
    if (self->unkA == 0) {
        self->state = ALLONTRIGGER_WAIT;
    } else {
        Mechanism_Trigger_8008FD10(self->unkC, self);
        self->state = ALLONTRIGGER_ALL_ON;
    }

    return 0;
}

s32 Mechanism_AllOnTriggerUpdate_80140AF0(Mechanism *self) {
    switch (self->state) {
    case ALLONTRIGGER_WAIT:
        if (Mechanism_AllListedOn_80140B7C((AllListedOnObj *)self) != 0) {
            Mechanism_Trigger_8008FD10(self->unkC, self);
            self->state = ALLONTRIGGER_ALL_ON;
        }
        break;
    case ALLONTRIGGER_ALL_ON:
        if (Mechanism_AllListedOn_80140B7C((AllListedOnObj *)self) == 0) {
            Mechanism_Trigger_8008FD10(self->unkC, self);
            self->state = ALLONTRIGGER_WAIT;
        }
        break;
    }

    return 0;
}

s32 Mechanism_AllListedOn_80140B7C(AllListedOnObj *self) {
    s16 i;
    s16 n;
    Mechanism *e;

    n = self->count;
    if (n <= 0) {
        return 0;
    }

    for (i = 0; i < n; i++) {
        e = (Mechanism *) (D_800F4638_mechanisms + *(s16 *) (i * 2 + PTOI(s32, self)+ 0x10) * sizeof(Mechanism));
        if (e->state != 1) {
            return 0;
        }
    }

    return 1;
}

int Mechanism_CountSlideZInit_80140C00(Task *task)
{
    RoomObj *object = &D_800EC410_game.roomObjs[task->index];
    short x = object->x;
    short y = object->y;
    short z = object->z;
    Mechanism *entry;

    object->baseX = x;
    object->baseY = y;
    object->baseZ = z;
    object->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    task->state = 0;
    task->counter = 0;
    task->field16 = -1;

    if (task->entry >= 0) {
        entry = &D_800EC410_game.mechanisms[task->entry];
        entry->unk6 = task->value;
    }

    if (task->other >= 0) {
        entry = &D_800EC410_game.mechanisms[task->other];
        entry->unk6 = task->value;
    }

    return 0;
}

// Mechanism fields as Mechanism_CountSlideZUpdate_80140CB4 uses them:
//   unk8 (plusEntry): spawn entry whose count pushes the object toward -z (-1 = none)
//   unkA (minusEntry): spawn entry whose count is subtracted (-1 = none)
//   unkC (limit): largest offset either way
//   unk16 (loopSE): handle of loop SE 0x7F while moved, -1 = none (the Mechanism.unk16 slot)
s32 Mechanism_CountSlideZUpdate_80140CB4(Mechanism *self) {
    RoomObj *obj;
    Mechanism *n;
    s32 val;
    s32 c;

    val = 0;
    obj = &D_800EC410_game.roomObjs[self->roomObj];

    if (self->unk8 >= 0) {
        n = &D_800EC410_game.mechanisms[self->unk8];
        val = n->unk16;
    }

    if (self->unkA >= 0) {
        n = &D_800EC410_game.mechanisms[self->unkA];
        val -= n->unk16;
    }

    c = self->unkC;
    if (val > c) {
        val = c;
    } else if (val < -c) {
        val = -c;
    }

    if (val != 0) {
        if (self->unk16 < 0) {
            self->unk16 = Sound_PlayLooped_800879B8(1, 0x7F);
        } else {
            Sound_SetSEPosVolume_80087C0C(0x7F, self->unk16, 0x1000, obj);
        }
    } else if (self->unk16 >= 0) {
        Sound_StopSE_80088144(0x7F, self->unk16);
        self->unk16 = -1;
    }

    obj->z = obj->baseZ - val;

    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].posZ = obj->baseZ - val;
    }

    return 0;
}

// Mechanism fields as Mechanism_DriftPlatformInit_80140E1C uses them:
//   unk8 (bounceEntry): spawn entry whose room object ends the drift: on overlap SE 0xB6 and the platform goes back (-1 = none)
//   unk10 (endX): x at which the drift restarts: the bounce object's baseX
//   unk14 (moveZ): state 0: z = baseZ - moveZ by the time x reaches endX (random each drift); after a hit: z step per frame (state 2 z += moveZ)
s32 Mechanism_DriftPlatformInit_80140E1C(Mechanism *self) {
    RoomObj *ent;
    Mechanism *node;
    s32 t;
    s32 v;

    ent = &D_800EC410_game.roomObjs[self->roomObj];
    ent->baseX = ent->x;
    ent->baseY = ent->y;
    ent->baseZ = ent->z;
    self->state = DRIFTPLATFORM_DRIFT;
    self->unk6 = 0;

    if (self->unk8 >= 0) {
        node = D_800EC410_game.mechanisms + self->unk8;
        ent = &D_800EC410_game.roomObjs[node->roomObj];
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        self->unk10 = ent->baseX;
        self->unk12 = ent->baseY;
        t = ((D_800AE9D0_rand1 >> 8) * 0x740) / 256;
        v = t - 0x3A0;
        self->unk14 = v;

        if (v < 0) {
            self->unk14 = t - 0x520;
        } else {
            self->unk14 = t - 0x220;
        }

        self->unk14 += 0x80;
    }

    return 0;
}

// Carries Spike and the RC car only while returning (state 2).
// Mechanism fields as Mechanism_DriftPlatformUpdate_80140F24 uses them:
//   unk8 (bounceEntry): spawn entry whose room object ends the drift: on overlap SE 0xB6 and the platform goes back (-1 = none)
//   unkC (speed): x distance per frame while drifting, also the return speed after an off-centre hit
//   unkE (speedCentre): return x speed after a centre hit
//   unk10 (endX): x at which the drift restarts (the bounce object's baseX, Init)
//   unk14 (moveZ): state 0: z = baseZ - moveZ by the time x reaches endX (random each drift); after a hit: z step per frame (state 2 z += moveZ)
//   unk16 (moveX): x step per frame in state 2 (the Mechanism.unk16 slot)
s32 Mechanism_DriftPlatformUpdate_80140F24(Mechanism *p) {
    RoomObj *e;
    RoomObj *f;
    Mechanism *u;
    s32 half;
    s32 v;
    s32 ox;
    s32 oz;

    e = &D_800EC410_game.roomObjs[p->roomObj];

    switch (p->state) {
    case DRIFTPLATFORM_DRIFT:
        p->unk6 += p->unkC;
        e->x = e->baseX - p->unk6;
        e->z = e->baseZ - (p->unk6 * p->unk14) / (e->baseX - p->unk10);

        if (e->model >= 0) {
            D_800B4E24_roomModels[e->model].posX = e->x;
            D_800B4E24_roomModels[e->model].posZ = e->z;
        }

        if (p->unk8 >= 0) {
            u = &D_800EC410_game.mechanisms[p->unk8];
            f = &D_800EC410_game.roomObjs[u->roomObj];
            if (e->z + e->sizeZ > f->z - f->sizeZ && e->z - e->sizeZ < f->z + f->sizeZ &&
                e->x - f->x < e->sizeX + f->sizeX) {
                half = f->sizeZ / 2;
                if ((e->z - f->z < 0 ? -(e->z - f->z) : (e->z - f->z)) < half) {
                    p->unk14 = (e->baseZ - e->z) / ((e->baseX - f->x) / p->unkE);
                    p->unk16 = p->unkE;
                    p->state = DRIFTPLATFORM_PAUSE;
                } else {
                    p->unk16 = p->unkC;

                    if (e->z < f->z) {
                        p->unk14 = -p->unkC;
                    } else {
                        p->unk14 = p->unkC;
                    }

                    p->state = DRIFTPLATFORM_RETURN;
                }

                Sound_PlaySEAt_80087AF8(0xB6, (Vec3u *)e);
                p->unk6 = 0;
                break;
            }
        }

        if (e->x < p->unk10) {
            p->unk6 = 0;
            v = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) * 0x740) / 256;
            p->unk14 = v - 0x3A0;

            if (v - 0x3A0 < 0) {
                p->unk14 = v - 0x520;
            } else {
                p->unk14 = v - 0x220;
            }

            p->unk14 += 0x80;
            Sound_PlaySEAt_80087AF8(0xB5, (Vec3u *)&e->baseX);
        }
        break;
    case DRIFTPLATFORM_PAUSE:
        if (++p->unk6 >= 0x1F) {
            p->state = DRIFTPLATFORM_RETURN;
            p->unk6 = 0;
        }
        break;
    case DRIFTPLATFORM_RETURN:
        ox = e->x;
        oz = e->z;
        e->x += p->unk16;
        e->z += p->unk14;

        if (e->model >= 0) {
            D_800B4E24_roomModels[e->model].posX = e->x;
            D_800B4E24_roomModels[e->model].posZ = e->z;
        }

        if (D_800EC2A0_player.floorObj == p->roomObj) {
            D_800EC2A0_player.posX += e->x - ox;
            D_800EC2A0_player.posZ += e->z - oz;
        }

        if (D_800F5AE0_rcCar.floorObj == p->roomObj) {
            D_800F5AE0_rcCar.posX += e->x - ox;
            D_800F5AE0_rcCar.posZ += e->z - oz;
        }

        if (e->x > e->baseX) {
            p->unk6 = 0;
            v = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) * 0x740) / 256;
            p->unk14 = v - 0x3A0;

            if (v - 0x3A0 < 0) {
                p->unk14 = v - 0x520;
            } else {
                p->unk14 = v - 0x220;
            }

            p->state = DRIFTPLATFORM_DRIFT;
            p->unk14 += 0x80;
            Sound_PlaySEAt_80087AF8(0xB5, (Vec3u *)&e->baseX);
        }
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_CountStretchInit_8014143C uses them:
//   unk8 (countEntry): spawn entry whose count drives the z scale (-1 = none)
//   unkA (scaleMax): largest z scale; reaching it starts the hold
//   unkC (scaleMin): smallest (rest) z scale
//   unk12 (scaleZ): current z scale (0x1000 = 1)
//   unk14 (baseSizeZ): the object's sizeZ at scale 1
//   unk16 (loopSE): handle of loop SE 0x7F, -1 = none (the Mechanism.unk16 slot)
s32 Mechanism_CountStretchInit_8014143C(Mechanism *self) {
    SVECTOR scale;
    RoomObj *obj;
    Mechanism *e;
    s32 idx;
    s32 size;

    obj = &D_800EC410_game.roomObjs[self->roomObj];
    self->state = COUNTSTRETCH_FOLLOW;
    self->unk6 = 0;
    self->unk12 = self->unkC;
    self->unk14 = obj->sizeZ;
    idx = self->unk8;
    self->unk16 = -1;

    if (idx >= 0) {
        e = (Mechanism *)((u8 *)D_800EC410_game.mechanisms + (idx * 0x18));
        e->unk6 = self->unkA;
    }

    if (obj->model > 0) {
        scale.vy = 0x1000;
        scale.vx = 0x1000;
        scale.vz = self->unk12;
        Matrix_FromScale_800147F0((unsigned short *)&scale, (unsigned short *)D_800B4E24_roomModels[obj->model].rotOrMtx);
        size = self->unk14 * self->unk12;
        if (size < 0) {
            size += 0xFFF;
        }

        obj->sizeZ = size >> 0xC;
    }

    return 0;
}

// Mechanism fields as Mechanism_CountStretchUpdate_8014153C uses them:
//   unk16 (count)
// Mechanism fields as Mechanism_CountStretchUpdate_8014153C uses them:
//   unk6 (timer): hold countdown in state 1
//   unk8 (countEntry): spawn entry whose count drives the z scale (-1 = none)
//   unkA (scaleMax): largest z scale; reaching it starts the hold
//   unkC (scaleMin): smallest (rest) z scale
//   unkE (shrinkStep): subtracted from the scale per frame in state 2
//   unk10 (holdFrames): loaded into timer on reaching scaleMax from state 0; the hold (state 1) lasts holdFrames + 1 frames
//   unk12 (scaleZ): current z scale
//   unk14 (baseSizeZ): the object's sizeZ at scale 1
//   unk16 (loopSE): handle of loop SE 0x7F, -1 = none
s32 Mechanism_CountStretchUpdate_8014153C(Mechanism *self) {
    Vec3s scale;
    RoomObj *obj;
    Mechanism *e;
    s32 count;
    s32 prod;

    count = 0;
    obj = &D_800EC410_game.roomObjs[self->roomObj];

    if (self->unk8 >= 0) {
        e = self->unk8 + D_800EC410_game.mechanisms;
        count = e->unk16;
    }

    switch (self->state) {
    case COUNTSTRETCH_FOLLOW:
        if (count < self->unk12) {
            self->state = COUNTSTRETCH_RETURN;
        } else {
            self->unk12 = count;

            if (count >= self->unkA) {
                self->unk12 = self->unkA;
                self->state = COUNTSTRETCH_HELD;
                self->unk6 = self->unk10;
            }
        }
        break;
    case COUNTSTRETCH_HELD:
        self->unk6 -= 1;
        if (self->unk6 < 0) {
            self->state = COUNTSTRETCH_RETURN;
        }
        break;
    case COUNTSTRETCH_RETURN:
        self->unk12 -= self->unkE;
        if (self->unk12 < count) {
            self->unk12 = count;

            if (count >= self->unkA) {
                self->unk12 = self->unkA;
                self->state = COUNTSTRETCH_HELD;
                self->unk6 = self->unkC; // scaleMin, not holdFrames (true to the bytes)
            } else {
                self->state = COUNTSTRETCH_FOLLOW;
            }
        } else if (self->unk12 < self->unkC) {
            self->unk12 = self->unkC;
            self->state = COUNTSTRETCH_FOLLOW;
        }
        break;
    }

    if (self->unk12 > self->unkC) {
        if (self->unk16 < 0) {
            self->unk16 = Sound_PlayLooped_800879B8(1, 0x7F);
        } else {
            Sound_SetSEPosVolume_80087C0C(0x7F, self->unk16, 0x1800, obj);
        }
    } else if (self->unk16 >= 0) {
        Sound_StopSE_80088144(0x7F, self->unk16);
        self->unk16 = -1;
    }

    if (obj->model > 0) {
        scale.x = scale.y = 0x1000;
        scale.z = self->unk12;
        Matrix_FromScale_800147F0((unsigned short *)&scale, (void *)D_800B4E24_roomModels[obj->model].rotOrMtx);
        prod = self->unk14 * self->unk12;
        if (prod < 0) {
            prod += 0xFFF;
        }

        obj->sizeZ = prod >> 12;
    }

    return 0;
}

// Mechanism fields as Mechanism_RevealSeqInit_80141790 uses them:
//   unk6 (timer): frame counter of the sequence
//   unkA (duration): length of the sequence in 2-frame units
//   unkC (objIds01): room objects 0 (high byte) and 1 (low byte) to reveal, 0xFF = none
//   unkE (objIds23): room objects 2 and 3 to reveal (high / low byte)
//   unk10 (objIds45): room objects 4 and 5 to reveal (high / low byte)
//   unk12 (objIds67): room objects 6 and 7 to reveal (high / low byte)
//   unk14 (interval): frames between reveals / 2: duration / object count
s32 Mechanism_RevealSeqInit_80141790(Mechanism *self) {
    s16 ids[8];
    s16 i;
    s16 count;
    RoomObj *e;
    s16 id;
    u16 t;

    ids[0] = (u16)self->unkC >> 8;
    ids[1] = (u16)self->unkC & 0xFF;
    ids[2] = (u16)self->unkE >> 8;
    ids[3] = (u16)self->unkE & 0xFF;
    ids[4] = (u16)self->unk10 >> 8;
    ids[5] = (u16)self->unk10 & 0xFF;
    ids[6] = (u16)self->unk12 >> 8;
    ids[7] = (u16)self->unk12 & 0xFF;
    i = 0;
    count = 0;

    for (; i < 8; i++) {
        id = ids[i];
        if (id >= 0 && id != 0xFF) {
            e = D_800F4410_gameHi.roomObjs + id;
            count++;
            e->flags = (e->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            t = e->model + i;
            e->model = t;
            D_800B4E24_roomModels[(s16)t].areaMask = 0;
        }
    }

    self->state = 0;
    self->unk6 = 0;
    self->unk14 = self->unkA / count;
    return 0;
}

s32 Mechanism_RevealSeqUpdate_801418DC(Anim801418DC *self) {
    s16 ids[8];
    s32 num;
    s32 den;
    RoomObj *obj;

    self->timer++;
    if (self->timer < self->duration * 2) {
        if (self->timer >= (self->interval / 2) * 2) {
            ids[0] = self->objIds01 >> 8;
            ids[1] = (u8)self->objIds01;
            ids[2] = self->objIds23 >> 8;
            ids[3] = (u8)self->objIds23;
            ids[4] = self->objIds45 >> 8;
            ids[5] = (u8)self->objIds45;
            ids[6] = self->objIds67 >> 8;
            ids[7] = (u8)self->objIds67;
            num = self->timer - (self->interval / 2) * 2;
            den = self->interval * 2;
            if ((num % den) == 0) {
                obj = &D_800EC410_game.roomObjs[ids[num / den]];
                obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
                D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
            }
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_AppearOnTriggerInit_80141A6C uses them:
//   unkA (watchEntry): spawn entry whose state 1 makes the object appear (-1 = none)
//   unk16 (count): set -1 here when the watched entry is not on, not read by this mechanism
s32 Mechanism_AppearOnTriggerInit_80141A6C(Mechanism *self) {
    s32 mdl;
    s32 st;
    s32 idx;
    RoomObj *obj;
    Mechanism *trig;

    obj = D_800EC410_game.roomObjs + self->roomObj;
    mdl = obj->model;
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;

    if (mdl >= 0) {
        D_800B4E24_roomModels[mdl].areaMask = 0;
    }

    idx = self->unkA;
    self->unk6 = 0;

    if (idx >= 0) {
        trig = D_800EC410_game.mechanisms + idx;
        st = trig->state;
        if (st == TOUCHSWITCH_HIT) {
            mdl = obj->model;
            if (mdl >= 0) {
                D_800B4E24_roomModels[mdl].areaMask = 0xFFFF;
            }

            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            self->state = st;
            return 0;
        }
    }

    self->state = APPEARONTRIGGER_WAIT;
    self->unk16 = -1;
    return 0;
}

// Mechanism fields as Mechanism_AppearOnTriggerUpdate_80141B4C uses them:
//   unkA (watchEntry): spawn entry whose state 1 makes the object appear
//   unkE (seStep): value of the room object's unk32 (path step counter on path kinds) at which SE 0x9B plays in state 1
s32 Mechanism_AppearOnTriggerUpdate_80141B4C(Mechanism *self) {
    RoomObj *obj;
    Mechanism *slot;
    int mode;
    int idx;
    int st;
    int mdl;

    obj = &D_800EC410_game.roomObjs[self->roomObj];
    mode = self->state;
    switch (mode) {
    case APPEARONTRIGGER_WAIT:
        idx = self->unkA;
        if (idx >= 0) {
            slot = (Mechanism *)((u8 *)D_800EC410_game.mechanisms + idx * 24);
            st = slot->state;
            if (st == TOUCHSWITCH_HIT) {
                mdl = obj->model;
                if (mdl >= 0) {
                    D_800B4E24_roomModels[mdl].areaMask = 0xFFFF;
                }

                obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
                self->state = st;
            }
        }
        break;
    case APPEARONTRIGGER_SHOWN:
        if (obj->unk32 == self->unkE) {
            // Called through a cast where the bytes need it: calls that pass 1 argument.
            ((void (*)(s32))Sound_PlaySEAt_80087AF8)(0x9B);
        }
        break;
    case 2:
        break;
    }

    return 0;
}

s32 Mechanism_GrowOnStepInit_80141C3C(Mechanism *e) {
    RoomObj *obj;
    int idx;
    unsigned short sizeY;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    sizeY = obj->sizeY;
    idx = obj->model;
    obj->baseY = sizeY;

    if (idx >= 0) {
        D_800B4E24_roomModels[idx].areaMask = 0;
    }

    e->unkE = -1;
    e->state = GROWONSTEP_IDLE;
    e->unk6 = 0;
    e->unk12 = 0;
    e->unk14 = 0;
    e->unk16 = 0;
    return 0;
}

s32 Mechanism_GrowOnStepUpdate_80141CB4(Anim *self) {
    Vec3s scale;
    Game *bank;
    RoomObj *obj;
    s16 id;

    bank = &D_800EC410_game;
    id = self->id;
    obj = &bank->roomObjs[id];

    switch (self->state) {
    case GROWONSTEP_IDLE:
        if (D_800EC2F8_playerFloorObj == id && self->blocked == 0) {
            self->state = GROWONSTEP_GROW;
            self->blocked = 0;

            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
            }

            self->loopSE = Sound_PlayLooped_800879B8(0, 0xB1);
        } else if (D_800EC2F8_playerFloorObj < 0 && self->blocked != 0) {
            self->blocked = 0;
        }
        break;
    case GROWONSTEP_GROW:
        self->growFrame++;
        if (self->growFrames < self->growFrame) {
            self->state = GROWONSTEP_HOLD;
            self->holdTimer = 0;
            self->growFrame = self->growFrames;
        }
        break;
    case GROWONSTEP_HOLD:
        self->holdTimer++;
        if (self->holdFrames < self->holdTimer) {
            self->state = GROWONSTEP_SHRINK;
            self->holdTimer = 0;
            Sound_PlaySE_800878D0(0xB2);
        }
        break;
    case GROWONSTEP_SHRINK:
        self->growFrame--;
        if (self->growFrame < 0) {
            self->state = GROWONSTEP_IDLE;
            self->growFrame = 0;

            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0;
            }

            self->blocked = (D_800EC2F8_playerFloorObj == self->id);
        }
        break;
    }

    obj->sizeY = obj->baseY + (self->growHeight * self->growFrame) / self->growFrames;

    if (D_800EC2A0_player.floorObj == self->id) {
        D_800EC2A0_player.posY += self->prevSizeY - obj->sizeY;
        Camera_MoveCurrent_800476B0(0, (s16)(self->prevSizeY - obj->sizeY), 0);
    }

    self->prevSizeY = obj->sizeY;

    scale.x = scale.z = 0x1000;
    scale.y = (self->growFrame << 12) / self->growFrames;

    if (obj->model >= 0) {
        Matrix_FromScale_800147F0((unsigned short *)&scale, (unsigned short *)D_800B4E24_roomModels[obj->model].rotOrMtx);
    }

    return 0;
}

// Mechanism fields as Mechanism_RunOnTriggerInit_80141FCC, Mechanism_BarrierFlagUpdate_80142424 and Mechanism_ModelOnTriggerInit_801437B4 use them:
//   roomObj: -1 = use the passed object; 0x04 Mechanism.roomObj
//   unk8 (watchEntry): spawn entry whose state 1 (or D_800AFB04_poweredRideFlag) applies the change; spawn entry whose state 1 sets D_800AFB02_barrierFlag; spawn entry whose state 1 starts the object running (flags mode 2)
//   unkA (mode): 0 hide the model (and the object), 1 hidden until triggered then shown, 2 rebind the model from the table
//   unkC (model): index into D_800B4E24_roomModels
//   unkE (mesh): mesh bound to the model (RoomModel_BindFromTable_80015CE8 second argument, an index into Game.modelTable)
s32 Mechanism_RunOnTriggerInit_80141FCC(Mechanism *self) {
    RoomObj *obj;
    Mechanism *e;
    s32 state;

    obj = D_800EC410_game.roomObjs + self->roomObj;
    e = D_800EC410_game.mechanisms + self->unk8;
    state = e->state;
    if (state == TOUCHSWITCH_HIT) {
        self->state = state;
        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
    } else {
        self->state = RUNONTRIGGER_WAIT;
        obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    }

    self->unk6 = 0;
    return 0;
}

// Mechanism fields as Mechanism_RunOnTriggerUpdate_8014205C uses them:
//   unk8 (watchEntry): spawn entry whose state 1 starts the object (event camera, freezeFlags 7)
//   unkC (stopStep): half the room object's unk32 (path step counter on path kinds) at which it stops: flags mode 1, state 2
s32 Mechanism_RunOnTriggerUpdate_8014205C(Mechanism *self) {
    RoomObj *obj;
    Mechanism *e;
    int state;

    obj = &D_800EC410_game.roomObjs[self->roomObj];

    switch (self->state) {
    case RUNONTRIGGER_WAIT:
        e = &D_800EC410_game.mechanisms[self->unk8];
        state = e->state;
        if (state == TOUCHSWITCH_HIT) {
            self->state = state;
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            // Called through a cast where the bytes need it: calls that pass 2 arguments; calls that pass 3 arguments.
            ((void (*)(s32, Mechanism *, s32))EventCam_Start_8004D3BC)(0, self, 1);
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
        }
        break;
    case RUNONTRIGGER_RUN:
        if (obj->unk32 >= self->unkC * 2) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            self->state = RUNONTRIGGER_STOPPED;
        }
        break;
    case RUNONTRIGGER_STOPPED:
        break;
    }

    return 0;
}

s32 Mechanism_ShrinkAwayInit_80142154(Mechanism *e) {
    RoomObj *obj;
    s16 idx;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->unk34 = obj->sizeY;
    e->unk6 = 0;

    if (e->unk14 != 0) {
        idx = obj->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].areaMask = 0;
        }

        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
        e->state = SHRINKAWAY_GONE;
    } else {
        e->state = SHRINKAWAY_WAIT;
    }

    return 0;
}

// Mechanism fields as Mechanism_ShrinkAwayUpdate_801421E4 uses them:
//   unk6 (timer): shrink frame counter
//   unk8 (watchEntry): spawn entry whose state 1 starts the shrink (-1 = none)
//   unkC (shrinkFrames): frames to shrink to nothing
s32 Mechanism_ShrinkAwayUpdate_801421E4(Mechanism *self) {
    SVECTOR scale;
    RoomObj *obj;
    Mechanism *e;

    obj = &D_800EC410_game.roomObjs[self->roomObj];

    switch (self->state) {
    case SHRINKAWAY_WAIT:
        if (self->unk8 >= 0) {
            e = &D_800EC410_game.mechanisms[self->unk8];
            if (e->state == FLOORSWITCH_PRESSED) {
                self->state = SHRINKAWAY_SHRINK;
                self->unk6 = 0;
                Sound_PlaySE_800878D0(SE_SHRINK_AWAY);
                EventCam_Start_8004D3BC(0);
                D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            }
        }
        break;
    case SHRINKAWAY_SHRINK:
        self->unk6++;
        if (self->unk6 >= self->unkC) {
            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0;
            }

            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            self->state = SHRINKAWAY_GONE;
        } else {
            scale.vz = 0x1000;
            scale.vx = 0x1000;
            scale.vy = ((self->unkC - self->unk6) << 12) / self->unkC;
            obj->sizeY = (obj->unk34 * (self->unkC - self->unk6)) / self->unkC;

            if (obj->model >= 0) {
                Matrix_FromScale_800147F0((unsigned short *)&scale, (unsigned short *)D_800B4E24_roomModels[obj->model].rotOrMtx);
            }
        }
        break;
    case SHRINKAWAY_GONE:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_BarrierFlagInit_801423C8 and Mechanism_EventCamOnTriggerInit_80143CB8 use them:
//   unk8 (watchEntry): spawn entry whose state 1 sets D_800AFB02_barrierFlag; spawn entry whose state 1 starts the event camera
s32 Mechanism_BarrierFlagInit_801423C8(Mechanism *self) {
    s32 st;
    Mechanism *e;

    e = (Mechanism *)(PTOI(u32, D_800EC410_game.mechanisms)+ self->unk8 * sizeof(Mechanism));
    st = e->state;
    if (st == TOUCHSWITCH_HIT) {
        self->state = st;
        D_800AFB02_barrierFlag = st;
    } else {
        self->state = BARRIERFLAG_WAIT;
        D_800AFB02_barrierFlag = 0;
    }

    self->unk6 = 0;
    return 0;
}

s32 Mechanism_BarrierFlagUpdate_80142424(Mechanism *self) {
    Mechanism *p = self;
    Mechanism *e;
    s32 st;

    if (p->state == BARRIERFLAG_WAIT) {
        e = D_800EC410_game.mechanisms + p->unk8;
        st = e->state;
        if (st == TOUCHSWITCH_HIT) {
            p->state = st;
            D_800AFB02_barrierFlag = st;
        }
    }

    return 0;
}

s32 Mechanism_FlagZapBarrierInit_8014247C(Mechanism *e) {
    s32 mode;
    RoomObj *obj;

    mode = D_800AFB02_barrierFlag;
    if (mode == 1) {
        e->state = mode;
        obj = &D_800EC410_game.roomObjs[e->roomObj];
        obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    } else {
        e->state = FLAGZAPBARRIER_ON;
        e->unk16 = Sound_PlayLooped_800879B8(1, SE_ZAP_BARRIER);
    }

    e->unk6 = 0;
    return 0;
}

// The barrier position is hard-coded (x -0x1400, z -0x1A00 to -0x1E00). Room 0x54's Mechanism_BarrierFlag turns it off through D_800AFB02_barrierFlag.
s32 Mechanism_FlagZapBarrierUpdate_80142508(Mechanism *self) {
    SVECTOR p0;
    SVECTOR p1;
    SVECTOR rot;
    VECTOR pos;
    CollisionShape *e;
    s32 i;
    s32 d;
    s32 c;
    SVECTOR *pp;
    u16 t;

    if (self->state == FLAGZAPBARRIER_ON) {
        if (D_800AFB02_barrierFlag == 1) {
            RoomObj *e;
            self->state = FLAGZAPBARRIER_OFF;
            e = &D_800EC410_game.roomObjs[self->roomObj];
            e->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            Sound_StopSE_80088144(SE_ZAP_BARRIER, self->unk16);
        } else {
            for (i = 0; i < 8; i++) {
                p1.vx = -0x1400;
                d = ((i + 1) << 10) / 9;
                pp = &p1;
                p0.vx = -0x1400;
                p0.vz = -0x1A00;
                p1.vz = -0x1E00;
                p0.vy = p1.vy = -0x1800 - d;
                c = (u8)D_800EC410_game.frame;
                t = D_800AE9D0_rand1 * 5 + 1;
                D_800AE9D0_rand1 = t;
                Effect_DrawBolt_8006F2D4(&p0, pp, c * (t >> 8));
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                Effect_DrawBolt_8006F2D4(&p0, pp, (u8)D_800EC410_game.frame * (D_800AE9D0_rand1 >> 8));
            }

            rot.vx = -0x1400;
            rot.vy = -0x1A00;
            rot.vz = -0x1C00;
            Sound_SetSEPosVolume_80087C0C(SE_ZAP_BARRIER, self->unk16, 0x1800, &rot);

            if (ABS(D_800EC2C4_playerPosX - -0x1400) < 0x81) {
                if (ABS(D_800EC2CC_playerPosZ - -0x1C00) < 0x201) {
                    if (ABS(D_800EC2C8_playerPosY - -0x1840) < 0x401) {
                        rot.vx = -0x1000;
                        rot.vy = 0;
                        rot.vz = 0;
                        pos.vx = D_800EC2A0_player.posX + 0x40;
                        pos.vy = D_800EC2A0_player.posY;
                        pos.vz = D_800EC2A0_player.posZ;
                        e = Collision_AllocShape_80072280();
                        if (e != 0) {
                            e->dir = rot;
                            e->x = pos.vx;
                            e->y = pos.vy;
                            e->z = pos.vz;
                            e->radius = 0x80;
                            e->attack = 0x401;
                            e->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
                            Collision_Set_80071EA4(6, e, 0);
                        }
                    }
                }
            }
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_PoweredRideInit_8014281C uses them:
//   state: 3 when the watched entry is already 1, else 0
//   unk8 (watchEntry): spawn entry whose state 1 powers the ride and sets D_800AFB04_poweredRideFlag
//   unk10 (hideEntry): spawn entry whose room object is hidden (flag 0x8000, model areaMask 0) at init when already powered
s32 Mechanism_PoweredRideInit_8014281C(Mechanism *self) {
    RoomObj *obj;
    RoomObj *switchObj;
    Mechanism *e;
    s32 state;
    s32 idx;

    obj = &D_800EC410_game.roomObjs[self->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    e = &D_800EC410_game.mechanisms[self->unk8];
    state = e->state;
    if (state == TOUCHSWITCH_HIT) {
        self->state = POWEREDRIDE_READY;
        D_800AFB04_poweredRideFlag = state;
        e = &D_800EC410_game.mechanisms[self->unk10];
        switchObj = &D_800EC410_game.roomObjs[e->roomObj];
        idx = switchObj->model;
        switchObj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

        if (idx >= 0) {
            D_800B4E24_roomModels[idx].areaMask = 0;
        }
    } else {
        self->state = POWEREDRIDE_OFF;
        D_800AFB04_poweredRideFlag = 0;
    }

    self->unk6 = 0;
    return 0;
}

// Mechanism fields as Mechanism_PoweredRideUpdate_80142908 uses them:
//   unk6 (timer): frame counter in states 1, 2 and 4
//   unk8 (watchEntry): spawn entry whose state 1 starts state 1 (event camera 0, target triggered, loop SE 0xC0)
//   unkA (powerFrames): state 1 (loop SE 0xC0) ends, to state 3, once timer passes it: powerFrames + 1 frames
//   unkC (target): spawn entry triggered when powered
//   unkE (runFrames): frames the object runs (flags mode 2) after Spike steps on, then back to mode 1
//   unk16 (loopSE): handle of loop SE 0xC0 (the Mechanism.unk16 slot)
s32 Mechanism_PoweredRideUpdate_80142908(Mechanism *self) {
    RoomObj *obj;
    Mechanism *e;
    s32 state;

    obj = &D_800EC410_game.roomObjs[self->roomObj];

    switch (self->state) {
    case POWEREDRIDE_OFF:
        e = &D_800EC410_game.mechanisms[self->unk8];
        state = e->state;
        if (state == TOUCHSWITCH_HIT) {
            self->state = state;
            self->unk6 = 0;
            D_800AFB04_poweredRideFlag = state;
            EventCam_Start_8004D3BC(0);
            Mechanism_Trigger_8008FD10(self->unkC, self);
            self->unk16 = Sound_PlayLooped_800879B8(0, 0xC0);
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
        }
        break;
    case POWEREDRIDE_POWER_UP:
        self->unk6++;
        if (self->unkA < self->unk6) {
            self->state = POWEREDRIDE_READY;
            self->unk6 = 0;
            Sound_StopSE_80088144(0xC0, self->unk16);
        }
        break;
    case POWEREDRIDE_READY:
        if (D_800EC2F8_playerFloorObj == self->roomObj) {
            self->state = POWEREDRIDE_RIDE;
            self->unk6 = 0;
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            Sound_PlaySE_800878D0(0x9C);
            Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);
            D_800EC410_game.freezeFlags = 0;
        }
        break;
    case 2:
    case POWEREDRIDE_RIDE:
        self->unk6++;
        if (self->unk6 >= self->unkE) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
        }
        break;
    }

    return 0;
}

// D_800AFB04_poweredRideFlag is set by Mechanism_PoweredRide in room 0x52. Story byte 13 == 5 is the same test the room 0x4E/0x4F/0x55 mechanisms use.
// Mechanism fields as Mechanism_ShowByFlagInit_80142ACC uses them:
//   unk8 (mode): 0 hidden unless the flag is 1, 1 hidden when the flag is set, else moved by shiftX when the flag is 1
//   unkA (shiftX): x offset added to the object and its model when the flag is 1 (mode 2+)
s32 Mechanism_ShowByFlagInit_80142ACC(Mechanism *self) {
    s16 flag;
    RoomObj *obj;

    if (D_800EC410_game.room == ROOM_AMUSEF3) {
        flag = D_800AFB04_poweredRideFlag;
    } else {
        flag = Save_ProgressByte_8009648C(13) == SAVE_PROGRESS_DONE;
    }

    obj = &D_800EC410_game.roomObjs[self->roomObj];

    if (self->unk8 == 0) {
        if (flag != 1) {
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0;
            }
        }

        return 0;
    } else if (self->unk8 == 1) {
        if (flag != 0) {
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

            if (obj->model >= 0) {
                D_800B4E24_roomModels[obj->model].areaMask = 0;
            }
        }

        return 0;
    } else if (flag == 1) {
        if (self->unkA != 0) {
            obj->x += self->unkA;
            D_800B4E24_roomModels[obj->model].posX += self->unkA;
        }
    }

    return 0;
}

s32 Mechanism_TriggerOnCountInit_80142C10(Mechanism *self) {
    Mechanism *base;
    s32 off;

    base = D_800EC410_game.mechanisms;
    off = self->unk8 * sizeof(Mechanism);
    if (((Mechanism *)((u8 *)base + off))->unk16 > self->unkA) {
        Mechanism_Trigger_8008FD10(self->unkE, self);
        Mechanism_Trigger_8008FD10(self->unk10, self);
        self->state = TRIGGERONCOUNT_DONE;
    } else {
        self->state = TRIGGERONCOUNT_WAIT;
    }

    return 0;
}

s32 Mechanism_TriggerOnCountUpdate_80142C9C(Mechanism *self) {
    Mechanism *e;
    s16 cam;

    if (self->state != TRIGGERONCOUNT_REACHED) {
        if (self->state < TRIGGERONCOUNT_DONE) {
            if (self->state == TRIGGERONCOUNT_WAIT) {
                e = &D_800EC410_game.mechanisms[self->unk8];
                if (e->unk16 > self->unkA) {
                    if (D_800EC410_game.playerMode == PLAYER_MODE_CAPTURE) {
                        self->state = TRIGGERONCOUNT_REACHED;
                    }
                }
            }
        }
    } else {
        if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
            Mechanism_Trigger_8008FD10(self->unkE, self);
            Mechanism_Trigger_8008FD10(self->unk10, self);
            cam = self->unkC;
            if (cam > 0) {
                EventCam_Start_8004D3BC(cam - 1);
                D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            }

            self->state = TRIGGERONCOUNT_DONE;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_EnableOnCrossXInit_80142D9C uses them:
//   unk8 (watchEntry): spawn entry whose state 1 (or story byte 13 = 5) starts the mechanism finished
//   unkC (enableEntry): spawn entry held in state 3 until Spike passes x 0, then set to state 0; its room object gets flag 0x8000 at init
s32 Mechanism_EnableOnCrossXInit_80142D9C(Mechanism *self) {
    Mechanism *e;
    RoomObj *obj;

    e = &D_800EC410_game.mechanisms[self->unk8];
    if ((e->state == TOUCHSWITCH_HIT) || (Save_ProgressByte_8009648C(0xD) == SAVE_PROGRESS_DONE)) {
        self->state = ENABLEONCROSSX_DONE;
        e = &D_800EC410_game.mechanisms[self->unkC];
        e->state = 0;
    } else {
        self->state = ENABLEONCROSSX_WAIT;
        e = &D_800EC410_game.mechanisms[self->unkC];
        e->state = 3;
    }

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    self->unk6 = -1;
    return 0;
}

// Mechanism fields as Mechanism_EnableOnCrossXUpdate_80142EA0 uses them:
//   unkA (eventCam): event camera number + 1, 0 = none
//   unkC (enableEntry): spawn entry set to state 0 when Spike passes x 0
s32 Mechanism_EnableOnCrossXUpdate_80142EA0(Mechanism *self) {
    s32 cam;
    Mechanism *e;

    if ((self->state == ENABLEONCROSSX_WAIT) && (D_800EC2C4_playerPosX > 0)) {
        cam = self->unkA;
        self->state = ENABLEONCROSSX_DONE;
        self->unk6 = 0;

        if (cam > 0) {
            EventCam_Start_8004D3BC(cam - 1);
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_ZAKO);
        }

        e = D_800EC410_game.mechanisms + self->unkC;
        e->state = 0;
    }

    return 0;
}

s32 Mechanism_StoryStateInit_80142F40(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

    if (Save_ProgressByte_8009648C(0xD) == SAVE_PROGRESS_DONE) {
        e->state = 0;
    } else {
        e->state = 3;
    }

    return 0;
}

// Mechanism fields as Mechanism_StepRideUpdate_80142FB8 uses them:
//   unk6 (timer): frames since Spike stepped on
//   unk8 (runFrames): frames the object runs (flags mode 2), then back to mode 1
s32 Mechanism_StepRideUpdate_80142FB8(Mechanism *self) {
    s16 idx;
    s16 state;
    RoomObj *obj;

    if (Save_ProgressByte_8009648C(3) == SAVE_PROGRESS_DONE) {
        return 0;
    }

    idx = self->roomObj;
    state = self->state;
    obj = &D_800EC410_game.roomObjs[idx];

    switch (state) {
    case STEPRIDE_WAIT:
        if (D_800EC2F8_playerFloorObj == idx) {
            self->state = STEPRIDE_RIDE;
            self->unk6 = 0;
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);
            D_800EC410_game.freezeFlags = 0;
        }

        return 0;
    case STEPRIDE_RIDE:
        self->unk6 = self->unk6 + 1;
        if (self->unk6 >= self->unk8) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
        }

        return 0;
    }

    return 0;
}

// Mechanism fields as Mechanism_ZapBarrierInit_801430B0 uses them:
//   state: 2 when the watched entry is already 1, else 0
//   unk8 (watchEntry): spawn entry whose state 1 turns the barrier off (state 2 at init, fade in Update)
//   unk16 (loopSE): handle of loop SE 0x66 (the Mechanism.unk16 slot)
s32 Mechanism_ZapBarrierInit_801430B0(Mechanism *self) {
    RoomObj *obj;
    Mechanism *e;

    obj = &D_800EC410_game.roomObjs[self->roomObj];
    obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    e = &D_800EC410_game.mechanisms[self->unk8];
    if (e->state == TOUCHSWITCH_HIT) {
        self->state = ZAPBARRIER_OFF;
    } else {
        self->state = ZAPBARRIER_ON;
        self->unk16 = Sound_PlayLooped_800879B8(1, SE_ZAP_BARRIER);
    }

    self->unk6 = 0;
    return 0;
}

// Mechanism fields as Mechanism_ZapBarrierUpdate_80143158 uses them:
//   unk6 (timer): fade frame counter in state 1
//   unk8 (watchEntry): spawn entry whose state 1 starts the fade (event camera 0, loop SE 0x66 stopped)
//   unk16 (loopSE): handle of loop SE 0x66
s32 Mechanism_ZapBarrierUpdate_80143158(Mechanism *p) {
    SVECTOR a;
    SVECTOR b;
    Spawn s;
    RoomObj *sp;
    CollisionShape *e;
    Mechanism *u;
    s32 i;

    sp = &D_800EC410_game.roomObjs[p->roomObj];

    switch (p->state) {
    case ZAPBARRIER_ON:
        u = &D_800EC410_game.mechanisms[p->unk8];
        if (u->state == TOUCHSWITCH_HIT) {
            p->state = ZAPBARRIER_FADE;
            p->unk6 = 0;
            EventCam_Start_8004D3BC(0);
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            Sound_StopSE_80088144(SE_ZAP_BARRIER, p->unk16);
        }

        a.vz = b.vz = sp->z;
        a.vy = b.vy = sp->y - sp->sizeY + 0x80;
        a.vx = sp->x + (sp->sizeX - 0xC0);
        b.vx = sp->x - (sp->sizeX - 0xC0);
        Effect_DrawBolt_8006F2D4(&a, &b, (u8)D_800EC410_game.frame * ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8));
        Effect_DrawBolt_8006F2D4(&a, &b, (u8)D_800EC410_game.frame * ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8));
        s.rot.vx = sp->x;
        s.rot.vy = sp->y - sp->sizeY + 0x80;
        s.rot.vz = sp->z;
        Sound_SetSEPosVolume_80087C0C(SE_ZAP_BARRIER, p->unk16, 0x1800, &s);

        if (((D_800EC2C4_playerPosX - sp->x) < 0 ? -(D_800EC2C4_playerPosX - sp->x) : (D_800EC2C4_playerPosX - sp->x)) <= sp->sizeX &&
            ((D_800EC2CC_playerPosZ - sp->z) < 0 ? -(D_800EC2CC_playerPosZ - sp->z) : (D_800EC2CC_playerPosZ - sp->z)) <= sp->sizeZ) {
            s.rot.vy = 0;
            s.rot.vx = 0;
            s.rot.vz = -0x1000;
            s.x = D_800EC2A0_player.posX;
            s.y = D_800EC2A0_player.posY;
            s.z = D_800EC2A0_player.posZ + 0x40;
            e = Collision_AllocShape_80072280();
            if (e != 0) {
                e->dir = s.rot;
                e->x = s.x;
                e->y = s.y;
                e->z = s.z;
                e->radius = 0x80;
                e->attack = 0x401;
                e->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
                Collision_Set_80071EA4(6, e, 0);
            }
        }
        break;
    case ZAPBARRIER_FADE:
        if (++p->unk6 > 0x48) {
            p->unk6 = 0;
            p->state = ZAPBARRIER_OFF;
            break;
        }

        if (p->unk6 % 9 == 0) {
            Sound_PlaySE_800878D0(0x75);
        }

        // fixed world spot (x 0x800, z -0x600..-0xA00), not this object's position as in state 0
        for (i = 0; i < 8 - p->unk6 / 9; i++) {
            a.vx = b.vx = 0x800;
            a.vz = -0x600;
            b.vz = -0xA00;
            a.vy = b.vy = -0x5A00 - ((i + 1) << 10) / 9;
            Effect_DrawBolt_8006F2D4(&a, &b, (u8)D_800EC410_game.frame * ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8));
            Effect_DrawBolt_8006F2D4(&a, &b, (u8)D_800EC410_game.frame * ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8));
        }
        break;
    case ZAPBARRIER_OFF:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_Room55SwapModelInit_80143600 uses them:
//   unk8 (watchEntry): spawn entry whose state 1 swaps the model
//   unkC (model): index into D_800B4E24_roomModels
//   unkE (mesh): mesh bound to the model (RoomModel_BindFromTable_80015CE8 second argument, an index into Game.modelTable)
s32 Mechanism_Room55SwapModelInit_80143600(Mechanism *self) {
    Mechanism *e;

    e = &D_800EC410_game.mechanisms[self->unk8];
    if (e->state == TOUCHSWITCH_HIT || Save_ProgressByte_8009648C(0xD) == SAVE_PROGRESS_DONE) {
        self->state = ROOM55SWAPMODEL_DONE;
        RoomModel_BindFromTable_80015CE8((*(u8 **)&D_800B4E24_roomModels) + (self->unkC * ROOMMODEL_STRIDE), self->unkE);
    } else {
        self->state = ROOM55SWAPMODEL_WAIT;
    }

    return 0;
}

// Mechanism fields as Mechanism_Room55SwapModelUpdate_8014369C uses them:
//   unk6 (timer): countdown from 300 after the swap: the BGM starts at 90 and SE 0xB9 fades below it
//   unk8 (watchEntry): spawn entry whose state 1 swaps the model
//   unkC (model): index into D_800B4E24_roomModels
//   unkE (mesh): mesh bound to the model (RoomModel_BindFromTable_80015CE8 second argument, an index into Game.modelTable)
//   unk14 (loopSE): handle of loop SE 0xB9
s32 Mechanism_Room55SwapModelUpdate_8014369C(Mechanism *self) {
    Mechanism *e;
    s32 trig;
    s16 timer;
    s16 state;

    state = self->state;
    switch (state) {
    case ROOM55SWAPMODEL_WAIT:
        e = D_800EC410_game.mechanisms + self->unk8;
        trig = e->state;
        if (trig == TOUCHSWITCH_HIT) {
            self->state = trig;
            self->unk6 = 0x12C;
            // Called through a cast where the bytes need it: calls that pass 2 arguments.
            ((void (*)(RoomModel *, s32))RoomModel_BindFromTable_80015CE8)(&D_800B4E24_roomModels[self->unkC], self->unkE);
            self->unk14 = Sound_PlayLooped_800879B8(0, 0xB9);
        }
        break;
    case ROOM55SWAPMODEL_COUNTDOWN:
        timer = self->unk6 - 1;
        self->unk6 = timer;

        if (timer < 0) {
            Sound_StopSE_80088144(0xB9, self->unk14);
            self->state = ROOM55SWAPMODEL_DONE;
        } else if (timer == 0x5A) {
            Sound_StartBGM_80087534();
        } else if (timer < 0x5A) {
            Sound_ScaleSEVolume_80087C7C(0xB9, self->unk14, timer, 0x5A);
        }
        break;
    case ROOM55SWAPMODEL_DONE:
        break;
    }

    return 0;
}

s32 Mechanism_ModelOnTriggerInit_801437B4(Mechanism *self, s32 unused, RoomObj *passedObj) {
    s32 idx;
    s32 mode;
    RoomObj *obj;
    Mechanism *e;

    obj = passedObj;
    idx = self->roomObj;
    if (idx >= 0) {
        obj = D_800EC410_game.roomObjs + idx;
    }

    e = D_800EC410_game.mechanisms + self->unk8;
    if ((e->state == TOUCHSWITCH_HIT) || (D_800AFB04_poweredRideFlag == 1)) {
        mode = self->unkA;
        self->state = MODELONTRIGGER_APPLIED;

        if (mode == 0) {
            D_800B4E24_roomModels[self->unkC].areaMask = 0;

            if (self->roomObj >= 0) {
                obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            }
        } else if (mode == 2) {
            // Called through a cast where the bytes need it: it passes 3 arguments to a function that takes 2; it passes s16 where the function takes s32.
            ((void (*)(RoomModel *, s16, RoomObj *))RoomModel_BindFromTable_80015CE8)(&D_800B4E24_roomModels[self->unkC], self->unkE, obj);
        }
    } else {
        self->state = MODELONTRIGGER_WAIT;

        if (self->unkA == 1) {
            D_800B4E24_roomModels[self->unkC].areaMask = 0;
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_ModelOnTriggerUpdate_801438E8 uses them:
//   roomObj: -1 = use the passed object
//   unk8 (watchEntry): spawn entry whose state 1 (or D_800AFB04_poweredRideFlag) applies the change
//   unkA (mode): 0 hide the model (and the object), 1 hidden until triggered then shown, 2 rebind the model from the table
//   unkC (model): index into D_800B4E24_roomModels
//   unkE (mesh): mesh bound to the model (RoomModel_BindFromTable_80015CE8 second argument, an index into Game.modelTable)
s32 Mechanism_ModelOnTriggerUpdate_801438E8(Mechanism *self, s32 unused, RoomObj *obj) {
    s32 mode;
    Mechanism *e;

    if (self->roomObj >= 0) {
        obj = &D_800EC410_game.roomObjs[self->roomObj];
    }

    if (self->state == MODELONTRIGGER_WAIT) {
        e = &D_800EC410_game.mechanisms[self->unk8];
        if ((e->state == TOUCHSWITCH_HIT) || (D_800AFB04_poweredRideFlag == 1)) {
            mode = self->unkA;
            self->state = MODELONTRIGGER_APPLIED;

            if (mode == 0) {
                D_800B4E24_roomModels[self->unkC].areaMask = 0;

                if (self->roomObj >= 0) {
                    obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
                }
            } else if (mode == 2) {
                // Called through a cast where the bytes need it: calls that pass 2 arguments.
                ((void (*)(RoomModel *, s16))RoomModel_BindFromTable_80015CE8)(&D_800B4E24_roomModels[self->unkC], self->unkE);
            } else {
                D_800B4E24_roomModels[self->unkC].areaMask = 0xFFFF;
            }
        }
    }

    return 0;
}

s32 Mechanism_AmbientSEInit_80143A1C(AmbientSEInitActor *self) {
    Mechanism *p;

    if ((D_800EC410_game.room != ROOM_AMUSEF1) ||
        (self->loopSE91 = -1,
         p = (Mechanism *)((u8 *)D_800EC410_game.mechanisms + self->watchEntry * sizeof(Mechanism)),
         p->state != SHRINKAWAY_WAIT)) {
        self->loopSE91 = Sound_PlayLooped_800879B8(1, 0x91);
    }

    if (Save_ProgressByte_8009648C(0xD) == SAVE_PROGRESS_DONE) {
        if (Sound_GetStartedBGMSeq_800864F0() < 0) {
            Sound_StartBGM_80087534();
        }
    } else {
        self->loopSEB7 = Sound_PlayLooped_800879B8(1, 0xB7);
        self->loopSEB8 = Sound_PlayLooped_800879B8(1, 0xB8);
    }

    return 0;
}

s32 Mechanism_AmbientSEUpdate_80143AEC(AmbientSEUpdateObj *self) {
    s16 pos[3];
    Mechanism *p;

    if (D_800EC410_game.room == ROOM_AMUSEF1) {
        p = (Mechanism *)(PTOI(s32, D_800EC410_game.mechanisms)+ self->watchEntry * sizeof(Mechanism));
        if (p->state != SHRINKAWAY_WAIT) {
            if (self->loopSE91 < 0) {
                self->loopSE91 = Sound_PlayLooped_800879B8(1, 0x91);
            } else {
                pos[1] = -0x140;
                pos[0] = 0;
                pos[2] = 0xE00;
                Sound_SetSEPosVolume_80087C0C(0x91, self->loopSE91, 0x1800, pos);
            }
        }
    } else {
        pos[1] = -0x2048;
        pos[0] = 0;
        pos[2] = -0x2600;
        Sound_SetSEPosVolume_80087C0C(0x91, self->loopSE91, 0x1800, pos);
    }

    if (Save_ProgressByte_8009648C(0xD) != SAVE_PROGRESS_DONE) {
        Snd_SetSEVolScale_800A3650(self->loopSEB7, 0x1000, 0x1000);
        Snd_SetSEVolScale_800A3650(self->loopSEB8, 0x1000, 0x1000);
    }

    return 0;
}

// Its update is main's RiseOnActor_Update_8008F19C. Started risen it takes RiseOnActor_Init_8008F040's risen start
// (box and model up by sizeY), so its 1 is that update's DOOR_WAIT_MOVED (from the code); unkA 4 starts it in 4.
s32 Mechanism_RiseOnActorAltInit_80143BE4(Mechanism *e) {
    RoomObj *obj;
    int state;
    int idx;
    int idx2;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;
    state = e->unkA;
    if (state == 4) {
        e->state = state;
        e->unk6 = 0;
    } else {
        e->state = DOOR_WAIT_MOVED;
        e->unk6 = obj->sizeY;
        idx = obj->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].posY -= obj->sizeY;
        }

        idx2 = obj->model;
        obj->y -= obj->sizeY;

        if (idx2 >= 0) {
            D_800B4E24_roomModels[idx2].areaMask = 0;
        }
    }

    return 0;
}

s32 Mechanism_EventCamOnTriggerInit_80143CB8(Mechanism *self) {
    Mechanism *e;
    s32 state;

    e = D_800EC410_game.mechanisms + self->unk8;
    state = e->state;
    if (state == TOUCHSWITCH_HIT) {
        self->state = state;
    } else {
        self->state = EVENTCAMONTRIGGER_WAIT;
    }

    return 0;
}

// Mechanism fields as Mechanism_EventCamOnTriggerUpdate_80143D08 uses them:
//   unk8 (watchEntry): spawn entry whose state 1 starts event camera 0
s32 Mechanism_EventCamOnTriggerUpdate_80143D08(Mechanism *self) {
    Mechanism *e;

    if (self->state == EVENTCAMONTRIGGER_WAIT) {
        e = D_800EC410_game.mechanisms;
        e += self->unk8;
        if (e->state == TOUCHSWITCH_HIT) {
            self->state = EVENTCAMONTRIGGER_STARTED;
            // Called through a cast where the bytes need it: calls that pass 2 arguments; calls that pass 3 arguments.
            ((void (*)(s32, Mechanism *))EventCam_Start_8004D3BC)(0, self);
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
        }
    }

    return 0;
}

// Room 0x55's last table entry lies at 0x80144574, the last words of the overlay file.
// Mechanism fields as Mechanism_StateFromArgInit_80143D80 uses them:
//   unk8 (startState): the state the entry starts in
s32 Mechanism_StateFromArgInit_80143D80(Mechanism *self) {
    self->unk6 = 0;
    self->state = self->unk8;
    return 0;
}

// Mechanism fields as Mechanism_FinishOnTriggerUpdate_80143D94 uses them:
//   unkC (watchEntry): spawn entry whose state 1 moves this one to state 5
s32 Mechanism_FinishOnTriggerUpdate_80143D94(Mechanism *self) {
    Mechanism *actor = self;
    Mechanism *e;

    if (actor->state == FINISHONTRIGGER_WAIT) {
        e = D_800EC410_game.mechanisms + actor->unkC;
        if (e->state == TOUCHSWITCH_HIT) {
            actor->state = FINISHONTRIGGER_DONE;
        }
    }

    return 0;
}

s32 Mechanism_TriggerLiftInit_80143DE8(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    e->state = TRIGGERLIFT_IDLE;
    e->unk6 = 0;
    e->unk10 = obj->x;
    e->unk12 = obj->y;
    e->unk14 = obj->z;
    e->unk16 = -1;
    obj->baseY = obj->y;
    return 0;
}

// The loop is started as SE 0xC1 but stopped as SE 0xBF.
s32 Mechanism_TriggerLiftUpdate_80143E54(Mechanism *e) {
    RoomObj *obj;
    s16 mode;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    mode = e->state;
    switch (mode) {
    case TRIGGERLIFT_IDLE:
        break;
    case TRIGGERLIFT_RAISE:
        obj->y -= e->unkC;
        if (obj->y < obj->baseY + e->unkA) {
            obj->y = obj->baseY + e->unkA;

            if (e->unk16 >= 0) {
                Sound_PlaySEAt_80087AF8(0xC1, (Vec3u *)obj);
                Sound_StopSE_80088144(0xBF, e->unk16);
                e->unk16 = -1;
            }
        } else if (e->unk16 < 0) {
            e->unk16 = Sound_PlayLooped_800879B8(0, 0xC1);
        }

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].posY = obj->y;
        }

        if (e->unk8 >= 0) {
            Mechanism_CarryLinked_80094C4C(e->unk8, (Vec3s *)obj, (Vec3s *)&e->unk10);
        }
        break;
    case TRIGGERLIFT_LOWER:
        obj->y += e->unkE;
        if (obj->baseY < obj->y) {
            obj->y = obj->baseY;

            if (e->unk16 >= 0) {
                Sound_PlaySEAt_80087AF8(0xC1, (Vec3u *)obj);
                Sound_StopSE_80088144(0xBF, e->unk16);
                e->unk16 = -1;
            }
        } else if (e->unk16 < 0) {
            e->unk16 = Sound_PlayLooped_800879B8(0, 0xC1);
        }

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].posY = obj->y;
        }

        if (e->unk8 >= 0) {
            Mechanism_CarryLinked_80094C4C(e->unk8, (Vec3s *)obj, (Vec3s *)&e->unk10);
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

// Room 0x4E (D_800AF948_mechanismTables).
MechanismHandler D_80144280[] = {
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { Mechanism_ShrinkAwayInit_80142154, Mechanism_ShrinkAwayUpdate_801421E4, 0 },
    { (s32 (*)(Mechanism *))Mechanism_AmbientSEInit_80143A1C, (s32 (*)(Mechanism *))Mechanism_AmbientSEUpdate_80143AEC, 0 },
    { 0 },
};

// Room 0x4F (D_800AF948_mechanismTables).
MechanismHandler D_801442B0[] = {
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, StepPlatform_Update_800944C0, 0 },
    { CaughtTrigger_Init_80090E4C, CaughtTrigger_Update_80090E74, 0 },
    { Mechanism_TriggerOnCountInit_80142C10, Mechanism_TriggerOnCountUpdate_80142C9C, 0 },
    { Mechanism_ShowByFlagInit_80142ACC, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_80090F98, 0 },
    { CountDisplay_Update_80092F54, CountDisplay_Update_80092F54, 0 },
    { Mechanism_StoryStateInit_80142F40, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_80090F98, 0 },
    { (s32 (*)(Mechanism *))Mechanism_AmbientSEInit_80143A1C, (s32 (*)(Mechanism *))Mechanism_AmbientSEUpdate_80143AEC, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x50 (D_800AF948_mechanismTables).
MechanismHandler D_80144328[] = {
    { RiseOnActor_Init_8008F040, RiseOnActor_Update_8008F19C, 0 },
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { Mechanism_AllOnTriggerInit_80140AA0, Mechanism_AllOnTriggerUpdate_80140AF0, 0 },
    { SwingDoor_Init_8008E6A0, SwingDoor_Update_8008E9EC, 0 },
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_80090F98, 0 },
    { Mechanism_GrowOnStepInit_80141C3C, (s32 (*)(Mechanism *))Mechanism_GrowOnStepUpdate_80141CB4, 0 },
    { Mechanism_FlagZapBarrierInit_8014247C, Mechanism_FlagZapBarrierUpdate_80142508, 0 },
    { Mechanism_ShowByFlagInit_80142ACC, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_80090F98, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, Mechanism_StepRideUpdate_80142FB8, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { Mechanism_EventCamOnTriggerInit_80143CB8, Mechanism_EventCamOnTriggerUpdate_80143D08, 0 },
    { 0 },
};

// Room 0x52 (D_800AF948_mechanismTables).
MechanismHandler D_801443C4[] = {
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, Mechanism_RiddenLinkRunUpdate_8009476C, 0 },
    { Mechanism_TriggerLiftInit_80143DE8, Mechanism_TriggerLiftUpdate_80143E54, 0 },
    { Mechanism_HideIfUnk8ZeroInit_80091768, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_800917DC, 0 },
    { FloorSwitch_Init_80090684, FloorSwitch_Update_80090740, 0 },
    { (s32 (*)(Mechanism *))Mechanism_TouchTurnerInit_80090A88, (s32 (*)(Mechanism *))Mechanism_TouchTurnerUpdate_80090ADC, 0 },
    { GrowBox_Init_80091950, GrowBox_Update_800919DC, 0 },
    { (s32 (*)(Mechanism *))Mechanism_CountSlideZInit_80140C00, Mechanism_CountSlideZUpdate_80140CB4, 0 },
    { Mechanism_DriftPlatformInit_80140E1C, Mechanism_DriftPlatformUpdate_80140F24, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { Mechanism_AppearOnTriggerInit_80141A6C, Mechanism_AppearOnTriggerUpdate_80141B4C, 0 },
    { Bouncer_Init_800939FC, Bouncer_Update_80093A6C, 0 },
    { Mechanism_RiseOnActorAltInit_80143BE4, RiseOnActor_Update_8008F19C, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { Mechanism_PoweredRideInit_8014281C, Mechanism_PoweredRideUpdate_80142908, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_80090F98, 0 },
    { (s32 (*)(Mechanism *))Mechanism_ModelOnTriggerInit_801437B4, (s32 (*)(Mechanism *))Mechanism_ModelOnTriggerUpdate_801438E8, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DebrisInit_8013D000, (s32 (*)(Mechanism *))Mechanism_DebrisUpdate_8013D218, 0 },
    { 0 },
};

// Room 0x54 (D_800AF948_mechanismTables).
MechanismHandler D_8014449C[] = {
    { (s32 (*)(Mechanism *))Mechanism_TouchTurnerInit_80090A88, (s32 (*)(Mechanism *))Mechanism_TouchTurnerUpdate_80090ADC, 0 },
    { Mechanism_CountStretchInit_8014143C, Mechanism_CountStretchUpdate_8014153C, 0 },
    { Bouncer_Init_800939FC, Bouncer_Update_80093A6C, 0 },
    { PushBox_Init_80093820, PushBox_Update_80093868, 0 },
    { ReflectWall_Init_80093F54, ReflectWall_Update_80093FE4, 0 },
    { Breakable_Init_80091438, (s32 (*)(Mechanism *))Breakable_Update_800914CC, 0 },
    { TouchSwitch_Init_80090450, TouchSwitch_Update_800905E0, 0 },
    { Mechanism_BarrierFlagInit_801423C8, Mechanism_BarrierFlagUpdate_80142424, 0 },
    { Mechanism_ZapBarrierInit_801430B0, Mechanism_ZapBarrierUpdate_80143158, 0 },
    { 0 },
};
