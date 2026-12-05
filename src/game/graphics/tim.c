// tim.c: textures: uploading a list of TIM images (with the two 4-bit RLE unpackers) and the room's VRAM
// moves and texture animations, 0x80068D70-0x80069558, Tim_LoadList .. Vram_AnimateTextures in address
// order. One of the developers' original files, recovered from the link layout: nop padding closes its
// text on both sides (2 words after Player_SwimSound, 2 before Effects_Init at 0x80069560), and its rodata
// (D_800A5CB0_strTimCount ..) and bss (D_800B99B0_vramMoveList) start on 16-byte boundaries.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_LoadImage2
#define DECLARES_SetDrawMove
#include "ctx.h"
#include "game.h"
#include "libgpu.h"                     // RECT (MoveImage, SetDrawMove)
#include "roommodel.h"
#include "debug.h"
#include "mem.h"
#include "libc.h"

// Declared as returning void and taking rect as u32 * and p as void * (Sony's declaration in libgpu.h: int
// LoadImage2(RECT *rect, u32 *p)): the shipped code in this file needs it.
extern void LoadImage2(u32 *, void *);

// Declared as taking p as void * (Sony's declaration in libgpu.h: void SetDrawMove(DR_MOVE *p, RECT *rect, int x, int
// y)): the shipped code in this file needs it.
extern void SetDrawMove(void *, RECT *, s32, s32);

// An entry of the room's VRAM move list (D_800B99B0_vramMoveList).
typedef struct VramMoveEntry {
    u8 type;                            // entry type (1, 2, 3; 0 ends the list)
    u8 unk1;                            // type 1 is copied by Vram_MoveList only when 1, and per frame by Vram_AnimateTextures only when 0
    u8 unk2[2];
    u16 x;                              // VRAM x: copy source (Vram_MoveList types 1/2, Vram_AnimateTextures types 1/3); copy destination of Vram_AnimateTextures type 2
    u16 y;                              // VRAM y: copy source (Vram_MoveList types 1/2, Vram_AnimateTextures types 1/3); copy destination of Vram_AnimateTextures type 2
    u16 x2;                             // second VRAM x: copy destination (Vram_MoveList types 1/2, Vram_AnimateTextures types 1/3); scroll source of Vram_AnimateTextures type 2
    u16 y2;                             // second VRAM y: copy destination (Vram_MoveList types 1/2, Vram_AnimateTextures types 1/3); scroll source of Vram_AnimateTextures type 2
    u8 w;                               // rect width
    u8 h;                               // rect height (also the type-2 scroll period)
    u8 unkE;                            // per type: type 2 scroll direction (0 = reversed), type 1 frame phase
    u8 unkF;                            // per type: type 2 scroll speed (frame * unkF / 4), type 1 period in frames
} VramMoveEntry;

// The room's VRAM move list D_800B99B0_vramMoveList: a count and the entries.
typedef struct {
    s32 count;
    VramMoveEntry *ptr;
} VramMoveList;

u8 *Tim_UnpackRle4A_80068F6C(u8 *src, u32 size);
u8 *Tim_UnpackRle4B_8006901C(u8 *src, u32 size);

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    OtTag *tag;
} PacketCursor;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
char D_800A5CB0_strTimCount[] = "       %d TIMs\n";
char D_800A5CC0_strTimPmode[] = "Tim Pmode  %d\n";
VramMoveList D_800B99B0_vramMoveList;

// Uploads a list of TIM images (id 0x10; ids 0x10010 / 0x20010 have 4-bit RLE pixel data unpacked by
// Tim_UnpackRle4A / Tim_UnpackRle4B) to VRAM with LoadImage2 according to their pixel mode; an unknown mode
// prints "Tim Pmode" and exits. Callers: Load_HandleFile_80011970, Load_NowLoading_80011754, the boot overlay
// (Boot_ShowPadNotice) and the cutscene overlay (Cutscene_LoadSceneFiles).
void Tim_LoadList_80068D70(u32 *p) {
    s32 n = 0;
    u32 id;
    s32 sz;
    s32 sz2;
    void *q;

    for (;;) {
        id = *p;
        switch (id) {
        default:
            DebugText_Log_8008D144(PTOI(s32, D_800A5CB0_strTimCount), n);
            return;
        case 0x10:
            p++;
            n++;

            switch (*p & 0xF) {
            case 2:
                p++;
                LoadImage2(p + 1, p + 3);
                p += *p >> 2;
                DrawSync(0);
                continue;
            case 8:
            case 9:
                p++;
                LoadImage2(p + 1, p + 3);
                p += *p >> 2;
                DrawSync(0);
                LoadImage2(p + 1, p + 3);
                p += *p >> 2;
                DrawSync(0);
                continue;
            default:
                printf(D_800A5CC0_strTimPmode, *p);
                exit(1);
            }
            break;
        case 0x10010:
        case 0x20010:
            p++;
            n++;

            if ((*p & 0xF) == 8) {
                p++;
                LoadImage2(p + 1, p + 3);
                p += *p >> 2;
                DrawSync(0);
                sz = ((RECT *)(p + 1))->w * ((RECT *)(p + 1))->h;     // the block's image rectangle
                sz2 = sz * 2;

                if ((id >> 16) == 1)
                    q = Tim_UnpackRle4A_80068F6C((u8 *)(p + 3), sz2);
                else
                    q = Tim_UnpackRle4B_8006901C((u8 *)(p + 3), sz2);
                LoadImage2(p + 1, q);
                Mem_Sfree_8008C144(q);
                break;
            }

            // the error exit sits after the loop body; an inline printf/exit lands here instead.
            // Needed for the byte match
            goto err;
        }

        p += *p >> 2;
        DrawSync(0);
        continue;
    err:
        printf(D_800A5CC0_strTimPmode, *p);
        exit(1);
        return;
    }
}

// Unpacks 4-bit run-length data (each byte writes its high nibble count + 1 times, count = the low nibble) into a new Mem_Smalloc buffer of size bytes. Called by Tim_LoadList_80068D70.
u8 *Tim_UnpackRle4A_80068F6C(u8 *src, u32 size) {
    u8 *dst;
    u32 i;
    u32 j;
    u32 count;
    u32 val;
    u32 hi;
    u8 *p;
    u32 c;

    i = 0;
    dst = Mem_Smalloc_8008C17C(size);

    while ((i >> 1) < size) {
        count = *src & 0xF;
        val = *src >> 4;
        hi = val << 4;
        j = 0;

        do {
            p = dst + (i >> 1);
            c = *p;

            if (i & 1) {
                c &= 0xF0;
                c |= val;
            } else {
                c &= 0x0F;
                c |= hi;
            }

            *p = c;
            j++;
            i++;
        } while (count >= j);

        src++;
    }

    return dst;
}

// Unpacks a second 4-bit run-length format (a byte with equal nibbles starts a run of next + 2) into a new Mem_Smalloc buffer. Called by Tim_LoadList_80068D70.
u8 *Tim_UnpackRle4B_8006901C(u8 *src, u32 size) {
    u8 *dst;
    u32 i;
    u32 j;
    u32 hi;
    u32 lo;
    u8 *p;
    u32 c;

    i = 0;
    dst = Mem_Smalloc_8008C17C(size);

    while ((i >> 1) < size) {
        c = *src;
        hi = c >> 4;
        lo = c & 0xF;
        if (hi == lo) {
            src++;
            for (j = 0; j < (*src + 2); j++) {
                p = dst + (i >> 1);
                c = *p;

                if (i & 1) {
                    c &= 0xF0;
                    c |= hi;
                } else {
                    c &= 0xF;
                    c |= lo << 4;
                }

                *p = c;
                i++;
            }

            src++;
        } else {
            p = dst + (i >> 1);

            if (i & 1) {
                c = *p;
                i += 2;
                c &= 0xF0;
                c |= hi;
                *p = c;
                p++;
                c = *p;
                c &= 0xF;
                c |= lo << 4;
                *p = c;
            } else {
                *p = c;
                i += 2;
            }

            src++;
        }
    }

    return dst;
}

// Runs a list of VRAM rectangle copies (MoveImage: type 2 always, type 1 only when unk1 is 1) and keeps the list
// and its entry count in D_800B99B0_vramMoveList for Vram_AnimateTextures; room-file section type 32 via Room_Enter
// (also the level select overlay). NULL clears the list.
void Vram_MoveList_80069148(VramMoveEntry *p) {
    RECT rect;
    s32 type;
    s32 one;
    s32 two;

    if (p == 0) {
        D_800B99B0_vramMoveList.count = 0;
        D_800B99B0_vramMoveList.ptr = 0;
        return;
    }

    D_800B99B0_vramMoveList.ptr = p;

    while (p->type != 0) {
        type = p->type;
        // one/two in locals: hoists the type constants into saved registers; needed for the byte match
        one = 1;
        two = 2;
        if (type == one || type == two) {
            if (type != one || p->unk1 == type) {
                rect.x = p->x;
                rect.y = p->y;
                rect.w = p->w;
                rect.h = p->h;
                MoveImage(&rect, p->x2, p->y2);
            }
        }

        D_800B99B0_vramMoveList.count++;
        p++;
    }
}

// Walks the texture-animation list D_800B99B0_vramMoveList and links DrawMove (SetDrawMove) packets at ot[4095]: type 2
// scrolls a rect by frame * speed / 4, type 1 copies every unkF frames, type 3 copies from the current draw buffer's
// half (y + 0x100 for bufIdx 1). Callers: Game_InGame, the level select overlay (bns 027800) and Cutscene_PlayInGame (bns 000000).
void Vram_AnimateTextures_80069258(void) {
    RECT r;
    VramMoveEntry *e;
    PacketCursor prim;
    OtTag *ot;
    s32 frame;
    s32 off;
    OtTagBuf *buf;

    if (D_800B99B0_vramMoveList.count == 0) {
        return;
    }

    e = D_800B99B0_vramMoveList.ptr;
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    ot = &buf->ot[4095];
    prim.b = (u8 *)D_800EC410_game.prim;
    frame = D_800EC410_game.frame;

    for (; e->type != 0; e++) {
        switch (e->type) {
        case 2:
            off = ((frame * e->unkF) / 4) % e->h;

            if (e->unkE == 0) {
                off = e->h - off;
            }

            r.x = e->x2;
            r.y = e->y2 + off;
            r.w = e->w;
            r.h = e->h - off;
            SetDrawMove(prim.b, &r, e->x, e->y);
            prim.tag->addr = ot->addr;
            ot->addr = PTOI(u32, prim.b);
            prim.b += sizeof(DR_MOVE);

            if (off != 0) {
                r.y = e->y2;
                r.h = off;
                SetDrawMove(prim.b, &r, e->x, e->y + e->h - off);
                prim.tag->addr = ot->addr;
                ot->addr = PTOI(u32, prim.b);
                prim.b += sizeof(DR_MOVE);
            }
            break;
        case 1:
            if (e->unk1 != 0) break;

            if ((frame + e->unkE) % e->unkF != 0) break;
            r.x = e->x;
            r.y = e->y;
            r.w = e->w;
            r.h = e->h;
            SetDrawMove(prim.b, &r, e->x2, e->y2);
            prim.tag->addr = ot->addr;
            ot->addr = PTOI(u32, prim.b);
            prim.b += sizeof(DR_MOVE);
            break;
        case 3:
            off = (D_800EC410_game.bufIdx != 0) << 8;
            r.x = e->x;
            r.y = e->y + off;
            r.w = e->w;
            r.h = e->h;
            SetDrawMove(prim.b, &r, e->x2, e->y2);
            prim.tag->addr = ot->addr;
            ot->addr = PTOI(u32, prim.b);
            prim.b += sizeof(DR_MOVE);
            break;
        }
    }

    D_800EC410_game.prim = prim.b;
}
