// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_PadSetActAlign_80112174
#include "ctx.h"
#include "banana.h"
#include "mini3_libpad.h"

// Declared as returning s32 (the definition returns void): the shipped code in this file needs it.
s32 PadSetActAlign_80112174(int port, int data);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern s32 D_80118CA8_padPortIds[2];
extern u8 D_80118CB0_padActAlign[8];

// *(i + o->state) is o->state[i] with the index added before the base, as the bytes have it
void Banana_PadCheckPort_801015A4(BananaPad *o, s32 i) {
    switch (PadGetState_80111E40(*(D_80118CA8_padPortIds + i))) {
    case PadStateDiscon:
        if (*(i + o->state) != BANANA_PAD_NONE) {
            Banana_PadSetConnected_8010180C(o, i, 0);
        }

        *(i + o->state) = BANANA_PAD_NONE;
        o->actAlignPending[i] = 1;
        break;
    case PadStateFindCTP1:
        if (*(i + o->state) == BANANA_PAD_NONE) {
            *(i + o->state) = 1;
            Banana_PadSetConnected_8010180C(o, i, 1);
        }
        break;
    case PadStateStable:
        if (*(i + o->state) == BANANA_PAD_NONE) {
            *(i + o->state) = BANANA_PAD_STABLE;
        }

        if (o->actAlignPending[i] != 0 && PadSetActAlign_80112174(D_80118CA8_padPortIds[i], PTOI(int, D_80118CB0_padActAlign)) != 0) {
            o->actAlignPending[i] = 0;
        }
        break;
    case PadStateFindPad:
    case PadStateFindCTP2:
    case PadStateReqInfo:
    case PadStateExecCmd:
        break;
    }

    if (*(i + o->state) == BANANA_PAD_STABLE) {
        Banana_PadSetMainModeWait_80101768(o, D_80118CA8_padPortIds[i], 1, 2);
        *(i + o->state) = 3;
        Banana_PadSetConnected_8010180C(o, i, 1);
        PadSetAct_801121F4(D_80118CA8_padPortIds[i], PTOI(s32, o->motor[i]), 2);
        o->actAlignPending[i] = 1;
    }
}
