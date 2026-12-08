/* arena.c: PSX arena with guard pages (T11). */
#include "native/psx_mem.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef NDEBUG
#include <sys/mman.h>
#include <unistd.h>
#endif

uint8_t *psx_arena;
uint8_t *psx_scratchpad;

#ifndef NDEBUG
static void *guard_alloc;
static size_t guard_total;
#endif

uint8_t psx_io_sink[PSX_IO_SIZE];

int psx_arena_init(void) {
    if (psx_arena) return 0;

    size_t page = 4096;
#ifndef NDEBUG
    long ps = sysconf(_SC_PAGESIZE);
    if (ps > 0) page = (size_t)ps;
#endif

    size_t arena_sz = (PSX_ARENA_SIZE + page - 1) & ~(page - 1);

#ifndef NDEBUG
    size_t total = page + arena_sz + page;
    void *base = mmap(NULL, total, PROT_READ | PROT_WRITE,
                      MAP_ANON | MAP_PRIVATE, -1, 0);
    if (base == MAP_FAILED) return -1;
    mprotect(base, page, PROT_NONE);
    mprotect((uint8_t *)base + page + arena_sz, page, PROT_NONE);
    psx_arena = (uint8_t *)base + page;
    memset(psx_arena, 0, arena_sz);
    guard_alloc = base;
    guard_total = total;
#else
    void *p = NULL;
    if (posix_memalign(&p, page, arena_sz) != 0) return -1;
    memset(p, 0, arena_sz);
    psx_arena = (uint8_t *)p;
#endif

    psx_scratchpad = psx_arena + PSX_ARENA_SCRATCH_OFF;

    return 0;
}

void psx_arena_free(void) {
#ifndef NDEBUG
    if (guard_alloc) {
        munmap(guard_alloc, guard_total);
        guard_alloc = NULL;
    }
#else
    free(psx_arena);
#endif
    psx_arena = NULL;
    psx_scratchpad = NULL;
}

void psx_bad_address(psx_addr_t a, const char *what) {
    fprintf(stderr, "PSX address fault: %s (address 0x%08X)\n", what, (unsigned)a);
    abort();
}

__attribute__((weak)) void psx_arena_fixup_scratchpad_globals(void) {
    /* weak no-op; ape_core provides the real version that patches game globals */
}

/* Placeholder until T12 generates the real table. */
__attribute__((weak)) void *psx_dispatch(psx_addr_t code_addr) {
    fprintf(stderr, "psx_dispatch: no dispatch table yet (0x%08X)\n", (unsigned)code_addr);
    abort();
}
