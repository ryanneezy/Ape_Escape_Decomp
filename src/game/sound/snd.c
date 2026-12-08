// snd.c: the sound driver: the per-tick sequencer and its note events, voice allocation, pitch, volume and pan,
// sound-effect lookup, the sequence events and controllers, the SPU transfer queue and fades, init and shutdown,
// banks and sequences, the settings, and the sequence and sound-effect playback calls, 0x8009BB70-0x800A373C, Snd_Tick
// .. Snd_SetSEPitchScale in address order. One of the developers' original files, recovered from the link layout:
// nop padding closes its text on both sides (1 word after cutscene.c's Cutscene_DrawBars_8009BAA8, 1 before
// Crt0_Start_800A3740); its rodata starts on a 16-byte boundary with jtbl_800A69A0, after 8 bytes of padding, and its
// data starts on a 16-byte boundary with D_800B3990_sndPitchTable, after 8 bytes of padding behind the last data of
// the file before (D_800B3980_trainingBits), and ends in 12 bytes of padding before 0x800B44F0. Inside, the data and small data
// the functions use interleave across every 16-byte-aligned start from Snd_LookupProgram to Snd_SetReverbType; the 6
// aligned starts after it (0x800A2380, 0x800A24C0, 0x800A2720, 0x800A2B50, 0x800A3100, 0x800A3650) have no data of
// their own to test, and nothing marks a boundary at any of them. func_800A0BEC (Snd_LerpU8) at 0x800A0BEC stays its
// own file: a frozen legacy source, tools/data/legacy_asm.json. It builds in two parts, because no single setting of
// this build reproduces the whole file: Snd_EvNoteOn, Snd_AllocSEVoice, Snd_CtlVibratoRate, Snd_CtlPortamento,
// Snd_CtlVolume, Snd_CtlPan, Snd_CtlDamper, Snd_CtlDataEntry, Snd_OpenSeq, Snd_SetTickRate (with
// Snd_GetActiveMask_800A23BC), Snd_SetBankSEVolume, Snd_StopOrPauseSeq and Sound_StopAllSE need -mhard-float, and with
// it for the whole file Snd_UpdateVoices and Snd_StopSE change; both parts use GCC 2.8.1 -O2 -G0 and GNU as. The file
// name is ours, from the Snd_ prefix; no string names it. These are declared below as this file's shipped code needs
// them, not from their headers.
#ifndef PSX_IO
#define PSX_IO(addr) (addr)
#endif

#define DECLARES_EnableEvent
#define DECLARES_Snd_LerpU8_800A0BEC
#include "ctx.h"
#include "sound.h"
#include "libsnd.h"
#include "libapi.h"

// Declared as returning void and taking argument 1 as void * (Sony's declaration in libapi.h: s32 EnableEvent(s32)):
// the shipped code in this file needs it.
extern void EnableEvent(void *);

// Declared as taking arg2 as u8 (the definition: u8 Snd_LerpU8_800A0BEC(u8 arg0, u8 arg1, s32 arg2, u8 arg3)): the
// shipped code in this file needs it.
extern u8 Snd_LerpU8_800A0BEC(u8, u8, u8, u8);

