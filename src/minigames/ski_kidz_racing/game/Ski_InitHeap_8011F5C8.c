// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_D_801404C0_heapHigh
#include "ctx.h"
#include "minigame_heap.h"
#include "ski.h"

// Declared as `Block *D_801404C0_heapHigh` (ski.h declares `u8 *D_801404C0_heapHigh`): the shipped code in this file
// needs it.
Block *D_801404C0_heapHigh = 0;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
Block **D_801404C4_heapHeadPtr = 0;

// Data other files use too (declared in their headers), defined in the file that owns it.
struct Block *D_801404B8_heapHead = 0;
u8 *D_801404BC_heapEnd = 0;

void Ski_InitHeap_8011F5C8(void) {
    Block *b = (Block *)PSX_RAM_PTR(0x80181000);

    D_801404B8_heapHead = b;
    D_801404C0_heapHigh = b;
    D_801404BC_heapEnd = (u8 *)PSX_RAM_PTR(0x801E8000);
    *(s32 *)&b->next = 0;
    b->size = 0;
    D_801404C4_heapHeadPtr = &D_801404B8_heapHead;
}

char *Ski_MakeCdPath_8011F5FC(s32 name) {
    D_80178170_pathBuf[0] = D_80100340_cdPrefix[0];
    strcat(D_80178170_pathBuf[0].s, name);
    return D_80178170_pathBuf[0].s;
}
