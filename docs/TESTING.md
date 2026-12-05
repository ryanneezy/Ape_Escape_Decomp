# Testing and verification

The port is only as good as its oracles. Five of them, from cheapest to most expensive.

## 1. PS1 byte-match (every task touching src/ or include/)
```sh
bash tools/harness/check_ps1_match.sh main   # while iterating
bash tools/harness/check_ps1_match.sh all    # before marking a task done
```
Exit 3 means no disc dump on this machine: record that in the task Log; it is not a pass.

## 2. Unit tests (CTest, `port/tests/`)
| suite | oracle |
|---|---|
| `gte_*` | input/output vectors captured from PCSX-Redux (T14 records ~10k per command, incl. flags) |
| `gpu_decode` | hand-built packets for every GP0 command; expected decoded prims |
| `gpu_raster_*` | small scenes rendered at 1x original precision vs Redux VRAM dumps |
| `spu_adpcm`, `xa_adpcm` | known blocks from the disc vs Redux/reference decoder output |
| `mdec` | IKI frames from the disc vs Redux-decoded frames |
| `iso_cue` | the player's disc: file table, sizes, LBAs match `tools/data/images.json` |
| `lz_bns0CF000` | native decompressor vs the original on every compressed asset it touches |
| `dispatch` | every function address in the symbol list resolves; no duplicates per overlay |
| `savestate_roundtrip` | save -> load -> run 600 ticks == run 600 ticks without the round trip (trace equal) |
| `settings_registry` | every key has default, vanilla value, range, menu page |

## 3. State-trace differential testing (the main correctness oracle)
Both sides write one JSONL record per game tick with the fields in
`tools/harness/trace/trace_fields.json` and FNV-1a hashes of memory ranges (hash: `h ^= word; h *= 16777619`
over little-endian 32-bit words, uint32 wrap; both tracers must match this).

- **Expected:** original game in PCSX-Redux with `tools/harness/trace/redux_trace.lua`.
  Lua API verified at runtime (T04): `PCSX.getMemPtr`, `PCSX.Events.createEventListener("GPU::Vsync",...)`,
  `PCSX.quit` — all confirmed as `function` type.
  ```sh
  APE_TRACE_OUT=traces/redux_<name>.jsonl APE_TRACE_TICKS=1500 \
    /Applications/PCSX-Redux.app/Contents/MacOS/PCSX-Redux \
    -cli -run -fastboot -lua_stdout \
    -iso "Ape Escape (Europe)/Ape Escape (Europe).cue" \
    -dofile tools/harness/trace/redux_trace.lua
  ```
  Notes: `-run` is required (without it Redux starts paused). `-fastboot` skips the BIOS shell.
  OpenBIOS works (no proprietary BIOS needed). Tick detection: flip-pending transition during
  normal gameplay; fallback every-2-vblanks during boot/cutscene modes (see redux_trace.lua).
- **Actual:** `ape_headless --vanilla --trace traces/native_<name>.jsonl --ticks N` (T17).
- **Diff:** `python3 tools/harness/trace/trace_diff.py traces/redux_<name>.jsonl traces/native_<name>.jsonl`
  (exit 1 on divergence, prints the first divergent tick with context).

Scenarios (`traces/scenarios.json`, created in T04, traces themselves are git-ignored: they can contain RAM
derived from the game):
1. **Boot to title, no input** (first 1,500 ticks).
2. **Attract demos:** the game's own demo playback (`Demo_NextInput_80013120`, `D_800A8B38_demoPlaying`) is
   deterministic input: let the title idle into each demo.
3. **Authored demos:** input scripts fed through the same demo mechanism on both sides (T04 documents the demo
   input format by reading `Demo_NextInput_80013120`), so any input sequence can be replayed identically.
4. **Mid-game starts:** from memory-card saves (both sides load the same `.mcr`), later from Redux save
   states imported into the native arena (T17b).

Rule: once T17 passes, every task that touches simulation must keep all scenario traces identical in vanilla
mode. Add a scenario whenever a bug is found (regression net).

## 4. Render diff
- `ape_headless --dump-frames dir --frames 100,500,...` writes the display area (1x, original precision,
  no filters) as PNG and the VRAM as raw 16-bit.
- Redux side: screenshot / VRAM dump at the same ticks (T23 verifies the Redux API for it).
- `tools/harness/render_diff.py` (T23 writes it): per-pixel diff with a small tolerance for dithering, reports
  max error and a diff image. Target in vanilla: identical except documented cases (e.g. CLUT edge rounding).
- Enhanced modes are checked visually by a person; keep a gallery (`build/gallery/`) of before/after shots per
  feature for review.

## 5. Device and playthrough checks (people + scripted)
- **Perf scenes** (each a save state, T52 creates them): a busy outdoor stage, a stage with water and many
  monkeys, a boss fight, Specter Land, the Galaxy Monkey minigame, an FMV, the time station hub.
  Budget at 120 Hz: frame < 8.3 ms p99 on the reference device (Ry's iPhone; record the model in T52),
  game tick < 4 ms, no thermal throttling in 20 minutes.
- **Playthrough checklist** (`docs/PLAYTHROUGH.md`, T130): every stage start to clear, every boss, all three
  minigames + Banana dance, all FMVs, saving/loading memory card, time attack, Specter coins. Tick each in
  vanilla and in the default modern settings.
- **Input matrix:** DualSense (USB and Bluetooth), another MFi pad, touch only, touch + controller hot-swap,
  keyboard on macOS.

## Review protocol
`/review` runs the `reviewer` subagent with fresh context on the task card, the diff and the verify output.
For high-risk tasks (memory model, save states, interpolation) also run `match-guardian`. A task is `done`
only when the reviewer's checklist passes or its objections are answered in the Log.
