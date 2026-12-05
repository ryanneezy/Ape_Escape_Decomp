#include "ctx.h"
#include "mini3_libpad.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_80118C3C_padGunExec = 0;
extern void (*D_80118C30_padFuncGetGunPos)(void);
extern void (*D_80118C2C_padFuncSetGunPort)(void);

// Psy-Q LIBPAD padif.obj internal, same logic as main's LIBPAD_PADIF_48 (0x8002DF58), with the port-struct byte fields one lower (0x36 vs main's 0x37), a different LIBPAD build: port-interface helper.
s32 LibPad_intFuncCmd_801137E4(PadPort *p) {
    if (D_80118C40_padSioChan == D_80118C50_padChanStart && D_80118C3C_padGunExec) {
        D_80118C30_padFuncGetGunPos();
        D_80118C2C_padFuncSetGunPort();
    }

    if (D_80118C80_sendAuto) {
        D_80118C18_padFuncSendAuto(PTOI(s32, p->unkC));
        D_80118C18_padFuncSendAuto(PTOI(s32, p->unkC)+ 0xF0);
    }

    if (p->cmd != 0) {
        return LibPad_padSioRW2_80112B34(p, p->cmd);
    }

    return LibPad_padSioRW2_80112B34(p, 0x42);
}
