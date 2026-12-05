/* tick_ring.h: ring buffer of two ticks for frame interpolation (T60b).
 *
 * Stores draw identities from the last two ticks so the renderer
 * can match objects across frames and interpolate their matrices. */
#ifndef TICK_RING_H
#define TICK_RING_H

#include "interp_identity.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    InterpIdentity draws[INTERP_MAX_DRAWS];
    int count;
} TickSlot;

typedef struct {
    TickSlot slots[2];
    int current;    /* index of the slot being written (0 or 1) */
} TickRing;

void tick_ring_init(TickRing *ring);

/* Begin a new tick: clears the current slot's draw list. */
void tick_ring_begin_tick(TickRing *ring);

/* Record a draw identity in the current tick. */
void tick_ring_add_draw(TickRing *ring, const InterpIdentity *id);

/* End the current tick and swap: current becomes previous. */
void tick_ring_end_tick(TickRing *ring);

/* Search the previous tick for a matching identity (by vert_addr + call_site).
 * Returns a pointer to the matched identity, or NULL. */
const InterpIdentity *tick_ring_match(const TickRing *ring, const InterpIdentity *current);

/* Get the previous tick's slot (read-only). */
const TickSlot *tick_ring_prev(const TickRing *ring);

/* Get the current tick's slot (read-only). */
const TickSlot *tick_ring_current(const TickRing *ring);

#ifdef __cplusplus
}
#endif
#endif /* TICK_RING_H */
