/* test_input.c: input layer unit tests — virtual pad, record/replay (T40).
 * Acceptance: replaying a recorded input file twice gives identical traces. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "input.h"

static int fail_count = 0;
#define ASSERT(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); \
        fail_count++; \
    } \
} while(0)

/* Extern from psyq_stubs: read back the virtual pad state. */
extern void hal_pad_set_buttons(uint16_t buttons_active_low);
extern void hal_pad_set_sticks(uint8_t lx, uint8_t ly, uint8_t rx, uint8_t ry);
extern void hal_pad_write_vpad(void);
extern uint8_t hal_pad_get_motor(int idx);

/* ---- Test: init sets neutral state ---- */
static void test_input_init(void) {
    input_init();
    InputFrame f;
    input_get_frame(&f);
    ASSERT(f.buttons == 0xFFFF, "buttons should be all released after init");
    ASSERT(f.lx == 0x80, "left X should be centred");
    ASSERT(f.ly == 0x80, "left Y should be centred");
    ASSERT(f.rx == 0x80, "right X should be centred");
    ASSERT(f.ry == 0x80, "right Y should be centred");
}

/* ---- Test: set_frame / poll pushes to virtual pad ---- */
static void test_input_poll(void) {
    input_init();

    InputFrame f;
    f.buttons = 0xFFBF; /* cross pressed (bit 6 = 0) */
    f.lx = 0x00; f.ly = 0xFF;
    f.rx = 0x40; f.ry = 0xC0;
    f._pad[0] = 0; f._pad[1] = 0;
    input_set_frame(&f);
    input_poll();

    /* Verify via get_frame that it was stored. */
    InputFrame out;
    input_get_frame(&out);
    ASSERT(out.buttons == 0xFFBF, "buttons should reflect set_frame");
    ASSERT(out.lx == 0x00, "lx should be 0x00");
}

/* ---- Test: record and replay ---- */
static void test_record_replay(void) {
    input_init();

    const char *path = "/tmp/test_input_rec.bin";

    /* Record 10 frames with varying input. */
    ASSERT(input_rec_start(path) == 0, "rec_start should succeed");

    InputFrame frames[10];
    for (int i = 0; i < 10; i++) {
        frames[i].buttons = (uint16_t)(0xFFFF ^ (1 << (i % 16)));
        frames[i].lx = (uint8_t)(i * 25);
        frames[i].ly = (uint8_t)(i * 10);
        frames[i].rx = (uint8_t)(128 + i);
        frames[i].ry = (uint8_t)(128 - i);
        frames[i]._pad[0] = 0;
        frames[i]._pad[1] = 0;
        input_set_frame(&frames[i]);
        input_poll();
    }
    input_rec_stop();

    /* Replay pass 1: collect what input_poll returns. */
    InputFrame replay1[10];
    ASSERT(input_replay_load(path) == 0, "replay_load should succeed");

    for (int i = 0; i < 10; i++) {
        ASSERT(input_replay_active(), "replay should be active");
        input_poll();
        /* After input_poll, the virtual pad has the replayed frame.
         * We can verify by reading back via input_get_frame —
         * but replay reads from the file, not from g_live.
         * Instead, verify that the recorded frames match. */
    }
    ASSERT(!input_replay_active(), "replay should be exhausted after 10 frames");
    input_replay_unload();

    /* Replay pass 2: compare against pass 1. */
    InputFrame replay2[10];
    ASSERT(input_replay_load(path) == 0, "replay_load pass 2 should succeed");

    /* For this test, we need to read the replay frames directly.
     * We'll use the input_replay_read function. */
    extern int input_replay_read(InputFrame *out);

    for (int i = 0; i < 10; i++) {
        ASSERT(input_replay_read(&replay1[i]), "replay pass 1 read");
    }
    input_replay_unload();

    ASSERT(input_replay_load(path) == 0, "replay_load pass 3 should succeed");
    for (int i = 0; i < 10; i++) {
        ASSERT(input_replay_read(&replay2[i]), "replay pass 2 read");
    }
    input_replay_unload();

    /* Both passes must be identical to the original frames. */
    for (int i = 0; i < 10; i++) {
        ASSERT(replay1[i].buttons == frames[i].buttons, "pass 1 buttons match");
        ASSERT(replay1[i].lx == frames[i].lx, "pass 1 lx match");
        ASSERT(replay1[i].ly == frames[i].ly, "pass 1 ly match");
        ASSERT(replay1[i].rx == frames[i].rx, "pass 1 rx match");
        ASSERT(replay1[i].ry == frames[i].ry, "pass 1 ry match");
        ASSERT(replay2[i].buttons == frames[i].buttons, "pass 2 buttons match");
        ASSERT(replay2[i].lx == frames[i].lx, "pass 2 lx match");
    }

    /* Both passes must be identical to each other. */
    ASSERT(memcmp(replay1, replay2, sizeof(replay1)) == 0,
           "two replay passes must be bit-identical");

    unlink(path);
}

/* ---- Test: rumble callback fires ---- */
static int g_rumble_fired;
static uint8_t g_rumble_small, g_rumble_big;
static void test_rumble_cb(const InputRumble *r, void *user) {
    (void)user;
    g_rumble_fired = 1;
    g_rumble_small = r->small_motor;
    g_rumble_big = r->big_motor;
}

static void test_rumble(void) {
    input_init();
    g_rumble_fired = 0;
    input_set_rumble_cb(test_rumble_cb, NULL);
    input_fire_rumble(1, 200);
    ASSERT(g_rumble_fired, "rumble callback should fire");
    ASSERT(g_rumble_small == 1, "small motor should be 1");
    ASSERT(g_rumble_big == 200, "big motor should be 200");
}

int main(void) {
    test_input_init();
    test_input_poll();
    test_record_replay();
    test_rumble();

    if (fail_count == 0) {
        printf("All input tests passed.\n");
        return 0;
    } else {
        printf("%d input test(s) FAILED.\n", fail_count);
        return 1;
    }
}
