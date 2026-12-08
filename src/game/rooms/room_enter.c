// room_enter.c: entering a room: walking the room file's sections and running the room initialisers, the
// fog, the room's placed models, clearing words, the player's setup, idle animation and placement at an
// entrance, 0x80031B80-0x80032E48, Room_Enter .. Player_WarpToEntrance in address order. One of the
// developers' original files, recovered from the link layout: nop padding closes its text on both sides
// (1 word after Sony's LIBGTE patch code, 2 before Monkey_Rand at 0x80032E50), and its rodata and data both
// end in padding to a 16-byte boundary (12 bytes after D_800A49C0_strRtModelOver, 8 after
// D_800AE9F4_monColorByRoom).
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Ground_GetHeight_80043420
#define DECLARES_Room_BuildFadeTextures_8005E81C
#define DECLARES_VectorNormalSS
#define DECLARES_D_800F4E90_hudPanelFlags
#include "ctx.h"
#include "roomgrid.h"
#include "game.h"
#include "gadget.h"
#include "roommodel.h"
#include "player.h"
#include "sound.h"
#include "mem.h"
#include "cd.h"
#include "matrix.h"
#include "roomobj.h"
#include "hud.h"
#include "collision.h"
#include "libgte.h"
#include "libc.h"
#include "vehicle.h"
#include "room.h"
#include "debug.h"
#include "zako.h"
#include "monkey.h"
#include "effect.h"
#include "rccar.h"
#include "camera.h"
#include "pad.h"

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);

// Declared as taking col as u32 (the definition takes struct RoomColour): the shipped code in this file needs it.
void Room_BuildFadeTextures_8005E81C(RECT *rect, s32 idx, u32 col);

// Declared as returning void and taking v0 as void * and v1 as void * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalSS(void *, void *);

#ifndef APE_NATIVE
// Declared as `s32 D_800F4E90_hudPanelFlags[]` (hud.h declares `s32 D_800F4E90_hudPanelFlags`): the shipped code in
// this file needs it.
extern s32 D_800F4E90_hudPanelFlags[];
#endif

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern s32 D_800E39A4_cdLoadEnd;
#ifdef APE_NATIVE
#include "cd.h"
extern CdManager D_800E3950_cd;
#endif
// Indexed room % 9.
Bytes4 D_800AE9F4_monColorByRoom[9] = {
    { { 0, 128, 160, 0 } }, { { 180, 128, 0, 0 } }, { { 128, 144, 16, 0 } }, { { 230, 220, 220, 0 } },
    { { 255, 128, 32, 0 } }, { { 220, 235, 0, 0 } }, { { 0, 235, 220, 0 } }, { { 94, 240, 0, 0 } },
    { { 240, 0, 96, 0 } },
};
Bytes8 D_800A48D0_fadeTexSrcRect = { { 112, 3, 128, 0, 16, 0, 128, 0 } };
MATRIX D_800E79C0_roomModelMats[32];
u8 D_800A49C0_strRtModelOver[] = "RT Model Over!!\n";
#ifndef APE_NATIVE
extern s16 D_800F4E84_hudLastDamage;
#endif
extern s32 D_80154240_stageTriggerZoneCount; // not used by the code: declared for the name of this address
extern s32 D_80154000_loadBuf; // not used by the code: declared for the name of this address

// Data other files use too (declared in their headers), defined in the file that owns it.
// Named by offset: specters_factory_rooms3b_3e (bns.07D000) reads D_800AE9D2_rand2 as (&D_800AE9D0_rand1)[1], the
// way its shipped code computes it (RAND2_VIA_RAND1 there).
u16 D_800AE9D0_rand1 = 0x3039;
// Ends here: the 0x20 bytes after it hold an identity matrix; no name, pointer or relocation in any image reaches them.
u16 D_800AE9D2_rand2 = 0xD432;

// The model emitters' settings in the scratchpad (0x1F8003C0).
typedef struct {
    u8 pad[0x3C0];
    u16 field3C0;
    u16 field3C2;
    u16 field3C4;
    u16 field3C6;
} EmitSettingsScratch;

// The room map: its size and data.
typedef struct {
    u16 w;
    u16 h;
    s32 n;
    u32 data[1];
} RoomMapHdr;

// An object file header: word offsets of its parts.
typedef struct ObjFileHdr {
    u16 unk0;
    u16 unk2;
    u16 framesOfs;                      // 0x04 word offset of the frame data
    u16 unk6;
    u16 statesOfs;                      // 0x08 word offset of the state table
    u16 unkA;
    u16 transitionsOfs;                 // 0x0C word offset of the transition list
    u16 unkE;
    u16 scriptOfs;                      // 0x10 word offset of the state script
    u16 unk12;
    u16 modelOfs;                       // 0x14 word offset of the model data
    u16 unk16;
    u16 animDataOfs;                    // 0x18 word offset of the object's animation data
} ObjFileHdr;

// The idle animation set D_800B4E30_idleAnim points at.
typedef struct IdleAnim {
    void *frames;                       // 0x00 animation frame data (PlayerAnimSet.frames; copied to Player.animData)
    void *states;                       // 0x04 state table (PlayerAnimSet.states)
    void *transitions;                  // 0x08 transition list (PlayerAnimSet.transitions)
    void *script;                       // 0x0C state script (PlayerAnimSet.script)
    u8 obj[0x18];                       // 0x10 start of the idle model's object header (model at +0x10, boneMats +0x24, animData +0x28, pos +0x34, animFrame +0x6C)
    void *animData;                     // 0x28 object +0x18: animation data
} IdleAnim;

// An entrance record as Room_GetEntrance_80010C3C copies it out (a 0x28-byte local; 0x24 bytes are copied).
typedef struct {
    s32 x;                              // 0x00 position x (Spike, Game.cameraAt)
    s32 y;                              // 0x04 position y (ground probe height)
    s32 z;                              // 0x08 position z
    s32 eyeX;                           // 0x0C camera eye x (Game.cameraEye)
    s32 eyeY;                           // 0x10 camera eye y
    s32 eyeZ;                           // 0x14 camera eye z
    s32 dirX;                           // 0x18 facing x (normalised into Player.dir)
    s32 dirY;                           // 0x1C facing y
    s32 dirZ;                           // 0x20 facing z
    s32 unk24;
} EntranceInfo;

s32 Room_SetupModels_8003246C(void);
s32 Player_PlaceAtEntrance_80032BDC(void);

// ---- Entering a room -----------------------------------------------------

// The room file's map sections (RoomFileHdr.offsetTableOfs lists their byte offsets): section 0 is the floor
// grid, sections 1-4 (floor nodes, room objects, path nodes, links) start with a halfword, then their records.
typedef struct RoomGridSection {
    s16 w;                              // grid width (Game.gridW)
    s16 h;                              // grid height (Game.gridH)
    s16 cells[1];                       // Game.floorGrid
} RoomGridSection;

typedef struct RoomSection {
    u16 count;                          // the room objects' count (Game.roomObjCount); not read for the other sections
    u16 data[1];
} RoomSection;

