/* native_compat.h: portability macros shared by the PS1 build and the native port.
 *
 * Wired into the build by task T03 (include it from include/ctx.h). Until then nothing includes it, so the
 * PS1 build is unaffected by its presence.
 *
 * THE RULE: in the PS1 branch every macro expands to the original expression (extra parentheses at most), so the
 * matched build stays byte-identical. Function pointer types with commas in their parameter list need a typedef
 * before they can be passed to PSX_CALL. Keep this branch free of anything else. Use GNU-style named variadic macros
 * (`args...`): the PS1 compilers are GCC 2.7.2 / 2.8.1 and predate reliable C99 `__VA_ARGS__`.
 *
 * Memory model: docs/ARCHITECTURE.md section 3 and docs/DECISIONS.md ADR-001.
 * T03 picked variant b: game code compiles as C++ natively with PsxPtr<T> for pointer fields.
 */
#ifndef NATIVE_COMPAT_H
#define NATIVE_COMPAT_H

#ifndef APE_NATIVE
/* ------------------------------------------------------------------ PS1 build: identity */
#define PSXPTR(T)               T *
#define PSXFN(ret, params)      ret (*)params
#define PSX_ADDR(a)             ((void *)(a))
#define PSX_LOAD(p)             (p)
#define PSX_STORE(p)            (p)
#define PSX_CALL(T, f, args...) (f)(args)
/* Pointer-to-integer and integer-to-pointer casts. On PS1 these are identity casts (pointers are 32-bit).
 * On native, the intermediate uintptr_t prevents the "cast to smaller type" error on 64-bit hosts. */
#define PTOI(T, p)              ((T)(p))
#define ITOP(T, a)              ((T)(a))

#else
/* ------------------------------------------------------------------ native build */
#include "native/psx_mem.h"
#ifdef __cplusplus
#include "native/psx_ptr.hpp"
#endif

/* A pointer stored in arena memory: a 32-bit PS1 address (C) or PsxPtr<T> (C++). */
#ifdef __cplusplus
#define PSXPTR(T)               PsxPtr<T>
#define PSXFN(ret, params)      psx_addr_t
#else
#define PSXPTR(T)               psx_addr_t
#define PSXFN(ret, params)      psx_addr_t
#endif
/* A literal PS1 address used as a pointer. */
#define PSX_ADDR(a)             psx_to_host((psx_addr_t)(a))
/* Arena handle -> host pointer, and host pointer -> arena handle. */
#define PSX_LOAD(p)             psx_to_host((psx_addr_t)(p))
#define PSX_STORE(p)            psx_from_host((const void *)(p))
/* Call through a PS1 code address held in memory (dispatch table, overlay aware). T is the function pointer
 * type, e.g. PSX_CALL(s32 (*)(void), entry->handler). On PS1 it is the plain call `(f)(args)`. */
#define PSX_CALL(T, f, args...) ((T)psx_dispatch((psx_addr_t)(f)))(args)
/* Behaviour hook into port/src/frontend/hooks.c; returns nonzero when the native feature handled it.
 * Native only: always use it inside #ifdef APE_NATIVE so the PS1 tokens stay untouched. */
#define APE_HOOK(name, args...) ae_hook_##name(args)
/* On native, pointer↔integer casts must preserve the full host width.
 * The game's u32 intermediaries are too narrow on 64-bit, so ignore T. */
#define PTOI(T, p)              ((uintptr_t)(p))
#define ITOP(T, a)              ((T)(uintptr_t)(a))
#endif

#endif /* NATIVE_COMPAT_H */
