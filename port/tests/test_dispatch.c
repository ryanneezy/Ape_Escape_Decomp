/* Unit test for the dispatch table generator (T12).
 * Validates dispatch.py output without linking the full game. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void test_dispatch_generated(void) {
    printf("test_dispatch: checking generated file exists...\n");

    /* Verify the generated dispatch.cpp was created by the generator */
    FILE *f = fopen("gen/dispatch.cpp", "r");
    if (!f) {
        f = fopen("build/native/gen/dispatch.cpp", "r");
    }
    CHECK(f != NULL);
    if (!f) {
        fprintf(stderr, "  dispatch.cpp not found\n");
        return;
    }

    /* Read and verify structure */
    char line[512];
    int has_main_table = 0;
    int has_psx_dispatch = 0;
    int has_overlay_dir = 0;
    int entry_count = 0;

    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "main_table[]")) has_main_table = 1;
        if (strstr(line, "psx_dispatch")) has_psx_dispatch = 1;
        if (strstr(line, "overlay_dir[]")) has_overlay_dir = 1;
        if (strstr(line, "0x80") && strstr(line, "(dispatch_fn)")) entry_count++;
    }
    fclose(f);

    CHECK(has_main_table);
    CHECK(has_psx_dispatch);
    CHECK(has_overlay_dir);
    printf("  main_table: found\n");
    printf("  psx_dispatch: found\n");
    printf("  overlay_dir: found\n");
    printf("  dispatch entries: %d\n", entry_count);
    CHECK(entry_count > 1000);

    printf("  generated file: %s\n", failures == 0 ? "OK" : "FAIL");
}

static void test_dispatch_counts(void) {
    printf("test_dispatch: verifying function counts...\n");

    FILE *f = fopen("gen/dispatch.cpp", "r");
    if (!f) f = fopen("build/native/gen/dispatch.cpp", "r");
    CHECK(f != NULL);
    if (!f) return;

    char line[512];
    int main_count = 0;
    int overlay_count = 0;
    int in_main_table = 0;

    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "main_table[]")) { in_main_table = 1; continue; }
        if (in_main_table && strstr(line, "};")) { in_main_table = 0; continue; }
        if (in_main_table && strstr(line, "0x80")) main_count++;
        if (strstr(line, "ov_") && strstr(line, "_table[]")) overlay_count++;
    }
    fclose(f);

    printf("  main table entries: %d\n", main_count);
    printf("  overlay sub-tables: %d\n", overlay_count);
    CHECK(main_count > 500);
    CHECK(overlay_count >= 20);

    printf("  counts: %s\n", failures == 0 ? "OK" : "FAIL");
}

int main(void) {
    test_dispatch_generated();
    test_dispatch_counts();

    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    puts("dispatch: all checks passed");
    return 0;
}
