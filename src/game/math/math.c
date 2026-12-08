// math.c: small math helpers: the XZ angle of a direction, an identity matrix, a step toward a target value or
// position, an integer square root and a vector length, 0x80046360-0x80046688, Math_AngleXZ .. Vec_Length in
// address order. One of the developers' original files, recovered from the link layout: nop padding closes its
// text on both sides (1 word after room_area.c's Room_AreaMaskAt_8004628C, 2 before Camera_LookAt_80046690). None of
// its functions use rodata or data, so nothing else marks its edges. Its last function, func_80046638 (Vec_Length) at
// 0x80046638, stays its own file: a frozen legacy source, tools/data/legacy_asm.json. The file name is ours, from the
// Math_ prefix; no string names it.
#include "ctx.h"
#include "matrix.h"
#include "libgte.h"

#ifndef APE_NATIVE
#define gte_ReadLzcr( r0 ) __asm__ volatile ( \
        "mfc2   %0, $31"                      \
        : "=r"( r0 ) )
#endif

// Angle of direction (dx, dz) via ratan2(dz, dx), -0x800..0x800 (0x1000 = full
// turn, not normalised); when dz is 0: 0 for dx >= 0, 0x800 for dx < 0.
s32 Math_AngleXZ_80046360(s32 dx, s32 dz) {
    s32 ret;

    if (dz != 0) {
        ret = ratan2(dz, dx);
    } else {
        ret = (dx >> 31) & 0x800;
    }

    return ret;
}

// Sets a MATRIX to identity (diagonal 0x1000 = 1.0) with zero translation.
void Matrix_Identity_8004639C(void *m) {
    int *p = (int *)m;
    p[5] = 0;
    p[6] = 0;
    p[7] = 0;
    p[1] = 0;
    p[3] = 0;
    p[0] = 0x1000;
    p[2] = 0x1000;
    p[4] = 0x1000;
}

s32 Math_StepToward_800463C4(s32 cur, s32 target, s32 step) {
    s32 diff = cur - target;

    if (diff == 0) {
        return cur;
    }

    if (diff >= step) {
        return cur - step;
    }

    if (diff <= -step) {
        return cur + step;
    }

    return target;
}

void Vec_MoveToward_80046404(Vec3s *pos, Vec3s *target, s32 step) {
    s32 dx;
    s32 dy;
    s32 dz;
    s32 len;

    dx = target->x - pos->x;
    dy = target->y - pos->y;
    dz = target->z - pos->z;
    len = Vec_Length_80046638(dx, dy, dz);
    if (step >= len) {
        pos->x = target->x;
        pos->y = target->y;
        pos->z = target->z;
        return;
    }

    pos->x += (dx * step) / len;
    pos->y += (dy * step) / len;
    pos->z += (dz * step) / len;
}

s32 Math_Sqrt_800465A4(s32 x) {
#ifdef APE_NATIVE
    if (x <= 0) return 0;
    u32 u = (u32)x;
    u32 root = 0, bit = 1u << 30;
    while (bit > u) bit >>= 2;
    while (bit) {
        if (u >= root + bit) { u -= root + bit; root = (root >> 1) + bit; }
        else { root >>= 1; }
        bit >>= 2;
    }
    if (u > root) root++;
    return (s32)root;
#else
    s32 root, rem, n, i, t;

    if (x <= 0) return 0;
    gte_ldlzc(x);
    root = 0;
    rem = root;
    gte_ReadLzcr(n);
    i = 1;
    n = (33 - n) >> i;
    for (; i <= n + 1; i++) {
        root <<= 1;
        { s32 b = (x >> ((n - i) << 1)) & 3; rem = (rem << 2) + b; }
        t = (root << 1) + 1;
        if (rem >= t) { rem -= t; root++; }
    }

    return (root >> 1) + (root & 1);
#endif
}
