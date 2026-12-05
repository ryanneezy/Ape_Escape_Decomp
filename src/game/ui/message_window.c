// message_window.c: the message window (open, set its text, the per-frame step that pages through the text
// and waits for a button, the sliding frame), 0x8008DFC0-0x8008E694, MessageWindow_Reset ..
// MessageWindow_DrawFrame in address order. One of the developers' original files, recovered from the link
// layout: nop padding closes the text on both sides (3 words after Text_WidthUntil, 3 before SwingDoor_Init
// at 0x8008E6A0); no data of its own. The file name is ours, from the MessageWindow_
// prefix; no string names it. One setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float (the
// loop-invariant hoisting pin) with GNU as (tools/data/compiler_assignments.json).
#include "ctx.h"
#include "pad.h"
#include "game.h"
#include "libgpu.h"
#include "sound.h"
#include "hud.h"

// An ordering-table entry (or a primitive's tag word): the next pointer's low 24 bits and a length;
// read and written as libgpu.h's P_TAG, and linked with its addPrim.

// A primitive of the window frame as words (the border sprites, the line rows, the gradient quad).
typedef struct {
    u32 addr : 24;
    u32 len : 8;
    u32 w[9];
} FramePrim;

// The message window D_800F5AC0_messageWindow.
typedef struct MessageWindow {
    u8 state;                           // 0 closed, 1 sliding in, 2 text shown (Step jumps cursor to the next 0x00/0x0F glyph in one call), 3 waiting at a 0x0F page break, 4 end of text, 5 sliding out
    u8 blink;                           // frame counter in state 3; the page-break prompt glyph 0x104 is drawn while bit 3 is clear
    u16 clutY;                          // font CLUT row passed to the glyph drawer (arg 1 of Text_DrawGlyph_8008DAB0)
    u8 *cursor;                         // text pointer: Step's read position, the end of the text DrawText draws
    u8 *pageStart;                      // text pointer: first glyph of the current page
    u8 padC[4];
    u16 slide;                          // slide-in/out amount: 0x80, halved every frame; shifts the frame x
    u16 delay;                          // countdown gating Step's glyph read after the page is revealed: --delay != 0 returns; reset to 1 (0xD after two 0x0D glyphs in a row, which cannot happen: the scan loop before the read always leaves the cursor on a 0x00/0x0F byte)
    u16 lastGlyph;                      // the glyph processed last
    u8 hasText;                         // 1 once MessageWindow_SetText gave it text; sliding in only finishes into state 2 when set
} MessageWindow;

void MessageWindow_Step_8008E0DC(void);
void MessageWindow_DrawFrame_8008E31C(void);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
MessageWindow D_800F5AC0_messageWindow;

void MessageWindow_Reset_8008DFC0(void) {
    D_800F5AC0_messageWindow.state = MESSAGE_WINDOW_CLOSED;
}

void MessageWindow_Open_8008DFCC(void) {
    D_800F5AC0_messageWindow.hasText = 0;
    D_800F5AC0_messageWindow.state = MESSAGE_WINDOW_OPENING;
    D_800F5AC0_messageWindow.clutY = 0x1F0;
    D_800F5AC0_messageWindow.slide = 0x80;
    D_800F5AC0_messageWindow.delay = 1;
    D_800F5AC0_messageWindow.lastGlyph = 0;
}

void MessageWindow_SetText_8008E000(s32 text) {
    D_800F5AC0_messageWindow.hasText = 1;
    D_800F5AC0_messageWindow.cursor = (u8 *)text;
    D_800F5AC0_messageWindow.pageStart = (u8 *)text;
}

unsigned char MessageWindow_IsOpen_8008E01C(void)
{
    return D_800F5AC0_messageWindow.state;
}

void MessageWindow_Update_8008E02C(void) {
    if (D_800F5AC0_messageWindow.state != MESSAGE_WINDOW_CLOSED) {
        MessageWindow_Step_8008E0DC();
        MessageWindow_DrawFrame_8008E31C();
    }
}

void MessageWindow_DrawText_8008E060(void) {
    u16 glyph;
    void *p;
    void *end;
    s32 val;

    Text_SetPos_8008DE90(0x20, 0x28);
    p = D_800F5AC0_messageWindow.pageStart;
    end = D_800F5AC0_messageWindow.cursor;
    val = D_800F5AC0_messageWindow.clutY;

    for (;;) {
        if (p >= end) {
            return;
        }

        p = Text_NextGlyph_8008DE48(p, &glyph);
        Text_DrawGlyph_8008DAB0(glyph, val, 1);
    }
}

void MessageWindow_Step_8008E0DC(void) {
    u16 glyph;
    u8 state;
    s32 btn;
    u8 *p;
    u8 *q;
    u16 old;

    if (D_800F5AC0_messageWindow.state == MESSAGE_WINDOW_OPENING || D_800F5AC0_messageWindow.state == MESSAGE_WINDOW_CLOSING) {
        return;
    }

    MessageWindow_DrawText_8008E060();
    state = D_800F5AC0_messageWindow.state;
    btn = (D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_R2 | PAD_R1 | PAD_CIRCLE | PAD_CROSS | PAD_SQUARE)) != 0;

    if (state == MESSAGE_WINDOW_END) {
        Text_SetPos_8008DE90(0xB8, 0xA0);
        Text_DrawGlyph_8008DAB0(0x104, 0x1F0, 1);
    }

    if ((state == MESSAGE_WINDOW_END && D_800F5AC0_messageWindow.state == state && btn) || (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_START)) {
        D_800F5AC0_messageWindow.state = MESSAGE_WINDOW_CLOSING;
        D_800F5AC0_messageWindow.slide = 0x80;
        Sound_PlaySE_800878D0(0);
        return;
    }

    if (D_800F5AC0_messageWindow.state == MESSAGE_WINDOW_PAGE_WAIT) {
        if (!(++D_800F5AC0_messageWindow.blink & 8)) {
            Text_SetPos_8008DE90(0xB8, 0xA0);
            Text_DrawGlyph_8008DAB0(0x104, 0x1F0, 1);
        }

        if (btn) {
            D_800F5AC0_messageWindow.state = MESSAGE_WINDOW_TEXT;
            D_800F5AC0_messageWindow.pageStart = ++D_800F5AC0_messageWindow.cursor;
            Sound_PlaySE_800878D0(0);
        }

        return;
    }

    // the end-of-text (c0) and page-break (cF) exits sit here, ahead of the scan loop, reached by goto from the
    // glyph checks at the end: that block order is needed for the byte match (inline returns place them last)
    goto L;
