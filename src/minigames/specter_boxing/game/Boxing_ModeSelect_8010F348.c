// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_SetDrawArea
#define DECLARES_D_80135D28_primCursor
#define DECLARES_D_80135E2C_padState
#include "ctx.h"
#include "libgpu.h"
#include "pad.h"
#include "boxing.h"
#include "libetc.h"
#include "libgte.h"
#include "libc.h"

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawArea(DR_AREA *p, RECT *r)): the shipped
// code in this file needs it.
extern void SetDrawArea(u8 *, RECT *);

// Declared as `u8 *D_80135D28_primCursor` (mini2_sprt.h declares `SPRT *D_80135D28_primCursor`): the shipped code in
// this file needs it.
extern u8 *D_80135D28_primCursor;

// Declared as `s16 D_80135E2C_padState[4] __attribute__((section(".data")))` (boxing.h declares `s16
// D_80135E2C_padState[2]`): the shipped code in this file needs it.
extern s16 D_80135E2C_padState[4] __attribute__((section(".data")));

typedef struct {
    s16 unk0;
    s16 var1;                           // first variable slot (reserved by FF51): ModeSelect writes "1"/"2" (((cur - 3) & 1) + 0x31), but this record has no FF41 code, so it is not drawn
} Txt;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern u8 *D_80135C4C_strAdviceReturn[2];
s16 D_8012CFFC_carouselSpin[] = { 0, -3, -5, -1, 4, 10, 17, 25, 34, 44, 55, 67, 80, 94, 109, 125, 128, 0 };
// "No analog controller": the whole record, to its 0xFFFF end.
Txt D_8012F440_noAnalogText[] = {
    { -175, 0 }, { -253, -32640 }, { 80, 78 }, { 111, 32 }, { 97, 110 }, { 97, 108 }, { 111, 103 }, { -253, -32576 },
    { 100, 99 }, { 111, 110 }, { 116, 114 }, { 111, 108 }, { 108, 101 }, { 114, -1 },
};
// "CHAMPIONSHIP"
u16 D_8012F27C_championshipText[] = { 0xFF00, 0x80A0, 164, 67, 72, 65, 77, 80, 73, 79, 78, 83, 72, 73, 80, 0xFFFF };
// "VS MODE"
u16 D_8012F29C_vsModeText[] = { 0xFF00, 0x80A0, 164, 86, 83, 32, 77, 79, 68, 69, 0xFFFF };
// "TRAINING"
u16 D_8012F2B4_trainingText[] = { 0xFF00, 0x80A0, 164, 84, 82, 65, 73, 78, 73, 78, 71, 0xFFFF };
u8 *D_8012D020_modeNames[] = {
    (u8 *)D_8012F27C_championshipText, (u8 *)D_8012F29C_vsModeText, (u8 *)D_8012F2B4_trainingText,
};
extern s16 D_8012D02C_modeActions[];

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_80135DD4_modeSelectCursor = 0;

// "ADVICE"
u16 D_8012F2CC_modeAdviceText[] = { 0xFF00, 0x80A0, 186, 65, 68, 86, 73, 67, 69, 0xFFFF };
// "RETURN"
u16 D_8012F2E0_modeReturnText[] = { 0xFF00, 0x80A0, 208, 82, 69, 84, 85, 82, 78, 0xFFFF };
u8 *D_80135C4C_strAdviceReturn[2] = { (u8 *)D_8012F2CC_modeAdviceText, (u8 *)D_8012F2E0_modeReturnText };

