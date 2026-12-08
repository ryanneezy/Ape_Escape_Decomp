#ifndef WS_CULL_H
#define WS_CULL_H

#include "widescreen.h"
#include "native/port_settings.h"

/* Widescreen-aware X culling bound. Original PS1 value passed in;
 * returned unchanged in vanilla mode or 4:3, widened otherwise. */
static inline int ws_cull_x(int original) {
    if (ae_vanilla_mode()) return original;
    int ws_w = ws_screen_width();
    if (ws_w <= 320) return original;
    int margin = original - 320;
    if (margin < 0) margin = 0;
    return ws_w + margin;
}

/* Draw distance multiplier: 1.0 at original, up to 2.0 at ultra. */
static inline int ws_draw_dist_scale(int original_lim) {
    if (ae_vanilla_mode()) return original_lim;
    int level = ae_draw_distance();
    if (level <= 0) return original_lim;
    if (level == 1) return original_lim + (original_lim >> 1);
    return original_lim * 2;
}

#endif /* WS_CULL_H */
