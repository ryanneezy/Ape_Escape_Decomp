/* inline_n.h: Native GTE macro implementations.
 * Maps every gte_* macro to real register loads, stores and commands
 * via the software GTE engine (port/src/hal/gte/gte.h). */
#ifndef NATIVE_INLINE_N_H
#define NATIVE_INLINE_N_H

#include "gte.h"
#include "pgxp.h"
#include <string.h>

/* ================================================================
 * Register load macros (lwc2 / mtc2 / ctc2)
 * ================================================================ */

/* Load V0 (cop2d $0, $1) from an SVECTOR*. */
#define gte_ldv0(r0) do { \
    const short *_p = (const short *)(r0); \
    gte_write_data(0, (uint32_t)(uint16_t)_p[0] | ((uint32_t)(uint16_t)_p[1] << 16)); \
    gte_write_data(1, (uint32_t)(uint16_t)_p[2]); \
} while(0)

#define gte_ldv1(r0) do { \
    const short *_p = (const short *)(r0); \
    gte_write_data(2, (uint32_t)(uint16_t)_p[0] | ((uint32_t)(uint16_t)_p[1] << 16)); \
    gte_write_data(3, (uint32_t)(uint16_t)_p[2]); \
} while(0)

#define gte_ldv2(r0) do { \
    const short *_p = (const short *)(r0); \
    gte_write_data(4, (uint32_t)(uint16_t)_p[0] | ((uint32_t)(uint16_t)_p[1] << 16)); \
    gte_write_data(5, (uint32_t)(uint16_t)_p[2]); \
} while(0)

#define gte_ldv3(r0, r1, r2) do { gte_ldv0(r0); gte_ldv1(r1); gte_ldv2(r2); } while(0)

#define gte_ldv3c(r0) do { \
    const short *_p = (const short *)(r0); \
    gte_write_data(0, (uint32_t)(uint16_t)_p[0] | ((uint32_t)(uint16_t)_p[1] << 16)); \
    gte_write_data(1, (uint32_t)(uint16_t)_p[2] | ((uint32_t)(uint16_t)_p[3] << 16)); \
    gte_write_data(2, (uint32_t)(uint16_t)_p[4] | ((uint32_t)(uint16_t)_p[5] << 16)); \
    gte_write_data(3, (uint32_t)(uint16_t)_p[6] | ((uint32_t)(uint16_t)_p[7] << 16)); \
    gte_write_data(4, (uint32_t)(uint16_t)_p[8] | ((uint32_t)(uint16_t)_p[9] << 16)); \
    gte_write_data(5, (uint32_t)(uint16_t)_p[10] | ((uint32_t)(uint16_t)_p[11] << 16)); \
} while(0)

#define gte_ldv3c_vertc(r0) do { \
    const char *_p = (const char *)(r0); \
    uint32_t _w0, _w1; \
    memcpy(&_w0, _p + 0, 4); memcpy(&_w1, _p + 4, 4); gte_write_data(0, _w0); gte_write_data(1, _w1); \
    memcpy(&_w0, _p + 12, 4); memcpy(&_w1, _p + 16, 4); gte_write_data(2, _w0); gte_write_data(3, _w1); \
    memcpy(&_w0, _p + 24, 4); memcpy(&_w1, _p + 28, 4); gte_write_data(4, _w0); gte_write_data(5, _w1); \
} while(0)

#define gte_ldv01(r0, r1) do { gte_ldv0(r0); gte_ldv1(r1); } while(0)

#define gte_ldv01c(r0) do { \
    const short *_p = (const short *)(r0); \
    gte_write_data(0, (uint32_t)(uint16_t)_p[0] | ((uint32_t)(uint16_t)_p[1] << 16)); \
    gte_write_data(1, (uint32_t)(uint16_t)_p[2] | ((uint32_t)(uint16_t)_p[3] << 16)); \
    gte_write_data(2, (uint32_t)(uint16_t)_p[4] | ((uint32_t)(uint16_t)_p[5] << 16)); \
    gte_write_data(3, (uint32_t)(uint16_t)_p[6]); \
} while(0)

#define gte_ldrgb(r0) do { \
    uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(6, _w); \
} while(0)

#define gte_ldrgb3(r0, r1, r2) do { \
    uint32_t _w; \
    memcpy(&_w, (r0), 4); gte_write_data(20, _w); \
    memcpy(&_w, (r1), 4); gte_write_data(21, _w); \
    memcpy(&_w, (r2), 4); gte_write_data(22, _w); gte_write_data(6, _w); \
} while(0)

#define gte_ldrgb3c(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_data(20, _p[0]); gte_write_data(21, _p[1]); gte_write_data(22, _p[2]); gte_write_data(6, _p[2]); \
} while(0)

#define gte_ldlv0(r0) do { \
    const uint16_t *_p = (const uint16_t *)(r0); \
    uint32_t _lo = _p[0], _hi = _p[2]; \
    gte_write_data(0, _lo | (_hi << 16)); \
    uint32_t _w1; memcpy(&_w1, (const char*)(r0) + 8, 4); gte_write_data(1, _w1); \
} while(0)

#define gte_ldlvl(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_data(9, _p[0]); gte_write_data(10, _p[1]); gte_write_data(11, _p[2]); \
} while(0)

#define gte_ldsv(r0) do { \
    const uint16_t *_p = (const uint16_t *)(r0); \
    gte_write_data(9, (uint32_t)_p[0]); gte_write_data(10, (uint32_t)_p[1]); gte_write_data(11, (uint32_t)_p[2]); \
} while(0)

#define gte_ldbv(r0) do { \
    const uint8_t *_p = (const uint8_t *)(r0); \
    gte_write_data(9, (uint32_t)_p[0]); gte_write_data(10, (uint32_t)_p[1]); \
} while(0)

#define gte_ldcv(r0) do { \
    const uint8_t *_p = (const uint8_t *)(r0); \
    gte_write_data(9, (uint32_t)_p[0]); gte_write_data(10, (uint32_t)_p[1]); gte_write_data(11, (uint32_t)_p[2]); \
} while(0)

#define gte_ldclmv(r0) do { \
    const uint16_t *_p = (const uint16_t *)(r0); \
    gte_write_data(9, (uint32_t)_p[0]); gte_write_data(10, (uint32_t)_p[3]); gte_write_data(11, (uint32_t)_p[6]); \
} while(0)

#define gte_lddp(r0) do { gte_write_data(8, (uint32_t)(r0)); } while(0)

#define gte_ldsxy0(r0) do { gte_write_data(12, (uint32_t)(r0)); } while(0)
#define gte_ldsxy1(r0) do { gte_write_data(13, (uint32_t)(r0)); } while(0)
#define gte_ldsxy2(r0) do { gte_write_data(14, (uint32_t)(r0)); } while(0)

#define gte_ldsxy3(r0, r1, r2) do { \
    gte_write_data(12, (uint32_t)(r0)); \
    gte_write_data(14, (uint32_t)(r2)); \
    gte_write_data(13, (uint32_t)(r1)); \
} while(0)

#define gte_ldsxy3c(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_data(12, _p[0]); gte_write_data(13, _p[1]); gte_write_data(14, _p[2]); \
} while(0)

#define gte_ldsz3(r0, r1, r2) do { \
    gte_write_data(17, (uint32_t)(r0)); \
    gte_write_data(18, (uint32_t)(r1)); \
    gte_write_data(19, (uint32_t)(r2)); \
} while(0)

#define gte_ldsz4(r0, r1, r2, r3) do { \
    gte_write_data(16, (uint32_t)(r0)); \
    gte_write_data(17, (uint32_t)(r1)); \
    gte_write_data(18, (uint32_t)(r2)); \
    gte_write_data(19, (uint32_t)(r3)); \
} while(0)

#define gte_ldopv1(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(0, _p[0]); gte_write_ctrl(2, _p[1]); gte_write_ctrl(4, _p[2]); \
} while(0)

#define gte_ldopv2(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_data(11, _p[2]); gte_write_data(9, _p[0]); gte_write_data(10, _p[1]); \
} while(0)

#define gte_ldlzc(r0) do { gte_write_data(30, (uint32_t)(r0)); } while(0)

#define gte_SetRGBcd(r0) do { \
    uint32_t _w; memcpy(&_w, (r0), 4); gte_write_data(6, _w); \
} while(0)

#define gte_ldbkdir(r0, r1, r2) do { \
    gte_write_ctrl(13, (uint32_t)(r0)); \
    gte_write_ctrl(14, (uint32_t)(r1)); \
    gte_write_ctrl(15, (uint32_t)(r2)); \
} while(0)

#define gte_SetBackColor(r0, r1, r2) do { \
    gte_write_ctrl(13, (uint32_t)((int32_t)(r0) << 4)); \
    gte_write_ctrl(14, (uint32_t)((int32_t)(r1) << 4)); \
    gte_write_ctrl(15, (uint32_t)((int32_t)(r2) << 4)); \
} while(0)

#define gte_ldfcdir(r0, r1, r2) do { \
    gte_write_ctrl(21, (uint32_t)(r0)); \
    gte_write_ctrl(22, (uint32_t)(r1)); \
    gte_write_ctrl(23, (uint32_t)(r2)); \
} while(0)

#define gte_SetFarColor(r0, r1, r2) do { \
    gte_write_ctrl(21, (uint32_t)((int32_t)(r0) << 4)); \
    gte_write_ctrl(22, (uint32_t)((int32_t)(r1) << 4)); \
    gte_write_ctrl(23, (uint32_t)((int32_t)(r2) << 4)); \
} while(0)

#define gte_SetGeomOffset(r0, r1) do { \
    gte_write_ctrl(24, (uint32_t)((int32_t)(r0) << 16)); \
    gte_write_ctrl(25, (uint32_t)((int32_t)(r1) << 16)); \
} while(0)

#define gte_SetGeomScreen(r0) do { gte_write_ctrl(26, (uint32_t)(r0)); } while(0)

#define gte_ldsvrtrow0(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(0, _p[0]); gte_write_ctrl(1, _p[1]); \
} while(0)

#define gte_SetRotMatrix(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(0, _p[0]); gte_write_ctrl(1, _p[1]); \
    gte_write_ctrl(2, _p[2]); gte_write_ctrl(3, _p[3]); gte_write_ctrl(4, _p[4]); \
} while(0)

#define gte_ldsvllrow0(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(8, _p[0]); gte_write_ctrl(9, _p[1]); \
} while(0)

#define gte_SetLightMatrix(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(8, _p[0]); gte_write_ctrl(9, _p[1]); \
    gte_write_ctrl(10, _p[2]); gte_write_ctrl(11, _p[3]); gte_write_ctrl(12, _p[4]); \
} while(0)

#define gte_ldsvlcrow0(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(16, _p[0]); gte_write_ctrl(17, _p[1]); \
} while(0)

#define gte_SetColorMatrix(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(16, _p[0]); gte_write_ctrl(17, _p[1]); \
    gte_write_ctrl(18, _p[2]); gte_write_ctrl(19, _p[3]); gte_write_ctrl(20, _p[4]); \
} while(0)

#define gte_SetTransMatrix(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(5, _p[5]); gte_write_ctrl(6, _p[6]); gte_write_ctrl(7, _p[7]); \
} while(0)

#define gte_ldtr(r0, r1, r2) do { \
    gte_write_ctrl(5, (uint32_t)(r0)); \
    gte_write_ctrl(6, (uint32_t)(r1)); \
    gte_write_ctrl(7, (uint32_t)(r2)); \
} while(0)

#define gte_SetTransVector(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(5, _p[0]); gte_write_ctrl(6, _p[1]); gte_write_ctrl(7, _p[2]); \
} while(0)

#define gte_ld_intpol_uv0(r0) do { \
    const uint8_t *_p = (const uint8_t *)(r0); \
    gte_write_ctrl(21, (uint32_t)_p[0]); gte_write_ctrl(22, (uint32_t)_p[1]); \
} while(0)

#define gte_ld_intpol_uv1(r0) do { \
    const uint8_t *_p = (const uint8_t *)(r0); \
    gte_write_data(9, (uint32_t)_p[0]); gte_write_data(10, (uint32_t)_p[1]); \
} while(0)

#define gte_ld_intpol_bv0(r0) gte_ld_intpol_uv0(r0)
#define gte_ld_intpol_bv1(r0) gte_ld_intpol_uv1(r0)

#define gte_ld_intpol_sv0(r0) do { \
    const int16_t *_p = (const int16_t *)(r0); \
    gte_write_ctrl(21, (uint32_t)(int32_t)_p[0]); \
    gte_write_ctrl(22, (uint32_t)(int32_t)_p[1]); \
    gte_write_ctrl(23, (uint32_t)(int32_t)_p[2]); \
} while(0)

#define gte_ld_intpol_sv1(r0) do { \
    const int16_t *_p = (const int16_t *)(r0); \
    gte_write_data(9, (uint32_t)(int32_t)_p[0]); \
    gte_write_data(10, (uint32_t)(int32_t)_p[1]); \
    gte_write_data(11, (uint32_t)(int32_t)_p[2]); \
} while(0)

#define gte_ldfc(r0) do { \
    const uint32_t *_p = (const uint32_t *)(r0); \
    gte_write_ctrl(21, _p[0]); gte_write_ctrl(22, _p[1]); gte_write_ctrl(23, _p[2]); \
} while(0)

/* ================================================================
 * Register store macros (swc2 / mfc2 / cfc2)
 * ================================================================ */

#define gte_stsxy(r0) do { \
    uint32_t _v = gte_read_data(14); *(int32_t *)(r0) = (int32_t)_v; \
    pgxp_store_from_gte(2, (void *)(r0), _v); \
} while(0)
#define gte_stsxy0(r0) do { \
    uint32_t _v = gte_read_data(12); *(int32_t *)(r0) = (int32_t)_v; \
    pgxp_store_from_gte(0, (void *)(r0), _v); \
} while(0)
#define gte_stsxy1(r0) do { \
    uint32_t _v = gte_read_data(13); *(int32_t *)(r0) = (int32_t)_v; \
    pgxp_store_from_gte(1, (void *)(r0), _v); \
} while(0)
#define gte_stsxy2(r0) do { \
    uint32_t _v = gte_read_data(14); *(int32_t *)(r0) = (int32_t)_v; \
    pgxp_store_from_gte(2, (void *)(r0), _v); \
} while(0)

#define gte_stsxy01(r0, r1) do { \
    uint32_t _v0 = gte_read_data(12); *(int32_t *)(r0) = (int32_t)_v0; \
    pgxp_store_from_gte(0, (void *)(r0), _v0); \
    uint32_t _v1 = gte_read_data(13); *(int32_t *)(r1) = (int32_t)_v1; \
    pgxp_store_from_gte(1, (void *)(r1), _v1); \
} while(0)

#define gte_stsxy01c(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_data(12); pgxp_store_from_gte(0, &_p[0], _p[0]); \
    _p[1] = gte_read_data(13); pgxp_store_from_gte(1, &_p[1], _p[1]); \
} while(0)

#define gte_stsxy3(r0, r1, r2) do { \
    uint32_t _v0 = gte_read_data(12); *(int32_t *)(r0) = (int32_t)_v0; \
    pgxp_store_from_gte(0, (void *)(r0), _v0); \
    uint32_t _v1 = gte_read_data(13); *(int32_t *)(r1) = (int32_t)_v1; \
    pgxp_store_from_gte(1, (void *)(r1), _v1); \
    uint32_t _v2 = gte_read_data(14); *(int32_t *)(r2) = (int32_t)_v2; \
    pgxp_store_from_gte(2, (void *)(r2), _v2); \
} while(0)

#define gte_stsxy3c(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_data(12); pgxp_store_from_gte(0, &_p[0], _p[0]); \
    _p[1] = gte_read_data(13); pgxp_store_from_gte(1, &_p[1], _p[1]); \
    _p[2] = gte_read_data(14); pgxp_store_from_gte(2, &_p[2], _p[2]); \
} while(0)

/* SXY store into primitive structs — offsets must match PS1 swc2 instructions.
 * Each primitive type interleaves colour/UV/XY fields differently. */
#define gte_stsxy3_f3(r0) do { \
    uint8_t *_b = (uint8_t *)(r0); \
    *(uint32_t *)(_b+8)  = gte_read_data(12); pgxp_store_from_gte(0, (uint32_t*)(_b+8),  *(uint32_t*)(_b+8)); \
    *(uint32_t *)(_b+12) = gte_read_data(13); pgxp_store_from_gte(1, (uint32_t*)(_b+12), *(uint32_t*)(_b+12)); \
    *(uint32_t *)(_b+16) = gte_read_data(14); pgxp_store_from_gte(2, (uint32_t*)(_b+16), *(uint32_t*)(_b+16)); \
} while(0)

#define gte_stsxy3_f4(r0) gte_stsxy3_f3(r0)

#define gte_stsxy3_g3(r0) do { \
    uint8_t *_b = (uint8_t *)(r0); \
    *(uint32_t *)(_b+8)  = gte_read_data(12); pgxp_store_from_gte(0, (uint32_t*)(_b+8),  *(uint32_t*)(_b+8)); \
    *(uint32_t *)(_b+16) = gte_read_data(13); pgxp_store_from_gte(1, (uint32_t*)(_b+16), *(uint32_t*)(_b+16)); \
    *(uint32_t *)(_b+24) = gte_read_data(14); pgxp_store_from_gte(2, (uint32_t*)(_b+24), *(uint32_t*)(_b+24)); \
} while(0)

#define gte_stsxy3_g4(r0) gte_stsxy3_g3(r0)

#define gte_stsxy3_ft3(r0) do { \
    uint8_t *_b = (uint8_t *)(r0); \
    *(uint32_t *)(_b+8)  = gte_read_data(12); pgxp_store_from_gte(0, (uint32_t*)(_b+8),  *(uint32_t*)(_b+8)); \
    *(uint32_t *)(_b+16) = gte_read_data(13); pgxp_store_from_gte(1, (uint32_t*)(_b+16), *(uint32_t*)(_b+16)); \
    *(uint32_t *)(_b+24) = gte_read_data(14); pgxp_store_from_gte(2, (uint32_t*)(_b+24), *(uint32_t*)(_b+24)); \
} while(0)

#define gte_stsxy3_ft4(r0) gte_stsxy3_ft3(r0)

#define gte_stsxy3_gt3(r0) do { \
    uint8_t *_b = (uint8_t *)(r0); \
    *(uint32_t *)(_b+8)  = gte_read_data(12); pgxp_store_from_gte(0, (uint32_t*)(_b+8),  *(uint32_t*)(_b+8)); \
    *(uint32_t *)(_b+20) = gte_read_data(13); pgxp_store_from_gte(1, (uint32_t*)(_b+20), *(uint32_t*)(_b+20)); \
    *(uint32_t *)(_b+32) = gte_read_data(14); pgxp_store_from_gte(2, (uint32_t*)(_b+32), *(uint32_t*)(_b+32)); \
} while(0)

#define gte_stsxy3_gt4(r0) gte_stsxy3_gt3(r0)

#define gte_stsz(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_data(19); } while(0)

#define gte_stsz3(r0, r1, r2) do { \
    *(int32_t *)(r0) = (int32_t)gte_read_data(17); \
    *(int32_t *)(r1) = (int32_t)gte_read_data(18); \
    *(int32_t *)(r2) = (int32_t)gte_read_data(19); \
} while(0)

#define gte_stsz3c(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_data(17); _p[1] = gte_read_data(18); _p[2] = gte_read_data(19); \
} while(0)

#define gte_stsz4(r0, r1, r2, r3) do { \
    *(int32_t *)(r0) = (int32_t)gte_read_data(16); \
    *(int32_t *)(r1) = (int32_t)gte_read_data(17); \
    *(int32_t *)(r2) = (int32_t)gte_read_data(18); \
    *(int32_t *)(r3) = (int32_t)gte_read_data(19); \
} while(0)

#define gte_stsz4c(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_data(16); _p[1] = gte_read_data(17); _p[2] = gte_read_data(18); _p[3] = gte_read_data(19); \
} while(0)

#define gte_stszotz(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_data(7); } while(0)

#define gte_stotz(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_data(7); } while(0)
#define gte_stopz(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_data(24); } while(0)

#define gte_strgb(r0) do { *(uint32_t *)(r0) = gte_read_data(22); } while(0)

#define gte_strgb3(r0, r1, r2) do { \
    *(uint32_t *)(r0) = gte_read_data(20); \
    *(uint32_t *)(r1) = gte_read_data(21); \
    *(uint32_t *)(r2) = gte_read_data(22); \
} while(0)

/* RGB store into primitive structs — offsets match PS1 swc2 instructions. */
#define gte_strgb3_g3(r0) do { \
    uint8_t *_b = (uint8_t *)(r0); \
    *(uint32_t *)(_b+4)  = gte_read_data(20); \
    *(uint32_t *)(_b+12) = gte_read_data(21); \
    *(uint32_t *)(_b+20) = gte_read_data(22); \
} while(0)

#define gte_strgb3_g4(r0) gte_strgb3_g3(r0)

#define gte_strgb3_gt3(r0) do { \
    uint8_t *_b = (uint8_t *)(r0); \
    *(uint32_t *)(_b+4)  = gte_read_data(20); \
    *(uint32_t *)(_b+16) = gte_read_data(21); \
    *(uint32_t *)(_b+28) = gte_read_data(22); \
} while(0)

#define gte_strgb3_gt4(r0) gte_strgb3_gt3(r0)

#define gte_stflg(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_ctrl(31); } while(0)
#define gte_stflg_4(r0) gte_stflg(r0)

#define gte_stdp(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_data(8); } while(0)

#define gte_stlvl(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_data(9); _p[1] = gte_read_data(10); _p[2] = gte_read_data(11); \
} while(0)

#define gte_stlvnl(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_data(25); _p[1] = gte_read_data(26); _p[2] = gte_read_data(27); \
} while(0)
#define gte_stlvnl0(r0) do { *(uint32_t *)(r0) = gte_read_data(25); } while(0)
#define gte_stlvnl1(r0) do { *(uint32_t *)(r0) = gte_read_data(26); } while(0)
#define gte_stlvnl2(r0) do { *(uint32_t *)(r0) = gte_read_data(27); } while(0)

#define gte_stlzc(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_data(31); } while(0)

#define gte_stsv(r0) do { \
    uint16_t *_p = (uint16_t *)(r0); \
    _p[0] = (uint16_t)gte_read_data(9); _p[1] = (uint16_t)gte_read_data(10); _p[2] = (uint16_t)gte_read_data(11); \
} while(0)

#define gte_stbv(r0) do { \
    uint8_t *_p = (uint8_t *)(r0); \
    _p[0] = (uint8_t)gte_read_data(9); _p[1] = (uint8_t)gte_read_data(10); \
} while(0)

#define gte_stcv(r0) do { \
    uint8_t *_p = (uint8_t *)(r0); \
    _p[0] = (uint8_t)gte_read_data(9); _p[1] = (uint8_t)gte_read_data(10); _p[2] = (uint8_t)gte_read_data(11); \
} while(0)

#define gte_stclmv(r0) do { \
    uint16_t *_p = (uint16_t *)(r0); \
    _p[0] = (uint16_t)gte_read_data(9); _p[3] = (uint16_t)gte_read_data(10); _p[6] = (uint16_t)gte_read_data(11); \
} while(0)

#define gte_stfc(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_ctrl(21); _p[1] = gte_read_ctrl(22); _p[2] = gte_read_ctrl(23); \
} while(0)

#define gte_sttr(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_ctrl(5); _p[1] = gte_read_ctrl(6); _p[2] = gte_read_ctrl(7); \
} while(0)

/* ================================================================
 * ReadMatrix macros
 * ================================================================ */

#define gte_ReadRotMatrix(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_ctrl(0); _p[1] = gte_read_ctrl(1); _p[2] = gte_read_ctrl(2); \
    _p[3] = gte_read_ctrl(3); _p[4] = gte_read_ctrl(4); \
} while(0)

#define gte_ReadLightMatrix(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_ctrl(8); _p[1] = gte_read_ctrl(9); _p[2] = gte_read_ctrl(10); \
    _p[3] = gte_read_ctrl(11); _p[4] = gte_read_ctrl(12); \
} while(0)

#define gte_ReadColorMatrix(r0) do { \
    uint32_t *_p = (uint32_t *)(r0); \
    _p[0] = gte_read_ctrl(16); _p[1] = gte_read_ctrl(17); _p[2] = gte_read_ctrl(18); \
    _p[3] = gte_read_ctrl(19); _p[4] = gte_read_ctrl(20); \
} while(0)

#define gte_ReadGeomOffset(r0, r1) do { \
    *(int32_t *)(r0) = (int32_t)(gte_read_ctrl(24) >> 16); \
    *(int32_t *)(r1) = (int32_t)(gte_read_ctrl(25) >> 16); \
} while(0)

#define gte_ReadGeomScreen(r0) do { *(int32_t *)(r0) = (int32_t)gte_read_ctrl(26); } while(0)

/* ================================================================
 * GTE command macros
 * ================================================================ */

#define gte_rtps()     gte_cmd_rtps(1, 0)
#define gte_rtps_b()   gte_cmd_rtps(1, 0)
#define gte_rtpt()     gte_cmd_rtpt(1, 0)
#define gte_rtpt_b()   gte_cmd_rtpt(1, 0)
#define gte_nclip()    gte_cmd_nclip()
#define gte_nclip_b()  gte_cmd_nclip()
#define gte_avsz3()    gte_cmd_avsz3()
#define gte_avsz3_b()  gte_cmd_avsz3()
#define gte_avsz4()    gte_cmd_avsz4()
#define gte_avsz4_b()  gte_cmd_avsz4()
#define gte_ncds()     gte_cmd_ncds(1, 0)
#define gte_ncds_b()   gte_cmd_ncds(1, 0)
#define gte_ncdt()     gte_cmd_ncdt(1, 0)
#define gte_ncdt_b()   gte_cmd_ncdt(1, 0)
#define gte_nccs()     gte_cmd_nccs(1, 0)
#define gte_nccs_b()   gte_cmd_nccs(1, 0)
#define gte_ncct()     gte_cmd_nccs(1, 0)  /* NCCT = NCCS triple; TODO: wire to ncct if exists */
#define gte_ncct_b()   gte_cmd_nccs(1, 0)
#define gte_ncs()      gte_cmd_ncs(1, 0)
#define gte_ncs_b()    gte_cmd_ncs(1, 0)
#define gte_nct()      gte_cmd_nct(1, 0)
#define gte_nct_b()    gte_cmd_nct(1, 0)
#define gte_dpcs()     gte_cmd_dpcs(1, 0)
#define gte_dpcs_b()   gte_cmd_dpcs(1, 0)
#define gte_dpct()     gte_cmd_dpct(1, 0)
#define gte_dpct_b()   gte_cmd_dpct(1, 0)
#define gte_dpcl()     gte_cmd_dpcl(1, 0)
#define gte_dpcl_b()   gte_cmd_dpcl(1, 0)
#define gte_intpl()    gte_cmd_intpl(1, 0)
#define gte_intpl_b()  gte_cmd_intpl(1, 0)
#define gte_sqr0()     gte_cmd_sqr(0)
#define gte_sqr0_b()   gte_cmd_sqr(0)
#define gte_sqr12()    gte_cmd_sqr(1)
#define gte_sqr12_b()  gte_cmd_sqr(1)
#define gte_op0()      gte_cmd_op(0, 0)
#define gte_op0_b()    gte_cmd_op(0, 0)
#define gte_op12()     gte_cmd_op(1, 0)
#define gte_op12_b()   gte_cmd_op(1, 0)
#define gte_gpf0()     gte_cmd_gpf(0, 0)
#define gte_gpf0_b()   gte_cmd_gpf(0, 0)
#define gte_gpf12()    gte_cmd_gpf(1, 0)
#define gte_gpf12_b()  gte_cmd_gpf(1, 0)
#define gte_gpl0()     gte_cmd_gpl(0, 0)
#define gte_gpl0_b()   gte_cmd_gpl(0, 0)
#define gte_gpl12()    gte_cmd_gpl(1, 0)
#define gte_gpl12_b()  gte_cmd_gpl(1, 0)
#define gte_cc()       gte_cmd_cc(1, 0)
#define gte_cc_b()     gte_cmd_cc(1, 0)
#define gte_cdp()      gte_cmd_cdp(1, 0)
#define gte_cdp_b()    gte_cmd_cdp(1, 0)

/* MVMVA with explicit params. */
#define gte_mvmva(sf, mx, v, cv, lm) gte_cmd_mvmva(sf, mx, v, cv, lm)
#define gte_mvmva_b(sf, mx, v, cv, lm) gte_cmd_mvmva(sf, mx, v, cv, lm)
#define gte_mvmva_core(r0) gte_execute(r0)
#define gte_mvmva_core_b(r0) gte_execute(r0)

/* Rotation-only variants (MVMVA with specific matrix/vector/cv selections). */
/* RT: rotation matrix * V0 + translation (sf=1,mx=0,v=0,cv=0) */
#define gte_rt()   gte_cmd_mvmva(1, 0, 0, 0, 0)
#define gte_rt_b() gte_cmd_mvmva(1, 0, 0, 0, 0)

/* RTVn: rotation matrix * Vn + translation */
#define gte_rtv0()     gte_cmd_mvmva(1, 0, 0, 0, 0)
#define gte_rtv0_b()   gte_cmd_mvmva(1, 0, 0, 0, 0)
#define gte_rtv1()     gte_cmd_mvmva(1, 0, 1, 0, 0)
#define gte_rtv1_b()   gte_cmd_mvmva(1, 0, 1, 0, 0)
#define gte_rtv2()     gte_cmd_mvmva(1, 0, 2, 0, 0)
#define gte_rtv2_b()   gte_cmd_mvmva(1, 0, 2, 0, 0)

