// save.c: the save state and the stage bookkeeping around it: new game, committing to and loading the card slot, best
// times, flags, progress bytes, race results, briefed eras and seen cutscenes, stage status, the room monkey states
// kept when entering and leaving rooms, the stage tables, the level-select entry kinds and the training rooms, the
// clear status, time-attack ranks, stage info, coins and the completion score, 0x80095A40-0x80098408, Save_NewGame ..
// Collision_ReturnZero in address order. One of the developers' original files, recovered from the link layout: nop
// padding closes its text (2 words before countdown.c's Countdown_SetDigit_80098410); its data starts on a 16-byte
// boundary with D_800B38B0_briefingStageByKind, after the 8 zero bytes that end stage_transition.c's data, and ends in
// 8 zero bytes before snd.c's D_800B3990_sndPitchTable; its rodata (jtbl_800A6890 .. jtbl_800A68D0) starts on a 16-byte
// boundary and ends in 8 zero bytes before the 16-byte-aligned D_800A6910_timeNetHeadOffset of time_net.c. Retail pads no start (the cut
// could be at 0x800959A0 or 0x80095A40); the prototype's link layout places it at Save_NewGame: 3 nop words pad its
// copy after its copy of stage_transition.c's Hud_DrawChipCounter_80095A04, the padding to a 16-byte
// object start that marks every padded edge in retail, and no object starts at its copy of Hud_ShowChipCounter_800959A0
// (see stage_transition.c). Inside, the data and the bss (the save state D_800DF8E0_roomMonkeyStates ..
// D_800E00D8_save) the functions use interleave across every 16-byte-aligned start from Save_Load to Training_Pending;
// the aligned starts after it (0x80097900, 0x800979C0, 0x80097B40, 0x80097F40, 0x80098090, 0x80098400) have no data of
// their own to test, and nothing marks a boundary at any of them. func_8009640C at 0x8009640C stays its own file: a
// frozen legacy source, tools/data/legacy_asm.json. It builds with one setting for the whole file, GCC 2.8.1 -O2 -G0
// -mhard-float and GNU as. The file name is ours, from the Save_ prefix; no string names it.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Sound_SetVolume_800863BC
#include "ctx.h"
#include "card.h"
#include "game.h"
#include "gadget.h"
#include "monkey.h"
#include "sound.h"
#include "cd.h"
#include "padbuttons.h"
#include "roomobj.h"
#include "zako.h"
#include "player.h"

// The two sound volumes Sound_GetVolume_8008658C fills and Sound_SetVolume_800863BC takes.
typedef struct SoundVolumes {
    s32 a;
    s32 b;
} SoundVolumes;

// Declared as taking 1 argument, seVol as SoundVolumes (the definition takes 2, s32): the shipped code in this file
// needs it.
s32 Sound_SetVolume_800863BC(SoundVolumes seVol);

// SoundVolumes read by the low byte of each volume.
typedef struct SoundVolumeBytes {
    u8 a;
    u8 pa[3];
    u8 b;
    u8 pb[3];
} SoundVolumeBytes;

// An entry of the level table at 0x80102400, 16 bytes per level.
typedef struct LevelEntry {
    u8 roomCount;                       // rooms in the level
    u8 stageMonkeys;
    u8 monkeysToCatch;                  // Game.monkeysToCatch source
    u8 stageCoins;                      // Specter Coins in the level
    u8 monkeysToCatchTimeAttack;        // Time Attack monkeys to catch (level table byte 4; Game.monkeysToCatch in mode 0x13)
    u8 pad5[3];
    s16 bronzeTime;                     // rank time [0] (Bronze); a best time under it scores 5
    s16 silverTime;                     // rank time [1] (Silver); a best time under it scores 7
    s16 goldTime;                       // rank time [2] (Gold); a best time under it scores 8
    u8 padE[0x2];
} LevelEntry;

// The monkey states of one room of the stage: bytes 0-7 = a room's monkey states (from Game.savedMonkeyStates, copied
// to D_800DF8E0_roomMonkeyStates); bytes 8-0x17 unused here.
// Section 2 of the stage file at 0x80154000 (its offset is the word at 0x801544CC). Stage_EnterRoom_80096794
// reads only the u16 array at +0x40, from entry 3 on: two per room, copied into D_800E00A0_roomMonkeyCounts.
typedef struct StageSection2 {
    u8 unk0[0x40];
    u16 unk40[1];                   // 0x40
} StageSection2;

typedef struct StageMonkeyStates {
    u8 states[0x18];
} StageMonkeyStates;

// The per-room monkey states of the current stage, also indexed as bytes [room][i].
typedef union StageMonkeyStateTable {
    StageMonkeyStates room[12];
    u8 b[12][0x18];
} StageMonkeyStateTable;

// What Stage_GetInfo_80097DEC reports about a level.
typedef struct StageInfo {
    s32 bestTime;                       // bestTime
    u16 monkeysCaught;                  // monkeysCaught
    u16 monkeysToCatch;                 // monkeysToCatch
    u16 stageMonkeys;                   // stageMonkeys
    u16 monkeysToCatchTimeAttack;       // Time Attack monkeys to catch (level table byte 4; Game.monkeysToCatch in mode 0x13)
    u16 coins;                          // Game.coins in modes 0xB / 0x13, else 0
    u16 coinTotal;                      // coins in the level (level table byte 3; levels 0x18-0x1D summed)
    u16 clearStatus;                    // clearStatus
} StageInfo;

// A coin-table entry (CardSlot.coinTable) read by bytes.
typedef struct CoinEntry {
    u8 room;                            // coin-table room id; 0xFF ends
    u8 unk1;
} CoinEntry;

// A save slot (CardSlot) as Save_CompletionScore_8009824C reads it.
typedef struct CardSlotScore {
    u8 pad0[0x28];
    u8 stageStatus[0x19];               // CardSlot.stageStatus (CLEAR_STATUS_*)
    u8 pad41[0x5];
    u8 stageStatus1E;                   // stageStatus[0x1E] (outside the local 0x19-entry stageStatus)
    u8 pad47;
    u8 monkeysCaught[0x20];             // CardSlot.monkeysCaught
    CoinEntry coinTable[0x80];          // CardSlot.coinTable
    u8 pad168[0x668 - 0x168];
    u32 raceFlags;                      // CardSlot.raceFlags
    u8 pad66C[0x4];
    u32 progressBytes4to7;              // progress bytes 4-7 as one word (bytes 4 and 5 tested)
    u8 progressByte8;                   // progress byte 8
    u8 pad675[0x690 - 0x675];
    u32 bestTimes[0x19];                // CardSlot.bestTimes
} CardSlotScore;

s32 Training_Pending_8009789C(s32 id);

