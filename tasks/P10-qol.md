# P10: Gameplay quality of life (milestone M10)

### T100 - Monkey tracker
Status: todo
Depends: T90
Context: FEATURES 7.1.
Steps:
1. Find where caught-monkey flags live in save data (`save.c`) and how rooms list their monkeys (room/monkey tables,
   `monkey.c`); find monkey names/portraits (monkey book overlay). Document in FACTS.md.
2. Overlay page: per stage, monkeys caught/remaining, room, name, portrait (rendered from VRAM data, no extracted files).
3. HUD option: nearest-uncaught-monkey indicator and per-room counter; optional ping sound.
Acceptance:
- [ ] Tracker matches the game's own monkey count in 5 stages at several points.
Verify:
```sh
ctest --test-dir build/native -R tracker
```
Log:

### T101 - Skip and speed
Status: todo
Depends: T90
Context: FEATURES 7.2.
Steps:
1. FMV skip (any button; first-viewing rule stored in settings), cutscene skip (find the cutscene overlay's end path),
   boot logo / notice screen skip, instant text, shorter fades, instant loads with a one-tick minimum.
2. Each toggle independent; vanilla off.
Acceptance:
- [ ] Every skip works without breaking state (traces after a skip converge to the same in-game state as watching).
Verify:
```sh
bash tools/harness/dev.sh parity
```
Log:

### T102 - Speedrun tools and ghosts
Status: todo
Depends: T90, T40
Context: FEATURES 7.3.
Steps:
1. IGT from `stageClock` and a load-removed RTA; splits on stage-clear transitions (`TRANSITION_RESULTS` etc. in
   `ingame.c`); personal bests; on-screen deltas; input display.
2. Ghost recording during time attack (position, facing, animation frame per tick); ghost drawing via the player
   model draw path with semi-transparency; best ghost per stage; export/import.
3. Assisted/cheat flag on runs.
Acceptance:
- [ ] A recorded ghost replays in sync with the original run's trace positions.
Verify:
```sh
ctest --test-dir build/native -R ghost
```
Log:

### T103 - Assist options
Status: todo
Depends: T91, T93
Context: FEATURES 7.4.
Steps:
1. Room checkpoint auto-state on room entry + "Restart room" in pause and overlay menus.
2. Infinite/extra lives, forgiving time attack (x1.5), game speed 0.75x/0.5x, aim assist strength, camera follow strength.
3. Defaults: all off. ASK RY before changing any default.
Acceptance:
- [ ] Each assist works and flags runs as assisted.
Verify:
```sh
ctest --test-dir build/native -R assist
```
Log:
