// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_80140410_viewWidth
#include "ctx.h"
#include "ski.h"
#include "libgte.h"

// Declared as `u16 D_80140410_viewWidth` (ski.h declares `s16 D_80140410_viewWidth`): the shipped code in this file
// needs it.
extern u16 D_80140410_viewWidth;

typedef union {
    struct {
        s16 sx;
        s16 sy;
        s16 z;
        u16 flag;
    } f;

    s32 w[2];                           // the screen xy, then the depth and clip flags, as words
} SPEnt;

typedef struct {
    u16 uv0;
    u16 clut;
    u16 uv1;
    u16 tpage;
    u16 uv2;
    u16 uv3;
    u16 uv4;
    u16 uv5;
} TexQ;

typedef struct {
    u8 addr[3];
    u8 len;
    u32 rgbc;
    u32 xy0;
    u32 xy1;
    u32 xy2;
} PolyF3;

typedef struct {
    u8 addr[3];
    u8 len;
    u8 r0, g0, b0, code;
    u32 xy0;
    u16 uv0;
    u16 clut;
    u32 xy1;
    u16 uv1;
    u16 tpage;
    u32 xy2;
    u16 uv2;
    u16 pad2;
} PolyFT3;

typedef struct {
    u8 addr[3];
    u8 len;
    u32 rgbc;
    u32 xy0;
    u32 xy1;
    u32 xy2;
    u32 xy3;
} PolyF4;

typedef struct {
    u8 addr[3];
    u8 len;
    u8 r0, g0, b0, code;
    u32 xy0;
    u16 uv0;
    u16 clut;
    u32 xy1;
    u16 uv1;
    u16 tpage;
    u32 xy2;
    u16 uv2;
    u16 pad2;
    u32 xy3;
    u16 uv3;
    u16 pad3;
} PolyFT4;

typedef struct {
    u8 addr[3];
    u8 len;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    u16 uv0;
    u16 clut;
    s16 x1, y1;
    u16 uv1;
    u16 tpage;
    s16 x2, y2;
    u16 uv2;
    u16 pad2;
} PolyFT3s;

typedef struct {
    u8 addr[3];
    u8 len;
    u32 rgbc;
    u32 xy0;
    u32 xy1;
} LineF2;

// The packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    PolyF3 *f3;
    PolyFT3 *ft3;
    PolyFT3s *ft3s;
    PolyF4 *f4;
    PolyFT4 *ft4;
    LineF2 *lf2;
} PrimCursor;

// The screen-space vertex cache on the scratchpad.
#ifdef APE_NATIVE
#define SP ((SPEnt *)(uintptr_t)psx_scratchpad)
#else
#define SP ((SPEnt *)0x1F800000)
#endif

