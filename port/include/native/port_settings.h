#ifndef PORT_SETTINGS_H
#define PORT_SETTINGS_H

/* Runtime settings for the native port.
 * ae_vanilla_mode() returns true when the port must behave identically to the
 * PS1 original (trace-compatible, no QoL skips). */
int ae_vanilla_mode(void);
void ae_set_vanilla_mode(int on);

/* Video interpolation mode (T60). */
typedef enum {
    AE_INTERP_OFF    = 0,  /* no interpolation, raw 25 Hz ticks */
    AE_INTERP_CAMERA = 1,  /* interpolate camera only */
    AE_INTERP_FULL   = 2,  /* interpolate camera + objects */
} AeInterpMode;

AeInterpMode ae_interp_mode(void);
void ae_set_interp_mode(AeInterpMode mode);

/* FPS cap. 0 = match display, -1 = uncapped. */
int ae_fps_cap(void);
void ae_set_fps_cap(int cap);

/* Touch HUD visibility (T51). 0=auto (hide when controller), 1=always, 2=never. */
typedef enum {
    AE_TOUCH_AUTO   = 0,
    AE_TOUCH_ALWAYS = 1,
    AE_TOUCH_NEVER  = 2,
} AeTouchHudMode;

AeTouchHudMode ae_touch_hud(void);
void ae_set_touch_hud(AeTouchHudMode mode);

/* Resolution scale (T82). 1=PS1 (1024x512), 2=2x, 4=4x, 0=native display. */
int ae_resolution_scale(void);
void ae_set_resolution_scale(int scale);

/* Texture filtering (T83). 0=nearest (PS1 original), 1=bilinear (PS1-aware). */
typedef enum {
    AE_TEX_NEAREST  = 0,
    AE_TEX_BILINEAR = 1,
} AeTexFilter;

AeTexFilter ae_tex_filter(void);
void ae_set_tex_filter(AeTexFilter mode);

#endif
