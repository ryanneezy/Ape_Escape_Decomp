# Ape Escape native iOS port: working rules for Claude Code

This repository is a fork of the matching Ape Escape decompilation (PAL, SCES-01564) with a native
port being built on top of it. Two products come out of one source tree:

1. **The PS1 build** (`bash build.sh all`): must stay byte-identical to the retail disc. Always.
2. **The native build** (`port/`, CMake + Xcode): the same game C compiled for macOS (dev/test) and iOS (ship),
   with `APE_NATIVE` defined, running on our own hardware layer (HAL) instead of the PS1.

Read these before your first task, and re-read the relevant one when a task touches its area:

| file | what it is |
|---|---|
| `docs/PLAN.md` | phases, milestones, exit criteria, what "done" means |
| `docs/ARCHITECTURE.md` | memory model, HAL, renderer, timing, input, audio, overlays, save states |
| `docs/FEATURES.md` | the product spec: controls, touch UI, DualSense, the overlay menu, cheats, visuals, QoL |
| `docs/DECISIONS.md` | architecture decision records. Settled ones are binding; open ones are yours to settle in their spike task |
| `docs/FACTS.md` | verified facts about this codebase (main loop, vsync, pad, camera...) with file references |
| `docs/TESTING.md` | the oracles: PS1 match, trace diff vs PCSX-Redux, render diff, unit tests, device checks |
| `tasks/P*.md` | task cards. `python3 tools/harness/tasks.py` shows the board and the next ready task |

## How to work

- **One task card at a time.** Run `python3 tools/harness/tasks.py next`, then `tasks.py set <id> doing`.
  Do what the card says, meet its Acceptance list, run its Verify commands, then `tasks.py set <id> review`
  and use `/review` (a fresh-context reviewer subagent checks the work). Mark `done` only after review passes.
- **If a card is wrong or too big**, split it (T14 -> T14a, T14b) or fix it, and say so in the card's Log.
  Do not quietly do something different from the card.
- **Every card ends with a Log entry** (date, what changed, what was measured, follow-ups). Facts you
  verify about the game go into `docs/FACTS.md` with a file:line or a trace as evidence.
- **Commit per task** (or per coherent step on long tasks) with the task id in the subject: `T14: software GTE RTPS/RTPT`.
  Never push or open PRs unless Ry asks.

## Hard rules

1. **Never break the PS1 match.** Any edit under `src/` or `include/` must keep the PS1 build byte-identical.
   Run `bash tools/harness/check_ps1_match.sh main` while iterating and `... all` before marking a task done.
   If no disc dump is present the script exits 3: say so in the Log; do not claim the match was checked.
2. **Port changes in game code go through macros or `#ifdef APE_NATIVE`**, defined so the PS1 expansion is
   the original text (see `port/include/native/psx_mem.h` and ARCHITECTURE "Editing game code").
   New native-only code lives in `port/`, never in `src/`.
3. **Fixes and features are native-only.** The camera, controls, cheats, interpolation, widescreen and every
   other change to behaviour sit behind `APE_NATIVE` and a runtime setting, so the original behaviour stays
   one toggle away and the trace oracle stays usable ("vanilla mode").
4. **Vanilla mode must stay trace-identical to PCSX-Redux** on the recorded demo traces once T17 lands.
   A feature that changes simulation (assist options, cheats, modern controls) is off in vanilla mode.
5. **No game data in git.** Nothing extracted from the disc (asm/, orig/, textures, audio, generated data
   tables) is ever committed. Generated native data goes to `build/` or the app's sandbox at runtime.
6. **Do not invent addresses, field offsets or Psy-Q semantics.** Read the decomp, the headers, the Psy-Q docs
   or measure in PCSX-Redux. When unsure, write the question into the card's Log and test it.
7. **Hazard counts only go down.** `python3 tools/harness/hazard_scan.py --baseline docs/hazards.baseline.json`
   must pass; regenerate the baseline (`--json docs/hazards.baseline.json`) when a task removes hazards.
8. **Performance is a feature.** iOS target: 120 Hz on ProMotion devices with headroom, no hitches on room
   loads, no frame over 8.3 ms on the reference device in the perf scene list (docs/TESTING.md).

## Conventions

- Game C stays C (C99 + GNU extensions the decomp already uses). Port runtime: C11 for the HAL core,
  Objective-C/Swift only in `port/platform/apple/` for UIKit, Metal setup, GameController and audio.
- Names: HAL functions `hal_<area>_<verb>`, Psy-Q replacements keep Sony's names (`DrawOTag`, `LoadImage`)
  so game code links unchanged. Settings keys `ae.<area>.<name>` (see FEATURES "Settings").
- Every native feature has: a setting, a default, a vanilla-mode value, and a line in FEATURES.md.
- Tests: `ctest --test-dir build/native` for unit tests; trace and render diffs per docs/TESTING.md.
- Keep functions under their decomp names when patching them (`Camera_ReadDpad_8004925C`), so the address
  suffix still maps to the original.

## Useful commands

```sh
python3 tools/harness/tasks.py                    # board
bash tools/harness/check_ps1_match.sh main        # PS1 byte-match guard (fast)
python3 tools/harness/hazard_scan.py --md build/hazards.md
cmake -S port -B build/native -G Ninja && cmake --build build/native   # native (once T10 lands)
python3 tools/harness/trace/trace_diff.py traces/redux_<name>.jsonl traces/native_<name>.jsonl
```
