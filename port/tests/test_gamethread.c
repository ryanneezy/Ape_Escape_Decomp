#include "native/gamethread.h"

#include <assert.h>
#include <mach/mach_time.h>
#include <stdio.h>
#include <string.h>

/*
 * test_gamethread: reproduces the decomp's timing patterns.
 *
 * The "toy game" does:
 *   1. A loading loop:  while (!loaded) { poll(); VSync(2); }
 *   2. A main loop:     while (ticks < N) { update(); VSync(2); }
 *
 * The vblank callback ticks a 50 Hz counter, and applies a queued flip after
 * 2 vblanks (matching Gfx_VSyncFlip_8005DE24 / Game_VSyncCallback_8005CF54).
 */

/* -- Shared game state (the game thread writes, the vblank callback reads) -- */

static int        load_poll_count;
static int        loaded;

static uint64_t   vsync_counter;
static int        flip_pending;
static int        flip_vsync_count;
static int        flips_applied;

static int        game_ticks;
static int        game_target;

static void vblank_callback(void)
{
    vsync_counter++;
    if (flip_pending) {
        flip_vsync_count++;
        if (flip_vsync_count >= 2) {
            flip_pending = 0;
            flip_vsync_count = 0;
            flips_applied++;
        }
    }
}

static void game_main(void *arg)
{
    (void)arg;
    while (!loaded) {
        load_poll_count++;
        if (load_poll_count >= 5)
            loaded = 1;
        rt_vsync(2);
    }
    while (game_ticks < game_target) {
        flip_pending = 1;
        flip_vsync_count = 0;
        rt_vsync(2);
        game_ticks++;
    }
}

/* Million-vblank game entry: VSync(1) in a tight loop. */
static void million_entry(void *arg)
{
    (void)arg;
    for (int i = 0; i < 1000000; i++)
        rt_vsync(1);
}

static void test_basic_flow(void)
{
    printf("test_basic_flow...");

    load_poll_count = 0;
    loaded = 0;
    vsync_counter = 0;
    flip_pending = 0;
    flip_vsync_count = 0;
    flips_applied = 0;
    game_ticks = 0;
    game_target = 10;

    rt_set_vblank_callback(vblank_callback);
    rt_start(game_main, NULL);

    while (!rt_finished())
        rt_step_vblank();

    rt_shutdown();

    assert(game_ticks == 10);
    assert(load_poll_count == 5);
    assert(loaded == 1);
    assert(flips_applied == 10);
    assert(rt_tick_count() == 15);  /* 5 loading + 10 game */

    printf(" ok (ticks=%llu vblanks=%llu flips=%d)\n",
           (unsigned long long)rt_tick_count(),
           (unsigned long long)rt_vblank_count(),
           flips_applied);
}

static void test_deterministic_million(void)
{
    printf("test_deterministic_million (1M vblanks)...");

    rt_set_vblank_callback(NULL);
    rt_start(million_entry, NULL);
    rt_run_until_tick(1000000);

    while (!rt_finished())
        rt_step_vblank();

    rt_shutdown();

    assert(rt_tick_count() == 1000000);
    printf(" ok (ticks=%llu vblanks=%llu)\n",
           (unsigned long long)rt_tick_count(),
           (unsigned long long)rt_vblank_count());
}

static void test_handoff_latency(void)
{
    printf("test_handoff_latency...");

    mach_timebase_info_data_t tb;
    mach_timebase_info(&tb);

    rt_set_vblank_callback(NULL);
    rt_start(million_entry, NULL);

    /* Warm up */
    for (int i = 0; i < 1000; i++)
        rt_step_vblank();

    /* Measure */
    int samples = 100000;
    uint64_t start = mach_absolute_time();
    for (int i = 0; i < samples; i++)
        rt_step_vblank();
    uint64_t end = mach_absolute_time();

    double ns_per_vblank = (double)(end - start) * tb.numer / tb.denom / samples;
    double us_per_vblank = ns_per_vblank / 1000.0;

    while (!rt_finished())
        rt_step_vblank();
    rt_shutdown();

    printf(" %.2f us/vblank (%d samples)\n", us_per_vblank, samples);
    assert(us_per_vblank < 20.0);
}

int main(void)
{
    test_basic_flow();
    test_deterministic_million();
    test_handoff_latency();
    printf("all gamethread tests passed\n");
    return 0;
}
