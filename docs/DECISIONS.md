# Architecture decision records

Format: context, options, decision, consequences, status. "Proposed" = the harness's recommendation that a
spike task must confirm with evidence; "Accepted" = binding. Update the status and add the evidence (numbers,
traces, commit ids) when a spike finishes. Do not delete superseded records; mark them "Superseded by ADR-n".

---

## ADR-000: One tree, two builds, matching stays green
Status: **Accepted**

The port is built inside a fork of the matching decomp. The PS1 build must stay byte-identical; native
changes in `src/` and `include/` go through macros that expand to the original tokens on PS1, or through
`#ifdef APE_NATIVE`. Rationale: the matching build is the strongest guarantee we have that the C means what
the original code did, and upstream decomp fixes (names, comments) can still be merged.
Consequence: the guard script runs on every task that touches game code.

## ADR-001: Memory model
Status: **Accepted (T03): PSX arena, variant b (C++ PsxPtr\<T\>).**

Options evaluated:
- **Arena variant a** (C + libclang rewriter inserting PSX_LOAD/PSX_STORE):
  libclang probe found **6,304 pointer sites** in src/game/ (76 files): 3,369 struct-field accesses,
  2,935 global accesses (5,781 loads, 523 stores). Top files: monkey.c (1,931), model.c (1,597),
  collision.c (521). Auto-rewriting covers simple patterns; complex patterns (casts, nested chains)
  need manual review — estimated 10-20% manual = 630-1,260 sites.
- **Arena variant b** (compile game code as C++ with PsxPtr\<T\>):
  C++ probe on src/game/ (76 files, clang++ -std=gnu++17): **496 raw errors**. Breakdown:
  226 ptr-to-int casts (absorbed by PsxPtr explicit conversion operators with C-style casts),
  35 void\* implicit conversions (auto-fixable cast insertion), 40 memset/printf declarations
  (fixable with proper includes), 20 inline asm MIPS register names (need #ifdef, same in both
  variants), ~21 other (incomplete types, function call mismatches). After auto-fixes: **~40
  errors needing manual attention**, well under the 1,500 threshold.
- **Native pointers everywhere.** Not pursued: 0 aliased data symbols simplifies the arena but
  doesn't eliminate the need for it (code addresses, overlay loading, trace oracle all depend on
  PS1 address identity).

Decision rule was: pick b if error count after auto-fixes < ~1,500 with no semantic changes.
Result: ~40 << 1,500, no semantic changes needed. **Variant b chosen.**

Implementation: `PSXPTR(T)` = `T*` on PS1, `PsxPtr<T>` on native (port/include/native/psx_ptr.hpp).
`native_compat.h` wired into ctx.h; PS1 match confirmed green.

## ADR-002: Game thread with VSync as the yield point
Status: **Accepted (T05)**

The decomp's code blocks in loops (`while (Load_Poll_800116C0() == 0) { Cd_Manage_800125B8(); VSync(2); }`).
Options: (1) game thread + semaphores, (2) stackful coroutine (hand-written context switch for arm64/x86-64,
since `ucontext` is deprecated on Apple platforms), (3) rewrite loops as state machines. Recommended: (1) for
simplicity and debuggability; (2) is a later optimisation if handoff latency shows up in profiles (unlikely at
25 Hz ticks). (3) rejected: too much churn in matched code.

**Decision: option (1), game thread + pthread mutex/condvar.**
Evidence (T05 spike): handoff latency **2.94 µs/vblank** on Apple Silicon (100k samples), well under the
20 µs target. 1M vblanks passed deterministically. Toy game reproducing the decomp's loading loop (VSync(2)
polling) and 25 Hz game loop (flip-after-2-vblanks) works correctly.
Implementation: `port/src/runtime/gamethread.c`, API in `port/include/native/gamethread.h`.

## ADR-003: Renderer = GPU HLE + Metal with framebuffer fetch
Status: **Proposed (T20/T21)**

HLE at the GP0 packet level (not a cycle-accurate GPU), Metal with programmable blending for exact PS1
semi-transparency and mask bits, VRAM shadow on the CPU, upscaled display area with readback on demand.
Alternative rejected: translating game draw calls to modern meshes (would need rewriting every draw path).

## ADR-004: Frame interpolation by re-projection
Status: **Proposed (T60)**

Fixed logic tick, interpolated presentation: camera first, then objects tagged by (matrix, vertex source,
call site) identity, with cut detection. Alternative "run logic at 50/60 Hz" kept as research (T62) because every
per-tick constant in the game would need scaling.

## ADR-005: Modern controls through intents and hooks, not fake stick gestures
Status: **Proposed (T70/T71)**

Gadget code reads stick gestures from a 40-sample history. Modern controls call small hooks in the gadget code
with intents (swing, spin, aim vector, fire). Synthesized gestures stay as a fallback during bring-up.

## ADR-006: Audio = SPU HLE inside the game thread, AudioUnit output
Status: **Proposed (T30)**

The SPU advances on the virtual vblank clock; PCM goes through a lock-free ring to the audio thread.

## ADR-007: Save states only at tick boundaries, restored by unwinding to the main loop
Status: **Proposed (T91a)**

See ARCHITECTURE section 13. If some game modes cannot be re-entered this way, states are disabled in
those modes (menus, FMV) rather than made unreliable.

## ADR-008: Overlay menu in-engine with Dear ImGui (custom theme)
Status: **Proposed (T90)**

One UI for touch, controller and keyboard; draws over the game, can show live thumbnails. Alternative:
SwiftUI overlay (better native feel on touch, weak controller navigation, two UI stacks). Revisit if the
custom theme cannot reach a native-feeling result on touch.

## ADR-009: Distribution and legal
Status: **Accepted**

No game data in git or in the app; the player imports their own PAL dump, verified by SHA-1. No App Store
submission. Copy-protection code is reproduced only to the extent the game needs it to run from the player's
own dump.
