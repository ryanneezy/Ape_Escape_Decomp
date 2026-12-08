/* gte_extra.h: Extra GTE macros for the native build.
 * These are non-standard macros defined locally in game files or by gen_gte_stubs.py,
 * beyond what inline_n.h covers. All implemented via the software GTE. */
#ifndef NATIVE_GTE_EXTRA_H
#define NATIVE_GTE_EXTRA_H

#include "gte.h"

/* Read individual control/data registers into plain integer variables.
 * On PS1 these were mfc2 (move-from-coprocessor-2) which writes a CPU
 * register directly; the argument is the destination lvalue. */
#define gte_ReadGeomScreen_r(r0) do { (r0) = (int32_t)gte_read_ctrl(26); } while(0)
#define gte_ReadLzcr(r0) do { (r0) = (int32_t)gte_read_data(31); } while(0)
#define gte_ReadMac1(r0) do { (r0) = (int32_t)gte_read_data(25); } while(0)
#define gte_ReadMac2(r0) do { (r0) = (int32_t)gte_read_data(26); } while(0)
#define gte_ReadMac3(r0) do { (r0) = (int32_t)gte_read_data(27); } while(0)
#define gte_ReadOrgb(r0) do { (r0) = (int32_t)gte_read_data(29); } while(0)
#define gte_ReadOtz(r0) do { (r0) = (int32_t)gte_read_data(7); } while(0)
#define gte_ReadSXY2(r0) do { (r0) = (int32_t)gte_read_data(14); } while(0)
#define gte_ReadSZ1(r0) do { (r0) = (int32_t)gte_read_data(17); } while(0)
#define gte_ReadSZ2(r0) do { (r0) = (int32_t)gte_read_data(18); } while(0)
#define gte_ReadSZ3(r0) do { (r0) = (int32_t)gte_read_data(19); } while(0)
#define gte_ReadSZ3_io(r0) gte_ReadSZ3(r0)
#define gte_ReadSZ3r(r0) gte_ReadSZ3(r0)
#define gte_ReadIR1(r0) do { (r0) = (int32_t)gte_read_data(9); } while(0)
#define gte_ReadIR2(r0) do { (r0) = (int32_t)gte_read_data(10); } while(0)
#define gte_ReadIR3(r0) do { (r0) = (int32_t)gte_read_data(11); } while(0)
#define gte_ReadH(r0) do { (r0) = (int32_t)gte_read_ctrl(26); } while(0)

#define gte_ReadSZ123(r0, r1, r2) do { \
    (r0) = (int32_t)gte_read_data(17); \
    (r1) = (int32_t)gte_read_data(18); \
    (r2) = (int32_t)gte_read_data(19); \
} while(0)

#define gte_ReadSZ3SXY2(r0, r1) do { \
    (r0) = (int32_t)gte_read_data(19); \
    (r1) = (int32_t)gte_read_data(14); \
} while(0)

#define gte_ReadSZ4r(r0, r1, r2, r3) do { \
    (r0) = (int32_t)gte_read_data(16); \
    (r1) = (int32_t)gte_read_data(17); \
    (r2) = (int32_t)gte_read_data(18); \
    (r3) = (int32_t)gte_read_data(19); \
} while(0)

#define gte_ReadMac0SZ3SXY2(r0, r1, r2) do { \
    (r0) = (int32_t)gte_read_data(24); \
    (r1) = (int32_t)gte_read_data(19); \
    (r2) = (int32_t)gte_read_data(14); \
} while(0)

/* Load individual control register values. */
#define gte_SetTransVectorI(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(5, _p[0]); gte_write_ctrl(6, _p[1]); gte_write_ctrl(7, _p[2]); \
} while(0)

#define gte_SetZScaleFactor3(r0) do { gte_write_ctrl(29, (uint32_t)(int32_t)(r0)); } while(0)
#define gte_SetZScaleFactor4(r0) do { gte_write_ctrl(30, (uint32_t)(int32_t)(r0)); } while(0)

/* Load individual control register values by name. */
#define gte_ldBFC(r0) do { gte_write_ctrl(23, (uint32_t)(int32_t)(r0)); } while(0)
#define gte_ldGFC(r0) do { gte_write_ctrl(22, (uint32_t)(int32_t)(r0)); } while(0)
#define gte_ldRFC(r0) do { gte_write_ctrl(21, (uint32_t)(int32_t)(r0)); } while(0)
#define gte_ldIRGB(r0) do { gte_write_data(28, (uint32_t)(r0)); } while(0)

/* Load rotation matrix elements individually. */
#define gte_ldR11R12(r0) do { gte_write_ctrl(0, (uint32_t)(r0)); } while(0)
#define gte_ldR13R21(r0) do { gte_write_ctrl(1, (uint32_t)(r0)); } while(0)
#define gte_ldR22R23(r0) do { gte_write_ctrl(2, (uint32_t)(r0)); } while(0)
#define gte_ldR31R32(r0) do { gte_write_ctrl(3, (uint32_t)(r0)); } while(0)
#define gte_ldR33(r0) do { gte_write_ctrl(4, (uint32_t)(r0)); } while(0)
#define gte_ldL11L12(r0) do { gte_write_ctrl(8, (uint32_t)(r0)); } while(0)
#define gte_ldL31L32(r0) do { gte_write_ctrl(11, (uint32_t)(r0)); } while(0)

/* Load RGB as a register. */
#define gte_ldRGB(r0) do { gte_write_data(6, (uint32_t)(r0)); } while(0)

/* Load V register pair. */
#define gte_ldVXY012(r0, r1, r2) do { \
    gte_write_data(0, (uint32_t)(r0)); \
    gte_write_data(2, (uint32_t)(r1)); \
    gte_write_data(4, (uint32_t)(r2)); \
} while(0)

#define gte_ldVZ012r(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_data(1, _p[1]); \
    gte_write_data(3, _p[3]); \
    gte_write_data(5, _p[5]); \
} while(0)

/* Load depth parameter into IR0 (the _n suffix is "with nop", not "negate"). */
#define gte_lddp_n(r0) do { gte_write_data(8, (uint32_t)(int32_t)(r0)); } while(0)

/* Load far color — same scalar written to all three FC components. */
#define gte_ldfc1(r0) do { \
    uint32_t _v = (uint32_t)(int32_t)(r0); \
    gte_write_ctrl(21, _v); gte_write_ctrl(22, _v); gte_write_ctrl(23, _v); \
} while(0)

/* Load individual IR registers. */
#define gte_ldir1(r0) do { gte_write_data(9, (uint32_t)(int32_t)(r0)); } while(0)
#define gte_ldir2(r0) do { gte_write_data(10, (uint32_t)(int32_t)(r0)); } while(0)
#define gte_ldir3(r0) do { gte_write_data(11, (uint32_t)(int32_t)(r0)); } while(0)
#define gte_ldir12(r0, r1) do { gte_write_data(9, (uint32_t)(int32_t)(r0)); gte_write_data(10, (uint32_t)(int32_t)(r1)); } while(0)
#define gte_ldir312(r0, r1, r2) do { \
    gte_write_data(11, (uint32_t)(int32_t)(r0)); \
    gte_write_data(9, (uint32_t)(int32_t)(r1)); \
    gte_write_data(10, (uint32_t)(int32_t)(r2)); \
} while(0)
#define gte_ldirv(r0, r1, r2) do { \
    gte_write_data(9, (uint32_t)(int32_t)(r0)); \
    gte_write_data(10, (uint32_t)(int32_t)(r1)); \
    gte_write_data(11, (uint32_t)(int32_t)(r2)); \
} while(0)

/* Load RGB into individual FIFO entries. */
#define gte_ldrgb_m(r0) do { uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(6, _w); } while(0)
#define gte_ldrgb0_m(r0) do { uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(20, _w); } while(0)
#define gte_ldrgb1_m(r0) do { uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(21, _w); } while(0)
#define gte_ldrgb2_m(r0) do { uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(22, _w); } while(0)

/* SXY store with memory indirection variants. */
#define gte_ldsxy012(r0, r1, r2) do { \
    gte_write_data(12, (uint32_t)(r0)); \
    gte_write_data(13, (uint32_t)(r1)); \
    gte_write_data(14, (uint32_t)(r2)); \
} while(0)
#define gte_ldsxy01r(r0, r1) do { \
    gte_write_data(12, (uint32_t)(r0)); gte_write_data(13, (uint32_t)(r1)); \
} while(0)
#define gte_ldsxy0_m(r0) do { uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(12, _w); } while(0)
#define gte_ldsxy0_p(r0) gte_ldsxy0_m(r0)
#define gte_ldsxy2r(r0) do { gte_write_data(14, (uint32_t)(r0)); } while(0)
#define gte_ldsxy3_m(r0, r1, r2) gte_ldsxy012(r0, r1, r2)
#define gte_ldsxy3_n(r0, r1, r2) gte_ldsxy012(r0, r1, r2)
#define gte_ldsxy3_nr(r0, r1, r2) gte_ldsxy012(r0, r1, r2)
#define gte_ldsxy3_s8(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_data(12, _p[0]); gte_write_data(13, _p[2]); gte_write_data(14, _p[4]); \
} while(0)

/* SZ load with memory variants. */
#define gte_ldsz0_m(r0) do { uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(16, _w); } while(0)
#define gte_ldsz1_m(r0) do { uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(17, _w); } while(0)
#define gte_ldsz1r(r0) do { gte_write_data(17, (uint32_t)(r0)); } while(0)
#define gte_ldsz2_m(r0) do { uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(18, _w); } while(0)
#define gte_ldsz2r(r0) do { gte_write_data(18, (uint32_t)(r0)); } while(0)
#define gte_ldsz3_m(r0) do { uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(19, _w); } while(0)
#define gte_ldsz3r(r0) do { gte_write_data(19, (uint32_t)(r0)); } while(0)
#define gte_ldszn_r(n, r0) do { gte_write_data((n), (uint32_t)(r0)); } while(0)

/* NCLIP with branch-merged variant. */
#define gte_nclip_bm() gte_cmd_nclip()

/* RTPS variants. */
#define gte_rtps_nn() gte_cmd_rtps(1, 0)
#define gte_rtps_nr() gte_cmd_rtps(1, 0)
/* rtps_zst: read previous SZ3, add bias, clamp to [0,0xFFB] and store as u16,
   then fire RTPS for the next vertex. r0 = u16 *dest, r1 = s32 bias. */
#define gte_rtps_zst(r0, r1) do { \
    int32_t _z = (int32_t)gte_read_data(19) + (int32_t)(r1); \
    *(uint16_t *)(r0) = ((uint32_t)_z < 0xFFCu) ? (uint16_t)_z : 0; \
    gte_cmd_rtps(1, 0); \
} while(0)

/* Store IR vector (mfc2 to registers). */
#define gte_stirv(r0, r1, r2) do { \
    (r0) = (int32_t)gte_read_data(9); \
    (r1) = (int32_t)gte_read_data(10); \
    (r2) = (int32_t)gte_read_data(11); \
} while(0)

#define gte_stmac12(r0, r1) do { \
    (r0) = (int32_t)gte_read_data(25); \
    (r1) = (int32_t)gte_read_data(26); \
} while(0)

#define gte_stmacv(r0, r1, r2) do { \
    (r0) = (int32_t)gte_read_data(25); \
    (r1) = (int32_t)gte_read_data(26); \
    (r2) = (int32_t)gte_read_data(27); \
} while(0)

/* Store OPZ variants — stopz_io/stopz_m are mfc2 (register output). */
#define gte_stopz_io(r0) do { (r0) = (int32_t)gte_read_data(24); } while(0)
#define gte_stopz_m(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_data(24); } while(0)
/* stotz_m is swc2 (memory store) — argument is a pointer. */
#define gte_stotz_m(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_data(7); } while(0)

/* Store RGB variants. */
#define gte_strgb_m(r0) do { uint32_t _w = gte_read_data(22); memcpy((r0), &_w, 4); } while(0)
#define gte_strgb_r(r0) do { *(uint32_t *)(r0) = gte_read_data(22); } while(0)
#define gte_strgbn_mm(n, r0) do { uint32_t _w = gte_read_data(n); memcpy((r0), &_w, 4); } while(0)
#define gte_strgbn_nmm(n, r0) gte_strgbn_mm(n, r0)

