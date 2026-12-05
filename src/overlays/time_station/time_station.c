// time_station.c: the Time Station hub's pads (level select, arcade, memory card, training), 0x8013DD50-0x8013E420,
// Unused_MechanismInitFromUnk8_8013DD50 .. TimeStation_RunOnStandUpdate_8013E334 in address order (11 functions).
// One of the developers' original files, recovered from the link layout: it starts right after the data of the
// object before it (0x8013DB2C-0x8013DD50): this linker places each object's rodata, data and bss right behind its
// code, as Sony's LIBMCX objects in bns.00E000 show, so data between two runs of code ends an object; it runs to
// the end of the overlay's code, where the data begins. Every object starts 16-aligned here,
// so only 1 of its function starts could begin an object unseen (16-aligned, no padding before it); it shows
// nothing either way, so it is one file as far as the layout shows. The file name is ours: no string in the overlay
// names a source file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 with gas.
#include "ctx.h"
#include "roomobj.h"
#include "game.h"
#include "player.h"
#include "roommodel.h"
#include "sound.h"
#include "card.h"

// D_800EC410_game from 0x8000 on: the handler addresses these fields off one base+0x8000 register
typedef struct {
    u8 pad0[0x100];
    s32 freezeFlags;                    // 0x8100 Game.freezeFlags (FREEZE_*): each pad below writes FREEZE_MONKEYS |
                                        //        FREEZE_ZAKO right after Player_SetMode(PLAYER_MODE_LOCK_FREEZE)
                                        //        wrote those two and FREEZE_ROOM_OBJS, so the room objects and
                                        //        mechanisms keep running (from the code)
    u8 pad104[0x2A];
    u16 room;                           // 0x812E
    u16 pad130;
    u16 entrance;                       // 0x8132
    u8 pad134[0x26];
    u16 unk815A;                        // 0x815A
} Extra;

s32 TimeStation_CoinCount_8013E2DC(void);

// Sets state to unk8 and clears unk6 (init-shaped; no mechanism table in this overlay lists it).
s32 Unused_MechanismInitFromUnk8_8013DD50(Mechanism *spawn) {
    spawn->unk6 = 0;
    spawn->state = spawn->unk8;
    return 0;
}

// Waits for func_8009800C (1 when stageStatus == 2 on all 19 of the 25 level slots it checks, skipping 0, 7, 14, 18, 19, 23),
// then for the cutscene to end (state 1 -> 5). No mechanism table in this overlay lists it.
// Its states, from the code only (never run; 2 is a case that does nothing and no code here writes the value 2, so
// it keeps its number; the unlisted init before it, Unused_MechanismInitFromUnk8_8013DD50, copies unk8 into a state):
#define WAITTHENCUTSCENE_WAIT 0         // until func_8009800C returns nonzero
#define WAITTHENCUTSCENE_CUTSCENE_WAIT 1 // until Cutscene_IsActive reads CUTSCENEREQ_NONE (it requests none itself)
#define WAITTHENCUTSCENE_DONE 5         // nothing more
s32 Unused_WaitThenCutscene_8013DD64(Mechanism *spawn) {
    switch (spawn->state) {
    case WAITTHENCUTSCENE_WAIT:
        if (func_8009800C()) {
            spawn->state = WAITTHENCUTSCENE_CUTSCENE_WAIT;
        }
        break;
    case WAITTHENCUTSCENE_CUTSCENE_WAIT:
        if (Cutscene_IsActive_8009B880() == CUTSCENEREQ_NONE) {
            spawn->state = WAITTHENCUTSCENE_DONE;
        }
        break;
    case 2:
        break;
    }

    return 0;
}

// Init for the Time Station pads: an overlay copy of Mechanism_DefaultInit_80090FA0 (roomObj flags mode 1, state and unk6 0).
s32 Mechanism_DefaultInit_8013DDDC(Mechanism *spawn) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[spawn->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    spawn->state = 0;
    spawn->unk6 = 0;
    return 0;
}

