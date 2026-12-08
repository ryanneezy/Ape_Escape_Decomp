#ifndef GAME_H
#define GAME_H

#include "libgpu.h"
#include "ottag.h"
#include "roomids.h"
#include "stageids.h"

// D_800EC410_game: the main game block (0x82E0 bytes; D_800F46F0_monkeyAttachModels follows).
//   0x0000-0x80FF  graphics: packet cursor, ordering table, the two draw buffers
//   0x8100-0x819B  game state: mode, level, room, exit reason, lives, clock, monkey counts
//   0x819C-0x82DF  the loaded room: file pointers set by Room_Enter_80031B80, the camera, counts
// D_800F4410_gameHi (= +0x8000) and D_800EC414_gamePrim (= .prim) are separate alias symbols
// the original code also uses.

// One draw buffer: DRAWENV, DISPENV, the 4096-entry ordering table, then the
// base of the buffer's packet area (loaded into Game.prim on a buffer swap).
typedef struct DrawBuffer {
    DRAWENV draw;           // 0x00
    DISPENV disp;           // 0x5C
    u32 ot[0x1000];         // 0x70
    u32 otTerm;             // 0x4070 terminator packet: 0xFFFFFF, ot[0] links to it (Gfx_SwapBuffers_8005DF78); HUD, debug and
                            //      text draws also link prims onto it as the front-most slot, and Pause_Run_8007FAB0 DrawOTags it alone
    void *primBase;         // 0x4074 set by Gfx_InitBuffers_8005D00C (and bns/000000 Cutscene_EndScene_80136A38), loaded into prim by Gfx_SwapBuffers_8005DF78 (and bns/007000 Boot_ShowScreen1_801362A8)
} DrawBuffer;

// The same buffer seen from its ordering table (the tag24.h `&buf->ot[0xFFF]` idiom):
// (OtBuf *)D_800EC410_game.db[i].ot.
typedef struct OtBuf {
    u32 ot[0x1000];
    u32 otTerm;                     // DrawBuffer.otTerm
    u8 pad[sizeof(DrawBuffer) - sizeof(u32) * 0x1001];
} OtBuf;

// The same view with the ordering-table entries as OtTag (include/ottag.h): code that links primitives into
// db[i].ot through the tag's bitfields (Screen_Darken_800469B0, the debug and HUD draws).
typedef struct OtTagBuf {
    OtTag ot[0x1000];               // DrawBuffer.ot
    u8 pad[sizeof(DrawBuffer) - sizeof(OtTag[0x1000])];
} OtTagBuf;

// Level clear status: Game.clearStatus and D_800DFD30_stageStatus[level] (Save_StageStatus_80096660).
// Stage_UpdateClearStatus_80097CDC sets 1 once monkeysCaught >= monkeysToCatch and 2 once it reaches
// stageMonkeys. The briefing (bns 021800 Briefing_DrawStageInfo) prints "This stage has been CLEARED"
// for 1 and "COMPLETED" for 2 (PAL .bin 0x40E50AA / 0x40E50BF); the help text says a stage is
// "completely cleared" when every monkey is caught (0x2BBFB7).
// Game.arcadeGame values; each pad in Time Station room 0x5B sets one, and the game that
// opens shows its own title screen (seen in game)
#define ARCADE_SKI_KIDZ_RACING 0    // MINI1, exit reason 21, "SKI KIDZ RACING" title
#define ARCADE_SPECTER_BOXING 1     // MINI2, exit reason 21, "SPECTER BOXING" title
#define ARCADE_GALAXY_MONKEY 2      // bns.0C4800, exit reason 30 -> game mode 0x21, "GALAXY MONKEY" title

