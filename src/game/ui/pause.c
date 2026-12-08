// pause.c: the pause screen (the cheat input, opening it, the ring of four buttons, the background blur,
// Pause_Run with its gadget select and exit prompts), the gadget and ammo HUD it shares with the game screen
// (the oxygen meter, the slingshot ammo, the gadget buttons), the window, label and cursor drawing, the font
// strings, and the status screens, 0x8007F460-0x80082E08, Pause_ResetCheat .. Pause_HubStatusScreen in
// address order. One of the developers' original files, recovered from the link layout: nop padding closes
// the text at its end (2 words before Pause_OptionsInit at 0x80082E10). Its start leaves no padding in .text
// (the debug menu ends on a 16-byte boundary by chance) and comes from the data: its rodata starts with the
// 16-aligned jump table jtbl_800A61B0 after 8 bytes of padding, and its data with the 16-aligned
// D_800B2300_cheatCodes after 72 bytes of padding (a less certain start, and one 16-aligned function start inside it
// has no data on either side). The file name is ours,
// from the Pause_ prefix; no string names it. One setting builds the whole file: GCC 2.8.1 -O2 -G0
// -mhard-float (the loop-invariant hoisting pin) with GNU as (tools/data/compiler_assignments.json).
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Save_CurrentScore_80098168
#define DECLARES_StageClock_GetFreeze_8005DD64
#define DECLARES_SetDrawTPage
#define DECLARES_D_800F5284_gadgetsOwned
#include "ctx.h"
#include "pad.h"
#include "player.h"
#include "game.h"
#include "hud.h"
#include "gadget.h"
#include "tag24.h"
#include "libgpu.h"
#include "sound.h"
#include "cd.h"
#include "roommodel.h"
#include "matrix.h"
#include "mem.h"
#include "card.h"
#include "libgte.h"
#include "libetc.h"
#include "libc.h"
#include "debug.h"
#include "camera.h"
#include "collision.h"

// Declared as returning s32 (the definition returns void): the shipped code in this file needs it.
s32 Save_CurrentScore_80098168(void);

// Declared as returning s32 (the definition returns short): the shipped code in this file needs it.
s32 StageClock_GetFreeze_8005DD64(void);

// Declared as taking p as void * (Sony's declaration in libgpu.h: void SetDrawTPage(DR_TPAGE *p, int dfe, int dtd, int
// tpage)): the shipped code in this file needs it.
extern void SetDrawTPage(void *, s32, s32, s32);

// Declared as `u32 D_800F5284_gadgetsOwned[]` (gadget.h declares `u32 D_800F5284_gadgetsOwned`): the shipped code in
// this file needs it.
extern u32 D_800F5284_gadgetsOwned[];

//  OFX/OFY (control regs 24/25) written from general registers already shifted
#ifndef APE_NATIVE
// by the caller -- local, gte_extra.h style
#define gte_ldOFXY( r0, r1 ) __asm__ volatile ( \
        "ctc2   %0, $24;"                        \
        "ctc2   %1, $25"                         \
        :                                        \
        : "r"( r0 ), "r"( r1 ) )
#define gte_ldOFX(r0) __asm__ volatile ("ctc2 %0, $24" : : "r"(r0))
#define gte_ldOFY(r0) __asm__ volatile ("ctc2 %0, $25" : : "r"(r0))
#endif

// The glyph of time digit d in the status screens' font.
#define DIG(d) (((d) < 6) ? (d) + 0x6A : (d) + 0x74)

// The pause screen D_800BF034_pause.
typedef struct PauseState {
    s8 state; // pause screen, see Pause_Run_8007FAB0
    s8 toGadgets; // open straight into gadget select
    s16 timer;
} PauseState;

// The scratchpad (0x1F800000) as Pause_DrawRingButton reads it: Model_DrawScreen_800207D4's draw mode word.
typedef struct {
    s32 pad[242];
    s32 drawMode;                       // Model_DrawScreen mode (SCREEN_DRAW_*; DIM for a disabled button)
} ScratchDrawMode;

// The background blur D_800BF038_pauseBlur.
typedef struct {
    s32 done;                           // 1 once the blur reached row 1; Pause_BlurStep then does nothing
    s32 row;                            // last row reached; the blur counts it down from 0xFF to 1, rows row..row-4 per frame (the end row is blurred again next frame)
} PauseBlur;

// One tap of the blur filter (D_800B27D0_pauseBlurTaps).
typedef struct {
    s16 off;
    s16 shift;
} BlurTap;

// A draw-mode word followed by a SPRT.
typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    s16 x, y;
    u8 u, v;
    u16 clut;
    s16 w, h;
} ModeSprt;

// A gadget's help text lines (D_800B2678_gadgetHelp).
typedef struct {
    u8 *s[5];
} GadgetHelp;

// A POLY_F4 primitive.
typedef struct {
    u8 tag[3], len;
    u32 color;
    s16 x0, y0;
    s16 x1, y1;
    s16 x2, y2;
    s16 x3, y3;
} PolyF4;

// A draw-mode word followed by a SPRT, with uv as one halfword and the size as one word.
typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    s16 x, y;
    u16 uv;
    u16 clut;
    u32 wh;
} ModeSprtUV;

// A gadget icon's uv and CLUT (D_800B2334_gadgetIcons).
typedef struct {
    u8 u, v;
    u16 clut;
} GadgetIcon;

// A pause-screen label (D_800B2724_pauseLabels): position, text position and sprite.
typedef struct {
    s16 x;
    s16 y;
    s16 tx;
    s16 ty;
    u32 uvclut;                         // the label sprite's u0/v0/clut word
} PauseLabel;

// A SPRT primitive as words.
typedef struct {
    u8 tag[3], len;
    u32 rgbc;
    u32 xy;
    u32 uvclut;
    u32 wh;
} SprtWords;

// The plain SPRT_8, SPRT_16 and SPRT primitives and the draw-tpage primitive (DR_TPAGE) are libgpu.h's.

// A SPRT_8 / SPRT_16 primitive with the uv/clut as one word.
typedef struct {
    u8 tag[3], len;
    u8 r, g, b, code;
    s16 x, y;
    u32 uvclut;
} Sprt8UVClut;

