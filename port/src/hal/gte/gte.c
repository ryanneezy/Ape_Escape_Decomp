/*
 * gte.c: Bit-exact software GTE (PS1 Geometry Transformation Engine).
 *
 * Reference: Nocash PSX specs, PCSX-Redux gte.cc, Avocado gte.cpp,
 * Mednafen psx/gte.cpp.  Every intermediate is computed in int64_t
 * so that the 44-bit MAC accumulators and their overflow flags
 * are bit-exact with the hardware.
 */
#include "gte.h"
#include "pgxp.h"
#include "widescreen.h"
#include "interp_state.h"
#include "native/port_settings.h"
#include <string.h>

GteState gte;

/* ---- helpers: sign-extend, clamp, flag-set ---- */

static inline int64_t i64(int32_t v) { return (int64_t)v; }

static inline int32_t clamp_s16(int64_t v) {
    if (v < -32768) return -32768;
    if (v >  32767) return  32767;
    return (int32_t)v;
}

static inline int32_t sx16(int32_t v) { return (int16_t)v; }
static inline int32_t sx32(uint32_t v) { return (int32_t)v; }

/* ---- flag helpers ---- */

static int32_t flag;

#define FLAG_RESET() (flag = 0)
#define FLAG_SET(bit) (flag |= (bit))

/* MAC overflow check: sets the OF/UF bits for MAC1/2/3.
 * PS1 checks against 44-bit signed range: [-2^43, 2^43-1]. */
static int64_t check_mac_overflow(int n, int64_t val) {
    int64_t lo = -(int64_t)1 << 43;
    int64_t hi =  ((int64_t)1 << 43) - 1;
    if (val > hi) {
        switch (n) {
        case 1: FLAG_SET(GTE_FLAG_MAC1_OF); break;
        case 2: FLAG_SET(GTE_FLAG_MAC2_OF); break;
        case 3: FLAG_SET(GTE_FLAG_MAC3_OF); break;
        }
    }
    if (val < lo) {
        switch (n) {
        case 1: FLAG_SET(GTE_FLAG_MAC1_UF); break;
        case 2: FLAG_SET(GTE_FLAG_MAC2_UF); break;
        case 3: FLAG_SET(GTE_FLAG_MAC3_UF); break;
        }
    }
    return val;
}

/* MAC0 overflow (32-bit signed result). */
static int64_t check_mac0_overflow(int64_t val) {
    if (val > (int64_t)0x7FFFFFFF)  FLAG_SET(GTE_FLAG_MAC0_OF);
    if (val < -(int64_t)0x80000000) FLAG_SET(GTE_FLAG_MAC0_UF);
    return val;
}

/* IR saturation: clamp to [lm ? 0 : -0x8000, 0x7FFF]. */
static int32_t clamp_ir(int n, int64_t val, int lm) {
    int32_t lo = lm ? 0 : -0x8000;
    int32_t hi = 0x7FFF;
    if (val < lo) {
        val = lo;
        switch (n) {
        case 1: FLAG_SET(GTE_FLAG_IR1_SAT); break;
        case 2: FLAG_SET(GTE_FLAG_IR2_SAT); break;
        case 3: FLAG_SET(GTE_FLAG_IR3_SAT); break;
        }
    }
    if (val > hi) {
        val = hi;
        switch (n) {
        case 1: FLAG_SET(GTE_FLAG_IR1_SAT); break;
        case 2: FLAG_SET(GTE_FLAG_IR2_SAT); break;
        case 3: FLAG_SET(GTE_FLAG_IR3_SAT); break;
        }
    }
    return (int32_t)val;
}

/* IR0 saturation: [0, 0x1000]. */
static int32_t clamp_ir0(int64_t val) {
    if (val < 0)      { FLAG_SET(GTE_FLAG_IR0_SAT); return 0; }
    if (val > 0x1000) { FLAG_SET(GTE_FLAG_IR0_SAT); return 0x1000; }
    return (int32_t)val;
}

/* SX/SY saturation: [-0x400, 0x3FF]. */
static int32_t clamp_sx(int64_t val) {
    if (val < -0x400) { FLAG_SET(GTE_FLAG_SX2_SAT); return -0x400; }
    if (val >  0x3FF) { FLAG_SET(GTE_FLAG_SX2_SAT); return  0x3FF; }
    return (int32_t)val;
}
static int32_t clamp_sy(int64_t val) {
    if (val < -0x400) { FLAG_SET(GTE_FLAG_SY2_SAT); return -0x400; }
    if (val >  0x3FF) { FLAG_SET(GTE_FLAG_SY2_SAT); return  0x3FF; }
    return (int32_t)val;
}

/* SZ3/OTZ saturation: [0, 0xFFFF]. */
static int32_t clamp_sz3(int64_t val) {
    if (val < 0)      { FLAG_SET(GTE_FLAG_SZ3_OTZ); return 0; }
    if (val > 0xFFFF) { FLAG_SET(GTE_FLAG_SZ3_OTZ); return 0xFFFF; }
    return (int32_t)val;
}

/* RGB saturation: [0, 0xFF]. */
static int32_t clamp_rgb(int n, int64_t val) {
    if (val < 0)    { val = 0;    goto sat; }
    if (val > 0xFF) { val = 0xFF; goto sat; }
    return (int32_t)val;
sat:
    switch (n) {
    case 1: FLAG_SET(GTE_FLAG_R_SAT); break;
    case 2: FLAG_SET(GTE_FLAG_G_SAT); break;
    case 3: FLAG_SET(GTE_FLAG_B_SAT); break;
    }
    return (int32_t)val;
}

/* Update FLAG bit 31 (error summary): bits 30..23 and 18..13 ORed into bit 31. */
static void flag_update_error(void) {
    if (flag & 0x7F87E000)
        flag |= (int32_t)GTE_FLAG_ERROR;
}

/* ---- Register accessors ---- */

/* Data register reads have special behavior for some registers. */
static inline int16_t VX(int n) { return (int16_t)(gte.d[n*2] & 0xFFFF); }
static inline int16_t VY(int n) { return (int16_t)(gte.d[n*2] >> 16); }
static inline int16_t VZ(int n) { return (int16_t)(gte.d[n*2+1] & 0xFFFF); }

/* Control register s16 pair reads. */
static inline int16_t C_LO(int r) { return (int16_t)(gte.c[r] & 0xFFFF); }
static inline int16_t C_HI(int r) { return (int16_t)(gte.c[r] >> 16); }

/* Rotation matrix elements: 3x3, stored as s16 pairs in cop2c[0..4]. */
static inline int16_t RT(int r, int c) {
    static const int idx[3][3] = {
        {0, 0, 1}, /* r11, r12, r13 */
        {1, 2, 2}, /* r21, r22, r23 */
        {3, 3, 4}, /* r31, r32, r33 */
    };
    static const int hi[3][3] = {
        {0, 1, 0}, /* lo, hi, lo */
        {1, 0, 1},
        {0, 1, 0},
    };
    uint32_t v = gte.c[idx[r][c]];
    return hi[r][c] ? (int16_t)(v >> 16) : (int16_t)(v & 0xFFFF);
}

/* Light matrix: cop2c[8..12]. */
static inline int16_t LM(int r, int c) {
    static const int idx[3][3] = {
        {8, 8, 9}, {9, 10, 10}, {11, 11, 12},
    };
    static const int h[3][3] = {
        {0, 1, 0}, {1, 0, 1}, {0, 1, 0},
    };
    uint32_t v = gte.c[idx[r][c]];
    return h[r][c] ? (int16_t)(v >> 16) : (int16_t)(v & 0xFFFF);
}

/* Color matrix: cop2c[16..20]. */
static inline int16_t CM(int r, int c) {
    static const int idx[3][3] = {
        {16, 16, 17}, {17, 18, 18}, {19, 19, 20},
    };
    static const int h[3][3] = {
        {0, 1, 0}, {1, 0, 1}, {0, 1, 0},
    };
    uint32_t v = gte.c[idx[r][c]];
    return h[r][c] ? (int16_t)(v >> 16) : (int16_t)(v & 0xFFFF);
}

#define TRX (gte.c[GTE_TRX])
#define TRY (gte.c[GTE_TRY])
#define TRZ (gte.c[GTE_TRZ])
#define OFX (gte.c[GTE_OFX])
#define OFY (gte.c[GTE_OFY])
#define H   ((uint16_t)gte.c[GTE_H])
#define DQA ((int16_t)gte.c[GTE_DQA])
#define DQB (gte.c[GTE_DQB])
#define ZSF3 ((int16_t)gte.c[GTE_ZSF3])
#define ZSF4 ((int16_t)gte.c[GTE_ZSF4])
#define RBK (gte.c[GTE_RBK])
#define GBK (gte.c[GTE_GBK])
#define BBK (gte.c[GTE_BBK])
#define RFC (gte.c[GTE_RFC])
#define GFC (gte.c[GTE_GFC])
#define BFC (gte.c[GTE_BFC])

#define IR0 (gte.d[GTE_IR0])
#define IR1 (gte.d[GTE_IR1])
#define IR2 (gte.d[GTE_IR2])
#define IR3 (gte.d[GTE_IR3])
#define MAC0 (gte.d[GTE_MAC0])
#define MAC1 (gte.d[GTE_MAC1])
#define MAC2 (gte.d[GTE_MAC2])
#define MAC3 (gte.d[GTE_MAC3])
#define SXY0 (gte.d[GTE_SXY0])
#define SXY1 (gte.d[GTE_SXY1])
#define SXY2 (gte.d[GTE_SXY2])
#define SXYP (gte.d[GTE_SXYP])
#define SZ0 (gte.d[GTE_SZ0])
#define SZ1 (gte.d[GTE_SZ1])
#define SZ2 (gte.d[GTE_SZ2])
#define SZ3 (gte.d[GTE_SZ3])
#define RGB0 (gte.d[GTE_RGB0])
#define RGB1 (gte.d[GTE_RGB1])
#define RGB2 (gte.d[GTE_RGB2])
#define RGBC (gte.d[GTE_RGBC])

/* ---- UNR division table (bit-exact with PS1 hardware) ---- */
static const uint8_t unr_table[257] = {
    0xFF, 0xFD, 0xFB, 0xF9, 0xF7, 0xF5, 0xF3, 0xF1,
    0xEF, 0xEE, 0xEC, 0xEA, 0xE8, 0xE6, 0xE4, 0xE3,
    0xE1, 0xDF, 0xDD, 0xDC, 0xDA, 0xD8, 0xD6, 0xD5,
    0xD3, 0xD1, 0xD0, 0xCE, 0xCD, 0xCB, 0xC9, 0xC8,
    0xC6, 0xC5, 0xC3, 0xC1, 0xC0, 0xBE, 0xBD, 0xBB,
    0xBA, 0xB8, 0xB7, 0xB5, 0xB4, 0xB2, 0xB1, 0xB0,
    0xAE, 0xAD, 0xAB, 0xAA, 0xA9, 0xA7, 0xA6, 0xA4,
    0xA3, 0xA2, 0xA0, 0x9F, 0x9E, 0x9D, 0x9B, 0x9A,
    0x99, 0x97, 0x96, 0x95, 0x94, 0x92, 0x91, 0x90,
    0x8F, 0x8D, 0x8C, 0x8B, 0x8A, 0x89, 0x87, 0x86,
    0x85, 0x84, 0x83, 0x82, 0x81, 0x7F, 0x7E, 0x7D,
    0x7C, 0x7B, 0x7A, 0x79, 0x78, 0x77, 0x75, 0x74,
    0x73, 0x72, 0x71, 0x70, 0x6F, 0x6E, 0x6D, 0x6C,
    0x6B, 0x6A, 0x69, 0x68, 0x67, 0x66, 0x65, 0x64,
    0x63, 0x62, 0x61, 0x60, 0x5F, 0x5E, 0x5D, 0x5D,
    0x5C, 0x5B, 0x5A, 0x59, 0x58, 0x57, 0x56, 0x55,
    0x54, 0x54, 0x53, 0x52, 0x51, 0x50, 0x4F, 0x4E,
    0x4E, 0x4D, 0x4C, 0x4B, 0x4A, 0x49, 0x49, 0x48,
    0x47, 0x46, 0x45, 0x45, 0x44, 0x43, 0x42, 0x42,
    0x41, 0x40, 0x3F, 0x3F, 0x3E, 0x3D, 0x3C, 0x3C,
    0x3B, 0x3A, 0x39, 0x39, 0x38, 0x37, 0x37, 0x36,
    0x35, 0x35, 0x34, 0x33, 0x33, 0x32, 0x31, 0x31,
    0x30, 0x2F, 0x2F, 0x2E, 0x2D, 0x2D, 0x2C, 0x2C,
    0x2B, 0x2A, 0x2A, 0x29, 0x28, 0x28, 0x27, 0x27,
    0x26, 0x25, 0x25, 0x24, 0x24, 0x23, 0x23, 0x22,
    0x21, 0x21, 0x20, 0x20, 0x1F, 0x1F, 0x1E, 0x1E,
    0x1D, 0x1D, 0x1C, 0x1C, 0x1B, 0x1B, 0x1A, 0x1A,
    0x19, 0x19, 0x18, 0x18, 0x17, 0x17, 0x16, 0x16,
    0x15, 0x15, 0x14, 0x14, 0x13, 0x13, 0x12, 0x12,
    0x11, 0x11, 0x10, 0x10, 0x0F, 0x0F, 0x0E, 0x0E,
    0x0D, 0x0D, 0x0C, 0x0C, 0x0C, 0x0B, 0x0B, 0x0A,
    0x0A, 0x09, 0x09, 0x09, 0x08, 0x08, 0x07, 0x07,
    0x07,
};

/* Bit-exact UNR divide: H * 0x20000 / SZ3, saturated. */
static uint32_t gte_divide(uint16_t h_val, uint16_t sz3) {
    if (sz3 <= h_val / 2) {
        FLAG_SET(GTE_FLAG_DIV_OVF);
        return 0x1FFFF;
    }
    int lz = __builtin_clz((uint32_t)sz3) - 16;
    uint32_t d = (uint32_t)sz3 << lz;
    uint32_t u = unr_table[((d & 0x7FFF) + 0x40) >> 7] + 0x101;
    d = (0x2000080 - (d * u)) >> 8;
    d = (0x0000080 + (d * u)) >> 8;
    uint32_t n = (((uint32_t)h_val << lz) * d + 0x8000) >> 16;
    if (n > 0x1FFFF) {
        FLAG_SET(GTE_FLAG_DIV_OVF);
        return 0x1FFFF;
    }
    return n;
}

/* ---- MAC/IR set helpers ---- */

/* Set MAC[n] from a 44-bit value, checking overflow. sf shifts right by 12. */
static int64_t set_mac(int n, int64_t val) {
    check_mac_overflow(n, val);
    if (n == 0)
        gte.d[GTE_MAC0] = (int32_t)val;
    else
        gte.d[GTE_MAC0 + n] = (int32_t)(val >> 0);
    return val;
}

static int64_t set_mac_sf(int n, int64_t val, int sf) {
    check_mac_overflow(n, val);
    int64_t shifted = sf ? (val >> 12) : val;
    gte.d[GTE_MAC0 + n] = (int32_t)shifted;
    return shifted;
}

static void set_ir(int n, int64_t val, int lm) {
    gte.d[GTE_IR0 + n] = clamp_ir(n, val, lm);
}

static void set_ir0(int64_t val) {
    gte.d[GTE_IR0] = clamp_ir0(val);
}

/* PGXP per-register float data (SXY0/1/2 FIFO). */
static struct { float x, y, w; int valid; } pgxp_sxy[3];

static void push_pgxp_sxy(float fx, float fy, float fw) {
    pgxp_sxy[0] = pgxp_sxy[1];
    pgxp_sxy[1] = pgxp_sxy[2];
    pgxp_sxy[2].x = fx;
    pgxp_sxy[2].y = fy;
    pgxp_sxy[2].w = fw;
    pgxp_sxy[2].valid = 1;
}

/* Push SXY FIFO. */
static void push_sxy(int32_t sx, int32_t sy) {
    SXY0 = SXY1;
    SXY1 = SXY2;
    SXY2 = (uint32_t)(uint16_t)(int16_t)sx | ((uint32_t)(uint16_t)(int16_t)sy << 16);
}

/* Push SZ FIFO. */
static void push_sz(int32_t val) {
    SZ0 = SZ1;
    SZ1 = SZ2;
    SZ2 = SZ3;
    SZ3 = val;
}

/* Push RGB FIFO. */
static void push_rgb(int32_t r, int32_t g, int32_t b, int32_t cd) {
    RGB0 = RGB1;
    RGB1 = RGB2;
    RGB2 = (uint32_t)(uint8_t)r | ((uint32_t)(uint8_t)g << 8)
         | ((uint32_t)(uint8_t)b << 16) | ((uint32_t)(uint8_t)cd << 24);
}

/* ---- GTE command internals ---- */

/* Transform vector V by rotation matrix + translation, produce MAC1-3.
 * Returns the values before sf shift for further chaining. */
static void rtp_transform(int v, int sf) {
    int64_t mac1 = i64(TRX) * 0x1000 + i64(RT(0,0)) * VX(v) + i64(RT(0,1)) * VY(v) + i64(RT(0,2)) * VZ(v);
    int64_t mac2 = i64(TRY) * 0x1000 + i64(RT(1,0)) * VX(v) + i64(RT(1,1)) * VY(v) + i64(RT(1,2)) * VZ(v);
    int64_t mac3 = i64(TRZ) * 0x1000 + i64(RT(2,0)) * VX(v) + i64(RT(2,1)) * VY(v) + i64(RT(2,2)) * VZ(v);
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
}

/* Project: given MAC1-3 already set, do the perspective divide and push SXY/SZ. */
static void rtp_project(int sf, int lm) {
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);

    int64_t mac3_full = i64(MAC3);
    push_sz(clamp_sz3(sf ? mac3_full : (mac3_full >> 12)));
    /* Note: for RTPS/RTPT, IR3 is set with lm=0 always (the Nocash spec). */
    set_ir(3, MAC3, 0);

    uint32_t div = gte_divide(H, (uint16_t)SZ3);

    int64_t sx = i64(OFX) + (int64_t)IR1 * div;
    int64_t sy = i64(OFY) + (int64_t)IR2 * div;

    /* Widescreen: scale X displacement from screen center (T80). */
    if (!ae_vanilla_mode() && ws_is_widescreen()) {
        float h_scale = ws_get_h_scale();
        int64_t ofx = i64(OFX);
        int64_t dx = sx - ofx;
        sx = ofx + (int64_t)(dx * h_scale);
    }

    push_sxy(clamp_sx(sx >> 16), clamp_sy(sy >> 16));

    int64_t mac0 = i64(DQB) + i64(DQA) * (int64_t)div;
    check_mac0_overflow(mac0);
    MAC0 = (int32_t)mac0;
    set_ir0(mac0 >> 12);

    /* PGXP: always record float-precision projection in the per-register FIFO. */
    {
        float sz3f = (float)(uint16_t)SZ3;
        float fw = (sz3f > 0.0f) ? 1.0f / sz3f : 0.0f;
        float fdiv = (sz3f > 0.0f) ? ((float)H / sz3f) : 0.0f;
        float fx = (float)OFX / 65536.0f + (float)(int16_t)IR1 * fdiv;
        float fy = (float)OFY / 65536.0f + (float)(int16_t)IR2 * fdiv;
        if (!ae_vanilla_mode() && ws_is_widescreen()) {
            float ofx_f = (float)OFX / 65536.0f;
            fx = ofx_f + (fx - ofx_f) * ws_get_h_scale();
        }
        push_pgxp_sxy(fx, fy, fw);
    }
}

