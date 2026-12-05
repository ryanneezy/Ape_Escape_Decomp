#include "native/port_settings.h"
#include <stdatomic.h>

static _Atomic int vanilla = 0;
static _Atomic int interp_mode = AE_INTERP_OFF;
static _Atomic int fps_cap = 0;

int ae_vanilla_mode(void) { return atomic_load(&vanilla); }
void ae_set_vanilla_mode(int on) { atomic_store(&vanilla, on != 0); }

AeInterpMode ae_interp_mode(void) { return (AeInterpMode)atomic_load(&interp_mode); }
void ae_set_interp_mode(AeInterpMode mode) { atomic_store(&interp_mode, (int)mode); }

int ae_fps_cap(void) { return atomic_load(&fps_cap); }
void ae_set_fps_cap(int cap) { atomic_store(&fps_cap, cap); }

static _Atomic int resolution_scale = 1;

int ae_resolution_scale(void) { return atomic_load(&resolution_scale); }
void ae_set_resolution_scale(int scale) { atomic_store(&resolution_scale, scale); }

static _Atomic int touch_hud = AE_TOUCH_AUTO;

AeTouchHudMode ae_touch_hud(void) { return (AeTouchHudMode)atomic_load(&touch_hud); }
void ae_set_touch_hud(AeTouchHudMode mode) { atomic_store(&touch_hud, (int)mode); }

static _Atomic int tex_filter = AE_TEX_NEAREST;

AeTexFilter ae_tex_filter(void) { return (AeTexFilter)atomic_load(&tex_filter); }
void ae_set_tex_filter(AeTexFilter mode) { atomic_store(&tex_filter, (int)mode); }
