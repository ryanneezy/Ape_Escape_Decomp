#include "ctx.h"
#include "banana.h"
#include "mini3_libgpu.h"
#include "libetc.h"

void Banana_DispFlip_80101368(BananaDisp *disp) {
    void *ot;

    VSync(0);
    DrawSync_8010886C(0);
    PutDrawEnv_80108ED0(&disp->drawEnv[disp->bufIndex]);
    PutDispEnv(&disp->dispEnv[disp->bufIndex ^ 1]);
    DrawOTag_80108E60(PTOI(s32, disp->curOt));
    disp->bufIndex = (disp->bufIndex == 0);
    // volatile: forces bufIndex to be reloaded after the store above; needed for the byte match
    ot = (u8 *)disp + (*(volatile u8 *)&disp->bufIndex << 6);
    disp->curOt = (u32 *)ot;
    ClearOTag_80108C90(ot, 0x10);
}
