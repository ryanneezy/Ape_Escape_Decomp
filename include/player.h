#ifndef PLAYER_H
#define PLAYER_H

// Types other files define, for the prototypes below.
struct IdleAnim;

// Spike: D_800EC2A0_player, 0x14C bytes (Game_ResetActors_80010B50 clears 0x53 words).
// The first 0x60 bytes are the object header shared with the monkeys
// (include/monkey.h) and the RC car; the names there match. Several fields are
// also reached through absolute aliases (D_800EC2C4_playerPosX = posX, D_800EC2FE_playerState,
// D_800EC388_playerCookies = cookies, D_800EC392_heldGadget...).
typedef struct Player {
#ifdef APE_NATIVE
    /* Match SkinnedModel layout on 64-bit: 7 pointer fields instead of
       {s32 model; pad[0xC]; ptr; ptr; uintptr_t}. The struct is cast to
       SkinnedModel* by Model_GetRootTrans, Model_BuildBoneMats, etc. */
    void *model;                // 0x00  (SkinnedModel.model)
    void *colours;              // (SkinnedModel.colours)
    void *prims;                // (SkinnedModel.prims)
    void *bones;                // (SkinnedModel.bones)
    SVECTOR *verts;             // (SkinnedModel.verts)
    MATRIX *boneMats;           // (SkinnedModel.boneMats)
    uintptr_t animData;         // (SkinnedModel.anim)
#else
    s32 model;              // 0x00 model header
    u8 pad04[0xC];          // 0x04 same bytes as the model slots SkinnedModel.bones/colours/prims
                            //      (Model_BindWide_80015B50, Model_DrawEnvMap_8001CE74 get this object as its model)
    SVECTOR *verts;         // 0x10 vertex array
    MATRIX *boneMats;           // 0x14 MATRIX * per bone
    s32 animData;           // 0x18 animation data (per held gadget)
#endif
    s16 rootTrans[3];       // 0x1C root-bone translation
    u16 pad22;              // 0x22 copied with rootTrans as one 8-byte value by Model_GetRootTrans_800154FC (Spike is
                            //      passed as a SkinnedModel)
    s32 posX;               // 0x24 position (also the start of the collision shape)
    s32 posY;               // 0x28
    s32 posZ;               // 0x2C
    s32 moveX;              // 0x30 this frame's displacement (velocity >> 12)
    s32 moveY;              // 0x34
    s32 moveZ;              // 0x38
    SVECTOR prevDir;        // 0x3C facing direction last frame
    s16 radius;                 // 0x44 collision radius (0x40): summed with the other body's in the push-out tests
    s16 height;             // 0x46 collision height (0x100)
    s16 attack;                  // 0x48 the collision shape's attack word (the shape starts at posX, so this is shape+0x24, CollisionShape.attack); Player_PlaceAtEntrance sets it to 1
    s16 collFlags;          // 0x4A collision-shape flags
    s16 collNode;           // 0x4C collision node index (Collision_Set)
    s16 collLife;               // 0x4E collision-shape life (CollisionShape.life, shape+0x2A): Collision_Set writes 0 for the type-1 player shape; nothing else touches it
    u32 contact;            // 0x50 bits 28-31 kind of object touching (8 = a monkey in the net)
    u8 pad54[4];            // 0x54 inside the collision shape (CollisionShape.unk30, the shape starts at posX): read
                            //      only by Collision_Update_800724DC's whole-shape copy for Spike (type 1); none in the
                            //      prototype either
    s16 floorObj;               // 0x58 room object under Spike (-1 = none; Collision_FindObjUnder), or the pole / segment he holds (alias D_800EC2F8_playerFloorObj)
    u16 pad5A;                  // 0x5A inside the collision shape (CollisionShape bytes 0x36-0x37, the padding after floorObj; the shape starts at posX):
                                //      read only by Collision_Update_800724DC's whole-shape copy for Spike (type 1);
                                //      none in the prototype either
    u16 animFrame;          // 0x5C
    u16 state;              // 0x5E Player_SetState (D_800EC2FE_playerState)
    SVECTOR dir;            // 0x60 facing direction
    SVECTOR yAxis;                 // 0x68 the model's Y axis, which points from head to feet (world down: y grows down; holding it at (0,-0x1000,0) draws Spike upside down, seen in game): (0, 0x1000, 0) at spawn, else the ground normal (-slopeX, 0x200, -slopeZ) normalised and blended per state; second vector of Matrix_FromDirYAxis
    s32 stateFlags;         // 0x70 class (PLAYER_CLASS_*, bits 4-7) and low nibble of the state table's entry
    SVECTOR targetDir;          // 0x74 direction dir turns toward (Vec_TurnTowardXZ, 0x155 per step) in turn mode 7 and while climbing; set from the stick by the aim / jump-off actions
    s32 swimPitch;              // 0x7C swim pitch angle: steps by 0x20 toward a target (Player_Update_800607E0): 0x300 while L3 is held, -0x300 with R1/R2 and no left stick, 0 with neither, else leftMag * 6 - 0x300; 0 on entering water. The help text: dive by pushing the left stick in (PAL .bin 0x29FD88 / 0x2A9A0A)
    SVECTOR swimDir;            // 0x80 3D swim direction (dir pitched by swimPitch): the velocity in swim states and the model facing in states 0x46/0x47/0x4C
    u16 blendFrame;             // 0x88 second frame blended with animFrame by animFrac (animFrame + 1, or the Time Net aim pose)
    u16 animFrac;               // 0x8A sub-frame position 0..0xFFF: animSpeed accumulates here and carries into animFrame; also the blend weight toward blendFrame
    u16 blendTimer;             // 0x8C state-change blend: 5 on Player_SetState, counts down, weight blendTimer * 819 from blendPose; 0xFFFF = interpolate animFrame->animFrame+1, 0xFFFE = animFrame->blendFrame (by animFrac)
    u16 animSpeed;          // 0x8E 0x1000 = normal
#ifdef APE_NATIVE
    uintptr_t blendPose;        // 0x90 frame pointer (widened: holds a host pointer on native)
#else
    s32 blendPose;              // 0x90 frame pointer of the pose at the last Player_SetState, blended out over blendTimer
#endif
    MATRIX rootMat;         // 0x94 root matrix override, used while flags & 1
    s16 climbX;                 // 0xB4 climb pole centre x (flags & 2, Player_SetClimb from the cylinder shape x/y/z)
    s16 climbY;                 // 0xB6 climb pole base y: Spike drops off below it (posY > climbY)
    s16 climbZ;                 // 0xB8 climb pole centre z
    s16 climbToLedge;           // 0xBA 1 (shape 0x3B): climbing past the top hangs Spike on a ledge (state 0xE); 0 (shape 0x59): clamped at the top
    s16 climbRadius;            // 0xBC climb pole radius (set, never read)
    s16 climbHeight;            // 0xBE climbable height (shape height - 0x100): the top is climbY - climbHeight
    s16 segAX;                  // 0xC0 segment end A x (flags & 4, Player_SetSegment); the ends are stored 0x100 below the shape (Spike hangs)
    s16 segAY;                  // 0xC2 end A y (+0x100)
    s16 segAZ;                  // 0xC4 end A z
    s16 segBX;                  // 0xC6 segment end B x
    s16 segBY;                  // 0xC8 end B y (+0x100)
    s16 segBZ;                  // 0xCA end B z
    s16 segPos;                 // 0xCC position along the segment, 0x1000 = end A, 0 = end B
    s16 segLen;                 // 0xCE segment length
    SVECTOR segDir;             // 0xD0 segment direction A -> B, normalised
    SVECTOR pushDir;            // 0xD8 push direction (flags & 8, Player_SetPush); .pad is the push timer (PlayerCond_PushTimerDone counts it down)
    u32 flags;                  // 0xE0 requests for the next Player_Update, cleared near the end of each Player_Update pass that gets that far (player.c:1476; Game_InGame skips Player_Update on exit frames and while freezeFlags & 1): 1 rootMat, 2 climb, 4 segment, 8 push, 0x10 board the vehicle, 0x20 hop (level exit), 0x40 bounce (trampoline), 0x4000000 just landed
    u32 prevFlags;          // 0xE4 last frame's flags
    s16 cookies;            // 0xE8 health (D_800EC388_playerCookies)
    s16 hurtTimer;          // 0xEA 60 after a hit (Player_Damage), counted down by Player_HandleContact; no damage check reads it,
                            //      the Monkey_Pick*Attack functions hold their attacks while it runs
    s16 surface;                // 0xEC ground surface kind ((ground cell flags >> 1) & 7), index into the D_800AF040_surfaceGrip grip table; -1 in the air
    u8 velSettled;              // 0xEE 1 once the velocity has settled on the current surface (Player_LimitVelChangeXZ_800669FC did not clamp); while 0 the slope keeps adding to the velocity. Seen in game: 0 while Spike speeds up or slows down, 1 when running steadily or standing
    u8 knockbackHits;           // 0xEF hits taken while already in knockback states 0x1B/0x1C (Player_HandleContact); on the 7th the contact becomes 0x202, a launch into state 0x1D with D_800B0330_contactKnockback[2]; cleared only by the next hit taken outside 0x1B/0x1C (alias D_800EC38F_playerKnockbackHits)
    u8 hurtLatch;               // 0xF0 1 after Player_Damage; Player_HandleContact skips Player_Damage while set and clears it when nothing touches Spike (or contacts are ignored)
    u8 hazardTimer;             // 0xF1 frames on a damaging floor (0xF when state 0x4D starts); at 0 Spike is bounced off (velY -0x80000, state 0x2B)
    s8 heldGadget;          // 0xF2 0 Stun Club, 1 Time Net, ... (D_800EC392_heldGadget)
    s8 prevGadget;          // 0xF3
    u8 colour[4];           // 0xF4 model tint r, g, b (lerps toward colourTarget)
    u8 colourTarget[4];     // 0xF8
    u16 fallFrames;             // 0xFC frames falling at the terminal speed (velY clamped at 0x80000); >= 6 on landing costs a cookie
    s16 squashTimer;            // 0xFE 0x3C after a hard landing or a crush hit (0xA00); while > 0 the model is squashed vertically
    s16 flyWarpTimer;       // 0x100 frame counter shared by flying (compared with the KAKERU FLY_T) and the warp-in / warp-out modes
                            //       12 / 13 (seen in game: 0x1E at a stage arrival, counting down to 0 as play
                            //       starts)
    s16 envMapDraw;                 // 0x102 nonzero makes Player_Draw draw Spike env-mapped with a textured sphere 0xC0 above his position (posY - 0xC0; y grows down), and Player_Update keeps only stateFlags' high nibble; only the reset at Player_PlaceAtEntrance writes it
    s16 slopeX;                 // 0x104 ground slope along x (height change per 0x200; Ground_GetHeight nrm[0])
    s16 slopeZ;                 // 0x106 ground slope along z (Ground_GetHeight nrm[1])
    s32 accelX;                 // 0x108 velocity added this frame (pushes, knockback); between frames it holds the sub-unit remainder of velX
    s32 accelY;                 // 0x10C vertical velocity added this frame (gravity gravt << 7, buoyancy); between frames the sub-unit remainder of velY
    s32 accelZ;                 // 0x110 z counterpart of accelX
    s32 prevVelX;               // 0x114 last frame's x velocity (<< 12): the base the new velX is eased from (Player_LimitVelChangeXZ_800669FC limits velX - prevVelX); jump/landing actions scale it
    s32 prevVelY;               // 0x118 last frame's y velocity (pairs with velY at 0x124)
    s32 prevVelZ;               // 0x11C last frame's z velocity (see prevVelX)
    s32 velX;                   // 0x120 this frame's x velocity (<< 12): set by the state code, eased from prevVelX, + accelX, clamped +-0x40000; moveX = velX / 4096
    s32 velY;                   // 0x124 this frame's y velocity (<< 12): prevVelY + gravity, clamped +-0x80000; moveY = velY / 4096
    s32 velZ;                   // 0x128 this frame's z velocity (<< 12), as velX; moveZ = velZ / 4096
    s32 groundY;            // 0x12C ground height under Spike (Ground_HeightAt)
    s16 lastPos[3];         // 0x130 position last frame (idle test)
    s16 notInPit;           // 0x136 1, or 0 once Spike reaches the floor of a ground cell whose colFlags low nibble is 1 (the
                            //       bottomless pit: all cookies lost, state 0x2D); stays 1 in mid-air. Gates the shadow and
                            //       PlayerCond_OnGround (seen in game)
    u16 area;                   // 0x138 Room_AreaAt(pos); area kind (>> 12) 1 = water, low nibble = depth class (same as RCCar.area; alias D_800EC3D8_playerArea)
    u16 prevArea;               // 0x13A last frame's area
    s16 waterY;                 // 0x13C water surface height: top of the water area box (box y - sizeY), updated while in an area of kind 1
    s16 waterBoxY;                 // 0x13E bottom of the water area box (box y), written with waterY, never read
    u8 pad140[8];                  // 0x140 only Game_ResetActors_80010B50's clear of the whole object touches it; no
                                   //      other access in retail or the prototype
    u16 idleTimer;              // 0x148 counts up while idle; at 0x385 an idle animation (one of 8 from disc file 0x13) is loaded and played in mode 10
    u8 idleAnimQueued;          // 0x14A 1 once the idle animation's disc load is queued
    u8 idleAnimReady;           // 0x14B load-done flag for the idle animation (Cd_Queue writes it); when set Spike enters mode 10
} Player;

// Swimming state: D_800F5290_swim, 0x20 bytes (D_800F52B0_targets follows). The first 0x14
// bytes are the Water Net shot (R3 under water, WaterNet_ShotStart_8007C678 / WaterNet_ShotUpdate_8007C72C;
// the game's help text names the Water Net, PAL .bin 0x2A907E, and says R3 launches the net, 0x2AA2F9); its position is also passed as an effect / rumble origin.
// Absolute aliases: D_800F52A0_swimShotTimer = shotTimer, D_800F52A4_swimBoostTimer = boostEffectTimer.
typedef struct SwimState {
    s16 x;                      // 0x00 Water Net shot position, moved by dir >> 6 per frame
    s16 y;                      // 0x02
    s16 z;                      // 0x04
    s16 scale;                  // 0x06 Water Net shot model scale: 0x200 at the start, +0x400 per frame
    SVECTOR dir;                // 0x08 Water Net shot direction (swimDir at the start); also the collision shape's direction
    s32 shotTimer;              // 0x10 Water Net shot frame counter: 1 at the start, 0 = no shot (cleared on entering water and after frame 0x15); the hit radius is shotTimer << 4
    s16 boostEffectTimer;           // 0x14 effects timer of a swim boost: 0x1E on an R1/R2 press in the swim states, counts down in Player_Update
                                //      (rumble, SE 0x3E at 0x1C, wake while >= 0xB). The speed burst comes from the press itself: with this
                                //      held at 0 the press still adds ~8% distance, and forcing it alone adds none (seen in game)
    s16 pad16;                  // 0x16 no access in retail or the prototype
    s16 voice;                  // 0x18 looping swim SE voice (Sound_PlayLooped), -1 = none
    s16 voiceSe;                // 0x1A SE id playing on voice, -1 = none
    u8 pad1C[4];                // 0x1C no access in retail or the prototype
} SwimState;

