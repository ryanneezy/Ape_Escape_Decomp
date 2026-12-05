/* input.c: input pipeline — device frame to virtual pad (T40). */
#include "input.h"
#include <string.h>

/* From psyq_stubs.cpp */
extern void hal_pad_set_buttons(uint16_t buttons_active_low);
extern void hal_pad_set_sticks(uint8_t lx, uint8_t ly, uint8_t rx, uint8_t ry);
extern uint8_t hal_pad_get_motor(int idx);

static InputFrame g_live;
static input_rumble_cb g_rumble_cb;
static void *g_rumble_user;

void input_init(void) {
    memset(&g_live, 0, sizeof(g_live));
    g_live.buttons = 0xFFFF;
    g_live.lx = 0x80;
    g_live.ly = 0x80;
    g_live.rx = 0x80;
    g_live.ry = 0x80;
    g_rumble_cb = NULL;
    g_rumble_user = NULL;
}

void input_set_frame(const InputFrame *f) {
    if (f) g_live = *f;
}

void input_get_frame(InputFrame *out) {
    if (out) *out = g_live;
}

extern int input_replay_read(InputFrame *out);
extern void input_rec_frame(const InputFrame *f);

void input_poll(void) {
    InputFrame f;

    if (input_replay_active()) {
        if (!input_replay_read(&f)) {
            input_replay_unload();
            f = g_live;
        }
    } else {
        f = g_live;
    }

    input_rec_frame(&f);

    hal_pad_set_buttons(f.buttons);
    hal_pad_set_sticks(f.lx, f.ly, f.rx, f.ry);
}

void input_set_rumble_cb(input_rumble_cb cb, void *user) {
    g_rumble_cb = cb;
    g_rumble_user = user;
}

void input_fire_rumble(uint8_t small_motor, uint8_t big_motor) {
    if (g_rumble_cb) {
        InputRumble r;
        r.small_motor = small_motor;
        r.big_motor = big_motor;
        g_rumble_cb(&r, g_rumble_user);
    }
}
