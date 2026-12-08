#ifndef ROOMOBJ_H
#define ROOMOBJ_H

// The room's mechanism data, pointed to by the Game block (include/game.h) and set
// by Room_Enter_80031B80 from the room file.

// A room object: one collision box (lift, door, platform, switch, camera area...)
// in D_800EC410_game.roomObjs[roomObjCount], 0x38 bytes each (Collision_PushOut_800734B0 steps
// `i * 56`, several stage overlays `idx * 0x38`). RoomObjs_Update_80088B98 runs
// D_800B3404_roomObjHandlers[kind & 0xFF](obj, i) on each one every frame, and the collision
// queries (Collision_QuerySurface_80078CFC, Collision_FindObjUnder_80079328, Collision_PushOut_800734B0) test them by `shape`.
// Fields 0x0C, 0x1C, 0x22 and 0x2A-0x36 are per-kind scratch: each RoomObjKind* function reads them its own way.
typedef struct RoomObj {
    s16 x;                  // 0x00 position: the box spans x +- sizeX, z +- sizeZ,
    s16 y;                  // 0x02 y - sizeY .. y (Collision_FindObjUnder_80079328)
    s16 z;                  // 0x04
    s16 sizeX;              // 0x06 half-width (radius for round shapes)
    s16 sizeY;              // 0x08 height
    s16 sizeZ;              // 0x0A half-depth
    s16 phase;              // 0x0C per kind (RoomObj_ResetToBase zeroes it):
                            //   2: frame within the current path segment, counts 0 .. node.unkC*2, then back to 0
                            //   3-5: orbit phase in frames, wraps mod unk1C (RoomObjs_Init converts the file value: phase * unk1C / 180)
                            //   6: frame offset added to (kind bits 12-15 set: taken from) the player's angle; +1 while the rider move is 0, else 1; same Init conversion
                            //   8/12/14: start step, copied to unk32 by RoomObjs_Init
                            //   13 (bns.09C000): copied to unk32 by SpecterLand_RideInit_8013FC00
                            //   bns/062800 spin mechanisms redo the Init conversion as phase * 2 / 360
    s16 model;              // 0x0E index into D_800B4E24_roomModels (RoomModel), -1 = none
    u16 shape;              // 0x10 collision shape: bits 12-15 pick the D_800B21E8_objShapeFns test, low byte the sub-shape
    u16 kind;               // 0x12 low byte indexes D_800B3404_roomObjHandlers: 0 fall, 1 push block, 2 path lerp, 3-5 orbit, 6 turntable, 7/11 none, 8/12/14 path step, 9 area box (pushes by unk2A..2E*unk1C and feeds Room_AreaAt), 10 externally moved, 13 stage-overlay handler (0x8013FE4C, an overlay-slot address overlays share; in bns.09C000 it is SpecterLand_RideUpdate_8013FE4C, the Specter Land ride; other users unverified); bits 8-11 motion axis/mode, bits 12-15 direction
    u16 colFlags;           // 0x14 collision flags, COLFLAG_*
    u16 surface;            // 0x16 surface code the collision query returns (Collision_QuerySurface_80078CFC); RoomObj_SurfaceSoundId_8005BBB8 maps it to a sound
    u16 flags;                  // 0x18 low nibble mode (1 = links only, 2 = running, 3 = off), bit 8 link latch, bit 15 collision off (skipped by the collision/floor queries, areaMask 0 at room start; doors set it while they move, hidden boxes keep it)
    s16 radius;             // 0x1A orbit radius (kinds 3-5, RoomObjKind03_Orbit_800896D0); no other user found
    s16 unk1C;              // 0x1C per kind:
                            //   0: fall speed, +8 per frame, 0 on landing; the 'M'/'T'/'S' links set it to 0x20
                            //   1: fall speed, +0x10 per frame, 0 on landing, 0x20 while pushed
                            //   3-5: orbit period in frames (RoomObjs_Init doubles the file value)
                            //   6: turn period in frames (same Init conversion)
                            //   9: push multiplier: the move is (unk2A, unk2C, unk2E) * unk1C; Room_AreaAt_80079858 copies it out
                            //   'Z' link (any kind, mode 2): a pulsing speed, on/off timed, ramped up and down for sub-kind 0x300 (0x300 is also the sub-kind kind 9 adds to the move vector)
                            //   mechanisms: TiltPanel_Update looping-SE handle (-1 = none), bns/03E000 Fan push strength, bns/062800 SpinRamp/SpinStart/SpinOnFlag set 2, bns/04B800 HitBreak adds 1
    s16 contact;            // 0x1E -1 each frame (Collision_Update_800724DC), else the query code of what touched it (Collision_QuerySurface_80078CFC)
    u16 areaMask;           // 0x20 OR of the area bits under the footprint corners (RoomObj_AreaMask_80088ACC)
    s16 unk22;              // 0x22 per kind:
                            //   2: target path node (index into Game.pathNodes), <0 = stopped
                            //   3-5: the room object the orbit circles, <0 = circles its own position
                            //   8/12/14: current path node, advanced to node.unkE every frame, <0 = stopped
                            //   13 (bns.09C000): current path node of the ride (SpecterLand_RideUpdate / RideStep)
    s16 baseX;              // 0x24 reference position: the rest position mechanisms move relative to and RoomObj_ResetToBase restores; kind 2 the current segment's start, kind 10 last frame's position, kind 14 moved with the object (&baseX to Player_SetSegment in playerMode 6)
    s16 baseY;              // 0x26
    s16 baseZ;              // 0x28
    s16 unk2A;              // 0x2A x/y/z triple with unk2C/unk2E, per kind:
                            //   2, 3-5 with shape 0x3000: spin period per axis in frames, sign = direction; only the first non-zero of 2C, 2A, 2E is used (RoomObj_StepSpin / SpinModel / RotateRiderPos); RoomObjs_Init doubles them for kinds 2 and 3 only
                            //   9: push direction, times unk1C; Room_AreaAt_80079858 copies it out times 0x1000
                            //   10: facing copied to the player's dir.vx/vy/vz while he stands on it (if any is non-zero)
                            //   12/14 with model type 3: per-axis divisor in the model scale (node.unk6/8/A << 12) / unk2A/2C/2E
                            //   Zako_PlaceRoomObjAtRidePoint_80051760 writes (cos, 0, sin) here and moves x/y/z itself
                            //   mechanisms: bns/062800 SpinRamp/SpinStart/SpinOnFlag/SlidePair, bns/082800 SpinEase, bns/04B800 Room1DSpinBar rewrite the spin periods
    s16 unk2C;              // 0x2C
    s16 unk2E;              // 0x2E
    s16 link;               // 0x30 first node in D_800EC410_game.links (RoomObj_RunLinks_8008B8D8), -1 = none
    s16 unk32;              // 0x32 per kind (RoomObj_ResetToBase zeroes it):
                            //   0: shake frames; while >0 it counts down and moves y +-32 alternately; set by the links ('M' node.unk4, 'S' node.unk6, 'T' 0)
                            //   1: Collision_PushOut stores the touching mover's node (shape+0x28, Collision_PushOut_800734B0 in collision.c), Collision_GatherNearby sets -1; the block follows the player only while >= 0
                            //   2, 8/12/14: path step counter, +1 per frame, 0 at a node with unkC <= 0; 8/12/14 start at phase (RoomObjs_Init); the 'M'/'T' links stop kinds 2/8/12 (not 14) when it is 0
                            //   5: second orbit phase, wraps mod unk34 (RoomObjs_Init: phase / 5); applied (to y only) only for axis 0x100 (kind bits 8-11), else stepped but unused
                            //   13 (bns.09C000): ride node counter, compared with marker values by the ride mechanisms
                            //   'Z' link (any kind): frames in the current on/off phase
                            //   mechanisms: sizeX backup (GrowBox_Init, TiltPanel_Init, BNS grow/sink/tilt inits); others compare it with step values
    s16 unk34;              // 0x34 per kind:
                            //   0: set to 1 when triggered (by the links, with the shake countdown), cleared on landing; 'M' puts a mode-2 object the player stands on back to mode 1 when it is 0
                            //   1: last frame's x move (push or slide); the block keeps sliding by it when not pushed and the ground ahead is lower
                            //   5: second orbit period (RoomObjs_Init: unk1C / 5)
                            //   13 (bns.09C000): zeroed by SpecterLand_RideInit_8013FC00; read by SpecterLand_RideCamFollow_8013D000 through the &unk32 pointer SpecterLand_RideGetNode returns
                            //   'Z' link (any kind): 0 = off phase, 1 = on phase
                            //   mechanisms: sizeY backup
    s16 unk36;              // 0x36 per kind:
                            //   1: last frame's z move (push or slide)
                            //   2, 3-5 with shape 0x3000: spin phase in frames, wraps mod the active unk2A/2C/2E (RoomObj_StepSpin); RoomObjs_Init zeroes it for kinds 2 and 3
                            //   13 (bns.09C000): ride mode: 0 ride, 1 falling (RideFall; ends in Game_Transition 0xA, the death exit reason 10 that costs a life), 2 fall step, 3 stopped, 4 runs without carrying the player (RideRunEmpty); SpecterLand_RideInit zeroes it
                            //   mechanisms: sizeZ backup; bns/062800 SpinRamp/SpinStart/SpinOnFlag (and SpinRamp's init) set it to 0
} RoomObj;

// RoomObj.colFlags, from the code; the ground nodes' and the heightmap cells' words have the same layout, and the
// ground query copies the word of the floor found into the ground hit record (scratchpad 0x1F8003F0). The low nibble is
// bit 0 and a surface field ((colFlags >> 1) & 7), read together by every reader of the hit record. PIT (bit 0, surface
// 0): Player_Update_800607E0 starts PLAYER_STATE_PIT_FALL with Player_Damage_8005E720(5), Spike's notInPit reads 0, a
// ridden tank's hp goes to 0 and the RC car is removed. SLIDE (bit 0 clear, surface 7): Player_Update starts a slide
// (surfaces 6 and 7 do) and the slide-jump test reads the grip table's entry 7; the other readers take nothing from it.
// SHAPE_FILTER is the flag Collision_QuerySurface_80078CFC and Ground_RoomObjHeight_8004DF58 pass to
// Collision_ShapeFilter_80079A88: with GAME_QUERY_NORMAL a shape of kind 1 / 5-8 or cylinder sub-type 0x36 / 0x4E-0x51
// counts only with it, in GAME_QUERY_PAIRED such shapes only with it and the others only without it, and
// GAME_QUERY_PROBE ignores it. NO_NET_TARGET_ATTACK: Collision_QuerySurface_80078CFC (its only reader, for ground nodes
// and room objects alike) skips a shape with it when the query code's high half is 2, which only
// Collision_UpdateAttack_800780E8 passes: for an attack shape of type 7 whose owner's node is COLLISION_NET_TARGET.
// 0x4000 (the ledge grab returns) and the other surface values stay numbers: bit 0 with surfaces 1-3 is a hurt in the
// player's reader but a removal in the RC car's.
#define COLFLAG_PIT 0x1
#define COLFLAG_SLIDE 0xE
#define COLFLAG_NO_NET_TARGET_ATTACK 0x2000
#define COLFLAG_SHAPE_FILTER 0x8000

// A path node, D_800EC410_game.pathNodes[i] (a room-file section, set by Room_Enter_80031B80): the points room objects
// with a path kind move along (RoomObjKind08_PathStep_80089E4C / RoomObjKind02_PathLerp_800893A4 in src/game/rooms/room_obj.c).
typedef struct PathNode {
    s16 x;                  // 0x00 node position x
    s16 y;                  // 0x02 node position y
    s16 z;                  // 0x04 node position z
    s16 unk6;               // 0x06
    s16 unk8;               // 0x08
    s16 unkA;               // 0x0A
    s16 duration;           // 0x0C segment length in units of 2 frames: kind 2 lerps toward this node over duration * 2 frames; a node reached with duration <= 0 is passed at once (base set to it, target = its next)
    s16 next;               // 0x0E index of the next path node
} PathNode;

// A link node, D_800EC410_game.links[i] (a room-file section, set by Room_Enter_80031B80), chained by next.
typedef struct LinkNode {
    s16 type;               // 0x00 link node type: 3 = trigger letter (RoomObj_LinkTrigger), 5 = path switch
    s16 letter;             // 0x02 letter code: RoomObj_LinkTrigger_8008BA60 switches on 'A' (no-op), 'M', 'T', 'C', 'S', 'Z'; type 5 tests 'P' (0x50)
    s16 unk4;               // 0x04
    s16 unk6;               // 0x06
    u16 unk8;               // 0x08
    u16 unkA;               // 0x0A
    s16 unkC;               // 0x0C file data: no code reads it, in retail or the prototype
    s16 next;               // 0x0E index of the next link node, < 0 = end of chain
} LinkNode;

// A mechanism entry: D_800EC410_game.mechanisms, 0x18 bytes each (Mechanism_SaveState_8005B150 copies
// one as a 12-halfword struct). The entries come in groups (MechanismGroup); group i
// belongs to handler i of the room's table D_800AF948_mechanismTables[room], and Mechanisms_StartRoom_8005B558
// (room start) / Mechanisms_UpdateRoom_8005B6AC (each non-exit frame of Game_InGame) call that handler with each entry of
// the group. So the mechanism handlers in main and in the stage overlays take a
// Mechanism *. Mechanism_Trigger_8008FD10(idx, from) triggers entry idx. Fields 0x06-0x16 are per type.
typedef struct Mechanism {
    s16 type;               // 0x00 mechanism type (the switch in Mechanism_Trigger_8008FD10)
    s16 state;                  // 0x02 state machine value, 0-5 in the shared code (Mechanism_Signal / Mechanism_Trigger advance it); Mechanism_GetState returns it and Mechanism_SaveState derives the saved value from it
    s16 roomObj;            // 0x04 index into D_800EC410_game.roomObjs
    s16 unk6;                   // 0x06 the handler's running counter (a timer or a motion offset), zeroed on state changes (~70 sites); Mechanism_Signal cmd 2 loads it from unkA, cmd 14 zeroes it
    s16 unk8;                   // 0x08 per type: a direction 0-7 (doors, ReflectWall), a sub-type (type 2), or a loaded save value (type 0x22 = save flag unk12, type 0x32 = progress byte unkA)
    s16 unkA;                   // 0x0A per type: a threshold (CaughtTrigger, CamOnCount), the timer reload for Mechanism_Signal cmd 2, a save progress index (type 0x32); Mechanism_SaveState keeps the saved state here for most stateful types
    s16 unkC;                   // 0x0C per type: usually the entry this one triggers (Mechanism_Signal cmd 1, types 5/27, TouchSwitch, FloorSwitch, CaughtTrigger), elsewhere a count
    s16 unkE;                   // 0x0E per type: a trigger target or chained entry (Mechanism_EnableChain), the door trigger area (with unk10), set by Mechanism_Signal cmd 6
    s16 unk10;                  // 0x10 per type: a trigger target or chained entry, the door trigger area (with unkE), a mesh index (TouchSwitch), set by Mechanism_Signal cmd 5
    s16 unk12;                  // 0x12 per type: a chained entry (Mechanism_EnableChain), a save flag index (type 0x22)
    s16 unk14;                  // 0x14 per type; Mechanism_SaveState keeps the saved state here for types 10, 39, 41, 42, 45-48
    s16 unk16;              // 0x16 per-type slot (was `count`): the count other entries read (CountDisplay, TriggerOnCount and
                            //      CountMove thresholds, CountRise weights), but also a looped-SE handle, a z position, an entry
                            //      index or, in per-type views, a tilt angle / x step. Values seen in game by handler: 2..20 (CaughtTrigger),
                            //      20..70 step 5 (PathMover), -1, -40, 64, 0xAB34
} Mechanism;

// A Mechanism (above) with its per-type slots 0x08-0x16 as one array: the handlers that index those slots with a
// variable (a list of spawn entries, models or meshes) read their entry through this; the slots are Mechanism's
// unk8 .. unk16.
typedef struct MechanismList {
    s16 type;               // 0x00 Mechanism.type
    s16 state;              // 0x02 Mechanism.state
    s16 roomObj;            // 0x04 Mechanism.roomObj
    s16 unk6;               // 0x06 Mechanism.unk6
    s16 list[8];            // 0x08 Mechanism.unk8 .. unk16, indexed
} MechanismList;

// D_800EC410_game.mechanismGroups[mechanismGroupCount]: 8 bytes each (Mechanisms_SaveRoomStates_8005AE18, Mechanisms_LoadSaveProgress_8005B338, Mechanisms_StartRoom_8005B558).
typedef struct MechanismGroup {
    s16 count;              // 0x00 entries in the group
    s16 unk2;               // 0x02 cleared by Mechanisms_StartRoom_8005B558
    s16 first;              // 0x04 index of the first entry in mechanisms
    s16 unk6;               // 0x06 file data: no code reads it, in retail or the prototype
} MechanismGroup;

// One handler of a room's mechanism table (D_800AF948_mechanismTables[room], ends at init = 0): the main EXE's own table
// in mechanism_save.c, the stage overlays' at the end of their files.
typedef struct MechanismHandler {
    s32 (*init)(Mechanism *);           // run at room start for each entry of the group
    s32 (*update)(Mechanism *);         // run every frame for each entry of the group
    MechanismGroup *grp;                // the group, set at room start (0 = run once with no entry)
} MechanismHandler;

// A message object's model (0x70 bytes): the object header shared with the player and the RC Car
// (include/rccar.h). MessageObjs.models[0] = D_800BBD14_messageModel (room section 16, types 0/1),
// models[1] = D_800BBD84_messageModel2 (room section 17, type 2).
typedef struct MessageObjModel {
#ifdef APE_NATIVE
    void *model;                // 0x00  (SkinnedModel.model)
    void *colours;              // (SkinnedModel.colours)
    void *prims;                // (SkinnedModel.prims)
    void *bones;                // (SkinnedModel.bones)
    void *verts;                // (SkinnedModel.verts)
    MATRIX *boneMats;           // (SkinnedModel.boneMats)
    uintptr_t animData;         // (SkinnedModel.anim)
#else
    s32 model;              // 0x00 model header
    u8 pad04[0x10];         // 0x04 same bytes as the model slots SkinnedModel.bones/colours/prims/verts
                            //      (Model_Bind_80015AE0, Model_DrawWithClut_80017DB4 get this object as its model)
    MATRIX *boneMats;           // 0x14 per-bone matrices (Matrix_FromDirXZ_80014824 writes the facing into it)
    s32 animData;           // 0x18 animation data (MessageObj_BindModel_8007169C)
#endif
    u8 pad1C[8];            // 0x1C the shared object layout's SkinnedModel slot (rootTrans); no access in retail or the
                            //      prototype
    s32 posX;               // 0x24 position (Shadow_Draw_8001F624 takes &posX)
    s32 posY;               // 0x28
    s32 posZ;               // 0x2C
    u8 pad30[0x2C];         // 0x30 the shared object layout's CollisionShape slots (moveX .. floorObj); no access in
                            //      retail or the prototype
    s16 animFrame;          // 0x5C
    u8 pad5E[0x12];         // 0x5E the shared object layout's SkinnedModel slot (animId); no access in retail or the
                            //      prototype
} MessageObjModel;

// MessageObjEntry.type 2: MessageObj_Activate_80071814 drops three item-1 pickups (cookies, Item_Collect_80078A78
// -> Player_AddCookies) and can be hit again after a 90-frame cooldown. The game's help text calls it a
// "cookie jar" to hit "as many times as you need" (PAL .bin 0x2C2E76 / 0x2C2E86). Types 0/1 open a message.
#define MSGOBJ_COOKIE_JAR 2

// One message object (0x18 bytes), added by MessageObj_Add_8007174C for the mechanism MessageObj_Init_80091140.
typedef struct MessageObjEntry {
    s16 type;               // 0x00 0/1 message (1 is drawn with flag 0x40), 2 cookie jar (MSGOBJ_COOKIE_JAR: drops three cookies)
    s16 angle;              // 0x02 facing
    SVECTOR pos;            // 0x04 position; pos.pad is the type-2 drop cooldown (90 frames, counted down by MessageObj_DrawAll_80071A58)
    SVECTOR dir;                // 0x0C facing direction (sin(angle), 0, cos(angle)): a unit vector, length 0x1000, in all 74 message objects of the room library (seen in game)
    u16 timer;              // 0x14 animation frame
    u16 state;              // 0x16 MSGOBJ_STATE_* (MessageObj_Activate_80071814 sets ACTIVATED)
} MessageObjEntry;

// MessageObjEntry.state of a message (type 0) and of the cookie jar (type 2): from the code
// MessageObj_Activate_80071814 sets 1 on both paths and MessageObj_DrawAll_80071A58 sets 0 again when the activation's
// animation ends. The message: seen in Fossil Field room 0x01 when Spike ran up to one with the left stick held up
// (PLAYER_STATE_RUN, no fall), cookies held at 5 by hand. The cookie jar: seen in Jungle River room 0x09 in two
// records, the Stun Club put in Spike's hand by a RAM write, Spike placed 250 from the jar in x and turned toward it by
// hand for two swings (each hit), cookies not held (they read 5 throughout), the camera held on the jar by hand in the
// second record; never hurt, no fall.
#define MSGOBJ_STATE_IDLE 0             // message: its animation looping over 29 frames: a white box with a red top
                                        // above a blue base (seen in game); back after the activation's 120 VSyncs
                                        // (seen in RAM). Cookie jar: its 58-frame loop (seen in RAM), a red and grey
                                        // upright shape (seen in game); back after each activation (seen in RAM)
#define MSGOBJ_STATE_ACTIVATED 1        // message: from the last row of Spike's run (511 from it in x/z), 120 VSyncs
                                        // (animation frames 29 to 88), then MSGOBJ_STATE_IDLE: the box showed a tall
                                        // narrow shape, then the box shape again (seen in game); the game's freeze
                                        // flags read 14 from the same row. Cookie jar: from the row after its
                                        // contact rows, 59 and 59 VSyncs in the first record, 63 and 65 in the second
                                        // (animation frames 58 to 87), then MSGOBJ_STATE_IDLE: a white-blue flash at
                                        // the jar, then round brown shapes round it (seen in game); from the code
                                        // three cookies drop

// D_800BBD10_messageObjs: the message objects of the room (0x14C bytes; D_800BBE60_collisionNodes
// follows at +0x150). MessageObj_ClearAll_80071600 empties it on Room_Enter, MessageObj_DrawAll_80071A58
// animates and draws it every frame. Aliases kept as they are: D_800BBD14_messageModel = models[0],
// D_800BBD84_messageModel2 = models[1], D_800BBDF4_messageEntries = entries, D_800BBE59_messageReadState = readState.
typedef struct MessageObjs {
    s32 count;              // 0x000 entries in use (max 4, else exit(1))
    MessageObjModel models[2]; // 0x004
    MessageObjEntry entries[4]; // 0x0E4
    s32 text;               // 0x144 0x800-byte text buffer (Mem_Smalloc_8008C17C), freed by MessageObj_FreeText_80071614
    u8 unk148;              // 0x148 no store by name; MessageObj_DrawAll_80071A58's word test ((word & 0xFFFF00) == 0x10100) masks this byte out
    u8 readState;           // 0x149 MSGOBJ_READ_* (MessageObj_IsReadDone_8007165C)
    u8 textLoaded;          // 0x14A the CD read's done flag (Cd_Queue_80012360's last argument in MessageObj_Activate_80071814)
    u8 unk14B;              // 0x14B read only inside MessageObj_DrawAll_80071A58's word test ((word & 0xFFFF00) ==
                            //      0x10100), which masks it out
} MessageObjs;

// MessageObjs.readState, from the same run (MSGOBJ_STATE_ above). The window stayed open to the run's end (360
// VSyncs); Cross pressed at VSyncs 200 and 280, and the last shot shows a later page of text.
#define MSGOBJ_READ_IDLE 0              // no message (seen in RAM before the activation); from the code set back when
                                        // the window closes (not reached)