// One entry of a player state table: frame range and behaviour word of one state.
typedef struct PlayerAnimState {
    u16 start;                  // 0x00 first frame (Player_SetState sets animFrame to it)
    u16 end;                    // 0x02 last frame
    u32 flags;                  // 0x04 byte 0 / 1 / 2 read by Player_Update (byte 2 = D_800B048C_playerActions index); bits 24-31 become stateFlags
} PlayerAnimState;

// Spike's animation sets: D_800F4EA0_playerAnimSets[11], 0x10 bytes each. Entry 0 is the common
// set (states below 0x80), entry heldGadget + 1 is the held gadget's (states 0x80 and up; entry 9 is
// "gadget 8"), entry 10 is the idle animation installed by Player_SetIdleAnim_80032AFC. Player_Init_8003274C fills
// entries 0..9 from the player file at 0x80103000. Aliases: D_800F4EA4_playerStateTable = [0].states,
// D_800F4EA8_playerTransitions = [0].transitions.
typedef struct PlayerAnimSet {
#ifdef APE_NATIVE
    uintptr_t frames;              // 0x00 animation frame data (widened for 64-bit)
    PlayerAnimState *states;    // 0x04 state table, indexed by state & 0x7F
    uintptr_t transitions;         // 0x08 transition table (widened for 64-bit)
    uintptr_t script;              // 0x0C state script table (widened for 64-bit)
#else
    s32 frames;                 // 0x00 animation frame data (copied to Player.animData)
    PlayerAnimState *states;    // 0x04 state table, indexed by state & 0x7F
    s32 transitions;            // 0x08 transition table (Player_CheckTransitions_80064A38)
    s32 script;                 // 0x0C state script table (Player_RunStateScript_800644B4)
#endif
} PlayerAnimSet;

// Spike's movement tuning: D_800EC0D0_kakeruParams, 18 words, 0x48 bytes. The field names are
// the labels of the developer menu's KAKERU window (DebugMenu_SetupKakeru_8005CB3C binds the 18 items
// in order); Player_Init_8003274C and Kakeru_DefaultParams_8005CAA4 write the defaults. tobu = fly.
// Absolute aliases: D_800EC0D4_gravt, D_800EC0DC_jump2, D_800EC0E0_jump3, D_800EC0E4_jump4,
// D_800EC0EC_tobim, D_800EC0F4_runsp.
typedef struct KakeruParams {
    s32 vrsn;                   // 0x00 VRSN, 0 (the item whose callback resets the defaults)
    s32 gravt;                  // 0x04 GRAVT 173: gravity, accelY += gravt << 7
    s32 jump1;                  // 0x08 JUMP1 -1650: jump velocity, velY = (gravt + jump1) << 7 (PlayerAct_Jump)
    s32 jump2;                  // 0x0C JUMP2 -670: added while the jump is held (PlayerAct_JumpBoost)
    s32 jump3;                  // 0x10 JUMP3 -1680: velocity of the jusp2 / jusp3 jumps and the 2-step jump
    s32 jump4;                  // 0x14 JUMP4 1280: hip-drop fall velocity (PlayerAct_HipDrop_80065E4C)
    s32 flyT;                   // 0x18 FLY_T 1: rising frames of a fly (Player_FlyStep compares flyWarpTimer with it); the fly-start actions copy it into flyWarpTimer
    s32 tobim;                  // 0x1C TOBIM 200: fly steering, velocity = stick * tobim
    s32 jumpm;                  // 0x20 JUMPM 1920 (no reader known)
    s32 runsp;                  // 0x24 RUNSP 1010: run speed
    s32 jusp1;                  // 0x28 JUSP1 100: percent of the horizontal velocity kept by PlayerAct_Jump
    s32 jusp2;                  // 0x2C JUSP2 80: the same for PlayerAct_JumpJusp2
    s32 jusp3;                  // 0x30 JUSP3 60: the same for PlayerAct_JumpJusp3 and the 2-step jump
    s32 tobup;                  // 0x34 TOBUP -1900: velY added per rising fly frame
    s32 tobjp;                  // 0x38 TOBJP -5550: fly-start velocity from a jump
    s32 tobnp;                  // 0x3C TOBNP -4440: fly-start velocity from a 2-step jump
    s32 tobdm;                  // 0x40 TOBDM -120: Player_FlyStep adds tobdm << 7 to velY on each fly frame after the first flyT
    s32 toblt;                  // 0x44 TOBLT 2650: fall speed cap (<< 5) while flying and the right stick spins; otherwise the cap is 0
} KakeruParams;

