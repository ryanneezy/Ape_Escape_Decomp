// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_CdRead
#include "ctx.h"
#include "libcd.h"
#include "minigame_heap.h"
#include "ski.h"
#include "libc.h"

// Declared as taking buf as u8 * (Sony's declaration in libcd.h: int CdRead(int sectors, u32 *buf, int mode)): the
// shipped code in this file needs it.
extern s32 CdRead(s32, u8 *, s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern u8 D_801793B8_loadSectorBuf[];

// Data other files use too (declared in their headers), defined in the file that owns it.
char D_80100334_errFmt[] = "ERR - '%s'";
s32 D_801404B0_lastFileSize = 0;
CdPath D_80100340_cdPrefix[1] = { { "\\MINIGAME\\MINI1\\" } };

static inline char *make_path(char *name) {
    D_80178170_pathBuf[0] = D_80100340_cdPrefix[0];
    strcat(D_80178170_pathBuf[0].s, name);
    return D_80178170_pathBuf[0].s;
}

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

u8 *Ski_LoadFile_8011E4E0(char *name, u8 *dst) {
    CdlFILE file;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    u8 unused[8];
    u8 result[8];
    s32 size;
    s32 rem;
    s32 n;
    u8 *buf;

    while (CdSearchFile(&file, make_path(name)) == 0) {
    }
    while (CdControl(CdlSetloc, (u8 *)&file.pos, 0) == 0) {
    }

    size = file.size;
    D_801404B0_lastFileSize = size;
    n = (size + 3) & ~3;

    if (dst != 0) {
        buf = dst;
    } else {
        buf = (u8 *)heap_alloc(n + 4);
        if (buf == 0) {
            if (name != 0) {
                printf(D_80100334_errFmt, name);
            }

            *(s16 *)PSX_RAM_PTR(0x801FFFFF) = 0;
        }
    }

    rem = size & 0x7FF;

    if (size >= 0x800) {
        while (CdRead(size / 0x800, buf, CdlModeSpeed) == 0) {
        }
        while (CdReadSync(0, result) > 0) {
        }
    }

    if (rem > 0) {
        if (size >= 0x800) {
            CdIntToPos(CdPosToInt(&file.pos) + size / 0x800, &file.pos);

            while (CdControl(CdlSetloc, (u8 *)&file.pos, 0) == 0) {
            }
        }
        while (CdRead(1, D_801793B8_loadSectorBuf, CdlModeSpeed) == 0) {
        }
        while (CdReadSync(1, result) > 0) {
        }

        bcopy(D_801793B8_loadSectorBuf, buf + (size - rem), rem + 1);
    }

    return buf;
}
