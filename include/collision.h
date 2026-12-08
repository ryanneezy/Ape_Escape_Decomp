#ifndef COLLISION_H
#define COLLISION_H

// The collision node list.
//
// D_800BBE60_collisionNodes[256] is the node pool (Collision_Init_80071D9C clears it). Collision_Set_80071EA4
// takes a free node (Collision_AllocNode_8007203C) and appends it to the active list D_800B21B8_collisionHead ..
// D_800B21BC_collisionTail; Collision_Remove_80072078(shape) unlinks it again. Collision_Update_800724DC (called by Game_InGame on non-exit frames unless playerMode is 8 or 0xD or freezeFlags & 1) walks
// the list and runs the test for each node's type.

// A collision shape (0x38 bytes; Collision_Update_800724DC copies one whole to D_800B2198_collisionPrev).
// For the player, the monkeys and the RC Car it is the object itself from +0x24 (posX) on, so an object's
// collNode (+0x4C) is the shape's `node` and its contact word (+0x50) the shape's `contact`
// (include/rccar.h has the same fields at +0x24 .. +0x58).
typedef struct CollisionShape {
    s32 x;                  // 0x00 position (Collision_GetCenter_80077C88 derives the centre from it and the type)
    s32 y;                  // 0x04
    s32 z;                  // 0x08
    s32 moveX;              // 0x0C velocity
    s32 moveY;              // 0x10
    s32 moveZ;              // 0x14
    SVECTOR dir;            // 0x18 the attack's unit direction (the hitter's facing / travel direction), written by the shape's
                            //      owner; Zako_ApplyKnockback_8005242C knocks the hit monkey back along it, DashHoop_Update_800987C0
                            //      pushes Spike along it
    s16 radius;             // 0x20 radius (types 16 ring: the ring radius)
    s16 height;             // 0x22 height (type 16 ring: the ring's half width)
    s16 attack;              // 0x24 read in a different role per type: the item id for Item_Collect_80078A78 (type 9,
                            //      Item_CheckPickup_80078918); otherwise shifted << 12 into the contact word of the shape it
                            //      touches (Collision_SphereVsBodies_80077F48, Collision_UpdateAttack_800780E8,
                            //      Collision_RingVsPlayer_80077D78); stage overlays
                            //      read it through Collision_GetShape_800721D0
    s16 flags;              // 0x26 bit 14 = type-8 attacks ignore this type-3 body (Collision_UpdateAttack_800780E8); bit 15 = moves the player /
                            //      RC Car it pushes (set by Collision_Set_80071EA4 for type 3, read by Collision_PushBodies_8007780C)
    s16 node;               // 0x28 the node's index (the owner's collNode)
    u16 life;               // 0x2A frames an attack shape lives (types 6-8, 12-17: 1 at Collision_Set, counted down
                            //      each frame, freed at 0); 0 for a body
    u32 contact;            // 0x2C cleared each frame (Collision_Update_800724DC); a body touching it stores (its type << 28) | its node, an attack stores 0xB << 28 | (attack word << 12) | its node; Collision_UpdateAttack_800780E8 also stores 6, 0xE and 0xF kinds
    s32 unk30;              // 0x30
    s16 floorObj;           // 0x34 room object under it (Collision_FindObjUnder_80079328); -1 each frame for types 1/2
} CollisionShape;

// CollisionShape.flags, from the code only (not watched in the running game). The class and the low byte are read
// from the shape that hit: by Zako_ApplyKnockback_8005242C for a hit zako (the low byte a row of
// D_800AF410_knockbackTable, Zako.kbIndex) and by Player_HandleContact_80067028 for Spike (the low byte a row of
// D_800B0330_contactKnockback; in the normal player mode class 0x100 gives PLAYER_STATE_STAGGER or _KNOCKED_BACK, 0x400
// PLAYER_STATE_LAUNCHED, any other class, 0x200 included, PLAYER_STATE_HURT; swimming, 0x100 and the others give
// PLAYER_STATE_SWIM_HURT). The names are used on shapes that can hit a zako; on Spike's own shape (nothing reads
// its class), the rings and the type-4 / type-5 bodies only Spike touches the class stays a number, and so does bit 14
// on a body that is not a COLLISION_NET_TARGET (nothing reads it there).
#define COLLSHAPE_KNOCK_MASK 0x3F00         // the knock-back class both readers test
#define COLLSHAPE_KNOCK_ROW_MASK 0x00FF     // the low byte both readers take as a table row: Zako.kbIndex (a u8) for
                                            // D_800AF410_knockbackTable; Player_HandleContact_80067028 for
                                            // D_800B0330_contactKnockback, or D_800B0344_contactVelScale in class 0x100
#define COLLSHAPE_KNOCK_AIRBORNE 0x0200     // the hit zako gets ZAKO_KB_AIRBORNE (any other class: kbMode 5, the
                                            // slide), when no knock-back is forced (kbForce, zakoCtl.kbMode)
#define COLLSHAPE_KNOCK_SLIDE 0x0100        // written on a zako's own shape; each reader slides the one it touches
                                            // back along the ground: a hit zako gets ZAKO_KB_SLIDE (as for every
                                            // class but COLLSHAPE_KNOCK_AIRBORNE, when no knock-back is forced),
                                            // Spike PLAYER_CONTACT_PUSH (player.c: a stagger or knock-back, no
                                            // lift) (from the code; seen in game on Spike)
#define COLLSHAPE_FLAG_NET_SKIPS 0x4000     // on a COLLISION_NET_TARGET body: Collision_UpdateAttack_800780E8 lets a
                                            // COLLISION_NET attack pass it by
#define COLLSHAPE_FLAG_PUSHES_PLAYER 0x8000 // Collision_PushBodies_8007780C moves a COLLISION_PLAYER or
                                            // COLLISION_RC_CAR body a type-3, -4 or -5 body with it overlaps
                                            // (without it the body itself is moved back); Collision_Set_80071EA4
                                            // sets it on every COLLISION_NET_TARGET body

// The head of an object that keeps one hit sphere near the player (the twin AddHitSphere functions of the boss
// overlays: TVTower_AddAttackShape_8013D3EC, FinalGet_AddHitSphere_8013D1FC, SpecterLand_Room56Boss_AddHitSphere_8013D33C,
// ZakoAI_Type6C_BeamHitSphere_8013DB34): the shape, 0 while the player is far, and the position it is placed at.
typedef struct HitSphereObj {
    CollisionShape *shape;  // 0x0 from Collision_AllocShape_80072280; 0 when the player is out of range
    s16 x;                  // 0x4 position, copied into the shape each frame
    s16 y;                  // 0x6
    s16 z;                  // 0x8
} HitSphereObj;

// The owner object a node points back to (the player, a monkey, the RC Car...): only the fields the
// collision code touches.
typedef struct CollisionOwner {
#ifdef APE_NATIVE
    u8 pad00[0x68];         // 0x00 wider: 7 × 8-byte pointer header shifts collNode by +0x1C
    s16 collNode;           // 0x68 (native) index of its node (Collision_Set_80071EA4 for types 1-5)
    u8 pad6A[2];
    u32 contact;            // 0x6C (native) bits 28-31 kind of object touching it
#else
    u8 pad00[0x4C];         // 0x00 the owner's own fields (Player, Monkey, Zako ...): the collision code only reaches
                            //      collNode and contact through this view
    s16 collNode;           // 0x4C index of its node (Collision_Set_80071EA4 for types 1-5)
    u32 contact;            // 0x50 bits 28-31 kind of object touching it
#endif
} CollisionOwner;

// A collision node: D_800BBE60_collisionNodes[256], 0x14 bytes each; D_800B21B8_collisionHead is the first
// active one. Types: 1 player, 2 RC Car, 3-5 pushing bodies (Collision_PushBodies_8007780C), 6-8 / 12-15
// attacks (Collision_UpdateAttack_800780E8), 9 item pickup (Item_CheckPickup_80078918), 10/11 inert,
// 16 ring vs player (Collision_RingVsPlayer_80077D78), 17 sphere vs bodies (Collision_SphereVsBodies_80077F48).
typedef struct CollisionNode {
    s16 type;               // 0x00 node type (1 player, 2 RC Car, 3-5 bodies, 6-8/12-17 attacks, 9 item, 10/11 inert), -1 = free
    s16 id;                 // 0x02 index in D_800BBE60_collisionNodes (set by Collision_AllocNode_8007203C), -1 = free
    CollisionShape *shape;  // 0x04 the shape (Collision_Remove_80072078 finds the node by it)
    CollisionOwner *owner;  // 0x08 the owning object or 0
    struct CollisionNode *next; // 0x0C next active node
    struct CollisionNode *prev; // 0x10 previous active node
} CollisionNode;

#ifndef DECLARES_Collision_AllocShape_80072280
extern CollisionShape *Collision_AllocShape_80072280(void);
#endif
extern s32 Collision_GetType_80072214(s32);

// defined elsewhere; declared here for the prototypes below
struct GroundBox;
struct GroundNode;
struct GroundSlope;
struct PointXZ;
struct RoomObj;
struct ShapeSpan;

// src/game/collision/collision.c
extern s32 Collision_Set_80071EA4(s32 bodyType, CollisionShape *shape, CollisionOwner *owner);
extern s32 Collision_Remove_80072078(CollisionShape *shape);
#ifndef DECLARES_Collision_GetShape_800721D0
extern CollisionShape *Collision_GetShape_800721D0(s16 id);
#endif
extern s32 Collision_FreeShape_80072334(CollisionShape *shape);
extern s32 Collision_DiagonalDistance_80077518(s32 flags, VECTOR *pos, SVECTOR *origin, VECTOR *foot);
extern s32 Collision_QuerySurface_80078CFC(u32 queryCode, s32 *pos, s16 *hit);
#ifndef DECLARES_Room_AreaAt_80079858
extern s32 Room_AreaAt_80079858(s32 x, s32 y, s32 z);
#endif
#ifndef DECLARES_Collision_ShapeFilter_80079A88
extern s32 Collision_ShapeFilter_80079A88(s32 shape, s16 flagged);
#endif
extern s32 Ground_CountQuery_80071D80(void);
extern int Collision_Init_80071D9C(void);
extern s32 Collision_Update_800724DC(void);
extern s32 Pause_StopSounds_8007298C(void);
extern s32 Pause_ResumeSounds_80072A2C(void);

// src/game/collision/ground.c
extern struct GroundNode *Ground_FindNode_8004F708(s16 *p);
extern s32 Ground_TestShape_8004F8A4(s32 shape, struct RoomObj *obj, Vec3i *pos, struct ShapeSpan *out);
extern s32 Ground_CurvedRampHeight_8004F9A4(struct RoomObj *o, Vec3i *p, Vec3i *q, s16 *out);
extern s32 Ground_CurvedRampCentre_8004FE68(struct RoomObj *obj, struct PointXZ *out);
extern s32 Ground_ShapeHalfCylinder_8004FFE8(s16 shape, struct GroundBox *box, Vec3i *pos, s32 *height);
extern s32 Ground_LyingTubeHeight_800500F8(s16 shape, struct GroundBox *box, Vec3i *pos, s32 *height);
extern s32 Ground_FindFloor_8004D8E0(s32 x, s32 y, s32 z);
extern s32 Ground_RampObjHeight_8004F568(struct RoomObj *obj, Vec3i *pos);
extern s32 Ground_HalfPlaneGate_8004FF40(struct RoomObj *obj, Vec3i *pos);
extern s32 Collision_OverlapsHeight_800504B0(s32 y, s32 height, s32 shapeY, s32 shapeHeight);

// src/game/rooms/room_area.c
#ifndef DECLARES_Ground_HeightAt_800433D0
extern s16 Ground_HeightAt_800433D0(s32 x, s32 y, s32 z, struct GroundSlope *out);
#endif
#ifndef DECLARES_Ground_GetHeight_80043420
extern s32 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);
#endif
extern void Room_SetAreaBoxes_800433A0(s32 *data);
extern u8 *Room_BuildHalfMap_80043918(void);
extern void RoomGrid_Draw_80043AAC(void);
extern s32 Room_AreaMaskAt_8004628C(s32 x, s32 y, s32 z, s32 defaultAll);

// Collision node types (CollisionNode.type, Collision_Set_80071EA4's first argument) that have one registrant and one
// case in Collision_Update_800724DC (collision.c). From the callers' code: the player is registered only by
// Player_PlaceAtEntrance_80032BDC, the RC Car only by RCCar_Spawn_80099440, items only by Items_Update_80083D88 (its
// case runs Item_CheckPickup_80078918), the rings by Effect_UpdateRings_8006FF48 and the room-53 shockwave (case:
// Collision_RingVsPlayer_80077D78), and Spike's shots only by PlayerShots_Update_800857CC (case:
// Collision_SphereVsBodies_80077F48). The rest were seen in game with each gadget used and Collision_Set logged:
// COLLISION_NET from the Time Net (Spike's shape; the Water Net shot's own Collision_Set is from the code,
// WaterNet_ShotUpdate_8007C72C), COLLISION_PUNCH_FIST / _ARM from MagicPunch_Update_8007A574 (at the glove and halfway
// along the arm); COLLISION_NET_TARGET is the only body type the net can touch (from the code:
// Collision_UpdateAttack_800780E8, only type 3 stores the 8 contact; Monkey_CollisionOn_80033028, the Time Station
// bobbing body, the Final Get second phase); the two race goal types from Mechanism_RaceGoalUpdate_8013D010 only (from
// the code). 4 and 5 (Zako and boss bodies, 5 pushes 4), 6 and 7 (attack shapes of many owners; 7 is also the
// Slingshot's Projectiles_Move_80084D64), 10 and 11 stay numbers.
#define COLLISION_FREE -1           // Collision_Init / Collision_Remove; Collision_AllocNode takes a node below 0
#define COLLISION_PLAYER 1
#define COLLISION_RC_CAR 2
#define COLLISION_NET_TARGET 3
#define COLLISION_NET 8
#define COLLISION_ITEM 9
#define COLLISION_PUNCH_ARM 0xC
#define COLLISION_PUNCH_FIST 0xD
#define COLLISION_RACE_GOAL_MONKEY 0xE  // a monkey reached the race goal box first
#define COLLISION_RACE_GOAL_SPIKE 0xF   // Spike reached it
#define COLLISION_RING 0x10
#define COLLISION_PLAYER_SHOT 0x11

// The contact kind: the top nibble of a contact word (CollisionShape.contact >> 28, the same word in Zako, Player and
// Monkey), written by the collision code each frame. Seen in game: a Stun Club hit gives the enemy 0xB
// (Zako_IsHitBySpike_80052660 / Zako_UpdateAttackLatch_80052BE8), and Spike walking into an enemy's hit sphere gives 6
// (Zako_PopHitResult_8005830C). In the code
// 0xB is written on whatever an attack shape touches and 6 on the attack shape (and its owner) whose attack reached a
// body (Collision_UpdateAttack_800780E8, Collision_SphereVsBodies_80077F48). Collision_PushBodies_8007780C and the item
// pickup write the touching node's type instead, and type 1 is only ever Spike (COLLISION_PLAYER). The other kinds
// (4, 5, 0xA, 0xE, 0xF) stay numbers.
#define CONTACT_PLAYER 1            // touched by Spike's body
#define CONTACT_ATTACK_LANDED 6     // this attack shape reached a body
#define CONTACT_HIT_BY_ATTACK 0xB   // hit by an attack shape
#define CONTACT_NET 8               // a type-8 net shape touched a net target (or an item); from the code, every writer and reader is net-related (Item pickup too)
// The contact word's low 12 bits: the other node's index, stored as `id & 0xFFF` (three writers in collision.c store the plain id) and passed to
// Collision_GetShape_800721D0 by the readers (collision.c).
#define CONTACT_NODE_MASK 0xFFF

// An attack word (CollisionShape.attack, Zako.attack) whose reaction byte (attack & 0xFF00) is 0xB00 grabs Spike:
// Player_HandleContact_80067028 puts him in PLAYER_MODE_GRABBED and Player_UpdateGrabbed_80068694 holds him at the shape
// while it stays 0xB00 (player.c; Zako_AddGrabHitSphere_80058344). The other reaction bytes stay numbers.
#define ATTACK_GRAB 0xB00
// The reaction bytes that Player_HandleContact_80067028 turns into a hurt effect (Player_StartHurtEffect_8006C348),
// each seen in game on Spike with a held zako attack word: the word is shifted into the contact word (0xB0x01xxx) and
// the matching kind and SE follow; the looks are PLAYER_HURT_* (player.h).
#define ATTACK_HURT_FLAMES 0x200
#define ATTACK_HURT_BLUE_SPARKLES 0x300
#define ATTACK_HURT_ZIGZAGS 0x400

#endif
