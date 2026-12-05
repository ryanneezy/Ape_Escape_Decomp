// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_memcpy
#include "ctx.h"
#include "libgpu.h"
#include "mini3_libgpu.h"

// Declared as taking 3 arguments (Sony's declaration in libc.h: void *memcpy()): the shipped code in this file needs
// it.
extern void *memcpy(void *, void *, s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
char D_80100428_putDrawEnvFmt[] = "PutDrawEnv(%08x)...\n";
char D_80100440_drawOTagEnvFmt[] = "DrawOTagEnv(%08x,&08x)...\n";

DRAWENV *PutDrawEnv_80108ED0(DRAWENV *env) {
    if (D_80116448_gpuEnv.debug >= 2) {
        D_80116444_gpuPrintf(D_80100428_putDrawEnvFmt, env);
    }

    LibGpu_SetDrawEnv2_8010998C((u8 *)&env->dr_env.tag, env);
    env->dr_env.tag |= 0xFFFFFF;
    D_80116440_gpuJtbPtr->addque2(D_80116440_gpuJtbPtr->cwc, &env->dr_env.tag, 0x40, 0);
    memcpy(&D_80116448_gpuEnv.draw, env, 0x5C);
    return env;
}

// libgpu DrawOTagEnv
void DrawOTagEnv_80108F90(u32 *ot, DRAWENV *env) {
    if (D_80116448_gpuEnv.debug >= 2) {
        D_80116444_gpuPrintf(D_80100440_drawOTagEnvFmt, ot, env);
    }

    LibGpu_SetDrawEnv2_8010998C((u8 *)&env->dr_env.tag, env);
    env->dr_env.tag = (env->dr_env.tag & 0xFF000000) | (PTOI(u32, ot)& 0xFFFFFF);
    D_80116440_gpuJtbPtr->addque2(D_80116440_gpuJtbPtr->cwc, &env->dr_env.tag, 0x40, 0);
    memcpy(&D_80116448_gpuEnv.draw, env, 0x5C);
}

// libgpu GetDrawEnv
DRAWENV *GetDrawEnv_80109068(DRAWENV *env) {
    memcpy(env, &D_80116448_gpuEnv.draw, 0x5C);
    return env;
}