#define MSGOBJ_READ_LOADING 1           // from the activation's row, 6 VSyncs: no window yet (seen in game); from the
                                        // code its text is being read from the disc
#define MSGOBJ_READ_SHOWN 2             // to the end: a window opened at the left, then a tip about the Stun Club in it
                                        // (seen in game)

// defined elsewhere; declared here for the prototypes below
struct HazardArea;
struct HazardBoxMech;
struct HazardSphereMech;
struct ModelSection;

extern void Obj_PlaySE_80055424(void *object, s32 se);

// src/game/mechanisms/bouncer.c
extern s32 Bouncer_Init_800939FC(Mechanism *e);
extern s32 Bouncer_Update_80093A6C(Mechanism *e);
extern s32 PushBox_Init_80093820(Mechanism *o);
extern s32 PushBox_Update_80093868(Mechanism *o);
extern s32 ReflectWall_Init_80093F54(Mechanism *e);
extern s32 ReflectWall_Update_80093FE4(Mechanism *ent);

// src/game/mechanisms/mechanism.c
extern s32 MessageObj_Init_80091140(Mechanism *e);
extern s32 MessageObj_Update_80091258(Mechanism *e);
extern s32 Mechanism_FallToGround_80091678(RoomObj *obj, Mechanism *entry);
extern s32 Mechanism_HazardBox_80091E04(s16 dirMode, struct HazardArea *box, s16 radius);
extern s32 TiltPanel_UpdateBox_80092404(Mechanism *a, RoomObj *t);
#ifndef DECLARES_Math_PointToLineXZ_800934D8
extern s32 Math_PointToLineXZ_800934D8(Vec2s *a, Vec2s *b, s16 ang, s32 *out);
#endif
extern s32 RoomModel_RotateByDir_80091CE4(s16 dir, s16 idx, s16 angle);
extern int Mechanism_EmptyInit_80090F90(void);
extern int Mechanism_EmptyUpdate_80090F98(void);
extern int Mechanism_EmptyUpdate_800917DC(void);
extern int Pendulum_Init_80092B48(Mechanism *task);
extern s32 Breakable_Init_80091438(Mechanism *e);
extern s32 Breakable_Update_800914CC(MechanismList *e);
extern s32 CamOnCount_Init_80093030(Mechanism *e);
extern s32 CamOnCount_Update_8009309C(Mechanism *e);
extern s32 CamOnTrigger_Init_80093184(Mechanism *e);
extern s32 CamOnTrigger_Update_800931F0(Mechanism *e);
extern s32 CountDisplay_Update_80092F54(Mechanism *self);
extern s32 GrowBox_Init_80091950(Mechanism *e);
extern s32 GrowBox_Update_800919DC(Mechanism *e);
extern s32 HazardBox_Update_80091DD8(struct HazardBoxMech *e);
extern s32 HazardSphere_Update_800936D0(struct HazardSphereMech *t);
extern s32 Mechanism_DefaultInit_80090FA0(void *entry);
extern s32 Mechanism_HideIfUnk8ZeroInit_80091768(Mechanism *e);
extern s32 Mechanism_MoveStepsInit_800917E4(Mechanism *e);
extern s32 Mechanism_MoveStepsUpdate_8009184C(Mechanism *e);
extern s32 Mechanism_VehiclePlaceInit_80090FEC(Mechanism *e);
extern s32 Mechanism_VehiclePlaceUpdate_80091060(Mechanism *e);
extern s32 Pendulum_Update_80092BEC(Mechanism *p);
extern s32 TiltPanel_Init_80092090(Mechanism *panel);
extern s32 TiltPanel_Update_8009218C(Mechanism *panel);

// src/game/mechanisms/mechanism_save.c
#ifndef DECLARES_Mechanism_GetInfo_8005B7DC
extern s32 Mechanism_GetInfo_8005B7DC(s16 idx, Mechanism *out);
#endif
// Mechanism_Signal_8005B8A0's `cmd`: one effect per name, from the switch (mechanism_save.c) and the senders. Seen in
// game when called directly: cmd 1 ran Mechanism_Trigger_8008FD10 with state 0 -> 1; on type 0x2B it set state 4 -> 5
// and played SE 0xB0 (Sound_PlaySEAt_80087AF8) with no Mechanism_Trigger_8008FD10 call; cmd 2 called
// Camera_Shake_80048A20 and Zako_TriggerGenerator_80052D0C.
// Commands 0 (an empty case) and 10 (no case) have no effect; 3, 13, 15 and 14 stay numbers: 3 is the same case as 4,
// and 12/13/15 are one case too (state 4 -> 5) with one sender each (13 seen sent every 2 VSyncs by the Type71 handler
// in room 0x1B). 12 is named from its one sender, seen in game (below).
#define MECHANISM_SIGNAL_TRIGGER 1      // state 0 -> 1, trigger entry unkC, collision off, SE 0x75, bind mesh unk10 (type 0x2B: state 4 -> 5); sent by Monkey_EnterNode_80040DB0 at a node with flag 0x20000
#define MECHANISM_SIGNAL_SHAKE 2        // state 0 -> 1, timer unk6 = unkA, Camera_Shake_80048A20, Zako_TriggerGenerator_80052D0C; sent by Monkey_EnterNode_80040DB0 at a node with flag 0x40000
#define MECHANISM_SIGNAL_ADVANCE 4      // state 4 -> 5 or 1 -> 2; sent when the type 0x20 segments are all gone (dark_ruins)
#define MECHANISM_SIGNAL_SET_UNK10 5    // Mechanism.unk10 = 1; sent by ZakoAI_Type1E_SignalDefeat_80140F5C
#define MECHANISM_SIGNAL_SET_UNKE 6     // Mechanism.unkE = 1; sent by ZakoAI_Type39_SignalFightEnd_8013E7A0
#define MECHANISM_SIGNAL_EVENT_CAM 7    // state = 1, event camera 0 and the game frozen; sent with MECHANISM_SIGNAL_ADVANCE (dark_ruins)
#define MECHANISM_SIGNAL_SET_STATE_1 8  // state = 1; sent by ZakoAI_Type3C_SignalDefeat_8013E134
#define MECHANISM_SIGNAL_SET_STATE 9    // state = arg + 1; sent for each floor section by the room 0x56 boss
#define MECHANISM_SIGNAL_START 11       // state 0 -> 1; sent by ZakoAI_Type56_SignalDefeated_8013E864
// 12: seen in game sent once, by the Dexter's Island column (room 0x1C, ZakoAI_Type2C_70_Update_8013F2CC) in
// ZAKO_T2C_70_STATE_RISE_AWAY, after Stun Club hits took its life 12 -> 8 -> 4 -> 0; the entry it named (a
// Mechanism_RiseUpdate_80142164 entry, type 39) then went 4 -> 5, its unk6 rising by 32 every second VSync to 1728,
// then 1.
#define MECHANISM_SIGNAL_COLUMN_GONE 12 // state 4 -> 5 (the case shared with 13 and 15, from the code); sent by the column
                                        // as it rises away, with Zako_Kill_80051EB8 once it is more than 3,120 above its
                                        // home (from the code)

// Mechanism.state per handler (seen in game unless marked from the code). Values of other handlers stay numbers.
// FloorSwitch_Init_80090684 / FloorSwitch_Update_80090740 (main EXE), seen with Spike placed on the switches.
#define FLOORSWITCH_UP 0                // at load, and again after Spike leaves it (3 VSyncs later, one sample)
#define FLOORSWITCH_PRESSED 1           // while Spike stands on it; the code triggers entry unkC and swaps the mesh on each
                                        // change
// Mechanism_FallingFloorUpdate_80140D4C (Dark Ruins, bns.03E000), seen with Spike placed on the floors, cookies held
// at 5, no input. A floor with unk10 1 (the kind that sinks into water, from the code) goes through the same values:
// 1 while he stands on it, 2 as it sinks, then 3 held at y -512 with its room object flags 0x1 (no collision-off, from
// the code) and Spike in the water. From the code it also starts when a monkey stands on it. Monkey Hot Springs'
// falling floor is other code (ROOM21FALLINGFLOOR_* below).
#define FALLINGFLOOR_WAIT 0             // at load; from the code again once Spike is farther than its unkE
#define FALLINGFLOOR_STOOD_ON 1         // Spike on it (its unk8 + 1 game updates, from the code)
#define FALLINGFLOOR_FALL 2             // falling (y grows downward)
#define FALLINGFLOOR_GONE 3             // collision off (flags 0x8001), y back to its base
// Mechanism_Room21FallingFloorUpdate_80140730 (Monkey Hot Springs room 0x21, the ice bridge, bns.056000), seen with
// Spike placed on the floors, cookies held at 5, no input. Other code than Dark Ruins' FallingFloor: from the code it
// starts on Spike only, has no sinking kind and plays SE 0xB1 as it starts to fall.
#define ROOM21FALLINGFLOOR_WAIT 0       // at load, and again once Spike was farther than its unkE (the code's re-arm
                                        // distance)
#define ROOM21FALLINGFLOOR_STOOD_ON 1   // Spike on it (its unk8 + 1 game updates, from the code)
#define ROOM21FALLINGFLOOR_FALL 2       // falling (y grows downward; a gap in the ice bridge and a block below it on
                                        // screen)
#define ROOM21FALLINGFLOOR_GONE 3       // collision off (from the code), y back to its base
// The type-1 entries (the ones that move when an actor is in their unkE/unk10 area, from the code) of three door
// pairs, SwingDoor_Init_8008E6A0 / _Update_8008E9EC, RiseOnActor_Init_8008F040 / _Update_8008F19C and
// SlideDoor_Init_8008F800 / _Update_8008F9B4 (main EXE; all three use the same numbers, from the code), seen with Spike
// placed inside the area and then outside it: unk6 is how far a SlideDoor has slid (0 -> 512 -> 0) and a SwingDoor's
// swing angle (0 -> 1056 -> 0) (from the code); a RiseOnActor's room object rises 512 and back (y grows downward). A
// SwingDoor's room objects read flags 0x8001 while moving and 0x1 otherwise. From the code, a type-101 entry also
// passes through 5 and 2 when Mechanism_Trigger_8008FD10 moves it (5 toward its moved end, 2 back), so the shared case
// labels keep these meanings; one was seen doing so (below). ZTrigger, StepPathLift, CountUnlock and PassCapture write
// the same 5 and 2 straight into their type-101 targets (from the code; the targets from the rooms' load printouts).
#define DOOR_MOVED 0                    // held at the moved end while Spike stays in the area
#define DOOR_RETURNING 2                // from Spike leaving the area, back to the start
#define DOOR_AT_REST 3                  // at load, until Spike is in the area, and again once back at the start
#define DOOR_MOVING 5                   // from Spike entering the area: unk6 0 -> 512 (y -3584 -> -4096) and 0 -> 1024
                                        // (1056 by the time it reads 0)
// The other types' resting states, seen on a type-101 RiseOnActor entry whose unkC-linked floor switch Spike stood on
// and then left: 4 at load; 5 from the moment the switch read 1, its room object rising (y -2048 -> -3072) and unk6
// 0 -> 1024; 1 at the top; 2 from the moment the switch read 0 again, back down; then 4. From the code
// Mechanism_Trigger_8008FD10 (a switch or other entry naming it) moves them on, and so can Mechanism_Signal_8005B8A0's
// commands 3 / 4 (4 -> 5, 1 -> 2) and 12 / 13 / 15 (4 -> 5); only the switch was seen doing so.
#define DOOR_WAIT_AT_REST 4             // at the start position until triggered (a doorway shut by a stone door on screen)
#define DOOR_WAIT_MOVED 1               // at the moved end until triggered again (an open doorway on screen, and a stone
                                        // door part way down it in DOOR_RETURNING)
// Bouncer_Update_80093A6C's Mechanism.state, seen with Spike placed on entries with unkC 0 / unk12 1 and with unkC 1 /
// unk12 0. No saved scene has an entry with unkC and unk12 both 0 or less; BOUNCER_SIDE_BUMP was seen on room 0x32's
// entry 0 (unkC 0) with its unk12 written 0 by hand at load.
#define BOUNCER_IDLE 0                  // at load; between bounces for 2 VSyncs each time
#define BOUNCER_LANDED 1                // unkC 0: from two VSyncs after Spike's floor became its room object, about 104
                                        // VSyncs per bounce, Spike rising about 1,050 each time (y grows downward)
#define BOUNCER_TOUCHED 3               // unkC 1: from two VSyncs after Spike's floor became its room object, 128 VSyncs
                                        // each: he was thrown up (player state 0x2C, about 765 up) and stood on it; also
                                        // with him on the ground beside it, no floor object: his player state read 6 and,
                                        // with no input, he was pushed about 900 along x and back (from the code
                                        // Player_SetPush_80066F4C)
#define BOUNCER_SIDE_BUMP 2             // unkC 0 or less and unk12 0 or less: Spike within its x/z reach and its height
                                        // band, not standing on it. From the code the model squashed in x and z (not y)
                                        // by unk8 * sin(unkA), unkA up 0x100 a game update, unk8 (0x300) halved at each
                                        // turn, until unk8 is below 0x80, then BOUNCER_IDLE; and Spike pushed away
                                        // (Player_SetPush_80066F4C). Seen in RAM with unk12 written 0 by hand at load
                                        // and Spike placed in the air beside it, 600 from its centre in x, four times
                                        // 250 VSyncs apart (no input, cookies held at 5): from 1 or 2 rows after the
                                        // placement showed, 103 and 104 VSyncs each, unk8 768 -> 384 -> 192 -> 96; each
                                        // time he was pushed (player state 0x06, 58 VSyncs, then 0x05 for 2) and fell
                                        // 1,100 to the floor: 1,702 in x and 64 in z from the placement (net; the 64
                                        // in z came on the row the bump began, before the push; not hurt)
// Mechanism_ProximityRiseUpdate_801423F8's Mechanism.state (Dexter's Island, bns.06B800), seen on room 0x1B entry 0
// (its room object at z 2048) with Spike placed in front of it (z 1700), before it (z -1000) and past it (z 3500).
// y grows downward; unk6 counts the rise, 64 each second VSync.
#define PROXIMITYRISE_WAIT 0            // lowered (y -2560), Spike not near
#define PROXIMITYRISE_RISING 1          // 34 VSyncs once Spike is near: y -2560 -> -3584, unk6 0 -> 1024
#define PROXIMITYRISE_RAISED 2          // raised (y -3584) while Spike stays near
#define PROXIMITYRISE_LOWERING 3        // about 34 VSyncs once Spike leaves: y -3584 -> -2560; then PROXIMITYRISE_WAIT, or
                                        // PROXIMITYRISE_PASSED when he is past it (from the code: whether his z is past
                                        // its room object's z)
#define PROXIMITYRISE_PASSED 4          // lowered (y -2560) with Spike past it
#define PROXIMITYRISE_RISING_AGAIN 5    // y -2560 -> -3584 as in PROXIMITYRISE_RISING, then PROXIMITYRISE_RAISED_FINAL.
                                        // What moved it from 4 was not seen. From the code this handler never sets 5;
                                        // Mechanism_Signal_8005B8A0's commands 12 / 13 / 15 move the entry they name from
                                        // 4 to 5, and the only call naming entry 0 in this overlay is type 0x71's
                                        // (13, 0, 0), each update in its ZAKO_T71_STATE_DEFEATED; that call was seen sent
                                        // every 2 VSyncs (from ZakoAI_Type71_Update_8013FFA8) in a separate run of
                                        // this room
#define PROXIMITYRISE_RAISED_FINAL 6    // raised (y -3584) with Spike past it; from the code nothing in the handler leaves
                                        // 6, and its init sets 6 when the entry's unkA is not 0
// Mechanism_RiseInit_80142088 / _Update_80142164 (Dexter's Island, bns.06B800), seen in room 0x1C (entry 2, room
// object 14) with Spike at his load position (no input), cookies held at 5 and the camera held by hand on it; its
// state written 5 by hand (in the game the type-0x2C column's signal when it is gone sets it, from the code). Seen in
// RAM only; y grows down.
#define RISE_RISEN 1                    // from the game update after it reached its height (2 VSyncs later) to the
                                        // record's end: its no-collision flag set on that row; from the code its model
                                        // hidden, and the init's state when unk14 is not RISE_DOWN
#define RISE_DOWN 4                     // at load (unk14 4), y -2560
#define RISE_RISING 5                   // 108 VSyncs from the write: y -2560 to -4288 (its height, 1,728), 32 per game
                                        // update; from the code SE 0xAD as it starts
// Mechanism_SinkRiseInit_80140864 / _Update_8014090C (Icicle Cave, bns.050800, room 0x20 entries 0-2) and
// Mechanism_SinkRiseInit_801405C4 / _Update_8014066C (The Great Wall, bns.05D800, room 0x28 entries 4-6), the same
// steps in both (from the code the updates differ in their SEs, 0xB4 / 0xB5 against 0xAE / 0xAF, and Icicle Cave's
// empty case 4): steps that rise out of a slope and sink back flush with it, on their own timers, nothing placed.
// sizeY is the room object's height (0 flush, 512 raised). From the code the init sets SINKRISE_SINKING, or
// SINKRISE_RISING when the entry's unk8 is not 0; Icicle Cave's case 4 does nothing and nothing in the overlay sets
// it.
#define SINKRISE_SINKING 0              // 10 VSyncs each time: sizeY 512 -> 0
#define SINKRISE_SUNK 1                 // flush with the slope, 181 or 182 VSyncs
#define SINKRISE_RISING 2               // 66 or 67 VSyncs: sizeY 0 -> 512
#define SINKRISE_RAISED 3               // a raised step, 92 VSyncs each time
// Mechanism_RideSinkInit_8013E704 / _Update_8013E774 (TV Tower, bns.082800, room 0x43 entry 1: the grated lift),
// seen with Spike placed on it, off it, and on the floor switch that rides on it (entry 9, its unk16). y grows
// downward. It stayed RIDESINK_IDLE with Spike on it while entry 18 (a SignalMover, from the load printout) read
// SIGNALMOVER_MOVE (the handler returns at once then, from the code); the switch's 1 is FLOORSWITCH_PRESSED.
#define RIDESINK_IDLE 0                 // at load, until first ridden
#define RIDESINK_SWITCH_RISE 1          // from two VSyncs after the switch read 1: rises 16 per game update back to its
                                        // top, and stays 1 there while the switch is down
#define RIDESINK_RIDDEN 2               // Spike on it: sinks 10 per game update, carrying him
#define RIDESINK_LEFT 3                 // Spike off it: unmoved, 60 or 61 VSyncs (its 30-update timer, from the code);
                                        // once cut short when the switch went down
#define RIDESINK_RISE 4                 // then rises 8 per game update back to its top, and stays 4 there
// Mechanism_SwingHitInit_80142054 / _Update_801420E8 (Specter Land, bns.09C000, room 0x4B entry 20, room model 57),
// seen with Spike placed within its range (from the code: within unk8 of the model in z, at x < -0x200) and then
// away. Seen only as the model's rotation matrix read from RAM; the screenshots do not show the model. From the code
// its two angles are the entry's unkE / unk10 (-73 and -107 degrees here).
#define SWINGHIT_REST 0                 // at its rest angle until Spike is in range; 2 VSyncs between swings while he
                                        // stayed there
#define SWINGHIT_SWING_OUT 1            // swings to its other angle, 31 to 33 VSyncs
#define SWINGHIT_HELD 2                 // held there, 61 or 62 VSyncs
#define SWINGHIT_SWING_BACK 3           // back to rest, 30 VSyncs each time
// Mechanism_ZoneCutsceneInit_80141F08 / _Update_80141F6C (Specter Land, bns.09C000, room 0x4B entry 19, its only
// placement) and Mechanism_CountCutsceneInit_80141D30 / _Update_80141D94 (room 0x4C entry 6, its only placement). In
// the saved scenes both start in 5 (their start state unk8). Seen in RAM with the state written 0 by hand at VSync 10,
// cookies held at 5, no input; for ZoneCutscene Spike placed at (-3757, -2009, 3648) at VSync 30 (inside its zone, from
// the code x >= -0xEFF, y < -0x5DC, z >= -0x13FF): his y went from -2003 on the placement's first row to -1710 (293
// down; y grows down) and stayed there, player state 0x24 from 9 VSyncs after the placement showed; 1,903 VSyncs after
// it his position read (-512, -1536, -2560) (the cutscene still in CUTSCENEREQ_PLAY), 0x24 for 2 more VSyncs, 0x25
// for 19, then state 0 (standing) for 1,832, then player states 0x80 to 0x83 with no input for the last 414 VSyncs,
// the player mode 10 (PLAYER_MODE_IDLE_ANIM, the idle animation) on the same VSyncs;
// CountCutscene's watched CaughtTrigger entry 4 read 3 (its threshold) at load, Spike left where the scene has him
// (player state 0 throughout). Never hurt in either. 0-3 wait (from the code).
#define ZONECUTSCENE_CUTSCENE 4         // from the row the placement showed, 1,934 VSyncs: cutscene 4 requested
                                        // (CUTSCENEREQ_PLAY 1,905 VSyncs, then CUTSCENEREQ_BARS_OUT 29), freeze flags
                                        // 0xE from its second row to its last
#define ZONECUTSCENE_DONE 5             // from the row the request cleared to the record's end (2,236 VSyncs)
#define COUNTCUTSCENE_CUTSCENE 4        // from the row after the write showed, 2,832 VSyncs: cutscene 5 requested
                                        // (CUTSCENEREQ_PLAY 2,801 VSyncs, then CUTSCENEREQ_BARS_OUT 30), freeze flags
                                        // 0xE from its second row to its second-last; from the code also hides entry
                                        // unk10's room object and model unkC (both already hidden at load here)
#define COUNTCUTSCENE_DONE 5            // from the row after the request cleared to the record's end (1,357 VSyncs);
                                        // from the code also turns every camera zone persistent
// Mechanism_SquashPairInit_8013E424 / _Update_8013E52C (Primitive Beach, bns.044800, room 0x14 entry 0: a
// sandcastle), seen with Stun Club swings at it from beside (the club put in Spike's hand by a RAM write, Spike placed
// beside it). Each hit's change came 2 or 3 VSyncs after its room object's contact first read 0x24. sizeY is its
// height.
#define SQUASHPAIR_WHOLE 0              // whole (sizeY 224) until a hit lands
#define SQUASHPAIR_SINK_HALF 1          // squashed to half height, 349 to 351 VSyncs (sizeY 224 -> 112); hits that
                                        // landed during it changed nothing (seen twice)
#define SQUASHPAIR_HALF 2               // half height until the next hit
#define SQUASHPAIR_SINK_FLAT 3          // squashed flat, 352 VSyncs (sizeY 112 -> 0); hits during it changed nothing
                                        // (seen twice)
#define SQUASHPAIR_FLAT 4               // a flat patch of sand, collision off (flags 0x8001); from the code the init
                                        // also sets it when the entry's unk14 is not 0
// MessageObj_Init_80091140 / MessageObj_Update_80091258 (main EXE: the letters that open a hint window), seen in
// Raining Lake (room 0x02) with Spike placed beside them, and a Stun Club swing (the club put in his hand by a RAM
// write). 3 (rooms 0x5C-0x62 only, from the code) seen in the Time Station room 0x5C (entry 22) with Spike placed
// 150 from its room object in x and 100 above the floor (no fall state), placed away (640 from it in x/z) and back,
// the Stun Club put in his hand by a RAM write and his facing written toward it by hand for one swing, START
// pressed twice to close the window; cookies held at 5 by hand.
#define MESSAGEOBJ_OPEN_ON_NEAR 0       // opens its hint window when Spike comes near (from the code within unkE in 3D,
                                        // 512 there), then MESSAGEOBJ_OPEN_ON_HIT
#define MESSAGEOBJ_OPEN_ON_HIT 1        // Spike standing near did not open it; a Stun Club swing at it did (from the
                                        // code the test is its room object's contact, which was not recorded). Two of
                                        // them read 1 at load (from the code, an entry whose unk8 is not 0)
#define MESSAGEOBJ_OFF 2                // in a time-attack run of it all four read 2 from load, collision off (flags
                                        // 0x8001); from the code the init sets it when the stage is timed
