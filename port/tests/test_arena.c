/* Unit test for the arena address mapping (runs with ctest -R arena). */
#include "native/psx_mem.h"

#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

int main(void) {
    CHECK(psx_arena_init() == 0);

    /* KSEG0, KUSEG and KSEG1 views of the same RAM byte */
    CHECK(psx_to_host(0x800EC410u) == psx_arena + 0x0EC410);
    CHECK(psx_to_host(0x000EC410u) == psx_arena + 0x0EC410);
    CHECK(psx_to_host(0xA00EC410u) == psx_arena + 0x0EC410);
    /* 2 MB mirrors */
    CHECK(psx_to_host(0x802EC410u) == psx_arena + 0x0EC410);
    /* scratchpad */
    CHECK(psx_to_host(0x1F800000u) == psx_arena + PSX_ARENA_SCRATCH_OFF);
    CHECK(psx_to_host(0x1F8003FCu) == psx_arena + PSX_ARENA_SCRATCH_OFF + 0x3FC);
    /* null stays null both ways */
    CHECK(psx_to_host(0) == NULL);
    CHECK(psx_from_host(NULL) == 0);
    /* round trips canonicalise to KSEG0 */
    CHECK(psx_from_host(psx_to_host(0x000EC410u)) == 0x800EC410u);
    CHECK(psx_from_host(psx_to_host(0x1F800010u)) == 0x1F800010u);
    /* little-endian accessors */
    psx_w32(0x80010000u, 0x11223344u);
    CHECK(psx_r8(0x80010000u) == 0x44);
    CHECK(psx_r16(0x80010002u) == 0x1122);
    CHECK(psx_r32(0x80010000u) == 0x11223344u);
    /* a 24-bit OT link (as stored by ClearOTagR / addPrim) resolves to the same place via KUSEG */
    psx_w32(0x80100000u, 0x00FFFFFFu & 0x80100010u);
    CHECK(psx_to_host(psx_r32(0x80100000u) & 0x00FFFFFFu) == psx_to_host(0x80100010u));

    psx_arena_free();
    if (failures) { fprintf(stderr, "%d failure(s)\n", failures); return 1; }
    puts("arena: all checks passed");
    return 0;
}
