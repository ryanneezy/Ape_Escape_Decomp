// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Ski_Fatal_8011F598
#define DECLARES_Ski_LoadFile_8011E4E0
#define DECLARES_PadInitDirect
#define DECLARES_SetDrawMode
#define DECLARES_StoreImage
#define DECLARES_LoadImage
#define DECLARES_D_80140354_hubMenuPack
#define DECLARES_D_8014038C_courseSelectPack
#define DECLARES_D_8014037C_charSelectPack
#define DECLARES_D_80179BD0_padBufs
#define DECLARES_D_80140348_replayOt2Buf
#include "ctx.h"
#include "skiracer.h"
#include "libgpu.h"
#include "ski.h"
#include "sound.h"
#include "minigame_pad.h"
#include "pad.h"
#include "libetc.h"
#include "libgte.h"
#include "libapi.h"

// Declared as taking no arguments (the definition takes 1): the shipped code in this file needs it.
void Ski_Fatal_8011F598(void);

// Declared as returning s32 * and taking name as void * and dst as s32 (the definition returns u8 * and takes char *
// and u8 *): the shipped code in this file needs it.
s32 *Ski_LoadFile_8011E4E0(void *name, s32 dst);

// Declared as taking argument 1 as void * and argument 2 as void * (Sony's declaration in libpad.h: void
// PadInitDirect(u8 *, u8 *)): the shipped code in this file needs it.
extern void PadInitDirect(void *, void *);

// Declared as returning void and taking p as u16 * (Sony's declaration in libgpu.h: int StoreImage(RECT *rect, u32
// *p)): the shipped code in this file needs it.
extern void StoreImage(RECT *, u16 *);

// Declared as returning void and taking p as u16 * (Sony's declaration in libgpu.h: int LoadImage(RECT *rect, u32 *p)):
// the shipped code in this file needs it.
extern void LoadImage(RECT *, u16 *);

// Declared as `s32 D_80140354_hubMenuPack __attribute__((section(".data")))` (ski.h declares `s32
// *D_80140354_hubMenuPack`): the shipped code in this file needs it.
extern s32 D_80140354_hubMenuPack __attribute__((section(".data")));

// Declared as `s32 D_8014038C_courseSelectPack __attribute__((section(".data")))` (ski.h declares `s32
// *D_8014038C_courseSelectPack`): the shipped code in this file needs it.
extern s32 D_8014038C_courseSelectPack __attribute__((section(".data")));

// Declared as `s32 D_8014037C_charSelectPack __attribute__((section(".data")))` (ski.h declares `s32
// *D_8014037C_charSelectPack`): the shipped code in this file needs it.
extern s32 D_8014037C_charSelectPack __attribute__((section(".data")));

// Declared as `PadRecv D_80179BD0_padBufs[2]` (ski.h declares `PadRecv D_80179BD0_padBufs[]`): the shipped code in this
// file needs it.
PadRecv D_80179BD0_padBufs[2];

// Declared as `s32 D_80140348_replayOt2Buf` (ski.h declares `u8 *D_80140348_replayOt2Buf`): the shipped code in this
// file needs it.
extern s32 D_80140348_replayOt2Buf;

typedef struct {
    u32 d[3];
} DRMODE;

typedef struct {
    u32 d[5];
} PRIM14;

typedef struct {
    u16 w[8];
} Rec;

typedef struct {
    u16 pad[6];
    u16 chk;
    u16 flags;
    Rec rec[3];
} Save;

