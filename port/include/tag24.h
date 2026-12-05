/* tag24.h: native-build override for the game's 24-bit OT-tag macros.
 * On PS1 these use lwl/swl MIPS instructions for 24-bit unaligned access.
 * On native we do the same thing with byte manipulation (little-endian). */
#ifndef NATIVE_TAG24_H
#define NATIVE_TAG24_H

#include <string.h>

/* Read the 24-bit address from a P_TAG's first 3 bytes, left-shifted by 8.
 * On PS1: lwl loads bytes [addr+2..addr] into the high 24 bits of a register. */
static inline u32 _native_getaddr24(const void *p) {
    const u8 *b = (const u8 *)p;
    return ((u32)b[2] << 24) | ((u32)b[1] << 16) | ((u32)b[0] << 8);
}

/* Write a left-shifted-by-8 address into a P_TAG's first 3 bytes.
 * On PS1: swl stores the high 24 bits of the register into [addr+2..addr]. */
static inline void _native_setaddr24(void *p, u32 addr) {
    u8 *b = (u8 *)p;
    b[0] = (u8)(addr >> 8);
    b[1] = (u8)(addr >> 16);
    b[2] = (u8)(addr >> 24);
}

#define getaddr24(p) _native_getaddr24(p)
#define setaddr24(p, addr) _native_setaddr24((void*)(p), (addr))
#define setaddr24m(p, addr) _native_setaddr24((void*)(p), (addr))
#define addPrim24(ot, prim) do { u32 _t = getaddr24(ot); setaddr24(ot, (u32)(uintptr_t)(prim) << 8); setaddr24(prim, _t); } while(0)
#define addPrim24m(ot, prim) do { u32 _t = getaddr24(ot); setaddr24m(ot, (u32)(uintptr_t)(prim) << 8); setaddr24(prim, _t); } while(0)

#endif /* NATIVE_TAG24_H */
