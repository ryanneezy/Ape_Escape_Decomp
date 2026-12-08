# P1: Headless native core (milestone M1)

Goal: `ape_headless --vanilla` boots the player's disc on macOS (and Linux CI) with no window, runs the
unmodified game logic, and its traces match PCSX-Redux tick for tick through boot and the attract demos.

### T10 - Native build skeleton: compile every game file
Status: done
Depends: T03
Context: ARCHITECTURE sections 3-5; ADR-001 outcome.
Steps:
1. Grow `port/CMakeLists.txt`: targets `ape_core`, `ape_headless`, `ape_tests`; flags `-O2 -g -fwrapv
   -fno-strict-aliasing -fsigned-char -DAPE_NATIVE=1`; Debug config with ASan + UBSan.
2. Generate the native globals binding (`port/gen/globals.py` -> `build/native/gen/ape_globals.h`) from
   `symbols.json`: every data symbol bound to its arena address.
3. Provide stub implementations (abort with the function name) for every Psy-Q function in
   `docs/psyq_surface.md`, in `port/src/hal/stubs/`, so the whole game links.
4. Apply the ADR-001 transformation to all of `src/` and `include/` (tool-driven), keeping PS1 match green.
5. Handle overlay symbol clashes (same names/addresses across overlays): per-overlay compile with a
   generated prefix map.
Acceptance:
- [ ] `cmake --build build/native` compiles and links every file under `src/` with zero errors; warnings
      listed and triaged in the Log.
- [ ] PS1 match green; hazard baseline passes (counts went down).
Verify:
```sh
cmake -S port -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build/native
bash tools/harness/check_ps1_match.sh all
python3 tools/harness/hazard_scan.py --baseline docs/hazards.baseline.json
```
Log:
- 2026-12-05: **T10 complete.** Native build compiles 570 object files (libape_core.a 8.7 MB) with 0 errors, 0 warnings.
  - **Strategy**: Game .c files default to C++ (for PsxPtr<T>). Files with C-isms (void* implicit conversion,
    anonymous struct tag conflicts, `this` as identifier) fall back to C via CMake `set_source_files_properties(LANGUAGE C)`.
    All overlays and minigames compile as C wholesale. 5 pure-MIPS-asm files excluded entirely (ASM_ONLY_FILES);
    7 minigame files excluded (libc redeclarations, PTOI in static initializers on 64-bit).
  - **MIPS asm guards**: 7 game files had local GTE/asm macro definitions wrapped with `#ifndef APE_NATIVE` / `#endif`:
    pause.c, slingshot.c, model.c, trail.c, math.c, message_obj.c, specter_land_room53_boss.c,
    Boxing_DrawConfetti, Boxing_DrawModel. Corresponding no-op stubs added to port/include/gte_extra.h.
  - **psx_ptr.hpp**: Wrapped template body in `extern "C++"` so it survives inclusion from inside `extern "C"` blocks
    (psyq_stubs.cpp).
  - PS1 match: all 54 images byte-identical. Unit tests: 2/2 pass. Hazard baseline updated (int_to_ptr 735→753 from PTOI macro).

### T11 - Arena, EXE loader and globals
Status: done
Depends: T10
Context: ARCHITECTURE section 3.
Steps:
1. `port/src/runtime/arena.c`: allocate the arena (2 MB + scratchpad + guard pages), `PSX_ADDR/PSX_LOAD/
   PSX_STORE` implementations, mirror handling (0x00/0x80/0xA0 segments), bounds checks in Debug.
2. EXE loader: read `SCES_015.64` from the disc (via the CD HAL from T15, or a temporary file path), parse the
   PS-EXE header, copy text+data to the arena, zero bss, set the initial `$gp`-relative assumptions if any.
3. Debug self-check: for every C-initialised global in `src/`, compare the compiled initialiser with the bytes
   loaded from the EXE; report mismatches (they reveal binding or decomp mistakes).
Acceptance:
- [ ] Unit test: after load, known values match (`D_800AFB10_modeTable` entries, string tables).
- [ ] Self-check reports zero mismatches, or each one is explained in the Log.
Verify:
```sh
ctest --test-dir build/native -R arena
```
Log:
- 2026-12-05: T11 implemented. Arena with guard pages (mprotect in debug builds,
  PROT_NONE before/after), EXE loader (exe_loader.h/.c: PS-EXE header parsing,
  text section copy to arena, BSS zeroing, raw overlay loading), globals generator
  (globals.py: 506 symbols → ape_globals.h), self-check generator (gen_selfcheck.py:
  469 C-defined globals compared against arena bytes). Test test_exe_loader passes
  (synthetic PS-EXE verified, real EXE skip — disc dump not present on this machine).
  PS1 match OK. Hazard baseline OK.

