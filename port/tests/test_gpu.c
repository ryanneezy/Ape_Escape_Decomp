/* test_gpu.c: unit tests for GPU HLE (ClearOTagR, AddPrim, OT walk, VRAM). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "ctx.h"
#include "libgpu.h"
#include "native/psx_mem.h"

/* Forward decls for gpu_decode (C linkage). */
#include "gpu_types.h"
#include "gpu_decode.h"
#include "vram.h"
#include "ref_raster.h"

static int fail_count = 0;
#define TEST(name) static void name(void)
#define ASSERT(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); \
        fail_count++; \
    } \
} while(0)

/* Allocate inside the PSX arena so psx_from_host works. */
static void *arena_alloc(size_t bytes) {
    static uint32_t bump = 0x800A0000u; /* safe area in arena */
    void *p = psx_to_host(bump);
    bump += (uint32_t)((bytes + 3) & ~3u);
    return p;
}

static uint32_t arena_bump_reset = 0x800A0000u;
static void arena_reset(void) {
    /* Reset bump for next test (we don't actually need to clear, just reset offset) */
    arena_bump_reset = 0x800A0000u;
}

/* ---- ClearOTagR ---- */
TEST(test_clearotagr) {
    u32 *ot = (u32 *)arena_alloc(8 * sizeof(u32));
    memset(ot, 0xCC, 8 * sizeof(u32));
    ClearOTagR(ot, 8);

    /* ot[0] is terminator */
    ASSERT((ot[0] & 0x00FFFFFF) == 0x00FFFFFF, "ot[0] should be terminator");
    ASSERT((ot[0] >> 24) == 0, "ot[0] len should be 0");

    /* ot[i] points to ot[i-1] */
    for (int i = 1; i < 8; i++) {
        uint32_t expected = psx_from_host(&ot[i-1]) & 0x00FFFFFF;
        uint32_t got = ot[i] & 0x00FFFFFF;
        ASSERT(got == expected, "ot[i] should link to ot[i-1]");
        ASSERT((ot[i] >> 24) == 0, "ot[i] len should be 0");
    }
}

/* ---- AddPrim ---- */
TEST(test_addprim) {
    u32 *ot = (u32 *)arena_alloc(4 * sizeof(u32));
    ClearOTagR(ot, 4);

    /* Create a fake POLY_F4 primitive in the arena. */
    POLY_F4 *prim = (POLY_F4 *)arena_alloc(sizeof(POLY_F4));
    memset(prim, 0, sizeof(POLY_F4));
    prim->code = GPU_CODE_POLY_F4;
    prim->r0 = 0xFF; prim->g0 = 0x00; prim->b0 = 0x00;
    prim->x0 = 10; prim->y0 = 20;
    prim->x1 = 30; prim->y1 = 20;
    prim->x2 = 10; prim->y2 = 40;
    prim->x3 = 30; prim->y3 = 40;
    /* Set len for a POLY_F4: 4 words after tag */
    prim->tag = (4 << 24);

    /* Add to ot[2] (middle of OT). */
    AddPrim(&ot[2], prim);

    /* ot[2]'s link should now point to prim */
    uint32_t prim_addr = psx_from_host(prim) & 0x00FFFFFF;
    ASSERT((ot[2] & 0x00FFFFFF) == prim_addr, "ot[2] should link to prim");

    /* prim's link should point to what ot[2] used to point to (ot[1]) */
    uint32_t ot1_addr = psx_from_host(&ot[1]) & 0x00FFFFFF;
    ASSERT((prim->tag & 0x00FFFFFF) == ot1_addr, "prim should link to ot[1]");
}

/* ---- OT Walk ---- */
static int walk_count;
static GpuCmd last_cmd;
static void walk_cb(const GpuCmd *cmd, void *user) {
    (void)user;
    walk_count++;
    last_cmd = *cmd;
}

TEST(test_ot_walk) {
    u32 *ot = (u32 *)arena_alloc(4 * sizeof(u32));
    ClearOTagR(ot, 4);

    /* Create a POLY_F4 and add to ot[2]. */
    POLY_F4 *prim = (POLY_F4 *)arena_alloc(sizeof(POLY_F4));
    memset(prim, 0, sizeof(POLY_F4));
    prim->tag = (4 << 24);
    prim->code = GPU_CODE_POLY_F4;
    prim->r0 = 0x80; prim->g0 = 0x40; prim->b0 = 0x20;
    prim->x0 = 100; prim->y0 = 200;
    prim->x1 = 150; prim->y1 = 200;
    prim->x2 = 100; prim->y2 = 250;
    prim->x3 = 150; prim->y3 = 250;
    AddPrim(&ot[2], prim);

    /* Walk from head (ot[3]) */
    walk_count = 0;
    memset(&last_cmd, 0, sizeof(last_cmd));
    GpuDrawEnv env;
    memset(&env, 0, sizeof(env));
    int n = gpu_walk_ot(&ot[3], &env, walk_cb, NULL);

    ASSERT(n == 1, "should decode 1 command");
    ASSERT(walk_count == 1, "callback should fire once");
    ASSERT(last_cmd.kind == GPU_CMD_POLY_F4, "should decode as POLY_F4");
    ASSERT(last_cmd.n_verts == 4, "POLY_F4 has 4 verts");
    ASSERT(last_cmd.v[0].r == 0x80, "vertex 0 red");
    ASSERT(last_cmd.v[0].x == 100, "vertex 0 x");
    ASSERT(last_cmd.v[0].y == 200, "vertex 0 y");
}

/* ---- VRAM fill + store ---- */
TEST(test_vram_fill) {
    vram_init();

    uint16_t color = (31 << 0) | (0 << 5) | (0 << 10); /* red R5G5B5 */
    vram_fill(0, 0, 4, 4, color);

    uint16_t buf[16];
    vram_store(0, 0, 4, 4, buf);
    for (int i = 0; i < 16; i++) {
        ASSERT(buf[i] == color, "vram pixel should be red");
    }

    /* Check outside the fill area is still zero */
    uint16_t buf2[4];
    vram_store(4, 0, 2, 2, buf2);
    for (int i = 0; i < 4; i++) {
        ASSERT(buf2[i] == 0, "vram pixel outside fill should be 0");
    }
}

/* ---- VRAM load + store roundtrip ---- */
TEST(test_vram_load_store) {
    vram_init();

    uint16_t src[8] = { 0x1111, 0x2222, 0x3333, 0x4444, 0x5555, 0x6666, 0x7777, 0x0000 };
    vram_load(100, 100, 4, 2, src);

    uint16_t dst[8];
    vram_store(100, 100, 4, 2, dst);
    ASSERT(memcmp(src, dst, sizeof(src)) == 0, "load/store roundtrip");
}

/* ---- VRAM copy ---- */
TEST(test_vram_copy) {
    vram_init();

    uint16_t src[4] = { 0xAAAA, 0xBBBB, 0xCCCC, 0xDDDD };
    vram_load(0, 0, 2, 2, src);
    vram_copy(0, 0, 10, 10, 2, 2);

    uint16_t dst[4];
    vram_store(10, 10, 2, 2, dst);
    ASSERT(memcmp(src, dst, sizeof(src)) == 0, "vram copy");
}

/* ---- GP0 decode: draw mode (E1) ---- */
TEST(test_decode_draw_mode) {
    uint32_t words[1] = { 0xE1000209 }; /* tpage=0x09, dither=1 */
    GpuCmd cmd;
    int ok = gpu_decode_packet(words, 1, &cmd);
    ASSERT(ok == 1, "should decode E1");
    ASSERT(cmd.kind == GPU_CMD_DRAW_MODE, "kind should be DRAW_MODE");

    GpuDrawEnv env;
    memset(&env, 0, sizeof(env));
    /* Manually apply */
    uint32_t w = cmd.raw[0];
    env.tpage = w & 0x1FF;
    env.dither = (w >> 9) & 1;
    ASSERT(env.tpage == 0x09, "tpage");
    ASSERT(env.dither == 1, "dither");
}

/* ---- Reference rasterizer: flat-shaded quad ---- */
TEST(test_ref_raster_flat_quad) {
    vram_init();

    GpuCmd cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.kind = GPU_CMD_POLY_F4;
    cmd.n_verts = 4;
    cmd.textured = 0;
    cmd.semi_trans = 0;
    /* 10x10 quad at (100, 100) — pure red */
    cmd.v[0].x = 0;  cmd.v[0].y = 0;   cmd.v[0].r = 0xFF; cmd.v[0].g = 0; cmd.v[0].b = 0;
    cmd.v[1].x = 10; cmd.v[1].y = 0;   cmd.v[1].r = 0xFF; cmd.v[1].g = 0; cmd.v[1].b = 0;
    cmd.v[2].x = 0;  cmd.v[2].y = 10;  cmd.v[2].r = 0xFF; cmd.v[2].g = 0; cmd.v[2].b = 0;
    cmd.v[3].x = 10; cmd.v[3].y = 10;  cmd.v[3].r = 0xFF; cmd.v[3].g = 0; cmd.v[3].b = 0;

    GpuDrawEnv env;
    memset(&env, 0, sizeof(env));
    env.draw_x1 = 0; env.draw_y1 = 0;
    env.draw_x2 = 319; env.draw_y2 = 255;

    ref_raster_cmd(&cmd, &env);

    uint16_t *vram = vram_ptr();
    uint16_t red = (0xFF >> 3); /* R5G5B5 red = 31 */

    /* Center of the quad should be red */
    uint16_t pix = vram[5 * 1024 + 5];
    ASSERT(pix == red, "center pixel should be red");

    /* Outside the quad should be black */
    uint16_t outside = vram[20 * 1024 + 20];
    ASSERT(outside == 0, "outside pixel should be black");
}

/* ---- Reference rasterizer: filled rectangle (TILE) ---- */
TEST(test_ref_raster_tile) {
    vram_init();

    GpuCmd cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.kind = GPU_CMD_RECT;
    cmd.n_verts = 1;
    cmd.textured = 0;
    cmd.v[0].x = 50; cmd.v[0].y = 50;
    cmd.v[0].r = 0; cmd.v[0].g = 0xFF; cmd.v[0].b = 0;
    cmd.rect_w = 20; cmd.rect_h = 10;

    GpuDrawEnv env;
    memset(&env, 0, sizeof(env));
    env.draw_x1 = 0; env.draw_y1 = 0;
    env.draw_x2 = 319; env.draw_y2 = 255;

    ref_raster_cmd(&cmd, &env);

    uint16_t *vram = vram_ptr();
    uint16_t green = (0xFF >> 3) << 5;

    uint16_t pix = vram[55 * 1024 + 60];
    ASSERT(pix == green, "tile center should be green");

    uint16_t outside = vram[49 * 1024 + 50];
    ASSERT(outside == 0, "outside tile should be black");
}

int main(void) {
    psx_arena_init();

    test_clearotagr();
    test_addprim();
    test_ot_walk();
    test_vram_fill();
    test_vram_load_store();
    test_vram_copy();
    test_decode_draw_mode();
    test_ref_raster_flat_quad();
    test_ref_raster_tile();

    if (fail_count == 0) {
        printf("All GPU tests passed.\n");
        return 0;
    } else {
        printf("%d GPU test(s) FAILED.\n", fail_count);
        return 1;
    }
}
