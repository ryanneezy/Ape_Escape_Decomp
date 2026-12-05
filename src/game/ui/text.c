// text.c: the font text pen (drawing one glyph as sprites, the 0x0A / 0x0B escape glyphs, string widths),
// 0x8008DAB0-0x8008DFB4, Text_DrawGlyph .. Text_WidthUntil in address order. One of the developers' original
// files, recovered from the link layout: nop padding closes the text on both sides (2 words after
// DebugMinigameMenu_Update, 3 before MessageWindow_Reset at 0x8008DFC0); its data (the glyph widths
// D_800B3700_textWidths .. D_800B3880_esc0BGlyphOther) starts on a 16-byte boundary after 16 bytes of
// padding, and its bss (the pen D_800DF8D0_textPos) is its own. The file name is
// ours, from the Text_ prefix; no string names it. One setting builds the whole file: GCC 2.8.1 -O2 -G0
// -mhard-float (the loop-invariant hoisting pin) with GNU as (tools/data/compiler_assignments.json).
#include "ctx.h"
#include "game.h"
#include "libgpu.h"
#include "hud.h"

// An ordering-table entry (or a primitive's tag word): the next pointer's low 24 bits and a length;
// read and written as libgpu.h's P_TAG.

// One glyph as drawn: a draw-mode word and a SPRT (code 0x65 / 0x67) in one packet.
typedef struct GlyphSprt {
    u32 addr : 24;
    u32 len : 8;
    u32 mode;
    u32 code;
    u32 xy;
    u32 uvclut;
    u32 wh;
} GlyphSprt;

// The text pen D_800DF8D0_textPos.
typedef struct {
    s16 x;                              // pen x
    s16 y;                              // pen y
    s16 lineStartX;                     // x a new line returns to
} TextPen;

// An escape glyph's sprite (D_800B37F8_esc0AGlyphs and the 0x0B glyphs).
typedef struct {
    u16 clut;
    u16 uv;
    u16 w;
    u16 h;
} Glyph;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
TextPen D_800DF8D0_textPos;
Glyph D_800B37F8_esc0AGlyphs[] = {
    { 0, 0x806, 0xC05, 0x404 }, { 0x7C1D, 0x8000, 19, 18 }, { 0x7C1D, 0x8012, 19, 18 }, { 0x7C1D, 0x8024, 19, 18 },
    { 0x7C1D, 0x8036, 19, 18 }, { 0x7C5D, 0xB000, 21, 16 }, { 0x7C5D, 0xB018, 21, 16 }, { 0x7C5D, 0xB030, 21, 16 },
    { 0x7C5D, 0xB048, 21, 16 }, { 0x7C5D, 0x9800, 19, 17 }, { 0x7C5D, 0x9818, 21, 17 }, { 0x7C1D, 0x9830, 20, 23 },
    { 0x7C1D, 0x9848, 20, 23 },
};
// Ends here: the 0x18 bytes after it hold three more glyphs (0x7D5D, 0xC020 / 0xC040 / 0xC060, 28, 17); no name, pointer or relocation in any image reaches them.
Glyph D_800B3860_esc0BGlyph1to10 = { 0x7D5D, 0xC000, 28, 17 };
// Ends here: the 0x18 bytes after it hold three more glyphs (0x7D5D, 0xD820 / 0xD840 / 0xD860, 28, 17); no name, pointer or relocation in any image reaches them.
Glyph D_800B3880_esc0BGlyphOther = { 0x7D5D, 0xD800, 28, 17 };
u8 D_800B3700_textWidths[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 12, 10, 12, 11, 10, 10, 11, 10, 4, 9, 11, 10, 13, 10, 12, 10,
    12, 11, 10, 11, 11, 12, 14, 14, 11, 11, 0, 0, 0, 0, 0, 0, 9, 9, 10, 9, 10, 8, 9, 8, 4, 8, 9, 4, 12, 8, 10, 9,
    9, 8, 9, 8, 8, 10, 12, 10, 10, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 6, 9, 15, 15, 9, 12, 10,
    5, 12, 11, 11, 10, 10, 11, 0, 10, 5, 10, 10, 10, 9, 12, 10, 5, 10, 8, 9, 8, 0, 0, 0, 8, 9, 10, 10, 5, 10, 15,
    10, 6, 10, 8, 9, 10, 9, 6, 0, 12, 12, 12, 12, 12, 13, 9, 10, 4, 10, 8, 9, 11, 9, 0, 0, 8, 8, 6, 6, 7, 7, 9, 10,
    0, 10, 8, 9, 11, 10, 0, 0, 7, 5, 4, 5, 4, 4, 9, 0, 0, 8, 0, 7, 0, 10, 0, 0, 7, 5, 14, 15, 12, 13, 9, 0, 0, 0,
    0, 14, 0, 5, 0, 0, 5, 8, 12, 14, 13, 11, 9, 0, 0, 0, 0, 14, 0, 10, 0, 0, 14, 15, 14, 14, 15, 15, 14, 0, 0, 0,
    0, 0, 0, 6, 0, 0, 10, 10, 11, 11, 11, 15, 7, 0, 0, 0, 0, 0, 0, 0,
};