#define MESSAGEOBJ_OPENED_NEAR 3        // from the row after Spike's placement near it first showed (180 from it in
                                        // 3D; from the code within unkE, 512, and instead of MESSAGEOBJ_OPEN_ON_HIT in
                                        // rooms 0x5C-0x62) while he stayed near; its hint window opened on that row
                                        // (seen in game; from the code MESSAGEOBJ_OPEN_ON_NEAR's exit opens it),
                                        // freeze flags 14 while it was up; two rows after the club's hit on its object
                                        // first read (contact 36) the window opened again, still in this state; back
                                        // to MESSAGEOBJ_OPEN_ON_NEAR on the row after he was placed away first showed,
                                        // and here again when placed near. Never hurt
// Mechanism_FanInit_8013FC18 / _Update_8013FC64 (Dark Ruins, bns.03E000, room 0x0C entry 2), seen with Spike placed
// on its floor switch (entry 0); he was hurt there as FAN_FULL began (the cause not looked into) and moved off it, and
// the switch went up before he was placed away. Seen as the fan model's rotation matrix read from RAM; the
// screenshots do not show the fan clearly.
#define FAN_OFF 0                       // still
#define FAN_SPIN_UP 1                   // from the VSync the switch read 1: spins up, 60 VSyncs
#define FAN_FULL 2                      // full speed, 123 VSyncs (from the code its count restarts while a switch is
                                        // down; the switch was down for its first 6)
#define FAN_SPIN_DOWN 3                 // spins down, 62 VSyncs, then FAN_OFF
// Mechanism_GeyserInit_80140968 / _Update_801409B0 (Monkey Hot Springs, bns.056000, room 0x21 entries 17-23: the
// geysers; no room object, the base point is unk8 / unkA / unkC from the code), on their own timers; Spike was
// placed on one.
#define GEYSER_IDLE 0                   // quiet; 2 to 422 VSyncs between eruptions (from the code a random 0-7 times 30
                                        // updates, drawn when GEYSER_SUBSIDE ends)
#define GEYSER_BUBBLE 1                 // a small white puff at its base, 42 VSyncs each time
#define GEYSER_ERUPT 2                  // a white cloud around Spike, who had been standing on it, 26 VSyncs (once
                                        // 27); it knocked him back 3 VSyncs after it began
#define GEYSER_SUBSIDE 3                // a tall white column at its start, 14 VSyncs each time, then GEYSER_IDLE
// Mechanism_CycleTiltInit_801406D4 / _Update_80140768 (Dark Ruins, bns.03E000, room 0x0D entries 0-1: two
// X-marked floor panels) and Mechanism_CycleTiltInit_8013E1E4 / _Update_8013E278 (Primitive Beach, bns.044800, room
// 0x15 entries 7-8; the screenshots show a section of the grated walkway over the water tilting), one handler: the
// inits are the same code, and from the code the updates differ only in the SE at a tilt's start (Dark Ruins' 0xAF;
// Primitive Beach's 0xB2, only while Spike's x is 0 or more or his z below -2047) and in Dark Ruins' choice of
// rotation axis. Panels that tilt to 60 degrees and settle flat, on their own timers, nothing placed. Seen through the
// room models' matrices in RAM and in the screenshots; unk16 is the tilt (682 = 60 degrees). The two Dark Ruins panels
// tilt opposite ways.
#define CYCLETILT_RETURN 0              // tilts back to flat: 114 VSyncs each time in room 0x0D; 114 (entry 7) and
                                        // 172 (entry 8) each time in room 0x15
#define CYCLETILT_FLAT 1                // flat: 122 VSyncs each time in room 0x0D; 182 (entry 7) and 122 (entry 8)
                                        // each time in room 0x15
#define CYCLETILT_TILT 2                // tilts up to 60 degrees: 30 VSyncs each time in room 0x0D, opening a dark gap
                                        // between the panels; 38 (entry 7) and 58 (entry 8) each time in room 0x15;
                                        // then CYCLETILT_RETURN
// Mechanism_FlipPoleInit_80140C78 / _Update_80140EF8 (Primitive Ocean, bns.046800, room 0x17 entry 2: a pole that
// swings down to the lower floor), seen with Stun Club swings at its two red end blocks (the club put in Spike's hand
// by a RAM write, Spike placed beside each block). Spike standing on the upper block did not move it; a hit did, 2
// VSyncs after the block's contact first read 0x24. From the code it turns 90 degrees each way, and the init sets
// FLIPPOLE_DOWN when the entry's unkA is not 0.
#define FLIPPOLE_UP 0                   // at load, until its upper block (room object 39) is hit; out of the shot after
                                        // swinging back up
#define FLIPPOLE_SWING_DOWN 1           // swings down, 66 VSyncs (seen as unk6 0 -> 1024; the screenshots are too dark)
#define FLIPPOLE_DOWN 2                 // hangs down to the lower floor with a red block (room object 40) at its end,
                                        // until that block is hit
#define FLIPPOLE_SWING_UP 3             // swings back up, 66 VSyncs, then FLIPPOLE_UP
// Mechanism_RideLiftInit_80140098 / _Update_801400E4 (Dark Ruins, bns.03E000, room 0x0E entry 0: a square stone
// lift set in the floor), seen with Spike placed on it, and placed on it again at the bottom. y grows downward.
#define RIDELIFT_TOP 0              // at the top, until Spike lands on it
#define RIDELIFT_DESCEND 1          // goes down 6,263 carrying Spike, 397 VSyncs
#define RIDELIFT_BOTTOM 2           // at the bottom, until Spike lands on it again (he stood on it there until he
                                        // was placed above it a second time)
#define RIDELIFT_ASCEND 3           // back up to the top carrying him, 404 VSyncs, then RIDELIFT_TOP. From the
                                        // code RIDELIFT_TOP also jumps to RIDELIFT_BOTTOM when Spike is below y
                                        // -0xBFF at z -0x1FFF or more
// TiltPanel_Init_80092090 / TiltPanel_Update_8009218C (main EXE), seen in room 0x16 (entry 1: a stone slab with
// monkey faces, lowered like a drawbridge by the paddle wheel next to it, entry 0) with Stun Club swings at the wheel
// (the club put in Spike's hand by a RAM write, Spike placed beside it). unk16 is its tilt, half the wheel's count
// (from the code); 1024 = 90 degrees, the slab level.
#define TILTPANEL_FOLLOW 0              // follows the wheel's count down toward level
#define TILTPANEL_HELD 1                // level (1024), 242 VSyncs (from the code its 120-update timer); hits on the
                                        // wheel during it changed nothing
#define TILTPANEL_RETURN 2              // rises back 2 per game update; also entered four times for 4 to 8 VSyncs, when
                                        // the wheel's count fell between swings, until the next hit
// Mechanism_SwingPairInit_8013D000 / _Update_8013D020 (Specter Land, bns.0A2800, room 0x4D entries 0-3, each a pair
// of room models turned opposite ways, from the code; entry 0 is a building's upper-left window shutters, entry 3 its
// front doors),
// seen with its state set by hand to 5, as the signal does (from the code Mechanism_Signal_8005B8A0's
// MECHANISM_SIGNAL_TRIGGER, sent by a monkey entering its node). Seen through the models' matrices in RAM and in the
// screenshots. 1 and 3 stay numbers: from the code they do nothing and nothing in the overlay sets them.
#define SWINGPAIR_CLOSE 2               // swings shut, 20 VSyncs; then a second, smaller swing (37 degrees): 8 VSyncs in
                                        // SWINGPAIR_OPEN, 8 more in this, then SWINGPAIR_SHUT
#define SWINGPAIR_SHUT 4                // shut, at load
#define SWINGPAIR_OPEN 5                // swings open to 110 degrees, 19 VSyncs
#define SWINGPAIR_HELD_OPEN 6           // held open, 162 or 142 VSyncs (from the code its unk12 timer); skipped after
                                        // the second smaller swing
// StepPlatform_Update_800944C0 (main EXE), seen in room 0x3B (entries 4 and 5, two platforms; the screenshots show
// Spike's on a striped pillar; from the code each starts the other, and in RAM one rose while the other went down by
// the same amount) with Spike placed on it, and placed on it again at the end. y grows downward. From the code Spike
// or a monkey on it starts a run. It went 0 -> 1 -> 2 -> 3 -> 0 the same way in rooms 0x44, 0x4F and 0x51 too (seen
// in RAM only; 1 182 to 253 VSyncs, 3 180 to 243).
#define STEPPLATFORM_AT_START 0         // at its start, until Spike lands on it
#define STEPPLATFORM_TO_END 1           // moves to its end carrying him: room 0x3B's rose 1,120 in 202 VSyncs (seen in
                                        // RAM only)
#define STEPPLATFORM_AT_END 2           // at its end until he lands on it again (he stood on it there until he was
                                        // placed above it a second time)
#define STEPPLATFORM_TO_START 3         // back to its start carrying him, 200 VSyncs, then STEPPLATFORM_AT_START
// Mechanism_Room28StepPlatformUpdate_80141874 (The Great Wall room 0x28, bns.05D800), entry 7, a red octagonal
// platform floating above the clouds (seen in game), with Spike placed on it, and placed on it again at the end. The
// same four steps as StepPlatform_Update above, but other code (from the code only Spike starts a run, and it carries
// and starts no linked entry). y grows downward.
#define ROOM28STEPPLATFORM_AT_START 0   // at its start, until Spike lands on it
#define ROOM28STEPPLATFORM_TO_END 1     // moves to its end carrying him, 1,664 down and 3,648 in z in 401 VSyncs (the
                                        // distances in RAM; him on it in the shots)
#define ROOM28STEPPLATFORM_AT_END 2     // at its end until he lands on it again (he stood on it there until he was
                                        // placed above it a second time)
#define ROOM28STEPPLATFORM_TO_START 3   // back to its start carrying him, 400 VSyncs, then ROOM28STEPPLATFORM_AT_START
// Mechanism_DefaultInit_80090FA0 / Mechanism_RiddenLinkRunUpdate_8009476C (main EXE), seen in Dark Ruins room 0x0D
// (entry 5, room object 21) with Spike placed 100 above it (he dropped onto it and stayed on it to the end). The shots
// show him on a cyan carved stone block; its rise and return are seen in RAM only. y grows down.
#define RIDDENLINKRUN_WAIT 0            // until he landed on it; again after the run, 240 VSyncs to the end with him
                                        // still on it (from the code it runs again only after he leaves it)
#define RIDDENLINKRUN_RUN 1             // 719 VSyncs carrying him: y -896 to -3968 (3,072 up, held there 242 VSyncs),
                                        // then back down to -983 on its last rows, step counter 0 to 358; it ends when
                                        // the counter reaches unkC * 2 + 1 (359, from the code), y -954 from then
// Pendulum_Init_80092B48 / Pendulum_Update_80092BEC (main EXE), seen in RAM only in Primitive Ocean room 0x17 (entries
// 0 and 1, both about z), with no setup. From the code each state is one swing across, the angle running between minus
// and plus half of unkE (768 of 4,096 here) over unkA game updates; the models' matrices did so.
#define PENDULUM_SWING_POS 0            // from -unkE / 2 to +unkE / 2 (the sign from the code): entry 0 102 VSyncs
                                        // (unkA 50) each of two times, entry 1 83 and 82 (unkA 40)
#define PENDULUM_SWING_NEG 1            // back from +unkE / 2 to -unkE / 2 (the sign from the code): entry 0 102
                                        // VSyncs, entry 1 82 each of two times
// PushBox_Init_80093820 / PushBox_Update_80093868 (main EXE), seen in RAM only in Primitive Beach room 0x15 (entry 5,
// room object 9, collision off; its axis z from the code) with Spike placed inside its box, 60 before its centre in z
// and 10 above its base.
#define PUSHBOX_WAIT 0                  // until Spike was inside its box; again after its counter ran out
#define PUSHBOX_PUSHING 1               // 62 VSyncs from the row after he was in it: its counter (unk6) 30 down to 0;
                                        // he was pushed (player state 6) along z away from its centre, from z -60 to
                                        // 1,636 before the ReflectWall below took him over
// ReflectWall_Init_80093F54 / ReflectWall_Update_80093FE4 (main EXE), seen in RAM only in the same room (entry 6, room
// object 11, unk8 5, a diagonal face from the code) twice: Spike pushed into its area by the PushBox above, and then
// placed at its centre in x / z, 10 above its base.
#define REFLECTWALL_WAIT 0              // until he was in its area (box plus margins, from the code)
#define REFLECTWALL_HIT 1               // 30 VSyncs both times: he was pushed away (player state 6), its counter unk6 0
                                        // to 28 (its model's frame, from the code)
#define REFLECTWALL_RETURN 2            // 30 VSyncs both times: unk6 29 down to 1, then REFLECTWALL_WAIT
// GrowBox_Init_80091950 / GrowBox_Update_800919DC (main EXE), seen in RAM only in Dark Ruins room 0x0E (entries 4 to 6)
// with Spike placed 100 above FloorSwitch entry 9 (he dropped onto it and stayed). All three left 0 on the row the
// switch read 1; from the code the switch triggers entry 4 and each triggers the next through unkC. unk6 is the scale.
#define GROWBOX_IDLE 0                  // at load, and again once shrunk (entry 4, 1,026 VSyncs after it began
                                        // shrinking)
#define GROWBOX_GROW 1                  // 104, 131 and 181 VSyncs (entries 4 to 6, unkA 80, 64 and 46 per game update):
                                        // unk6 0 up to 4,080, 4,096 and 4,094 on their last rows
#define GROWBOX_SHRINK 2                // from 4,096 down by unkE per game update (8, 6 and 4): entry 4 to 0 in 1,026
                                        // VSyncs; entries 5 and 6 still shrinking at the record's end
// GrowBox_UpdateHold_80091AF8 (main EXE, with GrowBox_Init_80091950), seen in RAM only in Primitive Beach room 0x15
// (entry 3, room object 10, growing in z; unkA 32, unkE 24), driven by FloorSwitch entry 4: Spike placed 100 above the
// switch by hand (he dropped onto it, not hurt), 380 VSyncs later placed back at his start, and on it again 500 VSyncs
// after that. No input, cookies held at 5. On screen only the switch: blue while he stood on it, red after.
#define GROWBOXHOLD_IDLE 0              // at load, until the switch first read pressed (the same row)
#define GROWBOXHOLD_GROW 1              // the switch pressed (from the code its trigger): the scale 0 to 4,096 by unkA
                                        // a game update (256 VSyncs both times; its z size 0 to 2,048), then held at
                                        // 4,096 while he stayed (112 VSyncs, and 131 to the record's end)
#define GROWBOXHOLD_SHRINK 2            // from the row the switch read up: the scale down by unkE a game update to 0
                                        // (342 VSyncs), then held at 0 (170 VSyncs, until the switch was pressed again)
// TouchSwitch_Init_80090450 / TouchSwitch_Update_800905E0 (main EXE), seen in Tranquil Temple room 0x27 (entry 0, sub-
// type 0x2D, room object 11) with Stun Club swings at it (the club put in Spike's hand by a RAM write, Spike placed in
// front of it and turned to face it), seen in RAM only there; and in The Great Wall room 0x2A (entry 1, sub-type 0x2B,
// room object 21) in two runs set up the same way, 150 from it, where its red light turned green on the hit (seen in
// game). Sub-types 0x2E-0x31 use 0 and 1 the same way and add 2, from the code; 2 stays a number.
#define TOUCHSWITCH_UNHIT 0             // until its room object's contact is set: five swings from 300 in front did not
                                        // set it, the first swing that ran from 150 did
#define TOUCHSWITCH_HIT 1               // 2 VSyncs after the contact first read 0x24; from the code it then starts
                                        // entry unkC (-1 in this entry) and swaps its model
// Stage handlers that watch a TouchSwitch entry test its state for these two values (from the code; which entry each
// watches is from load printouts of the saved scene, the one room whose handler table lists the handler): Dexter's
// Island room 0x18 (GeneratorTrigger, Room18TriggerCam: entry 2), TV Tower room 0x41 (ModelSwap, SinkAndHide,
// StopOnTrigger, TriggerCamSE: entry 12) and room 0x43 (PathAppear: entry 6; EventCamOnTrigger: entry 7), Specter Land
// room 0x50 (EventCamOnTrigger: entry 9), 0x52 (AppearOnTrigger: entry 24; PoweredRide, ModelOnTrigger: entry 31), 0x54
// (BarrierFlag, ZapBarrier: entry 8) and 0x55 (RunOnTrigger: entry 0; Room55SwapModel, FinishOnTrigger: entry 1), and
// Trick Castle rooms 0x2D (GrowIn: entry 7, read from RAM in a recorded run, not a load printout) and 0x31 (below).
// Where a handler reads the switch's state into a local and then stores that local as its own state, the store keeps
// the switch's 1 as its own 1.
// Breakable_Init_80091438 / Breakable_Update_800914CC (main EXE), seen in Specter Land room 0x4B (entry 14, room object
// 16; from the code any contact counts, one hit a mesh step, two meshes) with the Stun Club put in Spike's hand by a
// RAM write, Spike placed 328 from its centre in z and 100 above the floor (he dropped to it; not hurt), turned to
// face it before each of six swings 30 VSyncs apart from VSync 80. The first three hit it (its counter unk6 3 to 4 to
// 5 on the first two; the mesh steps are from the code); the fourth and fifth ran after it broke; the sixth did not
// run: he was knocked down just before it could start (what hit him was not recorded). Cookies held at 5, camera not
// held.
#define BREAKABLE_INTACT 0              // until the third hit
#define BREAKABLE_BROKEN 1              // from two rows after the third hit's contact first read 0x24, to the record's
                                        // end: collision off (flags 0x8001); a brick wall that filled the lower part
                                        // of the view was gone from the shots, a red-floored room beyond it (seen in
                                        // game; Spike not in view in any shot)
// Mechanism_LinkRunUpdate_800949F8 (main EXE; with Mechanism_SpecterLandLinkRunInit_8014134C in Specter Land,
// bns.09C000), seen in room 0x4B (entry 17, room object 58, its chain entries 15 and 16) with Spike placed 100 above
// FloorSwitch entry 11 by hand (he dropped 132 onto it; not hurt). From the code the switch starts it through
// Mechanism_Trigger (type 41, Mechanism_LinkRunTrigger_801414A0: event camera 0, the game frozen, the chain shown). No
// input, cookies held at 5.
#define LINKRUN_WAIT 0                  // until the switch read 1 (the same row)
#define LINKRUN_RUN 1                   // 156 VSyncs, the game frozen (freeze flags 7): room object 58's y 0 to -1,344
                                        // (1,344 up; seen in RAM only); in the event view, behind bars, blocks with
                                        // green tops rose from below (seen in game; which block is which entry was not
                                        // told apart)
#define LINKRUN_STOPPED 2               // to the record's end, its y -1,328 from its first row; the game stayed
                                        // frozen 5 more rows, then the view went black and came back on Spike on the
                                        // switch (seen in game)
// Mechanism_MoveStepsInit_800917E4 / _Update_8009184C (main EXE), seen in RAM only in Cryptic Relics room 0x0F (entry
// 0, room object 56, unkC 104), started by TouchSwitch entry 7 (Mechanism_Trigger type 22: from the code its model
// shown and its room object set running; the init hides the model): the Stun Club put in Spike's hand by a RAM
// write, Spike placed 194 from the switch in x and 260 above the floor (he dropped to it), turned to face it before
// each of four swings 30 VSyncs apart from VSync 80; the first hit. He was later knocked down twice (the shots show
// a red winged creature's flame at him the first time; the second cause was not recorded). Cookies held at 5.
#define MOVESTEPS_WAIT 0                // until the switch read 1 (the same row)
#define MOVESTEPS_RUN 1                 // 210 VSyncs: its room object running (mode 2), its step counter 0 to 103 on
                                        // its rows
#define MOVESTEPS_STOPPED 2             // from the row the counter read 104 (unkC) to the record's end: its room object
                                        // stopped (mode 1)
// Mechanism_SlideXInit_8013F330 / _Update_8013F400 (Tranquil Temple, bns.05A800, room 0x27 entry 1, room object 12),
// seen with the switch it watches (entry 0, TOUCHSWITCH_* above) hit. Seen in RAM only; from the code it moves its
// room object in x by its counter.
#define SLIDEX_WAIT 0                   // until the watched entry reads TOUCHSWITCH_HIT (it left on the row the switch
                                        // read 1)
#define SLIDEX_SLIDE 1                  // counter 0 -> 1536, 16 per game update, 194 VSyncs
#define SLIDEX_DONE 2                   // stays at the end; from the code also the init's state when the watched entry
                                        // is already set
// Mechanism_DelayedMoverInit_80140F9C / _Update_80141090 (Specter's Factory, bns.07D000, room 0x3D entries 0-41, its
// only placement). From the code the init hides the model, sets WAIT and runs the update unkA times (384 here), so
// every entry is past its delay (unk8, 0 to 320 here) by load (load printout: all in RUN). Seen in RAM only on entry 1
// (delay 64, room object 44) with its state and counter (unk6) written 0 by hand at VSync 10, cookies held at 5, no
// input, Spike never hurt:
#define DELAYEDMOVER_WAIT 0             // 130 VSyncs, the counter 0 to 64 by 1 per game update (from the code until it
                                        // passes the delay)
#define DELAYEDMOVER_RUN 1              // from the row the counter read 65 to the record's end (260 VSyncs); from the
                                        // code its model shown and its room object running (mode 2), both already so
                                        // from load
// Mechanism_CountMoveInit_80140CDC / _Update_80140D60 (Specter's Factory, bns.07D000, room 0x3B entries 9-11), seen
// with Stun Club swings at the cogwheel it watches (entry 8; the club put in Spike's hand by a RAM write, Spike placed
// beside it and turned to face it by a RAM write before each swing, cookies held at 5). unk12 is the level; from the
// code y = rest y + unk10 * level, and unk10 is 1 there (y grows down): the platforms went down 2,816 and back, seen in
// RAM only. Frozen Ocean's CountMove is other code (ROOM1DCOUNTMOVE_* below).
#define COUNTMOVE_FOLLOW 0              // the level follows the cogwheel's count, up to its cap (2,816); at rest again
                                        // after COUNTMOVE_RETURN
#define COUNTMOVE_HELD 1                // at the cap: 182 VSyncs (twice), from the code its unkC timer; while the
                                        // swings kept the count at the cap, 2 VSyncs of COUNTMOVE_RETURN came between
                                        // the holds
#define COUNTMOVE_RETURN 2              // goes back 6 per game update: 940 VSyncs to rest; also 4 to 8 VSyncs each time
                                        // the count fell between swings
// Mechanism_Room1DCountMoveInit_80140048 / _Update_801400C4 (Frozen Ocean room 0x1D entries 6-8, bns.04B800), seen
// with Stun Club swings at the cogwheel it watches (entry 1; the club put in Spike's hand by a RAM write, Spike placed
// beside it and turned to face it by a RAM write before each swing, cookies held at 5, the camera held). Other code
// than Specter's Factory's CountMove: from the code it also moves the room model that entry unk16's unkC names, and
// keeps its loop SE in a global. unk12 is the level; y = rest y + unk10 * level (from the code; unk10 is 1 there, y
// grows down): the platforms went down out of the shot and back up (seen in game).
#define ROOM1DCOUNTMOVE_FOLLOW 0        // the level follows the cogwheel's count, up to its cap (2,048); at rest again
                                        // after ROOM1DCOUNTMOVE_RETURN
#define ROOM1DCOUNTMOVE_HELD 1          // at the cap: 122 VSyncs (three times), from the code its unkC timer; while the
                                        // swings kept the count at the cap, 2 VSyncs of ROOM1DCOUNTMOVE_RETURN came
                                        // between the holds
#define ROOM1DCOUNTMOVE_RETURN 2        // goes back 6 per game update: 684 VSyncs to rest; also 4 to 8 VSyncs each time
                                        // the count fell between swings