// Game modes: Game.gameMode, the index into D_800AFB10_modeTable {handler, overlay file} that Game_Main_8005BDE0
// runs. Names from the mode table's handlers and what each mode was seen doing in
// game. Modes 1 (a second boot entry), 4 (an empty stub) and 0x22 (in-game, reached only from the
// title's dead debug exit) have no name.
#define GAME_MODE_BOOT 0x00                 // Boot_Main_80136000 (bns.007000), the mode after reset
#define GAME_MODE_BOOT_BOXING 0x02          // Boot_RunBoxing_801368A4: runs MINI2 (boxing), then the title
#define GAME_MODE_TITLE 0x03                // Title_Main_80136000 (bns.009800)
#define GAME_MODE_SOUND_TEST 0x05           // SoundTest_Main_80136000 (bns.00B800)
#define GAME_MODE_DEBUG_MINIGAME_MENU 0x06  // DebugMinigameMenu_Main_8008D2D0
#define GAME_MODE_STAGE0_DEMO 0x07          // Stage0Demo_Main_80136000 (bns.00C800), never set
#define GAME_MODE_BRIEFING_FIRST 0x08       // Briefing_Main_8013683C on a stage's first visit (with Briefing_Intro)
#define GAME_MODE_LEVEL_SELECT 0x09         // LevelSelect_Main_8013606C (bns.027800)
#define GAME_MODE_BRIEFING 0x0A             // Briefing_Main_8013683C, a stage already visited
#define GAME_MODE_STAGE 0x0B                // Game_InGame_8005BF90: playing a stage
#define GAME_MODE_RESULTS 0x0C              // Results_Main_80136208 (bns.01D800): "ALL CLEAR!"
#define GAME_MODE_TIME_STATION 0x0D         // Game_InGame_8005BF90 in the Time Station (rooms 0x58-0x5B)
#define GAME_MODE_CARD_FILES 0x0E           // CardMenu_Main_80136AB8 (bns.00E000): the memory card File 1-4 screen
#define GAME_MODE_GAME_OVER 0x0F            // GameOver_Main_80136208 (bns.02B800)
#define GAME_MODE_NEW_GADGET 0x10           // NewGadget_Main_80136208 (bns.02D000)
#define GAME_MODE_TRAINING 0x11             // Game_InGame_8005BF90 in a gadget's training room (0x5C-0x62)
#define GAME_MODE_TIME_ATTACK_BRIEFING 0x12 // Briefing_Main_8013683C: "TIME ATTACK!"
#define GAME_MODE_TIME_ATTACK 0x13          // Game_InGame_8005BF90: a stage in Time Attack
#define GAME_MODE_TIME_ATTACK_RESULTS 0x14  // Results_Main_80136208: "Clear Time / Best Time"
#define GAME_MODE_CARD_MENU 0x15            // CardMenu_RunMenu_80136ED8: PocketStation / MEMORY CARD / Monkey Book
#define GAME_MODE_POCKETSTATION 0x16        // CardMenu_RunPocketStation_8013C810
#define GAME_MODE_RACE_BRIEFING 0x17        // Briefing_Main_8013683C before a Buzz Attack race
#define GAME_MODE_RACE 0x18                 // Game_InGame_8005BF90: a Buzz Attack race (rooms 0x13 / 0x24)
#define GAME_MODE_RACE_RESULTS 0x19         // Results_Main_80136208: "Spike wins!"
#define GAME_MODE_CUTSCENE 0x1A             // Cutscene_Main_80137B40 (bns.000000): scene Game.cutscene
#define GAME_MODE_FMV 0x1B                  // FmvPlayer_Main_801385B0 (bns.0CF000)
#define GAME_MODE_MONKEY_BOOK 0x1C          // MonkeyBook_Main_80136AB8 (bns.0D2000)
#define GAME_MODE_CREDITS_END1 0x1D         // Credits_Main_80136000 with D_80137840_loadListEnd1: after scene 4 (END1), then scene 5
#define GAME_MODE_CREDITS_END2 0x1E         // Credits_Main_80136000 with D_80137860_loadListEnd2: after exit reason 29, then scene 6
#define GAME_MODE_NOTICE 0x1F               // NoticeScreen_MainNotice_80136000 (bns.0D8000)
#define GAME_MODE_NOTICE_PICTURE 0x20       // NoticeScreen_MainPicture_8013668C
#define GAME_MODE_GALAXY_MONKEY 0x21        // GalaxyMonkey_Main_80137694 (bns.0C4800)
#define GAME_MODE_CARD_SAVE_PROMPT 0x23     // CardMenu_Main_80136AB8: the save prompt after cutscene 6
#define GAME_MODE_ATTRACT_DEMO 0x24         // Game_InGame_8005BF90: the title's attract demo (rooms 0x63-0x67)

// Game.freezeFlags bits: each pauses one system's update while set (the readers: Camera_MoveCurrent,
// Radar_UpdateGadget, StunClub, Collision_Update test bit 0, Monkeys_Update bit 1, Zako_Update bit 2, RoomObjs_Update
// and Mechanisms bit 3). Event cameras store 7, Player_SetMode(PLAYER_MODE_LOCK_FREEZE) 0xE, a stage exit -1.
#define FREEZE_PLAYER 0x1       // Spike, the camera and the gadgets
#define FREEZE_MONKEYS 0x2
#define FREEZE_ZAKO 0x4
#define FREEZE_ROOM_OBJS 0x8    // room objects and mechanisms

// Story cutscene scenes: Game.cutscene, played in GAME_MODE_CUTSCENE. Named after each scene's files on the disc
// (\DEMO\OP.ALL / .STR ..., the D_8013C100_scenes table of bns.000000); the debug menu lists the
// same names.
#define CUTSCENE_OP 0
#define CUTSCENE_INTER 1
#define CUTSCENE_TITLE 2
#define CUTSCENE_TAKEOFF 3
#define CUTSCENE_END1 4
#define CUTSCENE_END2 5
#define CUTSCENE_END3 6
#define CUTSCENE_JUNGLE 7
#define CUTSCENE_SFIN_D2 8

// Transition requests: Game_Transition_8005D130's first argument, kept in Game.transitionReq (its low byte; the code
// also ORs flag bits 0x2000-0x8000 into it). Game_Transition runs each request's start, Game_UpdateExit_8005D8C0 its
// per-frame part, and Game_InGame_8005BF90 maps the last one to the next game mode. What each does, from the code and
// from runs in the game. Requests 0x1A, 0x1B, 0x1D,
// 0x1F and 0x21 have no name: each comes from one place and leads to a race result, a cutscene or the credits.
#define TRANSITION_STAGE_ENTER 0x01     // enter the stage's first room (Stage_EnterRoom, Room_Enter, fade in)
#define TRANSITION_DOOR_ENTERED 0x02    // the next room through a door has loaded
#define TRANSITION_PLAYING 0x03         // playing; Game_UpdateExit checks the room's trigger zones
#define TRANSITION_DOOR_ZONE 0x04       // inside a door's trigger zone, the CD seeking its room
#define TRANSITION_DOOR_READY 0x05      // inside a door's trigger zone, the CD at its room
#define TRANSITION_DOOR_LOADING 0x06    // going through the door: waits for Load_Poll, then TRANSITION_DOOR_ENTERED
#define TRANSITION_LEVEL_SELECT 0x07    // the Time Station pad or the pause menu's QUIT -> GAME_MODE_LEVEL_SELECT
#define TRANSITION_RESULTS 0x08         // the stage is over -> the results modes
#define TRANSITION_GAME_OVER 0x09       // a death with no lives left -> GAME_MODE_GAME_OVER
#define TRANSITION_DEATH 0x0A           // Spike died: takes a life, then TRANSITION_GAME_OVER or TRANSITION_RESPAWN
#define TRANSITION_RESPAWN 0x0B         // after a death with lives left
#define TRANSITION_CAPTURE 0x10         // a monkey caught (Player_Update; Game.monkeysCaught + 1)
#define TRANSITION_STAGE_CLEAR 0x12     // the stage's goal met (the last required capture, a boss beaten, the race goal):
                                        //      camera script 4, BGM fade-out
