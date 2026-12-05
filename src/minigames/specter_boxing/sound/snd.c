// snd.c: the sound driver, MINI2's copy of the main EXE's (src/game/sound/snd.c) and the same code as MINI1's
// (src/minigames/ski_kidz_racing/sound/snd.c): the per-tick sequencer and its note events, voice allocation, pitch,
// volume and pan, sound-effect lookup, the sequence events and controllers, the SPU transfer queue and fades, init
// and shutdown, banks and sequences, the settings, and the sequence and sound-effect playback calls,
// 0x80121778-0x801292E4, Snd_Tick .. Snd_SetSEPitchScale_80129284 (MINI1's Snd_SetSEPitchScale) in address order. One of the
// developers' original files, recovered from the link layout. MINI2's linker leaves no padding between objects (its
// Sony objects start at any 4-byte phase), so no padding marks an edge here; Sony's objects do: LIBETC's VMODE ends
// right before Snd_Tick and LIBAPI's A08 (OpenEvent) starts right after Snd_SetSEPitchScale_80129284, so game objects fill exactly
// this range. They are one object because they are the main EXE's snd.c, which is one object there (nop padding on
// both sides): these 95 functions carry the names of that file's functions in the same order
// (Snd_LerpU8 is its Snd_LerpU8_800A0BEC, kept there in a separate legacy source), and only its Snd_OpenBankNoDma
// has no copy here; function for function the code is MINI1's. Inside, the data the functions use interleave from Snd_EvSENoteOn to
// Snd_CalcPan and from Snd_StepMasterFade to Snd_SetReverbType. Snd_LerpU8 is part of the
// file here; the main EXE's copy is a frozen legacy source of its own. It builds in two parts: Snd_CtlSELoop needs
// maspsx (where ASPSX 2.79 puts the load-delay nop; tools/data/compiler_assignments.json), and maspsx for the whole
// file changes almost every other function; both parts use GCC 2.8.1 -O2 -G0. The file name is ours, from the main
// EXE's file; no string names it.
// These are declared below as this file's shipped code needs them, not from their headers.
#ifndef PSX_IO
#define PSX_IO(addr) (addr)
#endif

#define DECLARES_EnableEvent
#include "ctx.h"
#include "sound.h"
#include "libsnd.h"
#include "boxing.h"
#include "libapi.h"

// Declared as returning void and taking argument 1 as void * (Sony's declaration in libapi.h: s32 EnableEvent(s32)):
// the shipped code in this file needs it.
extern void EnableEvent(void *);

// A program record (D_80170F40_sndProgram): an 8-byte head, then its tones.
typedef struct SndProgram {
    u8 lastTone;                        // low 7 bits = last tone index (tones 0..n); bit 7 clears singleTone; 0xFF = one tone picked by key - program[6] (Snd_EvNoteOn)
    u8 volume;                          // program volume (SndVoice.volProg)
    u8 pan;                             // program pan, combined with the tone and channel pan
    u8 unk03[5];                        // bytes 4-6 are read by index through the u8 pointer
    SndTone tones[1];                   // 0x08
} SndProgram;

// A controller event in the sequence data, at the read position.
typedef struct SndCtlEvent {
    u8 unk0;
    u8 unk1;
    u8 value;                           // controller value (event byte 2)
    u8 tag;                             // SE form: voice tag (event byte 3)
    u8 note;                            // SE form: note (event byte 4)
} SndCtlEvent;

// A queued SPU transfer (D_8016F300_sndDmaQueue): RAM address, size (bit 31 = read back from the SPU), SPU address.
typedef struct SndDmaXfer {
    u32 addr;                           // RAM source of the sample data
    u32 size;                           // bytes (SndBankHdr.sampleSize)
    u32 spu;                            // SPU destination address
} SndDmaXfer;

// The 16-byte head of a sequence's data (D_80170F48_sndCurData); the channel records follow it.
typedef struct SndSeqHead {
    u8 volume;                          // sequence master volume (byte 0 of the sequence data)
    u8 unk1;
    u8 unk2;
    u8 unk3;
    u8 pad4[0xE - 0x4];
    s8 unkE;
    u8 unkF;
} SndSeqHead;

// The voices, also read as 51 halfwords each by the functions that clear or scan them whole.
typedef union SndVoices {
    SndVoice v[24];
    u16 w[24][51];
} SndVoices;

// The open banks, also read as 3 words each by the functions that clear them.
typedef union SndBanks {
    SndBank b[0x7F];
    s32 w[0x7F][3];
} SndBanks;

// The SPU transfer queue, also read as 3 words per transfer by the function that drains it.
typedef union SndDmaQueue {
    SndDmaXfer x[0x20];
    u32 w[0x20][3];
} SndDmaQueue;

extern void DMACallback(s32, void *);

void Snd_EvSENoteOn_80121CE4(u8 seq);
void Snd_EvNoteOn_80122464(u8 seq);
void Snd_UpdateVoices_80122B34(void);
void Snd_SpinDelay_80123490(int count);
SndBankHdr *Snd_SelectSlot_801234BC(u32 seq);
u8 Snd_LookupProgram_80123564(u8 seq);
u8 Snd_AllocVoice_80123780(void);
u8 Snd_AllocSEVoice_80123964(u8 group, u8 priority);
u8 Snd_SENoteOff_80123DD8(u8 seq);
u8 Snd_EvNoteOff_80123F90(s32 seq);
void Snd_SetKeyOnBit_801240E8(u8 seq, u8 voice);
void Snd_SetNoiseBit_80124144(s32 seq, u32 voice);
void Snd_SetKeyOffBit_8012418C(u32 seq, u32 voice);
s32 Snd_ToneKeyInRange_801241E8(s32 lastTone, u8 tone, u8 key);
u16 Snd_CalcPitch_80124248(u8 note, u8 base, s8 fine, u8 pb, u8 range);
u16 Snd_CalcNoteVolume_80124368(u8 seq, u8 pan, u8 side);
u8 Snd_CalcPan_80124438(s32 mode, s32 tone);
void Snd_EvEndOfTrack_80124760(u8 seq);
void Snd_EvTempo_80124838(u8 index);
void Snd_EvProgramChange_80124884(u8 seq);
void Snd_CtlModulation_801248FC(u8 seq);
void Snd_CtlVibratoRate_80124ADC(u8 seq);
void Snd_CtlPortamento_80124D14(u8 seq);
void Snd_CtlVolume_80124EC8(u8 seq);
void Snd_CtlPan_80125214(u8 seq);
void Snd_CtlDamper_80125544(u8 seq);
void Snd_CtlSELoop_801256B8(s32 seq);
void Snd_CtlDataEntry_80125798(u8 seq);
void Snd_CtlNrpnLsb_80125B4C(u8 seq);
void Snd_CtlNrpnMsb_80125BD0(u8 seq);
void Snd_EvPitchBend_80125CE8(u8 seq);
void Snd_ReadDeltaTime_80125E54(u8 seq);
s32 Snd_ReadEvent_8012605C(u8 seq);
void Snd_FreeVoices_8012612C(void);
s16 Snd_VoiceSpuVolume_80126704(u8 voice, u8 side);
u8 Snd_LerpU8_801267AC(u8 a, u8 b, u8 t, u8 d);
void Snd_StepFades_80126808(u8 seq);
void Snd_StepMasterFade_80126B28(void);
void Snd_SetChannelVolume_80126CB0(s16 seq, s16 ch, s16 vol);
short Snd_MaxVolume_80126E00(short a, short b);
s16 Snd_ApplyVolScale_80126E88(u16 vol, s32 scale);
s16 Snd_StartSpuDma_80126ED8(u8 dir, u32 addr, u32 size, u32 spuAddr);
s32 Snd_TickLock_80127004(s32 lock);
s16 Snd_QueueSpuWrite_801274E4(u32 src, u32 spu, u32 size);
s16 Snd_GetDmaBusy_801276D8(void);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
SndVoices D_8016E370_sndVoices;
SndCtl D_80170F00_sndCtl;
SndChannel *D_80170F4C_sndChannel;
u8 *D_80170F40_sndProgram;
SndTone *D_80170F44_sndTone;
extern SndSeq D_8016F3F8_sndSeqs[];
extern u8 *D_8016F3E0_sndVelocityTable;
u8 D_801358CC_panTable[][2] = {
    { 128, 0 }, { 128, 8 }, { 128, 16 }, { 128, 24 }, { 128, 32 }, { 128, 40 }, { 128, 48 }, { 128, 56 },
    { 128, 64 }, { 128, 72 }, { 128, 80 }, { 128, 88 }, { 128, 96 }, { 128, 104 }, { 128, 112 }, { 120, 120 },
    { 120, 120 }, { 112, 128 }, { 104, 128 }, { 96, 128 }, { 88, 128 }, { 80, 128 }, { 72, 128 }, { 64, 128 },
    { 56, 128 }, { 48, 128 }, { 40, 128 }, { 32, 128 }, { 24, 128 }, { 16, 128 }, { 8, 128 }, { 0, 128 },
};
u8 D_801354CC_sndPanCurve[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72,
    76, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72,
    76, 80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72,
    76, 80, 84, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72,
    76, 80, 84, 88, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68,
    72, 76, 80, 84, 88, 92, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64,
    68, 72, 76, 80, 84, 88, 92, 96, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60,
    64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 0, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52,
    56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 0, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44,
    48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 0, 0, 0, 0, 4, 8, 12, 16, 20, 24, 28, 32,
    36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 0, 0, 0, 4, 8, 12, 16, 20,
    24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 0, 0, 4,
    8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112,
    116, 120, 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100,
    104, 108, 112, 116, 120, 124, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84,
    88, 92, 96, 100, 104, 108, 112, 116, 120, 124, 127, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64,
    68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 120, 124, 127, 127, 12, 16, 20, 24, 28, 32, 36, 40,
    44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 120, 124, 127, 127, 127, 16,
    20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 120,
    124, 127, 127, 127, 127, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100,
    104, 108, 112, 116, 120, 124, 127, 127, 127, 127, 127, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76,
    80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 120, 124, 127, 127, 127, 127, 127, 127, 28, 32, 36, 40, 44, 48,
    52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 120, 124, 127, 127, 127, 127, 127,
    127, 127, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 120,
    124, 127, 127, 127, 127, 127, 127, 127, 127, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96,
    100, 104, 108, 112, 116, 120, 124, 127, 127, 127, 127, 127, 127, 127, 127, 127, 40, 44, 48, 52, 56, 60, 64, 68,
    72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 120, 124, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 120, 124, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112,
    116, 120, 124, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 52, 56, 60, 64, 68, 72, 76, 80, 84,
    88, 92, 96, 100, 104, 108, 112, 116, 120, 124, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 120, 124, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127, 127, 127, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 100, 104, 108, 112, 116, 120,
    124, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 64, 68, 72, 76, 80, 84, 88, 92,
    96, 100, 104, 108, 112, 116, 120, 124, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127,
    127, 127,
};
u16 D_8013500C_sndPitchTable[] = {
    0x78D, 0x793, 0x79B, 0x7A2, 0x7A9, 0x7B1, 0x7B7, 0x7BE, 0x7C5, 0x7CC, 0x7D4, 0x7DB, 0x7E2, 0x7EA, 0x7F1, 0x7F8,
    0x800, 0x807, 0x80E, 0x816, 0x81D, 0x825, 0x82C, 0x834, 0x83C, 0x843, 0x84B, 0x852, 0x85A, 0x862, 0x86A, 0x871,
    0x879, 0x881, 0x889, 0x891, 0x899, 0x8A1, 0x8A9, 0x8B1, 0x8B9, 0x8C1, 0x8C9, 0x8D1, 0x8D9, 0x8E2, 0x8EA, 0x8F2,
    0x8FA, 0x903, 0x90B, 0x913, 0x91C, 0x924, 0x92D, 0x935, 0x93E, 0x946, 0x94F, 0x957, 0x960, 0x969, 0x972, 0x97A,
    0x938, 0x98C, 0x995, 0x99E, 0x9A6, 0x9AF, 0x9B8, 0x9C1, 0x9CA, 0x9D3, 0x9DD, 0x9E6, 0x9EF, 0x9F8, 0xA01, 0xA0B,
    0xA14, 0xA1D, 0xA27, 0xA30, 0xA39, 0xA43, 0xA4C, 0xA56, 0xA5F, 0xA69, 0xA73, 0xA7C, 0xA86, 0xA90, 0xA9A, 0xAA3,
    0xAAD, 0xAB7, 0xAC1, 0xACB, 0xAD5, 0xADF, 0xAE9, 0xAF3, 0xAFD, 0xB08, 0xB12, 0xB1C, 0xB26, 0xB31, 0xB3B, 0xB45,
    0xB50, 0xB5A, 0xB65, 0xB6F, 0xB7A, 0xB85, 0xB8F, 0xB9A, 0xBA5, 0xBB0, 0xBBA, 0xBC5, 0xBD0, 0xBDB, 0xBE6, 0xBF1,
    0xBFC, 0xC07, 0xC12, 0xC1E, 0xC29, 0xC34, 0xC3F, 0xC4B, 0xC56, 0xC61, 0xC6D, 0xC78, 0xC84, 0xC90, 0xC9B, 0xCA7,
    0xCB3, 0xCBE, 0xCCA, 0xCD6, 0xCE2, 0xCEE, 0xCFA, 0xD06, 0xD12, 0xD1E, 0xD2A, 0xD36, 0xD43, 0xD4F, 0xD5B, 0xD68,
    0xD74, 0xD80, 0xD8D, 0xD99, 0xDA6, 0xDB3, 0xDBF, 0xDCC, 0xDD9, 0xDE6, 0xDF3, 0xE00, 0xD0C, 0xE1A, 0xE27, 0xE34,
    0xE41, 0xE4E, 0xE5B, 0xE69, 0xE76, 0xE83, 0xE91, 0xE9E, 0xEAC, 0xEB9, 0xEC7, 0xED5, 0xEE2, 0xEF0, 0xEFE, 0xF0C,
    0xF1A, 0xF28, 0xF36, 0xF44, 0xF52, 0xF60, 0xF6F, 0xF7D, 0xF8B, 0xF9A, 0xFA8, 0xFB6, 0xFC5, 0xFD4, 0xFE2, 0xFF1,
    0x1000, 0x100E, 0x101D, 0x102C, 0x103B, 0x104A, 0x1059, 0x1068, 0x1078, 0x1087, 0x1096, 0x10A5, 0x10B5, 0x10C4,
    0x10D4, 0x10E3, 0x10F3, 0x1103, 0x1113, 0x1122, 0x1132, 0x1142, 0x1152, 0x1162, 0x1172, 0x1182, 0x1193, 0x11A3,
    0x11B3, 0x11C4, 0x11D4, 0x11E5, 0x11F5, 0x1206, 0x1216, 0x1227, 0x1238, 0x1249, 0x125A, 0x126B, 0x127C, 0x128D,
    0x129E, 0x12AF, 0x12C1, 0x12D2, 0x12E3, 0x12F5, 0x1306, 0x1318, 0x132A, 0x133C, 0x134D, 0x135F, 0x1371, 0x1383,
    0x1395, 0x13A7, 0x13BA, 0x13CC, 0x13DE, 0x13F1, 0x1403, 0x1416, 0x1428, 0x143B, 0x144E, 0x1460, 0x1473, 0x1486,
    0x1499, 0x14AC, 0x14BF, 0x14D3, 0x14E6, 0x14F9, 0x150D, 0x1520, 0x1534, 0x1547, 0x155B, 0x156F, 0x1583, 0x1597,
    0x15AB, 0x15BF, 0x15D3, 0x15E7, 0x15FB, 0x1610, 0x1624, 0x1638, 0x164D, 0x1662, 0x1676, 0x168B, 0x16A0, 0x16B5,
    0x16CA, 0x16DF, 0x16F4, 0x170A, 0x171F, 0x1734, 0x174A, 0x175F, 0x1775, 0x178B, 0x17A1, 0x17B6, 0x17CC, 0x17E2,
    0x17F9, 0x180F, 0x1825, 0x183B, 0x1852, 0x1868, 0x187F, 0x1896, 0x18AC, 0x18C3, 0x18DA, 0x18F1, 0x1908, 0x191F,
    0x1937, 0x194E, 0x1965, 0x197D, 0x1995, 0x19AC, 0x19C4, 0x19DC, 0x19F4, 0x1A0C, 0x1A24, 0x1A3C, 0x1A55, 0x1A6D,
    0x1A85, 0x1A9E, 0x1AB7, 0x1ACF, 0x1AE8, 0x1B01, 0x1B1A, 0x1B33, 0x1B4C, 0x1B66, 0x1B7F, 0x1B98, 0x1BB2, 0x1BCC,
    0x1BE5, 0x1BFF, 0x1C19, 0x1C33, 0x1C4D, 0x1C67, 0x1C82, 0x1C9C, 0x1CB7, 0x1CD1, 0x1CEC, 0x1D07, 0x1D22, 0x1D3D,
    0x1D58, 0x1D73, 0x1D8E, 0x1DA9, 0x1DC5, 0x1DE0, 0x1DFC, 0x1E18, 0x1E34, 0x1E50, 0x1E6C, 0x1E88, 0x1EA4, 0x1EC1,
    0x1EDD, 0x1EFA, 0x1F16, 0x1F33, 0x1F50, 0x1F6D, 0x1F8A, 0x1FA7, 0x1FC5, 0x1FE2, 0x2000, 0x201D, 0x203B, 0x2059,
    0x2077, 0x2095, 0x20B3, 0x20D1, 0x20F0, 0x210E, 0x212D, 0x214B, 0x216A, 0x2189, 0x21A8, 0x21C7, 0x21E7, 0x2206,
    0x2226, 0x2245, 0x2265, 0x2285, 0x22A5, 0x22C5, 0x22E5, 0x2305, 0x2326, 0x2346, 0x2367, 0x2388, 0x23A9, 0x23CA,
    0x23EB, 0x240C, 0x242D, 0x244F, 0x2470, 0x2492, 0x24B4, 0x24D6, 0x24F8, 0x251A, 0x253D, 0x255F, 0x2583, 0x25A5,
    0x25C7, 0x25EA, 0x260E, 0x2631, 0x2654, 0x2678, 0x269B, 0x26BF, 0x26E3, 0x2707, 0x272B, 0x274F, 0x2774, 0x2798,
    0x27BD, 0x27E2, 0x2807, 0x282C, 0x2851, 0x2876, 0x289C, 0x28C1, 0x28E7, 0x290D, 0x2933, 0x2959, 0x297F, 0x29A6,
    0x29CC, 0x29F3, 0x2A1A, 0x2A41, 0x2A68, 0x2A8F, 0x2AB7, 0x2ADE, 0x2B06, 0x2B2E, 0x2B56, 0x2B7E, 0x2BA6, 0x2BCE,
    0x2BF7, 0x2C20, 0x2C49, 0x2C72, 0x2C9B, 0x2CC4, 0x2CED, 0x2D17, 0x2D41, 0x2D6B, 0x2D95, 0x2DBF, 0x2DE9, 0x2E14,
    0x2E3E, 0x2E69, 0x2E94, 0x2EBF, 0x2EEB, 0x2F16, 0x2F42, 0x2F6D, 0x2F99, 0x2FC5, 0x2FF2, 0x301E, 0x304B, 0x3077,
    0x30A4, 0x30D1, 0x30FE, 0x312C, 0x3159, 0x3187, 0x31B5, 0x31E3, 0x3211, 0x323F, 0x326E, 0x329D, 0x32CC, 0x32FB,
    0x332A, 0x3359, 0x3389, 0x33B8, 0x33E8, 0x3418, 0x3449, 0x3479, 0x34AA, 0x34DA, 0x350B, 0x353C, 0x356E, 0x359F,
    0x35D1, 0x3603, 0x3635, 0x3667, 0x3699, 0x36CC, 0x36FF, 0x3731, 0x3765, 0x3798, 0x37CB, 0x37FF, 0x3833, 0x3867,
    0x389B, 0x38CF, 0x3904, 0x3939, 0x396E, 0x39A3, 0x39D8, 0x3A0E, 0x3A44, 0x3A7A, 0x3AB0, 0x3AE6, 0x3B1D, 0x3B53,
    0x3B8A, 0x3BC1, 0x3BF9, 0x3C30, 0x3C68, 0x3CA0, 0x3CD8, 0x3D10, 0x3D49, 0x3D82, 0x3DBB, 0x3DF4, 0x3E2D, 0x3E67,
    0x3EA1, 0x3EDB, 0x3F15, 0x3F4F, 0x3F8A, 0x3FC5, 0x4000, 0x403B, 0x4076, 0x40B2, 0x40EE, 0x412A, 0x4166, 0x41A3,
    0x41E0, 0x421D, 0x425A, 0x4297, 0x42D5, 0x4313, 0x4351, 0x438F,
};
SndBanks D_8016ED00_sndBanks;
extern u8 *D_8016F3D4_sndSeqData;
extern SpuRegs *D_8016F3F4_spuRegs;
u8 *D_80170F48_sndCurData;
extern SndBankHdr *D_8016F3F0_sndBankHeader;
extern u16 *D_8016F3EC_sndSEMap;
extern u16 *D_8016F3D8_sndProgramTable;
extern s16 D_80170F1C_sndDmaBusy;
extern void (*D_80170EF8_sndDmaCallback)(void);
// 16 bytes of 0x07; Snd_Init uploads it to SPU address 0x1010
Bytes16 D_80100C54_spuDummyBlock = { { 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7 } };
extern u32 *D_8016F3C0_spuDmaMadr;
extern u32 *D_8016F3C4_spuDmaBcr;
extern u32 *D_8016F3C8_spuDmaChcr;
extern volatile u32 *D_8016F3CC_dmaDpcr;
extern u32 *D_8016F3D0_spuDelayReg;
SndDmaQueue D_8016F300_sndDmaQueue;
extern SndBankHdr *D_80170F08_sndBank[];
extern u16 *D_8016F3E4_sndVibWaveIndex;
extern u8 *D_8016F3E8_sndVibWaveData;
extern u8 *D_8016F3DC_sndProgramTableCopy[];
extern u16 D_80170F32_sndMono;
extern u16 D_80170F30_sndReverbType;
u16 D_8013590C_sndReverbTable[] = {
    0xFB28, 125, 91, 0x6D80, 0x54B8, 0xBED0, 0, 0, 0xBA80, 0x5800, 0x5300, 0x4D6, 0x333, 0x3F0, 0x227, 0x374,
    0x1EF, 0x334, 0x1B5, 0, 0, 0, 0, 0, 0, 0, 0, 0x1B4, 0x136, 184, 92, 0x8000, 0x8000, 0xFC18, 51, 37, 0x70F0,
    0x4FA8, 0xBCE0, 0x4410, 0xC0F0, 0x9C00, 0x5280, 0x4EC0, 0x3E4, 0x31B, 0x3A4, 0x2AF, 0x372, 0x266, 0x31C, 0x25D,
    0x25C, 0x18E, 0x22F, 0x135, 0x1D2, 183, 0x18F, 181, 180, 128, 76, 38, 0x8000, 0x8000, 0xF6F8, 177, 127, 0x70F0,
    0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xB4C0, 0x5280, 0x4EC0, 0x904, 0x76B, 0x824, 0x65F, 0x7A2, 0x616, 0x76C, 0x5ED,
    0x5EC, 0x42E, 0x50F, 0x305, 0x462, 0x2B7, 0x42F, 0x265, 0x264, 0x1B2, 0x100, 128, 0x8000, 0x8000, 0xF204, 227,
    169, 0x6F60, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xA680, 0x5680, 0x52C0, 0xDFB, 0xB58, 0xD09, 0xA3C, 0xBD9, 0x973,
    0xB59, 0x8DA, 0x8D9, 0x5E9, 0x7EC, 0x4B0, 0x6EF, 0x3D2, 0x5EA, 0x31D, 0x31C, 0x238, 0x154, 170, 0x8000, 0x8000,
    0xEA44, 0x1A5, 0x139, 0x6000, 0x5000, 0x4C00, 0xB800, 0xBC00, 0xC000, 0x6000, 0x5C00, 0x15BA, 0x11BB, 0x14C2,
    0x10BD, 0x11BC, 0xDC1, 0x11C0, 0xDC3, 0xDC0, 0x9C1, 0xBC4, 0x7C1, 0xA00, 0x6CD, 0x9C2, 0x5C1, 0x5C0, 0x41A,
    0x274, 0x13A, 0x8000, 0x8000, 0xE128, 0x33D, 0x231, 0x7E00, 0x5000, 0xB400, 0xB000, 0x4C00, 0xB000, 0x6000,
    0x5400, 0x1ED6, 0x1A31, 0x1D14, 0x183B, 0x1BC2, 0x16B2, 0x1A32, 0x15EF, 0x15EE, 0x1055, 0x1334, 0xF2D, 0x11F6,
    0xC5D, 0x1056, 0xAE1, 0xAE0, 0x7A2, 0x464, 0x232, 0x8000, 0x8000, 0xE000, 1, 1, 0x7FFF, 0x7FFF, 0, 0, 0,
    0x8100, 0, 0, 0x1FFF, 0xFFF, 0x1005, 5, 0, 0, 0x1005, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0x1004, 0x1002, 4, 2, 0x8000,
    0x8000, 0xE000, 1, 1, 0x7FFF, 0x7FFF, 0, 0, 0, 0, 0, 0, 0x1FFF, 0xFFF, 0x1005, 5, 0, 0, 0x1005, 5, 0, 0, 0, 0,
    0, 0, 0, 0, 0x1004, 0x1002, 4, 2, 0x8000, 0x8000, 0xFC8C, 23, 19, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0,
    0x8500, 0x5F80, 0x54C0, 0x371, 0x2AF, 0x2E5, 0x1DF, 0x2B0, 0x1D7, 0x358, 0x26A, 0x1D6, 0x11E, 0x12D, 177,
    0x11F, 89, 0x1A0, 227, 88, 64, 40, 20, 0x8000, 0x8000,
};
u8 D_80135B5E_sndMasterFadeCount = 0;
// Ends here: the two words after it (0x000C7350, 0x00450000) are not part of it; no name, pointer or relocation in any image reaches them.
s32 D_80135B60_sndTickLock = 0;

static inline void setvol(s16 val, s16 ch) {
    SpuVoiceRegs *o = &D_8016F3F4_spuRegs->voice[ch];
    o->pitch = val;
}

// ---- The tick and note-on events -----------------------------------------

void Snd_Tick_80121778(void) {
    SndSeq *p;
    SndCtl *c;

    p = D_8016F3F8_sndSeqs;
    c = &D_80170F00_sndCtl;
    Snd_TickLock_80127004(1);
    Snd_FreeVoices_8012612C();

    for (c->curSeq = 0; c->curSeq < 0x18; c->curSeq++, p++) {
        if (p->playing == 1 || p->sePlaying == 1) {
            Snd_SelectSlot_801234BC(c->curSeq);

            while (p->wait == 0) {
                Snd_ReadEvent_8012605C(c->curSeq);

                if (Snd_LookupProgram_80123564(c->curSeq) == 0) {
                    p->pos += 3;
                    c->eventOk = 0;
                } else {
                    c->eventOk = 1;

                    switch (p->status & 0xF0) {
                    case 0xF0:
                        switch (p->data1) {
                        case 0x2F:
                            Snd_EvEndOfTrack_80124760(c->curSeq);
                            // goto out leaves the event loop from inside the switch; a stop flag in the loop test changes the code; needed for the byte match
                            goto out;
                        case 0x51:
                            Snd_EvTempo_80124838(c->curSeq);
                            break;
                        }
                        break;
                    case 0xC0:
                        Snd_EvProgramChange_80124884(c->curSeq);
                        break;
                    case 0xB0:
                        switch (p->data1) {
                        case 1:
                            Snd_CtlModulation_801248FC(c->curSeq);
                            break;
                        case 2:
                            Snd_CtlVibratoRate_80124ADC(c->curSeq);
                            break;
                        case 6:
                            Snd_CtlDataEntry_80125798(c->curSeq);
                            break;
                        case 7:
                            Snd_CtlVolume_80124EC8(c->curSeq);
                            break;
                        case 10:
                            if (c->mono != 0) {
                                if (p->playing != 0) {
                                    D_80170F4C_sndChannel->pan = D_8016F3D4_sndSeqData[p->pos + 2];
                                    p->pos += 3;
                                } else {
                                    p->pos += 6;
                                }
                            } else {
                                Snd_CtlPan_80125214(c->curSeq);
                            }
                            break;
                        case 64:
                            Snd_CtlDamper_80125544(c->curSeq);
                            break;
                        case 65:
                            Snd_CtlPortamento_80124D14(c->curSeq);
                            break;
                        case 96:
                            Snd_CtlSELoop_801256B8(c->curSeq);
                            Snd_ReadDeltaTime_80125E54(c->curSeq);
                            goto out;
                        case 98:
                            Snd_CtlNrpnLsb_80125B4C(c->curSeq);
                            break;
                        case 99:
                            Snd_CtlNrpnMsb_80125BD0(c->curSeq);
                            break;
                        }
                        break;
                    case 0xE0:
                        Snd_EvPitchBend_80125CE8(c->curSeq);
                        break;
                    case 0x80:
                        Snd_EvNoteOff_80123F90(c->curSeq);
                        break;
                    case 0xA0:
                        Snd_EvSENoteOn_80121CE4(c->curSeq);
                        break;
                    case 0x90:
                        Snd_EvNoteOn_80122464(c->curSeq);
                        break;
                    }
                }

                Snd_ReadDeltaTime_80125E54(c->curSeq);
            }

        out:
            if (c->eventOk != 0) {
                c->keyOnLo |= p->keyOnLo;
                c->keyOnHi |= p->keyOnHi;
                c->keyOffLo |= p->keyOffLo;
                c->keyOffHi |= p->keyOffHi;
                p->keyOnHi = 0;
                p->keyOnLo = 0;
                p->keyOffHi = 0;
                p->keyOffLo = 0;
                c->eventOk = 0;
            }

            if ((p->tempo != 0 || p->sePlaying == 1) && p->wait != 0) {
                p->wait--;
            }

            if (p->loopJump != 0) {
                p->status = p->loopStatus;
                p->runStatus = p->loopStatus;
                p->pos = p->loopPos;
                p->loopJump = 0;

                if (p->seLoop != 0) {
                    p->sePlaying = 1;
                    p->seLoop = 0;
                } else {
                    p->playing = 1;
                    p->wait = 0;
                }
            }
        }

        Snd_StepFades_80126808(c->curSeq);
    }

    D_8016F3F4_spuRegs->noiseOnLo = c->noiseOnLo;
    D_8016F3F4_spuRegs->noiseOnHi = c->noiseOnHi;
    D_8016F3F4_spuRegs->reverbOnLo = c->reverbOnLo;
    D_8016F3F4_spuRegs->reverbOnHi = c->reverbOnHi;

    if (c->keyOffLo + c->keyOffHi != 0) {
        D_8016F3F4_spuRegs->keyOffLo = c->keyOffLo;
        D_8016F3F4_spuRegs->keyOffHi = c->keyOffHi;
        Snd_SpinDelay_80123490(2);
    }

    if (c->keyOnLo + c->keyOnHi != 0) {
        D_8016F3F4_spuRegs->keyOnLo = c->keyOnLo;
        D_8016F3F4_spuRegs->keyOnHi = c->keyOnHi;
    }

    c->keyOnHi = 0;
    c->keyOnLo = 0;
    c->keyOffHi = 0;
    c->keyOffLo = 0;
    Snd_UpdateVoices_80122B34();
    Snd_StepMasterFade_80126B28();
    Snd_TickLock_80127004(0);
}

void Snd_EvSENoteOn_80121CE4(u8 seq) {
    SndSeq *c;
    SndCtl *g;
    SndVoice *v;
    SpuVoiceRegs *o;
    s32 d;
    s16 n;
    s16 id;
    s16 l;
    s16 r;
    u16 a;
    u16 b;
    s32 t;
    s32 k;
    SndTone *p;
    SndChannel *q;

    c = D_8016F3F8_sndSeqs;
    c += seq;
    g = &D_80170F00_sndCtl;

    if (c->data2 == 0) {
        Snd_SENoteOff_80123DD8(seq);
        return;
    }

    n = c->data1 - D_80170F40_sndProgram[6];
    d = n;
    if (d < 0) {
        return;
    }

    D_80170F44_sndTone += d;
    D_80170F4C_sndChannel->bend = 0x40;
    id = Snd_AllocSEVoice_80123964(D_80170F44_sndTone->keyLo, D_80170F44_sndTone->keyHi);
    if (id == 0xFF) {
        c->pos += 4;
        g->eventOk = 0;
        return;
    }

    if (D_80170F44_sndTone->flags & SNDTONE_SUSTAIN) {
        D_8016E370_sndVoices.v[id].released = 0;
        D_8016E370_sndVoices.v[id].sustain = 1;
    } else {
        D_8016E370_sndVoices.v[id].released = 1;
        D_8016E370_sndVoices.v[id].sustain = 0;
    }

    {
        SndVoice *vb = D_8016E370_sndVoices.v;
        v = &vb[id];
    }

    v->active = 1;
    v->note = c->data1;
    v->midiCh = c->status & 0xF;
    v->seq = seq;
    v->age = g->voices;
    v->tone = n;
    v->vibPhase = 0;
    v->damperHeld = 0;
    v->isSE = 1;
    v->noteKind = 4;
    v->sePriority = D_80170F44_sndTone->keyHi;
    v->seGroup = D_80170F44_sndTone->keyLo;
    v->bank = c->bank;
    v->seProg = c->seProg;
    v->seKey = c->seKey;
    v->volChan = D_80170F4C_sndChannel->outVol;
    v->volProg = D_80170F40_sndProgram[1];
    v->volVel = D_8016F3E0_sndVelocityTable[c->data2 + 2];
    v->volTone = D_80170F44_sndTone->volume;
    v->panL = D_801358CC_panTable[Snd_CalcPan_80124438(4, 0) >> 2][0];
    v->panR = D_801358CC_panTable[Snd_CalcPan_80124438(4, 0) >> 2][1];
    q = D_80170F4C_sndChannel;
    p = D_80170F44_sndTone;
    v->chanVolume = q->volume;
    v->fine = p->fine;
    v->bend = q->bend;
    v->bendRange = p->bendRange;
    v->vibRate = q->vibRate;
    v->tag = c->data3;
    v->root = p->root;
    v->portaOn = 0;
    v->volMode = D_80170F44_sndTone->volMode;
    v->pan = D_80170F44_sndTone->pan;
    v->pitchNote = 0x78;
    v->portaLeft = 0;
    g->voices += g->voices < 0x18;

    if (D_80170F44_sndTone->flags & SNDTONE_VIBRATO) {
        if (D_80170F44_sndTone->flags & SNDTONE_PROG_VIB_WAVE) {
            v->vibWave = D_80170F40_sndProgram[5];
        } else {
            v->vibWave = D_80170F44_sndTone->vibWave;
        }

        D_8016E370_sndVoices.v[id].vibOn = 1;
        D_8016E370_sndVoices.v[id].vibDepth = 0x7F;
    } else {
        v->vibOn = 0;
    }

    a = Snd_CalcNoteVolume_80124368(seq, Snd_CalcPan_80124438(4, 0), 0);
    b = Snd_CalcNoteVolume_80124368(seq, Snd_CalcPan_80124438(4, 0), 1);

    if (D_80170F44_sndTone->flags & SNDTONE_PROG_BEND_RANGE) {
        t = D_80170F40_sndProgram[4];
    } else {
        t = D_80170F44_sndTone->bendRange;
    }

    if (c->seScaled) {
        s16 ch = id;
        s32 m = Snd_CalcPitch_80124248(D_80170F44_sndTone->root, c->data1, D_80170F44_sndTone->fine, D_80170F4C_sndChannel->bend, t) * c->pitchScale;
        SpuVoiceRegs *o2 = &D_8016F3F4_spuRegs->voice[ch];

        o2->pitch = m >> 12;
        l = Snd_ApplyVolScale_80126E88(a, c->volScaleL);
        r = Snd_ApplyVolScale_80126E88(b, c->volScaleR);
        D_8016E370_sndVoices.v[id].useScale = 1;
    } else {
        setvol(Snd_CalcPitch_80124248(D_80170F44_sndTone->root, c->data1, D_80170F44_sndTone->fine, D_80170F4C_sndChannel->bend, t), id);
        l = Snd_ApplyVolScale_80126E88(a, 0x1000);
        r = Snd_ApplyVolScale_80126E88(b, 0x1000);
        D_8016E370_sndVoices.v[id].useScale = 0;
    }

    if (g->mono) {
        l = r = Snd_MaxVolume_80126E00(l, r);
    }

    o = &D_8016F3F4_spuRegs->voice[id];
    k = id;
    o->volL = l;
    o->volR = r;
    o->addr = D_80170F44_sndTone->addr + D_8016ED00_sndBanks.b[c->bank].spuAddr;
    o->adsr1 = D_80170F44_sndTone->adsr1;
    o->adsr2 = D_80170F44_sndTone->adsr2;
    Snd_SetKeyOnBit_801240E8(seq, id);

    if (c->seReverb) {
        if (k < 0x10) {
            g->reverbOnLo |= 1 << k;
        } else {
            g->reverbOnHi |= 1 << (k - 0x10);
        }
    } else if (D_80170F44_sndTone->flags & SNDTONE_REVERB) {
        if (k < 0x10) {
            g->reverbOnLo |= 1 << k;
        } else {
            g->reverbOnHi |= 1 << (k - 0x10);
        }
    } else {
        if (k < 0x10) {
            g->reverbOnLo &= ~(1 << k);
        } else {
            g->reverbOnHi &= ~(1 << (k - 0x10));
        }
    }

    if (D_80170F44_sndTone->flags & SNDTONE_NOISE) {
        Snd_SetNoiseBit_80124144(seq, id);
        D_8016F3F4_spuRegs->ctrl = (D_8016F3F4_spuRegs->ctrl & 0xC0FF) | (D_80170F44_sndTone->root << 8);
    } else {
        if (id < 0x10) {
            g->noiseOnLo &= ~(1 << id);
        } else {
            g->noiseOnHi &= ~(1 << (id - 0x10));
        }
    }

    D_80170F44_sndTone -= n;
    c->pos += 4;
}

