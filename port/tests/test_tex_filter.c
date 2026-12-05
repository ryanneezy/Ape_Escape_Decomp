#include <assert.h>
#include <stdio.h>
#include "native/port_settings.h"

static int tests_run = 0;

static void test_default_nearest(void) {
    assert(ae_tex_filter() == AE_TEX_NEAREST);
    printf("  PASS: default is nearest\n");
    tests_run++;
}

static void test_set_bilinear(void) {
    ae_set_tex_filter(AE_TEX_BILINEAR);
    assert(ae_tex_filter() == AE_TEX_BILINEAR);
    printf("  PASS: set bilinear\n");
    tests_run++;
}

static void test_set_back_nearest(void) {
    ae_set_tex_filter(AE_TEX_BILINEAR);
    ae_set_tex_filter(AE_TEX_NEAREST);
    assert(ae_tex_filter() == AE_TEX_NEAREST);
    printf("  PASS: set back to nearest\n");
    tests_run++;
}

static void test_vanilla_ignores_filter(void) {
    ae_set_tex_filter(AE_TEX_BILINEAR);
    ae_set_vanilla_mode(1);
    assert(ae_vanilla_mode() == 1);
    assert(ae_tex_filter() == AE_TEX_BILINEAR);
    ae_set_vanilla_mode(0);
    ae_set_tex_filter(AE_TEX_NEAREST);
    printf("  PASS: setting persists independent of vanilla mode\n");
    tests_run++;
}

int main(void) {
    printf("test_tex_filter\n");
    test_default_nearest();
    test_set_bilinear();
    test_set_back_nearest();
    test_vanilla_ignores_filter();
    printf("All %d tests passed.\n", tests_run);
    return 0;
}