void Gadget_ReplaceOnButtons_800811D8(s32 from, s8 to);
ModeSprt *Hud_DrawTwoDigits_80081A7C(s32 x, s32 y, s32 n, ModeSprt *p);
void Pause_SetLabelLayout_80081C30(s32 layout);
s32 Pause_ButtonEnabled_800820C4(s32 button);
void Pause_StatusScreen_8008242C(void);
void Pause_DrawWobbleModel_800829C0(s32 x, s32 y);
void Pause_HubStatusScreen_80082ACC(void);
extern void SetPriority(u8 *, s32, s32);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_800BF030_cheatHistory;
s32 D_800B2300_cheatCodes[] = { 303196037, 875845750, -2107555261, 1966507109, 826431096 };
PauseState D_800BF034_pause;
extern PauseState D_800BF034_pause;
extern s16 D_800BF036_pauseTimer;
extern u8 D_800F4D60_itemModel7[];
PauseBlur D_800BF038_pauseBlur;
extern s32 D_800BF03C_pauseBlurRow;
BlurTap D_800B27D0_pauseBlurTaps[] = {
    { -385, 0 }, { -384, 1 }, { -383, 0 }, { -1, 1 }, { 0, 2 }, { 1, 1 }, { 383, 0 }, { 384, 1 }, { 385, 0 },
};
extern GadgetHelp D_800B2678_gadgetHelp[];
u8 D_800B2754_exitStagePrompt[] = {
    20, 71, 56, 67, 255, 67, 55, 56, 66, 255, 66, 67, 48, 54, 52, 127, 0, 0, 0, 0,
};
u8 D_800B2768_strEmpty[] = "";
u8 D_800B276C_yesLabel[] = { 40, 52, 66, 0 };
u8 D_800B2770_noLabel[] = { 29, 62, 0, 0 };
u8 D_800B2774_returnLabel[] = { 10, 9, 33, 52, 67, 68, 65, 61, 0, 0, 0, 0 };
u8 D_800B2794_retryLabel[] = { 33, 52, 67, 65, 72, 0, 0, 0 };
u8 D_800A61C4_strPacketFlow[] = "packet fllow!!\n";
u32 D_800B27F4_slingAmmoIconUVs[] = { 0x742B40E0, 0x74AB40F0, 0x752B50E0 };
extern s16 D_800F527C_ammoPanelIn;
// centre of each gadget button slot (the 32x32 button sprites are drawn at x - 0x10, y - 0x10)
Vec2s D_800B2314_hudGadgetPos[] = {
    { 312, 40 }, { 286, 56 }, { 338, 56 }, { 312, 72 }, { 269, 32 }, { 240, 61 }, { 298, 61 }, { 269, 90 },
};
GadgetIcon D_800B2334_gadgetIcons[14] = {
    { 224, 96, 0x723B }, { 192, 96, 0x703B }, { 192, 128, 0x72FB }, { 128, 96, 0x71FB }, { 160, 96, 0x70FB },
    { 224, 128, 0x71BB }, { 128, 128, 0x72BB }, { 160, 128, 0x727B }, { 224, 96, 0x723B }, { 128, 160, 0x713B },
    { 0, 0, 0x782B }, { 64, 0, 0x762B }, { 0, 64, 0x776B }, { 64, 64, 0x772B },
};
// The help lines of D_800B2678_gadgetHelp, in the game font: one string per line, each to its 0 (the zeros after one
// are padding).
u8 D_800B236C_stunClubHelpName[] = { 34, 67, 68, 61, 255, 18, 59, 68, 49, 0 };
u8 D_800B2378_stunClubHelpLine1[] = {
    18, 59, 68, 49, 255, 72, 62, 68, 65, 255, 52, 61, 52, 60, 56, 52, 66, 255, 48, 61, 51, 255, 66, 67, 68, 61, 255,
    67, 55, 52, 255, 60, 62, 61, 58, 52, 72, 66, 172, 0,
};
u8 D_800B23A0_stunClubHelpLine2[] = {
    34, 70, 56, 61, 54, 255, 67, 55, 52, 255, 18, 59, 68, 49, 255, 48, 65, 62, 68, 61, 51, 255, 53, 62, 65, 255, 48,
    255, 109, 122, 106, 255, 48, 67, 67, 48, 50, 58, 126, 0,
};
u8 D_800B23C8[] = { 0 };
u8 D_800B23CC[] = { 0 };
u8 D_800B23D0_timeNetHelpName[] = { 35, 56, 60, 52, 255, 29, 52, 67, 0 };
u8 D_800B23DC_timeNetHelpLine1[] = {
    40, 62, 68, 255, 50, 48, 61, 187, 67, 255, 50, 48, 67, 50, 55, 255, 60, 62, 61, 58, 52, 72, 66, 255, 70, 56, 67,
    55, 62, 68, 67, 0,
};
u8 D_800B23FC_timeNetHelpLine2[] = { 72, 62, 68, 65, 255, 29, 52, 67, 126, 0 };
u8 D_800B2408_timeNetHelpLine3[] = {
    26, 52, 52, 63, 255, 56, 67, 255, 70, 56, 67, 55, 255, 72, 62, 68, 255, 48, 67, 255, 48, 59, 59, 255, 67, 56,
    60, 52, 66, 126, 0,
};
u8 D_800B2428[] = { 0 };
u8 D_800B242C_monkeyRadarHelpName[] = { 28, 62, 61, 58, 52, 72, 255, 33, 48, 51, 48, 65, 0 };
u8 D_800B243C_monkeyRadarHelpLine1[] = {
    35, 55, 52, 255, 28, 62, 61, 58, 52, 72, 255, 33, 48, 51, 48, 65, 255, 67, 65, 48, 50, 58, 66, 255, 51, 62, 70,
    61, 0,
};
u8 D_800B245C_monkeyRadarHelpLine2[] = { 67, 55, 62, 66, 52, 255, 63, 52, 66, 58, 72, 255, 60, 62, 61, 58, 52, 72, 66, 172, 0 };
u8 D_800B2474_monkeyRadarHelpLine3[] = {
    31, 65, 52, 66, 66, 255, 27, 108, 255, 49, 68, 67, 67, 62, 61, 255, 53, 62, 65, 255, 48, 255, 50, 59, 62, 66,
    52, 139, 68, 63, 255, 69, 56, 52, 70, 172, 0,
};
u8 D_800B249C[] = { 0 };
u8 D_800B24A0_slingshotHelpName[] = { 34, 59, 56, 61, 54, 66, 55, 62, 67, 0 };
u8 D_800B24AC_slingshotHelpLine1[] = {
    36, 66, 52, 255, 67, 55, 52, 255, 34, 59, 56, 61, 54, 66, 55, 62, 67, 255, 53, 62, 65, 255, 59, 62, 61, 54, 255,
    51, 56, 66, 67, 48, 61, 50, 52, 0,
};
u8 D_800B24D0_slingshotHelpLine2[] = {
    48, 67, 67, 48, 50, 58, 66, 172, 255, 31, 68, 59, 59, 255, 67, 55, 52, 255, 65, 56, 54, 55, 67, 255, 66, 67, 56,
    50, 58, 255, 0,
};
u8 D_800B24F0_slingshotHelpLine3[] = {
    67, 62, 70, 48, 65, 51, 66, 255, 72, 62, 68, 255, 48, 61, 51, 255, 59, 52, 67, 255, 56, 67, 255, 54, 62, 126,
    255, 0,
};
u8 D_800B250C_slingshotHelpLine4[] = {
    31, 65, 52, 66, 66, 255, 27, 108, 255, 49, 68, 67, 67, 62, 61, 255, 53, 62, 65, 255, 67, 48, 65, 54, 52, 67, 56,
    61, 54, 172, 0,
};
u8 D_800B252C_dashHoopHelpName[] = { 19, 48, 66, 55, 255, 23, 62, 62, 63, 0 };
u8 D_800B2538_dashHoopHelpLine1[] = {
    34, 63, 56, 61, 255, 67, 55, 52, 255, 19, 48, 66, 55, 255, 23, 62, 62, 63, 255, 65, 62, 68, 61, 51, 255, 48, 61,
    51, 255, 65, 62, 68, 61, 51, 0,
};
u8 D_800B255C_dashHoopHelpLine2[] = { 67, 62, 255, 50, 65, 52, 48, 67, 52, 255, 48, 255, 66, 55, 56, 52, 59, 51, 172, 0 };
u8 D_800B2570_dashHoopHelpLine3[] = { 40, 62, 68, 187, 59, 59, 255, 65, 68, 61, 255, 53, 48, 66, 67, 52, 65, 255, 67, 62, 62, 126, 0 };
u8 D_800B2588[] = { 0 };
u8 D_800B258C_propellerHelpName[] = { 31, 65, 62, 63, 52, 59, 59, 52, 65, 0 };
u8 D_800B2598_propellerHelpLine1[] = {
    33, 62, 67, 48, 67, 52, 255, 67, 55, 52, 255, 31, 65, 62, 63, 52, 59, 59, 52, 65, 255, 53, 62, 65, 0,
};
u8 D_800B25B4_propellerHelpLine2[] = {
    48, 61, 255, 68, 63, 59, 56, 53, 67, 56, 61, 54, 255, 52, 71, 63, 52, 65, 56, 52, 61, 50, 52, 126, 0,
};
u8 D_800B25D0[] = { 0 };
u8 D_800B25D4[] = { 0 };
u8 D_800B25D8_rcCarHelpName[] = { 33, 18, 255, 18, 48, 65, 0 };
u8 D_800B25E0_rcCarHelpLine1[] = { 16, 255, 33, 48, 51, 56, 62, 139, 18, 62, 61, 67, 65, 62, 59, 59, 52, 51, 255, 18, 48, 65, 126, 0 };
u8 D_800B25F8_rcCarHelpLine2[] = {
    24, 67, 187, 66, 255, 65, 52, 48, 59, 59, 72, 255, 53, 68, 61, 255, 16, 29, 19, 255, 56, 67, 187, 59, 59, 255,
    54, 52, 67, 255, 56, 61, 67, 62, 0,
};
u8 D_800B261C_rcCarHelpLine3[] = {
    48, 65, 52, 48, 66, 255, 67, 62, 62, 255, 66, 60, 48, 59, 59, 255, 53, 62, 65, 255, 72, 62, 68, 126, 0,
};
u8 D_800B2638[] = { 0 };
u8 D_800B263C_magicPunchHelpName[] = { 28, 48, 54, 56, 50, 255, 31, 68, 61, 50, 55, 0 };
u8 D_800B2648_magicPunchHelpLine1[] = { 31, 68, 66, 55, 255, 56, 67, 255, 62, 68, 67, 255, 23, 16, 33, 19, 255, 53, 62, 65, 255, 48, 0 };
u8 D_800B2660_magicPunchHelpLine2[] = { 63, 62, 70, 52, 65, 53, 68, 59, 255, 63, 68, 61, 50, 55, 172, 0 };
u8 D_800B2670[] = { 0 };
u8 D_800B2674[] = { 0 };
PauseLabel D_800B2724_pauseLabels[] = {
    { 128, 60, 128, 60, 0x79EB0080 }, { 40, 110, 40, 110, 0x79EB3080 }, { 220, 110, 220, 110, 0x79EB2080 },
    { 128, 170, 128, 170, 0x79EB1080 },
};
u8 D_800B2800_fontWidths[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 13, 11, 13, 12, 11, 10, 13, 11, 7, 10, 13, 10, 13, 13, 14, 12,
    13, 12, 12, 11, 11, 12, 15, 12, 12, 10, 0, 0, 0, 0, 0, 0, 11, 11, 10, 11, 11, 7, 11, 10, 6, 6, 10, 6, 14, 10,
    11, 11, 11, 8, 10, 8, 10, 11, 13, 11, 11, 10, 0, 0, 0, 0, 0, 0, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 13, 11, 6, 14, 13, 12, 12, 10, 11, 0, 15, 15, 15, 15, 15, 15, 13, 10, 8, 9, 9, 9, 9, 0, 0, 0,
    15, 15, 15, 15, 15, 15, 14, 10, 7, 9, 9, 9, 12, 13, 15, 0, 15, 15, 15, 15, 15, 15, 10, 10, 7, 9, 11, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 8, 10, 15, 9, 9, 11, 13, 11, 15, 15, 15, 15, 15, 15, 15, 15, 9, 15, 15, 7,
    15, 11, 15, 15, 15, 15, 15, 7, 15, 15, 15, 15, 9, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    9, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 12, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 12, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 7,
};
s32 D_800BF040;
u8 D_800B2718_digitChars[] = { 106, 107, 108, 109, 110, 111, 122, 123, 124, 125, 0, 0 };
u8 D_800B2780_stageLabel[] = { 34, 67, 48, 54, 52, 0, 0, 0 };
u8 D_800B2788_bestTimeLabel[] = { 17, 52, 66, 67, 255, 67, 56, 60, 52, 0, 0, 0 };
u8 D_800B279C_targetTimeLabel[] = { 35, 48, 65, 54, 52, 67, 255, 35, 56, 60, 52, 0 };
u8 D_800B27BC_ultraTimeLabel[] = { 36, 59, 67, 65, 48, 255, 67, 56, 60, 52, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
extern s32 D_800F4DC0_itemModel13;
u8 D_800B27A8_successRateLabel[] = { 34, 68, 50, 50, 52, 66, 66, 255, 33, 48, 67, 52, 0, 0, 0, 0, 0, 0, 0, 0 };

// Link primitive p in front of OT entry ot (include/tag24.h), the OT entry (and in addpBothM the primitive)
// as a memory operand.
static inline void addpBothM(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline u32 mk(u32 a, u32 b) { return a | b; }

static inline void addpOtM(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

// LEFTOVER COMMENT
// Blurs one row of the saved screen at 0x801A8000: each pixel becomes a weighted 9-tap sum
// (D_800B27D0_pauseBlurTaps) >> 4, written 2 rows further down. The GTE steps (IRGB written from a
// general register, IR1-IR3 read back, ORGB read after the IR writes) are gte_extra.h macros.
// LEFTOVER COMMENT
// gas_fence() (include/gte_extra.h, used below): GAS 2.6 forgets the previous instruction at #NO_APP, so no delay slot is filled from before an asm block

// ---- Cheat input and pause state -----------------------------------------

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    DR_TPAGE *tpage;
    Sprt8UVClut *sprt8UVClut;
    SprtWords *sprtWords;
} PacketCursor;

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    ModeSprt *modeSprt;
    PolyF4 *polyF4;
} PacketCursor2;

GadgetHelp D_800B2678_gadgetHelp[] = {
    {
        {
            D_800B236C_stunClubHelpName, D_800B2378_stunClubHelpLine1,
            D_800B23A0_stunClubHelpLine2, D_800B23C8,
            D_800B23CC,
        },
    },
    {
        {
            D_800B23D0_timeNetHelpName, D_800B23DC_timeNetHelpLine1,
            D_800B23FC_timeNetHelpLine2, D_800B2408_timeNetHelpLine3,
            D_800B2428,
        },
    },
    {
        {
            D_800B242C_monkeyRadarHelpName, D_800B243C_monkeyRadarHelpLine1,
            D_800B245C_monkeyRadarHelpLine2, D_800B2474_monkeyRadarHelpLine3,
            D_800B249C,
        },
    },
    {
        {
            D_800B24A0_slingshotHelpName, D_800B24AC_slingshotHelpLine1,
            D_800B24D0_slingshotHelpLine2, D_800B24F0_slingshotHelpLine3,
            D_800B250C_slingshotHelpLine4,
        },
    },
    {
        {
            D_800B252C_dashHoopHelpName, D_800B2538_dashHoopHelpLine1,
            D_800B255C_dashHoopHelpLine2, D_800B2570_dashHoopHelpLine3,
            D_800B2588,
        },
    },
    {
        {
            D_800B263C_magicPunchHelpName, D_800B2648_magicPunchHelpLine1,
            D_800B2660_magicPunchHelpLine2, D_800B2670,
            D_800B2674,
        },
    },
    {
        {
            D_800B258C_propellerHelpName, D_800B2598_propellerHelpLine1,
            D_800B25B4_propellerHelpLine2, D_800B25D0,
            D_800B25D4,
        },
    },
    {
        {
            D_800B25D8_rcCarHelpName, D_800B25E0_rcCarHelpLine1,
            D_800B25F8_rcCarHelpLine2, D_800B261C_rcCarHelpLine3,
            D_800B2638,
        },
    },
};

void Pause_ResetCheat_8007F460(void) {
    D_800BF030_cheatHistory = 0;
}

void Pause_CheatInput_8007F46C(void) {
    u32 pressed;
    s32 code;
    s32 i;

    pressed = D_800E53E0_pad.held & D_800E53E0_pad.changed;
    code = 0;

    if (pressed & PAD_UP) {
        code = 1;
    }

    if (pressed & PAD_DOWN) {
        code = 2;
    }

    if (pressed & PAD_LEFT) {
        code = 3;
    }

    if (pressed & PAD_RIGHT) {
        code = 4;
    }

    if (pressed & PAD_L1) {
        code = 5;
    }

    if (pressed & PAD_L2) {
        code = 6;
    }

    if (pressed & PAD_R1) {
        code = 7;
    }

    if (pressed & PAD_R2) {
        code = 8;
    }

    if (code == 0) {
        return;
    }

    D_800BF030_cheatHistory = (D_800BF030_cheatHistory << 4) | code;

    for (i = 0; i < 5; i++) {
        if (D_800BF030_cheatHistory == D_800B2300_cheatCodes[i]) {
            switch (i) {
            case 0:
                D_800F4410_gameHi.slingFlashMax = 0x31;
                break;
            case 1:
                D_800F4410_gameHi.slingGuidedMax = 0x31;
                break;
            case 2:
                D_800F4410_gameHi.slingFlashMax = 0x63;
                break;
            case 3:
                D_800F4410_gameHi.slingGuidedMax = 0x63;
                break;
            case 4:
                D_800EC2A0_player.idleTimer = 0x37A;
                break;
            }

            Sound_PlaySE_800878D0(0xD);
            D_800BF030_cheatHistory = 0;
            return;
        }
    }
}

void Pause_SetState_8007F5C0(s8 state) {
    D_800BF034_pause.state = state;
}

// Requests the pause screens. Game_InGame_8005BF90 calls it with 1 on Start (ring
// opens) and with 0xA on Select (straight into gadget select).
void Pause_Open_8007F5CC(s32 mode) {
    s32 state;

    state = mode;
    D_800BF034_pause.toGadgets = 0;
    Pause_ResetCheat_8007F460();

    if (state != PAUSE_STATE_RING_OPENING) {
        state = PAUSE_STATE_RING_OPENING;
        D_800BF034_pause.toGadgets = 1;
        D_800BF034_pause.timer = state;
    } else {
        D_800BF034_pause.timer = 0xF;
        StageClock_Stop_8005DD58();
    }

    D_800BF034_pause.state = state;
}

signed char Pause_GetState_8007F634(void)
{
    return D_800BF034_pause.state;
}

// Draws face-button i of the pause ring (model D_800F4D60_itemModel7[n], greyed when
// Pause_ButtonEnabled is 0) at (x, y) from the screen centre; Pause_Run calls it
// four times per frame in ring states 1-3, passing its OT as well (unused).
u8 *Pause_DrawRingButton_8007F644(s32 x, s32 y, s32 button, s32 mode, u8 *prim, u32 *ot) {
    #ifdef APE_NATIVE
    ScratchDrawMode *scr = (ScratchDrawMode *)(uintptr_t)psx_scratchpad;
    #else
    ScratchDrawMode *scr = (ScratchDrawMode *)0x1F800000;
    #endif
    Vec3s pos;
    Vec3s rot;
    s32 scale[3];
    s32 temp;
    s32 temp2;
    s32 temp3;

    if (mode >= 0) {
        rot.x = rcos(D_800EC410_game.frame << 6) >> 4;
        rot.y = rsin(D_800EC410_game.frame << 6) >> 4;
        rot.z = 0;
    } else {
        rot.x = 0;
        rot.y = 0;
        rot.z = 0;
    }

    switch (D_800BF034_pause.state) {
    case PAUSE_STATE_RING_OPENING:
        temp = 0x1000 - (D_800BF034_pause.timer << 8);
        scale[0] = temp;
        scale[1] = temp;
        scale[2] = temp;
        // fallthrough
    case PAUSE_STATE_RING_CLOSING:
        if (mode == -1) {
            temp2 = D_800BF036_pauseTimer * 0x600;
        } else {
            temp2 = 0x1000 - (D_800BF036_pauseTimer << 8);
        }

        scale[0] = temp2;
        scale[1] = temp2;
        scale[2] = temp2;
        break;
    case PAUSE_STATE_RING:
        temp3 = 0x1000 - (D_800BF034_pause.timer << 6);
        if (temp3 < 0x800) {
            temp3 = 0x800;
        }

        scale[0] = temp3;
        scale[1] = temp3;
        scale[2] = temp3;
        x = (x * temp3) >> 12;
        y = (y * temp3) >> 12;
        break;
    }

    pos.x = x + 0xC0;
    pos.y = y + 0x80;
    pos.z = 0x148;
    D_800EC414_gamePrim = prim;

    switch (button) {
    case 0:
        button = 2;
        break;
    case 1:
        button = 3;
        break;
    case 2:
        button = 1;
        break;
    default:
        button = 0;
        break;
    }

    if (Pause_ButtonEnabled_800820C4(button) != 0) {
        scr->drawMode = SCREEN_DRAW_COLOURS;
    } else {
        scr->drawMode = SCREEN_DRAW_DIM;
        rot.x = 0;
        rot.y = 0;
        rot.z = 0;
    }

    Model_DrawScreen_800207D4((GadgetModel *)&D_800F4D60_itemModel7[button * 16], (SVECTOR *)&pos, (SVECTOR *)&rot, (VECTOR *)scale);
    return D_800EC414_gamePrim;
}

// ---- Background blur -----------------------------------------------------

void Pause_BlurReset_8007F890(void) {
    D_800BF038_pauseBlur.done = 0;
    D_800BF038_pauseBlur.row = 0xFF;
}

void Pause_UploadBackground_8007F8A8(void) {
    RECT rect;
    s32 count;
    s32 y;

    count = D_800BF03C_pauseBlurRow;
    rect.x = 0;
    rect.w = 0x180;

    if (count > 0) {
        rect.h = count;
        rect.y = (D_800EC41C_gameBufIdx != 0) << 8;
        LoadImage(&rect, (void *)PSX_RAM_PTR(0x801A8000));
    }

    y = count;

    if (count < 0x100) {
        rect.h = 0x100 - count;

        if (D_800EC41C_gameBufIdx != 0) {
            y = count + 0x100;
        }

        rect.y = y;
        LoadImage(&rect, (void *)(0x801A8000 + (count + 2) * 0x300));
    }
}

void Pause_BlurRow_8007F954(s32 row) {
    u16 *p;
    s32 x, k;
    s32 r, g, b;
    s32 ir1, ir2, ir3;
    s32 sh;
    s32 c;

    p = (u16 *)PSX_RAM_PTR(0x801A8002) + row * 0x180;
    for (x = 0; x < 0x17E; x++, p++) {
        r = 0;
        g = 0;
        b = 0;

        for (k = 0; k < 9; k++) {
            gte_ldIRGB(p[D_800B27D0_pauseBlurTaps[k].off]);
            sh = D_800B27D0_pauseBlurTaps[k].shift;
            gte_stirv(ir1, ir2, ir3);
            r += ir1 << sh;
            g += ir2 << sh;
            b += ir3 << sh;
        }

        r >>= 4;
        g >>= 4;
        b >>= 4;
        gte_ldir1(r); gte_ldir2(g); gte_ldir3(b);
        gte_ReadOrgb(c);
        p[0x300] = c;
    }
}

void Pause_BlurStep_8007FA30(void) {
    s32 row;
    s32 last;

    if (D_800BF038_pauseBlur.done == 0) {
        row = D_800BF038_pauseBlur.row;
        last = 1;

        if (row >= 4) {
            last = row - 4;
        }
        while (row >= last) {
            Pause_BlurRow_8007F954(row);
            row -= 1;
        }

        D_800BF038_pauseBlur.row = last;

        if (last == 1) {
            D_800BF038_pauseBlur.done = last;
        }
    }
}

// ---- Pause screen --------------------------------------------------------

// The in-game pause screens. Runs its own frame loop until state returns to 0.
// D_800BF034_pause.state (screens checked in game):
//   1  ring of four buttons spins in      2  ring idle, pick a button
//   3  ring spins out, then exits          4  QUIT: "Exit this stage?" Yes / No
//                                             (+ Retry when Stage_IsTimed_80097758())
//  10  SELECT GADGET (Triangle, or Select from gameplay)
//  11  STATUS (Circle): stage number and name, best time, monkeys, coins (hub: success rate)
//  12  OPTIONS (Cross): vibration, stereo/mono, music, SFX volume, default settings
// Returns 3 for QUIT/Yes and 2 for Retry; the in-game loop Game_InGame_8005BF90 then
// calls Game_Transition_8005D130 with 7 or 0x1C.
// Gadget ids 0-7: Stun Club, Time Net, Monkey Radar, Slingshot, Dash Hoop,
// Magic Punch, Propeller, RC Car (from D_800B2678_gadgetHelp).
// D_800F51E0_gadgets+0x88[4] is the gadget on Triangle / Square / Circle / Cross and
// +0xA4 the owned-gadget mask (assigning an unowned one plays SE 0x30).
// Each of the two packet buffers is this big; a frame whose packets run past it prints D_800A61C4_strPacketFlow.
#define PAUSE_PACKET_BUF_SIZE 0x9000
s32 Pause_Run_8007FAB0(void) {
    MATRIX m;
    MATRIX m2;
    u8 *bufs[2];
    RECT rect;
    VECTOR sc;
    SVECTOR v;
    MATRIX m3;
    SVECTOR r;

    u8 *p;
    u32 *ot;
    s32 h;
    s32 i;
    s32 cur;
    s32 ret;
    s32 a;
    s32 w;
    u32 b;

    DrawSync(0);
    VSync(0);

    PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx ^ 1].disp);
    PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx ^ 1].draw);
    gte_ReadGeomScreen_r(h);
    gte_SetGeomScreen(0x148);
    rect.w = 0x180;
    rect.h = 0x100;
    rect.x = 0;
    rect.y = (D_800EC410_game.bufIdx != 0) << 8;
    StoreImage(&rect, (void *)PSX_RAM_PTR(0x801A8000));
    DrawSync(0);
    Pause_BlurReset_8007F890();
    bufs[0] = Mem_Smalloc_8008C17C(PAUSE_PACKET_BUF_SIZE);
    bufs[1] = Mem_Smalloc_8008C17C(PAUSE_PACKET_BUF_SIZE);
    D_800F4E70_hudPanels.flags |= HUD_COOKIES;
    Hud_ShowMonkeyPanel_80095324(1);
    Hud_ShowLivesPanel_800956E0(1, 0);

    if (Stage_IsTimed_80097758() == 0) {
        Hud_ShowChipCounter_800959A0(1);
    }

    Pause_SetLabelLayout_80081C30(0);
    Pause_SetLabelLayout_80081C30(PAUSE_LAYOUT_RING);
    SetUnreadGlobal_80082310(1);
    DrawSync(0);
    VSync(2);

    do {
        Pad_Update_80013254(2);
        D_800EC410_game.bufIdx ^= 1;
        D_800EC410_game.frame++;
        ClearOTagR((u32 *)&D_800EC490_gameDbOt[D_800EC410_game.bufIdx], 0x1000);
        D_800EC410_game.prim = bufs[D_800EC410_game.bufIdx];
        *&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm = 0xFFFFFF;
        ot = (u32 *)&D_800EC490_gameDbOt[D_800EC410_game.bufIdx];
        D_800EC410_game.ot = ot;
        DebugText_Reset_8008C470();
        p = (u8 *)D_800EC410_game.prim;

        if (D_800BF034_pause.toGadgets != 0) {
            D_800BF034_pause.toGadgets = 0;

            if (Pause_ButtonEnabled_800820C4(0) != 0) {
                ret = 0;
                cur = 0;
                D_800BF034_pause.state = PAUSE_STATE_GADGETS;
                D_800BF034_pause.timer = 0;
                Pause_SetLabelLayout_80081C30(PAUSE_LAYOUT_GADGETS);
                StageClock_Start_8005DD48();
            } else {
                D_800BF034_pause.timer = 15;
                D_800BF034_pause.state = PAUSE_STATE_RING_OPENING;
            }
        }

        switch (D_800BF034_pause.state) {
        case PAUSE_STATE_RING:
            Pause_CheatInput_8007F46C();

            if (D_800BF034_pause.timer < 0x100) {
                D_800BF034_pause.timer++;
            }

            ret = 0;
            Text_SetPos_8008DE90(0x100, 0xAA);
            Text_Print_8008DEA8(D_800B2774_returnLabel);
            Pause_DrawLabels_80081DE8();
            p = (u8 *)D_800EC410_game.prim;

            for (i = 0; i < 4; i++) {
                a = rcos(i << 10) / 52;
                p = Pause_DrawRingButton_8007F644(a, rsin(i << 10) / 74, i, D_800BF034_pause.timer, p, ot);
            }

            if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_CIRCLE) {
                if (Pause_ButtonEnabled_800820C4(2) != 0) {
                    Sound_PlaySE_800878D0(3);
                    D_800BF034_pause.state = PAUSE_STATE_STATUS;
                    D_800BF034_pause.timer = 0;
                    Pause_SetLabelLayout_80081C30(PAUSE_LAYOUT_STATUS);
                }
            }

            if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_SQUARE) {
                if (Pause_ButtonEnabled_800820C4(1) != 0) {
                    Sound_PlaySE_800878D0(3);
                    cur = 1;
                    D_800BF034_pause.state = PAUSE_STATE_QUIT;
                    D_800BF034_pause.timer = 0;
                    Pause_SetLabelLayout_80081C30(PAUSE_LAYOUT_QUIT);
                }
            }

            if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_TRIANGLE) {
                if (Pause_ButtonEnabled_800820C4(0) != 0) {
                    ret = 0;
                    cur = 0;
                    D_800BF034_pause.state = PAUSE_STATE_GADGETS;
                    D_800BF034_pause.timer = 0;
                    Pause_SetLabelLayout_80081C30(PAUSE_LAYOUT_GADGETS);
                    Sound_PlaySE_800878D0(3);
                }
            }

            if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_CROSS) {
                if (Pause_ButtonEnabled_800820C4(3) != 0) {
                    ret = 0;
                    cur = 0;
                    D_800BF034_pause.state = PAUSE_STATE_OPTIONS;
                    D_800BF034_pause.timer = 0;
                    Pause_SetLabelLayout_80081C30(PAUSE_LAYOUT_OPTIONS);
                    Sound_PlaySE_800878D0(3);
                    Pause_OptionsInit_80082E10();
                }
            }

            if (D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_R3 | PAD_START)) {
                ret = 0;
                D_800BF034_pause.state = PAUSE_STATE_RING_CLOSING;
                D_800BF034_pause.timer = 0;
                Sound_PlaySE_800878D0(1);
            }
            break;
        case PAUSE_STATE_RING_OPENING:
            for (i = 0; i < 4; i++) {
                a = rcos((D_800BF034_pause.timer << 7) + (i << 10)) / (52 - D_800BF034_pause.timer * 2);
                p = Pause_DrawRingButton_8007F644(a, rsin((D_800BF034_pause.timer << 7) + (i << 10)) / (74 - D_800BF034_pause.timer * 2), i, 0, p, ot);
            }

            if (--D_800BF034_pause.timer == 0) {
                D_800BF034_pause.state = PAUSE_STATE_RING;
            }

            if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_START) {
                D_800BF034_pause.state = PAUSE_STATE_RING_CLOSING;
                ret = 0;
                Sound_PlaySE_800878D0(0x10);
            }
            break;
        case PAUSE_STATE_RING_CLOSING:
            for (i = 0; i < 4; i++) {
                a = rcos((D_800BF034_pause.timer << 7) + (i << 10)) / (52 - D_800BF034_pause.timer * 2);
                p = Pause_DrawRingButton_8007F644(a, rsin((D_800BF034_pause.timer << 7) + (i << 10)) / (74 - D_800BF034_pause.timer * 2), i, 0x20, p, ot);
            }

            if (++D_800BF034_pause.timer >= 0x10) {
                switch (ret) {
                case 1:
                    D_800BF034_pause.state = PAUSE_STATE_STATUS;
                    break;
                case 4:
                    D_800BF034_pause.state = PAUSE_STATE_GADGETS;
                    cur = 0;
                    break;
                default:
                    D_800BF034_pause.state = PAUSE_STATE_CLOSED;
                    break;
                }
            }
            break;
        case PAUSE_STATE_QUIT:
            D_800EC410_game.prim = p;
            Font_DrawString_8008231C(D_800B2754_exitStagePrompt, (0x180 - Font_StringWidth_800822C4(D_800B2754_exitStagePrompt)) >> 1, 0x64, 2);
            Font_DrawString_8008231C(D_800B2768_strEmpty, (0x180 - Font_StringWidth_800822C4(D_800B2768_strEmpty)) >> 1, 0x78, 2);
            Font_DrawString_8008231C(D_800B276C_yesLabel, (0x180 - Font_StringWidth_800822C4(D_800B276C_yesLabel)) >> 1, 0x8C, 2);
            Font_DrawString_8008231C(D_800B2770_noLabel, (0x180 - Font_StringWidth_800822C4(D_800B2770_noLabel)) >> 1, 0xA0, 2);

            if (Stage_IsTimed_80097758() != 0) {
                Font_DrawString_8008231C(D_800B2794_retryLabel, (0x180 - Font_StringWidth_800822C4(D_800B2794_retryLabel)) >> 1, 0xB4, 2);
            }

            b = D_800E53E0_pad.repeat;
            if (b & (PAD_UP | PAD_DOWN)) {
                Sound_PlaySE_800878D0(0);

                if (b & PAD_UP) {
                    cur--;
                } else {
                    cur++;
                }
            }

            if (Stage_IsTimed_80097758() != 0) {
                cur = (cur + 3) % 3;
            } else {
                cur = (cur + 2) & 1;
            }

            w = 0x60;

            switch (cur) {
            case 0:
                w = Font_StringWidth_800822C4(D_800B276C_yesLabel) + 0x30;
                break;
            case 1:
                w = Font_StringWidth_800822C4(D_800B2770_noLabel) + 0x30;
                break;
            case 2:
                w = Font_StringWidth_800822C4(D_800B2794_retryLabel) + 0x30;
                break;
            }

            Pause_DrawCursor_800821B0(0xC0, cur * 20 + 0x8C, w);
            // volatile: keeps this otherwise dead reload of prim (lw before the window
            // draw); needed for the byte match
            p = ((volatile Game *)&D_800EC410_game)->prim;
            Pause_DrawWindow_80081FAC(0x5C, 0x50, 0xC0, Stage_IsTimed_80097758() ? 0x80 : 0x70);
            Pause_DrawLabels_80081DE8();
            p = (u8 *)D_800EC410_game.prim;

            if (D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_FACE | PAD_START)) {
                switch (cur) {
                case 0:
                    D_800BF034_pause.state = PAUSE_STATE_RING_CLOSING;
                    ret = 3;
                    Sound_PlaySE_800878D0(3);
                    break;
                case 1:
                    D_800BF034_pause.state = PAUSE_STATE_RING;
                    D_800BF034_pause.timer = 0x100;
                    Sound_PlaySE_800878D0(1);
                    break;
                case 2:
                    D_800BF034_pause.state = PAUSE_STATE_RING_CLOSING;
                    ret = 2;
                    Sound_PlaySE_800878D0(3);
                    break;
                }

                Pause_SetLabelLayout_80081C30(PAUSE_LAYOUT_RING);
            }
            break;
        case PAUSE_STATE_GADGETS:
            StageClock_Start_8005DD48();
            D_800EC410_game.prim = p;

            for (i = 0; i < 8; i++) {
                s32 col;
                s32 row;
                GadgetHelp *hp;
                Matrix_Identity_8004639C(&m);
                col = (i % 4) * 3;
                row = (i / 4) * 3;
                m.t[0] = col * 32 - 0x100;
                m.t[1] = row * 32 - 0x40;
                m.t[2] = 0x290;
                RotMatrixZ(0x8C8, &m);
                RotMatrixY((D_800EC410_game.frame + i) << 5, &m);

                if (i == cur) {
                    ModeSprt *d;
                    s32 f;
                    s16 x0;
                    s16 y0;
                    s32 yt;
                    s32 y;
                    s32 u;
                    s32 vv;
                    s16 x;
                    u32 t;

                    d = (ModeSprt *)D_800EC410_game.prim;
                    f = D_800EC410_game.frame & 0xF;
                    if (f >= 8) {
                        f = (f - 8) ^ 7;
                    }

                    f >>= 1;
                    x0 = col * 16 + 0x30;
                    yt = row * 16 + 0x40;
                    y0 = yt;
                    y = yt - f;

                    for (vv = 0; vv <= 16; vv += 16) {
                        x = x0 - f;

                        for (u = 0; u <= 16; u += 16) {
                            d->len = 5;
                            d->mode = _get_mode(0, 1, getTPage(0, 1, 832, 256));
                            d->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
                            *(u32 *)&d->x = (y << 16) | x;
                            t = (u + 0x80) | 0x70F70000;
                            *(u32 *)&d->u = ((vv + 0x40) << 8) | t;
                            *(u32 *)&d->w = 0x100010;
                            addpBothM(ot, d);
                            d++;
                            x += f + 16 + f;
                        }

                        y += f + 16 + f;
                    }

                    D_800EC410_game.prim = d;

                    if ((1 << i) & D_800F5284_gadgetsOwned[0]) {
                        s32 t;
                        s32 ww;
                        hp = &D_800B2678_gadgetHelp[i];
                        ww = Text_WidthUntil_8008DF48(hp->s[0], 0) / 2 - 0x10;
                        t = x0 << 16;
                        t >>= 16;
                        t -= ww;
                        if (t < 0x10) {
                            t = 0x10;
                        }

                        Text_SetPos_8008DE90(t, (y0 + 0x20));
                        Text_Print_8008DEA8(hp->s[0]);
                        Text_SetPos_8008DE90(0x10, 0xA8);
                        Text_Print_8008DEA8(hp->s[1]);
                        Text_SetPos_8008DE90(0x10, 0xB8);
                        Text_Print_8008DEA8(hp->s[2]);
                        Text_SetPos_8008DE90(0x10, 0xC8);
                        Text_Print_8008DEA8(hp->s[3]);
                        Text_SetPos_8008DE90(0x10, 0xD8);
                        Text_Print_8008DEA8(hp->s[4]);
                    }
                } else {
                    sc.vx = 0x800;
                    sc.vy = 0x800;
                    sc.vz = 0x800;
                    ScaleMatrix(&m, &sc);
                }

                m2 = m;
                CompMatrix(&D_800AF180_aspectMatrix, &m, &m);

                if ((1 << i) & D_800F5284_gadgetsOwned[0]) {
                    switch (i) {
                    case 0:
                        StunClub_DrawModel_8009ACD4(&m, 0, 0x800);
                        break;
                    case 2:
                        {
                            s32 fr = D_800EC410_game.frame << 6;
                            v.vz = rcos(fr);
                            v.vx = rsin(fr);
                        }

                        if (cur == i) {
                            v.vy = 0;
                        } else {
                            v.vy = 0x800;
                        }

                        D_800E7980_viewMatrix = D_800AF180_aspectMatrix;
                        Radar_DrawGadgetModel_8009A654(&m, &m2, &v, D_800EC410_game.frame << 7);
                        break;
                    case 7:
                        Model_ProjectRigid_800161E0(&D_800EC190_rcRemoteModel[0], &m, D_800E7DC0_projVerts);
                        Model_Draw_80017CF4(ot, D_800E7DC0_projVerts, (BoundModel *)&D_800EC190_rcRemoteModel[0]);
                        m.t[0] += 0x40;
                        RotMatrixX(0x800, &m);
                        Model_ProjectRigid_800161E0(&D_800EC190_rcRemoteModel[4], &m, D_800E7DC0_projVerts);
                        Model_Draw_80017CF4(ot, D_800E7DC0_projVerts, (BoundModel *)&D_800EC190_rcRemoteModel[4]);
                        break;
                    case 5:
                        Matrix_Identity_8004639C(&m3);
                        m3.t[1] = -0xC8;
                        r.vx = 0x400;
                        r.vy = 0;
                        r.vz = 0;
                        RotMatrixZYX(&r, &m3);
                        CompMatrix(&m2, &m3, &m3);
                        MagicPunch_Draw_8007CB40(&m3, 0x555, 0);
                        break;
                    default:
                        Model_ProjectRigid_800161E0(&D_800EC120_gadgetModels[i], &m, D_800E7DC0_projVerts);
                        Model_Draw_80017CF4(ot, D_800E7DC0_projVerts, (BoundModel *)&D_800EC120_gadgetModels[i]);
                        break;
                    }
                } else {
                    Model_ProjectRigid_800161E0(&D_800EC120_gadgetModels[0], &m, D_800E7DC0_projVerts);
                    Model_DrawWireframe_8001C938(ot, (struct ProjVertS16 *)D_800E7DC0_projVerts, (BoundModel *)&D_800EC120_gadgetModels[0]);
                }
            }

            Text_SetPos_8008DE90(0x114, 0x8A);
            Text_Print_8008DEA8(D_800B2774_returnLabel);
            b = D_800E53E0_pad.held & D_800E53E0_pad.changed;
            p = (u8 *)D_800EC410_game.prim;
            // do/while(0) + break: a handled cursor key skips the gadget keys (a goto
            // version lays the blocks out differently); needed for the byte match
            do {
                if (b & PAD_DPAD) {
                    Sound_PlaySE_800878D0(0);

                    if (b & PAD_LEFT) {
                        cur = (cur & 3) ? cur - 1 : cur + 3;
                        break;
                    }

                    if (b & PAD_RIGHT) {
                        cur = ((cur & 3) != 3) ? cur + 1 : cur - 3;
                        break;
                    }

                    if (b & PAD_UP) {
                        cur = (cur >> 2) ? cur - 4 : cur + 4;
                        break;
                    }

                    if (b & PAD_DOWN) {
                        cur = (cur >> 2) ? cur - 4 : cur + 4;
                        break;
                    }
                }

                if (b & PAD_FACE) {
                if (Gadget_CanSwitch_80066FB0() == 0) {
                    Sound_PlaySE_800878D0(0x30);
                } else if (b & PAD_TRIANGLE) {
                    if ((1 << ret) & D_800F51E0_gadgets.owned) {
                        if (D_800EC392_heldGadget == D_800F51E0_gadgets.buttons[0]) {
                            Gadget_Switch_8007ACC4(ret, D_800EC392_heldGadget);
                        }

                        Gadget_ReplaceOnButtons_800811D8(ret, D_800F51E0_gadgets.buttons[0]);
                        D_800F51E0_gadgets.buttons[0] = ret;
                        Sound_PlaySE_800878D0(0x24);
                    } else {
                        Sound_PlaySE_800878D0(0x30);
                    }
                } else if (b & PAD_SQUARE) {
                    if ((1 << ret) & D_800F51E0_gadgets.owned) {
                        if (D_800EC392_heldGadget == D_800F51E0_gadgets.buttons[1]) {
                            Gadget_Switch_8007ACC4(ret, D_800EC392_heldGadget);
                        }

                        Gadget_ReplaceOnButtons_800811D8(ret, D_800F51E0_gadgets.buttons[1]);
                        D_800F51E0_gadgets.buttons[1] = ret;
                        Sound_PlaySE_800878D0(0x24);
                    } else {
                        Sound_PlaySE_800878D0(0x30);
                    }
                } else if (b & PAD_CIRCLE) {
                    if ((1 << ret) & D_800F51E0_gadgets.owned) {
                        if (D_800EC392_heldGadget == D_800F51E0_gadgets.buttons[2]) {
                            Gadget_Switch_8007ACC4(ret, D_800EC392_heldGadget);
                        }

                        Gadget_ReplaceOnButtons_800811D8(ret, D_800F51E0_gadgets.buttons[2]);
                        D_800F51E0_gadgets.buttons[2] = ret;
                        Sound_PlaySE_800878D0(0x24);
                    } else {
                        Sound_PlaySE_800878D0(0x30);
                    }
                } else if (b & PAD_CROSS) {
                    if ((1 << ret) & D_800F51E0_gadgets.owned) {
                        if (D_800EC392_heldGadget == D_800F51E0_gadgets.buttons[3]) {
                            Gadget_Switch_8007ACC4(ret, D_800EC392_heldGadget);
                        }

                        Gadget_ReplaceOnButtons_800811D8(ret, D_800F51E0_gadgets.buttons[3]);
                        D_800F51E0_gadgets.buttons[3] = ret;
                        Sound_PlaySE_800878D0(0x24);
                    } else {
                        Sound_PlaySE_800878D0(0x30);
                    }
                }
            }
            } while (0);

            if (cur >= 8) {
                cur %= 8;
            }

            D_800EC410_game.prim = p;
            Hud_DrawGadgets_800816F8();
            ret = cur;
            Pause_DrawLabels_80081DE8();
            Pause_DrawWindow_80081FAC(8, 0x38, 0x100, 0x68);
            Pause_DrawWindow_80081FAC(8, 0xA2, 0x170, 0x50);
            p = (u8 *)D_800EC410_game.prim;
            SetPriority(p, 0, 0);
            addpBothM(ot + 0xFFE, p);
            p += sizeof(DR_STP);     // SetPriority writes a mask-bit (0xE6) packet, the same size

            if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_START) {
                D_800BF034_pause.state = PAUSE_STATE_RING;
                D_800BF034_pause.timer = 0x100;
                Pause_SetLabelLayout_80081C30(PAUSE_LAYOUT_RING);
                Sound_PlaySE_800878D0(1);
                StageClock_Stop_8005DD58();
            }

            if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_SELECT) {
                ret = 0;
                D_800BF034_pause.state = PAUSE_STATE_RING_CLOSING;
                D_800BF034_pause.timer = 0;
                Sound_PlaySE_800878D0(1);
                StageClock_Stop_8005DD58();
            }
            break;
        case PAUSE_STATE_STATUS:
            D_800EC410_game.prim = p;

            if (D_800EC410_game.stageKind == STAGE_KIND_TIME_STATION) {
                Pause_HubStatusScreen_80082ACC();
            } else {
                Pause_StatusScreen_8008242C();
            }

            Pause_DrawLabels_80081DE8();

            if (D_800E53E0_pad.held & D_800E53E0_pad.changed & (PAD_FACE | PAD_START)) {
                D_800BF034_pause.state = PAUSE_STATE_RING;
                D_800BF034_pause.timer = 0x100;
                Pause_SetLabelLayout_80081C30(PAUSE_LAYOUT_RING);
                Sound_PlaySE_800878D0(1);
            }

            p = (u8 *)D_800EC410_game.prim;
            break;
        case PAUSE_STATE_OPTIONS:
            D_800EC410_game.prim = p;

            if (Pause_OptionsScreen_80082E3C() == -1) {
                D_800BF034_pause.state = PAUSE_STATE_RING;
                D_800BF034_pause.timer = 0x100;
                Pause_SetLabelLayout_80081C30(PAUSE_LAYOUT_RING);
            }

            p = (u8 *)D_800EC410_game.prim;
            break;
        }

        D_800EC410_game.prim = p;

        if (Stage_IsTimed_80097758() != 0) {
            s32 k;
            Hud_DrawClockIcon_8005FCC4(0x90, 0x20, D_800EC410_game.stageClock);
            Hud_DrawTime_8005F9A8(0xA0, 0x20, D_800EC410_game.stageClock);
            k = StageClock_GetFreeze_8005DD64();
            if (k != 0) {
                Hud_DrawFreezeGauge_8005FFF4(k);
            }
        }

        switch (D_800BF034_pause.state) {
        case PAUSE_STATE_QUIT:
        case PAUSE_STATE_GADGETS:
        case PAUSE_STATE_STATUS:
        case PAUSE_STATE_OPTIONS:
            break;
        default:
            Hud_DrawMonkeyIcons_8005F310(0x136, 0xD0);
            D_800F4E70_hudPanels.unk1C = 0x14;
            Hud_DrawCookies_8005E4D8();
            Hud_DrawLivesIcon_8005F62C(0x14, 0xD0);
            Hud_DrawDigit_8005F7A0(0x34, 0xD8, -1);
            Hud_DrawNumber_8005F8AC((struct XStep24 *)0x4C, 0xD8, D_800EC410_game.lives - 1);

            if (Stage_IsTimed_80097758() == 0) {
                D_800F4E70_hudPanels.chipTimer = 0x51;
                Hud_DrawChipCount_8005FDA0();
            }

            D_800F4E70_hudPanels.hintsOffsetY = -0x1C;
            Hud_DrawButtonHints_80046BE4();
            break;
        }

        p = (u8 *)D_800EC410_game.prim;
        SetPriority(p, 0, 0);
        addpBothM(ot + 0xFFF, p);
        // the original assembler left the next call's delay slot empty; the fence
        // stops gas filling it with the swl above, needed for the byte match
        gas_fence();
        Cd_Manage_800125B8();
        Pause_BlurStep_8007FA30();
        DrawSync(0);
        VSync(2);
        PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        Pause_UploadBackground_8007F8A8();
        {
            u32 *o2 = (u32 *)&D_800EC490_gameDbOt[D_800EC410_game.bufIdx];
            DrawOTag(o2 + 0xFFF);
        }

        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].otTerm);

        if (PTOI(u32, (bufs[D_800EC410_game.bufIdx] + PAUSE_PACKET_BUF_SIZE))< PTOI(u32, D_800EC410_game.prim)) {
            printf(D_800A61C4_strPacketFlow);
        }

        if (D_800BF034_pause.state == PAUSE_STATE_CLOSED) {
            gte_SetGeomScreen(h);
            D_800BF034_pause.state = PAUSE_STATE_CLOSED;
            DrawSync(0);
            break;
        }
    } while (1);

    VSync(0);
    Mem_Sfree_8008C144(bufs[0]);
    Mem_Sfree_8008C144(bufs[1]);
    StageClock_Start_8005DD48();
    Pause_ResumeSounds_80072A2C();
    return ret;
}

