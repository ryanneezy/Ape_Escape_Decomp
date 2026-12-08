#ifndef GADGET_H
#define GADGET_H

// Types other files define, for the prototypes below.
struct CaptureModel;

// The gadget state D_800F51E0_gadgets, 0xA8 bytes (Game_ResetActors_80010B50 zeroes 0x2A words).
// +0x04..+0x53 belongs to whichever gadget is held: Gadget_Switch_8007ACC4 sets it up for the
// new gadget, so the per-gadget views overlap in `u`. Gadget ids: 0 Stun Club, 1 Time Net,
// 2 Monkey Radar, 3 Slingshot, 4 Dash Hoop, 5 Magic Punch, 6 Propeller, 7 RC Car.
// Several fields are also reached through absolute aliases, which stay as they are:
// D_800F51E6_punchReach = u.magicPunch.reach,
// D_800F51EC_slingForkL/F4 = u.slingshot.forkL/pouch, D_800F5204_slingPouchSet = u.slingshot.pouchSet,
// D_800F5224_clubSpinHold = u.stunClub.spinHold, D_800F5234_captureTimer = captureTimer, D_800F5240_netPosX = netPos.vx,
// D_800F526B_gadgetButtonCross = buttons[3], D_800F527C_ammoPanelIn = ammoPanelIn, D_800F5281_slingAmmoFlash = slingAmmoFlash,
// D_800F5283_gadgetShown = shown, D_800F5284_gadgetsOwned = owned.

struct Monkey;

typedef struct Gadgets {
    u32 vehicleFlags;           // 0x00 VEHICLE_FLAG_*: the room's vehicle (Room_Enter), the one placed (Vehicle_Place)
    union {
        struct {                // gadget 0
            MATRIX mat;             // 0x04 club matrix; its points are transformed into outer/inner
            s32 unk24;              // 0x24 zeroed by StunClub_ResetState
            s16 stretch;            // 0x28 club stretch: StunClub_Update passes stretch + 0x800 to StunClub_DrawModel as the y-scale of the club model; StunClub_InitSpin sets 0
            s16 stretchSpeed;       // 0x2A added to stretch each frame
            s16 accel;              // 0x2C added to stretchSpeed each frame
            s16 pad2E;
            u8 pad30[4];
            SVECTOR outer;          // 0x34 club point from model 9 vertex 8: the end farther from Spike, sweeping ~1.8x wider in a swing
                                    //      (seen in game); trail lo point, hit spheres (Trail_Push, Gadget_SpawnHitSpheres)
            SVECTOR inner;          // 0x3C club point from model 9 vertex 9: the end nearer Spike (seen in game); trail hi point
            s16 spinHold;           // 0x44 5 at spin start (PlayerAct_ClubSpinStart), counts down; the spin continues while nonzero
            s16 unk46;
            s16 voice;              // 0x48 SE 0x3D voice while spinning (-1 = none)
            s16 unk4A;              // 0x4A 0x1000 after StunClub_ResetState
            void *hitA;             // 0x4C collision shapes from Gadget_SpawnHitSpheres (Player_Update rumbles on a hit)
            void *hitB;             // 0x50
        } stunClub;
        struct {                // gadget 2
            SVECTOR dir;            // 0x04 radar facing, turned toward the right stick (Vec_TurnTowardXZ)
            s32 unkC;               // 0x0C zeroed by Radar_ResetGadget
            s32 unk10;              // 0x10 zeroed by Radar_ResetGadget
            s16 voiceSearch;        // 0x14 SE 0x25 voice (-1 = none)
            s16 voiceSignal;        // 0x16 SE 0x26 voice, pitch from the signal strength
            struct Monkey *target;  // 0x18 monkey found by Radar_SignalStrength (the camera's radar target)
            s32 hasTarget;          // 0x1C 1 when target is set
        } radar;
        struct {                // gadget 3
            SVECTOR forkR;          // 0x04 band end on the fork (model vertex 1); Spike's right tine: in the running game raising +0x0C moves the band end on his left
            SVECTOR forkL;          // 0x0C band end on the fork (model vertex 5)
            SVECTOR pouch;          // 0x14 band middle: Spike's hand while pulling, else eased to the fork midpoint
            u8 pad1C[8];
            s16 pouchSet;           // 0x24 0 until pouch is first set (Gadget_Switch clears it)
        } slingshot;
        struct {                // gadget 4
            s16 dashing;            // 0x04 1 while dashing (PlayerCond_HoopDashing); the game's help text calls this the "dash shield" (PAL .bin 0x298F8E)
            s16 dashStart;          // 0x06 1 on the frame the dash starts (Player_Update consumes it: SE 0x27)
            s32 charge;             // 0x08 spin charge; the dash starts above 0x140 and burns it down
            void *hoops[3];         // 0x0C collision shapes spawned each dash frame
            s16 stickX;             // 0x18 right-stick offset
            s16 unk1A;              // 0x1A
            s16 stickZ;             // 0x1C
            s16 pad1E;
            s16 voiceSpin;          // 0x20 SE 0x2C voice (-1 = none)
            s16 voiceDash;          // 0x22 handle of the looped SE 0x2D started by DashHoop_Update (-1 = none); Gadget_StopSounds stops it with id 0x2C
        } dashHoop;
        struct {                // gadget 5
            s16 reachTarget;        // 0x04 arm extension target (0x400 rest .. 0x1000)
            s16 reach;              // 0x06 eased toward reachTarget; drawn by MagicPunch_Draw
            s16 state;              // 0x08 MAGICPUNCH_*
            s16 padA;
            SVECTOR fist;           // 0x0C fist position (MagicPunch_Draw)
            void *fistShape;        // 0x14 collision shape 0xD
            void *armShape;         // 0x18 collision shape 0xC
        } magicPunch;
        struct {                // gadget 6
            s16 voiceA;             // 0x04 SE 0x1D voice (states 0x80-0x82)
            s16 voiceB;             // 0x06 SE 0x1E voice (states 0x83-0x84)
            s32 playing;            // 0x08 0 none, 1 voiceA, 2 voiceB
        } propeller;
    } u;
    s16 captureTimer;           // 0x54 capture countdown (0x26 from Player_SetMode(8); Capture_Update)
    u8 pad56[0xA];              // 0x56 only the whole-block clears (Game_ResetActors_80010B50, DemoRoom_Main_80136000 in bns.0D9000) touch it; no other
                                //      access in retail or the prototype
    SVECTOR netPos;             // 0x60 Time Net position last frame
    SVECTOR netSwing;           // 0x68 net lag (position change << 6, clamped), bends the net model
    u8 pad70[0x18];             // 0x70 only Game_ResetActors_80010B50's clear of the whole block touches it; no other
                                //      access in retail or the prototype
    s8 buttons[4];              // 0x88 gadget on Triangle, Square, Circle, Cross (-1 = none)
    u8 savedButtons[4];         // 0x8C Gadget_SaveLoadout / Gadget_RestoreLoadout
    s32 savedHeld;              // 0x90 held gadget saved with them
    s16 cursorX;                // 0x94 HUD cursor on the held gadget's button
    s16 cursorY;                // 0x96
    s16 ammoPanelX;             // 0x98 Slingshot ammo panel x: slides in by 10 a frame to 300, out as 2x + 10 until past 400 (Hud_DrawSlingshotAmmo_8008146C)
    s16 ammoCycleTimer;          // 0x9A 28 when the Slingshot ammo type cycles (Gadget_Switch), counted down by Hud_DrawSlingshotAmmo; nothing
                                //      else reads it and forcing it changes no pixel (seen in game)
    s16 ammoPanelIn;            // 0x9C 1 slides the ammo panel in
    s16 unk9E;                  // 0x9E only the whole-block clears (Game_ResetActors_80010B50, DemoRoom_Main_80136000 in bns.0D9000) touch it; no other
                                //      access in retail or the prototype
    u8 slingAmmoType;           // 0xA0 selected Slingshot ammo row: 0 normal (never used up), 1 flash, 2 guided. The game help text (PAL .bin 0x29860A, game font) lists "normal bullets", "flash bullets", "guided bullets" and says only normal bullets are endless; Slingshot_Fire_8007AAF8 never spends row 0, and only row 2 turns on the lock-ons (Slingshot_UpdateGadget_8009AE40 -> Slingshot_UpdateLockOn_8007A38C, PlayerShot_Spawn mode 3 homes on lockOn). R3 cycles it (Slingshot_UpdateGadget_8009AE40 -> Gadget_Switch_8007ACC4(3, 3): +1 mod 3, ammoCycleTimer 28, SE 3); the help text: change the bullets by pushing the right stick in (PAL .bin 0x29874C)
    u8 slingAmmoFlash;          // 0xA1 flash bullets left (row 1)
    u8 slingAmmoGuided;         // 0xA2 guided bullets left (row 2)
    u8 shown;                   // 0xA3 held gadget shown (Gadget_SetShown)
    s32 owned;                  // 0xA4 owned-gadget mask, bit per id
} Gadgets;

// Gadgets.vehicleFlags. From the code: Room_Enter_80031B80 sets bit 0 for a room-file section 64 (Vehicle_Init kind 1)
// and bit 1 for a section 65 (kind 2); Vehicle_Place_8009B658 sets bit 2 for kind 1 and bit 3 for kind 2; when Spike
// boards (PLAYER_FLAG_BOARD, in the normal player mode) Player_Update_800607E0 puts him in PLAYER_MODE_BOAT with bit 3,
// else in PLAYER_MODE_TANK with bit 2 while the tank's hp is above 0. Load printouts (no record, no input): Jungle
// River room 0x08 0xA (Spike in PLAYER_MODE_BOAT in a scene saved riding there), Specter's Factory room 0x38 0x5
// (PLAYER_MODE_TANK in a scene saved riding there), rooms 0x01, 0x0F, 0x2A and 0x37 0.
#define VEHICLE_FLAG_TANK_IN_ROOM 0x1
#define VEHICLE_FLAG_BOAT_IN_ROOM 0x2
#define VEHICLE_FLAG_TANK_PLACED 0x4
#define VEHICLE_FLAG_BOAT_PLACED 0x8

// Gadgets.u.magicPunch.state, seen in Fossil Field room 0x01 in two runs, the Magic Punch put in Spike's hand by a
// RAM write and cookies held at 5 by hand, each punch the right stick held 30 VSyncs. First run: Spike placed 100
// above the floor 150 in x from a grey block's side (he dropped 100: PLAYER_STATE_FALL, then 0x25) and his facing
// written toward it; the stick's first hold came while he landed and started no punch. Second run: no placement.
// Spike turned with the stick in two of the three punches. In the shots the fist is a red rounded shape at the end
// of a yellow coiled strip.
#define MAGICPUNCH_IDLE 0               // no punch; back at the punch's end, or 3 and 4 rows after the stick was let go
#define MAGICPUNCH_PUNCHING 1           // from the punch's first row (Player.state 0x80): 4, 10 and 26 VSyncs; the arm
                                        // out (seen in game); from the code the fist's two hit shapes are made while
                                        // it is 1 (and in Player.state 0x82 with the stick pushed). With nothing
                                        // touched it ended at the punch animation's frame 13 (from the code; the
                                        // frame read 12 on that row) and went to MAGICPUNCH_IDLE
#define MAGICPUNCH_HIT_SURFACE 2        // the fist touched a surface (contact kind 0xA, which from the code is a room
                                        // surface's), 26 and 20 VSyncs, until the stick was let go; the arm
                                        // drawn back (seen in game). At the grey block the shots show the fist reaching
                                        // across its top toward a small figure standing there, then a white-yellow
                                        // flash where the figure had been (what the fist touched not told apart);
                                        // the other run's surface not told apart

// Model header of a rigid model (Model_BindRigid_80015D30).
typedef struct RigidModelHdr {
    u32 normalOfs;                   // 0x00 read as a u16 word offset from the header to vertCount SVECTORs (Model_EnvMapUVsRigid_80016D80); env-mapped models only
    u16 bone;                   // 0x04 bone the model hangs on (D_800E9D20_boneMats / D_800F47F0_poseMats index)
    u16 vertCount;              // 0x06 vertex count (Model_ProjectRigid_800161E0); verts are 8 bytes, so it also spaces the prim data in Model_BindRigid
    u16 colourCount;            // 0x08 CVECTOR colours lit by Model_Draw_80017CF4; also the words between the header (+0xC) and the vertex array
    u16 projToScratch;                   // 0x0A nonzero: Items_DrawModel / Items_DrawEnvModel project into the scratchpad (0x1F800080), but Model_DrawEnvOrLit picks the env-map path; no single meaning
    u32 colours[1];             // 0x0C the colour words (colourCount), then the vertices and the prims (Model_BindRigid_80015D30)
} RigidModelHdr;

// The gadget models: D_800EC120_gadgetModels[D_800EC410_game.gadgetModelCount], 0x10 bytes each,
// bound by Player_Init_8003274C with Model_BindRigid_80015D30 from the gadget model file. Entries 0..7
// are the gadgets by id (0 Stun Club ... 7 RC Car); later entries have their own aliases:
// 8 D_800EC1A0_waterNetModel, 9 the Stun Club's stretched part (StunClub_DrawModel), 10 D_800EC1C0_magicPunchFistModel,
// 11 D_800EC1D0_rcCarModel, 12 the dash shield (the help text's name, PAL .bin 0x298F8E / 0xC9E44: drawn by
// DashHoop_Draw_80098EAC only while u.dashHoop.dashing = 1, spun by the frame counter and scaled by
// (charge << 2) + 0x1000), 13 D_800EC1F0_waterNetShotModel. Also D_800EC130_timeNetModel / D_800EC13C_timeNetVerts = [1] / [1].verts,
// D_800EC140_radarModel, D_800EC150_slingshotModel, D_800EC160_dashHoopModel, D_800EC170_magicPunchArmModel,
// D_800EC180_propellerModel, D_800EC190_rcRemoteModel.
typedef struct GadgetModel {
    RigidModelHdr *model;       // 0x00 model header
    u8 *colours;                // 0x04 header + 0xC: the CVECTOR colours Model_Draw lights
    u8 *prims;                  // 0x08 data after the vertex array: polygon packets walked by Model_EmitPrims_800180D8
    SVECTOR *verts;             // 0x0C vertex array (header + 0xC + colourCount words), 8 bytes per vertex
} GadgetModel;

// Gadget ids: Player.heldGadget / prevGadget, Gadgets.buttons, Gadget_Switch_8007ACC4, and the order of the pause
// menu's SELECT GADGET help table D_800B2678_gadgetHelp, whose first string per entry is the gadget's on-screen name.
// Ids 8 (an animation set with no help entry) and 9 (set while
// riding a vehicle; Player_Draw draws nothing for it) have no name.
#define GADGET_STUN_CLUB 0
#define GADGET_TIME_NET 1
#define GADGET_RADAR 2          // "Monkey Radar"
#define GADGET_SLINGSHOT 3
#define GADGET_DASH_HOOP 4
#define GADGET_MAGIC_PUNCH 5
#define GADGET_PROPELLER 6
#define GADGET_RC_CAR 7

// Shot kinds: PlayerShot_Fire_80085700 / PlayerShot_Spawn_80085324's kind argument. Slingshot_Fire_8007AAF8
// fires 1, 2 (ammo row 1) or 3 (ammo row 2); the ridden tank (bns 078000 / 082800 TankRidden) fires 5 on R3
// and 4 on L3. Names from the game's help text: normal / flash / guided bullets (PAL .bin 0x298638-0x298659),
// and for the tank's sticks "the cannon" (R3) and "the machine gun" (L3) (0x2A5141 / 0x2A5163).
#define SHOT_NORMAL 1
#define SHOT_FLASH 2
#define SHOT_GUIDED 3
#define SHOT_MACHINE_GUN 4
#define SHOT_CANNON 5

// Projectile.state, seen in Fossil Field room 0x01 on three Slingshot shots at a type 0x03 (Spike placed 900 from it
// in x and turned to face it by hand before each, the Slingshot put in his hand by a RAM write, the right stick pulled
// back 12 VSyncs and let go, cookies held at 5 by hand). Every shot used slot 0. Seen in RAM only: no shot made out
// on screen.
#define PROJECTILE_FREE 0               // unused (between the shots); from the code PROJECTILE_ENDED and _TIMED_OUT
                                        // are freed the next update
#define PROJECTILE_ENDED 1              // 2 VSyncs, then PROJECTILE_FREE: shots 1 and 3, after 56 and 52 VSyncs flying;
                                        // the 0x03's life did not change (from the code a hit or a room surface ends
                                        // it, and which one was not told apart)
#define PROJECTILE_TIMED_OUT 2          // 2 VSyncs, then PROJECTILE_FREE: shot 2, on the row its life counter (29 at
                                        // the first flying row, one less each update) reached 0, after 58 VSyncs
#define PROJECTILE_FLYING 3             // from Projectile_Alloc: 56, 58 and 52 VSyncs

// Projectile.flags, given by Projectile_Set_80084C18's caller (0 from Projectile_Alloc_80084B98); Projectiles_Move is
// the only reader (from the code).
#define PROJECTILE_MOTION_MASK 0xF      // the motion mode Projectiles_Move switches on (from the code)
#define PROJECTILE_MOTION_GRAVITY 1     // motion mode 1: gravity is added to velY each update (from the code); only
                                        // the enemy shots of kind 10 are given it (0x21 / 0x41, from the code)
