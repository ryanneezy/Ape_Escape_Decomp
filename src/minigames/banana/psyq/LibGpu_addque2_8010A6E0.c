// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_80118E58_gpuQueue
#include "ctx.h"
#include "mini3_libgpu.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_80116578_i_mask_save = 0;

typedef struct {
    s32 (*exec)(u32 *, u32);
    u32 *param_p;
    u32 mode;
    u32 param[21];
} Que;

// Declared as `volatile Que D_80118E58_gpuQueue[]` (mini3_libgpu.h declares `u8 D_80118E58_gpuQueue[]`): the shipped
// code in this file needs it.
extern volatile Que D_80118E58_gpuQueue[];
extern void func_8010A990(void);

// Psy-Q LIBGPU sys.obj internal, same code as main's LIBGPU_SYS_2114: runs a GPU command now or queues it in the 64-entry command queue.
s32 LibGpu_addque2_8010A6E0(s32 (*exec)(u32 *, u32), u32 *param, s32 n, u32 mode) {
    s32 i;
    GpuEnv *s;

    LibGpu_set_alarm_8010AE7C();

    while (((D_80116570_queueIn + 1) & 0x3F) == D_80116574_queueOut) {
        if (LibGpu_get_alarm_8010AEB0()) {
            return -1;
        }

        func_8010A990();
    }

    D_80116578_i_mask_save = SetIntrMask(0);
    s = &D_80116448_gpuEnv;
    s->unk8 = 1;

    if (s->que == 0 ||
        (D_80116570_queueIn == D_80116574_queueOut && !(*D_8011655C_gpuDmaChcr & 0x1000000) && PTOI(s32, s->drawSyncCb == 0))) {
        while (!(*D_80116550_gpuStatus & 0x4000000)) {
        }

        exec(param, mode);
        SetIntrMask(D_80116578_i_mask_save);
        return 0;
    }

    DMACallback(2, func_8010A990);

    if (n) {
        for (i = 0; i < n / 4; i++) {
            volatile u32 *d = D_80118E58_gpuQueue[D_80116570_queueIn].param;
            d[i] = param[i];
        }

        D_80118E58_gpuQueue[D_80116570_queueIn].param_p = D_80118E58_gpuQueue[D_80116570_queueIn].param;
    } else {
        D_80118E58_gpuQueue[D_80116570_queueIn].param_p = param;
    }

    D_80118E58_gpuQueue[D_80116570_queueIn].mode = mode;
    D_80118E58_gpuQueue[D_80116570_queueIn].exec = exec;
    D_80116570_queueIn = (D_80116570_queueIn + 1) & 0x3F;
    SetIntrMask(D_80116578_i_mask_save);
    func_8010A990();
    return (D_80116570_queueIn - D_80116574_queueOut) & 0x3F;
}