// ---- Gadget and ammo HUD -------------------------------------------------

// In the four button slots (D_800F51E0_gadgets+0x88), replaces gadget `from`
// with `to`, so assigning a gadget to a new button swaps it with the old one.
void Gadget_ReplaceOnButtons_800811D8(s32 from, s8 to) {
    Gadgets *p;
    s32 i;

    for (i = 0; i < 4; i++) {
        p = (Gadgets *)((s8 *)&D_800F51E0_gadgets + i);
        if (p->buttons[0] == from) {
            p->buttons[0] = to;
        }
    }
}

// Draws the oxygen meter while Spike swims: one quad per 15 units of D_800F4E88_hudOxygen. The game's help
// text names it the "oxygen meter" (PAL .bin 0x29FDB3).
void Hud_DrawOxygenMeter_80081214(void) {
    PacketCursor2 p;
    u32 *ot;
    s32 n;
    u32 color;
    s32 a;
    s32 s;
    s32 c;
    s32 i;
    s32 ns;
    s32 nc;

    p.polyF4 = (PolyF4 *)D_800EC410_game.prim;
    ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].otTerm;
    p.polyF4->len = 5;
    p.modeSprt->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
    p.modeSprt->x = 0x118;
    p.modeSprt->y = 0x1C;
    p.modeSprt->v = 0xC0;
    p.modeSprt->w = 0x40;
    p.modeSprt->h = 0x40;
    p.modeSprt->clut = 0x766B;
    p.modeSprt->mode = _get_mode(0, 1, getTPage(0, 1, 640, 256));
    p.modeSprt->u = 0;
    addpBothM(ot, p.polyF4);
    n = D_800F4E88_hudOxygen;
    p.polyF4 = (PolyF4 *)((u8 *)p.polyF4 + sizeof(ModeSprt));

    if (n < 150) {
        color = 0xFF;
    } else if (n < 300) {
        color = 0xFFFF;
    } else {
        color = 0xFF3030;
    }

    s = rsin(a = -0x800);
    c = rcos(a);

    for (i = 0; i < n; i += 15) {
        p.polyF4->len = 5;
        p.polyF4->color = color;
        setcode(p.polyF4, GPU_CODE_POLY_F4);
        p.polyF4->y0 = 60 - ((s * 28) >> 12);
        p.polyF4->y1 = 60 - ((s * 12) >> 12);
        p.polyF4->x0 = ((c * 28) >> 12) + 312;
        p.polyF4->x1 = ((c * 12) >> 12) + 312;
        ns = rsin(a + 0x40);
        p.polyF4->y2 = 60 - ((ns * 28) >> 12);
        p.polyF4->y3 = 60 - ((ns * 12) >> 12);
        nc = rcos(a + 0x40);
        p.polyF4->x2 = ((nc * 28) >> 12) + 312;
        p.polyF4->x3 = ((nc * 12) >> 12) + 312;
        addpBothM(ot, p.polyF4);
        p.polyF4++;
        s = ns;
        c = nc;
        a += 0x40;
    }

    D_800EC410_game.prim = p.polyF4;
}

void Hud_DrawSlingshotAmmo_8008146C(void) {
    ModeSprtUV *p;
    u32 *ot;
    s32 x;
    s32 i;
    s32 y;
    s32 n;

    ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].otTerm;
    p = (ModeSprtUV *)D_800EC410_game.prim;
    x = D_800F51E0_gadgets.ammoPanelX;

    for (i = 0, y = 0x5A; i < 3; i++, y += 12) {
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->len = 5;
        p->mode = _get_mode(0, 1, getTPage(0, 0, 640, 256));
        p->x = x + 0x15;
        p->y = y;
        *(u32 *)&p->uv = D_800B27F4_slingAmmoIconUVs[i];
        p->wh = 0x100010;
        addPrim24(ot, p);
        p++;

        switch (i) {
        case 1:
            n = D_800F51E0_gadgets.slingAmmoFlash;
            break;
        case 2:
            n = D_800F51E0_gadgets.slingAmmoGuided;
            break;
        default:
            n = -1;
            break;
        }

        p = (ModeSprtUV *)Hud_DrawTwoDigits_80081A7C(x + 0x25, y + 3, n, (ModeSprt *)p);

        if (i == D_800F51E0_gadgets.slingAmmoType) {
            p->uv = 0xA040;
            p->len = 5;
            p->mode = _get_mode(0, 1, getTPage(0, 0, 640, 256));
            p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
            p->x = x + 0xE;
            p->y = y;
            p->wh = 0x100030;
            p->clut = 0x786B;
            addPrim24(ot, p);
            p++;
            p->mode = _get_mode(0, 1, getTPage(0, 2, 640, 256));
            p->uv = 0xB040;
            p->len = 5;
            p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
            p->x = x + 0xE;
            p->y = y;
            p->wh = 0x100030;
            p->clut = 0x78AB;
            addPrim24(ot, p);
            p++;
        }
    }

    if (D_800F51E0_gadgets.ammoPanelIn > 0) {
        D_800F51E0_gadgets.ammoPanelX = x - 10;

        if (x < 310) {
            D_800F51E0_gadgets.ammoPanelX = 300;
        }
    } else {
        D_800F51E0_gadgets.ammoPanelX += 10;
        D_800F51E0_gadgets.ammoPanelX += x;

        if (x > 400) {
            D_800F51E0_gadgets.ammoPanelX = 400;
            D_800F51E0_gadgets.ammoPanelIn = 0;
        }
    }

    if (D_800EC392_heldGadget != GADGET_SLINGSHOT) {
        D_800F527C_ammoPanelIn = -1;
    }

    if (D_800F51E0_gadgets.ammoCycleTimer > 0) {
        D_800F51E0_gadgets.ammoCycleTimer--;
    }

    D_800EC410_game.prim = p;
}

