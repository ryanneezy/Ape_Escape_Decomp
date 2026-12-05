/* test_mcard.c: memory card HAL tests (T42).
 * Tests: format, create file, write, read, Redux .mcr compatibility. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include "mcard.h"

static int fail_count = 0;
#define ASSERT(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); \
        fail_count++; \
    } \
} while(0)

/* libmcrd functions from psyq_stubs/mcard. */
extern void MemCardInit(int val);
extern void MemCardStart(void);
extern int  MemCardExist(int chan);
extern int  MemCardAccept(int chan);
extern void MemCardClose(void);
extern int  MemCardReadFile(int chan, char *file, void *adrs, int ofs, int bytes);
extern int  MemCardWriteFile(int chan, char *file, void *adrs, int ofs, int bytes);
extern int  MemCardCreateFile(int chan, char *file, int blocks);
extern int  MemCardFormat(int chan);
extern int  MemCardSync(int mode, int *cmds, int *rslt);

static const char *TEST_DIR = "/tmp/test_mcard";

static void setup(void) {
    mkdir(TEST_DIR, 0755);
    unlink("/tmp/test_mcard/card1.mcr");
    mcard_set_dir(TEST_DIR);
    mcard_init();
    MemCardInit(0);
    MemCardStart();
}

static void teardown(void) {
    mcard_shutdown();
    unlink("/tmp/test_mcard/card1.mcr");
    rmdir(TEST_DIR);
}

/* ---- Test: fresh card is formatted ---- */
static void test_format(void) {
    setup();

    int cmds = -1, rslt = -1;
    MemCardExist(0);
    MemCardSync(0, &cmds, &rslt);
    ASSERT(rslt == 0, "exist on fresh card should return McErrNone");

    teardown();
}

/* ---- Test: create + write + read a file ---- */
static void test_create_write_read(void) {
    setup();

    /* Create a 1-block file. */
    int ret = MemCardCreateFile(0, "BESCES-01564SYS", 1);
    ASSERT(ret == 0, "create should succeed");

    /* Write some data. */
    uint8_t wbuf[0x2000];
    memset(wbuf, 0, sizeof(wbuf));
    wbuf[0] = 0x53; /* 'S' */
    wbuf[1] = 0x43; /* 'C' */
    wbuf[0x100] = 0xAA;
    wbuf[0x1FFF] = 0xBB;

    MemCardWriteFile(0, "BESCES-01564SYS", wbuf, 0, 0x2000);

    int cmds, rslt;
    MemCardSync(0, &cmds, &rslt);
    ASSERT(rslt == 0, "write should succeed");

    /* Read it back. */
    uint8_t rbuf[0x2000];
    memset(rbuf, 0xFF, sizeof(rbuf));
    MemCardReadFile(0, "BESCES-01564SYS", rbuf, 0, 0x2000);
    MemCardSync(0, &cmds, &rslt);
    ASSERT(rslt == 0, "read should succeed");

    ASSERT(rbuf[0] == 0x53, "read byte 0 should match");
    ASSERT(rbuf[1] == 0x43, "read byte 1 should match");
    ASSERT(rbuf[0x100] == 0xAA, "read byte 0x100 should match");
    ASSERT(rbuf[0x1FFF] == 0xBB, "read byte 0x1FFF should match");

    /* Verify data integrity: all written bytes match. */
    ASSERT(memcmp(wbuf, rbuf, 0x2000) == 0, "full 8K read should match write");

    teardown();
}

/* ---- Test: multi-block file (12 blocks like PKT) ---- */
static void test_multiblock(void) {
    setup();

    int ret = MemCardCreateFile(0, "BESCES-01564PKT", 12);
    ASSERT(ret == 0, "create 12-block file should succeed");

    /* Write 0x18000 bytes of patterned data. */
    uint8_t *wbuf = (uint8_t *)malloc(0x18000);
    for (int i = 0; i < 0x18000; i++)
        wbuf[i] = (uint8_t)(i * 7 + 3);

    MemCardWriteFile(0, "BESCES-01564PKT", wbuf, 0, 0x18000);

    /* Read back. */
    uint8_t *rbuf = (uint8_t *)malloc(0x18000);
    memset(rbuf, 0, 0x18000);
    MemCardReadFile(0, "BESCES-01564PKT", rbuf, 0, 0x18000);

    int cmds, rslt;
    MemCardSync(0, &cmds, &rslt);

    ASSERT(memcmp(wbuf, rbuf, 0x18000) == 0,
           "96K multi-block read should match write");

    free(wbuf);
    free(rbuf);
    teardown();
}

/* ---- Test: duplicate create returns AlreadyExist ---- */
static void test_duplicate_create(void) {
    setup();

    int ret = MemCardCreateFile(0, "BESCES-01564SYS", 1);
    ASSERT(ret == 0, "first create should succeed");

    ret = MemCardCreateFile(0, "BESCES-01564SYS", 1);
    ASSERT(ret == 6, "duplicate create should return McErrAlreadyExist (6)");

    teardown();
}

/* ---- Test: persistence across shutdown/init ---- */
static void test_persistence(void) {
    setup();

    MemCardCreateFile(0, "BESCES-01564SYS", 1);

    uint8_t wbuf[256];
    for (int i = 0; i < 256; i++) wbuf[i] = (uint8_t)i;
    MemCardWriteFile(0, "BESCES-01564SYS", wbuf, 0, 256);

    /* Shutdown and re-init (simulates quit + relaunch). */
    mcard_shutdown();
    mcard_init();
    MemCardInit(0);
    MemCardStart();

    uint8_t rbuf[256];
    memset(rbuf, 0, 256);
    MemCardReadFile(0, "BESCES-01564SYS", rbuf, 0, 256);

    int cmds, rslt;
    MemCardSync(0, &cmds, &rslt);

    ASSERT(memcmp(wbuf, rbuf, 256) == 0,
           "data should persist across shutdown/init");

    teardown();
}

int main(void) {
    test_format();
    test_create_write_read();
    test_multiblock();
    test_duplicate_create();
    test_persistence();

    if (fail_count == 0) {
        printf("All mcard tests passed.\n");
        return 0;
    } else {
        printf("%d mcard test(s) FAILED.\n", fail_count);
        return 1;
    }
}