c0:
    D_800F5AC0_messageWindow.state = MESSAGE_WINDOW_END;
    D_800F5AC0_messageWindow.cursor = p - 1;
    return;
cF:
    D_800F5AC0_messageWindow.state = MESSAGE_WINDOW_PAGE_WAIT;
    D_800F5AC0_messageWindow.cursor = p - 1;
    D_800F5AC0_messageWindow.blink = 0;
    return;
L:
    while (1) {
        q = Text_NextGlyph_8008DE48(D_800F5AC0_messageWindow.cursor, &glyph);
        D_800F5AC0_messageWindow.cursor = q;
        old = glyph;
        if (old == 0 || old == 0xF) {
            D_800F5AC0_messageWindow.cursor = q - 1;
            break;
        }
    }

    if (--D_800F5AC0_messageWindow.delay != 0) {
        return;
    }

    // volatile store and load: keep the delay store ahead of the cursor load (not in the jal delay slot); needed for the byte match
    *(volatile u16 *)&D_800F5AC0_messageWindow.delay = 1;
    p = Text_NextGlyph_8008DE48(*(u8 * volatile *)&D_800F5AC0_messageWindow.cursor, &glyph);
    { u16 prev = D_800F5AC0_messageWindow.lastGlyph;
    old = glyph;
    D_800F5AC0_messageWindow.cursor = p;
    D_800F5AC0_messageWindow.lastGlyph = glyph;

    if ((u8)glyph < 0x10) {
        if (old == 0) goto c0;

        if (old == 0xF) goto cF;

        if (old == 0xD) {
            if (prev == 0xD) {
                D_800F5AC0_messageWindow.delay = 0xD;
            }
        }
    } }
}

void MessageWindow_DrawFrame_8008E31C(void) {
    FramePrim *p;
    u32 *ot;
    s32 x;
    s32 j;
    s32 k;
    s32 y;
    s32 u;
    u32 v;

    x = 0x10;

    if ((D_800F5AC0_messageWindow.slide >>= 1), D_800F5AC0_messageWindow.state == MESSAGE_WINDOW_OPENING) {
        if (D_800F5AC0_messageWindow.slide < 2) {
            if (D_800F5AC0_messageWindow.hasText != 0) {
                D_800F5AC0_messageWindow.state = MESSAGE_WINDOW_TEXT;
            }
        }

        x -= D_800F5AC0_messageWindow.slide * 2;
    }

    if (D_800F5AC0_messageWindow.state == MESSAGE_WINDOW_CLOSING) {
        if (D_800F5AC0_messageWindow.slide < 2) {
            D_800F5AC0_messageWindow.state = MESSAGE_WINDOW_CLOSED;
        }

        x -= 0x80 / (D_800F5AC0_messageWindow.slide + 1);
    }

    y = 0x18;
    v = D_800EC410_game.frame;
    p = (FramePrim *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    u = 0x1B - v % 28;

    for (j = 1; j >= 0; j--) {
        if (j == 0) {
            u = 0x1B - u;
        }

        for (k = 0; k < 0xC4; k += 0x1C) {
            p->len = 5;
            p->w[0] = _get_mode(0, 1, getTPage(0, 0, 448, 256));
            p->w[1] = 0x65000000;
            p->w[2] = (y << 16) | ((x + k) & 0xFFFF);
            p->w[4] = 0x6001C;
            p->w[3] = (u + 0xC0) | 0x7EDDB000;
            addPrim(ot, p);
            p = (FramePrim *)&p->w[5];       // the next packet follows the 5 words
        }

        y += 0x9C;
    }

    y = 0x38;

    for (j = 7; j > 0; j--) {
        p->len = 5;
        p->w[0] = _get_mode(0, 1, getTPage(0, 0, 448, 256));
        p->w[1] = 0x53AAB48C;
        p->w[2] = (y << 16) | ((x + 9) & 0xFFFF);
        p->w[3] = 0x503C28;
        p->w[4] = (y << 16) | ((x + 0xBB) & 0xFFFF);
        addPrim(ot, p);
        p = (FramePrim *)&p->w[5];       // the next packet follows the 5 words
        y += 0x12;
    }

    p->len = 9;
    p->w[0] = _get_mode(0, 1, getTPage(0, 0, 448, 256));
    p->w[1] = 0x3AB4AA40;
    p->w[2] = (x & 0xFFFF) | 0x180000;
    p->w[3] = 0x54640C;
    p->w[4] = ((x + 0xC4) & 0xFFFF) | 0x180000;
    p->w[5] = 0x543208;
    p->w[6] = (x & 0xFFFF) | 0xBA0000;
    p->w[7] = 0x420C00;
    p->w[8] = ((x + 0xC4) & 0xFFFF) | 0xBA0000;
    addPrim(ot, p);
    p++;
    D_800EC410_game.prim = p;
}

