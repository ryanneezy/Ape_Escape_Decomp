#ifndef GPU_DECODE_H
#define GPU_DECODE_H

#include "gpu_types.h"
#include <stdint.h>

/* Decode a single GP0 packet (the words AFTER the tag word).
 * `words` points to the first GP0 word (command+color), `count` is len from P_TAG.
 * Returns 1 on success, 0 if the command is unrecognized. */
int gpu_decode_packet(const uint32_t *words, int count, GpuCmd *out);

/* Walk an ordering table starting at `ot_entry` (a host pointer into the arena).
 * Follows 24-bit links, decodes each packet, and calls `cb` for every command.
 * Also updates `env` with GP0 E1..E6 state-change commands.
 * Returns the number of commands decoded. */
int gpu_walk_ot(const uint32_t *ot_entry, GpuDrawEnv *env, gpu_cmd_cb cb, void *user);

#endif
