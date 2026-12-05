/* pgxp.h: PGXP-style subpixel precision tracking (T81).
 *
 * Records float-precision vertex data alongside the GTE's integer
 * outputs. The GPU HLE and renderer use it to eliminate PS1 vertex
 * wobble and enable perspective-correct texturing.
 *
 * Presentation-only: the GTE integer outputs remain bit-exact. */
#ifndef PGXP_H
#define PGXP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float x, y, w;       /* float screen pos + 1/z for perspective correction */
    int16_t ix, iy;      /* integer values written (staleness check) */
    uint32_t addr;        /* arena address key */
    uint32_t valid;       /* nonzero if entry is live */
} PgxpVertex;

void pgxp_init(void);
void pgxp_invalidate_frame(void);

void pgxp_store_vertex(uint32_t arena_addr, int16_t ix, int16_t iy,
                        float fx, float fy, float fw);

int pgxp_lookup_vertex(uint32_t arena_addr, int16_t ix, int16_t iy,
                        float *fx, float *fy, float *fw);

void pgxp_set_target_addr(uint32_t addr);
uint32_t pgxp_get_target_addr(void);

#ifdef __cplusplus
}
#endif
#endif /* PGXP_H */
