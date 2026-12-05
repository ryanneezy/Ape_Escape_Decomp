#include "ctx.h"
#include "mini3_libcd.h"

// libcd CdGetSector2(void *madr, int size)
s32 CdGetSector2_8010E3D8(void *madr, s32 size) {
    return CD_getsector2_8010FB50(PTOI(s32, madr), size) == 0;
}
