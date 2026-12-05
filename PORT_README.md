# Ape Escape iOS port: Claude Code harness

A harness for building a native iOS (and macOS) port of Ape Escape on top of the matching decompilation at
https://github.com/LiquidSPU/Ape_Escape_Decomp (PAL, SCES-01564), with Claude Code doing the work in small,
verified steps.

## What is in here

| path | purpose |
|---|---|
| `CLAUDE.md` | rules Claude Code follows in this repo (read automatically) |
| `docs/PLAN.md` | phases P0-P13, milestones M1-M13, critical path, risks, decisions reserved for you |
| `docs/ARCHITECTURE.md` | the technical design: PSX arena memory model, HAL, Metal renderer, timing, interpolation, input, audio, save states |
| `docs/FEATURES.md` | the product spec you approved: Modern/Classic controls, touch UI, DualSense deluxe, overlay menu, cheats, visuals, QoL, hidden content, settings |
| `docs/DECISIONS.md` | architecture decision records (some proposed, settled by spike tasks) |
| `docs/FACTS.md` | verified facts about the decomp with file references (main loop, 25 Hz tick, pad, camera...) |
| `docs/TESTING.md` | the oracles: PS1 byte-match, unit tests, trace diff vs PCSX-Redux, render diff, device checks |
| `tasks/P0..P13*.md` | 60 task cards with steps, acceptance checklists and verify commands |
| `.claude/commands/` | `/next-task`, `/verify`, `/review`, `/parity`, `/status` |
| `.claude/agents/` | `reviewer`, `match-guardian`, `re-researcher` subagents |
| `.claude/settings.json` | command permissions (no `git push`), post-edit hook that guards the PS1 match |
| `tools/harness/` | `hazard_scan.py`, `tasks.py`, `check_ps1_match.sh`, `dev.sh`, `trace/` (Redux tracer, trace diff), hook |
| `include/native_compat.h` | the macros that let one source tree build both the PS1 and native targets |
| `port/` | native skeleton: CMake, `psx_mem.h` arena mapping, `arena.c`, a passing unit test |

## Setup

1. Fork https://github.com/LiquidSPU/Ape_Escape_Decomp and clone your fork on your Mac.
2. Copy this harness into the root of the clone (it adds files and does not overwrite any upstream file).
3. Put your PAL dump in `Ape Escape (Europe)/` (`.bin`, `.cue`, `.sbi`) as the decomp README describes.
4. Install: Xcode, `brew install cmake ninja python@3.12`, PCSX-Redux in `/Applications`.
5. `chmod +x tools/harness/*.sh tools/harness/*.py tools/harness/trace/*.py`
6. Start Claude Code in the repo and run `/next-task` (it begins with T00: toolchain + PS1 match baseline).

Day to day: `/next-task` to start a card, `/verify` when it thinks it is done, `/review` for an independent check,
`/status` for a progress summary. Milestones M1 (headless parity), M4 (playable on Mac) and M5 (on iPhone) are the
natural points for you to check in and play.

## Ground rules baked in
- The PS1 build must stay byte-identical: that is the correctness backbone.
- Vanilla mode stays tick-for-tick identical to PCSX-Redux; every improvement is a setting on top.
- No game data in git or in the app; the app imports your own disc dump.