// Declared as taking p as DRMODE * and tw as s32 (Sony's declaration in libgpu.h: void SetDrawMode(DR_MODE *p, int dfe,
// int dtd, int tpage, RECT *tw)): the shipped code in this file needs it.
extern void SetDrawMode(DRMODE *, s32, s32, s32, s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_801404E0_prevVSyncCallback = 0;
// set 0 here; nothing reads it
s16 D_80140506 = 0;
// set 0 here; nothing reads it
s16 D_80140504 = 0;
u16 D_80140314_settingsToOptions[4] = { 0, 2, 1, 3 };
u16 D_8014031C_optionsToSettings[4] = { 0, 2, 1, 3 };
s32 *D_80140510_skfix = 0;
extern u8 D_80179C2A_padActMotor0[];
u8 D_8010044C_skloadName[] = "SKLOAD.BIN;1";
u8 D_8010045C_sktimName[] = "SKTIM.BIN;1";
u8 D_80100468_skfixName[] = "SKFIX.BIN;1";
u8 D_80100474_sksndName[] = "SKSND.BIN;1";
PRIM14 D_80139B78_loadScreenSprites[] = {
    { { 0x4000000, 0x65000000, 0, 0x7FA00000, 0x1000100 } },
    { { 0x4000000, 0x65000000, 0x100, 0x7FA00000, 0x1000040 } },
    { { 0x4000000, 0x65000000, 0x700054, 0x7FE00000, 0x120098 } },
};
u8 D_801399F8_saveSignature[] = "wakadaishoA";
// 30 entries: Ski_Main_801200C0 tints five CLUTs, the n-th (n = 0 .. 4) from [3 n] to [15 + 3 n], three components each.
s16 D_80139BB4_textClutTints[30] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 96, 0, 0, 0, 0, 96, 112, 96, 255, 255, 64, 80, 0, 255, 64, 255, 255, 0, 0, 255, 255,
};

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_80140344_textTpage = 0;
s16 D_80140366_textClut = 0;
s16 D_80140370_seBank = 0;
s16 D_80140380_player1Char = 0;
s16 D_801403A0_player2Char = 0;
s32 D_801403C0_models = 0;
s16 D_80140438_frameCount = 0;
s16 D_8014043A_course = 0;
u8 *D_80140440_courseData = 0;
volatile u16 D_801404E4_vsyncCount = 0;
s16 D_801404E8_record2Holders[3] = { 0 };
volatile u16 D_80140502_vsyncFlags = 0;
s16 D_80140508_loadedCourse = 0;

