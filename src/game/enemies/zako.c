// zako.c: the minor enemies ("ZAKO") as a population: the room's .ZED spawn entries, the 16 enemy slots
// (spawn, init, update, draw, model and bone points), spawn points, the per-room kill mask, hits and
// knockback, and the queries the monkeys and mechanisms make by spawn entry, 0x800505A0-0x80052D8C,
// Zako_IsNotPlacedType .. Zako_GetHomeBySpawn in address order. One of the developers' original files,
// under their own name: its error text reads "zako.c: sight_idx overflow". Recovered from the link layout:
// nop padding closes the text on both sides (1 word after Collision_OverlapsHeight, 1 before
// ZakoAI_Type03_0E_49_WalkHome at 0x80052D90); its rodata starts with that string on a padded 16-byte
// boundary (D_800A5040_strZakoSightOverflow, 8 bytes after ground.c's last table), its data
// (D_800AF3E0_zakoDropTables ..) starts on a padded 16-byte boundary, and its small data
// (D_800B4E10_offscreenFarZ) and bss (D_800B8DC0_zakoRoomKills) are its own.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Model_EmitPrims_800180D8
#define DECLARES_RotTransPers
#define DECLARES_VectorNormalSS
#define DECLARES_D_800F47F0_poseMats
#include "ctx.h"
#include "game.h"
#include "zako.h"
#include "roomgrid.h"
#include "player.h"
#ifdef APE_NATIVE
#include <stdio.h>
#include "ws_cull.h"
#endif
#include "roomobj.h"
#include "collision.h"
#include "roommodel.h"
#include "hud.h"
#include "matrix.h"
#include "effect.h"
#include "gadget.h"
#include "libgte.h"
#include "card.h"

// Declared as taking ot and verts as s32 * and p as PrimHead * (the definition takes void *, union ModelPrims and
// void *): the shipped code in this file needs it.
void Model_EmitPrims_800180D8(s32 *ot, PrimHead *p, s32 *verts);

// Declared as returning void and taking v0 as s32 * and v1 as s32 * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalSS(s32 *, s32 *);

#define ABSDIFF(a, b) (((a) - (b)) < 0 ? ((b) - (a)) : ((a) - (b)))

// A spawn entry (ZakoSpawn) as the type lookups read it: the model and animation data of its type.
typedef struct {
    u8 pad0[0x18];
    s32 modelOfs;                       // 0x18 .ZED offset of this type's model data
    s32 animOfs;                        // 0x1C .ZED offset of this type's animation block (u16 count, a second u16, then count {start, end} pairs)
} ZakoTypeData;

// RotTransPers' screen position and depth.
typedef struct {
    u16 x;
    u16 y;
    s32 a;
} ScreenPos;

// An attach point (D_800E78C0_zakoAttachPoints record, Zako.attach0/attach1): a bone point refreshed each frame.
typedef struct AttachPoint {
    s16 x;                              // the bone point (Zako_GetBonePoint_80051640)
    s16 y;
    s16 z;
    s16 unk6;
    s16 bone;                           // 0x08 bone index
    s16 vertex;                         // 0x0A vertex of the bone, -1 = its origin
} AttachPoint;

// A pose matrix (D_800F47F0_poseMats[bone]) with the translation read as halfwords.
typedef struct {
    s8 pad0[0x14];
    s16 tx;                             // MATRIX.t translation (low half)
    s16 unk16;
    s16 ty;                             // MATRIX.t translation (low half)
    s16 unk1A;
    s16 tz;                             // MATRIX.t translation (low half)
    s16 unk1E;
} PoseMatrix;

typedef struct Scratch {
    #ifdef APE_NATIVE
    u32 colours[240];                   // lit colours (scratchpad (uintptr_t)psx_scratchpad)
    #else
    u32 colours[240];                   // lit colours (scratchpad 0x1F800000)
    #endif
    s16 fogScale;                       // depth-cue scale (from D_800EC060_roomGrid.fogScale)
    s16 fogStart;                       // depth-cue start (from D_800EC060_roomGrid.fogStart)
    s16 clutOffset;                     // added to each textured prim's clut (0 here)
    s16 unk3C6;
    u8 pad3C8[0x2C];
    u8 emitFlags;                       // model emitters' flags byte (2 here)
} Scratch;

// A knockback kind: D_800AF410_knockbackTable[CollisionShape.flags & 0xFF].
typedef struct {
    u8 speed;                           // launch speed (kbMode 4)
    s8 angle;                           // launch angle in degrees (kbMode 4): (angle << 12) / 360 feeds rsin/rcos for velY/velZ in Zako_StartKnockback_800522C8
    s8 gravity;                         // added to velY every frame of the airborne knockback (debug kbMode 1 adds zakoCtl value3 instead)
    u8 unk3;
} KnockbackKind;

extern void func_8013F660(Zako *);

// Declared as returning s32 and taking sxy as ScreenPos *, p as s32 * and flag as s32 * (Sony's declaration in
// libgte.h: s32 RotTransPers(SVECTOR *v0, s32 *sxy, s32 *p, s32 *flag)): the shipped code in this file needs it.
extern s32 RotTransPers(SVECTOR *, ScreenPos *, s32 *, s32 *);

