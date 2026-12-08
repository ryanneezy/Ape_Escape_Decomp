// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_ApplyMatrixLV
#define DECLARES_D_80135D48_models
#define DECLARES_D_80135D90_curOt
#define DECLARES_D_80135D94_curOt2
#define DECLARES_D_80135D28_primCursor
#include "ctx.h"
#include "boxer.h"
#include "gte_extra.h"
#include "boxing.h"
#include "libgte.h"

// Declared as returning void and taking v0 as SVECTOR * (Sony's declaration in libgte.h: VECTOR *ApplyMatrixLV(MATRIX
// *m, VECTOR *v0, VECTOR *v1)): the shipped code in this file needs it.
extern void ApplyMatrixLV(MATRIX *, SVECTOR *, VECTOR *);

// Declared as `u8 *D_80135D48_models` (boxing.h declares `s32 *D_80135D48_models`): the shipped code in this file needs
// it.
extern u8 *D_80135D48_models;

// Declared as `s32 D_80135D90_curOt` (boxing.h declares `u32 *D_80135D90_curOt`): the shipped code in this file needs
// it.
extern s32 D_80135D90_curOt;

// Declared as `s32 D_80135D94_curOt2` (boxing.h declares `u32 *D_80135D94_curOt2`): the shipped code in this file needs
// it.
extern s32 D_80135D94_curOt2;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
// One TILE per draw buffer (indexed by D_80135D98_bufIdx).
u8 D_8012C46C_clearTiles[2][16] = {
    { 0, 0, 0, 3, 0, 0, 0, 96, 0, 0, 0, 0, 64, 1, 0, 1 }, { 0, 0, 0, 3, 0, 0, 0, 96, 0, 0, 0, 0, 64, 1, 0, 1 },
};
extern s32 D_8012C514_downSpriteLists[];
// "Rotate stick!"
u16 D_8012F174_rotateStickText[] = { 0xFF00, 0x80A0, 168, 82, 111, 116, 97, 116, 101, 32, 115, 116, 105, 99, 107, 33,
    0xFFFF };
u8 D_8012C8B4_countDigitGlyphs[] = {
    246, 237, 35, 0, 19, 41, 242, 237, 53, 0, 32, 41, 241, 237, 84, 0, 34, 41, 241, 237, 0, 40, 34, 41, 241, 237,
    33, 40, 33, 42, 241, 237, 65, 40, 33, 42, 242, 238, 97, 40, 31, 41, 241, 237, 0, 81, 34, 41, 242, 237, 33, 81,
    33, 41, 234, 237, 65, 81, 49, 41,
};

