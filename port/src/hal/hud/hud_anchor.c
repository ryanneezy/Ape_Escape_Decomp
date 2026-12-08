#include "hud_anchor.h"
#include "widescreen.h"

#define BASE_WIDTH  320
#define BASE_HEIGHT 256

static int safe_left, safe_top, safe_right, safe_bottom;

void hud_set_safe_area(int left, int top, int right, int bottom) {
    safe_left   = left;
    safe_top    = top;
    safe_right  = right;
    safe_bottom = bottom;
}

int hud_anchor_x(int original_x, HudAnchor anchor) {
    int ws_w = ws_screen_width();
    if (ws_w <= BASE_WIDTH) return original_x;

    int extra = ws_w - BASE_WIDTH;
    int half  = extra / 2;

    switch (anchor) {
    case HUD_ANCHOR_LEFT:
        return original_x + safe_left;
    case HUD_ANCHOR_RIGHT:
        return original_x + extra - safe_right;
    case HUD_ANCHOR_CENTER:
        return original_x + half;
    default:
        return original_x;
    }
}

int hud_anchor_y(int original_y, HudAnchor anchor) {
    switch (anchor) {
    case HUD_ANCHOR_TOP:
        return original_y + safe_top;
    case HUD_ANCHOR_BOTTOM:
        return original_y - safe_bottom;
    default:
        return original_y;
    }
}
