/* mdec.c: MDEC HLE — IDCT and YCbCr->RGB (T24).
 *
 * Implements DecDCTReset, DecDCTin, DecDCTout, DecDCToutCallback,
 * and DecDCTvlcBuild as the game's FMV player uses them.
 *
 * The game's FMV player (fmv_movie.c / fmv_vlc.c) does its own
 * VLC decode (FmvPlayer_DecodeVlc_80137720). It passes the result
 * to DecDCTin as 16-bit signed run-length coded DCT coefficients.
 *
 * DecDCTin format (PS1 MDEC command word 0x30010001 RGB24):
 *   First u32: (0x30010001 or similar) command word — we ignore it
 *   Then: RLE-coded 8x8 blocks in Cb, Cr, Y0, Y1, Y2, Y3 order
 *   per macroblock (16x16 pixels in 4:2:0).
 *
 * Each block: s16 DC value, then pairs of (run, level) packed as
 *   s16: upper 6 bits = zero run, lower 10 bits = signed level.
 *   End-of-block marker: 0xFE00.
 *
 * DecDCTout does IDCT and YCbCr->RGB24 conversion, writing 16-bit
 * words (PS1 pixel format: packed RGB555 or 24-bit packed). */

#include "mdec.h"
#include "native/psx_mem.h"
#include <string.h>

static inline void *mdec_fix_ptr(void *p) {
    if (!p) return NULL;
    uintptr_t a = (uintptr_t)p;
    uint32_t v = (uint32_t)a;
    if (a < 0x100000000ULL || (a >> 32) == 0xFFFFFFFFu) {
        uint32_t phys = v & 0x1FFFFFFFu;
        if (phys < PSX_RAM_SIZE)
            return psx_to_host((psx_addr_t)v);
        uintptr_t hi = (uintptr_t)psx_arena & ~(uintptr_t)0xFFFFFFFFu;
        uintptr_t candidate = hi | (uintptr_t)v;
        if (candidate >= (uintptr_t)psx_arena &&
            candidate <  (uintptr_t)psx_arena + PSX_ARENA_SIZE)
            return (void *)candidate;
        return NULL;
    }
    return p;
}

/* The PS1 quantization matrix (standard JPEG zigzag). */
static const uint8_t zigzag[64] = {
     0,  1,  5,  6, 14, 15, 27, 28,
     2,  4,  7, 13, 16, 26, 29, 42,
     3,  8, 12, 17, 25, 30, 41, 43,
     9, 11, 18, 24, 31, 40, 44, 53,
    10, 19, 23, 32, 39, 45, 52, 54,
    20, 22, 33, 38, 46, 51, 55, 60,
    21, 34, 37, 47, 50, 56, 59, 61,
    35, 36, 48, 49, 57, 58, 62, 63
};

/* Default PS1 quantization tables. */
static const uint8_t default_iq_y[64] = {
     2, 16, 19, 22, 26, 27, 29, 34,
    16, 16, 22, 24, 27, 29, 34, 37,
    19, 22, 26, 27, 29, 34, 34, 38,
    22, 22, 26, 27, 29, 34, 37, 40,
    22, 26, 27, 29, 32, 35, 40, 48,
    26, 27, 29, 32, 35, 40, 48, 58,
    26, 27, 29, 34, 38, 46, 56, 69,
    27, 29, 35, 38, 46, 56, 69, 83
};

static const uint8_t default_iq_uv[64] = {
     2, 16, 19, 22, 26, 27, 29, 34,
    16, 16, 22, 24, 27, 29, 34, 37,
    19, 22, 26, 27, 29, 34, 34, 38,
    22, 22, 26, 27, 29, 34, 37, 40,
    22, 26, 27, 29, 32, 35, 40, 48,
    26, 27, 29, 32, 35, 40, 48, 58,
    26, 27, 29, 34, 38, 46, 56, 69,
    27, 29, 35, 38, 46, 56, 69, 83
};

