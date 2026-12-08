// mem.c: memory: the bump allocator over the area below D_800DF858_bumpPtr and the 64-block small
// allocator (Mem_Smalloc / Mem_Sfree) with its debug view and failure report, 0x8008C0E0-0x8008C464,
// Mem_GetBufBelowBumpPtrVar .. Mem_SmallocFail in address order. One of the developers' original files,
// recovered from the link layout: nop padding closes its text on both sides (2 words after
// RoomObj_ProbePoint, 3 before DebugText_Reset at 0x8008C470), and its rodata (D_800A6420_strSmallocError
// ..) starts and ends on padded 16-byte boundaries (8 bytes of padding before it, 12 after its last string).

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#include "ctx.h"
#include "game.h"
#include "libgpu.h"
#include "mem.h"
#include "libc.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 *D_800DF858_bumpPtr;
s32 D_800BF750_smallocOwners[64];
s32 D_800BF850_smallocStart;
u8 D_800BF858_smallocPool[131072];
char D_800A6420_strSmallocError[] = "Smalloc Error!\n";
char D_800A6430_strSmallocSize[] = "Size(%d),Cur(%d)\n";

// The debug view's lines are libgpu.h's LINE_F2, linked into the ordering table with its addPrim; the colour
// word is written whole.

u8 *Mem_SmallocFail_8008C428(s32 size);

// Returns &D_800DF858_bumpPtr minus the size rounded up to 4 (the address of the bump pointer itself, not its value); Game_ResetActors_80010B50 and DemoRoom_Main_80136000 (bns.0D9000) call it.
int Mem_GetBufBelowBumpPtrVar_8008C0E0(int size) {
    int aligned = (size + 3) >> 2;
    aligned <<= 2;
    return PTOI(int, &D_800DF858_bumpPtr)- aligned;
}

void Mem_Init_8008C0FC(void) {
    s32 i;

    i = 0x3F;
    do {
        D_800BF750_smallocOwners[i] = 0;
        i -= 1;
    } while (i >= 0);

    D_800BF850_smallocStart = 0;
    D_800DF858_bumpPtr = (u8 *)PSX_RAM_PTR(0x80102800);
}

void Mem_SetBumpPtr_8008C138(s32 ptr) {
#ifdef APE_NATIVE
    D_800DF858_bumpPtr = (u8 *)PSX_RAM_PTR(ptr);
#else
    D_800DF858_bumpPtr = (u8 *)ptr;
#endif
}

// Frees an allocation from Mem_Smalloc by clearing every pool block it owns.
void Mem_Sfree_8008C144(void *ptr) {
    s32 *p;
    s32 i;

    i = 0;
    p = D_800BF750_smallocOwners;
    do {
        if (*p == PTOI(s32, ptr)) {
            *p = 0;
        }

        i++;
        p++;
    } while (i < 0x40);
}

// The game's allocator; its failure message calls it "Smalloc". Hands out
// runs of 0x800-byte blocks from a 64-block pool (block owners D_800BF750_smallocOwners, search
// start D_800BF850_smallocStart); running out calls Mem_SmallocFail.
u8 *Mem_Smalloc_8008C17C(s32 size) {
    s32 nblocks;
    s32 i;
    s32 count;
    s32 start;
    s32 k;
    s32 j;
    u8 *ptr;

#ifdef APE_NATIVE
    if (size > 0x20000 || size < 0) {
        printf("Smalloc: suspicious size=%d (0x%X), returning NULL\n", size, (unsigned)size);
        return 0;
    }
#endif
    nblocks = (size + 0x7FF) / 0x800;
    if (nblocks == 0) {
        return 0;
    }

    if ((0x40 - D_800BF850_smallocStart) < nblocks) {
        Mem_SmallocFail_8008C428(size);
    }

    count = 0;

    for (i = D_800BF850_smallocStart; i < 0x40; i++) {
        if (D_800BF750_smallocOwners[i] == 0) {
            count++;
            if (count == nblocks) {
                j = i;
                start = j - count;
                ptr = &D_800BF858_smallocPool[(start + 1) * 0x800];

                if (start < j) {
                    k = start;
                    do {
                        ((u8 **)D_800BF750_smallocOwners)[j] = ptr;
                        j--;
                    } while (k < j);
                }

                D_800BF850_smallocStart = 0;
                return ptr;
            }
        } else {
            count = 0;
        }
    }

    return Mem_SmallocFail_8008C428(size);
}

u8 *Mem_BumpAlloc_8008C298(s32 size) {
    u8 *ptr;
    u8 *ret;

    ptr = D_800DF858_bumpPtr;
#ifdef APE_NATIVE
    if ((uintptr_t)(ptr + size) > (uintptr_t)PSX_RAM_PTR(0x801027FF)) {
#else
    if (PTOI(u32, (ptr + size))> 0x801027FFU) {
#endif
        ret = Mem_Smalloc_8008C17C(size);
    } else {
        D_800DF858_bumpPtr = ptr + (((size + 3) >> 2) * 4);
        ret = ptr;
    }

    return ret;
}

void Mem_DebugDrawBlocks_8008C2F4(void) {
    CVECTOR col;
    LINE_F2 *p;
    P_TAG *ot;
    s32 i;
    s16 top;
    s16 bottom;
    u8 len;
    u8 code;

    i = 0;
    top = 10;
    bottom = 0x1A;
    len = 3;
    code = GPU_CODE_LINE_F2;
    ot = (P_TAG *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    p = (LINE_F2 *)D_800EC410_game.prim;

    for (; i < 0x40; i++) {
        if (D_800BF750_smallocOwners[i] == 0) {
            col.r = 0;
            col.g = 0;
            col.b = 0;
        } else {
            col.r = ((((u32 *)D_800BF750_smallocOwners)[i] & 0x800) >> 4) + 0x40;
            col.g = ((((u32 *)D_800BF750_smallocOwners)[i] & 0x1000) >> 5) + 0x40;
            col.b = ((((u32 *)D_800BF750_smallocOwners)[i] & 0x2000) >> 6) + 0x40;
        }

        p->x0 = p->x1 = i + 0x118;
        p->y0 = top;
        p->y1 = bottom;
        *(u32 *)&p->r0 = *(u32 *)&col;
        setlen(p, len);
        p->code = code;
        addPrim(ot, p);
        p++;
    }

    D_800EC414_gamePrim = p;
}

// Out-of-memory in Mem_Smalloc: prints "Smalloc Error!" and "Size(%d),Cur(%d)",
// then stops (exit(1)).
u8 *Mem_SmallocFail_8008C428(s32 size) {
#ifdef APE_NATIVE
    printf("Smalloc fail: size=%d (0x%X), cur=%d, returning NULL\n", size, (unsigned)size, D_800BF850_smallocStart);
    return 0;
#endif
    printf(D_800A6420_strSmallocError);
    printf(D_800A6430_strSmallocSize, size, D_800BF850_smallocStart);
    exit(1);
}
