/* ref_raster.c: CPU reference rasterizer — exact PS1 behavior at 1x.
 *
 * Rasterizes decoded GpuCmd into the VRAM shadow. Used for tests and render
 * diffs against Redux screenshots. Performance is not a goal — correctness is. */
#include "ref_raster.h"
#include "gpu_decode.h"
#include "vram.h"
#include <string.h>

/* ---- Helpers ---- */

static inline int min2(int a, int b) { return a < b ? a : b; }
static inline int max2(int a, int b) { return a > b ? a : b; }
static inline int clamp_i(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* PS1 semi-transparency modes. */
static inline uint16_t blend_semi(uint16_t back, uint16_t front, int mode) {
    int br = back & 0x1F, bg = (back >> 5) & 0x1F, bb = (back >> 10) & 0x1F;
    int fr = front & 0x1F, fg = (front >> 5) & 0x1F, fb = (front >> 10) & 0x1F;
    int r, g, b;
    switch (mode) {
    case 0: /* 0.5*B + 0.5*F */
        r = (br + fr) >> 1; g = (bg + fg) >> 1; b = (bb + fb) >> 1; break;
    case 1: /* B + F */
        r = min2(br + fr, 31); g = min2(bg + fg, 31); b = min2(bb + fb, 31); break;
    case 2: /* B - F */
        r = max2(br - fr, 0); g = max2(bg - fg, 0); b = max2(bb - fb, 0); break;
    case 3: /* B + 0.25*F */
        r = min2(br + (fr >> 2), 31); g = min2(bg + (fg >> 2), 31); b = min2(bb + (fb >> 2), 31); break;
    default: r = fr; g = fg; b = fb; break;
    }
    return (uint16_t)(r | (g << 5) | (b << 10));
}

static inline uint16_t rgb8_to_vram(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10));
}

/* Texture page base X/Y from tpage bits. */
static inline int tpage_x(uint16_t tp) { return ((tp & 0xF) * 64); }
static inline int tpage_y(uint16_t tp) { return ((tp >> 4) & 1) * 256; }
static inline int tpage_mode(uint16_t tp) { return (tp >> 7) & 3; }
static inline int tpage_semi(uint16_t tp) { return (tp >> 5) & 3; }

/* CLUT position. */
static inline int clut_x(uint16_t cl) { return (cl & 0x3F) * 16; }
static inline int clut_y(uint16_t cl) { return (cl >> 6); }

uint16_t ref_read_texel(int u, int v, uint16_t tpage, uint16_t clut,
                         const uint16_t *vram) {
    int tx = tpage_x(tpage);
    int ty = tpage_y(tpage);
    int mode = tpage_mode(tpage);
    int cx = clut_x(clut);
    int cy = clut_y(clut);

    if (mode == 0) {
        /* 4-bit CLUT */
        int addr = (ty + v) * 1024 + tx + (u / 4);
        uint16_t texword = vram[addr & (1024 * 512 - 1)];
        int nibble = (texword >> ((u & 3) * 4)) & 0xF;
        int caddr = cy * 1024 + cx + nibble;
        return vram[caddr & (1024 * 512 - 1)];
    } else if (mode == 1) {
        /* 8-bit CLUT */
        int addr = (ty + v) * 1024 + tx + (u / 2);
        uint16_t texword = vram[addr & (1024 * 512 - 1)];
        int idx = (u & 1) ? ((texword >> 8) & 0xFF) : (texword & 0xFF);
        int caddr = cy * 1024 + cx + idx;
        return vram[caddr & (1024 * 512 - 1)];
    } else {
        /* 15-bit direct */
        int addr = (ty + v) * 1024 + tx + u;
        return vram[addr & (1024 * 512 - 1)];
    }
}

/* ---- Pixel writer ---- */

static void put_pixel(int x, int y, uint16_t color, int semi_trans, int semi_mode,
                       const GpuDrawEnv *env) {
    if (x < env->draw_x1 || x > env->draw_x2) return;
    if (y < env->draw_y1 || y > env->draw_y2) return;
    if (x < 0 || x >= 1024 || y < 0 || y >= 512) return;

    uint16_t *vram = vram_ptr();
    int idx = y * 1024 + x;

    if (env->check_mask && (vram[idx] & 0x8000))
        return;

    if (semi_trans)
        color = blend_semi(vram[idx], color, semi_mode);

    if (env->set_mask)
        color |= 0x8000;

    vram[idx] = color;
}

