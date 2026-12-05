// debug_text.c: the debug print (the debug font's pen and colour, a character, printf, a quad, a forced
// printf, messages and digits drawn as sprites, the on-screen log) and the debug MINI GAME menu (game mode 6)
// that uses it, 0x8008C470-0x8008DAA8, DebugText_Reset .. DebugMinigameMenu_Update in address order. One of
// the developers' original files, recovered from the link layout: nop padding closes the text on both sides
// (3 words after Mem_SmallocFail, 2 before Text_DrawGlyph at 0x8008DAB0); its data (the glyph table
// D_800B3450_debugGlyphs .. the menu rows) ends in 16 bytes of padding before text.c's 16-aligned
// D_800B3700_textWidths, and its bss (D_800DF860_debugLog ..) is its own; its rodata starts with an
// unreferenced block on a 16-byte boundary after 12 bytes of padding (0x800A6450).
// Less certain: the only referenced rodata (D_800A6544_minigameMenuClearRect .., used only
// by the menu) is a weak hint that the MINI GAME menu (DebugMinigameMenu_Main, Update) was a file of its own,
// but no padding or data proves a boundary there. The file name is ours, from the DebugText_ prefix; no
// string names it. One setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float (the loop-invariant
// hoisting pin) with MASPSX (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Game_ResetActors_80010B50
#include "ctx.h"
#include "game.h"
#include "pad.h"
#include "libgpu.h"
#include "debug.h"
#include "cd.h"
#include "sound.h"
#include "libetc.h"

// Declared as taking 2 arguments, argument 1 as u16 (the definition takes 1, s32): the shipped code in this file
// needs it.
s32 Game_ResetActors_80010B50(u16, u16);

// The debug print state D_800DF898_debugText.
typedef struct {
    s32 x;                              // print origin x
    s32 y;                              // print origin y
    s32 offsetX;                        // pixels printed on the current line
    s32 line;                           // line number; glyph y = y + line*8
    s32 savedX;                         // x, y, offsetX, line saved by DebugText_SavePos
    s32 savedY;
    s32 savedOffsetX;
    s32 savedLine;
    u8 r;                               // glyph colour r
    u8 g;                               // glyph colour g
    u8 b;                               // glyph colour b
} DebugTextState;

// A primitive's colour and code word.
typedef struct CVec {
    u8 r;
    u8 g;
    u8 b;
    u8 cd;
} __attribute__((aligned(4))) CVec;

// An ordering-table entry (or a primitive's tag word): the next pointer's low 24 bits and a length;
// read and written as libgpu.h's P_TAG.

// A POLY_FT4 primitive.
typedef struct PolyFT4 {
    u32 addr : 24;
    u32 len : 8;
    CVec c;
    u16 x0;
    u16 y0;
    u8 u0;
    u8 v0;
    u16 clut;
    u16 x1;
    u16 y1;
    u8 u1;
    u8 v1;
    u16 tpage;
    u16 x2;
    u16 y2;
    u8 u2;
    u8 v2;
    u16 pad0;
    u16 x3;
    u16 y3;
    u8 u3;
    u8 v3;
    u16 pad1;
} PolyFT4;

// A SPRT primitive.
typedef struct Sprt {
    u32 addr : 24;
    u32 len : 8;
    CVec c;
    u16 x0;
    u16 y0;
    u8 u0;
    u8 v0;
    u16 clut;
    u16 w;
    u16 h;
} Sprt;

// D_800DF898_debugText as DebugText_PutChar_8008C514 reads it: the origin as halfwords and the glyph colour.
typedef struct DebugTextPen {
    u16 x;                              // print origin x
    u16 unk2;
    u16 y;                              // print origin y
    u16 unk6;
    s32 offsetX;                        // pixels printed on the current line
    s32 line;                           // line number; glyph y = y + line*8
    s32 pad10[4];
    CVec rgb;                           // glyph colour (0x80 grey after DebugText_Reset)
} DebugTextPen;

// A debug-font glyph: its u and width (D_800B3450_debugGlyphs).
typedef struct Glyph {
    u8 u;
    u8 w;
} Glyph;

// The variable argument list of DebugText_Printf_8008C7D0 (arguments on the stack, 4 bytes each).
typedef char *va_list;

#define va_start(ap, last) (ap = (char *)&(last) + 4)
#define va_arg(ap, T) (((T *)(ap += 4))[-1])
#define va_end(ap)

// The draw-mode primitive is libgpu.h's DR_TPAGE.

// D_800DF898_debugText as the quad, message and digit drawers read it: the origin and line offset as halfwords.
typedef struct DebugTextQuadPen {
    u16 x;                              // print origin x
    u16 unk2;
    u16 y;                              // print origin y
    u16 unk6;
    u16 offsetX;                        // pixels printed on the current line
    u16 unkA;
    s32 line;                           // line number; glyph y = y + line*8
} DebugTextQuadPen;

// A texture position.
typedef struct {
    u8 u;
    u8 v;
} UV;

// The minigame-menu cursor bar is libgpu.h's POLY_G4.

s32 DebugMinigameMenu_Update_8008D5EC(void);
extern void func_80136074(s32);
extern void GalaxyMonkey_Main_80137694(void);

// ---- Debug print ---------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
DebugTextState D_800DF898_debugText;
s32 D_800DF8BC_debugTextColour;
s32 D_800DF8C0_debugTextTpage;
Glyph D_800B3450_debugGlyphs[] = {
    { 0, 8 }, { 7, 5 }, { 11, 8 }, { 18, 14 }, { 31, 11 }, { 42, 14 }, { 55, 12 }, { 65, 7 }, { 72, 7 }, { 78, 6 },
    { 84, 10 }, { 93, 10 }, { 102, 8 }, { 110, 8 }, { 119, 7 }, { 125, 9 }, { 134, 10 }, { 144, 8 }, { 154, 8 },
    { 163, 9 }, { 172, 10 }, { 182, 9 }, { 191, 10 }, { 201, 9 }, { 210, 10 }, { 220, 9 }, { 229, 7 }, { 237, 5 },
    { 1, 7 }, { 10, 9 }, { 20, 8 }, { 29, 9 }, { 38, 14 }, { 52, 11 }, { 64, 9 }, { 73, 10 }, { 83, 11 },
    { 94, 10 }, { 104, 9 }, { 113, 11 }, { 124, 11 }, { 135, 9 }, { 144, 11 }, { 155, 9 }, { 164, 9 }, { 173, 13 },
    { 186, 12 }, { 199, 12 }, { 211, 8 }, { 219, 12 }, { 231, 9 }, { 240, 11 }, { 0, 12 }, { 12, 10 }, { 23, 10 },
    { 34, 14 }, { 48, 12 }, { 60, 10 }, { 70, 11 }, { 80, 7 }, { 87, 9 }, { 95, 7 }, { 102, 9 }, { 110, 12 },
    { 121, 6 }, { 130, 9 }, { 139, 9 }, { 148, 8 }, { 156, 9 }, { 165, 9 }, { 174, 8 }, { 182, 9 }, { 191, 8 },
    { 199, 5 }, { 204, 7 }, { 212, 8 }, { 219, 5 }, { 225, 12 }, { 237, 8 }, { 0, 8 }, { 8, 9 }, { 17, 9 },
    { 26, 7 }, { 33, 8 }, { 41, 8 }, { 49, 8 }, { 57, 8 }, { 65, 10 }, { 75, 9 }, { 84, 9 }, { 93, 8 }, { 101, 8 },
    { 108, 5 }, { 113, 8 }, { 120, 10 }, { 0 },
};
s16 D_800B357C_debugMessages[][12] = {
    { 0, 1, 2, 3, 4, 5, -1, 0, 0, 0, 0, 0 }, { 6, 4, 7, 8, 9, 11, -1, 0, 0, 0, 0, 0 },
    { 12, 13, 14, 15, 16, -1, 0, 0, 0, 0, 0, 0 }, { 17, 18, 19, 20, 11, -1, 0, 0, 0, 0, 0, 0 },
    { 21, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 23, 24, 25, 26, 20, -1, 0, 0, 0, 0, 0, 0 },
    { 27, 2, 28, 29, -1, 0, 0, 0, 0, 0, 0, 0 }, { 51, 52, 39, 40, 30, 31, 49, 32, -1, 0, 0, 0 },
    { 49, 46, 47, 48, 44, 45, 40, -1, 0, 0, 0, 0 }, { 41, 42, 43, 44, 45, 40, -1, 0, 0, 0, 0, 0 },
    { 33, 34, 49, 35, 38, 36, 37, 50, -1, 0, 0, 0 },
};
UV D_800B3510_debugMessageUVs[] = {
    { 0 }, { 24, 0 }, { 48, 0 }, { 72, 0 }, { 96, 0 }, { 120, 0 }, { 0, 24 }, { 24, 24 }, { 48, 24 }, { 72, 24 },
    { 96, 24 }, { 120, 24 }, { 0, 48 }, { 24, 48 }, { 48, 48 }, { 72, 48 }, { 96, 48 }, { 0, 72 }, { 24, 72 },
    { 48, 72 }, { 72, 72 }, { 96, 72 }, { 128, 72 }, { 0, 96 }, { 24, 96 }, { 48, 96 }, { 72, 96 }, { 96, 96 },
    { 120, 96 }, { 144, 96 }, { 0 }, { 16, 0 }, { 32, 0 }, { 48, 0 }, { 0, 16 }, { 16, 16 }, { 32, 16 },
    { 48, 16 }, { 0, 32 }, { 16, 32 }, { 32, 32 }, { 48, 32 }, { 0, 48 }, { 16, 48 }, { 32, 48 }, { 48, 48 },
    { 0, 64 }, { 16, 64 }, { 32, 64 }, { 48, 64 }, { 0, 80 }, { 16, 80 }, { 32, 80 }, { 0 },
};
s32 D_800DF860_debugLog[8];
s16 D_800DF880_debugLogValues[8];
u8 D_800DF890_debugLogAge[8];
u8 D_800B3684_debugLogCount = 0;
RECT D_800A6544_minigameMenuClearRect = { 0, 0, 384, 512 };
char *D_800B3694_debugSceneNames[] = {
    "DEMO   OP", "DEMO   INTER", "DEMO   TITLE", "DEMO   TAKEOFF", "DEMO   END1", "DEMO   END2", "DEMO   END3",
    "DEMO   JUNGLE", "DEMO   SFIN_D2", "DEMO   END_TEST", 0,
};
char *D_800B36C0_debugDemoNames[] = {
    "PLAY   DEMO1", "PLAY   DEMO2", "PLAY   DEMO3", "PLAY   DEMO4", "PLAY   DEMO5", 0,
};
s32 D_800B36D8_debugSceneIdx = 0;
s32 D_800B36DC_debugDemoIdx = 0;
s32 D_800B3690_debugMinigameCursor = 0;
u8 D_800A654C_strMiniGameTitle[] = "`4MINI GAME ";
u8 D_800A655C_strFmtS[] = "%s";
// the menu's five row texts; [3] and [4] are also named on their own (D_800B36EC_debugSceneRow,
// D_800B36F0_debugDemoRow): the selected cutscene scene name and attract demo name
char *D_800B36E0_debugMinigameRows[5] = { "SKI", "BOXING", "?????", 0, 0 };
extern char *D_800B36EC_debugSceneRow;
extern char *D_800B36F0_debugDemoRow;

void DebugText_Reset_8008C470(void) {
    D_800DF898_debugText.x = 0;
    D_800DF898_debugText.y = 0x10;
    D_800DF898_debugText.offsetX = 0;
    D_800DF898_debugText.line = 0;
    D_800DF898_debugText.r = 0x80;
    D_800DF898_debugText.g = 0x80;
    D_800DF898_debugText.b = 0x80;
}

void DebugText_SetPos_8008C4A0(s32 x, s32 y) {
    D_800DF898_debugText.x = x;
    D_800DF898_debugText.y = y;
    D_800DF898_debugText.offsetX = 0;
    D_800DF898_debugText.line = 0;
}

void DebugText_SavePos_8008C4BC(void) {
    DebugTextState *p;
    s32 a, b, c, d;

    p = &D_800DF898_debugText;
    a = p->x;
    b = p->y;
    c = p->offsetX;
    d = p->line;
    p->savedX = a;
    p->savedY = b;
    p->savedOffsetX = c;
    p->savedLine = d;
}

void DebugText_RestorePos_8008C4E8(void) {
    s32 a = D_800DF898_debugText.savedX;
    s32 b = D_800DF898_debugText.savedY;
    s32 c = D_800DF898_debugText.savedOffsetX;
    s32 d = D_800DF898_debugText.savedLine;
    D_800DF898_debugText.x = a;
    D_800DF898_debugText.y = b;
    D_800DF898_debugText.offsetX = c;
    D_800DF898_debugText.line = d;
}

void DebugText_PutChar_8008C514(s32 ch) {
    P_TAG *ot;
    Sprt *s;
    PolyFT4 *p;
    u16 x;
    u16 y;
    s16 w;
    s32 v;
    s32 h;
    s32 row;

    ot = (P_TAG *)&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;

    if (D_800DF8BC_debugTextColour < 4) {
        s = (Sprt *)D_800EC410_game.prim;

        if (ch != 0) {
            CVec cc; CVec *col;
            col = &((DebugTextPen *)&D_800DF898_debugText)->rgb;
            cc = *col;
            s->len = 4;
            s->c = cc;
            s->c.cd = 0x64;
            s->x0 = D_800DF898_debugText.x + D_800DF898_debugText.offsetX;
            s->y0 = D_800DF898_debugText.y + D_800DF898_debugText.line * 8;
            s->u0 = (ch % 32) * 8;
            s->v0 = (ch / 32) * 8;
            s->clut = ((D_800DF8BC_debugTextColour + 0x1F1) << 6) | 0x3F;
            s->w = 8;
            s->h = 8;
            s->addr = ot->addr;
            ot->addr = PTOI(u32, s);
            s++;
            D_800DF898_debugText.offsetX += 8;
        } else {
            D_800DF898_debugText.offsetX += 8;
        }

        D_800EC410_game.prim = s;
    } else {
        x = D_800DF898_debugText.x + D_800DF898_debugText.offsetX;
        p = (PolyFT4 *)D_800EC410_game.prim;
        y = D_800DF898_debugText.y + D_800DF898_debugText.line * 8;
        w = D_800B3450_debugGlyphs[ch].w;
        row = (ch >= 0x4F) + (ch >= 0x34);
        h = 16;

        if (ch >= 0x1C) {
            v = row * 16 + 0x50;
        } else {
            v = (row * 16) | 0x40;
        }

        { CVec *col = &((DebugTextPen *)&D_800DF898_debugText)->rgb;
        p->c = *col; }
        p->len = 9;
        p->c.cd = 0x2C;
        p->x0 = x;
        p->y0 = y;
        p->x1 = x + w;
        p->y1 = y;
        p->x2 = x;
        p->y2 = y + h;
        p->x3 = x + w;
        p->y3 = y + h;
        p->u0 = D_800B3450_debugGlyphs[ch].u;
        p->v0 = v;
        p->u1 = D_800B3450_debugGlyphs[ch].u + w;
        p->v1 = v;
        p->u2 = D_800B3450_debugGlyphs[ch].u;
        p->v2 = v + h;
        p->u3 = D_800B3450_debugGlyphs[ch].u + w;
        p->v3 = v + h;
        p->clut = 0x7D7F;
        p->tpage = D_800DF8C0_debugTextTpage;
        p->addr = ot->addr;
        ot->addr = PTOI(u32, p);
        D_800DF898_debugText.offsetX += D_800B3450_debugGlyphs[ch].w;
        p++;
        D_800EC410_game.prim = p;
    }
}

void DebugText_Printf_8008C7D0(s8 *fmt, ...) {
    s8 buf[32];
    va_list ap;
    P_TAG *ot;
    DR_TPAGE *p;
    s32 i;
    s32 c;
    s32 n;
    s32 v;
    s32 neg;
    s32 width;
    u32 u;
    u32 d;
    s8 *s;

    width = 0;
    ot = (P_TAG *)&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;

    if ((s16)D_800EC410_game.debugText == 0) {
        return;
    }

    va_start(ap, fmt);
    D_800DF8C0_debugTextTpage = 0x1F;
    D_800DF8BC_debugTextColour = 0;
    i = 1;
    for (c = fmt[0]; c != 0; c = fmt[i++]) {
        switch (c) {
        case '\n':
            D_800DF898_debugText.offsetX = 0;
            D_800DF898_debugText.line++;
            break;
        case '`':
            D_800DF8BC_debugTextColour = fmt[i++] - '0';
            break;
        case '%':
            c = fmt[i++];
            if ((u32)(c - '1') < 9) {
                width = c - '0';
                c = fmt[i++];
            }

            switch (c) {
            case 'd':
                n = 0;
                v = va_arg(ap, s32);
                neg = 0;

                if (v < 0) {
                    neg = 1;
                    v = -v;
                }

                do {
                    buf[n++] = v % 10 + 0x10;
                    v /= 10;
                } while (v != 0);

                if (neg) {
                    buf[n++] = 0xD;
                }

                if (width) {
                    D_800DF898_debugText.offsetX += (width - n) * 8;
                }

                for (n--; n >= 0; n--) {
                    DebugText_PutChar_8008C514(buf[n]);
                    width = 0;
                }
                break;
            case 'x':
                n = 0;
                u = va_arg(ap, u32);
                do {
                    d = u & 0xF;
                    buf[n++] = (d < 10) ? d + 0x10 : d + 0x17;
                    u >>= 4;
                } while (u != 0);

                for (n--; n >= 0; n--) {
                    DebugText_PutChar_8008C514(buf[n]);
                }
                break;
            case 's':
                s = va_arg(ap, s8 *);
                while (*s != 0) {
                    if (*s == '`') {
                        s++;
                        D_800DF8BC_debugTextColour = *s++ - '0';
                    }

                    DebugText_PutChar_8008C514(*s++ - 0x20);
                }
                break;
            case 'c':
                DebugText_PutChar_8008C514(va_arg(ap, s32) - 0x20);
                break;
            }
            break;
        default:
            DebugText_PutChar_8008C514(c - 0x20);
            break;
        }
    }

    p = (DR_TPAGE *)D_800EC410_game.prim;
    setlen(p, 1);
    p->code[0] = _get_mode(0, 1, D_800DF8C0_debugTextTpage);
    addPrim(ot, p);
    D_800EC410_game.prim = p + 1;
}

// Draws a (w, h) textured quad (uv 0,0x18-0x40,0x28) at the debug-print cursor. No callers.
void DebugText_DrawQuad_8008CBB4(s32 w, s32 h) {
    PolyFT4 *p;
    P_TAG *ot;

    p = (PolyFT4 *)D_800EC410_game.prim;
    ot = (P_TAG *)&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;
    *(u32 *)&p->c = 0x808080;
    p->len = 9;
    p->c.cd = 0x2C;
    p->x0 = D_800DF898_debugText.x + D_800DF898_debugText.offsetX;
    p->y0 = D_800DF898_debugText.y + D_800DF898_debugText.line * 8;
    p->x1 = p->x0 + w;
    p->y1 = p->y0;
    p->x2 = p->x0;
    p->y2 = p->y0 + h;
    p->x3 = p->x1;
    p->y3 = p->y2;
    p->u0 = 0;
    p->v0 = 0x18;
    p->u1 = 0x40;
    p->v1 = 0x18;
    p->u2 = 0;
    p->v2 = 0x28;
    p->u3 = 0x40;
    p->v3 = 0x28;
    p->clut = 0x7DBF;
    p->tpage = 0x1F;
    p->addr = ot->addr;
    ot->addr = PTOI(u32, p);
    D_800EC410_game.prim = p + 1;
}

void DebugText_PrintfForced_8008CCDC(u8 *fmt, ...)
{
    s32 saved;

    saved = (s16)D_800EC410_game.debugText;
    D_800EC410_game.debugText = 1;
    // the format and up to three arguments are passed on in the argument registers as they arrived
    ((void (*)())DebugText_Printf_8008C7D0)();
    DebugText_SetPos_8008C4A0(0, 0);
    D_800EC410_game.debugText = saved;
}

// Pass-through to DebugText_SetPos_8008C4A0; DebugMinigameMenu_Update, SoundTest_MainMenu and Title_DebugOptionMenu call it.
void DebugText_SetPosThunk_8008CD40(s32 x, s32 y) {
    DebugText_SetPos_8008C4A0(x, y);
}

// Draws message msg as a row of 24x24 / 16x16 glyph sprites from D_800B357C_debugMessages[msg] (-1 terminated) at the debug-print position. No callers.
void DebugText_DrawMessage_8008CD60(s16 msg) {
    Sprt *p;
    P_TAG *ot;
    s32 x;
    s16 j;
    s16 ch;
    s32 w;
    s32 h;
    DR_TPAGE *m;

    x = 0;
    p = (Sprt *)D_800EC410_game.prim;
    ot = (P_TAG *)&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;

    for (j = 0; D_800B357C_debugMessages[msg][j] >= 0; j++) {
        ch = D_800B357C_debugMessages[msg][j];
        *(u32 *)&p->c = 0x808080;
        p->len = 4;
        p->c.cd = 0x64;

        if (ch < 0x1E) {
            if (ch == 0x15) {
                w = 0x20;
                h = 0x10;
            } else {
                h = 0x18;
                w = h;
            }

            p->clut = 0x3C9C;
        } else {
            h = 0x10;
            w = h;
            p->clut = 0x1874;
        }

        p->u0 = D_800B3510_debugMessageUVs[ch].u;
        p->v0 = D_800B3510_debugMessageUVs[ch].v;

        if (ch == 0x15) {
            p->w = w;
            p->h = h;
            p->x0 = D_800DF898_debugText.x + x;
            p->y0 = D_800DF898_debugText.y + 8;
        } else {
            p->w = w;
            p->h = h;
            p->x0 = D_800DF898_debugText.x + x;
            p->y0 = D_800DF898_debugText.y;
        }

        p->addr = ot->addr;
        ot->addr = PTOI(u32, p);
        p++;

        if (ch != 0x31) {
            x += w;
        }
    }

    m = (DR_TPAGE *)p;

    if (msg < 7) {
        setDrawTPage(m, 0, 1, getTPage(1, 0, 512, 256));
    } else {
        setDrawTPage(m, 0, 1, getTPage(0, 0, 832, 0));
    }

    addPrim(ot, m);
    m++;
    D_800EC410_game.prim = m;
}

// Draws one 24x24 icon n (5 per row, clut 0x3FDC) at the debug-print position. No callers.
void DebugText_DrawDigit_8008CFE4(s16 n) {
    Sprt *p;
    P_TAG *ot;

    p = (Sprt *)D_800EC410_game.prim;
    ot = (P_TAG *)&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;
    *(u32 *)&p->c = 0x808080;
    p->len = 4;
    p->c.cd = 0x64;
    p->clut = 0x3FDC;
    p->w = 0x18;
    p->h = 0x18;
    p->u0 = (n % 5) * 24;
    p->v0 = (n / 5) * 24 - 0x80;
    p->x0 = D_800DF898_debugText.x;
    p->y0 = D_800DF898_debugText.y;
    p->addr = ot->addr;
    ot->addr = PTOI(u32, p);
    p++;
    setDrawTPage(p, 0, 1, getTPage(1, 0, 832, 0));
    addPrim(ot, p);
    p = (Sprt *)((DR_TPAGE *)p + 1);
    D_800EC410_game.prim = p;
}

void DebugText_Log_8008D144(s32 text, s32 value) {
    s32 i;

    if (value == -1) {
        for (i = 7; i >= 0; i--) {
            D_800DF860_debugLog[i] = 0;
        }

        D_800B3684_debugLogCount = 0;
        return;
    }

    if (text == 0) {
        for (i = 0; i < D_800B3684_debugLogCount; i++) {
            if (D_800DF860_debugLog[i] != 0) {
                D_800DF890_debugLogAge[i] += (D_800DF890_debugLogAge[i] != 0) ? (D_800DF890_debugLogAge[i] < 0xFF) : 0;
                if (D_800DF890_debugLogAge[i] < 0x50) {
                    DebugText_Printf_8008C7D0((s8 *)D_800DF860_debugLog[i], D_800DF880_debugLogValues[i]);
                }
            }
        }
    } else {
        D_800DF860_debugLog[D_800B3684_debugLogCount] = text;
        D_800DF880_debugLogValues[D_800B3684_debugLogCount] = value;
        D_800DF890_debugLogAge[D_800B3684_debugLogCount] = 1;
        D_800B3684_debugLogCount = (D_800B3684_debugLogCount + 1) % 8;
    }
}

// ---- Debug MINI GAME menu ------------------------------------------------

