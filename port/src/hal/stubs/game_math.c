#include <stdint.h>

extern int32_t Math_Sqrt_800465A4(int32_t x);

int32_t Vec_Length_80046638(int32_t x, int32_t y, int32_t z) {
    /* PS1: gte_ldirv loads into IR1-IR3 (s16), gte_sqr0 (sf=0) squares
       with NO shift, then SquareRoot0 on the sum. */
    int32_t sx = (int32_t)((int64_t)x * x);
    int32_t sy = (int32_t)((int64_t)y * y);
    int32_t sz = (int32_t)((int64_t)z * z);
    return Math_Sqrt_800465A4(sx + sy + sz);
}
