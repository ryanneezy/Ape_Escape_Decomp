/* gte.h: Software GTE (Geometry Transformation Engine) — bit-exact PS1 COP2 emulation.
 *
 * Register layout follows the PS1 hardware exactly:
 *   cop2d[0..63]  — 64 data registers (some mirrored/read-only)
 *   cop2c[0..31]  — 32 control registers
 *
 * Reference: Nocash PSX specs, PCSX-Redux gte.cc, Avocado gte.cpp.
 */
#ifndef GTE_ENGINE_H
#define GTE_ENGINE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- GTE state ---- */
typedef struct {
    int32_t  d[64];   /* data registers (cop2d) */
    int32_t  c[32];   /* control registers (cop2c) */
} GteState;

extern GteState gte;

/* ---- Register indices ---- */
/* Data registers (cop2d) */
enum {
    GTE_VXY0 = 0,  GTE_VZ0  = 1,
    GTE_VXY1 = 2,  GTE_VZ1  = 3,
    GTE_VXY2 = 4,  GTE_VZ2  = 5,
    GTE_RGBC = 6,
    GTE_OTZ  = 7,
    GTE_IR0  = 8,
    GTE_IR1  = 9,  GTE_IR2  = 10, GTE_IR3  = 11,
    GTE_SXY0 = 12, GTE_SXY1 = 13, GTE_SXY2 = 14, GTE_SXYP = 15,
    GTE_SZ0  = 16, GTE_SZ1  = 17, GTE_SZ2  = 18, GTE_SZ3  = 19,
    GTE_RGB0 = 20, GTE_RGB1 = 21, GTE_RGB2 = 22,
    GTE_RES1 = 23,
    GTE_MAC0 = 24,
    GTE_MAC1 = 25, GTE_MAC2 = 26, GTE_MAC3 = 27,
    GTE_IRGB = 28, GTE_ORGB = 29,
    GTE_LZCS = 30, GTE_LZCR = 31,
};

/* Control registers (cop2c) */
enum {
    GTE_R11R12 = 0, GTE_R13R21 = 1, GTE_R22R23 = 2, GTE_R31R32 = 3, GTE_R33 = 4,
    GTE_TRX = 5, GTE_TRY = 6, GTE_TRZ = 7,
    GTE_L11L12 = 8, GTE_L13L21 = 9, GTE_L22L23 = 10, GTE_L31L32 = 11, GTE_L33 = 12,
    GTE_RBK = 13, GTE_GBK = 14, GTE_BBK = 15,
    GTE_LR1LR2 = 16, GTE_LR3LG1 = 17, GTE_LG2LG3 = 18, GTE_LB1LB2 = 19, GTE_LB3 = 20,
    GTE_RFC = 21, GTE_GFC = 22, GTE_BFC = 23,
    GTE_OFX = 24, GTE_OFY = 25,
    GTE_H   = 26,
    GTE_DQA = 27, GTE_DQB = 28,
    GTE_ZSF3 = 29, GTE_ZSF4 = 30,
    GTE_FLAG = 31,
};

/* FLAG register bits */
#define GTE_FLAG_IR0_SAT    (1 << 12)
#define GTE_FLAG_SY2_SAT    (1 << 13)
#define GTE_FLAG_SX2_SAT    (1 << 14)
#define GTE_FLAG_MAC0_UF    (1 << 15)
#define GTE_FLAG_MAC0_OF    (1 << 16)
#define GTE_FLAG_DIV_OVF    (1 << 17)
#define GTE_FLAG_SZ3_OTZ    (1 << 18)
#define GTE_FLAG_B_SAT      (1 << 19)
#define GTE_FLAG_G_SAT      (1 << 20)
#define GTE_FLAG_R_SAT      (1 << 21)
#define GTE_FLAG_IR3_SAT    (1 << 22)
#define GTE_FLAG_IR2_SAT    (1 << 23)
#define GTE_FLAG_IR1_SAT    (1 << 24)
#define GTE_FLAG_MAC3_UF    (1 << 25)
#define GTE_FLAG_MAC3_OF    (1 << 26)
#define GTE_FLAG_MAC2_UF    (1 << 27)
#define GTE_FLAG_MAC2_OF    (1 << 28)
#define GTE_FLAG_MAC1_UF    (1 << 29)
#define GTE_FLAG_MAC1_OF    (1 << 30)
#define GTE_FLAG_ERROR      (1u << 31)

/* ---- Register access (mtc2/mfc2/ctc2/cfc2) ---- */
void     gte_write_data(int reg, uint32_t val);
uint32_t gte_read_data(int reg);
void     gte_write_ctrl(int reg, uint32_t val);
uint32_t gte_read_ctrl(int reg);

/* ---- GTE commands (cop2 opcodes) ---- */
void gte_cmd_rtps(int sf, int lm);     /* 0x01 */
void gte_cmd_rtpt(int sf, int lm);     /* 0x30 */
void gte_cmd_nclip(void);              /* 0x06 */
void gte_cmd_avsz3(void);              /* 0x2D */
void gte_cmd_avsz4(void);              /* 0x2E */
void gte_cmd_mvmva(int sf, int mx, int v, int cv, int lm);  /* 0x12 */
void gte_cmd_ncds(int sf, int lm);     /* 0x13 */
void gte_cmd_ncdt(int sf, int lm);     /* 0x16 */
void gte_cmd_nccs(int sf, int lm);     /* 0x1B */
void gte_cmd_nct(int sf, int lm);      /* 0x20 */
void gte_cmd_ncs(int sf, int lm);      /* 0x1E */
void gte_cmd_dpcs(int sf, int lm);     /* 0x10 */
void gte_cmd_dpct(int sf, int lm);     /* 0x2A */
void gte_cmd_dpcl(int sf, int lm);     /* 0x29 */
void gte_cmd_intpl(int sf, int lm);    /* 0x11 */
void gte_cmd_sqr(int sf);              /* 0x28 */
void gte_cmd_op(int sf, int lm);       /* 0x0C */
void gte_cmd_gpf(int sf, int lm);      /* 0x3D */
void gte_cmd_gpl(int sf, int lm);      /* 0x3E */
void gte_cmd_cdp(int sf, int lm);      /* 0x14 */
void gte_cmd_cc(int sf, int lm);       /* 0x1C */

/* Generic command dispatch (cop2 opcode word). */
void gte_execute(uint32_t op);

/* ---- Leading zero count (cop2d $30/$31) ---- */
int gte_leading_zero_count(int32_t val);

#ifdef __cplusplus
}
#endif
#endif /* GTE_ENGINE_H */