void Hud_DrawGadgets_800816F8(void) {
    s32 sel = D_800EC2A0_player.heldGadget;
    u32 *ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].otTerm;
    ModeSprt *p;
    s32 cy;
    s32 cx;
    s32 d;
    s32 i;

    if (Player_IsSwimming_80068BDC() != 0) {
        Hud_DrawOxygenMeter_80081214();
        return;
    }

    if (Gadget_CanSwitch_80066FB0() == 0) {
        return;
    }

    if (D_800EC2A0_player.heldGadget == 9) {
        return;
    }

    if (D_800EC2A0_player.heldGadget == GADGET_SLINGSHOT) {
        Hud_DrawSlingshotAmmo_8008146C();
    }

    p = (ModeSprt *)D_800EC410_game.prim;
    cx = 0;
    cy = 0;

    for (i = 0; i < 4; i++) {
        if (D_800F51E0_gadgets.buttons[i] != -1) {
            p->mode = _get_mode(0, 1, getTPage(0, 0, 896, 256));
            p->len = 5;
            p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
            p->clut = D_800B2334_gadgetIcons[D_800F51E0_gadgets.buttons[i]].clut;
            p->x = D_800B2314_hudGadgetPos[i].x - 0x10;
            d = -0x11;

            if (D_800F51E0_gadgets.buttons[i] == sel) {
                d = -0xE;
            }

            p->y = D_800B2314_hudGadgetPos[i].y + d;
            p->w = 0x20;
            p->h = 0x20;
            p->u = D_800B2334_gadgetIcons[D_800F51E0_gadgets.buttons[i]].u;
            p->v = D_800B2334_gadgetIcons[D_800F51E0_gadgets.buttons[i]].v;
            addPrim24(ot, p);
            p++;
        }

        p->mode = _get_mode(0, 1, getTPage(0, 0, 832, 256));
        p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
        p->len = 5;
        p->clut = ((i + 0x1E1) << 6) | 0x37;
        p->x = D_800B2314_hudGadgetPos[i].x - 0x10;
        p->y = D_800B2314_hudGadgetPos[i].y - 0x10;
        p->w = 0x20;
        p->h = 0x20;
        p->v = (i / 2) * 32 + 0x40;

        if (D_800F51E0_gadgets.buttons[i] == sel) {
            p->u = ((i % 2) << 6) + 0x20;
        } else {
            p->u = (i % 2) << 6;
        }

        addPrim24(ot, p);
        p++;

        if (D_800F51E0_gadgets.buttons[i] == sel) {
            cx = D_800B2314_hudGadgetPos[i].x - 0x18;
            cy = D_800B2314_hudGadgetPos[i].y - 0x17;
        }
    }

    if (cx != 0 && cy != 0) {
        cx = (D_800F51E0_gadgets.cursorX + cx) >> 1;
        cy = (D_800F51E0_gadgets.cursorY + cy) >> 1;
        p->len = 5;
        p->mode = _get_mode(0, 1, getTPage(0, 1, 832, 256));
        p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
        p->x = cx;
        p->y = cy;
        D_800F51E0_gadgets.cursorX = cx;
        D_800F51E0_gadgets.cursorY = cy;
        *(u16 *)&p->u = 0x50C0;
        *(u32 *)&p->w = 0x300030;
        p->clut = 0x363F;
        addPrim24(ot, p);
        p++;
    }

    D_800EC414_gamePrim = p;
}

