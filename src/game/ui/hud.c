// hud.c: the in-game HUD (Hud_Draw and the panels it draws: the background tiles, cookies, the debug bars,
// the room's fade textures, the pad debug graphs, the monkey, lives and rank icons, digits, numbers and the
// clock, the energy chip counter, the freeze gauge, and the radar's monkey info), with Player_Damage and
// Player_AddCookies, 0x8005E120-0x800607D4, Hud_Draw .. Radar_DrawMonkeyInfo in address order. One of the
// developers' original files, recovered from the link layout: nop padding closes the text on both sides (3
// words after Hud_DebugBar, 3 before Player_Update at 0x800607E0); its rodata (from
// D_800A5AE0_fadeTexDstRect) ends in 12 bytes of padding before jtbl_800A5B20, and its data (from
// D_800B02C0_cookiePos to the radar labels) and bss (D_800B9990_fadeTexRects) are its own.
// Less certain: four 16-aligned function starts inside it
// (Player_Damage and Hud_DrawMonkeyIcons among them, where the name family changes) have no data on either
// side to rule a hidden boundary in or out. The file name is ours, from the Hud_ prefix; no string names it.
// One setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float (the loop-invariant hoisting pin) with
// GNU as (tools/data/compiler_assignments.json).
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_StageClock_GetFreeze_8005DD64
#define DECLARES_StoreImage
#define DECLARES_LoadImage
#define DECLARES_D_800EC310_playerStateFlags
#include "ctx.h"
#include "hud.h"
#include "game.h"
#include "roomgrid.h"
#include "gte_extra.h"
#include "tag24.h"
#include "libgpu.h"
#include "player.h"
#include "pad.h"
#include "monkey.h"
#include "sound.h"
#include "mem.h"
#include "roommodel.h"
#include "card.h"
#include "camera.h"

// Declared as returning s32 (the definition returns short): the shipped code in this file needs it.
s32 StageClock_GetFreeze_8005DD64(void);

// Declared as returning void and taking p as u16 * (Sony's declaration in libgpu.h: int StoreImage(RECT *rect, u32
// *p)): the shipped code in this file needs it.
extern void StoreImage(RECT *rect, u16 *buf);

// Declared as returning void and taking p as u16 * (Sony's declaration in libgpu.h: int LoadImage(RECT *rect, u32 *p)):
// the shipped code in this file needs it.
extern void LoadImage(RECT *rect, u16 *buf);

#ifndef APE_NATIVE
// Declared as `s32 D_800EC310_playerStateFlags[]` (player.h declares `s32 D_800EC310_playerStateFlags`): the shipped
// code in this file needs it.
extern s32 D_800EC310_playerStateFlags[];
#endif

// The plain TILE, POLY_F4, SPRT and SPRT_8 primitives and the draw-mode primitive (DR_TPAGE) are libgpu.h's;
// the packets below keep the game's own views (a draw-mode word in front, colours or coordinates as words).

// A draw-mode word followed by a SPRT, with the colour as one word.
typedef struct {
    u8 tag[3], len;
    u32 mode;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x, y;
    u8 u, v;
    u16 clut, w, h;
} ModeSprt;

// A cookie icon's screen position (D_800B02C0_cookiePos).
typedef struct {
    s8 x, y;
} CookiePos;

// A draw-mode word followed by a POLY_G4.
typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    u8 r1, g1, b1, pad1;
    s16 x1, y1;
    u8 r2, g2, b2, pad2;
    s16 x2, y2;
    u8 r3, g3, b3, pad3;
    s16 x3, y3;
} ModePolyG4;

// A draw-mode word followed by a POLY_F4.
typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    s16 x0, y0;
    s16 x1, y1;
    s16 x2, y2;
    s16 x3, y3;
} ModePolyF4;

// A draw-mode word followed by a SPRT, with position and size as words.
typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    u32 xy;
    u16 uv, clut;
    u32 wh;
} ModeSprtXY;

// A draw-mode word followed by a SPRT, with the colour and the uv/clut as words.
typedef struct {
    u8 tag[3], len;
    u32 mode;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x, y;
    u32 uvclut;
    u16 w, h;
} ModeSprtUVClut;

// 24 bytes: Hud_DrawNumber's x is a pointer to one, so that x++ steps 24 pixels.
typedef struct XStep24 {
    s32 unk00;
    s32 unk04;
    s32 unk08;
    s32 unk0C;
    s32 unk10;
    s32 unk14;
} XStep24;

// A draw-mode word followed by a SPRT, with the uv/clut as one word.
typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    u32 uvc;
    s16 w, h;
} ModeSprtUVC;

// A LINE_F3 primitive.
typedef struct {
    u8 tag[3], len;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    u32 xy0, xy1, xy2;
    u32 term;
} LineF3;

// A POLY_G4 primitive as words.
typedef struct {
    u8 tag[3], len;
    u32 c0;
    u32 xy0;
    u32 c1;
    u32 xy1;
    u32 c2;
    u32 xy2;
    u32 c3;
    u32 xy3;
} PolyG4Words;

// A SPRT primitive with the colour as one word.
typedef struct {
    u8 tag[3], len;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x, y;
    u8 u, v;
    u16 clut;
    u16 w, h;
} SprtColor;

// A draw-mode word followed by a SPRT, with position and size as words and uv, clut split.
typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    u32 xy;
    u8 u, v;
    u16 clut;
    u32 wh;
} ModeSprtXYWH;

void Room_DrawFadeTextures_8005EAE0(s32 n);
extern void BuzzAttack_DrawMinimap_8013D424(s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
CookiePos D_800B02C0_cookiePos[] = {
    { 18, 54 }, { 26, 43 }, { 36, 33 }, { 48, 26 }, { 61, 22 }, { 0 }, { -20, -17 }, { -14, -11 }, { -8, -5 },
    { -2, 0 }, { 2, 5 }, { 6, 7 }, { 6, 5 }, { 2, 0 }, { 0 }, { 0 },
};
RECT D_800A5AE0_fadeTexDstRect = { 576, 256, 16, 128 };
RECT D_800B9990_fadeTexRects[4];
RECT D_800A5AE8_fadeTexMoveRect = { 0, 0, 16, 128 };
#ifndef APE_NATIVE
extern u8 D_800F4E72_hudChipPending;
#endif
s8 D_800B02E0_itemCountDropY[] = { -20, -10, 0, 5, 10, 15, 20, 25, 30, 25, 23, 25, 30, 26, 30, 26, 30, 0, 0, 0 };
VECTOR D_800A5AF0_itemCountModelScale = { 1024, 1024, 1024, 0 };
extern u8 D_800F4DE0_itemModel15[];
SVECTOR D_800A5B00_freezeGaugeModelPos = { 152, 57, 328, 0 };
VECTOR D_800A5B08_freezeGaugeModelScale = { 512, 512, 512, 0 };
char D_800B02F4_strLive[] = "\033\030%\024";
char D_800B02FC_strSpeed[] = "\"?443";
char D_800B0304_strAttack[] = "\020CC02:";
char D_800B030C_strAlert[] = "\020;4AC";
char D_800B0314_strMonkeyLevel[] = "\034>=:4H\377;4E4;\377j";

// Data other files use too (declared in their headers), defined in the file that owns it.

// Link primitive p in front of OT entry ot (include/tag24.h); the M variants take the OT entry, or both, as a
// memory operand, which is what the original code of each site reproduces under.
static inline void addp(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpOtM(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

// The same link as addpOtM. Hud_DrawMonkeyIcons links its two icon branches through different copies: asm
// statements from one inline function carry the same source line, and the jump optimizer then merges the
// two branch tails, which the original does not.
static inline void addpOtM2(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpBothM(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

// The u, v and CLUT word of HUD digit d (0-9) in the font page.
static inline u32 UVC(s32 d) { u32 uc, vv; vv = (d / 4 * 16 + 0xA0) << 8; uc = ((d % 4) * 8 + 0x50) | 0x7C770000; return vv | uc; }

// ---- HUD and cookies -----------------------------------------------------

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    DR_TPAGE *tpage;
    LineF3 *lineF3;
    PolyG4Words *polyG4Words;
    SPRT *sprt;
    SPRT_8 *sprt8;
} PacketCursor;

// Besides the HUD it first draws two full-width background tiles at OT 0xFFF, coloured from the room
// header (c1C above, c18 below a split set by the view matrix).
void Hud_Draw_8005E120(void) {
    RoomFileHdr *env;
    TILE *p;
    s32 a;
    s32 r;
    s32 b;
    s32 k;

    k = D_800EC410_game.transitionReq.b;
    env = D_800EC410_game.roomHeader;

    if (k == TRANSITION_RESPAWN || k == TRANSITION_LEVEL_SELECT || k == TRANSITION_GAME_OVER) {
        return;
    }

    a = 0x80 - D_800E798E_viewMatrixM21 / 16;
    b = (a < 0) ? 0 : (a >= 0x100 ? 0xFF : a);
    a = b;
    p = (TILE *)D_800EC410_game.prim;
    gte_ldirv(0x1000, 0, 0);
    gte_ldrgb(&env->bgTopColour);
    p->x0 = 0;
    p->y0 = 0;
    gte_cc_b();
    p->w = 0x200;
    p->h = a;
    gte_strgb(&p->r0);
    setlen(p, 3);
    p->code = GPU_CODE_TILE;
    addp(&D_800EC410_game.ot[0xFFF], p);
    p++;
    gte_ldirv(0x1000, 0, 0);
    gte_ldrgb(&env->bgBottomColour);
    p->x0 = 0;
    p->y0 = a;
    gte_cc_b();
    p->h = 0x100 - a;
    p->w = 0x200;
    gte_strgb(&p->r0);
    setlen(p, 3);
    p->code = GPU_CODE_TILE;
    addp(&D_800EC410_game.ot[0xFFF], p);
    p++;
    D_800EC410_game.prim = p;

    if (Cutscene_IsActive_8009B880() != CUTSCENEREQ_NONE) {
        return;
    }

    switch (D_800EC410_game.stage) {
    case STAGE_TIME_STATION:
    case STAGE_TRAINING:
        Hud_DrawGadgets_800816F8();
        break;
    default:
        if (D_800E69C8_camRadarView == 1) {
            break;
        }

        if (Stage_IsTimed_80097758() != 0) {
            Hud_DrawClockIcon_8005FCC4(0x90, 0x20, D_800EC410_game.stageClock);
            Hud_DrawTime_8005F9A8(0xA0, 0x20, D_800EC410_game.stageClock);
            r = StageClock_GetFreeze_8005DD64();
            if (r != 0) {
                Hud_DrawFreezeGauge_8005FFF4(r);
            }
        }

        if (D_800F4E70_hudPanels.flags & HUD_COOKIES) {
            Hud_DrawCookies_8005E4D8();
        }

        if (D_800F4E70_hudPanels.flags & HUD_GADGETS) {
            Hud_DrawGadgets_800816F8();
        }
        break;
    }

    if (D_800F4E70_hudPanels.flags & HUD_LIVES) {
        Hud_DrawLivesPanel_80095770();
    }

    if ((D_800F4E70_hudPanels.flags & HUD_HINTS) && D_800E69C8_camRadarView != 1) {
        Hud_DrawButtonHints_80046BE4();
    }

    if (D_800F4E70_hudPanels.flags & HUD_MONKEYS) {
        Hud_DrawMonkeyPanel_8009537C();
    }

    if (D_800F4E70_hudPanels.flags & HUD_CHIPS) {
        Hud_DrawChipCounter_80095A04();
    }

    if (D_800EC410_game.stage == STAGE_BUZZ_ATTACK_1) {
        BuzzAttack_DrawMinimap_8013D424(0);
    } else if (D_800EC410_game.stage == STAGE_BUZZ_ATTACK_2) {
        BuzzAttack_DrawMinimap_8013D424(1);
    }

    if (env->fadeTex != 0) {
        Room_DrawFadeTextures_8005EAE0(0);
    }
}

void Hud_ShowCookies_8005E45C(s32 mode) {
    switch (mode) {
    case 0:
        D_800F4E70_hudPanels.unk1C = 0;
        break;
    case 1:
        if (D_800F4E70_hudPanels.flags & HUD_COOKIES) {
            if (D_800F4E70_hudPanels.unk1C >= 0x15) {
                D_800F4E70_hudPanels.unk1C = 0x14;
            }
        } else {
            D_800F4E70_hudPanels.unk1C = 0;
        }
        break;
    }

    D_800F4E70_hudPanels.flags |= HUD_COOKIES;
}

// The cookie (health) display: one 32x32 cookie per point of the halfword
// D_800EC388_playerCookies at positions D_800B02C0_cookiePos[i], plus a 0x47 x 0x3F frame sprite at (0x18, 0x26).
// D_800EC388_playerCookies is the value the damage routine Player_Damage_8005E720 subtracts from.
void Hud_DrawCookies_8005E4D8(void) {
    s32 i;
    ModeSprt *p = (ModeSprt *)D_800EC410_game.prim;
    u32 *ot = &D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;

    for (i = D_800EC388_playerCookies - 1; i >= 0; i--) {
        p->len = 5;
        p->mode = _get_mode(0, 1, getTPage(0, 0, 960, 0));
        p->color.b[3] = 0x67;
        p->clut = 0x367F;
        p->x = D_800B02C0_cookiePos[i].x;
        p->y = D_800B02C0_cookiePos[i].y;
        p->w = 32;
        p->h = 32;
        p->u = 0xE0;
        p->v = 0x60;
        addPrim24m(ot, p);
        p++;
    }

    p->len = 5;
    p->color.b[3] = 0x67;
    p->u = 0x80;
    p->v = 0x40;
    p->w = 0x47;
    p->h = 0x3F;
    p->x = 0x18;
    p->y = 0x26;
    p->mode = _get_mode(0, 1, getTPage(0, 0, 640, 256));
    p->clut = 0x7A2B;
    addPrim24m(ot, p);
    p++;
    D_800EC410_game.prim = p;
}

// Debug bar at (10, 0x28), 8 px tall, (8 - n) * 32 long for the low nibble n of the player's stateFlags (D_800EC310_playerStateFlags = player +0x70; none when n is 0), green at the left, its right end redder the longer it is. Nothing in the game calls it; redirecting Countdown_Draw's call to it drew the bar in the running game.
void Hud_DebugStateBar_8005E624(void) {
    ModePolyG4 *p = (ModePolyG4 *)D_800EC410_game.prim;
    s32 k;
    u32 *ot;

    p->len = 9;
    p->code = (GPU_CODE_POLY_G4 | GPU_CODE_SEMI_TRANS);
    p->mode = _get_mode(0, 1, getTPage(0, 0, 0, 0));
#ifdef APE_NATIVE
    k = D_800EC310_playerStateFlags & 0xF;
#else
    k = D_800EC310_playerStateFlags[0] & 0xF;
#endif
    if (k != 0)
        k = 8 - k;
    p->x0 = 10;
    p->y0 = 0x28;
    p->x1 = k * 32 + 10;
    p->y1 = 0x28;
    p->y2 = 0x30;
    p->x3 = k * 32 + 10;
    p->g0 = 0xFF;
    p->g2 = 0xFF;
    p->x2 = 10;
    p->y3 = 0x30;
    p->r0 = 0;
    p->b0 = 0;
    p->r2 = 0;
    p->b2 = 0;
    p->r1 = k * 30;
    p->g1 = ~(k * 30);
    p->b1 = 0;
    p->r3 = k * 30;
    p->g3 = ~(k * 30);
    p->b3 = 0;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    addpOtM(ot, p);
    p++;
    D_800EC410_game.prim = p;
}

// ---- Player damage and cookies -------------------------------------------

// Takes `n` cookies from Spike (the halfword D_800EC388_playerCookies). Traced on an enemy hit
// in the running game, and PlayerAct_Land calls it
// with 1 for fall damage.
void Player_Damage_8005E720(s32 n) {
    s32 left;

    if ((n != 0) && (D_800EC410_game.stage != STAGE_TRAINING) && (D_800EC410_game.stage != STAGE_TIME_STATION)) {
        left = D_800EC2A0_player.cookies - n;
        if (left >= 0) {
            D_800EC2A0_player.cookies = left;
        } else {
            D_800EC2A0_player.cookies = 0;
        }

        Hud_ShowCookies_8005E45C(1);
        D_800F4E70_hudPanels.lastDamage = n;
        D_800F4E70_hudPanels.unk16 = 0xC;
        D_800EC2A0_player.hurtTimer = 0x3C;
        D_800EC2A0_player.hurtLatch = 1;
    }
}

void Player_AddCookies_8005E7C4(s32 n) {
    s32 total;

    total = D_800EC2A0_player.cookies + n;
    Hud_ShowCookies_8005E45C(1);

    if (total < 6) {
        D_800EC2A0_player.cookies = total;
        return;
    }

    D_800EC2A0_player.cookies = 5;
}

// ---- Room fade textures --------------------------------------------------

// Room_Enter (header fadeTex +0x2A set): StoreImages the rect, LoadImages it unchanged to D_800A5AE0_fadeTexDstRect (0x240,0x100, slot 0) and 7 copies faded i/8 (i = 1..7) toward the header's colour (bytes 0x24-0x26) to slots 1-7 at x 0x240+ (pixels of value 0 stay unchanged), keeping the rect in D_800B9990_fadeTexRects[idx]; Room_DrawFadeTextures uses them.
void Room_BuildFadeTextures_8005E81C(RECT *rect, s32 idx, RoomColour col) {
    RECT dstRect;
    u16 *src;
    u16 *dst;
    s32 i;
    s32 j;
    u16 c;
    s32 r;
    s32 g;
    s32 b;
    s32 a;
    s32 nr;
    s32 ng;
    s32 nb;
    s32 cr;
    s32 cg;
    s32 cb;

    dstRect = D_800A5AE0_fadeTexDstRect;
    src = (u16 *)Mem_Smalloc_8008C17C(0x1000);
    dst = (u16 *)Mem_Smalloc_8008C17C(0x1000);
    StoreImage(rect, src);
    cr = col.r;
    cg = col.g;
    cb = col.b;
    D_800B9990_fadeTexRects[idx] = *rect;
    DrawSync(0);
    LoadImage(&dstRect, src);

    for (i = 1; i < 8; i++) {
        for (j = 0; j < rect->w * rect->h; j++) {
            c = src[j];
            a = c >> 15;
            r = (c & 0x1F) << 3;
            g = (c >> 2) & 0xF8;
            b = (c >> 7) & 0xF8;

            if (c != 0) {
                nr = r + (cr - r) * i / 8;
                ng = g + (cg - g) * i / 8;
                nb = b + (cb - b) * i / 8;
                nr = (nr < 0) ? 0 : ((nr > 255) ? 255 : nr);
                ng = (ng < 0) ? 0 : ((ng > 255) ? 255 : ng);
                nb = (nb < 0) ? 0 : ((nb > 255) ? 255 : nb);
            } else {
                nr = r;
                ng = g;
                nb = b;
            }

            dst[j] = (a << 15) | ((nb & 0xF8) << 7) | ((ng & 0xF8) << 2) | (((u32) nr & 0xF8) >> 3);
        }

        dstRect.x = (i % 4) * 16 + 0x240;
        dstRect.y = (i / 4) * 128 + 0x100;
        LoadImage(&dstRect, dst);
        DrawSync(0);
    }

    Mem_Sfree_8008C144(src);
    Mem_Sfree_8008C144(dst);
}

// Queues 8 DrawMove primitives that copy the fade textures of Room_BuildFadeTextures_8005E81C back over rect n's own VRAM
// position (D_800B9990_fadeTexRects[n]): the most faded copy (slot 7) at ot[4095], then slots 0-6 (0 = unfaded) at OT
// depths spread from the header's fadeDepthStart (+0x30) to fadeDepthEnd (+0x32), capped at 0x1000. Called by Hud_Draw
// (n = 0) when the header's fadeTex (+0x2A) is set.
void Room_DrawFadeTextures_8005EAE0(s32 n) {
    DR_MOVE *p = (DR_MOVE *)D_800EC410_game.prim;
    RECT r = D_800A5AE8_fadeTexMoveRect;
    u32 a = D_800EC410_game.roomHeader->fadeDepthStart;
    u32 b = D_800EC410_game.roomHeader->fadeDepthEnd;
    s32 i;
    u32 k;
    u32 v;
    s32 t;
    OtBuf *bufs;
    OtBuf *buf;
    u32 *ot;

    r.x = 0x270;
    r.y = (n << 5) + 0x180;
    SetDrawMove(p, &r, D_800B9990_fadeTexRects[n].x, D_800B9990_fadeTexRects[n].y);
    buf = (OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    ot = &buf->ot[4095];
    addp(ot, p);
    p++;

    for (i = 0; i < 7; i++) {
        r.x = (i % 4) * 16 + 0x240;
        t = (i / 4) * 128 + 0x100;
        r.y = (n << 5) + t;
        SetDrawMove(p, &r, D_800B9990_fadeTexRects[n].x, D_800B9990_fadeTexRects[n].y);
        v = (s32)(i * (b - a)) / 6 + a;
        k = 0x1000;

        if (v < 0x1001)
            k = v;
        bufs = (OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        addp((u8 *)bufs + (k << 2), p);
        p++;
    }

    D_800EC414_gamePrim = p;
}

// ---- Pad debug graphs ----------------------------------------------------

void Pad_DebugGraph_8005ECCC(void) {
    s32 i;
    s32 j0, j1, j2;
    s32 x;
    POLY_F4 *p = (POLY_F4 *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    s32 pos = D_800E53E0_pad.head;

    for (i = 0; i < 38; i++) {
        x = i * 10;
        j0 = (pos - i + 40) % 40;
        j1 = (j0 + 39) % 40;
        j2 = (j1 + 39) % 40;
        setlen(p, 5);
        p->code = GPU_CODE_POLY_F4;
        p->r0 = 0;
        p->g0 = 0;
        p->b0 = 0xFF;
        p->x0 = 0x154 - x;
        p->y0 = 0x78;
        p->x1 = 0x154 - x;
        p->y1 = 0x78 - (D_800E53E0_pad.samples[j1].b[1] / 2 - D_800E53E0_pad.samples[j2].b[1] / 2);
        p->x2 = 0x15E - x;
        p->y2 = 0x78;
        p->x3 = 0x15E - x;
        p->y3 = 0x78 - (D_800E53E0_pad.samples[j0].b[1] / 2 - D_800E53E0_pad.samples[j1].b[1] / 2);
        { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }
        p++;
        setlen(p, 5);
        p->code = GPU_CODE_POLY_F4;
        p->r0 = 0xFF;
        p->g0 = 0;
        p->b0 = 0;
        p->x0 = 0x154 - x;
        p->y0 = 0x78;
        p->x1 = 0x154 - x;
        p->y1 = 0x78 - D_800E53E0_pad.samples[j1].b[1] / 2;
        p->x2 = 0x15E - x;
        p->y2 = 0x78;
        p->x3 = 0x15E - x;
        p->y3 = 0x78 - D_800E53E0_pad.samples[j0].b[1] / 2;
        { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }
        p++;
    }

    D_800EC410_game.prim = p;
}

#define QUAD(X, Y, R) { \
    setlen(p, 5); p->code = 0x28; p->r0 = R; p->g0 = 0; p->b0 = 0; \
    p->x0 = X; p->y0 = Y; p->x1 = X + 3; p->y1 = Y; \
    p->x2 = X; p->y2 = Y + 3; p->x3 = X + 3; p->y3 = Y + 3; \
    addpOtM(ot, p); p++; }

void Pad_DebugSticks_8005EF58(void) {
    POLY_F4 *p;
    u32 *ot;
    s8 *e;
    s32 x0, y0, x1, y1;
    s32 v;
    s32 g, b;

    p = (POLY_F4 *)D_800EC410_game.prim;
    x0 = D_800E53E0_pad.samples[D_800E53E0_pad.head].b[2];
    x1 = D_800E53E0_pad.samples[D_800E53E0_pad.head].b[0];
    y0 = -D_800E53E0_pad.samples[D_800E53E0_pad.head].b[3];
    y1 = -D_800E53E0_pad.samples[D_800E53E0_pad.head].b[1];
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    x0 /= 8;
    y0 /= 8;
    x1 /= 8;
    y1 /= 8;
    v = D_800E53E0_pad.rightTurn / 128;
    v = (v < -0x7F) ? -0x7F : ((v >= 0x80) ? 0x7F : v);
    if (v > 0) {
        g = v * 2;
        b = 0;
    } else {
        g = 0;
        b = -v * 2;
    }

    QUAD(x0 + 0xD7, y0 + 0x19, 0xFF);
    QUAD(x1 + 0xFB, y1 + 0x19, 0xFF);

    e = D_800E53E0_pad.samples[(D_800E53E0_pad.head + 0x27) % 40].b;
    x0 = e[2];
    x1 = e[0];
    y0 = -e[3];
    y1 = -e[1];
    x0 /= 8;
    y0 /= 8;
    x1 /= 8;
    y1 /= 8;
    QUAD(x0 + 0xD7, y0 + 0x19, 0x80);
    QUAD(x1 + 0xFB, y1 + 0x19, 0x80);

    ((ModePolyF4 *)p)->len = 6;
    ((ModePolyF4 *)p)->mode = _get_mode(0, 1, getTPage(0, 0, 0, 0));
    ((ModePolyF4 *)p)->code = (GPU_CODE_POLY_F4 | GPU_CODE_SEMI_TRANS);
    ((ModePolyF4 *)p)->r = 0;
    ((ModePolyF4 *)p)->g = 0xFF;
    ((ModePolyF4 *)p)->b = 0xFF;
    ((ModePolyF4 *)p)->x0 = 0xC8;
    ((ModePolyF4 *)p)->y0 = 0xA;
    ((ModePolyF4 *)p)->x1 = 0xE8;
    ((ModePolyF4 *)p)->y1 = 0xA;
    ((ModePolyF4 *)p)->x2 = 0xC8;
    ((ModePolyF4 *)p)->y2 = 0x2A;
    ((ModePolyF4 *)p)->x3 = 0xE8;
    ((ModePolyF4 *)p)->y3 = 0x2A;
    addpOtM(ot, p);
    p = (POLY_F4 *)((ModePolyF4 *)p + 1);
    ((ModePolyF4 *)p)->len = 6;
    ((ModePolyF4 *)p)->mode = _get_mode(0, 1, getTPage(0, 0, 0, 0));
    ((ModePolyF4 *)p)->code = (GPU_CODE_POLY_F4 | GPU_CODE_SEMI_TRANS);
    ((ModePolyF4 *)p)->r = 0;
    ((ModePolyF4 *)p)->g = g;
    ((ModePolyF4 *)p)->b = b;
    ((ModePolyF4 *)p)->x0 = 0xEC;
    ((ModePolyF4 *)p)->y0 = 0xA;
    ((ModePolyF4 *)p)->x1 = 0x10C;
    ((ModePolyF4 *)p)->y1 = 0xA;
    ((ModePolyF4 *)p)->x2 = 0xEC;
    ((ModePolyF4 *)p)->y2 = 0x2A;
    ((ModePolyF4 *)p)->x3 = 0x10C;
    ((ModePolyF4 *)p)->y3 = 0x2A;
    addpOtM(ot, p);
    p = (POLY_F4 *)((ModePolyF4 *)p + 1);
    D_800EC414_gamePrim = p;
}

#undef QUAD

// ---- Icons, digits and counters ------------------------------------------

// Row of monkey heads at the bottom right (seen in the running game): D_800EC410_game+0x8190
// (monkeysToCatch) icons, the first +0x816E (monkeysCaught) drawn with a different sprite. Levels
// 0x11 and 0x16..0x1E draw a single blinking icon instead unless clearStatus is 2. Nothing is drawn
// with clearStatus 1, with no monkeys to catch, or in level 0x1E with clearStatus 2.
void Hud_DrawMonkeyIcons_8005F310(s32 x, s32 y) {
    PacketCursor p;
    u32 *ot;
    s32 step;
    u8 w;
    s32 i;
    u8 v;

    p.sprt = (SPRT *)D_800EC410_game.prim;
    ot = &D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;

    if (D_800EC410_game.clearStatus == CLEAR_STATUS_CLEARED) {
        return;
    }

    if (D_800EC410_game.monkeysToCatch == 0) {
        return;
    }

    if (D_800EC410_game.clearStatus == CLEAR_STATUS_COMPLETED && D_800EC410_game.stage == STAGE_FINAL_GET) {
        return;
    }

    if ((D_800EC410_game.stage == STAGE_TRICK_CASTLE || (u16)(D_800EC410_game.stage - STAGE_TV_TOWER) < 9) && D_800EC410_game.clearStatus != CLEAR_STATUS_COMPLETED) {
        setlen(p.sprt, 4);
        p.sprt->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p.sprt->x0 = x;
        p.sprt->y0 = y;
        v = 0xA0;

        if (D_800EC410_game.frame % 10 >= 6) {
            v = 0x80;
        }

        p.sprt->u0 = 0xE0;
        p.sprt->clut = 0x37FF;
        p.sprt->v0 = v;
        p.sprt->w = 0x20;
        p.sprt->h = 0x20;
        addpOtM(ot, p.sprt);
        p.sprt++;
    } else {
        step = 200 / D_800EC410_game.monkeysToCatch;
        if (step > 32) {
            step = 32;
        }

        for (i = 0; i < D_800EC410_game.monkeysToCatch; i++) {
            if (i < D_800EC410_game.monkeysCaught) {
                setlen(p.sprt, 4);
                p.sprt->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
                p.sprt->x0 = x;
                p.sprt->y0 = y;
                w = 0x60;

                if (D_800EC410_game.frame % 10 >= 6) {
                    w = 0x40;
                }

                p.sprt->v0 = w;
                p.sprt->u0 = 0x80;
                p.sprt->clut = 0x3A3F;
                p.sprt->w = 0x20;
                p.sprt->h = 0x20;
                addpOtM(ot, p.sprt);
                p.sprt++;
            } else {
                setlen(p.sprt, 4);
                p.sprt->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
                p.sprt->x0 = x;
                p.sprt->y0 = y;
                w = 0x60;

                if (D_800EC410_game.frame % 10 >= 6) {
                    w = 0x40;
                }

                p.sprt->v0 = w;
                p.sprt->u0 = 0xA0;
                p.sprt->clut = 0x3A7F;
                p.sprt->w = 0x20;
                p.sprt->h = 0x20;
                addpOtM2(ot, p.sprt);
                p.sprt++;
            }

            x -= step;
        }
    }

    setDrawTPage(p.tpage, 0, 1, getTPage(0, 0, 960, 0));
    addpOtM(ot, p.sprt);
    p.sprt = (SPRT *)(p.tpage + 1);
    D_800EC414_gamePrim = p.sprt;
}

// 32x32 icon of the lives counter; both callers, Hud_DrawLivesPanel and
// the pause screen (Pause_Run), draw Hud_DrawDigit(-1) and
// Hud_DrawNumber(lives - 1) beside it.
void Hud_DrawLivesIcon_8005F62C(s32 x, s32 y) {
    Game *g = &D_800EC410_game;
    ModeSprt *p = (ModeSprt *)g->prim;
#ifdef APE_NATIVE
    u32 *ot = &D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;
#else
    u32 *ot = &D_800EC410_game.db[0].otTerm + D_800EC410_game.bufIdx * (sizeof(DrawBuffer) / 4);
#endif

    p->len = 5;
    p->color.b[3] = 0x67;
    p->v = 0x60;
    p->u = 0xC0;
    p->clut = 0x3AFF;
    p->w = 32;
    p->h = 32;
    p->x = x;
    p->mode = _get_mode(0, 1, getTPage(0, 2, 960, 0));
    p->y = y;
    addp(ot, p);
    p++;
    D_800EC410_game.prim = p;
}

void Hud_DrawRankIcon_8005F6BC(s32 x, s32 y, u32 v, s16 *arr) {
    s32 n = 0;
    ModeSprtXY *p = (ModeSprtXY *)D_800EC410_game.prim;
    u32 *ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].ot[0x1000];

    if (arr[0] >= v)
        n = 0x1F5;

    if (arr[1] >= v)
        n--;

    if (arr[2] >= v)
        n--;
    if (n != 0) {
        p->clut = (n << 6) | 0x37;
        p->mode = _get_mode(0, 1, getTPage(0, 1, 832, 256));
        p->len = 5;
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->xy = (y << 16) | x;
        p->wh = 0x200010;
        p->uv = 0xE090;
        addpBothM(ot, p);
        p++;
        D_800EC410_game.prim = p;
    }
}

// One 24x24 HUD digit at (x, y); -1 draws cell 10, which the lives panel puts before the count (the "x" of "x4", seen in game).
void Hud_DrawDigit_8005F7A0(s32 x, s32 y, s32 digit) {
    u32 u, v;
    ModeSprtUVClut *p = (ModeSprtUVClut *)D_800EC410_game.prim;
    u32 *ot = &D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;

    if (digit == -1)
        digit = 10;
    else
        digit = (digit + 9) % 10;
    p->len = 5;
    p->color.b[3] = 0x67;
    p->w = 24;
    p->h = 24;
    p->mode = _get_mode(0, 1, getTPage(0, 0, 832, 256));
    p->x = x;
    p->y = y;
    v = ((digit / 3) * 24 + 160) << 8;
    u = (digit % 3) * 24;
    u |= 0x7C370000;
    p->uvclut = v | u;
    addPrim24(ot, p);
    p++;
    D_800EC410_game.prim = p;
}

// Draws a number (up to 4 digits, no leading zeros) with Hud_DrawDigit.
// x is a screen x, typed as a pointer to a 24-byte struct so that x++ steps 24 pixels.
void Hud_DrawNumber_8005F8AC(XStep24 *x, s32 y, s32 value) {
    s32 div;

    div = 1000;
    do {
        if ((value >= div) || (div == 1)) {
            Hud_DrawDigit_8005F7A0(PTOI(s32, x), y, value / div);
            x++;
        }

        value = value % div;
        div = div / 10;
    } while (div > 0);
}

// Draws time `t` as MM'SS"CC. `t` counts PAL frames (1/50 s): minutes t/3000,
// seconds t/50 % 60, hundredths t % 50 * 2; -1 draws --'--"-- (the pause STATUS
// page shows that for a level with no best time).
void Hud_DrawTime_8005F9A8(s32 x, s32 y, u32 t) {
    ModeSprtUVC *p = (ModeSprtUVC *)D_800EC410_game.prim;
    u32 *ot = &D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;
    s32 i;
    s32 a, d0, d1, d2;

    for (i = 0; i < 3; i++) {
        switch (i) {
        case 0:
            a = t / 3000;
            d2 = 10;
            d0 = a / 10;
            d1 = a % 10;
            break;
        case 1:
            a = t / 50 % 60;
            d2 = 11;
            d0 = a / 10;
            d1 = a % 10;
            break;
        case 2:
            a = t % 50 * 2;
            d2 = 0;
            d0 = a / 10;
            d1 = a % 10;
            break;
        }

        if (t == -1) {
            d1 = d0 = 12;
        }

        p->len = 5;
        p->mode = _get_mode(0, 1, getTPage(0, 2, 832, 256));
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->x0 = x;
        p->y0 = y;
        p->w = 8;
        p->h = 0x10;
        p->uvc = UVC(d0);
        addpOtM(ot, p);
        p++;
        x += 8;
        p->len = 5;
        p->mode = _get_mode(0, 1, getTPage(0, 2, 832, 256));
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->x0 = x;
        p->y0 = y;
        p->w = 8;
        p->h = 0x10;
        p->uvc = UVC(d1);
        addpOtM(ot, p);
        p++;
        x += 8;

        if (d2 != 0) {
            p->len = 5;
            p->mode = _get_mode(0, 1, getTPage(0, 2, 832, 256));
            p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
            p->x0 = x;
            p->y0 = y;
            p->w = 8;
            p->h = 0x10;
            p->uvc = UVC(d2);
            addpOtM(ot, p);
            p++;
            x += 8;
        }
    }

    D_800EC414_gamePrim = p;
}

// Animated 16x16 alarm-clock icon (frame >> 3 picks one of 8 cells) that
// Hud_Draw and Pause_Run draw next to the stage clock (Hud_DrawTime) in timed
// stages (seen in game).
void Hud_DrawClockIcon_8005FCC4(s32 x, s32 y, s32 frame) {
    ModeSprt *p = (ModeSprt *)D_800EC410_game.prim;
    u32 *ot = &D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm;

    frame >>= 3;
    p->len = 5;
    p->color.b[3] = 0x65;
    p->x = x;
    p->mode = _get_mode(0, 1, getTPage(0, 0, 832, 256));
    p->y = y;
    p->u = (frame % 4) * 16 + 80;
    p->v = ((frame % 8) / 4) * 16 - 32;
    p->w = 16;
    p->h = 16;
    p->clut = 0x7CB7;
    addPrim24(ot, p);
    p++;
    D_800EC410_game.prim = p;
}

// Counter of Game.energyChips (Item_Collect items 3/5 add 1/5), ticking up one per 3 frames from D_800F4E70_hudPanels.chipPending with SE 0x7A, plus the spinning model D_800F4DE0_itemModel15; returns 1 after 0x5B frames. Hud_DrawChipCounter_80095A04, Pause_Run.
s32 Hud_DrawChipCount_8005FDA0(void) {
    SVECTOR pos;
    SVECTOR drawRot;
    SVECTOR rot;
    VECTOR scale;
    s32 timer;
    s32 sec;
    s32 tens;
    s32 now;
    s32 base;
    s32 y0;
    s32 y1;

    timer = D_800F4E70_hudPanels.chipTimer;

    if (D_800F4E70_hudPanels.chipPending != 0) {
        D_800F4E70_hudPanels.chipTickDelay--;
        if (D_800F4E70_hudPanels.chipTickDelay == 0) {
            D_800F4E70_hudPanels.chipTickDelay = 3;
            D_800F4E70_hudPanels.chipPending--;
            if (D_800F4E70_hudPanels.chipPending != 0) {
                Sound_PlaySE_800878D0(0x7A);
            }
        }
    }

    now = D_800EC410_game.energyChips;
    base = D_800F4E72_hudChipPending - 0x64;
    sec = (now - base) % 100;

    if (timer >= 0x5B) {
        return 1;
    }

    if (timer >= 0x51) {
        y0 = 0x1E - ((timer - 0x50) * 4);
        y1 = y0;
    } else if (timer >= 0xF) {
        y0 = 0x1E;
        y1 = y0;
    } else {
        y0 = D_800B02E0_itemCountDropY[timer + 2];
        y1 = D_800B02E0_itemCountDropY[timer];
    }

    tens = sec / 10;
    timer++;
    Hud_DrawDigit_8005F7A0(0xA6, y0 + 8, tens);
    Hud_DrawDigit_8005F7A0(0xBA, y1 + 8, sec - (tens * 10));

    memset(&pos, 0, 8);
    pos.vx = 0x96;
    pos.vy = y0 + 0x16;
    pos.vz = 0x148;
    memset(&rot, 0, 8);
    *(s32 *)0x1F8003C8 = SCREEN_DRAW_ENV_MAP;
    rot.vy = D_800EC410_game.frame << 5;
    drawRot = rot;
    scale = D_800A5AF0_itemCountModelScale;
    Model_DrawScreen_800207D4((struct GadgetModel *)D_800F4DE0_itemModel15, &pos, &drawRot, &scale);
    D_800F4E70_hudPanels.chipTimer = timer;
    return 0;
}

// Stage-clock freeze gauge: bar of t * 42 / 60 (max 96, yellow when full) plus the spinning model D_800F4DE0_itemModel15; t = StageClock_GetFreeze_8005DD64(). Hud_Draw and Pause_Run, timed stages only.
void Hud_DrawFreezeGauge_8005FFF4(s32 t) {
    SVECTOR a;
    SVECTOR b;
    SVECTOR c;
    VECTOR d;
    PacketCursor l;
    s32 v;
    s32 x;
    u32 col;
    u32 p0, p1;
    u32 *ot;

    v = (t * 42) / 60;
    l.lineF3 = (LineF3 *)D_800EC410_game.prim;
    ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].ot[4096];

    if (v > 96) {
        v = 96;
        col = 0xFFFF;
    } else {
        col = 0xFF;
    }

    x = v + 0xA0;
    p0 = x | 0x340000;
    l.lineF3->color.w = col | 0x808080;
    l.lineF3->len = 5;
    setcode(l.lineF3, GPU_CODE_LINE_F3);
    l.lineF3->term = 0x55555555;
    l.lineF3->xy0 = 0x3C00A0;
    l.lineF3->xy1 = 0x3400A0;
    l.lineF3->xy2 = p0;
    addpOtM(ot, l.lineF3);
    l.lineF3++;
    l.lineF3->color.w = col & 0x7F7F;
    p1 = x | 0x3C0000;
    l.lineF3->len = 5;
    setcode(l.lineF3, GPU_CODE_LINE_F3);
    l.lineF3->term = 0x55555555;
    l.lineF3->xy0 = 0x3C00A0;
    l.lineF3->xy1 = p1;
    l.lineF3->xy2 = p0;
    addpOtM(ot, l.lineF3);
    l.lineF3++;
    l.polyG4Words->c0 = col | 0x202020;
    l.polyG4Words->c1 = col | 0x101010;
    l.polyG4Words->c2 = col | 0x101010;
    l.lineF3->len = 8;
    l.polyG4Words->c3 = col;
    l.lineF3->xy0 = 0x3400A0;
    l.polyG4Words->xy1 = p0;
    l.polyG4Words->xy2 = 0x3C00A0;
    l.polyG4Words->xy3 = p1;
    setcode(l.lineF3, GPU_CODE_POLY_G4);
    addpOtM(ot, l.lineF3);
    l.lineF3 = (LineF3 *)(l.polyG4Words + 1);
    D_800EC410_game.prim = l.lineF3;
    a = D_800A5B00_freezeGaugeModelPos;
    memset(&c, 0, 8);
    *(s32 *)0x1F8003C8 = SCREEN_DRAW_ENV_MAP;
    c.vy = D_800EC410_game.frame << 6;
    b = c;
    d = D_800A5B08_freezeGaugeModelScale;
    Model_DrawScreen_800207D4((struct GadgetModel *)D_800F4DE0_itemModel15, &a, &b, &d);
}

// ---- Radar monkey info ---------------------------------------------------

void Radar_DrawStatPips_80060244(s32 kind, s32 n) {
    s32 i;
    s32 x = 0x128;
    s32 clut;
    s32 y;
    SprtColor *p = (SprtColor *)D_800EC410_game.prim;
    u32 *ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].ot[0x1000];

    y = kind * 16 + 32;

    if (kind == 0)
        clut = 0x796B;
    else if (kind == 1)
        clut = 0x792B;
    else
        clut = 0x79AB;

    for (i = 0; i < 5; i++, x += 8) {
        if (i < n)
            p->color.w = 0x808080;
        else
            p->color.w = 0x101010;
        p->len = 4;
        setcode(p, GPU_CODE_SPRT);
        p->x = x;
        p->y = y;
        p->w = 8;
        p->h = 16;
        p->clut = clut;
        p->u = 0x98;
        p->v = 0xA0;
        addpBothM(ot, p);
        p++;
    }

    D_800EC410_game.prim = p;
}

void Radar_DrawFrame_80060354(s32 x, s32 y, s32 w, s32 h) {
    s32 i, j;
    s32 u, v;
    PacketCursor p;
    u32 *ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].ot[0x1000];

    p.sprt8 = (SPRT_8 *)D_800EC410_game.prim;

    for (j = 0; j < h; j += 8) {
        for (i = 0; i < w; i += 8) {
            setlen(p.sprt8, 3);
            p.sprt8->code = (GPU_CODE_SPRT_8 | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
            p.sprt8->x0 = x + i;
            p.sprt8->y0 = y + j;
            p.sprt8->clut = 0x77AB;

            if (i == 0)
                u = 0x80;
            else if (i + 8 >= w)
                u = 0x90;
            else
                u = 0x88;
            p.sprt8->u0 = u;

            if (j == 0)
                v = 0xA0;
            else if (j + 8 >= h)
                v = 0xB0;
            else
                v = 0xA8;
            p.sprt8->v0 = v;
            addPrim24m(ot, p.sprt8);
            p.sprt8++;
        }
    }

    setDrawTPage(p.tpage, 0, 1, getTPage(0, 2, 640, 256));
    addPrim24m(ot, p.sprt8);
    p.sprt8 = (SPRT_8 *)(p.tpage + 1);
    D_800EC410_game.prim = p.sprt8;
}

void Radar_DrawMonkeyInfo_80060468(Monkey *a) {
    MonParams *r;
    ModeSprtXYWH *p;
    u32 *ot;
    char *s;
    s16 n;
    s32 d;
    s32 v;
    s32 h;
    s32 t;

    if (a == 0) {
        return;
    }

    SetUnreadGlobal_80082310(0);
    r = &D_800B4DB0_monParams[a->id];
    Font_DrawString_8008231C((u8 *)D_800B02F4_strLive, 0x38, 0x18, 2);
    Font_DrawString_8008231C((u8 *)r->radarName, 0x20, 0x30, 2);
    n = r->radarStats / 1000;
    d = (s16)(n % 10);
    s = D_800B0314_strMonkeyLevel;
    while (*s != 0) {
        s++;
    }

    if (d < 6) {
        s[-1] = d + 0x6A;
    } else {
        s[-1] = d + 0x74;
    }

    Font_DrawString_8008231C((u8 *)D_800B0314_strMonkeyLevel, 0xC4 - Font_StringWidth_800822C4((u8 *)D_800B0314_strMonkeyLevel), 0x40, 2);
    Font_DrawString_8008231C((u8 *)D_800B02FC_strSpeed, 0xE0, 0x20, 2);
    Font_DrawString_8008231C((u8 *)D_800B0304_strAttack, 0xE0, 0x30, 2);
    Font_DrawString_8008231C((u8 *)D_800B030C_strAlert, 0xE0, 0x40, 2);
    Font_DrawString_8008231C((u8 *)r->radarText, (0x180 - Font_StringWidth_800822C4((u8 *)r->radarText)) / 2, 0xC8, 2);

    p = (ModeSprtXYWH *)D_800EC410_game.prim;
    ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].ot[4096];
    p->len = 5;
    p->mode = _get_mode(0, 1, getTPage(0, 1, 640, 256));
    p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
    p->wh = 0x180018;
    p->xy = 0x100020;
    p->u = (D_800EC410_game.frame & 0x10) ? 0 : 0x18;
    p->v = 0xA8;
    p->clut = 0x75EB;
    addPrim24(ot, p);
    p++;
    D_800EC410_game.prim = p;

    v = r->radarStats;
    h = v / 100;
    Radar_DrawStatPips_80060244(0, h % 10);
    t = v / 10;
    Radar_DrawStatPips_80060244(1, t - h * 10);
    Radar_DrawStatPips_80060244(2, v - t * 10);
    Radar_DrawFrame_80060354(0x1C, 0x14, Font_StringWidth_800822C4((u8 *)D_800B02F4_strLive) + 0x20, 0x18);
    Radar_DrawFrame_80060354(0x1C, 0x2C, 0xB0, 0x28);
    Radar_DrawFrame_80060354(0xDC, 0x1C, 0x80, 0x38);
    Radar_DrawFrame_80060354(0x1C, 0xC4, 0x140, 0x18);
}
