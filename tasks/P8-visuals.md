# P8: Visual upgrades (milestone M8)

### T80 - True widescreen, HUD anchoring, culling and draw distance
Status: todo
Depends: T60
Context: ARCHITECTURE 8.4; FEATURES section 4.
Steps:
1. Projection: horizontal scale in the GTE projection per `ae.video.aspect`; widen draw area/display width.
2. Find every screen-bounds culling site (room grid, models, effects, monkeys, items; search the projected-coordinate
   comparisons against 320/256-like bounds and OT/Z limits) and widen under `APE_NATIVE`. List them in FACTS.md.
3. HUD: re-anchor 2D elements to safe-area corners (`hud.c`, `countdown.c`, message windows, radar).
4. Draw distance: room-grid draw radius and depth-cue far plane settings.
5. Menus, FMVs and minigames: decide per screen (keep 4:3 pillarboxed when stretching would break them).
Acceptance:
- [ ] No geometry popping at the screen edges in 16:9 and 19.5:9 across the perf scenes and 5 more stages.
Verify:
```sh
build/native/ape_headless --aspect 19.5:9 --dump-frames build/ws --frames 300,900,1500
```
Log:

### T81 - Subpixel precision and perspective-correct texturing
Status: todo
Depends: T21, T14
Context: ARCHITECTURE 8.3.
Steps:
1. Side table keyed by arena address of each projected `xy` word: float x, y, w; invalidated per frame.
2. GPU HLE looks up vertices; renderer uses float positions and perspective-correct UVs when available.
3. Handle the cases that break PGXP-style approaches (vertices modified after projection, sprites, 2D overlays):
   detect stale entries by comparing the integer value still matches.
Acceptance:
- [ ] Wobble gone and textures stable in the perf scenes; no new holes or cracks (review gallery).
Verify:
```sh
build/native/ape_headless --precision subpixel_perspective --resolution 4x --dump-frames build/prec --frames 300,900
```
Log:

### T82 - Resolution scaling and readback correctness
Status: todo
Depends: T23, T21
Steps:
1. Upscaled display-area render targets (1x..native), downsample on readback sites from FACTS (T23 inventory).
2. Dynamic resolution option for thermal pressure.
Acceptance:
- [ ] Every readback effect (pause background, transitions...) looks right at native resolution.
Verify:
```sh
build/native/ape_headless --resolution native --dump-frames build/res --frames 300,900
```
Log:

### T83 - Texture filtering and HD texture packs
Status: todo
Depends: T21
Context: ARCHITECTURE 8.7, 8.8.
Steps:
1. Bilinear with PS1-aware edges (no bleeding across texture-page atlas neighbours, respect the transparency colour),
   xBR (or similar) scaling on texture-page upload with a cache.
2. Texture dump mode and replacement packs keyed by (page + CLUT) content hash, with a manifest; loader in the sandbox.
Acceptance:
- [ ] A test pack replaces a known texture; dump mode writes unique textures only.
Verify:
```sh
ctest --test-dir build/native -R texpack
```
Log:

### T84 - Post-processing: MSAA, dithering, CRT
Status: todo
Depends: T81
Steps:
1. MSAA on the scene target (with framebuffer-fetch blending kept correct per sample).
2. Dithering modes: original, off, scaled.
3. CRT/scanline final pass (a couple of presets).
Acceptance:
- [ ] Each setting works at 120 Hz on the reference device within budget.
Verify:
```sh
build/native/ape_headless --msaa 4 --dither off --crt scanlines --dump-frames build/post --frames 300
```
Log:
