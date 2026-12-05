// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_8011656C_dmaDpcr
#include "ctx.h"
#include "libgpu.h"
#include "mini3_libgpu.h"

// Declared as `u32 *D_8011656C_dmaDpcr` (mini3_libgpu.h declares `volatile s32 *D_8011656C_dmaDpcr`): the shipped code
// in this file needs it.
extern u32 *D_8011656C_dmaDpcr;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern u32 *D_80116560_otcDmaMadr;
extern u32 *D_80116564_otcDmaBcr;
extern u32 *D_80116568_otcDmaChcr;

// Psy-Q LIBGPU sys.obj internal, same code as main's LIBGPU_SYS_1834: clears an ordering table through DMA channel 6 (0x11000002) and waits with the GPU timeout.
s32 LibGpu_otc_80109E00(u32 *ot, s32 n) {
    *D_8011656C_dmaDpcr |= 0x08000000;
    *D_80116568_otcDmaChcr = 0;
    *D_80116560_otcDmaMadr = PTOI(u32, &ot[n - 1]);
    *D_80116564_otcDmaBcr = n;
    *D_80116568_otcDmaChcr = 0x11000002;
    LibGpu_set_alarm_8010AE7C();

    while (*D_80116568_otcDmaChcr & 0x01000000) {
        if (LibGpu_get_alarm_8010AEB0()) {
            return -1;
        }
    }

    return n;
}
