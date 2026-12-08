#ifndef SPU_H
#define SPU_H

#include "spu_types.h"

/* Initialize the SPU state and wire the I/O intercept. */
void spu_init(void);

/* Called once per vblank to advance the SPU by (44100 / 50) samples (PAL).
 * Mixes all active voices into the output ring buffer. */
void spu_tick(void);

/* Read samples from the output ring into `buf` (interleaved L/R, 16-bit signed).
 * Returns the number of sample PAIRS written. */
uint32_t spu_read_output(int16_t *buf, uint32_t max_pairs);

/* Discard up to max_pairs from the output ring without copying (fast-forward mute). */
void spu_drain_output(uint32_t max_pairs);

/* Process a DMA transfer to/from SPU RAM.
 * Called when the game writes to the DMA channel 4 control register. */
void spu_dma_transfer(void);

/* Sync register shadow from the I/O region in the arena.
 * Called from spu_tick or when a register write is detected. */
void spu_sync_regs(void);

/* Get raw SPU state (for save states). */
SpuState *spu_state(void);

#endif
