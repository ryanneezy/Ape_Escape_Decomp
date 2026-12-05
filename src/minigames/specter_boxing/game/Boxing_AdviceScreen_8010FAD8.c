// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_SetDrawOffset
#define DECLARES_D_80135D40_camRot
#include "ctx.h"
#include "boxer.h"
#include "libgpu.h"
#include "mini2_sprt.h"
#include "padbuttons.h"
#include "libetc.h"
#include "libgte.h"

// Declared as taking p as void * and ofs as Vec2s * (Sony's declaration in libgpu.h: void SetDrawOffset(DR_OFFSET *p,
// u16 *ofs)): the shipped code in this file needs it.
extern void SetDrawOffset(void *, Vec2s *);

// Declared as `SVECTOR D_80135D40_camRot` (boxing.h declares `s16 D_80135D40_camRot`): the shipped code in this file
// needs it.
extern SVECTOR D_80135D40_camRot;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern s8 *D_8012D0E8_adviceDemoScripts[];
// "Press to_return"
u16 D_8012F478_pressToReturnText[] = { 0xFF03, 146, 208, 80, 114, 101, 115, 115, 0xFF03, 188, 226, 116, 111, 95, 114,
    101, 116, 117, 114, 110, 0xFFFF };
// "[1] Press_up_to punch Pull_down_first and_up_to punch_harder."
u16 D_8012F4A4_advicePage1Text[] = { 0xFF03, 160, 48, 91, 49, 93, 0xFF00, 134, 74, 80, 114, 101, 115, 115, 95, 117, 112,
    95, 116, 111, 0xFF00, 134, 92, 112, 117, 110, 99, 104, 0xFF01, 134, 110, 80, 117, 108, 108, 95, 100, 111, 119, 110,
    95, 102, 105, 114, 115, 116, 0xFF00, 134, 128, 97, 110, 100, 95, 117, 112, 95, 116, 111, 0xFF00, 134, 146, 112, 117,
    110, 99, 104, 95, 104, 97, 114, 100, 101, 114, 46, 0xFFFF };
// "[2] Pull_down_to guard."
u16 D_8012F53C_advicePage2Text[] = { 0xFF03, 160, 48, 91, 50, 93, 0xFF00, 134, 74, 80, 117, 108, 108, 95, 100, 111, 119,
    110, 95, 116, 111, 0xFF00, 134, 92, 103, 117, 97, 114, 100, 46, 0xFFFF };
// "[3] Move_left_or right_to_sway."
u16 D_8012F57C_advicePage3Text[] = { 0xFF03, 160, 48, 91, 51, 93, 0xFF00, 134, 74, 77, 111, 118, 101, 95, 108, 101, 102,
    116, 95, 111, 114, 0xFF00, 134, 92, 114, 105, 103, 104, 116, 95, 116, 111, 95, 115, 119, 97, 121, 46, 0xFFFF };
// "[4] To_punch consecutively, the_right timing_is important."
u16 D_8012F5CC_advicePage4Text[] = { 0xFF03, 160, 48, 91, 52, 93, 0xFF00, 134, 74, 84, 111, 95, 112, 117, 110, 99, 104,
    0xFF00, 134, 92, 99, 111, 110, 115, 101, 99, 117, 116, 105, 118, 101, 108, 121, 44, 0xFF01, 134, 110, 116, 104, 101,
    95, 114, 105, 103, 104, 116, 0xFF01, 134, 128, 116, 105, 109, 105, 110, 103, 95, 105, 115, 0xFF01, 134, 146, 105,
    109, 112, 111, 114, 116, 97, 110, 116, 46, 0xFFFF };
u16 *D_8012D034_adviceText[] = {
    D_8012F4A4_advicePage1Text, D_8012F53C_advicePage2Text, D_8012F57C_advicePage3Text, D_8012F5CC_advicePage4Text,
};

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_80135D0A_playerFlags = 0;

typedef struct {
    u32 a, b, c;
} Spr;

