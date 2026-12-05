#ifndef STATE_TRACE_H
#define STATE_TRACE_H

#include <stdint.h>

void trace_init(const char *out_path, const char *spec_path, uint64_t max_ticks);
void trace_on_vblank(uint64_t vblank);
void trace_on_tick(uint64_t tick, uint64_t vblank);
void trace_close(void);
int  trace_done(void);

#endif
