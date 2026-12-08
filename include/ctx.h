// ctx.h: the shared context every function file includes first (the basic integer types and the GTE macros).
// Keep this header C89 and GCC 2.7.2-clean.
//
// GTE / COP2 code: match the TRANSFER FORM in the target, not just the operation.
//
//   mtc2 / mfc2 against a general register  -> gte_ldirv(), gte_stmacv(),
//       gte_ldir1..3(), gte_ReadMac1..3()   (gte_extra.h): the value is
//       already in a register; do NOT take its address
//   lwc2 / swc2 against an offset           -> gte_ldv0(&v), gte_stsv(&v), ...
//       (inline_n.h): these go through memory and emit $12-$14 as scratch
//
// Reaching for the inline_n.h memory macros when the target says mtc2 is the
// single most common way a GTE function fails to match: it spills the arguments
// to the stack and every instruction after that diverges. Reading MAC1-3 usually
// also needs the results pinned to the argument registers; see gte_extra.h.
#ifndef CTX_H
#define CTX_H

#include "inline_n.h"
#include "gte_extra.h"
#include "inline_x.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;
typedef signed short s16;
typedef signed int s32;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;

// offsetof (no <stddef.h> here): a member's byte position, for reaching the struct that holds it
#ifndef offsetof
#define offsetof(T, m) ((u32)&((T *)0)->m)
#endif

/* portability macros for the native build (all identity on PS1; see ADR-001) */
#include "native_compat.h"

/* the game's hand-written 24-bit P_TAG address macros (uses u8/u32 above) */
#include "tag24.h"

/* PSY-Q libgte types (operands of the gte_* macros) */
#ifdef APE_NATIVE
typedef struct {
    s32 vx, vy, vz;
    s32 pad;
} VECTOR;
#else
typedef struct {
    long vx, vy, vz;
    long pad;               // 0x0C Sony's libgte VECTOR layout; GTE stores and whole-VECTOR copies carry it
} VECTOR;
#endif

typedef struct {
    short vx, vy, vz;
    short pad;
} SVECTOR;

typedef struct {
    unsigned char r, g, b, cd;
} CVECTOR;

typedef struct {
    short vx, vy;
} DVECTOR;

#ifdef APE_NATIVE
typedef struct {
    short m[3][3];
    s32 t[3];
} MATRIX;
#else
typedef struct {
    short m[3][3];
    long t[3];
} MATRIX;
#endif

// Small coordinate records (layout facts only): three or two consecutive halfwords / words, read as x, y, z.
// Positions, offsets and directions that the code keeps without SVECTOR's / VECTOR's pad word use these.
typedef struct Vec3s {
    s16 x;                  // 0x0
    s16 y;                  // 0x2
    s16 z;                  // 0x4
} Vec3s;

// The same, read unsigned (the code loads these halfwords zero-extended).
typedef struct Vec3u {
    u16 x;                  // 0x0
    u16 y;                  // 0x2
    u16 z;                  // 0x4
} Vec3u;

typedef struct Vec3i {
    s32 x;                  // 0x0
    s32 y;                  // 0x4
    s32 z;                  // 0x8
} Vec3i;

typedef struct Vec2s {
    s16 x;                  // 0x0
    s16 y;                  // 0x2
} Vec2s;

// Opaque byte blocks (layout facts only): copied whole by a struct assignment, never read by member
// (Bytes4: lwl/lwr, swl/swr when unaligned).
typedef struct Bytes4 {
    u8 b[4];
} Bytes4;

typedef struct Bytes8 {
    u8 b[8];                // 0x0
} Bytes8;

typedef struct Bytes16 {
    u8 b[16];               // 0x0
} Bytes16;

#endif /* CTX_H */
