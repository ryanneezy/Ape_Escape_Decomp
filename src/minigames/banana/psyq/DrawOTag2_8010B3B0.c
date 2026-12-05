#include "ctx.h"
#include "libgpu.h"
#include "mini3_libgpu.h"
#include "libetc.h"

static inline void set_alarm(void)
{
    D_80116584_gpuTimeout = VSync(-1) + 0xF0;
    D_80116588_gpuTimeoutCount = 0;
}

s32 DrawOTag2_8010B3B0(void *ot)
{
    if (D_8011644A_gpuDebugLevel >= 2) {
        D_80116444_gpuPrintf(D_80100414_drawOTagFmt, PTOI(s32, ot));
    }

    set_alarm();

    while ((*D_8011655C_gpuDmaChcr & 0x1000000) || !(*D_80116550_gpuStatus & 0x4000000)) {
        if (LibGpu_get_alarm_8010AEB0()) {
            return -1;
        }
    }

    DMACallback(2, LibGpu_GPU_dummy_8010B4AC);
    D_80116440_gpuJtbPtr->cwc(ot);
    return 0;
}
