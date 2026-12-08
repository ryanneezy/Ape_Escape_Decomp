#ifndef VEHICLE_H
#define VEHICLE_H

#include "roomobj.h"

// The vehicle: one rideable object per stage, pointed to by D_800B4E84_vehicle.
// Vehicle_Init_8009B4AC allocates it with Mem_BumpAlloc_8008C298(0xAC), sets up its model and
// installs the stage overlay's callbacks (D_800B4E80_boatRiddenCb / 88 / 8C / 90) for levels
// 4, 12, 21, 22 and 33; Vehicle_Place_8009B658 places it on a room object. `kind` 1 is
// boarded as player mode 1 (D_800EC410_game.playerMode) and has hit points and two
// guns (bns 078000 / 082800, the tank; the game's help text calls the right stick the cannon and
// the left stick the machine gun, PAL .bin 0x2A5141 / 0x2A5163); kind 2 is boarded as player mode 3
// and is paddled with both sticks (bns 037800 / 050800, the boat).
// The first 0x60 bytes are the object header shared with the player
// (include/player.h); the names there match where the object uses the slot. 0x30-0x5E are
// unkXX: seen in game with the tank and the boat idle and ridden, nothing read or wrote them.
// Local types in the stage overlays
// ran to 0x140 bytes, but no code touches anything past 0xAB: the extra fields
// were copied from the player's layout and are really D_800EC2A0_player's.

// One stick sample (PadSample, include/pad.h) as four bytes. The boat overlay
// copies D_800E5480_padStick into Vehicle.extra.oar.sticks as a byte-aligned struct (lwl/lwr).
typedef struct PadSampleBytes {
    s8 rightX;              // 0x0
    s8 rightY;              // 0x1
    s8 leftX;               // 0x2
    s8 leftY;               // 0x3
} PadSampleBytes;

// 0x90-0xAB: kind 1 keeps a second model there, kind 2 its paddling state.
typedef struct VehicleOars {
    u8 pad00[0x10];         // 0x00 no access in retail or the prototype
    PadSampleBytes sticks;  // 0xA0 D_800E5480_padStick each frame, then overwritten with the rowing sweep; poses the oars
    s16 rightHold;          // 0xA4 frames the right stick is held up (+) / down (-), clamped to +-0xF
    s16 leftHold;           // 0xA6 same for the left stick
    s16 rightAngle;         // 0xA8 right oar sweep angle, +-0x100 per frame while rightHold is saturated
    s16 leftAngle;          // 0xAA left oar sweep angle; unlike rightAngle not reset when the stick is released (copied from
                            //      rightAngle when both sticks are held the same way)
} VehicleOars;

typedef union VehicleExtra {
    u8 subModel[0x1C];      // kind 1: second model, Model_BindRigid_80015D30 from the stage data's third block; drawn at (0, -0xC8, 0x20) off D_800E9D20_boneMats
    VehicleOars oar;       // kind 2
} VehicleExtra;

