// cutscene_glow.c: the glow command, 0x8013B400-0x8013B93C, Cutscene_CmdDrawGlow_8013B400 alone. One of the
// developers' original files, a one-function file, recovered from the link layout: 2 nop words of padding after
// Cutscene_CmdTvScanlines_8013AFC0 end the object before it; 1 nop word pad it out to a 16-byte boundary, ending
// the object. The file name is ours: no string in the overlay names a source file. One
// setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
#include "ctx.h"
#include "inline_n.h"
#include "game.h"
#include "ottag.h"
#include "libgpu.h"
#include "gpuwords.h"
#include "cutscene.h"
#include "libgte.h"
#include "roommodel.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u16 D_8013C800_glowCluts[] = { 0x7C2D, 0x7C6D, 0, 0, 0, 0, 0, 0 };

typedef struct {
    SVECTOR v;
    s32 c8;
    s32 cC;
    s32 otz;
    u32 sxy;
} Scratch;

typedef struct {
    u8 unk0;
    u8 unk1;
    u8 cmd;                             // packet byte 2: the command number, index into D_8013C21C_cmdHandlers
    u8 colourSel;                       // packet byte 3: picks one of three random r/g/b formulas (0 and default: blue largest; 1: red and green, low blue; 2: red largest)
} Arg0;

void Cutscene_CmdDrawGlow_8013B400(Arg0 *cmd, s16 *args) {
    MATRIX m;
    Scratch *sp;
    PolyFT4Words *p;
    u32 *ot;
    s32 fp;
    s32 ang;
    s32 j;
    s32 k;
    s32 s;
    s32 base;
    s32 e1;
    s32 e2;
    u32 w;
    u32 h;
    s16 sy;
    u16 sx;
    u32 r;
    u32 g;
    u32 b;
    u32 ra;
    u32 rb;
    u32 r4;
    s16 r5;
    s32 xy0;
    s32 xy1;
    s32 xy2;
    s32 xy3;

    Cutscene_BuildMatrix_801396E4((struct Unk801396E4 *)&m, args, 1);
    CompMatrix(&D_800E7980_viewMatrix, &m, &m);
    SetRotMatrix(&m);
    SetTransMatrix(&m);
    fp = ReadGeomScreen();
    ang = (D_800EC410_game.frame & 0xF) << 8;
    #ifdef APE_NATIVE
    sp = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    sp = (Scratch *)0x1F800000;
    #endif
    sp->c8 = (rcos(ang) * 48) >> 12;
    sp->cC = (rsin(ang) * 48) >> 12;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    s = *args;
    p = (PolyFT4Words *)D_800EC410_game.prim;

    for (j = 0; j < 4; j++) {
        k = -1;
        for (; k < 2; k += 2) {
            e2 = sp->c8 * j;
            sp->v.vy = 0;
            sp->v.vx = e2 * k;
            sp->v.vz = sp->cC * j * k;
            gte_ldv0(&sp->v);
            gte_rtps();
            gte_stsxy(&sp->sxy);
            gte_stszotz(&sp->otz);
            sx = sp->sxy;
            sy = (s32)sp->sxy >> 16;
            if ((u32)(sp->otz - 1) < 0xFFF && (u16)(sx + 0x20) < 0x1C1 && sy >= -0x20 && sy < 0x121) {
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                base = j * 3 + (s16)(((D_800AE9D0_rand1 >> 8) & 7) + 2);
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                e1 = base + (((D_800AE9D0_rand1 >> 8) & 0xF) * j) / 4;
                D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
                e2 = base + (((D_800AE9D0_rand1 >> 8) & 0xF) * j) / 4;
                w = ((((u32)(e2 * s) >> 12) * fp) * 72960) / 92160 / sp->otz;
                e1 = (u32)(e1 * s) >> 12;
                h = (u32)(e1 * fp) / sp->otz;
                r4 = D_800AE9D0_rand1 * 5 + 1;
                D_800AE9D0_rand1 = r4;
                r4 >>= 8;
                r5 = D_800AE9D2_rand2 * 5 + 1;
                xy0 = ((sy - w) << 16) | (((s16)sx - h) & 0xFFFF);
                xy1 = ((sy - w) << 16) | (((s16)sx + h) & 0xFFFF);
                xy2 = ((sy + w) << 16) | (((s16)sx - h) & 0xFFFF);
                xy3 = ((sy + w) << 16) | (((s16)sx + h) & 0xFFFF);
                D_800AE9D2_rand2 = r5;
                r5 >>= 8;
                ra = r4 & 0x1F;
                rb = r5 & 0x1F;

                switch (cmd->colourSel) {
                case 0:
                default:
                    r = 0x18;
                    g = rb + 0x18;
                    b = ra + 0x40;
                    break;
                case 1:
                    r = ra + 0x28;
                    g = rb + 0x20;
                    b = 0x10;
                    break;
                case 2:
                    r = ra + 0x38;
                    g = 0x14;
                    b = (rb >> 1) + 8;
                    break;
                }

                setlen(p, 9);
                p->xy0 = xy0;
                p->xy1 = xy1;
                p->xy2 = xy2;
                p->xy3 = xy3;
                r = (r >> 2) + ((r * (5 - j)) >> 2);
                g = (g >> 2) + ((g * (5 - j)) >> 2);
                b = (b >> 2) + ((b * (5 - j)) >> 2);
                p->c0 = (b << 16) | (g << 8) | r | 0x2E000000;
                p->uv0 = D_8013C800_glowCluts[(j & 3) == 2] << 16;
                p->uv2 = 0x3F00;
                p->uv1 = 0x3B003F;
                p->uv3 = 0x3F3F;
                addPrim(&ot[sp->otz], p);
                p++;
            }
        }
    }

    D_800EC414_gamePrim = (u8 *)p;
}