// The advice pages' demo inputs, played on the boxer: 5-byte frames {frames to hold, the 4 stick values}; a frame
// count of 0 starts a 2-byte control {0, k}: k = -1 stops the flashing sprite drawn at (0x2D, 0x90), another negative
// k starts it, k >= 0 jumps to byte k of the script (each ends with such a jump; the zero bytes after it are padding).
s8 D_8012D044_punchDemoScript[] = { 40, -16, -60, 16, -60, 20, 16, 56, 16, -60, 100, -16, -60, -12, 60, 0, 5 };
s8 D_8012D058_guardDemoScript[] = { 20, 8, -60, -8, -60, 30, 12, -60, -6, -60, 40, 8, -60, -10, -60, 0, 0 };
s8 D_8012D06C_swayDemoScript[] = { 50, -8, -60, 8, -60, 10, 0, -60, 24, -60, 16, -52, -32, -52, -32, 4, 0, -60, 0, -60, 16, 52, -32,
    52, -32, 4, 0, -60, 0, -60, 16, -24, -32, -24, -32, 0, 0 };
s8 D_8012D094_consecutivePunchDemoScript[] = { 60, -16, -60, 16, -60, 0, -2, 10, 16, 56, 16, -60, 8, -16, -60, -12, 60, 11, 16, 56, 16, -60, 10,
    -16, -60, -12, 60, 8, 16, 56, 16, -60, 11, -16, -60, -12, 60, 9, 16, 56, 16, -60, 10, -16, -60, -12, 60, 40, -16,
    -60, 16, -60, 0, -1, 20, -16, -60, 16, -60, 18, 24, 56, 24, -60, 20, -16, -60, -12, 60, 18, 24, 56, 16, -60, 18,
    -16, -60, -12, 60, 0, 0 };
s8 *D_8012D0E8_adviceDemoScripts[] = { D_8012D044_punchDemoScript, D_8012D058_guardDemoScript, D_8012D06C_swayDemoScript, D_8012D094_consecutivePunchDemoScript };