// ---- New game, commit, the header and load -------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern CardSlot D_800E00D8_save;
u8 D_800DF8E0_roomMonkeyStates[0x6A][8];
u16 D_800DFC30_coinTable[128];
// The three per-stage arrays below have 0x23 entries: Save_NewGame_80095A40 clears 0x23 of each, and the card copies
// the first 0x20. The specterLand* names are entry 0x18 of each.
u8 D_800DFD30_stageStatus[0x23];
extern u8 D_800DFD48_specterLandStatus;
u8 D_800DFD58_stageMonkeysCaught[0x23];
extern u8 D_800DFD70_specterLandMonkeysCaught;
s32 D_800DFD80_saveFlags[0x20];
s32 D_800DFE00_bestTimes[0x23];
extern s32 D_800DFE60_specterLandBestTime;
s32 D_800DFE8C_trainingDone;
s32 D_800DFE90_raceFlags;
s32 D_800DFE98_progressBytes[8];
s32 D_800DFEB8_briefedEras;
s32 D_800DFEBC_seenCutscenes;
StageMonkeyStateTable D_800DFEC0_stageMonkeyStates;
StageMonkeyStateTable D_800DFFE0_timeAttackMonkeyStates;
extern u16 D_800E00A0_roomMonkeyCounts[];
extern u16 D_800E00D0_entryClearStatus;
s32 D_800E07EC_saveStageCursor;
u32 D_800E07F0_saveSeenCutscenes;
s16 D_800B38B0_briefingStageByKind[] = { -1, 1, 4, -1, 8, 11, -1, 15, -1, -1, 20, 24, -1, -1, -1, -1 };
// s16 table (0, 1, 1, 1, 2, 2, 2, 3, 4, 4, 4, 5, ...; 36 entries up to D_800B3918_stageFirstRoom) read only by Unused_GetTableB38D0_80097710, which has no caller
s16 D_800B38D0[] = {
    0, 1, 1, 1, 2, 2, 2, 3, 4, 4, 4, 5, 5, 5, 3, 7, 7, 7, 3, 9, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 12, 13, 15,
    14, 15, 0,
};
s16 D_800B3918_stageFirstRoom[] = {
    0, 1, 2, 3, 6, 11, 15, 19, 20, 22, 24, 29, 30, 33, 36, 37, 40, 45, 36, 52, 53, 56, 63, 63, 69, 70, 71, 72, 77,
    78, 87, 88, 92, 99,
};
s16 D_800B395C_trainingRooms[] = { 2, 6, 15, 20, 30, 53, -1, 0 };
u16 D_800B396C_demoMonkeyCounts[] = { 4, 6, 5, 5, 8, 3 };
s16 D_800B3978_entryShowsHud = 0;
s16 D_800B397A_trainingReturnPadRepeat = 0;
s16 D_800B397C_trainingReturnRoom = 0;
u8 D_800B3980_trainingBits[] = { 1, 2, 3, 6, 4, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

s32 Save_NewGame_80095A40(void) {
    s32 i;
    s32 j;

    for (i = 0; i < 0x6A; i++) {
        for (j = 0; j < 8; j++) {
            D_800DF8E0_roomMonkeyStates[i][j] = 0;
        }
    }

    for (i = 0; i < 0x23; i++) {
        D_800DFD30_stageStatus[i] = CLEAR_STATUS_NONE;
        D_800DFD58_stageMonkeysCaught[i] = 0;
        D_800DFE00_bestTimes[i] = -1;
    }

    Save_ClearCoins_80084990();
    D_800E00D8_save.room = 1;
    Save_PackHeader_80095E24();

    for (i = 0; i < 0x10; i++) {
        D_800E00D8_save.name[i] = 0;
    }

    for (i = 0; i < 0x2F0; i++) {
        D_800E00D8_save.roomMonkeyStates[i] = 0;
    }

    for (i = 0; i < 0x20; i++) {
        D_800E00D8_save.stageStatus[i] = CLEAR_STATUS_NONE;
        D_800E00D8_save.monkeysCaught[i] = 0;
        D_800E00D8_save.bestTimes[i] = -1;
    }

    for (i = 0; i < 0x80; i++) {
        D_800E00D8_save.coinTable[i] = 0xFFFF;
    }

    for (i = 0; i < 0x63; i++) {
        D_800E00D8_save.minigameData[i] = 0;
    }

    ((CardSlotGameOverWord *)&D_800E00D8_save)->gameOvers = 0;
    D_800E00D8_save.stageCursor = 0;
    D_800E00D8_save.unk794 = 0;

    for (i = 0; i < 0x20; i++) {
        D_800DFD80_saveFlags[i] = 0;
    }

    for (i = 0; i < 8; i++) {
        D_800DFE98_progressBytes[i] = 0;
    }

    D_800DFE8C_trainingDone = 0;
    D_800DFE90_raceFlags = 0;
    D_800DFEB8_briefedEras = 0;
    D_800DFEBC_seenCutscenes = 0;
    return 0;
}

s32 Save_Commit_80095C1C(void) {
    s32 i;
    u8 *src;

    D_800E00D8_save.room = Stage_FirstRoom_8009772C(D_800EC410_game.stage);
    ((CardSlotGameOverWord *)&D_800E00D8_save)->gameOvers = D_800EC410_game.gameOvers;
    Save_PackHeader_80095E24();

    D_800E00D8_save.raceFlags = D_800DFE90_raceFlags;

    for (i = 0; i < 0x80; i++) {
        D_800E00D8_save.coinTable[i] = D_800DFC30_coinTable[i];
    }

    if (Stage_IsTimed_80097758() != 0) {
        for (i = 0; i < 0x20; i++) {
            D_800E00D8_save.bestTimes[i] = D_800DFE00_bestTimes[i];
        }

        return 0;
    }

    Save_StoreFlags_80095DCC();
    src = (u8 *)D_800DF8E0_roomMonkeyStates;

    for (i = 0; i < 0x2F0; i++) {
        D_800E00D8_save.roomMonkeyStates[i] = src[i];
    }

    for (i = 0; i < 0x20; i++) {
        D_800E00D8_save.stageStatus[i] = D_800DFD30_stageStatus[i];
        D_800E00D8_save.monkeysCaught[i] = D_800DFD58_stageMonkeysCaught[i];
    }

    for (i = 0; i < 8; i++) {
        D_800E00D8_save.progressBytes[i] = D_800DFE98_progressBytes[i];
    }

    D_800E00D8_save.trainingDone = D_800DFE8C_trainingDone;
    D_800E00D8_save.briefedEras = D_800DFEB8_briefedEras;
    D_800E00D8_save.seenCutscenes = D_800DFEBC_seenCutscenes;
    return 0;
}

// Runs Mechanisms_SaveRoomStates_8005AE18 and Mechanisms_WriteSaveProgress_8005B4A0, then copies the save flag words D_800DFD80_saveFlags (Save_SetFlag_800963D4) into the save block D_800E00D8_save +0x5E4; called by Save_Commit and by Game_InGame before leaving play.
s32 Save_StoreFlags_80095DCC(void) {
    s32 i;

    Mechanisms_SaveRoomStates_8005AE18();
    Mechanisms_WriteSaveProgress_8005B4A0();

    for (i = 0; i < 0x20; i++) {
        D_800E00D8_save.flags[i] = D_800DFD80_saveFlags[i];
    }

    return 0;
}

s32 Save_PackHeader_80095E24(void) {
    SoundVolumeBytes t;
    s32 m;

    D_800E00D8_save.options = 0;
    Sound_GetVolume_8008658C((struct VolumeOut *)&t);
    m = 0xFF0000;
    D_800E00D8_save.options |= (t.a << 16) & m;
    D_800E00D8_save.options |= t.b << 24;

    if (D_800EC410_game.stereo != 0) {
        D_800E00D8_save.options |= 1;
    }

    if (D_800EC410_game.vibration != 0) {
        D_800E00D8_save.options |= 2;
    }

    D_800E00D8_save.livesChipsPacked = D_800EC410_game.lives | (D_800EC410_game.energyChips << 8);
    D_800E00D8_save.gadgetsOwned = D_800F51E0_gadgets.owned;
    D_800E00D8_save.gadgetButtons = *(s32 *)D_800F51E0_gadgets.buttons;
    D_800E00D8_save.heldGadgetAmmoPacked = ((D_800EC392_heldGadget << 16) & m) | (D_800F51E0_gadgets.slingAmmoFlash << 8) | D_800F51E0_gadgets.slingAmmoGuided;
    D_800E00D8_save.slingMaxPacked = ((D_800EC410_game.slingFlashMax << 8) & 0xFF00) | (u8)D_800EC410_game.slingGuidedMax;
    return 0;
}

s32 Save_StoreStageCursor_80095F2C(void) {
    D_800E07EC_saveStageCursor = (D_800EC410_game.selEra << 16) | (D_800EC410_game.selStage & 0xFFFF);
    return 0;
}

s32 Save_Load_80095F60(void) {
    SoundVolumes t;
    s32 i;
    u8 *dst;

    D_800E00D8_save = D_800E1940_cardFile.slot[D_800E3946_cardSlot];
    D_800EC410_game.lives = D_800E00D8_save.livesChipsPacked & 0xFF;
    D_800EC410_game.energyChips = ((s16)D_800E00D8_save.livesChipsPacked >> 8) & 0xFF;
    D_800F51E0_gadgets.owned = D_800E00D8_save.gadgetsOwned;
    *(s32 *)D_800F51E0_gadgets.buttons = D_800E00D8_save.gadgetButtons;
    D_800F51E0_gadgets.slingAmmoFlash = D_800E00D8_save.heldGadgetAmmoPacked >> 8;
    D_800F51E0_gadgets.slingAmmoGuided = D_800E00D8_save.heldGadgetAmmoPacked;
    D_800EC410_game.slingFlashMax = (D_800E00D8_save.slingMaxPacked >> 8) & 0xFF;
    D_800EC410_game.slingGuidedMax = D_800E00D8_save.slingMaxPacked & 0xFF;
    Gadget_Switch_8007ACC4((D_800E00D8_save.heldGadgetAmmoPacked >> 16) & 0xFF, -1);

    if (D_800E00D8_save.options & 1) {
        D_800EC410_game.stereo = 1;
    } else {
        D_800EC410_game.stereo = 0;
    }

    if (D_800E00D8_save.options & 2) {
        D_800EC410_game.vibration = 1;
    } else {
        D_800EC410_game.vibration = 0;
    }

    t.a = (D_800E00D8_save.options >> 16) & 0xFF;
    t.b = D_800E00D8_save.options >> 24;
    Sound_SetVolume_800863BC(t);
    D_800EC410_game.gameOvers = D_800E00D8_save.gameOvers;
    D_800EC410_game.selEra = D_800E00D8_save.stageCursor >> 16;
    D_800EC410_game.selStage = D_800E00D8_save.stageCursor;
    dst = (u8 *)D_800DF8E0_roomMonkeyStates;

    for (i = 0; i < 0x2F0; i++) {
        dst[i] = D_800E00D8_save.roomMonkeyStates[i];
    }

    for (i = 0; i < 0x20; i++) {
        D_800DFD30_stageStatus[i] = D_800E00D8_save.stageStatus[i];
        D_800DFD58_stageMonkeysCaught[i] = D_800E00D8_save.monkeysCaught[i];
        D_800DFE00_bestTimes[i] = D_800E00D8_save.bestTimes[i];
    }

    for (i = 0; i < 0x80; i++) {
        D_800DFC30_coinTable[i] = D_800E00D8_save.coinTable[i];
    }

    for (i = 0; i < 0x20; i++) {
        D_800DFD80_saveFlags[i] = D_800E00D8_save.flags[i];
    }

    for (i = 0; i < 8; i++) {
        D_800DFE98_progressBytes[i] = D_800E00D8_save.progressBytes[i];
    }

    D_800DFE8C_trainingDone = D_800E00D8_save.trainingDone;
    D_800DFE90_raceFlags = D_800E00D8_save.raceFlags;
    D_800DFEB8_briefedEras = D_800E00D8_save.briefedEras;
    D_800DFEBC_seenCutscenes = D_800E00D8_save.seenCutscenes;
    D_800EC410_game.coins = Save_CountCoins_80084AD4();

    if (D_800DFE90_raceFlags & RACE_FLAG_WON) {
        D_800EC410_game.coins += 5;
    }

    if (D_800DFE90_raceFlags & (RACE_FLAG_WON << 8)) {
        D_800EC410_game.coins += 5;
    }

    return 0;
}

// ---- Best times, flags, progress bytes and stage status ------------------

s32 Save_UpdateBestTime_800962B0(void) {
    if (Stage_IsTimed_80097758() != 0) {
        if ((D_800EC410_game.stage >= STAGE_SPECTER_LAND_A) && (D_800EC410_game.stage <= STAGE_SPECTER_LAND_F)) {
            D_800EC410_game.bestTime = D_800DFE00_bestTimes[STAGE_SPECTER_LAND_A];

            if (D_800EC410_game.stageClock < (u32)D_800DFE00_bestTimes[STAGE_SPECTER_LAND_A]) {
                D_800DFE00_bestTimes[STAGE_SPECTER_LAND_A] = D_800EC410_game.stageClock;
                return 0;
            }

            return 0;
        }

        D_800EC410_game.bestTime = D_800DFE00_bestTimes[D_800EC410_game.stage];

        if (D_800EC410_game.stageClock < (u32)D_800DFE00_bestTimes[D_800EC410_game.stage]) {
            D_800DFE00_bestTimes[D_800EC410_game.stage] = D_800EC410_game.stageClock;
        }

        return 0;
    }

    return 0;
}

CardSlot *Save_GetBlock_8009636C(void) {
    return &D_800E00D8_save;
}

// Returns D_800E00D8_save.name (0x800E00F0, the save block +0x18) (16 bytes cleared by Save_NewGame).
u8 *Save_GetName_80096378(void) {
    return D_800E00D8_save.name;
}

void *Save_GetRoomMonkeyStates_80096384(void) {
    return &D_800DF8E0_roomMonkeyStates;
}

s32 Save_TotalMonkeysCaught_80096390(u8 *counts) {
    s32 sum;
    s32 i;
    u8 *p;

    p = counts;
    if (p == 0) {
        p = D_800DFD58_stageMonkeysCaught;
    }

    i = sum = 0;
    for (; i < 0x19; i++) {
        sum += p[i];
    }

    return sum;
}

void** Save_GetCoinTable_800963C8(void) {
    return (void**)(&D_800DFC30_coinTable);
}

s32 Save_SetFlag_800963D4(s32 flag) {
    s32 *ptr = D_800DFD80_saveFlags;
    ptr[(flag << 11) >> 16] |= 1 << (flag & 0x1F);
    return 0;
}

// func_8009640C (0x8009640C) stays its own file: a frozen legacy source, tools/data/legacy_asm.json.
u32 Save_SetProgressByte_80096440(u32 idx, u32 value) {
    u32 low3;
    u8 *base;
    u32 *ptr;
    u32 shift;

    low3 = idx & 3;
    base = (u8 *)D_800DFE98_progressBytes;
    ptr = (u32 *)(base + (idx & 0x3FFFC));
    shift = low3 * 8;
    *ptr = (*ptr & ~(0xFF << shift)) | ((value & 0xFF) << shift);
    return 0;
}

// Progress byte `idx` of the save (D_800DFE98_progressBytes + idx); most callers compare it with 5; Mechanisms_LoadSaveProgress_8005B338 stores it.
u32 Save_ProgressByte_8009648C(u32 idx) {
    u32 shift = idx & 3;
#ifdef APE_NATIVE
    uintptr_t base = (uintptr_t)D_800DFE98_progressBytes;
    return (*(u32 *)(base + (idx & 0x3FFFC)) >> (shift * 8)) & 0xFF;
#else
    u32 base = PTOI(u32, D_800DFE98_progressBytes);
    return (*(u32 *)(base + (idx & 0x3FFFC)) >> (shift * 8)) & 0xFF;
#endif
}

s32 Save_SetRaceResult_800964BC(s32 room, s32 result) {
    u16 flags;

    if (room == ROOM_DIMA1) {
        flags = RACE_FLAG_RAN;

        if (result == TRANSITION_RESULTS) {
            if (!(D_800DFE90_raceFlags & RACE_FLAG_WON)) {
                D_800EC410_game.coins = D_800EC410_game.coins + 5;
                flags = RACE_FLAG_RAN | RACE_FLAG_FIRST_WIN;
            }

            flags |= RACE_FLAG_WON;
        }

        D_800DFE90_raceFlags &= 0xFFF7;
    } else {
        flags = RACE_FLAG_RAN << 8;

        if (result == TRANSITION_RESULTS) {
            if (!(D_800DFE90_raceFlags & (RACE_FLAG_WON << 8))) {
                D_800EC410_game.coins = D_800EC410_game.coins + 5;
                flags = (RACE_FLAG_RAN | RACE_FLAG_FIRST_WIN) << 8;
            }

            flags |= RACE_FLAG_WON << 8;
        }

        D_800DFE90_raceFlags &= 0xF7FF;
    }

    D_800DFE90_raceFlags |= flags;
    return 0;
}

// Race flags of `room` (callers pass 0x13 or 0x24): 0x13 -> low byte of
// D_800DFE90_raceFlags, otherwise the high byte (RACE_FLAG_*, card.h). Save_SetRaceResult_800964BC sets RACE_FLAG_RAN
// on any result and RACE_FLAG_WON on result 8; RACE_FLAG_FIRST_WIN marks the first result-8 run (the one that adds 5
// coins) and is cleared by the next run.
s32 Save_RaceFlags_80096590(s32 room) {
 if(room==ROOM_DIMA1)return (u8)D_800DFE90_raceFlags;
 return (D_800DFE90_raceFlags&0xFF00)>>8;
}

// Sets the briefedEras bit that Save_EraBriefed_800965F4 reads, for room `index`'s kind (the era); bns 021800's
// briefing calls it when it ends.
s32 Save_SetEraBriefed_800965BC(s32 index) {
 D_800DFEB8_briefedEras |= 1<<Room_Kind_80010CA4(index);
 return 0;
}

s32 Save_EraBriefed_800965F4(s32 room) {
    return ((u32)D_800DFEB8_briefedEras >> Room_Kind_80010CA4(room)) & 1;
}

// Sets bit `n` of D_800DFEBC_seenCutscenes and copies the word to the save record (CardSlot.seenCutscenes,
// D_800E00D8_save + 0x718). Cutscene_Main_80137B40 calls it with 1, 4 and 5.
s32 Save_MarkCutsceneSeen_80096620(s32 n) {
    D_800DFEBC_seenCutscenes |= 1 << n;
    D_800E07F0_saveSeenCutscenes = D_800DFEBC_seenCutscenes;
    return 0;
}

// Bit `n` of D_800DFEBC_seenCutscenes (Results_Main_80136208 tests 1 and 4).
s32 Save_CutsceneSeen_80096648(s32 n) {
    return ((u32)D_800DFEBC_seenCutscenes >> n) & 1;
}

// Clear status of `level` (D_800DFD30_stageStatus, CLEAR_STATUS_* in game.h): 2 shows "All Clear" in the
// level select; the six Specter Land levels (0x18..0x1D) share one byte.
s32 Save_StageStatus_80096660(s32 level) {
    if ((u32)(level - STAGE_SPECTER_LAND_A) < 6) {
        return D_800DFD48_specterLandStatus;
    }

    return D_800DFD30_stageStatus[level];
}

s32 Save_BestTime_80096694(s32 level) {
    if ((level - STAGE_SPECTER_LAND_A) < 6U) {
        return D_800DFE60_specterLandBestTime;
    }

    return D_800DFE00_bestTimes[level];
}

s32 Stage_MonkeyCount_800966CC(s32 index) {
#ifdef APE_NATIVE
 LevelEntry *entries=(LevelEntry *)PSX_RAM_PTR(0x80102400);
#else
 LevelEntry *entries=(LevelEntry *)0x80102400;
#endif

 if((u32)(index-STAGE_SPECTER_LAND_A)<6)return 24;
 return entries[index].stageMonkeys;
}

// Coins in level `index`: per-level table byte 3; unlike Stage_MonkeyCount it has no special case for 0x18-0x1D; no callers
s32 Stage_CoinCount_800966FC(s32 index) {
#ifdef APE_NATIVE
 LevelEntry *entries=(LevelEntry *)PSX_RAM_PTR(0x80102400);
#else
 LevelEntry *entries=(LevelEntry *)0x80102400;
#endif
 return entries[index].stageCoins;
}

s32 Save_StoreStageStatus_80096718(s32 level) {
    if (Stage_IsTimed_80097758() != 0) {
        return 0;
    }

    if ((level - STAGE_SPECTER_LAND_A) < 6U) {
        D_800DFD48_specterLandStatus = D_800EC410_game.clearStatus;
    } else {
        D_800DFD30_stageStatus[level] = D_800EC410_game.clearStatus;
    }

    return 0;
}

// ---- Entering and leaving rooms: the stage's monkey states ---------------

s32 Stage_EnterRoom_80096794(s32 room) {
    s16 i;
    s16 j;
    s32 firstRoom;
    LevelEntry *tbl;
    StageSection2 *hdr;
    u16 *p;

    D_800EC410_game.stageKind = Room_Kind_80010CA4(room);
    D_800EC410_game.stage = Room_Stage_80010CC0(room);

    if (D_800EC410_game.transitionReq.b == TRANSITION_STAGE_ENTER) {
        D_800EC410_game.monkeysCaught = 0;

        if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
            for (i = 0; i < 12; i++) {
                for (j = 0; j < 8; j++) {
                    D_800DFFE0_timeAttackMonkeyStates.b[i][j] = 0;
                }
            }
        }
    }

    D_800EC410_game.zakoKills = 0;
    D_800B3978_entryShowsHud = 1;
    Monkeys_ClearSavedStates_8003319C();
    Mechanisms_ClearSavedStates_8005ADB0();
    Items_ClearCollected_80084894();
    Zako_ClearRoomKills_800509C4();
    Sound_Reset_80086220();
    firstRoom = Stage_FirstRoom_8009772C(D_800EC410_game.stage);
    if (firstRoom == room && D_800EC410_game.stage != STAGE_TIME_STATION && D_800EC410_game.stage != STAGE_TRAINING && D_800EC410_game.stage != 0x22 &&
        D_800EC410_game.stage != STAGE_ATTRACT_DEMO && D_800EC410_game.stageKind != STAGE_KIND_DSPACE) {
#ifdef APE_NATIVE
        hdr = (StageSection2 *)PSX_RAM_PTR(0x80154000 + *(s32 *)PSX_RAM_PTR(0x801544CC));
#else
        hdr = (StageSection2 *)(0x80154000 + *(s32 *)PSX_RAM_PTR(0x801544CC));
#endif
        tbl = (LevelEntry *)PSX_RAM_PTR(0x80102400);
        p = hdr->unk40;
        D_800EC410_game.unk8194 = hdr;
        D_800EC410_game.roomCount = tbl[D_800EC410_game.stage].roomCount;

        if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
            D_800EC410_game.monkeysToCatch = tbl[D_800EC410_game.stage].monkeysToCatchTimeAttack;
        } else {
            D_800EC410_game.monkeysToCatch = tbl[D_800EC410_game.stage].monkeysToCatch;
        }

        i = 0;
        D_800EC410_game.stageMonkeys = Stage_MonkeyCount_800966CC(D_800EC410_game.stage);

        for (; i < D_800EC410_game.roomCount * 2; i++) {
            D_800E00A0_roomMonkeyCounts[i] = p[i + 3];
        }

        if ((u16)(D_800EC410_game.stage - STAGE_SPECTER_LAND_A) < 6) {
            D_800EC410_game.stageCoins = 0;

            for (i = STAGE_SPECTER_LAND_A; i <= STAGE_SPECTER_LAND_F; i++) {
                D_800EC410_game.stageCoins += tbl[i].stageCoins;
            }
        } else {
            D_800EC410_game.stageCoins = tbl[D_800EC410_game.stage].stageCoins;
        }

        if (firstRoom != ROOM_AMUSEA1) {
            if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
                for (i = 0; i < 12; i++) {
                    for (j = 0; j < 8; j++) {
                        D_800DFEC0_stageMonkeyStates.b[i][j] = 0;
                    }
                }

                if (D_800EC410_game.stage == STAGE_SPECTER_LAND_E) {
                    for (j = 0; j < 8; j++) {
                        D_800DFEC0_stageMonkeyStates.b[0][j] = D_800DFFE0_timeAttackMonkeyStates.b[0][j];
                    }
                } else if (D_800EC410_game.stage == STAGE_SPECTER_LAND_D) {
                    for (j = 0; j < 8; j++) {
                        D_800DFEC0_stageMonkeyStates.b[0][j] = D_800DFFE0_timeAttackMonkeyStates.b[1][j];
                        D_800DFEC0_stageMonkeyStates.b[1][j] = D_800DFFE0_timeAttackMonkeyStates.b[2][j];
                        D_800DFEC0_stageMonkeyStates.b[2][j] = D_800DFFE0_timeAttackMonkeyStates.b[3][j];
                        D_800DFEC0_stageMonkeyStates.b[3][j] = D_800DFFE0_timeAttackMonkeyStates.b[4][j];
                        D_800DFEC0_stageMonkeyStates.b[4][j] = D_800DFFE0_timeAttackMonkeyStates.b[5][j];
                    }
                }
            } else {
                for (i = 0; i < D_800EC410_game.roomCount; i++) {
                    for (j = 0; j < 8; j++) {
                        D_800DFEC0_stageMonkeyStates.b[i][j] = D_800DF8E0_roomMonkeyStates[Stage_FirstRoom_8009772C(D_800EC410_game.stage) + i][j];
                    }
                }
            }
        } else {
            for (i = 0; i < 12; i++) {
                for (j = 0; j < 8; j++) {
                    D_800DFEC0_stageMonkeyStates.b[i][j] = 0;
                }
            }
        }

        for (i = 0; i < 8; i++) {
            D_800EC410_game.savedMonkeyStates[i] = D_800DFEC0_stageMonkeyStates.b[room - Stage_FirstRoom_8009772C(D_800EC410_game.stage)][i];
        }

        if (D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
            D_800EC410_game.clearStatus = CLEAR_STATUS_COMPLETED;
        } else if ((u16)(D_800EC410_game.stage - STAGE_SPECTER_LAND_A) < 6) {
            D_800EC410_game.clearStatus = D_800DFD48_specterLandStatus;
            D_800EC410_game.monkeysCaught = D_800DFD70_specterLandMonkeysCaught;
        } else {
            D_800EC410_game.clearStatus = D_800DFD30_stageStatus[D_800EC410_game.stage];
            D_800EC410_game.monkeysCaught = D_800DFD58_stageMonkeysCaught[D_800EC410_game.stage];
        }

        D_800E00D0_entryClearStatus = D_800EC410_game.clearStatus;
    } else if (D_800EC410_game.stage == STAGE_ATTRACT_DEMO) {
        D_800EC410_game.roomCount = 1;
        D_800EC410_game.stageMonkeys = D_800B396C_demoMonkeyCounts[D_800EC410_game.demoIdx];
        D_800EC410_game.monkeysToCatch = D_800B396C_demoMonkeyCounts[D_800EC410_game.demoIdx];
        D_800EC410_game.stageCoins = 0;
    } else {
        D_800EC410_game.roomCount = 0;
        D_800EC410_game.stageMonkeys = 0;
        D_800EC410_game.monkeysToCatch = 0;
        D_800EC410_game.stageCoins = 0;
    }

    return 0;
}

s32 Stage_StoreProgress_80096EEC(void) {
    s32 i;
    s32 j;
    s32 idx;

    if (Stage_IsTimed_80097758() != 0) {
        return 0;
    }

    Monkeys_SaveStates_800334E8();
    idx = D_800EC410_game.room - Stage_FirstRoom_8009772C(D_800EC410_game.stage);

    for (i = 0; i < 8; i++) {
        D_800DFEC0_stageMonkeyStates.room[idx].states[i] = D_800EC410_game.savedMonkeyStates[i];
    }

    for (i = 0; i < D_800EC410_game.roomCount; i++) {
        for (j = 0; j < 8; j++) {
            D_800DF8E0_roomMonkeyStates[Stage_FirstRoom_8009772C(D_800EC410_game.stage) + i][j] = D_800DFEC0_stageMonkeyStates.room[i].states[j];
        }
    }

    if (D_800EC410_game.stage >= STAGE_SPECTER_LAND_A && D_800EC410_game.stage <= STAGE_SPECTER_LAND_F) {
        D_800DFD70_specterLandMonkeysCaught = D_800EC410_game.monkeysCaught;
    } else {
        D_800DFD58_stageMonkeysCaught[D_800EC410_game.stage] = D_800EC410_game.monkeysCaught;
    }

    return 0;
}