void Zako_Spawn_800508D8(Zako *z, ZakoSpawn *spawn, s32 spawnIdx);
void Zako_InitSlot_80050D24(Zako *z, s32 type);
Zako *Zako_FindFreeSlot_80050CD0(void);
void Zako_UpdateAll_800511C4(void);
void Zako_DrawAll_80051554(void);
void Zako_EndKnockback_80052900(Zako *z);
s16 Zako_UpdateKnockback_80052A44(Zako *obj);
void Zako_UpdateAttackLatch_80052BE8(Zako *z);
void Zako_UpdateHidden_80051A48(Zako *z);
void Zako_Draw_80051C20(Zako *z);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s8 D_800E7870_zakoSpawnSlots[32];
s16 D_800B4E10_offscreenFarZ = 0;
s16 D_800B4E12_offscreenFarZWide = 0;
u32 D_800B8DC0_zakoRoomKills[8];
char D_800A5040_strZakoSightOverflow[] = "zako.c: sight_idx overflow\n";
extern s8 D_800E78AE_zakoSize;
#ifdef APE_NATIVE
#define D_800E7894_zakoSpawnPoints (D_800E7890_zakoCtl.spawns)
#else
extern ZakoSpawn *D_800E7894_zakoSpawnPoints;
#endif
s8 D_800AF3E0_zakoDropTables[][4] = {
    { 0, -1, -1, -1 }, { 0, 3, -1, -1 }, { 0, 0, 1, -1 }, { 6, 6, 6, -1 }, { 7, 7, 7, -1 }, { 0, 6, -1, -1 },
    { 2, 3, 3, 3 }, { 3, 3, 3, -1 }, { 0, 7, -1, -1 }, { 7, 3, -1, -1 }, { 0, 0, 0, -1 }, { 2, -1, -1, -1 },
};
extern s8 D_800E78AF_zakoWeight;
KnockbackKind D_800AF410_knockbackTable[] = {
    { 1, 1, 7, 0 }, { 70, 50, 15, 0 }, { 90, 48, 15, 0 }, { 70, 80, 12, 0 }, { 90, 80, 12, 0 }, { 0 }, { 0 },
    { 0 },
};
extern s8 D_800E78A8_zakoLife;
#ifdef APE_NATIVE
void Zako_GeneratorNone_800576A0(void);
void Zako_Generator1_8005795C(void);
void Zako_Generator2_80057A48(void);
void Zako_Generator3_80057CD0(void);
void Zako_Generator4_80057C14(void);
void (*D_800AF654_zakoGenHandlers[])(void) = {
    Zako_GeneratorNone_800576A0,
    Zako_Generator1_8005795C,
    Zako_Generator2_80057A48,
    Zako_Generator3_80057CD0,
    Zako_Generator4_80057C14,
};
#else
extern void (*D_800AF654_zakoGenHandlers[])(void);
#endif
extern void (*D_800AF430_zakoHandlers[])(Zako *);

// Data other files use too (declared in their headers), defined in the file that owns it.
Zako D_800E6A20_zako[16];
ZakoGen D_800E7860_zakoGen;
ZakoCtl D_800E7890_zakoCtl;

// Declared as `PoseMatrix D_800F47F0_poseMats[]` (roommodel.h declares `MATRIX D_800F47F0_poseMats[]`): the shipped
// code in this file needs it.
extern PoseMatrix D_800F47F0_poseMats[32];

s32 Zako_IsNotPlacedType_800505A0(s32 type) {
    if (type == 0x61 || type == 0x63 || type == 0x6D || type == 0x6E || type == 0x84 ||
        (u32)(type - 0x72) < 0x44) {
        return 1;
    }

    return 0;
}

void Zako_InitRoom_800505E8(void) {
    s32 v;
    s32 w;
    s32 i;
    ZedHeader *hdr;
    ZakoSpawn *e;
    Zako *o;
    Zako *o2;
    u32 bits;
    s32 idx;

    v = D_800EC060_roomGrid.fogStart;
    if (v > 0x555) {
        v = 0x555;
    }

    D_800B4E10_offscreenFarZ = v;
    w = D_800EC060_roomGrid.fogStart + 0x177;
    if (w > 0xAAA) {
        w = 0xAAA;
    }

    D_800B4E12_offscreenFarZWide = w;
    D_800E7890_zakoCtl.mask = 0;
    D_800E7890_zakoCtl.weight = 0;
    D_800E7890_zakoCtl.life = 1;
    D_800E7890_zakoCtl.genTrigger = 0;
    D_800E7890_zakoCtl.unk13 = 0;
    D_800E7890_zakoCtl.spawnCount = 0;
    D_800E7890_zakoCtl.pathCount = 0;
    D_800E7890_zakoCtl.count = 0;
    D_800E7890_zakoCtl.attachCount = 0;
    D_800E7860_zakoGen.mode = ZAKO_GEN_NONE;
    D_800E7860_zakoGen.live = 0;
    D_800E7860_zakoGen.burstLeft = 0;
    D_800E7860_zakoGen.altPlaceBurstLeft = 0;
    D_800E7860_zakoGen.timer = 0;
    Zako_ClearFrameHooks_80057578();

    for (i = 0; i < 16; i++) {
        D_800E6A20_zako[i].slot = i;
        D_800E6A20_zako[i].flags.w &= ~ZAKO_FLAG_ACTIVE;
        D_800E7870_zakoSpawnSlots[i] = -1;
    }

    Zako_InitDebugMenu_8005880C();
    hdr = (ZedHeader *)D_800EC410_game.zakoData;
    if (hdr->magic != 0x44455A2E) {
        return;
    }

    e = (ZakoSpawn *)((u8 *)hdr + hdr->spawnsOfs);
    D_800E7890_zakoCtl.spawnCount = hdr->spawnCount;
    D_800E7890_zakoCtl.pathCount = hdr->pathCount;
    D_800E7890_zakoCtl.file = hdr;
    D_800E7890_zakoCtl.spawns = e;
    D_800E7890_zakoCtl.paths = (u8 *)hdr + hdr->pathsOfs;
    *(u8 *)hdr = 0x78;
    o2 = D_800E6A20_zako;

    for (i = 0; i < D_800E7890_zakoCtl.spawnCount; i++) {
        if (e[i].type < 0xB7 && Zako_IsNotPlacedType_800505A0(e[i].type) == 0) {
            Zako_Spawn_800508D8(o2, &e[i], i);
            o2++;
            D_800E7890_zakoCtl.count++;
        }
    }

    if (D_800EC410_game.transitionReq.b == 0xD) {
        Zako_ClearRoomKills_800509C4();
        return;
    }

    o = D_800E6A20_zako;
    idx = D_800EC410_game.room - Stage_FirstRoom_8009772C(D_800EC410_game.stage);
    if (idx >= 8) {
        printf(D_800A5040_strZakoSightOverflow);
        idx = 0;
    }

    bits = D_800B8DC0_zakoRoomKills[idx];

    for (i = 0; i < D_800E7890_zakoCtl.count; i++, o++) {
        if ((bits & 1) && ((o->flags.w >> 4) & 1) && o->type != 0x4C) {
            Zako_Kill_80051EB8(o, 0);
        }

        bits >>= 1;
    }
}

void Zako_Spawn_800508D8(Zako *z, ZakoSpawn *spawn, s32 spawnIdx) {
    z->type = spawn->type;
    z->posX = spawn->x;
    z->posY = spawn->y;
    z->posZ = spawn->z;
    z->searchRadius = spawn->searchRadius;
    z->areaRadius = spawn->areaRadius;
    z->roomObj = spawn->roomObj;
    z->pathLen = 0;
    z->flags.w &= ~ZAKO_FLAG_INIT;

    if (spawn->path != 0xFFFF) {
        Zako_SetPath_800583DC(z, spawn->path);
    }

    Zako_InitSlot_80050D24(z, z->type);
    D_800E7870_zakoSpawnSlots[spawnIdx] = z->slot;
    Zako_InitGenerator_80057FF0(z, z->type, z->slot);
    spawn->spawned = 1;
    z->spawner = spawnIdx;
}