/* RTVnTR: rotation * Vn + translation */
#define gte_rtv0tr()   gte_cmd_mvmva(1, 0, 0, 0, 0)
#define gte_rtv0tr_b() gte_cmd_mvmva(1, 0, 0, 0, 0)
#define gte_rtv1tr()   gte_cmd_mvmva(1, 0, 1, 0, 0)
#define gte_rtv1tr_b() gte_cmd_mvmva(1, 0, 1, 0, 0)
#define gte_rtv2tr()   gte_cmd_mvmva(1, 0, 2, 0, 0)
#define gte_rtv2tr_b() gte_cmd_mvmva(1, 0, 2, 0, 0)

/* RTVnBK: rotation * Vn + BK */
#define gte_rtv0bk()   gte_cmd_mvmva(1, 0, 0, 1, 0)
#define gte_rtv0bk_b() gte_cmd_mvmva(1, 0, 0, 1, 0)
#define gte_rtv1bk()   gte_cmd_mvmva(1, 0, 1, 1, 0)
#define gte_rtv1bk_b() gte_cmd_mvmva(1, 0, 1, 1, 0)
#define gte_rtv2bk()   gte_cmd_mvmva(1, 0, 2, 1, 0)
#define gte_rtv2bk_b() gte_cmd_mvmva(1, 0, 2, 1, 0)

/* RTIR: rotation * IR + zero */
#define gte_rtir()     gte_cmd_mvmva(1, 0, 3, 3, 0)
#define gte_rtir_b()   gte_cmd_mvmva(1, 0, 3, 3, 0)
#define gte_rtir_sf0()   gte_cmd_mvmva(0, 0, 3, 3, 0)
#define gte_rtir_sf0_b() gte_cmd_mvmva(0, 0, 3, 3, 0)
#define gte_rtirbk()   gte_cmd_mvmva(1, 0, 3, 1, 0)
#define gte_rtirbk_b() gte_cmd_mvmva(1, 0, 3, 1, 0)
#define gte_rtirtr()   gte_cmd_mvmva(1, 0, 3, 0, 0)
#define gte_rtirtr_b() gte_cmd_mvmva(1, 0, 3, 0, 0)

/* Light matrix variants. */
#define gte_ll()       gte_cmd_mvmva(1, 1, 0, 3, 0)
#define gte_ll_b()     gte_cmd_mvmva(1, 1, 0, 3, 0)
#define gte_llv0()     gte_cmd_mvmva(1, 1, 0, 3, 0)
#define gte_llv0_b()   gte_cmd_mvmva(1, 1, 0, 3, 0)
#define gte_llv1()     gte_cmd_mvmva(1, 1, 1, 3, 0)
#define gte_llv1_b()   gte_cmd_mvmva(1, 1, 1, 3, 0)
#define gte_llv2()     gte_cmd_mvmva(1, 1, 2, 3, 0)
#define gte_llv2_b()   gte_cmd_mvmva(1, 1, 2, 3, 0)
#define gte_llv0tr()   gte_cmd_mvmva(1, 1, 0, 0, 0)
#define gte_llv0tr_b() gte_cmd_mvmva(1, 1, 0, 0, 0)
#define gte_llv1tr()   gte_cmd_mvmva(1, 1, 1, 0, 0)
#define gte_llv1tr_b() gte_cmd_mvmva(1, 1, 1, 0, 0)
#define gte_llv2tr()   gte_cmd_mvmva(1, 1, 2, 0, 0)
#define gte_llv2tr_b() gte_cmd_mvmva(1, 1, 2, 0, 0)
#define gte_llv0bk()   gte_cmd_mvmva(1, 1, 0, 1, 0)
#define gte_llv0bk_b() gte_cmd_mvmva(1, 1, 0, 1, 0)
#define gte_llv1bk()   gte_cmd_mvmva(1, 1, 1, 1, 0)
#define gte_llv1bk_b() gte_cmd_mvmva(1, 1, 1, 1, 0)
#define gte_llv2bk()   gte_cmd_mvmva(1, 1, 2, 1, 0)
#define gte_llv2bk_b() gte_cmd_mvmva(1, 1, 2, 1, 0)
#define gte_llir()     gte_cmd_mvmva(1, 1, 3, 3, 0)
#define gte_llir_b()   gte_cmd_mvmva(1, 1, 3, 3, 0)
#define gte_llirbk()   gte_cmd_mvmva(1, 1, 3, 1, 0)
#define gte_llirbk_b() gte_cmd_mvmva(1, 1, 3, 1, 0)
#define gte_llirtr()   gte_cmd_mvmva(1, 1, 3, 0, 0)
#define gte_llirtr_b() gte_cmd_mvmva(1, 1, 3, 0, 0)

