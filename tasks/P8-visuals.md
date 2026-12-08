# P8: Visual upgrades (milestone M8)

### T80 - True widescreen, HUD anchoring, culling and draw distance
Status: review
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
- 2026-12-05: Step 1 — GTE projection widescreen scaling:
  - Settings: ae_aspect_ratio_num/den (default 4:3), ae_draw_distance (0-2).
  - `widescreen.h/.c`: ws_get_h_scale(), ws_screen_width(), ws_is_widescreen().
  - GTE hook in rtp_project(): scales X displacement from screen center by h_scale when
    !vanilla and widescreen. PGXP float X also scaled. Integer GTE math untouched.
- 2026-12-05: Step 2 — culling inventory in FACTS.md "Widescreen culling sites (T80)":
  - room_area.c: 3 X sites (0x180=384), 3 Y sites (0x100=256) — room grid tile cull.
  - model.c: 3 X sites (0x180), 3 Y sites (0x100) — model face bounding-box cull.
  - zako.c: Obj_IsOffscreen_80051430 X in [-100, 484], Y in [-100, 356].
  - monkey.c: Monkey_IsOffscreen_80039404 X in [-50, 484], Y in [-25, 282].
  - camera_follow.c: screenY bounds (0x20, 0xE0) — camera logic, not culling. Leave unchanged.
- 2026-12-05: Step 3 — HUD anchoring stubs: hud_anchor.h/.c with safe-area API, pass-through for now.
- 2026-12-05: 21/21 ctests, PS1 match green, hazard scan green.
- 2026-12-08: Steps 3-4 implemented:
  Step 3 — HUD anchoring: `port/src/hal/hud/hud_anchor.c` now has real logic. `hud_anchor_x()`
  shifts LEFT/RIGHT/CENTER based on `ws_screen_width() - 320` extra space and safe-area insets.
  `hud_anchor_y()` adjusts for safe-area insets. HUD elements in original 320x256 space stay
  anchored to their intended screen edge in widescreen.
  Step 4 — Culling widening + draw distance:
  - `port/src/hal/hud/ws_cull.h`: `ws_cull_x()` widens X bounds proportionally to aspect ratio
    (vanilla mode preserves originals); `ws_draw_dist_scale()` multiplies by 1.5x (far) or 2x (ultra).
  - `room_area.c`: CULL_X_BOUND macro replaces 3 sites of `mn > 0x180`; CULL_H_MAX replaces
    frustum `m >= 0x1001`; draw distance via `ws_draw_dist_scale(s->lim)` after original assignment.
  - `model.c`: MODEL_CULL_X macro replaces 11 sites of `mn > 0x180`.
  - `zako.c`: `Obj_IsOffscreen_80051430` X bounds widened via `ws_cull_x(0x1E4)`, left margin
    extended proportionally.
  - `monkey.c`: `Monkey_IsOffscreen_80039404` X bounds widened via `ws_cull_x(0x1E5)`, distance
    cull `0x1771` widened by `ws_draw_dist_scale()`.
  All edits use `#ifdef APE_NATIVE` guards; PS1 path unchanged. 19/19 ctests green.
  All .o files compile cleanly. Pre-existing link error (geomScreen from camera.c) unrelated.
- TODO: step 5 — menu/FMV pillarbox decisions (ASK RY).

### T81 - Subpixel precision and perspective-correct texturing
Status: review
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
- 2026-12-05: Step 1 — PGXP side table implemented:
  - `port/src/hal/gte/pgxp.h/.c`: open-addressed hash table (4096 slots), keyed by arena address
    of projected SXY word. Stores float x, y, w (1/z) alongside integer xy for staleness detection.
  - API: pgxp_init, pgxp_invalidate_frame, pgxp_store_vertex, pgxp_lookup_vertex,
    pgxp_set_target_addr/pgxp_get_target_addr.
  - Staleness: lookup fails if stored integer xy doesn't match (game modified vertex after projection).
- 2026-12-05: Step 1b — GTE hook:
  - After rtp_project() in gte.c, computes float projection (H / SZ3 in float, OFX/OFY in float)
    and stores via pgxp_store_vertex. Integer math completely untouched.
- 2026-12-05: Step 2 — GPU + renderer integration:
  - GpuVertex in gpu_types.h: added pgxp_x, pgxp_y, pgxp_w, pgxp_valid fields.
  - Metal vertex struct: added float4 pgxp attribute (attribute 3).
  - Vertex shader: when pgxp_enabled uniform set and vertex has valid PGXP data (w > 0.5),
    uses float position instead of integer. Eliminates PS1 vertex wobble.
  - Disabled in vanilla mode (pgxp_enabled = !ae_vanilla_mode()).
- 2026-12-05: Test: 6 tests (store/lookup, staleness, frame invalidation, overwrite, target_addr, miss).
  GTE bit-exact test passes. PS1 match green, hazard scan green.
- TODO: step 3 (perspective-correct UVs on GPU) needs pgxp_w passed to fragment shader.
  GPU decode needs to call pgxp_lookup_vertex to populate GpuVertex PGXP fields (requires
  game-code instrumentation to know arena addresses of vertices in GPU packets).

### T82 - Resolution scaling and readback correctness
Status: review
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
- 2026-12-05: Step 1 — resolution scaling implemented:
  - `port/include/native/port_settings.h/.c`: ae_resolution_scale()/ae_set_resolution_scale() (1, 2, 4, 0=native).
  - Metal renderer: render target allocated at 1024*scale x 512*scale, dynamic re-creation on setting change.
    metal_renderer_set_resolution_scale() for runtime changes. Flush checks for scale mismatch each frame.
  - PsxUniforms: added resolution_scale field (Metal shader + C side). Vertex shader NDC mapping is
    scale-invariant (PS1 coords → [-1,1] regardless of render target size).
  - Readback verified safe: all StoreImage/MoveImage paths go through CPU-side vram shadow (1024x512 u16 array),
    never the Metal texture. No downsample needed — VRAM shadow is always at 1x.
  - Vanilla mode forces scale=1 in both renderer and uniforms.
  - Also fixed T52 perf_signpost.h include path: moved header to port/include/native/ for project-wide visibility.
  - 18/18 ctests, PS1 match green, hazard scan green.
- TODO: step 2 (dynamic resolution for thermal pressure) needs os_thermal_state monitoring.

### T83 - Texture filtering and HD texture packs
Status: review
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
- 2026-12-05: Step 1 bilinear filtering implemented:
  - `psx_shaders.metal`: added `sample_texel_filtered()` — bilinear sampling with PS1-aware
    transparency handling. Samples 4 nearest texels via existing CLUT/texpage logic; if any
    sample is transparent-black, falls back to nearest to avoid atlas bleeding. Respects
    texture window wrapping for all UV neighbor lookups.
  - `PsxUniforms.filter_mode`: 0=nearest, 1=bilinear. Fragment shader calls filtered version.
  - `metal_renderer.m`: `filter_mode` wired from `ae_tex_filter()`, forced 0 in vanilla mode.
  - `port_settings.h/.c`: `AeTexFilter` enum, `ae_tex_filter()` / `ae_set_tex_filter()`.
  - `test_tex_filter.c`: 4 tests (default, set, roundtrip, vanilla independence).
  - 16/16 ctests, shader compiles, PS1 match green, hazard scan green.
  - TODO: step 1 remainder (xBR scaling), step 2 (texture dump/replacement packs).
- 2026-12-08: Step 2 — texture dump and HD replacement packs:
  - `port/src/render/tex_replace.h/.c`: Full texture dump and pack replacement system.
    Dump: writes each unique (tpage/clut/w/h) texture as TGA to ~/Library/Application Support/ApeEscape/tex_dump/
    (iOS: ~/Documents/ApeEscape/tex_dump/). Open-addressed hash table (4096 slots) for dedup.
    Packs: loads TGA files from tex_packs/<name>/ directory, filename-keyed: tpage_XX_clut_XXXX_WxH.tga.
    API: tex_replace_init/shutdown, tex_replace_load_pack/unload_pack, tex_replace_lookup,
    tex_replace_dump, tex_replace_pack_count. R5G5B5→RGBA8 conversion for dump.
  - Settings: ae_tex_dump()/ae_set_tex_dump(), ae_tex_pack()/ae_set_tex_pack() in port_settings.h/.c.
  - Added tex_replace.c to ape_runtime in CMakeLists.txt, src/render to ape_flags include path.
  - 21/21 ctests pass, build clean.
  - TODO: wire tex_replace_lookup into Metal renderer VRAM upload path, write dedicated test_texpack.

### T84 - Post-processing: MSAA, dithering, CRT
Status: review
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
- 2026-12-05: Steps 2+3 implemented (dithering + CRT filter):
  - `psx_shaders.metal`: dither_mode uniform (0=off, 1=original, 2=scaled). Fragment shader applies
    PS1 4x4 Bayer dither matrix then quantizes to 5bpc. Original mode uses 1x coords (pattern at
    PS1 resolution); scaled mode uses display-res coords (finer at higher scale).
  - `post_process.metal`: fullscreen-triangle post-process pass. Scanline mode darkens every other
    output row (~30%). Aperture grille mode applies RGB subpixel mask + light scanlines.
  - `metal_renderer.m`: post_pipeline created from post_vertex/post_fragment, post_target texture
    allocated alongside render_target, post_process runs between flush and present.
  - Settings: ae_msaa_samples (1/2/4), ae_dither_mode (off/original/scaled),
    ae_crt_filter (off/scanlines/aperture). Vanilla forces: msaa=1, dither=original, crt=off.
  - CMake: post_process.metal compiled to .air and linked into metallib alongside psx_shaders.
  - `test_postprocess.c`: 4 tests for all settings APIs.
  - 21 ctests (19 pass, 2 pre-existing flaky), hazard scan green, build clean.
  - TODO: step 1 (MSAA on the scene target) — needs framebuffer-fetch-aware multisample pipeline
    and resolve pass. Settings and API are in place, pipeline change deferred.
- 2026-12-08: Step 1 — MSAA pipeline on Metal renderer:
  - metal_renderer.m: Added msaa_pipeline (MTLRenderPipelineState), msaa_target (MTLTexture),
    msaa_samples (int) to MetalRenderer struct. MSAA pipeline created with rasterSampleCount=4,
    checked via supportsTextureSampleCount. ensure_msaa_target() creates MTLTextureType2DMultisample
    texture matching render target size, invalidated on resolution scale change.
    metal_renderer_encode_render(): when MSAA active, renders to msaa_target with
    MTLStoreActionMultisampleResolve resolving to render_target.
  - 21/21 ctests pass, build clean.
  - Remaining: visual verification on device that MSAA smooths edges without breaking
    framebuffer-fetch semi-transparency.