// Room 0x58 (SELECT1) pad (room object 0x15: Spike lands on floorObj 21, seen in game): standing on it while game.inputLock (0x815A) is not 0xB starts exit reason 7 (level select) and pins Spike in place during the fade.
s32 TimeStation_LevelSelectPadUpdate_8013DE28(Mechanism *spawn) {
    u32 base = PTOI(u32, (&D_800EC410_game));
    Extra *hi = (Extra *)(base + 0x8000);
    s32 idx;
    Player *player;

    idx = spawn->roomObj;

    if (spawn->unk6 == 0) {
        player = &D_800EC2A0_player;
        if (player->floorObj == idx && hi->unk815A != 0xB) {
            Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);
            hi->freezeFlags = FREEZE_MONKEYS | FREEZE_ZAKO;
            Game_Transition_8005D130(TRANSITION_LEVEL_SELECT, hi->room, hi->entrance);
            spawn->unk6 = 1;
            spawn->unkA = player->posX;
            spawn->unkC = player->posZ;
        }
    } else {
        D_800EC2A0_player.posX = spawn->unkA;
        D_800EC2A0_player.posZ = spawn->unkC;
        D_800EC2A0_player.moveZ = 0;
        D_800EC2A0_player.moveX = 0;
    }

    return 0;
}

// Room 0x5B arcade pad: once TimeStation_CoinCount_8013E2DC's count reaches unk8, standing on it stores unkA as
// game.arcadeGame and starts exit reason 0x15 (0x1E for game 2), pinning Spike during the fade.
s32 TimeStation_ArcadePadUpdate_8013DEFC(Mechanism *spawn) {
    u32 base = PTOI(u32, (&D_800EC410_game));
    Extra *hi = (Extra *)(base + 0x8000);
    s32 idx;

    idx = spawn->roomObj;

    if (spawn->unk6 == 0) {
        if (D_800EC2F8_playerFloorObj == idx && TimeStation_CoinCount_8013E2DC() >= spawn->unk8) {
            Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);
            hi->freezeFlags = FREEZE_MONKEYS | FREEZE_ZAKO;

            if (spawn->unkA == 2) {
                Game_Transition_8005D130(TRANSITION_GALAXY_MONKEY, hi->room, hi->entrance);
            } else {
                Game_Transition_8005D130(TRANSITION_ARCADE, hi->room, hi->entrance);
            }

            (&D_800EC410_game)->arcadeGame = spawn->unkA;
            spawn->unk6 = 1;
            spawn->unkC = D_800EC2A0_player.posX;
            spawn->unkE = D_800EC2A0_player.posZ;
        }
    } else {
        D_800EC2A0_player.posX = spawn->unkC;
        D_800EC2A0_player.posZ = spawn->unkE;
        D_800EC2A0_player.moveZ = 0;
        D_800EC2A0_player.moveX = 0;
    }

    return 0;
}

// Room 0x58 (SELECT1) pad, object 0x14: standing on it while game.inputLock (0x815A) is not 0xB starts exit reason 0x17 (game mode 0x15, the PocketStation / Memory Card / Monkey Book menu) and pins Spike in place during the fade. Twin of TimeStation_LevelSelectPadUpdate_8013DE28.
s32 TimeStation_MemCardPadUpdate_8013E014(Mechanism *spawn) {
    u32 base = PTOI(u32, (&D_800EC410_game));
    Extra *hi = (Extra *)(base + 0x8000);
    s32 idx;
    Player *player;

    idx = spawn->roomObj;

    if (spawn->unk6 == 0) {
        player = &D_800EC2A0_player;
        if (player->floorObj == idx && hi->unk815A != 0xB) {
            Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);
            hi->freezeFlags = FREEZE_MONKEYS | FREEZE_ZAKO;
            Game_Transition_8005D130(TRANSITION_CARD_MENU, hi->room, hi->entrance);
            spawn->unk6 = 1;
            spawn->unkA = player->posX;
            spawn->unkC = player->posZ;
        }
    } else {
        D_800EC2A0_player.posX = spawn->unkA;
        D_800EC2A0_player.posZ = spawn->unkC;
        D_800EC2A0_player.moveZ = 0;
        D_800EC2A0_player.moveX = 0;
    }

    return 0;
}

// Room 0x5A (SELECT3) init: DefaultInit plus room model unkC bound to table entry unkE once training unk8 is done.
s32 TimeStation_TrainingPadInit_8013E0E8(Mechanism *spawn) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[spawn->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    spawn->state = TRAININGPAD_WAIT;
    spawn->unk6 = 0;

    if (Training_IsDone_800979C0(spawn->unk8)) {
        RoomModel_BindFromTable_80015CE8(&D_800B4E24_roomModels[spawn->unkC], spawn->unkE);
    }

    return 0;
}