typedef struct Vehicle {
#ifdef APE_NATIVE
    void *model;                // 0x00  (SkinnedModel.model)
    void *colours;              // (SkinnedModel.colours)
    void *prims;                // (SkinnedModel.prims)
    void *bones;                // (SkinnedModel.bones)
    u8 *verts;                  // (SkinnedModel.verts)
    MATRIX *boneMats;           // (SkinnedModel.boneMats)
    uintptr_t animData;         // (SkinnedModel.anim)
#else
    s32 model;              // 0x00 model header (Model_Bind_80015AE0)
    u8 pad04[0xC];          // 0x04 same bytes as the model slots SkinnedModel.bones/colours/prims (Model_Bind_80015AE0,
                            //      Model_Draw_80017CF4 get this object as its model)
    u8 *verts;              // 0x10 vertex array
    MATRIX *boneMats;           // 0x14 MATRIX * per bone (D_800E9D20_boneMats; Matrix_FromDirXZ_80014824(dir, boneMats))
    s32 animData;           // 0x18 animation data; the boat swaps it into the player's to pose Spike
#endif
    s16 rootTrans[3];       // 0x1C root-bone translation (pos, y - 0x80)
    s32 posX;               // 0x24 position
    s32 posY;               // 0x28
    s32 posZ;               // 0x2C
    s32 unk30;                  // 0x30 player-header slot (Player.moveX); no access with the tank or boat idle or
                                //      ridden (seen in game); none in the prototype
                                //      either
    s32 unk34;                  // 0x34 same evidence as unk30; none in the prototype either
    s32 unk38;                  // 0x38 same evidence as unk30; none in the prototype either
    SVECTOR unk3C;              // 0x3C same evidence as unk30; none in the prototype either
    s16 unk44;                  // 0x44 collision-radius slot in Player / RCCar; same evidence as unk30; none in the
                                //      prototype either
    s16 unk46;                  // 0x46 same evidence as unk30; none in the prototype either
    s16 unk48;              // 0x48 the shared object layout's CollisionShape slot (attack); no access in retail or the
                            //      prototype
    s16 unk4A;                  // 0x4A same evidence as unk30; none in the prototype either
    s16 unk4C;                  // 0x4C same evidence as unk30; none in the prototype either
    s16 unk4E;              // 0x4E the shared object layout's CollisionShape slot (life); no access in retail or the
                            //      prototype
    u32 unk50;                  // 0x50 same evidence as unk30 (the tank's damage reads D_800EC2A0_player.contact); none
                                //      in the prototype either
    u8 pad54[4];                // 0x54 the shared object layout's CollisionShape slot (unk30); no access in retail or
                                //      the prototype
    s16 unk58;                  // 0x58 floor-object slot in Player / RCCar; same evidence as unk30; none in the
                                //      prototype either
    u16 pad5A;                  // 0x5A no access in retail or the prototype
    u16 unk5C;                  // 0x5C same evidence as unk30; none in the prototype either
    u16 pad5E;                  // 0x5E the shared object layout's SkinnedModel slot (animId); no access in retail or
                                //      the prototype
    SVECTOR dir;            // 0x60 facing direction (sin, 0, cos of the spawn angle; Spike takes it when boarding)
    SVECTOR yAxis;             // 0x68 the model's Y axis ((0, 0x1000, 0) at spawn = world down; Matrix_FromDirYAxis_80014AA4(dir, yAxis))
    RoomObj *roomObj;       // 0x70 &D_800EC410_game.roomObjs[roomObjIdx]: its position follows the object, flags bit 15 while ridden
    s32 roomObjIdx;         // 0x74
    s16 savedX;             // 0x78 restore position: the spawn position; the boat updates it while in water
    s16 savedY;             // 0x7A   (area kind 1) and returns there when it grounds, the tank's reset
    s16 savedZ;             // 0x7C   callback returns there
    s16 pad7E;              // 0x7E no access in retail or the prototype
    SVECTOR savedDir;       // 0x80 spawn facing, restored into dir by the tank's reset callback
    s32 kind;               // 0x88 1 or 2 (Vehicle_Place_8009B658 kind; sets D_800F51E0_gadgets.vehicleFlags bit 4 / 8)
    union {                 // per kind (seen in game)
        struct {            // kind 1, the tank
            u8 cannonReload;        // 0x8C game frames since the last shell, +1 a frame (u8, wraps at 256); R3 fires
                                    //      SHOT_CANNON once it is >= 0x1F and zeroes it: one shell every 32 frames
            u8 machineGunReload;    // 0x8D the same for the machine gun: L3 fires SHOT_MACHINE_GUN at >= 6, one shot
                                    //      every 7 frames
        } tank;
        struct {            // kind 2, the boat
            u8 rightStroke;         // 0x8C right oar (right stick X past 0x50): bit 0 while stroking; 0x11 on the
                                    //      frame a stroke starts (SE 0xB0), 0x10 on the frame it ends; bit 4 makes
                                    //      Boat_UpdateSplashes_8006C018 splash on Spike's right
            u8 leftStroke;          // 0x8D left oar (left stick X below -0x50), same bits; splashes on his left
        } boat;
    } u;                    // 0x8C
    s8 hp;                  // 0x8E 6 at spawn / reset; minus the hitter's damage; <= 0 blows up
    s8 remountDelay;        // 0x8F 10 when Spike gets off; must count down before he can board again
    VehicleExtra extra;    // 0x90
} Vehicle;

extern Vehicle *D_800B4E84_vehicle;

// src/game/rooms/vehicle.c
extern void Vehicle_RequestBoard_8009B490(s32 unused);
extern void Vehicle_Init_8009B4AC(void *data, s32 kind);
extern void Vehicle_Place_8009B658(s32 kind, s32 objIdx, s32 angle, Mechanism *entry);
extern void Vehicle_UpdateRemount_8009B7A8(void);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
#ifndef DECLARES_D_800B4E80_boatRiddenCb
extern void *D_800B4E80_boatRiddenCb;
#endif
#ifndef DECLARES_D_800B4E88_tankRiddenCb
extern void *D_800B4E88_tankRiddenCb;
#endif
#ifndef DECLARES_D_800B4E8C_boatIdleCb
extern void *D_800B4E8C_boatIdleCb;
#endif
#ifndef DECLARES_D_800B4E90_tankIdleCb
extern void (*D_800B4E90_tankIdleCb)(s32);
#endif

#endif