// Game mode 6, a debug "MINI GAME" menu (only reachable from the title's dead
// debug exit -4). Rows SKI / BOXING run Minigame_Run; Start confirms, Select leaves (999).
// Result 2 (row "?????") runs GalaxyMonkey_Main from file 0x1AB, result 3 passes
// D_800B36D8_debugSceneIdx to func_80136074 of file 0x180 (the cutscene overlay) and result 4
// starts attract demo D_800B36DC_debugDemoIdx (room 0x63 + idx, mode 0x24), but those are
// unreachable: the cursor wraps at 2 and only rows below 2 are returned.
s32 DebugMinigameMenu_Main_8008D2D0(void) {
    RECT rect;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    u8 unused[8];
    s32 r;
    s32 v;

    rect = D_800A6544_minigameMenuClearRect;
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    D_800EC410_game.bufIdx = 0;
    D_800B36E0_debugMinigameRows[3] = D_800B3694_debugSceneNames[D_800B36D8_debugSceneIdx];
    D_800B36E0_debugMinigameRows[4] = D_800B36C0_debugDemoNames[D_800B36DC_debugDemoIdx];
    D_800B3690_debugMinigameCursor = 0;

    for (;;) {
        Pad_Update_80013254(0);
        Gfx_SwapBuffers_8005DF78();
        DebugText_Reset_8008C470();
        r = DebugMinigameMenu_Update_8008D5EC();
        if (r >= 0) {
            break;
        }

        DrawSync(0);
        VSync(0);
        D_800EC410_game.frame++;
        PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    if (r != 999) {
      if (r < 2) {
        Minigame_Run_80011A2C(r);
      } else {
        switch (r) {
        case 3:
            Cd_ReadFile_800112E4(0x180, 0x80136000);
            Cd_Sync_8001256C(0);
            func_80136074(D_800B36D8_debugSceneIdx);
            D_800EC410_game.gameMode = r;
            break;
        case 2:
            Cd_ReadFile_800112E4(0x1AB, 0x80136000);
            Cd_Sync_8001256C(0);
            GalaxyMonkey_Main_80137694();
            D_800EC410_game.gameMode = GAME_MODE_TITLE;
            break;
        case 4:
            // v assigned inside the room store and room re-read into a: keeps the demo index's
            // address in this case instead of hoisted above the switch; needed for the byte match
            D_800EC410_game.room = (v = *(u16 *)&D_800B36DC_debugDemoIdx) + 0x63;
            { s32 a = D_800EC410_game.room;
            // do/while(0): keeps the gameMode store after the room store (sched1 barrier); needed for the byte match
            do { D_800EC410_game.gameMode = GAME_MODE_ATTRACT_DEMO; } while (0);
            D_800EC410_game.demoIdx = v;
            Game_ResetActors_80010B50(a, v); }
            Load_StartTable_80011104(LOAD_FROM_ROOM, D_800EC410_game.room);

            for (;;) {
                r = Load_Poll_800116C0();
                if (r != 0) {
                    break;
                }

                Cd_Manage_800125B8();
                VSync(2);
            }
            break;
        }
      }
    } else {
        D_800EC410_game.gameMode = GAME_MODE_TITLE;
    }

    return 0;
}

// Per-frame step of the debug MINI GAME menu (mode 6). Also holds the dead
// scene picker ("DEMO   OP", "DEMO   INTER", "DEMO   TITLE", "DEMO   TAKEOFF",
// "DEMO   END1".."END3", "DEMO   JUNGLE", "DEMO   SFIN_D2", "DEMO   END_TEST" =
// scene indexes 0..9) and demo picker ("PLAY   DEMO1".."5"); the cursor never reaches them.
s32 DebugMinigameMenu_Update_8008D5EC(void) {
    s32 i;
    s32 btn;
    s32 b0;

    DebugText_SetPosThunk_8008CD40(0x82, 0x46);
    DebugText_PrintfForced_8008CCDC(D_800A654C_strMiniGameTitle);

    for (i = 0; i < 2; i++) {
        DebugText_SetPosThunk_8008CD40(0xA0, 0x6C + i * 15);
        DebugText_PrintfForced_8008CCDC(D_800A655C_strFmtS, D_800B36E0_debugMinigameRows[i]);
    }

    setlen(D_800EC410_game.prim, 8);
    ((POLY_G4 *)D_800EC410_game.prim)->code = GPU_CODE_POLY_G4;
    ((POLY_G4 *)D_800EC410_game.prim)->code |= 2;
    ((POLY_G4 *)D_800EC410_game.prim)->x0 = 0x90;
    ((POLY_G4 *)D_800EC410_game.prim)->y0 = D_800B3690_debugMinigameCursor * 15 + 0x6E;
    ((POLY_G4 *)D_800EC410_game.prim)->x1 = 0x108;
    ((POLY_G4 *)D_800EC410_game.prim)->y1 = D_800B3690_debugMinigameCursor * 15 + 0x6E;
    ((POLY_G4 *)D_800EC410_game.prim)->x2 = 0x90;
    ((POLY_G4 *)D_800EC410_game.prim)->y2 = D_800B3690_debugMinigameCursor * 15 + 0x75;
    ((POLY_G4 *)D_800EC410_game.prim)->x3 = 0x108;
    ((POLY_G4 *)D_800EC410_game.prim)->y3 = D_800B3690_debugMinigameCursor * 15 + 0x75;
    ((POLY_G4 *)D_800EC410_game.prim)->r0 = 0xF5;
    ((POLY_G4 *)D_800EC410_game.prim)->g0 = 0xDC;
    ((POLY_G4 *)D_800EC410_game.prim)->b0 = 0xC8;
    ((POLY_G4 *)D_800EC410_game.prim)->r1 = 0xE6;
    ((POLY_G4 *)D_800EC410_game.prim)->g1 = 0x46;
    ((POLY_G4 *)D_800EC410_game.prim)->b1 = 0x28;
    ((POLY_G4 *)D_800EC410_game.prim)->r2 = 0xC4;
    ((POLY_G4 *)D_800EC410_game.prim)->g2 = 0x46;
    ((POLY_G4 *)D_800EC410_game.prim)->b2 = 0x3C;
    ((POLY_G4 *)D_800EC410_game.prim)->r3 = 0x5F;
    ((POLY_G4 *)D_800EC410_game.prim)->g3 = 0xA;
    ((POLY_G4 *)D_800EC410_game.prim)->b3 = 8;
    addPrim(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800EC410_game.prim);
    D_800EC410_game.prim = (POLY_G4 *)D_800EC410_game.prim + 1;
    b0 = D_800E53E0_pad.changed & D_800E53E0_pad.held;
    if (b0 & PAD_START) {
        Sound_PlaySE_800878D0(2);

        if (D_800B3690_debugMinigameCursor < 2) {
            return D_800B3690_debugMinigameCursor;
        }
    } else if (b0 & PAD_SELECT) {
        Sound_PlaySE_800878D0(2);
        return 999;
    } else if (b0 & PAD_UP) {
        Sound_PlaySE_800878D0(0);

        if (--D_800B3690_debugMinigameCursor < 0) {
            D_800B3690_debugMinigameCursor = 1;
        }
    } else if (b0 & PAD_DOWN) {
        Sound_PlaySE_800878D0(0);

        if (++D_800B3690_debugMinigameCursor >= 2) {
            D_800B3690_debugMinigameCursor = 0;
        }
    }

    if (D_800B3690_debugMinigameCursor == 3) {
        for (i = 0; D_800B3694_debugSceneNames[i] != 0; i++) {
        }

        i--;
        btn = D_800E53E0_pad.changed & D_800E53E0_pad.held;
        if (btn & PAD_LEFT) {
            D_800B36D8_debugSceneIdx--;
        } else if (btn & PAD_RIGHT) {
            D_800B36D8_debugSceneIdx++;
        }

        if (D_800B36D8_debugSceneIdx < 0) {
            D_800B36D8_debugSceneIdx = 0;
        } else if (i < D_800B36D8_debugSceneIdx) {
            D_800B36D8_debugSceneIdx = i;
        }

        D_800B36EC_debugSceneRow = D_800B3694_debugSceneNames[D_800B36D8_debugSceneIdx];
    }

    if (D_800B3690_debugMinigameCursor == 4) {
        for (i = 0; D_800B36C0_debugDemoNames[i] != 0; i++) {
        }

        i--;
        btn = D_800E53E0_pad.changed & D_800E53E0_pad.held;
        if (btn & PAD_LEFT) {
            D_800B36DC_debugDemoIdx--;
        } else if (btn & PAD_RIGHT) {
            D_800B36DC_debugDemoIdx++;
        }

        if (D_800B36DC_debugDemoIdx < 0) {
            D_800B36DC_debugDemoIdx = 0;
        } else if (i < D_800B36DC_debugDemoIdx) {
            D_800B36DC_debugDemoIdx = i;
        }

        D_800B36F0_debugDemoRow = D_800B36C0_debugDemoNames[D_800B36DC_debugDemoIdx];
    }

    return -1;
}
