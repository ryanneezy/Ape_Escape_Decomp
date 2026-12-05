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

#endif
