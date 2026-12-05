#include "ctx.h"
#include "mini3_libcd.h"

// libcd CdGetSector(void *madr, int size)
s32 CdGetSector_8010E3B8(void *madr, s32 size) {
    return CD_getsector_8010FA50(PTOI(u32, madr), size) == 0;
}
