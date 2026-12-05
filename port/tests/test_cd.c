/* Unit test for the CD HAL (T15). Tests CUE/BIN reading, ISO9660, and CdPosToInt/CdIntToPos.
 * The iso_cue test requires a disc dump; it's skipped if not present. */
#include "cd_image.h"
#include "iso9660.h"
#include "hal_cd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctx.h"
#include "libcd.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void test_bcd_conversions(void) {
    printf("test_cd: BCD conversions...\n");

    CdlLOC loc;
    CdIntToPos(0, &loc);
    CHECK(loc.minute == 0x00);
    CHECK(loc.second == 0x02);
    CHECK(loc.sector == 0x00);

    int pos = CdPosToInt(&loc);
    CHECK(pos == 0);

    CdIntToPos(150, &loc);
    CHECK(CdPosToInt(&loc) == 150);

    CdIntToPos(74, &loc);
    CHECK(CdPosToInt(&loc) == 74);

    CdIntToPos(75 * 60, &loc);
    CHECK(CdPosToInt(&loc) == 75 * 60);

    printf("  BCD: %s\n", failures == 0 ? "OK" : "FAIL");
}

static const char *find_disc(void) {
    static const char *paths[] = {
        "Ape Escape (Europe)/Ape Escape (Europe).cue",
        "../Ape Escape (Europe)/Ape Escape (Europe).cue",
        "Ape Escape (Europe)/Ape Escape (Europe).bin",
        "../Ape Escape (Europe)/Ape Escape (Europe).bin",
        NULL,
    };
    for (const char **p = paths; *p; p++) {
        FILE *f = fopen(*p, "rb");
        if (f) { fclose(f); return *p; }
    }
    return NULL;
}

static void test_iso_cue(void) {
    const char *path = find_disc();
    if (!path) {
        printf("test_cd: disc dump not found, skipping iso_cue test\n");
        return;
    }
    printf("test_cd: iso_cue from %s...\n", path);

    CHECK(hal_cd_mount(path) == 0);

    /* Search for the HED file */
    CdlFILE fp;
    CHECK(CdSearchFile(&fp, "\\KKIIDDZZ.HED;1") != NULL);
    CHECK(fp.size > 0);
    printf("  KKIIDDZZ.HED: size=%u, pos=%02X:%02X:%02X\n",
           fp.size, fp.pos.minute, fp.pos.second, fp.pos.sector);

    /* Search for the main executable */
    CHECK(CdSearchFile(&fp, "\\SCES_015.64;1") != NULL);
    CHECK(fp.size > 0);
    printf("  SCES_015.64: size=%u\n", fp.size);
    CHECK(fp.size == 677888);

    /* Read a sector and verify it starts with PS-X EXE */
    CdlLOC setloc;
    setloc.minute = fp.pos.minute;
    setloc.second = fp.pos.second;
    setloc.sector = fp.pos.sector;
    setloc.track = 0;
    CdControl(CdlSetloc, (u8 *)&setloc, NULL);
    CdControl(CdlReadN, NULL, NULL);

    uint8_t buf[2048];
    CHECK(CdRead(1, (u32 *)buf, 0) == 1);
    CHECK(memcmp(buf, "PS-X EXE", 8) == 0);
    printf("  read first sector: magic OK\n");

    hal_cd_unmount();
    printf("  iso_cue: %s\n", failures == 0 ? "OK" : "FAIL");
}

int main(void) {
    test_bcd_conversions();
    test_iso_cue();

    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    puts("cd: all checks passed");
    return 0;
}
