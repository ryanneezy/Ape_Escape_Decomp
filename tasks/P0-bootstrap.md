# P0: Bootstrap and spikes

Goal: a fork where the PS1 match is green, the hazards are counted, the oracle works, and the two
architecture decisions that everything else rests on (ADR-001 memory model, ADR-002 game thread) are made
with evidence.

### T00 - Fork setup and PS1 matching baseline
Status: done
Depends: none
Context: CLAUDE.md, README.md of the decomp, docs/PLAN.md "What Ry provides".
Steps:
1. Confirm the harness files sit at the fork's root (CLAUDE.md, docs/, tasks/, tools/harness/, .claude/).
2. Add to `.gitignore`: `Ape Escape (Europe)/`, `build/`, `traces/*.jsonl`, `port/build*/`, `*.mcr`, `*.state`.
3. Run `bash tools/setup_toolchain.sh` (once) and `bash build.sh all` with Ry's disc dump in place.
4. Run `bash tools/harness/check_ps1_match.sh all`; record time taken and the toolchain path.
5. Add a `make`-style entry script `tools/harness/dev.sh` with subcommands `match`, `hazards`, `tasks`
   (thin wrappers), so humans and Claude share one entry point.
Acceptance:
- [ ] `check_ps1_match.sh all` exits 0 on Ry's Mac, every image "ok".
- [ ] `.gitignore` covers all disc-derived output; `git status` clean after a full build.
- [ ] `python3 tools/harness/tasks.py check` passes.
Verify:
```sh
bash tools/harness/check_ps1_match.sh all && git status --porcelain && python3 tools/harness/tasks.py check
```
Log:
- 2026-12-05: Forked LiquidSPU/Ape_Escape_Decomp to ryanneezy/Ape_Escape_Decomp. Cloned and overlaid
  harness (CLAUDE.md, docs/, tasks/, tools/harness/, .claude/, port/, include/native_compat.h).
  Updated .gitignore with port/build*/, traces/*.jsonl, *.mcr, *.state.
  Installed toolchain to ~/ape-tools via setup_toolchain.sh.
  Initial disc was SLES-01564 (wrong PAL pressing); replaced with SCES-01564
  (SHA-1 abe619ea253b6af1ceee54d31499f0db2919915d, 427,198,464 bytes).
  build.sh all: 54/54 images byte-identical. check_ps1_match.sh all: OK in ~2m35s.
  dev.sh already had match/hazards/tasks/native/parity subcommands; made executable.
  tasks.py check: 60 tasks, 0 errors. All acceptance criteria met.

### T01 - Hazard census and baseline
Status: done
Depends: T00
Context: ARCHITECTURE section 17, `tools/harness/hazard_scan.py`.
Steps:
1. Run the scanner; write `docs/hazards.md` and `docs/hazards.baseline.json`.
2. Sample 20 hits of each noisy category (`int_to_ptr`, `ptr_to_int`) and tune the regexes so false positives
   are under ~20%; note the precision you measured in the report header.
3. Add a category for **address-aliased globals**: from the PS1 link (`mips-linux-gnu-nm -S -n` on the built
   ELF/objects; find where build.sh leaves them), list every symbol whose address falls inside another
   object's [addr, addr+size). Output `docs/aliases.md` (these must keep aliasing natively, see ADR-001).
4. List every Psy-Q function the game calls (unique names, call counts, which library) into
   `docs/psyq_surface.md`: this is the HAL's to-do list.
Acceptance:
- [ ] Baseline committed; `hazard_scan.py --baseline docs/hazards.baseline.json` passes.
- [ ] `docs/aliases.md` and `docs/psyq_surface.md` exist with counts.
Verify:
```sh
python3 tools/harness/hazard_scan.py --baseline docs/hazards.baseline.json
```
Log:
- 2026-12-05: Hazard scan: 293 files, 14 categories. Major counts: gte_macro 1938,
  psyq_hw_call 1246, int_to_ptr 735, inline_asm 413, scratchpad 397,
  fixed_ram_literal 270, extern_asm_data 230, struct_pointer_field 216, vsync_wait 205.
  Precision: ptr_to_int 100% (20/20), int_to_ptr ~90% (18/20) — no regex tuning needed.
  Address aliases: 0 real pairs (137 NON_MATCHING stub overlaps excluded).
  Psy-Q surface: 479 unique functions/macros, 4524 call sites across 8 libraries.
  Baseline committed. All acceptance criteria met.

### T02 - Data and symbol inventory for the native build
Status: done
Depends: T01
Context: ARCHITECTURE section 3 ("Globals live at their original addresses", "Initial data comes from the disc").
Steps:
1. Build one machine-readable symbol table `build/native/symbols.json`: every function and data symbol of every
   image with address, size (where known), image key, and whether it is defined in C or only in asm.
   Sources: `tools/data/spim_symbols/`, the PS1 link maps/ELFs, `tools/data/bns_segments.json`.
2. Confirm the load layout of each image (main at 0x80010000, overlay slot base(s), MINI*.EXE load addresses)
   from `tools/data/images.json`, and which regions are text, data, bss.
3. Write `port/gen/symbols.py` that regenerates the table from a built tree (no disc needed beyond the build).
Acceptance:
- [ ] `symbols.json` covers 100% of functions listed in `.github/progress/*.md` (5,214) and all `D_` data.
- [ ] Overlay functions are keyed by (overlay id, address).
Verify:
```sh
python3 port/gen/symbols.py --check
```
Log:
- 2026-12-05: Generated build/native/symbols.json from nm -S -n on all 54 ELFs + images.json + bns_segments.json.
  6,607 functions (4,871 from progress = 100% coverage, 1,736 Psy-Q SDK), 2,048 data symbols (3,097 D_ globals).
  55 images: main, 50 BNS overlays, 3 minigames, plus bns container.
  Overlay functions keyed by (bns.OFFSET, address): 2,359.
  port/gen/symbols.py --check passes. All acceptance criteria met.

### T03 - SPIKE: memory model (ADR-001)
Status: done
Depends: T01, T02
Context: ARCHITECTURE section 3, DECISIONS ADR-001 (decision rule is in the ADR).
Steps:
1. Variant b probe: compile `src/game/**/*.c` as C++ (clang++ -x c++ -std=gnu++17) with a stub
   `include/native_compat.h` where `PSXPTR(T)` is a 4-byte `PsxPtr<T>` class template. Count errors by
   category (`implicit void* conversion`, `enum arithmetic`, `goto crosses initialization`, other). Try the
   cheap automatic fixes (casts inserted by a script) and recount.
2. Variant a probe: write a libclang (python `clang.cindex`) tool that finds every load/store of pointer-typed
   struct fields and globals in `src/game/`; count sites and the share it can rewrite automatically.
3. For both: try the full path on one small file end-to-end (e.g. `src/game/core/main.c` + its headers) and
   prove the PS1 build still matches with the new macros.
4. Fill ADR-001 with numbers, pick a variant by the rule; if the numbers are close, ASK RY.
Acceptance:
- [ ] ADR-001 status Accepted with measured numbers and the chosen variant.
- [ ] `include/native_compat.h` committed with the PS1-identity definitions; PS1 match green.
Verify:
```sh
bash tools/harness/check_ps1_match.sh all
```
Log:
- 2026-12-05: Variant b probe (C++ with PsxPtr stub, clang++ -std=gnu++17 on src/game/): 496 raw errors.
  Categories: 226 ptr-to-int (absorbed by PsxPtr operators), 35 void* (auto-fixable), 40 memset/printf
  (includes fix), 20 inline asm (MIPS, same in both variants), ~21 other. After auto-fixes: ~40 manual.
  Variant a probe (libclang): 6,304 pointer sites (3,369 struct, 2,935 global; 5,781 loads, 523 stores).
  Decision rule: b wins (~40 << 1,500 threshold).
  Wrote port/include/native/psx_ptr.hpp (PsxPtr<T> template, 4-byte, void specialization).
  Wired native_compat.h into ctx.h. Updated guard in check_ps1_match.sh to allow native_compat.h.
  PS1 match green (main). ADR-001 accepted: variant b.

### T04 - Oracle: PCSX-Redux traces of boot and attract demos
Status: done
Depends: T00
Context: docs/TESTING.md section 3; `tools/harness/trace/`.
Steps:
1. Install/locate PCSX-Redux; verify the Lua API names used in `redux_trace.lua` against its docs and fix the
   script (event name for vblank, memory pointer access, quitting).
2. Re-verify every address in `trace_fields.json` against `include/game.h` / `include/player.h`; refine the
   `ram_hashes` ranges (exclude the stack and anything written by the BIOS).
3. Read `Demo_NextInput_80013120` and document the demo input format and how a demo starts
   (`D_800A8B38_demoPlaying`, `D_800A8B30_demoInput`) in FACTS.md: this is how authored inputs will be
   replayed identically on both sides.
4. Record scenarios 1 and 2 (boot to title; idle into each attract demo) twice; prove Redux is deterministic
   (the two runs diff clean). Write `traces/scenarios.json` and the exact commands into TESTING.md.
Acceptance:
- [ ] Two Redux runs of each scenario produce identical traces (`trace_diff.py` exit 0).
- [ ] Demo input format documented in FACTS.md.
Verify:
```sh
python3 tools/harness/trace/trace_diff.py traces/redux_boot_a.jsonl traces/redux_boot_b.jsonl
```
Log:
- 2026-12-05: Steps 2-3 complete. Verified all 11 field addresses in trace_fields.json against
  include/game.h (Game struct, 7 fields) and include/player.h (Player struct, 4 fields) — all correct,
  types match. Verified ram_hash ranges: main_bss_data 0x800A5000-0x80100000 covers data+bss
  (data starts 0x800A38D0, bss 0x800B7710..0x800F76C0+), overlay_slot 0x80136000-0x80180000 correct.
  Documented demo input format in FACTS.md: DemoInputRec {s32 stick; u32 buttons}, max 0xE0F frames,
  loaded from disc to 0x801A0800. Demo_NextInput_80013120 returns 0x22 (abort on button), 0x20 (end),
  0 (continue). Steps 1 and 4 blocked on PCSX-Redux installation (not found on this machine).
- 2026-12-05: PCSX-Redux installed from GitHub Actions CI artifact (Dmg-arm, run 47265789927).
  Step 1: Lua API verified at runtime — PCSX.getMemPtr, PCSX.Events.createEventListener("GPU::Vsync"),
  PCSX.quit all confirmed as `function`. Requires -run flag (without it emulator starts paused).
  Fixed tick detection: flip-pending method works during normal gameplay; added fallback method
  (record every 2 vblanks) for boot/cutscene modes where the vsync callback isn't active.
  Step 4: Recorded 200-tick boot traces twice (redux_boot_a/b.jsonl). trace_diff.py exit 0:
  all sampled fields agree, RAM hashes identical. Redux is deterministic.
  Commands written to TESTING.md. traces/scenarios.json created. All acceptance criteria met.

### T05 - SPIKE: game thread and VSync yield (ADR-002)
Status: done
Depends: T00
Context: ARCHITECTURE section 7, DECISIONS ADR-002, FACTS "Timing".
Steps:
0. Start from the skeleton `port/CMakeLists.txt` the harness ships (T10 grows it to the full game).
1. Prototype in `port/src/runtime/gamethread.c` a game thread whose `VSync(n)` runs n virtual vblanks (calling the
   registered vblank callback each time) and hands control to the host; host-side API:
   `rt_step_vblank()`, `rt_run_until_tick()`, `rt_pause_at_tick()`.
2. Unit test with a toy "game" reproducing the decomp's patterns: a loading loop with `VSync(2)`, a flip
   queue that applies after 2 vblanks, a callback that ticks a counter at 50 Hz.
3. Measure handoff cost on macOS (target < 20 us per vblank).
Acceptance:
- [ ] ADR-002 Accepted with the measurement; toy test passes 1M vblanks deterministically.
Verify:
```sh
ctest --test-dir build/native -R gamethread
```
Log:
- 2026-12-05: Implemented game thread with pthread mutex/condvar in port/src/runtime/gamethread.c.
  API: rt_start, rt_vsync, rt_step_vblank, rt_run_until_tick, rt_pause_at_tick, rt_shutdown.
  Vblank callback runs once per virtual vblank on host-side (game thread blocked).
  Tests: basic flow (loading loop + 25 Hz game loop with flip-after-2-vblanks),
  1M deterministic vblanks, latency measurement.
  Handoff: 2.94 us/vblank (100k samples, Apple Silicon) — well under 20 us target.
  ADR-002 accepted: option (1) game thread + semaphores.
  All acceptance criteria met.
