/* frame_pacer.c: decoupled frame pacing (T60). */
#include "frame_pacer.h"

static int         s_vblank_hz;         /* PS1 vblank rate (50 for PAL) */
static uint64_t    s_vblank_ns;         /* nanoseconds per vblank */
static uint64_t    s_tick_ns;           /* nanoseconds per game tick (2 vblanks for PAL = 40ms) */
static uint64_t    s_accumulator;       /* accumulated real time since last tick */
static uint64_t    s_last_time;         /* last advance() timestamp */
static int         s_initialized;
static float       s_interp;
static FramePacerCap s_cap;

/* Max accumulator: clamp to avoid spiral of death after a hitch.
 * 4 ticks worth = 160ms at 25 Hz — covers a stutter without fast-forwarding. */
#define MAX_ACCUM_TICKS 4

void frame_pacer_init(int vblank_hz) {
    s_vblank_hz = vblank_hz > 0 ? vblank_hz : 50;
    s_vblank_ns = 1000000000ULL / (uint64_t)s_vblank_hz;
    s_tick_ns   = s_vblank_ns * 2; /* game ticks every 2 vblanks */
    s_accumulator = 0;
    s_last_time = 0;
    s_initialized = 0;
    s_interp = 0.0f;
    s_cap = FP_CAP_DISPLAY;
}

void frame_pacer_reset(void) {
    s_accumulator = 0;
    s_last_time = 0;
    s_initialized = 0;
    s_interp = 0.0f;
}

void frame_pacer_set_cap(FramePacerCap cap) {
    s_cap = cap;
}

float frame_pacer_interp(void) {
    return s_interp;
}

FramePacerResult frame_pacer_advance(uint64_t now_ns) {
    FramePacerResult r = { 0, 0.0f, 0 };

    if (!s_initialized) {
        s_last_time = now_ns;
        s_initialized = 1;
        /* First frame: step one vblank to get things going. */
        r.vblanks_to_step = 1;
        return r;
    }

    /* Delta time since last display frame. */
    uint64_t dt = (now_ns > s_last_time) ? (now_ns - s_last_time) : 0;
    s_last_time = now_ns;

    /* Clamp delta to avoid spiral of death (e.g. after a breakpoint or stutter). */
    uint64_t max_dt = s_tick_ns * MAX_ACCUM_TICKS;
    if (dt > max_dt) dt = max_dt;

    s_accumulator += dt;

    /* Count how many complete vblanks have elapsed. */
    int vblanks = 0;
    while (s_accumulator >= s_vblank_ns) {
        s_accumulator -= s_vblank_ns;
        vblanks++;
    }

    /* Safety: don't step more than MAX_ACCUM_TICKS * 2 vblanks in one frame. */
    int max_vblanks = MAX_ACCUM_TICKS * 2;
    if (vblanks > max_vblanks) {
        vblanks = max_vblanks;
        s_accumulator = 0;
    }

    r.vblanks_to_step = vblanks;
    r.is_new_tick = (vblanks >= 2); /* a tick completes every 2 vblanks */

    /* Interpolation factor: how far through the current tick period are we?
     * The tick is 2 vblanks long. The accumulator holds time since the last
     * vblank boundary. We need time since the last tick boundary.
     *
     * vblanks stepped modulo 2 tells us if we're on the first or second
     * vblank of the current tick. */
    uint64_t time_in_tick = s_accumulator; /* time past the last vblank */
    if (vblanks % 2 == 1) {
        /* We stepped an odd number of vblanks, so we're one vblank into the
         * next tick period. */
        time_in_tick += s_vblank_ns;
    }

    s_interp = (float)((double)time_in_tick / (double)s_tick_ns);
    if (s_interp > 1.0f) s_interp = 1.0f;
    if (s_interp < 0.0f) s_interp = 0.0f;

    r.interp = s_interp;
    return r;
}