/* Color matrix variants. */
#define gte_lc()       gte_cmd_mvmva(1, 2, 0, 3, 0)
#define gte_lc_b()     gte_cmd_mvmva(1, 2, 0, 3, 0)
#define gte_lcv0()     gte_cmd_mvmva(1, 2, 0, 3, 0)
#define gte_lcv0_b()   gte_cmd_mvmva(1, 2, 0, 3, 0)
#define gte_lcv1()     gte_cmd_mvmva(1, 2, 1, 3, 0)
#define gte_lcv1_b()   gte_cmd_mvmva(1, 2, 1, 3, 0)
#define gte_lcv2()     gte_cmd_mvmva(1, 2, 2, 3, 0)
#define gte_lcv2_b()   gte_cmd_mvmva(1, 2, 2, 3, 0)
#define gte_lcv0tr()   gte_cmd_mvmva(1, 2, 0, 0, 0)
#define gte_lcv0tr_b() gte_cmd_mvmva(1, 2, 0, 0, 0)
#define gte_lcv1tr()   gte_cmd_mvmva(1, 2, 1, 0, 0)
#define gte_lcv1tr_b() gte_cmd_mvmva(1, 2, 1, 0, 0)
#define gte_lcv2tr()   gte_cmd_mvmva(1, 2, 2, 0, 0)
#define gte_lcv2tr_b() gte_cmd_mvmva(1, 2, 2, 0, 0)
#define gte_lcv0bk()   gte_cmd_mvmva(1, 2, 0, 1, 0)
#define gte_lcv0bk_b() gte_cmd_mvmva(1, 2, 0, 1, 0)
#define gte_lcv1bk()   gte_cmd_mvmva(1, 2, 1, 1, 0)
#define gte_lcv1bk_b() gte_cmd_mvmva(1, 2, 1, 1, 0)
#define gte_lcv2bk()   gte_cmd_mvmva(1, 2, 2, 1, 0)
#define gte_lcv2bk_b() gte_cmd_mvmva(1, 2, 2, 1, 0)
#define gte_lcir()     gte_cmd_mvmva(1, 2, 3, 3, 0)
#define gte_lcir_b()   gte_cmd_mvmva(1, 2, 3, 3, 0)
#define gte_lcirbk()   gte_cmd_mvmva(1, 2, 3, 1, 0)
#define gte_lcirbk_b() gte_cmd_mvmva(1, 2, 3, 1, 0)
#define gte_lcirtr()   gte_cmd_mvmva(1, 2, 3, 0, 0)
#define gte_lcirtr_b() gte_cmd_mvmva(1, 2, 3, 0, 0)

/* Misc. */
#define gte_mvlvtr()   gte_cmd_mvmva(1, 0, 3, 0, 0)  /* rotation * IR + tr */
#define gte_nop()      ((void)0)

/* Add/Sub DVECTOR (D register pairs) — used for 2D coordinate manipulation. */
#define gte_adddvd(r0, r1, r2) do { \
    const int16_t *_a = (const int16_t *)(r1), *_b = (const int16_t *)(r2); \
    int16_t *_c = (int16_t *)(r0); \
    _c[0] = _a[0] + _b[0]; _c[1] = _a[1] + _b[1]; \
} while(0)

#define gte_adddvl(r0, r1, r2) do { \
    const int32_t *_a = (const int32_t *)(r1), *_b = (const int32_t *)(r2); \
    int32_t *_c = (int32_t *)(r0); \
    _c[0] = _a[0] + _b[0]; _c[1] = _a[1] + _b[1]; \
} while(0)

#define gte_subdvd(r0, r1, r2) do { \
    const int16_t *_a = (const int16_t *)(r1), *_b = (const int16_t *)(r2); \
    int16_t *_c = (int16_t *)(r0); \
    _c[0] = _a[0] - _b[0]; _c[1] = _a[1] - _b[1]; \
} while(0)

#define gte_subdvl(r0, r1, r2) do { \
    const int32_t *_a = (const int32_t *)(r1), *_b = (const int32_t *)(r2); \
    int32_t *_c = (int32_t *)(r0); \
    _c[0] = _a[0] - _b[0]; _c[1] = _a[1] - _b[1]; \
} while(0)

/* FlipRotMatrixX: negate cop2c[0] (R11R12) and cop2c[1] (R13R21) — both halves each. */
#define gte_FlipRotMatrixX() do { \
    uint32_t w0 = gte.c[0]; \
    int16_t lo0 = (int16_t)(w0 & 0xFFFF), hi0 = (int16_t)(w0 >> 16); \
    gte.c[0] = (uint32_t)(uint16_t)(-lo0) | ((uint32_t)(uint16_t)(-hi0) << 16); \
    uint32_t w1 = gte.c[1]; \
    int16_t lo1 = (int16_t)(w1 & 0xFFFF), hi1 = (int16_t)(w1 >> 16); \
    gte.c[1] = (uint32_t)(uint16_t)(-lo1) | ((uint32_t)(uint16_t)(-hi1) << 16); \
} while(0)

/* FlipTRX: negate TRX. */
#define gte_FlipTRX() do { gte.c[5] = -gte.c[5]; } while(0)

/* Load/store helpers for SVECTOR ops. */
#define gte_ldopv1SV(r0) gte_ldopv1(r0)
#define gte_ldopv2SV(r0) gte_ldopv2(r0)
#define gte_ldv0_m(r0) gte_ldv0(r0)
#define gte_ldv01_m(r0, r1) gte_ldv01(r0, r1)
#define gte_ldv2_m(r0) gte_ldv2(r0)
#define gte_ldv3_m(r0, r1, r2) gte_ldv3(r0, r1, r2)
#define gte_ldv0_t0(r0) gte_ldv0(r0)

#endif /* NATIVE_INLINE_N_H */
