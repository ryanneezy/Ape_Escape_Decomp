// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Ski_DrawCoursePreview_801051E8
#define DECLARES_Ski_Fatal_8011F598
#define DECLARES_SetDrawEnv
#define DECLARES_D_801404D0_courseRanks
#include "ctx.h"
#include "libgpu.h"
#include "ski.h"
#include "padbuttons.h"
#include "libetc.h"
#include "libc.h"
#include "libgte.h"

// Declared as returning s32 and taking v as s32 * and p, tpage and clut as s32 (the definition returns struct PGT4 *
// and takes SVECTOR *, struct PGT4 *, s16 and s16): the shipped code in this file needs it.
s32 Ski_DrawCoursePreview_801051E8(u32 *ot, s32 *v, s32 p, s32 tpage, s32 clut);

// Declared as unprototyped (no argument conversions) (the definition takes s32): the shipped code in this file needs
// it.
void Ski_Fatal_8011F598();

// Declared as taking dr_env as void * (Sony's declaration in libgpu.h: void SetDrawEnv(DR_ENV *dr_env, DRAWENV *env)):
// the shipped code in this file needs it.
extern void SetDrawEnv(void *, DRAWENV *);

// Declared as `s16 D_801404D0_courseRanks[]` (ski.h declares `s16 D_801404D0_courseRanks[3]`): the shipped code in this
// file needs it.
extern s16 D_801404D0_courseRanks[];

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 D_80139904_recordTimeStr[] = { 19, 82, 69, 67, 79, 82, 68, 32, 84, 73, 77, 69, 0, 0, 0, 0 };
u8 D_80139914_fastestLapStr[] = "\023FASTEST LAP";

// Data other files use too (declared in their headers), defined in the file that owns it.
u16 D_801384B4_menuScrollCurve[] = {
    0, 0xFFFD, 0xFFFB, 0xFFFF, 4, 10, 17, 25, 34, 44, 55, 67, 80, 94, 109, 125, 128, 0,
};
s32 *D_8014038C_courseSelectPack = 0;
s32 D_80140394_padHeld = 0;
MATRIX D_80142C08_viewMatrix;

typedef struct {
    u8 len[4];
    u32 rgbc0;
    u32 xy0;
    u32 rgb1;
    u32 xy1;
    u32 rgb2;
    u32 xy2;
    u32 rgb3;
    u32 xy3;
} PolyG4;

typedef struct {
    u8 dat[0x40];
} DrEnv;

static inline void setspr(SPRT *s, s16 x, s16 y, s16 w, s16 h, s16 u, s16 v, s16 clut) {
    SetSprt(s);
    SetSemiTrans(s, 0);
    SetShadeTex(s, 1);
    s->r0 = 0x80;
    s->g0 = 0x80;
    s->b0 = 0x80;
    s->x0 = x;
    s->y0 = y;
    s->w = w;
    s->h = h;
    s->u0 = u;
    s->v0 = v;
    s->clut = clut;
}

static inline void drawicon(SPRT *s, s16 x, s16 y, s16 m) {
    s16 k = D_801404D0_courseRanks[m] & 7;
    if (k < 3) {
        setspr(s, x, y, 0x28, 0x20, k * 0x28 + 0x80, 0xC0, k + 0x78E0);
        AddPrim(D_801403A4_curOt + 0x43E, s);
    }
}

static inline void puttext(s16 x, s16 y, u8 *s, u16 clut) {
    s16 x0 = x;
    u32 *ot = D_801403A4_curOt + 0x43E;
    s16 t;
    s16 n;
    SPRT_8 *p;

    for (;;) {
        u8 c = *s++;
        if (c == 0) {
            break;
        }

        if (c < 0x20) {
            if (c == '\n') {
                x = x0;
                y += 8;
            }

            if (c >= 0x10) {
                clut = D_80140366_textClut + c - 0x10;
            }

            continue;
        }

        if (c != ' ') {
            n = D_801403D8_textGlyphCount;
            t = c - 0x20;

            if (n >= 0x80) {
                break;
            }

            D_801403D8_textGlyphCount++;
            p = &D_80140D30_textGlyphs[D_801403D0_bufIdx][n];
            p->u0 = (t & 0xF) * 8;
            p->clut = clut;
            p->x0 = x;
            p->y0 = y;
            p->v0 = (t & 0x70) >> 1;
            AddPrim(ot, p);
        }

        x += 8;
    }
}

s16 Ski_CourseSelect_8010560C(u16 flags) {
    s16 ma[4];
    s16 mb[4];
    SPRT sa[2];
    TILE tb[2];
    DR_MODE mc[2];
    SPRT sd[2];
    SPRT se[2];
    SPRT sf[2];
    SPRT sg[2];
    SPRT sh[2];
    SPRT si[2];
    SPRT sj[2];
    SPRT sk[2];
    DR_MODE mm[2];
    SPRT sl[3][2];
    DR_MODE mn[2];
    SVECTOR rot;
    DrEnv pa[2];
    DrEnv pb[2][3];
    PolyG4 pc[2][3];
    s16 ya[4];
    s16 yb[4];
    u32 wb[2][3][0x100];
    DRAWENV env;
    s16 cur;
    s16 scroll;
    s16 timer;
    s16 i;
    s16 j;
    s16 v;
    s16 d;
    s16 x;
    s16 idx;
    s16 m;
    s16 t;
    s32 tt;
    s32 h2;
    s32 vb;
    s32 buf0;
    s32 buf;
    s32 *model;
    s32 r;
    s32 *p;
    u32 *w;
    PolyG4 *pg;

    cur = D_8014043A_course;
    Ski_PlayMenuBGM_8010A094();

    if (D_801403FC_terrainPrimBufs != 0) {
        Ski_Free_8011F0D4((void *)D_801403FC_terrainPrimBufs);
        D_801403FC_terrainPrimBufs = 0;
    }

    if (D_80140440_courseData != 0) {
        Ski_FreeIfSet_8011F198((void *)D_80140440_courseData);
        D_80140440_courseData = 0;
    }

    for (i = (*D_8014038C_courseSelectPack >> 2) - 2; i > 0; i--) {
        p = (s32 *)((u8 *)D_8014038C_courseSelectPack + D_8014038C_courseSelectPack[i]);
        if (*p > 0x5480) {
            Ski_Fatal_8011F598();
        }

        p = (s32 *)Ski_Decompress_8011E748((u8 *)p, 0);
        Ski_LoadTim_8011EC00((u32 *)p, -1, -1, -1, -1);

        if (i - 1 < 3) {
            ma[i - 1] = D_801403E6_timTpage;
            mb[i - 1] = D_801403D4_timClut;
        }

        DrawSync(0);
        Ski_Free_8011F244(p);
    }

    model = (s32 *)Ski_Decompress_8011E748((u8 *)((s32 *)((u8 *)D_8014038C_courseSelectPack + *D_8014038C_courseSelectPack)), 0);
    buf0 = PTOI(s32, Ski_Alloc_8011F054(0x9C04));
    if (buf0 == 0) {
        Ski_Fatal_8011F598();
    }

    if (cur < 0) {
        cur = 0;
    }

    if (cur >= 3) {
        cur = 2;
    }

    for (i = 0; i < 2; i++) {
        setspr(&sa[i], 0xCE, 0x10, 0x68, 0x30, 0x60, 0x90, 0x7958);
        SetTile(&tb[i]);
        SetSemiTrans(&tb[i], 1);
        tb[i].x0 = 0xD4;
        tb[i].y0 = 0x16;
        tb[i].w = 0x68;
        tb[i].h = 0x30;
        (&tb[i])->g0 = 0x40;
        (&tb[i])->r0 = 0;
        (&tb[i])->b0 = 0x20;
        SetDrawMode(&mc[i], 0, 0, (u16)GetTPage(1, 0, 0x280, 0), 0);
        setspr(&sd[i], 0xCC, 0x50, 0x42, 0xC, 0, 0xB8, 0x78D9);
        se[i] = sd[i];
        SetSemiTrans(&se[i], 1);
        se[i].clut = 0x78DC;
        setspr(&sf[i], 0xCC, 0x50, 0x2A, 0xC, 0x42, 0xB8, 0x78D9);
        sg[i] = sf[i];
        SetSemiTrans(&sg[i], 1);
        sg[i].clut = 0x78DC;
        setspr(&sh[i], 0xCC, 0x50, 0x2A, 0xC, 0x70, 0xB8, 0x78D9);
        si[i] = sh[i];
        SetSemiTrans(&si[i], 1);
        si[i].clut = 0x78DC;
        setspr(&sj[i], 0xCC, 0x60, 0x70, 0x10, 0x70, 0xD0, 0x78D8);
        sk[i] = sj[i];
        SetSemiTrans(&sk[i], 1);
        sk[i].clut = 0x78DC;
        SetDrawMode(&mm[i], 0, 0, (u16)GetTPage(0, 2, 0x280, 0), 0);
        SetDrawMode(&mn[i], 0, 0, (u16)GetTPage(0, 0, 0x180, 0), 0);
    }

    Ski_InitMenuBackground_80104C60(0);
    scroll = 0;
    timer = 0;
    VSync(0);
    SetDispMask(1);
    Ski_ResetOTs_80123760();
    rot.vx = rot.vy = rot.vz = 0;
    D_80140394_padHeld = -1;

    for (;;) {
        Ski_UpdatePads_8011F930();
        Ski_StartFrame_8011FADC(1);
        Ski_DrawMenuBackground_80105118();
        AddPrim(D_801403A4_curOt + 1, &sa[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 1, &tb[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 1, &mc[D_801403D0_bufIdx]);
        v = abs(scroll) - 8;
        if (v <= 0) {
            sd[D_801403D0_bufIdx].x0 = 0xCC;
            sd[D_801403D0_bufIdx].y0 = 0x50;
            se[D_801403D0_bufIdx].x0 = 0xCF;
            se[D_801403D0_bufIdx].y0 = 0x53;
            sf[D_801403D0_bufIdx].x0 = 0x104;
            sf[D_801403D0_bufIdx].y0 = 0x84;
            sg[D_801403D0_bufIdx].x0 = 0x107;
            sg[D_801403D0_bufIdx].y0 = 0x87;
            sh[D_801403D0_bufIdx].x0 = 0x104;
            sh[D_801403D0_bufIdx].y0 = 0x92;
            si[D_801403D0_bufIdx].x0 = 0x107;
            si[D_801403D0_bufIdx].y0 = 0x95;
            sj[D_801403D0_bufIdx].x0 = 0xCC;
            sj[D_801403D0_bufIdx].y0 = 0x68;
            sk[D_801403D0_bufIdx].x0 = 0xD1;
            sk[D_801403D0_bufIdx].y0 = 0x6D;
        } else {
            d = v / 3;
            sd[D_801403D0_bufIdx].x0 = d + 0xCC;
            sd[D_801403D0_bufIdx].y0 = d + 0x50;
            se[D_801403D0_bufIdx].x0 = 0xCF - d;
            se[D_801403D0_bufIdx].y0 = 0x53 - d;
            sf[D_801403D0_bufIdx].x0 = d + 0x104;
            sf[D_801403D0_bufIdx].y0 = d + 0x84;
            sg[D_801403D0_bufIdx].x0 = 0x107 - d;
            sg[D_801403D0_bufIdx].y0 = 0x87 - d;
            sh[D_801403D0_bufIdx].x0 = d + 0x104;
            sh[D_801403D0_bufIdx].y0 = d + 0x92;
            si[D_801403D0_bufIdx].x0 = 0x107 - d;
            si[D_801403D0_bufIdx].y0 = 0x95 - d;
            sj[D_801403D0_bufIdx].x0 = d + 0xCC;
            sj[D_801403D0_bufIdx].y0 = d + 0x68;
            sk[D_801403D0_bufIdx].x0 = 0xD1 - v / 2;
            sk[D_801403D0_bufIdx].y0 = 0x6D - v / 2;
        }

        sd[D_801403D0_bufIdx].v0 = se[D_801403D0_bufIdx].v0 = cur * 12 + 0xB8;
        sf[D_801403D0_bufIdx].v0 = sg[D_801403D0_bufIdx].v0 = cur * 12 + 0xB8;
        sh[D_801403D0_bufIdx].v0 = si[D_801403D0_bufIdx].v0 = cur < 2 ? 0xB8 : 0xC4;
        sj[D_801403D0_bufIdx].v0 = sk[D_801403D0_bufIdx].v0 = (cur << 4) - 0x30;
        AddPrim(D_801403A4_curOt + 1, &sd[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 1, &se[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 1, &sf[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 1, &sg[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 1, &sh[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 1, &si[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 1, &sj[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 1, &sk[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 1, &mm[D_801403D0_bufIdx]);
        rot.vy += 8;

        if (scroll >= 0) {
            h2 = D_801384B4_menuScrollCurve[scroll];
        } else {
            h2 = -D_801384B4_menuScrollCurve[-scroll];
        }

        idx = -1;

        for (i = j = 0; i < 5; i++) {
            // vb is never read; the assignment keeps h2 - 0xBC a separate add; needed for the byte match
            tt = (i << 7) + (vb = h2 - 0xBC);
            t = tt;
            x = tt + 0x78;
            if (x >= 0) {
                ya[j] = tt;
                yb[j] = tt;

                if ((s16)tt < 0) {
                    t = 0;
                }

                if (x >= 0x100) {
                    x = 0x100;
                }

                ya[j] -= t;
                SetDefDrawEnv(&env, 0x18, ((D_801403D0_bufIdx ^ 1) << 8) + t, 0xA0, x - t);
                env.isbg = 0;
                SetDrawEnv(&pb[D_801403D0_bufIdx][j], &env);
                pg = &pc[D_801403D0_bufIdx][j];
                pg->len[3] = 8;
                pg->rgbc0 = 0x38000000;
                pg->rgb1 = 0x400000;
                pg->rgb2 = 0x400000;
                pg->rgb3 = 0x600000;
                pg->xy1 = 0xFF;
                pg->xy0 = 0;
                pg->xy2 = 0x780000;
                pg->xy3 = 0x7800A0;

                if (++j >= 3) {
                    break;
                }
            } else {
                idx = i;
            }
        }

        buf = buf0;
        D_80142C08_viewMatrix.t[1] = 0;
        D_80142C08_viewMatrix.t[0] = 0;
        D_80142C08_viewMatrix.t[2] = 0x800;

        if (D_801403D0_bufIdx != 0) {
            buf = buf0 + 0x4E00;
        }

        rot.vx = 0x200;
        RotMatrix(&rot, &D_80142C08_viewMatrix);
        SetRotMatrix(&D_80142C08_viewMatrix);
        SetTransMatrix(&D_80142C08_viewMatrix);
        SetGeomScreen(0x1C0);
        SetGeomOffset(0x50, ya[0] + 0x3C);
        w = wb[D_801403D0_bufIdx][0];
        m = (cur + idx + 2) % 3;
        ClearOTag(w, 0x100);
        r = Ski_DrawCoursePreview_801051E8(w, model + (model[m] >> 2), buf, ma[m], mb[m]);
        AddPrims(D_801403A4_curOt + 0x41C, w, w + 0xFF);
        AddPrim(D_801403A4_curOt + 0x41C, &pc[D_801403D0_bufIdx][0]);
        AddPrim(D_801403A4_curOt + 0x41C, &pb[D_801403D0_bufIdx][0]);

        if (flags & 1) {
            drawicon(&sl[0][D_801403D0_bufIdx], 0x1C, yb[0] + 0x4C, m);
        }

        if (timer != 0) {
            i = timer;
            if (i >= 9) {
                i = 8;
            }

            rot.vx = i * 0x30 + 0x200;
        } else {
            rot.vx = 0x200 - (D_80140408_rightStickY + D_8014040A_rightStickYP2) * 2;
        }

        RotMatrix(&rot, &D_80142C08_viewMatrix);
        SetRotMatrix(&D_80142C08_viewMatrix);
        SetTransMatrix(&D_80142C08_viewMatrix);
        SetGeomScreen(0x1C0);
        SetGeomOffset(0x50, ya[1] + 0x3C);
        w = wb[D_801403D0_bufIdx][1];
        m = (cur + idx + 3) % 3;
        ClearOTag(w, 0x100);
        r = Ski_DrawCoursePreview_801051E8(w, model + (model[m] >> 2), r, ma[m], mb[m]);
        AddPrims(D_801403A4_curOt + 0x41B, w, w + 0xFF);
        AddPrim(D_801403A4_curOt + 0x41B, &pc[D_801403D0_bufIdx][1]);
        AddPrim(D_801403A4_curOt + 0x41B, &pb[D_801403D0_bufIdx][1]);

        if (flags & 1) {
            drawicon(&sl[1][D_801403D0_bufIdx], 0x1C, yb[1] + 0x4C, m);
        }

        rot.vx = 0x200;
        RotMatrix(&rot, &D_80142C08_viewMatrix);
        SetRotMatrix(&D_80142C08_viewMatrix);
        SetTransMatrix(&D_80142C08_viewMatrix);
        SetGeomScreen(0x1C0);
        SetGeomOffset(0x50, ya[2] + 0x3C);
        w = wb[D_801403D0_bufIdx][2];
        m = (cur + idx + 4) % 3;
        ClearOTag(w, 0x100);
        r = Ski_DrawCoursePreview_801051E8(w, model + (model[m] >> 2), r, ma[m], mb[m]);
        AddPrims(D_801403A4_curOt + 0x41A, w, w + 0xFF);
        AddPrim(D_801403A4_curOt + 0x41A, &pc[D_801403D0_bufIdx][2]);
        AddPrim(D_801403A4_curOt + 0x41A, &pb[D_801403D0_bufIdx][2]);

        if (flags & 1) {
            drawicon(&sl[2][D_801403D0_bufIdx], 0x1C, yb[2] + 0x4C, m);
        }

        SetDrawEnv(&pa[D_801403D0_bufIdx], &D_80179C80_drawEnvs[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 0x41D, &pa[D_801403D0_bufIdx]);
        AddPrim(D_801403A4_curOt + 0x43E, &mn[D_801403D0_bufIdx]);

        if (r - buf >= 0x4E00) {
            Ski_Fatal_8011F598();
        }

        D_8014040E_propTextCount = 0;
        D_801403D8_textGlyphCount = 0;

        if (flags & 1) {
            puttext(0xD0, 0xC4, D_80139904_recordTimeStr, D_80140366_textClut);
            puttext(0xD8, 0xCC, Ski_FormatTime_8010198C(&D_80179C38_recordTimes[cur]), D_80140366_textClut);
            puttext(0xD0, 0xDC, D_80139914_fastestLapStr, D_80140366_textClut);
            puttext(0xD8, 0xE4, Ski_FormatTime_8010198C(&D_80179D68_fastestLapTimes[cur]), D_80140366_textClut);

            if (Ski_CompareTime_8011ED9C(&D_80179D68_fastestLapTimes[cur], &D_80179C18_record2Times[cur]) > 0) {
                puttext(0xD8, 0xEC, Ski_FormatTime_8010198C(&D_80179C18_record2Times[cur]), D_80140366_textClut + 5);
            }
        }

        AddPrim(D_801403A4_curOt + 0x43E, &D_8015F228_textDrawModes[D_801403D0_bufIdx]);

        if (timer == 0) {
            if (D_80140434_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START)) {
                timer = 1;
                Ski_PlaySE_8011F2E0(0);
            }

            if (D_80140434_padPressed & PAD_UP) {
                if (--cur < 0) {
                    cur = 2;
                }

                scroll = -0x10;
                Ski_PlaySE_8011F2E0(1);
            }

            if (D_80140434_padPressed & PAD_DOWN) {
                if (++cur >= 3) {
                    cur = 0;
                }

                scroll = 0x10;
                Ski_PlaySE_8011F2E0(1);
            }
        } else if (++timer >= 0x1F) {
            break;
        }

        if (scroll != 0) {
            if (scroll >= 0) {
                if (--scroll < 0) {
                    scroll = 0;
                }
            } else {
                if (++scroll >= 0) {
                    scroll = 0;
                }
            }
        }
    }

    Ski_StartFrame_8011FADC(0);
    DrawSync(0);
    Ski_Free_8011F0D4((void *)buf0);
    Ski_Free_8011F244(model);

    if (cur >= 0) {
        D_8014043A_course = cur;
    }

    return cur;
}
