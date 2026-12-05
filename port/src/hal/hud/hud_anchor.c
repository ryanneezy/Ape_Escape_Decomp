#include "hud_anchor.h"

static int safe_left, safe_top, safe_right, safe_bottom;

void hud_set_safe_area(int left, int top, int right, int bottom) {
    safe_left   = left;
    safe_top    = top;
    safe_right  = right;
    safe_bottom = bottom;
}

int hud_anchor_x(int original_x, HudAnchor anchor) {
    (void)anchor;
    (void)safe_left;
    (void)safe_right;
    return original_x;
}

int hud_anchor_y(int original_y, HudAnchor anchor) {
    (void)anchor;
    (void)safe_top;
    (void)safe_bottom;
    return original_y;
}