// OTZ read with the destination named as an INPUT, not an output: the target
// reloads the (never-set) variable's stack slot into a spill register, overwrites
// it with mfc2 and branches on that same register with no store back, which is
// what reload does when it thinks the register still holds the variable.
// "=r" gets a different register and "=r" + "0" keeps a dead store in the delay slot.
// mtc2 x3 with no nops between (gte_ldsxy3_n in gte_extra.h has them).
// SXY0-2 to a stride-8 SPEnt run, SZ1-3 to a word array.

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u32 *D_80140498_cellOtBase = 0;
SVECTOR D_8014028C_sphereLightDir = { -186, -296, -374, 0 };
TexQ D_801000F0_cellShapeTex[][2] = {
    {
        { 0x90E0, 0x7862, 0x90FF, 21, 0x9FE0, 0x9FFF, 0x90F0, 0x9FF0 },
        { 0x90E0, 0x7862, 0x90FF, 21, 0x9FE0, 0x9FFF, 0x90F0, 0x9FF0 },
    },
    {
        { 0x90E0, 0x7861, 0x90FF, 21, 0x9FE0, 0x9FFF, 0x90F0, 0x9FF0 },
        { 0x90E0, 0x7861, 0x90FF, 21, 0x9FE0, 0x9FFF, 0x90F0, 0x9FF0 },
    },
    { { 224, 0x7867, 255, 21, 0xFE0, 0xFFF, 240, 0xFF0 }, { 224, 0x7867, 255, 21, 0xFE0, 0xFFF, 240, 0xFF0 } },
    { { 255, 0x7867, 224, 21, 0xFFF, 0xFE0, 239, 0xFEF }, { 255, 0x7867, 224, 21, 0xFFF, 0xFE0, 239, 0xFEF } },
    {
        { 0x10E0, 0x7866, 0x10FF, 21, 0x1FE0, 0x1FFF, 0x10F0, 0x1FF0 },
        { 0x20FF, 0x7866, 0x20E0, 21, 0x2FFF, 0x2FE0, 0x20EF, 0x2FEF },
    },
    {
        { 0x20E0, 0x7866, 0x20FF, 21, 0x2FE0, 0x2FFF, 0x20F0, 0x2FF0 },
        { 0x10FF, 0x7866, 0x10E0, 21, 0x1FFF, 0x1FE0, 0x10EF, 0x1FEF },
    },
    {
        { 0x50E0, 0x7864, 0x50FF, 21, 0x5FE0, 0x5FFF, 0x50F0, 0x5FF0 },
        { 0x60FF, 0x7864, 0x60E0, 21, 0x6FFF, 0x6FE0, 0x60EF, 0x6FEF },
    },
    {
        { 0x60E0, 0x7864, 0x60FF, 21, 0x6FE0, 0x6FFF, 0x60F0, 0x6FF0 },
        { 0x50FF, 0x7864, 0x50E0, 21, 0x5FFF, 0x5FE0, 0x50EF, 0x5FEF },
    },
    {
        { 0x30E0, 0x7865, 0x30FF, 21, 0x3FE0, 0x3FFF, 0x30F0, 0x3FF0 },
        { 0x40FF, 0x7865, 0x40E0, 21, 0x4FFF, 0x4FE0, 0x40EF, 0x4FEF },
    },
    {
        { 0x40E0, 0x7865, 0x40FF, 21, 0x4FE0, 0x4FFF, 0x40F0, 0x4FF0 },
        { 0x30FF, 0x7865, 0x30E0, 21, 0x3FFF, 0x3FE0, 0x30EF, 0x3FEF },
    },
    {
        { 0x70E0, 0x7863, 0x70FF, 21, 0x7FE0, 0x7FFF, 0x70F0, 0x7FF0 },
        { 0x80FF, 0x7863, 0x80E0, 21, 0x8FFF, 0x8FE0, 0x80EF, 0x8FEF },
    },
    {
        { 0x80E0, 0x7863, 0x80FF, 21, 0x8FE0, 0x8FFF, 0x80F0, 0x8FF0 },
        { 0x70FF, 0x7863, 0x70E0, 21, 0x7FFF, 0x7FE0, 0x70EF, 0x7FEF },
    },
    {
        { 0x2060, 0x799D, 0x207F, 25, 0x3F60, 0x3F7F, 0x2070, 0x3F70 },
        { 0x207F, 0x799D, 0x2060, 25, 0x3F7F, 0x3F60, 0x206F, 0x3F6F },
    },
    {
        { 0x2060, 0x799D, 0x207F, 25, 0x3F60, 0x3F7F, 0x2070, 0x3F70 },
        { 0x207F, 0x799D, 0x2060, 25, 0x3F7F, 0x3F60, 0x206F, 0x3F6F },
    },
    {
        { 0x90E0, 0x7860, 0x90FF, 21, 0x9FE0, 0x9FFF, 0x90F0, 0x9FF0 },
        { 0x90E0, 0x7860, 0x90FF, 21, 0x9FE0, 0x9FFF, 0x90F0, 0x9FF0 },
    },
    { 0 },
};

// Data other files use too (declared in their headers), defined in the file that owns it.
u16 D_80140400_viewHeight = 0;

void Ski_DrawCellShape_8011A454(s32 x, s32 z) {
    VECTOR pad; // never used: holds the unused 16 bytes at sp+0x10 in the target frame
    s32 sz[3];
    s16 *hdr;
    SPEnt *e;
    s16 *cmd;
    PrimCursor pr;
    s16 i;
    s16 n;
    s16 zmin;
    u16 h;
    s32 c;
    SPEnt *b;
    s16 op;
    SPEnt *a;
    SPEnt *cc;
    SPEnt *d;

    hdr = D_80140480_cellShapes + D_8014047C_cellIndex[((((z >> 3) + 0x20) & 0x3F) << 6) | (((x >> 3) + 0x20) & 0x3F)];
    h = D_80140400_viewHeight + 0x20;
    zmin = D_8014039E_geomScreen >> 3;
    // cmd first walks the vertex list, then the command list after it: one
    // pointer for both is what puts it in $t1 in the first loop as well.
    cmd = hdr + 2;
    gte_ldv3c((SVECTOR *)cmd);
    n = hdr[0];
    if (n == 0) {
        return;
    }

    gte_rtpt_b();
    e = SP;

    if (n >= 0xFC) {
        for (;;) {
        }
    }

    cmd += 12;
    i = n - 1;
    gte_stsxy3_sz3(e, sz);

    while (i >= 0) {
        gte_ldv3c((SVECTOR *)cmd);
        c = 0;

        if ((u16)e->f.sx > D_80140410_viewWidth) {
            if (e->f.sx < 0) {
                c = 0x10000;
            } else {
                c = 0x20000;
            }
        }

        gte_rtpt_b();

        if ((u16)(e->f.sy + 0x10) > h) {
            if (e->f.sy < 0) {
                c |= 0x40000;
            } else {
                c |= 0x80000;
            }
        }

        c |= sz[0] - D_8014039E_geomScreen;
        if (c < 0) {
            c = 0x1F0000;
        } else if (c & 0x4000) {
            c = (c & 0xFFFF0000) | 0x3FFF;
        }

        e->w[1] = c;
        e++;
        c = 0;

        if ((u16)e->f.sx > 0x140) {
            if (e->f.sx < 0) {
                c = 0x10000;
            } else {
                c = 0x20000;
            }
        }

        if ((u16)(e->f.sy + 0x10) > h) {
            if (e->f.sy < 0) {
                c |= 0x40000;
            } else {
                c |= 0x80000;
            }
        }

        c |= sz[1] - D_8014039E_geomScreen;
        if (c < 0) {
            c = 0x1F0000;
        } else if (c & 0x4000) {
            c = (c & 0xFFFF0000) | 0x3FFF;
        }

        e->w[1] = c;
        e++;
        c = 0;

        if ((u16)e->f.sx > 0x140) {
            if (e->f.sx < 0) {
                c = 0x10000;
            } else {
                c = 0x20000;
            }
        }

        if ((u16)(e->f.sy + 0x10) > h) {
            if (e->f.sy < 0) {
                c |= 0x40000;
            } else {
                c |= 0x80000;
            }
        }

        c |= sz[2] - D_8014039E_geomScreen;
        if (c < 0) {
            c = 0x1F0000;
        } else if (c & 0x4000) {
            c = (c & 0xFFFF0000) | 0x3FFF;
        }

        e->w[1] = c;
        e++;
        cmd += 12;
        i -= 3;
        gte_stsxy3_sz3(e, sz);
    }

    D_80140498_cellOtBase = (u32 *)(D_801403A4_curOt + 0x41D);
    pr.b = D_80140464_modelPrimCursor;
    n = hdr[1];
    cmd = (s16 *)((u8 *)hdr + (hdr[0] * 8 + 4));

    for (i = 0; i < n; i++) {
        op = *cmd;
        switch (op) {
        default:
            cmd += 2;
            break;
        case 1: {
            u16 col;
            u16 col2;
            // zz before tx: the two tie on priority and the lower pseudo gets $a3.
            s32 zz;
            u16 tx;
            TexQ *t;

            col = cmd[6];
            tx = cmd[1];
            a = &SP[cmd[2]];
            b = &SP[cmd[3]];
            cc = &SP[cmd[4]];
            d = &SP[cmd[5]];
            col2 = cmd[7];
            cmd += 8;

            if (a->f.flag & b->f.flag & cc->f.flag & d->f.flag) {
                break;
            }

            zz = (a->f.z + b->f.z) >> 5;
            if (zz >= zmin) {
                D_80140460_modelPrimWords += 10;
                if (D_80140460_modelPrimWords > 0x800) {
                    break;
                }

                t = D_801000F0_cellShapeTex[(tx >> 8) & 0xFF];

                if (a->f.sx >= b->f.sx) {
                    col = col2;
                    t++;
                }

                pr.ft4->xy0 = a->w[0];
                pr.ft4->xy1 = b->w[0];
                pr.ft4->xy2 = cc->w[0];
                pr.ft4->xy3 = d->w[0];
                *(u32 *)&pr.ft4->r0 = *(u32 *)D_80177E00_cellShadeColors[(s16)col];
                *(u32 *)&pr.ft4->uv0 = *(u32 *)&t->uv0;
                *(u32 *)&pr.ft4->uv1 = *(u32 *)&t->uv1;
                pr.ft4->uv2 = t->uv2;
                pr.ft4->uv3 = t->uv3;
                pr.ft4->code = GPU_CODE_POLY_FT4;
                pr.ft4->len = 9;
                // pr is bumped before the call, which is passed the old value
                // (a plain call-then-bump keeps the bump after the call).
                {
                    u8 *p = pr.b;
                    pr.ft4++;
                    AddPrim(D_80140498_cellOtBase - zz, p);
                }
            } else {
                s32 mab;
                s32 mcd;
                u32 rgb;

                D_80140460_modelPrimWords += 0x14;
                if (D_80140460_modelPrimWords > 0x800) {
                    break;
                }

                mab = ((a->w[0] + b->w[0]) >> 1) & 0x7FFF7FFF;
                mcd = ((cc->w[0] + d->w[0]) >> 1) & 0x7FFF7FFF;
                t = D_801000F0_cellShapeTex[(tx >> 8) & 0xFF];

                if (a->f.sx >= b->f.sx) {
                    col = col2;
                    t++;
                }

                pr.ft4->xy0 = a->w[0];
                pr.ft4->xy1 = mab;
                pr.ft4->xy2 = cc->w[0];
                pr.ft4->xy3 = mcd;
                rgb = *(u32 *)D_80177E00_cellShadeColors[(s16)col];
                *(u32 *)&pr.ft4->r0 = rgb;
                pr.ft4->clut = t->clut;
                pr.ft4->tpage = t->tpage;
                pr.ft4->uv0 = t->uv0;
                pr.ft4->uv1 = t->uv4;
                pr.ft4->uv2 = t->uv2;
                pr.ft4->uv3 = t->uv5;
                pr.ft4->code = GPU_CODE_POLY_FT4;
                pr.ft4->len = 9;
                AddPrim(D_80140498_cellOtBase - ((a->f.z + a->f.z + a->f.z + b->f.z) >> 6), pr.b);
                pr.ft4++;
                pr.ft4->xy0 = mab;
                pr.ft4->xy1 = b->w[0];
                pr.ft4->xy2 = mcd;
                pr.ft4->xy3 = d->w[0];
                *(u32 *)&pr.ft4->r0 = rgb;
                pr.ft4->clut = t->clut;
                pr.ft4->tpage = t->tpage;
                pr.ft4->uv0 = t->uv4;
                pr.ft4->uv1 = t->uv1;
                pr.ft4->uv2 = t->uv5;
                pr.ft4->uv3 = t->uv3;
                pr.ft4->code = GPU_CODE_POLY_FT4;
                pr.ft4->len = 9;
                AddPrim(D_80140498_cellOtBase - ((a->f.z + b->f.z + b->f.z + b->f.z) >> 6), pr.b);
                pr.ft4++;
            }
            break;
        }
        case 0x64: {
            s16 r;
            s32 az;
            s16 w;
            s16 uva;
            s16 uvb;
            s16 du;
            s16 step;
            s16 cost;
            s16 th;
            s16 k;
            s32 ang;
            u16 cx;
            u16 cy;
            u32 cxy;
            s16 px;
            s16 py;
            u32 *ot;

            r = cmd[2];
            a = &SP[cmd[1]];
            cmd += 4;
            az = a->f.z;
            if (az == 0) {
                break;
            }

            r = r * (D_8014039E_geomScreen << 1) / (D_8014039E_geomScreen + az);

            if (a->f.flag & SKI_CLIP_BEHIND) {
                break;
            }

            if ((u16)(a->f.sx + r) > (u16)(D_80140410_viewWidth + r * 2)) {
                break;
            }

            if ((u16)(a->f.sy + r) > (u16)(D_80140400_viewHeight + r * 2)) {
                break;
            }

            if (r < 0xC) {
                step = 0x80;
                cost = 0x40;
            } else if (r < 0x30) {
                step = 0x40;
                cost = 0x80;
            } else if (r < 0x60 || (D_801403F8_raceFlags & SKI_RACE_MATCH_RACE)) {
                step = 0x2B;
                cost = 0xC0;
            } else {
                step = 0x20;
                cost = 0x100;
            }

            D_80140460_modelPrimWords += cost;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            ApplyMatrixSV(&D_80142C08_viewMatrix, &D_8014028C_sphereLightDir, (SVECTOR *)sz);

            if (((SVECTOR *)sz)->vz >= 0) {
                w = 0x400 - ((SVECTOR *)sz)->vz;
                if (w >= 0x400) {
                    w = 0x3F0;
                }

                uva = -0x5000;
                ((SVECTOR *)sz)->vx = -((SVECTOR *)sz)->vx;
                ((SVECTOR *)sz)->vy = -((SVECTOR *)sz)->vy;
            } else {
                w = -0x400 - ((SVECTOR *)sz)->vz;
                if (w < -0x3DF) {
                    w = -0x3F0;
                }

                uva = -0x4FC1;
            }

            ang = -Ski_Atan2_8011DD7C(((SVECTOR *)sz)->vx, ((SVECTOR *)sz)->vy);
            du = 0x20;
            uvb = -0x5000;
            k = 0;
            th = (ang + 0x400) >> 2;
            ot = D_80140498_cellOtBase - (a->f.z >> 4);
            cx = a->f.sx + ((((SVECTOR *)sz)->vx * r) >> 10);
            cy = a->f.sy + ((((SVECTOR *)sz)->vy * r) >> 10);
            // cxy rebuilt from the sums rather than from cx / cy: cx and cy then
            // count fewer uses and lose the register-allocation race to cxy.
            cxy = (u16)(a->f.sx + ((((SVECTOR *)sz)->vx * r) >> 10)) | ((u16)(a->f.sy + ((((SVECTOR *)sz)->vy * r) >> 10)) << 16);
            px = a->f.sx + ((D_8013906C_sinTable[th & 0x3FF] * r) >> 10);
            py = a->f.sy + ((D_8013906C_sinTable[(th + 0x100) & 0x3FF] * r) >> 10);
            do {
                *(u32 *)&pr.ft3s->x0 = cxy;
                pr.ft3s->x1 = px;
                pr.ft3s->y1 = py;
                pr.ft3s->x2 = px = a->f.sx + ((D_8013906C_sinTable[(s16)(th + step) & 0x3FF] * r) >> 10);
                k += step;
                pr.ft3s->y2 = py = a->f.sy + ((D_8013906C_sinTable[((s16)(th + step) + 0x100) & 0x3FF] * r) >> 10);
                th += step;

                if (cx < D_80140410_viewWidth || (u16)pr.ft3s->x1 < D_80140410_viewWidth || (u16)px < D_80140410_viewWidth ||
                    cy < D_80140400_viewHeight || (u16)pr.ft3s->y1 < D_80140400_viewHeight || (u16)py < D_80140400_viewHeight) {
                    pr.ft3s->tpage = 0x95;
                    pr.ft3s->clut = 0x7898;
                    pr.ft3s->uv1 = uvb + du;
                    pr.ft3s->uv0 = uva;
                    uvb ^= 0x700;
                    uva ^= 0x700;
                    du = 0x20 - ((D_8013906C_sinTable[k & 0x3FF] * w) >> 15);
                    pr.ft3s->code = (GPU_CODE_POLY_FT3 | GPU_CODE_SHADE_TEX);
                    pr.ft3s->uv2 = uvb + du;
                    pr.ft3s->len = 7;
                    AddPrim(ot, pr.b);
                    pr.ft3s++;
                } else {
                    uvb ^= 0x700;
                    uva ^= 0x700;
                }
            } while (k < 0x400);
            break;
        }
        case 0x21: {
            u32 col;
            u32 col2;
            s32 opz;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            col = *(u32 *)&cmd[4];
            col2 = *(u32 *)&cmd[6];
            gte_nclip_b();
            cmd += 8;

            if (a->f.flag & b->f.flag & cc->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz < 0) {
                col = col2;
            }

            D_80140460_modelPrimWords += 5;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.f3->xy0 = a->w[0];
            pr.f3->xy1 = b->w[0];
            pr.f3->xy2 = cc->w[0];
            pr.f3->rgbc = col | 0x20000000;
            pr.f3->len = 4;
            AddPrim(D_80140498_cellOtBase - (AverageZ3(a->f.z, b->f.z, cc->f.z) >> 2), pr.b);
            pr.f3++;
            break;
        }
        case 0x25: {
            u16 tp;
            u16 cl;
            s32 opz;
            u16 *uv;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            tp = cmd[4];
            cl = cmd[5];
            gte_nclip_b();
            cmd += 12;

            if (a->f.flag & b->f.flag & cc->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz >= 0) {
                uv = (u16 *)cmd - 6;
            } else {
                uv = (u16 *)cmd - 3;
            }

            D_80140460_modelPrimWords += 8;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.ft3->xy0 = a->w[0];
            pr.ft3->xy1 = b->w[0];
            pr.ft3->xy2 = cc->w[0];
            pr.ft3->uv0 = uv[0];
            pr.ft3->uv1 = uv[1];
            pr.ft3->uv2 = uv[2];
            pr.ft3->code = (GPU_CODE_POLY_FT3 | GPU_CODE_SHADE_TEX);
            pr.ft3->tpage = tp;
            pr.ft3->clut = cl;
            pr.ft3->len = 7;
            AddPrim(D_80140498_cellOtBase - (AverageZ3(a->f.z, b->f.z, cc->f.z) >> 2), pr.b);
            pr.ft3++;
            break;
        }
        case 0x26: {
            u16 tp;
            u16 cl;
            s32 opz;
            u16 *uv;
            s32 g;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            tp = cmd[4];
            cl = cmd[5];
            gte_nclip_b();
            cmd += 14;

            if (a->f.flag & b->f.flag & cc->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz >= 0) {
                uv = (u16 *)cmd - 8;
                g = ((u8 *)cmd)[-4];
            } else {
                uv = (u16 *)cmd - 5;
                g = ((u8 *)cmd)[-3];
            }

            D_80140460_modelPrimWords += 8;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.ft3->xy0 = a->w[0];
            pr.ft3->xy1 = b->w[0];
            pr.ft3->xy2 = cc->w[0];
            pr.ft3->uv0 = uv[0];
            pr.ft3->uv1 = uv[1];
            pr.ft3->uv2 = uv[2];
            *(u16 *)&pr.ft3->r0 = g | (g << 8);
            *(u16 *)&pr.ft3->b0 = g | 0x2400;
            pr.ft3->tpage = tp;
            pr.ft3->clut = cl;
            pr.ft3->len = 7;
            AddPrim(D_80140498_cellOtBase - (AverageZ3(a->f.z, b->f.z, cc->f.z) >> 2), pr.b);
            pr.ft3++;
            break;
        }
        case 0x29: {
            u32 col;
            s32 opz;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            d = &SP[cmd[4]];
            gte_nclip_b();
            cmd += 10;

            if (a->f.flag & b->f.flag & cc->f.flag & d->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz >= 0) {
                col = (u16)cmd[-5] | (cmd[-4] << 16);
            } else {
                col = (u16)cmd[-3] | (cmd[-2] << 16);
            }

            D_80140460_modelPrimWords += 6;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.f4->xy0 = a->w[0];
            pr.f4->xy1 = b->w[0];
            pr.f4->xy2 = cc->w[0];
            pr.f4->xy3 = d->w[0];
            pr.f4->rgbc = col | 0x28000000;
            pr.f4->len = 5;
            AddPrim(D_80140498_cellOtBase - ((a->f.z + b->f.z + cc->f.z + d->f.z) >> 6), pr.b);
            pr.f4++;
            break;
        }
        case 0x2D: {
            u16 tp;
            u16 cl;
            s32 opz;
            u16 *uv;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            d = &SP[cmd[4]];
            gte_nclip_b();
            tp = cmd[5];
            cl = cmd[6];
            cmd += 16;

            if (a->f.flag & b->f.flag & cc->f.flag & d->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz >= 0) {
                uv = (u16 *)cmd - 9;
            } else {
                uv = (u16 *)cmd - 5;
            }

            D_80140460_modelPrimWords += 10;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.ft4->xy0 = a->w[0];
            pr.ft4->xy1 = b->w[0];
            pr.ft4->xy2 = cc->w[0];
            pr.ft4->xy3 = d->w[0];
            pr.ft4->uv0 = uv[0];
            pr.ft4->uv1 = uv[1];
            pr.ft4->uv2 = uv[2];
            pr.ft4->uv3 = uv[3];
            pr.ft4->tpage = tp;
            pr.ft4->clut = cl;
            pr.ft4->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
            pr.ft4->len = 9;
            AddPrim(D_80140498_cellOtBase - ((a->f.z + d->f.z) >> 5), pr.b);
            pr.ft4++;
            break;
        }
        case 0x2E: {
            u16 tp;
            u16 cl;
            s32 opz;
            u16 *uv;
            s32 g;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            d = &SP[cmd[4]];
            gte_nclip_b();
            tp = cmd[5];
            cl = cmd[6];
            cmd += 16;

            if (a->f.flag & b->f.flag & cc->f.flag & d->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz >= 0) {
                uv = (u16 *)cmd - 9;
                g = ((u8 *)cmd)[-2];
            } else {
                uv = (u16 *)cmd - 5;
                g = ((u8 *)cmd)[-1];
            }

            D_80140460_modelPrimWords += 10;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.ft4->xy0 = a->w[0];
            pr.ft4->xy1 = b->w[0];
            pr.ft4->xy2 = cc->w[0];
            pr.ft4->xy3 = d->w[0];
            pr.ft4->uv0 = uv[0];
            pr.ft4->uv1 = uv[1];
            pr.ft4->uv2 = uv[2];
            pr.ft4->uv3 = uv[3];
            *(u16 *)&pr.ft4->r0 = g | (g << 8);
            pr.ft4->tpage = tp;
            pr.ft4->clut = cl;
            *(u16 *)&pr.ft4->b0 = g | 0x2C00;
            pr.ft4->len = 9;
            AddPrim(D_80140498_cellOtBase - ((a->f.z + b->f.z + cc->f.z + d->f.z) >> 6), pr.b);
            pr.ft4++;
            break;
        }
        case (s16)0x8021: {
            u32 col;
            s32 opz;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            col = *(u32 *)&cmd[4];
            cmd += 6;
            gte_nclip_b();

            if (a->f.flag & b->f.flag & cc->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz < 0) {
                break;
            }

            D_80140460_modelPrimWords += 5;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.f3->xy0 = a->w[0];
            pr.f3->xy1 = b->w[0];
            pr.f3->xy2 = cc->w[0];
            pr.f3->rgbc = col | 0x20000000;
            pr.f3->len = 4;
            AddPrim(D_80140498_cellOtBase - (AverageZ3(a->f.z, b->f.z, cc->f.z) >> 2), pr.b);
            pr.f3++;
            break;
        }
        case (s16)0x8029: {
            u32 col;
            s32 opz;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            d = &SP[cmd[4]];
            gte_nclip_b();
            col = (u16)cmd[5] | (cmd[6] << 16);
            cmd += 8;

            if (a->f.flag & b->f.flag & cc->f.flag & d->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz < 0) {
                break;
            }

            D_80140460_modelPrimWords += 6;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.f4->xy0 = a->w[0];
            pr.f4->xy1 = b->w[0];
            pr.f4->xy2 = cc->w[0];
            pr.f4->xy3 = d->w[0];
            pr.f4->rgbc = col | 0x28000000;
            pr.f4->len = 5;
            AddPrim(D_80140498_cellOtBase - ((a->f.z + b->f.z + cc->f.z + d->f.z) >> 6), pr.b);
            pr.f4++;
            break;
        }
        case (s16)0x8025: {
            u16 tp;
            u16 cl;
            s32 opz;
            u16 *uv;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            tp = cmd[4];
            cl = cmd[5];
            gte_nclip_b();
            uv = (u16 *)cmd + 6;
            cmd += 10;

            if (a->f.flag & b->f.flag & cc->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz < 0) {
                break;
            }

            D_80140460_modelPrimWords += 8;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.ft3->xy0 = a->w[0];
            pr.ft3->xy1 = b->w[0];
            pr.ft3->xy2 = cc->w[0];
            pr.ft3->uv0 = uv[0];
            pr.ft3->uv1 = uv[1];
            pr.ft3->uv2 = uv[2];
            pr.ft3->code = (GPU_CODE_POLY_FT3 | GPU_CODE_SHADE_TEX);
            pr.ft3->tpage = tp;
            pr.ft3->clut = cl;
            pr.ft3->len = 7;
            AddPrim(D_80140498_cellOtBase - (AverageZ3(a->f.z, b->f.z, cc->f.z) >> 2), pr.b);
            pr.ft3++;
            break;
        }
        case (s16)0x8026: {
            u16 tp;
            u16 cl;
            s32 opz;
            u16 *uv;
            s32 g;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            tp = cmd[4];
            cl = cmd[5];
            gte_nclip_b();
            g = *(u8 *)&cmd[9];
            uv = (u16 *)cmd + 6;
            cmd += 10;

            if (a->f.flag & b->f.flag & cc->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz < 0) {
                break;
            }

            D_80140460_modelPrimWords += 8;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.ft3->xy0 = a->w[0];
            pr.ft3->xy1 = b->w[0];
            pr.ft3->xy2 = cc->w[0];
            pr.ft3->uv0 = uv[0];
            pr.ft3->uv1 = uv[1];
            pr.ft3->uv2 = uv[2];
            *(u16 *)&pr.ft3->r0 = g | (g << 8);
            *(u16 *)&pr.ft3->b0 = g | 0x2400;
            pr.ft3->tpage = tp;
            pr.ft3->clut = cl;
            pr.ft3->len = 7;
            AddPrim(D_80140498_cellOtBase - (AverageZ3(a->f.z, b->f.z, cc->f.z) >> 2), pr.b);
            pr.ft3++;
            break;
        }
        case (s16)0x802D: {
            s16 tp;
            u16 cl;
            s32 opz;
            u16 *uv;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            d = &SP[cmd[4]];
            gte_nclip_b();
            tp = cmd[5];
            cl = cmd[6];
            uv = (u16 *)cmd + 7;
            cmd += 12;

            if (a->f.flag & b->f.flag & cc->f.flag & d->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz < 0) {
                break;
            }

            D_80140460_modelPrimWords += 10;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.ft4->xy0 = a->w[0];
            pr.ft4->xy1 = b->w[0];
            pr.ft4->xy2 = cc->w[0];
            pr.ft4->xy3 = d->w[0];

            if (tp != 0) {
                pr.ft4->tpage = tp;
                pr.ft4->uv0 = uv[0];
                pr.ft4->uv1 = uv[1];
                pr.ft4->uv2 = uv[2];
                pr.ft4->uv3 = uv[3];
                pr.ft4->clut = cl;
                pr.ft4->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
            } else {
                u32 rgb;

                if (D_801403D0_bufIdx == 0) {
                    rgb = 0x2C505858;
                    pr.ft4->tpage = 0x101;
                } else {
                    rgb = 0x2C706060;
                    pr.ft4->tpage = 0x111;
                }

                pr.ft4->uv0 = 0x6C18;
                pr.ft4->uv1 = 0x6CA8;
                // (s16) stores: the target builds these constants sign-extended (addiu); as u16 0xD418/0xD4A8 they become ori; needed for the byte match
                *(s16 *)&pr.ft4->uv2 = -0x2BE8;
                *(s16 *)&pr.ft4->uv3 = -0x2B58;
                *(u32 *)&pr.ft4->r0 = rgb;
            }

            pr.ft4->len = 9;
            AddPrim(D_80140498_cellOtBase - ((a->f.z + b->f.z + cc->f.z + d->f.z) >> 6), pr.b);
            pr.ft4++;
            break;
        }
        case (s16)0x802E: {
            u16 tp;
            u16 cl;
            s32 opz;
            u16 *uv;
            s32 g;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            cc = &SP[cmd[3]];
            gte_ldsxy3_nr(a->w[0], b->w[0], cc->w[0]);
            d = &SP[cmd[4]];
            gte_nclip_b();
            tp = cmd[5];
            cl = cmd[6];
            g = *(u8 *)&cmd[11];
            uv = (u16 *)cmd + 7;
            cmd += 12;

            if (a->f.flag & b->f.flag & cc->f.flag & d->f.flag) {
                break;
            }

            gte_stopz_io(opz);

            if (opz < 0) {
                break;
            }

            D_80140460_modelPrimWords += 10;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.ft4->xy0 = a->w[0];
            pr.ft4->xy1 = b->w[0];
            pr.ft4->xy2 = cc->w[0];
            pr.ft4->xy3 = d->w[0];
            pr.ft4->uv0 = uv[0];
            pr.ft4->uv1 = uv[1];
            pr.ft4->uv2 = uv[2];
            pr.ft4->uv3 = uv[3];
            *(u16 *)&pr.ft4->r0 = g | (g << 8);
            pr.ft4->tpage = tp;
            pr.ft4->clut = cl;
            *(u16 *)&pr.ft4->b0 = g | 0x2C00;
            pr.ft4->len = 9;
            AddPrim(D_80140498_cellOtBase - ((a->f.z + b->f.z + cc->f.z + d->f.z) >> 6), pr.b);
            pr.ft4++;
            break;
        }
        case 0x40: {
            u32 col;

            a = &SP[cmd[1]];
            b = &SP[cmd[2]];
            col = (u16)cmd[3] | (cmd[4] << 16);
            cmd += 6;

            if (a->f.flag & b->f.flag) {
                break;
            }

            D_80140460_modelPrimWords += 4;
            if (D_80140460_modelPrimWords > 0x800) {
                break;
            }

            pr.lf2->xy0 = a->w[0];
            pr.lf2->xy1 = b->w[0];
            pr.lf2->rgbc = col | 0x40000000;
            pr.lf2->len = 3;
            AddPrim(D_80140498_cellOtBase - ((a->f.z + b->f.z) >> 5), pr.b);
            pr.lf2++;
            break;
        }
        }
    }

    D_80140464_modelPrimCursor = pr.b;
}
