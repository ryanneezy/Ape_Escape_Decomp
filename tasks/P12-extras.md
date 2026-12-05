# P12: Hidden content (milestone M12)

### T120 - Banana Dance (MINI3)
Status: todo
Depends: T43, T90
Context: FEATURES section 8; README notes MINI3 is never launched by the PAL game; `src/minigames/banana/`.
Steps:
1. Find how minigames launch (`Minigame_Run_80011A2C`, `Cd_LoadExe_80011C1C`) and what MINI3 expects on entry and exit
   (its own crt0 sets `$gp`; check its libcd/libgpu/libpad variants in `include/mini3_*.h`).
2. Launch it from Extras; play it through; fix anything native-specific; document what it is and any unfinished parts.
Acceptance:
- [ ] Banana Dance starts, plays and returns to the game cleanly from Extras.
Verify:
```sh
build/native/ape_headless --vanilla --launch-minigame 3 --ticks 3000 --print-mode
```
Log:

### T121 - Developer menu, level select, sound test, cutscene viewer, demo room
Status: todo
Depends: T90
Steps:
1. For each (`debug_menu.c`, `DebugMinigameMenu_Main_8008D2D0`, overlays `level_select`, `sound_test`, `cutscene_viewer`,
   `demo_room`, `stage0_demo`): find how the original reaches it, try it, record what works.
2. Expose working ones under Extras (and Extras > Developer for debug tools), behind an "unlock extras" toggle.
Acceptance:
- [ ] Each exposed entry works and returns cleanly; non-working ones documented.
Verify:
```sh
build/native/ape_headless --vanilla --launch-mode level_select --ticks 600 --print-mode
```
Log:
