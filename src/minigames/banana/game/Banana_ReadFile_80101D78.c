#include "ctx.h"
#include "libcd.h"
#include "mini3_libcd.h"
#include "libc.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
char D_80118CB8_pathFmt[] = "%s%s;1";
char D_8010003C_cdPrefix[] = "\\MINIGAME\\MINI3\\";

void Banana_ReadFile_80101D78(char *name, void *dst, u32 size) {
    CdlFILE fp;
    char buf[128];
    s32 r;

    sprintf(buf, D_80118CB8_pathFmt, D_8010003C_cdPrefix, name);
    size &= ~0x7FF;

    do {
        while (CdSearchFile(&fp, buf) == 0) {
        }

        if (fp.size < size) {
            size = fp.size;
        }

        CdControl_8010DFDC(CdlSetloc, (u8 *)&fp.pos, 0);
        CdRead_80110D90((size + 0x7FF) >> 11, PTOI(s32, dst), 0x80);

        while ((r = CdReadSync_80110E90(1, 0)) > 0) {
        }
    } while (r < 0);
}