/* Store SXY with memory variants. */
#define gte_stsxy02_m(r0, r1) do { \
    uint32_t _w0 = gte_read_data(12), _w1 = gte_read_data(14); \
    memcpy((r0), &_w0, 4); memcpy((r1), &_w1, 4); \
} while(0)
#define gte_stsxy0_m(r0) do { uint32_t _w = gte_read_data(12); memcpy((r0), &_w, 4); } while(0)
#define gte_stsxy1_m(r0) do { uint32_t _w = gte_read_data(13); memcpy((r0), &_w, 4); } while(0)
#define gte_stsxy1_mm(r0) gte_stsxy1_m(r0)
#define gte_stsxy2_mm(r0) do { uint32_t _w = gte_read_data(14); memcpy((r0), &_w, 4); } while(0)
#define gte_stsxy3_f4x(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[5] = gte_read_data(12); _p[3] = gte_read_data(13); _p[4] = gte_read_data(14); \
} while(0)
#define gte_stsxy3_m(r0, r1, r2) do { \
    uint32_t _w; \
    _w = gte_read_data(12); memcpy((r0), &_w, 4); \
    _w = gte_read_data(13); memcpy((r1), &_w, 4); \
    _w = gte_read_data(14); memcpy((r2), &_w, 4); \
} while(0)
#define gte_stsxy3_mm(r0, r1, r2) gte_stsxy3_m(r0, r1, r2)
#define gte_stsxy3_nmm(r0, r1, r2) gte_stsxy3_m(r0, r1, r2)
#define gte_stsxy3_s8(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_data(12); _p[2] = gte_read_data(13); _p[4] = gte_read_data(14); \
} while(0)
#define gte_stsxy3_sz3(r0, r1) do { \
    uint32_t *_a = (uint32_t *)(r0); \
    uint32_t *_b = (uint32_t *)(r1); \
    _a[0] = gte_read_data(12); _a[2] = gte_read_data(13); _a[4] = gte_read_data(14); \
    _b[0] = gte_read_data(17); _b[1] = gte_read_data(18); _b[2] = gte_read_data(19); \
} while(0)
#define gte_stsxy3sz3_s8(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_data(12); _p[2] = gte_read_data(13); \
    _p[4] = gte_read_data(14); _p[1] = gte_read_data(17); \
    _p[3] = gte_read_data(18); _p[5] = gte_read_data(19); \
} while(0)
#define gte_stsxy_m(r0) do { uint32_t _w = gte_read_data(14); memcpy((r0), &_w, 4); } while(0)
#define gte_stsxy_mm(n, r0) do { uint32_t _w = gte_read_data(n); memcpy((r0), &_w, 4); } while(0)
#define gte_stsxysz3c(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_data(12); _p[1] = gte_read_data(17); \
    _p[2] = gte_read_data(13); _p[3] = gte_read_data(18); \
    _p[4] = gte_read_data(14); _p[5] = gte_read_data(19); \
} while(0)
#define gte_stsz3_s8(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_data(17); _p[2] = gte_read_data(18); _p[4] = gte_read_data(19); \
} while(0)
/* mfc2 — n is the GTE data register number directly (16=SZ0, 17=SZ1, etc.) */
#define gte_stszn_r(n, r0) do { (r0) = (int32_t)gte_read_data(n); } while(0)

/* Specialized SXY stores for line primitives. */
#define gte_stsxy3_lf4(r0) gte_stsxy3_f3(r0)
#define gte_stsxy3_lf5(r0) gte_stsxy3_f3(r0)

/* SetDQ40: set DQA and DQB for depth cue to 0. */
#define gte_SetDQ40() do { gte_write_ctrl(27, 0); gte_write_ctrl(28, 0); } while(0)

/* File-local macros from pause.c, specter_land, boxing. */
#define gte_ldOFXY(r0, r1) do { \
    gte_write_ctrl(24, (uint32_t)(r0)); \
    gte_write_ctrl(25, (uint32_t)(r1)); \
} while(0)
#define gte_ldOFX(r0) do { gte_write_ctrl(24, (uint32_t)(r0)); } while(0)
#define gte_ldOFY(r0) do { gte_write_ctrl(25, (uint32_t)(r0)); } while(0)
#define gte_li12(a) do { gte_write_data(8, (uint32_t)(int32_t)(a)); } while(0)
#define gte_ldv0_12() gte_cmd_rtps(1, 0)
#define gte_stsxy_li(a) do { *(int32_t *)(a) = (int32_t)gte_read_data(14); } while(0)
#define gte_stszotz_b800(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_data(7); } while(0)

/* ld_svzyx_m: load three Z halfwords from a ZTrip struct (q->vz, q->vy, q->vx). */
#define ld_svzyx_m(q, a, b, c) do { (a) = (q)->vz; (b) = (q)->vy; (c) = (q)->vx; } while(0)

/* gas_fence: GAS assembler barrier (.set noreorder/.set reorder). No-op on native. */
#define gas_fence() ((void)0)

#endif /* NATIVE_GTE_EXTRA_H */
