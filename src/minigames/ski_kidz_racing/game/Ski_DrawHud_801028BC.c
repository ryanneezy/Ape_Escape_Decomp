// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_80140490_camRacer
#define DECLARES_D_801558D0_rankSprites
#include "ctx.h"
#include "skiracer.h"
#include "libgpu.h"
#include "ski.h"
#include "gpuwords.h"
#include "libc.h"

// Declared as `s16 D_80140490_camRacer __attribute__((section(".data")))` (ski.h declares `s16 D_80140490_camRacer`):
// the shipped code in this file needs it.
extern s16 D_80140490_camRacer __attribute__((section(".data")));

// Declared as `SprtWords D_801558D0_rankSprites[]` (ski.h declares `SPRT D_801558D0_rankSprites[]`): the shipped code
// in this file needs it.
extern SprtWords D_801558D0_rankSprites[];

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern u16 D_801558DC_rankSpritesUv[];
extern u8 D_80141E86_racerRaceTimes[][0x80];
u8 D_801383B0_rankLabels[][4] = {
    { 49, 83, 84, 0 }, { 50, 78, 68, 0 }, { 51, 82, 68, 0 }, { 52, 94, 95, 0 }, { 53, 94, 95, 0 },
};
u16 D_8013838C_rankSpriteUV[5] = { 128, 0x2080, 0x4080, 192, 0x20C0 };
u16 D_80138398_rankSpriteClut[5] = { 0x7820, 0x7821, 0x7822, 0x7823, 0x7823 };
u16 D_801383A4_charIconXOffset[] = { 0, 0, 0xFFFC, 0, 0, 0 };
extern u8 D_80140260_strLapTimeRowFmt[];

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_8014034C_speedKmh = 0;

#define SPR2(i, b) (&((SPRT (*)[2])D_8015D940_rankIconSprites)[i][b])

static inline void text(s16 x, s16 y, u8 *str, s16 clut) {
    u8 c;
    s16 x0;
    u32 *t;
    SPRT_8 *g;

    x0 = x;
    t = D_801403A4_curOt + 0x43E;

    for (;;) {
        c = *str++;
        if (c == 0) {
            return;
        }

        if (c < 0x20) {
            if (c == 0xA) {
                x = x0;
                y += 8;
            }

            if (c >= 0x10) {
                clut = D_80140366_textClut + c - 0x10;
            }
        } else {
            if (c != 0x20) {
                c -= 0x20;

                if (D_801403D8_textGlyphCount >= 0x80) {
                    return;
                }

                g = &D_80140D30_textGlyphs[D_801403D0_bufIdx][D_801403D8_textGlyphCount++];
                g->u0 = (c & 0xF) << 3;
                g->clut = clut;
                g->x0 = x;
                g->y0 = y;
                g->v0 = (c & 0x70) >> 1;
                AddPrim(t, g);
            }

            x += 8;
        }
    }
}

void Ski_DrawHud_801028BC(s16 active) {
    u8 buf[0x40];
    u32 *ot;
    s16 k;
    u8 *p;
    u8 *q;
    SkiBanner *e;
    u16 spriteX;
    u16 spriteY;
    u16 spriteW;
    u16 spriteH;
    u16 spriteU;
    u16 tA;
    u16 tE;
    s16 id;
    u8 (*pn)[0x80];
    u16 *pd;
    s16 v;
    s16 x;
    s16 y;
    s16 col;
    SPRT *sp;

    ot = D_801403A4_curOt + 0x43E;

    if (active != 0) {
        if (D_8015DA08_messageTimers[0] != 0) {
            D_8015DA08_messageTimers[0]--;
            if ((D_8015DA08_messageTimers[0] & 0x3FFF) == 0) {
                D_8015DA08_messageTimers[0] = 0;
            }

            if ((D_8015DA08_messageTimers[0] ^ 0x10) & 0x8010) {
                p = D_80155920_messageText[0];
                if (p[0] == 0x18) {
                    Ski_DrawPropText_8010147C(D_80144E60_messageX[0], D_80144E70_messageY[0], p + 1, 0);
                } else if (p[0] == 0x1F) {
                    AddPrim(ot, &D_801420B0_textDrawModesCopy[D_801403D0_bufIdx]);
                    AddPrim(ot, &D_80141D30_bannerSprites[D_801403D0_bufIdx]);
                    AddPrim(ot, &D_80140518_bannerDrawMode[D_801403D0_bufIdx]);
                } else {
                    text(D_80144E60_messageX[0], D_80144E70_messageY[0], p, D_80140366_textClut);
                }
            }

            if (D_8015DA08_messageTimers[0] == 0 || (D_8015DA08_messageTimers[2] != 0 && (D_8015DA08_messageTimers[0] & 0x3FFF) < 0x41)) {
                for (k = 0; k < 6; k++) {
                    D_8015DA08_messageTimers[k] = D_8015DA08_messageTimers[k + 2];
                    D_80144E60_messageX[k] = D_80144E60_messageX[k + 2];
                    D_80144E70_messageY[k] = D_80144E70_messageY[k + 2];
                    D_80155920_messageText[k] = D_80155920_messageText[k + 2];
                }

                D_8015DA08_messageTimers[k] = 0;

                q = D_80155920_messageText[0];
                if (q[0] == 0x1F) {
                    e = &D_8013832C_bannerTable[q[1]];
                    D_80144E60_messageX[0] = e->x;
                    D_80144E70_messageY[0] = e->y;

                    spriteX = e->x;
                    spriteY = e->y;
                    spriteW = e->w;
                    spriteH = e->h;
                    spriteU = e->u;
                    tA = e->v;
                    tE = e->clut;

                    SetSprt(&D_80141D30_bannerSprites[0]);
                    SetSemiTrans(&D_80141D30_bannerSprites[0], 0);
                    SetShadeTex(&D_80141D30_bannerSprites[0], 1);

                    D_80141D30_bannerSprites[0].r0 = 0x80;
                    D_80141D30_bannerSprites[0].g0 = 0x80;
                    D_80141D30_bannerSprites[0].b0 = 0x80;
                    D_80141D30_bannerSprites[0].x0 = spriteX;
                    D_80141D30_bannerSprites[0].y0 = spriteY;
                    D_80141D30_bannerSprites[0].w = spriteW;
                    D_80141D30_bannerSprites[0].h = spriteH;
                    D_80141D30_bannerSprites[0].u0 = spriteU;
                    D_80141D30_bannerSprites[0].v0 = tA;
                    D_80141D30_bannerSprites[0].clut = tE;

                    SetDrawMode(&D_80140518_bannerDrawMode[0], 0, 0, e->tpage, 0);

                    D_80141D30_bannerSprites[1] = D_80141D30_bannerSprites[0];
                    D_80140518_bannerDrawMode[1] = D_80140518_bannerDrawMode[0];
                }
            }
        }
    } else if (D_8015DA08_messageTimers[0] & 0x4000) {
        p = D_80155920_messageText[0];
        if (p[0] == 0x18) {
            Ski_DrawPropText_8010147C(D_80144E60_messageX[0], D_80144E70_messageY[0], p + 1, 0);
        } else if (p[0] == 0x1F) {
            AddPrim(ot, &D_801420B0_textDrawModesCopy[D_801403D0_bufIdx]);
            AddPrim(ot, &D_80141D30_bannerSprites[D_801403D0_bufIdx]);
            AddPrim(ot, &D_80140518_bannerDrawMode[D_801403D0_bufIdx]);
        } else {
            text(D_80144E60_messageX[0], D_80144E70_messageY[0], p, D_80140366_textClut);
        }
    }

    AddPrim(ot, &D_80142AC8_fastestLapLabelSprites[D_801403D0_bufIdx]);
    text(0x10, 0x48, Ski_FormatTime_8010198C(&D_80179D68_fastestLapTimes[D_8014043A_course]), D_80140366_textClut);

    if (!(D_801403F8_raceFlags & SKI_RACE_TIME_TRIAL)) {
        AddPrim(ot, &D_80145898_totalTimeLabelSprites[D_801403D0_bufIdx]);
        text(0x10, 0x60, Ski_FormatTime_8010198C((SkiTime *)D_80141E86_racerRaceTimes[D_80140380_player1Char]), D_80140366_textClut);
    }

    AddPrim(ot, &D_80142AF0_lapTimeLabelSprites[D_801403D0_bufIdx]);

    for (k = 0; k < D_801403B8_lapCount; k++) {
        if (active != 0) {
            v = D_80140428_lapFlash[k];
            if (v != 0) {
                D_80140428_lapFlash[k] = v - 1;
            }
        } else {
            v = 0;
        }

        if (!(v & 0x10)) {
            sprintf(buf, D_80140260_strLapTimeRowFmt, k == D_80140346_curLap ? 0x14 : 0x10, Ski_FormatTime_8010198C(&D_80142B18_lapTimes[k]));
            text(0x1C, k * 8 + 0x18, buf, D_80140366_textClut);
        }
    }

    sprintf(buf, D_80140268_strSpeedFmt, D_8014034C_speedKmh);
    text(0x10, 0xE0, buf, D_80140366_textClut);

    for (k = 0; k < 5; k++) {
        id = D_80179D38_rankOrder[k];
        pd = D_801558DC_rankSpritesUv;

        if (id == D_80140490_camRacer && (D_80141E30_racers[id].flags & (SKI_RACER_FINISHED | SKI_RACER_CALLED))) {
            SprtWords *pv = D_801558D0_rankSprites;
            *(u16 *)((u8 *)pd + D_801403D0_bufIdx * 20) = D_8013838C_rankSpriteUV[k];
            pv[D_801403D0_bufIdx].clut = D_80138398_rankSpriteClut[k];
            AddPrim(ot, &pv[D_801403D0_bufIdx]);
        }

        if (active != 0) {
            s16 *b = D_80179C48_timeFlash;
            s16 *c = (s16 *)((id << 1) + PTOI(u32, b));
            if (*c != 0) {
                pn = D_80141E86_racerRaceTimes;
                (*c)--;
            }

            v = *c;
        } else {
            v = 0;
        }

        if (!(v & 0x10)) {
            x = k * 8 + 0x78;
            y = k * 12 + 4;
            col = D_80140366_textClut;
            sp = (SPRT *)((u8 *)D_8015D940_rankIconSprites + (D_801403D0_bufIdx * 20 + id * 40));
            sp->x0 = x + D_801383A4_charIconXOffset[D_80141E30_racers[id].character];
            sp->y0 = y;

            if (id == D_80140380_player1Char) {
                col += 2;
                SetShadeTex(SPR2(id, D_801403D0_bufIdx), 1);
            } else {
                SetShadeTex(SPR2(id, D_801403D0_bufIdx), 0);
            }

            AddPrim(ot, SPR2(id, D_801403D0_bufIdx));
            x += 0x18;
            y += 8;

            if (D_801403F8_raceFlags & SKI_RACE_TIME_TRIAL) {
                text(x, y, Ski_FormatTime_8010198C(&D_80179BB8_racerTimes[id]), col);
            } else {
                if (D_80141E30_racers[id].flags & (SKI_RACER_FINISHED | SKI_RACER_CALLED)) {
                    if (D_80141E30_racers[id].flags & SKI_RACER_FINISHED) {
                        text(x, y, Ski_FormatTime_8010198C((SkiTime *)((u8 *)((id << 7) + PTOI(u32, pn)))), col);
                    } else {
                        text(x + 8, y, D_801383B0_rankLabels[k], col);
                    }
                } else {
                    sprintf(buf, D_80140270_strLapCountFmt, D_80141E30_racers[id].lap + 1, D_8014050C_courseLaps);
                    text(x + 8, y, buf, col);
                }
            }
        }
    }

    AddPrim(ot, &D_8015F228_textDrawModes[D_801403D0_bufIdx]);
    AddPrim(ot, &D_80141D58_courseMapSprites[D_801403D0_bufIdx]);
    AddPrim(ot, &D_80144E28_courseMapDrawModes[D_801403D0_bufIdx]);
}
