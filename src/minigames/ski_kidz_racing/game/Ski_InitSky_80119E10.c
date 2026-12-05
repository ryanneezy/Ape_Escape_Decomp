// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Ski_Fatal_8011F598
#include "ctx.h"
#include "sprt.h"
#include "libgpu.h"
#include "ski.h"

// Declared as taking no arguments (the definition takes 1): the shipped code in this file needs it.
void Ski_Fatal_8011F598(void);

// Data other files use too (declared in their headers), defined in the file that owns it.
SkiSkyPanel D_80177F00_skyPanels[4];

void Ski_InitSky_80119E10(s32 unused) {
    RECT r;
    s16 i;
    s16 j;
    SkiSkyPanel *p;
    SPRT *s;
    POLY_FT4 *e;

    if (D_801403FC_terrainPrimBufs == 0) {
        D_801403FC_terrainPrimBufs = (u32 *)Ski_Alloc_8011F054(0xA900);
        if (D_801403FC_terrainPrimBufs == 0) {
            Ski_Fatal_8011F598();
        }
    }

    for (i = 0; i < 4; i++) {
        p = &D_80177F00_skyPanels[i];
        SetTile(&p->t0);
        s = &p->spr;
        p->t0.x0 = 0;
        p->t0.w = 0x140;
        p->t1 = p->t0;
        p->t0.r0 = 0x80;
        p->t0.g0 = 0xE8;
        p->t0.b0 = 0xF8;
        p->t1.r0 = 0xE4;
        p->t1.g0 = 0xFC;
        p->t1.b0 = 0xFC;
        SetSprt(s);
        SetShadeTex(s, 1);
        p->spr.u0 = 0xC0;
        p->spr.v0 = 0xC0;
        p->spr.clut = 0x7824;
        p->spr.x0 = 0;
        p->spr.w = 0x140;
        r.x = 0xC0;
        r.y = 0xC0;
        r.w = 0x40;
        r.h = 0x40;
        SetDrawMode(&p->drawMode, 0, 0, 0x15, &r);
        r.x = 0;
        r.y = 0;
        r.w = 0x100;
        r.h = 0x100;
        SetTexWindow(&p->texWindow, &r);

        for (j = 0; j < 2; j++) {
            e = &p->ft[j];
            SetPolyFT4(e);
            SetShadeTex(e, 1);
            SetSemiTrans(e, 0);
            p->ft[j].tpage = GetTPage(1, 0, 0x200, 0);
            p->ft[j].clut = 0x7A18;
        }
    }
}