void Zako_ClearRoomKills_800509C4(void) {
    u32 *p;
    s32 i;

    i = 7;
    p = D_800B8DC0_zakoRoomKills;
    p = p + 7;
    do {
        *p = 0;
        i -= 1;
        p--;
    } while (i >= 0);
}

void Zako_SaveRoomKills_800509EC(void) {
    s32 mask;
    ZakoSpawn *entries;
    s32 i;
    s32 roomIdx;
    s32 tmp;

    entries = D_800E7890_zakoCtl.spawns;

    if (D_800EC410_game.stage == STAGE_TRAINING) {
        D_800EC410_game.zakoKills = 0;
        return;
    }

    if (D_800E7890_zakoCtl.spawnCount != 0) {
        roomIdx = D_800EC410_game.room - Stage_FirstRoom_8009772C(D_800EC410_game.stage);
        if (roomIdx >= 8) {
            printf(D_800A5040_strZakoSightOverflow);
            roomIdx = 0;
        }

        mask = 0;

        if (D_800E7890_zakoCtl.spawnCount > 0) {
            for (i = D_800E7890_zakoCtl.spawnCount - 1; i >= 0; i--) {
                if (Zako_IsNotPlacedType_800505A0(entries[i].type) == 0) {
                    tmp = mask * 2;
                    mask = tmp;

                    if (entries[i].spawned == 0) {
                        mask = tmp | 1;
                    }
                }
            }
        }

        Zako_UnmarkParentKills_80054A28(&mask);
        D_800B8DC0_zakoRoomKills[roomIdx] = mask;
    }
}

// empty function; called from Room_RestoreStateOnEnter_800973C0
void Room_EmptyStub_80050B1C(void) {
}

// Enemy spawn points (list in D_800E7890_zakoCtl+4): each has a remaining count
// (+0x10) and radius (+0x12); when it has no live zako (+0x16), the player is beyond that radius in x/z and a slot is free it spawns
// (Zako_Spawn_800508D8) and uses one up.
void Zako_RunSpawners_80050B24(void) {
    ZakoSpawn *e;
    s32 i;
    s16 x;
    s16 z;
    s32 dx;
    s32 dz;
    Zako *r;

    e = D_800E7890_zakoCtl.spawns;
    x = D_800EC2A0_player.posX;
    z = D_800EC2A0_player.posZ;

    for (i = 0; i < D_800E7890_zakoCtl.spawnCount; i++) {
        if (e[i].spawned == 0 && e[i].spawnCount != 0) {
            dx = e[i].x - x;
            dz = e[i].z - z;
            if (e[i].spawnRadius * e[i].spawnRadius < dx * dx + dz * dz) {
                r = Zako_FindFreeSlot_80050CD0();
                if (r != 0) {
                    e[i].spawned = 1;
                    e[i].spawnCount--;
                    Zako_Spawn_800508D8(r, &e[i], i);
                }
            }
        }
    }
}

// Driver for the minor enemies ("ZAKO" in the developer menu), called
// by Game_InGame on every non-exit frame (transitionReq != 6). Always runs the enemy shots (EnemyShots_UpdateAndDraw_80059B28); the rest is
// skipped while D_800E78A4_zakoMask (the menu's "Mask") is set: update (Zako_UpdateAll,
// unless Game.freezeFlags bit 2), draw (Zako_DrawAll) and spawn points (Zako_RunSpawners).
void Zako_Update_80050C54(void) {
    EnemyShots_UpdateAndDraw_80059B28();

    if (D_800E78A4_zakoMask == 0) {
        if (!(D_800EC410_game.freezeFlags & FREEZE_ZAKO)) {
            Zako_UpdateAll_800511C4();
        }

        EmptyStub_8005E030(1, 0x10A0F0);
        Zako_DrawAll_80051554();
        Zako_RunSpawners_80050B24();
    }
}

Zako *Zako_FindFreeSlot_80050CD0(void) {
    s32 i;

    for (i = 0; i < D_800E78A0_zakoCount; i++) {
        if (((D_800E6A20_zako[i].flags.w >> 4) & 1) == 0) {
            return &D_800E6A20_zako[i];
        }
    }

    return 0;
}

