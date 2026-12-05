/* libgpu.h: native override wrapper.
 * Includes the original, then redefines OT macros that contain ptr-to-int casts. */
#include "../../include/libgpu.h"

#ifdef APE_NATIVE
#include <stdint.h>
#undef setaddr
#undef getaddr
#undef addPrim
#undef termPrim
#define setaddr(p, _addr) (((P_TAG *)(p))->addr = (u32)(uintptr_t)(_addr))
#define getaddr(p) (u32)(uintptr_t)(((P_TAG *)(p))->addr)
#define addPrim(ot, p) setaddr(p, getaddr(ot)), setaddr(ot, p)
#define termPrim(p) setaddr(p, 0xffffffff)

#endif
