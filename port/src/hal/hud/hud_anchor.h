#ifndef HUD_ANCHOR_H
#define HUD_ANCHOR_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HUD_ANCHOR_LEFT   = 0,
    HUD_ANCHOR_RIGHT  = 1,
    HUD_ANCHOR_CENTER = 2,
    HUD_ANCHOR_TOP    = 3,
    HUD_ANCHOR_BOTTOM = 4,
} HudAnchor;

/* Adjust an X coordinate for the current aspect ratio and safe area.
 * anchor selects which edge the element is pinned to. */
int hud_anchor_x(int original_x, HudAnchor anchor);

/* Adjust a Y coordinate (safe area only; Y is not affected by aspect). */
int hud_anchor_y(int original_y, HudAnchor anchor);

/* Set the safe-area insets (pixels from each edge). Called by the platform. */
void hud_set_safe_area(int left, int top, int right, int bottom);

#ifdef __cplusplus
}
#endif

#endif /* HUD_ANCHOR_H */
