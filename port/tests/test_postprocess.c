/* test_postprocess.c: settings tests for T84 post-processing. */
#include <stdio.h>
#include <assert.h>
#include "native/port_settings.h"

static void test_msaa_defaults(void) {
    ae_set_msaa_samples(1);
    assert(ae_msaa_samples() == 1);
    ae_set_msaa_samples(2);
    assert(ae_msaa_samples() == 2);
    ae_set_msaa_samples(4);
    assert(ae_msaa_samples() == 4);
    /* Invalid values clamp to 1. */
    ae_set_msaa_samples(3);
    assert(ae_msaa_samples() == 1);
    ae_set_msaa_samples(8);
    assert(ae_msaa_samples() == 1);
    ae_set_msaa_samples(0);
    assert(ae_msaa_samples() == 1);
    printf("  msaa_defaults: OK\n");
}

static void test_dither_modes(void) {
    ae_set_dither_mode(AE_DITHER_OFF);
    assert(ae_dither_mode() == AE_DITHER_OFF);
    ae_set_dither_mode(AE_DITHER_ORIGINAL);
    assert(ae_dither_mode() == AE_DITHER_ORIGINAL);
    ae_set_dither_mode(AE_DITHER_SCALED);
    assert(ae_dither_mode() == AE_DITHER_SCALED);
    printf("  dither_modes: OK\n");
}

static void test_crt_filters(void) {
    ae_set_crt_filter(AE_CRT_OFF);
    assert(ae_crt_filter() == AE_CRT_OFF);
    ae_set_crt_filter(AE_CRT_SCANLINES);
    assert(ae_crt_filter() == AE_CRT_SCANLINES);
    ae_set_crt_filter(AE_CRT_APERTURE);
    assert(ae_crt_filter() == AE_CRT_APERTURE);
    printf("  crt_filters: OK\n");
}

static void test_vanilla_defaults(void) {
    ae_set_vanilla_mode(1);
    /* Vanilla should not change the stored value, but callers should check vanilla. */
    ae_set_msaa_samples(4);
    ae_set_dither_mode(AE_DITHER_OFF);
    ae_set_crt_filter(AE_CRT_SCANLINES);
    /* The settings API stores them; vanilla is enforced by the renderer. */
    assert(ae_msaa_samples() == 4);
    assert(ae_dither_mode() == AE_DITHER_OFF);
    assert(ae_crt_filter() == AE_CRT_SCANLINES);
    ae_set_vanilla_mode(0);
    printf("  vanilla_defaults: OK\n");
}

int main(void) {
    printf("test_postprocess:\n");
    test_msaa_defaults();
    test_dither_modes();
    test_crt_filters();
    test_vanilla_defaults();
    printf("all tests passed\n");
    return 0;
}
