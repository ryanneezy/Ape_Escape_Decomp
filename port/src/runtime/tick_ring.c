/* tick_ring.c: ring buffer of two ticks for frame interpolation (T60b). */
#include "tick_ring.h"
#include <string.h>

void tick_ring_init(TickRing *ring) {
    memset(ring, 0, sizeof(*ring));
}

void tick_ring_begin_tick(TickRing *ring) {
    ring->slots[ring->current].count = 0;
}

void tick_ring_add_draw(TickRing *ring, const InterpIdentity *id) {
    TickSlot *slot = &ring->slots[ring->current];
    if (slot->count >= INTERP_MAX_DRAWS) return;
    slot->draws[slot->count++] = *id;
}

void tick_ring_end_tick(TickRing *ring) {
    ring->current ^= 1;
}

const InterpIdentity *tick_ring_match(const TickRing *ring, const InterpIdentity *current) {
    const TickSlot *prev = &ring->slots[ring->current ^ 1];
    for (int i = 0; i < prev->count; i++) {
        const InterpIdentity *p = &prev->draws[i];
        if (p->vert_addr == current->vert_addr &&
            p->call_site == current->call_site) {
            return p;
        }
    }
    return NULL;
}

const TickSlot *tick_ring_prev(const TickRing *ring) {
    return &ring->slots[ring->current ^ 1];
}

const TickSlot *tick_ring_current(const TickRing *ring) {
    return &ring->slots[ring->current];
}
