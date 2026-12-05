# Feature spec: Ape Escape for iOS

The product, as Ry signed off on it (December 2026). Each feature lists its settings key, its default and its
**vanilla** value (vanilla mode = original simulation, used by the trace oracle and by purists).
"Verify" marks a detail about the original game that the implementing task must confirm in code or in game
before relying on it.

Approved scope:
- Core: native iOS port, modern camera and controls, touch UI, PS5 DualSense, decoupled 60 fps / uncapped
  rendering, in-game overlay menu (cheats, save states and more).
- Controls: **presets, Modern by default**, Classic kept.
- Visuals: **true widescreen**, **no wobble / sharp 3D**, **texture options** (filtering + HD packs),
  **post-processing** (MSAA, dithering toggle, CRT filter).
- Gameplay: **monkey tracker**, **skip and speed**, **speedrun tools**, **assist options**.
- Extras: **DualSense deluxe**, **hidden content**.
- Not in scope for now: gyro aiming, iCloud sync, Game Center. (Keep the architecture friendly to them:
  save files in one folder, an achievements hook point in the event bus.)

---

## 1. Controls

### 1.1 What the original does (from the code; FACTS.md has references)
- Left stick: move Spike. **Right stick: the active gadget** (club swings, net sweeps, slingshot aim,
  hoop/flyer spins, RC car driving), read through a 40-sample stick history for gestures.
- R1 or R2: jump (both work, `player.c`). L1/L2: camera functions in `camera.c` (look mode, radar close-up);
  verify exact roles. L3/R3: used by player code (verify: crouch and first-person look).
- D-pad: camera yaw (left/right) and eye height (up/down), fixed rate (`Camera_ReadDpad_8004925C`).
- Face buttons: the four gadget slots (verify in the gadget code which button maps to which slot and whether
  pressing selects or uses). Select: gadget screen. Start: pause.

### 1.2 Modern preset (default) on a DualSense / any extended gamepad

| input | action |
|---|---|
| Left stick | move (analog, as original) |
| Right stick | camera orbit: yaw + pitch, sensitivity/accel/invert settings |
| Cross | jump (double jump as original) |
| Circle | crouch (hold) / crawl |
| Square | quick gadget: the "melee" slot (Stun Club by default) |
| Triangle | first-person look (toggle) |
| R2 | **use equipped gadget** (tap / hold per gadget, below) |
| L2 | **aim** (slingshot over-the-shoulder aim, RC car brake/reverse, radar target lock) |
| R1 / L1 | next / previous gadget |
| D-pad | the four original gadget slots (up/right/down/left = the original face-button slots) |
| R3 | recenter camera behind Spike |
| L3 | toggle walk / tip-toe (verify original analog sneak behaviour) |
| Options | pause (original pause screen) |
| Create | gadget screen (original Select) |
| Touchpad click | overlay menu; touchpad swipe left/right = cycle gadgets |
| PS button | overlay menu (when the OS lets the app see it; otherwise touchpad) |

Per-gadget behaviour in Modern (each one replaces a stick gesture with an intent; implement via hooks in the
gadget code, task T71):

| gadget | Modern control | original control |
|---|---|---|
| Stun Club | R2 tap: swing toward the stick direction (or camera forward if stick idle); R2 hold: spin attack; Square: same as R2 from any gadget | right-stick flick / rotate |
| Monkey Net (Time Net) | R2 tap: forward sweep; hold: wide sweep; auto-orient toward the nearest monkey in a narrow cone (assist setting) | right-stick sweep |
| Slingshot | hold L2: over-the-shoulder aim, right stick aims a reticle, R2 fires; R2 without L2: fire forward with soft aim-assist (setting) | right stick aims, release fires (verify) |
| Super Hoop | hold R2: spin the hoop (speed rises while held) | rotate right stick |
| Sky Flyer | hold R2: spin to rise; release: glide down | rotate right stick |
| RC Car | R2: deploy; then left stick steers, R2 throttle (analog), L2 brake/reverse, Cross returns | right stick drives |
| Monkey Radar | R2: open radar view; L1/R1 cycle targets; Circle exits | right stick / buttons (verify) |
| Magic Punch | R2: punch toward stick / camera forward | right-stick flick |
| Water net / swimming | R2 hold: swim stroke / boost; in water the net uses R2 | right stick (verify) |
| Vehicles (boat, tank, Specter Land rides) | left stick drive, right stick camera/turret where the vehicle has one, R2 fire / paddle | per vehicle (verify each in vehicle.c, rc_car.c, overlays) |

