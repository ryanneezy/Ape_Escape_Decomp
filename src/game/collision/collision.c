// collision.c: collision: the node list and shape pool, the hit memo, the per-frame update, the engine
// sounds of the RC car and the tank, vertical moves, gathering nearby ground and objects, pushing out of
// them through the grid and object shape tests, pushing bodies apart, rings and spheres against bodies,
// attacks, the item pickup check and collecting an item, querying the surface under a point, the room
// object under a shape, the area at a point and the shape filter, 0x80071D80-0x80079B68,
// Ground_CountQuery .. Collision_ShapeFilter in address order. One of the developers' original files,
// recovered from the link layout (nop padding on both sides: 1 word after MessageObj_DrawAll, 2 before
// Transition_Update at 0x80079B70, no boundary in between; its rodata D_800A5E00_strCollisionSetError ..
// starts on a 16-byte boundary and ends in 12 bytes of padding before D_800A5FB0_transitionUpdateClearRect, and its data
// D_800B2190_collisionProbes .. and bss D_800BBE60_collisionNodes .. start on 16-byte boundaries). It
// builds in three parts, because no single compiler setting of this build reproduces all of it:
// Collision_Update, several shape tests and Collision_FindObjUnder need -mhard-float (the loop-invariant
// hoisting pin; every function but the next two), Item_Collect needs the first scheduling pass off
// (-fno-schedule-insns) and Collision_QuerySurface the default register count. All three parts use 2.8.1
// -O2 -G0 and GNU as.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_VectorNormalS
#define DECLARES_D_800E5480_padStick
#include "ctx.h"
#include "collision.h"
#include "game.h"
#include "roomgrid.h"
#include "player.h"
#include "roomobj.h"
#include "rccar.h"
#include "hud.h"
#include "gadget.h"
#include "effect.h"
#include "sound.h"
#include "pad.h"
#include "cd.h"
#include "libc.h"
#include "libgte.h"
#include "matrix.h"
#include "camera.h"
#include "card.h"

// Declared as returning void and taking v0 as s32 * and v1 as s16 * (Sony's declaration in libgte.h: s32
// VectorNormalS(VECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalS(s32 *, s16 *);

#ifndef APE_NATIVE
// Declared as `u32 D_800E5480_padStick` (pad.h declares `struct PadSampleBytes D_800E5480_padStick`): the shipped code
// in this file needs it.
extern u32 D_800E5480_padStick;
#endif

// An entry of D_800BEF60_collisionMemo: something hit recently.
typedef struct CollisionMemo {
    s16 kind;                           // 0x00 what was hit: 0 ground, 1 grid node, 2 room object (Collision_QuerySurface); -1 free
    s16 age;                            // 0x02 frames it has survived (0 on add, +1 per frame while still hit)
    s32 key;                            // 0x04 the node / room object pointer (0 for the ground)
    s16 seen;                           // 0x08 hits this frame: 1 on add, +1 per repeat, cleared each frame; 0 at frame end frees it
    s16 unkA;
} CollisionMemo;

// Collision_MoveVertical_80072E2C's scratchpad work area (0x1F8000F0).
typedef struct {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
} MoveScratch;

// The ground hit record at 0x1F8003F0 (Ground_GetHeight_80043420 fills it).
typedef struct {
    s16 source;                         // 0x00 -1 no floor node or room object found (Ground_GetHeight_80043420 resets it; it is left as 0/1 when the heightmap beats the one found), 0 floor node, 1 room object (Ground_FindFloor_8004D8E0)
    s16 unk2;
    u16 shape;                          // 0x04 shape word
} GroundHit;

// An engine sound loop: the handle Sound_PlayLooped_800879B8 returned and whether it plays.
typedef struct {
    s16 handle;                         // Sound_PlayLooped handle of the engine loop (SE 0x16 RC car, 0xAD tank)
    s16 playing;                        // 1 while the engine loop plays
} EngineLoop;

// A ground node (floor grid) as the probes find it: its box, surface and shape word.
typedef struct GroundNode {
    s16 x, y, z;
    s16 sizeX, sizeY, sizeZ;            // 0x0A box[2]
    u16 colFlags;                       // 0x0C collision flags
    s16 surface;                        // 0x0E surface code
    u8 pad10[2];
    u16 shape;                          // 0x12 shape word
} GroundNode;

// A collision probe of D_800B2190_collisionProbes: a point and the ground node under it.
typedef struct {
    s16 x, y, z;
    s16 sizeX, sizeY, sizeZ;            // 0x0A the node's half-depth
    GroundNode *node;                   // 0x0C the floor node found under the probe, 0 = none
} CollisionProbe;

// The push-out result of a shape test.
typedef struct PushResult {
    s32 r0;
    s32 r1;
    s32 r2;
    s32 r3;
    s32 r4;
    s32 r5;
} PushResult;

// A shape query as the lying shapes read it (the radius as its low half, the sub-shape byte).
typedef struct ShapeQueryHalves {
    u16 radius;                         // 0x00 mover radius (low half of the s32 query word)
    u16 unk2;
    u8 subShape;                        // 0x04 low byte of the shape word
    u8 pad5[3];
    s32 height;                         // 0x08 mover height
} ShapeQueryHalves;

// A shape query: the mover's radius and height and the shape word tested.
typedef struct ShapeQuery {
    s32 radius;                         // 0x00 mover radius
    s32 shape;                          // 0x04 shape word of the object tested (bits 12-15 table slot, low byte sub-shape)
    s32 height;                         // 0x08 mover height
    s32 unkC;
} ShapeQuery;

// The four diagonal directions D_800A5E64_diagonalDirs.
typedef struct {
    SVECTOR v[4];
} DiagonalDirs;

// Where a shape test pushes the mover to.
typedef struct {
    s32 x;                              // 0x00 push x
    s32 y;
    s32 z;                              // 0x08 push z
    s32 overlap;                        // 0x0C vertical overlap (Collision_ShapeCurvedRamp_80076B28)
} ShapePush;

// A point on the ground plane.
typedef struct {
    s32 x;
    s32 z;
} PointXZ;

// A segment shape's two ends (Collision_ShapeSegment_80076EE0).
typedef struct SegmentEnds {
    s16 x0;
    s16 y0;
    s16 z0;
    s16 pad[15];
    s16 x1;
    s16 y1;
    s16 z1;
} SegmentEnds;

struct FindPos;

CollisionNode *Collision_AllocNode_8007203C(void);
s32 Collision_ClearShape_800722EC(CollisionShape *shape);
s32 RCCar_EngineSound_80072A74(CollisionShape *car);
s32 Tank_EngineSound_80072C48(CollisionShape *shape);
s32 Collision_ClampFallToGround_80072D88(CollisionShape *shape);
int Collision_ReturnZero_80072E24(CollisionShape *shape);
s32 Collision_MoveVertical_80072E2C(CollisionShape *shape, s32 ownerType, s32 pushY);
s32 Collision_GatherNearby_800730AC(s16 ownerType, CollisionShape *pos);
s32 Collision_OffsetProbes_8007343C(s32 dx, s32 dz);
s32 Collision_PushOut_800734B0(s32 ownerType, CollisionShape *o);
s32 Collision_TopInOrSpansHeight_80073A5C(s16 y, s16 height, s16 objY, s16 objSizeY);
s32 Collision_BoxOutOfRange_80073B00(RoomObj *box, VECTOR *pos);
s32 Collision_ShapeLyingCylinder_80075690(RoomObj *cyl, ShapeQueryHalves *query, s32 *out);
s32 Collision_ShapeLyingTube_80075AA0(RoomObj *cyl, ShapeQueryHalves *shape, s32 *push);
s32 Collision_ShapeCurvedRamp_80076B28(RoomObj *ramp, ShapeQuery *query, ShapePush *out);
s32 Collision_ShapeSegment_80076EE0(SegmentEnds *seg, ShapeQuery *body, s32 *unused);
s32 Collision_DiagonalOrient_800777AC(s32 flags);
s32 Collision_PushBodies_8007780C(CollisionNode *self);
s32 Collision_GetCenter_80077C88(s16 type, u16 *src, u16 *dst);
s32 Collision_RingVsPlayer_80077D78(s32 ownerType, CollisionNode *ring);
s32 Collision_SphereVsBodies_80077F48(s32 ownerType, CollisionNode *body);
s32 Collision_UpdateAttack_800780E8(s32 type, CollisionNode *self);
s32 Collision_HitSurfaceSE_80078868(s16 bodyType, s16 surface);
s32 Collision_OwnerType_800788C4(CollisionOwner *obj);
s32 Item_CheckPickup_80078918(s32 unused, CollisionNode *item);
void Item_Collect_80078A78(s16 type);
s32 Collision_FindObjUnder_80079328(struct FindPos *pos, s16 mode);
extern void func_8013FB20(s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
CollisionNode *D_800B21B8_collisionHead = 0;
CollisionNode *D_800B21BC_collisionTail = 0;
// Ends here: Collision_GetShape_800721D0 (`(u16)id <= 0x100`) and Collision_GetType_80072214 (`(u32)id > 0x100`)
// let index 0x100 through, one past the 256 nodes, but a node's id is the index Collision_AllocNode_8007203C gives it
// (0..0xFF) and the callers pass a node id (a contact word's low 12 bits, or an owner's collNode), so [0x100] is not read.
CollisionNode D_800BBE60_collisionNodes[256];
// the hit-shape pool (0x38 bytes a slot): callers register a slot with Collision_Set_80071EA4, Collision_Update_800724DC frees n->shape through Collision_FreeShape_80072334
CollisionShape D_800BD260_hitShapes[128];
s16 D_800BEE60_hitShapeUsed[128];
CollisionMemo D_800BEF60_collisionMemo[16];
EngineLoop D_800B21B0_rcCarEngineSe = { 0 };
EngineLoop D_800B21B4_tankEngineSe = { 0 };
s16 D_800B21A4_collisionObjTests = 0;
#ifdef APE_NATIVE
CollisionShape *D_800B2198_collisionPrev;
CollisionProbe *D_800B2190_collisionProbes;
Vec3i *D_800B2194_collisionPos;
#else
CollisionShape *D_800B2198_collisionPrev = (CollisionShape *)0x1F80008C;
CollisionProbe *D_800B2190_collisionProbes = (CollisionProbe *)0x1F800000;
Vec3i *D_800B2194_collisionPos = (Vec3i *)0x1F800080;
#endif
s32 D_800B2210_groundQueryCount = 0;
char D_800A5E00_strCollisionSetError[] = " Collision_set Error %d\n";
extern s16 D_800F5B38_rcCarFloorObj;
s16 D_800B21A8_segmentObj = 0;
s16 D_800B21AA_climbObj = 0;
s16 D_800B21AC_collisionKind = 0;
s32 D_800B2214_rcCarEnginePitch = 3328;
s32 D_800B2218_rcCarPrevSpeedSq = 0;
s16 D_800B221C_tankRumble = 0;
s16 D_800B221E_tankRumbleTimer = 0;
#ifdef APE_NATIVE
u8 *D_800B21A0_collisionSkip = NULL;
#else
u8 *D_800B21A0_collisionSkip = (u8 *)0x1F800140;
#endif
s16 D_800B21A6_collisionCurObj = 0;
DiagonalDirs D_800A5E64_diagonalDirs = {
    { { -2048, 0, -2048, 0 }, { -2048, 0, 2048, 0 }, { 2048, 0, 2048, 0 }, { 2048, 0, -2048, 0 } },
};
char D_800A5F60_strCollisionDummyCheck[] = " Collision dmychk %x Not Define\n";
extern s32 (*D_800B21C0_gridShapeFns[])(CollisionProbe *, s32 *, s32 *);
extern s32 (*D_800B21E8_objShapeFns[])(RoomObj *, s32 *, s32 *);
#ifdef APE_NATIVE
RoomObj *D_800B219C_collisionObj = NULL;
#else
RoomObj *D_800B219C_collisionObj = (RoomObj *)0x1F8000B8;
#endif

static inline u32 mk(u32 a, u32 b) { return a | b; }

static inline u32 mkB(s16 id) { return (id & 0xFFF) | 0xB0000000; }

static inline s16 canHit(CollisionOwner *owner, CollisionNode *node) {
    return owner == 0 || (owner->collNode != node->id && node->owner == 0) ||
           (owner != node->owner && node->owner != 0);
}

// ---- Nodes, shapes and the hit memo --------------------------------------

// Increments D_800B2210_groundQueryCount, which Collision_Update resets to 0 each frame; only caller Ground_FindFloor_8004D8E0.
s32 Ground_CountQuery_80071D80(void) {
    D_800B2210_groundQueryCount += 1;
    return 0;
}

int Collision_Init_80071D9C(void)
{
    int i = 0;
#ifdef APE_NATIVE
    D_800B2190_collisionProbes = (CollisionProbe *)(uintptr_t)psx_scratchpad;
    D_800B2194_collisionPos = (Vec3i *)((uintptr_t)psx_scratchpad + sizeof(CollisionProbe) * 8);
    D_800B2198_collisionPrev = (CollisionShape *)((uintptr_t)psx_scratchpad + sizeof(CollisionProbe) * 8 + 0xC);
#endif
    D_800B21B8_collisionHead = 0;
    D_800B21BC_collisionTail = 0;

    for (; i < 256; i++) {
        D_800BBE60_collisionNodes[i].type = COLLISION_FREE;
        D_800BBE60_collisionNodes[i].id = -1;
        D_800BBE60_collisionNodes[i].shape = 0;
        D_800BBE60_collisionNodes[i].owner = 0;
        D_800BBE60_collisionNodes[i].next = 0;
        D_800BBE60_collisionNodes[i].prev = 0;
    }

    for (i = 0; i < 128; i++) {
        D_800BEE60_hitShapeUsed[i] = -1;
        Collision_ClearShape_800722EC(&D_800BD260_hitShapes[i]);
    }

    for (i = 0; i < 16; i++) {
        D_800BEF60_collisionMemo[i].kind = -1;
        D_800BEF60_collisionMemo[i].age = 0;
        D_800BEF60_collisionMemo[i].seen = 0;
        D_800BEF60_collisionMemo[i].key = 0;
    }

    D_800EC410_game.skipAreaFloor = D_800EC410_game.queryMode = 0;
    D_800EC410_game.floorIgnoreObj = -1;
    return 0;
}

// Registers a collision node {type, shape, owner} in the active list (head
// D_800B21B8_collisionHead, tail D_800B21BC_collisionTail). Out of nodes prints the developers' "Collision_set
// Error %d".
s32 Collision_Set_80071EA4(s32 bodyType, CollisionShape *shape, CollisionOwner *owner) {
    CollisionNode *node;
    CollisionNode *last;
    u16 type;

    node = Collision_AllocNode_8007203C();
    if (node == 0) {
        printf(D_800A5E00_strCollisionSetError, bodyType);
        return -1;
    }

    node->type = bodyType;
    node->owner = owner;
    node->shape = shape;

    if ((node->type == COLLISION_PLAYER) || (node->type == COLLISION_NET_TARGET) || (node->type == 4) || (node->type == 5)) {
        if (owner != 0) {
            node->owner->collNode = node->id;
        }
    }

    if (node->type == COLLISION_NET_TARGET) {
        node->shape->flags |= COLLSHAPE_FLAG_PUSHES_PLAYER;
    }

    if (node->type == COLLISION_RC_CAR) {
        if (owner != 0) {
            node->owner->collNode = node->id;
        }

        D_800B21B0_rcCarEngineSe.handle = Sound_PlayLooped_800879B8(1, SE_RC_CAR_ENGINE);
        D_800B21B0_rcCarEngineSe.playing = 1;
    }

    node->shape->life = 0;
    type = node->type;
    if (((type - 6) < 3U) || ((type - 0xC) < 6U)) {
        node->shape->life = 1;
    }

    if (D_800B21B8_collisionHead == 0) {
        D_800B21B8_collisionHead = node;
        D_800B21BC_collisionTail = node;
        node->next = 0;
        node->prev = 0;
    } else {
        last = D_800B21BC_collisionTail;
        D_800B21BC_collisionTail = node;
        last->next = node;
        node->next = 0;
        node->prev = last;
    }

    return 0;
}

CollisionNode *Collision_AllocNode_8007203C(void) {
    s32 i;

    for (i = 0; i < 0x100; i++) {
        if (D_800BBE60_collisionNodes[i].type < 0) {
            D_800BBE60_collisionNodes[i].id = i;
            return &D_800BBE60_collisionNodes[i];
        }
    }

    return 0;
}

s32 Collision_Remove_80072078(CollisionShape *shape) {
    CollisionNode *found;
    CollisionNode *next;
    s32 i;

    found = 0;

    for (i = 0; i < 0x100; i++) {
        if (D_800BBE60_collisionNodes[i].shape == shape) {
            found = &D_800BBE60_collisionNodes[i];
            break;
        }
    }

    if (found == 0) {
        return -1;
    }

    if (found->type == COLLISION_RC_CAR) {
        D_800F5B38_rcCarFloorObj = -1;

        if (D_800B21B0_rcCarEngineSe.playing != 0) {
            Sound_StopSE_80088144(SE_RC_CAR_ENGINE, D_800B21B0_rcCarEngineSe.handle);
            D_800B21B0_rcCarEngineSe.playing = 0;
        }
    }

    found->type = COLLISION_FREE;
    found->id = -1;
    found->owner = 0;
    found->shape = 0;

    if (D_800B21B8_collisionHead == found) {
        next = found->next;
        if (next == 0) {
            D_800B21B8_collisionHead = 0;
            D_800B21BC_collisionTail = 0;
        } else {
            D_800B21B8_collisionHead = next;
            found->next->prev = 0;
        }
    } else {
        if (D_800B21BC_collisionTail == found) {
            D_800B21BC_collisionTail = found->prev;
        }

        next = found->next;
        if (next == 0) {
            found->prev->next = 0;
        } else {
            found->prev->next = next;
            found->next->prev = found->prev;
        }
    }

    found->next = 0;
    found->prev = 0;
    return 0;
}

CollisionShape *Collision_GetShape_800721D0(s16 id) {
    CollisionShape *ret;

    if ((u16)id <= 0x100) {
        ret = D_800BBE60_collisionNodes[id].shape;
    } else {
        ret = 0;
    }

    return ret;
}

s32 Collision_GetType_80072214(s32 id) {
    CollisionNode *base = D_800BBE60_collisionNodes;
    CollisionNode *p = &base[(s16)id];
    if (p->owner != 0) id = p->owner->collNode;
    else id = (s16)id;
    if ((u32)id > 0x100) return -2;
    return D_800BBE60_collisionNodes[id].type;
}

CollisionShape *Collision_AllocShape_80072280(void) {
    s32 i;
    s16 val;
    s16 *q;
    CollisionShape *p;

    i = 0;
    val = 1;
    p = D_800BD260_hitShapes;
    q = D_800BEE60_hitShapeUsed;

    while (i < 0x80) {
        i++;

        if (*q < 0) {
            *q = val;
            Collision_ClearShape_800722EC(p);
            return p;
        }

        p++;
        q++;
    }

    return 0;
}

s32 Collision_ClearShape_800722EC(CollisionShape *shape) {
    shape->x = 0;
    shape->y = 0;
    shape->z = 0;
    shape->moveX = 0;
    shape->moveY = 0;
    shape->moveZ = 0;
    shape->radius = 0;
    shape->height = 0;
    shape->attack = 0;
    shape->flags = 0;
    shape->life = 0;
    shape->contact = 0;
    shape->unk30 = 0;
    shape->dir.vz = 0;
    shape->dir.vy = 0;
    shape->dir.vx = 0;
    return 0;
}

s32 Collision_FreeShape_80072334(CollisionShape *shape) {
    s32 i;
    s16 val;
    s16 *q;
    CollisionShape *p;

    i = 0;
    val = -1;
    q = D_800BEE60_hitShapeUsed;
    p = D_800BD260_hitShapes;

    while (i < 0x80) {
        i++;

        if (p == shape) {
            *q = val;
            Collision_ClearShape_800722EC(p);
            return 0;
        }

        q++;
        p++;
    }

    return -1;
}

s32 Collision_MemoAdd_80072394(s16 id, s32 key) {
    s32 i;

    for (i = 0; i < 0x10; i++) {
        if (D_800BEF60_collisionMemo[i].kind < 0) {
            D_800BEF60_collisionMemo[i].kind = id;
            D_800BEF60_collisionMemo[i].age = 0;
            D_800BEF60_collisionMemo[i].seen = 1;
            D_800BEF60_collisionMemo[i].key = key;
            return 0;
        }
    }

    return -1;
}

s32 Collision_MemoIsNew_800723E0(s16 id, s32 key) {
    s32 i;

    for (i = 0; i < 0x10; i++) {
        if (D_800BEF60_collisionMemo[i].kind >= 0) {
            if (id == D_800BEF60_collisionMemo[i].kind) {
                if (key == D_800BEF60_collisionMemo[i].key) {
                    D_800BEF60_collisionMemo[i].seen++;
                    return 0;
                }
            }
        }
    }

    return 1;
}

s32 Collision_MemoAge_80072448(void) {
    s32 i;

    for (i = 0; i < 0x10; i++) {
        if (D_800BEF60_collisionMemo[i].kind >= 0) {
            if (D_800BEF60_collisionMemo[i].seen == 0) {
                D_800BEF60_collisionMemo[i].kind = -1;
                D_800BEF60_collisionMemo[i].age = 0;
                D_800BEF60_collisionMemo[i].seen = 0;
                D_800BEF60_collisionMemo[i].key = 0;
            } else {
                D_800BEF60_collisionMemo[i].age++;
            }
        }
    }

    return 0;
}

s32 Collision_MemoClearSeen_800724B4(void) {
    s32 i;

    i = 0xF;
    do {
        D_800BEF60_collisionMemo[i].seen = 0;
        i -= 1;
    } while (i >= 0);

    return -1;
}

// ---- The per-frame update ------------------------------------------------

s32 Collision_Update_800724DC(void) {
    CollisionNode *n;
    CollisionNode *next;
    CollisionShape *o;
    Game *g;
    s32 i;
    s32 t;

    if (D_800EC2A0_player.state == PLAYER_STATE_PIT_FALL) {
        D_800EC2A0_player.posX += D_800EC2A0_player.moveX;
        D_800EC2A0_player.posY += D_800EC2A0_player.moveY;
        D_800EC2A0_player.posZ += D_800EC2A0_player.moveZ;
        return 0;
    }

    n = D_800B21B8_collisionHead;
    D_800B21A4_collisionObjTests = 0;
    g = &D_800EC410_game;
    g->floorIgnoreObj = -1;

    for (i = g->roomObjCount - 1; i >= 0; i--) {
        g->roomObjs[i].contact = -1;
    }

    Collision_MemoClearSeen_800724B4();

    for (; n != 0; n = next) {
        o = n->shape;
        t = n->type;
        next = n->next;

        switch (t) {
        case 6:
        case 7:
        case COLLISION_NET:
        case COLLISION_PUNCH_ARM:
        case COLLISION_PUNCH_FIST:
        case COLLISION_RACE_GOAL_MONKEY:
        case COLLISION_RACE_GOAL_SPIKE:
        case COLLISION_RING:
        case COLLISION_PLAYER_SHOT:
            if (o->life == 0) {
                Collision_FreeShape_80072334(o);
                Collision_Remove_80072078(o);
            }
            break;
        }

        o->contact = 0;
    }

    for (n = D_800B21B8_collisionHead; n != 0; n = next) {
        D_800B21AC_collisionKind = n->type;
        o = n->shape;
        next = n->next;

        switch (n->type) {
        case COLLISION_PLAYER:
            *D_800B2198_collisionPrev = *o;
            D_800B21A8_segmentObj = D_800B21AA_climbObj = -1;

            if (D_800F4410_gameHi.playerMode == PLAYER_MODE_SPECTER_RIDE) {
                Collision_GatherNearby_800730AC(COLLISION_PLAYER, o);
                break;
            }

            if (D_800F4410_gameHi.playerMode == PLAYER_MODE_SEGMENT) {
                D_800B21A8_segmentObj = o->floorObj;
            } else if (D_800F4410_gameHi.playerMode == PLAYER_MODE_CLIMB) {
                D_800B21AA_climbObj = o->floorObj;
                o->moveZ = 0;
                o->moveX = 0;
            }

            o->floorObj = -1;
            Tank_EngineSound_80072C48(o);
            Collision_ClampFallToGround_80072D88(o);
            Collision_ReturnZero_80072E24(o);
            Collision_GatherNearby_800730AC(COLLISION_PLAYER, o);
            Collision_MoveVertical_80072E2C(o, n->type, Collision_PushOut_800734B0(n->type, o));
            Player_TryLedgeGrab_80063F24();
            Collision_FindObjUnder_80079328((struct FindPos *)o, 1);
            break;
        case COLLISION_RC_CAR:
            *D_800B2198_collisionPrev = *o;
            o->floorObj = -1;
            RCCar_EngineSound_80072A74(o);
            Collision_ClampFallToGround_80072D88(o);
            Collision_ReturnZero_80072E24(o);
            Collision_GatherNearby_800730AC(COLLISION_RC_CAR, o);
            Collision_MoveVertical_80072E2C(o, n->type, Collision_PushOut_800734B0(n->type, o));
            Collision_FindObjUnder_80079328((struct FindPos *)o, 2);
            break;
        case COLLISION_NET_TARGET:
        case 4:
        case 5:
            Collision_PushBodies_8007780C(n);
            break;
        case 6:
        case 7:
        case COLLISION_PUNCH_ARM:
        case COLLISION_PUNCH_FIST:
            Collision_GatherNearby_800730AC(n->type, o);
        case COLLISION_NET:
        case COLLISION_RACE_GOAL_MONKEY:
        case COLLISION_RACE_GOAL_SPIKE:
            Collision_UpdateAttack_800780E8(n->type, n);
            o->life--;
            break;
        case COLLISION_ITEM:
            if (D_800F4410_gameHi.freezeFlags == 0 && D_800EC388_playerCookies > 0) {
                Item_CheckPickup_80078918(n->type, n);
            }
            break;
        case 10:
        case 11:
            break;
        case COLLISION_RING:
            Collision_RingVsPlayer_80077D78(n->type, n);
            o->life--;
            break;
        case COLLISION_PLAYER_SHOT:
            Collision_SphereVsBodies_80077F48(n->type, n);
            o->life--;
            break;
        }

        o->x = o->x < -(((s16)D_800EC060_roomGrid.w - 1) << 8) ? -(((s16)D_800EC060_roomGrid.w - 1) << 8) : (o->x > (((s16)D_800EC060_roomGrid.w - 1) << 8) ? (((s16)D_800EC060_roomGrid.w - 1) << 8) : o->x);
        o->z = o->z < -(((s16)D_800EC060_roomGrid.d - 1) << 8) ? -(((s16)D_800EC060_roomGrid.d - 1) << 8) : (o->z > (((s16)D_800EC060_roomGrid.d - 1) << 8) ? (((s16)D_800EC060_roomGrid.d - 1) << 8) : o->z);
    }

    Collision_MemoAge_80072448();
    D_800B2210_groundQueryCount = 0;
    return 0;
}

// ---- Engine sounds -------------------------------------------------------

s32 Pause_StopSounds_8007298C(void) {
    if (D_800B21B0_rcCarEngineSe.playing != 0) {
        Sound_StopSE_80088144(SE_RC_CAR_ENGINE, D_800B21B0_rcCarEngineSe.handle);
        D_800B21B0_rcCarEngineSe.playing = 0;
    }

    if (D_800B21B4_tankEngineSe.playing != 0) {
        Sound_StopSE_80088144(0xAD, D_800B21B4_tankEngineSe.handle);
        D_800B21B4_tankEngineSe.playing = 0;
    }

    if (D_800EC410_game.stage == STAGE_SPECTER_LAND_D) {
        func_8013FB20(0);
    }

    Sound_SetLoopsAudible_80086860(0);
    return 0;
}

s32 Pause_ResumeSounds_80072A2C(void) {
    if (D_800EC410_game.stage == STAGE_SPECTER_LAND_D) {
        func_8013FB20(1);
    }

    Sound_SetLoopsAudible_80086860(1);
    return 0;
}

s32 RCCar_EngineSound_80072A74(CollisionShape *car) {
    Vec3u pos;
    s32 dx;
    s32 dz;
    s32 sum;
    s16 val;

    dx = car->moveX;
    dz = car->moveZ;

    if (dx < 0) {
        dx = -dx;
    }

    if (dz < 0) {
        dz = -dz;
    }

    if ((s16) (dx + dz) < 3) {
        if (D_800B21B0_rcCarEngineSe.playing != 0) {
            Sound_StopSE_80088144(SE_RC_CAR_ENGINE, D_800B21B0_rcCarEngineSe.handle);
            pos.x = *(u16 *)&car->x;
            pos.y = *(u16 *)&car->y;
            pos.z = *(u16 *)&car->z;
            Sound_PlaySEAt_80087AF8(SE_RC_CAR_ENGINE_STOP, &pos);
            D_800B2214_rcCarEnginePitch = 0xD00;
            D_800B21B0_rcCarEngineSe.playing = 0;
            D_800B2218_rcCarPrevSpeedSq = 0;
        }

        return 0;
    }

    if (D_800B21B0_rcCarEngineSe.playing == 0) {
        D_800B21B0_rcCarEngineSe.handle = Sound_PlayLooped_800879B8(1, SE_RC_CAR_ENGINE);
        D_800B21B0_rcCarEngineSe.playing = 1;
    }

    pos.x = *(u16 *)&car->x;
    pos.y = *(u16 *)&car->y;
    pos.z = *(u16 *)&car->z;
    Sound_SetSEPosVolume_80087C0C(SE_RC_CAR_ENGINE, D_800B21B0_rcCarEngineSe.handle, 0x1000, &pos);
    sum = car->moveX * car->moveX + car->moveZ * car->moveZ;
    val = D_800B2214_rcCarEnginePitch + (sum - D_800B2218_rcCarPrevSpeedSq);
    if (val >= 0x2000) {
        val = 0x1FFF;
    }

    if (val < 0) {
        val = 0;
    }

    if (D_800B2214_rcCarEnginePitch != val) {
        Sound_SetSEPitch_80087D00(SE_RC_CAR_ENGINE, D_800B21B0_rcCarEngineSe.handle, val);
    }

    D_800B2214_rcCarEnginePitch = val;
    D_800B2218_rcCarPrevSpeedSq = (s16) sum;
    return 0;
}

// Tank engine (twin of RCCar_EngineSound): in player mode 1 (riding the tank), keeps looping SE 0xAD while it moves or either stick's Y axis is off centre (D_800E5480_padStick & 0xFF00FF00) and rumbles every third frame; stops the loop otherwise. Collision_Update type 1.
s32 Tank_EngineSound_80072C48(CollisionShape *shape) {
    if (D_800EC410_game.playerMode == PLAYER_MODE_TANK) {
        if (D_800B221E_tankRumbleTimer == 0) {
            D_800B221C_tankRumble = 0x6E;
            D_800B221E_tankRumbleTimer = 2;
        } else {
            D_800B221C_tankRumble = 0;
            D_800B221E_tankRumbleTimer = D_800B221E_tankRumbleTimer - 1;
        }

        if (shape->moveX != 0 || shape->moveZ != 0 || (D_800E5480_padStick & 0xFF00FF00) != 0) {
            // jump past the stop path; nesting the play path here or re-testing the mode
            // compiles differently -- needed for the byte match
            goto play;
        }
    }

    if (D_800B21B4_tankEngineSe.playing != 0) {
        Sound_StopSE_80088144(0xAD, D_800B21B4_tankEngineSe.handle);
        D_800B21B4_tankEngineSe.playing = 0;
    }

    D_800B221E_tankRumbleTimer = 0;
    D_800B221C_tankRumble = 0;
    return 0;
play:
    if (D_800B21B4_tankEngineSe.playing == 0) {
        D_800B21B4_tankEngineSe.handle = Sound_PlayLooped_800879B8(0, 0xAD);
        D_800B21B4_tankEngineSe.playing = 1;
    }

    if (D_800B221C_tankRumble > 0) {
        Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, D_800B221C_tankRumble, D_800B221E_tankRumbleTimer);
    }

    return 0;
}

// ---- Moving against the ground -------------------------------------------

s32 Collision_ClampFallToGround_80072D88(CollisionShape *shape) {
    s32 dy;

    if (shape->moveY < 0x20) {
        return 0;
    }

    for (dy = 0x20; ; dy += 0x20) {
        if ((shape->moveY - dy) < 0) {
            return 0;
        }

        if (Ground_GetHeight_80043420(shape->x + shape->moveX, shape->y + dy, shape->z + shape->moveZ) < (shape->y + dy)) {
            shape->moveY = dy;
            return 0;
        }
    }
}

// Empty stub returning 0, called with the shape for types 1 and 2 by Collision_Update.
int Collision_ReturnZero_80072E24(CollisionShape *shape) {
    return 0;
}

s32 Collision_MoveVertical_80072E2C(CollisionShape *shape, s32 ownerType, s32 pushY) {
    #ifdef APE_NATIVE
    GroundHit *groundInfo = (GroundHit *)((uintptr_t)psx_scratchpad + 0x3F0);
    #else
    GroundHit *groundInfo = (GroundHit *)0x1F8003F0;
    #endif
    #ifdef APE_NATIVE
    MoveScratch *scratch = (MoveScratch *)((uintptr_t)psx_scratchpad + 0xF0);
    #else
    MoveScratch *scratch = (MoveScratch *)0x1F8000F0;
    #endif
    Vec3s pos;
    s32 ground;
    s32 y;
    s32 dy;
    u16 surface;

    D_800EC410_game.skipAreaFloor = 1;
    ground = Ground_GetHeight_80043420(shape->x, (shape->y + shape->moveY) - (shape->height / 2), shape->z);
    scratch->unkC = ground;
    y = shape->y;
    dy = shape->moveY;
    if (ground < y + dy) {
        shape->moveY = ground - y;
        shape->y = scratch->unkC;
    } else {
        shape->y = y + (dy + pushY);
    }

    if (shape->y - D_800B2198_collisionPrev->y < -0xFF) {
        shape->x = D_800B2198_collisionPrev->x;
        shape->y = D_800B2198_collisionPrev->y;
        shape->z = D_800B2198_collisionPrev->z;
        shape->moveZ = 0;
        shape->moveX = 0;
        shape->moveY = D_800B2198_collisionPrev->moveY;

        if (ownerType == 1) {
            surface = 0;

            if (groundInfo->source == ownerType) {
                surface = groundInfo->shape & 0xFF;
            }

            if (shape->contact != 0 && (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_DEATH &&
                D_800EC2A0_player.state != PLAYER_STATE_DEATH_END && D_800EC2A0_player.state != PLAYER_STATE_DROWN_END &&
                D_800EC2A0_player.state != PLAYER_STATE_PIT_FALL && surface != 0x24 && surface != 0x25 &&
                D_800EC410_game.room != ROOM_BUILDC2) {
                if (D_800EC410_game.stage != STAGE_TRAINING) {
                    Player_Damage_8005E720(5);
                } else {
                    Player_SetState_80064268(PLAYER_STATE_DEATH);

                    if (D_800EC410_game.frame & 1) {
                        Cd_PlayXA_80011F6C(0xD);
                    } else {
                        Cd_PlayXA_80011F6C(0xF);
                    }
                }
            }
        } else if (ownerType == 2) {
            RCCar_Remove_8009954C();
            Sound_PlaySE_800878D0(0x79);
            pos.x = D_800F5AE0_rcCar.posX;
            pos.y = D_800F5AE0_rcCar.posY;
            pos.z = D_800F5AE0_rcCar.posZ;
            Effect_Spawn_80069918(EFFECT_EXPLOSION, &pos);
        }
    }

    return 0;
}

// Seen in game (Ancient Plain): a write watchpoint at 0x800EC2C8 reached this
// function with s0=0x800EC2C4. The idle control hit 0x80072EE0 (the
// shape->y = scratch->unkC store); an R1 jump also hit 0x80072EEC (the
// y + dy + pushY assignment). This supports a vertical-position role for this
// invocation, not a name for the whole function or every caller.

s32 Collision_GatherNearby_800730AC(s16 ownerType, CollisionShape *pos) {
    s16 i;
    s16 y;
    s32 quad;
    s32 t;
    GroundNode *node;

    D_800B2190_collisionProbes[0].x = pos->x;
    y = pos->y;
    D_800B2190_collisionProbes[0].y = y;

    if (pos->moveY > 0) {
        D_800B2190_collisionProbes[0].y = y + pos->moveY;
    }

    D_800B2190_collisionProbes[0].z = pos->z;

    for (i = 1; i < 8; i++) {
        D_800B2190_collisionProbes[i].x = D_800B2190_collisionProbes[0].x;
        D_800B2190_collisionProbes[i].y = D_800B2190_collisionProbes[0].y;

        if (i >= 4) {
            D_800B2190_collisionProbes[i].y -= 0x200;
        }

        D_800B2190_collisionProbes[i].z = D_800B2190_collisionProbes[0].z;
    }

    quad = ((((pos->x + D_800EC410_game.gridHalfX) % 512 - 256) >> 31) & 2) | (((pos->z + D_800EC410_game.gridHalfZ) % 512 - 256) < 0);
    switch (quad) {
    case 0:
        Collision_OffsetProbes_8007343C(0x200, 0x200);
        break;
    case 1:
        Collision_OffsetProbes_8007343C(0x200, -0x200);
        break;
    case 2:
        Collision_OffsetProbes_8007343C(-0x200, 0x200);
        break;
    case 3:
        Collision_OffsetProbes_8007343C(-0x200, -0x200);
        break;
    }

    for (i = 7; i >= 0; i--) {
        node = Ground_FindNode_8004F708((s16 *)&D_800B2190_collisionProbes[i]);
        D_800B2190_collisionProbes[i].node = node;
        if (node != 0) {
            D_800B2190_collisionProbes[i].sizeX = node->sizeX;
            D_800B2190_collisionProbes[i].sizeY = node->sizeY;
            D_800B2190_collisionProbes[i].sizeZ = node->sizeZ;
            t = node->x;
            D_800B2190_collisionProbes[i].x = (t << 9) - D_800EC410_game.gridHalfX + 0x100;
            t = node->y;
            D_800B2190_collisionProbes[i].y = -(t << 9);
            t = node->z;
            D_800B2190_collisionProbes[i].z = (t << 9) - D_800EC410_game.gridHalfZ + 0x100;
        }
    }

    for (i = D_800EC410_game.roomObjCount - 1; i >= 0; i--) {
        D_800B21A0_collisionSkip[i] = 0;

        if (D_800EC410_game.roomObjs[i].flags & ROOMOBJ_FLAG_NO_COLLISION) {
            D_800B21A0_collisionSkip[i] = 1;
        } else if (D_800EC410_game.roomObjs[i].kind != 14) {
            if (ownerType == COLLISION_PLAYER && D_800EC410_game.roomObjs[i].kind == ROOMOBJ_KIND_PUSH_BLOCK) {
                D_800EC410_game.roomObjs[i].unk32 = -1;
            }

            if (Collision_BoxOutOfRange_80073B00(&D_800EC410_game.roomObjs[i], (VECTOR *)pos)) {
                D_800B21A0_collisionSkip[i] = 1;
            }
        }
    }

    return 0;
}

// Offsets grid probes 1-6 in D_800B2190_collisionProbes (0x10 bytes each) by ±0x200: z of 1 and 4, x of 3 and 6, both of 2 and 5; probes 0 and 7 stay put. Collision_GatherNearby then samples the quadrant's neighbouring cells.
s32 Collision_OffsetProbes_8007343C(s32 dx, s32 dz) {
    D_800B2190_collisionProbes[1].z += dz;
    D_800B2190_collisionProbes[2].z += dz;
    D_800B2190_collisionProbes[2].x += dx;
    D_800B2190_collisionProbes[3].x += dx;
    D_800B2190_collisionProbes[4].z += dz;
    D_800B2190_collisionProbes[5].z += dz;
    D_800B2190_collisionProbes[5].x += dx;
    D_800B2190_collisionProbes[6].x += dx;
    return 0;
}

s32 Collision_PushOut_800734B0(s32 ownerType, CollisionShape *o) {
    #ifdef APE_NATIVE
    s32 *q = (s32 *)((uintptr_t)psx_scratchpad + 0xF0);
    #else
    s32 *q = (s32 *)0x1F8000F0;
    #endif
    #ifdef APE_NATIVE
    PushResult *res = (PushResult *)((uintptr_t)psx_scratchpad + 0x100);
    #else
    PushResult *res = (PushResult *)0x1F800100;
    #endif
    #ifdef APE_NATIVE
    s32 *acc = (s32 *)((uintptr_t)psx_scratchpad + 0x118);
    #else
    s32 *acc = (s32 *)0x1F800118;
    #endif
    SVECTOR sv;
    u32 flags;
    s16 i;
    s32 maxv;
    RoomObj *obj;
    s32 (**fp1)(CollisionProbe *, s32 *, s32 *);
    CollisionProbe *ent;
    s32 (**fp2)(RoomObj *, s32 *, s32 *);
    s32 z;
    u16 objKind;

    flags = 0;
    maxv = 0;
    z = 0;
    acc[0] = 0;
    o->x += o->moveX;
    o->z += o->moveZ;
    acc[2] = 0;
    acc[1] = 0;
    D_800B21A6_collisionCurObj = -0x3E7;
    q[0] = o->radius;
    q[2] = o->height;

    for (i = 0; i < 8; i++) {
        if (D_800B2190_collisionProbes[i].node == 0) {
            continue;
        }

        *(long *)&D_800B2194_collisionPos->x = o->x + acc[0];
        { s32 *t = &D_800B2194_collisionPos->y; *t = o->y + o->moveY + acc[1]; }
        D_800B2194_collisionPos->z = o->z + acc[2];
        q[1] = (s16)D_800B2190_collisionProbes[i].node->shape;
        fp1 = (s32 (**)(CollisionProbe *, s32 *, s32 *))((u8 *)D_800B21C0_gridShapeFns + ((D_800B2190_collisionProbes[i].node->shape & 0xF000) >> 10));
        *(s32 *)res = 0;
        ent = &D_800B2190_collisionProbes[i];
        res->r5 = 0;
        res->r4 = 0;
        res->r3 = 0;
        res->r2 = 0;
        res->r1 = 0;

#ifdef APE_NATIVE
        if (!*fp1 || (*fp1)(ent, q, (s32 *)res) == 0) {
#else
        if ((*fp1)(ent, q, (s32 *)res) == 0) {
#endif
            continue;
        }

        if (i == 7) {
            o->moveY += res->r3;

            if (res->r3 != 0) {
                // goto, not an inline block + continue: that shifts the register allocation -- needed for the byte match
                goto maxcheck;
            }
        }

        acc[2] += res->r2;
        acc[0] += res->r0;
        flags = D_800B2190_collisionProbes[i].node->surface | 0xA0000000;
        continue;
    maxcheck:
        if (maxv < res->r3) {
            maxv = res->r3;
        }
    }

    for (i = D_800EC410_game.roomObjCount - 1; i >= 0; i--) {
        D_800B21A6_collisionCurObj = i;

        if (D_800B21A0_collisionSkip[i] != 0) {
            continue;
        }

        D_800B21A4_collisionObjTests++;
        *(long *)&D_800B2194_collisionPos->x = o->x + acc[0];
        { s32 *t = &D_800B2194_collisionPos->y; *t = o->y + o->moveY + acc[1]; }
        D_800B2194_collisionPos->z = o->z + acc[2];
        q[1] = D_800EC410_game.roomObjs[i].shape;
        fp2 = (s32 (**)(RoomObj *, s32 *, s32 *))((u8 *)D_800B21E8_objShapeFns + ((D_800EC410_game.roomObjs[i].shape & 0xF000) >> 10));
        res->r0 = 0;
        res->r5 = 0;
        res->r4 = 0;
        res->r3 = 0;
        res->r2 = 0;
        res->r1 = 0;

#ifdef APE_NATIVE
        if (!*fp2 || (*fp2)(&D_800EC410_game.roomObjs[i], q, (s32 *)res) == 0) {
#else
        if ((*fp2)(&D_800EC410_game.roomObjs[i], q, (s32 *)res) == 0) {
#endif
            continue;
        }

        if (z < res->r3 &&
            Collision_TopInOrSpansHeight_80073A5C(D_800B2194_collisionPos->y, o->height, D_800EC410_game.roomObjs[i].y + res->r4, D_800EC410_game.roomObjs[i].sizeY + res->r5)) {
            o->moveY += res->r3;
        } else {
            acc[0] += res->r0;
            acc[2] += res->r2;
        }

        obj = (RoomObj *)(i * 56 + PTOI(s32, D_800EC410_game.roomObjs));
        objKind = obj->kind;
        flags = obj->surface | 0xA0000000;

        if ((u8)objKind == ROOMOBJ_KIND_PUSH_BLOCK) {
            flags |= 0x08000000;
        }

        if (objKind == ROOMOBJ_KIND_PUSH_BLOCK) {
            obj->unk32 = (u16)o->node;
            o->contact = flags | 0xA0000000;
        }
    }

    o->x += acc[0];
    o->z += acc[2];

    if (acc[0] != 0 || acc[2] != 0 || flags != 0) {
        // ownerType 2 pushed more than 0x60 on x or z: RCCar_Remove, SE 0x79 and effect 0x102 at the car
        if (ownerType == 2 && (abs(acc[0]) >= 0x61 || abs(acc[2]) >= 0x61)) {
            acc[2] = 0;
            acc[0] = 0;
            RCCar_Remove_8009954C();
            Sound_PlaySE_800878D0(0x79);
            sv.vx = D_800F5AE0_rcCar.posX;
            sv.vy = D_800F5AE0_rcCar.posY;
            sv.vz = D_800F5AE0_rcCar.posZ;
            Effect_Spawn_80069918(EFFECT_EXPLOSION, &sv);
        }

        o->contact = flags;

        if (acc[0] != 0) {
            o->moveX += acc[0];
        }

        if (acc[2] != 0) {
            o->moveZ += acc[2];
        }
    }

    if (maxv < z) return z;
    return maxv;
}

// Vertical-range test; Collision_PushOut uses it to choose between pushing along y (o->vy += res->r3) and along x/z (the acc[0]/acc[2] accumulators).
s32 Collision_TopInOrSpansHeight_80073A5C(s16 y, s16 height, s16 objY, s16 objSizeY) {
    if (y - height < objY && objY - objSizeY < y - height) {
        if (objY - objSizeY < y) {
            return 1;
        }
    } else if (y - height < objY - objSizeY) {
        if (objY < y) {
            return 1;
        }
    }

    return 0;
}

s32 Collision_BoxOutOfRange_80073B00(RoomObj *box, VECTOR *pos) {
    if ((box->x - pos->vx < 0 ? pos->vx - box->x : box->x - pos->vx) < box->sizeX + 512 &&
        (box->y - pos->vy < 0 ? pos->vy - box->y : box->y - pos->vy) < box->sizeY + 512 &&
        (box->z - pos->vz < 0 ? pos->vz - box->z : box->z - pos->vz) < box->sizeZ + 512) {
        return 0;
    }

    return -1;
}

int Collision_InsideBoxXZ_80073BC4(Vec3i *p, RoomObj *b)
{
    if (p->x <= b->x + b->sizeX &&
        p->x >= b->x - b->sizeX &&
        p->z <= b->z + b->sizeZ &&
        p->z >= b->z - b->sizeZ) {
        return 1;
    }

    return 0;
}

// ---- Shape tests ---------------------------------------------------------

#define ABS(x) (((x) < 0) ? -(x) : (x))

s32 Collision_ShapeBox_80073C28(RoomObj *box, ShapeQueryHalves *query, s32 *out) {
    s16 w;
    s16 d;
    s32 dx;
    s32 dz;
    s16 side;

    switch (query->subShape) {
    case 0x3C:
        box->z -= box->sizeZ;
        break;
    case 0x3D:
        box->x -= box->sizeX;
        break;
    case 0x3E:
        box->z += box->sizeZ;
        break;
    case 0x3F:
        box->x += box->sizeX;
        break;
    }

    if (box->sizeX == 0) {
        box->sizeX = 1;
    }

    w = box->sizeX + query->radius;
    d = box->sizeZ + query->radius;

    if (box->x + w < D_800B2194_collisionPos->x || D_800B2194_collisionPos->x < box->x - w
        || box->z + d < D_800B2194_collisionPos->z || D_800B2194_collisionPos->z < box->z - d) {
        return 0;
    }

    if (Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, query->height, box->y, box->sizeY) != 0) {
        dx = D_800B2194_collisionPos->x - box->x;
        dz = D_800B2194_collisionPos->z - box->z;
        if (ABS(dx) > box->sizeX && ABS(dz) > box->sizeZ) {
            dx = (dx > box->sizeX) ? dx - box->sizeX : dx + box->sizeX;
            dz = (dz > box->sizeZ) ? dz - box->sizeZ : dz + box->sizeZ;
            side = ((dx < dz) << 1) | (-dx < dz);
        } else {
            side = ((dx * box->sizeZ / box->sizeX < dz) << 1) | (dx * -box->sizeZ / box->sizeX < dz);
        }

        if (side == 0 || side == 3) {
            out[2] = box->z - D_800B2194_collisionPos->z;
            out[2] = (D_800B2194_collisionPos->z < box->z) ? out[2] - d : out[2] + d;
        } else if (side == 1 || side == 2) {
            out[0] = box->x - D_800B2194_collisionPos->x;
            out[0] = (D_800B2194_collisionPos->x < box->x) ? out[0] - w : out[0] + w;
        }

        if (D_800B2194_collisionPos->y - query->height < box->y && box->y - box->sizeY < D_800B2194_collisionPos->y) {
            if (Collision_InsideBoxXZ_80073BC4(D_800B2194_collisionPos, box) && Collision_InsideBoxXZ_80073BC4((Vec3i *)D_800B2198_collisionPrev, box)) {
                out[3] = box->y - (D_800B2194_collisionPos->y - query->height);
            }
        }

        return 1;
    }

    return 0;
}

#undef ABS

// Collision shape 2 (both tables): box whose top height comes from the sub-type's profile function (D_800AF260_groundShapes through Ground_TestShape_8004F8A4; sub-types 0x40-0x43 and 7-10 special-cased).
s32 Collision_ShapeProfiledBox_80074034(RoomObj *box, ShapeQuery *query, s32 *out) {
    #ifdef APE_NATIVE
    s32 *top = (s32 *)((uintptr_t)psx_scratchpad + 0x124);
    #else
    s32 *top = (s32 *)0x1F800124;
    #endif
    #ifdef APE_NATIVE
    s32 *pos = (s32 *)((uintptr_t)psx_scratchpad + 0x134);
    #else
    s32 *pos = (s32 *)0x1F800134;
    #endif
    s16 w;
    s16 d;
    s32 flags;
    s16 i;
    s32 dx;
    s32 dz;
    s32 a;
    s16 side;
    Vec3i *p;

    flags = query->shape;
    w = box->sizeX + query->radius;
    d = box->sizeZ + query->radius;

    if (D_800B2194_collisionPos->x > box->x + w || box->x - w > D_800B2194_collisionPos->x ||
        D_800B2194_collisionPos->z > box->z + d || box->z - d > D_800B2194_collisionPos->z) {
        return 0;
    }

    for (i = 0; i < 3; i++) {
        pos[i] = ((s32 *)D_800B2194_collisionPos)[i];
    }

    if (D_800B2194_collisionPos->x >= box->x + box->sizeX) {
        pos[0] = box->x + box->sizeX - 1;
    } else if (D_800B2194_collisionPos->x <= box->x - box->sizeX) {
        pos[0] = box->x - box->sizeX + 1;
    }

    if (D_800B2194_collisionPos->z >= box->z + box->sizeZ) {
        pos[2] = box->z + box->sizeZ - 1;
    } else if (D_800B2194_collisionPos->z <= box->z - box->sizeZ) {
        pos[2] = box->z - box->sizeZ + 1;
    }

    if (Ground_TestShape_8004F8A4(flags & 0xFF, box, (Vec3i *)pos, (struct ShapeSpan *)top) != 0) {
        if (Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, query->height, top[0], top[1]) == 0) {
            return 0;
        }

        p = D_800B2194_collisionPos;
        dx = p->x - box->x;
        dz = p->z - box->z;
        side = ((dx * box->sizeZ / box->sizeX < dz) << 1) | (dx * -box->sizeZ / box->sizeX < dz);
        if (side == 0 || side == 3) {
            out[2] = box->z - p->z;
            out[2] = (p->z < box->z) ? out[2] - d : out[2] + d;
        } else if (side == 1 || side == 2) {
            out[0] = box->x - D_800B2194_collisionPos->x;
            out[0] = (D_800B2194_collisionPos->x < box->x) ? out[0] - w : out[0] + w;
        }

        if ((u32)((flags & 0xFF) - 0x40) < 4) {
            if (D_800B2194_collisionPos->y - query->height < top[0] && top[0] - top[1] < D_800B2194_collisionPos->y) {
                if (Collision_InsideBoxXZ_80073BC4(D_800B2194_collisionPos, box) && Collision_InsideBoxXZ_80073BC4((Vec3i *)D_800B2198_collisionPrev, box)) {
                    out[3] = top[0] - (D_800B2194_collisionPos->y - query->height);
                }
            }
        } else {
            if (D_800B2194_collisionPos->y - query->height < top[0] && top[0] - top[1] < D_800B2194_collisionPos->y - query->height && top[0] < D_800B2194_collisionPos->y) {
                if (Collision_InsideBoxXZ_80073BC4(D_800B2194_collisionPos, box) && Collision_InsideBoxXZ_80073BC4((Vec3i *)D_800B2198_collisionPrev, box)) {
                    out[3] = top[0] - (D_800B2194_collisionPos->y - query->height);
                }
            }
        }

        if ((u32)((flags & 0xFF) - 7) < 4) {
            a = top[0];
        } else {
            a = top[0] - top[1];
        }

        if (D_800B2194_collisionPos->y - 0x60 < a) {
            if ((u32)((flags & 0xFF) - 0x40) < 4) {
                return 0;
            }

            if ((flags & 0xF00) == 0x800) {
                if (side == 3) return 0;
            } else if ((flags & 0xF00) == 0xC00) {
                if (side == 2) return 0;
            } else if ((flags & 0xF00) == 0x400) {
                if (side == 1) return 0;
            } else if (side == 0) {
                return 0;
            }
        }

        return 1;
    }

    return 0;
}

#define ABS(x) ((x) >= 0 ? (x) : -(x))

s32 Collision_ShapeDiagonal_800744FC(RoomObj *shape, ShapeQuery *query, s32 *out) {
    DiagonalDirs dirs;
    #ifdef APE_NATIVE
    s32 *foot = (s32 *)((uintptr_t)psx_scratchpad + 0x124);
    #else
    s32 *foot = (s32 *)0x1F800124;
    #endif
    s16 w;
    s16 d;
    s32 dist;
    s16 side;
    s32 dx;
    s32 dz;
    s16 q;
    s32 ax;
    s32 az;
    s32 ux;
    s32 uz;
    s32 e1, e3;

    dirs = D_800A5E64_diagonalDirs;
    w = shape->sizeX + query->radius;
    d = shape->sizeZ + query->radius;

    if (D_800B2194_collisionPos->x > shape->x + w || shape->x - w > D_800B2194_collisionPos->x ||
        D_800B2194_collisionPos->z > shape->z + d || shape->z - d > D_800B2194_collisionPos->z) {
        return 0;
    }

    if (Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, query->height, shape->y, shape->sizeY) == 0) {
        return 0;
    }

    dist = Collision_DiagonalDistance_80077518(query->shape, (VECTOR *)D_800B2194_collisionPos, (SVECTOR *)shape, (VECTOR *)foot);
    if (query->radius + 0x20 < dist) {
        return 0;
    }

    e1 = ABS(foot[0] - shape->x);
    // e3 is never read, but the assignment inside the test is needed for the byte match
    if (shape->sizeX + shape->sizeZ >= (e3 = e1 + ABS(foot[2] - shape->z))) {
        side = Collision_DiagonalOrient_800777AC(query->shape);
        dx = D_800B2194_collisionPos->x - shape->x;
        dz = D_800B2194_collisionPos->z - shape->z;
        q = ((dx * shape->sizeZ / shape->sizeX < dz) << 1) | (dx * -shape->sizeZ / shape->sizeX < dz);

        switch (side) {
        case 0:
            if (q == 0 || q == 2) {
                q = 4;
            }
            break;
        case 1:
            if (q == 2 || q == 3) {
                q = 4;
            }
            break;
        case 2:
            if (q == 1 || q == 3) {
                q = 4;
            }
            break;
        case 3:
            if (q == 0 || q == 1) {
                q = 4;
            }
            break;
        }

        if (dist == 0) {
            q = 4;
        }

        if (q == 0 || q == 3) {
            out[2] = shape->z - D_800B2194_collisionPos->z;
            out[2] = (D_800B2194_collisionPos->z < shape->z) ? out[2] - d : out[2] + d;
        } else if (q == 1 || q == 2) {
            out[0] = shape->x - D_800B2194_collisionPos->x;
            out[0] = (D_800B2194_collisionPos->x < shape->x) ? out[0] - w : out[0] + w;
        } else {
            ux = dirs.v[side].vx / 2048;
            uz = dirs.v[side].vz / 2048;
            ax = ABS(foot[0] - D_800B2194_collisionPos->x);
            az = ABS(foot[2] - D_800B2194_collisionPos->z);

            if (dist > 0) {
                out[0] = ux * (ax * (query->radius + 0x20) / dist - ax);
                out[2] = uz * (az * (query->radius + 0x20) / dist - az);
            } else if (dist == 0) {
                out[0] = ux * query->radius * 71 / 100;
                out[2] = uz * query->height * 71 / 100;
            } else {
                out[0] = ux * (ax * (query->radius + 0x20) / dist + ax);
                out[2] = uz * (az * (query->radius + 0x20) / dist + az);
            }
        }

        if (D_800B2194_collisionPos->y - query->height < shape->y && shape->y - shape->sizeY < D_800B2194_collisionPos->y) {
            if (Collision_InsideBoxXZ_80073BC4(D_800B2194_collisionPos, shape) && Collision_InsideBoxXZ_80073BC4((Vec3i *)D_800B2198_collisionPrev, shape) && dist < 0) {
                out[3] = shape->y - (D_800B2194_collisionPos->y - query->height);
            }
        }

        return 1;
    }

    return 0;
}

#undef ABS

s32 Collision_ShapeCylinder_80074C1C(RoomObj *cyl, ShapeQuery *query, s32 *out) {
    s32 r;
    s32 dist;
    s32 t;
    s32 l;
    s32 dx;
    s32 dz;
    s16 w;
    s16 d;
    Vec3i *P;

    r = query->radius;

    switch (query->shape & 0xFF) {
    case 0x36:
    case 0x44:
    case 0x4E:
    case 0x4F:
    case 0x50:
    case 0x51:
        dist = SquareRoot0((cyl->x - D_800B2194_collisionPos->x) * (cyl->x - D_800B2194_collisionPos->x) +
                             (cyl->z - D_800B2194_collisionPos->z) * (cyl->z - D_800B2194_collisionPos->z));

        if (dist == 0) {
            dist = 1;
        }

        if (D_800B2194_collisionPos->y < cyl->y - cyl->sizeY + 0x40) {
            return 0;
        }

        if (cyl->y < D_800B2194_collisionPos->y - query->height) {
            return 0;
        }

        r = cyl->sizeX * 75 / 1000;
        if (r < 0x40) {
            r = 0x40;
        }

        t = cyl->sizeX - dist;
        if (t >= 0 ? r < t : r < dist - cyl->sizeX) {
            return 0;
        }

        if ((u32)((query->shape & 0xFF) - 0x4E) < 4) {
            if (Ground_HalfPlaneGate_8004FF40(cyl, D_800B2194_collisionPos) == 0) {
                return 0;
            }
        }

        if (dist < cyl->sizeX) {
            dx = (cyl->sizeX - r) * (D_800B2194_collisionPos->x - cyl->x) * 100 / dist / 100;
            dz = (cyl->sizeX - r) * (D_800B2194_collisionPos->z - cyl->z) * 100 / dist / 100;
        } else {
            dx = (cyl->sizeX + r) * (D_800B2194_collisionPos->x - cyl->x) * 100 / dist / 100;
            dz = (cyl->sizeX + r) * (D_800B2194_collisionPos->z - cyl->z) * 100 / dist / 100;
        }

        out[0] = cyl->x + dx - D_800B2194_collisionPos->x;
        out[2] = cyl->z + dz - D_800B2194_collisionPos->z;
        return 1;
    case 0x3B:
    case 0x59:
        if (D_800EC410_game.playerMode == PLAYER_MODE_CLIMB) {
            if (D_800B21AA_climbObj == D_800B21A6_collisionCurObj && D_800B21AC_collisionKind == COLLISION_PLAYER) {
                D_800EC2F8_playerFloorObj = D_800B21A6_collisionCurObj;
            }
            break;
        }

        dist = SquareRoot0((cyl->x - D_800B2194_collisionPos->x) * (cyl->x - D_800B2194_collisionPos->x) +
                             (cyl->z - D_800B2194_collisionPos->z) * (cyl->z - D_800B2194_collisionPos->z));

        if (dist == 0) {
            dist = 1;
        }

        if (!(dist < r + cyl->sizeX)) {
            return 0;
        }

        if (Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, query->height, cyl->y, cyl->sizeY) == 0) {
            break;
        }

        if (D_800B21AC_collisionKind == COLLISION_PLAYER) {
            if ((query->shape & 0xFF) == 0x3B) {
                Player_SetClimb_80066E88(cyl->x, cyl->y, cyl->z, cyl->sizeX, cyl->sizeY, 1);
            } else {
                Player_SetClimb_80066E88(cyl->x, cyl->y, cyl->z, cyl->sizeX, cyl->sizeY, 0);
            }

            D_800EC2F8_playerFloorObj = D_800B21A6_collisionCurObj;
        }

        dx = (r + cyl->sizeX) * (D_800B2194_collisionPos->x - cyl->x) * 100 / dist / 100;
        dz = (r + cyl->sizeX) * (D_800B2194_collisionPos->z - cyl->z) * 100 / dist / 100;
        out[0] = cyl->x + dx - D_800B2194_collisionPos->x;
        out[2] = cyl->z + dz - D_800B2194_collisionPos->z;

        if (D_800B2194_collisionPos->y - query->height < cyl->y) {
            if (cyl->y - cyl->sizeY < D_800B2194_collisionPos->y) {
                if (Collision_InsideBoxXZ_80073BC4((Vec3i *)D_800B2198_collisionPrev, cyl) && dist < cyl->sizeX) {
                    out[3] = cyl->y - (D_800B2194_collisionPos->y - query->height);
                }
            }
        }

        return 2;
    case 0x46:
    case 0x47:
    case 0x48:
    case 0x49:
        return Collision_ShapeCurvedRamp_80076B28((RoomObj *)cyl, query, (ShapePush *)out);
    case 0x24:
    case 0x25:
        w = cyl->sizeX + query->radius;
        d = cyl->sizeZ + query->radius;

        if (D_800B2194_collisionPos->x > cyl->x + w || D_800B2194_collisionPos->x < cyl->x - w ||
            cyl->z + d < D_800B2194_collisionPos->z || D_800B2194_collisionPos->z < cyl->z - d) {
            return 0;
        }

        return Collision_ShapeLyingCylinder_80075690(cyl, (ShapeQueryHalves *)query, out);
    case 0x53:
        w = cyl->sizeX + query->radius;
        d = cyl->sizeZ + (s16)(query->radius + 0x100);

        if (D_800B2194_collisionPos->x > cyl->x + w || D_800B2194_collisionPos->x < cyl->x - w ||
            cyl->z + d < D_800B2194_collisionPos->z || D_800B2194_collisionPos->z < cyl->z - d) {
            return 0;
        }

        return Collision_ShapeLyingTube_80075AA0((RoomObj *)cyl, (ShapeQueryHalves *)query, out);
    case 0x54:
        w = cyl->sizeX + (s16)(query->radius + 0x100);
        d = cyl->sizeZ + query->radius;
        P = D_800B2194_collisionPos;

        if (cyl->x + w < D_800B2194_collisionPos->x || D_800B2194_collisionPos->x < cyl->x - w ||
            cyl->z + d < P->z || D_800B2194_collisionPos->z < cyl->z - d) {
            return 0;
        }

        return Collision_ShapeLyingTube_80075AA0((RoomObj *)cyl, (ShapeQueryHalves *)query, out);
    case 0x52:
        return Collision_ShapeSegment_80076EE0((SegmentEnds *)cyl, query, out);
    default:
        dist = SquareRoot0((cyl->x - D_800B2194_collisionPos->x) * (cyl->x - D_800B2194_collisionPos->x) +
                             (cyl->z - D_800B2194_collisionPos->z) * (cyl->z - D_800B2194_collisionPos->z));

        if (dist == 0) {
            dist = 1;
        }

        if (!(dist < r + cyl->sizeX)) {
            return 0;
        }

        if (Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, query->height, cyl->y, cyl->sizeY) == 0) {
            return 0;
        }

        l = r + cyl->sizeX;
        if (l > 0x1000) {
            dx = l * (D_800B2194_collisionPos->x - cyl->x) / dist;
            dz = l * (D_800B2194_collisionPos->z - cyl->z) / dist;
        } else {
            dx = l * (D_800B2194_collisionPos->x - cyl->x) * 100 / dist / 100;
            dz = l * (D_800B2194_collisionPos->z - cyl->z) * 100 / dist / 100;
        }

        out[0] = cyl->x + dx - D_800B2194_collisionPos->x;
        out[2] = cyl->z + dz - D_800B2194_collisionPos->z;

        if (D_800B2194_collisionPos->y - query->height < cyl->y) {
            if (cyl->y - cyl->sizeY < D_800B2194_collisionPos->y) {
                if (Collision_InsideBoxXZ_80073BC4((Vec3i *)D_800B2198_collisionPrev, cyl) && dist < cyl->sizeX) {
                    out[3] = cyl->y - (D_800B2194_collisionPos->y - query->height);
                }
            }
        }

        return 1;
    }

    return 0;
}

#define ABS(x) (((x) < 0) ? -(x) : (x))

s32 Collision_ShapeLyingCylinder_80075690(RoomObj *cyl, ShapeQueryHalves *query, s32 *out) {
    s16 w;
    s16 d;
    s32 r;
    s32 dx;
    s32 dz;
    s16 side;

    w = cyl->sizeX + query->radius;
    d = cyl->sizeZ + query->radius;

    if (query->subShape == 0x24) {
        if (ABS(cyl->z - D_800B2194_collisionPos->z) > cyl->sizeZ) {
            return 0;
        }

        r = SquareRoot0(cyl->sizeZ * cyl->sizeZ - (cyl->z - D_800B2194_collisionPos->z) * (cyl->z - D_800B2194_collisionPos->z));
    } else if (query->subShape == 0x53) {
        r = SquareRoot0(cyl->sizeZ * cyl->sizeZ - (cyl->z - D_800B2194_collisionPos->z) * (cyl->z - D_800B2194_collisionPos->z));
    } else if (query->subShape == 0x25) {
        if (ABS(cyl->x - D_800B2194_collisionPos->x) > cyl->sizeX) {
            return 0;
        }

        r = SquareRoot0(cyl->sizeX * cyl->sizeX - (cyl->x - D_800B2194_collisionPos->x) * (cyl->x - D_800B2194_collisionPos->x));
    } else {
        r = SquareRoot0(cyl->sizeX * cyl->sizeX - (cyl->x - D_800B2194_collisionPos->x) * (cyl->x - D_800B2194_collisionPos->x));
    }

    if (Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, query->height, cyl->y + r, r * 2) == 0) {
        return 0;
    }

    dx = D_800B2194_collisionPos->x - cyl->x;
    dz = D_800B2194_collisionPos->z - cyl->z;
    if (ABS(dx) > cyl->sizeX && ABS(dz) > cyl->sizeZ) {
        dx = (dx > cyl->sizeX) ? dx - cyl->sizeX : dx + cyl->sizeX;
        dz = (dz > cyl->sizeZ) ? dz - cyl->sizeZ : dz + cyl->sizeZ;
        side = ((dx < dz) << 1) | (-dx < dz);
    } else {
        side = ((dx * cyl->sizeZ / cyl->sizeX < dz) << 1) | (dx * -cyl->sizeZ / cyl->sizeX < dz);
    }

    if (side == 0 || side == 3) {
        out[2] = cyl->z - D_800B2194_collisionPos->z;
        out[2] = (D_800B2194_collisionPos->z < cyl->z) ? out[2] - d : out[2] + d;
    } else if (side == 1 || side == 2) {
        out[0] = cyl->x - D_800B2194_collisionPos->x;
        out[0] = (D_800B2194_collisionPos->x < cyl->x) ? out[0] - w : out[0] + w;
    }

    if (D_800B2194_collisionPos->y - query->height < cyl->y + r && cyl->y - r < D_800B2194_collisionPos->y) {
        if (Collision_InsideBoxXZ_80073BC4(D_800B2194_collisionPos, cyl) && Collision_InsideBoxXZ_80073BC4((Vec3i *)D_800B2198_collisionPrev, cyl)) {
            out[3] = cyl->y + r - (D_800B2194_collisionPos->y - query->height);
            out[5] = r;
            out[4] = r;
        }
    }

    return 1;
}

#undef ABS

// Cylinder sub-shapes 0x53/0x54 (from Collision_ShapeCylinder): with the mover inside the bore it pushes ACROSS the axis (0x53: axis x, z kept within cyl.z +- r; 0x54: axis z, x within cyl.x +- r; r = sqrt((radius - 0x100)^2 - height^2) - 0x40), otherwise falls back to Collision_ShapeLyingCylinder with the radius enlarged by 0x100.
s32 Collision_ShapeLyingTube_80075AA0(RoomObj *cyl, ShapeQueryHalves *shape, s32 *push) {
    #ifdef APE_NATIVE
    s32 *d = (s32 *)((uintptr_t)psx_scratchpad + 0x124);
    #else
    s32 *d = (s32 *)0x1F800124;
    #endif
    #ifdef APE_NATIVE
    s32 *r0 = (s32 *)((uintptr_t)psx_scratchpad + 0x130);
    #else
    s32 *r0 = (s32 *)0x1F800130;
    #endif
    #ifdef APE_NATIVE
    s32 *r1 = (s32 *)((uintptr_t)psx_scratchpad + 0x138);
    #else
    s32 *r1 = (s32 *)0x1F800138;
    #endif
    s16 buf[6];
    s32 type;
    s32 a;
    s32 b;
    s32 r;
    s16 i;

    type = shape->subShape;
    d[0] = D_800B2194_collisionPos->x - cyl->x;
    d[1] = D_800B2194_collisionPos->y - shape->height - cyl->y;
    d[2] = D_800B2194_collisionPos->z - cyl->z;
    Ground_LyingTubeHeight_800500F8(type, (struct GroundBox *)&cyl->sizeX, (Vec3i *)d, r1);
    d[0] = D_800B2194_collisionPos->x - cyl->x;
    d[1] = D_800B2194_collisionPos->y - cyl->y;
    d[2] = D_800B2194_collisionPos->z - cyl->z;
    Ground_LyingTubeHeight_800500F8(type, (struct GroundBox *)&cyl->sizeX, (Vec3i *)d, r0);

    if (type == 0x53) {
        d[0] = D_800B2194_collisionPos->x - cyl->x;
        d[1] = D_800B2194_collisionPos->y - shape->height - cyl->y;
        d[2] = D_800B2194_collisionPos->z - cyl->z;
        a = SquareRoot0(d[1] * d[1] + d[2] * d[2]);
        d[0] = D_800B2194_collisionPos->x - cyl->x;
        d[1] = D_800B2194_collisionPos->y - cyl->y;
        d[2] = D_800B2194_collisionPos->z - cyl->z;
        b = SquareRoot0(d[1] * d[1] + d[2] * d[2]);
        if (cyl->sizeZ - 0xC0 < a || cyl->sizeZ - 0xC0 < b) {
            // goto copy: the three misses share the fallback to the lying-cylinder test at the end; a copy of it at each miss changes the code; needed for the byte match
            goto copy;
        }

        r = SquareRoot0((cyl->sizeZ - 0x100) * (cyl->sizeZ - 0x100) - shape->height * shape->height) - 0x40;
        if (*r0 == *r1 && cyl->z - r < D_800B2194_collisionPos->z && D_800B2194_collisionPos->z < cyl->z + r) {
            return 0;
        }

        if (D_800B2194_collisionPos->z < cyl->z - r) {
            push[2] = (cyl->z - r) - D_800B2194_collisionPos->z;
        } else if (cyl->z + r < D_800B2194_collisionPos->z) {
            push[2] = (cyl->z + r) - D_800B2194_collisionPos->z;
        }
    } else if (type == 0x54) {
        d[0] = D_800B2194_collisionPos->x - cyl->x;
        d[1] = D_800B2194_collisionPos->y - shape->height - cyl->y;
        d[2] = D_800B2194_collisionPos->z - cyl->z;
        a = SquareRoot0(d[1] * d[1] + d[0] * d[0]);
        d[0] = D_800B2194_collisionPos->x - cyl->x;
        d[1] = D_800B2194_collisionPos->y - cyl->y;
        d[2] = D_800B2194_collisionPos->z - cyl->z;
        b = SquareRoot0(d[1] * d[1] + d[0] * d[0]);
        if (cyl->sizeX - 0xC0 < a || cyl->sizeX - 0xC0 < b) {
            goto copy;
        }

        r = SquareRoot0((cyl->sizeX - 0x100) * (cyl->sizeX - 0x100) - shape->height * shape->height) - 0x40;
        if (*r0 == *r1 && cyl->x - r < D_800B2194_collisionPos->x && D_800B2194_collisionPos->x < cyl->x + r) {
            return 0;
        }

        if (D_800B2194_collisionPos->x < cyl->x - r) {
            push[0] = (cyl->x - r) - D_800B2194_collisionPos->x;
        } else if (cyl->x + r < D_800B2194_collisionPos->x) {
            push[0] = (cyl->x + r) - D_800B2194_collisionPos->x;
        }
    } else {
        goto copy;
    }

    if (*r0 < 0) {
        if (*r1 > 0) {
            // do/while(0): its loop weighting tips the register allocation (shape/push/r0 get s8/s7/s4); needed for the byte match
            do {
            push[3] = cyl->y + *r0 - (D_800B2194_collisionPos->y - shape->height);
            push[4] = *r0;
            push[5] = abs(*r0);
            } while (0);
        }
    }

    return 1;
copy:
    for (i = 0; i < 6; i++) {
        buf[i] = ((s16 *)cyl)[i];
    }

    if (type == 0x53) {
        buf[5] += 0x100;
    } else if (type == 0x54) {
        buf[3] += 0x100;
    }

    return Collision_ShapeLyingCylinder_80075690((RoomObj *)buf, (ShapeQueryHalves *)shape, push);
}

// Grid-cell shapes 1 and 5 (D_800B21C0_gridShapeFns): thin wall through the cell centre along x or z (orientation from bits 0xC00, or the side of the diagonal), pushes to radius + 0xC.
s32 Collision_ShapeCentreWall_80075FA8(RoomObj *wall, ShapeQuery *query, ShapePush *out) {
    s32 r;
    s32 flags;
    s32 dx;
    s32 dz;
    s32 mode;

    r = query->radius;
    flags = query->shape;

    if (Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, query->height, wall->y, wall->sizeY) == 0) {
        return 0;
    }

    dz = D_800B2194_collisionPos->z - wall->z;
    dx = D_800B2194_collisionPos->x - wall->x;

    if ((flags & 0xF000) == 0x1000) {
        mode = 2;

        if (flags & 0xC00) {
            mode = 1;
        }
    } else {
        switch (flags & 0xF00) {
        case 0:
            mode = 2;
            if (dx < dz) mode = 1;
            break;
        case 0x400:
            mode = 1;
            if (-dx < dz) mode = 2;
            break;
        case 0x800:
            mode = 1;
            if (dx < dz) mode = 2;
            break;
        case 0xC00:
            mode = 2;
            if (-dx < dz) mode = 1;
            break;
        }
    }

    if (mode == 1) {
        if (r + 0xC >= dx && dx >= -(r + 0xC) && wall->sizeZ >= dz && dz >= -wall->sizeZ) {
            if (dx > 0) {
                out->x = (r + 0xC) - dx;
            } else {
                out->x = -(r + 0xC) - dx;
            }
        } else {
            return 0;
        }
    } else if (mode == 2) {
        if (r + 0xC >= dz && dz >= -(r + 0xC) && wall->sizeX >= dx && dx >= -wall->sizeX) {
            if (dz > 0) {
                out->z = (r + 0xC) - dz;
            } else {
                out->z = -(r + 0xC) - dz;
            }
        } else {
            return 0;
        }
    } else if (mode == 3) {
        if (dx > 0) {
            out->x = (r + 0xC) - dx;
        } else {
            out->x = -(r + 0xC) - dx;
        }

        if (dz > 0) {
            out->z = (r + 0xC) - dz;
        } else {
            out->z = -(r + 0xC) - dz;
        }
    }

    return mode;
}

// Grid-cell shapes 6/7 (D_800B21C0_gridShapeFns): wall along a cell edge 0x100 from the centre (shape 6), or two walls meeting at a corner (7), pushes to radius + 0xC.
s32 Collision_ShapeEdgeWall_8007620C(RoomObj *wall, ShapeQuery *query, ShapePush *out) {
    s32 d;
    s32 flags;
    s32 dx;
    s32 dz;
    s32 mode;
    s32 cx;
    s32 cz;
    s32 w;

    d = query->radius + 0xC;
    flags = query->shape;

    if (Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, query->height, wall->y, wall->sizeY) == 0) {
        return 0;
    }

    dz = D_800B2194_collisionPos->z - wall->z;
    dx = D_800B2194_collisionPos->x - wall->x;

    if ((flags & 0xF000) == 0x6000) {
        switch (flags & 0xF00) {
        case 0:
            cz = -0x100;
            mode = 2;
            break;
        case 0x400:
            cx = -0x100;
            mode = 1;
            break;
        case 0x800:
            cz = 0x100;
            mode = 2;
            break;
        case 0xC00:
            cx = 0x100;
            mode = 1;
            break;
        }
    } else {
        switch (flags & 0xF00) {
        case 0:
            cx = -0x100;
            cz = cx;
            mode = 2;
            if (dx < dz) mode = 1;
            break;
        case 0x400:
            cx = -0x100;
            cz = 0x100;
            mode = 1;
            if (-dx < dz) mode = 2;
            break;
        case 0x800:
            cx = 0x100;
            cz = cx;
            mode = 1;
            if (dx < dz) mode = 2;
            break;
        case 0xC00:
            cx = 0x100;
            cz = -0x100;
            mode = 2;
            if (-dx < dz) mode = 1;
            break;
        }
    }

    if (mode == 1) {
        w = wall->sizeZ + d;
        if (w < dz || dz < -w || cx + d < dx || dx < cx - d) return 0;

        if (dx <= cx) {
            out->x = (cx - d) - dx;
        } else {
            out->x = (cx + d) - dx;
        }
    } else if (mode == 2) {
        w = wall->sizeX + d;
        if (w < dx || dx < -w || cz + d < dz || dz < cz - d) return 0;

        if (dz <= cz) {
            out->z = (cz - d) - dz;
        } else {
            out->z = (cz + d) - dz;
        }
    } else if (mode == 3) {
        out->x = ((cx < dx) ? cx + d : cx - d) - dx;
        out->z = ((cz < dz) ? cz + d : cz - d) - dz;
    }

    return mode;
}

#define ABS(x) (((x) >= 0) ? (x) : -(x))

// Grid-cell shape 8 (D_800B21C0_gridShapeFns): thin diagonal wall; pushes out to radius + 0xC along Collision_DiagonalDistance_80077518's signed distance, per orientation (bits 0xF00).
s32 Collision_ShapeDiagonalWall_800764E8(RoomObj *wall, s32 *query, s32 *out) {
    s32 *foot;
    s32 r;
    s32 lim;
    s32 dx;
    s32 dz;
    s32 dist;
    s32 ax;
    s32 az;

    #ifdef APE_NATIVE
    foot = (s32 *)((uintptr_t)psx_scratchpad + 0x124);
    #else
    foot = (s32 *)0x1F800124;
    #endif
    r = query[0];
    lim = r + 0xC;
    dz = D_800B2194_collisionPos->z - wall->z;
    dx = D_800B2194_collisionPos->x - wall->x;
    if (wall->sizeX + r < dx || dx < -(wall->sizeX + r) || wall->sizeZ + r < dz || dz < -(wall->sizeZ + r)
        || Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, query[2], wall->y, wall->sizeY) == 0
        #ifdef APE_NATIVE
        || (dist = Collision_DiagonalDistance_80077518(query[1], (VECTOR *)D_800B2194_collisionPos, (SVECTOR *)wall, (VECTOR *)((uintptr_t)psx_scratchpad + 0x124)), lim < ABS(dist))) {
        #else
        || (dist = Collision_DiagonalDistance_80077518(query[1], (VECTOR *)D_800B2194_collisionPos, (SVECTOR *)wall, (VECTOR *)0x1F800124), lim < ABS(dist))) {
        #endif
        return 0;
    }

    if (dist == 0) {
        dist = 1;
    }

    ax = foot[0] - D_800B2194_collisionPos->x;
    if (ax < 0) {
        ax = D_800B2194_collisionPos->x - foot[0];
    }

    az = foot[2] - D_800B2194_collisionPos->z;
    if (az < 0) {
        az = D_800B2194_collisionPos->z - foot[2];
    }

    switch (query[1] & 0xF00) {
    case 0:
        if (dist > 0) {
            out[0] = ax - ax * lim / dist;
            out[2] = az - az * lim / dist;
        } else {
            out[0] = -(ax * lim / dist + ax);
            out[2] = -(az * lim / dist + az);
        }
        break;
    case 0x400:
        if (dist > 0) {
            out[0] = ax - ax * lim / dist;
            out[2] = az * lim / dist - az;
        } else {
            out[0] = -(ax * lim / dist + ax);
            out[2] = az * lim / dist + az;
        }
        break;
    case 0x800:
        if (dist > 0) {
            out[0] = ax * lim / dist - ax;
            out[2] = az * lim / dist - az;
        } else {
            out[0] = ax * lim / dist + ax;
            out[2] = az * lim / dist + az;
        }
        break;
    case 0xC00:
        if (dist > 0) {
            out[0] = ax * lim / dist - ax;
            out[2] = az - az * lim / dist;
        } else {
            out[0] = ax * lim / dist + ax;
            out[2] = -(az * lim / dist + az);
        }
        break;
    default:
        return 1;
    }

    return 1;
}