s32 Room_StoreStateOnExit_8009708C(s32 next) {
    s16 i;
    s16 j;
    s16 roomIdx;

    Mechanisms_SaveRoomStates_8005AE18();
    Mechanisms_WriteSaveProgress_8005B4A0();

    if (D_800EC410_game.room == ROOM_AMUSEA1 && D_800EC410_game.transitionReq.b == TRANSITION_DOOR_LOADING) {
        if (Stage_IsTimed_80097758() == 0) {
            D_800DFD70_specterLandMonkeysCaught = D_800EC410_game.monkeysCaught;
        }

        return 0;
    }

    Items_StoreCollected_800848BC();
    Zako_SaveRoomKills_800509EC();
    Monkeys_SaveStates_800334E8();
    roomIdx = D_800EC410_game.room - Stage_FirstRoom_8009772C(D_800EC410_game.stage);

    for (i = 0; i < 8; i++) {
        D_800DFEC0_stageMonkeyStates.room[roomIdx].states[i] = D_800EC410_game.savedMonkeyStates[i];
    }

    if (next == 0x45 && Stage_FirstRoom_8009772C(D_800EC410_game.stage) == D_800EC410_game.room && D_800EC410_game.transitionReq.b == TRANSITION_DOOR_LOADING) {
        if (Stage_IsTimed_80097758() != 0) {
            if (D_800EC410_game.stage == STAGE_SPECTER_LAND_E) {
                for (j = 0; j < 8; j++) {
                    D_800DFFE0_timeAttackMonkeyStates.room[0].states[j] = D_800DFEC0_stageMonkeyStates.room[0].states[j];
                }
            } else if (D_800EC410_game.stage == STAGE_SPECTER_LAND_D) {
                for (j = 0; j < 8; j++) {
                    D_800DFFE0_timeAttackMonkeyStates.room[1].states[j] = D_800DFEC0_stageMonkeyStates.room[0].states[j];
                    D_800DFFE0_timeAttackMonkeyStates.room[2].states[j] = D_800DFEC0_stageMonkeyStates.room[1].states[j];
                    D_800DFFE0_timeAttackMonkeyStates.room[3].states[j] = D_800DFEC0_stageMonkeyStates.room[2].states[j];
                    D_800DFFE0_timeAttackMonkeyStates.room[4].states[j] = D_800DFEC0_stageMonkeyStates.room[3].states[j];
                    D_800DFFE0_timeAttackMonkeyStates.room[5].states[j] = D_800DFEC0_stageMonkeyStates.room[4].states[j];
                }
            }
        } else {
            for (i = 0; i < D_800EC410_game.roomCount; i++) {
                for (j = 0; j < 8; j++) {
                    D_800DF8E0_roomMonkeyStates[Stage_FirstRoom_8009772C(D_800EC410_game.stage) + i][j] = D_800DFEC0_stageMonkeyStates.room[i].states[j];
                }
            }

            D_800DFD70_specterLandMonkeysCaught = D_800EC410_game.monkeysCaught;
        }
    }

    return 0;
}

