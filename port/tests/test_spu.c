/* test_spu.c: SPU HLE unit tests — ADPCM decode, ADSR, mixing basics. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctx.h"
#include "native/psx_mem.h"
#include "spu.h"

static int fail_count = 0;
#define ASSERT(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); \
        fail_count++; \
    } \
} while(0)

/* ---- Test: SPU init zeroes everything ---- */
static void test_spu_init(void) {
    spu_init();
    SpuState *s = spu_state();
    ASSERT(s != NULL, "spu_state should not be NULL");
    ASSERT(s->voice[0].active == 0, "voice 0 should be inactive after init");
    ASSERT(s->voice[23].active == 0, "voice 23 should be inactive after init");
    ASSERT(s->main_vol_l == 0, "main vol L should be 0");
}

/* ---- Test: DMA transfer to SPU RAM ---- */
static void test_spu_dma(void) {
    spu_init();
    psx_arena_init();
    SpuState *s = spu_state();

    /* Write test pattern into main RAM. */
    uint8_t *src = (uint8_t *)psx_to_host(0x80100000);
    for (int i = 0; i < 256; i++) {
        src[i] = (uint8_t)(i & 0xFF);
    }

    /* Set up SPU transfer address (target in SPU RAM at byte offset 0x1000). */
    volatile uint16_t *io = (volatile uint16_t *)psx_to_host(0x1F801C00);
    io[0xD3] = 0x1000 / 8; /* xferAddr = byte offset / 8 */
    s->xfer_addr = 0x1000 / 8;

    /* Set up DMA registers. */
    volatile uint32_t *madr = (volatile uint32_t *)psx_to_host(0x1F8010C0);
    volatile uint32_t *bcr = (volatile uint32_t *)psx_to_host(0x1F8010C4);
    volatile uint32_t *chcr = (volatile uint32_t *)psx_to_host(0x1F8010C8);

    *madr = 0x80100000; /* source = main RAM */
    *bcr = (4 << 16) | 0x10; /* 4 blocks * 16 words = 256 bytes */
    *chcr = 0x01000200; /* to SPU, start */

    spu_dma_transfer();

    /* Verify data arrived in SPU RAM. */
    for (int i = 0; i < 256; i++) {
        ASSERT(s->ram[0x1000 + i] == (uint8_t)(i & 0xFF), "SPU RAM byte mismatch");
        if (s->ram[0x1000 + i] != (uint8_t)(i & 0xFF)) break;
    }

    /* DMA should have cleared the start bit. */
    ASSERT((*chcr & 0x01000000) == 0, "DMA start bit should be cleared");
}

/* ---- Test: ADPCM decode of silence block ---- */
static void test_adpcm_silence(void) {
    spu_init();
    psx_arena_init();
    SpuState *s = spu_state();

    /* Write a silence ADPCM block at SPU RAM address 0x1010.
     * Header: shift=0, filter=0, flags=0x07 (loop start+end+repeat).
     * Data: all zeroes = silence. */
    uint8_t block[16];
    memset(block, 0, 16);
    block[0] = 0x00; /* shift=0, filter=0 */
    block[1] = 0x07; /* loop start + end + repeat */
    memcpy(&s->ram[0x1010], block, 16);

    /* Set up voice 0 to play this block. */
    volatile uint16_t *io = (volatile uint16_t *)psx_to_host(0x1F801C00);
    int v0_base = 0;
    io[v0_base + 0] = 0x3FFF; /* volL */
    io[v0_base + 1] = 0x3FFF; /* volR */
    io[v0_base + 2] = 0x1000; /* pitch = 44.1 kHz */
    io[v0_base + 3] = 0x1010 / 8; /* addr */
    io[v0_base + 4] = 0x00FF; /* adsr1: attack rate 0xFF (fast), sustain level 0 */
    io[v0_base + 5] = 0x0000; /* adsr2 */

    /* Set main volume. */
    io[0xC0] = 0x3FFF;
    io[0xC1] = 0x3FFF;

    /* Key on voice 0. */
    io[0xC4] = 0x0001;
    io[0xC5] = 0x0000;

    /* Tick to generate samples. */
    spu_tick();

    /* Read output. */
    int16_t buf[882 * 2];
    uint32_t n = spu_read_output(buf, 882);
    ASSERT(n == 882, "should output 882 sample pairs");

    /* Silence block should produce near-zero output (may have tiny ADSR ramp). */
    int any_loud = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (abs(buf[i * 2]) > 100 || abs(buf[i * 2 + 1]) > 100)
            any_loud = 1;
    }
    ASSERT(!any_loud, "silence block should produce near-zero output");
}

/* ---- Test: basic mixing (voice active = output not silent) ---- */
static void test_spu_mixing(void) {
    spu_init();
    psx_arena_init();
    SpuState *s = spu_state();

    /* Write a non-silent ADPCM block: shift=0, filter=0, all nibbles = 7 (positive). */
    uint8_t block[16];
    memset(block, 0, 16);
    block[0] = 0x00; /* shift=0, filter=0 */
    block[1] = 0x06; /* loop start + repeat (no end) */
    for (int i = 2; i < 16; i++)
        block[i] = 0x77; /* nibbles = 7, 7 */
    memcpy(&s->ram[0x2000], block, 16);

    /* Another block that loops back. */
    uint8_t block2[16];
    memset(block2, 0, 16);
    block2[0] = 0x00;
    block2[1] = 0x03; /* loop end + repeat -> goes to loop start */
    for (int i = 2; i < 16; i++)
        block2[i] = 0x77;
    memcpy(&s->ram[0x2010], block2, 16);

    volatile uint16_t *io = (volatile uint16_t *)psx_to_host(0x1F801C00);
    io[0] = 0x3FFF; io[1] = 0x3FFF;
    io[2] = 0x1000; /* pitch */
    io[3] = 0x2000 / 8; /* addr */
    io[4] = 0x7FFF; /* adsr1: fast attack, high sustain */
    io[5] = 0x0000; /* adsr2 */

    io[0xC0] = 0x3FFF; io[0xC1] = 0x3FFF;
    io[0xC4] = 0x0001; io[0xC5] = 0;

    spu_tick();

    int16_t buf[882 * 2];
    uint32_t n = spu_read_output(buf, 882);
    ASSERT(n == 882, "should output 882 pairs");

    /* Non-silent block should produce audible output. */
    int any_nonzero = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (buf[i * 2] != 0 || buf[i * 2 + 1] != 0) {
            any_nonzero = 1;
            break;
        }
    }
    ASSERT(any_nonzero, "non-silent block should produce audible output");
}

int main(void) {
    psx_arena_init();

    test_spu_init();
    test_spu_dma();
    test_adpcm_silence();
    test_spu_mixing();

    if (fail_count == 0) {
        printf("All SPU tests passed.\n");
        return 0;
    } else {
        printf("%d SPU test(s) FAILED.\n", fail_count);
        return 1;
    }
}
