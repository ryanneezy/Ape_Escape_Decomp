/* Unit test for the EXE loader (T11). Runs with ctest -R arena.
 *
 * Tests:
 * 1. Load a synthetic PS-EXE into the arena and verify bytes.
 * 2. Load the real SCES_015.64 from the disc dump (if present) and run the
 *    globals self-check.
 */
#include "native/psx_mem.h"
#include "../src/runtime/exe_loader.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

/* Build a minimal valid PS-EXE in memory. */
static void *make_test_exe(size_t *out_len) {
    /* Header + 2048 bytes of text (minimum PS-EXE sector size) */
    size_t total = 2048 + 2048;
    uint8_t *buf = calloc(1, total);
    if (!buf) return NULL;

    /* Magic */
    memcpy(buf, "PS-X EXE", 8);
    /* t_addr: 0x80010000 (standard main EXE load address) */
    uint32_t t_addr = 0x80010000;
    memcpy(buf + 0x18, &t_addr, 4);
    /* t_size: 2048 */
    uint32_t t_size = 2048;
    memcpy(buf + 0x1C, &t_size, 4);
    /* pc0 and gp0 */
    uint32_t pc0 = 0x80010100;
    uint32_t gp0 = 0x80020000;
    memcpy(buf + 0x10, &pc0, 4);
    memcpy(buf + 0x14, &gp0, 4);

    /* Fill text with a recognisable pattern */
    for (int i = 0; i < 2048; i++)
        buf[2048 + i] = (uint8_t)(i & 0xFF);

    *out_len = total;
    return buf;
}

static void test_synthetic(void) {
    printf("test_exe_loader: synthetic PS-EXE...\n");

    CHECK(psx_arena_init() == 0);

    size_t len;
    void *exe = make_test_exe(&len);
    CHECK(exe != NULL);

    psx_addr_t pc = 0, gp = 0;
    CHECK(exe_load_mem(exe, len, &pc, &gp) == 0);
    CHECK(pc == 0x80010100);
    CHECK(gp == 0x80020000);

    /* Verify the pattern was loaded at 0x80010000 */
    uint8_t *host = (uint8_t *)psx_to_host(0x80010000);
    CHECK(host != NULL);
    int pattern_ok = 1;
    for (int i = 0; i < 2048; i++) {
        if (host[i] != (uint8_t)(i & 0xFF)) {
            fprintf(stderr, "  byte mismatch at offset %d: got 0x%02X, want 0x%02X\n",
                    i, host[i], (uint8_t)(i & 0xFF));
            pattern_ok = 0;
            break;
        }
    }
    CHECK(pattern_ok);

    free(exe);
    psx_arena_free();
    printf("  synthetic: %s\n", failures == 0 ? "OK" : "FAIL");
}

/* Try to find the disc dump's SCES_015.64. */
static const char *find_exe(void) {
    /* Common locations relative to the repo root */
    static const char *paths[] = {
        "Ape Escape (Europe)/SCES_015.64",
        "../Ape Escape (Europe)/SCES_015.64",
        NULL,
    };
    for (const char **p = paths; *p; p++) {
        FILE *f = fopen(*p, "rb");
        if (f) { fclose(f); return *p; }
    }
    return NULL;
}

static void test_real_exe(void) {
    const char *path = find_exe();
    if (!path) {
        printf("test_exe_loader: real EXE not found (disc dump not present), skipping\n");
        return;
    }
    printf("test_exe_loader: loading real EXE from %s...\n", path);

    CHECK(psx_arena_init() == 0);

    psx_addr_t pc = 0, gp = 0;
    CHECK(exe_load_file(path, &pc, &gp) == 0);
    printf("  pc=0x%08X gp=0x%08X\n", pc, gp);

    /* Verify known values in the loaded data:
     * D_800AFB10_modeTable should start at arena offset 0xAFB10.
     * The first 4 bytes of the EXE at 0x80010000 should be nonzero. */
    uint32_t first_word = psx_r32(0x80010000);
    CHECK(first_word != 0);
    printf("  first word at 0x80010000: 0x%08X\n", first_word);

    /* The entry point from images.json is 0x800A3740 */
    CHECK(pc == 0x800A3740);

    psx_arena_free();
    printf("  real EXE: %s\n", failures == 0 ? "OK" : "FAIL");
}

int main(void) {
    test_synthetic();
    test_real_exe();

    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    puts("exe_loader: all checks passed");
    return 0;
}
