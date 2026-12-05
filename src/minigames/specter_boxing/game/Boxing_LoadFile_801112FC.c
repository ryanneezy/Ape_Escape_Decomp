// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_CdRead
#define DECLARES_bcopy
#define DECLARES_D_8010004C_cdPrefix
#define DECLARES_D_80168FD0_pathBuf
#define DECLARES_D_8016A250_packToc
#include "ctx.h"
#include "libcd.h"
#include "minigame_heap.h"
#include "boxing.h"
#include "libc.h"

// Declared as taking buf as u8 * (Sony's declaration in libcd.h: int CdRead(int sectors, u32 *buf, int mode)): the
// shipped code in this file needs it.
extern s32 CdRead(s32, u8 *, s32);

// Declared as returning void and taking argument 2 as void * (Sony's declaration in libc.h: void *bcopy(u8 *, u8 *,
// int)): the shipped code in this file needs it.
extern void bcopy(u8 *, void *, s32);

// Declared as `CdPath D_8010004C_cdPrefix[]` (boxing.h declares `struct CdPath D_8010004C_cdPrefix`): the shipped code
// in this file needs it.
CdPath D_8010004C_cdPrefix[] = { { "\\MINIGAME\\MINI2\\" } };

// Declared as `CdPath D_80168FD0_pathBuf[]` (boxing.h declares `struct CdPath D_80168FD0_pathBuf`): the shipped code in
// this file needs it.
extern CdPath D_80168FD0_pathBuf[];

// Declared as `s32 D_8016A250_packToc[0x54]` (boxing.h declares `s32 D_8016A250_packToc`): the shipped code in this file
// needs it. It is the pack's table of contents: 0x150 bytes copied from its first sector.
s32 D_8016A250_packToc[0x54];

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern char D_80169010_packName[];
CdlFILE D_8016A238_packFile;

// Data other files use too (declared in their headers), defined in the file that owns it.
char D_80100040_errFmt[] = "ERR - '%s'";
s32 D_80135E04_lastFileSize = 0;

typedef struct Arc {
    CdlFILE file;
    s32 table[0x54];
} Arc;

static inline char *make_path(char *name) {
    D_80168FD0_pathBuf[0] = D_8010004C_cdPrefix[0];
    strcat(D_80168FD0_pathBuf[0].s, name);
    return D_80168FD0_pathBuf[0].s;
}

static inline void *heap_alloc(s32 size) {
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

u8 *Boxing_LoadFile_801112FC(char *name, u8 *dst) {
    CdlFILE file;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    u8 unused[8];
    u8 result[8];
    u8 sector[0x800];
    s32 size;
    s32 rem;
    s32 n;
    s16 idx;
    u8 *buf;

    if (name[0] == 0) {
        idx = name[1] * 2;

        if (strcmp(D_80169010_packName, name + 2) != 0) {
            strcpy(D_80169010_packName, name + 2);
            name = make_path(name + 2);
            while (CdSearchFile(&D_8016A238_packFile, name) == 0) {
            }
            while (CdControl(CdlSetloc, (u8 *)&D_8016A238_packFile.pos, 0) == 0) {
            }
            while (CdRead(1, sector, CdlModeSpeed) == 0) {
            }
            while (CdReadSync(1, result) > 0) {
            }

            bcopy(sector, D_8016A250_packToc, 0x150);
        }

        CdIntToPos(CdPosToInt(&D_8016A238_packFile.pos) + D_8016A250_packToc[idx] / 2048, &file.pos);
        file.size = D_8016A250_packToc[idx + 1];
    } else {
        name = make_path(name);
        while (CdSearchFile(&file, name) == 0) {
        }
    }
    while (CdControl(CdlSetloc, (u8 *)&file.pos, 0) == 0) {
    }

    size = file.size;
    D_80135E04_lastFileSize = size;
    n = (size + 3) & ~3;

    if (dst != 0) {
        buf = dst;
    } else {
        buf = (u8 *)heap_alloc(n + 4);
        if (buf == 0) {
            if (name != 0) {
                printf(D_80100040_errFmt, name);
            }

            *(s16 *)PSX_RAM_PTR(0x801FFFFF) = 0;
        }
    }

    rem = size % 0x800;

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
        while (CdRead(1, sector, CdlModeSpeed) == 0) {
        }
        while (CdReadSync(1, result) > 0) {
        }

        bcopy(sector, buf + (size - rem), rem + 1);
    }

    return buf;
}
