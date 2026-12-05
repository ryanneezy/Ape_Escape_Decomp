
#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#include "ctx.h"
#include "ski.h"
#include "libc.h"

// name: printed with %s ("ERR - '%s'") when nonzero; no caller sets it (all seven declare this void(void)), so a0 is whatever the caller left there, e.g. an alloc size
void Ski_Fatal_8011F598(s32 name) {
    if (name != 0) {
        printf(D_80100334_errFmt, name);
    }

    *(s16 *)PSX_RAM_PTR(0x801FFFFF) = 0;
}
