/* globals_check.h: debug self-check that C initialisers match the EXE's bytes (T11). */
#ifndef GLOBALS_CHECK_H
#define GLOBALS_CHECK_H

#include "native/psx_mem.h"

#ifdef __cplusplus
extern "C" {
#endif

/* After loading the EXE into the arena, compare every C-defined global's compiled initial
 * value against the arena bytes at the same address. Returns the number of mismatches.
 * Each mismatch is logged to stderr. 0 mismatches = the decomp is fully consistent. */
int globals_selfcheck(void);

#ifdef __cplusplus
}
#endif
#endif /* GLOBALS_CHECK_H */