s32 Ski_Main_801200C0(void) {
    struct {
        DRMODE dm[3];
        s32 pad;
        u16 pal0[16];
        u16 pal1[16];
        RECT rc0;
        u16 pal2[16];
        u16 pal3[16];
        RECT rc1;
        u16 pal4[16];
        u16 pal5[16];
        u16 pal6[16];
        u16 pal7[16];
        RECT rc2;
    } w;

    s16 i;
    s32 *p;
    s32 *p0;
    s32 *q;
    Save *s;
    s16 sum;
    s32 size;
    s16 r;
    s32 t;
    s32 a;

    Gcc_main_80101198();
    ResetCallback();
    ResetGraph(0);
    SetGraphDebug(0);
    SetVideoMode(MODE_PAL);
    InitGeom();
    Ski_InitHeap_8011F5C8();
    Ski_InitCd_8011F170();
    Ski_SeedRand_8011EF70();
    Ski_InitTimeDigitTables_801017A0();
    VSync(0);
    D_80140502_vsyncFlags = 0;
    D_801404E0_prevVSyncCallback = VSyncCallback(Ski_VSyncCallback_8011FDFC);

    for (i = 0; i < 2; i++) {
        *(u32 *)&D_80179C28_padAct[i].unk0 = 0x4001;     // plain stores, not member stores: keeps the original order
        *(u16 *)&D_80179C28_padAct[i].unk4 = 0;
    }

    PadInitDirect(&D_80179BD0_padBufs[0], &D_80179BD0_padBufs[1]);
    PadSetAct(0, D_80179C2A_padActMotor0, 2);
    PadSetAct(0x10, D_80179C2A_padActMotor0 + sizeof(MinigamePadAct), 2);
    PadStartCom();
    ChangeClearPAD(0);
    D_80140506 = 0;
    D_80140504 = 0;
    Ski_InitStickDeadzone_8011E064(0x30, 0x7C);
    Ski_ClearVram_8011EB08();
    SetDefDispEnv(&D_80179C58_dispEnvs[0], 0, 0, 0x140, 0x100);
    SetDefDispEnv(&D_80179C58_dispEnvs[1], 0, 0x100, 0x140, 0x100);
    SetDefDrawEnv(&D_80179C80_drawEnvs[0], 0, 0x100, 0x140, 0x100);
    SetDefDrawEnv(&D_80179C80_drawEnvs[1], 0, 0, 0x140, 0x100);
    D_80179C58_dispEnvs[0].screen.y = D_80179C58_dispEnvs[1].screen.y = 0x10;
    D_80179C58_dispEnvs[0].screen.h = D_80179C58_dispEnvs[1].screen.h = 0x100;
    p0 = Ski_LoadFile_8011E4E0(D_8010044C_skloadName, 0);
    Ski_LoadTim_8011EC00((u32 *)((u8 *)p0 + p0[0]), 0x200, 0, 0x200, 0x1FE);
    Ski_LoadTim_8011EC00((u32 *)((u8 *)p0 + p0[1]), 0x200, 0x100, 0x200, 0x1FF);
    DrawSync(0);
    Ski_FreeIfSet_8011F198(p0);
    SetDrawMode(&w.dm[0], 0, 0, 0x88, 0);
    SetDrawMode(&w.dm[1], 0, 0, 0x8A, 0);
    SetDrawMode(&w.dm[2], 0, 0, 0x18, 0);

    for (i = 0; i < 2; i++) {
        VSync(0);
        PutDrawEnv(&D_80179C80_drawEnvs[i]);
        DrawPrim(&w.dm[0]);
        DrawPrim(&D_80139B78_loadScreenSprites[0]);
        DrawPrim(&w.dm[1]);
        DrawPrim(&D_80139B78_loadScreenSprites[1]);

        if (i != 0) {
            DrawPrim(&w.dm[2]);
            DrawPrim(&D_80139B78_loadScreenSprites[2]);
        }
    }

    VSync(0);
    D_801404E4_vsyncCount = 0;
    D_80140502_vsyncFlags = 8;
    VSync(0);
    i = 0;
    SetDispMask(1);
    D_8014040C_options = (SKI_OPTION_VIBRATION_1P | SKI_OPTION_STEREO);
    D_80140438_frameCount = 0;
    D_801403C0_models = 0;
    D_80140440_courseData = 0;
    D_801403FC_terrainPrimBufs = 0;
    D_80140354_hubMenuPack = 0;
    D_8014038C_courseSelectPack = 0;
    D_8014037C_charSelectPack = 0;
    D_8014043A_course = 0;
    D_80140508_loadedCourse = -1;
    D_801403A0_player2Char = 0;
    D_80140380_player1Char = 0;
    D_801403B6_sameCharMode = 0;
    D_801404DE_hasReplay = 0;
    Ski_ResetRecords_8012353C();

    for (; i < 5; i++) {
        D_80141E30_racers[i].character = i;
    }

    #ifdef APE_NATIVE
    s = (Save *)((uintptr_t)psx_scratchpad + 0x2);
    #else
    s = (Save *)0x1F800002;
    #endif
    sum = 0;
    #ifdef APE_NATIVE
    i = *(u16 *)(uintptr_t)psx_scratchpad;
    #else
    i = *(u16 *)0x1F800000;
    #endif
    D_8014040C_options = D_80140314_settingsToOptions[i & 3];

    for (i = 0; i < 0x40;) {
        sum += ((u16 *)s)[i++];
    }

    if (sum == 0 && strncmp(s, D_801399F8_saveSignature, 0xC) == 0) {
        for (i = 0; i < 3; i++) {
            Rec *rc = &s->rec[i];
            D_801404D0_courseRanks[i] = rc->w[0] >> 12;
            D_80179D68_fastestLapTimes[i].seconds = rc->w[0] & 0xFFF;
            D_80179D68_fastestLapTimes[i].ticks = rc->w[1] & 0xFFF;
            D_801404D8_fastestLapHolders[i] = (rc->w[1] >> 12) & 7;
            D_80179C18_record2Times[i].seconds = rc->w[2] & 0xFFF;
            D_80179C18_record2Times[i].ticks = rc->w[3] & 0xFFF;
            D_801404E8_record2Holders[i] = (rc->w[3] >> 12) & 7;
            D_80179C38_recordTimes[i].seconds = rc->w[4] & 0xFFF;
            D_80179C38_recordTimes[i].ticks = rc->w[5] & 0xFFF;
            D_801404FC_recordTimeHolders[i] = (rc->w[5] >> 12) & 7;
        }

        D_8014040C_options |= s->flags & (SKI_OPTION_VIBRATION_2P | SKI_OPTION_EVERY_COURSE_WON_KEPT);

        for (i = 0; i < 3; i++) {
            if (D_801404D0_courseRanks[i] >= 9) {
                break;
            }
        }

        if (i >= 3) {
            D_8014040C_options |= (SKI_OPTION_EVERY_COURSE_WON | SKI_OPTION_EVERY_COURSE_WON_KEPT);
        }

        for (i = 0; i < 3; i++) {
            if (D_801404D0_courseRanks[i] > 0) {
                break;
            }
        }

        if (i >= 3) {
            D_8014040C_options |= SKI_OPTION_EVERY_COURSE_WON_AGAIN;
        }

        if (D_8014040C_options & SKI_OPTION_EVERY_COURSE_WON) {
            for (i = 0; i < 3; i++) {
                if (D_801404D0_courseRanks[i] & 8) {
                    D_801404D0_courseRanks[i] = 4;
                }
            }
        }
    } else {
        D_8014040C_options &= ~SKI_OPTION_VIBRATION_2P;
        if (D_8014040C_options & SKI_OPTION_VIBRATION_1P) {
            D_8014040C_options |= SKI_OPTION_VIBRATION_2P;
        }
    }

    Snd_Init_80132B98();
    Snd_SetTickRate_80133A78(1);
    Snd_SetMono_80133A6C(0);
    Snd_SetMasterVolume_80133BB8(0x7F, 0x7F);
    Snd_SetReverbType_80133808(SPU_REV_MODE_STUDIO_C);
    Snd_SetReverbDepth_801338CC(0, 0);
    Snd_SetReverbDelay_8013395C(0);
    Snd_SetReverbFeedback_80133A04(0);
    D_80140502_vsyncFlags |= 2;
    p = Ski_LoadFile_8011E4E0(D_8010045C_sktimName, 0);
    for (i = 0; i < (p[0] >> 2) - 1; i++) {
        void *t = Ski_Decompress_8011E748((u8 *)p + p[i], 0);
        Ski_LoadTim_8011EC00(t, -1, -1, -1, -1);
        DrawSync(0);
        Ski_Free_8011F244(t);
    }

    Ski_FreeIfSet_8011F198(p);
    q = Ski_LoadFile_8011E4E0(D_80100468_skfixName, 0);
    D_80140510_skfix = q;
    D_801403C0_models = PTOI(s32, q)+ q[0];
    D_8014037C_charSelectPack = PTOI(s32, q)+ q[1];
    D_8014038C_courseSelectPack = PTOI(s32, q)+ q[2];
    D_80140354_hubMenuPack = PTOI(s32, q)+ q[3];
    D_8014043C_sndTables = (s32 *)(PTOI(s32, q)+ q[4]);
    p = Ski_LoadFile_8011E4E0(D_80100474_sksndName, 0);
    size = 0x1010;
    while ((D_8014037A_bgmBank = Snd_OpenBank_80133230(PTOI(s32, ((u8 *)p + p[1])), (struct SndBankHdr *)((u8 *)D_8014043C_sndTables + D_8014043C_sndTables[1]), size)) < 0) {
    }
    while (Snd_IsDmaBusy_801333D8() != 0) {
    }

    size += p[2] - p[1];
    while ((D_80140370_seBank = Snd_OpenBank_80133230(PTOI(s32, ((u8 *)p + p[0])), (struct SndBankHdr *)((u8 *)D_8014043C_sndTables + D_8014043C_sndTables[0]), size)) < 0) {
    }
    while (Snd_IsDmaBusy_801333D8() != 0) {
    }

    Ski_FreeIfSet_8011F198(p);
    Snd_SetSEVoiceLimit_80133764(0x18);
    Snd_SetBankSEVolume_80133E20(D_80140370_seBank, 0x7F);
    Ski_ApplySoundMode_8011F464();
    Ski_ResetBGM_8011F4E4();

    if ((D_80140348_replayOt2Buf = PTOI(s32, Ski_Alloc_8011F054(0xB000))) == 0) {
        Ski_Fatal_8011F598();
    }

    D_80140344_textTpage = GetTPage(0, 0, 0x140, 0);
    D_80140366_textClut = 0x7818;
    w.rc0.x = 0x180;
    w.rc0.y = 0x1E0;
    w.rc0.w = 0x10;
    w.rc0.h = 1;
    StoreImage(&w.rc0, w.pal0);
    DrawSync(0);
    {
        s16 j, k;
        s16 *tintFrom = D_80139BB4_textClutTints;
        s16 *tintTo = D_80139BB4_textClutTints + 15;

        for (j = 1; j < 6; j++) {
            for (k = 0; k < 16; k++) {
                s16 c = *(k + w.pal0);
                if (c != 0) {
                    s32 g = c & 0x3E0, b = c & 0x7C00, r = c & 0x1F;
                    s16 l = ((r + (g >> 5) + (b >> 10)) << 5) / 94;
                    s32 rr = (tintFrom[0] * 31 + (tintTo[0] - tintFrom[0]) * l + 0xFF) >> 8;
                    s32 gg = (tintFrom[1] * 31 + (tintTo[1] - tintFrom[1]) * l + 0xFF) >> 8;
                    s32 bb = (tintFrom[2] * 31 + (tintTo[2] - tintFrom[2]) * l + 0xFF) >> 8;
                    c = rr | ((c & ~0x7FFF) | (bb << 10) | (gg << 5));
                    if (c == 0) {
                        c = 0x8000;
                    }
                }

                *(k + w.pal1) = c;
            }

            w.rc0.x += 0x10;
            LoadImage(&w.rc0, w.pal1);
            DrawSync(0);
            tintFrom += 3;
            tintTo += 3;
        }
    }

    w.rc1.x = 0x240;
    w.rc1.y = 0x1E3;
    w.rc1.w = 0x10;
    w.rc1.h = 1;
    StoreImage(&w.rc1, w.pal2);
    DrawSync(0);
    {
        s16 j, k;

        for (j = 1; j < 4; j++) {
            for (k = 0; k < 16; k++) {
                s16 c = *(k + w.pal2);
                if (c != 0) {
                    u16 r;
                    s32 ng;
                    u16 nb;
                    s32 t;
                    u32 g;
                    u32 b;
                    g = (c & 0x3E0) >> 5;
                    b = (c & 0x7C00) >> 10;
                    r = c & 0x1F;

                    switch (j) {
                    case 1:
                    default:
                        nb = r;
                        ng = g;
                        t = b + (b >> 2);
                        r = t;
                        break;
                    case 2:
                        ng = g;
                        r = b;
                        t = b + (b >> 2);
                        nb = t;
                        break;
                    }

                    if (t >= 0x20) {
                        r = 0x1F;
                    }

                    c = r | ((c & ~0x7FFF) | (nb << 10) | (ng << 5));
                }

                *(k + w.pal3) = c;
            }

            w.rc1.x += 0x10;
            LoadImage(&w.rc1, w.pal3);
            DrawSync(0);
        }
    }

    w.rc2.x = 0x180;
    w.rc2.y = 0x1F0;
    w.rc2.w = 0x10;
    w.rc2.h = 1;
    StoreImage(&w.rc2, w.pal4);
    w.rc2.x = 0x200;
    StoreImage(&w.rc2, w.pal5);
    w.rc2.x = 0x270;
    StoreImage(&w.rc2, w.pal6);
    DrawSync(0);
    {
        s16 j, k;

        for (j = 1; j < 15; j++) {
            for (k = 0; k < 16; k++) {
                u16 c0, c1;
                s16 f;
                s16 r0, g0, b0, g1, b1;

                if (j < 8) {
                    c0 = *(k + w.pal4);
                    c1 = *(k + w.pal5);
                    f = j * 32;
                } else {
                    f = ((j - 8) << 8) / 7;
                    c0 = *(k + w.pal5);
                    c1 = *(k + w.pal6);
                }

                r0 = c0 & 0x1F;
                g0 = (c0 & 0x3E0) >> 5;
                b0 = (c0 & 0x7C00) >> 10;
                g1 = (c1 & 0x3E0) >> 5;
                b1 = (c1 & 0x7C00) >> 10;
                r0 += (((c1 & 0x1F) - r0) * f) / 256;
                g0 += ((g1 - g0) * f) / 256;
                b0 += ((b1 - b0) * f) / 256;
                c0 = r0 | ((c0 & 0x8000) | (b0 << 10) | (g0 << 5));
                *(k + w.pal7) = c0;
            }

            w.rc2.x = (j << 4) + 0x180;
            LoadImage(&w.rc2, w.pal7);
            DrawSync(0);

            if (j == 8) {
                j++;
            }
        }
    }

    Ski_LoadCourse_8011FF38(-1, 0);
    VSync(0);
    D_80140502_vsyncFlags &= ~8;
    SetDispMask(0);
    Ski_ClearFrameBuffers_8011EB8C();
    Snd_SetReverbDepth_801338CC(0xF, 0xF);

    for (;;) {
        if (D_80140440_courseData != 0 && D_80140508_loadedCourse >= 0) {
            D_8014043A_course = D_80140508_loadedCourse & 0xFF;
        }

        r = Ski_RunMode_80121244(0);
        VSync(0);
        DrawSync(0);
        SetDispMask(0);
        Ski_ClearFrameBuffers_8011EB8C();
        t = r;
        if (t < 0) {
            break;
        }

        if (t != 3) {
            a = 1;
            D_8014043A_course = 0;
            D_80140380_player1Char = 0;
        } else {
            a = 2;
            D_8014043A_course = 0;
            D_80140380_player1Char = 0;
            D_801403A0_player2Char = t;
        }

        Ski_RunMode_80121244(a);
        VSync(0);
        DrawSync(0);
        SetDispMask(0);
        Ski_ClearFrameBuffers_8011EB8C();
    }

    Ski_ClearVram_8011EB08();
    Ski_PlayBGM_8011E9FC(-1);
    VSync(0x1E);
    Sound_StopAllSE_80134BE0(1);
    D_80140502_vsyncFlags = 0;
    #ifdef APE_NATIVE
    s = (Save *)((uintptr_t)psx_scratchpad + 0x2);
    #else
    s = (Save *)0x1F800002;
    #endif
    Snd_CloseBank_801333FC(D_80140370_seBank);
    Snd_CloseBank_801333FC(D_8014037A_bgmBank);
    Snd_Shutdown_80132EC4();
    VSync(0);
    VSyncCallback((void *)D_801404E0_prevVSyncCallback);
    i = D_8014031C_optionsToSettings[D_8014040C_options & (SKI_OPTION_VIBRATION_1P | SKI_OPTION_STEREO)];
    *(u16 *)0x1F800000 = i;

    for (i = 0; i < 0x40; i++) {
        ((u16 *)s)[i] = 0;
    }

    strncpy(s, D_801399F8_saveSignature, 0xC);
    s->flags = D_8014040C_options & (SKI_OPTION_VIBRATION_2P | SKI_OPTION_EVERY_COURSE_WON | SKI_OPTION_EVERY_COURSE_WON_KEPT);

    for (i = 0; i < 3; i++) {
        Rec *rc = &s->rec[i];
        rc->w[0] = D_80179D68_fastestLapTimes[i].seconds & 0xFFF;
        rc->w[1] = (D_80179D68_fastestLapTimes[i].ticks & 0xFFF) | ((D_801404D8_fastestLapHolders[i] & 7) << 12);
        rc->w[2] = D_80179C18_record2Times[i].seconds & 0xFFF;
        rc->w[3] = (D_80179C18_record2Times[i].ticks & 0xFFF) | ((D_801404E8_record2Holders[i] & 7) << 12);
        rc->w[4] = D_80179C38_recordTimes[i].seconds & 0xFFF;
        rc->w[5] = (D_80179C38_recordTimes[i].ticks & 0xFFF) | ((D_801404FC_recordTimeHolders[i] & 7) << 12);
        rc->w[0] |= (D_801404D0_courseRanks[i] & 0xF) << 12;
        rc->w[6] = 0;
        rc->w[7] = 0;
    }

    s->chk = 0;
    sum = 0;

    for (i = 0; i < 0x40;) {
        sum += ((u16 *)s)[i++];
    }

    s->chk = -sum;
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
