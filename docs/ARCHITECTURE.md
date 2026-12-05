# Architecture: Ape Escape native port

Status: design baseline. Sections marked **(ADR-n)** are decided or to be decided in `docs/DECISIONS.md`;
the spike tasks in `tasks/P0-bootstrap.md` exist to confirm or overturn them with measurements.

## 1. Goals and constraints

- Run the decompiled game C natively on iOS (arm64, Metal), with macOS as the development and test target.
- Keep the PS1 build byte-identical (the decomp's matching guarantee is our best correctness oracle).
- A "vanilla mode" whose simulation is tick-for-tick identical to the original, so it can be diffed
  against PCSX-Redux. Every improvement is a setting layered on top.
- Decoupled rendering: logic at the original tick rate, display at 60 Hz, 120 Hz (ProMotion) or uncapped,
  with interpolation.
- No game data in the repository or the app bundle. The player imports their own PAL disc dump.

## 2. The big picture

```
 +---------------------------- app (iOS / macOS) -----------------------------+
 |  UIKit/AppKit shell   CADisplayLink   GameController   CoreHaptics   Files  |
 |        |                   |               |                |             |
 |  +-----v-------------------v---------------v----------------v-----------+ |
 |  | Frontend: overlay menu (cheats, states, settings), touch HUD,         | |
 |  |           input mapper (presets), frame pacer + interpolator          | |
 |  +-----------------------------+-----------------------------------------+ |
 |                                | virtual pad / commands / settings         |
 |  +-----------------------------v-----------------------------------------+ |
 |  | Game thread: decomp C (src/game, src/overlays, src/minigames)         | |
 |  |   compiled with APE_NATIVE; pointers into the PSX arena via psx_mem.h | |
 |  +---------+-------------+-------------+-------------+-------------------+ |
 |            | Psy-Q API   | Psy-Q API   | Psy-Q API   | Psy-Q API           |
 |  +---------v---+ +-------v-----+ +-----v-----+ +-----v------+ +---------+ |
 |  | GPU HLE     | | GTE (soft)  | | SPU HLE   | | CD / ISO   | | Pad/MC  | |
 |  | OT walker   | | + precision | | + XA, rev | | + IKI/MDEC | | HLE     | |
 |  +------+------+ +-------------+ +-----+-----+ +------------+ +---------+ |
 |         | draw lists                   | PCM                               |
 |  +------v-------------+         +------v------+                            |
 |  | Metal renderer     |         | AudioUnit   |                            |
 |  +--------------------+         +-------------+                            |
 +----------------------------------------------------------------------------+
        PSX arena: 2 MB RAM + 1 KB scratchpad + overlay slot, at PS1 addresses (ADR-001)
```

Source layout of the fork:

```
src/, include/          decomp game code (shared by both builds; native edits via macros / #ifdef APE_NATIVE)
port/
  CMakeLists.txt        targets: ape_core (static lib), ape_headless (CLI), ape_tests, AppleApp
  include/native/       psx_mem.h, hal_*.h, settings.h ...  (native-only headers)
  src/hal/              gpu/, gte/, spu/, cd/, pad/, mcard/, timing/, mdec/
  src/runtime/          arena, dispatch table, overlay manager, game thread, save states, rewind
  src/render/           metal/ (renderer), interp/ (interpolation), post/ (filters)
  src/frontend/         menu/, touch/, input/, cheats/, qol/
  src/debug/            state_trace.c, render_dump.c, perf overlay
  platform/apple/       iOS + macOS shell (Swift / Objective-C), Info.plist, entitlements
  gen/                  build-time generators (dispatch table, data lift) - Python
  tests/                unit tests (GTE vectors, GPU prim decode, ADPCM, ISO reader...)
tools/harness/          hazard scan, trace record/diff, task board, PS1 match guard
docs/, tasks/, .claude/ the harness
```

## 3. Memory model (ADR-001, recommended: "PSX arena")

The decomp assumes a 32-bit PS1 address space in many places (measured by `tools/harness/hazard_scan.py`,
see FACTS.md): 216 pointer-typed struct fields that are 4 bytes on PS1, pointers stored in `s32` fields
(`FlipQueue` in game.c stores `drawEnv`/`ot` as `s32`), 24-bit ordering-table links, 270 literal RAM
addresses (`(u8 *)0x80103000`), 28 function pointers built from literal addresses (the mode table in
`main.c` points at `0x80136000`, the overlay slot), ~400 scratchpad accesses, and 230 data objects that
still live only in the disassembly.

**Recommended model: keep the PS1 address space as data.**

- The runtime allocates one **arena** (2 MB main RAM + 1 KB scratchpad + guard pages). Every PS1 address
  `A` in `0x80000000..0x801FFFFF` (and its `0x00`/`0xA0` mirrors) and `0x1F800000..0x1F8003FF` maps to
  `arena + off(A)`. Translation is a mask and an add.
- **Globals live at their original addresses inside the arena.** The generator `port/gen/globals.py` reads the
  decomp's own symbol knowledge (every `D_<ADDR>_name` carries its address; `tools/data/spim_symbols` and the
  PS1 link map have the rest) and emits `#define D_800EC410_game (*(Game *)PSX_ADDR(0x800EC410))`-style
  bindings for the native build. Consequence: globals that alias into other structs (for example
  `D_800EC2C4_playerPosX` is `D_800EC2A0_player + 0x24`) keep aliasing exactly as on hardware.
- **Initial data comes from the player's disc, not from C initialisers.** At boot the runtime loads
  `SCES_015.64` from the disc into the arena exactly like the PS1 BIOS does (text bytes too: harmless, and
  they keep jump tables and data addresses right). C initialisers in `src/` are ignored natively; a
  self-check compares them against the loaded bytes in debug builds (that check also catches mistakes).
- **Pointers stored in memory stay 32-bit PS1 addresses.** Struct fields declared `T *x` become `PSXPTR(T) x`,
  which on PS1 expands to `T *` and natively to a 4-byte handle. Loads and stores convert:
  natively, `PSX_LOAD(p)` turns a handle into a host pointer and `PSX_STORE(p)` turns a host pointer into a
  handle; on PS1 both are identity. Pointers held in locals and arguments stay ordinary host pointers.
  Two implementation options, decided by spike T03:
  - **ADR-001a (C, explicit):** fields become `u32` handles and every use goes through `PSX_LOAD/PSX_STORE`.
    A libclang rewriter (`port/gen/ptr_rewrite.py`) applies the edits mechanically using the AST, so the
    roughly few thousand use sites are not hand-edited.
  - **ADR-001b (C++ for the native build only):** compile the game C as C++ with a `PsxPtr<T>` template
    (4 bytes, converts implicitly, supports `->`, `[]`, arithmetic). Only struct declarations change; use
    sites stay untouched. Cost: fixing C-vs-C++ compile differences (implicit `void *` conversions, enum
    arithmetic, `goto` over initialisers). The spike measures that error count on `src/game/` first.
- **Function pointers in memory stay PS1 code addresses.** `port/gen/dispatch.py` builds a table from every
  function's address suffix (`Camera_Update_80047BF0` -> `0x80047BF0`). Indirect calls through memory go
  via `PSX_CALL(addr, ...)`, which looks up the native function. For the overlay slot (`0x80136000`...),
  the lookup is keyed by **(address, resident overlay)**, because 50 overlays share the same addresses.