void Hud_ResetGadgetCursor_80081A10(void) {
    s32 id;
    s32 x;
    s32 y;
    s32 i;

    id = D_800EC392_heldGadget;
    x = 0x148;
    y = 0x48;

    for (i = 0; i < 4; i++) {
        if (D_800F51E0_gadgets.buttons[i] == id) {
            x = D_800B2314_hudGadgetPos[i].x - 0x18;
            y = D_800B2314_hudGadgetPos[i].y - 0x17;
            break;
        }
    }

    D_800F51E0_gadgets.cursorX = x;
    D_800F51E0_gadgets.cursorY = y;
}

ModeSprt *Hud_DrawTwoDigits_80081A7C(s32 x, s32 y, s32 n, ModeSprt *p) {
    u32 *ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].otTerm;
    s32 q;

    if (n == -1) {
        p->len = 5;
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->u = 0x10;
        p->v = 0x96;
        p->mode = _get_mode(0, 1, getTPage(0, 0, 640, 256));
        p->x = x;
        p->y = y;
        p->clut = 0x756B;
        *(u32 *)&p->w = 0xB0010;
        addPrim24(ot, p);
        return p + 1;
    }

    q = n / 10;
    p->len = 5;
    p->mode = _get_mode(0, 1, getTPage(0, 0, 640, 256));
    p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    p->x = x;
    p->y = y;
    p->u = (q % 4) * 8;
    p->v = (q / 4) * 11 - 0x80;
    p->clut = 0x756B;
    *(u32 *)&p->w = 0xB0008;
    addPrim24(ot, p);
    p++;
    p->len = 5;
    p->mode = _get_mode(0, 1, getTPage(0, 0, 640, 256));
    p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    p->x = x + 8;
    p->y = y;
    p->u = ((n % 10) % 4) * 8;
    p->v = ((n % 10) / 4) * 11 - 0x80;
    p->clut = 0x756B;
    *(u32 *)&p->w = 0xB0008;
    addPrim24(ot, p);
    return p + 1;
}

