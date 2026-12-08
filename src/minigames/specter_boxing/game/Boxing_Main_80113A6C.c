// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_PadInitDirect
#define DECLARES_SetDrawOffset
#define DECLARES_D_80135E2C_padState
#define DECLARES_D_80135D84_anims
#define DECLARES_D_80135E20_loadedModel
#define DECLARES_VSyncCallback
#include "ctx.h"
#include "boxer.h"
#include "libgpu.h"
#include "boxing.h"
#include "minigame_pad.h"
#include "pad.h"
#include "libetc.h"
#include "libgte.h"
#include "libapi.h"
#include "sound.h"

// Declared as taking argument 1 as void * and argument 2 as void * (Sony's declaration in libpad.h: void
// PadInitDirect(u8 *, u8 *)): the shipped code in this file needs it.
extern void PadInitDirect(void *, void *);

// Declared as taking p as void * and ofs as Vec2s * (Sony's declaration in libgpu.h: void SetDrawOffset(DR_OFFSET *p,
// u16 *ofs)): the shipped code in this file needs it.
extern void SetDrawOffset(void *, Vec2s *);

// Declared as `s16 D_80135E2C_padState` (boxing.h declares `s16 D_80135E2C_padState[2]`): the shipped code in this file
// needs it.
extern s16 D_80135E2C_padState;

// Declared as `s32 *D_80135D84_anims` (boxing.h declares `u8 *D_80135D84_anims`): the shipped code in this file needs
// it.
s32 *D_80135D84_anims = 0;

// Declared as `s16 D_80135E20_loadedModel[2]` (boxing.h declares `s16 D_80135E20_loadedModel`): the shipped code in
// this file needs it.
s16 D_80135E20_loadedModel[2] = { 0 };

// Declared as `void *VSyncCallback(void *)` (libetc.h declares `int VSyncCallback(void (*f)(void))`): the shipped code
// in this file needs it.
extern void *VSyncCallback(void *);

typedef struct {
    u8 pad[0x14];
} Blk14;

typedef struct {
    u16 a;
    u16 b;
} Pair;

typedef struct {
    u8 magic[0xC];
    s16 sum;
    #ifdef APE_NATIVE
    s16 optionsHigh;                    // high half of D_80135D04_options (bit 0x40000 = champion); scratchpad ((uintptr_t)psx_scratchpad + 0x10)
    #else
    s16 optionsHigh;                    // high half of D_80135D04_options (bit 0x40000 = champion); scratchpad 0x1F800010
    #endif
    #ifdef APE_NATIVE
    s16 bestPunchPower;                 // D_80135D5C_bestPunchPower; scratchpad ((uintptr_t)psx_scratchpad + 0x12)
    #else
    s16 bestPunchPower;                 // D_80135D5C_bestPunchPower; scratchpad 0x1F800012
    #endif
    #ifdef APE_NATIVE
    s16 bestTrainingHits;               // D_80135D54_bestTrainingHits; scratchpad ((uintptr_t)psx_scratchpad + 0x14)
    #else
    s16 bestTrainingHits;               // D_80135D54_bestTrainingHits; scratchpad 0x1F800014
    #endif
    u8 pad14[0xA];
    #ifdef APE_NATIVE
    s16 rosterCount;                    // D_80135D18_rosterCount; scratchpad ((uintptr_t)psx_scratchpad + 0x20)
    #else
    s16 rosterCount;                    // D_80135D18_rosterCount; scratchpad 0x1F800020
    #endif
    Pair t[20];
} Save;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
void *D_80135E24_prevVSyncCallback = 0;
extern s16 D_80135E2E_padStateP2; // D_80135E2C_padState[1]
s32 *D_80135D14_bxfix = 0;
extern u8 D_8016A46A_padActSmallMotor[];
Blk14 D_8012EE7C_loadScreenSprites[] = {
    { { 0, 0, 0, 4, 0, 0, 0, 101, 0, 0, 0, 0, 0, 0, 160, 127, 0, 1, 0, 1 } },
    { { 0, 0, 0, 4, 0, 0, 0, 101, 0, 1, 0, 0, 0, 0, 160, 127, 64, 0, 0, 1 } },
    { { 0, 0, 0, 4, 0, 0, 0, 101, 84, 0, 140, 0, 0, 0, 224, 127, 152, 0, 18, 0 } },
};
u8 D_8012ED2C_saveMagic[] = "specboxingA";
u16 D_8012ECA4_texTpageBits[] = {
    32, 0, 0, 0, 32, 32, 32, 32, 64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0x300, 0x2000, 0x6020, 0, 0, 0x140, 0x100, 0, 0x300, 0x2000, 0x6020, 0, 0, 0x140, 0x100,
};
char D_80100060_bxloadName[] = "BXLOAD.BIN;1";
char D_80100070_bxtimName[] = "BXTIM.BIN;1";
char D_8010007C_bxsndfName[] = "BXSNDF.BIN;1";
char D_8010008C_bxsndName[] = "BXSND.BIN;1";
char D_80100098_bxfixName[] = "BXFIX.BIN;1";
extern s16 D_80135D06_optionsHigh; // not used by the code: declared for the name of this address

