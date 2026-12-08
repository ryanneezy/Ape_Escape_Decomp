#include "native/port_settings.h"
#include <stdatomic.h>
#include <string.h>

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

static _Atomic int msaa_samples = 1;

int ae_msaa_samples(void) { return atomic_load(&msaa_samples); }
void ae_set_msaa_samples(int samples) {
    if (samples != 1 && samples != 2 && samples != 4) samples = 1;
    atomic_store(&msaa_samples, samples);
}

static _Atomic int dither_mode = AE_DITHER_ORIGINAL;

AeDitherMode ae_dither_mode(void) { return (AeDitherMode)atomic_load(&dither_mode); }
void ae_set_dither_mode(AeDitherMode mode) { atomic_store(&dither_mode, (int)mode); }

static _Atomic int crt_filter = AE_CRT_OFF;

AeCrtFilter ae_crt_filter(void) { return (AeCrtFilter)atomic_load(&crt_filter); }
void ae_set_crt_filter(AeCrtFilter filter) { atomic_store(&crt_filter, (int)filter); }

static _Atomic int tex_dump_on = 0;
static char tex_pack_name[256] = {0};

int ae_tex_dump(void) { return atomic_load(&tex_dump_on); }
void ae_set_tex_dump(int on) { atomic_store(&tex_dump_on, on != 0); }

const char *ae_tex_pack(void) { return tex_pack_name[0] ? tex_pack_name : NULL; }
void ae_set_tex_pack(const char *name) {
    if (!name) { tex_pack_name[0] = 0; return; }
    size_t len = strlen(name);
    if (len >= sizeof(tex_pack_name)) len = sizeof(tex_pack_name) - 1;
    memcpy(tex_pack_name, name, len);
    tex_pack_name[len] = 0;
}

static _Atomic int aspect_num = 4;
static _Atomic int aspect_den = 3;

int ae_aspect_ratio_num(void) { return atomic_load(&aspect_num); }
int ae_aspect_ratio_den(void) { return atomic_load(&aspect_den); }
void ae_set_aspect_ratio(int num, int den) {
    if (num <= 0) num = 4;
    if (den <= 0) den = 3;
    atomic_store(&aspect_num, num);
    atomic_store(&aspect_den, den);
}

static _Atomic int draw_distance = 0;

int ae_draw_distance(void) { return atomic_load(&draw_distance); }
void ae_set_draw_distance(int level) {
    if (level < 0) level = 0;
    if (level > 2) level = 2;
    atomic_store(&draw_distance, level);
}

static _Atomic int audio_ff_mode = AE_AUDIO_FF_MUTE;

AeAudioFfMode ae_audio_ff_mode(void) { return (AeAudioFfMode)atomic_load(&audio_ff_mode); }
void ae_set_audio_ff_mode(AeAudioFfMode mode) { atomic_store(&audio_ff_mode, (int)mode); }