// Mechanism_CountGrowInit_80140224 / _Update_801402C0 (The Great Wall, bns.05D800, room 0x2B entries 9-10, watching
// the cogwheel entry 7), seen with Stun Club swings at the cogwheel (the club put in Spike's hand by a RAM write, Spike
// placed beside it and turned to face it by a RAM write before each swing, cookies held at 5). The scale follows the
// count up to 4096 (from the code the box's full size); seen in RAM only (from the code it grows along x). Trick
// Castle's CountGrow is other code (ROOM33COUNTGROW_* below).
#define COUNTGROW_FOLLOW 0              // the scale follows the count; at rest after COUNTGROW_RETURN
#define COUNTGROW_HELD 1                // at 4096: 122 VSyncs (once)
#define COUNTGROW_RETURN 2              // shrinks back, 16 per game update (514 VSyncs to 0); also 4 to 8 VSyncs each
                                        // time the count fell between swings
// Mechanism_Room33CountGrowInit_80143BF8 / _Update_80143CC0 (Trick Castle room 0x33 entry 1, watching entry 0,
// bns.062800), seen with Stun Club swings at the cogwheel (the club put in Spike's hand by a RAM write, Spike placed
// beside it, his position held there by a RAM hold, and turned to face it by a RAM write before each swing; cookies
// held at 5, the camera held). Other code than The Great Wall's CountGrow: from the code its scale rests at a smallest
// value (unk10) instead of 0, its return always ends in ROOM33COUNTGROW_FOLLOW, and the count may come as an argument.
// A stone pillar beside the path grew up, 896 -> 3,584 high, and shrank again (seen in game).
#define ROOM33COUNTGROW_FOLLOW 0        // the scale follows the count; at rest it switched between this and
                                        // ROOM33COUNTGROW_RETURN every 2 VSyncs (it read ROOM33COUNTGROW_RETURN at
                                        // load)
#define ROOM33COUNTGROW_HELD 1          // at 4096: 62 VSyncs (four times, with 2 VSyncs of ROOM33COUNTGROW_RETURN and
                                        // 2 of ROOM33COUNTGROW_FOLLOW between them while the swings kept the count at
                                        // 4096)
#define ROOM33COUNTGROW_RETURN 2        // shrinks back, 6 per game update (4096 -> 1744 when the record ended, 786
                                        // VSyncs); also 4 to 8 VSyncs each time the count fell between swings
// Mechanism_CountStretchInit_8014143C / _Update_8014153C (Specter Land, bns.0A3000, room 0x54 entries 1-2, watching
// the cogwheel entry 0), seen with Stun Club swings at the cogwheel (the club put in Spike's hand by a RAM write,
// Spike placed beside it and turned to face it by a RAM write before each swing). Seen in RAM only: unk12, 1024 at rest
// and 4096 at the cap (from the code the z scale: the model's and the box's z size follow it).
#define COUNTSTRETCH_FOLLOW 0           // follows the count; at rest it switched between this and COUNTSTRETCH_RETURN
                                        // every 2 VSyncs (both entries read COUNTSTRETCH_RETURN at load)
#define COUNTSTRETCH_HELD 1             // at 4096: 122 VSyncs
#define COUNTSTRETCH_RETURN 2           // shrinks back (4096 -> 2252 when the record ended, 924 VSyncs); also 6 to 8
                                        // VSyncs each time the count fell between swings
// Mechanism_CountRiseInit_8008F548 / Mechanism_CountRiseUpdate_8008F61C (main EXE), seen in room 0x07 (entry 4, room
// object 0, watching the two cogwheels entries 2 and 3) with Stun Club swings at the two cogwheels in turn (the club
// put in Spike's hand by a RAM write, Spike placed beside each and turned to face it by a RAM write before its swing).
// Seen in RAM only: the box rises by the sum of the two counts (y = base y - sum; y grows down), its height 1024.
#define COUNTRISE_FULLY_RAISED 0        // the sum above its height: risen 1,032 to 2,048, 161 and 386 VSyncs; from the
                                        // code its model is hidden, and the init sets this when the entry's unkC is
                                        // not 0
#define COUNTRISE_DOWN 3                // at its base, the sum 0: at load and after the counts ran down
#define COUNTRISE_RAISED 5              // risen by the sum, up to its height: 16 VSyncs going up, 66 coming down, and 2
                                        // between the two runs of COUNTRISE_FULLY_RAISED
// The capture-count mechanisms below were seen with monkeys caught with the Time Net: the net put in Spike's hand by a
// RAM write, and before each swing Spike placed 120 from a monkey and turned to face it by a RAM write. From the code
// their count tests pass only while the player mode is 8 (a capture), and they finish when it is back to 0;
// RiseOnSignal follows PassCapture's state instead.
// CamOnCount_Init_80093030 / CamOnCount_Update_8009309C (main EXE), seen in Urban City room 0x35 in Time Attack (entry
// 2, watching the room's caught count in entry 0, threshold 3; the Time Attack's monkey target written 20 by hand, so
// that it did not end at its second capture).
#define CAMONCOUNT_WAIT 0               // the count below 3, through the first two captures
#define CAMONCOUNT_REACHED 1            // from the third capture to its end, 74 VSyncs
#define CAMONCOUNT_DONE 2               // after the capture: the event camera on a hatch in the ground that opened
                                        // (seen in game), freeze flags 7 for 181 VSyncs
// CamOnTrigger_Init_80093184 / CamOnTrigger_Update_800931F0 (main EXE), seen in TV Tower room 0x43 (entry 13, watching
// TouchSwitch entry 6). The switch was hit with the Stun Club (put in Spike's hand by a RAM write); Spike placed 150
// from it in x and 80 above the floor (he dropped to it, moving 86 in z as he landed), his facing written toward it
// before each of three swings. Never hurt. The TV Tower overlay's Mechanism_EventCamOnTrigger is other code, with its
// own EVENTCAMONTRIGGER_* states; the Cryptic Relics overlay's Mechanism_Room11CamOnTrigger is other code, with its own
// ROOM11CAMONTRIGGER_* states.
#define CAMONTRIGGER_WAIT 0             // until the switch read 1
#define CAMONTRIGGER_STARTED 1          // from the switch's row to the record's end; freeze flags 7 for 29 VSyncs. The
                                        // view on a tiled floor in a dark metal room, red arrows on it in later shots,
                                        // then back behind Spike by 228 VSyncs after the switch's row (seen in game).
                                        // From the code also the init's state when unk14 is set
// Mechanism_Room11CamOnTriggerInit_8013D950 / _Update_8013D9A4 (Cryptic Relics room 0x11, bns.042800), entry 11,
// watching TouchSwitch entry 7 (a switch on a wall), seen once: the Stun Club put in Spike's hand by a RAM write, Spike
// placed 150 from the switch in z and 100 above the floor (no fall state), his facing written toward it before one
// swing, which hit it. Cookies held at 5, the camera not held. Never hurt. Its init's code is the same as Dexter's
// Island's Mechanism_Room18TriggerCamInit (ROOM18TRIGGERCAM_*); its update is its own.
#define ROOM11CAMONTRIGGER_WAIT 0       // until the switch read 1 (the same row)
#define ROOM11CAMONTRIGGER_STARTED 1    // from the switch's row to the record's end; freeze flags 3 for 181 VSyncs
                                        // (Spike's swing state held through it). The view on bars before water and
                                        // a full moon, the bars rising out of view; from the shot 197 VSyncs after
                                        // the switch's row to the end a stone corridor, Spike not in view (seen in
                                        // game); what raised the bars was not told apart. From the code it starts
                                        // event camera unkA - 1; also the
                                        // init's state when the switch already reads 1
// Mechanism_CountUnlockInit_80141A54 / _Update_80141AD0 (Dexter's Island, bns.06B800), seen in room 0x1A in Time
// Attack (entry 6, watching the stage's caught count in entry 4, threshold 5; the monkey target written 20 by hand).
#define COUNTUNLOCK_WAIT 0              // the count below 5, through the first four captures
#define COUNTUNLOCK_REACHED 1           // from the fifth capture to its end, 75 VSyncs
#define COUNTUNLOCK_DONE 2              // after the capture: entry 3 set to DOOR_MOVING (rooms 0x18-0x1A, the only
                                        // rooms that place it, each target a RiseOnActor door, load printout), and
                                        // the event camera on an octagonal doorway whose barrier went up (seen in
                                        // game), freeze flags 7 for 181 VSyncs
// Mechanism_SpecterFactoryCountEventInit_80140538 / _Update_80140590 (Specter's Factory, bns.078000) and
// Mechanism_TVTowerCountEventInit_8013D000 / _Update_8013D08C (TV Tower, bns.082800), the same states; from the code TV
// Tower's init also fires its two triggers when the count is already past, and its update sets the freeze only with a
// camera. Seen in Time Attack in rooms 0x39 (entry 21) and 0x41 (entry 25), each watching the stage's caught count,
// which must exceed 2. Earlier captures of the stage were made in rooms 0x38 and 0x42 (in 0x38 the monkey target was
// written 20 by hand). Cookies held at 5. From the code in Time Attack DONE starts no camera and no freeze; after each
// capture the freeze flags read 0. Seen in RAM only.
#define COUNTEVENT_WAIT 0               // through counts 0 to 2 (room 0x38's entry 12 stayed here through that
                                        // room's two captures)
#define COUNTEVENT_REACHED 1            // from the stage's third capture to its end, 73 VSyncs (room 0x39) and 74
                                        // (room 0x41)
#define COUNTEVENT_DONE 2               // after the capture; room 0x41's then set its entries 4 and 5 to 5
// Mechanism_PassCaptureInit_8013F3F8 / _Update_8013F584 (The Great Wall, bns.05D800), seen in room 0x29 (entry 9). The
// scene had every monkey caught: before Spike entered the room, the room's three saved monkey states and the stage's
// caught count were written 0 by hand. Spike was placed 500 before entry 6's room object in z, then 1,612 past it and
// 100 above the floor (he dropped to it). The Time Net was put in his hand by a RAM write at load; for six net tries he
// was placed 120 from a monkey, turned to face it by a RAM write, with the right stick up for 14 VSyncs; cookies held
// at 5; the camera not held. The entries it moves run other handlers (room 0x29's entries, a load printout; its table
// is that room's only): its pass entry (unkA, entry 6) a type-101 RiseOnActor, set DOOR_RETURNING at the pass and
// DOOR_MOVING at the end (in RAM: 2 for 66 VSyncs, then its own 4; 5 for 65 VSyncs, then its own 1), and its unkC /
// unkE entries 7 and 8 MoveSteps, set MOVESTEPS_RUN at the end (in RAM: 1 for 179 VSyncs, then 2); the init sets the
// same MOVESTEPS_RUN when the watched entry's flag is already set (from the code).
#define PASSCAPTURE_WAIT 0              // until the second placement; from the code until Spike has been within unk10
                                        // (1,024 here) of that object in x/z and leaves it with a larger z than its
#define PASSCAPTURE_PASSED 1            // from the pass, 364 VSyncs, through the first two captures
#define PASSCAPTURE_REACHED 2           // the room's last monkey caught: to the capture's end, 74 VSyncs
#define PASSCAPTURE_DONE 3              // after it: entries 7 and 8 started (two crates marked with red arrows, shown
                                        // by the event camera; seen in game), entry 6 set to 5, freeze flags 7 for 321
                                        // VSyncs
// Mechanism_RiseOnSignalInit_8014146C / _Update_80141538 (The Great Wall, bns.05D800), seen in room 0x29 (entry 14,
// watching PassCapture entry 9 above, the same record). Seen in RAM only. y grows down.
#define RISEONSIGNAL_WAIT 0             // until entry 9 read PASSCAPTURE_REACHED
#define RISEONSIGNAL_RISE 1             // 137 VSyncs: still during the capture, then up 32 per game update, from y
                                        // -1280 to -2304 (its height, 1,024)
#define RISEONSIGNAL_RAISED 2           // stays risen
// Mechanism_LowerOnCountInit_8013FEA4 / _Update_8013FF40 (The Great Wall, bns.05D800), seen in room 0x2C (entry 3,
// watching the room's caught count in entry 2, threshold 1). The scene had every monkey caught: before Spike entered
// the room, the room's two saved monkey states and the stage's caught count were written 0 by hand.
#define LOWERONCOUNT_WAIT 0             // until the first capture
#define LOWERONCOUNT_REACHED 1          // from the first capture to its end, 74 VSyncs
#define LOWERONCOUNT_LOWER 2            // 310 VSyncs (from the code its box runs its path): a red square floor panel
                                        // that sank, shown by the event camera (seen in game); y -7680 to -6532 (held
                                        // at -6886 during the second capture), then back to -6671. From the code it
                                        // ends when the box's step counter reaches unk8 * 2 + 1
#define LOWERONCOUNT_LOWERED 3          // stays there
// TV Tower (bns.082800) room 0x43, in normal play. The first four blocks were seen in two runs with monkeys caught
// with the Time Net as above (the net put in Spike's hand by a RAM write; before each swing Spike placed 120 from a
// monkey and turned to face it by a RAM write). The scene was made from room 0x42 with every monkey caught: before
// Spike entered room 0x43, the saved monkey states of rooms 0x3F, 0x40 and 0x43 were written 0 and the stage's caught
// count 5 by hand, so that the stage count was 5 and room 0x43's monkeys were back. In one run Spike was placed back
// at his load position after each capture; in the other he fell three times after placements (the first while
// SignalMover below ran, the third at the record's end) and the room restarted after the first two.
// Mechanism_TriggerOnCountInit_8013EDA0 / _Update_8013EE2C, entry 27, watching the stage's caught count in entry 24,
// which must exceed 5. The copies in Specter Land (bns.0A3000, room 0x4F) and Trick Castle (bns.062800, rooms 0x2D and
// 0x2E) take the same three states in the same steps, from the code (not run); Trick Castle's sets the freeze
// flags even with no event camera.
#define TRIGGERONCOUNT_WAIT 0           // the count 5, before the first capture
#define TRIGGERONCOUNT_REACHED 1        // from the capture that made the count 6 to its end, 73 VSyncs in both runs
#define TRIGGERONCOUNT_DONE 2           // after it: entries 25 and 26 (sliding doors) set to 5, then 1, and the event
                                        // camera on a doorway whose two doors opened (seen in game), freeze flags 7
                                        // for 181 VSyncs. Read 2 again once the room was back after each restart
                                        // (count 7; from the code the init sets it when the count is already past)
// Mechanism_CamZonesPersistentInit_8013DE4C / _Update_8013DEB4, entry 17, watching the room's caught count in entry
// 16, threshold 2. What it does when done (every camera zone set to CAMZONE_MODE_OFF, camera.h, by
// Camera_SetAllZonesPersistent_8004BD2C) is from the code. Seen in RAM only.
#define CAMZONESPERSISTENT_WAIT 0       // through the room's first capture
#define CAMZONESPERSISTENT_REACHED 1    // from the room's second capture to its end, 74 and 75 VSyncs
#define CAMZONESPERSISTENT_DONE 2       // after it; read 2 again once the room was back after each restart (count 2;
                                        // from the code the init sets it when the count is already reached)
// Mechanism_SignalMoverInit_8013DF6C / _Update_8013E004, entry 18, watching entry 17 above. y grows down.
#define SIGNALMOVER_WAIT 0              // until entry 17 read 2
#define SIGNALMOVER_MOVE 1              // 276 and 275 VSyncs: its room object's path run, a slatted panel in a wall
                                        // opening that sank, shown by the event camera (seen in game); y -4096 to
                                        // -3090 (from 71 VSyncs in), step counter 0 to 137; freeze flags 7 for the
                                        // first 151 VSyncs. Read 1 again once the room was back after each restart
                                        // (entry 17 at 2; from the code the init sets it then)
#define SIGNALMOVER_DONE 2              // once the step counter read 138 (from the code, unkC * 2): y -3086, stopped
// Mechanism_AppearOnSignalInit_8013E120 / _Update_8013E20C, entry 19, watching entry 17 above. Seen in RAM only.
#define APPEARONSIGNAL_WAIT 0           // entry 17 at 0; its room object flagged ROOMOBJ_FLAG_NO_COLLISION
#define APPEARONSIGNAL_DONE 1           // from entry 17's 1: the flag cleared (from the code its model shown too)
// Mechanism_SpinEaseInit_8013E2A8 / _Update_8013E3A4, entry 20, watching Breakable entry 12; seen in one run with the
// room's monkeys all caught: the Stun Club put in Spike's hand by a RAM write, Spike placed once 250 from that
// Breakable's room object in x and turned to face it by a RAM write before each of three swings; the first broke it
// (its state 1, seen in RAM). Seen in RAM only: the camera did not show the two spinning objects.
#define SPINEASE_WAIT 0                 // until the Breakable broke
#define SPINEASE_EASE 1                 // 60 VSyncs: the two room objects' spin periods (unk2A) eased from -80 and
                                        // -40, reaching 287 and 288 on its last rows
#define SPINEASE_DONE 2                 // both set to 300 (unkA)
// Mechanism_LinkValueOnSignalInit_8013E59C / _Update_8013E64C, entries 21 to 23, watching the same Breakable (the
// same run). Seen in RAM only.
#define LINKVALUEONSIGNAL_WAIT 0        // until the Breakable broke
#define LINKVALUEONSIGNAL_DONE 1        // from then on, all three (from the code its link value written then)
// Mechanism_StepPathLiftInit_8013D620 / _InitReady_8013D8D8 / _Update_8013D6D0 (TV Tower, bns.082800), seen in room
// 0x42: entry 9 (the InitReady init, room object 65) with Spike placed 100 above it (he dropped onto it and rode it),
// and entry 7 (the plain init), left alone. y grows down.
#define STEPPATHLIFT_IDLE 0             // entry 7 throughout; from the code nothing in its handler moves it on
#define STEPPATHLIFT_READY 1            // entry 9 at load until he landed on it, and again after its run, 156 VSyncs
                                        // to the end with him still on it
#define STEPPATHLIFT_RUN 2              // 804 VSyncs: a yellow square lift carrying him up a shaft (seen in game), y
                                        // 256 to -2304 (2,560 up, held there 167 VSyncs), then back down to 256, step
                                        // counter 0 to 398; entry 5 (unkE, a RiseOnActor door) set to DOOR_RETURNING
                                        // on its first row, and to DOOR_MOVING on the row it went back to 1 (the end
                                        // test unkC * 2 + 1 is the code's)
// Mechanism_TriggerCamSEInit_8013DBF0 / _Update_8013DC5C (TV Tower, bns.082800), seen in room 0x41 (entry 23, watching
// TouchSwitch entry 12) with the Stun Club put in Spike's hand by a RAM write, Spike placed 150 from the switch's room
// object in z (80 above the floor; he dropped to it), and three swings at it, his facing written toward it before each;
// the first hit it, the other two came during the freeze.
#define TRIGGERCAMSE_WAIT 0             // until the switch read 1
#define TRIGGERCAMSE_RUN 1              // 122 VSyncs from that row, its counter 0 to 60 (61 game updates; 0x3D in the
                                        // code): the event camera on a square pool whose water went down (seen in
                                        // game), freeze flags 7 for 181 VSyncs
#define TRIGGERCAMSE_DONE 2             // after it (the freeze ended 59 VSyncs later); from the code also the init's
                                        // state when unk14 is set
// Mechanism_PathAppearInit_8013EA44 / _Update_8013EB94 (TV Tower, bns.082800), seen in room 0x43 (entries 8, 14 and 15,
// watching TouchSwitch entry 6, whose room object is 384 above the floor) in two runs: the Stun Club put in Spike's
// hand by a RAM write, Spike placed 170 from the switch's room object in x and 30 above the floor, a jump, and a swing
// 10 VSyncs into it with his facing written toward the switch; the first jump swing hit it in both runs (Spike 360 and
// 216 above the floor). In one run he was placed twice more after the hit for two more tries: 170 on the other side
// of the switch in x, then as at first, the last swing 14 VSyncs into the jump.
#define PATHAPPEAR_WAIT 0               // until the switch read 1
#define PATHAPPEAR_DELAY 1              // 21 VSyncs in both runs (11 game updates in the code)
#define PATHAPPEAR_RUN 2                // 241 and 240 VSyncs: its room object's path run, step counter 0 to 118, with
                                        // grated floor panels appearing one after another (seen in game); from the code
                                        // its model shown as it starts
#define PATHAPPEAR_DONE 3               // at step 119 (unkC); from the code also the init's state when the switch is 1
// Mechanism_ToppleUpdate_8013F6FC (Dark Ruins, bns.03E000), seen in room 0x0B (entry 9, room object 80, the stone block
// with the green hand print on the walkway's end) with Spike placed 54 above the walkway, 816 behind it in z, the
// camera held behind him, and the left stick held up for 130 VSyncs: he pushed it. After it he walked off the end (the
// stick still held), fell (0x24), and hung from a ledge below (0x0E) to the record's end.
#define TOPPLE_WAIT 0                   // until his push moved it
#define TOPPLE_TIP 1                    // 16 VSyncs from the row its unk36 read -12 (the push): its angle (unk6) 0 to
                                        // 896 by 128 per game update, the block
                                        // tipping away over the walkway's end (seen in game)
#define TOPPLE_TIPPED 2                 // angle 1,024: on its side (its box re-laid, from the code); it then dropped
                                        // 2,816 (y -3840 to -1024) and was gone from the walkway
// Mechanism_BreakOnContactInit_8013F9C0 / _Update_8013FA8C (Dark Ruins), the same run (entry 6, room object 60, the
// floor panel below the walkway's end, watching the block above). Seen in RAM only.
#define BREAKONCONTACT_ARMED 0          // until the falling block reached its box
#define BREAKONCONTACT_BROKEN 1         // from 20 VSyncs after the block tipped over (block y -2640 on its first row):
                                        // the panel's flags 0x8001 (no collision); from the code also the init's state
                                        // when unk8 is set
// Mechanism_ZTriggerInit_8014060C / _Update_8014061C (Dark Ruins, bns.03E000), seen in RAM only in room 0x0E (entry 16,
// unk8 8,192, unkA 3) with Spike placed at (0, -4200, 8700), past unk8 in z (he dropped 1,128 to a lower floor,
// player states 0x24 then 0x25, and stood; not hurt).
#define ZTRIGGER_WAIT 0                 // until his z was past unk8
#define ZTRIGGER_DONE 1                 // from the row the placement showed: entry 3 (unkA, a RiseOnActor door, in its
                                        // DOOR_WAIT_MOVED) set to DOOR_RETURNING the same row, its room object going
                                        // 768 down (y grows down) and the door to DOOR_WAIT_AT_REST; from the code only
                                        // an entry in its DOOR_WAIT_MOVED is set (room 0x0E is the only room that
                                        // places it, load printout)
// Mechanism_ShuttleInit_8013EDB8 / _Update_8013EDD0 (The Great Wall, bns.05D800), seen in RAM only in room 0x28 (entry
// 3, room object 62, unkA 99) with no setup. Its room object went back and forth in z on a 400-step path, x and y
// fixed.
#define SHUTTLE_OUT 0                   // steps 1 to 198, z 5632 to 7677: 396 VSyncs (the one full run); unk2A 180
#define SHUTTLE_BACK 2                  // from step 199 (unkA * 2 + 1, from the code), unk2A negated to -180: z on to
                                        // 7680 in 3 game updates, then back to 5635 at steps 399 and 0: 404 VSyncs (the
                                        // one full run), then SHUTTLE_OUT
// Mechanism_DefaultInit_80090FA0 / Mechanism_RidePlatformUpdate_80141494 (Specter's Factory, bns.07D000), the steps of
// STEPPLATFORM_* above, seen in room 0x3C (entry 21, room object 56, a riveted metal platform above an orange floor)
// with Spike placed 100 above it, and again at its far end (he dropped onto it both times). Its partner (unkA,
// entry 22) ran the same states on the same rows (from the code it starts it). In both rides Spike was hurt (0x1D),
// hung from a ledge, was hurt again and ended on the damaging floor below (player states 0x4D and 0x2B to the end of
// each ride).
#define RIDEPLATFORM_AT_START 0         // until he landed on it; again after RIDEPLATFORM_TO_START
#define RIDEPLATFORM_TO_END 1           // 602 VSyncs: z -5120 to 1024, x and y fixed, step counter 0 to 301; he was
                                        // hurt 173 VSyncs in and off it for good 45 VSyncs later