// A program record (D_800B4EA8_sndProgram): an 8-byte head, then its tones.
typedef struct SndProgram {
    u8 lastTone;                        // low 7 bits = last tone index; bit 7 clears singleTone; 0xFF = one tone picked by key - program[6] (Snd_EvNoteOn)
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

// A queued SPU transfer (D_800E1840_sndDmaQueue): RAM address, size (bit 31 = read back from the SPU), SPU address.
typedef struct SndDmaXfer {
    u32 addr;
    u32 size;
    u32 spu;
} SndDmaXfer;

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

void Snd_EvSENoteOn_8009C0DC(u8 seq);
void Snd_EvNoteOn_8009C85C(u8 seq);
void Snd_UpdateVoices_8009CEF8(void);
void Snd_SpinDelay_8009D87C(int count);
SndBankHdr *Snd_SelectSlot_8009D8A8(u32 seq);
u8 Snd_LookupProgram_8009D950(u8 ch);
u8 Snd_AllocVoice_8009DB94(void);
u8 Snd_AllocSEVoice_8009DD80(u8 group, u8 priority);
u8 Snd_SENoteOff_8009E204(u8 seq);
u8 Snd_EvNoteOff_8009E3BC(u8 seq);
void Snd_SetKeyOnBit_8009E514(u8 seq, u8 voice);
void Snd_SetNoiseBit_8009E570(s32 seq, u32 voice);
void Snd_SetKeyOffBit_8009E5B8(u8 seq, u8 voice);
s32 Snd_ToneKeyInRange_8009E614(s32 lastTone, u8 tone, u8 key);
u16 Snd_CalcPitch_8009E674(u8 root, u8 note, s8 fine, u8 pb, u8 range);
u16 Snd_CalcNoteVolume_8009E794(u8 seq, u8 pan, u8 side);
u8 Snd_CalcPan_8009E864(s32 mode, s32 toneIdx);
void Snd_EvEndOfTrack_8009EB8C(u8 seq);
void Snd_EvTempo_8009EC64(u8 index);
void Snd_EvProgramChange_8009ECB0(u8 seq);
void Snd_CtlModulation_8009ED28(u8 seq);
void Snd_CtlVibratoRate_8009EF08(u8 seq);
void Snd_CtlPortamento_8009F140(u8 seq);
void Snd_CtlVolume_8009F2F8(u8 seq);
void Snd_CtlPan_8009F648(u8 seq);
void Snd_CtlDamper_8009F988(u8 seq);
void Snd_CtlSELoop_8009FB08(s32 seq);
void Snd_CtlDataEntry_8009FBE8(u8 seq);
void Snd_CtlNrpnLsb_8009FF94(s32 seq);
void Snd_CtlNrpnMsb_800A0018(u8 seq);
void Snd_EvPitchBend_800A0130(u8 seq);
void Snd_ReadDeltaTime_800A029C(u8 seq);
s32 Snd_ReadEvent_800A049C(u8 seq);
void Snd_FreeVoices_800A056C(void);
s16 Snd_VoiceSpuVolume_800A0B44(u16 voice, u16 side);
void Snd_StepFades_800A0C44(u8 seq);
void Snd_StepMasterFade_800A0F64(void);
void Snd_SetChannelVolume_800A10F8(s16 seq, s16 ch, s16 vol);
short Snd_MaxVolume_800A1254(short a, short b);
s16 Snd_ApplyVolScale_800A12DC(u16 vol, s32 scale);
s16 Snd_StartSpuDma_800A132C(u8 dir, u32 addr, u32 size, u32 spuAddr);
s32 Snd_TickLock_800A1458(s32 lock);
void Snd_SetReverbDelay_800A2264(short value);
void Snd_SetReverbFeedback_800A230C(short value);

// ---- The tick and note-on events -----------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
SndSeq D_800F5B80_sndSeqs[24];
SndCtl D_800F7680_sndCtl;
extern SpuRegs *D_800E1934_spuRegs;
extern u8 *D_800E1914_sndSeqData;
SndChannel *D_800B4EA0_sndChannel = 0;
extern SndVoices D_800E08B0_sndVoices;
u8 *D_800B4EA8_sndProgram = 0;
SndTone *D_800B4EB0_sndTone = 0;
extern u8 *D_800E1920_sndVelocityTable;
u8 D_800B4250_panTable[][2] = {
    { 128, 0 }, { 128, 8 }, { 128, 16 }, { 128, 24 }, { 128, 32 }, { 128, 40 }, { 128, 48 }, { 128, 56 },
    { 128, 64 }, { 128, 72 }, { 128, 80 }, { 128, 88 }, { 128, 96 }, { 128, 104 }, { 128, 112 }, { 120, 120 },
    { 120, 120 }, { 112, 128 }, { 104, 128 }, { 96, 128 }, { 88, 128 }, { 80, 128 }, { 72, 128 }, { 64, 128 },
    { 56, 128 }, { 48, 128 }, { 40, 128 }, { 32, 128 }, { 24, 128 }, { 16, 128 }, { 8, 128 }, { 0, 128 },
};
SndBanks D_800E1240_sndBanks;
extern u16 *D_800E1924_sndVibWaveIndex;
extern u8 *D_800E1928_sndVibWaveData;
extern SndBankHdr *D_800F7688_sndBank[];
extern SndBankHdr *D_800E1930_sndBankHeader;
extern u16 *D_800E1918_sndProgramTable;
extern u8 *D_800E191C_sndProgramTableCopy[];
u8 *D_800B4EA4_sndCurData = 0;
u16 D_800B3990_sndPitchTable[] = {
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
u8 D_800B3E50_sndPanCurve[] = {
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
extern u16 *D_800E192C_sndSEMap;
SndDmaQueue D_800E1840_sndDmaQueue;
extern void (*D_800B4EAC_sndDmaCallback)(void);
u8 D_800B44E2_sndMasterFadeCount = 0;
extern u32 *D_800E1910_spuDelayReg;
extern u32 *D_800E1900_spuDmaMadr;
extern u32 *D_800E1904_spuDmaBcr;
extern u32 *D_800E1908_spuDmaChcr;
extern volatile u32 *D_800E190C_dmaDpcr;
s32 D_800B44E4_sndTickLock = 0;
// 16 bytes of 0x07 (shift 7; flags 7 = loop start/end/repeat); Snd_Init uploads it to SPU address 0x1010
Bytes16 D_800A6B80_spuDummyBlock = { { 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7 } };
extern s16 D_800F769C_sndDmaBusy;
extern u16 D_800F76B0_sndReverbType;
extern u16 D_800F76B2_sndMono;
u16 D_800B4290_sndReverbTable[] = {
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

void Snd_Tick_8009BB70(void) {
    SndSeq *p;
    SndCtl *c;

    p = D_800F5B80_sndSeqs;
    c = &D_800F7680_sndCtl;
    Snd_TickLock_800A1458(1);
    Snd_FreeVoices_800A056C();

    for (c->curSeq = 0; c->curSeq < 0x18; c->curSeq++, p++) {
        if (p->playing == 1 || p->sePlaying == 1) {
            Snd_SelectSlot_8009D8A8(c->curSeq);

            while (p->wait == 0) {
                Snd_ReadEvent_800A049C(c->curSeq);

                if (Snd_LookupProgram_8009D950(c->curSeq) == 0) {
                    p->pos += 3;
                    c->eventOk = 0;
                } else {
                    c->eventOk = 1;

                    switch (p->status & 0xF0) {
                    case 0xF0:
                        switch (p->data1) {
                        case 0x2F:
                            Snd_EvEndOfTrack_8009EB8C(c->curSeq);
                            // goto out leaves the event loop from inside the switch; a stop flag in the loop test changes the code; needed for the byte match
                            goto out;
                        case 0x51:
                            Snd_EvTempo_8009EC64(c->curSeq);
                            break;
                        }
                        break;
                    case 0xC0:
                        Snd_EvProgramChange_8009ECB0(c->curSeq);
                        break;
                    case 0xB0:
                        switch (p->data1) {
                        case 1:
                            Snd_CtlModulation_8009ED28(c->curSeq);
                            break;
                        case 2:
                            Snd_CtlVibratoRate_8009EF08(c->curSeq);
                            break;
                        case 6:
                            Snd_CtlDataEntry_8009FBE8(c->curSeq);
                            break;
                        case 7:
                            Snd_CtlVolume_8009F2F8(c->curSeq);
                            break;
                        case 10:
                            if (c->mono != 0) {
                                if (p->playing != 0) {
                                    D_800B4EA0_sndChannel->pan = D_800E1914_sndSeqData[p->pos + 2];
                                    p->pos += 3;
                                } else {
                                    p->pos += 6;
                                }
                            } else {
                                Snd_CtlPan_8009F648(c->curSeq);
                            }
                            break;
                        case 64:
                            Snd_CtlDamper_8009F988(c->curSeq);
                            break;
                        case 65:
                            Snd_CtlPortamento_8009F140(c->curSeq);
                            break;
                        case 96:
                            Snd_CtlSELoop_8009FB08(c->curSeq);
                            Snd_ReadDeltaTime_800A029C(c->curSeq);
                            goto out;
                        case 98:
                            Snd_CtlNrpnLsb_8009FF94(c->curSeq);
                            break;
                        case 99:
                            Snd_CtlNrpnMsb_800A0018(c->curSeq);
                            break;
                        }
                        break;
                    case 0xE0:
                        Snd_EvPitchBend_800A0130(c->curSeq);
                        break;
                    case 0x80:
                        Snd_EvNoteOff_8009E3BC(c->curSeq);
                        break;
                    case 0xA0:
                        Snd_EvSENoteOn_8009C0DC(c->curSeq);
                        break;
                    case 0x90:
                        Snd_EvNoteOn_8009C85C(c->curSeq);
                        break;
                    }
                }

                Snd_ReadDeltaTime_800A029C(c->curSeq);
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

        Snd_StepFades_800A0C44(c->curSeq);
    }

    D_800E1934_spuRegs->noiseOnLo = c->noiseOnLo;
    D_800E1934_spuRegs->noiseOnHi = c->noiseOnHi;
    D_800E1934_spuRegs->reverbOnLo = c->reverbOnLo;
    D_800E1934_spuRegs->reverbOnHi = c->reverbOnHi;

    if (c->keyOffLo + c->keyOffHi != 0) {
        D_800E1934_spuRegs->keyOffLo = c->keyOffLo;
        D_800E1934_spuRegs->keyOffHi = c->keyOffHi;
        Snd_SpinDelay_8009D87C(2);
    }

    if (c->keyOnLo + c->keyOnHi != 0) {
        D_800E1934_spuRegs->keyOnLo = c->keyOnLo;
        D_800E1934_spuRegs->keyOnHi = c->keyOnHi;
    }

    c->keyOnHi = 0;
    c->keyOnLo = 0;
    c->keyOffHi = 0;
    c->keyOffLo = 0;
    Snd_UpdateVoices_8009CEF8();
    Snd_StepMasterFade_800A0F64();
    Snd_TickLock_800A1458(0);
}

static inline void setvol(s16 val, s16 ch) {
    SpuVoiceRegs *o = &D_800E1934_spuRegs->voice[ch];
    o->pitch = val;
}

void Snd_EvSENoteOn_8009C0DC(u8 seq) {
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

    c = D_800F5B80_sndSeqs;
    c += seq;
    g = &D_800F7680_sndCtl;

    if (c->data2 == 0) {
        Snd_SENoteOff_8009E204(seq);
        return;
    }

    n = c->data1 - D_800B4EA8_sndProgram[6];
    d = n;
    if (d < 0) {
        return;
    }

    D_800B4EB0_sndTone += d;
    D_800B4EA0_sndChannel->bend = 0x40;
    id = Snd_AllocSEVoice_8009DD80(D_800B4EB0_sndTone->keyLo, D_800B4EB0_sndTone->keyHi);
    if (id == 0xFF) {
        c->pos += 4;
        g->eventOk = 0;
        return;
    }

    if (D_800B4EB0_sndTone->flags & SNDTONE_SUSTAIN) {
        D_800E08B0_sndVoices.v[id].released = 0;
        D_800E08B0_sndVoices.v[id].sustain = 1;
    } else {
        D_800E08B0_sndVoices.v[id].released = 1;
        D_800E08B0_sndVoices.v[id].sustain = 0;
    }

    {
        SndVoice *vb = D_800E08B0_sndVoices.v;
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
    v->sePriority = D_800B4EB0_sndTone->keyHi;
    v->seGroup = D_800B4EB0_sndTone->keyLo;
    v->bank = c->bank;
    v->seProg = c->seProg;
    v->seKey = c->seKey;
    v->volChan = D_800B4EA0_sndChannel->outVol;
    v->volProg = D_800B4EA8_sndProgram[1];
    v->volVel = D_800E1920_sndVelocityTable[c->data2 + 2];
    v->volTone = D_800B4EB0_sndTone->volume;
    v->panL = D_800B4250_panTable[Snd_CalcPan_8009E864(4, 0) >> 2][0];
    v->panR = D_800B4250_panTable[Snd_CalcPan_8009E864(4, 0) >> 2][1];
    q = D_800B4EA0_sndChannel;
    p = D_800B4EB0_sndTone;
    v->chanVolume = q->volume;
    v->fine = p->fine;
    v->bend = q->bend;
    v->bendRange = p->bendRange;
    v->vibRate = q->vibRate;
    v->tag = c->data3;
    v->root = p->root;
    v->portaOn = 0;
    v->volMode = D_800B4EB0_sndTone->volMode;
    v->pan = D_800B4EB0_sndTone->pan;
    v->pitchNote = 0x78;
    v->portaLeft = 0;
    g->voices += g->voices < 0x18;

    if (D_800B4EB0_sndTone->flags & SNDTONE_VIBRATO) {
        if (D_800B4EB0_sndTone->flags & SNDTONE_PROG_VIB_WAVE) {
            v->vibWave = D_800B4EA8_sndProgram[5];
        } else {
            v->vibWave = D_800B4EB0_sndTone->vibWave;
        }

        D_800E08B0_sndVoices.v[id].vibOn = 1;
        D_800E08B0_sndVoices.v[id].vibDepth = 0x7F;
    } else {
        v->vibOn = 0;
    }

    a = Snd_CalcNoteVolume_8009E794(seq, Snd_CalcPan_8009E864(4, 0), 0);
    b = Snd_CalcNoteVolume_8009E794(seq, Snd_CalcPan_8009E864(4, 0), 1);

    if (D_800B4EB0_sndTone->flags & SNDTONE_PROG_BEND_RANGE) {
        t = D_800B4EA8_sndProgram[4];
    } else {
        t = D_800B4EB0_sndTone->bendRange;
    }

    if (c->seScaled) {
        s16 ch = id;
        s32 m = Snd_CalcPitch_8009E674(D_800B4EB0_sndTone->root, c->data1, D_800B4EB0_sndTone->fine, D_800B4EA0_sndChannel->bend, t) * c->pitchScale;
        SpuVoiceRegs *o2 = &D_800E1934_spuRegs->voice[ch];

        o2->pitch = m >> 12;
        l = Snd_ApplyVolScale_800A12DC(a, c->volScaleL);
        r = Snd_ApplyVolScale_800A12DC(b, c->volScaleR);
        D_800E08B0_sndVoices.v[id].useScale = 1;
    } else {
        setvol(Snd_CalcPitch_8009E674(D_800B4EB0_sndTone->root, c->data1, D_800B4EB0_sndTone->fine, D_800B4EA0_sndChannel->bend, t), id);
        l = Snd_ApplyVolScale_800A12DC(a, 0x1000);
        r = Snd_ApplyVolScale_800A12DC(b, 0x1000);
        D_800E08B0_sndVoices.v[id].useScale = 0;
    }

    if (g->mono) {
        l = r = Snd_MaxVolume_800A1254(l, r);
    }

    o = &D_800E1934_spuRegs->voice[id];
    k = id;
    o->volL = l;
    o->volR = r;
    o->addr = D_800B4EB0_sndTone->addr + D_800E1240_sndBanks.b[c->bank].spuAddr;
    o->adsr1 = D_800B4EB0_sndTone->adsr1;
    o->adsr2 = D_800B4EB0_sndTone->adsr2;
    Snd_SetKeyOnBit_8009E514(seq, id);

    if (c->seReverb) {
        if (k < 0x10) {
            g->reverbOnLo |= 1 << k;
        } else {
            g->reverbOnHi |= 1 << (k - 0x10);
        }
    } else if (D_800B4EB0_sndTone->flags & SNDTONE_REVERB) {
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

    if (D_800B4EB0_sndTone->flags & SNDTONE_NOISE) {
        Snd_SetNoiseBit_8009E570(seq, id);
        D_800E1934_spuRegs->ctrl = (D_800E1934_spuRegs->ctrl & 0xC0FF) | (D_800B4EB0_sndTone->root << 8);
    } else {
        if (id < 0x10) {
            g->noiseOnLo &= ~(1 << id);
        } else {
            g->noiseOnHi &= ~(1 << (id - 0x10));
        }
    }

    D_800B4EB0_sndTone -= n;
    c->pos += 4;
}

void Snd_EvNoteOn_8009C85C(u8 seq) {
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

    c = D_800F5B80_sndSeqs;
    c += seq;
    g = &D_800F7680_sndCtl;

    if (c->data2 == 0) {
        Snd_EvNoteOff_8009E3BC(seq);
        return;
    }

    if (D_800B4EA0_sndChannel->volume != 0) {
        m = D_800B4EA8_sndProgram[0];
        if (m == 0xFF) {
            c->toneLo = c->toneHi = c->data1 - D_800B4EA8_sndProgram[6];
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
            if ((u8)Snd_ToneKeyInRange_8009E614(D_800B4EA8_sndProgram[0], i, c->data1) == 0) {
                continue;
            }

            id = Snd_AllocVoice_8009DB94();
            if (id == 0xFF) {
                break;
            }

            D_800B4EB0_sndTone += i;
            if (D_800B4EB0_sndTone->flags & SNDTONE_SUSTAIN) {
                D_800E08B0_sndVoices.v[id].released = 0;
                D_800E08B0_sndVoices.v[id].sustain = 1;
            } else {
                D_800E08B0_sndVoices.v[id].released = 1;
                D_800E08B0_sndVoices.v[id].sustain = 0;
            }

            v = &D_800E08B0_sndVoices.v[id];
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
            v->volChan = D_800B4EA0_sndChannel->outVol;
            v->volProg = D_800B4EA8_sndProgram[1];
            v->volVel = D_800E1920_sndVelocityTable[c->data2 + 2];
            v->volTone = D_800B4EB0_sndTone->volume;
            v->panL = D_800B4250_panTable[Snd_CalcPan_8009E864(0, 0) >> 2][0];
            v->panR = D_800B4250_panTable[Snd_CalcPan_8009E864(0, 0) >> 2][1];
            q = D_800B4EA0_sndChannel;
            p = D_800B4EB0_sndTone;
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

            if ((D_800B4EB0_sndTone->flags & SNDTONE_VIBRATO) && D_800B4EA0_sndChannel->modulation) {
                if (D_800B4EB0_sndTone->flags & SNDTONE_PROG_VIB_WAVE) {
                    v->vibWave = D_800B4EA8_sndProgram[5];
                } else {
                    v->vibWave = D_800B4EB0_sndTone->vibWave;
                }

                D_800E08B0_sndVoices.v[id].vibOn = 1;
                D_800E08B0_sndVoices.v[id].vibDepth = D_800B4EA0_sndChannel->modulation;
            } else {
                D_800E08B0_sndVoices.v[id].vibOn = 0;
                D_800E08B0_sndVoices.v[id].vibDepth = 0;
            }

            if (D_800B4EB0_sndTone->flags & SNDTONE_PROG_BEND_RANGE) {
                t = D_800B4EA8_sndProgram[4];
            } else {
                t = D_800B4EB0_sndTone->bendRange;
            }

            // Snd_CalcPitch called with int arguments and an s16 result, as the bytes show
            setvol(((s16 (*)(s32, s32, s32, s32, s32))Snd_CalcPitch_8009E674)(D_800B4EB0_sndTone->root, c->data1, (s8)D_800B4EB0_sndTone->fine, D_800B4EA0_sndChannel->bend, t), id);
            l = Snd_CalcNoteVolume_8009E794(seq, Snd_CalcPan_8009E864(0, 0), 0);
            r = Snd_CalcNoteVolume_8009E794(seq, Snd_CalcPan_8009E864(0, 0), 1);

            if (g->mono) {
                l = r = Snd_MaxVolume_800A1254(l, r);
            }

            k = id;
            o = &D_800E1934_spuRegs->voice[k];
            o->volL = l;
            o->volR = r;
            o->addr = D_800B4EB0_sndTone->addr + D_800E1240_sndBanks.b[c->bank].spuAddr;
            o->adsr1 = D_800B4EB0_sndTone->adsr1;
            o->adsr2 = D_800B4EB0_sndTone->adsr2;
            Snd_SetKeyOnBit_8009E514(seq, id);

            if (D_800B4EB0_sndTone->flags & SNDTONE_REVERB) {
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
            D_800B4EB0_sndTone -= i;

            if (g->singleTone) {
                g->singleTone = 0;
                break;
            }
        }
    }

    c->pos += 3;
}

void Snd_UpdateVoices_8009CEF8(void) {
    SndSeq *p;
    SndCtl *c;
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

    p = D_800F5B80_sndSeqs;
    c = &D_800F7680_sndCtl;

    for (i = 0; i < 0x18; i++) {
        if (D_800E08B0_sndVoices.v[i].active != 1) {
            continue;
        }

        p += D_800E08B0_sndVoices.v[i].seq;
        if (D_800E08B0_sndVoices.v[i].vibOn == 1 || D_800E08B0_sndVoices.v[i].portaOn == 1 || p->pitchScaleOn == 1) {
            fine = D_800E08B0_sndVoices.v[i].fine;
            note = D_800E08B0_sndVoices.v[i].note;
            root = D_800E08B0_sndVoices.v[i].root;
            bend = D_800E08B0_sndVoices.v[i].bend;
            bendRange = D_800E08B0_sndVoices.v[i].bendRange;

            if (D_800E08B0_sndVoices.v[i].vibOn == 1 || D_800E08B0_sndVoices.v[i].portaOn == 1) {
                if (root <= note) {
                    root = 0x78 - (note - root);
                } else {
                    root = root - note + 0x78;
                }

                if (D_800E08B0_sndVoices.v[i].vibOn != 0) {
                    if (c->rate == 0x3C && (D_800E08B0_sndVoices.v[i].vibRate & 0xFFF) == 0x78) {
                        if (D_800E08B0_sndVoices.v[i].vibRate & 0xF000) {
                            D_800E08B0_sndVoices.v[i].vibRate = (D_800E08B0_sndVoices.v[i].vibRate & 0xFFF) | ((D_800E08B0_sndVoices.v[i].vibRate & 0xF000) - 0x1000);
                            D_800E08B0_sndVoices.v[i].vibPhase += D_800E08B0_sndVoices.v[i].vibRate & 0xFFF;
                        } else {
                            D_800E08B0_sndVoices.v[i].vibRate |= 0x6000;
                        }
                    } else {
                        D_800E08B0_sndVoices.v[i].vibPhase += D_800E08B0_sndVoices.v[i].vibRate & 0xFFF;
                    }

                    if (D_800E08B0_sndVoices.v[i].vibPhase >= 0xF0) {
                        D_800E08B0_sndVoices.v[i].vibPhase = (D_800E08B0_sndVoices.v[i].vibRate & 0xFFF) >> 1;
                    }

                    note = D_800E08B0_sndVoices.v[i].pitchNote;
                    t = D_800E1928_sndVibWaveData[D_800E1924_sndVibWaveIndex[D_800E08B0_sndVoices.v[i].vibWave + 1] + (D_800E08B0_sndVoices.v[i].vibPhase >> 2)];

                    if (D_800E08B0_sndVoices.v[i].noteKind == 0) {
                        if (D_800E08B0_sndVoices.v[i].bend >= 0x40) {
                            q = (D_800E08B0_sndVoices.v[i].bend - 0x40) * D_800E08B0_sndVoices.v[i].bendRange / 64; note += q; fa = (D_800E08B0_sndVoices.v[i].bend - 0x40) * D_800E08B0_sndVoices.v[i].bendRange / 4; fb = q << 4;
                        } else {
w = (0x40 - D_800E08B0_sndVoices.v[i].bend) * D_800E08B0_sndVoices.v[i].bendRange / 64; note -= w; fb = (0x40 - D_800E08B0_sndVoices.v[i].bend) * D_800E08B0_sndVoices.v[i].bendRange / 4; fa = w << 4;
                        }
fine += fa - fb;
                        bendRange = 1;
                    }

                    bend = (t * D_800E08B0_sndVoices.v[i].vibDepth) / 255 - (((D_800E08B0_sndVoices.v[i].vibDepth + 1) >> 1) - 0x40);
                }

                if (D_800E08B0_sndVoices.v[i].portaOn != 0 && D_800E08B0_sndVoices.v[i].portaLeft != 0) {
                    D_800E08B0_sndVoices.v[i].portaLeft--;

                    if (D_800E08B0_sndVoices.v[i].portaAmount & 0x80) {
note = D_800E08B0_sndVoices.v[i].pitchNote - ((D_800E08B0_sndVoices.v[i].portaLen - D_800E08B0_sndVoices.v[i].portaLeft) * (0x100 - D_800E08B0_sndVoices.v[i].portaAmount) / 10) / D_800E08B0_sndVoices.v[i].portaLen; fine -= ((D_800E08B0_sndVoices.v[i].portaLen - D_800E08B0_sndVoices.v[i].portaLeft) * (u8)-D_800E08B0_sndVoices.v[i].portaAmount * 192) / (D_800E08B0_sndVoices.v[i].portaLen * 120) % 16;
                    } else {
note = D_800E08B0_sndVoices.v[i].pitchNote + ((D_800E08B0_sndVoices.v[i].portaLen - D_800E08B0_sndVoices.v[i].portaLeft) * D_800E08B0_sndVoices.v[i].portaAmount / 10) / D_800E08B0_sndVoices.v[i].portaLen; fine += ((D_800E08B0_sndVoices.v[i].portaLen - D_800E08B0_sndVoices.v[i].portaLeft) * D_800E08B0_sndVoices.v[i].portaAmount * 192) / (D_800E08B0_sndVoices.v[i].portaLen * 120) % 16;
                    }

                    if (note < 0xD) {
                        note = 0xC;
                    }

                    if (note > 0xF2) {
                        note = 0xF3;
                    }

                    p->portaNote = note;

                    if (D_800E08B0_sndVoices.v[i].portaLeft == 0) {
                        D_800E08B0_sndVoices.v[i].pitchNote = note;
                        D_800E08B0_sndVoices.v[i].portaOn = 0;
                    }
                }
            }

            if (D_800E08B0_sndVoices.v[i].useScale == 1 || p->pitchScaleOn == 1) {
                scale = p->pitchScale;
            } else {
                scale = 0x1000;
            }

            res = (Snd_CalcPitch_8009E674(root, note, fine, bend, bendRange) * scale) >> 12;
            tp = D_800E1934_spuRegs->voice + i;
            tp->pitch = res;
        }

        if (D_800E08B0_sndVoices.v[i].isSE == 1) {
            if (D_800E08B0_sndVoices.v[i].volSlideOn == 1 || D_800E08B0_sndVoices.v[i].panSlideOn == 1 || p->volScaleOn == 1) {
                if (D_800E08B0_sndVoices.v[i].volSlideOn != 0) {
                    if (D_800E08B0_sndVoices.v[i].volSlideTarget == D_800E08B0_sndVoices.v[i].volSlideFrom) {
                        D_800E08B0_sndVoices.v[i].volSlideOn = 0;
                    } else if (D_800E08B0_sndVoices.v[i].volSlideRemain != 0) {
                        D_800E08B0_sndVoices.v[i].volVel = Snd_LerpU8_800A0BEC(D_800E08B0_sndVoices.v[i].volSlideTarget, D_800E08B0_sndVoices.v[i].volSlideFrom, D_800E08B0_sndVoices.v[i].volSlideLen, D_800E08B0_sndVoices.v[i].volSlideRemain);
                        D_800E08B0_sndVoices.v[i].volSlideRemain--;
                    } else {
                        D_800E08B0_sndVoices.v[i].volVel = D_800E08B0_sndVoices.v[i].volSlideTarget;
                        D_800E08B0_sndVoices.v[i].volSlideOn = 0;
                    }
                }

                if (D_800E08B0_sndVoices.v[i].panSlideOn != 0) {
                    if (D_800E08B0_sndVoices.v[i].panSlideTarget == D_800E08B0_sndVoices.v[i].panSlideFrom) {
                        D_800E08B0_sndVoices.v[i].panSlideOn = 0;
                    } else {
                        if (D_800E08B0_sndVoices.v[i].panSlideLeft != 0) {
                            D_800E08B0_sndVoices.v[i].pan = Snd_LerpU8_800A0BEC(D_800E08B0_sndVoices.v[i].panSlideTarget, D_800E08B0_sndVoices.v[i].panSlideFrom, D_800E08B0_sndVoices.v[i].panSlideLen, D_800E08B0_sndVoices.v[i].panSlideLeft);
                            D_800E08B0_sndVoices.v[i].panSlideLeft--;
                        } else {
                            D_800E08B0_sndVoices.v[i].pan = D_800E08B0_sndVoices.v[i].panSlideTarget;
                            D_800E08B0_sndVoices.v[i].panSlideOn = 0;
                        }

                        D_800E08B0_sndVoices.v[i].panL = D_800B4250_panTable[D_800E08B0_sndVoices.v[i].pan >> 2][0];
                        D_800E08B0_sndVoices.v[i].panR = D_800B4250_panTable[D_800E08B0_sndVoices.v[i].pan >> 2][1];
                    }
                }

                l = Snd_VoiceSpuVolume_800A0B44(i, 0);
                r = Snd_VoiceSpuVolume_800A0B44(i, 1);

                if (D_800E08B0_sndVoices.v[i].useScale == 1 || p->volScaleOn == 1) {
                    l = Snd_ApplyVolScale_800A12DC(l, p->volScaleL);
                    r = Snd_ApplyVolScale_800A12DC(r, p->volScaleR);
                }

                if (c->mono != 0) {
                    l = r = Snd_MaxVolume_800A1254(l, r);
                }

                tq = D_800E1934_spuRegs->voice + i;
                tq->volL = l;
                tq->volR = r;
            }
        }

        p -= D_800E08B0_sndVoices.v[i].seq;
    }
}

// ---- Slots, programs and voice allocation --------------------------------

void Snd_SpinDelay_8009D87C(int count)
{
    int delay = count * 768;
    while (--delay != -1) {
    }
}

SndBankHdr *Snd_SelectSlot_8009D8A8(u32 seq) {
    SndSeq *p;
    SndBank *e;
    SndBankHdr *h;
    s32 *q;

    p = D_800F5B80_sndSeqs;
    p += seq & 0xFF;
    e = D_800E1240_sndBanks.b;
    h = e[p->bank].hdr;
    D_800F7688_sndBank[0] = h;
    D_800E1930_sndBankHeader = h;
    D_800E1914_sndSeqData = p->data;
    D_800E1928_sndVibWaveData = (u8 *)(D_800E1924_sndVibWaveIndex = (u16 *)((u8 *)h + h->vibOff));
    q = &(&h->progOff)[p->sePlaying * 4]; // progOff, or seProgOff for an SE
    D_800E1920_sndVelocityTable = (u8 *)h + h->velOff;
    D_800E191C_sndProgramTableCopy[0] = (u8 *)(D_800E1918_sndProgramTable = (u16 *)((u8 *)h + *q));
    return h;
}

u8 Snd_LookupProgram_8009D950(u8 ch) {
    SndSeq *p;
    SndCtl *ctrl;
    s32 *h;
    u8 *e;
    u8 *base;
    u16 k;

    p = D_800F5B80_sndSeqs;
    p = &p[ch];
    ctrl = &D_800F7680_sndCtl;

    if ((*(u32 *)&p->loaded & 0xFF00FF00) == 0x01000000 && *(h = &D_800E1930_sndBankHeader->seProgOff) != -1) {
        base = ctrl->bank;
        D_800B4EA8_sndProgram = ((SndSeData *)(base + *h))->programs + D_800E1918_sndProgramTable[D_800E1914_sndSeqData[p->pos + 3] + 0xC9];
        { u16 *q = &D_800E1918_sndProgramTable[D_800E1914_sndSeqData[p->pos + 3] + 0xC9];
        D_800B4EA4_sndCurData = base + *h;
        D_800B4EA0_sndChannel = &((SndSeData *)(base + *h))->ch[ch];
        D_800B4EB0_sndTone = ((SndProgram *)(((SndSeData *)(base + *h))->programs + *q))->tones; }
        ch = 1;
    } else if (p->playing == 0 || p->sePlaying == 1) {
        return 0;
    } else {
        k = p->status & 0xF;

        if (p->status < 0xA0
            && (e = (u8 *)(k * 16 + PTOI(s32, D_800E1914_sndSeqData)),
                D_800E1918_sndProgramTable[e[offsetof(SndSeqFile, ch[0].program)] + 1] == 0xFFFF || D_800E1918_sndProgramTable[0] < e[offsetof(SndSeqFile, ch[0].program)]
                || D_800E1930_sndBankHeader->progOff == -1)) {
            ch = 0;
        } else {
            ch = 1;

            { u8 *e2;
            D_800B4EA8_sndProgram = (u8 *)(D_800E1930_sndBankHeader->progOff + PTOI(s32, ctrl->bank)+ D_800E1918_sndProgramTable[(e2 = (u8 *)(k * 16 + PTOI(s32, D_800E1914_sndSeqData)))[offsetof(SndSeqFile, ch[0].program)] + 1]);
            { u16 *q = &D_800E1918_sndProgramTable[e2[offsetof(SndSeqFile, ch[0].program)] + 1];
            D_800B4EA4_sndCurData = p->data;
            D_800B4EA0_sndChannel = &((SndSeqFile *)p->data)->ch[k];
            D_800B4EB0_sndTone = ((SndProgram *)(D_800E1930_sndBankHeader->progOff + PTOI(s32, ctrl->bank)+ *q))->tones; } }
        }
    }

    return ch;
}

u8 Snd_AllocVoice_8009DB94(void) {
    SndCtl *g;
    u16 i;
    u16 min;
    u16 val;
    u8 idx;

    min = 0x18;
    g = &D_800F7680_sndCtl;
    i = 0;

    do {
        // volatile: makes the +1 below reload allocCursor instead of reusing the compared value; needed for the byte match
        if (*(volatile u8 *)&g->allocCursor < 0x17) {
            idx = g->allocCursor + 1;
        } else {
            idx = 0;
        }

        g->allocCursor = idx;
        if (D_800E08B0_sndVoices.v[g->allocCursor].active == 0) {
            // goto end / found: one shared exit and a skip past the not-found case; returns or a break plus a test change the code; needed for the byte match
            goto end;
        }

        i++;
    } while (i < 0x18);

    for (i = 0; i < 0x18; i++) {
        if (D_800E08B0_sndVoices.v[i].isSE == 0 && D_800E08B0_sndVoices.v[i].released == 1 && D_800E08B0_sndVoices.v[i].age < min) {
            min = D_800E08B0_sndVoices.v[i].age;
            g->allocCursor = i;
        }
    }

    if (min == 0x18) {
        for (i = 0; i < 0x18; i++) {
            if (D_800E08B0_sndVoices.v[i].isSE == 0) {
                val = D_800E08B0_sndVoices.v[i].age;
                if (val < min) {
                    min = val;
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
        val = D_800E08B0_sndVoices.v[i].age;
        if (min < val) {
            D_800E08B0_sndVoices.v[i].age = val - 1;
        }
    }

    g->voices = g->voices - 1;
end:
    return g->allocCursor;
}

u8 Snd_AllocSEVoice_8009DD80(u8 group, u8 priority) {
    SndCtl *g;
    u16 i;
    u16 j;
    u16 min;
    u16 found;
    u16 age;
    u16 y;
    u16 w;
    u8 idx;

    // group doubles as the return value: the chosen voice index (0xFF when the SE voice limit is reached and no SE voice can be taken at this priority)
    // goto end: a plain return in place of these jumps becomes its own jr ra instead of the shared exit; needed for the byte match
    found = 0;
    g = &D_800F7680_sndCtl;
    min = 0x18;

    if (group != 0) {
        for (i = 0; i < 0x18; i++) {
            if (D_800E08B0_sndVoices.v[i].isSE == 1 && D_800E08B0_sndVoices.v[i].seGroup == group) {
                for (j = 0; j < 0x18; j++) {
                    if (D_800E08B0_sndVoices.v[i].age < D_800E08B0_sndVoices.v[j].age && D_800E08B0_sndVoices.v[i].age != 0x40) {
                        D_800E08B0_sndVoices.v[j].age = D_800E08B0_sndVoices.v[j].age - 1;
                    }
                }

                group = i;
                g->voices--;
                goto end;
            }
        }
    }

    if (g->seVoices >= g->seVoiceMax) {
        for (j = 0; j < 0x18; j++) {
            for (i = 0; i < 0x18; i++) {
                if (D_800E08B0_sndVoices.v[i].isSE == 1) {
                    age = D_800E08B0_sndVoices.v[i].age;
                    if (age >= j && age < min) {
                        min = age;
                        found = i;
                    }
                }
            }

            if (priority >= D_800E08B0_sndVoices.v[found].sePriority) {
                for (j = 0; j < 0x18; j++) {
                    w = D_800E08B0_sndVoices.v[j].age;
                    if (min < w && w != 0xFFFF) {
                        D_800E08B0_sndVoices.v[j].age = w - 1;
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
        if (D_800E08B0_sndVoices.v[g->allocCursor].active == 0) {
            g->seVoices++;
            group = g->allocCursor;
            goto end;
        }
    }

    for (i = 0; i < 0x18; i++) {
        if (D_800E08B0_sndVoices.v[i].released == 1 && D_800E08B0_sndVoices.v[i].isSE != 1) {
            for (j = i; j < 0x18; j++) {
                if (D_800E08B0_sndVoices.v[j].released == 1 && D_800E08B0_sndVoices.v[j].isSE != 1 && D_800E08B0_sndVoices.v[j].age < min) {
                    min = D_800E08B0_sndVoices.v[j].age;
                    group = j;
                }
            }

            goto shift;
        }
    }

    for (i = 0; i < 0x18; i++) {
        if (D_800E08B0_sndVoices.v[i].isSE != 1 && D_800E08B0_sndVoices.v[i].age < min) {
            min = D_800E08B0_sndVoices.v[i].age;
            group = i;
        }
    }
shift:
    for (j = 0; j < 0x18; j++) {
        y = D_800E08B0_sndVoices.v[j].age;
        if (min < y && y != 0xFFFF) {
            D_800E08B0_sndVoices.v[j].age = y - 1;
        }
    }

    g->seVoices++;
    g->voices--;
end:
    return group;
}

u8 Snd_SENoteOff_8009E204(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    u32 selfMask;
    u32 otherMask;
    u16 i;

    selfMask = 0;
    otherMask = 0;
    p = D_800F5B80_sndSeqs;
    p = &p[seq];

    for (i = 0; i < 0x18; i++) {
        e = &D_800E08B0_sndVoices.v[i];
        if (e->active == 1 && e->isSE == 1 && e->bank == p->bank &&
            e->tag == p->data3 && e->note == p->data1 && e->sustain == 1) {
            if (e->seq == seq) {
                selfMask |= 1 << i;
            } else {
                otherMask |= 1 << i;
            }
        }
    }

    i = 0;

    if (selfMask == 0) {
        selfMask = otherMask;
    }

    for (; i < 0x18; i++) {
        if (selfMask & (1 << i)) {
            Snd_SetKeyOffBit_8009E5B8(seq, i);
            D_800E08B0_sndVoices.v[i].released = 1;
        }
    }

    p->pos += 4;
    return i;
}

u8 Snd_EvNoteOff_8009E3BC(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    u16 i;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];

    for (i = 0; i < 0x18; i++) {
        e = &D_800E08B0_sndVoices.v[i];
        if (e->active == 1 && e->isSE == 0 && e->seq == seq && e->bank == p->bank &&
            e->midiCh == (p->status & 0xF) && e->note == p->data1) {
            if (e->sustain != 0) {
                if (e->damperHeld != 0) {
                    e->damperHeld = 0;
                } else {
                    e->released = e->active;
                }
            } else {
                e->released = e->active;
                e->damperHeld = 0;
            }

            Snd_SetKeyOffBit_8009E5B8(seq, i);
        }
    }

    p->pos += 3;
    return seq;
}

void Snd_SetKeyOnBit_8009E514(u8 seq, u8 voice) {
    SndSeq *p;
    u32 idx;

    p = D_800F5B80_sndSeqs;
    p += seq & 0xFF;
    idx = voice & 0xFF;
    if (idx < 0x10U) {
        p->keyOnLo |= 1 << idx;
        return;
    }

    p->keyOnHi |= 1 << (idx - 0x10);
}

void Snd_SetNoiseBit_8009E570(s32 seq, u32 voice) {
    SndCtl *p;
    u32 idx;

    p = &D_800F7680_sndCtl;
    idx = voice & 0xFF;
    if (idx < 0x10U) {
        p->noiseOnLo |= 1 << idx;
        return;
    }

    p->noiseOnHi |= 1 << (idx - 0x10);
}

void Snd_SetKeyOffBit_8009E5B8(u8 seq, u8 voice) {
    SndSeq *p;
    u32 idx;

    p = D_800F5B80_sndSeqs;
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
s32 Snd_ToneKeyInRange_8009E614(s32 lastTone, u8 tone, u8 key) {
    SndTone *p;

    if ((lastTone & 0xFF) == 0xFF) {
        lastTone = 1;
    } else {
        p = D_800B4EB0_sndTone + (tone & 0xFF);
        D_800B4EB0_sndTone = p;
        lastTone = 0;

        if ((key & 0xFF) >= p->keyLo) {
            lastTone = (p->keyHi < (key & 0xFF)) ^ 1;
        }

        D_800B4EB0_sndTone = p - (tone & 0xFF);
    }

    return lastTone & 0xFF;
}

u16 Snd_CalcPitch_8009E674(u8 root, u8 note, s8 fine, u8 pb, u8 range) {
    if (note >= root) {
        u16 *tbl = D_800B3990_sndPitchTable;
        s32 d = note - root;
        s32 oct = d / 12;
        s32 t, r, k1, k2, k3;
        r = d - oct * 12;
        k1 = r * 16;
        t = ((range * (pb - 0x40)) >> 2) + 0xD0;
        k2 = k1 + t;
        k3 = k2 + fine;
        return tbl[k3] << oct;
    } else {
        u16 *tbl = D_800B3990_sndPitchTable;
        s32 d = root - note;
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

u16 Snd_CalcNoteVolume_8009E794(u8 seq, u8 pan, u8 side) {
    SndSeq *p;
    s32 vol;
    s16 tmp;
    u16 val;

    p = D_800F5B80_sndSeqs;
    p += seq;
    vol = D_800B4EA0_sndChannel->outVol * ((SndProgram *)D_800B4EA8_sndProgram)->volume *
           D_800E1920_sndVelocityTable[p->data2 + 2] * D_800B4EB0_sndTone->volume;
    tmp = ((vol >> 14) * ((u8 *)D_800B4250_panTable)[side + ((pan >> 1) & 0x7E)]) >> 7;
    val = tmp;

    if (D_800B4EB0_sndTone->volMode != 0) {
        val = (tmp >> 7) | (D_800B4EB0_sndTone->volMode << 8);
    }

    return val;
}

// mode 4 = use the tone's own pan, else the pan curve of tone, program and channel pans; `mode` is reused for the result.
u8 Snd_CalcPan_8009E864(s32 mode, s32 toneIdx) {
    SndTone *p;

    p = D_800B4EB0_sndTone + (toneIdx & 0xFF);
    D_800B4EB0_sndTone = p;

    if ((mode & 0xFF) == 4) {
        mode = p->pan;
    } else {
        mode = D_800B3E50_sndPanCurve[(D_800B3E50_sndPanCurve[(p->pan >> 2) + ((((SndProgram *)D_800B4EA8_sndProgram)->pan >> 2) << 5)] >> 2) + ((D_800B4EA0_sndChannel->pan >> 2) << 5)];
    }

    D_800B4EB0_sndTone = D_800B4EB0_sndTone - (toneIdx & 0xFF);
    return mode & 0xFF;
}

// ---- Sound effects -------------------------------------------------------

s32 Snd_FindSEData_8009E90C(u8 id, u8 prog, u8 key) {
    SndCtl *s;
    SndBankHdr *h;
    u16 *t;
    s32 off;
    s32 ret;

    s = &D_800F7680_sndCtl;
    h = D_800E1240_sndBanks.b[id].hdr;
    s->bank = (u8 *)h;
    D_800E1930_sndBankHeader = h;
    off = h->seProgOff;
    D_800E192C_sndSEMap = t = (u16 *)((u8 *)h + h->seMapOff);
    if (off != -1 && !(id & 0x80) && s->seVoiceMax != 0 && D_800E1240_sndBanks.b[id].used == 1 && t[0] >= prog) {
        u32 sh = 1;
        u32 hf;

        if (t[prog + 1] != 0xFFFF && t[t[prog + 1] >> sh] >= key) {
            D_800E1918_sndProgramTable = (u16 *)((u8 *)h + off);
            D_800E1920_sndVelocityTable = (u8 *)h + h->velOff;
            hf = t[prog + 1] >> 1;
            ret = PTOI(s32, ((u8 *)h + h->seMapOff))+ t[key + hf + 1];
            // goto end rather than return or an else: both change the code; needed for the byte match
            goto end;
        }
    }

    ret = 0;
end:
    return ret;
}

s16 Snd_StartSE_8009EA20(s32 bank, s32 prog, s32 key) {
    SndSeq *base = D_800F5B80_sndSeqs;
    SndCtl *ctrl = &D_800F7680_sndCtl;
    SndSeq *p;
    u8 *data;
    s16 ret = -1;
    s16 i;

    data = (u8 *)Snd_FindSEData_8009E90C(bank, prog, key);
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

void Snd_EvEndOfTrack_8009EB8C(u8 seq) {
    SndSeq *p;
    SndVoice *q;
    s16 i;

    p = D_800F5B80_sndSeqs;
    p += seq;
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

    i = 0;
    do {
        q = &D_800E08B0_sndVoices.v[i];
        if (q->seq == seq && q->isSE == 0) {
            q->vibOn = 0;
            q->bend = 0x40;
        }

        i++;
    } while (i < 0x18);

    p->runStatus = p->status;
}

void Snd_EvTempo_8009EC64(u8 index) {
    SndSeq *entry = D_800F5B80_sndSeqs;
    u8 *ptr;

    entry = &entry[index];
    ptr = entry->data + entry->pos;
    entry->tempo = (ptr[3] << 8) | ptr[2];
    entry->pos += 4;
}

void Snd_EvProgramChange_8009ECB0(u8 seq) {
    SndSeq *p;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];
    if (p->sePlaying == 0) {
        D_800B4EA0_sndChannel->program = ((u8 *)p->pos + PTOI(s32, D_800E1914_sndSeqData))[1];
        D_800B4EA0_sndChannel->bend = 0x40;
        D_800B4EA0_sndChannel->damper = 0x40;
    }

    p->pos = p->pos + 2;
}

void Snd_CtlModulation_8009ED28(u8 seq) {
    SndSeq *p;
    SndVoice *q;
    SndVoice *q2;
    SndCtlEvent *r;
    u16 i;
    s16 depth;
    s16 depth2;

    p = D_800F5B80_sndSeqs;
    p += seq;
    i = 0;

    if (p->sePlaying != 0) {
        do {
            q = &D_800E08B0_sndVoices.v[i];
            if (q->isSE == 1) {
                r = (SndCtlEvent *)(p->pos + PTOI(u32, D_800E1914_sndSeqData));
                if (q->tag == r->tag && q->note == r->note &&
                    q->bank == p->bank && q->seq == seq && q->active == 1) {
                    depth = r->value;
                    q->vibOn = q->active;
                    q->vibDepth = depth;
                }
            }

            i++;
        } while (i < 0x18);

        p->pos += 5;
    } else {
        D_800B4EA0_sndChannel->modulation = ((SndCtlEvent *)(p->pos + PTOI(u32, D_800E1914_sndSeqData)))->value;

        do {
            q2 = &D_800E08B0_sndVoices.v[i];
            if (q2->midiCh == (p->status & 0xF) && q2->bank == p->bank &&
                q2->seq == seq && q2->active == 1) {
                depth2 = ((SndCtlEvent *)(p->pos + PTOI(u32, D_800E1914_sndSeqData)))->value;
                q2->vibOn = q2->active;
                q2->vibDepth = depth2;
            }

            i++;
        } while (i < 0x18);

        p->pos += 3;
    }
}

void Snd_CtlVibratoRate_8009EF08(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    u8 *q;
    u16 rate;
    u16 i;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];
    rate = 240 / (60 - ((((SndCtlEvent *)(p->pos + PTOI(u32, D_800E1914_sndSeqData)))->value * 58) / 127));

    if (p->sePlaying != 0) {
        for (i = 0; i < 0x18; i++) {
            e = &D_800E08B0_sndVoices.v[i];
            if (e->midiCh == (p->status & 0xF)) {
                q = (u8 *)(p->pos + PTOI(u32, D_800E1914_sndSeqData));
                if ((e->tag == q[3]) && (e->note == q[4]) && (e->bank == p->bank) &&
                    (e->seq == seq) && (e->active == 1)) {
                    e->vibRate = rate;
                }
            }
        }

        p->pos += 5;
    } else {
        D_800B4EA0_sndChannel->vibRate = rate;

        for (i = 0; i < 0x18; i++) {
            e = &D_800E08B0_sndVoices.v[i];
            if ((e->midiCh == (p->status & 0xF)) && (e->bank == p->bank) &&
                (e->seq == seq) && (e->active == 1)) {
                e->vibRate = rate;
            }
        }

        p->pos += 3;
    }
}

void Snd_CtlPortamento_8009F140(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    SndCtl *g;
    s32 i;
    u16 t;
    u16 u;

    p = D_800F5B80_sndSeqs;
    g = &D_800F7680_sndCtl;
    p += seq;

    for (i = 0; (u16)i < 0x18; i++) {
        e = &D_800E08B0_sndVoices.v[(u16)i];
        t = e->active;
        if (t == 1 && (u = e->isSE) == t && e->bank == p->bank &&
            e->tag == D_800E1914_sndSeqData[p->pos + 4] &&
            e->note == D_800E1914_sndSeqData[p->pos + 5] && e->seq == seq) {
            if (e->portaLeft != 0) {
                e->pitchNote = p->portaNote;
            }

            e->portaOn = u;
            e->portaAmount = D_800E1914_sndSeqData[p->pos + 3];
            e->portaLeft = ((D_800E1914_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
            e->portaLen = ((D_800E1914_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
        }
    }

    p->pos += 6;
}

void Snd_CtlVolume_8009F2F8(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    SndVoice *f;
    SpuVoiceRegs *q;
    SndCtl *g;
    s32 i;
    u16 t;
    u16 u;
    s16 vol;

    p = D_800F5B80_sndSeqs;
    p += seq;
    g = &D_800F7680_sndCtl;

    if (p->sePlaying != 0) {
        for (i = 0; (u16)i < 0x18; i++) {
            e = &D_800E08B0_sndVoices.v[(u16)i];
            t = e->active;
            if (t == 1 && (u = e->isSE) == t && e->bank == p->bank &&
                e->tag == D_800E1914_sndSeqData[p->pos + 4] &&
                e->note == D_800E1914_sndSeqData[p->pos + 5] && e->seq == seq) {
                e->volSlideOn = u;
                e->volSlideTarget = D_800E1914_sndSeqData[p->pos + 3];
                e->volSlideFrom = e->volVel;
                e->volSlideRemain = ((D_800E1914_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
                e->volSlideLen = ((D_800E1914_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
            }
        }

        p->pos += 6;
    } else {
        D_800B4EA0_sndChannel->volume = D_800E1914_sndSeqData[p->pos + 2];
        D_800B4EA0_sndChannel->outVol = (*D_800B4EA4_sndCurData * D_800B4EA0_sndChannel->volume) >> 7;

        for (i = 0; (u16)i < 0x18; i++) {
            f = &D_800E08B0_sndVoices.v[(u16)i];
            t = f->active;
            if (t == 1 && f->midiCh == (p->status & 0xF) && f->bank == p->bank &&
                f->released != t && f->seq == seq) {
                p->data2 = f->volVel;
                vol = Snd_CalcNoteVolume_8009E794(seq, Snd_CalcPan_8009E864(0, (u8)f->tone) & 0xFF, 0);
                q = D_800E1934_spuRegs->voice;
                q += (u16)i;
                q->volL = vol;
                vol = Snd_CalcNoteVolume_8009E794(seq, Snd_CalcPan_8009E864(0, (u8)f->tone) & 0xFF, 1);
                q = D_800E1934_spuRegs->voice;
                q += (u16)i;
                q->volR = vol;
            }
        }

        p->pos += 3;
    }
}

void Snd_CtlPan_8009F648(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    SndVoice *f;
    SpuVoiceRegs *q;
    SndCtl *g;
    s32 i;
    u16 t;
    u16 u;
    s16 vol;

    p = D_800F5B80_sndSeqs;
    p += seq;
    g = &D_800F7680_sndCtl;

    if (p->sePlaying != 0) {
        for (i = 0; (u16)i < 0x18; i++) {
            e = &D_800E08B0_sndVoices.v[(u16)i];
            t = e->active;
            if (t == 1 && (u = e->isSE) == t && e->bank == p->bank &&
                e->tag == D_800E1914_sndSeqData[p->pos + 4] &&
                e->note == D_800E1914_sndSeqData[p->pos + 5] && e->seq == seq) {
                e->panSlideOn = u;
                e->panSlideTarget = D_800E1914_sndSeqData[p->pos + 3];
                e->panSlideFrom = e->pan;
                e->panSlideLeft = ((D_800E1914_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
                e->panSlideLen = ((D_800E1914_sndSeqData[p->pos + 2] << 2) * g->rate) / 60;
            }
        }

        p->pos += 6;
    } else {
        D_800B4EA0_sndChannel->pan = D_800E1914_sndSeqData[p->pos + 2];

        for (i = 0; (u16)i < 0x18; i++) {
            f = &D_800E08B0_sndVoices.v[(u16)i];
            if (f->midiCh == (p->status & 0xF) && f->bank == p->bank &&
                f->seq == seq && f->released != 1 && f->active == 1) {
                f->pan = D_800E1914_sndSeqData[p->pos + 2];
                p->data2 = f->volVel;
                vol = Snd_CalcNoteVolume_8009E794(seq, Snd_CalcPan_8009E864(0, (u8)f->tone) & 0xFF, 0);
                q = D_800E1934_spuRegs->voice;
                q += (u16)i;
                q->volL = vol;
                vol = Snd_CalcNoteVolume_8009E794(seq, Snd_CalcPan_8009E864(0, (u8)f->tone) & 0xFF, 1);
                q = D_800E1934_spuRegs->voice;
                q += (u16)i;
                q->volR = vol;
            }
        }

        p->pos += 3;
    }
}

void Snd_CtlDamper_8009F988(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    u32 i;
    u32 j;

    p = D_800F5B80_sndSeqs;
    p += seq;
    D_800B4EA0_sndChannel->damper = *(u8 *)(p->pos + PTOI(s32, D_800E1914_sndSeqData)+ 2);

    if (*(u8 *)(p->pos + PTOI(s32, D_800E1914_sndSeqData)+ 2) == 0) {
        for (i = 0; (i & 0xFFFF) < 0x18; i++) {
            j = i & 0xFFFF;
            e = &D_800E08B0_sndVoices.v[j];
            if (e->midiCh == (p->status & 0xF) && e->bank == p->bank &&
                e->seq == seq && e->sustain != 0) {
                if (D_800B4EA0_sndChannel->damper == 0) {
                    Snd_SetKeyOffBit_8009E5B8(seq, i);
                    e->released = 1;
                } else {
                    e->damperHeld = 1;
                }
            }
        }
    }

    p->pos += 3;
}

void Snd_CtlSELoop_8009FB08(s32 seq) {
    SndSeq *p;
    u8 *data;
    s32 off;
    u8 c;

    p = D_800F5B80_sndSeqs;
    p = &p[seq & 0xFF];
    p->loopJump = 1;
    p->seLoop = 1;
    off = p->pos;
    data = D_800E1914_sndSeqData;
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

void Snd_CtlDataEntry_8009FBE8(u8 seq) {
    SndSeq *p;
    SndVoice *e;
    u16 i;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];
    switch (p->nrpnParam) {
    case 0:
        p->nrpnParam = 0;
        p->dataEntry = p->data2;
        // goto end skips the voice update to the shared pos += 3; a copied tail with a return in each case changes the code; needed for the byte match
        goto end;
    case DE_ADSR_AR_L:
        D_800B4EB0_sndTone->adsr1 &= 0xFF;
        D_800B4EB0_sndTone->adsr1 |= (0x7F - p->data2) << 8;
        break;
    case DE_ADSR_AR_E:
        D_800B4EB0_sndTone->adsr1 &= 0xFF;
        D_800B4EB0_sndTone->adsr1 = D_800B4EB0_sndTone->adsr1 | ((0x7F - p->data2) << 8) | 0x8000;
        break;
    case DE_ADSR_DR:
        D_800B4EB0_sndTone->adsr1 &= 0xFF0F;
        D_800B4EB0_sndTone->adsr1 |= ((0x7F - p->data2) >> 3) << 4;
        break;
    case DE_ADSR_SL:
        D_800B4EB0_sndTone->adsr1 &= 0xFFF0;
        D_800B4EB0_sndTone->adsr1 |= p->data2 >> 3;
        break;
    case DE_ADSR_SR_L:
        D_800B4EB0_sndTone->adsr2 &= 0x3F;
        D_800B4EB0_sndTone->adsr2 |= (0x7F - p->data2) << 6;
        D_800B4EB0_sndTone->adsr2 |= 0x4000 - p->susDir;
        break;
    case DE_ADSR_SR_E:
        D_800B4EB0_sndTone->adsr2 &= 0x3F;
        D_800B4EB0_sndTone->adsr2 |= ((0x7F - p->data2) << 6);
        D_800B4EB0_sndTone->adsr2 |= 0x8000;
        D_800B4EB0_sndTone->adsr2 |= 0x4000 - p->susDir;
        break;
    case DE_ADSR_RR_L:
        D_800B4EB0_sndTone->adsr2 &= 0xFFC0;
        D_800B4EB0_sndTone->adsr2 |= (0x7F - p->data2) >> 2;
        break;
    case DE_ADSR_RR_E:
        D_800B4EB0_sndTone->adsr2 &= 0xFFC0;
        D_800B4EB0_sndTone->adsr2 = D_800B4EB0_sndTone->adsr2 | ((0x7F - p->data2) >> 2) | 0x20;
        break;
    case DE_ADSR_SR:
        if (p->data2 > 0x40) {
            p->susDir = 0x4000;
        } else {
            p->susDir = 0;
        }
        break;
    case DE_REV_TYPE:
        Snd_SetReverbType_800A2110(p->data2);
        goto end;
    case DE_REV_DEPTH:
        Snd_SetReverbDepth_800A21D4(p->data2, p->data2);
        goto end;
    case DE_ECHO_FB:
        Snd_SetReverbFeedback_800A230C(p->data2);
        goto end;
    case DE_ECHO_DELAY:
    case DE_DELAY:
        Snd_SetReverbDelay_800A2264(p->data2);
        goto end;
    }

    for (i = 0; i < 0x18; i++) {
        e = &D_800E08B0_sndVoices.v[i];
        if (e->note == 1 && e->midiCh == (p->status & 0xF) && e->isSE == 0 && e->seq == seq &&
            (p->nrpnTone == 0xFF || e->tone == p->nrpnTone)) {
            D_800E1934_spuRegs->voice[i].adsr1 = D_800B4EB0_sndTone->adsr1;
            D_800E1934_spuRegs->voice[i].adsr2 = D_800B4EB0_sndTone->adsr2;
        }
    }
end:
    p->pos += 3;
}

void Snd_CtlNrpnLsb_8009FF94(s32 seq) {
    SndSeq *p;
    SndSeq *base;

    base = D_800F5B80_sndSeqs;
    p = base;
    p += (seq & 0xFF);

    switch (p->nrpnState) {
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

    p->pos += 3;
}

void Snd_CtlNrpnMsb_800A0018(u8 seq) {
    SndSeq *p;
    u8 loops;

    p = D_800F5B80_sndSeqs;
    p += seq;
    switch (p->data2) {
    case 0x14:
        p->nrpnState = SNDSEQ_NRPN_DATA;
        p->nrpnParam = 0;
        p->loopStatus = p->status;
        p->loopPos = p->pos;
        break;
    case 0x1E:
        loops = p->dataEntry;
        if (loops == 0x7F) {
            p->loopJump = 1;
        } else if (p->loopCount >= loops) {
            p->loopPos = 0;
            p->loopJump = 0;
            p->loopCount = 0;
        } else {
            p->loopCount = p->loopCount + 1;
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
    case 0 ... 0xF:
        p->nrpnState = 2;
        p->nrpnTone = p->data2;
        break;
    }

    p->pos = p->pos + 3;
}

void Snd_EvPitchBend_800A0130(u8 seq) {
    SndSeq *sp;
    SndVoice *ep;
    SpuVoiceRegs *tp;
    s16 pitch;
    u16 i;

    sp = D_800F5B80_sndSeqs;
    sp += seq;
    D_800B4EA0_sndChannel->bend = D_800E1914_sndSeqData[sp->pos + 1];

    for (i = 0; i < 0x18; i++) {
        ep = D_800E08B0_sndVoices.v + i;
        if (ep->midiCh == (sp->status & 0xF) && ep->bank == sp->bank &&
            ep->seq == seq && ep->active == 1) {
            pitch = Snd_CalcPitch_8009E674(ep->root, ep->note, ep->fine,
                                D_800B4EA0_sndChannel->bend, ep->bendRange);
            tp = D_800E1934_spuRegs->voice;
            tp += i;
            tp->pitch = pitch;
            ep->bend = D_800E1914_sndSeqData[sp->pos + 1];
        }
    }

    sp->pos += 2;
}

void Snd_ReadDeltaTime_800A029C(u8 seq) {
    SndSeq *p;
    SndCtl *cfg;
    u8 *data;
    u16 i;
    u32 c;
    s32 period;
    s32 base;
    s32 v;
    s32 r;

    i = 0;
    p = D_800F5B80_sndSeqs;
    cfg = &D_800F7680_sndCtl;
    p += seq;
    data = D_800E1914_sndSeqData;
    do {
        c = data[p->pos];
        p->pos++;
        p->wait <<= 7;

        if (c & 0x80) {
            p->wait |= c & 0x7F;
        } else {
            p->wait = c | p->wait;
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

s32 Snd_ReadEvent_800A049C(u8 seq) {
    SndSeq *p;
    u8 c;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];
    c = D_800E1914_sndSeqData[p->pos];
    if (c & 0x80) {
        p->runStatus = c;
        p->status = D_800E1914_sndSeqData[p->pos];
    } else {
        p->pos = p->pos - 1;
        p->status = p->runStatus;
    }

    *((u8 *)p + offsetof(SndSeq, data1)) = D_800E1914_sndSeqData[p->pos + 1];
    *((u8 *)p + offsetof(SndSeq, data2)) = D_800E1914_sndSeqData[p->pos + 2];
    *((u8 *)p + offsetof(SndSeq, data3)) = D_800E1914_sndSeqData[p->pos + 3];
    return 0;
}

// ---- Voices, SPU transfers, volumes and fades ----------------------------

void Snd_FreeVoices_800A056C(void) {
    SndCtl *g;
    SpuVoiceRegs *e;
    SndSeq *p;
    u16 i;
    u16 j;

    g = &D_800F7680_sndCtl;
    p = D_800F5B80_sndSeqs;
    for (i = 0; i < 0x18; i++, p++) {
        if (p->seDone == 1) {
            if (p->seActive == p->seDone) {
                for (j = 0; j < 0x18; j++) {
                    if (D_800E08B0_sndVoices.w[j][3] == i) {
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
                p->seActive = 0;
                g->sePending = 0;
            }
        }

    next:
        ;
    }

    for (i = 0; i < 0x18; i++) {
        e = D_800E1934_spuRegs->voice + i;
        if ((e->adsrVol & 0x7FFF) < 0x10) {
            if (D_800E08B0_sndVoices.w[i][4] == 1) {
                if (D_800E08B0_sndVoices.w[i][0xD] != 0) {
                    g->seVoices -= (g->seVoices != 0);
                }

                for (j = 0; j < 0x18; j++) {
                    if ((D_800E08B0_sndVoices.w[i][5] < D_800E08B0_sndVoices.w[j][5]) && (D_800E08B0_sndVoices.w[j][5] != 0xFFFF)) {
                        D_800E08B0_sndVoices.w[j][5] = D_800E08B0_sndVoices.w[j][5] - 1;
                    }
                }

                for (j = 0; j < 0x33; j++) {
                    D_800E08B0_sndVoices.w[i][j] = 0;
                }

                D_800E08B0_sndVoices.w[i][3] = 0xFFFF;
                D_800E08B0_sndVoices.w[i][0x13] = 0xFFFF;
                D_800E08B0_sndVoices.w[i][0x12] = 0xFFFF;
                D_800E08B0_sndVoices.w[i][0x11] = 0xFFFF;
                D_800E08B0_sndVoices.w[i][5] = 0xFFFF;
                D_800E08B0_sndVoices.w[i][0x27] = 0x78;
                g->voices -= (g->voices != 0);
            }
        }
    }
}

void Snd_SetDmaCallback_800A07BC(void *callback) {
    DMACallback(4, callback);
}

// The SPU DMA-complete callback, its own function right after Snd_SetDmaCallback_800A07BC, which Snd_Init_800A14CC registers it
// with (DMACallback channel 4, the SPU). Clears SPUCNT's transfer bits and dmaBusy, starts the next queued transfer,
// and calls the driver's DMA callback once the queue is empty.
void Snd_DmaDoneCallback_800A07E0(void) {
    SndCtl *ctrl;
    u16 i;
    u16 j;

    D_800E1934_spuRegs->ctrl &= 0xFFCF;
    ctrl = &D_800F7680_sndCtl;
    ctrl->dmaBusy = 0;
    // goto loop, not while: a structured loop lets loop.c hoist the queue address and
    // reorders the prologue; needed for the byte match
loop:
    if (ctrl->dmaQueued != 0) {
        if ((D_800E1840_sndDmaQueue.w[0][1] & 0x7FFFFFFF) == 0) {
            for (i = 0; i < ctrl->dmaQueued - 1; i++) {
                for (j = 0; j < 3; j++) {
                    D_800E1840_sndDmaQueue.w[i][j] = D_800E1840_sndDmaQueue.w[i + 1][j];
                }
            }

            ctrl->dmaQueued--;
            goto loop;
        }

        if ((s32)D_800E1840_sndDmaQueue.w[0][1] < 0) {
            Snd_StartSpuDma_800A132C(1, D_800E1840_sndDmaQueue.w[0][0], D_800E1840_sndDmaQueue.w[0][1] & 0x7FFFFFFF, D_800E1840_sndDmaQueue.w[0][2]);
        } else {
            Snd_StartSpuDma_800A132C(0, D_800E1840_sndDmaQueue.w[0][0], D_800E1840_sndDmaQueue.w[0][1], D_800E1840_sndDmaQueue.w[0][2]);
        }

        for (i = 0; i < ctrl->dmaQueued - 1; i++) {
            for (j = 0; j < 3; j++) {
                D_800E1840_sndDmaQueue.w[i][j] = D_800E1840_sndDmaQueue.w[i + 1][j];
            }
        }

        ctrl->dmaQueued--;
        return;
    }

    if (ctrl->dmaCallbackOn != 0) {
        D_800B4EAC_sndDmaCallback();
    }
}

void Snd_UpdateVoiceVolume_800A09E0(u16 voice) {
    SndSeq *f;
    SndVoice *base;
    SndVoice *e;
    s32 off;

    f = D_800F5B80_sndSeqs;
    base = D_800E08B0_sndVoices.v;
    e = &base[voice];
    f += e->seq;

    if (e->isSE != 0) {
        D_800E1930_sndBankHeader = D_800E1240_sndBanks.b[f->bank].hdr;
        D_800B4EA0_sndChannel = (SndChannel *)((u8 *)D_800E1240_sndBanks.b[f->bank].hdr + D_800E1930_sndBankHeader->seProgOff + (e->midiCh * 16 + 16));
    } else {
        D_800B4EA0_sndChannel = (SndChannel *)(f->data + (e->midiCh * 16 + 16));
    }

    D_800E08B0_sndVoices.v[voice].volChan = D_800B4EA0_sndChannel->outVol;
    off = voice * 16;
    ((SpuVoiceRegs *)((u8 *)D_800E1934_spuRegs + off))->volL = Snd_VoiceSpuVolume_800A0B44(voice, 0);
    ((SpuVoiceRegs *)((u8 *)D_800E1934_spuRegs + off))->volR = Snd_VoiceSpuVolume_800A0B44(voice, 1);
}

s16 Snd_VoiceSpuVolume_800A0B44(u16 voice, u16 side) {
    s32 temp;
    s16 tmp;
    s16 val;
    u16 flag;

    temp = D_800E08B0_sndVoices.w[voice][0x14] * D_800E08B0_sndVoices.w[voice][0x15];
    temp = temp * D_800E08B0_sndVoices.w[voice][0x16];
    temp = temp * D_800E08B0_sndVoices.w[voice][0x17];
    tmp = ((temp >> 14) * D_800E08B0_sndVoices.w[voice][side + 0x18]) >> 7;
    flag = D_800E08B0_sndVoices.w[voice][0x25];
    val = tmp;

    if (flag != 0) {
        val = (tmp >> 7) | (flag << 8);
    }

    return val;
}

// func_800A0BEC (0x800A0BEC, Snd_LerpU8) stays its own file: a frozen legacy source, tools/data/legacy_asm.json.
void Snd_StepFades_800A0C44(u8 seq) {
    SndSeq *p;
    s16 count;
    u8 i;
    u8 j;

    p = D_800F5B80_sndSeqs;
    p += seq;
    count = 0;

    if (p->fading != 0) {
        if (p->fade.f.mOn[0] != 0) {
            D_800B4EA4_sndCurData = p->data;
            if (*D_800B4EA4_sndCurData != p->fade.f.mTarget[0]) {
                if (p->fade.f.mLeft[0] != 0) {
                    *D_800B4EA4_sndCurData = Snd_LerpU8_800A0BEC(p->fade.f.mTarget[0], p->fade.f.mFrom[0], p->fade.f.mLen[0], p->fade.f.mLeft[0]);
                    p->fade.f.mLeft[0]--;
                } else {
                    *D_800B4EA4_sndCurData = p->fade.f.mTarget[0];
                }

                Snd_SetSeqVolume_800A2508(seq, *D_800B4EA4_sndCurData);
                count++;
            }
        }

        D_800B4EA0_sndChannel = (SndChannel *)(p->data + offsetof(SndSeqFile, ch));

        for (i = 0; i < 16; i++) {
            if (D_800B4EA0_sndChannel->volume != p->fade.f.target[i] && p->fade.f.on[i] == 1) {
                if (p->fade.f.left[i] != 0) {
                    D_800B4EA0_sndChannel->volume = Snd_LerpU8_800A0BEC(p->fade.f.target[i], p->fade.f.from[i], p->fade.f.len[i], p->fade.f.left[i]);
                    p->fade.f.left[i]--;
                } else {
                    D_800B4EA0_sndChannel->volume = p->fade.f.target[i];
                }

                Snd_SetChannelVolume_800A10F8(seq, i, D_800B4EA0_sndChannel->volume);
                count++;
            }

            D_800B4EA0_sndChannel++;
        }

        if (count == 0) {
            for (i = 0; i < 10; i++) {
                for (j = 0; j < 16; j++) {
                    p->fade.rows[i][j] = 0;
                }
            }

            if (p->fadeStop != 0) {
                p->fadeStop = 0;
                Snd_StopOrPauseSeq_800A2C4C(seq, 1);
            }

            p->fading = 0;
        }
    }
}

s16 Snd_StartFade_800A0E90(s16 seq, s16 frames, u16 ch, s16 target) {
    SndSeq *p;
    u8 ret;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];

    if (ch == 0xFFFF) {
        D_800B4EA4_sndCurData = p->data;
        p->fade.f.mOn[0] = 1;
        p->fade.f.mTarget[0] = target;
        p->fade.f.mLeft[0] = frames;
        p->fade.f.mLen[0] = frames;
        p->fade.f.mFrom[0] = D_800B4EA4_sndCurData[0];
        ret = D_800B4EA4_sndCurData[0];
    } else {
        D_800B4EA0_sndChannel = (SndChannel *)(p->data + (ch * 0x10 + 0x10));
        p->fade.f.on[ch] = 1;
        p->fade.f.target[ch] = target;
        p->fade.f.left[ch] = frames;
        p->fade.f.len[ch] = frames;
        p->fade.f.from[ch] = D_800B4EA0_sndChannel->volume;
        ret = D_800B4EA0_sndChannel->volume;
    }

    p->fading = 1;
    return ret;
}

void Snd_StepMasterFade_800A0F64(void) {
    SndCtl *p = &D_800F7680_sndCtl;
    u16 count;
    u16 count2;
    s16 dx;
    s16 dy;
    s32 diff;

    if (p->fadeIn != 0) {
        count = D_800B44E2_sndMasterFadeCount;
        if (count == p->fadeLen) {
            D_800B44E2_sndMasterFadeCount = 0;
            p->fadeIn = 0;
        } else {
            dx = p->fadeInVol * D_800B44E2_sndMasterFadeCount / p->fadeLen;
            D_800B44E2_sndMasterFadeCount = count + 1;
            Snd_SetMasterVolume_800A24C0(dx, dx);
        }
    }

    if (p->fadeOut != 0) {
        count2 = D_800B44E2_sndMasterFadeCount;
        if (count2 == p->fadeLen) {
            D_800B44E2_sndMasterFadeCount = 0;
            p->fadeOut = 0;
        } else {
            diff = p->fadeLen - D_800B44E2_sndMasterFadeCount;
            dx = p->fadeOutL * diff / p->fadeLen;
            dy = p->fadeOutR * diff / p->fadeLen;
            D_800B44E2_sndMasterFadeCount = count2 + 1;
            Snd_SetMasterVolume_800A24C0(dx, dy);
        }
    }
}

void Snd_SetChannelVolume_800A10F8(s16 seq, s16 ch, s16 vol) {
    SndSeq *sp;
    u32 base;
    SndVoice *ep;
    u16 i;
    u16 state;

    sp = D_800F5B80_sndSeqs;
    sp += seq;
    base = PTOI(u32, D_800E08B0_sndVoices.v);
    D_800B4EA4_sndCurData = sp->data;
    D_800B4EA0_sndChannel = (SndChannel *) (sp->data + (ch * 0x10 + 0x10));
    D_800B4EA0_sndChannel->volume = vol;
    D_800B4EA0_sndChannel->outVol = (vol * *D_800B4EA4_sndCurData) >> 7;
    i = 0;
    state = 1;

    for (; i < 0x18; i++) {
        ep = (SndVoice *) (i * sizeof(SndVoice) + base);
        if (ep->active == state && ep->isSE == 0 && ep->bank == sp->bank &&
            ep->seq == seq && ep->midiCh == ch) {
            Snd_UpdateVoiceVolume_800A09E0(i);
        }
    }
}

short Snd_MaxVolume_800A1254(short a, short b) {
    if (b < a) {
        return a;
    }

    return b;
}

short Snd_ClampVolume_800A127C(short limit, short value)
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

s16 Snd_ApplyVolScale_800A12DC(u16 vol, s32 scale) {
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

s16 Snd_StartSpuDma_800A132C(u8 dir, u32 addr, u32 size, u32 spuAddr) {
    u32 v = 0;
    SndCtl *st = &D_800F7680_sndCtl;
    u16 ctl;
    u32 dpcr;
    s32 chcr;
    s16 n;

#ifdef APE_NATIVE
    st->dmaBusy = 0;
    n = (size >> 6) + ((size & 0x3F) != 0);
    return n;
#endif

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

    v = D_800E1934_spuRegs->ctrl;
    D_800E1934_spuRegs->xferAddr = spuAddr >> 3;
    st->dmaBusy = 1;
    v &= 0xFFCF;
    v |= ctl;
    Snd_SpinDelay_8009D87C(1);
    D_800E1934_spuRegs->ctrl = v;
    Snd_SpinDelay_8009D87C(1);
    *D_800E1910_spuDelayReg = (*D_800E1910_spuDelayReg & 0xF0FFFFFF) | dpcr;
    Snd_SpinDelay_8009D87C(1);
    *D_800E1900_spuDmaMadr = addr;
    n = size & 0x3F;
    n = (size >> 6) + (n != 0);
    *D_800E1904_spuDmaBcr = (n << 16) | 0x10;
    v = chcr | 0x01000200;
    *D_800E1908_spuDmaChcr = v;
    return n;
}

s32 Snd_TickLock_800A1458(s32 lock) {
    if (lock < 2) {
        D_800B44E4_sndTickLock = lock;
    }

    return D_800B44E4_sndTickLock;
}

s32 Snd_WaitTickIdle_800A1478(void) {
    u32 i;

    i = 0;

    while (Snd_TickLock_800A1458(2) != 0) {
        if (i > 0x89CFFU) {
            return 1;
        }

        i++;
    }

    return 0;
}

// ---- Init, shutdown, the transfer queue and banks ------------------------

void Snd_Init_800A14CC(void) {
    SndCtl *ctrl = &D_800F7680_sndCtl;
    volatile u16 *spu = (volatile u16 *)PSX_IO(0x1F801C00);
    Bytes16 buf = D_800A6B80_spuDummyBlock;
    u16 i;
    u16 j;

    for (i = 0; i < 0x100; i++) {
        spu[i] = 0;
    }

    D_800E1934_spuRegs = (SpuRegs *)PSX_IO(0x1F801C00);
    D_800E1900_spuDmaMadr = (u32 *)PSX_IO(0x1F8010C0);
    D_800E1904_spuDmaBcr = (u32 *)PSX_IO(0x1F8010C4);
    D_800E1908_spuDmaChcr = (u32 *)PSX_IO(0x1F8010C8);
    D_800E190C_dmaDpcr = (volatile u32 *)PSX_IO(0x1F8010F0);
    D_800E1910_spuDelayReg = (u32 *)PSX_IO(0x1F801014);
    D_800E1934_spuRegs->xferCtrl = 4;
    EnterCriticalSection();
    Snd_SetDmaCallback_800A07BC(Snd_DmaDoneCallback_800A07E0);
    ctrl->spuEvent = (s32)OpenEvent(HwSPU, EvSpCOMP, EvMdNOINTR, 0);
    EnableEvent((void *)ctrl->spuEvent);
    ExitCriticalSection();
    *D_800E190C_dmaDpcr |= 0xB0000;
    ctrl->seVoiceMax = 8;
    ctrl->voices = 0;
    ctrl->seVoices = 0;
    ctrl->rate = 0x3C;
    D_800E1934_spuRegs->ctrl = 0xC000;
    Snd_SpinDelay_8009D87C(2);
    Snd_QueueSpuWrite_800A1910(PTOI(u32, &buf), 0x1010, 0x10);

    while (Snd_GetDmaBusy_800A1B04() != 0) {
    }

    for (i = 0; i < 0x18; i++) {
        D_800E1934_spuRegs->voice[i].volL = 0;
        D_800E1934_spuRegs->voice[i].volR = 0;
        D_800E1934_spuRegs->voice[i].pitch = 0x1000;
        D_800E1934_spuRegs->voice[i].addr = 0x1010;
        D_800E1934_spuRegs->voice[i].adsr1 = 0;
        D_800E1934_spuRegs->voice[i].adsr2 = 0;
    }

    D_800E1934_spuRegs->keyOnLo = 0xFFFF;
    D_800E1934_spuRegs->keyOnHi = 0xFF;
    Snd_SpinDelay_8009D87C(4);
    D_800E1934_spuRegs->keyOffLo = 0xFFFF;
    D_800E1934_spuRegs->keyOffHi = 0xFF;

    for (i = 0; i < 0x18; i++) {
        for (j = 0; j < 0x32; j++) {
            D_800E08B0_sndVoices.w[i][j] = 0;
        }
    }

    for (i = 0; i < 0x7F; i++) {
        for (j = 0; j < 3; j++) {
            D_800E1240_sndBanks.w[i][j] = 0;
        }
    }

    for (i = 0; i < 0x18; i++) {
        D_800E08B0_sndVoices.w[i][0x27] = 0x78;
    }
}

void Snd_Shutdown_800A17F8(void) {
    SndCtl *p;
    u16 i;
    u16 j;

    p = &D_800F7680_sndCtl;
    *(s32 *)&D_800E1934_spuRegs->keyOffLo = 0;
    *(s32 *)&D_800E1934_spuRegs->reverbVolL = 0;
    *(s32 *)&D_800E1934_spuRegs->mainVolL = 0;
    D_800E1934_spuRegs->ctrl = 0;
    D_800E1934_spuRegs->xferCtrl = 0;
    EnterCriticalSection();
    CloseEvent(p->spuEvent);
    ExitCriticalSection();

    for (i = 0; i < 24; i++) {
        for (j = 0; j < 50; j++) {
            D_800E08B0_sndVoices.w[i][j] = 0;
        }
    }

    for (i = 0; i < 127; i++) {
        for (j = 0; j < 3; j++) {
            D_800E1240_sndBanks.w[i][j] = 0;
        }
    }
}

s16 Snd_QueueSpuWrite_800A1910(u32 src, u32 spu, u32 size) {
    SndCtl *ctrl = &D_800F7680_sndCtl;
    s16 ret;

    if (spu > 0x80000 || size > 0x80000 || (src & 3)) {
        // goto fail / end: one shared exit; an if/else chain setting ret lays the blocks out differently; needed for the byte match
        goto fail;
    }

    if (ctrl->dmaBusy != 0) {
        if (++ctrl->dmaQueued <= 0x20) {
            D_800E1840_sndDmaQueue.x[ctrl->dmaQueued - 1].addr = src;
            D_800E1840_sndDmaQueue.x[ctrl->dmaQueued - 1].size = size;
            D_800E1840_sndDmaQueue.x[ctrl->dmaQueued - 1].spu = spu;
            ret = 0;
            goto end;
        }

        ctrl->dmaQueued--;
        goto fail;
    }

    Snd_StartSpuDma_800A132C(0, src, size, spu);
    ret = 1;
    goto end;
fail:
    ret = -1;
end:
    return ret;
}

s16 Snd_QueueSpuRead_800A1A0C(u32 spu, u32 dst, u32 size) {
    SndCtl *ctrl = &D_800F7680_sndCtl;
    s16 ret;

    if (spu > 0x80000 || size > 0x80000) {
        // goto fail / end: one shared exit, as in Snd_QueueSpuWrite; an if/else chain lays the blocks out differently; needed for the byte match
        goto fail;
    }

    if (ctrl->dmaBusy != 0) {
        if (++ctrl->dmaQueued <= 0x20) {
            D_800E1840_sndDmaQueue.x[ctrl->dmaQueued - 1].addr = dst;
            D_800E1840_sndDmaQueue.x[ctrl->dmaQueued - 1].size = size | 0x80000000;
            D_800E1840_sndDmaQueue.x[ctrl->dmaQueued - 1].spu = spu;
            ret = 0;
            goto end;
        }

        ctrl->dmaQueued--;
        goto fail;
    }

    Snd_StartSpuDma_800A132C(1, dst, size, spu);
    ret = 1;
    goto end;
fail:
    ret = -1;
end:
    return ret;
}

s16 Snd_GetDmaBusy_800A1B04(void) {
    return D_800F769C_sndDmaBusy;
}

void Snd_SetDmaQueueCallback_800A1B14(s32 callback) {
    SndCtl *p = &D_800F7680_sndCtl;

    if (callback == 0) {
        p->dmaCallbackOn = 0;
    } else {
        D_800B4EAC_sndDmaCallback = (void (*)(void))callback;
        p->dmaCallbackOn = 1;
    }
}

s16 Snd_OpenBank_800A1B3C(u32 src, SndBankHdr *hdr, u32 spu) {
    SndCtl *ctrl = &D_800F7680_sndCtl;
    u32 size;
    u16 i;
    s16 ret;

    if (src & 3) {
        // goto fail: the checks share one failure exit; early returns sign-extend at each return; needed for the byte match
        goto fail;
    }

    if (PTOI(u32, hdr)& 3) {
        goto fail;
    }

    if (spu > 0x80000) {
        goto fail;
    }

    if (spu & 0xF) {
        goto fail;
    }

    size = hdr->sampleSize;

    if (hdr->magic != 0x64685353) {
        goto fail;
    }

    if (ctrl->dmaBusy != 0) {
        if (++ctrl->dmaQueued <= 0x20) {
            D_800E1840_sndDmaQueue.x[ctrl->dmaQueued - 1].addr = src;
            D_800E1840_sndDmaQueue.x[ctrl->dmaQueued - 1].size = size;
            D_800E1840_sndDmaQueue.x[ctrl->dmaQueued - 1].spu = spu;
        } else {
            ctrl->dmaQueued--;
            goto fail;
        }
    } else if (size != 0) {
        Snd_StartSpuDma_800A132C(0, src, size, spu);
    } else {
        ctrl->dmaBusy = 0;
    }

    for (i = 0; i < 0x7F; i++) {
        if (D_800E1240_sndBanks.b[i].used == 0) {
            D_800E1240_sndBanks.b[i].used = 1;
            D_800E1240_sndBanks.b[i].hdr = hdr;
            D_800E1240_sndBanks.b[i].spuAddr = spu >> 3;
            break;
        }
    }

    ret = i;
    // shared ret/exit: early returns sign-extend at each return; needed for the byte match
    goto end;
fail:
    ret = -1;
end:
    return ret;
}

s16 Snd_OpenBankNoDma_800A1CE4(SndBankHdr *hdr, u32 spu) {
    SndBank *e;
    s16 i;

    if (PTOI(u32, hdr)& 3 || spu > 0x80000 || spu & 0xF) {
        // goto found / fail: the claim block sits after the search; doing it inside the loop and returning changes the code; needed for the byte match
        goto fail;
    }

    if (hdr->magic == 0x64685353) {
        for (i = 0; i < 0x7F; i++) {
            e = &D_800E1240_sndBanks.b[i];
            if (e->used == 0) {
                goto found;
            }
        }
    }

    return -1;
found:
    e->used = 1;
    e->hdr = hdr;
    e->spuAddr = spu >> 3;
    return i;
fail:
    return -1;
}

int Snd_IsDmaBusy_800A1D88(void)
{
    int busy;
    int ret;

    busy = Snd_GetDmaBusy_800A1B04();
    ret = (busy << 16) >> 16;
    return ret;
}

s16 Snd_CloseBank_800A1DAC(s16 bank) {
    s16 i;

    if ((bank & 0xFF80) == 0) {
        if (D_800E1240_sndBanks.b[bank].used == 1) {
            for (i = 0; i < 0x18; i++) {
                if (D_800E08B0_sndVoices.v[i].active == 1 && D_800E08B0_sndVoices.v[i].bank == bank) {
                    return -1;
                }
            }

            D_800E1240_sndBanks.b[bank].used = 0;
            D_800E1240_sndBanks.b[bank].hdr = 0;
            D_800E1240_sndBanks.b[bank].spuAddr = 0;
            return 0;
        }
    }

    return -1;
}

s16 Snd_OpenSeq_800A1E90(s16 bank, u8 *data) {
    SndSeq *p = D_800F5B80_sndSeqs;
    u16 i;
    u16 j;
    u16 *h;

    if ((PTOI(s32, data)& 3) == 0) {
        if (!(bank & 0xFF80) && *(s32 *)(data + offsetof(SndSeqFile, magic)) == 0x71735353) {
            i = 0;
            for (; i < 0x18; i++, p++) {
                if ((*(s32 *)&p->loaded & 0xFF00FF) == 0) {
                    if (D_800E1240_sndBanks.b[bank].used == 0) {
                        break;
                    }

                    p->seActive = 0;
                    p->sePlaying = 0;
                    D_800E1914_sndSeqData = data;
                    p->loaded = 1;
                    p->wait = 0;
                    p->data = data;
                    p->pos = 0x110;
                    p->status = D_800E1914_sndSeqData[offsetof(SndSeqFile, events)];
                    p->data1 = D_800E1914_sndSeqData[p->pos + 1];
                    p->data2 = D_800E1914_sndSeqData[p->pos + 2];
                    p->runStatus = p->status;
                    p->bank = bank;

                    for (j = 0; j < 0x10; j++) {
                        D_800E1914_sndSeqData[j * sizeof(SndChannel) + offsetof(SndSeqFile, ch[0].outVol)] = (D_800E1914_sndSeqData[0] * D_800E1914_sndSeqData[j * sizeof(SndChannel) + offsetof(SndSeqFile, ch[0].volume)]) >> 8;
                    }

                    h = (u16 *)(data + offsetof(SndSeqFile, resolution));
                    p->resolution = h[0];
                    p->tempo = h[1];
                    // goto done leaves both the ifs and the loop to the shared return; a return i there changes the code; needed for the byte match
                    goto done;
                }
            }
        }
    }

    i = -1;
done:
    return i;
}

s16 Snd_CloseSeq_800A201C(s16 seq) {
    SndSeq *p;
    s16 ret;

    p = D_800F5B80_sndSeqs;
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

s16 Snd_SetSEVoiceLimit_800A206C(s16 limit) {
    SndCtl *p;
    u16 i;
    u16 count;

    p = &D_800F7680_sndCtl;
    count = 0;

    if (limit < 0x19) {
        for (i = 0; i < 0x18; i++) {
            if (D_800E08B0_sndVoices.v[i].isSE != 0) {
                count++;
            }
        }

        if (count > limit) {
            limit = -1;
        } else {
            p->seVoiceMax = limit;
            limit = 0;
        }
    } else {
        limit = -1;
    }

    return limit;
}

void Snd_SetReverbType_800A2110(s16 type) {
    u16 *spu = (u16 *)PSX_IO(0x1F801C00);
    u16 *p;
    u16 i;
    s32 k;
    s16 n;

    D_800F76B0_sndReverbType = type;

    if (type != 0) {
        n = type - 1;
        spu[0x19A / 2] = 0;
        spu[0x198 / 2] = 0;
        spu[0x1AA / 2] |= 0x80;
        spu[0x1A2 / 2] = D_800B4290_sndReverbTable[n * 33];

        for (i = 0; i < 32; i++) {
            p = &spu[0x1C0 / 2 + i];
            k = i + 1;
            *p = D_800B4290_sndReverbTable[n * 33 + k];
        }

        return;
    }

    spu[0x18A / 2] = 0;
    spu[0x188 / 2] = 0;
    spu[0x186 / 2] = 0;
    spu[0x184 / 2] = 0;
    spu[0x1AA / 2] &= 0xFF7F;
}

void Snd_SetReverbDepth_800A21D4(s16 depthL, s16 depthR) {
    SpuRegs *spu;
    s16 left;
    s16 right;

    spu = (SpuRegs *)PSX_IO(0x1F801C00);

    if (D_800F7680_sndCtl.reverbType != 0) {
        if (depthL < 0x80) {
            if (depthR < 0x80) {
                left = depthL << 8;
                right = depthR << 8;

                if (D_800F7680_sndCtl.mono != 0) {
                    right = Snd_MaxVolume_800A1254(depthL << 8, depthR << 8);
                    left = right;
                }

                spu->reverbVolL = left;
                spu->reverbVolR = right;
            }
        }
    }
}

void Snd_SetReverbDelay_800A2264(short value)
{
    volatile unsigned short *spu = (volatile unsigned short *)PSX_IO(0x1F801C00);
    int first;
    int second;

    if (D_800F76B0_sndReverbType == SPU_REV_MODE_ECHO || D_800F76B0_sndReverbType == SPU_REV_MODE_DELAY) {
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

void Snd_SetReverbFeedback_800A230C(short value)
{
    volatile unsigned short *spu = (volatile unsigned short *)PSX_IO(0x1F801C00);

    if (D_800F76B0_sndReverbType == SPU_REV_MODE_ECHO || D_800F76B0_sndReverbType == SPU_REV_MODE_DELAY) {
        if (value < 128)
            spu[0x1CE / 2] = value * 0x8100 / 127;
    }
}

void Snd_SetMono_800A2374(s16 on) {
    D_800F76B2_sndMono = on;
}

void Snd_SetTickRate_800A2380(s16 mode) {
    SndCtl *p = &D_800F7680_sndCtl;

    switch (mode) {
    case 0:
        p->rate = 0x3C;
        break;
    case 1:
        p->rate = 0x32;
        break;
    }
}

s32 Snd_GetActiveMask_800A23BC(s16 mode) {
    s32 mask = 0;
    u16 i;
    s32 bit;
    SndVoice *e;
    SndSeq *p = D_800F5B80_sndSeqs;

    for (i = 0; i < 24U; i++, p++) {
        switch (mode) {
        case 0:
            e = &D_800E08B0_sndVoices.v[i];
            bit = 0;

            if (e->isSE == 1) {
                bit = e->active == 1;
            }

            mask |= bit << i;
            break;
        case 1:
            e = &D_800E08B0_sndVoices.v[i];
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

void Snd_SetMasterVolume_800A24C0(s32 left, s32 right) {
    s32 volL;
    s16 volR;

    if (left & 0x80) {
        volL = (left << 7) + 0x7FFF;
    } else {
        volL = left << 7;
    }

    if (right & 0x80) {
        volR = (right << 7) + 0x7FFF;
    } else {
        volR = right << 7;
    }

    D_800E1934_spuRegs->mainVolL = volL;
    D_800E1934_spuRegs->mainVolR = volR;
}

s16 Snd_SetSeqVolume_800A2508(s16 seq, s16 vol) {
    u16 ret;
    SndSeq *p;
    SndVoice *e;
    u32 base;
    u16 i;
    u16 state;
    s16 idx;

    p = D_800F5B80_sndSeqs;

    if (seq < 0x18) {
        if (vol < 0x80) {
            p += seq;
            if (p->loaded != 0) {
                D_800B4EA4_sndCurData = p->data;
                ret = *D_800B4EA4_sndCurData;
                *D_800B4EA4_sndCurData = vol;
                D_800B4EA0_sndChannel = (SndChannel *)(p->data + offsetof(SndSeqFile, ch));

                for (i = 0; i < 0x10; i++) {
                    D_800B4EA0_sndChannel->outVol = (D_800B4EA0_sndChannel->volume * vol) >> 7;
                    D_800B4EA0_sndChannel++;
                }

                i = 0;
                base = PTOI(u32, D_800E08B0_sndVoices.v);
                state = 1;
                idx = seq;

                for (; i < 0x18; i++) {
                    e = (SndVoice *) (i * sizeof(SndVoice) + base);
                    if (e->active == state && e->bank == p->bank && e->isSE == 0 && e->seq == idx) {
                        Snd_UpdateVoiceVolume_800A09E0(i);
                    }
                }
            } else {
                ret = 0xFFFF;
            }
        } else {
            ret = 0xFFFF;
        }
    } else {
        ret = 0xFFFF;
    }

    return ret;
}

s16 Snd_FadeChannel_800A26AC(s16 seq, s16 ch, s16 target, s16 frames) {
    SndSeq *p;

    p = D_800F5B80_sndSeqs;
    p += seq;
    if (p->loaded != 0) {
        return Snd_StartFade_800A0E90(seq, frames, ch, target);
    }

    return -1;
}

s16 Snd_SetBankSEVolume_800A2720(s16 id, s16 vol) {
    SndBank *e;
    SndBank *base;
    SndBankHdr *h;
    s32 off;
    u16 i;
    u16 t;
    s16 ret;

    base = D_800E1240_sndBanks.b;
    e = &base[id];
    h = e->hdr;
    D_800E1930_sndBankHeader = h;

    if (e->used == 1 && (off = h->seProgOff) != -1 && !(id & 0xFF80) && vol < 0x80) {
        D_800B4EA4_sndCurData = (u8 *)e->hdr + off;
        ret = *D_800B4EA4_sndCurData;
        *D_800B4EA4_sndCurData = vol;
        D_800B4EA0_sndChannel = ((SndSeData *)((u8 *)e->hdr + D_800E1930_sndBankHeader->seProgOff))->ch;

        for (i = 0; i < 0x18; i++) {
            D_800B4EA0_sndChannel->outVol = (D_800B4EA0_sndChannel->volume * vol) >> 7;
            D_800B4EA0_sndChannel++;
        }

        for (i = 0; i < 0x18; i++) {
            t = D_800E08B0_sndVoices.v[i].active;
            if (t == 1 && D_800E08B0_sndVoices.v[i].isSE == t && D_800E08B0_sndVoices.v[i].bank == id) {
                Snd_UpdateVoiceVolume_800A09E0(i);
            }
        }
    } else {
        ret = -1;
    }

    return ret;
}

s16 Snd_StartMasterFadeIn_800A28D0(s16 a, s16 b) {
    SndCtl *ctrl = &D_800F7680_sndCtl;
    s16 ret;

    if (a < 0x100) {
        ret = -1;

        if (b < 0x80 && ctrl->fadeOut == 0) {
            Snd_SetMasterVolume_800A24C0(0, 0);
            ret = 0;
            ctrl->fadeIn = 1;
            ctrl->fadeLen = a;
            ctrl->fadeInVol = b;
        }
    } else {
        ret = -1;
    }

    return ret;
}

s16 Snd_StartMasterFadeOut_800A2970(s16 a) {
    SndCtl *ctrl = &D_800F7680_sndCtl;
    s16 ret;

    ret = -1;

    if (a < 0x100 && ctrl->fadeIn == 0) {
        ctrl->fadeOut = 1;
        ctrl->fadeLen = a;
        ctrl->fadeOutL = D_800E1934_spuRegs->curVolL >> 8;
        ctrl->fadeOutR = D_800E1934_spuRegs->curVolR >> 8;
        ret = 0;
    }

    return ret;
}

void Snd_SetInputEnable_800A29DC(s16 on, s16 cd) {
    if (on != 0) {
        if (cd != 0) {
            D_800E1934_spuRegs->ctrl |= 1;
        } else {
            D_800E1934_spuRegs->ctrl |= 2;
        }
    } else {
        if (cd != 0) {
            D_800E1934_spuRegs->ctrl &= ~1;
        } else {
            D_800E1934_spuRegs->ctrl &= ~2;
        }
    }
}

void Snd_SetInputReverb_800A2A68(s16 on, s16 cd) {
    if (on != 0) {
        if (cd != 0) {
            D_800E1934_spuRegs->ctrl |= 4;
        } else {
            D_800E1934_spuRegs->ctrl |= 8;
        }
    } else {
        if (cd != 0) {
            D_800E1934_spuRegs->ctrl &= ~4;
        } else {
            D_800E1934_spuRegs->ctrl &= ~8;
        }
    }
}

void Snd_SetCDVolume_800A2AF4(s16 left, s16 right) {
    s16 volL;
    s16 volR;

    volL = left << 8;
    volR = right << 8;

    if (D_800F76B2_sndMono != 0) {
        volR = Snd_MaxVolume_800A1254(left << 8, right << 8);
        volL = volR;
    }

    D_800E1934_spuRegs->cdVolL = volL;
    D_800E1934_spuRegs->cdVolR = volR;
}

void Snd_SetExtVolume_800A2B50(s16 left, s16 right) {
    s16 volL;
    s16 volR;

    volL = left << 8;
    volR = right << 8;

    if (D_800F76B2_sndMono != 0) {
        volR = Snd_MaxVolume_800A1254(left << 8, right << 8);
        volL = volR;
    }

    D_800E1934_spuRegs->extVolL = volL;
    D_800E1934_spuRegs->extVolR = volR;
}

// ---- Sequence and sound-effect playback ----------------------------------

void Snd_PlaySeq_800A2BAC(s16 seq) {
    SndSeq *p;
    SndBankHdr *hdr;
    u8 mode;
    s32 tmp;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];
    hdr = D_800E1240_sndBanks.b[p->bank].hdr;
    D_800E1930_sndBankHeader = hdr;
    mode = p->loaded;
    if (mode == 1) {
        if (hdr->progOff != -1) {
            tmp = D_800E1240_sndBanks.b[p->bank].used;
            if (tmp == mode) {
                p->playing = tmp;
                p->paused = 0;
            }
        }
    }

    p->stopped = 0;
}

void Snd_StopOrPauseSeq_800A2C4C(s16 seq, s16 mode) {
    SndSeq *p;
    SndVoice *e;
    u16 flag;
    u16 i;
    s32 t;

    flag = 0;
    p = D_800F5B80_sndSeqs;
    p = &p[seq];
    D_800E1930_sndBankHeader = D_800E1240_sndBanks.b[p->bank].hdr;

    if (p->loaded != 1) {
        return;
    }

    if (D_800E1930_sndBankHeader->progOff == -1) {
        return;
    }

    if ((t = D_800E1240_sndBanks.b[p->bank].used) != 1) {
        return;
    }

    switch (mode) {
    case 1:
        flag = 1;
    case 0:
        // do/while(0): loop-depth weight gives p s1 ahead of i; needed for the byte match
        do {
            p->pos = 0x110;
            p->playing = 0;
            p->stopped = t;
            p->paused = 0;
        } while (0);

        p->loopCount = 0;
        break;
    case 2:
        if (p->playing != 0) {
            p->playing = 0;
            p->paused = 1;
            break;
        }

        if (p->stopped == 1) {
            break;
        }

        p->playing = 1;
        p->paused = 0;
        return;
    case 3:
        if (p->playing == 0) {
            if (p->stopped == 1) {
                return;
            }

            p->playing = 1;
            p->paused = 0;
            return;
        }

        p->playing = 0;
        p->paused = 1;
        return;
    default:
        return;
    }

    for (i = 0; i < 0x18; i++) {
        e = &D_800E08B0_sndVoices.v[i];
        if (e->seq == seq && e->isSE == 0) {
            e->active = 0;
            e->released = 1;
            e->bend = 0x40;
            e->vibOn = 0;
            e->vibDepth = 0;
            Snd_SetKeyOffBit_8009E5B8(seq, i);

            if (flag) {
                D_800E1934_spuRegs->voice[i].adsr1 = 0;
                D_800E1934_spuRegs->voice[i].adsr2 = 0;
            }
        }
    }

    D_800B4EA0_sndChannel = (SndChannel *)(p->data + offsetof(SndSeqFile, ch));

    for (i = 0; i < 0x10; i++) {
        D_800B4EA0_sndChannel->modulation = 0;
        D_800B4EA0_sndChannel++;
    }

    D_800E1934_spuRegs->keyOffLo = p->keyOffLo;
    Snd_SpinDelay_8009D87C(2);
    D_800E1934_spuRegs->keyOffHi = p->keyOffHi;
    p->keyOffHi = 0;
    p->keyOffLo = 0;
}

s32 Snd_FadeInSeq_800A2F1C(s16 seq, s16 frames, s16 target) {
    s32 idx;
    SndSeq *p;
    u8 *ptr;
    s16 ret;

    p = D_800F5B80_sndSeqs;
    idx = seq;
    p = &p[idx];
    ptr = p->data;
    D_800B4EA4_sndCurData = ptr;

    if (frames < 0x100 && target < 0x80 && (p->playing == 0 || (p->playing == 1 && *ptr < target))) {
        if (p->playing != 0) {
            p->fadeStop = 0;
        } else {
            Snd_SetSeqVolume_800A2508(idx, 0);
            Snd_PlaySeq_800A2BAC(idx);
            p->fadeStop = 0;
        }

        ret = Snd_StartFade_800A0E90(seq, frames, 0xFFFF, target);
    } else {
        ret = -1;
    }

    return ret;
}

s16 Snd_FadeSeqTo_800A3034(s16 seq, s16 frames, s16 target) {
    SndSeq *p;
    s16 ret;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];
    if (frames < 0x100 && target < 0x80 && p->playing != 0) {
        if (target == 0) {
            p->fadeStop = 1;
        }

        ret = Snd_StartFade_800A0E90(seq, frames, 0xFFFF, target);
    } else {
        ret = -1;
    }

    return ret;
}

void Snd_SetTempo_800A30C4(s16 seq, u16 tempo) {
    SndSeq *p;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];

    if (tempo <= 0x3C0) {
        p->tempo = tempo;
    }
}

s16 Snd_GetTempo_800A3100(s16 seq) {
    SndSeq *p;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];
    return p->tempo;
}

s16 Snd_GetStatus_800A312C(s16 seq) {
    SndSeq *p;
    SndCtl *ctrl;
    s16 r;
    s32 t;
    s16 u;

    p = D_800F5B80_sndSeqs;
    p = &p[seq];
    r = p->playing;
    u = r;
    u |= p->paused << 1;
    r = u;
    ctrl = &D_800F7680_sndCtl;

    if (p->fading) {
        t = u;

        if (p->fadeStop == 0) {
            t |= 4;
        }

        r = t | (p->fadeStop << 3);
    }

    return r | (ctrl->fadeIn << 4) | (ctrl->fadeOut << 5);
}

s16 Snd_GetChannelProgram_800A31B8(s16 seq, s16 ch, s16 skip) {
    SndSeq *p;
    s16 ret;

    p = D_800F5B80_sndSeqs;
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

s32 Snd_PlaySE_800A3238(s32 bank, s32 prog, s32 key) {
    s32 ret;

    if (Snd_WaitTickIdle_800A1478() == 0) {
        ret = Snd_StartSE_8009EA20(bank & 0xFF, prog & 0xFF, key & 0xFF);
    } else {
        ret = -1;
    }

    return ret;
}

s16 Snd_PlaySEEx_800A3298(u8 bank, u8 prog, u8 key, s16 volL, s16 volR, s16 pitch) {
    SndCtl *ctrl;
    u8 bankId;

    ctrl = &D_800F7680_sndCtl;
    bankId = bank;

    if (Snd_WaitTickIdle_800A1478() != 0) {
        return -1;
    }

    if (bank & 0x80) {
        bankId = bank & 0x7F;
        ctrl->seReverb = 1;
    }

    ctrl->seVolL = Snd_ClampVolume_800A127C(0x1000, volL);
    ctrl->seVolR = Snd_ClampVolume_800A127C(0x1000, volR);
    ctrl->sePitch = pitch;
    ctrl->sePending = 1;
    return Snd_StartSE_8009EA20(bankId, prog, key);
}

void Snd_StopSE_800A337C(s16 seq) {
    SndSeq *p;
    SndVoice *e;
    u32 base;
    s32 idx;
    s32 id;
    s32 flag;
    u16 i;

    p = D_800F5B80_sndSeqs;

    if (Snd_WaitTickIdle_800A1478() == 0) {
        if ((seq & 0x7FFF) < 0x18 && seq < 0x18) {
            p = &p[seq & 0x7FFF];
            if (p->seActive != 0) {
                p->wait = 0;
                p->sePlaying = 0;
                p->seActive = 0;
                p->seDone = 0;
                p->volScaleOn = 0;
                p->pitchScaleOn = 0;
                p->seLoop = 0;
                p->loopCount = 0;
                p->loopJump = 0;
            }

            i = 0;
            base = PTOI(u32, D_800E08B0_sndVoices.v);
            idx = seq & 0x7FFF;
            id = seq;
            flag = id & 0x8000;

            for (; i < 0x18; i++) {
                e = (SndVoice *) (i * sizeof(SndVoice) + base);
                if (e->isSE != 0 && (e->seq == id || e->seq == idx)) {
                    if (flag != 0) {
                        D_800E1934_spuRegs->voice[i].adsr1 = 0;
                        D_800E1934_spuRegs->voice[i].adsr2 = 0;
                        e->active = 0;
                    }

                    e->released = 1;

                    if (i < 0x10) {
                        D_800E1934_spuRegs->keyOffLo = 1 << i;
                    } else {
                        D_800E1934_spuRegs->keyOffHi = 1 << (i - 0x10);
                    }

                    Snd_SpinDelay_8009D87C(2);
                }
            }
        }
    }
}

// Keys off every SE voice (of the 24 SPU voices) and clears the SE state of every sequence slot holding an
// SE. The Sound Test binds it to Select, labelled "Select  All Se Stop". A nonzero `clear` also zeroes those
// voices' ADSR and marks them inactive.
void Sound_StopAllSE_800A350C(s16 clear) {
    SndSeq *p = D_800F5B80_sndSeqs;
    u8 i;

    if (Snd_WaitTickIdle_800A1478() != 0) {
        return;
    }

    for (i = 0; i < 0x18; i++, p++) {
        if (D_800E08B0_sndVoices.v[i].isSE != 0) {
            D_800E08B0_sndVoices.v[i].released = 1;

            if (clear != 0) {
                D_800E1934_spuRegs->voice[i].adsr1 = 0;
                D_800E1934_spuRegs->voice[i].adsr2 = 0;
                D_800E08B0_sndVoices.v[i].active = 0;
            }

            if (i < 0x10) {
                D_800E1934_spuRegs->keyOffLo = 1 << i;
            } else {
                D_800E1934_spuRegs->keyOffHi = 1 << (i - 0x10);
            }

            Snd_SpinDelay_8009D87C(2);
        }

        if (p->seActive != 0) {
            p->wait = 0;
            p->seActive = 0;
            p->sePlaying = 0;
            p->volScaleOn = 0;
            p->pitchScaleOn = 0;
            p->volScaleR = 0;
            p->volScaleL = 0;
            p->seScaled = 0;
            p->seDone = 0;
        }
    }
}

void Snd_SetSEVolScale_800A3650(s16 seq, s16 volL, s16 volR) {
    SndSeq *p;

    p = D_800F5B80_sndSeqs;
    p += seq;

    if (Snd_WaitTickIdle_800A1478() == 0) {
        p->volScaleL = Snd_ClampVolume_800A127C(0x1000, volL);
        p->volScaleR = Snd_ClampVolume_800A127C(0x1000, volR);
        p->volScaleOn = 1;
    }
}

void Snd_SetSEPitchScale_800A36DC(s16 seq, s32 scale) {
    SndSeq *p;

    p = D_800F5B80_sndSeqs;
    p += seq;

    if (Snd_WaitTickIdle_800A1478() == 0) {
        p->pitchScale = scale & 0x3FFF;
        p->pitchScaleOn = 1;
    }
}