#undef ABS

// Cylinder sub-shapes 0x46-0x49 (curved ramps): height from Ground_CurvedRampHeight_8004F9A4 around the corner Ground_CurvedRampCentre_8004FE68 gives; inside the curved band (2*baseX .. 2*sizeX from the corner; baseX is the band parameter and baseY the height at the quarter turn's start, see Ground_RoomObjHeight_8004DF58) it reports the vertical overlap in out->unkC, outside it pushes the point to the band's nearer edge (out x/z).
s32 Collision_ShapeCurvedRamp_80076B28(RoomObj *ramp, ShapeQuery *query, ShapePush *out) {
    PointXZ centre;
    PointXZ q;
    s32 h;
    s32 dist;
    s32 r1;
    s32 r2;
    s32 m;
    s32 t;
    s32 k;
    s32 dx;
    s32 dz;
    s32 nx;
    s32 nz;

    h = Ground_CurvedRampHeight_8004F9A4(ramp, D_800B2194_collisionPos, (Vec3i *)query, (s16 *)&q);
    if (h < 0) {
        return 0;
    }

    h = ramp->y - h;
    if (D_800B2194_collisionPos->y < h + 0x40) {
        return 0;
    }

    Ground_CurvedRampCentre_8004FE68(ramp, (struct PointXZ *)&centre);
    r1 = ramp->sizeX - ramp->baseX;
    dx = ramp->baseX;
    r2 = dx + ramp->sizeX;
    dist = SquareRoot0((centre.x - D_800B2194_collisionPos->x) * (centre.x - D_800B2194_collisionPos->x) + (centre.z - D_800B2194_collisionPos->z) * (centre.z - D_800B2194_collisionPos->z));
    if (dist == 0) {
        dist = 1;
    }

    if ((r2 - dist < 0 ? dist - r2 : r2 - dist) <= r1) {
        if (ramp->baseY < ramp->sizeY) {
            m = ramp->baseY;
        } else {
            m = ramp->sizeY;
        }

        t = D_800B2194_collisionPos->y - query->height;
        if (t < ramp->y && ramp->y - m < D_800B2194_collisionPos->y) {
            out->overlap = ramp->y - t;
            return 1;
        }

        return 0;
    }

    if (dist < r2) {
        k = r2 - r1 - query->radius;
        dx = D_800B2194_collisionPos->x - centre.x;
        nx = k * dx / dist;
        dz = D_800B2194_collisionPos->z - centre.z;
        nz = k * dz / dist;
        if (nx == dx && nz == dz) {
            if (centre.x < D_800B2194_collisionPos->x) {
                nx--;
            } else {
                nx++;
            }

            if (D_800B2194_collisionPos->z > centre.z) {
                nz--;
            } else {
                nz++;
            }
        }
    } else {
        k = r2 + r1 + query->radius;
        dx = D_800B2194_collisionPos->x - centre.x;
        nx = k * dx / dist;
        dz = D_800B2194_collisionPos->z - centre.z;
        nz = k * dz / dist;
        if (nx == dx && nz == dz) {
            if (centre.x < D_800B2194_collisionPos->x) {
                nx++;
            } else {
                nx--;
            }

            if (D_800B2194_collisionPos->z > centre.z) {
                nz++;
            } else {
                nz--;
            }
        }
    }

    *(long *)&out->x = centre.x + nx - D_800B2194_collisionPos->x;
    out->z = centre.z + nz - D_800B2194_collisionPos->z;
    return 1;
}

// The cylinder dispatch passes its push pointer as a third argument; the segment does not use it.
s32 Collision_ShapeSegment_80076EE0(SegmentEnds *seg, ShapeQuery *body, s32 *unused) {
    #ifdef APE_NATIVE
    s32 *out = (s32 *)((uintptr_t)psx_scratchpad + 0x124);
    #else
    s32 *out = (s32 *)0x1F800124;
    #endif
    #ifdef APE_NATIVE
    s32 *dist = (s32 *)((uintptr_t)psx_scratchpad + 0x12C);
    #else
    s32 *dist = (s32 *)0x1F80012C;
    #endif
    s16 limA;
    s16 limB;
    s16 cx;
    s16 cy;
    s16 cz;
    s16 hx;
    s16 hz;
    s16 ax;
    s16 az;
    s16 sgn[2];
    s16 sx;
    s16 sz;
    s32 y;
    s32 dx;
    s32 s;

    if (D_800B21AC_collisionKind != COLLISION_PLAYER) {
        return 0;
    }

    limB = 0x40;

    if (D_800EC410_game.playerMode == PLAYER_MODE_SEGMENT && D_800B21A8_segmentObj == D_800B21A6_collisionCurObj) {
        D_800EC2F8_playerFloorObj = D_800B21A6_collisionCurObj;
        Player_SetSegment_80066EEC((Vec3u *)seg, (Vec3u *)&seg->x1);
        return 0;
    }

    limA = limB;
    dx = seg->x0 - seg->x1;
    hx = dx / 2;
    cx = seg->x1 + hx;
    cy = seg->y1 + (seg->y0 - seg->y1) / 2;
    hz = (seg->z0 - seg->z1) / 2;
    cz = seg->z1 + hz;
    y = D_800B2194_collisionPos->y - body->height + 0x40;
    if (y < cy - 0x40 || cy + 0x40 < y) {
        return 0;
    }

    if (seg->x0 == seg->x1) {
        limB = (seg->z1 - seg->z0 < 0) ? hz : (seg->z1 - seg->z0) / 2;
        ax = (D_800B2194_collisionPos->x - cx >= 0) ? D_800B2194_collisionPos->x - cx : cx - D_800B2194_collisionPos->x;
        az = (D_800B2194_collisionPos->z - cz >= 0) ? D_800B2194_collisionPos->z - cz : cz - D_800B2194_collisionPos->z;
        if (ax <= limA && az <= limB) {
            Player_SetSegment_80066EEC((Vec3u *)seg, (Vec3u *)&seg->x1);
            D_800EC2F8_playerFloorObj = D_800B21A6_collisionCurObj;
            return 0;
        }

        return 0;
    } else if (seg->z0 == seg->z1) {
        limA = (seg->x1 - seg->x0 < 0) ? hx : (seg->x1 - seg->x0) / 2;
        ax = (D_800B2194_collisionPos->x - cx >= 0) ? D_800B2194_collisionPos->x - cx : cx - D_800B2194_collisionPos->x;
        az = (D_800B2194_collisionPos->z - cz >= 0) ? D_800B2194_collisionPos->z - cz : cz - D_800B2194_collisionPos->z;
        if (ax <= limA && az <= limB) {
            Player_SetSegment_80066EEC((Vec3u *)seg, (Vec3u *)&seg->x1);
            D_800EC2F8_playerFloorObj = D_800B21A6_collisionCurObj;
            return 0;
        }

        return 0;
    } else {
        sx = (dx > 0) ? 1 : -1;
        sgn[0] = sx;
        sz = (seg->z0 - seg->z1 > 0) ? 1 : -1;
        sgn[1] = sz;
        s = sx * sz;
        // the second read of x is a plain word read, not the member: the member read would be shared
        if (s > 0) {
            out[0] = (D_800B2194_collisionPos->z + D_800B2194_collisionPos->x - (cz - cx)) / 2;
            out[1] = (D_800B2194_collisionPos->z + *(long *)&D_800B2194_collisionPos->x + (cz - cx)) / 2;
        } else {
            out[0] = (cz + cx - (D_800B2194_collisionPos->z - D_800B2194_collisionPos->x)) / 2;
            out[1] = (cz + cx + (D_800B2194_collisionPos->z - *(long *)&D_800B2194_collisionPos->x)) / 2;
        }

        dist[0] = SquareRoot0((D_800B2194_collisionPos->z - out[1]) * (D_800B2194_collisionPos->z - out[1]) +
                                (D_800B2194_collisionPos->x - out[0]) * (D_800B2194_collisionPos->x - out[0]));
        dist[1] = SquareRoot0((cz - out[1]) * (cz - out[1]) + (cx - out[0]) * (cx - out[0]));
        if (dist[0] > 0x40) {
            return 0;
        }

        if (((seg->x1 - cx < 0) ? cx - seg->x1 : seg->x1 - cx) < dist[1]) {
            return 0;
        }

        Player_SetSegment_80066EEC((Vec3u *)seg, (Vec3u *)&seg->x1);
        D_800EC2F8_playerFloorObj = D_800B21A6_collisionCurObj;
    }

    return 0;
}

// Room-object shape 1 (D_800B21E8_objShapeFns): thin wall along z (along x for sub-types 0x4A/0x4C) whose height is Ground_RampObjHeight_8004F568's; pushes out to radius + 0xC.
s32 Collision_ShapeRampWall_800773AC(RoomObj *obj, ShapeQuery *body, ShapePush *push) {
    Vec3i *p;
    s32 dist;
    s32 dx;
    s32 dz;
    s32 height;
    s32 mode;

    p = D_800B2194_collisionPos;
    dist = body->radius + 0xC;
    dx = p->x - obj->x;
    dz = p->z - obj->z;

    if ((*(u8 *)&obj->shape == 0x4A) || (*(u8 *)&obj->shape == 0x4C)) {
        height = Ground_RampObjHeight_8004F568(obj, p);
        if (height == 0) {
            return 0;
        }

        mode = 2;

        if (Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, body->height, obj->y, height) == 0) {
            return 0;
        }

        if (dz > 0) {
            push->z = dist - dz;
        } else {
            push->z = -dist - dz;
        }
    } else {
        height = Ground_RampObjHeight_8004F568(obj, p);
        if (height == 0) {
            return 0;
        }

        mode = 1;

        if (Collision_OverlapsHeight_800504B0(D_800B2194_collisionPos->y, body->height, obj->y, height) == 0) {
            return 0;
        }

        if (dx > 0) {
            push->x = dist - dx;
        } else {
            push->x = -dist - dx;
        }
    }

    return mode;
}

s32 Collision_DummyCheck_800774F0(void *unused, s32 *p) {
    printf(D_800A5F60_strCollisionDummyCheck, p[1]);
    return 0;
}

s32 Collision_DiagonalDistance_80077518(s32 flags, VECTOR *pos, SVECTOR *origin, VECTOR *foot) {
    s32 sign;
    s32 dx;
    s32 dz;

    sign = -1;

    switch (flags & 0xF00) {
    case 0x000:
        foot->vx = ((origin->vx + origin->vz) - (pos->vz - pos->vx)) / 2;
        foot->vz = ((origin->vx + origin->vz) + (pos->vz - pos->vx)) / 2;
        if (pos->vz < ((-pos->vx + origin->vx) + origin->vz)) {
            sign = 1;
        }
        break;
    case 0x400:
        foot->vx = ((pos->vx + pos->vz) - (origin->vz - origin->vx)) / 2;
        foot->vz = ((pos->vx + pos->vz) + (origin->vz - origin->vx)) / 2;
        if (((pos->vx + origin->vz) - origin->vx) < pos->vz) {
            sign = 1;
        }
        break;
    case 0x800:
        foot->vx = ((origin->vx + origin->vz) - (pos->vz - pos->vx)) / 2;
        foot->vz = ((origin->vx + origin->vz) + (pos->vz - pos->vx)) / 2;
        if (((-pos->vx + origin->vx) + origin->vz) < pos->vz) {
            sign = 1;
        }
        break;
    case 0xC00:
        foot->vx = ((pos->vx + pos->vz) - (origin->vz - origin->vx)) / 2;
        foot->vz = ((pos->vx + pos->vz) + (origin->vz - origin->vx)) / 2;
        if (pos->vz < ((pos->vx + origin->vz) - origin->vx)) {
            sign = 1;
        }
        break;
    }

    dx = pos->vx - foot->vx;
    dz = pos->vz - foot->vz;
    return sign * SquareRoot0((dx * dx) + (dz * dz));
}

// Maps shape bits 0xF00 (0, 0x400, 0x800, 0xC00) to a diagonal orientation 0-3.
s32 Collision_DiagonalOrient_800777AC(s32 flags) {
    switch (flags & 0xF00) {
    case 0x000:
        return 0;
    case 0x400:
        return 1;
    case 0x800:
        return 2;
    case 0xC00:
        return 3;
    }

    return 0;
}

// ---- Bodies, rings and attacks -------------------------------------------

#define ABS(x) (((x) < 0) ? -(x) : (x))

s32 Collision_PushBodies_8007780C(CollisionNode *self) {
    CollisionNode *node;
    CollisionShape *obj;
    s32 *d;
    s16 *out;
    u16 *pa;
    u16 *pb;
    s16 sx;
    s16 sz;
    s16 x;
    s16 z;

    #ifdef APE_NATIVE
    d = (s32 *)((uintptr_t)psx_scratchpad + 0xF0);
    #else
    d = (s32 *)0x1F8000F0;
    #endif
    #ifdef APE_NATIVE
    out = (s16 *)((uintptr_t)psx_scratchpad + 0x100);
    #else
    out = (s16 *)0x1F800100;
    #endif
    #ifdef APE_NATIVE
    pa = (u16 *)((uintptr_t)psx_scratchpad + 0x108);
    #else
    pa = (u16 *)0x1F800108;
    #endif
    #ifdef APE_NATIVE
    pb = (u16 *)((uintptr_t)psx_scratchpad + 0x110);
    #else
    pb = (u16 *)0x1F800110;
    #endif

    if (self->shape->contact != 0) {
        return 0;
    }

    for (node = D_800B21B8_collisionHead; node != 0;) {
        if (self == node) {
            node = node->next;
            continue;
        }

        if (node->type <= 0) {
            node = node->next;
            continue;
        }

        // the two self->type == 4 tests stay separate: (3 || 4) folds into a range check (byte match)
        if (node->type < 6 && node->shape->contact == 0
            && !(self->type == COLLISION_NET_TARGET && node->type != COLLISION_PLAYER && node->type != COLLISION_NET_TARGET && node->type != COLLISION_RC_CAR)
            && !(self->type == 4 && node->type == COLLISION_NET_TARGET) && !(self->type == 4 && node->type == 4)
            && !(self->type == 5 && (node->type == 5 || node->type == COLLISION_NET_TARGET))) {
            obj = node->shape;
            Collision_GetCenter_80077C88(node->type, (u16 *)obj, (u16 *)pb);

            for (;;) {
                Collision_GetCenter_80077C88(self->type, (u16 *)self->shape, (u16 *)pa);
                d[0] = (s16)pb[0] - (s16)pa[0];
                d[1] = (s16)pb[1] - (s16)pa[1];
                d[2] = (s16)pb[2] - (s16)pa[2];
                if (Vec_Length_80046638(d[0], 0, d[2]) < obj->radius + self->shape->radius) {
                    s32 lim = abs(self->shape->height / 2) + abs(obj->height / 2);

                    if ((s16)pb[1] - (s16)pa[1] >= 0) {
                        if ((s16)pb[1] - (s16)pa[1] >= lim) {
                            break;
                        }
                    } else if ((s16)pa[1] - (s16)pb[1] < lim) {
                    } else {
                        break;
                    }

                    {
                        if ((node->type == 5 && self->type == 4) || (node->type == 4 && self->type == 5) || node->type == COLLISION_PLAYER) {
                            node->shape->contact = (self->type << 28) | self->id;
                        }

                        self->shape->contact = (node->type << 28) | node->id;

                        if (self->type != COLLISION_NET_TARGET || node->type != self->type) {
                            VectorNormalS(d, out);
                            sx = out[0] >> 10;
                            sz = out[2] >> 10;
                            x = sx;
                            z = sz;

                            if ((u16)(sx + 3) < 7 && (u16)(sz + 3) < 7) {
                                x = (x < 0) ? -4 : 4;
                                z = (z < 0) ? -4 : 4;
                            }

                            if ((((s16)self->shape->flags & COLLSHAPE_FLAG_PUSHES_PLAYER) && (u16)(node->type - 1) < 2) || (self->type == 5 && node->type == 4)) {
                                node->shape->x += x;
                                node->shape->z += z;
                                Collision_GetCenter_80077C88(node->type, (u16 *)node->shape, (u16 *)pb);

                                if (node->type == COLLISION_PLAYER) {
                                    Camera_MoveCurrent_800476B0(x, 0, z);
                                }
                            } else {
                                self->shape->x -= x;
                                self->shape->z -= z;
                            }

                            continue;
                        }
                    }
                }
                break;
            }
        }

        node = node->next;
    }

    return 0;
}

#undef ABS

s32 Collision_GetCenter_80077C88(s16 type, u16 *src, u16 *dst) {
    if ((u16)(type - 6) < 4 || type == COLLISION_PUNCH_ARM || type == COLLISION_PUNCH_FIST || type == COLLISION_RING || type == COLLISION_PLAYER_SHOT) {
        dst[0] = src[0];
        dst[1] = src[2];
        dst[2] = src[4];
    } else {
        dst[0] = src[0];
        dst[1] = src[2] - (s16)src[0x11] / 2;
        dst[2] = src[4];

        if (type == COLLISION_PLAYER && (D_800EC310_playerStateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_LEDGE) {
            dst[1] = src[2] + (s16)src[0x11] / 2;
        }
    }

    return 0;
}

#define ABS(x) (((x) < 0) ? -(x) : (x))

s32 Collision_RingVsPlayer_80077D78(s32 ownerType, CollisionNode *ring) {
    CollisionNode *node;
    CollisionShape *obj;
    s16 *pos;
    s32 dist;
    s32 k;

    #ifdef APE_NATIVE
    pos = (s16 *)((uintptr_t)psx_scratchpad + 0xF0);
    #else
    pos = (s16 *)0x1F8000F0;
    #endif

    for (node = D_800B21B8_collisionHead; node != 0; ) {
        if (node->type != COLLISION_PLAYER || (node->shape->contact != 0 && (node->shape->contact >> 28) != 10)) {
            node = node->next;
            continue;
        }

        obj = node->shape;
        Collision_GetCenter_80077C88(node->type, (u16 *)obj, (u16 *)pos);
        dist = Vec_Length_80046638(pos[0] - ring->shape->x, 0, pos[2] - ring->shape->z);
        if (ABS(dist - ring->shape->radius) < ring->shape->height) {
        if (obj->y - obj->height - 0x40 < ring->shape->y && ring->shape->y < obj->y + 0x40) {
            k = ring->shape->attack;
            k <<= 12;

            if (Collision_ReturnZero_80098400() == 0) {
                node->shape->contact = mk(k & 0xFFFF000, (ring->id & 0xFFF) | 0xB0000000);
                ring->shape->contact = 0x60000000;

                if (ring->owner != 0) {
                    ring->owner->contact = 0x60000000;
                }
            } else {
                ring->shape->contact = mk(k & 0xFFFF000, (node->id & 0xFFF) | 0xB0000000);
            }
        }
        }

        node = node->next;
    }

    return 0;
}

#undef ABS

#define ABS(x) ((x) < 0 ? -(x) : (x))

s32 Collision_SphereVsBodies_80077F48(s32 ownerType, CollisionNode *body) {
    CollisionNode *node;
    CollisionShape *obj;
    s16 *pos;
    s32 r;

    #ifdef APE_NATIVE
    pos = (s16 *)((uintptr_t)psx_scratchpad + 0xF0);
    #else
    pos = (s16 *)0x1F8000F0;
    #endif
    node = D_800B21B8_collisionHead;
    if (node != 0) do {
        if ((u16)(node->type - 3) >= 3) {
            node = node->next;
            continue;
        }

        // goto ok: entering the body only by jumps makes it re-read node->shape and
        // node->type there; an || test reuses them. Needed for the byte match
        if (node->shape->contact == 0) goto ok;

        if ((node->shape->contact >> 28) == 10) goto ok;
        node = node->next;
        continue;
ok:
        obj = node->shape;
        Collision_GetCenter_80077C88(node->type, (u16 *)obj, (u16 *)pos);

        if (Vec_Length_80046638(pos[0] - body->shape->x, 0, pos[2] - body->shape->z) < obj->radius + body->shape->radius) {
            r = body->shape->radius + abs(obj->height / 2);
            if (ABS(pos[1] - body->shape->y) < r) {
                node->shape->contact = mk((body->shape->attack << 12) & 0xFFFF000, (body->id & 0xFFF) | 0xB0000000);
                body->shape->contact = 0x60000000;
            }
        }

        node = node->next;
    } while (node != 0);

    return 0;
}

#undef ABS

s32 Collision_UpdateAttack_800780E8(s32 type, CollisionNode *self) {
    SVECTOR sv;
    s16 hit;
    VECTOR *d;
    s16 *pos;
    s32 *q;
    CollisionOwner *owner;
    s32 kind;
    CollisionNode *node;
    CollisionShape *obj;
    u32 f;
    s32 dist;
    s16 h;
    s32 dy;
    s32 sh;
    s32 mode;
    s32 r;
    s32 k;
    s16 x;
    s32 nv;

    #ifdef APE_NATIVE
    d = (VECTOR *)((uintptr_t)psx_scratchpad + 0xF0);
    #else
    d = (VECTOR *)0x1F8000F0;
    #endif
    #ifdef APE_NATIVE
    pos = (s16 *)((uintptr_t)psx_scratchpad + 0x100);
    #else
    pos = (s16 *)0x1F800100;
    #endif
    #ifdef APE_NATIVE
    q = (s32 *)((uintptr_t)psx_scratchpad + 0x108);
    #else
    q = (s32 *)0x1F800108;
    #endif

    if (self->shape->contact != 0) {
        return 0;
    }

    owner = self->owner;
    kind = Collision_OwnerType_800788C4(owner);
    node = D_800B21B8_collisionHead;
    if (node != 0) {
        do {
            if (self == node) continue;

            if (node->type <= 0) continue;

            if (node->type >= 6) continue;
            f = node->shape->contact;
            if (f != 0 && (f >> 28) >= 6 && (f >> 28) != 10) continue;

            if (node->type == COLLISION_PLAYER && owner != 0 && (owner->contact >> 28) == CONTACT_NET) continue;

            if (node->owner == (CollisionOwner *)&D_800EC2A0_player && owner == (CollisionOwner *)&D_800F5AE0_rcCar) continue;

            if (node->type == COLLISION_NET_TARGET && owner != (CollisionOwner *)&D_800EC2A0_player && owner != (CollisionOwner *)&D_800F5AE0_rcCar) continue;

            if (node->type == 4 && kind != 5 && owner != (CollisionOwner *)&D_800EC2A0_player && owner != (CollisionOwner *)&D_800F5AE0_rcCar) continue;

            if (!canHit(owner, node)) continue;
            obj = node->shape;
            Collision_GetCenter_80077C88(node->type, (u16 *)obj, (u16 *)pos);
            d->vx = pos[0] - self->shape->x;
            d->vy = pos[1] - self->shape->y;
            d->vz = pos[2] - self->shape->z;

            if (node->type == 6 || node->type == 7 || node->type == COLLISION_PUNCH_ARM || node->type == COLLISION_PUNCH_FIST) {
                if (Vec_Length_80046638(d->vx, d->vy, d->vz) < obj->radius + self->shape->radius) {
                    node->shape->contact = 0xB0000000;
                    self->shape->contact = 0xB0000000;
                }

                continue;
            }

            dist = Vec_Length_80046638(d->vx, 0, d->vz);
            h = obj->height;
            // sh is overwritten unread below; the store shapes register use, needed for the byte match
            if ((sh = node->type) == 1 && (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_COVER) {
                h = h / 3;
            }

            if (dist >= obj->radius + self->shape->radius) continue;
            sh = abs(h / 2);
            dist = self->shape->radius + sh;
            dy = pos[1] - self->shape->y;
            // do/while(0) nesting on these two gotos and on `type != 8` below: control-flow barriers; needed for the byte match
            if (dy >= 0) {
                do { do { if (dy < dist) goto hit; } while (0); } while (0);
            } else {
                do { do { if (self->shape->y - pos[1] < dist) goto hit; } while (0); } while (0);
            }

            continue;
        hit:
            if (type == 6 || type == 7 || type == COLLISION_PUNCH_ARM || type == COLLISION_PUNCH_FIST) {
                self->shape->contact = 0x60000000;
                obj = (CollisionShape *)(s32)self->shape->attack;
                obj = (CollisionShape *)(PTOI(s32, obj)<< 12);

                if (node->type == COLLISION_PLAYER && Collision_ReturnZero_80098400() != 0) {
                    self->shape->contact = (PTOI(s32, obj)& 0xFFFF000) | mkB(node->id);

                    if (self->owner != 0) {
                        self->owner->contact = self->shape->contact;
                    }
                } else {
                    node->shape->contact = (PTOI(s32, obj)& 0xFFFF000) | mkB(self->id);

                    if (self->owner != 0) {
                        self->owner->contact = 0x60000000;
                    }
                }
            } else if (type == COLLISION_RACE_GOAL_MONKEY) {
                node->shape->contact = 0xE0000000;
            } else if (type == COLLISION_RACE_GOAL_SPIKE) {
                node->shape->contact = 0xF0000000;
            } else {
                do { if (type != COLLISION_NET) goto cont; } while (0);
                // the dead dy store is needed for the byte match
                if (node->type == COLLISION_NET_TARGET) {
                    if (node->shape->flags & COLLSHAPE_FLAG_NET_SKIPS) continue;
                } else {
                    dy = 0;
                }

                if (self->owner != 0 && (self->owner->contact >> 28) == CONTACT_NET) continue;
                nv = 0x80000000;

                if (node->type == COLLISION_NET_TARGET) {
                    node->shape->contact = (self->id & 0xFFF) | nv;
                    self->shape->contact = (node->id & 0xFFF) | nv;

                    if (self->owner != 0) {
                        self->owner->contact = node->id | nv;
                    }
                }
            }

        cont:;
        } while ((node = node->next) != 0);
    }

    if (!(kind == 5 && type == 6) && self->shape->contact != 0) {
        return 0;
    }

    mode = 0;

    if ((kind == 1 || kind == 5) && (type == 6 || type == 7 || type == COLLISION_PUNCH_ARM || type == COLLISION_PUNCH_FIST)) {
        mode = 1;
    } else if (kind == 3 && type == 7) {
        mode = 2;
    } else if (kind == 4 && (self->shape->attack & 0xC00)) {
        mode = 3;
    }

    if (mode != 0) {
        if (type == 7) {
            D_800EC410_game.queryMode = GAME_QUERY_PAIRED;
        } else {
            D_800EC410_game.queryMode = GAME_QUERY_PROBE;
        }

        sv.vx = x = self->shape->x;
        sv.vy = self->shape->y + self->shape->radius;
        q[1] = sv.vy;
        sv.vz = self->shape->z;
        q[2] = sv.vz;
        q[3] = self->shape->radius;
        q[4] = self->shape->radius * 2;
        D_800B21AC_collisionKind = 6;
        q[0] = x;
        r = Collision_QuerySurface_80078CFC((mode << 16) | self->shape->attack, q, &hit);
        if (r >= 0) {
            if (self->shape->contact == 0) {
                self->shape->contact = 0xA0000000;
            }

            if (hit != 0) {
                k = Collision_HitSurfaceSE_80078868(kind, r);
                if (k != 0x29) {
                    Sound_PlaySEAt_80087AF8(k, (Vec3u *)&sv);
                }
            }
        }

        D_800EC410_game.queryMode = GAME_QUERY_NORMAL;
    }

    return 0;
}

// Collision_UpdateAttack's surface sound: 0x29 (none) for body type 3 or for surfaces RoomObj_SurfaceSoundId_8005BBB8 maps to < 0 or 0x80-0x82, else that sound id.
s32 Collision_HitSurfaceSE_80078868(s16 bodyType, s16 surface) {
    s32 se;

    if (bodyType == 3 || (se = RoomObj_SurfaceSoundId_8005BBB8(surface)) < 0 || se == 0x80 ||
        se == 0x82 || se == 0x81) {
        return 0x29;
    }

    return se;
}

s32 Collision_OwnerType_800788C4(CollisionOwner *obj) {
    CollisionNode *node;
    CollisionNode *next;

    if (obj == 0) {
        return -1;
    }

    node = D_800B21B8_collisionHead;
    while (node != 0) {
        next = node->next;

        if (obj->collNode == node->id) {
            return node->type;
        }

        node = next;
    }

    return -1;
}

// ---- Item pickup ---------------------------------------------------------

s32 Item_CheckPickup_80078918(s32 unused, CollisionNode *item) {
    CollisionNode *node;
    CollisionShape *obj;
    s16 *pos;
    s16 type;
    s16 type8;
    s16 type13;

    #ifdef APE_NATIVE
    pos = (s16 *)((uintptr_t)psx_scratchpad + 0xF0);
    #else
    pos = (s16 *)0x1F8000F0;
    #endif
    type8 = 8;
    type13 = 13;

    if (item->shape->contact != 0) {
        return 0;
    }

    node = D_800B21B8_collisionHead;
    if (node != 0) {
        do {
            type = node->type;
            if (type == COLLISION_PLAYER || type == COLLISION_RC_CAR || type == type8 || type == type13) {
                obj = node->shape;
                Collision_GetCenter_80077C88(node->type, (u16 *)obj, (u16 *)pos);

                if (Vec_Length_80046638(pos[0] - item->shape->x, pos[1] - item->shape->y, pos[2] - item->shape->z) < obj->radius + item->shape->radius) {
                    Item_Collect_80078A78(item->shape->attack);
                    item->shape->contact = (node->type << 28) | (node->id & 0xFFF);
                    return 0;
                }
            }

            node = node->next;
        } while (node != 0);
    }

    return 0;
}

void Item_Collect_80078A78(s16 type) {
    s32 snd;
    s32 n;
    s32 k;
    s32 ammo;

    snd = type;
    if (snd == ITEM_COIN) {
        snd = 0xE;
    } else if (snd == ITEM_LIFE) {
        snd = 0xD;
    } else {
        snd = 0x7A;
    }

    Sound_PlaySE_800878D0(snd);

    switch (type) {
    case ITEM_COOKIE:
        Player_AddCookies_8005E7C4(1);
        break;
    case ITEM_LIFE:
        D_800EC410_game.lives++;
        if (D_800EC410_game.lives > 100) {
            D_800EC410_game.lives = 100;
        }

        Hud_ShowLivesPanel_800956E0(0, 1);
        break;
    case ITEM_ENERGY_CHIP:
    case ITEM_ENERGY_CHIP_5:
        if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
            k = 5;

            if (type == ITEM_ENERGY_CHIP) {
                k = 1;
            }

            StageClock_AddFreeze_8005DDA8(k);
        } else {
            n = D_800EC410_game.energyChips;
            k = 1;

            if (type == ITEM_ENERGY_CHIP_5) {
                k = 5;
            }

            n += k;
            D_800F4E70_hudPanels.chipPending = k;
            D_800F4E70_hudPanels.chipTickDelay = 3;

            if (n >= 100) {
                D_800EC410_game.lives++;
                n -= 100;

                if (D_800EC410_game.lives > 100) {
                    D_800EC410_game.lives = 100;
                }

                Sound_PlaySE_800878D0(0xD);
                Hud_ShowLivesPanel_800956E0(0, 1);
            }

            D_800EC410_game.energyChips = n;
            Hud_ShowChipCounter_800959A0(0);
        }
        break;
    case ITEM_COIN:
        D_800EC410_game.coins++;
        if (D_800EC410_game.coins > 60) {
            D_800EC410_game.coins = 60;
        }

        Save_AddRoomCoin_80084A34(D_800EC410_game.room);
        break;
    case ITEM_FLASH_BULLET:
        ammo = D_800F51E0_gadgets.slingAmmoFlash;
        if (ammo < D_800EC410_game.slingFlashMax) {
            ammo++;
        }

        D_800F51E0_gadgets.slingAmmoFlash = ammo;
        break;
    case ITEM_GUIDED_BULLET:
        ammo = D_800F51E0_gadgets.slingAmmoGuided;
        if (ammo < D_800EC410_game.slingGuidedMax) {
            ammo++;
        }

        D_800F51E0_gadgets.slingAmmoGuided = ammo;
        break;
    }
}

// ---- The surface under a point -------------------------------------------

s32 Collision_QuerySurface_80078CFC(u32 queryCode, s32 *pos, s16 *hit) {
    #ifdef APE_NATIVE
    s16 *q = (s16 *)((uintptr_t)psx_scratchpad + 0x3F0);
    #else
    s16 *q = (s16 *)0x1F8003F0;
    #endif
    #ifdef APE_NATIVE
    s32 *d = (s32 *)((uintptr_t)psx_scratchpad + 0x114);
    #else
    s32 *d = (s32 *)0x1F800114;
    #endif
    #ifdef APE_NATIVE
    s32 *r = (s32 *)((uintptr_t)psx_scratchpad + 0x124);
    #else
    s32 *r = (s32 *)0x1F800124;
    #endif
    s16 i;
    s32 res;
    Game *g;
    u32 k;
    u16 k2;
    s32 mode;

    mode = queryCode >> 16;
    res = -1;
    *(long *)&D_800B2194_collisionPos->x = pos[0];
    D_800B2194_collisionPos->y = pos[1];
    D_800B2194_collisionPos->z = pos[2];
    *hit = 0;
    d[0] = pos[3];
    d[2] = pos[4];

    for (i = 7; i >= 0; i--) {
        if (D_800B2190_collisionProbes[i].node == 0) {
            continue;
        }

        d[1] = (s16)D_800B2190_collisionProbes[i].node->shape;
        k = D_800B2190_collisionProbes[i].node->shape;
        r[0] = 0;
        r[5] = 0;
        r[4] = 0;
        r[3] = 0;
        r[2] = 0;
        r[1] = 0;
#ifdef APE_NATIVE
        if (!D_800B21C0_gridShapeFns[k >> 12] || D_800B21C0_gridShapeFns[k >> 12](&D_800B2190_collisionProbes[i], d, r) == 0) {
#else
        if (D_800B21C0_gridShapeFns[k >> 12](&D_800B2190_collisionProbes[i], d, r) == 0) {
#endif
            continue;
        }

        if (mode == 2 && (D_800B2190_collisionProbes[i].node->colFlags & COLFLAG_NO_NET_TARGET_ATTACK)) {
            continue;
        }

        if (Collision_ShapeFilter_80079A88((s16)D_800B2190_collisionProbes[i].node->shape,
                                           D_800B2190_collisionProbes[i].node->colFlags & COLFLAG_SHAPE_FILTER) == 0) {
            continue;
        }

        res = D_800B2190_collisionProbes[i].node->surface;

        if (mode != 0 && Collision_MemoIsNew_800723E0(1, PTOI(s32, D_800B2190_collisionProbes[i].node)) == 0) {
            continue;
        }

        *hit = 1;

        if (mode != 0) {
            Collision_MemoAdd_80072394(1, PTOI(s32, D_800B2190_collisionProbes[i].node));
        }
    }

    g = &D_800EC410_game;
    for (i = g->roomObjCount - 1; i >= 0; i--) {
        if (D_800B21A0_collisionSkip[i] != 0) {
            continue;
        }

        *D_800B219C_collisionObj = g->roomObjs[i];
        d[1] = D_800B219C_collisionObj->shape;
        k2 = D_800B219C_collisionObj->shape;
        r[0] = 0;
        r[5] = 0;
        r[4] = 0;
        r[3] = 0;
        r[2] = 0;
        r[1] = 0;
        if (D_800B21E8_objShapeFns[(k2 & 0xF000) >> 12](D_800B219C_collisionObj, d, r) == 0) {
            continue;
        }

        if (Collision_ShapeFilter_80079A88(((s16)D_800B219C_collisionObj->shape),
                                           D_800B219C_collisionObj->colFlags & COLFLAG_SHAPE_FILTER) == 0) {
            continue;
        }

        if (mode == 2 && (D_800B219C_collisionObj->colFlags & COLFLAG_NO_NET_TARGET_ATTACK)) {
            continue;
        }

        res = D_800B219C_collisionObj->surface;

        if (mode == 1) {
            if (Collision_MemoIsNew_800723E0(2, PTOI(s32, &g->roomObjs[i]))) {
                *hit = mode;
                Collision_MemoAdd_80072394(2, PTOI(s32, &g->roomObjs[i]));
                D_800B219C_collisionObj->contact = queryCode;
                g->roomObjs[i] = *D_800B219C_collisionObj;
            }

            if (res == 10) {
                return res;
            }

            continue;
        }

        if ((u16)(mode - 2) < 2) {
            if (Collision_MemoIsNew_800723E0(2, PTOI(s32, &g->roomObjs[i]))) {
                *hit = 1;
                Collision_MemoAdd_80072394(2, PTOI(s32, &g->roomObjs[i]));
            }
        }

        return res;
    }

    if (res >= 0) {
        return res;
    }

    if (Ground_GetHeight_80043420(pos[0], pos[1] - pos[3], pos[2]) < pos[1] - pos[3]) {
        if (q[0] < 0) {
            res = q[5];

            if (mode != 0 && Collision_MemoIsNew_800723E0(0, 0) == 0) {
                return res;
            }

            *hit = 1;

            if (mode != 0) {
                Collision_MemoAdd_80072394(0, 0);
            }
        }
    }

    return res;
}

// ---- The object under a shape, areas and the shape filter ----------------

// A CollisionShape as Collision_FindObjUnder_80079328 reads it.
typedef struct FindPos {
    s32 x;
    s32 y;
    s32 z;
    u8 padC[0x34 - 0xC];
    s16 floorObj;                       // CollisionShape.floorObj
} FindPos;

// The area box Room_AreaAt_80079858 leaves at 0x1F8003D4.
typedef struct AreaHit {
    u16 unk0;
    s16 unk2;                           // the box unk1C, which kind 9 multiplies its push direction by (RoomObjKind09_AreaPush_8008A590; roomobj.h:34-41)
    s16 colFlags;                       // box colFlags of the area box found
    s16 surface;                        // box surface of the area box found
    s16 x;                              // box x of the area box found
    s16 y;                              // box y (its base: y grows down, the box spans y - sizeY .. y) of the area box found
    s16 z;                              // box z of the area box found
    s16 sizeX;                          // box sizeX of the area box found
    s16 sizeY;                          // box sizeY of the area box found
    s16 sizeZ;                          // box sizeZ of the area box found
    s16 unk14;                          // box unk2A * 0x1000 (unk16/unk18: unk2C/unk2E * 0x1000), the kind-9 push direction (RoomObjKind09_AreaPush_8008A590; roomobj.h:52-58)
    s16 unk16;
    s16 unk18;
} AreaHit;

s32 Collision_FindObjUnder_80079328(FindPos *pos, s16 mode) {
    #ifdef APE_NATIVE
    s32 *out = (s32 *)((uintptr_t)psx_scratchpad + 0xF0);
    #else
    s32 *out = (s32 *)0x1F8000F0;
    #endif
    #ifdef APE_NATIVE
    s32 *d = (s32 *)((uintptr_t)psx_scratchpad + 0xFC);
    #else
    s32 *d = (s32 *)0x1F8000FC;
    #endif
    #ifdef APE_NATIVE
    s32 *r = (s32 *)((uintptr_t)psx_scratchpad + 0x108);
    #else
    s32 *r = (s32 *)0x1F800108;
    #endif
    Game *g;
    RoomObj *e;
    s16 i;
    u16 f;
    s32 k;

    if (mode == 1) {
        if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_DEATH) {
            return 0;
        }

        if (D_800EC2A0_player.state == PLAYER_STATE_DEATH_END || D_800EC2A0_player.state == PLAYER_STATE_DROWN_END || D_800EC2A0_player.state == PLAYER_STATE_PIT_FALL) {
            return 0;
        }
    }

    if (D_800EC410_game.playerMode == PLAYER_MODE_SEGMENT && mode == 1) {
        return 0;
    }

    g = &D_800EC410_game;
    for (i = g->roomObjCount - 1; i >= 0; i--) {
        e = &g->roomObjs[i];
        if ((e->flags & ROOMOBJ_MODE_MASK) == ROOMOBJ_MODE_OFF) {
            continue;
        }

        if (e->flags & ROOMOBJ_FLAG_NO_COLLISION) {
            continue;
        }

        if (((u8)e->kind) == ROOMOBJ_KIND_AREA_PUSH) {
            continue;
        }

        f = e->shape;
        if ((f & 0xF000) == 0x3000) {
            k = f & 0xFF;
            if ((u32)(k - 0x46) < 4) {
                continue;
            }

            if ((u32)(k - 0x24) < 2) {
                d[0] = pos->x - e->x;
                d[1] = pos->y - e->y;
                d[2] = pos->z - e->z;
                if (Ground_ShapeHalfCylinder_8004FFE8(k, (struct GroundBox *)&e->sizeX, (Vec3i *)d, r) == 0) {
                    continue;
                }

                if (pos->y < e->y - *r) {
                    continue;
                }

                if (e->y + *r < pos->y) {
                    continue;
                }

                pos->floorObj = i;
            } else if ((u32)(k - 0x53) < 2) {
                d[0] = pos->x - e->x;
                d[1] = pos->y - e->y;
                d[2] = pos->z - e->z;
                if (Ground_LyingTubeHeight_800500F8(k, (struct GroundBox *)&e->sizeX, (Vec3i *)d, r) == 0) {
                    continue;
                }

                if (pos->y < e->y - *r) {
                    continue;
                }

                if (e->y - *r + 0x40 < pos->y) {
                    continue;
                }

                pos->floorObj = i;
            } else {
                if ((e->x - pos->x) * (e->x - pos->x) + (e->z - pos->z) * (e->z - pos->z) >= e->sizeX * e->sizeX) {
                    continue;
                }

                if (pos->y < e->y - e->sizeY) {
                    continue;
                }

                if (e->y < pos->y) {
                    continue;
                }

                pos->floorObj = i;
            }
        } else if ((f & 0xF000) == 0x4000) {
            if (pos->x < e->x - e->sizeX || e->x + e->sizeX < pos->x) {
                continue;
            }

            if (pos->z < e->z - e->sizeZ || e->z + e->sizeZ < pos->z) {
                continue;
            }

            if (pos->y < e->y - e->sizeY || e->y < pos->y) {
                continue;
            }

            *(long *)&D_800B2194_collisionPos->x = pos->x;
            D_800B2194_collisionPos->y = pos->y;
            D_800B2194_collisionPos->z = pos->z;

            if (Collision_DiagonalDistance_80077518(e->shape, (VECTOR *)D_800B2194_collisionPos, (SVECTOR *)e, (VECTOR *)out) > 0) {
                continue;
            }

            pos->floorObj = i;
        } else if ((f & 0xF000) == 0x2000) {
            if (pos->x < e->x - e->sizeX || e->x + e->sizeX < pos->x) {
                continue;
            }

            if (pos->z < e->z - e->sizeZ || e->z + e->sizeZ < pos->z) {
                continue;
            }

            if (pos->y < e->y - e->sizeY || e->y < pos->y) {
                continue;
            }

            *(long *)&D_800B2194_collisionPos->x = pos->x;
            D_800B2194_collisionPos->y = pos->y;
            D_800B2194_collisionPos->z = pos->z;

            if (Ground_TestShape_8004F8A4(e->shape & 0xFF, e, D_800B2194_collisionPos, (struct ShapeSpan *)r) == 0) {
                continue;
            }

            if (pos->y < e->y - r[1]) {
                continue;
            }

            if (e->y < pos->y) {
                continue;
            }

            pos->floorObj = i;
        } else if ((f & 0xF000) == 0) {
            if (pos->x < e->x - e->sizeX || e->x + e->sizeX < pos->x) {
                continue;
            }

            if (pos->z < e->z - e->sizeZ || e->z + e->sizeZ < pos->z) {
                continue;
            }

            if (pos->y < e->y - e->sizeY) {
                continue;
            }

            if (e->y < pos->y) {
                continue;
            }

            pos->floorObj = i;
        }
    }

    return 0;
}

s32 Room_AreaAt_80079858(s32 x, s32 y, s32 z) {
    AreaHit *out;
    RoomObj *box;
    s16 i;
    s32 ret;
    s16 f;
    s16 d;
    s16 baseY;
    s16 h;
    s16 v;
    s32 fl;
    s16 fd;

    #ifdef APE_NATIVE
    out = (AreaHit *)((uintptr_t)psx_scratchpad + 0x3D4);
    #else
    out = (AreaHit *)0x1F8003D4;
    #endif
    ret = 0;
    out->unk0 = 0;
    out->unk2 = 0;
    out->colFlags = 0;
    out->surface = 0;
    out->x = 0;
    out->y = 0;
    out->z = 0;
    out->sizeX = 0;
    out->sizeY = 0;
    out->sizeZ = 0;
    out->unk14 = 0;
    out->unk16 = 0;
    out->unk18 = 0;
    D_800EC410_game.areaObj = -1;

    for (i = D_800EC410_game.roomObjCount - 1; i >= 0; i--) {
        box = &D_800EC410_game.roomObjs[i];
        fl = box->kind;
        f = fl;
        if ((f & 0xFF) != 9) continue;

        if (x < box->x - box->sizeX) continue;

        if (box->x + box->sizeX < x) continue;

        if (z < box->z - box->sizeZ) continue;

        if (box->z + box->sizeZ < z) continue;

        if (y < box->y - box->sizeY) continue;
        baseY = box->y;
        h = box->sizeY;

        if (box->y < y) continue;
        f = (f & 0xF00) << 4;
        out->sizeY = h;
        fd = baseY - h;
        d = fd;
        if (d <= y && y - 0x40 < d) {
            v = 2;
        } else {
            d = fd;
            if (y - 0x40 < d) {
                v = 0;
            } else {
                v = 0; if (d > y - 0xC0) v = 1;
            }
        }

        out->unk0 = f | v;
        out->unk2 = box->unk1C;
        out->colFlags = box->colFlags;
        out->surface = box->surface;
        out->x = box->x;
        out->y = box->y;
        out->z = box->z;
        out->sizeX = box->sizeX;
        out->sizeZ = box->sizeZ;
        out->unk14 = box->unk2A * 0x1000;
        out->unk16 = box->unk2C * 0x1000;
        out->unk18 = box->unk2E * 0x1000;
        ret = out->unk0;
        D_800EC410_game.areaObj = i;
        break;
    }

    return ret;
}

// Shape filter for Collision_QuerySurface_80078CFC and Ground_RoomObjHeight_8004DF58 by Game.queryMode and
// colFlags & 0x8000: shapes 1/5-8 and cylinder sub-types 0x36/0x4E-0x51 count only when flagged (mode 0), or only
// flagged/unflagged pairs match (GAME_QUERY_PAIRED); GAME_QUERY_PROBE accepts all.
s32 Collision_ShapeFilter_80079A88(s32 shape, s16 flagged) {
    u16 needsFlag;
    u16 lo;
    s32 hi;

    needsFlag = 0;

    if (D_800EC410_game.queryMode == GAME_QUERY_PROBE) {
        return 1;
    }

    lo = shape & 0xFF;
    hi = shape & 0xF000;
    if (hi == 0x1000 || hi == 0x5000 || hi == 0x6000 || hi == 0x7000 || hi == 0x8000) {
        needsFlag = 1;
    } else if (hi == 0x3000 && ((lo >= 0x4E && lo <= 0x51) || lo == 0x36)) {
        needsFlag = 1;
    }

    if (D_800EC410_game.queryMode == GAME_QUERY_NORMAL) {
        if (needsFlag != 0 && flagged == 0) return 0;
    } else if ((needsFlag != 0 && flagged == 0) || (needsFlag == 0 && flagged != 0)) {
        return 0;
    }

    return 1;
}
