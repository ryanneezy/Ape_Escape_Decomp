// countdown.c: the zooming banner in the middle of the screen (the start countdown's digits, and the coin),
// 0x80098410-0x800987BC, Countdown_SetDigit .. Countdown_Draw in address order. One of the developers'
// original files, recovered from the link layout: nop padding closes the text on both sides (2 words after
// Collision_ReturnZero, 1 before DashHoop_Update at 0x800987C0); its bss (the banner D_800E0880_countdown)
// is its own. The file name is ours, from the Countdown_ prefix; no string names it.
#include "ctx.h"
#include "game.h"
#include "libgpu.h"
#include "gpuwords.h"
#include "card.h"
#include "gadget.h"

// The banner D_800E0880_countdown.
typedef struct CountdownBanner {
    u8 state;                           // 0 = hidden, 5 = closing (8 frames: fades, flattening while it widens), else showing: the digit from Countdown_SetDigit, or 1 (SetDigit's wide 0x9F cell after the digits, which reads "START!" when the countdown reaches 0 (seen in game), or the coin)
    u8 timer;                           // frames left in the current state; 0x10 for a digit, 0x18 for the coin, 8 when closing
    s16 extraSize;                      // size term: 0xFA at start, halved each frame and per copy; showing: added to the quad w/h; closing (state 5): reset to 0xFF and width = (0xFF - it) * 2 + 0x100
    u8 u;                               // texture u of the image
    u8 v;                               // texture v of the image
    u8 w;                               // image width in texels (also the base quad width)
    u8 h;                               // image height in texels (also the base quad height)
    u16 clut;                           // CLUT word of the POLY_FT4
    u16 tpage;                          // tpage word of the POLY_FT4
} CountdownBanner;

// CountdownBanner.state 0 and 5, seen at a Time Attack start from a saved scene with no input and no RAM write (the
// camera not held): the state read 4 (already showing on the first row), then 3, 2 and 1 (the wide cell), each of these
// three shown for 32 VSyncs; after each of the four, 5 for 16-17 VSyncs, a thin white line across the screen in the
// shots (before it the shots show the digit 2 in pale cyan for 3, 1 in red for 2, and "START!" in pale cyan letters for
// the wide cell), then 0 for 12 VSyncs with nothing drawn until the next value, and 0 to the record's end after the
// last (seen in game). Spike was in player state 0x24 and then 0x25 for the first 95 VSyncs, from the scene. The other
// values pick the cell shown: SetDigit's argument, one more than the digit (3 showed 2 and 2 showed 1 in the shots;
// 4's digit was covered by a glow), 1 the wide START! cell, and SetCoin's 1 the coin.
#define COUNTDOWN_HIDDEN 0
#define COUNTDOWN_CLOSING 5

// An ordering-table entry (or a primitive's tag word): the next pointer's low 24 bits and a length;
// read and written as libgpu.h's P_TAG.

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
CountdownBanner D_800E0880_countdown;

void Countdown_SetDigit_80098410(s32 digit) {
    D_800E0880_countdown.state = digit;
    D_800E0880_countdown.timer = 0x10;
    D_800E0880_countdown.extraSize = 0xFA;
    D_800E0880_countdown.u = (digit - 2) << 5;
    D_800E0880_countdown.v = 0x60;
    D_800E0880_countdown.w = 0x1F;
    D_800E0880_countdown.h = 0x1F;
    D_800E0880_countdown.clut = 0x7DAD;
    D_800E0880_countdown.tpage = 0x3B;

    if (digit == 1) {
        D_800E0880_countdown.u = 0x60;
        D_800E0880_countdown.w = 0x9F;
    }
}

// Loads the coin sprite (ITEM_COIN; u 0xC0, v 0x80, 0x3E x 0x3E, clut 0x7E2D, tpage 0x1B, 24 frames) into the banner D_800E0880_countdown (also used for the countdown digits) that Countdown_Draw zooms; Items_Update calls it on a type-4 pickup.
void Countdown_SetCoin_80098478(void) {
    D_800E0880_countdown.state = 1;
    D_800E0880_countdown.timer = 0x18;
    D_800E0880_countdown.extraSize = 0xFA;
    D_800E0880_countdown.u = 0xC0;
    D_800E0880_countdown.v = 0x80;
    D_800E0880_countdown.w = 0x3E;
    D_800E0880_countdown.h = 0x3E;
    D_800E0880_countdown.clut = 0x7E2D;
    D_800E0880_countdown.tpage = 0x1B;
}

// A POLY_FT4 as words.
// PolyFT4Words fields as Countdown_Draw_800984C8 uses them:
//   +0x0 (addr)
//   +0x3 (len)
void Countdown_Draw_800984C8(void) {
    CountdownBanner *f;
    PolyFT4Words *p;
    P_TAG *ot;
    s32 flag;
    s32 n;
    s32 sz;
    s32 w;
    s32 h;
    s32 col;
    s32 x;
    s32 y;

    flag = 0;

    if (D_800B2972_coinRiseTimer != 0) {
        flag = 1;
    } else if (Stage_IsTimed_80097758() == 0) {
        return;
    }

    if (D_800E0880_countdown.state == COUNTDOWN_HIDDEN) {
        return;
    }

    if (--D_800E0880_countdown.timer == 0) {
        if (D_800E0880_countdown.state == COUNTDOWN_CLOSING) {
            D_800E0880_countdown.state = COUNTDOWN_HIDDEN;
            return;
        }

        D_800E0880_countdown.state = COUNTDOWN_CLOSING;
        D_800E0880_countdown.timer = 8;
        D_800E0880_countdown.extraSize = 0xFF;
    }

    n = 4;
    sz = D_800E0880_countdown.extraSize;
    p = (PolyFT4Words *)D_800EC410_game.prim;
    ot = (P_TAG *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    do {
        f = &D_800E0880_countdown;

        if (D_800E0880_countdown.state == COUNTDOWN_CLOSING) {
            w = (0xFF - sz) * 2 + 0x100;
            col = f->timer * 8 + 0x40;
            n = 0;
            h = (f->timer >> 1) + 1;
        } else {
            col = 0x80 - f->timer * 8;

            if (!flag) {
                w = f->w + sz;
                h = f->h + sz;
            } else {
                w = f->w * 2 + sz;
                h = ((f->h * 3) >> 1) + sz;
            }
        }

        if (flag) {
            col = 0xC4;
        }

        p->tag.len = 9;
        p->c0 = (col << 16) | (col << 8) | col | 0x2E000000;
        x = 0xC0 - w / 2;
        y = 0x80 - h / 2;
        p->xy0 = (y << 16) | (x & 0xFFFF);
        p->xy1 = (y << 16) | ((x + w) & 0xFFFF);
        p->xy2 = ((y + h) << 16) | (x & 0xFFFF);
        p->xy3 = ((y + h) << 16) | ((x + w) & 0xFFFF);
        p->uv0 = (D_800E0880_countdown.v << 8) | D_800E0880_countdown.u | (D_800E0880_countdown.clut << 16);
        p->uv1 = (D_800E0880_countdown.v << 8) | (D_800E0880_countdown.u + D_800E0880_countdown.w) | (D_800E0880_countdown.tpage << 16);
        p->uv2 = D_800E0880_countdown.u | ((D_800E0880_countdown.v + D_800E0880_countdown.h) << 8);
        p->uv3 = ((D_800E0880_countdown.v + D_800E0880_countdown.h) << 8) | (D_800E0880_countdown.u + D_800E0880_countdown.w);
        sz >>= 1;
        p->tag.addr = ot->addr;
        ot->addr = PTOI(u32, p);
        p++;

        if (sz == 0) {
            break;
        }
    } while (--n > 0);

    D_800EC410_game.prim = p;
    D_800E0880_countdown.extraSize >>= 1;
}