// ---- Labels, window and cursor -------------------------------------------

void Pause_SetLabelLayout_80081C30(s32 layout) {
    switch (layout) {
    case 0:
        D_800B2724_pauseLabels[0].tx = 0x80;
        D_800B2724_pauseLabels[0].ty = -0x20;
        D_800B2724_pauseLabels[1].tx = -0x80;
        D_800B2724_pauseLabels[1].ty = 0x6E;
        D_800B2724_pauseLabels[2].tx = 0x200;
        D_800B2724_pauseLabels[2].ty = 0x6E;
        D_800B2724_pauseLabels[3].tx = 0x80;
        D_800B2724_pauseLabels[3].ty = 0x120;
        break;
    case PAUSE_LAYOUT_RING:
        D_800B2724_pauseLabels[0].x = 0x80;
        D_800B2724_pauseLabels[0].y = 0x3C;
        D_800B2724_pauseLabels[1].x = 0x28;
        D_800B2724_pauseLabels[1].y = 0x76;
        D_800B2724_pauseLabels[2].x = 0xDC;
        D_800B2724_pauseLabels[2].y = 0x76;
        D_800B2724_pauseLabels[3].x = 0x80;
        D_800B2724_pauseLabels[3].y = 0xB2;
        break;
    case PAUSE_LAYOUT_GADGETS:
        D_800B2724_pauseLabels[0].x = 0x78;
        D_800B2724_pauseLabels[0].y = 0x1E;
        D_800B2724_pauseLabels[1].x = -0x80;
        D_800B2724_pauseLabels[1].y = 0x6E;
        D_800B2724_pauseLabels[2].x = 0x200;
        D_800B2724_pauseLabels[2].y = 0x6E;
        D_800B2724_pauseLabels[3].x = 0x80;
        D_800B2724_pauseLabels[3].y = 0x120;
        break;
    case PAUSE_LAYOUT_STATUS:
        D_800B2724_pauseLabels[0].x = 0x80;
        D_800B2724_pauseLabels[0].y = -0x20;
        D_800B2724_pauseLabels[1].x = -0x80;
        D_800B2724_pauseLabels[1].y = 0x6E;
        D_800B2724_pauseLabels[2].x = 0x78;
        D_800B2724_pauseLabels[2].y = 0x1E;
        D_800B2724_pauseLabels[3].x = 0x80;
        D_800B2724_pauseLabels[3].y = 0x120;
        break;
    case PAUSE_LAYOUT_QUIT:
        D_800B2724_pauseLabels[0].x = 0x80;
        D_800B2724_pauseLabels[0].y = -0x20;
        D_800B2724_pauseLabels[1].x = 0x78;
        D_800B2724_pauseLabels[1].y = 0x1E;
        D_800B2724_pauseLabels[2].x = 0x200;
        D_800B2724_pauseLabels[2].y = 0x6E;
        D_800B2724_pauseLabels[3].x = 0x80;
        D_800B2724_pauseLabels[3].y = 0x120;
        break;
    case PAUSE_LAYOUT_OPTIONS:
        D_800B2724_pauseLabels[0].x = 0x80;
        D_800B2724_pauseLabels[0].y = -0x20;
        D_800B2724_pauseLabels[1].x = -0x80;
        D_800B2724_pauseLabels[1].y = 0x6E;
        D_800B2724_pauseLabels[2].x = 0x200;
        D_800B2724_pauseLabels[2].y = 0x6E;
        D_800B2724_pauseLabels[3].x = 0x78;
        D_800B2724_pauseLabels[3].y = 0x1E;
        break;
    }
}

void Pause_DrawLabels_80081DE8(void) {
    PacketCursor p;
    u32 *ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].otTerm;
    s32 i;
    p.b = (u8 *)D_800EC410_game.prim;

    if (Stage_IsTimed_80097758() != 0 && D_800BF034_pause.state != PAUSE_STATE_RING) {
        return;
    }

    for (i = 0; i < 4; i++) {
        if (Pause_ButtonEnabled_800820C4(i)) {
            p.sprtWords->len = 4;
            p.sprtWords->rgbc = 0x64808080;
        } else {
            p.sprtWords->len = 4;
            p.sprtWords->rgbc = 0x64202020;
        }

        D_800B2724_pauseLabels[i].tx = (D_800B2724_pauseLabels[i].tx * 2 + D_800B2724_pauseLabels[i].x) / 3;
        D_800B2724_pauseLabels[i].ty = (D_800B2724_pauseLabels[i].ty * 2 + D_800B2724_pauseLabels[i].y) / 3;
        p.sprtWords->xy = ((u32 *)D_800B2724_pauseLabels)[i * 3 + 1];
        p.sprtWords->uvclut = ((u32 *)D_800B2724_pauseLabels)[i * 3 + 2];
        p.sprtWords->wh = 0x100080;
        addpOtM(ot, p.b);
        p.sprtWords++;
    }

    setDrawTPage(p.tpage, 0, 1, getTPage(0, 0, 640, 256));
    addpOtM(ot, p.b);
    p.tpage++;
    D_800EC410_game.prim = p.b;
}

void Pause_DrawWindow_80081FAC(s32 x, s32 y, s32 w, s32 h) {
    s32 i, j;
    s32 u, v;
    SPRT_8 *p = (SPRT_8 *)D_800EC410_game.prim;
    u32 *ot = &D_800EC410_game.ot[0xFFF];

    for (j = 0; j < h; j += 8) {
        for (i = 0; i < w; i += 8) {
            *(u32 *)&p->r0 = 0x606060;
            setlen(p, 3);
            p->code = (GPU_CODE_SPRT_8 | GPU_CODE_SEMI_TRANS);
            p->x0 = x + i;
            p->y0 = y + j;
            p->clut = 0x77AB;

            if (i == 0)
                u = 0x80;
            else if (i + 8 >= w)
                u = 0x90;
            else
                u = 0x88;
            p->u0 = u;

            if (j == 0)
                v = 0xA0;
            else if (j + 8 >= h)
                v = 0xB0;
            else
                v = 0xA8;
            p->v0 = v;
            addPrim24m(ot, p);
            p++;
        }
    }

    setDrawTPage(p, 0, 1, getTPage(0, 2, 640, 256));
    addPrim24m(ot, p);
    p = (SPRT_8 *)((DR_TPAGE *)p + 1);
    D_800EC414_gamePrim = p;
}

s32 Pause_ButtonEnabled_800820C4(s32 button) {
    switch (button) {
    case 2:
        return D_800EC410_game.stageKind != STAGE_KIND_TRAINING;
    case 3:
        return 1;
    case 1:
        return D_800EC410_game.stageKind != STAGE_KIND_TIME_STATION;
    case 0:
        switch (D_800EC410_game.room) {
        case ROOM_DIMA1:
        case ROOM_DIMB1:
        case ROOM_TUTO1:
        case ROOM_TUTO2:
        case ROOM_TUTO3:
        case ROOM_TUTO4:
        case ROOM_TUTO5:
        case ROOM_TUTO6:
        case ROOM_TUTO7:
            return 0;
        }

        return 1;
    }
}

u8 *Pause_DrawCursor_800821B0(s32 x, s32 y, s32 width) {
    PacketCursor p;
    u32 *ot = D_800EC410_game.ot;
    p.b = (u8 *)D_800EC410_game.prim;

    width >>= 1;
    p.sprt8UVClut->len = 3;
    p.sprt8UVClut->code = (GPU_CODE_SPRT_16 | GPU_CODE_SHADE_TEX);
    p.sprt8UVClut->x = x - width;
    p.sprt8UVClut->y = y;
    p.sprt8UVClut->uvclut = 0x7F2BC0E0;
    addPrim24(ot, p.b);
    p.sprt8UVClut++;
    p.sprt8UVClut->len = 3;
    p.sprt8UVClut->code = (GPU_CODE_SPRT_16 | GPU_CODE_SHADE_TEX);
    p.sprt8UVClut->x = x + width - 16;
    p.sprt8UVClut->y = y;
    p.sprt8UVClut->uvclut = 0x7F2BC0F0;
    addPrim24(ot, p.b);
    p.sprt8UVClut++;
    setDrawTPage(p.tpage, 0, 1, getTPage(0, 0, 640, 256));
    addPrim24(ot, p.b);
    p.tpage++;
    return D_800EC410_game.prim = p.b;
}

// Called by Game_InGame_8005BF90 on every frame that is not an exit (transitionReq 6); when a pause was requested
// (state 1, set by Pause_Open) it runs the pause screens and returns their
// result, otherwise 0.
s32 Pause_Update_80082268(void) {
    if (D_800BF034_pause.state != PAUSE_STATE_CLOSED) {
        if (D_800BF034_pause.state == PAUSE_STATE_RING_OPENING) {
            Gfx_WaitFlip_8005DEBC();
            Gadget_StopSounds_8007A1E0(D_800EC392_heldGadget);
            return Pause_Run_8007FAB0();
        }

        return 0;
    }

    return 0;
}

// ---- Font strings --------------------------------------------------------

s32 Font_StringWidth_800822C4(u8 *str) {
    s32 width;

    width = 0;

    while (*str != 0) {
        if (*str == 0xD) {
            break;
        }

        width += D_800B2800_fontWidths[*str];
        str++;
    }

    return width;
}

// Sets D_800BF040; Pause_Run passes 1 when the pause opens, Radar_DrawMonkeyInfo passes 0. Nothing reads D_800BF040.
void SetUnreadGlobal_80082310(s32 value) {
    D_800BF040 = value;
}

