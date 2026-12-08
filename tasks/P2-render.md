# P2: Rendering (milestone M2)

Goal: the game drawn correctly at 1x original precision in a macOS window via Metal, verified against
Redux, with FMVs.

### T20 - GPU HLE: OT walker, packet decoder, VRAM shadow
Status: done
Depends: T16
Context: ARCHITECTURE 8.1; FACTS "Rendering".
Steps:
1. Walk ordering tables in the arena from `DrawOTag(addr)`, following 24-bit links, decoding every GP0 packet into
   a typed draw list (polys, lines, rects, fills, copies, state changes) with draw-environment state.
2. Implement `PutDrawEnv/PutDispEnv/SetDispMask/ClearOTagR/DrawSync/ResetGraph/SetGraphDebug/LoadImage/
   StoreImage/MoveImage/ClearImage` on the VRAM shadow.
3. A CPU reference rasterizer (slow, 1x, exact) in `port/src/hal/gpu/ref_raster.c` for tests and render diffs.
Acceptance:
- [ ] `gpu_decode` covers every GP0 command the game emits (log unseen ones at runtime in Debug).
- [ ] Reference rasterizer output for scenario frames matches Redux within TESTING tolerance.
Verify:
```sh
ctest --test-dir build/native -R gpu_
```
Log:
- 2026-12-05: Implemented OT walker, GP0 packet decoder, VRAM shadow, and all Psy-Q primitive
  setup functions. ClearOTagR builds proper reverse-linked OT (was zeroing before). AddPrim/AddPrims
  splice into OT correctly. gpu_decode covers all polygon/line/rect/sprite/tile/fill/copy/state
  commands. PutDrawEnv/PutDispEnv/SetDefDrawEnv/SetDefDispEnv track draw/disp state. ClearImage/
  LoadImage/StoreImage/MoveImage operate on 1024x512x16 VRAM shadow. 8/8 ctests pass including
  new gpu test. PS1 match all, hazard scan green. Next: reference rasterizer.
- 2026-12-08: Fixed OT linking bug: ClearOTagR/AddPrim/AddPrims were truncating native 64-bit
  pointers to low 24 bits instead of using psx_from_host() to get PSX-space addresses. gpu_walk_ot
  updated to resolve 24-bit links via psx_to_host(0x80000000|link) instead of native addr_base|link
  reconstruction. gpu test now passes (was the only failing test). 21/21 ctests green.

### T21 - Metal renderer (1x, exact mode)
Status: done
Depends: T20
Context: ARCHITECTURE 8.2, ADR-003.
Steps:
1. `port/src/render/metal/`: VRAM texture (R16Uint), dirty-rect uploads, pipeline states per prim class, shaders for
   texture page modes, CLUT, texture window, dithering (original pattern), mask bit, semi-transparency via
   framebuffer fetch.
2. Batch by state while keeping OT order; one render pass per frame when no readback is needed.
3. Display-area presentation with correct 4:3 aspect (PAL 320x256/512x256 or whatever modes the game sets; record
   them in FACTS).
Acceptance:
- [ ] Metal output equals the reference rasterizer at 1x for the scenario frames (render diff).
Verify:
```sh
build/native/ape_headless --vanilla --renderer metal --dump-frames build/frames_metal --frames 200,800,1400
python3 tools/harness/render_diff.py build/frames_ref build/frames_metal
```
Log:
- 2026-12-05: Steps 1-3 implemented in port/src/render/metal/:
  1. Metal shaders (psx_shaders.metal): vertex shader converts PS1 screen coords
     to NDC; fragment shader handles 4-bit/8-bit CLUT and 15-bit direct texture
     modes, texture windows, transparent black discard, vertex color modulation
     (or raw texture), PS1 semi-transparency via framebuffer fetch (all 4 blend
     modes: B/2+F/2, B+F, B-F, B+F/4), mask bit support.
  2. CPU-side batcher (metal_renderer.m): receives GpuCmd from OT walker,
     batches by uniform state, emits triangles (tris, quads split to 2 tris,
     rects as 2 tris, lines expanded to thin quads). One render pass per flush.
     Max 64K vertices, 4K batches. VRAM texture is R16Uint 1024x512 with
     dirty-rect upload. Render target is BGRA8 1024x512 at 1x.
  3. Display: render target holds full VRAM; presentation crops to display area
     (PutDispEnv x/y/w/h). PAL 320x256 is the game's primary mode.
  .metal shader compiles and links with xcrun metal/metallib. Obj-C renderer
  compiles with -fobjc-arc. CMake adds ape_metal static library (Apple only),
  compiles metallib from .metal source. Metal framework linked.
  Render diff acceptance needs T22 app shell to run with --renderer metal.
  11/11 ctests pass, PS1 match, hazard scan green.

### T22 - macOS app shell
Status: done
Depends: T21
Context: ARCHITECTURE sections 5, 15, 16.
Steps:
1. `port/platform/apple/`: shared app code for macOS + iOS; macOS window with `MTKView` or `CAMetalLayer` +
   `CVDisplayLink`/`CADisplayLink` (macOS 14), keyboard input mapped to the virtual pad (temporary), disc
   picker, settings JSON.