s32 Room_RestoreStateOnEnter_800973C0(s32 room) {
    s16 i;
    s16 roomIdx;

    if (room == 0x45) {
        if (D_800EC410_game.transitionReq.b == TRANSITION_DOOR_ENTERED) {
            Mechanisms_ClearSavedStates_8005ADB0();
            return 0;
        }
    }

    if (D_800EC410_game.room == ROOM_AMUSEA1 && Stage_FirstRoom_8009772C(Room_Stage_80010CC0(room)) == room) {
        if (D_800EC410_game.transitionReq.b == TRANSITION_DOOR_ENTERED) {
            Stage_EnterRoom_80096794(room);
            return 0;
        }

        D_800B3978_entryShowsHud = 1;
    } else if (D_800EC410_game.transitionReq.b == TRANSITION_DOOR_ENTERED) {
        D_800B3978_entryShowsHud = 0;
    } else {
        D_800B3978_entryShowsHud = 1;
    }

    roomIdx = room - Stage_FirstRoom_8009772C(Room_Stage_80010CC0(room));

    for (i = 0; i < 8; i++) {
        D_800EC410_game.savedMonkeyStates[i] = D_800DFEC0_stageMonkeyStates.b[roomIdx][i];
    }

    Room_EmptyStub_80084980();
    Room_EmptyStub_80050B1C();
    return 0;
}

// Writes to *outCount how many of this room's monkeys (D_800E55C0_monkeys[8]) are in
// state 2 or 3, and returns whether that count reaches the room's monkey count
// D_800E00A0_roomMonkeyCounts[room - level's first room] (Archipelago labels this area "local lamp"). State 3 was seen
// at the moment of a capture in game (roaming monkeys read 4).
s32 Monkey_RoomCaughtCheck_80097534(s32 *outCount) {
    s32 count;
    s32 i;
    s16 idx;

    count = 0;

    for (i = 0; i < 8; i++) {
        if ((D_800E55C0_monkeys[i].state - 2) < 2U) {
            count++;
        }
    }

    *outCount = count;
    idx = D_800EC410_game.room - Stage_FirstRoom_8009772C(Room_Stage_80010CC0(D_800EC410_game.room));
    return count >= D_800E00A0_roomMonkeyCounts[idx];
}

// Was globalLamp_MonkeyDetect, after the Archipelago randomiser's labels for the two addresses it
// patches inside this function (globalLamp_MonkeyDetect2/1 at +92 and +96: USA 0x80097560/64, PAL 0x80097640/44).
// Renamed for what the body does.
//
// Loops every room in the level (D_800EC410_game.roomCount) x 8 monkey slots and counts those whose
// state byte satisfies (u32)(state - 2) < 2, i.e. state 2 or 3: the live slots D_800E55C0_monkeys for
// the current room, Room_MonkeyStates_80097F68 for the others. In the live slots Monkey_Think sets 3 on
// a net hit (and 2 at the catchFlash's end, which a netted monkey does not reach: it leaves the near set);
// Monkeys_SaveStates_800334E8 saves a caught monkey as 2 when the room is left. Seen in the running game: a
// netted monkey read 3 until its room was left and 2 once the room was entered again.
s32 Stage_CountCaughtMonkeys_800975E4(void) {
    s32 monkeyCount[2];
    s32 count;
    s32 i;
    s32 j;
    s32 base;
    u8 *states;

    count = 0;
    base = Stage_FirstRoom_8009772C(Room_Stage_80010CC0(D_800EC410_game.room));

    for (i = 0; i < D_800EC410_game.roomCount; i++) {
        if (D_800EC410_game.room == base + i) {
            for (j = 0; j < 8; j++) {
                if ((D_800E55C0_monkeys[j].state - 2) < 2U) {
                    count++;
                }
            }
        } else {
            states = (u8 *)Room_MonkeyStates_80097F68(base + i, monkeyCount);

            for (j = 0; j < 8; j++) {
                if ((states[j] - 2) < 2U) {
                    count++;
                }
            }
        }
    }

    return count;
}

// ---- Stage tables, the level select and training -------------------------

// Returns D_800B3978_entryShowsHud: Stage_EnterRoom sets 1; Room_RestoreStateOnEnter_800973C0 sets 0 for transition request 2 (room entered) and 1 otherwise (also 1 from room 0x45 into a level's first room). Transition_StageStartUpdate shows the lives and monkey panels and the cookies only when it is set.
s16 Room_EntryShowsHud_80097700(void) {
    return D_800B3978_entryShowsHud;
}

// Returns the s16 D_800B38D0[idx]; no C caller.
s16 Unused_GetTableB38D0_80097710(s32 idx) {
    return D_800B38D0[idx];
}

// First room id of level `idx` (D_800B3918_stageFirstRoom): 1 -> 1, 4 -> 6,
// 7 -> 19. Room id minus this gives the room's index within its level.
s32 Stage_FirstRoom_8009772C(s32 idx) {
    return D_800B3918_stageFirstRoom[idx];
}

// Returns D_800E00D0_entryClearStatus, the level's clear status (Game.clearStatus) saved when Stage_EnterRoom loaded it.
s16 Stage_EntryClearStatus_80097748(void) {
    return D_800E00D0_entryClearStatus;
}

// True in timed stages: game mode 0x13 (time attack) or stage kind
// D_800EC410_game+0x812A == 3 (Buzz Attack race; seen in game, where the race
// exited to results mode 0x19 and showed its clock). Callers include pause Retry,
// the HUD clock, best-time saving and the results-mode choice in Game_InGame.
s32 Stage_IsTimed_80097758(void) {
    if ((D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) || (D_800EC410_game.stageKind == STAGE_KIND_DSPACE)) {
        return 1;
    }

    return 0;
}

s32 LevelSelect_EntryKind_80097798(s32 room, s32 padRepeat) {
    s16 level;

    if ((Training_IsDone_800979C0(6) == 0) && (Save_StageStatus_80096660(STAGE_SPECTER_LAND_A) > 0) && (Room_Kind_80010CA4(room) != STAGE_KIND_DSPACE)) {
        D_800EC410_game.room = 0xFFFF;
        D_800B397A_trainingReturnPadRepeat = padRepeat;
        D_800B397C_trainingReturnRoom = room;
        return 2;
    }

    if ((Save_StageStatus_80096660(Room_Stage_80010CC0(room)) == CLEAR_STATUS_COMPLETED) && (padRepeat == PAD_START)) {
        return 3;
    }

    if (Training_Pending_8009789C(room) != 0) {
        return 2;
    }

    level = D_800B38B0_briefingStageByKind[Room_Kind_80010CA4(room)];
    if (level == Room_Stage_80010CC0(room)) {
        if (Save_EraBriefed_800965F4(room) == 0) {
            return 0;
        }
    }

    return 1;
}