// Initialises a freshly spawned zako slot (called by Zako_Spawn_800508D8): home position, model,
// per-type flags, collider, then resets the AI state. The reset statements' order pins the
// scheduler and register allocation; keep it as is.
void Zako_InitSlot_80050D24(Zako *z, s32 type) {
    u8 t;
    s16 k;

    z->velZ = 0;
    z->velY = 0;
    z->velX = 0;
    z->turnLeft = 0;
    z->homeX = z->posX;
    z->homeZ = z->posZ;
    z->homeY = z->posY;
    Zako_SetAnimSet_80052154(z, type);
    Zako_SetTypeModel_80052058(z, type);
    z->dir.pad = 3;
    t = z->type;
    if (t != 0xAD && t != 0x18 && t != 0x30 && t != 0x3B && t != 0x70 && t != 0x8E && t != 0x69 &&
        t != 0x3D && t != 0x23 && t != 0x2E && t != 0x45 && t != 0x50 && t != 0x57 && t != 0xC &&
        t != 0x1A && t != 0x1B && t != 0x4F && t != 0x39 && t != 0x40) {
        z->flags.w |= ZAKO_FLAG_ACTIVE;
    } else {
        z->flags.w &= ~ZAKO_FLAG_ACTIVE;
    }

    t = z->type;
    if (t != 0x30 && t != 0x18 && t != 0x3B && t != 0x12 && t != 0x17 && t != 0x3A && t != 0x32 &&
        t != 0x33 && t != 0x24 && t != 0x70 && t != 0x2C && t != 0x71 && t != 0x3D && t != 0x2E &&
        t != 0x45 && t != 0x29 && t != 0x15 && t != 0 && t != 0x55 && t != 0x57 && t != 0x40 &&
        t != 0x62 && t != 0x35 && t != 0x64 && t != 0x65 && t != 0x51 && t != 0x1B) {
        z->flags.w |= ZAKO_FLAG_HAS_COLL;
    } else {
        z->flags.w &= ~ZAKO_FLAG_HAS_COLL;
    }

    t = z->type;
    if (t != 0x37 && t != 0x44 && t != 0x54 && t != 0x3D && t != 0x20 && t != 7 && t != 0x22 && t != 0x56 && t != 0x19 && (t < 0x59 || t > 0x5E)) {
        z->flags.w |= ZAKO_FLAG_LOCK_ON;
    } else {
        z->flags.w &= ~ZAKO_FLAG_LOCK_ON;
    }

    if ((z->flags.w & (ZAKO_FLAG_ACTIVE | ZAKO_FLAG_HAS_COLL)) == (ZAKO_FLAG_ACTIVE | ZAKO_FLAG_HAS_COLL)) {
        t = z->type;
        if (t == 1 || t == 4 || t == 9 || t == 0x3F) {
            k = 5;
        } else {
            k = 4;
        }

        Collision_Set_80071EA4(k, (CollisionShape *)&z->posX, (CollisionOwner *)z);

        if ((z->flags.w >> 27) & 1) {
            Target_Add_8007CDE8(z->rootTrans);
        }
    }

    z->flags.w &= ~ZAKO_FLAG_ATTACK_LATCH;
    z->dir.vx = 0x1000;
    z->flags.w &= ~ZAKO_FLAG_ORBIT_REV;
    z->dir.vy = 0;
    z->attack = 1;
    z->dir.vz = 0x1000;
    z->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_KNOCK_SLIDE | 3;
    z->kbMode = ZAKO_KB_NONE;
    z->kbIndex = 0;
    z->radius = 0x30;
    z->shadowSize = 0x30;
    z->kbForce = 0;
    z->flags.w &= ~ZAKO_FLAG_PATH_BACK;
    z->height = 0x80;
    z->state = 1;
    z->countdown = 0;
    z->flags.w &= ~ZAKO_FLAG_ROT_MODE;
    z->turnSpeed = 0x16;
    z->life = 2;
    z->size = 0xA;
    z->unk8F = 0;
    z->flags.w &= ~ZAKO_FLAG_KB_DONE;
    z->flags.w &= ~ZAKO_FLAG_COLL_OFF;
    z->flags.w &= ~0x80;
    z->flags.w &= ~ZAKO_FLAG_HANDLER_IN_KNOCKBACK;
    z->pathIdx = 0;
    z->rotX = 0;
    z->rotZ = 0;
    z->contact = 0;
    z->hitFlash = 0;
    z->parent = z->slot;
    z->unkBC = 0;
    z->unkC0 = 0;
    z->scaleX = 0;
    z->scaleZ = 0;
    z->loopSE = -1;
    z->flags.w &= ~ZAKO_FLAG_RAINBOW;
    z->orbitStep = 0;
    z->flags.w &= ~ZAKO_FLAG_WIDE_CULL;
    z->flags.w &= ~ZAKO_FLAG_HIT_KIND_MASK;
    z->spawner = 0xFF;
    z->weight = 5;
    z->flags.w |= ZAKO_FLAG_HITTABLE;
    z->status = 0;
    z->flags.w |= 0x8000;
    z->flags.w &= ~ZAKO_FLAG_HAS_ATTACH;
    z->monkeySignal = 0;
    z->hitAnim = 0;
    z->hit[0] = 0;
    z->hit[1] = 0;
    z->attach0 = 0;
    z->drops = ZAKO_DROPS_NONE;
    z->attach1 = 0;
}

// Runs the generator handler (D_800AF654_zakoGenHandlers[mode]), then for every active enemy in D_800E6A20_zako
// (count in D_800E7890_zakoCtl): animation frame, turning, Zako_UpdateAttackLatch_80052BE8, knockback
// (Zako_UpdateKnockback_80052A44), the fell-0x800-below-home defeat, then its AI D_800AF430_zakoHandlers[type]
// (not during a knockback unless flags bit 21); finally the frame hooks and the debug area draw.
void Zako_UpdateAll_800511C4(void) {
    Zako *p;
    s32 i;
    s32 t;

    i = 0;
#ifdef APE_NATIVE
    if (D_800E7860_zakoGen.mode <= 4 && D_800AF654_zakoGenHandlers[D_800E7860_zakoGen.mode] != NULL)
#endif
    D_800AF654_zakoGenHandlers[D_800E7860_zakoGen.mode]();

    for (; i < D_800E7890_zakoCtl.count; i++) {
        p = &D_800E6A20_zako[i];
        if (!((p->flags.w >> 4) & 1)) {
            continue;
        }

        if (p->roomObj != 0xFFFF) {
            D_800F4410_gameHi.floorIgnoreObj = p->roomObj;
        }

        p->flags.w &= ~ZAKO_FLAG_GROUND_VALID;
        p->animFrame++;
        if (p->animTable[p->anim].end < p->animFrame) {
            p->animFrame = p->animTable[p->anim].start;
        }

        if (p->turnLeft != 0) {
            p->turnLeft--;
            t = p->turnStep + 0x1000;
            p->heading = (p->heading + t) % 0x1000;
            p->dir.vx = rcos(p->heading);
            p->dir.vz = rsin(p->heading);
        }

        Zako_UpdateAttackLatch_80052BE8(p);

        if (Zako_UpdateKnockback_80052A44(p) == 2) {
            Zako_EndKnockback_80052900(p);
            continue;
        }

        if (!((p->flags.w >> 18) & 1) && p->homeY + 0x800 < p->posY) {
            if (p->type == 0x3F) {
                func_8013F660(p);
            } else {
                Zako_Defeat_80051F3C(p);
            }

            continue;
        }

        if (p->kbMode == ZAKO_KB_NONE || ((p->flags.w >> 21) & 1)) {
#ifdef APE_NATIVE
            if (D_800AF430_zakoHandlers[p->type])
#endif
            D_800AF430_zakoHandlers[p->type](p);
        }
    }

    Zako_RunFrameHooks_8005762C();
    Zako_DebugDrawAreas_80058974();
}

s32 Obj_IsOffscreen_80051430(VECTOR *pos, s32 yOffset, s32 wide) {
    SVECTOR sv;
    ScreenPos scr;
    s32 z;
    s16 margin;
    s16 lim;
    u16 x;
    u16 y;
    s16 v;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    sv.vx = pos->vx;
    sv.vy = pos->vy - yOffset;
    sv.vz = pos->vz;
    z = RotTransPers(&sv, &scr, &scr.a, &scr.a);
    x = scr.x;
    y = scr.y;

    if (wide != 0) {
        lim = D_800B4E12_offscreenFarZWide;
        margin = 500;
    } else {
        margin = 0;
        lim = D_800B4E10_offscreenFarZ;
    }

#ifdef APE_NATIVE
    {
        s32 x_max = ws_cull_x(0x1E4);
        s32 x_min = -(100 + (x_max - 0x1E4) / 2);
        if ((v = x, v < x_min - margin) || margin + x_max < v || (v = y, v < -100 - margin) || margin + 0x164 < v || lim < z || z <= 0) {
            return 1;
        }
    }
#else
    if ((v = x, v < -100 - margin) || margin + 0x1E4 < v || (v = y, v < -100 - margin) || margin + 0x164 < v || lim < z || z <= 0) {
        return 1;
    }
#endif

    return 0;
}