#define PROJECTILE_SURFACE_MASK 0x60    // the response to a room-surface contact: 0 steps back and ends; otherwise,
                                        // when moving down, 0x20 turns velY to -7/8 of itself and any other value
                                        // halves velX / velZ and turns velY to -1/2, then a velY above -gravity ends
                                        // it (from the code)
// One value of the surface response, from the code: Projectiles_Move_80084D64, its one reader, turns velY to -7/8 of
// itself on a room-surface contact while moving down (x / z kept), where any other non-zero value halves velX / velZ
// and turns velY to -1/2. Written with PROJECTILE_MOTION_GRAVITY by the enemy shots of kind 10 (param 0); param 1 gives
// 0x40 there, which stays a number.
#define PROJECTILE_SURFACE_BOUNCE 0x20
#define PROJECTILE_FLAG_TRAIL 0x10      // set only by Projectile_SetTrail_80084C44; the trail strip is drawn while it
                                        // is set (from the code). Seen in RAM in Fossil Field room 0x01 on a Slingshot
                                        // shot (the Slingshot put in Spike's hand by a RAM write, his facing written by
                                        // hand, the right stick held back 12 VSyncs and let go): flags read 0x10 from
                                        // the shot's first row (PROJECTILE_FLYING for 6 VSyncs) on, and stayed 0x10
                                        // after it was freed; no gravity, velY 0. An earlier stick hold made no shot
                                        // (Spike's state 0x80, then 0x81 for 2 VSyncs, the second after the hold
                                        // ended); never hurt.

// A slingshot lock-on: D_800F5150_slingLockOns[3], 8 bytes each. Slingshot_UpdateLockOn_8007A38C adds the target
// the aim ray finds (Slingshot_AddLockOn_8007A4EC) and draws a ring on each one (Slingshot_DrawLockOnRing_80085ED8);
// PlayerShot_Fire_80085700 kind 3 fires one shot at each (the three rounds of one guided bullet: the game's help
// text: "3 rounds to one set", PAL .bin 0x2BE48F); Slingshot_ClearLockOns_8007A364
// clears them.
typedef struct SlingLockOn {
#ifdef APE_NATIVE
    uintptr_t target;       // 0x00 the locked object (widened for 64-bit)
#else
    s32 target;             // 0x00 the locked object (Target_FindAlongDir_8007CE5C), 0 = free
#endif
    s16 ring;               // 0x04 8 when locked, counts down to 0: the ring's size (Slingshot_DrawLockOnRing_80085ED8's n)
} SlingLockOn;

// defined elsewhere; declared here for the prototypes below
struct Projectile;

// src/game/gadgets/gadget.c
#ifndef DECLARES_Gadget_SpawnHitSpheres_8007C4C8
extern void Gadget_SpawnHitSpheres_8007C4C8(s32 unused, s16 radius, s16 attack, s16 collFlags);
#endif
extern void Gadget_StopSounds_8007A1E0(s32 gadget);
extern void Slingshot_ClearLockOns_8007A364(void);
extern void Slingshot_UpdateLockOn_8007A38C(void);
extern void MagicPunch_Update_8007A574(void);
extern void Slingshot_Fire_8007AAF8(void);
extern s32 Gadget_Switch_8007ACC4(s32 a, s32 b);
extern void Vehicle_ClearFlags_8007B018(void);
extern void Gadget_SetupOnRoomEnter_8007B1CC(void);
extern void Gadget_Give_8007B3B8(s32 mask);
extern void Capture_InitModel_8007BD14(void);
extern void Capture_Update_8007C300(void);
extern void WaterNet_ShotStart_8007C678(void);
extern void WaterNet_ShotUpdate_8007C72C(void);
extern void Gadget_RestoreLoadout_8007CA70(void);
extern s32 Gadget_CanUse_8007CAA8(s32 unused);
extern void MagicPunch_Draw_8007CB40(MATRIX *base, s32 stretch, s32 setFist);
extern void Gadget_SetShown_8007CD6C(s32 shown);

