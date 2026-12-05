/* pgxp.c: PGXP-style subpixel precision side table (T81).
 *
 * Open-addressed hash table keyed by arena address of each projected
 * SXY word. Each entry stores float x, y, w alongside the integer
 * xy that the GTE wrote, so the GPU HLE can detect stale entries
 * (game modified the integer after projection). */
#include "pgxp.h"
#include <string.h>

#define PGXP_TABLE_SIZE  4096
#define PGXP_TABLE_MASK (PGXP_TABLE_SIZE - 1)

static PgxpVertex table[PGXP_TABLE_SIZE];
static uint32_t target_addr;

void pgxp_init(void) {
    memset(table, 0, sizeof(table));
    target_addr = 0;
}

void pgxp_invalidate_frame(void) {
    memset(table, 0, sizeof(table));
}

static uint32_t hash_addr(uint32_t addr) {
    addr ^= addr >> 16;
    addr *= 0x45d9f3b;
    addr ^= addr >> 16;
    return addr & PGXP_TABLE_MASK;
}

void pgxp_store_vertex(uint32_t arena_addr, int16_t ix, int16_t iy,
                        float fx, float fy, float fw) {
    uint32_t idx = hash_addr(arena_addr);
    for (uint32_t i = 0; i < 16; i++) {
        uint32_t slot = (idx + i) & PGXP_TABLE_MASK;
        if (!table[slot].valid || table[slot].addr == arena_addr) {
            table[slot].addr = arena_addr;
            table[slot].ix = ix;
            table[slot].iy = iy;
            table[slot].x = fx;
            table[slot].y = fy;
            table[slot].w = fw;
            table[slot].valid = 1;
            return;
        }
    }
    /* Table full in this probe chain — overwrite the first slot. */
    uint32_t slot = idx;
    table[slot].addr = arena_addr;
    table[slot].ix = ix;
    table[slot].iy = iy;
    table[slot].x = fx;
    table[slot].y = fy;
    table[slot].w = fw;
    table[slot].valid = 1;
}

int pgxp_lookup_vertex(uint32_t arena_addr, int16_t ix, int16_t iy,
                        float *fx, float *fy, float *fw) {
    uint32_t idx = hash_addr(arena_addr);
    for (uint32_t i = 0; i < 16; i++) {
        uint32_t slot = (idx + i) & PGXP_TABLE_MASK;
        if (!table[slot].valid) return 0;
        if (table[slot].addr == arena_addr) {
            if (table[slot].ix != ix || table[slot].iy != iy)
                return 0; /* stale: integer values were overwritten */
            *fx = table[slot].x;
            *fy = table[slot].y;
            *fw = table[slot].w;
            return 1;
        }
    }
    return 0;
}

void pgxp_set_target_addr(uint32_t addr) {
    target_addr = addr;
}

uint32_t pgxp_get_target_addr(void) {
    return target_addr;
}
