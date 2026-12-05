/* test_timers.c: unit tests for HAL callbacks, root counters, event system, virtual clock. */
#include "hal_callbacks.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int s_vsync_count;
static int s_drawsync_count;
static int s_cdready_count;

static void test_vsync_cb(void)    { s_vsync_count++; }
static void test_drawsync_cb(void) { s_drawsync_count++; }
static void test_cdready_cb(uint8_t status, uint8_t *result) {
    (void)status; (void)result;
    s_cdready_count++;
}

static void test_callbacks(void) {
    printf("  callbacks... ");

    /* Initially no callbacks registered */
    s_vsync_count = s_drawsync_count = s_cdready_count = 0;
    hal_fire_vsync();
    hal_fire_drawsync();
    hal_fire_cdready(0, NULL);
    assert(s_vsync_count == 0);
    assert(s_drawsync_count == 0);
    assert(s_cdready_count == 0);

    /* Register callbacks */
    hal_vsync_cb prev_v = hal_set_vsync_callback(test_vsync_cb);
    assert(prev_v == NULL);
    hal_drawsync_cb prev_d = hal_set_drawsync_callback(test_drawsync_cb);
    assert(prev_d == NULL);
    hal_cdready_cb prev_c = hal_set_cdready_callback(test_cdready_cb);
    assert(prev_c == NULL);

    /* Fire and verify */
    hal_fire_vsync();
    hal_fire_vsync();
    hal_fire_drawsync();
    hal_fire_cdready(0, NULL);
    assert(s_vsync_count == 2);
    assert(s_drawsync_count == 1);
    assert(s_cdready_count == 1);

    /* Replace callback, check previous returned */
    hal_vsync_cb prev_v2 = hal_set_vsync_callback(NULL);
    assert(prev_v2 == test_vsync_cb);
    hal_fire_vsync();
    assert(s_vsync_count == 2); /* no increment */

    /* Cleanup */
    hal_set_drawsync_callback(NULL);
    hal_set_cdready_callback(NULL);

    printf("OK\n");
}

static void test_events(void) {
    printf("  events... ");

    /* Open an event */
    int32_t ev = hal_open_event(0xF0000003, 0x0004, 0x2000, NULL);
    assert(ev >= 0);

    /* Not enabled yet, deliver should not fire */
    hal_deliver_event(0xF0000003, 0x0004);
    assert(hal_test_event(ev) == 0);

    /* Enable and deliver */
    hal_enable_event(ev);
    hal_deliver_event(0xF0000003, 0x0004);
    assert(hal_test_event(ev) == 1);
    /* Test clears the flag */
    assert(hal_test_event(ev) == 0);

    /* Wrong class/spec doesn't fire */
    hal_deliver_event(0xF0000001, 0x0004);
    assert(hal_test_event(ev) == 0);
    hal_deliver_event(0xF0000003, 0x0001);
    assert(hal_test_event(ev) == 0);

    /* Disable prevents firing */
    hal_disable_event(ev);
    hal_deliver_event(0xF0000003, 0x0004);
    assert(hal_test_event(ev) == 0);

    /* Close */
    hal_close_event(ev);

    printf("OK\n");
}

static void test_clock(void) {
    printf("  clock... ");

    memset(&hal_clock, 0, sizeof(hal_clock));
    assert(hal_clock.vblank_count == 0);

    hal_clock_tick();
    assert(hal_clock.vblank_count == 1);
    assert(hal_clock.hcounter != 0);

    uint32_t prev_h = hal_clock.hcounter;
    hal_clock_tick();
    assert(hal_clock.vblank_count == 2);
    assert(hal_clock.hcounter != prev_h);

    printf("OK\n");
}

static void test_rcnt_init(void) {
    printf("  rcnt_init... ");
    hal_rcnt_init(); /* should not crash */
    printf("OK\n");
}

int main(void) {
    printf("test_timers:\n");
    test_callbacks();
    test_events();
    test_clock();
    test_rcnt_init();
    printf("All tests passed.\n");
    return 0;
}