// Sets up room `room` (a room id) at `entrance`: records its kind
// (D_800EC410_game+0x812A) and level number (+0x812C), walks the room file's sections,
// restarts music when needed and runs the room initialisers (Monkeys_InitRoom,
// Projectiles_Init_80084B30, Items_SpawnRoom, ...). Game_Transition calls it for
// reasons 1, 2 and 0xD; the cutscene viewer overlay (bns 00D000) calls it too.
s32 Room_Enter_80031B80(s32 room, s32 entrance) {
    Bytes8 buf;
    s32 *tbl;
    s32 *tbl2;
    RoomFileHdr *p;
    s32 i;
    s32 t;
    u16 old;
    void *a;
    u8 *base;
    s32 *src;
    u32 *dst;
    s32 d;
    s32 x, y;
    s32 z;
    s32 o0, o1, o2, o3, o4;

    D_800A8B34_demoInputIdx = 0;

    if (room < 0x68) {
        if (room >= 0x63) {
            D_800A8B38_demoPlaying = 1;
            D_800EC410_game.frame = 0;
            D_800AE9D0_rand1 = 0x3039;
            D_800AE9D2_rand2 = 0xD432;
            D_800EC410_game.vibration = 0;
        } else {
            D_800A8B38_demoPlaying = 0;
        }
    } else {
        D_800A8B38_demoPlaying = 0;
    }

    if (D_800EC410_game.clearStatus == CLEAR_STATUS_COMPLETED) {
        D_800AE9D0_rand1 = 0x3039;
        D_800EC410_game.frame = 0;
        D_800AE9D2_rand2 = 0xD432;
    }

    if (D_800EC410_game.transitionReq.b == TRANSITION_STAGE_ENTER) {
        D_800EC410_game.freezeFlags = FREEZE_PLAYER;
    } else {
        D_800EC410_game.freezeFlags = 0;
    }

    Mem_Init_8008C0FC();
    tbl = (s32 *)PSX_RAM_PTR(0x801544C4);
    tbl2 = (s32 *)PSX_RAM_PTR(0x80154504);
#ifdef APE_NATIVE
    Mem_SetBumpPtr_8008C138(D_800E3950_cd.loadEnd);
#else
    Mem_SetBumpPtr_8008C138(D_800E39A4_cdLoadEnd);
#endif
    old = D_800EC410_game.room;
#ifdef APE_NATIVE
    p = D_800EC410_game.roomHeader = (RoomFileHdr *)PSX_RAM_PTR(tbl[3] + 0x80154000);
#else
    p = D_800EC410_game.roomHeader = (RoomFileHdr *)(tbl[3] + 0x80154000);
#endif
    D_800EC410_game.stageKind = Room_Kind_80010CA4(room);
    D_800EC410_game.stage = Room_Stage_80010CC0(room);
    D_800EC410_game.room = room;
    D_800EC410_game.entrance = entrance;
    D_800EC410_game.playerMode = PLAYER_MODE_NORMAL;
    D_800EC410_game.inputLock = 0;
    D_800EC410_game.unk82C0 = 0;
    D_800EC410_game.debugText = 0;
    D_800EC410_game.unk8270 = 0;
#ifdef APE_NATIVE
    D_800F4E90_hudPanelFlags = 0x32;
#else
    D_800F4E90_hudPanelFlags[0] = 0x32;
#endif

    for (i = 0; i < 32; i++) {
        Matrix_Identity_8004639C(&D_800E9D20_boneMats[i]);
        Matrix_Identity_8004639C(&D_800F47F0_poseMats[i]);
    }

    Matrix_Identity_8004639C(&D_800E7980_viewMatrix);
    Matrix_Identity_8004639C(&D_800EC3F0_cameraRot);
    Vehicle_ClearFlags_8007B018();
    Vram_MoveList_80069148(0);
    Room_SetAreaBoxes_800433A0(0);
    MessageObj_ClearAll_80071600();
    Cutscene_SetRoomData_8009B8A8(0);

    for (i = 0; i < 8; i++) {
        t = p->sections[i].b;
        if (t == 0) {
            continue;
        }

        a = (s32 *)p + (p->sections[i].w >> 8);

        switch (t) {
        case 64:
            Vehicle_Init_8009B4AC(a, 1);
            D_800F51E0_gadgets.vehicleFlags |= VEHICLE_FLAG_TANK_IN_ROOM;
            break;
        case 65:
            Vehicle_Init_8009B4AC(a, 2);
            D_800F51E0_gadgets.vehicleFlags |= VEHICLE_FLAG_BOAT_IN_ROOM;
            break;
        case 32:
            Vram_MoveList_80069148(a);
            break;
        case 16:
            MessageObj_BindModel_8007169C(a);
            break;
        case 17:
            MessageObj_BindType2Model_800716F4(a);
            break;
        case 8:
            Room_SetAreaBoxes_800433A0(a);
            break;
        case 48:
            Cutscene_SetRoomData_8009B8A8(PTOI(s32, a));
            break;
        case 49:
            Cutscene_SetRoomData49_8009B8C4(PTOI(s32, a));
            break;
        case 50:
            Cutscene_SetRoomData50_8009B8D0(PTOI(s32, a));
            break;
        }
    }

    base = (u8 *)PSX_RAM_PTR(0x80154000);
    D_800EC410_game.cameraTable = (struct CameraTable *)(void *)PSX_RAM_PTR(0x80102800);
    D_800EC410_game.zakoData = base + tbl[7];
    D_800EC410_game.itemData = base + tbl[6];
    D_800EC410_game.cameraData = base + tbl[5];
    D_800EC410_game.effData = base + tbl[9];
    D_800EC410_game.monkeyData = PTOI(s32, (base + tbl[8]));

    if (Sound_RoomSwapsBGM_80086FD8(room, (s16)old) != 0) {
        dst = (u32 *)D_800EC410_game.bgmSeq;
        src = (s32 *)(base + tbl[0]);

        for (i = 0; i < (u32)(*tbl2 + 3) >> 2; i++) {
            *dst++ = *src++;
        }

        if (D_800EC410_game.transitionReq.b == TRANSITION_DOOR_ENTERED) {
            if (room == ROOM_AMUSED4 || room == ROOM_DINOWB2 || room == ROOM_DINOWB1 || room == ROOM_SNOWYC1 || room == ROOM_SNOWYC2 || room == ROOM_SNOWYB1 ||
                room == ROOM_SNOWYB3 || room == ROOM_JUNGLE1 || room == ROOM_JUNGLE3 || room == ROOM_JUNGLE4 || room == ROOM_JUNGLE5) {
                Sound_OpenBGM_80087460();
                Sound_StartBGM_80087534();
            } else if (room == ROOM_AMUSED1) {
                Sound_OpenBGM_80087460();
            }
        }
    }

    D_800EC410_game.stageData = (void *)PSX_RAM_PTR(0x80154000);
    D_800EC410_game.triggerZoneCount = *(s32 *)PSX_RAM_PTR(0x80154240);

    if (*(s32 *)PSX_RAM_PTR(0x80154240) == 0) {
        D_800EC410_game.triggerZones = 0;
    } else {
        D_800EC410_game.triggerZones = (void *)PSX_RAM_PTR(0x80154244);
    }

    D_800EC410_game.roomMap = (s32 *)p + p->roomMapOfs;
    o1 = ((s32 *)p)[p->offsetTableOfs + 1];
    o0 = ((s32 *)p)[p->offsetTableOfs];
    o2 = ((s32 *)p)[p->offsetTableOfs + 2];
    o3 = ((s32 *)p)[p->offsetTableOfs + 3];
    o4 = ((s32 *)p)[p->offsetTableOfs + 4];
    D_800EC410_game.floorNodes = ((RoomSection *)((u8 *)&((s32 *)p)[p->offsetTableOfs] + o1))->data;
    D_800EC410_game.floorGrid = ((RoomGridSection *)((u8 *)((s32 *)p + p->offsetTableOfs) + o0))->cells;
    x = ((RoomGridSection *)((u8 *)&((s32 *)p)[p->offsetTableOfs] + o0))->w;
    D_800EC410_game.gridW = x;
    y = ((RoomGridSection *)((u8 *)&((s32 *)p)[p->offsetTableOfs] + o0))->h;
    D_800EC410_game.gridHalfX = x << 8;
    D_800EC410_game.gridH = y;
    D_800EC410_game.gridHalfZ = y << 8;
    D_800EC410_game.roomObjs = (struct RoomObj *)(void *)((RoomSection *)((u8 *)((s32 *)p + p->offsetTableOfs) + o2))->data;
    D_800EC410_game.roomObjCount = ((RoomSection *)((u8 *)&((s32 *)p)[p->offsetTableOfs] + o2))->count;
    D_800EC410_game.pathNodes = (struct PathNode *)(void *)((RoomSection *)((u8 *)((s32 *)p + p->offsetTableOfs) + o3))->data;
    D_800EC410_game.links = (struct LinkNode *)(void *)((RoomSection *)((u8 *)((s32 *)p + p->offsetTableOfs) + o4))->data;
    D_800EC410_game.modelTable = (s32 *)p + p->modelTableOfs;
    D_800EC410_game.modelPlacements = (struct ModelPlacement *)(void *)((s32 *)p + p->modelPlacementsOfs + 1);
    D_800EC410_game.modelCount = ((s32 *)p)[p->modelPlacementsOfs];
    D_800EC410_game.mechanismGroups = (u8 *)PSX_RAM_PTR(0x80154004) + tbl[4];
#ifdef APE_NATIVE
    z = *(s32 *)PSX_RAM_PTR(tbl[4] + 0x80154000);
    D_800EC410_game.mechanismGroupCount = z;
    D_800EC410_game.mechanisms = (u8 *)PSX_RAM_PTR(tbl[4] + (z * 8 + 0x80154004));
#else
    z = *(s32 *)(tbl[4] + 0x80154000);
    D_800EC410_game.mechanismGroupCount = z;
    D_800EC410_game.mechanisms = (u8 *)tbl[4] + (z * 8 + 0x80154004);
#endif
    D_800EC410_game.monColor = D_800AE9F4_monColorByRoom[room % 9];
    D_800EC060_roomGrid.fogColour = p->fogColour;

    if (p->fogOn != 0) {
        i = p->fogFar - p->fogNear;
        if (i <= 0) {
            i = 1;
        }

        D_800EC060_roomGrid.fogScale = 0x1000000 / i;
        D_800EC060_roomGrid.fogStart = p->fogNear;
    } else {
        D_800EC060_roomGrid.fogStart = 0x4B0;
        D_800EC060_roomGrid.fogScale = 0;
    }

    D_800EC060_roomGrid.fogScale = 0xF000;
    D_800EC060_roomGrid.modelFarZ = D_800EC060_roomGrid.fogStart * 4 + 0x400;
    Room_ApplyFog_80032418();
    Light_SetMode_80015D78(0, 0, 0, 0);
    Sound_StartRoomLoops_80086618();
    Room_SetupModels_8003246C();
    D_800EC060_roomGrid.halfMap = Room_BuildHalfMap_80043918();
#ifndef APE_NATIVE
    DebugMenu_Reset_8007D150();
    DebugMenu_SetupKakeru_8005CB3C();
    DebugMenu_SetupMonColor_8005CC78();
    DebugMenu_SetupColTest_8005CCFC();
#endif
    MessageWindow_Reset_8008DFC0();
    Collision_Init_80071D9C();
    Player_PlaceAtEntrance_80032BDC();
    Target_Clear_8007CDC0();
    Zako_InitRoom_800505E8();
    Monkeys_InitRoom_800395AC();
    Capture_InitModel_8007BD14();
    Projectiles_Init_80084B30();
    EnemyShots_Init_80059300();
    Effects_Init_80069560();
    RoomObjs_Init_80088750();
    Mechanisms_StartRoom_8005B558();
    Boss_Init_8005ABB0();
    Items_SpawnRoom_80083540();
    Gadget_SetupOnRoomEnter_8007B1CC();

    if (p->fadeTex != 0) {
        buf = D_800A48D0_fadeTexSrcRect;
        d = p->fadeR | (p->fadeG << 8);
        d |= p->fadeB << 16;
        d |= p->unk27 << 24;
        Room_BuildFadeTextures_8005E81C((RECT *)&buf, 0, d);
    }

    RCCar_Remove_8009954C();
    return 0;
}

// Applies the room fog: SetFarColor with D_800EC060_roomGrid +0x1C..+0x1E and copies fog scale/start +0x24/+0x28 into scratchpad +0x3C0/+0x3C2 (clut offset +0x3C4 and +0x3C6 zeroed). Callers: Room_Enter, Title_Main, LevelSelect_Main, CardMenu_Init, MonkeyBook_Init.
void Room_ApplyFog_80032418(void) {
    u16 scale;
    u16 start;
#ifdef APE_NATIVE
    EmitSettingsScratch *regs = (EmitSettingsScratch *)(uintptr_t)psx_scratchpad;
#else
    EmitSettingsScratch *regs = (EmitSettingsScratch *)0x1F800000;
#endif

    SetFarColor(D_800EC060_roomGrid.fogColour.r, D_800EC060_roomGrid.fogColour.g, D_800EC060_roomGrid.fogColour.b);
    scale = D_800EC060_roomGrid.fogScale;
    start = D_800EC060_roomGrid.fogStart;
    regs->field3C6 = 0;
    regs->field3C4 = 0;
    regs->field3C0 = scale;
    regs->field3C2 = start;
}

// Room_Enter step: sets up the room's placed models (list D_800EC410_game+0x8230,
// count +0x8288) into D_800B4E24_roomModels, and the ground grid of D_800EC060_roomGrid unless header bit 1 is set;
// more than 0x20 type-3 (own matrix) models prints "RT Model Over!!" and exits.
s32 Room_SetupModels_8003246C(void) {
    s32 i;
    s32 cnt;
    RoomModel *o;
    s32 x, y, z;

    D_800EC060_roomGrid.w = ((RoomMapHdr *)D_800EC410_game.roomMap)->w;
    D_800EC060_roomGrid.d = ((RoomMapHdr *)D_800EC410_game.roomMap)->h;

    if (!(D_800EC410_game.roomHeader->flags & ROOMFILE_NO_GROUND_GRID)) {
        D_800EC060_roomGrid.colourCount = ((RoomMapHdr *)D_800EC410_game.roomMap)->n;
        D_800EC060_roomGrid.cells = ((RoomMapHdr *)D_800EC410_game.roomMap)->data;
        D_800EC060_roomGrid.colours = &((RoomMapHdr *)D_800EC410_game.roomMap)->data[D_800EC060_roomGrid.w * D_800EC060_roomGrid.d];
        D_800EC060_roomGrid.colourIndices = &((RoomMapHdr *)D_800EC410_game.roomMap)->data[D_800EC060_roomGrid.w * D_800EC060_roomGrid.d] + D_800EC060_roomGrid.colourCount;
        D_800EC060_roomGrid.heights = (s16 *)(D_800EC060_roomGrid.colourIndices + D_800EC060_roomGrid.w * D_800EC060_roomGrid.d * 2);
    }

    // o is never read; the extra temp swaps s0/s1 in the prologue, needed for the byte match
    D_800B4E24_roomModels = (o = (RoomModel *)Mem_BumpAlloc_8008C298(D_800EC410_game.modelCount * ROOMMODEL_STRIDE));

    for (i = cnt = 0; i < D_800EC410_game.modelCount; i++) {
        RoomModel_Bind_80015C54(&D_800B4E24_roomModels[i], (RoomModelHdr *)((u8 *)D_800EC410_game.modelTable + ((ModelTableEntry *)((u8 *)D_800EC410_game.modelTable + D_800EC410_game.modelPlacements[i].model * 4))->hdrOfs * 4));
        x = D_800B4E24_roomModels[i].posX = D_800EC410_game.modelPlacements[i].x;
        y = D_800B4E24_roomModels[i].posY = D_800EC410_game.modelPlacements[i].y;
        z = D_800B4E24_roomModels[i].posZ = D_800EC410_game.modelPlacements[i].z;

        switch (D_800B4E24_roomModels[i].model->flags & ROOMMODEL_TYPE_MASK) {
        case ROOMMODEL_TYPE_CAMERA_XZ:
        case ROOMMODEL_TYPE_CAMERA:
            D_800B4E24_roomModels[i].areaMask = -1;
            break;
        default:
            D_800B4E24_roomModels[i].areaMask = Room_AreaMaskAt_8004628C(x, y, z, 0);
            break;
        }

        if ((D_800B4E24_roomModels[i].model->flags & ROOMMODEL_MATRIX_TYPE_MASK) != ROOMMODEL_TYPE_OWN_MATRIX) {
            D_800B4E24_roomModels[i].rotOrMtx = D_800EC410_game.modelPlacements[i].rot;
        } else {
            D_800B4E24_roomModels[i].rotOrMtx = PTOI(s32, &D_800E79C0_roomModelMats[cnt]);
            Matrix_Identity_8004639C(&D_800E79C0_roomModelMats[cnt]);
            RotMatrixY(D_800EC410_game.modelPlacements[i].rot, &D_800E79C0_roomModelMats[cnt]);

            if (++cnt > 0x20) {
                printf(D_800A49C0_strRtModelOver);
                exit(1);
            }
        }

        D_800B4E24_roomModels[i].model->flags &=
            ~(ROOMMODEL_FRAME_BY_CODE | ROOMMODEL_BIND_NO_STEP | ROOMMODEL_BIND_HOLD_LAST);
    }

    return 0;
}

