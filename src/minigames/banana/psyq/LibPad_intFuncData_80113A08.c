// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_80118C20_padFuncRecvAuto
#define DECLARES_D_80118C24_padFuncClrCmdNo
#include "ctx.h"
#include "mini3_libpad.h"

// Declared as `s32 (*D_80118C20_padFuncRecvAuto)()` (mini3_libpad.h declares `void *D_80118C20_padFuncRecvAuto`): the
// shipped code in this file needs it.
extern s32 (*D_80118C20_padFuncRecvAuto)();

// Declared as `s32 (*D_80118C24_padFuncClrCmdNo)()` (mini3_libpad.h declares `void *D_80118C24_padFuncClrCmdNo`): the
// shipped code in this file needs it.
extern s32 (*D_80118C24_padFuncClrCmdNo)();

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern u8 *D_80118C7C_sioData;

// Psy-Q LIBPAD padif.obj internal, a variant of main's LIBPAD_PADIF_290 (0.85 op match; 223 vs 229 instructions): the per-port read state machine.
s32 LibPad_intFuncData_80113A08(PadPort *p) {
    s32 flag;
    s32 i;
    s32 r;
    s32 idx;
    s32 *st;
    s32 addr;
    s32 t;
    s32 *tb;

    D_80118C0C_padFuncCurrLimit(p);
    flag = 0;

    if (D_80118C4C_padModeMtap != 0 && (t = *p->rxRaw, (t >> 4) == 8)) {
        flag = p->cmd == 0;
    }

    if (flag) {
        for (i = -1; i < 4; i++) {
            if (--D_80118C78_sioBytesLeft <= 0) {
                break;
            }

            if (i >= 0) {
                D_80118C0C_padFuncCurrLimit(PTOI(s32, p->unkC)+ i * 0xF0);
            }

            r = LibPad_padSioRW2_80112B34(p, (u8)D_80118C08_padFuncGetTxd(p, 1));
            if (r < 0) {
                return r;
            }

            setRC2wait(0x3C);

            if (!_padClrIntSio0()) {
                return -3;
            }
        }
    }

    idx = D_80118C40_padSioChan == 0;

    if (D_80118C78_sioBytesLeft >= 2) {
        tb = D_80118C58_padFixResult;
        st = &tb[idx];

        while (1) {
            if (*st < 0) {
                // goto out leaves both loops; a break plus a test after the loop adds a compare; needed for the byte match
                goto out;
            }

            if (*st > 0) {
                addr = PTOI(s32, D_80118C34_padPorts[idx].unkC)+ *st * 0xF0 - 0xF0;
                D_80118C20_padFuncRecvAuto(addr);
            }

            switch (*st) {
            case 4:
                *st = 3;
                break;
            case 3:
                D_80118C20_padFuncRecvAuto(addr - 0xF0);
                *st = 1;
                break;
            case 0:
            case 1:
                addr = PTOI(s32, &D_80118C34_padPorts[idx]);
                D_80118C20_padFuncRecvAuto(addr);
                D_80118C24_padFuncClrCmdNo(addr);
                *st = -1;
                break;
            }

            r = LibPad_padSioRW_8011295C(p, (u8)D_80118C08_padFuncGetTxd(p, flag));
            if (r < 0) {
                return r;
            }

            setRC2wait(0x3C);

            if (!_padClrIntSio0()) {
                return -3;
            }

            if (--D_80118C78_sioBytesLeft < 2) {
                break;
            }
        }
    }
out:
    while (--D_80118C78_sioBytesLeft > 0) {
        r = LibPad_padSioRW_8011295C(p, (u8)D_80118C08_padFuncGetTxd(p, flag));
        if (r < 0) {
            return r;
        }

        setRC2wait(0x3C);

        if (!_padClrIntSio0()) {
            return -3;
        }
    }

    do { do { do { do { do { do { 
    LibPad_padWaitRXready_80112DF8();
    p->rxRaw[p->rxCount++] = *D_80118C7C_sioData;
    } while (0); } while (0); } while (0); } while (0); } while (0); } while (0); 

    D_80118C00_padFuncNextPort(0);
    return 0;
}