// For each active enemy (flags bit 4): visibility test on the point half its height above its position (Obj_IsOffscreen_80051430; flags bit 2 set while off screen);
// on screen with a nonzero size it is drawn (Zako_Draw_80051C20); otherwise Zako_UpdateHidden_80051A48
// only poses it (when flags bit 13 and size are set) and updates its room object.
void Zako_DrawAll_80051554(void) {
    Zako *p;
    s32 i;
    u32 flags;
    u32 mask;
    s16 t;

    for (i = 0; i < D_800E7890_zakoCtl.count; i++) {
        mask = ~4;
        p = &D_800E6A20_zako[i];
        flags = p->flags.w | ZAKO_FLAG_OFFSCREEN;
        p->flags.w = flags;

        if ((flags >> 4) & 1) {
            t = p->height;
            if (Obj_IsOffscreen_80051430((VECTOR *)&p->posX, t / 2, (flags >> 9) & 1) == 0) {
                p->flags.w &= mask;

                if (p->size != 0) {
                    Zako_Draw_80051C20(p);
                    continue;
                }
            }

            Zako_UpdateHidden_80051A48(p);
        }
    }
}

void Zako_GetBonePoint_80051640(Zako *z, s32 bone, s32 vert, AttachPoint *out) {
    PoseMatrix *mat;

    mat = &D_800F47F0_poseMats[bone];

    if (vert == -1) {
        out->x = mat->tx;
        out->y = mat->ty;
        out->z = mat->tz;
        return;
    }

    ApplyMatrixSV((MATRIX *)mat, (SVECTOR *)(z->verts + vert * 8), (SVECTOR *)out);
    out->x += mat->tx;
    out->y += mat->ty;
    out->z += mat->tz;
}

void Zako_UpdateAttachPoints_800516F8(Zako *z) {
    s32 i;
    AttachPoint *p;

    for (i = 0; i < 2; i++) {
        p = ((AttachPoint **)&z->attach0)[i];
        if (p == 0) {
            break;
        }

        Zako_GetBonePoint_80051640(z, p->bone, p->vertex, p);
    }
}

// Moves the zako's room object (roomObj) to D_800E7860_zakoGen+8..C and turns it to the player's facing (+turnStep while turnLeft); from Zako_Draw / Zako_UpdateHidden
void Zako_PlaceRoomObjAtRidePoint_80051760(Zako *z) {
    s32 angle;
    s32 temp;

    angle = Math_AngleXZ_80046360(D_800EC2A0_player.dir.vx, D_800EC2A0_player.dir.vz);

    if (z->turnLeft != 0) {
        temp = angle + z->turnStep + 0x1000;
        angle = temp % 0x1000;
    }

    D_800EC410_game.roomObjs[z->roomObj].unk2A = rcos(angle);
    D_800EC410_game.roomObjs[z->roomObj].unk2C = 0;
    D_800EC410_game.roomObjs[z->roomObj].unk2E = rsin(angle);
    D_800EC410_game.roomObjs[z->roomObj].x = D_800E7860_zakoGen.rideX;
    D_800EC410_game.roomObjs[z->roomObj].y =
        D_800E7860_zakoGen.rideY + D_800EC410_game.roomObjs[z->roomObj].sizeY;
    D_800EC410_game.roomObjs[z->roomObj].z = D_800E7860_zakoGen.rideZ;
}

void Zako_CalcMatrix_800518CC(Zako *z) {
    SVECTOR rot;
    VECTOR scale;
    VECTOR squash;
    s32 mode;
    s32 sz;
    u8 size;

    mode = (z->flags.w >> 22) & 3;
    if (mode == ZAKO_ROT_MODE_YAW) {
        Matrix_FromDirXZ_80014824((u16 *)&z->dir, (u16 *)z->boneMats);
    } else if (mode == ZAKO_ROT_MODE_EULER) {
        rot.vx = z->rotX;
        rot.vy = (0x1C00 - z->heading) % 4096;
        rot.vz = z->rotZ;
        RotMatrixYXZ(&rot, z->boneMats);
    } else {
        Matrix_FromDir_8001486C(&z->dir, z->boneMats);
    }

    size = z->size;
    if (size != 0xA || D_800E78AE_zakoSize != 0) {
        if (size == 0xFF) {
            scale.vx = z->scaleX;
            scale.vy = z->scaleY;
            scale.vz = z->scaleZ;
        } else {
            sz = D_800E78AE_zakoSize;
            if (sz == 0) {
                sz = z->size;
            }

            scale.vz = (sz << 12) / 10;
            scale.vy = scale.vz;
            scale.vx = scale.vz;
        }

        ScaleMatrix(z->boneMats, &scale);
    }

    if ((u8)z->flags.w >> 7) {
        squash.vz = 0x14CC;
        squash.vx = 0x14CC;
        squash.vy = 0x600;
        ScaleMatrix(z->boneMats, &squash);
    }
}

void Zako_UpdateHidden_80051A48(Zako *z) {
    if (((z->flags.w >> 13) & 1) && (z->size != 0)) {
        Zako_CalcMatrix_800518CC(z);
        Model_PoseBones_800157A0((SkinnedModel *)z, 3);
        Zako_UpdateAttachPoints_800516F8(z);
    }

    if (z->roomObj != 0xFFFF) {
        Zako_PlaceRoomObjAtRidePoint_80051760(z);
    }
}