extern Player D_800EC2A0_player;
// Player modes: Game.playerMode and Player_SetMode_8007B3D4's argument. Player_Update_800607E0 runs each mode's
// handler before the normal movement code (the vehicles: include/vehicle.h). Mode 4
// is never set.
#define PLAYER_MODE_NORMAL 0x0      // the normal movement code
#define PLAYER_MODE_TANK 0x1        // D_800B4E88_tankRiddenCb (vehicle kind 1)
#define PLAYER_MODE_SPECTER_RIDE 0x2 // SpecterLand_RidePlayerUpdate_80142808 (specter_land_rooms48_4c), seen in room 0x49
#define PLAYER_MODE_BOAT 0x3        // D_800B4E80_boatRiddenCb (vehicle kind 2)
#define PLAYER_MODE_CLIMB 0x5       // Player_UpdateClimb_80067D0C
#define PLAYER_MODE_SEGMENT 0x6     // Player_UpdateSegment_80068244
#define PLAYER_MODE_GRABBED 0x7     // Player_UpdateGrabbed_80068694
#define PLAYER_MODE_CAPTURE 0x8     // Capture_Update_8007C300
#define PLAYER_MODE_IDLE_ANIM 0xA   // Player_UpdateIdleAnim_80068838
#define PLAYER_MODE_WARP_IN 0xC     // Player_UpdateWarpIn_80068B3C: arriving in a stage
#define PLAYER_MODE_WARP_OUT 0xD    // Player_UpdateWarpOut_80068B7C: leaving a stage
#define PLAYER_MODE_LEAVE_STAGE 0x9 // TRANSITION_LEAVE_STAGE -> Player_SetMode(9) -> state 0x48 (from the code; state 0x48 seen in game on the exit pedestal)
// Two requests Player_SetMode takes but never stores in Game.playerMode: both set Game.inputLock to INPUT_LOCKED
// and stop Spike; 0xB also pauses the monkeys, ZAKO and room objects (freezeFlags 0xE). Mode 0 ends both.
#define PLAYER_MODE_LOCK_FREEZE 0xB // e.g. in-game cutscenes (Cutscene_UpdateInGame_8009B8DC)
#define PLAYER_MODE_LOCK 0xE

// Spike's states: Player.state (D_800EC2FE_playerState), Player_SetState_80064268's argument. Named where
// the behaviour is proven from the transition lists
// read from the game's memory, the code, the game's help text or the running game; the block further below adds states
// seen in game. The rest stay numbers: 2 (a light stick tilt, moves very slowly, seen), 0xA (9 continued, seen with
// Spike held in the air), the hip drop's 0x15-0x17, the segment states 0x3E-0x41, and the held gadget's own states
// 0x80 and up (their meaning depends on the gadget; a few are named per gadget below, in that gadget's own code only).
#define PLAYER_STATE_IDLE 0x00          // stick ladder 0 -> 2 -> 3 -> 5; 0 -> 5 seen in game
#define PLAYER_STATE_IDLE_HOLDING 0x01  // 0 with a Radar, Magic Punch or RC Car in hand (Player_SwapStateForGadget_80067A7C)
#define PLAYER_STATE_WALK 0x03
#define PLAYER_STATE_WALK_HOLDING 0x04  // 3 with a gadget in hand (Player_SwapStateForGadget_80067A7C)
#define PLAYER_STATE_RUN 0x05
#define PLAYER_STATE_PUSHED 0x06        // Player_SetPush_80066F4C (flags & 8); ends on PlayerCond_PushTimerDone
#define PLAYER_STATE_RUN_HOLDING 0x07   // 5 with a gadget in hand (Player_SwapStateForGadget_80067A7C)
#define PLAYER_STATE_JUMP 0x08          // jump take-off (seen in game); PlayerAct_JumpBoost fires on 8 -> 9
#define PLAYER_STATE_LEDGE_HANG 0x0E    // Player_TryLedgeGrab_80063F24, the top of a climb
#define PLAYER_STATE_LEDGE_CLIMB 0x0F   // 0xE -> 0xF: climbing up from the ledge
#define PLAYER_STATE_TAKE_COVER 0x10    // L3 from standing; the help text's "take cover"
#define PLAYER_STATE_COVER 0x11         // lying under cover: stick input -> 0x13, L3 released -> 0x12
#define PLAYER_STATE_COVER_GET_UP 0x12  // rising from cover (seen in game)
#define PLAYER_STATE_CRAWL 0x13         // the help text's "you can crawl"
#define PLAYER_STATE_CRAWL_HOLDING 0x14 // 0x13 with a gadget in hand (Player_SwapStateForGadget_80067A7C)
#define PLAYER_STATE_FALL 0x24          // PlayerCond_Falling, ledge let-go; lands with PlayerAct_Land
#define PLAYER_STATE_PIT_FALL 0x2D      // dropped into a pit cell: falls out of view (seen in game, Player.notInPit)
#define PLAYER_STATE_GRABBED 0x2E       // Player_SetMode(PLAYER_MODE_GRABBED)
#define PLAYER_STATE_SLIDE_FORWARD 0x2F // Player_StartSlide_80066900: the slope runs along the facing (speed / 4)
#define PLAYER_STATE_PRETEND 0x31       // R3 under cover: the help text's "pretend you're not there"
#define PLAYER_STATE_PRETEND_HOLD 0x32  // held while R3 is held
#define PLAYER_STATE_PRETEND_END 0x33   // back to 0x11
#define PLAYER_STATE_TWO_STEP_JUMP 0x35 // the help text's "2-step jump"; 9 -> 0x35 -> 0x36 seen in game
// TWO_STEP_JUMP_AIR: the 2-step jump's airborne part. From the state table's shared list it loops until Spike lands
// (0x37) or L3 is held (0x15, the hip drop); a held gadget's own list also leaves it on a right-stick input. Its one
// code reader, Player_Update_800607E0's leave-stage path, sets PLAYER_MODE_WARP_OUT in it. Seen in RAM after the
// leave-stage camera event was started by a call made by hand (CameraScript_Event_8004BA2C(2) in Fossil Field room
// 0x01), no input, cookies held at 5 by hand: after PLAYER_STATE_LEAVE_STAGE (y -1792 on all its rows), JUMP 5 VSyncs,
// JUMP_AIR 4, TWO_STEP_JUMP 17 (y -1973 to -2221, y grows down), then this from the next row (-2235) to the record's
// end, WARP_OUT 2 VSyncs later and y held at -2243 (451 above LEAVE_STAGE's) from then on.
#define PLAYER_STATE_TWO_STEP_JUMP_AIR 0x36
#define PLAYER_STATE_SLIDE_BACKWARD 0x42 // Player_StartSlide_80066900: the slope runs against the facing (speed / 2)
#define PLAYER_STATE_HIP_DROP_LAND 0x45 // the Hip Drop Attack's landing (PlayerAct_Land)
#define PLAYER_STATE_SWIM_STILL 0x46    // in water, no move input (PlayerCond_NoMoveInput); the oxygen meter drains
#define PLAYER_STATE_SWIM 0x47          // in water, moving
#define PLAYER_STATE_LAND_HURT 0x4B     // hurt after a long fall (PlayerAct_Land)
// Seen in game: a zako's hit sphere with collision flags kind 0x100 (the zako's collFlags,
// Player_HandleContact_80067028; written by hand as 0x100-0x103 for the check; the Fossil Field zako's own hit gives
// 0x1B). Strength (low byte) below 2 gives 0x1C,
// 2 and up 0x1B with the extra knocked-back voice (Player_PlaySE 8); both cost the attack's cookies and the
// sliding-back animation plays (0x1C ends 8 VSyncs sooner, Spike stays on his feet).
#define PLAYER_STATE_KNOCKED_BACK 0x1B
#define PLAYER_STATE_STAGGER 0x1C
#define PLAYER_STATE_LAUNCHED 0x2B      // thrown up by kind 0x400 (seen in game with the zako's collFlags written by
                                        // hand as 0x400-0x403; the arc from contactKnockback's angle / speed), and
                                        // (from the code) off a damaging floor (PLAYER_STATE_FLOOR_HURT)
