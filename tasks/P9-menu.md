# P9: Overlay menu, save states, rewind, cheats (milestone M9)

### T90 - Menu framework
Status: todo
Depends: T50, T74
Context: ARCHITECTURE section 14, ADR-008; FEATURES section 5.
Steps:
1. Dear ImGui integrated in the Metal renderer with a custom theme (large touch targets, controller focus navigation,
   readable at phone size), drawn over a blurred live frame.
2. Open/close bindings (touchpad/PS, two-finger tap, top-bar button, Esc); pauses at a tick boundary.
3. Settings pages generated from `settings_registry.c` (FEATURES section 9), incl. the remap capture UI from T74
   and the touch layout editor entry.
4. Performance overlay.
Acceptance:
- [ ] Every settings key reachable and persisted; usable with touch only and with controller only.
Verify:
```sh
ctest --test-dir build/native -R settings_registry
```
Log:

### T91a - SPIKE: save-state capture and re-entry (ADR-007)
Status: todo
Depends: T17
Context: ARCHITECTURE section 13. Can run right after M1 (it constrains the game-thread design).
Steps:
1. Capture at the tick-start yield point; restore by unwinding the game thread to the main loop restart point and
   re-entering the current mode's loop. Prove on `Game_InGame_8005BF90` first.
2. `savestate_roundtrip` test: run 600 ticks with and without a save/load in the middle; traces equal.
3. Survey other modes (title, menus, minigames, results, FMV, cutscenes); allow or block per mode.
Acceptance:
- [ ] ADR-007 Accepted; round-trip test green for in-game and the minigames; blocked modes listed.
Verify:
```sh
ctest --test-dir build/native -R savestate_roundtrip
```
Log:

### T91 - Save states: slots, thumbnails, quick save/load
Status: todo
Depends: T91a, T90
Steps:
1. Versioned format (header, zstd sections, PNG thumbnail), 10 slots + auto + undo-load per memory-card save.
2. Menu UI with thumbnails, stage/room names (from the game's tables), timestamps; quick save/load hotkeys.
3. Auto state on backgrounding (T50 hook).
Acceptance:
- [ ] States survive app relaunch and work across macOS and iOS builds of the same version.
Verify:
```sh
ctest --test-dir build/native -R savestate
```
Log:

### T92 - Rewind and fast-forward
Status: todo
Depends: T91
Steps:
1. Ring buffer of XOR-delta + LZ4 states every tick (configurable), memory budget setting, hold-to-rewind with audio
   reversed or muted, scrubber in the menu.
2. Fast-forward: 2x/3x/4x/unlimited by running the virtual clock faster; audio per `ae.audio.ff_mode`.
Acceptance:
- [ ] 30 s rewind at 25 Hz within 64 MB; rewinding then playing gives the same trace as a save/load at that tick.
Verify:
```sh
ctest --test-dir build/native -R rewind
```
Log:

### T93 - Cheats and GameShark codes
Status: todo
Depends: T90
Context: FEATURES section 6.
Steps:
1. Verify each cheat's address/hook in code; write `docs/CHEATS.md` with references.
2. Cheat engine: typed pins applied each tick at a fixed point, hooks for behavioural cheats; "cheats on" marker;
   speedrun invalidation flag.
3. GameShark/Action Replay code engine for common PS1 code types (80, 30, D0/D1/D2/D3, E0/E1, 50 serial), applied
   per tick; code list editor and import.
Acceptance:
- [ ] Every cheat in FEATURES works and turns off cleanly; a published PAL code for Ape Escape works via the code engine
      (cite the source of the code in the Log).
Verify:
```sh
ctest --test-dir build/native -R cheats
```
Log:

### T94 - Photo mode
Status: todo
Depends: T90, T60
Steps:
1. Freeze at a tick; free camera (fly/orbit) via the interpolation re-projection path; FOV, roll, hide HUD, filters.
2. Save to Photos (`PHPhotoLibrary` add-only permission) on iOS, file on macOS.
Acceptance:
- [ ] Free camera works in any stage without corrupting the game state (trace unchanged after exiting).
Verify:
```sh
bash tools/harness/dev.sh parity
```
Log:
