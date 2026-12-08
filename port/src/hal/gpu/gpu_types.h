#ifndef GPU_TYPES_H
#define GPU_TYPES_H

#include <stdint.h>

/* PS1 VRAM: 1024x512 pixels, 16 bits per pixel (R5G5B5+mask). */
#define VRAM_WIDTH  1024
#define VRAM_HEIGHT 512

/* Decoded GPU draw command kinds. */
typedef enum {
    GPU_CMD_NOP = 0,
    GPU_CMD_FILL,           /* GP0(02h) fill rectangle in VRAM */
    GPU_CMD_POLY_F3,        /* flat-shaded triangle */
    GPU_CMD_POLY_F4,        /* flat-shaded quad */
    GPU_CMD_POLY_FT3,       /* flat-shaded textured triangle */
    GPU_CMD_POLY_FT4,       /* flat-shaded textured quad */
    GPU_CMD_POLY_G3,        /* gouraud-shaded triangle */
    GPU_CMD_POLY_G4,        /* gouraud-shaded quad */
    GPU_CMD_POLY_GT3,       /* gouraud-shaded textured triangle */
    GPU_CMD_POLY_GT4,       /* gouraud-shaded textured quad */
    GPU_CMD_LINE_F2,        /* flat-shaded line */
    GPU_CMD_LINE_G2,        /* gouraud-shaded line */
    GPU_CMD_RECT,           /* rectangle (TILE) */
    GPU_CMD_RECT_1,         /* 1x1 dot */
    GPU_CMD_RECT_8,         /* 8x8 tile */
    GPU_CMD_RECT_16,        /* 16x16 tile */
    GPU_CMD_SPRT,           /* sprite (variable size) */
    GPU_CMD_SPRT_8,         /* 8x8 sprite */
    GPU_CMD_SPRT_16,        /* 16x16 sprite */
    GPU_CMD_COPY_VRAM,      /* GP0(80h) VRAM-to-VRAM copy */
    GPU_CMD_LOAD_IMAGE,     /* GP0(A0h) CPU-to-VRAM */
    GPU_CMD_STORE_IMAGE,    /* GP0(C0h) VRAM-to-CPU */
    GPU_CMD_DRAW_MODE,      /* GP0(E1h) draw mode / texture page */
    GPU_CMD_TEX_WINDOW,     /* GP0(E2h) texture window */
    GPU_CMD_DRAW_AREA_TL,   /* GP0(E3h) draw area top-left */
    GPU_CMD_DRAW_AREA_BR,   /* GP0(E4h) draw area bottom-right */
    GPU_CMD_DRAW_OFFSET,    /* GP0(E5h) drawing offset */
    GPU_CMD_MASK_BIT,       /* GP0(E6h) mask bit setting */
} GpuCmdKind;

/* A vertex with position, color, and texcoord. */
typedef struct {
    int16_t x, y;
    uint8_t r, g, b;
    uint8_t u, v;
    uint16_t clut;          /* CLUT x/y packed */
    uint16_t tpage;         /* texture page */
    float pgxp_x, pgxp_y, pgxp_w;  /* PGXP float position + 1/z (T81) */
    int   pgxp_valid;               /* nonzero if pgxp data is usable */
} GpuVertex;

/* One decoded GPU command.  Polygons use 3 or 4 vertices. */
typedef struct {
    GpuCmdKind kind;
    uint8_t  semi_trans;    /* semi-transparency enable */
    uint8_t  shade_tex;     /* raw texture (no shading) */
    uint8_t  n_verts;       /* 2 (line), 3 (tri), 4 (quad) */
    uint8_t  textured;
    GpuVertex v[4];
    int16_t  rect_w, rect_h;   /* for RECT/SPRT */
    uint32_t raw[16];       /* raw GP0 words for debugging */
    int      raw_count;
} GpuCmd;

/* Draw environment state tracked by GP0(E1..E6) and PutDrawEnv. */
typedef struct {
    int16_t  draw_x1, draw_y1;      /* draw area top-left */
    int16_t  draw_x2, draw_y2;      /* draw area bottom-right */
    int16_t  ofs_x, ofs_y;          /* drawing offset */
    uint16_t tpage;                  /* current texture page (GP0 E1) */
    uint8_t  tex_win_mask_x, tex_win_mask_y;
    uint8_t  tex_win_ofs_x, tex_win_ofs_y;
    uint8_t  set_mask;              /* force mask bit on written pixels */
    uint8_t  check_mask;            /* don't draw to masked pixels */
    uint8_t  dither;
    uint8_t  draw_to_display;       /* allow drawing in display area */
    uint8_t  clear;                 /* isbg: auto-clear on DrawOTag */
    uint8_t  clear_r, clear_g, clear_b;
} GpuDrawEnv;

/* Display environment. */
typedef struct {
    int16_t  disp_x, disp_y;       /* display area start in VRAM */
    int16_t  disp_w, disp_h;       /* display resolution */
    uint8_t  disp_enabled;         /* display mask (SetDispMask) */
} GpuDispEnv;

/* Callback for each decoded command during OT walk. */
typedef void (*gpu_cmd_cb)(const GpuCmd *cmd, void *user);

#endif /* GPU_TYPES_H */
