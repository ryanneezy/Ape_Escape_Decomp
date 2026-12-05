#ifndef VRAM_H
#define VRAM_H

#include "gpu_types.h"

void     vram_init(void);
uint16_t *vram_ptr(void);
void     vram_fill(int x, int y, int w, int h, uint16_t color);
void     vram_load(int x, int y, int w, int h, const uint16_t *data);
void     vram_store(int x, int y, int w, int h, uint16_t *out);
void     vram_copy(int sx, int sy, int dx, int dy, int w, int h);

#endif