// src/game/gadgets/projectile.c
extern struct Projectile *Projectile_Alloc_80084B98(void);
extern void Projectile_Set_80084C18(struct Projectile *p, SVECTOR *pos, s16 *vel, u8 flags);
extern void Projectile_SetTrail_80084C44(struct Projectile *p, s32 trail);
extern void Projectile_SetLife_80084C88(char *proj, char life);
extern void Projectile_SetHitEffect_80084D48(struct Projectile *p, s16 effect, u8 hitSE, u8 surfaceSE);
extern void Projectiles_Init_80084B30(void);
extern void Projectiles_UpdateAll_80084B70(void);

// src/game/gadgets/time_net.c
#ifdef APE_NATIVE
extern void TimeNet_InitModel_80099090(uintptr_t model);
#else
extern void TimeNet_InitModel_80099090(s32 model);
#endif
extern void TimeNet_Draw_800990CC(void);

// src/game/items/item.c
extern void Items_Drop_80083B78(s32 type, void *pos, s32 spawnMode, s32 mode);
extern void Items_SpawnRoom_80083540(void);
extern void Items_UpdateAndDraw_80084668(void);
extern void Items_ClearCollected_80084894(void);
extern void Items_StoreCollected_800848BC(void);
extern void Room_EmptyStub_80084980(void);

// src/game/gadgets/stun_club.c
extern void StunClub_Update_8009A8E0(void);
extern void StunClub_DrawModel_8009ACD4(MATRIX *mtx, MATRIX *poseMat, s32 stretch);

// src/game/gadgets/slingshot.c
extern void Slingshot_UpdateGadget_8009AE40(void);
extern void Propeller_Update_8009B2A0(void);

// src/game/gadgets/radar.c
extern void Radar_ResetGadget_80099E00(void);
extern void Radar_UpdateGadget_80099E50(void);
extern s32 Radar_CanTrackMonkey_8009A25C(struct Monkey *m);
extern void Radar_DrawGadgetModel_8009A654(MATRIX *mat, MATRIX *poseMat, SVECTOR *dir, s32 angle);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
extern u8 D_800B2972_coinRiseTimer;
extern GadgetModel D_800EC120_gadgetModels[];
#ifdef APE_NATIVE
#define D_800EC130_timeNetModel         D_800EC120_gadgetModels[1]
#define D_800EC13C_timeNetVerts         D_800EC120_gadgetModels[1].verts
#define D_800EC140_radarModel           (&D_800EC120_gadgetModels[2])
#define D_800EC150_slingshotModel       D_800EC120_gadgetModels[3]
#define D_800EC160_dashHoopModel        D_800EC120_gadgetModels[4].model
#define D_800EC170_magicPunchArmModel   D_800EC120_gadgetModels[5]
#define D_800EC180_propellerModel       D_800EC120_gadgetModels[6]
#define D_800EC190_rcRemoteModel        (&D_800EC120_gadgetModels[7])
#define D_800EC19C_rcRemoteVerts        D_800EC120_gadgetModels[7].verts
#define D_800EC1A0_waterNetModel        D_800EC120_gadgetModels[8]
#define D_800EC1C0_magicPunchFistModel  D_800EC120_gadgetModels[10]
#define D_800EC1D0_rcCarModel           D_800EC120_gadgetModels[11]
#define D_800EC1F0_waterNetShotModel    D_800EC120_gadgetModels[13]
#define D_800EC200_captureNetSwimModel  D_800EC120_gadgetModels[14]
#define D_800EC230_radarSignalModel     D_800EC120_gadgetModels[17]
#define D_800EC240_propellerFlyModel    D_800EC120_gadgetModels[18]
#else
extern GadgetModel D_800EC180_propellerModel;
extern GadgetModel D_800EC190_rcRemoteModel[];
#ifndef DECLARES_D_800EC1A0_waterNetModel
extern GadgetModel D_800EC1A0_waterNetModel;
#endif
extern GadgetModel D_800EC240_propellerFlyModel;
#endif
#ifndef DECLARES_D_800F4CF0_itemModels
extern GadgetModel D_800F4CF0_itemModels[24];
#endif
extern SlingLockOn D_800F5150_slingLockOns[3];
#ifndef DECLARES_D_800F5170_captureModel
extern struct CaptureModel D_800F5170_captureModel;
#endif
extern Gadgets D_800F51E0_gadgets;
extern u8 D_800F5281_slingAmmoFlash;
#ifndef DECLARES_D_800F5284_gadgetsOwned
extern u32 D_800F5284_gadgetsOwned;
#endif

#endif
