// sound.c: the game's sound layer over the sound library (Snd_): setup, the volumes and CD volume, the room's
// looping sounds and their per-frame update, loading and unloading a stage's banks, the BGM and its layers,
// playing sound effects plain, looped and at a position, positional volume, the loop slots, and the per-tick
// played-sound list, 0x80086110-0x80088744, Sound_Init .. Sound_MarkPlayedThisFrame in address order. One of
// the developers' original files, recovered from the link layout: nop padding closes the text on both sides
// (1 word after Slingshot_DrawLockOnRing, 3 before RoomObjs_Init at 0x80088750); its rodata (the error
// strings from D_800A62E0_strSndLoopGetErrorLoop) starts on a 16-byte boundary after 8 bytes of padding and
// ends in 8 bytes of padding before jtbl_800A6390, its data (D_800B2A70_roomSoundLoops, D_800B2DC8_seTable)
// starts after 12 bytes of padding and ends in 8 bytes before D_800B3400_roomObjScratch, and its bss
// (D_800BF430_soundLoops ..) is its own. The file name is ours, from the Sound_
// prefix; no string names it. It builds in two parts: Sound_StartRoomLoops and Sound_SetLoopsAudible need
// -mhard-float (the loop-invariant hoisting pin), the rest the default register count
// (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Snd_IsDmaBusy_800A1D88
#define DECLARES_Snd_PlaySEEx_800A3298
#define DECLARES_Snd_PlaySE_800A3238
#include "ctx.h"
#include "sound.h"
#include "game.h"
#include "player.h"
#include "monkey.h"
#include "card.h"
#include "libetc.h"
#include "libc.h"
#include "libgte.h"
#ifdef APE_NATIVE
#include <stdio.h>
#endif
#include "camera.h"

// Declared as returning s16 (the definition returns int): the shipped code in this file needs it.
s16 Snd_IsDmaBusy_800A1D88(void);

// Declared as taking bank, prog, key, volL, volR and pitch as s32 (the definition takes u8, u8, u8, s16, s16 and
// s16): the shipped code in this file needs it.
s16 Snd_PlaySEEx_800A3298(s32 bank, s32 prog, s32 key, s32 volL, s32 volR, s32 pitch);

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Snd_PlaySE_800A3238(s32 bank, s32 prog, s32 key);

// The two volumes Sound_GetVolume_8008658C copies out (SoundState.seVol, bgmVol).
typedef struct VolumeOut {
    s32 seVol;                          // SoundState.seVol
    s32 bgmVol;                         // SoundState.bgmVol
} VolumeOut;

// A looping sound, D_800BF430_soundLoops[24].
typedef struct SoundLoop {
    s16 id;                             // sound id; high nibble = type (0 plain; 0x1000 no position, volume set only while a transition runs (0x1000 scaled by the transition timer); 0x2000 point; 0x3000/0x4000 line; 0x5000 kept by Sound_StartRoomLoops; 0x6000 follows a monkey; 0x7000 follows posPtr); -1 = free
    s16 handle;                         // Snd_PlaySE/Snd_PlaySEEx result (SndSeq slot); -1 = none
    s16 posX;                           // source position X (Sound_CalcPosVolume reads +4 as an SVECTOR)
    s16 posY;                           // source position Y
    s16 posZ;                           // source position Z
    s16 rangeXY;                        // type 0x4000 (any line type but 0x3000): cutoff distance measured in the X-Y plane from (posX, posY - offsetY), i.e. from a line along Z; full volume within 0x800, fading linearly to silent at this distance, silent beyond it
    s16 offsetY;                        // subtracted from posY by the line types
    s16 rangeYZ;                        // type 0x3000: cutoff distance measured in the Y-Z plane from (posY - offsetY, posZ), i.e. from a line along X; full volume within 0x800, fading linearly to silent at this distance, silent beyond it
    s16 rangeOrMonkey;                  // Sound_CalcPosVolume range for types 0x2000/0x7000 (room loops copy their range here); for type 0x6000 the D_800E55C0_monkeys index (Monkey_Draw / Monkey_StartFly pass curMonkey->id via Sound_StartLoop)
    s16 playing;                        // 1 while the handle plays, 0 after it is stopped or failed to start
    s16 slot;                           // own index in the table; -1 = free
    s16 quietStart;                     // 1 = Sound_PlayLooped(1, ...) started it through Snd_PlaySEEx at volume 1/1 (of 0x1000), and Sound_SetLoopsAudible(1) leaves its volume alone; only plain (type 0) ids store it; the 12 other files that call Sound_PlayLooped(1, ...) all call Sound_SetSEPosVolume too
    Vec3i *posPtr;                       // position the sound follows (type 0x7000)
} SoundLoop;

// A room's loop record (D_800B2A70_roomSoundLoops[room].loops), copied into a loop slot by Sound_StartRoomLoops.
typedef struct RoomLoopRec {
    s16 id;                             // sound id; the list ends at a negative id
    s16 type;                           // type bits ORed into id (the table is edited in place)
    s16 posX;                           // copied to the loop entry posX
    s16 posY;                           // copied to the loop entry posY
    s16 posZ;                           // copied to the loop entry posZ
    s16 range;                          // copied to both the entry's rangeOrMonkey (+0x10) and rangeXY (+0xA)
    s16 offsetY;                        // copied to the entry offsetY
    s16 rangeYZ;                        // type 0x3000: cutoff distance measured in the Y-Z plane from (posY - offsetY, posZ), i.e. from a line along X; full volume within 0x800, fading linearly to silent at this distance, silent beyond it
} RoomLoopRec;

// A room's entry of D_800B2A70_roomSoundLoops.
typedef struct {
    RoomLoopRec *loops;                 // the room's loop record list, ended by id < 0; NULL = none
    s32 unk4;
} RoomLoops;

// A sound bank handle (D_800BF732_soundBgmBank, D_800BF734_soundStageBank).
typedef struct {
    s16 handle;                         // bank handle (Snd_OpenBank result)
} BankHandle;

// The header of a stage's sound data, as Sound_LoadBank relocates and opens it.
typedef struct SoundOverlay {
    s32 unk0;
    s32 unk4;                           // nonzero: Sound_LoadBank(2) also opens stageBankHdr / stageBankSamples
    s32 unk8;
    s32 unkC;
    s32 unk10;
    s32 bgmBankHdr;                     // "SShd" header of the bank opened into SoundState.bank[1] (D_800BF732_soundBgmBank, the bank Sound_OpenBGM opens bgmSeq on); file offset, relocated at load
    s32 stageBankHdr;                   // "SShd" header of the second bank, opened into SoundState.bank[2] (D_800BF734_soundStageBank) only when +4 is nonzero; relocated at load
    s32 bgmSeq;                         // "SSsq" BGM sequence data (Snd_OpenSeq checks the magic at +0xC), copied to Game.bgmSeq; relocated at load
    s32 bgmBankSamples;                 // sample data for bgmBankHdr (first Snd_OpenBank arg, DMA'd to SPU 0x41810); relocated at load
    s32 stageBankSamples;               // sample data for stageBankHdr (DMA'd to SPU 0x69010); relocated at load
} SoundOverlay;

// A sound effect, D_800B2DC8_seTable[id].
typedef struct SoundEntry {
    s16 bank;                           // SoundState.bank index (0 common, 1 stage BGM bank, 2 stage SEs)
    s16 prog;                           // SE program in the bank (Snd_PlaySE prog); the Sound Test prints it as "B"
    s16 key;                            // SE key within the program (Snd_PlaySE key); the Sound Test prints it as "No"
    s16 handle;                         // result of the last play (SndSeq slot, -1 = failed)
} SoundEntry;

// Sound_PlaySEAt's left and right volume from Sound_CalcPosVolume_80087D64.
typedef struct {
    s16 volL;                           // left volume scale, 0x1000 = full
    s16 volR;                           // right volume scale
    s16 unk4;
    s16 unk6;
} SoundVolumes;

// A left and right volume scale (Sound_CalcLoopVolume_80087FB8's output).
typedef struct {
    s16 volL;                           // left volume scale, 0x1000 = full
    s16 volR;                           // right volume scale
} VolPair;

// A sound played this tick, D_800BF6D0_frameSEs[12].
typedef struct FrameSE {
    s16 type;                           // -1 = free, 0 = Sound_PlaySE, 1 = Sound_PlaySEAt (volL/volR stored)
    s16 id;                             // SE id played this tick
    s16 volL;                           // left volume of a positional play
    s16 volR;                           // right volume of a positional play
} FrameSE;