// Draws one glyph at the text pen D_800DF8D0_textPos and advances the pen. Plain chars: the font glyph twice as SPRT
// code 0x67, at x and x+1, advancing by D_800B3700_textWidths + 1 (no +1 for 0xCC / 0xCE); other bytes below 0x10 draw
// nothing. 0x100 / 0x200 codes: one SPRT code 0x65 from the glyph tables D_800B37F8_esc0AGlyphs / D_800B3860_esc0BGlyph1to10-D_800B3880_esc0BGlyphOther. 0x0D returns
// the pen to lineStartX and moves down 0x12. Text_Print_8008DEA8, the message window, the cutscene overlay (bns.000000)
// and Galaxy Monkey (bns.0C4800) call it once per glyph.
// Every caller passes a third argument (0, or 1 from the message window); the body never reads it.
void Text_DrawGlyph_8008DAB0(u16 ch, s32 pal, s32 unused) {
    GlyphSprt *p;
    P_TAG *ot;
    Glyph *e;
    s16 x;
    u16 y;
    s16 yy;
    s32 c;
    s32 i;
    s32 n;

    if (ch == 0xD) {
        D_800DF8D0_textPos.x = D_800DF8D0_textPos.lineStartX;
        D_800DF8D0_textPos.y += 0x12;
        return;
    }

    if (!(ch & 0xFF00)) {
        // the four empty loops raise ch's loop-depth-weighted ref count so it
        // gets its register first; needed for the byte match (fewer = different regs)
        do { do { do { do { if ((u8)ch < 0x10) return; } while (0); } while (0); } while (0); } while (0);
    }

    x = D_800DF8D0_textPos.x;
    p = (GlyphSprt *)D_800EC410_game.prim;
    y = D_800DF8D0_textPos.y;
    ot = (P_TAG *)&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;
    // empty do/while(0): a scheduling barrier; without it the code changes, needed for the byte match
    do { } while (0);

    if (ch & 0x100) {
        c = ch & 0xFF;
        e = &D_800B37F8_esc0AGlyphs[c];
        yy = y;

        if (c == 0xB) {
            yy = y - 5;

            if (D_800EC410_game.frame & 8) {
                e++;
            }
        }

        { u32 lm, hm, hh; s32 ty;
        ty = yy;
        p->len = 5;
        p->mode = _get_mode(0, 1, getTPage(0, 0, 448, 256));
        // ((u16)yy >> 16) is always 0. cse cannot see that, so it cannot fold
        // n | 0xFFFF into one 0xFFFFFF constant; combine can, and leaves
        // n = 0xFF0000 here as its own lui, with the ori below as a separate insn
        n = 0xFF0000 | ((u16)yy >> 16);
        p->code = 0x65000000;
        lm = n | 0xFFFF;
        hm = 0xFF000000;
        hh = (u32)(e->h - 0x10) >> 1;
        p->xy = ((ty - hh) << 16) | (u16)x;
        // empty loop = scheduling barrier: splits this block so the stores
        // above and below are scheduled separately; needed for the byte match
        do { } while (0);
        p->wh = *(u32 *)&e->w;
        p->uvclut = e->uv | (e->clut << 16);
        p->addr = (p->addr & hm) | (*(u32 *)ot & lm);
        *(u32 *)ot = (*(u32 *)ot & hm) | (PTOI(u32, p)& lm);
        p++;
        // n >> 24 is 0. This keeps n live past the ori (so combine can't merge
        // the lui into it) and gives n a second set, so sched1 doesn't hoist the lui
        n = n >> 24;
        x = x + (e->w + 2 + n); }
    } else if (ch & 0x200) {
        if ((ch & 0xFF) - 1 < 10U) {
            e = &D_800B3860_esc0BGlyph1to10;
        } else {
            e = &D_800B3880_esc0BGlyphOther;
        }

        p->len = 5;
        p->mode = _get_mode(0, 1, getTPage(0, 0, 448, 256));
        p->code = 0x65000000;
        p->xy = ((y << 16) + 0xFFFF0000) | ((x - 4) & 0xFFFF);
        p->wh = *(u32 *)&e->w;
        p->uvclut = e->uv | (e->clut << 16);
        p->addr = ot->addr;
        ot->addr = PTOI(u32, p);
        p++;
        x = x + (e->w + 1);
    } else {
        for (i = 0; i < 2; i++) {
            p->len = 5;
            p->mode = _get_mode(0, 1, getTPage(0, 2, 448, 256));
            p->code = 0x67000000;
            p->xy = (y << 16) | ((x + i) & 0xFFFF);
            p->wh = D_800B3700_textWidths[ch] | 0x100000;
            p->uvclut = ((ch << 8) & 0x7000) | ((ch % 16) << 4) | ((((pal + (ch >> 7)) << 6) | 0x1C) << 16);
            p->addr = ot->addr;
            ot->addr = PTOI(u32, p);
            p++;
        }

        x += D_800B3700_textWidths[ch];

        if (ch != 0xCC && ch != 0xCE) {
            x++;
        }
    }

    D_800DF8D0_textPos.x = x;
    D_800EC410_game.prim = p;
}

