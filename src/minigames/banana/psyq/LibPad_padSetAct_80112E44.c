#include "ctx.h"
#include "mini3_libpad.h"

// Psy-Q LIBPAD _padSetAct, op-for-op twin of mini1/mini2 (same file: 80112E50 = _padSetCmd).
void LibPad_padSetAct_80112E44(PadPort *obj, u8 *data, u8 len) {
    obj->actData = data;
    obj->actLen = len;
}

void LibPad_padSetCmd_80112E50(PadPort *obj, u8 cmd, void *data, u8 len) {
    obj->cmd = cmd;
    obj->cmdData = (u8 *)data;
    obj->cmdLen = len;
}