// FLOOR_HURT, from the code: Player_Update_800607E0's only write, while Spike has cookies and stands on a floor whose
// colFlags have bit 0 set and the surface field ((colFlags >> 1) & 7) 1-3, not already in it, with
// Player_Damage_8005E720(1) (one cookie, not in the training stage or the
// Time Station), the surface's hurt sound and the pad's vibration; Spike's move is 0 in it and
// Player_HandleContact_80067028 ignores contacts, counting hazardTimer (0xF at the write) down once per update, then
// PLAYER_STATE_LAUNCHED. Seen in RAM in room 0x56's boss fight, Spike freed from the scene's leave-stage mode by RAM
// writes and placed by hand, cookies held at 5 by hand, the camera held by hand: six runs of 28 VSyncs, each followed
// by LAUNCHED (what set it not a column; the floor not told apart).
#define PLAYER_STATE_FLOOR_HURT 0x4D
#define PLAYER_STATE_LEAVE_STAGE 0x48   // on the exit pedestal, spinning glow effect around Spike (seen in game; PLAYER_MODE_LEAVE_STAGE)
#define PLAYER_STATE_JUMP_AIR 0x09      // the airborne part of a jump: 8 -> 9 after 6 VSyncs, then passes the apex and lands; if still airborne after 52 VSyncs, -> 0xA (seen in game; 0xA with Spike held in the air by hand)
// Player_HandleContact's hit reaction, Player_StartHurtEffect_8006C348 and Player_UpdateHurtEffect's kind (hurtKind). Seen by
// calling Player_StartHurtEffect in the running game: kind 1 blue-white sparkles and a blue light tint, kind 2 flames
// and dark smoke, kind 3 electric zigzags.
#define PLAYER_HURT_BLUE_SPARKLES 1
#define PLAYER_HURT_FLAMES 2
#define PLAYER_HURT_ZIGZAGS 3
// Seen in game; DEATH_END, DROWN_END and BOUNCE are from the code (each is entered only from the state or flag named on
// its line):
#define PLAYER_STATE_HURT 0x1D          // knocked back by a hit that costs a cookie (cookies 5 -> 4 with state 29, in several stages)
                                        // From the code the cookie cost is the hit's attack & 0xF (none while the
                                        // hurt latch is set), and the seventh contact taken in 0x1B / 0x1C also gives
                                        // this state (not swimming, climbing or on a segment), with no cookie when its
                                        // attack is 0 (Player_HandleContact_80067028)
#define PLAYER_STATE_DEATH 0x22         // cookies 0: 0x46 -> 0x22 (Player_Update)
#define PLAYER_STATE_DEATH_END 0x23     // 0x22 ends in it and holds; Game_UpdateExit starts TRANSITION_DEATH here
#define PLAYER_STATE_BOUNCE 0x2C        // set only on Player.flags PLAYER_FLAG_BOUNCE (Player_SetBounce; Bouncer_Update in game)
#define PLAYER_STATE_CLIMB_START 0x38   // Player_SetMode(PLAYER_MODE_CLIMB) enters it; 0x38-0x3A seen on a palm trunk
#define PLAYER_STATE_CLIMB_UP 0x3A      // the climb state that tops out; posY rises to the top in game
#define PLAYER_STATE_SEGMENT_START 0x3D // Player_SetMode(PLAYER_MODE_SEGMENT) enters it; Spike catches the beam in it
#define PLAYER_STATE_DROWN 0x49         // PlayerAct_DeathInWater with cookies 0: Spike sinks
#define PLAYER_STATE_DROWN_END 0x4A     // 0x49 ends in it and holds; Game_UpdateExit starts TRANSITION_DEATH here
#define PLAYER_STATE_SWIM_HURT 0x4C     // hit while swimming: 0x46 -> 0x4C, cookies 5 -> 4

// Seen on Raining Lake room 0x02's palm trunk: Spike placed by hand against it, R1 with the left stick up, then the
// stick up, at rest and down; camera held by hand, cookies held at 5 by hand. y grows downward. After he left the trunk
// at its foot he ran on with the stick still down, fell (PLAYER_STATE_FALL) and swam; never hurt.
#define PLAYER_STATE_CLIMB_HOLD 0x39   // the stick at rest: y unchanged for 28 and 30 VSyncs (seen in RAM), the red
                                       // figure still part way up the brown trunk (seen in game); also 2 VSyncs
                                       // between the grab and the climb up with the stick held up (from the code it
                                       // leads to CLIMB_UP or CLIMB_DOWN_START)
#define PLAYER_STATE_CLIMB_DOWN_START 0x3B // the stick down: y -2869 on its first row to -2689 on its 14th, then
                                           // CLIMB_DOWN at the table's anim end (seen in RAM)
#define PLAYER_STATE_CLIMB_DOWN 0x3C   // still down: y -2659 to -2569 in 8 VSyncs, then at the trunk's base y (-2560)
                                       // he left the climb (seen in RAM); the figure near the trunk's foot (seen in
                                       // game)

// Player.state values of one held gadget, named only in that gadget's own code (its table in D_800F4EA0_playerAnimSets,
// read from RAM). Seen in RAM in Fossil Field room 0x01: the gadget put in Spike's hand by a RAM write,
// his facing written by hand, the right stick held 60 (Slingshot) or 40 (Magic Punch) VSyncs standing, then 40 or 30
// with L3 held (cover), cookies held at 5 by hand; never hurt. The Slingshot (Slingshot_UpdateGadget_8009AE40), after
// the raise 0x80:
#define PLAYER_SLING_PULL_START 0x81 // 2 VSyncs; letting the stick go in it returns to idle with no shot (the table)
#define PLAYER_SLING_PULL 0x82       // 12 VSyncs, then PLAYER_SLING_AIM at the table's anim end
#define PLAYER_SLING_AIM 0x83        // 38 VSyncs with the stick held, then 0x84 (the table's fire) 2 VSyncs after it
                                     // was let go; thin pale lines up from his hand in the shot (seen in game)
