/* interp_identity.c: object identity hashing and matrix interpolation (T60b). */
#include "interp_identity.h"
#include <string.h>
#include <math.h>

/* FNV-1a 32-bit hash. */
static uint32_t fnv1a(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint32_t h = 0x811c9dc5u;
    for (size_t i = 0; i < len; i++) {
        h ^= p[i];
        h *= 0x01000193u;
    }
    return h;
}

uint32_t interp_identity_hash(const int16_t rot[3][3], const int32_t trans[3],
                              uint32_t vert_addr, uint32_t call_site) {
    uint8_t buf[18 + 12 + 8];
    memcpy(buf, rot, 18);
    memcpy(buf + 18, trans, 12);
    memcpy(buf + 30, &vert_addr, 4);
    memcpy(buf + 34, &call_site, 4);
    return fnv1a(buf, sizeof(buf));
}

void interp_identity_fill(InterpIdentity *id,
                          const int16_t rot[3][3], const int32_t trans[3],
                          uint32_t vert_addr, uint32_t call_site) {
    memcpy(id->rot, rot, sizeof(id->rot));
    memcpy(id->trans, trans, sizeof(id->trans));
    id->vert_addr = vert_addr;
    id->call_site = call_site;
    id->hash = interp_identity_hash(rot, trans, vert_addr, call_site);
    id->valid = 1;
}

void interp_lerp_trans(int32_t out[3], const int32_t a[3], const int32_t b[3], float t) {
    for (int i = 0; i < 3; i++) {
        out[i] = (int32_t)((float)a[i] * (1.0f - t) + (float)b[i] * t);
    }
}

void interp_lerp_rot(int16_t out[3][3], const int16_t a[3][3], const int16_t b[3][3], float t) {
    float omt = 1.0f - t;
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) {
            float v = (float)a[r][c] * omt + (float)b[r][c] * t;
            int32_t iv = (int32_t)roundf(v);
            if (iv > 32767) iv = 32767;
            if (iv < -32768) iv = -32768;
            out[r][c] = (int16_t)iv;
        }
    }
}
