#include "ctx.h"
#include "mini3_libcd.h"
#include "libc.h"
#include "libapi.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
char D_80100818_cdInitFailedStr[] = "CdInit: Init failed\n";

static void LibCd_def_cbsync_8010DDA4(u8 intr, u8 *result);
static void LibCd_def_cbready_8010DDCC(u8 intr, u8 *result);
static void LibCd_def_cbread_8010DDF4(u8 intr, u8 *result);

s32 CdInit_8010DD20(void) {
    s32 i;

    i = 4;

    while (CdReset_8010DE6C(1) != 1) {
        if (--i == -1) {
            printf(D_80100818_cdInitFailedStr);
            return 0;
        }
    }

    CdSyncCallback_8010DFB4(PTOI(s32, LibCd_def_cbsync_8010DDA4));
    CdReadyCallback_8010DFC8(PTOI(s32, LibCd_def_cbready_8010DDCC));
    CdReadCallback_80110F58(PTOI(s32, LibCd_def_cbread_8010DDF4));
    CdReadMode_80110F6C(0);
    return 1;
}

static void LibCd_def_cbsync_8010DDA4(u8 intr, u8 *result) {
    DeliverEvent(HwCdRom, EvSpCOMP);
}

static void LibCd_def_cbready_8010DDCC(u8 intr, u8 *result) {
    DeliverEvent(HwCdRom, EvSpDR);
}

static void LibCd_def_cbread_8010DDF4(u8 intr, u8 *result) {
    DeliverEvent(HwCdRom, EvSpDR);
}
