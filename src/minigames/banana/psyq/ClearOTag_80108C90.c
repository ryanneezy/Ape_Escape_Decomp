// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_80116444_gpuPrintf
#include "ctx.h"
#include "ottag.h"
#include "mini3_libgpu.h"

// Declared as `s32 (*D_80116444_gpuPrintf)(char *, ...)` (mini3_libgpu.h declares `void (*D_80116444_gpuPrintf)()`):
// the shipped code in this file needs it.
extern s32 (*D_80116444_gpuPrintf)(char *, ...);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
char D_801003E4_clearOTagFmt[] = "ClearOTag(%08x,%d)...\n";
char D_801003FC_clearOTagRFmt[] = "ClearOTagR(%08x,%d)...\n";
// Ends here: the 0x12 bytes after it (0x80000000, 0, 0, 0x00010002, 0x024E) are not part of it; no name, pointer or relocation in any image reaches them.
u32 D_80116508_nop2 = 0;
u32 D_801164F4_otTermNop = 0x4FFFFFF;

u32 *ClearOTag_80108C90(u32 *ot, s32 n) {
    u32 *t;

    if (D_80116448_gpuEnv.debug >= 2) {
        D_80116444_gpuPrintf(D_801003E4_clearOTagFmt, ot, n);
    }
    while (--n) {
        ((OtTag *)ot)->len = 0;
        ((OtTag *)ot)->addr = PTOI(u32, (ot + 1));
        ot++;
    }

    t = &D_80116508_nop2;
    *t = (PTOI(u32, &D_801164F4_otTermNop)& 0xFFFFFF) | 0x04000000;
    *ot = PTOI(u32, t)& 0xFFFFFF;
    return ot;
}

// libgpu ClearOTagR
u32 *ClearOTagR_80108D58(u32 *ot, s32 n) {
    u32 *t;

    if (D_80116448_gpuEnv.debug >= 2) {
        D_80116444_gpuPrintf(D_801003FC_clearOTagRFmt, ot, n);
    }

    D_80116440_gpuJtbPtr->otc(ot, n);
    t = &D_80116508_nop2;
    *t = (PTOI(u32, &D_801164F4_otTermNop)& 0xFFFFFF) | 0x04000000;
    *ot = PTOI(u32, t)& 0xFFFFFF;
    return ot;
}

// libgpu DrawPrim
void DrawPrim_80108E04(u32 *p) {
    s32 len = ((OtTag *)p)->len;
    D_80116440_gpuJtbPtr->sync(0);
    D_80116440_gpuJtbPtr->cwb(p + 1, len);
}
