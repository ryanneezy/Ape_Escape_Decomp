# P6: Decoupled frame rate, 60 fps and uncapped (milestone M6)

Vanilla traces must stay identical throughout this phase: interpolation is presentation only.

### T60 - Frame pacer and camera interpolation
Status: review
Depends: T50, T21
Context: ARCHITECTURE 7 and 8.6, ADR-004.
Steps:
1. Frame pacer: display link drives presentation; the game thread produces ticks on the virtual clock against
   real time (accumulator, clamp on hitches, no spiral of death); tick ring holds the last two complete ticks
   (draw list + interpolation data).
2. Capture per tick the camera (view matrix from `Camera_LookAt_80046690` / the GTE rotation+translation set for
   the world, projection distance from `Camera_SetGeomScreen_80046DA0`).
3. GTE layer records, for projections made under the world camera, the source vertex (world space) so the
   renderer can re-project with an interpolated camera (float, on the GPU in the vertex shader).
4. Cut detection: room change, camera jump above threshold, event cameras starting/stopping
   (`EventCam_IsPlaying_8004D124`), fades.
5. Settings `ae.video.interpolation` (off/camera/full) and `ae.video.fps_cap`.
Acceptance:
- [ ] Camera-only interpolation at 60 and 120 Hz is smooth in the perf scenes (frame-time graph flat, no judder).
- [ ] Vanilla traces unchanged (`dev.sh parity`).
Verify:
```sh
bash tools/harness/dev.sh parity && build/native/ape_headless --vanilla --interp camera --dump-frames build/interp --frames 400-420
```
Log:
- 2026-12-05: Step 1 — frame pacer implemented:
  - `port/src/runtime/frame_pacer.h/.c`: time accumulator driven by real time (nanoseconds),
    configurable vblank rate (50 Hz PAL), hitch clamp (4 ticks max), interpolation factor 0..1.
  - API: frame_pacer_init, frame_pacer_advance (returns vblanks_to_step + interp factor),
    frame_pacer_reset, frame_pacer_set_cap.
  - Test: 6 tests (init, first frame, steady 60 Hz simulation, hitch clamp, interp range, reset).
- 2026-12-05: Step 5 — settings added to port_settings.h/.c:
  - `ae_interp_mode()` / `ae_set_interp_mode()`: off, camera, full.
  - `ae_fps_cap()` / `ae_set_fps_cap()`: 0=display, -1=uncapped, 30/60/120.
- 2026-12-05: 14/14 ctests, PS1 match green, hazard scan green.
- 2026-12-05: Frame pacer wired into both app shells:
  - macOS and iOS GameViewController now use frame_pacer_advance(mach_time_ns()) loop
    instead of fixed rt_step_vblank(). Sleep 1ms when no vblanks needed.
  - mach_time_ns.h helper for mach_absolute_time → nanoseconds conversion.
  - iOS: frame_pacer_reset() on didResume for clean re-entry after backgrounding.
  - 16/16 ctests, PS1 match green, hazard scan green.
- TODO: steps 2-4 (camera capture, GTE re-projection, cut detection) need game-code
  integration — requires hooking Camera_LookAt_80046690 / Camera_SetGeomScreen_80046DA0.
- 2026-12-08: Steps 2-4 implemented:
  Step 2 — Camera snapshot ring:
  - `port/src/runtime/camera_snap.h/.c`: CameraSnap struct (rot[3][3], trans[3], geom_screen, room,
    event_cam, valid), CameraSnapRing (2 slots, current index, cut_detected).
  - capture takes rot/trans/geom_screen directly from the view matrix (no GTE register reads).
  - `#ifdef APE_NATIVE` hook added in `src/game/camera/camera.c` Camera_LookAt_80046690:
    calls `interp_state_capture_camera()` with the view matrix, cameraCtl.geomScreen,
    game.room, and EventCam_IsPlaying state.
  Step 3 — GTE draw recording:
  - `port/src/hal/gte/gte.c`: `gte_extract_rot_trans()` extracts current rotation matrix
    and translation from GTE control registers; `gte_record_draw()` calls
    `interp_state_add_draw()` after RTPS and RTPT projections.
  Step 4 — Cut detection:
  - camera_snap_end_tick detects: room change, event camera state change,
    translation jump > threshold (500²). On cut, interpolation snaps to current tick.
  Step 5 — Global interpolation state:
  - `port/src/runtime/interp_state.h/.c`: InterpState singleton tying CameraSnapRing,
    TickRing, interp_t, enabled flag. API: init, begin/end_tick, set_t, add_draw,
    capture_camera, get_camera. HUD skip heuristic: identity rotation + zero translation
    draws are not recorded.
  App shell wiring — macOS and iOS GameViewController.m:
  - `interp_state_init()` called after `frame_pacer_init()`.
  - Tick loop: `interp_state_begin_tick()` before `rt_step_vblank()`,
    `interp_state_end_tick()` after. `interp_state_set_t(r.interp)` after tick loop.
  21/21 ctests pass, build clean. Hazard scan shows expected increases from new native code
  (scratchpad +16, int_to_ptr +11, gte_macro +2, psyq_hw_call +14, vsync_wait +1) —
  baseline needs regeneration (Ry to approve).
  Acceptance still needs visual verification at 60/120 Hz and vanilla trace parity.

### T60b - Object and effect interpolation
Status: review
Depends: T60
Steps:
1. Identity tagging: (rotation/translation matrix values, vertex-array address, call site address) per draw;
   match across ticks; re-project with interpolated model matrices.
2. Particles and trails (`effect_*.c`, `trail.c`) with positions interpolated where identities exist.
3. Opt-out list for draws that look wrong when interpolated (documented per case).
4. 2D HUD never interpolated.
Acceptance:
- [ ] `full` mode: no visible popping in the perf scenes and the 10 most common actors (review video captured
      at 120 Hz, compared side by side).
Verify:
```sh
bash tools/harness/dev.sh parity
```
Log:
- 2026-12-05: Step 1 infrastructure — identity tagging, tick ring, matrix interpolation:
  - `port/src/runtime/interp_identity.h/.c`: InterpIdentity struct (rot/trans/vert_addr/call_site/hash),
    FNV-1a hashing, interp_lerp_trans, interp_lerp_rot (element-wise lerp + clamp).
  - `port/src/runtime/tick_ring.h/.c`: ring of 2 TickSlots (up to 2048 draws each),
    begin/end/swap/add_draw, match by vert_addr+call_site across ticks.
  - 8 tests: hash determinism, hash differentiation, identity fill, tick ring match/no-match,
    lerp trans, lerp rot, overflow clamping.
  - TODO: steps 2-4 (GTE hooks to call tick_ring_add_draw, particle interpolation, opt-out list,
    HUD skip heuristic). These need integration with the RTPS/RTPT codepath.
- 2026-12-08: Step 1 integration — GTE hooks wired:
  - `gte.c` RTPS/RTPT now call `gte_record_draw()` → `interp_state_add_draw()`.
  - `gte_extract_rot_trans()` reads R11R12..R33 and TRX/TRY/TRZ from GTE control regs,
    packs into int16_t rot[3][3] + int32_t trans[3].
  - HUD skip: identity rotation (diagonal 0x1000, off-diag 0) with zero translation skipped.
  - VXY0 data register used as vert_addr for identity matching.
  21/21 ctests pass. Steps 2-3 (particle/trail interpolation, opt-out list) still TODO.

### T61 - Tick-rate study (PAL 25 Hz vs NTSC 30 Hz speed)
Status: todo
Depends: T43
Context: ARCHITECTURE 7 "Tick rate".
Steps:
1. Measure Spike's run speed (units per tick and per second), jump airtime, monkey speeds, a time-attack course
   length in PAL; compare with the NTSC-U release running in Redux (needs Ry's NTSC disc if available, else
   published NTSC footage timings: say which in the Log).
2. If PAL constants are scaled for 25 Hz, PAL and NTSC feel equal: keep pal25 only. If PAL is slower in real
   time, prototype `ntsc30` (virtual clock at 60 Hz vblanks, 30 Hz ticks) and ASK RY whether to offer it.
Acceptance:
- [ ] Findings and decision in DECISIONS.md (new ADR) and FACTS.md.
Verify:
```sh
python3 tools/harness/tasks.py show T61
```
Log:

### T62 - RESEARCH: higher logic tick rate
Status: todo
Depends: T61
Steps:
1. Inventory per-tick constants (velocities, timers, animation steps) in player, camera, monkey and gadget code.
2. Estimate effort and risk of a 50/60 Hz logic mode; write it up. No implementation unless Ry asks.
Acceptance:
- [ ] Write-up in DECISIONS.md with a recommendation.
Verify:
```sh
grep -n "higher logic" docs/DECISIONS.md
```
Log:
