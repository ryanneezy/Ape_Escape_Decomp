#ifndef ZAKO_H
#define ZAKO_H

// An animation of Zako.animTable: its first and last frame (the .ZED animation block holds count of these
// pairs; Zako_GetAnimTable_800520C8, Zako_UpdateAll_800511C4 wraps animFrame from end back to start).
typedef struct AnimRange {
    u16 start;              // 0x00 first frame of the animation
    u16 end;                // 0x02 last frame of the animation
} AnimRange;

// A .ZED animation block (at ZakoTypeData.animOfs): the count of AnimRange pairs, the pairs, then the frame data
// (Zako_GetAnimTable_800520C8: animTable = ranges, animData = &ranges[count]).
typedef struct ZakoAnimBlock {
    u16 count;              // 0x00
    u16 unk2;               // 0x02 file data: no code reads it, in retail or the prototype
    AnimRange ranges[1];    // 0x04
} ZakoAnimBlock;

// A ZAKO (regular enemy) slot: D_800E6A20_zako[16], 0xE4 bytes each
// (Game_ResetActors_80010B50 clears 0x39 words per slot; Zako_UpdateAll_800511C4 steps 0xE4).
// Each frame Zako_UpdateAll calls D_800AF430_zakoHandlers[type](slot); the handlers live in
// main (0x80053570..0x80055348) and in every BNS stage overlay. The first 0x60
// bytes are the object header shared with the player and the monkeys
// (include/player.h, include/monkey.h).
typedef struct Zako {
#ifdef APE_NATIVE
    void *model;                // 0x00  (SkinnedModel.model)
    void *colours;              // (SkinnedModel.colours)
    void *prims;                // (SkinnedModel.prims)
    void *bones;                // (SkinnedModel.bones)
    u8 *verts;                  // (SkinnedModel.verts)
    MATRIX *boneMats;           // (SkinnedModel.boneMats)
    uintptr_t animData;         // (SkinnedModel.anim)
#else
    s32 model;              // 0x00 model header
    u8 pad04[0xC];          // 0x04 same bytes as the model slots SkinnedModel.bones/colours/prims
                            //      (Model_BindAuto_80015BC0, ZakoAI_Type26_LoadModelAtZako_8013DF78 get this object as
                            //      its model)
    u8 *verts;              // 0x10 vertex array
    MATRIX *boneMats;           // 0x14 MATRIX * per bone
    s32 animData;           // 0x18 animation data (Zako_GetAnimTable_800520C8)
#endif
    s16 rootTrans[3];       // 0x1C root-bone translation
    s32 posX;               // 0x24 position
    s32 posY;               // 0x28
    s32 posZ;               // 0x2C
    u8 pad30[0x14];         // 0x30 the shared object layout's CollisionShape slots (moveX .. dir); only
                            //      Game_ResetActors_80010B50's clear of the whole slot touches it; no other access in
                            //      retail or the prototype
    s16 radius;                 // 0x44 collision radius (body shape at &posX, shape+0x20); hit spheres often use radius + 0x32
    s16 height;                 // 0x46 body height (CollisionShape.height at shape+0x22): the body centre is posY - height/2; forced to 20000 the enemy is culled (seen in game)
    s16 attack;                 // 0x48 attack word (shape+0x24, passed to hit spheres): low nibble = Spike damage, bits 8-15 hit reaction (0x200/0x300/0x400 SE+flash, 0x600 stun, 0xA00, 0xB00), 0xC00 also breaks surfaces
    s16 collFlags;              // 0x4A collision flags / knockback given (shape+0x26): 0x8000 solid (pushes Spike out), 0x4000 skipped by type-8 attacks, bits 8-13 knockback kind (0x100 push, 0x200 launch, 0x400 throw), low byte its table index
    s16 collNode;               // 0x4C collision node index (Collision_Set)
    s16 collLife;               // 0x4E collision shape life (shape+0x2A, CollisionShape.life): Collision_Set sets 0 for this type-4 body shape; zako code never touches it
    u32 contact;            // 0x50 bits 28-31 kind of object touching (0xB = hit by an attack shape), low 12 bits collider index
    u8 pad54[8];            // 0x54 the shared object layout's CollisionShape slots (unk30/floorObj); only
                            //      Game_ResetActors_80010B50's clear of the whole slot touches it; no other access in
                            //      retail or the prototype
    u16 animFrame;          // 0x5C
    s16 status;                 // 0x5E status seen by others through Zako_GetStatusBySpawn: 1 = killed/down (some types also set 1 while reacting to a hit, e.g. type 0x54), 2 = hit by an attack (contact kind 0xB) on the first latched frame (Zako_UpdateAttackLatch_80052BE8)
    SVECTOR dir;            // 0x60 facing (sin/cos of heading)
    u8 pad68[8];            // 0x68 only Game_ResetActors_80010B50's clear of the whole slot touches it; no other access
                            //      in retail or the prototype
    u16 roomObj;                // 0x70 room object carried by this zako (D_800EC410_game.roomObjs index from the spawn entry, 0xFFFF = none)
    u8 unk72;               // 0x72 only Game_ResetActors_80010B50's clear of the whole slot touches it; no other access
                            //      in retail or the prototype
    s8 unk73;               // 0x73 only Game_ResetActors_80010B50's clear of the whole slot touches it; no other access
                            //      in retail or the prototype
    s32 attach0;                // 0x74 attach point 0 (D_800E78C0_zakoAttachPoints record from Zako_AllocAttachPoint_80057160; bone point refreshed by Zako_UpdateAttachPoints when flags bit 13)
    s32 attach1;                // 0x78 attach point 1 (second D_800E78C0_zakoAttachPoints record; see attach0)
    s8 loopSE;                  // 0x7C looping sound slot (Sound_AddLoopEntry; -1 = none)
    u8 weight;              // 0x7D knockback scale
    u8 type;                // 0x7E enemy type, indexes D_800AF430_zakoHandlers
    u8 anim;                // 0x7F animation index into animTable
    u8 state;               // 0x80 AI state (per type)
    u8 life;                // 0x81 hit points, minus hit damage
    u8 kbMode;              // 0x82 knockback mode (ZAKO_KB_*; 5 a slide, from the code)
    u8 kbIndex;             // 0x83 index into the D_800AF410_knockbackTable knockback table
    u8 hitFlash;            // 0x84 0x14 on a hit
    u8 kbFrames;                // 0x85 frames since the knockback started; never read
    s16 groundY;            // 0x86 ground height cache
    AnimRange *animTable;   // 0x88 {start, end} frames per animation
    u16 pathLen;            // 0x8C patrol point count
    u8 pathIdx;             // 0x8E current patrol point
    u8 unk8F;                   // 0x8F per-type scratch byte: mostly a repeat counter (Type10/13/28 count to 3, Type11 to 5, Type57 2/5), also a hit cooldown (Type0B reload 0xA, Type39/56 0x1E, Type4A/6C 0x3C), an index (Type24 pylon point and Type50 side from zakoGen.live, Type1A segment number), and for Type06/6B a toggle
    void *path;             // 0x90 patrol points
    s16 velX;               // 0x94 added to the position (Obj_ApplyVelocity)
    s16 velY;               // 0x96
    s16 velZ;               // 0x98
    s16 homeX;              // 0x9A spawn position
    s16 homeY;              // 0x9C
    s16 homeZ;              // 0x9E
    s16 shadowSize;             // 0xA0 shadow size (0 = no shadow)
    s16 viewAngle;              // 0xA2 view-cone angle (4096 = 360 deg); only Zako_DebugDrawAreas_80058974 reads it
    s16 searchRadius;           // 0xA4 detection radius around home (player-in-range tests), from the spawn entry
    s16 areaRadius;             // 0xA6 territory radius around home (area limit, orbit radius), from the spawn entry
    s16 unkA8;              // 0xA8 for most types a speed in 1/8 units (Zako_StepSpeedRamp_80056DE4 caps it at maxSpeed*8; callers pass >>3 to the move helpers); mixed use: Type38 a 0/1 hop value, Type1D an unshifted speed. Type 3 reads it only in states 3 (chase), 6 and 12 (knockback slides)
    s16 orbitAngle;             // 0xAA orbit angle around home (per type also a bob/sway phase)
    s16 heading;            // 0xAC Obj_TurnToward
    s16 turnLeft;           // 0xAE turn steps remaining
    s16 turnSpeed;          // 0xB0 max turn step
    s16 turnStep;           // 0xB2 signed step per frame
    s32 hit[2];             // 0xB4 hit-sphere records (SLOT())
    s16 unkBC;                  // 0xBC per type: a target point X (Type10/13 dive, Type0A patrol, Type6C aim), also Type0D shot position, Type12/07 previous position
    s16 unkBE;                  // 0xBE per type: target point Y (Type10/13: Spike posY - 0xC8), mixed use as unkBC (Type0D shot Y, Type07 previous Y)
    s16 unkC0;                  // 0xC0 per type: target point Z, mixed use as unkBC
    s16 scaleX;             // 0xC2 per-axis scale when size == 0xFF
    s16 scaleY;             // 0xC4
    s16 scaleZ;             // 0xC6
    u8 size;                // 0xC8 scale in tenths (0xFF = use scaleX/Y/Z)
    u8 countdown;           // 0xC9 Obj_Countdown
    s8 parent;                  // 0xCA slot index of the zako that spawned this one
    s8 slot;                // 0xCB own index in D_800E6A20_zako
    u8 spawner;             // 0xCC spawn-point index (0xFF = none)
    u8 hitAnim;                 // 0xCD animation played when hit
    u8 prevAnim;            // 0xCE animation restored after knockback
    u8 monkeySignal;            // 0xCF signal from the monkey code (Zako_SignalBySpawn_80052CC0): 1 EnterNode, 3 InPlace, 4 RestoreStates; handlers clear it
    s32 groundTilt;             // 0xD0 ground slope under the zako (scratch 0x1F8003FC from Ground_GetHeight: x in the low half, z in the high half); tilts the shadow
    s16 rotX;               // 0xD4 Euler x (flags bits 22-23 == 1)
    s16 rotZ;               // 0xD6 Euler z
    s16 kbSlide;                // 0xD8 slide knockback speed <<3 (kbMode 5)
    u8 kbSlideDecel;            // 0xDA slide knockback deceleration per frame
    u8 kbForce;                 // 0xDB forced knockback mode (nonzero overrides the kind from the hit)
    u8 drops;               // 0xDC drop table index (D_800AF3E0_zakoDropTables)
    u8 unkDD;                   // 0xDD per-type scratch byte: Type38 hop flag (Leap clears, Hop sets 1), Type57 random 0/1 mode, Type6A/6B a flag cleared on a hit, Type09 the current model (0xFF at init, compared with anim)
    u8 unkDE;                   // 0xDE per-type scratch byte: Type36/42/6B a body hit-sphere cooldown (counts down, reloads 0xA), Type1E/3C the handle returned by TrickCastle_AddEffect_8013D54C
    u8 orbitStep;               // 0xDF orbit angle step (from speed / areaRadius)
    union {
        u32 w;              // bit 3 initialised, bit 4 active, bits 22-23 rotation mode
        u16 h[2];
        u8 b[4];
        struct {
            u32 b0 : 1;
            u32 collOff : 1;    // bit 1: body collider removed
            u32 offscreen : 1;  // bit 2: not visible this frame
            u32 init : 1;       // bit 3
            u32 active : 1;     // bit 4
            u32 kbWall : 1;     // bit 5: knockback hit a step and reversed
            u32 pathBack : 1;   // bit 6: walking the patrol path backwards
            u32 b7 : 1;
            u32 groundValid : 1; // bit 8: groundY/groundTilt cached this frame
            u32 wideCull : 1;   // bit 9: use the wide off-screen margin (+500, far limit)
            u32 bounced : 1;    // bit 10: knockback/leap already bounced once, next landing ends it
            u32 b11 : 1;
            u32 hittable : 1;   // bit 12: Spike's attacks can hit it
            u32 hasAttach : 1;  // bit 13: attach points (attach0/attach1) are updated
            u32 hasColl : 1;    // bit 14: has a body collider
            u32 b15 : 1;
            u32 b16 : 1;
            u32 attackLatch : 1; // bit 17: contact kind 0xB (hit by an attack shape) was seen last frame; touching Spike
                                //         (kind 6) does not set it (seen in game)
            u32 noFallKill : 1; // bit 18: exempt from the fell-below-home kill (homeY + 0x800) in Zako_UpdateAll, its only reader;
                                //         set by Zako_InitGenerator for types 0x6F, 0x23, 0x57, 0x2E, 0x40, 0x45, 0x3D, 0x1A. Held 0x900
                                //         below home, a type-3 enemy died at once without it and survived with it
                                //         (seen in game)
            u32 orbitRev : 1;   // bit 19: orbit runs backwards
            u32 kbDone : 1;     // bit 20: knockback motion finished
            u32 b21 : 1;
            u32 rotMode : 2;    // bits 22-23 (1 = rotX/rotZ Euler)
            u32 b24 : 2;        // bits 24-25, read as a pair (Zako_Defeat_80051F3C, Zako_PlayHitEffect_80052884)
            u32 rainbow : 1;    // bit 26: draw with the rainbow colour cycle
            u32 lockOn : 1;     // bit 27: registered as a lock-on target with its collider
            u32 b28 : 1;
            u32 b29 : 1;
            u32 b30 : 1;
            u32 b31 : 1;
        } bits;             // some handlers use bitfield stores
    } flags;                // 0xE0
} Zako;

// The ZAKO generator and frame-hook state: D_800E7860_zakoGen, 0x10 bytes, directly after
// D_800E6A20_zako[16] and ending at D_800E7870_zakoSpawnSlots. Zako_InitGenerator_80057FF0 picks the
// mode from the generator zako's type; Zako_UpdateAll_800511C4 then calls
// D_800AF654_zakoGenHandlers[mode]() every frame. Stage overlays also write a "ride point" here
// (types 0x0B and 0x29).
typedef struct ZakoGen {
    u8 mode;                // 0x00 ZAKO_GEN_*, indexes D_800AF654_zakoGenHandlers (set by Zako_InitGenerator)
    u8 live;                // 0x01 live count of generated zako (++ on spawn, -- when one dies); some stage types use it as a running index instead (0x24, 0x50, 0x6B, 0x20 segment count). Alias D_800E7861_zakoGenLive
    u8 slot;                // 0x02 D_800E6A20_zako slot of the generator zako (its home/searchRadius/areaRadius set the spawn area)
    u8 altPlaceBurstLeft;       // 0x03 burstLeft value whose spawn uses the alternative placement (Zako_Generator3: rand % 2 at burst start, so 1 = the 2nd spawn, 0 = none). That placement is areaRadius from home if Spike is inside areaRadius, else 0x64+rand from Spike if inside searchRadius, else searchRadius/2 from home; other spawns go 0x320+rand from home
    u8 burstLeft;           // 0x04 Generator3: spawns left in the current burst (2 when zakoCtl+0x12 triggers, -1 per spawn)
    u8 hookCount;           // 0x05 number of D_800B8DE0_zakoFrameHooks registered (max 2). Alias D_800E7865_zakoFrameHookCount
    u16 timer;              // 0x06 generator frames until the next spawn
    s16 rideX;              // 0x08 ride point (types 0x0B/0x29 carriers write it; Zako_PlaceRoomObjAtRidePoint_80051760 moves the carried room object here)
    s16 rideY;              // 0x0A
    s16 rideZ;              // 0x0C
    u16 pad0E;              // 0x0E no access in retail or the prototype
} ZakoGen;

// ZakoGen.mode, from the code only (not seen at work): the generator Zako_UpdateAll_800511C4 runs every update, the
// one reader (D_800AF654_zakoGenHandlers[mode]); Zako_InitRoom_800505E8 writes NONE, Zako_InitGenerator_80057FF0 the
// others from the generator zako's type. Counts are per update.
#define ZAKO_GEN_NONE 0     // Zako_GeneratorNone_800576A0, which does nothing
#define ZAKO_GEN_DROP 1     // type 0x23: with fewer than 3 live and Spike inside the areaRadius square round its home,
                            // a 1-in-16 roll spawns a type 0x23 0xFA0 above Spike's y (y grows down), 400-655 from him
                            // in x / z when he is inside the searchRadius square, else on the searchRadius circle
                            // round its home
#define ZAKO_GEN_COPY 2     // types 0x2E, 0x40, 0x45: with fewer than 3 live and the spawn timer at 0, its own type;
                            // 0x2E with no distance test (timer 30-59), the others (and 0x2E when that spawn fails)
                            // only with Spike between areaRadius and searchRadius from its home (timer 0, 240-495 in
                            // room 0x2C)
#define ZAKO_GEN_BURST 3    // type 0x3D: when ZakoCtl.genTrigger reads 1 and no burst runs, two type-0x3D spawns 10
                            // apart round its home or Spike
#define ZAKO_GEN_STREAM 4   // type 0x57: its own type each time the timer runs out (40-79), with no live limit

// One spawn entry of the room's .ZED enemy file (0x20 bytes), in the list at
// ZakoCtl.spawns. Zako_Spawn_800508D8 fills a slot from it (type, position, radii,
// room object, path); Zako_RunSpawners_80050B24 treats entries with a spawn count as
// spawn points.
// The header of a room's .ZED enemy file (Game.zakoData).
typedef struct ZedHeader {
    s32 magic;              // 0x00 ".ZED"
    u16 spawnCount;         // 0x04 spawn entry count
    u16 pathCount;          // 0x06 path table entry count
    s32 spawnsOfs;          // 0x08 file offset of the spawn entries
    s32 pathsOfs;           // 0x0C file offset of the path table
} ZedHeader;

typedef struct ZakoSpawn {
    u16 type;               // 0x00 enemy type (Zako_InitRoom places types below 0xB7 that Zako_IsNotPlacedType_800505A0 allows; Zako_FindEntryByType_80052008)
    s16 x;                  // 0x02 position
    s16 y;                  // 0x04
    s16 z;                  // 0x06
    u16 searchRadius;       // 0x08 -> Zako.searchRadius
    u16 areaRadius;         // 0x0A -> Zako.areaRadius
    u16 roomObj;            // 0x0C -> Zako.roomObj (0xFFFF = none)
    u16 path;               // 0x0E patrol path index for Zako_SetPath_800583DC (0xFFFF = none)
    u16 spawnCount;         // 0x10 spawn point: spawns left (Zako_RunSpawners, -1 per spawn; shown by Zako_DebugDrawAreas)
    u16 spawnRadius;        // 0x12 spawn point: spawns once Spike is farther than this in x/z
    u8 pad14[2];            // 0x14 file data: no code reads it, in retail or the prototype
    u8 spawned;             // 0x16 1 while it has a live zako: set by Zako_Spawn, cleared by Zako_Kill_80051EB8;
                            //      Zako_SaveRoomKills_800509EC records 0 as killed
    u8 pad17[9];            // 0x17 file data: no code reads it, in retail or the prototype
} ZakoSpawn;

// The ZAKO room and debug state: D_800E7890_zakoCtl, 0x30 bytes, ending at
// D_800E78C0_zakoAttachPoints. Zako_InitRoom_800505E8 points it at the room's .ZED
// file and resets it. Bytes 0x14-0x21 are the developer menu's ZAKO window
// (Zako_InitDebugMenu_8005880C binds them; the names are its labels). Many fields
// are also reached through absolute aliases, which stay as they are:
// D_800E7894_zakoSpawnPoints = spawns, D_800E7898_zakoPaths = paths, D_800E78A0_zakoCount = count,
// D_800E78A2_zakoGenTrigger = genTrigger, D_800E78A4_zakoMask = mask,
// D_800E78A5_zakoAreaDisp = areaDisp, D_800E78A8_zakoLife = life, D_800E78AB_zakoSearchLen = searchLen,
// D_800E78AC_zakoValue2 = value2, D_800E78AD_zakoValue3 = value3, D_800E78AE_zakoSize = size,
// D_800E78AF_zakoWeight = weight, D_800E78B0_zakoTime = time, D_800E78B1_zakoHoming = homing.
typedef struct ZakoCtl {
    void *file;             // 0x00 the room's .ZED file (D_800EC410_game.zakoData, magic ".ZED")
    ZakoSpawn *spawns;      // 0x04 spawn entries (file + header +8)
    void *paths;            // 0x08 patrol paths (file + header +0xC; Zako_SetPath_800583DC)
    s16 spawnCount;         // 0x0C number of spawn entries (header +4)
    s16 pathCount;              // 0x0E header +6: the number of 8-byte entries in the paths table (measured on all 84 .ZED files of the PAL disc: the table always ends at 8 x this, and every ZakoSpawn.path is below it); no code reads it (seen in game: only Zako_InitRoom writes it)
    s16 count;              // 0x10 zako slots in use: one per placed entry (Zako_UpdateAll / Zako_DrawAll loop bound)
    u8 genTrigger;          // 0x12 1 arms generator mode 3 (Zako_TriggerGenerator_80052D0C); Zako_Generator3_80057CD0 clears it
    u8 unk13;               // 0x13 set by Unused_SetZakoCtl13_80052D18 (no callers), cleared per room
    u8 mask;                // 0x14 "Mask": nonzero stops Zako_Update_80050C54
    u8 areaDisp;            // 0x15 "AreaDisp": 1 or more draws spawn areas (Zako_DebugDrawAreas), 2 or more body boxes too
    u8 walkSpd;             // 0x16 "Walk  spd"
    u8 chaseSpd;            // 0x17 "Chase spd"
    u8 life;                // 0x18 "Life" (1 per room; Zako_DebugSetLife_800587BC copies it to every slot)
    s8 kbMode;              // 0x19 "dwn,hbk,jmp": knockback override in Zako_ApplyKnockback / Zako_UpdateKnockback
    s8 value1;              // 0x1A "value 1 (+v)": added to speeds (Zako_StepSpeedRamp callers, knockback speed)
    u8 searchLen;           // 0x1B "Search len"
    s8 value2;              // 0x1C "value 2 (-v)": subtracted from speeds (knockback angle)
    s8 value3;              // 0x1D "value 3(act)" (Zako_UpdateKnockback)
    u8 size;                // 0x1E "Size(1/10)"
    s8 weight;              // 0x1F "Weight   5+": subtracted from the knockback scale; 0 per room
    u8 time;                // 0x20 "time"
    u8 homing;              // 0x21 "Homing"
    u8 unk22;               // 0x22 no access in retail or the prototype
    u8 attachCount;         // 0x23 D_800E78C0_zakoAttachPoints records handed out (Zako_AllocAttachPoint_80057160, max 10)
    u8 pad24[0xC];          // 0x24 no access in retail or the prototype
} ZakoCtl;

extern Zako D_800E6A20_zako[16];
extern ZakoGen D_800E7860_zakoGen;
extern void Zako_DisableCollision_80051E54(Zako *);
extern void Zako_TakeHit_80052600(Zako *);
extern void Zako_PlayHitEffect_80052884(Zako *);
extern void Zako_Defeat_80051F3C(Zako *);
extern void Zako_PlayCycleSE_80054240(Zako *);
#ifndef DECLARES_Obj_ApplyVelocity_80055510
extern void Obj_ApplyVelocity_80055510(Zako *);
#endif
extern void Zako_InitOrbit_80055F3C(Zako *, s32);
extern void Zako_TurnToPlayer_8005698C(Zako *);
extern s32 Zako_IsSpikeInBoxXYZ_80057014(Zako *, s32);
extern s32 Zako_UpdateLeap_800572EC(Zako *);
extern s32 Obj_Countdown_800558AC(Zako *, s32);

// defined elsewhere; declared here for the prototypes below
struct Actor;
struct AttachPoint;
struct BoundModel;
struct CollisionShape;
struct UnkE78C0;

extern void ZakoAI_SetupOnly_80055348(Zako *z);
extern s32 Zako_IsOutsideArea_80055390(Zako *z, s16 margin);
extern void Zako_ShakeCamera_800553EC(Zako *z, void *shake);
extern void Zako_WalkSnap_80055480(Zako *z);
extern void Zako_SetMoveDir_80055544(Zako *z, s16 *dir, s32 speed, s16 headingOffset);
extern void Zako_MoveTowardHome_80055694(Zako *z, s32 speed, s32 headingOffset);
extern s32 Zako_MoveToPoint_80055738(Zako *z, s16 x, s16 y, s16 zPos, s32 speed);
#ifndef DECLARES_Zako_WalkToXZ_80055AC0
extern s32 Zako_WalkToXZ_80055AC0(Zako *z, s32 targetX, s32 targetZ, s32 step);
#endif
extern void Zako_SetRandomDir_80055D48(Zako *z, s16 speed, s16 headingOffset);
#ifndef DECLARES_Zako_Wander_80055DE0
extern int Zako_Wander_80055DE0(struct Actor *actor, s16 speed, s16 headingOffset);
#endif
extern s16 Zako_AnimPhaseWave_80056030(Zako *z, s16 a, s16 b, s32 offset);
extern void Zako_RunFromPlayer_80056148(Zako *z, s16 speed);
#ifndef DECLARES_Zako_OrbitPoint_80056258
extern void Zako_OrbitPoint_80056258(Zako *z, s16 cx, s16 cz, s16 radius, s16 step);
#endif
extern s16 Zako_MoveAboveGround_80056400(Zako *z, s16 height);
extern s32 Zako_IsPlayerOutOfRange_8005656C(Zako *z, s32 x, s32 y, s32 zPos, s16 radius);
extern s32 Zako_PlayerBehind_80056734(Zako *z, s32 fovDeg, s32 minDot, s16 radius);
extern s32 Zako_SeesPlayer_800567D8(Zako *z, s32 fovDeg, s32 minDot, s16 radius);
extern void Zako_Respawn_80056B04(Zako *z, Vec3i *pos, s16 parent);
extern Zako *Zako_SpawnType_80056BE4(s16 type, s32 pos, s16 parent);
#ifndef DECLARES_Zako_StepSpeedRamp_80056DE4
extern s32 Zako_StepSpeedRamp_80056DE4(Zako *z, s16 maxSpeed, s32 accel, s32 decel);
#endif
#ifndef DECLARES_Zako_SetStateAnim_80056E70
extern void Zako_SetStateAnim_80056E70(Zako *z, u8 state, u8 anim);
#endif
extern s32 Zako_IsSpikeInBoxXZ_80057084(Zako *z, void *box);
extern struct UnkE78C0 *Zako_AllocAttachPoint_80057160(Zako *z, s16 bone, s16 vertex);
extern void Zako_SpawnHitEffect_800573C0(Zako *z, s32 dx, s32 dy, s32 dz);
extern void Zako_SpawnDeflectRing_8005740C(Vec3u *pos);
#ifndef DECLARES_Zako_SpawnDeflectSparks_8005746C
extern void Zako_SpawnDeflectSparks_8005746C(Zako *z, s32 dx, s32 dy, s32 dz);
#endif
extern void Zako_SpawnEffect_80057524(Zako *z, s16 effectId, s32 dx, s32 dy, s32 dz);
extern s32 Zako_AddFrameHook_800575A8(void *hook);
extern void Zako_EmptyStub_80058154(Zako *z, s16 radius);
#ifndef DECLARES_Zako_AddHitSphere_8005815C
extern struct CollisionShape *Zako_AddHitSphere_8005815C(Zako *z, s16 radius, s16 px, s16 py, s16 pz, s16 attack, s16 collFlags);
#endif
extern s32 Zako_AddHitSphereNear_80058240(Zako *z, s16 radius, s16 px, s16 py, s16 pz, s16 attack, s16 collFlags);
#ifndef DECLARES_Zako_AddGrabHitSphere_80058344
extern void Zako_AddGrabHitSphere_80058344(s32 obj, Vec3s *point, s16 radius);
#endif
#ifndef DECLARES_Zako_AddHitSphereAttack800_8005838C
extern void Zako_AddHitSphereAttack800_8005838C(s32 obj, Vec3s *point, s16 radius, s16 collFlags);
#endif
extern s16 Zako_IsNearPathPoint_8005848C(Zako *z, Vec3i *pos, s32 radius, u8 point);
#ifndef DECLARES_Zako_NextPathPoint_800584E8
extern void Zako_NextPathPoint_800584E8(Zako *z, s8 pingPong);
#endif
extern s32 Zako_FollowPath_800585F0(Zako *z, s16 speed, s8 pingPong, s8 use3D);
extern void Zako_WarpToPathPoint_80058658(int z, int point);

// src/game/enemies/enemy_shot.c
#ifdef APE_NATIVE
extern s32 EnemyShot_Spawn_80059324(SVECTOR *pos, void *owner, s32 type, uintptr_t param);
#else
extern s32 EnemyShot_Spawn_80059324(SVECTOR *pos, void *owner, s32 type, s32 param);
#endif
extern void EnemyShots_Init_80059300(void);
extern void EnemyShots_UpdateAndDraw_80059B28(void);

// src/game/enemies/zako.c
extern s32 Obj_IsOffscreen_80051430(VECTOR *pos, s32 yOffset, s32 wide);
extern void Zako_GetBonePoint_80051640(Zako *z, s32 bone, s32 vert, struct AttachPoint *out);
extern void Zako_DrawModel_80051AC4(s32 *ot, s32 *verts, struct BoundModel *obj, s32 tint);
#ifndef DECLARES_Zako_EnableCollision_80051DEC
extern void Zako_EnableCollision_80051DEC(Zako *z);
#endif
extern void Zako_Kill_80051EB8(Zako *z, s32 countKill);
extern void Zako_SetTypeModel_80052058(Zako *z, s32 type);
#ifdef APE_NATIVE
extern uintptr_t Zako_GetAnimTable_800520C8(Zako *obj, s32 type);
#else
extern s32 Zako_GetAnimTable_800520C8(Zako *obj, s32 type);
#endif
extern void Zako_DropItems_8005218C(Zako *z);
extern void Zako_ApplyKnockback_8005242C(Zako *z, struct CollisionShape *shape);
extern s32 Zako_TakeDamage_800525C0(Zako *z, struct CollisionShape *hit);
#ifndef DECLARES_Zako_MoveGetGround_800527AC
extern short Zako_MoveGetGround_800527AC(Zako *actor);
#endif
#ifndef DECLARES_Zako_GetStatusBySpawn_80052C6C
extern u16 Zako_GetStatusBySpawn_80052C6C(s16 spawn);
#endif
extern s32 Zako_GetHomeBySpawn_80052D24(s32 spawn, Vec3i *out);
extern void Zako_InitRoom_800505E8(void);
extern void Zako_ClearRoomKills_800509C4(void);
extern void Zako_SaveRoomKills_800509EC(void);
extern void Room_EmptyStub_80050B1C(void);
extern void Zako_Update_80050C54(void);
extern void Zako_SetAnimSet_80052154(Zako *z, s32 type);
extern s32 Zako_KnockbackBounce_800526A8(Zako *obj, s16 ground);
extern void Zako_SignalBySpawn_80052CC0(s16 spawnIdx, s8 signal);
extern void Zako_TriggerGenerator_80052D0C(s8 trigger);

// src/game/enemies/zako_debug.c
extern void Zako_DebugDrawBox_800590EC(VECTOR *pos, s32 w, s32 h);
extern void Zako_InitDebugMenu_8005880C(void);
extern void Zako_DebugDrawAreas_80058974(void);

// src/game/enemies/zako_util.c
extern void Zako_MoveTowardPlayer_800555F8(Zako *z, s32 speed);
extern void Zako_StepOrbitAngle_80055A08(Zako *z, s16 speed);
extern s32 Zako_ReturnToHomeY_80055BBC(Zako *z, s16 speed);
extern void Zako_ChasePlayer_80055C20(Zako *z, s16 speed);
extern s32 Zako_FleePlayer_80055C9C(Zako *z, s16 speed);
extern void Zako_OrbitHome_80055E8C(Zako *z, s16 speed);
extern void Zako_SetForwardVel_80056220(Zako *z, s16 speed);
extern s16 Zako_WalkOnGround_80056364(Zako *z, s16 maxDrop);
extern s32 Zako_FallToGround_800564AC(Zako *z);
extern s32 Zako_IsPlayerOutOfRangeY_8005650C(Zako *z, s32 y);
extern s32 Zako_IsInViewCone_800565E4(Zako *z, s32 fovDeg, s32 minDot, s32 dx, s32 dz);
extern s32 Zako_SeesPlayerFromHome_80056694(Zako *z, s32 fovDeg, s32 minDot);
extern void Obj_TurnToward_8005687C(Zako *z, s16 dx, s16 dz, s16 offset, s16 maxStep);
extern s32 Zako_FindSlotByType_800569E4(s16 type, s16 active);
extern s16 Zako_GetGroundY_80056C78(Zako *z, s16 dx, s16 dy, s16 dz);
extern void Zako_PlaceRandomAroundHome_80056D00(Zako *z, s16 radius);
extern s32 Math_InSquareXZ_80056E9C(s32 x, s32 z, s32 half);
extern void Zako_ClampAnimFrame_800570F4(Zako *z, s32 n);
extern void Zako_LeapAtPlayer_800571E4(Zako *z);
extern void Zako_ClearFrameHooks_80057578(void);
extern void Zako_RunFrameHooks_8005762C(void);
extern void Zako_InitGenerator_80057FF0(Zako *z, s32 type, s32 param);
extern u32 Zako_PopHitResult_8005830C(Zako *z, s32 slot);
extern void Zako_SetPath_800583DC(Zako *z, s32 pathId);
extern s16 Zako_MoveToPathPoint_80058420(Zako *z, u8 point, s8 use3D, s16 speed);
extern void Zako_FacePathPoint_8005868C(Zako *z, s16 idx);

// src/game/enemies/zako_ai.c
extern void Zako_UnmarkParentKills_80054A28(s32 *killMask);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
#ifndef DECLARES_D_800E6A7E_zako0Status
extern u16 D_800E6A7E_zako0Status;
#endif
extern u8 D_800E7861_zakoGenLive;
extern ZakoCtl D_800E7890_zakoCtl;
extern s16 D_800E78A0_zakoCount;
extern u8 D_800E78A2_zakoGenTrigger;
#ifndef DECLARES_D_800E78A4_zakoMask
extern u8 D_800E78A4_zakoMask;
#endif
extern u8 D_800E78A5_zakoAreaDisp;
extern s8 D_800E78AC_zakoValue2;

// Zako.flags.w bits, named after the members of the flags bitfield above (each member's comment gives its evidence).
// ATTACK_LATCH and NO_FALL_KILL were checked in the game; the others are code-proof (each bit's setters and readers in
// zako.c / zako_util.c). Bits 21 and 24-25 are named just below; bits 0, 7, 11, 15, 16 and 28-31 have
// no name and stay numbers, as does any mask that holds one of them.
#define ZAKO_FLAG_COLL_OFF 0x2
#define ZAKO_FLAG_OFFSCREEN 0x4
#define ZAKO_FLAG_INIT 0x8
#define ZAKO_FLAG_ACTIVE 0x10
#define ZAKO_FLAG_KB_WALL 0x20
#define ZAKO_FLAG_PATH_BACK 0x40
#define ZAKO_FLAG_GROUND_VALID 0x100
#define ZAKO_FLAG_WIDE_CULL 0x200
#define ZAKO_FLAG_BOUNCED 0x400
#define ZAKO_FLAG_HITTABLE 0x1000
#define ZAKO_FLAG_HAS_ATTACH 0x2000
#define ZAKO_FLAG_HAS_COLL 0x4000
#define ZAKO_FLAG_ATTACK_LATCH 0x20000
#define ZAKO_FLAG_NO_FALL_KILL 0x40000
#define ZAKO_FLAG_ORBIT_REV 0x80000
#define ZAKO_FLAG_KB_DONE 0x100000
// Bit 21: the handler keeps running while kbMode is nonzero (Zako_UpdateAll_800511C4); Zako_EndKnockback_80052900 at
// life 0 calls Zako_EnableCollision_80051DEC instead of Zako_Defeat_80051F3C (seen in game when forced on; the
// EndKnockback branch from the code).
#define ZAKO_FLAG_HANDLER_IN_KNOCKBACK 0x200000
// Bits 24-25 (`b24`), read as a pair: Zako_Defeat_80051F3C and Zako_PlayHitEffect_80052884. Pair = 2: the defeat
// spawns EFFECT_EXPLOSION (0x102) instead of EFFECT_FLASH_WHITE (0x106) (seen in game). Pair = 1 only changes the hit
// SE (from the code; the defeat effect was seen unchanged).
#define ZAKO_FLAG_DEFEAT_EXPLOSION 0x2000000
#define ZAKO_FLAG_HIT_KIND_MASK 0x3000000
#define ZAKO_FLAG_ROT_MODE 0xC00000     // the 2-bit rotMode field, read as one value by Zako_CalcMatrix_800518CC
// The rotMode field's values (bitfield stores) and the same values in the word, from the code: the field's one reader,
// Zako_CalcMatrix_800518CC, builds the body matrix from the facing in x / z only for YAW, from rotX, the heading and
// rotZ (RotMatrixYXZ) for EULER, and from the whole facing vector for DIR (3 reads as DIR). Not seen at work.
#define ZAKO_ROT_MODE_YAW 0
#define ZAKO_ROT_MODE_EULER 1
#define ZAKO_ROT_MODE_DIR 2
#define ZAKO_FLAG_ROT_EULER 0x400000
#define ZAKO_FLAG_ROT_DIR 0x800000

// Zako.kbMode, the knock-back a hit starts (Zako_ApplyKnockback_8005242C / Zako_UpdateKnockback_80052A44), seen on a
// type 0x03 in Fossil Field room 0x01 hit once by a Stun Club swing (the club put in Spike's hand by a RAM write), its
// life written 1 by hand, Spike placed 150 from it in x and his facing written toward it; cookies held at 5 by hand.
// SLIDE (from the code: a hit whose shape's knock-back class is not COLLSHAPE_KNOCK_AIRBORNE when kbForce is 0, or
// the debug override below) was seen only with that override written by hand.
#define ZAKO_KB_NONE 0                  // before the hit, and again from the knock-back's end
#define ZAKO_KB_AIRBORNE 4              // from the club's hit (the same row), 52 and 53 VSyncs in two runs: it rose
                                        // 368 in y, came down, bounced up 88 and settled, 311 from its start in z
                                        // (seen in RAM; the same in both); 19 VSyncs in, an orange shape above Spike
                                        // (seen in game). With its life at 0 its defeat came on the row it went
                                        // back to ZAKO_KB_NONE (status 1, two items dropped: seen in RAM in one run;
                                        // from the code the end calls Zako_Defeat_80051F3C)
#define ZAKO_KB_SLIDE 5                 // pushed back along the ground and kept at the ground height, moving
                                        // Zako.kbSlide >> 3 each update while kbSlide falls by kbSlideDecel, until
                                        // kbSlide is under 11 or the ground changes by more than 0x80 (from the
                                        // code). Seen in RAM on the same type 0x03 and set-up as above (its life not
                                        // written; the hit took it from 2 to 0), with ZakoCtl.kbMode written
                                        // ZAKO_DEBUG_KB_SLIDE, value 1 written 35 and value 2 written 20 by hand at
                                        // load: from the hit's row, 28 VSyncs; put down 101 in y onto the ground on
                                        // its third row (17 in z on that row); by its 15th row, where kbSlide went
                                        // below 11, 63 in x and 11 in z from its start; back to ZAKO_KB_NONE 14
                                        // VSyncs later with its defeat (status 1)

// ZakoCtl.kbMode, the ZAKO debug menu's override of the knock-back kind (its row is labelled "dwn,hbk,jmp", but
// nothing in the menu ties a label to a value: the row prints a number). From the code: Zako_ApplyKnockback_8005242C
// gives every hit zako ZAKO_KB_AIRBORNE with the menu's value 1 as the speed and value 2 as the angle in degrees for
// 1, ZAKO_KB_SLIDE with value 1 as the speed and value 2 as the slowing for 2, and the hit's own kind for any other
// value (the speed then scaled by the zako's weight, as every knock-back speed is: 35 gave 17 on this type);
// Zako_UpdateKnockback_80052A44 adds value 3 instead of the table's gravity while it is 1. Seen in RAM, each written
// by hand at load with its values in Fossil Field room 0x01 (the type-0x03 set-up of ZAKO_KB_SLIDE above):
#define ZAKO_DEBUG_KB_AIRBORNE 1        // with values 35, 45 and 4 written: ZAKO_KB_AIRBORNE from the hit's row, 44
                                        // VSyncs; up 84 in y, its y speed -24 growing by 4 each update, down 131,
                                        // a bounce up 24; 432 in z; life 2 to 0 by the hit, back to ZAKO_KB_NONE
                                        // with its defeat (status 1)
#define ZAKO_DEBUG_KB_SLIDE 2           // ZAKO_KB_SLIDE (above)
#define ZAKO_FLAG_RAINBOW 0x4000000
#define ZAKO_FLAG_LOCK_ON 0x8000000

// Zako.state per enemy type (the numbers mean something else for every other type). Each value here was seen with that
// behaviour in the running game unless its comment says from the code or not seen; a type's own code
// uses its own set only. Durations are in VSyncs; the game updates every second VSync.
// Types 0x03 / 0x0E / 0x49 (ZakoAI_Type03_0E_49_80053570), Fossil Field: Spike walking at it gives 1 -> 2 -> 3 -> 6 ->
// 7 -> 1, contact alone 3 -> 6 -> 7 -> 1, and 5 in another slot (seen in game). 4 lasts one frame only, at the area edge (from the code, not
// seen). 10-12 are type 0x49 only: 10 -> 11 -> 12 -> 5 (seen in game with state 10 forced).
#define ZAKO_T03_0E_49_STATE_WANDER 1
#define ZAKO_T03_0E_49_STATE_HOP 2        // the hop on spotting Spike
#define ZAKO_T03_0E_49_STATE_CHASE 3
#define ZAKO_T03_0E_49_STATE_LEFT_AREA 4
#define ZAKO_T03_0E_49_STATE_GO_HOME 5
#define ZAKO_T03_0E_49_STATE_SLIDE_BACK 6 // after its hit sphere touched Spike
#define ZAKO_T03_0E_49_STATE_RUN_AWAY 7   // then runs from Spike, then ZAKO_T03_0E_49_STATE_WANDER
#define ZAKO_T49_STATE_HOPS 10
#define ZAKO_T49_STATE_LEAP 11
#define ZAKO_T49_STATE_LEAP_END 12
// Types 0x05 / 0x21 / 0x31 (ZakoAI_Type05_21_31_80053EB8), room 0x12: 2 -> 3 -> 8 -> 6 -> 1 -> 9 (seen in game); 9 -> 2
// on spotting Spike is from the code.
#define ZAKO_T05_21_31_STATE_WALK_HOME 1
#define ZAKO_T05_21_31_STATE_WIND_UP 2
#define ZAKO_T05_21_31_STATE_CHARGE 3
#define ZAKO_T05_21_31_STATE_UNWIND 6     // the charge's animation (2) played backwards (from the code), then ZAKO_T05_21_31_STATE_WALK_HOME
#define ZAKO_T05_21_31_STATE_SPIN_DOWN 8
#define ZAKO_T05_21_31_STATE_IDLE 9       // at home, watching the area

// Type 0x3F (ZakoAI_Type3F_Update_8013FB34, the walker with jets, bns.07D000), room 0x3E: 1 -> 2 -> 3 -> 4 -> 19 -> 17
// -> 18 -> 12 -> 14 -> 13 -> 8 (seen in game). 5, 9-11 and 15 were seen with a forced setup (life 0, the grab, a fall
// below the kill line); 22 was also reached on its own. A slot revived by RAM writes keeps its collision off
// (its body shape is removed when it dies: Zako_Kill_80051EB8 and the type's own explosion turn collision off; this
// handler never adds it back, from the code), so in three runs made
// that way no swing or punch made a hit contact on it: the slot revived, its life written 2 (first two runs) or left
// at 20, the Stun Club (first two) or the Magic Punch put in Spike's hand and Spike placed 1,000 from it in x, all by
// RAM writes at load; Spike's position then held behind it along its facing by hand, 250 and 120 from it from a few
// rows into its first 18 with his facing written toward it before a swing every 30 VSyncs, and 400 from it from its
// first 2 while it was in 2-4 or 17-19 (re-set every 5 VSyncs) with his facing written toward it before each punch,
// the right stick up for 40 VSyncs every 70; cookies held at 5. In the first two he hung from and climbed a ledge and
// fell as it jumped, and in the second he was knocked down (0x1D-0x21) while it hovered, 12 VSyncs before it landed;
// in the third, after its dash it went 3 -> 4 -> 23 -> 22, out of the hold, and standing where last placed he was
// knocked down (0x1D, 0x1E), carried off the floor's edge and fell into a pit (PLAYER_STATE_PIT_FALL), and the room
// restarted; causes not told apart. From the code a hit from behind is an attack contact (kind 0xB) whose shape is not
// the RC Car's, with Spike in the rear half of its facing and within 0x600 of it in y (its flag bit 2 clear), at life
// above 0 and not in ZAKO_T3F_STATE_HIT_TAKEOFF; any other such contact makes sparks and SE 0x67. The hit states below
// were seen in RAM in a fourth run made as the third but with Zako_EnableCollision_80051DEC called by hand on the slot
// once at load (after the revive) and the hold kept from its first 2 to the record's end: three punches from behind
// took 6 life each (20 -> 14 -> 8 -> 2), each giving 20 -> 6 -> 7 -> 8 -> 4, and the fourth the last 2: 5 -> 21. Held
// at its height while it was in the air, Spike was in PLAYER_STATE_FALL (0x24) for 92 VSyncs and then landed hurt
// (0x4B, 128 VSyncs), three times; what hurt him was not told apart.
#define ZAKO_T3F_STATE_WAIT 1           // waits until Spike is in the territory
#define ZAKO_T3F_STATE_DASH 2           // dashes across the room, away from Spike
#define ZAKO_T3F_STATE_DASH_END 3       // after the dash: 68 VSyncs in two runs (the slot revived and Spike placed
                                        // 1,000 from it in x by RAM writes at load, cookies held at 5, no input; in one
                                        // the camera held on it in states 12-14 only), 125 in x and 51 in z from its
                                        // first row to its last (net; seen in RAM); from the code its anim 10 plays to
                                        // its end as it walks toward Spike, then ZAKO_T3F_STATE_CHASE
#define ZAKO_T3F_STATE_CHASE 4          // walks toward Spike
#define ZAKO_T3F_STATE_DEATH 5
#define ZAKO_T3F_STATE_STOMP_LAND 8     // after state 13: lands from the air (SE 0x95 and the camera shake from the code)
#define ZAKO_T3F_STATE_GRAB 9           // the grab sphere; then carried (10) and thrown (11)
#define ZAKO_T3F_STATE_CARRY 10
#define ZAKO_T3F_STATE_THROW 11
#define ZAKO_T3F_STATE_JUMP_WINDUP 12   // crouches before the jet jump (40 VSyncs): it sinks on its legs, which straighten
                                        // in the last 8 as it lifts off
#define ZAKO_T3F_STATE_JET_HOVER 13     // at the top of the jump; fires the shell pair once
#define ZAKO_T3F_STATE_JET_RISE 14      // rising on its jets
#define ZAKO_T3F_STATE_FELL_RISE 15     // ZakoAI_Type3F_FellOff_8013F660: jets back up after falling off
#define ZAKO_T3F_STATE_FELL_DROP 16     // after FELL_RISE: one run, its y written 2,304 below its home y by hand at
                                        // VSync 40 (the slot revived and Spike placed 1,000 from it in x by RAM writes
                                        // at load, cookies held at 5, no input): FELL_RISE from row 43 (y 1,336 below
                                        // home for 42 VSyncs, then up), this from row 121 (1,039 above home) for 84
                                        // VSyncs, up to 2,093 above home and back down to 137 above it, 1,024 in z
                                        // (net), then ZAKO_T3F_STATE_STOMP_LAND on the floor (seen in RAM); from the
                                        // code it walks to its home's x / z as it falls. Later in that run it grabbed
                                        // Spike (0x2E on rows 593-594, then from 613 to the record's end: carried, and
                                        // still in its throw, 11, at the end)
#define ZAKO_T3F_STATE_CHARGE 17        // charges at Spike
#define ZAKO_T3F_STATE_CHARGE_END 18    // stops after the charge, then the jet jump if Spike is in the territory, else
                                        // ZAKO_T3F_STATE_FIRE_SHELLS (code)
#define ZAKO_T3F_STATE_CHARGE_WINDUP 19 // turns toward Spike and prepares the charge
#define ZAKO_T3F_STATE_FIRE_SHELLS 22   // from outside the territory: fires a shell pair every 120 VSyncs (60 game frames);
                                        // reached after ZAKO_T3F_STATE_LEFT_AREA
#define ZAKO_T3F_STATE_LEFT_AREA 23     // left its area while chasing (about 2,860 from home): turns to Spike for 14
                                        // VSyncs, then ZAKO_T3F_STATE_FIRE_SHELLS
#define ZAKO_T3F_STATE_HIT 20           // a hit from behind with life left: its knock-back (ZAKO_KB_AIRBORNE, 68
                                        // VSyncs, its update only blinking it), then one update: model 0x3F, its jump
                                        // started (ZakoAI_Type3F_StartJump_8013EB94), then ZAKO_T3F_STATE_HIT_TAKEOFF
                                        // (from the code). 70 VSyncs each time in the run above, its life 6 lower from
                                        // the first
#define ZAKO_T3F_STATE_HIT_TAKEOFF 6    // anim 3; from the code it moves up from 5 frames before the anim's end, hits
                                        // are ignored, and at the anim's end SE 0x8D, its radius 1 and
                                        // ZAKO_T3F_STATE_HIT_LEAP_HOME. 40 VSyncs each time, its y up 470 in the last 8
#define ZAKO_T3F_STATE_HIT_LEAP_HOME 7  // anim 4; from the code it walks toward its home's x / z in the air under
                                        // gravity with a hit sphere (radius 0xC8, attack 0x801), then
                                        // ZAKO_T3F_STATE_STOMP_LAND at the anim's end. 92 VSyncs each time: from 575
                                        // above the floor up to 1,625 above it and down to 125 above it; 866 in z the
                                        // first time, 49 in x / z the other two (net, first row to last)
#define ZAKO_T3F_STATE_EXPLODED 21      // from ZakoAI_Type3F_Explode_8013EADC at the end of ZAKO_T3F_STATE_DEATH (from
                                        // the code chunks, an explosion, SE 0x4D, its debris, items dropped, collision
                                        // off and a 60-update count; in it the debris moves, no damage effects, then
                                        // the slot is killed). After the fourth punch: DEATH 63 VSyncs, this 124, then
                                        // the slot's active flag cleared (its state still read 21 to the record's end)

// Type 0x09 (ZakoAI_Type09_Update, Monkey Hot Springs; a white bear), room 0x23: 1 -> 2 -> 3, then either 5 -> 14 -> 3
// or, within 0x600 of Spike, 18 -> 4; a Stun Club hit sends it into 6 -> 7 -> 8, and with Spike far from its home it
// later went 11 -> 20 -> 19 -> 1 (seen in game); after 8 it went 9 -> 10 -> 3 (seen in game, three runs with a Stun
// Club hit: the club put in Spike's hand by a RAM write, Spike placed beside it and turned to face it before each
// swing, every 30 VSyncs until the hit; the camera held on it). 12, 13, 17 and the death states stay numbers.
#define ZAKO_T09_STATE_WAIT 1           // until Spike enters its box
#define ZAKO_T09_STATE_WAKE 2           // anim 5 (SE 0xB4 from the code), then ZAKO_T09_STATE_WALK
#define ZAKO_T09_STATE_WALK 3
#define ZAKO_T09_STATE_RUN 4
#define ZAKO_T09_STATE_ATTACK 5         // its two blows (SE 0x6D and the hit sphere from the code); Spike seen knocked back
                                        // (states 0x1D-0x20)
#define ZAKO_T09_STATE_ATTACK_END 14
#define ZAKO_T09_STATE_RUN_WINDUP 18
#define ZAKO_T09_STATE_KNOCKED_BACK 6  // a Stun Club hit (contact 0xB) knocks it back out of view; 7 and 8 follow
#define ZAKO_T09_STATE_SLIDE 7          // anim 7: slides away from its home, sitting up
#define ZAKO_T09_STATE_CRASHED 8        // anim 8: stops where the slide ended, pieces of ice beside it, then moves back
                                        // toward home (the hit sphere, camera shake and SEs at the change from 7 are
                                        // from the code)
#define ZAKO_T09_STATE_RETURN_HOME 11   // anim 0: walks back to its home (from the code entered when Spike is beyond its
                                        // searchRadius + 200 from its home)
#define ZAKO_T09_STATE_AT_HOME 20       // anim 0: walks on across its home (from the code entered within 200 of its home
                                        // in x and z)
#define ZAKO_T09_STATE_WAKE_REVERSED 19 // unmoved: anim 5 played backwards (ZAKO_T09_STATE_WAKE plays it forwards), then
                                        // ZAKO_T09_STATE_WAIT
#define ZAKO_T09_STATE_BLINK 9          // 96 VSyncs in all three runs, unmoved on all fours, head low. In the run with
                                        // its model recorded, from 42 VSyncs in its eyes turned white and back to red
                                        // slits in turn, every 6 VSyncs (the first white spell 4; seen in game): its
                                        // model 0x9D and 9 in turn (every 3 game frames, from the code)
#define ZAKO_T09_STATE_AFTER_BLINK 10   // 26 VSyncs in all three runs, the same pose, its eyes red slits throughout
                                        // (model 9), then ZAKO_T09_STATE_WALK
// Type 0x6B (ZakoAI_Type6B_Update_8013FD38, Specter Land room 0x52), falling in and attacking: 1 -> 2 -> 3 -> 5 -> 4,
// then 9 -> 11 -> 6 -> 7 -> 11 -> 9 ... (seen in game). 8, 12 and 13 were seen in RAM in two runs in room 0x52's saved
// scene, its life written by hand at load (2 in one run, 4 in the other; it reads 20 in the scene), cookies held at 5
// by hand, the camera not held: Spike placed 150 from it in x at load, then his position held by hand at the floor's
// height 1,400 from its home in x until it entered 8 (one run) or the 11 after 8 (the other), then placed 150 from it
// in x; from then, at every 30th VSync that found it in 6, 7 or 11, Spike placed 150 from it in x, turned to face it by
// a RAM write and swinging the Stun Club (put in his hand by a RAM write at load) with the right stick up for 4 VSyncs.
// In both runs one club hit took its life to 0. Spike was knocked down twice in each run (states 0x1D-0x21), each time
// while it was in ZAKO_T6B_STATE_FIRE_SHOTS, he staggered (0x1C) after the placement beside it, and in one run a swing
// placement at its height while it was knocked up left him falling (0x24) and landing (0x25); what started each was not
// told apart. 10 was seen in RAM in a third run set up as the second (held until the 11 after 8) but with its life not
// written (20): three club hits (20 -> 16 -> 12 -> 8) each led to it, and a fourth hit (8 -> 4) came during the third.
// In that run Spike was staggered (0x1C) four times (two of them during ZAKO_T6B_STATE_EMIT_PUFFS) and knocked down
// (0x1D-0x21) five times (one during it, one before the first placement beside it), and fell briefly twice (0x24, 2
// VSyncs each, after a swing placement); what started each was not told apart. At each swing the placement 150 from it
// in x read 295 from it in x/z on the rows.
#define ZAKO_T6B_STATE_WAIT 1           // until Spike is near its home
#define ZAKO_T6B_STATE_WAIT_ALL_READY 2 // until every enemy of its generator has counted itself in (D_80144650_type6BDropCount == D_800E7861_zakoGenLive, code)
#define ZAKO_T6B_STATE_DROP 3           // falls from y -13240 to the floor
#define ZAKO_T6B_STATE_CHOOSE_ATTACK 4  // one frame, then the next attack; 98 VSyncs in both runs above, to two rows
                                        // after it came on screen (from the code an off-screen zako counts as out of
                                        // Spike's range)
#define ZAKO_T6B_STATE_LAND 5           // the landing clip (SE 0x4B, 0x8D and the ring effect from the code)
#define ZAKO_T6B_STATE_MISSILE_WINDUP 6
#define ZAKO_T6B_STATE_FIRE_MISSILES 7  // ZakoAI_Type6B_FireMissile_8013F390
#define ZAKO_T6B_STATE_MISSILE_WAIT 8   // after the missiles while Spike is not "close" (from the code: 1251 (0x4E3)
                                        // to 5120 from it in x and z, within 0x600 in y, it on screen): 44 VSyncs
                                        // (seen in RAM, his position held 1,400 from it), then
                                        // ZAKO_T6B_STATE_ATTACK_END; from the code a 20-frame count, cut short once
                                        // he is close (in the other run, after 7 VSyncs: the hand placement beside it)
#define ZAKO_T6B_STATE_FIRE_SHOTS 9     // ZakoAI_Type6B_FireShots_8013F4C8
#define ZAKO_T6B_STATE_ATTACK_END 11    // the recover clip, then ZakoAI_Type6B_ChooseAttack
#define ZAKO_T6B_STATE_EMIT_PUFFS 10    // from the code entered when a knock-back ends with life left and Spike within
                                        // 1000 of it in x/z (else ZAKO_T6B_STATE_FIRE_SHOTS); each update a puff from
                                        // its front (anim 5, then 6, loop SE 0x65), then ZAKO_T6B_STATE_ATTACK_END.
                                        // Seen in RAM after each of the three hits in the run above: 125, 116 and 178
                                        // VSyncs (the third with the fourth hit on its third row, its hit anim 58
                                        // VSyncs, then anims 5 and 6 again), Spike 295 from it in x/z on each first row
#define ZAKO_T6B_STATE_DYING 12         // two and three rows after its knock-back ended with life 0: 66 and 70 VSyncs
                                        // (seen in RAM), then ZAKO_T6B_STATE_EXPLODED; from the code blasts about it
                                        // and a 30-frame count, no body hit sphere
#define ZAKO_T6B_STATE_EXPLODED 13      // from ZakoAI_Type6B_Explode_8013F850 (collision off, items dropped,
                                        // Effect_Explosion, from the code): 134 and 139 VSyncs, then removed (status
                                        // 1, D_80144650_type6BDropCount 1 -> 0; seen in RAM); the slot reads 13 to the
                                        // record's end. From the code its parts fly, no damage smoke, and a
                                        // 60-frame count ends it
// Type 0x3C (ZakoAI_Type3C_Update_8013EA4C, Trick Castle room 0x32): it walks the path out (10), approaches (3),
// attacks (4), recovers (12) and goes back (7, 8, 9, 1) (seen in game).
#define ZAKO_T3C_STATE_AT_HOME 1
#define ZAKO_T3C_STATE_APPROACH 3       // seen only as a 2-VSync pass (Spike close: ZAKO_T3C_STATE_ATTACK; outside its area:
                                        // ZAKO_T3C_STATE_WALK_BACK); the walk toward Spike is code (ZakoAI_Type3C_Approach_8013E814)
#define ZAKO_T3C_STATE_ATTACK 4
#define ZAKO_T3C_STATE_WALK_BACK 7
#define ZAKO_T3C_STATE_TURN_AT_HOME 8
#define ZAKO_T3C_STATE_RETURN_END 9     // anim 4 played backwards, then ZAKO_T3C_STATE_AT_HOME
#define ZAKO_T3C_STATE_WALK_OUT 10
#define ZAKO_T3C_STATE_ATTACK_END 12
// Clubbed: facing Spike it takes the club on its guard and swings its sword back (life unchanged, Spike staggered,
// player state 0x1C), and that state is the contact kind 0xB itself (ZakoAI_Type3C_CheckHit); otherwise the hit lands:
// life -4, knocked back, then ZAKO_T3C_STATE_APPROACH (seen in game).
#define ZAKO_T3C_STATE_HIT 5
#define ZAKO_T3C_STATE_COUNTER 0xB
// Clubbed from behind, with its life 16 (Spike's position held 230 behind it along its facing by hand, re-set every
// 4 to 6 VSyncs; a swing about every 24 to 50 VSyncs, his facing written toward it before each, the club put in his
// hand by a RAM write): four hits each took 4 life; 100 VSyncs after the fourth (life 0) it entered 6, in each of two
// runs. In both runs, held behind it, Spike went up to 68 above the floor with it as each hit knocked it back, and
// after the first three he fell back (player state 0x24, and 0x25 in the second run); after the fourth he was in his
// swing. In the second, Spike was first held by hand 1,500 above his load point (out of its area, from the code) until
// it had walked back home and read ZAKO_T3C_STATE_AT_HOME, then placed back on the floor: he landed hurt (player state
// 0x4B, 128 VSyncs) and 30 VSyncs after the placement it entered 2.
#define ZAKO_T3C_STATE_COLLAPSE 6       // life 0: staggers in a blue glow (anim 14, 158 VSyncs), then starts to topple
                                        // forward (anim 5) (seen in game); 250 VSyncs in the second run
#define ZAKO_T3C_STATE_WAKE 2           // 66 VSyncs (anim 4), entered at home with Spike in its area (from the code the
                                        // test): it stood up and raised its sword (seen in game), then
                                        // ZAKO_T3C_STATE_WALK_OUT
#define ZAKO_T3C_STATE_BREAK_APART 13   // from the end of ZAKO_T3C_STATE_COLLAPSE: a flash and armour pieces flying,
                                        // gone 137 VSyncs in (seen in game); 182 VSyncs in, room 0x32's OpenPair went
                                        // OPENPAIR_OPENED and its doors opened (roomobj.h). From the code a 90-update
                                        // countdown, then the defeat signal and the kill; the slot read 13 to the
                                        // record's end
// Type 0x11 (ZakoAI_Type11_Update, Jungle River room 9), Spike close: 1 -> 2 (grabs Spike, player state 0x2E) -> 3
// (holds, 60 frames) -> 6 (gives up) -> 5 (release clip) -> 8 -> 1 (seen in game). Its death (the code's
// StartDeath), 3 -> 4 -> 5 -> 7 -> 9 -> 10 -> 1, was seen in game in one run: Spike placed 100 from it in x by hand
// at load (207 from it on the first row), cookies held at 5, the camera held on it; while it held him (3 and 4) the
// right stick was pushed up and down in turn, 2 VSyncs each, 14 VSyncs each time (the stick travel, Pad.rightTravel,
// about 250 a push, up to 1,754 and 1,760; the code's test for 5 with the death flag is 0x641). He was let go, not
// hurt. It regrew at its home, grabbed him again (he still stood where it had let him go) and the same followed as far
// as ZAKO_T11_STATE_GONE, to the record's end.
#define ZAKO_T11_STATE_NEAR_HOME 1
#define ZAKO_T11_STATE_GRAB 2
#define ZAKO_T11_STATE_HOLD 3
#define ZAKO_T11_STATE_RELEASE 5
#define ZAKO_T11_STATE_GIVE_UP 6
#define ZAKO_T11_STATE_AFTER_RELEASE 8
#define ZAKO_T11_STATE_STRUGGLE 4       // while it holds Spike, each right-stick push turns 3 into 4 and back (SE_ZAKO_TYPE11_SHAKE)
#define ZAKO_T11_STATE_SHRINK 7         // 26 VSyncs both times, its size 25 to 0: open red petals round Spike
                                        // shrinking, then an orange glow about him with pieces flying (seen in game)
#define ZAKO_T11_STATE_GONE 9           // 490 VSyncs (the second time to the record's end): the glow and pieces in its
                                        // first shots, then nothing of it in view (seen in game); from the code one
                                        // step and four 60-update waits, its counter 0 to 4 on its rows (5 on the next
                                        // state's first row)
#define ZAKO_T11_STATE_REGROW 10        // 52 VSyncs, back at its home: its size 0 to 24 on its rows (25 on the next
                                        // state's first row), a small red flower with leaves growing at Spike's feet
                                        // (seen in game), then ZAKO_T11_STATE_NEAR_HOME

// Types 0x10 / 0x4B (one handler for both, from the code; these three stages place only 0x10) in Primitive Ocean
// (ZakoAI_Type10_4B_Update_80140984), Dark Ruins (ZakoAI_Type10_4B_Update_8013F408, bns.03E000) and Dexter's Island
// (bns.06B800), whose state code reads the same; the 0x10 / 0x4B handlers of Specter's Factory, Urban City and Specter
// Land rooms 0x4E-0x55 are other code (ZAKO_T10_4B_GLOW_STATE_*, below). 1 -> 2 -> 3 -> 4 -> 1 in all three (seen in
// game): in 3 it comes down at Spike, and 3 ends as its hit lands (contact kind 6, Spike knocked back, player state
// 0x1B); 4 takes it back up, then 1.
#define ZAKO_T10_4B_STATE_ORBIT 1          // circles its home
#define ZAKO_T10_4B_STATE_WINDUP 2         // turns to Spike
#define ZAKO_T10_4B_STATE_CHARGE 3         // flies at Spike (at the position locked in the windup, and SE 0xA6, from the code)
#define ZAKO_T10_4B_STATE_RETURN 4         // back to its orbit

// Types 0x10 / 0x4B (one handler for both, from the code) of Specter's Factory (ZakoAI_Type10_4B_* of bns.078000 and
// bns.07D000), Specter Land rooms 0x4E-0x55 (bns.0A3000) and Urban City (bns.073000, which places neither type), whose
// state code reads the same in all four: other code than ZAKO_T10_4B_STATE_'s (from the code a timed windup with SE
// 0x6F, and a glow, sparks and a trail drawn in the windup and charge), so its own prefix. Seen in Specter's Factory
// room 0x3B (a 0x4B) with Spike placed 768 from its home in z, 100 above the floor (he dropped to it), the camera held
// on it, cookies held at 5, no input: 1 -> 2 -> 3 -> 4 -> 1 once; its hit knocked Spike back
// (PLAYER_STATE_KNOCKED_BACK) on 4's first row. With the camera not held it stayed in 1 for a whole 902-VSync run
// (from the code its sight test fails while it is off screen). A grey machine with thin legs, flying (seen in game).
// Also seen in Specter Land room 0x52 (a 0x4B, bns.0A3000) with Spike placed 768 from its home in z, 100 above the
// floor (no fall state), the camera held on it, cookies held at 5, no input: 1 -> 2 -> 3 -> 4 -> 1 twice, flying
// level (Spike 200 below its height), each hit knocking him back on 4's first row.
#define ZAKO_T10_4B_GLOW_STATE_ORBIT 1     // moves round its home, 479 to 1,078 from it in x/z and never a whole turn
                                           // in a run (seen in RAM); from the code it follows a point circling its
                                           // home (room 0x3B: 526 VSyncs from load, the camera held on it; room 0x52:
                                           // 272 VSyncs between its two attacks)
#define ZAKO_T10_4B_GLOW_STATE_WINDUP 2    // 22 VSyncs every time, 1,021 from Spike in x/z in room 0x3B (597 and
                                           // 1,019 in room 0x52): a glow on it, red in room 0x3B and pink in room
                                           // 0x52 (seen in game); from the code it turns to him
#define ZAKO_T10_4B_GLOW_STATE_CHARGE 3    // room 0x3B: 36 VSyncs, down at him 330 in y to 139 from him in x/z (seen
                                           // in RAM), an orange streak and a pale ring behind it (seen in game); room
                                           // 0x52: 24 and 34 VSyncs, level, to 149 and 165 from him in x/z (seen in
                                           // RAM); from the code it ends when its hit lands
#define ZAKO_T10_4B_GLOW_STATE_RETURN 4    // room 0x3B: 168 VSyncs, back up 330 to its orbit height (room 0x52: 130
                                           // and 146 VSyncs), then ZAKO_T10_4B_GLOW_STATE_ORBIT

// Type 0x0F: ZakoAI_Type0F_Update_8013D714 of Cryptic Relics and the copies of Primitive Beach (bns.044800), Primitive
// Ocean (bns.046800), Trick Castle (bns.062800) and Specter Land rooms 0x48-0x4C (bns.09C000), whose state code reads
// the same (from the code; the Specter Land copy was not run: no slot of its rooms' saved scenes holds type 0x0F, a
// load printout). With Spike under it, 2 -> 3 -> 4 -> 3 in the four that ran (seen in game); 4
// begins right after its hit knocks Spike down. 1 in Primitive Beach (room 0x15) and Primitive Ocean (room 0x17) was
// seen in RAM only: at load with Spike far from it, it held 1 at its home's y + 256 (from the code); with him then
// placed 600 below it (he fell 1,160 and 680 to the floor) it went 2 on that row (in Primitive Ocean its hit then
// knocked him down, 0x1D); and once he was placed back at his load position (13,895 and 6,239 from it in x/z; from the
// code beyond 0xA00 of its home) it went from 3 to 1 again, on that row in Primitive Beach and 34 VSyncs later in
// Primitive Ocean (from the code also only with its flag bit 2 set). Primitive Beach's is a yellow round creature with
// two large eyes.
#define ZAKO_T0F_STATE_WAIT 1           // hangs above its home until Spike is under it
#define ZAKO_T0F_STATE_DROP 2           // falls to the floor
#define ZAKO_T0F_STATE_CIRCLE 3         // circles its home on the floor
#define ZAKO_T0F_STATE_ATTACK_LANDED 4  // after its hit sphere struck Spike (Spike knocked back, state 0x1D / 0x1F), then 3

// Type 0x56 (ZakoAI_Type56_Update_8013EE4C, the clown on a ball in Specter Land room 0x47): with no input 8 -> 9 -> 6
// <-> 7; a Stun Club hit outside 4-7 starts 2 -> 3 -> 4 -> 5 -> 3 ... (seen in game). 1 keeps its number (nothing in
// the handler sets it, from the code).
#define ZAKO_T56_STATE_JUGGLE 2             // stands on its ball and juggles, then ZAKO_T56_STATE_SUMMON
#define ZAKO_T56_STATE_SUMMON 3             // jumps up out of view off the ball and comes back down with the balloons (satellites)
#define ZAKO_T56_STATE_SUMMON_END 4         // back on the ball, the balloons circling it (18-21 VSyncs)
#define ZAKO_T56_STATE_LAUNCH_SATELLITES 5  // the balloons fly at Spike one by one and burst on him; the clown can be hit
#define ZAKO_T56_STATE_CHASE 6              // rolls on its ball after Spike
#define ZAKO_T56_STATE_GO_HOME 7            // rolls back to its home, then ZAKO_T56_STATE_CHASE again (below 13 life
                                            // ZAKO_T56_STATE_JUGGLE instead, from the code). Entered right after its body
                                            // hit Spike (player state 0x1D) and, Spike untouched, on rolling about 1,520
                                            // from its home (the area radius is 0x600 in the code)
#define ZAKO_T56_STATE_WAIT 8               // until Spike is near its home
#define ZAKO_T56_STATE_ENTRANCE 9           // entered 3 VSyncs after Spike was placed 600 from it, the camera held
                                            // on it by hand, no input: 358 VSyncs without moving: the clown standing
                                            // behind its ball (anim 12), a flip up through the air onto the ball (13),
                                            // then standing on the ball juggling (2, then 3) (seen in game); then
                                            // ZAKO_T56_STATE_CHASE (Spike knocked down 76 VSyncs later, to the
                                            // record's end)

// Type 0x39 of Specter Land (ZakoAI_Type39_* of bns.098000), room 0x47: the clown's second form. Seen in the fight's
// saved scene with the type 0x56's life written 4 by hand (a Stun Club hit takes 4; the club put in Spike's hand by a
// RAM write, Spike placed 300 from the 0x56 and 100 above it, facing written toward it, before each of six swings 30
// VSyncs apart; the first hit, life 0). The 0x39 appeared at its home 140 VSyncs later (from the code when the 0x56's
// knock-back ends). Spike fell from where the 0x56 had been (player state 0x24) and was placed by hand on the floor,
// 1,800 from the 0x39 in x and 100 above the floor (he landed hurt, 0x4B), cookies held at 5, the camera held on the
// 0x39: 1 -> 3 -> 4 -> 5 -> 2 -> 3 ... (three charges in full, a fourth cut by the end), never hit. Spike was in 0x4B
// three more times, each with it charging 160 to 205 from him in x/z (what hurt him was not told apart). 6 is named
// from a second run (below).
#define ZAKO_T39_STATE_WAIT_ON_BACK 1   // 55 VSyncs from its spawn, unmoved, open to hits (its hittable flag 1), until
                                        // Spike was placed level with it 1,800 away (seen in RAM only); from the code
                                        // it leaves on a hit, or with Spike level with it and beyond 1,536
#define ZAKO_T39_STATE_ON_BACK 2        // 122 VSyncs, three times, unmoved, open to hits: a figure in red and white
                                        // lying on its back on the red floor (seen in game); then ZAKO_T39_STATE_TURN
#define ZAKO_T39_STATE_TURN 3           // 61, then 62 three times, unmoved (from the code turning to Spike)
#define ZAKO_T39_STATE_CHARGE 4         // 113, 170 and 182 VSyncs, running 2,429, 3,864 and 3,901 in x/z toward Spike
                                        // (seen in game: the figure facing the view, Spike in front of it), to its
                                        // area's edge (from the code)
#define ZAKO_T39_STATE_BOUNCE 5         // 57 to 59 VSyncs, thrown back 601 to 626 in x/z, in a white ring (seen in
                                        // game); from the code a camera shake, SE 0xB2 and the 0x22's join flag (which
                                        // read 1 on each one's first two rows)
// A second run of the same scene: the 0x56's life written 4 by hand at load; the Stun Club put in Spike's hand by a
// RAM write; Spike placed 300 from the 0x39's slot in x and 100 above the 0x56 at load; from VSync 30, every 30
// VSyncs, he was re-placed 300 in x and 100 above the 0x56 (while its life was not 0; the first swing took it to 0)
// or the 0x39 (after), his facing written toward it, and the club swung (right stick up, 4 VSyncs), until it entered
// 6. The 0x39's life written 1 by hand at VSync 200 (the first swing at it had taken 14 to 10). Camera held on the
// 0x39, cookies held at 5. 1 -> 3 -> 4 -> 5 -> 2 -> 3 -> 6. Spike: player state 0x24 for 6 VSyncs and 0x25 for 22
// after the load placement; 0x24 for 2, then 12 VSyncs after re-placements 100 above the floor; 0x4B
// (PLAYER_STATE_LAND_HURT) for 130 VSyncs from the row after the 0x39's contact first read kind 6 in its charge
// (player mode 0 throughout: what hurt him not told apart). The re-placements and swing presses went on over those
// rows (four, no swing state), so his moves there are the hand's; after the last one he moved 462 in x/z and 490 down
// (y grows down) with no input, what moved him not told apart.
#define ZAKO_T39_STATE_DEFEATED 6       // from the end of the turn that began on the row a hit took its last life
                                        // (65 VSyncs): to the record's end, 574 VSyncs (anim 5). A figure in red and
                                        // white lying on the red floor of a mesh cage 33 VSyncs in, none in view 83
                                        // in (seen in game); 78 VSyncs in, the room's FightCutscenes entry went
                                        // FIGHTCUTSCENES_FIGHT -> _OUTRO (seen in RAM). From the code its death
                                        // animation, then the fight-end signal and the slot killed

// Type 0x22 of Specter Land (ZakoAI_Type22_* of bns.098000), room 0x47 slot 0, in the same run: 1 -> 2 -> 3 -> 2 -> 3
// -> 2 (seen in RAM only).
#define ZAKO_T22_STATE_WAIT 1           // from load to 2 VSyncs after the 0x39 appeared (187 VSyncs), unmoved; from the
                                        // code until the 0x39 exists
#define ZAKO_T22_STATE_JOIN 2           // unmoved: 512 VSyncs; then 40, from 2 VSyncs after the 0x39's join flag rose;
                                        // then 507 to the record's end, from a row it was 2,352 from the 0x39 in x/z.
                                        // From the code a 20-update countdown, then until within 2,048 of the 0x39
#define ZAKO_T22_STATE_ORBIT 3          // 128 and 126 VSyncs, from (0, 848) to (-1554, 2573) and on to (-1098, 3972) in
                                        // x/z round the 0x39's home (from the code while within 2,348 of the 0x39)

// Types 0x5F, 0x61 and 0x63 (ZakoAI_Type5F_61_63_Update_8013D738, one handler for all three, Specter Land room 0x47),
// seen as a type 0x5F in the clown fight's saved scene, no input, the camera held on it by hand.
#define ZAKO_T5F_61_63_STATE_ORBIT 1    // with Spike left where the scene has him (9,056 from it in x/z): all 405
                                        // VSyncs on a circle of radius 319 to 321 in x/z at one height, about 300
                                        // degrees of it (seen in RAM only; it did not show in the shots)
#define ZAKO_T5F_61_63_STATE_CHASE 2    // with Spike placed 600 from it in x and 300 below it (its home height, from
                                        // the code; he dropped 122 to the floor): from 3 VSyncs in, an orange
                                        // clown-face balloon flying at him (seen in game), 600 to 112 from him in x/z
                                        // and 288 lower in 48 VSyncs; its attack landed (contact kind 6) and he was
                                        // knocked down (player states 0x1D-0x21) in a burst of light (seen in game).
                                        // From 2 VSyncs before the knock-down its position and countdown did not change
                                        // while the slot still read 2 (from the code it explodes on contact)

// Type 0x6C (ZakoAI_Type6C_Update_8013EDBC, the red jet robot of Specter Land room 0x51), Spike held in the air above
// its first path point: 1 -> 2 -> 3 -> 4 -> 5 -> 6 -> 7 -> 8 -> 4 ... (seen in game). 3 was seen in a later run with
// Spike's position held 700 above its load position and 700 from it in x, the camera held on it, cookies held at 5
// (never hurt).
#define ZAKO_T6C_STATE_CHOOSE_MOVE 5        // after ZAKO_T6C_STATE_SHOOT's count and anim end: one update hovering and
                                            // turning to Spike, then ZakoAI_Type6C_StartMove_8013E8A0 picks the next
                                            // path point (by Spike's x/z distance) and sets ZAKO_T6C_STATE_MOVE_START
                                            // (from the code). Seen in RAM in two runs with Spike's position held in
                                            // the air, 700 above its load position and 700 from it in x (player state
                                            // 0x24 from 8 VSyncs in; no input; cookies held at 5; the camera held on it
                                            // in the second): 2 VSyncs each time (four times in the first run, once in
                                            // the second), with anim 3, between 4 and 6
#define ZAKO_T6C_STATE_WAIT 1               // until Spike is within 0x800 and above it
#define ZAKO_T6C_STATE_RISE 2               // rises (32 VSyncs)
#define ZAKO_T6C_STATE_WIND_UP 3            // 98 VSyncs, hovering on its jets: it raised both arms over its head, then
                                            // brought them down, pointing toward Spike (seen in game); from the code
                                            // ZAKO_T6C_STATE_SHOOT at the end of that animation
#define ZAKO_T6C_STATE_SHOOT 4              // fires its pair of beams at Spike
#define ZAKO_T6C_STATE_MOVE_START 6         // flies off toward another path point on its jets
#define ZAKO_T6C_STATE_MOVE 7               // still flying, until it reaches the point
#define ZAKO_T6C_STATE_BRAKE 8              // stops there, then ZAKO_T6C_STATE_SHOOT
#define ZAKO_T6C_STATE_HIT 9                // a Stun Club hit landed (life -4), then it flies off flashing red
#define ZAKO_T6C_STATE_DEFEATED 10          // the hit that took its last life (seen with its life forced to 4)

// Type 0x6A (ZakoAI_Type6A_Update_8013F4F4, the olive walker with two hammers and a cannon, Urban City room 0x35): 8 ->
// 9 -> 10 -> 1, then 4 (Spike within 0x400) or 5 -> 6 -> 7 (farther), back to 1; after a beam hit 7 -> 2 -> 3 -> 1 ->
// 11 -> 10 -> 1 (seen in game). Spike was placed near it by hand at load, cookies held at 5, the camera held on it,
// no input. From the code the ball, once it leaves the cannon, moves only in x: in four runs (Spike placed 1,000 to
// 1,100 from it in x; in one the hammer swing first knocked him back to 1,320 in x) it passed 193 to 463 from him in
// z (the 463 after that knock-back), and in two earlier runs it never reached him; with him placed 1,020 in x and 160
// in z from it, it reached him twice in each of two runs.
#define ZAKO_T6A_STATE_BEAM_HOLD 2          // 84 and 148 VSyncs: Spike held on the bolt (player state 0x2E;
                                            // pulled 160 and 96 in z and lifted 130) while it walked to him, 473
                                            // and 1,036 in x (seen in game)
#define ZAKO_T6A_STATE_HAMMER_SLAM 3        // 52 VSyncs, from within 0x200 of him (the code's test): it raised
                                            // a hammer over him and brought it down (seen in game); he was
                                            // knocked down 30 VSyncs in (player states 0x1D, then 0x1E-0x21)
#define ZAKO_T6A_STATE_IDLE 1               // at home, turning to Spike, briefly, before the next attack
#define ZAKO_T6A_STATE_SWING 4              // spins its two hammers round (Spike knocked back, player state 0x1D, then 0x1E-0x21)
#define ZAKO_T6A_STATE_BEAM_WINDUP 5        // raises its cannon
#define ZAKO_T6A_STATE_BEAM_CHARGE 6        // 12 VSyncs, cannon raised; a small white glow at its tip in the last of them
#define ZAKO_T6A_STATE_FIRE_BEAM 7          // fires the lightning bolt: the glow grows into a white ball, the cannon swings
                                            // down, the ball drops to the ground and a bolt runs from it along the ground
                                            // toward Spike (70 VSyncs)
#define ZAKO_T6A_STATE_WAIT 8               // above the room until Spike is near its home and within 200 of its home's height,
                                            // the floor (it dropped when Spike fell to y -2154, not while he was at its own height)
#define ZAKO_T6A_STATE_DROP 9               // falls to the floor
#define ZAKO_T6A_STATE_LANDED 10            // 42 VSyncs after the drop in all eight runs: crouched on the floor, a
                                            // white ring spreading round it (seen in game), then
                                            // ZAKO_T6A_STATE_IDLE; also on reaching home from 11 (8 and 20 VSyncs).
                                            // In two runs Spike was placed at its height in the air: he fell 2,995
                                            // and 3,000 and landed hurt (player state 0x4B)
#define ZAKO_T6A_STATE_DYING 12             // after the hit that took its last life: burns and sparks (seen with its life
                                            // forced to 4)
#define ZAKO_T6A_STATE_EXPLODED 13          // blows apart into its parts, then the slot is freed (same forced run)
#define ZAKO_T6A_STATE_WALK_HOME 11         // after the slam and 2 VSyncs of ZAKO_T6A_STATE_IDLE: 80 and 158
                                            // VSyncs walking back toward its home, 452 and 1,011 in x (seen in
                                            // game); then ZAKO_T6A_STATE_LANDED (8 and 20 VSyncs), then IDLE

// Type 0x16 (ZakoAI_Type16_Update_8013E134, the blue shot thrower of Tranquil Temple, room 0x26). Spike near: 2 -> 7 ->
// 3 -> 4 -> 3 -> 5 -> 9 -> 5 -> 6 ...; Spike far: 6 -> 7 -> 6 -> 7 -> 6 -> 8 -> 1; Stun Club hits: 11, then 1 (seen in
// game).
#define ZAKO_T16_STATE_DROP 2               // appears above the floor near Spike and falls
#define ZAKO_T16_STATE_PLAY_ANIM 3          // plays its anim to the end, then the next state by the anim (its one
                                            // reader): the wind-up, anim 4 then 5, before ZAKO_T16_STATE_THROW, or anim
                                            // 7 after the throw before ZAKO_T16_STATE_FLEE. The throw's own kind-6 test
                                            // (anim 7 too) can pass only at life 0: from the code its CheckHit returns
                                            // the contact kind for any kind but 0xB, and the update stops there when
                                            // that is not 0 (in the run below its contact read kind 6 in four throws:
                                            // through each of the four spans before its third shot its countdown held,
                                            // and after two later spans the throw's end came the row after the kind
                                            // went 0). Seen in RAM in room 0x26 with Spike placed 600 from it in x at
                                            // load, cookies held at 5, no input: in five cycles anim 4 52 VSyncs and
                                            // anim 5 12, then THROW, and anim 7 8 VSyncs, then FLEE. Spike was knocked
                                            // down (0x1D-0x21) in four of the five throws (what hit him not told apart)
#define ZAKO_T16_STATE_THROW 4              // throws its shots at Spike (he was knocked down, player state 0x1D, then 0x1E-0x21)
#define ZAKO_T16_STATE_FLEE 5               // runs from Spike
#define ZAKO_T16_STATE_JUMP_HOME 9          // when it cannot run farther: one leap back toward its home, then ZAKO_T16_STATE_FLEE
#define ZAKO_T16_STATE_WAIT 1               // until Spike is near, then ZAKO_T16_STATE_DROP (from the code size 0, a
                                            // 60-update count, then Spike inside its search radius of its home)
#define ZAKO_T16_STATE_IDLE_ANIM 6          // plays its idle anims one after another (9, then 11 and 12, then 14) while Spike
                                            // is far
#define ZAKO_T16_STATE_IDLE_PAUSE 7         // a pause between them, its anim frame alternating between two frames (62
                                            // VSyncs); also right after the drop, before its first throw
#define ZAKO_T16_STATE_HURT 11              // entered as a Stun Club hit takes 4 life (contact kind 0xB,
                                            // CONTACT_HIT_BY_ATTACK, the update before); 120 VSyncs, then
                                            // ZAKO_T16_STATE_WAIT
#define ZAKO_T16_STATE_LEAP_UP 8            // after the last idle anim, Spike far: crouches, then leaps up off the
                                            // floor turning over, its shadow left on the floor (anim 4; its y
                                            // unchanged, so the leap is the animation), 52 VSyncs, then
                                            // ZAKO_T16_STATE_WAIT (seen in game, camera held on it by hand; Spike
                                            // placed 600 from it at load and back where the scene starts him later,
                                            // never hurt); from the code its collision off and a burst at the end,
                                            // not seen

// Type 0x26 in Icicle Cave (ZakoAI_Type26_Update_8013E778, bns.050800) and Monkey Hot Springs
// (ZakoAI_Type26_Update_8013FAEC / _Emerge_8013F958, bns.056000, a separate copy whose state code reads the same).
// Spike near: 1 -> 3 -> 2 -> 7 -> 4 -> 6 -> 1, over and over (seen in game in both). 5 and 8 stay numbers, neither
// reachable from the code: nothing writes 5, and 8 is written only when the ZAKO_T26_STATE_FIRE_WINDUP test (Spike
// within 0x800, any facing but straight behind) has just failed, which it cannot do while 8's own test (within 0x300,
// in front) holds, both with the same y test; 2 is named further down.
#define ZAKO_T26_STATE_UNDERGROUND 1        // nothing of it in view; it moves away from Spike under the snow (code; under
                                            // the stone floor in Monkey Hot Springs)
#define ZAKO_T26_STATE_EMERGE 3             // a burst of snow at its spot, then it rises out of the snow and turns;
                                            // in Monkey Hot Springs a puff of dust from the stone floor
#define ZAKO_T26_STATE_FIRE_WINDUP 7        // points its cannon (18 VSyncs; SE 0x61 from the code)
#define ZAKO_T26_STATE_SHOOT 4              // fires a dark shot toward Spike (one seen in flight); Spike was knocked down
                                            // (player state 0x1D) as each ended, except a few that lasted only 2
                                            // VSyncs in Monkey Hot Springs
#define ZAKO_T26_STATE_BURROW 6             // rears up with snow spraying at its base and sinks out of view (22 VSyncs);
                                            // in Monkey Hot Springs a flash as it sank

// Types 0x2C / 0x70 (ZakoAI_Type2C_70_Update_8013F2CC, Dexter's Island bns.06B800, one handler for both). The type-0x2C
// column, Spike near: 2 -> 1 -> 2 -> 1; Stun Club hits give 3, and the third one 8 -> 9 -> 10 (seen in game). A type-0x70
// child in room 0x1B (its type-0x71 parent not yet beaten): 6 -> 5 -> 7 -> 1, and a hit 4 -> 5 (seen in game). A 0x70
// enters 1 when it lands (code).
#define ZAKO_T2C_70_STATE_WAIT_PARENT_RAISED 6 // a type-0x70 held high: from the code entered at its init and from
                                               // ZAKO_T2C_70_STATE_DROP_WAIT while D_80143898_childrenCleared is set,
                                               // and left for ZAKO_T2C_70_STATE_DROP_WAIT (a random count) once it
                                               // reads 0, which the type-0x71 parent writes as it enters
                                               // ZAKO_T71_STATE_WAIT_RAISED. Seen in RAM in the room-0x1B Time Attack
                                               // scene with Spike placed 40 above the floor (he dropped to it), 1,852
                                               // from the parent in z at load (no input, cookies held at 5): all four
                                               // children in it from the first row, out of it on the row the flag read
                                               // 0 and the parent read 2 (three of them), the fourth (slot 0) 2 VSyncs
                                               // later
#define ZAKO_T2C_70_STATE_WAIT 1               // anim 0 for 122 VSyncs; it attacks again only with Spike within 0x400 of its home (code)
#define ZAKO_T2C_70_STATE_ATTACK 2             // anim 0, then anim 1 with its hit sphere (code); its attack struck Spike
                                               // (its contact kind 6, player state 0x1D)
#define ZAKO_T2C_70_STATE_DROP 7               // falls from high above to its home height, then ZAKO_T2C_70_STATE_WAIT
#define ZAKO_T2C_70_STATE_HIT 3                // a club hit took 4 life: anim 3 for 24 VSyncs, then ZAKO_T2C_70_STATE_WAIT; a brown
                                               // segmented column
#define ZAKO_T2C_70_STATE_KNOCKED_UP 4         // a type-0x70 hit by the club rises back up high; its life stays 4 (the code
                                               // resets it to 4 when the hit takes it)
#define ZAKO_T2C_70_STATE_DROP_WAIT 5          // held high, then ZAKO_T2C_70_STATE_DROP; also after ZAKO_T2C_70_STATE_KNOCKED_UP. From
                                               // the code a count (random after 6, 600 game updates after 4)
#define ZAKO_T2C_70_STATE_DEFEATED 8           // entered as the third hit takes its last life; anim 0
#define ZAKO_T2C_70_STATE_DEFEATED_HOLD 9      // anim frame held (from the code its model swapped to 0xA6, SE 0x3B, debris effects)
#define ZAKO_T2C_70_STATE_RISE_AWAY 10         // rises about 3,200 and stays there. From the code it is killed 3120 above home
                                               // and sends Mechanism_Signal(12, 2); the signal was not seen

// Type 0x04, the T-Rex of Dinosaur Valley (ZakoAI_Type04_* of bns.033000), room 0x04. Spike in front of it: 1 -> 2 -> 3
// -> 4 -> 5 -> 1; with Spike behind it after it walked past him, 6 -> 2 (seen in game; placed behind it at the start,
// it stayed 1). 8 is named from a second run: Spike placed by hand 900 in front of it along its facing at VSync 10
// ((2083, -1008, 4608)); then, only while it read ZAKO_T04_STATE_CHARGE, his position held at its second attach point
// (read from RAM) + 180 in y, re-set every 2 VSyncs; no input; cookies held at 5; camera not held: 1 -> 2 -> 3 -> 5
// (anim 5) -> 1 -> 6 -> 2 -> 3 -> 8 -> 1. In the first charge its contact read kind 6 and it went
// ZAKO_T04_STATE_CHARGE_END with anim 5 (from the code its grab landed near its path point), Spike grabbed (player
// mode 7, state 0x2E) for 2 VSyncs, then (after 10 rows of 0) 0x24 for 12 and 0x25 for 22 as he dropped 258 to the
// floor.
#define ZAKO_T04_STATE_WALK 1           // walks toward Spike, later a rectangular route (anim 0)
#define ZAKO_T04_STATE_ALERT 2          // stands upright, head raised, then leans forward (anim 2)
#define ZAKO_T04_STATE_CHARGE 3         // lunges at Spike, speeding up
#define ZAKO_T04_STATE_BRAKE 4          // its speed halved, its head lowered at Spike
#define ZAKO_T04_STATE_CHARGE_END 5     // stopped, head down, with rock chunks and dust about a hole in the ground (anim 6);
                                        // then ZAKO_T04_STATE_WALK. From the code also entered after a brake runs out
                                        // (anim 9)
#define ZAKO_T04_STATE_TURN_ABOUT 6     // unmoved, anim 4, with Spike behind it; its facing is reversed as the
                                        // ZAKO_T04_STATE_ALERT that follows begins
#define ZAKO_T04_STATE_GRAB 8           // from the row after its contact read kind 6 in its second charge (from the
                                        // code its grab landed away from its path point): 158 VSyncs, anim 7, then
                                        // ZAKO_T04_STATE_WALK. Spike grabbed (player mode 7, state 0x2E) for its first
                                        // 90 VSyncs, carried 1,106 in x/z (net) and 558 up; then, player mode 0 (the
                                        // cause not told apart) and 2-row gaps of 0 between, 0x1C (stagger) for 34
                                        // VSyncs, 0x24 for 4, landing 306 below
                                        // its floor, then 0x4D (PLAYER_STATE_FLOOR_HURT) and 0x2B in turn to the
                                        // record's end. A green head with open, toothed jaws close to the view, pink
                                        // sparkles round them, 20 VSyncs in (seen in game)

// Type 0x00, the pterodactyl of Dinosaur Valley (ZakoAI_Type00_* of bns.033000), room 0x03. Spike under its home: 2 ->
// 3 -> 4 -> 5 -> 7 -> 8 -> 1; Spike out of its reach: 2 -> 3 -> 4 -> 5 -> 6 -> 1, over and over (seen in game).
#define ZAKO_T00_STATE_CIRCLE 1         // goes round its home, about 1,200-1,400 from it (most of one turn seen)
#define ZAKO_T00_STATE_SWOOP_WINDUP 2   // unmoved, anim 2; then ZAKO_T00_STATE_SWOOP. From the code entered when Spike is
                                        // inside its area, with his position stored as the target
#define ZAKO_T00_STATE_SWOOP 3          // swoops down toward where Spike stood
#define ZAKO_T00_STATE_GRAB 4           // at the bottom of the swoop; Spike, if there, is grabbed (player state 0x2E)
#define ZAKO_T00_STATE_RISE 5           // rises with Spike hanging below it (player state 0x2E)
#define ZAKO_T00_STATE_MISSED 6         // no grab: at the top, anim 3, 118 VSyncs, then ZAKO_T00_STATE_CIRCLE
#define ZAKO_T00_STATE_CARRY 7          // flies Spike to a fixed point (from the code), Spike hanging under it
#define ZAKO_T00_STATE_RELEASE 8        // lets Spike go: his state 0x2E -> 0, then 0x24 as he falls

// Type 0x1D in Primitive Beach (ZakoAI_Type1D_* of bns.044800) and Primitive Ocean (bns.046800, the same code); the
// five names hold in both. A Stun Club hit, or its own hit sphere landing (ZakoAI_Type1D_EnterHitState_8013E3A0 runs
// for both, from the code), gives 3 -> 4 -> 5 -> 1 (seen in game). 1 and 2 are named further down; 6 stays a number
// (only tested, never set, from the code).
#define ZAKO_T1D_STATE_FLIPPED 3        // thrown onto its back with a flash (SE 0x67 from the code), 46 VSyncs
#define ZAKO_T1D_STATE_ON_BACK 4        // lies on its back while Spike is within 0x200 (from the code), then rights itself
#define ZAKO_T1D_STATE_RIGHT_ITSELF 5   // springs up, turns over in the air and lands on its feet, then walks again

// Type 0x13 in Icicle Cave (ZakoAI_Type13_* of bns.050800), Frozen Ocean (bns.04B800) and Monkey Hot Springs
// (bns.056000), whose state code reads the same: a blue bird. Spike near: 2 -> 3 -> 4 -> 1; after a hit's knock-back,
// 5 (seen in game in all three).
#define ZAKO_T13_STATE_CIRCLE 1     // glides about
#define ZAKO_T13_STATE_WIND_UP 2    // hovers facing Spike with its wings spread
#define ZAKO_T13_STATE_DIVE 3       // swoops down at him
#define ZAKO_T13_STATE_RETURN 4     // flies back up
#define ZAKO_T13_STATE_AFTER_HIT 5  // entered as the knock-back of a hit ended (code: EndKnockback): hovers in place,
                                    // turning toward Spike (code), about 100 VSyncs, then ZAKO_T13_STATE_CIRCLE (Icicle
                                    // Cave) or ZAKO_T13_STATE_WIND_UP (the other two); a hit that takes its last life
                                    // here leaves it in 5
// Type 0x4D (ZakoAI_Type4D_800542E0, main), from the code only: the one room whose zako table places it (two) is the
// Time Station's room 0x5D, which no saved scene holds, so it was not run. Its update reads one state, the 1 every
// slot starts in (Zako_InitSlot_80050D24, Zako_Respawn_80056B04), and sets none.
#define ZAKO_T4D_STATE_CIRCLE 1     // goes round its home (Zako_OrbitHome_80055E8C), back to its home height and kept
                                    // above the ground: the same three calls, with the same speeds, as
                                    // ZAKO_T13_STATE_CIRCLE
// Types 0x12 / 0x17 (one handler for both, from the code; Icicle Cave places only 0x12) in Icicle Cave only
// (ZakoAI_Type12_17_* of bns.050800), room 0x1F: a jellyfish. Spike near: 1 -> 3 -> 4 -> 5
// -> 1, then 1 and 3 by turns; Spike far: 1 -> 2 -> 1 -> 2 (seen in game).
#define ZAKO_T12_17_STATE_HOVER 1      // floats near home
#define ZAKO_T12_17_STATE_SPARK 2      // Spike far: its head drawn white, thin blue-white zigzag lines about its tentacles
#define ZAKO_T12_17_STATE_CHASE 3      // drifts toward Spike
#define ZAKO_T12_17_STATE_ZAP 4        // beside him with thin blue-white zigzag lines around it
#define ZAKO_T12_17_STATE_REST 5       // floats near him with no lines
// Types 0x12 / 0x17 of TV Tower (ZakoAI_Type12_17_* of bns.082800, one handler for both, from the code): other code
// than Icicle Cave's ZAKO_T12_17_STATE_* (from the code it starts a chase on sight, and a chase that loses Spike goes
// to 5 rather than 1), so its own prefix; room 0x40 holds the overlay's only 0x17s (three). Seen in room 0x40 (one
// of the three) with Spike placed 500 from it in x at y -1000 (he fell into the pool and swam), then back at his load
// position on the deck, 6,613 from it in x/z (jump states for 8 VSyncs after that placement), cookies held at 5, the
// camera not held, no input: 1 -> 3 -> 4 -> 5 -> 1 -> 2 -> 1, then far from him 1 -> 2 -> 1. Spike was hurt while
// swimming (PLAYER_STATE_SWIM_HURT) from 4 VSyncs into its 4 and pushed away (cause not told apart). Seen in RAM only
// (the shots show round grey machines in the pool, this one not told apart from the other two).
#define ZAKO_T12_17_ROOM40_STATE_IDLE 1    // at its home: 50 VSyncs before the chase, 170 and 302 between the others,
                                           // 192 at the end (cut)
#define ZAKO_T12_17_ROOM40_STATE_SPARK 2   // 32 VSyncs both times, whether Spike was 1,086 or 6,613 away in x/z; from
                                           // the code its model swapped and zigzag sparks
#define ZAKO_T12_17_ROOM40_STATE_CHASE 3   // 38 VSyncs: moved at Spike, from 500 to 156 from him in x/z (129 on 4's
                                           // first row); from the code only while he is at or below y -869
#define ZAKO_T12_17_ROOM40_STATE_ZAP 4     // 62 VSyncs beside him; from the code zigzag sparks and its hit sphere
#define ZAKO_T12_17_ROOM40_STATE_REST 5    // 122 VSyncs, then ZAKO_T12_17_ROOM40_STATE_IDLE
// Type 0x38 in Frozen Ocean (ZakoAI_Type38_* of bns.04B800) and Monkey Hot Springs (bns.056000): a snowman with a
// bucket for a hat. Spike near: 2 -> 3 -> 4 -> 3 -> 5 -> 1 in both (seen in game). Icicle Cave's copy (bns.050800)
// takes the same steps (from the code) and carries the names; it was not run: no slot of the room 0x1E-0x20 scenes
// holds type 0x38 (a load printout).
#define ZAKO_T38_STATE_BURIED 1     // only the bucket and two blue hands on the snow
#define ZAKO_T38_STATE_RISE 2       // rises out of the snow into a snowman
#define ZAKO_T38_STATE_HOP 3        // hops at Spike
#define ZAKO_T38_STATE_RETREAT 4    // after reaching him; Spike seen lying on the snow
#define ZAKO_T38_STATE_SINK 5       // shrinks back into the snow, leaving the bucket
// Type 0x4E in Jungle River (ZakoAI_Type4E_* of bns.037800, the tree with two leaf-ball parts of type 0x50), room 0x07,
// woken by its monkeySignal (written by hand in place of a monkey entering its node): 1 -> 2 -> 3 -> 4 -> 8 -> 4 -> 8;
// under Stun Club hits 4 -> 5 -> 9 -> 7 -> 4 ..., and after the last trunk hit 9 -> 6 (seen in game).
// ZakoAI_Type50_* act on the parent's state (code), so they use the same names.
#define ZAKO_T4E_STATE_DORMANT 1    // at load, until the signal (code)
#define ZAKO_T4E_STATE_WAKE 2       // its anim 0 plays, the leaf balls still up by the canopy
#define ZAKO_T4E_STATE_PRE_BLOW 3   // a leaf ball lowered in front of the trunk
#define ZAKO_T4E_STATE_BLOW 4       // blows Spike away from it
#define ZAKO_T4E_STATE_PART_ATTACK 8 // the leaf balls swing forward and one lies low by the roots
#define ZAKO_T4E_STATE_PART_HIT 5   // entered 2 VSyncs after a leaf ball is hit; one leaf ball low in front of the trunk;
                                    // after one part's hit back to ZAKO_T4E_STATE_BLOW, after both (part-hit word 3)
                                    // ZAKO_T4E_STATE_TRUNK_HITTABLE
#define ZAKO_T4E_STATE_TRUNK_HITTABLE 9 // after both leaf balls were hit: both held out at its sides, the trunk drawn red;
                                        // its life falls by 4 at each trunk hit, in no other state (code: CheckHit runs
                                        // only here)
#define ZAKO_T4E_STATE_SWING 7      // when 9's count runs out (code; anim 10 or 11): a leaf ball raised at its side, then
                                    // both leaf balls low in front of the trunk; then ZAKO_T4E_STATE_BLOW
#define ZAKO_T4E_STATE_DEFEATED 6   // the trunk hit that takes its last life: the trunk red with dust about it and no leaf
                                    // balls, then its eyes closed

// Type 0x1E (the Trick Castle boss, the axe knight of room 0x30; ZakoAI_Type1E_* of bns.062800 only), with the boss
// not yet beaten and its search radius forced so it wakes at once: 1 -> 11 -> 10 -> 7 -> 3 -> 2 -> 8 -> 2 -> 7 -> 3 ->
// 8 ... (seen in game).
#define ZAKO_T1E_STATE_DORMANT 1        // nothing of it in the arena; it stays 1 once the boss is beaten (seen with
                                        // progress byte 1 forced to 5)
#define ZAKO_T1E_STATE_APPEAR 11        // lightning from above strikes the floor ahead of Spike
#define ZAKO_T1E_STATE_GROW_IN 10       // a flash on the floor, then a rainbow column that takes the knight's shape
#define ZAKO_T1E_STATE_WIND_UP 7        // first inside a blue-white column, then stands with its axe raised; the later ones
                                        // begin with anim 0, the walk, then anim 6 (StartWindUp_80140088 is the only
                                        // setter, code)
#define ZAKO_T1E_STATE_POWER_UP 3       // lightning from the ceiling onto it, its body flickering and sparks on the axe
                                        // (its power timer, D_80145D24 from the code, read 239 at the start)
#define ZAKO_T1E_STATE_CHASE 2          // walks at Spike
#define ZAKO_T1E_STATE_TOUCHED_SPIKE 8  // entered the VSync its touch knocks Spike down (player state 0x1D); the power
                                        // timer cut to 30, then 0; 118 VSyncs
#define ZAKO_T1E_STATE_AXE_SWING 5      // when the power timer runs out: swings its axe in wide arcs around itself,
                                        // overhead and down to the floor (seen with its touch on Spike not counted)
#define ZAKO_T1E_STATE_DEFEATED 4       // sinks down in clouds of dust and is gone; the room's boss event follows
                                        // (roomActState 4) (seen with its life forced to 0)
#define ZAKO_T1E_STATE_TOOK_DAMAGE 9    // a damaging hit with life left (OnDamage's life != 0 branch, code): stands in place
                                        // (anim 1) inside the blue-white column, then with its axe, 45-46 VSyncs, then
                                        // ZAKO_T1E_STATE_WIND_UP (seen with the damage bit forced)

// Type 0x24 of Trick Castle (ZakoAI_Type24_* of bns.062800), room 0x30: the boss's four lightning emitters. Room 0x30
// reached by the game's own room change from room 0x2D, its scripted exit zone written open by hand (type 0, what the
// room's own code writes once its slide is done) and Spike placed in it; in room 0x30 progress byte 1 written 2 by hand
// (the boss not beaten; the save had it beaten) and Spike placed 100 above the floor within the boss's range (he
// dropped to it), cookies held at 5, the camera held below one emitter looking up at it, no input. Spike was never
// hurt (player state 0 throughout); while the boss walked at him he was moved 1,462 in x/z (what moved him was not
// told apart). A small fixture with a dark cap over a glowing blue coil, under the wooden ceiling beams (seen in
// game), 2,048 above the floor (in RAM). Driven by the boss's phase (D_80145D20_type1EPhase, from the code): 2 while
// the boss appears, 1 while it powers up, 0 otherwise.
#define ZAKO_T24_STATE_IDLE 1           // 152 VSyncs between the boss's appearance and its power-up, and from the
                                        // power-up's end to the run's end (217, cut), while the phase read 0
#define ZAKO_T24_STATE_SPARK 2          // 2 to 20 VSyncs while the boss appeared, 26 to 40 while it powered up (from
                                        // the code a random countdown), sparking at random (from the code)
#define ZAKO_T24_STATE_BOLT 3           // 8 VSyncs ten times, an eleventh cut to 2 when the phase went 0; then
                                        // ZAKO_T24_STATE_SPARK; from the code SE 0x78 and a bolt to a random point near
                                        // the boss's strike point. Blue-white bolts were in view on some of its rows,
                                        // not on others; which emitter each came from was not told apart

// Type 0x19 in The Great Wall (ZakoAI_Type19_* of bns.05D800) and its five copies (ZakoAI_Type19_Update of Icicle Cave
// bns.050800, Jungle River bns.037800, Primitive Beach bns.044800, Specter's Factory rooms 0x38-0x3A and Specter Land
// rooms 0x4E-0x55), whose state code reads the same. Woken by its monkeySignal (written by hand in place of a monkey
// entering its node): 1 -> 2 -> 3 -> 4 -> 1 in all six (seen in game).
#define ZAKO_T19_STATE_IDLE 1       // a red patterned top over its ring; until the signal (from the code)
#define ZAKO_T19_STATE_OPENING 2    // 18 VSyncs; from the code its anim 1 plays and collision goes on (not seen on
                                    // camera)
#define ZAKO_T19_STATE_LIGHT 3      // the ring open, then white light above it, none again at the end; about 600 VSyncs
                                    // (a 300-frame count from the code)
#define ZAKO_T19_STATE_CLOSING 4    // the ring open, no light; then ZAKO_T19_STATE_IDLE
// Type 0x28 in Raining Lake (ZakoAI_Type28_* of bns.030000), Dexter's Island (bns.06B800), Primitive Ocean
// (bns.046800) and Dinosaur Valley (bns.033000), whose state code reads the same (from the code): a green plant. Spike
// near (in Primitive Ocean room 0x17 and Dinosaur Valley room 0x03 placed 700 from it in x): 1 -> 3 -> 4 -> 6 -> 1 in
// all four (seen in game; Dinosaur Valley's 6 in RAM only), twice in Primitive Ocean and once in Dinosaur Valley, the
// last 1 then going 3 -> 4 to the record's end in both. 6 follows 4 with or without a hit on Spike (from the code 4
// ends on its third attack, only the first of which fires a shot, or once its contact reads kind 6): in Primitive
// Ocean two of its 6s began the row after its shot hit him (contact kind 6; he was knocked down, player states
// 0x1D-0x21); in Dinosaur Valley its 4 ended after 160 VSyncs with its contact still 0, and Spike was knocked down
// twice while its contact stayed 0 (another type 0x28 stood 909 from him in x/z, not recorded, so what hit him is not
// shown).
#define ZAKO_T28_STATE_HIDDEN 1     // a dark spot with a small sprout
#define ZAKO_T28_STATE_EMERGE 3     // grows out of the ground into a larger plant
#define ZAKO_T28_STATE_FIRE 4       // fires a line of puffs from it toward Spike
#define ZAKO_T28_STATE_SINK 6       // shrinks into the ground inside a white flash; in Raining Lake entered as its shot hit
                                    // Spike (its contact kind 6, player state 0x1D)
// Types 0x67-0x69 in Dark Ruins (ZakoAI_Type67to69_* of bns.03E000, one handler for all three: the splitting enemy;
// a 0x67 splits into 0x68s and a 0x68 into 0x69s, from the code), room 0x0D: a purple blob (seen in game). Urban City's
// copy (bns.073000, room 0x36) uses the same names. With Spike held 120 in front of it by hand (a RAM hold) it went
// 3 on each row it knocked him down (player states 0x1D-0x21), seven times: 4 VSyncs into the record and 4 after each
// 3 ended (122 VSyncs each, the seventh cut by the record's end). With Spike placed 180 from it at load (knocked down
// the same way) and placed there again every 30 VSyncs, six times, each with his facing written toward it and a Stun
// Club swing (the club put in his hand by a RAM write; the first three fell in the knock-down and showed no swing),
// two hits split it into 0x68s (pink blobs, 2) and those into 0x69s (small purple blobs); in 1 again it moved toward
// him (579 to 122 in x/z, then unmoved to the record's end) and he was knocked back twice (0x1B, the second running
// to the record's end; what hit him the first time was not recorded).
#define ZAKO_T67to69_STATE_CHASE 1      // moves toward Spike
#define ZAKO_T67to69_STATE_SPLIT_HOP 2  // after a Stun Club hit (its life then read 20, a 0x68's, from the code): bounces up
                                        // and down several times, a pink blob; then ZAKO_T67to69_STATE_CHASE
#define ZAKO_T67to69_STATE_RUN_AWAY 3   // entered the VSync it knocks Spike down (player state 0x1D): moves away from him
// Type 0x1D's walking states (Primitive Beach and Primitive Ocean): each step it moved was compared with its facing
// (dir, from the code); in both states nearly every step goes sideways (seen in game).
#define ZAKO_T1D_STATE_SIDE_WALK 1  // walks sideways (every moving step within 10 degrees of 90 to its dir), with stops
#define ZAKO_T1D_STATE_SIDE_DASH 2  // dashes sideways (most moving steps within 10 degrees of 90 to its dir), faster than
                                    // the walk at first, then still while its turnLeft counts down
// Type 0x26, Spike far (Icicle Cave and Monkey Hot Springs): 2, then ZAKO_T26_STATE_BURROW with no shot fired, over and
// over (seen in game). 8 is never reached (from the code).
#define ZAKO_T26_STATE_LOOK_AROUND 2 // stands out of the ground, facing the camera, then turned one way and the other
                                     // (Icicle Cave); then ZAKO_T26_STATE_BURROW with no shot fired

// Type 0x20 and its type-0x1A segments, the spinning stack of Dark Ruins (ZakoAI_Type20_* / ZakoAI_Type1A_* of
// bns.03E000; the 0x1A handler also fills table slot 0x2B, from the code, and no saved scene has a 0x2B), room 0x0E:
// the 0x20 and its four segments (numbers 0-3, bottom to top) go 1 -> 2 -> 3 together, then 4 or 5 on each Stun Club
// hit, 4 life per hit (seen in game). Off screen it stays 1: its offscreen flag makes Zako_IsPlayerOutOfRange_8005656C
// report Spike out of range (seen in game; the reason from the code).
#define ZAKO_T20_STATE_WAIT 1           // from the code until Spike is within 0x300 of it in x/z and 0x600 in y
#define ZAKO_T20_STATE_STARTING 2       // 62 VSyncs; the segments' headings unchanged
#define ZAKO_T20_STATE_SPIN 3           // the segments turn, 0 and 2 one way and 1 and 3 the other
#define ZAKO_T20_STATE_STACK_HIT 4      // 40 VSyncs, after each hit that left the segment some life
#define ZAKO_T20_STATE_STACK_KNOCKOUT 5 // 46 VSyncs, after each hit that took a segment's life to 0: the segments above it
                                        // drop 280 (y grows downward); 160 VSyncs after the last, then
                                        // ZAKO_T20_STATE_SPIN with no segment left (the room signals are from the code)
#define ZAKO_T1A_STATE_WAIT 1           // as the 0x20
#define ZAKO_T1A_STATE_STARTING 2       // as the 0x20
#define ZAKO_T1A_STATE_SPIN 3           // heading turning (above); back to 3 with the 0x20 after each hit
#define ZAKO_T1A_STATE_STACK_HIT 4      // every live segment, not only the one hit, 42 VSyncs
#define ZAKO_T1A_STATE_STACK_KNOCKOUT 5 // every live segment on a hit that takes one to 0: the segments above it back to
                                        // ZAKO_T1A_STATE_SPIN after 48 VSyncs, the knocked-out one in 5 from then on
// Type20Stack.hitState (dark_ruins.c), the stack's hit being handled, in room 0x0E with the Stun Club put in Spike's
// hand by a RAM write, Spike placed 220 from the 0x20 in x at load and then every 30 VSyncs beside the lowest segment
// with life left and turned toward it by hand (nine swings started, five hits), cookies held at 5 by hand and the
// camera held on the 0x20 by hand. Spike was knocked down (PLAYER_STATE_HURT) four times; what hit him was not told
// apart.
#define ZAKO_T20_STACK_NONE 0     // no hit being handled (seen in RAM)
#define ZAKO_T20_STACK_HIT 1      // 42 VSyncs from each hit that left the segment some life (three whole runs, the
                                  // fourth cut by the record's end): a white-yellow flash at the stack's base in the
                                  // first shot after each hit, the hit segment red (seen in game); back to 0 on the row
                                  // the 0x20 left ZAKO_T20_STATE_STACK_HIT
#define ZAKO_T20_STACK_KNOCKOUT 2 // 48 VSyncs from the third hit on segment 0 (its life 0, from the code): the segments
                                  // above it dropped 280 in y within it (seen in RAM); back to 0 on the row the 0x20
                                  // left ZAKO_T20_STATE_STACK_KNOCKOUT, the stack's extra spin step raised from 0 to 2

// Type 0x1F of Dark Ruins (ZakoAI_Type1F_* of bns.03E000), room 0x0E: it runs along z and back, 1 -> 2 -> 4 -> 5 -> 1,
// and 2 -> 3 -> 4 when it runs into Spike (seen in game).
#define ZAKO_T1F_STATE_WAIT 1           // waits (it stayed 1 with Spike outside its searchRadius)
#define ZAKO_T1F_STATE_RUN 2            // anim 1, along z only, to its path end (from the code), or until
                                        // ZAKO_T1F_STATE_HIT_SPIKE
#define ZAKO_T1F_STATE_HIT_SPIKE 3      // anim 2, unmoved, 59 VSyncs; Spike's state 0x1D (from the code entered when its
                                        // hit sphere lands)
#define ZAKO_T1F_STATE_RETURN 4         // anim 1, back along z
#define ZAKO_T1F_STATE_PAUSE 5          // at its start point, 164 VSyncs, the last 120 of them on anim 0

// Type 0x06 of TV Tower (ZakoAI_Type06_* of bns.082800), room 0x41: 5 -> 6 -> 1 -> 2 -> 4 -> 5 ...; with Spike near
// it, 2 -> 3 -> 7 -> 1 (seen in game). Headings are from its facing vector (dir).
#define ZAKO_T06_STATE_PATROL 1         // moving; only a little after each shot
#define ZAKO_T06_STATE_STOP 2           // stopped, heading unchanged (82 VSyncs); with Spike near, briefly before
                                        // ZAKO_T06_STATE_ALERT
#define ZAKO_T06_STATE_ALERT 3          // 62 VSyncs, unmoved; its heading turned onto the direction to Spike
#define ZAKO_T06_STATE_TURN 4           // unmoved, turning toward Spike (it ended about 12 degrees off)
#define ZAKO_T06_STATE_SWEEP 5          // unmoved, 92 VSyncs; its heading swings 90 degrees each way and back
#define ZAKO_T06_STATE_TURN_ON 6        // unmoved, a short turn, then ZAKO_T06_STATE_PATROL
#define ZAKO_T06_STATE_SHOT_FIRED 7     // 6 VSyncs; its contact read kind 6 on the last and Spike's state 0x1D from the
                                        // next, the first of ZAKO_T06_STATE_PATROL (the shot itself is from the code)

// Type 0x6F of Specter Land (ZakoAI_Type6F_UpdatePlaced_8013E214, _UpdateSpawned_8013E52C and _Die_8013DF40 of
// bns.09C000). Placed form, room 0x4B, Spike placed 600 from it in x at load, the camera held near it by hand: 1 ->
// 2 -> 3 -> 4 -> 1 (seen in game). Spawned form, room 0x4C, after a coffin's (type 0x55) signal was written 1 by
// hand, Spike left 2,306 from it in x/z, the camera held on the coffin: 1 -> 4, never hurting him. The placed form's
// 5 stays a number (nothing sets it, from the code).
#define ZAKO_T6F_STATE_WAIT 1           // back where it was at load
#define ZAKO_T6F_STATE_SPAWN_WAIT 1     // spawned form: 40 VSyncs unmoved where it was spawned, at the open coffin, in
                                        // which a white glow shows (seen in game); then ZAKO_T6F_STATE_CIRCLE
#define ZAKO_T6F_STATE_PRE_GROW 2       // placed form: 78 VSyncs, unmoved, its size 0 (seen in RAM only)
#define ZAKO_T6F_STATE_GROW 3           // placed form: 18 VSyncs, unmoved, its size 0 up to 3, one step every 4 VSyncs;
                                        // 4 on ZAKO_T6F_STATE_CIRCLE's first row (seen in RAM only)
#define ZAKO_T6F_STATE_CIRCLE 4         // circles round Spike, about 2.6 times; Spike was knocked down during it. The
                                        // spawned form flew from the coffin to him and round him (1.7 turns once it was
                                        // within 1,000 in x/z, 293 to 994 from him), then stopped when its countdown
                                        // ran out, 480 VSyncs in, still reading 4 (seen in RAM only; from the code it
                                        // is removed then)
#define ZAKO_T6F_STATE_HIT 6            // after a Stun Club hit (contact kind 0xB, hit by an attack): anim 1, unmoved, its
                                        // frame running on and then held; it stayed in 6. From the code also entered
                                        // when its own hit sphere lands

// Type 0x60 of Specter Land (ZakoAI_Type60_Update_8013F894 of bns.09C000), room 0x4B slot 1, with Spike placed 1,000
// from it in x and 100 above it at load (he dropped to the floor), the camera held on it by hand, no input: 1 -> 2 ->
// 3 -> 1 ... (four full cycles and a cut fifth). A blue vase on a green floor (seen in game).
#define ZAKO_T60_STATE_WAIT 1           // 2 VSyncs each time after the record's first row (Spike was within 0x600 in
                                        // x/z, the code's test)
#define ZAKO_T60_STATE_SPAWN 2          // 48 VSyncs (anim 1) in each full cycle; from the code it spawns a type 0x18 at
                                        // the end
#define ZAKO_T60_STATE_SPAWNED 3        // 234 to 270 VSyncs: a white ghost appeared above it and flew at Spike (seen
                                        // in game); Spike was knocked down (player states 0x1D to 0x21) once in each
                                        // (what hit him was not recorded; the last knock-down still running at the
                                        // record's end); it went ZAKO_T60_STATE_WAIT 58 VSyncs after each knock-down
                                        // (from the code when the 0x18 re-arms it)

// Type 0x18 of Specter Land (ZakoAI_Type18_* of bns.09C000), room 0x4B: the ghost a type-0x60 vase lets out. Seen in
// one of the room's six dormant 0x18 slots (from the code the vase's spawn takes a random one), with Spike placed 1,000
// from the vase in x and 100 above the floor (he dropped to it), cookies held at 5, the camera held on the 0x18, no
// input: 1 -> 4 -> 6 -> 5, twice in full (seen in game). Spike was hurt (PLAYER_STATE_HURT, then 0x1E-0x21; the second
// time cut by the end at 0x20) 98 VSyncs into each 6, on the row its own hit flag rose; he had been hurt once before,
// during a ghost's run in another slot (not recorded; the cause not told apart).
#define ZAKO_T18_STATE_EMERGE 1         // 58 VSyncs both times, 150 above the vase, unmoved: a pale glow above it, then
                                        // a small white face, then a white ghost with a grinning face (seen in game)
#define ZAKO_T18_STATE_CHASE 4          // 22 and 20 VSyncs, flying at Spike (141 and 138 down, 62 and 53 in +x) until
                                        // within 512 of him (from the code)
#define ZAKO_T18_STATE_ATTACK 6         // 148 VSyncs both times, reaching over him (seen in game), moving 501 and 876
                                        // in +x; from the code it leaves at its animation's end, or for
                                        // ZAKO_T18_STATE_VANISH early when Spike is beyond 1,536 or the vase's life
                                        // is 0
#define ZAKO_T18_STATE_VANISH 5         // 6 VSyncs, then its slot killed (seen in RAM only); the vase went
                                        // ZAKO_T60_STATE_WAIT 2 VSyncs later. From the code it steps its model each
                                        // update, and the step that reaches 3 kills it and re-arms the vase

// Type 0x55 of Specter Land (ZakoAI_Type55_Update_8013DCE4 of bns.09C000), room 0x4C slot 0, its monkeySignal written
// 1 by hand at load (as a monkey entering its node would), Spike left where the scene has him (3,434 from it in x/z),
// the camera held on it by hand, no input. An upright wooden coffin (seen in game).
#define ZAKO_T55_STATE_CLOSED 1         // from the end of ZAKO_T55_STATE_OPEN to the record's end: the coffin shut, a
                                        // cross on its lid (seen in game)
#define ZAKO_T55_STATE_OPEN 2           // 122 VSyncs from the first row: the coffin open with a white glow inside (anim
                                        // 4, 58 VSyncs), then open and empty (anim 1, 64) (seen in game). From the code
                                        // the signal in ZAKO_T55_STATE_CLOSED also spawns a type 0x6F

// Type 0x52 of Jungle River (ZakoAI_Type52_* of bns.037800; a catfish), room 0x08, home (320, -1152, -5696),
// searchRadius 1920: 1 -> 2 -> 3 -> 4 -> 5 -> 6 -> 3 ..., and 7 -> 1 once Spike is far (seen in game).
#define ZAKO_T52_STATE_WAIT 1           // until Spike comes near its home
#define ZAKO_T52_STATE_CHARGE 2         // charges along its facing (dir unchanged), then stays where it stopped
#define ZAKO_T52_STATE_TURN_TO_SPIKE 3  // unmoved, its dir turned onto Spike, until he is at its muzzle point (1,560 ahead
                                        // of it, from the code); ZAKO_T52_STATE_RETURN when he goes far
#define ZAKO_T52_STATE_ZAP_WINDUP 4     // 32 VSyncs, anim 2, no lightning yet
#define ZAKO_T52_STATE_ZAP 5            // about 64 VSyncs, anim 1: blue-white lightning at its head; when its attack
                                        // reaches Spike (contact kind 6) his state goes to 0x4C (PLAYER_STATE_SWIM_HURT)
                                        // for 28 VSyncs, then 0x47 for 2 and back to 0x46
#define ZAKO_T52_STATE_ZAP_END 6        // 28 VSyncs, anim 3, lightning still at its head; then ZAKO_T52_STATE_TURN_TO_SPIKE
#define ZAKO_T52_STATE_RETURN 7         // once Spike is far from its home: back to where it waited, then
                                        // ZAKO_T52_STATE_WAIT

// Type 0x71 of Dexter's Island (ZakoAI_Type71_* of bns.06B800; a column with a six-sided top), room 0x1B: 1 -> 5 -> 2
// -> 3 -> 4 -> 5 ..., and 4 -> 6 at life 0 (seen in game, with D_80143898_childrenCleared written by hand). Its 1 was
// seen in a Time Attack scene with Spike left where it loads him (8,960 from it in x / z) and the camera held on it,
// then placed beside it by hand (he fell 2,036 and landed hurt). Its type-0x70 children were not watched.
#define ZAKO_T71_STATE_WAIT 1           // 300 VSyncs, at its home height, unmoved: a tall pink-brown column below a
                                        // purple column coming down from the top of the view (seen in game); from the
                                        // code it leaves 1 once Spike is within 0x800 of it in x / z:
                                        // ZAKO_T71_STATE_RISE on the row his placement showed
#define ZAKO_T71_STATE_RISE 5           // rises 2000 (y grows downward), 90 VSyncs
#define ZAKO_T71_STATE_WAIT_RAISED 2    // raised, until D_80143898_childrenCleared is set. What sets it in play (its four
                                        // type-0x70 children all knocked away) is from the code
#define ZAKO_T71_STATE_DROP 3           // comes back down, 154 VSyncs
#define ZAKO_T71_STATE_LOWERED 4        // lowered; Stun Club hits take 4 life each (only tried in this state); back
                                        // to ZAKO_T71_STATE_RISE when its 150-update countdown runs out (from the
                                        // code), ZAKO_T71_STATE_DEFEATED at life 0
#define ZAKO_T71_STATE_DEFEATED 6       // life 0: rises and stays risen, not broken up. The wreck model and the
                                        // Mechanism_Signal_8005B8A0(13, 0, 0) sent each update are from the code
// Dexter's Island's type-0x30 handler (ZakoAI_Type30_3B_Update_80140264) kills its slot once its parent reads
// ZAKO_T71_STATE_DEFEATED (from the code). Room 0x1B's only 0x30 has the 0x71 for its parent (seen in RAM; in the
// scene, as it loaded, the 0x71 already read ZAKO_T71_STATE_DEFEATED and both slots were killed).

// Type 0x29 of Dexter's Island (ZakoAI_Type29_* of bns.06B800; a sea turtle), room 0x18: 1 -> 2 -> 3 -> 4 -> 5 (seen
// in game, with D_800E78A2_zakoGenTrigger written by hand).
#define ZAKO_T29_STATE_WAIT_TRIGGER 1   // until D_800E78A2_zakoGenTrigger is set. What sets the trigger in play is from the
                                        // code (Zako_TriggerGenerator)
#define ZAKO_T29_STATE_TO_STOP 2        // along its path to its stop
#define ZAKO_T29_STATE_WAIT_RIDER 3     // at the stop until Spike drops onto its shell
#define ZAKO_T29_STATE_BOARDED 4        // unmoved, Spike on its shell (68 VSyncs)
#define ZAKO_T29_STATE_CARRY 5          // along its path, carrying Spike on its shell

// Type 0x34 of The Great Wall (ZakoAI_Type34_* of bns.05D800; a black bird on a roof ridge), room 0x2C: 1 ->
// 2 -> 3 -> 4 -> 5 -> 1 (seen in game, with Spike's position held in the air beside the roof; placed near it without
// the hold, he fell each of three times).
#define ZAKO_T34_STATE_WATCH 1          // until it sees Spike (from the code: within 0x1200 of it in x/z and in its
                                        // view cone); it stayed 1 with him 4,696 from it in x/z
#define ZAKO_T34_STATE_NOTICE 2         // unmoved, anim 1, 46 VSyncs
#define ZAKO_T34_STATE_MOVE 3           // moves along its path on the roof ridge to its end, 330 VSyncs
#define ZAKO_T34_STATE_PATH_END 4       // unmoved at the end, anim 3, 58 VSyncs
#define ZAKO_T34_STATE_TURN 5           // turns about to face back along the ridge, 186 VSyncs, then
                                        // ZAKO_T34_STATE_WATCH

// Type 0x02 of Jungle River (ZakoAI_Type02_* of bns.037800; a pink hopper), room 0x07: 1 -> 2 -> 3 -> 4 -> 1, three
// full cycles (seen in game, with the camera held on it and Spike far away; from the code it then faces its home).
#define ZAKO_T02_STATE_IDLE 1           // on the ground, unmoved, 86 VSyncs
#define ZAKO_T02_STATE_LEAP_START 2     // unmoved, its leap anim begun, 14 VSyncs (seen in RAM only)
#define ZAKO_T02_STATE_LEAP 3           // in the air, up to 637 above the ground and 260 in x, 54 VSyncs
#define ZAKO_T02_STATE_LAND 4           // back on the ground, 70 more in x, 30 VSyncs, then ZAKO_T02_STATE_IDLE

// Type 0x4A of Tranquil Temple (ZakoAI_Type4A_Update_8013D368 of bns.05A800; a dark red creature with white tusks),
// room 0x25: 1 -> 2 -> 3 -> 4 -> 3 -> 4 ... (seen in game, with Spike placed near its home; he was hurt twice
// with it beside him). Speeds in x/z.
#define ZAKO_T4A_STATE_WAIT 1           // until Spike is near its home (from the code: within its search radius in x/z)
#define ZAKO_T4A_STATE_FOLLOW_PATH 2    // along its path to its home, about 20 per VSync, 152 VSyncs (seen in RAM only)
#define ZAKO_T4A_STATE_CHARGE 3         // runs straight with dust at its feet, about 20 per VSync, 26 to 68 VSyncs
#define ZAKO_T4A_STATE_SKID 4           // slows from about 18 to 5 per VSync, 54 VSyncs in each of six runs, then
                                        // ZAKO_T4A_STATE_CHARGE again (from the code turned to a new heading)

// Types 0x0A / 0x58 of Primitive Ocean (ZakoAI_Type0A_58_* of bns.046800, one handler for both, from the code). The
// 0x0A (a hammerhead shark), room 0x16: 1 -> 2 -> 5 -> 1, and 3 when Spike was placed in front of it in the water (seen
// in game). The 0x58 (a dark blue shark, room 0x16), seen too: 2 -> 5 -> 1 -> 3 -> 4 -> 2, twice, with Spike placed in front of it in the
// water (its 3 ran 98 VSyncs, and he was hurt (0x4C) both times). Speeds in x/z.
#define ZAKO_T0A_58_STATE_PATROL 1      // swims, 100 to 108 VSyncs when nothing cut it short (0x58's: 164 once)
#define ZAKO_T0A_58_STATE_SLOW 2        // slows from about 15 to 8 per VSync, 70 VSyncs in each of 12 runs
#define ZAKO_T0A_58_STATE_ATTACK 3      // opens its jaws at Spike, 48 to 56 VSyncs; twice it lunged about 420 in x/z
                                        // and Spike was hurt (0x4C) near its end; then ZAKO_T0A_58_STATE_SLOW (with
                                        // 0x58: 98 VSyncs, a lunge of 1,440, then ZAKO_T0A_58_STATE_SWIM_ON)
#define ZAKO_T0A_58_STATE_BACK_OFF 5    // darts back about 320 in x/z in 8 VSyncs, then ZAKO_T0A_58_STATE_PATROL the other
                                        // way
#define ZAKO_T0A_58_STATE_SWIM_ON 4     // seen with type 0x58 only: after ZAKO_T0A_58_STATE_ATTACK swims on at about 16
                                        // per VSync, 34 and 84 VSyncs (from the code until its target or area edge),
                                        // then ZAKO_T0A_58_STATE_SLOW

// Type 0x01 of Dinosaur Valley (ZakoAI_Type01_* of bns.033000; the Triceratops), room 0x05: 1 -> 2 -> 3 -> 4 -> 1,
// three times (seen in game, with its state, anim, life and status set back by hand from the scene's 5, and its
// bomb-hit flag set by hand in place of a bomb). It circles its home at 1,000 (from the code its orbit radius).
// 5 (with life 0) is the saved scene's state; it was seen with nothing written, Spike left where the scene has him
// (2,995 from it), no input, cookies held at 5, the camera held on it.
#define ZAKO_T01_STATE_WALK 1           // walks round the circle, 0.14 of a turn in 180 VSyncs (0.17 in the first
                                        // run, 200 VSyncs)
#define ZAKO_T01_STATE_REAR 2           // rears its head, unmoved, 158 VSyncs; its life fell by 1 on entering it
#define ZAKO_T01_STATE_RUN 3            // runs round the circle, 0.92 of a turn in 398 VSyncs
#define ZAKO_T01_STATE_SLOW 4           // 0.10 of a turn in 64 VSyncs, then ZAKO_T01_STATE_WALK
#define ZAKO_T01_STATE_STOPPED 5        // 605 VSyncs to the record's end, unmoved (x 1,000, z 7): the Triceratops
                                        // standing on the grass, from 201 VSyncs in (anim 7) its head raised with its
                                        // mouth open in some shots (seen in game). From the code entered at life 0
                                        // near its stop angle, or when its monkeySignal reads
                                        // ZAKO_SIGNAL_MONKEY_RESTORE (ZakoAI_Type01_CheckRiderCaught)

// Types 0x30 / 0x3B of Dinosaur Valley (ZakoAI_Type30_3B_Update_8013EED0 of bns.033000, one handler for both, from the
// code; room 0x05 places only 0x30): the Triceratops's rider, in Dinosaur Valley only (the 0x30 / 0x3B handlers of
// Primitive Ocean, Tranquil Temple and Dexter's Island are other code: Primitive Ocean's has its own
// ZAKO_T30_3B_ROOM17_STATE_*, the other two read only their parent's state: ZAKO_T54_STATE_HIT and
// ZAKO_T71_STATE_DEFEATED, noted under those types). Seen in room 0x05 with
// the rider revived by hand (the scene has it killed, the Triceratops at life 0) and the Triceratops's state, anim,
// life and status written back by hand (1, 0, 3, 0), Spike's position held by hand 1,000 ahead of the rider along its
// facing (re-set every 10 VSyncs), cookies held at 5, the camera held on it, no input. Spike was never hurt.
#define ZAKO_T30_3B_STATE_RIDE 1        // 118 VSyncs at the start, then 1 or 2 between throws: a small figure in a red
                                        // helmet on the Triceratops's back (seen in game); from the code it throws when
                                        // the mount's animation frame is 0 and Spike is within 1,536 and in its view
#define ZAKO_T30_3B_STATE_THROW 2       // six times in full, 115 to 128 VSyncs, and a seventh cut by the end, each from
                                        // the row a type-0x4F slot went live: a black round object with a lit spark
                                        // held above its head (seen in game); from the code back to the mount's state
                                        // at its animation's end

// Type 0x4F of Dinosaur Valley (ZakoAI_Type4F_* of bns.033000), the rider's bomb, in the same run: seven bombs in the
// room's three dormant 0x4F slots, five of them to their end, the sixth cut by the end on the floor and the seventh
// in the air. Spike was never hurt.
#define ZAKO_T4F_STATE_THROW 1          // 139 to 154 VSyncs: at the rider's hand (571 above the floor; seen in game, as
                                        // ZAKO_T30_3B_STATE_THROW), then thrown up to 218 above the hand and down to
                                        // the floor, landing three times (seen in RAM only; from the code 35 updates
                                        // at the hand)
#define ZAKO_T4F_STATE_LANDED 2         // 81 to 91 VSyncs on the floor, unmoved: a black round bomb with a lit fuse on
                                        // the grass beside Spike (seen in game); then its slot killed (from the code it
                                        // explodes when a 40-update countdown ends)

// Type 0x36 of Primitive Ocean (ZakoAI_Type36_* of bns.046800; a grey armoured boat with a cannon), room 0x17:
// 4 -> 2 -> 1 -> 4 (seen in game, with its state and status set back by hand from the scene's 3 (wrecked, from the
// code), and the fire signal its rider sends (from the code) set by hand; the scene's rider slot is dead). Seen again
// with its init run again by hand (ZAKO_FLAG_INIT cleared and status written 0 at load), which spawned its rider (type
// 0x3B; that run's placement, cookies and camera hold are in the rider's block below): the same cycle with the rider's
// own fire signal, four times. ZAKO_T36_STATE_HIT seen in RAM only in a third run, set up by hand at load: the slot's
// active flag set, monkeySignal and status written 0 and life 20 (it read 20), Zako_EnableCollision_80051DEC called
// once (from the code its wreck turns its collision off), the Stun Club put in Spike's hand; its state written 1 at
// VSync 0; Spike's position held 320 in front of it along its facing and 100 above its y for the whole run (re-set
// every 5 VSyncs); at VSyncs 40, 100, 160 and 220 his facing written toward it and the right stick held up 4 VSyncs;
// cookies held at 5. Held there he was in 0x24 (PLAYER_STATE_FALL) from 6 VSyncs in until the first swing's state.
// The first swing hit it; after that swing and 14 VSyncs in state 0 Spike staggered (0x1C) for 169
// VSyncs and was then knocked down (0x1D, then 0x1E to the run's end), so the other three swings made no swing, while
// its contact read kind 6 on 2 rows every 23 to 25 VSyncs from his first stagger row to the end; what hit him was not
// told apart from the record. 1 -> 5 -> 1 -> 4, the last 4 to the run's end (no fire signal, so no shot). From the code
// its push sphere (ZakoAI_Type36_PushSphere_8013F790, attack 0, collision flags 0x100) takes no cookie, shows no hit
// flash and gives Spike on foot PLAYER_STATE_STAGGER, and the seventh such contact while he is still in 0x1B / 0x1C
// gives PLAYER_STATE_HURT with no cookie (Player_HandleContact_80067028); the run fits it (the stagger began on the
// first row of the first 2-row kind-6 span, and 0x1D came on the second row of the eighth, the seventh taken while
// already in the stagger; other objects in the room were not recorded).
#define ZAKO_T36_STATE_REST 1           // after firing, 182 VSyncs (from the code its 90-update countdown, then Spike
                                        // within 0xC00)
#define ZAKO_T36_STATE_FIRE 2           // a red flash and an orange shot from the cannon, 22 VSyncs
#define ZAKO_T36_STATE_WRECKED 3        // in the scene at load; with the init run again by hand and its monkeySignal
                                        // written ZAKO_SIGNAL_MONKEY_RESTORE by hand, from the next game update to the
                                        // run's end (300 VSyncs), status 1, its rider killed the same VSync: the
                                        // figure gone from the cannon (seen in game). From the code its model swapped,
                                        // its collision off and dark smoke
#define ZAKO_T36_STATE_WAIT_FIRE 4      // until the fire signal: 899 VSyncs without it; left on the row each write
                                        // of it first showed; with the rider, 26 VSyncs each time
#define ZAKO_T36_STATE_HIT 5            // 18 VSyncs from the row after its contact read a hit by an attack (life 20
                                        // to 16, anim 2), then ZAKO_T36_STATE_REST; from the code its animation's end
                                        // ends it, and a hit that takes its last life wrecks it instead

// Types 0x30 / 0x3B of Primitive Ocean (ZakoAI_Type30_3B_Update_8013FF9C of bns.046800; other code than Dinosaur
// Valley's ZAKO_T30_3B_STATE_*, so its own prefix): the 0x36 boat's rider, which the boat's init spawns as type 0x3B
// (from the code; room 0x17 has the only boat). Seen in room 0x17 with the boat's init run again by hand (the scene has
// the boat wrecked and the rider killed), Spike placed 1,500 from the boat in x and 200 above it (he fell into the
// water and swam still, never hurt), cookies held at 5, the camera held on the rider, no input: 1 -> 2 -> 3 -> 1, four
// times (the last 1 cut by the end). A small figure in a grey helmet with a red top and yellow shorts, on the boat's
// black cannon (seen in game).
#define ZAKO_T30_3B_ROOM17_STATE_WAIT 1     // 182 VSyncs three times (2 at the start, 165 cut by the end), until
                                            // the boat goes ZAKO_T36_STATE_WAIT_FIRE
#define ZAKO_T30_3B_ROOM17_STATE_SIGNAL 2   // 24 VSyncs four times, from the VSync the boat went
                                            // ZAKO_T36_STATE_WAIT_FIRE: its arms out or one arm raised (seen in game);
                                            // from the code SE 0x52, and the boat's fire signal set at its animation's
                                            // end (it read 1 from ZAKO_T30_3B_ROOM17_STATE_FIRING's first VSync)
#define ZAKO_T30_3B_ROOM17_STATE_FIRING 3   // 24 VSyncs four times, while the boat fired, until the VSync it left
                                            // ZAKO_T36_STATE_FIRE: its arms lowered (seen in game)

// Type 0x1C of Dexter's Island (ZakoAI_Type1C_* of bns.06B800; a grey cratered ball), room 0x1A: 2 -> 3 -> 4 -> 1 ->
// 2 -> 3 -> 4 (seen in game, with Spike placed at it once; he was hurt landing from there (0x4B), and again when its
// hit landed on him). Speeds in z; its x did not change.
#define ZAKO_T1C_STATE_DROP 1           // falls from 3,780 above its home height and bounces (twice on the rows), 86
                                        // VSyncs, then ZAKO_T1C_STATE_ROLL (from the code on its 4th landing)
#define ZAKO_T1C_STATE_ROLL 2           // rolls along its path, about 14 to 17 per VSync
#define ZAKO_T1C_STATE_SHATTER 3        // 2 VSyncs (seen in RAM only): once the row after Spike's body touched it, once
                                        // the row after its hit landed on him as it rolled up to where he stood, 458
                                        // from him in x/z (from the code its hit sphere; a hit on it does it too)
#define ZAKO_T1C_STATE_BROKEN 4         // in grey chunks, then gone, 482 VSyncs (from the code its 240-update
                                        // countdown), then ZAKO_T1C_STATE_DROP

// Type 0x57 of Dexter's Island (ZakoAI_Type57_Update_8013E200 of bns.06B800), room 0x19, and of Trick Castle
// (ZakoAI_Type57_Update_8013F740 of bns.062800), room 0x33: the same steps in two copies. From the code Trick
// Castle's copy drifts slower in x / z in its drop (its fall the same) and moves slower along its path, lands 2 times
// in mode 1 instead of 5 and bounces back a quarter of its speed instead of half, has no sideways sway in mode 0, plays
// SE 0xB2 instead of 0xAF on its landings and steps, and its burst's pieces fly out faster along its facing and do not
// bounce (other helper code).
// Each spawn picks a mode (unkDD) at random: 0 lands once, 1 bounces (from the code). Seen in RAM only, Spike not moved
// by hand (in room 0x19 he moved 160 in +z over the first 20 VSyncs with no input, then stood), no input, cookies held
// at 5, never hurt: 1 -> 2, then the slot killed (its active flag cleared; the state column kept 2) and spawned again
// in 1, in both rooms.
#define ZAKO_T57_STATE_DROP 1           // mode 0, net first row to last: 52 VSyncs in room 0x19 (four runs on three
                                        // slots), down 2,450 (y -6793 to -4343) and 1,200 in x; 48 VSyncs in room 0x33
                                        // (three runs), down 2,093, 414 in -x and 69 in -z. Mode 1 (one run, in it
                                        // at load, room 0x19): its 3rd and 4th landings; the 5th came on the first row
                                        // of ZAKO_T57_STATE_FOLLOW_PATH
#define ZAKO_T57_STATE_FOLLOW_PATH 2    // mode 0, net first row to last: 218 VSyncs twice in room 0x19 (198 on
                                        // another slot's path), 4,680 in x and 2,268 down; 264 VSyncs twice in room
                                        // 0x33, 2,979 in -x, 2,558 in -z and 1,757 down; then the slot killed (from
                                        // the code it bursts into 20 pieces at its path's end)

// Type 0x15 of Dexter's Island (ZakoAI_Type15_* of bns.06B800; a large red creature whose jaws open), room 0x18:
// 1 -> 2 -> 3 -> 4 -> 1, unmoved (seen in game, with one Stun Club swing at it (the club put in Spike's hand by a RAM
// write, Spike placed in front of it and turned to face it) and Spike placed away again).
#define ZAKO_T15_STATE_CLOSED 1         // jaws closed (from the code until a hit on its body box)
#define ZAKO_T15_STATE_OPENING 2        // the jaws opening, 96 VSyncs; entered during the swing
#define ZAKO_T15_STATE_OPEN 3           // wide open, 628 VSyncs, left on the row Spike was placed away (from the code
                                        // a 240-update countdown, then Spike not within 0x600 of its body box in x/z)
#define ZAKO_T15_STATE_CLOSING 4        // closing, 92 VSyncs, then ZAKO_T15_STATE_CLOSED

// Type 0x25 of The Great Wall (ZakoAI_Type25_* of bns.05D800; a flying brown pot with a red rim), room 0x28:
// 1 -> 2 -> 5 -> 1, twice, then 2 (seen in game, with Spike held in the air under it by hand). Speeds in x/z. From
// the code the handler has no 3 or 4: it goes from 2 to 5 itself.
#define ZAKO_T25_STATE_WAIT 1           // 122 VSyncs in each of two runs, moving about 6 per VSync (from the code it
                                        // circles its home for a 60-update count, then looks for Spike below it)
#define ZAKO_T25_STATE_CHASE 2          // flies to about 512 above Spike, about 6.6 per VSync, 54 VSyncs in two runs
                                        // (a third cut by the record's end)
#define ZAKO_T25_STATE_ATTACK 5         // hovers over him (within 166 in x/z), 270 and 242 VSyncs, the stick on its top
                                        // turning for the last 60; Spike was hurt once, at the end of the second (from
                                        // the code it fires during that turn)

// Type 0x45 of The Great Wall (ZakoAI_Type45_* of bns.05D800), room 0x2A, where its one slot is also the generator's
// (mode 2: from the code it spawns while Spike is between 256 and 2,816 from the generator's home and fewer than three
// are live). Spike placed 1,560 from that home in z, 100 above the floor (he dropped to it), cookies held at 5, the
// camera held on it, no input: 1 -> 2 -> 3 -> 4, then killed and spawned again (1 -> 2 -> 3, cut by the end). Never
// hurt; it came no nearer than 1,824 to him in x/z. A cylinder with a dark rim and a pale speckled face (seen in game).
#define ZAKO_T45_STATE_RISE 1           // 70 VSyncs both times at its path's first point, rising from below (from the
                                        // code it starts 1,000 below its home height): y -2491, down to -1919, up to
                                        // -3494; -3584 on the next state's row (seen in RAM only)
#define ZAKO_T45_STATE_WAIT 2           // 48 VSyncs both times, unmoved at its home height, anim 1: on the walkway
                                        // behind a red banner (seen in game)
#define ZAKO_T45_STATE_FOLLOW_PATH 3    // 618 VSyncs along its path: 3,584 in +x and 3,584 in -z (z up to 4,352 on the
                                        // way), its y 3,574 lower by the end; along the walkway in the shots (seen in
                                        // game)
#define ZAKO_T45_STATE_FALL 4           // 42 VSyncs, dropping 1,680 (y -10 to 1,670): below the walkway over clouds in
                                        // the shots (seen in game); its slot killed on the next row, the generator's
                                        // live count 1 to 0, and it was spawned again 2 VSyncs later

// Type 0x3D of The Great Wall (ZakoAI_Type3D_Update_8013DC64 of bns.05D800), room 0x29, whose generator is mode 3
// (from the code a trigger spawns two, 10 updates apart; on the rows each spawned 1,022 to 1,054 from the generator's
// home in x/z, 20 VSyncs apart). Seen with the generator's trigger (zakoCtl.genTrigger) written 1 by hand twice, 280
// VSyncs apart (in the game a hit on the room's WobbleOnHit object sets it, from the code), Spike where the scene has
// him (never hurt), cookies held at 5, the camera held on one 0x3D, no input: four spawns in the room's two slots, each
// 1 -> 2, then its slot killed and the generator's live count 1 lower. A black dome hanging on a gold chain (seen in
// game).
#define ZAKO_T3D_STATE_LOWER 1          // 38 VSyncs each time: its shadow on the floor, then the dome coming down
                                        // above it (seen in game)
#define ZAKO_T3D_STATE_DOWN 2           // 118 VSyncs each time: on the floor in a white ring of dust, later raised off
                                        // it again (seen in game); from the code SE 0x79, its hit sphere on for 0x2A
                                        // frames of its animation, and its slot killed at the animation's end

// Types 0x42 / 0x4C (one handler for both, from the code; both rooms place only 0x4C) of Specter's Factory room 0x38
// (ZakoAI_Type42_4C_* of bns.078000) and TV Tower room 0x42 (bns.082800), whose code reads the same: a machine
// that waits hidden in the floor, raised and lowered by its monkeySignal (from the code a monkey reaching a flagged
// path node writes it). Seen in room 0x38 with Spike in the tank (the scene has him riding it), he and the tank
// placed 2,000 from the machine in x at load and his facing written toward it, its monkeySignal written 1 by hand at
// load, cookies held at 5, the camera not held, R3 (the tank's cannon) pressed at times: 2 -> 3 -> 4 -> 3 -> 4 ...,
// each cannon hit with life left 5 then 3 -> 4, and the hit that took its last life 6 -> 7; in one run the signal
// written again by hand twice (lowered, then raised again). In that run the tank was lost after the machine's third
// hit (Spike off it, then hurt on foot while it aimed and fired by turns; causes not told apart). A green-and-grey
// machine with red lights, a square dark opening on its front and a pink face behind a blue window, on a round base
// (seen in game). Seen in room 0x42 in RAM only (the held camera showed a wall), with the signal written by hand and
// Spike on foot placed 1,500 from it in x, 100 above the floor (no fall state): 2 -> 3 -> 4 -> 3 ...; Spike hurt
// three times while it aimed and fired by turns (cause not told apart).
#define ZAKO_T42_4C_STATE_RISE_OR_HIDE 2   // from each signal: with its raised flag set, 138 VSyncs, a pale green light
                                           // column over its base, then the machine rising 112 in it (seen in game);
                                           // with the flag cleared (the second write), back down on its first row and
                                           // only its base in view (seen in game) until the next signal, 100 VSyncs
#define ZAKO_T42_4C_STATE_AIM 3            // 32 VSyncs after rising, 46 to 60 between shots, 2 after a hit; from the
                                           // code it turns to Spike and waits out a reload countdown set from his
                                           // distance
#define ZAKO_T42_4C_STATE_FIRE 4           // 58 VSyncs most times (59 and 63 once each), 34 to 50 when a hit cut it: a
                                           // red flash on its top (seen in game); from the code one shell at its
                                           // animation's frame 15
#define ZAKO_T42_4C_STATE_HIT 5            // 28 to 33 VSyncs from each cannon hit with life left, its life 1 lower on
                                           // its first row: a white flash on it (seen in game); hits are not counted in
                                           // this state or in 2 (from the code)
#define ZAKO_T42_4C_STATE_BLOWN_UP 6       // 57 VSyncs from the hit that took its last life: thrown up 534 and down
                                           // again, seen in the air among explosions (seen in game)
#define ZAKO_T42_4C_STATE_WRECKED 7        // from then to the run's end (512 VSyncs, cut): 108 below its raised
                                           // height, broken open on its base (seen in game); from the code dark smoke

// Type 0x2D of Jungle River (ZakoAI_Type2D_Update_8013DE78 of bns.037800), seen in room 0x09 with Spike left where
// the scene has him, cookies held at 5, the camera held on it, no input: 1 for the whole 605-VSync run. A brown fish
// with fins, in the water (seen in game).
#define ZAKO_T2D_STATE_SWIM 1           // swims about its home at its home height, 13 to 1,191 from it in x/z (seen in
                                        // RAM); from the code it follows a point circling its home at its area
                                        // radius (512)

// Type 0x44 of Frozen Ocean (ZakoAI_Type44_Update_8013E38C of bns.04B800) and Icicle Cave (bns.050800), whose code
// reads the same: it never moved (seen in RAM); its monkeySignal (from the code a monkey reaching a flagged path node
// writes it) plays a raise, and a 50-update countdown then plays a lower. Seen in Frozen Ocean room 0x1D and Icicle
// Cave room 0x1F with the signal written 1 by hand at load (in room 0x1D again 400 VSyncs later), Spike left where the
// scene has him, cookies held at 5, the camera held on it, no input: 2 -> 1 -> 2 -> 1 for each signal. In room 0x1F a
// flat board with a face on it, on a post (seen in game); in room 0x1D a small blue-and-orange object (seen in game).
#define ZAKO_T44_STATE_HOLD 1           // still: raised and in view for 70 VSyncs after a raise; after a lower, down
                                        // with at most a speck of it showing (seen in game); from the code its
                                        // animation loops
#define ZAKO_T44_STATE_RAISE_OR_LOWER 2 // 28 VSyncs each whole time: raised into view from each signal, or lowered
                                        // when the countdown ends (seen in game); then ZAKO_T44_STATE_HOLD at the
                                        // animation's end (from the code)

// Type 0x46 of Primitive Beach (ZakoAI_Type46_Update_8013E090 of bns.044800), seen in room 0x14 with Spike left where
// the scene has him, cookies held at 5, the camera held on it, no input: 1 for the whole 305-VSync run. A small blue,
// white and red striped thing in the water (seen in game). From the code its handler only sets it up.
#define ZAKO_T46_STATE_IDLE 1           // unmoved (seen in RAM), its pose changing between the shots (seen in game)

// Type 0x48 of TV Tower (ZakoAI_Type48_Update_80140E94 of bns.082800), seen in room 0x42 with Spike left where the
// scene has him, cookies held at 5, the camera held on it, no input: 1 for the whole 605-VSync run. A red dome with
// white spots on a track, eyes under its rim (seen in game).
#define ZAKO_T48_STATE_PATROL 1         // goes to and fro: one whole leg 764 in x/z between turns 330 VSyncs apart
                                        // (seen in RAM); from the code it follows its path

// Type 0x3E of Jungle River (ZakoAI_Type3E_* of bns.037800, room 0x06) and Urban City (ZakoAI_Type3E_* of bns.073000,
// room 0x35), the same steps in two copies; a small yellow-and-black striped flier: 1 -> 2 -> 3 -> 1 (seen in game,
// with Spike placed under it and then placed away). Speeds in x/z.
#define ZAKO_T3E_STATE_CIRCLE 1         // circles its home, about 25 per VSync, 2.6 to 7.4 turns in 420 to 581 VSyncs
#define ZAKO_T3E_STATE_CHASE 2          // after Spike, 94 to 114 VSyncs (from the code a countdown); twice in Jungle
                                        // River it reached him, he was knocked back and it stopped moving (from the
                                        // code killed)
#define ZAKO_T3E_STATE_RETURN 3         // back toward its home and up to its home height, about 9 per VSync, 146 and
                                        // 122 VSyncs (and 4 once, when it was already near), then
                                        // ZAKO_T3E_STATE_CIRCLE at that height 286 and 168 from its home in x/z (from
                                        // the code once inside its area)

// Type 0x27 of Dexter's Island (ZakoAI_Type27_Update_8013E6BC of bns.06B800; a small many-coloured crystal-like
// creature), room 0x19: 1 -> 2 -> 3 -> 1 (seen in game, with Spike placed under it and then placed away). Speeds in
// x/z.
#define ZAKO_T27_STATE_CIRCLE 1         // circles its home, about 25 per VSync, 6.3 turns in 471 VSyncs
#define ZAKO_T27_STATE_CHASE 2          // after Spike, 112 VSyncs, rising 1,120 toward his height
#define ZAKO_T27_STATE_RETURN 3         // back to its home and height, about 9 per VSync, 96 VSyncs, then
                                        // ZAKO_T27_STATE_CIRCLE

// Type 0x47 of Trick Castle (ZakoAI_Type47_Update_8013FB20 of bns.062800; a small purple winged flier), room 0x2F:
// 1 -> 2 -> 3 -> 1 (seen in game, with Spike placed under it and then placed away). Speeds in x/z. Its Specter Land
// copy (ZakoAI_Type47_Update_8013D810 of bns.09C000) is the same C and carries the names (from the code); it was not
// run: no slot of the room 0x48-0x4C scenes holds type 0x47 (a load printout).
#define ZAKO_T47_STATE_WAIT 1           // unmoved at its home
#define ZAKO_T47_STATE_CHASE 2          // after Spike, 80 VSyncs
#define ZAKO_T47_STATE_RETURN 3         // back to its home, about 8 per VSync, 62 VSyncs, then ZAKO_T47_STATE_WAIT

// Type 0x2E of Jungle River (ZakoAI_Type2E_Update_80140BC8 of bns.037800; a grey boulder), room 0x0A: 1 -> 2 -> 3,
// three times (seen in game, with Spike far from it and never hurt). It moved in y and z only.
#define ZAKO_T2E_STATE_DESCEND 1        // comes 1,281 down from its start while moving 2,125 in z, 86 VSyncs in two
                                        // runs (from the code until its second path point)
#define ZAKO_T2E_STATE_ROLL 2           // rolls on at that height, about 30 per VSync in z, 83 and 84 VSyncs
#define ZAKO_T2E_STATE_BURST 3          // grey chunks where it stopped; the slot then reads 3, unmoved, for 84 and 110
                                        // VSyncs (531 in a second slot), then ZAKO_T2E_STATE_DESCEND from its start
                                        // (from the code it is killed at its path's end)

// Type 0x40 of Icicle Cave (ZakoAI_Type40_Update_8013DD40 of bns.050800; a large ice block), room 0x20: 2 -> 3 -> 1
// -> 2, twice (seen in game, with Spike far from it and never hurt). It moved in x and y only.
#define ZAKO_T40_STATE_DROP 1           // drops 1,503 from its start while moving 782 in x, 34 VSyncs in two runs (from
                                        // the code until its second path point)
#define ZAKO_T40_STATE_ROLL 2           // rolls along its path, about 18 per VSync in x, 392 VSyncs in the one whole
                                        // run
#define ZAKO_T40_STATE_BURST 3          // at its path's end, 4 VSyncs in two runs (seen in RAM only; from the code it
                                        // bursts and is killed), then ZAKO_T40_STATE_DROP from its start

// Type 0x32 of Jungle River (ZakoAI_Type32_Update_801411B8 of bns.037800, room 0x06) and Primitive Ocean
// (ZakoAI_Type32_Update_8013EAF8 of bns.046800, room 0x16), the same steps in two copies; small green fish in the
// water: 1 -> 2 -> 1, twice in each (seen in game, with Spike placed at it twice; he swam, never hurt). Speeds in
// x/z. Its Trick Castle copy (ZakoAI_Type32_Update_8013FF2C of bns.062800) takes Primitive Ocean's steps and carries
// the names (from the code); it was not run: no slot of the room 0x2D-0x33 scenes holds type 0x32 (a load printout).
#define ZAKO_T32_STATE_CIRCLE 1         // circles its home (477 from it in Jungle River, 384 in Primitive Ocean), about
                                        // 3 to 4 per VSync
#define ZAKO_T32_STATE_DART 2           // from the row Spike was placed at it, the same circle at 10.8 to 14.4 per
                                        // VSync, 60 to 64 VSyncs (from the code a speed ramp up and down), then
                                        // ZAKO_T32_STATE_CIRCLE

// Type 0x37 of Jungle River (ZakoAI_Type37_Update_8013D300 of bns.037800), room 0x06: 1 -> 2 -> 1, three times,
// unmoved (seen in game, with Spike placed at it once; the shots show a large brown pot-like shape there). Spike fell
// beside it from there, and was later knocked back beside it (0x1B), the cause not recorded.
#define ZAKO_T37_STATE_IDLE 1           // holds its pose (anim 2 here)
#define ZAKO_T37_STATE_ANIM 2           // plays one animation to its end (anim 3 here), 30 VSyncs in each of three
                                        // runs, each begun when Spike's body touched it (contact kind 1), then
                                        // ZAKO_T37_STATE_IDLE (from the code hits and monkey signals start it too,
                                        // and so does Spike outside 0x400 of its home while it is in anim 0)

// Type 0x41 of Dinosaur Valley (ZakoAI_Type41_Update_8013FA24 of bns.033000; a speckled egg in a nest), room 0x03:
// 1 -> 2 -> 1, unmoved (seen in game, with one Stun Club swing at it: the club put in Spike's hand by a RAM write,
// Spike placed 300 from it and turned to face it by a RAM write). Spike was then grabbed (0x2E) and carried off by a
// large grey flier, never hurt.
#define ZAKO_T41_STATE_IDLE 1           // holds its pose: whole before the hit, broken open after it (anim 5)
#define ZAKO_T41_STATE_ANIM 2           // plays one animation to its end: from the row after the hit, the egg's top
                                        // coming off (anim 4), 100 VSyncs (from the code monkey signals start other
                                        // animations here)

// Type 0x54 of Tranquil Temple (ZakoAI_Type54_Update_8013D04C of bns.05A800), room 0x25: 1 -> 2 -> 1, unmoved (seen
// in RAM only, with one Stun Club swing at it: the club put in Spike's hand by a RAM write, Spike placed on the floor
// 300 from it and about 700 below it, turned to face it by a RAM write; never hurt).
#define ZAKO_T54_STATE_IDLE 1           // until a hit
#define ZAKO_T54_STATE_HIT 2            // from the row after the club's hit, 178 VSyncs (from the code its hit
                                        // animation, with status 1), then ZAKO_T54_STATE_IDLE
// Tranquil Temple's type-0x30 / 0x3B handler (ZakoAI_Type30_3B_Update_8013D1BC) sets its size to 0 while its parent
// reads ZAKO_T54_STATE_HIT (from the code). Room 0x25's only 0x3B has the 0x54 for its parent (seen in RAM).

// Type 0x07 of Frozen Ocean (ZakoAI_Type07_* of bns.04B800; the mammoth), room 0x1D: 1 -> 3 -> 1 (seen in game, with
// Spike's position held 650 behind it by hand, re-set every 4 VSyncs, turned to face it by a RAM write, and one Stun
// Club swing at its body, the club put in his hand by a RAM write). Spike was hurt (0x1D) during the stomp. 4 (from the
// code after a hit on the target on its back that leaves it life) was not reached at first: with Spike's position held
// by hand 200 behind that target's collision shape, at three heights from about 100 below it to about 150 above, and 12
// swings in each with his facing written toward the shape, its contact was never set (from the lowest height the swings
// hit the body instead, and it entered ZAKO_T07_STATE_STOMP twice; Spike was not hurt in those runs). In the room's
// saved scene that target is off (D_80140BC0_type07BackTargetOn 0, in RAM; from the code its collision removed). 4 was
// later written by hand for the type 0x1B's run (below). It was reached in a run with that target turned on: the
// mammoth's ZAKO_FLAG_INIT cleared and its status written 0 by hand at load (from the code its init ran again: target
// on, in RAM from the first row, and the rider spawned, its state changing in the run); the club put in Spike's hand by
// a RAM write; his position held 200 behind the shape along the mammoth's facing and 20 above the shape's y (the
// shape's position read from RAM), re-set every 5 VSyncs (every 4 in 3 and 4); from VSync 60, every 30 VSyncs until it
// entered 4, his facing written toward the shape and the club swung (right stick up, 4 VSyncs; one swing ran); camera
// held on it; cookies held at 5. 1 -> 4 -> 1. Spike in player state 0x24 (held in the air) from the hold's first effect
// on, apart from the swing's rows and 2 rows of 0 after them; never hurt.
#define ZAKO_T07_STATE_WALK 1           // walks its path, about 5 per VSync in x/z
#define ZAKO_T07_STATE_STOMP 3          // from the row after the hit: ends its walking step (8 to 62 VSyncs), then
                                        // rears up and stomps (a white ring spreading from its feet, seen once); 206 to
                                        // 260 VSyncs in three runs, moving 43 to 325 in x/z, then ZAKO_T07_STATE_WALK
#define ZAKO_T07_STATE_BACK_HIT 4       // from the row its back shape's contact read kind 0xB (the swing's hit, its
                                        // life 10 -> 6 on that row): 62 VSyncs, walking 283 in x/z (net), then
                                        // ZAKO_T07_STATE_WALK; its rider in ZAKO_T1B_STATE_AIM on the same rows (seen
                                        // in RAM only). From the code a 30-update countdown with its model flashing
                                        // between 7 and 0x81

// Type 0x1B of Frozen Ocean (ZakoAI_Type1B_Update_8013E174 of bns.04B800), room 0x1D: the mammoth's rider. In the
// room's saved scene the mammoth's back target is off and the rider killed (in RAM); the mammoth's ZAKO_FLAG_INIT was
// cleared and its status written 0 by hand, so its init ran again (from the code: back target on, rider spawned; both
// in RAM from the first row). The mammoth's state was then written 4 by hand twice, with the 30-update countdown its
// back-hit code sets (a back-target hit that leaves it in 4 was not got). Spike placed 1,500 from the rider's load
// point in x, 100 above the floor (he dropped to it), cookies held at 5, the camera held on it, no input: 1 -> 2 -> 3
// -> 1, twice. Never hurt. In the mammoth's back-hit run (above), with no state written: 1 -> 2 -> 3 -> 1 (2 on the
// 62 rows the mammoth read ZAKO_T07_STATE_BACK_HIT, 3 for 65 VSyncs from the row it left it; seen in RAM only).
#define ZAKO_T1B_STATE_WAIT 1           // 200 VSyncs at the start, 278 after the first 3, and from the second 3 to the
                                        // record's end: a round woven basket shape on the mammoth's back, its top dark
                                        // (seen in game); from the code it turns with the mammoth until that reads
                                        // ZAKO_T07_STATE_BACK_HIT
#define ZAKO_T1B_STATE_AIM 2            // 60 VSyncs both times, from the row the mammoth's 4 showed to the row it left
                                        // it: the basket's top light with a small green patch, drawn red in one shot
                                        // (seen in game); from the code its light on, turned to Spike, SE 0x54
#define ZAKO_T1B_STATE_SHOOT 3          // 62 VSyncs both times, looking as in ZAKO_T1B_STATE_AIM (seen in game); from
                                        // the code it fires at Spike (SE 0x58, a shot when its 30-update countdown is a
                                        // multiple of 5); no shot showed in the screenshots viewed

// Type 0x14 of Dark Ruins (ZakoAI_Type14_* of bns.03E000), room 0x0C, a red creature circling its home: 1 -> 2 after
// one Stun Club hit (the club put in Spike's hand by a RAM write; his position held 220 behind it along its facing by
// hand, re-set every 10 VSyncs, his facing written toward it before each swing every 30 VSyncs; the third swing hit).
// At first the hold point was in the air (player state 0x24 for 19 VSyncs). Spike was hurt as it exploded (0x1D, then
// 0x1E to the record's end, the hold keeping him in place). The copies of Specter's Factory (bns.078000) and Tranquil
// Temple (bns.05A800) take the same states and carry the names (from the code; their circling helper
// ZakoAI_Type14_Circle plays no SE 0x2B, Dark Ruins' ZakoAI_Type14_CircleSE does); they were not run: no slot of the
// rooms 0x38-0x3A and 0x25 scenes holds type 0x14 (a load printout), and the enemy files of rooms 0x26 and 0x27 place
// none.
#define ZAKO_T14_STATE_CIRCLE 1         // circles its home
#define ZAKO_T14_STATE_EXPLODE 2        // from 16 VSyncs after the hit (life 0, thrown up 364 by then, 368 from that
                                        // row on): a white sphere spreading round it, then a "50" and sparkles where
                                        // it was (seen in game); the state read 2 to the record's end

// Type 0x0D (ZakoAI_Type0D_*; the same code in Cryptic Relics bns.042800, The Great Wall bns.05D800 and Trick Castle
// bns.0C3000), one run in each of rooms 0x11 (behind bars), 0x2A and 0x32 (a red winged creature, in 0x32 in front of
// a barred window; seen in game): Spike placed 600 from it in z by hand at load (in room 0x2A 424 below it, on the
// floor; in room 0x32 at its height, in the air: he fell to a slope and slid away down it, player states 0x24, 0x42,
// 0x43), the camera held on it, no input, cookies held at 5. 1 -> 2 -> 1 (room 0x2A: twice). In room 0x11 its fire
// knocked him down (0x1D, then 0x1E-0x21); in room 0x2A he was knocked down in each attack (what hit him was not
// recorded) and, standing with no input, his z changed by 757 in the first attack and by up to 872 between the two
// (what moved him was not recorded). The Specter Land copy (bns.09C000) is the same code, its helpers included, and
// takes the same names (from the code); it was not run: no slot of rooms 0x48-0x4C's saved scenes holds type 0x0D.
#define ZAKO_T0D_STATE_WAIT 1           // until Spike was in range (the range test is the code's); after the attack
                                        // it stayed 1 to the record's end in rooms 0x11 (he knocked 849 away in x/z)
                                        // and 0x32 (he slid away), and 380 VSyncs in room 0x2A before its second attack
#define ZAKO_T0D_STATE_ATTACK 2         // 132 VSyncs (133 in room 0x32; anims 1 then 2): a flame flies from it toward
                                        // Spike (seen in game in rooms 0x11 and 0x32)

// Zako.monkeySignal values (Zako_SignalBySpawn_80052CC0's second argument), from the code: each value has one sender,
// and the name says only who sent it (monkey.c); what the enemy does with it is per type.
#define ZAKO_SIGNAL_MONKEY_ENTER_NODE 1 // Monkey_EnterNode_80040DB0, at a node with flag 0x4000
#define ZAKO_SIGNAL_MONKEY_IN_PLACE 3   // MonkeyAct_InPlace_8003DC9C, at a node with flag 0x10000
#define ZAKO_SIGNAL_MONKEY_RESTORE 4    // Monkeys_RestoreStates_80033318, at a node with flag 0x400

// Zako.drops, from the code: Zako_DropItems_8005218C drops nothing for 0x63; Zako_InitSlot's default. Other values are
// rows of D_800AF3E0_zakoDropTables and stay numbers.
#define ZAKO_DROPS_NONE 0x63

#endif