void Boxing_AdviceScreen_8010FAD8(void) {
    Spr spr[2];
    u8 *bufs[4];
    Vec2s ofs;
    RECT box;
    SVECTOR rot;
    MATRIX m;
    s16 i;
    u8 *dst;
    u8 *base;
    u8 *src;
    s32 len;
    s16 sel;
    s8 *seq;
    s16 mark;
    s16 cnt;
    s16 c;
    s16 d;
    s8 k;
    SPRT *p;
    Boxer *e;

    dst = D_80159FA0_boxerModelCopies;

    for (i = 0; i < 2; i++) {
        base = (u8 *)D_80135D48_models;
        src = base + ((s32 *)base)[i + 14];
        bufs[i] = src;
        bufs[i + 2] = dst;
        len = base + ((s32 *)base)[i + 15] - src;
        memcpy(dst, src, len);
        dst += len;
    }

    for (i = 0; i < 2; i++) {
        ofs.x = D_8016A4D0_drawEnvs[i].ofs[0] - 0x5D;
        ofs.y = D_8016A4D0_drawEnvs[i].ofs[1];
        SetDrawOffset(&spr[i], &ofs);
    }

    Boxing_InitBoxers_801053FC();
    Boxing_ResetRound_8010A19C();
    D_80146380_boxers[0].z = -0x20;
    Boxing_ClearOTs_80117EC4();
    D_80135D50_hudOt = D_801473D0_hudOts[0];
    mark = 0;
    cnt = 0;
    D_80135D98_bufIdx = 0;
    D_80135D1A_sceneTimer = 0;
    D_80135D00_frameCount = 0;
    D_80135D08_gameFlags = 0x210;
    D_80135D0A_playerFlags |= 0xC000;
    SetDispMask(1);
    D_80135D20_padHeld = -1;
    DrawSync(0);
    VSync(0);
    e = D_80146380_boxers;
    e->stick[3] = 0;
    e->stick[2] = 0;
    e->stick[1] = 0;
    e->stick[0] = 0;
    sel = 0;
    seq = D_8012D0E8_adviceDemoScripts[0] - 5;

    do {
        if (D_80135DC2_bgmIndex != 1 || D_80135DCC_bgmVolume == 0) {
            if (D_80135DC2_bgmIndex < 0 || D_80135DCC_bgmVolume == 0) {
                Boxing_PlayBgm_8011187C(1);
            } else {
                Boxing_FadeOutBgm_801121B4(0x32);
            }
        }

        Boxing_BeginFrame_801135E8(0);
        ClearOTag(D_80135D90_curOt, 0x400);
        D_80135D00_frameCount++;
        Boxing_DrawSprite_80101F00(D_80135D50_hudOt, 8, 0xC, 0x19);
        Boxing_DrawBackdrop_8010CCCC();
        Boxing_PrintText_80104BA4(D_8012F478_pressToReturnText);
        Boxing_PrintText_80104BA4(D_8012D034_adviceText[sel]);
        p = D_80135D28_primCursor;
        Boxing_DrawSprite_80101F00((u32 *)(D_80135D50_hudOt + 0xD), 0xA8, 0xE1, 0x20);
        p->w = 0x12;

        if (D_80135D00_frameCount & 0x10) {
            p->u0 += 0x12;
        }

        if (D_80135D00_frameCount & 8) {
            box.x = 0xAC;
            box.y = 0x31;
            box.w = 0xC;
            box.h = 0x10;
            Boxing_DrawArrows_80115334(&box, PTOI(s32, (D_80135D50_hudOt + 0xD)), 3);
        }

        if (mark != 0 && ((D_80135D00_frameCount - mark) & 0x18)) {
            Boxing_DrawSprite_80101F00((u32 *)(D_80135D50_hudOt + 0xD), 0x2D, 0x90, 0x1F);
        }

        D_80135D40_camRot.vx = 0x240;
        D_80135D40_camRot.vz = 0;
        D_80135D40_camRot.vy = ((D_80135D20_padHeld & (PAD_L1 | PAD_R1)) != 0) << 11;
        RotMatrix(&D_80135D40_camRot, &D_801360E0_camMatrix);
        D_801360E0_camMatrix.t[1] = 0x50;
        D_801360E0_camMatrix.t[0] = 0;
        D_801360E0_camMatrix.t[2] = 0x12C0;

        if (--cnt < 0) {
            seq += 5;
            cnt = seq[0];
            while (cnt == 0) {
                k = seq[1];
                if (k < 0) {
                    if (k != -1) {
                        mark = D_80135D00_frameCount | 0xFF00;
                    } else {
                        mark = 0;
                    }

                    seq += 2;
                } else {
                    seq = D_8012D0E8_adviceDemoScripts[sel] + k;
                }

                cnt = seq[0];
            }
        }

        e = D_80146380_boxers;

        for (i = 0; i < 4; i++) {
            c = seq[i + 1];
            d = c - e->stick[i];
            if (d >= 0) {
                d += 0x10;
            } else {
                d -= 0x10;
            }

            e->stick[i] += d / 4;
            if ((d ^ (c - e->stick[i])) < 0) {
                e->stick[i] = c;
            }
        }

        Boxing_UpdateBoxer_80108468(e);
        Boxing_DrawBoxer_80101620(e, 0, &D_801360E0_camMatrix, PTOI(s32, D_80135D90_curOt), 0, 0);

        for (i = 0; i < 4; i += 2) {
            m.t[0] = i * 36 - 36;
            m.t[1] = 0x90;
            m.t[2] = 0xE10;
            rot.vx = -0x180;
            rot.vy = 0;
            rot.vz = 0;
            RotMatrix(&rot, &m);
            Boxing_DrawModel_80104818((struct Mdl *)bufs[i + 1], &m, D_80135D90_curOt, 0x10);
            rot.vx = -0x180 - e->stick[i + 1] * 8;
            rot.vy = -e->stick[i] * 8;
            rot.vz = 0;
            RotMatrix(&rot, &m);
            Boxing_DrawModel_80104818((struct Mdl *)bufs[i], &m, D_80135D90_curOt, 0);
        }

        AddPrim(D_80135D50_hudOt + 4, &D_8016A3E8_drawEnvPrims[D_80135D98_bufIdx]);
        AddPrims(D_80135D50_hudOt + 4, D_80135D90_curOt, D_80135D90_curOt + 0x3FF);
        AddPrim(D_80135D50_hudOt + 4, &spr[D_80135D98_bufIdx]);
        i = sel;

        if (D_80135D8C_padPressed & PAD_LEFT) {
            if (--sel < 0) {
                sel = 3;
            }
        }

        if (D_80135D8C_padPressed & PAD_RIGHT) {
            if (++sel >= 4) {
                sel = 0;
            }
        }

        if (i != sel) {
            Boxing_PlaySE_80112038(1);
            cnt = 0;
            mark = 0;
            seq = D_8012D0E8_adviceDemoScripts[sel] - 5;
        }
    } while (!(D_80135D8C_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START)));

    DrawSync(0);
    VSync(0);
    Boxing_PlaySE_80112038(1);
}