#define PLAYER_SLING_COVER_PULL 0x85 // under cover: 20 VSyncs, then PLAYER_SLING_COVER_AIM
#define PLAYER_SLING_COVER_AIM 0x86  // under cover: 20 VSyncs with the stick held, then 0x87 (the table's fire) 2
                                     // VSyncs after it was let go, then back to PLAYER_STATE_COVER
// The Propeller (heldGadget 6), seen in RAM in Fossil Field with heldGadget written 6 by hand and the right stick
// turned round by hand, cookies held at 5 by hand (the run under PLAYER_CLASS_FLY below), after the raise 0x80 (4 and 2
// VSyncs). Spike's y (y grows down) from the columns:
#define PLAYER_PROP_TAKE_OFF 0x83 // 10 VSyncs each time: up 278 (-1536 on its first row, -1814 on its last), then
                                  // PLAYER_PROP_FLY
#define PLAYER_PROP_FLY 0x84      // first run 184 VSyncs with the stick still turning: up to -2613 (1,077 above the
                                  // floor) on its 62nd row, then down to the floor (-1536) on its last; then 0x85 for
                                  // 22 VSyncs. Second run 34 VSyncs, the stick let go after its second row: up to -2449
                                  // on its last, then PLAYER_STATE_FALL for 46 VSyncs with no input (up to -2491, then
                                  // down to the floor) and 0x25 for 22. From the code: while it rises faster than 7 per
                                  // update, an attack shape (type 6, attack 0x12, knocks airborne) sits 0x100 above him
// The Magic Punch (MagicPunch_Update_8007A574).
#define PLAYER_PUNCH_THROW 0x80       // a fast flick from PLAYER_STATE_IDLE_HOLDING: 38 VSyncs, then IDLE_HOLDING
                                      // again (the stick was held 40); the fist MAGICPUNCH_PUNCHING for 4, then
                                      // _HIT_SURFACE (what it touched not told apart)
#define PLAYER_PUNCH_COVER_THROW 0x81 // the same flick under cover: 54 VSyncs, then PLAYER_STATE_COVER; the fist's hit
                                      // shapes 0x40 higher than in THROW (from the code)
#define PLAYER_PUNCH_HOLD 0x82        // after PLAYER_PUNCH_THROW with the stick still held: in a Fossil Field run (the
                                      // punch put in his hand by a RAM write at load, the right stick held up 90
                                      // VSyncs from VSync 20, cookies held at 5 by hand, never hurt) THROW 40 VSyncs,
                                      // then this 50, until the pad's stick read at rest, then IDLE_HOLDING (seen in
                                      // RAM). From the state table it loops while the stick is off centre; from the
                                      // code the fist rests, its reach target follows the stick ((rightMag << 3) +
                                      // 0x400: 2024 at 125), with rightMag 0x79 or more and rightFwd below 0xE10 its
                                      // hit shapes are made, and a touched surface ends it. Earlier runs with the
                                      // stick let go saw it on two rows only
// The Time Net (heldGadget 1), a second Fossil Field run set up the same way, the net put in his hand and the stick
// held up 60 VSyncs from VSync 20: 0x80 22 VSyncs, then
#define PLAYER_NET_HOLD 0x81          // 38 VSyncs, until the pad's stick read at rest, then 0x83 14 VSyncs and idle
                                      // (seen in RAM). From the state table it loops while the stick is off centre;
                                      // from the code (Player_Update) the blend frame is held on the table's state-2
                                      // pose, its start or end by the stick's side (it read 42 from this state's
                                      // first row to the record's end, rightSide 0 on every row), and, with the input
                                      // not locked, cookies left and Spike in the air or the stick's travel 0x29 or
                                      // more, a COLLISION_NET shape (radius 0x80) is set at the net
// The idle animation (Player_SetMode(PLAYER_MODE_IDLE_ANIM) switches to heldGadget 9's table, the animation loaded
// from disc), in a Fossil Field run with no input, cookies held at 5 by hand, never hurt: the idle timer reached 901
// (0x385) and the load's queued flag read 1 on row 1,588, its done flag on 1,610, and on 1,612 the mode read 10,
// heldGadget 9, with
#define PLAYER_IDLE_ANIM_START 0x80   // its one writer's state: 270 VSyncs, then 0x81 and 0x82 by turns to the
                                      // record's end (seen in RAM)

// Player.stateFlags: the state table's flags byte 3 (Player_SetState_80064268, Player_Update_800607E0): its high nibble
// is a class shared by several states, kept in bits 4-7; its low nibble goes to bits 0-3 (from the code). Seen in the
// running game for the common states (set 0 of the state table), in Fossil Field room 0x01, Jungle River room 0x08 and
// Dark Ruins room 0x0D: the left stick held, CROSS, R1 and L3 pressed, Spike placed by hand above room 0x08's river (he
// was already swimming in it) and above room 0x0D's slope (he dropped after each placement and once ran into the
// river), cookies held at 5 by hand, no camera hold; he was knocked back once (PLAYER_STATE_KNOCKED_BACK) in room 0x01,
// what hit him not told apart. The states each class holds are the state table's, read from RAM at load. 0x10
// (standing), 0x90 (climbing) and 0xB0 (the hip drop) stay numbers: no compare reads 0x90 or 0xB0 (PLAYER_CLASS_FLY
// is below); the low nibble is PLAYER_SIGHT_* (below). The same names are used where the code
// reads the word through its own symbol, D_800EC310_playerStateFlags (Spike's Player + 0x70, the same word; from the
// code), on whole-nibble compares only.
#define PLAYER_CLASS_MASK 0xF0      // the class nibble (from the code)
#define PLAYER_CLASS_WALK 0x20      // with the light stick tilt's state 2: 195 and 39 in z in 80 VSyncs (seen in
                                    // RAM); the table also gives PLAYER_STATE_WALK / _WALK_HOLDING
#define PLAYER_CLASS_RUN 0x30       // PLAYER_STATE_RUN, the stick held all the way: 838 in z in 60 VSyncs (seen in
                                    // RAM); the table also gives PLAYER_STATE_PUSHED / _RUN_HOLDING
#define PLAYER_CLASS_JUMP 0x40      // PLAYER_STATE_JUMP / _JUMP_AIR after an R1 press: up 216 and back in 38 VSyncs
                                    // (seen in RAM), Spike in the air in the shot (seen in game); the same states once
                                    // with no button, after the placement above the river (what started them not
                                    // told apart); the table also gives 0xA-0xD, 0x19, 0x1A,
                                    // PLAYER_STATE_TWO_STEP_JUMP and _TWO_STEP_JUMP_AIR
#define PLAYER_CLASS_COVER 0x80     // PLAYER_STATE_TAKE_COVER, _COVER and _COVER_GET_UP after L3 was held: Spike lying
                                    // flat in the grass (seen in game); the table also gives the crawl and pretend
                                    // states