// Data other files use too (declared in their headers), defined in the file that owns it.
// The text font's glyphs, one per character code from 0x20 (Boxing_DrawText_80102150 reads g[c - 0x20]): {x, y offset
// from the pen (signed), u, v in the font, w, h}. The table's length is the layout's: it runs to the next object,
// D_8012C8B4_countDigitGlyphs, 154 records exactly.
u8 D_8012C518_fontGlyphs[154][6] = {
    { 0, 0, 0, 0, 12, 1 }, { 1, 0, 228, 112, 8, 16 }, { 0, 0, 160, 177, 10, 7 }, { 0, 0, 0, 0, 15, 15 },
    { 0, 0, 0, 0, 15, 15 }, { 0, 0, 192, 176, 17, 16 }, { 255, 0, 224, 176, 16, 16 }, { 1, 0, 176, 177, 9, 7 },
    { 1, 0, 200, 143, 8, 18 }, { 1, 0, 208, 144, 9, 17 }, { 0, 0, 0, 0, 15, 15 }, { 0, 0, 0, 0, 15, 15 },
    { 1, 10, 208, 170, 9, 6 }, { 0, 6, 176, 134, 14, 5 }, { 1, 9, 192, 169, 9, 6 }, { 0, 0, 0, 0, 15, 15 },
    { 0, 2, 160, 97, 16, 14 }, { 3, 2, 180, 97, 11, 14 }, { 255, 2, 192, 97, 15, 14 }, { 255, 2, 208, 97, 15, 14 },
    { 0, 2, 224, 97, 15, 14 }, { 0, 2, 240, 97, 15, 14 }, { 0, 1, 160, 113, 15, 15 }, { 0, 2, 176, 113, 15, 14 },
    { 0, 1, 192, 113, 15, 15 }, { 0, 2, 208, 113, 15, 14 }, { 0, 0, 0, 0, 15, 15 }, { 0, 0, 0, 0, 15, 15 },
    { 0, 0, 0, 0, 15, 15 }, { 0, 0, 0, 0, 15, 15 }, { 0, 0, 0, 0, 15, 15 }, { 0, 0, 0, 0, 15, 15 },
    { 0, 0, 0, 0, 15, 15 }, { 0, 2, 160, 18, 16, 14 }, { 255, 2, 176, 18, 16, 14 }, { 255, 2, 192, 18, 15, 14 },
    { 255, 2, 208, 18, 16, 14 }, { 255, 2, 224, 18, 16, 14 }, { 0, 2, 240, 18, 16, 14 }, { 0, 2, 160, 34, 15, 14 },
    { 255, 2, 176, 34, 15, 14 }, { 255, 2, 192, 34, 14, 14 }, { 0, 2, 208, 34, 15, 14 }, { 255, 2, 224, 34, 14, 14 },
    { 0, 2, 240, 34, 15, 14 }, { 255, 2, 160, 50, 15, 14 }, { 255, 2, 176, 50, 15, 14 }, { 255, 2, 192, 50, 15, 14 },
    { 255, 2, 208, 50, 15, 14 }, { 0, 1, 224, 50, 15, 15 }, { 255, 2, 240, 50, 15, 14 }, { 255, 2, 160, 66, 15, 14 },
    { 0, 2, 176, 66, 15, 14 }, { 0, 2, 192, 66, 15, 14 }, { 0, 2, 208, 66, 16, 14 }, { 0, 2, 224, 66, 16, 14 },
    { 0, 2, 240, 66, 15, 14 }, { 0, 2, 160, 82, 15, 14 }, { 0, 2, 176, 82, 15, 14 }, { 2, 0, 232, 144, 8, 17 },
    { 0, 5, 224, 197, 16, 6 }, { 0, 0, 240, 144, 10, 17 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 },
    { 0, 0, 0, 0, 4, 1 }, { 0, 5, 0, 18, 13, 11 }, { 0, 3, 14, 16, 12, 13 }, { 255, 5, 26, 18, 12, 11 },
    { 255, 3, 38, 16, 13, 13 }, { 0, 5, 52, 18, 12, 11 }, { 255, 3, 64, 16, 13, 13 }, { 0, 4, 78, 18, 12, 14 },
    { 255, 3, 0, 33, 13, 13 }, { 1, 3, 14, 33, 8, 13 }, { 1, 3, 22, 33, 10, 15 }, { 0, 3, 32, 33, 12, 13 },
    { 0, 3, 44, 33, 7, 13 }, { 255, 5, 50, 35, 15, 11 }, { 0, 5, 66, 35, 12, 11 }, { 0, 5, 0, 49, 13, 11 },
    { 0, 5, 14, 49, 12, 13 }, { 255, 5, 26, 49, 13, 13 }, { 0, 5, 40, 49, 10, 11 }, { 0, 5, 50, 49, 10, 11 },
    { 255, 3, 60, 47, 13, 13 }, { 0, 5, 74, 49, 13, 11 }, { 0, 5, 0, 63, 13, 11 }, { 0, 5, 14, 63, 14, 11 },
    { 255, 5, 28, 63, 13, 11 }, { 0, 5, 42, 63, 13, 13 }, { 0, 5, 56, 63, 13, 11 }, { 0, 0, 0, 0, 8, 1 },
    { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 },
    { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 },
    { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 },
    { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 },
    { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 },
    { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 78, 108, 15, 16 }, { 0, 0, 0, 0, 8, 1 },
    { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 },
    { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 0, 0, 0, 8, 1 }, { 0, 1, 16, 90, 13, 15 },
    { 255, 1, 0, 90, 14, 15 }, { 0, 5, 0, 18, 13, 11 }, { 0, 5, 0, 18, 13, 11 }, { 255, 2, 76, 90, 14, 14 },
    { 0, 5, 0, 18, 13, 11 }, { 255, 1, 46, 90, 13, 15 }, { 0, 1, 32, 90, 12, 15 }, { 0, 1, 62, 90, 12, 15 },
    { 0, 5, 52, 18, 12, 11 }, { 1, 3, 14, 33, 8, 13 }, { 0, 1, 2, 128, 9, 15 }, { 0, 1, 14, 128, 9, 15 },
    { 1, 3, 14, 33, 8, 13 }, { 0, 5, 0, 49, 13, 11 }, { 255, 1, 0, 109, 14, 15 }, { 0, 1, 16, 109, 13, 15 },
    { 0, 5, 0, 49, 13, 11 }, { 0, 2, 28, 129, 13, 14 }, { 255, 1, 46, 109, 14, 15 }, { 0, 1, 32, 109, 13, 15 },
    { 0, 5, 74, 49, 13, 11 }, { 0, 1, 62, 109, 13, 15 }, { 0, 0, 0, 0, 8, 1 },
};
MATRIX D_801360E0_camMatrix;
MATRIX D_80147450_camMatrix2;

// gte_rtps_zst (include/gte_extra.h): rtps, then the previous vertex's SZ3 (+ bias) stored as a u16 if it is in
// 0..0xFFB, else 0 (the large case loads 0x0FFC0000, low half 0) -- same block as MINI2 Boxing_DrawModel_80104818

typedef struct {
    u16 vertCount;                      // vertex count: the rtps loop runs this many times
    u16 unk2;
    s32 unk4;
    s32 vertOfs;                        // byte offset of the SVECTOR vertex array from the model start
} Mdl;

typedef struct {
    u8 tag0, tag1, tag2, len;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    u16 uv0, clut;
    s16 x1, y1;
    u16 uv1, tpage;
    s16 x2, y2;
    u16 uv2, pad2;
    s16 x3, y3;
    u16 uv3, pad3;
} FT4;

typedef struct {
    u8 x, y;
    u16 uv;
    u8 w, h;
} Icon;

typedef struct {
    MATRIX m;
    MATRIX p;
} Work;

// Declared as `FT4 *D_80135D28_primCursor` (mini2_sprt.h declares `SPRT *D_80135D28_primCursor`): the shipped code in
// this file needs it.
extern FT4 *D_80135D28_primCursor;

// model i of the scene's model file: its offset table gives each model's byte offset
#define MDL(i) ((Mdl *)(D_80135D48_models + ((s32 *)D_80135D48_models)[i]))

static inline void draw0(Mdl *m, void *mat, s32 ot) {
    s32 buf[0x200];
    SVECTOR *v;
    s32 *out;
    s16 *z;
    s16 n;

    SetGeomScreen(0x800);
    SetGeomOffset(0xA0, 0x80);
    SetRotMatrix(mat);
    SetTransMatrix(mat);
    out = buf - 1;
    z = (s16 *)0x1F7FFFFE;
    v = (SVECTOR *)((u8 *)m + m->vertOfs);
    n = m->vertCount;
    gte_ldv0(v);

    while (n != 0) {
        gte_rtps_b();
        v++;
        out++;
        z++;
        n--;
        gte_ldv0(v);
        gte_stsxy(out);
        *z = 0;
    }

    #ifdef APE_NATIVE
    Boxing_DrawModelPrims_80100CC0((u8 *)m, (u8 *)buf, (u8 *)(uintptr_t)psx_scratchpad, (u32 *)ot);
    #else
    Boxing_DrawModelPrims_80100CC0((u8 *)m, (u8 *)buf, (u8 *)0x1F800000, (u32 *)ot);
    #endif
}

static inline void drawz(Mdl *m, void *mat, s32 ot, s32 depthBias) {
    s32 buf[0x200];
    SVECTOR *v;
    s32 *out;
    s16 *z;
    s16 n;
    s32 bias;

    SetGeomScreen(0x800);
    SetGeomOffset(0xA0, 0x80);
    SetRotMatrix(mat);
    SetTransMatrix(mat);
    out = buf - 1;
    z = (s16 *)0x1F7FFFFE;
    bias = depthBias; bias -= 0x800;
    v = (SVECTOR *)((u8 *)m + m->vertOfs);
    n = m->vertCount;
    gte_ldv0(v);
    gte_rtps();
    v++;

    while (n != 0) {
        out++;
        z++;
        n--;
        gte_ldv0(v);
        gte_stsxy(out);
        gte_rtps_zst(z, bias);
        v++;
    }

    #ifdef APE_NATIVE
    Boxing_DrawModelPrims_80100CC0((u8 *)m, (u8 *)buf, (u8 *)(uintptr_t)psx_scratchpad, (u32 *)(ot + 0xFFC));
    #else
    Boxing_DrawModelPrims_80100CC0((u8 *)m, (u8 *)buf, (u8 *)0x1F800000, (u32 *)(ot + 0xFFC));
    #endif
}

void Boxing_DrawScene_801027E0(s32 notPaused, s16 mode) {
    Mdl *body;
    s16 j;
    s16 k;
    s16 a;
    u16 uv;
    u16 uv2;
    s16 x, y, w, h;

    switch (D_80135D08_gameFlags & (BOXING_GAME_TRAINING | BOXING_GAME_VS_MODE)) {
    default:
        body = MDL(2);
        break;
    case BOXING_GAME_VS_MODE:
        body = MDL(3);
        break;
    case BOXING_GAME_TRAINING:
    case (BOXING_GAME_TRAINING | BOXING_GAME_VS_MODE):
        body = MDL(7);
        break;
    }

    switch (mode) {
    default:
        if (D_80135D08_gameFlags & BOXING_GAME_DOWN_COUNT) {
            Boxing_DrawBoxer_80101620(&D_80146380_boxers[0], 0, &D_801360E0_camMatrix, D_80135D90_curOt, 0, 0);
            Boxing_DrawBoxer_80101620(&D_80146380_boxers[1], 0, &D_801360E0_camMatrix, D_80135D90_curOt, 0, 0);
            draw0(body, &D_801360E0_camMatrix, D_80135D90_curOt);

            if ((D_80135D08_gameFlags & (BOXING_GAME_BOXER0_DOWN | BOXING_GAME_BOXER1_DOWN | BOXING_GAME_VS_MODE)) != (BOXING_GAME_BOXER0_DOWN | BOXING_GAME_BOXER1_DOWN | BOXING_GAME_VS_MODE)) {
                drawz(MDL(6), &D_801360E0_camMatrix, D_80135D90_curOt, -0x20);
            }

            Boxing_DrawBoxer_80101620(&D_80146380_boxers[0], 1, &D_80147450_camMatrix2, D_80135D94_curOt2, 1, 0);
            Boxing_DrawBoxer_80101620(&D_80146380_boxers[1], 1, &D_80147450_camMatrix2, D_80135D94_curOt2, 1, 0);
            draw0(MDL(4), &D_80147450_camMatrix2, D_80135D94_curOt2);
        } else {
            Boxing_DrawBoxer_80101620(&D_80146380_boxers[0], 0, &D_801360E0_camMatrix, D_80135D90_curOt, 0, 0);
            Boxing_DrawBoxer_80101620(&D_80146380_boxers[1], 0, &D_801360E0_camMatrix, D_80135D90_curOt, 0, 0);
            draw0(body, &D_801360E0_camMatrix, D_80135D90_curOt);

            if (D_80135D08_gameFlags & BOXING_GAME_SPLIT_VIEW) {
                Boxing_DrawBoxer_80101620(&D_80146380_boxers[0], 1, &D_80147450_camMatrix2, D_80135D94_curOt2, 1, 0);
                Boxing_DrawBoxer_80101620(&D_80146380_boxers[1], 1, &D_80147450_camMatrix2, D_80135D94_curOt2, 1, 0);
                draw0(MDL(4), &D_80147450_camMatrix2, D_80135D94_curOt2);
                break;
            }
        }

        AddPrim(D_80135D50_hudOt, D_8012C46C_clearTiles[D_80135D98_bufIdx]);
        break;
    case 1:
        Boxing_DrawBoxer_80101620(&D_80146380_boxers[0], 0, &D_801360E0_camMatrix, D_80135D90_curOt, 0, 1);
        drawz(MDL(0), &D_801360E0_camMatrix, D_80135D90_curOt, 0xE0);
        Boxing_DrawBoxer_80101620(&D_80146380_boxers[1], 1, &D_80147450_camMatrix2, D_80135D94_curOt2, 1, 1);
        drawz(MDL(1), &D_80147450_camMatrix2, D_80135D94_curOt2, 0xE0);
        break;
    case 3:
        Boxing_DrawBoxer_80101620(&D_80146380_boxers[0], 0, &D_801360E0_camMatrix, D_80135D90_curOt, 0, 1);
        drawz(MDL(8), &D_801360E0_camMatrix, D_80135D90_curOt, 0xE0);
        Boxing_DrawBoxer_80101620(&D_80146380_boxers[1], 1, &D_80147450_camMatrix2, D_80135D94_curOt2, 1, 1);
        drawz(MDL(9), &D_80147450_camMatrix2, D_80135D94_curOt2, 0xE0);
        break;
    case 2:
        Boxing_DrawBoxer_80101620(&D_80146380_boxers[0], 0, &D_801360E0_camMatrix, D_80135D90_curOt, 0, 1);
        Boxing_DrawBoxer_80101620(&D_80146380_boxers[1], 0, &D_801360E0_camMatrix, D_80135D90_curOt, 0, 1);
        drawz(body, &D_801360E0_camMatrix, D_80135D90_curOt, 0xE0);
        drawz(MDL(5), &D_801360E0_camMatrix, D_80135D90_curOt, -0x40);
        return;
    case 4:
        Boxing_DrawBoxer_80101620(&D_80146380_boxers[0], 0, &D_801360E0_camMatrix, D_80135D90_curOt, 0, 1);
        {
            MATRIX m;
            MATRIX p;
            s16 i;

            p = D_80146380_boxers[0].bones[1];

            for (i = 0; i < 9; i++) {
                (&p.m[0][0])[i] -= (&D_80146380_boxers[0].bones[0].m[0][0])[i] >> 1;
            }

            MatrixNormal(&p, &p);
            m = D_801360E0_camMatrix;
            MulMatrix(&m, &p);
            // casts on the t arrays: without them cc1 2.8.1 crashes on the incompatible-pointer warning; needed to build
            ApplyMatrixLV(&D_801360E0_camMatrix, (SVECTOR *)p.t, (VECTOR *)m.t);
            m.t[0] += D_801360E0_camMatrix.t[0];
            m.t[1] += D_801360E0_camMatrix.t[1];
            m.t[2] += D_801360E0_camMatrix.t[2];
            drawz(MDL(10), &m, D_80135D90_curOt, -8);
        }

        Boxing_DrawConfetti_80104434(&D_801360E0_camMatrix, (u32 *)(D_80135D90_curOt + 0xFFC));
        drawz(body, &D_801360E0_camMatrix, D_80135D90_curOt, 0xE0);
        drawz(MDL(5), &D_801360E0_camMatrix, D_80135D90_curOt, -0x40);
        return;
    }

    if (D_80135D08_gameFlags & BOXING_GAME_DOWN_COUNT) {
        if (D_80135D08_gameFlags & 0x800) {
            if ((D_80146380_boxers[0].flags | D_80146380_boxers[1].flags) & BOXER_FLAG_KO_STILL) {
                Boxing_DrawSprite_80101F00((u32 *)(D_80135D50_hudOt + 0xD), -0x7F60, 0x70, 0xE);
            }
        } else if ((D_80135D08_gameFlags & 0xD20) == BOXING_GAME_DOWN_COUNT && D_80135D2C_downTimer > 0) {
            Boxing_DrawSpriteList_80101D1C((s16 *)D_8012C514_downSpriteLists[0]);

            if ((((s16)D_80135D08_gameFlags << 8) & D_80135D0A_playerFlags & 0xC000) && (D_80135D00_frameCount & 0x18)) {
                Boxing_DrawText_80102150(D_8012F174_rotateStickText, PTOI(s32, (D_80135D50_hudOt + 0xE)), (struct Glyph *)D_8012C518_fontGlyphs, 0, D_80135D30_textClut, D_80135D1C_textTpage);
            }
        }

        if ((D_80135D08_gameFlags & 0x520) == BOXING_GAME_DOWN_COUNT) {
            a = D_80135D2E_downCount;
            if (a != 0) {
                j = (a >> 8) * 6;
                k = 0x32 - (a & 0xFF);
                w = (s8)D_8012C8B4_countDigitGlyphs[j + 4];
                h = (s8)D_8012C8B4_countDigitGlyphs[j + 5];
                x = (s8)D_8012C8B4_countDigitGlyphs[j];
                y = (s8)D_8012C8B4_countDigitGlyphs[j + 1];
                uv = D_80135EA0_textures[13].uv0 + *(u16 *)&D_8012C8B4_countDigitGlyphs[j + 2];
                D_80135D28_primCursor->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
                D_80135D28_primCursor->len = 9;
                D_80135D28_primCursor->uv0 = uv;
                D_80135D28_primCursor->uv1 = uv + w - 1;
                uv2 = uv + ((h - 1) << 8);
                D_80135D28_primCursor->uv2 = uv2;
                // volatile: pins the uv3 store ahead of the x0/x2 stores; needed for the byte match
                *(volatile u16 *)&D_80135D28_primCursor->uv3 = w + uv2 - 1;
                D_80135D28_primCursor->x0 = D_80135D28_primCursor->x2 = ((x * k) >> 4) + 0xA0;
                D_80135D28_primCursor->x1 = D_80135D28_primCursor->x3 = (((x + w) * k) >> 4) + 0xA0;
                D_80135D28_primCursor->y0 = D_80135D28_primCursor->y1 = ((y * k) >> 4) + 0x80;
                D_80135D28_primCursor->y2 = D_80135D28_primCursor->y3 = (((y + h) * k) >> 4) + 0x80;
                D_80135D28_primCursor->clut = D_80135EA0_textures[13].clut;
                D_80135D28_primCursor->tpage = D_80135EA0_textures[13].tpage;
                AddPrim(D_80135D50_hudOt + 0xD, D_80135D28_primCursor);
                D_80135D28_primCursor++;
            }
        }
    }
}