s32 Training_Pending_8009789C(s32 id) {
    s32 i;

    for (i = 0; D_800B395C_trainingRooms[i] >= 0; i++) {
        if (D_800B395C_trainingRooms[i] == id && !((u32)D_800DFE8C_trainingDone & (1 << i))) {
            return 1;
        }
    }

    return 0;
}

s32 Training_Complete_80097900(void) {
    D_800DFE8C_trainingDone |= 1 << D_800B3980_trainingBits[D_800EC410_game.room - 0x5C];

    switch (D_800EC410_game.room) {
    case ROOM_TUTO1:
        Gadget_Give_8007B3B8(4);
        break;
    case ROOM_TUTO2:
        Gadget_Give_8007B3B8(8);
        break;
    case ROOM_TUTO3:
        Gadget_Give_8007B3B8(0x10);
        break;
    case ROOM_TUTO4:
        Gadget_Give_8007B3B8(0x20);
        break;
    case ROOM_TUTO5:
        Gadget_Give_8007B3B8(0x40);
        break;
    case ROOM_TUTO6:
        Gadget_Give_8007B3B8(0x80);
        break;
    case ROOM_TUTO7:
        Gadget_Give_8007B3B8(1);
        break;
    }

    return 0;
}

int Training_IsDone_800979C0(int n) {
    unsigned int t = 1u;
    t <<= n;
    t &= D_800DFE8C_trainingDone;
    return t != 0;
}

s32 Training_ExitRoom_800979DC(void) {
    switch (D_800EC410_game.room) {
    case ROOM_TUTO7:
        D_800EC410_game.room = ROOM_DINOWA1;
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING;
        break;
    case ROOM_TUTO1:
        D_800EC410_game.room = ROOM_JUNGLE1;
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING_FIRST;
        break;
    case ROOM_TUTO2:
        D_800EC410_game.room = ROOM_RUINSB1;
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING;
        break;
    case ROOM_TUTO3:
        D_800EC410_game.room = ROOM_KAIGAN1;
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING_FIRST;
        break;
    case ROOM_TUTO4:
        D_800EC410_game.room = D_800B397C_trainingReturnRoom;

        if (LevelSelect_EntryKind_80097798(D_800B397C_trainingReturnRoom, D_800B397A_trainingReturnPadRepeat) == 3) {
            D_800EC410_game.gameMode = GAME_MODE_TIME_ATTACK_BRIEFING;
        } else {
            D_800EC410_game.gameMode = GAME_MODE_BRIEFING;
        }
        break;
    case ROOM_TUTO5:
        D_800EC410_game.room = ROOM_SNOWYB1;
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING;
        break;
    case ROOM_TUTO6:
        D_800EC410_game.room = ROOM_MACHIA1;
        D_800EC410_game.gameMode = GAME_MODE_BRIEFING_FIRST;
        break;
    }

    return 0;
}

// ---- Clear status, time attack and the stage info ------------------------

// True once enough monkeys are caught: +0x816E (caught) against +0x8190 (the
// HUD's monkey count) in Time Attack, or against +0x8190 / +0x818E depending on
// +0x8136 elsewhere; levels 0x11, 0x16 and 0x18..0x1D also need a story flag
// (Save_ProgressByte_8009648C(n) == 5).
s32 Stage_CaptureGoalMet_80097B40(void) {
    Game *g = &D_800EC410_game;
    Game *h;
    u16 n;

    if (g->gameMode == GAME_MODE_TIME_ATTACK) {
        return g->monkeysCaught >= g->monkeysToCatch;
    }

    switch (g->stage) {
    case STAGE_TV_TOWER:
        if (Save_ProgressByte_8009648C(0) != SAVE_PROGRESS_DONE) {
            return 0;
        }

        if (g->monkeysCaught >= g->monkeysToCatch) {
            goto yes;
        }

        return 0;
    case STAGE_TRICK_CASTLE:
        if (Save_ProgressByte_8009648C(1) != SAVE_PROGRESS_DONE) {
            return 0;
        }

        if (g->monkeysCaught >= g->monkeysToCatch) {
            goto yes;
        }

        return 0;
    case STAGE_SPECTER_LAND_A:
    case STAGE_SPECTER_LAND_B:
    case STAGE_SPECTER_LAND_C:
    case STAGE_SPECTER_LAND_D:
    case STAGE_SPECTER_LAND_E:
    case STAGE_SPECTER_LAND_F:
        if (Save_ProgressByte_8009648C(3) != SAVE_PROGRESS_DONE) {
            return 0;
        }

        if (D_800EC410_game.monkeysCaught >= D_800EC410_game.monkeysToCatch) {
        // every "goto yes" shares this one return 1 inside the switch; plain
        // return 1 statements lay the function out differently; needed for the byte match
        yes:
            return 1;
        }

        return 0;
    }

    h = &D_800EC410_game;
    n = h->clearStatus;
    if (n == CLEAR_STATUS_NONE && h->monkeysCaught >= h->monkeysToCatch) {
        goto yes;
    }

    if (n == CLEAR_STATUS_CLEARED && h->monkeysCaught >= h->stageMonkeys) {
        goto yes;
    }

    if (n == CLEAR_STATUS_COMPLETED && h->monkeysCaught >= h->stageMonkeys) {
        goto yes;
    }

    return 0;
}

s32 Stage_UpdateClearStatus_80097CDC(void) {
    if (D_800EC410_game.gameMode != GAME_MODE_STAGE || D_800EC410_game.stageKind == STAGE_KIND_DSPACE) {
        return 0;
    }

    switch (D_800EC410_game.stage) {
    case STAGE_TRICK_CASTLE:
    case STAGE_TV_TOWER:
    case STAGE_SPECTER_LAND_A:
    case STAGE_SPECTER_LAND_B:
    case STAGE_SPECTER_LAND_C:
    case STAGE_SPECTER_LAND_D:
    case STAGE_SPECTER_LAND_E:
    case STAGE_SPECTER_LAND_F:
        if (D_800EC410_game.monkeysCaught >= D_800EC410_game.monkeysToCatch) {
            D_800EC410_game.clearStatus = CLEAR_STATUS_COMPLETED;
        } else {
            D_800EC410_game.clearStatus = CLEAR_STATUS_CLEARED;
        }
        break;
    case STAGE_FINAL_GET:
        D_800EC410_game.clearStatus = CLEAR_STATUS_COMPLETED;
        break;
    default:
        if (D_800EC410_game.monkeysCaught >= D_800EC410_game.monkeysToCatch) {
            D_800EC410_game.clearStatus = CLEAR_STATUS_CLEARED;
        }

        if (D_800EC410_game.monkeysCaught >= D_800EC410_game.stageMonkeys) {
            D_800EC410_game.clearStatus = CLEAR_STATUS_COMPLETED;
        }
        break;
    }

    return 0;
}