#define PLAYER_CLASS_SLIDE 0xA0     // PLAYER_STATE_SLIDE_FORWARD down room 0x0D's slope: 2,802 in x and 1,152 down in
                                    // 120 VSyncs (seen in RAM); the table also gives PLAYER_STATE_SLIDE_BACKWARD
#define PLAYER_CLASS_SWIM 0xC0      // PLAYER_STATE_SWIM_STILL / _SWIM in room 0x08's river: Spike in the water, a
                                    // ring round him in one shot (seen in game); the table also gives
                                    // PLAYER_STATE_SWIM_HURT
// The next four classes: LEDGE seen at the top of Raining Lake room 0x02's palm trunk climbed with the stick up (Spike
// placed against it by hand, camera held by hand); PUSH in room 0x0F, Spike placed by hand beside the push block with
// his facing written toward it by hand and the left stick held toward it, camera held by hand; NO_HIT in room 0x46's
// boss fight with Spike's position held in the air by hand; DEATH in room 0x05, Spike placed by hand on a spot that
// killed him (what killed him not told apart). Cookies held at 5 by hand in each.
#define PLAYER_CLASS_LEDGE 0x60     // PLAYER_STATE_LEDGE_HANG / _LEDGE_CLIMB at the trunk's top (seen in RAM); read by
                                    // the area box's height offset, the jump when the ground is lower than him after an
                                    // area-box move, the 'M' link (no start) and the collision centre (below his
                                    // position, not above) (from the code)
#define PLAYER_CLASS_PUSH 0x70      // state 0x2A, set 0's one state in it: the block moved 769 in x on those rows (seen
                                    // in RAM); the push block follows Spike's move only in this class (from the code)
#define PLAYER_CLASS_NO_HIT 0xD0    // set 0's hurt states 0x1D-0x21, PLAYER_STATE_LEAVE_STAGE, _LAND_HURT and 0x4D;
                                    // both its readers, in the contact handling, return before any hurt (from the
                                    // code); seen in RAM with PLAYER_STATE_HURT and 0x1E only
#define PLAYER_CLASS_DEATH 0xE0     // PLAYER_STATE_DEATH / _DEATH_END (seen in RAM); set 0 also gives _PIT_FALL, _DROWN
                                    // and _DROWN_END; its six readers: not in control, no water entry, no second death,
                                    // the no-cookies test false, no floor-shape contact, no mode-1 collision query
                                    // (from the code)
// FLY, seen in RAM in Fossil Field room 0x01: heldGadget written 6 (the Propeller) by hand, the right stick then turned
// by hand round eight points, 2 VSyncs each, for 240 VSyncs, cookies held at 5 by hand. The state table gives it only
// the Propeller set's PLAYER_PROP_TAKE_OFF / _FLY; stateFlags read 0x51 on those rows (0x13 standing). Its readers,
// from the code: the camera follow's three tests: in this class, while the camera's moveY is above 0, it moves its
// target down and its eye up by moveY << 6, and its screen-y limit is 0x30 instead of 0x20.
#define PLAYER_CLASS_FLY 0x50

// Player.stateFlags' low nibble, named from the debug menu's text: the row of the monkeys' sight table
// (MonParams.sight[8], a sight distance per row) that Spike's state picks. The MON PRM page binds its eight rows
// labelled TO-MEI, RUN, WALK, SEISHI, HAI+FURI, HAI, FUSE and MARU to sight[0] .. sight[7] in that order (the loop in
// DebugMenu_SetupMonParams_80043110). Monkey_DetectTarget_800405E4 indexes sight[] with this nibble, so the value k is
// the row labelled k (RUN's row for the RC car; MARU's row also read on its own, and a target in MARU within range
// detected without the facing-angle and line-of-sight tests); Monkey_TargetNear_800361D4 only tests whether the nibble
// is below WALK and then reads RUN's row (MARU's row also read, for action 0x33 and as its last test). Written with a
// class nibble: by the state table, the ridden boats (RUN, class 0: no reader takes class 0), the tanks (WALK, class 0)
// and the idle-anim player mode (WALK, class 0x10). The HUD's unused debug bar also reads it, as a length ((8 - k) *
// 32). The same names index fixed rows elsewhere in the monkey code (Monkey_DecideCalm_80037928 the SEISHI and RUN
// rows, Monkey_Think_800412D0 the MARU row). Only these rows have code sites; nothing was recorded for them.
#define PLAYER_SIGHT_MASK 0xF
#define PLAYER_SIGHT_RUN 1
#define PLAYER_SIGHT_WALK 2
#define PLAYER_SIGHT_SEISHI 3
#define PLAYER_SIGHT_MARU 7

// Player.flags / prevFlags: requests to Player_Update, each bit set by one function (field 0xE0).
// From the code (the setters); BOARD was seen in game (Vehicle_RequestBoard_8009B490).
#define PLAYER_FLAG_ROOT_MATRIX 0x1     // Player_SetRootMatrix_80066E0C
#define PLAYER_FLAG_CLIMB 0x2           // Player_SetClimb_80066E88 -> PLAYER_MODE_CLIMB
#define PLAYER_FLAG_SEGMENT 0x4         // Player_SetSegment_80066EEC -> PLAYER_MODE_SEGMENT
#define PLAYER_FLAG_PUSH 0x8            // Player_SetPush_80066F4C -> PLAYER_STATE_PUSHED
#define PLAYER_FLAG_BOARD 0x10          // Vehicle_RequestBoard_8009B490 -> Player_SetMode(PLAYER_MODE_BOAT)
#define PLAYER_FLAG_LEAVE_STAGE 0x20    // Game_UpdateExit's TRANSITION_LEAVE_STAGE_END -> PLAYER_MODE_WARP_OUT
#define PLAYER_FLAG_BOUNCE 0x40         // Player_SetBounce_80066F94 -> PLAYER_STATE_BOUNCE
#define PLAYER_FLAG_LANDED 0x4000000    // PlayerAct_Land_800667D0


// Game.inputLock's only nonzero value (Player_SetMode modes 0xB / 0xE); every reader tests for it.
#define INPUT_LOCKED 0xB

extern void Player_SetMode_8007B3D4(s32);
extern s32 Player_LimitVelChangeXZ_800669FC(s32);

// defined elsewhere; declared here for the prototypes below
struct MatrixRot;
struct ObjFileHdr;
struct PushDir;
struct Zako;

extern s32 Player_IsWithinBoxXZ_80056F8C(struct Zako *z, s32 range);
extern s32 Player_WithinXZ_80057114(s32 x, s32 z, s32 radius);