Camera (Modern): free orbit with pitch clamp from the original eye-height limits, wall pull-in, optional
auto-recenter after N seconds idle (`ae.camera.autocenter_delay`, default 2.5 s, 0 = off), smoothing at display
rate, FOV slider (`ae.camera.fov`, original by default), separate sensitivities for stick and touch.

### 1.3 Classic preset
The original layout exactly, plus optional fixes that do not change gameplay: analog camera speed on the
d-pad (`ae.camera.smooth`, on), configurable stick deadzones, button remapping. In vanilla mode Classic
is forced and every fix is off.

### 1.4 Remapping
Full remap per preset and per device, saved by controller type. Remap screen in the overlay menu with
"press the button" capture, conflict warnings and reset-to-default.

## 2. Touch UI

Shown when no controller is connected (auto-hide when one connects; setting to force on/off).

Modern touch layout (landscape):
- **Left half:** floating analog stick (appears under the thumb; dead zone and max radius settings).
- **Right half background:** drag to orbit the camera (sensitivity, invert, inertia).
- **Right thumb cluster:** large **Jump**; large **Gadget** button (tap / hold per the table above; hold shows
  a radial "spin" hint for hoop/flyer/club spin); **Crouch**; **Aim** toggle when the Slingshot is equipped
  (in aim mode the right-half drag aims the reticle and the Gadget button fires).
- **Gadget wheel:** the four slots as small icons above the Gadget button; tap to equip, long-press opens the
  full gadget screen.
- **Top bar:** pause, overlay menu, (optional) rewind hold button and fast-forward toggle.
- Contextual buttons appear only when relevant (Return for the RC car, Exit for radar, vehicle fire).
- **Classic touch option:** a right-side virtual stick that feeds the original gadget gestures, for players who
  want the original feel.
- **Layout editor:** drag, resize, opacity, per-device profiles (iPhone, iPad, iPad with keyboard, large
  displays) and safe-area aware (Dynamic Island, home indicator). Reset to default.
- Haptic tick on button press (UIImpactFeedbackGenerator, setting), rumble events mapped to light haptics.
- Multi-touch: stick + camera + buttons concurrently; no button blocks the stick.

## 3. PS5 DualSense ("DualSense deluxe")

Through the GameController framework (`GCDualSenseGamepad`), all optional:
- **Adaptive triggers:** R2 with the Slingshot = "weapon" effect (resistance that snaps at the fire point);
  RC car = throttle resistance that rises with speed; Sky Flyer = light vibration while spinning; Super Hoop =
  pulsing resistance; everything else = off. L2 aim = light resistance.
- **Haptics:** the original `Pad_Vibrate_8001418C` events mapped to richer haptic patterns (big motor = low
  frequency, small = high), plus subtle cues: gadget swap tick, monkey caught, coin collected.
  Intensity slider; "original rumble only" option.
- **Light bar:** Spike's health (cookies: green -> yellow -> red), flashes on damage, red/blue siren pulse while
  a monkey's alarm light is on (verify where the game exposes monkey alert state), gadget colour while aiming.
  Off / health / ambient options.
- **Touchpad:** click = overlay menu; swipe = cycle gadgets.
- Battery level shown in the overlay menu. Other MFi/Xbox pads get the same mapping minus the deluxe effects.

## 4. Display, frame rate and visuals

| setting | values | default | vanilla |
|---|---|---|---|
| `ae.video.fps_cap` | 30, 60, 120, display, uncapped (macOS) | display (60 or 120 on ProMotion) | n/a (presentation only) |
| `ae.video.interpolation` | off, camera, full | full | off |
| `ae.timing.tick_rate` | pal25, ntsc30 (only if T61 shows it is right) | pal25 | pal25 |
| `ae.video.aspect` | 4:3, 16:9, device (fill), custom | device | 4:3 |
| `ae.video.hud_anchor` | original, safe-area corners | safe-area | original |
| `ae.video.draw_distance` | original, far, max | far | original |
| `ae.video.resolution` | 1x, 2x, 4x, native | native | 1x |
| `ae.video.precision` | original, subpixel, subpixel_perspective | subpixel_perspective | original |
| `ae.video.texture_filter` | nearest, bilinear, xbr | nearest | nearest |
| `ae.video.texture_pack` | none, <installed packs> | none | none |
| `ae.video.texture_dump` | off, on | off | off |
| `ae.video.msaa` | off, 2x, 4x | 4x | off |
| `ae.video.dither` | original, off, scaled | off | original |
| `ae.video.crt` | off, scanlines, crt | off | off |

Notes: presentation settings (fps cap, resolution, filters) do not change simulation, so they are allowed in
vanilla mode; vanilla only pins settings that change what the game computes. FMV keeps its own aspect.

## 5. The overlay menu

Opened from the touchpad/PS button, the top-bar button on touch, two-finger tap, or Esc (macOS). The game
pauses at a tick boundary; a blurred live frame sits behind the menu.

1. **Resume**
2. **Save state / Load state**: 10 slots per save file + 1 auto (taken when the app goes to background)
   + "undo last load". Each slot: thumbnail, stage/room name, date, play time. Quick save / quick load hotkeys
   (remappable; default: hold Create + R1 / Create + L1).
3. **Rewind**: toggle; hold-to-rewind hotkey (default: hold L1+L2 on pad; on touch, a hold button). Rewind
   preview scrubber in the menu (last ~30 s).
4. **Fast forward**: toggle / hold hotkey, speed 2x/3x/4x/unlimited, audio muted or pitched.
5. **Cheats** (section 6)
6. **Assist** (section 7.4)
7. **Monkey tracker** (section 7.1)
8. **Speedrun** (section 7.3)
9. **Photo mode**: freezes the game, free camera (fly, orbit Spike), FOV, roll, depth of field, hide HUD,
   filters, saves to Photos.
10. **Settings**: Video, Audio (master, music, SFX, CD/XA volume, mono/stereo), Controls (preset, remap,
    sensitivity, deadzones, invert), Touch layout editor, DualSense, Gameplay QoL, Accessibility (bigger
    HUD, colour-blind-friendly radar dots, hold-instead-of-mash where the game has mashing).
11. **Extras** (section 8)
12. **Performance overlay**: fps, frame time graph, tick time, GPU time, thermal state.
13. **Quit to title** (with confirm) and **Manage memory cards** (import/export `.mcr` through Files).

## 6. Cheats

All cheats are native-only, off in vanilla, show a small "cheats on" marker in the overlay and mark
speedrun splits and personal bests as invalid. Implemented as typed accessors on arena state or as hooks;
every address is verified in code (task T93 builds the list with references).

| cheat | how (verify each) |
|---|---|
| Infinite lives | pin `D_800EC410_game.lives` (`include/game.h` 0x8144) |
| Infinite health | pin Spike's cookies (`D_800EC388_playerCookies`, verify meaning) |
| Invincibility | hook the damage path in `player.c` / collision contact handling |
| All gadgets | set the gadget-owned flags in the save data (`save.c`) |
| Max coins / energy chips | set the counters (save + HUD) |
| Unlock all stages | set the stage-clear flags (`save.c`), level select shows everything |
| Unlock minigames | Ski Kidz Racing, Specter Boxing, Galaxy Monkey coin requirements |
| Moon jump / high jump | scale jump velocity in `player.c` |
| Speed multiplier | scale Spike's run speed (0.5x..2x) |
| Freeze time-attack clock | hold `stageClock` (`StageClock_Tick_8005DDD0`) |
| Monkeys can't flee | hook monkey alert/flee AI in `monkey.c` |
| Show all monkeys | draw monkeys through walls with an outline (renderer hook) |
| Instant catch | net captures on contact regardless of state |
| Slow motion | 0.5x virtual clock |
| Room warp | jump to any stage/room (reuses the level-select overlay machinery) |
| Raw codes | **GameShark / Action Replay codes for the PAL version.** Because the arena *is* PS1 RAM at PS1 addresses, standard 8-digit code types (80/30/D0/E0...) apply directly every tick. Code list editor, import from text. |