// Data other files use too (declared in their headers), defined in the file that owns it.
char D_8012EE60_bxsaruPackEntry[] = "..BXSARU.BIN;1";
s32 D_80135D04_options = 0;
s16 D_80135D0C_menuPadPort = 0;
s16 D_80135D1C_textTpage = 0;
s32 *D_80135D24_altBoneVerts = 0;
s16 D_80135D30_textClut = 0;
s32 *D_80135D48_models = 0;
s16 D_80135D98_bufIdx = 0;
s32 *D_80135DBC_bxsndf = 0;
s16 D_80135DC6_seBank = 0;
s16 D_80135DC8_bgmBank = 0;
volatile u16 D_80135E28_vsyncCount = 0;
s16 D_80135E2A_cpuStrength = 0;
volatile u16 D_80135E30_vsyncFlags = 0;
s16 D_80135E48_player1Boxer = 0;
s16 D_80135E4C_player2Boxer = 0;
u32 D_801473D0_hudOts[2][0x10];
u32 D_801477A0_ots[2][2][0x400];
PadRecv D_8016A3A0_padBufs[2];
DR_ENV D_8016A3E8_drawEnvPrims[2];
DISPENV D_8016A478_dispEnvs[2];
DR_AREA D_8016A4A0_splitDrawAreas[2][2];
DRAWENV D_8016A4D0_drawEnvs[2];
DR_OFFSET D_8016A588_splitDrawOffsets[2][2];

static inline void setbank(s16 i, s16 v) {
    if (D_80135E20_loadedModel[i] != v) {
        D_80135E20_loadedModel[i] = v;
        D_8012EE60_bxsaruPackEntry[0] = 0;
        D_8012EE60_bxsaruPackEntry[1] = v;
        Boxing_LoadFile_801112FC(D_8012EE60_bxsaruPackEntry, D_8014B7A0_boxerModelBufs[i]);
    }
}