/* MDEC state. */
static void (*dct_out_callback)(void) = NULL;
static const uint16_t *dct_in_ptr = NULL;
static uint32_t dct_in_words = 0;
static uint16_t *dct_out_ptr = NULL;
static uint32_t dct_out_words = 0;
static int dct_out_depth = 0; /* 0=15bit, 3=24bit */

void mdec_init(void) {
    dct_out_callback = NULL;
    dct_in_ptr = NULL;
}

/* ---- IDCT ---- */

static void idct_row(int32_t *blk) {
    int32_t x0 = blk[0] << 11;
    int32_t x1 = blk[4] << 11;
    int32_t x2 = blk[6];
    int32_t x3 = blk[2];
    int32_t x4 = blk[1];
    int32_t x5 = blk[7];
    int32_t x6 = blk[5];
    int32_t x7 = blk[3];

    if (!(x1 | x2 | x3 | x4 | x5 | x6 | x7)) {
        int32_t v = x0 + 128;
        for (int i = 0; i < 8; i++) blk[i] = v;
        return;
    }

    int32_t x8 = 181 * (x4 + x5) + 128;
    x4 = (x8 + (181 - 50) * x4) >> 8;
    x5 = (x8 - (181 + 50) * x5) >> 8;
    x8 = 181 * (x6 + x7) + 128;
    x6 = (x8 - (181 - 50) * x6) >> 8;
    x7 = (x8 - (181 + 50) * x7) >> 8;

    x8 = x0 + x1;
    x0 -= x1;
    x1 = 181 * (x3 + x2) + 128;
    x2 = ((x1 - 256 * x2) >> 8);
    x3 = ((x1 + 256 * x3) >> 8);
    x1 = x4 + x6;
    x4 -= x6;
    x6 = x5 + x7;
    x5 -= x7;

    x7 = x8 + x3;
    x8 -= x3;
    x3 = x0 + x2;
    x0 -= x2;
    x2 = (181 * (x4 + x5) + 128) >> 8;
    x4 = (181 * (x4 - x5) + 128) >> 8;

    blk[0] = (x7 + x1) >> 8;
    blk[1] = (x3 + x2) >> 8;
    blk[2] = (x0 + x4) >> 8;
    blk[3] = (x8 + x6) >> 8;
    blk[4] = (x8 - x6) >> 8;
    blk[5] = (x0 - x4) >> 8;
    blk[6] = (x3 - x2) >> 8;
    blk[7] = (x7 - x1) >> 8;
}

static void idct_col(int32_t *blk) {
    int32_t x0 = (blk[0] << 8) + 8192;
    int32_t x1 = blk[32] << 8;
    int32_t x2 = blk[48];
    int32_t x3 = blk[16];
    int32_t x4 = blk[8];
    int32_t x5 = blk[56];
    int32_t x6 = blk[40];
    int32_t x7 = blk[24];

    if (!(x1 | x2 | x3 | x4 | x5 | x6 | x7)) {
        int32_t v = (x0 + 8192) >> 14;
        for (int i = 0; i < 8; i++) blk[i * 8] = v;
        return;
    }

    int32_t x8 = 181 * (x4 + x5) + 128;
    x4 = (x8 + (181 - 50) * x4) >> 8;
    x5 = (x8 - (181 + 50) * x5) >> 8;
    x8 = 181 * (x6 + x7) + 128;
    x6 = (x8 - (181 - 50) * x6) >> 8;
    x7 = (x8 - (181 + 50) * x7) >> 8;

    x8 = x0 + x1;
    x0 -= x1;
    x1 = 181 * (x3 + x2) + 128;
    x2 = ((x1 - 256 * x2) >> 8);
    x3 = ((x1 + 256 * x3) >> 8);
    x1 = x4 + x6;
    x4 -= x6;
    x6 = x5 + x7;
    x5 -= x7;

    x7 = x8 + x3;
    x8 -= x3;
    x3 = x0 + x2;
    x0 -= x2;
    x2 = (181 * (x4 + x5) + 128) >> 8;
    x4 = (181 * (x4 - x5) + 128) >> 8;

    blk[0]  = (x7 + x1) >> 14;
    blk[8]  = (x3 + x2) >> 14;
    blk[16] = (x0 + x4) >> 14;
    blk[24] = (x8 + x6) >> 14;
    blk[32] = (x8 - x6) >> 14;
    blk[40] = (x0 - x4) >> 14;
    blk[48] = (x3 - x2) >> 14;
    blk[56] = (x7 - x1) >> 14;
}

static void idct_block(int32_t *blk) {
    for (int i = 0; i < 8; i++) idct_row(blk + i * 8);
    for (int i = 0; i < 8; i++) idct_col(blk + i);
}

/* ---- RLE decode ---- */

static int clamp255(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return v;
}

/* Decode one RLE-coded 8x8 block from the input stream.
 * Returns the number of uint16_t words consumed. */
static int decode_rle_block(const uint16_t *src, int32_t *blk, const uint8_t *qt, int32_t *dc_pred) {
    memset(blk, 0, 64 * sizeof(int32_t));
    int pos = 0;

    /* First word: DC coefficient. */
    int16_t dc = (int16_t)src[pos++];
    *dc_pred += dc;
    blk[zigzag[0]] = (*dc_pred) * qt[0];

    /* Remaining: RLE pairs until end-of-block. */
    int k = 0;
    while (pos < 4096) {
        uint16_t w = src[pos++];
        if (w == 0xFE00) break; /* end of block */

        int run = (w >> 10) & 0x3F;
        int16_t level = (int16_t)(w << 6) >> 6; /* sign extend 10 bits */

        k += run + 1;
        if (k >= 64) break;

        blk[zigzag[k]] = level * qt[k];
    }

    return pos;
}

/* ---- Macroblock decode (4:2:0, 24-bit) ---- */

static void decode_macroblock_rgb24(const int32_t cr[64], const int32_t cb[64],
                                     const int32_t y0[64], const int32_t y1[64],
                                     const int32_t y2[64], const int32_t y3[64],
                                     uint16_t *out, int stride) {
    /* 16x16 pixel macroblock -> RGB24 packed as 16-bit words.
     * PS1 RGB24 format: 3 bytes per pixel, packed into 16-bit words.
     * For a 16-pixel row: 16*3 = 48 bytes = 24 words. */
    for (int my = 0; my < 16; my++) {
        for (int mx = 0; mx < 16; mx++) {
            /* Select Y block. */
            const int32_t *yblk;
            int bx, by;
            if (my < 8) {
                if (mx < 8) { yblk = y0; bx = mx; by = my; }
                else         { yblk = y1; bx = mx - 8; by = my; }
            } else {
                if (mx < 8) { yblk = y2; bx = mx; by = my - 8; }
                else         { yblk = y3; bx = mx - 8; by = my - 8; }
            }

            int32_t Y  = yblk[by * 8 + bx];
            int32_t Cb = cb[(my / 2) * 8 + (mx / 2)];
            int32_t Cr = cr[(my / 2) * 8 + (mx / 2)];

            int r = clamp255(Y + ((359 * Cr + 128) >> 8));
            int g = clamp255(Y - ((88 * Cb + 183 * Cr + 128) >> 8));
            int b = clamp255(Y + ((454 * Cb + 128) >> 8));

            /* Write RGB24 bytes into the 16-bit word array.
             * PS1 packs 3 bytes sequentially. */
            int pixel_idx = my * 16 + mx;
            int byte_ofs = pixel_idx * 3;
            uint8_t *dst = (uint8_t *)out + my * stride * 2 + mx * 3;
            /* Simplified: write to a contiguous buffer row by row. */
            int row_byte_ofs = mx * 3;
            uint8_t *row = (uint8_t *)(out + my * stride);
            row[row_byte_ofs]     = (uint8_t)r;
            row[row_byte_ofs + 1] = (uint8_t)g;
            row[row_byte_ofs + 2] = (uint8_t)b;
        }
    }
}