#define TRANSITION_LEAVE_STAGE 0x13     // reached the stage's exit: warp out for 0x50 frames, then 0x14
#define TRANSITION_LEAVE_STAGE_END 0x14 // then TRANSITION_RESULTS
#define TRANSITION_ARCADE 0x15          // a Time Station arcade pad: Minigame_Run(Game.arcadeGame)
#define TRANSITION_TRAINING_DONE 0x16   // a training room's exit zone: Training_Complete, Training_ExitRoom
#define TRANSITION_CARD_MENU 0x17       // the Time Station memory card pad -> GAME_MODE_CARD_MENU
#define TRANSITION_ARRIVAL 0x18         // stage arrival event camera (EventCam_StartSequence)
#define TRANSITION_STAGE_START 0x19     // the start countdown (3-2-1-GO in timed stages), then TRANSITION_PLAYING
#define TRANSITION_RETRY 0x1C           // the pause menu's Retry: the stage's first room again
#define TRANSITION_GALAXY_MONKEY 0x1E   // the Galaxy Monkey pad -> GAME_MODE_GALAXY_MONKEY
#define TRANSITION_DEMO_END 0x20        // the attract demo ends: its input ran out (Demo_NextInput_80013120) or Spike died
                                        //      in its stage 0x21 -> cutscene 2 (TITLE)
#define TRANSITION_DEMO_ABORT 0x22      // a button pressed during the attract demo -> GAME_MODE_TITLE

// Game.transitionKind. 1 seen in game: a stage started from the level select runs kind 1, its timer 0x30 counting down
// while the picture fades in from black. 0 from the code: Transition_Update does nothing for it and every finished
// transition stores it. 2, 3 and 4 seen in game: 4 after a door (TRANSITION_DOOR_ENTERED; the timer went 23 -> 1 over
// 45 VSyncs, then kind 0; the wipe, Transition_DrawWipe_80079F2C, is from the code); 2 going to the level select and 3
// going to a respawn, both started by calling Game_Transition_8005D130 by hand (codes 7 and 0xB): the timer counted
// 1 -> 47 over 94 VSyncs, then kind 0 (not on screen: the fade is from the code, and so is 3 unloading the sound
// before the screen is cleared).
#define TRANSITION_KIND_NONE 0
#define TRANSITION_KIND_FADE_IN 1
#define TRANSITION_KIND_FADE_OUT 2
#define TRANSITION_KIND_FADE_OUT_RESPAWN 3
#define TRANSITION_KIND_WIPE_IN 4

// Game.queryMode, from the code: a collision query's shape filter. PROBE: Collision_ShapeFilter_80079A88 accepts every
// shape, and the probe-only ground shapes (Ground_ShapeProbeStrip_8004E464, _StripOffset_8004E65C, _Diagonal_8004E918)
// give a height only in it; Player_TryLedgeGrab_80063F24 and RoomObj_ProbeGround_8008B484 set it before their ground
// reads, and Collision_UpdateAttack_800780E8 around its surface query for every attack type but 7. NORMAL: the filter
// takes a shape that needs the query's flag only when the flag is set, and the probe-only shapes give no height;
// Ground_FindFloor_8004D8E0 writes it at its end and on its out-of-grid return, and UpdateAttack after its query.
// PAIRED: the filter takes a shape that needs the flag only with the flag and any other shape only without it, and the
// probe-only shapes give no height (as in NORMAL); UpdateAttack writes it around its surface query for attack type 7
// (that query runs only for some owner kinds: the player's and kind 5's types 6 / 7 / the punch, a net target's type 7,
// a kind-4 owner's attack with bits 0xC00, and only when the attack shape has made no contact first), and
// EnemyShots_Update_80059FC4 on every update of a shot's step 6, before the ground read it makes on every second one.
// Collision_Init's write of 0 (one statement with another field) stays a number.
#define GAME_QUERY_NORMAL 0
#define GAME_QUERY_PROBE 1
#define GAME_QUERY_PAIRED 2


#define CLEAR_STATUS_NONE 0
#define CLEAR_STATUS_CLEARED 1
#define CLEAR_STATUS_COMPLETED 2

// Item types: Item_Collect_80078A78(type), Items_Spawn_80083914 / Items_Drop_80083B78, D_800BF060_items.
// What Item_Collect does with each, and the game's help-text name where there is one:
#define ITEM_COOKIE 1           // Player_AddCookies(1); "cookies ... show your health" (PAL .bin 0x2B91C4)
#define ITEM_LIFE 2             // lives + 1 (capped at 100); name from the code, no help text
#define ITEM_ENERGY_CHIP 3      // energyChips + 1 ("Energy Chips", 0x2BA44B); in Time Attack (game mode 0x13) adds clock-freeze time instead
#define ITEM_COIN 4             // coins + 1 (capped at 60) and Save_AddRoomCoin; the help text has "Specter Coins" (0x2BB686), not tied to this item by code
#define ITEM_ENERGY_CHIP_5 5    // energyChips + 5; in Time Attack adds clock-freeze time instead
#define ITEM_FLASH_BULLET 6     // slingAmmoFlash + 1 (up to slingFlashMax); help text 0x2986E7: other bullets are refilled from items
#define ITEM_GUIDED_BULLET 7    // slingAmmoGuided + 1 (up to slingGuidedMax)

typedef struct Game {
    u32 frame;                      // 0x0000 frame counter
    void *prim;                     // 0x0004 packet write cursor (D_800EC414_gamePrim)
    u32 *ot;                        // 0x0008 current ordering table
    s32 bufIdx;                     // 0x000C draw buffer being built (0/1)
    DrawBuffer db[2];               // 0x0010
    s32 freezeFlags;            // 0x8100 systems paused: bit 0 Spike/camera/gadgets, bit 1 monkeys, bit 2 ZAKO, bit 3 room objects and mechanisms; 7 while an event camera plays, 1 on stage entry, -1 while exiting
    s32 unk8104;                    // 0x8104 returned by Unused_GetGame8104_8005E00C (no caller); nothing writes it
    u8 stageName[0x20];             // 0x8108 glyph bytes (ASCII - 0x31): Briefing_Main_8013683C (bns.021800) copies the
                                    //      whole NUL-terminated name here (up to 18 characters plus the NUL, e.g.
                                    //      "Monkey Hot Springs"), Pause_StatusScreen_8008242C draws it from
                                    //      D_800F4518_stageName. The prototype's buffer was 16 bytes: its gameMode
                                    //      follows the name directly
    u16 gameMode;                   // 0x8128 GAME_MODE_*
    u16 stageKind;                  // 0x812A Room_Kind_80010CA4(room id) (Room_Enter_80031B80)
    u16 stage;                      // 0x812C
    u16 room;                       // 0x812E room to enter / current room
    u16 roomCount;              // 0x8130 rooms in the level (level table byte 0); 1 in the demo level 0x21
    u16 entrance;                   // 0x8132 Game_Transition's third argument
    union {
        u8 b;
        u16 h;
    } transitionReq;                // 0x8134 the last Game_Transition_8005D130 request code, which Game_InGame then acts on: entry codes

                                    //        (1 stage start, 2 room entered), 3 playing, door/exit/death codes. Only Game_Transition writes it
                                    //        (seen in game). Read as a byte or a halfword
    u16 clearStatus;            // 0x8136 level clear status (CLEAR_STATUS_*): 0 not cleared, 1 CLEARED, 2 COMPLETED (D_800DFD30_stageStatus[level]). In Stage_UpdateClearStatus_80097CDC's default case 1 = required monkeys caught and 2 = every monkey caught; levels 0x11, 0x16 and 0x18-0x1D give 1 without the required monkeys, and level 0x1E always gives 2
    u16 transitionKind;             // 0x8138 transition kind (1-4), set by Game_Transition, run by Transition_Update. Seen in game: kind 1 = fade in from black when a stage starts (timer 0x30 counting down one per game frame)
    s16 transitionTimer;            // 0x813A transition timer
    u16 savedBufIdx;                // 0x813C bufIdx saved during a transition
    u16 showCurBufOnce;                    // 0x813E Game_Transition reason 6 sets 1 with savedBufIdx = bufIdx; Game_InGame shows db[bufIdx] once and clears it, then db[savedBufIdx]
    u8 vibration;               // 0x8140 vibration option (1 = on)
    u8 remoteVib;               // 0x8141 debug OPTION MENU "Remote VIB" toggle; nothing else reads it
    u16 stereo;                 // 0x8142 sound output option (1 = stereo, 0 = mono)
    u16 lives;                      // 0x8144
    s32 stageClock;                 // 0x8148 PAL frames (Hud_DrawTime)
    s32 bestTime;                   // 0x814C for the current level
    s32 nextRankTime;           // 0x8150 Time Attack: the next rank time to beat (TimeAttack_RankTimes entry), -1 outside mode 0x12 or once every rank is beaten. The pause STATUS page draws it under "Target Time" (D_800B279C_targetTimeLabel, SCES_015.64 file 0xA2F9C)
    s32 ultraTime;              // 0x8154 Time Attack: the rank table's fourth time (+6), set only when every rank is beaten; else -1. The pause STATUS page draws it under "Ultra time" (D_800B27BC_ultraTimeLabel, SCES_015.64 file 0xA2FBC) when nextRankTime is -1
    u16 playerMode;             // 0x8158 Spike's mode (Player_SetMode argument): 0 normal, 1/3 riding a vehicle, 2 riding (Specter Land), 5 climb, 6 segment, 7 grabbed, 8 capture, 10 idle anim, 12/13 stage warp-in / warp-out
    u16 inputLock;                    // 0x815A input lock: 0xB while player mode 0xB or 0xE (Player_SetMode), cleared by mode 0, Player_EndFreeze (end of hint playback) and Room_Enter; readers test ==0xB to block pause, gadgets, the tank cannon/MG and more. Not freezeFlags
    u16 slingFlashMax;              // 0x815C cap on slingAmmoFlash (Item_Collect_80078A78)
    u16 slingGuidedMax;             // 0x815E cap on slingAmmoGuided (Item_Collect_80078A78)
    u16 gameOvers;              // 0x8160 game-over count, saturating at 0xFF, kept in the save
    u16 cutscene;                   // 0x8162 scene for mode 0x1A
    u16 demoIdx;                    // 0x8164 attract demo
    u16 arcadeGame;                 // 0x8166 arcade game (ARCADE_*): set by the room 0x5B pads in the Time Station overlay (bns.0C3000), which also start exit reason 21 (0 / 1) or 30 (2). Seen in game from the title screens each pad opens
    u16 zakoKills;              // 0x8168 ZAKO kills in the level (read by Mechanism_ZakoKillTriggerUpdate_8013D8A8)
    s16 monkeyBookStageIdx;     // 0x816A the Monkey Book's level index (D_801391BA_stageIdx, into its D_80139200_stageOrder) stored when the book closes; 0 on a new game; no reader found
    s16 libCryptFailed;         // 0x816C 1 when the LibCrypt key-sector check fails; the title menu then ignores input
    s16 monkeysCaught;              // 0x816E this stage
    s16 energyChips;                // 0x8170 Energy Chips collected; items 3/5 add 1/5 (Item_Collect_80078A78), 100 give a life. Named "Energy Chips" in the game help text (PAL .bin 0x2BA44B); seen in game: pickups raise it by 1 and 5 and the HUD chip counter shows it
    s16 coins;                  // 0x8172 coins collected, capped at 60 (Item_Collect item 4). The game's help text: Specter Coins "open up the mini games" (PAL .bin 0x2BB686); the link to this counter is not tied by code
    u8 savedMonkeyStates[8];        // 0x8174 copied back to D_800E55C0_monkeys[i].state
    u8 pad817C[0x10];               // 0x817C no access in retail; the prototype has the same 16 bytes between
                                    //      savedMonkeyStates and totalMonkeys and does not touch them either
    s16 totalMonkeys;               // 0x818C developer menu "total monkeys"
    s16 stageMonkeys;           // 0x818E monkeys in the level (Stage_MonkeyCount; 24 for Specter Land); catching them all = clear status 2
    s16 monkeysToCatch;             // 0x8190 HUD monkey heads
    s16 stageCoins;             // 0x8192 coins in the level (level table byte 3; summed over levels 0x18-0x1D)
    struct StageSection2 *unk8194;  // 0x8194 the stage-file section at 0x80154000 + [0x801544CC], stored by Stage_EnterRoom_80096794; no reader
    s32 unk8198;                    // 0x8198 no access in retail or the prototype
    struct RoomFileHdr *roomHeader; // 0x819C the current room's header: 0x80154000 + entry 3 of the room file's table, set on every
                                    //        Room_Enter; its flag word differs between rooms of one level (seen in
                                    //        game)
    void *roomMap;                  // 0x81A0 room map header (w, h, n, data)
    u8 *playerModel;            // 0x81A4 Spike's model in the player data file (0x80103000)
#ifdef APE_NATIVE
    uintptr_t playerAnim;              // 0x81A8 Spike's animation data (widened for 64-bit)
#else
    s32 playerAnim;                 // 0x81A8 Spike's animation data
#endif
#ifdef APE_NATIVE
    uintptr_t monkeyLods[4];          // 0x81AC monkey model per level of detail (widened)
    uintptr_t monkeyAnimA;            // 0x81BC monkey animation data (widened)
    uintptr_t monkeyAnimB;            // 0x81C0 (widened)
#else
    s32 monkeyLods[4];              // 0x81AC monkey model per level of detail
    s32 monkeyAnimA;                // 0x81BC monkey animation data
    s32 monkeyAnimB;                // 0x81C0
#endif
    u8 pad81C4[0x40];               // 0x81C4 no access in retail or the prototype, whose Game has these bytes too
    u16 *gadgetModels;          // 0x8204 gadget model table in the player data file (count+1, then offsets); bound to D_800EC120_gadgetModels[], the last to the Time Net
    s32 *itemModelTable;            // 0x8208 item model offset table in the player data file (count, then offsets; Player_Init hdr[6]); bound to D_800F4CF0_itemModels[]
    s32 *monkeyAttachModelTable;    // 0x820C monkey-attach model offset table in the player data file (count, then offsets; Player_Init hdr[8]); bound to D_800F46F0_monkeyAttachModels[]
    void *floorNodes;           // 0x8210 floor nodes of the room map (20 bytes: y, height, box, next, shape), chained from floorGrid cells
    struct RoomObj *roomObjs;       // 0x8214 roomObjCount entries
    s16 *floorGrid;             // 0x8218 grid of starting floor-node indices; read only by Ground_FindFloor_8004D8E0 and Ground_FindNode_8004F708 (seen in game)
    struct PathNode *pathNodes;     // 0x821C
    struct LinkNode *links;         // 0x8220
    void *mechanismGroups;            // 0x8224 room-file section 4: groups of the room's mechanism table, {count, unk2, first}; read only by
                                    //        the Mechanisms_* functions, written by Room_Enter (seen in game)
    struct Mechanism *mechanisms; // 0x8228 the entries the groups index; each is passed to its mechanism's init and update fn (seen in game)
    void *modelTable;               // 0x822C
    struct ModelPlacement *modelPlacements; // 0x8230 {u16 model, rot, x, y, z, pad} x modelCount
    void *soundFile;            // 0x8234 the stage sound file at 0x80146000 (its offsets +0x14-+0x24 are relocated; +0x20/+0x14 and +0x24/+0x18 are opened as banks, +0x1C is bgmSeq)
    s32 bgmSeq;                 // 0x8238 BGM sequence data passed to Snd_OpenSeq; Room_Enter copies the room's sequence into it
    void *stageData;                // 0x823C 0x80154000
    void *triggerZones;             // 0x8240 0x28 bytes each, triggerZoneCount
    u16 gadgetModelCount;       // 0x8244 gadget models bound to D_800EC120_gadgetModels (gadgetModels[0] - 1)
    u16 unk8246;                    // 0x8246 set 6 by Player_Init_8003274C; nothing reads it
#ifdef APE_NATIVE
    uintptr_t monkeyData;              // 0x8248 Monkeys_InitRoom (widened for 64-bit)
#else
    s32 monkeyData;                 // 0x8248 Monkeys_InitRoom
#endif
    void *zakoData;                 // 0x824C
    void *itemData;                 // 0x8250 the room's .ITM file
    void *effData;                  // 0x8254 room-file section 9 (Room_Enter): when present a list tagged ".EFF" (count, then 16-byte
                                    //        {x, y, z, reload} points) that the drip/drop mechanism inits read; otherwise it points at the file base
                                    //        (seen in game)
    void *cameraData;               // 0x8258 -> D_800E6990_cameraCtl
    struct CameraTable *cameraTable; // 0x825C 0x80102800
    SVECTOR cameraEye;              // 0x8260 D_800F4670_cameraEye
    SVECTOR cameraAt;               // 0x8268 D_800F4678_cameraAt
    u16 unk8270;                    // 0x8270 set 0 by Room_Enter_80031B80; nothing reads it
    u8 pad8272[0x12];               // 0x8272 no access in retail or the prototype, whose Game has these bytes too
    u32 cameraArea;                 // 0x8284 Room_AreaAt_80079858(eye)
    s32 modelCount;                 // 0x8288 D_800B4E24_roomModels entries
    s16 roomObjCount;               // 0x828C
    s32 mechanismGroupCount;          // 0x8290 groups in mechanismGroups (seen in game)
    s32 triggerZoneCount;           // 0x8294
    s16 floorIgnoreObj;         // 0x8298 room object skipped by Ground_FindFloor (the object doing the query), -1 none
    u16 pad829A;                // 0x829A no access in retail or the prototype, whose Game has these bytes too
    s16 areaObj;                // 0x829C index of the kind-9 area box found by Room_AreaAt, -1 none
    s16 queryMode;              // 0x829E collision query mode: GAME_QUERY_*; Ground_FindFloor resets it
    s16 skipAreaFloor;          // 0x82A0 1 = the next Ground_FindFloor skips its Room_AreaAt floor pass; reset after each query
    u8 pad82A2[6];              // 0x82A2 no access in retail or the prototype, whose Game has these bytes too
    s32 gridW;                      // 0x82A8
    s32 gridH;                      // 0x82AC
    s32 gridHalfX;                  // 0x82B0 << 8
    s32 gridHalfZ;                  // 0x82B4 << 8
    s32 unk82B8;                // 0x82B8 Game_InGame subtracts it from VSync(1) for D_800B9870_frameTime (never read); nothing writes it (reads 0 in play)
    s32 pad82BC;                // 0x82BC no access in retail or the prototype, whose Game has these bytes too
    u16 unk82C0;                    // 0x82C0 set 0 by Room_Enter_80031B80; nothing reads it
    u16 debugText;              // 0x82C2 debug text enable: DebugText_Printf is silent while 0; DebugText_PrintfForced / DebugMenu_Run force 1; some overlays OR in 2
    s32 pad82C4;                // 0x82C4 no access in retail or the prototype, whose Game has these bytes too
    Bytes4 monColor;                // 0x82C8 debug "MON COL" window R/G/B (DebugMenu_SetupMonColor, alias D_800F46D8_monColor; DebugMenu_DrawColorSwatch draws it); Room_Enter copies D_800AE9F4_monColorByRoom[room % 9] (room id) into it; no gameplay reader
    u8 colTest[6];                  // 0x82CC debug "COLTEST" window bytes TYPE/LEVEL/SPEC/DOWN/HBAK/RAD (DebugMenu_SetupColTest, alias D_800F46DC_colTest); no gameplay reader
    u8 pad82D2[2];                  // 0x82D2 no access in retail or the prototype, whose Game has these bytes too
    s8 selEra;                      // 0x82D4 level-select row cursor: each row of up to 3 levels has an on-screen title, e.g.
                                    //        "Prehistoric Era", "Ice age", "Dimension" (seen in game with the
                                    //        cursor written)
    s8 selStage;                    // 0x82D5
    u8 selAdvance;              // 0x82D6 1 = level select presses Right once on entry (moves the cursor to the next level), then clears it; set by the results screen
    s32 lastIdleAnim;           // 0x82D8 last idle animation variant (0-7) Spike played; the next pick skips it
    s32 pad82DC;                // 0x82DC no access in retail or the prototype, whose Game has these bytes too
} Game;

// D_800F4410_gameHi: the game block seen from its alias symbol at +0x8000. Only the fields
// the code reaches through the alias are here, under Game's names and types, at Game's offset - 0x8000.
typedef struct GameHi {
    u8 pad0[0x100];                 // 0x00 Game.db (reached through Game)
    s32 freezeFlags;                // 0x100 Game.freezeFlags (0x8100)
    s32 unk8104;                    // 0x104 Game.unk8104 (0x8104)
    u8 pad108[0x20];                // 0x108 Game.stageName (reached through Game)
    u16 gameMode;                   // 0x128 Game.gameMode (0x8128)
    u8 pad12A[0x4];                 // 0x12A Game.stageKind/stage (reached through Game)
    u16 room;                       // 0x12E Game.room (0x812E)
    u8 pad130[0x4];                 // 0x130 Game.roomCount/entrance (reached through Game)
    union {
        u8 b;
        u16 h;
    } transitionReq;                // 0x134 Game.transitionReq (0x8134)

    u16 clearStatus;                // 0x136 Game.clearStatus (0x8136)
    u16 transitionKind;             // 0x138 Game.transitionKind (0x8138)
    s16 transitionTimer;            // 0x13A Game.transitionTimer (0x813A)
    u8 pad13C[0x4];                 // 0x13C Game.savedBufIdx/showCurBufOnce (reached through Game)
    u8 vibration;                   // 0x140 Game.vibration (0x8140)
    u8 remoteVib;                   // 0x141 Game.remoteVib (0x8141)
    u16 stereo;                     // 0x142 Game.stereo (0x8142)
    u16 lives;                      // 0x144 Game.lives (0x8144)
    s32 stageClock;                 // 0x148 Game.stageClock (0x8148)
    s32 bestTime;                   // 0x14C Game.bestTime (0x814C)
    u8 pad150[0x8];                 // 0x150 Game.nextRankTime/ultraTime (reached through Game)
    u16 playerMode;                 // 0x158 Game.playerMode (0x8158)
    u16 inputLock;                  // 0x15A Game.inputLock (0x815A)
    u16 slingFlashMax;              // 0x15C Game.slingFlashMax (0x815C)
    u16 slingGuidedMax;             // 0x15E Game.slingGuidedMax (0x815E)
    u16 gameOvers;                  // 0x160 Game.gameOvers (0x8160)
    u8 pad162[0x4];                 // 0x162 Game.cutscene/demoIdx (reached through Game)
    u16 arcadeGame;                 // 0x166 Game.arcadeGame (0x8166)
    u8 pad168[0x2];                 // 0x168 Game.zakoKills (reached through Game)
    s16 monkeyBookStageIdx;         // 0x16A Game.monkeyBookStageIdx (0x816A)
    u8 pad16C[0x2];                 // 0x16C Game.libCryptFailed (reached through Game)
    s16 monkeysCaught;              // 0x16E Game.monkeysCaught (0x816E)
    s16 energyChips;                // 0x170 Game.energyChips (0x8170)
    s16 coins;                      // 0x172 Game.coins (0x8172)
    u8 pad174[0xA0];                // 0x174 Game.savedMonkeyStates .. floorNodes (reached through Game)
    struct RoomObj *roomObjs;       // 0x214 Game.roomObjs (0x8214)
    u8 pad218[0x4];                 // 0x218 Game.floorGrid (reached through Game)
    struct PathNode *pathNodes;     // 0x21C Game.pathNodes (0x821C)
    struct LinkNode *links;         // 0x220 Game.links (0x8220)
    u8 pad224[0x4];                 // 0x224 Game.mechanismGroups (reached through Game)
    struct Mechanism *mechanisms;   // 0x228 Game.mechanisms (0x8228)
    u8 pad22C[0x34];                // 0x22C Game.modelTable .. cameraTable (reached through Game)
    SVECTOR cameraEye;              // 0x260 Game.cameraEye (0x8260)
    u8 pad268[0x30];                // 0x268 Game.cameraAt .. triggerZoneCount (reached through Game)
    s16 floorIgnoreObj;             // 0x298 Game.floorIgnoreObj (0x8298)
    u8 pad29A[0x28];                // 0x29A Game.areaObj .. unk82C0 (reached through Game)
    u16 debugText;                  // 0x2C2 Game.debugText (0x82C2)
    u8 pad2C4[0x10];                // 0x2C4 Game.monColor/colTest (reached through Game)
    s8 selEra;                      // 0x2D4 Game.selEra (0x82D4)
    s8 selStage;                    // 0x2D5 Game.selStage (0x82D5)
    u8 selAdvance;                  // 0x2D6 Game.selAdvance (0x82D6)
} GameHi;

// A room: D_800A8290_rooms[room], 8 bytes each (107 entries up to D_800A85E8_minigameFiles).
typedef struct RoomDef {
    struct LoadEntry *files; // 0x00 the room's load list (include/cd.h): Load_StartTable_80011104 kind 1, Load_SeekRoom_800114D8;
                            //      entry 3's dest is the room buffer (Game_ResetActors_80010B50)
    s16 stage;              // 0x04 stage number (Room_Stage_80010CC0)
    s16 kind;               // 0x06 stage kind (Room_Kind_80010CA4, Game.stageKind)
} RoomDef;

// D_800F5B60_cutsceneReq: a story-cutscene request during play (0x14 bytes; D_800F5B80_sndSeqs follows at +0x20).
// Cutscene_Request_8009B890 starts one, Cutscene_UpdateInGame_8009B8DC loads the overlay and runs
// Cutscene_PlayInGame_801372A8(scene). Aliases kept as they are:
// D_800F5B63_cutsceneScene = scene, D_800F5B6C_cutsceneRoomData49 = text, D_800F5B70_cutsceneRoomData50 = text50.
// CutsceneReq.state (Cutscene_IsActive_8009B880 returns it; its callers test it against CUTSCENEREQ_NONE, Spike's eye
// choice against CUTSCENEREQ_PLAY). Seen in RAM in two runs of Specter Land room 0x45's cutscene 6 with the same hand
// set-up (the scene's ProgressCutscene entry 0 written to state 0 by hand at load, so that it asked for the cutscene;
// in one run also the room's barrier entry written as in roomobj.h), Spike not moved, no input, cookies held at 5.
#define CUTSCENEREQ_NONE 0              // no request; Cutscene_UpdateInGame_8009B8DC does nothing
#define CUTSCENEREQ_PLAY 1              // from the request, 1,556 and 1,557 VSyncs: from the code the HUD flags
                                        // cleared, Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE) (input locked,
                                        // freeze flags 0xE), the letterbox bars darkened while the cutscene overlay
                                        // loads, then the scene played inside the call made when the load ends
#define CUTSCENEREQ_BARS_OUT 2          // 30 VSyncs in both runs, then CUTSCENEREQ_NONE: from the code the bars
                                        // lightened 0x10 per update, then the request cleared, the HUD flags back
                                        // and Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL). The freeze flags read 0xE
                                        // from the row after the request to this state's last row in both runs
typedef struct CutsceneReq {
    u8 state;               // 0x00 CUTSCENEREQ_* (Cutscene_IsActive_8009B880 returns it)
    u8 loading;             // 0x01 the overlay read is queued
    u8 loaded;              // 0x02 the read's done flag (Cd_Queue_80012360's last argument)
    u8 scene;               // 0x03 scene id for Cutscene_PlayInGame_801372A8 (alias D_800F5B63_cutsceneScene)
    s16 barShade;           // 0x04 subtractive shade of the fixed 0x1E-pixel letterbox bars, 0..0xF0 in steps of 0x10 (Cutscene_DrawBars_8009BAA8 colour)
    void *objects;          // 0x08 room-file chunk 48 (Cutscene_SetRoomData_8009B8A8): the scene's object table; 0 = "Demo Error"
    s32 text;               // 0x0C room-file chunk 49 (Cutscene_SetRoomData49_8009B8C4): text for Cutscene_LoadText_8013A910
    s32 text50;             // 0x10 room-file chunk 50 (Cutscene_SetRoomData50_8009B8D0), copied to text for scenes 1, 3 and 8
} CutsceneReq;

extern Game D_800EC410_game;
extern void Gfx_SwapBuffers_8005DF78(void);
extern s32 Game_Transition_8005D130(s32, s32, s32);
extern s32 Gfx_InitBuffers_8005D00C(void);

// src/game/core/cutscene.c
extern s32 Cutscene_IsActive_8009B880(void);
#ifndef DECLARES_Cutscene_Request_8009B890
extern void Cutscene_Request_8009B890(u8 scene);
#endif
extern void Cutscene_SetRoomData_8009B8A8(s32 data);
extern void Cutscene_SetRoomData49_8009B8C4(s32 data);
extern void Cutscene_SetRoomData50_8009B8D0(s32 data);
extern void Cutscene_UpdateInGame_8009B8DC(void);
extern void Cutscene_DrawBars_8009BAA8(s32 a, s32 b, s32 c);

// src/game/core/game.c
#ifndef DECLARES_Game_PlayerInControl_8005DCA8
extern s32 Game_PlayerInControl_8005DCA8(void);
#endif
#ifndef DECLARES_StageClock_GetFreeze_8005DD64
extern short StageClock_GetFreeze_8005DD64(void);
#endif
extern void Gfx_QueueFlip_8005DF10(void *drawEnv, void *dispEnv, void *ot, void *ot2);
extern void Game_InitSystem_8005CD70(void);
extern s32 Game_ResetNewGame_8005CE24(void);
extern void Game_ShutdownSystem_8005CEE0(void);
extern void Game_VSyncCallback_8005CF54(void);
extern s32 Game_UpdateExit_8005D8C0(void);
extern s32 Game_NoQuitPending_8005DD14(void);
extern void StageClock_Start_8005DD48(void);
extern void StageClock_Stop_8005DD58(void);
extern void StageClock_AddFreeze_8005DDA8(s16 units);
extern void Gfx_ResetFlip_8005DE10(void);
extern void Gfx_WaitFlip_8005DEBC(void);

// src/game/unsorted/func_80095668.c
extern s32 Transition_LeaveStageEndInit_80095668(void);

// src/game/system/Gcc_main_800143D0.c
extern void Gcc_main_800143D0(void);

// src/game/core/transition.c
extern s32 Transition_Update_80079B70(void);
extern void Transition_SwapAndWipe_8007A1AC(void);

// src/game/core/stage_transition.c
extern int Transition_ArrivalInit_80095000(void);
extern int Transition_ArrivalUpdate_80095020(void);
extern s32 Transition_StageStartInit_80095028(void);
extern s32 Transition_StageStartUpdate_80095110(void);
extern s32 Hud_ShowMonkeyPanel_80095324(s32 hold);
extern s32 Hud_DrawMonkeyPanel_8009537C(void);
extern int Transition_StageClearInit_8009551C(void);
extern int Transition_StageClearUpdate_80095544(void);
extern s32 Transition_LeaveStageInit_8009554C(void);
extern s32 Transition_LeaveStageUpdate_800955A4(void);
extern s32 Transition_LeaveStageEnd_800956A8(void);
extern s32 Hud_ShowLivesPanel_800956E0(s32 hold, s32 flash);
extern s32 Hud_DrawLivesPanel_80095770(void);
extern s32 Hud_ShowChipCounter_800959A0(s32 skipDropIn);
extern s32 Hud_DrawChipCounter_80095A04(void);

// src/game/core/ingame.c
extern s32 Gfx_ResetScreen_8005BF10(void);
extern s32 Game_InGame_8005BF90(void);
extern void DebugMenu_SetupKakeru_8005CB3C(void);
extern void DebugMenu_SetupMonColor_8005CC78(void);
extern void DebugMenu_SetupColTest_8005CCFC(void);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
#ifndef DECLARES_D_800AE9D0_rand1
extern u16 D_800AE9D0_rand1;
#endif
extern u16 D_800AE9D2_rand2;
#ifdef APE_NATIVE
#define D_800EC414_gamePrim     D_800EC410_game.prim
#define D_800EC418_gameOt       D_800EC410_game.ot
#define D_800EC41C_gameBufIdx   D_800EC410_game.bufIdx
#else
extern void *D_800EC414_gamePrim;
extern void *D_800EC418_gameOt;
extern s32 D_800EC41C_gameBufIdx;
#endif
#ifdef APE_NATIVE
#define D_800EC420_gameDb D_800EC410_game.db[0].draw
#define D_800EC490_gameDbOt ((OtBuf *)&D_800EC410_game.db[0].ot[0])
#else
#ifndef DECLARES_D_800EC420_gameDb
extern DRAWENV D_800EC420_gameDb;
#endif
extern OtBuf D_800EC490_gameDbOt[];
#endif
#ifdef APE_NATIVE
/* GameHi overlay is broken on 64-bit: the pad arrays inside GameHi use PS1
   sizes, but pointer fields in the full Game struct expanded from 4 to 8 bytes,
   shifting every field past the first pointer.  Alias to the Game struct so
   the compiler resolves the correct native offsets for every field. */
#define D_800F4410_gameHi D_800EC410_game
#else
extern GameHi D_800F4410_gameHi;
#endif
extern u8 D_800F4518_stageName[];
extern CutsceneReq D_800F5B60_cutsceneReq;

#endif
