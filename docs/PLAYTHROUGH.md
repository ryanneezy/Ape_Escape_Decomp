# Vanilla Playthrough Checklist (T43)

Manual testing checklist for the native port running in **vanilla mode** on macOS.
Check each item as you complete it. Notes column is for bugs or observations.

Tester: Ry  
Build: `cmake --build build/native && build/native/ApeEscape.app/Contents/MacOS/ApeEscape`  
Controller: DualSense via GameController framework

---

## Boot and Title

- [ ] Game boots to Sony logo / SCE screen
- [ ] FMV: Opening cutscene (OP.STR) plays with audio and video
- [ ] Title screen displays, music plays
- [ ] Press Start works, transitions to menu
- [ ] New Game starts correctly
- [ ] Continue / Load Game works (after saving)

## Tutorial / Training

- [ ] Training stage loads (STAGE_TRAINING, rooms 0x5C-0x62)
- [ ] Professor's instructions display (text boxes)
- [ ] Stun Club training: catch tutorial monkey
- [ ] Time Net training: catch tutorial monkey
- [ ] Monkey Radar tutorial
- [ ] Slingshot training
- [ ] Dash Hoop training
- [ ] Magic Punch training
- [ ] Sky Flyer (Propeller) training
- [ ] RC Car training
- [ ] Exit training to Time Station

## Time Station (Hub)

- [ ] Time Station loads (STAGE_TIME_STATION, rooms 0x58-0x5B)
- [ ] Free movement, camera works
- [ ] Gadget select works (all 8 gadgets when unlocked)
- [ ] Portal doors to each era accessible as stages unlock
- [ ] Music plays correctly
- [ ] Monkey Radar functions in hub

## Mesozoic Era

### Ancient Plain (STAGE_ANCIENT_PLAIN, 0x01)
- [ ] Stage loads, briefing plays on first visit
- [ ] All monkeys capturable (check monkey count matches expected)
- [ ] All areas accessible
- [ ] Exit reason: stage clear
- [ ] Results screen displays correctly
- [ ] Return to Time Station

### Raining Lake (STAGE_RAINING_LAKE, 0x02)
- [ ] Stage loads, briefing plays
- [ ] All monkeys capturable
- [ ] Water sections render correctly
- [ ] Exit: stage clear → results

### Dinosaur Valley (STAGE_DINOSAUR_VALLEY, 0x03, rooms DINOWB1-3)
- [ ] Stage loads, 3 rooms accessible
- [ ] All monkeys capturable
- [ ] Room transitions work
- [ ] Exit: stage clear → results

## Cenozoic Era

### Jungle River (STAGE_JUNGLE_RIVER, 0x04, rooms JUNGLE1-5)
- [ ] Stage loads, 5 rooms
- [ ] All monkeys capturable
- [ ] River/water sections
- [ ] FMV: Jungle cutscene (JUNGLE.STR) triggers correctly
- [ ] Exit: stage clear → results

### Dark Ruins (STAGE_DARK_RUINS, 0x05, rooms RUINSA1-4)
- [ ] Stage loads, 4 rooms
- [ ] All monkeys capturable
- [ ] Exit: stage clear → results

### Cryptic Relics (STAGE_CRYPTIC_RELICS, 0x06, rooms RUINSB1-4)
- [ ] Stage loads, 4 rooms
- [ ] All monkeys capturable
- [ ] Exit: stage clear → results

## D-Space

### Buzz Attack Part 1 (STAGE_BUZZ_ATTACK_1, 0x07, room DIMA1)
- [ ] Race briefing displays
- [ ] Race loads and plays
- [ ] Specter opponent AI works
- [ ] Race results screen
- [ ] Win/lose transitions correctly

### Buzz Attack Part 2 (STAGE_BUZZ_ATTACK_2, 0x0E, room DIMB1)
- [ ] Race briefing displays
- [ ] Race loads and plays
- [ ] Race results screen

## Primitive Era

### Primitive Beach (STAGE_PRIMITIVE_BEACH, 0x08, rooms KAIGAN1-2)
- [ ] Stage loads, 2 rooms
- [ ] All monkeys capturable
- [ ] Beach/water rendering
- [ ] Exit: stage clear → results

### Primitive Ocean (STAGE_PRIMITIVE_OCEAN, 0x09, rooms SUICYU1-2)
- [ ] Stage loads, 2 rooms (underwater)
- [ ] All monkeys capturable
- [ ] Underwater rendering/effects
- [ ] Exit: stage clear → results

### Dexter's Island (STAGE_DEXTERS_ISLAND, 0x0A, rooms WORMHL1-5)
- [ ] Stage loads, 5 rooms
- [ ] All monkeys capturable
- [ ] Exit: stage clear → results

## Ice World

### Frozen Ocean (STAGE_FROZEN_OCEAN, 0x0B)
- [ ] Stage loads
- [ ] All monkeys capturable
- [ ] Ice/snow rendering
- [ ] Exit: stage clear → results

### Icicle Cave (STAGE_ICICLE_CAVE, 0x0C, rooms SNOWYB1-3)
- [ ] Stage loads, 3 rooms
- [ ] All monkeys capturable
- [ ] Exit: stage clear → results

### Monkey Hot Springs (STAGE_MONKEY_HOT_SPRINGS, 0x0D, rooms SNOWYC1-3)
- [ ] Stage loads, 3 rooms
- [ ] All monkeys capturable
- [ ] Hot spring water effects
- [ ] Exit: stage clear → results

## Progress Era

### Tranquil Temple (STAGE_TRANQUIL_TEMPLE, 0x0F, rooms CIVILA1-3)
- [ ] Stage loads, 3 rooms
- [ ] All monkeys capturable
- [ ] Exit: stage clear → results

### The Great Wall (STAGE_GREAT_WALL, 0x10, rooms CIVILB1-5)
- [ ] Stage loads, 5 rooms
- [ ] All monkeys capturable
- [ ] Exit: stage clear → results

### Trick Castle (STAGE_TRICK_CASTLE, 0x11, rooms CASTLE1-7)
- [ ] Stage loads, 7 rooms
- [ ] All monkeys capturable
- [ ] Castle mechanisms/puzzles work
- [ ] Exit: stage clear → results

## Specter Era

### Urban City (STAGE_URBAN_CITY, 0x14, rooms MACHIA1-3)
- [ ] Stage loads, 3 rooms
- [ ] All monkeys capturable
- [ ] Exit: stage clear → results

### Specter's Factory (STAGE_SPECTERS_FACTORY, 0x15, rooms PLANTB1-7)
- [ ] Stage loads, 7 rooms
- [ ] All monkeys capturable
- [ ] Factory mechanisms work
- [ ] Exit: stage clear → results

### TV Tower (STAGE_TV_TOWER, 0x16, rooms BUILDA1-4, BUILDC1-2)
- [ ] Stage loads, 6 rooms
- [ ] All monkeys capturable
- [ ] Boss: TV Tower boss (BOSS_BUILDC2, room BUILDC2)
- [ ] Boss defeated → cutscene
- [ ] Exit: stage clear → results

## Specter Land (Amusement Park)

### Specter Land A (STAGE_SPECTER_LAND_A, 0x18, room 0x45)
- [ ] Stage loads
- [ ] All monkeys capturable

### Specter Land B (STAGE_SPECTER_LAND_B, 0x19, room 0x46)
- [ ] Stage loads
- [ ] Boss: Specter Land B boss (BOSS_AMUSEB1)
- [ ] Boss defeated

### Specter Land C (STAGE_SPECTER_LAND_C, 0x1A, room 0x47)
- [ ] Stage loads
- [ ] All monkeys capturable

### Specter Land D (STAGE_SPECTER_LAND_D, 0x1B, rooms 0x48-0x4C)
- [ ] Stage loads, 5 rooms
- [ ] All monkeys capturable

### Specter Land E (STAGE_SPECTER_LAND_E, 0x1C, room 0x4D)
- [ ] Stage loads
- [ ] All monkeys capturable

### Specter Land F (STAGE_SPECTER_LAND_F, 0x1D, rooms 0x4E-0x56)
- [ ] Stage loads, 9 rooms
- [ ] Boss: Specter Land F room 0x53 boss (BOSS_AMUSEF6)
- [ ] Boss: Final Specter (BOSS_AMUSEF9, room 0x56)
- [ ] Final boss defeated → ending sequence

