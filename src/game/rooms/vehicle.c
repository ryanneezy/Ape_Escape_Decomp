// vehicle.c: the stage's rideable vehicle (D_800B4E84_vehicle: the boat or tank, set up per stage and
// placed on a room object), 0x8009B490-0x8009B874, Vehicle_RequestBoard .. Vehicle_UpdateRemount in
// address order. One of the developers' original files, recovered from the link layout: nop padding
// closes the text on both sides (2 words after Propeller_Update, 3 before Cutscene_IsActive at 0x8009B880);
// its rodata (jtbl_800A6920, Vehicle_Init's 16-aligned jump table) is its own.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_rcos
#define DECLARES_D_800B4E90_tankIdleCb
#include "ctx.h"
#include "game.h"
#include "player.h"
#include "roomobj.h"
#include "vehicle.h"
#include "gadget.h"
#include "mem.h"
#include "roommodel.h"
#include "libgte.h"

// Declared as returning s16 (Sony's declaration in libgte.h: int rcos(int a)): the shipped code in this file needs it.
extern s16 rcos(s32);

// Declared as `void *D_800B4E90_tankIdleCb` (vehicle.h declares `void (*D_800B4E90_tankIdleCb)(s32)`): the shipped code
// in this file needs it.
void *D_800B4E90_tankIdleCb = 0;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern u8 D_80141128_specterFactoryTankIdle[];
extern u8 D_8014085C_specterFactoryTankRidden[];
extern u8 D_801431B0_tvTowerTankIdle[];
extern u8 D_801428E4_tvTowerTankRidden[];
extern u8 D_80143F38_tvTowerBoatIdle[];
extern u8 D_801433F0_tvTowerBoatRidden[];
extern u8 D_801423AC_jungleRiverBoatIdle[];
extern u8 D_8014186C_jungleRiverBoatRidden[];
extern u8 D_8014163C_icicleCaveBoatIdle[];
extern u8 D_80140AFC_icicleCaveBoatRidden[];

// Data other files use too (declared in their headers), defined in the file that owns it.
void *D_800B4E80_boatRiddenCb = 0;
Vehicle *D_800B4E84_vehicle = 0;
void *D_800B4E88_tankRiddenCb = 0;
void *D_800B4E8C_boatIdleCb = 0;

// The vehicle's data block (Vehicle_Init's `data`): word offsets from its start.
typedef struct VehicleFileHdr {
    u16 unk0;
    u16 unk2;
    u16 modelOfs;                       // word offset of the model
    u16 unk6;
    u16 animOfs;                        // word offset of the animation data (minus 1)
    u16 unkA;
    u16 subModelOfs;                    // word offset of the kind-1 second model
    u16 unkE;
} VehicleFileHdr;

void Vehicle_RequestBoard_8009B490(s32 unused) {
    D_800EC2A0_player.flags = D_800EC2A0_player.flags | PLAYER_FLAG_BOARD;
}

