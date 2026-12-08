#ifndef HUD_H
#define HUD_H
#include "libgpu.h"

// Types other files define, for the prototypes below.
struct Monkey;

// The HUD panel state: the single object D_800F4E70_hudPanels, 0x24 bytes (the
// last field used is the s32 at 0x20; the next symbol, D_800F4EA0_playerAnimSets,
// starts at +0x30). flags picks the panels Hud_Draw_8005E120 draws each frame;
// the Hud_Show* functions start a panel and its Hud_Draw* function slides it in,
// holds it and slides it out, then clears its bit. Several fields are also
// reached through absolute aliases, which stay as they are:
// D_800F4E72_hudChipPending = chipPending, D_800F4E84_hudLastDamage = lastDamage, D_800F4E88_hudOxygen = oxygen,
// D_800F4E8E_playerBlink = playerBlink,
// D_800F4E90_hudPanelFlags = flags.

// flags bits
#define HUD_CHIPS 0x01    // Game.energyChips counter (Hud_DrawChipCounter_80095A04)
#define HUD_HINTS 0x02    // shoulder-button hints (Hud_DrawButtonHints_80046BE4)
#define HUD_MONKEYS 0x04  // monkey counter (Hud_DrawMonkeyPanel_8009537C)
#define HUD_LIVES 0x08    // lives (Hud_DrawLivesPanel_80095770)
#define HUD_COOKIES 0x10  // cookies (Hud_DrawCookies_8005E4D8)
#define HUD_GADGETS 0x20  // gadget ring (Hud_DrawGadgets_800816F8)

typedef struct HudPanels {
    s16 chipTimer;          // 0x00 chip-counter frame count: 0x4B on show, done at 0x5B (Hud_DrawChipCount_8005FDA0)
    u8 chipPending;         // 0x02 chips not yet counted up; the counter shows Game.energyChips minus this (alias D_800F4E72_hudChipPending)
    u8 chipTickDelay;       // 0x03 frames to the next count-up tick (reset to 3)
    s16 hintsOffsetY;       // 0x04 y shift of the button hints while the lives panel slides (0; slide y - 0x1C in Hud_DrawLivesPanel, -0x14 in Hud_ShowLivesPanel, -0x1C in Pause_Run)
    u8 pad06[2];            // 0x06 no access in retail or the prototype
    s16 monkeyTimer;        // 0x08 monkey panel slide/hold timer (0x28 per phase)
    s16 monkeyPhase;        // 0x0A monkey panel phase: HUDPANEL_*
    s16 livesTimer;         // 0x0C lives panel slide/hold timer (0x28 per phase)
    s16 livesPhase;         // 0x0E lives panel phase, as monkeyPhase
    s16 livesFlash;         // 0x10 extra-life flash timer (0x34 from Hud_ShowLivesPanel_800956E0 flash)
    u8 pad12[2];            // 0x12 no access in retail or the prototype
    s16 lastDamage;                  // 0x14 the n (cookies taken) of the last Player_Damage_8005E720 call, nothing reads it (seen in game); alias D_800F4E84_hudLastDamage
    s16 unk16;                  // 0x16 set to 12 by Player_Damage_8005E720 together with lastDamage, never read or counted down (same evidence)
    s16 oxygen;             // 0x18 oxygen meter, 0..600 (Player_Update_800607E0; alias D_800F4E88_hudOxygen). The game's help text calls it the "oxygen meter" (PAL .bin 0x29FDB3); at 0 Spike takes Player_Damage(5)
    s16 oxygenDraining;     // 0x1A 1 while oxygen drains, 0 while it refills
    s16 unk1C;                  // 0x1C Hud_ShowCookies_8005E45C zeroes it (or caps it at 0x14 when the cookie panel is already up), Pause_Run sets 0x14; nothing reads it
    s16 playerBlink;        // 0x1E Spike's blink frames after a hit (alias D_800F4E8E_playerBlink)
    s32 flags;              // 0x20 HUD_* panel bits; 0x32 on room entry (alias D_800F4E90_hudPanelFlags)
} HudPanels;

// HudPanels.monkeyPhase and livesPhase (the same values in Hud_DrawMonkeyPanel_8009537C and
// Hud_DrawLivesPanel_80095770), seen at a stage start in Fossil Field room 0x01, both panels shown together on the
// row the stage start's player mode ended (Spike still in the stage start's own drop: PLAYER_STATE_FALL, then 0x25;
// never hurt); the Time Net put in his hand by a RAM write and cookies held at 5 by hand, no input before the panels
// were gone.
#define HUDPANEL_START 0                // from the code only: Hud_Show* writes it when not asked to hold (and sets
                                        // the panel's HUD flags bit); the panel's next draw sets the timer and moves
                                        // it to HUDPANEL_SLIDE_IN. Hud_Draw_8005E120 draws a panel only while its bit
                                        // is set and no cutscene is requested, and the monkey panel's draw returns at
                                        // once in Time Station, leaving it here. No row had it while a panel was drawn
#define HUDPANEL_SLIDE_IN 1             // from the show, 42 VSyncs: the panels rose into view from below the bottom
                                        // edge (a red shirt with "x 4" at the left, three heads with grey helmets at
                                        // the right) (seen in game)
#define HUDPANEL_SHOWN 2                // 82 VSyncs, still (seen in game); from the code Hud_Show* starts here when
                                        // asked to hold (the pause screen)
#define HUDPANEL_SLIDE_OUT 3            // 42 VSyncs: the panels sank below the bottom edge (seen in game)
#define HUDPANEL_DONE 4                 // not drawn; the panel's flags bit cleared two VSyncs after it began

// defined elsewhere; declared here for the prototypes below
struct RoomColour;
struct XStep24;

// src/game/ui/hud.c
#ifndef DECLARES_Room_BuildFadeTextures_8005E81C
extern void Room_BuildFadeTextures_8005E81C(RECT *rect, s32 idx, struct RoomColour col);
#endif
extern void Hud_DrawRankIcon_8005F6BC(s32 x, s32 y, u32 v, s16 *arr);
extern void Hud_DrawNumber_8005F8AC(struct XStep24 *x, s32 y, s32 value);
extern void Hud_Draw_8005E120(void);
extern void Hud_ShowCookies_8005E45C(s32 mode);
extern void Hud_DrawCookies_8005E4D8(void);
extern void Player_Damage_8005E720(s32 n);
extern void Player_AddCookies_8005E7C4(s32 n);
extern void Pad_DebugGraph_8005ECCC(void);
extern void Pad_DebugSticks_8005EF58(void);
extern void Hud_DrawMonkeyIcons_8005F310(s32 x, s32 y);
extern void Hud_DrawLivesIcon_8005F62C(s32 x, s32 y);
extern void Hud_DrawDigit_8005F7A0(s32 x, s32 y, s32 digit);
extern void Hud_DrawTime_8005F9A8(s32 x, s32 y, u32 t);
extern void Hud_DrawClockIcon_8005FCC4(s32 x, s32 y, s32 frame);
extern s32 Hud_DrawChipCount_8005FDA0(void);
extern void Hud_DrawFreezeGauge_8005FFF4(s32 t);
extern void Radar_DrawMonkeyInfo_80060468(struct Monkey *a);

// src/game/ui/hud_debug.c
extern void EmptyStub_8005E030(s32 unused0, s32 unused1);

// src/game/ui/message_window.c
#ifndef DECLARES_MessageWindow_IsOpen_8008E01C
extern unsigned char MessageWindow_IsOpen_8008E01C(void);
#endif
extern void MessageWindow_Reset_8008DFC0(void);
extern void MessageWindow_Open_8008DFCC(void);
extern void MessageWindow_SetText_8008E000(s32 text);
extern void MessageWindow_Update_8008E02C(void);

// src/game/ui/pause.c
#ifndef DECLARES_Pause_GetState_8007F634
extern signed char Pause_GetState_8007F634(void);
#endif
extern s32 Font_StringWidth_800822C4(u8 *str);
extern void Font_DrawString_8008231C(u8 *text, s32 x, s32 y, s32 palette);
extern void Pause_Open_8007F5CC(s32 mode);
extern void Hud_DrawGadgets_800816F8(void);
extern void Hud_ResetGadgetCursor_80081A10(void);
extern void Pause_DrawLabels_80081DE8(void);
extern void Pause_DrawWindow_80081FAC(s32 x, s32 y, s32 w, s32 h);
extern u8 *Pause_DrawCursor_800821B0(s32 x, s32 y, s32 width);
extern s32 Pause_Update_80082268(void);
extern void SetUnreadGlobal_80082310(s32 value);

// src/game/ui/text.c
#ifndef DECLARES_Text_NextGlyph_8008DE48
extern u8 *Text_NextGlyph_8008DE48(u8 *s, u16 *out);
#endif
extern void Text_Print_8008DEA8(void *s);
extern s32 Text_Width_8008DEFC(u8 *str);
extern void Text_DrawGlyph_8008DAB0(u16 ch, s32 pal, s32 unused);
extern void Text_SetPos_8008DE90(s16 x, s16 y);
extern s32 Text_WidthUntil_8008DF48(void *s, u16 stop);

// src/game/ui/countdown.c
extern void Countdown_SetDigit_80098410(s32 digit);
extern void Countdown_SetCoin_80098478(void);
extern void Countdown_Draw_800984C8(void);

// src/game/ui/pause_options.c
extern void Pause_OptionsInit_80082E10(void);
extern s32 Pause_OptionsScreen_80082E3C(void);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
extern HudPanels D_800F4E70_hudPanels;
#ifdef APE_NATIVE
#define D_800F4E72_hudChipPending  D_800F4E70_hudPanels.chipPending
#define D_800F4E84_hudLastDamage   D_800F4E70_hudPanels.lastDamage
#define D_800F4E88_hudOxygen       D_800F4E70_hudPanels.oxygen
#define D_800F4E8E_playerBlink     D_800F4E70_hudPanels.playerBlink
#define D_800F4E90_hudPanelFlags   D_800F4E70_hudPanels.flags
#else
extern s16 D_800F4E88_hudOxygen;
#ifndef DECLARES_D_800F4E90_hudPanelFlags
extern s32 D_800F4E90_hudPanelFlags;
#endif
#endif

// Pause menu states (PauseState.state in pause.c, Pause_Open_8007F5CC's argument), seen in game after each press.
// 0 from the code: Pause_Update_80082268 runs nothing while 0 and Pause_Run's
// loop ends when the state returns to 0.
#define PAUSE_STATE_CLOSED 0
#define PAUSE_STATE_RING_OPENING 1  // the ring spinning in
#define PAUSE_STATE_RING 2          // the idle ring
#define PAUSE_STATE_RING_CLOSING 3  // the ring spinning out
#define PAUSE_STATE_QUIT 4          // "QUIT: Exit this stage?"
#define PAUSE_STATE_GADGETS 10      // "SELECT GADGET" (also opened directly by Select)
#define PAUSE_STATE_STATUS 11       // "STATUS"
#define PAUSE_STATE_OPTIONS 12      // "OPTIONS"

// Pause_SetLabelLayout_80081C30's layouts, from the code (pause.c): 1 puts the four labels on the ring, 2-5 move one label to the title
// position (0x78, 0x1E). Each is set with its state (pause.c): GADGETS with PAUSE_STATE_GADGETS, STATUS with
// PAUSE_STATE_STATUS, QUIT with PAUSE_STATE_QUIT, OPTIONS with PAUSE_STATE_OPTIONS. 0 stays a number.
#define PAUSE_LAYOUT_RING 1
#define PAUSE_LAYOUT_GADGETS 2
#define PAUSE_LAYOUT_STATUS 3
#define PAUSE_LAYOUT_QUIT 4
#define PAUSE_LAYOUT_OPTIONS 5

// Pause_Update_80082268's results that ingame.c acts on (from the code, and the QUIT screen was seen in game): QUIT ->
// Yes returns 3 (-> TRANSITION_LEVEL_SELECT) and Retry returns 2 (-> TRANSITION_RETRY).
#define PAUSE_RESULT_RETRY 2
#define PAUSE_RESULT_QUIT 3

// The message window's states (MessageWindow.state, message_window.c). From the code:
// Reset stores 0 and Update does nothing while 0; Open stores 1 and the frame slides in; 2 when the slide-in ends with
// text, or after a page; the text's 0x0F glyph stops a page (3, waits for a button) and its 0x00 glyph ends it (4,
// draws the prompt and waits); a button at the end starts the slide-out (5), which ends in 0.
#define MESSAGE_WINDOW_CLOSED 0
#define MESSAGE_WINDOW_OPENING 1
#define MESSAGE_WINDOW_TEXT 2
#define MESSAGE_WINDOW_PAGE_WAIT 3
#define MESSAGE_WINDOW_END 4
#define MESSAGE_WINDOW_CLOSING 5

#endif
