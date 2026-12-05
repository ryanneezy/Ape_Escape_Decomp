#include "ctx.h"
#include "mini3_libgpu.h"
#include "libc.h"
#include "libetc.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern u8 D_80116400_gpuJtb[];
s32 D_801164C8_vramWidths[] = { 1024, 1024, 1024 };
s32 D_801164D4_vramHeights[] = { 512, 512, 1024 };
char D_801002CC_resetGraphJtbFmt[] = "ResetGraph:jtb=%08x,env=%08x\n";
char D_801002EC_resetGraphFmt[] = "ResetGraph(%d)...\n";

extern void GPU_cw(u32);

s32 ResetGraph_801084F0(s32 mode) {
    switch (mode & 7) {
    case 0:
    case 3:
        printf(D_801002CC_resetGraphJtbFmt, D_80116400_gpuJtb, &D_80116448_gpuEnv);
    case 5:
        LibGpu_memset_8010B4D4((s8 *)&D_80116448_gpuEnv, 0, 0x80);
        ResetCallback();
        GPU_cw(PTOI(u32, D_80116440_gpuJtbPtr)& 0xFFFFFF);
        // A volatile store: the bytes load version back from memory after storing it.
        *(volatile u8 *)&D_80116448_gpuEnv.version = LibGpu_reset_8010ABF0(mode);
        D_80116448_gpuEnv.que = 1;
        D_80116448_gpuEnv.w = D_801164C8_vramWidths[D_80116448_gpuEnv.version];
        D_80116448_gpuEnv.h = D_801164D4_vramHeights[D_80116448_gpuEnv.version];
        LibGpu_memset_8010B4D4((s8 *)&D_80116448_gpuEnv.draw, -1, 0x5C);
        LibGpu_memset_8010B4D4((s8 *)&D_80116448_gpuEnv.disp, -1, 0x14);
        return D_80116448_gpuEnv.version;
    }

    if (D_80116448_gpuEnv.debug >= 2) {
        D_80116444_gpuPrintf(D_801002EC_resetGraphFmt, mode);
    }

    return D_80116440_gpuJtbPtr->reset(1);
}
