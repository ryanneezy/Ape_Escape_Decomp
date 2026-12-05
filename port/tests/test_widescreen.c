#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "native/port_settings.h"
#include "../src/hal/gte/widescreen.h"

static void test_default_4_3(void) {
    ae_set_aspect_ratio(4, 3);
    assert(!ws_is_widescreen());
    float h = ws_get_h_scale();
    assert(fabsf(h - 1.0f) < 0.01f);
    assert(ws_screen_width() == 320);
    printf("  default 4:3 OK\n");
}

static void test_16_9(void) {
    ae_set_aspect_ratio(16, 9);
    assert(ws_is_widescreen());
    float h = ws_get_h_scale();
    assert(fabsf(h - 0.75f) < 0.01f);
    int w = ws_screen_width();
    assert(w >= 426 && w <= 428);
    printf("  16:9 OK (h_scale=%.3f, width=%d)\n", h, w);
}

static void test_19_5_9(void) {
    ae_set_aspect_ratio(195, 90);
    assert(ws_is_widescreen());
    float h = ws_get_h_scale();
    float expected = (4.0f/3.0f) / (195.0f/90.0f);
    assert(fabsf(h - expected) < 0.01f);
    int w = ws_screen_width();
    assert(w >= 519 && w <= 521);
    printf("  19.5:9 OK (h_scale=%.3f, width=%d)\n", h, w);
}

static void test_draw_distance(void) {
    ae_set_draw_distance(0);
    assert(ae_draw_distance() == 0);
    ae_set_draw_distance(2);
    assert(ae_draw_distance() == 2);
    ae_set_draw_distance(5);
    assert(ae_draw_distance() == 2);
    ae_set_draw_distance(-1);
    assert(ae_draw_distance() == 0);
    printf("  draw distance OK\n");
}

int main(void) {
    printf("test_widescreen:\n");
    test_default_4_3();
    test_16_9();
    test_19_5_9();
    test_draw_distance();
    printf("all widescreen tests passed\n");
    return 0;
}
