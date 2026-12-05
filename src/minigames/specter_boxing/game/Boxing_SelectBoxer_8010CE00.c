// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_SetDrawArea
#define DECLARES_D_80135D28_primCursor
#define DECLARES_D_8014B7A0_boxerModelBufs
#include "ctx.h"
#include "libgpu.h"
#include "boxing.h"
#include "padbuttons.h"
#include "libetc.h"
#include "libc.h"
#include "libgte.h"

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawArea(DR_AREA *p, RECT *r)): the shipped
// code in this file needs it.
extern void SetDrawArea(u8 *, RECT *);

// Declared as `u8 *D_80135D28_primCursor` (mini2_sprt.h declares `SPRT *D_80135D28_primCursor`): the shipped code in
// this file needs it.
extern u8 *D_80135D28_primCursor;

// Declared as `s32 D_8014B7A0_boxerModelBufs[]` (boxing.h declares `u8 D_8014B7A0_boxerModelBufs[][0x7400]`): the
// shipped code in this file needs it.
extern s32 D_8014B7A0_boxerModelBufs[];

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern u8 D_8015DBA0_headModelBufs[][0x2A00];
s16 D_8012CF24_selectSlideOffsets[] = {
    0, 3, 19, 34, 48, 61, 73, 84, 94, 103, 111, 118, 124, 129, 133, 131, 128, 0,
};
s16 D_8012CF48_selectNameText[] = { -256, -32608, 174, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
s16 D_8012CF70_bestKoTimeText[] = { -254, -32608, 200, 82, 48, 45, 48, 48, -1, 0 };
u8 D_8012F110_player1Text[] = {
    0, 255, 16, 0, 40, 0, 80, 0, 108, 0, 97, 0, 121, 0, 101, 0, 114, 0, 95, 0, 49, 0, 255, 255,
};
u8 D_8012F128_player2Text[] = {
    0, 255, 16, 0, 40, 0, 80, 0, 108, 0, 97, 0, 121, 0, 101, 0, 114, 0, 95, 0, 50, 0, 255, 255,
};

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_80135D00_frameCount = 0;
s16 D_80135D1A_sceneTimer = 0;
u32 *D_80135D50_hudOt = 0;

s16 Boxing_SelectBoxer_8010CE00(s16 id, s16 player, u16 flags) {
    u8 *bufs[4];
    SVECTOR rot;
    RECT r;
    s16 sel;
    s16 base;
    s16 dir;
    s16 i;
    s32 j;
    s32 m;
    s32 pad;
    s16 d;
    s16 ofs;
    u8 *name;
    s32 c;
    s16 s;
    s16 lo;

    for (sel = 0; sel < D_80135D18_rosterCount; sel++) {
        if (D_80135E78_roster[sel] == id) {
            break;
        }
    }

    if (sel >= D_80135D18_rosterCount) {
        sel = 0;
    }

    base = 0;
    dir = 0;

    for (i = 0; i < 4; i++) {
        bufs[i] = D_8015DBA0_headModelBufs[i];
        // m is never read; the assignment orders the i - 1 add; needed for the byte match
        d = D_80135E78_roster[(sel + D_80135D18_rosterCount + (m = i - 1)) % D_80135D18_rosterCount];
        Boxing_Decompress_801116E0((u8 *)(D_8014B7A0_boxerModelBufs + D_8014B7A0_boxerModelBufs[d] / 4), bufs[(base + i) & 3]);
    }

    Boxing_ClearOTs_80117EC4();
    D_80135D98_bufIdx = 0;
    D_80135D50_hudOt = D_801473D0_hudOts[0];
    D_80135D1A_sceneTimer = 0;
    D_80135D00_frameCount = 0;
    Boxing_ClearScreen_801119F4();
    SetDispMask(1);
    D_80135D20_padHeld = -1;
    D_80135D38_pad2Held = -1;
    D_80135D34_pad1Held = -1;
    DrawSync(0);
    VSync(0);

    do {
        Boxing_BeginFrame_801135E8(1);
        ClearOTag(D_80135D90_curOt, 0x400);

        if (D_80135DC2_bgmIndex != 1 || D_80135DCC_bgmVolume == 0) {
            if (D_80135DC2_bgmIndex < 0 || D_80135DCC_bgmVolume == 0) {
                Boxing_PlayBgm_8011187C(1);
            } else {
                Boxing_FadeOutBgm_801121B4(0x32);
            }
        }

        Boxing_DrawSprite_80101F00((u32 *)(D_80135D50_hudOt + 0xD), 8, 0xC, 0x17);
        pad = 0;
        Boxing_DrawBackdrop_8010CCCC();
        D_80135D00_frameCount++;
        D_80135D1A_sceneTimer++;

        if (flags & 1) {
            pad = D_80135DA4_pad1Pressed;
        }

        if (flags & 2) {
            pad |= D_80135DA8_pad2Pressed;
        }

        if (dir != 0) {
            if (dir >= 0) {
                if (++dir >= 0x10) {
                    sel = (sel + D_80135D18_rosterCount - 1) % D_80135D18_rosterCount;
                    base--;
                    dir = 0;
                }
            } else {
                if (--dir < -0xF) {
                    sel = (sel + D_80135D18_rosterCount + 1) % D_80135D18_rosterCount;
                    base++;
                    dir = 0;
                }
            }
        }

        if (dir == 0 || abs(dir) >= 4) {
            if (pad & PAD_LEFT) {
                d = 1;
            } else {
                d = 0;
            }

            if (pad & PAD_RIGHT) {
                d = -1;
            }

            if (d != 0) {
                if (dir != 0) {
                    if (dir >= 0) {
                        sel = (sel + D_80135D18_rosterCount - 1) % D_80135D18_rosterCount;
                        base--;
                    } else {
                        sel = (sel + D_80135D18_rosterCount + 1) % D_80135D18_rosterCount;
                        base++;
                    }
                }

                dir = d;
                if (dir != 0) {
                    Boxing_PlaySE_80112038(1);
                }
            }
        }

        rot.vy = 0x180;
        rot.vx = 0;
        rot.vz = 0;
        D_801360E0_camMatrix.t[1] = 0x4E;
        D_801360E0_camMatrix.t[2] = 0xAF0;
        D_801360E0_camMatrix.t[0] = 0;

        if (dir >= 0) {
            d = D_8012CF24_selectSlideOffsets[dir];
        } else {
            d = -D_8012CF24_selectSlideOffsets[-dir];
        }

        ofs = d;
        D_801360E0_camMatrix.t[0] = ofs - 0x80;
        rot.vy = 0x180 - D_801360E0_camMatrix.t[0] * 16;
        RotMatrix(&rot, &D_801360E0_camMatrix);
        Boxing_DrawModel_80104818((struct Mdl *)bufs[base & 3], &D_801360E0_camMatrix, D_80135D90_curOt, 0);
        D_801360E0_camMatrix.t[0] = ofs;
        rot.vy = 0x180 - ofs * 16;
        RotMatrix(&rot, &D_801360E0_camMatrix);
        Boxing_DrawModel_80104818((struct Mdl *)bufs[(base + 1) & 3], &D_801360E0_camMatrix, D_80135D90_curOt, 0);
        D_801360E0_camMatrix.t[0] = ofs + 0x80;
        rot.vy = 0x180 - D_801360E0_camMatrix.t[0] * 16;
        RotMatrix(&rot, &D_801360E0_camMatrix);
        Boxing_DrawModel_80104818((struct Mdl *)bufs[(base + 2) & 3], &D_801360E0_camMatrix, D_80135D90_curOt, 0);

        if (abs(dir) >= 4) {
            if (dir >= 0) {
                D_801360E0_camMatrix.t[0] = ofs - 0x100;
            } else {
                D_801360E0_camMatrix.t[0] = ofs + 0x100;
            }

            rot.vy = 0x180 - D_801360E0_camMatrix.t[0] * 16;
            RotMatrix(&rot, &D_801360E0_camMatrix);
            Boxing_DrawModel_80104818((struct Mdl *)bufs[(base + 3) & 3], &D_801360E0_camMatrix, D_80135D90_curOt, 0);
        } else if (abs(dir) == 2) {
            if (dir >= 0) {
                d = D_80135E78_roster[(sel + D_80135D18_rosterCount - 2) % D_80135D18_rosterCount];
            } else {
                d = D_80135E78_roster[(sel + D_80135D18_rosterCount + 2) % D_80135D18_rosterCount];
            }

            j = d;
            Boxing_Decompress_801116E0((u8 *)(D_8014B7A0_boxerModelBufs + D_8014B7A0_boxerModelBufs[j] / 4), bufs[(base + 3) & 3]);
        }

        d = sel;

        if (dir != 0) {
            if (dir >= 0) {
                d = (sel + D_80135D18_rosterCount - 1) % D_80135D18_rosterCount;
            } else {
                d = (sel + D_80135D18_rosterCount + 1) % D_80135D18_rosterCount;
            }
        }

        name = D_8012F044_boxerNames[D_80135E78_roster[d]];

        for (i = 0; i < 0xF; i++) {
            D_8012CF48_selectNameText[i + 3] = c = name[i];
            if (c == 0) {
                break;
            }
        }

        D_8012CF48_selectNameText[i + 3] = -1;

        if (flags & 8) {
            Boxing_PrintText_80104BA4(player ? D_8012F128_player2Text : D_8012F110_player1Text);
        }

        Boxing_PrintText_80104BA4(D_8012CF48_selectNameText);
        Boxing_GetTextRect_80104CB4((u16 *)D_8012CF48_selectNameText, &r);
        Boxing_DrawFrame_80114F98(&r, D_80135D50_hudOt + 0xD, 0xF);

        if (D_80135D00_frameCount & 8) {
            Boxing_DrawArrows_80115334(&r, PTOI(s32, (D_80135D50_hudOt + 0xD)), 3);
        }

        if ((D_80135D34_pad1Held & (PAD_L1 | PAD_R1)) && (flags & 4)) {
            s = D_80135E50_bestKoTimes[sel];
            if (s < 0x300) {
                D_8012CF70_bestKoTimeText[4] = (s >> 8) + 0x31;
                lo = (u8)D_80135E50_bestKoTimes[sel];
                D_8012CF70_bestKoTimeText[6] = lo / 10 + 0x30;
                D_8012CF70_bestKoTimeText[7] = lo % 10 + 0x30;
                Boxing_PrintText_80104BA4(D_8012CF70_bestKoTimeText);
            }
        }

        AddPrims(D_80135D50_hudOt + 4, D_80135D90_curOt, D_80135D90_curOt + 0x3FF);
        r = D_8016A4D0_drawEnvs[D_80135D98_bufIdx].clip;
        r.x = 0x20;
        r.w = 0x100;
        SetDrawArea(D_80135D28_primCursor, &r);
        AddPrim(D_80135D50_hudOt + 4, D_80135D28_primCursor);
        D_80135D28_primCursor += sizeof(DR_AREA);
        AddPrim(D_80135D50_hudOt + 5, &D_8016A3E8_drawEnvPrims[D_80135D98_bufIdx]);
    } while (!(pad & (PAD_CIRCLE | PAD_CROSS | PAD_START)));

    DrawSync(0);
    VSync(0);

    if (dir != 0) {
        if (dir >= 0) {
            sel = (sel + D_80135D18_rosterCount - 1) % D_80135D18_rosterCount;
        } else {
            sel = (sel + D_80135D18_rosterCount + 1) % D_80135D18_rosterCount;
        }
    }

    Boxing_PlaySE_80112038(0);
    return D_80135E78_roster[sel];
}