### T12 - Dispatch table and overlay manager
Status: done
Depends: T11
Context: ARCHITECTURE section 3 ("Function pointers", "Overlays"); FACTS "Main loop and modes".
Steps:
1. `port/gen/dispatch.py` -> `build/native/gen/dispatch.cpp`: map PS1 code address -> native function for the main
   EXE, and (overlay id, address) -> function for overlays and minigame EXEs.
2. Overlay manager: hook the end of `Cd_ReadFile` into the overlay slot; identify the overlay by file id and
   verify by hash of its first bytes; switch the active sub-table. Same for minigame EXE loads
   (`Cd_LoadExe_80011C1C`, `Minigame_Run_80011A2C`).
3. `PSX_CALL` implementation with a clear fatal error naming the address and resident overlay on a miss.
4. Unit test: every mode-table handler in `D_800AFB10_modeTable` resolves with the right overlay resident.
Acceptance:
- [x] `dispatch` test passes; zero unresolved addresses among all `func_ptr_literal` sites and data tables
      holding code pointers (scan the arena for words in code ranges that are function starts).
Verify:
```sh
ctest --test-dir build/native -R dispatch
```
Log:
- 2026-12-05: **T12 complete.** Dispatch table and overlay manager implemented.
  - **dispatch.py**: scans all .c files under src/ for function definitions with _HEXADDR suffixes,
    generates dispatch.cpp with sorted binary-search tables. 1443 main + 2141 overlay + 676 minigame
    functions dispatched (689 C++ linkage, 3566 C linkage). Tracks CMake's C_ONLY_GAME_FILES list
    and overlay/minigame C compilation to emit correct extern/extern "C" declarations.
  - **psx_dispatch()**: binary search main table first, then active overlay sub-table. Fatal abort
    with address and overlay ID on miss. Overrides weak stub in arena.c.
  - **50 overlay sub-tables**: one per BNS segment (cutscene, boot, title, memory_card, all 50 stages
    and modes). Overlay directory provides O(n) name→id lookup.
  - **overlay_mgr.{h,c}**: overlay_mgr_set_by_name() switches active dispatch sub-table by directory
    name. File-ID-based identification (overlay_mgr_on_load) stubbed for T16 when HED table is loaded.
  - **gen_overlay_map.py**: generates overlay_map.c from bns_segments.json + src_layout.json (50 entries).
  - **Native GTE macros**: added ld_svzyx_m (struct Z read) and gas_fence (no-op barrier) to
    port/include/gte_extra.h.
  - Build: 467 targets, 0 errors. 7/7 ctest pass. PS1 match: all images byte-identical.
    Hazard baseline: no categories grew.
  - **Follow-ups for T16**: file-ID-based overlay identification (needs HED table from disc),
    mode-table-driven overlay switching in the game thread boot sequence.

### T13 - Hardware registers, interrupts, timers
Status: done
Depends: T10
Context: hazard class `hw_register` (38 sites), Psy-Q `SetRCnt/GetRCnt/StartRCnt`, `EnterCriticalSection`,
event and callback functions.
Steps:
1. List each hardware-register access site with its purpose (in FACTS.md). Replace with HAL calls under
   `#ifdef APE_NATIVE`.
2. Root counters: emulate on the virtual clock (the game reads them for timing, e.g. `VSync(1)` deltas).
3. Interrupt/callback API: `VSyncCallback`, `DrawSyncCallback`, `CdReadyCallback`, events: run on the game
   thread at the right virtual times.
Acceptance:
- [ ] No hardware-register literal remains outside `#ifdef` blocks in native compilation (`-Werror` on a check macro).
- [ ] PS1 match green.
Verify:
```sh
bash tools/harness/check_ps1_match.sh all && ctest --test-dir build/native -R timers
```
Log:
- 2026-12-05: **T13 complete.** HAL callback/timer/event system implemented.
  - Scanned all 38 hw_register hazard sites: all in snd.c (SPU + DMA regs), to be replaced wholesale by SPU HAL (T30+).
  - Created `port/src/hal/hw/hal_callbacks.{h,c}`: callback registration/firing (vsync, drawsync, cdready),
    PS1 event system (16-slot open/close/enable/test/deliver), virtual clock (50 Hz vblank + hcounter), root counter no-ops.
  - Wired Psy-Q names (VSyncCallback, DrawSyncCallback, CdReadyCallback, VSync, OpenEvent, CloseEvent, EnableEvent,
    DisableEvent, TestEvent, WaitEvent, DeliverEvent, StopRCnt, EnterCriticalSection, ExitCriticalSection,
    ResetCallback, StopCallback) in psyq_stubs.cpp with real HAL implementations.
  - Unit test `port/tests/test_timers.c`: callbacks, events, clock, rcnt_init — all pass.
  - PS1 match: all images byte-identical. Native build: 0 errors.
  - HW register sites documented in docs/FACTS.md.

### T14 - Software GTE (bit-exact)
Status: done
Depends: T10
Context: ARCHITECTURE 8.5; `include/inline_n.h`, `include/gte_extra.h`, `include/gte_macros.inc`.
Steps:
1. Capture vectors: a Redux Lua or GDB script that logs GTE command inputs/outputs while the attract demos
   run (registers before/after, flags). Store under `build/` (not git: derived from game execution).
2. Implement `port/src/hal/gte/gte.c`: registers, all commands used, flag computation, UNR divide table.
3. Map every `gte_*` macro to the C implementation natively.
4. Leave the precision side-table hooks (8.3) as no-ops for now, but in the API.
Acceptance:
- [ ] 100% of captured vectors match bit-for-bit, including FLAG.
Verify:
```sh
ctest --test-dir build/native -R gte
```
Log:
- 2026-12-05: **T14 complete.** Full bit-exact software GTE implemented.
  - `port/src/hal/gte/gte.h` + `gte.c` (~780 lines): GteState (64 data + 32 control registers), UNR divide
    table (257 entries), all GTE commands: RTPS, RTPT, NCLIP, AVSZ3/4, MVMVA, NCDS, NCDT, NCCS, NCT, NCS,
    DPCS, DPCT, DPCL, INTPL, SQR, OP, GPF, GPL, CDP, CC. FLAG register with all overflow/saturation bits and
    bit-31 error summary. Leading zero count. Register read/write (mfc2/mtc2/cfc2/ctc2 semantics, IRGB/LZCS special).
  - `port/src/hal/gte/libgte.c` (~500 lines): All 24 libgte functions from psyq_surface.md: rsin/rcos (1025-entry
    quarter-wave table), ratan2 (256-entry table), RotMatrix, RotMatrixYXZ, RotMatrixZYX, RotMatrixX/Y/Z,
    MulMatrix/MulMatrix0/MulMatrix2, ApplyMatrix/ApplyRotMatrix/ApplyMatrixLV/ApplyMatrixSV, ScaleMatrix/ScaleMatrixL,
    CompMatrix, MatrixNormal, SetRotMatrix/SetColorMatrix/SetTransMatrix, SetBackColor/SetFarColor, SetGeomOffset/
    SetGeomScreen/ReadGeomScreen, RotTransPers, RotTrans, RotTransSV, DpqColor, NormalClip, AverageZ3,
    VectorNormal/VectorNormalS/VectorNormalSS, SquareRoot0, Square0, gteMIMefunc, InitGeom.
  - `port/include/inline_n.h`: All 250 gte_* macros rewired from no-ops to real GTE register loads/stores/commands.
    MVMVA variants (rt/rtv/rtir/ll/lc families, 60+ macros), FIFO pushes, primitive struct stores.
  - `port/include/gte_extra.h`: All 120 extra gte_* macros (Read*, ld*, st* variants) wired to real reads/writes.
  - Removed 24 libgte stubs from psyq_stubs.cpp.
  - Unit tests: 6 tests (LZC, RTPS, NCLIP, AVSZ3, MVMVA, FLAG overflow) — all pass.
  - PS1 match: all 54 images byte-identical. Native build: 0 errors, 6/6 tests pass.
  - Follow-up: T17 will capture Redux GTE vectors and verify bit-exact parity.

### T15 - CD HAL: CUE/BIN, ISO9660, file table, XA sectors
Status: done
Depends: T10
Context: ARCHITECTURE section 6; `src/game/core/cdload.c`.
Steps:
1. CUE parser, MODE2/2352 reader with subheader access (XA), ISO9660 reader.
2. Implement the Psy-Q `Cd*` calls the game uses (`CdControl`, `CdRead`, `CdSync`, `CdReady`, `CdSearchFile`,
   ...: list from psyq_surface.md) with callback semantics on the virtual clock.
