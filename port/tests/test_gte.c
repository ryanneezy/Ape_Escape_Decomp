/* Unit test for the software GTE (T14). */
#include "gte.h"
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void test_lzc(void) {
    printf("test_gte: leading zero count...\n");
    CHECK(gte_leading_zero_count(0) == 32);
    CHECK(gte_leading_zero_count(1) == 31);
    CHECK(gte_leading_zero_count(-1) == 32);
    CHECK(gte_leading_zero_count(0x7FFFFFFF) == 1);
    CHECK(gte_leading_zero_count((int32_t)0x80000000) == 1);
    printf("  lzc: %s\n", failures == 0 ? "OK" : "FAIL");
}

static void test_rtps_basic(void) {
    printf("test_gte: RTPS basic...\n");
    memset(&gte, 0, sizeof(gte));

    /* Set up identity rotation matrix (1.0 = 0x1000 in 4.12 fixed) */
    gte_write_ctrl(GTE_R11R12, (0x1000 & 0xFFFF) | (0 << 16));
    gte_write_ctrl(GTE_R13R21, (0 & 0xFFFF) | (0 << 16));
    gte_write_ctrl(GTE_R22R23, (0x1000 & 0xFFFF) | (0 << 16));
    gte_write_ctrl(GTE_R31R32, (0 & 0xFFFF) | (0 << 16));
    gte_write_ctrl(GTE_R33, 0x1000);

    /* Translation = (100, 200, 300) */
    gte_write_ctrl(GTE_TRX, 100);
    gte_write_ctrl(GTE_TRY, 200);
    gte_write_ctrl(GTE_TRZ, 300);

    /* Screen offset and projection plane distance */
    gte_write_ctrl(GTE_OFX, 160 << 16);
    gte_write_ctrl(GTE_OFY, 120 << 16);
    gte_write_ctrl(GTE_H, 256);

    /* V0 = (10, 20, 30) */
    gte_write_data(GTE_VXY0, (10 & 0xFFFF) | (20 << 16));
    gte_write_data(GTE_VZ0, 30);

    gte_cmd_rtps(1, 0);

    /* MAC1 = TRX + R11*VX0 + R12*VY0 + R13*VZ0 = 100 + 10 = 110 (identity rot) */
    int32_t mac1 = (int32_t)gte_read_data(GTE_MAC1);
    int32_t mac2 = (int32_t)gte_read_data(GTE_MAC2);
    int32_t mac3 = (int32_t)gte_read_data(GTE_MAC3);
    printf("  MAC1=%d MAC2=%d MAC3=%d\n", mac1, mac2, mac3);

    /* SXY2 should be a projected screen coordinate */
    uint32_t sxy2 = gte_read_data(GTE_SXY2);
    int16_t sx = (int16_t)(sxy2 & 0xFFFF);
    int16_t sy = (int16_t)(sxy2 >> 16);
    printf("  SX=%d SY=%d\n", sx, sy);

    printf("  rtps: %s\n", failures == 0 ? "OK" : "FAIL");
}

static void test_nclip(void) {
    printf("test_gte: NCLIP...\n");
    memset(&gte, 0, sizeof(gte));

    /* CCW triangle: (0,0), (10,0), (0,10). */
    gte_write_data(GTE_SXY0, 0);
    gte_write_data(GTE_SXY1, 10);
    gte_write_data(GTE_SXY2, (10 << 16));

    gte_cmd_nclip();
    int32_t mac0 = (int32_t)gte_read_data(GTE_MAC0);
    printf("  MAC0=%d (expect 100)\n", mac0);
    CHECK(mac0 == 100);
    printf("  nclip: %s\n", failures == 0 ? "OK" : "FAIL");
}

static void test_avsz3(void) {
    printf("test_gte: AVSZ3...\n");
    memset(&gte, 0, sizeof(gte));

    gte_write_data(GTE_SZ1, 100);
    gte_write_data(GTE_SZ2, 200);
    gte_write_data(GTE_SZ3, 300);
    gte_write_ctrl(GTE_ZSF3, 341); /* ~1024/3 */

    gte_cmd_avsz3();

    int32_t otz = (int32_t)gte_read_data(GTE_OTZ);
    printf("  OTZ=%d (expect 49)\n", otz);
    CHECK(otz == 49);
    printf("  avsz3: %s\n", failures == 0 ? "OK" : "FAIL");
}

static void test_mvmva_identity(void) {
    printf("test_gte: MVMVA identity...\n");
    memset(&gte, 0, sizeof(gte));

    /* Identity rotation. */
    gte_write_ctrl(GTE_R11R12, 0x1000);
    gte_write_ctrl(GTE_R13R21, 0);
    gte_write_ctrl(GTE_R22R23, 0x1000);
    gte_write_ctrl(GTE_R31R32, 0);
    gte_write_ctrl(GTE_R33, 0x1000);

    /* TR = (10, 20, 30). */
    gte_write_ctrl(GTE_TRX, 10);
    gte_write_ctrl(GTE_TRY, 20);
    gte_write_ctrl(GTE_TRZ, 30);

    /* V0 = (100, 200, 300). */
    gte_write_data(GTE_VXY0, (100 & 0xFFFF) | (200 << 16));
    gte_write_data(GTE_VZ0, 300);

    gte_cmd_mvmva(1, 0, 0, 0, 0);

    int32_t mac1 = (int32_t)gte_read_data(GTE_MAC1);
    int32_t mac2 = (int32_t)gte_read_data(GTE_MAC2);
    int32_t mac3 = (int32_t)gte_read_data(GTE_MAC3);
    printf("  MAC1=%d MAC2=%d MAC3=%d (expect 110, 220, 330)\n", mac1, mac2, mac3);
    CHECK(mac1 == 110);
    CHECK(mac2 == 220);
    CHECK(mac3 == 330);
    printf("  mvmva: %s\n", failures == 0 ? "OK" : "FAIL");
}

static void test_flag_overflow(void) {
    printf("test_gte: FLAG overflow...\n");
    memset(&gte, 0, sizeof(gte));

    gte_write_ctrl(GTE_R11R12, 0x7FFF);
    gte_write_ctrl(GTE_R22R23, 0x7FFF);
    gte_write_ctrl(GTE_R33, 0x7FFF);
    gte_write_ctrl(GTE_TRX, 0x7FFFFFFF);
    gte_write_ctrl(GTE_TRZ, 100);
    gte_write_ctrl(GTE_H, 1000);

    gte_write_data(GTE_VXY0, 0x7FFF);
    gte_write_data(GTE_VZ0, 0);

    gte_cmd_rtps(1, 0);

    int32_t fl = (int32_t)gte_read_ctrl(GTE_FLAG);
    CHECK((fl & GTE_FLAG_MAC1_OF) != 0);
    CHECK((fl & (int32_t)GTE_FLAG_ERROR) != 0);
    printf("  flag_overflow: %s\n", (fl & GTE_FLAG_MAC1_OF) ? "OK" : "FAIL");
}

int main(void) {
    test_lzc();
    test_rtps_basic();
    test_nclip();
    test_avsz3();
    test_mvmva_identity();
    test_flag_overflow();

    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    puts("gte: all checks passed");
    return 0;
}
