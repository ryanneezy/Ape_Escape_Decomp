/* interp_identity.h: object identity for frame interpolation (T60b).
 *
 * Each draw batch gets an identity: the rotation/translation matrix active
 * at projection time, the vertex data address, and a call site hint.
 * Matching identities across two consecutive ticks lets the renderer
 * re-project with an interpolated model matrix. */
#ifndef INTERP_IDENTITY_H
#define INTERP_IDENTITY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define INTERP_MAX_DRAWS 2048

typedef struct {
    int16_t  rot[3][3];
    int32_t  trans[3];
    uint32_t vert_addr;
    uint32_t call_site;
    uint32_t hash;
    int      valid;
} InterpIdentity;

/* Compute identity hash from rot/trans/vert_addr/call_site. */
uint32_t interp_identity_hash(const int16_t rot[3][3], const int32_t trans[3],
                              uint32_t vert_addr, uint32_t call_site);

/* Fill an InterpIdentity from components. */
void interp_identity_fill(InterpIdentity *id,
                          const int16_t rot[3][3], const int32_t trans[3],
                          uint32_t vert_addr, uint32_t call_site);

/* Lerp translation vectors. t in [0,1]. */
void interp_lerp_trans(int32_t out[3], const int32_t a[3], const int32_t b[3], float t);

/* Lerp rotation matrices (element-wise, good enough for small-angle changes). */
void interp_lerp_rot(int16_t out[3][3], const int16_t a[3][3], const int16_t b[3][3], float t);

#ifdef __cplusplus
}
#endif
#endif /* INTERP_IDENTITY_H */