void Snd_EvNoteOn_80122464(u8 seq) {
    SndSeq *c;
    SndCtl *g;
    SndVoice *v;
    SpuVoiceRegs *o;
    s16 i;
    s16 id;
    s16 l;
    s16 r;
    s32 t;
    s32 k;
    u8 m;
    SndTone *p;
    SndChannel *q;

    c = D_8016F3F8_sndSeqs;
    c += seq;
    g = &D_80170F00_sndCtl;

    if (c->data2 == 0) {
        Snd_EvNoteOff_80123F90(seq);
        return;
    }

    if (D_80170F4C_sndChannel->volume != 0) {
        m = D_80170F40_sndProgram[0];
        if (m == 0xFF) {
            c->toneLo = c->toneHi = c->data1 - D_80170F40_sndProgram[6];
        } else {
            if (m & 0x80) {
                c->toneHi = m + 0x80;
                g->singleTone = 0;
            } else {
                c->toneHi = m;
                g->singleTone = 1;
            }

            c->toneLo = 0;
        }

        for (i = c->toneLo; i < c->toneHi + 1; i++) {
            if ((u8)Snd_ToneKeyInRange_801241E8(D_80170F40_sndProgram[0], i, c->data1) == 0) {
                continue;
            }

            id = Snd_AllocVoice_80123780();
            if (id == 0xFF) {
                break;
            }

            D_80170F44_sndTone += i;
            if (D_80170F44_sndTone->flags & SNDTONE_SUSTAIN) {
                D_8016E370_sndVoices.v[id].released = 0;
                D_8016E370_sndVoices.v[id].sustain = 1;
            } else {
                D_8016E370_sndVoices.v[id].released = 1;
                D_8016E370_sndVoices.v[id].sustain = 0;
            }

            v = &D_8016E370_sndVoices.v[id];
            v->active = 1;
            v->note = c->data1;
            v->midiCh = c->status & 0xF;
            v->seq = seq;
            v->age = g->voices;
            v->tone = i;
            v->vibPhase = 0;
            v->isSE = 0;
            v->noteKind = 0;
            v->sePriority = 0;
            v->seGroup = 0;
            v->bank = c->bank;
            v->volChan = D_80170F4C_sndChannel->outVol;
            v->volProg = D_80170F40_sndProgram[1];
            v->volVel = D_8016F3E0_sndVelocityTable[c->data2 + 2];
            v->volTone = D_80170F44_sndTone->volume;
            v->panL = D_801358CC_panTable[Snd_CalcPan_80124438(0, 0) >> 2][0];
            v->panR = D_801358CC_panTable[Snd_CalcPan_80124438(0, 0) >> 2][1];
            q = D_80170F4C_sndChannel;
            p = D_80170F44_sndTone;
            v->chanVolume = q->volume;
            v->fine = p->fine;
            v->bend = q->bend;
            v->bendRange = p->bendRange;
            v->vibRate = q->vibRate;
            v->tag = c->data3;
            v->root = p->root;
            v->useScale = 0;
            v->portaOn = 0;
            v->volMode = p->volMode;
            v->pan = q->pan;
            v->pitchNote = 0x78;

            if (q->damper == 0x7F) {
                v->damperHeld = 1;
            }

            if ((D_80170F44_sndTone->flags & SNDTONE_VIBRATO) && D_80170F4C_sndChannel->modulation) {
                if (D_80170F44_sndTone->flags & SNDTONE_PROG_VIB_WAVE) {
                    v->vibWave = D_80170F40_sndProgram[5];
                } else {
                    v->vibWave = D_80170F44_sndTone->vibWave;
                }

                D_8016E370_sndVoices.v[id].vibOn = 1;
                D_8016E370_sndVoices.v[id].vibDepth = D_80170F4C_sndChannel->modulation;
            } else {
                D_8016E370_sndVoices.v[id].vibOn = 0;
                D_8016E370_sndVoices.v[id].vibDepth = 0;
            }

            if (D_80170F44_sndTone->flags & SNDTONE_PROG_BEND_RANGE) {
                t = D_80170F40_sndProgram[4];
            } else {
                t = D_80170F44_sndTone->bendRange;
            }

            setvol(Snd_CalcPitch_80124248(D_80170F44_sndTone->root, c->data1, D_80170F44_sndTone->fine, D_80170F4C_sndChannel->bend, t), id);
            l = Snd_CalcNoteVolume_80124368(seq, Snd_CalcPan_80124438(0, 0), 0);
            r = Snd_CalcNoteVolume_80124368(seq, Snd_CalcPan_80124438(0, 0), 1);

            if (g->mono) {
                l = r = Snd_MaxVolume_80126E00(l, r);
            }

            k = id;
            o = &D_8016F3F4_spuRegs->voice[k];
            o->volL = l;
            o->volR = r;
            o->addr = D_80170F44_sndTone->addr + D_8016ED00_sndBanks.b[c->bank].spuAddr;
            o->adsr1 = D_80170F44_sndTone->adsr1;
            o->adsr2 = D_80170F44_sndTone->adsr2;
            Snd_SetKeyOnBit_801240E8(seq, id);

            if (D_80170F44_sndTone->flags & SNDTONE_REVERB) {
                if (k < 0x10) {
                    g->reverbOnLo |= 1 << k;
                } else {
                    g->reverbOnHi |= 1 << (k - 0x10);
                }
            } else {
                if (k < 0x10) {
                    g->reverbOnLo &= ~(1 << k);
                } else {
                    g->reverbOnHi &= ~(1 << (k - 0x10));
                }
            }

            if (id < 0x10) {
                g->noiseOnLo &= ~(1 << id);
            } else {
                g->noiseOnHi &= ~(1 << (id - 0x10));
            }

            g->voices += g->voices < 0x18;
            D_80170F44_sndTone -= i;

            if (g->singleTone) {
                g->singleTone = 0;
                break;
            }
        }
    }

    c->pos += 3;
}

void Snd_UpdateVoices_80122B34(void) {
    SndSeq *p;
    SndCtl *c;
    u8 h;
    SpuVoiceRegs *tp;
    SpuVoiceRegs *tq;
    s16 res;
    s16 i;
    u8 note;
    s8 fine;
    u8 root;
    u8 bend;
    u8 bendRange;
    u8 t;
    s32 q;
    s32 w;
    s32 fa;
    s32 fb;
    s16 scale;
    s16 l;
    s16 r;

    p = D_8016F3F8_sndSeqs;
    c = &D_80170F00_sndCtl;

    for (i = 0; i < 0x18; i++) {
        if (D_8016E370_sndVoices.v[i].active != 1) {
            continue;
        }

        p += D_8016E370_sndVoices.v[i].seq;
        if (D_8016E370_sndVoices.v[i].vibOn == 1 || D_8016E370_sndVoices.v[i].portaOn == 1 || p->pitchScaleOn == 1) {
            fine = D_8016E370_sndVoices.v[i].fine;
            note = D_8016E370_sndVoices.v[i].note;
            root = D_8016E370_sndVoices.v[i].root;
            bend = D_8016E370_sndVoices.v[i].bend;
            bendRange = D_8016E370_sndVoices.v[i].bendRange;

            if (D_8016E370_sndVoices.v[i].vibOn == 1 || D_8016E370_sndVoices.v[i].portaOn == 1) {
                if (root <= note) {
                    root = 0x78 - (note - root);
                } else {
                    root = root - note + 0x78;
                }

                if (D_8016E370_sndVoices.v[i].vibOn != 0) {
                    if (c->rate == 0x3C) {
                        if (D_8016E370_sndVoices.v[i].vibRate & 0xF000) {
                            h = (D_8016E370_sndVoices.v[i].vibRate >> 12) - 1; D_8016E370_sndVoices.v[i].vibRate = (D_8016E370_sndVoices.v[i].vibRate & 0xFFF) | (h << 12);
                            D_8016E370_sndVoices.v[i].vibPhase += D_8016E370_sndVoices.v[i].vibRate & 0xFFF;
                        } else {
                            D_8016E370_sndVoices.v[i].vibRate |= 0x6000;
                        }
                    } else {
                        D_8016E370_sndVoices.v[i].vibPhase += D_8016E370_sndVoices.v[i].vibRate & 0xFFF;
                    }

                    if (D_8016E370_sndVoices.v[i].vibPhase >= 0xF0) {
                        D_8016E370_sndVoices.v[i].vibPhase = (D_8016E370_sndVoices.v[i].vibRate & 0xFFF) >> 1;
                    }

                    note = D_8016E370_sndVoices.v[i].pitchNote;
                    t = D_8016F3E8_sndVibWaveData[D_8016F3E4_sndVibWaveIndex[D_8016E370_sndVoices.v[i].vibWave + 1] + (D_8016E370_sndVoices.v[i].vibPhase >> 2)];

                    if (D_8016E370_sndVoices.v[i].noteKind == 0) {
                        if (D_8016E370_sndVoices.v[i].bend >= 0x40) {
                            q = (D_8016E370_sndVoices.v[i].bend - 0x40) * D_8016E370_sndVoices.v[i].bendRange / 64; note += q; fa = (D_8016E370_sndVoices.v[i].bend - 0x40) * D_8016E370_sndVoices.v[i].bendRange / 4; fb = q << 4;
                        } else {
w = (0x40 - D_8016E370_sndVoices.v[i].bend) * D_8016E370_sndVoices.v[i].bendRange / 64; note -= w; fb = (0x40 - D_8016E370_sndVoices.v[i].bend) * D_8016E370_sndVoices.v[i].bendRange / 4; fa = w << 4;
                        }
fine += fa - fb;
                        bendRange = 1;
                    }

                    bend = (t * D_8016E370_sndVoices.v[i].vibDepth) / 255 - (((D_8016E370_sndVoices.v[i].vibDepth + 1) >> 1) - 0x40);
                }

                if (D_8016E370_sndVoices.v[i].portaOn != 0 && D_8016E370_sndVoices.v[i].portaLeft != 0) {
                    D_8016E370_sndVoices.v[i].portaLeft--;

                    if (D_8016E370_sndVoices.v[i].portaAmount & 0x80) {
note = D_8016E370_sndVoices.v[i].pitchNote - ((D_8016E370_sndVoices.v[i].portaLen - D_8016E370_sndVoices.v[i].portaLeft) * (0x100 - D_8016E370_sndVoices.v[i].portaAmount) / 10) / D_8016E370_sndVoices.v[i].portaLen; fine -= ((D_8016E370_sndVoices.v[i].portaLen - D_8016E370_sndVoices.v[i].portaLeft) * (u8)-D_8016E370_sndVoices.v[i].portaAmount * 192) / (D_8016E370_sndVoices.v[i].portaLen * 120) % 16;
                    } else {
note = D_8016E370_sndVoices.v[i].pitchNote + ((D_8016E370_sndVoices.v[i].portaLen - D_8016E370_sndVoices.v[i].portaLeft) * D_8016E370_sndVoices.v[i].portaAmount / 10) / D_8016E370_sndVoices.v[i].portaLen; fine += ((D_8016E370_sndVoices.v[i].portaLen - D_8016E370_sndVoices.v[i].portaLeft) * D_8016E370_sndVoices.v[i].portaAmount * 192) / (D_8016E370_sndVoices.v[i].portaLen * 120) % 16;
                    }

                    if (note < 0xD) {
                        note = 0xC;
                    }

                    if (note > 0xF2) {
                        note = 0xF3;
                    }

                    p->portaNote = note;

                    if (D_8016E370_sndVoices.v[i].portaLeft == 0) {
                        D_8016E370_sndVoices.v[i].pitchNote = note;
                        D_8016E370_sndVoices.v[i].portaOn = 0;
                    }
                }
            }

            if (D_8016E370_sndVoices.v[i].useScale == 1 || p->pitchScaleOn == 1) {
                scale = p->pitchScale;
            } else {
                scale = 0x1000;
            }

            res = (Snd_CalcPitch_80124248(root, note, fine, bend, bendRange) * scale) >> 12;
            tp = D_8016F3F4_spuRegs->voice + i;
            tp->pitch = res;
        }

        if (D_8016E370_sndVoices.v[i].volSlideOn == 1 || D_8016E370_sndVoices.v[i].panSlideOn == 1 || p->volScaleOn == 1) {
            if (D_8016E370_sndVoices.v[i].volSlideOn != 0) {
                if (D_8016E370_sndVoices.v[i].volSlideTarget == D_8016E370_sndVoices.v[i].volSlideFrom) {
                    D_8016E370_sndVoices.v[i].volSlideOn = 0;
                } else if (D_8016E370_sndVoices.v[i].volSlideRemain != 0) {
                    D_8016E370_sndVoices.v[i].volVel = Snd_LerpU8_801267AC(D_8016E370_sndVoices.v[i].volSlideTarget, D_8016E370_sndVoices.v[i].volSlideFrom, D_8016E370_sndVoices.v[i].volSlideLen, D_8016E370_sndVoices.v[i].volSlideRemain);
                    D_8016E370_sndVoices.v[i].volSlideRemain--;
                } else {
                    D_8016E370_sndVoices.v[i].volVel = D_8016E370_sndVoices.v[i].volSlideTarget;
                    D_8016E370_sndVoices.v[i].volSlideOn = 0;
                }
            }

            if (D_8016E370_sndVoices.v[i].panSlideOn != 0) {
                if (D_8016E370_sndVoices.v[i].panSlideTarget == D_8016E370_sndVoices.v[i].panSlideFrom) {
                    D_8016E370_sndVoices.v[i].panSlideOn = 0;
                } else {
                    if (D_8016E370_sndVoices.v[i].panSlideLeft != 0) {
                        D_8016E370_sndVoices.v[i].pan = Snd_LerpU8_801267AC(D_8016E370_sndVoices.v[i].panSlideTarget, D_8016E370_sndVoices.v[i].panSlideFrom, D_8016E370_sndVoices.v[i].panSlideLen, D_8016E370_sndVoices.v[i].panSlideLeft);
                        D_8016E370_sndVoices.v[i].panSlideLeft--;
                    } else {
                        D_8016E370_sndVoices.v[i].pan = D_8016E370_sndVoices.v[i].panSlideTarget;
                        D_8016E370_sndVoices.v[i].panSlideOn = 0;
                    }

                    D_8016E370_sndVoices.v[i].panL = D_801358CC_panTable[D_8016E370_sndVoices.v[i].pan >> 2][0];
                    D_8016E370_sndVoices.v[i].panR = D_801358CC_panTable[D_8016E370_sndVoices.v[i].pan >> 2][1];
                }
            }

            l = Snd_VoiceSpuVolume_80126704(i, 0);
            r = Snd_VoiceSpuVolume_80126704(i, 1);

            if (D_8016E370_sndVoices.v[i].useScale == 1 || p->volScaleOn == 1) {
                l = Snd_ApplyVolScale_80126E88(l, p->volScaleL);
                r = Snd_ApplyVolScale_80126E88(r, p->volScaleR);
            }

            if (c->mono != 0) {
                l = r = Snd_MaxVolume_80126E00(l, r);
            }

            tq = D_8016F3F4_spuRegs->voice + i;
            tq->volL = l;
            tq->volR = r;
        }

        p -= D_8016E370_sndVoices.v[i].seq;
    }
}

