// cutscene_text.c: the cutscene text (subtitles), the CD read helpers and the TV-scanline command,
// 0x8013A910-0x8013B3F8, Cutscene_LoadText_8013A910 .. Cutscene_CmdTvScanlines_8013AFC0 in address order (11
// functions). One of the developers' original files, recovered from the link layout: 2 nop words of padding after
// Cutscene_DrawRing_8013A6F4 end the object before it; 2 nop words pad it out to a 16-byte boundary, ending the
// object. Every object starts 16-aligned here, so only 7 of its function starts could begin
// an object unseen (16-aligned, no padding before them); none of them shows anything either way, so it is one file
// as far as the layout shows. The file name is ours: no string in the overlay names a source file. One setting
// builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Text_NextGlyph_8008DE48
#define DECLARES_StoreImage
#define DECLARES_LoadImage
#define DECLARES_CdControl
#define DECLARES_CdReadyCallback
#define DECLARES_CdGetSector
#define DECLARES_SetDrawMove
#include "ctx.h"
#include "cutscene.h"
#include "tag24.h"
#include "game.h"
#include "libgpu.h"
#include "scanline.h"
#include "hud.h"
#include "libetc.h"

// Declared as returning s32 and taking s as s32 (the definition returns u8 * and takes u8 *): the shipped code in
// this file needs it.
s32 Text_NextGlyph_8008DE48(s32 s, u16 *out);

// Declared as returning void and taking p as u16 * (Sony's declaration in libgpu.h: int StoreImage(RECT *rect, u32
// *p)): the shipped code in this file needs it.
extern void StoreImage(RECT *, u16 *);

// Declared as returning void and taking p as u16 * (Sony's declaration in libgpu.h: int LoadImage(RECT *rect, u32 *p)):
// the shipped code in this file needs it.
extern void LoadImage(RECT *arg0, u16 *arg1);

// Declared as taking com as s32, param as void * and result as s32 (Sony's declaration in libcd.h: int CdControl(u8
// com, u8 *param, u8 *result)): the shipped code in this file needs it.
extern s32 CdControl(s32 arg0, void *arg1, s32 arg2);

// Declared as returning s32 and taking func as void * (Sony's declaration in libcd.h: CdlCB CdReadyCallback(CdlCB
// func)): the shipped code in this file needs it.
extern s32 CdReadyCallback(void *arg0);

// Declared as returning void and taking madr as s32 (Sony's declaration in libcd.h: int CdGetSector(void *madr, int
// size)): the shipped code in this file needs it.
extern void CdGetSector(s32, s32);

