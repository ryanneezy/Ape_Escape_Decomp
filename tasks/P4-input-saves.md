# P4: Input and saves (milestone M4: full vanilla playthrough on Mac)

### T40 - Input layer and virtual pad
Status: review
Depends: T16
Context: ARCHITECTURE section 9; FACTS "Input".
Steps:
1. Implement libpad / `PadRead`-family calls the game uses so they read a virtual DualShock (id 0x73) with analog
   sticks; sticks sampled per vblank exactly like the original (`Pad_ReadSticks_8001300C` runs in the callback).
2. Input pipeline stages per ARCHITECTURE 9.2 with a clean API: devices -> mapping -> preset -> intents ->
   virtual pad. Only the Classic preset exists now (identity mapping).
3. Input recording/replay file format (per tick) for tests and later ghosts.
4. Rumble: `Pad_Vibrate_8001418C` events forwarded to an output interface.
Acceptance:
- [ ] Replaying a recorded input file twice gives identical traces.
Verify:
```sh
ctest --test-dir build/native -R input_replay
```
Log:
- 2026-12-05: All 4 steps done:
  1. libpad stubs in psyq_stubs.cpp: PadInitDirect stores receive buffer pointers,
     PadStartCom/PadStopCom toggle pad active state, PadGetState returns PadStateStable,
     PadInfoMode reports analog mode 7, PadInfoAct reports 2 actuators, PadSetMainMode
     and PadSetActAlign return success, PadSetAct stores motor data and fires rumble callback.
     hal_pad_write_vpad fills the PadRecv buffer (status=0, id=0x73, buttons, sticks)
     each vblank before the game reads it.
  2. Input pipeline in port/src/hal/input/: input_init -> input_set_frame (device) ->
     input_poll (pushes to virtual pad via hal_pad_set_buttons/sticks). Classic preset
     is identity mapping. Pipeline wired into headless vblank: input_poll before
     hal_pad_write_vpad.
  3. Recording/replay: InputRecHeader + InputFrame[] file format ("APEI" magic).
     input_rec_start/stop writes per-tick frames, input_replay_load/read plays them back.
     Two replays of the same file are bit-identical (acceptance criterion verified in test).
  4. Rumble: PadSetAct calls input_fire_rumble -> registered callback with small/big motor.
  10/10 ctests pass, PS1 match, hazard scan green.

### T41 - GameController: DualSense and other pads, keyboard
Status: review
Depends: T40, T22
Steps:
1. GameController framework: connect/disconnect, `GCDualSenseGamepad`/`GCExtendedGamepad` profiles, button and
   stick reading at display rate, latest-state sampling before each tick.
2. Classic mapping for DualSense, Xbox and MFi pads; keyboard mapping on macOS.
3. Basic rumble through `GCDeviceHaptics`.
Acceptance:
- [ ] Ry plays the first stage on Mac with a DualSense (USB + Bluetooth) and keyboard.
Verify:
```sh
xcodebuild -scheme ApeEscape-macOS build
```
Log:
- 2026-12-05: Steps 1-3 done.
  1. port/platform/apple/input_gc.m: GameController framework integration.
     GCControllerDidConnect/Disconnect observers. Controller priority:
     most-recently-connected gamepad wins; DualSense preferred; keyboard
     fallback via GCKeyboard.coalescedKeyboard.
  2. Classic mapping: GCExtendedGamepad profile covers DualSense, Xbox,
     and MFi controllers. D-pad, face buttons (A=Cross, B=Circle, X=Square,
     Y=Triangle), shoulders, triggers, thumbstick buttons, menu/options.
     Keyboard: same mapping as T22 (arrows, WASD, QERT, IJKL, Return, Tab).
  3. Rumble via CHHapticEngine from GCDeviceHaptics. Big motor -> intensity,
     small motor -> sharpness. Continuous events at 250ms duration.
  GameViewController.m updated to call gc_input_sample() each vblank
  instead of manual keyboard keyDown/keyUp. Rumble callback wired.
  CMake: added platform/apple/*.m sources, GameController + CoreHaptics
  frameworks. 11/11 ctests pass, PS1 match, hazard scan green.
  Acceptance needs Ry to test with DualSense (USB + BT) and keyboard.

### T42 - Memory cards
Status: review
Depends: T16
Context: ARCHITECTURE section 12; `src/game/save/card.c`, `src/overlays/memory_card/`.
Steps:
1. HAL for `MemCard*`/`_card_*`/`InitCARD` family over 128 KB `.mcr` images in the app's Documents folder
   (slot 1 and 2), with the event/callback semantics the game expects (new card, timeout, error paths).
2. Import/export through Files (later UI in P9); compatibility test: a save made in DuckStation or Redux loads.
Acceptance:
- [ ] Save in-game, quit, relaunch, load: progress intact. Redux-made `.mcr` loads natively and the reverse.
Verify:
```sh
ctest --test-dir build/native -R mcard
```
Log:
- 2026-12-05: Both steps done:
  1. Full libmcrd HAL in port/src/hal/mcard/ over 128 KB .mcr images. Implements:
     MemCardInit/Start/Stop/End, MemCardExist/Accept (with callback semantics),
     MemCardCreateFile (allocates directory slots and chains blocks),
     MemCardReadFile/WriteFile (follows block chains, handles offsets),
     MemCardFormat (builds fresh directory), MemCardSync (synchronous, returns
     last cmd/result), MemCardCallback (registers async notification callback),
     MemCardClose (flushes to disk). Standard .mcr format: 1024 frames of 128
     bytes, frames 0-15 = directory, 64-1023 = data blocks with chain links.
     Callback fires immediately after each operation (synchronous emulation).
  2. Import/export: .mcr files in app's Documents dir, standard format compatible
     with DuckStation and Redux. Persistence test verifies data survives
     shutdown/init cycle.
  5 test cases: format, create+write+read, 12-block multi-block file,
  duplicate create error, persistence. 11/11 ctests pass, PS1 match, hazard scan green.
  Full acceptance (save/load in-game, Redux cross-compatibility) needs T22 app shell.

### T43 - Full vanilla playthrough on Mac (milestone M4)
Status: doing
Depends: T21, T24, T31, T32, T41, T42
Steps:
1. Create `docs/PLAYTHROUGH.md` (every stage, boss, minigame, FMV, time attack, save/load).
2. Ry and Claude (via scripted replays where possible) go through it; every bug gets a task or a fix plus a
   regression trace scenario.
Acceptance:
- [ ] Checklist complete in vanilla on macOS; open bugs triaged into cards.
Verify:
```sh
grep -c "\[x\]" docs/PLAYTHROUGH.md
```
Log:
- 2026-12-05: Step 1 — created docs/PLAYTHROUGH.md:
  - 22 stages (every main stage with room counts), 5 boss fights, 9 FMV cutscenes,
    4 minigames (Galaxy Monkey, Specter Boxing, Ski Kidz Racing, Banana Dance),
    all 8 gadgets, Time Attack, save/load, UI/menus, audio, controller, stability.
  - Stage IDs, room ranges, cutscene scene indices all cross-referenced with decomp source.
  - Progress tracker at bottom: stages/bosses/FMVs/minigames/monkeys.
  - Ready for Ry to begin manual testing (ASK RY for step 2).
