#include "native/psx_mem.h"

void psx_arena_fixup_scratchpad_globals(void) {
    extern void *D_800B2190_collisionProbes;
    extern void *D_800B2194_collisionPos;
    extern void *D_800B2198_collisionPrev;
    extern void *D_800B219C_collisionObj;
    extern void *D_800B21A0_collisionSkip;
    extern void *D_800B3400_roomObjScratch;
    extern void *D_800AF3C4_hitRecord;
    extern void *D_800AF3C8_areaResult;

    D_800B2190_collisionProbes = (void *)psx_scratchpad;
    D_800B2194_collisionPos    = (void *)(psx_scratchpad + 0x80);
    D_800B2198_collisionPrev   = (void *)(psx_scratchpad + 0x8C);
    D_800B219C_collisionObj    = (void *)(psx_scratchpad + 0xB8);
    D_800B21A0_collisionSkip   = (void *)(psx_scratchpad + 0x140);
    D_800B3400_roomObjScratch  = (void *)psx_scratchpad;
    D_800AF3C4_hitRecord       = (void *)(psx_scratchpad + 0x3F0);
    D_800AF3C8_areaResult      = (void *)(psx_scratchpad + 0x3D4);
}