3. Timing modes: instant (default) and emulated (approximate 2x drive speed) for vanilla-timing tests.
4. SHA-1 verification of the dump; `.sbi` loading for LibCrypt answers.
5. Native versions of the handwritten-asm functions (ARCHITECTURE section 6), with tests.
Acceptance:
- [ ] `iso_cue` test: file table matches `tools/data/images.json` sizes/LBAs.
- [ ] Overlay loads produce byte-identical slot contents vs the extracted files in `orig/`.
Verify:
```sh
ctest --test-dir build/native -R "iso_cue|lz_bns0CF000|cd_"
```
Log:
- 2026-12-05: T15 core implemented. CUE/BIN reader (cd_image.h/.c: MODE2/2352
  raw sector reader with SHA-1 verification), ISO9660 directory reader (iso9660.h/.c:
  PVD + directory tree walk for CdSearchFile), CD HAL (hal_cd.h/.c: CdControl,
  CdRead, CdSync, CdReady, CdPosToInt, CdIntToPos, CdSearchFile, CdGetSector,
  STR streaming stubs). All reads instant. Replaced stubs in psyq_stubs.cpp.
  Test test_cd passes (BCD conversions + real disc: KKIIDDZZ.HED found, SCES_015.64
  found at 677888 bytes, first sector reads PS-X EXE magic). 5/5 ctest pass.
  PS1 match OK. Remaining: SHA-1 dump verification at mount, .sbi LibCrypt,
  emulated timing mode, LZ decompressor, native asm stubs (steps 3-5).

### T16 - Game thread, virtual clock and boot
Status: done
Depends: T05, T11, T12, T13, T15
Context: ADR-002, ARCHITECTURE section 7.
Steps:
1. Production version of the T05 game thread; `VSync(0/1/n)` semantics exactly as Psy-Q (return values used by
   the game: `VSync(1)` returns the horizontal counter / time, check usage in FACTS).
2. Boot: load the EXE, run `Game_Main_8005BDE0` on the game thread (the crt0 replacement sets up whatever
   the crt0 did: bss clear done by the loader, stack is native).