void Font_DrawString_8008231C(u8 *text, s32 x, s32 y, s32 palette) {
    SPRT_16 *p = (SPRT_16 *)D_800EC410_game.prim;
    u32 *ot = &((OtBuf *)D_800EC410_game.db[0].ot)[D_800EC410_game.bufIdx].otTerm;
    u32 ch;

    while ((ch = *text) != 0) {
        if (ch >= 16) {
            setlen(p, 3);
            p->code = (GPU_CODE_SPRT_16 | GPU_CODE_SHADE_TEX);
            p->x0 = x;
            p->y0 = y;
            p->u0 = (ch & 15) << 4;
            p->v0 = ch & 0xF0;
            p->clut = ((palette + 256) << 6) | 27;
            addPrim24(ot, p);
            p++;
        }

        x += D_800B2800_fontWidths[ch];
        text++;
    }

    SetDrawTPage(p, 0, 1, 0x36);
    addPrim24(ot, p);
    p++;
    D_800EC410_game.prim = p;
}

// ---- Status screens ------------------------------------------------------

// Draws the pause STATUS page: the monkey icons, the coin count, the era-level number and stage name,
// the best time with its rank icon, and the Time Attack target or ultra time when set.
// Pause_Run uses Pause_HubStatusScreen_80082ACC instead when stageKind (D_800EC410_game+0x812A) == 0xD.
void Pause_StatusScreen_8008242C(void) {
    Game *g;
    Game *g2;
    SPRT *sp;
    u32 *ot;
    s32 i;
    s32 v;
    s32 a;
    s32 b;
    s32 d;
    u8 *buf;
    u8 *b2;

    sp = (SPRT *)D_800EC410_game.prim;
    ot = D_800EC410_game.ot;

    for (i = 0; i < D_800EC410_game.stageMonkeys; i++) {
        sp->x0 = (i % 8) * 24 + 0x1E;
        sp->y0 = (i / 8) * 24 + 0x66;
        sp->w = 0x20;
        sp->h = 0x20;

        if (i < D_800EC410_game.monkeysCaught) {
            setlen(sp, 4);
            sp->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
            v = 0x60;

            if (D_800EC410_game.frame % 10 >= 6) {
                v = 0x40;
            }

            sp->u0 = 0x80;
            sp->v0 = v;
            sp->clut = 0x3A3F;
        } else {
            if (i >= D_800EC410_game.monkeysToCatch && (Save_StageStatus_80096660(D_800EC410_game.stage) <= 0 || D_800EC410_game.clearStatus == CLEAR_STATUS_COMPLETED)) {
                *(u32 *)&sp->r0 = 0x101010;
                setlen(sp, 4);
                sp->code = GPU_CODE_SPRT;
            } else {
                setlen(sp, 4);
                sp->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
            }

            v = 0x60;

            if (D_800EC410_game.frame % 10 >= 6) {
                v = 0x40;
            }

            sp->u0 = 0xA0;
            sp->v0 = v;
            sp->clut = 0x3A7F;
        }

        addpOtM(ot, sp);
        sp++;
    }

    setDrawTPage(sp, 0, 1, getTPage(0, 0, 960, 0));
    addpOtM(ot, sp);
    sp = (SPRT *)((u8 *)sp + sizeof(DR_TPAGE));
    D_800EC410_game.prim = sp;
    Pause_DrawWobbleModel_800829C0(0x114, 0xB4);
    #ifdef APE_NATIVE
    buf = (u8 *)(uintptr_t)psx_scratchpad;
    #else
    buf = (u8 *)0x1F800000;
    #endif

    switch (D_800EC410_game.stage) {
    case STAGE_BUZZ_ATTACK_1:
        b = 5;
        a = (Save_RaceFlags_80096590(ROOM_DIMA1) & RACE_FLAG_WON) ? b : 0;
        break;
    case STAGE_BUZZ_ATTACK_2:
        b = 5;
        a = (Save_RaceFlags_80096590(ROOM_DIMB1) & RACE_FLAG_WON) ? b : 0;
        break;
    default:
        a = Save_StageCoins_80098090(D_800EC410_game.stage);
        b = D_800EC410_game.stageCoins;
        break;
    }

    d = a / 10;
    buf[0] = d + 0x6A;
    d = a - d * 10;
    buf[1] = DIG(d);
    buf[2] = 0x8D;
    d = b / 10;
    buf[3] = d + 0x6A;
    d = b - d * 10;
    buf[4] = DIG(d);
    buf[5] = 0;
    Font_DrawString_8008231C(buf, 0xF1, 0xAC, 1);
    Pause_DrawWindow_80081FAC(0x1E, 0x1E, 0x140, 0xB0);
    Font_DrawString_8008231C(D_800B2774_returnLabel + 2, 0x4A, 0xB4, 2);
    Font_DrawString_8008231C(D_800B2780_stageLabel, 0x36, 0x40, 2);
    Font_DrawString_8008231C(D_800B2788_bestTimeLabel, 0x112 - (Font_StringWidth_800822C4(D_800B2788_bestTimeLabel) >> 1), 0x40, 2);
    #ifdef APE_NATIVE
    b2 = (u8 *)(uintptr_t)psx_scratchpad;
    #else
    b2 = (u8 *)0x1F800000;
    #endif
    b2[0] = D_800B2718_digitChars[(g = &D_800EC410_game)->selEra + 1];
    b2[1] = 0x8B;
    b2[2] = D_800B2718_digitChars[g->selStage + 1];
    b2[3] = 0;
    Font_DrawString_8008231C(b2, 0x7C, 0x40, 2);
    b2[0] = 0xA;
    b2[1] = 9;
    b2[2] = 0;
    Text_SetPos_8008DE90(0x36, 0xB4);
    #ifdef APE_NATIVE
    Text_Print_8008DEA8((u8 *)(uintptr_t)psx_scratchpad);
    #else
    Text_Print_8008DEA8((u8 *)0x1F800000);
    #endif

    if (g->nextRankTime != -1) {
        Font_DrawString_8008231C(D_800B279C_targetTimeLabel, 0x112 - (Font_StringWidth_800822C4(D_800B279C_targetTimeLabel) >> 1), 0x72, 2);
        Hud_DrawTime_8005F9A8(0xF6, 0x8C, g->nextRankTime);
        Hud_DrawRankIcon_8005F6BC(0xDE, 0x84, g->nextRankTime, TimeAttack_RankTimes_80097F40(g->stage));
    } else if (g->ultraTime != -1) {
        Font_DrawString_8008231C(D_800B27BC_ultraTimeLabel, 0x112 - (Font_StringWidth_800822C4(D_800B27BC_ultraTimeLabel) >> 1), 0x72, 2);
        Hud_DrawTime_8005F9A8(0xF6, 0x8C, g->ultraTime);
    }

    Font_DrawString_8008231C(D_800F4518_stageName, 0x36, 0x52, 1);
    g2 = &D_800EC410_game;
    Hud_DrawTime_8005F9A8(0xF6, 0x5A, g2->bestTime);

    if (g2->stage != STAGE_BUZZ_ATTACK_1 && g2->stage != STAGE_BUZZ_ATTACK_2) {
        Hud_DrawRankIcon_8005F6BC(0xDE, 0x52, g2->bestTime, TimeAttack_RankTimes_80097F40(g2->stage));
    }
}

void Pause_DrawWobbleModel_800829C0(s32 x, s32 y) {
    SVECTOR *r;
    s32 *mdl;
    MATRIX m;

    r = (SVECTOR *)D_800E7DC0_projVerts;
    mdl = &D_800F4DC0_itemModel13;

    gte_ldOFXY(x << 16, y << 16);
    Matrix_Identity_8004639C(&m);
    m.t[0] = 0;
    m.t[1] = 0;
    m.t[2] = 0x800;
    r->vx = -rsin(D_800EC410_game.frame << 6) >> 4;
    r->vy = -rcos(D_800EC410_game.frame << 6) >> 4;
    r->vz = 0;
    RotMatrixZYX(r, &m);
    CompMatrix(&D_800AF180_aspectMatrix, &m, &m);
    Model_ProjectRigid_800161E0((GadgetModel *)mdl, &m, (s32 *)r);
    Model_EnvMapUVsRigid_80016D80((GadgetModel *)mdl);
#ifdef APE_NATIVE
    *(u8 *)((uintptr_t)psx_scratchpad + 0x3F4) = 2;
#else
    *(u8 *)0x1F8003F4 = 2;
#endif
    Model_DrawEnvMap_8001CE74(D_800EC410_game.ot, (struct ProjVertXY *)r, (BoundModel *)mdl);
    { s32 a = 0xC00000; s32 b = 0x800000; gte_ldOFX(a); gte_ldOFY(b); }
}

void Pause_HubStatusScreen_80082ACC(void) {
    u8 *buf;
    s32 len;
    s32 d;
    s32 t;
    u8 *p2;
    Game *g = &D_800EC410_game;

    Pause_DrawWobbleModel_800829C0(0x114, 0x70);
    d = (g->coins / 10);
    #ifdef APE_NATIVE
    buf = (u8 *)(uintptr_t)psx_scratchpad;
    #else
    buf = (u8 *)0x1F800000;
    #endif

    if (d == 0) {
        buf[0] = 0xF;
        len = 1;
    } else {
        buf[0] = DIG(d);
        len = 2;
    }

    d = (D_800EC410_game.coins % 10);
    buf[1] = DIG(d);

    if (Save_StageStatus_80096660(STAGE_SPECTER_LAND_A) > 0) {
        len += 3;
        buf[2] = 0x8D;
        buf[3] = 0x7A;
        buf[4] = 0x6A;
        buf[5] = 0;
    } else {
        buf[2] = 0;
    }

    Font_DrawString_8008231C(buf, 0x115 - len * 8, 0x84, 1);
    Pause_DrawWindow_80081FAC(0x1E, 0x1E, 0x130, 0xB0);
    Font_DrawString_8008231C(D_800B27A8_successRateLabel, 0x50, 0x50, 2);
    t = Save_CurrentScore_80098168();
    #ifdef APE_NATIVE
    buf = (u8 *)(uintptr_t)psx_scratchpad;
    #else
    buf = (u8 *)0x1F800000;
    #endif
    d = t % 10;
    t /= 10;
    buf[4] = DIG(d);
    buf[3] = 0xAC;
    d = t % 10;
    t /= 10;
    buf[2] = DIG(d);
    d = t % 10;
    t /= 10;
    buf[1] = DIG(d);
    d = t % 10;
    buf[0] = DIG(d);
    buf[5] = 0xBC;
    buf[6] = 0;
    if (buf[0] == 0x6A) {
        buf[0] = 0xF;
        if (buf[1] == 0x6A) {
            buf[1] = 0xF;
        }
    }

    Font_DrawString_8008231C(buf, 0x64, 0x64, 1);
    Font_DrawString_8008231C(D_800B2774_returnLabel + 2, 0x4A, 0xB4, 2);
    #ifdef APE_NATIVE
    p2 = (u8 *)(uintptr_t)psx_scratchpad;
    #else
    p2 = (u8 *)0x1F800000;
    #endif
    p2[0] = 0xA;
    p2[1] = 9;
    p2[2] = 0;
    Text_SetPos_8008DE90(0x36, 0xB4);
    #ifdef APE_NATIVE
    Text_Print_8008DEA8((u8 *)(uintptr_t)psx_scratchpad);
    #else
    Text_Print_8008DEA8((u8 *)0x1F800000);
    #endif
}

