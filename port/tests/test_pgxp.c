/* test_pgxp.c: unit tests for the PGXP subpixel precision side table (T81). */
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "../src/hal/gte/pgxp.h"

static int tests_run = 0;

static void test_store_lookup(void) {
    pgxp_init();
    pgxp_store_vertex(0x80010000, 100, 200, 100.5f, 200.3f, 0.01f);

    float fx, fy, fw;
    int found = pgxp_lookup_vertex(0x80010000, 100, 200, &fx, &fy, &fw);
    assert(found);
    assert(fabsf(fx - 100.5f) < 0.001f);
    assert(fabsf(fy - 200.3f) < 0.001f);
    assert(fabsf(fw - 0.01f) < 0.001f);
    tests_run++;
    printf("  PASS store_lookup\n");
}

static void test_staleness(void) {
    pgxp_init();
    pgxp_store_vertex(0x80020000, 50, 60, 50.5f, 60.5f, 0.02f);

    float fx, fy, fw;
    int found = pgxp_lookup_vertex(0x80020000, 50, 61, &fx, &fy, &fw);
    assert(!found);

    found = pgxp_lookup_vertex(0x80020000, 51, 60, &fx, &fy, &fw);
    assert(!found);

    found = pgxp_lookup_vertex(0x80020000, 50, 60, &fx, &fy, &fw);
    assert(found);
    tests_run++;
    printf("  PASS staleness\n");
}

static void test_frame_invalidation(void) {
    pgxp_init();
    pgxp_store_vertex(0x80030000, 10, 20, 10.1f, 20.2f, 0.5f);

    float fx, fy, fw;
    int found = pgxp_lookup_vertex(0x80030000, 10, 20, &fx, &fy, &fw);
    assert(found);

    pgxp_invalidate_frame();

    found = pgxp_lookup_vertex(0x80030000, 10, 20, &fx, &fy, &fw);
    assert(!found);
    tests_run++;
    printf("  PASS frame_invalidation\n");
}

static void test_overwrite(void) {
    pgxp_init();
    pgxp_store_vertex(0x80040000, 10, 20, 1.0f, 2.0f, 0.1f);
    pgxp_store_vertex(0x80040000, 30, 40, 3.0f, 4.0f, 0.2f);

    float fx, fy, fw;
    int found = pgxp_lookup_vertex(0x80040000, 30, 40, &fx, &fy, &fw);
    assert(found);
    assert(fabsf(fx - 3.0f) < 0.001f);
    assert(fabsf(fy - 4.0f) < 0.001f);

    found = pgxp_lookup_vertex(0x80040000, 10, 20, &fx, &fy, &fw);
    assert(!found);
    tests_run++;
    printf("  PASS overwrite\n");
}

static void test_target_addr(void) {
    pgxp_set_target_addr(0x80050000);
    assert(pgxp_get_target_addr() == 0x80050000);
    pgxp_set_target_addr(0);
    assert(pgxp_get_target_addr() == 0);
    tests_run++;
    printf("  PASS target_addr\n");
}

static void test_miss(void) {
    pgxp_init();
    float fx, fy, fw;
    int found = pgxp_lookup_vertex(0x80FFFFFF, 0, 0, &fx, &fy, &fw);
    assert(!found);
    tests_run++;
    printf("  PASS miss\n");
}

int main(void) {
    printf("test_pgxp:\n");
    test_store_lookup();
    test_staleness();
    test_frame_invalidation();
    test_overwrite();
    test_target_addr();
    test_miss();
    printf("All %d pgxp tests passed.\n", tests_run);
    return 0;
}