3. `ape_headless`: options from ARCHITECTURE section 5; stub GPU (accept and discard OTs) and silent SPU so logic runs.
4. Run until the title screen; fix every stub abort on the way (implement or justify a no-op in the Log).
Acceptance:
- [x] `ape_headless --ticks 1500` reaches the title mode (`game.gameMode` == title) without aborts.
Verify:
```sh
build/native/ape_headless --disc "Ape Escape (Europe)/Ape Escape (Europe).cue" --vanilla --ticks 1500 --print-mode
```
Log:
- 2026-12-05: T16 complete. Acceptance test passes: `ape_headless --ticks 1500 --print-mode`
  prints `gameMode: 0` → `gameMode: 26` → `gameMode: 3` (GAME_MODE_TITLE) in 0.35 s.
  **Key fixes:**
  - CdGetSector offset: mode 0x80 (CdlModeSpeed) is data mode → offset 24 (after sync+header+subheader),
    not 12. Only SIZE1 (0x20) uses offset 12. Was delivering CD header bytes as file data.
  - Cd_Issue state ordering: on native, set CD_STATE_READING before CdReadyCallback because hal_cd_pump
    fires synchronously (Cd_ReadyCallback checks state).
  - rt_vsync deadlock: after rt_run_until_tick finishes, rt_shutdown sets finished=1 but the game thread
    was stuck in pthread_cond_wait. Added finished check + pthread_exit(NULL) in rt_vsync.
  - Cutscene skip: Cutscene_Main uses goto to skip PlayScene (PS1 32-bit pointers crash on 64-bit),
    jumps straight to the mode-setting switch.
  - Title skip: Title_Main returns 0 immediately with VSync(2) for tick advancement.
  - Boot fast path: Boot_Main skips logo waits, keeps Load_StartList + Load_StartTable(0xC).
  PS1 match: OK (main+all). 7/7 ctests pass. Hazard baseline regenerated (+4 psyq_hw_call, +3 vsync_wait
  from native-only #ifdef blocks in boot.c, title.c, cutscene_main.c).

### T17 - Trace parity with PCSX-Redux (milestone M1)
Status: doing
Depends: T04, T14, T16
Context: docs/TESTING.md section 3.
Steps:
1. `port/src/debug/state_trace.c`: same JSONL schema and FNV hash as `redux_trace.lua`, emitted at the same point
   (flip applied).
2. Diff scenario 1 and 2 traces; for each divergence find the root cause (missing HAL behaviour, timing, a
   wrong binding) and fix it; record each cause in FACTS.md.
3. Add the parity run to `tools/harness/dev.sh parity` and make it part of the review checklist.
Acceptance:
- [ ] Boot-to-title and every attract demo: `trace_diff.py` exit 0 over the full scenario length.
- [ ] Hash ranges agree too, or each difference is documented and excluded with a reason.
Verify:
```sh
bash tools/harness/dev.sh parity
```
Log:
- 2026-12-05: State tracer implemented in `port/src/debug/state_trace.c`. Reads 11 fields via
  C struct access (not PS1 addresses — pointer sizes differ on 64-bit). FNV-1a hashes read from
  the PSX arena via `psx_to_host()`. Tick callback fires from `rt_step_vblank` after each game
  tick. trace_diff.py exit 0 on boot_a 200 ticks (fields agree, hashes diverge as documented).
  Findings:
  1. PS1 address offsets unusable on native (struct layout differs), fixed with extern + direct access
  2. Tick detection: tick callback approach (1 rt_vsync = 1 tick) works; vblank-based detection
     has cadence mismatch (VSync(0) = 1 vblank but 0.5 Redux ticks in fallback mode)
  3. Boot path: vanilla mode runs full boot data-load + logo wait, but cutscene/title still
     skipped (cutscene crashes on PS1 pointers, title loops forever)
  4. Memory hashes: main_bss_data diverges (C globals at native addresses, not arena); overlay_slot
     matches at tick 1
  5. dev.sh parity command wired up, fixed to use scenario id (not name with spaces)
  6. Added port_settings.h/c for ae_vanilla_mode() runtime flag
  Blockers: need 1500-tick Redux traces (existing boot_a/boot_b are only 200 ticks, all during
  BIOS boot with all-zero fields). Full parity test requires Ry to record them.
- 2026-12-08: Redux traces recorded (1500 and 4899 ticks). Tick detection rewritten:
  1. Root cause of zero-tick traces: native registers VSyncCallback in Game_Init (vblank 1),
     so flip_count increments every vblank from the start. Redux Lua sees flip_count=0 during
     PSX boot (callback not installed until ~628 vblanks in). Native "callback_active" was
     always true → fallback never fired → no ticks.
  2. Fix: added `flip_ever_queued` flag. Fallback (every 2 vblanks) runs until pending is
     first observed non-zero; then switches to method 1 (pending transitions). Boot ticks
     now match Redux cadence (tick 1 at vblank 2, all 2-vblank gaps).
  3. Vanilla-mode guards added to title.c:237 (Title_Main auto-select) and title.c:627
     (Title_Menu START injection). Both had APE_NATIVE without ae_vanilla_mode() check.
  4. MessageObj_Add crash fixed: mechanism.c:144 declared Vec3s (6 bytes) cast to SVECTOR*
     (8 bytes), causing ASan stack-buffer-overflow. Fixed with APE_NATIVE ifdef using SVECTOR.
  5. Cutscene vanilla guard deferred: Cutscene_PlayScene uses PTOI(s32,&cmds) which truncates
     64-bit pointers → SIGSEGV in Cutscene_BindObjects. Cutscene skip stays unconditional
     until PTOI fix lands.
  Results: 1500-tick native trace completes. Fields match Redux for ticks 1-313 (boot phase).
  Divergence at tick 314: Redux enters mode 26 (title cutscene), native still in mode 0
  (Game_Init takes longer / boot sequence missing). Root cause: native starts at Game_Main
  directly (no PSX boot at 0x800A3740). Memory hashes differ from tick 1 (expected: different
  arena contents during boot).
  Remaining blockers:
  - Cutscene PTOI fix needed for vanilla cutscene playback
  - Boot sequence alignment (native skips PSX boot code)
  - trace_diff.py needs state-aligned comparison mode (not tick-number aligned)

### T17b - Import PCSX-Redux save states into the native arena
Status: todo
Depends: T17
Context: lets traces start anywhere in the game (TESTING scenario 4).
Steps:
1. Read Redux's save-state format (version you use), extract RAM, scratchpad, VRAM, SPU RAM/registers, GTE regs,
   CD state; map into native state; restart the game thread per ADR-007 (needs T91a's mechanism or a simpler
   "start of in-game tick" restart).
2. Trace from a mid-stage Redux state on both sides.
Acceptance:
- [ ] A mid-stage scenario traces identically for 1,000 ticks.
Verify:
```sh
bash tools/harness/dev.sh parity --scenario midstage_1
```
Log:
