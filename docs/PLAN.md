# Plan: Ape Escape native iOS port

## Strategy in one paragraph
Get the unmodified game running natively on macOS in a headless, testable form first, proven identical to the
original by trace diffs against PCSX-Redux. Then add a real renderer, audio and input, then move to iOS. Only
after the vanilla game is correct on device do the improvements land (frame pacing, modern camera and
controls, visuals, overlay menu, QoL, DualSense), each one a setting on top of a vanilla mode that stays
diffable. Correctness before features, macOS before iOS, oracle before code.

## What Ry provides
- A Mac (Apple silicon) with Xcode 16+, Homebrew, Python 3.12, CMake, Ninja.
- The PAL disc dump (`Ape Escape (Europe).bin/.cue/.sbi`, SHA-1 in README) in `Ape Escape (Europe)/`.
- PCSX-Redux installed (`/Applications/PCSX-Redux.app`) for the oracles.
- An iPhone (and iPad if available) with developer mode, a DualSense, an Apple developer account (free works
  with 7-day signing; paid is easier).
- Decisions when a task card says "ASK RY" (rare: they are listed at the end).

## Phases and milestones

| phase | file | milestone (exit criteria) |
|---|---|---|
| P0 Bootstrap and spikes | `tasks/P0-bootstrap.md` | PS1 match green on the fork; hazard baseline; ADR-001 and ADR-002 decided with evidence; Redux trace of boot + attract demos recorded |
| P1 Headless native core | `tasks/P1-core.md` | **M1:** `ape_headless --vanilla` boots the player's disc to the title and through every attract demo with traces identical to Redux |
| P2 Rendering | `tasks/P2-render.md` | **M2:** macOS window shows the game at 1x, render diffs within tolerance, FMVs play |
| P3 Audio | `tasks/P3-audio.md` | **M3:** music (XA + sequenced), SFX, reverb on macOS, in sync under fast-forward |
| P4 Input and saves | `tasks/P4-input-saves.md` | **M4:** the game is playable on macOS with a DualSense and keyboard; memory-card saves persist; full vanilla playthrough on Mac |
| P5 iOS bring-up | `tasks/P5-ios.md` | **M5:** vanilla game on iPhone with controller and a basic touch HUD, 25 Hz ticks presented at display rate without interpolation, stable for 1 h |
| P6 Frame pacing | `tasks/P6-framerate.md` | **M6:** interpolation (camera, then full) at 60/120/uncapped; vanilla traces unchanged |
| P7 Modern camera and controls | `tasks/P7-controls.md` | **M7:** Modern preset complete on DualSense and touch, Classic preset intact, remapping |
| P8 Visuals | `tasks/P8-visuals.md` | **M8:** widescreen + culling, subpixel/perspective-correct, upscaling, filters, HD packs, post FX |
| P9 Overlay menu | `tasks/P9-menu.md` | **M9:** menu with save states, rewind, fast-forward, cheats (incl. GameShark codes), photo mode, settings, perf overlay |
| P10 Gameplay QoL | `tasks/P10-qol.md` | **M10:** monkey tracker, skip and speed, speedrun timer/splits/ghosts, assist options |
| P11 DualSense deluxe | `tasks/P11-dualsense.md` | **M11:** adaptive triggers, haptics, light bar, touchpad, per spec |
| P12 Hidden content | `tasks/P12-extras.md` | **M12:** Banana Dance, debug menu, level select, sound test, cutscene viewer reachable from Extras |
| P13 Polish and release | `tasks/P13-release.md` | **M13:** playthrough checklist passes in vanilla and modern defaults on device; signed build; README for sideloading |

Order notes:
- P2, P3 and P4 can interleave once M1 is reached; P5 needs M2 and M4.
- P6 before P7 because the modern camera's per-display-frame evaluation is built on the interpolation path.
- P9's save states (T91a) should be spiked early (right after M1) because ADR-007 constrains the game thread
  design. The card allows that.
- P10-P12 are independent of each other after P9.

## Critical path
T00 -> T03 (memory model) -> T10 (compile all) -> T11/T12 (arena, dispatch, overlays) -> T14 (GTE) ->
T16 (game thread) -> T17 (trace parity, **M1**) -> T20/T21 (GPU + Metal, **M2**) -> T40/T41 (input) ->
T50 (iOS app) -> T60 (interpolation) -> T70/T71 (modern controls) -> T91 (save states) -> T130.

## Risk register
| risk | likelihood | impact | mitigation |
|---|---|---|---|
| Memory model churn is bigger than measured | medium | high | T03 measures both variants before committing; rewriter tool instead of hand edits |
| Hidden PS1 timing dependencies (CD read timing, DMA, vsync counts) | high | medium | trace oracle finds them; emulated-delay mode in the CD HAL; document in FACTS |
| GPU edge cases (mask bit, framebuffer readback effects, texture windows) | medium | medium | render diff per scene; inventory readbacks in T23 |
| Interpolation artefacts (wrong identities, popping) | high | medium | camera-only mode ships first; cut detection; per-object opt-out list |
| Modern gadget controls feel wrong or break puzzles | medium | high | intents per gadget with playtests; Classic preset and synthesized-gesture fallback stay |
| Save-state re-entry fails in some modes | medium | medium | ADR-007: disable states in those modes, explain in UI |
| iOS thermal throttling at 120 Hz with upscaling | medium | medium | perf scenes, dynamic resolution option, 60 Hz default on battery saver |
| Upstream decomp changes conflict with port edits | medium | low | macros keep diffs small; merge upstream at phase boundaries only |
| Legal | low | high | ADR-009: no game data anywhere, user dump only, no store release |

## Effort shape (rough, for planning only)
P0-P1 are the long pole (weeks of Claude Code sessions with Ry checking in at milestones). P2-P5 are
substantial but well-trodden (PS1 HLE renderers and SPU emulators are known territory). P6-P12 are mostly
independent feature work that parallelises well across sessions/worktrees once M5 exists.

## Decisions reserved for Ry (Claude Code stops and asks)
- ADR-001 variant if the T03 numbers are close (both under threshold or both over).
- Tick rate: whether to offer `ntsc30` if T61 finds PAL speed differs from NTSC.
- Any feature that would change game balance by default (default values of assists, aim assist strength).
- Anything involving signing identities, Apple accounts, or publishing.
