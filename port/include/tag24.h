/* tag24.h: native-build override for the game's 24-bit OT-tag macros.
 * On PS1 these use lwl/swl MIPS instructions for 24-bit unaligned access.
 * On native we do the same thing with byte manipulation (little-endian).
 *
 * Address reconstruction: game code stores native pointers in u32 variables
 * (via PTOI), truncating the upper 32 bits. When those u32 values arrive as
 * pointer arguments to getaddr24 / setaddr24, they are zero-extended back
 * to 64 bits and become invalid. _tag24_fixptr restores the missing upper
 * bits from a known base (the Game struct). The base is set once at startup
 * by tag24_set_base(). */
#ifndef NATIVE_TAG24_H
#define NATIVE_TAG24_H

#include <string.h>
#include <stdint.h>

extern uintptr_t _tag24_base;
extern uintptr_t _tag24_lo;
extern uintptr_t _tag24_hi;

static inline void tag24_set_base(const void *game_ptr) {
    _tag24_base = (uintptr_t)game_ptr & ~(uintptr_t)0xFFFFFFFF;
}

static inline void tag24_set_range(const void *lo, const void *hi) {
    _tag24_lo = (uintptr_t)lo;
    _tag24_hi = (uintptr_t)hi;
}

static inline void *_tag24_fixptr(const void *p) {
    uintptr_t a = (uintptr_t)p;
    if (a != 0 && a < (uintptr_t)0x100000000ULL)
        a |= _tag24_base;
    return (void *)a;
}

/* Read the 24-bit address from a P_TAG's first 3 bytes, left-shifted by 8. */
static inline u32 _native_getaddr24(const void *p) {
    const u8 *b = (const u8 *)_tag24_fixptr(p);
    return ((u32)b[2] << 24) | ((u32)b[1] << 16) | ((u32)b[0] << 8);
}

/* Write a left-shifted-by-8 address into a P_TAG's first 3 bytes. */
static inline void _native_setaddr24_impl(void *p, u32 addr) {
    u8 *b = (u8 *)_tag24_fixptr(p);
    b[0] = (u8)(addr >> 8);
    b[1] = (u8)(addr >> 16);
    b[2] = (u8)(addr >> 24);
}
#define _native_setaddr24(p, addr) _native_setaddr24_impl((void*)(p), (addr))

#define getaddr24(p) _native_getaddr24(p)
#define setaddr24(p, addr) _native_setaddr24((void*)(p), (addr))
#define setaddr24m(p, addr) _native_setaddr24((void*)(p), (addr))
extern int _ape_checked_addprim24(void *p, void *ot, const char *file, int line);
#define addPrim24(ot, prim) do { \
    _ape_checked_addprim24((void*)(uintptr_t)(prim), (void*)(ot), __FILE__, __LINE__); \
    u32 _t = getaddr24(ot); setaddr24(ot, (u32)(uintptr_t)(prim) << 8); setaddr24(prim, _t); \
} while(0)
#define addPrim24m(ot, prim) do { \
    _ape_checked_addprim24((void*)(uintptr_t)(prim), (void*)(ot), __FILE__, __LINE__); \
    u32 _t = getaddr24(ot); setaddr24m(ot, (u32)(uintptr_t)(prim) << 8); setaddr24(prim, _t); \
} while(0)

#endif /* NATIVE_TAG24_H */