// src/game/player/player.c
extern void Vec_TurnTowardXZ_80066CF0(SVECTOR *target, SVECTOR *dir, s32 step);
extern void Player_SetRootMatrix_80066E0C(struct MatrixRot *m, s32 tx, s32 ty, s32 tz);
extern void Player_SetSegment_80066EEC(Vec3u *a, Vec3u *b);
extern void Player_SetPush_80066F4C(struct PushDir *dir, s32 timer);
extern void Player_Update_800607E0(void);
extern void Player_Draw_80063688(void);
extern void Player_TryLedgeGrab_80063F24(void);
extern void Player_SetState_80064268(s32 newState);
extern void Player_SetClimb_80066E88(s16 x, s16 y, s16 z, s16 radius, s32 height, s32 toLedge);
extern void Player_SetBounce_80066F94(void);
extern s32 Gadget_CanSwitch_80066FB0(void);
extern void Player_SwapStateForGadget_80067A7C(void);
extern void Player_UpdateEyes_80067B50(void);
extern void Player_SetEyeTexture_80067C68(s32 index);
extern void Player_PlaySE_800689CC(s32 id);
extern s32 Player_IsSwimming_80068BDC(void);

// src/game/player/player_shot.c
#ifndef DECLARES_Slingshot_DrawLockOnRing_80085ED8
extern void Slingshot_DrawLockOnRing_80085ED8(s16 x, s16 y, s32 n);
#endif
extern void PlayerShots_Clear_80085300(void);
extern s32 PlayerShot_Fire_80085700(void *pos, void *dir, s32 kind);
extern void PlayerShots_Update_800857CC(void);

// src/game/rooms/room_enter.c
extern void Player_SetIdleAnim_80032AFC(struct ObjFileHdr *file);
#ifndef DECLARES_Player_WarpToEntrance_80032D58
extern s32 Player_WarpToEntrance_80032D58(s16 dirSign, s16 room, s16 entrance);
#endif
extern s32 Player_Init_8003274C(void);

// src/game/enemies/zako_util.c
extern s32 Player_IsWithinBoxXYZ_80056ECC(struct Zako *z, s32 range);

// src/game/gadgets/gadget.c
extern void Player_EndFreeze_8007BCFC(void);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
#ifndef DECLARES_D_800B4E30_idleAnim
extern struct IdleAnim *D_800B4E30_idleAnim;
#endif
#ifndef DECLARES_D_800B4E40_playerFootPoint
extern SVECTOR D_800B4E40_playerFootPoint;
#endif
#ifndef DECLARES_D_800B4E48_playerBodyPoint
extern u8 D_800B4E48_playerBodyPoint[];
#endif
extern KakeruParams D_800EC0D0_kakeruParams;
#ifdef APE_NATIVE
#define D_800EC0D4_gravt  D_800EC0D0_kakeruParams.gravt
#define D_800EC0DC_jump2  D_800EC0D0_kakeruParams.jump2
#define D_800EC0E0_jump3  D_800EC0D0_kakeruParams.jump3
#define D_800EC0E4_jump4  D_800EC0D0_kakeruParams.jump4
#define D_800EC0EC_tobim  D_800EC0D0_kakeruParams.tobim
#define D_800EC0F4_runsp  D_800EC0D0_kakeruParams.runsp
#else
extern s32 D_800EC0D4_gravt;
#endif
#ifdef APE_NATIVE
/* On PS1 these globals alias into D_800EC2A0_player at fixed byte offsets.
   On native 64-bit the struct layout differs, so redirect them to fields. */
#define D_800EC2C4_playerPosX    D_800EC2A0_player.posX
#define D_800EC2C8_playerPosY    D_800EC2A0_player.posY
#define D_800EC2CC_playerPosZ    D_800EC2A0_player.posZ
#define D_800EC2D0_playerMoveX   D_800EC2A0_player.moveX
#define D_800EC2D4_playerMoveY   D_800EC2A0_player.moveY
#define D_800EC2D8_playerMoveZ   D_800EC2A0_player.moveZ
#define D_800EC2F0_playerContact D_800EC2A0_player.contact
#define D_800EC2F8_playerFloorObj D_800EC2A0_player.floorObj
#define D_800EC2FC_playerAnimFrame D_800EC2A0_player.animFrame
#define D_800EC2FE_playerState   D_800EC2A0_player.state
#define D_800EC300_playerDir     (*(u8 (*)[8])&D_800EC2A0_player.dir)
#define D_800EC310_playerStateFlags D_800EC2A0_player.stateFlags
#define D_800EC32C_playerBlendTimer D_800EC2A0_player.blendTimer
#define D_800EC388_playerCookies D_800EC2A0_player.cookies
#define D_800EC38A_playerHurtTimer D_800EC2A0_player.hurtTimer
#define D_800EC38F_playerKnockbackHits D_800EC2A0_player.knockbackHits
#define D_800EC392_heldGadget    D_800EC2A0_player.heldGadget
#define D_800EC3A0_playerFlyTimer D_800EC2A0_player.flyWarpTimer
#define D_800EC2BC_playerRootTrans D_800EC2A0_player.rootTrans
#define D_800EC2F3_playerContactByte3 ((u8*)&D_800EC2A0_player.contact)[3]
#define D_800EC304_playerDirZ    D_800EC2A0_player.dir.vz
#define D_800EC314_playerTargetDir (*(s32*)&D_800EC2A0_player.targetDir)
#define D_800EC32E_playerAnimSpeed D_800EC2A0_player.animSpeed
#define D_800EC334_playerRootMat (*(MatrixRot*)&D_800EC2A0_player.rootMat)
#define D_800EC378_playerPushDir (*(s32*)&D_800EC2A0_player.pushDir)
#define D_800EC38E_playerVelSettled D_800EC2A0_player.velSettled
#define D_800EC390_playerHurtLatch D_800EC2A0_player.hurtLatch
#define D_800EC398_playerColourTarget (*(u32*)D_800EC2A0_player.colourTarget)
#define D_800EC3D8_playerArea    D_800EC2A0_player.area
#else
#ifndef DECLARES_D_800EC2C4_playerPosX
extern s32 D_800EC2C4_playerPosX;
#endif
extern s32 D_800EC2C8_playerPosY;
extern s32 D_800EC2CC_playerPosZ;
extern s32 D_800EC2D4_playerMoveY;
extern u32 D_800EC2F0_playerContact;
#ifndef DECLARES_D_800EC2F8_playerFloorObj
extern s16 D_800EC2F8_playerFloorObj;
#endif
extern u16 D_800EC2FE_playerState;
#ifndef DECLARES_D_800EC300_playerDir
extern u8 D_800EC300_playerDir[];
#endif
#ifndef DECLARES_D_800EC310_playerStateFlags
extern s32 D_800EC310_playerStateFlags;
#endif
extern s16 D_800EC32C_playerBlendTimer;
extern s16 D_800EC388_playerCookies;
extern s16 D_800EC38A_playerHurtTimer;
extern s8 D_800EC392_heldGadget;
extern s16 D_800EC3A0_playerFlyTimer;
#endif
extern PlayerAnimSet D_800F4EA0_playerAnimSets[11];
extern SwimState D_800F5290_swim;
extern s32 D_800F52A0_swimShotTimer;

#endif