- **Overlays.** On PS1, `Cd_ReadFile_800112E4(fileId, 0x80136000)` reads overlay code+data into the slot.
  Natively the same read happens (the overlay's data and initial values arrive in the arena correctly),
  and the overlay manager records which overlay (by file id, verified by hash) is resident, which selects the
  dispatch sub-table. All overlay code is linked into the binary; symbol clashes between overlays are
  resolved by the build (each overlay compiles with `-DAPE_OVERLAY=<name>` and a name prefix map generated
  from the asm layout).
- **Heap.** The game's own allocator (`src/game/system/mem.c`) keeps working unchanged inside the arena.
- **Scratchpad and hardware registers.** Scratchpad is arena memory (`0x1F800000` maps to the 1 KB region).
  The 38 hardware-register accesses are rewritten to HAL calls under `#ifdef APE_NATIVE`.
- **Why this model:** save states and rewind become a `memcpy` of a 2 MB arena plus HAL state, and they stay
  valid across app launches and devices (no host pointers inside). Trace diffing reads the same addresses on
  both sides. On-disc data and overlay files load byte-for-byte without converters. The GPU HLE can walk
  ordering tables exactly as the hardware does.
- **Rejected alternative (ADR-001 option N, "native pointers everywhere"):** widen every pointer, convert all
  on-disc structures at load time, re-derive aliasing globals by hand. Larger diff, more silent breakage,
  and save states would hold host pointers. Kept in the ADR for the record.

## 4. Editing game code without breaking the PS1 match

- All macros used in `src/` are defined in `include/native_compat.h` (included from `ctx.h`). On PS1 that
  header expands every macro to the original expression (at most with extra parentheses):
  `PSXPTR(T)` -> `T *`, `PSX_LOAD(x)` -> `(x)`, `PSX_CALL(T, f, args)` -> `(f)(args)`, `PSX_ADDR(a)` ->
  `((void *)(a))`. Same expression, same code. The guard script proves it after every change.
- Behaviour changes use `#ifdef APE_NATIVE` blocks calling a hook in `port/src/frontend/hooks.h`
  (for example `if (ae_hook_camera_override(cam)) return;` at the top of `Camera_ReadDpad_8004925C`). Keep the
  hook small and the logic in `port/`. Each hook checks its setting and the vanilla-mode flag.
- Never reorder, rename or reformat matched code in passing: matching is fragile (register allocation,
  `-G0`, MASPSX pins in `tools/data/compiler_assignments.json`). Touch only what the task needs.

## 5. Build system

- `port/CMakeLists.txt` builds:
  - `ape_core`: every `src/**/*.c` (minus the handwritten-asm stand-ins, see 6) + `port/src/hal` +
    `port/src/runtime` + generated files from `build/native/gen/`.
  - `ape_headless`: CLI that boots from a disc image with no window and no audio device; options for
    `--ticks N`, `--trace out.jsonl`, `--input replay.json`, `--dump-frames dir`, `--state load/save`.
    This is what tests and CI run.
  - `ape_tests`: unit tests (CTest).
  - `AppleApp`: generated Xcode project (CMake `-G Xcode`, or XcodeGen from `port/platform/apple/project.yml`)
    with macOS and iOS targets sharing `ape_core`.
- Compiler: Apple clang, `-O2`, `-fwrapv` (the original relies on wrapping arithmetic), `-fno-strict-aliasing`
  (the decomp type-puns constantly), `-fsigned-char` (PS1 GCC treats `char` as signed; Apple arm64 does
  too, but the flag makes it explicit for Linux CI), `-Wno-*` only per file with a reason. UBSan + ASan in the macOS debug
  configuration.

## 6. Disc, boot and copy protection

- The player imports `Ape Escape (Europe).bin/.cue` (+ `.sbi`) through the Files app. The importer checks the
  SHA-1 from the decomp README (`abe619ea...`) and refuses other dumps with a clear message.
- `port/src/hal/cd/`: CUE parser, MODE2/2352 sector reader, ISO9660 directory reader, the game's own file
  table (`Cd_LoadFileTable_80011CF8`) works unchanged on top. XA audio sectors are served to the SPU HLE.
- CD timing: reads complete instantly by default (setting `ae.qol.instant_loads`), or with an emulated delay
  in vanilla-timing mode, since some code may rely on reads taking time (spike in T15).
- The six handwritten-asm functions get native C equivalents in `port/src/runtime/asm_stubs.c`:
  two crt0 entries (replaced by the runtime's boot), the LZ decompressor in `bns.0CF000` (plain C version,
  unit-tested against the original on real overlay data), and the COP0 breakpoint / XOR-decode routines in
  `bns.007000`, which look like the protection layer: reproduce their visible effect (the decoded words)
  rather than the debug-register tricks. Document what they guard in FACTS.md.
- LibCrypt: the native CD HAL answers subchannel queries from the `.sbi`, or the check result is set from the
  verified dump. Either way the player must own the disc dump; we never ship a cracked image.

## 7. Timing and the game thread (ADR-002)

Facts (FACTS.md): the game's vsync callback `Game_VSyncCallback_8005CF54` runs every PAL vblank (50 Hz):
it applies the queued buffer flip, counts the stage clock, samples the analog sticks into a 40-entry ring
(used for gadget gestures) and ticks the sound driver. The game logic queues a flip and the flip only
happens after 2 vblanks (`Gfx_VSyncFlip_8005DE24`, `count >= 2`), so **the game ticks at 25 Hz on PAL**.
Loading loops call `VSync(2)` while polling the CD.

Design:

- The game runs on its own **game thread** (the decomp's code is full of blocking loops). `VSync(n)` and
  `DrawSync` are the yield points: the HAL runs the registered vblank callback for each virtual vblank and
  blocks the game thread until the host releases the next one.
- **Virtual time.** The HAL owns a 50 Hz virtual vblank clock. In headless mode it runs as fast as possible
  (tests, fast-forward). In the app the frame pacer advances it by real time (with clamping on hitches).
- **Decoupled presentation.** The display runs on `CADisplayLink` at 60/120 Hz or uncapped (macOS). Each
  display frame renders the latest completed game tick, interpolated toward the next one (section 8.6).
- **Tick rate.** Vanilla: 25 Hz PAL. Spike T61 measures whether the PAL build's movement constants were
  scaled for 25 Hz (compare distances per second against NTSC footage/reference). If the PAL game runs
  slower in real time than NTSC, offer `ae.timing.tick_rate = pal25 | ntsc30` (30 Hz ticks = NTSC speed).
  Higher true logic rates (50/60 Hz) are a research item only: every per-tick constant would need scaling.
- **Latency.** Input is sampled at the last moment before each tick; the modern camera additionally reads the
  right stick every display frame (section 9.3), so camera motion feels display-rate even at 25 Hz ticks.

## 8. Rendering (ADR-003)

### 8.1 GPU HLE
- The game builds GP0 primitives in arena memory and links them into ordering tables (24-bit links), then
  calls `DrawOTag`. The HAL walks the OT in the arena like the hardware DMA does and decodes every packet:
  polygons (F3/F4/G3/G4/FT3/FT4/GT3/GT4), lines and polylines, sprites/tiles, fills, VRAM copies,
  draw-mode/texture-window/draw-area/offset/mask settings (GP0 E1..E6). `port/tests/gpu_decode` covers each.
- `LoadImage`/`StoreImage`/`MoveImage`/`ClearImage` operate on a CPU-side **VRAM shadow** (1024x512x16)
  and mark dirty rectangles for upload.

### 8.2 Metal renderer
- VRAM is a 1024x512 `R16Uint` texture; textured prims sample it in the shader with the PS1 rules:
  4/8/15-bit texture pages, CLUT lookup, texture windows, transparency bit, mask bit.
- Semi-transparency (B/2+F/2, B+F, B-F, B+F/4) is exact using **framebuffer fetch** (programmable blending,
  available on every Apple GPU): the fragment reads the destination colour and applies the PS1 formula,
  including the "set mask / check mask" bits. No blending approximations.
- Draws batch by state; the OT order is preserved (painter's algorithm, the PS1 has no depth buffer).
- **Internal resolution scaling:** the display area renders into an upscaled render target (1x..native
  device resolution). Reads of the display area by the game (`StoreImage`, `MoveImage` from the
  framebuffer, used by screen effects or pause backgrounds; T23 inventories them) trigger a downsample
  into VRAM so effects stay correct.

### 8.3 Precision ("no wobble")
- The software GTE (8.5) computes projected coordinates in fixed point exactly like the hardware (vanilla
  output) and **also** keeps float x, y and w per projected vertex. It records them in a side table keyed by
  the arena address the game writes the `xy` word to (the PGXP approach). The GPU HLE looks up each
  primitive vertex; a hit gives subpixel float positions and w for perspective-correct texturing;
  a miss (2D, sprites) falls back to the integer coords.
- Setting `ae.video.precision = original | subpixel | subpixel_perspective`.

### 8.4 Widescreen and draw distance
- Projection: the game sets the GTE projection plane distance (`Camera_SetGeomScreen_80046DA0`) and screen
  offsets. Widescreen narrows the horizontal scale (x' = x * 4/3 / aspect) inside the GTE projection under a
  setting, and widens the GPU draw area and display width. HUD (2D sprites) is re-anchored to safe areas by
  the HUD layout layer (T80), not stretched.
- Culling: object, room-grid and particle code rejects geometry outside the original 4:3 screen bounds
  (room_area.c, model.c, effect code; T80 lists every site). Those bound checks get widened under
  `APE_NATIVE` using the active aspect. Draw distance: the room-grid draw radius and fog/depth-cue far planes
  become settings (`ae.video.draw_distance`).
- iPhone aspect ratios (19.5:9) are supported, with letterbox/pillarbox options and the Dynamic Island
  and home indicator kept clear of the HUD.

### 8.5 Software GTE
- Implements every GTE command the game and Sony's libgte use (RTPS, RTPT, NCLIP, AVSZ3/4, MVMVA, NCDS,
  NCDT, NCCS, NCT, DPCS, INTPL, SQR, OP, GPF, GPL, and the register moves behind the `gte_*` macros in
  `include/inline_n.h` / `include/gte_extra.h`), bit-exact with flags (UNR division table included).
- The `gte_*` macros map to C functions natively (inline asm on PS1 is untouched). Unit-tested against
  vectors captured from PCSX-Redux (T14 records them).

### 8.6 Frame interpolation (ADR-004)
- Logic produces one complete frame per tick. To present at display rate, the renderer keeps the last two
  ticks and draws an interpolated frame in between:
  1. **Camera** (first and most visible): capture the view matrix and projection every tick; at display
     time interpolate (slerp rotation, lerp translation) and re-project.
  2. **Objects:** the GTE layer tags each projection with an identity (current rotation/translation matrix
     set via `SetRotMatrix`/`SetTransMatrix`, the vertex array address and the call site). Matching identities
     across ticks are re-projected with interpolated matrices; new/vanished identities draw unmodified.
  3. **Particles/2D:** drawn at tick positions unless they carry an identity.
- Re-projection needs the source vertices, so the GTE layer records (matrix, vertex) for tagged draws and
  the renderer re-runs projection in float on the CPU, or on the GPU via a vertex shader with the stored
  model-view matrix (decided in T60).
- Teleports and cuts: if a camera or object moves more than a threshold, or a scene/room changes, skip
  interpolation for that tick (no smearing across cuts).
- Settings: `ae.video.interpolation = off | camera | full`, `ae.video.fps_cap = 30 | 60 | 120 | display | uncapped`.

### 8.7 Post-processing
- After the scene: optional MSAA on the scene target (only meaningful with subpixel precision), texture
  filtering (nearest, bilinear with PS1-aware edge handling, xBR on texture pages at upload time), a dithering
  toggle (the PS1 dithers 24->15 bit; off = clean 24-bit output, on = original pattern, scaled), and a
  CRT/scanline filter as a final pass.

### 8.8 HD texture packs
- Texture replacement keyed by a hash of (texture page contents + CLUT contents) for the uploaded region,
  computed when `LoadImage` uploads. Packs live in the app sandbox: `textures/<hash>.png` plus a manifest.
  A dump mode writes every unique texture for pack makers.

## 9. Input (ADR-005)

### 9.1 Virtual pad
The game reads a DualShock in analog mode (pad id `0x73`, `Pad_ReadSticks_8001300C`), button bits in
`include/padbuttons.h`, the right stick into a 40-sample ring for gestures, and `Pad_Vibrate_8001418C` for
rumble. Natively, `PadRead`/libpad calls return a **virtual pad** the input layer fills before each tick.

### 9.2 Input layer
```
device (touch HUD | DualSense | other MFi pad | keyboard on macOS)
   -> device mapping (per-device remap, deadzones, curves)
   -> preset logic (Modern / Classic)          -> intents (move, camera, jump, gadget actions...)
   -> virtual pad bits + sticks  and/or  hooks into gadget/camera code
```
- **Classic preset:** the original layout; camera stays on the d-pad but the camera code is smoothed
  (analog rate, acceleration) when `ae.camera.smooth` is on.
- **Modern preset (default):** right stick = free camera; gadgets driven by intents instead of stick
  gestures (FEATURES.md has the full mapping). Implemented by hooks in the gadget and camera code rather than
  by faking stick motion, with synthesized stick gestures as the fallback for any gadget the hooks do not
  cover yet.

### 9.3 Modern camera
- Hook at `Camera_ReadDpad_8004925C` and the follow step (`Camera_FollowStep_80049614`): yaw and pitch
  come from the right stick with sensitivity, acceleration, invert options and a pitch clamp using the
  existing eye-height limits. Auto-recenter (the original `recenterTimer` logic) becomes optional with a delay.
- The camera is evaluated once per tick for the simulation (so gameplay that depends on camera yaw stays
  deterministic) and additionally once per display frame for presentation, from the same input, so the view
  turns at display rate.
- Collision: the original keeps the eye above ground (`Camera_KeepEyeAboveGround_80048F8C`); the modern camera
  adds a wall pull-in (sphere cast against room collision) so free orbiting does not clip through walls.

### 9.4 DualSense
Apple's GameController framework (`GCDualSenseGamepad`) gives buttons, sticks, touchpad, adaptive triggers,
light bar and haptics. Adaptive trigger and light bar effects are driven by game state readers (health,
gadget in use) in `port/src/frontend/dualsense.c` (FEATURES.md "DualSense deluxe").

### 9.5 Touch
A Metal-drawn HUD layer with floating left stick, a camera drag area, a context gadget wheel and jump; full
spec in FEATURES.md. Touch input goes through the same intent layer as controllers.

## 10. Audio (ADR-006)

- `src/game/sound/snd.c` is the game's own sequencer and voice driver; it programs the SPU (through register
  writes and Psy-Q `libspu` calls; T30 inventories them). The native SPU HLE emulates 24 ADPCM voices, ADSR
  envelopes, pitch, noise, FM, sweep, the 512 KB SPU RAM and the PS1 reverb unit, and mixes at 44.1 kHz.
- CD audio: XA-ADPCM streams (`Cd_PlayXA_80011F6C`, `Cd_XAManage_80012110`) decode from the disc image and mix
  in with the CD volume.
- Output: AudioUnit (RemoteIO on iOS) on its own thread, fed by a lock-free ring. The SPU advances on the
  virtual clock in step with vblanks, so audio stays in sync during fast-forward (pitch-preserved or muted:
  `ae.audio.ff_mode`).

## 11. FMV

The FMV overlay is Sony's movie sample adapted to the IKI format (`fmv_movie.c`, with a VLC table). The HAL
implements MDEC (`DecDCTin/out`, `DecDCTvlc`-family) in software and the `St*` streaming calls on top of the
CD HAL. Output frames go through `LoadImage` like on hardware. A skip button is a QoL setting.

## 12. Saves

- `libmcrd`/`libcard` calls map to a memory-card HAL backed by standard 128 KB `.mcr` images in the app's
  Documents folder (shareable through Files, compatible with DuckStation and PCSX-Redux cards).
- Save states (section 13) are separate from memory-card saves.

## 13. Save states and rewind

- A state = arena (2 MB + scratchpad) + VRAM shadow + SPU state and RAM + CD/XA position + GTE registers +
  pad/timer/HAL state + the game thread's resume point.
- **The resume point problem:** the game thread is somewhere inside nested C calls. States are therefore
  only taken at one well-defined yield point: inside `VSync()` at the start of a tick, on the game thread
  side, where the C stack is shallow and identical for a given game mode. The state stores the game mode,
  and loading a state is done by unwinding the game thread to `Game_Main_8005BDE0`'s loop
  (`longjmp` to a restart point), restoring the arena, then letting the mode handler re-enter at its
  per-frame loop. Spike T91a proves this on the in-game loop (`Game_InGame_8005BF90`) first, then extends
  to the other modes (title, menus, minigames, results), or blocks states in modes where it cannot work.
- Format: versioned header + zstd-compressed sections + PNG thumbnail. Slots per game: 10 + auto + undo.
- **Rewind:** a ring buffer of states taken every tick (or every 2), stored as XOR deltas against the
  previous state then LZ4-compressed; 2 MB arena deltas are typically small. Budget 64 MB for ~30 s at 25 Hz.

## 14. Overlay menu

- Opened with the DualSense PS button / touchpad click, a two-finger tap on touch, or Esc on macOS.
  Pauses the game thread at a tick boundary.
- Rendered in-engine (Dear ImGui with a custom theme sized for touch and navigable by controller), so it works
  the same on every input device and can draw over the game with live previews (save-state thumbnails,
  photo mode).
- Contents in FEATURES.md.

## 15. Threads

| thread | does | talks to others by |
|---|---|---|
| main / display | UIKit, CADisplayLink, Metal encode, input polling, menu | tick ring (2 snapshots of draw lists + interp data) |
| game | decomp C, HAL CPU-side work (GTE, GPU decode, CD) | semaphores at VSync; command queue for menu actions |
| audio | AudioUnit render callback | lock-free PCM ring filled by the game thread's SPU |

## 16. Platforms

- iOS/iPadOS 17+, arm64, Metal 3; macOS 14+ (Apple silicon) as dev target; headless CLI on macOS and Linux
  for CI.
- Distribution: personal signing / sideloading (Xcode, AltStore). No App Store submission is planned (the app
  needs a user-supplied disc image of a Sony game). No game data in the bundle.

## 17. Hazard classes and how each is handled

| class (`hazard_scan.py`) | handling |
|---|---|
| `scratchpad` | arena region; no code change needed under ADR-001 |
| `hw_register` | rewrite to HAL calls under `#ifdef APE_NATIVE` |
| `fixed_ram_literal` | `PSX_ADDR(0x80103000)` macro |
| `ot_24bit_link` | fine under ADR-001 (24-bit arena addresses); GPU HLE walks them |
| `ptr_to_int` / `int_to_ptr` | review each: most become `PSX_STORE`/`PSX_LOAD` |
| `func_ptr_literal` | `PSX_CALL` + dispatch table |
| `gte_macro` / `inline_asm` | native implementations of the macros (software GTE) |
| `psyq_hw_call` | HAL implementations with Sony's names and signatures |
| `vsync_wait` | yield points of the game thread |
| `extern_asm_data` | lives in the arena, loaded from the player's EXE (no conversion needed) |
| `struct_pointer_field` / `struct_fnptr_field` | `PSXPTR(T)` / `PSXFN(sig)` per ADR-001a or b |