/* ---- Psy-Q API ---- */

void DecDCTReset_80136000(int mode) {
    (void)mode;
    dct_in_ptr = NULL;
    dct_in_words = 0;
    dct_out_ptr = NULL;
    dct_out_words = 0;
    dct_out_depth = 0;
}

void DecDCTvlcBuild_80136820(uint32_t *table) {
    (void)table;
    /* The game uses its own VLC decoder (FmvPlayer_DecodeVlc_80137720),
     * not the MDEC hardware VLC. This is a no-op. */
}

void DecDCTin_80136158(uint32_t *data, int mode) {
    /* mode: bit 0 = 15/24-bit output, bit 1 = signed, etc.
     * mode 3 = RGB24 output. */
    dct_in_ptr = (const uint16_t *)mdec_fix_ptr(data);
    dct_out_depth = mode;
}

void DecDCTout_801361D4(uint32_t *data, int size) {
    dct_out_ptr = (uint16_t *)mdec_fix_ptr(data);
    dct_out_words = (uint32_t)size;

    if (!dct_in_ptr || !dct_out_ptr || dct_out_words == 0) return;

    /* Decode the input stream: skip the first u32 (command word). */
    const uint16_t *src = dct_in_ptr + 2; /* skip 1 u32 = 2 u16 */

    /* Decode macroblocks until we've filled the output. */
    int32_t dc_cr = 0, dc_cb = 0, dc_y = 0;
    int32_t blk_cr[64], blk_cb[64], blk_y0[64], blk_y1[64], blk_y2[64], blk_y3[64];

    /* Output is a row of 16-pixel-tall macroblocks.
     * stride = number of 16-bit words per macroblock row in output.
     * For RGB24: each pixel is 3 bytes = 1.5 u16. 16 pixels = 24 u16. */
    int out_stride = 24; /* words per 16-pixel-wide macroblock row */
    uint16_t *out = dct_out_ptr;
    uint32_t out_remaining = dct_out_words;

    while (out_remaining > 0) {
        int n;

        /* Cr block. */
        n = decode_rle_block(src, blk_cr, default_iq_uv, &dc_cr);
        src += n;
        idct_block(blk_cr);

        /* Cb block. */
        n = decode_rle_block(src, blk_cb, default_iq_uv, &dc_cb);
        src += n;
        idct_block(blk_cb);

        /* Y0 block. */
        n = decode_rle_block(src, blk_y0, default_iq_y, &dc_y);
        src += n;
        idct_block(blk_y0);

        /* Y1 block. */
        n = decode_rle_block(src, blk_y1, default_iq_y, &dc_y);
        src += n;
        idct_block(blk_y1);

        /* Y2 block. */
        n = decode_rle_block(src, blk_y2, default_iq_y, &dc_y);
        src += n;
        idct_block(blk_y2);

        /* Y3 block. */
        n = decode_rle_block(src, blk_y3, default_iq_y, &dc_y);
        src += n;
        idct_block(blk_y3);

        /* Color convert and write to output. */
        decode_macroblock_rgb24(blk_cr, blk_cb, blk_y0, blk_y1, blk_y2, blk_y3,
                                out, out_stride);

        out += out_stride * 16;
        if (out_remaining >= (uint32_t)(out_stride * 16))
            out_remaining -= out_stride * 16;
        else
            out_remaining = 0;
    }

    /* Fire the completion callback. */
    if (dct_out_callback) {
        dct_out_callback();
    }
}

void DecDCToutCallback_80136290(void (*func)()) {
    dct_out_callback = func;
}
