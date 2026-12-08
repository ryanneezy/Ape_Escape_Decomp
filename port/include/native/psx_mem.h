/* psx_mem.h: the PSX arena (docs/ARCHITECTURE.md section 3, ADR-001).
 *
 * The native build keeps the PS1 address space as data: 2 MB of main RAM and the 1 KB scratchpad live in one
 * host allocation, and every PS1 address maps to a fixed offset inside it. Pointers stored in game memory
 * stay 32-bit PS1 addresses (psx_addr_t); code converts at the boundary with psx_to_host / psx_from_host.
 */
#ifndef PSX_MEM_H
#define PSX_MEM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t psx_addr_t;

#define PSX_RAM_SIZE      0x200000u   /* 2 MB main RAM */
#define PSX_SCRATCH_BASE  0x1F800000u
#define PSX_SCRATCH_SIZE  0x400u      /* 1 KB data cache used as scratchpad */
#define PSX_IO_BASE       0x1F801000u
#define PSX_IO_SIZE       0x2000u     /* 8 KB I/O registers (dummy sink) */
/* Arena layout: [RAM 2 MB][scratchpad 1 KB][I/O sink 8 KB]; guard pages in debug. */
#define PSX_ARENA_SCRATCH_OFF PSX_RAM_SIZE
#define PSX_ARENA_IO_OFF  (PSX_RAM_SIZE + PSX_SCRATCH_SIZE)
#define PSX_ARENA_SIZE    (PSX_RAM_SIZE + PSX_SCRATCH_SIZE + PSX_IO_SIZE)

extern uint8_t *psx_arena;            /* set by psx_arena_init */
extern uint8_t *psx_scratchpad;       /* psx_arena + PSX_ARENA_SCRATCH_OFF */

int  psx_arena_init(void);            /* 0 on success */
void psx_arena_fixup_scratchpad_globals(void);
void psx_arena_free(void);

/* Fatal error hook (debug builds): reports the bad address and the caller. */
void psx_bad_address(psx_addr_t a, const char *what);

/* Map a PS1 address (KUSEG 0x00.., KSEG0 0x80.., KSEG1 0xA0.. mirrors of RAM, or the scratchpad) to the arena.
 * Address 0 maps to NULL so null checks in game code keep working. */
static inline void *psx_to_host(psx_addr_t a) {
    if (a == 0) return NULL;
    if ((a & 0xFFFFFC00u) == PSX_SCRATCH_BASE)
        return psx_arena + PSX_ARENA_SCRATCH_OFF + (a & 0x3FFu);
    if (a >= PSX_IO_BASE && a < PSX_IO_BASE + PSX_IO_SIZE)
        return psx_arena + PSX_ARENA_IO_OFF + (a - PSX_IO_BASE);
    uint32_t seg = a >> 29;               /* 0 = KUSEG, 4 = KSEG0, 5 = KSEG1 */
    if ((seg == 0 || seg == 4 || seg == 5) && (a & 0x1FFFFFFFu) < 0x00800000u)
        return psx_arena + (a & (PSX_RAM_SIZE - 1u));   /* RAM mirrors every 2 MB up to 8 MB */
#ifndef NDEBUG
    psx_bad_address(a, "psx_to_host");
#endif
    return NULL;
}

/* Map an arena pointer back to its canonical KSEG0 address (0x80xxxxxx or 0x1F800xxx). NULL -> 0. */
static inline psx_addr_t psx_from_host(const void *p) {
    if (p == NULL) return 0;
    ptrdiff_t off = (const uint8_t *)p - psx_arena;
    if (off >= 0 && off < (ptrdiff_t)PSX_RAM_SIZE)
        return 0x80000000u | (psx_addr_t)off;
    if (off >= (ptrdiff_t)PSX_ARENA_SCRATCH_OFF && off < (ptrdiff_t)PSX_ARENA_SIZE)
        return PSX_SCRATCH_BASE | (psx_addr_t)(off - PSX_ARENA_SCRATCH_OFF);
    /* Pointer is outside the PSX arena (e.g. native BSS for OT primitives).
     * Return 0 so callers like PGXP gracefully skip the lookup. */
    return 0;
}

/* Typed accessors for tools (tracer, cheats, GameShark engine). Little-endian like the PS1. */
static inline uint8_t  psx_r8 (psx_addr_t a) { return *(uint8_t  *)psx_to_host(a); }
static inline uint16_t psx_r16(psx_addr_t a) { uint16_t v; __builtin_memcpy(&v, psx_to_host(a), 2); return v; }
static inline uint32_t psx_r32(psx_addr_t a) { uint32_t v; __builtin_memcpy(&v, psx_to_host(a), 4); return v; }
static inline void psx_w8 (psx_addr_t a, uint8_t v)  { *(uint8_t *)psx_to_host(a) = v; }
static inline void psx_w16(psx_addr_t a, uint16_t v) { __builtin_memcpy(psx_to_host(a), &v, 2); }
static inline void psx_w32(psx_addr_t a, uint32_t v) { __builtin_memcpy(psx_to_host(a), &v, 4); }

/* Code addresses -> native functions (generated dispatch table, overlay aware; T12). */
void *psx_dispatch(psx_addr_t code_addr);

#ifdef __cplusplus
}
#endif
#endif /* PSX_MEM_H */
