#ifndef REF_RASTER_H
#define REF_RASTER_H

#include "gpu_types.h"
#include <stdint.h>

/* Rasterize a single decoded GPU command into the VRAM shadow.
 * Uses the current draw environment for clip, offset, mask, etc.
 * Returns 1 if the command was rasterized, 0 if skipped (NOP, state-only). */
int ref_raster_cmd(const GpuCmd *cmd, const GpuDrawEnv *env);

/* Rasterize an entire OT walk's worth of commands.
 * Convenience: walks the OT, decodes, updates env, rasterizes each command. */
int ref_raster_ot(const uint32_t *ot_head, GpuDrawEnv *env);

/* Read a texel from VRAM at the given texture coordinates, respecting the
 * texture page and color mode (4-bit, 8-bit, 15-bit). */
uint16_t ref_read_texel(int u, int v, uint16_t tpage, uint16_t clut,
                         const uint16_t *vram);

#endif