#define RIDEPLATFORM_AT_END 2           // until he was placed above it again, 157 VSyncs
#define RIDEPLATFORM_TO_START 3         // 600 VSyncs back to z -5098 (step counter 301 to 599, then 0), -5120 at
                                        // RIDEPLATFORM_AT_START; he was hurt 78 VSyncs in and off it for good 47 later
// Trick Castle (bns.062800) room 0x31, one run for the five handlers below: the Stun Club put in Spike's hand by a RAM
// write, Spike placed 150 from TouchSwitch entry 0's room object in x and 80 above the floor (he dropped to it), and
// three swings at it, his facing written toward it before each; the first hit it, the other two came during the freeze.
// Spike was never hurt or fallen.
// Mechanism_SlidePairInit_80142840 / _Update_8014296C (entry 1, room objects 34 and 35, watching the switch). Seen in
// RAM only.
#define SLIDEPAIR_WAIT 0                // until the switch read 1
#define SLIDEPAIR_SLIDE 1               // 122 VSyncs from that row: both objects 512 along z (5,824 to 6,336 and 5,376
                                        // to 5,888), its counter 0 to 60 (it ends past unkA, 60, from the code)
#define SLIDEPAIR_RAMP 2                // 42 VSyncs: both objects' unk2E 0 on its first two rows, then 348 down to 120
                                        // (unkE), its counter 0 to 20 (unk10)
#define SLIDEPAIR_DONE 3                // from then on, unk2E 120; from the code also the init's state when the switch
                                        // already reads 1
// Mechanism_SpinRampInit_80142CCC / _Update_80142DB0 (entries 2-4, room objects 29, 25 and 22, watching SlidePair entry
// 1). Seen in RAM only.
#define SPINRAMP_WAIT 0                 // until SlidePair entry 1 went to SLIDEPAIR_RAMP
#define SPINRAMP_RAMP 1                 // 42 VSyncs from that row: unk2E (entries 2 and 3) or unk2C (entry 4, its
                                        // object set running) 0 on the first two rows, then -348 to -120 (unkC -120;
                                        // the sign from the code), its counter 0 to 20 (unkE)
#define SPINRAMP_DONE 2                 // from then on, at -120; from the code also the init's state when the watched
                                        // entry reads 3
// Mechanism_SlideZInit_80142FD8 / _Update_80143068 (entries 5 and 6, room objects 8 and 9, watching the switch). Seen
// in RAM only.
#define SLIDEZ_WAIT 0                   // until the switch read 1
#define SLIDEZ_SLIDE 1                  // 122 VSyncs from that row: z 5,376 to 5,888 (512, unkC), its counter 0 to 60
#define SLIDEZ_DONE 2                   // from then on; from the code also the init's state when the switch reads 1
// Mechanism_EventSeqInit_801432F0 / _Update_80143344 (entry 12, watching the switch).
#define EVENTSEQ_WAIT 0                 // until the switch read 1
#define EVENTSEQ_FIRST_CAM 1            // 240 VSyncs from that row, its counter 0 to 119 (unkA 120): an event camera
                                        // view (seen in game), freeze flags 7
#define EVENTSEQ_SECOND_CAM 2           // 139 VSyncs, its counter 0 to 69 (unkC 70): from its first row SpinStart
                                        // entries 7 and 8 set to 1, the view on a grey carved block on a wooden
                                        // pillar, the block moving along it (seen in game)
#define EVENTSEQ_DONE 3                 // from then on: RiseOnActor entry 9 set 4 -> 5 that row (1 from 66 VSyncs
                                        // later), the view on a round stone tower outside whose wooden door rose out of
                                        // sight (seen in game); the freeze ended 222 VSyncs later. From the code also
                                        // the init's state when the switch reads 1
// The values these room-0x31 handlers read or write on another entry carry that entry's names (from the code; which
// entry each one names is from a load printout of the saved scene, the only room whose table lists them): the inits of
// SlidePair, SlideZ and EventSeq test TouchSwitch entry 0 for TOUCHSWITCH_HIT, SpinRamp tests SlidePair entry 1 for
// SLIDEPAIR_RAMP (update) and SLIDEPAIR_DONE (init), and EventSeq writes SPINSTART_START to entries 7 and 8 and
// DOOR_MOVING to RiseOnActor entry 9 (type 101). The updates' tests read the switch's state into a local, test it for
// TOUCHSWITCH_HIT and then store that local as their own state (their own 1).
// Mechanism_SpinStartInit_80143524 / _Update_80143534 (entries 7 and 8, room objects 23 and 24), started by EventSeq
// above. Seen in RAM only.
#define SPINSTART_IDLE 0                // until EventSeq set it to 1
#define SPINSTART_START 1               // that one row: it moves on at the next update (from the code its object set
                                        // running)
#define SPINSTART_RAMP 2                // 42 VSyncs: unk2C 0 on the first two rows, then -348 to -120 (unk8 -120), its
                                        // counter 0 to 20 (unkA)
#define SPINSTART_DONE 3                // from then on, at -120
// Mechanism_StepLiftUpdate_801446D4 (Trick Castle, bns.062800; init Mechanism_DefaultInit_80090FA0), seen in room 0x32
// (entry 5, room object 7) with Spike placed 100 above it (he dropped onto it and stayed on it to the end, never hurt).
// The shots show him on a stone slab; its motion is seen in RAM only. y grows down.
#define STEPLIFT_IDLE 0                 // until he landed on it; again after the run, 319 VSyncs to the end with him
                                        // still on it (from the code it runs again only after he leaves it)
#define STEPLIFT_RUN 1                  // 958 VSyncs carrying him: y -256 to -4864 (4,608 up, held there 42 VSyncs; his
                                        // x 1,792 to -768), then back down to -319 on its last row, step counter 0 to
                                        // 478; it ends when the counter reaches unkC * 2 + 1 (479, from the code), y
                                        // -298 from then
// Mechanism_StartOnStepInit_80143B14 / _Update_80143B8C (Trick Castle, bns.062800), seen in room 0x2E (entry 8, room
// object 32) with Spike placed 100 above it (he dropped onto it and stayed on it to the end, never hurt). y grows down.
#define STARTONSTEP_WAIT 0              // until he landed on it
#define STARTONSTEP_STARTED 1           // from 2 VSyncs after he landed to the record's end (875 VSyncs): its path run,
                                        // a wooden octagonal platform on chains carrying him (seen in game), y -9728
                                        // down to -6656 (3,072, held 34 VSyncs) and back up, step counter 0 to 359,
                                        // then 0 and round again; from the code nothing in its handler sets it back
// Mechanism_GrowInInit_80144438 / _Update_801444E4 (Trick Castle, bns.062800), seen in room 0x2D (entries 8-10, room
// objects 17-19, watching TouchSwitch entry 7) with the Stun Club put in Spike's hand by a RAM write, Spike placed 150
// from the switch's room object in z and 80 above the floor (he dropped to it), and three swings at it, his facing
// written toward it before each; the first hit it, the other two came during the freeze. Never hurt or fallen.
#define GROWIN_HIDDEN 0                 // until the switch read 1, collision off (flags 0x8001; the model hidden, from
                                        // the code)
#define GROWIN_GROW 1                   // 62 VSyncs from that row, all three: sizeZ 128 on the first two rows, then 4
                                        // up to 128, counter 0 to 30 (unkA), collision on; the event camera on three
                                        // pale steps sticking further out of a stone wall (seen in game), freeze flags
                                        // 7 for 181 VSyncs
#define GROWIN_DONE 2                   // from then on, sizeZ 128; from the code also the init's state when the switch
                                        // reads 1
// Mechanism_Room12BreakableInit_8013E170 / _Update_8013E208 (Cryptic Relics, bns.042800, in room 0x12's table only),
// seen in room 0x12 (entries 0-2, room objects 15-17: three blocks stacked, a stack of cracked teal stone (seen in
// game)) with the Stun Club put in Spike's hand by a RAM write, Spike placed 662 from the blocks' centre in z and 80
// above the floor (he dropped to it), and thirteen swings 30 VSyncs apart, his facing written toward the stack before
// each. Never hurt or fallen. Other code than the main EXE's Breakable (from the code: no attack-word test, its own
// chunks and explosion; it breaks to 2, the main EXE's to 1, BREAKABLE_BROKEN), so it takes the room.
#define ROOM12BREAKABLE_INTACT 0        // each block until its third hit, its counter unk6 3 to 4 to 5 on the first two
                                        // (its mesh stepped, from the code)
#define ROOM12BREAKABLE_BROKEN 2        // on the third hit (the bottom block on row 105, the next 195, the top 285):
                                        // collision off, a white flash and dark pieces flying (seen in game);
                                        // the block above dropped 512 to the floor in 20 VSyncs
// Cryptic Relics (bns.042800) room 0x10, one run for the three handlers below: the Stun Club put in Spike's hand by a
// RAM write, Spike placed 150 from TouchSwitch entry 0's room object in x and 80 above the floor (he dropped to it),
// and three swings at it, his facing written toward it before each; the first hit it. Never hurt or fallen. y grows
// down. From the code the switch triggers SinkBlock entry 3, each SinkBlock the next through unkC, the last (entry 6)
// TriggerRelay entry 2 once sunk, and that one PathChain entry 1.
// Mechanism_SinkBlockInit_8013DE90 / _Update_8013DFAC (entries 3-6, room objects 10-13).
#define SINKBLOCK_WAIT 0                // until the switch read 1 (all four on that row)
#define SINKBLOCK_SINK 1                // 119 VSyncs: y 32 on the first row to 1,920 (down), 32 per game update; green
                                        // crystal spikes sinking out of view (seen in game)
#define SINKBLOCK_SUNK 2                // from then on (unk6 1,952, past unk10 1,920; the model hidden, from the code)
// Mechanism_TriggerRelayInit_8013DD08 / _Update_8013DDD8 (entry 2, room object 14). Seen in RAM only.
#define TRIGGERRELAY_WAIT 0             // until SinkBlock entry 6 went to SINKBLOCK_SUNK
#define TRIGGERRELAY_DONE 2             // from that row, with no 1 between (from the code the trigger sets its
                                        // collision and 2 at once and triggers PathChain entry 1)
// Mechanism_PathChainInit_8013DA34 / _Update_8013DAFC / _Start_8013DC70 (entry 1, room object 9).
#define PATHCHAIN_WAIT 0                // until TriggerRelay went to 2 (its own start needs unkA 1 and a hit, from the
                                        // code; unkA is 0 here)
#define PATHCHAIN_DELAY 1               // 2 VSyncs (until the step counter reaches unkC * 2, from the code; unkC 0)
#define PATHCHAIN_RUN 2                 // 118 VSyncs: step counter 1 to 59, y -128 to -1612 (up); a platform coming up
                                        // from below (seen in game)
#define PATHCHAIN_DONE 3                // at step 60 (unk10 * 2), y -1638 from then
// Mechanism_ShrinkAwayInit_80142154 / _Update_801421E4 (Specter Land, bns.0A3000), seen in room 0x4E (entry 1, room
// object 18, watching FloorSwitch entry 0) with Spike placed inside the switch's box, 30 above the floor (the freeze
// held him there, then he dropped to it). Never hurt or fallen.
#define SHRINKAWAY_WAIT 0               // until the switch read FLOORSWITCH_PRESSED (the row after the placement
                                        // showed)
#define SHRINKAWAY_SHRINK 1             // 91 VSyncs: sizeY 576 down to 13 (unkC 44 game updates, from the code); the
                                        // event camera on a grey hexagonal block under a green cap shrinking down into
                                        // its base (seen in game), freeze flags 7 for 185 VSyncs
#define SHRINKAWAY_GONE 2               // from then on: collision off (flags 0x8001), the block gone, the green cap
                                        // still above the base with a green light between them (seen in game); from
                                        // the code also the init's state when unk14 is set
// Mechanism_TriggerLiftInit_80143DE8 / _Update_80143E54 (Specter Land, bns.0A3000), seen in room 0x52 (entry 2, room
// object 6; FloorSwitch entry 15 sits on it and triggers it) with Spike placed by hand inside the switch's box, 16
// above it, at VSync 10 and placed back at his load position by hand at VSync 600; cookies held at 5, no input, never
// hurt. Seen in RAM only;
// y grows down. From the code main's Mechanism_Trigger_8008FD10 sets 1 when the switch triggers it while reading
// FLOORSWITCH_UP (its press) and 2 otherwise (its release).
#define TRIGGERLIFT_IDLE 0              // at load, unmoved
#define TRIGGERLIFT_RAISE 1             // from the switch's row: up 12 per game update from 2 VSyncs later, 1,536 (y
                                        // -2304 to -3840) in 255 VSyncs, carrying the switch and Spike, then held there
                                        // until he left the switch
#define TRIGGERLIFT_LOWER 2             // from the row the switch read FLOORSWITCH_UP again: down 8 per game update
                                        // from 2 VSyncs later, 1,192 down by the run's end (cut there)
// Mechanism_DefaultInit_80090FA0 / Mechanism_StepRideUpdate_80142FB8 (Specter Land, bns.0A3000), seen in room 0x50
// (entry 22, room object 75) with story byte 3 written 0 by hand at load (it read 5; from the code the update does
// nothing while it is 5) and Spike placed by hand 100 above the object at VSync 10 (he dropped to it); cookies held at
// 5, no input, never hurt, player mode 0 throughout. Seen in RAM only; y grows down.
#define STEPRIDE_WAIT 0                 // until 2 VSyncs after Spike landed on its object
#define STEPRIDE_RIDE 1                 // from then: the object running; from 52 VSyncs in it rose 1,475 (y -3072 to
                                        // -4547) with Spike on it over 155 VSyncs, then its y and the entry's counter
                                        // (at 103) held, and 222 VSyncs later the room changed (what started the change
                                        // not told apart). From the code the object goes back to links only once the
                                        // counter reaches unk8 (239 here), which was not reached
// Mechanism_AppearOnTriggerInit_80141A6C / _Update_80141B4C (Specter Land, bns.0A3000), seen in room 0x52 (entries
// 25-27, room objects 70-72, each watching TouchSwitch entry 24) with the Stun Club put in Spike's hand by hand at
// load, his position held by hand in the air at the switch's y, 150 from it in -x from VSync 10 to 60 and in +x from
// 70 to 120 (held in the air he was in 0x24 at times and in 0x25 for 22 VSyncs from VSync 27; between and after the
// holds he dropped), his facing written toward it and the right stick held up 4 VSyncs at VSyncs 30 and 90 (the first
// made no swing, the second swing hit it), then Spike placed
// back at his load position by hand at VSync 125, where he landed hurt (0x4B for 128 VSyncs; what hurt him not told
// apart); cookies held at 5. Seen in RAM only. 2 keeps its number: no write of 2 found (its case is empty).
#define APPEARONTRIGGER_WAIT 0          // hidden (its model's areaMask 0, the object links only) until the switch read
                                        // TOUCHSWITCH_HIT
#define APPEARONTRIGGER_SHOWN 1         // all three from the switch's row: the model's areaMask 0xFFFF and the object
                                        // running; from the code also the init's state when the switch already reads
                                        // TOUCHSWITCH_HIT, and SE 0x9B plays when the object's step reaches unkE
// Mechanism_DriftPlatformInit_80140E1C / _Update_80140F24 (Specter Land, bns.0A3000), seen in room 0x52 (entry 23,
// room object 46) with no input and the camera held by hand on its path; Spike never moved, hurt or fell. In 1,800
// VSyncs it went 2, 0, 2, 0 ... (six runs of 2, five of 0). DRIFTPLATFORM_PAUSE was seen in a second run with the
// same camera hold, no input, cookies held at 5, and its z slope (unk14) written by hand during a drift so that its
// path met the block at the block's centre in z.
#define DRIFTPLATFORM_DRIFT 0           // x down from 5,696 (four runs of 150 VSyncs ending at x 896; one of 320 that
                                        // passed x 256, started again from 5,568 and ended at 896), its z moving too;
                                        // ended by meeting the block (room object 45) off its centre, from the code; a
                                        // cyan octagonal platform over the clouds (seen in game)
#define DRIFTPLATFORM_PAUSE 1           // after meeting the block at its centre in z: 62 VSyncs at x 832, z -3071
                                        // (seen in RAM; the shots show at most a faint cyan patch by the block's
                                        // near end); then DRIFTPLATFORM_RETURN at 16 per game update (unkE, from the
                                        // code), x 832 to 2,768 when the record ended (cut)
#define DRIFTPLATFORM_RETURN 2          // x back up to 5,632 (from 832 in 152 VSyncs in each of four full runs; the
                                        // first from 1,024 at load, 146; the last cut by the record's end), then
                                        // DRIFTPLATFORM_DRIFT; the platform seen in this state too
// Mechanism_PoweredRideInit_8014281C / _Update_80142908 (entry 32, room object 67) and
// Mechanism_ModelOnTriggerInit_801437B4 / _Update_801438E8 (entries 38-40), Specter Land room 0x52, both watching
// TouchSwitch entry 31. The switch was hit with the Stun Club (put in Spike's hand by a RAM write); Spike was placed
// on the ride 80 above it and 150 from the switch in z (he dropped to it), his facing written toward the switch before
// each of three swings; during the freeze he was placed back at his load position, and later 100 above the ride as
// read then (it was moving down: he fell 351 to it, player states 0x24 then 0x25). Never hurt.
#define POWEREDRIDE_OFF 0               // until the switch read 1
#define POWEREDRIDE_POWER_UP 1          // 399 VSyncs from the switch's row (unkA 199 game updates, from the code); the
                                        // view on a framed portrait, then on a doorway with steps (seen in game);
                                        // freeze flags 7 for 401 VSyncs
#define POWEREDRIDE_READY 3             // 3 VSyncs only: Spike's floor object still read the ride's from before his
                                        // placement (the freeze stops his update), and it went POWEREDRIDE_RIDE one
                                        // row after the freeze ended; from the code it waits for his floor object to
                                        // be the ride's. 2 (nothing in the handler sets it, from the code) keeps its
                                        // number
#define POWEREDRIDE_RIDE 4              // the ride running (flags 2): still for 44 VSyncs, then 10,028 down in 623
                                        // VSyncs, carrying Spike once he was on it, then still at the bottom with him
                                        // on it for 45 VSyncs; an octagonal gold platform with a green top over the
                                        // clouds (seen in game); then the room changed (an iris wipe), so its end was
                                        // not seen
#define MODELONTRIGGER_WAIT 0           // until the switch read 1
#define MODELONTRIGGER_APPLIED 1        // all three from the switch's row; entry 38 (mode 0) set its room object's
                                        // no-collision flag on that row (seen in RAM only; what each model change
                                        // looks like was not told apart)
// Mechanism_ZapBarrierInit_801430B0 / _Update_80143158 (entry 10) and Mechanism_BarrierFlagInit_801423C8 /
// _Update_80142424 (entry 9), Specter Land room 0x54, both watching TouchSwitch entry 8. The switch was hit with the
// Stun Club (put in Spike's hand by a RAM write); Spike placed 150 from it in z and 80 above the floor (he dropped to
// it), his facing written toward it before each of three swings. Never hurt. Room 0x45's barrier is other code
// (Mechanism_Room45ZapBarrier) and keeps its numbers.
#define ZAPBARRIER_ON 0                 // until the switch read 1
#define ZAPBARRIER_FADE 1               // 146 VSyncs (unk6 0 to 72, the 0x48 end test from the code): the view on a
                                        // pink room crossed by an electric barrier of bolts, fewer bolts in the later
                                        // shots (seen in game); freeze flags 7 for 152 VSyncs
#define ZAPBARRIER_OFF 2                // from then on to the record's end
#define BARRIERFLAG_WAIT 0              // until the switch read 1; it was 1 from that row to the record's end, with
                                        // D_800AFB02_barrierFlag 1 on the same row (seen in RAM only)
// Mechanism_RunOnTriggerInit_80141FCC / _Update_8014205C (entry 6, room object 40), Specter Land room 0x55, watching
// TouchSwitch entry 0. The switch was hit by one Stun Club swing (the club put in Spike's hand by a RAM write) with
// Spike's position held by hand 150 from it in z at its height (a RAM hold for 36 VSyncs; player state 0x24 for 10
// VSyncs of it), his facing written toward it; then he was placed back at his load position. Never hurt.
#define RUNONTRIGGER_WAIT 0             // until the switch read 1
#define RUNONTRIGGER_RUN 1              // 236 VSyncs: flags 2 (running), its y 128 down; the view on a metal floor with
                                        // a plate moving in it (seen in game); freeze flags 7 for 181 VSyncs
#define RUNONTRIGGER_STOPPED 2          // flags 1 from then on to the record's end (the stop test is the code's)
// Mechanism_AllOnTriggerInit_80140AA0 / _Update_80140AF0 (entry 10), Specter Land room 0x50, listing FloorSwitch
// entries 5 and 6 (room objects 34 and 35, 1,024 apart in x) and triggering entry 1 (a RiseOnActor). The RC Car was put
// in Spike's hand by a RAM write; Spike was placed 150 short of switch 6 in z and 100 above the floor (he dropped to
// it), R3 pressed by hand called the car out there, and it rolled 184 in +z onto the switch and stopped; Spike was then
// placed 132 above the floor at switch 5 (100 above its top; he fell 132 to it), back at his load position later, and
// above switch 5 again (the same fall). Cookies held at 5. Never hurt, knocked back or grabbed.
#define ALLONTRIGGER_WAIT 0             // until both switches read 1 (switch 6 alone, under the car, for 12 VSyncs);
                                        // again from the row switch 5 read 0 after he was moved off, 163 VSyncs, with
                                        // entry 1 triggered again on that row (back down in 98 VSyncs)
#define ALLONTRIGGER_ALL_ON 1           // from the row both read 1, 241 VSyncs, and 237 to the record's end the second
                                        // time; entry 1 triggered on that row each time: up 1,536 in 98 VSyncs (RAM);
                                        // a patterned panel at the back of the view gone, a dark doorway in its place
                                        // (seen in game; that the panel is entry 1 was not told apart)
// Mechanism_FlagZapBarrierInit_8014247C / _Update_80142508 (entry 16), Specter Land room 0x50, with Spike at his load
// position (no input), cookies held at 5 and the camera held by hand on the barrier's doorway. D_800AFB02_barrierFlag
// (from the code set in the game by room 0x54's Mechanism_BarrierFlag) was written 1 by hand.
#define FLAGZAPBARRIER_ON 0             // until the flag write: a doorway in a purple corridor crossed by jagged
                                        // blue-white lines (seen in game); from the code it puts an attack on Spike
                                        // near it and plays the loop SE_ZAP_BARRIER; in another run, with the flag
                                        // 0, Spike placed by hand at it was hurt at once and pushed back (seen in
                                        // game)
#define FLAGZAPBARRIER_OFF 1            // from the write's row to the record's end: no lines in the doorway (seen in
                                        // game) and room object 29's no-collision flag set on that row; from the code
                                        // the loop SE stopped, and the init's state when the flag is already 1
// Mechanism_GrowOnStepInit_80141C3C / _Update_80141CB4 (entry 15, room object 76), Specter Land room 0x50, with Spike
// placed 100 above its object (he dropped to it), after the switch swings of the EventCamOnTrigger run below. Never
// hurt.
#define GROWONSTEP_IDLE 0               // until 2 VSyncs after he landed on it; after the shrink it stayed 0 with him
                                        // still on it for 501 VSyncs, until he was moved off by hand (from the code it
                                        // does not start again until he has left it)
#define GROWONSTEP_GROW 1               // 62 VSyncs: sizeY 32 up to 3,104, carrying him 3,072 up; a tall green glowing
                                        // octagonal column under him (seen in game)
#define GROWONSTEP_HOLD 2               // 62 VSyncs at 3,104
#define GROWONSTEP_SHRINK 3             // 62 VSyncs back down to 32, him with it, then GROWONSTEP_IDLE (a low green pad
                                        // under him, seen in game)
