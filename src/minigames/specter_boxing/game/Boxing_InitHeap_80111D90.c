
#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#include "ctx.h"
#include "minigame_heap.h"
#include "boxing.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
Block **D_80135E14_heapHeadPtr = 0;

// Data other files use too (declared in their headers), defined in the file that owns it.
struct Block *D_80135E0C_heapHead = 0;
u8 *D_80135E10_heapEnd = 0;

void Boxing_InitHeap_80111D90(void) {
    Block *b = (Block *)PSX_RAM_PTR(0x80172000);

    D_80135E0C_heapHead = b;
    D_80135E10_heapEnd = (u8 *)PSX_RAM_PTR(0x801E4000);
    *(s32 *)&b->next = 0;
    b->size = 0;
    D_80135E14_heapHeadPtr = &D_80135E0C_heapHead;
}

void *Boxing_Alloc_80111DC0(s32 size) {
    Block *cur;
    Block *next;
    Block *blk;
    u8 *limit;

    size = (size + 0xB) & ~3;
    cur = D_80135E0C_heapHead;
    do {
        next = cur->next;
        blk = (Block *)((u8 *)cur + cur->size);
        limit = (u8 *)next;

        if (next == 0) {
            limit = D_80135E10_heapEnd;
        }

        if (!(limit - (u8 *)blk < size)) {
            blk->next = next;
            blk->size = size;

            if (cur != blk) {
                cur->next = blk;
            }

            return blk + 1;
        }

        cur = next;
    } while (next != 0);

    return 0;
}

void Boxing_Free_80111E28(void *ptr) {
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    Block save[2];
    Block *blk;
    Block *cur;
    Block *next;

    blk = (Block *)ptr - 1;
    cur = D_80135E0C_heapHead;
    // goto loop, not while/for: a real loop gets the panic flag's address hoisted out of it;
    // needed for the byte match
search:
    if (cur == blk) {
        if (cur->size == 0) {
            HEAP_PANIC();
        }

        cur->size = 0;
        goto merge;
    }

    cur = cur->next;
    if (cur == 0) {
        HEAP_PANIC();
    }

    goto search;
merge:
    cur = D_80135E0C_heapHead;
    while ((next = cur->next) != 0) {
        if (next->size == 0) {
            cur->next = next->next;
        } else {
            cur = next;
        }
    }
}
