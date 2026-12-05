// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_80116550_gpuStatus
#include "ctx.h"
#include "libgpu.h"
#include "mini3_libgpu.h"

// Declared as `u32 *D_80116550_gpuStatus` (mini3_libgpu.h declares `volatile u32 *D_80116550_gpuStatus`): the shipped
// code in this file needs it.
extern u32 *D_80116550_gpuStatus;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u32 D_80118D08_p0[10] = { 0 };
u32 D_80118D30_p1[8] = { 0 };

// Psy-Q LIBGPU sys.obj internal, same code as main's LIBGPU_SYS_1914: builds and sends the fill-rectangle packet behind ClearImage.
s32 LibGpu_clr_80109EE0(RECT *rect, u32 color) {

    rect->w = rect->w < 0 ? 0 : (rect->w > D_8011644C_vramWidth - 1 ? D_8011644C_vramWidth - 1 : rect->w);
    rect->h = rect->h < 0 ? 0 : (rect->h > D_8011644E_vramHeight - 1 ? D_8011644E_vramHeight - 1 : rect->h);

    if ((rect->x & 0x3F) || (rect->w & 0x3F)) {
        D_80118D08_p0[0] = (PTOI(u32, D_80118D30_p1)& 0xFFFFFF) | 0x08000000;
        D_80118D08_p0[1] = 0xE3000000;
        D_80118D08_p0[2] = 0xE4FFFFFF;
        D_80118D08_p0[3] = 0xE5000000;
        D_80118D08_p0[4] = 0xE6000000;
        D_80118D08_p0[5] = (*D_80116550_gpuStatus & 0x7FF) | 0xE1000000 | ((color >> 31) << 10);
        D_80118D08_p0[6] = (color & 0xFFFFFF) | 0x60000000;
        D_80118D08_p0[7] = *(u32 *)&rect->x;
        D_80118D08_p0[8] = *(u32 *)&rect->w;
        D_80118D30_p1[0] = 0x03FFFFFF;
        D_80118D30_p1[1] = LibGpu_param_8010A68C(3) | 0xE3000000;
        D_80118D30_p1[2] = LibGpu_param_8010A68C(4) | 0xE4000000;
        D_80118D30_p1[3] = LibGpu_param_8010A68C(5) | 0xE5000000;
    } else {
        D_80118D08_p0[0] = 0x05FFFFFF;
        D_80118D08_p0[1] = 0xE6000000;
        D_80118D08_p0[2] = (*D_80116550_gpuStatus & 0x7FF) | 0xE1000000 | ((color >> 31) << 10);
        D_80118D08_p0[3] = (color & 0xFFFFFF) | 0x02000000;
        D_80118D08_p0[4] = *(u32 *)&rect->x;
        D_80118D08_p0[5] = *(u32 *)&rect->w;
    }

    LibGpu_cwc_8010A644(PTOI(u32, D_80118D08_p0));
    return 0;
}