// Mechanism_EventCamOnTriggerInit_80143CB8 / _Update_80143D08 (entry 24), the same room 0x50 run, watching TouchSwitch
// entry 9, hit with the Stun Club (put in Spike's hand by a RAM write; Spike placed 150 from it in x and 80 above the
// floor, dropping to it; facing written toward it before each of three swings). TV Tower's
// Mechanism_EventCamOnTriggerInit_8013EF2C / _Update_8013EF7C (room 0x43) is the same handler: the same init, and from
// the code an update that starts event camera 3 (this one: 0) and clears unk6. Seen in room 0x43 (entry 28, watching
// TouchSwitch entry 7): the switch hit by one Stun Club swing (the club put in Spike's hand by a RAM write; Spike
// placed 150 from it in x and 80 above the floor, dropping to it and moving 86 in +z as he landed; facing written
// toward it before each of three swings, the second and third, during the freeze, never started; cookies held at 5):
// WAIT until the switch read 1, then 1 to the record's end, freeze flags 7 for 151 VSyncs, the view on a metal room
// with a tiled floor, back behind Spike by 158 VSyncs after the switch's row (seen in game). Its 1 is written from the
// watched entry's state (no literal).
#define EVENTCAMONTRIGGER_WAIT 0        // until the switch read 1
#define EVENTCAMONTRIGGER_STARTED 1     // from the switch's row to the record's end; freeze flags 7 for 241 VSyncs. The
                                        // view on a door in a dark green room, open by the shot 168 VSyncs later, then
                                        // back on Spike by 248 VSyncs after the switch's row (seen in game)
// Mechanism_SinkAndHideInit_8013D19C / _Update_8013D210 (entries 21-22) and Mechanism_ModelSwapInit_8013D31C /
// _Update_8013D3C4 (entries 16-20), TV Tower (bns.082800), seen in room 0x41, all watching TouchSwitch entry 12.
// The switch was hit with the Stun Club (put in Spike's hand by a RAM write); Spike placed 150 from it in z and 80
// above the floor (he dropped to it), his facing written toward it before each of three swings. Never hurt.
#define SINKANDHIDE_WAIT 0              // until the switch read 1
#define SINKANDHIDE_SINK 1              // 172 VSyncs from the switch's row: both room models 1,530 down by its last
                                        // row, 18 per update (the view on a tiled pool, cyan water in it in the earlier
                                        // shots and none 138 VSyncs in, seen in game; that the models are the water
                                        // was not told apart)
#define SINKANDHIDE_HIDDEN 2            // both models hidden (area mask 0, seen in RAM only) to the record's end, moved
                                        // a last 18 (1,548 in all) on the row it was entered
#define MODELSWAP_WAIT 0                // until the switch read 1
#define MODELSWAP_SWAPPED 1             // all five from the switch's row to the record's end; the two with no mesh
                                        // hid their models on that row (seen in RAM only; what each change looks like
                                        // was not told apart). Freeze flags 7 for 181 VSyncs from the same row (which
                                        // entry set them is not shown)
// Mechanism_StopOnTriggerInit_8013D46C / _Update_8013D548 (TV Tower room 0x41, bns.082800), entry 15 (room object 37,
// an area box, kind 9), watching TouchSwitch entry 12, seen in two runs: the Stun Club put in Spike's hand by a RAM
// write, Spike placed 150 from the switch in z and 80 above the floor (he dropped to it) and turned to face it before
// each swing (three in the first run, one in the second); the first swing of each run hit, the other two came while
// the game was frozen and did not run. In the second run he was first placed in its box (at its centre in x / z, 140
// above its y) and, after the hit, placed at the same point again. Never hurt. No other input, cookies held at 5,
// camera not held.
#define STOPONTRIGGER_WAIT 0            // until the switch read 1 (the same row): placed in its box, Spike swam
                                        // (player state 0x46) in blue water, rising 311 in 80 VSyncs (seen in game)
#define STOPONTRIGGER_STOPPED 1         // from the switch's row to the record's end: on that row its box's kind 0x109
                                        // became 9 (from the code the motion bits cleared) and entries 13 and 14's room
                                        // objects lost collision (flag 0x8000 set; flags 0x8002 with the run mode those
                                        // two entries started on the same row). Placed at the same
                                        // point again, Spike fell 1,164 to a metal grating, no water in the shots (seen
                                        // in game). In the event view after the hit the pool's water went down, none
                                        // in the shot 127 rows after the switch's row (which entry lowers it was not
                                        // told apart)
// Mechanism_PathMoverInit_8013E3A4 / _Update_8013E4A8 (Cryptic Relics, bns.042800), seen in room 0x0F (entries
// 11-21), started by TouchSwitch entry 9. The switch was hit with the Stun Club (put in Spike's hand by a RAM write);
// Spike placed 150 from it in z and 80 above the floor (he dropped to it), his facing written toward it before each
// of three swings. Never hurt.
#define PATHMOVER_RUN 1                 // all eleven from the switch's row, 416 VSyncs, flags 2 (running): their
                                        // eleven blocks each went 3,712 down along their paths in 39 VSyncs, one after
                                        // another 20 VSyncs apart, the first from 44 VSyncs after the switch's row and
                                        // the last 200 VSyncs later (seen in RAM only); it ends when the path step
                                        // reaches unkC * 2 (208), from the code
#define PATHMOVER_STOPPED 2             // flags 1 from then on to the record's end; from the code also the init's state
                                        // when unk14 is 1
// Mechanism_ShiftSwitchInit_801402A0 / _Update_80140350 (Specter's Factory, bns.078000), seen in room 0x39 (entry
// 15), hit with the Stun Club (put in Spike's hand by a RAM write; Spike placed 150 from it in z and 80 above the
// floor, dropping to it; facing written toward it before each of three swings). Never hurt.
#define SHIFTSWITCH_WAIT 0              // until a contact on its object (on 2 rows, during the first swing)
#define SHIFTSWITCH_SHIFTED 1           // from the row after: its object 256 along x and entry 12 triggered (0 to 1:
                                        // CARRYLINKED_WAIT to _CARRY) on that row, both to the record's end (seen in
                                        // RAM only)
// Mechanism_CarryLinkedUpdate_80140714 (Specter's Factory, bns.078000; init Mechanism_DefaultInit, so the state starts
// at 0), seen in room 0x39 (entry 12, room object 63, a 512 x 288 x 512 box; unkA 13, the entry it carries, room object
// 62), triggered by the ShiftSwitch above (entry 15). Set up as that run: the Stun Club put in Spike's hand by a RAM
// write at load; Spike placed by hand at VSync 10, 150 from the switch in z and 80 above the floor (he dropped to it in
// 12 VSyncs, player state 0); his facing written toward it and a swing (right stick up, 4 VSyncs) at VSyncs 30, 60 and
// 90, the first swing hitting it. Cookies held at 5; camera not held; player mode 0 on every row. From the code the
// trigger (Mechanism_Trigger_8008FD10, type 25) keeps the object's x / y / z and sets its mode to run, and in
// CARRYLINKED_CARRY the update moves entry unkA's object by the object's move each update (riders too) and plays SE
// 0x9C at steps 0x55 and 0xBD of its counter. Spike was knocked back (PLAYER_STATE_KNOCKED_BACK) once, for 42 VSyncs,
// long after the swings, with no input, the cause not told apart; no other hurt state and no fall.
#define CARRYLINKED_WAIT 0              // until the switch's row (42 VSyncs from load), the object's mode 1, unmoved
#define CARRYLINKED_CARRY 1             // from that row to the record's end (858 VSyncs): the object's mode 2, its
                                        // counter +1 a game update from 0 to 199, then 0 again (a 400-VSync cycle);
                                        // in each cycle the object went down to y -1,666 (1,630 below its load y;
                                        // y grows down), stayed there 56 VSyncs and came back up to -3,295, 1 short
                                        // of its load y (x and z unchanged); room object 62 moved with it, the same
                                        // y offset (2,272) on every row (seen in RAM only).
                                        // From the code also the state the unreferenced Mechanism_CarryLinkedInit
                                        // sets
// Mechanism_OpenPairUpdate_80143A64 (Trick Castle, bns.062800), seen in room 0x32 (entry 6) in the knight fight under
// ZAKO_T3C_STATE_BREAK_APART (zako.h): it read 0 until 182 VSyncs into that state (from the code the knight's defeat
// signal), then 2 to the record's end. 1 (set by that signal and turned into 2 in the same frame, from the code) was
// never read and keeps its number. From the code its init, with unk14 set, moves the same two entries (unk8 / unkA: 3
// and 4 in a load printout of the saved scene) from DOOR_WAIT_AT_REST to DOOR_MOVING and starts in OPENPAIR_OPENED.
// That run's setups: the Stun Club put in Spike's hand by a RAM write at load; his position held by hand 1,500 above
// his load point (player state 0x24) until the knight first entered 1, then at VSync 182 placed back at his load
// point (0x4B, PLAYER_STATE_LAND_HURT, for 128 VSyncs) and held 230 behind the knight along its facing at its y,
// re-set every 5 or 6 VSyncs (0x24 then 0x25 after three of the hits, the hold point following the knight's y up),
// his facing written toward it and the club swung (right stick up, 4 VSyncs) every 24 VSyncs until VSync 1,045; the
// camera held on the knight in its states 2, 6 and 13; cookies held at 5.
#define OPENPAIR_WAIT 0                 // 1,219 VSyncs from load, until the row it went OPENPAIR_OPENED (seen in RAM);
                                        // from the code also the init's state when unk14 is 0
#define OPENPAIR_OPENED 2               // on that row its two SwingDoor entries (3 and 4) went DOOR_WAIT_AT_REST to
                                        // DOOR_MOVING, and 66 VSyncs later DOOR_WAIT_MOVED; the two doors opened
                                        // (seen in game)
// Mechanism_TriggeredTiltInit_8014090C / _Update_801409D8 (Dark Ruins, bns.03E000), seen in room 0x0D (entries 2 and
// 3, which ran on the same rows; from the code a type-36 trigger starts the entry and the next one), started by
// FloorSwitch entry 4. Spike was placed 100 above the switch (he dropped onto it: player state 0x24 for 6 VSyncs, then
// 0x25 for 22), placed back at his load point by hand, then placed above the switch again (the same drop). Never hurt.
#define TRIGGEREDTILT_WAIT 0            // flat (angle 0) until the switch was pressed; it stayed 0 when Spike was moved
                                        // off the switch (from the code only a press starts it)
#define TRIGGEREDTILT_TILT 1            // from the switch's row, 31 and 30 VSyncs: its angle 0 up to 672, 48 per update
                                        // (seen in RAM only)
#define TRIGGEREDTILT_RETURN 3          // 113 and 114 VSyncs: the angle 682 on its first row (clamped to unkA, from the
                                        // code), then back down to 10, 12 per update (seen in RAM only)
// Mechanism_HitBreakInit_8013FC2C / _Update_8013FD2C (Frozen Ocean, bns.04B800), seen in room 0x1D (entry 4, the
// machine), hit with the Stun Club (put in Spike's hand by a RAM write; Spike placed 72 from its box in x and 100
// above the platform, dropping to it; facing written toward it before each of four swings, the last three made while
// the freeze below was on and showing no swing of their own). Never hurt.
#define HITBREAK_INTACT 0               // until a contact on its object, during the first swing
#define HITBREAK_BREAKING 1             // 183 VSyncs from that row: freeze flags 7 from that row, for 302 VSyncs (into
                                        // HITBREAK_BROKEN); the view on the
                                        // machine's panels tumbling apart (seen in game); its linked entry's speed
                                        // (Room1DSpinBar, below) 10, then 5 from its fourth row and 1 less every 34 to
                                        // 36 VSyncs, 0 two rows before HITBREAK_BROKEN (seen in RAM only)
#define HITBREAK_BROKEN 2               // to the record's end
// Mechanism_Room1DSpinBarInit_8014039C / _Update_80140484 (Frozen Ocean, bns.04B800; only in room 0x1D's handler
// table), entry 5, the HitBreak machine's linked entry, in the same run.
#define ROOM1DSPINBAR_SPIN 0            // a long blade turning on the column (seen in game) until its speed read 0
#define ROOM1DSPINBAR_BROKEN 1          // from that row to the record's end: its model hidden (area mask 0, seen in RAM
                                        // only); the blade in pieces flying apart, none left in view 88 VSyncs later
                                        // (seen in game)
// Mechanism_RiseLowerInit_80141DB8 / _Update_80141E44 (Dexter's Island, bns.06B800), seen in room 0x1A (entry 0, a
// box 1,536 high), driven by FloorSwitch entry 1: from the code Mechanism_Trigger moves it 4 -> 5 on a press and to
// 2 on a release. Spike was placed 100 above the switch (he dropped onto it: player state 0x24 for 12 VSyncs, then 0x25
// for 21), placed back at his load point by hand 290 VSyncs later, then above the switch again (0x24 for 8, 0x25 for
// 22). Never hurt. All four seen in RAM only.
#define RISELOWER_DOWN 4                // at rest, until the switch was pressed
#define RISELOWER_RISE 5                // from the switch's row, 96 and 98 VSyncs: its object 1,536 up, 32 per update
#define RISELOWER_UP 1                  // up while Spike stayed on the switch (180 VSyncs; the second run to the
                                        // record's end); its model hidden (area mask 0) on the row it was entered
#define RISELOWER_LOWER 2               // from the row Spike was moved off the switch, 98 VSyncs: back down 1,536, its
                                        // model shown (area mask 0xFFFF) on that row; then RISELOWER_DOWN
// Mechanism_DelayedAppearInit_80140E68 / _Update_80140ED4 (Urban City, bns.073000), seen in room 0x37 (seven of its
// eighteen entries recorded), with Spike left where the scene has him (swimming, never hurt), no input and the camera
// held by hand on a conveyor near them.
#define DELAYEDAPPEAR_WAIT 0            // model hidden (area mask 0); in the five that started in it, 20 to 900 VSyncs
                                        // (each its own delay, unk8, from the code)
#define DELAYEDAPPEAR_SHOWN 1           // to the record's end: on the row it was entered its model shown (area mask
                                        // 0xFFFF) and its box set running (flags 2), the box then moving down its path
                                        // (seen in RAM only); in view, an empty conveyor, then barrels arriving on it
                                        // one after another (seen in game; which barrel is which entry was not told
                                        // apart)
// The boss-room handlers below follow one pattern (from the code): wait for Spike, an intro cutscene, the fight (until
// zako 0's status reads 1; room 0x47: until the entry's fight-over flag is set), then an outro cutscene (room 0x53: an
// exit instead; room 0x57: nothing) and done. A start state of 2 skips the intro. Each was seen with its start
// state set by hand (a story byte written before Spike was moved through the door into the room, or the entry's state
// written at load), and each fight ended by hand: zako 0's status was written 1, or held at 1 for 10 VSyncs (room
// 0x47: the entry's fight-over flag written 1), so no boss was beaten. Cookies held at 5 throughout.
// Mechanism_BossGateInit_8013D000 / _Update_8013D06C (Specter Land room 0x46, bns.092800), entry 0, the gate across
// the arena's entrance. Story byte 8 written 0 (or 2) by hand; Spike placed past the gate line, 140 above the floor
// (he dropped to it: player state 0x24 for 6 VSyncs, then 0x25 for 1,400 while the cutscene ran; 8 and 22 in the run
// with no cutscene).
#define BOSSGATE_WAIT 0                 // until Spike's x passed -0x1BF: 20 VSyncs, ended by the placement
#define BOSSGATE_INTRO 1                // 1,432 VSyncs in both runs: on its first row the gate shown (collision on,
                                        // model shown; seen in RAM only), then cutscene 7: a blue-haired boy on a
                                        // craft in space, then facing Spike in the arena (seen in game)
#define BOSSGATE_WAIT_NO_INTRO 2        // story byte 8 written 2: 20 VSyncs, then on the placement the gate shown and
                                        // BOSSGATE_FIGHT, no cutscene
#define BOSSGATE_FIGHT 3                // 302 VSyncs in the two runs that ended it by hand (zako 0's status written 1;
                                        // 280 to the record's end in the run from 2): a big blue car in the arena (seen
                                        // in game)
#define BOSSGATE_OUTRO 4                // on its first row the gate hidden again (seen in RAM only), then cutscene 8:
                                        // the boy lying beside Spike, then the two face to face (seen in game). With
                                        // no input it still ran at the record's end, 5,746 VSyncs in; with START
                                        // pressed 148 VSyncs in, it ended 35 VSyncs later
#define BOSSGATE_DONE 5                 // to the record's end. The boss was not beaten (its end was written by hand):
                                        // the car still drove in the arena (seen in game) and Spike was knocked down
                                        // four times, the first in BOSSGATE_OUTRO (what hit him was not recorded)
// Mechanism_BossTriggerInit_8014149C / _Update_801414F8 (Specter Land room 0x53, bns.0AB000), entry 2, the arena
// floor. Story byte 2 written 0 (or 4) by hand, or a saved scene that loads it in 2; Spike placed 100 above the floor
// (he dropped onto it).
#define BOSSTRIGGER_WAIT 0              // until Spike stood on the floor: 32 and 33 VSyncs, ended by his landing from
                                        // the placement
#define BOSSTRIGGER_INTRO 1             // cutscene 9: a white-haired monkey in a helmet on a throne (seen in game;
                                        // who he is was not shown). With no input it
                                        // still ran at the record's end, 3,168 VSyncs in; with START pressed 616
                                        // VSyncs in, 651 VSyncs in all
#define BOSSTRIGGER_WAIT_NO_INTRO 2     // the saved scene's start (its story byte 3 read 2; from the code a saved
                                        // BOSSTRIGGER_DONE becomes 2 unless that byte is 5): 32 VSyncs, then, once he
                                        // landed on the floor from the placement, BOSSTRIGGER_FIGHT, no cutscene
#define BOSSTRIGGER_FIGHT 3             // 302 and 203 VSyncs, ended by hand: the fight's targeting view, lock-on marks
                                        // and missiles (seen in game); Spike knocked down twice and once (what hit
                                        // him was not recorded)
#define BOSSTRIGGER_OPEN_EXIT 4         // named from the code: once no cutscene plays it turns the type-3 trigger zone
                                        // into an exit to room 0x56 at Spike's position, then BOSSTRIGGER_DONE. Never
                                        // on a row: with story byte 2 written 4 the entry read 5 on its first row, and
                                        // on that row trigger zone 0 was a zone at Spike's x / z, radius 2,048, leading
                                        // to room 0x56 (seen in RAM only); with Spike not moved from where he arrived,
                                        // room 0x56 loaded 229 VSyncs after that row
#define BOSSTRIGGER_DONE 5              // 166 VSyncs in both runs from 3, after which the entry's slot read other data;
                                        // 98 VSyncs after it began, a story scene (game mode 0x1A) took over (from the
                                        // code the fight's end requests it). From 4: 91 VSyncs, then other data
                                        // while room 0x56 loaded
// Mechanism_Room53StepLiftUpdate_801416D8 (Specter Land room 0x53, bns.0AB000; init Mechanism_DefaultInit_80090FA0),
// entries 0 and 1 (room objects 3 and 8), each seen once with Spike placed 100 above its room object by hand (he
// dropped onto it and stayed on it to the end; not hurt); no input, cookies held at 5. Other code than Trick Castle's
// StepLift (from the code: its run state is 3, and SE 0x9C plays at the start, at two steps and at the end), so it
// takes the room. y grows down.
#define ROOM53STEPLIFT_WAIT 0           // until he landed on it (32 VSyncs); again after the run with him still on it,
                                        // 106 and 146 VSyncs to the record's end (from the code it runs again only
                                        // after he leaves it)
#define ROOM53STEPLIFT_RUN 3            // 1,562 VSyncs (entry 1) and 2,522 (entry 0), from 1 or 2 rows after he
                                        // landed: up 1,536 and 1,024 (and across, 1,843 and 5,056 in x / z), held at
                                        // the top 602 VSyncs in both, then back, carrying him (seen in RAM only); its
                                        // step counter to 780 and 1,260 on its rows, and on the next state's first row
                                        // 781 and 1,261 (unkE * 2 + 1).
                                        // The shots show him on a round platform with a green-lit rim, far from the
                                        // view (entry 1), and on an octagonal platform with a red top (entry 0)
// Mechanism_FightCutscenesInit_80140264 / _Update_80140278 (Specter Land room 0x47, bns.098000), entry 0. Story byte 4
// written 0 (or 2) by hand; Spike placed past z -0x7FF. Never hurt.
#define FIGHTCUTSCENES_WAIT 0           // until Spike's z passed -0x7FF: 20 VSyncs, ended by the placement
#define FIGHTCUTSCENES_INTRO 1          // 1,866 VSyncs, no input in it: cutscene 2, a padlocked cage, the professor,
                                        // Spike at the cage (seen in game); after it Spike stood at another spot (the
                                        // room's entrance 1, from the code)
#define FIGHTCUTSCENES_WAIT_NO_INTRO 2  // story byte 4 written 2: 21 VSyncs, then on the placement
                                        // FIGHTCUTSCENES_FIGHT, no cutscene
#define FIGHTCUTSCENES_FIGHT 3          // named from the code (it waits for the fight-over flag); no fight was seen:
                                        // 302 VSyncs, ended by hand, Spike standing before a padlocked barred gate,
                                        // no enemy in view (seen in game), until the entry's fight-over flag (unkE)
                                        // was written 1, 300 VSyncs in
#define FIGHTCUTSCENES_OUTRO 4          // cutscene 3, the professor (seen in game); START pressed 148 VSyncs in, 183
                                        // VSyncs in all
#define FIGHTCUTSCENES_DONE 5           // to the record's end
// Mechanism_BreakAwayInit_801403CC / _Update_801403DC (Specter Land room 0x47, bns.098000), entry 1 (room object 0,
// under type 0x56), seen in two runs of a fight scene (entry 0 in FIGHTCUTSCENES_FIGHT) with its state written by
// hand, not by the fight: 1 at VSync 60 (from the code type 0x56's defeat sends it), and in one run 2 at VSync 400,
// Spike placed by hand the same VSync 1,531 from the point its code tests (1,528 in z; he dropped 100 to the floor).
// The camera held at a fixed point looking at it, no input, cookies held at 5; never hurt.
#define BREAKAWAY_WAIT 0                // until the write, 60 VSyncs
#define BREAKAWAY_BREAK 1               // written by hand: on one row in one run (in the other the update had already
                                        // run), then BREAKAWAY_DONE with its room object's collision off and its
                                        // model hidden (seen in RAM only); grey panels with red markings tumbled
                                        // through the view in the shots from 23 to 79 rows after the write showed
                                        // (seen in game)
#define BREAKAWAY_RESTORE 2             // written by hand, never on a row: with Spike near (from the code within 0x9D0
                                        // of (0, -0xA00, 0xD00) and no higher than y -0xC2F), on the row it showed its
                                        // room object's collision was back on, its model shown (area mask 0xFFFF) and
                                        // the state BREAKAWAY_DONE (seen in RAM only)
#define BREAKAWAY_DONE 3                // to the record's end in both runs
// From the code the update does nothing while the room's entry 0 reads FIGHTCUTSCENES_DONE (room 0x47's entry 0 is the
// FightCutscenes entry) or in game mode 0x13. In the type 0x39 death run (zako.h; lives written
// by hand, no state written) it went BREAKAWAY_WAIT -> BREAKAWAY_BREAK (one row, 64 VSyncs after the
// 0x56's life read 0) -> BREAKAWAY_DONE (seen in RAM only).
// Mechanism_Room55SwapModelInit_80143600 / _Update_8014369C (Specter Land room 0x55, bns.0A3000), entries 9-14, each
// watching TouchSwitch entry 1. The saved scene has story byte 13 at 5, so the init leaves them in
// ROOM55SWAPMODEL_DONE; their states were written 0 by hand. The Stun Club was put in Spike's hand by a RAM write; he
// was placed 150 from the switch in x (he dropped 80 to the floor) and turned to face it by a RAM write before each of
// three swings, the first of which hit; cookies held at 5, the camera held. Never hurt. From the code, entering
// ROOM55SWAPMODEL_COUNTDOWN binds a model to another mesh and starts loop SE 0xB9 for 300 game updates, fading it over
// the last 90 with the BGM started at 90; here the models already had those meshes (the init's done path), so no change
// showed, and the shots show only a red panel behind a grey lattice frame turning blue between the shots before and
// after the hit.
#define ROOM55SWAPMODEL_WAIT 0          // written by hand: held until the switch read 1, 61 VSyncs
#define ROOM55SWAPMODEL_COUNTDOWN 1     // on the switch's row: 602 VSyncs, its timer (unk6) 300 down to 0, one per game
                                        // update (seen in RAM only)