s16 Boxing_ModeSelect_8010F348(s16 initial) {
    u8 *bufs[6];
    SVECTOR rot;
    VECTOR sc;
    MATRIX m;
    RECT r;
    RECT b1;
    RECT b2;
    s16 i;
    u8 *dst;
    u8 *base;
    u8 *src;
    s32 len;
    s16 cur;
    s16 zoom;
    s16 spin;
    s16 sel;
    s16 ret;
    s16 ang;
    s16 k;
    s16 t;
    s32 v;
    s32 z;
    u8 *txt;

    cur = initial;
    dst = D_80159FA0_boxerModelCopies;

    for (i = 0; i < 3; i++) {
        base = (u8 *)D_80135D48_models;
        src = base + ((s32 *)base)[i + 11];
        bufs[i] = src;
        bufs[i + 3] = dst;
        len = base + ((s32 *)base)[i + 12] - src;
        memcpy(dst, src, len);
        dst += len;
    }

    Boxing_ClearOTs_80117EC4();
    spin = 0;
    zoom = (cur == 0) << 3;
    sel = D_80135DD4_modeSelectCursor;
    D_80135D50_hudOt = D_801473D0_hudOts[0];
    D_80135D98_bufIdx = 0;
    D_80135D1A_sceneTimer = 0;
    D_80135D00_frameCount = 0;
    D_80135D08_gameFlags = BOXING_PHASE_MENU;
    SetDispMask(1);
    D_80135D20_padHeld = -1;
    DrawSync(0);
    VSync(0);

    do {
        do {
            if (D_80135DC2_bgmIndex != 1 || D_80135DCC_bgmVolume == 0) {
                if (D_80135DC2_bgmIndex < 0 || D_80135DCC_bgmVolume == 0) {
                    Boxing_PlayBgm_8011187C(1);
                } else {
                    Boxing_FadeOutBgm_801121B4(0x32);
                }
            }

            Boxing_BeginFrame_801135E8(1);
            ClearOTag(D_80135D90_curOt, 0x400);
            ang = -0x100;
            D_80135D00_frameCount++;
            Boxing_DrawSprite_80101F00(D_80135D50_hudOt, 8, 0xC, 0x18);
            Boxing_DrawBackdrop_8010CCCC();
            rot.vx = 0x28;
            rot.vz = 0;

            if (spin >= 0) {
                ang += D_8012CFFC_carouselSpin[spin];
            } else {
                ang -= D_8012CFFC_carouselSpin[-spin];
            }

            for (i = -1; i < 4; i++) {
                k = (sel + i + 5) % 6;
                rot.vy = -ang * 2;
                RotMatrix(&rot, &m);
                t = (abs(ang) - 8) >> 2;
                m.t[0] = ang * 2;
                z = m.m[2][2];
                m.t[1] = 0x38;
                z = 0x1770 - ((z * 7) >> 7);
                m.t[2] = z;
                if (t > 0x20) {
                    t = 0x20;
                }

                if (t < 0) {
                    t = 0;
                }

                v = (0x20 - t) * zoom;
                sc.vx = sc.vy = sc.vz = (v << 2) + 0xC00;
                ScaleMatrix(&m, &sc);
                ang += 0x80;
                Boxing_DrawModel_80104818((struct Mdl *)bufs[k], &m, D_80135D90_curOt, -0x7D0);
            }

            AddPrims(D_80135D50_hudOt + 4, D_80135D90_curOt, D_80135D90_curOt + 0x3FF);
            r = D_8016A4D0_drawEnvs[D_80135D98_bufIdx].clip;
            r.x = 0x20;
            r.w = 0x100;
            SetDrawArea(D_80135D28_primCursor, &r);
            AddPrim(D_80135D50_hudOt + 4, D_80135D28_primCursor);
            D_80135D28_primCursor += sizeof(DR_AREA);
            AddPrim(D_80135D50_hudOt + 5, &D_8016A3E8_drawEnvPrims[D_80135D98_bufIdx]);

            if (cur >= 3) {
                D_8012F440_noAnalogText[0].var1 = ((cur - 3) & 1) + 0x31;
                Boxing_PrintText_80104BA4(D_8012F440_noAnalogText);
                Boxing_GetTextRect_80104CB4((u16 *)D_8012F440_noAnalogText, &b1);
                Boxing_DrawWindow_80118290(&b1);
            }

            for (i = 0; i < 3; i++) {
                if (i != 0) {
                    txt = D_80135C4C_strAdviceReturn[i - 1];
                } else {
                    txt = D_8012D020_modeNames[sel];
                }

                Boxing_PrintText_80104BA4(txt);

                if (i == cur) {
                    Boxing_GetTextRect_80104CB4((u16 *)txt, &b2);
                    Boxing_DrawFrame_80114F98(&b2, D_80135D50_hudOt + 0xD, 0xF);

                    if (i == 0 && (D_80135D00_frameCount & 8)) {
                        Boxing_DrawArrows_80115334(&b2, PTOI(s32, (D_80135D50_hudOt + 0xD)), 3);
                    }
                }
            }

            if (spin != 0) {
                if (spin >= 0) {
                    spin--;
                } else {
                    spin++;
                }
            }

            if (cur < 3) {
                if ((D_80135D8C_padPressed & PAD_UP) && cur > 0) {
                    cur--;
                    Boxing_PlaySE_80112038(1);
                }

                if ((D_80135D8C_padPressed & PAD_DOWN) && cur < 2) {
                    cur++;
                    Boxing_PlaySE_80112038(1);
                }
            }

            if (cur == 0) {
                if (zoom < 8) {
                    zoom++;
                }

                if (D_80135D8C_padPressed & PAD_LEFT) {
                    sel--;
                    spin = -0x10;

                    if (sel < 0) {
                        sel = 2;
                    }

                    Boxing_PlaySE_80112038(1);
                }

                if (D_80135D8C_padPressed & PAD_RIGHT) {
                    sel++;
                    spin = 0x10;

                    if (sel >= 3) {
                        sel = 0;
                    }

                    Boxing_PlaySE_80112038(1);
                }
            } else if (zoom != 0) {
                zoom--;
            }
        } while (!(D_80135D8C_padPressed & (PAD_CIRCLE | PAD_CROSS | PAD_START)));

        D_80135D0C_menuPadPort = !(D_80135DA4_pad1Pressed & (PAD_CIRCLE | PAD_CROSS | PAD_START));

        if (cur != 0) {
            ret = D_8012D02C_modeActions[cur - 1];
        } else {
            ret = sel;
        }

        cur = 0;

        if ((u16)ret < 3) {
            if (ret == 1) {
            for (k = 1; k >= 0; k--) {
                t = *(s16 *)&D_8016A3A0_padBufs[k].status & ~0xF00;
                if (D_80135E2C_padState[k] != 2 || t != 0x7000) {
                    cur = k + 3;
                    ret = -2;
                }
            }
            }
        }

        if (ret >= 0) {
            Boxing_PlaySE_80112038(0);
        } else {
            Boxing_PlaySE_80112038(1);
        }
    } while (ret < -1);

    DrawSync(0);
    VSync(0);
    D_80135DD4_modeSelectCursor = sel;
    return ret;
}
