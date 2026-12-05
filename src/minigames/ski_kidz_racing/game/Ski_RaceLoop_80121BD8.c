// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Ski_DrawPropText_8010147C
#define DECLARES_Ski_ResetRecords_8012353C
#define DECLARES_Ski_ShowBanner_8010A25C
#define DECLARES_SetDrawOffset
#define DECLARES_D_801404F4_rumbleLarge
#include "ctx.h"
#include "libgpu.h"
#include "ski.h"
#include "minigame_pad.h"
#include "pad.h"

// Declared as taking x, y and clut as s32 (the definition takes them as s16): the shipped code in this file needs it.
void Ski_DrawPropText_8010147C(s32 x, s32 y, u8 *str, s32 clut);

// Declared as taking 1 argument (the definition takes none): the shipped code in this file needs it.
void Ski_ResetRecords_8012353C(s32);

// Declared as taking 2 arguments, time as s32 (the definition takes 3, s16): the shipped code in this file needs it.
void Ski_ShowBanner_8010A25C(s32 msg, s32 time);

// Declared as taking p as DR_AREA * and ofs as s16 * (Sony's declaration in libgpu.h: void SetDrawOffset(DR_OFFSET *p,
// u16 *ofs)): the shipped code in this file needs it.
extern void SetDrawOffset(DR_AREA *, s16 *);

// Declared as `s16 D_801404F4_rumbleLarge` (ski.h declares `s16 D_801404F4_rumbleLarge[2]`): the shipped code in this
// file needs it.
extern s16 D_801404F4_rumbleLarge;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u16 D_80140350_raceSeed = 0;
s16 D_80139AA8_rivalTypesAttract[] = { 1, 5, 0, 1, 6, 0 };
u16 D_80139BF0_menuActions[][6] = {
    { 0x502, 0x403, 0x103, 0x102, 0, 0 }, { 0xFFFF, 0x100, 0, 0, 0, 0 }, { 0x200, 0x207, 0x201, 0x104, 0x100, 0 },
    { 0x300, 0x100, 0, 0, 0, 0 }, { 0x100, 0x100, 0, 0, 0, 0 },
};
s16 D_80139C74_menuStartCursor[] = { 0, 0, 1, 0, 1, 0 };
s16 D_80139C2C_menuItemCounts[] = { 4, 2, 5, 2, 0, 0 };
extern u8 *D_80139980_menuItems[5][6];
// Menus 1-5: the y each item is drawn at, less 0x10, for as many items as D_80139C2C_menuItemCounts gives.
s16 D_80139C38[5][6] = {
    { 70, 90, 110, 130, 0, 0 }, { 88, 108, 0, 0, 0, 0 }, { 60, 80, 100, 120, 140, 0 }, { 88, 108, 0, 0, 0, 0 },
    { -1, -1, 0, 0, 0, 0 },
};
u8 D_8013989C_pressStartStr[] = "Press Start button";
extern u8 D_80140324_banner3[];
extern u8 D_80140328_banner2[];
extern u8 D_8014032C_banner1[];
extern u8 D_80140330_bannerGo[];
extern u8 D_801402A4_pauseStr[];
extern u8 *D_80139968_pauseMenuItems[];
extern u8 D_801402C0_replayStr[];

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_80139AB4_rivalTypesUnlocked[] = { 2, 0, 1, 3, 4, 0 };
s16 D_80140378_racerCount = 0;
s16 D_801403BE_sessionSeed = 0;
s16 D_801403E2_raceFrame = 0;
s16 D_80140410_viewWidth = 0;
u32 *D_80140418_ot2Bufs = 0;
u32 *D_8014041C_ot2Buf1 = 0;

// Ordering-table entries per buffer (the ClearOTag length); the buffers sit back to back.
#define OT_LEN 0x440

// The race menus' items, one row of six per menu (indexed by menu - 1); the last row's sixth entry is 0.
u8 *D_80139980_menuItems[5][6] = {
    { (u8 *)"Start", (u8 *)"Match Race", (u8 *)"Option", (u8 *)"Quit", (u8 *)"", (u8 *)"" },
    { (u8 *)"Yes", (u8 *)"No", (u8 *)"", (u8 *)"", (u8 *)"", (u8 *)"" },
    {
        (u8 *)"Vibration ON 1P", (u8 *)"Vibration ON 2P", (u8 *)"Stereo", (u8 *)"Delete Record", (u8 *)"Return",
        (u8 *)"",
    },
    { (u8 *)"Yes", (u8 *)"No", (u8 *)"", (u8 *)"", (u8 *)"", (u8 *)"" },
    { (u8 *)"\001No Analog Controller", (u8 *)"", (u8 *)"", (u8 *)"", (u8 *)"", 0 },
};

u8 *D_80139968_pauseMenuItems[] = {
    (u8 *)"Continue", (u8 *)"Quit", (u8 *)"Continue", (u8 *)"Retire", (u8 *)"Continue", (u8 *)"Quit",
};

// Mode flags (D_801403F8_raceFlags): 0x10 replay (seed D_80140350_raceSeed reused), 0x20 attract/title with the menus, 0x40 race (new seed, 3/2/1/GO over the 200-frame countdown D_8014050A_countdown), 0x80 time trial, 0x400 split screen; in a replay 0x100 toggles the HUD and 0x800 switches Ski_UpdateCamera to camera mode 7.
s16 Ski_RaceLoop_80121BD8(u16 mode) {
    u8 buf[2][0x2D0];
    DR_AREA area0[2];
    DR_AREA area1[2];
    DR_AREA area2[2];
    DR_AREA o0[2];
    DR_AREA o1[2];
    DR_AREA o2[2];
    TILE tl[2];
    s16 off[2];
    RECT r;
    u16 frame;
    s16 menu;
    s16 i;
    s16 sel;
    s16 timer;
    s16 active;
    s16 cursor;
    s16 n;
    s16 hl;
    s32 base;
    u8 *str;
    s16 *src;
    s16 y;
    s16 cnt;
    s16 k;
    u16 w;
    u8 *s;

    D_801403F8_raceFlags = mode;

    switch (mode & 0x70) {
    case 0x10:
        D_801403BE_sessionSeed = D_80140350_raceSeed;
        break;
    case 0x20:
        D_801403BE_sessionSeed = Ski_Rand_8011EF80();
        break;
    case 0x40:
        D_801403BE_sessionSeed = D_80140350_raceSeed = Ski_Rand_8011EF80();
        break;
    }

    D_80140418_ot2Bufs = (u32 *)D_80140348_replayOt2Buf;
    D_8014041C_ot2Buf1 = (u32 *)D_80140348_replayOt2Buf + OT_LEN;

    if (!(D_801403F8_raceFlags & SKI_RACE_MATCH_RACE)) {
        D_80140378_racerCount = 5;
        SetDefDispEnv(&D_80179C58_dispEnvs[0], 0, 0, 0x140, 0x100);
        SetDefDispEnv(&D_80179C58_dispEnvs[1], 0, 0x100, 0x140, 0x100);
        SetDefDrawEnv(&D_80179C80_drawEnvs[0], 0, 0x100, 0x140, 0x100);
        SetDefDrawEnv(&D_80179C80_drawEnvs[1], 0, 0, 0x140, 0x100);
        D_80179C58_dispEnvs[0].screen.y = D_80179C58_dispEnvs[1].screen.y = 0x10;
        D_80140412_geomOffsetX = 0xA0;
        D_80179C58_dispEnvs[0].screen.h = D_80179C58_dispEnvs[1].screen.h = 0x100;
        D_80140414_geomOffsetY = 0x80;
        D_80140410_viewWidth = 0x140;
        D_80140400_viewHeight = 0x100;
    } else {
        D_80140378_racerCount = 2;
        SetDefDispEnv(&D_80179C58_dispEnvs[0], 0, 0, 0x100, 0x100);
        SetDefDispEnv(&D_80179C58_dispEnvs[1], 0, 0x100, 0x100, 0x100);
        SetDefDrawEnv(&D_80179C80_drawEnvs[0], 0, 0x100, 0x100, 0x100);
        SetDefDrawEnv(&D_80179C80_drawEnvs[1], 0, 0, 0x100, 0x100);
        D_80179C58_dispEnvs[0].screen.y = D_80179C58_dispEnvs[1].screen.y = 0x10;
        D_80140412_geomOffsetX = 0x78;
        D_80140414_geomOffsetY = 0x40;
        D_80140410_viewWidth = 0xF0;
        D_80179C58_dispEnvs[0].screen.h = D_80179C58_dispEnvs[1].screen.h = 0x100;
        D_80140400_viewHeight = 0x80;
    }

    D_80179C80_drawEnvs[0].isbg = D_80179C80_drawEnvs[1].isbg = 0;
    D_80179C80_drawEnvs[0].dtd = D_80179C80_drawEnvs[1].dtd = 1;

    for (i = 0; i < 2; i++) {
        DRAWENV *e = &D_80179C80_drawEnvs[i];
        TILE *t;
        r.x = 8;
        r.y = e->clip.y;
        r.w = 0xF0;
        r.h = 0x80;
        SetDrawArea(&area0[i], &r);
        off[0] = r.x;
        off[1] = e->ofs[1];
        SetDrawOffset(&o0[i], off);
        r.y += 0x80;
        SetDrawArea(&area1[i], &r);
        off[0] = r.x;
        off[1] += 0x80;
        SetDrawOffset(&o1[i], off);
        r = e->clip;
        r.x = 8;
        r.w = 0xF0;
        SetDrawArea(&area2[i], &r);
        off[0] = e->clip.x - (0x140 - e->clip.w) / 2;
        off[1] = e->clip.y;
        SetDrawOffset(&o2[i], off);
        t = &tl[i];
        SetTile(t);
        t->h = 2;
        t->x0 = 0;
        t->y0 = 0x80;
        t->w = 0x140;
        (&tl[i])->r0 = 0;
        (&tl[i])->g0 = 0;
        (&tl[i])->b0 = 0;
    }

    *(u32 *)&D_80179C28_padAct[0].unk0 = 0x4001;
    *(u32 *)&D_80179C28_padAct[1].unk0 = 0x4001;
    *(u16 *)&D_80179C28_padAct[0].unk4 = 0;
    *(u16 *)&D_80179C28_padAct[1].unk4 = 0;
    Ski_InitTextSprites_801012E8();
    D_801404F0_rumbleSmall = 0;
    D_801404F4_rumbleLarge = 0;
    D_801404F2_rumbleSmallP2 = 0;
    D_801404F6_rumbleLargeP2 = 0;
    ClearOTag(D_80142C28_otBufs, OT_LEN);
    ClearOTag(D_80142C28_otBufs + OT_LEN, OT_LEN);

    if (D_801403F8_raceFlags & SKI_RACE_MATCH_RACE) {
        ClearOTag(D_80140418_ot2Bufs, OT_LEN);
        ClearOTag(D_8014041C_ot2Buf1, OT_LEN);
    }

    D_80140394_padHeld = D_801403A8_pad1Held = D_801403B0_pad2Held = -1;
    D_801403D0_bufIdx = 0;
    D_801403A4_curOt = D_80142C28_otBufs;
    D_80140340_curOt2 = D_80140418_ot2Bufs;

    switch (D_801403F8_raceFlags & (SKI_RACE_REPLAY | SKI_RACE_TITLE | SKI_RACE_RACING)) {
    case SKI_RACE_RACING:
        if (D_8014040C_options & SKI_OPTION_EVERY_COURSE_WON) {
            src = D_80139AB4_rivalTypesUnlocked;
        } else {
            src = D_80139A94_rivalTypes[D_8014043A_course];
        }

        for (i = 0; i < 5; i++) {
            D_80179D48_racerCpuTypes[i] = src[i];
        }
        break;
    case SKI_RACE_TITLE:
        if (D_8014040C_options & SKI_OPTION_EVERY_COURSE_WON) {
            src = D_80139AB4_rivalTypesUnlocked;
        } else {
            src = D_80139AA8_rivalTypesAttract;
        }

        for (i = 0; i < 5; i++) {
            D_80179D48_racerCpuTypes[i] = src[i];
        }
        break;
    case SKI_RACE_REPLAY:
        break;
    }

    Ski_LoadCourse_8011FF38(-1, (D_801403F8_raceFlags & SKI_RACE_MATCH_RACE));
    Ski_InitSky_80119E10(D_8014043A_course);

    if (D_801403F8_raceFlags & SKI_RACE_TIME_TRIAL) {
        Ski_SkipCountdown_80123660();
    } else {
        Ski_SetupGrid_80123314();
    }

    timer = 0;
    Ski_InitRacers_80111CC4();
    Ski_InitCameras_80117480();
    D_801404F0_rumbleSmall = 0;
    D_801404F4_rumbleLarge = 0;
    D_801404F2_rumbleSmallP2 = 0;
    D_801404F6_rumbleLargeP2 = 0;
    Ski_ResetRankChange_8010A294();

    switch (D_801403F8_raceFlags & (SKI_RACE_REPLAY | SKI_RACE_TITLE | SKI_RACE_RACING | SKI_RACE_TIME_TRIAL)) {
    case SKI_RACE_REPLAY:
    case (SKI_RACE_REPLAY | SKI_RACE_TIME_TRIAL):
        timer = 0x2C00;
    case SKI_RACE_RACING:
    case (SKI_RACE_RACING | SKI_RACE_TIME_TRIAL):
        Ski_InitRaceHud_80102018();
        break;
    case SKI_RACE_TITLE:
    case (SKI_RACE_TITLE | SKI_RACE_TIME_TRIAL):
        timer = 0x1194;
        Ski_InitTitleSprite_80104B64();
        break;
    }

    Ski_StopLoopSE_8011F444();
    Snd_Tick_8012D298();
    Ski_StartLoopSE_80112354();
    Ski_PlayCourseBGM_8011F688();
    ClearOTag(D_80142C28_otBufs, OT_LEN);
    ClearOTag(D_80142C28_otBufs + OT_LEN, OT_LEN);

    if (D_801403F8_raceFlags & SKI_RACE_MATCH_RACE) {
        ClearOTag(D_80140418_ot2Bufs, OT_LEN);
        ClearOTag(D_8014041C_ot2Buf1, OT_LEN);
    }

    frame = 0;
    menu = 0;
    D_801403D0_bufIdx = 0;
    D_801403A4_curOt = D_80142C28_otBufs;
    D_80140340_curOt2 = D_80140418_ot2Bufs;
    SetDispMask(1);
    active = 1;
    cursor = 0;
    sel = 0;
    D_80140394_padHeld = D_801403A8_pad1Held = D_801403B0_pad2Held = -1;
    D_801403E2_raceFrame = 0;

    for (;;) {
        Ski_UpdatePads_8011F930();
        Ski_StartFrame_8011FADC(1);
        D_801403F8_raceFlags &= ~SKI_RACE_CAMERA_MODE_CHANGED;

        if (timer != 0) {
            if (timer == 0x80) {
                Ski_FadeOutBGM_8011F490(0x64);
            }

            if (timer < 0x40) {
                Ski_DrawWipe_80121A58(PTOI(s32, (D_801403A4_curOt + 0x43F)), (struct Prim *)buf[D_801403D0_bufIdx], timer);
            }
        }

        switch (D_801403F8_raceFlags & (SKI_RACE_REPLAY | SKI_RACE_TITLE | SKI_RACE_RACING)) {
        case SKI_RACE_TITLE:
            if (--timer == 0) {
                sel = 1;
                break;
            }

            if (D_80140434_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) {
                if (menu != 0) {
                    i = D_80139BF0_menuActions[menu - 1][cursor];
                    Ski_PlaySE_8011F2E0(0);

                    switch (i & 0xFF00) {
                    default:
                        sel = i;
                        break;
                    case 0x100:
                        menu = i & 0xFF;
                        cursor = D_80139C74_menuStartCursor[menu];
                        break;
                    case 0x200:
                        D_8014040C_options ^= 1 << (u16)i;

                        if (i == 0x201) {
                            Ski_ApplySoundMode_8011F464();
                        }
                        break;
                    case 0x300:
                        Ski_ResetRecords_8012353C(i);
                        menu = 0;
                        break;
                    case 0x400:
                    case 0x500:
                        sel = i & 0xFF;

                        if ((i & 0xFF00) == 0x400) {
                            for (k = 1; k >= 0; k--) {
                                s16 t = *(s16 *)&D_80179BD0_padBufs[k].status & ~0xF00;
                                if (D_801404F8_padState[k] != 2 || t != 0x7000) {
                                    menu = 5;
                                    cursor = 0;
                                    sel = 0;
                                }
                            }
                        }
                        break;
                    }

                    if (sel != 0) {
                        // goto done leaves the frame loop from inside the switch; a flag or a copied tail changes the code; needed for the byte match
                        goto done;
                    }
                } else if (timer >= 0x80) {
                    Ski_PlaySE_8011F2E0(3);
                    menu = 1;
                    cursor = 0;
                    frame = 0;
                }
            }

            if (menu != 0) {
                if (timer < 0x12C) {
                    timer = 0x12C;
                }

                n = D_80139C2C_menuItemCounts[menu - 1];
                if (n != 0) {
                    if (D_80140434_padPressed & PAD_UP) {
                        if (--cursor < 0) {
                            cursor = 0;
                        } else {
                            Ski_PlaySE_8011F2E0(1);
                        }
                    }

                    if (D_80140434_padPressed & PAD_DOWN) {
                        if (++cursor >= n) {
                            cursor = n - 1;
                        } else {
                            Ski_PlaySE_8011F2E0(1);
                        }
                    }

                    for (i = 0; i < n; i++) {
                        hl = 0;

                        if (i == cursor) {
                            hl = -1;

                            if (D_801403E2_raceFrame & 8) {
                                hl = 1;
                            }
                        }

                        s = D_80139980_menuItems[menu - 1][i];
                        w = D_80139BF0_menuActions[menu - 1][i];

                        if (((s16)D_80139BF0_menuActions[menu - 1][i] & 0xFF00) == 0x200 &&
                            !(((s16)D_8014040C_options >> w) & 1)) {
                            while (*s++ != 0) {
                            }
                        }

                        if (hl >= 0) {
                            Ski_DrawPropText_8010147C(0x80A0, D_80139C38[menu - 1][i] + 0x10, s, hl);
                        }
                    }
                } else {
                    str = D_80139980_menuItems[menu - 1][cursor];
                    cnt = *str++;
                    y = 0x7E - cnt * 10;

                    for (i = 0; i < cnt; i++) {
                        Ski_DrawPropText_8010147C(0x80A0, y, str, 1);

                        while (*str++ != 0) {
                        }

                        y += 0x14;
                    }
                }
            } else if (D_801403E2_raceFrame & 0x10) {
                Ski_DrawPropText_8010147C(0x80A0, 0x6C, D_8013989C_pressStartStr, 1);
            }
            break;
        case SKI_RACE_RACING:
            if ((active == 0 && (D_80140434_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START))) || (D_8014050A_countdown == 0 && (D_80140434_padPressed & PAD_START))) {
                Ski_PlaySE_8011F2E0(2);
                active ^= 1;
                if (active != 0) {
                    if (cursor == 1) {
                        sel = -1;
                        break;
                    }
                } else {
                    cursor = 0;
                    frame = 0;
                }
            }

            if (timer == 0) {
                if ((D_801403F8_raceFlags & (SKI_RACE_CALLED | SKI_RACE_TIME_TRIAL)) == SKI_RACE_CALLED) {
                    timer = 0xFA;
                }
                break;
            }

            if (active != 0) {
                if (--timer == 0) {
                    sel = 1;
                }
            }
            break;
        case SKI_RACE_REPLAY:
            if ((D_80140434_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) && timer > 0x40) {
                timer = 0x40;
                Ski_FadeOutBGM_8011F490(0x32);
            }

            if ((D_801403F8_raceFlags & (SKI_RACE_CALLED | SKI_RACE_TIME_TRIAL)) == SKI_RACE_CALLED && timer > 0x190) {
                timer = 0xFA;
            }

            if (timer == 0) {
                break;
            }

            if (active != 0) {
                if (--timer == 0) {
                    sel = 1;
                }
            }
            break;
        }

        if (sel != 0) {
            break;
        }

        Ski_ResetTextCounts_80109F58();

        if (active != 0) {
            D_801403E2_raceFrame++;

            if (D_8014050A_countdown != 0) {
                D_8014050A_countdown--;

                if ((D_801403F8_raceFlags & (SKI_RACE_RACING | SKI_RACE_TIME_TRIAL)) == SKI_RACE_RACING) {
                    if (D_8014050A_countdown == 0x96) {
                        Ski_ShowBanner_8010A25C(PTOI(s32, D_80140324_banner3), 0x8014);
                        Ski_PlaySE_8011F2E0(0xA);
                    }

                    if (D_8014050A_countdown == 0x64) {
                        Ski_ShowBanner_8010A25C(PTOI(s32, D_80140328_banner2), 0x8014);
                        Ski_PlaySE_8011F2E0(0xA);
                    }

                    if (D_8014050A_countdown == 0x32) {
                        Ski_ShowBanner_8010A25C(PTOI(s32, D_8014032C_banner1), 0x8014);
                        Ski_PlaySE_8011F2E0(0xA);
                    }

                    if (D_8014050A_countdown == 0) {
                        Ski_ShowBanner_8010A25C(PTOI(s32, D_80140330_bannerGo), 0x8014);
                        Ski_PlaySE_8011F2E0(0xB);
                    }
                }
            }

            Ski_UpdateRacers_80115C48();
            Ski_UpdateRumble_8011F6B0();
        } else {
            for (i = 0; i < 4; i++) {
                Snd_SetSEVolScale_80134D18(D_8016F258_loopSEVoices[i].voice0, 0, 0);
                Snd_SetSEVolScale_80134D18(D_8016F258_loopSEVoices[i].voice1, 0, 0);
            }

            if (D_80140434_padPressed & PAD_UP) {
                if (--cursor < 0) {
                    cursor = 0;
                } else {
                    Ski_PlaySE_8011F2E0(1);
                }
            }

            if (D_80140434_padPressed & PAD_DOWN) {
                if (++cursor >= 2) {
                    cursor = 1;
                } else {
                    Ski_PlaySE_8011F2E0(1);
                }
            }

            Ski_DrawPropText_8010147C(0x80A0, 0x68, D_801402A4_pauseStr, 2);
            base = 4;

            if (!(D_801403F8_raceFlags & SKI_RACE_MATCH_RACE)) {
                base = ((D_801403F8_raceFlags & (SKI_RACE_RACING | SKI_RACE_TIME_TRIAL)) == SKI_RACE_RACING) * 2;
            }

            for (i = 0; i < 2; i++) {
                hl = (i == cursor);
                if (!hl || (frame & 8)) {
                    Ski_DrawPropText_8010147C(0x80A0, i * 20 + 0x7C, D_80139968_pauseMenuItems[base + i], hl);
                }
            }

            frame++;
        }

        switch (D_801403F8_raceFlags & (SKI_RACE_REPLAY | SKI_RACE_TITLE | SKI_RACE_RACING | SKI_RACE_TIME_TRIAL | SKI_RACE_MATCH_RACE)) {
        case SKI_RACE_REPLAY:
        case (SKI_RACE_REPLAY | SKI_RACE_TIME_TRIAL):
            Ski_UpdateRanking_80104280(active);
            Ski_UpdateCamera_80117B94(active);
            Ski_DrawRacers_80115D3C(active, 0);

            if (D_801403F8_raceFlags & SKI_RACE_REPLAY_HUD) {
                Ski_DrawHud_801028BC(active);
            } else {
                Ski_StepMessages_80102624(active);

                if (D_801403E2_raceFrame & 0x10) {
                    Ski_DrawText_80109F68(0x10, 0x10, D_801402C0_replayStr, D_80140366_textClut);
                }

                AddPrim(D_801403A4_curOt + 0x43E, &D_8015F228_textDrawModes[D_801403D0_bufIdx]);
            }

            if (D_80140434_padPressed & PAD_R2) {
                D_801403F8_raceFlags ^= SKI_RACE_REPLAY_HUD;
            }

            if (D_80140434_padPressed & PAD_R1) {
                D_801403F8_raceFlags ^= 0x800;
            }

            Ski_DrawTerrain_8011C310(active, 0);
            break;
        case SKI_RACE_RACING:
        case (SKI_RACE_RACING | SKI_RACE_TIME_TRIAL):
            Ski_UpdateRanking_80104280(active);
            Ski_UpdateCamera_80117B94(active);
            Ski_DrawRacers_80115D3C(active, 0);
            Ski_DrawHud_801028BC(active);
            Ski_DrawTerrain_8011C310(active, 0);
            break;
        case SKI_RACE_TITLE:
        case (SKI_RACE_TITLE | SKI_RACE_TIME_TRIAL):
            Ski_UpdateCamera_80117B94(active);
            Ski_DrawRacers_80115D3C(active, 0);
            AddPrim(D_801403A4_curOt + 0x43E, &D_8015F228_textDrawModes[D_801403D0_bufIdx]);

            if (menu == 0) {
                Ski_DrawTitleSprite_8010A2A0();
            }

            Ski_DrawTerrain_8011C310(active, 0);
            break;
        default:
            Ski_UpdateRanking_80104280(active);
            Ski_UpdateChaseCamera_801175C8(active, 0);
            Ski_DrawRacers_80115D3C(active, 0);
            Ski_DrawTerrain_8011C310(active, 0);
            AddPrim(D_801403A4_curOt, &o0[D_801403D0_bufIdx]);
            AddPrim(D_801403A4_curOt, &area0[D_801403D0_bufIdx]);
            D_801403A4_curOt = D_80140340_curOt2;
            Ski_UpdateChaseCamera_801175C8(active, 1);
            Ski_DrawRacers_80115D3C(active, 1);
            Ski_DrawTerrain_8011C310(active, 1);
            AddPrim(D_801403A4_curOt, &o1[D_801403D0_bufIdx]);
            AddPrim(D_801403A4_curOt, &area1[D_801403D0_bufIdx]);
            D_801403A4_curOt = D_80142C28_otBufs + D_801403D0_bufIdx * OT_LEN;
            Ski_DrawHud2P_80103A88(active);
            AddPrim(D_801403A4_curOt + 0x43E, &tl[D_801403D0_bufIdx]);
            AddPrim(D_801403A4_curOt + 0x43E, &o2[D_801403D0_bufIdx]);
            AddPrim(D_801403A4_curOt + 0x43E, &area2[D_801403D0_bufIdx]);
            break;
        }
    }
done:
    Ski_StopLoopSE_8011F444();
    Ski_StartFrame_8011FADC(0);
    DrawSync(0);
    return sel;
}