// ModelHdr fields as Zako_DrawModel_80051AC4 and Zako_Draw_80051C20 use them:
//   vertCount: model header vertex count (rainbow colour count)
//   colourCount: colours lit by the GTE loop
//   colours: the model's colours (header + 0xC)
void Zako_DrawModel_80051AC4(s32 *ot, s32 *verts, BoundModel *obj, s32 tint) {
    #ifdef APE_NATIVE
    Scratch *sp = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    Scratch *sp = (Scratch *)0x1F800000;
    #endif
    PrimHead *temp = obj->prims;
    s32 i;
    u32 *src;
    u32 *dst;

    if (tint == 0) {
        dst = sp->colours;
        src = obj->model->colours;

        for (i = 0; i < obj->model->colourCount; i++) {
            gte_ldirv(0x1000, 0, 0);
            gte_ldrgb(&src[i]);
            gte_cc();
            gte_strgb(&dst[i]);
        }
    } else {
        dst = sp->colours;
        src = obj->model->colours;

        for (i = 0; i < obj->model->colourCount; i++) {
            gte_ldirv(0x1000, 0, 0);
            gte_ldrgb(&src[i]);
            gte_cc();
            gte_strgb(&dst[i]);
            dst[i] |= tint;
        }
    }

    sp->unk3C6 = 0;
    sp->clutOffset = 0;
    sp->emitFlags = EMIT_FLAG_NO_SUBDIV;
    sp->fogScale = D_800EC060_roomGrid.fogScale;
    sp->fogStart = D_800EC060_roomGrid.fogStart;
    Model_EmitPrims_800180D8(ot, temp, verts);
}

void Zako_Draw_80051C20(Zako *z) {
    s32 tint;
    s32 phase;
    u8 flash;

    VectorNormalSS((s32 *)&z->dir, (s32 *)&z->dir);

    if (z->shadowSize > 0) {
        Shadow_Draw_8001F624(&z->posX, Zako_GetGroundY_80056C78(z, 0, 0, 0), z->shadowSize, z->groundTilt);
    }

    Zako_CalcMatrix_800518CC(z);
    Model_PoseBones_800157A0((SkinnedModel *)z, 3);

    if ((z->flags.w >> 0xD) & 1) {
        Zako_UpdateAttachPoints_800516F8(z);
    }

    if (z->roomObj != 0xFFFF) {
        Zako_PlaceRoomObjAtRidePoint_80051760(z);
    }

    Model_ProjectVerts_80016A80((SkinnedModel *)z);

    if ((z->flags.w >> 0x1A) & 1) {
        Model_RainbowColours_8001D4C8((struct RainbowVert *)D_800E7DC0_projVerts, ((ModelHdr *)z->model)->vertCount);
        Model_DrawRainbow_8001D550(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, (struct ProjVertS16 *)D_800E7DC0_projVerts, (struct RainbowModel *)z);
        return;
    }

    flash = z->hitFlash;
    if (flash != 0) {
        phase = D_800EC410_game.frame % 5;
        if (phase >= 3) {
            phase = 5 - phase;
        }

        tint = (phase * 255) / 2;
        z->hitFlash = flash - 1;
    } else {
        tint = 0;
    }

    Zako_DrawModel_80051AC4((s32 *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)z, tint);
}

void Zako_EnableCollision_80051DEC(Zako *z) {
    u32 flags;

    if ((z->flags.w & (ZAKO_FLAG_COLL_OFF | ZAKO_FLAG_HAS_COLL)) == (ZAKO_FLAG_COLL_OFF | ZAKO_FLAG_HAS_COLL)) {
        Collision_Set_80071EA4(4, (CollisionShape *)&z->posX, (CollisionOwner *)z);
        flags = z->flags.w & ~ZAKO_FLAG_COLL_OFF;
        z->flags.w = flags;

        if ((flags >> 0x1B) & 1) {
            Target_Add_8007CDE8(&z->rootTrans);
        }
    }
}

void Zako_DisableCollision_80051E54(Zako *z) {
    u32 flags;

    if ((z->flags.w & (ZAKO_FLAG_COLL_OFF | ZAKO_FLAG_HAS_COLL)) == ZAKO_FLAG_HAS_COLL) {
        Collision_Remove_80072078((CollisionShape *)&z->posX);
        flags = z->flags.w | ZAKO_FLAG_COLL_OFF;
        z->flags.w = flags;

        if ((flags >> 0x1B) & 1) {
            Target_Remove_8007CE24(z->rootTrans);
        }
    }
}

void Zako_Kill_80051EB8(Zako *z, s32 countKill) {
    if (countKill != 0) {
        D_800EC410_game.zakoKills++;
    }

    z->status = 1;
    z->flags.w &= ~ZAKO_FLAG_ACTIVE;
    Zako_DisableCollision_80051E54(z);

    if (z->spawner != 0xFF) {
        D_800E7894_zakoSpawnPoints[z->spawner].spawned = 0;
    }
}

void Zako_Defeat_80051F3C(Zako *z) {
    SVECTOR pos;
    SVECTOR v;

    memset(&v, 0, 8);
    v.vx = z->posX;
    v.vy = z->posY;
    v.vz = z->posZ;
    pos = v;
    Zako_Kill_80051EB8(z, 1);

    if ((z->flags.b[3] & 3) == 2) {
        Effect_Spawn_80069918(EFFECT_EXPLOSION, &pos);
        Obj_PlaySE_80055424(z, 0x6E);
    } else {
        Effect_Spawn_80069918(EFFECT_FLASH_WHITE, &pos);
    }

    Zako_DropItems_8005218C(z);
}

s32 Zako_FindEntryByType_80052008(s32 type) {
    s32 i;
    ZakoSpawn *e;

    e = D_800E7890_zakoCtl.spawns;

    for (i = 0; i < D_800E7890_zakoCtl.spawnCount; i++) {
        if (e[i].type == type) {
            return i;
        }
    }

    return -1;
}

void Zako_SetTypeModel_80052058(Zako *z, s32 type) {
    ZakoTypeData *table;
    s32 idx;

    table = (ZakoTypeData *)D_800E7894_zakoSpawnPoints;
    idx = Zako_FindEntryByType_80052008(type);
    if (idx != -1) {
        Model_BindAuto_80015BC0((SkinnedModel *)z, (u8 *)(PTOI(s32, D_800EC410_game.zakoData)+ table[idx].modelOfs));
    }
}

#ifdef APE_NATIVE
uintptr_t
#else
s32
#endif
Zako_GetAnimTable_800520C8(Zako *obj, s32 type) {
    ZakoTypeData *table;
    s32 idx;
    ZakoAnimBlock *p;
    AnimRange *q;

    table = (ZakoTypeData *)D_800E7894_zakoSpawnPoints;
    idx = Zako_FindEntryByType_80052008(type);
    if (idx == -1) {
        return 0;
    }

    p = (ZakoAnimBlock *)(PTOI(s32, D_800EC410_game.zakoData)+ table[idx].animOfs);
    q = p->ranges;
    obj->animData = PTOI(s32, (q + p->count));
    return PTOI(s32, q);
}

