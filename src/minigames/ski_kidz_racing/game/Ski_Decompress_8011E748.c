// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_801FFFFF_heapPanic
#include "ctx.h"
#include "minigame_heap.h"
#include "ski.h"

// Declared as `s16 D_801FFFFF_heapPanic __attribute__((section(".data")))` (boxing.h declares `struct Panic
// D_801FFFFF_heapPanic`): the shipped code in this file needs it.
extern s16 D_801FFFFF_heapPanic __attribute__((section(".data")));

static inline void *heap_alloc(s32 size) {
    Block *cur;
    Block *next;
    Block *blk;
    u8 *limit;

    size = (size + 0xB) & ~3;
    cur = D_801404B8_heapHead;
    do {
        next = cur->next;
        blk = (Block *)((u8 *)cur + cur->size);
        limit = (u8 *)next;

        if (next == 0) {
            limit = D_801404BC_heapEnd;
        }

        if (!(limit - (u8 *)blk < size)) {
            blk->next = next;
            blk->size = size;

            if (cur != blk) {
                cur->next = blk;
            }

            if (D_801404C0_heapHigh < (u8 *)cur + size) {
                D_801404C0_heapHigh = (u8 *)cur + size;
            }

            return blk + 1;
        }

        cur = next;
    } while (next != 0);

    return 0;
}

// The packed file header: the unpacked size, then a second word this code does not read.
typedef struct {
    s32 size;
    s32 unk4;
} PackHdr;

typedef union { s32 i; float f; } ZF;
u8 *Ski_Decompress_8011E748(u8 *src, u8 *dst) {
    ZF count;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    u8 unused[16];
    u8 ring[256];
    s32 size;
    u8 *in;
    u8 *out;
    s32 pos;
    s32 flags;
    s16 bits;
    s32 off;
    s32 len;
    s32 l1;
    u8 *buf;
    u8 *rp;

    size = ((PackHdr *)src)->size;

    if (dst != 0) {
        buf = dst;
    } else {
        buf = (u8 *)heap_alloc(size);
        if (buf == 0) {
            D_801FFFFF_heapPanic = 0;
        }
    }

    in = src + sizeof(PackHdr);
    pos = 0;
    flags = 0;
    bits = 8;
    count.f = 0;

    if (size > 0) {
        rp = ring;
        out = buf;

        do {
            if (++bits < 8) {
                flags <<= 1;
            } else {
                flags = *in++;
                bits = 0;
            }

            if (!(flags & 0x80)) {
                u8 c;
                u8 *r;
                s32 np = pos + 1;
                c = *in++;
                count.i++;
                r = (u8 *)(pos + PTOI(s32, rp));
                pos = np & 0xFF;
                *r = *out++ = c;
            } else {
                off = *in++ - 0x100;
                len = *in++;
                if (len == 0) {
                    len = *in++;
                    len |= *in++ << 8;
                }

                l1 = len + 1; if (size < count.i + l1) {
                    D_801FFFFF_heapPanic = 0;
                }
                while (len >= 0) {
                    u8 c;
                    u8 *r;
                    s32 np;
                    s32 q;
                    count.i++;
                    q = pos + off;
                    np = pos + 1;
                    r = (u8 *)(pos + PTOI(s32, rp));
                    pos = np & 0xFF;
                    c = rp[q & 0xFF];
                    len--;
                    *r = *out++ = c;
                }
            }
        } while (count.i < size);
    }

    return buf;
}