// ---- Slots, programs and voice allocation --------------------------------

void Snd_SpinDelay_80123490(int count)
{
    int delay = count * 768;
    while (--delay != -1) {
    }
}

SndBankHdr *Snd_SelectSlot_801234BC(u32 seq) {
    SndSeq *p;
    SndBank *e;
    SndBankHdr *h;
    s32 *q;

    p = D_8016F3F8_sndSeqs;
    p += seq & 0xFF;
    e = D_8016ED00_sndBanks.b;
    h = e[p->bank].hdr;
    D_80170F08_sndBank[0] = h;
    D_8016F3F0_sndBankHeader = h;
    D_8016F3D4_sndSeqData = p->data;
    D_8016F3E8_sndVibWaveData = (u8 *)(D_8016F3E4_sndVibWaveIndex = (u16 *)((u8 *)h + h->vibOff));
    q = &(&h->progOff)[p->sePlaying * 4]; // progOff, or seProgOff for an SE
    D_8016F3E0_sndVelocityTable = (u8 *)h + h->velOff;
    D_8016F3DC_sndProgramTableCopy[0] = (u8 *)(D_8016F3D8_sndProgramTable = (u16 *)((u8 *)h + *q));
    return h;
}

// `seq` is a SndSeq slot index (Snd_Tick passes curSeq); it is reused for the 0/1 result.
u8 Snd_LookupProgram_80123564(u8 seq) {
    SndSeq *p;
    SndCtl *ctrl;
    s32 *h;
    u8 *e;
    u8 *base;
    u16 k;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    ctrl = &D_80170F00_sndCtl;

    if ((*(u32 *)&p->loaded & 0xFF00FF00) == 0x01000000 && *(h = &D_8016F3F0_sndBankHeader->seProgOff) != -1) {
        base = ctrl->bank;
        D_80170F40_sndProgram = ((SndSeData *)(base + *h))->programs + D_8016F3D8_sndProgramTable[D_8016F3D4_sndSeqData[p->pos + 3] + 0xC9];
        { u16 *q = &D_8016F3D8_sndProgramTable[D_8016F3D4_sndSeqData[p->pos + 3] + 0xC9];
        D_80170F48_sndCurData = base + *h;
        D_80170F4C_sndChannel = &((SndSeData *)(base + *h))->ch[seq];
        D_80170F44_sndTone = ((SndProgram *)(((SndSeData *)(base + *h))->programs + *q))->tones; }
        seq = 1;
    } else {
        k = p->status & 0xF;

        if (p->status < 0xA0
            && (e = (u8 *)(k * 16 + PTOI(s32, D_8016F3D4_sndSeqData)),
                D_8016F3D8_sndProgramTable[e[offsetof(SndSeqFile, ch[0].program)] + 1] == 0xFFFF || D_8016F3D8_sndProgramTable[0] < e[offsetof(SndSeqFile, ch[0].program)]
                || D_8016F3F0_sndBankHeader->progOff == -1)) {
            seq = 0;
        } else {
            seq = 1;

            { u8 *e2;
            D_80170F40_sndProgram = (u8 *)(D_8016F3F0_sndBankHeader->progOff + PTOI(s32, ctrl->bank)+ D_8016F3D8_sndProgramTable[(e2 = (u8 *)(k * 16 + PTOI(s32, D_8016F3D4_sndSeqData)))[offsetof(SndSeqFile, ch[0].program)] + 1]);
            { u16 *q = &D_8016F3D8_sndProgramTable[e2[offsetof(SndSeqFile, ch[0].program)] + 1];
            D_80170F48_sndCurData = p->data;
            D_80170F4C_sndChannel = &((SndSeqFile *)p->data)->ch[k];
            D_80170F44_sndTone = ((SndProgram *)(D_8016F3F0_sndBankHeader->progOff + PTOI(s32, ctrl->bank)+ *q))->tones; } }
        }
    }

    return seq;
}

u8 Snd_AllocVoice_80123780(void) {
    SndCtl *g;
    u8 i;
    u8 min;
    u16 val;
    u8 idx;

    min = 0x18;
    g = &D_80170F00_sndCtl;
    i = 0;

    do {
        // volatile: makes the +1 below reload allocCursor instead of reusing the compared value; needed for the byte match
        if (*(volatile u8 *)&g->allocCursor < 0x17) {
            idx = g->allocCursor + 1;
        } else {
            idx = 0;
        }

        g->allocCursor = idx;
        if (D_8016E370_sndVoices.v[g->allocCursor].active == 0) {
            goto end;
        }

        i++;
    } while (i < 0x18);

    for (i = 0; i < 0x18; i++) {
        if (D_8016E370_sndVoices.v[i].isSE == 0 && D_8016E370_sndVoices.v[i].released == 1 && D_8016E370_sndVoices.v[i].age < min) {
            min = D_8016E370_sndVoices.v[i].age;
            g->allocCursor = i;
        }
    }

    // goto found skips the not-found case (a break plus an i == 0x18 test costs a compare), and goto end
    // shares the exit (a return there becomes its own epilogue); both needed for the byte match
    if (min == 0x18) {
        for (i = 0; i < 0x18; i++) {
            if (D_8016E370_sndVoices.v[i].isSE == 0) {
                if (D_8016E370_sndVoices.v[i].age < min) {
                    min = D_8016E370_sndVoices.v[i].age;
                    g->allocCursor = i;
                    goto found;
                }
            }
        }

        g->allocCursor = 0xFF;
        goto end;
    }

found:
    for (i = 0; i < 0x18; i++) {
        val = D_8016E370_sndVoices.v[i].age;
        if (min < val) {
            D_8016E370_sndVoices.v[i].age = val - 1;
        }
    }

    g->voices = g->voices - 1;
end:
    return g->allocCursor;
}

// `group` (nonzero: reuse the SE voice of that group) is reused for the returned voice index.
u8 Snd_AllocSEVoice_80123964(u8 group, u8 priority) {
    SndCtl *g;
    u8 i;
    u8 j;
    u8 min;
    u8 found;
    u16 y;
    u16 w;
    u8 idx;

    found = 0;
    g = &D_80170F00_sndCtl;
    min = 0x18;

    if (group != 0) {
        for (i = 0; i < 0x18; i++) {
            if (D_8016E370_sndVoices.v[i].isSE == 1 && D_8016E370_sndVoices.v[i].seGroup == group) {
                for (j = 0; j < 0x18; j++) {
                    if (D_8016E370_sndVoices.v[i].age < D_8016E370_sndVoices.v[j].age && D_8016E370_sndVoices.v[i].age != 0x40) {
                        D_8016E370_sndVoices.v[j].age = D_8016E370_sndVoices.v[j].age - 1;
                    }
                }

                group = i;
                g->voices--;
                // goto end / shift: one shared exit and a skip to the age shift; returns change the code (as in main's Snd_AllocSEVoice); needed for the byte match
                goto end;
            }
        }
    }

    if (g->seVoices >= g->seVoiceMax) {
        for (j = 0; j < 0x18; j++) {
            for (i = 0; i < 0x18; i++) {
                if (D_8016E370_sndVoices.v[i].isSE == 1) {
                    if (D_8016E370_sndVoices.v[i].age >= j && D_8016E370_sndVoices.v[i].age < min) {
                        min = D_8016E370_sndVoices.v[i].age;
                        found = i;
                    }
                }
            }

            if (D_8016E370_sndVoices.v[found].sePriority <= priority) {
                for (j = 0; j < 0x18; j++) {
                    w = D_8016E370_sndVoices.v[j].age;
                    if (min < w && w != 0xFFFF) {
                        D_8016E370_sndVoices.v[j].age = w - 1;
                    }
                }

                group = found;
                g->voices--;
                goto end;
            }

            min = 0x18;
        }

        group = 0xFF;
        goto end;
    }

    for (i = 0; i < 0x18; i++) {
        // volatile: makes the +1 below reload allocCursor instead of reusing the compared value; needed for the byte match
        if (*(volatile u8 *)&g->allocCursor < 0x17) {
            idx = g->allocCursor + 1;
        } else {
            idx = 0;
        }

        g->allocCursor = idx;
        if (D_8016E370_sndVoices.v[g->allocCursor].active == 0) {
            g->seVoices++;
            group = g->allocCursor;
            goto end;
        }
    }

    for (i = 0; i < 0x18; i++) {
        if (D_8016E370_sndVoices.v[i].released == 1 && D_8016E370_sndVoices.v[i].isSE != 1) {
            for (j = i; j < 0x18; j++) {
                if (D_8016E370_sndVoices.v[j].released == 1 && D_8016E370_sndVoices.v[j].isSE != 1 && D_8016E370_sndVoices.v[j].age < min) {
                    min = D_8016E370_sndVoices.v[j].age;
                    group = j;
                }
            }

            goto shift;
        }
    }

    for (i = 0; i < 0x18; i++) {
        if (D_8016E370_sndVoices.v[i].isSE != 1 && D_8016E370_sndVoices.v[i].age < min) {
            min = D_8016E370_sndVoices.v[i].age;
            group = i;
        }
    }
shift:
    for (j = 0; j < 0x18; j++) {
        y = D_8016E370_sndVoices.v[j].age;
        if (min < y && y != 0xFFFF) {
            D_8016E370_sndVoices.v[j].age = y - 1;
        }
    }

    g->seVoices++;
    g->voices--;
end:
    return group;
}

u8 Snd_SENoteOff_80123DD8(u8 seq) {
    SndSeq *b;
    SndVoice *a;
    u32 mask;
    u32 otherMask;
    u8 i;

    mask = 0;
    otherMask = 0;
    b = D_8016F3F8_sndSeqs;
    b = &b[seq];

    for (i = 0; i < 0x18; i++) {
        a = &D_8016E370_sndVoices.v[i];
        if (a->active == 1 && a->isSE == 1 && a->bank == b->bank && a->tag == b->data3 && a->note == b->data1 && a->sustain == 1) {
            if (a->seq == seq) {
                mask |= 1 << i;
            } else {
                otherMask |= 1 << i;
            }
        }
    }

    i = 0;

    if (mask == 0) {
        mask = otherMask;
    }

    for (; i < 0x18; i++) {
        if (mask & (1 << i)) {
            Snd_SetKeyOffBit_8012418C(seq, i);
            D_8016E370_sndVoices.v[i].released = 1;
        }
    }

    b->pos += 4;
    return i;
}

u8 Snd_EvNoteOff_80123F90(s32 seq) {
    SndSeq *p;
    SndVoice *e;
    s32 i;
    s32 id;
    u16 t;

    p = D_8016F3F8_sndSeqs;
    p += seq & 0xFF;

    for (i = 0; (u8)i < 0x18; i++) {
        e = &D_8016E370_sndVoices.v[(u8)i];
        id = seq & 0xFF;
        t = e->active;
        if (t == 1 && e->isSE == 0 && e->seq == id && e->bank == p->bank &&
            e->midiCh == (p->status & 0xF) && e->note == p->data1) {
            if (e->sustain != 0) {
                if (e->damperHeld != 0) {
                    e->damperHeld = 0;
                } else {
                    e->released = t;
                }
            } else {
                e->released = t;
                e->damperHeld = 0;
            }

            Snd_SetKeyOffBit_8012418C((u8)seq, (u8)i);
        }
    }

    p->pos += 3;
    return seq;
}

void Snd_SetKeyOnBit_801240E8(u8 seq, u8 voice) {
    SndSeq *p;
    u32 idx;

    p = D_8016F3F8_sndSeqs;
    p += seq & 0xFF;
    idx = voice & 0xFF;
    if (idx < 0x10U) {
        p->keyOnLo |= 1 << idx;
        return;
    }

    p->keyOnHi |= 1 << (idx - 0x10);
}

void Snd_SetNoiseBit_80124144(s32 seq, u32 voice) {
    SndCtl *p;
    u32 idx;

    p = &D_80170F00_sndCtl;
    idx = voice & 0xFF;
    if (idx < 0x10U) {
        p->noiseOnLo |= 1 << idx;
        return;
    }

    p->noiseOnHi |= 1 << (idx - 0x10);
}

void Snd_SetKeyOffBit_8012418C(u32 seq, u32 voice) {
    SndSeq *p;
    u32 idx;

    p = D_8016F3F8_sndSeqs;
    p += seq & 0xFF;
    idx = voice & 0xFF;
    if (idx < 0x10U) {
        p->keyOffLo |= 1 << idx;
        return;
    }

    p->keyOffHi |= 1 << (idx - 0x10);
}

// ---- Pitch, volume and pan -----------------------------------------------

// lastTone is the program's byte 0 (0xFF: every key is in range); it is reused for the result.
s32 Snd_ToneKeyInRange_801241E8(s32 lastTone, u8 tone, u8 key) {
    SndTone *p;

    if ((lastTone & 0xFF) == 0xFF) {
        lastTone = 1;
    } else {
        p = D_80170F44_sndTone + (tone & 0xFF);
        D_80170F44_sndTone = p;
        lastTone = 0;

        if ((key & 0xFF) >= p->keyLo) {
            lastTone = (p->keyHi < (key & 0xFF)) ^ 1;
        }

        D_80170F44_sndTone = p - (tone & 0xFF);
    }

    return lastTone & 0xFF;
}

u16 Snd_CalcPitch_80124248(u8 note, u8 base, s8 fine, u8 pb, u8 range) {
    if (base >= note) {
        u16 *tbl = D_8013500C_sndPitchTable;
        s32 d = base - note;
        s32 oct = d / 12;
        s32 t, r, k1, k2, k3;
        r = d - oct * 12;
        k1 = r * 16;
        t = ((range * (pb - 0x40)) >> 2) + 0xD0;
        k2 = k1 + t;
        k3 = k2 + fine;
        return tbl[k3] << oct;
    } else {
        u16 *tbl = D_8013500C_sndPitchTable;
        s32 d = note - base;
        s32 oct = d / 12;
        s32 t, r, k1, k2, k3;
        r = d - oct * 12;
        k1 = (12 - r) * 16;
        t = ((range * (pb - 0x40)) >> 2) + 0xD0;
        k2 = k1 + t;
        k3 = k2 + fine;
        return tbl[k3] >> (oct + 1);
    }
}

u16 Snd_CalcNoteVolume_80124368(u8 seq, u8 pan, u8 side) {
    SndSeq *p;
    s32 temp;
    s16 tmp;
    u16 val;

    p = D_8016F3F8_sndSeqs;
    p += seq;
    temp = D_80170F4C_sndChannel->outVol * ((SndProgram *)D_80170F40_sndProgram)->volume *
           D_8016F3E0_sndVelocityTable[p->data2 + 2] * D_80170F44_sndTone->volume;
    tmp = ((temp >> 14) * ((u8 *)D_801358CC_panTable)[side + ((pan >> 1) & 0x7E)]) >> 7;
    val = tmp;

    if (D_80170F44_sndTone->volMode != 0) {
        val = (tmp >> 7) | (D_80170F44_sndTone->volMode << 8);
    }

    return val;
}

// mode 4 = use the tone's own pan, else the pan curve of tone, program and channel pans; `mode` is reused for the result.
u8 Snd_CalcPan_80124438(s32 mode, s32 tone) {
    SndTone *p;

    p = D_80170F44_sndTone + (tone & 0xFF);
    D_80170F44_sndTone = p;

    if ((mode & 0xFF) == 4) {
        mode = p->pan;
    } else {
        mode = D_801354CC_sndPanCurve[(D_801354CC_sndPanCurve[(p->pan >> 2) + ((((SndProgram *)D_80170F40_sndProgram)->pan >> 2) << 5)] >> 2) + ((D_80170F4C_sndChannel->pan >> 2) << 5)];
    }

    D_80170F44_sndTone = D_80170F44_sndTone - (tone & 0xFF);
    return mode & 0xFF;
}

// ---- Sound effects -------------------------------------------------------

s32 Snd_FindSEData_801244E0(u8 id, u8 prog, u8 key) {
    SndCtl *s;
    SndBankHdr *h;
    u16 *t;
    s32 off;
    s32 ret;

    s = &D_80170F00_sndCtl;
    h = D_8016ED00_sndBanks.b[id].hdr;
    s->bank = (u8 *)h;
    D_8016F3F0_sndBankHeader = h;
    off = h->seProgOff;
    D_8016F3EC_sndSEMap = t = (u16 *)((u8 *)h + h->seMapOff);
    if (off != -1 && !(id & 0x80) && s->seVoiceMax != 0 && D_8016ED00_sndBanks.b[id].used == 1 && t[0] >= prog) {
        u32 sh = 1;
        u32 hf;

        if (t[prog + 1] != 0xFFFF && t[t[prog + 1] >> sh] >= key) {
            D_8016F3D8_sndProgramTable = (u16 *)((u8 *)h + off);
            D_8016F3E0_sndVelocityTable = (u8 *)h + h->velOff;
            hf = t[prog + 1] >> 1;
            ret = PTOI(s32, ((u8 *)h + h->seMapOff))+ t[key + hf + 1];
            goto end; // skips the shared ret = 0; an early return or if/else reallocates registers; needed for the byte match
        }
    }

    ret = 0;
end:
    return ret;
}