void Zako_SetAnimSet_80052154(Zako *z, s32 type) {
#ifdef APE_NATIVE
    uintptr_t anims;
    anims = Zako_GetAnimTable_800520C8(z, type);
    if (anims != 0) {
        z->animTable = (AnimRange *)anims;
#else
    s32 *anims;
    anims = (s32 *)Zako_GetAnimTable_800520C8(z, type);
    if (anims != 0) {
        z->animTable = (AnimRange *)anims;
#endif
        z->animFrame = 0;
        z->anim = 0;
    }
}

void Zako_DropItems_8005218C(Zako *z) {
    SVECTOR pos;
    SVECTOR v;
    s32 i;
    s32 item;
    s32 end;
    s32 three;

    memset(&v, 0, 8);
    v.vx = z->posX;
    v.vy = z->posY - 0x32;
    v.vz = z->posZ;
    pos = v;

    if (z->drops == ZAKO_DROPS_NONE) {
        return;
    }

    for (i = 0; i < 4; i++) {
        item = D_800AF3E0_zakoDropTables[z->drops][i];
        end = -1;
        three = 3;

        if (item == end) {
            return;
        }

        if (item != 0) {
            Items_Drop_80083B78(item, &pos, 3, 0);

            if (item == three) {
                Items_Drop_80083B78(ITEM_ENERGY_CHIP, &pos, 3, 0);
            }
        } else {
            Items_Drop_80083B78(ITEM_ENERGY_CHIP, &pos, 3, 1);
        }
    }
}

void Zako_StartKnockback_800522C8(Zako *z, SVECTOR *dir, s32 speed, s16 angleOrDecel) {
    MATRIX mtx;

    switch (z->kbMode) {
    case ZAKO_KB_AIRBORNE:
        z->velX = 0;
        z->velY = -((rsin(angleOrDecel) * (s16)speed * 2) >> 12);
        z->velZ = -((rcos(angleOrDecel) * (s16)speed * 2) >> 12);
        break;
    case ZAKO_KB_SLIDE:
        z->velZ = -speed;
        z->velY = 0;
        z->velX = 0;
        z->kbSlideDecel = angleOrDecel;
        z->kbSlide = speed * 8;
        break;
    }

    Matrix_FromDirXZ_80014824((u16 *)dir, (u16 *)&mtx);
    ApplyMatrixSV(&mtx, (SVECTOR *)&z->velX, (SVECTOR *)&z->velX);
    Obj_TurnToward_8005687C(z, D_800EC2A0_player.posX - z->posX, D_800EC2A0_player.posZ - z->posZ, 0, 0x1000);
    z->hitFlash = 0x14;
    z->kbFrames = 0;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_BOUNCED;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_KB_WALL;
    z->flags.w = z->flags.w & ~ZAKO_FLAG_KB_DONE;
}

void Zako_ApplyKnockback_8005242C(Zako *z, CollisionShape *shape) {
    s16 speed;
    s16 angleOrDecel;
    KnockbackKind *entry;

    switch (D_800E7890_zakoCtl.kbMode) {
    case ZAKO_DEBUG_KB_AIRBORNE:
        speed = D_800E7890_zakoCtl.value1;
        angleOrDecel = (D_800E7890_zakoCtl.value2 << 12) / 360;
        z->kbMode = ZAKO_KB_AIRBORNE;
        break;
    case ZAKO_DEBUG_KB_SLIDE:
        speed = D_800E7890_zakoCtl.value1;
        angleOrDecel = D_800E7890_zakoCtl.value2;
        z->kbMode = ZAKO_KB_SLIDE;
        break;
    default:
        if (z->kbForce != 0) {
            z->kbMode = z->kbForce;
        } else {
            z->kbIndex = shape->flags;

            if ((shape->flags & COLLSHAPE_KNOCK_MASK) == COLLSHAPE_KNOCK_AIRBORNE) {
                z->kbMode = ZAKO_KB_AIRBORNE;
            } else {
                z->kbMode = ZAKO_KB_SLIDE;
            }
        }

        speed = 0x23;

        if (z->kbMode == ZAKO_KB_AIRBORNE) {
            entry = &D_800AF410_knockbackTable[z->kbIndex];
            speed = (s8) entry->speed;
            angleOrDecel = (entry->angle << 12) / 360;
        } else {
            angleOrDecel = 0x14;
        }
        break;
    }

    if ((s8)z->weight == 10) {
        speed = 0;
    } else {
        speed = (speed * (10 - D_800E78AF_zakoWeight - (s8)z->weight)) / 10;
    }

    Zako_StartKnockback_800522C8(z, &shape->dir, speed, angleOrDecel);
}

s32 Zako_TakeDamage_800525C0(Zako *z, CollisionShape *hit) {
    s32 life;

    if (D_800E78A8_zakoLife != 0) {
        life = z->life - (hit->attack & 0xF);
        if (life <= 0) {
            z->life = 0;
            return 1;
        }

        z->life = life;
    }

    return 0;
}

void Zako_TakeHit_80052600(Zako *z) {
    CollisionShape *shape;

    shape = Collision_GetShape_800721D0(z->contact & CONTACT_NODE_MASK);
    Zako_ApplyKnockback_8005242C(z, shape);

    if (Zako_TakeDamage_800525C0(z, shape) != 0) {
        Zako_DisableCollision_80051E54(z);
    }
}

s32 Zako_IsHitBySpike_80052660(Zako *z) {
    return ((z->contact >> 28) ^ CONTACT_HIT_BY_ATTACK) < 1;
}

void Zako_HoldAnimEnd_80052678(Zako *z) {
    u32 idx = z->anim;
    AnimRange *tbl = z->animTable;
    u16 target = tbl[idx].end;
    if (z->animFrame == target) {
        z->animFrame = target - 1;
    }
}

s32 Zako_KnockbackBounce_800526A8(Zako *obj, s16 ground) {
    s16 step = obj->velY;

    if (step < 64)
        step = 64;
    if (obj->posY > ground + step && !((obj->flags.w >> 5) & 1)) {
        obj->velX *= -1;
        obj->velZ *= -1;
        obj->flags.w |= ZAKO_FLAG_KB_WALL;
    } else if (obj->posY >= ground) {
        obj->posY = ground;

        if ((obj->flags.w >> 10) & 1)
            return 1;
        obj->velY = -obj->velY / 2;
        obj->velX >>= 1;
        obj->velZ >>= 1;
        obj->flags.w |= ZAKO_FLAG_BOUNCED;
    }

    return 0;
}

short Zako_MoveGetGround_800527AC(Zako *actor) {
    actor->posX += actor->velX;
    actor->posZ += actor->velZ;
    actor->posY += actor->velY;
    D_800EC410_game.skipAreaFloor = 1;
    return Zako_GetGroundY_80056C78(actor, 0, 0, 0);
}

s32 Zako_KnockbackSlide_80052820(Zako *z) {
    s32 speed;
    s32 slide;
    s32 decel;
    s32 negDirX;
    s32 rotPart;

    rotPart = ((u16)z->kbSlide << 16);
    negDirX = -z->dir.vx;
    speed = rotPart >> 19;
    z->velX = ((negDirX * speed) >> 12);
    z->velZ = ((-z->dir.vz * speed) >> 12);
    decel = z->kbSlideDecel;
    slide = (u16)z->kbSlide - decel;
    z->kbSlide = slide;
    return (s16)slide < 11;
}

void Zako_PlayHitEffect_80052884(Zako *z) {
    s32 kind;

    Zako_SpawnHitEffect_800573C0(z, 0, 0, 0);
    kind = z->flags.b[3] & 3;
    switch (kind) {
    case 1:
        Obj_PlaySE_80055424(z, 0x60);
        break;
    case 2:
        Obj_PlaySE_80055424(z, 0x6A);
        break;
    default:
        Obj_PlaySE_80055424(z, 0x5F);
        break;
    }

    Obj_PlaySE_80055424(z, 0x15);
}

void Zako_EndKnockback_80052900(Zako *z) {
    u8 anim;

    z->kbMode = ZAKO_KB_NONE;
    z->velZ = 0;
    z->velY = 0;
    z->velX = 0;

    if (z->life == 0) {
        if ((z->flags.w >> 21) & 1) {
            Zako_EnableCollision_80051DEC(z);
        } else {
            Obj_PlaySE_80055424(z, 0x15);

            if (D_800E78A8_zakoLife != 0) {
                Zako_Defeat_80051F3C(z);
            }
        }
    } else {
        anim = z->prevAnim;
        if (anim != z->anim) {
            z->anim = anim;
            z->animFrame = z->animTable[z->anim].start;
        }
    }
}

void Zako_CheckHit_800529C0(Zako *z) {
    if (((z->flags.w >> 12) & 1) && (Zako_IsHitBySpike_80052660(z) == 1)) {
        z->prevAnim = z->anim;
        z->anim = z->hitAnim;
        z->animFrame = z->animTable[z->anim].start;
        Zako_TakeHit_80052600(z);
        Zako_PlayHitEffect_80052884(z);
    }
}

s16 Zako_UpdateKnockback_80052A44(Zako *obj) {
    s16 ground;
    s32 v;
    s32 t;

    if (obj->kbMode == ZAKO_KB_NONE) {
        Zako_CheckHit_800529C0(obj);
        return 0;
    }

    obj->kbFrames++;

    if (!((obj->flags.w >> 20) & 1)) {
        ground = Zako_MoveGetGround_800527AC(obj);
        Zako_HoldAnimEnd_80052678(obj);

        switch (obj->kbMode) {
        case ZAKO_KB_AIRBORNE:
            if (Zako_KnockbackBounce_800526A8(obj, ground) != 0)
                obj->flags.w |= ZAKO_FLAG_KB_DONE;
            v = obj->velY;

            if (D_800E7890_zakoCtl.kbMode == ZAKO_DEBUG_KB_AIRBORNE)
                t = v + D_800E7890_zakoCtl.value3;
            else
                t = v + D_800AF410_knockbackTable[obj->kbIndex].gravity;
            obj->velY = t;
            break;
        case ZAKO_KB_SLIDE:
            if (Zako_KnockbackSlide_80052820(obj) != 0 || ABSDIFF(obj->posY, ground) > 0x80)
                obj->flags.w |= ZAKO_FLAG_KB_DONE;
            obj->posY = ground;
            break;
        }

        return 1;
    } else {
        if (obj->animFrame == obj->animTable[obj->anim].end)
            return 2;
    }
}

// Each frame: an attack hit (contact kind 0xB; the Stun Club gives 0xB, walking into Spike gives 6, seen in game)
// sets status = 2 when flags bit 15 is set and the latch is not (flags&0x28000 == 0x8000)
// else 0, clears the contact if already latched, and latches flags bit 17 (attackLatch); no contact or another kind
// clears status and the latch
void Zako_UpdateAttackLatch_80052BE8(Zako *z) {
    if ((z->contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        if ((z->flags.w & 0x28000) == 0x8000) {
            z->status = 2;
        } else {
            z->status = 0;
        }

        if ((z->flags.w >> 17) & 1) {
            z->contact = 0;
        }

        z->flags.w |= ZAKO_FLAG_ATTACK_LATCH;
    } else {
        z->status = 0;
        z->flags.w &= ~ZAKO_FLAG_ATTACK_LATCH;
    }
}

u16 Zako_GetStatusBySpawn_80052C6C(s16 spawn) {
    s32 idx;

    idx = D_800E7870_zakoSpawnSlots[spawn];
    if (idx == -1) {
        return 0;
    }

    return D_800E6A20_zako[idx].status;
}

// Sets monkeySignal (0xCF) of the slot spawned from spawn entry spawnIdx (via D_800E7870_zakoSpawnSlots)
void Zako_SignalBySpawn_80052CC0(s16 spawnIdx, s8 signal) {
    s32 slot;

    slot = D_800E7870_zakoSpawnSlots[spawnIdx];
    if (slot != -1) {
        D_800E6A20_zako[slot].monkeySignal = signal;
    }
}

// Sets zakoCtl+0x12 (D_800E78A2_zakoGenTrigger); Zako_Generator3_80057CD0 starts a 2-spawn burst when it is 1 (if none is running) and clears it
void Zako_TriggerGenerator_80052D0C(s8 trigger) {
    D_800E78A2_zakoGenTrigger = trigger;
}

// sets D_800E7890_zakoCtl.unk13; no callers
void Unused_SetZakoCtl13_80052D18(s8 value) {
    D_800E7890_zakoCtl.unk13 = value;
}

s32 Zako_GetHomeBySpawn_80052D24(s32 spawn, Vec3i *out) {
    s32 idx;

    idx = D_800E7870_zakoSpawnSlots[spawn];
    if (idx == -1) {
        return 0;
    }

    out->x = D_800E6A20_zako[idx].homeX;
    out->y = D_800E6A20_zako[idx].homeY;
    out->z = D_800E6A20_zako[idx].homeZ;
    return 1;
}
