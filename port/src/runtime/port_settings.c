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
