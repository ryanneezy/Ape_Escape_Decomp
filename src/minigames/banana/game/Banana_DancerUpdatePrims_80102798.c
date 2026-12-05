#include "ctx.h"
#include "libgpu.h"
#include "banana.h"

#define SETQ(p, k, w, h)                                  \
    (p)->x0 = o->pos[k].x + o->off[k].x;                  \
    (p)->y0 = o->pos[k].y + o->off[k].y;                  \
    (p)->x1 = o->pos[k].x + o->off[k].x + (w);            \
    (p)->y1 = o->pos[k].y + o->off[k].y;                  \
    (p)->x2 = o->pos[k].x + o->off[k].x;                  \
    (p)->y2 = o->pos[k].y + o->off[k].y + (h);            \
    (p)->x3 = o->pos[k].x + o->off[k].x + (w);            \
    (p)->y3 = o->pos[k].y + o->off[k].y + (h)

void Banana_DancerUpdatePrims_80102798(BananaDancer *o, s32 idx) {
    POLY_FT4 *p;
    POLY_FT4 *b;

    b = (POLY_FT4 *)(idx * 0xF0 + PTOI(s32, o));
    p = &b[3];
    SETQ(p, 3, 0x3A, 0x2F);
    p = &b[2];
    SETQ(p, 2, 0x2C, 0x26);
    p = &b[1];
    SETQ(p, 1, 0x14, 0x17);
    p = &b[0];
    SETQ(p, 0, 0x14, 0x15);
    p = &b[4];
    SETQ(p, 4, 0x1E, 0x1E);
    b += 5; p = b;
    SETQ(p, 5, 0x1E, 0x1E);
}
