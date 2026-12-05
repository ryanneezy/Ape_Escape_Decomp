#include "ctx.h"
#include "banana.h"

// pad->motor[port][motor] and pad->motorTimer[port][motor], in the order the bytes add the indices: the motor byte
// with the motor index added last, the timer as a byte offset (port * 8 + pad) + motor * 4 with the field's offset
// in the store
void Banana_PadSetMotor_80101844(BananaPad *pad, s32 port, s32 motor, u8 val, s32 frames, u8 force) {
    u8 *q;

    if (force || val >= *(motor + *(port + pad->motor))) {
        *(motor + *(port + pad->motor)) = val;
        q = (u8 *)(port * 8 + PTOI(s32, pad)) + (motor << 2);
        *(s32 *)(q + offsetof(BananaPad, motorTimer)) = frames;
    }
}