## 7. Gameplay quality of life

### 7.1 Monkey tracker
- Overlay page per stage: every monkey by name and portrait (from the game's own monkey book data, verify
  in `monkey_book` overlay), caught / not caught, which room it lives in.
- In-game HUD option: a small indicator pointing toward the nearest uncaught monkey in the current room, and
  a "monkeys left in this room" counter. Optional ping sound.
- Data source: the save flags the game uses for caught monkeys (`save.c`) and the per-room monkey tables.

### 7.2 Skip and speed
- Skip FMVs (any button, after first viewing or always), skip cutscenes (in-engine `cutscene` overlay),
  skip boot logos and notice screens, faster text boxes (instant text), shorter fades.
- Instant room loads (CD HAL returns data at once; keep a minimum of one tick so state machines still step).
- All individually toggleable under Settings > Gameplay QoL. Vanilla: all off.

### 7.3 Speedrun tools
- In-game timer from the game's own stage clock (`stageClock`, PAL vblanks) plus a real-time timer that
  excludes load time; display formats; per-stage splits saved automatically on stage-clear transitions;
  personal bests; comparison deltas on screen.
- **Time-attack ghosts:** record Spike's position, facing and animation frame every tick during time-attack
  runs; replay as a translucent Spike drawn with the game's own model code (semi-transparency mode).
  Saves best ghost per stage. Ghost files are shareable.
- Input display overlay (stick + buttons) for recording.
- Any cheat or assist marks the run as assisted.

### 7.4 Assist options (separate from cheats)
- Extra lives on game over / infinite lives.
- **Room checkpoint:** an automatic save state on room entry; "Restart room" in the pause and overlay menus.
- Forgiving time attack (time limits x1.5, runs marked assisted).
- Game speed 0.75x / 0.5x.
- Slingshot and net aim assist strength.
- Camera auto-follow strength.

## 8. Hidden content (Extras)

- **Banana Dance minigame (MINI3):** present on the disc but never launched by the PAL game. Add an Extras
  entry that launches it through the same path the other minigames use (`Minigame_Run_80011A2C`), after
  checking it runs correctly (it may need input or video fixes; T120 investigates and documents).
- **Developer debug menu:** the game ships a debug menu (`src/game/debug/debug_menu.c`, the minigame debug
  menu mode `DebugMinigameMenu_Main_8008D2D0`, KAKERU movement values, monkey colour and collision test
  windows). Expose under Extras > Developer, read-only by default.
- **Level select, sound test, cutscene viewer, demo room:** overlays exist (`level_select`, `sound_test`,
  `cutscene_viewer`, `demo_room`, `stage0_demo`). Expose each that works; label anything unfinished.
- Unused content documented on TCRF can be added later as found.

## 9. Settings storage and defaults

- One JSON file in the app's Documents folder, keys as in this document, written atomically.
- Vanilla mode (`ae.vanilla = true`) forces every simulation-affecting key to its vanilla value without
  overwriting the user's choices, and shows a badge.
- Each key has: type, default, vanilla value, range, the menu page it appears on. The registry lives in
  `port/src/frontend/settings_registry.c` and is the single source of truth (menu and docs generated from it).

## 10. App shell

- First run: import the disc dump (Files picker, or drop into the app's Documents folder via Finder/Files),
  verify SHA-1, then optional controller setup and a quick controls tutorial screen.
- Background/foreground: pause at tick boundary, auto save state, stop audio; resume restores.
- Game library screen kept minimal (one game), with memory-card manager and settings.
- iPad: same app, layouts adapt; external display/AirPlay mirrors the game full-screen (stretch goal).
