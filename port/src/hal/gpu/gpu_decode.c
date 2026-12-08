/* gpu_decode.c: GP0 packet decoder and OT walker.
 *
 * Walks the 24-bit linked ordering table in the PSX arena, decodes every GP0
 * packet into a GpuCmd, and passes it to a callback. The hardware DMA does the
 * same walk; we do it on the CPU. */
#include "gpu_decode.h"
#include "native/psx_mem.h"
#include "pgxp.h"
#include "native/perf_signpost.h"
#include <string.h>
#include <stdio.h>

/* Extract fields from GP0 words. */
#define W_CMD(w)   ((uint8_t)((w) >> 24))
#define W_R(w)     ((uint8_t)((w) >>  0))
#define W_G(w)     ((uint8_t)((w) >>  8))
#define W_B(w)     ((uint8_t)((w) >> 16))
#define W_X(w)     ((int16_t)((w) >>  0))
#define W_Y(w)     ((int16_t)((w) >> 16))
#define W_U(w)     ((uint8_t)((w) >>  0))
#define W_V(w)     ((uint8_t)((w) >>  8))
#define W_CLUT(w)  ((uint16_t)((w) >> 16))
#define W_TPAGE(w) ((uint16_t)((w) >> 16))

static void set_vert_xy(GpuVertex *v, uint32_t w, const uint32_t *src) {
    v->x = W_X(w);
    v->y = W_Y(w);
    v->pgxp_valid = 0;
    if (src) {
        psx_addr_t addr = psx_from_host(src);
        if (addr) {
            v->pgxp_valid = pgxp_lookup_vertex(addr, v->x, v->y,
                                                &v->pgxp_x, &v->pgxp_y, &v->pgxp_w);
        }
    }
}

static void set_vert_rgb(GpuVertex *v, uint32_t w) {
    v->r = W_R(w);
    v->g = W_G(w);
    v->b = W_B(w);
}

static void set_vert_uv(GpuVertex *v, uint32_t w) {
    v->u = W_U(w);
    v->v = W_V(w);
}

static void init_cmd(GpuCmd *c, GpuCmdKind kind, const uint32_t *w, int n) {
    memset(c, 0, sizeof(*c));
    c->kind = kind;
    c->raw_count = n < 16 ? n : 16;
    if (n > 0)
        memcpy(c->raw, w, c->raw_count * 4);
    uint8_t code = W_CMD(w[0]);
    c->semi_trans = (code & 0x02) != 0;
    c->shade_tex  = (code & 0x01) != 0;
}

/* Decode polygon: flat (F) or gouraud (G), 3 or 4 verts, optionally textured (T). */
static int decode_poly(const uint32_t *w, int n, GpuCmd *c, int gouraud, int textured, int quad) {
    int nv = quad ? 4 : 3;
    GpuCmdKind kind;
    if (!gouraud && !textured) kind = quad ? GPU_CMD_POLY_F4 : GPU_CMD_POLY_F3;
    else if (!gouraud && textured) kind = quad ? GPU_CMD_POLY_FT4 : GPU_CMD_POLY_FT3;
    else if (gouraud && !textured) kind = quad ? GPU_CMD_POLY_G4 : GPU_CMD_POLY_G3;
    else kind = quad ? GPU_CMD_POLY_GT4 : GPU_CMD_POLY_GT3;

    init_cmd(c, kind, w, n);
    c->n_verts = nv;
    c->textured = textured;

    int i = 0;
    /* Word 0: command + color0 */
    set_vert_rgb(&c->v[0], w[i++]);

    for (int v = 0; v < nv; v++) {
        if (v > 0 && gouraud) {
            set_vert_rgb(&c->v[v], w[i++]);
        } else if (v > 0) {
            c->v[v].r = c->v[0].r;
            c->v[v].g = c->v[0].g;
            c->v[v].b = c->v[0].b;
        }
        if (i >= n) break;
        set_vert_xy(&c->v[v], w[i], &w[i]); i++;
        if (textured && i < n) {
            set_vert_uv(&c->v[v], w[i]);
            if (v == 0) c->v[v].clut = W_CLUT(w[i]);
            if (v == 1) c->v[v].tpage = W_TPAGE(w[i]);
            i++;
        }
    }
    /* Propagate clut/tpage to all vertices */
    for (int v = 0; v < nv; v++) {
        c->v[v].clut = c->v[0].clut;
        c->v[v].tpage = c->v[1].tpage;
    }
    return 1;
}

static int decode_line(const uint32_t *w, int n, GpuCmd *c, int gouraud) {
    init_cmd(c, gouraud ? GPU_CMD_LINE_G2 : GPU_CMD_LINE_F2, w, n);
    c->n_verts = 2;
    int i = 0;
    set_vert_rgb(&c->v[0], w[i++]);
    if (i < n) { set_vert_xy(&c->v[0], w[i], &w[i]); i++; }
    if (gouraud && i < n) set_vert_rgb(&c->v[1], w[i++]);
    else { c->v[1].r = c->v[0].r; c->v[1].g = c->v[0].g; c->v[1].b = c->v[0].b; }
    if (i < n) { set_vert_xy(&c->v[1], w[i], &w[i]); i++; }
    return 1;
}

static int decode_rect(const uint32_t *w, int n, GpuCmd *c, GpuCmdKind kind,
                        int textured, int fixed_w, int fixed_h) {
    init_cmd(c, kind, w, n);
    c->n_verts = 1;
    c->textured = textured;
    int i = 0;
    set_vert_rgb(&c->v[0], w[i++]);
    if (i < n) { set_vert_xy(&c->v[0], w[i], &w[i]); i++; }
    if (textured && i < n) {
        set_vert_uv(&c->v[0], w[i]);
        c->v[0].clut = W_CLUT(w[i]);
        i++;
    }
    if (fixed_w > 0) {
        c->rect_w = fixed_w;
        c->rect_h = fixed_h;
    } else if (i < n) {
        c->rect_w = W_X(w[i]);
        c->rect_h = W_Y(w[i]);
        i++;
    }
    return 1;
}

/* Returns the number of GP0 words consumed (>0), or 0 on failure.
 * The caller should advance by the returned count and decode again
 * when a single OT entry packs multiple GP0 commands (e.g. SprtT
 * embeds a DrawTPage word before the sprite). */
int gpu_decode_packet(const uint32_t *words, int count, GpuCmd *out) {
    if (count < 1) return 0;
    uint8_t cmd = W_CMD(words[0]) & 0xFC; /* mask off semi-trans and shade bits */

    switch (cmd) {
    /* --- Polygons --- */
    case 0x20: decode_poly(words, count, out, 0, 0, 0); return 4;   /* F3  */
    case 0x24: decode_poly(words, count, out, 0, 1, 0); return 7;   /* FT3 */
    case 0x28: decode_poly(words, count, out, 0, 0, 1); return 5;   /* F4  */
    case 0x2C: decode_poly(words, count, out, 0, 1, 1); return 9;   /* FT4 */
    case 0x30: decode_poly(words, count, out, 1, 0, 0); return 6;   /* G3  */
    case 0x34: decode_poly(words, count, out, 1, 1, 0); return 9;   /* GT3 */
    case 0x38: decode_poly(words, count, out, 1, 0, 1); return 8;   /* G4  */
    case 0x3C: decode_poly(words, count, out, 1, 1, 1); return 12;  /* GT4 */

    /* --- Lines --- */
    case 0x40: decode_line(words, count, out, 0); return 3; /* F2 */
    case 0x50: decode_line(words, count, out, 1); return 4; /* G2 */

    /* --- Rectangles (TILE) --- */
    case 0x60: decode_rect(words, count, out, GPU_CMD_RECT,    0, 0,  0);  return 3;
    case 0x68: decode_rect(words, count, out, GPU_CMD_RECT_1,  0, 1,  1);  return 2;
    case 0x70: decode_rect(words, count, out, GPU_CMD_RECT_8,  0, 8,  8);  return 2;
    case 0x78: decode_rect(words, count, out, GPU_CMD_RECT_16, 0, 16, 16); return 2;

    /* --- Sprites (SPRT) --- */
    case 0x64: decode_rect(words, count, out, GPU_CMD_SPRT,    1, 0,  0);  return 4;
    case 0x74: decode_rect(words, count, out, GPU_CMD_SPRT_8,  1, 8,  8);  return 3;
    case 0x7C: decode_rect(words, count, out, GPU_CMD_SPRT_16, 1, 16, 16); return 3;

    /* --- VRAM fill (GP0 02h) --- */
    case 0x00:
        if (W_CMD(words[0]) == 0x02 && count >= 3) {
            init_cmd(out, GPU_CMD_FILL, words, count);
            set_vert_rgb(&out->v[0], words[0]);
            out->v[0].x = W_X(words[1]);
            out->v[0].y = W_Y(words[1]);
            out->rect_w = W_X(words[2]);
            out->rect_h = W_Y(words[2]);
            return 3;
        }
        return 0;

    /* --- VRAM copy (GP0 80h) --- */
    case 0x80: {
        init_cmd(out, GPU_CMD_COPY_VRAM, words, count);
        if (count >= 4) {
            out->v[0].x = W_X(words[1]); out->v[0].y = W_Y(words[1]);
            out->v[1].x = W_X(words[2]); out->v[1].y = W_Y(words[2]);
            out->rect_w = W_X(words[3]); out->rect_h = W_Y(words[3]);
        }
        return 4;
    }

    /* --- CPU->VRAM (GP0 A0h) --- */
    case 0xA0:
        init_cmd(out, GPU_CMD_LOAD_IMAGE, words, count);
        return count; /* header + pixel data fills the rest */

    /* --- VRAM->CPU (GP0 C0h) --- */
    case 0xC0:
        init_cmd(out, GPU_CMD_STORE_IMAGE, words, count);
        return count;

    /* --- GP0 state commands (E1..E6) --- */
    case 0xE0: {
        uint8_t sub = W_CMD(words[0]);
        switch (sub) {
        case 0xE1:
            init_cmd(out, GPU_CMD_DRAW_MODE, words, 1);
            return 1;
        case 0xE2:
            init_cmd(out, GPU_CMD_TEX_WINDOW, words, 1);
            return 1;
        case 0xE3:
            init_cmd(out, GPU_CMD_DRAW_AREA_TL, words, 1);
            return 1;
        case 0xE4:
            init_cmd(out, GPU_CMD_DRAW_AREA_BR, words, 1);
            return 1;
        case 0xE5:
            init_cmd(out, GPU_CMD_DRAW_OFFSET, words, 1);
            return 1;
        case 0xE6:
            init_cmd(out, GPU_CMD_MASK_BIT, words, 1);
            return 1;
        }
        return 0;
    }

    default:
#ifndef NDEBUG
        fprintf(stderr, "gpu_decode: unknown GP0 command 0x%02X (word0=0x%08X, len=%d)\n",
                W_CMD(words[0]), words[0], count);
#endif
        return 0;
    }
}

/* Apply a state-change command to the draw environment. */
static void apply_env(GpuDrawEnv *env, const GpuCmd *cmd) {
    uint32_t w = cmd->raw[0];
    switch (cmd->kind) {
    case GPU_CMD_DRAW_MODE:
        env->tpage = w & 0x1FF;
        env->dither = (w >> 9) & 1;
        env->draw_to_display = (w >> 10) & 1;
        break;
    case GPU_CMD_TEX_WINDOW:
        env->tex_win_mask_x = (w >> 0) & 0x1F;
        env->tex_win_mask_y = (w >> 5) & 0x1F;
        env->tex_win_ofs_x  = (w >> 10) & 0x1F;
        env->tex_win_ofs_y  = (w >> 15) & 0x1F;
        break;
    case GPU_CMD_DRAW_AREA_TL:
        env->draw_x1 = (w >> 0) & 0x3FF;
        env->draw_y1 = (w >> 10) & 0x1FF;
        break;
    case GPU_CMD_DRAW_AREA_BR:
        env->draw_x2 = (w >> 0) & 0x3FF;
        env->draw_y2 = (w >> 10) & 0x1FF;
        break;
    case GPU_CMD_DRAW_OFFSET:
        env->ofs_x = (int16_t)(((w >> 0) & 0x7FF) << 5) >> 5;
        env->ofs_y = (int16_t)(((w >> 11) & 0x7FF) << 5) >> 5;
        break;
    case GPU_CMD_MASK_BIT:
        env->set_mask = (w >> 0) & 1;
        env->check_mask = (w >> 1) & 1;
        break;
    default:
        break;
    }
}

int gpu_walk_ot(const uint32_t *ot_entry, GpuDrawEnv *env, gpu_cmd_cb cb, void *user) {
    if (!ot_entry) return 0;

    perf_signpost_begin(PERF_GPU_DECODE);
    int cmd_count = 0;
    uint32_t tag = *ot_entry;
    int safety = 1024 * 1024;

    uintptr_t addr_base = (uintptr_t)ot_entry & ~(uintptr_t)0xFFFFFF;

    while (safety-- > 0) {
        uint8_t len  = (tag >> 24) & 0xFF;
        uint32_t link = tag & 0x00FFFFFF;

        if (len > 0 && len <= 32) {
            const uint32_t *words = ot_entry + 1;
            int remaining = len;
            while (remaining > 0) {
                GpuCmd cmd;
                int consumed = gpu_decode_packet(words, remaining, &cmd);
                if (consumed <= 0) break;
                if (cmd.kind >= GPU_CMD_DRAW_MODE && cmd.kind <= GPU_CMD_MASK_BIT && env)
                    apply_env(env, &cmd);
                if (cb)
                    cb(&cmd, user);
                cmd_count++;
                words += consumed;
                remaining -= consumed;
            }
        } else if (len > 32) {
            break;
        }

        if (link == 0x00FFFFFF) {
            break;
        }

        const uint32_t *next = (const uint32_t *)(addr_base | (uintptr_t)link);
        {
            extern uintptr_t _tag24_lo, _tag24_hi;
            uintptr_t a = (uintptr_t)next;
            if (a < _tag24_lo || a >= _tag24_hi || (a & 3))
                break;
        }

        ot_entry = next;
        tag = *ot_entry;
    }

    perf_signpost_end(PERF_GPU_DECODE);
    return cmd_count;
}
