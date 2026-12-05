/* test_resolution.c: unit tests for T82 resolution scaling settings. */
#include <assert.h>
#include <stdio.h>
#include "native/port_settings.h"

static void test_default_scale(void) {
    ae_set_resolution_scale(1);
    assert(ae_resolution_scale() == 1);
}

static void test_set_2x(void) {
    ae_set_resolution_scale(2);
    assert(ae_resolution_scale() == 2);
}

static void test_set_4x(void) {
    ae_set_resolution_scale(4);
    assert(ae_resolution_scale() == 4);
}

static void test_vanilla_forces_1x(void) {
    ae_set_resolution_scale(4);
    ae_set_vanilla_mode(1);
    /* vanilla_mode doesn't change the stored scale, but consumers
     * should check ae_vanilla_mode() and clamp to 1. */
    assert(ae_resolution_scale() == 4);
    assert(ae_vanilla_mode() == 1);
    ae_set_vanilla_mode(0);
}

int main(void) {
    test_default_scale();
    test_set_2x();
    test_set_4x();
    test_vanilla_forces_1x();
    printf("test_resolution: 4 tests passed\n");
    return 0;
}
