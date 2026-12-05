#ifndef WIDESCREEN_H
#define WIDESCREEN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Horizontal scale for GTE projection: (4/3) / actual_aspect.
 * At 4:3 returns 1.0, at 16:9 ~0.75, at 19.5:9 ~0.577. */
float ws_get_h_scale(void);

/* Effective screen width for culling at the current aspect.
 * At 4:3 returns 320, at 16:9 ~427, at 19.5:9 ~520. */
int ws_screen_width(void);

/* True when aspect ratio differs from 4:3. */
int ws_is_widescreen(void);

#ifdef __cplusplus
}
#endif

#endif /* WIDESCREEN_H */