## Final Stage

### Final Get (STAGE_FINAL_GET, 0x1E, room EXSTG1)
- [ ] Loads after main game completion
- [ ] Boss: BOSS_EXSTG1
- [ ] All remaining monkeys capturable
- [ ] Completion → credits

## Boss Fights (Summary)

- [ ] TV Tower boss (BOSS_BUILDC2): loads, AI works, defeat triggers progression
- [ ] Specter Land B boss (BOSS_AMUSEB1): loads, AI works, defeat triggers progression
- [ ] Specter Land F-6 boss (BOSS_AMUSEF6): loads, AI works
- [ ] Final Specter (BOSS_AMUSEF9): loads, AI works, defeat triggers ending
- [ ] Final Get boss (BOSS_EXSTG1): loads, AI works

## FMV / Cutscenes

### Full-Motion Video (STR streaming)
- [ ] OP.STR — Opening movie (CUTSCENE_OP, scene 0): plays at boot/new game
- [ ] INTER.STR — Intermission (CUTSCENE_INTER, scene 1): plays between eras
- [ ] TITLE.STR — Title movie (CUTSCENE_TITLE, scene 2): title screen background
- [ ] TAKEOFF.STR — Takeoff (CUTSCENE_TAKEOFF, scene 3): time machine launch
- [ ] END1.STR — Ending part 1 (CUTSCENE_END1, scene 4): after final boss
- [ ] END2.STR — Ending part 2 (CUTSCENE_END2, scene 5): after full completion
- [ ] END3.STR — Ending part 3 (CUTSCENE_END3, scene 6): true ending
- [ ] JUNGLE.STR — Jungle cutscene (CUTSCENE_JUNGLE, scene 7)
- [ ] SFIN_D2.STR — Specter finale (CUTSCENE_SFIN_D2, scene 8)

### In-Engine Cutscenes
- [ ] Stage briefings display on first visit (text + animations)
- [ ] Boss intro cutscenes trigger
- [ ] New gadget acquisition cutscenes (GAME_MODE_NEW_GADGET)
- [ ] Stage transition cutscenes

### FMV Quality
- [ ] Video: no glitches, correct framerate, no color artifacts
- [ ] Audio: XA audio stream synced with video
- [ ] Skippable with button press
- [ ] Correct letterboxing where applicable

## Minigames

### Galaxy Monkey (overlay: galaxy_monkey)
- [ ] Accessible from menu/Time Station
- [ ] Title screen appears
- [ ] Normal Play mode works
- [ ] 3 Minute Attack mode works (TIME_ATTACK variant)
- [ ] Gameplay: shooting, movement, scoring
- [ ] Audio plays correctly
- [ ] Exit back to main game

### Specter Boxing (MINI2.EXE, overlay: specter_boxing)
- [ ] Accessible (GAME_MODE_BOOT_BOXING path)
- [ ] Title/menu works
- [ ] Boxing gameplay: punching, dodging, rounds
- [ ] AI opponent works
- [ ] Win/lose conditions
- [ ] Audio plays correctly

### Ski Kidz Racing (MINI1.EXE)
- [ ] Accessible from menu
- [ ] Racing gameplay works
- [ ] Multiple tracks/courses
- [ ] AI opponents
- [ ] Audio plays correctly

### Banana Dance (MINI3, overlay: banana)
- [ ] Accessible (rhythm game)
- [ ] Gameplay works
- [ ] Audio synced with gameplay

## Time Attack

- [ ] Time Attack mode accessible from Time Station / Level Select
- [ ] Time Attack briefing (GAME_MODE_TIME_ATTACK_BRIEFING) displays
- [ ] Gameplay runs with timer visible
- [ ] Results show Clear Time / Best Time (GAME_MODE_TIME_ATTACK_RESULTS)
- [ ] Best times saved correctly
- [ ] Multiple stages available

## Save / Load

### Memory Card Operations
- [ ] Save game to slot (File 1-4): GAME_MODE_CARD_FILES
- [ ] Load game from slot
- [ ] Overwrite existing save
- [ ] Save file contains: stage progress, monkey count, gadgets, times
- [ ] Memory card menu (GAME_MODE_CARD_MENU): PocketStation / MEMORY CARD / Monkey Book
- [ ] Saves persist between sessions (files in app support directory)
- [ ] Auto-save at stage clear (if applicable)

