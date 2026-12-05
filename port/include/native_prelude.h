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

#endif /* NATIVE_PRELUDE_H */
