/* vram.c: CPU-side VRAM shadow (1024x512x16 bit, R5G5B5 + mask bit).
 * LoadImage/StoreImage/MoveImage/ClearImage operate on this buffer.
 * The Metal renderer uploads dirty regions to its GPU texture. */
#include "vram.h"
#include <string.h>

static uint16_t vram[VRAM_WIDTH * VRAM_HEIGHT];

void vram_init(void) {
    memset(vram, 0, sizeof(vram));
}

uint16_t *vram_ptr(void) {
    return vram;
}

static inline int clamp(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

void vram_fill(int x, int y, int w, int h, uint16_t color) {
    x = clamp(x, 0, VRAM_WIDTH);
    y = clamp(y, 0, VRAM_HEIGHT);
    int x2 = clamp(x + w, 0, VRAM_WIDTH);
    int y2 = clamp(y + h, 0, VRAM_HEIGHT);
    for (int r = y; r < y2; r++)
        for (int c = x; c < x2; c++)
            vram[r * VRAM_WIDTH + c] = color;
}

void vram_load(int x, int y, int w, int h, const uint16_t *data) {
    if (!data) return;
    for (int r = 0; r < h; r++) {
        int vy = (y + r) & (VRAM_HEIGHT - 1);
        for (int c = 0; c < w; c++) {
            int vx = (x + c) & (VRAM_WIDTH - 1);
            vram[vy * VRAM_WIDTH + vx] = data[r * w + c];
        }
    }
}

void vram_store(int x, int y, int w, int h, uint16_t *out) {
    if (!out) return;
    for (int r = 0; r < h; r++) {
        int vy = (y + r) & (VRAM_HEIGHT - 1);
        for (int c = 0; c < w; c++) {
            int vx = (x + c) & (VRAM_WIDTH - 1);
            out[r * w + c] = vram[vy * VRAM_WIDTH + vx];
        }
    }
}

void vram_copy(int sx, int sy, int dx, int dy, int w, int h) {
    for (int r = 0; r < h; r++) {
        int sr = (sy + r) & (VRAM_HEIGHT - 1);
        int dr = (dy + r) & (VRAM_HEIGHT - 1);
        for (int c = 0; c < w; c++) {
            int sc = (sx + c) & (VRAM_WIDTH - 1);
            int dc = (dx + c) & (VRAM_WIDTH - 1);
            vram[dr * VRAM_WIDTH + dc] = vram[sr * VRAM_WIDTH + sc];
        }
    }
}