s32 Boxing_Main_80113A6C(void) {
    DR_MODE s[3];
    RECT r;
    Vec2s v;
    s16 i;
    s32 *p;
    s32 *p1;
    Save *sv;
    u32 flags;
    s16 ret;
    s16 st;
    s16 r2;
    s16 prev;
    s16 a;
    s16 b;
    s32 x;
    s32 *q;
    DRAWENV *d;
    s16 t;
    s16 m;
    u32 m32;

    Gcc_main_80100CB8();
    ResetCallback();
    ResetGraph(0);
    SetGraphDebug(0);
    SetVideoMode(MODE_PAL);
    InitGeom();
    Boxing_InitHeap_80111D90();
    Boxing_InitCd_80111EC4();
    D_80135E30_vsyncFlags = 0;
    D_80135E24_prevVSyncCallback = VSyncCallback(Boxing_VSyncCallback_80113888);

    for (i = 0; i < 2; i++) {
        D_8016A468_padAct[i].unk0 = 1;
        D_8016A468_padAct[i].unk1 = 0x40;
        D_8016A468_padAct[i].smallMotor = 0;
        D_8016A468_padAct[i].largeMotor = 0;
        D_8016A468_padAct[i].unk4 = 0;
        D_8016A468_padAct[i].unk5 = 0;
    }

    PadInitDirect(&D_8016A3A0_padBufs[0], &D_8016A3A0_padBufs[1]);
    PadSetAct(0, D_8016A46A_padActSmallMotor, 2);
    PadSetAct(0x10, D_8016A46A_padActSmallMotor + sizeof(MinigamePadAct), 2);
    PadStartCom();
    ChangeClearPAD(0);
    D_80135E2E_padStateP2 = 0;
    D_80135E2C_padState = 0;
    SetDefDispEnv(&D_8016A478_dispEnvs[0], 0, 0, 0x140, 0x100);
    SetDefDispEnv(&D_8016A478_dispEnvs[1], 0, 0x100, 0x140, 0x100);
    SetDefDrawEnv(&D_8016A4D0_drawEnvs[0], 0, 0x100, 0x140, 0x100);
    SetDefDrawEnv(&D_8016A4D0_drawEnvs[1], 0, 0, 0x140, 0x100);
    D_8016A478_dispEnvs[1].screen.y = 0x10;
    D_8016A478_dispEnvs[0].screen.y = 0x10;
    D_8016A478_dispEnvs[1].screen.h = 0x100;
    D_8016A478_dispEnvs[0].screen.h = 0x100;
    D_8016A4D0_drawEnvs[1].isbg = 0;
    D_8016A4D0_drawEnvs[0].isbg = 0;
    D_80135D98_bufIdx = 0;

    for (i = 0; i < 2; i++) {
        ClearOTag(D_801473D0_hudOts[i], 0x10);
        ClearOTag(D_801477A0_ots[i][0], 0x400);
        ClearOTag(D_801477A0_ots[i][1], 0x400);
    }

    Boxing_ClearVram_80111970();
    p1 = (s32 *)Boxing_LoadFile_801112FC(D_80100060_bxloadName, 0);
    Boxing_LoadTim_801107AC((u32 *)((u8 *)p1 + p1[0]), 0x200, 0, 0x200, 0x1FE);
    Boxing_LoadTim_801107AC((u32 *)((u8 *)p1 + p1[1]), 0x200, 0x100, 0x200, 0x1FF);
    DrawSync(0);
    Boxing_Free_80111EF0(p1);
    SetDrawMode(&s[0], 0, 0, 0x108, 0);
    SetDrawMode(&s[1], 0, 0, 0x10C, 0);
    SetDrawMode(&s[2], 0, 0, 0x18, 0);

    for (i = 0; i < 2; i++) {
        VSync(0);
        PutDrawEnv(&D_8016A4D0_drawEnvs[i]);
        DrawPrim(&s[0]);
        DrawPrim(&D_8012EE7C_loadScreenSprites[0]);
        DrawPrim(&s[1]);
        DrawPrim(&D_8012EE7C_loadScreenSprites[1]);

        if (i != 0) {
            DrawPrim(&s[2]);
            DrawPrim(&D_8012EE7C_loadScreenSprites[2]);
        }
    }

    VSync(0);
    D_80135E28_vsyncCount = 0;
    D_80135E30_vsyncFlags = 8;
    VSync(0);
    i = 0;
    SetDispMask(1);
    D_80135D1C_textTpage = 5;
    D_80135D30_textClut = 0x783C;

    for (; i < 2; i++) {
        d = &D_8016A4D0_drawEnvs[i];
        SetDrawEnv(&D_8016A3E8_drawEnvPrims[i], d);
        r.y = d->clip.y;
        r.h = d->clip.h;
        r.x = d->clip.x;
        r.w = d->clip.w / 2;
        SetDrawArea(&D_8016A4A0_splitDrawAreas[i][0], &r);
        r.x += d->clip.w / 2;
        SetDrawArea(&D_8016A4A0_splitDrawAreas[i][1], &r);
        v.x = d->ofs[0] - 0x50;
        v.y = d->ofs[1];
        SetDrawOffset(&D_8016A588_splitDrawOffsets[i][0], &v);
        v.x = d->ofs[0] + 0x50;
        SetDrawOffset(&D_8016A588_splitDrawOffsets[i][1], &v);
    }

    D_80135D04_options = 0x10003;
    Boxing_ResetRecords_801139A4();
    #ifdef APE_NATIVE
    sv = (Save *)((uintptr_t)psx_scratchpad + 0x2);
    #else
    sv = (Save *)0x1F800002;
    #endif
    i = m = 0;
    #ifdef APE_NATIVE
    flags = *(u16 *)(uintptr_t)psx_scratchpad;
    #else
    flags = *(u16 *)0x1F800000;
    #endif

    while (i < 0x40) {
        m += ((u16 *)sv)[i++];
    }

    if (m == 0 && strncmp(sv, D_8012ED2C_saveMagic, 0xC) == 0) {
        D_80135D18_rosterCount = sv->rosterCount;

        for (i = 0; i < 20; i++) {
            D_80135E78_roster[i] = ((Pair *)sv)[i + 8].a;
            D_80135E50_bestKoTimes[i] = ((Pair *)sv)[i + 8].b;
        }

        D_80135D5C_bestPunchPower = sv->bestPunchPower;
        D_80135D54_bestTrainingHits = sv->bestTrainingHits;
        flags = (flags & 0xFFFF) | (sv->optionsHigh << 16);
    } else {
        m32 = flags & 0xFFFF;

        if (flags & 2) {
            m32 |= 0x10000;
        }

        flags = m32;
    }

    D_80135D04_options = flags;
    Boxing_ApplySoundMode_8011218C();
    Snd_Init_80127078();
    Snd_SetTickRate_80127F58(1);
    Snd_SetMono_80127F4C(0);
    Snd_SetMasterVolume_80128098(0x7F, 0x7F);
    Snd_SetBankSEVolume_80128300(0x7F, 0x7F);
    Snd_SetReverbType_80127CE8(SPU_REV_MODE_STUDIO_C);
    Snd_SetReverbDepth_80127DAC(0, 0);
    Snd_SetReverbDelay_80127E3C(0);
    Snd_SetReverbFeedback_80127EE4(0);
    p = (s32 *)Boxing_LoadFile_801112FC(D_80100070_bxtimName, 0);
    for (i = 0; i < p[0] / 4; i++) {
        if (p[i] != p[i + 1]) {
            Boxing_LoadTim_801107AC((u32 *)((u8 *)p + p[i]), -1, -1, -1, -1);

            if (i < 0x24) {
                D_80135EA0_textures[i].tpage = D_80135D64_timTpage | D_8012ECA4_texTpageBits[i];
                D_80135EA0_textures[i].clut = D_80135D58_timClut;
                D_80135EA0_textures[i].imageW = D_80135D66_timImageW;
                D_80135EA0_textures[i].imageH = D_80135D5A_timImageH;
                D_80135EA0_textures[i].uv0 = D_80135D7C_timUv0;
                D_80135EA0_textures[i].uv1 = D_80135D7E_timUv1;
                D_80135EA0_textures[i].uv2 = D_80135D80_timUv2;
                D_80135EA0_textures[i].uv3 = D_80135D82_timUv3;
            }
        }
    }

    Boxing_Free_80111EF0(p);
    D_80135DBC_bxsndf = (s32 *)Boxing_LoadFile_801112FC(D_8010007C_bxsndfName, 0);
    x = 0x1010;
    p = (s32 *)Boxing_LoadFile_801112FC(D_8010008C_bxsndName, 0);
    do {
        D_80135DC6_seBank = Snd_OpenBank_80127710(PTOI(u32, ((u8 *)p + p[0])), (struct SndBankHdr *)((u8 *)D_80135DBC_bxsndf + D_80135DBC_bxsndf[0]), x);
    } while (D_80135DC6_seBank < 0);
    while (Snd_IsDmaBusy_801278B8() != 0);
    x += p[1] - p[0];
    do {
        D_80135DC8_bgmBank = Snd_OpenBank_80127710(PTOI(u32, ((u8 *)p + p[1])), (struct SndBankHdr *)((u8 *)D_80135DBC_bxsndf + D_80135DBC_bxsndf[1]), x);
    } while (D_80135DC8_bgmBank < 0);
    while (Snd_IsDmaBusy_801278B8() != 0);
    Boxing_Free_80111EF0(p);
    Snd_SetSEVoiceLimit_80127C44(0x10);
    Snd_SetBankSEVolume_80128300(D_80135DC6_seBank, 0x7F);
    Boxing_ApplySoundMode_8011218C();
    D_80135E30_vsyncFlags |= 2;
    Boxing_ResetBgm_80112208();
    q = (s32 *)Boxing_LoadFile_801112FC(D_80100098_bxfixName, 0);
    D_80135D14_bxfix = q;
    D_80135D48_models = (s32 *)((u8 *)q + q[0]);
    D_80135D84_anims = (s32 *)((u8 *)q + q[1]);
    D_80135D24_altBoneVerts = (s32 *)((u8 *)q + q[2]);
    D_80135E22_loadedModelP2 = -1;
    D_80135E20_loadedModel[0] = -1;
    Boxing_InitStickTables_80110E80(0x30, 0x40);
    Snd_SetReverbDepth_80127DAC(0x14, 0x14);
    D_80146380_boxers[0].id = BOXER_ID_BRUNO;
    setbank(0, 0);
    D_80146380_boxers[1].id = BOXER_ID_FUMP;
    setbank(1, 1);
    D_80135E48_player1Boxer = 0;
    D_80135E4C_player2Boxer = 1;
    D_80135E2A_cpuStrength = 0;
    D_80135D0C_menuPadPort = 0;
    VSync(0);
    D_80135E30_vsyncFlags &= ~8;
    SetDispMask(0);

    for (;;) {
        if (D_80135DC2_bgmIndex != 1) {
            Boxing_PlayBgm_8011187C(1);
        }

        ret = Boxing_RunGame_80116FCC(0x6000);
        if (ret == 0) {
            VSync(0);
            Boxing_ClearScreen_801119F4();
            prev = -1;
            a = D_80146380_boxers[0].id;
            b = D_80146380_boxers[1].id;

            for (i = 0; i < 2; i++) {
                do {
                    m = D_80135E78_roster[(Boxing_Rand_80111D38() & 0xFFF) % D_80135D18_rosterCount];
                } while (m == prev || m == a || m == b);

                prev = m;
                D_80146380_boxers[i].id = prev;
            }

            continue;
        }

        if (ret < 0) {
            break;
        }

        Boxing_PlaySE_80112038(3);
        Boxing_StopCrowdNoise_801104EC();
        SetDispMask(0);
        Boxing_ClearScreen_801119F4();
        // do/while (0): the extra loop level shifts register allocation (s6/s7); needed for the byte match
        do {
        switch (ret) {
        case 0x100:
            Boxing_ResetModeSelect_801107A0();
            st = 0;

            for (;;) {
                r2 = Boxing_ModeSelect_8010F348(st);
                SetDispMask(0);
                st = -1;
                Boxing_ClearScreen_801119F4();

                switch (r2) {
                case 0:
                    if (Boxing_Championship_801179EC() != 0) {
                        st = 0;
                    }
                    break;
                case 1:
                    if (D_80135E2E_padStateP2 == 2) {
                        Boxing_VsMode_80117D7C();
                        st = 0;
                    }
                    break;
                case 2:
                    Boxing_Training_80117E3C();
                    st = 0;
                    break;
                case 3:
                    t = D_80135E20_loadedModel[0];
                    m = t;
                    if ((u16)m >= 40) {
                        m = D_80135E48_player1Boxer;
                    }

                    if (t != m) {
                        D_80135E20_loadedModel[0] = m;
                        D_8012EE60_bxsaruPackEntry[0] = 0;
                        D_8012EE60_bxsaruPackEntry[1] = m;
                        Boxing_LoadFile_801112FC(D_8012EE60_bxsaruPackEntry, D_8014B7A0_boxerModelBufs[0]);
                    }

                    Boxing_AdviceScreen_8010FAD8();
                    st = 1;
                    break;
                }

                if (st < 0) {
                    break;
                }

                SetDispMask(0);
                Boxing_ClearScreen_801119F4();
            }
            break;
        case 0x400:
            Boxing_ResetRecords_801139A4();
            break;
        }
        } while (0);
    }

    Boxing_ClearVram_80111970();
    Boxing_PlayBgm_8011187C(-1);
    VSync(0x1E);
    Sound_StopAllSE_801290C0(1);
    D_80135E30_vsyncFlags = 0;
    Snd_CloseBank_801278DC(D_80135DC6_seBank);
    Snd_CloseBank_801278DC(D_80135DC8_bgmBank);
    #ifdef APE_NATIVE
    sv = (Save *)((uintptr_t)psx_scratchpad + 0x2);
    #else
    sv = (Save *)0x1F800002;
    #endif
    Snd_Shutdown_801273A4();
    Boxing_Free_80111EF0(D_80135DBC_bxsndf);
    VSync(10);
    VSyncCallback(D_80135E24_prevVSyncCallback);
    *(u16 *)0x1F800000 = D_80135D04_options;

    for (i = 0; i < 0x40; i++) {
        ((u16 *)sv)[i] = 0;
    }

    strncpy(sv, D_8012ED2C_saveMagic, 0xC);
    sv->optionsHigh = D_80135D04_options >> 16;
    sv->rosterCount = D_80135D18_rosterCount;
    sv->bestPunchPower = D_80135D5C_bestPunchPower;
    sv->bestTrainingHits = D_80135D54_bestTrainingHits;

    for (i = 0; i < 20; i++) {
        ((Pair *)sv)[i + 8].a = D_80135E78_roster[i];
        ((Pair *)sv)[i + 8].b = D_80135E50_bestKoTimes[i];
    }

    sv->sum = 0;
    i = m = 0;
    while (i < 0x40) {
        m += ((u16 *)sv)[i++];
    }

    sv->sum = -m;
    VSync(0);
    StopRCnt(RCntCNT0);
    StopRCnt(RCntCNT1);
    StopRCnt(RCntCNT2);
    StopRCnt(RCntCNT3);
    ResetGraph(3);
    PadStopCom();
    StopCallback();
    return 0;
}
