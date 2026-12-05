// card_thread.c: the memory card thread (start, stop, reset, run, VSync), 0x80141A40-0x80141B94,
// CardMenu_ThreadStart_80141A40 .. CardMenu_ThreadVSync_80141B64 in address order (5 functions). One of the
// developers' original files, recovered from the link layout: it starts right after the data of the object before
// it (0x801403D4-0x80141A40, card_draw.c's): this linker places each object's rodata, data and bss right behind its
// code, as Sony's LIBMCX objects in bns.00E000 show, so data between two runs of code ends an object; its object's
// data (0x80141B94-0x80141BC0) follows, and this linker puts each object's data right behind its code, so the data
// closes the object. Every object starts 16-aligned here, so only 2 of its function starts
// could begin an object unseen (16-aligned, no padding before them); none of them shows anything either way, so it
// is one file as far as the layout shows. The file name is ours: no string in the overlay names a source file. One
// setting builds the whole file: GCC 2.8.1 -O2 -G0 with gas.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_OpenTh
#include "ctx.h"
#include "card.h"
#include "libapi.h"

// Declared as returning s32 and taking func as s32, argument 2 as s32 and argument 3 as s32 (Sony's declaration in
// libapi.h: s32 OpenTh(s32 (*func)(), u32, u32)): the shipped code in this file needs it.
extern s32 OpenTh(s32, s32, s32);

typedef struct Entry {
    u8 pad[0x94];
    s32 sr;                             // TCB reg[R_SR] (status register), set to 0x404
    u8 pad2[0x28];
} Entry;

typedef struct Holder {
    s32 unk0;
    s32 unk4;
    s32 **tcbh;                         // SysToT[1].head: the TCBH whose first word is the current TCB
    s32 unkC;
    Entry *tcb;                         // SysToT[2].head: the TCB array
} Holder;

extern s32 func_8002F220(void);
extern void func_8002F270(s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern Holder *D_80141BA0_sysToT;
s32 *D_80141BB0_mainTcb = 0;
s32 **D_80141BB4_currentTcbSlot = 0;
s32 D_80141BB8_threadId = 0;
s16 D_80141BBC_threadActive = 0;

s32 CardMenu_ThreadStart_80141A40(s32 entry) {
    Entry *p;
    s32 **tcbSlot;
    s32 gp;

    gp = func_8002F220();
    EnterCriticalSection();
    D_80141BB8_threadId = OpenTh(entry, 0x801EFFF0, gp);
    ExitCriticalSection();
    D_80141BBC_threadActive = 1;
    p = (Entry *) (PTOI(s32, D_80141BA0_sysToT->tcb)+ (u16) D_80141BB8_threadId * sizeof(Entry));
    p->sr = 0x404;
    tcbSlot = D_80141BA0_sysToT->tcbh;
    D_80141BB4_currentTcbSlot = tcbSlot;
    D_80141BB0_mainTcb = *tcbSlot;
    return 0;
}

s32 CardMenu_ThreadStop_80141AE4(void) {
    D_80141BBC_threadActive = 0;
    EnterCriticalSection();
    CloseTh(D_80141BB8_threadId);
    ExitCriticalSection();
    return 0;
}

s32 CardMenu_ThreadReset_80141B20(void) {
    D_80141BBC_threadActive = 0;
    return 0;
}

s32 CardMenu_ThreadRun_80141B30(void) {
    if (D_80141BBC_threadActive != 0) {
        func_8002F270(D_80141BB8_threadId);
    }

    return 0;
}

s32 CardMenu_ThreadVSync_80141B64(void) {
    if (D_80141BBC_threadActive != 0) {
        *D_80141BB4_currentTcbSlot = D_80141BB0_mainTcb;
    }

    return 0;
}
