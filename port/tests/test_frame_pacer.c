/* test_frame_pacer.c: frame pacer unit tests (T60). */
#include "frame_pacer.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

#define NS_PER_SEC 1000000000ULL
#define PAL_VBL_NS (NS_PER_SEC / 50)   /* 20ms */
#define PAL_TICK_NS (PAL_VBL_NS * 2)   /* 40ms */

static void test_init(void) {
    frame_pacer_init(50);
    assert(frame_pacer_interp() == 0.0f);
    printf("  init: OK\n");
}

static void test_first_frame_steps_one(void) {
    frame_pacer_init(50);
    FramePacerResult r = frame_pacer_advance(0);
    assert(r.vblanks_to_step == 1);
    printf("  first frame steps one: OK\n");
}

static void test_steady_60hz(void) {
    /* Simulate 60 Hz display (16.67ms per frame) driving 50 Hz vblanks.
     * Over 3 display frames (~50ms), we should see 2-3 vblanks total. */
    frame_pacer_init(50);

    uint64_t display_ns = NS_PER_SEC / 60;
    uint64_t t = 0;

    FramePacerResult r = frame_pacer_advance(t); /* first frame */
    t += display_ns;

    int total_vblanks = r.vblanks_to_step;
    for (int i = 0; i < 5; i++) {
        r = frame_pacer_advance(t);
        total_vblanks += r.vblanks_to_step;
        t += display_ns;
    }

    /* 6 frames at 60 Hz = 100ms. At 50 Hz vblank, that's 5 vblanks.
     * Plus the initial 1 = 6 total. Allow some tolerance. */
    assert(total_vblanks >= 4 && total_vblanks <= 7);
    printf("  steady 60Hz: %d vblanks in 6 frames, OK\n", total_vblanks);
}

static void test_hitch_clamp(void) {
    /* A large time jump should be clamped. */
    frame_pacer_init(50);
    frame_pacer_advance(0);

    /* Jump forward 1 second — should be clamped to max ~8 vblanks. */
    FramePacerResult r = frame_pacer_advance(NS_PER_SEC);
    assert(r.vblanks_to_step <= 8);
    printf("  hitch clamp: %d vblanks after 1s jump, OK\n", r.vblanks_to_step);
}

static void test_interp_range(void) {
    frame_pacer_init(50);
    frame_pacer_advance(0);

    /* Step exactly one vblank (20ms). */
    FramePacerResult r = frame_pacer_advance(PAL_VBL_NS);
    assert(r.interp >= 0.0f && r.interp <= 1.0f);

    /* Step exactly one tick (40ms). */
    r = frame_pacer_advance(PAL_VBL_NS + PAL_TICK_NS);
    assert(r.interp >= 0.0f && r.interp <= 1.0f);

    printf("  interp range: OK\n");
}

static void test_reset(void) {
    frame_pacer_init(50);
    frame_pacer_advance(0);
    frame_pacer_advance(PAL_VBL_NS);

    frame_pacer_reset();
    assert(frame_pacer_interp() == 0.0f);

    /* After reset, next advance should be like a fresh start. */
    FramePacerResult r = frame_pacer_advance(PAL_VBL_NS * 2);
    assert(r.vblanks_to_step == 1); /* first frame after reset */
    printf("  reset: OK\n");
}

int main(void) {
    printf("frame_pacer tests:\n");
    test_init();
    test_first_frame_steps_one();
    test_steady_60hz();
    test_hitch_clamp();
    test_interp_range();
    test_reset();
    printf("frame_pacer: all tests passed\n");
    return 0;
}