s32 Sound_UpdateBGMLayers_8008772C(void);
s32 Sound_CalcPosVolume_80087D64(SVECTOR *pos, s16 range, s16 *out);
s32 Sound_CalcLoopVolume_80087FB8(SoundLoop *loop, VolPair *out);
s32 Sound_ClearLoops_8008826C(void);
SoundLoop *Sound_AllocLoopSlot_800882A8(void);
s32 Sound_ReleaseLoopSlot_800882E4(s16 sound, s16 handle);
s32 Sound_PlayedThisFrame_80088680(s16 sound);
s32 Sound_MarkPlayedThisFrame_800886D4(s16 type, s16 sound, VolPair *vol);

// ---- Setup and volume ----------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
SoundState D_800BF730_sound;
extern s16 D_800BF73A_soundMasterVol;
extern u16 D_800BF740_soundSfxVolume;
extern s16 D_800BF73E_soundBgmVolume;
extern s16 D_800BF736_soundBgmSeq;
extern short D_800BF746_soundStartedBgm;
SoundLoop D_800BF430_soundLoops[24];
RoomLoopRec D_800B2A40[] = {
    { 172, 8192, 4096, -1536, -4096, 6144, 0, 0 }, { 173, 8192, 4096, -1536, -4096, 6144, 0, 0 },
    { -1, 0, 0, 0, 0, 0, 0, 0 },
};
RoomLoops D_800B2A70_roomSoundLoops[] = {
    { 0 }, { D_800B2A40, 0 }, { (RoomLoopRec *)0x8013F24C, 0 }, { (RoomLoopRec *)0x80141070, 0 }, { 0 }, { 0 },
    { (RoomLoopRec *)0x80142704, 0 }, { 0 }, { (RoomLoopRec *)0x80142734, 0 }, { (RoomLoopRec *)0x80142754, 0 },
    { 0 }, { 0 }, { 0 }, { 0 }, { (RoomLoopRec *)0x80141260, 0 }, { (RoomLoopRec *)0x8013E7F0, 0 },
    { (RoomLoopRec *)0x8013E810, 0 }, { (RoomLoopRec *)0x8013E830, 0 }, { 0 }, { 0 },
    { (RoomLoopRec *)0x8013E840, 0 }, { (RoomLoopRec *)0x8013E880, 0 }, { (RoomLoopRec *)0x80141218, 0 },
    { (RoomLoopRec *)0x80141268, 0 }, { (RoomLoopRec *)0x80142A70, 0 }, { 0 }, { 0 },
    { (RoomLoopRec *)0x80142AE0, 0 }, { (RoomLoopRec *)0x80142AF0, 0 }, { (RoomLoopRec *)0x80140AD4, 0 },
    { (RoomLoopRec *)0x801418A4, 0 }, { (RoomLoopRec *)0x801418C4, 0 }, { 0 }, { (RoomLoopRec *)0x801411D0, 0 },
    { (RoomLoopRec *)0x80141210, 0 }, { 0 }, { 0 }, { 0 }, { (RoomLoopRec *)0x8013F800, 0 }, { 0 }, { 0 }, { 0 },
    { (RoomLoopRec *)0x80141BB0, 0 }, { 0 }, { 0 }, { (RoomLoopRec *)0x80144C3C, 0 }, { 0 },
    { (RoomLoopRec *)0x80144C8C, 0 }, { 0 }, { (RoomLoopRec *)0x80144CAC, 0 }, { 0 }, { 0 }, { 0 },
    { (RoomLoopRec *)0x801412CC, 0 }, { (RoomLoopRec *)0x8014133C, 0 }, { (RoomLoopRec *)0x8014136C, 0 }, { 0 },
    { (RoomLoopRec *)0x80141594, 0 }, { 0 }, { (RoomLoopRec *)0x80141C0C, 0 }, { 0 },
    { (RoomLoopRec *)0x80141C4C, 0 }, { (RoomLoopRec *)0x80141C7C, 0 }, { (RoomLoopRec *)0x80144140, 0 }, { 0 },
    { 0 }, { 0 }, { 0 }, { 0 }, { (RoomLoopRec *)0x8013D6D0, 0 }, { 0 }, { 0 }, { (RoomLoopRec *)0x80142A70, 0 },
    { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { (RoomLoopRec *)0x801441C0, 0 }, { (RoomLoopRec *)0x801441D0, 0 }, { 0 },
    { (RoomLoopRec *)0x8013FA40, 0 }, { (RoomLoopRec *)0x801441E0, 0 }, { 0 }, { 0 },
    { (RoomLoopRec *)0x80144220, 0 }, { 0 }, { 0 }, { (RoomLoopRec *)0x8013E420, 0 }, { 0 },
    { (RoomLoopRec *)0x8013E460, 0 }, { (RoomLoopRec *)0x8013E4A0, 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 },
    { 0 }, { 0 }, { (RoomLoopRec *)0x80142734, 0 }, { (RoomLoopRec *)0x8013E7F0, 0 },
    { (RoomLoopRec *)0x8013E840, 0 }, { (RoomLoopRec *)0x8014136C, 0 }, { 0 }, { 0 }, { 0 },
};
char D_800A62E0_strSndLoopGetErrorLoop[] = " Sound Loop Table Get Error LOOP (%x)!!\n";
SVECTOR D_800BF748_soundListener;
extern BankHandle D_800BF732_soundBgmBank;
extern BankHandle D_800BF734_soundStageBank;
extern s32 D_800E3974_cdLoadRoom;
SoundEntry D_800B2DC8_seTable[] = {
    { 0 }, { 0, 0, 1, 0 }, { 0, 0, 2, 0 }, { 0, 0, 3, 0 }, { 0, 0, 4, 0 }, { 0, 0, 5, 0 }, { 0, 0, 6, 0 },
    { 0, 0, 7, 0 }, { 0, 0, 8, 0 }, { 0, 0, 9, 0 }, { 0, 0, 10, 0 }, { 0, 0, 11, 0 }, { 0, 0, 12, 0 },
    { 0, 0, 13, 0 }, { 0, 0, 14, 0 }, { 0, 0, 15, 0 }, { 0, 0, 16, 0 }, { 0, 1, 0, 0 }, { 0, 1, 1, 0 },
    { 0, 1, 2, 0 }, { 0, 1, 3, 0 }, { 0, 1, 4, 0 }, { 0, 1, 5, 0 }, { 0, 1, 6, 0 }, { 0, 1, 7, 0 }, { 0, 1, 8, 0 },
    { 0, 1, 9, 0 }, { 0, 1, 10, 0 }, { 0, 1, 11, 0 }, { 0, 1, 12, 0 }, { 0, 1, 13, 0 }, { 0, 1, 14, 0 },
    { 0, 1, 15, 0 }, { 0, 1, 16, 0 }, { 0, 1, 17, 0 }, { 0, 1, 18, 0 }, { 0, 1, 19, 0 }, { 0, 1, 20, 0 },
    { 0, 1, 21, 0 }, { 0, 1, 22, 0 }, { 0, 1, 23, 0 }, { 0, 1, 24, 0 }, { 0, 1, 25, 0 }, { 0, 1, 26, 0 },
    { 0, 1, 27, 0 }, { 0, 1, 28, 0 }, { 0, 1, 29, 0 }, { 0, 1, 30, 0 }, { 0, 1, 31, 0 }, { 0, 1, 32, 0 },
    { 0, 1, 33, 0 }, { 0, 1, 34, 0 }, { 0, 1, 35, 0 }, { 0, 1, 36, 0 }, { 0, 1, 37, 0 }, { 0, 1, 38, 0 },
    { 0, 1, 39, 0 }, { 0, 1, 40, 0 }, { 0, 1, 41, 0 }, { 0, 1, 42, 0 }, { 0, 1, 43, 0 }, { 0, 1, 44, 0 },
    { 0, 1, 45, 0 }, { 0, 1, 46, 0 }, { 0, 1, 47, 0 }, { 0, 1, 48, 0 }, { 0, 1, 49, 0 }, { 0, 1, 50, 0 },
    { 0, 2, 0, 0 }, { 0, 2, 1, 0 }, { 0, 2, 2, 0 }, { 0, 2, 3, 0 }, { 0, 2, 4, 0 }, { 0, 2, 5, 0 }, { 0, 2, 6, 0 },
    { 0, 2, 7, 0 }, { 0, 2, 8, 0 }, { 0, 2, 9, 0 }, { 0, 2, 10, 0 }, { 0, 2, 11, 0 }, { 0, 2, 12, 0 },
    { 0, 2, 13, 0 }, { 0, 2, 14, 0 }, { 0, 2, 15, 0 }, { 0, 2, 16, 0 }, { 0, 2, 17, 0 }, { 0, 2, 18, 0 },
    { 0, 2, 19, 0 }, { 0, 2, 20, 0 }, { 0, 2, 21, 0 }, { 0, 2, 22, 0 }, { 0, 2, 23, 0 }, { 0, 2, 24, 0 },
    { 0, 2, 25, 0 }, { 0, 2, 26, 0 }, { 0, 3, 0, 0 }, { 0, 3, 1, 0 }, { 0, 3, 2, 0 }, { 0, 3, 3, 0 },
    { 0, 3, 4, 0 }, { 0, 3, 5, 0 }, { 0, 3, 6, 0 }, { 0, 3, 7, 0 }, { 0, 3, 8, 0 }, { 0, 3, 9, 0 },
    { 0, 3, 10, 0 }, { 0, 3, 11, 0 }, { 0, 3, 12, 0 }, { 0, 3, 13, 0 }, { 0, 3, 14, 0 }, { 0, 3, 15, 0 },
    { 0, 3, 16, 0 }, { 0, 3, 17, 0 }, { 0, 3, 18, 0 }, { 0, 4, 0, 0 }, { 0, 4, 1, 0 }, { 0, 4, 2, 0 },
    { 0, 4, 3, 0 }, { 0, 4, 4, 0 }, { 0, 4, 5, 0 }, { 0, 4, 6, 0 }, { 0, 4, 7, 0 }, { 0, 4, 8, 0 }, { 0, 4, 9, 0 },
    { 0, 4, 10, 0 }, { 0, 4, 11, 0 }, { 0, 4, 12, 0 }, { 0, 4, 13, 0 }, { 0, 4, 14, 0 }, { 0, 4, 15, 0 },
    { 0, 4, 16, 0 }, { 0, 4, 17, 0 }, { 0, 5, 0, 0 }, { 0, 5, 1, 0 }, { 0, 5, 2, 0 }, { 0, 5, 3, 0 },
    { 0, 5, 4, 0 }, { 0, 5, 5, 0 }, { 0, 5, 6, 0 }, { 0, 5, 7, 0 }, { 0, 6, 0, 0 }, { 0, 6, 1, 0 }, { 0, 6, 2, 0 },
    { 0, 6, 3, 0 }, { 0, 6, 4, 0 }, { 0, 6, 5, 0 }, { 0, 6, 6, 0 }, { 0, 6, 7, 0 }, { 0, 6, 8, 0 }, { 0, 6, 9, 0 },
    { 0, 6, 10, 0 }, { 0, 6, 11, 0 }, { 0, 7, 0, 0 }, { 0, 7, 1, 0 }, { 0, 7, 2, 0 }, { 0, 7, 3, 0 },
    { 0, 7, 4, 0 }, { 0, 7, 5, 0 }, { 0, 7, 6, 0 }, { 0, 7, 7, 0 }, { 0, 7, 8, 0 }, { 0, 7, 9, 0 },
    { 0, 7, 10, 0 }, { 0, 7, 11, 0 }, { 0, 7, 12, 0 }, { 0, 7, 13, 0 }, { 0, 7, 14, 0 }, { 0, 7, 15, 0 },
    { 0, 7, 16, 0 }, { 0, 7, 17, 0 }, { 0, 7, 18, 0 }, { 0, 7, 19, 0 }, { 2, 0, 0, 0 }, { 2, 0, 1, 0 },
    { 2, 0, 2, 0 }, { 2, 0, 3, 0 }, { 2, 0, 4, 0 }, { 2, 0, 5, 0 }, { 2, 0, 6, 0 }, { 2, 0, 7, 0 }, { 2, 0, 8, 0 },
    { 2, 0, 9, 0 }, { 2, 0, 10, 0 }, { 2, 0, 11, 0 }, { 2, 0, 12, 0 }, { 2, 0, 13, 0 }, { 2, 0, 14, 0 },
    { 2, 0, 15, 0 }, { 2, 0, 16, 0 }, { 2, 0, 17, 0 }, { 2, 0, 18, 0 }, { 2, 0, 19, 0 }, { 2, 0, 20, 0 },
    { 2, 0, 21, 0 }, { 2, 0, 22, 0 }, { 2, 0, 23, 0 }, { 2, 0, 24, 0 }, { 2, 0, 25, 0 }, { 0 },
};
u8 D_800A630C_strSndErrorOn[] = " Error on %d %d %d\n";
char D_800A6320_strSndErrorOnLoop[] = " Error on loop %d %d %d\n";
char D_800A633C_strSndLoopGetError[] = " Sound Loop Table Get Error !!\n";
char D_800A635C_strSndLoopGetErrorAdd[] = " Sound Loop Table Get Error ADD  (%x)!!\n";
FrameSE D_800BF6D0_frameSEs[12];

s32 Sound_Init_80086110(void) {
    s32 *p;
    s32 i;

    Snd_SetTickRate_800A2380(1);
    Snd_SetMasterVolume_800A24C0(0, 0);
    D_800BF730_sound.masterVol = 0x7F;
    D_800BF730_sound.layerVol = 0x7F;
    D_800BF730_sound.layered = 0;
    D_800BF730_sound.bank[0] = -1;
    D_800BF730_sound.bank[1] = -1;
    D_800BF730_sound.bank[2] = -1;
    D_800BF730_sound.bgmSeq = -1;
    D_800BF730_sound.startedBgmSeq = -1;
    Sound_ResetVolume_80086500(0);
    Sound_ClearFrameSE_80088650();

    p = (s32 *)PSX_RAM_PTR(0x80154000);

    for (i = 0x3FFF; i >= 0; i--) {
        *p = 0;
        p++;
    }

    Snd_QueueSpuWrite_800A1910(0x80154000, 0x6FFFF, 0x10000);

    while (Snd_GetDmaBusy_800A1B04() != 0) {
        ;
    }

    Snd_SetSEVoiceLimit_800A206C(0xC);
    Snd_SetReverbType_800A2110(SPU_REV_MODE_STUDIO_C);
    Snd_SetReverbDepth_800A21D4(0xA, 0xA);
    Snd_SetInputEnable_800A29DC(1, 1);
    Snd_SetInputEnable_800A29DC(0, 0);
    Snd_SetCDVolume_800A2AF4(0x7F, 0x7F);
    Snd_SetExtVolume_800A2B50(0, 0);
    Snd_SetMasterVolume_800A24C0(D_800BF73A_soundMasterVol, D_800BF73A_soundMasterVol);
    return 0;
}

int Sound_Reset_80086220(void)
{
    Sound_ClearLoops_8008826C();
    Sound_StopSEResetVolume_80086248();
    return 0;
}

// Stops all sound effects and sets the effect banks' volume: the options value
// D_800BF740_soundSfxVolume in stage-related modes (9..0xD, 0x11..0x14, 0x17..0x19), else 0x7F.
s32 Sound_StopSEResetVolume_80086248(void) {
    u16 vol;
    u16 mode;

    Sound_StopAllSE_800A350C(1);
    VSync(0);
    mode = D_800EC410_game.gameMode;
    if (((mode - 0xA) < 4U) || ((mode - 0x11) < 4U) || ((mode - 0x17) < 3U) || (mode == GAME_MODE_LEVEL_SELECT)) {
        vol = D_800BF740_soundSfxVolume;
    } else {
        vol = 0x7F;
    }

    if (D_800BF730_sound.bank[0] >= 0) {
        Snd_SetBankSEVolume_800A2720(D_800BF730_sound.bank[0], vol);
    }

    if (D_800BF730_sound.bank[2] >= 0) {
        Snd_SetBankSEVolume_800A2720(D_800BF730_sound.bank[2], vol);
    }

    return 0;
}

s32 Sound_SetCDVolume_80086320(s32 mode) {
    s16 vol;

    switch (mode) {
    case 0:
        vol = D_800BF73E_soundBgmVolume * 127 / 75;
        Snd_SetCDVolume_800A2AF4(vol, vol);
        break;
    case 1:
        vol = D_800BF740_soundSfxVolume;
        Snd_SetCDVolume_800A2AF4(vol, vol);
        break;
    case 2:
        Snd_SetCDVolume_800A2AF4(0, 0);
        break;
    default:
        Snd_SetCDVolume_800A2AF4(127, 127);
        break;
    }

    return 0;
}

// Sets two volumes, each capped at 0x7F; the driver is called only for a changed value. bgmVol is the BGM volume: the Sound
// Test's "R1 bgm Mute on/off" toggles it between 0 and 0x30 (with seVol 0x7F).
// seVol is the sound-effect volume: it goes to the effect banks whose handles
// Sound_LoadBank stores at D_800BF730_sound +0 / +4.
s32 Sound_SetVolume_800863BC(s32 seVol, s32 bgmVol) {
    if (seVol >= 0x80) {
        seVol = 0x7F;
    }

    if (seVol != D_800BF730_sound.seVol) {
        D_800BF730_sound.seVol = seVol;

        if (D_800BF730_sound.bank[0] >= 0) {
            Snd_SetBankSEVolume_800A2720(D_800BF730_sound.bank[0], seVol);
        }

        if (D_800BF730_sound.bank[2] >= 0) {
            Snd_SetBankSEVolume_800A2720(D_800BF730_sound.bank[2], D_800BF730_sound.seVol);
        }
    }

    if (bgmVol >= 0x80) {
        bgmVol = 0x7F;
    }

    if (bgmVol == D_800BF730_sound.bgmVol) {
        return 0;
    }

    D_800BF730_sound.bgmVol = bgmVol;

    if (D_800BF730_sound.bgmSeq < 0) {
        return 0;
    }

    Snd_SetSeqVolume_800A2508(D_800BF730_sound.bgmSeq, bgmVol);
    return 0;
}

s32 Sound_SetBGMVolume_80086488(s32 mode, s32 vol) {
    s32 v;

    v = vol;

    if (mode != 0) {
        if (mode != 2) {
            v = 0x4B;
        }
    } else {
        v = D_800BF73E_soundBgmVolume;
    }

    if (D_800BF736_soundBgmSeq >= 0) {
        Snd_SetSeqVolume_800A2508(D_800BF736_soundBgmSeq, v);
    }

    return 0;
}

short Sound_GetBGMSeq_800864E0(void)
{
    return D_800BF736_soundBgmSeq;
}

// Returns D_800BF746_soundStartedBgm (sound +0x16): the BGM sequence handle Sound_StartBGM recorded, -1 after
// Sound_Init, Sound_Shutdown, Sound_LoadBank(2), Sound_FadeOutBGM or Sound_StopAndUnload modes 0/1/3 (mode 2 keeps it).
// Only caller Mechanism_AmbientSEInit_80143A1C (bns.0A3000, the overlay of Specter Land rooms 0x4E-0x50, 0x52, 0x54 and
// 0x55, whose handler tables list it for rooms 0x4E and 0x4F only).
short Sound_GetStartedBGMSeq_800864F0(void)
{
    return D_800BF746_soundStartedBgm;
}

s32 Sound_ResetVolume_80086500(s32 apply) {
    D_800BF730_sound.bgmVol = 0x4B;
    D_800BF730_sound.seVol = 0x7F;

    if (apply != 0) {
        if (D_800BF730_sound.bank[0] >= 0) {
            Snd_SetBankSEVolume_800A2720(D_800BF730_sound.bank[0], 0x7F);
        }

        if (D_800BF730_sound.bank[2] >= 0) {
            Snd_SetBankSEVolume_800A2720(D_800BF730_sound.bank[2], D_800BF730_sound.seVol);
        }

        if (D_800BF730_sound.bgmSeq < 0) {
            return 0;
        }

        Snd_SetSeqVolume_800A2508(D_800BF730_sound.bgmSeq, D_800BF730_sound.bgmVol);
    }

    return 0;
}

s32 Sound_GetVolume_8008658C(VolumeOut *out) {
    out->seVol = D_800BF730_sound.seVol;
    out->bgmVol = D_800BF730_sound.bgmVol;
    return 0;
}

s32 Sound_SaveVolume_800865B4(void) {
    D_800BF730_sound.savedSeVol = D_800BF730_sound.seVol;
    D_800BF730_sound.savedBgmVol = D_800BF730_sound.bgmVol;
    return 0;
}

// Copies the saved volumes back into seVol/bgmVol before calling Sound_SetVolume,
// so its change checks see no change and it makes no driver calls.
s32 Sound_RestoreVolume_800865D4(void) {
    D_800BF730_sound.seVol = D_800BF730_sound.savedSeVol;
    D_800BF730_sound.bgmVol = D_800BF730_sound.savedBgmVol;
    Sound_SetVolume_800863BC(D_800BF730_sound.savedSeVol, D_800BF730_sound.savedBgmVol);
    return 0;
}

// ---- Room loops ----------------------------------------------------------

s32 Sound_StartRoomLoops_80086618(void) {
    SoundLoop *e;
    RoomLoopRec *tbl;
    s16 i;

    for (i = 0; i < 0x18; i++) {
        e = &D_800BF430_soundLoops[i];
        if ((s16)(e->id & 0xF000) == 0x5000) {
            continue;
        }

        if (e->id < 0) {
            continue;
        }

        if (e->handle >= 0) {
            Snd_StopSE_800A337C(e->handle);
        }

        if ((s16)(e->id & 0xF000) == 0x7000) {
            e->id = -1;
            e->handle = -1;
            e->playing = 0;
            e->slot = -1;
            e->quietStart = 0;
        } else {
            Sound_ReleaseLoopSlot_800882E4(e->id, e->handle);
        }
    }

    tbl = D_800B2A70_roomSoundLoops[D_800EC410_game.room].loops;
    if (tbl == 0) {
        return 0;
    }

    for (i = 0; tbl[i].id >= 0; i++) {
        tbl[i].id |= tbl[i].type;
        e = Sound_AllocLoopSlot_800882A8();
        if (e == 0) {
            printf(D_800A62E0_strSndLoopGetErrorLoop, tbl[i].id);
            continue;
        }

        e->handle = Sound_PlayLooped_800879B8(1, tbl[i].id);
        e->id = tbl[i].id;
        e->posX = tbl[i].posX;
        e->posY = tbl[i].posY;
        e->posZ = tbl[i].posZ;
        e->rangeXY = tbl[i].range;
        e->offsetY = tbl[i].offsetY;
        e->rangeYZ = tbl[i].rangeYZ;
        e->rangeOrMonkey = tbl[i].range;
        e->posPtr = 0;

        if (e->handle >= 0) {
            e->playing = 1;
        } else {
            e->playing = 0;
        }
    }

    Sound_ClearFrameSE_80088650();
    return 0;
}

s32 Sound_SetLoopsAudible_80086860(s32 audible) {
    SoundLoop *p;
    s16 vol[2];
    s16 t;
    s32 i;

    for (i = 0; i < 0x18; i++) {
        p = &D_800BF430_soundLoops[i];
        if (p->id < 0) continue;

        if (p->handle < 0) continue;
        t = p->id & 0xF000;

        if (audible == 0) {
            if (t < 0x6000 && t != 0) continue;
            vol[1] = 0;
            vol[0] = 0;
            Snd_SetSEVolScale_800A3650(p->handle, 0, 0);
        } else {
            if (t != 0) continue;

            if (p->quietStart == 1) continue;
            Snd_SetSEVolScale_800A3650(p->handle, 0x1000, 0x1000);
        }
    }

    return 0;
}

s32 Sound_UpdateLoops_80086944(void) {
    s16 vol[2];
    SVECTOR pos;
    SoundLoop *e;
    s16 i;
    s16 type;
    s32 r;
    s32 k;
    s16 one;
    s16 neg;
    SVECTOR *pv;

    if (D_800EC410_game.transitionReq.b == TRANSITION_ARRIVAL || D_800E69C8_camRadarView == 1) {
        D_800BF748_soundListener = D_800EC410_game.cameraEye;
    } else {
        D_800BF748_soundListener.vx = D_800EC2A0_player.posX;
        D_800BF748_soundListener.vy = D_800EC2A0_player.posY;
        D_800BF748_soundListener.vz = D_800EC2A0_player.posZ;
    }

    for (i = 0; i < 0x18; i++) {
        e = &D_800BF430_soundLoops[i];
        // pv is never read; it puts the loop-invariant base setup ahead of the -1/1 constants, needed for the byte match
        pv = (SVECTOR *)&D_800BF430_soundLoops[i].posX;
        neg = -1;
        one = 1;

        if (e->id < 0) {
            continue;
        }

        type = e->id & 0xF000;
        if (type == 0x2000) {
            r = Sound_CalcPosVolume_80087D64((SVECTOR *)&D_800BF430_soundLoops[i].posX, e->rangeOrMonkey, vol);
            if (r == 0) {
                if (e->playing == 0) {
                    continue;
                }

                Sound_StopSE_80088144(e->id, e->handle);
                e->playing = 0;
                e->handle = neg;
                continue;
            }

            if (e->playing == 0) {
                e->handle = Sound_PlayLooped_800879B8(1, e->id);
                if (e->handle >= 0) {
                    e->playing = one;
                } else {
                    e->playing = 0;
                }

                continue;
            }
        } else if (type == 0x3000 || type == 0x4000) {
            r = Sound_CalcLoopVolume_80087FB8(e, (VolPair *)vol);
            if (r == 0) {
                if (e->playing == 0) {
                    continue;
                }

                Sound_StopSE_80088144(e->id, e->handle);
                e->playing = 0;
                e->handle = neg;
                continue;
            }

            if (e->playing == 0) {
                e->handle = Sound_PlayLooped_800879B8(1, e->id);
                if (e->handle >= 0) {
                    e->playing = one;
                } else {
                    e->playing = 0;
                }

                continue;
            }
        } else if (type == 0x5000) {
            continue;
        } else if (type == 0x6000) {
            if (D_800F4410_gameHi.freezeFlags & FREEZE_MONKEYS) {
                vol[1] = 0;
                vol[0] = 0;
            } else {
                pos.vx = D_800E55C0_monkeys[e->rangeOrMonkey].posX;
                pos.vy = D_800E55C0_monkeys[e->rangeOrMonkey].posY;
                pos.vz = D_800E55C0_monkeys[e->rangeOrMonkey].posZ;
                Sound_CalcPosVolume_80087D64(&pos, 0x2000, vol);
            }
        } else if (type == 0x7000) {
            if (D_800F4410_gameHi.freezeFlags & FREEZE_ZAKO) {
                vol[1] = 0;
                vol[0] = 0;
            } else {
                pos.vx = e->posPtr->x;
                pos.vy = e->posPtr->y;
                pos.vz = e->posPtr->z;

                if (Sound_CalcPosVolume_80087D64(&pos, e->rangeOrMonkey, vol) == 0) {
                    if (e->playing == 0) {
                        continue;
                    }

                    Sound_StopSE_80088144(e->id, e->handle);
                    e->playing = 0;
                    e->handle = neg;
                    continue;
                }

                if (e->playing == 0) {
                    e->handle = Sound_PlayLooped_800879B8(1, e->id);
                    if (e->handle >= 0) {
                        e->playing = one;
                    } else {
                        e->playing = 0;
                    }

                    continue;
                }
            }
        } else if (type == 0x1000) {
            if (D_800F4410_gameHi.transitionKind == 0) {
                continue;
            }

            vol[0] = 0x1000;
            vol[1] = 0x1000;
        } else {
            continue;
        }

        if (D_800F4410_gameHi.transitionKind - 1 < 4U) {
            k = 0x30 - D_800F4410_gameHi.transitionTimer;
            vol[0] = k * vol[0] / 48;
            vol[1] = k * vol[1] / 48;
        }

        Snd_SetSEVolScale_800A3650(D_800BF430_soundLoops[i].handle, vol[0], vol[1]);
    }

    Sound_UpdateBGMLayers_8008772C();
    return 0;
}

// Stub that returns 0; no callers.
int Unused_ReturnZero_80086D7C(void) {
    return 0;
}

// ---- Banks and BGM -------------------------------------------------------

// Bank 1: opens the bank with samples at 0x80154000 and header at 0x80100000 (SPU 0x1010) into
// D_800BF730_sound+0. Bank 3: samples at 0x80154000, header at 0x80146000 (SPU 0x41810) into +4, and sets
// reverb type 4, depth 10/10. Both then apply the effects volume (+0x10). Bank 2: stops all SEs, relocates
// the file at 0x80146000, opens its banks (handles at +2, and +4 when the file's +4 is nonzero), opens the
// BGM sequence and starts it unless the load room is 0x35/0x18/0x48/0x57/0x4E.
s32 Sound_LoadBank_80086D84(s32 bank) {
    s16 handle;
    SoundOverlay *ov;

#ifdef APE_NATIVE
    (void)handle; (void)ov;
    return 0;
#endif

    if (bank == 1) {
        handle = Snd_OpenBank_800A1B3C(0x80154000, (SndBankHdr *)PSX_RAM_PTR(0x80100000), 0x1010);

        while (Snd_IsDmaBusy_800A1D88() != 0) {
        }

        D_800BF730_sound.bank[0] = handle;

        if (handle >= 0) {
            Snd_SetBankSEVolume_800A2720(handle, D_800BF730_sound.seVol);
        }

        return 0;
    }

    if (bank == 3) {
        handle = Snd_OpenBank_800A1B3C(0x80154000, (SndBankHdr *)PSX_RAM_PTR(0x80146000), 0x41810);

        while (Snd_IsDmaBusy_800A1D88() != 0) {
        }

        Snd_SetReverbType_800A2110(SPU_REV_MODE_STUDIO_C);
        Snd_SetReverbDepth_800A21D4(10, 10);
        D_800BF730_sound.bank[2] = handle;

        if (handle >= 0) {
            Snd_SetBankSEVolume_800A2720(handle, D_800BF730_sound.seVol);
        }

        return 0;
    }

    if (bank == 2) {
#ifdef APE_NATIVE
        D_800BF730_sound.bank[1] = -1;
        D_800BF730_sound.bank[2] = -1;
        D_800BF730_sound.bgmSeq = -1;
        D_800BF730_sound.startedBgmSeq = -1;
#else
        Sound_StopAllSE_800A350C(1);
        VSync(0);
        ov = (SoundOverlay *)PSX_RAM_PTR(0x80146000);
        D_800BF730_sound.bank[1] = -1;
        D_800BF730_sound.bank[2] = -1;
        D_800BF730_sound.bgmSeq = -1;
        D_800BF730_sound.startedBgmSeq = -1;
        D_800EC410_game.soundFile = ov;
        ov->bgmBankHdr += PTOI(s32, ov);
        ov->stageBankHdr += PTOI(s32, ov);
        ov->bgmSeq += PTOI(s32, ov);
        ov->bgmBankSamples += PTOI(s32, ov);
        ov->stageBankSamples += PTOI(s32, ov);
        D_800EC410_game.bgmSeq = ov->bgmSeq;
        handle = Snd_OpenBank_800A1B3C(ov->bgmBankSamples, (SndBankHdr *)ov->bgmBankHdr, 0x41810);

        while (Snd_IsDmaBusy_800A1D88() != 0) {
        }

        D_800BF732_soundBgmBank.handle = handle;

        if (((SoundOverlay *)D_800EC410_game.soundFile)->unk4 != 0) {
            handle = Snd_OpenBank_800A1B3C(((SoundOverlay *)D_800EC410_game.soundFile)->stageBankSamples, (SndBankHdr *)(((SoundOverlay *)D_800EC410_game.soundFile)->stageBankHdr), 0x69010);

            while (Snd_IsDmaBusy_800A1D88() != 0) {
            }

            D_800BF734_soundStageBank.handle = handle;
        }

        if (D_800BF730_sound.bank[2] >= 0) {
            Snd_SetBankSEVolume_800A2720(D_800BF730_sound.bank[2], D_800BF730_sound.seVol);
        }

        Sound_OpenBGM_80087460();

        if (D_800E3974_cdLoadRoom != 0x35 && D_800E3974_cdLoadRoom != 0x18 && D_800E3974_cdLoadRoom != 0x48 && D_800E3974_cdLoadRoom != 0x57 && D_800E3974_cdLoadRoom != 0x4E) {
            Sound_StartBGM_80087534();
        }
#endif
    }

    return 0;
}

// (new room, old room): 1 when entering 0x4B, 4 or 0x22 from anywhere; 0x48 from 0x4C, 3 from 4 or 0x21 from 0x22; or moving either way between 0x1E and 0x20, 6 and 8, or 9 and 0xA. Game_Transition then closes the BGM sequence (Sound_StopAndUnload(3)) and Room_Enter copies the room file's section 0 into D_800EC410_game+0x8238 (the sequence Sound_OpenBGM opens).
s32 Sound_RoomSwapsBGM_80086FD8(s32 newRoom, s32 oldRoom) {
    if (newRoom == 0x4B || (newRoom == 0x48 && oldRoom == 0x4C) ||
        newRoom == 0x4 || (newRoom == 0x3 && oldRoom == 0x4) ||
        newRoom == 0x22 || (newRoom == 0x21 && oldRoom == 0x22) ||
        (newRoom == 0x20 && oldRoom == 0x1E) || (newRoom == 0x1E && oldRoom == 0x20) ||
        (newRoom == 0x8 && oldRoom == 0x6) || (newRoom == 0x6 && oldRoom == 0x8) ||
        (newRoom == 0x9 && oldRoom == 0xA) || (newRoom == 0xA && oldRoom == 0x9)) {
        return 1;
    }

    return 0;
}

s32 Sound_StopAndUnload_800870A8(s32 mode) {
    if (D_800BF730_sound.bgmSeq >= 0) {
        Snd_SetSeqVolume_800A2508(D_800BF730_sound.bgmSeq, 0);
        Snd_StopOrPauseSeq_800A2C4C(D_800BF730_sound.bgmSeq, 1);
    }

    switch (mode) {
    case SOUND_UNLOAD_KEEP_BANK0:
        if (D_800BF730_sound.bgmSeq >= 0) {
            while (Snd_CloseSeq_800A201C(D_800BF730_sound.bgmSeq) < 0) {
                ;
            }

            D_800BF730_sound.bgmSeq = -1;
            D_800BF730_sound.startedBgmSeq = -1;
        }

        Sound_ClearLoops_8008826C();
        Sound_StopAllSE_800A350C(1);
        VSync(0);

        if (D_800BF730_sound.bank[2] >= 0) {
            while (Snd_CloseBank_800A1DAC(D_800BF730_sound.bank[2]) < 0) {
                ;
            }
        }

        if (D_800BF730_sound.bank[1] >= 0) {
            while (Snd_CloseBank_800A1DAC(D_800BF730_sound.bank[1]) < 0) {
                ;
            }
        }

        D_800BF730_sound.bank[2] = -1;
        D_800BF730_sound.bank[1] = -1;
        break;
    case SOUND_UNLOAD_ALL:
        if (D_800BF730_sound.bgmSeq >= 0) {
            while (Snd_CloseSeq_800A201C(D_800BF730_sound.bgmSeq) < 0) {
                ;
            }

            D_800BF730_sound.bgmSeq = -1;
            D_800BF730_sound.startedBgmSeq = -1;
        }

        Sound_ClearLoops_8008826C();
        Sound_StopAllSE_800A350C(1);
        VSync(0);

        if (D_800BF730_sound.bank[2] >= 0) {
            while (Snd_CloseBank_800A1DAC(D_800BF730_sound.bank[2]) < 0) {
                ;
            }
        }

        if (D_800BF730_sound.bank[1] >= 0) {
            while (Snd_CloseBank_800A1DAC(D_800BF730_sound.bank[1]) < 0) {
                ;
            }
        }

        if (D_800BF730_sound.bank[0] >= 0) {
            while (Snd_CloseBank_800A1DAC(D_800BF730_sound.bank[0]) < 0) {
                ;
            }
        }

        D_800BF730_sound.bank[2] = -1;
        D_800BF730_sound.bank[1] = -1;
        D_800BF730_sound.bank[0] = -1;
        break;
    case SOUND_UNLOAD_NONE:
        break;
    case SOUND_UNLOAD_BGM:
        if (D_800BF730_sound.bgmSeq >= 0) {
            while (Snd_CloseSeq_800A201C(D_800BF730_sound.bgmSeq) < 0) {
                ;
            }

            D_800BF730_sound.bgmSeq = -1;
            D_800BF730_sound.startedBgmSeq = -1;
        }
        break;
    }

    return 0;
}

s32 Sound_Shutdown_80087334(void) {
    if (D_800BF730_sound.bgmSeq >= 0) {
        Snd_SetSeqVolume_800A2508(D_800BF730_sound.bgmSeq, 0);
        Snd_StopOrPauseSeq_800A2C4C(D_800BF730_sound.bgmSeq, 0);

        while (Snd_CloseSeq_800A201C(D_800BF730_sound.bgmSeq) < 0) {
        }

        D_800BF730_sound.bgmSeq = -1;
        D_800BF730_sound.startedBgmSeq = -1;
    }

    Sound_StopAllSE_800A350C(1);
    VSync(0);

    if (D_800BF730_sound.bank[2] >= 0) {
        while (Snd_CloseBank_800A1DAC(D_800BF730_sound.bank[2]) < 0) {
        }
    }

    if (D_800BF730_sound.bank[1] >= 0) {
        while (Snd_CloseBank_800A1DAC(D_800BF730_sound.bank[1]) < 0) {
        }
    }

    if (D_800BF730_sound.bank[0] >= 0) {
        while (Snd_CloseBank_800A1DAC(D_800BF730_sound.bank[0]) < 0) {
        }
    }

    Snd_SetReverbType_800A2110(SPU_REV_MODE_STUDIO_C);
    Snd_SetReverbDepth_800A21D4(0, 0);
    Snd_Shutdown_800A17F8();
    return 0;
}

s32 Sound_OpenBGM_80087460(void) {
    s16 seq;
    s32 bgm;

    bgm = D_800EC410_game.bgmSeq;
    if ((bgm == 0) || (D_800BF730_sound.bank[1] < 0)) {
        return -1;
    }

    seq = Snd_OpenSeq_800A1E90(D_800BF730_sound.bank[1], (u8 *)bgm);
    D_800BF730_sound.bgmSeq = seq;

    if (seq < 0) {
        return 0;
    }

    D_800BF730_sound.layered = 0;
    Snd_SetSeqVolume_800A2508(seq, 0);
    return 0;
}

s32 Game_IsPlayMode_800874E4(void) {
    u16 v = D_800EC410_game.gameMode;
    if ((v == GAME_MODE_TIME_STATION) || (v == GAME_MODE_STAGE) || (v == GAME_MODE_TRAINING) || (v == GAME_MODE_TIME_ATTACK) || (v == GAME_MODE_RACE)) {
        return 1;
    }

    return 0;
}

// Starts the BGM sequence and records it in startedBgmSeq. In play modes (Game_IsPlayMode) it fades in over
// 0x5A frames to bgmVol (a third of it when the load room is 0x46 and progress byte 8 is 5); otherwise by
// game mode: 3 (title) fades in to 0x6E, 8/0x10/0x1D/0x1E start at 0x4B, 9/0xA/0xC/0x12/0x14/0x17/0x19 start at
// bgmVol, any other mode fades in to 0x4B. Callers include Game_Transition, Room_Enter, Game_InGame,
// Sound_LoadBank(2) and stage-overlay boss events.
s32 Sound_StartBGM_80087534(void) {
    SoundState *p;
    u16 mode;

    p = &D_800BF730_sound;
    if (p->bgmSeq < 0) {
        return 0;
    }

    if (Game_IsPlayMode_800874E4() != 0) {
        if (D_800E3974_cdLoadRoom == 0x46 && Save_ProgressByte_8009648C(8) == SAVE_PROGRESS_DONE) {
            Snd_FadeInSeq_800A2F1C(p->bgmSeq, 0x5A, p->bgmVol / 3);
        } else {
            Snd_FadeInSeq_800A2F1C(D_800BF730_sound.bgmSeq, 0x5A, D_800BF730_sound.bgmVol);
        }
    } else {
        mode = D_800EC410_game.gameMode;
        if (mode == GAME_MODE_TITLE) {
            Snd_FadeInSeq_800A2F1C(p->bgmSeq, 0x5A, 0x6E);
        } else if (mode == GAME_MODE_BRIEFING_FIRST || mode == GAME_MODE_NEW_GADGET || (u16) (mode - 0x1D) < 2) {
            Snd_PlaySeq_800A2BAC(p->bgmSeq);
            Snd_SetSeqVolume_800A2508(p->bgmSeq, 0x4B);
        } else if ((u16) (mode - 9) < 2 || mode == GAME_MODE_TIME_ATTACK_BRIEFING || mode == GAME_MODE_RACE_BRIEFING ||
                   mode == GAME_MODE_RESULTS || mode == GAME_MODE_TIME_ATTACK_RESULTS || mode == GAME_MODE_RACE_RESULTS) {
            Snd_PlaySeq_800A2BAC(D_800BF730_sound.bgmSeq);
            Snd_SetSeqVolume_800A2508(D_800BF730_sound.bgmSeq, D_800BF730_sound.bgmVol);
        } else {
            Snd_FadeInSeq_800A2F1C(p->bgmSeq, 0x5A, 0x4B);
        }
    }

    D_800BF730_sound.startedBgmSeq = D_800BF730_sound.bgmSeq;
    return 0;
}

// Fades the music (handle D_800BF730_sound+6) to silence over 0x5A frames and sets startedBgmSeq to -1
// (e.g. when the title's idle timer starts the attract demo).
s32 Sound_FadeOutBGM_800876E4(void) {
    if (D_800BF730_sound.bgmSeq >= 0) {
        Snd_FadeSeqTo_800A3034(D_800BF730_sound.bgmSeq, 0x5A, 0);
        D_800BF730_sound.startedBgmSeq = -1;
    }

    return 0;
}

// Crossfades BGM channels while player stateFlags & 0xF0 == 0x80: channels whose program is 0x14-0x27 fade out and 0x28-0x3B fade in (Snd_FadeChannel_800A26AC), and back when the state ends. Called from Sound_UpdateLoops.
s32 Sound_UpdateBGMLayers_8008772C(void) {
    s16 i;
    u16 temp;

    if (D_800BF730_sound.bgmSeq < 0) {
        return 0;
    }

    if (D_800BF730_sound.layered == 0) {
        if ((D_800EC310_playerStateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_COVER) {
            return 0;
        }

        D_800BF730_sound.layered = 1;

        for (i = 0; i < 0x10; i++) {
            temp = Snd_GetChannelProgram_800A31B8(D_800BF730_sound.bgmSeq, i, 0);
            if ((u16) (temp - 0x14) < 0x14) {
                Snd_FadeChannel_800A26AC(D_800BF730_sound.bgmSeq, i, 0, 0xF);
            } else if ((u16) (temp - 0x28) < 0x14) {
                Snd_FadeChannel_800A26AC(D_800BF730_sound.bgmSeq, i, D_800BF730_sound.layerVol, 0xF);
            }
        }

        return 0;
    }

    if ((D_800EC310_playerStateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_COVER) {
        D_800BF730_sound.layered = 0;

        for (i = 0; i < 0x10; i++) {
            temp = Snd_GetChannelProgram_800A31B8(D_800BF730_sound.bgmSeq, i, 0);
            if ((u16) (temp - 0x14) < 0x14) {
                Snd_FadeChannel_800A26AC(D_800BF730_sound.bgmSeq, i, D_800BF730_sound.layerVol, 0xA);
            } else if ((u16) (temp - 0x28) < 0x14) {
                Snd_FadeChannel_800A26AC(D_800BF730_sound.bgmSeq, i, 0, 0xA);
            }
        }
    }

    return 0;
}

// ---- Sound effects -------------------------------------------------------

// Starts sound effect `id` from the SE table D_800B2DC8_seTable and returns the SndSeq
// slot Snd_PlaySE gave it (also kept in the entry's handle; -1 when the bank is
// not loaded or the play fails, 0 when it was already played this frame). Evidence: the Sound Test
// (bns.00B800) passes the selected "SE [n]" straight to this and prints the
// result as "V[n]".
s32 Sound_PlaySE_800878D0(s32 id) {
    s16 *tbl;
    SoundEntry *base;
    SoundEntry *p;
    s16 idx;
    s16 temp;

    tbl = D_800BF730_sound.bank;
    base = D_800B2DC8_seTable;
    p = &base[id];
    if (tbl[p->bank] < 0) {
        return -1;
    }

    idx = id;
    if (Sound_PlayedThisFrame_80088680(idx) != 0) {
        return 0;
    }

    if (Sound_MarkPlayedThisFrame_800886D4(0, idx, 0) == 0) {
        return 0;
    }

    temp = Snd_PlaySE_800A3238(tbl[p->bank], p->prog, p->key);
    p->handle = temp;

    if (temp < 0) {
        printf(D_800A630C_strSndErrorOn, id, p->prog, p->key);
    }

    return p->handle;
}

s32 Sound_PlayLooped_800879B8(s32 quietStart, s32 sound) {
    s16 *tbl;
    SoundEntry *base;
    SoundEntry *p;
    s16 idx;
    s16 i;
    s32 id;
    s32 handle;
    SoundLoop *e;

    idx = sound & 0xFFF;
    tbl = D_800BF730_sound.bank;
    base = D_800B2DC8_seTable;
    p = &base[idx];
    id = tbl[p->bank];
    if (id < 0) {
        return -1;
    }

    if (quietStart == 0) {
        handle = Snd_PlaySE_800A3238(id, p->prog, p->key);
    } else {
        handle = Snd_PlaySEEx_800A3298(id, p->prog, p->key, 1, 1, 0x1000);
    }

    if (handle < 0) {
        i = idx;
        printf(D_800A6320_strSndErrorOnLoop, i, D_800B2DC8_seTable[i].prog, D_800B2DC8_seTable[i].key);
        return -1;
    }

    if ((sound & ~0xFFF) == 0) {
        e = Sound_AllocLoopSlot_800882A8();
        if (e == 0) {
            printf(D_800A633C_strSndLoopGetError);
            return -1;
        }

        e->id = sound;
        e->handle = handle;
        e->playing = 1;
        e->quietStart = quietStart;
    }

    return handle;
}

// Positional Sound_PlaySE: plays sound `se` only if position `pos` is within
// hearing range (Sound_CalcPosVolume_80087D64, range 0x2000), with the volume / pan that gives.
// Returns 0, or -1 when the SE's bank is not loaded; the handle goes only into the SE table entry.
s32 Sound_PlaySEAt_80087AF8(s32 se, Vec3u *pos) {
    SoundVolumes vol;
    s16 *tbl;
    SoundEntry *base;
    SoundEntry *p;
    s16 idx;
    s16 handle;

    tbl = D_800BF730_sound.bank;
    base = D_800B2DC8_seTable;
    p = &base[se];
    if (tbl[p->bank] < 0) {
        return -1;
    }

    if (Sound_CalcPosVolume_80087D64((SVECTOR *)pos, 0x2000, (s16 *)&vol) != 0) {
        idx = se;
        if (Sound_PlayedThisFrame_80088680(idx) != 0) {
            return 0;
        }

        if (Sound_MarkPlayedThisFrame_800886D4(1, idx, (VolPair *)&vol) == 0) {
            return 0;
        }

        handle = Snd_PlaySEEx_800A3298(tbl[p->bank], p->prog, p->key, vol.volL, vol.volR, 0x1000);
        p->handle = handle;
        if (handle < 0) {
            printf(D_800A630C_strSndErrorOn, se, p->prog, p->key);
        }
    }

    return 0;
}

int Sound_SetSEPosVolume_80087C0C(int unused, short handle, short range, void *position)
{
    short volumes[2];

    if (handle < 0) {
        return -1;
    }

    if (Sound_CalcPosVolume_80087D64(position, range, volumes)) {
        Snd_SetSEVolScale_800A3650(handle, volumes[0], volumes[1]);
    } else {
        Snd_SetSEVolScale_800A3650(handle, 0, 0);
    }

    return 0;
}

// The first parameter is never read; every caller passes the sound's SE number there.
s32 Sound_ScaleSEVolume_80087C7C(s16 unused, s16 handle, s16 num, s16 den) {
    s16 vol[2];
    s16 scale;

    if (handle < 0) {
        return -1;
    }

    scale = (num << 12) / den;
    vol[0] = scale;
    vol[1] = scale;
    Snd_SetSEVolScale_800A3650(handle, scale, scale);
    return 0;
}

// The first parameter is never read; every caller passes the sound's SE number there.
s32 Sound_SetSEPitch_80087D00(s32 unused, s16 handle, s16 pitch) {
    if (handle < 0) {
        return -1;
    }

    Snd_SetSEPitchScale_800A36DC(handle, pitch);
    return 0;
}

s32 Sound_SetStereo_80087D3C(s16 stereo) {
    Snd_SetMono_800A2374(stereo ^ 1);
    return 0;
}

s32 Sound_CalcPosVolume_80087D64(SVECTOR *pos, s16 range, s16 *out) {
    SVECTOR v;
    SVECTOR srcDir;
    SVECTOR eye;
    SVECTOR viewDir;
    s32 dist;
    s32 left;
    s32 right;
    s32 c;
    s32 dx, dy, dz;

    out[1] = 0;
    out[0] = 0;
    dx = D_800BF748_soundListener.vx - pos->vx;
    dy = D_800BF748_soundListener.vy - pos->vy;
    dz = D_800BF748_soundListener.vz - pos->vz;
    dist = SquareRoot0(dx * dx + dy * dy + dz * dz);
    if (range < dist) {
        return 0;
    }

    if (dist <= 0x800) {
        left = 0x1000;
        right = left;
    } else {
        left = ((range - dist) << 12) / (range - 0x800);
        right = left;
    }

    if (D_800EC410_game.stereo != 0) {
        eye = D_800EC410_game.cameraEye;
        v.vx = pos->vx - eye.vx;
        v.vy = 0;
        v.vz = pos->vz - eye.vz;
        VectorNormalSS(&v, &srcDir);
        v.vy = 0;
        v.vx = D_800EC410_game.cameraAt.vx - eye.vx;
        v.vz = D_800EC410_game.cameraAt.vz - eye.vz;
        VectorNormalSS(&v, &viewDir);
        c = -viewDir.vz * srcDir.vx + viewDir.vx * srcDir.vz;
        if (c > 0) {
            c >>= 12;
            right = right * (0x1000 - c) / 4096;
        } else {
            c = -c;
            c /= 4096;
            left = left * (0x1000 - c) / 4096;
        }
    }

    out[1] = right;
    out[0] = left;

    if (right < 8 && left < 8) {
        return 0;
    }

    return 1;
}

s32 Sound_CalcLoopVolume_80087FB8(SoundLoop *loop, VolPair *out) {
    s32 dist;
    s32 rad;
    s32 valx;
    s32 valz;
    s32 mode;
    s32 h;

    out->volR = 0;
    out->volL = 0;
    mode = (s16)(loop->id & 0xF000);
    h = loop->posY - loop->offsetY;

    if ((D_800EC310_playerStateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_SWIM) {
        return 0;
    }

    if (mode == 0x3000) {
        dist = SquareRoot0((D_800BF748_soundListener.vy - h) * (D_800BF748_soundListener.vy - h) +
                             (D_800BF748_soundListener.vz - loop->posZ) * (D_800BF748_soundListener.vz - loop->posZ));
        rad = loop->rangeYZ;
        if (rad < dist) {
            return 0;
        }

        if (dist >= 0x801) {
            valx = ((rad - dist) << 12) / (rad - 0x800);
        } else {
            valx = 0x1000;
        }

        valz = valx;
    } else {
        dist = SquareRoot0((D_800BF748_soundListener.vy - h) * (D_800BF748_soundListener.vy - h) +
                             (D_800BF748_soundListener.vx - loop->posX) * (D_800BF748_soundListener.vx - loop->posX));
        rad = loop->rangeXY;
        if (rad < dist) {
            return 0;
        }

        if (dist < 0x801) {
            valx = 0x1000;
        } else {
            valx = ((rad - dist) << 12) / (rad - 0x800);
        }

        valz = valx;
    }

    out->volR = valz;
    out->volL = valx;

    if (valz < 8 && valx < 8) {
        return 0;
    }

    return 1;
}

// ---- Loop slots ----------------------------------------------------------

// Stops the SE in SndSeq slot `handle` (as returned by Sound_PlaySE for
// `sound`); a negative handle is ignored. For a plain (type 0) id it also frees the matching loop-table slot
// (Sound_ReleaseLoopSlot).
s32 Sound_StopSE_80088144(s32 sound, s32 handle) {
    s16 id;

    if (handle < 0) {
        return 0;
    }

    id = handle;
    Snd_StopSE_800A337C(id);

    if ((sound & -0x1000) != 0) {
        return 0;
    }

    Sound_ReleaseLoopSlot_800882E4(sound, id);
    return 0;
}

// Stops a looping sound and frees its loop-table slot (Sound_ReleaseLoopSlot); handle < 0 is ignored. Callers:
// the monkeys' Sound_StartLoop sounds 0x602D / 0x6050 and the Specter Land ride's 0x50AD / 0x50AE
// (Sound_PlayLoopedAddSlot).
s32 Sound_StopLoop_800881A8(s16 sound, s32 handle) {
    s16 val;

    if (handle < 0) {
        return 0;
    }

    val = handle;
    Snd_StopSE_800A337C(val);
    Sound_ReleaseLoopSlot_800882E4(sound, val);
    return 0;
}

s32 Sound_FreeLoopSlot_800881F8(s32 slot) {
    SoundLoop *p;
    SoundLoop *base;

    if (slot < 0) {
        return 0;
    }

    base = D_800BF430_soundLoops;
    p = base + slot;
    if (p->handle >= 0) {
        Snd_StopSE_800A337C(p->handle);
    }

    p->id = -1;
    p->handle = -1;
    p->playing = 0;
    p->slot = -1;
    p->quietStart = 0;
    return 0;
}

s32 Sound_ClearLoops_8008826C(void) {
    s32 i;

    for (i = 0; i < 0x18; i++) {
        D_800BF430_soundLoops[i].id = -1;
        D_800BF430_soundLoops[i].handle = -1;
        D_800BF430_soundLoops[i].playing = 0;
        D_800BF430_soundLoops[i].slot = -1;
        D_800BF430_soundLoops[i].quietStart = 0;
    }

    return 0;
}

SoundLoop *Sound_AllocLoopSlot_800882A8(void) {
    s32 i;

    for (i = 0; i < 0x18; i++) {
        if (D_800BF430_soundLoops[i].id < 0) {
            D_800BF430_soundLoops[i].slot = i;
            return &D_800BF430_soundLoops[i];
        }
    }

    return 0;
}

s32 Sound_ReleaseLoopSlot_800882E4(s16 sound, s16 handle) {
    s32 i;

    for (i = 0; i < 0x18; i++) {
        if (D_800BF430_soundLoops[i].handle == handle) {
            if (D_800BF430_soundLoops[i].id == sound) {
                D_800BF430_soundLoops[i].id = -1;
                D_800BF430_soundLoops[i].handle = -1;
                D_800BF430_soundLoops[i].playing = 0;
                D_800BF430_soundLoops[i].slot = -1;
                D_800BF430_soundLoops[i].quietStart = 0;
                return 0;
            }
        }
    }

    return -1;
}

s16 Sound_FindLoopHandle_80088358(s16 sound) {
    s32 i;

    for (i = 0; i < 0x18; i++) {
        if (D_800BF430_soundLoops[i].id == sound) {
            return D_800BF430_soundLoops[i].handle;
        }
    }

    return -1;
}

// Starts a looping sound and returns its handle (error text: "Sound Loop Table
// Get Error ADD"). Callers: Monkey_Draw for sound 0x602D and Monkey_StartFly for 0x6050 (both with the
// monkey id as rangeOrMonkey); Sound_StopLoop ends them.
s32 Sound_StartLoop_8008839C(s32 quietStart, s32 sound, s32 rangeOrMonkey) {
    s16 *tbl;
    SoundEntry *base;
    SoundEntry *p;
    SoundLoop *obj;
    s16 idx;
    s32 handle;

    idx = sound & 0xFFF;
    tbl = D_800BF730_sound.bank;
    base = D_800B2DC8_seTable;
    p = &base[idx];
    if (tbl[p->bank] >= 0) {
        obj = Sound_AllocLoopSlot_800882A8();
        if (obj == 0) {
            printf(D_800A635C_strSndLoopGetErrorAdd, idx);
            return -1;
        }

        if (quietStart == 0) {
            handle = Snd_PlaySE_800A3238(tbl[p->bank], p->prog, p->key);
        } else {
            handle = Snd_PlaySEEx_800A3298(tbl[p->bank], p->prog, p->key, 1, 1, 0x1000);
        }

        if (handle >= 0) {
            obj->id = sound;
            obj->rangeOrMonkey = rangeOrMonkey;
            obj->handle = handle;
            obj->playing = 1;
            return handle;
        }

        printf(D_800A6320_strSndErrorOnLoop, idx, D_800B2DC8_seTable[idx].prog, D_800B2DC8_seTable[idx].key);
    }

    return -1;
}

s16 Sound_AddLoopEntry_8008850C(s32 sound, s32 rangeOrMonkey, void *posPtr) {
    SoundLoop *p;
    s32 id;

    id = sound & 0xFFF;
    p = Sound_AllocLoopSlot_800882A8();
    if (p == 0) {
        printf(D_800A635C_strSndLoopGetErrorAdd, id);
        return -1;
    }

    p->handle = -1;
    p->playing = 0;
    p->id = sound;
    p->rangeOrMonkey = rangeOrMonkey;
    p->posPtr = (Vec3i *)posPtr;
    return p->slot;
}

// Plays SE id with Sound_PlayLooped, then claims a loop-table slot for the same id and handle (Sound_PlayLooped claims one itself only for plain type-0 ids, so for the typed 0x50AD / 0x50AE ids its callers pass this is the only slot). Callers: the Specter Land ride code in bns.09C000 (rooms 48-4C).
s32 Sound_PlayLoopedAddSlot_80088590(s16 quietStart, s16 sound) {
    s32 idx;
    SoundLoop *slot;

    idx = Sound_PlayLooped_800879B8(quietStart, sound);
    if (idx < 0) {
        return -1;
    }

    slot = Sound_AllocLoopSlot_800882A8();
    if (slot == 0) {
        printf(D_800A635C_strSndLoopGetErrorAdd, sound);
        return -1;
    }

    slot->id = sound;
    slot->handle = idx;
    slot->playing = 1;
    return idx;
}

// ---- Played this frame ---------------------------------------------------

// Reads prog (+2) and key (+4) of SE table entry `id`; the Sound Test prints
// them as "B[n] No[n]".
s32 Sound_GetSEInfo_80088620(s32 id, s32 *prog, s32 *key) {
    *prog = D_800B2DC8_seTable[id].prog;
    *key = D_800B2DC8_seTable[id].key;
    return 0;
}

s32 Sound_ClearFrameSE_80088650(void) {
    s32 i;

    for (i = 0; i < 12; i++) {
        D_800BF6D0_frameSEs[i].type = -1;
        D_800BF6D0_frameSEs[i].id = 0;
    }

    return 0;
}

s32 Sound_PlayedThisFrame_80088680(s16 sound) {
    s32 i;

    for (i = 0; i < 0xC; i++) {
        if (D_800BF6D0_frameSEs[i].type >= 0) {
            if (D_800BF6D0_frameSEs[i].id == sound) {
                return 1;
            }
        }
    }

    return 0;
}

s32 Sound_MarkPlayedThisFrame_800886D4(s16 type, s16 sound, VolPair *vol) {
    s32 i;

    for (i = 0; i < 12; i++) {
        if (D_800BF6D0_frameSEs[i].type < 0) {
            D_800BF6D0_frameSEs[i].type = type;
            D_800BF6D0_frameSEs[i].id = sound;

            if (type == 1) {
                D_800BF6D0_frameSEs[i].volL = vol->volL;
                D_800BF6D0_frameSEs[i].volR = vol->volR;
            }

            return 1;
        }
    }

    return 0;
}