s16 Snd_StartSE_801245F4(s32 bank, s32 prog, s32 key) {
    SndSeq *base = D_8016F3F8_sndSeqs;
    SndCtl *ctrl = &D_80170F00_sndCtl;
    SndSeq *p;
    u8 *data;
    s16 ret = -1;
    s16 i;

    data = (u8 *)Snd_FindSEData_801244E0(bank, prog, key);
    if (data != 0) {
    p = base;
    for (i = 0; i < 0x18; i++, p++) {
        if ((*(s32 *)&p->loaded & 0xFF00FF) == 0) {
            p->seActive = 1;
            p->sePlaying = 1;
            p->playing = 0;
            p->wait = 0;
            p->seDone = 0;
            p->data = data;
            p->pos = 0;
            p->bank = bank;
            p->seProg = prog;
            p->seKey = key;

            if (ctrl->seReverb != 0) {
                p->seReverb = 1;
                ctrl->seReverb = 0;
            }

            p->seLoop = 0;
            p->loopCount = 0;
            p->loopJump = 0;
            p->volScaleR = 0;
            p->volScaleL = 0;
            p->seScaled = 0;

            if (ctrl->sePending != 0) {
                p->seScaled = 1;
                p->volScaleL = ctrl->seVolL;
                p->volScaleR = ctrl->seVolR;
                p->pitchScale = ctrl->sePitch;
                ctrl->sePitch = 0;
                ctrl->seVolR = 0;
                ctrl->seVolL = 0;
                ctrl->sePending = 0;
            }

            ret = i;
            break;
        }
    }
    }

    return ret;
}

// ---- Sequence events and controllers -------------------------------------

void Snd_EvEndOfTrack_80124760(u8 seq) {
    SndSeq *p;
    s16 i;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    if (p->sePlaying != 0) {
        p->seDone = 1;
        p->wait = 0;
        p->sePlaying = 0;
        p->pitchScaleOn = 0;
        p->volScaleOn = 0;
        p->seScaled = 0;
        p->seReverb = 0;
    } else {
        p->pos = 0x110;
        p->playing = 0;
    }

    for (i = 0; i < 0x18; i++) {
        if (D_8016E370_sndVoices.v[i].seq == seq) {
            if (D_8016E370_sndVoices.v[i].isSE == 0) {
                D_8016E370_sndVoices.v[i].vibOn = 0;
                D_8016E370_sndVoices.v[i].bend = 0x40;
            }
        }
    }

    p->runStatus = p->status;
}

void Snd_EvTempo_80124838(u8 index) {
    SndSeq *entry = D_8016F3F8_sndSeqs;
    u8 *ptr;

    entry = &entry[index];
    ptr = entry->data + entry->pos;
    entry->tempo = (ptr[3] << 8) | ptr[2];
    entry->pos += 4;
}

void Snd_EvProgramChange_80124884(u8 seq) {
    SndSeq *p;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    if (p->sePlaying == 0) {
        D_80170F4C_sndChannel->program = D_8016F3D4_sndSeqData[p->pos + 1];
        D_80170F4C_sndChannel->bend = 0x40;
        D_80170F4C_sndChannel->damper = 0x40;
    }

    p->pos = p->pos + 2;
}

void Snd_CtlModulation_801248FC(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    SndVoice *e2;
    u8 *q;
    s32 tmp;
    s32 tmp2;
    u8 i;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    i = 0;

    if (p->sePlaying != 0) {
        for (; i < 0x18; i++) {
            e = &D_8016E370_sndVoices.v[i];
            if (e->isSE == 1) {
                q = (u8 *)(p->pos + PTOI(u32, D_8016F3D4_sndSeqData));
                if ((e->tag == q[3]) && (e->note == q[4]) && (e->bank == p->bank) &&
                    (e->seq == seq) && (e->active == 1)) {
                    tmp = q[2];
                    e->vibOn = e->active;
                    e->vibDepth = tmp;
                }
            }
        }

        p->pos += 5;
    } else {
        D_80170F4C_sndChannel->modulation = ((SndCtlEvent *)(p->pos + PTOI(u32, D_8016F3D4_sndSeqData)))->value;

        for (; i < 0x18; i++) {
            e2 = &D_8016E370_sndVoices.v[i];
            if ((e2->midiCh == (p->status & 0xF)) && (e2->bank == p->bank) &&
                (e2->seq == seq) && (e2->active == 1)) {
                tmp2 = ((SndCtlEvent *)(p->pos + PTOI(u32, D_8016F3D4_sndSeqData)))->value;
                e2->vibOn = e2->active;
                e2->vibDepth = tmp2;
            }
        }

        p->pos += 3;
    }
}

void Snd_CtlVibratoRate_80124ADC(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    u8 *q;
    u8 val;
    u8 i;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    val = 240 / (60 - ((((SndCtlEvent *)(p->pos + PTOI(u32, D_8016F3D4_sndSeqData)))->value * 58) / 127));

    if (p->sePlaying != 0) {
        for (i = 0; i < 0x18; i++) {
            e = &D_8016E370_sndVoices.v[i];
            if (e->midiCh == (p->status & 0xF)) {
                q = (u8 *)(p->pos + PTOI(u32, D_8016F3D4_sndSeqData));
                if ((e->tag == q[3]) && (e->note == q[4]) && (e->bank == p->bank) &&
                    (e->seq == seq) && (e->active == 1)) {
                    e->vibRate = val;
                }
            }
        }

        p->pos += 5;
    } else {
        D_80170F4C_sndChannel->vibRate = val;

        for (i = 0; i < 0x18; i++) {
            e = &D_8016E370_sndVoices.v[i];
            if ((e->midiCh == (p->status & 0xF)) && (e->bank == p->bank) &&
                (e->seq == seq) && (e->active == 1)) {
                e->vibRate = val;
            }
        }

        p->pos += 3;
    }
}

