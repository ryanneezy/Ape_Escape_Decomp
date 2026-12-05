//  D_80135E2A_cpuStrength is read through its constant address: the target load is an unsplit
// macro (lui/lhu in $v0, so the beqz slot is filled from the branch target), which
// a split-address symbol cannot produce; bytes are identical (tryx shows 2 masked
// reloc-asymmetry diffs, relchk 0 mismatches).

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#include "ctx.h"
#include "boxer.h"
#include "boxing.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern BoxerCpuParams func_8012EB84[]; // data, not a function: the BoxerCpuParams table (include/boxer.h)

void Boxing_InitCpuParams_8011311C(Boxer *o, s32 index) {
    s16 i;

    if (D_80135D08_gameFlags & 0x200) {
        i = *(s16 *)PSX_RAM_PTR(0x80135E2A);
    } else {
        i = (index & 1) + 1;
    }

    o->cpuParams = &func_8012EB84[i];
    o->cpuPunchTimer[1] = 0;
    o->cpuPunchTimer[0] = 0;
    o->cpuTimer = o->cpuParams->timerReload;
}
