// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_strcat
#include "ctx.h"
#include "minigame_heap.h"
#include "libc.h"
#include "boxing.h"

// Declared as returning void and taking argument 1 as CdPath * and argument 2 as void * (Sony's declaration in libc.h:
// char *strcat(char *, char *)): the shipped code in this file needs it.
extern void strcat(CdPath *, void *);

void Boxing_UpdateBgmFade_80112224(void) {
    s16 old;

    if (D_80135DCA_bgmFadeStep != 0 && D_80135DC0_bgmSeq >= 0) {
        old = D_80135DCC_bgmVolume;
        D_80135DCC_bgmVolume += D_80135DCA_bgmFadeStep;
        if (D_80135DCC_bgmVolume < 0) {
            D_80135DCA_bgmFadeStep = 0;
            D_80135DCC_bgmVolume = 0;
        }

        if (D_80135DCC_bgmVolume >= 0x1C00) {
            D_80135DCC_bgmVolume = 0x1BFF;
            D_80135DCA_bgmFadeStep = 0;
        }

        if ((old ^ D_80135DCC_bgmVolume) & 0xFF80) {
            Snd_SetSeqVolume_801280E0(D_80135DC0_bgmSeq, D_80135DCC_bgmVolume >> 7);
        }
    }
}

void Boxing_Fatal_801122BC(void *arg) {
    if (arg != 0) {
        printf(D_80100040_errFmt, arg);
    }

    *(s16 *)PSX_RAM_PTR(0x801FFFFF) = 0;
}

CdPath *Boxing_MakeCdPath_801122EC(void *arg) {
    D_80168FD0_pathBuf = D_8010004C_cdPrefix;
    strcat(&D_80168FD0_pathBuf, arg);
    return &D_80168FD0_pathBuf;
}
