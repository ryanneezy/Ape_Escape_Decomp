/* libc.h: native-build override of the Psy-Q libc header.
 * Provides proper C++ prototypes (the PS1 header uses K&R-style declarations).
 * Delegates to the host's standard library. */
#ifndef LIBC_H
#define LIBC_H

#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* bzero and bcopy: macOS/BSD already provide these; on other platforms, supply them. */
#if !defined(__APPLE__) && !defined(__FreeBSD__)
static inline void *bzero(void *s, int n) { return memset(s, 0, (size_t)n); }
static inline void *bcopy(void *src, void *dst, int n) { return memmove(dst, src, (size_t)n); }
#endif

#ifdef __cplusplus
}
#endif

#endif /* LIBC_H */
