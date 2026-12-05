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

/* Called by gte_stsxy* macros: transfer float data for SXY register `reg`
 * (0=SXY0, 1=SXY1, 2=SXY2) to the PGXP hash table, keyed by the host pointer
 * `dest` (converted to arena address internally). `sxy_val` is the integer
 * SXY word just written, used for staleness checks at lookup time. */
void pgxp_store_from_gte(int reg, void *dest, uint32_t sxy_val);

/* Get per-register float data stored by the GTE during projection.
 * Returns 1 if valid data exists, 0 otherwise. */
int pgxp_get_gte_sxy(int reg, float *fx, float *fy, float *fw);

#ifdef __cplusplus
}
#endif
#endif /* PGXP_H */