void Vehicle_Init_8009B4AC(void *data, s32 kind) {
    VehicleFileHdr *hdr = (VehicleFileHdr *)data;
    Vehicle *o;

    o = (Vehicle *)Mem_BumpAlloc_8008C298(0xAC);
    D_800B4E84_vehicle = o;
    Model_Bind_80015AE0((SkinnedModel *)o, (u8 *)((u32 *)hdr + hdr->modelOfs));
    o->dir.vy = 0;
    o->dir.vx = 0;
    o->dir.vz = 0x1000;
    o->yAxis.vz = 0;
    o->yAxis.vx = 0;
    o->yAxis.vy = 0x1000;
    o->animData = PTOI(s32, ((u32 *)hdr + (hdr->animOfs + 1)));
    o->boneMats = D_800E9D20_boneMats;
    o->remountDelay = 0;

    switch (D_800EC410_game.stage) {
    case STAGE_SPECTERS_FACTORY:
        D_800B4E90_tankIdleCb = D_80141128_specterFactoryTankIdle;
        D_800B4E88_tankRiddenCb = D_8014085C_specterFactoryTankRidden;
        break;
    case STAGE_TV_TOWER:
        D_800B4E90_tankIdleCb = D_801431B0_tvTowerTankIdle;
        D_800B4E88_tankRiddenCb = D_801428E4_tvTowerTankRidden;
        D_800B4E8C_boatIdleCb = D_80143F38_tvTowerBoatIdle;
        D_800B4E80_boatRiddenCb = D_801433F0_tvTowerBoatRidden;
        break;
    case STAGE_JUNGLE_RIVER:
    case STAGE_ATTRACT_DEMO:
        D_800B4E8C_boatIdleCb = D_801423AC_jungleRiverBoatIdle;
        D_800B4E80_boatRiddenCb = D_8014186C_jungleRiverBoatRidden;
        break;
    case STAGE_ICICLE_CAVE:
        D_800B4E8C_boatIdleCb = D_8014163C_icicleCaveBoatIdle;
        D_800B4E80_boatRiddenCb = D_80140AFC_icicleCaveBoatRidden;
        break;
    }

    if (kind == 1) {
        Model_BindRigid_80015D30((GadgetModel *)o->extra.subModel, (RigidModelHdr *)((u32 *)hdr + hdr->subModelOfs));
        o->hp = 6;
    }
}

// entry (the caller's spawn entry) is unused
void Vehicle_Place_8009B658(s32 kind, s32 objIdx, s32 angle, Mechanism *entry) {
    Vehicle *so;
    RoomObj *obj;
    s16 temp;

    so = D_800B4E84_vehicle;
    so->roomObj = &D_800EC410_game.roomObjs[objIdx];
    so->roomObjIdx = objIdx;
    temp = rsin(angle);
    so->dir.vx = temp;
    so->savedDir.vx = temp;
    temp = rcos(angle);
    obj = so->roomObj;
    so->dir.vz = temp;
    so->savedDir.vz = temp;
    so->dir.vy = 0;
    so->savedDir.vy = 0;
    so->kind = kind;
    temp = obj->x;
    so->posX = temp;
    so->savedX = temp;
    temp = obj->y;
    so->posY = temp;
    so->savedY = temp;
    temp = obj->z;
    so->posZ = temp;
    so->savedZ = temp;

    switch (kind) {
    case 1:
        D_800F51E0_gadgets.vehicleFlags |= VEHICLE_FLAG_TANK_PLACED;
        so->roomObj->sizeX = 0x80;
        so->roomObj->sizeY = 0xC0;
        so->roomObj->sizeZ = 0x80;
        break;
    case 2:
        D_800F51E0_gadgets.vehicleFlags |= VEHICLE_FLAG_BOAT_PLACED;
        so->roomObj->sizeX = 0x80;
        so->roomObj->sizeY = 0x80;
        so->roomObj->sizeZ = 0x80;
        break;
    }
}

void Vehicle_UpdateRemount_8009B7A8(void) {
    Vehicle *p;
    s32 px;
    s32 ox;
    s32 pz;
    s32 oz;

    p = D_800B4E84_vehicle;
    if (((p->posY - D_800EC2A0_player.posY) + 0x200) >= 0x601U) {
        p->remountDelay = 0;
        return;
    }

    px = p->posX;
    ox = D_800EC2A0_player.posX;
    pz = p->posZ;
    oz = D_800EC2A0_player.posZ;

    if (!(px - ox >= 0 ? px - ox < 0x41 : ox - px < 0x41)) {
        p->remountDelay = 0;
        return;
    }

    if (!(pz - oz >= 0 ? pz - oz < 0x41 : oz - pz < 0x41)) {
        p->remountDelay = 0;
        return;
    }

    if (p->remountDelay >= 3) {
        p->remountDelay = p->remountDelay - 1;
    }

    if (p->remountDelay > 0) {
        return;
    }

    if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_JUMP) {
        return;
    }

    D_800EC2A0_player.moveX = 0;
    D_800EC2A0_player.moveZ = 0;
}