void Mem_ZeroWords_80032728(int *arr, int count) {
    int i = 0;

    if (count <= 0) return;

    do {
        *arr = 0;
        i++;
        arr++;
    } while (i < count);
}

// ---- The player ----------------------------------------------------------

s32 Player_Init_8003274C(void) {
    u16 *hdr;
    s32 i;
    s32 n;
    u16 *tbl;

    hdr = (u16 *)PSX_RAM_PTR(0x80103000);
    i = 0;

    D_800EC410_game.playerModel = (u8 *)hdr + hdr[2] * 4;
    D_800EC410_game.gadgetModels = (u16 *)((u8 *)hdr + hdr[4] * 4);
    D_800EC410_game.itemModelTable = (s32 *)((u8 *)hdr + hdr[6] * 4);
    D_800EC410_game.monkeyAttachModelTable = (s32 *)((u8 *)hdr + hdr[8] * 4);
    D_800EC410_game.playerAnim = PTOI(s32, ((u8 *)hdr + hdr[10] * 4));

    do {
        D_800F4EA0_playerAnimSets[i].frames = PTOI(s32, ((u8 *)hdr + hdr[i * 8 + 10] * 4));
        D_800F4EA0_playerAnimSets[i].states = (PlayerAnimState *)((u8 *)hdr + hdr[i * 8 + 12] * 4);
        D_800F4EA0_playerAnimSets[i].transitions = PTOI(s32, ((u8 *)hdr + hdr[i * 8 + 14] * 4));
        D_800F4EA0_playerAnimSets[i].script = PTOI(s32, ((u8 *)hdr + hdr[i * 8 + 16] * 4));
        i++;
    } while (i < 10);

    Player_SetIdleAnim_80032AFC(0);

    D_800EC410_game.unk8246 = 6;
    D_800EC2A0_player.animData = D_800EC410_game.playerAnim;
    Model_BindWide_80015B50((SkinnedModel *)&D_800EC2A0_player, D_800EC410_game.playerModel);

    D_800EC2A0_player.dir.pad = 1;
    D_800EC2A0_player.height = 0x100;
    D_800EC2A0_player.cookies = 5;
    D_800F4E84_hudLastDamage = 0;
    D_800EC2A0_player.animSpeed = 0x1000;
    D_800EC2A0_player.moveX = 0;
    D_800EC2A0_player.moveY = 0;
    D_800EC2A0_player.moveZ = 0;
    D_800EC2A0_player.velX = 0;
    D_800EC2A0_player.velY = 0;
    D_800EC2A0_player.velZ = 0;
    D_800EC2A0_player.prevVelX = 0;
    D_800EC2A0_player.prevVelY = 0;
    D_800EC2A0_player.prevVelZ = 0;
    D_800EC2A0_player.contact = 0;
    D_800EC2A0_player.flags = 0;
    D_800EC2A0_player.surface = 0;
    D_800EC2A0_player.idleTimer = 0;
    D_800EC2A0_player.squashTimer = 0;
    D_800EC2A0_player.groundY = 0;
    *(s32 *)&D_800EC2A0_player.area = 0;
    D_800EC2A0_player.stateFlags = 0;
    *(s32 *)D_800EC2A0_player.colour = 0xFFFFFF;
    *(s32 *)D_800EC2A0_player.colourTarget = 0xFFFFFF;

    D_800EC0D0_kakeruParams.vrsn = 0;
    D_800EC0D0_kakeruParams.gravt = 0xAD;
    D_800EC0D0_kakeruParams.jump1 = -0x672;
    D_800EC0D0_kakeruParams.jump2 = -0x29E;
    D_800EC0D0_kakeruParams.jump3 = -0x690;
    D_800EC0D0_kakeruParams.jump4 = 0x500;
    D_800EC0D0_kakeruParams.flyT = 1;
    D_800EC0D0_kakeruParams.tobim = 0xC8;
    D_800EC0D0_kakeruParams.jumpm = 0x780;
    D_800EC0D0_kakeruParams.runsp = 0x3F2;
    D_800EC0D0_kakeruParams.jusp1 = 0x64;
    D_800EC0D0_kakeruParams.jusp2 = 0x50;
    D_800EC0D0_kakeruParams.jusp3 = 0x3C;
    D_800EC0D0_kakeruParams.tobup = -0x76C;
    D_800EC0D0_kakeruParams.tobjp = -0x15AE;
    D_800EC0D0_kakeruParams.tobnp = -0x1158;
    D_800EC0D0_kakeruParams.tobdm = -0x78;
    D_800EC0D0_kakeruParams.toblt = 0xA5A;

    D_800EC410_game.gadgetModelCount = D_800EC410_game.gadgetModels[0] - 1;
    for (i = 0; i < D_800EC410_game.gadgetModelCount; i++) {
        tbl = D_800EC410_game.gadgetModels;
        Model_BindRigid_80015D30(&D_800EC120_gadgetModels[i], (RigidModelHdr *)((u8 *)tbl + tbl[i * 2 + 2] * 4));
    }

    tbl = D_800EC410_game.gadgetModels;
    TimeNet_InitModel_80099090(PTOI(s32, ((u8 *)tbl + tbl[i * 2 + 2] * 4)));

    n = D_800EC410_game.itemModelTable[0];
    for (i = 0; i < n; i++) {
        tbl = (u16 *)D_800EC410_game.itemModelTable;
        Model_BindRigid_80015D30((GadgetModel *)&D_800F4CF0_itemModels[i], (RigidModelHdr *)((u8 *)tbl + tbl[i * 2 + 2] * 4));
    }

    n = D_800EC410_game.monkeyAttachModelTable[0];
    for (i = 0; i < n; i++) {
        tbl = (u16 *)D_800EC410_game.monkeyAttachModelTable;
        Model_BindRigid_80015D30((GadgetModel *)&D_800F46F0_monkeyAttachModels[i], (RigidModelHdr *)((u8 *)tbl + tbl[i * 2 + 2] * 4));
    }

    return 0;
}

// Installs the CD-loaded idle-animation file (Player_SetMode(10) passes D_800B4E30_idleAnim->file): section offsets +4..+0x18 into D_800B4E30_idleAnim and D_800F4EA0_playerAnimSets[10]; NULL clears D_800B4E30_idleAnim, idleAnimQueued, idleAnimReady and idleTimer.
void Player_SetIdleAnim_80032AFC(ObjFileHdr *file) {
    void *temp;

    if (file == 0) {
        D_800B4E30_idleAnim = 0;
        D_800EC2A0_player.idleAnimQueued = 0;
        D_800EC2A0_player.idleAnimReady = 0;
        D_800EC2A0_player.idleTimer = 0;
        return;
    }

    temp = (u32 *)file + file->framesOfs;
    D_800B4E30_idleAnim->frames = temp;
    D_800F4EA0_playerAnimSets[10].frames = PTOI(s32, temp);
    temp = (u32 *)file + file->statesOfs;
    D_800B4E30_idleAnim->states = temp;
    D_800F4EA0_playerAnimSets[10].states = (PlayerAnimState *)temp;
    temp = (u32 *)file + file->transitionsOfs;
    D_800B4E30_idleAnim->transitions = temp;
    D_800F4EA0_playerAnimSets[10].transitions = PTOI(s32, temp);
    temp = (u32 *)file + file->scriptOfs;
    D_800B4E30_idleAnim->script = temp;
    D_800F4EA0_playerAnimSets[10].script = PTOI(s32, temp);
    Model_Bind_80015AE0((SkinnedModel *)D_800B4E30_idleAnim->obj, (u8 *)((u32 *)file + file->modelOfs));
    D_800B4E30_idleAnim->animData = (u32 *)file + file->animDataOfs;
}

s32 Player_PlaceAtEntrance_80032BDC(void) {
    EntranceInfo entrance;
    Vec3s dir;
    s16 temp;

    Room_GetEntrance_80010C3C(D_800EC410_game.room, D_800EC410_game.entrance, (struct RoomEntrance *)&entrance);
    D_800EC410_game.cameraEye.vx = entrance.eyeX;
    D_800EC410_game.cameraEye.vy = entrance.eyeY;
    D_800EC410_game.cameraEye.vz = entrance.eyeZ;
    D_800EC410_game.cameraAt.vx = entrance.x;
    D_800EC410_game.cameraAt.vy = entrance.y;
    D_800EC410_game.cameraAt.vz = entrance.z;
    D_800EC2A0_player.rootTrans[0] = D_800EC2A0_player.posX = entrance.x;
    D_800EC2A0_player.rootTrans[2] = D_800EC2A0_player.posZ = entrance.z;
    temp = Ground_GetHeight_80043420(entrance.x, entrance.y, entrance.z);
    D_800EC2A0_player.rootTrans[1] = temp;
    D_800EC2A0_player.groundY = temp;
    D_800EC2A0_player.posY = temp;
    D_800EC2A0_player.radius = 0x40;
    D_800EC2A0_player.attack = 1;
    D_800EC2A0_player.animFrame = 0;
    D_800EC2A0_player.state = PLAYER_STATE_IDLE;
    D_800EC2A0_player.blendTimer = 0;
    D_800EC2A0_player.stateFlags = 0;
    D_800EC2A0_player.moveX = 0;
    D_800EC2A0_player.moveY = 0;
    D_800EC2A0_player.moveZ = 0;
    D_800EC2A0_player.prevVelX = 0;
    D_800EC2A0_player.prevVelZ = 0;
    D_800EC2A0_player.accelX = 0;
    D_800EC2A0_player.accelZ = 0;
    D_800EC2A0_player.collFlags = 0x200; // nothing reads Spike's own class (collision.h)
    D_800EC2A0_player.floorObj = -1;
    D_800EC2A0_player.envMapDraw = 0;
    D_800EC2A0_player.animData = D_800EC410_game.playerAnim;
    dir.x = entrance.dirX;
    dir.y = entrance.dirY;
    dir.z = entrance.dirZ;
#ifdef APE_NATIVE
    {
        s32 dx = dir.x, dy = dir.y, dz = dir.z;
        u32 val = (u32)(dx * dx + dy * dy + dz * dz);
        u32 root = 0, bit = 1u << 30;
        while (bit > val) bit >>= 2;
        while (bit) {
            if (val >= root + bit) { val -= root + bit; root = (root >> 1) + bit; }
            else { root >>= 1; }
            bit >>= 2;
        }
        if (root > 0) {
            dir.x = (s16)((dx * 4096) / (s32)root);
            dir.y = (s16)((dy * 4096) / (s32)root);
            dir.z = (s16)((dz * 4096) / (s32)root);
        }
    }
#else
    VectorNormalSS(&dir, &dir);
#endif
    D_800EC2A0_player.yAxis.vy = 0x1000;
    D_800EC2A0_player.yAxis.vx = 0;
    D_800EC2A0_player.yAxis.vz = 0;
    D_800EC2A0_player.boneMats = D_800E9D20_boneMats;
    D_800EC2A0_player.dir.vx = dir.x;
    D_800EC2A0_player.dir.vy = dir.y;
    D_800EC2A0_player.dir.vz = dir.z;
    Collision_Set_80071EA4(COLLISION_PLAYER, (CollisionShape *)&D_800EC2A0_player.posX, (CollisionOwner *)&D_800EC2A0_player);
    Camera_InitRoom_80047774();
    return 0;
}

s32 Player_WarpToEntrance_80032D58(s16 dirSign, s16 room, s16 entrance) {
    EntranceInfo info;
    SVECTOR dir;
    s32 x;
    s32 z;
    s32 temp;

    // room matters only here: Room_GetEntrance ignores its room argument
    if (room == 0x3D) {
        entrance = 0;
    }

    Room_GetEntrance_80010C3C(room, entrance, (struct RoomEntrance *)&info);
    x = info.x;
    z = info.z;
    D_800EC2A0_player.posX = x;
    D_800EC2A0_player.rootTrans[0] = x;
    D_800EC2A0_player.posZ = z;
    D_800EC2A0_player.rootTrans[2] = z;
    temp = Ground_GetHeight_80043420(x, info.y, z);
    D_800EC2A0_player.posY = temp;
    D_800EC2A0_player.rootTrans[1] = temp;
    D_800EC2A0_player.groundY = temp;
    dir.vx = dirSign * info.dirX;
    dir.vy = dirSign * info.dirY;
    dir.vz = dirSign * info.dirZ;
#ifdef APE_NATIVE
    {
        s32 dx = dir.vx, dy = dir.vy, dz = dir.vz;
        s32 len2 = dx * dx + dy * dy + dz * dz;
        s32 len = SquareRoot0(len2);
        if (len > 0) {
            dir.vx = (s16)((dx * 4096) / len);
            dir.vy = (s16)((dy * 4096) / len);
            dir.vz = (s16)((dz * 4096) / len);
        }
    }
#else
    VectorNormalSS(&dir, &dir);
#endif
    D_800EC2A0_player.dir.vx = dir.vx;
    D_800EC2A0_player.dir.vy = dir.vy;
    D_800EC2A0_player.dir.vz = dir.vz;
    return 0;
}
