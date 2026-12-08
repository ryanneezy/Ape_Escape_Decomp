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

/* MSAA samples (T84). 1=off, 2=2x, 4=4x. Vanilla forces 1. */
int ae_msaa_samples(void);
void ae_set_msaa_samples(int samples);

/* Dithering mode (T84). */
typedef enum {
    AE_DITHER_OFF      = 0,
    AE_DITHER_ORIGINAL = 1,  /* PS1 4x4 Bayer, quantize to 5bpc */
    AE_DITHER_SCALED   = 2,  /* same pattern at display resolution */
} AeDitherMode;

AeDitherMode ae_dither_mode(void);
void ae_set_dither_mode(AeDitherMode mode);

/* CRT filter (T84). */
typedef enum {
    AE_CRT_OFF       = 0,
    AE_CRT_SCANLINES = 1,
    AE_CRT_APERTURE  = 2,
} AeCrtFilter;

AeCrtFilter ae_crt_filter(void);
void ae_set_crt_filter(AeCrtFilter filter);

/* Texture dump mode (T83). 0=off, 1=dump unique textures to disk. */
int ae_tex_dump(void);
void ae_set_tex_dump(int on);

/* Active texture pack name (T83). NULL or "" = none. */
const char *ae_tex_pack(void);
void ae_set_tex_pack(const char *name);

/* Aspect ratio (T80). Stored as numerator/denominator. Default 4:3. */
int ae_aspect_ratio_num(void);
int ae_aspect_ratio_den(void);
void ae_set_aspect_ratio(int num, int den);

/* Draw distance (T80). 0=original, 1=far, 2=ultra. */
int ae_draw_distance(void);
void ae_set_draw_distance(int level);

/* Audio fast-forward mode (T32). What to do with audio during fast-forward. */
typedef enum {
    AE_AUDIO_FF_MUTE  = 0,  /* silence audio during fast-forward (default) */
    AE_AUDIO_FF_PITCH = 1,  /* let it play pitched up */
} AeAudioFfMode;

AeAudioFfMode ae_audio_ff_mode(void);
void ae_set_audio_ff_mode(AeAudioFfMode mode);

#endif
