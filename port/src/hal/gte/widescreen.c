#include "widescreen.h"
#include "native/port_settings.h"

static const float BASE_ASPECT = 4.0f / 3.0f;
static const int   BASE_WIDTH  = 320;

float ws_get_h_scale(void) {
    int num = ae_aspect_ratio_num();
    int den = ae_aspect_ratio_den();
    if (den <= 0) den = 3;
    float aspect = (float)num / (float)den;
    if (aspect <= 0.0f) return 1.0f;
    return BASE_ASPECT / aspect;
}

int ws_screen_width(void) {
    int num = ae_aspect_ratio_num();
    int den = ae_aspect_ratio_den();
    if (den <= 0) den = 3;
    float aspect = (float)num / (float)den;
    if (aspect <= 0.0f) return BASE_WIDTH;
    return (int)(BASE_WIDTH * aspect / BASE_ASPECT + 0.5f);
}

int ws_is_widescreen(void) {
    int num = ae_aspect_ratio_num();
    int den = ae_aspect_ratio_den();
    return !(num == 4 && den == 3);
}
