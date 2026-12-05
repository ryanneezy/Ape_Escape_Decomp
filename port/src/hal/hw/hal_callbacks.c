/* hal_callbacks.c: callback dispatch, root counters, event system, virtual clock. */
#include "hal_callbacks.h"
#include <string.h>
#include <stdio.h>

/* --- Init --- */
void hal_callbacks_init(void) {
    /* Zero everything so we start clean (important for unit tests). */
    memset(&hal_clock, 0, sizeof(hal_clock));
}

/* --- Callback storage --- */

static hal_vsync_cb    s_vsync_cb;
static hal_drawsync_cb s_drawsync_cb;
static hal_cdready_cb  s_cdready_cb;

hal_vsync_cb hal_set_vsync_callback(hal_vsync_cb cb) {
    hal_vsync_cb prev = s_vsync_cb;
    s_vsync_cb = cb;
    return prev;
}

hal_drawsync_cb hal_set_drawsync_callback(hal_drawsync_cb cb) {
    hal_drawsync_cb prev = s_drawsync_cb;
    s_drawsync_cb = cb;
    return prev;
}

hal_cdready_cb hal_set_cdready_callback(hal_cdready_cb cb) {
    hal_cdready_cb prev = s_cdready_cb;
    s_cdready_cb = cb;
    return prev;
}

void hal_fire_vsync(void) {
    if (s_vsync_cb) s_vsync_cb();
}

void hal_fire_drawsync(void) {
    if (s_drawsync_cb) s_drawsync_cb();
}

void hal_fire_cdready(uint8_t status, uint8_t *result) {
    if (s_cdready_cb) s_cdready_cb(status, result);
}

int hal_has_cdready_callback(void) {
    return s_cdready_cb != NULL;
}

/* --- Root counters --- */

void hal_rcnt_init(void) {
    /* No-op: the game only calls StopRCnt(0..3) at init. */
}

/* --- Event system --- */

typedef struct {
    uint32_t class_id;
    int32_t  spec;
    int32_t  mode;
    void    *func;
    int      active;
    int      enabled;
    int      fired;
} hal_event;

static hal_event s_events[HAL_MAX_EVENTS];

int32_t hal_open_event(uint32_t class_id, int32_t spec, int32_t mode, void *func) {
    for (int i = 0; i < HAL_MAX_EVENTS; i++) {
        if (!s_events[i].active) {
            s_events[i].class_id = class_id;
            s_events[i].spec = spec;
            s_events[i].mode = mode;
            s_events[i].func = func;
            s_events[i].active = 1;
            s_events[i].enabled = 0;
            s_events[i].fired = 0;
            return i;
        }
    }
    fprintf(stderr, "HAL: out of event slots\n");
    return -1;
}

void hal_close_event(int32_t event) {
    if (event >= 0 && event < HAL_MAX_EVENTS)
        s_events[event].active = 0;
}

void hal_enable_event(int32_t event) {
    if (event >= 0 && event < HAL_MAX_EVENTS)
        s_events[event].enabled = 1;
}

void hal_disable_event(int32_t event) {
    if (event >= 0 && event < HAL_MAX_EVENTS)
        s_events[event].enabled = 0;
}

int32_t hal_test_event(int32_t event) {
    if (event >= 0 && event < HAL_MAX_EVENTS && s_events[event].fired) {
        s_events[event].fired = 0;
        return 1;
    }
    return 0;
}

void hal_deliver_event(uint32_t class_id, int32_t spec) {
    for (int i = 0; i < HAL_MAX_EVENTS; i++) {
        if (s_events[i].active && s_events[i].enabled &&
            s_events[i].class_id == class_id && s_events[i].spec == spec) {
            s_events[i].fired = 1;
        }
    }
}

/* --- Virtual clock --- */

hal_clock_state hal_clock;

void hal_clock_tick(void) {
    hal_clock.vblank_count++;
    hal_clock.hcounter = (hal_clock.hcounter + 0x1234) & 0xFFFF;
}