void Snd_CtlPortamento_80124D14(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    SndCtl *g;
    s32 i;
    u16 t;
    u16 u;

    p = D_8016F3F8_sndSeqs;
    g = &D_80170F00_sndCtl;
    p += seq;

    for (i = 0; (u8)i < 0x18; i++) {
        e = &D_8016E370_sndVoices.v[(u8)i];
        t = e->active;
        if (t == 1 && (u = e->isSE) == t && e->bank == p->bank &&
            e->tag == D_8016F3D4_sndSeqData[p->pos + 4] &&
            e->note == D_8016F3D4_sndSeqData[p->pos + 5] && e->seq == seq) {
            if (e->portaLeft != 0) {
                e->pitchNote = p->portaNote;
            }

            e->portaOn = u;
            e->portaAmount = D_8016F3D4_sndSeqData[p->pos + 3];
            e->portaLeft = ((D_8016F3D4_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
            e->portaLen = ((D_8016F3D4_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
        }
    }

    p->pos += 6;
}

void Snd_CtlVolume_80124EC8(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    SndVoice *f;
    SpuVoiceRegs *q;
    SndCtl *g;
    s32 i;
    u16 t;
    u16 u;
    s16 r;

    p = D_8016F3F8_sndSeqs;
    p += seq;
    g = &D_80170F00_sndCtl;

    if (p->sePlaying != 0) {
        for (i = 0; (u8)i < 0x18; i++) {
            e = &D_8016E370_sndVoices.v[(u8)i];
            t = e->active;
            if (t == 1 && (u = e->isSE) == t && e->bank == p->bank &&
                e->tag == D_8016F3D4_sndSeqData[p->pos + 4] &&
                e->note == D_8016F3D4_sndSeqData[p->pos + 5] && e->seq == seq) {
                e->volSlideOn = u;
                e->volSlideTarget = D_8016F3D4_sndSeqData[p->pos + 3];
                e->volSlideFrom = e->volVel;
                e->volSlideRemain = ((D_8016F3D4_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
                e->volSlideLen = ((D_8016F3D4_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
            }
        }

        p->pos += 6;
    } else {
        D_80170F4C_sndChannel->volume = D_8016F3D4_sndSeqData[p->pos + 2];
        D_80170F4C_sndChannel->outVol = (*D_80170F48_sndCurData * D_80170F4C_sndChannel->volume) >> 7;

        for (i = 0; (u8)i < 0x18; i++) {
            f = &D_8016E370_sndVoices.v[(u8)i];
            t = f->active;
            if (t == 1 && f->midiCh == (p->status & 0xF) && f->bank == p->bank &&
                f->released != t && f->seq == seq) {
                p->data2 = f->volVel;
                r = Snd_CalcNoteVolume_80124368(seq, Snd_CalcPan_80124438(0, (u8)f->tone) & 0xFF, 0);
                q = D_8016F3F4_spuRegs->voice;
                q += (u8)i;
                q->volL = r;
                r = Snd_CalcNoteVolume_80124368(seq, Snd_CalcPan_80124438(0, (u8)f->tone) & 0xFF, 1);
                q = D_8016F3F4_spuRegs->voice;
                q += (u8)i;
                q->volR = r;
            }
        }

        p->pos += 3;
    }
}

void Snd_CtlPan_80125214(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    SndVoice *f;
    SpuVoiceRegs *q;
    SndCtl *g;
    s32 i;
    u16 t;
    u16 u;
    s16 r;

    p = D_8016F3F8_sndSeqs;
    p += seq;
    g = &D_80170F00_sndCtl;

    if (p->sePlaying != 0) {
        for (i = 0; (u8)i < 0x18; i++) {
            e = &D_8016E370_sndVoices.v[(u8)i];
            t = e->active;
            if (t == 1 && (u = e->isSE) == t && e->bank == p->bank &&
                e->tag == D_8016F3D4_sndSeqData[p->pos + 4] &&
                e->note == D_8016F3D4_sndSeqData[p->pos + 5] && e->seq == seq) {
                e->panSlideOn = u;
                e->panSlideTarget = D_8016F3D4_sndSeqData[p->pos + 3];
                e->panSlideFrom = e->pan;
                e->panSlideLeft = ((D_8016F3D4_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
                e->panSlideLen = ((D_8016F3D4_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
            }
        }

        p->pos += 6;
    } else {
        D_80170F4C_sndChannel->pan = D_8016F3D4_sndSeqData[p->pos + 2];

        for (i = 0; (u8)i < 0x18; i++) {
            f = &D_8016E370_sndVoices.v[(u8)i];
            if (f->midiCh == (p->status & 0xF) && f->bank == p->bank &&
                f->seq == seq && f->released != 1 && f->active == 1) {
                f->pan = D_8016F3D4_sndSeqData[p->pos + 2];
                p->data2 = f->volVel;
                r = Snd_CalcNoteVolume_80124368(seq, Snd_CalcPan_80124438(0, (u8)f->tone) & 0xFF, 0);
                q = D_8016F3F4_spuRegs->voice;
                q += (u8)i;
                q->volL = r;
                r = Snd_CalcNoteVolume_80124368(seq, Snd_CalcPan_80124438(0, (u8)f->tone) & 0xFF, 1);
                q = D_8016F3F4_spuRegs->voice;
                q += (u8)i;
                q->volR = r;
            }
        }

        p->pos += 3;
    }
}

void Snd_CtlDamper_80125544(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    u32 i;
    u32 j;

    p = D_8016F3F8_sndSeqs;
    p += seq;
    D_80170F4C_sndChannel->damper = *(u8 *)(p->pos + PTOI(s32, D_8016F3D4_sndSeqData)+ 2);

    if (*(u8 *)(p->pos + PTOI(s32, D_8016F3D4_sndSeqData)+ 2) == 0) {
        for (i = 0; (i & 0xFF) < 0x18; i++) {
            j = i & 0xFF;
            e = &D_8016E370_sndVoices.v[j];
            if (e->midiCh == (p->status & 0xF) && e->bank == p->bank &&
                e->seq == seq && e->sustain != 0) {
                if (D_80170F4C_sndChannel->damper == 0) {
                    Snd_SetKeyOffBit_8012418C(seq, j);
                    e->released = 1;
                } else {
                    e->damperHeld = 1;
                }
            }
        }
    }

    p->pos += 3;
}

void Snd_CtlSELoop_801256B8(s32 seq) {
    SndSeq *p;
    u8 *data;
    s32 off;
    u8 c;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq & 0xFF];
    p->loopJump = 1;
    p->seLoop = 1;
    off = p->pos;
    data = D_8016F3D4_sndSeqData;
    c = data[off + 4];
    if (c != 0) {
        if (p->loopCount == c) {
            p->loopJump = 0;
            p->loopCount = 0;
            p->seLoop = 0;
        } else {
            p->loopPos = (data[off + 3] << 8) + data[off + 2];
            p->loopStatus = data[p->loopPos];
            p->loopCount = p->loopCount + 1;
        }
    } else {
        p->loopPos = data[off + 3] << 8;
        p->loopPos |= data[p->pos + 2];
        p->loopStatus = data[p->loopPos];
    }

    p->pos = p->pos + 5;
}

void Snd_CtlDataEntry_80125798(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    s16 i;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    switch (p->nrpnParam) {
    case 0:
        p->nrpnParam = 0;
        p->dataEntry = p->data2;
        // goto end skips the voice update to the shared pos += 3; a copied tail with a return in each case changes the code; needed for the byte match
        goto end;
    case DE_ADSR_AR_L:
        D_80170F44_sndTone->adsr1 &= 0xFF;
        D_80170F44_sndTone->adsr1 |= (0x7F - p->data2) << 8;
        break;
    case DE_ADSR_AR_E:
        D_80170F44_sndTone->adsr1 &= 0xFF;
        D_80170F44_sndTone->adsr1 = D_80170F44_sndTone->adsr1 | ((0x7F - p->data2) << 8) | 0x8000;
        break;
    case DE_ADSR_DR:
        D_80170F44_sndTone->adsr1 &= 0xFF0F;
        D_80170F44_sndTone->adsr1 |= ((0x7F - p->data2) >> 3) << 4;
        break;
    case DE_ADSR_SL:
        D_80170F44_sndTone->adsr1 &= 0xFFF0;
        D_80170F44_sndTone->adsr1 |= p->data2 >> 3;
        break;
    case DE_ADSR_SR_L:
        D_80170F44_sndTone->adsr2 &= 0x3F;
        D_80170F44_sndTone->adsr2 |= (0x7F - p->data2) << 6;
        D_80170F44_sndTone->adsr2 |= 0x4000 - p->susDir;
        break;
    case DE_ADSR_SR_E:
        D_80170F44_sndTone->adsr2 &= 0x3F;
        D_80170F44_sndTone->adsr2 |= ((0x7F - p->data2) << 6);
        D_80170F44_sndTone->adsr2 |= 0x8000;
        D_80170F44_sndTone->adsr2 |= 0x4000 - p->susDir;
        break;
    case DE_ADSR_RR_L:
        D_80170F44_sndTone->adsr2 &= 0xFFC0;
        D_80170F44_sndTone->adsr2 |= (0x7F - p->data2) >> 2;
        break;
    case DE_ADSR_RR_E:
        D_80170F44_sndTone->adsr2 &= 0xFFC0;
        D_80170F44_sndTone->adsr2 = D_80170F44_sndTone->adsr2 | ((0x7F - p->data2) >> 2) | 0x20;
        break;
    case DE_ADSR_SR:
        if (p->data2 > 0x40) {
            p->susDir = 0x4000;
        } else {
            p->susDir = 0;
        }
        break;
    case DE_REV_TYPE:
        Snd_SetReverbType_80127CE8(p->data2);
        goto end;
    case DE_REV_DEPTH:
        Snd_SetReverbDepth_80127DAC(p->data2, p->data2);
        goto end;
    case DE_ECHO_FB:
        Snd_SetReverbFeedback_80127EE4(p->data2);
        goto end;
    case DE_ECHO_DELAY:
    case DE_DELAY:
        Snd_SetReverbDelay_80127E3C(p->data2);
        goto end;
    }

    for (i = 0; i < 0x18; i++) {
        e = &D_8016E370_sndVoices.v[i];
        if (e->note == 1 && e->midiCh == (p->status & 0xF) && e->isSE == 0 && e->seq == seq &&
            (p->nrpnTone == 0xFF || e->tone == p->nrpnTone)) {
            D_8016F3F4_spuRegs->voice[i].adsr1 = D_80170F44_sndTone->adsr1;
            D_8016F3F4_spuRegs->voice[i].adsr2 = D_80170F44_sndTone->adsr2;
        }
    }
end:
    p->pos += 3;
}

void Snd_CtlNrpnLsb_80125B4C(u8 seq) {
    SndSeq *p;
    s32 mode;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    mode = p->nrpnState;
    switch (mode) {
    case SNDSEQ_NRPN_DATA:
        p->nrpnParam = 0;
        p->dataEntry = p->data2;
        break;
    case SNDSEQ_NRPN_SELECT:
        p->nrpnParam = p->data2;
        break;
    case 2:
        p->nrpnParam = p->data2;
        break;
    }

    p->pos = p->pos + 3;
}

void Snd_CtlNrpnMsb_80125BD0(u8 seq) {
    SndSeq *p;
    u32 temp;
    u32 cnt;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    switch (p->data2) {
    case 0x14:
        p->nrpnState = SNDSEQ_NRPN_DATA;
        p->nrpnParam = 0;
        p->loopStatus = p->status;
        p->loopPos = p->pos;
        break;
    case 0x1E:
        temp = p->dataEntry;
        if (temp != 0x7F) {
            cnt = p->loopCount;
            if (cnt >= temp) {
                p->loopPos = 0;
                p->loopJump = 0;
                p->loopCount = 0;
            } else {
                p->loopCount = cnt + 1;
                p->loopJump = 1;
            }
        } else {
            p->loopJump = 1;
        }

        p->nrpnState = SNDSEQ_NRPN_DATA;
        break;
    case 0x10:
        p->nrpnState = SNDSEQ_NRPN_SELECT;
        break;
    case 0x7F:
        p->nrpnState = 2;
        p->nrpnTone = 0xFF;
        break;
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7:
    case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15:
        p->nrpnState = 2;
        p->nrpnTone = p->data2;
        break;
    }

    p->pos += 3;
}

void Snd_EvPitchBend_80125CE8(u8 seq) {
    SndSeq *sp;
    SndVoice *e;
    SpuVoiceRegs *q;
    s16 ret;
    u8 i;

    sp = D_8016F3F8_sndSeqs;
    sp += seq;
    D_80170F4C_sndChannel->bend = D_8016F3D4_sndSeqData[sp->pos + 1];

    for (i = 0; i < 0x18; i++) {
        e = &D_8016E370_sndVoices.v[i];
        if (e->midiCh == (sp->status & 0xF) && e->bank == sp->bank &&
            e->seq == seq && e->active == 1) {
            ret = Snd_CalcPitch_80124248(e->root, e->note, e->fine,
                                D_80170F4C_sndChannel->bend, e->bendRange);
            q = D_8016F3F4_spuRegs->voice;
            q += i;
            q->pitch = ret;
            e->bend = D_8016F3D4_sndSeqData[sp->pos + 1];
        }
    }

    sp->pos += 2;
}

void Snd_ReadDeltaTime_80125E54(u8 seq) {
    SndSeq *p;
    SndCtl *cfg;
    u8 *data;
    u8 i;
    u8 c;
    s32 period;
    s32 base;
    s32 v;
    s32 r;

    i = 0;
    p = D_8016F3F8_sndSeqs;
    cfg = &D_80170F00_sndCtl;
    p += seq;
    data = D_8016F3D4_sndSeqData;
    do {
        c = data[p->pos];
        p->pos++;
        p->wait <<= 7;

        if (c & 0x80) {
            p->wait |= c & 0x7F;
        } else {
            p->wait = p->wait | c;
            break;
        }

        i++;
    } while (i < 4);

    if (p->sePlaying != 0) {
        p->tempo = 60;
        p->resolution = 480;
    }

    if (p->tempo == 0) {
        return;
    }

    base = p->wait * 10;
    p->tickTotal = base;
    period = (p->tempo * p->resolution * 10) / (cfg->rate * 60);

    if (p->tickRound != 0) {
        p->tickRound = 0;
        v = base - (period - p->tickRem);
    } else {
        v = base + p->tickRem;
    }

    r = v % period;
    if (period < r * 2) {
        p->tickTotal = v + (period - r);
        p->tickRound = 1;
    } else {
        p->tickTotal = v - r;
    }

    p->tickRem = v % period;
    p->wait = p->tickTotal / period;
}

s32 Snd_ReadEvent_8012605C(u8 seq) {
    SndSeq *p;
    u8 c;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    c = D_8016F3D4_sndSeqData[p->pos];
    if (c & 0x80) {
        p->runStatus = c;
        p->status = D_8016F3D4_sndSeqData[p->pos];
    } else {
        p->pos = p->pos - 1;
        p->status = p->runStatus;
    }

    p->data1 = D_8016F3D4_sndSeqData[p->pos + 1];
    p->data2 = D_8016F3D4_sndSeqData[p->pos + 2];
    p->data3 = D_8016F3D4_sndSeqData[p->pos + 3];
    return 0;
}

// ---- Voices, SPU transfers, volumes and fades ----------------------------

void Snd_FreeVoices_8012612C(void) {
    SndCtl *g;
    SpuVoiceRegs *e;
    SndSeq *p;
    u16 i;
    u16 j;

    g = &D_80170F00_sndCtl;
    p = D_8016F3F8_sndSeqs;
    for (i = 0; i < 0x18; i++, p++) {
        if (p->seDone == 1) {
            if (p->seActive == p->seDone) {
                for (j = 0; j < 0x18; j++) {
                    if (D_8016E370_sndVoices.w[j][3] == i) {
                        // goto next continues the outer loop from the inner one; a break plus a j < 0x18 test changes the code; needed for the byte match
                        goto next;
                    }
                }

                p->wait = 0;
                p->seActive = 0;
                p->sePlaying = 0;
                p->seDone = 0;
                p->volScaleR = 0;
                p->volScaleL = 0;
                p->pitchScaleOn = 0;
                p->volScaleOn = 0;
                p->bank = 0;
                g->sePending = 0;
            }
        }

    next:
        ;
    }

    for (i = 0; i < 0x18; i++) {
        e = D_8016F3F4_spuRegs->voice + i;
        if ((e->adsrVol & 0x7FFF) < 0x10) {
            if (D_8016E370_sndVoices.w[i][4] == 1) {
                if (D_8016E370_sndVoices.w[i][0xD] != 0) {
                    g->seVoices -= (g->seVoices != 0);
                }

                for (j = 0; j < 0x18; j++) {
                    if ((D_8016E370_sndVoices.w[i][5] < D_8016E370_sndVoices.w[j][5]) && (D_8016E370_sndVoices.w[j][5] != 0xFFFF)) {
                        D_8016E370_sndVoices.w[j][5] = D_8016E370_sndVoices.w[j][5] - 1;
                    }
                }

                for (j = 0; j < 0x33; j++) {
                    D_8016E370_sndVoices.w[i][j] = 0;
                }

                D_8016E370_sndVoices.w[i][3] = 0xFFFF;
                D_8016E370_sndVoices.w[i][0x13] = 0xFFFF;
                D_8016E370_sndVoices.w[i][0x12] = 0xFFFF;
                D_8016E370_sndVoices.w[i][0x11] = 0xFFFF;
                D_8016E370_sndVoices.w[i][5] = 0xFFFF;
                D_8016E370_sndVoices.w[i][0x27] = 0x78;
                g->voices -= (g->voices != 0);
            }
        }
    }
}

void Snd_SetDmaCallback_8012637C(void *callback) {
    DMACallback(4, callback);
}

// The SPU DMA-complete callback, its own function right after Snd_SetDmaCallback_8012637C, which Snd_Init_80127078 registers it
// with (DMACallback channel 4, the SPU). Clears SPUCNT's transfer bits and dmaBusy, starts the next queued transfer,
// and calls the driver's DMA callback once the queue is empty.
void Snd_DmaDoneCallback_801263A0(void) {
    SndCtl *ctrl;
    u8 i;
    u8 j;

    D_8016F3F4_spuRegs->ctrl &= 0xFFCF;
    ctrl = &D_80170F00_sndCtl;
    ctrl->dmaBusy = 0;
    // goto loop, not while/continue: a real loop goes through loop.c and compiles
    // differently -- needed for the byte match
loop:
    if (ctrl->dmaQueued != 0) {
        if ((D_8016F300_sndDmaQueue.w[0][1] & 0x7FFFFFFF) == 0) {
            for (i = 0; i < ctrl->dmaQueued - 1; i++) {
                for (j = 0; j < 3; j++) {
                    D_8016F300_sndDmaQueue.w[i][j] = D_8016F300_sndDmaQueue.w[i + 1][j];
                }
            }

            ctrl->dmaQueued--;
            goto loop;
        }

        if ((s32)D_8016F300_sndDmaQueue.w[0][1] < 0) {
            Snd_StartSpuDma_80126ED8(1, D_8016F300_sndDmaQueue.w[0][0], D_8016F300_sndDmaQueue.w[0][1] & 0x7FFFFFFF, D_8016F300_sndDmaQueue.w[0][2]);
        } else {
            Snd_StartSpuDma_80126ED8(0, D_8016F300_sndDmaQueue.w[0][0], D_8016F300_sndDmaQueue.w[0][1], D_8016F300_sndDmaQueue.w[0][2]);
        }

        for (i = 0; i < ctrl->dmaQueued - 1; i++) {
            for (j = 0; j < 3; j++) {
                D_8016F300_sndDmaQueue.w[i][j] = D_8016F300_sndDmaQueue.w[i + 1][j];
            }
        }

        ctrl->dmaQueued--;
        return;
    }

    if (ctrl->dmaCallbackOn != 0) {
        D_80170EF8_sndDmaCallback();
    }
}

void Snd_UpdateVoiceVolume_801265A0(u8 voice) {
    SndSeq *b;
    SndVoice *base;
    SndVoice *ent;
    s32 off;

    b = D_8016F3F8_sndSeqs;
    base = D_8016E370_sndVoices.v;
    ent = &base[voice];
    b += ent->seq;

    if (ent->isSE != 0) {
        D_8016F3F0_sndBankHeader = D_8016ED00_sndBanks.b[b->bank].hdr;
        D_80170F4C_sndChannel = (SndChannel *)((u8 *)D_8016ED00_sndBanks.b[b->bank].hdr + D_8016F3F0_sndBankHeader->seProgOff + (ent->midiCh * 0x10 + 0x10));
    } else {
        D_80170F4C_sndChannel = (SndChannel *)(b->data + (ent->midiCh * 0x10 + 0x10));
    }

    D_8016E370_sndVoices.v[voice].volChan = D_80170F4C_sndChannel->outVol;
    off = voice * 0x10;
    ((SpuVoiceRegs *)((u8 *)D_8016F3F4_spuRegs + off))->volL = Snd_VoiceSpuVolume_80126704(voice, 0);
    ((SpuVoiceRegs *)((u8 *)D_8016F3F4_spuRegs + off))->volR = Snd_VoiceSpuVolume_80126704(voice, 1);
}

s16 Snd_VoiceSpuVolume_80126704(u8 voice, u8 side) {
    s32 temp;
    s16 tmp;
    s16 val;
    u16 flag;

    temp = D_8016E370_sndVoices.w[voice][0x14] * D_8016E370_sndVoices.w[voice][0x15];
    temp = temp * D_8016E370_sndVoices.w[voice][0x16];
    temp = temp * D_8016E370_sndVoices.w[voice][0x17];
    tmp = ((temp >> 14) * D_8016E370_sndVoices.w[voice][side + 0x18]) >> 7;
    flag = D_8016E370_sndVoices.w[voice][0x25];
    val = tmp;

    if (flag != 0) {
        val = (tmp >> 7) | (flag << 8);
    }

    return val;
}

// Sound driver u8 lerp a + (b - a) * d / t. Twin of main Snd_LerpU8_800A0BEC (defined in src/game/unsorted/func_800A0BEC.c, a frozen legacy source) and MINI1 Snd_LerpU8_801322CC. Snd_UpdateVoices and Snd_StepFades call it.
u8 Snd_LerpU8_801267AC(u8 a, u8 b, u8 t, u8 d) {
    return a + (b - a) * d / t;
}

void Snd_StepFades_80126808(u8 seq) {
    SndSeq *p;
    u8 i;
    u8 j;
    u8 count;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    count = 0;

    if (p->fading == 0) {
        return;
    }

    if (p->fade.f.mOn[0] != 0) {
        D_80170F48_sndCurData = p->data;
        if (((SndSeqHead *)D_80170F48_sndCurData)->volume != p->fade.f.mTarget[0]) {
            if (p->fade.f.mLeft[0] != 0) {
                ((SndSeqHead *)D_80170F48_sndCurData)->volume = Snd_LerpU8_801267AC(p->fade.f.mTarget[0], p->fade.f.mFrom[0], p->fade.f.mLen[0], p->fade.f.mLeft[0]);
                p->fade.f.mLeft[0]--;
            } else {
                ((SndSeqHead *)D_80170F48_sndCurData)->volume = p->fade.f.mTarget[0];
            }

            Snd_SetSeqVolume_801280E0(seq, ((SndSeqHead *)D_80170F48_sndCurData)->volume);
            count++;
        }
    }

    D_80170F4C_sndChannel = (SndChannel *)p->data + 1;

    for (i = 0; i < 0x10; i++) {
        if (D_80170F4C_sndChannel->volume != p->fade.f.target[i] && p->fade.f.on[i] == 1) {
            if (p->fade.f.left[i] != 0) {
                D_80170F4C_sndChannel->volume = Snd_LerpU8_801267AC(p->fade.f.target[i], p->fade.f.from[i], p->fade.f.len[i], p->fade.f.left[i]);
                p->fade.f.left[i]--;
            } else {
                D_80170F4C_sndChannel->volume = p->fade.f.target[i];
            }

            Snd_SetChannelVolume_80126CB0(seq, i, D_80170F4C_sndChannel->volume);
            count++;
        }

        D_80170F4C_sndChannel++;
    }

    if (count == 0) {
        for (i = 0; i < 10; i++) {
            for (j = 0; j < 0x10; j++) {
                p->fade.rows[i][j] = 0;
            }
        }

        if (p->fadeStop != 0) {
            p->fadeStop = 0;
            Snd_StopOrPauseSeq_80128820(seq, 1);
        }

        p->fading = 0;
    }
}

s16 Snd_StartFade_80126A54(s16 seq, s16 len, u16 ch, s16 target) {
    SndSeq *p;
    u8 ret;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];

    if (ch == 0xFFFF) {
        D_80170F48_sndCurData = p->data;
        p->fade.f.mOn[0] = 1;
        p->fade.f.mTarget[0] = target;
        p->fade.f.mLeft[0] = len;
        p->fade.f.mLen[0] = len;
        p->fade.f.mFrom[0] = D_80170F48_sndCurData[0];
        ret = D_80170F48_sndCurData[0];
    } else {
        D_80170F4C_sndChannel = (SndChannel *)(p->data + (ch * 0x10 + 0x10));
        p->fade.f.on[ch] = 1;
        p->fade.f.target[ch] = target;
        p->fade.f.left[ch] = len;
        p->fade.f.len[ch] = len;
        p->fade.f.from[ch] = D_80170F4C_sndChannel->volume;
        ret = D_80170F4C_sndChannel->volume;
    }

    p->fading = 1;
    return ret;
}

void Snd_StepMasterFade_80126B28(void) {
    SndCtl *p;
    u16 cur0;
    s32 x0;
    u16 cur1;
    s32 diff;
    s32 x1;
    s32 y1;

    p = &D_80170F00_sndCtl;
    if (p->fadeIn != 0) {
        cur0 = D_80135B5E_sndMasterFadeCount;
        if (cur0 == p->fadeLen) {
            D_80135B5E_sndMasterFadeCount = 0;
            p->fadeIn = 0;
        } else {
            x0 = (p->fadeInVol * D_80135B5E_sndMasterFadeCount) / p->fadeLen;
            D_80135B5E_sndMasterFadeCount = cur0 + 1;
            Snd_SetMasterVolume_80128098((u8)x0, (u8)x0);
        }
    }

    if (p->fadeOut != 0) {
        cur1 = D_80135B5E_sndMasterFadeCount;
        if (cur1 == p->fadeLen) {
            D_80135B5E_sndMasterFadeCount = 0;
            p->fadeOut = 0;
        } else {
            diff = p->fadeLen - D_80135B5E_sndMasterFadeCount;
            x1 = (p->fadeOutL * diff) / p->fadeLen;
            y1 = (p->fadeOutR * diff) / p->fadeLen;
            D_80135B5E_sndMasterFadeCount = cur1 + 1;
            Snd_SetMasterVolume_80128098((u8)x1, (u8)y1);
        }
    }
}

void Snd_SetChannelVolume_80126CB0(s16 seq, s16 ch, s16 vol) {
    SndSeq *p = D_8016F3F8_sndSeqs;
    u8 i;

    p += seq;
    D_80170F48_sndCurData = p->data;
    D_80170F4C_sndChannel = &((SndChannel *)p->data)[ch + 1];
    D_80170F4C_sndChannel->volume = vol;
    D_80170F4C_sndChannel->outVol = (vol * ((SndSeqHead *)D_80170F48_sndCurData)->volume) >> 7;

    for (i = 0; i < 0x18; i++) {
        SndVoice *e = &D_8016E370_sndVoices.v[i];
        if ((e->active == 1) && (e->isSE == 0) && (e->bank == p->bank) &&
            (e->seq == seq) && (e->midiCh == ch)) {
            Snd_UpdateVoiceVolume_801265A0(i);
        }
    }
}

short Snd_MaxVolume_80126E00(short a, short b) {
    if (b < a) {
        return a;
    }

    return b;
}

short Snd_ClampVolume_80126E28(short limit, short value)
{
    short result = value;

    if (value & 0x8000) {
        value = -value;
        result = value;

        if (value > limit)
            result = limit;
        result |= 0x8000;
    } else {
        if (limit < value)
            result = limit;
    }

    return result;
}

s16 Snd_ApplyVolScale_80126E88(u16 vol, s32 scale) {
    s32 a;
    s32 b;
    s32 prod;
    s16 result;

    if (vol & 0x8000) {
        b = (vol & 0x7F) << 7;
        a = scale & 0x7FFF;
    } else {
        a = vol;
        b = scale & 0x7FFF;
    }

    prod = a * b;
    a = prod >> 12;
    result = a;

    if (scale & 0x8000) {
        result = 0x7FFF - a;
    }

    return result;
}

s16 Snd_StartSpuDma_80126ED8(u8 dir, u32 addr, u32 size, u32 spuAddr) {
    u32 v = 0;
    SndCtl *st = &D_80170F00_sndCtl;
    u16 ctl;
    u32 dpcr;
    s32 chcr;
    s16 n;

    if (dir != 0) {
        ctl = 0x70;
        dpcr = 0x22000000;
        // the repeated copy keeps v's 0 in a saved register (chcr copies it rather
        // than loading 0); needed for the byte match
        chcr = v;
        chcr = v;
    } else {
        ctl = 0x60;
        dpcr = 0x20000000;
        chcr = 1;
    }

    v = D_8016F3F4_spuRegs->ctrl;
    D_8016F3F4_spuRegs->xferAddr = spuAddr >> 3;
    st->dmaBusy = 1;
    v &= 0xFFCF;
    v |= ctl;
    Snd_SpinDelay_80123490(1);
    D_8016F3F4_spuRegs->ctrl = v;
    Snd_SpinDelay_80123490(1);
    *D_8016F3D0_spuDelayReg = (*D_8016F3D0_spuDelayReg & 0xF0FFFFFF) | dpcr;
    Snd_SpinDelay_80123490(1);
    *D_8016F3C0_spuDmaMadr = addr;
    n = size & 0x3F;
    n = (size >> 6) + (n != 0);
    *D_8016F3C4_spuDmaBcr = (n << 16) | 0x10;
    v = chcr | 0x01000200;
    *D_8016F3C8_spuDmaChcr = v;
    return n;
}

s32 Snd_TickLock_80127004(s32 lock) {
    if (lock < 2) {
        D_80135B60_sndTickLock = lock;
    }

    return D_80135B60_sndTickLock;
}

// Unprototyped: Snd_PlaySE, Snd_PlaySEEx, Snd_StopSE and Sound_StopAllSE call it with no argument,
// Snd_SetSEVolScale and Snd_SetSEPitchScale_80129284 pass one it ignores.
s32 Snd_WaitTickIdle_80127024() {
    u32 i;

    i = 0;

    while (Snd_TickLock_80127004(2) != 0) {
        if (i > 0x89CFFU) {
            return 1;
        }

        i++;
    }

    return 0;
}

// ---- Init, shutdown, the transfer queue and banks ------------------------

void Snd_Init_80127078(void) {
    SndCtl *ctrl = &D_80170F00_sndCtl;
    volatile u16 *spu = (volatile u16 *)PSX_IO(0x1F801C00);
    Bytes16 buf = D_80100C54_spuDummyBlock;
    u16 i;
    u16 j;

    for (i = 0; i < 0x100; i++) {
        spu[i] = 0;
    }

    D_8016F3F4_spuRegs = (SpuRegs *)PSX_IO(0x1F801C00);
    D_8016F3C0_spuDmaMadr = (u32 *)PSX_IO(0x1F8010C0);
    D_8016F3C4_spuDmaBcr = (u32 *)PSX_IO(0x1F8010C4);
    D_8016F3C8_spuDmaChcr = (u32 *)PSX_IO(0x1F8010C8);
    D_8016F3CC_dmaDpcr = (volatile u32 *)PSX_IO(0x1F8010F0);
    D_8016F3D0_spuDelayReg = (u32 *)PSX_IO(0x1F801014);
    D_8016F3F4_spuRegs->xferCtrl = 4;
    EnterCriticalSection();
    Snd_SetDmaCallback_8012637C(Snd_DmaDoneCallback_801263A0);
    ctrl->spuEvent = (s32)OpenEvent(HwSPU, EvSpCOMP, EvMdNOINTR, 0);
    EnableEvent((void *)ctrl->spuEvent);
    ExitCriticalSection();
    *D_8016F3CC_dmaDpcr |= 0xB0000;
    ctrl->seVoiceMax = 8;
    ctrl->voices = 0;
    ctrl->seVoices = 0;
    ctrl->rate = 0x3C;
    D_8016F3F4_spuRegs->ctrl = 0xC000;
    Snd_SpinDelay_80123490(2);
    Snd_QueueSpuWrite_801274E4(PTOI(u32, &buf), 0x1010, 0x10);

    while (Snd_GetDmaBusy_801276D8() != 0) {
    }

    for (i = 0; i < 0x18; i++) {
        D_8016F3F4_spuRegs->voice[i].volL = 0;
        D_8016F3F4_spuRegs->voice[i].volR = 0;
        D_8016F3F4_spuRegs->voice[i].pitch = 0x1000;
        D_8016F3F4_spuRegs->voice[i].addr = 0x1010;
        D_8016F3F4_spuRegs->voice[i].adsr1 = 0;
        D_8016F3F4_spuRegs->voice[i].adsr2 = 0;
    }

    D_8016F3F4_spuRegs->keyOnLo = 0xFFFF;
    D_8016F3F4_spuRegs->keyOnHi = 0xFF;
    Snd_SpinDelay_80123490(4);
    D_8016F3F4_spuRegs->keyOffLo = 0xFFFF;
    D_8016F3F4_spuRegs->keyOffHi = 0xFF;

    for (i = 0; i < 0x18; i++) {
        for (j = 0; j < 0x32; j++) {
            D_8016E370_sndVoices.w[i][j] = 0;
        }
    }

    for (i = 0; i < 0x7F; i++) {
        for (j = 0; j < 3; j++) {
            D_8016ED00_sndBanks.w[i][j] = 0;
        }
    }

    for (i = 0; i < 0x18; i++) {
        D_8016E370_sndVoices.w[i][0x27] = 0x78;
    }
}

void Snd_Shutdown_801273A4(void) {
    SndCtl *p = &D_80170F00_sndCtl;
    s16 i;
    s16 j;

    *(s32 *)&D_8016F3F4_spuRegs->keyOffLo = 0;
    *(s32 *)&D_8016F3F4_spuRegs->reverbVolL = 0;
    *(s32 *)&D_8016F3F4_spuRegs->mainVolL = 0;
    D_8016F3F4_spuRegs->ctrl = 0;
    D_8016F3F4_spuRegs->xferCtrl = 0;
    EnterCriticalSection();
    CloseEvent(p->spuEvent);
    ExitCriticalSection();

    for (j = 0; j < 0x18; j++) {
        for (i = 0; i < 0x32; i++) {
            D_8016E370_sndVoices.w[j][i] = 0;
        }
    }

    for (j = 0; j < 0x7F; j++) {
        for (i = 0; i < 3; i++) {
            D_8016ED00_sndBanks.w[j][i] = 0;
        }
    }
}

s16 Snd_QueueSpuWrite_801274E4(u32 src, u32 spu, u32 size) {
    SndCtl *ctrl = &D_80170F00_sndCtl;
    s16 ret;

    if (spu > 0x80000 || size > 0x80000 || (src & 3)) {
        goto fail;
    }

    if (ctrl->dmaBusy != 0) {
        if (++ctrl->dmaQueued <= 0x20) {
            D_8016F300_sndDmaQueue.x[ctrl->dmaQueued - 1].addr = src;
            D_8016F300_sndDmaQueue.x[ctrl->dmaQueued - 1].size = size;
            D_8016F300_sndDmaQueue.x[ctrl->dmaQueued - 1].spu = spu;
            ret = 0;
            goto end;
        }

        ctrl->dmaQueued--;
        goto fail;
    }

    Snd_StartSpuDma_80126ED8(0, src, size, spu);
    ret = 1;
    // one shared fail block and exit; if/else or early returns lay the blocks out
    // differently -- the gotos are needed for the byte match
    goto end;
fail:
    ret = -1;
end:
    return ret;
}

s16 Snd_QueueSpuRead_801275E0(u32 spu, u32 dst, u32 size) {
    SndCtl *ctrl = &D_80170F00_sndCtl;
    s16 ret;

    if (spu > 0x80000 || size > 0x80000) {
        goto fail;
    }

    if (ctrl->dmaBusy != 0) {
        if (++ctrl->dmaQueued <= 0x20) {
            D_8016F300_sndDmaQueue.x[ctrl->dmaQueued - 1].addr = dst;
            D_8016F300_sndDmaQueue.x[ctrl->dmaQueued - 1].size = size | 0x80000000;
            D_8016F300_sndDmaQueue.x[ctrl->dmaQueued - 1].spu = spu;
            ret = 0;
            goto end;
        }

        ctrl->dmaQueued--;
        goto fail;
    }

    Snd_StartSpuDma_80126ED8(1, dst, size, spu);
    ret = 1;
    // one shared fail block and exit; if/else or early returns lay the blocks out
    // differently -- the gotos are needed for the byte match
    goto end;
fail:
    ret = -1;
end:
    return ret;
}

s16 Snd_GetDmaBusy_801276D8(void) {
    return D_80170F1C_sndDmaBusy;
}

void Snd_SetDmaQueueCallback_801276E8(s32 callback) {
    SndCtl *p = &D_80170F00_sndCtl;

    if (callback == 0) {
        p->dmaCallbackOn = 0;
    } else {
        D_80170EF8_sndDmaCallback = (void (*)(void))callback;
        p->dmaCallbackOn = 1;
    }
}

s16 Snd_OpenBank_80127710(u32 src, SndBankHdr *hdr, u32 spuAddr) {
    SndCtl *p = &D_80170F00_sndCtl;
    u32 sampleSize;
    s32 i;
    s32 ret;

    if (!(src & 3) && !(PTOI(u32, hdr)& 3) && spuAddr <= 0x80000 && !(spuAddr & 0xF)) {
        sampleSize = hdr->sampleSize;

        if (hdr->magic == 0x64685353) {
            if (p->dmaBusy != 0) {
                if (++p->dmaQueued <= 0x20) {
                    D_8016F300_sndDmaQueue.x[p->dmaQueued - 1].addr = src;
                    D_8016F300_sndDmaQueue.x[p->dmaQueued - 1].size = sampleSize;
                    D_8016F300_sndDmaQueue.x[p->dmaQueued - 1].spu = spuAddr;
                } else {
                    p->dmaQueued--;
                    ret = -1;
                    // goto end skips the bank claim to the shared return; a return -1 here changes the code; needed for the byte match
                    goto end;
                }
            } else if (sampleSize != 0) {
                Snd_StartSpuDma_80126ED8(0, src, sampleSize, spuAddr);
            } else {
                p->dmaBusy = 0;
            }

            for (i = 0; (u8)i < 0x7F; i++) {
                if (D_8016ED00_sndBanks.b[(u8)i].used == 0) {
                    D_8016ED00_sndBanks.b[(u8)i].used = 1;
                    D_8016ED00_sndBanks.b[(u8)i].hdr = hdr;
                    D_8016ED00_sndBanks.b[(u8)i].spuAddr = spuAddr >> 3;
                    break;
                }
            }

            ret = i & 0xFF;
        } else {
            ret = -1;
        }
    } else {
        ret = -1;
    }
end:
    return ret;
}

s16 Snd_IsDmaBusy_801278B8(void) {
    return Snd_GetDmaBusy_801276D8();
}

s32 Snd_CloseBank_801278DC(s16 bank) {
    s16 i;

    if (((bank & 0xFF80) == 0) && (D_8016ED00_sndBanks.b[bank].used == 1)) {
        for (i = 0; i < 0x18; i++) {
            if ((D_8016E370_sndVoices.v[i].active == 1) && (D_8016E370_sndVoices.v[i].bank == bank)) {
                return -1;
            }
        }

        D_8016ED00_sndBanks.b[bank].used = 0;
        D_8016ED00_sndBanks.b[bank].hdr = 0;
        D_8016ED00_sndBanks.b[bank].spuAddr = 0;
        return 0;
    }

    return -1;
}

s16 Snd_OpenSeq_801279C0(s16 id, u8 *data) {
    SndSeq *p = D_8016F3F8_sndSeqs;
    s16 i;
    u8 j;
    u16 *h;

    // gotos: the shared fail/end exit and the found block placed inside the retry loop
    // set the block layout; early returns and structured loops move them, needed for the byte match
    if ((PTOI(s32, data)& 3) != 0) {
        goto fail;
    }

    i = -1;

    if (id & 0xFF80) {
        goto end;
    }

    if (*(s32 *)(data + offsetof(SndSeqFile, magic)) != 0x71735353) {
        goto end;
    }

    for (i = 0; i < 0x18; i++, p++) {
        if ((*(s32 *)&p->loaded & 0xFF00FF) == 0) {
            goto found;
        }
    }

    p -= 0x18;
    i = 0;
loop:
    if (p->loaded != 0) {
        goto next;
    }

    if (p->seActive == 0) {
        goto found;
    }

    if (p->seDone == 0) {
        goto next;
    }

    for (j = 0; j < 0x18; j++) {
        if (D_8016E370_sndVoices.v[j].seq == i && D_8016E370_sndVoices.v[j].sustain == 1) {
            goto next;
        }
    }
found:
    if (D_8016ED00_sndBanks.b[id].used == 0) {
        goto fail;
    }

    p->seActive = 0;
    p->sePlaying = 0;
    D_8016F3D4_sndSeqData = data;
    p->loaded = 1;
    p->wait = 0;
    p->data = data;
    p->pos = 0x110;
    p->status = D_8016F3D4_sndSeqData[offsetof(SndSeqFile, events)];
    p->data1 = D_8016F3D4_sndSeqData[p->pos + 1];
    p->data2 = D_8016F3D4_sndSeqData[p->pos + 2];
    p->runStatus = p->status;
    p->bank = id;

    for (j = 0; j < 0x10; j++) {
        D_8016F3D4_sndSeqData[j * sizeof(SndChannel) + offsetof(SndSeqFile, ch[0].outVol)] = (D_8016F3D4_sndSeqData[0] * D_8016F3D4_sndSeqData[j * sizeof(SndChannel) + offsetof(SndSeqFile, ch[0].volume)]) >> 8;
    }

    h = (u16 *)(data + offsetof(SndSeqFile, resolution));
    p->resolution = h[0];
    p->tempo = h[1];
    goto end;
next:
    i++;
    p++;

    if (i < 0x18) {
        goto loop;
    }
fail:
    i = -1;
end:
    return i;
}

s16 Snd_CloseSeq_80127BF4(s16 seq) {
    SndSeq *p;
    s16 ret;

    p = D_8016F3F8_sndSeqs;
    p += seq;
    if (p->playing != 0) {
        ret = -1;
    } else {
        p->loaded = 0;
        p->seActive = 0;
        ret = 0;
    }

    return ret;
}

// ---- Settings ------------------------------------------------------------

s16 Snd_SetSEVoiceLimit_80127C44(s16 limit) {
    SndCtl *p;
    u8 count;
    u8 i;
    s16 ret;

    ret = limit;
    count = 0;
    p = &D_80170F00_sndCtl;

    if (limit < 0x19) {
        for (i = 0; i < 0x18; i++) {
            if (D_8016E370_sndVoices.v[i].isSE != 0) {
                count++;
            }
        }

        if (count <= ret) {
            p->seVoiceMax = ret;
            ret = 0;
        } else {
            ret = -1;
        }
    } else {
        ret = -1;
    }

    return ret;
}

void Snd_SetReverbType_80127CE8(s16 type) {
    u16 *p = (u16 *)PSX_IO(0x1F801C00);
    s16 idx;
    u16 i;

    D_80170F30_sndReverbType = type;

    if (type != 0) {
        idx = type - 1;
        p[0xCD] = 0;
        p[0xCC] = 0;
        p[0xD5] |= 0x80;
        p[0xD1] = D_8013590C_sndReverbTable[idx * 33];

        for (i = 0; i < 32; i++) {
            p[0xE0 + i] = D_8013590C_sndReverbTable[idx * 33 + 1 + i];
        }
    } else {
        p[0xC5] = 0;
        p[0xC4] = 0;
        p[0xC3] = 0;
        p[0xC2] = 0;
        p[0xD5] &= 0xFF7F;
    }
}

void Snd_SetReverbDepth_80127DAC(s16 left, s16 right) {
    volatile SpuRegs *spu = (volatile SpuRegs *)PSX_IO(0x1F801C00);
    s16 l;
    s16 r;

    if (D_80170F00_sndCtl.reverbType != 0 && left < 0x80 && right < 0x80) {
        l = left << 8;
        r = right << 8;

        if (D_80170F00_sndCtl.mono != 0) {
            r = Snd_MaxVolume_80126E00((left << 8), (right << 8));
            l = r;
        }

        spu->reverbVolL = l;
        spu->reverbVolR = r;
    }
}

void Snd_SetReverbDelay_80127E3C(short value)
{
    volatile unsigned short *spu = (volatile unsigned short *)PSX_IO(0x1F801C00);
    int first;
    int second;

    if (D_80170F30_sndReverbType == SPU_REV_MODE_ECHO || D_80170F30_sndReverbType == SPU_REV_MODE_DELAY) {
        if (value < 128) {
            first = value * 0x2000 / 127;
            second = value * 0x1000 / 127;
            spu[0x1D4 / 2] = first - 1;
            spu[0x1D6 / 2] = second - 1;
            spu[0x1D8 / 2] = second + 5;
            spu[0x1E0 / 2] = second + 5;
            spu[0x1F4 / 2] = second + 4;
            spu[0x1F6 / 2] = second + 2;
        }
    }
}

void Snd_SetReverbFeedback_80127EE4(short value)
{
    volatile unsigned short *spu = (volatile unsigned short *)PSX_IO(0x1F801C00);

    if (D_80170F30_sndReverbType == SPU_REV_MODE_ECHO || D_80170F30_sndReverbType == SPU_REV_MODE_DELAY) {
        if (value < 128)
            spu[0x1CE / 2] = value * 0x8100 / 127;
    }
}

void Snd_SetMono_80127F4C(s16 on) {
    D_80170F32_sndMono = on;
}

void Snd_SetTickRate_80127F58(s16 mode) {
    SndCtl *p = &D_80170F00_sndCtl;

    switch (mode) {
    case 0:
        p->rate = 0x3C;
        break;
    case 1:
        p->rate = 0x32;
        break;
    }
}

s32 Snd_GetActiveMask_80127F94(s16 mode) {
    s32 mask = 0;
    u8 i;
    s32 bit;
    SndVoice *e;
    SndSeq *p = D_8016F3F8_sndSeqs;

    for (i = 0; i < 24U; i++, p++) {
        switch (mode) {
        case 0:
            e = &D_8016E370_sndVoices.v[i];
            bit = 0;

            if (e->isSE == 1) {
                bit = e->active == 1;
            }

            mask |= bit << i;
            break;
        case 1:
            e = &D_8016E370_sndVoices.v[i];
            bit = 0;

            if (e->isSE == 0) {
                bit = e->active == 1;
            }

            mask |= bit << i;
            break;
        case 2:
            mask |= p->seActive << i;
            break;
        }
    }

    return mask;
}

void Snd_SetMasterVolume_80128098(s32 l, s32 r) {
    s32 volL;
    s16 volR;

    if (l & 0x80) {
        volL = (l << 7) + 0x7FFF;
    } else {
        volL = l << 7;
    }

    if (r & 0x80) {
        volR = (r << 7) + 0x7FFF;
    } else {
        volR = r << 7;
    }

    D_8016F3F4_spuRegs->mainVolL = volL;
    D_8016F3F4_spuRegs->mainVolR = volR;
}

s16 Snd_SetSeqVolume_801280E0(s16 seq, s16 vol) {
    SndSeq *p = D_8016F3F8_sndSeqs;
    s16 ret;
    s16 i;

    if (seq < 0x18 && vol < 0x80) {
        p += seq;
        if (p->loaded != 0) {
            D_80170F48_sndCurData = p->data;
            ret = *D_80170F48_sndCurData;
            *D_80170F48_sndCurData = vol;
            D_80170F4C_sndChannel = (SndChannel *)(p->data + offsetof(SndSeqFile, ch));

            for (i = 0; i < 0x10; i++) {
                D_80170F4C_sndChannel->outVol = (D_80170F4C_sndChannel->volume * vol) >> 7;
                D_80170F4C_sndChannel++;
            }

            for (i = 0; i < 0x18; i++) {
                if (D_8016E370_sndVoices.v[i].active == 1 && D_8016E370_sndVoices.v[i].bank == p->bank &&
                    D_8016E370_sndVoices.v[i].isSE == 0 && D_8016E370_sndVoices.v[i].seq == seq) {
                    Snd_UpdateVoiceVolume_801265A0(i);
                }
            }
        } else {
            ret = -1;
        }
    } else {
        ret = -1;
    }

    return ret;
}

s16 Snd_FadeChannel_8012828C(s16 seq, s16 ch, s16 target, s16 len) {
    SndSeq *p = D_8016F3F8_sndSeqs;
    s16 ret;

    p += seq;
    if (p->loaded != 0) {
        ret = Snd_StartFade_80126A54(seq, len, ch, target);
    } else {
        ret = -1;
    }

    return ret;
}

s16 Snd_SetBankSEVolume_80128300(s16 id, s16 vol) {
    SndBank *e;
    SndBank *base;
    SndBankHdr *h;
    s32 off;
    u8 i;
    u16 t;
    s16 ret;

    base = D_8016ED00_sndBanks.b;
    e = &base[id];
    h = e->hdr;
    D_8016F3F0_sndBankHeader = h;

    if (e->used != 1) {
        // goto fail / end: the checks share one failure exit; early returns or an if/else lay the blocks out differently; needed for the byte match
        goto fail;
    }

    off = h->seProgOff;
    if (off == -1) {
        goto fail;
    }

    if (id & 0xFF80) {
        goto fail;
    }

    if (vol >= 0x80) {
        goto fail;
    }

    D_80170F48_sndCurData = (u8 *)e->hdr + off;
    ret = *D_80170F48_sndCurData;
    *D_80170F48_sndCurData = vol;
    D_80170F4C_sndChannel = ((SndSeData *)((u8 *)e->hdr + D_8016F3F0_sndBankHeader->seProgOff))->ch;

    for (i = 0; i < 0x18; i++) {
        D_80170F4C_sndChannel->outVol = (D_80170F4C_sndChannel->volume * vol) >> 7;
        D_80170F4C_sndChannel++;
    }

    for (i = 0; i < 0x18; i++) {
        t = D_8016E370_sndVoices.v[i].active;
        if (t == 1 && D_8016E370_sndVoices.v[i].isSE == t && D_8016E370_sndVoices.v[i].bank == id) {
            Snd_UpdateVoiceVolume_801265A0(i);
        }
    }

    goto end;
fail:
    ret = -1;
end:
    return ret;
}

s16 Snd_StartMasterFadeIn_801284A4(s16 len, s16 vol) {
    SndCtl *ctrl = &D_80170F00_sndCtl;
    s16 ret;

    if (len >= 0x100) {
        // goto fail / end: a shared failure exit; folding the len test into the if (as Snd_StartMasterFadeOut_80128544 does) changes the code; needed for the byte match
        goto fail;
    }

    ret = -1;

    if (vol < 0x80 && ctrl->fadeOut == 0) {
        Snd_SetMasterVolume_80128098(0, 0);
        ret = 0;
        ctrl->fadeIn = 1;
        ctrl->fadeLen = len;
        ctrl->fadeInVol = vol;
    }

    goto end;
fail:
    ret = -1;
end:
    return ret;
}

s16 Snd_StartMasterFadeOut_80128544(s16 len) {
    SndCtl *ctrl = &D_80170F00_sndCtl;
    s16 ret;

    ret = -1;

    if (len < 0x100 && ctrl->fadeIn == 0) {
        ctrl->fadeOut = 1;
        ctrl->fadeLen = len;
        ctrl->fadeOutL = D_8016F3F4_spuRegs->curVolL >> 8;
        ctrl->fadeOutR = D_8016F3F4_spuRegs->curVolR >> 8;
        ret = 0;
    }

    return ret;
}

void Snd_SetInputEnable_801285B0(s16 on, s16 cd) {
    if (on != 0) {
        if (cd != 0) {
            D_8016F3F4_spuRegs->ctrl |= 1;
        } else {
            D_8016F3F4_spuRegs->ctrl |= 2;
        }
    } else {
        if (cd != 0) {
            D_8016F3F4_spuRegs->ctrl &= ~1;
        } else {
            D_8016F3F4_spuRegs->ctrl &= ~2;
        }
    }
}

void Snd_SetInputReverb_8012863C(s16 on, s16 cd) {
    if (on != 0) {
        if (cd != 0) {
            D_8016F3F4_spuRegs->ctrl |= 4;
        } else {
            D_8016F3F4_spuRegs->ctrl |= 8;
        }
    } else {
        if (cd != 0) {
            D_8016F3F4_spuRegs->ctrl &= ~4;
        } else {
            D_8016F3F4_spuRegs->ctrl &= ~8;
        }
    }
}

void Snd_SetCDVolume_801286C8(s16 l, s16 r) {
    s16 volL;
    s16 volR;

    volL = l << 8;
    volR = r << 8;

    if (D_80170F32_sndMono != 0) {
        volR = Snd_MaxVolume_80126E00(l << 8, r << 8);
        volL = volR;
    }

    D_8016F3F4_spuRegs->cdVolL = volL;
    D_8016F3F4_spuRegs->cdVolR = volR;
}

void Snd_SetExtVolume_80128724(s16 l, s16 r) {
    s16 volL;
    s16 volR;

    volL = l << 8;
    volR = r << 8;

    if (D_80170F32_sndMono != 0) {
        volR = Snd_MaxVolume_80126E00(l << 8, r << 8);
        volL = volR;
    }

    D_8016F3F4_spuRegs->extVolL = volL;
    D_8016F3F4_spuRegs->extVolR = volR;
}

// ---- Sequence and sound-effect playback ----------------------------------

void Snd_PlaySeq_80128780(s16 seq) {
    SndSeq *p;
    SndBankHdr *hdr;
    u8 mode;
    s32 tmp;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    hdr = D_8016ED00_sndBanks.b[p->bank].hdr;
    D_8016F3F0_sndBankHeader = hdr;
    mode = p->loaded;
    if (mode == 1) {
        if (hdr->progOff != -1) {
            tmp = D_8016ED00_sndBanks.b[p->bank].used;
            if (tmp == mode) {
                p->playing = tmp;
                p->paused = 0;
            }
        }
    }

    p->stopped = 0;
}

void Snd_StopOrPauseSeq_80128820(s16 seq, s16 mode) {
    SndSeq *p;
    u8 flag;
    u8 i;
    SndVoice *v;

    flag = 0;
    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    D_8016F3F0_sndBankHeader = D_8016ED00_sndBanks.b[p->bank].hdr;
    if (p->loaded != 1 || D_8016F3F0_sndBankHeader->progOff == -1 || D_8016ED00_sndBanks.b[p->bank].used != 1) {
        return;
    }

    switch (mode) {
    case 1:
        flag = 1;
        p->pos = 0x110;
        p->playing = 0;
        p->stopped = 1;
        p->paused = 0;
        p->loopCount = 0;
        break;
    case 0:
        p->pos = 0x110;
        p->playing = 0;
        p->stopped = 1;
        p->paused = 0;
        p->loopCount = 0;
        break;
    case 2:
        if (p->playing) {
            p->playing = 0;
            p->paused = 1;
        } else {
            if (p->stopped == 1) {
                break;
            }

            p->playing = 1;
            p->paused = 0;
            return;
        }
        break;
    case 3:
        if (!p->playing) {
            if (p->stopped != 1) {
                p->playing = 1;
                p->paused = 0;
            }
        } else {
            p->playing = 0;
            p->paused = 1;
        }

        return;
    default:
        return;
    }

    for (i = 0; i < 24; i++) {
        v = &D_8016E370_sndVoices.v[i];
        if (v->seq == seq && v->isSE == 0) {
            v->released = 1;
            v->active = 0;
            v->bend = 0x40;
            v->vibOn = 0;
            v->vibDepth = 0;
            Snd_SetKeyOffBit_8012418C((u8)seq, i);

            if (flag) {
                { SpuVoiceRegs *a = &D_8016F3F4_spuRegs->voice[i]; a->adsr1 = 0; a->adsr2 = 0; }
            }
        }
    }

    D_80170F4C_sndChannel = (SndChannel *)p->data + 1;

    for (i = 0; i < 16; i++) {
        D_80170F4C_sndChannel->modulation = 0;
        D_80170F4C_sndChannel++;
    }

    D_8016F3F4_spuRegs->keyOffLo = p->keyOffLo;
    Snd_SpinDelay_80123490(2);
    D_8016F3F4_spuRegs->keyOffHi = p->keyOffHi;
    p->keyOffHi = 0;
    p->keyOffLo = 0;
}

s32 Snd_FadeInSeq_80128AE0(s16 seq, s16 time, s16 vol) {
    s32 idx;
    SndSeq *p;
    u8 *ptr;
    s16 ret;

    p = D_8016F3F8_sndSeqs;
    idx = seq;
    p = &p[idx];
    ptr = p->data;
    D_80170F48_sndCurData = ptr;
    // every path, -1 included, leaves through the one sign-extending `return ret`;
    // early returns lay the exits out differently -- the gotos are needed for the byte match
    if (time < 0x100) {
        if (vol < 0x80) {
            if (p->playing != 0) {
                if (p->playing != 1) {
                    ret = -1;
                    goto done;
                }

                if (*ptr >= vol) {
                    ret = -1;
                    goto done;
                }

                p->fadeStop = 0;
            } else {
                Snd_SetSeqVolume_801280E0(idx, 0);
                Snd_PlaySeq_80128780(idx);
                p->fadeStop = 0;
            }

            ret = Snd_StartFade_80126A54(seq, time, 0xFFFF, vol);
            goto done;
        }
    }

    ret = -1;
done:
    return ret;
}

s16 Snd_FadeSeqTo_80128BF8(s16 seq, s16 time, s16 vol) {
    SndSeq *p;
    s16 ret;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    if (time < 0x100 && vol < 0x80 && p->playing != 0) {
        if (vol == 0) {
            p->fadeStop = 1;
        }

        ret = Snd_StartFade_80126A54(seq, time, 0xFFFF, vol);
    } else {
        ret = -1;
    }

    return ret;
}

void Snd_SetTempo_80128C88(s16 seq, u16 tempo) {
    SndSeq *p;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];

    if (tempo <= 0x3C0) {
        p->tempo = tempo;
    }
}

s16 Snd_GetTempo_80128CC4(s16 seq) {
    SndSeq *p;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    return p->tempo;
}

s16 Snd_GetStatus_80128CF0(s16 seq) {
    SndSeq *p;
    SndCtl *ctrl;
    s16 r;
    s32 t;
    s16 u;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    r = p->playing;
    u = r;
    u |= p->paused << 1;
    r = u;
    ctrl = &D_80170F00_sndCtl;

    if (p->fading) {
        t = u;

        if (p->fadeStop == 0) {
            t |= 4;
        }

        r = t | (p->fadeStop << 3);
    }

    return r | (ctrl->fadeIn << 4) | (ctrl->fadeOut << 5);
}

s16 Snd_GetChannelProgram_80128D7C(s16 seq, s16 ch, s16 skip) {
    SndSeq *p;
    s16 ret;

    p = D_8016F3F8_sndSeqs;
    p = &p[seq];
    if (skip == 0 && p->loaded != 0 && ch >= 0 && ch < 0x10) {
        ret = ((u8 *)&((Bytes16 *)p->data)[ch])[offsetof(SndSeqFile, ch[0].program)];
        if (ret == 0xFF) {
            ret = -1;
        }
    } else {
        ret = -1;
    }

    return ret;
}

s32 Snd_PlaySE_80128DFC(s32 bank, s32 prog, s32 key) {
    s32 ret;

    if (Snd_WaitTickIdle_80127024() == 0) {
        ret = Snd_StartSE_801245F4(bank & 0xFF, prog & 0xFF, key & 0xFF);
    } else {
        ret = -1;
    }

    return ret;
}

s16 Snd_PlaySEEx_80128E5C(u8 rawId, u8 prog, u8 key, s16 volL, s16 volR, s16 pitch) {
    SndCtl *p = &D_80170F00_sndCtl;
    u8 id = rawId;

    if (Snd_WaitTickIdle_80127024() != 0) {
        return -1;
    }

    if (rawId & 0x80) {
        id = rawId & 0x7F;
        p->seReverb = 1;
    }

    p->seVolL = Snd_ClampVolume_80126E28(0x1000, volL);
    p->seVolR = Snd_ClampVolume_80126E28(0x1000, volR);
    p->sePitch = pitch;
    p->sePending = 1;
    return Snd_StartSE_801245F4(id, prog, key);
}

void Snd_StopSE_80128F40(s16 slot) {
    SndSeq *p = D_8016F3F8_sndSeqs;
    SndVoice *e;
    u8 i;

    if (Snd_WaitTickIdle_80127024() != 0) {
        return;
    }

    if ((slot & 0x7FFF) >= 0x18) {
        return;
    }

    if (slot >= 0x18) {
        return;
    }

    p += slot & 0x7FFF;
    if (p->seActive != 0) {
        p->wait = 0;
        p->sePlaying = 0;
        p->seActive = 0;
        p->seDone = 0;
        p->seLoop = 0;
        p->loopCount = 0;
        p->loopJump = 0;
    }

    for (i = 0; i < 0x18; i++) {
        e = &D_8016E370_sndVoices.v[i];
        if (e->isSE != 0 && (e->seq == slot || e->seq == (slot & 0x7FFF))) {
            if (slot & 0x8000) {
                D_8016F3F4_spuRegs->voice[i].adsr1 = 0;
                D_8016F3F4_spuRegs->voice[i].adsr2 = 0;
                e->active = 0;
            }

            e->released = 1;

            if (i < 0x10) {
                D_8016F3F4_spuRegs->keyOffLo = 1 << i;
            } else {
                D_8016F3F4_spuRegs->keyOffHi = 1 << (i - 0x10);
            }

            Snd_SpinDelay_80123490(2);
        }
    }
}

void Sound_StopAllSE_801290C0(s16 immediate) {
    SndSeq *p = D_8016F3F8_sndSeqs;
    u8 i;

    if (Snd_WaitTickIdle_80127024() != 0) {
        return;
    }

    for (i = 0; i < 0x18; i++, p++) {
        if (D_8016E370_sndVoices.v[i].isSE != 0) {
            D_8016E370_sndVoices.v[i].released = 1;

            if (immediate != 0) {
                D_8016F3F4_spuRegs->voice[i].adsr1 = 0;
                D_8016F3F4_spuRegs->voice[i].adsr2 = 0;
            }

            if (i < 0x10) {
                D_8016F3F4_spuRegs->keyOffLo = 1 << i;
            } else {
                D_8016F3F4_spuRegs->keyOffHi = 1 << (i - 0x10);
            }

            Snd_SpinDelay_80123490(2);
        }

        if (p->seActive != 0) {
            p->wait = 0;
            p->seActive = 0;
            p->sePlaying = 0;
            p->volScaleR = 0;
            p->volScaleL = 0;
            p->seScaled = 0;
            p->seDone = 0;
        }
    }
}

// Sound driver: sets per-sequence left/right volume scale (volScaleL/R, clamped by Snd_ClampVolume) once the tick is idle. The same file sets pitch scale at 0x80129284. MINI1 twin Snd_SetSEVolScale_80134D18, main twin Snd_SetSEVolScale_800A3650.
void Snd_SetSEVolScale_801291F8(s16 seq, s16 volL, s16 volR) {
    SndSeq *p;

    p = D_8016F3F8_sndSeqs;
    p += seq;

    if (Snd_WaitTickIdle_80127024(seq) == 0) {
        p->volScaleL = Snd_ClampVolume_80126E28(0x1000, volL);
        p->volScaleR = Snd_ClampVolume_80126E28(0x1000, volR);
        p->volScaleOn = 1;
    }
}

void Snd_SetSEPitchScale_80129284(s16 seq, s32 pitch) {
    SndSeq *p;

    p = D_8016F3F8_sndSeqs;
    p += seq;

    if (Snd_WaitTickIdle_80127024(seq) == 0) {
        p->pitchScale = pitch & 0x3FFF;
        p->pitchScaleOn = 1;
    }
}
