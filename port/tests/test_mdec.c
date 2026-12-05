/* test_mdec.c: MDEC decoder unit tests (T24). */
#include "mdec.h"
#include "native/psx_mem.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* We test the MDEC through its Psy-Q API: DecDCTin + DecDCTout.
 * The game passes PS1 KSEG0 addresses (0x80xxxxxx). We place data
 * in the arena and convert addresses. */
extern void DecDCTReset_80136000(int mode);
extern void DecDCTin_80136158(uint32_t *data, int mode);
extern void DecDCTout_801361D4(uint32_t *data, int size);
extern void DecDCToutCallback_80136290(void (*)());
extern void DecDCTvlcBuild_80136820(uint32_t *table);

/* Convert arena offset to a PS1-like address the MDEC code recognizes. */
static uint32_t arena_to_psx(uint32_t offset) {
    return 0x80000000 + offset;
}

static int callback_fired = 0;
static void test_callback(void) { callback_fired++; }

static void test_reset(void) {
    DecDCTReset_80136000(0);
    printf("  reset: OK\n");
}

static void test_vlc_build(void) {
    uint32_t table[256];
    memset(table, 0, sizeof(table));
    DecDCTvlcBuild_80136820(table);
    printf("  vlcBuild: OK (no-op for this game)\n");
}

static void test_callback_registration(void) {
    callback_fired = 0;
    DecDCToutCallback_80136290(test_callback);

    /* Build a minimal input: command word + one macroblock of all-zero
     * RLE blocks (just DC=0, then EOB for each of 6 blocks). */
    uint16_t input[128];
    memset(input, 0, sizeof(input));
    input[0] = 0x0001;
    input[1] = 0x3001;

    int pos = 2;
    for (int blk = 0; blk < 6; blk++) {
        input[pos++] = 0;      /* DC = 0 */
        input[pos++] = 0xFE00; /* EOB */
    }

    uint16_t *arena_in = (uint16_t *)(psx_arena + 0x10000);
    memcpy(arena_in, input, pos * sizeof(uint16_t));

    uint16_t *arena_out = (uint16_t *)(psx_arena + 0x20000);
    memset(arena_out, 0xCC, 24 * 16 * sizeof(uint16_t));

    DecDCTin_80136158((uint32_t *)(uintptr_t)arena_to_psx(0x10000), 3);
    DecDCTout_801361D4((uint32_t *)(uintptr_t)arena_to_psx(0x20000), 24 * 16);

    assert(callback_fired == 1);
    printf("  callback: fired once, OK\n");
}

static void test_black_macroblock(void) {
    callback_fired = 0;
    DecDCTReset_80136000(0);
    DecDCToutCallback_80136290(test_callback);

    uint16_t input[128];
    memset(input, 0, sizeof(input));
    input[0] = 0x0001;
    input[1] = 0x3001;

    int pos = 2;
    for (int blk = 0; blk < 6; blk++) {
        input[pos++] = 0;
        input[pos++] = 0xFE00;
    }

    uint16_t *arena_in = (uint16_t *)(psx_arena + 0x10000);
    memcpy(arena_in, input, pos * sizeof(uint16_t));

    uint16_t *arena_out = (uint16_t *)(psx_arena + 0x40000);
    memset(arena_out, 0xFF, 24 * 16 * sizeof(uint16_t));

    DecDCTin_80136158((uint32_t *)(uintptr_t)arena_to_psx(0x10000), 3);
    DecDCTout_801361D4((uint32_t *)(uintptr_t)arena_to_psx(0x40000), 24 * 16);

    uint8_t *bytes = (uint8_t *)arena_out;
    int max_val = 0;
    for (int i = 0; i < 16 * 24 * 2; i++) {
        if (bytes[i] > max_val) max_val = bytes[i];
    }
    assert(max_val < 16);
    printf("  black macroblock: max pixel value %d, OK\n", max_val);
}

int main(void) {
    printf("mdec tests:\n");
    psx_arena_init();

    test_reset();
    test_vlc_build();
    test_callback_registration();
    test_black_macroblock();

    printf("mdec: all tests passed\n");
    return 0;
}