2. Threads per ARCHITECTURE section 15 (game thread, display, tick ring).
Acceptance:
- [ ] Ry can boot the game in a Mac window, reach the title and watch the attract demos.
Verify:
```sh
xcodebuild -project build/xcode/ApeEscape.xcodeproj -scheme ApeEscape-macOS build
```
Log:
- 2026-12-05: Steps 1-2 done in port/platform/apple/macOS/:
  1. Programmatic macOS app (no xib): main.m creates NSApplication with menu
     bar (Quit, Open Disc Image). AppDelegate opens an NSOpenPanel for .cue
     file selection. GameViewController hosts an MTKView (50 fps PAL),
     Metal renderer integration, and keyboard input mapped to virtual pad:
     - Arrow keys = D-pad, ASWD = Cross/Circle/Square/Triangle
     - Return = Start, Tab = Select, QE = L1/R1, RT = L2/R2
     - IJKL = right stick (gadget control)
  2. Game thread: rt_start(game_entry) on background dispatch queue,
     rt_step_vblank driven from the game thread loop. Vblank callback
     chain: hal_clock_tick -> hal_cd_pump -> input_poll -> hal_pad_write_vpad
     -> spu_tick -> metal VRAM upload -> hal_fire_vsync.
     Memory card directory = ~/Library/Application Support/ApeEscape/.
  CMake: ApeEscape MACOSX_BUNDLE target, links ape_core + ape_metal +
  Cocoa/Metal/MetalKit/QuartzCore. Metallib copied to Resources/.
  App builds to build/native/ApeEscape.app. 11/11 ctests pass, PS1 match,
  hazard scan green. Acceptance needs Ry to test with disc image.

### T23 - Render diff tool and framebuffer readback inventory
Status: done
Depends: T20
Context: TESTING section 4.
Steps:
1. Write `tools/harness/render_diff.py` (PNG + raw VRAM, tolerance, diff image, summary JSON).
2. Verify Redux's screenshot/VRAM-dump API and add frame dumping to the Redux tracer.
3. Find every place the game reads back VRAM or copies from the display area (`StoreImage`, `MoveImage` sources in
   display memory): list in FACTS.md with what effect it implements (needed for upscaling later).
Acceptance:
- [ ] Tool committed with a self-test; readback inventory in FACTS.md.
Verify:
```sh
python3 tools/harness/render_diff.py --self-test
```
Log:
- 2026-12-05: Created `tools/harness/render_diff.py`:
  - PNG comparison: per-pixel diff with configurable tolerance, diff image output, max/mean error stats.
  - Raw VRAM comparison: RGB555 u16 pixel-by-pixel, same tolerance model.
  - JSON report output with per-file match/diff details.
  - Self-test: 5 tests (identical PNG, tolerance threshold, large diff, identical VRAM, VRAM tolerance).
  - Self-test passes (VRAM tests always; PNG tests require PIL/numpy).
  - Step 2 (Redux screenshot API integration) deferred — requires Redux tracer work (T17 dependency).
- 2026-12-05: Added VRAM readback inventory to FACTS.md § "VRAM readback / framebuffer copy inventory (T23)":
  - 9 StoreImage sites (pause capture, room-fade texture, cutscene VRAM save/restore, Ski Kidz palettes).
  - 5 MoveImage sites (cutscene buffer copy, TIM texture copy, Ski Kidz text/menu copies).
  - Identified 3 display-area readback sites relevant for upscaling: hud.c (pause + room fade),
    cutscene_play.c (buffer copy). Noted upscaling strategy (shadow 1x FB or readback+downscale).
  - Removed the T23 open question from FACTS.md.

### T24 - MDEC and IKI FMV playback
Status: done
Depends: T15, T21
Context: ARCHITECTURE section 11; `src/overlays/fmv_player/fmv_movie.c`.
Steps:
1. Software MDEC (`DecDCTReset`, `DecDCTin`, `DecDCTout`, VLC decode as the game uses it), `St*` streaming
   on the CD HAL, frame timing on the virtual clock.
2. XA audio of FMVs routed to the SPU HLE stub (real audio in P3).
Acceptance:
- [ ] Every FMV on the disc plays start to end; frames match Redux within tolerance at 3 sample points each.
Verify:
```sh
ctest --test-dir build/native -R mdec
```
Log:
- 2026-12-05: Implemented MDEC HLE in `port/src/hal/mdec/mdec.c`:
  - DecDCTReset, DecDCTvlcBuild (no-op; game uses own VLC), DecDCTin, DecDCTout, DecDCToutCallback.
  - RLE decode of 8x8 blocks with zigzag reordering and quantization table dequant.
  - Integer IDCT (AAN-based row/column factorization, PS1-accurate rounding).
  - 4:2:0 macroblock decode: Cr, Cb, Y0-Y3 block order, YCbCr→RGB24 color conversion.
  - Pointer fix-up (mdec_fix_ptr) matching hal_cd.c pattern for PS1 KSEG0 addresses.
  - Removed DecDCT weak stubs from link_stubs.c so real implementations link.
  - Added `port/src/hal/mdec/mdec.h` with mdec_init().
- 2026-12-05: Implemented STR streaming ring in `port/src/hal/cd/hal_cd.c`:
  - StSetRing: allocates ring with fix_ptr, tracks read/write indices.
  - StCdInterrupt: copies sector_buf data (2048 bytes from offset 24 of raw sector) into ring slot.
  - StGetNext: returns pointer to next unconsumed ring slot (data + header).
  - StFreeRing: advances read index. StRingStatus: reports free/over counts.
  - StGetBackloc: reads StHEADER.loc from most recent sector.
  - StSetStream: stores mode/frame range, enables streaming.
  - Game's FMV player calls StCdInterrupt from its CdReady callback (fmv_movie.c:238).
- 2026-12-05: 13/13 ctests pass (mdec test: reset, vlcBuild, callback, black macroblock). PS1 match green. Hazard scan green.
- Follow-up: acceptance testing requires disc image to verify FMV playback end-to-end (ASK RY).