u8 *Text_NextGlyph_8008DE48(u8 *s, u16 *out) {
    u16 ch;
    u16 glyph;

    glyph = *s;
    s++;
    ch = glyph;
    if (ch == 0xA) {
        glyph = *s | 0x100;
        s++;
    } else if (ch == 0xB) {
        glyph = *s | 0x200;
        s++;
    }

    *out = glyph;
    return s;
}

// Sets the pen position (and the line start) that Text_DrawGlyph_8008DAB0 draws at; callers include Text_Print users, the message window and the pause screens.
void Text_SetPos_8008DE90(s16 x, s16 y) {
    D_800DF8D0_textPos.x = x;
    D_800DF8D0_textPos.lineStartX = x;
    D_800DF8D0_textPos.y = y;
}

// Prints a glyph string (letters = ASCII - 0x31) at the pen position.
void Text_Print_8008DEA8(void *s) {
    u16 glyph;

    while (1) {
        s = Text_NextGlyph_8008DE48(s, &glyph);

        if (glyph == 0) {
            break;
        }

        Text_DrawGlyph_8008DAB0(glyph, 0x1F0, 0);
    }
}

s32 Text_Width_8008DEFC(u8 *str) {
    s32 total;

    total = 0;

    while (*str != 0) {
        if (*str == 0xD) {
            break;
        }

        total += D_800B3700_textWidths[*str];
        str++;
    }

    return total;
}

s32 Text_WidthUntil_8008DF48(void *s, u16 stop) {
    u16 glyph;
    void *p;
    s32 total;

    p = s;
    total = 0;

    for (;;) {
        p = Text_NextGlyph_8008DE48(p, &glyph);

        if (glyph == stop) {
            break;
        }

        total += D_800B3700_textWidths[glyph];
    }

    return total;
}