/* Extract the current GTE rotation matrix and translation for interpolation. */
static void gte_extract_rot_trans(int16_t rot[3][3], int32_t trans[3]) {
    int32_t r0 = gte.c[GTE_R11R12];
    int32_t r1 = gte.c[GTE_R13R21];
    int32_t r2 = gte.c[GTE_R22R23];
    int32_t r3 = gte.c[GTE_R31R32];
    int32_t r4 = gte.c[GTE_R33];
    rot[0][0] = (int16_t)(r0 & 0xFFFF);
    rot[0][1] = (int16_t)(r0 >> 16);
    rot[0][2] = (int16_t)(r1 & 0xFFFF);
    rot[1][0] = (int16_t)(r1 >> 16);
    rot[1][1] = (int16_t)(r2 & 0xFFFF);
    rot[1][2] = (int16_t)(r2 >> 16);
    rot[2][0] = (int16_t)(r3 & 0xFFFF);
    rot[2][1] = (int16_t)(r3 >> 16);
    rot[2][2] = (int16_t)(r4 & 0xFFFF);
    trans[0] = gte.c[GTE_TRX];
    trans[1] = gte.c[GTE_TRY];
    trans[2] = gte.c[GTE_TRZ];
}

/* Record a draw identity after projection for object interpolation (T60b). */
static inline void gte_record_draw(uint32_t call_site) {
    int16_t rot[3][3];
    int32_t trans[3];
    gte_extract_rot_trans(rot, trans);
    uint32_t vert_addr = (uint32_t)gte.d[GTE_VXY0];
    interp_state_add_draw(rot, trans, vert_addr, call_site);
}

/* ---- RTPS (0x01): Perspective transform single ---- */
void gte_cmd_rtps(int sf, int lm) {
    FLAG_RESET();
    rtp_transform(0, sf);
    rtp_project(sf, lm);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
    gte_record_draw((uint32_t)(uintptr_t)__builtin_return_address(0));
}

/* ---- RTPT (0x30): Perspective transform triple ---- */
void gte_cmd_rtpt(int sf, int lm) {
    FLAG_RESET();
    for (int i = 0; i < 3; i++) {
        rtp_transform(i, sf);
        if (i < 2) {
            set_ir(1, MAC1, lm);
            set_ir(2, MAC2, lm);
            int64_t mac3_full = i64(MAC3);
            push_sz(clamp_sz3(sf ? mac3_full : (mac3_full >> 12)));
            set_ir(3, MAC3, 0);

            uint32_t div = gte_divide(H, (uint16_t)SZ3);
            int64_t sx = i64(OFX) + (int64_t)IR1 * div;
            int64_t sy = i64(OFY) + (int64_t)IR2 * div;
            if (!ae_vanilla_mode() && ws_is_widescreen()) {
                float h_scale = ws_get_h_scale();
                int64_t ofx = i64(OFX);
                int64_t dx = sx - ofx;
                sx = ofx + (int64_t)(dx * h_scale);
            }
            push_sxy(clamp_sx(sx >> 16), clamp_sy(sy >> 16));
            {
                float sz3f = (float)(uint16_t)SZ3;
                float fw = (sz3f > 0.0f) ? 1.0f / sz3f : 0.0f;
                float fdiv = (sz3f > 0.0f) ? ((float)H / sz3f) : 0.0f;
                float fx = (float)OFX / 65536.0f + (float)(int16_t)IR1 * fdiv;
                float fy = (float)OFY / 65536.0f + (float)(int16_t)IR2 * fdiv;
                if (!ae_vanilla_mode() && ws_is_widescreen()) {
                    float ofx_f = (float)OFX / 65536.0f;
                    fx = ofx_f + (fx - ofx_f) * ws_get_h_scale();
                }
                push_pgxp_sxy(fx, fy, fw);
            }
        }
    }
    rtp_project(sf, lm);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
    gte_record_draw((uint32_t)(uintptr_t)__builtin_return_address(0));
}

/* ---- NCLIP (0x06): Normal clipping ---- */
void gte_cmd_nclip(void) {
    FLAG_RESET();
    int64_t sx0 = (int16_t)(SXY0 & 0xFFFF);
    int64_t sy0 = (int16_t)(SXY0 >> 16);
    int64_t sx1 = (int16_t)(SXY1 & 0xFFFF);
    int64_t sy1 = (int16_t)(SXY1 >> 16);
    int64_t sx2 = (int16_t)(SXY2 & 0xFFFF);
    int64_t sy2 = (int16_t)(SXY2 >> 16);
    int64_t mac0 = sx0 * (sy1 - sy2) + sx1 * (sy2 - sy0) + sx2 * (sy0 - sy1);
    check_mac0_overflow(mac0);
    MAC0 = (int32_t)mac0;
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- AVSZ3 (0x2D): Average of three Z values ---- */
void gte_cmd_avsz3(void) {
    FLAG_RESET();
    int64_t mac0 = i64(ZSF3) * ((int64_t)(uint16_t)SZ1 + (uint16_t)SZ2 + (uint16_t)SZ3);
    check_mac0_overflow(mac0);
    MAC0 = (int32_t)mac0;
    gte.d[GTE_OTZ] = clamp_sz3(mac0 >> 12);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- AVSZ4 (0x2E): Average of four Z values ---- */
void gte_cmd_avsz4(void) {
    FLAG_RESET();
    int64_t mac0 = i64(ZSF4) * ((int64_t)(uint16_t)SZ0 + (uint16_t)SZ1 + (uint16_t)SZ2 + (uint16_t)SZ3);
    check_mac0_overflow(mac0);
    MAC0 = (int32_t)mac0;
    gte.d[GTE_OTZ] = clamp_sz3(mac0 >> 12);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- MVMVA helper: select matrix, vector, translation vector ---- */
static void get_mx_row(int mx, int row, int16_t out[3]) {
    switch (mx) {
    case 0: out[0] = RT(row,0); out[1] = RT(row,1); out[2] = RT(row,2); break;
    case 1: out[0] = LM(row,0); out[1] = LM(row,1); out[2] = LM(row,2); break;
    case 2: out[0] = CM(row,0); out[1] = CM(row,1); out[2] = CM(row,2); break;
    default: /* bugged matrix (-RT) */
        out[0] = -((int16_t)(gte.c[0] & 0xFFFF));
        out[1] = (int16_t)(gte.c[0] & 0xFFFF);
        out[2] = (int16_t)(gte.c[0] >> 16);
        break;
    }
}

static void get_vec(int v, int16_t out[3]) {
    switch (v) {
    case 0: out[0] = VX(0); out[1] = VY(0); out[2] = VZ(0); break;
    case 1: out[0] = VX(1); out[1] = VY(1); out[2] = VZ(1); break;
    case 2: out[0] = VX(2); out[1] = VY(2); out[2] = VZ(2); break;
    default: out[0] = (int16_t)IR1; out[1] = (int16_t)IR2; out[2] = (int16_t)IR3; break;
    }
}

static void get_cv(int cv, int32_t out[3]) {
    switch (cv) {
    case 0: out[0] = TRX; out[1] = TRY; out[2] = TRZ; break;
    case 1: out[0] = RBK; out[1] = GBK; out[2] = BBK; break;
    case 2: out[0] = RFC; out[1] = GFC; out[2] = BFC; break;
    default: out[0] = out[1] = out[2] = 0; break;
    }
}

/* ---- MVMVA (0x12) ---- */
void gte_cmd_mvmva(int sf, int mx, int v, int cv, int lm) {
    FLAG_RESET();
    int16_t vec[3];
    int32_t tr[3];
    get_vec(v, vec);
    get_cv(cv, tr);

    for (int i = 0; i < 3; i++) {
        int16_t mrow[3];
        get_mx_row(mx, i, mrow);
        int64_t mac = i64(tr[i]) * 0x1000 + i64(mrow[0]) * vec[0] + i64(mrow[1]) * vec[1] + i64(mrow[2]) * vec[2];
        /* cv=2 (far color) uses bugged addition: adds tr<<12 as two 16-bit halves. */
        if (cv == 2) {
            int64_t mac_bug = (int64_t)(int32_t)((uint32_t)tr[i] << 12);
            mac = mac_bug + i64(mrow[0]) * vec[0] + i64(mrow[1]) * vec[1] + i64(mrow[2]) * vec[2];
        }
        set_mac_sf(i + 1, mac, sf);
    }
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- Lighting helpers ---- */

/* NCS core: Normal Color Single.
 * Input vector V[n], produce lit RGBC. */
static void ncs_core(int v, int sf, int lm) {
    /* Phase 1: L * V -> IR (light intensity per channel) */
    for (int i = 0; i < 3; i++) {
        int64_t mac = i64(LM(i,0)) * VX(v) + i64(LM(i,1)) * VY(v) + i64(LM(i,2)) * VZ(v);
        set_mac_sf(i + 1, mac, sf);
    }
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    /* Phase 2: BK + LC * IR -> IR (apply color matrix + background) */
    int64_t mac1 = i64(RBK) * 0x1000 + i64(CM(0,0)) * IR1 + i64(CM(0,1)) * IR2 + i64(CM(0,2)) * IR3;
    int64_t mac2 = i64(GBK) * 0x1000 + i64(CM(1,0)) * IR1 + i64(CM(1,1)) * IR2 + i64(CM(1,2)) * IR3;
    int64_t mac3 = i64(BBK) * 0x1000 + i64(CM(2,0)) * IR1 + i64(CM(2,1)) * IR2 + i64(CM(2,2)) * IR3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    /* Push RGB FIFO. */
    int32_t cd = (RGBC >> 24) & 0xFF;
    int32_t r = clamp_rgb(1, MAC1 >> 4);
    int32_t g = clamp_rgb(2, MAC2 >> 4);
    int32_t b = clamp_rgb(3, MAC3 >> 4);
    push_rgb(r, g, b, cd);
}

/* NCDS core: Normal Color Depth-cue Single.
 * Like NCS but with a depth-cue step at the end. */
static void ncds_core(int v, int sf, int lm) {
    /* Phase 1: L * V */
    for (int i = 0; i < 3; i++) {
        int64_t mac = i64(LM(i,0)) * VX(v) + i64(LM(i,1)) * VY(v) + i64(LM(i,2)) * VZ(v);
        set_mac_sf(i + 1, mac, sf);
    }
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    /* Phase 2: BK + LC * IR */
    int64_t mac1 = i64(RBK) * 0x1000 + i64(CM(0,0)) * IR1 + i64(CM(0,1)) * IR2 + i64(CM(0,2)) * IR3;
    int64_t mac2 = i64(GBK) * 0x1000 + i64(CM(1,0)) * IR1 + i64(CM(1,1)) * IR2 + i64(CM(1,2)) * IR3;
    int64_t mac3 = i64(BBK) * 0x1000 + i64(CM(2,0)) * IR1 + i64(CM(2,1)) * IR2 + i64(CM(2,2)) * IR3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    /* Phase 3: multiply by RGBC and depth cue toward far color */
    uint8_t r_in = RGBC & 0xFF, g_in = (RGBC >> 8) & 0xFF, b_in = (RGBC >> 16) & 0xFF;
    mac1 = (i64(r_in) * IR1) << 4;
    mac2 = (i64(g_in) * IR2) << 4;
    mac3 = (i64(b_in) * IR3) << 4;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);

    /* Interpolate toward far color: MAC = MAC + IR0 * (FC - MAC) */
    int64_t ir1_prev = clamp_ir(1, MAC1, 0);
    int64_t ir2_prev = clamp_ir(2, MAC2, 0);
    int64_t ir3_prev = clamp_ir(3, MAC3, 0);
    mac1 = i64(RFC) * 0x1000 - ir1_prev * 0x1000;
    mac2 = i64(GFC) * 0x1000 - ir2_prev * 0x1000;
    mac3 = i64(BFC) * 0x1000 - ir3_prev * 0x1000;
    /* Note: these intermediate MACs check overflow but we don't store them yet. */
    check_mac_overflow(1, mac1);
    check_mac_overflow(2, mac2);
    check_mac_overflow(3, mac3);
    /* IR clamp is with lm=0 for the FC-MAC subtraction result. */
    int32_t fc_ir1 = clamp_ir(1, mac1 >> 12, 0);
    int32_t fc_ir2 = clamp_ir(2, mac2 >> 12, 0);
    int32_t fc_ir3 = clamp_ir(3, mac3 >> 12, 0);
    mac1 = ir1_prev * 0x1000 + i64(IR0) * fc_ir1;
    mac2 = ir2_prev * 0x1000 + i64(IR0) * fc_ir2;
    mac3 = ir3_prev * 0x1000 + i64(IR0) * fc_ir3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    int32_t cd = (RGBC >> 24) & 0xFF;
    push_rgb(clamp_rgb(1, MAC1 >> 4), clamp_rgb(2, MAC2 >> 4), clamp_rgb(3, MAC3 >> 4), cd);
}

/* NCCS core: Normal Color Color Single (NCS + RGBC multiply, no depth cue). */
static void nccs_core(int v, int sf, int lm) {
    /* Phase 1: L * V */
    for (int i = 0; i < 3; i++) {
        int64_t mac = i64(LM(i,0)) * VX(v) + i64(LM(i,1)) * VY(v) + i64(LM(i,2)) * VZ(v);
        set_mac_sf(i + 1, mac, sf);
    }
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    /* Phase 2: BK + LC * IR */
    int64_t mac1 = i64(RBK) * 0x1000 + i64(CM(0,0)) * IR1 + i64(CM(0,1)) * IR2 + i64(CM(0,2)) * IR3;
    int64_t mac2 = i64(GBK) * 0x1000 + i64(CM(1,0)) * IR1 + i64(CM(1,1)) * IR2 + i64(CM(1,2)) * IR3;
    int64_t mac3 = i64(BBK) * 0x1000 + i64(CM(2,0)) * IR1 + i64(CM(2,1)) * IR2 + i64(CM(2,2)) * IR3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    /* Phase 3: multiply by RGBC */
    uint8_t r_in = RGBC & 0xFF, g_in = (RGBC >> 8) & 0xFF, b_in = (RGBC >> 16) & 0xFF;
    mac1 = (i64(r_in) * IR1) << 4;
    mac2 = (i64(g_in) * IR2) << 4;
    mac3 = (i64(b_in) * IR3) << 4;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    int32_t cd = (RGBC >> 24) & 0xFF;
    push_rgb(clamp_rgb(1, MAC1 >> 4), clamp_rgb(2, MAC2 >> 4), clamp_rgb(3, MAC3 >> 4), cd);
}

/* Depth cue: interpolate current color toward far color. */
static void depth_cue(int sf, int lm) {
    uint8_t r_in = RGBC & 0xFF, g_in = (RGBC >> 8) & 0xFF, b_in = (RGBC >> 16) & 0xFF;
    int64_t mac1 = i64(r_in) << 16;
    int64_t mac2 = i64(g_in) << 16;
    int64_t mac3 = i64(b_in) << 16;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);

    int64_t ir1_prev = clamp_ir(1, MAC1, 0);
    int64_t ir2_prev = clamp_ir(2, MAC2, 0);
    int64_t ir3_prev = clamp_ir(3, MAC3, 0);
    mac1 = i64(RFC) * 0x1000 - ir1_prev * 0x1000;
    mac2 = i64(GFC) * 0x1000 - ir2_prev * 0x1000;
    mac3 = i64(BFC) * 0x1000 - ir3_prev * 0x1000;
    check_mac_overflow(1, mac1);
    check_mac_overflow(2, mac2);
    check_mac_overflow(3, mac3);
    int32_t fc_ir1 = clamp_ir(1, mac1 >> 12, 0);
    int32_t fc_ir2 = clamp_ir(2, mac2 >> 12, 0);
    int32_t fc_ir3 = clamp_ir(3, mac3 >> 12, 0);
    mac1 = ir1_prev * 0x1000 + i64(IR0) * fc_ir1;
    mac2 = ir2_prev * 0x1000 + i64(IR0) * fc_ir2;
    mac3 = ir3_prev * 0x1000 + i64(IR0) * fc_ir3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    int32_t cd = (RGBC >> 24) & 0xFF;
    push_rgb(clamp_rgb(1, MAC1 >> 4), clamp_rgb(2, MAC2 >> 4), clamp_rgb(3, MAC3 >> 4), cd);
}

/* ---- NCDS (0x13) ---- */
void gte_cmd_ncds(int sf, int lm) {
    FLAG_RESET();
    ncds_core(0, sf, lm);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- NCDT (0x16): NCDS triple ---- */
void gte_cmd_ncdt(int sf, int lm) {
    FLAG_RESET();
    for (int i = 0; i < 3; i++)
        ncds_core(i, sf, lm);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- NCCS (0x1B) ---- */
void gte_cmd_nccs(int sf, int lm) {
    FLAG_RESET();
    nccs_core(0, sf, lm);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- NCT (0x20): NCS triple ---- */
void gte_cmd_nct(int sf, int lm) {
    FLAG_RESET();
    for (int i = 0; i < 3; i++)
        ncs_core(i, sf, lm);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- NCS (0x1E) ---- */
void gte_cmd_ncs(int sf, int lm) {
    FLAG_RESET();
    ncs_core(0, sf, lm);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- DPCS (0x10): Depth Cue Single ---- */
void gte_cmd_dpcs(int sf, int lm) {
    FLAG_RESET();
    depth_cue(sf, lm);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- DPCT (0x2A): Depth Cue Triple (uses RGB FIFO entries) ---- */
void gte_cmd_dpct(int sf, int lm) {
    FLAG_RESET();
    for (int i = 0; i < 3; i++) {
        uint8_t r_in = RGB0 & 0xFF, g_in = (RGB0 >> 8) & 0xFF, b_in = (RGB0 >> 16) & 0xFF;
        int64_t mac1 = i64(r_in) << 16;
        int64_t mac2 = i64(g_in) << 16;
        int64_t mac3 = i64(b_in) << 16;
        set_mac_sf(1, mac1, sf);
        set_mac_sf(2, mac2, sf);
        set_mac_sf(3, mac3, sf);

        int64_t ir1_prev = clamp_ir(1, MAC1, 0);
        int64_t ir2_prev = clamp_ir(2, MAC2, 0);
        int64_t ir3_prev = clamp_ir(3, MAC3, 0);
        mac1 = i64(RFC) * 0x1000 - ir1_prev * 0x1000;
        mac2 = i64(GFC) * 0x1000 - ir2_prev * 0x1000;
        mac3 = i64(BFC) * 0x1000 - ir3_prev * 0x1000;
        check_mac_overflow(1, mac1);
        check_mac_overflow(2, mac2);
        check_mac_overflow(3, mac3);
        int32_t fc_ir1 = clamp_ir(1, mac1 >> 12, 0);
        int32_t fc_ir2 = clamp_ir(2, mac2 >> 12, 0);
        int32_t fc_ir3 = clamp_ir(3, mac3 >> 12, 0);
        mac1 = ir1_prev * 0x1000 + i64(IR0) * fc_ir1;
        mac2 = ir2_prev * 0x1000 + i64(IR0) * fc_ir2;
        mac3 = ir3_prev * 0x1000 + i64(IR0) * fc_ir3;
        set_mac_sf(1, mac1, sf);
        set_mac_sf(2, mac2, sf);
        set_mac_sf(3, mac3, sf);
        set_ir(1, MAC1, lm);
        set_ir(2, MAC2, lm);
        set_ir(3, MAC3, lm);

        int32_t cd = (RGB0 >> 24) & 0xFF;
        push_rgb(clamp_rgb(1, MAC1 >> 4), clamp_rgb(2, MAC2 >> 4), clamp_rgb(3, MAC3 >> 4), cd);
    }
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- DPCL (0x29): Depth Cue Color Light ---- */
void gte_cmd_dpcl(int sf, int lm) {
    FLAG_RESET();
    uint8_t r_in = RGBC & 0xFF, g_in = (RGBC >> 8) & 0xFF, b_in = (RGBC >> 16) & 0xFF;
    int64_t mac1 = (i64(r_in) * IR1) << 4;
    int64_t mac2 = (i64(g_in) * IR2) << 4;
    int64_t mac3 = (i64(b_in) * IR3) << 4;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);

    int64_t ir1_prev = clamp_ir(1, MAC1, 0);
    int64_t ir2_prev = clamp_ir(2, MAC2, 0);
    int64_t ir3_prev = clamp_ir(3, MAC3, 0);
    mac1 = i64(RFC) * 0x1000 - ir1_prev * 0x1000;
    mac2 = i64(GFC) * 0x1000 - ir2_prev * 0x1000;
    mac3 = i64(BFC) * 0x1000 - ir3_prev * 0x1000;
    check_mac_overflow(1, mac1);
    check_mac_overflow(2, mac2);
    check_mac_overflow(3, mac3);
    int32_t fc_ir1 = clamp_ir(1, mac1 >> 12, 0);
    int32_t fc_ir2 = clamp_ir(2, mac2 >> 12, 0);
    int32_t fc_ir3 = clamp_ir(3, mac3 >> 12, 0);
    mac1 = ir1_prev * 0x1000 + i64(IR0) * fc_ir1;
    mac2 = ir2_prev * 0x1000 + i64(IR0) * fc_ir2;
    mac3 = ir3_prev * 0x1000 + i64(IR0) * fc_ir3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    int32_t cd = (RGBC >> 24) & 0xFF;
    push_rgb(clamp_rgb(1, MAC1 >> 4), clamp_rgb(2, MAC2 >> 4), clamp_rgb(3, MAC3 >> 4), cd);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- INTPL (0x11): Interpolation ---- */
void gte_cmd_intpl(int sf, int lm) {
    FLAG_RESET();
    int64_t mac1 = i64(IR1) * 0x1000;
    int64_t mac2 = i64(IR2) * 0x1000;
    int64_t mac3 = i64(IR3) * 0x1000;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);

    int64_t ir1_prev = clamp_ir(1, MAC1, 0);
    int64_t ir2_prev = clamp_ir(2, MAC2, 0);
    int64_t ir3_prev = clamp_ir(3, MAC3, 0);
    mac1 = i64(RFC) * 0x1000 - ir1_prev * 0x1000;
    mac2 = i64(GFC) * 0x1000 - ir2_prev * 0x1000;
    mac3 = i64(BFC) * 0x1000 - ir3_prev * 0x1000;
    check_mac_overflow(1, mac1);
    check_mac_overflow(2, mac2);
    check_mac_overflow(3, mac3);
    int32_t fc_ir1 = clamp_ir(1, mac1 >> 12, 0);
    int32_t fc_ir2 = clamp_ir(2, mac2 >> 12, 0);
    int32_t fc_ir3 = clamp_ir(3, mac3 >> 12, 0);
    mac1 = ir1_prev * 0x1000 + i64(IR0) * fc_ir1;
    mac2 = ir2_prev * 0x1000 + i64(IR0) * fc_ir2;
    mac3 = ir3_prev * 0x1000 + i64(IR0) * fc_ir3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    int32_t cd = (RGBC >> 24) & 0xFF;
    push_rgb(clamp_rgb(1, MAC1 >> 4), clamp_rgb(2, MAC2 >> 4), clamp_rgb(3, MAC3 >> 4), cd);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- SQR (0x28): Square of IR vector ---- */
void gte_cmd_sqr(int sf) {
    FLAG_RESET();
    int64_t mac1 = i64(IR1) * IR1;
    int64_t mac2 = i64(IR2) * IR2;
    int64_t mac3 = i64(IR3) * IR3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, 0);
    set_ir(2, MAC2, 0);
    set_ir(3, MAC3, 0);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- OP (0x0C): Outer Product of two rotation matrix columns ---- */
void gte_cmd_op(int sf, int lm) {
    FLAG_RESET();
    int16_t r11 = RT(0,0), r22 = RT(1,1), r33 = RT(2,2);
    int64_t mac1 = i64(r22) * IR3 - i64(r33) * IR2;
    int64_t mac2 = i64(r33) * IR1 - i64(r11) * IR3;
    int64_t mac3 = i64(r11) * IR2 - i64(r22) * IR1;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- GPF (0x3D): General Purpose Interpolation ---- */
void gte_cmd_gpf(int sf, int lm) {
    FLAG_RESET();
    int64_t mac1 = i64(IR0) * IR1;
    int64_t mac2 = i64(IR0) * IR2;
    int64_t mac3 = i64(IR0) * IR3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    int32_t cd = (RGBC >> 24) & 0xFF;
    push_rgb(clamp_rgb(1, MAC1 >> 4), clamp_rgb(2, MAC2 >> 4), clamp_rgb(3, MAC3 >> 4), cd);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- GPL (0x3E): General Purpose Interpolation with base ---- */
void gte_cmd_gpl(int sf, int lm) {
    FLAG_RESET();
    int64_t mac1 = (i64(MAC1) << (sf ? 12 : 0)) + i64(IR0) * IR1;
    int64_t mac2 = (i64(MAC2) << (sf ? 12 : 0)) + i64(IR0) * IR2;
    int64_t mac3 = (i64(MAC3) << (sf ? 12 : 0)) + i64(IR0) * IR3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    int32_t cd = (RGBC >> 24) & 0xFF;
    push_rgb(clamp_rgb(1, MAC1 >> 4), clamp_rgb(2, MAC2 >> 4), clamp_rgb(3, MAC3 >> 4), cd);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- CDP (0x14): Color Depth Cue ---- */
void gte_cmd_cdp(int sf, int lm) {
    FLAG_RESET();
    /* BK + LC * IR (assume IR already set from a prior light calc) */
    int64_t mac1 = i64(RBK) * 0x1000 + i64(CM(0,0)) * IR1 + i64(CM(0,1)) * IR2 + i64(CM(0,2)) * IR3;
    int64_t mac2 = i64(GBK) * 0x1000 + i64(CM(1,0)) * IR1 + i64(CM(1,1)) * IR2 + i64(CM(1,2)) * IR3;
    int64_t mac3 = i64(BBK) * 0x1000 + i64(CM(2,0)) * IR1 + i64(CM(2,1)) * IR2 + i64(CM(2,2)) * IR3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    /* Multiply by RGBC, then depth cue */
    uint8_t r_in = RGBC & 0xFF, g_in = (RGBC >> 8) & 0xFF, b_in = (RGBC >> 16) & 0xFF;
    mac1 = (i64(r_in) * IR1) << 4;
    mac2 = (i64(g_in) * IR2) << 4;
    mac3 = (i64(b_in) * IR3) << 4;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);

    int64_t ir1_prev = clamp_ir(1, MAC1, 0);
    int64_t ir2_prev = clamp_ir(2, MAC2, 0);
    int64_t ir3_prev = clamp_ir(3, MAC3, 0);
    mac1 = i64(RFC) * 0x1000 - ir1_prev * 0x1000;
    mac2 = i64(GFC) * 0x1000 - ir2_prev * 0x1000;
    mac3 = i64(BFC) * 0x1000 - ir3_prev * 0x1000;
    check_mac_overflow(1, mac1);
    check_mac_overflow(2, mac2);
    check_mac_overflow(3, mac3);
    int32_t fc_ir1 = clamp_ir(1, mac1 >> 12, 0);
    int32_t fc_ir2 = clamp_ir(2, mac2 >> 12, 0);
    int32_t fc_ir3 = clamp_ir(3, mac3 >> 12, 0);
    mac1 = ir1_prev * 0x1000 + i64(IR0) * fc_ir1;
    mac2 = ir2_prev * 0x1000 + i64(IR0) * fc_ir2;
    mac3 = ir3_prev * 0x1000 + i64(IR0) * fc_ir3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    int32_t cd = (RGBC >> 24) & 0xFF;
    push_rgb(clamp_rgb(1, MAC1 >> 4), clamp_rgb(2, MAC2 >> 4), clamp_rgb(3, MAC3 >> 4), cd);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- CC (0x1C): Color Color ---- */
void gte_cmd_cc(int sf, int lm) {
    FLAG_RESET();
    int64_t mac1 = i64(RBK) * 0x1000 + i64(CM(0,0)) * IR1 + i64(CM(0,1)) * IR2 + i64(CM(0,2)) * IR3;
    int64_t mac2 = i64(GBK) * 0x1000 + i64(CM(1,0)) * IR1 + i64(CM(1,1)) * IR2 + i64(CM(1,2)) * IR3;
    int64_t mac3 = i64(BBK) * 0x1000 + i64(CM(2,0)) * IR1 + i64(CM(2,1)) * IR2 + i64(CM(2,2)) * IR3;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    uint8_t r_in = RGBC & 0xFF, g_in = (RGBC >> 8) & 0xFF, b_in = (RGBC >> 16) & 0xFF;
    mac1 = (i64(r_in) * IR1) << 4;
    mac2 = (i64(g_in) * IR2) << 4;
    mac3 = (i64(b_in) * IR3) << 4;
    set_mac_sf(1, mac1, sf);
    set_mac_sf(2, mac2, sf);
    set_mac_sf(3, mac3, sf);
    set_ir(1, MAC1, lm);
    set_ir(2, MAC2, lm);
    set_ir(3, MAC3, lm);

    int32_t cd = (RGBC >> 24) & 0xFF;
    push_rgb(clamp_rgb(1, MAC1 >> 4), clamp_rgb(2, MAC2 >> 4), clamp_rgb(3, MAC3 >> 4), cd);
    flag_update_error();
    gte.c[GTE_FLAG] = flag;
}

/* ---- Register read/write (mfc2/mtc2/cfc2/ctc2 equivalents) ---- */

int gte_leading_zero_count(int32_t val) {
    if (val == 0 || val == -1) return 32;
    uint32_t u;
    if (val >= 0)
        u = (uint32_t)val;
    else
        u = (uint32_t)~val;
    return __builtin_clz(u);
}

void gte_write_data(int reg, uint32_t val) {
    reg &= 63;
    switch (reg) {
    case GTE_IRGB:
        IR1 = (int32_t)((val & 0x1F) << 7);
        IR2 = (int32_t)(((val >> 5) & 0x1F) << 7);
        IR3 = (int32_t)(((val >> 10) & 0x1F) << 7);
        break;
    case GTE_ORGB:
        break; /* read-only */
    case GTE_LZCS:
        gte.d[GTE_LZCS] = sx32(val);
        gte.d[GTE_LZCR] = gte_leading_zero_count(sx32(val));
        break;
    case GTE_LZCR:
        break; /* read-only */
    case GTE_SXY0: case GTE_SXY1: case GTE_SXY2:
        gte.d[reg] = sx32(val);
        break;
    case GTE_SXYP:
        SXY0 = SXY1;
        SXY1 = SXY2;
        SXY2 = sx32(val);
        break;
    default:
        gte.d[reg] = sx32(val);
        break;
    }
}

uint32_t gte_read_data(int reg) {
    reg &= 63;
    switch (reg) {
    case GTE_IRGB:
        return (uint32_t)(((uint32_t)(uint16_t)IR1 >> 7) & 0x1F)
             | (uint32_t)((((uint32_t)(uint16_t)IR2 >> 7) & 0x1F) << 5)
             | (uint32_t)((((uint32_t)(uint16_t)IR3 >> 7) & 0x1F) << 10);
    case GTE_ORGB:
        return (uint32_t)(((uint32_t)(uint16_t)IR1 >> 7) & 0x1F)
             | (uint32_t)((((uint32_t)(uint16_t)IR2 >> 7) & 0x1F) << 5)
             | (uint32_t)((((uint32_t)(uint16_t)IR3 >> 7) & 0x1F) << 10);
    default:
        return (uint32_t)gte.d[reg];
    }
}

void gte_write_ctrl(int reg, uint32_t val) {
    reg &= 31;
    gte.c[reg] = sx32(val);
    if (reg == GTE_FLAG) {
        /* Writing FLAG directly is special: bit 31 is computed from bits 30..23 and 18..13. */
        flag = sx32(val) & 0x7FFFF000;
        flag_update_error();
        gte.c[GTE_FLAG] = flag;
    }
}

uint32_t gte_read_ctrl(int reg) {
    return (uint32_t)gte.c[reg & 31];
}

/* ---- Generic dispatch (not normally used; the macros call functions directly) ---- */
void gte_execute(uint32_t op) {
    int sf = (op >> 19) & 1;
    int lm = (op >> 10) & 1;
    int mx = (op >> 17) & 3;
    int v  = (op >> 15) & 3;
    int cv = (op >> 13) & 3;

    switch (op & 0x3F) {
    case 0x01: gte_cmd_rtps(sf, lm); break;
    case 0x06: gte_cmd_nclip(); break;
    case 0x0C: gte_cmd_op(sf, lm); break;
    case 0x10: gte_cmd_dpcs(sf, lm); break;
    case 0x11: gte_cmd_intpl(sf, lm); break;
    case 0x12: gte_cmd_mvmva(sf, mx, v, cv, lm); break;
    case 0x13: gte_cmd_ncds(sf, lm); break;
    case 0x14: gte_cmd_cdp(sf, lm); break;
    case 0x16: gte_cmd_ncdt(sf, lm); break;
    case 0x1B: gte_cmd_nccs(sf, lm); break;
    case 0x1C: gte_cmd_cc(sf, lm); break;
    case 0x1E: gte_cmd_ncs(sf, lm); break;
    case 0x20: gte_cmd_nct(sf, lm); break;
    case 0x28: gte_cmd_sqr(sf); break;
    case 0x29: gte_cmd_dpcl(sf, lm); break;
    case 0x2A: gte_cmd_dpct(sf, lm); break;
    case 0x2D: gte_cmd_avsz3(); break;
    case 0x2E: gte_cmd_avsz4(); break;
    case 0x30: gte_cmd_rtpt(sf, lm); break;
    case 0x3D: gte_cmd_gpf(sf, lm); break;
    case 0x3E: gte_cmd_gpl(sf, lm); break;
    default: break;
    }
}

int pgxp_get_gte_sxy(int reg, float *fx, float *fy, float *fw) {
    if (reg < 0 || reg > 2 || !pgxp_sxy[reg].valid) return 0;
    *fx = pgxp_sxy[reg].x;
    *fy = pgxp_sxy[reg].y;
    *fw = pgxp_sxy[reg].w;
    return 1;
}