// Room 0x5A (SELECT3) update: once training unk8 is done, standing on the object starts it moving along its path (flags mode 2) and pins Spike to the spot (unk14 / unk16 keep his x / z).
s32 TimeStation_TrainingPadUpdate_8013E178(Mechanism *spawn) {
    RoomObj *obj;
    s32 idx;
    Player *player;

    idx = spawn->roomObj;
    obj = &D_800EC410_game.roomObjs[idx];

    switch (spawn->state) {
    case TRAININGPAD_WAIT:
        player = &D_800EC2A0_player;
        if (player->floorObj == idx && Training_IsDone_800979C0(spawn->unk8) && spawn->unk6 == 0) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            spawn->state = TRAININGPAD_RUN;
            spawn->unk6 = 1;
            spawn->unk14 = player->posX;
            spawn->unk16 = player->posZ;
        }
        break;
    case TRAININGPAD_RUN:
        D_800EC2A0_player.posX = spawn->unk14;
        D_800EC2A0_player.posZ = spawn->unk16;
        D_800EC2A0_player.moveZ = 0;
        D_800EC2A0_player.moveX = 0;
        break;
    }

    return 0;
}

// Shows room model unkC (table entry unkE) once TimeStation_CoinCount_8013E2DC's count reaches unk8.
s32 TimeStation_CoinModelInit_8013E280(Mechanism *spawn) {
    s32 need = spawn->unk8;

    if (TimeStation_CoinCount_8013E2DC() >= need) {
        RoomModel_BindFromTable_80015CE8(&D_800B4E24_roomModels[spawn->unkC], spawn->unkE);
    }

    return 0;
}

// Specter coins plus 5 for each of rooms 0x13 and 0x24 (the Buzz Attack races) whose race flags have bit 0x10: the count TimeStation_ArcadePadUpdate_8013DEFC (room 0x5B) and TimeStation_CoinModelInit_8013E280 (listed in the mechanism tables of rooms 0x58 and 0x5B) test.
s32 TimeStation_CoinCount_8013E2DC(void) {
    s32 n = Save_CountCoins_80084AD4();

    if (Save_RaceFlags_80096590(ROOM_DIMA1) & RACE_FLAG_WON) {
        n += 5;
    }

    if (Save_RaceFlags_80096590(ROOM_DIMB1) & RACE_FLAG_WON) {
        n += 5;
    }

    return n;
}

// Standing on the object starts it along its path (flags mode 2), once; it stops (mode 1) once
// unk32 reaches unkC * 2 + 1 and plays sound unk8 there (none when negative). Listed in the tables of rooms 0x58 and 0x5B.
s32 TimeStation_RunOnStandUpdate_8013E334(Mechanism *spawn) {
    RoomObj *obj;
    s32 idx;

    idx = spawn->roomObj;
    obj = &D_800EC410_game.roomObjs[idx];

    switch (spawn->state) {
    case RUNONSTAND_WAIT:
        if (D_800EC2F8_playerFloorObj == idx && spawn->unk6 == 0) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
            spawn->state = RUNONSTAND_RUN;
            spawn->unk6 = 1;
        }
        break;
    case RUNONSTAND_RUN:
        if (obj->unk32 >= spawn->unkC * 2 + 1) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            spawn->state = RUNONSTAND_DONE;

            if (spawn->unk8 >= 0) {
                Sound_PlaySEAt_80087AF8(spawn->unk8, (Vec3u *)obj);
            }
        }
        break;
    case RUNONSTAND_DONE:
        break;
    }

    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x58 (D_800AF948_mechanismTables).
MechanismHandler D_8013E4C0[] = {
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, TimeStation_RunOnStandUpdate_8013E334, 0 },
    { Mechanism_DefaultInit_8013DDDC, TimeStation_MemCardPadUpdate_8013E014, 0 },
    { SlideDoor_Init_8008F800, SlideDoor_Update_8008F9B4, 0 },
    { (s32 (*)(Mechanism *))Mechanism_DefaultInit_80090FA0, TimeStation_RunOnStandUpdate_8013E334, 0 },
    { Mechanism_DefaultInit_8013DDDC, TimeStation_LevelSelectPadUpdate_8013DE28, 0 },
    { TimeStation_CoinModelInit_8013E280, (s32 (*)(Mechanism *))Mechanism_EmptyUpdate_80090F98, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};

// Room 0x5A (D_800AF948_mechanismTables).
MechanismHandler D_8013E520[] = {
    { TimeStation_TrainingPadInit_8013E0E8, TimeStation_TrainingPadUpdate_8013E178, 0 },
    { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 },
    { 0 },
};
