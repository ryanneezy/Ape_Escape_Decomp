/* arena.c: allocation of the PSX arena (see port/include/native/psx_mem.h). T11 extends this with the EXE
 * loader, guard pages and the initialiser self-check. */
#include "native/psx_mem.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t *psx_arena;

int psx_arena_init(void) {
    if (psx_arena) return 0;
    /* 4 KB alignment keeps the arena page-aligned for later mprotect guard pages and fast snapshotting. */
    void *p = NULL;
    size_t sz = (PSX_ARENA_SIZE + 4095u) & ~(size_t)4095u;
    if (posix_memalign(&p, 4096, sz) != 0) return -1;
    memset(p, 0, sz);
    psx_arena = (uint8_t *)p;
    return 0;
}

void psx_arena_free(void) {
    free(psx_arena);
    psx_arena = NULL;
}

void psx_bad_address(psx_addr_t a, const char *what) {
    fprintf(stderr, "PSX address fault: %s (address 0x%08X)\n", what, (unsigned)a);
    abort();
}

/* Placeholder until T12 generates the real table. */
__attribute__((weak)) void *psx_dispatch(psx_addr_t code_addr) {
    fprintf(stderr, "psx_dispatch: no dispatch table yet (0x%08X)\n", (unsigned)code_addr);
    abort();
}
