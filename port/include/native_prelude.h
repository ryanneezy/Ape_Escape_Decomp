/* native_prelude.h: force-included before every game .c file compiled as C++ natively.
 * Added via -include in CMakeLists.txt (not #included from any game file).
 * Fixes C→C++ issues that cannot be handled by per-header overrides alone. */
#ifndef NATIVE_PRELUDE_H
#define NATIVE_PRELUDE_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

/* ELF section attributes: Mach-O requires "segment,section" syntax. */
#define section(x) section("__DATA," x)

/* ctx.h defines offsetof as ((u32)&((T*)0)->m) which is a ptr-to-int cast error on 64-bit.
 * Pre-define offsetof using the compiler builtin so ctx.h's #ifndef offsetof skips it. */
#ifndef offsetof
#define offsetof(T, m) __builtin_offsetof(T, m)
#endif

/* The game's string constants are u8[] (unsigned char). C++ won't implicitly convert
 * unsigned char* to const char* for printf. Provide an overload. */
#ifdef __cplusplus
#include <cstdio>
#include <cstdarg>
static inline int printf(const unsigned char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vprintf(reinterpret_cast<const char *>(fmt), ap);
    va_end(ap);
    return r;
}
#endif

/* PS1 I/O register addresses (0x1F801xxx) can't be memory-mapped on the host.
 * PSX_IO(addr) redirects them to a dummy buffer. On PS1, PSX_IO is the identity. */
extern uint8_t psx_io_sink[];
#define PSX_IO(addr) ((void *)(psx_io_sink + ((addr) - 0x1F800000)))

/* PS1 RAM addresses (0x80xxxxxx KSEG0) cast to pointers must go through the arena. */
#include "native/psx_mem.h"
#define PSX_RAM_PTR(addr) (psx_to_host((psx_addr_t)(addr)))

/* PS1 scratchpad (0x1F800000): game code casts this literal to a pointer.
 * On native, redirect to the arena's scratchpad region via psx_scratchpad. */
#define PSX_SCRATCH(type) ((type *)psx_scratchpad)

#endif /* NATIVE_PRELUDE_H */
