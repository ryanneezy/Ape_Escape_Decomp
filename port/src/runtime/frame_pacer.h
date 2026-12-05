/* frame_pacer.h: decoupled frame pacing for display-rate presentation (T60).
 *
 * The game thread ticks at 25 Hz (PAL). The display runs at 60/120 Hz.
 * The frame pacer drives the game clock from real time and provides an
 * interpolation factor (0..1) between the last two completed ticks for
 * smooth display-rate rendering.
 *
 * Usage:
 *   frame_pacer_init(50);                // 50 Hz PAL vblank
 *   // in display link callback:
 *   FramePacerResult r = frame_pacer_advance(now_ns);
 *   for (int i = 0; i < r.vblanks_to_step; i++) rt_step_vblank();
 *   float t = r.interp;  // 0.0 = at last tick, 1.0 = at next tick
 */
#ifndef FRAME_PACER_H
#define FRAME_PACER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FP_CAP_30  = 30,
    FP_CAP_60  = 60,
    FP_CAP_120 = 120,
    FP_CAP_DISPLAY = 0,     /* match display refresh */
    FP_CAP_UNCAPPED = -1,
} FramePacerCap;

typedef struct {
    int   vblanks_to_step;  /* how many vblanks to step this display frame */
    float interp;           /* interpolation factor 0..1 between last two ticks */
    int   is_new_tick;      /* true if a tick completed this frame */
} FramePacerResult;

/* Initialize the frame pacer. vblank_hz = PS1 vblank rate (50 for PAL). */
void frame_pacer_init(int vblank_hz);

/* Call once per display frame with the current time in nanoseconds
 * (mach_absolute_time converted, or clock_gettime CLOCK_MONOTONIC). */
FramePacerResult frame_pacer_advance(uint64_t now_ns);

/* Reset accumulator (call on unpause, scene change, etc.). */
void frame_pacer_reset(void);

/* Set the fps cap. */
void frame_pacer_set_cap(FramePacerCap cap);

/* Get current interpolation factor (for use between advance calls). */
float frame_pacer_interp(void);

#ifdef __cplusplus
}
#endif

#endif /* FRAME_PACER_H */