/* ---- Triangle rasterizer (barycentric, integer) ---- */

static int edge_fn(int ax, int ay, int bx, int by, int px, int py) {
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

static void raster_tri(int x0, int y0, int x1, int y1, int x2, int y2,
                        uint8_t r0, uint8_t g0, uint8_t b0,
                        uint8_t r1, uint8_t g1, uint8_t b1,
                        uint8_t r2, uint8_t g2, uint8_t b2,
                        int gouraud, int textured,
                        uint8_t u0, uint8_t v0, uint8_t u1, uint8_t v1, uint8_t u2, uint8_t v2,
                        uint16_t tpage, uint16_t clut, int shade_tex,
                        int semi_trans, const GpuDrawEnv *env) {
    /* Bounding box */
    int minx = min2(x0, min2(x1, x2));
    int miny = min2(y0, min2(y1, y2));
    int maxx = max2(x0, max2(x1, x2));
    int maxy = max2(y0, max2(y1, y2));

    minx = max2(minx, env->draw_x1);
    miny = max2(miny, env->draw_y1);
    maxx = min2(maxx, env->draw_x2);
    maxy = min2(maxy, env->draw_y2);

    int area = edge_fn(x0, y0, x1, y1, x2, y2);
    if (area == 0) return;
    if (area < 0) { area = -area; }

    int semi_mode = tpage_semi(tpage);

    for (int py = miny; py <= maxy; py++) {
        for (int px = minx; px <= maxx; px++) {
            int w0 = edge_fn(x1, y1, x2, y2, px, py);
            int w1 = edge_fn(x2, y2, x0, y0, px, py);
            int w2 = edge_fn(x0, y0, x1, y1, px, py);

            /* Top-left fill rule approximation */
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;

            uint16_t color;
            if (textured) {
                int tu = (u0 * w0 + u1 * w1 + u2 * w2) / area;
                int tv = (v0 * w0 + v1 * w1 + v2 * w2) / area;
                color = ref_read_texel(tu & 0xFF, tv & 0xFF, tpage, clut, vram_ptr());
                if (color == 0) continue; /* fully transparent texel */
                if (!shade_tex && gouraud) {
                    int sr = (r0 * w0 + r1 * w1 + r2 * w2) / area;
                    int sg = (g0 * w0 + g1 * w1 + g2 * w2) / area;
                    int sb = (b0 * w0 + b1 * w1 + b2 * w2) / area;
                    int cr = color & 0x1F, cg = (color >> 5) & 0x1F, cb = (color >> 10) & 0x1F;
                    cr = min2((cr * sr) >> 7, 31);
                    cg = min2((cg * sg) >> 7, 31);
                    cb = min2((cb * sb) >> 7, 31);
                    color = (uint16_t)(cr | (cg << 5) | (cb << 10));
                } else if (!shade_tex) {
                    int cr = color & 0x1F, cg = (color >> 5) & 0x1F, cb = (color >> 10) & 0x1F;
                    cr = min2((cr * r0) >> 7, 31);
                    cg = min2((cg * g0) >> 7, 31);
                    cb = min2((cb * b0) >> 7, 31);
                    color = (uint16_t)(cr | (cg << 5) | (cb << 10));
                }
            } else if (gouraud) {
                int r = (r0 * w0 + r1 * w1 + r2 * w2) / area;
                int g = (g0 * w0 + g1 * w1 + g2 * w2) / area;
                int b = (b0 * w0 + b1 * w1 + b2 * w2) / area;
                color = rgb8_to_vram(r, g, b);
            } else {
                color = rgb8_to_vram(r0, g0, b0);
            }
            put_pixel(px, py, color, semi_trans, semi_mode, env);
        }
    }
}

/* ---- Rectangle rasterizer ---- */

static void raster_rect(int x, int y, int w, int h,
                          uint8_t r, uint8_t g, uint8_t b,
                          int textured, uint8_t u0, uint8_t v0,
                          uint16_t tpage, uint16_t clut, int shade_tex,
                          int semi_trans, const GpuDrawEnv *env) {
    int semi_mode = tpage_semi(tpage);
    for (int dy = 0; dy < h; dy++) {
        int py = y + dy;
        for (int dx = 0; dx < w; dx++) {
            int px = x + dx;
            uint16_t color;
            if (textured) {
                int tu = (u0 + dx) & 0xFF;
                int tv = (v0 + dy) & 0xFF;
                color = ref_read_texel(tu, tv, tpage, clut, vram_ptr());
                if (color == 0) continue;
                if (!shade_tex) {
                    int cr = color & 0x1F, cg = (color >> 5) & 0x1F, cb = (color >> 10) & 0x1F;
                    cr = min2((cr * r) >> 7, 31);
                    cg = min2((cg * g) >> 7, 31);
                    cb = min2((cb * b) >> 7, 31);
                    color = (uint16_t)(cr | (cg << 5) | (cb << 10));
                }
            } else {
                color = rgb8_to_vram(r, g, b);
            }
            put_pixel(px, py, color, semi_trans, semi_mode, env);
        }
    }
}

/* ---- Line rasterizer (Bresenham) ---- */

static void raster_line(int x0, int y0, int x1, int y1,
                          uint8_t r0, uint8_t g0, uint8_t b0,
                          uint8_t r1, uint8_t g1, uint8_t b1,
                          int gouraud, int semi_trans,
                          uint16_t tpage, const GpuDrawEnv *env) {
    int semi_mode = tpage_semi(tpage);
    int dx = x1 - x0, dy = y1 - y0;
    int adx = dx < 0 ? -dx : dx;
    int ady = dy < 0 ? -dy : dy;
    int steps = max2(adx, ady);
    if (steps == 0) {
        uint16_t c = rgb8_to_vram(r0, g0, b0);
        put_pixel(x0, y0, c, semi_trans, semi_mode, env);
        return;
    }

    for (int i = 0; i <= steps; i++) {
        int px = x0 + dx * i / steps;
        int py = y0 + dy * i / steps;
        uint8_t r, g, b;
        if (gouraud) {
            r = (uint8_t)(r0 + (r1 - r0) * i / steps);
            g = (uint8_t)(g0 + (g1 - g0) * i / steps);
            b = (uint8_t)(b0 + (b1 - b0) * i / steps);
        } else {
            r = r0; g = g0; b = b0;
        }
        put_pixel(px, py, rgb8_to_vram(r, g, b), semi_trans, semi_mode, env);
    }
}

/* ---- Main dispatch ---- */

int ref_raster_cmd(const GpuCmd *cmd, const GpuDrawEnv *env) {
    if (!cmd || !env) return 0;

    switch (cmd->kind) {
    case GPU_CMD_NOP:
        return 0;

    case GPU_CMD_FILL: {
        /* GP0(02h): fills aligned to 16-pixel columns, ignoring clip. */
        int x = cmd->v[0].x & ~0xF;
        int y = cmd->v[0].y;
        int w = ((cmd->rect_w & 0x3FF) + 0xF) & ~0xF;
        int h = cmd->rect_h & 0x1FF;
        uint16_t c = rgb8_to_vram(cmd->v[0].r, cmd->v[0].g, cmd->v[0].b);
        vram_fill(x, y, w, h, c);
        return 1;
    }

    case GPU_CMD_POLY_F3:
    case GPU_CMD_POLY_FT3:
    case GPU_CMD_POLY_G3:
    case GPU_CMD_POLY_GT3: {
        int gouraud = (cmd->kind == GPU_CMD_POLY_G3 || cmd->kind == GPU_CMD_POLY_GT3);
        int textured = cmd->textured;
        const GpuVertex *v = cmd->v;
        raster_tri(v[0].x + env->ofs_x, v[0].y + env->ofs_y,
                   v[1].x + env->ofs_x, v[1].y + env->ofs_y,
                   v[2].x + env->ofs_x, v[2].y + env->ofs_y,
                   v[0].r, v[0].g, v[0].b,
                   v[1].r, v[1].g, v[1].b,
                   v[2].r, v[2].g, v[2].b,
                   gouraud, textured,
                   v[0].u, v[0].v, v[1].u, v[1].v, v[2].u, v[2].v,
                   v[0].tpage, v[0].clut, cmd->shade_tex,
                   cmd->semi_trans, env);
        return 1;
    }

    case GPU_CMD_POLY_F4:
    case GPU_CMD_POLY_FT4:
    case GPU_CMD_POLY_G4:
    case GPU_CMD_POLY_GT4: {
        int gouraud = (cmd->kind == GPU_CMD_POLY_G4 || cmd->kind == GPU_CMD_POLY_GT4);
        int textured = cmd->textured;
        const GpuVertex *v = cmd->v;
        /* Quad = two triangles: (0,1,2) and (1,2,3) */
        raster_tri(v[0].x + env->ofs_x, v[0].y + env->ofs_y,
                   v[1].x + env->ofs_x, v[1].y + env->ofs_y,
                   v[2].x + env->ofs_x, v[2].y + env->ofs_y,
                   v[0].r, v[0].g, v[0].b,
                   v[1].r, v[1].g, v[1].b,
                   v[2].r, v[2].g, v[2].b,
                   gouraud, textured,
                   v[0].u, v[0].v, v[1].u, v[1].v, v[2].u, v[2].v,
                   v[0].tpage, v[0].clut, cmd->shade_tex,
                   cmd->semi_trans, env);
        raster_tri(v[1].x + env->ofs_x, v[1].y + env->ofs_y,
                   v[2].x + env->ofs_x, v[2].y + env->ofs_y,
                   v[3].x + env->ofs_x, v[3].y + env->ofs_y,
                   v[1].r, v[1].g, v[1].b,
                   v[2].r, v[2].g, v[2].b,
                   v[3].r, v[3].g, v[3].b,
                   gouraud, textured,
                   v[1].u, v[1].v, v[2].u, v[2].v, v[3].u, v[3].v,
                   v[1].tpage, v[1].clut, cmd->shade_tex,
                   cmd->semi_trans, env);
        return 1;
    }

    case GPU_CMD_LINE_F2:
    case GPU_CMD_LINE_G2: {
        int gouraud = (cmd->kind == GPU_CMD_LINE_G2);
        const GpuVertex *v = cmd->v;
        raster_line(v[0].x + env->ofs_x, v[0].y + env->ofs_y,
                    v[1].x + env->ofs_x, v[1].y + env->ofs_y,
                    v[0].r, v[0].g, v[0].b,
                    v[1].r, v[1].g, v[1].b,
                    gouraud, cmd->semi_trans, env->tpage, env);
        return 1;
    }

    case GPU_CMD_RECT:
    case GPU_CMD_RECT_1:
    case GPU_CMD_RECT_8:
    case GPU_CMD_RECT_16:
        raster_rect(cmd->v[0].x + env->ofs_x, cmd->v[0].y + env->ofs_y,
                    cmd->rect_w, cmd->rect_h,
                    cmd->v[0].r, cmd->v[0].g, cmd->v[0].b,
                    0, 0, 0, env->tpage, 0, 0,
                    cmd->semi_trans, env);
        return 1;

    case GPU_CMD_SPRT:
    case GPU_CMD_SPRT_8:
    case GPU_CMD_SPRT_16:
        raster_rect(cmd->v[0].x + env->ofs_x, cmd->v[0].y + env->ofs_y,
                    cmd->rect_w, cmd->rect_h,
                    cmd->v[0].r, cmd->v[0].g, cmd->v[0].b,
                    1, cmd->v[0].u, cmd->v[0].v,
                    env->tpage, cmd->v[0].clut, cmd->shade_tex,
                    cmd->semi_trans, env);
        return 1;

    case GPU_CMD_COPY_VRAM:
        vram_copy(cmd->v[0].x, cmd->v[0].y, cmd->v[1].x, cmd->v[1].y,
                  cmd->rect_w, cmd->rect_h);
        return 1;

    /* State-only commands: handled by apply_env in gpu_walk_ot, nothing to rasterize. */
    case GPU_CMD_DRAW_MODE:
    case GPU_CMD_TEX_WINDOW:
    case GPU_CMD_DRAW_AREA_TL:
    case GPU_CMD_DRAW_AREA_BR:
    case GPU_CMD_DRAW_OFFSET:
    case GPU_CMD_MASK_BIT:
    case GPU_CMD_LOAD_IMAGE:
    case GPU_CMD_STORE_IMAGE:
        return 0;

    default:
        return 0;
    }
}

/* Callback for ref_raster_ot */
static const GpuDrawEnv *raster_env_ptr;
static void raster_cb(const GpuCmd *cmd, void *user) {
    (void)user;
    ref_raster_cmd(cmd, raster_env_ptr);
}

int ref_raster_ot(const uint32_t *ot_head, GpuDrawEnv *env) {
    raster_env_ptr = env;
    return gpu_walk_ot(ot_head, env, raster_cb, NULL);
}