### Save Data Integrity
- [ ] Progress retained after save/load cycle
- [ ] Monkey collection state preserved
- [ ] Gadget unlock state preserved
- [ ] Time Attack records preserved

## UI / Menus

### In-Game HUD
- [ ] Health (cookies) display
- [ ] Monkey radar indicator
- [ ] Gadget slots display (L1/R1/L2/R2)
- [ ] Active gadget indicator
- [ ] Timer (Time Attack mode)

### Pause Menu
- [ ] Pause with Start button
- [ ] Pause screen captures framebuffer (StoreImage readback)
- [ ] Resume gameplay
- [ ] Options accessible
- [ ] Quit to Time Station

### Level Select
- [ ] Level Select screen (GAME_MODE_LEVEL_SELECT) accessible
- [ ] All unlocked stages listed
- [ ] Stage selection works
- [ ] Monkey count per stage displayed

### Monkey Book
- [ ] Monkey Book accessible (GAME_MODE_MONKEY_BOOK)
- [ ] Captured monkeys listed
- [ ] Monkey details/descriptions viewable
- [ ] Navigation works

### Game Over
- [ ] Game Over screen (GAME_MODE_GAME_OVER) triggers on death
- [ ] Continue / Quit options
- [ ] Continue resumes from appropriate checkpoint

### Results Screen
- [ ] Stage clear results display (GAME_MODE_RESULTS)
- [ ] Monkey count shown
- [ ] Time shown (Time Attack)
- [ ] "ALL CLEAR!" text

### Credits
- [ ] Credits roll after ending 1 (GAME_MODE_CREDITS_END1)
- [ ] Credits roll after ending 2 (GAME_MODE_CREDITS_END2)
- [ ] Scrolling text readable
- [ ] Music plays during credits

## Gadgets (All 8)

- [ ] Stun Club (GADGET_STUN_CLUB, 0): swing, hit monkeys/objects
- [ ] Time Net (GADGET_TIME_NET, 1): catch stunned monkeys
- [ ] Monkey Radar (GADGET_RADAR, 2): shows nearby monkeys on HUD
- [ ] Slingshot (GADGET_SLINGSHOT, 3): aim and fire projectiles
- [ ] Dash Hoop (GADGET_DASH_HOOP, 4): speed boost, roll
- [ ] Magic Punch (GADGET_MAGIC_PUNCH, 5): extended reach punch
- [ ] Sky Flyer (GADGET_PROPELLER, 6): hover/fly
- [ ] RC Car (GADGET_RC_CAR, 7): remote control vehicle, enter/exit

## Audio

### Music
- [ ] XA streaming music plays in all stages
- [ ] Music changes between stages
- [ ] Music loops correctly
- [ ] No skipping, stuttering, or dropouts
- [ ] Volume level appropriate

### Sound Effects
- [ ] SPU sound effects play (footsteps, gadgets, hits)
- [ ] Positional audio (3D effects if applicable)
- [ ] No missing or corrupted sounds
- [ ] Sound effects don't cut out music

### FMV Audio
- [ ] STR audio synced with video in all 9 cutscenes
- [ ] No audio glitches during streaming

## Controller

- [ ] DualSense recognized by GameController framework
- [ ] All buttons mapped correctly
- [ ] Analog sticks respond with full range
- [ ] D-pad works
- [ ] Rumble/vibration works (Pad_Vibrate_8001418C events)
- [ ] Controller disconnect handled gracefully
- [ ] Controller reconnect works without restart

## Stability

- [ ] 1-hour continuous play without crashes
- [ ] No memory leaks visible (no gradual slowdown)
- [ ] Room transitions don't crash
- [ ] Rapid pause/unpause stable
- [ ] Rapid gadget switching stable
- [ ] All stage transitions complete without hang

## Known Issues / Bugs

| # | Description | Stage/Context | Severity | Status |
|---|---|---|---|---|
| | | | | |

---

**Progress:**  
Stages completed: __ / 22  
Bosses defeated: __ / 5  
FMVs verified: __ / 9  
Minigames tested: __ / 4  
Total monkeys captured: __ / 204  
