/* libgpu.h: native override wrapper.
 * Includes the original, then redefines OT macros that contain ptr-to-int casts. */
#include "../../include/libgpu.h"

#ifdef APE_NATIVE
#ifndef PORT_LIBGPU_H_NATIVE
#define PORT_LIBGPU_H_NATIVE
#include <stdint.h>
#undef setaddr
#undef getaddr
#undef addPrim
#undef termPrim
#define setaddr(p, _addr) (((P_TAG *)(p))->addr = (u32)(uintptr_t)(_addr))
#define getaddr(p) (u32)(uintptr_t)(((P_TAG *)(p))->addr)

extern uintptr_t _tag24_lo, _tag24_hi;
extern int _ape_checked_addprim(void *p, void *ot, const char *file, int line);
#define addPrim(ot, p) do { \
    _ape_checked_addprim((void*)(p), (void*)(ot), __FILE__, __LINE__); \
    setaddr(p, getaddr(ot)); setaddr(ot, p); \
} while(0)
#define termPrim(p) setaddr(p, 0xffffffff)

#endif /* PORT_LIBGPU_H_NATIVE */
#endif /* APE_NATIVE */
