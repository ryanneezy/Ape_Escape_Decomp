// debug_menu.c: the developer value-editor menu (resetting it, reading and writing a bound value, binding
// values, toggles, ranges, callbacks and steps to item rows, opening a window, and DebugMenu_Run, its own
// loop that draws and edits the windows), 0x8007D150-0x8007F460, DebugMenu_Reset .. DebugMenu_Run in address
// order. One of the developers' original files, recovered from the link layout: nop padding opens the text (2
// words after Target_DrawMarkers). Its end leaves no padding in .text (Pause_ResetCheat at 0x8007F460 starts
// on a 16-byte boundary by chance) and comes from the data: its rodata (the format strings from
// D_800A6194_strFmtColour3SNl) ends in 8 bytes of padding before the pause file's 16-aligned jump table
// jtbl_800A61B0, and its data (D_800B22B0_linkedWindowItems) ends in 72 bytes of padding before the pause
// file's 16-aligned D_800B2300_cheatCodes (a less certain end). The
// file name is ours, from the DebugMenu_ prefix; no string names it. One setting builds the whole file: GCC
// 2.8.1 -O2 -G0 -mhard-float (the loop-invariant hoisting pin) with GNU as (tools/data/compiler_assignments.json).
#include "ctx.h"
#include "game.h"
#include "pad.h"
#include "libgpu.h"                     // POLY_G4 / POLY_FT4 / SPRT, setaddr / getaddr / addPrim / setlen
#include "sound.h"
#include "debug.h"
#include "roommodel.h"
#include "libgte.h"
#include "libetc.h"

#define ADDP(K) addPrim(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[K], D_800EC410_game.prim)
#define G4 ((POLY_G4 *) D_800EC410_game.prim)
#define FT4 ((POLY_FT4 *) D_800EC410_game.prim)
#define SP ((SPRT *) D_800EC410_game.prim)

// The primitives the menu builds at the game's primitive pointer (G4, FT4, SP above) are libgpu.h's
// POLY_G4, POLY_FT4 and SPRT. An ordering-table entry (or a primitive's tag word): the next pointer's low
// 24 bits and a length, written through libgpu.h's P_TAG macros (setaddr / getaddr / addPrim / setlen).

// A window as DebugMenu_AddWindow_8007D338 takes it: position and item rows.
typedef struct {
    s16 x;                              // window x
    s16 y;                              // window y
    DebugMenuItem *items;                        // item array (0x24-byte rows, flags 0 ends)
} MenuWindowDef;

// An open developer-menu window, D_800F5330_debugWindows[6].
typedef struct {
    s16 x;
    s16 y;
    DebugMenuItem *items;
    s16 w;
    s16 h;
    u8 mode;                            // DEBUG_WIN_INPUT / _DISPLAY; 0 skipped (nothing in the file writes 0)
    u8 drawState;                       // DEBUG_WIN_DRAW_*
    s8 itemCount;                       // rows up to the 0-flag terminator
    s8 cursor;                          // selected row index, -1 if none is selectable
    u16 frame;                          // counts up every pass, drives the animations
    u16 age;                            // frames since the window was added, saturates at 0xFFFE; while < 0x15 the window is drawn even when unfocused and the corner sprite animates
    s16 openH;                          // height revealed so far; grows by openSpeed up to h
    s16 openSpeed;                      // opening step: starts h/4 (min 16), decays *9/10 to min 2
    s16 textX;                          // row text x offset from the window x (0x11, +0x12 when a row is selectable)
    s16 textY;                          // first row y offset from the window y (0xF); rows are 10 px apart
    s16 cursorScale;                    // ScaleMatrix scale of the cursor model (0x5C2)
    s8 linkedWindow;                    // index of the extra window opened over D_800B22B0_linkedWindowItems (one 0x2006 row) for a 0x8003 sub-window, -1 = none; when opened it gets redraw = 1 and shownValue = items[0].initValue, on each d-pad repeat tick redraw = 1 and shownValue = items[cursor].initValue
    s8 redraw;                          // 1 = draw the rows this pass even when the window is not focused; cleared after a pass with drawState 0
    s16 unk20;
    s16 cursorX;                        // screen x of the cursor model
    s16 cursorY;                        // screen y of the cursor row
    s16 unk26;
    s32 shownValue;                     // the number a 0x2006 row prints; copied from items[0].initValue (on open) or items[cursor].initValue (d-pad repeat) of the window whose linkedWindow is this one
} Win;

// Win.mode, from the code, and seen in RAM in the running game with DebugMenu_Open_8005C9D4 called by hand during play
// (nothing calls it in the retail game): DebugMenu_AddWindow_8007D338 writes INPUT when the window has a
// DEBUG_ITEM_SELECTABLE row (its cursor starts on the first, and the window takes the focus) and DISPLAY when it has
// none; DebugMenu_Run_8007D590 reads the d-pad and the buttons and draws the cursor only for an INPUT window, and only
// when it has redraw set or is the focused window with drawState DONE (mode and drawState read as one halfword, 1).
// Seen: the main window and the KAKERU window read INPUT, the PAUSE window and the number window DISPLAY, each from the
// first row after its window was added.
#define DEBUG_WIN_INPUT 1
#define DEBUG_WIN_DISPLAY 2

// Win.drawState, from the code: AddWindow writes FRAME; Run's next pass draws the background and border and writes
// ROWS; while not DONE each pass copies the opened part of the window (openH rows) from the drawing area to the display
// area and redraws the row names; DONE once openH reaches h (it grows by openSpeed each pass), and an item callback
// that returns 1 sets ROWS again. Seen in RAM: ROWS on the first rows after each window was added (6 VSyncs for the
// main window, 2 for the PAUSE window, 5 for the KAKERU window, 2 for the number window), then DONE; FRAME never on a
// row (it lasts from the add to the next pass).
#define DEBUG_WIN_DRAW_DONE 0
#define DEBUG_WIN_DRAW_ROWS 1
#define DEBUG_WIN_DRAW_FRAME 2

// ---- Values and items ----------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u16 D_800BF020_debugWindowCount;
u16 D_800BF022_debugFocusWindow;
u16 D_800BF024_debugRepeatTimer;
Win D_800F5330_debugWindows[6];
s8 D_800A6194_strFmtColour3SNl[] = "`3%s\n";
s8 D_800A619C_strFmtSNl[] = "%s\n";
s8 D_800A61A0_strFmtS5DNl[] = "%s%5d\n";
DebugMenuItem D_800B22B0_linkedWindowItems[2] = {
    { DEBUG_ITEM_LINKED_NUMBER, 0, (u8 *)"", 0, 0, 0, 0, 0, 0, 0 },
    { 0 },
};
extern s32 D_800F4D10_itemModel2[];

void DebugMenu_Reset_8007D150(void) {
    D_800BF020_debugWindowCount = 0;
    D_800BF022_debugFocusWindow = 0;
    D_800BF024_debugRepeatTimer = 1;
}

void DebugMenu_NoCallback_8007D170(void) {
}

// Types 0-3 (s8, s16, s32, u8); any other type falls off the end with no return value.
s32 DebugMenu_ReadValue_8007D178(void *ptr, s32 type) {
    switch (type) {
    case DEBUG_VALUE_S8:
        return *(s8 *)ptr;
    case DEBUG_VALUE_S16:
        return *(s16 *)ptr;
    case DEBUG_VALUE_S32:
        return *(s32 *)ptr;
    case DEBUG_VALUE_U8:
        return *(u8 *)ptr;
    }
}

void DebugMenu_WriteValue_8007D1E8(void *addr, s32 value, s32 type) {
    switch (type) {
    case DEBUG_VALUE_S8:
        *(u8 *)addr = value;
        break;
    case DEBUG_VALUE_S16:
        *(s16 *)addr = value;
        break;
    case DEBUG_VALUE_S32:
        *(s32 *)addr = value;
        break;
    case DEBUG_VALUE_U8:
        *(u8 *)addr = value;
        break;
    }
}

void DebugMenu_BindValue_8007D240(DebugMenuItem *item, void *addr, s32 type) {
    item->type = type;
    item->cb = (s32 (*)(s32))&DebugMenu_NoCallback_8007D170;
    item->value = addr;
    item->initValue = DebugMenu_ReadValue_8007D178(addr, type);
    item->min = -0x270F;
    item->max = 0x270F;
    item->step = 1;
}

void DebugMenu_BindToggle_8007D29C(DebugMenuItem *item, void *addr, s32 type) {
    item->type = type;
    item->cb = (s32 (*)(s32))&DebugMenu_NoCallback_8007D170;
    item->value = addr;
    item->initValue = DebugMenu_ReadValue_8007D178(addr, type);
    item->step = 1;
    item->min = 0;
    item->max = 1;
}

void DebugMenu_SetRange_8007D2F0(DebugMenuItem *item, s32 min, s32 max) {
    item->min = min;
    item->max = max;
}

void DebugMenu_SetCallback_8007D2FC(DebugMenuItem *item, s32 (*cb)(s32)) {
    item->cb = cb;
}

void DebugMenu_SetStep_8007D304(DebugMenuItem *item, s32 step) {
    item->step = step;
}

// Returns length + 1 (p ends one past the NUL); a leading 0x60 code is not counted (its 2 bytes are skipped).
int DebugMenu_TextLen_8007D30C(unsigned char *str) {
    unsigned char *p = str;

    if (*str == 0x60) {
        str += 2;
    }
    while (*p++ != 0) {}
    return p - str;
}

// ---- Windows and the menu loop -------------------------------------------

// Opens a debug-menu window {x, y, items} and returns its index (-1 when 6 windows are already open).
s32 DebugMenu_AddWindow_8007D338(MenuWindowDef *def) {
    Win *win;
    DebugMenuItem *item;
    s32 max;
    s32 w;
    s16 h;
    s32 q;

    item = def->items;
    max = 0;

    if (D_800BF020_debugWindowCount >= 6) {
        return -1;
    }

    win = &D_800F5330_debugWindows[D_800BF020_debugWindowCount];
    *(MenuWindowDef *)win = *def;
    win->mode = DEBUG_WIN_INPUT;
    win->drawState = DEBUG_WIN_DRAW_FRAME;
    win->textX = 0x11;
    win->textY = 0xF;
    win->linkedWindow = -1;
    win->cursor = -1;
    win->age = 0;
    win->frame = 0;
    win->redraw = 0;
    win->cursorScale = 0x5C2;
    win->itemCount = 0;

    while (item->flags != 0) {
        w = DebugMenu_TextLen_8007D30C(item->name);

        if (item->flags & DEBUG_ITEM_NUMBER_MASK) {
            w += 5;
        }

        if (max < w) {
            max = w;
        }

        if (win->cursor == -1 && (item->flags & DEBUG_ITEM_SELECTABLE)) {
            win->cursor = win->itemCount;
        }

        item++;
        win->itemCount++;
    }

    if (win->cursor == -1) {
        win->mode = DEBUG_WIN_DISPLAY;
    } else {
        win->textX += 0x12;
        D_800BF022_debugFocusWindow = D_800BF020_debugWindowCount;
    }

    win->cursorX = win->x + win->textX;
    win->cursorY = win->y + win->textY;
    win->w = win->textX + (max + 1) * 8;
    h = (win->textY + win->itemCount * 5) * 2 - 5;
    win->h = h;
    if (win->y + h >= 0xF0) {
        win->y -= (win->y + h) - 0xE8;
    }

    win->openH = 0;
    q = win->h / 4;
    win->openSpeed = q;

    if (q < 0x10) {
        win->openSpeed = 0x10;
    }

    D_800BF020_debugWindowCount++;
    return D_800BF020_debugWindowCount - 1;
}

// Developer value-editor menu. Called on every non-exit frame
// (transitionReq != 6) by Game_InGame; does nothing unless windows were opened
// (D_800BF020_debugWindowCount). Then it runs its own loop until Cross or Select,
// a transition 7 request, or a confirm on a row with no action:
// items {flags, name, value, callback, min, max, initValue, step, type} are edited with
// the d-pad; DEBUG_ITEM_SUBWINDOW / _SUBWINDOW_LINKED open a sub-window (the second also a number window),
// DEBUG_ITEM_RESET ("RESET") starts exit reason 7.
void DebugMenu_Run_8007D590(void) {
    s32 st;
    Win *win;
    DebugMenuItem *it;
    RECT r;
    s32 i;
    s32 j;
    s32 k;
    s32 v;
    u32 q;
    u32 c;
    u32 d;
    s32 step;
    s16 cy;
    s16 dy;
    s32 idx;
    u16 saved;
    s32 quit;

    quit = 0;

    if (D_800BF020_debugWindowCount == 0) {
        return;
    }

    saved = D_800EC410_game.debugText;
    idx = D_800EC410_game.bufIdx;
    D_800EC410_game.debugText = 1;
    dy = D_800EC410_game.db[idx].disp.disp.y;
    cy = D_800EC410_game.db[idx].draw.clip.y;
    r.x = 0;
    r.y = cy;
    r.w = 0x17F;
    r.h = 0xFF;
    SetDrawMove(D_800EC410_game.prim, &r, 0, dy);
    DrawPrim(D_800EC410_game.prim);
    D_800EC410_game.prim = (DR_MOVE *)D_800EC410_game.prim + 1;

    while (1) {
        Pad_Update_80013254(0);

        if (D_800E53E0_pad.changed & D_800E53E0_pad.held & (PAD_CROSS | PAD_SELECT)) {
            break;
        }

        if (D_800EC410_game.transitionReq.b == TRANSITION_LEVEL_SELECT || quit) {
            break;
        }

        D_800EC410_game.frame++;
        win = D_800F5330_debugWindows;
        Gfx_SwapBuffers_8005DF78();
        DebugText_Reset_8008C470();
        Game_UpdateExit_8005D8C0();

        for (i = 0; i < D_800BF020_debugWindowCount; i++, win++) {
            if (win->mode == 0) {
                continue;
            }

            win->frame++;
            win->age++;
            if (win->age > 0xFFFD) {
                win->age = 0xFFFE;
            }

            if (win->drawState == DEBUG_WIN_DRAW_FRAME) {
                s32 y;
                s32 tp;
                s32 cl;
                win->drawState = DEBUG_WIN_DRAW_ROWS;
                r.x = 0;
                r.y = 0;
                r.w = 0x180;
                r.h = 0x200;
                SetDrawArea(D_800EC410_game.prim, &r);
                ADDP(0xFFE);
                D_800EC410_game.prim = (DR_AREA *)D_800EC410_game.prim + 1;
                SetDrawTPage(D_800EC410_game.prim, 0, 1, 0x1C);
                ADDP(0xFFD);
                D_800EC410_game.prim = (DR_TPAGE *)D_800EC410_game.prim + 1;
                y = win->y + (cy == D_800EC410_game.db[1].draw.clip.y ? 0x100 : -0x100);
                tp = 0x5C;
                setlen(G4, 8);
                G4->code = 0x3B;
                G4->x0 = win->x;
                G4->y0 = y;
                G4->x1 = win->x + win->w;
                G4->y1 = y;
                G4->x2 = win->x;
                G4->y2 = win->h + y;
                G4->x3 = win->x + win->w;
                G4->y3 = win->h + y;
                G4->r0 = 0;
                G4->g0 = 0xF0;
                G4->b0 = 0xDC;
                G4->r1 = 0;
                G4->g1 = 0x3E;
                G4->b1 = 0x2D;
                G4->r2 = 0;
                G4->g2 = 0x2D;
                G4->b2 = 0x5F;
                G4->r3 = 0;
                G4->g3 = 0xA;
                G4->b3 = 0x28;
                ADDP(0xFFC);
                D_800EC410_game.prim = G4 + 1;
                {
                    RECT rs[4] = {
                        { win->x, y, 7, win->h },
                        { win->x + win->w - 1, win->h + y, -7, ~win->h },
                        { win->x, y, win->w, 5 },
                        { win->x + win->w, win->h + y, -win->w, -6 },
                    };

                    cl = 0x7F2C;

                    for (k = 0; k < 2; k++) {
                        setlen(G4, 8);
                        G4->code = 0x3B;
                        G4->x0 = win->x + k * (win->w - 7);
                        G4->y0 = y + 5;
                        G4->x1 = win->x + k * (win->w - 7) + 7;
                        G4->y1 = y + 5;
                        G4->x2 = win->x + k * (win->w - 7);
                        G4->y2 = y + 0x11 - k * 4;
                        G4->x3 = win->x + k * (win->w - 7) + 7;
                        G4->y3 = y + 0x11 - k * 4;
                        G4->r0 = 0x4C;
                        G4->g0 = 0x4C;
                        G4->b0 = 0x42;
                        G4->r1 = 0x42;
                        G4->g1 = 0x42;
                        G4->b1 = 0x38;
                        G4->r2 = 0x10;
                        G4->g2 = 0x10;
                        G4->b2 = 6;
                        G4->r3 = 0;
                        G4->g3 = 0;
                        G4->b3 = 0;
                        ADDP(0xFFB);
                        D_800EC410_game.prim = G4 + 1;
                    }

                    for (k = 3; k >= 0; k--) {
                        setlen(FT4, 9);
                        FT4->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
                        FT4->x0 = rs[k].x;
                        FT4->y0 = rs[k].y;
                        FT4->x1 = rs[k].x + rs[k].w;
                        FT4->y1 = rs[k].y;
                        FT4->x2 = rs[k].x;
                        FT4->y2 = rs[k].y + rs[k].h;
                        FT4->x3 = rs[k].x + rs[k].w;
                        FT4->y3 = rs[k].y + rs[k].h;

                        if (k < 2) {
                            FT4->u0 = 0xF0;
                            FT4->v0 = 0x88;
                            FT4->u1 = 0xF8;
                            FT4->v1 = 0x88;
                            FT4->u2 = 0xF0;
                            FT4->v2 = 0xC8;
                            FT4->u3 = 0xF8;
                            FT4->v3 = 0xC8;
                        } else {
                            FT4->u0 = 0xB8;
                            FT4->v0 = 0x80;
                            FT4->u1 = 0xF8;
                            FT4->v1 = 0x80;
                            FT4->u2 = 0xB8;
                            FT4->v2 = 0x88;
                            FT4->u3 = 0xF8;
                            FT4->v3 = 0x88;
                        }

                        ADDP(0xFFB);
                        FT4->tpage = tp;
                        FT4->clut = cl;
                        D_800EC410_game.prim = FT4 + 1;
                    }
                }
            }

            if (win->redraw == 0 && i != D_800BF022_debugFocusWindow && win->drawState == DEBUG_WIN_DRAW_DONE &&
                win->age >= 0x15) {
                continue;
            }

            if (win->age < 0x15) {
                s32 q;
                s32 a;
                s32 b;
                q = win->openH * 96 / win->h;
                a = q - 0x76;
                if (win->x + win->w / 2 + a > 0) {
                    r.x = win->x + win->w / 2 + a;
                    b = q - 0x6A;
                    r.y = cy + (win->y + b);
                    r.w = 0x12;
                    r.h = 0x12;
                    SetDrawMove(D_800EC410_game.prim, &r, win->x + win->w / 2 + a,
                                  win->y + b + dy);
                    ADDP(0xFF8);
                    D_800EC410_game.prim = (DR_MOVE *)D_800EC410_game.prim + 1;
                }
            }

            win->openSpeed = win->openSpeed * 9 / 10;
            if (win->openSpeed < 2) {
                win->openSpeed = 2;
            }

            win->openH += win->openSpeed;
            if (win->h < win->openH) {
                win->openH = win->h;
            }

            if (win->drawState != DEBUG_WIN_DRAW_DONE) {
                r.x = win->x;
                r.y = win->y + cy;
                r.w = win->w;
                r.h = win->openH;
                SetDrawMove(D_800EC410_game.prim, &r, win->x, win->y + dy);
                ADDP(0xFFA);
                D_800EC410_game.prim = (DR_MOVE *)D_800EC410_game.prim + 1;

                for (j = 0; j < win->itemCount; j++) {
                    DebugText_SetPos_8008C4A0(win->x + win->textX,
                                  win->y + (win->textY + j * 10) * win->openH / win->h);

                    if (win->items[j].value == 0 && (win->items[j].flags & DEBUG_ITEM_SELECTABLE)) {
                        DebugText_Printf_8008C7D0(D_800A6194_strFmtColour3SNl, win->items[j].name);
                    } else {
                        DebugText_Printf_8008C7D0(D_800A619C_strFmtSNl, win->items[j].name);
                    }
                }
            }

            if (win->openH == win->h) {
                win->drawState = DEBUG_WIN_DRAW_DONE;
            }

            {
            s32 q;
            s32 a;
            s32 b;
            q = win->openH * 96 / win->h;
            a = q - 0x76;
            if (win->x + win->w / 2 + a > 0) {
                SetDrawTPage(D_800EC410_game.prim, 0, 1, 0x1C);
                ADDP(0xFF7);
                D_800EC410_game.prim = (DR_TPAGE *)D_800EC410_game.prim + 1;
                setlen(SP, 4);
                SP->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
                b = q - 0x6A;
                SP->x0 = win->x + win->w / 2 + a;
                SP->y0 = win->y + b;
                SP->w = 0x12;
                SP->h = 0x12;
                SP->u0 = (win->age < 0x15 && win->drawState == DEBUG_WIN_DRAW_DONE) ? (win->frame & 3) * 24 : 0;
                SP->v0 = 0xA8;
                SP->clut = 0x7D2C;
                ADDP(0xFF6);
                D_800EC410_game.prim = SP + 1;
            }
            }

            if (win->redraw == 0 && (i != D_800BF022_debugFocusWindow || *(u16 *) &win->mode != 1)) {
                continue;
            }

            r.x = win->x;
            r.y = win->cursorY + cy - 1;
            r.w = win->w;
            r.h = 10;
            SetDrawMove(D_800EC410_game.prim, &r, win->x, win->cursorY + dy - 1);
            ADDP(0xFF0);
            D_800EC410_game.prim = (DR_MOVE *)D_800EC410_game.prim + 1;
            r.x = win->cursorX - 0xC;
            r.y = win->cursorY + cy - 0xD;
            r.w = 0x18;
            r.h = 0x1A;
            SetDrawMove(D_800EC410_game.prim, &r, win->cursorX - 0xC, win->cursorY + dy - 0xD);
            ADDP(0xFF0);
            D_800EC410_game.prim = (DR_MOVE *)D_800EC410_game.prim + 1;

            for (j = 0; j < win->itemCount; j++) {
                it = &win->items[j];
                DebugText_SetPos_8008C4A0(win->x + win->textX, win->y + win->textY + j * 10);

                switch (it->flags) {
                case DEBUG_ITEM_VALUE:
                case DEBUG_ITEM_VALUE_CALL:
                    DebugText_Printf_8008C7D0(D_800A61A0_strFmtS5DNl, it->name,
                                  DebugMenu_ReadValue_8007D178(it->value, it->type));
                    break;
                case DEBUG_ITEM_LINKED_NUMBER:
                    DebugText_Printf_8008C7D0(D_800A61A0_strFmtS5DNl, it->name, win->shownValue);
                    break;
                default:
                    if (it->value == 0 && (it->flags & DEBUG_ITEM_SELECTABLE)) {
                        DebugText_Printf_8008C7D0(D_800A6194_strFmtColour3SNl, it->name);
                    } else {
                        DebugText_Printf_8008C7D0(D_800A619C_strFmtSNl, it->name);
                    }
                    break;
                }
            }

            if (win->drawState == DEBUG_WIN_DRAW_DONE) {
                win->redraw = 0;
            }

            if (win->mode != DEBUG_WIN_INPUT) {
                continue;
            }

            if (!(D_800E53E0_pad.held & PAD_DPAD)) {
                D_800BF024_debugRepeatTimer = 1;
            } else if (--D_800BF024_debugRepeatTimer == 0) {
                u32 b;
                Sound_PlaySE_800878D0(1);

                if (!(D_800E53E0_pad.changed & D_800E53E0_pad.held)) {
                    D_800BF024_debugRepeatTimer = 3;
                } else {
                    D_800BF024_debugRepeatTimer = 0x14;
                }

                b = D_800E53E0_pad.held;
                if (b & PAD_UP) {
                    do {
                        if (--win->cursor < 0) {
                            win->cursor += win->itemCount;
                        }
                    } while (!(win->items[win->cursor].flags & DEBUG_ITEM_SELECTABLE));
                } else if (b & PAD_DOWN) {
                    st = win->itemCount;
                    do {
                        if (st < ++win->cursor) {
                            win->cursor = 0;
                        }
                    } while (!(win->items[win->cursor].flags & DEBUG_ITEM_SELECTABLE));
                } else if (b & (PAD_RIGHT | PAD_LEFT)) {
                    if (win->items[win->cursor].flags == DEBUG_ITEM_VALUE ||
                        win->items[win->cursor].flags == DEBUG_ITEM_VALUE_CALL) {
                        st = win->items[win->cursor].step;

                        if (b & PAD_R1) {
                            st += st * 9;
                        }

                        step = st;

                        if (!(b & PAD_RIGHT)) {
                            step = -step;
                        }

                        v = step + DebugMenu_ReadValue_8007D178(win->items[win->cursor].value, win->items[win->cursor].type) / step * step;
                        if (v < win->items[win->cursor].min) {
                            v = win->items[win->cursor].max;
                        } else if (win->items[win->cursor].max < v) {
                            v = win->items[win->cursor].min;
                        }

                        DebugMenu_WriteValue_8007D1E8(win->items[win->cursor].value, v,
                                      win->items[win->cursor].type);

                        if (win->items[win->cursor].flags != DEBUG_ITEM_VALUE_CALL) {
                            if (win->items[win->cursor].cb(v) == 1) {
                                win->redraw = 1;
                                win->drawState = DEBUG_WIN_DRAW_ROWS;
                            }
                        }
                    }
                }

                if (win->linkedWindow != -1) {
                    D_800F5330_debugWindows[win->linkedWindow].redraw = 1;
                    D_800F5330_debugWindows[win->linkedWindow].shownValue = win->items[win->cursor].initValue;
                }
            }

            {
            MATRIX m;
            SVECTOR sv;
            VECTOR vv;
            MenuWindowDef h;

            if (D_800E53E0_pad.changed & D_800E53E0_pad.held & (PAD_CIRCLE | PAD_SQUARE | PAD_START)) {
                switch (win->items[win->cursor].flags) {
                case DEBUG_ITEM_RESET:
                    Game_Transition_8005D130(TRANSITION_LEVEL_SELECT, D_800EC410_game.room, D_800EC410_game.entrance);
                    Sound_PlaySE_800878D0(3);
                    break;
                case DEBUG_ITEM_CALL:
                case DEBUG_ITEM_VALUE_CALL:
                    if (win->items[win->cursor].cb != 0) {
                        DebugMenuItem *p = &win->items[win->cursor];
                        if (win->items[win->cursor].cb(DebugMenu_ReadValue_8007D178(p->value, p->type)) == 1) {
                            win->redraw = 1;
                            win->drawState = DEBUG_WIN_DRAW_ROWS;
                        }

                        if (!(D_800E53E0_pad.held & PAD_SQUARE)) {
                            Sound_PlaySE_800878D0(2);
                        }
                    }
                    break;
                case DEBUG_ITEM_SUBWINDOW:
                case DEBUG_ITEM_SUBWINDOW_LINKED:
                    if (win->items[win->cursor].value == 0) {
                        Sound_PlaySE_800878D0(0x24);
                        Sound_PlaySE_800878D0(0x21);
                    } else {
                        s32 n;
                        s32 m;
                        h.x = win->x + win->w + 4;
                        h.y = win->y - 4;
                        h.items = (DebugMenuItem *)win->items[win->cursor].value;
                        n = DebugMenu_AddWindow_8007D338(&h);

                        if (win->items[win->cursor].flags == DEBUG_ITEM_SUBWINDOW_LINKED) {
                            h.x = win->x + 4;
                            h.y = win->y + win->h + 8;
                            h.items = D_800B22B0_linkedWindowItems;
                            D_800F5330_debugWindows[n].linkedWindow = m = DebugMenu_AddWindow_8007D338(&h);
                            D_800F5330_debugWindows[(s8) m].redraw = 1;
                            D_800F5330_debugWindows[D_800F5330_debugWindows[n].linkedWindow].shownValue =
                                D_800F5330_debugWindows[n].items->initValue;
                        }

                        if (win->items[win->cursor].cb != 0) {
                            win->items[win->cursor].cb(0);
                        }
                    }
                    break;
                default:
                    quit = 1;
                    break;
                }
            }

            if (D_800E53E0_pad.changed & D_800E53E0_pad.held & PAD_R2) {
                DebugMenu_WriteValue_8007D1E8(win->items[win->cursor].value, win->items[win->cursor].initValue,
                              win->items[win->cursor].type);
            }

            {
                s32 t;
                win->cursorX = win->x + win->textX - 0xE;
                win->cursorY = win->y + win->textY + win->cursor * 10;
                t = (((win->frame + 0x50) >> 1) << 12) / 360;
                t %= 1024;
                sv.vx = t;
                if (sv.vx > 0x200) {
                    sv.vx = 0x400 - t;
                }

                sv.vx = (sv.vx + 0xF00) % 0x1000;
                sv.vy = ((win->frame * 3) << 12) / 360 % 0x1000;
                sv.vz = 0;
                RotMatrixZYX(&sv, &m);
                m.t[0] = win->cursorX - 0xC0;
                m.t[1] = win->cursorY - 0x7E;
                m.t[2] = 0x180;
                vv.vx = vv.vy = vv.vz = win->cursorScale;
                ScaleMatrix(&m, &vv);
                Model_ProjectRigid_800161E0((struct GadgetModel *)D_800F4D10_itemModel2, &m, D_800E7DC0_projVerts);
                Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)D_800F4D10_itemModel2);
            }

            setlen(G4, 8);
            G4->code = GPU_CODE_POLY_G4;
            G4->x0 = win->cursorX + 0xA;
            G4->y0 = win->cursorY - 1;
            G4->x1 = win->cursorX - 0x20 + win->w;
            G4->y1 = win->cursorY - 1;
            G4->x2 = win->cursorX + 0xA;
            G4->y2 = win->cursorY + 9;
            G4->x3 = win->cursorX - 0x20 + win->w;
            G4->y3 = win->cursorY + 9;
            c = (win->frame & 0x7F) << 2;
            if (c >= 0x100) {
                c = 0x1FF - c;
            }

            d = c ^ 0xFF;
            q = (c << 16) | (d << 8);
            *(u32 *) &G4->r0 = q | 0x39000000;
            *(u32 *) &G4->r1 = c | (d << 16);
            *(u32 *) &G4->r2 = (c << 8) | d;
            *(u32 *) &G4->r3 = q;
            ADDP(0xFEF);
            D_800EC410_game.prim = G4 + 1;
            }
        }

        Ot_SkipEmptyRuns_8001F3C0(PTOI(u32, D_800EC410_game.db[D_800EC410_game.bufIdx].ot));
        DrawSync(0);
        VSync(0);
        PutDrawEnv(&D_800EC410_game.db[idx ^ 1].draw);
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        DrawOTag(D_800EC410_game.ot + 0xFFF);
    }

    D_800BF020_debugWindowCount = 0;
    D_800BF022_debugFocusWindow = 0;
    D_800EC410_game.debugText = saved;
    Pad_Update_80013254(0);
}

