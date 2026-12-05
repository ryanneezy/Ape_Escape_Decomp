#include "native/port_settings.h"
#include <stdatomic.h>

static _Atomic int vanilla = 0;

int ae_vanilla_mode(void) { return atomic_load(&vanilla); }
void ae_set_vanilla_mode(int on) { atomic_store(&vanilla, on != 0); }