// Fills *out with a level's info record (best time, monkeys caught / to catch / total, Time Attack count, coins, coin total, clear status); -1 if idx >= 0x20, else 0
s32 Stage_GetInfo_80097DEC(u32 idx, StageInfo *out) {
    LevelEntry *e;
    s32 i;

    if (idx >= 0x20) {
        return -1;
    }

    e = (LevelEntry *)PSX_RAM_PTR(0x80102400);
    out->bestTime = Save_BestTime_80096694(idx);
    out->stageMonkeys = Stage_MonkeyCount_800966CC(idx);
    out->monkeysToCatchTimeAttack = e[idx].monkeysToCatchTimeAttack;
    out->monkeysToCatch = e[idx].monkeysToCatch;
    out->clearStatus = Save_StageStatus_80096660(idx);

    if (idx - STAGE_SPECTER_LAND_A < 6) {
        out->coinTotal = 0;

        for (i = STAGE_SPECTER_LAND_A; i <= STAGE_SPECTER_LAND_F; i++) {
            out->coinTotal += ((LevelEntry *)PSX_RAM_PTR(0x80102400))[i].stageCoins;
        }
    } else {
        out->coinTotal = e[idx].stageCoins;
    }

    if (D_800EC410_game.gameMode == GAME_MODE_STAGE || D_800EC410_game.gameMode == GAME_MODE_TIME_ATTACK) {
        out->coins = D_800EC410_game.coins;
        out->monkeysCaught = D_800EC410_game.monkeysCaught;
    } else {
        out->coins = 0;

        if (idx - STAGE_SPECTER_LAND_A < 6) {
            out->monkeysCaught = D_800DFD70_specterLandMonkeysCaught;
        } else {
            out->monkeysCaught = D_800DFD58_stageMonkeysCaught[idx];
        }
    }

    return 0;
}

// Time-attack rank thresholds for level `index` (< 30; else 0): s16 times at
// 0x80102408 + index * 16, bronze [0], silver [1], gold [2], then the ultra time [3]
// (Briefing_Screen_801375B4 reads all four). The results screen ranks a clear time t as Gold if
// t <= [2], Silver if t <= [1], Bronze if t <= [0], else unranked (seen: 26"24
// on Raining Lake -> Gold).
void *TimeAttack_RankTimes_80097F40(unsigned int index)
{
    if (index >= 30) {
        return 0;
    }

    return (void *)((0x80102400 + (index << 4)) | 8);
}

StageMonkeyStates *Room_MonkeyStates_80097F68(s32 room, s32 *out) {
    s32 idx;

    if (Room_Stage_80010CC0(room) == STAGE_TRAINING) {
        return 0;
    }

    if (Room_Stage_80010CC0(room) == STAGE_TIME_STATION) {
        return 0;
    }

    if (Room_Stage_80010CC0(room) == STAGE_SPECTER_LAND_A) {
        return 0;
    }

    idx = room - Stage_FirstRoom_8009772C(Room_Stage_80010CC0(room));
    *out = D_800E00A0_roomMonkeyCounts[idx];
    return &D_800DFEC0_stageMonkeyStates.room[idx];
}

// 1 when stageStatus is 2 (COMPLETED) for every level slot 0-24 except 0, 7, 14, 18, 19 and 23 (7 and 14 are the two
// Buzz Attack races; why the others are skipped is not known), else 0. Only bns 0C3000's
// Unused_WaitThenCutscene_8013DD64 calls it, so its use in the game is unseen.
s32 func_8009800C(void) {
    s32 i;

    for (i = 0; i < 25; i++) {
        if (i != 0 && i != 7 && i != 14 && i != 18 && i != 19 && i != 23) {
            if (D_800DFD30_stageStatus[i] != CLEAR_STATUS_COMPLETED) {
                return 0;
            }
        }
    }

    return 1;
}

// ---- Coins and scores ----------------------------------------------------

// Coins collected in `level`: the level's rooms (first room +
// room count from the per-level table at 0x80102400) that pass
// Save_RoomCoinTaken. Levels 0x18..0x1D (Specter Land) count together.
// Callers: LevelSelect_AllCoins (compares it with the level's coin total), Briefing_DrawCounts
// and Pause_StatusScreen (draw it).
s32 Save_StageCoins_80098090(s32 level) {
    LevelEntry *tbl;
    s32 start;
    s32 total;
    s32 i;
    s32 count;

    tbl = (LevelEntry *)PSX_RAM_PTR(0x80102400);

    if ((level - STAGE_SPECTER_LAND_A) < 6U) {
        start = Stage_FirstRoom_8009772C(STAGE_SPECTER_LAND_A);
        total = tbl[STAGE_SPECTER_LAND_A].roomCount;

        for (i = STAGE_SPECTER_LAND_B; i <= STAGE_SPECTER_LAND_F; i++) {
            total += tbl[i].roomCount;
        }

        count = 0;
    } else {
        start = Stage_FirstRoom_8009772C(level);
        total = tbl[level].roomCount;
        count = 0;
    }

    for (i = start; i < start + total; i++) {
        if (Save_RoomCoinTaken_800849D4(i) != 0) {
            count++;
        }
    }

    return count;
}

// Declared void, but Pause_HubStatusScreen uses the result: Save_CompletionScore's return is left in v0.
void Save_CurrentScore_80098168(void) {
    CardSlot save;
    s32 i;

    save.raceFlags = D_800DFE90_raceFlags;

    for (i = 0; i < 0x80; i++) {
        save.coinTable[i] = D_800DFC30_coinTable[i];
    }

    for (i = 0; i < 0x20; i++) {
        save.bestTimes[i] = D_800DFE00_bestTimes[i];
        save.stageStatus[i] = D_800DFD30_stageStatus[i];
        save.monkeysCaught[i] = D_800DFD58_stageMonkeysCaught[i];
    }

    for (i = 0; i < 8; i++) {
        save.progressBytes[i] = D_800DFE98_progressBytes[i];
    }

    Save_CompletionScore_8009824C((CardSlotScore *)&save);
}

s32 Save_CompletionScore_8009824C(CardSlotScore *save) {
    s32 score;
    s32 i;
    CoinEntry *p;

    score = Save_TotalMonkeysCaught_80096390(save->monkeysCaught);

    for (i = 0; i < 25; i++) {
        if (i != 0 && i != 7 && i != 14 && i != 18 && i != 19 && i != 23) {
            if (save->stageStatus[i] == CLEAR_STATUS_CLEARED) {
                score += 15;
            } else if (save->stageStatus[i] == CLEAR_STATUS_COMPLETED) {
                score += 25;
            }

            if (save->bestTimes[i] < ((LevelEntry *)PSX_RAM_PTR(0x80102400))[i].goldTime) {
                score += 8;
            } else if (save->bestTimes[i] < ((LevelEntry *)PSX_RAM_PTR(0x80102400))[i].silverTime) {
                score += 7;
            } else if (save->bestTimes[i] < ((LevelEntry *)PSX_RAM_PTR(0x80102400))[i].bronzeTime) {
                score += 5;
            }
        }
    }

    if (save->stageStatus1E == CLEAR_STATUS_COMPLETED) {
        score += 15;
    }

    if (save->raceFlags & RACE_FLAG_WON) {
        score += 15;
    }

    if (save->raceFlags & (RACE_FLAG_WON << 8)) {
        score += 15;
    }

    p = save->coinTable;

    for (i = 0; i < 0x80; i++) {
        if (p[i].room == 0xFF) {
            break;
        }

        score += 2;
    }

    if ((save->progressBytes4to7 & 0xFF) == 5) {
        score += 8;
    }

    if (((save->progressBytes4to7 >> 8) & 0xFF) == 5) {
        score += 8;
    }

    if (save->progressByte8 == 5) {
        score += 8;
    }

    return score;
}

// Returns 0; called by Collision_RingVsPlayer_80077D78 and Collision_UpdateAttack_800780E8.
int Collision_ReturnZero_80098400(void) {
    return 0;
}