#define ROOM55SWAPMODEL_DONE 2          // on the row the timer read -1, to the record's end; also the init's state when
                                        // the switch is already set or story byte 13 is 5 (from the code)
// Mechanism_StateFromArgInit_80143D80 / Mechanism_FinishOnTriggerUpdate_80143D94 (Specter Land room 0x55, bns.0A3000),
// entry 15, watching TouchSwitch entry 1. It starts in the state its room data gives (5 here); in the same run as
// ROOM55SWAPMODEL_* its state was written 0 by hand. Seen in RAM only.
#define FINISHONTRIGGER_WAIT 0          // written by hand: held until the switch read 1, 61 VSyncs
#define FINISHONTRIGGER_DONE 5          // on the switch's row, to the record's end; its state at load in the saved
                                        // scene
// Mechanism_EnableOnCrossXInit_80142D9C / _Update_80142EA0 (Specter Land room 0x55, bns.0A3000), entry 7. The saved
// scene has story byte 13 at 5, so the init leaves it in ENABLEONCROSSX_DONE; its state was written 0 by hand with
// Spike at his load point (x -3072), and 190 VSyncs later he was placed at (2358, -3664, 1024) by hand; no input,
// cookies held at 5, the camera not held. Never hurt. From the code it then sets entry unkC to 0 (entry 8, already 0
// here) and starts event camera unkA - 1.
#define ENABLEONCROSSX_WAIT 0           // written by hand: held while Spike's x was below 0, 191 VSyncs
#define ENABLEONCROSSX_DONE 2           // on the row after the placement showed, to the record's end: freeze flags 5
                                        // (Spike and the zako, from the code) for 513 VSyncs, Spike held in the air
                                        // where he was placed (he dropped 80 to the floor after), other views of the
                                        // room (seen)
// Its watched entry (unk8) is room 0x55's TouchSwitch entry 1, tested for TOUCHSWITCH_HIT (a load printout; its table
// is that room's only). Its unkC entry 8 runs the empty handler (EmptyInit / EmptyUpdate), which reads no state, so
// the 3 and 0 it writes there stay numbers.
// Mechanism_WobbleOnHitInit_8013EFA0 / _Update_8013EFB0 (The Great Wall room 0x29, bns.05D800), entry 0 (room object
// 10, model 28). The Stun Club was put in Spike's hand by a RAM write; his position was held by a RAM hold 376 from the
// object's centre in z, at three heights in turn (338, 284 and 394 below its y), each for 60 VSyncs, with one swing
// facing it (facing written) in each hold; all three swings hit. After the last hold he fell (0x24) and landed (0x25).
// Cookies held at 5, the camera held. Never hurt.
#define WOBBLEONHIT_STILL 0             // at load and between the hits
#define WOBBLEONHIT_WOBBLE 1            // from 2 VSyncs after each hit: 62 VSyncs (from the code its unkA timer,
                                        // 30), the model turning back and forth about x up to about 39 degrees, less
                                        // each swing (its matrix, seen in RAM); a white flash and a pale ring at a
                                        // round disc in a frame (seen)
// Mechanism_DefaultInit_80090FA0 / Mechanism_Room33WobbleOnHitUpdate_80143FA8 (Trick Castle room 0x33, bns.062800),
// entry 8 (room object 12, models 91 and 92). The Stun Club was put in Spike's hand by a RAM write; he was placed 376
// from the object's centre in z, 100 above the floor (he dropped to it), and jumped (R1) with a swing facing it
// (facing written) 2 VSyncs later, three times: the first jump did not run (he was still landing; its swing ran on the
// floor, no contact), the second hit, the third did not run: he had been hit and staggered (PLAYER_STATE_STAGGER, 44
// VSyncs, pushed 259 across the floor; what hit him was not told apart). Cookies held at 5, the camera held. No other
// hurt.
#define ROOM33WOBBLEONHIT_STILL 0       // at load, and again after the wobble to the record's end
#define ROOM33WOBBLEONHIT_WOBBLE 1      // from 2 VSyncs after the hit: 184 VSyncs (from the code its unkA timer,
                                        // 91), two golden bell-shaped objects swinging (seen), each model up to
                                        // about 40 degrees about x (its matrix, seen in RAM), the two the opposite way
                                        // (from the code)
// Mechanism_BossEventInit_8013D000 / _Update_8013D014 (TV Tower room 0x44, bns.08A800), entry 1. Story byte 0 written
// 0 (or 2) by hand; Spike placed past z -0x7FF, 100 above the deck. Never hurt.
#define BOSSEVENT_WAIT 0                // until Spike's z passed -0x7FF: 21 VSyncs, ended by the placement
#define BOSSEVENT_INTRO 1               // cutscene 0: the professor and a girl tied up, a blue-haired boy, a
                                        // white-haired monkey in a helmet on a throne (seen in game). With no input it
                                        // still ran at the record's end,
                                        // 2,179 VSyncs in; with START pressed 628 VSyncs in, 664 VSyncs in all
#define BOSSEVENT_WAIT_NO_INTRO 2       // story byte 0 written 2: 21 VSyncs, then on the placement BOSSEVENT_FIGHT, no
                                        // cutscene
#define BOSSEVENT_FIGHT 3               // 302 VSyncs, ended by hand: a flying machine above the deck (seen in game)
#define BOSSEVENT_OUTRO 4               // cutscene 1 (seen in game); START pressed 128 VSyncs in, 163 VSyncs in all
#define BOSSEVENT_DONE 5                // to the record's end: from 41 VSyncs in, player modes 9 then 13, and Spike in
                                        // a pose with sparkles (seen in game; from the code a stage-clear transition)
// Mechanism_BossStartInit_80142B40 / _Update_80142B54 (Final Get room 0x57, bns.0BC000), entry 0, with its state
// written 0 (or 2) by hand at load (the scene's story byte 12 read 5). Spike not moved, never hurt.
#define BOSSSTART_WAIT 0                // one row (from the code it waits for play to have started and for Spike's
                                        // state flags; it moved on after that row)
#define BOSSSTART_INTRO 1               // cutscene 0xD: a white-haired monkey in a helmet on a throne in space, then
                                        // Spike (seen in game); START
                                        // pressed 628 VSyncs in, 663 VSyncs in all
#define BOSSSTART_WAIT_NO_INTRO 2       // written 2: one row, then BOSSSTART_FIGHT, no cutscene
#define BOSSSTART_FIGHT 3               // named from the code (it starts the boss); no boss was seen: 302 VSyncs,
                                        // ended by hand, Spike alone on the deck (seen in game; from the code the
                                        // boss is off once story byte 12 is 5, as it was here)
#define BOSSSTART_DONE 5                // to the record's end, from the row after zako 0's status (held by hand)
                                        // first read 1. 4 shares 5's code and stays a number
// Mechanism_ProgressCutsceneInit_8013D000 / _Update_8013D0FC (Specter Land room 0x45, bns.092000), entry 0, seen once
// with its state written 0 by hand at load (it loads in 5, its unk8; story bytes 4, 5 and 8 read 5). Spike not moved,
// never hurt; cookies held at 5. 2 and 4 share 3's code and stay numbers.
#define PROGRESSCUTSCENE_WAIT 0         // one row: from the code it waits for story bytes 4 and 5 and for Spike's
                                        // state flags, then requests cutscene 6
#define PROGRESSCUTSCENE_CUTSCENE 1     // cutscene 6, 1,587 VSyncs, no input: Spike in the park, a door, a fountain
                                        // with a stone figure, an open double door (seen in game)
#define PROGRESSCUTSCENE_WAIT_STORY 3   // two rows: from the code it waits for story byte 8, then triggers entries
                                        // unkE and unk10
#define PROGRESSCUTSCENE_DONE 5         // to the record's end (8 VSyncs); from the code also the init's state when
                                        // unk8 is 5
// Mechanism_Room45ZapBarrierInit_8013D308 / _Update_8013D388 (Specter Land room 0x45, bns.092000), entry 3, watching
// entry 0 (the ProgressCutscene above). Seen in RAM once in the same scene: at load entry 0's state written 0 by hand
// (it read 5), the barrier's state written 0 by hand (it read 1) and its unk16 (the loop SE's handle) written -1 by
// hand, so that no SE was started or stopped (from the code both SE calls return at once for a negative handle).
// Spike not moved, never hurt; no input; cookies held at 5. From the code the init picks 1 when entry unk8 is already
// in state 2 or above, else 0 and starts the loop SE.
#define ROOM45ZAPBARRIER_ACTIVE 0       // written by hand once; it read 0 for 1,589 VSyncs while entry 0 read below 2
                                        // (seen in RAM; entry 0 ran its cutscene). From the code: bolts drawn at x
                                        // 0xD80 between z -0x300 and -0x700, the SE placed there, and a shape that
                                        // pushes Spike away (attack 0x401) while he is within 0x100 of x 0xD80 and
                                        // 0x200 of z -0x500
#define ROOM45ZAPBARRIER_OFF 1          // on the row entry 0 read 3, to the record's end (seen in RAM); from the code
                                        // it stops the SE and does nothing more
// Mechanism_RaceGoalInit_8013D000 / _Update_8013D010 (Buzz Attack, bns.0C2000; rooms 0x13 and 0x24), seen in room
// 0x13 (entry 2, a box 768 either side of its centre in x and z) in two runs: Spike placed at its centre by hand once
// during the start countdown, and once after the rival, Buzz (the game's text at the end), had run into it with Spike
// left at the start. Spike not hurt; cookies held at 5.
#define RACEGOAL_WAIT 0                 // until Spike or a racer (monkey slot in state 4) is in the box
#define RACEGOAL_WON 1                  // from the row after the placement to the record's end: Spike in a pose with
                                        // sparkles, then he leapt up out of view (player modes 9 then 13; seen in game;
                                        // from the code a stage-clear transition). He was placed there before the race
                                        // started
#define RACEGOAL_RIVAL_FIRST 2          // Buzz (monkey slot 0) ran into the box first, 3,788 VSyncs after the start:
                                        // 48 VSyncs, ended by the placement
#define RACEGOAL_LOST 3                 // the row Spike's placement showed, to the record's end: the screen black, then
                                        // Buzz alone and the words "Buzz wins!" (seen in game)
// Mechanism_RideTripInit_80140AC4 / _Update_80140D18 (Specter Land room 0x48, bns.09C000), entry 0, the ride's car,
// seen twice. Once boarded in this room: Spike placed 100 above it by hand (he dropped onto it; not hurt); no input,
// cookies held at 5. Once arriving: the ride from room 0x4C (see RIDEMOUNT_*) entered this room by entrance 3 (from
// the code its init then starts the car already riding); Spike there walked off the car with the stick, no other
// input, and dropped 224 to the floor (not hurt); cookies held at 5.
#define RIDETRIP_WAIT 0                 // until he stood on the car; arriving, from two rows after he left the car to
                                        // the record's end
#define RIDETRIP_BOARDING 1             // 66 VSyncs from two rows after he landed on it (player mode 2 from its first
                                        // row): its counter 0 to 32, one a game update, 33 on the next state's first
                                        // row (seen in RAM only)
#define RIDETRIP_RIDING 2               // Spike in the car on its rails (seen in game): boarded, 194 VSyncs until the
                                        // room changed (its tables then read other data); arriving, from the room's
                                        // first row, 262 VSyncs, the car 4,236 along z and 575 in x
#define RIDETRIP_STOPPED 3              // the car at its end node (path node 158; from the code start node + unkA),
                                        // Spike out of ride mode (player mode 0) standing in it at a platform (seen in
                                        // game): 116 VSyncs; RIDETRIP_WAIT from two rows after he stepped off
// Mechanism_SegmentLiftUpdate_8014164C (The Great Wall room 0x2C, bns.05D800), entry 4, a grip on a slanted beam, seen
// in three runs with Spike placed 100 above it by hand: he caught it and hung from it (player mode 6, player states
// 0x3D and 0x3E). Cookies held at 5, never hurt. Two runs had no input (in the second, two later placements did not
// free him: he was drawn back to the grip over the next 26 and 16 VSyncs). In the third the jump button was
// pressed five times from the top: the first let him go, and he jumped and caught the grip again; the second let him
// go and he dropped to a walkway (player states 0x35, 0x36, 0x37); the last three were jumps on the walkway.
#define SEGMENTLIFT_WAIT 0              // until he hung from it (one row after player mode 6); in the third run again
                                        // from the end of SEGMENTLIFT_RUN_BACK to the record's end
#define SEGMENTLIFT_RUN 1               // 802 VSyncs in all three runs: it carried him up the beam (seen in game); it
                                        // rose 2,848, he 2,789, and he moved 5,685 along z
#define SEGMENTLIFT_AT_END 2            // at the top, he still hanging from it, to the record's end in two runs; in the
                                        // third 106 VSyncs, until the row after he caught it again
#define SEGMENTLIFT_RUN_BACK 3          // 800 VSyncs: back down the beam, 2,784 in y (to 64 short of its start); he
                                        // hung from it for its first 53 VSyncs (seen in game), then it went on
                                        // without him (seen in RAM only)
// Mechanism_ZoneChainOffInit_80140564 / _Update_80140574 (Specter Land room 0x47, bns.098000), entry 2, a zone 2,512
// round its centre in x and z, seen in RAM only with Spike placed 1,500 from its centre (he dropped 140 to the floor)
// and 300 VSyncs later placed back at his start; no input, cookies held at 5, not hurt.
#define ZONECHAINOFF_OUTSIDE 0          // he outside the zone; the chain's room objects with collision
#define ZONECHAINOFF_INSIDE 1           // from the row the placement showed: five of the chain's room objects (from the
                                        // code all of them) set without collision (flags 0x8001) on that row, and back
                                        // to 0x1 with ZONECHAINOFF_OUTSIDE on the row he was placed outside
// Mechanism_Room0ESlideZInit_80140B50 / _Update_80140BF4 (Dark Ruins room 0x0E, bns.03E000), entry 17, seen once while
// Spike cleared the type-0x20 stack: the Stun Club put in his hand by a RAM write, Spike placed beside the lowest live
// segment and turned to face it before each swing (every 30 VSyncs; swings stopped with the hold), the camera held on
// the stack until 6 VSyncs after this entry left 0; cookies held at 5. He was knocked down seven times and was in
// player state 0x24 for 2 VSyncs three times (what hit him was not recorded). From the code the 0x20 starts it, with
// an event camera, once no segment is left.
#define ROOM0ESLIDEZ_WAIT 0             // 1,683 VSyncs; it left 0 on the row the 0x20 left
                                        // ZAKO_T20_STATE_STACK_KNOCKOUT
#define ROOM0ESLIDEZ_SLIDE 1            // 60 VSyncs: its offset in z 17 to 510 on its rows, 17 a game update; in the
                                        // event view a golden block in an alcove coming forward (seen in game)
#define ROOM0ESLIDEZ_DONE 2             // offset 512 (sizeZ * 2, from the code), to the record's end (257 VSyncs); the
                                        // view went dark from 126 VSyncs in and was black from 146
// Mechanism_RideMountInit_8014119C / _Update_801411E8 (Specter Land room 0x4C, bns.09C000), entry 0, the ride's car,
// seen in two runs with Spike placed 100 above it by hand (he dropped onto it; not hurt); no input in this room,
// cookies held at 5. From the code it has no stop: the ride left the room by a trigger zone into room 0x48 (see
// RIDETRIP_*).
#define RIDEMOUNT_WAIT 0                // until he stood on the car
#define RIDEMOUNT_BOARDING 1            // 65 VSyncs in both runs, from two rows after he landed on it (player mode 2
                                        // from its first row): its counter 0 to 32, one a game update, 33 on the next
                                        // state's first row (seen in RAM only)
#define RIDEMOUNT_RIDING 2              // Spike in the car before a red door (seen in game), 102 VSyncs in both runs,
                                        // until the room's data was replaced on the way to room 0x48
// Mechanism_RideArriveInit_80140F30 / _Update_80140FE0 (Specter Land room 0x4B, bns.09C000), entry 13, the ride's car
// (room object 57), seen once in a saved scene that loads with the car stopped and Spike standing in it. No placement;
// the left stick held up for 60 VSyncs: he stepped off, was back on the car's rear as it started, then walked off it
// and dropped 640 to a walkway beside the track (not hurt). Cookies held at 5. 0 is named from a second run (below);
// 2 (an empty case; nothing in the overlay sets it, from the code) stays a number.
#define RIDEARRIVE_STOPPED 1            // at load, a white cart with red and blue stripes stopped on a red track, Spike
                                        // standing in it (seen in game), until two rows after he stepped off: 57 VSyncs
#define RIDEARRIVE_RUN_EMPTY 3          // 139 VSyncs, its room object running (mode 2), its counter 79 to 148 on its
                                        // rows: the cart went on along the track and out of view (seen in game)
#define RIDEARRIVE_FADE 4               // from the row the counter read 149 (unkA): 120 VSyncs, its timer 60 to 1, one
                                        // a game update; from the code its model hidden and its loop sounds fading;
                                        // seen in RAM only
#define RIDEARRIVE_DONE 5               // to the record's end; from the code also the init's state at a non-zero
                                        // entrance
// A second run of the same scene: at VSync 10, written by hand, the entry's state 0 and the car's room object's counter
// (unk32) 59 (it read 79), ride mode (unk36) 0 (it read 3) and flags' mode 2 (it read 1). No input, cookies held at 5,
// camera not held, Spike not placed by hand. Never hurt (player state 0 and player mode 0 on every row). The path node
// (unk22) was not written back, so the car ran on from node 79, where it had stopped at load, and stopped at node 99:
// 20 path nodes past the game's own stop point.
#define RIDEARRIVE_ARRIVING 0           // 37 VSyncs: the car ran on along its path from its stop (its node and
                                        // counter +1 a game update, the counter 60 to 78 on these rows), 1,227 in +x
                                        // (net), y and z unchanged, Spike carried with no input (his x the car's on
                                        // every row, his y the car's y, his z 320 off its z on most rows); then
                                        // RIDEARRIVE_STOPPED on the row the counter read 79 (unk8), the car 61
                                        // further in +x, its ride mode 3 and flags' mode 1, and Spike at its x / z
                                        // and its y less its height (seen in RAM only). From the code also the init's
                                        // state at entrance 0
// Mechanism_ZoneModelSwapUpdate_8013D2A0 (Specter Land room 0x46, bns.092800), entries 1 and 2 (room models 128 and
// 118), a box 928 either side of x 1,568, 256 of y -2,560 and 448 of z -3,520 (from the code), seen once: Spike placed
// by hand at the box's centre in x and z, 140 above its centre (he dropped to the floor; not hurt), and 270 VSyncs
// later placed back at his start. No input, cookies held at 5. Both entries changed on the same rows.
#define ZONEMODELSWAP_OUTSIDE 0         // until the placement showed, and again from the row he was placed back; after
                                        // that, a red floor pad, the upper row of three lights lit red and the lower
                                        // row dark (seen in game)
#define ZONEMODELSWAP_INSIDE 1          // 270 VSyncs: Spike standing on the pad, now green, the lower row lit green and
                                        // the upper dark (seen in game)
// Mechanism_GeneratorTriggerUpdate_80141D38 (Dexter's Island room 0x18, bns.06B800; init Mechanism_DefaultInit), entry
// 3, watching TouchSwitch entry 2, seen once: the Stun Club put in Spike's hand by a RAM write at load; Spike placed
// 250 from the switch in x and 100 above its base at VSync 20 (player state 0x24 for 27 VSyncs, 0x25 for 26, dropping
// 446 to the floor; not hurt); his facing written toward the switch before each of four swings 30 VSyncs apart from
// VSync 80 (right stick up, 4 VSyncs). The first hit the switch; the other three came while Spike was frozen and
// started no new swing state. Cookies held at 5; camera not held.
#define GENERATORTRIGGER_WAIT 0         // until the switch read TOUCHSWITCH_HIT: 96 VSyncs from load; on that row it
                                        // read 1 (the switch's value, copied), to the record's end, and the zako
                                        // generator trigger (D_800E78A2_zakoGenTrigger) went 0 -> 1 (seen in RAM only)
// Mechanism_Room18TriggerCamInit_80141BE4 / _Update_80141C38 (Dexter's Island room 0x18, bns.06B800), entry 7, watching
// TouchSwitch entry 2, seen once: the Stun Club put in Spike's hand by a RAM write, Spike placed 250 from the switch in
// x and 100 above its base (he dropped 452 to the floor; not hurt), turned to face it before each of four swings 30
// VSyncs apart from VSync 80. The first hit the switch; the other three came while Spike was frozen and did not
// run. Cookies held at 5. A different handler from TV Tower's TriggerCamSE.
#define ROOM18TRIGGERCAM_WAIT 0         // until the switch read 1 (the same row)
#define ROOM18TRIGGERCAM_RUN 1          // 176 VSyncs, Spike and the monkeys frozen (freeze flags 3), its counter 0 to
                                        // 88 on its rows: an event view of a water channel, a green grate over it
                                        // rising, and a brown dome-shaped creature with a pale face floating out under
                                        // it toward the view (seen in game); from the code SE 0x74 and loop SE 0x7C
#define ROOM18TRIGGERCAM_DONE 2         // from the row the counter read 89 to the record's end; the freeze ended 3 rows
                                        // later, and the next shots show the view back near Spike, through a wooden
                                        // lattice (seen in game)
// Mechanism_TiltOnceInit_80140FF4 / _Update_80141084 (Urban City room 0x36, bns.073000), entry 5, seen once with
// Spike placed 100 above floor switch entry 6 by hand (he dropped onto it; not hurt); no input, cookies held at 5.
// From the code the switch (Mechanism_Trigger, type 31) sets it 1 when both read 0. Seen in RAM only: room model 76's
// matrix (the shots do not show the tilt).
#define TILTONCE_WAIT 0                 // until the switch went down (the same row)
#define TILTONCE_TILT 1                 // 64 VSyncs: the angle 0 to 672 by 24 a game update (one 9-row pause at 288),
                                        // the model turning about x
#define TILTONCE_TILTED 2               // the angle 682 (unkA, about 60 degrees) to the record's end
// Mechanism_BreakOnTriggerInit_80141240 / _Update_801412C4 (The Great Wall room 0x2A, bns.05D800), entry 10, room
// object 23, watching entry 1 (a TouchSwitch). Seen in two runs: the Stun Club put in Spike's hand by a RAM write,
// Spike placed 100 above the switch's room object, 150 from it in x (he dropped 612 to the floor; not hurt), turned
// to face it before each swing (swings 30 VSyncs apart: five from VSync 60, of which the first came while he was
// still landing and did not run, and three from 90), the second run with the camera held on room object 23; cookies
// held at 5. The swing at VSync 90 hit the switch in both. From the code init sets 1 when unkA is not 0.
#define BREAKONTRIGGER_WHOLE 0          // until the switch read 1
#define BREAKONTRIGGER_BROKEN 1         // from the switch's row to the record's end: no collision, model hidden; a
                                        // brown block at the end of a rope bridge burst into pieces that fell away and
                                        // was gone (seen in game)