// Declared as taking p as void * (Sony's declaration in libgpu.h: void SetDrawMove(DR_MOVE *p, RECT *rect, int x, int
// y)): the shipped code in this file needs it.
extern void SetDrawMove(void *, RECT *, s32, s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_8013C780_textIdx = 0;
s32 D_8013C784_textCount = 0;
CutTextEntry *D_8013C7C8_textEntries = 0;
RECT D_8013C770_textClutRect = { 448, 502, 16, 2 };
u16 D_8013C788_savedTextClut[32] = { 0 };
s32 D_8013C7D0_cdReadBusy = 0;
s32 D_8013C7E0_cdReadSectors = 0;
s32 D_8013C7E4_cdReadDst = 0;
s32 D_8013C7E8_cdReadLastSize = 0;
s32 D_8013C7EC_savedReadyCallback = 0;
s32 D_8013C7F0_jitterTimer = 90;

#define ABS(x) ((x) < 0 ? -(x) : (x))

static inline u16 rnd(void) {
    D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
    return D_800AE9D0_rand1 >> 8;
}

static inline void addp(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

s32 Cutscene_FindText_8013AD08(u32 id);
void Cutscene_DrawString_8013ADB0(s32 str, s32 color);
void Cutscene_CdReadCallback_8013AF00(u8 intr);

void Cutscene_LoadText_8013A910(s32 *data) {
    RECT r;
    u16 clut[32];
    s32 i, j;
    u8 *text;
    u8 cnt;
    s32 n = data[0];

    D_8013C7C8_textEntries = (CutTextEntry *)(data + 1);
    D_8013C780_textIdx = 0;
    D_8013C784_textCount = n;
    for (i = 0; i < D_8013C784_textCount; i++) {
        cnt = 1;
        text = (u8 *)data + D_8013C7C8_textEntries[i].off;

        for (j = 0; j < D_8013C7C8_textEntries[i].count; j++) {
            if (text[j] == 0xD && j > 0 && text[j - 1] >= 0x10) {
                text[j] = 0;
                cnt++;
            }
        }

        D_8013C7C8_textEntries[i].count = cnt;
    }

    r = D_8013C770_textClutRect;
    StoreImage(&r, D_8013C788_savedTextClut);

    for (i = 0; i < 32; i++) {
        if (i == 0 || i == 4 || i == 8 || i == 12 || i == 16 || i == 17 || i == 18 || i == 19) {
            clut[i] = 0;
        } else {
            clut[i] = 0x421;
        }
    }

    LoadImage(&r, clut);
    DrawSync(0);
}

void Cutscene_RestoreTextClut_8013AAE0(void) {
    RECT rect;

    rect = D_8013C770_textClutRect;
    LoadImage(&rect, D_8013C788_savedTextClut);
    DrawSync(0);
}

void Cutscene_ClearWords_8013AB38(s32 *dst, s32 size) {
    s32 *p;
    s32 n;
    s32 i;

    p = dst;
    n = size >> 2;
    i = 0;

    if (n > 0) {
        do {
            *p = 0;
            i += 1;
            p += 1;
        } while (i < n);
    }
}

// The dispatcher passes the packet pointer as id, so the u16 [from, to] range test in Cutscene_FindText never matches and no text is drawn as shipped.
void Cutscene_CmdDrawText_8013AB60(u32 id) {
    u8 *s;
    u8 *base;
    u8 *text;
    s32 n;
    s32 w, max, y;
    s32 i, j, k;
    s32 idx;
    idx = D_8013C780_textIdx;
    base = (u8 *)D_8013C7C8_textEntries;
    n = ((CutTextEntry *)base)[idx].count;
    text = base + (((CutTextEntry *)base)[idx].off - 4);

    D_8013C780_textIdx = Cutscene_FindText_8013AD08(id);
    if (D_8013C780_textIdx < 0) {
        return;
    }

    max = i = 0;

    if (n != 0) {
    s = text;
    do {
        w = Text_WidthUntil_8008DF48(s, 0);

        while (*s != 0) {
            s++;
        }

        s++;

        if (max < w) {
            max = w;
        }
    } while (++i < n);
    }

    max = (0x180 - max) >> 1;

    for (k = 0; k < 2; k++) {
        j = 0;
        y = 0xBE;

        for (i = 0; i < n; i++) {
            Text_SetPos_8008DE90((max + k), (y + k));
            Cutscene_DrawString_8013ADB0(PTOI(s32, (text + j)), k ? 0x1F6 : 0x1F0);

            while (text[j] != 0) {
                j++;
            }

            j++;
            Text_DrawGlyph_8008DAB0(0xD, 0, 0);
            y += 0x12;
        }
    }
}

s32 Cutscene_FindText_8013AD08(u32 id) {
    s32 i;
    s32 n;
    CutTextEntry *p;

    if (D_8013C784_textCount > 0) {
        i = 0;
        n = D_8013C784_textCount;
        p = D_8013C7C8_textEntries;
        do {
            if ((id >= p->from) && (id <= p->to)) {
                return i;
            }

            i++;
            p++;
        } while (i < n);
    }

    return -1;
}

s32 Cutscene_CountLineBreaks_8013AD74(u8 *str) {
    s32 n;
    u8 *p;
    u8 c;

    n = 0;
    p = str + 1;

    if (*str != 0) {
        do {
            c = *p;
            if (c == 0xD) {
                n += 1;
            }

            p += 1;
        } while (c != 0);
    }

    return n;
}

void Cutscene_DrawString_8013ADB0(s32 str, s32 color) {
    u16 glyph;

    while (1) {
        str = Text_NextGlyph_8008DE48(str, &glyph);

        if (glyph == 0) {
            break;
        }

        Text_DrawGlyph_8008DAB0(glyph, color, 0);
    }
}

// Starts reading file (its pos; size = bytes to read) to dst.
void Cutscene_CdReadStart_8013AE10(s32 dst, CdlFILE *file) {
    s32 mode;

    while ((*(volatile s32 *)&D_8013C7D0_cdReadBusy) != 0) {
    }

    D_8013C7D0_cdReadBusy = 1;
    D_8013C7E0_cdReadSectors = (u32) (file->size + 0x7FF) >> 11;
    D_8013C7E8_cdReadLastSize = (file->size & 0x7FF) ? file->size - ((D_8013C7E0_cdReadSectors - 1) << 11) : 0;
    D_8013C7E4_cdReadDst = dst;
    mode = 0x80;
    do {
    } while (CdControl(CdlSetmode, &mode, 0) == 0);

    VSync(3);

    do {
    } while (CdControl(CdlReadN, file, 0) == 0);

    D_8013C7EC_savedReadyCallback = CdReadyCallback(&Cutscene_CdReadCallback_8013AF00);
}

s32 Cutscene_CdReadBusy_8013AEF0(void) {
    return D_8013C7D0_cdReadBusy;
}

void Cutscene_CdReadCallback_8013AF00(u8 intr) {
    if (intr == 1) {
        if (D_8013C7E0_cdReadSectors != 1) {
            CdGetSector(D_8013C7E4_cdReadDst, 0x200);
            D_8013C7E4_cdReadDst += 0x800;
        } else {
            CdGetSector(D_8013C7E4_cdReadDst, D_8013C7E8_cdReadLastSize);
            D_8013C7E4_cdReadDst += D_8013C7E8_cdReadLastSize * 4;
        }

        D_8013C7E0_cdReadSectors -= 1;
        if (D_8013C7E0_cdReadSectors == 0) {
            CdReadyCallback((void *)D_8013C7EC_savedReadyCallback);
            D_8013C7D0_cdReadBusy = 0;
        }
    }
}

void Cutscene_CmdTvScanlines_8013AFC0(void) {
    RECT r;
    u8 *p;
    u32 *ot;
    s32 yoff, c, i, j, d, y;
    s32 t, lim, off;
    s32 amp;

    p = (u8 *)D_800EC410_game.prim;
    yoff = (D_800EC410_game.bufIdx != 0) << 8;
    r.x = 0;
    r.y = yoff + 0xFE;
    r.w = 0x180;
    r.h = 1;
    ot = D_800EC410_game.ot;
    SetDrawMove(p, &r, 0, yoff + 0xFF);
    addp(ot, p);
    p += sizeof(DR_MOVE);
    c = 0x104 - D_800EC410_game.frame % 300;

    for (i = 1; i < 0x100; i += 2) {
        d = c - i;
        if (d < 0) {
            d = -d;
        }

        if (d < 26) {
            ((ScanlineG2 *)p)->c0.w = 0x202020;
            ((ScanlineG2 *)p)->c1 = 0x101010;
        } else {
            ((ScanlineG2 *)p)->c0.w = 0x101010;
            ((ScanlineG2 *)p)->c1 = 0x202020;
        }

        ((ScanlineG2 *)p)->len = 4;
        ((ScanlineG2 *)p)->c0.b[3] = 0x52;
        ((ScanlineG2 *)p)->x0 = 0;
        ((ScanlineG2 *)p)->y0 = i;
        ((ScanlineG2 *)p)->x1 = 0x180;
        ((ScanlineG2 *)p)->y1 = i;
        addp(ot, p);
        p += sizeof(ScanlineG2);
        setDrawTPage(p, 0, 1, getTPage(0, 2, 0, 0));
        addp(ot, p);
        p += sizeof(ScanlineMode);
    }

    D_800EC410_game.prim = p;
    t = D_8013C7F0_jitterTimer;
    D_8013C7F0_jitterTimer = t - 1;

    if (t >= 11) {
        lim = 0;
        amp = 4;
    } else {
        lim = 10;
        amp = 4;

        if (t <= 0) {
            D_8013C7F0_jitterTimer = (rnd() % 200) + 20;
        }
    }

    y = (D_800EC410_game.bufIdx != 0) << 8;
    for (j = 0; j < 0x100; j += 2, y += 2) {
        if ((rnd() % 100) <= lim) {
            off = rnd() % amp + amp / 2;
            if (off < 0) {
                r.x = -off;
                r.y = (yoff + 0xFF);
                r.w = off + 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, y);
                addp(ot, p);
                p += sizeof(DR_MOVE);
                r.x = 0;
                r.y = y;
                r.w = 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, (yoff + 0xFF));
                addp(ot, p);
                p += sizeof(DR_MOVE);
            }

            if (off > 0) {
                r.x = 0;
                r.y = (yoff + 0xFF);
                r.w = 0x180 - off;
                r.h = 1;
                SetDrawMove(p, &r, off, y);
                addp(ot, p);
                p += sizeof(DR_MOVE);
                r.x = 0;
                r.y = y;
                r.w = 0x180;
                r.h = 1;
                SetDrawMove(p, &r, 0, (yoff + 0xFF));
                addp(ot, p);
                p += sizeof(DR_MOVE);
            }
        }
    }

    D_800EC410_game.prim = p;
}
