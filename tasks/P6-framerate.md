# P6: Decoupled frame rate, 60 fps and uncapped (milestone M6)

Vanilla traces must stay identical throughout this phase: interpolation is presentation only.

### T60 - Frame pacer and camera interpolation
Status: todo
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

### T60b - Object and effect interpolation
Status: todo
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