// Mechanism_RideObstacleInit_801415D4 / _Update_801415E0 (Specter Land rooms 0x49 and 0x4A, bns.09C000), one entry an
// obstacle on the ride's track. Seen in both rooms with no input and no setup (cookies not held): Spike rode from the
// load and the car hit each obstacle it reached. In room 0x49 (all seven recorded) he had 5 cookies, each hit took
// one and the entry stayed 0, and the fifth hit took the last; in room 0x4A the crash also came at the fifth obstacle
// left in place (cookies not recorded there).
#define RIDEOBSTACLE_ACTIVE 0           // on the track
#define RIDEOBSTACLE_CRASH 1            // from the hit that took the last cookie: 62 and 63 VSyncs, the car tumbling
                                        // over and upside down in explosions (seen in game in room 0x49)
#define RIDEOBSTACLE_AFTER_CRASH 2      // 303 and 309 VSyncs, the explosions going on as the screen went black (seen in
                                        // game in room 0x49), until the room restarted
#define RIDEOBSTACLE_REMOVED 3          // room 0x4A only, set at the room's load for four of its 14 obstacles (from the
                                        // code at random; entries 1, 4, 9 and 14 both times the room loaded); seen in
                                        // RAM only
// Mechanism_RaiseTiltInit_801400A4 / _Update_801400B8 (The Great Wall room 0x29, bns.05D800), entries 10-13, each
// turning a room model about z, not told apart in the shots: seen in RAM only, in one run in which the room's monkeys
// ran about (a scene made with the room's saved monkey states and the stage's caught count written 0 by hand; the Time
// Net put in Spike's hand by a RAM write, Spike placed twice at fixed points and six times beside a monkey, turned to
// face it, with a net swing each time; none caught). After the first placement he went into
// player state 0x22, the death state, and the room restarted (he was back at his start 359 VSyncs later); he was hurt
// three times later on (player state 0x4B, 128 VSyncs each; what hurt him was not recorded); cookies held at 5. All
// cycles came after the restart: 15 full and one cut by the record's end, each begun with a monkey 76 to 381 from the
// model in x/z (from the code a monkey path node signals it, Mechanism_Signal command 1).
#define RAISETILT_LOWER 2               // 20 VSyncs every time: from 1194 (0x4AA, about 105 degrees) back down by 128 a
                                        // game update to 42
#define RAISETILT_REST 4                // at the room's load and between cycles, the angle 0
#define RAISETILT_RAISE 5               // 19 VSyncs every full cycle: the angle up from 0 by 128 a game update to 1152
                                        // (clamped to 1194 on RAISETILT_LOWER's first row)

// Mechanism_TipUpInit_801408E0 / _Update_801409F8 (Urban City room 0x35, bns.073000), entry 3: an eight-sided plate
// (a face drawn on it) lying over a dark hole turns up on edge (seen in game, with the camera held on it by hand) once
// the entry it watches (unk12: entry 0, a CaughtTrigger) has fired. Its saved scene loads it already up, so it was
// set back by hand at load: its state 4 and angle 0, its room object's x / sizeX / sizeY put back to the init's
// starting values (from the code), and the CaughtTrigger's fired flag 0 with its threshold 5 (above its count of 4);
// 60 VSyncs later the threshold was written back to 3 by hand and the trigger fired by its own code. The plate was
// drawn standing until the turn began (its matrix is left from the load; state 4 does not set it). Cookies 5 (not
// held); no input; Spike not placed, not hurt, player mode 0 on every row.
#define TIPUP_UP 1                      // from the code also the init's value when the watched entry has already fired:
                                        // after the turn, the angle 1024 and the object a wall 128 wide and 896 tall,
                                        // to the record's end; the plate drawn standing (seen in game)
#define TIPUP_WAIT 4                    // the init's value while the watched entry has not fired; 61 VSyncs here, until
                                        // the trigger fired (the same row)
#define TIPUP_TURN 5                    // 66 VSyncs: the angle 0 to 1024 by 32 a game update; the plate drawn rising
                                        // from flat over the hole (seen in game); from the code SE 0xB7 at angle 96

// Mechanism_BossRoomInit_801436A8 / _Update_801437E8 (Trick Castle room 0x30, bns.062800), entry 1: the boss room's
// event. Room 0x30 reached by the game's own room change from room 0x2D, its scripted exit zone written open by hand
// (type 0, what the room's own code writes once its slide is done) and Spike placed in it, with progress byte 1
// written 0 by hand (the save had the stage cleared); in room 0x30 Spike placed 100 above the floor past z 0x40 (he
// dropped to it), START pressed twice during the cutscene, and the boss's defeat forced (its life written 0 and its
// damage bit set by hand as it began its wind-up); cookies held at 5; the camera not held. Spike was never hurt. Its
// state at load is its unk8, which the room's load fills from progress byte 1 (from the code; 0 here, 2 in the run for
// BOSSROOM_INTRO_SEEN). In Time Attack (from the code) the update does nothing and the init opens entry unkC (4 to 5),
// hides its object and starts in BOSSROOM_DONE. Entry unkC is RiseOnActor entry 0 (type 101; a load printout of the
// saved scene), so the 4 and 5 it tests and writes there are DOOR_WAIT_AT_REST and DOOR_MOVING (from the code; an init
// that starts in BOSSROOM_DONE writes its own 5 there, the same value).
#define BOSSROOM_WAIT 0                 // from the arrival until Spike was past z 0x40 (the game update after his
                                        // placement)
#define BOSSROOM_CUTSCENE 1             // 93 VSyncs: cutscene 0xC (a red-and-grey craft with two rotors over the
                                        // walkway, seen in game); Spike's z went from 1,760 to 576 in one VSync, just
                                        // after the second START (what set it was not told apart); from the code the
                                        // BGM stopped. Left the game update after the cutscene ended
#define BOSSROOM_INTRO_SEEN 2           // one VSync, seen in RAM only, in another run (from room 0x2D progress byte 1
                                        // written 2 and the room change requested by RAM writes, Spike's position
                                        // held at (0, -1536, 1760) and the boss's search radius written 3,072 by hand,
                                        // the camera held, cookies held at 5): on the room's first row, the boss
                                        // appearing on the same row, then BOSSROOM_FIGHT; no cutscene ran in that run.
                                        // From the code it waits for Spike past z 0x40 without the cutscene, and
                                        // leaving the room in states 1 to 3 saves the entry as 2 for its next load
#define BOSSROOM_FIGHT 3                // 319 VSyncs: the boss appeared on the next VSync (from the code its intro is
                                        // done once this state is 2 or more) and was beaten (forced); left the game
                                        // update after its ready flag read 1 (from the code the boss's defeat signal).
                                        // From the code Spike kept at z 0 or more
#define BOSSROOM_DEFEATED 4             // 182 VSyncs, its timer 0 to 90 (91, past its limit of 90, on the next row):
                                        // freeze flags 7 (0 on its last row), an event view of a doorway by the
                                        // walkway (seen in game); from the code event camera 0, SE 0xB3 and entry unkC
                                        // moved from 4 to 5 if it read 4
#define BOSSROOM_DONE 5                 // from then on: exit reason 0x12 (the stage clear) on that row, Spike's
                                        // stage-clear sequence (PLAYER_STATE_LEAVE_STAGE ...), then the room gone (seen
                                        // in game: sparkles round Spike on a tiled floor). From the code also the
                                        // init's state in Time Attack

// TimeStation_RunOnStandUpdate_8013E334 (Time Station rooms 0x58 and 0x5B, bns.0C3000; init Mechanism_DefaultInit),
// seen in room 0x58 on entry 6 (room object 21, the pad that TimeStation_LevelSelectPadUpdate's entry 7 also watches):
// Spike placed 100 above it (he dropped onto it), cookies held at 5, no input. Never hurt. Its moves are seen in RAM
// only (the pad far from the view).
#define RUNONSTAND_WAIT 0               // until the game update after he landed on it
#define RUNONSTAND_RUN 1                // 10 VSyncs: its room object running (mode 2), 42 down with Spike on it (y
                                        // grows down); the level-select exit started on the same row (from the code
                                        // the other entry's)
#define RUNONSTAND_DONE 2               // from the row its path step reached 5 (unkC * 2 + 1) to the room's last row
                                        // (145 VSyncs): mode 1 again; from the code SE unk8 (none here, -1)

// TimeStation_TrainingPadInit_8013E0E8 / _Update_8013E178 (Time Station room 0x5A, bns.0C3000), entry 0 (room object
// 11, training 0; the save had all seven trainings done): Spike placed 100 above it (he dropped onto it, landing),
// cookies held at 5, no input. Never hurt. The placement point was also in a door zone, and the room changed to
// room 0x62 by the zone's own exit (which of the two started it was not told apart; from the code the pad has no
// exit of its own). Seen in RAM only (the camera showed a wall, then the change's closing circle).
#define TRAININGPAD_WAIT 0              // until the game update after he landed on it; from the code only once the
                                        // training is done
#define TRAININGPAD_RUN 1               // from then to the room's last row (92 VSyncs): its room object running (mode
                                        // 2), 42 down within its first 11 VSyncs, then still; Spike's x and z held by
                                        // it (from the code) and carried down 42

// Mechanism_ShowOnTriggerInit_8013D158 / _Update_8013D208 (Time Station room 0x5C, bns.0C3000): six entries, each
// watching one of the room's six floor switches; three have unk8 1-3 (from the code the room's random-monkey init
// writes a monkey's number + 1 there; at load the room's monkey 0 stood at such an entry's object), three have 0.
// Room 0x5C reached by the game's own room change from room 0x5A, Spike placed 100 above the pad there inside the door
// zone to room 0x5C. In room 0x5C Spike placed above one switch (he dropped 164 onto it), later above another,
// cookies held at 5, no input. Seen in RAM only; after the first switch the third of three red panels above the door
// turned cyan between 7 and 17 VSyncs after its entry went 1 (seen in game; what turned it was not told apart).
// Each entry's room object stands at the centre of one of the six boxes that the HideOnTrigger entries (below) hide,
// at the same x/z. Seen again with the camera held on one box from 1,500 to its side, Spike placed above its switch
// (he dropped 164 onto it: PLAYER_STATE_FALL, then 0x25), no input, never hurt: on the switch's row the box's model
// was hidden and this entry's (unk8 1) shown at its place (seen in RAM); in the shot 6 VSyncs after the box was
// still drawn, from the shot 16 after a small brown figure with a red-and-white top stood where it had been, with
// white flashes round it until the shot 66 after (seen in game).
#define SHOWONTRIGGER_WAIT 0            // until its switch reads pressed (on that row); from the code its model is
                                        // then shown, with a camera shake, on either path
#define SHOWONTRIGGER_MONKEY 1          // unk8 not 0: 42 VSyncs, its count 20 to 0 (-1 on the next state's first
                                        // row); from the code star bursts with SE 0x7A
#define SHOWONTRIGGER_TRAP 2            // unk8 0: 83 VSyncs, its count 40 to 0 (-1 on the next state's first row),
                                        // its collision off; on the row its count read 20 Spike's state went
                                        // PLAYER_STATE_DEATH with cookies held at 5 (from the code the trap sets it
                                        // then, and hides its model again), then PLAYER_STATE_DEATH_END and the room
                                        // started again; from the code explosions, SE 0x4D / 0x5F and an XA
#define SHOWONTRIGGER_DONE 3            // from then until the room started again

// Mechanism_DefaultInit_80090FA0 / Mechanism_HideOnTriggerUpdate_8013D0B4 (Time Station room 0x5C, bns.0C3000): six
// entries, each watching one of the room's six floor switches. Room 0x5C reached by the game's own room change from
// room 0x5A, Spike placed 100 above the pad there inside the door zone to room 0x5C. In room 0x5C Spike placed
// above one switch (he dropped 164 onto it: PLAYER_STATE_FALL, then 0x25), cookies held at 5, the camera held on the
// watching entry's object, no input. Never hurt.
#define HIDEONTRIGGER_WAIT 0            // until its switch read 1 (the same row); the other five stayed 0
#define HIDEONTRIGGER_HIDDEN 1          // from the switch's row to the record's end: its room object's collision off
                                        // and its model hidden on that row (seen in RAM); an orange-framed box
                                        // behind the switch, still in the shot 6 VSyncs after, gone from the shot 16
                                        // VSyncs after and on, the switch now cyan (seen in game)

// Mechanism_BobbingBodyInit_8013D8F8 / _Update_8013D9D4 (Time Station room 0x62, bns.0C3000): a net target on room
// model unkC. Room 0x62 reached by the game's own room change from room 0x5A, Spike placed 100 above the room's
// training pad there (inside the door zone to room 0x62). In room 0x62 Spike placed 300 from the target in x, in the
// water, his facing and swim direction written toward it and R3 pressed (from the code the Water Net's shot), cookies
// held at 5. Seen in RAM only, but for a white flash with a pink star in the capture.
#define BOBBINGBODY_BOBBING 0           // moving 4 a game update between 256 above and 256 below its base height
                                        // (258 VSyncs from one end to the other)
#define BOBBINGBODY_CAUGHT 1            // from the shot's catch to the run's end (391 VSyncs, cut): monkeys caught 0
                                        // to 1 and Spike's capture mode on the row before, its model hidden, the
                                        // room's door entry (unk8) triggered: DOOR_WAIT_AT_REST to DOOR_MOVING, then
                                        // DOOR_WAIT_MOVED 138 VSyncs later

// Mechanism_TriggeredMoveUpdate_801413AC (The Great Wall room 0x2A, bns.05D800; init Mechanism_DefaultInit), entry 0,
// triggered by the room's TouchSwitch. Seen with the Stun Club put in Spike's hand by a RAM write, Spike placed 302
// above the floor beside the switch, turned to face it (facing written) and swung as he dropped (the switch hit; no
// fall state), the camera held looking at the entry's room object, cookies held at 5. A grey slab with a carved
// pattern (seen in game).
#define TRIGGEREDMOVE_MOVING 1          // from the switch's hit (the same row), 318 VSyncs: its object's step
                                        // (unk32) 0 to 158 (159 on the next state's first row), the slab sinking
                                        // 1,527 into the floor and opening the way to a walkway (seen in game); from
                                        // the code loop SE 0x7C
#define TRIGGEREDMOVE_DONE 2            // from the step 159 (unkC * 2 + 1) to the run's end (349 VSyncs, cut): the
                                        // slab still, 1,530 below its start; its object's mode 1

// Mechanism_ExtendPairInit_8013F8D4 / _Update_8013F8FC (The Great Wall room 0x28, bns.05D800), entry 2: two models
// at its room object's sides (from the code the first at +z, the second at -z), each stretched in z by a scale
// (unkE for the first, unk10 for the second, 256 at rest). No setup but the camera, held by hand looking at the box
// from +x the whole run; Spike where the scene has him (7,611 from the box in x/z), cookies held at 5 by hand, no
// input; never hurt. Each state's length was the same in every whole run of it (two to five; the first 6 and the
// last 4 cut). The two models took turns (seen in RAM): a pulse, a pause, a thrust, a rest, then the other model.
// In the shots a row of grey spikes on one side of the box pushed out a little in a pulse and reached across the
// box's red top in a thrust (seen in game); the box itself moved between shots (from the code this handler only
// places its models at its object; what moved it was not looked into).
#define EXTENDPAIR_START 0              // 2 VSyncs: from the code sets the pulse (target 682, step 42) and picks the
                                        // model whose turn it is
#define EXTENDPAIR_FIRST_OUT 1          // the first model's scale up from 256: by 42 per update for 22 VSyncs (pulse,
                                        // to 676), by 409 for 20 (thrust, to 3937; from the code with SE 0xAD as it
                                        // starts); its target (682, 4096) on the next state's first row
#define EXTENDPAIR_FIRST_BACK 2         // back down: 22 VSyncs after a pulse (to 262), 20 after a thrust (to 415);
                                        // 256 on the next state's first row
#define EXTENDPAIR_SECOND_OUT 3         // as EXTENDPAIR_FIRST_OUT for the second model (unk10)
#define EXTENDPAIR_SECOND_BACK 4        // as EXTENDPAIR_FIRST_BACK for the second model
#define EXTENDPAIR_PAUSE 5              // after a pulse, 42 VSyncs (its count 20 to 0), then the same model's thrust
#define EXTENDPAIR_REST 6               // after a thrust, 72 VSyncs (its count 35 to 0), then EXTENDPAIR_START for
                                        // the other model
extern s32 Mechanism_Signal_8005B8A0(s32 cmd, s32 idx, s32 arg);
#ifndef DECLARES_Mechanism_GetState_8005BB7C
extern s16 Mechanism_GetState_8005BB7C(s32 idx);
#endif
extern s32 Mechanisms_ClearSavedStates_8005ADB0(void);
extern s32 Mechanisms_SaveRoomStates_8005AE18(void);
extern s32 Mechanisms_WriteSaveProgress_8005B4A0(void);
extern s32 Mechanisms_StartRoom_8005B558(void);
extern s32 Mechanisms_UpdateRoom_8005B6AC(void);
extern s32 RoomObj_SurfaceSoundId_8005BBB8(s32 surface);
extern s32 Cutscene_EndRoomFixup_8005BC30(void);

// src/game/mechanisms/message_obj.c
extern void MessageObj_BindModel_8007169C(struct ModelSection *sec);
extern void MessageObj_BindType2Model_800716F4(struct ModelSection *sec);
extern s32 MessageObj_Add_8007174C(s32 type, SVECTOR *pos, s32 angle);
extern void MessageObj_ClearAll_80071600(void);
extern void MessageObj_Activate_80071814(s32 idx, s32 msgNo);
extern void MessageObj_DrawAll_80071A58(void);

// src/game/mechanisms/step_platform.c
extern s32 Mechanism_CarryLinked_80094C4C(s16 idx, Vec3s *pos, Vec3s *prevPos);
extern s32 Mechanism_ChainRidden_80094B28(s32 idx);
extern s32 Mechanism_LinkRunInit_80094930(Mechanism *a);
extern s32 Mechanism_LinkRunUpdate_800949F8(Mechanism *a);
extern s32 Mechanism_RiddenLinkRunUpdate_8009476C(Mechanism *a);
extern s32 StepPlatform_Update_800944C0(Mechanism *a);

// src/game/mechanisms/switch.c
extern s32 Mechanism_Trigger_8008FD10(s16 idx, Mechanism *other);
extern int RoomObj_ContainsPoint_800909FC(RoomObj *bounds, int x, int y, int z);
extern s32 CaughtTrigger_Init_80090E4C(Mechanism *m);
extern s32 CaughtTrigger_Update_80090E74(Mechanism *trig);
extern s32 FloorSwitch_Init_80090684(Mechanism *e);
extern s32 FloorSwitch_Update_80090740(Mechanism *e);
extern s32 Mechanism_TouchTurnerInit_80090A88(MechanismList *e);
extern s32 Mechanism_TouchTurnerUpdate_80090ADC(MechanismList *e);
extern s32 TouchSwitch_Init_80090450(Mechanism *e);
extern s32 TouchSwitch_Update_800905E0(Mechanism *e);

// src/game/objects/target.c
extern s32 Target_Add_8007CDE8(void *target);
extern void Target_Remove_8007CE24(void *target);
#ifndef DECLARES_Target_FindAlongDir_8007CE5C
extern SVECTOR *Target_FindAlongDir_8007CE5C(VECTOR *pos, SVECTOR *ref, s32 limit);
#endif
extern void Target_Clear_8007CDC0(void);

// src/game/rooms/room_obj.c
extern s16 RoomObj_AreaMask_80088ACC(RoomObj *obj);
extern s32 RoomObjs_Init_80088750(void);
extern int RoomObj_Kind13Index_80088A84(void);
extern s32 RoomObj_QuadrantBit_80088A94(s16 x, s16 z);
extern s32 RoomObjs_Update_80088B98(void);

// src/game/mechanisms/dash_hoop.c
extern void DashHoop_Update_800987C0(void);

// src/game/mechanisms/door.c
extern s32 SwingDoor_RotateBox_8008EDDC(RoomObj *box, s16 dir, s16 mode);
extern int Mechanism_CountRiseInit_8008F548(Mechanism *task);
extern s32 Mechanism_CountRiseUpdate_8008F61C(Mechanism *entry);
extern s32 RiseOnActor_Init_8008F040(Mechanism *e);
extern s32 RiseOnActor_Update_8008F19C(Mechanism *e);
extern s32 SlideDoor_Init_8008F800(Mechanism *e);
extern s32 SlideDoor_Update_8008F9B4(Mechanism *e);
extern s32 SwingDoor_Init_8008E6A0(Mechanism *e);
extern s32 SwingDoor_Update_8008E9EC(Mechanism *e);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
extern s16 D_800AFB00_slideZFlag;
extern s16 D_800AFB02_barrierFlag;
extern s16 D_800AFB04_poweredRideFlag;

// RoomObj.flags (field 0x18). Code-proof: bit 15 takes the object out of the collision and floor
// queries (Collision_GatherNearby_800730AC, Collision_FindObjUnder_80079328 and Ground_FindFloor_8004D8E0 skip it, and
// RoomObjs_Init_80088750 gives it areaMask 0); bit 8 is set only by RoomObj_LinkTrigger_8008BA60 and cleared each
// frame by RoomObj_RunLinks_8008B8D8; the low nibble is one field, the mode, read as `flags & 0xF`.
#define ROOMOBJ_FLAG_LINK_TRIGGERED 0x100
#define ROOMOBJ_FLAG_NO_COLLISION 0x8000
#define ROOMOBJ_MODE_MASK 0xF
// RoomObj modes (flags & ROOMOBJ_MODE_MASK): RoomObjs_Update_80088B98 runs only the links in mode 1 and skips the
// object in mode 3, as Collision_FindObjUnder does. Seen in RAM with a step platform in Specter's Factory room 0x3B
// (StepPlatform_Update_800944C0; Spike placed by hand 100 above it twice, dropping 100 onto it, cookies held at 5 by
// hand, no input, camera not held, never hurt): each run began once he stood on it after a placement; its mode read 2
// for 202 and then 200 VSyncs, in which it moved 1,120 in y
// (up, then back down; each move began 23 and 22 VSyncs into the run and ended 19 before its end), and 1 while it
// stood at either end; it never moved on a row after a mode-1 row (seen in RAM). That shows its handler not running in
// mode 1; that the links still run there is from the code (the record does not show its links).
#define ROOMOBJ_MODE_LINKS_ONLY 1
#define ROOMOBJ_MODE_OFF 3
#define ROOMOBJ_MODE_RUN 2     // runs its kind handler and links; code-proof: every mode other than 1 and 3 does (RoomObjs_Update_80088B98), and 60 sites set it when the object should act; the step platform above moved only in it (seen in RAM)

// RoomObj.kind (low byte), code-proof: entries of the handler table D_800B3404_roomObjHandlers whose handler names the kind
// (RoomObjKind01_PushBlock_8008900C, RoomObjKind09_AreaPush_8008A590).
#define ROOMOBJ_KIND_PUSH_BLOCK 1
#define ROOMOBJ_KIND_AREA_PUSH 9

// RoomObj.shape & 0xF000, code-proof: the index (>> 12) into D_800B21E8_objShapeFns, each entry a named shape function.
// 0x9000 (the cylinder's handler again) stays a number.
#define ROOMOBJ_SHAPE_BOX 0x0000            // Collision_ShapeBox
#define ROOMOBJ_SHAPE_RAMP_WALL 0x1000      // Collision_ShapeRampWall
#define ROOMOBJ_SHAPE_PROFILED_BOX 0x2000   // Collision_ShapeProfiledBox
#define ROOMOBJ_SHAPE_CYLINDER 0x3000       // Collision_ShapeCylinder
#define ROOMOBJ_SHAPE_DIAGONAL 0x4000       // Collision_ShapeDiagonal

// The two Mechanism.type values the save code handles, code-proof (mechanism_save.c): Mechanisms_LoadSaveProgress_8005B338 loads
// type 0x22's unk8 from a save flag and type 0x32's from Save_ProgressByte, and Mechanisms_WriteSaveProgress_8005B4A0
// writes them back. Elsewhere `type` is a per-handler sub-type, so every other value stays a number.
#define MECHANISM_TYPE_SAVE_FLAG 0x22
#define MECHANISM_TYPE_SAVE_PROGRESS 0x32

#endif
