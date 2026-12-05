# P7: Modern camera and controls (milestone M7)

### T70 - Input map of the original, verified
Status: todo
Depends: T43
Context: FACTS "Input" open questions; FEATURES 1.1.
Steps:
1. From the code (player.c, gadget.c, gadgets/*.c, camera*.c, pause.c, vehicle.c, rc_car.c, overlays) build the
   authoritative map: every button and stick read, in which mode, what it does. Write `docs/INPUT_MAP.md`.
2. Document each gadget's stick gesture recognisers (the 40-sample history and `rightGesture[]`), thresholds and
   the state they drive. This is the contract the Modern intents must satisfy.
3. Update FEATURES 1.1 / 1.2 where a "verify" was wrong.
Acceptance:
- [ ] Every PAD_* read site in the game is covered by INPUT_MAP.md (script counts sites vs entries).
Verify:
```sh
grep -rc "PAD_" src | awk -F: '{s+=$2} END {print s}'
```
Log:

### T71 - Modern camera
Status: todo
Depends: T70, T60
Context: ARCHITECTURE 9.3; FEATURES 1.2 "Camera".
Steps:
1. Hook `Camera_ReadDpad_8004925C` / `Camera_FollowStep_80049614` under `APE_NATIVE`: yaw/pitch from the right stick
   intent (analog, sensitivity, response curve, invert), pitch clamp from the original eye-height limits.
2. Optional auto-recenter with delay; R3 recenter.
3. Wall pull-in using the room collision (`collision.c`) so the eye never ends up behind geometry.
4. Display-rate evaluation for presentation (interpolation path from T60) with the tick-rate evaluation for simulation.
5. Keep event cameras, radar view, first-person, slingshot aim and vehicle cameras working (each tested).
Acceptance:
- [ ] Camera feels free and smooth on DualSense; all special camera modes still work (checklist in the Log).
- [ ] Vanilla parity unchanged.
Verify:
```sh
bash tools/harness/dev.sh parity
```
Log:

### T72 - Modern gadget intents
Status: todo
Depends: T70
Context: ADR-005; FEATURES 1.2 per-gadget table.
Steps:
1. Define the intent API (`port/src/frontend/input/intents.h`): move, camera, jump, crouch, gadget_use(tap/hold),
   aim(on/off, vector), gadget_select(slot/next/prev), quick_melee, look, recenter.
2. Per gadget, a hook in its code path that consumes intents instead of stick gestures (Stun Club, Monkey Net,
   Slingshot incl. over-the-shoulder aim and reticle, Super Hoop, Sky Flyer, RC Car incl. left-stick driving,
   Monkey Radar, Magic Punch, swimming/water net, each vehicle).
3. Fallback: gesture synthesizer that turns an intent into the stick sample sequence the original recogniser
   expects (for anything not hooked yet).
4. Playtest every stage section that depends on a gadget (list from INPUT_MAP.md).
Acceptance:
- [ ] Every gadget usable with the Modern mapping; puzzle/boss checklist passes in Modern.
- [ ] Classic preset unchanged; vanilla parity unchanged.
Verify:
```sh
bash tools/harness/dev.sh parity
```
Log:

### T73 - Modern touch UI
Status: todo
Depends: T72, T51
Context: FEATURES section 2.
Steps:
1. Implement the Modern touch layout on the intent API: floating stick, camera drag area with inertia, Jump,
   Gadget (tap/hold with spin hint), Crouch, Aim mode for the Slingshot, gadget wheel, contextual buttons.
2. Layout editor (move/resize/opacity), per-device profiles, safe-area aware; haptic taps.
3. Classic touch option (virtual gadget stick).
Acceptance:
- [ ] The playthrough checklist's first world is completable on touch in Modern; Ry signs off on the feel.
Verify:
```sh
xcodebuild -scheme ApeEscape-iOS -destination 'generic/platform=iOS' build
```
Log:

### T74 - Presets and remapping
Status: todo
Depends: T72
Steps:
1. Preset system (Modern default, Classic), per-device remap with capture UI hooks (UI itself in P9), deadzones,
   response curves, sensitivities; stored per controller type.
2. Vanilla mode forces Classic with no fixes.
Acceptance:
- [ ] Remapping round-trips through the settings file; conflicts detected.
Verify:
```sh
ctest --test-dir build/native -R "input_presets|settings_registry"
```
Log:
